// Tests/TouchHoldTest.cpp
// A finger resting on one spot gets what a right click gets there, as on
// every touch platform.
//
// The touch backends (iOS, Android) drive every widget through the mouse path
// with their first finger, and mark those mouse events fromTouch. A phone has
// no right button, so until the application turned a press that rests into a
// right press, every context menu - a chat's, a message's, a file's - was out
// of a finger's reach. Every press, move and release here goes through the
// application's own dispatch, marked as a finger's, as a backend delivers
// them:
//   - a hold on an element with a context menu opens it, and lifting the
//     finger clicks nothing - neither what was held nor what lies under the
//     finger when it lifts;
//   - a hold on an element with no menu is a slow press: its release clicks;
//   - a tap opens no menu;
//   - a finger that moves off the spot before the moment is up opens none;
//   - a mouse's long press is a press, and opens none;
//   - a tap brings up no tooltip, then or later (a mouse resting on the same
//     element still does).
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.1.0 - a tap brings up no tooltip
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasTooltipManager.h"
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

// The timers (a hold waits on one), which Run() would fire.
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

    // The timers for `ms` milliseconds, a frame at a time.
    void RunTimers(int ms) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (std::chrono::steady_clock::now() < end) {
            app.ProcessTimers();
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
    }

    // A press at `at` that rests `ms` milliseconds, then lifts at `liftAt`.
    void Hold(Point2Di at, int ms, Point2Di liftAt, bool finger = true) {
        Send(UCEventType::MouseDown, at, finger);
        RunTimers(ms);
        if (liftAt.x != at.x || liftAt.y != at.y) Send(UCEventType::MouseMove, liftAt, finger);
        Send(UCEventType::MouseUp, liftAt, finger);
    }

    void Frame() {
        for (int i = 0; i < 2; ++i) window->UpdateAndRender();
    }
};

Point2Di Centre(const UltraCanvasUIElement& e) {
    const Rect2Df b = e.GetBoundsInWindow();
    return Point2Di(static_cast<int>(b.x + b.width / 2), static_cast<int>(b.y + b.height / 2));
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Touch Hold Suite"                       << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("TouchHoldTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "TouchHoldTest";
    cfg.width = 600;
    cfg.height = 400;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);
    Harness h{app, window};

    // A button with a context menu, one without, and one to lift the finger
    // over.
    int menuClicks = 0, plainClicks = 0, otherClicks = 0, menus = 0;
    Point2Di menuAt(-1, -1);
    auto withMenu = std::make_shared<UltraCanvasButton>("with-menu", 20, 20, 200, 60, "With a menu");
    withMenu->SetOnClick([&menuClicks] { ++menuClicks; });
    withMenu->onContextMenu = [&menus, &menuAt](int x, int y) {
        ++menus;
        menuAt = Point2Di(x, y);
    };
    auto plain = std::make_shared<UltraCanvasButton>("plain", 20, 120, 200, 60, "No menu");
    plain->SetOnClick([&plainClicks] { ++plainClicks; });
    auto other = std::make_shared<UltraCanvasButton>("other", 300, 20, 200, 60, "Another");
    other->SetOnClick([&otherClicks] { ++otherClicks; });
    // And one with a tooltip.
    auto tipped = std::make_shared<UltraCanvasButton>("tipped", 300, 120, 200, 60, "With a tooltip");
    tipped->SetTooltip("What this button does");
    window->AddChild(withMenu);
    window->AddChild(plain);
    window->AddChild(other);
    window->AddChild(tipped);
    h.Frame();

    const Point2Di menuCentre = Centre(*withMenu);
    const Point2Di plainCentre = Centre(*plain);
    const Point2Di otherCentre = Centre(*other);

    // ===== A hold opens the menu, and its release clicks nothing =====
    h.Hold(menuCentre, 700, menuCentre);
    TEST("a finger resting on an element with a menu opens it", menus == 1);
    TEST("... where the finger rests", menuAt.x == menuCentre.x && menuAt.y == menuCentre.y);
    TEST("... and lifting the finger does not click the element", menuClicks == 0);

    // ===== Lifted somewhere else: still nothing is clicked =====
    menus = menuClicks = otherClicks = 0;
    h.Hold(menuCentre, 700, otherCentre);
    TEST("a hold that moves on before lifting opened the menu", menus == 1);
    TEST("... and clicks neither what was held", menuClicks == 0);
    TEST("... nor what the finger lifts over", otherClicks == 0);

    // ===== No menu: a slow press =====
    plainClicks = menus = 0;
    h.Hold(plainCentre, 700, plainCentre);
    TEST("a hold on an element with no menu clicks it when lifted", plainClicks == 1);
    TEST("... and opens no menu", menus == 0);

    // ===== A tap =====
    menus = menuClicks = 0;
    h.Send(UCEventType::MouseDown, menuCentre);
    h.Send(UCEventType::MouseUp, menuCentre);
    h.RunTimers(700);
    TEST("a tap clicks", menuClicks == 1);
    TEST("... and opens no menu, then or later", menus == 0);

    // ===== Moved off the spot before the moment is up =====
    menus = menuClicks = 0;
    h.Send(UCEventType::MouseDown, menuCentre);
    h.Send(UCEventType::MouseMove, Point2Di(menuCentre.x + 40, menuCentre.y));
    h.RunTimers(700);
    h.Send(UCEventType::MouseUp, Point2Di(menuCentre.x + 40, menuCentre.y));
    TEST("a finger that moved off the spot opens no menu", menus == 0);

    // ===== A mouse =====
    menus = menuClicks = 0;
    h.Hold(menuCentre, 700, menuCentre, false);
    TEST("a mouse's long press opens no menu", menus == 0);
    TEST("... and clicks when let go", menuClicks == 1);

    // ===== After a hold, the next tap is a tap =====
    menus = menuClicks = 0;
    h.Hold(menuCentre, 700, menuCentre);
    h.Send(UCEventType::MouseDown, menuCentre);
    h.Send(UCEventType::MouseUp, menuCentre);
    TEST("the tap after a hold clicks", menuClicks == 1);

    // ===== No tooltip from a tap =====
    // The finger's press is where it lands, and the element there counted as
    // hovered: its tooltip came up after the delay and stayed, on a phone
    // with no mouse to move away.
    const Point2Di tippedCentre = Centre(*tipped);
    h.Send(UCEventType::MouseDown, tippedCentre);
    h.Send(UCEventType::MouseUp, tippedCentre);
    TEST("a tap on an element with a tooltip asks for none",
         !UltraCanvasTooltipManager::IsPending() && !UltraCanvasTooltipManager::IsVisible());
    h.RunTimers(1500);
    TEST("... and none comes up later", !UltraCanvasTooltipManager::IsVisible());
    // A mouse: onto another element, then onto this one.
    h.Send(UCEventType::MouseMove, plainCentre, false);
    h.Send(UCEventType::MouseMove, tippedCentre, false);
    TEST("a mouse onto the same element still asks for its tooltip",
         UltraCanvasTooltipManager::IsPending() || UltraCanvasTooltipManager::IsVisible());
    h.Send(UCEventType::MouseMove, plainCentre, false);

    std::cerr << "========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
