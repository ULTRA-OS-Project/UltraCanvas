// Tests/TextAreaUndoStepsTest.cpp
// Undo steps in a real UltraCanvasTextArea, in a window:
//   - typing over a selection is one step: one Undo puts the selection back;
//   - typing joins into a step per word, a run of Backspace into one step;
//   - Replace (and a spelling correction's ReplaceTextRange) is one step;
//   - GetUndoSteps / GetRedoSteps name each step's kind and text;
//   - Undo(n) / Redo(n) take several back at once;
//   - Undo / Redo report the caret where they put it;
//   - AppendText saves no step in a read-only area, one Edit step otherwise.
// Runs headless under Xvfb; skips when there is no display.
// Version: 1.0.0
// Last Modified: 2026-12-07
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

void Key(UltraCanvasTextArea& area, UCKeys key, const std::string& text = "") {
    UCEvent event;
    event.type = UCEventType::KeyDown;
    event.virtualKey = key;
    event.text = text;
    area.OnEvent(event);
}

// Types text one character at a time, as the keyboard does.
void Type(UltraCanvasTextArea& area, const std::string& text) {
    for (char c : text) {
        if (c == '\n') Key(area, UCKeys::Enter);
        else Key(area, UCKeys::Unknown, std::string(1, c));
    }
}

// A fresh area holding text, the caret at its end and no undo steps.
std::shared_ptr<UltraCanvasTextArea> Fresh(UltraCanvasWindow& window, const std::string& text) {
    auto area = std::make_shared<UltraCanvasTextArea>("Undo", 0, 0, 580, 300);
    window.AddChild(area);
    area->SetText(text);
    area->MoveCursorToEnd(false);
    area->SetFocus(true);
    return area;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   TextArea Undo Steps Suite"             << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("TextAreaUndoStepsTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "TextAreaUndoStepsTest";
    cfg.width = 600;
    cfg.height = 320;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();

    // ===== TYPING OVER A SELECTION =====
    {
        auto area = Fresh(*window, "int main() {}");
        area->SetSelection(LineColumnIndex{0, 4}, LineColumnIndex{0, 8});   // "main"
        Type(*area, "x");
        TEST("Typing replaced the selection", area->GetText() == "int x() {}");
        TEST("...in one step", area->GetUndoSteps().size() == 1);
        area->Undo();
        TEST("One Undo puts the selection back", area->GetText() == "int main() {}");
        TEST("...and nothing is left to undo", !area->CanUndo());
        window->RemoveChild(area);
    }

    // ===== A STEP PER WORD =====
    {
        auto area = Fresh(*window, "");
        Type(*area, "hello world");
        auto steps = area->GetUndoSteps();
        TEST("Two words are two steps", steps.size() == 2);
        TEST("The latest is typing \"world\"",
             steps.size() == 2 && steps[0].kind == TextEditKind::Typing && steps[0].text == "world");
        TEST("The first is typing \"hello \"", steps.size() == 2 && steps[1].text == "hello ");
        area->Undo();
        TEST("Undo takes back the last word", area->GetText() == "hello ");
        auto redo = area->GetRedoSteps();
        TEST("Redo would type \"world\" again",
             redo.size() == 1 && redo[0].kind == TextEditKind::Typing && redo[0].text == "world");
        area->Redo();
        TEST("Redo types it again", area->GetText() == "hello world");

        Key(*area, UCKeys::Backspace);
        Key(*area, UCKeys::Backspace);
        Key(*area, UCKeys::Backspace);
        steps = area->GetUndoSteps();
        TEST("Three Backspaces are one step", steps.size() == 3 && steps[0].kind == TextEditKind::Delete);
        TEST("...naming what they deleted", !steps.empty() && steps[0].text == "rld");
        area->Undo();
        TEST("One Undo brings it back", area->GetText() == "hello world");

        area->Undo(2);
        TEST("Undo(2) takes back both words", area->GetText().empty() && !area->CanUndo());
        TEST("...and both can be redone", area->GetRedoSteps().size() == 3);
        area->Redo(2);
        TEST("Redo(2) types them again", area->GetText() == "hello world");
        window->RemoveChild(area);
    }

    // ===== NEW LINES =====
    {
        auto area = Fresh(*window, "");
        Type(*area, "a\nb");
        auto steps = area->GetUndoSteps();
        TEST("A new line goes with the word before it", steps.size() == 2 && steps[1].text == "a\n");
        window->RemoveChild(area);
    }

    // ===== REPLACE =====
    {
        auto area = Fresh(*window, "one two one");
        area->SetTextToFind("one", true);
        area->FindFirst();
        area->ReplaceText("one", "three", false);   // win32-name-ok: the test includes no <windows.h> and calls the name UltraCanvasTextArea.h declares
        auto steps = area->GetUndoSteps();
        TEST("Replace is one step", steps.size() == 1 && steps[0].kind == TextEditKind::Replace);
        TEST("...naming both texts", !steps.empty() && steps[0].text == "one" && steps[0].replacement == "three");
        area->Undo();
        TEST("One Undo takes it back", area->GetText() == "one two one");

        area->ReplaceTextRange(4, 3, "2");
        steps = area->GetUndoSteps();
        TEST("A range replaced is one step",
             area->GetText() == "one 2 one" && steps.size() == 1 && steps[0].kind == TextEditKind::Replace &&
             steps[0].text == "two" && steps[0].replacement == "2");
        window->RemoveChild(area);
    }

    // ===== LONG TEXT IS SHORTENED =====
    {
        auto area = Fresh(*window, std::string(200, 'x'));
        area->SelectAll();
        Key(*area, UCKeys::Delete);
        auto steps = area->GetUndoSteps();
        TEST("A long text is cut to 60 characters and an ellipsis",
             steps.size() == 1 && steps[0].text == std::string(60, 'x') + "\xE2\x80\xA6");
        window->RemoveChild(area);
    }

    // ===== THE CARET IS REPORTED WHERE UNDO PUTS IT =====
    {
        auto area = Fresh(*window, "first line\nsecond");
        Type(*area, "word");
        LineColumnIndex reported{-1, -1};
        area->SetOnCursorPositionChanged([&reported](const LineColumnIndex& pos) { reported = pos; });
        area->Undo();
        TEST("Undo reports the caret where it put it",
             reported.lineIndex == 1 && reported.columnIndex == 6);
        area->Redo();
        TEST("Redo reports the caret where it put it",
             reported.lineIndex == 1 && reported.columnIndex == 10);
        area->SetOnCursorPositionChanged(nullptr);
        window->RemoveChild(area);
    }

    // ===== APPENDED TEXT =====
    {
        // A read-only area - an output panel - keeps no undo history.
        auto area = Fresh(*window, "");
        Type(*area, "typed");
        area->SetReadOnly(true);
        area->AppendText("line 1\n");
        area->AppendText("line 2\n");
        TEST("Appending to a read-only area saves no undo step",
             !area->CanUndo() && !area->CanRedo() && area->GetUndoSteps().empty());
        TEST("...and appends all the same", area->GetText() == "typedline 1\nline 2\n");
        window->RemoveChild(area);
    }
    {
        // An editable area records an append as one Edit step.
        auto area = Fresh(*window, "");
        Type(*area, "abc");
        area->AppendText(" and more");
        auto steps = area->GetUndoSteps();
        TEST("An append to an editable area is one Edit step",
             steps.size() == 2 && steps[0].kind == TextEditKind::Edit && steps[0].text == " and more" &&
             steps[1].kind == TextEditKind::Typing);
        Type(*area, "x");
        TEST("...and typing after it starts a step of its own", area->GetUndoSteps().size() == 3);
        area->Undo(2);
        TEST("Undo takes the typing and the append back", area->GetText() == "abc");
        window->RemoveChild(area);
    }

    std::cerr << "----------------------------------------" << std::endl;
    std::cerr << testCount - failCount << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
