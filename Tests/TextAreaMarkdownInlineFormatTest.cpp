// Tests/TextAreaMarkdownInlineFormatTest.cpp
// Bold, italic, code blocks and links in a real UltraCanvasTextArea, in a
// window, as the buttons of UltraTexter's Markdown toolbar make them:
//   - a caret in a line of text formats the word it is in, with no sample text;
//   - several lines are formatted one by one, behind their list markers;
//   - the second call takes the format away, one Undo is enough, and the caret
//     and the selection stay on their text, in any script;
//   - a code block encloses whole lines, and is taken away again;
//   - formats inside one another are shown, and a click in them finds its place.
// The rules for a single line are MarkdownInlineFormatTest's.
// Runs headless under Xvfb; skips when there is no display.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraCanvasWindow.h"
#include "DisplayRequired.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

using namespace UltraCanvas;
using Format = MarkdownInlineFormat;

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

// "эмо" and a longer Cyrillic word: two bytes a letter.
const std::string kWord = "\xD1\x8D\xD0\xBC\xD0\xBE";
const std::string kSample = "\xD0\xB6\xD0\xB8\xD1\x80\xD0\xBD\xD1\x8B\xD0\xB9";

class Area : public UltraCanvasTextArea {
public:
    using UltraCanvasTextArea::UltraCanvasTextArea;
    using UltraCanvasTextArea::LineColumnToCursorPos;
    const LineLayoutBase* Layout(int line) { return GetActualLineLayout(line); }
};

void TestText(const std::string& name, const UltraCanvasTextArea& area, const std::string& expected) {
    TEST(name, area.GetText() == expected);
    if (area.GetText() != expected) std::cerr << "   got: [" << area.GetText() << "]" << std::endl;
}

void PutCaret(UltraCanvasTextArea& area, int line, int column) {
    area.ClearSelection();
    area.SetCursorPosition(LineColumnIndex{line, column});
}

void Select(UltraCanvasTextArea& area, LineColumnIndex from, LineColumnIndex to) {
    area.SetSelection(from, to);
    area.SetCursorPosition(to);
}

bool CaretAt(const UltraCanvasTextArea& area, int line, int column) {
    const LineColumnIndex at = area.GetCursorPosition();
    if (at.lineIndex == line && at.columnIndex == column) return true;
    std::cerr << "   the caret is at " << at.lineIndex << ", " << at.columnIndex << std::endl;
    return false;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   TextArea Markdown Inline Format Suite"  << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("TextAreaMarkdownInlineFormatTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "TextAreaMarkdownInlineFormatTest";
    cfg.width = 600;
    cfg.height = 300;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();

    auto area = std::make_shared<Area>("Markdown", 0, 0, 580, 280);
    window->AddChild(area);
    area->SetShowLineNumbers(false);
    area->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
    area->SetFocus(true);

    std::cerr << "\n--- A caret in a line of text ---" << std::endl;
    const std::string line = "some " + kWord + " here";
    area->SetText(line);
    PutCaret(*area, 0, 7);
    area->ToggleMarkdownInlineFormat(Format::Bold, "bold text");
    TestText("The word gets the format, no sample text", *area, "some **" + kWord + "** here");
    TEST("...nothing is selected, the caret keeps its place in the word", !area->HasSelection() && CaretAt(*area, 0, 9));
    TEST("...the button is pressed", area->HasMarkdownInlineFormat(Format::Bold));
    TEST("...no other is", !area->HasMarkdownInlineFormat(Format::Italic));
    area->ToggleMarkdownInlineFormat(Format::Bold, "bold text");
    TestText("The second call takes it away", *area, line);
    TEST("...the caret is where it was", CaretAt(*area, 0, 7));
    area->Undo();
    TestText("One undo brings it back", *area, "some **" + kWord + "** here");
    area->Undo();
    TestText("...and one more the plain text", *area, line);

    std::cerr << "\n--- A selection ---" << std::endl;
    area->SetText(line);
    Select(*area, {0, 5}, {0, 8});
    area->ToggleMarkdownInlineFormat(Format::Italic, "emphasized text");
    TestText("It gets the format", *area, "some *" + kWord + "* here");
    TEST("...and stays selected", area->GetSelectedText() == kWord);
    area->ToggleMarkdownInlineFormat(Format::Bold);
    TestText("A second format goes on top", *area, "some ***" + kWord + "*** here");
    TEST("...both buttons are pressed",
         area->HasMarkdownInlineFormat(Format::Bold) && area->HasMarkdownInlineFormat(Format::Italic));
    area->ToggleMarkdownInlineFormat(Format::Italic);
    TestText("...and either comes off by itself", *area, "some **" + kWord + "** here");
    Select(*area, {0, 10}, {0, 7});
    area->ToggleMarkdownInlineFormat(Format::Bold);
    TEST("Selected backwards it stays so", area->GetText() == line && CaretAt(*area, 0, 5) &&
         area->GetSelectionStart().columnIndex == 8);

    std::cerr << "\n--- Several lines ---" << std::endl;
    const std::string list = "title\n- one\n\n- [ ] two\nend";
    area->SetText(list);
    Select(*area, {1, 0}, {3, 9});
    area->ToggleMarkdownInlineFormat(Format::Bold, "bold text");
    TestText("Each gets it behind its marker, the blank one nothing", *area, "title\n- **one**\n\n- [ ] **two**\nend");
    TEST("...the texts are selected", area->GetSelectedText() == "one**\n\n- [ ] **two");
    area->ToggleMarkdownInlineFormat(Format::Bold, "bold text");
    TestText("...and off again", *area, list);
    area->SetText("**one**\ntwo");
    Select(*area, {0, 0}, {1, 3});
    TEST("One line of two has it: the button is up", !area->HasMarkdownInlineFormat(Format::Bold));
    area->ToggleMarkdownInlineFormat(Format::Bold);
    TestText("...and gives it to the other", *area, "**one**\n**two**");
    area->Undo();
    TestText("...in one step", *area, "**one**\ntwo");

    std::cerr << "\n--- An empty line ---" << std::endl;
    area->SetText("one\n\nend");
    PutCaret(*area, 1, 0);
    area->ToggleMarkdownInlineFormat(Format::Bold, kSample);
    TestText("It gets the sample text", *area, "one\n**" + kSample + "**\nend");
    TEST("...selected, letter for letter", area->GetSelectedText() == kSample);
    area->ToggleMarkdownInlineFormat(Format::Bold, kSample);
    TestText("The second call takes both away", *area, "one\n\nend");
    TEST("...with nothing left selected", !area->HasSelection() && CaretAt(*area, 1, 0));

    std::cerr << "\n--- Between words ---" << std::endl;
    area->SetText("one  two");
    PutCaret(*area, 0, 4);
    area->ToggleMarkdownInlineFormat(Format::Bold, "bold text");
    TestText("The markers, to type between", *area, "one **** two");
    TEST("...the caret between them, the button pressed",
         CaretAt(*area, 0, 6) && area->HasMarkdownInlineFormat(Format::Bold));
    area->InsertText("x");
    TestText("What is typed is in the format", *area, "one **x** two");
    area->Undo();
    area->ToggleMarkdownInlineFormat(Format::Bold, "bold text");
    TestText("...or none was wanted", *area, "one  two");

    std::cerr << "\n--- A long line, stored in pieces ---" << std::endl;
    std::string words;
    while (words.size() < 30000) words += "word ";
    area->SetText(words + "\nend");
    const int pieces = area->GetLineCount();
    area->SelectAll();
    area->ToggleMarkdownInlineFormat(Format::Bold);
    TEST("Selected whole, it is bold", pieces > 3 && area->HasMarkdownInlineFormat(Format::Bold));
    area->ToggleMarkdownInlineFormat(Format::Bold);
    TEST("...and is not", area->GetText() == words + "\nend");

    std::cerr << "\n--- A code block ---" << std::endl;
    area->SetText("a\nb c\nd\ne");
    Select(*area, {1, 1}, {2, 1});
    area->ToggleMarkdownCodeBlock("code");
    TestText("Whole lines go between the fences", *area, "a\n```\nb c\nd\n```\ne");
    TEST("...the selection stays on its text", area->GetSelectedText() == " c\nd");
    area->ToggleMarkdownCodeBlock("code");
    TestText("The second call takes the fences away", *area, "a\nb c\nd\ne");
    TEST("...the selection still stays", area->GetSelectedText() == " c\nd");
    area->Undo();
    TestText("One undo", *area, "a\n```\nb c\nd\n```\ne");
    area->Undo();
    TestText("...each", *area, "a\nb c\nd\ne");
    area->SetText("a\nlast");
    PutCaret(*area, 1, 2);
    area->ToggleMarkdownCodeBlock("code");
    TestText("The caret's line, the last one, no sample text", *area, "a\n```\nlast\n```");
    TEST("...the caret stays in its word", !area->HasSelection() && CaretAt(*area, 2, 2));
    area->ToggleMarkdownCodeBlock("code");
    TestText("...and off", *area, "a\nlast");
    TEST("......with the caret there", CaretAt(*area, 1, 2));
    area->SetText("x\n\ny");
    PutCaret(*area, 1, 0);
    area->ToggleMarkdownCodeBlock("code");
    TestText("An empty line gets the sample", *area, "x\n```\ncode\n```\ny");
    TEST("...selected", area->GetSelectedText() == "code");
    area->ToggleMarkdownCodeBlock("code");
    TestText("...and loses it again", *area, "x\n\ny");
    area->SetText("```cpp\nint a;\nint b;\n```\ntext");
    PutCaret(*area, 2, 3);
    area->ToggleMarkdownCodeBlock("code");
    TestText("Somebody else's block goes as a whole", *area, "int a;\nint b;\ntext");
    TEST("...the caret stays", CaretAt(*area, 1, 3));

    std::cerr << "\n--- Text around the selection ---" << std::endl;
    area->SetText("see " + kWord + " there");
    PutCaret(*area, 0, 5);
    area->InsertTextAroundSelection("[", "](address)", kSample, true);
    TestText("The word at the caret", *area, "see [" + kWord + "](address) there");
    TEST("...selected", area->GetSelectedText() == kWord);
    area->Undo();
    TestText("One undo", *area, "see " + kWord + " there");
    PutCaret(*area, 0, 4);
    area->InsertTextAroundSelection("|\n", "\n|", kSample);
    TestText("Or the sample, over several lines", *area, "see |\n" + kSample + "\n|" + kWord + " there");
    TEST("...selected, letter for letter", area->GetSelectedText() == kSample);

    area->SetText("see " + kWord + " there");
    PutCaret(*area, 0, 5);
    area->InsertTextAroundSelection("![", "](path)", kSample);
    TestText("The sample never cuts the word at the caret in two", *area,
             "see " + kWord + "![" + kSample + "](path) there");

    std::cerr << "\n--- Read-only ---" << std::endl;
    area->SetText("one");
    PutCaret(*area, 0, 1);
    area->SetReadOnly(true);
    area->ToggleMarkdownInlineFormat(Format::Bold, "bold text");
    area->ToggleMarkdownCodeBlock("code");
    area->InsertTextAroundSelection("[", "]", "x");
    TestText("Nothing changes", *area, "one");
    area->SetReadOnly(false);

    std::cerr << "\n--- Formats inside one another, as shown ---" << std::endl;
    auto shown = [&](const std::string& source) {
        area->SetText("first\n" + source);
        PutCaret(*area, 0, 0);
        window->UpdateAndRender();
        const LineLayoutBase* layout = area->Layout(1);
        return layout && layout->layout ? layout->layout->GetText() : std::string("(none)");
    };
    TEST("Both at once", shown("a ***b*** c") == "a b c");
    TEST("Italic in bold", shown("**a *b* c**") == "a b c");
    TEST("Code in bold", shown("**a `b*` c**") == "a b* c");
    TEST("Bold in a link", shown("[a **b**](c)") == "a b");
    TEST("A name with underscores", shown("my_file_name") == "my_file_name");
    TEST("A product", shown("2 * 3 * 4") == "2 * 3 * 4");
    // Every letter shown knows its place in the source.
    const std::string nested = "x **" + kWord + " *b \\*c* `d`** [e **f**](g) h";
    const std::string visible = shown(nested);
    TEST("All of them", visible == "x " + kWord + " b *c d e f h");
    const LineLayoutBase* layout = area->Layout(1);
    bool places = true;
    for (int i = 0; i < utf8_length(visible); ++i) {
        const int source = VisibleCpToSourceCp(layout->cpMap, i);
        if (utf8_get_cp(visible, i) != utf8_get_cp(nested, source)) places = false;
        if (SourceCpToVisibleCp(layout->cpMap, source) != i) places = false;
    }
    TEST("...each letter at its place in the source", places);

    std::cerr << "\n" << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
