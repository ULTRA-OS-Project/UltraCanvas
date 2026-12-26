// Tests/TextAreaMarkdownCheckboxTest.cpp
// Task lists in the Markdown view of a real UltraCanvasTextArea, in a window:
//   - "- [ ] text" shows a drawn box in place of the bullet and the brackets;
//   - a click on it ticks the item in the text, and one Undo takes that back;
//     the caret, the selection and the view stay where they are;
//   - a press dragged off the box ticks nothing;
//   - the caret's line, shown as source, ticks at its "[ ]";
//   - a read-only area shows the boxes and leaves them alone;
//   - Enter goes on with an unticked box, whatever the list's marker.
// Runs headless under Xvfb; skips when there is no display.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"
#include "DisplayRequired.h"

#include <cstdlib>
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
        return 0;                                                             \
    } while (0)

namespace {

const Color kChecked(200, 0, 0);

class Area : public UltraCanvasTextArea {
public:
    using UltraCanvasTextArea::UltraCanvasTextArea;

    const LineLayoutBase* Layout(int line) { return GetActualLineLayout(line); }
    bool HasBox(int line) { return Layout(line) && Layout(line)->checkbox.has_value(); }
    // The middle of the line's box in the element, which is at 0,0 in the
    // window. The place of a rendered line's first column is told as if it were
    // source, so without the indent of its text.
    Point2Di Box(int line) {
        const LineLayoutBase* l = Layout(line);
        if (!l || !l->checkbox) return {-100, -100};
        const Rect2Di start = LineColumnToCursorPos({line, 0});
        const Rect2Df& b = l->checkbox->bounds;
        const float x = b.x + (l->checkbox->drawn ? l->layoutShift.x : 0), y = b.y + (l->checkbox->drawn ? l->layoutShift.y : 0);
        return {static_cast<int>(start.x + x + b.width / 2), static_cast<int>(start.y + y + b.height / 2)};
    }
    int LineTop(int line) { return LineColumnToCursorPos({line, 0}).y; }
};

void TestText(const std::string& name, const UltraCanvasTextArea& area, const std::string& expected) {
    TEST(name, area.GetText() == expected);
    if (area.GetText() != expected) std::cerr << "   got: [" << area.GetText() << "]" << std::endl;
}

bool Mouse(Area& area, UCEventType type, const Point2Di& at, bool finger = false) {
    UCEvent event;
    event.type = type;
    event.button = UCMouseButton::Left;
    event.pointer = at;
    event.pointerWindow = at;
    event.fromTouch = finger;
    return area.OnEvent(event);
}

void Click(Area& area, const Point2Di& at, bool finger = false) {
    Mouse(area, UCEventType::MouseDown, at, finger);
    Mouse(area, UCEventType::MouseUp, at, finger);
}

bool Close(const Color& a, const Color& b) {
    return std::abs(int(a.r) - int(b.r)) < 60 && std::abs(int(a.g) - int(b.g)) < 60 && std::abs(int(a.b) - int(b.b)) < 60;
}

// Pixels of the colour within `radius` of the point.
int Count(UltraCanvasWindow& window, const Point2Di& at, int radius, const Color& color) {
    int found = 0;
    for (int y = at.y - radius; y <= at.y + radius; ++y) {
        for (int x = at.x - radius; x <= at.x + radius; ++x) {
            Color pixel(0, 255, 0);
            if (x >= 0 && y >= 0) window.GetPixelColor(x, y, pixel);
            if (Close(pixel, color)) ++found;
        }
    }
    return found;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   TextArea Markdown Checkbox Suite"       << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("TextAreaMarkdownCheckboxTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "TextAreaMarkdownCheckboxTest";
    cfg.width = 600;
    cfg.height = 300;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();

    auto area = std::make_shared<Area>("Markdown", 0, 0, 580, 280);
    window->AddChild(area);
    area->SetShowLineNumbers(false);
    area->SetHighlightCurrentLine(false);
    area->SetFontSize(16);
    area->GetStyle().backgroundColor = Colors::White;
    MarkdownHybridStyle style = MarkdownHybridStyle::Default();
    style.checkboxCheckedColor = kChecked;
    area->SetMarkdownStyle(style);
    area->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
    int textChanges = 0;
    area->onTextChanged = [&](const std::string&) { ++textChanges; };
    area->SetFocus(true);

    const std::string text = "title\n- [ ] one\n- [x] two\n  * [X] three\n1. [ ] four\n- five\n- [ x] six\n[ ] seven\nend";
    area->SetText(text);
    window->UpdateAndRender();

    std::cerr << "\n--- What shows a box ---" << std::endl;
    TEST("An open and a done task", area->HasBox(1) && area->HasBox(2));
    TEST("...with any marker", area->HasBox(3) && area->HasBox(4));
    TEST("No plain item, no box typed wrong", !area->HasBox(5) && !area->HasBox(6) && !area->HasBox(7));
    TEST("The brackets are not in the text any more", area->Layout(1)->layout->GetText() == "one");
    TEST("The done one is filled", Count(*window, area->Box(2), 8, kChecked) > 60);
    TEST("...with a tick in it", Count(*window, area->Box(2), 5, Colors::White) > 5);
    TEST("The open one is not", Count(*window, area->Box(1), 8, kChecked) == 0);
    TEST("...it has an outline", Count(*window, area->Box(1), 9, style.checkboxBorderColor) > 20);
    TEST("A numbered task keeps its number, left of the box",
         area->Layout(4)->layoutShift.x > area->Layout(1)->layoutShift.x);

    std::cerr << "\n--- A click ---" << std::endl;
    area->SetSelection(LineColumnIndex{0, 0}, LineColumnIndex{0, 5});
    area->SetCursorPosition(LineColumnIndex{0, 5});
    textChanges = 0;
    Click(*area, area->Box(1));
    window->UpdateAndRender();
    TEST("It ticks the item", area->GetLine(1) == "- [x] one" && textChanges == 1);
    TEST("...and its box is filled", Count(*window, area->Box(1), 8, kChecked) > 60);
    TEST("The caret and the selection stay",
         area->GetCursorPosition().lineIndex == 0 && area->GetCursorPosition().columnIndex == 5 &&
         area->GetSelectedText() == "title");
    Click(*area, area->Box(1));
    TEST("A second click takes the tick away", area->GetLine(1) == "- [ ] one");
    Mouse(*area, UCEventType::MouseDoubleClick, area->Box(1));
    Mouse(*area, UCEventType::MouseUp, area->Box(1));
    TEST("...so does the second press of a double click", area->GetLine(1) == "- [x] one");
    area->Undo();
    TEST("Undo takes back one click", area->GetLine(1) == "- [ ] one");
    area->Undo();
    area->Undo();
    TestText("...and one step each the rest", *area, text);
    window->UpdateAndRender();
    Click(*area, area->Box(3));
    Click(*area, area->Box(4));
    TEST("Any marker: [X] is a tick too", area->GetLine(3) == "  * [ ] three" && area->GetLine(4) == "1. [x] four");
    area->SetText(text);
    area->ClearSelection();
    window->UpdateAndRender();
    Point2Di beside = area->Box(1);
    beside.x += 14;   // between the box and the text
    Click(*area, beside);
    TEST("A mouse has to be on it", area->GetLine(1) == "- [ ] one");
    area->SetCursorPosition(LineColumnIndex{0, 0});
    window->UpdateAndRender();
    Click(*area, beside, /*finger=*/true);
    TEST("...a finger may miss it a little", area->GetLine(1) == "- [x] one");

    std::cerr << "\n--- A press dragged off it ---" << std::endl;
    area->SetText(text);
    area->ClearSelection();
    window->UpdateAndRender();
    const Point2Di box = area->Box(1);
    Mouse(*area, UCEventType::MouseDown, box);
    Mouse(*area, UCEventType::MouseMove, {box.x + 2, box.y});
    TEST("Not while it is still on it", !area->HasSelection());
    Mouse(*area, UCEventType::MouseMove, {500, box.y});
    Mouse(*area, UCEventType::MouseUp, {500, box.y});
    TestText("It ticks nothing", *area, text);
    TEST("...it selects the text", area->GetSelectedText() == "one");
    area->ClearSelection();
    area->SetCursorPosition(LineColumnIndex{0, 0});
    window->UpdateAndRender();
    Mouse(*area, UCEventType::MouseDown, box, true);
    Mouse(*area, UCEventType::MouseUp, {-100000, -100000}, true);
    TestText("Nor does a finger that scrolls away", *area, text);

    std::cerr << "\n--- The caret's line ---" << std::endl;
    area->SetText(text);
    area->SetCursorPosition(LineColumnIndex{1, 9});
    window->UpdateAndRender();
    TEST("It is source, its brackets are the box",
         area->Layout(1)->layout->GetText() == "- [ ] one" && area->HasBox(1) && !area->Layout(1)->checkbox->drawn);
    Click(*area, area->Box(1));
    TEST("...a click ticks it", area->GetLine(1) == "- [x] one");
    TEST("...and the caret stays in the text", area->GetCursorPosition().columnIndex == 9);

    std::cerr << "\n--- Read-only ---" << std::endl;
    area->SetText(text);
    area->SetReadOnly(true);
    window->UpdateAndRender();
    TEST("The boxes are shown", area->HasBox(1) && Count(*window, area->Box(2), 8, kChecked) > 60);
    Click(*area, area->Box(1));
    TestText("...and stay as they are", *area, text);
    TEST("...from a program too", !area->ToggleMarkdownCheckbox(1));
    area->SetReadOnly(false);

    std::cerr << "\n--- From a program ---" << std::endl;
    TEST("A line without a box has none to tick", !area->ToggleMarkdownCheckbox(0) && !area->ToggleMarkdownCheckbox(6) &&
         !area->ToggleMarkdownCheckbox(-1) && !area->ToggleMarkdownCheckbox(99));
    TEST("One with a box", area->ToggleMarkdownCheckbox(2) && area->GetLine(2) == "- [ ] two");

    std::cerr << "\n--- A box out of sight of the caret, in a scrolled view ---" << std::endl;
    std::string many = "start\n";
    for (int i = 0; i < 100; ++i) many += "- [ ] task\n";
    area->SetText(many);
    area->SetCursorPosition(LineColumnIndex{0, 0});
    window->UpdateAndRender();
    area->ScrollTo(60);
    window->UpdateAndRender();
    const int top = area->LineTop(62);
    Click(*area, area->Box(62));
    window->UpdateAndRender();
    TEST("It ticks the line under the pointer", top > 0 && top < 280 && area->GetLine(62) == "- [x] task");
    TEST("...and the view stays", area->LineTop(62) == top);

    std::cerr << "\n--- Enter in a task list ---" << std::endl;
    auto enter = [&](const std::string& line, int column = -1) {
        area->SetText(line);
        area->SetCursorPosition(LineColumnIndex{0, column < 0 ? area->GetLineVisibleLength(0) : column});
        area->TryContinueMarkdownList();
        return area->GetText();
    };
    TEST("After a done task an open one", enter("- [x] one") == "- [x] one\n- [ ] ");
    TEST("...with the list's own marker", enter("* [ ] one") == "* [ ] one\n* [ ] ");
    TEST("...and the next number", enter("1. [x] one") == "1. [x] one\n2. [ ] ");
    TEST("An empty one ends the list", enter("- [ ] ") == "");
    TEST("A plain item goes on plain", enter("- one") == "- one\n- " && enter("3) one") == "3) one\n4) ");

    std::cerr << "\n" << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
