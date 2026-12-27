// Tests/MediaViewerSwipeTest.cpp
// Swiping to the next photo in the media viewer, and the list whose files
// are fetched when they are reached (SetFilesOnRequest).
//
// Every press, move and release goes through the application's own dispatch,
// marked as a finger's, as a phone's backend delivers them:
//   - the picture follows the finger, its neighbour is decoded beside it, and
//     let go far enough - or flicked - the next one is on show; short of that
//     it springs back;
//   - the first and the last do not go round;
//   - a finger's tap, a drag up or down and a second finger turn nothing; a
//     mouse's click still does, and a mouse's drag never swipes;
//   - a zoomed picture is moved by the finger, not turned;
//   - a drag on the toolbar turns nothing;
//   - a second swipe while the first still slides on counts;
//   - on request: only the file on show and its neighbours are asked for, a
//     late answer shows once it comes, one for a list that was replaced is
//     dropped, and a file that is gone is said and can be swiped past.
//
// MEDIAVIEWER_TEST_SHOT=<file.png> writes a picture of a swipe half way (with
// ImageMagick's `import`) - for looking, not for checking.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasMediaViewer.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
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

// A photo of one colour with a lighter band, as a PPM.
std::string WritePhoto(const fs::path& folder, int number, int w, int h) {
    const fs::path path = folder / ("photo" + std::to_string(number) + ".ppm");
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << w << " " << h << "\n255\n";
    const unsigned char base[3] = { static_cast<unsigned char>(60 + number * 37 % 150),
                                    static_cast<unsigned char>(60 + number * 71 % 150),
                                    static_cast<unsigned char>(60 + number * 113 % 150) };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (const unsigned char c : base)
                out.put(static_cast<char>(y / 40 % 5 == number % 5 ? c + 40 : c));
    return PathToUtf8(path);
}

struct Bench {
    TestApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;
    std::shared_ptr<UltraCanvasMediaViewer> viewer;

    UltraCanvasMediaSurface& Surface() {
        return *dynamic_cast<UltraCanvasMediaSurface*>(viewer->FindChildById("MV_Surface"));
    }
    double Slide() { return Surface().GetSlideOffset(); }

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
    void Frame() {
        for (int i = 0; i < 2; ++i) window->UpdateAndRender();
    }
    void Send(UCEventType type, Point2Di at, bool finger = true, int fingers = 1) {
        UCEvent e;
        e.type = type;
        e.button = UCMouseButton::Left;
        e.fromTouch = finger;
        e.touchPointCount = finger ? fingers : 0;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = e.pointer = e.pointerGlobal = at;
        app.DispatchEvent(e);
    }
    // From `from` by (dx, dy) in `steps` moves, each `stepMs` apart; rests
    // `restMs` before it lifts, or stays down.
    Point2Di Drag(Point2Di from, int dx, int dy, int restMs, bool lift = true, bool finger = true,
                  int steps = 10, int stepMs = 8) {
        Send(UCEventType::MouseDown, from, finger);
        Point2Di at = from;
        for (int i = 1; i <= steps; ++i) {
            Pump(stepMs);
            at = Point2Di(from.x + dx * i / steps, from.y + dy * i / steps);
            Send(UCEventType::MouseMove, at, finger);
        }
        if (restMs > 0) Pump(restMs);
        if (lift) Send(UCEventType::MouseUp, at, finger);
        return at;
    }
    bool Settled() {
        return Until([this] { return Slide() == 0.0; }, 2000);
    }
};

} // namespace

int main() {
    std::cout << "MediaViewerSwipeTest\n";
    if (!std::getenv("DISPLAY")) return Skip("there is no DISPLAY");
    TestApplication app;
    if (!app.Initialize("MediaViewerSwipeTest")) return Skip("the application would not initialise");
    WindowConfig cfg;
    cfg.title = "MediaViewerSwipeTest";
    cfg.width = 480;
    cfg.height = 800;
    auto window = CreateWindow(cfg);
    if (!window) return Skip("the window could not be created");
    auto viewer = CreateMediaViewer("Viewer", 0, 0, 480, 800);
    // Stretched to the window, as UltraCanvasMediaViewerWindow does.
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    viewer->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    window->AddChild(viewer);
    window->Show();
    Bench b{ app, window, viewer };

    const fs::path folder = fs::temp_directory_path() /
            ("mediaviewer-swipe-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    std::vector<std::string> photos;
    for (int i = 0; i < 5; ++i) photos.push_back(WritePhoto(folder, i, i % 2 ? 600 : 300, i % 2 ? 300 : 500));

    viewer->SetFiles(photos, 1);
    b.Frame();
    const Rect2Df view = b.Surface().GetBoundsInWindow();
    Check(view.width == 480.0f, "the display is as wide as a phone's window, however long the toolbar is");
    const Point2Di mid(static_cast<int>(view.x + view.width / 2), static_cast<int>(view.y + view.height / 2));
    const int width = static_cast<int>(view.width);
    auto index = [&] { return static_cast<int>(viewer->GetCurrentIndex()); };

    std::cout << "\nThe picture follows the finger\n";
    Check(viewer->CanSwipe(), "with several files a fitted picture can be swiped");
    Check(!viewer->IsNeighbourReady(1), "nothing is decoded ahead before a finger is in use");
    const int half = -width / 2;
    Point2Di at = b.Drag(Point2Di(mid.x + width / 4, mid.y), half, 6, 80, false);
    Check(b.Slide() < half * 0.8 && b.Slide() >= half, "the picture went with it");
    Check(index() == 1, "and is still the one on show");
    Check(b.Until([&] { return viewer->IsNeighbourReady(1) && viewer->IsNeighbourReady(-1); }),
          "both neighbours are decoded");
    b.Frame();
    if (const char* shot = std::getenv("MEDIAVIEWER_TEST_SHOT")) {
        // Twice more: without an event loop a frame reaches the display with
        // the next one.
        for (int i = 0; i < 2; ++i) {
            window->RequestRedraw();
            b.Frame();
        }
        const std::string command = "import -window root '" + std::string(shot) + "'";
        if (std::system(command.c_str()) != 0) std::cout << "  (no picture: " << command << ")\n";
    }
    b.Send(UCEventType::MouseUp, at);
    Check(b.Slide() != 0.0 && index() == 1, "let go, it slides on");
    Check(b.Settled() && index() == 2, "to the next file");
    Check(b.Until([&] { return viewer->IsNeighbourReady(1); }), "whose own next one is made ready");

    std::cout << "\nBack, not far enough, and a flick\n";
    b.Drag(mid, width / 2, 0, 80);
    Check(b.Settled() && index() == 1, "a swipe to the right is the previous file");
    b.Drag(mid, -width / 6, 0, 80);
    Check(b.Settled() && index() == 1, "let go early it springs back");
    b.Drag(mid, -width / 6, 0, 0, true, true, 5, 6);
    Check(b.Settled() && index() == 2, "a short flick turns");
    // Far to the left, then quickly back.
    at = b.Drag(mid, -width / 2, 0, 120, false);
    for (int i = 1; i <= 5; ++i) {
        b.Pump(6);
        b.Send(UCEventType::MouseMove, Point2Di(at.x + i * 12, at.y));
    }
    b.Send(UCEventType::MouseUp, Point2Di(at.x + 60, at.y));
    Check(b.Settled() && index() == 2, "a flick back takes it back");

    std::cout << "\nThe ends\n";
    viewer->GoTo(4, false);
    at = b.Drag(mid, -width / 2, 0, 80, false);
    Check(b.Slide() < 0.0 && b.Slide() > -width / 4.0, "the last file follows a little");
    b.Send(UCEventType::MouseUp, at);
    Check(b.Settled() && index() == 4, "and does not go round");
    viewer->GoTo(0, false);
    b.Drag(mid, width / 2, 0, 80);
    Check(b.Settled() && index() == 0, "nor does the first");

    std::cout << "\nWhat is no swipe\n";
    viewer->GoTo(2, false);
    b.Send(UCEventType::MouseDown, mid);
    b.Send(UCEventType::MouseUp, mid);
    b.Pump(30);
    Check(index() == 2, "a finger's tap turns nothing");
    b.Drag(mid, 10, 200, 80);
    Check(b.Slide() == 0.0 && index() == 2, "nor does a drag down");
    b.Send(UCEventType::MouseDown, mid);
    b.Send(UCEventType::MouseUp, mid, true, 2);   // a second finger landed
    b.Pump(30);
    Check(index() == 2, "nor a second finger beside the first");
    at = b.Drag(mid, -width / 2, 0, 0, false);
    b.Send(UCEventType::MouseUp, at, true, 2);
    Check(b.Settled(), "a second finger in the middle of a swipe lets the picture settle");
    viewer->GoTo(2, false);
    const Rect2Df bar = viewer->FindChildById("MV_Toolbar") ? viewer->FindChildById("MV_Toolbar")->GetBoundsInWindow()
                                                            : Rect2Df();
    Check(bar.height > 0, "(the toolbar is there)");
    b.Drag(Point2Di(static_cast<int>(bar.x + bar.width - 8), static_cast<int>(bar.y + bar.height / 2)),
           -width / 2, 0, 80);
    Check(b.Slide() == 0.0 && index() == 2, "nor a drag along the toolbar");
    viewer->GoTo(2, false);
    b.Drag(mid, -width / 2, 0, 80, true, false);
    Check(b.Slide() == 0.0 && index() == 2, "a mouse's drag does not swipe");
    b.Send(UCEventType::MouseDown, mid, false);
    b.Send(UCEventType::MouseUp, mid, false);
    Check(index() == 3, "and its click still turns to the next file");

    std::cout << "\nZoomed in\n";
    viewer->GoTo(2, false);
    b.Surface().ZoomBy(2.0);
    Check(!viewer->CanSwipe(), "a zoomed picture is not swiped");
    b.Drag(mid, -width / 2, 0, 80);
    Check(b.Slide() == 0.0 && index() == 2, "the finger moves it instead");
    b.Surface().ResetView();
    Check(viewer->CanSwipe(), "fitted again, it can be");

    std::cout << "\nOne after the other\n";
    viewer->GoTo(0, false);
    b.Drag(mid, -width / 2, 0, 0);
    Check(index() == 0 && b.Slide() != 0.0, "the first is still sliding");
    b.Drag(mid, -width / 2, 0, 0);
    Check(b.Settled() && index() == 2, "and a second swipe counts too");
    viewer->GoTo(1, false);
    b.Drag(mid, -width / 2, 0, 0);
    viewer->GoTo(4, false);
    b.Pump(300);
    Check(index() == 4 && b.Slide() == 0.0, "a file asked for meanwhile wins");
    viewer->SetFiles({ photos[0] }, 0);
    Check(!viewer->CanSwipe(), "one file alone is not swiped");

    std::cout << "\nFiles on request\n";
    std::map<size_t, int> asked;
    std::map<size_t, std::function<void(const std::string&)>> waiting;
    bool atOnce = true;
    auto request = [&](size_t i, std::function<void(const std::string&)> ready) {
        ++asked[i];
        if (!atOnce) waiting[i] = std::move(ready);
        else ready(i == 503 ? std::string() : photos[i % photos.size()]);
    };
    viewer->SetFilesOnRequest(20000, 500, request, photos[0]);
    b.Until([&] { return viewer->IsNeighbourReady(1) && viewer->IsNeighbourReady(-1); });
    Check(viewer->GetCount() == 20000 && index() == 500 && viewer->GetCurrentPath() == photos[0], "the first is shown");
    Check(asked.size() == 2 && asked.count(499) && asked.count(501), "only its neighbours are asked for");
    b.Drag(mid, -width / 2, 0, 80);
    Check(b.Settled() && index() == 501 && viewer->GetCurrentPath() == photos[1], "a swipe shows the next");
    Check(asked.size() == 3 && asked.count(502) && asked[501] == 1, "and asks for one more, none twice");
    viewer->GoTo(502, false);
    b.Drag(mid, -width / 2, 0, 80);
    Check(b.Settled() && index() == 503 && viewer->GetCurrentPath().empty() && !viewer->IsLoading(),
          "a file that is gone is reached");
    Check(b.Surface().GetEmptyText().find("cannot be opened") != std::string::npos, "and said");
    b.Drag(mid, -width / 2, 0, 80);
    Check(b.Settled() && index() == 504 && viewer->GetCurrentPath() == photos[4], "and swiped past");

    atOnce = false;
    viewer->GoTo(900, false);
    Check(viewer->IsLoading() && viewer->GetCurrentPath().empty(), "one not fetched yet turns the ring");
    Check(waiting.count(900) && waiting.size() == 1, "and is asked for before its neighbours");
    waiting[900](photos[3]);
    Check(!viewer->IsLoading() && viewer->GetCurrentPath() == photos[3], "it shows when it comes");
    viewer->GoTo(950, false);
    auto late = waiting[950];
    viewer->SetFiles(photos, 0);
    late(photos[4]);
    Check(viewer->GetCount() == photos.size() && viewer->GetCurrentPath() == photos[0],
          "an answer for a list that was replaced is dropped");
    viewer->SetFilesOnRequest(20, 3, request, photos[0]);
    late = nullptr;
    auto held = waiting;
    window->RemoveChild(viewer);
    b.viewer.reset();
    viewer.reset();
    for (auto& [i, ready] : held) ready(photos[0]);
    b.Pump(50);
    Check(true, "and answers after the viewer's end do nothing");

    window->Close();
    std::error_code ec;
    fs::remove_all(folder, ec);
    std::cout << "\n" << (g_checks - g_failures) << "/" << g_checks << " passed\n";
    return g_failures ? 1 : 0;
}
