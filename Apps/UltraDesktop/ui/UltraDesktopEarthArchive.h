// Apps/UltraDesktop/ui/UltraDesktopEarthArchive.h
// The pictures of the Earth the Earth card has fetched, kept on this computer
// so that the past can be looked at: a file per picture, named by the moment
// it shows, in a folder per view -
//   <machine-local data>/UltraDesktop/Earth/<view>/2026-12-24T160000Z.jpg
// (UltraCanvasLocalDataFolderRoot; the name has no colons, which Windows
// takes in none). The bytes are the service's own JPEG, unchanged, or the one
// put together from its tiles (UltraDesktopEarthTiles).
//
// A picture is kept for a month. Of a view with several a day every one is
// kept for a week, then one in three hours: fetched every half hour, a month of
// a satellite's pictures is about 530 files, 80 MB. The clock that counts
// is the pictures' own - the newest of them is now -, so a computer whose
// clock is wrong throws nothing away.
//
// Reading and writing are plain file access, for a worker thread; an
// EarthArchive is a folder's name and is copied into one.
// Version: 0.3.0 - MoveOldGlobes: Asia's kept globes apart from its map's pictures
// Version: 0.2.0 - a picture as a file for another program to open (FileOf, EarthPictureToOpen)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopWidgetFeeds.h"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace UltraDesktop {

class EarthArchive {
public:
    // An empty folder's name keeps nothing.
    explicit EarthArchive(std::filesystem::path folder = UsualFolder()) : folder_(std::move(folder)) {}
    // <machine-local data>/UltraDesktop/Earth; empty when the environment
    // names no place for data.
    static std::filesystem::path UsualFolder();

    // The moments kept of a view (EarthPicture::time), oldest first.
    std::vector<std::string> Times(const std::string& view) const;
    // The JPEG of one of them, "" when it is not there.
    std::string Read(const std::string& view, const std::string& time) const;
    // Keeps a picture that was fetched, and removes what is too old by now
    // (EarthTimesToDrop) of every view, shown or not. False when it could not
    // be written.
    bool Keep(const EarthPicture& picture) const;
    // "asia" was the globe before there was a map of it: the pictures kept of
    // it then are "asia-globe"'s, and go there - once, for its folder is there
    // from then on.
    void MoveOldGlobes() const;
    // The file of one of them, for another program to open; empty when it is
    // not there.
    std::filesystem::path FileOf(const std::string& view, const std::string& time) const;

private:
    std::filesystem::path FolderOf(const std::string& view) const;   // empty for no view of ours

    std::filesystem::path folder_;
};

inline constexpr int kEarthKeptDays = 31;       // a picture is kept so long
inline constexpr int kEarthEveryDays = 7;       // every one, so long
inline constexpr int kEarthThinnedHours = 3;    // then one in so many hours

// "2026-12-24T160000Z.jpg" for "2026-12-24T16:00:00Z", "2026-12-23.jpg" for a
// day; and back. "" for anything else.
std::string EarthFileName(const std::string& time);
std::string EarthFileTime(const std::string& fileName);

// Of the moments kept of a view, oldest first, those to remove when the newest
// picture there is shows `now`.
std::vector<std::string> EarthTimesToDrop(const std::vector<std::string>& times, const std::string& now);

// Of the moments kept of a view, oldest first, those the card shows for a
// period (DesktopWidget::period), counted back from the newest: "day" (the
// last 24 hours; a week for a view with one picture a day), "week", or
// "month", which has one in three hours all through, so that it runs evenly.
std::vector<std::string> EarthTimesOf(const std::vector<std::string>& times, const std::string& period);

// A picture as a file to be looked at in another program: the large one
// (FetchLargeEarthPicture; `fetch` in its place in a test), put into `folder`
// under a name a person reads - "Rain and snow 2026-12-23.jpg" - where the
// newest kEarthLargeKept stay, and which is not fetched again while it is
// there. Without it - no network, no folder - the one the archive has; so too
// of a service with one size only, whose large picture that is. Empty, with
// `error`, when there is neither. Takes as long as the network: for a worker
// thread, with the view's name asked for by the caller (its words are the UI
// thread's).
inline constexpr size_t kEarthLargeKept = 20;
using EarthLargeFetch = std::function<EarthPicture(const std::string& view, const std::string& time)>;
std::filesystem::path EarthPictureToOpen(const EarthArchive& archive, const std::filesystem::path& folder,
                                         const EarthView& view, const std::string& viewName, const std::string& time,
                                         std::string& error, const EarthLargeFetch& fetch = FetchLargeEarthPicture);

// `text` with nothing in it that a file system refuses in a name.
std::string EarthNameForFile(std::string text);

// How many pictures a second they are played at: a week in about a quarter of
// a minute, a few days one by one.
double EarthMovieRate(size_t pictures);

} // namespace UltraDesktop
