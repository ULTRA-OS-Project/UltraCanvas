// Tests/MediaViewerVideoEndTest.cpp
// What happens when a video runs to its end.
//
// The decoder reports the end from a thread of its own. A media viewer that
// moves on to the next clip changes its window and closes that decoder. Done
// from inside the report, the window is changed from a thread that is not its
// own, and a decoder that waits for its thread (Android's) waits for itself.
// So the end reaches the player's listeners on the UI thread, from the event
// loop:
//   - the viewer goes through a list of clips and round to the first again
//     (Auto-replay), and through a slideshow of them;
//   - a listener may load the next clip, or destroy the player;
//   - an end that is no longer about what is loaded does not come: another
//     clip was loaded, the clip was closed, it was played again, or the player
//     is gone.
//
// The clips are a codec of the test's own, so no video backend is needed.
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "../UltraCanvas/libspecific/Video/VideoCodecPlugin.h"
#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasMediaCodecRegistry.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasVideoPlayerElement.h"
#include "UltraCanvasWindow.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    ++g_checks;
    if (!condition) ++g_failures;
}

class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
};

int Skip(const std::string& why) {
    if (DisplayTest::DisplayRequired()) {
        std::cout << "FAIL: a display was required, and " << why << "\n";
        return 1;
    }
    std::cout << "SKIP: " << why << "\n";
    return 0;
}

// ----- a clip that ends -----
constexpr int kWidth = 32, kHeight = 24;
bool endsByItself = false;              // a played clip ends after a moment
std::atomic<bool> closedByItsOwnThread{false};
class EndingSession;
EndingSession* current = nullptr;       // the decoder open now

class EndingSession : public IVideoDecodeSession {
public:
    EndingSession() {
        info.width = kWidth;
        info.height = kHeight;
        info.frameRate = 25.0;
        info.duration = 1.0;
        current = this;
    }
    ~EndingSession() override {
        if (current == this) current = nullptr;
        if (worker.joinable() && worker.get_id() == std::this_thread::get_id()) {
            // A decoder that waits for its thread would wait for itself here
            closedByItsOwnThread = true;
            worker.detach();
            return;
        }
        Join();
    }
    // The end, reported from a thread that is through by the time this returns
    void End() {
        Join();
        worker = std::thread([ended = onEnded] { if (ended) ended(); });
        Join();
    }

    bool Play() override {
        Join();
        if (!endsByItself) return true;
        worker = std::thread([this] {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            auto ended = onEnded;
            if (ended) ended();
        });
        return true;
    }
    bool Pause() override { return true; }
    bool Stop() override { Join(); return true; }
    bool Seek(double seconds) override { position = seconds; return true; }
    double GetPosition() const override { return position; }
    double GetDuration() const override { return info.duration; }
    const VideoStreamInfo& GetStreamInfo() const override { return info; }
    void SetVolume(float) override {}
    void SetMute(bool) override {}
    void SetLoop(bool) override {}
    void SetPlaybackRate(float) override {}

private:
    void Join() {
        if (worker.joinable() && worker.get_id() != std::this_thread::get_id()) worker.join();
    }
    VideoStreamInfo info;
    double position = 0.0;
    std::thread worker;
};

void RegisterClips() {
    MediaCodecRegistration codec;
    codec.extension = "ucend";
    codec.description = "UltraCanvas test clip";
    codec.kind = MediaCodecKind::Video;
    codec.provider = "MediaViewerVideoEndTest";
    RegisterVideoCodecPlugin(codec, [](const std::string&, const VideoDecodeOptions&) -> std::unique_ptr<IVideoDecodeSession> {
        return std::make_unique<EndingSession>();
    });
}

struct Bench {
    TestApplication& app;
    void Pump(int ms) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        do {
            app.ProcessPostedTasks();
            app.ProcessTimers();
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        } while (std::chrono::steady_clock::now() < end);
    }
    bool Until(const std::function<bool()>& done, int ms = 5000) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (!done() && std::chrono::steady_clock::now() < end) Pump(4);
        return done();
    }
};

void TestPlayer(Bench& b, const std::vector<std::string>& clips) {
    std::cout << "\nThe player's end\n";
    endsByItself = false;
    const std::thread::id ui = std::this_thread::get_id();
    auto player = std::make_shared<UltraCanvasVideoPlayerElement>("player", 0, 0, 320, 200);
    int ends = 0;
    std::thread::id where;
    player->onEnded = [&] { ++ends; where = std::this_thread::get_id(); };

    player->LoadFromFile(clips[0]);
    player->Play();
    Check(current != nullptr, "the clip is open");
    if (!current) return;
    current->End();
    Check(ends == 0, "is not said on the decoder's thread");
    b.Pump(20);
    Check(ends == 1 && where == ui, "but once, on the UI thread");
    player->Play();
    current->End();
    b.Pump(20);
    Check(ends == 2, "and again when the clip was played again");

    std::cout << "\nAn end that came too late\n";
    player->Play();
    current->End();
    player->LoadFromFile(clips[1]);
    b.Pump(20);
    Check(ends == 2, "another clip was loaded: its listeners do not hear of the old one's end");
    current->End();
    player->Unload();
    b.Pump(20);
    Check(ends == 2, "the clip was closed");
    player->LoadFromFile(clips[0]);
    player->Play();
    current->End();
    player->Play();
    b.Pump(20);
    Check(ends == 2, "it was played again before that");
    current->End();
    player.reset();
    b.Pump(20);
    Check(ends == 2, "the player is gone");

    std::cout << "\nWhat a listener may do\n";
    player = std::make_shared<UltraCanvasVideoPlayerElement>("player", 0, 0, 320, 200);
    size_t at = 0;
    player->onEnded = [&] {
        at = (at + 1) % clips.size();
        player->LoadFromFile(clips[at]);
        player->Play();
    };
    player->LoadFromFile(clips[0]);
    player->Play();
    for (int i = 0; i < 4; ++i) {
        current->End();
        b.Pump(10);
    }
    Check(at == 4 % clips.size() && !closedByItsOwnThread, "load the next clip");
    player->onEnded = [&] { player.reset(); };
    current->End();
    b.Pump(20);
    Check(!player && !current && !closedByItsOwnThread, "destroy the player");
}

#ifdef ULTRACANVAS_ENABLE_VIDEO      // else the viewer has no player in it
void TestViewer(Bench& b, const std::vector<std::string>& clips) {
    std::cout << "\nThe media viewer\n";
    endsByItself = true;
    WindowConfig cfg;
    cfg.title = "MediaViewerVideoEndTest";
    cfg.width = 640;
    cfg.height = 480;
    auto window = CreateWindow(cfg);
    auto viewer = CreateMediaViewer("Viewer", 0, 0, 640, 480);
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    viewer->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    window->AddChild(viewer);
    window->Show();

    const std::thread::id ui = std::this_thread::get_id();
    std::vector<std::string> shown;
    std::atomic<bool> elsewhere{false};
    viewer->onCurrentFileChanged = [&](const std::string& path) {
        if (std::this_thread::get_id() != ui) { elsewhere = true; return; }
        shown.push_back(path);
    };
    viewer->SetAutoReplay(true);
    viewer->SetFiles(clips, 0);
    viewer->PlaySlideshow();
    Check(viewer->GetCount() == clips.size(), "takes the clips");
    const bool round = b.Until([&] {
        return elsewhere || closedByItsOwnThread || shown.size() > clips.size() + 1;
    });
    Check(!elsewhere && !closedByItsOwnThread, "goes on to the next clip on the UI thread");
    bool inOrder = round && shown.size() > clips.size();
    for (size_t i = 0; inOrder && i < shown.size(); ++i) inOrder = shown[i] == clips[i % clips.size()];
    Check(inOrder, "one after the other, and round to the first again");

    viewer->onCurrentFileChanged = nullptr;
    viewer->SetAutoReplay(false);
    viewer->SetFiles(clips, 0);
    viewer->PlaySlideshow();
    Check(b.Until([&] { return !viewer->IsSlideshowPlaying(); }), "without Auto-replay a slideshow stops");
    Check(viewer->GetCurrentIndex() + 1 == clips.size(), "at the last clip");

    // A clip is playing, or has just ended, when the viewer goes
    viewer->SetAutoReplay(true);
    viewer->SetFiles(clips, 0);
    viewer->PlaySlideshow();
    b.Pump(10);
    window->RemoveChild(viewer);
    viewer.reset();
    b.Pump(50);
    Check(!closedByItsOwnThread, "and one that is destroyed while a clip plays hears no more of it");
    window->Close();
    b.Pump(10);
}
#endif

} // namespace

int main() {
    std::cout << "MediaViewerVideoEndTest\n";
    if (!std::getenv("DISPLAY")) return Skip("there is no DISPLAY");
    TestApplication app;
    if (!app.Initialize("MediaViewerVideoEndTest")) return Skip("the application would not initialise");
    RegisterClips();

    const fs::path folder = fs::temp_directory_path() /
            ("mediaviewer-videoend-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    std::vector<std::string> clips;
    for (int i = 0; i < 3; ++i) {
        const fs::path path = folder / ("clip" + std::to_string(i) + ".ucend");
        std::ofstream(path, std::ios::binary) << "a clip of the test's own";
        clips.push_back(PathToUtf8(path));
    }

    Bench b{ app };
    TestPlayer(b, clips);
#ifdef ULTRACANVAS_ENABLE_VIDEO
    TestViewer(b, clips);
#endif

    std::error_code ec;
    fs::remove_all(folder, ec);
    std::cout << "\n" << (g_checks - g_failures) << "/" << g_checks << " passed\n";
    return g_failures ? 1 : 0;
}
