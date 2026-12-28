// Tests/SpreadsheetCalculationTest.cpp
// What the spreadsheet calculates outside its formulas, against results
// worked out by hand (the formulas themselves: SpreadsheetFormulaReferenceTest).
//
//  - sorting: numbers, texts, truth values, errors and empty cells in their
//    order; a formula moves with its row and reads its row's cells there;
//  - filters by number, text and average, and SUBTOTAL over what they leave,
//    after rows are hidden by hand and shown again too;
//  - conditional formats: averages, duplicates, numbers without rounding noise;
//  - filling: series without noise, a trend, months, "Item 007";
//  - pivot tables: errors in the source, the deviation of large numbers,
//    items that differ only in case, groups of a third;
//  - files: shared formulas, dates counted from 1904, errors, dates as text,
//    times over 24 hours, whole columns, a sheet called Q1, and the same
//    values after .xlsx and .ods.
//
// No window. Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetPivot.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasZipPackage.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int failures = 0;
int checks = 0;

std::string Written(const SpreadsheetCell* cell) {
    if (!cell) return "";
    const CellValueVariant& v = cell->GetRawValue();
    if (auto* n = std::get_if<double>(&v)) return FormatFloatClassic(*n, 15);
    if (auto* c = std::get_if<CurrencyValue>(&v)) return FormatFloatClassic(c->amount, 15);
    if (auto* s = std::get_if<std::string>(&v)) return *s;
    if (auto* b = std::get_if<bool>(&v)) return *b ? "TRUE" : "FALSE";
    if (auto* e = std::get_if<CellErrorType>(&v)) return CellErrorToString(*e);
    return "";
}

void Expect(const std::string& got, const std::string& wanted, const std::string& what) {
    ++checks;
    if (got == wanted) return;
    ++failures;
    std::cout << "  [FAIL] " << what << "\n         is        " << got << "\n         should be " << wanted << "\n";
}

// The cells of a column from `row` on, with blanks between them.
std::string Column(const SpreadsheetSheet& sheet, int col, int row, int count) {
    std::string out;
    for (int r = row; r < row + count; ++r) {
        if (r > row) out += " ";
        const std::string value = Written(sheet.GetCellIfExists(r, col));
        out += value.empty() ? "-" : value;
    }
    return out;
}

std::string Formulas(const SpreadsheetSheet& sheet, int col, int row, int count) {
    std::string out;
    for (int r = row; r < row + count; ++r) {
        const SpreadsheetCell* cell = sheet.GetCellIfExists(r, col);
        out += (r > row ? " " : "") + (cell && cell->HasFormula() ? cell->GetFormulaText() : std::string("-"));
    }
    return out;
}

void Type(SpreadsheetSheet& sheet, int row, int col, const std::vector<std::string>& down) {
    for (size_t i = 0; i < down.size(); ++i) {
        const int at = row + static_cast<int>(i);
        if (down[i].empty()) continue;
        if (down[i][0] == '=') sheet.SetCellFormula(at, col, down[i]);
        else sheet.SetCellValueFromString(at, col, down[i], false);
    }
}

// ===== SORTING =====

void TestSorting() {
    UltraCanvasSpreadsheet book("Sort", 0, 0, 400, 300);
    SpreadsheetSheet& sheet = *book.GetSheet(0);
    Type(sheet, 0, 0, {"b", "10", "", "TRUE", "=NA()", "2", "a", "FALSE", "-1"});
    book.RecalculateAll();
    sheet.SortByColumn(CellRange(0, 0, 8, 0), 0, SortOrder::Ascending);
    Expect(Column(sheet, 0, 0, 9), "-1 2 10 a b FALSE TRUE #N/A -", "ascending: numbers, texts, truth values, errors, empty cells");
    sheet.SortByColumn(CellRange(0, 0, 8, 0), 0, SortOrder::Descending);
    Expect(Column(sheet, 0, 0, 9), "#N/A TRUE FALSE b a 10 2 -1 -", "descending: the same turned round, empty cells still last");

    // A price list: total = quantity * price, a share of the sum, a formula with $.
    Type(sheet, 0, 2, {"3", "1", "2"});
    Type(sheet, 0, 3, {"10", "20", "30"});
    Type(sheet, 0, 4, {"=C1*D1", "=C2*D2", "=C3*D3"});
    Type(sheet, 0, 5, {"=E1/SUM(E$1:E$3)", "=E2/SUM(E$1:E$3)", "=E3/SUM(E$1:E$3)"});
    book.RecalculateAll();
    Expect(std::to_string(sheet.CountFormulasReadingOtherRows(CellRange(0, 2, 2, 4))), "0", "formulas of their own row: nothing to warn of");
    sheet.SortByColumn(CellRange(0, 2, 2, 5), 2, SortOrder::Ascending);
    book.RecalculateAll();
    Expect(Formulas(sheet, 4, 0, 3), "=C1*D1 =C2*D2 =C3*D3", "a sorted formula reads its own row");
    Expect(Column(sheet, 4, 0, 3), "20 60 30", "and gives the row's result");
    Expect(Formulas(sheet, 5, 0, 1), "=E1/SUM(E$1:E$3)", "fixed rows stay fixed");
    Type(sheet, 0, 6, {"5", "=G1+D2", "=G2+D3"});
    Expect(std::to_string(sheet.CountFormulasReadingOtherRows(CellRange(0, 2, 2, 6))), "2", "a running total reads the row above");

    // Money sorts and adds as the number it is.
    Type(sheet, 10, 0, {"$20", "$3", "$100"});
    sheet.SortByColumn(CellRange(10, 0, 12, 0), 0, SortOrder::Ascending);
    Expect(Column(sheet, 0, 10, 3), "3 20 100", "amounts of money by their amount");
    const SpreadsheetCell* money = sheet.GetCellIfExists(10, 0);
    Expect(money && money->TryGetNumber() ? FormatFloatClassic(*money->TryGetNumber(), 15) : "nothing", "3",
           "an amount of money is a number to the status line");
}

// ===== FILTERS AND HIDDEN ROWS =====

std::string Shown(const SpreadsheetSheet& sheet, int first, int count) {
    std::string out;
    for (int r = first; r < first + count; ++r) if (!sheet.IsRowHidden(r)) out += (out.empty() ? "" : " ") + std::to_string(r + 1);
    return out;
}

void TestFilters() {
    UltraCanvasSpreadsheet book("Filter", 0, 0, 400, 300);
    SpreadsheetSheet& sheet = *book.GetSheet(0);
    Type(sheet, 0, 0, {"Value", "5", "50", "abc", "7", "TRUE", "-3", "ABC"});
    Type(sheet, 9, 0, {"=SUBTOTAL(109,A2:A8)", "=SUBTOTAL(9,A2:A8)", "=SUBTOTAL(102,A2:A8)", "=SUM(A2:A8)"});
    book.RecalculateAll();
    Expect(Column(sheet, 0, 9, 4), "59 59 4 59", "nothing hidden: all of it");

    book.Select(CellRange(0, 0, 7, 0));
    book.SetAutoFilter();
    ColumnFilter filter;
    const auto with = [&](FilterOperator op, const std::string& value) {
        filter = ColumnFilter();
        filter.op = op;
        if (!value.empty()) filter.values = {value};
        book.ApplyFilter(0, filter);
        return Shown(sheet, 0, 8);
    };
    Expect(with(FilterOperator::GreaterThan, "6"), "1 3 5", "greater than 6: 50 and 7, no text");
    Expect(Column(sheet, 0, 9, 4), "57 57 2 59", "SUBTOTAL over the rows the filter leaves");
    Expect(with(FilterOperator::LessThan, "6"), "1 2 7", "less than 6: 5 and -3");
    Expect(with(FilterOperator::Equals, "abc"), "1 4 8", "equal to a text, whatever its case");
    Expect(with(FilterOperator::Contains, "B"), "1 4 8", "contains a letter, whatever its case");
    Expect(with(FilterOperator::NotEquals, "abc"), "1 2 3 5 6 7", "and all others");
    Expect(with(FilterOperator::AboveAverage, ""), "1 3", "above the average of the numbers, 14.75");
    Expect(with(FilterOperator::BelowAverage, ""), "1 2 5 7", "and below it");
    Expect(with(FilterOperator::Top10, "2"), "1 3 5", "the two largest numbers");
    Expect(with(FilterOperator::Bottom10, "1"), "1 7", "the smallest number");
    book.ClearAllFilters();
    Expect(Shown(sheet, 0, 8), "1 2 3 4 5 6 7 8", "all rows again without filters");
    Expect(Column(sheet, 0, 9, 4), "59 59 4 59", "and SUBTOTAL has them again");

    // Saved while filtered, and one row hidden by hand above the list's end:
    // the file knows which is which.
    with(FilterOperator::Equals, "7");
    Expect(Column(sheet, 0, 9, 4), "7 7 1 59", "filtered to one value");
    std::error_code ec;
    for (const char* ending : {".xlsx", ".ods"}) {
        const std::string path = PathToUtf8(fs::temp_directory_path(ec) / (std::string("ultracanvas-filter-test") + ending));
        const bool ods = ending[1] == 'o';
        Expect((ods ? book.SaveODS(path) : book.SaveXLSX(path)) ? "saved" : "not saved", "saved", std::string("filtered as ") + ending);
        UltraCanvasSpreadsheet copy("Copy", 0, 0, 400, 300);
        Expect((ods ? copy.LoadODS(path) : copy.LoadXLSX(path)) ? "read" : "not read", "read", std::string("filtered from ") + ending);
        copy.RecalculateAll();
        Expect(Column(*copy.GetSheet(0), 0, 9, 4), "7 7 1 59", std::string("filtered, from ") + ending);
        fs::remove(PathFromUtf8(path), ec);
    }
    book.ClearAllFilters();

    book.SetRowsHidden(2, 2, true);
    Expect(Column(sheet, 0, 9, 2), "9 59", "a row hidden by hand: 109 leaves it out, 9 does not");
    book.SetRowsHidden(2, 2, false);
    Expect(Column(sheet, 0, 9, 2), "59 59", "and shown again");
}

// ===== CONDITIONAL FORMATS =====

void TestConditionalFormats() {
    UltraCanvasSpreadsheet book("Rules", 0, 0, 400, 300);
    SpreadsheetSheet& sheet = *book.GetSheet(0);
    const auto marked = [&](int col, int count, ConditionalFormatRule rule) {
        rule.style.font.bold = true;
        ConditionalFormat format;
        format.range = CellRange(0, col, count - 1, col);
        format.rules = {rule};
        sheet.SetConditionalFormats({format});
        std::string out;
        for (int r = 0; r < count; ++r) {
            const auto style = sheet.GetConditionalStyle(r, col);
            if (style && style->font.bold) out += (out.empty() ? "" : " ") + std::to_string(r + 1);
        }
        return out;
    };
    // 0.1 + 0.2 = 0.3 and an average of 0.2, neither of which a double holds.
    Type(sheet, 0, 0, {"0.1", "0.2", "0.3", "=0.1+0.2"});
    Type(sheet, 0, 1, {"0.1", "0.2", "0.3"});
    Type(sheet, 0, 2, {"3", "=1+2", "3.0", "x", "X", "", "4"});
    Type(sheet, 0, 3, {"5", "ab", "=NA()", "12", "AB"});
    book.RecalculateAll();
    ConditionalFormatRule rule;
    rule.type = ConditionalFormatType::CellValue;
    rule.op = ValidationOperator::Equal;
    rule.formula1 = "0.3";
    Expect(marked(0, 4, rule), "3 4", "equal to 0.3, calculated or typed");
    rule = ConditionalFormatRule();
    rule.type = ConditionalFormatType::AboveAverage;
    Expect(marked(1, 3, rule), "3", "above the average 0.2: only 0.3");
    rule.aboveAverage = false;
    Expect(marked(1, 3, rule), "1", "below the average 0.2: only 0.1");
    rule = ConditionalFormatRule();
    rule.type = ConditionalFormatType::DuplicateValues;
    Expect(marked(2, 7, rule), "1 2 3 4 5", "duplicates by value, texts whatever their case, empty cells never");
    rule.type = ConditionalFormatType::UniqueValues;
    Expect(marked(2, 7, rule), "7", "the only value there once");
    rule = ConditionalFormatRule();
    rule.type = ConditionalFormatType::CellValue;
    rule.op = ValidationOperator::Equal;
    rule.formula1 = "\"ab\"";
    Expect(marked(3, 5, rule), "2 5", "equal to a text, whatever its case; an error matches nothing");
    rule.type = ConditionalFormatType::Expression;
    rule.formula1 = "=D1>10";
    Expect(marked(3, 5, rule), "2 4 5", "a formula rule compares as a formula does: a text is above every number");
}

// ===== FILLING =====

void TestFilling() {
    SpreadsheetSheet sheet("Fill", 0);
    Type(sheet, 0, 0, {"0.1", "0.2"});
    sheet.AutoFill(CellRange(0, 0, 1, 0), CellRange(0, 0, 9, 0));
    const SpreadsheetCell* third = sheet.GetCellIfExists(2, 0);
    Expect(third && third->TryGetNumber() && *third->TryGetNumber() == 0.3 ? "0.3" : "0.30000000000000004", "0.3",
           "0.1, 0.2 goes on with 0.3, to the last digit");
    Expect(Column(sheet, 0, 0, 10), "0.1 0.2 0.3 0.4 0.5 0.6 0.7 0.8 0.9 1", "and so on up to 1");
    Type(sheet, 0, 1, {"1", "2", "4"});
    sheet.AutoFill(CellRange(0, 1, 2, 1), CellRange(0, 1, 4, 1));
    Expect(Column(sheet, 1, 3, 2), "5.33333333333333 6.83333333333333", "1, 2, 4: the line closest to them, as TREND has it");
    Type(sheet, 0, 2, {"Item 007"});
    sheet.AutoFill(CellRange(0, 2, 0, 2), CellRange(0, 2, 3, 2));
    Expect(Column(sheet, 2, 1, 3), "Item 008 Item 009 Item 010", "the zeros before a number stay");
    // The 15th of January and of February 2024, 31 days apart.
    sheet.GetCell(0, 3)->SetDateSerial(45306, CellValueType::Date);
    sheet.GetCell(1, 3)->SetDateSerial(45337, CellValueType::Date);
    sheet.AutoFill(CellRange(0, 3, 1, 3), CellRange(0, 3, 4, 3));
    std::string days;
    for (int r = 2; r < 5; ++r) {
        const SpreadsheetCell* cell = sheet.GetCellIfExists(r, 3);
        days += (r > 2 ? " " : "") + (cell && cell->TryGetNumber() ? FormatFloatClassic(*cell->TryGetNumber(), 15) : "none");
    }
    Expect(days, "45366 45397 45427", "15 January, 15 February: 15 March, 15 April, 15 May");
    Type(sheet, 0, 4, {"5", "3"});
    sheet.AutoFill(CellRange(0, 4, 1, 4), CellRange(0, 4, 4, 4));
    Expect(Column(sheet, 4, 2, 3), "1 -1 -3", "downwards through zero");
}

// ===== PIVOT TABLES =====

void TestPivots() {
    UltraCanvasSpreadsheet book("Pivot", 0, 0, 400, 300);
    SpreadsheetSheet& data = *book.GetSheet(0);
    data.SetName("Data");
    Type(data, 0, 0, {"Name", "East", "east", "West", "West", "EAST"});
    Type(data, 0, 1, {"Value", "1000000001", "1000000002", "4", "=1/0", "1000000003"});
    Type(data, 0, 2, {"Share", "0.1", "0.2", "0.3", "0.4", "0.5"});
    book.RecalculateAll();
    SpreadsheetPivotTable pivot;
    pivot.sourceSheet = "Data";
    pivot.sourceRange = CellRange(0, 0, 5, 2);
    PivotField names;
    names.column = 0;
    pivot.rowFields = {names};
    const auto results = [&](int column, PivotSummary summary) {
        PivotValueField value;
        value.column = column;
        value.summary = summary;
        pivot.valueFields = {value};
        PivotOutput out;
        std::string problem;
        if (!ComputeSpreadsheetPivot(pivot, data, out, &problem)) return problem;
        std::string text;
        for (const PivotOutputCell& cell : out.cells) {
            if (cell.kind == PivotCellKind::RowItem) text += (text.empty() ? "" : " ") + cell.text + ":";
            if (cell.kind == PivotCellKind::GrandTotalLabel) text += " all:";
            if (cell.kind != PivotCellKind::Value && cell.kind != PivotCellKind::GrandTotalValue) continue;
            text += cell.error != CellErrorType::NoError ? CellErrorToString(cell.error) : FormatFloatClassic(cell.number, 15);
        }
        return text;
    };
    Expect(results(1, PivotSummary::Sum), "East:3000000006 West:#DIV/0! all:#DIV/0!",
           "East and east are one item; an error in the source is the result, not left out");
    Expect(results(1, PivotSummary::Count), "East:3 West:2 all:5", "counting counts an error as an entry");
    Expect(results(2, PivotSummary::Sum), "East:0.8 West:0.7 all:1.5", "sums without rounding noise");
    pivot.sourceRange = CellRange(0, 0, 3, 2);
    // 1000000001 and 1000000002: the digits that tell them apart are lost
    // when the squares are summed first.
    Expect(results(1, PivotSummary::Var), "East:0.5 West: all:3.33333331666667e+17", "the variance of large numbers close together");

    // Groups of a third, and of a tenth: a value on a border is in the group above it.
    SpreadsheetSheet& steps = *book.AddSheet("Steps");
    Type(steps, 0, 0, {"X", "0", "0.1", "0.2", "0.3", "0.6", "0.7"});
    Type(steps, 0, 1, {"N", "1", "1", "1", "1", "1", "1"});
    pivot.sourceSheet = "Steps";
    pivot.sourceRange = CellRange(0, 0, 6, 1);
    pivot.rowFields[0].grouping.by = PivotGroupBy::NumberRange;
    pivot.rowFields[0].grouping.step = 0.1;
    PivotValueField count;
    count.column = 1;
    pivot.valueFields = {count};
    PivotOutput out;
    std::string problem;
    ComputeSpreadsheetPivot(pivot, steps, out, &problem);
    std::string groups;
    for (const PivotOutputCell& cell : out.cells) {
        if (cell.kind == PivotCellKind::RowItem) groups += (groups.empty() ? "" : " ") + cell.text;
        if (cell.kind == PivotCellKind::Value) groups += ":" + FormatFloatClassic(cell.number, 15);
    }
    Expect(groups, "0-0.1:1 0.1-0.2:1 0.2-0.3:1 0.3-0.4:1 0.6-0.7:1 0.7-0.8:1", "0.3 and 0.7 start their groups, and no name has rounding noise");
}

// ===== FILES =====

const char* kHead = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>";
#define OOXML "http://schemas.openxmlformats.org/"

// An .xlsx as other programs write them, with what ours never writes.
bool WriteForeignWorkbook(const std::string& path, bool from1904) {
    const std::string sheetNs = std::string(kHead) + "<worksheet xmlns=\"" OOXML "spreadsheetml/2006/main\"><sheetData>";
    std::string data = sheetNs, other = sheetNs;
    for (int i = 1; i <= 5; ++i) {
        const std::string n = std::to_string(i);
        data += "<row r=\"" + n + "\"><c r=\"A" + n + "\"><v>" + n + "</v></c>";
        if (i == 1) data += "<c r=\"B1\"><v>10</v></c>";
        // One formula for five cells: only the first has its text.
        data += "<c r=\"C" + n + "\">" +
                (i == 1 ? "<f t=\"shared\" ref=\"C1:C5\" si=\"0\">A1*$B$1+SUM(A$1:A1)</f>" : "<f t=\"shared\" si=\"0\"/>") + "<v>0</v></c>";
        data += "<c r=\"D" + n + "\">" +
                (i == 1 ? "<f t=\"shared\" ref=\"D1:E5\" si=\"1\">Q1!A1+LOG10(A1)</f>" : "<f t=\"shared\" si=\"1\"/>") + "<v>0</v></c>";
        data += "</row>";
        other += "<row r=\"" + n + "\"><c r=\"A" + n + "\"><v>" + n + "00</v></c><c r=\"B" + n + "\"><v>" + n + "000</v></c></row>";
    }
    data += "<row r=\"6\"><c r=\"A6\" t=\"e\"><v>#N/A</v></c><c r=\"B6\" t=\"e\"><f>A6+1</f><v>#N/A</v></c>"
            "<c r=\"C6\" s=\"1\"><v>43831</v></c><c r=\"D6\" s=\"2\"><v>1.5</v></c><c r=\"E6\" s=\"1\"><v>43831.75</v></c>"
            "<c r=\"F6\" s=\"3\" t=\"d\"><v>2020-01-15T06:00:00</v></c></row>";
    data += "<row r=\"7\">";
    const char* formulas[] = {"SUM(C1:C5)", "SUM(Q1!A:A)", "SUM(Q1!1:2)", "D6*24", "YEAR(C6)", "HOUR(F6)", "E6-C6"};
    for (int i = 0; i < 7; ++i) data += std::string("<c r=\"") + char('H' + i) + "7\"><f>" + formulas[i] + "</f></c>";
    data += "</row></sheetData></worksheet>";
    other += "</sheetData></worksheet>";

    UCZipPackageWriter zip;
    if (!zip.Open(path)) return false;
    const std::string part = "application/vnd.openxmlformats-officedocument.spreadsheetml.";
    const std::string rel = OOXML "officeDocument/2006/relationships";
    zip.AddEntry("[Content_Types].xml", std::string(kHead) + "<Types xmlns=\"" OOXML "package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/xl/workbook.xml\" ContentType=\"" + part + "sheet.main+xml\"/>"
        "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"" + part + "worksheet+xml\"/>"
        "<Override PartName=\"/xl/worksheets/sheet2.xml\" ContentType=\"" + part + "worksheet+xml\"/>"
        "<Override PartName=\"/xl/styles.xml\" ContentType=\"" + part + "styles+xml\"/></Types>");
    zip.AddEntry("_rels/.rels", std::string(kHead) + "<Relationships xmlns=\"" OOXML "package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"" + rel + "/officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>");
    zip.AddEntry("xl/workbook.xml", std::string(kHead) + "<workbook xmlns=\"" OOXML "spreadsheetml/2006/main\" xmlns:r=\"" + rel +
        "\"><workbookPr" + (from1904 ? " date1904=\"1\"" : "") + "/><sheets><sheet name=\"Data\" sheetId=\"1\" r:id=\"rId1\"/>"
        "<sheet name=\"Q1\" sheetId=\"2\" r:id=\"rId2\"/></sheets></workbook>");
    zip.AddEntry("xl/_rels/workbook.xml.rels", std::string(kHead) + "<Relationships xmlns=\"" OOXML "package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"" + rel + "/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"" + rel + "/worksheet\" Target=\"worksheets/sheet2.xml\"/>"
        "<Relationship Id=\"rId3\" Type=\"" + rel + "/styles\" Target=\"styles.xml\"/></Relationships>");
    zip.AddEntry("xl/styles.xml", std::string(kHead) + "<styleSheet xmlns=\"" OOXML "spreadsheetml/2006/main\">"
        "<numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"[h]:mm:ss\"/></numFmts><fonts count=\"1\"><font/></fonts>"
        "<fills count=\"1\"><fill/></fills><borders count=\"1\"><border/></borders><cellStyleXfs count=\"1\"><xf/></cellStyleXfs>"
        "<cellXfs count=\"4\"><xf numFmtId=\"0\"/><xf numFmtId=\"14\" applyNumberFormat=\"1\"/><xf numFmtId=\"164\" applyNumberFormat=\"1\"/>"
        "<xf numFmtId=\"22\" applyNumberFormat=\"1\"/></cellXfs></styleSheet>");
    zip.AddEntry("xl/worksheets/sheet1.xml", data);
    zip.AddEntry("xl/worksheets/sheet2.xml", other);
    return zip.Finalize();
}

std::string Number(const SpreadsheetSheet& sheet, int row, int col) {
    const SpreadsheetCell* cell = sheet.GetCellIfExists(row, col);
    return cell && cell->TryGetNumber() ? FormatFloatClassic(*cell->TryGetNumber(), 15) : Written(cell);
}

std::string Row(const SpreadsheetSheet& sheet, int row, int from, int to) {
    std::string out;
    for (int c = from; c <= to; ++c) out += (c > from ? " " : "") + Number(sheet, row, c);
    return out;
}

void CheckForeignWorkbook(UltraCanvasSpreadsheet& book, const std::string& where, bool from1904) {
    book.RecalculateAll();
    const SpreadsheetSheet& data = *book.GetSheet(0);
    Expect(Column(data, 2, 0, 5), "11 23 36 50 65", where + ": a shared formula in each of its cells");
    Expect(Column(data, 3, 0, 1), "100", where + ": a sheet called Q1 is not the cell Q1");
    Expect(Row(data, 5, 0, 1), "#N/A #N/A", where + ": an error is an error");
    // 1 January 2020 is day 43831 here; counted from 1904 the same number is a day 1462 later.
    const double days = from1904 ? 1462 : 0;
    Expect(Row(data, 5, 2, 5), FormatFloatClassic(43831 + days, 15) + " 1.5 " + FormatFloatClassic(43831.75 + days, 15) + " 43845.25",
           where + ": dates with their time, 36 hours, a date as text");
    Expect(Row(data, 6, 7, 13), from1904 ? "185 1500 3300 36 2024 6 0.75" : "185 1500 3300 36 2020 6 0.75",
           where + ": whole columns and rows, and dates in formulas");
}

void TestFiles() {
    std::error_code ec;
    const fs::path folder = fs::temp_directory_path(ec) / "ultracanvas-calculation-test";
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
    for (const bool from1904 : {false, true}) {
        const std::string first = PathToUtf8(folder / (from1904 ? "from1904.xlsx" : "foreign.xlsx"));
        const std::string name = from1904 ? "a workbook counting from 1904" : "a foreign workbook";
        ++checks;
        if (!WriteForeignWorkbook(first, from1904)) {
            ++failures;
            std::cout << "  [FAIL] cannot write " << first << "\n";
            continue;
        }
        UltraCanvasSpreadsheet book("Read", 0, 0, 400, 300);
        Expect(book.LoadXLSX(first) ? "read" : "not read", "read", name);
        CheckForeignWorkbook(book, name, from1904);
        for (const char* ending : {".xlsx", ".ods"}) {
            const std::string again = PathToUtf8(folder / (std::string("again") + ending));
            const bool ods = ending[1] == 'o';
            Expect((ods ? book.SaveODS(again) : book.SaveXLSX(again)) ? "saved" : "not saved", "saved", name + " as " + ending);
            UltraCanvasSpreadsheet copy("Copy", 0, 0, 400, 300);
            Expect((ods ? copy.LoadODS(again) : copy.LoadXLSX(again)) ? "read" : "not read", "read", name + " from " + ending);
            CheckForeignWorkbook(copy, name + " saved as " + ending, from1904);
        }
    }

    // Our own formulas through both formats: text, value and brackets.
    UltraCanvasSpreadsheet book("Own", 0, 0, 400, 300);
    SpreadsheetSheet& sheet = *book.GetSheet(0);
    const std::vector<std::string> formulas = {
        "=(1+2)*3", "=-(2^2)", "=(-2)^2", "=2^(3^2)", "=8/(4/2)", "=10-(5-2)", "=\"a\"\"b\"&\"c\"", "=IF(TRUE,\"x;y\",\"\")",
        "=SUM(A:A)", "=SUM($1:$1)", "=1/0", "=NA()", "=CEILING.MATH(-7,3)", "=FLOOR.MATH(-7,3,1)", "=CEILING(7,3)",
        "=STDEV.S(1,2,4)", "=SUM({1,2;3,4})", "=COUNTIF({\"a\",\"b\"},\"A\")", "=\"a\"=\"A\"", "=5%+1", "=TEXT(0.5,\"0%\")",
    };
    const std::vector<std::string> values = {
        "9", "-4", "4", "512", "4", "7", "a\"bc", "x;y", "3", "2", "#DIV/0!", "#N/A", "-6", "-6", "9",
        "1.52752523165195", "10", "1", "TRUE", "1.05", "50%",
    };
    Type(sheet, 0, 0, {"1", "2"});
    Type(sheet, 0, 1, {"1"});
    Type(sheet, 4, 2, formulas);
    book.RecalculateAll();
    const auto check = [&](const SpreadsheetSheet& of, const std::string& where) {
        for (size_t i = 0; i < formulas.size(); ++i) {
            if (formulas[i].find("COUNTIF({") != std::string::npos) continue;   // Excel takes a range only
            Expect(Written(of.GetCellIfExists(4 + static_cast<int>(i), 2)), values[i], where + " " + formulas[i]);
        }
    };
    check(sheet, "typed");
    for (const char* ending : {".xlsx", ".ods"}) {
        const std::string path = PathToUtf8(folder / (std::string("own") + ending));
        const bool ods = ending[1] == 'o';
        Expect((ods ? book.SaveODS(path) : book.SaveXLSX(path)) ? "saved" : "not saved", "saved", std::string("our own as ") + ending);
        UltraCanvasSpreadsheet copy("Copy", 0, 0, 400, 300);
        Expect((ods ? copy.LoadODS(path) : copy.LoadXLSX(path)) ? "read" : "not read", "read", std::string("our own from ") + ending);
        check(*copy.GetSheet(0), std::string("as saved in ") + ending);
        copy.RecalculateAll();
        check(*copy.GetSheet(0), std::string("calculated again from ") + ending);
        Expect(Formulas(*copy.GetSheet(0), 2, 4, 6), "=(1+2)*3 =-(2^2) =(-2)^2 =2^(3^2) =8/(4/2) =10-(5-2)", std::string("brackets after ") + ending);
    }
    fs::remove_all(folder, ec);
}

} // namespace

int main() {
    UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats("en"));
    TestSorting();
    TestFilters();
    TestConditionalFormats();
    TestFilling();
    TestPivots();
    TestFiles();
    std::cout << checks << " checks, " << failures << " failed\n";
    return failures;
}
