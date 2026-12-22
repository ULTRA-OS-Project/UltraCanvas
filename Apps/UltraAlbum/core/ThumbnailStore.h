// Apps/UltraAlbum/core/ThumbnailStore.h
// The small pictures of the grid, kept as files in the app's cache folder
// and made when they come into view.
//
// A library's photos are the phone's; these copies are what makes the grid
// fill at once. A file's name carries the item, the moment it was last
// changed and the size, so an edited photo gets a new one and the old file
// is never shown for it. The folder may be emptied by the system or the user
// at any time: what is missing is made again.
//
// UI thread only.
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasPhotoLibrary.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

namespace UltraAlbum {

class ThumbnailStore {
public:
    // The specification's grid size, and the most the folder may hold.
    static constexpr int      kSide     = 256;
    static constexpr uint64_t kMaxBytes = 500ull * 1024 * 1024;

    // `folder` as UTF-8; empty = the framework's cache, "ultraalbum-thumbnails".
    // The oldest files beyond `maxBytes` go, on a thread of its own.
    ThumbnailStore(UltraCanvas::UltraCanvasPhotoLibrary& library, std::string folder = {},
                   uint64_t maxBytes = kMaxBytes);
    ~ThumbnailStore();
    ThumbnailStore(const ThumbnailStore&) = delete;
    ThumbnailStore& operator=(const ThumbnailStore&) = delete;

    // The item's thumbnail file when there is one, else "".
    std::string Find(const UltraCanvas::PhotoLibraryItem& item) const;

    // These are wanted now, the most urgent first, in place of what was
    // asked for before and has not begun: a fast scroll must not leave
    // thousands in front of the ones on the screen. What is being made, or
    // could not be made, is left out.
    void Want(const std::vector<UltraCanvas::PhotoLibraryItem>& items);

    // A file is there: the item's id and the path.
    std::function<void(const std::string& id, const std::string& path)> onReady;

    // Try again the ones that could not be made (the gallery changed).
    void ForgetFailures() { failed_.clear(); }

    // What was asked for and is not made yet.
    size_t Waiting() const { return queue_.size() + running_.size(); }
    size_t Failed() const { return failed_.size(); }

    // The file's name for an item, without the folder.
    static std::string FileName(const UltraCanvas::PhotoLibraryItem& item);
    // Deletes the oldest thumbnails in `folder` until the rest are within
    // `maxBytes`; returns how many went. Any thread.
    static size_t Trim(const std::string& folder, uint64_t maxBytes);

private:
    void StartNext();
    std::string PathOf(const std::string& name) const;

    UltraCanvas::UltraCanvasPhotoLibrary& library_;
    std::string folder_;
    std::unordered_set<std::string> have_, running_, failed_;   // file names
    std::vector<UltraCanvas::PhotoLibraryItem> queue_;          // the next one last
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);   // for answers that come after the end
    std::thread trimmer_;
};

} // namespace UltraAlbum
