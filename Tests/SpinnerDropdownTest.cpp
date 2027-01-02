// Tests/SpinnerDropdownTest.cpp
// The spinner as an editable combo box: SpinnerLayout::DropdownRight, a list
// of its own values (SetDropdownValues) and a typed value that applies with
// every key (SetUpdateWhileTyping) - ArtCreator's line width field.
//
//   - a click on the arrow opens the list, a second one closes it; a click
//     on the field types; Alt+Down opens the list
//   - Up, Down and Return go through the open list and choose from it
//   - the list offers the values given, the field takes any other
//   - every typed key that makes a number inside the range is reported,
//     IsEditing() true while it is; Return reports nothing twice; Escape
//     goes back to the value before; onEditingFinished ends either
//   - without SetUpdateWhileTyping a value applies on Return, as before
//   - a list spinner still opens anywhere on its field
//   - the wheel over a spinner steps it; with SetWheelNeedsFocus only once it
//     has the focus
//
// Every event goes through the application's own dispatch. Opens a real
// window, so it runs under Xvfb (xvfb-run -a) and skips itself without a
// DISPLAY - unless ULTRACANVAS_TEST_DISPLAY_REQUIRED=1, where that fails.
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasSpinner.h"
#include "UltraCanvasWindow.h"

#include <cmath>
#include <cstdlib>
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
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                   \
            std::cerr << "FAIL: a display was required, and " << reason << std::endl; \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

struct Driver {
    UltraCanvasApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;

    void Mouse(UCEventType type, int x, int y) {
        UCEvent e;
        e.type = type;
        e.button = UCMouseButton::Left;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = Point2Di(x, y);
        e.pointer = e.pointerWindow;
        app.DispatchEvent(e);
    }
    void Click(int x, int y) { Mouse(UCEventType::MouseDown, x, y); Mouse(UCEventType::MouseUp, x, y); }
    void Wheel(int x, int y, int delta) {
        Mouse(UCEventType::MouseMove, x, y);
        UCEvent e;
        e.type = UCEventType::MouseWheel;
        e.wheelDelta = delta;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        e.pointerWindow = Point2Di(x, y);
        e.pointer = e.pointerWindow;
        app.DispatchEvent(e);
    }
    void Key(UCKeys key, const std::string& text = "", bool alt = false) {
        UCEvent e;
        e.type = UCEventType::KeyDown;
        e.virtualKey = key;
        e.text = text;
        e.alt = alt;
        if (text.size() == 1) e.character = text[0];
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        app.DispatchEvent(e);
    }
    void Type(const std::string& characters) {
        for (char c : characters) Key(static_cast<UCKeys>(c), std::string(1, c));
    }
};

bool Same(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) if (std::fabs(a[i] - b[i]) > 1e-9) return false;
    return true;
}

} // namespace

int main() {
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");
    UltraCanvasApplication app;
    if (!app.Initialize("SpinnerDropdownTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "SpinnerDropdownTest";
    cfg.width = 300;
    cfg.height = 480;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    // A field from x 20 to 120, its arrow the last 16 px.
    auto width = CreateSpinner("width", 20, 20, 100, 24);
    width->SetDecimals(2);
    width->SetSnapToStep(false);
    width->SetRange(0, 400);
    width->SetValue(2);
    width->SetLayout(SpinnerLayout::DropdownRight);
    width->SetButtonThickness(16);
    width->SetDropdownValues({ 0, 0.25, 0.5, 0.75, 1, 2, 4, 8, 16, 24, 36, 900 });
    width->SetUpdateWhileTyping(true);
    std::vector<double> reported;
    std::vector<bool> whileEditing;
    int finished = 0;
    auto* field = width.get();
    width->onValueChanged = [&reported, &whileEditing, field](double v) { reported.push_back(v); whileEditing.push_back(field->IsEditing()); };
    width->onEditingFinished = [&finished]() { ++finished; };
    window->AddChild(width);

    // A list spinner, as before
    auto size = CreateListSpinner("size", 20, 420, 100, 24, { "Small", "Medium", "Large" });
    size->SetDropdownEnabled(true);
    window->AddChild(size);
    // A number whose field opens the grid's list on a click
    auto count = CreateIntSpinner("count", 150, 420, 100, 24, 0, 10, 3, 1);
    count->SetDropdownEnabled(true);
    window->AddChild(count);
    DisplayTest::Frame(window, { width, size, count });

    Driver d{ app, window };
    TEST("the field has no step buttons but an arrow", !width->HasButtons() && width->HasDropButton());

    // ----- the list -----
    d.Click(112, 32);
    TEST("a click on the arrow opens the list", width->IsDropdownOpen());
    d.Click(112, 32);
    TEST("a second one closes it", !width->IsDropdownOpen());
    TEST("neither changes the value", reported.empty() && width->GetValue() == 2);

    d.Key(UCKeys::Down, "", true);
    TEST("Alt+Down opens the list", width->IsDropdownOpen());
    d.Key(UCKeys::Down);
    d.Key(UCKeys::Down);
    TEST("Down moves through the open list and leaves the value", reported.empty());
    d.Key(UCKeys::Return);
    TEST("Return chooses: the second value, 0.25", Same(reported, { 0.25 }) && width->GetValue() == 0.25);
    TEST("and closes the list", !width->IsDropdownOpen());

    reported.clear();
    d.Key(UCKeys::Down, "", true);
    d.Key(UCKeys::Up);
    d.Key(UCKeys::Return);
    TEST("Up from the top is the last value in range, 36 (900 is not offered)", Same(reported, { 36 }));

    // ----- typing -----
    reported.clear(); whileEditing.clear(); finished = 0;
    d.Click(50, 32);
    TEST("a click on the field types, and opens no list", width->IsEditing() && !width->IsDropdownOpen());
    TEST("and changes nothing by itself", reported.empty());
    d.Type("12.5");
    TEST("every key applies what is typed so far: 1, 12, 12.5", Same(reported, { 1, 12, 12.5 }));
    TEST("each said to be typing", whileEditing == std::vector<bool>({ true, true, true }));
    TEST("the typing is not finished yet", finished == 0);
    d.Key(UCKeys::Return, "\r");
    TEST("Return ends it and reports nothing again", finished == 1 && reported.size() == 3 && !width->IsEditing());
    TEST("a value the list does not offer stays", width->GetValue() == 12.5);

    reported.clear(); finished = 0;
    d.Click(50, 32);
    d.Type("7");
    d.Key(UCKeys::Backspace);
    TEST("an emptied field keeps the last value", Same(reported, { 7 }));
    d.Type("3");
    d.Key(UCKeys::Escape);
    TEST("Escape goes back to the value before the typing", width->GetValue() == 12.5 && Same(reported, { 7, 3, 12.5 }));
    TEST("and ends it", finished == 1 && !width->IsEditing());

    reported.clear();
    d.Click(50, 32);
    d.Type("999");
    TEST("a number past the range waits: 9, 99", Same(reported, { 9, 99 }));
    d.Key(UCKeys::Return, "\r");
    TEST("and Return takes the nearest value in it", width->GetValue() == 400);

    reported.clear(); finished = 0;
    d.Click(50, 32);
    d.Type("5");
    d.Click(112, 32);
    TEST("the arrow ends the typing and opens the list", finished == 1 && width->IsDropdownOpen() && width->GetValue() == 5);
    d.Type("6");
    TEST("a digit closes the list and is typed", !width->IsDropdownOpen() && width->IsEditing() && width->GetValue() == 6);
    d.Key(UCKeys::Return, "\r");

    reported.clear();
    width->SetUpdateWhileTyping(false);
    d.Click(50, 32);
    d.Type("21");
    TEST("without it nothing applies while typing", reported.empty());
    d.Key(UCKeys::Return, "\r");
    TEST("but on Return", Same(reported, { 21 }));

    d.Key(UCKeys::Down);
    TEST("Down steps while the list is closed", width->GetValue() == 20);

    // ----- the other spinners -----
    d.Click(50, 432);
    TEST("a list spinner's list opens anywhere on its field", size->IsDropdownOpen());
    d.Click(50, 432);
    TEST("and closes", !size->IsDropdownOpen());
    d.Click(180, 432);
    TEST("a number with the dropdown on: a click opens the list", count->IsDropdownOpen());
    d.Mouse(UCEventType::MouseDoubleClick, 180, 432);
    TEST("a double click types into it", !count->IsDropdownOpen() && count->IsEditing());


    // ----- the wheel -----
    auto plain = CreateIntSpinner("plain", 200, 20, 80, 24, 0, 100, 50);
    window->AddChild(plain);
    window->UpdateAndRender();
    window->ClearFocus();
    d.Wheel(220, 32, 1);
    TEST("the wheel over a spinner steps it", plain->GetValue() == 51);
    plain->SetWheelNeedsFocus(true);
    d.Wheel(220, 32, 1);
    TEST("with SetWheelNeedsFocus not without the focus", plain->GetValue() == 51);
    plain->SetFocus();
    d.Wheel(220, 32, 1);
    TEST("but with it", plain->GetValue() == 52);

    std::cerr << testCount - failCount << " of " << testCount << " passed" << std::endl;
    return failCount;
}
