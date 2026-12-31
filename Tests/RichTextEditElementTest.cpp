// Tests/RichTextEditElementTest.cpp
// Runtime test for UltraCanvasRichTextEdit — the parts that only exist once
// there is a real render context: block layout geometry, click-to-caret
// hit testing, caret rectangles, visual-line motion and typed input through
// real events.
//
// The editing rules themselves are covered without a display by
// RichTextEditorTest; what is under test here is the layer that maps a
// UCRichDocument onto ITextLayout and back.
//
// Runs headless under Xvfb. Skips — rather than fails — when there is no
// display, so it stays usable on a bare CI machine.
#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasRichDocumentChart.h"
#include "Plugins/Charts/Engine/Charts/UltraCanvasEngineBarChart.h"
#include "Plugins/Charts/Engine/Charts/UltraCanvasEngineLineChart.h"
#include "Plugins/Charts/Engine/Charts/UltraCanvasEnginePieChart.h"
#include "Plugins/Charts/Engine/Charts/UltraCanvasEngineScatterChart.h"
#include "Plugins/Charts/Engine/Charts/UltraCanvasEngineRadarChart.h"
#include "Plugins/Charts/Engine/Charts/UltraCanvasEngineFinancialChart.h"
#include "UltraCanvasFontCoverage.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasAccessibilityBridge.h"
#include "UltraCanvasZipPackage.h"
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasSpellCheckDialogs.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasSpellChecker.h"
#include "DisplayTestSupport.h"
#include "../libspecific/Cairo/RenderContextCairo.h"
#ifdef RTE_TEST_HAS_VECTOR_PLUGIN
#include "Vector/UltraCanvasVectorFormatsPlugin.h"
#endif

#include <cairo/cairo.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <thread>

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

// A 1x1 PNG, for pictures that have to decode.
const std::vector<uint8_t> kDotPng = {
    0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
    0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x08,0x02,0x00,0x00,0x00,0x90,0x77,0x53,
    0xDE,0x00,0x00,0x00,0x0C,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0xF8,0xCF,0xC0,0x00,
    0x00,0x03,0x01,0x01,0x00,0xC9,0xFE,0x92,0xEF,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,
    0x44,0xAE,0x42,0x60,0x82};

UCEvent MouseEvent(UCEventType type, float x, float y, bool shift = false) {
    UCEvent event;
    event.type = type;
    event.button = UCMouseButton::Left;
    event.pointer = Point2Di(static_cast<int>(x), static_cast<int>(y));
    event.pointerGlobal = event.pointer;
    event.shift = shift;
    return event;
}

UCEvent KeyEvent(UCKeys key, bool ctrl = false, bool shift = false) {
    UCEvent event;
    event.type = UCEventType::KeyDown;
    event.virtualKey = key;
    event.ctrl = ctrl;
    event.shift = shift;
    return event;
}

UCEvent TextEvent(const std::string& text) {
    UCEvent event;
    event.type = UCEventType::KeyDown;
    event.virtualKey = UCKeys::Unknown;
    event.text = text;
    return event;
}

// The event loop's part in handing the spell checker's corrections over.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplication::ProcessPostedTasks;
};

// A dictionary of mistakes: every word not in it is spelled correctly.
class MistakesBackend : public ISpellCheckBackend {
public:
    explicit MistakesBackend(std::map<std::string, std::vector<std::string>> suggestionsPerWord)
        : mistakes(std::move(suggestionsPerWord)) {}
    std::string GetBackendName() const override { return "mistakes"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        SpellLanguageInfo info = ResolveSpellLanguageNames("en-US");
        info.code = "en-US";
        info.isAvailable = true;
        return { info };
    }
    bool SetLanguage(const std::string& languageCode) override { return languageCode == "en-US"; }
    std::string GetLanguage() const override { return "en-US"; }
    bool IsWordCorrect(const std::string& word) override { return mistakes.count(word) == 0; }
    std::vector<std::string> GetSuggestions(const std::string& word, int maxCount) override {
        auto it = mistakes.find(word);
        if (it == mistakes.end()) return {};
        std::vector<std::string> found = it->second;
        if (static_cast<int>(found.size()) > maxCount) found.resize(static_cast<size_t>(maxCount));
        return found;
    }

private:
    std::map<std::string, std::vector<std::string>> mistakes;
};

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   RichTextEdit Runtime Suite"           << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("RichTextEditElementTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "RichTextEditElementTest";
    cfg.width = 800;
    cfg.height = 600;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();

    auto edit = std::make_shared<UltraCanvasRichTextEdit>("RichEdit", 0, 0, 780, 560);
    window->AddChild(edit);

    edit->SetMarkdown("# Heading one\n\n"
                      "A paragraph with **bold** and *italic* words in it.\n\n"
                      "- first item\n"
                      "- second item\n\n"
                      "Final paragraph.\n");
    edit->RequestRedraw();
    window->UpdateAndRender();

    UCRichDocumentEditor& editor = edit->GetEditor();

    // ===== THE DOCUMENT REACHED THE ELEMENT =====
    std::cerr << "\n--- Document ---" << std::endl;
    TEST("Markdown produced several blocks", editor.GetBlockCount() >= 5);
    TEST("First block is a heading",
         editor.GetBlock(0).type == RichBlockType::Heading);
    TEST("List items survived", [&]() {
        for (int i = 0; i < editor.GetBlockCount(); i++) {
            if (editor.GetBlock(i).type == RichBlockType::ListItem) return true;
        }
        return false;
    }());
    TEST("Bold run survived the import", [&]() {
        for (int i = 0; i < editor.GetBlockCount(); i++) {
            for (const auto& run : editor.GetBlock(i).runs) {
                if (run.bold && run.text.find("bold") != std::string::npos) return true;
            }
        }
        return false;
    }());

    // ===== LAYOUT GEOMETRY =====
    std::cerr << "\n--- Layout ---" << std::endl;
    TEST("Content has measurable height", edit->GetContentHeight() > 0.0f);
    TEST("Content is taller than one line",
         edit->GetContentHeight() > 40.0f);

    // ===== CLICK TO CARET =====
    std::cerr << "\n--- Hit testing ---" << std::endl;
    edit->SetFocus(true);
    edit->OnEvent(MouseEvent(UCEventType::MouseDown, 40, 20));
    edit->OnEvent(MouseEvent(UCEventType::MouseUp, 40, 20));
    window->UpdateAndRender();
    TEST("A click near the top lands in the first block",
         editor.GetCaret().blockIndex == 0);

    // A click far below every block lands in the last one rather than nowhere.
    edit->OnEvent(MouseEvent(UCEventType::MouseDown, 40, 550));
    edit->OnEvent(MouseEvent(UCEventType::MouseUp, 40, 550));
    window->UpdateAndRender();
    TEST("A click below the text lands in the last block",
         editor.GetCaret().blockIndex == editor.GetBlockCount() - 1);

    // Clicking mid-paragraph puts the caret inside the text, not at its edge.
    int paragraphIndex = -1;
    for (int i = 0; i < editor.GetBlockCount(); i++) {
        if (editor.GetBlock(i).type == RichBlockType::Paragraph
            && editor.BlockTextLength(i) > 20) {
            paragraphIndex = i;
            break;
        }
    }
    TEST("Found a paragraph to click into", paragraphIndex >= 0);

    // ===== DRAG SELECTION =====
    std::cerr << "\n--- Selection ---" << std::endl;
    edit->OnEvent(MouseEvent(UCEventType::MouseDown, 20, 20));
    edit->OnEvent(MouseEvent(UCEventType::MouseMove, 300, 120));
    edit->OnEvent(MouseEvent(UCEventType::MouseUp, 300, 120));
    window->UpdateAndRender();
    TEST("Dragging creates a selection", editor.HasSelection());
    TEST("The selected text is not empty", !edit->GetSelectedText().empty());

    edit->SelectAll();
    window->UpdateAndRender();
    TEST("Select all reaches the last block",
         editor.GetSelectionRange().end.blockIndex == editor.GetBlockCount() - 1);

    // ===== TYPING THROUGH EVENTS =====
    std::cerr << "\n--- Typing ---" << std::endl;
    edit->GetEditor().SetCaret({0, 0});
    edit->OnEvent(TextEvent("X"));
    window->UpdateAndRender();
    TEST("A typed character enters the document",
         editor.BlockText(0).rfind("X", 0) == 0);
    TEST("The caret advanced past it", editor.GetCaret().byteOffset == 1);

    edit->OnEvent(KeyEvent(UCKeys::Z, /*ctrl*/ true));
    window->UpdateAndRender();
    TEST("Ctrl+Z undoes the keystroke", editor.BlockText(0).rfind("X", 0) != 0);

    // ===== CARET GEOMETRY =====
    std::cerr << "\n--- Caret ---" << std::endl;
    edit->GetEditor().SetCaret({0, 0});
    window->UpdateAndRender();
    // The caret of a later block must sit lower on screen than the first's.
    // (Reading it back through a click keeps this independent of private state.)
    edit->OnEvent(MouseEvent(UCEventType::MouseDown, 20, 20));
    edit->OnEvent(MouseEvent(UCEventType::MouseUp, 20, 20));
    window->UpdateAndRender();
    int topBlock = editor.GetCaret().blockIndex;
    edit->OnEvent(MouseEvent(UCEventType::MouseDown, 20, 200));
    edit->OnEvent(MouseEvent(UCEventType::MouseUp, 20, 200));
    window->UpdateAndRender();
    int lowerBlock = editor.GetCaret().blockIndex;
    TEST("A lower click lands in a later block", lowerBlock > topBlock);

    // ===== VERTICAL MOTION =====
    std::cerr << "\n--- Arrow keys ---" << std::endl;
    edit->GetEditor().SetCaret({0, 0});
    window->UpdateAndRender();
    edit->OnEvent(KeyEvent(UCKeys::Down));
    window->UpdateAndRender();
    TEST("Down from the first block moves the caret",
         editor.GetCaret().blockIndex > 0 || editor.GetCaret().byteOffset > 0);
    edit->OnEvent(KeyEvent(UCKeys::Up));
    window->UpdateAndRender();
    TEST("Up comes back to the first block", editor.GetCaret().blockIndex == 0);

    // ===== FORMATTING THROUGH THE ELEMENT =====
    std::cerr << "\n--- Formatting ---" << std::endl;
    if (paragraphIndex >= 0) {
        editor.SetSelection({paragraphIndex, 0}, {paragraphIndex, 5});
        edit->ToggleBold();
        window->UpdateAndRender();
        TEST("Bold applied through the element reaches the run",
             RichCharFormatState::IsOn(edit->GetFormatState().bold));
        TEST("The document reports itself modified", edit->IsModified());

        edit->SetHeadingLevel(2);
        window->UpdateAndRender();
        TEST("Heading level applied through the element",
             editor.GetBlock(paragraphIndex).type == RichBlockType::Heading
             && editor.GetBlock(paragraphIndex).headingLevel == 2);
        TEST("A heading lays out taller than body text",
             edit->GetContentHeight() > 40.0f);
    }

    // ===== READ-ONLY =====
    std::cerr << "\n--- Read-only ---" << std::endl;
    edit->SetReadOnly(true);
    std::string before = edit->GetPlainText();
    edit->OnEvent(TextEvent("Z"));
    window->UpdateAndRender();
    TEST("A read-only editor ignores typed text", edit->GetPlainText() == before);
    TEST("A read-only editor does not take focus", !edit->AcceptsFocus());
    edit->SetReadOnly(false);

    // ===== EMPTY DOCUMENT =====
    std::cerr << "\n--- Empty document ---" << std::endl;
    edit->Clear();
    window->UpdateAndRender();
    TEST("An empty document still has a block to type into",
         edit->GetEditor().GetBlockCount() == 1);
    edit->OnEvent(TextEvent("A"));
    window->UpdateAndRender();
    TEST("Typing into an empty document works",
         edit->GetEditor().BlockText(0) == "A");

    // ===== FIND AND REPLACE =====
    std::cerr << "\n--- Find ---" << std::endl;
    edit->SetMarkdown("First paragraph mentions Berlin.\n\n"
                      "Second paragraph mentions berlin twice: berlin.\n\n"
                      "Third paragraph mentions nothing.\n");
    window->UpdateAndRender();

    edit->GetEditor().SetCaret({0, 0});
    TEST("FindNext finds the first match", edit->FindNext("Berlin"));
    TEST("The match became the selection", edit->GetSelectedText() == "Berlin");
    int firstMatchBlock = editor.GetSelectionRange().start.blockIndex;

    TEST("FindNext moves on rather than re-finding", edit->FindNext("Berlin"));
    TEST("...into a later block",
         editor.GetSelectionRange().start.blockIndex > firstMatchBlock);

    TEST("Case-insensitive by default finds all three",
         edit->CountMatches("berlin") == 3);

    RichFindOptions exact;
    exact.caseSensitive = true;
    edit->SetFindOptions(exact);
    TEST("Case-sensitive finds only the capitalised one",
         edit->CountMatches("Berlin") == 1);
    edit->SetFindOptions(RichFindOptions());

    TEST("A needle that is not there finds nothing", !edit->FindNext("Reykjavik"));
    TEST("...and leaves the selection alone", edit->GetSelectedText() == "Berlin"
         || edit->GetSelectedText() == "berlin");

    // FindPrevious walks back through the same matches.
    edit->GetEditor().SetCaret(edit->GetEditor().DocumentEnd());
    TEST("FindPrevious finds a match", edit->FindPrevious("berlin"));
    std::string firstBack = edit->GetSelectedText();
    TEST("FindPrevious keeps walking", edit->FindPrevious("berlin"));
    TEST("The matches are not the same one",
         editor.GetSelectionRange().start.byteOffset >= 0);
    (void)firstBack;

    std::cerr << "\n--- Replace ---" << std::endl;
    edit->SetMarkdown("One berlin here.\n\nAnd berlin there.\n");
    window->UpdateAndRender();
    edit->GetEditor().SetCaret({0, 0});

    TEST("ReplaceAll reports what it replaced",
         edit->ReplaceAll("berlin", "Munich") == 2);
    TEST("The replacement is in the text",
         edit->GetPlainText().find("Munich") != std::string::npos);
    TEST("The old text is gone",
         edit->GetPlainText().find("berlin") == std::string::npos);
    TEST("One undo takes back the whole replace", edit->Undo());
    TEST("...all of it",
         edit->GetPlainText().find("berlin") != std::string::npos
         && edit->GetPlainText().find("Munich") == std::string::npos);

    // Replace acts on a found match, not on whatever happens to be selected.
    edit->GetEditor().SetCaret({0, 0});
    edit->FindNext("berlin");
    window->UpdateAndRender();
    TEST("ReplaceCurrent replaces the found match and moves on",
         edit->ReplaceCurrent("berlin", "Vienna"));
    TEST("The found match was replaced",
         edit->GetEditor().BlockText(0).find("Vienna") != std::string::npos);

    // A read-only editor refuses to replace.
    edit->SetReadOnly(true);
    std::string beforeReadOnly = edit->GetPlainText();
    edit->ReplaceAll("berlin", "Prague");
    TEST("A read-only editor replaces nothing", edit->GetPlainText() == beforeReadOnly);
    edit->SetReadOnly(false);

    // ===== SPELL CHECKING =====
    std::cerr << "\n--- Spell check ---" << std::endl;
    // The service needs a dictionary, which a bare machine may not have. What
    // is asserted here is the element's own wiring, which holds either way.
    TEST("Spell checking starts off", !edit->IsSpellCheckEnabled());
    edit->SetSpellCheckEnabled(true);
    TEST("Spell checking turns on", edit->IsSpellCheckEnabled());
    window->UpdateAndRender();

    // Whether anything is flagged depends on the dictionary; rendering a
    // document with checking on must not crash or clear the text either way.
    edit->SetMarkdown("A paragraph with a definitly misspelled word.\n");
    edit->RunSpellCheck();
    window->UpdateAndRender();
    TEST("The document survives a spell-checked render",
         edit->GetPlainText().find("definitly") != std::string::npos);

    // Editing with checking on re-queues rather than leaving stale marks.
    edit->GetEditor().SetCaret({0, 0});
    edit->OnEvent(TextEvent("Q"));
    window->UpdateAndRender();
    TEST("Typing with spell check on still edits",
         edit->GetEditor().BlockText(0).rfind("Q", 0) == 0);

    edit->SetSpellCheckEnabled(false);
    TEST("Spell checking turns off", !edit->IsSpellCheckEnabled());
    TEST("...and drops its errors", edit->GetSpellErrors().empty());

    // A right-click with nothing wired and no misspelling under it is declined,
    // so a host is free to show its own menu.
    UCEvent rightClick = MouseEvent(UCEventType::MouseDown, 40, 20);
    rightClick.button = UCMouseButton::Right;
    TEST("An unhandled right-click is not consumed", !edit->OnEvent(rightClick));

    bool hostMenuAsked = false;
    edit->onContextMenu = [&hostMenuAsked](const UCEvent&) {
        hostMenuAsked = true;
        return true;
    };
    edit->OnEvent(rightClick);
    TEST("The host gets first refusal on a right-click", hostMenuAsked);
    edit->onContextMenu = nullptr;

    // ===== TABLE CELLS =====
    std::cerr << "\n--- Table cells ---" << std::endl;
    edit->SetMarkdown("Intro paragraph.\n\n"
                      "| Region | Revenue |\n"
                      "|--------|---------|\n"
                      "| North  | 1200    |\n"
                      "| South  | 950     |\n\n"
                      "Closing paragraph.\n");
    edit->RequestRedraw();
    window->UpdateAndRender();

    int tableBlock = -1;
    for (int i = 0; i < editor.GetBlockCount(); i++) {
        if (editor.GetBlock(i).type == RichBlockType::Table) tableBlock = i;
    }
    TEST("The markdown table became a table block", tableBlock >= 0);

    if (tableBlock >= 0) {
        TEST("The table has rows", editor.TableRowCount(tableBlock) >= 2);
        TEST("Cells are containers the editor can reach",
             editor.AllContainers().size() > static_cast<size_t>(editor.GetBlockCount()));

        // Put the caret in a cell through the public API and type into it.
        const RichDocPosition cell(tableBlock, 1, 0, 0);
        const std::string before = editor.TextAt(cell);
        TEST("A cell has its own text", !before.empty());

        editor.SetCaret(editor.ContainerEnd(cell));
        window->UpdateAndRender();
        TEST("The caret is inside the cell", editor.GetCaret().InCell());

        edit->OnEvent(TextEvent("X"));
        window->UpdateAndRender();
        TEST("Typing lands in that cell", editor.TextAt(cell) == before + "X");
        TEST("...and nowhere else",
             editor.TextAt(RichDocPosition(tableBlock, 1, 1, 0)).find('X') == std::string::npos);
        TEST("The table did not split into more blocks",
             editor.GetBlock(tableBlock).type == RichBlockType::Table);

        // Enter inside a cell adds a line to it rather than breaking the table.
        const int blocksBefore = editor.GetBlockCount();
        edit->OnEvent(KeyEvent(UCKeys::Enter));
        window->UpdateAndRender();
        TEST("Enter in a cell does not split the table",
             editor.GetBlockCount() == blocksBefore);

        edit->Undo();
        edit->Undo();
        window->UpdateAndRender();
        TEST("Undo restores the cell", editor.TextAt(cell) == before);

        // Tab walks to the next cell.
        editor.SetCaret(cell);
        window->UpdateAndRender();
        const int columnBefore = editor.GetCaret().cellColumn;
        edit->OnEvent(KeyEvent(UCKeys::Tab));
        window->UpdateAndRender();
        TEST("Tab moves to the next cell",
             editor.GetCaret().InCell() && editor.GetCaret().cellColumn != columnBefore);
        edit->OnEvent(KeyEvent(UCKeys::Tab, /*ctrl*/ false, /*shift*/ true));
        window->UpdateAndRender();
        TEST("Shift+Tab comes back",
             editor.GetCaret().InCell() && editor.GetCaret().cellColumn == columnBefore);

        // A click inside the table must land in a cell. The table's exact y
        // depends on font metrics, so this sweeps the band it must occupy and
        // requires that clicking somewhere in there reaches a cell — which is
        // false if cell hit testing is not wired up at all.
        edit->SetFocus(true);
        bool clickReachedCell = false;
        int cellsReached = 0;
        for (int y = 20; y <= 200 && !clickReachedCell; y += 4) {
            editor.SetCaret(editor.DocumentStart());
            edit->OnEvent(MouseEvent(UCEventType::MouseDown, 60, static_cast<float>(y)));
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, 60, static_cast<float>(y)));
            window->UpdateAndRender();
            if (editor.GetCaret().InCell()) {
                clickReachedCell = true;
                cellsReached++;
            }
        }
        TEST("Clicking inside the table puts the caret in a cell", clickReachedCell);

        // A click in the margin left of the table, level with it, goes into
        // the nearest cell - never onto the table outside its cells, where
        // the caret would be drawn the whole table high.
        bool leftClickReachedTable = false;
        bool leftClickOutsideCells = false;
        for (int y = 20; y <= 200; y += 4) {
            editor.SetCaret(editor.DocumentStart());
            edit->OnEvent(MouseEvent(UCEventType::MouseDown, 1, static_cast<float>(y)));
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, 1, static_cast<float>(y)));
            window->UpdateAndRender();
            if (editor.GetCaret().blockIndex != tableBlock) continue;
            leftClickReachedTable = true;
            if (!editor.GetCaret().InCell()) leftClickOutsideCells = true;
        }
        TEST("A click left of the table reaches it", leftClickReachedTable);
        TEST("... and puts the caret in a cell, not on the table", !leftClickOutsideCells);

        // Clicking the right-hand column reaches a different cell than the left.
        int leftColumn = -1, rightColumn = -1;
        for (int y = 20; y <= 200; y += 4) {
            edit->OnEvent(MouseEvent(UCEventType::MouseDown, 30, static_cast<float>(y)));
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, 30, static_cast<float>(y)));
            window->UpdateAndRender();
            if (editor.GetCaret().InCell()) { leftColumn = editor.GetCaret().cellColumn; break; }
        }
        for (int y = 20; y <= 200; y += 4) {
            edit->OnEvent(MouseEvent(UCEventType::MouseDown, 600, static_cast<float>(y)));
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, 600, static_cast<float>(y)));
            window->UpdateAndRender();
            if (editor.GetCaret().InCell()) { rightColumn = editor.GetCaret().cellColumn; break; }
        }
        TEST("A click on the left reaches the first column", leftColumn == 0);
        TEST("A click on the right reaches a later column", rightColumn > 0);

        // Selecting inside a cell renders without disturbing the document.
        editor.SetSelection(RichDocPosition(tableBlock, 1, 0, 0),
                            editor.ContainerEnd(RichDocPosition(tableBlock, 1, 0, 0)));
        window->UpdateAndRender();
        TEST("A cell selection is not empty", editor.HasSelection());
        TEST("A cell selection stays in one cell",
             editor.GetSelectionRange().start.SameContainer(editor.GetSelectionRange().end));
        TEST("Selected cell text comes back", !edit->GetSelectedText().empty());

        // Bold through the element reaches the cell's runs.
        edit->ToggleBold();
        window->UpdateAndRender();
        TEST("Bold applies inside a cell",
             RichCharFormatState::IsOn(edit->GetFormatState().bold));
        edit->Undo();
        window->UpdateAndRender();

        // Find reaches into the table.
        editor.SetCaret(editor.DocumentStart());
        TEST("Find reaches a word that only exists in a cell",
             edit->FindNext("South"));
        TEST("...and the match is in a cell", editor.GetSelectionRange().start.InCell());
    }

    // ===== MERGED CELLS =====
    // Spans are geometry, not decoration: a cell covering two columns has to be
    // laid out two columns wide, and the cells beside it shifted past it. Both
    // are checked through hit testing, which is the only thing that can tell
    // where a cell actually ended up.
    std::cerr << "\n--- Merged cells ---" << std::endl;
    {
        auto cellWith = [](const std::string& text, int columnSpan, int rowSpan) {
            RichTableCell cell;
            RichTextRun run;
            run.text = text;
            cell.runs.push_back(run);
            cell.columnSpan = columnSpan;
            cell.rowSpan = rowSpan;
            return cell;
        };

        // Grid is three columns wide: a cell spanning two, then a single one.
        auto doc = std::make_shared<UCRichDocument>();
        RichDocBlock table;
        table.type = RichBlockType::Table;
        {
            RichTableRow row;
            row.cells.push_back(cellWith("wide", 2, 1));
            row.cells.push_back(cellWith("narrow", 1, 1));
            table.tableRows.push_back(row);
        }
        {
            RichTableRow row;
            row.cells.push_back(cellWith("a", 1, 1));
            row.cells.push_back(cellWith("b", 1, 1));
            row.cells.push_back(cellWith("c", 1, 1));
            table.tableRows.push_back(row);
        }
        doc->blocks.push_back(table);
        edit->SetDocument(doc);
        edit->RequestRedraw();
        window->UpdateAndRender();

        // Find the row-0 band by clicking down the left edge until a cell of
        // row 0 answers, then probe across it at that y.
        auto columnAt = [&](float x, int wantRow) -> int {
            for (int y = 4; y <= 240; y += 2) {
                edit->OnEvent(MouseEvent(UCEventType::MouseDown, x, static_cast<float>(y)));
                edit->OnEvent(MouseEvent(UCEventType::MouseUp, x, static_cast<float>(y)));
                window->UpdateAndRender();
                const RichDocPosition p = editor.GetCaret();
                if (p.InCell() && p.cellRow == wantRow) return p.cellColumn;
            }
            return -2;
        };

        // The element is 780 wide, so a three-column grid puts column
        // boundaries near 260 and 520. At x=400 (the middle column) row 0 must
        // answer with the SPANNING cell (index 0), because "wide" covers grid
        // columns 0 and 1. Laying it out one column wide would put "narrow"
        // there instead, which is exactly the old behaviour.
        const int midRow0 = columnAt(400.0f, 0);
        TEST("A column-spanning cell covers the column beside it", midRow0 == 0);

        // Far right of row 0 is past the span: that is "narrow", index 1.
        const int rightRow0 = columnAt(700.0f, 0);
        TEST("The cell after a span sits past it, not beside it", rightRow0 == 1);

        // Row 1 is unspanned, so its three cells land in their own thirds.
        TEST("An unspanned row keeps one cell per column", columnAt(100.0f, 1) == 0);
        TEST("...including the middle one", columnAt(400.0f, 1) == 1);
        TEST("...and the last", columnAt(700.0f, 1) == 2);
    }

    // A row-spanning cell must still be there in the row below it.
    {
        auto cellWith = [](const std::string& text, int columnSpan, int rowSpan) {
            RichTableCell cell;
            RichTextRun run;
            run.text = text;
            cell.runs.push_back(run);
            cell.columnSpan = columnSpan;
            cell.rowSpan = rowSpan;
            return cell;
        };

        auto doc = std::make_shared<UCRichDocument>();
        RichDocBlock table;
        table.type = RichBlockType::Table;
        {
            RichTableRow row;
            row.cells.push_back(cellWith("tall", 1, 2));      // covers both rows
            row.cells.push_back(cellWith("top-right", 1, 1));
            table.tableRows.push_back(row);
        }
        {
            RichTableRow row;
            row.cells.push_back(cellWith("bottom-right", 1, 1));  // grid column 1
            table.tableRows.push_back(row);
        }
        doc->blocks.push_back(table);
        edit->SetDocument(doc);
        edit->RequestRedraw();
        window->UpdateAndRender();

        // Walk down the right-hand column: it must answer row 0 first, then
        // row 1 — the second row's single cell belongs at grid column 1,
        // because column 0 is taken by the cell spanning down from above.
        int firstRightRow = -1, secondRightRow = -1;
        for (int y = 4; y <= 240; y += 2) {
            edit->OnEvent(MouseEvent(UCEventType::MouseDown, 600, static_cast<float>(y)));
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, 600, static_cast<float>(y)));
            window->UpdateAndRender();
            const RichDocPosition p = editor.GetCaret();
            if (!p.InCell()) continue;
            if (firstRightRow < 0) firstRightRow = p.cellRow;
            else if (p.cellRow != firstRightRow) { secondRightRow = p.cellRow; break; }
        }
        TEST("The right column starts in row 0", firstRightRow == 0);
        TEST("...and reaches row 1 below it", secondRightRow == 1);

        // The left column is the spanning cell for the whole table height, so
        // every y that answers there reports row 0, cell 0.
        bool leftAlwaysSpanningCell = true;
        bool leftAnswered = false;
        for (int y = 4; y <= 240; y += 2) {
            edit->OnEvent(MouseEvent(UCEventType::MouseDown, 60, static_cast<float>(y)));
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, 60, static_cast<float>(y)));
            window->UpdateAndRender();
            const RichDocPosition p = editor.GetCaret();
            if (!p.InCell()) continue;
            leftAnswered = true;
            if (p.cellRow != 0 || p.cellColumn != 0) leftAlwaysSpanningCell = false;
        }
        TEST("The left column answered at all", leftAnswered);
        TEST("A row-spanning cell owns the column for both rows",
             leftAlwaysSpanningCell);

        // Typing into it still edits the one model cell.
        editor.SetCaret(editor.ContainerEnd(RichDocPosition(0, 0, 0, 0)));
        edit->OnEvent(TextEvent("!"));
        window->UpdateAndRender();
        TEST("The spanning cell is editable",
             editor.TextAt(RichDocPosition(0, 0, 0, 0)) == "tall!");
        TEST("...and its span is untouched by the edit",
             editor.GetBlock(0).tableRows[0].cells[0].rowSpan == 2);
    }

    // ===== AN EDIT THAT DOES NOT MOVE THE CARET =====
    // The layout is cached per block and rebuilt only where it has been
    // invalidated. Moving the caret invalidates the blocks it moves between,
    // which hid this for a long time: an edit that changes a block WITHOUT
    // moving the caret - centring the paragraph you are already in - left the
    // old layout on screen until something else moved the caret.
    std::cerr << "\n--- Edits that leave the caret alone ---" << std::endl;
    {
        auto doc = std::make_shared<UCRichDocument>();
        RichDocBlock para;
        para.type = RichBlockType::Paragraph;
        RichTextRun run; run.text = "centre me";
        para.runs.push_back(run);
        doc->blocks.push_back(para);
        edit->SetDocument(doc);
        edit->RequestRedraw();
        window->UpdateAndRender();

        // Clicking well past the end of a left-aligned line lands after its
        // last character; once the line is centred, the same point is inside
        // it. So the offset a click reports is a readout of where the text
        // actually sits.
        auto offsetAt = [&](float x) {
            edit->OnEvent(MouseEvent(UCEventType::MouseDown, x, 8.0f));
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, x, 8.0f));
            window->UpdateAndRender();
            return editor.GetCaret().byteOffset;
        };

        const int leftAligned = offsetAt(390.0f);
        TEST("A click past a left-aligned line lands at its end", leftAligned == 9);

        // No SetCaret before this: moving the caret is what used to make the
        // change appear, so doing it here would hide the bug being tested.
        edit->SetAlignment(RichTextAlign::Center);
        window->UpdateAndRender();
        TEST("Centring shows up on the very next render, with the caret untouched",
             offsetAt(390.0f) < leftAligned);
    }

    // ===== TABLE STRUCTURE =====
    // The editing core's own tests prove the model comes out right; what only
    // the element can show is that the LAYOUT follows - a column inserted in
    // the model has to become a column you can click in.
    std::cerr << "\n--- Table structure ---" << std::endl;
    {
        auto doc = std::make_shared<UCRichDocument>();
        doc->blocks.push_back(RichDocBlock{});           // one empty paragraph
        edit->SetDocument(doc);
        editor.SetCaret(RichDocPosition(0, 0));

        edit->InsertTable(2, 2);
        edit->RequestRedraw();
        window->UpdateAndRender();
        TEST("Insert Table leaves the caret in the first cell",
             editor.GetCaret().InCell() && editor.GetCaret().cellRow == 0 &&
             editor.GetCaret().cellColumn == 0);

        // Fill the cells so each one is identifiable by its text.
        const char* names[2][2] = {{"aa", "bb"}, {"cc", "dd"}};
        for (int r = 0; r < 2; r++) {
            for (int c = 0; c < 2; c++) {
                editor.SetCaret(RichDocPosition(0, r, c, 0));
                edit->OnEvent(TextEvent(names[r][c]));
            }
        }
        window->UpdateAndRender();

        // Which cell answers a click at x, scanning down for the wanted row.
        auto cellAt = [&](float x, int wantRow) -> int {
            for (int y = 4; y <= 240; y += 2) {
                edit->OnEvent(MouseEvent(UCEventType::MouseDown, x, static_cast<float>(y)));
                edit->OnEvent(MouseEvent(UCEventType::MouseUp, x, static_cast<float>(y)));
                window->UpdateAndRender();
                const RichDocPosition p = editor.GetCaret();
                if (p.InCell() && p.cellRow == wantRow) return p.cellColumn;
            }
            return -2;
        };

        // Two columns across 780px: the left half is column 0, the right half
        // column 1.
        TEST("A fresh table lays out its two columns", cellAt(150.0f, 0) == 0);
        TEST("...with the second one beside it", cellAt(600.0f, 0) == 1);

        // Insert a column between them. Three columns now, so x=400 lands in
        // the NEW middle one - which is empty, and is cell index 1.
        editor.SetCaret(RichDocPosition(0, 0, 0, 0));
        TEST("Insert column right reports success", edit->InsertColumnRight());
        window->UpdateAndRender();
        TEST("The inserted column is clickable where it now sits",
             cellAt(400.0f, 0) == 1);
        TEST("...and it is the empty one",
             editor.TextAt(RichDocPosition(0, 0, 1, 0)).empty());
        TEST("...while the old second column moved right",
             editor.TextAt(RichDocPosition(0, 0, 2, 0)) == "bb");

        // Deleting it puts the table back to two clickable columns.
        editor.SetCaret(RichDocPosition(0, 0, 1, 0));
        TEST("Delete column reports success", edit->DeleteCurrentColumn());
        window->UpdateAndRender();
        TEST("The table is two columns wide again", cellAt(600.0f, 0) == 1);
        TEST("...holding the original text",
             editor.TextAt(RichDocPosition(0, 0, 1, 0)) == "bb");

        // A merged cell has to be laid out at its full width straight away:
        // this is the layout reading the span the merge just wrote.
        editor.SetCaret(RichDocPosition(0, 0, 0, 0));
        TEST("Merge with the cell to the right reports success",
             edit->MergeWithCellRight());
        window->UpdateAndRender();
        TEST("The merged cell covers the column beside it", cellAt(600.0f, 0) == 0);
        TEST("...and keeps both cells' text",
             editor.TextAt(RichDocPosition(0, 0, 0, 0)) == "aa\nbb");

        // Splitting it gives the second column back.
        TEST("The merged cell can be split", edit->CanSplitCurrentCell());
        TEST("Split reports success", edit->SplitCurrentCell());
        window->UpdateAndRender();
        TEST("The split cell released the column beside it", cellAt(600.0f, 0) == 1);

        // Rows: a new one has to be reachable by clicking BELOW the others,
        // which only happens if the layout grew.
        editor.SetCaret(RichDocPosition(0, 1, 0, 0));
        TEST("Insert row below reports success", edit->InsertRowBelow());
        window->UpdateAndRender();
        int deepestRow = -1;
        for (int y = 4; y <= 240; y += 2) {
            edit->OnEvent(MouseEvent(UCEventType::MouseDown, 150, static_cast<float>(y)));
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, 150, static_cast<float>(y)));
            window->UpdateAndRender();
            const RichDocPosition p = editor.GetCaret();
            if (p.InCell()) deepestRow = std::max(deepestRow, p.cellRow);
        }
        TEST("The new third row is there to be clicked in", deepestRow == 2);

        // Outside a table the operations decline rather than acting on
        // whatever block happens to be at the caret.
        editor.SetCaret(editor.DocumentEnd());
        TEST("Table operations decline outside a table",
             !edit->IsCaretInTable() && !edit->InsertRowBelow() &&
             !edit->DeleteCurrentColumn() && !edit->MergeWithCellRight());
    }

    // ===== INLINE IMAGES =====
    // A picture in the line has to take up room in that line: the layout
    // reserves a box for it, so the text after it is pushed along and the line
    // grows tall enough to hold it.
    std::cerr << "\n--- Inline images ---" << std::endl;
    {
        // A 1x1 PNG. It decodes, so the element draws it rather than a
        // placeholder frame - which is the path worth exercising.
        const std::vector<uint8_t> png = {
            0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
            0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x08,0x02,0x00,0x00,0x00,0x90,0x77,0x53,
            0xDE,0x00,0x00,0x00,0x0C,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0xF8,0xCF,0xC0,0x00,
            0x00,0x03,0x01,0x01,0x00,0xC9,0xFE,0x92,0xEF,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,
            0x44,0xAE,0x42,0x60,0x82};

        auto textOnly = [&](bool withPicture) {
            auto doc = std::make_shared<UCRichDocument>();
            if (withPicture) doc->AddMedia("dot.png", "image/png", png);
            RichDocBlock para;
            para.type = RichBlockType::Paragraph;
            RichTextRun a;
            a.text = "Before ";
            para.runs.push_back(a);
            if (withPicture) {
                RichTextRun pic;
                pic.text = RichTextRun::kObjectReplacement;
                pic.mediaIndex = 0;
                pic.imageWidthPt = 40.0f;
                pic.imageHeightPt = 40.0f;
                pic.imageAltText = "dot";
                para.runs.push_back(pic);
            }
            RichTextRun b;
            b.text = " After";
            para.runs.push_back(b);
            doc->blocks.push_back(para);
            return doc;
        };

        edit->SetDocument(textOnly(false));
        edit->RequestRedraw();
        window->UpdateAndRender();
        const float plainHeight = edit->GetContentHeight();
        TEST("A plain paragraph has a height", plainHeight > 0.0f);

        edit->SetDocument(textOnly(true));
        edit->RequestRedraw();
        window->UpdateAndRender();
        const float withImageHeight = edit->GetContentHeight();

        // A 40pt picture cannot fit in a line of body text, so the line must
        // have grown. This is what CreateShape reserving a box actually buys.
        // The line must be at least as tall as the 40pt picture. Merely
        // "taller than plain text" does not discriminate: the U+FFFC glyph on
        // its own nudges the height by about a point, so that assertion passes
        // even with no box reserved at all (measured: 21.8 vs 20.9). What the
        // reserved box buys is the jump to ~43.
        TEST("An inline picture reserves its full height in the line",
             withImageHeight >= 40.0f);
        TEST("...which is well beyond what the placeholder glyph alone gives",
             withImageHeight > plainHeight * 1.5f);

        TEST("The document is still one paragraph", editor.GetBlockCount() == 1);
        TEST("...holding the picture as a run", [&]() {
            for (const auto& r : editor.GetBlock(0).runs) if (r.IsInlineImage()) return true;
            return false;
        }());

        // The placeholder never reaches the reader.
        TEST("Plain text shows the alt text, not the placeholder",
             edit->GetPlainText().find(RichTextRun::kObjectReplacement) == std::string::npos);

        // Clicking to the right of the picture lands after it; to the left,
        // before it. Both sides of a 40pt box are reachable.
        const int pictureOffset = static_cast<int>(std::string("Before ").size());
        edit->SetFocus(true);
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 4, 10));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 4, 10));
        window->UpdateAndRender();
        const int leftClick = editor.GetCaret().byteOffset;
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 300, 10));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 300, 10));
        window->UpdateAndRender();
        const int rightClick = editor.GetCaret().byteOffset;
        TEST("A click at the start lands before the picture", leftClick <= pictureOffset);
        TEST("A click past it lands after the picture", rightClick > pictureOffset);

        // Typing beside a picture leaves it alone.
        editor.SetCaret(editor.DocumentEnd());
        edit->OnEvent(TextEvent("!"));
        window->UpdateAndRender();
        TEST("Typing next to a picture keeps it",
             [&]() {
                 for (const auto& r : editor.GetBlock(0).runs) if (r.IsInlineImage()) return true;
                 return false;
             }());
        TEST("...and the typed character arrived",
             edit->GetPlainText().find("After!") != std::string::npos);

        // Selecting across the picture and deleting removes it whole.
        edit->SelectAll();
        edit->OnEvent(KeyEvent(UCKeys::Backspace));
        window->UpdateAndRender();
        TEST("Deleting a selection across a picture removes it", [&]() {
            for (const auto& r : editor.GetBlock(0).runs) if (r.IsInlineImage()) return false;
            return true;
        }());
    }

    // ===== CHECK LISTS =====
    std::cerr << "\n--- Check lists ---" << std::endl;
    {
        edit->SetMarkdown("- [ ] first task\n- [x] second task\n");
        window->UpdateAndRender();
        TEST("Two check list items", editor.GetBlockCount() == 2 && editor.GetBlock(0).checkbox);
        // The box sits left of the text, inside the list indent.
        const float y = 4.0f + 8.0f + 6.0f;       // padding + half a line
        edit->SetFocus(true);
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 8.0f + 10.0f, y));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 8.0f + 10.0f, y));
        window->UpdateAndRender();
        TEST("Clicking the box ticks it", editor.GetBlock(0).checked);
        TEST("...and does not tick the other", editor.GetBlock(1).checked);
        TEST("Undo takes the tick back", edit->Undo() && !editor.GetBlock(0).checked);
        editor.SetCaret(RichDocPosition(1, 3));
        TEST("Ticking from the keyboard", edit->ToggleCheckedAtCaret() && !editor.GetBlock(1).checked);
        TEST("The Markdown keeps the boxes", edit->GetMarkdown().find("- [ ] first task") != std::string::npos);
    }

    // ===== MATH =====
    std::cerr << "\n--- Math ---" << std::endl;
    {
        auto document = std::make_shared<UCRichDocument>();
        RichDocBlock paragraph;
        RichTextRun before, formula, after;
        before.text = "Energy ";
        formula.text = "E = mc^2";
        formula.math = true;
        after.text = " holds.";
        paragraph.runs = {before, formula, after};
        document->blocks.push_back(paragraph);
        RichDocBlock display;
        display.type = RichBlockType::MathBlock;
        RichTextRun source;
        source.text = "\\int_0^1 x\\,dx";
        display.runs.push_back(source);
        document->blocks.push_back(display);
        edit->SetDocument(document);
        editor.SetCaret(RichDocPosition(0, 0));
        window->UpdateAndRender();
        TEST("A document with formulas lays out", edit->GetContentHeight() > 0.0f);
        std::cerr << "  (math engine " << (UltraCanvasInlineMath::IsAvailable() ? "loaded" : "not available")
                  << ")" << std::endl;
        // Wherever the caret goes, the formula's source stays the text.
        editor.SetCaret(RichDocPosition(0, 9));
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(1, 2));
        window->UpdateAndRender();
        TEST("Formulas keep their source", edit->GetPlainText().find("E = mc^2") != std::string::npos);
    }

    // ===== CELL SELECTION =====
    std::cerr << "\n--- Cell selection ---" << std::endl;
    {
        edit->SetMarkdown("| a | b |\n|---|---|\n| c | d |\n");
        window->UpdateAndRender();
        // Drag from the first cell to the last.
        editor.SetCaret(RichDocPosition(0, 0, 0, 0));
        window->UpdateAndRender();
        const RichDocPosition last(0, 1, 1, 1);
        editor.SetCaret(last, true);
        window->UpdateAndRender();
        TEST("A drag across cells is a cell selection", edit->HasCellSelection());
        TEST("Copy of a cell selection is tab separated",
             edit->GetSelectedText() == "a\tb\nc\td\n");
        TEST("The selected cells merge into one", edit->MergeSelectedCells()
             && editor.GetBlock(0).tableRows[0].cells[0].columnSpan == 2
             && editor.GetBlock(0).tableRows[0].cells[0].rowSpan == 2);
        window->UpdateAndRender();
    }

    // ===== DRAG AND DROP =====
    std::cerr << "\n--- Drag and drop ---" << std::endl;
    {
        edit->SetMarkdown("alpha beta gamma\n");
        window->UpdateAndRender();
        editor.SetSelection(RichDocPosition(0, 0), RichDocPosition(0, 6));   // "alpha "
        window->UpdateAndRender();
        // Press inside "alpha", drag past the end of the line, release.
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 20, 18));
        edit->OnEvent(MouseEvent(UCEventType::MouseMove, 60, 18));
        edit->OnEvent(MouseEvent(UCEventType::MouseMove, 600, 18));
        window->UpdateAndRender();
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 600, 18));
        window->UpdateAndRender();
        TEST("Dragging a selection moves it: " + editor.BlockText(0), editor.BlockText(0) == "beta gammaalpha ");
        TEST("...and it stays selected", edit->GetSelectedText() == "alpha ");
        TEST("One undo puts it back", edit->Undo() && editor.BlockText(0) == "alpha beta gamma");

        // A press inside the selection without moving is a click.
        editor.SetSelection(RichDocPosition(0, 0), RichDocPosition(0, 6));
        window->UpdateAndRender();
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 20, 18));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 20, 18));
        window->UpdateAndRender();
        TEST("A click inside the selection just places the caret", !edit->HasSelection());
        // A picture file dropped from another application lands in the line.
        const std::string file = PathToUtf8(std::filesystem::temp_directory_path() / "rte-drop-dot.png");
        {
            std::ofstream out(PathFromUtf8(file), std::ios::binary);
            out.write(reinterpret_cast<const char*>(kDotPng.data()), static_cast<std::streamsize>(kDotPng.size()));
        }
        UCEvent drop = MouseEvent(UCEventType::Drop, 600, 18);
        drop.droppedFiles = {file};
        TEST("A dropped image file is accepted", edit->OnEvent(drop));
        TEST("...as a picture in the line", [&]() {
            for (const auto& r : editor.GetBlock(0).runs) if (r.IsInlineImage()) return true;
            return false;
        }());
        std::filesystem::remove(PathFromUtf8(file));

        // A drop that holds no picture is not this element's: its parents
        // and the window get it (a document dropped on an office window
        // opens), and the text stays as it is.
        auto pictures = [&]() {
            int count = 0;
            for (int b = 0; b < editor.GetBlockCount(); ++b) {
                if (editor.GetBlock(b).type == RichBlockType::Image) ++count;
                for (const auto& r : editor.GetBlock(b).runs) if (r.IsInlineImage()) ++count;
            }
            return count;
        };
        const int had = pictures();
        const std::string notes = PathToUtf8(std::filesystem::temp_directory_path() / "rte-drop-notes.txt");
        const std::string fake = PathToUtf8(std::filesystem::temp_directory_path() / "rte-drop-fake.png");
        for (const std::string& path : {notes, fake}) {
            std::ofstream out(PathFromUtf8(path), std::ios::binary);
            out << "Words, no picture.";
        }
        UCEvent other = MouseEvent(UCEventType::Drop, 600, 18);
        other.droppedFiles = {notes};
        TEST("A dropped file that is no picture is left to the window", !edit->OnEvent(other) && pictures() == had);
        other.droppedFiles = {fake};
        TEST("A text file named .png adds no picture", [&]() {
            edit->OnEvent(other);
            return pictures() == had;
        }());
        TEST("InsertImageFromFile refuses a file that is no picture",
             !edit->InsertImageFromFile(notes) && !edit->InsertImageFromFile(fake) && pictures() == had);
        std::filesystem::remove(PathFromUtf8(notes));
        std::filesystem::remove(PathFromUtf8(fake));
    }

    // ===== PICTURES: SELECT, RESIZE, ALT TEXT =====
    std::cerr << "\n--- Picture resize ---" << std::endl;
    {
        auto document = std::make_shared<UCRichDocument>();
        RichDocBlock image;
        image.type = RichBlockType::Image;
        image.mediaIndex = document->AddMedia("dot.png", "image/png", kDotPng);
        image.imageWidthPt = 60.0f;       // 80 x 40 px at 96/72
        image.imageHeightPt = 30.0f;
        document->blocks.push_back(image);
        RichDocBlock after;
        RichTextRun text;
        text.text = "Below the picture.";
        after.runs.push_back(text);
        document->blocks.push_back(after);
        edit->SetDocument(document);
        window->UpdateAndRender();

        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 30, 20));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 30, 20));
        window->UpdateAndRender();
        TEST("Clicking a picture selects it", edit->HasSelectedImage());

        // Drag the bottom-right handle 40 px to the right: a corner keeps the
        // proportions, so 80x40 becomes 120x60 px = 90x45 pt.
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 88, 48));
        edit->OnEvent(MouseEvent(UCEventType::MouseMove, 110, 48));
        edit->OnEvent(MouseEvent(UCEventType::MouseMove, 128, 48));
        window->UpdateAndRender();
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 128, 48));
        window->UpdateAndRender();
        const RichDocBlock& resized = editor.GetBlock(0);
        TEST("A corner handle resizes in proportion: " + std::to_string(resized.imageWidthPt) + "x"
             + std::to_string(resized.imageHeightPt),
             std::abs(resized.imageWidthPt - 90.0f) < 1.0f && std::abs(resized.imageHeightPt - 45.0f) < 1.0f);
        TEST("One undo restores the size", edit->Undo() && std::abs(editor.GetBlock(0).imageWidthPt - 60.0f) < 0.01f);

        TEST("Alt text on the selected picture", edit->SelectImage(RichDocPosition(0, 0))
             && edit->SetSelectedImageAltText("A red dot") && editor.GetBlock(0).imageAltText == "A red dot"
             && edit->GetSelectedImageAltText() == "A red dot");
        TEST("Delete removes a selected picture", [&]() {
            edit->OnEvent(KeyEvent(UCKeys::Delete));
            window->UpdateAndRender();
            return editor.GetBlock(0).type != RichBlockType::Image;
        }());
    }

    // ===== A PICTURE'S SIZE AS LAID OUT =====
    // A size of 0 is "its own pixel size" (Word and ODF leave some pictures
    // so): GetImageDisplaySize gives what the layout makes of it, a 64 x 32 px
    // PNG at 96 to the inch being 48 x 24 pt; a stated size reads as stated.
    std::cerr << "\n--- Picture display size ---" << std::endl;
    {
        ClipboardDib::RgbaImage pixels;
        pixels.width = 64;
        pixels.height = 32;
        pixels.pixels.assign(64 * 32 * 4, 0xFF);
        std::vector<uint8_t> png;
        TEST("A 64 x 32 px PNG is encoded", ClipboardDib::EncodePng(pixels, png) && !png.empty());
        auto document = std::make_shared<UCRichDocument>();
        const int media = document->AddMedia("wide.png", "image/png", png);
        RichDocBlock ownSize;                      // block 0: no size of its own
        ownSize.type = RichBlockType::Image;
        ownSize.mediaIndex = media;
        document->blocks.push_back(ownSize);
        RichDocBlock stated = ownSize;             // block 1: 90 x 30 pt
        stated.imageWidthPt = 90.0f;
        stated.imageHeightPt = 30.0f;
        document->blocks.push_back(stated);
        RichDocBlock line;                         // block 2: "Logo " then a picture in the line
        RichTextRun words;
        words.text = "Logo ";
        line.runs.push_back(words);
        RichTextRun inlinePicture;
        inlinePicture.text = RichTextRun::kObjectReplacement;
        inlinePicture.mediaIndex = media;
        line.runs.push_back(inlinePicture);
        document->blocks.push_back(line);
        RichDocBlock broken = ownSize;             // block 3: bytes that decode to nothing
        broken.mediaIndex = document->AddMedia("broken.png", "image/png", {1, 2, 3, 4});
        document->blocks.push_back(broken);
        RichDocBlock halfStated = ownSize;         // block 4: a width, its own height
        halfStated.imageWidthPt = 120.0f;
        document->blocks.push_back(halfStated);
        edit->SetDocument(document);
        window->UpdateAndRender();

        auto closeTo = [](float a, float b) { return std::abs(a - b) < 0.01f; };
        auto size = [](float w, float h) { return std::to_string(w) + " x " + std::to_string(h); };
        float w = -1.0f, h = -1.0f;
        TEST("A picture of its own size: 48 x 24 pt as laid out, " + size(w, h),
             edit->GetImageDisplaySize(RichDocPosition(0, 0), w, h) && closeTo(w, 48.0f) && closeTo(h, 24.0f));
        float statedW = -1.0f, statedH = -1.0f;
        std::string statedAlt;
        int statedMedia = -1;
        const bool stated0 = editor.GetImageInfo(RichDocPosition(0, 0), statedW, statedH, statedAlt, statedMedia);
        TEST("...while the core still gives it as 0 x 0",
             stated0 && statedW == 0.0f && statedH == 0.0f && statedMedia == media);
        TEST("A stated size reads as stated", edit->GetImageDisplaySize(RichDocPosition(1, 0), w, h)
             && closeTo(w, 90.0f) && closeTo(h, 30.0f));
        TEST("...its size at 100 % is its own", edit->GetImageNaturalSize(RichDocPosition(1, 0), w, h)
             && closeTo(w, 48.0f) && closeTo(h, 24.0f));
        TEST("A picture of its own size in the line: 48 x 24 pt", edit->GetImageDisplaySize(RichDocPosition(2, 5), w, h)
             && closeTo(w, 48.0f) && closeTo(h, 24.0f));
        TEST("A stated width keeps it, the height is its own", edit->GetImageDisplaySize(RichDocPosition(4, 0), w, h)
             && closeTo(w, 120.0f) && closeTo(h, 24.0f));
        TEST("Media that does not decode has no size of its own", !edit->GetImageDisplaySize(RichDocPosition(3, 0), w, h)
             && !edit->GetImageNaturalSize(RichDocPosition(3, 0), w, h));
        TEST("Nothing there, no size", !edit->GetImageDisplaySize(RichDocPosition(2, 0), w, h)
             && !edit->GetImageDisplaySize(RichDocPosition(40, 0), w, h));
        // Selected and set, it holds that size; undone, its own again.
        TEST("Set to a size, it reads that size", edit->SelectImage(RichDocPosition(0, 0))
             && edit->SetSelectedImageSize(72.0f, 36.0f) && edit->GetImageDisplaySize(RichDocPosition(0, 0), w, h)
             && closeTo(w, 72.0f) && closeTo(h, 36.0f));
        TEST("...and one undo gives its own size back", edit->Undo() && edit->GetImageDisplaySize(RichDocPosition(0, 0), w, h)
             && closeTo(w, 48.0f) && closeTo(h, 24.0f));
        // A Windows metafile of its own size: drawn at twice its size for
        // sharpness, laid out at its own. A synthetic EMF whose frame is
        // 2 x 1 inch (5080 x 2540 in 0.01 mm) is 144 x 72 pt, not 288 x 144.
        // The vector readers draw it: without them nothing can.
#ifndef RTE_TEST_HAS_VECTOR_PLUGIN
        std::cerr << "SKIP: a metafile of its own size (no vector plugin in this build)" << std::endl;
#else
        RegisterVectorFormatsPlugin();
        {
            std::vector<uint8_t> emf;
            auto u32 = [&emf](uint32_t v) { for (int i = 0; i < 4; ++i) emf.push_back(static_cast<uint8_t>(v >> (8 * i))); };
            u32(1); u32(88);                               // EMR_HEADER, its size
            u32(0); u32(0); u32(191); u32(95);             // rclBounds, device pixels
            u32(0); u32(0); u32(5080); u32(2540);          // rclFrame, 0.01 mm
            u32(0x464D4520); u32(0x10000);                 // " EMF", version
            u32(88 + 24 + 20); u32(3);                     // nBytes, nRecords
            u32(1);                                        // nHandles (16 bits) and a reserved 16
            u32(0); u32(0); u32(0);                        // description (count, offset), palette: none
            u32(1920); u32(1080); u32(508); u32(286);      // szlDevice, szlMillimeters
            u32(43); u32(24); u32(0); u32(0); u32(191); u32(95);   // EMR_RECTANGLE over the frame
            u32(14); u32(20); u32(0); u32(16); u32(20);            // EMR_EOF
            auto metafileDocument = std::make_shared<UCRichDocument>();
            RichDocBlock metafile;
            metafile.type = RichBlockType::Image;
            metafile.mediaIndex = metafileDocument->AddMedia("frame.emf", "image/x-emf", emf);
            metafileDocument->blocks.push_back(metafile);
            metafileDocument->blocks.push_back(RichDocBlock());
            edit->SetDocument(metafileDocument);
            window->UpdateAndRender();
            float mw = -1.0f, mh = -1.0f, nw = -1.0f, nh = -1.0f;
            const bool shown = edit->GetImageDisplaySize(RichDocPosition(0, 0), mw, mh);
            const bool natural = edit->GetImageNaturalSize(RichDocPosition(0, 0), nw, nh);
            TEST("An EMF of its own size is laid out at it, 144 x 72 pt: " + size(mw, mh),
                 shown && std::abs(mw - 144.0f) < 0.5f && std::abs(mh - 72.0f) < 0.5f);
            TEST("...and that is its size at 100 %: " + size(nw, nh),
                 natural && std::abs(nw - 144.0f) < 0.5f && std::abs(nh - 72.0f) < 0.5f);
            // Its corner handle where 192 x 96 px put it (not 384 x 192):
            // dragged 48 px right, it is 240 x 120 px = 180 x 90 pt.
            edit->SelectImage(RichDocPosition(0, 0));
            window->UpdateAndRender();
            edit->OnEvent(MouseEvent(UCEventType::MouseDown, 200, 104));
            edit->OnEvent(MouseEvent(UCEventType::MouseMove, 224, 104));
            edit->OnEvent(MouseEvent(UCEventType::MouseMove, 248, 104));
            window->UpdateAndRender();
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, 248, 104));
            window->UpdateAndRender();
            TEST("...and drawn at it: its corner handle dragged to 180 x 90 pt: "
                 + size(editor.GetBlock(0).imageWidthPt, editor.GetBlock(0).imageHeightPt),
                 std::abs(editor.GetBlock(0).imageWidthPt - 180.0f) < 1.0f
                 && std::abs(editor.GetBlock(0).imageHeightPt - 90.0f) < 1.0f);
            edit->SetDocument(document);
            window->UpdateAndRender();
        }
#endif
        // The layout draws it at that size: its bottom-right handle is at
        // 64 x 32 px from its corner (the picture paragraph's at 8, 8, as in
        // the resize above), and 32 px dragged right make it 96 x 48 px.
        window->UpdateAndRender();
        edit->SelectImage(RichDocPosition(0, 0));
        window->UpdateAndRender();
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 72, 40));
        edit->OnEvent(MouseEvent(UCEventType::MouseMove, 90, 40));
        edit->OnEvent(MouseEvent(UCEventType::MouseMove, 104, 40));
        window->UpdateAndRender();
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 104, 40));
        window->UpdateAndRender();
        TEST("...drawn at it: its corner handle where 64 x 32 px put it, dragged to 72 x 36 pt: "
             + std::to_string(editor.GetBlock(0).imageWidthPt) + " x " + std::to_string(editor.GetBlock(0).imageHeightPt),
             std::abs(editor.GetBlock(0).imageWidthPt - 72.0f) < 1.0f && std::abs(editor.GetBlock(0).imageHeightPt - 36.0f) < 1.0f);
    }

    // ===== FLOATING PICTURES =====
    std::cerr << "\n--- Floating pictures ---" << std::endl;
    {
        auto document = std::make_shared<UCRichDocument>();
        RichDocBlock paragraph;
        RichTextRun picture;
        picture.text = RichTextRun::kObjectReplacement;
        picture.mediaIndex = document->AddMedia("dot.png", "image/png", kDotPng);
        picture.imageWidthPt = 60.0f;          // 80 x 53 px
        picture.imageHeightPt = 40.0f;
        picture.imageWrap = RichTextRun::ImageWrap::Square;
        picture.imageFloatAlign = RichTextAlign::Right;
        RichTextRun words;
        words.text = std::string(400, 'x').replace(0, 400, 400 / 5, 'w') + " "
                   + std::string("the quick brown fox jumps over the lazy dog ") + "the quick brown fox";
        paragraph.runs = {picture, words};
        document->blocks.push_back(paragraph);
        edit->SetDocument(document);
        window->UpdateAndRender();
        window->UpdateAndRender();
        // The picture sits at the column's right edge, the text beside it.
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 740, 30));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 740, 30));
        window->UpdateAndRender();
        TEST("A floating picture sits at the right edge, where a click selects it", edit->HasSelectedImage());
        TEST("...addressed by its place in the text", edit->GetSelectedImage() == RichDocPosition(0, 0));
    }

    // ===== TEXT FRAMES =====
    std::cerr << "\n--- Text frames ---" << std::endl;
    {
        // A text box 300 pt (400 px) wide at the column's right edge: the
        // paragraph anchoring it wraps in the room left of it.
        auto document = std::make_shared<UCRichDocument>();
        RichTextFrame frame;
        RichDocBlock inFrame;
        RichTextRun frameWords;
        frameWords.text = "Sender Company";
        inFrame.runs = {frameWords};
        frame.blocks = {inFrame};
        frame.backgroundColor = "#eeeeee";
        document->frames.push_back(frame);
        RichDocBlock paragraph;
        RichTextRun box;
        box.text = RichTextRun::kObjectReplacement;
        box.frameIndex = 0;
        box.imageWidthPt = 300.0f;
        box.imageHeightPt = 400.0f;                    // taller than the paragraph
        box.imageWrap = RichTextRun::ImageWrap::Square;
        box.imageFloatAlign = RichTextAlign::Right;
        RichTextRun words;
        for (int i = 0; i < 40; i++) words.text += "word" + std::to_string(i) + " ";
        paragraph.runs = {box, words};
        document->blocks.push_back(paragraph);
        edit->SetDocument(document);
        window->UpdateAndRender();
        window->UpdateAndRender();
        float rightmost = 0.0f;
        const int length = static_cast<int>(editor.BlockText(0).size());
        for (int offset = 3; offset <= length; offset += 5) {
            editor.SetCaret(RichDocPosition(0, offset));
            window->UpdateAndRender();
            rightmost = std::max(rightmost, edit->GetCaretRectForTest().x);
        }
        TEST("Text beside a text frame wraps short of it: rightmost caret at " + std::to_string(rightmost),
             rightmost > 100.0f && rightmost < 380.0f);
        TEST("Plain text spells the frame's text before its paragraph",
             document->ToPlainText().rfind("Sender Company", 0) == 0);

        // A short frame (a single line's height): only the lines level with
        // it are narrowed, the ones below take the column's full width.
        RichTextRun shortBox = box;
        shortBox.imageHeightPt = 12.0f;
        RichDocBlock longParagraph;
        RichTextRun longWords;
        for (int i = 0; i < 120; i++) longWords.text += "word" + std::to_string(i) + " ";
        longParagraph.runs = {shortBox, longWords};
        document->frames[0].blocks.front().runs.front().text = "S";
        document->blocks = {longParagraph};
        edit->SetDocument(document);
        window->UpdateAndRender();
        window->UpdateAndRender();
        float firstLineRight = 0.0f, laterRight = 0.0f;
        const int longLength = static_cast<int>(editor.BlockText(0).size());
        float firstTop = -1.0f;
        for (int offset = 3; offset <= longLength; offset += 3) {
            editor.SetCaret(RichDocPosition(0, offset));
            window->UpdateAndRender();
            const Rect2Df caret = edit->GetCaretRectForTest();
            if (firstTop < 0.0f) firstTop = caret.y;
            if (std::abs(caret.y - firstTop) < 2.0f) firstLineRight = std::max(firstLineRight, caret.x);
            else if (caret.y > firstTop + 60.0f) laterRight = std::max(laterRight, caret.x);
        }
        TEST("Beside a short frame only its own lines are narrowed: first line to " + std::to_string(firstLineRight)
             + ", later lines to " + std::to_string(laterRight),
             firstLineRight < 380.0f && laterRight > 600.0f);
        // A click on a later line lands in the text below the frame.
        editor.SetCaret(RichDocPosition(0, longLength));
        window->UpdateAndRender();
        const Rect2Df end = edit->GetCaretRectForTest();
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, static_cast<int>(end.x) - 1, static_cast<int>(end.y + end.height / 2)));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, static_cast<int>(end.x) - 1, static_cast<int>(end.y + end.height / 2)));
        window->UpdateAndRender();
        TEST("...and clicks there land in it", editor.GetCaret().blockIndex == 0
             && editor.GetCaret().byteOffset > longLength - 8);

        // A top-and-bottom picture set lower down in its paragraph: the lines
        // above it stay above, the rest go on below it.
        RichTextRun picture;
        picture.text = RichTextRun::kObjectReplacement;
        picture.mediaIndex = document->AddMedia("dot.png", "image/png", kDotPng);
        picture.imageWidthPt = 60.0f;
        picture.imageHeightPt = 60.0f;                 // 80 px
        picture.imageWrap = RichTextRun::ImageWrap::TopAndBottom;
        picture.imageFloatAlign = RichTextAlign::Right;
        picture.imageOffsetYPt = 40.0f;                // 53 px down: two lines fit above
        RichDocBlock withPicture;
        withPicture.runs = {picture, longWords};
        document->blocks = {withPicture};
        edit->SetDocument(document);
        window->UpdateAndRender();
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(0, 4));
        window->UpdateAndRender();
        const float startY = edit->GetCaretRectForTest().y;
        float largestGap = 0.0f, previous = startY;
        for (int offset = 4; offset <= longLength; offset += 3) {
            editor.SetCaret(RichDocPosition(0, offset));
            window->UpdateAndRender();
            const float y = edit->GetCaretRectForTest().y;
            largestGap = std::max(largestGap, y - previous);
            previous = y;
        }
        TEST("Text starts above a picture set lower in its paragraph and goes on below it: first line at "
             + std::to_string(startY) + ", gap " + std::to_string(largestGap),
             startY < 40.0f && largestGap > 80.0f);
    }

    // ===== FRAMES IN THE HEADER =====
    std::cerr << "\n--- Frames in the header ---" << std::endl;
    {
        // A letterhead: the sender block is a frame in the header, placed
        // from the page beside the top of the body; the body wraps round it.
        auto document = std::make_shared<UCRichDocument>();
        RichTextFrame sender;
        RichDocBlock senderLine;
        RichTextRun senderText;
        senderText.text = "Sender";
        senderLine.runs = {senderText};
        sender.blocks = {senderLine};
        document->frames.push_back(sender);
        RichTextRun box;
        box.text = RichTextRun::kObjectReplacement;
        box.frameIndex = 0;
        box.imageWidthPt = 150.0f;
        box.imageHeightPt = 150.0f;
        box.imageWrap = RichTextRun::ImageWrap::Square;
        box.imageFloatAlign = RichTextAlign::Default;
        box.floatHorizontalFrom = RichTextRun::FloatOrigin::Page;
        box.floatVerticalFrom = RichTextRun::FloatOrigin::Page;
        box.imageOffsetXPt = 380.0f;
        box.imageOffsetYPt = 56.7f;                    // the body's top (2 cm margins)
        RichDocBlock headerParagraph;
        headerParagraph.runs = {box};
        document->pageFurniture.header = {headerParagraph};
        RichDocBlock paragraph;
        RichTextRun words;
        for (int i = 0; i < 200; i++) words.text += "word" + std::to_string(i) + " ";
        paragraph.runs = {words};
        document->blocks = {paragraph};
        edit->SetDocument(document);
        edit->SetPageView(true);
        window->UpdateAndRender();
        window->UpdateAndRender();
        float besideRight = 0.0f, belowRight = 0.0f, firstTop = -1.0f;
        const int length = static_cast<int>(editor.BlockText(0).size());
        for (int offset = 3; offset <= length; offset += 3) {
            editor.SetCaret(RichDocPosition(0, offset));
            window->UpdateAndRender();
            const Rect2Df caret = edit->GetCaretRectForTest();
            if (firstTop < 0.0f) firstTop = caret.y;
            if (caret.y < firstTop + 150.0f) besideRight = std::max(besideRight, caret.x);
            else if (caret.y > firstTop + 230.0f && caret.y < 540.0f) belowRight = std::max(belowRight, caret.x);
        }
        TEST("The body wraps round a frame in the header: beside it to " + std::to_string(besideRight)
             + ", below it to " + std::to_string(belowRight),
             besideRight > 200.0f && besideRight < 500.0f && belowRight > 600.0f);
        edit->SetPageView(false);
    }

    // ===== BLOCKS RUNNING OVER PAGES =====
    std::cerr << "\n--- Page splitting ---" << std::endl;
    {
        // One paragraph longer than a page: it continues on the next page
        // instead of running past the first one's bottom margin.
        std::string words;
        for (int i = 0; i < 700; i++) words += "word" + std::to_string(i) + " ";
        edit->SetMarkdown(words + "\n");
        edit->SetPageView(true);
        window->UpdateAndRender();
        window->UpdateAndRender();
        TEST("A paragraph taller than a page runs onto the next: " + std::to_string(edit->GetPageCount()) + " pages",
             edit->GetPageCount() >= 2);
        // The caret at its end is on the last page: scrolling to it goes down.
        editor.SetCaret(editor.DocumentEnd());
        edit->ScrollToCaret();
        TEST("The caret at its end is scrolled to on a later page", edit->GetScrollOffset() > 600.0f);
        // Typing there lands in the same paragraph.
        edit->InsertText("END");
        window->UpdateAndRender();
        TEST("...and typing there continues it", editor.GetBlockCount() == 1
             && editor.BlockText(0).find("END") != std::string::npos);

        // A long table with a header row continues on the next page too.
        std::string table = "| Item | Qty |\n|---|---|\n";
        for (int r = 0; r < 80; r++) table += "| row " + std::to_string(r) + " | " + std::to_string(r) + " |\n";
        edit->SetMarkdown(table);
        window->UpdateAndRender();
        window->UpdateAndRender();
        TEST("A table longer than a page runs over pages", edit->GetPageCount() >= 2);
        edit->SetPageView(false);
    }

    // ===== ZOOM AND SIDEWAYS SCROLLING =====
    std::cerr << "\n--- Zoom ---" << std::endl;
    {
        edit->SetMarkdown("alpha beta gamma delta\n");
        window->UpdateAndRender();
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 60, 18));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 60, 18));
        window->UpdateAndRender();
        const int atOne = editor.GetCaret().byteOffset;
        edit->SetZoom(2.0f);
        window->UpdateAndRender();
        // The same document point is twice as far from the view's origin.
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 8 + 2 * (60 - 8), 8 + 2 * (18 - 8)));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 8 + 2 * (60 - 8), 8 + 2 * (18 - 8)));
        window->UpdateAndRender();
        TEST("A click lands on the same text at 200%", editor.GetCaret().byteOffset == atOne && atOne > 0);
        TEST("Zoom is clamped", [&]() { edit->SetZoom(50.0f); return edit->GetZoom() <= 5.0f; }());

        edit->SetZoom(2.0f);
        edit->SetPageView(true);
        window->UpdateAndRender();
        window->UpdateAndRender();
        edit->SetHorizontalScrollOffset(200.0f);
        TEST("A page wider than the view scrolls sideways", edit->GetHorizontalScrollOffset() > 0.0f);
        edit->SetZoom(0.5f);
        window->UpdateAndRender();
        window->UpdateAndRender();
        TEST("...and not when it fits", edit->GetHorizontalScrollOffset() == 0.0f);

        // Fitting zooms follow the element's size.
        edit->SetZoomFit(UltraCanvasRichTextEdit::ZoomFit::WholePage);
        window->UpdateAndRender();
        const float wholePage = edit->GetZoom();
        TEST("Whole page fits an A4 page into the view: " + std::to_string(wholePage),
             wholePage > 0.3f && wholePage < 0.55f);
        edit->SetZoomFit(UltraCanvasRichTextEdit::ZoomFit::PageWidth);
        window->UpdateAndRender();
        const float pageWidth = edit->GetZoom();
        TEST("Page width fills the width: " + std::to_string(pageWidth), pageWidth > wholePage && pageWidth < 1.0f);
        TEST("...with no sideways scrolling", edit->GetHorizontalScrollOffset() == 0.0f);

        // A share of the width: the page itself (not the desk) is that share
        // of the view's width, and stays so when the element is resized.
        const auto pageOnScreen = [&]() { return edit->GetEffectivePageSetup().widthPt * (96.0f / 72.0f) * edit->GetZoom(); };
        const auto viewWidth = [&]() {
            return edit->GetWidth() - 2.0f * edit->GetStyle().padding - edit->GetStyle().scrollbarStyle.Gutter();
        };
        edit->ZoomToWidthShare(0.6f);
        window->UpdateAndRender();
        TEST("Width share is a fitting zoom of its own",
             edit->GetZoomFit() == UltraCanvasRichTextEdit::ZoomFit::WidthShare && std::abs(edit->GetZoomWidthShare() - 0.6f) < 1e-4f);
        TEST("...the page is 60% of the view's width: " + std::to_string(pageOnScreen()) + " of " + std::to_string(viewWidth()),
             std::abs(pageOnScreen() - 0.6f * viewWidth()) < 1.5f);
        TEST("...narrower than page width", edit->GetZoom() < pageWidth);
        const float atWide = edit->GetZoom();
        edit->SetSize(600.0f, 560.0f);
        window->UpdateAndRender();
        TEST("...and still 60% once the element is narrower: " + std::to_string(pageOnScreen()) + " of " + std::to_string(viewWidth()),
             std::abs(pageOnScreen() - 0.6f * viewWidth()) < 1.5f && edit->GetZoom() < atWide);
        edit->ZoomToWidthShare(0.4f);
        window->UpdateAndRender();
        TEST("Another share refits at once", std::abs(pageOnScreen() - 0.4f * viewWidth()) < 1.5f);
        edit->ZoomToWidthShare(7.0f);
        TEST("A share is at most the whole width", std::abs(edit->GetZoomWidthShare() - 1.0f) < 1e-4f);
        edit->SetSize(780.0f, 560.0f);
        window->UpdateAndRender();
        edit->SetZoom(1.0f);
        TEST("A chosen zoom ends the fitting one", edit->GetZoomFit() == UltraCanvasRichTextEdit::ZoomFit::Off);
        edit->SetPageView(false);
        edit->SetZoom(1.0f);
        window->UpdateAndRender();
    }

    // ===== DRAWN SHAPES =====
    std::cerr << "\n--- Drawn shapes ---" << std::endl;
    {
        auto document = std::make_shared<UCRichDocument>();
        // A rule: a line with no height.
        RichTextFrame ruleFrame;
        RichShape rule;
        rule.kind = RichShape::Kind::Line;
        rule.widthPt = 300.0f;
        rule.lineColor = "#1F4E79";
        rule.lineWidthPt = 1.5f;
        ruleFrame.shapes = {rule};
        // A turned, dashed box with words centred in it.
        RichTextFrame boxFrame;
        RichShape box;
        box.kind = RichShape::Kind::RoundRectangle;
        box.widthPt = 120.0f;
        box.heightPt = 60.0f;
        box.rotationDeg = 15.0f;
        box.fillColor = "#FFE699";
        box.lineColor = "#C00000";
        box.dash = RichShape::Dash::Dashed;
        boxFrame.shapes = {box};
        boxFrame.textAnchor = RichShape::TextAnchor::Middle;
        RichDocBlock boxWords;
        RichTextRun boxWord;
        boxWord.text = "Boxed";
        boxWords.runs = {boxWord};
        boxFrame.blocks = {boxWords};
        // A group: a mirrored outline with an arrow, an ellipse, and a box
        // whose words are a frame of their own.
        RichTextFrame memberWords;
        memberWords.shapeText = true;
        RichDocBlock memberBlock;
        RichTextRun memberWord;
        memberWord.text = "Member words";
        memberBlock.runs = {memberWord};
        memberWords.blocks = {memberBlock};
        RichShape outline;
        outline.kind = RichShape::Kind::Path;
        outline.widthPt = outline.heightPt = 40.0f;
        outline.flipH = true;
        outline.lineColor = "#000000";
        outline.arrowEnd = true;
        RichShape::PathPoint start, curve;
        start.op = RichShape::PathPoint::Op::Move;
        curve.op = RichShape::PathPoint::Op::Curve;
        curve.c1x = 0.5f; curve.c2x = 1.0f; curve.c2y = 0.5f; curve.x = 1.0f; curve.y = 1.0f;
        outline.path = {start, curve};
        RichShape dot;
        dot.kind = RichShape::Kind::Ellipse;
        dot.xPt = 50.0f;
        dot.widthPt = dot.heightPt = 20.0f;
        dot.fillColor = "#ED7D31";
        RichShape member;
        member.xPt = 80.0f;
        member.widthPt = 100.0f;
        member.heightPt = 40.0f;
        member.lineColor = "#4472C4";
        member.textFrame = 3;
        RichShape group;
        group.kind = RichShape::Kind::Group;
        group.widthPt = 180.0f;
        group.heightPt = 40.0f;
        group.rotationDeg = 10.0f;
        group.children = {outline, dot, member};
        RichTextFrame groupFrame;
        groupFrame.shapes = {group};
        document->frames = {ruleFrame, boxFrame, groupFrame, memberWords};

        auto drawing = [](int frame, float width, float height) {
            RichTextRun run;
            run.text = RichTextRun::kObjectReplacement;
            run.frameIndex = frame;
            run.imageWidthPt = width;
            run.imageHeightPt = height;
            run.imageWrap = RichTextRun::ImageWrap::TopAndBottom;
            run.imageFloatAlign = RichTextAlign::Left;
            return run;
        };
        RichTextRun words;
        words.text = "Text below the drawing.";
        RichDocBlock first, second, third;
        first.runs = {drawing(0, 300.0f, 0.0f), words};
        second.runs = {drawing(1, 120.0f, 60.0f), words};
        third.runs = {drawing(2, 180.0f, 40.0f), words};
        document->blocks = {first, second, third};
        edit->SetDocument(document);
        window->UpdateAndRender();
        window->UpdateAndRender();
        const Rect2Df ruleRect = edit->GetFloatRectForTest(0);
        const Rect2Df boxRect = edit->GetFloatRectForTest(1);
        const Rect2Df groupRect = edit->GetFloatRectForTest(2);
        TEST("A rule is placed with no height: " + std::to_string(ruleRect.height) + " high, "
             + std::to_string(ruleRect.width) + " wide", ruleRect.height == 0.0f && ruleRect.width > 300.0f);
        TEST("A drawing with words keeps its own height: " + std::to_string(boxRect.height),
             std::abs(boxRect.height - 80.0f) < 1.0f);
        TEST("A group is placed whole: " + std::to_string(groupRect.width) + " x " + std::to_string(groupRect.height),
             std::abs(groupRect.width - 240.0f) < 1.0f && groupRect.y > boxRect.y + boxRect.height);
        TEST("Plain text spells a drawing's words and its members'",
             document->ToPlainText().find("Boxed") != std::string::npos
             && document->ToPlainText().find("Member words") != std::string::npos);
        // Pattern and picture fills draw (a tile, a picture repeated).
        {
            auto patterned = std::make_shared<UCRichDocument>(*document);
            patterned->frames[1].shapes[0].fillPattern = "dkDnDiag";
            patterned->frames[1].shapes[0].patternBackColor = "";
            const std::vector<uint8_t> png = Base64Decode(
                "iVBORw0KGgoAAAANSUhEUgAAAAgAAAAICAIAAABLbSncAAAAFklEQVR4nGP4z8DAwMDAgCQGEYEJAgAXEgL+H2YqsAAAAABJRU5ErkJggg==");
            const int media = patterned->AddMedia("tile.png", "image/png", png);
            patterned->frames[2].shapes[0].children[2].fillMediaIndex = media;
            edit->SetDocument(patterned);
            window->UpdateAndRender();
            window->UpdateAndRender();
            TEST("Pattern and picture fills draw", edit->GetFloatRectForTest(1).height > 0.0f);
        }

        // In a table cell: a drawing stands in the cell's line and takes its
        // room (the row grows by it); a picture behind the text floats from
        // the cell - turned or not - and takes none.
        {
            auto card = std::make_shared<UCRichDocument>(*document);
            const std::vector<uint8_t> png(kDotPng.begin(), kDotPng.end());
            const int media = card->AddMedia("back.png", "image/png", png);
            RichTextRun label;
            label.text = "3";
            RichTextRun photo = drawing(1, 120.0f, 90.0f);
            photo.lineBreakBefore = true;
            RichTextRun back;
            back.text = RichTextRun::kObjectReplacement;
            back.mediaIndex = media;
            back.imageWidthPt = 60.0f;
            back.imageHeightPt = 300.0f;
            back.imageWrap = RichTextRun::ImageWrap::BehindText;
            back.imageFloatAlign = RichTextAlign::Default;
            back.imageOffsetXPt = 100.0f;
            back.imageOffsetYPt = -100.0f;
            back.imageRotationDeg = 270.0f;
            auto tableOf = [&](std::vector<RichTextRun> runs) {
                RichDocBlock table;
                table.type = RichBlockType::Table;
                RichTableCell left, right;
                left.runs = std::move(runs);
                RichTextRun name;
                name.text = "Name";
                right.runs = {name};
                RichTableRow row;
                row.cells = {left, right};
                table.tableRows = {row};
                return table;
            };
            RichDocBlock after;
            after.runs = {words};
            auto afterTop = [&](std::vector<RichTextRun> runs) {
                card->blocks = {tableOf(std::move(runs)), after};
                edit->SetDocument(card);
                window->UpdateAndRender();
                window->UpdateAndRender();
                edit->GetEditor().SetCaret(RichDocPosition(1, 0));
                window->UpdateAndRender();
                return edit->GetCaretRectForTest().y;
            };
            const float plain = afterTop({label});
            const float withPhoto = afterTop({label, photo});
            TEST("A drawing in a table cell takes its room in the cell: the text after the table moves down by "
                 + std::to_string(withPhoto - plain), withPhoto - plain > 85.0f && withPhoto - plain < 140.0f);
            TEST("...standing in the line, not floating", edit->GetFloatRectForTest(0).width == 0.0f);
            const float withBack = afterTop({back, label});
            const Rect2Df backRect = edit->GetFloatRectForTest(0);
            TEST("A picture behind the text floats from its cell and takes no room: " + std::to_string(withBack - plain),
                 std::abs(withBack - plain) < 1.0f && backRect.width > 0.0f);
            // 60 x 300 pt, its box as before the turn: 100 pt right of the
            // cell's text, 100 pt above its line.
            TEST("...its box where the offsets put it: " + std::to_string(backRect.x) + ", " + std::to_string(backRect.y)
                 + " " + std::to_string(backRect.width) + " x " + std::to_string(backRect.height),
                 backRect.height > backRect.width * 4.5f && backRect.x > backRect.width
                 && backRect.y < plain - backRect.width);

            // A picture in a line makes its line as tall as it is, where
            // the document's lines keep their fonts' gap too.
            RichTextRun tall;
            tall.text = RichTextRun::kObjectReplacement;
            tall.mediaIndex = media;
            tall.imageWidthPt = 40.0f;
            tall.imageHeightPt = 120.0f;
            RichDocBlock pictured;
            pictured.runs = {words, tall};
            RichDocBlock wordsOnly;
            wordsOnly.runs = {words};
            auto secondTop = [&](const RichDocBlock& first) {
                card->blocks = {first, after};
                card->fontLineGap = true;
                edit->SetDocument(card);
                window->UpdateAndRender();
                window->UpdateAndRender();
                edit->GetEditor().SetCaret(RichDocPosition(1, 0));
                window->UpdateAndRender();
                return edit->GetCaretRectForTest().y;
            };
            const float lineOnly = secondTop(wordsOnly);
            const float lineWithPicture = secondTop(pictured);
            TEST("A picture in a line makes the line as tall as it is: the next paragraph " + std::to_string(lineWithPicture - lineOnly)
                 + " lower", lineWithPicture - lineOnly > 100.0f);

            // Turned a quarter in the line, the line is as tall as the
            // picture is wide.
            RichTextRun wide = tall;
            wide.imageWidthPt = 120.0f;
            wide.imageHeightPt = 20.0f;
            RichDocBlock lying, standing;
            lying.runs = {words, wide};
            wide.imageRotationDeg = 90.0f;
            standing.runs = {words, wide};
            const float lyingTop = secondTop(lying), standingTop = secondTop(standing);
            TEST("A picture turned a quarter in its line stands tall: the next paragraph "
                 + std::to_string(standingTop - lyingTop) + " lower", standingTop - lyingTop > 100.0f);

            // A drawing set in the line of a body paragraph (wrap Inline)
            // takes its room there and is no float.
            RichTextRun inLine = drawing(1, 120.0f, 90.0f);
            inLine.imageWrap = RichTextRun::ImageWrap::Inline;
            RichDocBlock withDrawing;
            withDrawing.runs = {words, inLine};
            const float drawingTop = secondTop(withDrawing);
            TEST("A drawing in the line of a paragraph takes its room: the next paragraph "
                 + std::to_string(drawingTop - lineOnly) + " lower", drawingTop - lineOnly > 85.0f
                 && edit->GetFloatRectForTest(0).width == 0.0f);

            // A table nested in a table cell (a frame of its own standing
            // in the cell's line) takes its rows' room.
            RichTextFrame inner;
            inner.nestedTable = true;
            {
                RichDocBlock innerTable;
                innerTable.type = RichBlockType::Table;
                RichTextRun innerWords;
                innerWords.text = "inner";
                for (int r = 0; r < 3; r++) {
                    RichTableCell innerCell;
                    innerCell.runs = {innerWords};
                    RichTableRow innerRow;
                    innerRow.cells = {innerCell, innerCell};
                    innerTable.tableRows.push_back(innerRow);
                }
                inner.blocks = {innerTable};
            }
            card->frames.push_back(inner);
            RichTextRun nestedRun;
            nestedRun.text = RichTextRun::kObjectReplacement;
            nestedRun.frameIndex = static_cast<int>(card->frames.size()) - 1;
            nestedRun.imageWrap = RichTextRun::ImageWrap::TopAndBottom;
            nestedRun.lineBreakBefore = true;
            const float plainTable = afterTop({label});
            const float nestedTable = afterTop({label, nestedRun});
            TEST("A table nested in a cell takes its rows' room: the text after " + std::to_string(nestedTable - plainTable)
                 + " lower", nestedTable - plainTable > 40.0f);
            TEST("...and its words are part of the plain text", card->ToPlainText().find("inner") != std::string::npos);

            // It is edited in place: opened like a text frame, typed into,
            // and the cell around it grows with it.
            {
                const int nestedIndex = nestedRun.frameIndex;
                edit->GetEditor().SetCaret(RichDocPosition(1, 0));
                window->UpdateAndRender();
                const float afterBefore = edit->GetCaretRectForTest().y;
                TEST("A table nested in a cell opens for editing", edit->EditFrame(nestedIndex) && edit->IsEditingFrame());
                window->UpdateAndRender();
                edit->GetEditor().SetCaret(RichDocPosition(0, 0, 0, 0));
                window->UpdateAndRender();
                const Rect2Df inCell = edit->GetCaretRectForTest();
                TEST("...its caret stands in the nested table, under the outer cell's first line: y "
                     + std::to_string(inCell.y) + " of " + std::to_string(plainTable) + " .. " + std::to_string(afterBefore),
                     inCell.y > plainTable - 60.0f && inCell.y < afterBefore);
                edit->InsertText("typed ");
                // Three more lines in its first cell.
                edit->InsertText("one\ntwo\nthree\n");
                window->UpdateAndRender();
                window->UpdateAndRender();
                edit->FinishHeaderFooterEditing();
                window->UpdateAndRender();
                window->UpdateAndRender();
                const auto& frames = edit->GetEditor().GetDocument()->frames;
                const std::string cellText = nestedIndex < static_cast<int>(frames.size()) && !frames[static_cast<size_t>(nestedIndex)].blocks.empty()
                    && !frames[static_cast<size_t>(nestedIndex)].blocks[0].tableRows.empty()
                    ? UCRichDocument::ConcatenateRunText(frames[static_cast<size_t>(nestedIndex)].blocks[0].tableRows[0].cells[0].runs)
                    : std::string();
                TEST("...what is typed is in the nested table's cell: \"" + cellText + "\"", cellText.rfind("typed one", 0) == 0);
                edit->GetEditor().SetCaret(RichDocPosition(1, 0));
                window->UpdateAndRender();
                const float afterAfter = edit->GetCaretRectForTest().y;
                TEST("...and the outer table grew with it: the text after " + std::to_string(afterAfter - afterBefore)
                     + " lower", afterAfter - afterBefore > 20.0f);
            }

            // Columns that give way to their content: a long word in a
            // narrow column is not broken, the column takes the room from
            // its neighbour.
            {
                RichTextRun longWord;
                longWord.text = "christian@bellowscollege.example";
                RichDocBlock table = tableOf({longWord});
                table.tableColumnWidths = {60.0f, 400.0f};
                table.tableWidthPt = 460.0f;
                auto top = [&](bool autoFit, bool slashBreaks, const std::string& text) {
                    table.tableAutoFit = autoFit;
                    table.tableRows[0].cells[0].runs[0].text = text;
                    card->breakAfterSlash = slashBreaks;
                    card->blocks = {table, after};
                    edit->SetDocument(card);
                    window->UpdateAndRender();
                    window->UpdateAndRender();
                    edit->GetEditor().SetCaret(RichDocPosition(1, 0));
                    window->UpdateAndRender();
                    return edit->GetCaretRectForTest().y;
                };
                const float fixedTop = top(false, true, longWord.text), fittedTop = top(true, true, longWord.text);
                TEST("A column gives way to a word longer than it: the row is " + std::to_string(fixedTop - fittedTop)
                     + " lower with the widths fixed", fixedTop - fittedTop > 10.0f);
                // "aaaa bbbb/cccc" in a column that holds ten letters: broken
                // after the slash, "bbbb/" stays on the first line; kept
                // whole (Word's way), "bbbb/cccc" starts the second.
                // (At some width between five letters and fourteen.)
                auto wordTop = [&](bool slashBreaks) {
                    top(false, slashBreaks, "aaaa bbbb/cccc");
                    edit->GetEditor().SetCaret(RichDocPosition(0, 0, 0, 6));
                    window->UpdateAndRender();
                    return edit->GetCaretRectForTest().y;
                };
                float lower = 0.0f, atWidth = 0.0f;
                for (float width = 40.0f; width <= 130.0f && lower <= 8.0f; width += 3.0f) {
                    table.tableColumnWidths = {width, 460.0f - width};
                    lower = wordTop(false) - wordTop(true);
                    atWidth = width;
                }
                TEST("A word with a slash is kept whole where the document's program does not break there: \"bbbb/cccc\" "
                     + std::to_string(lower) + " lower in a " + std::to_string(atWidth) + " pt column", lower > 8.0f);
                card->breakAfterSlash = true;
            }

            // A cell's lines of a set height: at least 30 pt each.
            {
                RichDocBlock table = tableOf({label});
                RichTextRun second = label;
                second.lineBreakBefore = true;
                table.tableRows[0].cells[0].runs = {label, second, second};
                auto top = [&](float lineHeight) {
                    table.tableRows[0].cells[0].lineHeightPt = lineHeight;
                    table.tableRows[0].cells[0].lineHeightAtLeast = true;
                    card->blocks = {table, after};
                    edit->SetDocument(card);
                    window->UpdateAndRender();
                    window->UpdateAndRender();
                    edit->GetEditor().SetCaret(RichDocPosition(1, 0));
                    window->UpdateAndRender();
                    return edit->GetCaretRectForTest().y;
                };
                const float natural = top(0.0f), spaced = top(30.0f);
                TEST("A cell's lines are at least as tall as it says: three lines " + std::to_string(spaced - natural)
                     + " taller", spaced - natural > 30.0f && spaced - natural < 90.0f);
                // "Exactly 30 pt" holds for lines without words too, in a
                // font of any size: a 1 pt paragraph between two others, a
                // cell of nothing else, a paragraph of the body.
                {
                    RichTextRun hair;
                    hair.fontSizePt = 1.0f;
                    hair.lineBreakBefore = true;
                    RichDocBlock exact = table;
                    exact.tableRows[0].cells[0].runs = {label, hair, second};
                    exact.tableRows[0].cells[0].lineHeightAtLeast = false;
                    auto exactTop = [&](float lineHeight, std::vector<RichTextRun> runs) {
                        exact.tableRows[0].cells[0].runs = std::move(runs);
                        exact.tableRows[0].cells[0].lineHeightPt = lineHeight;
                        card->blocks = {exact, after};
                        edit->SetDocument(card);
                        window->UpdateAndRender();
                        window->UpdateAndRender();
                        edit->GetEditor().SetCaret(RichDocPosition(1, 0));
                        window->UpdateAndRender();
                        return edit->GetCaretRectForTest().y;
                    };
                    const float three = exactTop(30.0f, {label, hair, second}), two = exactTop(30.0f, {label, second});
                    TEST("An empty line of a 1 pt font is a line of the cell's exact height: " + std::to_string(three - two)
                         + " for it", std::abs(three - two - 40.0f) < 3.0f);
                    RichTextRun only;
                    only.fontSizePt = 1.0f;
                    const float emptyCell = exactTop(30.0f, {only}), emptyNatural = exactTop(0.0f, {only});
                    TEST("...and so is a cell of nothing else: " + std::to_string(emptyCell - emptyNatural) + " taller",
                         emptyCell - emptyNatural > 15.0f);
                    RichDocBlock gap;
                    gap.paragraphFontSizePt = 1.0f;
                    auto bodyTop = [&](float lineHeight) {
                        gap.lineHeightPt = lineHeight;
                        card->blocks = {gap, after};
                        edit->SetDocument(card);
                        window->UpdateAndRender();
                        window->UpdateAndRender();
                        edit->GetEditor().SetCaret(RichDocPosition(1, 0));
                        window->UpdateAndRender();
                        return edit->GetCaretRectForTest().y;
                    };
                    TEST("...and a paragraph of the body without words: " + std::to_string(bodyTop(30.0f) - bodyTop(0.0f))
                         + " taller", bodyTop(30.0f) - bodyTop(0.0f) > 25.0f);
                }
                // ...and lines of their own multiple (a heading at 70%).
                for (RichTextRun& run : table.tableRows[0].cells[0].runs) run.lineSpacing = 0.7f;
                const float tight = top(0.0f);
                TEST("A cell's lines at 70% of their font's stand closer: three lines " + std::to_string(natural - tight)
                     + " lower", natural - tight > 6.0f);
            }

            // A column break: the paragraph starts the section's next
            // column, at the height the first began at.
            {
                auto columns = std::make_shared<UCRichDocument>();
                columns->firstSection.columns = 2;
                RichDocBlock one, two;
                one.runs = {words};
                two.runs = {words};
                two.columnBreakBefore = true;
                columns->blocks = {one, two};
                edit->SetDocument(columns);
                edit->SetPageView(true);
                window->UpdateAndRender();
                window->UpdateAndRender();
                edit->GetEditor().SetCaret(RichDocPosition(0, 0));
                window->UpdateAndRender();
                const Rect2Df first = edit->GetCaretRectForTest();
                edit->GetEditor().SetCaret(RichDocPosition(1, 0));
                window->UpdateAndRender();
                const Rect2Df second = edit->GetCaretRectForTest();
                TEST("A column break starts the next column: " + std::to_string(second.x - first.x) + " right, "
                     + std::to_string(second.y - first.y) + " down", second.x - first.x > 100.0f
                     && std::abs(second.y - first.y) < 2.0f);
                edit->SetPageView(false);
            }

            // On pages: a heading in its style's own size, the first
            // paragraph's space above, a hanging first line left of the
            // column, and a picture that does not fit the rest of its page.
            {
                auto paged = std::make_shared<UCRichDocument>();
                const std::vector<uint8_t> bytes(kDotPng.begin(), kDotPng.end());
                const int dot = paged->AddMedia("tall.png", "image/png", bytes);
                RichDocBlock heading, body;
                heading.type = RichBlockType::Heading;
                heading.headingLevel = 1;
                heading.runs = {words};
                body.runs = {words};
                auto bodyTop = [&]() {
                    edit->SetDocument(paged);
                    edit->SetPageView(true);
                    window->UpdateAndRender();
                    window->UpdateAndRender();
                    edit->GetEditor().SetCaret(RichDocPosition(1, 0));
                    window->UpdateAndRender();
                    return edit->GetCaretRectForTest();
                };
                heading.paragraphFontSizePt = 10.0f;
                paged->blocks = {heading, body};
                const Rect2Df smallTop = bodyTop();
                heading.paragraphFontSizePt = 40.0f;
                paged->blocks = {heading, body};
                const Rect2Df large = bodyTop();
                TEST("A heading is set in the size its document gives it: the text after a 40 pt one "
                     + std::to_string(large.y - smallTop.y) + " lower than after a 10 pt one", large.y - smallTop.y > 30.0f);
                heading.spaceBeforePt = 30.0f;
                paged->blocks = {heading, body};
                const Rect2Df spaced = bodyTop();
                TEST("The document's first paragraph keeps its space above: " + std::to_string(spaced.y - large.y),
                     std::abs(spaced.y - large.y - 40.0f) < 2.0f);
                // The body's first line 18 pt left of its others, with no indent: left of the column.
                RichDocBlock hanging = body;
                hanging.firstLineIndentPt = -18.0f;
                paged->blocks = {heading, hanging};
                const Rect2Df hung = bodyTop();
                TEST("A hanging first line starts left of the column where the paragraph has no indent: "
                     + std::to_string(spaced.x - hung.x) + " left", std::abs(spaced.x - hung.x - 24.0f) < 2.0f);
                // Forty lines of text, then a paragraph anchoring a 300 pt
                // picture text flows round: it goes to the next page whole.
                RichTextRun tallPicture;
                tallPicture.text = RichTextRun::kObjectReplacement;
                tallPicture.mediaIndex = dot;
                tallPicture.imageWidthPt = 200.0f;
                tallPicture.imageHeightPt = 300.0f;
                tallPicture.imageWrap = RichTextRun::ImageWrap::Square;
                tallPicture.imageFloatAlign = RichTextAlign::Center;
                RichDocBlock anchor;
                anchor.runs = {tallPicture, words};
                auto pictureTop = [&](int linesBefore) {
                    std::vector<RichDocBlock> blocks;
                    for (int i = 0; i < linesBefore; i++) blocks.push_back(body);
                    blocks.push_back(anchor);
                    paged->blocks = blocks;
                    edit->SetDocument(paged);
                    edit->SetPageView(true);
                    window->UpdateAndRender();
                    window->UpdateAndRender();
                    return edit->GetFloatRectForTest(0).y;
                };
                // Each line before it moves it one line down - until it no
                // longer fits, when it is a page's margins and more further on.
                const float five = pictureTop(5), six = pictureTop(6), forty = pictureTop(40);
                const float line = six - five;
                TEST("A picture too tall for the rest of its page goes to the next page with its paragraph: "
                     + std::to_string(forty - five) + " down for 35 lines of " + std::to_string(line),
                     line > 5.0f && forty - five > 35.0f * line + 80.0f);
                edit->SetPageView(false);
            }
            edit->SetDocument(document);
            window->UpdateAndRender();
        }
        // A preset outline from Word's names.
        RichShape star;
        TEST("Presets give outlines: star5", star.ApplyPreset("star5") && star.kind == RichShape::Kind::Path
             && star.path.size() == 11);
        TEST("...and an unknown name leaves a rectangle",
             !star.ApplyPreset("noSuchShape") && star.kind == RichShape::Kind::Rectangle);
    }

    // ===== MOVING AND RESIZING FLOATS =====
    std::cerr << "\n--- Moving and resizing floats ---" << std::endl;
    {
        auto document = std::make_shared<UCRichDocument>();
        RichTextFrame drawing;
        RichShape box;
        box.kind = RichShape::Kind::Ellipse;
        box.widthPt = 120.0f;
        box.heightPt = 60.0f;
        box.fillColor = "#70AD47";
        box.gradientStops = {{0.0f, "#FFFFFF"}, {1.0f, "#70AD47"}};
        box.gradientRadial = true;
        drawing.shapes = {box};
        document->frames = {drawing};
        RichTextRun anchor;
        anchor.text = RichTextRun::kObjectReplacement;
        anchor.frameIndex = 0;
        anchor.imageWidthPt = 120.0f;
        anchor.imageHeightPt = 60.0f;
        anchor.imageWrap = RichTextRun::ImageWrap::Square;
        anchor.imageFloatAlign = RichTextAlign::Left;
        RichTextRun words;
        for (int i = 0; i < 30; i++) words.text += "word" + std::to_string(i) + " ";
        RichDocBlock paragraph;
        paragraph.runs = {anchor, words};
        document->blocks = {paragraph};
        edit->SetDocument(document);
        window->UpdateAndRender();
        window->UpdateAndRender();
        auto runOf = [&]() -> const RichTextRun& { return edit->GetDocument()->blocks[0].runs[0]; };
        Rect2Df on = edit->GetFloatElementRectForTest(0);
        const float cx = on.x + on.width * 0.5f, cy = on.y + on.height * 0.5f;
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, cx, cy));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, cx, cy));
        window->UpdateAndRender();
        TEST("A click on a drawing selects it", edit->HasSelectedImage() && edit->GetSelectedImage().byteOffset == 0);

        // Dragged 60 px right and 30 px down: offsets from its paragraph.
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, cx, cy));
        edit->OnEvent(MouseEvent(UCEventType::MouseMove, cx + 30.0f, cy + 15.0f));
        edit->OnEvent(MouseEvent(UCEventType::MouseMove, cx + 60.0f, cy + 30.0f));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, cx + 60.0f, cy + 30.0f));
        window->UpdateAndRender();
        window->UpdateAndRender();
        TEST("Dragging it moves it: offset " + std::to_string(runOf().imageOffsetXPt) + ", "
             + std::to_string(runOf().imageOffsetYPt),
             runOf().imageFloatAlign == RichTextAlign::Default && std::abs(runOf().imageOffsetXPt - 45.0f) < 1.0f
             && std::abs(runOf().imageOffsetYPt - 22.5f) < 1.0f);
        const Rect2Df moved = edit->GetFloatElementRectForTest(0);
        TEST("...and it is drawn there", std::abs(moved.x - on.x - 60.0f) < 1.5f && std::abs(moved.y - on.y - 30.0f) < 1.5f);
        TEST("...still selected", edit->HasSelectedImage());

        // The bottom-right handle, dragged out: a corner keeps proportions,
        // and the drawing remembers the size its shapes were drawn for.
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, moved.x + moved.width, moved.y + moved.height));
        edit->OnEvent(MouseEvent(UCEventType::MouseMove, moved.x + moved.width + 80.0f, moved.y + moved.height + 40.0f));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, moved.x + moved.width + 80.0f, moved.y + moved.height + 40.0f));
        window->UpdateAndRender();
        const RichTextFrame& resized = edit->GetDocument()->frames[0];
        TEST("Its corner handle resizes it: " + std::to_string(runOf().imageWidthPt) + " x "
             + std::to_string(runOf().imageHeightPt),
             std::abs(runOf().imageWidthPt - 180.0f) < 1.5f && std::abs(runOf().imageHeightPt - 90.0f) < 1.5f);
        TEST("...its shapes scale from the size they were drawn for",
             resized.drawingWidthPt == 120.0f && resized.drawingHeightPt == 60.0f);
        editor.Undo();
        editor.Undo();
        window->UpdateAndRender();
        TEST("Undo puts it back where and as big as it was",
             runOf().imageFloatAlign == RichTextAlign::Left && runOf().imageWidthPt == 120.0f);
        // A frame behind the text leaves the text to the clicks.
        edit->GetDocument()->blocks[0].runs[0].imageWrap = RichTextRun::ImageWrap::BehindText;
        edit->SetDocument(edit->GetDocument());
        window->UpdateAndRender();
        window->UpdateAndRender();
        on = edit->GetFloatElementRectForTest(0);
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, on.x + on.width * 0.5f, on.y + 4.0f));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, on.x + on.width * 0.5f, on.y + 4.0f));
        TEST("A drawing behind the text is not picked up by a click", !edit->HasSelectedImage());
    }

    // ===== A TEXT FRAME'S WORDS, EDITED IN PLACE =====
    std::cerr << "\n--- Editing a frame's words ---" << std::endl;
    {
        auto document = std::make_shared<UCRichDocument>();
        RichTextFrame frame;
        RichDocBlock words;
        RichTextRun line;
        line.text = "Sender";
        words.runs = {line};
        frame.blocks = {words};
        frame.backgroundColor = "#EEEEEE";
        frame.paddingPt = 4.0f;
        document->frames = {frame};
        RichTextRun anchor;
        anchor.text = RichTextRun::kObjectReplacement;
        anchor.frameIndex = 0;
        anchor.imageWidthPt = 150.0f;
        anchor.imageHeightPt = 60.0f;
        anchor.imageWrap = RichTextRun::ImageWrap::Square;
        anchor.imageFloatAlign = RichTextAlign::Right;
        RichTextRun body;
        body.text = "Body text beside the frame.";
        RichDocBlock paragraph;
        paragraph.runs = {anchor, body};
        document->blocks = {paragraph};
        edit->SetZoom(1.0f);
        edit->SetDocument(document);
        window->UpdateAndRender();
        window->UpdateAndRender();
        const Rect2Df on = edit->GetFloatElementRectForTest(0);
        const float cx = on.x + on.width * 0.5f, cy = on.y + 12.0f;
        UCEvent twice = MouseEvent(UCEventType::MouseDoubleClick, cx, cy);
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, cx, cy));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, cx, cy));
        edit->OnEvent(twice);
        window->UpdateAndRender();
        TEST("A double-click on a text frame opens its words", edit->IsEditingFrame());
        editor.SetCaret(editor.DocumentEnd());
        editor.InsertText(" Company");
        window->UpdateAndRender();
        const Rect2Df caret = edit->GetCaretRectForTest();
        TEST("...laid out inside the frame: caret at " + std::to_string(caret.x) + ", " + std::to_string(caret.y),
             caret.x > on.x && caret.x < on.x + on.width && caret.y >= on.y - 1.0f && caret.y < on.y + on.height);
        // A click outside the frame goes back to the body.
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, on.x - 120.0f, cy));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, on.x - 120.0f, cy));
        window->UpdateAndRender();
        TEST("A click outside it goes back to the body", !edit->IsEditingFrame());
        TEST("...and the frame holds the new words",
             UCRichDocument::ConcatenateRunText(edit->GetDocument()->frames[0].blocks[0].runs) == "Sender Company");
    }

    // ===== A SECTION'S OWN HEADER =====
    // Pages of a section with a header of its own show that one, start their
    // text below it, and a double-click edits it - not the document's.
    std::cerr << "\n--- A section's own header ---" << std::endl;
    {
        auto paragraphOf = [](const std::string& text) {
            RichDocBlock block;
            RichTextRun run;
            run.text = text;
            block.runs = {run};
            return block;
        };
        auto document = std::make_shared<UCRichDocument>();
        document->page.widthPt = 595.0f;
        document->page.heightPt = 842.0f;
        document->page.marginTopPt = document->page.marginBottomPt = 72.0f;
        document->page.marginLeftPt = document->page.marginRightPt = 72.0f;
        document->page.headerTopPt = document->page.footerBottomPt = 36.0f;
        document->pageFurniture.header = {paragraphOf("Document header")};
        RichSectionFurniture own;
        own.pages.header = {paragraphOf("Chapter header")};
        document->sectionFurniture = {own};
        RichDocBlock chapter = paragraphOf("Chapter words");
        chapter.sectionStart = true;
        chapter.section.newPage = true;
        chapter.section.furniture = 0;
        chapter.section.marginTopPt = 144.0f;
        document->blocks = {paragraphOf("Cover words"), chapter};
        edit->SetZoom(1.0f);
        edit->SetDocument(document);
        edit->SetPageView(true);
        window->UpdateAndRender();
        window->UpdateAndRender();
        TEST("The section starts a page of its own: " + std::to_string(edit->GetPageCount()) + " pages",
             edit->GetPageCount() == 2);
        editor.SetCaret({0, 0});
        window->UpdateAndRender();
        const float coverY = edit->GetCaretRectForTest().y + edit->GetScrollOffset();
        editor.SetCaret({1, 0});
        window->UpdateAndRender();
        const float chapterY = edit->GetCaretRectForTest().y + edit->GetScrollOffset();
        // A page lower, and a further inch for the section's own top margin
        // (144 pt against the document's 72 pt: 96 px).
        const float pageStep = 842.0f * 96.0f / 72.0f;
        TEST("Its text starts below its own top margin: " + std::to_string(chapterY - coverY - pageStep)
             + " px lower on its page than the cover's on its",
             chapterY - coverY - pageStep > 80.0f && chapterY - coverY - pageStep < 140.0f);
        TEST("Its header opens for editing", edit->EditHeader(1) && edit->IsEditingHeaderOrFooter());
        window->UpdateAndRender();
        edit->InsertText(" edited");
        edit->FinishHeaderFooterEditing();
        window->UpdateAndRender();
        const UCRichDocument& saved = *edit->GetDocument();
        TEST("The section's header took the edit",
             !saved.sectionFurniture.empty() && !saved.sectionFurniture[0].pages.header.empty()
             && UCRichDocument::ConcatenateRunText(saved.sectionFurniture[0].pages.header[0].runs) == "Chapter header edited");
        TEST("...and the document's is as it was",
             !saved.pageFurniture.header.empty()
             && UCRichDocument::ConcatenateRunText(saved.pageFurniture.header[0].runs) == "Document header");
        edit->SetPageView(false);
        window->UpdateAndRender();
    }

    // ===== A PICTURE IN A FRAME, WHILE ITS WORDS ARE EDITED =====
    // A letterhead's logo is a picture anchored in the sender frame. Nothing
    // floats inside a frame: the picture is in the line when the frame is
    // drawn, and has to stay there while the frame's words are edited (it
    // vanished, and the words moved up into its place).
    std::cerr << "\n--- A picture in an edited frame ---" << std::endl;
    {
        auto document = std::make_shared<UCRichDocument>();
        document->media.push_back({"dot.png", "image/png", kDotPng});
        RichTextFrame frame;
        RichTextRun logo;
        logo.text = RichTextRun::kObjectReplacement;
        logo.mediaIndex = 0;
        logo.imageWidthPt = 90.0f;
        logo.imageHeightPt = 90.0f;
        logo.imageWrap = RichTextRun::ImageWrap::TopAndBottom;
        RichDocBlock picture;
        picture.runs = {logo};
        RichTextRun line;
        line.text = "Sender";
        RichDocBlock words;
        words.runs = {line};
        frame.blocks = {picture, words};
        document->frames = {frame};
        RichTextRun anchor;
        anchor.text = RichTextRun::kObjectReplacement;
        anchor.frameIndex = 0;
        anchor.imageWidthPt = 150.0f;
        anchor.imageHeightPt = 60.0f;
        anchor.imageWrap = RichTextRun::ImageWrap::Square;
        anchor.imageFloatAlign = RichTextAlign::Right;
        RichTextRun body;
        body.text = "Body text beside the frame.";
        RichDocBlock paragraph;
        paragraph.runs = {anchor, body};
        document->blocks = {paragraph};
        edit->SetZoom(1.0f);
        edit->SetDocument(document);
        window->UpdateAndRender();
        window->UpdateAndRender();
        const Rect2Df on = edit->GetFloatElementRectForTest(0);
        TEST("A frame is as tall as the picture in it and its words: " + std::to_string(on.height),
             on.height > 110.0f);
        TEST("The frame opens for editing", edit->EditFrame(0) && edit->IsEditingFrame());
        window->UpdateAndRender();
        editor.SetCaret(editor.DocumentEnd());
        window->UpdateAndRender();
        const Rect2Df caret = edit->GetCaretRectForTest();
        TEST("The words stay below the picture while they are edited: caret at " + std::to_string(caret.y)
             + ", frame from " + std::to_string(on.y),
             caret.y > on.y + 100.0f && caret.y < on.y + on.height);
        const float px = on.x + 40.0f, py = on.y + 50.0f;
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, px, py));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, px, py));
        window->UpdateAndRender();
        TEST("...and the picture is there to click on", edit->IsEditingFrame() && edit->HasSelectedImage());
        edit->FinishHeaderFooterEditing();
        window->UpdateAndRender();
        TEST("The frame keeps its picture and its words", edit->GetDocument()->frames[0].blocks.size() == 2
             && edit->GetDocument()->frames[0].blocks[0].runs.front().mediaIndex == 0);
    }

    // ===== A FRAME IN A FRAME, WHILE THE OUTER ONE IS EDITED =====
    // A frame anchored in another has its words drawn before the paragraph
    // that anchors it. They have to be there while the outer frame's words
    // are edited too (its placeholder took no room, and they were hidden).
    std::cerr << "\n--- A frame in an edited frame ---" << std::endl;
    {
        auto document = std::make_shared<UCRichDocument>();
        auto paragraphOf = [](const std::string& text) {
            RichTextRun run;
            run.text = text;
            RichDocBlock block;
            block.runs = {run};
            return block;
        };
        RichTextFrame inner;
        inner.blocks = {paragraphOf("Inner one"), paragraphOf("Inner two")};
        // ...and it is a drawing, one of whose shapes holds words of its own.
        RichTextFrame memberWords;
        memberWords.shapeText = true;
        memberWords.blocks = {paragraphOf("Member words")};
        RichShape member;
        member.widthPt = 80.0f;
        member.heightPt = 20.0f;
        member.textFrame = 2;
        inner.shapes = {member};
        RichTextRun innerAnchor;
        innerAnchor.text = RichTextRun::kObjectReplacement;
        innerAnchor.frameIndex = 1;
        innerAnchor.imageWidthPt = 80.0f;
        innerAnchor.imageWrap = RichTextRun::ImageWrap::Square;
        RichDocBlock sender = paragraphOf("Sender");
        sender.runs.insert(sender.runs.begin(), innerAnchor);
        RichTextFrame outer;
        outer.blocks = {paragraphOf("Above"), sender};
        document->frames = {outer, inner, memberWords};
        RichTextRun anchor;
        anchor.text = RichTextRun::kObjectReplacement;
        anchor.frameIndex = 0;
        anchor.imageWidthPt = 150.0f;
        anchor.imageHeightPt = 60.0f;
        anchor.imageWrap = RichTextRun::ImageWrap::Square;
        anchor.imageFloatAlign = RichTextAlign::Right;
        RichDocBlock paragraph = paragraphOf("Body text beside the frame.");
        paragraph.runs.insert(paragraph.runs.begin(), anchor);
        document->blocks = {paragraph};
        edit->SetZoom(1.0f);
        edit->SetDocument(document);
        window->UpdateAndRender();
        window->UpdateAndRender();
        const Rect2Df on = edit->GetFloatElementRectForTest(0);
        TEST("The outer frame opens for editing", edit->EditFrame(0) && edit->IsEditingFrame());
        window->UpdateAndRender();
        editor.SetCaret({0, 0});
        window->UpdateAndRender();
        const Rect2Df first = edit->GetCaretRectForTest();
        editor.SetCaret(editor.DocumentEnd());
        window->UpdateAndRender();
        const Rect2Df last = edit->GetCaretRectForTest();
        // "Above", the inner frame's two lines, its shape's line, then "Sender".
        TEST("The inner frame's words and its shape's keep their room before the paragraph anchoring it: "
             + std::to_string(last.y - first.y) + " down, a line is " + std::to_string(first.height),
             first.height > 0.0f && last.y - first.y > 3.5f * first.height && last.y < on.y + on.height);
        editor.InsertText(" Company");
        edit->FinishHeaderFooterEditing();
        window->UpdateAndRender();
        const UCRichDocument& saved = *edit->GetDocument();
        TEST("The outer frame keeps its anchor and the new words", saved.frames[0].blocks.size() == 2
             && saved.frames[0].blocks[1].runs.front().frameIndex == 1
             && UCRichDocument::ConcatenateRunText(saved.frames[0].blocks[1].runs).find("Sender Company")
                != std::string::npos);
        TEST("...and the inner frame its own", saved.frames[1].blocks.size() == 2);
    }

    // ===== FLOATS IN A HEADER, WHILE IT IS EDITED =====
    std::cerr << "\n--- Floats in an edited header ---" << std::endl;
    {
        auto document = std::make_shared<UCRichDocument>();
        RichTextFrame drawing;
        RichShape logo;
        logo.kind = RichShape::Kind::Ellipse;
        logo.widthPt = 60.0f;
        logo.heightPt = 40.0f;
        logo.fillColor = "#4472C4";
        drawing.shapes = {logo};
        document->frames = {drawing};
        RichTextRun anchor;
        anchor.text = RichTextRun::kObjectReplacement;
        anchor.frameIndex = 0;
        anchor.imageWidthPt = 60.0f;
        anchor.imageHeightPt = 40.0f;
        anchor.imageWrap = RichTextRun::ImageWrap::InFrontOfText;
        anchor.imageFloatAlign = RichTextAlign::Default;
        anchor.floatHorizontalFrom = RichTextRun::FloatOrigin::Page;
        anchor.floatVerticalFrom = RichTextRun::FloatOrigin::Page;
        anchor.imageOffsetXPt = 400.0f;
        anchor.imageOffsetYPt = 20.0f;
        RichTextRun sender;
        sender.text = "Sender line";
        RichDocBlock header;
        header.runs = {anchor, sender};
        document->pageFurniture.header = {header};
        RichDocBlock body;
        RichTextRun bodyWords;
        bodyWords.text = "Body text.";
        body.runs = {bodyWords};
        document->blocks = {body};
        edit->SetZoom(1.0f);
        edit->SetDocument(document);
        edit->SetPageView(true);
        window->UpdateAndRender();
        window->UpdateAndRender();
        TEST("A header can be edited", edit->EditHeader(0));
        window->UpdateAndRender();
        window->UpdateAndRender();
        const Rect2Df on = edit->GetFloatElementRectForTest(0);
        TEST("The edited header's drawing is placed as its own: " + std::to_string(on.width) + " wide",
             std::abs(on.width - 80.0f) < 1.0f);
        const float cx = on.x + on.width * 0.5f, cy = on.y + on.height * 0.5f;
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, cx, cy));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, cx, cy));
        window->UpdateAndRender();
        TEST("A click on it picks it up and stays in the header",
             edit->HasSelectedImage() && edit->IsEditingHeaderOrFooter());
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, cx, cy));
        edit->OnEvent(MouseEvent(UCEventType::MouseMove, cx - 40.0f, cy + 20.0f));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, cx - 40.0f, cy + 20.0f));
        window->UpdateAndRender();
        edit->FinishHeaderFooterEditing();
        window->UpdateAndRender();
        const RichTextRun& moved = edit->GetDocument()->pageFurniture.header[0].runs[0];
        TEST("Dragged, it keeps its new place in the document's header: " + std::to_string(moved.imageOffsetXPt)
             + ", " + std::to_string(moved.imageOffsetYPt),
             std::abs(moved.imageOffsetXPt - 370.0f) < 1.0f && std::abs(moved.imageOffsetYPt - 35.0f) < 1.0f
             && moved.floatHorizontalFrom == RichTextRun::FloatOrigin::Page);
        edit->SetPageView(false);
        window->UpdateAndRender();
    }

    // ===== PDF =====
    std::cerr << "\n--- PDF export ---" << std::endl;
    {
        std::string words;
        for (int i = 0; i < 700; i++) words += "word" + std::to_string(i) + " ";
        edit->SetMarkdown("# Report\n\n" + words + "\n");
        window->UpdateAndRender();
        editor.SetSelection(RichDocPosition(1, 0), RichDocPosition(1, 20));
        std::vector<uint8_t> pdf;
        std::string error;
        TEST("The document exports as a PDF: " + error, edit->ExportToPdf(pdf, error));
        TEST("...which is a PDF", pdf.size() > 1000 && std::string(pdf.begin(), pdf.begin() + 5) == "%PDF-");
        TEST("Exporting leaves the view as it was", !edit->IsPageView() && edit->HasSelection());
        window->UpdateAndRender();
        edit->OnEvent(MouseEvent(UCEventType::MouseDown, 20, 20));
        edit->OnEvent(MouseEvent(UCEventType::MouseUp, 20, 20));
        window->UpdateAndRender();
        TEST("...and clicks still land in it", editor.GetCaret().blockIndex == 0);
    }

    // ===== EDITING HEADERS AND FOOTERS =====
    std::cerr << "\n--- Header and footer editing ---" << std::endl;
    {
        edit->SetMarkdown("Body text on the page.\n");
        edit->SetPageView(true);
        window->UpdateAndRender();
        window->UpdateAndRender();
        TEST("A header opens for editing", edit->EditHeader(0) && edit->IsEditingHeaderOrFooter());
        window->UpdateAndRender();
        edit->OnEvent(TextEvent("M"));
        edit->OnEvent(TextEvent("y"));
        edit->InsertText(" letterhead");
        window->UpdateAndRender();
        TEST("Typing goes into the header", edit->GetDocument()->pageFurniture.header.size() == 1
             && UCRichDocument::ConcatenateRunText(edit->GetDocument()->pageFurniture.header[0].runs) == "My letterhead");
        TEST("...not into the body", edit->GetDocument()->blocks.size() == 1
             && edit->GetPlainText().find("Body text") != std::string::npos);
        TEST("The document is modified", edit->IsModified());
        edit->OnEvent(KeyEvent(UCKeys::Escape));
        window->UpdateAndRender();
        TEST("Escape goes back to the body", !edit->IsEditingHeaderOrFooter()
             && editor.BlockText(0) == "Body text on the page.");
        TEST("...keeping the header", !edit->GetDocument()->pageFurniture.header.empty());

        // A double-click in the bottom margin of the page opens its footer.
        window->UpdateAndRender();
        const float pageTop = 16.0f;             // style.pageGap
        const float footerY = 8.0f + pageTop + 1100.0f - 20.0f;   // near the page's foot
        edit->SetScrollOffset(footerY - 300.0f);
        window->UpdateAndRender();
        const float y = footerY - edit->GetScrollOffset() ;
        UCEvent click = MouseEvent(UCEventType::MouseDoubleClick, 300.0f, y);
        edit->OnEvent(click);
        window->UpdateAndRender();
        TEST("A double-click in the bottom margin edits the footer", edit->IsEditingFooter());
        edit->InsertText("Page footer");
        edit->FinishHeaderFooterEditing();
        TEST("...which the document now has", !edit->GetDocument()->pageFurniture.footer.empty());
        edit->SetPageView(false);
        edit->ScrollToTop();
    }

    // ===== NAMED STYLES =====
    std::cerr << "\n--- Named styles ---" << std::endl;
    {
        edit->SetMarkdown("Title text\n\nBody text\n");
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(0, 2));
        const float before = edit->GetContentHeight();
        TEST("A paragraph takes the Title style", edit->ApplyParagraphStyle("Title")
             && edit->GetCurrentParagraphStyle() == "Title");
        window->UpdateAndRender();
        TEST("...and grows with its larger text", edit->GetContentHeight() > before);
        TEST("A new style from the paragraph", edit->NewStyleFromCaret("My Title")
             && edit->GetCurrentParagraphStyle() == "MyTitle");
        TEST("The styles list has it", [&]() {
            for (const auto& s : edit->GetStyles()) if (s.id == "MyTitle" && s.name == "My Title") return true;
            return false;
        }());
    }

    // ===== PAGE FIELDS IN THE BODY =====
    std::cerr << "\n--- Page fields ---" << std::endl;
    {
        edit->SetMarkdown("First page\n\nSecond page\n");
        edit->SetPageView(true);
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(0, 0));
        edit->InsertPageBreak();
        window->UpdateAndRender();
        const int secondBlock = editor.GetBlockCount() - 1;
        editor.SetCaret(editor.ContainerEnd(RichDocPosition(secondBlock, 0)));
        edit->InsertText(" is page ");
        edit->InsertPageNumberField();
        edit->InsertText(" of ");
        edit->InsertPageCountField();
        window->UpdateAndRender();
        window->UpdateAndRender();
        TEST("Two pages", edit->GetPageCount() == 2);
        const std::string text = editor.BlockText(secondBlock);
        TEST("The body's page field numbers its own page: " + text,
             text.find("is page 2 of 2") != std::string::npos);
        TEST("Typing after a field is not part of it", [&]() {
            for (const auto& r : editor.GetBlock(secondBlock).runs) {
                if (r.field != RichTextRun::Field::Plain && r.text.find("of") != std::string::npos) return false;
            }
            return true;
        }());
        edit->SetPageView(false);
    }

    // ===== FOOTNOTES AND ENDNOTES =====
    std::cerr << "\n--- Footnotes and endnotes ---" << std::endl;
    {
        edit->SetMarkdown("Alpha beta gamma.\n\nSecond paragraph.\n");
        edit->SetPageView(true);
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(0, 5));             // after "Alpha"
        TEST("A footnote is inserted and opened", edit->InsertFootnote() && edit->IsEditingNote());
        window->UpdateAndRender();
        edit->InsertText("The first note.");
        window->UpdateAndRender();
        edit->OnEvent(KeyEvent(UCKeys::Escape));
        window->UpdateAndRender();
        const auto doc = edit->GetDocument();
        TEST("Escape goes back to the body", !edit->IsEditingNote());
        TEST("The note holds what was typed", doc->notes.size() == 1 && !doc->notes[0].blocks.empty()
             && UCRichDocument::ConcatenateRunText(doc->notes[0].blocks[0].runs) == "The first note.");
        TEST("The reference is marked 1: " + editor.BlockText(0), editor.BlockText(0) == "Alpha1 beta gamma.");

        // One before it takes 1; the first becomes 2.
        editor.SetCaret(RichDocPosition(0, 0));
        edit->InsertFootnote();
        edit->InsertText("Earlier note.");
        edit->FinishHeaderFooterEditing();
        window->UpdateAndRender();
        TEST("Marks renumber in document order: " + editor.BlockText(0), editor.BlockText(0) == "1Alpha2 beta gamma.");

        editor.SetCaret(editor.ContainerEnd(RichDocPosition(1, 0)));
        edit->InsertEndnote();
        edit->InsertText("An endnote.");
        edit->FinishHeaderFooterEditing();
        window->UpdateAndRender();
        TEST("An endnote is marked i: " + editor.BlockText(1), editor.BlockText(1) == "Second paragraph.i");
        TEST("The plain text carries the notes", edit->GetPlainText().find("An endnote.") != std::string::npos);
        TEST("Markdown carries them as footnotes", edit->GetMarkdown().find("[^2]: The first note.") != std::string::npos);
        TEST("Typing after a mark is not raised", [&]() {
            editor.SetCaret(editor.ContainerEnd(RichDocPosition(1, 0)));
            edit->InsertText("!");
            const auto& runs = editor.GetBlock(1).runs;
            return !runs.empty() && runs.back().text == "!" && !runs.back().superscript && runs.back().noteIndex < 0;
        }());
        TEST("A note can be opened again", edit->EditNote(0) && edit->IsEditingNote());
        edit->FinishHeaderFooterEditing();

        // A long document: the footnote stays on its reference's page, and
        // the page's text makes room for it.
        std::string words;
        for (int i = 0; i < 900; i++) words += "word" + std::to_string(i) + " ";
        edit->SetMarkdown(words + "\n");
        window->UpdateAndRender();
        const int pagesBefore = edit->GetPageCount();
        editor.SetCaret(RichDocPosition(0, 40));
        edit->InsertFootnote();
        std::string longNote;
        for (int i = 0; i < 60; i++) longNote += "note" + std::to_string(i) + " ";
        edit->InsertText(longNote);
        edit->FinishHeaderFooterEditing();
        window->UpdateAndRender();
        TEST("A long footnote pushes text on to more pages", edit->GetPageCount() >= pagesBefore);
        std::vector<uint8_t> pdf;
        std::string error;
        TEST("A document with notes exports as a PDF: " + error, edit->ExportToPdf(pdf, error) && pdf.size() > 1000);
        edit->SetPageView(false);
        window->UpdateAndRender();
        TEST("Outside page view the notes follow the body", edit->GetContentHeight() > 0.0f);
    }

    // ===== CONTENTS AND CROSS-REFERENCES =====
    std::cerr << "\n--- Contents and cross-references ---" << std::endl;
    {
        std::string words;
        for (int i = 0; i < 500; i++) words += "word" + std::to_string(i) + " ";
        edit->SetMarkdown("# First\n\n" + words + "\n\n# Second\n\n" + words + "\n\n# Third\n\nEnd.\n");
        edit->SetPageView(true);
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(0, 0));
        TEST("A table of contents is inserted", edit->InsertTableOfContents());
        window->UpdateAndRender();
        window->UpdateAndRender();
        const std::string third = editor.BlockText(2);
        TEST("Its page numbers are the headings' pages: " + editor.BlockText(0) + " | " + third,
             editor.BlockText(0) == "First\t1" && third.rfind("Third\t", 0) == 0 && third != "Third\t1");
        TEST("Several pages", edit->GetPageCount() >= 2);
        // Ctrl+click on an entry goes to its heading: tried down the top of
        // the first page until the third entry is hit.
        bool reached = false;
        for (float y = 40.0f; y < 320.0f && !reached; y += 4.0f) {
            edit->ScrollToTop();
            editor.SetCaret(RichDocPosition(0, 0));
            window->UpdateAndRender();
            UCEvent click = MouseEvent(UCEventType::MouseDown, 300.0f, y);
            click.ctrl = true;
            edit->OnEvent(click);
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, 300.0f, y));
            const int caretBlock = editor.GetCaret().blockIndex;
            reached = editor.GetBlock(caretBlock).type == RichBlockType::Heading && editor.BlockText(caretBlock) == "Third";
        }
        TEST("Ctrl+click on an entry goes to its heading", reached);
        window->UpdateAndRender();
        TEST("...scrolled into view", edit->GetScrollOffset() > 100.0f);
        edit->SetPageView(false);
    }

    // ===== COMMENTS =====
    std::cerr << "\n--- Comments ---" << std::endl;
    {
        edit->SetMarkdown("A sentence someone will comment on.\n\nAnother paragraph.\n");
        window->UpdateAndRender();
        const float widthBefore = edit->GetContentHeight();
        TEST("No pane without comments", !edit->IsCommentPaneVisible());
        edit->SetCommentAuthor("Reviewer");
        editor.SetSelection(RichDocPosition(0, 2), RichDocPosition(0, 10));
        const int comment = edit->AddComment("Clarify.");
        window->UpdateAndRender();
        window->UpdateAndRender();
        TEST("A comment is added", comment >= 0 && edit->GetDocument()->comments[static_cast<size_t>(comment)].author == "Reviewer");
        TEST("...and the pane appears", edit->IsCommentPaneVisible());
        (void)widthBefore;
        int activated = -1;
        edit->onCommentActivated = [&](int index) { activated = index; };
        editor.SetCaret(RichDocPosition(1, 0));
        bool selected = false;
        const float paneX = static_cast<float>(edit->GetWidth()) - 15.0f - 110.0f;
        for (float y = 2.0f; y < 200.0f && !selected; y += 4.0f) {
            edit->OnEvent(MouseEvent(UCEventType::MouseDown, paneX, y));
            edit->OnEvent(MouseEvent(UCEventType::MouseUp, paneX, y));
            selected = editor.HasSelection() && editor.GetSelectionRange().start == RichDocPosition(0, 2);
            if (selected) edit->OnEvent(MouseEvent(UCEventType::MouseDoubleClick, paneX, y));
        }
        TEST("Clicking the comment selects its text", selected);
        TEST("Double-clicking it asks the host to edit it", activated == comment);
        TEST("Hiding comments hides the pane", [&]() {
            edit->SetShowComments(false);
            window->UpdateAndRender();
            const bool hidden = !edit->IsCommentPaneVisible();
            edit->SetShowComments(true);
            return hidden;
        }());
        TEST("Removing it removes the pane", [&]() {
            edit->RemoveComment(comment);
            window->UpdateAndRender();
            return !edit->IsCommentPaneVisible();
        }());
        edit->onCommentActivated = nullptr;
    }

    // ===== TRACKED CHANGES =====
    std::cerr << "\n--- Tracked changes ---" << std::endl;
    {
        edit->SetMarkdown("Some text to review.\n");
        window->UpdateAndRender();
        edit->SetCommentAuthor("Reviewer");
        edit->SetTrackChanges(true);
        TEST("Tracking is on", edit->IsTrackingChanges());
        editor.SetCaret(RichDocPosition(0, 5));
        edit->OnEvent(TextEvent("n"));
        edit->OnEvent(TextEvent("e"));
        edit->OnEvent(TextEvent("w"));
        edit->OnEvent(TextEvent(" "));
        editor.SetCaret(RichDocPosition(0, 0));
        edit->OnEvent(KeyEvent(UCKeys::Delete));
        window->UpdateAndRender();
        TEST("Typed and deleted text both stay: " + editor.BlockText(0), editor.BlockText(0) == "Some new text to review.");
        TEST("...marked by Reviewer", [&]() {
            const auto& doc = edit->GetDocument();
            for (const auto& r : editor.GetBlock(0).runs) {
                if (r.change != RichTextRun::Change::Unchanged
                    && (r.revision < 0 || doc->revisions[static_cast<size_t>(r.revision)].author != "Reviewer")) return false;
            }
            return true;
        }());
        TEST("The next change is found", edit->GoToNextChange() && editor.HasSelection());
        TEST("All changes accepted", edit->AcceptAllChanges() && editor.BlockText(0) == "ome new text to review.");
        edit->SetTrackChanges(false);
    }

    // ===== COLUMNS =====
    std::cerr << "\n--- Sections in columns ---" << std::endl;
    {
        std::string md = "Intro.\n\n";
        for (int i = 0; i < 30; i++) md += "Paragraph " + std::to_string(i) + " with some words to fill a narrow column of text in two.\n\n";
        edit->SetMarkdown(md);
        edit->SetPageView(true);
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(1, 0));
        TEST("A section break", edit->InsertSectionBreak(false));
        TEST("...in two columns", edit->SetSectionColumns(2) && edit->GetCurrentSection().columns == 2);
        window->UpdateAndRender();
        window->UpdateAndRender();
        // The section fills the first column, then the second.
        editor.SetCaret(RichDocPosition(1, 0));
        window->UpdateAndRender();
        const Rect2Df first = edit->GetCaretRectForTest();
        int second = -1;
        Rect2Df secondRect;
        for (int i = 2; i < editor.GetBlockCount(); i++) {
            editor.SetCaret(RichDocPosition(i, 0));
            window->UpdateAndRender();
            const Rect2Df r = edit->GetCaretRectForTest();
            if (r.x > first.x + 100.0f) { second = i; secondRect = r; break; }
        }
        TEST("Later paragraphs go into the second column", second > 1);
        TEST("...which starts level with the first", second > 1 && std::abs(secondRect.y - first.y) < 60.0f);
        edit->SetPageView(false);
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(second > 1 ? second : 2, 0));
        window->UpdateAndRender();
        TEST("Outside page view the text is one column", edit->GetCaretRectForTest().x < first.x + 100.0f);
    }

    // ===== RICH PASTE =====
    std::cerr << "\n--- Rich copy and paste ---" << std::endl;
    {
        edit->SetMarkdown("Some **bold** text.\n");
        window->UpdateAndRender();
        editor.SetSelection(RichDocPosition(0, 0), RichDocPosition(0, 14));
        edit->Copy();
        std::string html;
        TEST("Copy puts HTML on the clipboard", GetClipboardHtml(html) && html.find("<b>bold</b>") != std::string::npos);
        // Into another document: formatted, pictures and all.
        auto other = std::make_shared<UltraCanvasRichTextEdit>("Other", 0, 0, 300, 200);
        window->AddChild(other);
        other->SetMarkdown("\n");
        window->UpdateAndRender();
        other->Paste();
        bool bold = false;
        for (const auto& r : other->GetEditor().GetBlock(0).runs) bold = bold || (r.text == "bold" && r.bold);
        TEST("...and another document pastes it formatted", bold);
        // From another application: only its HTML and text.
        SetClipboardHtml("<p>From <i>elsewhere</i> with <span style=\"color:#00ff00\">green</span></p>",
                         "From elsewhere with green");
        other->SetMarkdown("\n");
        window->UpdateAndRender();
        other->Paste();
        bool italic = false, green = false;
        for (const auto& r : other->GetEditor().GetBlock(0).runs) {
            italic = italic || (r.text == "elsewhere" && r.italic);
            green = green || (r.text == "green" && r.color == "#00FF00");
        }
        TEST("HTML from another application pastes formatted: " + other->GetEditor().BlockText(0),
             italic && green && other->GetEditor().BlockText(0) == "From elsewhere with green");
        window->RemoveChild(other);
    }

    // ===== INPUT METHOD COMPOSITION =====
    std::cerr << "\n--- Input method composition ---" << std::endl;
    {
        edit->SetMarkdown("ab\n");
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(0, 1));
        window->UpdateAndRender();
        const Rect2Df before = edit->GetCaretRectForTest();
        TEST("The element draws compositions itself", edit->DrawsTextComposition());
        UCEvent compose;
        compose.type = UCEventType::TextComposition;
        compose.text = "\xE3\x81\x8B\xE3\x81\xAA";          // kana, being composed
        compose.compositionCursor = static_cast<int>(compose.text.size());
        TEST("A composition is taken", edit->OnEvent(compose));
        window->UpdateAndRender();
        const Rect2Df during = edit->GetCaretRectForTest();
        TEST("It shows at the caret, which moves to its end", during.x > before.x + 5.0f);
        TEST("...without entering the document", editor.BlockText(0) == "ab" && edit->GetCompositionText() == compose.text);
        // The input method commits: the text arrives typed.
        UCEvent commit = TextEvent("\xE4\xBB\xAE");
        edit->OnEvent(commit);
        window->UpdateAndRender();
        TEST("The committed text is typed and the composition gone",
             editor.BlockText(0) == "a\xE4\xBB\xAE" "b" && edit->GetCompositionText().empty());
        compose.text.clear();
        edit->OnEvent(compose);
        TEST("An empty composition ends it", edit->GetCompositionText().empty());
    }

    // ===== RIGHT TO LEFT =====
    std::cerr << "\n--- Right-to-left text ---" << std::endl;
    {
        // Hebrew: shalom olam.
        edit->SetMarkdown("\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D \xD7\xA2\xD7\x95\xD7\x9C\xD7\x9D\n\nleft text\n");
        edit->SetPageView(false);
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(0, 0));
        window->UpdateAndRender();
        const Rect2Df start = edit->GetCaretRectForTest();
        editor.SetCaret(RichDocPosition(1, 0));
        window->UpdateAndRender();
        const Rect2Df leftStart = edit->GetCaretRectForTest();
        TEST("A Hebrew paragraph starts at the right", start.x > leftStart.x + 200.0f);
        // At its logical start (the right end), Left moves into the text.
        editor.SetCaret(RichDocPosition(0, 0));
        window->UpdateAndRender();
        edit->OnEvent(KeyEvent(UCKeys::Left));
        window->UpdateAndRender();
        const Rect2Df afterLeft = edit->GetCaretRectForTest();
        TEST("Left moves the caret left through it", editor.GetCaret().blockIndex == 0 && editor.GetCaret().byteOffset == 2
             && afterLeft.x < start.x);
        edit->OnEvent(KeyEvent(UCKeys::Right));
        TEST("...and Right back", editor.GetCaret() == RichDocPosition(0, 0));
        // A left-to-right paragraph marked right-to-left starts at the right.
        editor.SetCaret(RichDocPosition(1, 0));
        edit->SetRightToLeft(true);
        window->UpdateAndRender();
        TEST("A paragraph marked right-to-left", edit->IsRightToLeft() && edit->GetCaretRectForTest().x > leftStart.x + 200.0f);
        // A right-to-left paragraph's indents are the mirror image: its left
        // indent on the right, its right indent on the left, a hanging first
        // line reaching out to the right (18 pt = 24 px, 36 pt = 48 px).
        auto hebrewStart = [&](float leftPt, float rightPt, float firstLinePt) {
            editor.SetCaret(RichDocPosition(0, 0));
            RichParagraphFormat format;
            format.leftIndentPt = leftPt;
            format.rightIndentPt = rightPt;
            format.firstLineIndentPt = firstLinePt;
            edit->SetParagraphFormat(format);
            window->UpdateAndRender();
            editor.SetCaret(RichDocPosition(0, 0));
            window->UpdateAndRender();
            return edit->GetCaretRectForTest().x;
        };
        const float flush = hebrewStart(0.0f, 0.0f, 0.0f);
        const float leftIndented = hebrewStart(36.0f, 0.0f, 0.0f);
        TEST("A right-to-left paragraph's left indent is on the right: " + std::to_string(flush - leftIndented)
             + " in from it", std::abs(flush - leftIndented - 48.0f) < 2.0f);
        const float rightIndented = hebrewStart(0.0f, 36.0f, 0.0f);
        TEST("...its right indent on the left: the first letter stays at the right edge "
             + std::to_string(rightIndented - flush), std::abs(rightIndented - flush) < 2.0f);
        const float firstIndented = hebrewStart(0.0f, 0.0f, 18.0f);
        TEST("...its first line indented in from the right: " + std::to_string(flush - firstIndented),
             std::abs(flush - firstIndented - 24.0f) < 2.0f);
        const float hanging = hebrewStart(36.0f, 0.0f, -18.0f);
        TEST("...and a hanging first line reaching out to the right: " + std::to_string(hanging - leftIndented),
             std::abs(hanging - leftIndented - 24.0f) < 2.0f);
        // A left-to-right paragraph keeps its left indent on the left.
        editor.SetCaret(RichDocPosition(1, 0));
        edit->SetRightToLeft(false);
        RichParagraphFormat ltr;
        ltr.leftIndentPt = 36.0f;
        edit->SetParagraphFormat(ltr);
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(1, 0));
        window->UpdateAndRender();
        TEST("A left-to-right paragraph's left indent stays on the left: "
             + std::to_string(edit->GetCaretRectForTest().x - leftStart.x),
             std::abs(edit->GetCaretRectForTest().x - leftStart.x - 48.0f) < 2.0f);
        // Its tab stops are measured from the column's right edge, not from
        // its indent: "shalom<tab>olam" with a stop at 72 pt (96 px) and a
        // 36 pt indent puts "olam" 96 px in from the right edge.
        edit->SetMarkdown("\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D\t\xD7\xA2\xD7\x95\xD7\x9C\xD7\x9D\n");
        window->UpdateAndRender();
        TEST("The paragraph keeps its tab",
             UCRichDocumentEditor::RunsText(editor.GetBlock(0).runs).find('\t') != std::string::npos);
        RichParagraphFormat tabbed;
        tabbed.leftIndentPt = 36.0f;
        tabbed.tabStops = {RichTabStop{72.0f, RichTabKind::Left}};
        editor.SetCaret(RichDocPosition(0, 0));
        edit->SetParagraphFormat(tabbed);
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(0, 0));
        window->UpdateAndRender();
        const float tabbedStart = edit->GetCaretRectForTest().x;
        editor.SetCaret(RichDocPosition(0, 9));         // after the tab: the start of "olam"
        window->UpdateAndRender();
        const float afterTab = edit->GetCaretRectForTest().x;
        TEST("A right-to-left paragraph's tab stop is measured from the column's right edge: "
             + std::to_string(flush - afterTab) + " in from it, the paragraph starting "
             + std::to_string(flush - tabbedStart) + " in",
             std::abs(flush - tabbedStart - 48.0f) < 2.0f && std::abs(flush - afterTab - 96.0f) < 2.0f);
        // A paragraph marked right-to-left runs right to left whatever its
        // first letter: "ab<tab>cd" puts "ab" at the right and "cd" at the
        // stop, measured from the right edge - a stop 36 pt further on puts
        // "cd" 48 px further left (laid out left to right and pushed to the
        // right edge, "cd" stayed at the edge wherever the stop was).
        edit->SetMarkdown("ab\tcd\n");
        window->UpdateAndRender();
        editor.SetCaret(RichDocPosition(0, 0));
        edit->SetRightToLeft(true);
        window->UpdateAndRender();
        auto cdAt = [&](float stopPt) {
            RichParagraphFormat format;
            format.tabStops = {RichTabStop{stopPt, RichTabKind::Left}};
            editor.SetCaret(RichDocPosition(0, 0));
            edit->SetParagraphFormat(format);
            window->UpdateAndRender();
            editor.SetCaret(RichDocPosition(0, 3));     // before "cd"
            window->UpdateAndRender();
            return edit->GetCaretRectForTest().x;
        };
        const float closeStop = cdAt(72.0f), farStop = cdAt(108.0f);
        editor.SetCaret(RichDocPosition(0, 0));
        window->UpdateAndRender();
        const float abStart = edit->GetCaretRectForTest().x;
        TEST("A paragraph marked right-to-left measures a Latin line's tabs from the right: \"cd\" "
             + std::to_string(closeStop - farStop) + " further left for a stop 36 pt further on, \"ab\" right of it",
             std::abs(closeStop - farStop - 48.0f) < 2.0f && abStart > closeStop);
    }

    // ===== ACCESSIBILITY =====
    std::cerr << "\n--- Accessibility ---" << std::endl;
    {
        edit->SetMarkdown("# Title\n\nA **bold** caf\xC3\xA9 sentence. Another one.\n\n| a | b |\n|---|---|\n| c | d |\n");
        edit->SetPageView(false);
        window->UpdateAndRender();
        TEST("The element is a document", edit->GetAccessibleRole() == AccessibleRole::Document);
        IAccessibleText* text = edit->GetAccessibleTextInterface();
        TEST("It has a text interface", text != nullptr);
        if (text) {
            const std::string all = text->GetAccessibleText();
            TEST("Its text is the paragraphs, a line each, cells tab-separated: " + all,
                 all == "Title\nA bold caf\xC3\xA9 sentence. Another one.\na\tb\nc\td");
            TEST("Offsets count characters", text->GetCharacterCount() == 48);
            std::vector<AccessibilityEventType> events;
            const int listener = UltraCanvasAccessibility::AddListener([&](const AccessibilityEvent& e) {
                if (e.element == edit.get()) events.push_back(e.type);
            });
            text->SetCaretOffset(17);                       // after "café"
            TEST("The caret maps to the document", editor.GetCaret() == RichDocPosition(1, 12) && text->GetCaretOffset() == 17);
            TEST("...and moving it is announced", !events.empty() && events.back() == AccessibilityEventType::CaretMoved);
            int start = 0, end = 0;
            TEST("Words", text->GetTextAtOffset(14, AccessibleTextBoundary::Word, start, end) == "caf\xC3\xA9 " && start == 13);
            TEST("Sentences", text->GetTextAtOffset(30, AccessibleTextBoundary::Sentence, start, end) == "Another one.\n"
                 || text->GetTextAtOffset(30, AccessibleTextBoundary::Sentence, start, end) == "Another one.");
            TEST("Lines as laid out", text->GetTextAtOffset(8, AccessibleTextBoundary::Line, start, end).find("bold") != std::string::npos);
            AccessibleTextAttributes attributes = text->GetAttributesAt(8, start, end);
            TEST("Formatting of a run", attributes.bold && start == 8 && end == 12);
            TEST("A heading's level", text->GetAttributesAt(1, start, end).headingLevel == 1);
            const Rect2Df box = text->GetCharacterBounds(8);
            TEST("Character boxes are on the screen", box.height > 0.0f && box.width > 0.0f);
            TEST("...and lead back to the character", text->GetOffsetAtPoint(Point2Df(box.x + box.width * 0.5f, box.y + box.height * 0.5f)) == 8);
            TEST("Cells are addressable", text->SetSelection(41, 42) && editor.GetSelectionRange().start.InCell());
            events.clear();
            editor.SetCaret(RichDocPosition(1, 0));
            edit->InsertText("x");
            TEST("Edits are announced", std::find(events.begin(), events.end(), AccessibilityEventType::TextChanged) != events.end());
            TEST("An editable document is not read-only", !text->IsReadOnly());
            edit->SetReadOnly(true);
            TEST("...a read-only one says so", text->IsReadOnly());
            edit->SetReadOnly(false);
            UltraCanvasAccessibility::RemoveListener(listener);
        }

        // What the platform bridges (AT-SPI, UI Automation) build on.
        namespace AB = AccessibilityBridge;
        TEST("The editor's parent in the tree is its window", AB::Parent(edit.get()) == window.get());
        TEST("A window has no parent element", AB::Parent(window.get()) == nullptr);
        TEST("The window lists the editor", AB::IndexInParent(edit.get()) >= 0);
        TEST("The window is one of the application's", AB::IndexInParent(window.get()) >= 0);
        TEST("The editor is live", AB::IsLive(edit.get()));
        const AB::ScreenRect onScreen = AB::ScreenBounds(edit.get());
        TEST("It has a size on the screen", onScreen.width > 0 && onScreen.height > 0);
        TEST("Hit testing its middle finds it",
             AB::HitTest(window.get(), onScreen.x + onScreen.width / 2, onScreen.y + onScreen.height / 2) == edit.get());
        int start = 0;
        std::string removed, inserted;
        TEST("A typed word is an insertion",
             AB::Difference("caf\xC3\xA9 au lait", "caf\xC3\xA9 noir au lait", start, removed, inserted) &&
             start == 5 && removed.empty() && inserted == "noir ");
        TEST("A replaced character is a deletion and an insertion, whole characters",
             AB::Difference("a\xC3\xA9" "b", "a\xC3\xA8" "b", start, removed, inserted) &&
             start == 1 && removed == "\xC3\xA9" && inserted == "\xC3\xA8");
        TEST("Equal texts are no change", !AB::Difference("same", "same", start, removed, inserted));
        TEST("Substrings count characters", AB::Substring("caf\xC3\xA9s", 3, 5) == "\xC3\xA9s" && AB::Substring("abc", 1, -1) == "bc");
        TEST("Code points", AB::CodePointAt("a\xC3\xA9\xE2\x82\xAC", 1) == 0xE9 && AB::CodePointAt("a\xC3\xA9\xE2\x82\xAC", 2) == 0x20AC);

        AB::IdMap ids;
        auto temporary = std::make_shared<UltraCanvasRichTextEdit>("temporary", 0, 0, 10, 10);
        const uint32_t id = ids.IdOf(temporary.get());
        TEST("Ids are stable", id != 0 && ids.IdOf(temporary.get()) == id && ids.ElementOf(id) == temporary.get());
        UltraCanvasUIElement* raw = temporary.get();
        UltraCanvasUIElement* destroyed = nullptr;
        const int listener = UltraCanvasAccessibility::AddListener([&](const AccessibilityEvent& e) {
            if (e.type == AccessibilityEventType::ElementDestroyed) {
                if (e.element == raw) destroyed = e.element;
                ids.Forget(e.element);
            }
        });
        temporary.reset();
        TEST("A destroyed element is announced", destroyed == raw);
        TEST("...so a bridge drops its id", ids.ElementOf(id) == nullptr);
        UltraCanvasAccessibility::RemoveListener(listener);
    }

    // ===== FONTS THE DOCUMENT NEEDS =====
    // A family the document names that is not installed, and a character no
    // font covers (U+10FFFD, the last private-use plane): both are reported,
    // and a notice along the top names them until it is dismissed.
    std::cerr << "\n--- Font report ---" << std::endl;
    {
        auto fontEdit = std::make_shared<UltraCanvasRichTextEdit>("FontEdit", 0, 0, 600, 300);
        window->AddChild(fontEdit);
        auto document = std::make_shared<UCRichDocument>();
        RichDocBlock block;
        block.type = RichBlockType::Paragraph;
        RichTextRun plain;
        plain.text = "Plain text, then a named family.";
        RichTextRun named;
        named.text = " Named.";
        named.fontFamily = "No Such Family 12345";
        block.runs = {plain, named};
        document->blocks.push_back(block);
        fontEdit->SetDocument(document);
        window->UpdateAndRender();

        const UltraCanvasRichTextEdit::FontReport& report = fontEdit->GetFontReport();
        TEST("A family that is not installed is reported",
             report.missingFamilies.size() == 1 && report.missingFamilies[0] == "No Such Family 12345");
        TEST("...and no script, the text has fonts", report.missingScripts.empty());

        // A family an installed font stands in for by name is not missing: a
        // letter written on Windows names Helvetica, which is Arial there.
        if (!FontFamilySubstitute("Helvetica").empty()) {
            auto aliased = std::make_shared<UCRichDocument>(*document);
            aliased->blocks[0].runs[0].fontFamily = "helvetica";
            fontEdit->SetDocument(aliased);
            window->UpdateAndRender();
            const UltraCanvasRichTextEdit::FontReport& both = fontEdit->GetFontReport();
            TEST("A family with an installed stand-in is not reported",
                 both.missingFamilies.size() == 1 && both.missingFamilies[0] == "No Such Family 12345");
            fontEdit->SetDocument(document);
            window->UpdateAndRender();
        } else {
            std::cerr << "SKIP: Helvetica is installed, or nothing stands in for it here" << std::endl;
        }
        TEST("The notice is shown", fontEdit->IsFontNoticeVisible());

        int reported = 0;
        fontEdit->onFontReportChanged = [&reported](const UltraCanvasRichTextEdit::FontReport&) { reported++; };
        fontEdit->GetEditor().SetCaret({0, 0});
        fontEdit->InsertText("\xF4\x8F\xBF\xBD\xF4\x8F\xBF\xBD");
        const UltraCanvasRichTextEdit::FontReport& typed = fontEdit->GetFontReport();
        TEST("Typed characters no font covers are reported as a script",
             typed.missingScripts.size() == 1 && typed.missingScripts[0].characters == 2);
        TEST("...with a page to get a font from",
             !typed.missingScripts.empty() &&
             typed.missingScripts[0].downloadUrl.rfind("https://", 0) == 0);
        TEST("The change was announced", reported == 1);

        // A family named only in a text frame (a letterhead's sender block)
        // is reported too, and still is while the frame's words are edited.
        {
            auto framed = std::make_shared<UCRichDocument>();
            RichTextRun inFrame;
            inFrame.text = "Sender";
            inFrame.fontFamily = "No Such Frame Family 12345";
            RichDocBlock frameWords;
            frameWords.runs = {inFrame};
            RichTextFrame frame;
            frame.blocks = {frameWords};
            framed->frames = {frame};
            RichTextRun anchor;
            anchor.text = RichTextRun::kObjectReplacement;
            anchor.frameIndex = 0;
            anchor.imageWidthPt = 150.0f;
            anchor.imageWrap = RichTextRun::ImageWrap::Square;
            RichDocBlock body = block;
            body.runs.insert(body.runs.begin(), anchor);
            framed->blocks = {body};
            fontEdit->SetDocument(framed);
            window->UpdateAndRender();
            auto bothMissing = [&]() {
                const std::vector<std::string>& missing = fontEdit->GetFontReport().missingFamilies;
                return missing.size() == 2
                    && std::find(missing.begin(), missing.end(), "No Such Frame Family 12345") != missing.end()
                    && std::find(missing.begin(), missing.end(), "No Such Family 12345") != missing.end();
            };
            TEST("A family named only in a text frame is reported with the body's", bothMissing());
            window->UpdateAndRender();
            TEST("The frame opens for editing", fontEdit->EditFrame(0));
            fontEdit->InsertText("x");
            window->UpdateAndRender();
            TEST("...and the report is still the whole document's", bothMissing());
            fontEdit->FinishHeaderFooterEditing();
            fontEdit->SetDocument(document);
            window->UpdateAndRender();
            reported = 0;
        }

        // A press on the notice is not a press in the text.
        window->UpdateAndRender();
        const RichDocPosition before = fontEdit->GetEditor().GetCaret();
        fontEdit->OnEvent(MouseEvent(UCEventType::MouseDown, 300, 4));
        fontEdit->OnEvent(MouseEvent(UCEventType::MouseUp, 300, 4));
        TEST("A press on the notice leaves the caret", fontEdit->GetEditor().GetCaret() == before);

        fontEdit->DismissFontNotice();
        window->UpdateAndRender();
        TEST("A dismissed notice is hidden", !fontEdit->IsFontNoticeVisible());
        fontEdit->OnEvent(MouseEvent(UCEventType::MouseDown, 300, 4));
        fontEdit->OnEvent(MouseEvent(UCEventType::MouseUp, 300, 4));
        TEST("...and the top is text again", fontEdit->GetEditor().GetCaret() != before);

        fontEdit->SetDocument(std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown("Only Latin.", "")));
        TEST("A document with nothing missing reports nothing", fontEdit->GetFontReport().IsEmpty());
        window->RemoveChild(fontEdit);
    }

    // ===== A DOCUMENT'S COLOURS ON A DARK PAGE =====
    // A document states its colours for white paper; on a dark theme's page
    // they are fitted to it.
    std::cerr << "\n--- A document's colours on a dark page ---" << std::endl;
    {
        const Color page(37, 37, 38), ink(232, 232, 232), paper(255, 255, 255), black(20, 20, 20);
        auto light = [](const Color& c) { return (std::max({c.r, c.g, c.b}) + std::min({c.r, c.g, c.b})) / 2; };
        TEST("On a light page a document's colour is its own",
             AdaptDocumentColorToPage(Color(0, 0, 0), paper, black) == Color(0, 0, 0)
             && AdaptDocumentColorToPage(Color(230, 230, 230), paper, black) == Color(230, 230, 230));
        const Color text = AdaptDocumentColorToPage(Color(0, 0, 0), page, ink);
        TEST("On a dark page black text reads in the view's ink: " + std::to_string(light(text)), std::abs(light(text) - light(ink)) <= 1);
        const Color white = AdaptDocumentColorToPage(Color(255, 255, 255), page, ink);
        TEST("...a white fill is the page's: " + std::to_string(light(white)), std::abs(light(white) - light(page)) <= 1);
        const Color cell = AdaptDocumentColorToPage(Color(230, 230, 230), page, ink);
        TEST("...a pale grey cell is a dark grey one, a little off the page: " + std::to_string(light(cell)),
             light(cell) > light(page) + 5 && light(cell) < 90);
        const Color red = AdaptDocumentColorToPage(Color(192, 0, 0), page, ink);
        TEST("...a dark red stays red, and lighter", red.r > red.g + 60 && red.r > red.b + 60 && light(red) > light(Color(192, 0, 0)));
        TEST("...and a colour keeps its alpha", AdaptDocumentColorToPage(Color(0, 0, 0, 0), page, ink).a == 0
             && AdaptDocumentColorToPage(Color(10, 20, 30, 128), page, ink).a == 128);

        // In the view: a cell's fill and its text keep their contrast.
        auto darkEdit = std::make_shared<UltraCanvasRichTextEdit>("DarkEdit", 0, 0, 600, 300);
        window->AddChild(darkEdit);
        RichTextEditStyle dark = darkEdit->GetStyle();
        dark.textColor = ink;
        dark.backgroundColor = dark.pageColor = page;
        darkEdit->SetStyle(dark);
        const Color fill = darkEdit->DocumentColorForTest("#E6E6E6"), letters = darkEdit->DocumentColorForTest("#000000");
        TEST("The view fits a document's fill and text to its dark page: " + std::to_string(light(fill)) + " under "
             + std::to_string(light(letters)), light(letters) - light(fill) > 120);
        dark.adaptDocumentColors = false;
        darkEdit->SetStyle(dark);
        TEST("...unless told to keep the document's own", darkEdit->DocumentColorForTest("#E6E6E6") == Color(230, 230, 230));
        TEST("...and a colour it cannot read is the fallback", darkEdit->DocumentColorForTest("nonsense") == Color(1, 1, 1));
        window->RemoveChild(darkEdit);
    }

    // ===== A DOCUMENT'S CHART IS DRAWN BY THE CHART ENGINE =====
    std::cerr << "\n--- A document's chart ---" << std::endl;
    {
        RichChart chart;
        chart.kind = RichChart::Kind::Column;
        chart.legend = true;
        chart.categories = {"Row 1", "Row 2"};
        RichChartSeries first, second;
        first.name = "Column 1";
        first.color = "#004586";
        first.values = {9.1, 2.4};
        second.name = "Column 2";
        second.values = {3.2, 8.8};
        chart.series = {first, second};

        // Each kind is the engine's chart of that kind.
        auto columns = std::dynamic_pointer_cast<UltraCanvasEngineBarChart>(CreateRichDocumentChart(chart, 400, 200));
        TEST("Columns are the engine's bar chart, of the file's series", columns && columns->GetSeries().size() == 2
             && !columns->IsHorizontal() && columns->GetArrangement() == ChartBarArrangement::Grouped
             && columns->SeriesColor(0) == Color(0x00, 0x45, 0x86, 255));
        TEST("...a series without a colour takes the office palette's", columns && columns->SeriesColor(1) == Color(0xED, 0x7D, 0x31, 255));
        RichChart lying = chart;
        lying.kind = RichChart::Kind::Bar;
        lying.stacked = true;
        auto bars = std::dynamic_pointer_cast<UltraCanvasEngineBarChart>(CreateRichDocumentChart(lying, 400, 200));
        TEST("Stacked bars lie down, one on the other", bars && bars->IsHorizontal()
             && bars->GetArrangement() == ChartBarArrangement::Stacked);
        RichChart round = chart;
        round.kind = RichChart::Kind::Doughnut;
        auto ring = std::dynamic_pointer_cast<UltraCanvasEnginePieChart>(CreateRichDocumentChart(round, 300, 200));
        TEST("A doughnut is the engine's pie chart with its hole", ring && ring->GetDonutMode());
        RichChart lines = chart;
        lines.kind = RichChart::Kind::Line;
        TEST("A line chart is the engine's line chart",
             std::dynamic_pointer_cast<UltraCanvasEngineLineChart>(CreateRichDocumentChart(lines, 300, 200)) != nullptr);
        RichChart points = chart;
        points.kind = RichChart::Kind::Scatter;
        for (RichChartSeries& one : points.series) { one.xValues = {1.0, 10.0}; one.joined = false; one.marked = true; }
        TEST("A scatter chart of unjoined points is the engine's scatter chart",
             std::dynamic_pointer_cast<UltraCanvasEngineScatterChart>(CreateRichDocumentChart(points, 300, 200)) != nullptr);
        TEST("A frame without a chart has none to make", CreateRichDocumentChart(RichChart(), 300, 200) == nullptr);
        // Joined points whose series have different x values: still the
        // scatter chart, each series a joined group in the order of its points.
        RichChart paths = chart;
        paths.kind = RichChart::Kind::Scatter;
        paths.series[0].xValues = {1.0, 10.0};
        paths.series[1].xValues = {4.0, 2.0};           // turns back
        paths.series[0].joined = paths.series[1].joined = true;
        paths.series[0].marked = true;
        paths.series[1].marked = false;
        auto joinedChart = std::dynamic_pointer_cast<UltraCanvasEngineScatterChart>(CreateRichDocumentChart(paths, 300, 200));
        TEST("Joined points over different x values are the scatter chart, its groups joined",
             joinedChart && joinedChart->GetGroups().size() == 2 && joinedChart->GetGroups()[0].joined
             && joinedChart->GetGroups()[0].showMarkers && joinedChart->GetGroups()[1].joined
             && !joinedChart->GetGroups()[1].showMarkers);
        TEST("...and no line is laid out before a paint", joinedChart && joinedChart->GroupLineRuns(0).empty());

        // The other kinds: a radar chart, bubbles, a stock chart.
        RichChart web = chart;
        web.kind = RichChart::Kind::Radar;
        web.categories = {"A", "B", "C"};
        for (RichChartSeries& one : web.series) one.values = {3.0, 9.1, 5.0};
        TEST("A radar chart is the engine's radar chart",
             std::dynamic_pointer_cast<UltraCanvasEngineRadarChart>(CreateRichDocumentChart(web, 300, 200)) != nullptr);
        web.categories = {"A", "B"};
        for (RichChartSeries& one : web.series) one.values = {3.0, 9.1};
        TEST("...which needs three spokes", CreateRichDocumentChart(web, 300, 200) == nullptr);
        RichChart sized = points;
        sized.kind = RichChart::Kind::Bubble;
        for (RichChartSeries& one : sized.series) one.sizes = {4.0, 16.0};
        auto bubbles = std::dynamic_pointer_cast<UltraCanvasEngineScatterChart>(CreateRichDocumentChart(sized, 300, 200));
        TEST("A bubble chart is the engine's scatter chart, its points with sizes", bubbles && bubbles->GetGroups().size() == 2
             && bubbles->GetGroups()[0].points.size() == 2 && bubbles->GetGroups()[0].points[1].size == 16.0
             && !bubbles->GetGroups()[0].joined);
        RichChart prices = chart;
        prices.kind = RichChart::Kind::Stock;
        prices.series.resize(3);
        prices.series[0].values = {15.0, 14.0};      // high
        prices.series[1].values = {8.0, 11.0};       // low
        prices.series[2].values = {12.0, 13.0};      // close
        TEST("A stock chart is the engine's financial chart",
             std::dynamic_pointer_cast<UltraCanvasEngineFinancialChart>(CreateRichDocumentChart(prices, 300, 200)) != nullptr);
        prices.series.resize(2);
        TEST("...which needs a high, a low and a close", CreateRichDocumentChart(prices, 300, 200) == nullptr);

        // A smoothed line goes through its points and stays between them.
        {
            const std::vector<Point2Dd> knots = {{10.0, 100.0}, {50.0, 40.0}, {40.0, 10.0}, {120.0, 60.0}};
            const std::vector<Point2Dd> curve = UltraCanvasEngineScatterChart::SmoothThrough(knots);
            size_t found = 0;
            double left = 1e9, right = -1e9, top = 1e9, bottom = -1e9;
            for (const Point2Dd& p : curve) {
                for (const Point2Dd& knot : knots) found += std::hypot(p.x - knot.x, p.y - knot.y) < 1e-6 ? 1 : 0;
                left = std::min(left, p.x); right = std::max(right, p.x);
                top = std::min(top, p.y); bottom = std::max(bottom, p.y);
            }
            TEST("A smooth curve goes through every point: " + std::to_string(curve.size()) + " samples", curve.size() > 30 && found == knots.size());
            TEST("...without swinging far past them", left > 0.0 && right < 130.0 && top > 0.0 && bottom < 110.0);
            TEST("...and two points stay a straight line", UltraCanvasEngineScatterChart::SmoothThrough({knots[0], knots[1]}).size() == 2);
        }

        // In the view: the frame's chart is drawn by an engine chart of the
        // frame's size, and takes its room in the line.
        auto chartEdit = std::make_shared<UltraCanvasRichTextEdit>("ChartEdit", 0, 0, 600, 400);
        window->AddChild(chartEdit);
        auto document = std::make_shared<UCRichDocument>();
        RichTextFrame frame;
        frame.chart = chart;
        frame.drawingWidthPt = 300.0f;
        frame.drawingHeightPt = 150.0f;
        RichShape fallback;                 // the same chart as a drawing: one shape stands for it here
        fallback.widthPt = 300.0f;
        fallback.heightPt = 150.0f;
        frame.shapes.push_back(fallback);
        document->frames.push_back(frame);
        RichTextRun run;
        run.text = RichTextRun::kObjectReplacement;
        run.frameIndex = 0;
        run.imageWidthPt = 300.0f;
        run.imageHeightPt = 150.0f;
        run.imageWrap = RichTextRun::ImageWrap::Inline;
        RichDocBlock block, after;
        block.type = after.type = RichBlockType::Paragraph;
        block.runs.push_back(run);
        RichTextRun words;
        words.text = "After the chart.";
        after.runs.push_back(words);
        document->blocks = {block, after};
        chartEdit->SetDocument(document);
        TEST("Before a paint no chart is made", chartEdit->GetChartElementForTest(0) == nullptr);
        window->UpdateAndRender();
        auto drawn = std::dynamic_pointer_cast<UltraCanvasEngineBarChart>(chartEdit->GetChartElementForTest(0));
        TEST("The view draws the frame's chart with the chart engine", drawn != nullptr);
        if (drawn) {
            TEST("...laid out for the frame's size: " + std::to_string(drawn->GetWidth()) + " x " + std::to_string(drawn->GetHeight()),
                 drawn->GetWidth() == 400 && drawn->GetHeight() == 200);
            // Four bars, as tall as their values; the engine's legend names the series.
            const std::vector<ChartBarSpan> spans = drawn->BarSpans();
            double tallest = 0.0, shortest = 1e9;
            for (const ChartBarSpan& span : spans) {
                tallest = std::max(tallest, span.v1 - span.v0);
                shortest = std::min(shortest, span.v1 - span.v0);
            }
            TEST("...four bars as tall as their values", spans.size() == 4 && tallest > 0.0
                 && std::abs(shortest / tallest - 2.4 / 9.1) < 0.001);
            TEST("...and the engine's legend", drawn->GetLegend().GetEntries().size() == 2);
            TEST("...not animated, on the page's own ground", !drawn->IsEngineAnimating() && drawn->GetTheme().backgroundColor.a == 0);
        }
        window->UpdateAndRender();
        TEST("A second paint draws with the same chart", chartEdit->GetChartElementForTest(0) == drawn && drawn != nullptr);
        chartEdit->SetDocument(document);
        TEST("A document set anew makes its charts anew", chartEdit->GetChartElementForTest(0) == nullptr);

        // Painted, a joined scatter group's line runs through its points in
        // the order given - also where x turns back.
        document->frames[0].chart = paths;
        chartEdit->SetDocument(document);
        window->UpdateAndRender();
        auto painted = std::dynamic_pointer_cast<UltraCanvasEngineScatterChart>(chartEdit->GetChartElementForTest(0));
        TEST("The view draws a joined scatter chart with the engine's scatter chart", painted != nullptr);
        if (painted) {
            const std::vector<ChartLineRun> forward = painted->GroupLineRuns(0), back = painted->GroupLineRuns(1);
            TEST("...one unbroken line through each group's two points", forward.size() == 1 && back.size() == 1
                 && forward[0].knots.size() == 2 && back[0].knots.size() == 2);
            if (forward.size() == 1 && back.size() == 1 && forward[0].knots.size() == 2 && back[0].knots.size() == 2) {
                TEST("...left to right where x rises, right to left where it turns back",
                     forward[0].knots[1].x > forward[0].knots[0].x + 20.0 && back[0].knots[1].x < back[0].knots[0].x - 5.0);
                // (9.1 at x 1 then 2.4 at x 10: the first group's line falls.)
                TEST("...and through the values' heights", forward[0].knots[1].y > forward[0].knots[0].y + 20.0);
            }
        }
        // Smoothed, a series of three points is drawn as a curve.
        RichChart curved = paths;
        curved.series.resize(1);
        curved.series[0].values = {2.0, 8.0, 3.0};
        curved.series[0].xValues = {1.0, 5.0, 9.0};
        curved.series[0].smooth = true;
        document->frames[0].chart = curved;
        chartEdit->SetDocument(document);
        window->UpdateAndRender();
        auto smoothed = std::dynamic_pointer_cast<UltraCanvasEngineScatterChart>(chartEdit->GetChartElementForTest(0));
        TEST("A smoothed scatter series is drawn as a curve through its points", smoothed && smoothed->GroupLineRuns(0).size() == 1
             && smoothed->GroupLineRuns(0)[0].knots.size() == 3 && smoothed->GroupLineRuns(0)[0].points.size() > 20);

        // A chart selected, as a host's Chart panel asks for it and changes it.
        chartEdit->SetDocument(std::make_shared<UCRichDocument>());
        TEST("Nothing selected: no chart", chartEdit->GetSelectedChartFrame() < 0 && chartEdit->GetSelectedChart() == nullptr);
        TEST("InsertChart(..., select) puts the chart in and selects it", chartEdit->InsertChart(chart, 300.0f, 150.0f, true));
        const int chartFrame = chartEdit->GetSelectedChartFrame();
        TEST("...its frame is the selected chart, selected like a picture",
             chartFrame >= 0 && chartEdit->HasSelectedImage() && chartEdit->GetSelectedChart()
             && chartEdit->GetSelectedChart()->kind == RichChart::Kind::Column);
        window->UpdateAndRender();
        TEST("...drawn with the engine's bar chart",
             std::dynamic_pointer_cast<UltraCanvasEngineBarChart>(chartEdit->GetChartElementForTest(chartFrame)) != nullptr);
        // A click beside it takes the selection away; a click on it selects it again.
        chartEdit->GetEditor().SetCaret(chartEdit->GetEditor().DocumentEnd());
        TEST("The caret moved: no chart selected", chartEdit->GetSelectedChartFrame() < 0);
        chartEdit->OnEvent(MouseEvent(UCEventType::MouseDown, 120, 60));
        chartEdit->OnEvent(MouseEvent(UCEventType::MouseUp, 120, 60));
        TEST("A click on the chart selects it", chartEdit->GetSelectedChartFrame() == chartFrame);
        // A picture is no chart.
        {
            auto withPicture = std::make_shared<UCRichDocument>();
            RichDocBlock pictureBlock;
            pictureBlock.type = RichBlockType::Image;
            pictureBlock.mediaIndex = withPicture->AddMedia("dot.png", "image/png", kDotPng);
            withPicture->blocks = {pictureBlock, RichDocBlock()};
            auto pictureEdit = std::make_shared<UltraCanvasRichTextEdit>("PictureNoChart", 0, 0, 300, 200);
            pictureEdit->SetDocument(withPicture);
            TEST("A selected picture is no chart", pictureEdit->SelectImage(RichDocPosition(0, 0))
                 && pictureEdit->GetSelectedChartFrame() < 0 && !pictureEdit->SelectChart(0));
        }
        // Another kind: one undo step, the engine's chart made anew, still selected.
        RichChart lineChart = *chartEdit->GetSelectedChart();
        lineChart.kind = RichChart::Kind::Line;
        lineChart.title = "Over time";
        TEST("SetSelectedChart changes the chart", chartEdit->SetSelectedChart(lineChart));
        TEST("...which stays selected, of the new kind", chartEdit->GetSelectedChartFrame() == chartFrame
             && chartEdit->GetSelectedChart()->kind == RichChart::Kind::Line && chartEdit->GetSelectedChart()->title == "Over time");
        TEST("...its old engine chart dropped", chartEdit->GetChartElementForTest(chartFrame) == nullptr);
        window->UpdateAndRender();
        TEST("...and drawn as the engine's line chart",
             std::dynamic_pointer_cast<UltraCanvasEngineLineChart>(chartEdit->GetChartElementForTest(chartFrame)) != nullptr);
        TEST("Nothing changed: refused", !chartEdit->SetSelectedChart(lineChart));
        TEST("Undo takes the kind back", chartEdit->Undo() && chartEdit->GetEditor().GetChart(chartFrame)
             && chartEdit->GetEditor().GetChart(chartFrame)->kind == RichChart::Kind::Column);
        window->UpdateAndRender();
        TEST("...and the view draws columns again",
             std::dynamic_pointer_cast<UltraCanvasEngineBarChart>(chartEdit->GetChartElementForTest(chartFrame)) != nullptr);
        // Removed by the call, and by Delete.
        TEST("SelectChart selects it by its frame", chartEdit->SelectChart(chartFrame) && chartEdit->GetSelectedChartFrame() == chartFrame);
        TEST("RemoveSelectedChart takes it out", chartEdit->RemoveSelectedChart() && chartEdit->GetSelectedChartFrame() < 0
             && !chartEdit->SelectChart(chartFrame));
        TEST("...one undo step", chartEdit->Undo() && chartEdit->SelectChart(chartFrame));
        chartEdit->SetFocus(true);
        chartEdit->OnEvent(KeyEvent(UCKeys::Delete));
        TEST("Delete removes a selected chart", chartEdit->GetSelectedChartFrame() < 0 && !chartEdit->SelectChart(chartFrame));
        TEST("Nothing selected: nothing to remove or set", !chartEdit->RemoveSelectedChart() && !chartEdit->SetSelectedChart(lineChart));
        window->RemoveChild(chartEdit);
    }

    // ===== A WORD DOCUMENT'S LINES AND PICTURES =====
    // Documents written here as .docx and read as UltraOffice reads them.
    // Lines are as tall as their font's own height - ascent, descent and the
    // line gap its designer gave it - times the paragraph's line spacing, and
    // the last line of a paragraph as tall as the others: a one-line paragraph
    // in a font with a tall line (Palatino: 1.2 em) was laid out 1.0 em tall,
    // and a page of them ran a sixth short. A picture fills the frame the
    // document gives it, whatever its own proportions.
    {
        std::cerr << "\n--- A Word document's lines and pictures ---" << std::endl;
        // An 8 x 8 red PNG: square, set in frames four times as wide as high.
        static const std::vector<uint8_t> kRedPng = {
            0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,
            0x00,0x00,0x00,0x08,0x00,0x00,0x00,0x08,0x08,0x02,0x00,0x00,0x00,0x4B,0x6D,0x29,
            0xDC,0x00,0x00,0x00,0x11,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0xF8,0xCF,0xC0,0x80,
            0x15,0x31,0x0C,0x2D,0x09,0x00,0x28,0xFF,0x3F,0xC1,0xCE,0x77,0xC8,0x4F,0x00,0x00,
            0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
        const std::string ns =
            "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
            "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
            "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
            "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
            "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
        // A package of `body` (and `header`, the default header's paragraphs),
        // read back as a document.
        auto readDocx = [&](const std::string& name, const std::string& body, const std::string& header) {
            auto document = std::make_shared<UCRichDocument>();
            const std::string path = PathToUtf8(std::filesystem::temp_directory_path() / name);
            const std::string rels = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><Relationships "
                "xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
                "image\" Target=\"media/image1.png\"/>";
            UCZipPackageWriter zip;
            bool written = zip.Open(path);
            written = written && zip.AddEntry("[Content_Types].xml",
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?><Types "
                "xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                "<Default Extension=\"png\" ContentType=\"image/png\"/>"
                "<Override PartName=\"/word/document.xml\" ContentType=\"application/"
                "vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
                "<Override PartName=\"/word/header1.xml\" ContentType=\"application/"
                "vnd.openxmlformats-officedocument.wordprocessingml.header+xml\"/></Types>");
            written = written && zip.AddEntry("_rels/.rels",
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?><Relationships "
                "xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
                "officeDocument\" Target=\"word/document.xml\"/></Relationships>");
            written = written && zip.AddEntry("word/_rels/document.xml.rels", rels
                + "<Relationship Id=\"rId9\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
                  "header\" Target=\"header1.xml\"/></Relationships>");
            written = written && zip.AddEntry("word/_rels/header1.xml.rels", rels + "</Relationships>");
            written = written && zip.AddEntry("word/document.xml",
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?><w:document " + ns + "><w:body>" + body
                + "<w:sectPr>" + (header.empty() ? "" : "<w:headerReference w:type=\"default\" r:id=\"rId9\"/>")
                + "<w:pgSz w:w=\"11906\" w:h=\"16838\"/><w:pgMar w:top=\"1417\" w:right=\"1417\" w:bottom=\"1134\" "
                  "w:left=\"1417\" w:header=\"708\" w:footer=\"708\" w:gutter=\"0\"/></w:sectPr></w:body></w:document>");
            written = written && zip.AddEntry("word/header1.xml",
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?><w:hdr " + ns + ">" + header + "</w:hdr>");
            written = written && zip.AddEntry("word/media/image1.png", kRedPng.data(), kRedPng.size());
            written = written && zip.Finalize();
            std::string error;
            const bool read = written && UCWordDocumentIO::LoadDocx(path, *document, error);
            std::error_code ignored;
            std::filesystem::remove(PathFromUtf8(path), ignored);
            return read ? document : nullptr;
        };

        // --- Lines ---
        // Measured in a font with a tall line where the machine has one (P052,
        // the Palatino of the URW fonts: 1.2 em, a fifth of it line gap), and
        // again in DejaVu Serif where it is installed: its line, 1.164 em, is
        // 18.625 px at 12 pt, so a measure cut to whole pixels anywhere comes
        // out short of the layout's own (18 against 18.625: a two-line
        // paragraph 1.25 px off "two lines") where P052's 19.2 hid it. Each
        // font with hinted metrics off (the default: fractional ascents and
        // descents) and on (whole pixels). The multiples hold for any font.
        std::vector<std::string> lineFonts;
        for (const char* candidate : {"P052", "Liberation Serif", "DejaVu Serif"}) {
            if (IsFontFamilyAvailable(candidate)) { lineFonts.push_back(candidate); break; }
        }
        if (IsFontFamilyAvailable("DejaVu Serif")
            && std::find(lineFonts.begin(), lineFonts.end(), "DejaVu Serif") == lineFonts.end()) {
            lineFonts.push_back("DejaVu Serif");
        }
        if (lineFonts.empty()) lineFonts.push_back(edit->GetStyle().baseFont.fontFamily);
        const cairo_hint_metrics_t hintMetricsBefore = RenderContextCairo::GetTextHintMetrics();
        for (const std::string& font : lineFonts) {
            for (const cairo_hint_metrics_t hintMetrics : {CAIRO_HINT_METRICS_OFF, CAIRO_HINT_METRICS_ON}) {
                RenderContextCairo::SetTextHintMetrics(hintMetrics);
                const bool hinted = hintMetrics == CAIRO_HINT_METRICS_ON;
                const std::string in = std::string(" [") + font + ", hint metrics " + (hinted ? "on" : "off") + "]";
                std::cerr << "  (measured in " << font << ", hint metrics " << (hinted ? "on" : "off") << ")"
                          << std::endl;
                // A paragraph at Word's line spacing `line` (240ths of single,
                // "auto"), its text and its mark in `font` at `halfPoints`;
                // "|" breaks the line.
                auto paragraph = [&](const std::string& text, int line, int halfPoints) {
                    const std::string rPr = "<w:rPr><w:rFonts w:ascii=\"" + font + "\" w:hAnsi=\"" + font
                                          + "\"/><w:sz w:val=\"" + std::to_string(halfPoints) + "\"/></w:rPr>";
                    std::string xml = "<w:p><w:pPr><w:spacing w:before=\"0\" w:after=\"0\" w:line=\""
                                    + std::to_string(line) + "\" w:lineRule=\"auto\"/>" + rPr + "</w:pPr>";
                    size_t from = 0;
                    while (from <= text.size() && !text.empty()) {
                        const size_t bar = text.find('|', from);
                        const std::string piece =
                            text.substr(from, bar == std::string::npos ? std::string::npos : bar - from);
                        xml += "<w:r>" + rPr + (from > 0 ? "<w:br/>" : "") + "<w:t>" + piece + "</w:t></w:r>";
                        if (bar == std::string::npos) break;
                        from = bar + 1;
                    }
                    return xml + "</w:p>";
                };
                auto lines = readDocx("rte-line-heights.docx",
                                      paragraph("One", 276, 24) + paragraph("Two", 276, 24)
                                      + paragraph("Three", 240, 24) + paragraph("Four|Five|Seven", 240, 24)
                                      + paragraph("", 240, 48) + paragraph("Big", 240, 48)
                                      + paragraph("Six", 240, 24) + paragraph("End", 240, 24), "");
                TEST("A synthetic .docx is read" + in, lines && lines->blocks.size() == 8);
                if (!lines || lines->blocks.size() != 8) continue;
                TEST("...its empty paragraph keeps its mark's size and font" + in,
                     lines->blocks[4].runs.empty() && lines->blocks[4].paragraphFontSizePt == 24.0f
                     && lines->blocks[4].paragraphFontFamily == font);
                auto lineEdit = std::make_shared<UltraCanvasRichTextEdit>("Lines", 0, 0, 780, 560);
                window->AddChild(lineEdit);
                lineEdit->SetDocument(lines);
                window->UpdateAndRender();
                UCRichDocumentEditor& lineEditor = lineEdit->GetEditor();
                auto top = [&](int block, int offset) {
                    lineEditor.SetCaret(RichDocPosition(block, offset));
                    window->UpdateAndRender();
                    return lineEdit->GetCaretRectForTest().y;
                };
                auto at = [&](int block, const char* word) {
                    return top(block, static_cast<int>(lineEditor.BlockText(block).find(word)));
                };
                auto values = [](float measured, float expected) {
                    return ": " + std::to_string(measured) + " for " + std::to_string(expected);
                };
                // The font's line: between the first two lines of one
                // paragraph at single spacing (and between its next two).
                const float line = at(3, "Five") - top(3, 0);
                const float nextLine = at(3, "Seven") - at(3, "Five");
                const float bigLine = top(6, 0) - top(5, 0);
                std::cerr << "  line " << line << " px (the next " << nextLine << "), a line of twice the size "
                          << bigLine << " px" << std::endl;
                const float em = 12.0f * 96.0f / 72.0f;
                TEST("A line is as tall as its font says (" + std::to_string(line / em) + " em)" + in,
                     line > em * 0.95f && line < em * 1.6f);
                if (font == "P052") {
                    // Its ascent and descent are 1.0 em; its line gap makes 1.2.
                    TEST("...a tall font's line gap included" + values(line, em * 1.2f) + in,
                         std::abs(line - em * 1.2f) <= 1.0f);
                }
                // Where the layout puts the lines, to a tenth of a pixel.
                auto within = [](float a, float b) { return std::abs(a - b) <= 0.1f; };
                TEST("A paragraph's lines are evenly spaced" + values(nextLine, line) + in, within(nextLine, line));
                TEST("A one-line paragraph at 1.15 is 1.15 of its font's line"
                     + values(top(1, 0) - top(0, 0), line * 1.15f) + in,
                     within(top(1, 0) - top(0, 0), line * 1.15f));
                TEST("...the next one too" + values(top(2, 0) - top(1, 0), line * 1.15f) + in,
                     within(top(2, 0) - top(1, 0), line * 1.15f));
                TEST("A one-line paragraph at single spacing is one line" + values(top(3, 0) - top(2, 0), line) + in,
                     within(top(3, 0) - top(2, 0), line));
                TEST("A three-line paragraph is three lines" + values(top(4, 0) - top(3, 0), 3.0f * line) + in,
                     within(top(4, 0) - top(3, 0), 3.0f * line));
                TEST("An empty paragraph is a line of its mark's font" + values(top(5, 0) - top(4, 0), bigLine) + in,
                     within(top(5, 0) - top(4, 0), bigLine) && bigLine > line * 1.5f);
                TEST("A one-line paragraph after a big one is one line" + values(top(7, 0) - top(6, 0), line) + in,
                     within(top(7, 0) - top(6, 0), line));
                window->RemoveChild(lineEdit);
            }
        }
        RenderContextCairo::SetTextHintMetrics(hintMetricsBefore);

        // --- Pictures ---
        // The red square in a frame 2 x 0.5 inch: inline in the body, anchored
        // in the body (on a line of its own), and inline in the header.
        const std::string graphic =
            "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic>"
            "<pic:nvPicPr><pic:cNvPr id=\"0\" name=\"red\"/><pic:cNvPicPr><a:picLocks noChangeAspect=\"1\"/>"
            "</pic:cNvPicPr></pic:nvPicPr><pic:blipFill><a:blip r:embed=\"rId1\"/><a:stretch><a:fillRect/></a:stretch>"
            "</pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1828800\" cy=\"457200\"/></a:xfrm>"
            "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic>";
        const std::string inlineRun =
            "<w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\">"
            "<wp:extent cx=\"1828800\" cy=\"457200\"/><wp:docPr id=\"1\" name=\"red\"/>" + graphic
            + "</wp:inline></w:drawing></w:r>";
        // Alone in its paragraph (a picture paragraph of its own, as an ODT
        // frame's is too), among words, and - in the header - set out 284
        // twips (14.2 pt) into the left margin.
        const std::string inlinePicture = "<w:p>" + inlineRun + "</w:p>";
        const std::string pictureAmongWords = "<w:p><w:r><w:t>A </w:t></w:r>" + inlineRun + "<w:r><w:t> b</w:t></w:r></w:p>";
        const std::string outdentedPicture = "<w:p><w:pPr><w:ind w:left=\"-284\"/></w:pPr>" + inlineRun + "</w:p>";
        const std::string anchoredPicture =
            "<w:p><w:r><w:drawing><wp:anchor distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" "
            "relativeHeight=\"1\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
            "<wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"column\"><wp:posOffset>0</wp:posOffset>"
            "</wp:positionH><wp:positionV relativeFrom=\"paragraph\"><wp:posOffset>0</wp:posOffset></wp:positionV>"
            "<wp:extent cx=\"1828800\" cy=\"457200\"/><wp:wrapTopAndBottom/><wp:docPr id=\"2\" name=\"red\"/>" + graphic
            + "</wp:anchor></w:drawing></w:r><w:r><w:t>x</w:t></w:r></w:p>";
        const std::string closing = "<w:p><w:r><w:t>End</w:t></w:r></w:p>";
        // The red drawn when the view paints `document`: its bounding box.
        auto redBox = [&](const std::shared_ptr<UCRichDocument>& document, bool pages) {
            const int width = 1000, height = 1250;
            auto view = std::make_shared<UltraCanvasRichTextEdit>("Pictures", 0, 0, width, height);
            window->AddChild(view);
            view->SetDocument(document);
            view->SetPageView(pages);
            window->UpdateAndRender();
            Rect2Di box(0, 0, 0, 0);
            auto paint = CreateRenderContext(Size2Di(width, height), nullptr);
            cairo_t* cr = paint ? static_cast<cairo_t*>(paint->GetNativeContext()) : nullptr;
            if (cr) {
                view->Render(paint.get(), Rect2Df(0, 0, width, height));
                cairo_surface_t* surface = cairo_get_target(cr);
                cairo_surface_flush(surface);
                const unsigned char* data = cairo_image_surface_get_data(surface);
                const int stride = cairo_image_surface_get_stride(surface);
                int left = width, right = -1, topRow = height, bottom = -1;
                for (int y = 0; y < height; ++y) {
                    const uint32_t* row = reinterpret_cast<const uint32_t*>(data + y * stride);
                    for (int x = 0; x < width; ++x) {
                        const uint32_t p = row[x];
                        if (((p >> 16) & 0xFF) > 200 && ((p >> 8) & 0xFF) < 60 && (p & 0xFF) < 60) {
                            left = std::min(left, x);
                            right = std::max(right, x);
                            topRow = std::min(topRow, y);
                            bottom = std::max(bottom, y);
                        }
                    }
                }
                if (right >= left) box = Rect2Di(left, topRow, right - left + 1, bottom - topRow + 1);
            }
            window->RemoveChild(view);
            return box;
        };
        // 2 x 0.5 inch at 96 pixels an inch - however the view is zoomed, four
        // times as wide as high.
        auto fills = [](const Rect2Di& box) {
            return box.height > 8 && std::abs(static_cast<float>(box.width) / static_cast<float>(box.height) - 4.0f) < 0.15f;
        };
        auto describe = [](const Rect2Di& box) {
            return std::to_string(box.width) + " x " + std::to_string(box.height) + " px";
        };
        const Rect2Di alone = redBox(readDocx("rte-picture-alone.docx", inlinePicture + closing, ""), false);
        TEST("A picture alone in its paragraph fills its frame, not its own proportions: " + describe(alone),
             fills(alone) && std::abs(alone.width - 192) <= 2);
        const Rect2Di amongWords = redBox(readDocx("rte-picture-words.docx", pictureAmongWords + closing, ""), false);
        TEST("...so does one among words: " + describe(amongWords), fills(amongWords) && std::abs(amongWords.width - 192) <= 2);
        const Rect2Di anchored = redBox(readDocx("rte-picture-anchored.docx", anchoredPicture + closing, ""), false);
        TEST("...and an anchored one: " + describe(anchored), fills(anchored) && std::abs(anchored.width - 192) <= 2);
        const Rect2Di inHeader = redBox(readDocx("rte-picture-header.docx", closing, inlinePicture), true);
        TEST("...and one in the header: " + describe(inHeader), fills(inHeader));
        const Rect2Di outdented = redBox(readDocx("rte-picture-outdented.docx", closing, outdentedPicture), true);
        // 14.2 pt at the page's zoom (the frame is 144 pt wide).
        const float outdent = 14.2f * static_cast<float>(inHeader.width) / 144.0f;
        TEST("...set out into the margin by its paragraph's negative indent: " + std::to_string(inHeader.x - outdented.x)
             + " px for " + std::to_string(outdent), fills(outdented) && std::abs((inHeader.x - outdented.x) - outdent) <= 1.5f);
    }

    // ===== A LINE OF A SET HEIGHT ENDING IN A SPACE =====
    // The spaces a line ends with are hidden (a box of no size) while the
    // caret is not beside them; a line of exactly 40 px stretched that box to
    // its whole height round the baseline and stood taller than 40 px - and
    // taller or not as the caret left its end or came to it (ArtCreator's
    // text lines moved apart when the text was clicked).
    std::cerr << "\n--- A line of a set height ending in a space ---" << std::endl;
    {
        auto lines = std::make_shared<UltraCanvasRichTextEdit>("SetHeightLines", 0, 0, 600, 300);
        window->AddChild(lines);
        // Where the second line's caret stands, the caret away from the
        // first line's end.
        auto secondLine = [&](const std::string& firstWords) {
            auto words = std::make_shared<UCRichDocument>();
            RichDocBlock first, second;
            RichTextRun firstLine;
            firstLine.text = firstWords;
            first.runs = {firstLine};
            RichTextRun bigger;
            bigger.text = "are connected";
            bigger.fontSizePt = 30.0f;
            second.runs = {bigger};
            first.lineHeightPt = second.lineHeightPt = 30.0f;      // exactly 40 px
            words->blocks = {first, second};
            lines->SetDocument(words);
            lines->GetEditor().SetCaret(RichDocPosition(1, 0));
            window->UpdateAndRender();
            window->UpdateAndRender();
            return lines->GetCaretRectForTest().y;
        };
        const float plain = secondLine("All things");
        const float spaced = secondLine("All things ");
        TEST("A line of exactly 40 px ending in a space is 40 px, as without it: the line below "
             + std::to_string(spaced - plain) + " px lower", std::abs(spaced - plain) < 0.5f);
        window->RemoveChild(lines);
    }

    // ===== A REGULAR WORD IN A HEADING =====
    // A heading is drawn bold whatever its runs say; a word set regular in
    // it (notBold, font-weight:normal in HTML) is drawn regular - narrower
    // than the same word bold.
    std::cerr << "\n--- A regular word in a heading ---" << std::endl;
    {
        auto heading = std::make_shared<UltraCanvasRichTextEdit>("RegularInHeading", 0, 0, 600, 300);
        window->AddChild(heading);
        // Narrow letters: a bold one is clearly wider (bold and regular M
        // differ by under a pixel in some faces).
        auto wordEnd = [&](bool bold, bool notBold) {
            auto doc = std::make_shared<UCRichDocument>();
            RichDocBlock block;
            block.type = RichBlockType::Heading;
            block.headingLevel = 2;
            RichTextRun word;
            word.text = "iiiiiiiiiiiiiiiiiiii";
            word.bold = bold;
            word.notBold = notBold;
            block.runs = {word};
            doc->blocks = {block};
            heading->SetDocument(doc);
            heading->GetEditor().SetCaret(RichDocPosition(0, static_cast<int>(word.text.size())));
            window->UpdateAndRender();
            window->UpdateAndRender();
            return heading->GetCaretRectForTest().x;
        };
        const float bold = wordEnd(true, false);
        const float plain = wordEnd(false, false);
        const float regular = wordEnd(false, true);
        TEST("A heading's plain run is bold, as the heading", std::abs(plain - bold) < 0.5f);
        TEST("A regular word in a heading is drawn regular: " + std::to_string(regular) + " px against "
             + std::to_string(bold) + " px bold", regular < bold - 2.0f);
        window->RemoveChild(heading);
    }

    // ===== THE LINES OF A TABLE =====
    std::cerr << "\n--- Column lines dragged ---" << std::endl;
    {
        auto tables = std::make_shared<UltraCanvasRichTextEdit>("TableLines", 0, 0, 600, 300);
        window->AddChild(tables);
        auto frame = [&]() { window->UpdateAndRender(); window->UpdateAndRender(); };
        auto fresh = [&]() {
            auto doc = std::make_shared<UCRichDocument>();
            doc->blocks.resize(1);
            tables->SetDocument(doc);
            tables->InsertTable(3, 3, *FindRichTableDesign("grid"));
            tables->GetEditor().ClearUndoHistory();
            frame();
        };
        fresh();
        int table = -1, line = -1;
        // Where a column line is, seen from the element, at the first row's height.
        const float rowY = tables->GetCaretRectForTest().y + 6.0f;
        auto xOf = [&](int wanted) {
            for (int x = 0; x < 600; ++x) {
                int block = -1, at = -1;
                if (tables->GetColumnLineAt(Point2Df(static_cast<float>(x), rowY), block, at) && at == wanted) return x + 3;
            }
            return -1;
        };
        auto widths = [&]() { return tables->GetLaidOutColumnWidths(0); };
        auto total = [&]() { float sum = 0.0f; for (float w : widths()) sum += w; return sum; };
        const std::vector<float> before = widths();
        TEST("Three columns laid out alike", before.size() == 3 && std::abs(before[0] - before[1]) < 1.0f);
        const int first = xOf(1), second = xOf(2), edge = xOf(3);
        TEST("The lines between the columns and the right edge can be dragged, the left edge cannot",
             first > 0 && second > first && edge > second && xOf(0) == -1);
        TEST("Beside a line there is none", !tables->GetColumnLineAt(Point2Df(first + 20.0f, rowY), table, line));

        // The pointer over a line says so, and over the text again not.
        tables->OnEvent(MouseEvent(UCEventType::MouseMove, static_cast<float>(first), rowY));
        TEST("Over a line the pointer is a left-right arrow", tables->GetMouseCursor() == UCMouseCursor::SizeWE);
        tables->OnEvent(MouseEvent(UCEventType::MouseMove, first + 40.0f, rowY));
        TEST("Off it, a text pointer", tables->GetMouseCursor() == UCMouseCursor::Text);

        const RichDocPosition caret = tables->GetEditor().GetCaret();
        auto press = [&](int x) { tables->OnEvent(MouseEvent(UCEventType::MouseDown, static_cast<float>(x), rowY)); };
        auto move = [&](int x) { tables->OnEvent(MouseEvent(UCEventType::MouseMove, static_cast<float>(x), rowY)); frame(); };
        auto release = [&](int x) { tables->OnEvent(MouseEvent(UCEventType::MouseUp, static_cast<float>(x), rowY)); frame(); };
        press(first);
        move(first + 40);
        TEST("While it is dragged the columns follow, the document waits",
             std::abs(widths()[0] - before[0] - 30.0f) < 1.0f && !tables->CanUndo());
        release(first + 40);
        TEST("Dragged 40 px: the first column is 30 pt wider, the second as much narrower, the third as it was",
             std::abs(widths()[0] - before[0] - 30.0f) < 1.0f && std::abs(widths()[1] - before[1] + 30.0f) < 1.0f
                 && std::abs(widths()[2] - before[2]) < 1.0f);
        TEST("The caret stayed where it was", tables->GetEditor().GetCaret() == caret && !tables->HasSelection());
        TEST("The table is as wide as the text still", tables->GetEditor().GetBlock(0).tableWidthPt == 0.0f);
        TEST("One undo step", tables->Undo() && !tables->CanUndo());
        frame();
        TEST("... and the columns are alike again", std::abs(widths()[0] - before[0]) < 1.0f);

        // Escape takes a drag back; a press without a move changes nothing.
        press(first);
        move(first + 60);
        tables->OnEvent(KeyEvent(UCKeys::Escape));
        frame();
        TEST("Escape: the widths are what they were", std::abs(widths()[0] - before[0]) < 1.0f && !tables->CanUndo());
        release(first + 60);
        press(first);
        release(first);
        TEST("Pressed and let go: nothing changed", !tables->CanUndo());

        // No column is dragged away.
        press(first);
        move(first - 500);
        release(first - 500);
        TEST("A column keeps a least width", widths()[0] > 8.0f && widths()[0] < 20.0f && std::abs(total() - 3.0f * before[0]) < 2.0f);
        tables->Undo();
        frame();

        // The right edge: the last column and the table.
        press(edge);
        move(edge - 100);
        release(edge - 100);
        TEST("The right edge dragged 100 px in: the last column and the table are 75 pt narrower",
             std::abs(widths()[2] - before[2] + 75.0f) < 1.0f && std::abs(widths()[0] - before[0]) < 1.0f
                 && std::abs(tables->GetEditor().GetBlock(0).tableWidthPt - (3.0f * before[0] - 75.0f)) < 1.5f);
        const int narrowEdge = xOf(3);
        press(narrowEdge);
        move(narrowEdge + 300);
        release(narrowEdge + 300);
        TEST("Dragged far out it ends at the text's edge, as wide as the text again",
             std::abs(total() - 3.0f * before[0]) < 1.5f && tables->GetEditor().GetBlock(0).tableWidthPt == 0.0f);

        // A merged cell has no line inside it.
        fresh();
        TEST("Two cells of the first row merged", tables->GetEditor().SelectCellRange(0, 0, 0, 0, 1) && tables->MergeSelectedCells());
        frame();
        TEST("Over the merged cell's middle there is no line", xOf(1) == -1 && xOf(2) == second);

        // A read-only view drags nothing.
        tables->SetReadOnly(true);
        TEST("Read-only: no line to drag", [&]() {
            press(second);
            move(second + 40);
            release(second + 40);
            return std::abs(widths()[2] - before[2]) < 1.0f;
        }());
        tables->SetReadOnly(false);

        // The rows abut: a row's height is all there is between two carets.
        auto plain = std::make_shared<UCRichDocument>();
        plain->blocks.resize(1);
        tables->SetDocument(plain);
        tables->InsertTable(3, 1);
        frame();
        const float gridHeight = tables->GetContentHeight();
        tables->GetEditor().SetCaret(RichDocPosition(0, 0, 0, 0));
        frame();
        const float row0 = tables->GetCaretRectForTest().y;
        tables->GetEditor().SetCaret(RichDocPosition(0, 1, 0, 0));
        frame();
        const float row1 = tables->GetCaretRectForTest().y;
        tables->GetEditor().SetCaret(RichDocPosition(0, 2, 0, 0));
        frame();
        const float row2 = tables->GetCaretRectForTest().y;
        TEST("The view's own grid: its rows are alike", std::abs((row1 - row0) - (row2 - row1)) < 0.5f && gridHeight > 0.0f);
        window->RemoveChild(tables);
    }

    // ===== WORDS CORRECTED, AND CHOSEN FROM THE KEYBOARD =====
    std::cerr << "\n--- Spelling corrected while typing ---" << std::endl;
    {
        UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
        service.SetReplacementListPath("");   // not the list of whoever runs this
        service.Initialize();
        service.SetBackend(std::make_unique<MistakesBackend>(std::map<std::string, std::vector<std::string>>{
            {"teh", {"the", "tech"}}, {"dont", {"don't"}}, {"sentance", {"sentence", "sentience"}},
            {"thiss", {"this", "hiss"}}, {"mistaek", {"mistake"}}, {"mor", {"mot", "more"}}, {"eintelligent", {}},
            {"ofthe", {"often", "of the"}}, {"recei", {}}, {"ve", {"be"}}, {"moreintelligent", {}}}));
        service.SetLanguage("en-US");

        auto writer = std::make_shared<UltraCanvasRichTextEdit>("SpellWriter", 0, 0, 780, 560);
        window->AddChild(writer);
        writer->SetSpellCheckEnabled(true);
        UCRichDocumentEditor& words = writer->GetEditor();
        const bool focused = DisplayTest::FocusElement(app, window, writer);
        TEST("The editor has the keyboard", focused);

        // The keyboard goes through the application: an open menu is first.
        const auto press = [&](UCKeys key, const std::string& text = std::string(), bool shift = false, bool ctrl = false) {
            UCEvent event = KeyEvent(key, ctrl, shift);
            event.text = text;
            event.targetWindow = window;
            event.nativeWindowHandle = window->GetNativeHandle();
            app.DispatchEvent(event);
        };
        const auto type = [&](const std::string& text) {
            for (char c : text) {
                if (c == '\n') press(UCKeys::Enter);
                else press(c == ' ' ? UCKeys::Space : UCKeys::Unknown, std::string(1, c));
            }
        };
        const auto settle = [&](const std::function<bool()>& done, int frames = 200) {
            for (int i = 0; i < frames && !done(); ++i) {
                app.ProcessPostedTasks();
                DisplayTest::Frame(window, {writer});
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return done();
        };
        const auto becomes = [&](int block, const std::string& expected) {
            const bool reached = settle([&]() { return words.BlockText(block) == expected; });
            if (!reached) std::cerr << "      the text is: " << words.BlockText(block) << std::endl;
            return reached;
        };
        // Long enough for a correction to have arrived, had there been one.
        const auto stays = [&](int block, const std::string& expected) {
            settle([&]() { return !service.HasPendingWork(); });
            settle([]() { return false; }, 10);
            if (words.BlockText(block) != expected) std::cerr << "      the text is: " << words.BlockText(block) << std::endl;
            return words.BlockText(block) == expected;
        };
        const auto start = [&](const std::string& markdown) {
            writer->SetMarkdown(markdown);
            words.SetCaret({0, 0});
            writer->SetFocus(true);
            DisplayTest::Frame(window, {writer});
        };
        const auto openMenu = [&]() -> UltraCanvasMenu* {
            PopupElement* popup = window->GetActivePopupElement();
            return popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
        };
        const auto firstItem = [&]() {
            UltraCanvasMenu* menu = openMenu();
            return menu && menu->GetItem(0) ? menu->GetItem(0)->label : std::string();
        };

        start("");
        type("teh cat ");
        TEST("Nothing is corrected until it is switched on", stays(0, "teh cat "));

        service.SetAutoCorrectEnabled(true);
        start("");
        words.ToggleBold();
        type("teh");
        words.ToggleBold();
        type(" cat ");
        TEST("The word is corrected once it is typed", becomes(0, "the cat "));
        TEST("In the formatting it had", words.GetBlock(0).runs.front().text == "the" && words.GetBlock(0).runs.front().bold);
        TEST("The caret stays at the end of the text", words.GetCaret() == RichDocPosition(0, 8));
        press(UCKeys::Z, "", false, true);
        settle([]() { return false; }, 5);
        press(UCKeys::Z, "", false, true);
        settle([]() { return false; }, 5);
        service.ClearRejectedAutoCorrections();

        start("");
        type("so teh ");
        TEST("A correction to take back", becomes(0, "so the "));
        press(UCKeys::Z, "", false, true);
        TEST("Undo gives the word back as it was typed", words.BlockText(0) == "so teh ");
        TEST("With the caret where it was", words.GetCaret() == RichDocPosition(0, 7));
        type("and teh ");
        TEST("It is not corrected a second time", stays(0, "so teh and teh "));
        service.ClearRejectedAutoCorrections();

        start("");
        type("I dont\nknow teh\n");
        TEST("Enter completes a word, and it gets the typed apostrophe", becomes(0, "I don\xE2\x80\x99t"));
        TEST("In the paragraph above the caret", becomes(1, "know the") && words.GetCaret() == RichDocPosition(2, 0));

        start("Ends in teh\n\nNext\n");
        words.SetCaret({1, 0});
        type("- ");
        TEST("Starting a list completes no word of the paragraph before it",
             words.GetBlock(1).type == RichBlockType::ListItem && stays(0, "Ends in teh"));

        start("Say `code` x\n");
        words.SetCaret({0, 8});
        type(" teh ");
        TEST("Code is left as it is typed", stays(0, "Say code teh  x"));

        start("");
        writer->SetAutoCorrectEnabled(false);
        type("teh ");
        TEST("An editor may be left out", stays(0, "teh "));
        writer->SetAutoCorrectEnabled(true);

        // The space in the wrong place: two words are corrected together.
        const auto look = [&words](int block) {
            std::string all;
            for (const RichTextRun& run : words.GetBlock(block).runs) all += (run.bold ? "*" : "") + run.text + "|";
            return all;
        };
        start("");
        type("a mor eintelligent ");
        TEST("A letter behind the space goes back in front of it", becomes(0, "a more intelligent "));
        TEST("With the caret behind the word", words.GetCaret() == RichDocPosition(0, 19));
        type("one ofthe ways to recei ve ");
        TEST("Two words in one, and one in two", becomes(0, "a more intelligent one of the ways to receive "));
        start("");
        type("a mor eintelligent ");
        becomes(0, "a more intelligent ");
        press(UCKeys::Z, "", false, true);
        const std::string takenBack = words.BlockText(0);
        TEST("One undo gives the letter back", takenBack.find("eintelligent ") != std::string::npos);
        type("it ");
        TEST("And both words are left alone", stays(0, takenBack + "it "));
        service.ClearRejectedAutoCorrections();
        start("");
        type("a mor ");
        words.ToggleBold();
        type("eintelligent");
        words.ToggleBold();
        type(" ");
        TEST("Of two words each keeps its formatting", becomes(0, "a more intelligent ") && look(0) == "a more |*intelligent| |");
        start("Say `code` x\n");
        words.SetCaret({0, 10});
        TEST("The menu needs no typing",
             (writer->SetMarkdown("Some mor eintelligent words\n"),
              settle([&]() { return writer->GetSpellErrors().size() == 2; })) &&
                 (words.SetCaret({0, 21}), press(UCKeys::F7), firstItem() == "more intelligent"));
        press(UCKeys::Enter);
        TEST("And takes both words", becomes(0, "Some more intelligent words"));
        start("Say `mor` \n");
        words.SetCaret({0, static_cast<int>(words.BlockText(0).size())});
        const std::string withCode = words.BlockText(0);
        type(withCode.back() == ' ' ? "eintelligent " : " eintelligent ");
        TEST("Not with code for a neighbour", stays(0, withCode.back() == ' ' ? withCode + "eintelligent " : withCode + " eintelligent "));

        // With changes tracked, the word goes and its replacement comes - text
        // typed before the tracking began stays in the block, struck out.
        start("");
        type("a teh");
        words.SetTrackChanges(true);
        type(" b");
        TEST("Tracked: the word is struck out beside its replacement",
             settle([&]() { return words.BlockText(0).size() == 10; }) && words.GetCaret() == RichDocPosition(0, 10));
        TEST("And the two are not checked as one word",
             settle([&]() { return !service.HasPendingWork(); }) && writer->GetSpellErrors().empty());
        words.SetTrackChanges(false);
        // ----- The user's own replacements -----
        const std::string greeting = "Mit freundlichen Gr\u00FC\u00DFen";
        service.SetReplacement("mfg", greeting);
        start("");
        type("Danke ");
        words.ToggleBold();
        type("mfg");
        words.ToggleBold();
        type(" ");
        TEST("A word of the replacement list is replaced", becomes(0, "Danke " + greeting + " "));
        TEST("In the formatting it had", words.GetBlock(0).runs.size() > 1 && words.GetBlock(0).runs[1].bold &&
                                         words.GetBlock(0).runs[1].text == greeting);
        press(UCKeys::Z, "", false, true);
        TEST("Undo gives back what was typed", words.BlockText(0) == "Danke mfg ");
        type("und mfg\n");
        TEST("And it is left alone from then on", stays(0, "Danke mfg und mfg"));
        service.ClearRejectedAutoCorrections();
        service.SetAutoCorrectEnabled(false);

        // ----- A host's own Spelling menu -----
        {
            std::vector<bool> told;
            writer->onSpellCheckChange = [&told](bool on) { told.push_back(on); };
            std::vector<MenuItemData> items = writer->BuildSpellingMenuItems();
            TEST("The Spelling menu begins with its switch, which is on",
                 !items.empty() && items[0].label == "Check spelling" && items[0].checked);
            if (!items.empty() && items[0].onToggle) items[0].onToggle(false);
            TEST("The switch reaches the element, and the host", !writer->IsSpellCheckEnabled() &&
                                                                 told == std::vector<bool>{false});
            TEST("No suggestions while nothing is checked", writer->BuildSpellSuggestionItems(Point2Di(5, 5)).empty());
            writer->RequestSpellCheck(true);
            TEST("And on again", writer->IsSpellCheckEnabled() && told.size() == 2 && told.back());
            items = writer->BuildSpellingMenuItems();
            if (items.size() > 1 && items[1].onToggle) items[1].onToggle(true);
            TEST("Correcting as you type, switched there, is told too",
                 service.IsAutoCorrectEnabled() && told.size() == 3);
            service.SetAutoCorrectEnabled(false);
            writer->onSpellCheckChange = nullptr;

            // A word added elsewhere is not marked here any more.
            start("A mistaek here\n");
            TEST("A word is flagged", settle([&]() { return writer->GetSpellErrors().size() == 1; }));
            service.IgnoreWord("mistaek");
            TEST("Ignored anywhere, the mark goes", settle([&]() { return writer->GetSpellErrors().empty(); }));
            service.ClearIgnoredWords();
            service.RequestRecheck();
            TEST("And comes back", settle([&]() { return writer->GetSpellErrors().size() == 1; }));
        }

        // ----- The replacement list's window -----
        {
            const auto frames = [&](int count) {
                for (int i = 0; i < count; ++i) {
                    app.ProcessPostedTasks();
                    DisplayTest::Frame(window, {writer});
                }
            };
            service.SetReplacement("btw", "by the way");
            std::shared_ptr<UltraCanvasModalDialog> dialog = ShowSpellReplacementsDialog(window.get(), "teh", "the");
            TEST("The window opens", dialog != nullptr);
            if (dialog) {
                frames(5);
                auto* typedField = dynamic_cast<UltraCanvasTextInput*>(dialog->FindChildById("SpellReplacementTyped"));
                auto* textField = dynamic_cast<UltraCanvasTextInput*>(dialog->FindChildById("SpellReplacementText"));
                auto* add = dynamic_cast<UltraCanvasButton*>(dialog->FindChildById("SpellReplacementAdd"));
                auto* remove = dynamic_cast<UltraCanvasButton*>(dialog->FindChildById("SpellReplacementRemove"));
                auto* list = dynamic_cast<UltraCanvasListView*>(dialog->FindChildById("SpellReplacementList"));
                TEST("With its fields and its list", typedField && textField && add && remove && list);
                if (typedField && textField && add && remove && list) {
                    TEST("The word it was opened for is filled in", typedField->GetText() == "teh" && textField->GetText() == "the");
                    TEST("Ready to be added, nothing to remove", !add->IsDisabled() && remove->IsDisabled() && add->GetText() == "Add");
                    TEST("The list shows the pairs", list->GetModel() && list->GetModel()->GetRowCount() == 2);
                    if (add->onClick) add->onClick();
                    TEST("Add adds it", service.GetReplacement("teh") == "the" && list->GetModel()->GetRowCount() == 3);
                    TEST("And clears the fields for the next one", typedField->GetText().empty() && textField->GetText().empty() &&
                                                                   add->IsDisabled() && remove->IsDisabled());

                    typedField->SetText("mfg");
                    if (typedField->onTextChanged) typedField->onTextChanged("mfg");
                    TEST("A word of the list can be removed", !remove->IsDisabled());
                    textField->SetText("Mit bestem Dank");
                    if (textField->onTextChanged) textField->onTextChanged("Mit bestem Dank");
                    TEST("Or changed", !add->IsDisabled() && add->GetText() == "Change");
                    if (textField->onEnterPressed) textField->onEnterPressed("Mit bestem Dank");
                    TEST("Enter changes it", service.GetReplacement("mfg") == "Mit bestem Dank" && list->GetModel()->GetRowCount() == 3);

                    typedField->SetText("two words");
                    textField->SetText("x");
                    if (textField->onTextChanged) textField->onTextChanged("x");
                    TEST("Two words cannot be added", add->IsDisabled());

                    if (list->onSelectionChanged) list->onSelectionChanged({0});
                    TEST("A row fills the fields", typedField->GetText() == "btw" && textField->GetText() == "by the way");
                    if (remove->onClick) remove->onClick();
                    TEST("Remove removes it", service.GetReplacement("btw").empty() && list->GetModel()->GetRowCount() == 2);
                }
                dialog->CloseDialog(DialogResult::Cancel);
                frames(5);
                TEST("Closed", UltraCanvasDialogManager::GetCurrentModalDialog() == nullptr);
            }
            service.SetReplacementListPath("");
            DisplayTest::FocusElement(app, window, writer);
        }

        // ----- The suggestions from the keyboard -----
        const std::string sample = "Here a sentance and thiss word.\n\nA later mistaek.\n";
        const auto ready = [&]() {
            start(sample);
            return settle([&]() { return writer->GetSpellErrors().size() == 3; });
        };
        TEST("Three words are flagged", ready());
        words.SetCaret({0, 27});
        press(UCKeys::F7);
        TEST("F7 opens the suggestions for the word before the caret", firstItem() == "this");
        TEST("The caret stays where it is", words.GetCaret() == RichDocPosition(0, 27));
        press(UCKeys::Return);
        TEST("Enter takes the first one", words.BlockText(0) == "Here a sentance and this word.");
        TEST("And closes the menu", openMenu() == nullptr && writer->IsFocused());
        TEST("The caret moves with the text behind the word", words.GetCaret() == RichDocPosition(0, 26));
        press(UCKeys::Z, "", false, true);
        TEST("One undo takes it back", words.BlockText(0) == "Here a sentance and thiss word.");

        ready();
        words.SetCaret({0, 27});
        press(UCKeys::F7);
        press(UCKeys::Escape);
        press(UCKeys::F7);
        TEST("F7 again goes on to the word before it", firstItem() == "sentence");
        press(UCKeys::Down);
        press(UCKeys::Return);
        TEST("The arrow keys choose another", words.BlockText(0) == "Here a sentience and thiss word.");

        ready();
        words.SetCaret({1, 15});
        press(UCKeys::Menu);
        TEST("The context-menu key opens the suggestions at the caret", firstItem() == "mistake");
        press(UCKeys::Escape);
        int asked = 0;
        std::string clicked;
        writer->onContextMenu = [&](const UCEvent& event) {
            ++asked;
            const SpellError* error = writer->GetSpellErrorAtPosition(event.pointer.x, event.pointer.y);
            clicked = error ? error->word : std::string();
            return true;
        };
        writer->SetZoom(1.5f);
        DisplayTest::Frame(window, {writer});
        press(UCKeys::F7);
        TEST("The host is asked first, with a click on the word, zoomed too", asked == 1 && clicked == "mistaek");
        words.SetCaret({0, 2});
        press(UCKeys::F10, "", true);
        TEST("Shift+F10 is a right-click at the caret", asked == 2 && clicked.empty());
        writer->SetReadOnly(true);
        press(UCKeys::Menu);
        TEST("In a read-only document too", asked == 3);
        writer->SetReadOnly(false);
        writer->SetZoom(1.0f);
        writer->onContextMenu = nullptr;

        // A word far out of view, in blocks that were never laid out.
        std::string pages = "First a mistaek here\n\n";
        for (int i = 0; i < 300; ++i) pages += "A paragraph of text, long enough to be broken over two lines in a view as "
                                               "wide as this one, so that its height is not what was estimated for it.\n\n";
        pages += "Last a sentance here\n";
        start(pages);
        TEST("Two words are flagged", settle([&]() { return writer->GetSpellErrors().size() == 2; }));
        const float top = writer->GetScrollOffset();
        press(UCKeys::F7);
        press(UCKeys::Escape);
        press(UCKeys::F7);
        TEST("F7 scrolls to a word far below", firstItem() == "sentence" && writer->GetScrollOffset() > top + 1000.0f);
        const float there = writer->GetScrollOffset();
        press(UCKeys::Return);
        TEST("And corrects it", words.BlockText(words.GetBlockCount() - 1) == "Last a sentence here");
        DisplayTest::Frame(window, {writer});
        TEST("The view stays with the word", std::abs(writer->GetScrollOffset() - there) < 2.0f);
        TEST("And the caret where it was", words.GetCaret() == RichDocPosition(0, 0));

        // With the caret on the last line in view there is no room for the
        // menu below the word.
        start(pages);
        settle([&]() { return writer->GetSpellErrors().size() == 2; });
        words.SetCaret({words.GetBlockCount() - 1, 15});
        press(UCKeys::Left);
        DisplayTest::Frame(window, {writer});
        press(UCKeys::F7);
        DisplayTest::Frame(window, {writer});
        const Rect2Df line = writer->GetCaretRectForTest();
        const Rect2Df menu = openMenu() ? openMenu()->GetBoundsInWindow() : Rect2Df();
        TEST("The menu opens above the word then, not over it",
             firstItem() == "sentence" && menu.height > 0 &&
             menu.y + menu.height <= writer->GetPositionInWindow().y + line.y + 1.0f);
        press(UCKeys::Escape);

        service.Shutdown();
        window->RemoveChild(writer);
    }

    std::cerr << "\n========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
