// Tests/TextInputAccessibilityTest.cpp
// What a text field tells assistive technology about itself.
//
// UltraCanvasTextInput described nothing: no role, so the bridges showed it as
// an unknown element, and the Windows bridge answered UI Automation's
// IsPassword with a constant false. A screen reader then treated every
// password field - UltraPassword's master password and entry fields among
// them - as plain text and spoke each character typed into it. A text field
// now says it is one, and a password field that its content is a secret,
// which the bridges turn into IsPassword (UI Automation) and the password
// text role (AT-SPI).
//
// The text field and the text area also hand a screen reader their text
// through IAccessibleText - the text, the caret, the selection, words, lines
// and paragraphs, counted in characters while the widgets keep bytes or a
// line and a column - and tell it when the text, the caret or the selection
// changes. Before, a text field offered only its value text, which put the
// caret at the end, and a text area offered nothing.
//
// Runs headless: only the element's answers are checked, no window or bridge.
// Version: 1.2.0 - a text area's new text is told when it is drawn
// Version: 1.1.0 - the text field's and the text area's IAccessibleText, and their events
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "UltraCanvasAccessibility.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasUtilsUtf8.h"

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

// The events an element sent while a listener was attached.
struct EventLog {
    std::vector<AccessibilityEvent> events;
    int id = UltraCanvasAccessibility::AddListener([this](const AccessibilityEvent& e) { events.push_back(e); });
    ~EventLog() { UltraCanvasAccessibility::RemoveListener(id); }
    std::vector<AccessibilityEventType> Of(const UltraCanvasUIElement* element) const {
        std::vector<AccessibilityEventType> types;
        for (const auto& e : events) {
            if (e.element == element) types.push_back(e.type);
        }
        return types;
    }
    bool Has(const UltraCanvasUIElement* element, AccessibilityEventType type) const {
        for (const auto& e : events) {
            if (e.element == element && e.type == type) return true;
        }
        return false;
    }
};

UCEvent Typed(const char* text) {
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = UCKeys::Unknown;
    e.text = text;
    e.character = static_cast<unsigned char>(text[0]);
    return e;
}

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Text Input Accessibility Suite"        << std::endl;
    std::cerr << "========================================" << std::endl;

    std::cerr << "\n--- A plain field ---" << std::endl;
    {
        auto field = CreateTextInput("plain", 0, 0, 200, 24);
        TEST("is a text field", field->GetAccessibleRole() == AccessibleRole::TextField);
        TEST("and not a password field", !field->IsAccessiblePassword());
    }

    std::cerr << "\n--- A password field ---" << std::endl;
    {
        auto field = CreatePasswordInput("secret", 0, 0, 200, 24);
        field->SetText("hunter2");
        TEST("is a text field", field->GetAccessibleRole() == AccessibleRole::TextField);
        TEST("and a password field", field->IsAccessiblePassword());
        TEST("whose text is not handed out", field->GetAccessibleTextInterface() == nullptr);
        field->SetPasswordRevealed(true);
        TEST("still a password field while its text is shown", field->IsAccessiblePassword());
        field->SetInputType(TextInputType::Text);
        TEST("not one once it is switched to plain text", !field->IsAccessiblePassword());
        field->SetInputType(TextInputType::Password);
        TEST("and one again when switched back", field->IsAccessiblePassword());
    }

    std::cerr << "\n--- Fields built on the text input ---" << std::endl;
    {
        auto field = CreateRevealablePasswordInput("revealable", 0, 0, 200, 24);
        TEST("The revealable password input is a password field", field->IsAccessiblePassword());
    }

    std::cerr << "\n--- A text field's text, caret and selection ---" << std::endl;
    {
        auto field = CreateTextInput("greeting", 0, 0, 200, 24);
        field->SetText("h\xC3\xA9llo w\xC3\xB6rld");   // "héllo wörld": two letters of two bytes
        IAccessibleText* text = field->GetAccessibleTextInterface();
        TEST("has a text interface", text != nullptr);
        if (text) {
            TEST("which hands out its text", text->GetAccessibleText() == field->GetText());
            TEST("counted in characters, not bytes", text->GetCharacterCount() == 11);
            TEST("its caret in characters", text->GetCaretOffset() == 0);
            text->SetCaretOffset(6);
            TEST("a caret set in characters lands on the byte after them",
                 field->GetCaretPosition() == 7 && text->GetCaretOffset() == 6);
            field->SetCaretPosition(10);   // after "héllo wö", ten bytes
            TEST("and the field's byte caret reads as characters", text->GetCaretOffset() == 8);
            text->SetSelection(1, 4);
            TEST("a selection set in characters", field->GetSelectedText() == "\xC3\xA9ll");
            int start = -1, end = -1;
            TEST("reads back the same", text->GetSelection(start, end) && start == 1 && end == 4);
            text->SetSelection(3, 3);
            TEST("an empty one is no selection, its ends the caret",
                 !text->GetSelection(start, end) && start == 3 && end == 3 && !field->HasSelection());
            TEST("a word is found around a character",
                 text->GetTextAtOffset(7, AccessibleTextBoundary::Word, start, end) == "w\xC3\xB6rld" &&
                 start == 6 && end == 11);
            TEST("the line is all of it",
                 text->GetTextAtOffset(2, AccessibleTextBoundary::Line, start, end) == field->GetText() &&
                 start == 0 && end == 11);
            TEST("an unplaced field has no character boxes", text->GetCharacterBounds(0).width == 0.0f);
            TEST("and no character at a point", text->GetOffsetAtPoint(Point2Df(5, 5)) == -1);
            TEST("it can be typed into", !text->IsReadOnly());
            field->SetReadOnly(true);
            TEST("not once it is read-only", text->IsReadOnly());
        }
    }

    std::cerr << "\n--- What a text field announces ---" << std::endl;
    {
        auto field = CreateTextInput("announcing", 0, 0, 200, 24);
        EventLog log;
        field->SetText("ab");
        TEST("new text is a text change", log.Has(field.get(), AccessibilityEventType::TextChanged));
        log.events.clear();
        field->GetAccessibleTextInterface()->SetCaretOffset(1);
        TEST("a caret moved is a caret move", log.Of(field.get()) ==
             std::vector<AccessibilityEventType>{AccessibilityEventType::CaretMoved});
        log.events.clear();
        field->SetSelection(0, 2);
        TEST("a selection made is a selection change", log.Of(field.get()) ==
             std::vector<AccessibilityEventType>{AccessibilityEventType::SelectionChanged});
        log.events.clear();
        field->SetCaretPosition(2);
        TEST("and dropping it one too", log.Has(field.get(), AccessibilityEventType::SelectionChanged));
        log.events.clear();
        field->SetCaretPosition(2);
        TEST("the caret put where it is says nothing", log.Of(field.get()).empty());
        field->OnEvent(Typed("c"));
        const auto typed = log.Of(field.get());
        int textAt = -1, caretAt = -1;
        for (int i = 0; i < static_cast<int>(typed.size()); i++) {
            if (typed[static_cast<size_t>(i)] == AccessibilityEventType::TextChanged && textAt < 0) textAt = i;
            if (typed[static_cast<size_t>(i)] == AccessibilityEventType::CaretMoved && caretAt < 0) caretAt = i;
        }
        TEST("a typed letter changes the text, then moves the caret",
             field->GetText() == "abc" && textAt >= 0 && caretAt > textAt);

        auto secret = CreatePasswordInput("pin", 0, 0, 200, 24);
        log.events.clear();
        secret->SetText("1234");
        secret->SetCaretPosition(2);
        TEST("a password field announces no text and no caret",
             !log.Has(secret.get(), AccessibilityEventType::TextChanged) &&
             !log.Has(secret.get(), AccessibilityEventType::CaretMoved));
    }

    std::cerr << "\n--- A text area ---" << std::endl;
    {
        auto area = std::make_shared<UltraCanvasTextArea>("notes", 0, 0, 300, 200);
        TEST("is a text area", area->GetAccessibleRole() == AccessibleRole::TextArea);
        area->SetPlaceholder("Notes");
        TEST("named by its placeholder", area->GetAccessibleName() == "Notes");
        area->SetAccessibleName("Comments");
        TEST("or by the name it is given", area->GetAccessibleName() == "Comments");

        area->SetText("one two\nthr\xC3\xA9" "e\n");   // "one two\nthrée\n"
        IAccessibleText* text = area->GetAccessibleTextInterface();
        TEST("has a text interface", text != nullptr);
        if (text) {
            TEST("which hands out its text", text->GetAccessibleText() == area->GetText());
            TEST("counted in characters, line feeds among them", text->GetCharacterCount() == 14);
            area->SetCursorPosition({1, 2});
            TEST("a caret on the second line counts the first and its line feed", text->GetCaretOffset() == 10);
            text->SetCaretOffset(9);
            LineColumnIndex caret = area->GetCursorPosition();
            TEST("a caret set in characters lands on its line and column", caret.lineIndex == 1 && caret.columnIndex == 1);
            text->SetCaretOffset(14);
            caret = area->GetCursorPosition();
            TEST("the end of the text is the start of the empty last line", caret.lineIndex == 2 && caret.columnIndex == 0);
            text->SetSelection(4, 11);
            TEST("a selection across a line feed", area->GetSelectedText() == "two\nthr");
            int start = -1, end = -1;
            TEST("reads back the same", text->GetSelection(start, end) && start == 4 && end == 11);
            text->SetCaretOffset(3);
            TEST("a caret set drops the selection", !text->GetSelection(start, end) && start == 3 && end == 3);
            TEST("a word on the second line",
                 text->GetTextAtOffset(9, AccessibleTextBoundary::Word, start, end) == "thr\xC3\xA9" "e" &&
                 start == 8 && end == 13);
            TEST("a paragraph with its line feed",
                 text->GetTextAtOffset(2, AccessibleTextBoundary::Paragraph, start, end) == "one two\n" &&
                 start == 0 && end == 8);
            TEST("a line not laid out yet is its paragraph",
                 text->GetTextAtOffset(9, AccessibleTextBoundary::Line, start, end) == "thr\xC3\xA9" "e\n" &&
                 start == 8 && end == 14);
            TEST("an unplaced area has no character boxes", text->GetCharacterBounds(0).height == 0.0f);
            TEST("it can be typed into", !text->IsReadOnly());
            area->SetReadOnly(true);
            TEST("not once it is read-only", text->IsReadOnly());
        }

        // A line too long to lay out at once is kept in shards, with no line
        // feed between them: the characters still run on across them.
        std::string longLine;
        while (longLine.size() < 20000) longLine += "word ";
        area->SetReadOnly(false);
        area->SetText(longLine + "\nend");
        text = area->GetAccessibleTextInterface();
        TEST("a long line is kept in shards", area->GetLineCount() > 2);
        bool roundTrips = true;
        int boundary = 0;
        for (int i = 0; text && i + 1 < area->GetLineCount(); i++) {
            boundary += utf8_length(area->GetLine(i));
            for (int offset : {boundary - 1, boundary, boundary + 1}) {
                text->SetCaretOffset(offset);
                if (text->GetCaretOffset() != offset) roundTrips = false;
            }
        }
        TEST("its offsets round-trip across the shards", text && roundTrips);
        int start = -1, end = -1;
        const int middle = static_cast<int>(longLine.size()) / 2;
        TEST("and its paragraph is the whole line",
             text && text->GetTextAtOffset(middle, AccessibleTextBoundary::Paragraph, start, end) == longLine + "\n" &&
             start == 0 && end == static_cast<int>(longLine.size()) + 1);
        TEST("a word in it is found in it",
             text && text->GetTextAtOffset(middle, AccessibleTextBoundary::Word, start, end).rfind("word", 0) == 0);

        // Told with the caret at the end of the frame (TextAccessibilityWindowTest):
        // an area never drawn has nothing to tell.
        EventLog log;
        area->SetText("changed");
        TEST("new text is not told before the area is drawn", !log.Has(area.get(), AccessibilityEventType::TextChanged));

        area->SetEditingMode(TextAreaEditingMode::Hex);
        TEST("in hex mode there is no text to hand out", area->GetAccessibleTextInterface() == nullptr);
    }

    std::cerr << "\n========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
