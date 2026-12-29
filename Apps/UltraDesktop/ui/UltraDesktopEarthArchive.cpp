// Apps/UltraDesktop/ui/UltraDesktopEarthArchive.cpp
// The pictures of the Earth kept on this computer (UltraDesktopEarthArchive.h).
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopEarthArchive.h"

#include "UltraCanvasDataFolder.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>

namespace fs = std::filesystem;

namespace UltraDesktop {

namespace {

constexpr long long kDay = 24 * 3600;
constexpr const char* kSuffix = ".jpg";

// The part of three hours a moment is in; one picture of each is kept.
long long PartOf(long long moment) { return moment / (kEarthThinnedHours * 3600LL); }

bool IsDay(const std::string& time) { return time.size() == 10; }

} // namespace

std::string EarthFileName(const std::string& time) {
    if (MomentSeconds(time) < 0) return {};
    std::string name;
    std::copy_if(time.begin(), time.end(), std::back_inserter(name), [](char c) { return c != ':'; });
    return name + kSuffix;
}

std::string EarthFileTime(const std::string& fileName) {
    const size_t suffix = std::string(kSuffix).size();
    if (fileName.size() <= suffix || fileName.compare(fileName.size() - suffix, suffix, kSuffix) != 0) return {};
    std::string time = fileName.substr(0, fileName.size() - suffix);
    if (time.size() == 18) {   // "2026-12-24T160000Z"
        time.insert(15, ":");
        time.insert(13, ":");
    }
    return EarthFileName(time) == fileName ? time : std::string();
}

std::vector<std::string> EarthTimesToDrop(const std::vector<std::string>& times, const std::string& now) {
    std::vector<std::string> drop;
    const long long newest = MomentSeconds(now);
    if (newest < 0) return drop;
    std::set<long long> parts;
    for (const std::string& time : times) {
        const long long moment = MomentSeconds(time);
        const long long age = newest - moment;
        if (age < kEarthEveryDays * kDay) continue;
        if (age >= kEarthKeptDays * kDay || (!IsDay(time) && !parts.insert(PartOf(moment)).second)) drop.push_back(time);
    }
    return drop;
}

std::vector<std::string> EarthTimesOf(const std::vector<std::string>& times, const std::string& period) {
    std::vector<std::string> shown;
    if (times.empty()) return shown;
    const long long newest = MomentSeconds(times.back());
    const int days = period == "month" ? kEarthKeptDays : period == "day" && !IsDay(times.back()) ? 1 : 7;
    std::set<long long> parts;
    for (const std::string& time : times) {
        const long long moment = MomentSeconds(time);
        if (moment < 0 || newest - moment >= days * kDay) continue;
        const bool thinned = period == "month" && !IsDay(time) && &time != &times.back();
        if (thinned && !parts.insert(PartOf(moment)).second) continue;
        shown.push_back(time);
    }
    return shown;
}

double EarthMovieRate(size_t pictures) {
    if (pictures <= static_cast<size_t>(kEarthKeptDays)) return 3.0;
    return std::clamp(static_cast<double>(pictures) / 15.0, 8.0, 24.0);
}

fs::path EarthArchive::UsualFolder() {
    const fs::path root = UltraCanvas::UltraCanvasLocalDataFolderRoot();
    return root.empty() ? fs::path() : root / "UltraDesktop" / "Earth";
}

fs::path EarthArchive::FolderOf(const std::string& view) const {
    return folder_.empty() || !FindEarthView(view) ? fs::path() : folder_ / UltraCanvas::PathFromUtf8(view);
}

std::vector<std::string> EarthArchive::Times(const std::string& view) const {
    std::vector<std::string> times;
    const fs::path folder = FolderOf(view);
    std::error_code error;
    if (folder.empty()) return times;
    for (fs::directory_iterator at(folder, error), end; !error && at != end; at.increment(error)) {
        const std::string time = EarthFileTime(UltraCanvas::PathToUtf8(at->path().filename()));
        if (!time.empty()) times.push_back(time);
    }
    std::sort(times.begin(), times.end());   // written so that they sort as they followed each other
    return times;
}

std::string EarthArchive::Read(const std::string& view, const std::string& time) const {
    const fs::path folder = FolderOf(view);
    const std::string name = EarthFileName(time);
    if (folder.empty() || name.empty()) return {};
    std::ifstream in(folder / UltraCanvas::PathFromUtf8(name), std::ios::binary);
    if (!in) return {};
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

bool EarthArchive::Keep(const EarthPicture& picture) const {
    const fs::path folder = FolderOf(picture.view);
    const std::string name = EarthFileName(picture.time);
    if (folder.empty() || name.empty() || !picture.ok || picture.bytes.empty()) return false;
    std::error_code error;
    fs::create_directories(folder, error);
    // Written beside its place and moved there whole: a picture cut off by a
    // full disk or a computer switched off is none of the collection.
    const fs::path part = folder / "new.part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out.write(picture.bytes.data(), static_cast<std::streamsize>(picture.bytes.size()));
        out.close();
        if (!out) {
            fs::remove(part, error);
            return false;
        }
    }
    error.clear();
    fs::rename(part, folder / UltraCanvas::PathFromUtf8(name), error);
    if (error) {
        fs::remove(part, error);
        return false;
    }
    for (const EarthView& view : EarthViews()) {
        const fs::path theirs = FolderOf(view.id);
        for (const std::string& old : EarthTimesToDrop(Times(view.id), picture.time)) {
            fs::remove(theirs / UltraCanvas::PathFromUtf8(EarthFileName(old)), error);
        }
    }
    return true;
}

} // namespace UltraDesktop
