// Tests/AlbumTouchScrollTest.cpp
// A finger's drag scrolls UltraCanvasAlbum, as it scrolls every scroll view,
// and two fingers pinched change its items per row.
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
//   - the Filmstrip scrolls across with a sideways drag, not with an upright one;
//   - a pinch changes the items per row, within the limits, and the item
//     between the fingers stays there; it clicks nothing, does nothing while
//     it is switched off or over a layout without columns, and a second pinch
//     goes on from where the first one ended.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.1.0 - the pinch
// Version: 1.0.0
// Last Modified: 2026-12-22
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
#include <vector>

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

    void Touch(UCEventType type, int finger, Point2Di at, int fingersDown) {
        UCEvent e;
        e.type = type;
        e.pointerId = finger;
        e.touchPointCount = fingersDown;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = at;
        e.pointer = at;
        e.pointerGlobal = at;
        app.DispatchEvent(e);
    }

    // Two fingers either side of `middle`, moved from `from` to `to` points
    // apart, as the Android backend delivers them: every finger as touches,
    // the first one as the mouse too until the second lands.
    void PinchBegin(Point2Di middle, int from) {
        const Point2Di a(middle.x - from / 2, middle.y), b(middle.x + from / 2, middle.y);
        Touch(UCEventType::TouchStart, 0, a, 1);
        Send(UCEventType::MouseDown, a);
        Touch(UCEventType::TouchStart, 1, b, 2);
        UCEvent up;
        up.type = UCEventType::MouseUp;
        up.button = UCMouseButton::Left;
        up.fromTouch = true;
        up.touchPointCount = 2;
        up.targetWindow = window;
        up.nativeWindowHandle = window->GetNativeHandle();
        up.pointerWindow = up.pointer = up.pointerGlobal = a;
        app.DispatchEvent(up);
        PinchMove(middle, from, from, 1);
    }
    void PinchMove(Point2Di middle, int from, int to, int steps = 20) {
        for (int i = 1; i <= steps; ++i) {
            const int apart = from + (to - from) * i / steps;
            Touch(UCEventType::TouchMove, 0, Point2Di(middle.x - apart / 2, middle.y), 2);
            Touch(UCEventType::TouchMove, 1, Point2Di(middle.x + apart / 2, middle.y), 2);
        }
        Frame();
    }
    void PinchEnd(Point2Di middle, int to) {
        Touch(UCEventType::TouchEnd, 1, Point2Di(middle.x + to / 2, middle.y), 2);
        Touch(UCEventType::TouchEnd, 0, Point2Di(middle.x - to / 2, middle.y), 1);
        Frame();
    }
    void Pinch(Point2Di middle, int from, int to) {
        PinchBegin(middle, from);
        PinchMove(middle, from, to);
        PinchEnd(middle, to);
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

    // ===== A pinch changes the items per row =====
    {
        const Point2Di middle(20 + 150, 20 + 150);
        auto perRow = [&grid] { return grid->GetConfig().itemsPerRow; };
        std::vector<int> told;
        grid->onItemsPerRowPinched = [&told](int n) { told.push_back(n); };

        clicks = 0;
        h.Pinch(middle, 200, 60);
        TEST("a pinch changes nothing while it is switched off", perRow() == 3 && told.empty());
        TEST("a second finger landing clicks nothing", clicks == 0);

        AlbumConfig pinchable = grid->GetConfig();
        pinchable.pinchItemsPerRow = true;
        grid->SetConfig(pinchable);
        h.Frame();

        h.Pinch(middle, 200, 150);   // 3 / 0.75
        TEST("fingers together give one more per row", perRow() == 4);
        TEST("... and the app is told once", told == std::vector<int>{4});
        h.Pinch(middle, 200, 160);   // 4 / 0.8, on from where the last one ended
        TEST("a second pinch goes on from there", perRow() == 5);
        h.Pinch(middle, 240, 40);
        TEST("a pinch far together stops at the most", perRow() == 7);
        h.Pinch(middle, 40, 240);
        TEST("a pinch far apart stops at the fewest", perRow() == 3);
        TEST("no pinch clicked a tile", clicks == 0);

        // One gesture, there and back: measured from its beginning.
        h.PinchBegin(middle, 200);
        h.PinchMove(middle, 200, 100);
        const int together = perRow();
        h.PinchMove(middle, 100, 200);
        h.PinchEnd(middle, 200);
        TEST("one pinch goes to 6 and back to 3", together == 6 && perRow() == 3);

        // Fingers trembling half-way between two counts.
        h.PinchBegin(middle, 200);
        h.PinchMove(middle, 200, 171);
        told.clear();
        for (int i = 0; i < 10; ++i) h.PinchMove(middle, i % 2 ? 172 : 170, i % 2 ? 170 : 172, 1);
        h.PinchEnd(middle, 171);
        TEST("fingers trembling half-way change it once at most", told.size() <= 1);

        // The item between the fingers: 300 points, 12 of padding, a gap of 8
        // and the cell's shape give each tile's place.
        auto itemAt = [&](Point2Di at) {
            size_t hit = 9999;
            auto was = grid->onItemClicked;
            grid->onItemClicked = [&hit](size_t i) { hit = i; };
            h.Tap(at);
            grid->onItemClicked = was;
            return hit;
        };
        grid->SetItemsPerRow(3);
        h.Frame();
        while (scrollY() > 0) {
            h.Drag(onTile, Point2Di(onTile.x, onTile.y + 250), 10, 15, 120);
            h.RunTimers(100);
        }
        h.Drag(Point2Di(middle.x, middle.y + 130), Point2Di(middle.x, middle.y - 130), 12, 15, 120);
        h.Drag(Point2Di(middle.x, middle.y + 130), Point2Di(middle.x, middle.y - 130), 12, 15, 120);
        h.RunTimers(100);
        const int before = scrollY();
        const size_t between = itemAt(middle);
        h.Pinch(middle, 200, 120);   // 3 / 0.6
        const size_t row = between / 5;
        bool sameRow = false;
        for (int x = 20 + 30; x < 20 + 290; x += 55) {
            const size_t there = itemAt(Point2Di(x, middle.y));
            if (there != 9999 && there / 5 == row) sameRow = true;
        }
        TEST("the row of the item between the fingers stays between them",
             before > 100 && between != 9999 && perRow() == 5 && sameRow);
        std::cerr << "  (item " << between << ", scrolled " << before << " -> " << scrollY() << ")" << std::endl;

        // A count outside the limits is the app's; a pinch never jumps the wrong way.
        grid->SetItemsPerRow(2);
        h.Frame();
        h.Pinch(middle, 100, 200);
        TEST("fingers apart below the fewest leave the app's own count", perRow() == 2);
        h.Pinch(middle, 200, 100);
        TEST("... and together go up from it", perRow() == 4);

        // The ImageSize mode: on from the columns the size gives (276 / 58).
        grid->SetTargetImageSize(50, 40);
        h.Frame();
        h.Pinch(middle, 200, 150);
        TEST("in the ImageSize mode a pinch goes on from its columns",
             grid->GetConfig().sizingMode == AlbumSizingMode::ItemsPerRow && perRow() > 4);

        // A layout without columns.
        AlbumConfig c = strip->GetConfig();
        c.pinchItemsPerRow = true;
        strip->SetConfig(c);
        h.Frame();
        h.Pinch(Point2Di(400 + 150, 20 + 100), 200, 100);
        TEST("a pinch over the filmstrip changes nothing", strip->GetConfig().itemsPerRow == 3);

        // Afterwards one finger scrolls as before.
        const int rest = scrollY();
        h.Drag(middle, Point2Di(middle.x, middle.y + (rest > 0 ? 60 : -60)), 6, 15, 120);
        h.RunTimers(100);
        TEST("after a pinch one finger scrolls again", scrollY() != rest);
    }

    std::cerr << "========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
