// Apps/UltraAlbum/core/ThumbnailStore.cpp
// See ThumbnailStore.h.
// Version: 0.3.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include "ThumbnailStore.h"

#include "UltraCanvasDiskCache.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <utility>
#include <system_error>

namespace fs = std::filesystem;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
using UltraCanvas::PhotoLibraryItem;

namespace UltraAlbum {

namespace {
// As many at once as keep the library's own threads busy, no more: what has
// begun cannot be put behind something more urgent.
constexpr size_t kAtOnce = 6;
constexpr const char* kExtension = ".jpg";
} // namespace

ThumbnailStore::ThumbnailStore(UltraCanvas::UltraCanvasPhotoLibrary& library, std::string folder, uint64_t maxBytes)
    : library_(library), folder_(std::move(folder)) {
    if (folder_.empty()) folder_ = UltraCanvas::DiskCache::Directory("ultraalbum-thumbnails");
    if (folder_.empty()) return;   // nowhere to write: Find never finds, Want fails each
    std::error_code ec;
    fs::create_directories(PathFromUtf8(folder_), ec);
    // The names once, instead of asking the disk for every photo of a
    // library of tens of thousands.
    for (fs::directory_iterator it(PathFromUtf8(folder_), ec), end; !ec && it != end; it.increment(ec)) {
        std::string name = PathToUtf8(it->path().filename());
        if (name.size() > 4 && name.compare(name.size() - 4, 4, kExtension) == 0) have_.insert(std::move(name));
    }
    trimmer_ = std::thread([folder = folder_, maxBytes]() { Trim(folder, maxBytes); });
}

ThumbnailStore::~ThumbnailStore() {
    *alive_ = false;
    if (trimmer_.joinable()) trimmer_.join();
}

int ThumbnailStore::SideFor(int drawn) {
    // As the album: up to a quarter larger than it is, nothing is seen.
    for (const int side : kSides)
        if (drawn <= side * 1.25) return side;
    return kSides[std::size(kSides) - 1];
}

std::string ThumbnailStore::FileName(const PhotoLibraryItem& item, int side) {
    // FNV-1a over what makes this picture this picture. An id is a number on
    // a phone and a whole path on a desktop, too long for a file's name.
    uint64_t hash = 1469598103934665603ull;
    auto mix = [&hash](const std::string& text) {
        for (const unsigned char c : text) hash = (hash ^ c) * 1099511628211ull;
        hash = (hash ^ 0xFFu) * 1099511628211ull;
    };
    mix(item.id);
    mix(std::to_string(item.modifiedAt));
    mix(std::to_string(item.fileSize));
    char name[40];
    std::snprintf(name, sizeof name, "%016llx-%d%s", static_cast<unsigned long long>(hash), side, kExtension);
    return name;
}

std::string ThumbnailStore::PathOf(const std::string& name) const {
    return PathToUtf8(PathFromUtf8(folder_) / PathFromUtf8(name));
}

std::string ThumbnailStore::Find(const PhotoLibraryItem& item, int side) const {
    const std::string name = FileName(item, side);
    return have_.count(name) ? PathOf(name) : std::string();
}

void ThumbnailStore::Want(const std::vector<Wanted>& items) {
    queue_.clear();
    if (folder_.empty()) return;
    // Backwards, as the next one is taken from the end.
    for (auto item = items.rbegin(); item != items.rend(); ++item) {
        const std::string name = FileName(item->item, item->side);
        if (running_.count(name) || failed_.count(name)) continue;
        queue_.push_back(*item);
    }
    StartNext();
}

void ThumbnailStore::StartNext() {
    while (running_.size() < kAtOnce && !queue_.empty()) {
        const Wanted next = std::move(queue_.back());
        queue_.pop_back();
        Start(next.item, next.side);
    }
    // One at a time, so that a scroll beginning now does not wait for them.
    while (running_.empty() && queue_.empty() && !fill_.empty() && !fillPaused_) {
        const PhotoLibraryItem next = std::move(fill_.back());
        fill_.pop_back();
        const std::string name = FileName(next);
        if (!have_.count(name) && !failed_.count(name)) Start(next, kSide);
    }
}

void ThumbnailStore::Fill(const std::vector<PhotoLibraryItem>& items) {
    fill_.clear();
    if (folder_.empty()) return;
    for (const PhotoLibraryItem& item : items) {
        if (fill_.size() >= kFillMost) break;
        if (!have_.count(FileName(item))) fill_.push_back(item);
    }
    std::reverse(fill_.begin(), fill_.end());   // the next one is taken from the end
    StartNext();
}

void ThumbnailStore::PauseFill(bool pause) {
    if (std::exchange(fillPaused_, pause) && !pause) StartNext();
}

void ThumbnailStore::Start(const PhotoLibraryItem& item, int side) {
    const std::string name = FileName(item, side);
    if (running_.insert(name).second) {
        library_.RequestThumbnail(item, side, PathOf(name), [this, alive = alive_, name, id = item.id, side = side](bool ok) {
            if (!*alive) return;
            running_.erase(name);
            if (ok) have_.insert(name);
            else failed_.insert(name);
            StartNext();
            if (ok && onReady) onReady(id, PathOf(name), side);
        });
    }
}

size_t ThumbnailStore::Trim(const std::string& folder, uint64_t maxBytes) {
    struct Entry {
        fs::path path;
        uint64_t bytes;
        fs::file_time_type written;
    };
    std::vector<Entry> entries;
    uint64_t total = 0;
    std::error_code ec;
    for (fs::directory_iterator it(PathFromUtf8(folder), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entryError;
        if (it->path().extension() != kExtension) continue;
        const uint64_t bytes = it->file_size(entryError);
        if (entryError) continue;
        const auto written = it->last_write_time(entryError);
        if (entryError) continue;
        entries.push_back({it->path(), bytes, written});
        total += bytes;
    }
    if (total <= maxBytes) return 0;
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.written < b.written; });
    size_t gone = 0;
    for (const Entry& entry : entries) {
        if (total <= maxBytes) break;
        std::error_code removeError;
        if (!fs::remove(entry.path, removeError) || removeError) continue;
        total -= entry.bytes;
        ++gone;
    }
    return gone;
}

} // namespace UltraAlbum
