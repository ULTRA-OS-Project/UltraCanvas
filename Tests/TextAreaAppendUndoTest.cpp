// Tests/TextAreaAppendUndoTest.cpp
// AppendText - the program's text in a log or an output panel - records no
// undo step. It went through InsertText, which saved a full copy of the text
// for every line appended, up to 100 copies: a long build log copied and kept
// megabytes for an undo the read-only panel could not even offer (and Ctrl+Z
// took the last lines of the log away). An edit of the person's still records
// its step, and the history from before an append goes with it, since undoing
// it would take the appended text away too.
// Runs headless under Xvfb; skips when there is no display.
// Version: 1.0.0
// Last Modified: 2026-12-09
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasTextArea.h"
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

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   TextArea Append / Undo Suite"         << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("TextAreaAppendUndoTest")) SKIP_ALL("application would not initialise");

    std::cerr << "\n--- A read-only output panel ---" << std::endl;
    auto output = std::make_shared<UltraCanvasTextArea>("Output", 0, 0, 600, 200);
    output->SetReadOnly(true);
    std::string expected;
    for (int i = 0; i < 250; ++i) {
        const std::string line = "[" + std::to_string(i) + "/250] Building CXX object foo" + std::to_string(i) + ".o\n";
        output->AppendText(line);
        expected += line;
    }
    TEST("the lines are all there", output->GetText() == expected);
    TEST("appending recorded no undo step", !output->CanUndo());
    TEST("and no redo step", !output->CanRedo());
    output->Undo();
    TEST("Undo takes none of the program's text away", output->GetText() == expected);

    std::cerr << "\n--- An editable area ---" << std::endl;
    auto editor = std::make_shared<UltraCanvasTextArea>("Editor", 0, 0, 600, 200);
    editor->SetText("abc");
    editor->SetCursorPosition(LineColumnIndex{0, 3});
    editor->InsertText("d");
    TEST("an edit of the person's records its step", editor->CanUndo());
    editor->AppendText("\nfrom the program");
    TEST("the program's text is appended", editor->GetText() == "abcd\nfrom the program");
    TEST("the history from before the append is gone", !editor->CanUndo() && !editor->CanRedo());
    editor->Undo();
    TEST("Undo leaves the appended text", editor->GetText() == "abcd\nfrom the program");
    editor->SetCursorPosition(LineColumnIndex{0, 0});
    editor->InsertText(">");
    TEST("an edit after the append records its step again", editor->CanUndo());
    editor->Undo();
    TEST("and undoes it alone", editor->GetText() == "abcd\nfrom the program");

    std::cerr << "\n========================================" << std::endl;
    std::cerr << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
