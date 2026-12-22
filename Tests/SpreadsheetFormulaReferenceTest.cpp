// Tests/SpreadsheetFormulaReferenceTest.cpp
// Every function and operator of the spreadsheet against reference results.
//
// Tests/Spreadsheet/FormulaReference.tsv holds a data sheet and thousands of
// formulas over it, each with the result it must have: what LibreOffice
// calculates, and what Excel does where the two differ (such a line says why).
// The file is made by scripts/make_formula_reference.py, which needs
// LibreOffice; this test needs only the file.
//
//   SpreadsheetFormulaReferenceTest [file]          compare, list the differences
//   SpreadsheetFormulaReferenceTest --eval <file>   print the file with this
//                                                   engine's own results
//
// A line is tab-separated:
//   data <cell> <value>                 a cell of the sheet, or its formula
//   =FORMULA <value> [note]             one result
//   {RxC}=FORMULA <value> <value> ...   an array result, row by row
//   old=FORMULA <value> [note]          the formula of a file from a program
//                                       without dynamic arrays: a range where
//                                       one value is expected gives the cell
//                                       on the formula's row
// A value is n:<number>, t:<text>, b:TRUE, e:#N/A or empty; \t \n \\ in texts.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetFormula.h"
#include "UltraCanvasTextUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <clocale>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

std::string Escape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '\t') out += "\\t";
        else if (c == '\n') out += "\\n";
        else out += c;
    }
    return out;
}

std::string Unescape(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 >= s.size()) { out += s[i]; continue; }
        const char c = s[++i];
        out += c == 't' ? '\t' : c == 'n' ? '\n' : c;
    }
    return out;
}

std::vector<std::string> SplitTabs(const std::string& line) {
    std::vector<std::string> out;
    size_t from = 0;
    while (true) {
        const size_t tab = line.find('\t', from);
        out.push_back(line.substr(from, tab == std::string::npos ? std::string::npos : tab - from));
        if (tab == std::string::npos) return out;
        from = tab + 1;
    }
}

std::string Write(const SpreadsheetCell* cell) {
    if (!cell) return "";
    const CellValueVariant& v = cell->GetRawValue();
    if (auto* n = std::get_if<double>(&v)) return "n:" + FormatFloatClassic(*n, 17);
    if (auto* c = std::get_if<CurrencyValue>(&v)) return "n:" + FormatFloatClassic(c->amount, 17);
    if (auto* s = std::get_if<std::string>(&v)) return "t:" + Escape(*s);
    if (auto* b = std::get_if<bool>(&v)) return *b ? "b:TRUE" : "b:FALSE";
    if (auto* e = std::get_if<CellErrorType>(&v)) return "e:" + CellErrorToString(*e);
    return "";
}

// Equal, a number to 12 significant digits (the reference is calculated by
// another program); near zero to 1E-12 of the numbers the data is made of.
bool Same(const std::string& got, const std::string& expected) {
    if (got == expected) return true;
    if (got.rfind("n:", 0) != 0 || expected.rfind("n:", 0) != 0) return false;
    double a = 0.0, b = 0.0;
    if (!TryParseFloat(got.substr(2), a) || !TryParseFloat(expected.substr(2), b)) return false;
    return std::fabs(a - b) <= 1e-12 * std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
}

bool CellPosition(const std::string& at, int& row, int& col) {
    size_t i = 0;
    col = 0;
    while (i < at.size() && at[i] >= 'A' && at[i] <= 'Z') col = col * 26 + (at[i++] - 'A' + 1);
    if (i == 0 || i == at.size()) return false;
    row = std::atoi(at.c_str() + i) - 1;
    --col;
    return row >= 0;
}

void Fill(SpreadsheetSheet* sheet, const std::string& at, const std::string& value) {
    int row = 0, col = 0;
    if (!CellPosition(at, row, col)) return;
    SpreadsheetCell* cell = sheet->GetCell(row, col);
    const std::string body = Unescape(value.size() > 2 ? value.substr(2) : std::string());
    if (value.rfind("n:", 0) == 0) {
        double v = 0.0;
        TryParseFloat(body, v);
        cell->SetNumber(v);
    } else if (value.rfind("t:", 0) == 0) {
        cell->SetText(body);
    } else if (value.rfind("b:", 0) == 0) {
        cell->SetBoolean(body == "TRUE");
    } else {
        cell->SetFormula(value);
    }
}

} // namespace

int main(int argc, char** argv) {
    bool evaluate = false;
    std::string path = FORMULA_REFERENCE_FILE;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--eval") evaluate = true;
        else path = argv[i];
    }
    std::ifstream in(PathFromUtf8(path), std::ios::binary);
    if (!in) {
        std::cout << "[FAIL] cannot read " << path << "\n";
        return 1;
    }

    // The order of 1/2/2024 and the decimal point are the reader's; the file
    // was made with the English ones.
    UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats("en"));

    UltraCanvasSpreadsheet book("Reference", 0, 0, 400, 300);
    SpreadsheetSheet* sheet = book.GetSheet(0);
    // Below and to the right of all data, with room for an array to spill.
    constexpr int kRow = 399, kCol = 99;
    int checked = 0, failures = 0;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') {
            if (evaluate) std::cout << line << "\n";
            continue;
        }
        const std::vector<std::string> fields = SplitTabs(line);
        if (fields[0] == "data") {
            if (fields.size() > 2) Fill(sheet, fields[1], fields[2]);
            if (evaluate) std::cout << line << "\n";
            continue;
        }
        int rows = 1, cols = 1;
        std::string formula = Unescape(fields[0]);
        const bool array = formula[0] == '{';
        const bool old = formula.compare(0, 4, "old=") == 0;
        if (old) formula.erase(0, 3);
        if (array) {
            const size_t x = formula.find('x'), close = formula.find('}');
            rows = std::atoi(formula.c_str() + 1);
            cols = std::atoi(formula.c_str() + x + 1);
            formula = formula.substr(close + 1);
        }
        sheet->GetCell(kRow, kCol)->SetFormula(formula);
        if (old) sheet->GetCell(kRow, kCol)->SetFormulaArrayMode(FormulaArrayMode::SingleValue);
        book.RecalculateAll();
        std::string got, expected, note;
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                const std::string value = Write(sheet->GetCellIfExists(kRow + r, kCol + c));
                const size_t k = 1 + static_cast<size_t>(r * cols + c);
                const std::string wanted = k < fields.size() ? fields[k] : std::string();
                got += (got.empty() && k == 1 ? "" : "\t") + value;
                expected += (k == 1 ? "" : "\t") + (Same(value, wanted) ? value : wanted);
            }
        }
        if (evaluate) {
            std::cout << fields[0] << "\t" << got << "\n";
            continue;
        }
        ++checked;
        if (got == expected) continue;
        ++failures;
        std::cout << "  [FAIL] " << formula << "\n         is        " << got << "\n         should be " << expected << "\n";
    }
    if (evaluate) return 0;
    if (checked < 1000) {
        std::cout << "[FAIL] only " << checked << " formulas in " << path << "\n";
        return 1;
    }

    // On a German desktop: the comma in texts, as TEXT and the cells show it.
    // The decimal sign is the C library's; where no such locale is installed
    // there is nothing to check.
    bool comma = false;
    for (const char* name : {"de_DE.UTF-8", "de_DE.utf8", "de-DE", "German_Germany.1252", "fr_FR.UTF-8", "es_ES.UTF-8"}) {
        if (std::setlocale(LC_NUMERIC, name) && LocaleUsesDecimalComma()) { comma = true; break; }
    }
    UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats("de"));
    const std::pair<const char*, const char*> german[] = {
        {"=1.5&\"\"", "t:1,5"},          {"=CONCATENATE(A5,\" kg\")", "t:12,25 kg"},
        {"=VALUE(\"1,5\")", "n:1.5"},     {"=\"1,5\"+1", "n:2.5"},
        {"=VALUE(\"1.234,5\")", "n:1234.5"}, {"=TEXT(1234.5,\"#,##0.00\")", "t:1.234,50"},
        {"=VALUE(1.5&\"\")", "n:1.5"},    {"=DATEVALUE(\"2.1.2024\")", "n:45293"},
        {"=SUM(1.5,2)", "n:3.5"},          {"=1E+30&\"\"", "t:1E+30"},
        {"=LEFT(1.25,2)", "t:1,"},
    };
    if (!comma) std::cout << "no locale with a decimal comma installed: German formats not checked\n";
    for (const auto& [formula, wanted] : german) {
        if (!comma) break;
        sheet->GetCell(kRow, kCol)->SetFormula(formula);
        book.RecalculateAll();
        const std::string got = Write(sheet->GetCellIfExists(kRow, kCol));
        ++checked;
        if (Same(got, wanted)) continue;
        ++failures;
        std::cout << "  [FAIL] with German formats " << formula << "\n         is        " << got
                  << "\n         should be " << wanted << "\n";
    }
    std::setlocale(LC_NUMERIC, "C");
    UltraLocalisation::OverrideSystemFormats(std::nullopt);

    std::cout << checked << " formulas checked, " << failures << " wrong\n";
    return failures == 0 ? 0 : 1;
}
