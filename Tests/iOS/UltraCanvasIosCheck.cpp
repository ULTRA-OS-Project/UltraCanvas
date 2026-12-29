// Tests/iOS/UltraCanvasIosCheck.cpp
// Audio, video and GL on iOS, inside the simulator: phase 4's exit test in
// Docs/UltraCanvas/iOSPortInvestigation.md ("a video plays") and phase 5's
// GL half (a GL context renders).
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
//     position must move. Then the same movie is closed again and again
//     while it plays, which must neither crash nor let a frame arrive after.
//   - Audio: media/audios' MP3, decoded by miniaudio and played through
//     UltraCanvasAudioPlayer: the position the output callback advances must
//     move. A machine with no audio output at all - nothing for Core Audio to
//     play to - is reported as a skip, not a pass.
//   - Sound files: a tone as AAC and Apple Lossless in .m4a, raw AAC, AIFF,
//     Ogg Vorbis and Opus has to be on the list of formats that open, and to
//     decode at its length and level - AudioToolbox, miniaudio, libvorbis and
//     opusfile, which a sysroot without them would drop without a word -,
//     and the AIFF one saved as Ogg Vorbis and as Opus (libopusenc) has to
//     open again.
//   - Spelling: the native backend (UITextChecker) must be the one in use,
//     find "recieve" wrong and offer "receive", and find "receive" right.
//   - GL (a build with ULTRACANVAS_ENABLE_GL): the framework's context
//     manager makes an OpenGL ES context through ANGLE on Metal, a
//     framebuffer is cleared to a colour and read back, and the pixel must be
//     that colour - the path every GL surface takes to the screen.
//   - The UI (Tests/iOS/UltraCanvasIosUiCheck.mm): a window of widgets
//     driven through the backend's touch, trackpad and keyboard entry points
//     - a tap clicks, a second window takes the screen and the taps and
//     gives them back, a field raises the keyboard with its traits, typing,
//     an autocorrection, a composition and Backspace reach the field, a
//     trackpad scroll moves a list - and the document picker presented and
//     cancelled, for opening and for saving.
//
// The samples are copied into the bundle's share/ (CMakeLists.txt).
// Version: 0.6.0 - the sound files: AAC, ALAC, AIFF, Ogg Vorbis, Opus; the last two saved
// Version: 0.5.0 - a video closed while it plays
// Version: 0.4.0 - the UI: touch, keyboard, trackpad scroll, document picker
// Version: 0.3.0 - spelling through UITextChecker
// Version: 0.2.0 - GL: a context through ANGLE, a cleared framebuffer read back
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasAudio.h"
#include "UltraCanvasAudioDevices.h"
#include "UltraCanvasAudioPlayer.h"
#include "UltraCanvasMediaCodecRegistry.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasVideoPlayer.h"

#include <CoreFoundation/CoreFoundation.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

#ifdef ULTRACANVAS_ENABLE_GL
#include "GL/GLContextManager.h"
#include "GL/GLFramebuffer.h"
#include "UltraCanvasGLSurface.h"   // GLSurfaceConfig
#include <GLES3/gl3.h>
#include <cstdlib>
#endif

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <thread>

using namespace UltraCanvas;

// Tests/iOS/UltraCanvasIosUiCheck.mm: the UI checks, reported through
// `check` (a verdict) and `skip`.
void RunUiChecks(const std::function<void(bool, const std::string&, const std::string&)>& check,
                const std::function<void(const std::string&, const std::string&)>& skip);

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

    // Closes the movie in the middle of its frames. They come on a thread of
    // the backend's: one being fetched as the player closed used to run on in
    // a player that was gone, which now and then ended this program after
    // "video plays" had passed.
    void CheckVideoClosing(const std::string& file) {
        constexpr int kTimes = 25;
        int played = 0;
        int late = 0;
        for (int i = 0; i < kTimes; ++i) {
            std::atomic<int> frames{0};
            std::atomic<bool> closed{false};
            std::atomic<int> after{0};
            auto player = std::make_unique<UltraCanvasVideoPlayer>();
            player->onFrameReady = [&](UCVideoFramePtr) {
                if (closed) ++after;
                ++frames;
            };
            if (!player->LoadFromFile(file)) break;
            player->Play();
            if (PumpUntil([&] { return frames >= 2; }, 15.0)) ++played;
            // A different moment between two frames each time
            std::this_thread::sleep_for(std::chrono::milliseconds(i));
            player.reset();
            closed = true;
            PumpUntil([] { return false; }, 0.05);
            late += after;
        }
        Check(played == kTimes && late == 0, "video closes while it plays",
              std::to_string(played) + " of " + std::to_string(kTimes) + " played, " + std::to_string(late) +
                  " frames after closing");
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

    // Tests/fixtures/audio-tone*: half a second or one of a sine on each of two
    // channels, at half volume - so 0.35 as a root mean square.
    void CheckSoundFile(const std::filesystem::path& folder, const char* name, double seconds) {
        const std::string file = PathToUtf8(folder / name);
        const bool listed = CanDecodeMediaFile(MediaCodecKind::Audio, file);
        const auto audio = UCAudio::LoadFromFile(file);
        if (!audio || !audio->IsValid()) {
            Check(false, std::string("sound file opens (") + name + ")", listed ? "nothing decoded" : "not on the list");
            return;
        }
        const AudioBufferInfo& info = audio->GetInfo();
        const size_t count = info.frameCount * static_cast<size_t>(info.channels);
        double sum = 0.0;
        for (size_t i = 0; i < count; ++i) {
            double v = 0.0;
            if (info.sampleType == AudioSampleType::PCM_F32) {
                v = reinterpret_cast<const float*>(audio->GetData())[i];
            } else if (info.sampleType == AudioSampleType::PCM_S16) {
                v = reinterpret_cast<const int16_t*>(audio->GetData())[i] / 32768.0;
            }
            sum += v * v;
        }
        const double level = count > 0 ? std::sqrt(sum / static_cast<double>(count)) : 0.0;
        Check(listed && info.channels == 2 && std::fabs(info.durationSeconds - seconds) < 0.15 &&
                  std::fabs(level - 0.35) < 0.07,
              std::string("sound file opens (") + name + ")",
              Seconds(info.durationSeconds) + ", " + std::to_string(info.channels) + " channels at " +
                  std::to_string(info.sampleRate) + " Hz, level " + std::to_string(level) +
                  (listed ? "" : ", not on the list"));
    }

    // The tone saved in a format this build writes, and opened again.
    void CheckSoundSaving(const std::filesystem::path& folder, const char* name) {
        const std::filesystem::path saved = std::filesystem::temp_directory_path() / name;
        std::error_code ec;
        std::filesystem::remove(saved, ec);
        const auto audio = UCAudio::LoadFromFile(PathToUtf8(folder / "audio-tone.aiff"));
        const bool written = audio && audio->SaveToFile(PathToUtf8(saved));
        Check(written, std::string("sound file is saved (") + name + ")", written ? "" : "not written");
        if (written) CheckSoundFile(saved.parent_path(), name, 0.5);
        std::filesystem::remove(saved, ec);
    }

    void CheckSpelling() {
        UltraCanvasSpellChecker& spelling = UltraCanvasSpellChecker::Instance();
        spelling.Initialize();
        const std::string backend = spelling.GetBackendName();
        const bool english = spelling.SetLanguage("en_US") || spelling.SetLanguage("en");
        const bool wrongFound = !spelling.IsCorrect("recieve");
        const std::vector<std::string> offers = spelling.GetSuggestions("recieve", 8);
        const bool offered = std::find(offers.begin(), offers.end(), "receive") != offers.end();
        const bool rightKept = spelling.IsCorrect("receive");
        std::string listed;
        for (const std::string& offer : offers) listed += (listed.empty() ? "" : ", ") + offer;
        Check(backend == "UITextChecker" && english && wrongFound && offered && rightKept,
              "spelling (" + backend + ", " + spelling.GetLanguage() + ")",
              std::string(wrongFound ? "recieve wrong" : "recieve RIGHT") + ", offers [" + listed + "], " +
                  (rightKept ? "receive right" : "receive WRONG"));
    }

#ifdef ULTRACANVAS_ENABLE_GL
    void CheckGl() {
        std::unique_ptr<GLContextManager> context = GLContextManager::Create();
        if (!context) {
            Check(false, "GL context", "this build has no context manager");
            return;
        }
        GLSurfaceConfig config;
        config.samples = 0;
        if (!context->Initialize(config) || !context->MakeCurrent()) {
            Check(false, "GL context", "EGL (ANGLE) did not give one");
            return;
        }
        const char* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        const std::string name = renderer ? renderer : "?";

        // 51, 102, 153: a colour no default or error state produces.
        constexpr int kSize = 64;
        GLFramebuffer framebuffer;
        bool ok = framebuffer.Create(kSize, kSize, config);
        if (ok) {
            framebuffer.Bind();
            glViewport(0, 0, kSize, kSize);
            glClearColor(0.2f, 0.4f, 0.6f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            glFinish();
        }
        PixelBuffer pixels;
        ok = ok && framebuffer.ReadPixels(pixels, PixelFormat::RGBA8()) && pixels.IsValid();
        int red = -1, green = -1, blue = -1;
        if (ok) {
            const auto* first = static_cast<const uint8_t*>(pixels.data);
            red = first[0];
            green = first[1];
            blue = first[2];
        }
        const bool right = ok && std::abs(red - 51) <= 2 && std::abs(green - 102) <= 2 &&
                           std::abs(blue - 153) <= 2;
        Check(right, "GL draws (" + name + ")",
              ok ? "pixel " + std::to_string(red) + "," + std::to_string(green) + "," +
                       std::to_string(blue) + ", want 51,102,153"
                 : "no framebuffer to read");
        context->ReleaseCurrent();
        context->Cleanup();
    }
#endif

} // namespace

extern "C" int ultracanvas_app_main(int argc, char** argv) {
    // The bundle's share/, beside the executable (as GetResourcesDir has it).
    const std::filesystem::path bundle =
        argc > 0 ? PathFromUtf8(argv[0]).parent_path() : std::filesystem::path();
    const std::filesystem::path share = bundle / "share" / "media";

    CheckVideo(PathToUtf8(share / "videos" / "sample.mp4"));
    CheckVideoClosing(PathToUtf8(share / "videos" / "sample.mp4"));
    CheckAudio(PathToUtf8(share / "audios" / "sample.mp3"));
    CheckSoundFile(share / "audios", "audio-tone.m4a", 1.0);
    CheckSoundFile(share / "audios", "audio-tone-alac.m4a", 0.5);
    CheckSoundFile(share / "audios", "audio-tone.aac", 1.0);
    CheckSoundFile(share / "audios", "audio-tone.aiff", 0.5);
    CheckSoundFile(share / "audios", "audio-tone.ogg", 1.0);
    CheckSoundFile(share / "audios", "audio-tone.opus", 1.0);
    CheckSoundSaving(share / "audios", "saved-tone.ogg");
    CheckSoundSaving(share / "audios", "saved-tone.opus");
    CheckSpelling();
#ifdef ULTRACANVAS_ENABLE_GL
    CheckGl();
#endif
    RunUiChecks(Check, [](const std::string& what, const std::string& detail) {
        Report("SKIP", what, detail);
    });

    std::printf("UltraCanvasIosCheck: %s (%d failed)\n", g_failures == 0 ? "passed" : "FAILED",
                g_failures);
    std::fflush(stdout);
    // `simctl launch --console-pty` forwards the output through a pty that
    // closes with the process: an exit straight after the last lines can
    // lose them, verdict and all. Give it a second to drain.
    PumpUntil([] { return false; }, 1.0);
    return g_failures == 0 ? 0 : 1;
}
