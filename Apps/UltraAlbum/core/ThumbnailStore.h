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
// Version: 0.3.0 - Fill: the rest of the library while nothing else is asked for
// Version: 0.2.0 - three sizes: a grid of one or two in a row needs sharper ones
// Last Modified: 2026-12-27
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
    // The specification's grid size - the shorter side in pixels - the sizes
    // for a grid of few in a row, and the most the folder may hold.
    static constexpr int      kSide     = 256;
    static constexpr int      kSides[]  = {kSide, 512, 1024};
    static constexpr uint64_t kMaxBytes = 500ull * 1024 * 1024;

    // `folder` as UTF-8; empty = the framework's cache, "ultraalbum-thumbnails".
    // The oldest files beyond `maxBytes` go, on a thread of its own.
    ThumbnailStore(UltraCanvas::UltraCanvasPhotoLibrary& library, std::string folder = {},
                   uint64_t maxBytes = kMaxBytes);
    ~ThumbnailStore();
    ThumbnailStore(const ThumbnailStore&) = delete;
    ThumbnailStore& operator=(const ThumbnailStore&) = delete;

    // The smallest of the sizes that is sharp when drawn `drawn` pixels large.
    static int SideFor(int drawn);

    // The item's thumbnail file of that size when there is one, else "".
    std::string Find(const UltraCanvas::PhotoLibraryItem& item, int side = kSide) const;

    // These are wanted now, the most urgent first, in place of what was
    // asked for before and has not begun: a fast scroll must not leave
    // thousands in front of the ones on the screen. What is being made, or
    // could not be made, is left out.
    struct Wanted {
        UltraCanvas::PhotoLibraryItem item;
        int side = kSide;
    };
    void Want(const std::vector<Wanted>& items);

    // These too, in this order, while nothing is wanted: so that a scroll
    // finds its pictures made. Only the grid's size, and the first kFillMost
    // that have none. Replaces the ones given before.
    static constexpr size_t kFillMost = 5000;
    void Fill(const std::vector<UltraCanvas::PhotoLibraryItem>& items);
    // Not while the app is in the background or shows something else.
    void PauseFill(bool pause);

    // A file is there: the item's id, the path and the size it was made in.
    std::function<void(const std::string& id, const std::string& path, int side)> onReady;

    // Try again the ones that could not be made (the gallery changed).
    void ForgetFailures() { failed_.clear(); }

    // What was asked for and is not made yet; Fill's are not counted until begun.
    size_t Waiting() const { return queue_.size() + running_.size(); }
    size_t Failed() const { return failed_.size(); }

    // The file's name for an item, without the folder.
    static std::string FileName(const UltraCanvas::PhotoLibraryItem& item, int side = kSide);
    // Deletes the oldest thumbnails in `folder` until the rest are within
    // `maxBytes`; returns how many went. Any thread.
    static size_t Trim(const std::string& folder, uint64_t maxBytes);

private:
    void StartNext();
    void Start(const UltraCanvas::PhotoLibraryItem& item, int side);
    std::string PathOf(const std::string& name) const;

    UltraCanvas::UltraCanvasPhotoLibrary& library_;
    std::string folder_;
    std::unordered_set<std::string> have_, running_, failed_;   // file names
    std::vector<Wanted> queue_;                                 // the next one last
    std::vector<UltraCanvas::PhotoLibraryItem> fill_;           // the next one last
    bool fillPaused_ = false;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);   // for answers that come after the end
    std::thread trimmer_;
};

} // namespace UltraAlbum
