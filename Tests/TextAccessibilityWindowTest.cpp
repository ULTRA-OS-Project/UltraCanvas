// Tests/TextAccessibilityWindowTest.cpp
// What a screen reader learns from a text field and a text area once they are
// laid out in a window - the part TextInputAccessibilityTest cannot reach
// headless:
//   - each character's box, in window coordinates, in reading order, the box
//     past the last character the caret's at the end;
//   - the character under a point (a screen reader's mouse review, the iOS
//     keyboard's caret rect);
//   - a wrapped paragraph's lines as drawn, which together are the paragraph;
//   - a text area's text, caret and selection changes, which it tells once
//     per frame, the text first;
//   - a Markdown area's text as it is shown - markup gone, a list item's
//     bullet, a table's cells between tabs, a picture's alt text - mapped
//     back to the source for the caret, the boxes and the hit-testing, with
//     headings and list items as attributes;
//   - the words the spell checker flags, as misspelled runs (skipped without
//     a spell service and an English dictionary).
//
// Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY.
// Version: 1.1.0 - the text told with the caret; Markdown read as shown; misspelled runs
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasAccessibility.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasUtilsUtf8.h"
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
    std::vector<AccessibilityEventType> Of(const UltraCanvasUIElement* element) const {
        std::vector<AccessibilityEventType> types;
        for (const auto& e : events) {
            if (e.element == element) types.push_back(e.type);
        }
        return types;
    }
};

// The character offset of `what` in `text`, or -1.
int OffsetOf(const std::string& text, const std::string& what) {
    const size_t byte = text.find(what);
    return byte == std::string::npos ? -1 : static_cast<int>(utf8_length(text.substr(0, byte)));
}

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
        area->SetText("newer text");
        TEST("new text is not announced before it is drawn",
             log.Count(area.get(), AccessibilityEventType::TextChanged) == 0);
        DisplayTest::Frame(window, {field, area});
        const auto told = log.Of(area.get());
        TEST("then once, however many edits, before the caret's move",
             !told.empty() && told.front() == AccessibilityEventType::TextChanged &&
             log.Count(area.get(), AccessibilityEventType::TextChanged) == 1);
    }

    std::cerr << "\n--- A Markdown area reads as it is shown ---" << std::endl;
    {
        auto md = std::make_shared<UltraCanvasTextArea>("markdown", 300, 20, 320, 440);
        md->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
        md->SetText("# Title\n"
                    "- **bold** item\n"
                    "\n"
                    "| a | b |\n"
                    "|---|---|\n"
                    "| 1 | 2 |\n"
                    "![alt text](missing.png)\n"
                    "plain");
        window->AddChild(md);
        IAccessibleText* text = md->GetAccessibleTextInterface();
        TEST("before it is drawn it reads as written", text->GetAccessibleText() == md->GetText());
        DisplayTest::Frame(window, {field, area, md});

        const std::string shown = text->GetAccessibleText();
        const std::string bullet = md->GetMarkdownStyle().nestedBulletCharacters[0];
        const std::string expected = "Title\n" + bullet + " bold item\n\na\tb\n\n1\t2\nalt text\nplain";
        TEST("once drawn: no markup, the bullet, cells between tabs, the alt text", shown == expected);
        if (shown != expected) std::cerr << "    read: [" << shown << "]" << std::endl;
        TEST("as many characters as it reads", text->GetCharacterCount() == static_cast<int>(utf8_length(shown)));

        int start = -1, end = -1;
        AccessibleTextAttributes attributes = text->GetAttributesAt(1, start, end);
        TEST("the heading is a heading of level 1, its line the run",
             attributes.headingLevel == 1 && !attributes.listItem && start == 0 && end == 6);
        const int bold = OffsetOf(shown, "bold");
        attributes = text->GetAttributesAt(bold, start, end);
        TEST("the bullet's line is a list item", attributes.listItem && attributes.headingLevel == 0 &&
                                                         start == 6 && end == bold + 10);

        text->SetCaretOffset(bold);
        TEST("a caret put on the bold word is there in the source",
             md->GetCursorPosition().lineIndex == 1 && md->GetCursorPosition().columnIndex == 4);
        TEST("and reads back where it was put", text->GetCaretOffset() == bold);
        DisplayTest::Frame(window, {field, area, md});
        TEST("the text is the same with the caret on the line, which shows its source",
             text->GetAccessibleText() == expected);
        const Rect2Df bounds = md->GetBoundsInWindow();
        const Rect2Df boldBox = text->GetCharacterBounds(bold);
        TEST("the bold word's first letter has a box in the area", Inside(boldBox, bounds) && boldBox.width > 0.0f);
        TEST("a point in it is that letter", text->GetOffsetAtPoint(IntoBox(boldBox)) == bold);

        text->SetCaretOffset(OffsetOf(shown, "plain"));
        DisplayTest::Frame(window, {field, area, md});
        const int one = OffsetOf(shown, "1\t2");
        const Rect2Df oneBox = text->GetCharacterBounds(one);
        const Rect2Df twoBox = text->GetCharacterBounds(one + 2);
        TEST("a table's cells have boxes side by side",
             Inside(oneBox, bounds) && Inside(twoBox, bounds) && twoBox.x > oneBox.x + oneBox.width &&
             std::abs(twoBox.y - oneBox.y) < 1.0f);
        TEST("a point in the second cell is its text", text->GetOffsetAtPoint(IntoBox(twoBox)) == one + 2);
        text->SetCaretOffset(one + 2);
        TEST("a caret put in it is in the source's second cell",
             md->GetCursorPosition().lineIndex == 5 && md->GetCursorPosition().columnIndex == 6);
        TEST("and reads back where it was put", text->GetCaretOffset() == one + 2);
        TEST("a line of the table reads its cells",
             text->GetTextAtOffset(one, AccessibleTextBoundary::Line, start, end) == "1\t2\n" && start == one &&
             end == one + 4);
        window->RemoveChild(md);
    }

    std::cerr << "\n--- Misspelled words ---" << std::endl;
    UltraCanvasSpellChecker& speller = UltraCanvasSpellChecker::Instance();
    bool english = false;
    if (speller.Initialize()) {
        for (const SpellLanguageInfo& info : speller.GetAvailableLanguages()) {
            if (info.isAvailable && info.code.rfind("en", 0) == 0 && speller.SetLanguage(info.code)) {
                english = true;
                break;
            }
        }
    }
    if (!english) {
        std::cerr << "SKIP: no spell service with an English dictionary" << std::endl;
    } else {
        speller.SetMode(SpellCheckMode::AsYouType);
        // The checker runs on a worker; its results are taken in while the
        // area is drawn.
        auto checked = [&](const std::shared_ptr<UltraCanvasTextArea>& checkedArea) {
            for (int frame = 0; frame < 300 && checkedArea->GetSpellErrors().empty(); frame++) {
                DisplayTest::Frame(window, {checkedArea});
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            return !checkedArea->GetSpellErrors().empty();
        };

        auto plain = std::make_shared<UltraCanvasTextArea>("spelling", 300, 20, 320, 200);
        window->AddChild(plain);
        plain->SetSpellCheckEnabled(true);
        plain->SetText("This sentance has a typo.");
        TEST("the spell checker flags a word", checked(plain));
        IAccessibleText* text = plain->GetAccessibleTextInterface();
        int start = -1, end = -1;
        TEST("the flagged word is misspelled, all of it and no more",
             text->GetAttributesAt(7, start, end).misspelled && start == 5 && end == 13);
        TEST("the words before it are not, up to it",
             !text->GetAttributesAt(0, start, end).misspelled && start == 0 && end == 5);
        TEST("nor those after it, from it", !text->GetAttributesAt(20, start, end).misspelled && start == 13 &&
                                                    end == text->GetCharacterCount());
        window->RemoveChild(plain);

        auto md = std::make_shared<UltraCanvasTextArea>("spelling markdown", 300, 20, 320, 200);
        md->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
        window->AddChild(md);
        md->SetSpellCheckEnabled(true);
        md->SetText("plain\n# Thiss heading");
        md->SetCursorPosition({0, 0});
        TEST("the spell checker flags a word in Markdown", checked(md));
        text = md->GetAccessibleTextInterface();
        const int heading = OffsetOf(text->GetAccessibleText(), "Thiss");
        TEST("the flagged word is where it reads, without the markup",
             heading == 6 && text->GetAttributesAt(heading + 1, start, end).misspelled && start == heading &&
             end == heading + 5);
        window->RemoveChild(md);
        speller.Shutdown();
    }

    std::cerr << "\n========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
