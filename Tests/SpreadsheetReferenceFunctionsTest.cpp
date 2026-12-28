// Tests/SpreadsheetReferenceFunctionsTest.cpp
// ROW, COLUMN, OFFSET and INDIRECT where the result depends on more than the
// formula: Tests/Spreadsheet/FormulaReference.tsv holds what they give over a
// sheet that stands still, this
//  - ROW() and COLUMN(), the formula's own cell: copied, moved by an inserted
//    row, in a conditional format (every second row) and in an array formula;
//  - OFFSET and INDIRECT following the cells they end up reading - a number,
//    a formula, a cell calculated later, another sheet - and the cells that
//    say which ones those are;
//  - the cells between two references, one of them calculated
//    (A1:INDEX(A:A,3)): the cells in between are read too;
//  - hidden rows left out one by one: SUBTOTAL(103, OFFSET(...)), and one
//    total over several sheets named in cells;
//  - =A:A and =ROW(A:A) spill from row 1 only, and never grow by themselves;
//  - a workbook saved and loaded as .xlsx and .ods: the same formulas, the
//    same results, still followed.
//
// Usage: SpreadsheetReferenceFunctionsTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetFormula.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

using Grid = std::shared_ptr<UltraCanvasSpreadsheet>;

Grid NewGrid() { return std::make_shared<UltraCanvasSpreadsheet>("grid", 0, 0, 900, 600); }

// The cell's text: "7", "#REF!".
void Is(const Grid& grid, int row, int col, const std::string& expected, const std::string& what) {
    const std::string shown = grid->GetCellDisplayValue(row, col);
    Check(shown == expected, what + (shown == expected ? " = " + shown : " is " + shown + ", not " + expected));
}

void OwnCell() {
    std::printf("\n-- ROW() and COLUMN(): the formula's own cell --\n");
    Grid grid = NewGrid();
    grid->SetCellFormula(4, 2, "=ROW()");              // C5
    grid->SetCellFormula(4, 3, "=COLUMN()");           // D5
    grid->SetCellFormula(5, 2, "=ROW()*10+COLUMN()");  // C6
    grid->SetCellFormula(0, 0, "=ROW(A1)");            // A1, about itself: nothing circular
    Is(grid, 4, 2, "5", "ROW() in C5");
    Is(grid, 4, 3, "4", "COLUMN() in D5");
    Is(grid, 5, 2, "63", "ROW()*10+COLUMN() in C6");
    Is(grid, 0, 0, "1", "ROW(A1) in A1");

    grid->SelectCell(4, 2);
    grid->Copy();
    grid->SelectCell(8, 5);
    grid->Paste();
    Is(grid, 8, 5, "9", "copied to F9");

    grid->InsertRowsAt(2, 3);
    Is(grid, 7, 2, "8", "three rows inserted above C5: ROW()");
    Is(grid, 11, 5, "12", "and the copy");
    Is(grid, 0, 0, "1", "A1 above them");
    grid->DeleteRowsAt(2, 3);
    Is(grid, 4, 2, "5", "deleted again");

    SpreadsheetSheet* sheet = grid->GetActiveSheet();
    sheet->SetArrayFormula(CellRange(1, 7, 3, 7), "=ROW()");      // H2:H4, Ctrl+Shift+Enter
    sheet->SetArrayFormula(CellRange(1, 8, 1, 10), "=COLUMN()");  // I2:K2
    grid->RecalculateAll();
    Check(grid->GetCellDisplayValue(1, 7) == "2" && grid->GetCellDisplayValue(2, 7) == "3" &&
              grid->GetCellDisplayValue(3, 7) == "4", "{=ROW()} over H2:H4 is 2, 3, 4");
    Check(grid->GetCellDisplayValue(1, 8) == "9" && grid->GetCellDisplayValue(1, 10) == "11",
          "{=COLUMN()} over I2:K2 is 9, 10, 11");

    // Every second row in colour: the most common use of ROW().
    ConditionalFormatRule rule;
    rule.type = ConditionalFormatType::Expression;
    rule.formula1 = "=MOD(ROW(),2)=0";
    rule.style.fill = CellFill::Solid(Color(230, 230, 230));
    ConditionalFormat stripes;
    stripes.range = CellRange(20, 0, 25, 3);
    stripes.rules.push_back(rule);
    sheet->AddConditionalFormat(stripes);
    std::string pattern;
    for (int row = 20; row < 26; ++row) {
        pattern += sheet->GetConditionalFormatting(row, 1).style.has_value() ? 'x' : '.';
    }
    Check(pattern == ".x.x.x", "a conditional format =MOD(ROW(),2)=0 holds in rows 22, 24, 26 [" + pattern + "]");
}

void Offset() {
    std::printf("\n-- OFFSET follows the cells it ends up reading --\n");
    Grid grid = NewGrid();
    for (int r = 0; r < 6; ++r) grid->SetCellValue(r, 0, (r + 1) * 10.0);   // A1:A6 = 10 .. 60
    grid->SetCellValue(0, 1, 2.0);                                         // B1, how far
    grid->SetCellFormula(0, 2, "=OFFSET(A1,B1,0)");                        // C1
    grid->SetCellFormula(1, 2, "=SUM(OFFSET(A1,0,0,B1,1))");               // C2
    grid->SetCellFormula(2, 2, "=C1+1");                                   // C3, reads the result
    Is(grid, 0, 2, "30", "OFFSET(A1,B1,0) with B1 = 2");
    Is(grid, 1, 2, "30", "SUM(OFFSET(A1,0,0,B1,1))");
    grid->SetCellValue(2, 0, 35.0);                                        // A3, named nowhere
    Is(grid, 0, 2, "35", "after A3 = 35");
    Is(grid, 2, 2, "36", "and the formula that reads it");
    grid->SetCellValue(0, 1, 4.0);
    Is(grid, 0, 2, "50", "after B1 = 4");
    Is(grid, 1, 2, "105", "and the sum of four");
    grid->SetCellValue(2, 0, 30.0);
    Is(grid, 1, 2, "100", "of which one changes");
    grid->Undo();
    Is(grid, 1, 2, "105", "and is undone");

    grid->SetCellFormula(4, 0, "=E9*2");                                   // A5, a formula itself
    grid->SetCellValue(8, 4, 21.0);                                        // E9
    Is(grid, 0, 2, "42", "the cell it reads is a formula, of a cell that changes");

    grid->SetCellFormula(9, 9, "=OFFSET(K10,0,1)");                        // J10 -> L10, calculated later
    grid->SetCellFormula(9, 11, "=A1+1");
    grid->RecalculateAll();
    Is(grid, 9, 9, "11", "a formula further on is calculated first");

    grid->SetCellFormula(5, 6, "=OFFSET(G6,-1,0)");                        // G6, from itself upwards
    grid->SetCellValue(4, 6, 7.0);
    Is(grid, 5, 6, "7", "from its own cell to the one above: not circular");

    // The total that keeps reaching to the row above it.
    grid->SetCellValue(0, 13, 1.0);
    grid->SetCellValue(1, 13, 2.0);
    grid->SetCellFormula(2, 13, "=SUM(N1:OFFSET(N3,-1,0))");
    Is(grid, 2, 13, "3", "SUM(N1:OFFSET(N3,-1,0))");
    grid->InsertRowsAt(2, 1);
    grid->SetCellValue(2, 13, 10.0);
    Is(grid, 3, 13, "13", "takes in the row inserted right above it [" + grid->GetCellFormula(3, 13) + "]");

    // Spilled, and spilling more when asked for more.
    grid->SetCellValue(0, 15, 2.0);                                        // P1
    grid->SetCellFormula(0, 16, "=OFFSET(A1,0,0,P1)");                     // Q1
    Check(grid->GetCellDisplayValue(1, 16) == "20" && grid->GetCellDisplayValue(2, 16).empty(), "OFFSET spills two rows");
    grid->SetCellValue(0, 15, 4.0);
    Check(grid->GetCellDisplayValue(3, 16) == "35", "and four when P1 says so [" + grid->GetCellDisplayValue(3, 16) + "]");
}

void Indirect() {
    std::printf("\n-- INDIRECT follows the cells a text names --\n");
    Grid book = NewGrid();
    book->AddSheet("My Data");
    book->SetActiveSheet(1);
    book->SetCellValue(0, 0, 3.0);
    book->SetCellValue(1, 0, 4.0);
    book->SetActiveSheet(0);
    book->SetCellValue(0, 0, 100.0);
    book->SetCellValue(1, 0, 200.0);
    book->SetCellValue(0, 1, std::string("A1"));                                        // B1
    book->SetCellFormula(0, 2, "=INDIRECT(B1)");                           // C1
    book->SetCellFormula(1, 2, "=SUM(INDIRECT(\"'My Data'!A1:A2\"))");     // C2
    book->SetCellFormula(2, 2, "=INDIRECT(\"'My Data'!\"&B1)");            // C3
    book->SetCellFormula(3, 2, "=INDIRECT(\"R[-1]C\",FALSE)");             // C4, the cell above
    book->SetCellFormula(4, 2, "=SUM(INDIRECT(\"R1C1:R2C1\",FALSE))");     // C5
    book->SetCellFormula(5, 2, "=SUM(INDIRECT(\"Amounts\"))");             // C6
    Is(book, 0, 2, "100", "INDIRECT(B1), B1 = A1");
    Is(book, 1, 2, "7", "SUM(INDIRECT(\"'My Data'!A1:A2\"))");
    Is(book, 2, 2, "3", "INDIRECT(\"'My Data'!\"&B1)");
    Is(book, 3, 2, "3", "INDIRECT(\"R[-1]C\",FALSE), the cell above");
    Is(book, 4, 2, "300", "SUM(INDIRECT(\"R1C1:R2C1\",FALSE))");
    Is(book, 5, 2, "#REF!", "a name that does not exist");
    book->AddNamedRange("Amounts", CellRange(0, 0, 1, 0));
    book->Recalculate();
    book->SetCellValue(1, 0, 250.0);
    Is(book, 5, 2, "350", "and once it does");
    book->SetCellValue(0, 1, std::string("A2"));
    Is(book, 0, 2, "250", "after B1 = A2");
    Is(book, 2, 2, "4", "on the other sheet too");
    book->SetActiveSheet(1);
    book->SetCellValue(1, 0, 44.0);
    book->SetActiveSheet(0);
    Is(book, 2, 2, "44", "after a change on that sheet");
    Is(book, 1, 2, "47", "and in the sum of its cells");
    book->SetCellValue(0, 1, std::string("Z99"));
    Is(book, 0, 2, "0", "a cell with nothing in it");
    book->SetCellValue(0, 1, std::string("no cell"));
    Is(book, 0, 2, "#REF!", "a text that names none");

    book->SetCellFormula(0, 4, "=SEQUENCE(3)");                            // E1, spills E1:E3
    book->SetCellFormula(0, 5, "=SUM(INDIRECT(\"E1#\"))");
    Is(book, 0, 5, "6", "SUM(INDIRECT(\"E1#\"))");

    // The text stays when rows move, as in Excel: that is what it is for.
    book->SetCellValue(0, 1, std::string("A1"));
    book->InsertRowsAt(0, 1);
    Is(book, 1, 2, "0", "INDIRECT(B2) still reads A1, now empty");
}

void Between() {
    std::printf("\n-- the cells between two references --\n");
    Grid grid = NewGrid();
    for (int r = 0; r < 5; ++r) grid->SetCellValue(r, 0, r + 1.0);
    grid->SetCellValue(0, 3, 3.0);                                         // D1
    grid->SetCellFormula(0, 7, "=SUM(A1:INDEX(C1:C9,D1))");                // H1: A1:C3
    Is(grid, 0, 7, "6", "SUM(A1:INDEX(C1:C9,D1))");
    grid->SetCellValue(1, 0, 20.0);                                        // A2: written in no formula
    Is(grid, 0, 7, "24", "follows a cell in between");
    grid->SetCellValue(0, 3, 5.0);
    Is(grid, 0, 7, "33", "and the end when it moves");
    Check(grid->GetCellFormula(0, 7) == "=SUM(A1:INDEX(C1:C9,D1))", "the formula reads as it was written");

    // Rows hidden one by one are left out of the count.
    grid->SetCellFormula(0, 5, "=SUMPRODUCT(SUBTOTAL(103,OFFSET(A1,ROW(A1:A5)-ROW(A1),0))*(A1:A5>1))");
    Is(grid, 0, 5, "4", "counting visible rows over 1");
    grid->SetRowHidden(3, true);
    grid->Recalculate();
    Is(grid, 0, 5, "3", "with row 4 hidden");
}

void SeveralSheets() {
    std::printf("\n-- a total over sheets whose names are in cells --\n");
    Grid book = NewGrid();
    for (int s = 0; s < 3; ++s) {
        const std::string name = "Month " + std::to_string(s + 1);
        if (s == 0) book->GetSheet(0)->SetName(name);
        else book->AddSheet(name);
        book->SetActiveSheet(s);
        for (int r = 0; r < 4; ++r) {
            book->SetCellValue(r, 0, std::string(r % 2 ? "North" : "South"));
            book->SetCellValue(r, 1, (s + 1) * 100.0 + r);
        }
    }
    book->AddSheet("Total");
    book->SetActiveSheet(3);
    for (int s = 0; s < 3; ++s) book->SetCellValue(s, 7, "Month " + std::to_string(s + 1));   // H1:H3
    book->SetCellFormula(0, 0, "=SUMPRODUCT(SUMIF(INDIRECT(\"'\"&H1:H3&\"'!A1:A4\"),\"North\","
                               "INDIRECT(\"'\"&H1:H3&\"'!B1:B4\")))");
    Is(book, 0, 0, "1212", "North on three sheets");   // 101+103 + 201+203 + 301+303
    book->SetCellValue(2, 7, std::string("Month 1"));
    Is(book, 0, 0, "812", "with the first one twice instead of the third");
}

void WholeColumns() {
    std::printf("\n-- a whole column spills from the first row only --\n");
    Grid grid = NewGrid();
    for (int r = 0; r < 5; ++r) grid->SetCellValue(r, 0, r + 1.0);
    grid->SetCellFormula(0, 1, "=A:A");                                    // B1
    grid->SetCellFormula(0, 2, "=ROW(A:A)*10");                            // C1
    grid->SetCellFormula(2, 3, "=A:A");                                    // D3
    grid->SetCellFormula(2, 4, "=ROW(A:A)");                               // E3
    grid->SetCellFormula(2, 5, "=FILTER(A:A,A:A>3)");                      // F3
    grid->SetCellFormula(2, 6, "=SUM(A:A)");                               // G3
    for (int i = 0; i < 3; ++i) grid->SetCellValue(0, 0, i + 1.0);
    Check(grid->GetCellDisplayValue(4, 1) == "5" && grid->GetCellDisplayValue(4, 2) == "50", "=A:A and =ROW(A:A)*10 in row 1");
    Is(grid, 2, 3, "#SPILL!", "=A:A in D3");
    Is(grid, 2, 4, "#SPILL!", "=ROW(A:A) in E3");
    Check(grid->GetCellDisplayValue(2, 5) == "4" && grid->GetCellDisplayValue(3, 5) == "5", "=FILTER(A:A,A:A>3) in F3 is 4, 5");
    Is(grid, 2, 6, "17", "=SUM(A:A) in G3");
    Check(grid->GetActiveSheet()->GetUsedRange().end.row == 4, "and nothing grew with each calculation");
}

void Help() {
    std::printf("\n-- typing them --\n");
    FormulaFunctionLibrary library;
    Check(library.GetSignature("OFFSET") == "OFFSET(reference, rows, cols, [height], [width])",
          "OFFSET's arguments [" + library.GetSignature("OFFSET") + "]");
    Check(library.GetSignature("INDIRECT") == "INDIRECT(ref_text, [a1])", "INDIRECT's arguments");
    Check(library.GetSignature("ROW") == "ROW([reference])", "ROW's argument");
    const std::string hint = FormulaCompletionHint("=OFFSET(", library);
    Check(hint == "{cell range}, {rows}, {cols})", "=OFFSET( hints at what is missing [" + hint + "]");
    Check(FormulaArgumentHelp("INDIRECT", "a1") == FormulaArgumentHelp("VLOOKUP", "range_lookup"),
          "a1 is explained as true or false");
}

// A loaded formula keeps some of its file's spelling: ';' between arguments
// and FALSE() in an .ods, 'Data'.A1 for a cell of another sheet.
std::string AsExcelWrites(std::string text) {
    static const std::pair<std::string, std::string> spellings[] = {
        {";", ","}, {"FALSE()", "FALSE"}, {"'Data'.", "Data!"}, {"Data.", "Data!"}};
    for (const auto& [from, to] : spellings) {
        for (size_t at; (at = text.find(from)) != std::string::npos;) text.replace(at, from.size(), to);
    }
    return text;
}

void Files() {
    std::printf("\n-- saved and loaded --\n");
    std::error_code ec;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path dir = fs::temp_directory_path() / PathFromUtf8("uc-reference-functions-" + std::to_string(stamp));
    fs::create_directories(dir, ec);

    struct { const char* formula; const char* result; } const cells[] = {
        {"=ROW()", "1"}, {"=COLUMN(D7)", "4"}, {"=OFFSET(A1,2,0)", "30"}, {"=SUM(OFFSET(A1,1,0,,1))", "20"},
        {"=SUM(OFFSET(A1,0,0,3,1))", "60"}, {"=INDIRECT(\"A2\")", "20"}, {"=INDIRECT(\"R2C1\",FALSE)", "20"},
        {"=SUM(INDIRECT(\"Data!A1:A2\"))", "11"}, {"=SUM(A1:OFFSET(A4,-1,0))", "60"},
        {"=SUM(OFFSET(Data!A1,0,0,2))", "11"}, {"=SUM(A1:INDEX(A1:A3,2))", "30"}};
    Grid book = NewGrid();
    book->AddSheet("Data");
    book->SetActiveSheet(1);
    book->SetCellValue(0, 0, 5.0);
    book->SetCellValue(1, 0, 6.0);
    book->SetActiveSheet(0);
    for (int r = 0; r < 3; ++r) book->SetCellValue(r, 0, (r + 1) * 10.0);
    int row = 0;
    for (const auto& c : cells) book->SetCellFormula(row++, 2, c.formula);
    book->GetActiveSheet()->SetArrayFormula(CellRange(0, 4, 2, 4), "=ROW()");   // E1:E3
    book->RecalculateAll();

    for (const char* extension : {".xlsx", ".ods"}) {
        const std::string path = PathToUtf8(dir / PathFromUtf8(std::string("book") + extension));
        Check(book->SaveToFile(path), std::string("saved as ") + extension + " " + book->GetLastError());
        Grid loaded = NewGrid();
        if (!loaded->LoadFromFile(path)) {
            Check(false, std::string(extension) + " loads: " + loaded->GetLastError());
            continue;
        }
        loaded->SetActiveSheet(0);
        for (int pass = 0; pass < 2; ++pass) {
            row = 0;
            std::string wrong;
            for (const auto& c : cells) {
                const std::string text = AsExcelWrites(loaded->GetCellFormula(row, 2));
                const std::string shown = loaded->GetCellDisplayValue(row, 2);
                if (text != c.formula || shown != c.result) wrong += " " + text + " = " + shown;
                ++row;
            }
            Check(wrong.empty(), std::string(extension) + (pass ? ", all calculated again" : "") +
                                     ": the formulas and their results" + wrong);
            loaded->RecalculateAll();
        }
        Check(loaded->GetCellDisplayValue(2, 4) == "3", std::string(extension) + ": {=ROW()} over E1:E3 ends in 3");
        loaded->SetCellValue(2, 0, 31.0);
        Is(loaded, 2, 2, "31", std::string(extension) + ": OFFSET follows A3 after loading");
        Is(loaded, 8, 2, "61", std::string(extension) + ": and SUM(A1:OFFSET(A4,-1,0))");
    }
    fs::remove_all(dir, ec);
}

} // namespace

int main() {
    std::printf("=== Spreadsheet: ROW, COLUMN, OFFSET, INDIRECT ===\n");
    OwnCell();
    Offset();
    Indirect();
    Between();
    SeveralSheets();
    WholeColumns();
    Help();
    Files();
    std::printf("\n%d failure(s)\n", failures);
    return failures;
}
