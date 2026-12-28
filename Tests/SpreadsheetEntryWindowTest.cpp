// Tests/SpreadsheetEntryWindowTest.cpp
// What the spreadsheet grid draws while cells are entered, in a real window,
// in the light and in the dark look:
//  - a text longer than its cell runs over the empty cells beside it, and
//    stops at one that holds something; a number never does;
//  - what is typed in the formula bar shows in the cell;
//  - a cut cell's text is pale until it is pasted;
//  - while a formula is typed, the range dragged over the cells is outlined
//    and tinted; the functions that start with what was typed are listed, Tab
//    takes the first; the arguments still missing are shown behind the text;
//    "=SUM(" and Tab takes the numbers above;
//  - negative numbers in red;
//  - misspelled words are underlined, by a checker with a word list of its
//    own, and corrected from the menu;
//  - a misspelled word is corrected as it is entered, in the editor and at the
//    end of the entry; F7 and the context-menu key open the corrections;
//  - a drag over the column headers selects the columns.
//
// Opens a window: skips without a display, fails instead when
// ULTRACANVAS_TEST_DISPLAY_REQUIRED is set (build.yml's framework window
// tests). ULTRACANVAS_SCREENSHOT_DIR writes each step as a .ppm picture.
//
// Usage: SpreadsheetEntryWindowTest
// Exit code is the number of failed checks.
// Version: 1.2.0 - the replacement list as cells are entered
// Version: 1.1.0 - words corrected as they are entered, and from the keyboard
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"

#include "UltraCanvasMenu.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasTheme.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

// A checker that knows these words; for any other it suggests the one with the
// same first letter, "house" when there is none.
class WordListBackend : public ISpellCheckBackend {
public:
    std::string GetBackendName() const override { return "word list"; }
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        SpellLanguageInfo info = ResolveSpellLanguageNames("en_US");
        info.code = "en_US";
        info.isAvailable = true;
        return {info};
    }
    bool SetLanguage(const std::string& languageCode) override { return languageCode == "en_US"; }
    std::string GetLanguage() const override { return "en_US"; }
    bool IsWordCorrect(const std::string& word) override {
        static const std::set<std::string> words = {"the", "house", "is", "green", "a", "roof", "more", "intelligent"};
        return words.count(SpellCheckText::ToLowerAscii(word)) != 0;
    }
    std::vector<std::string> GetSuggestions(const std::string& word, int) override {
        if (word[0] == 't') return {"the"};
        if (word[0] == 'g') return {"green", "greener"};
        return {"house"};
    }
};

struct Harness {
    UltraCanvasApplication& app;
    std::shared_ptr<UltraCanvasWindow> window;
    std::shared_ptr<UltraCanvasSpreadsheet> grid;
    std::string look;

    void Pump(int ms = 120, const std::function<bool()>& done = nullptr) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        do {
            app.RunOnce();
            window->UpdateAndRender();
        } while (!(done && done()) && std::chrono::steady_clock::now() < deadline);
        window->UpdateAndRender();
    }

    // The window as a PPM file (ULTRACANVAS_SCREENSHOT_DIR).
    void Shoot(const std::string& name) {
        Pump();
        const char* dir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR");
        if (!dir || !*dir) return;
        const int width = window->GetWidth(), height = window->GetHeight();
        std::ofstream out(PathFromUtf8(std::string(dir) + "/" + look + "-" + name + ".ppm"), std::ios::binary);
        if (!out) return;
        out << "P6\n" << width << " " << height << "\n255\n";
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                Color px;
                if (!window->GetPixelColor(x, y, px)) px = Colors::Black;
                const char rgb[] = {static_cast<char>(px.r), static_cast<char>(px.g), static_cast<char>(px.b)};
                out.write(rgb, 3);
            }
        }
    }

    Rect2Di Cell(int row, int col) const {
        const Point2Df origin = grid->GetPositionInWindow();
        Rect2Di cell = grid->GetCellBounds(row, col);
        cell.x += static_cast<int>(origin.x);
        cell.y += static_cast<int>(origin.y);
        return cell;
    }

    // The strongest difference to the cell's own ground of any pixel inside
    // it, the gridlines left out: 0 for an empty cell.
    int Ink(int row, int col) const {
        const Rect2Di cell = Cell(row, col);
        Color ground;
        window->GetPixelColor(cell.x + 3, cell.y + 3, ground);
        int most = 0;
        for (int y = cell.y + 3; y < cell.y + cell.height - 3; ++y) {
            for (int x = cell.x + 3; x < cell.x + cell.width - 3; ++x) {
                Color px;
                if (!window->GetPixelColor(x, y, px)) continue;
                most = std::max({most, std::abs(px.r - ground.r), std::abs(px.g - ground.g), std::abs(px.b - ground.b)});
            }
        }
        return most;
    }

    // Is there a pixel in the cell that is much redder than it is green and blue?
    bool HasRed(const Rect2Di& in) const {
        for (int y = in.y; y < in.y + in.height; ++y) {
            for (int x = in.x; x < in.x + in.width; ++x) {
                Color px;
                if (window->GetPixelColor(x, y, px) && px.r > px.g + 70 && px.r > px.b + 70) return true;
            }
        }
        return false;
    }

    void Mouse(UCEventType type, int row, int col) {
        const Rect2Di cell = grid->GetCellBounds(row, col);
        At(type, cell.x + cell.width / 2, cell.y + cell.height / 2);
    }
    void At(UCEventType type, int x, int y) {
        UCEvent e;
        e.type = type;
        e.button = UCMouseButton::Left;
        e.pointer = e.pointerWindow = Point2Di(x, y);
        grid->OnEvent(e);
    }

    // A key press as the window gives it: to the element with the focus.
    void Key(UCKeys key, const std::string& text = std::string(), bool ctrl = false, bool shift = false) {
        UCEvent e;
        e.type = UCEventType::KeyDown;
        e.virtualKey = key;
        e.text = text;
        e.ctrl = ctrl;
        e.shift = shift;
        if (text.size() == 1) e.character = text[0];
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        app.DispatchEvent(e);
        Pump(40);
    }
    void Type(const std::string& text) {
        for (char c : text) Key(UCKeys::Unknown, std::string(1, c));
    }
};

void Run(Harness& h) {
    std::printf("\n== %s ==\n", h.look.c_str());
    UltraCanvasSpreadsheet& grid = *h.grid;
    grid.SetCellValue(1, 1, std::string("A long text that needs far more room than one column"));
    grid.SetCellValue(2, 1, std::string("A long text that needs far more room than one column"));
    grid.SetCellValue(2, 2, std::string("full"));
    grid.SetCellValue(3, 1, 123456789012345.0);
    grid.SelectCell(8, 0);
    h.Shoot("1-overflow");
    Check(h.Ink(1, 2) > 100, "the text of B2 runs over C2");
    Check(h.Ink(2, 3) < 10, "stopped by C3, the text of B3 does not reach D3");
    Check(h.Ink(3, 2) < 10, "a long number stays in its cell");
    // Selecting a cell the text runs over does not wipe it.
    grid.SelectCell(1, 2);
    h.Shoot("2-overflow-selected");
    Check(h.Ink(1, 2) > 100, "C2 selected still shows the text of B2");

    // What the formula bar holds shows in the cell.
    const int before = h.Ink(5, 1);
    grid.SelectCell(5, 1);
    grid.StartInCellEditing();
    grid.SetEditBuffer("typed text");
    h.Shoot("3-typed");
    Check(before < 10 && h.Ink(5, 1) > 100, "the text being typed shows in B6 before it is entered");
    grid.StopEditing(true);

    // Cut: pale until pasted.
    grid.SelectCell(8, 0);
    h.Pump();
    const int plain = h.Ink(5, 1);
    grid.SelectCell(5, 1);
    grid.Cut();
    grid.SelectCell(8, 0);
    h.Shoot("4-cut");
    const int pale = h.Ink(5, 1);
    Check(pale > 20 && pale < plain * 3 / 4, "a cut cell is pale: ink " + std::to_string(pale) + " of " + std::to_string(plain));
    grid.ClearClipboard();
    h.Pump();
    Check(h.Ink(5, 1) == plain, "and as before when the cut is given up");

    // Red negatives.
    grid.SetCellValue(6, 1, -1234.5);
    grid.SelectCell(6, 1);
    grid.SetSelectionNegativeRed(true);
    grid.SelectCell(8, 0);
    h.Shoot("5-negative");
    Check(h.HasRed(h.Cell(6, 1)), "a negative number is red");

    // The range dragged while a formula is typed.
    for (int row = 1; row <= 5; ++row) grid.SetCellValue(row, 4, 10.0 * row);   // E2:E6
    grid.SelectCell(9, 6);
    h.Pump();
    Color ground;
    const Rect2Di inside = h.Cell(3, 4);
    h.window->GetPixelColor(inside.x + 4, inside.y + 4, ground);
    grid.StartInCellEditing();
    grid.SetEditBuffer("=SUM(");
    h.Mouse(UCEventType::MouseDown, 1, 4);
    h.Mouse(UCEventType::MouseMove, 3, 4);
    h.Mouse(UCEventType::MouseMove, 5, 4);
    h.Shoot("6-range-drag");   // the button still down
    Color tinted;
    h.window->GetPixelColor(inside.x + 4, inside.y + 4, tinted);
    Check(grid.GetEditBuffer() == "=SUM(E2:E6", "the drag types the range: " + grid.GetEditBuffer());
    Check(std::abs(tinted.r - ground.r) + std::abs(tinted.g - ground.g) + std::abs(tinted.b - ground.b) > 12,
          "and the range is tinted while the button is down");
    h.Mouse(UCEventType::MouseUp, 5, 4);
    grid.CancelEditing();

    // Typing a formula: names listed, Tab completes, the range proposed.
    grid.SelectCell(6, 4);   // below E2:E6
    grid.SetFocus(true);
    h.Pump();
    h.Type("=su");
    h.Shoot("7-function-list");
    Check(grid.IsEditing() && grid.GetEditBuffer() == "=su", "typed: " + grid.GetEditBuffer());
    h.Key(UCKeys::Tab);
    h.Shoot("8-arguments");
    Check(grid.GetEditBuffer() == "=SUM(", "Tab completes the first name: " + grid.GetEditBuffer());
    h.Key(UCKeys::Tab);
    Check(grid.GetEditBuffer().rfind("=SUM(E2:E6", 0) == 0, "Tab again takes the numbers above: " + grid.GetEditBuffer());
    h.Key(UCKeys::Return);
    Check(!grid.IsEditing() && grid.GetCellFormula(6, 4) == "=SUM(E2:E6)" && grid.GetCellNumber(6, 4) == 150.0,
          "Enter ends it as " + grid.GetCellFormula(6, 4));
    grid.SelectCell(8, 4);
    h.Pump();
    h.Type("=sumif(e2:e6,");
    h.Shoot("9-missing-argument");
    h.Key(UCKeys::Escape);
    if (grid.IsEditing()) h.Key(UCKeys::Escape);
    Check(!grid.IsEditing(), "Escape ends the entry");

    // Spelling.
    grid.SetCellValue(10, 1, std::string("The huose is green"));
    grid.SelectCell(0, 0);
    Check(grid.SetSpellCheckEnabled(true), "spelling can be turned on");
    h.Pump(3000, [&grid] { return !grid.GetCellSpellErrors(10, 1).empty(); });
    h.Shoot("a-spelling");
    const std::vector<SpellError> errors = grid.GetCellSpellErrors(10, 1);
    Check(errors.size() == 1 && errors[0].word == "huose", "one word is misspelled in B11");
    Rect2Di marks = h.Cell(10, 1);
    marks.y += marks.height / 2;
    marks.height /= 2;
    Check(h.HasRed(marks), "and underlined");
    const auto corrections = grid.BuildSpellSuggestionItems(10, 1, Point2Di(0, 0));
    const auto house = std::find_if(corrections.begin(), corrections.end(),
                                    [](const MenuItemData& item) { return item.label == "house"; });
    Check(house != corrections.end() && house->onClick, "house is suggested for it");
    if (house != corrections.end() && house->onClick) house->onClick();
    const SpreadsheetCell* corrected = grid.GetActiveSheet()->GetCellIfExists(10, 1);
    Check(corrected && corrected->GetDisplayValue() == "The house is green",
          "picked, the cell reads " + (corrected ? corrected->GetDisplayValue() : std::string("-")));
    h.Pump(300);
    Check(!h.HasRed(marks), "with no mark any more");
    grid.SetSpellCheckEnabled(false);

    // The headers.
    const Rect2Di b = grid.GetCellBounds(0, 1), d = grid.GetCellBounds(0, 3);
    const int header = b.y - 8;
    h.At(UCEventType::MouseDown, b.x + b.width / 2, header);
    h.At(UCEventType::MouseMove, d.x + d.width / 2, header);
    h.At(UCEventType::MouseUp, d.x + d.width / 2, header);
    h.Shoot("b-columns");
    const CellRange selected = grid.GetSelection();
    Check(selected.start.col == 1 && selected.end.col == 3 && selected.start.row == 0 && selected.end.row > 100000,
          "a drag over the headers B to D selects them: " + selected.ToString());
    grid.ShowHeaderMenuAt(true, b.x + 20, header + 10);
    h.Pump(500);
    h.Shoot("c-header-menu");
    h.Key(UCKeys::Escape);
    grid.SelectCell(6, 1);
    grid.ShowNumberFormatDialog();
    h.Pump(400);
    h.Shoot("d-number-format");
    UltraCanvasDialogManager::CloseAllDialogs();
    h.Pump();
}

// Words corrected as they are entered, and corrections chosen by keyboard: a
// grid of its own, where most words are spelled correctly.
void RunCorrections(Harness& h) {
    std::printf("\n== corrections ==\n");
    UltraCanvasSpreadsheet& grid = *h.grid;
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    const auto textOf = [&grid](int row, int col) {
        const SpreadsheetCell* cell = grid.GetActiveSheet()->GetCellIfExists(row, col);
        return cell ? cell->GetText() : std::string();
    };
    const auto becomes = [&](int row, int col, const std::string& expected) {
        h.Pump(2000, [&] { return textOf(row, col) == expected; });
        if (textOf(row, col) != expected) std::printf("      the cell reads: %s\n", textOf(row, col).c_str());
        return textOf(row, col) == expected;
    };
    // Long enough for a correction to have arrived, had there been one.
    const auto settle = [&] {
        h.Pump(2000, [&service] { return !service.HasPendingWork(); });
        h.Pump(80);
    };
    const auto topItem = [&h]() -> std::string {
        PopupElement* popup = h.window->GetActivePopupElement();
        auto* menu = popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
        if (!menu) return {};
        // The word's header first, then its corrections.
        return (menu->GetItem(0) ? menu->GetItem(0)->label : std::string()) + ">" +
               (menu->GetItem(1) ? menu->GetItem(1)->label : std::string());
    };

    grid.SetCellValue(0, 0, std::string("the house is green"));
    Check(grid.SetSpellCheckEnabled(true), "spelling can be turned on");
    settle();

    grid.SelectCell(2, 1);
    h.Type("teh house");
    settle();
    h.Key(UCKeys::Return);
    settle();
    Check(textOf(2, 1) == "teh house", "nothing is corrected until it is switched on");

    service.SetAutoCorrectEnabled(true);
    grid.SelectCell(3, 1);
    h.Type("teh huose");
    h.Pump(2000, [&grid] { return grid.GetEditBuffer() == "the huose"; });
    Check(grid.IsEditing() && grid.GetEditBuffer() == "the huose", "the word before the space is corrected while typing goes on");
    h.Type(" ");
    h.Pump(2000, [&grid] { return grid.GetEditBuffer() == "the house "; });
    h.Type("is");
    Check(grid.GetEditBuffer() == "the house is", "and typing goes on behind it: " + grid.GetEditBuffer());
    h.Key(UCKeys::Return);
    Check(becomes(3, 1, "the house is"), "the entry is the corrected text");

    // The end of the entry completes its last word.
    grid.SelectCell(4, 1);
    h.Type("gren");
    h.Key(UCKeys::Return);
    Check(textOf(4, 1) == "gren" || textOf(4, 1) == "green", "one word is entered");
    Check(becomes(4, 1, "green"), "and corrected when Enter ends the entry");
    Check(grid.GetActiveCell() == CellAddress(5, 1), "the selection went on to the next row");
    grid.Undo();
    Check(textOf(4, 1) == "gren", "undo gives the word back as it was entered");
    Check(service.IsAutoCorrectionRejected("gren"), "and it is not corrected again");
    grid.Redo();
    Check(textOf(4, 1) == "green" && !service.IsAutoCorrectionRejected("gren"), "until the correction is redone");

    // The user's own replacements, in the text and at the end of the entry.
    service.SetReplacement("rf", "roof");
    service.SetReplacement("mfg", "Mit freundlichen Gr\u00FC\u00DFen");
    grid.SelectCell(12, 1);
    h.Type("a rf ");
    h.Pump(2000, [&grid] { return grid.GetEditBuffer() == "a roof "; });
    Check(grid.GetEditBuffer() == "a roof ", "a word of the replacement list is replaced: " + grid.GetEditBuffer());
    h.Type("is mfg");
    h.Key(UCKeys::Return);
    Check(becomes(12, 1, "a roof is Mit freundlichen Gr\u00FC\u00DFen"), "and one that ends the entry");
    grid.Undo();
    Check(textOf(12, 1) == "a roof is mfg", "undo gives it back as it was entered: " + textOf(12, 1));
    grid.SetCellValue(12, 1, std::string());
    service.ClearRejectedAutoCorrections();
    service.SetReplacementListPath("");

    // Undone in the editor.
    grid.SelectCell(5, 1);
    h.Type("teh ");
    h.Pump(2000, [&grid] { return grid.GetEditBuffer() == "the "; });
    h.Key(UCKeys::Z, "", true);
    Check(grid.GetEditBuffer() == "teh ", "undo in the editor takes the correction back: " + grid.GetEditBuffer());
    h.Type("house teh");
    h.Key(UCKeys::Return);
    settle();
    Check(textOf(5, 1) == "teh house teh", "and the word is left alone: " + textOf(5, 1));
    service.ClearRejectedAutoCorrections();

    // The space in the wrong place, while typing and at the end of the entry.
    grid.SelectCell(13, 1);
    h.Type("mor eintelligent ");
    h.Pump(2000, [&grid] { return grid.GetEditBuffer() == "more intelligent "; });
    Check(grid.GetEditBuffer() == "more intelligent ", "two words are corrected together: " + grid.GetEditBuffer());
    h.Type("t he");
    h.Key(UCKeys::Return);
    Check(becomes(13, 1, "more intelligent the"), "and one at the end of the entry: " + textOf(13, 1));
    grid.Undo();
    Check(textOf(13, 1) == "more intelligent t he" && service.IsAutoCorrectionRejected("t he"), "undo parts it again");
    grid.SetCellValue(13, 1, std::string());
    service.ClearRejectedAutoCorrections();

    // Not for the dictionary.
    DataValidation rule;
    rule.type = ValidationType::List;
    rule.formula1 = "teh,house";
    grid.GetActiveSheet()->SetValidation(CellRange(6, 1, 6, 1), rule);
    grid.SelectCell(6, 1);
    h.Type("teh");
    h.Key(UCKeys::Return);
    settle();
    Check(textOf(6, 1) == "teh", "an entry of a list is left as it is");
    grid.SetAutoCorrectEnabled(false);
    grid.SelectCell(7, 1);
    h.Type("teh");
    h.Key(UCKeys::Return);
    settle();
    Check(textOf(7, 1) == "teh", "a grid may be left out");
    grid.SetAutoCorrectEnabled(true);
    service.SetAutoCorrectEnabled(false);

    // The corrections by keyboard, in the cells.
    for (int row = 2; row < 8; ++row) grid.SetCellValue(row, 1, std::string("the house"));
    grid.SetCellValue(2, 1, std::string("teh house is gren"));
    grid.SetCellValue(4, 2, std::string("huose"));
    grid.SelectCell(3, 0);
    h.Pump(2000, [&grid] { return grid.GetCellSpellErrors(2, 1).size() == 2 && grid.GetCellSpellErrors(4, 2).size() == 1; });
    h.Pump();
    h.Key(UCKeys::F7);
    Check(topItem() == "gren>green", "F7 opens the corrections of the last word before the cell: " + topItem());
    h.Shoot("e-corrections");
    Check(grid.GetActiveCell() == CellAddress(2, 1), "whose cell it selects");
    h.Key(UCKeys::Escape);
    Check(topItem().empty(), "Escape closes them");
    h.Key(UCKeys::F7);
    Check(topItem() == "teh>the", "F7 again goes to the word before it: " + topItem());
    h.Key(UCKeys::Return);
    Check(textOf(2, 1) == "the house is gren", "Enter takes the first correction: " + textOf(2, 1));
    h.Pump(2000, [&grid] { return grid.GetCellSpellErrors(2, 1).size() == 1; });
    h.Pump();
    h.Key(UCKeys::F7);
    Check(topItem() == "huose>house", "and F7 goes on, past the first word to the last: " + topItem());
    h.Key(UCKeys::Escape);
    grid.SelectCell(2, 1);
    h.Pump();
    h.Key(UCKeys::F7);
    Check(topItem() == "gren>green", "in a cell with a misspelled word it opens that one: " + topItem());
    h.Key(UCKeys::Down);
    h.Key(UCKeys::Return);
    Check(textOf(2, 1) == "the house is greener", "the arrow keys choose another: " + textOf(2, 1));

    grid.SelectCell(4, 2);
    h.Pump();
    h.Key(UCKeys::F10, "", false, true);
    Check(topItem() == "huose>house", "Shift+F10 opens the cell's menu with them: " + topItem());
    h.Key(UCKeys::Escape);

    // Two words that go together.
    grid.SetCellValue(4, 2, std::string("a mor eintelligent roof"));
    grid.SelectCell(4, 2);
    h.Pump(2000, [&grid] { return grid.GetCellSpellErrors(4, 2).size() == 2; });
    h.Pump();
    h.Key(UCKeys::F7);
    Check(topItem() == "mor>more intelligent", "both words are offered at the half of them: " + topItem());
    h.Key(UCKeys::Return);
    Check(textOf(4, 2) == "a more intelligent roof", "and taken: " + textOf(4, 2));

    // At the bottom of the window the menu opens above the cell, not over it.
    int low = 9;
    while (grid.GetCellBounds(low + 1, 1).y + 80 < static_cast<int>(grid.GetLocalBounds().height)) ++low;
    grid.SetCellValue(low, 1, std::string("huose"));
    grid.SelectCell(low, 1);
    h.Pump(2000, [&grid, &low] { return grid.GetCellSpellErrors(low, 1).size() == 1; });
    h.Pump();
    h.Key(UCKeys::F7);
    h.Pump();
    {
        PopupElement* popup = h.window->GetActivePopupElement();
        const Rect2Df menu = popup ? popup->element->GetBoundsInWindow() : Rect2Df();
        const float cellTop = grid.GetPositionInWindow().y + static_cast<float>(grid.GetCellBounds(low, 1).y);
        Check(topItem() == "huose>house" && menu.height > 0 && menu.y + menu.height <= cellTop + 1.0f,
              "the menu of a cell at the bottom does not cover it: ends at " + std::to_string(menu.y + menu.height) +
                  ", the cell begins at " + std::to_string(cellTop));
    }
    h.Shoot("e-corrections-above");
    h.Key(UCKeys::Escape);
    grid.SetCellValue(low, 1, std::string());

    // And in the text being typed.
    grid.SelectCell(9, 1);
    h.Type("teh house ");
    h.Pump(2000, [&service] { return !service.HasPendingWork(); });
    h.Pump(60);
    h.Key(UCKeys::F7);
    {
        PopupElement* popup = h.window->GetActivePopupElement();
        auto* menu = popup ? dynamic_cast<UltraCanvasMenu*>(popup->element) : nullptr;
        Check(menu && menu->GetItem(0) && menu->GetItem(0)->label == "the", "F7 while a text is typed opens the word's corrections");
    }
    h.Key(UCKeys::Return);
    Check(grid.IsEditing() && grid.GetEditBuffer() == "the house ", "Enter takes one and the entry goes on: " + grid.GetEditBuffer());
    h.Type("is");
    h.Key(UCKeys::Return);
    Check(textOf(9, 1) == "the house is", "behind the text, where the caret was: " + textOf(9, 1));
    grid.SetSpellCheckEnabled(false);
}

} // namespace

int main() {
    std::printf("=== Spreadsheet: what is drawn while cells are entered ===\n");
    UltraCanvasApplication app;
    if (!app.Initialize("SpreadsheetEntryWindowTest")) {
        std::printf("%s: no display\n", DisplayTest::DisplayRequired() ? "FAIL" : "SKIP");
        return DisplayTest::DisplayRequired() ? 1 : 0;
    }
    WindowConfig config;
    config.title = "SpreadsheetEntryWindowTest";
    config.width = 900;
    config.height = 560;
    auto window = CreateWindow(config);
    if (!window) {
        std::printf("%s: no window\n", DisplayTest::DisplayRequired() ? "FAIL" : "SKIP");
        return DisplayTest::DisplayRequired() ? 1 : 0;
    }
    window->Show();
    app.StartTimer(10, true, [](TimerId) {});   // RunOnce waits for the next event: one is always near
    UltraCanvasSpellChecker::Instance().SetReplacementListPath("");   // not the list of whoever runs this
    UltraCanvasSpellChecker::Instance().SetBackend(std::make_unique<WordListBackend>());

    for (const ThemePolicy policy : {ThemePolicy::Light, ThemePolicy::Dark}) {
        app.SetThemePolicy(policy);
        auto grid = std::make_shared<UltraCanvasSpreadsheet>("grid", 0, 0, 900, 560);
        window->AddChild(grid);
        Harness h{app, window, grid, policy == ThemePolicy::Dark ? "dark" : "light"};
        h.Pump(300);
        DisplayTest::ActivateWindow(app, window);
        grid->SetFocus(true);
        h.Pump();
        Run(h);
        window->RemoveChild(grid);
    }

    app.SetThemePolicy(ThemePolicy::Light);
    {
        auto grid = std::make_shared<UltraCanvasSpreadsheet>("corrections", 0, 0, 900, 560);
        window->AddChild(grid);
        Harness h{app, window, grid, "light"};
        h.Pump(300);
        grid->SetFocus(true);
        h.Pump();
        RunCorrections(h);
        window->RemoveChild(grid);
    }

    std::printf("\n%s: %d failed\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}
