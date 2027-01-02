// Tests/ColorPickerScreenPickTest.cpp
// The colour picker's own eyedropper: the button that picks a colour anywhere
// in the window.
//
// The pointer is given to the element under it on every mouse event, before
// the picker's event filter sees the event. So the release of the click that
// started the pick put the arrow back, and the eyedropper came only with the
// next move - and every further move set the pointer twice, which flickered.
//
// The picker keeps its colour as HSV. HSV() cut the decimals off, so the
// colour it held, and showed as Hex, was often a step below the one picked.
//
// The filter stayed on the window for good. A picker taken out of a window
// that stayed open was called by it, freed, on the next event.
//
// Every event goes through the application's own dispatch, as the backend
// delivers it. Opens a real window, so it runs under Xvfb (xvfb-run -a) and
// skips itself without a DISPLAY.
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasColorPicker.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasWindow.h"

#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>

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
        return failCount ? 1 : 0;                                             \
    } while (0)

namespace {

constexpr int PickerX = 10, PickerY = 10, PickerW = 290;
constexpr int CanvasX = 320, CanvasY = 10, CanvasW = 200, CanvasH = 300;
constexpr int OnCanvasX = CanvasX + 60, OnCanvasY = CanvasY + 60;

void Send(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindow>& window,
          UCEventType type, int x, int y, UCMouseButton button = UCMouseButton::Left) {
    UCEvent e;
    e.type = type;
    e.button = (type == UCEventType::MouseMove) ? UCMouseButton::NoneButton : button;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    e.pointerWindow = Point2Di(x, y);
    e.pointer = e.pointerWindow;
    app.DispatchEvent(e);
}

// How many of the colours on a grid through the whole cube, its edges
// included, come back changed from a conversion and its reverse.
template <typename Convert>
int ChangedColours(Convert convert) {
    int changed = 0;
    for (int r = 0; r <= 255; r += 3) {
        for (int g = 0; g <= 255; g += 3) {
            for (int b = 0; b <= 255; b += 3) {
                const Color c(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), 255);
                if (!(convert(c) == c)) ++changed;
            }
        }
    }
    return changed;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Colour Picker Screen Pick Suite"       << std::endl;
    std::cerr << "========================================" << std::endl;

    // ----- The colour, without a window -----
    TEST("every colour is itself again after HSV", ChangedColours([](const Color& c) {
        float h, s, v;
        RGBToHSV(c, h, s, v);
        return HSV(h, s, v, c.a);
    }) == 0);
    TEST("and after HSL", ChangedColours([](const Color& c) {
        float h, s, l;
        RGBToHSL(c, h, s, l);
        return HSLToRGB(h, s, l, c.a);
    }) == 0);

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("ColorPickerScreenPickTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "ColorPickerScreenPickTest";
    cfg.width = 540;
    cfg.height = 560;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();   // UpdateAndRender() is a no-op on an unmapped window
    DisplayTest::ActivateWindow(app, window);

    auto picker = CreateColorPicker("picker", Colors::White, PickerX, PickerY, PickerW, 470);
    picker->SetColor(Colors::White, false);
    window->AddChild(picker);

    // An element with a pointer of its own, in the colour that was read as
    // #830109 off a picture where it is #830209.
    const Color Picked(0x83, 0x02, 0x09, 255);
    auto canvas = std::make_shared<UltraCanvasContainer>("canvas", CanvasX, CanvasY, CanvasW, CanvasH);
    canvas->SetBackgroundColor(Picked);
    canvas->SetMouseCursor(UCMouseCursor::Cross);
    window->AddChild(canvas);
    DisplayTest::Frame(window, {picker, canvas});

    // The pointer as the application set it for a move, before the picker's
    // own filter (installed later) has its turn.
    UCMouseCursor atFilter = UCMouseCursor::Default;
    window->InstallEventFilter("ColorPickerScreenPickTest",
                               [&](const UCEvent&) { atFilter = window->GetCurrentMouseCursor(); return false; },
                               {UCEventType::MouseMove});

    auto pointer = [&]() { return window->GetCurrentMouseCursor(); };

    Send(app, window, UCEventType::MouseMove, OnCanvasX, OnCanvasY);
    TEST("an element shows its own pointer", pointer() == UCMouseCursor::Cross);

    // ----- The button: below the wheel, its place is not public -----
    int buttonX = 0, buttonY = 0;
    for (int y = PickerY + PickerW; y < PickerY + 470 && !picker->IsScreenPickActive(); y += 6) {
        for (int x = PickerX + 4; x < PickerX + PickerW && !picker->IsScreenPickActive(); x += 6) {
            Send(app, window, UCEventType::MouseMove, x, y);
            Send(app, window, UCEventType::MouseDown, x, y);
            if (picker->IsScreenPickActive()) { buttonX = x; buttonY = y; break; }
            Send(app, window, UCEventType::MouseUp, x, y);
        }
    }
    TEST("the pick button was found", picker->IsScreenPickActive());
    TEST("pressed, the pointer is the eyedropper", pointer() == UCMouseCursor::Eyedropper);
    Send(app, window, UCEventType::MouseUp, buttonX, buttonY);
    TEST("and it still is once the button is let go, with the mouse not moved",
         pointer() == UCMouseCursor::Eyedropper);

    // ----- Over the other element -----
    Send(app, window, UCEventType::MouseMove, OnCanvasX, OnCanvasY);
    TEST("over an element with a pointer of its own it stays", pointer() == UCMouseCursor::Eyedropper);
    TEST("without that element's being set in between", atFilter == UCMouseCursor::Eyedropper);
    Send(app, window, UCEventType::MouseWheel, OnCanvasX, OnCanvasY, UCMouseButton::NoneButton);
    TEST("and through the wheel", pointer() == UCMouseCursor::Eyedropper);

    // ----- The pick -----
    Color reported = Colors::White;
    picker->onColorChanged = [&](const Color& c) { reported = c; };
    Send(app, window, UCEventType::MouseDown, OnCanvasX, OnCanvasY);
    TEST("a click ends the pick", !picker->IsScreenPickActive());
    TEST("and the element has its pointer back at once", pointer() == UCMouseCursor::Cross);
    Send(app, window, UCEventType::MouseUp, OnCanvasX, OnCanvasY);
    TEST("the colour is the one on the screen, not a step off it", picker->GetColor() == Picked);
    TEST("as reported to the host", reported == Picked);

    // ----- Escape -----
    picker->StartScreenPick();
    TEST("started from code it is the eyedropper too", pointer() == UCMouseCursor::Eyedropper);
    UCEvent escape;
    escape.type = UCEventType::KeyDown;
    escape.virtualKey = UCKeys::Escape;
    escape.targetWindow = window;
    escape.nativeWindowHandle = window->GetNativeHandle();
    app.DispatchEvent(escape);
    TEST("Escape ends it", !picker->IsScreenPickActive() && pointer() == UCMouseCursor::Cross);

    // ----- A busy pointer in between -----
    picker->StartScreenPick();
    window->ShowBusyPointer(0, 0);
    TEST("a busy pointer shows over it", pointer() == UCMouseCursor::AppStarting);
    window->HideBusyPointer();
    TEST("and leaves the eyedropper behind", pointer() == UCMouseCursor::Eyedropper);

    // ----- The picker taken away while it waits for the click -----
    window->RemoveChild(picker);
    TEST("a picker taken out of the window ends the pick",
         !picker->IsScreenPickActive() && !window->IsMouseCursorHeld());
    TEST("and its eyedropper goes with it", pointer() == UCMouseCursor::Cross);

    // ----- The same picker, put back -----
    // It took its filter for installed still, so here a click was no pick.
    window->AddChild(picker);
    DisplayTest::Frame(window, {picker, canvas});
    picker->SetColor(Colors::White, false);
    picker->StartScreenPick();
    Send(app, window, UCEventType::MouseDown, OnCanvasX, OnCanvasY);
    Send(app, window, UCEventType::MouseUp, OnCanvasX, OnCanvasY);
    TEST("put back into a window it picks again",
         !picker->IsScreenPickActive() && picker->GetColor() == Picked);

    // ----- A picker that is gone -----
    // Its filter stayed on the window and was called with it on every event.
    // The checks on `gone` only say that it is gone; what reads freed memory
    // is the event after it (valgrind and AddressSanitizer name it), once the
    // weak pointer no longer keeps the memory.
    std::weak_ptr<UltraCanvasColorPicker> gone = picker;
    window->RemoveChild(picker);
    picker.reset();
    TEST("a removed picker is not kept", gone.expired());
    gone.reset();
    Send(app, window, UCEventType::MouseMove, OnCanvasX, OnCanvasY);
    Send(app, window, UCEventType::MouseDown, OnCanvasX, OnCanvasY);
    Send(app, window, UCEventType::MouseUp, OnCanvasX, OnCanvasY);
    TEST("and the window goes on without it", pointer() == UCMouseCursor::Cross);

    // ----- A host that closes the picker on the colour it picked -----
    // Inside the picker's own filter, and with the last reference to it.
    picker = CreateColorPicker("closing", Colors::White, PickerX, PickerY, PickerW, 470);
    window->AddChild(picker);
    DisplayTest::Frame(window, {picker, canvas});
    gone = picker;
    Color closedWith = Colors::White;
    picker->onColorChanged = [&](const Color& c) {
        closedWith = c;
        auto closing = std::move(picker);
        window->RemoveChild(closing);
    };
    picker->StartScreenPick();
    Send(app, window, UCEventType::MouseDown, OnCanvasX, OnCanvasY);
    TEST("a picker closed by its own pick hands the colour over first", closedWith == Picked);
    TEST("is gone after it", gone.expired());
    gone.reset();
    TEST("and leaves no eyedropper", !window->IsMouseCursorHeld() && pointer() == UCMouseCursor::Cross);
    Send(app, window, UCEventType::MouseUp, OnCanvasX, OnCanvasY);

    // ----- Filters that come and go while they run -----
    std::string ran;
    auto filter = [&](const std::string& id, std::function<void()> act) {
        window->InstallEventFilter(id, [&ran, id, act](const UCEvent&) {
            if (act) act();
            ran += id;   // what the filter holds is still there
            return false;
        }, {UCEventType::MouseMove});
    };
    filter("a", [&]() { window->UnInstallWindowEventFilter("a"); });
    filter("b", [&]() {
        window->UnInstallWindowEventFilter("c");
        window->UnInstallWindowEventFilter("b");
        for (const char* id : {"e", "f", "g", "h"}) filter(id, nullptr);
    });
    filter("c", nullptr);
    filter("d", nullptr);
    Send(app, window, UCEventType::MouseMove, OnCanvasX, OnCanvasY);
    TEST("one that takes itself off ends, one taken off is not called, the next one is", ran == "abd");
    ran.clear();
    Send(app, window, UCEventType::MouseMove, OnCanvasX, OnCanvasY);
    TEST("and those added in between have the next event", ran == "defgh");
    for (const char* id : {"d", "e", "f", "g", "h"}) window->UnInstallWindowEventFilter(id);
    window->UnInstallWindowEventFilter("ColorPickerScreenPickTest");

    std::cerr << "----------------------------------------" << std::endl;
    std::cerr << (testCount - failCount) << " / " << testCount << " passed" << std::endl;
    return failCount ? 1 : 0;
}
