// include/UltraCanvasVolumeSpace.h
// How full a mounted volume is - what a drive card (UltraCanvasDriveCard)
// shows on UltraFiler's Computer page and on the file dialog's.
// QueryVolumeSpace asks the filesystem (std::filesystem::space) for one
// mount point; the rest turns the answer into the numbers a card carries:
// the used bytes and the used share for the ring. The words are the card's,
// in the user's language.
//
// Header-only and without another part of the framework, so the sums can be
// tested on their own - and so the query can run on a worker thread: a
// network share that stopped answering makes std::filesystem::space wait out
// a timeout, which must never happen on the UI thread.
//
// doc-check: example
//   const UltraCanvas::VolumeSpace space = UltraCanvas::QueryVolumeSpace("/");
//   if (space.known) {
//       const double full = UltraCanvas::VolumeUsedPercent(space);   // 0..100
//   }
//
// Author: UltraCanvas Framework
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>
#include "UltraCanvasPathUtf8.h"

namespace UltraCanvas {

// The sizes of one volume. `known` is false while nothing could be read:
// the mount point vanished between listing and asking, or the filesystem
// reports no capacity (a pseudo filesystem, a share that is not answering).
struct VolumeSpace {
    std::string path;          // mount point / drive root, as listed
    uint64_t totalBytes = 0;   // capacity
    uint64_t freeBytes = 0;    // available to this user (not the root-reserved part)
    bool known = false;
    // Why the size could not be read, where the source says (a phone that
    // shows no storage while it is locked); empty otherwise.
    std::string error;
};

// Reads the sizes of the volume mounted at `path`. Never throws: a failure
// answers with `known == false`. May block for as long as the filesystem
// takes to answer - see the file comment.
inline VolumeSpace QueryVolumeSpace(const std::string& path) {
    VolumeSpace space;
    space.path = path;
    std::error_code ec;
    const std::filesystem::space_info info = std::filesystem::space(UltraCanvas::PathFromUtf8(path), ec);
    if (ec || info.capacity == 0 ||
        info.capacity == static_cast<uintmax_t>(-1)) {
        return space;
    }
    space.totalBytes = static_cast<uint64_t>(info.capacity);
    // `available` is what this user can still write; `free` also counts the
    // blocks reserved for root, which no file of the user will ever occupy.
    const uintmax_t available =
            info.available == static_cast<uintmax_t>(-1) ? 0 : info.available;
    space.freeBytes = static_cast<uint64_t>(
            available > info.capacity ? info.capacity : available);
    space.known = true;
    return space;
}

// The occupied bytes: everything the user cannot write into.
inline uint64_t VolumeUsedBytes(const VolumeSpace& space) {
    if (!space.known || space.totalBytes < space.freeBytes) return 0;
    return space.totalBytes - space.freeBytes;
}

// How full the volume is, 0..100. An unknown volume reads as empty.
inline double VolumeUsedPercent(const VolumeSpace& space) {
    if (!space.known || space.totalBytes == 0) return 0.0;
    const double percent =
            100.0 * static_cast<double>(VolumeUsedBytes(space)) /
            static_cast<double>(space.totalBytes);
    return percent < 0.0 ? 0.0 : (percent > 100.0 ? 100.0 : percent);
}

} // namespace UltraCanvas
