// Tests/SliderKeyboardTest.cpp
// The keyboard and UltraCanvasSlider: a slider takes the focus and is moved by
// the keys its documentation names, in every style.
//
// It read the arrow keys, Home, End and Page Up / Down from the start, but
// never said that it accepts the focus, so the focus was refused and no key
// ever reached it. Every press, drag and key here goes through the
// application's own dispatch, as a backend delivers them:
//   - a press gives the slider the focus, Tab reaches it, and the keys step
//     its value once each;
//   - keys held with Ctrl, Alt or the command key pass it by;
//   - with two handles the keys move the one pressed last, or both without
//     changing the distance between them, and Tab goes from handle to handle
//     and then on: the keyboard is never caught in the slider;
//   - with SetFocusOnClick(false) the view beside the slider keeps its keys
//     after a drag, and Tab still reaches the slider;
//   - the focus is drawn, on the handle or as a frame;
//   - a press whose focus change takes the slider out of the window starts no
//     drag.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasWindow.h"

#include <cmath>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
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

bool Near(float a, float b) { return std::abs(a - b) < 0.01f; }

struct Harness {
    UltraCanvasApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;

    void Mouse(UCEventType type, Point2Di at, bool held = true) {
        UCEvent e;
        e.type = type;
        e.button = held ? UCMouseButton::Left : UCMouseButton::NoneButton;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = at;
        e.pointer = at;
        e.pointerGlobal = at;
        app.DispatchEvent(e);
    }

    void Click(Point2Di at) {
        Mouse(UCEventType::MouseDown, at);
        Mouse(UCEventType::MouseUp, at);
    }

    void Drag(Point2Di from, Point2Di to) {
        Mouse(UCEventType::MouseDown, from);
        Mouse(UCEventType::MouseMove, Point2Di((from.x + to.x) / 2, (from.y + to.y) / 2));
        Mouse(UCEventType::MouseMove, to);
        Mouse(UCEventType::MouseUp, to);
    }

    void Key(UCKeys key, const std::function<void(UCEvent&)>& with = nullptr) {
        UCEvent e;
        e.type = UCEventType::KeyDown;
        e.virtualKey = key;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        if (with) with(e);
        app.DispatchEvent(e);
    }

    void ShiftTab() { Key(UCKeys::Tab, [](UCEvent& e) { e.shift = true; }); }

    void Frame() {
        for (int i = 0; i < 2; ++i) window->UpdateAndRender();
    }
};

// The point of `e` at a fraction of its width and height.
Point2Di At(const UltraCanvasUIElement& e, float fx, float fy = 0.5f) {
    const Rect2Df b = e.GetBoundsInWindow();
    return Point2Di(static_cast<int>(b.x + b.width * fx), static_cast<int>(b.y + b.height * fy));
}

Rect2Di Bounds(const UltraCanvasUIElement& e) {
    const Rect2Df b = e.GetBoundsInWindow();
    return Rect2Di(static_cast<int>(b.x), static_cast<int>(b.y), static_cast<int>(b.width), static_cast<int>(b.height));
}

// A canvas with keys of its own, as a drawing program's is: it takes the
// focus on a press and counts the arrow keys it gets.
class Canvas : public UltraCanvasUIElement {
public:
    using UltraCanvasUIElement::UltraCanvasUIElement;
    int arrows = 0;
    bool AcceptsFocus() const override { return true; }
    bool OnEvent(const UCEvent& e) override {
        if (e.type == UCEventType::MouseDown) { SetFocus(true); return true; }
        if (e.type == UCEventType::KeyDown && e.virtualKey == UCKeys::Left) { ++arrows; return true; }
        return false;
    }
};

// A field that does something when the focus leaves it, as one does that
// commits what was typed and builds its panel again.
class Leaving : public UltraCanvasUIElement {
public:
    using UltraCanvasUIElement::UltraCanvasUIElement;
    std::function<void()> onLeave;
    bool AcceptsFocus() const override { return true; }
    bool OnEvent(const UCEvent& e) override {
        if (e.type == UCEventType::FocusLost && onLeave) onLeave();
        return false;
    }
};

// What bubbles up to it unhandled.
class KeyLog : public UltraCanvasContainer {
public:
    using UltraCanvasContainer::UltraCanvasContainer;
    std::vector<UCKeys> keys;
    bool OnEvent(const UCEvent& e) override {
        if (e.type == UCEventType::KeyDown) keys.push_back(e.virtualKey);
        return UltraCanvasContainer::OnEvent(e);
    }
};

// ===== THE KEYS OF A SLIDER WITH ONE HANDLE =====
void TestKeys(Harness& h, KeyLog& page) {
    std::cerr << "\n--- One handle ---" << std::endl;
    auto slider = CreateHorizontalSlider("one", 20, 20, 216, 24, 0.0f, 100.0f);
    slider->SetStep(5.0f);
    int changes = 0;
    slider->onValueChanged = [&changes](float) { ++changes; };
    page.AddChild(slider);
    h.Frame();

    TEST("a slider accepts the focus", slider->AcceptsFocus() && slider->CanReceiveFocus());
    h.Click(At(*slider, 0.5f));
    TEST("a press on it gives it the focus", slider->IsFocused());
    TEST("and sets its value", Near(slider->GetValue(), 50.0f));

    changes = 0;
    h.Key(UCKeys::Right);
    TEST("Right steps it up", Near(slider->GetValue(), 55.0f));
    h.Key(UCKeys::Up);
    TEST("Up steps it up", Near(slider->GetValue(), 60.0f));
    h.Key(UCKeys::Left);
    h.Key(UCKeys::Down);
    TEST("Left and Down step it down", Near(slider->GetValue(), 50.0f));
    TEST("every key reports one value", changes == 4);
    h.Key(UCKeys::PageUp);
    TEST("Page Up is ten steps", Near(slider->GetValue(), 100.0f));
    h.Key(UCKeys::PageDown);
    TEST("Page Down is ten steps back", Near(slider->GetValue(), 50.0f));
    h.Key(UCKeys::End);
    TEST("End goes to the maximum", Near(slider->GetValue(), 100.0f));
    page.keys.clear();
    h.Key(UCKeys::Right);
    TEST("a key at the end is still the slider's (the page does not scroll by it)", page.keys.empty());
    h.Key(UCKeys::Home);
    TEST("Home goes to the minimum", Near(slider->GetValue(), 0.0f));

    // Shortcuts are the window's: they pass the slider and bubble up.
    slider->SetValue(50.0f);
    page.keys.clear();
    h.Key(UCKeys::Right, [](UCEvent& e) { e.alt = true; });
    h.Key(UCKeys::Left, [](UCEvent& e) { e.ctrl = true; });
    h.Key(UCKeys::Home, [](UCEvent& e) { e.meta = true; });
    TEST("Alt+Right, Ctrl+Left and Cmd+Home do not move it", Near(slider->GetValue(), 50.0f));
    TEST("they go on to what the slider is in", page.keys.size() == 3);

    // A slider with no step moves by a hundredth of its range.
    slider->SetStep(0.0f);
    h.Key(UCKeys::Right);
    TEST("with step 0 a key is 1% of the range", Near(slider->GetValue(), 51.0f));

    slider->SetDisabled(true);
    TEST("a disabled slider cannot receive the focus", !slider->CanReceiveFocus());
    page.RemoveChild(slider);
}

// ===== EVERY STYLE =====
// `mark` is the ring's colour looked for. It has to stand out 3:1 from the
// theme's tracks and handles, or the slider draws the text's colour instead.
void TestStyles(Harness& h, KeyLog& page, const std::string& look, const Color& mark) {
    std::cerr << "\n--- Every style, " << look << " ---" << std::endl;
    struct Style { const char* name; SliderStyle style; float w, h; };
    const Style styles[] = {
        {"Horizontal", SliderStyle::Horizontal, 200, 24}, {"Vertical", SliderStyle::Vertical, 24, 200},
        {"Circular", SliderStyle::Circular, 90, 90},      {"Progress", SliderStyle::Progress, 200, 24},
        {"Knob", SliderStyle::Knob, 90, 90},              {"Field", SliderStyle::Field, 200, 24},
        {"Seek", SliderStyle::Seek, 200, 24},             {"Ruler", SliderStyle::Ruler, 200, 50},
        {"Segmented", SliderStyle::Segmented, 200, 24},
    };
    for (const Style& s : styles) {
        auto slider = CreateSlider(s.name, 40, 40, s.w, s.h);
        slider->SetSliderStyle(s.style);
        slider->SetRange(0.0f, 100.0f);
        slider->SetStep(1.0f);
        slider->SetValue(50.0f);
        slider->GetStyle().focusRingColor = mark;
        page.AddChild(slider);
        h.Frame();
        const bool markedBefore = DisplayTest::RowShows(h.window, Bounds(*slider), mark);
        h.Click(At(*slider, 0.5f));
        const std::string name = s.name;
        TEST(name + ": a press gives it the focus", slider->IsFocused());
        h.Key(UCKeys::Home);
        const bool home = Near(slider->GetValue(), 0.0f);
        h.Key(UCKeys::Right);
        h.Key(UCKeys::Up);
        TEST(name + ": the keys move it", home && Near(slider->GetValue(), 2.0f));
        h.Mouse(UCEventType::MouseMove, Point2Di(560, 380), false);
        slider->RequestRedraw();
        h.Frame();
        // Seek shows its thumb, which it otherwise shows under the pointer.
        TEST(name + ": the focus shows", !markedBefore &&
             DisplayTest::RowShows(h.window, Bounds(*slider), s.style == SliderStyle::Seek
                                   ? slider->GetStyle().activeTrackColor : mark, DisplayTest::Look::Area));
        slider->GetStyle().hasFocusRing = false;
        slider->RequestRedraw();
        h.Frame();
        TEST(name + ": and is not drawn with hasFocusRing off",
             !DisplayTest::RowShows(h.window, Bounds(*slider), mark));
        page.RemoveChild(slider);
    }

    // A ring too faint for the field it is drawn on takes the text's colour,
    // all the way round.
    auto faint = CreateSlider("faint", 40, 40, 200, 24);
    faint->SetSliderStyle(SliderStyle::Field);
    faint->GetStyle().trackColor = Color(220, 220, 220);
    faint->GetStyle().focusRingColor = Color(255, 0, 255);
    faint->GetStyle().textColor = Color(0, 90, 0);
    faint->GetStyle().cornerRadius = 0.0f;
    page.AddChild(faint);
    h.Frame();
    const int sidesBefore = DisplayTest::RingSides(h.window, Bounds(*faint), Color(0, 90, 0));
    faint->SetFocus(true);
    h.Frame();
    TEST("a ring too faint for its field takes the text's colour",
         sidesBefore == 0 && DisplayTest::RingSides(h.window, Bounds(*faint), Color(0, 90, 0)) == 4 &&
         !DisplayTest::RowShows(h.window, Bounds(*faint), Color(255, 0, 255)));
    page.RemoveChild(faint);

    // The rim follows every handle's shape.
    const SliderHandleShape shapes[] = {
        SliderHandleShape::Circle, SliderHandleShape::Square, SliderHandleShape::Triangle, SliderHandleShape::Diamond,
        SliderHandleShape::Pointer, SliderHandleShape::Bar, SliderHandleShape::Block, SliderHandleShape::FaderCap,
        SliderHandleShape::NoHandle };
    int shown = 0;
    for (SliderHandleShape shape : shapes) {
        auto slider = CreateHorizontalSlider("shape", 40, 40, 200, 40, 0.0f, 100.0f);
        slider->GetStyle().handleShape = shape;
        slider->GetStyle().focusRingColor = mark;
        page.AddChild(slider);
        h.Frame();
        slider->SetFocus(true);
        h.Frame();
        if (DisplayTest::RowShows(h.window, Bounds(*slider), mark)) ++shown;
        page.RemoveChild(slider);
    }
    TEST("the focus shows on every handle shape, and without a handle", shown == 9);

    // A rim nobody could see on the handle is drawn in the text's colour.
    auto pale = CreateHorizontalSlider("pale", 40, 40, 200, 24, 0.0f, 100.0f);
    pale->GetStyle().focusRingColor = Colors::Transparent;   // the active track's colour, not the theme's
    pale->GetStyle().activeTrackColor = Color(255, 200, 0);
    pale->GetStyle().handleColor = Colors::White;
    pale->GetStyle().handleBorderColor = Colors::White;
    pale->GetStyle().textColor = Color(0, 90, 0);
    page.AddChild(pale);
    pale->SetFocus(true);
    h.Frame();
    TEST("an amber slider's rim on its white handle takes the text's colour",
         DisplayTest::RowShows(h.window, Bounds(*pale), Color(0, 90, 0)));
    page.RemoveChild(pale);
}

// ===== TAB =====
void TestTab(Harness& h, KeyLog& page) {
    std::cerr << "\n--- Tab ---" << std::endl;
    auto before = std::make_shared<UltraCanvasButton>("before", 20, 20, 100, 28, "Before");
    auto slider = CreateHorizontalSlider("tabbed", 20, 60, 216, 24, 0.0f, 100.0f);
    auto level = CreateHorizontalSlider("level", 20, 100, 216, 24, 0.0f, 100.0f);
    level->SetAcceptsFocus(false);
    auto after = std::make_shared<UltraCanvasButton>("after", 20, 140, 100, 28, "After");
    for (const std::shared_ptr<UltraCanvasUIElement>& e :
         std::vector<std::shared_ptr<UltraCanvasUIElement>>{before, slider, level, after}) page.AddChild(e);
    h.Frame();

    before->SetFocus(true);
    h.Key(UCKeys::Tab);
    TEST("Tab goes from the button to the slider", slider->IsFocused());
    h.Key(UCKeys::Tab);
    TEST("and on, past one that takes no focus", after->IsFocused());
    h.Click(At(*level, 0.75f));
    TEST("a press on that one moves it and leaves the focus", level->GetValue() > 60.0f && after->IsFocused());
    h.ShiftTab();
    TEST("Shift+Tab goes back to the slider", slider->IsFocused());
    h.ShiftTab();
    TEST("and back to the button", before->IsFocused());
    page.RemoveChild(before);
    page.RemoveChild(slider);
    page.RemoveChild(level);
    page.RemoveChild(after);
}

// ===== TWO HANDLES =====
void TestRange(Harness& h, KeyLog& page) {
    std::cerr << "\n--- Two handles ---" << std::endl;
    auto before = std::make_shared<UltraCanvasButton>("before", 20, 20, 100, 28, "Before");
    auto range = CreateRangeSlider("range", 20, 60, 216, 24, 0.0f, 100.0f, 20.0f, 60.0f);
    range->SetStep(10.0f);
    range->SetRangeValues(20.0f, 60.0f);
    auto after = std::make_shared<UltraCanvasButton>("after", 20, 100, 100, 28, "After");
    page.AddChild(before);
    page.AddChild(range);
    page.AddChild(after);
    h.Frame();
    auto is = [&range](float lower, float upper) {
        return Near(range->GetLowerValue(), lower) && Near(range->GetUpperValue(), upper);
    };

    before->SetFocus(true);
    h.Key(UCKeys::Tab);
    TEST("Tab reaches it, with both handles", range->IsFocused() && range->GetActiveHandle() == RangeHandle::NoneRange);
    h.Key(UCKeys::Right);
    TEST("a key moves both", is(30.0f, 70.0f));
    h.Key(UCKeys::End);
    TEST("End moves both as far as the upper goes", is(60.0f, 100.0f));
    h.Key(UCKeys::Right);
    TEST("and no further: the distance stays", is(60.0f, 100.0f));
    h.Key(UCKeys::Home);
    TEST("Home moves both to the start", is(0.0f, 40.0f));

    h.Key(UCKeys::Tab);
    TEST("Tab goes to the lower handle", range->IsFocused() && range->GetActiveHandle() == RangeHandle::Lower);
    h.Key(UCKeys::Right);
    TEST("a key moves the lower alone", is(10.0f, 40.0f));
    h.Key(UCKeys::End);
    TEST("End brings it up to the upper", is(40.0f, 40.0f));
    h.Key(UCKeys::Home);
    h.Key(UCKeys::Tab);
    TEST("Tab goes on to the upper handle", range->IsFocused() && range->GetActiveHandle() == RangeHandle::Upper);
    h.Key(UCKeys::PageUp);
    TEST("Page Up moves the upper alone", is(0.0f, 100.0f));
    h.Key(UCKeys::Left);
    TEST("and Left", is(0.0f, 90.0f));
    h.Key(UCKeys::Tab);
    TEST("Tab leaves after the upper handle", after->IsFocused());

    h.ShiftTab();
    TEST("Shift+Tab comes back", range->IsFocused());
    h.ShiftTab();
    TEST("and leaves for what is before", before->IsFocused());

    // The handle pressed last keeps the keys after the release.
    range->SetRangeValues(20.0f, 80.0f);
    h.Click(At(*range, 0.78f));
    TEST("a press near the upper handle takes the focus", range->IsFocused() && range->GetActiveHandle() == RangeHandle::Upper);
    const float upper = range->GetUpperValue();
    h.Key(UCKeys::Left);
    TEST("the keys then move that handle alone", is(20.0f, upper - 10.0f));
    h.ShiftTab();
    TEST("Shift+Tab goes to the lower handle", range->IsFocused() && range->GetActiveHandle() == RangeHandle::Lower);

    // Alone in the window Tab comes round to it: both handles again.
    page.RemoveChild(before);
    page.RemoveChild(after);
    h.Key(UCKeys::Tab);
    h.Key(UCKeys::Tab);
    TEST("with nothing else to go to, Tab comes round", range->IsFocused() && range->GetActiveHandle() == RangeHandle::NoneRange);
    page.RemoveChild(range);
}

// ===== BESIDE A VIEW WITH KEYS OF ITS OWN =====
void TestBesideCanvas(Harness& h, KeyLog& page) {
    std::cerr << "\n--- Beside a canvas ---" << std::endl;
    auto canvas = std::make_shared<Canvas>("canvas", 20, 60, 200, 100);
    auto slider = CreateHorizontalSlider("size", 20, 20, 216, 24, 0.0f, 100.0f);
    slider->SetFocusOnClick(false);
    page.AddChild(slider);
    page.AddChild(canvas);
    h.Frame();
    h.Click(At(*canvas, 0.5f));
    h.Drag(At(*slider, 0.2f), At(*slider, 0.7f));
    TEST("a drag moves the slider", slider->GetValue() > 50.0f);
    TEST("and leaves the canvas its focus", canvas->IsFocused() && !slider->IsFocused());
    const float value = slider->GetValue();
    h.Key(UCKeys::Left);
    TEST("the next arrow key is the canvas's", canvas->arrows == 1 && Near(slider->GetValue(), value));
    h.ShiftTab();
    TEST("Tab still reaches the slider", slider->IsFocused());
    h.Key(UCKeys::Left);
    TEST("and the key is the slider's then", canvas->arrows == 1 && Near(slider->GetValue(), value - 1.0f));
    page.RemoveChild(slider);
    page.RemoveChild(canvas);
}

// ===== A PRESS THAT TAKES THE SLIDER AWAY =====
void TestRebuiltPanel(Harness& h, KeyLog& page) {
    std::cerr << "\n--- A panel built again ---" << std::endl;
    auto field = std::make_shared<Leaving>("field", 20, 60, 200, 28);
    auto slider = CreateHorizontalSlider("rebuilt", 20, 20, 216, 24, 0.0f, 100.0f);
    page.AddChild(slider);
    page.AddChild(field);
    h.Frame();
    std::weak_ptr<UltraCanvasSlider> watched = slider;
    const Point2Di at = At(*slider, 0.5f);
    slider.reset();
    field->onLeave = [&page, &watched]() {
        if (auto gone = watched.lock()) page.RemoveChild(gone);
    };
    field->SetFocus(true);
    int presses = 0;
    if (auto s = watched.lock()) s->onPress = [&presses](const UCEvent&) { ++presses; };
    h.Click(at);
    TEST("a slider removed by the press's own focus change starts no drag", presses == 0 && watched.expired());
    page.RemoveChild(field);
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Slider Keyboard Suite"                  << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("SliderKeyboardTest")) SKIP_ALL("application would not initialise");

    // The theme is the test's, not the one this machine is set to.
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    WindowConfig cfg;
    cfg.title = "SliderKeyboardTest";
    cfg.width = 600;
    cfg.height = 400;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    auto page = std::make_shared<KeyLog>("page", 0, 0, 600, 400);
    window->AddChild(page);
    Harness h{app, window};
    h.Frame();

    TestKeys(h, *page);
    TestStyles(h, *page, "light", Color(170, 0, 170));
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Dark());
    TestStyles(h, *page, "dark", Color(255, 0, 255));
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    TestTab(h, *page);
    TestRange(h, *page);
    TestBesideCanvas(h, *page);
    TestRebuiltPanel(h, *page);

    std::cerr << "\n" << testCount << " checks, " << failCount << " failed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
