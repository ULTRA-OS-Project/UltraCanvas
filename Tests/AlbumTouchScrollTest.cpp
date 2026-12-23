// Tests/AlbumTouchScrollTest.cpp
// A finger's drag scrolls UltraCanvasAlbum, as it scrolls every scroll view.
//
// The album keeps its own scroll position (it draws its tiles itself and has
// no child elements), so the application's finger-drag scrolling, which asks
// an element CanScrollByTouch / ScrollByTouch, found nothing to move: on a
// phone the grid could be scrolled only by its 6-pixel scrollbar. Every press,
// move and release here goes through the application's own dispatch, marked
// as a finger's, as the touch backends deliver them:
//   - a tap on a tile still clicks it, and scrolls nothing;
//   - a drag scrolls the grid with the finger, and clicks nothing;
//   - a drag back down scrolls back; one down at the top scrolls nothing;
//   - a mouse's drag never scrolls;
//   - a fast release flings the grid on;
//   - a drag that starts on the album's scrollbar is the bar's;
//   - in an edit mode a drag that starts on a tile reorders it, not a scroll;
//   - the Filmstrip scrolls across with a sideways drag, not with an upright one.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasAlbum.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

// The timers (a fling runs on one), which Run() would fire.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessTimers;
};

struct Harness {
    TestApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;

    void Send(UCEventType type, Point2Di at, bool finger = true) {
        UCEvent e;
        e.type = type;
        e.button = type == UCEventType::MouseMove && !finger ? UCMouseButton::NoneButton
                                                              : UCMouseButton::Left;
        e.fromTouch = finger;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = at;
        e.pointer = at;
        e.pointerGlobal = at;
        app.DispatchEvent(e);
    }

    // A press at `from`, moved to `to` in `steps` even steps `stepMs` apart,
    // and released there after `restMs`.
    void Drag(Point2Di from, Point2Di to, int steps, int stepMs, int restMs = 0, bool finger = true) {
        Send(UCEventType::MouseDown, from, finger);
        for (int i = 1; i <= steps; ++i) {
            if (stepMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(stepMs));
            Send(UCEventType::MouseMove,
                 Point2Di(from.x + (to.x - from.x) * i / steps, from.y + (to.y - from.y) * i / steps),
                 finger);
        }
        if (restMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(restMs));
        Send(UCEventType::MouseUp, to, finger);
        Frame();
    }

    void Tap(Point2Di at) {
        Send(UCEventType::MouseDown, at);
        Send(UCEventType::MouseUp, at);
        Frame();
    }

    // The timers for `ms` milliseconds, a frame at a time.
    void RunTimers(int ms) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (std::chrono::steady_clock::now() < end) {
            app.ProcessTimers();
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
    }

    void Frame() {
        for (int i = 0; i < 2; ++i) window->UpdateAndRender();
    }
};

std::shared_ptr<UltraCanvasAlbum> MakeAlbum(const std::string& id, float x, float y, AlbumLayout layout) {
    auto album = CreateAlbum(id, x, y, 300, 300);
    AlbumConfig cfg = album->GetConfig();
    cfg.layout = layout;
    cfg.sizingMode = AlbumSizingMode::ItemsPerRow;
    cfg.itemsPerRow = 3;
    cfg.targetRowHeight = 200;
    cfg.captionPlacement = AlbumCaptionPlacement::Hidden;
    cfg.actionDisplay = AlbumActionDisplay::Hidden;
    cfg.videoPosterFrames = false;
    album->SetConfig(cfg);
    // No files: every tile draws the placeholder, which is all a scroll needs.
    for (int i = 0; i < 60; ++i) {
        AlbumItem item;
        item.id = "item-" + std::to_string(i);
        item.title = "Photo " + std::to_string(i);
        item.aspectRatio = 4.0 / 3.0;
        album->AddItem(item);
    }
    return album;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Album Touch Scroll Suite"               << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("AlbumTouchScrollTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "AlbumTouchScrollTest";
    cfg.width = 800;
    cfg.height = 600;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);
    Harness h{app, window};

    auto grid = MakeAlbum("grid", 20, 20, AlbumLayout::UniformGrid);
    auto strip = MakeAlbum("strip", 400, 20, AlbumLayout::Filmstrip);
    int clicks = 0;
    int reorders = 0;
    grid->onItemClicked = [&clicks](size_t) { ++clicks; };
    grid->onItemsReordered = [&reorders](size_t, size_t) { ++reorders; };
    window->AddChild(grid);
    window->AddChild(strip);
    h.Frame();

    // The middle tile of the first row (3 per row across 300 points, 12 of
    // padding), well clear of the scrollbar on the right edge.
    const Point2Di onTile(20 + 150, 20 + 40);
    auto scrollY = [&grid] { return grid->GetScrollPosition().y; };

    // ===== A tap clicks, and scrolls nothing =====
    clicks = 0;
    h.Tap(onTile);
    TEST("a tap on a tile clicks it", clicks == 1);
    TEST("a tap scrolls nothing", scrollY() == 0);

    // ===== A drag scrolls, with the grid following the finger =====
    clicks = 0;
    h.Drag(onTile, Point2Di(onTile.x, onTile.y - 120), 12, 15, 120);
    h.RunTimers(100);   // a slow release: no fling to wait for
    const int afterDrag = scrollY();
    // The first points are the slop; the grid follows from there.
    TEST("a finger dragged up 120 points scrolls the grid about as far",
         afterDrag >= 100 && afterDrag <= 120);
    TEST("the tile the drag began on is not clicked", clicks == 0);
    std::cerr << "  (scrolled " << afterDrag << " points)" << std::endl;

    // ===== Back down =====
    h.Drag(onTile, Point2Di(onTile.x, onTile.y + 60), 6, 15, 120);
    h.RunTimers(100);
    TEST("a finger dragged down scrolls back", scrollY() < afterDrag && scrollY() > 0);
    h.Drag(onTile, Point2Di(onTile.x, onTile.y + 200), 10, 15, 120);
    h.RunTimers(100);
    TEST("a drag further down stops at the top", scrollY() == 0);

    // ===== A drag the grid cannot follow, and a mouse =====
    h.Drag(onTile, Point2Di(onTile.x, onTile.y + 80), 8, 0, 0);
    TEST("a finger moving down over a grid at its top scrolls nothing", scrollY() == 0);
    clicks = 0;
    h.Drag(onTile, Point2Di(onTile.x, onTile.y - 120), 12, 0, 0, /*finger=*/false);
    TEST("a mouse's drag scrolls nothing", scrollY() == 0);

    // ===== A fast release flings =====
    {
        h.Drag(onTile, Point2Di(onTile.x, onTile.y - 100), 10, 4, 0);
        const int atRelease = scrollY();
        h.RunTimers(150);
        const int flung = scrollY();
        TEST("a fast release flings the grid on", flung > atRelease);
        std::cerr << "  (released at " << atRelease << ", flung to " << flung << ")" << std::endl;
        h.RunTimers(1500);   // let it come to rest
    }

    // ===== The scrollbar keeps a drag that starts on it =====
    {
        // Back to the top, where the thumb sits at the top of the track.
        while (scrollY() > 0) {
            h.Drag(onTile, Point2Di(onTile.x, onTile.y + 250), 10, 15, 120);
            h.RunTimers(100);
        }
        const Point2Di onThumb(20 + 300 - 5, 20 + 8);
        // Up: the thumb is at the top already, so the bar moves nothing - a
        // scroll would have pulled the grid up.
        h.Drag(onThumb, Point2Di(onThumb.x, onThumb.y - 60), 6, 0, 0);
        TEST("a finger's drag up the scrollbar is the bar's, not a scroll", scrollY() == 0);
        h.Drag(onThumb, Point2Di(onThumb.x, onThumb.y + 40), 6, 0, 0);
        TEST("a finger's drag down the scrollbar moves the thumb with it", scrollY() > 40);
    }

    // ===== In an edit mode a drag on a tile reorders it =====
    {
        const int before = scrollY();
        grid->SetMode(AlbumMode::UserEdit);
        h.Frame();
        reorders = 0;
        h.Drag(onTile, Point2Di(onTile.x, onTile.y + 120), 12, 15, 120);
        h.RunTimers(100);
        TEST("in an edit mode a drag on a tile is no scroll", scrollY() == before);
        TEST("... and reorders the tile", reorders == 1);
        grid->SetMode(AlbumMode::Display);
        h.Frame();
    }

    // ===== The Filmstrip scrolls across =====
    {
        const Point2Di onStrip(400 + 150, 20 + 100);
        h.Drag(onStrip, Point2Di(onStrip.x, onStrip.y - 100), 10, 15, 120);
        h.RunTimers(100);
        TEST("an upright drag over the filmstrip scrolls nothing",
             strip->GetScrollPosition().x == 0 && strip->GetScrollPosition().y == 0);
        h.Drag(onStrip, Point2Di(onStrip.x - 120, onStrip.y), 12, 15, 120);
        h.RunTimers(100);
        const int across = strip->GetScrollPosition().x;
        TEST("a sideways drag scrolls the filmstrip about as far", across >= 100 && across <= 120);
        std::cerr << "  (filmstrip scrolled " << across << " points)" << std::endl;
    }

    std::cerr << "========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
