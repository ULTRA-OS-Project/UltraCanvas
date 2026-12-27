// include/UltraCanvasSpreadsheetNumberFormat.h
// Number format codes for UltraCanvasSpreadsheet ("#,##0.00;[Red]-#,##0.00", "0.0 \"kg\"",
// "DD/MM/YYYY") and the numbers a person types into a cell ("-1481.11 €", "$1,234.50").
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasSpreadsheetTypes.h"
#include <optional>
#include <string>
#include <vector>

namespace UltraCanvas {

// ============================================================================
// FORMAT CODES
// ============================================================================

// What a code makes of a value: the text, and the colour its section asks for
// ([Red], [Blue] ...), if any.
struct SpreadsheetFormattedValue {
    std::string text;
    std::optional<Color> color;
};

// Writes `value` by a format code as the spreadsheet programs define them:
// - up to four sections "positive;negative;zero;text", or conditions such as
//   [<100] and [>=1000]; a negative number without a section of its own gets
//   a minus sign;
// - digits 0 # ?, the decimal point, "," between digits (thousands) and after
//   them (divided by 1000 each), %, E+00, fractions (# ?/?);
// - "text", \x, the characters written as they are ($ € - + / ( ) : space),
//   _x (a space), @ (the entry), General;
// - [$€-407] (a currency), and the colours [Black] [Blue] [Cyan] [Green]
//   [Magenta] [Red] [White] [Yellow];
// - dates and times: YYYY YY MMMM MMM MM M DDDD DDD DD D HH H MM (minutes next
//   to hours or seconds) SS SS.00 AM/PM [H] [MM] [SS], in either case.
// An empty code is General.
SpreadsheetFormattedValue FormatValueWithCode(double value, const std::string& code);
// The same for a text entry: the fourth section, or the entry itself.
SpreadsheetFormattedValue FormatTextWithCode(const std::string& text, const std::string& code);

// Whether a code can be used: false for an open quote or bracket, more than
// four sections, or a code with nothing in it that shows the value. `error`
// says why, in the interface language.
bool CheckNumberFormatCode(const std::string& code, std::string& error);
// Does the code write a date or a time?
bool IsDateFormatCode(const std::string& code);

// The code that writes what a NumberFormat's fields say, negativeRed included:
// Number, 2 decimals, thousands, red negatives is "#,##0.00;[Red]-#,##0.00".
// A format that is a code already gives that code.
std::string NumberFormatToCode(const NumberFormat& format);
// The NumberFormat for a code: the fields (category, decimals, thousands,
// currency, negativeRed) when they say all of it, so the decimals buttons and
// the menus know the format, else a Custom format that writes by the code.
NumberFormat NumberFormatFromCode(const std::string& code);

// The code with `delta` more (or fewer) decimal places in every part that
// writes digits: "0.0 \"kg\"" becomes "0.00 \"kg\"". A date, General or a code
// without digits comes back unchanged.
std::string AdjustFormatCodeDecimals(const std::string& code, int delta);

// What one numeric section of a code says, for a file format that has elements
// instead of codes (.ods).
struct NumberFormatCodeSection {
    std::string before, after;       // the text around the digits, "%" and currency included
    int integerDigits = 1;           // the least integer digits
    int decimals = 0;
    bool grouping = false;
    bool percent = false;
    bool scientific = false;
    int exponentDigits = 2;
    bool general = false;            // General
    bool digits = false;             // it writes the number at all
    std::optional<Color> color;
};
// The sections of a number code: positive, negative, zero.
std::vector<NumberFormatCodeSection> DescribeNumberFormatCode(const std::string& code);
// The parts of a date code in order: text as it is, or "yyyy", "yy", "mmmm",
// "mmm", "mm", "m", "dddd", "ddd", "dd", "d", "hh", "h", "nn" and "n" (the
// minutes), "ss", "s", "am/pm", ".00", "[h]".
struct DateFormatCodePart {
    bool literal = false;
    std::string text;
};
std::vector<DateFormatCodePart> DescribeDateFormatCode(const std::string& code);

// "General": whole numbers without a decimal point, others with up to ten
// significant digits.
std::string FormatGeneralNumber(double value);
// The number with a fixed count of decimals; `thousands` groups the digits.
// The separators are those of the C locale the application runs in, as every
// number the grid shows: "1,234.50", or "1.234,50" on a comma-decimal desktop.
std::string FormatFixedNumber(double value, int decimals, bool thousands);

// ============================================================================
// TYPED ENTRIES
// ============================================================================

// A number as a person typed it into a cell.
struct SpreadsheetNumberEntry {
    double value = 0.0;              // 0.45 for "45%"
    bool percent = false;
    bool currency = false;
    std::string currencySymbol;      // "€", "$", "CHF" as typed
    bool symbolAfter = false;        // "5 €", not "$5"
    int decimals = 0;                // digits typed after the decimal point
    bool grouped = false;            // typed with a thousands separator
};

// Reads "1234.5", "-3%", "1,234.50", "1.234,50", "1e5", "-1481.11 €", "€ 5",
// "$-20", "CHF 1'250.-". A single "." is always the decimal point - that is
// how the grid writes numbers, so what a cell shows types the same value
// again. A single "," is the decimal point where `decimalComma` says the
// person writes one, else it groups thousands ("1,234"). Anything else - and
// "nan", "inf", "0x10" - is false: text.
bool ParseSpreadsheetNumberEntry(const std::string& text, SpreadsheetNumberEntry& entry,
                                 bool decimalComma = false);
// Whether the C locale of the application writes a decimal comma.
bool LocaleUsesDecimalComma();
// The cell format a currency entry is shown in: as it was typed.
NumberFormat CurrencyFormatOfEntry(const SpreadsheetNumberEntry& entry);

} // namespace UltraCanvas
