// Apps/UltraFiler/UltraFilerPinReading.h
// Is what the user pinned still there - and if not, was it deleted, or is only
// the drive it is on away?
// A pin (UltraFilerFavorites.h) was made by hand and is not thrown away on a
// guess: a USB stick that was pulled out and a network drive that is switched
// off look like a deleted file to anyone who only asks "does it exist". So a
// pin counts as deleted only when that is certain - it was seen during this
// run, and the folder it was in (or the nearest one above that is left) is
// still on the volume it was seen on. Everything else is away: the pin stays,
// greyed out, until its drive is back or the user unpins it.
// Asks the disk, and a share that is gone can take many seconds to say so:
// worker threads only.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#include "UltraFilerSystemRecents.h"    // FilerDiskProbe
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasVolumeMonitor.h"   // VolumeIdOf

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <system_error>
#include <utility>

namespace UltraCanvas {

enum class FilerPinState {
    Present,   // it is there
    Away,      // not there now, and it may come back
    Deleted    // its drive is there and it is not
};

// What is at `path` now. `seenOn` is the volume the pin was last seen on in
// this run (0: not seen yet) and is brought up to date: keep it with the pin
// and hand it in again the next time. A pin found away starts over with 0, so
// another stick plugged in at the same place does not make it deleted.
// `volumeOf` is VolumeIdOf; a test hands in volumes of its own.
inline FilerPinState LookUpPin(const std::string& path, uint64_t& seenOn, FilerDiskProbe& disk,
                               const std::function<uint64_t(const std::string&)>& volumeOf = VolumeIdOf) {
    namespace fs = std::filesystem;
    const fs::path native = PathFromUtf8(path);
    fs::file_status status;
    if (disk.StatusOf(native, status)) {
        seenOn = volumeOf(path);
        return FilerPinState::Present;
    }
    const uint64_t volume = std::exchange(seenOn, 0);
    if (volume == 0 || !disk.RootAnswers(native)) return FilerPinState::Away;

    // Only a plain "there is nothing" counts, for the pin and for each folder
    // on the way up: a refusal or a network error says nothing about the file.
    std::error_code ec;
    if (fs::symlink_status(native, ec).type() != fs::file_type::not_found)
        return FilerPinState::Away;
    for (fs::path folder = native.parent_path(); !folder.empty(); folder = folder.parent_path()) {
        const fs::file_type type = fs::status(folder, ec).type();
        if (type == fs::file_type::directory)
            return volumeOf(PathToUtf8(folder)) == volume ? FilerPinState::Deleted
                                                          : FilerPinState::Away;
        if (type != fs::file_type::not_found || folder == folder.parent_path()) break;
    }
    return FilerPinState::Away;
}

} // namespace UltraCanvas
