// Apps/UltraFiler/UltraFilerPathReading.h
// Is what UltraFiler remembers - a pin (UltraFilerFavorites.h), an entry of the
// History (UltraFilerHistory.h) - still there, and if not, was it deleted, or
// is only the drive it is on away?
// Neither is thrown away on a guess: a USB stick that was pulled out and a
// network drive that is switched off look like a deleted file to anyone who
// only asks "does it exist". So a path counts as deleted only when that is
// certain - it was seen during this run, and the folder it was in (or the
// nearest one above that is left) is still on the volume it was seen on.
// Everything else is away and stays remembered: a pin is shown greyed out
// until its drive is back or the user unpins it, and the History, which fills
// itself, leaves the entry out until then.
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
#include <unordered_map>
#include <utility>
#include <vector>

namespace UltraCanvas {

enum class FilerPathState {
    Present,   // it is there
    Away,      // not there now, and it may come back
    Deleted    // its drive is there and it is not
};

// What is at `path` now. `seenOn` is the volume the path was last seen on in
// this run (0: not seen yet) and is brought up to date: keep it with the path
// and hand it in again the next time. A path found away starts over with 0, so
// another stick plugged in at the same place does not make it deleted.
// `volumeOf` is VolumeIdOf; a test hands in volumes of its own.
inline FilerPathState LookUpPath(const std::string& path, uint64_t& seenOn, FilerDiskProbe& disk,
                               const std::function<uint64_t(const std::string&)>& volumeOf = VolumeIdOf) {
    namespace fs = std::filesystem;
    const fs::path native = PathFromUtf8(path);
    fs::file_status status;
    if (disk.StatusOf(native, status)) {
        seenOn = volumeOf(path);
        return FilerPathState::Present;
    }
    const uint64_t volume = std::exchange(seenOn, 0);
    if (volume == 0 || !disk.RootAnswers(native)) return FilerPathState::Away;

    // Only a plain "there is nothing" counts, for the path and for each folder
    // on the way up: a refusal or a network error says nothing about the file.
    std::error_code ec;
    if (fs::symlink_status(native, ec).type() != fs::file_type::not_found)
        return FilerPathState::Away;
    for (fs::path folder = native.parent_path(); !folder.empty(); folder = folder.parent_path()) {
        const fs::file_type type = fs::status(folder, ec).type();
        if (type == fs::file_type::directory)
            return volumeOf(PathToUtf8(folder)) == volume ? FilerPathState::Deleted
                                                          : FilerPathState::Away;
        if (type != fs::file_type::not_found || folder == folder.parent_path()) break;
    }
    return FilerPathState::Away;
}

// The volume each remembered path was last seen on (LookUpPath's `seenOn`).
using FilerVolumesSeen = std::unordered_map<std::string, uint64_t>;

// What the disk says of the entries UltraFiler recorded in one of its lists.
struct FilerHistoryCheck {
    std::vector<FilerHistoryItem> missing;   // not there now, the deleted ones included
                                             // (UltraFilerHistory::SetMissing)
    std::vector<FilerHistoryItem> deleted;   // ... for certain (UltraFilerHistory::Forget)
    FilerVolumesSeen seenOn;                 // hand it in again the next time
};

inline FilerHistoryCheck CheckHistoryItems(const std::vector<FilerHistoryItem>& items,
                                           const FilerVolumesSeen& seenOn, FilerDiskProbe& disk,
                                           const std::function<uint64_t(const std::string&)>& volumeOf = VolumeIdOf) {
    FilerHistoryCheck check;
    for (const FilerHistoryItem& item : items) {
        const auto known = seenOn.find(item.path);
        uint64_t volume = known != seenOn.end() ? known->second : 0;
        const FilerPathState state = LookUpPath(item.path, volume, disk, volumeOf);
        if (state != FilerPathState::Present) check.missing.push_back(item);
        if (state == FilerPathState::Deleted) check.deleted.push_back(item);
        if (volume != 0) check.seenOn[item.path] = volume;
    }
    return check;
}

} // namespace UltraCanvas
