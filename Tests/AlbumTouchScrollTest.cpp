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
//     goes on from where the first one ended;
//   - items with a section stand under its header, the current header stays
//     at the top and covers the tiles behind it, and grouping anew keeps the
//     item at the top in place;
//   - the fast-scroll handle shows while the grid scrolls, takes a finger's
//     drag, asks for its label and hides again;
//   - a finger's hold selects, its drag selects the tiles between, scrolls on
//     at the edge and goes back again; a tap then checks and unchecks;
//   - onThumbnailNeeded names the tiles in view that have no thumbnail.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.3.0 - thumbnails on demand
// Version: 1.2.0 - section headers, the fast-scroll handle, hold and drag to select
// Version: 1.1.0 - the pinch
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasAlbum.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasPictureDecodeQueue.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasWindow.h"

#include <algorithm>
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
    using UltraCanvasApplicationBase::ProcessPostedTasks;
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

    // One finger, as the backends deliver it: as a touch and as the mouse.
    void FingerDown(Point2Di at) {
        Touch(UCEventType::TouchStart, 0, at, 1);
        Send(UCEventType::MouseDown, at);
    }
    void FingerMove(Point2Di from, Point2Di to, int steps = 8) {
        for (int i = 1; i <= steps; ++i) {
            const Point2Di at(from.x + (to.x - from.x) * i / steps, from.y + (to.y - from.y) * i / steps);
            Touch(UCEventType::TouchMove, 0, at, 1);
            Send(UCEventType::MouseMove, at);
        }
        Frame();
    }
    void FingerUp(Point2Di at) {
        Touch(UCEventType::TouchEnd, 0, at, 1);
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

    // ===== The grid's width, and one whole picture in a row =====
    {
        window->RemoveChild(grid);
        window->RemoveChild(strip);
        auto wide = MakeAlbum("wide", 20, 20, AlbumLayout::UniformGrid);
        int hit = -1;
        wide->onItemClicked = [&hit](size_t i) { hit = static_cast<int>(i); };
        AlbumConfig cfg = wide->GetConfig();
        cfg.outerPadding = 0;
        cfg.gap = 2;
        cfg.itemsPerRow = 7;              // 300 - 6 * 2 leaves 288: 41 each, and one over
        cfg.pinchItemsPerRow = true;
        cfg.pinchMinItemsPerRow = 1;
        wide->SetConfig(cfg);
        window->AddChild(wide);
        h.Frame();
        auto tapped = [&](Point2Di at) { hit = -1; h.Tap(at); return hit; };
        TEST("seven columns reach the right edge", tapped(Point2Di(20 + 299, 20 + 10)) == 6);
        TEST("and begin at the left one", tapped(Point2Di(20, 20 + 10)) == 0);

        h.Pinch(Point2Di(20 + 150, 20 + 30), 40, 280);
        TEST("a pinch far apart goes down to one in a row", wide->GetConfig().itemsPerRow == 1);
        while (wide->GetScrollPosition().y > 0 && wide->ScrollByTouch(0, 200)) {}
        TEST("back at the top", wide->GetScrollPosition().y == 0);
        // The bar's room beside the pictures: a 2:1 one is half as high as
        // what is left of the 300, a square one as high.
        const int high = (300 - wide->GetConfig().scrollbarStyle.Gutter()) / 2;
        for (size_t i = 0; i < 2; ++i) wide->GetItem(i)->aspectRatio = i == 0 ? 2.0 : 1.0;
        cfg = wide->GetConfig();
        cfg.wholeAtOnePerRow = true;
        wide->SetConfig(cfg);
        h.Frame();
        TEST("one in a row is as tall as its picture", tapped(Point2Di(170, 20 + high - 1)) == 0 && tapped(Point2Di(170, 20 + high + 3)) == 1);
        wide->GetItem(0)->aspectRatio = 0.2;     // a very tall one
        wide->SetConfig(cfg);
        h.Frame();
        TEST("and never taller than the view", tapped(Point2Di(170, 20 + 298)) == 0);
        window->RemoveChild(wide);
        window->AddChild(grid);
        window->AddChild(strip);
        h.Frame();
    }

    // ===== Sections: a header over each group =====
    {
        window->RemoveChild(grid);
        window->RemoveChild(strip);
        auto days = MakeAlbum("days", 20, 20, AlbumLayout::UniformGrid);
        int clicked = -1;
        days->onItemClicked = [&clicked](size_t i) { clicked = static_cast<int>(i); };
        window->AddChild(days);
        h.Frame();
        auto y = [&days] { return days->GetScrollPosition().y; };
        auto tapped = [&](Point2Di at) { clicked = -1; h.Tap(at); return clicked; };
        const Point2Di first(20 + 12 + 20, 20 + 12 + 20);
        TEST("without sections the first tile is at the top", tapped(first) == 0);

        // Ten items a day: the album asks once for each.
        int asked = 0;
        auto index = [](const AlbumItem& item) { return std::stoi(item.id.substr(5)); };
        days->SetItemSections([&](const AlbumItem& item) {
            ++asked;
            return AlbumSection{"Day " + std::to_string(index(item) / 10), "Berlin"};
        });
        h.Frame();
        TEST("grouping asks once for each item", asked == 60);
        TEST("a tap on a section's header clicks no tile", tapped(first) == -1);
        const Point2Di belowHeader(first.x, first.y + 40);
        TEST("the first tile is below the header", tapped(belowHeader) == 0);

        // Scrolled inside the first day: its header stays, over the tiles.
        const Point2Di mid(20 + 150, 20 + 200);
        h.Drag(mid, Point2Di(mid.x, mid.y - 90), 9, 15, 120);
        h.RunTimers(100);
        const Point2Di onPinned(first.x, 20 + 20), underPinned(first.x, 20 + 48);
        TEST("the grid scrolled inside the first day", y() > 60 && y() < 95);
        TEST("the header pinned at the top covers the tiles", tapped(onPinned) == -1);
        TEST("... which are there just below it", tapped(underPinned) >= 0);
        AlbumConfig c = days->GetConfig();
        c.stickySectionHeaders = false;
        days->SetConfig(c);
        h.Frame();
        TEST("with stickySectionHeaders off a tile is there instead", tapped(onPinned) >= 0);
        c.stickySectionHeaders = true;
        days->SetConfig(c);
        h.Frame();

        // Days to months, further down: the tile at the top stays there.
        for (int i = 0; i < 4; ++i) {
            h.Drag(Point2Di(mid.x, mid.y + 60), Point2Di(mid.x, mid.y - 140), 10, 15, 120);
            h.RunTimers(100);
        }
        const int before = tapped(Point2Di(first.x, 20 + 60));
        const int yBefore = y();
        days->SetItemSections([&](const AlbumItem& item) {
            return AlbumSection{index(item) < 30 ? "May" : "June", ""};
        });
        h.Frame();
        TEST("days to months keeps the tile at the top in place",
             before > 9 && tapped(Point2Di(first.x, 20 + 60)) >= 0 && y() != yBefore &&
             std::abs(clicked - before) <= 2);
        std::cerr << "  (tile " << before << " at " << yBefore << ", tile " << clicked << " at " << y() << ")"
                  << std::endl;

        // ===== The fast-scroll handle =====
        c = days->GetConfig();
        c.fastScrollHandle = true;
        c.fastScrollHideMs = 300;
        days->SetConfig(c);
        while (y() > 0) {
            h.Drag(mid, Point2Di(mid.x, mid.y + 150), 10, 15, 120);
            h.RunTimers(60);
        }
        h.RunTimers(500);   // the handle hides
        std::vector<size_t> labelled;
        days->fastScrollLabel = [&labelled](size_t i) { labelled.push_back(i); return std::string("May 2026"); };
        const Point2Di onHandle(20 + 300 - 14, 20 + 24);
        h.Drag(onHandle, Point2Di(onHandle.x, onHandle.y + 60), 6, 5, 120);
        TEST("a hidden handle takes no drag: nothing scrolls down from the top", y() == 0);
        TEST("... and no label is asked for", labelled.empty());

        h.Drag(mid, Point2Di(mid.x, mid.y - 30), 6, 5, 120);   // a scroll shows it
        const int scrolledBefore = y();
        bool selecting = false;
        c = days->GetConfig();
        c.holdToSelect = true;
        days->SetConfig(c);
        days->onSelectingChanged = [&selecting](bool on) { selecting = on; };
        // Further down, where the handle stands over a tile, not the header.
        const Point2Di lower(onHandle.x - 6, onHandle.y + 104);
        h.FingerDown(onHandle);
        h.FingerMove(onHandle, Point2Di(onHandle.x, lower.y));
        h.FingerUp(Point2Di(onHandle.x, lower.y));
        labelled.clear();
        h.FingerDown(lower);
        h.RunTimers(700);
        h.Frame();
        TEST("a finger resting on the handle selects nothing", !selecting);
        TEST("... and the handle stays while it is held, with its label", !labelled.empty());
        // Down past the album's lower edge and out at the side.
        h.FingerMove(lower, Point2Di(onHandle.x + 60, onHandle.y + 400));
        const int bottom = y();
        TEST("the handle dragged to the bottom scrolls to the end", bottom > scrolledBefore + 500);
        TEST("... and the label is asked for the item at the top there", labelled.back() > 30);
        h.FingerUp(Point2Di(onHandle.x + 60, onHandle.y + 400));
        h.FingerDown(Point2Di(500, 500));
        h.FingerMove(Point2Di(500, 500), Point2Di(500, 100));
        h.FingerUp(Point2Di(500, 100));
        TEST("let go outside the album, the handle is let go", y() == bottom);
        labelled.clear();
        h.RunTimers(500);
        h.Frame();
        TEST("the label goes with the drag", labelled.empty());

        // ===== Hold, then drag, to select =====
        while (y() > 0) {
            h.Drag(mid, Point2Di(mid.x, mid.y + 150), 10, 5, 120);
            h.RunTimers(60);
        }
        h.RunTimers(500);
        int changes = 0;
        days->onSelectionChanged = [&changes](const std::vector<size_t>&) { ++changes; };
        auto selected = [&days] {
            std::vector<size_t> s = days->GetSelectedIndices();
            std::sort(s.begin(), s.end());
            return s;
        };
        const Point2Di t0 = belowHeader, t2(first.x + 200, belowHeader.y);
        clicked = -1;
        h.FingerDown(t0);
        h.RunTimers(700);
        TEST("a hold on a tile starts selecting", selecting && days->IsSelecting());
        TEST("... with that tile", selected() == std::vector<size_t>{0});
        h.FingerMove(t0, t2);
        TEST("the finger moved on selects the tiles between", selected() == (std::vector<size_t>{0, 1, 2}));
        h.FingerMove(t2, t0);
        TEST("... and moved back gives them up again", selected() == std::vector<size_t>{0});
        TEST("the drag does not scroll", y() == 0);
        // To the lower edge: the grid goes on under a finger at rest.
        const Point2Di edge(t0.x, 20 + 296);
        h.FingerMove(t0, edge);
        const size_t atEdge = selected().size();
        h.RunTimers(400);
        TEST("a finger at the lower edge scrolls on", y() > 40);
        TEST("... selecting as it goes", selected().size() > atEdge);
        h.FingerUp(edge);
        const int rest = y();
        h.RunTimers(200);
        TEST("lifted, the grid stands still", y() == rest);
        TEST("a hold and its drag click nothing", clicked == -1);

        // Selecting: a tap checks and unchecks, a drag scrolls.
        const size_t many = selected().size();
        h.Tap(Point2Di(t0.x, 20 + 120));
        TEST("a tap on a selected tile takes it out", selected().size() == many - 1);
        h.Tap(Point2Di(t0.x, 20 + 120));
        TEST("... and the next puts it back", selected().size() == many);
        TEST("a tap while selecting is no click", clicked == -1);
        changes = 0;
        h.Drag(mid, Point2Di(mid.x, mid.y + 250), 12, 5, 120);
        TEST("a drag while selecting scrolls", y() < rest && changes == 0);
        while (y() > 0) {
            h.Drag(mid, Point2Di(mid.x, mid.y + 150), 10, 5, 120);
            h.RunTimers(60);
        }
        // From a selected tile the drag takes out.
        h.FingerDown(t0);
        h.RunTimers(700);
        h.FingerMove(t0, t2);
        h.FingerUp(t2);
        const std::vector<size_t> left = selected();
        TEST("a hold on a selected tile takes out what the drag crosses",
             left.size() == many - 3 && left.front() == 3);
        days->SelectAll();
        TEST("SelectAll selects every item", selected().size() == 60);
        days->EndSelecting();
        TEST("EndSelecting clears the selection", selected().empty() && !selecting);
        TEST("... and a tap clicks again", tapped(t0) == 0);

        // An app that ends selecting once nothing is selected any more, from
        // the callback: the drag ends with it, and nothing scrolls on.
        const Point2Di nearEdge(t0.x, 20 + 270);
        days->BeginSelecting();
        h.Tap(nearEdge);
        days->onSelectionChanged = [&days](const std::vector<size_t>& s) {
            if (s.empty() && days->IsSelecting()) days->EndSelecting();
        };
        const int still = y();
        h.FingerDown(nearEdge);
        const size_t held = selected().size();
        h.RunTimers(900);
        h.FingerUp(nearEdge);
        TEST("selecting ended from the callback ends the drag too",
             held == 1 && !days->IsSelecting() && y() == still);

        // Removing items while the finger still selects.
        h.FingerDown(t0);
        h.RunTimers(700);
        days->ClearItems();
        h.FingerMove(t0, edge);
        h.RunTimers(100);
        h.FingerUp(edge);
        TEST("the items gone under a selecting finger leave nothing selected", selected().empty());
    }

    // ===== THUMBNAILS ON DEMAND =====
    {
        auto lazy = MakeAlbum("lazy", 420, 20, AlbumLayout::UniformGrid);
        std::vector<size_t> asked;
        lazy->onThumbnailNeeded = [&asked](size_t index) { asked.push_back(index); };
        window->AddChild(lazy);
        h.Frame();
        TEST("a tile without a thumbnail is asked for, the first in view first", !asked.empty() && asked[0] == 0);
        TEST("those far below are not", std::find(asked.begin(), asked.end(), size_t(59)) == asked.end());
        const std::string picture = GetResourcesDir() + "media/appicon/UltraFiler.png";
        lazy->SetItemThumbnail(0, picture);
        lazy->SetItemThumbnail(4000, picture);   // no such item: nothing happens
        asked.clear();
        h.Frame();
        TEST("one that has its thumbnail is not asked for again",
             lazy->GetItems()[0].thumbnailPath == picture &&
                 std::find(asked.begin(), asked.end(), size_t(0)) == asked.end());
        window->RemoveChild(lazy);
    }

    // ===== PICTURES DECODED IN THE BACKGROUND =====
    {
        namespace fs = std::filesystem;
        const fs::path folder = fs::temp_directory_path() /
            PathFromUtf8("album-decode-ภาพ-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(folder);
        // 90 x 60: red at the left, green in the middle, blue at the right.
        const auto write = [&folder](const std::string& name, bool swapped = false) {
            const std::string path = PathToUtf8(folder / PathFromUtf8(name));
            std::ofstream out(PathFromUtf8(path), std::ios::binary);
            out << "P6\n90 60\n255\n";
            for (int y = 0; y < 60; ++y)
                for (int x = 0; x < 90; ++x) {
                    char rgb[3] = {0, 0, 0};
                    rgb[swapped ? 2 - x / 30 : x / 30] = char(255);
                    out.write(rgb, 3);
                }
            return path;
        };
        const auto until = [&](const std::function<bool()>& done) {
            for (int i = 0; i < 500 && !done(); ++i) {
                app.ProcessPostedTasks();
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            app.ProcessPostedTasks();
            return done();
        };
        using Queue = UltraCanvasPictureDecodeQueue;
        const std::string three = write("three ü.ppm");
        const auto pixel = [](const Queue::Picture& p, int x, int y) {
            return p.pixmap->GetPixelData()[y * p.pixmap->GetRawWidth() + x] & 0x00FFFFFFu;
        };
        {
            int told = 0;
            Queue queue([&told] { ++told; });
            Queue::Request square;
            square.path = three;
            square.width = square.height = 30;
            Queue::Picture picture;
            TEST("nothing is there before it is wanted", !queue.Find(square, picture));
            queue.Want({square});
            TEST("a wanted picture comes, and is told", until([&] { return told > 0; }) && queue.Find(square, picture));
            TEST("in exactly the size it is drawn in", picture.exact && picture.pixmap &&
                 picture.pixmap->GetRawWidth() == 30 && picture.pixmap->GetRawHeight() == 30);
            TEST("covering its box from the middle", pixel(picture, 15, 15) == 0x00FF00u);
            Queue::Request right = square;
            right.zoom = 2.0f;
            right.focusX = 1.0f;
            TEST("another cut finds this one in its place", queue.Find(right, picture) && !picture.exact);
            Queue::Request whole = square;
            whole.fit = ImageFitMode::Contain;
            Queue::Request missing = square;
            missing.path = PathToUtf8(folder / "gone.ppm");
            queue.Want({right, whole, missing});
            until([&] { return queue.Waiting() == 0; });
            TEST("cut around the point it is told", queue.Find(right, picture) && picture.exact &&
                 pixel(picture, 15, 15) == 0x0000FFu);
            TEST("shown whole it keeps its shape", queue.Find(whole, picture) && picture.exact &&
                 picture.pixmap->GetRawWidth() == 30 && picture.pixmap->GetRawHeight() == 20);
            TEST("a file that cannot be read is known as such", queue.Find(missing, picture) && !picture.pixmap);
            TEST("what is held is counted", queue.BytesHeld() == (30 * 30 + 30 * 30 + 30 * 20) * 4);
            queue.SetBudget(30 * 30 * 4 * 2);
            TEST("over the budget the one not drawn for longest goes",
                 queue.BytesHeld() <= 30 * 30 * 4 * 2 && (!queue.Find(square, picture) || !picture.exact));
            queue.Forget(three);
            TEST("a file written anew is forgotten", !queue.Find(whole, picture) && queue.BytesHeld() == 0);
        }
        {
            // Gone while it decodes: no call, no crash.
            Queue queue([] {});
            std::vector<Queue::Request> many;
            for (int i = 1; i <= 40; ++i) {
                Queue::Request r;
                r.path = three;
                r.width = r.height = 100 + i;
                many.push_back(r);
            }
            queue.Want(many);
        }
        app.ProcessPostedTasks();

        auto album = MakeAlbum("background", 420, 20, AlbumLayout::UniformGrid);
        AlbumConfig background = album->GetConfig();
        background.decodeInBackground = true;
        album->SetConfig(background);
        std::vector<AlbumItem> items = album->GetItems();
        for (size_t i = 0; i < items.size(); ++i) items[i].thumbnailPath = write(std::to_string(i) + ".ppm");
        items[1].thumbnailPath = PathToUtf8(folder / "gone.ppm");
        album->SetItems(items);
        std::vector<size_t> again;
        album->onThumbnailNeeded = [&again](size_t index) { again.push_back(index); };
        window->AddChild(album);
        h.Frame();
        const auto drawnNow = [&] {
            h.Frame();
            return album->GetDrawnImageCount();
        };
        TEST("the first paint waits for no picture", again.empty());
        TEST("they appear as they are ready", until([&] { return drawnNow() >= 9; }));
        TEST("one whose file cannot be read is asked for again",
             until([&] { h.Frame(); return !again.empty(); }) && again.front() == 1);
        // The next rows are decoded before the finger gets there.
        until([&] { h.Frame(); return album->GetPicturesWaiting() == 0; });
        h.Drag(Point2Di(420 + 150, 20 + 200), Point2Di(420 + 150, 20 + 90), 10, 2, 120);
        h.Frame();
        TEST("a scroll finds the next ones decoded", album->GetPicturesWaiting() <= 3 && album->GetDrawnImageCount() >= 9);
        // Saved over while it is shown: read again. (Longer, so that its
        // stamp differs within the same tick of the clock too.)
        {
            std::ofstream out(PathFromUtf8(items[3].thumbnailPath), std::ios::binary | std::ios::app);
            out << ' ';
        }
        bool readAgain = false;
        until([&] {
            h.Frame();
            readAgain = readAgain || album->GetPicturesWaiting() > 0;
            return readAgain;
        });
        TEST("a picture saved over is read again", readAgain);
        window->RemoveChild(album);
        album.reset();
        std::error_code ec;
        fs::remove_all(folder, ec);
    }

    std::cerr << "========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
