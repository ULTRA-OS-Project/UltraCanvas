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
//  - a drag over the column headers selects the columns.
//
// Opens a window: skips without a display, fails instead when
// ULTRACANVAS_TEST_DISPLAY_REQUIRED is set (build.yml's framework window
// tests). ULTRACANVAS_SCREENSHOT_DIR writes each step as a .ppm picture.
//
// Usage: SpreadsheetEntryWindowTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-22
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

// A checker that knows these words and suggests "house" for any other.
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
        static const std::set<std::string> words = {"the", "house", "is", "green", "a", "roof"};
        return words.count(SpellCheckText::ToLowerAscii(word)) != 0;
    }
    std::vector<std::string> GetSuggestions(const std::string&, int) override { return {"house"}; }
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
        if (const char* grab = std::getenv("ULTRACANVAS_SCREEN_GRAB")) {   // with the menus, windows of their own
            if (std::system((std::string(grab) + " " + dir + "/" + look + "-" + name + "-screen.png").c_str()) != 0) return;
        }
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
    void Key(UCKeys key, const std::string& text = std::string()) {
        UCEvent e;
        e.type = UCEventType::KeyDown;
        e.virtualKey = key;
        e.text = text;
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

    std::printf("\n%s: %d failed\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}
