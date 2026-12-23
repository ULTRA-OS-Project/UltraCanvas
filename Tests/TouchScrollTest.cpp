// Tests/TouchScrollTest.cpp
// A finger's drag scrolls a scroll view, as on every touch platform.
//
// The touch backends (iOS, Android) drive every widget through the mouse path
// with their first finger, and mark those mouse events fromTouch. Until the
// application turned such a drag into scrolling, a list on a phone could be
// moved only by its scrollbar: a finger dragged whatever lay under it, or
// nothing. Every press, move and release here goes through the application's
// own dispatch, marked as a finger's, as a backend delivers them:
//   - a tap still clicks, and does not scroll;
//   - a drag scrolls, the content following the finger, and the button it
//     began on is neither clicked nor left pressed;
//   - a mouse's drag never scrolls;
//   - a drag the content cannot follow (a list at its top, a finger moving
//     down) is no scroll, and an outer view that can follow it scrolls;
//   - a slider keeps a drag along it, and a drag across it scrolls;
//   - a drag that starts on the scrollbar is the bar's;
//   - a fast release flings the content on, a slow one does not, and a press
//     while it runs stops it and clicks nothing;
//   - a list view's row whose owner keeps the press (onCellPressed: a link,
//     text to select) still scrolls with a finger's drag, and its release
//     lands far away, so a link under the finger is not opened; unless the
//     owner claims the drag (claimsTouchDragInCell): then nothing scrolls
//     and the moves are the owner's;
//   - a second finger landing (a pinch) ends the first one's press without a
//     click; a drag the element keeps is let go where the first finger was.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.2.0 - a second finger landing
// Version: 1.1.0 - a list view row whose owner keeps the press (onCellPressed, claimsTouchDragInCell)
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasSlider.h"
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
    }

    // The first finger's release as a backend sends it when a second one lands
    // (iOS with the second finger's place, as here).
    void SecondFingerAt(Point2Di at) {
        UCEvent e;
        e.type = UCEventType::MouseUp;
        e.button = UCMouseButton::Left;
        e.fromTouch = true;
        e.touchPointCount = 2;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = at;
        e.pointer = at;
        e.pointerGlobal = at;
        app.DispatchEvent(e);
    }

    void Tap(Point2Di at) {
        Send(UCEventType::MouseDown, at);
        Send(UCEventType::MouseUp, at);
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

Point2Di Centre(const UltraCanvasUIElement& e) {
    const Rect2Df b = e.GetBoundsInWindow();
    return Point2Di(static_cast<int>(b.x + b.width / 2), static_cast<int>(b.y + b.height / 2));
}

// A drawing surface: every finger's drag on it is its own.
class DrawingSurface : public UltraCanvasUIElement {
public:
    using UltraCanvasUIElement::UltraCanvasUIElement;
    std::vector<Point2Di> releases;
    bool ClaimsTouchDrag(const Point2Di&, int, int) const override { return true; }
    bool OnEvent(const UCEvent& e) override {
        if (e.type == UCEventType::MouseUp) releases.push_back(e.pointerWindow);
        return e.type == UCEventType::MouseDown || e.type == UCEventType::MouseUp;
    }
};

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Touch Scroll Suite"                     << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("TouchScrollTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "TouchScrollTest";
    cfg.width = 800;
    cfg.height = 600;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);
    Harness h{app, window};

    // ===== A list of buttons in a scroll view, with a slider among them =====
    auto list = CreateScrollableContainer("list", 20, 20, 300, 300);
    int clicks = 0;
    std::vector<std::shared_ptr<UltraCanvasButton>> rows;
    for (int i = 0; i < 40; ++i) {
        auto row = std::make_shared<UltraCanvasButton>("row-" + std::to_string(i), 0,
                                                       static_cast<float>(40 + i * 44), 260, 40,
                                                       "Row " + std::to_string(i));
        row->SetOnClick([&clicks] { ++clicks; });
        list->AddChild(row);
        rows.push_back(row);
    }
    auto slider = std::make_shared<UltraCanvasSlider>("slider", 10, 4, 240, 30);
    slider->SetRange(0.0f, 100.0f);
    slider->SetValue(50.0f);
    list->AddChild(slider);

    // ===== A scroll view inside another, both able to scroll =====
    auto outer = CreateScrollableContainer("outer", 400, 20, 300, 300);
    auto inner = CreateScrollableContainer("inner", 0, 0, 280, 150);
    for (int i = 0; i < 10; ++i) {
        inner->AddChild(std::make_shared<UltraCanvasButton>("inner-" + std::to_string(i), 0,
                                                            static_cast<float>(i * 40), 250, 36, "Inner"));
    }
    outer->AddChild(inner);
    for (int i = 0; i < 20; ++i) {
        outer->AddChild(std::make_shared<UltraCanvasButton>("outer-" + std::to_string(i), 0,
                                                            static_cast<float>(160 + i * 40), 260, 36, "Outer"));
    }

    window->AddChild(list);
    window->AddChild(outer);
    h.Frame();

    const Point2Di row1 = Centre(*rows[1]);

    // ===== A tap clicks, and scrolls nothing =====
    clicks = 0;
    h.Tap(row1);
    TEST("a tap on a row clicks it", clicks == 1);
    TEST("a tap scrolls nothing", list->GetVerticalScrollPosition() == 0);

    // ===== A drag scrolls, with the content following the finger =====
    clicks = 0;
    h.Drag(row1, Point2Di(row1.x, row1.y - 120), 12, 15, 120);
    h.RunTimers(100);   // a slow release: no fling to wait for
    const int afterDrag = list->GetVerticalScrollPosition();
    // The first 10 points are the slop; the content follows from there.
    TEST("a finger dragged up 120 points scrolls the list about as far",
         afterDrag >= 100 && afterDrag <= 120);
    TEST("the row the drag began on is not clicked", clicks == 0);
    TEST("the row the drag began on is not left pressed", !rows[1]->IsPressed());
    std::cerr << "  (scrolled " << afterDrag << " points)" << std::endl;

    // ===== Back down: the content follows a finger moving down =====
    h.Drag(row1, Point2Di(row1.x, row1.y + 60), 6, 15, 120);
    h.RunTimers(100);
    TEST("a finger dragged down scrolls back", list->GetVerticalScrollPosition() < afterDrag);
    list->ScrollToVertical(0);
    h.Frame();

    // ===== A mouse never scrolls =====
    clicks = 0;
    h.Drag(row1, Point2Di(row1.x, row1.y - 120), 12, 0, 0, /*finger=*/false);
    TEST("a mouse's drag scrolls nothing", list->GetVerticalScrollPosition() == 0);

    // ===== A drag the list cannot follow =====
    h.Drag(row1, Point2Di(row1.x, row1.y + 80), 8, 0, 0);
    TEST("a finger moving down over a list at its top scrolls nothing",
         list->GetVerticalScrollPosition() == 0);

    // ===== The slider: along it is the thumb's, across it the list's =====
    const Point2Di onSlider = Centre(*slider);
    const float valueBefore = slider->GetValue();
    h.Drag(onSlider, Point2Di(onSlider.x + 80, onSlider.y), 8, 0, 0);
    TEST("a finger dragged along the slider scrolls nothing", list->GetVerticalScrollPosition() == 0);
    TEST("... and moves the slider", slider->GetValue() != valueBefore);
    h.Drag(onSlider, Point2Di(onSlider.x, onSlider.y - 100), 10, 15, 120);
    h.RunTimers(100);
    TEST("a finger dragged across the slider scrolls the list",
         list->GetVerticalScrollPosition() > 0);
    list->ScrollToVertical(0);
    h.Frame();

    // ===== The scrollbar keeps a drag that starts on it =====
    {
        const UltraCanvasScrollbar& bar = list->GetVerticalScrollBar();
        const Rect2Df inWindow = list->GetBoundsInWindow();
        const Rect2Df b = bar.GetBounds();
        const Point2Di onThumb(static_cast<int>(inWindow.x + b.x + b.width / 2),
                               static_cast<int>(inWindow.y + b.y + 6));
        // Up: the thumb is at the top already, so the bar moves nothing - a
        // scroll would have pulled the content up.
        h.Drag(onThumb, Point2Di(onThumb.x, onThumb.y - 60), 6, 0, 0);
        TEST("a finger's drag up the scrollbar is the bar's, not a scroll",
             list->GetVerticalScrollPosition() == 0);
    }

    // ===== Nested: the inner view first, the outer when the inner cannot =====
    {
        const Point2Di onInner = Centre(*inner);
        h.Drag(onInner, Point2Di(onInner.x, onInner.y - 60), 6, 15, 120);
        h.RunTimers(100);
        TEST("a drag up over the inner view scrolls it", inner->GetVerticalScrollPosition() > 0);
        TEST("... and not the outer one", outer->GetVerticalScrollPosition() == 0);

        inner->ScrollToVertical(0);
        outer->ScrollToVertical(60);
        h.Frame();
        // The inner view is still partly in sight, at the outer one's top.
        const Rect2Df o = outer->GetBoundsInWindow();
        const Point2Di onInnerTop(static_cast<int>(o.x + 100), static_cast<int>(o.y + 30));
        h.Drag(onInnerTop, Point2Di(onInnerTop.x, onInnerTop.y + 40), 4, 15, 120);
        h.RunTimers(100);
        TEST("a drag down over an inner view at its top scrolls the outer one",
             outer->GetVerticalScrollPosition() < 60);
        TEST("... and leaves the inner one", inner->GetVerticalScrollPosition() == 0);
    }

    // ===== A fast release flings; a press stops the fling =====
    {
        list->ScrollToVertical(0);
        h.Frame();
        h.Drag(row1, Point2Di(row1.x, row1.y - 100), 10, 4, 0);
        const int atRelease = list->GetVerticalScrollPosition();
        h.RunTimers(150);
        const int flung = list->GetVerticalScrollPosition();
        TEST("a fast release flings the list on", flung > atRelease);
        std::cerr << "  (released at " << atRelease << ", flung to " << flung << ")" << std::endl;

        clicks = 0;
        h.Tap(Centre(*rows[6]));
        const int stoppedAt = list->GetVerticalScrollPosition();
        h.RunTimers(150);
        TEST("a press during a fling stops it", list->GetVerticalScrollPosition() == stoppedAt);
        TEST("... and clicks nothing", clicks == 0);
    }

    // ===== A list view row whose owner keeps the press =====
    {
        auto model = std::make_shared<UltraCanvasMultiColumnListModel>();
        model->SetColumns({ ListColumnDef("Words", 280) });
        std::vector<MultiColumnListItem> items;
        for (int i = 0; i < 40; ++i) items.push_back(MultiColumnListItem({ "Row " + std::to_string(i) }));
        model->SetItems(std::move(items));
        auto table = std::make_shared<UltraCanvasListView>("table", 20, 340, 300, 220);
        table->SetModel(model);
        int pressed = 0, dragged = 0, released = 0, cellClicks = 0;
        bool claim = false;
        Point2Di releasedAt;
        table->onCellPressed = [&pressed](int, int, const Point2Di&, const UCEvent&) { ++pressed; return true; };
        table->onCellDragged = [&dragged](int, int, const Point2Di&) { ++dragged; };
        table->onCellReleased = [&released, &releasedAt](int, int, const Point2Di& at, const UCEvent&) {
            ++released;
            releasedAt = at;
        };
        table->onCellClicked = [&cellClicks](int, int, const Point2Di&) { ++cellClicks; };
        table->claimsTouchDragInCell = [&claim](int, int, const Point2Di&) { return claim; };
        window->AddChild(table);
        h.Frame();
        const Rect2Df tb = table->GetBoundsInWindow();
        const Rect2Di row2 = table->GetCellRect(2, 0);
        const Point2Di onRow(static_cast<int>(tb.x) + row2.x + 40, static_cast<int>(tb.y) + row2.y + row2.height / 2);
        const Rect2Di inCell(0, 0, row2.width, row2.height);

        h.Tap(onRow);
        TEST("a tap on a kept row is the owner's press and release", pressed == 1 && released == 1);
        TEST("... released in the row", inCell.Contains(releasedAt));
        TEST("... and not a click", cellClicks == 0);

        h.Drag(onRow, Point2Di(onRow.x, onRow.y - 100), 10, 15, 120);
        h.RunTimers(100);
        TEST("a finger's drag from a kept row scrolls the list", table->GetVerticalScrollOffset() > 0);
        TEST("... and its release lands far away (no link opens)",
             released == 2 && (releasedAt.x < -100000 || releasedAt.y < -100000));
        TEST("... and not a click", cellClicks == 0);

        table->SetVerticalScrollOffset(0);
        h.Frame();
        claim = true;
        dragged = 0;
        h.Drag(onRow, Point2Di(onRow.x + 60, onRow.y - 30), 6, 15, 120);
        h.RunTimers(100);
        TEST("a drag the owner claims scrolls nothing", table->GetVerticalScrollOffset() == 0);
        TEST("... its moves are the owner's", dragged > 0);
        TEST("... and released where the finger was",
             released == 3 && releasedAt.y < 0 && releasedAt.y > -60 && releasedAt.x > 60);
    }

    // ===== A second finger landing is a gesture, not a click =====
    {
        list->ScrollToVertical(0);
        h.RunTimers(50);
        h.Frame();
        const Point2Di second(row1.x + 60, row1.y);   // on the same button

        clicks = 0;
        h.Send(UCEventType::MouseDown, row1);
        const bool pressedFirst = rows[1]->IsPressed();
        h.SecondFingerAt(row1);
        TEST("a second finger landing clicks nothing", pressedFirst && clicks == 0);
        TEST("... and leaves the button up", !rows[1]->IsPressed());
        h.Send(UCEventType::MouseDown, row1);
        h.SecondFingerAt(second);
        TEST("... nor with the second finger's place", clicks == 0 && !rows[1]->IsPressed());

        // Moved on first, the way the list at its top cannot follow.
        h.Send(UCEventType::MouseDown, row1);
        h.Send(UCEventType::MouseMove, Point2Di(row1.x + 14, row1.y));
        h.SecondFingerAt(Point2Di(row1.x + 14, row1.y));
        TEST("... nor after a drag nothing followed", clicks == 0 && !rows[1]->IsPressed());

        h.Tap(row1);
        TEST("the next tap clicks again", clicks == 1);

        // The slider keeps the value the first finger gave it.
        h.Send(UCEventType::MouseDown, onSlider);
        h.Send(UCEventType::MouseMove, Point2Di(onSlider.x + 40, onSlider.y));
        const float held = slider->GetValue();
        h.SecondFingerAt(Point2Di(onSlider.x - 60, onSlider.y));
        const float after = slider->GetValue();
        h.Send(UCEventType::MouseMove, Point2Di(onSlider.x - 60, onSlider.y), /*finger=*/false);
        TEST("a slider being dragged stays where it was", held == after && slider->GetValue() == held);

        // What is drawn ends where the first finger was, moved or not.
        auto surface = std::make_shared<DrawingSurface>("surface", 400, 340, 200, 150);
        window->AddChild(surface);
        h.Frame();
        const Point2Di onSurface = Centre(*surface);
        const Point2Di movedTo(onSurface.x + 30, onSurface.y + 10);
        h.Send(UCEventType::MouseDown, onSurface);
        h.SecondFingerAt(Point2Di(onSurface.x + 70, onSurface.y));
        h.Send(UCEventType::MouseDown, onSurface);
        h.Send(UCEventType::MouseMove, movedTo);
        h.SecondFingerAt(Point2Di(onSurface.x + 70, onSurface.y));
        TEST("a drawing surface is let go where the first finger was",
             surface->releases.size() == 2 && surface->releases[0].x == onSurface.x &&
             surface->releases[0].y == onSurface.y && surface->releases[1].x == movedTo.x &&
             surface->releases[1].y == movedTo.y);
    }

    std::cerr << "========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
