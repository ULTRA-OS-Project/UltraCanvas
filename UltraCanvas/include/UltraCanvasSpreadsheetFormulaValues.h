// include/UltraCanvasSpreadsheetFormulaValues.h
// The conversion rules of spreadsheet formulas, in one place: when a text is a
// number or a date ("1,234.5", "12%", "2024-01-15", "6:00 PM"), how a number
// becomes text, how two values compare, and the handling of the binary
// rounding noise behind the 15 digits a spreadsheet shows (0.1 + 0.2 is 0.3).
// Operators, functions and criteria all use these, so "5" + 1, SUM("5", 1)
// and COUNTIF(range, "5") read a text the same way.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasSpreadsheetFormula.h"
#include <string>

namespace UltraCanvas {

// ===== NUMBERS =====

// Equal within the digits a spreadsheet works with (15). Two different whole
// numbers are never equal.
bool FormulaNumbersEqual(double a, double b);
// a + b; exactly 0 where the two cancel up to rounding noise, so 0.1+0.2-0.3
// is 0 and not 5.55E-17.
double FormulaAddNumbers(double a, double b);
// To 15 significant digits: 8.000000000000001 is 8.
double FormulaCleanNumber(double v);
// To `digits` decimals (negative: tens, hundreds ...) as the decimal number is
// written: 1.005 with two is 1.01, though its binary value is a hair below.
enum class FormulaRounding { Nearest, AwayFromZero, TowardZero };
double FormulaRoundNumber(double v, int digits, FormulaRounding mode);

// A sum that keeps the digits a plain one loses, with the same handling of
// cancelled values as FormulaAddNumbers.
class FormulaSum {
public:
    void Add(double v);
    double Result() const;
private:
    double sum_ = 0.0;
    double lost_ = 0.0;      // Neumaier's compensation
    double largest_ = 0.0;   // the largest partial sum, for the noise
    bool whole_ = true;      // whole numbers only: no noise, 1E16+1-1E16 is 1
};

// ===== TEXT =====

// A number as text (=A1&""): up to 15 digits, "0.1", "1000000", "1E+20".
// The decimal point is the locale's, as in TEXT and in the cell itself: =1.5&""
// is "1,5" on a German desktop, as in Excel and LibreOffice.
std::string FormulaNumberText(double v);

// The number a text stands for, as VALUE reads it: signs, thousands, money,
// percent, brackets for negative, "1 1/2", exponents, dates and times. False
// when it is none (the text is then #VALUE! where a number is needed).
bool FormulaTextNumber(const std::string& text, double& number);
// The date a text names, without its time of day (DATEVALUE). The order of
// 1/2/2024 is the locale's; a year, month names or a day above 12 decide it
// themselves.
bool FormulaTextDate(const std::string& text, double& serial);

// Case, letter by letter in every script; "ß" stays as it is.
std::string FormulaLowerText(const std::string& text);
std::string FormulaUpperText(const std::string& text);
std::string FormulaProperText(const std::string& text);   // Each Word

// Without regard to case, accented letters beside their plain ones:
// <0, 0, >0. 0 only for texts equal but for case.
int CompareFormulaTexts(const std::string& a, const std::string& b);

// ===== VALUES =====

// A value where a number is needed: TRUE is 1, an empty cell 0, a text what
// FormulaTextNumber reads. NoError, or the error the use of it gives.
CellErrorType FormulaValueToNumber(const FormulaValue& v, double& number);
// A value where TRUE or FALSE is needed: a number is TRUE unless 0, the texts
// "TRUE" and "FALSE" are read, any other is #VALUE!.
CellErrorType FormulaValueToTruth(const FormulaValue& v, bool& truth);
// Order across types: numbers < text < FALSE < TRUE; an empty cell is 0, ""
// or FALSE, whatever the other is. Errors are the caller's business.
int CompareFormulaValues(const FormulaValue& a, const FormulaValue& b);

} // namespace UltraCanvas
