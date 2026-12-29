// Apps/UltraDesktop/ui/UltraDesktopEarthMovie.h
// The kept pictures of the Earth (UltraDesktopEarthArchive.h) as a video file:
// one after the other at EarthMovieRate, encoded by VideoFX's frame recorder -
// WebM with VP9 by default, or any video type this build writes, by the
// file's name. Under each picture is a line with the moment it shows and who
// took it: the services' terms ask for their name wherever the pictures go.
//
// A build without VideoFX, or with one that has no encoder, writes none
// (Available).
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopEarthArchive.h"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas { struct FileDialogOptions; }

namespace UltraDesktop {

struct EarthMovieRequest {
    EarthArchive archive;
    std::string view;                     // EarthView::id
    std::vector<std::string> times;       // the pictures, in the order they are shown
    std::vector<std::string> captions;    // the line under each
    std::string path;                     // the file to write; its name says which type
};

// Writes it on the calling thread. `progress` is called with 0..1 and stops it
// by returning false. The file is written beside its place and moved there
// when complete, so a movie that failed or was stopped leaves none, and keeps
// the one it was to replace. False with `error` - "" when it was stopped.
bool WriteEarthMovie(const EarthMovieRequest& request, const std::function<bool(double)>& progress,
                     std::string& error);

// The same on a thread of its own, which ends with this.
class EarthMovie {
public:
    enum class State { Writing, Written, Failed, Stopped };

    // Whether this build writes movies at all; the types it writes, for a Save
    // dialog; and the type offered first ("webm").
    static bool Available();
    static void AddSaveTypes(UltraCanvas::FileDialogOptions& options);
    static std::string UsualType();

    // `changed` runs on the UI thread when Progress() is a percent further and
    // at the end - never after this is gone.
    EarthMovie(EarthMovieRequest request, std::function<void()> changed);
    // Stops it and waits for it: no longer than one picture takes.
    ~EarthMovie();
    EarthMovie(const EarthMovie&) = delete;
    EarthMovie& operator=(const EarthMovie&) = delete;

    void Stop() { stop_.store(true); }
    State GetState() const { return state_.load(); }
    double Progress() const { return progress_.load(); }
    const std::string& Path() const { return request_.path; }
    // Why it failed; "" before the end.
    std::string Error() const;

private:
    void Changed();

    EarthMovieRequest request_;
    std::shared_ptr<std::function<void()>> changed_;   // the posted calls hold it weakly
    std::atomic<bool> stop_{false};
    std::atomic<State> state_{State::Writing};
    std::atomic<double> progress_{0};
    mutable std::mutex mutex_;
    std::string error_;
    std::thread thread_;       // the last member: it ends before the others go
};

} // namespace UltraDesktop
