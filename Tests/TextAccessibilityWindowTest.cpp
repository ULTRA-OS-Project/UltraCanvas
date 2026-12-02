// Tests/TextAccessibilityWindowTest.cpp
// What a screen reader learns from a text field and a text area once they are
// laid out in a window - the part TextInputAccessibilityTest cannot reach
// headless:
//   - each character's box, in window coordinates, in reading order, the box
//     past the last character the caret's at the end;
//   - the character under a point (a screen reader's mouse review, the iOS
//     keyboard's caret rect);
//   - a wrapped paragraph's lines as drawn, which together are the paragraph;
//   - a text area's caret and selection moves, which it tells once per frame.
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasAccessibility.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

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
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

bool Inside(const Rect2Df& box, const Rect2Df& element) {
    return box.height > 0.0f && box.x >= element.x - 0.5f && box.y >= element.y - 0.5f &&
           box.x + box.width <= element.x + element.width + 0.5f &&
           box.y + box.height <= element.y + element.height + 0.5f;
}

// A point a quarter of the way into a character's box, which is nearer its
// start than its end whatever way a hit is rounded.
Point2Df IntoBox(const Rect2Df& box) {
    return Point2Df(box.x + box.width / 4.0f, box.y + box.height / 2.0f);
}

struct EventLog {
    std::vector<AccessibilityEvent> events;
    int id = UltraCanvasAccessibility::AddListener([this](const AccessibilityEvent& e) { events.push_back(e); });
    ~EventLog() { UltraCanvasAccessibility::RemoveListener(id); }
    int Count(const UltraCanvasUIElement* element, AccessibilityEventType type) const {
        int count = 0;
        for (const auto& e : events) count += (e.element == element && e.type == type) ? 1 : 0;
        return count;
    }
};

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Text Accessibility (in a window) Suite" << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("TextAccessibilityWindowTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "TextAccessibilityWindowTest";
    cfg.width = 640;
    cfg.height = 480;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    auto field = CreateTextInput("field", 20, 20, 300, 32);
    field->SetText("h\xC3\xA9llo w\xC3\xB6rld");   // "héllo wörld"
    auto area = std::make_shared<UltraCanvasTextArea>("area", 20, 80, 260, 300);
    area->SetWordWrap(true);
    const std::string paragraph =
            "The quick brown fox jumps over the lazy dog, and then it jumps back over the "
            "dog again, because a paragraph this long has to wrap in an area this narrow.";
    area->SetText(paragraph + "\nsecond line");
    window->AddChild(field);
    window->AddChild(area);
    DisplayTest::Frame(window, {field, area});

    std::cerr << "\n--- A text field's characters ---" << std::endl;
    {
        IAccessibleText* text = field->GetAccessibleTextInterface();
        const Rect2Df bounds = field->GetBoundsInWindow();
        const Rect2Df first = text->GetCharacterBounds(0);
        const Rect2Df second = text->GetCharacterBounds(1);
        const Rect2Df end = text->GetCharacterBounds(text->GetCharacterCount());
        TEST("the first character has a box inside the field", Inside(first, bounds) && first.width > 0.0f);
        TEST("the second follows it on the same line",
             second.x >= first.x + first.width - 0.5f && second.y == first.y && second.width > 0.0f);
        TEST("past the last character is the caret's box at the end",
             end.width == 0.0f && end.height > 0.0f && end.x > second.x);
        TEST("a point in the second character is that character",
             text->GetOffsetAtPoint(IntoBox(second)) == 1);
        TEST("a point off the field is no character",
             text->GetOffsetAtPoint(Point2Df(bounds.x + bounds.width + 50.0f, bounds.y)) == -1);
    }

    std::cerr << "\n--- A text area's characters and lines ---" << std::endl;
    {
        IAccessibleText* text = area->GetAccessibleTextInterface();
        const Rect2Df bounds = area->GetBoundsInWindow();
        const int secondLine = static_cast<int>(paragraph.size()) + 1;
        const Rect2Df first = text->GetCharacterBounds(0);
        const Rect2Df below = text->GetCharacterBounds(secondLine);
        TEST("the first character has a box inside the area", Inside(first, bounds) && first.width > 0.0f);
        TEST("the next line's first character is below it", below.height > 0.0f && below.y > first.y);
        TEST("a point in a character is that character", text->GetOffsetAtPoint(IntoBox(below)) == secondLine);

        // The wrapped paragraph, one drawn line at a time.
        std::string joined;
        int rows = 0;
        int offset = 0;
        bool contiguous = true;
        while (offset < secondLine && rows < 20) {
            int start = -1, end = -1;
            joined += text->GetTextAtOffset(offset, AccessibleTextBoundary::Line, start, end);
            if (start != offset || end <= offset) contiguous = false;
            offset = end > offset ? end : offset + 1;
            rows++;
        }
        TEST("the paragraph wraps onto several lines", rows > 1);
        TEST("each line starts where the one before ended", contiguous);
        TEST("and together they are the paragraph with its line feed", joined == paragraph + "\n");
        int start = -1, end = -1;
        TEST("the last line is its own",
             text->GetTextAtOffset(secondLine + 2, AccessibleTextBoundary::Line, start, end) == "second line" &&
             start == secondLine && end == secondLine + 11);
    }

    std::cerr << "\n--- What a text area announces ---" << std::endl;
    {
        EventLog log;
        area->SetCursorPosition({1, 3});
        area->SetCursorPosition({1, 4});
        TEST("a caret moved in code is not announced before it is drawn",
             log.Count(area.get(), AccessibilityEventType::CaretMoved) == 0);
        DisplayTest::Frame(window, {field, area});
        TEST("then once, however many steps moved it",
             log.Count(area.get(), AccessibilityEventType::CaretMoved) == 1);
        TEST("where it is now",
             area->GetAccessibleTextInterface()->GetCaretOffset() == static_cast<int>(paragraph.size()) + 1 + 4);
        log.events.clear();
        DisplayTest::Frame(window, {field, area});
        TEST("a frame with nothing moved says nothing", log.events.empty());
        area->GetAccessibleTextInterface()->SetSelection(0, 3);
        DisplayTest::Frame(window, {field, area});
        TEST("a selection made is a selection change",
             log.Count(area.get(), AccessibilityEventType::SelectionChanged) == 1);
        log.events.clear();
        area->SetText("new text");
        TEST("new text is announced straight away", log.Count(area.get(), AccessibilityEventType::TextChanged) == 1);
    }

    std::cerr << "\n========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
