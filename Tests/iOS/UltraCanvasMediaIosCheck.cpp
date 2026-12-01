// Tests/iOS/UltraCanvasMediaIosCheck.cpp
// Audio and video on iOS, played inside the simulator: phase 4's exit test in
// Docs/UltraCanvas/iOSPortInvestigation.md ("a video plays").
//
// An app, not a command-line program: the audio session, which decides
// whether an iOS process may play sound, belongs to an app, and the framework's
// iOS main() (OS/iOS/UltraCanvasiOSMain.mm) starts this file's
// ultracanvas_app_main() as it starts an application's, and ends the process
// with what it returns. .github/workflows/ios-build.yml launches it on a
// booted simulator, reads its output and fails on the last line unless it says
// "passed".
//
//   - Video: media/videos' sample, played through UltraCanvasVideoPlayer (the
//     AVFoundation backend): frames of the movie's size must arrive, and the
//     position must move.
//   - Audio: media/audios' MP3, decoded by miniaudio and played through
//     UltraCanvasAudioPlayer: the position the output callback advances must
//     move. A machine with no audio output at all - nothing for Core Audio to
//     play to - is reported as a skip, not a pass.
//
// Both samples are copied into the bundle's share/ (CMakeLists.txt).
// Version: 0.1.0
// Last Modified: 2026-12-01
// Author: UltraCanvas Framework

#include "UltraCanvasAudioDevices.h"
#include "UltraCanvasAudioPlayer.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasVideoPlayer.h"

#include <CoreFoundation/CoreFoundation.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>

using namespace UltraCanvas;

namespace {

    int g_failures = 0;

    void Report(const char* verdict, const std::string& what, const std::string& detail) {
        std::printf("%s %s%s%s\n", verdict, what.c_str(), detail.empty() ? "" : ": ", detail.c_str());
        std::fflush(stdout);
    }
    void Check(bool ok, const std::string& what, const std::string& detail) {
        Report(ok ? "PASS" : "FAIL", what, detail);
        if (!ok) ++g_failures;
    }

    // Runs the main run loop (where AVFoundation posts its notifications)
    // until `done` says so or `seconds` have passed; whether `done` did.
    bool PumpUntil(const std::function<bool()>& done, double seconds) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (std::chrono::steady_clock::now() < end) {
            if (done()) return true;
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
        }
        return done();
    }

    std::string Seconds(double s) {
        char text[32];
        std::snprintf(text, sizeof text, "%.2f s", s);
        return text;
    }

    void CheckVideo(const std::string& file) {
        UltraCanvasVideoPlayer player;
        std::atomic<int> frames{0};
        std::atomic<int> width{0}, height{0};
        std::atomic<bool> failed{false};
        std::string error;
        player.onFrameReady = [&](UCVideoFramePtr frame) {
            if (!frame || !frame->IsValid()) return;
            width = frame->GetWidth();
            height = frame->GetHeight();
            ++frames;
        };
        player.onError = [&](const std::string& message) {
            error = message;
            failed = true;
        };

        if (!player.LoadFromFile(file)) {
            Check(false, "video loads", player.GetLastError());
            return;
        }
        player.Play();
        const bool played = PumpUntil([&] { return frames >= 30 || failed; }, 30.0);
        const double position = player.GetPosition();
        player.Stop();
        Check(played && !failed && width > 0 && height > 0 && position > 0.2,
              "video plays (" + PathToUtf8(PathFromUtf8(file).filename()) + ")",
              failed ? error
                     : std::to_string(frames.load()) + " frames of " + std::to_string(width.load()) +
                           "x" + std::to_string(height.load()) + ", at " + Seconds(position) +
                           " of " + Seconds(player.GetDuration()));
    }

    void CheckAudio(const std::string& file) {
        if (!UltraCanvasAudioDevices::IsAvailable()) {
            Check(false, "audio backend", "not compiled in");
            return;
        }
        const auto outputs = UltraCanvasAudioDevices::ListOutputDevices();
        std::printf("audio backend: %s, %zu output device(s)\n",
                    UltraCanvasAudioDevices::GetBackendName().c_str(), outputs.size());
        for (const auto& device : outputs) std::printf("  output: %s\n", device.name.c_str());
        if (outputs.empty()) {
            Report("SKIP", "audio plays", "no audio output on this machine to play to");
            return;
        }

        UltraCanvasAudioPlayer player;
        if (!player.LoadFromFile(file)) {
            Check(false, "audio loads", player.GetLastError());
            return;
        }
        if (!player.Play()) {
            Check(false, "audio plays", player.GetLastError());
            return;
        }
        const bool moved = PumpUntil([&] { return player.GetPosition() > 0.5; }, 15.0);
        const double position = player.GetPosition();
        player.Stop();
        Check(moved, "audio plays (" + PathToUtf8(PathFromUtf8(file).filename()) + ")",
              "at " + Seconds(position) + " of " + Seconds(player.GetDuration()));
    }

} // namespace

extern "C" int ultracanvas_app_main(int argc, char** argv) {
    // The bundle's share/, beside the executable (as GetResourcesDir has it).
    const std::filesystem::path bundle =
        argc > 0 ? PathFromUtf8(argv[0]).parent_path() : std::filesystem::path();
    const std::filesystem::path share = bundle / "share" / "media";

    CheckVideo(PathToUtf8(share / "videos" / "sample.mp4"));
    CheckAudio(PathToUtf8(share / "audios" / "sample.mp3"));

    std::printf("UltraCanvasMediaIosCheck: %s (%d failed)\n", g_failures == 0 ? "passed" : "FAILED",
                g_failures);
    std::fflush(stdout);
    return g_failures == 0 ? 0 : 1;
}
