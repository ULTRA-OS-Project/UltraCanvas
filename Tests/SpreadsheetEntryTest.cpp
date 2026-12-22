// Tests/SpreadsheetEntryTest.cpp
// Entering and changing cells of the spreadsheet grid, without a window:
//  - amounts of money typed are numbers ("-1481.11 €"), so a SUM over them is
//    right, and amounts kept as text can be made numbers;
//  - number formats as codes: sections, colours, literals, fractions, dates,
//    and codes that cannot be used refused; red negatives; round trips through
//    .xlsx and .ods;
//  - Delete clears the values of the selection and keeps the formats, one undo
//    step; Escape ends a cut;
//  - formulas: brackets closed on commit, the arguments still missing, names
//    completed, the range a new SUM is given;
//  - rows and columns inserted, deleted, hidden and shown for the selection;
//  - the menus of a cell and of the headers.
//
// Usage: SpreadsheetEntryTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasMenu.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetFormatMenu.h"
#include "UltraCanvasSpreadsheetFormula.h"
#include "UltraCanvasSpreadsheetNumberFormat.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

void CheckText(const std::string& got, const std::string& wanted, const std::string& what) {
    Check(got == wanted, what + ": \"" + got + "\"" + (got == wanted ? "" : ", expected \"" + wanted + "\""));
}

bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }

std::shared_ptr<UltraCanvasSpreadsheet> Grid() { return std::make_shared<UltraCanvasSpreadsheet>("grid", 0, 0, 1200, 700); }

// Types `text` into a cell as a person does: over it, Enter.
void Enter(UltraCanvasSpreadsheet& grid, int row, int col, const std::string& text) {
    grid.SelectCell(row, col);
    grid.StartInCellEditing();
    grid.SetEditBuffer(text);
    grid.StopEditing(true);
}

std::string Shown(UltraCanvasSpreadsheet& grid, int row, int col) {
    const SpreadsheetCell* cell = grid.GetActiveSheet()->GetCellIfExists(row, col);
    return cell ? cell->GetDisplayValue() : std::string();
}

bool Key(UltraCanvasSpreadsheet& grid, UCKeys key, bool ctrl = false) {
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = key;
    e.ctrl = ctrl;
    return grid.OnEvent(e);
}

const MenuItemData* Find(const std::vector<MenuItemData>& items, const std::string& label) {
    for (const auto& item : items)
        if (item.label == label) return &item;
    return nullptr;
}

std::string Labels(const std::vector<MenuItemData>& items) {
    std::string all;
    for (const auto& item : items) all += item.type == MenuItemType::Separator ? "| " : "[" + item.label + "] ";
    return all;
}

void NumberEntries() {
    std::printf("\n-- typed amounts are numbers --\n");
    auto check = [](const std::string& text, bool comma, double value, const std::string& what) {
        SpreadsheetNumberEntry entry;
        const bool ok = ParseSpreadsheetNumberEntry(text, entry, comma);
        Check(ok && Near(entry.value, value), "\"" + text + "\" " + what + (ok ? " = " + std::to_string(entry.value) : " (text)"));
    };
    check("-1481.11 €", false, -1481.11, "");
    check("€ 5", false, 5, "");
    check("$-20", false, -20, "");
    check("-$20", false, -20, "");
    check("1,234.50", false, 1234.5, "");
    check("1.234,50", false, 1234.5, "(both separators: the last is the decimal one)");
    check("12,5", true, 12.5, "where a comma is the decimal point");
    check("1,234", false, 1234, "where it groups");
    check("45%", false, 0.45, "");
    check("CHF 1'250.-", false, 1250, "");
    check("1e5", false, 100000, "");
    for (const char* text : {"nan", "inf", "0x10", "12 apples", "€", "1-2", "", "A1", "1.2.3"}) {
        SpreadsheetNumberEntry entry;
        Check(!ParseSpreadsheetNumberEntry(text, entry), std::string("\"") + text + "\" is text");
    }

    // The sheet of the report: G2 2500, G3 500, G4 500, G6 -1951.656, G8 -1481.11 €.
    auto grid = Grid();
    Enter(*grid, 1, 6, "2500");
    Enter(*grid, 2, 6, "500");
    Enter(*grid, 3, 6, "500");
    Enter(*grid, 5, 6, "-1951.656");
    Enter(*grid, 7, 6, "-1481.11 €");
    Enter(*grid, 9, 6, "=sum(G2:G8)");
    Check(Near(grid->GetCellNumber(9, 6), 67.234), "=sum(G2:G8) counts the amount in euros: " + Shown(*grid, 9, 6));
    CheckText(Shown(*grid, 7, 6), "-1481.11 €", "and G8 shows as it was typed");

    // As an older version left it: the amount is text.
    grid->SetCellValue(7, 6, std::string("-1481.11 €"));
    grid->GetCell(7, 6)->SetText("-1481.11 €");
    grid->RecalculateAll();
    Check(Near(grid->GetCellNumber(9, 6), 1548.344), "an amount kept as text is not added up");
    grid->Select(CellRange(1, 6, 7, 6));
    Check(grid->ConvertSelectionTextToNumbers() == 1, "Convert text to numbers converts the one text");
    Check(Near(grid->GetCellNumber(9, 6), 67.234), "and the sum is right: " + Shown(*grid, 9, 6));
    grid->Undo();
    Check(grid->GetActiveSheet()->GetCellIfExists(7, 6)->GetValueType() == CellValueType::Text, "undo makes it text again");
}

void NumberFormats() {
    std::printf("\n-- number formats as codes --\n");
    auto shows = [](double value, const std::string& code, const std::string& wanted) {
        CheckText(FormatValueWithCode(value, code).text, wanted, std::to_string(value) + " as " + code);
    };
    shows(1234.5, "0.00", "1234.50");
    shows(1234.5, "#,##0.00", "1,234.50");
    shows(-1234.5, "#,##0;[Red]-#,##0", "-1,235");
    shows(-1234.5, "0.0;(0.0)", "(1234.5)");
    shows(1.005, "0.00", "1.01");
    shows(0.5, "0", "1");
    shows(0, "0;-0;\"none\"", "none");
    shows(12.5, "0.0 \"kg\"", "12.5 kg");
    shows(42, "00000", "00042");
    shows(0.125, "0.0%", "12.5%");
    shows(1.75, "# ?/?", "1 3/4");
    shows(1234.5, "0.00E+00", "1.23E+03");
    shows(12500000, "#,##0.0,,\" M\"", "12.5 M");
    shows(5, "+0;-0;0", "+5");
    shows(46377, "DD.MM.YYYY", "21.12.2026");
    shows(46377.625, "HH:MM", "15:00");
    shows(1.5, "[H]:MM", "36:00");
    shows(50, "[<100]0 \"low\";0 \"high\"", "50 low");
    shows(150, "[<100]0 \"low\";0 \"high\"", "150 high");
    CheckText(FormatTextWithCode("abc", "0;-0;0;\"<\"@\">\"").text, "<abc>", "text through its own section");
    const auto red = FormatValueWithCode(-5, "0;[Red]-0");
    Check(red.color && red.color->r > 150 && red.color->g < 60, "[Red] colours a negative number");
    Check(!FormatValueWithCode(5, "0;[Red]-0").color, "and leaves a positive one alone");
    std::string error;
    Check(CheckNumberFormatCode("0.0 \"kg\"", error), "0.0 \"kg\" can be used");
    for (const char* bad : {"0.0 \"kg", "[Red", "0;0;0;0;0"})
        Check(!CheckNumberFormatCode(bad, error) && !error.empty(), std::string(bad) + " cannot: " + error);
    NumberFormat format = NumberFormat::Number(2, true);
    format.negativeRed = true;
    CheckText(NumberFormatToCode(format), "#,##0.00;[Red]-#,##0.00", "a number format as its code");
    const NumberFormat back = NumberFormatFromCode("#,##0.00;[Red]-#,##0.00");
    Check(!back.UsesFormatCode() && back.category == NumberFormatCategory::Number && back.decimalPlaces == 2 &&
              back.useThousandsSeparator && back.negativeRed, "and back to its fields");
    Check(NumberFormatFromCode("0.0 \"kg\"").UsesFormatCode(), "a code with a unit stays a code");
    CheckText(AdjustFormatCodeDecimals("0.0 \"kg\"", 1), "0.00 \"kg\"", "one more decimal");
    CheckText(AdjustFormatCodeDecimals("0.0 \"kg\"", -1), "0 \"kg\"", "one fewer");

    std::printf("\n-- negative numbers in red --\n");
    auto grid = Grid();
    Enter(*grid, 0, 0, "-5");
    Enter(*grid, 1, 0, "5");
    grid->Select(CellRange(0, 0, 1, 0));
    Check(!grid->GetActiveCellNegativeRed(), "off at first");
    grid->SetSelectionNegativeRed(true);
    Check(grid->GetActiveCellNegativeRed(), "on for the selection");
    const auto color = grid->GetCell(0, 0)->GetFormatColor();
    Check(color && color->r > 150 && color->g < 100, "-5 is red");
    Check(!grid->GetCell(1, 0)->GetFormatColor(), "5 is not");
    CheckText(Shown(*grid, 0, 0), "-5", "the number itself is written as before");
    grid->SetSelectionNumberFormat(NumberFormat::Percentage(0));
    grid->SetSelectionNegativeRed(true);
    CheckText(Shown(*grid, 0, 0), "-500%", "any number format can have it");
    Check(grid->GetCell(0, 0)->GetFormatColor().has_value(), "a percentage too");

    std::printf("\n-- through the file formats --\n");
    grid = Grid();
    Enter(*grid, 0, 0, "12.5");
    Enter(*grid, 1, 0, "-1481.11 €");
    Enter(*grid, 2, 0, "-7");
    Enter(*grid, 3, 0, "46377");
    grid->SelectCell(0, 0);
    grid->SetSelectionNumberFormat(NumberFormatFromCode("0.0 \"kg\""));
    grid->SelectCell(2, 0);
    grid->SetSelectionNegativeRed(true);
    grid->SelectCell(3, 0);
    grid->SetSelectionNumberFormat(NumberFormatFromCode("D MMMM YYYY"));
    const std::string dated = Shown(*grid, 3, 0);
    const auto dir = std::filesystem::temp_directory_path();
    for (const char* extension : {".xlsx", ".ods"}) {
        const auto path = dir / (std::string("uc-spreadsheet-entry-test") + extension);
        const bool saved = grid->SaveToFile(PathToUtf8(path));
        auto read = Grid();
        const bool loaded = saved && read->LoadFromFile(PathToUtf8(path));
        Check(loaded, std::string(extension) + ": written and read");
        if (loaded) {
            CheckText(Shown(*read, 0, 0), "12.5 kg", std::string(extension) + ": the code");
            Check(Near(read->GetCellNumber(1, 0), -1481.11), std::string(extension) + ": the amount is a number, " + Shown(*read, 1, 0));
            const SpreadsheetCell* negative = read->GetActiveSheet()->GetCellIfExists(2, 0);
            Check(negative && negative->GetFormatColor().has_value(), std::string(extension) + ": red negatives");
            CheckText(Shown(*read, 3, 0), dated, std::string(extension) + ": the date's code");
        }
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }
}

void DeleteAndCut() {
    std::printf("\n-- Delete --\n");
    auto grid = Grid();
    Enter(*grid, 0, 0, "1");
    Enter(*grid, 0, 1, "2");
    Enter(*grid, 1, 0, "text");
    grid->Select(CellRange(0, 0, 1, 1));
    grid->SetSelectionBackgroundColor(Color(255, 255, 0));
    Check(Key(*grid, UCKeys::Delete), "Delete is taken");
    Check(Shown(*grid, 0, 0).empty() && Shown(*grid, 0, 1).empty() && Shown(*grid, 1, 0).empty(), "every selected value is gone");
    const SpreadsheetCell* cell = grid->GetActiveSheet()->GetCellIfExists(0, 0);
    Check(cell && cell->GetStyle().fill.HasFill() && cell->GetStyle().fill.foregroundColor.b == 0, "the fill stays");
    grid->Undo();
    Check(Shown(*grid, 0, 0) == "1" && Shown(*grid, 0, 1) == "2" && Shown(*grid, 1, 0) == "text", "one undo brings all of it back");
    grid->SelectCell(0, 1);
    Key(*grid, UCKeys::NumPadDelete);
    Check(Shown(*grid, 0, 1).empty(), "the keypad's Delete does the same");
    grid->SelectCell(1, 0);
    Key(*grid, UCKeys::Backspace);
    Check(Shown(*grid, 1, 0).empty(), "and Backspace");

    std::printf("\n-- cut --\n");
    Enter(*grid, 0, 0, "7");
    grid->SelectCell(0, 0);
    grid->Cut();
    Check(Shown(*grid, 0, 0) == "7", "a cut cell keeps its value until it is pasted");
    Key(*grid, UCKeys::Escape);
    Check(!grid->HasClipboardData(), "Escape ends the cut");
    grid->Cut();
    grid->SelectCell(3, 3);
    grid->Paste();
    Check(Shown(*grid, 0, 0).empty() && Shown(*grid, 3, 3) == "7", "pasted, it has moved");
}

void Formulas() {
    std::printf("\n-- a formula completed --\n");
    CheckText(CompleteFormulaText("=SUM(A1:A3"), "=SUM(A1:A3)", "one bracket");
    CheckText(CompleteFormulaText("=ROUND(SUM(A1:A3),2"), "=ROUND(SUM(A1:A3),2)", "the outer one");
    CheckText(CompleteFormulaText("=IF(A1=\"x"), "=IF(A1=\"x\")", "a quotation mark");
    CheckText(CompleteFormulaText("text ("), "text (", "a text is left alone");
    auto grid = Grid();
    const FormulaFunctionLibrary& library = grid->GetFormulaEngine()->GetFunctionLibrary();
    std::printf("    =SUMIF(         %s\n", FormulaCompletionHint("=SUMIF(", library).c_str());
    std::printf("    =SUMIF(A1:A9,   %s\n", FormulaCompletionHint("=SUMIF(A1:A9,", library).c_str());
    const std::string hint = FormulaCompletionHint("=SUMIF(A1:A9,", library);
    Check(hint.find("{criteria}") != std::string::npos && hint.back() == ')', "the missing argument and the bracket are hinted");
    CheckText(FormulaCompletionHint("=SUM(", library, "A1:A3"), "A1:A3)", "the proposed range stands in for the argument");
    CheckText(FormulaCompletionHint("=SUM(A1:A3", library), ")", "only the bracket is missing");
    CheckText(FormulaCompletionHint("=SUM(A1:A3)", library), "", "nothing is");
    size_t start = 0, end = 0;
    Check(FormulaNameAtCaret("=1+SU", 5, start, end) && start == 3 && end == 5, "=1+SU| is typing a name");
    Check(!FormulaNameAtCaret("=\"SU", 4, start, end), "in quotes it is text");
    Check(!FormulaArgumentHelp("SUMIF", "criteria").empty(), "criteria: " + FormulaArgumentHelp("SUMIF", "criteria"));

    for (int row = 0; row < 3; ++row) Enter(*grid, row, 0, std::to_string(row + 1));
    Enter(*grid, 5, 0, "=SUM(A1:A3");
    CheckText(grid->GetCellFormula(5, 0), "=SUM(A1:A3)", "entered without its bracket");
    Check(grid->GetCellNumber(5, 0) == 6.0, "it calculates");

    std::printf("\n-- the range of a new SUM --\n");
    auto proposed = [&grid](int row, int col) {
        const CellRange range = grid->ProposeFunctionRange("SUM", row, col);
        return range.start.IsValid() ? range.ToString() : std::string("none");
    };
    grid = Grid();
    CheckText(proposed(5, 5), "none", "an empty sheet");
    grid->SetCellValue(0, 1, std::string("Amount"));
    for (int row = 1; row <= 4; ++row) grid->SetCellValue(row, 1, 10.0 * row);   // B2:B5
    CheckText(proposed(5, 1), "B2:B5", "the column above, not its heading");
    CheckText(proposed(6, 1), "B2:B5", "over one blank row");
    grid->SetCellValue(9, 0, std::string("Total"));
    for (int col = 1; col <= 3; ++col) grid->SetCellValue(9, col, 1.0 * col);    // B10:D10
    CheckText(proposed(9, 4), "B10:D10", "the row at the left");
    Check(!grid->ProposeFunctionRange("ROUND", 5, 1).start.IsValid(), "ROUND takes no range");
    grid->SelectCell(5, 1);
    grid->InsertFunction("SUM");
    CheckText(grid->GetEditBuffer(), "=SUM(B2:B5)", "the SUM button below the column");
    grid->StopEditing(true);
    Check(grid->GetCellNumber(5, 1) == 100.0, "adds up 100");
    CheckText(proposed(6, 1), "B6", "right below a total: the total alone");
    grid->Select(CellRange(1, 1, 4, 1));
    grid->InsertFunction("AVERAGE");
    if (grid->IsEditing()) grid->StopEditing(true);
    bool found = false;
    for (int row = 5; row < 9; ++row) found = found || grid->GetCellFormula(row, 1) == "=AVERAGE(B2:B5)";
    Check(found, "a selection of numbers gets its average below it");
}

void RowsAndColumns() {
    std::printf("\n-- rows and columns --\n");
    auto grid = Grid();
    for (int i = 0; i < 6; ++i) grid->SetCellValue(i, i, 1.0 * (i + 1));
    grid->SetCellFormula(9, 0, "=B2+F6");
    grid->Select(CellRange(1, 0, 2, 0));
    grid->InsertSelectedRows();
    Check(Shown(*grid, 3, 1) == "2" && Shown(*grid, 1, 1).empty() && Shown(*grid, 2, 1).empty(), "two rows inserted above rows 2 and 3");
    CheckText(grid->GetCellFormula(11, 0), "=B4+F8", "the formula follows");
    Check(grid->GetSelection().start.row == 1 && grid->GetSelection().end.row == 2, "the new rows are selected");
    grid->DeleteSelectedRows();
    CheckText(grid->GetCellFormula(9, 0), "=B2+F6", "and deleted again");
    grid->SelectCell(1, 1);
    grid->InsertSelectedRows(true);
    Check(Shown(*grid, 1, 1) == "2" && Shown(*grid, 3, 2) == "3", "one row below");
    grid->Undo();
    Check(Shown(*grid, 2, 2) == "3", "undone");
    grid->SelectCell(1, 1);
    grid->InsertSelectedColumns();
    Check(Shown(*grid, 1, 2) == "2" && Shown(*grid, 1, 1).empty(), "a column left of B");
    grid->DeleteSelectedColumns();
    Check(Shown(*grid, 1, 1) == "2", "deleted");
    grid->SelectColumn(1);
    grid->InsertSelectedColumns(true);
    Check(Shown(*grid, 1, 1) == "2" && Shown(*grid, 2, 3) == "3", "a column right of a selected column B");
    grid->DeleteSelectedColumns();
    grid->SelectColumn(1);
    grid->InsertSelectedRows();
    Check(Shown(*grid, 1, 1) == "2", "whole columns insert no rows");
    grid->SelectRow(1);
    grid->DeleteSelectedColumns();
    Check(Shown(*grid, 1, 1) == "2", "and whole rows delete no columns");
    grid->SelectColumn(2);
    grid->SetSelectedColumnsHidden(true);
    Check(grid->IsColumnHidden(2), "column C hidden");
    grid->SelectColumn(1);
    grid->SetSelectedColumnsHidden(false);
    Check(!grid->IsColumnHidden(2), "shown again from its neighbour");
    grid->SelectRow(3);
    grid->SetSelectedRowsHidden(true);
    Check(grid->IsRowHidden(3), "row 4 hidden");
    grid->SelectRow(4);
    grid->SetSelectedRowsHidden(false);
    Check(!grid->IsRowHidden(3), "shown again");
    Check(grid->GetColumnWidth(0) == 85, "a new sheet's columns are 85 px wide");
}

void Menus() {
    std::printf("\n-- the menus --\n");
    auto grid = Grid();
    Enter(*grid, 0, 0, "-5");
    grid->SelectCell(0, 0);
    const auto cell = BuildSpreadsheetCellMenuItems(grid.get());
    std::printf("    %s\n", Labels(cell).c_str());
    for (const char* label : {"Cut", "Copy", "Paste", "Clear contents", "Insert", "Delete", "Number", "Spelling"})
        Check(Find(cell, label) != nullptr, std::string("the cell menu has ") + label);
    if (const MenuItemData* clear = Find(cell, "Clear contents")) {
        clear->onClick();
        Check(Shown(*grid, 0, 0).empty(), "Clear contents clears it");
        grid->Undo();
    }
    if (const MenuItemData* number = Find(cell, "Number")) {
        const MenuItemData* red = Find(number->subItems, "Highlight negative numbers");
        Check(red && !red->checked && Find(number->subItems, "Custom format...") && Find(number->subItems, "Convert text to numbers"),
              "Number: red negatives, a custom format, text to numbers");
        if (red && red->onToggle) red->onToggle(true);
        Check(grid->GetActiveCellNegativeRed(), "the tick turns red negatives on");
    }
    grid->SelectColumn(0);
    const auto columns = BuildSpreadsheetHeaderMenuItems(grid.get(), true);
    std::printf("    %s\n", Labels(columns).c_str());
    for (const char* label : {"Format", "Column width...", "Optimal width", "Insert columns left", "Insert columns right",
                              "Delete columns", "Clear contents", "Hide", "Show", "Cut", "Copy", "Paste"})
        Check(Find(columns, label) != nullptr, std::string("the column header menu has ") + label);
    if (const MenuItemData* insert = Find(columns, "Insert columns left")) insert->onClick();
    Check(Shown(*grid, 0, 1) == "-5", "Insert columns left moves the value to B1");
    grid->SelectRow(0);
    const auto rows = BuildSpreadsheetHeaderMenuItems(grid.get(), false);
    std::printf("    %s\n", Labels(rows).c_str());
    if (const MenuItemData* remove = Find(rows, "Delete rows")) remove->onClick();
    Check(Shown(*grid, 0, 1).empty(), "Delete rows deletes the row");
}

} // namespace

int main() {
    std::printf("=== Spreadsheet: entries, formats, formulas, rows and columns ===\n");
    NumberEntries();
    NumberFormats();
    DeleteAndCut();
    Formulas();
    RowsAndColumns();
    Menus();
    std::printf("\n%s: %d failed\n", failures ? "FAILED" : "PASSED", failures);
    return failures;
}
