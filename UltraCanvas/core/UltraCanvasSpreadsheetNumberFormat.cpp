// core/UltraCanvasSpreadsheetNumberFormat.cpp
// Number format codes and typed numbers for UltraCanvasSpreadsheet.
// Version: 1.1.0 - as Excel and LibreOffice write it: ddd is "Mon", E upper case in General, fractions padded
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasSpreadsheetNumberFormat.h"
#include "UltraCanvasSpreadsheetFormulaValues.h"
#include "UltraCanvasTextUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>
#include <cctype>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <limits>
#include <ctime>
#include <vector>

namespace UltraCanvas {

namespace {

char Lower(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }

std::string LowerText(std::string text) {
    for (char& c : text) c = Lower(c);
    return text;
}

bool IsDigit(char c) { return c >= '0' && c <= '9'; }

// The code split at the semicolons that are not in quotes, brackets or behind
// a backslash. `closed` is false when a quote or bracket is left open.
std::vector<std::string> SplitSections(const std::string& code, bool* closed = nullptr) {
    std::vector<std::string> sections(1);
    bool quoted = false, bracket = false;
    for (size_t i = 0; i < code.size(); ++i) {
        const char c = code[i];
        if (quoted) {
            if (c == '"') quoted = false;
        } else if (bracket) {
            if (c == ']') bracket = false;
        } else if (c == '"') {
            quoted = true;
        } else if (c == '[') {
            bracket = true;
        } else if (c == '\\' && i + 1 < code.size()) {
            sections.back() += c;
            sections.back() += code[++i];
            continue;
        } else if (c == ';') {
            sections.emplace_back();
            continue;
        }
        sections.back() += c;
    }
    if (closed) *closed = !quoted && !bracket;
    return sections;
}

enum class PieceKind {
    Literal,        // text written as it is
    Digit,          // 0 # ?
    Point,
    Group,          // ","
    Percent,
    Exponent,       // E+ or E-
    Slash,          // of a fraction
    Entry,          // @
    General,
    DatePart        // text holds the letters, lower case: "yyyy", "[h]", "am/pm", ".00"
};

struct Piece {
    PieceKind kind = PieceKind::Literal;
    std::string text;
};

struct Section {
    std::vector<Piece> pieces;
    std::optional<Color> color;
    std::string condition;       // "<", ">=", ... or empty
    double conditionValue = 0.0;
    bool date = false;
};

std::optional<Color> ColorByName(const std::string& lower) {
    if (lower == "black") return Color(0, 0, 0);
    if (lower == "blue") return Color(0, 0, 255);
    if (lower == "cyan") return Color(0, 176, 176);
    if (lower == "green") return Color(0, 128, 0);
    if (lower == "magenta") return Color(255, 0, 255);
    if (lower == "red") return Color(255, 0, 0);
    if (lower == "white") return Color(255, 255, 255);
    if (lower == "yellow") return Color(200, 160, 0);
    return std::nullopt;
}

bool StartsWithNoCase(const std::string& text, size_t at, const char* lower) {
    for (size_t k = 0; lower[k]; ++k) {
        if (at + k >= text.size() || Lower(text[at + k]) != lower[k]) return false;
    }
    return true;
}

Section ParseSection(const std::string& code) {
    Section section;
    auto literal = [&section](const std::string& text) {
        if (!section.pieces.empty() && section.pieces.back().kind == PieceKind::Literal) {
            section.pieces.back().text += text;
        } else {
            section.pieces.push_back({ PieceKind::Literal, text });
        }
    };
    bool digitsSeen = false;
    for (size_t i = 0; i < code.size();) {
        const char c = code[i];
        if (c == '"') {
            const size_t close = code.find('"', i + 1);
            literal(code.substr(i + 1, close == std::string::npos ? std::string::npos : close - i - 1));
            i = close == std::string::npos ? code.size() : close + 1;
            continue;
        }
        if (c == '\\') {
            if (i + 1 < code.size()) literal(std::string(1, code[i + 1]));
            i += 2;
            continue;
        }
        if (c == '_') {            // the width of the next character: a space
            literal(" ");
            i += 2;
            continue;
        }
        if (c == '*') {            // fill with the next character: nothing to fill here
            i += 2;
            continue;
        }
        if (c == '[') {
            const size_t close = code.find(']', i);
            const std::string inner =
                code.substr(i + 1, close == std::string::npos ? std::string::npos : close - i - 1);
            i = close == std::string::npos ? code.size() : close + 1;
            const std::string lower = LowerText(inner);
            if (!inner.empty() && inner[0] == '$') {
                literal(inner.substr(1, inner.find('-') == std::string::npos ? std::string::npos
                                                                            : inner.find('-') - 1));
            } else if (!lower.empty() && lower.find_first_not_of("hms") == std::string::npos) {
                section.pieces.push_back({ PieceKind::DatePart, "[" + lower.substr(0, 1) + "]" });
                section.date = true;
            } else if (auto color = ColorByName(lower)) {
                section.color = color;
            } else if (!inner.empty() && (inner[0] == '<' || inner[0] == '>' || inner[0] == '=')) {
                const size_t digits = inner.find_first_not_of("<>=");
                double parsed = 0.0;
                if (digits != std::string::npos && TryParseFloat(inner.substr(digits), parsed)) {
                    section.condition = inner.substr(0, digits);
                    section.conditionValue = parsed;
                }
            }
            continue;              // any other bracket (a locale, Color12) says nothing here
        }
        if (StartsWithNoCase(code, i, "general")) {
            section.pieces.push_back({ PieceKind::General, std::string() });
            i += 7;
            continue;
        }
        if (StartsWithNoCase(code, i, "am/pm")) {
            section.pieces.push_back({ PieceKind::DatePart, "am/pm" });
            section.date = true;
            i += 5;
            continue;
        }
        const char lower = Lower(c);
        if (lower == 'y' || lower == 'm' || lower == 'd' || lower == 'h' || lower == 's') {
            size_t end = i;
            while (end < code.size() && Lower(code[end]) == lower) ++end;
            std::string part(end - i, lower);
            section.pieces.push_back({ PieceKind::DatePart, part });
            section.date = true;
            i = end;
            // Seconds with fractions: SS.00
            if (lower == 's' && i + 1 < code.size() && code[i] == '.' && code[i + 1] == '0') {
                size_t fraction = i + 1;
                while (fraction < code.size() && code[fraction] == '0') ++fraction;
                section.pieces.push_back({ PieceKind::DatePart, code.substr(i, fraction - i) });
                i = fraction;
            }
            continue;
        }
        if (c == '0' || c == '#' || c == '?') {
            section.pieces.push_back({ PieceKind::Digit, std::string(1, c) });
            digitsSeen = true;
        } else if (c == '.' && !section.date) {
            section.pieces.push_back({ PieceKind::Point, std::string() });
        } else if (c == ',' && digitsSeen) {
            section.pieces.push_back({ PieceKind::Group, std::string() });
        } else if (c == '%') {
            section.pieces.push_back({ PieceKind::Percent, std::string() });
        } else if (c == '@') {
            section.pieces.push_back({ PieceKind::Entry, std::string() });
        } else if (lower == 'e' && i + 1 < code.size() && (code[i + 1] == '+' || code[i + 1] == '-')) {
            section.pieces.push_back({ PieceKind::Exponent, std::string(1, code[i + 1]) });
            i += 2;
            continue;
        } else if (c == '/' && digitsSeen && !section.date) {
            section.pieces.push_back({ PieceKind::Slash, std::string() });
        } else {
            // A character that stands for itself, the whole of it in UTF-8.
            size_t length = 1;
            while (i + length < code.size() && (static_cast<unsigned char>(code[i + length]) & 0xC0) == 0x80) ++length;
            literal(code.substr(i, length));
            i += length;
            continue;
        }
        ++i;
    }
    return section;
}

char DecimalChar() { return LocaleUsesDecimalComma() ? ',' : '.'; }
char GroupChar() { return LocaleUsesDecimalComma() ? '.' : ','; }

// `value` with `decimals` places, "." for the point and no grouping, whatever
// the locale.
std::string PlainFixed(double value, int decimals) {
    // A half goes away from zero, as in every spreadsheet program - 1234.5 is
    // 1235 and 1.005 with two decimals 1.01 - where printf writes 1234 and 1.00.
    if (std::isfinite(value) && decimals >= 0 && decimals <= 15) {
        const double scale = std::pow(10.0, decimals);
        const double scaled = std::fabs(value) * scale;
        if (scaled < 1e15)
            value = std::copysign(std::floor(scaled + scaled * std::numeric_limits<double>::epsilon() + 0.5) / scale, value);
    }
    char buffer[400];
    std::snprintf(buffer, sizeof(buffer), "%.*f", std::clamp(decimals, 0, 30), value);   // locale-ok: the point is put back below
    std::string text = buffer;
    for (char& c : text) if (c == ',') c = '.';
    return text;
}

// One run of digit places filled with digits: from the right for the integer
// part ("0000" gives 0012, "#" drops a leading zero, "?" keeps its room).
std::string FillIntegerPlaces(const std::string& digits, const std::string& places, bool grouped) {
    std::string out;
    const int count = static_cast<int>(digits.size());
    const int room = static_cast<int>(places.size());
    const int length = std::max(count, room);
    for (int fromRight = length - 1; fromRight >= 0; --fromRight) {
        const int digitAt = count - 1 - fromRight;
        if (digitAt >= 0) {
            out += digits[static_cast<size_t>(digitAt)];
        } else {
            const char place = places[static_cast<size_t>(room - 1 - fromRight)];
            if (place == '0') out += '0';
            else if (place == '?') out += ' ';
            else continue;
        }
        if (grouped && fromRight > 0 && fromRight % 3 == 0 && !out.empty() && out.back() != ' ') out += GroupChar();
    }
    return out;
}

// Is the "m" at `at` the minutes? Behind the hours, or in front of the seconds.
bool IsMinutes(const Section& section, size_t at) {
    for (size_t k = at; k-- > 0;) {
        if (section.pieces[k].kind != PieceKind::DatePart) continue;
        if (section.pieces[k].text[0] == 'h' || section.pieces[k].text == "[h]") return true;
        break;
    }
    for (size_t k = at + 1; k < section.pieces.size(); ++k) {
        if (section.pieces[k].kind != PieceKind::DatePart) continue;
        return section.pieces[k].text[0] == 's' || section.pieces[k].text == "[s]";
    }
    return false;
}

// A date and time in the pieces of a section.
std::string WriteDate(const Section& section, double value) {
    const DateTimeValue moment(value);
    int year = 1899, month = 12, day = 30;
    moment.ToDate(year, month, day);
    const bool wholeSeconds = std::none_of(section.pieces.begin(), section.pieces.end(), [](const Piece& p) {
        return p.kind == PieceKind::DatePart && p.text[0] == '.';
    });
    // The seconds of the day, rounded to what is shown: 14:30:00 is stored a
    // hair below its last second.
    const double fraction = value - std::floor(value);
    double secondsOfDay = wholeSeconds ? std::floor(fraction * 86400.0 + 1e-4) : fraction * 86400.0;
    if (secondsOfDay >= 86400.0) secondsOfDay = 86399.0;
    const int total = static_cast<int>(secondsOfDay);
    const int hour = total / 3600, minute = (total / 60) % 60, second = total % 60;
    const bool twelve = std::any_of(section.pieces.begin(), section.pieces.end(), [](const Piece& p) {
        return p.kind == PieceKind::DatePart && p.text == "am/pm";
    });

    std::tm calendar{};
    calendar.tm_year = year - 1900;
    calendar.tm_mon = month - 1;
    calendar.tm_mday = day;
    // The serial 1 is a Sunday (1899-12-31).
    calendar.tm_wday = ((static_cast<int>(std::floor(value)) - 1) % 7 + 7) % 7;
    auto named = [&calendar](const char* pattern) {
        return UltraLocalisation::FormatDatePattern(calendar, pattern, UltraLocalisation::CurrentFormats());
    };
    auto padded = [](int number, size_t digits) {
        std::string text = std::to_string(number);
        return text.size() < digits ? std::string(digits - text.size(), '0') + text : text;
    };

    std::string out;
    for (size_t i = 0; i < section.pieces.size(); ++i) {
        const Piece& piece = section.pieces[i];
        if (piece.kind != PieceKind::DatePart) {
            // In a date only its parts are read; a slash stands for itself.
            if (piece.kind == PieceKind::Literal) out += piece.text;
            else if (piece.kind == PieceKind::Slash) out += '/';
            else if (piece.kind == PieceKind::Group) out += ',';
            else if (piece.kind == PieceKind::Digit) out += piece.text;
            continue;
        }
        const std::string& part = piece.text;
        const size_t length = part.size();
        switch (part[0]) {
            case 'y': out += length <= 2 ? padded(((year % 100) + 100) % 100, 2) : padded(year, 4); break;
            case 'm':
                if (length <= 2 && IsMinutes(section, i)) out += padded(minute, length);
                else if (length <= 2) out += padded(month, length);
                else out += named(length == 3 ? "MMM" : "MMMM");
                break;
            case 'd':
                if (length <= 2) out += padded(day, length);
                // English spreadsheets write "Mon"; the calendars' "Mo" is
                // the short form of the other languages.
                else if (length == 3 && UltraLocalisation::CurrentLanguage().compare(0, 2, "en") == 0) out += named("EEEE").substr(0, 3);
                else out += named(length == 3 ? "EEE" : "EEEE");
                break;
            case 'h': out += padded(twelve ? (hour % 12 == 0 ? 12 : hour % 12) : hour, std::min<size_t>(length, 2)); break;
            case 's': out += padded(second, std::min<size_t>(length, 2)); break;
            case 'a': out += hour < 12 ? "AM" : "PM"; break;
            case '.': {
                const std::string text = PlainFixed(secondsOfDay - total, static_cast<int>(length) - 1);
                out += DecimalChar() + text.substr(std::min(text.find('.') + 1, text.size()));
                break;
            }
            case '[': {                 // elapsed: more than a day keeps counting
                const double seconds = std::floor(value * 86400.0 + 1e-4);
                const double unit = part[1] == 'h' ? 3600.0 : part[1] == 'm' ? 60.0 : 1.0;
                out += PlainFixed(std::floor(seconds / unit), 0);
                break;
            }
            default: break;
        }
    }
    return out;
}

// The nearest fraction of `value` (0..1) with a denominator of up to `places` digits.
void NearestFraction(double value, int places, int fixedDenominator, long long& numerator, long long& denominator) {
    if (fixedDenominator > 0) {
        denominator = fixedDenominator;
        numerator = std::llround(value * fixedDenominator);
        return;
    }
    const long long limit = places <= 1 ? 9 : places == 2 ? 99 : 999;
    numerator = 0;
    denominator = 1;
    double best = std::fabs(value);
    for (long long d = 1; d <= limit; ++d) {
        const long long n = std::llround(value * static_cast<double>(d));
        const double off = std::fabs(value - static_cast<double>(n) / static_cast<double>(d));
        if (off < best - 1e-12) { best = off; numerator = n; denominator = d; }
    }
}

// The number of a section, without its sign.
std::string WriteNumber(const Section& section, double magnitude) {
    const std::vector<Piece>& pieces = section.pieces;
    size_t firstDigit = pieces.size(), lastDigit = 0;
    size_t point = pieces.size(), exponent = pieces.size(), slash = pieces.size();
    int percents = 0;
    for (size_t i = 0; i < pieces.size(); ++i) {
        switch (pieces[i].kind) {
            case PieceKind::Digit:
                firstDigit = std::min(firstDigit, i);
                lastDigit = i;
                break;
            case PieceKind::Point: if (point == pieces.size() && exponent == pieces.size()) point = i; break;
            case PieceKind::Exponent: if (exponent == pieces.size()) exponent = i; break;
            case PieceKind::Slash: if (slash == pieces.size()) slash = i; break;
            case PieceKind::Percent: ++percents; break;
            default: break;
        }
    }
    for (int k = 0; k < percents; ++k) magnitude *= 100.0;

    std::string out;
    if (firstDigit == pieces.size()) {          // no digits: literals, General, @
        for (const Piece& piece : pieces) {
            if (piece.kind == PieceKind::Literal) out += piece.text;
            else if (piece.kind == PieceKind::Percent) out += '%';
            else if (piece.kind == PieceKind::Point) out += '.';
            else if (piece.kind == PieceKind::Slash) out += '/';
            else if (piece.kind == PieceKind::General) out += FormatGeneralNumber(magnitude);
            else if (piece.kind == PieceKind::Entry) out += FormulaNumberText(magnitude);   // the entry in full
        }
        return out;
    }

    // ===== FRACTION: "# ?/?" =====
    if (slash < pieces.size() && slash > firstDigit) {
        // The denominator's places, or its fixed number ("# ?/16": its digits
        // are literals and zeros behind the slash).
        size_t numeratorStart = slash;
        while (numeratorStart > 0 && pieces[numeratorStart - 1].kind == PieceKind::Digit) --numeratorStart;
        const bool whole = firstDigit < numeratorStart;
        int places = 0;
        std::string fixed;
        size_t after = slash + 1;
        for (; after < pieces.size(); ++after) {
            if (pieces[after].kind == PieceKind::Digit) { ++places; fixed += pieces[after].text == "0" ? "0" : ""; }
            else if (pieces[after].kind == PieceKind::Literal && !pieces[after].text.empty() &&
                     std::all_of(pieces[after].text.begin(), pieces[after].text.end(), IsDigit)) {
                fixed += pieces[after].text;
            } else break;
        }
        const int fixedDenominator = !fixed.empty() && fixed[0] != '0' && fixed.size() < 6 ? std::stoi(fixed) : 0;
        double integer = whole ? std::floor(magnitude) : 0.0;
        long long numerator = 0, denominator = 1;
        NearestFraction(magnitude - integer, places, fixedDenominator, numerator, denominator);
        if (whole && numerator == denominator) { integer += 1.0; numerator = 0; }
        for (size_t i = 0; i < firstDigit; ++i) if (pieces[i].kind == PieceKind::Literal) out += pieces[i].text;
        // As the other programs: every place "?" that has no digit is a space,
        // and so is the fraction of a whole number, so that the numbers of a
        // column stand under each other.
        size_t integerZeros = 0;
        bool integerPadded = false;
        std::string between;
        for (size_t i = firstDigit; whole && i < numeratorStart; ++i) {
            if (pieces[i].kind == PieceKind::Digit) {
                if (pieces[i].text == "0") ++integerZeros;
                else if (pieces[i].text == "?") integerPadded = true;
                between.clear();
            } else if (pieces[i].kind == PieceKind::Literal) {
                between += pieces[i].text;
            }
        }
        std::string top = std::to_string(numerator), bottom = std::to_string(denominator);
        if (fixedDenominator > 0) bottom = std::to_string(fixedDenominator);
        size_t topPlaces = 0;
        for (size_t i = numeratorStart; i < slash; ++i) {
            if (pieces[i].text == "?") ++topPlaces;
            else if (pieces[i].text == "0" && top.size() < slash - i) { top.insert(0, slash - i - top.size(), '0'); topPlaces = 0; }
        }
        if (top.size() < topPlaces) top.insert(0, topPlaces - top.size(), ' ');
        if (fixedDenominator == 0 && fixed.empty() && bottom.size() < static_cast<size_t>(places)) {
            bottom.append(static_cast<size_t>(places) - bottom.size(), ' ');
        }
        if (whole) {
            std::string digits = integer > 0.0 || (numerator == 0 && integerZeros == 0) ? PlainFixed(integer, 0) : std::string();
            if (digits.size() < integerZeros) digits.insert(0, integerZeros - digits.size(), '0');
            if (digits.empty() && integerPadded) digits = " ";
            out += digits + between;
            out += numerator == 0 ? std::string(top.size() + 1 + bottom.size(), ' ') : top + "/" + bottom;
        } else {
            out += top + "/" + bottom;
        }
        for (size_t i = after; i < pieces.size(); ++i) if (pieces[i].kind == PieceKind::Literal) out += pieces[i].text;
        return out;
    }

    // ===== DIGIT PLACES =====
    const size_t numberEnd = exponent < pieces.size() ? exponent : pieces.size();
    std::string integerPlaces, decimalPlaces, exponentPlaces;
    bool grouped = false;
    int thousandsScale = 0;
    for (size_t i = firstDigit; i < pieces.size(); ++i) {
        if (pieces[i].kind == PieceKind::Digit) {
            if (i > numberEnd) exponentPlaces += pieces[i].text;
            else if (i < point) integerPlaces += pieces[i].text;
            else decimalPlaces += pieces[i].text;
        } else if (pieces[i].kind == PieceKind::Group && i < numberEnd) {
            // Between digit places it groups; behind the last it divides.
            bool digitBehind = false;
            for (size_t k = i + 1; k < numberEnd; ++k) {
                if (pieces[k].kind == PieceKind::Digit) { digitBehind = k < point || point < i; break; }
            }
            if (digitBehind) grouped = true;
            else ++thousandsScale;
        }
    }
    for (int k = 0; k < thousandsScale; ++k) magnitude /= 1000.0;

    int power = 0;
    if (exponent < pieces.size() && magnitude > 0.0) {
        // As many digits before the point as the code has places for.
        const int step = std::max<int>(1, static_cast<int>(integerPlaces.size()));
        power = static_cast<int>(std::floor(std::log10(magnitude)));
        power = step == 1 ? power : static_cast<int>(std::floor(static_cast<double>(power) / step)) * step;
        double scaled = magnitude / std::pow(10.0, power);
        // 9.996 rounds up to 10.00, which is 1.00E+01.
        const double rounding = std::pow(10.0, static_cast<double>(decimalPlaces.size()));
        if (std::round(scaled * rounding) / rounding >= std::pow(10.0, step)) {
            power += step;
            scaled = magnitude / std::pow(10.0, power);
        }
        magnitude = scaled;
    }

    const std::string fixed = PlainFixed(magnitude, static_cast<int>(decimalPlaces.size()));
    const size_t dot = fixed.find('.');
    std::string integerDigits = fixed.substr(0, dot);
    std::string decimalDigits = dot == std::string::npos ? std::string() : fixed.substr(dot + 1);
    if (integerDigits == "0") integerDigits.clear();   // "#.00" writes .50, "0.00" its own zero
    // Zeros behind the last needed digit go where the place is a "#".
    while (!decimalDigits.empty() && decimalDigits.back() == '0' && decimalPlaces[decimalDigits.size() - 1] == '#') {
        decimalDigits.pop_back();
    }
    std::string decimalTail;
    for (size_t k = 0; k < decimalDigits.size(); ++k) {
        const bool trailingZero = decimalDigits.find_first_not_of('0', k) == std::string::npos;
        decimalTail += trailingZero && decimalPlaces[k] == '?' ? ' ' : decimalDigits[k];
    }

    // The integer digits go in at the first integer place, the decimals behind
    // the point; literals stay where the code has them, so "000-000" and
    // "(000) 0" write their digits between them.
    std::string integerText = FillIntegerPlaces(integerDigits, integerPlaces, grouped);
    bool splitInteger = false;                 // literals among the integer places
    {
        size_t lastInteger = firstDigit;
        for (size_t i = firstDigit; i < std::min(point, numberEnd); ++i) {
            if (pieces[i].kind == PieceKind::Digit) lastInteger = i;
        }
        for (size_t i = firstDigit; i < lastInteger; ++i) splitInteger = splitInteger || pieces[i].kind == PieceKind::Literal;
    }
    size_t integerWritten = 0;
    const size_t places = integerPlaces.size();
    size_t placeIndex = 0;
    bool decimalsWritten = false, exponentWritten = false;
    if (integerPlaces.empty() && !integerText.empty() && point < pieces.size()) {
        // ".00" for 12.5 still shows its 12
        for (size_t i = 0; i < point; ++i) if (pieces[i].kind == PieceKind::Literal) out += pieces[i].text;
        out += integerText;
    }
    for (size_t i = 0; i < pieces.size(); ++i) {
        const Piece& piece = pieces[i];
        switch (piece.kind) {
            case PieceKind::Literal:
                if (!(integerPlaces.empty() && !integerText.empty() && i < point)) out += piece.text;
                break;
            case PieceKind::Digit:
                if (i > numberEnd) {
                    if (exponentWritten) break;
                    exponentWritten = true;
                    std::string digits = std::to_string(std::abs(power));
                    if (digits.size() < exponentPlaces.size()) digits.insert(0, exponentPlaces.size() - digits.size(), '0');
                    out += digits;
                } else if (i < point) {
                    if (!splitInteger) {
                        if (placeIndex == 0) out += integerText;
                    } else {
                        // One digit per place, the first place taking all that
                        // are more than there are places.
                        const std::string padded = FillIntegerPlaces(integerDigits, std::string(places, '0'), false);
                        const size_t take = placeIndex == 0 ? padded.size() - places + 1 : 1;
                        out += padded.substr(integerWritten, take);
                        integerWritten += take;
                    }
                    ++placeIndex;
                } else if (!decimalsWritten) {
                    decimalsWritten = true;
                    out += decimalTail;
                }
                break;
            case PieceKind::Point:
                if (i == point) out += DecimalChar(); else out += '.';
                break;
            case PieceKind::Percent: out += '%'; break;
            case PieceKind::Exponent:
                out += 'E';
                if (power < 0) out += '-';
                else if (piece.text == "+") out += '+';
                break;
            case PieceKind::Slash: out += '/'; break;
            case PieceKind::General:
            case PieceKind::Entry: out += FormatGeneralNumber(magnitude); break;
            case PieceKind::Group:
            case PieceKind::DatePart: break;
        }
    }
    return out;
}

bool ConditionHolds(const Section& section, double value) {
    const std::string& op = section.condition;
    if (op == "<") return value < section.conditionValue;
    if (op == "<=") return value <= section.conditionValue;
    if (op == ">") return value > section.conditionValue;
    if (op == ">=") return value >= section.conditionValue;
    if (op == "<>") return value != section.conditionValue;
    return value == section.conditionValue;
}

// ===== CURRENCIES =====

// What a person writes for money, in the order they are tried (longer first
// where one begins another).
const std::vector<std::string>& CurrencySigns() {
    static const std::vector<std::string> signs = {
        "€", "£", "¥", "₹", "₽", "₩", "₺", "₴", "₪", "₫", "฿", "₱", "₦", "₡", "₸", "₾", "₿",
        "US$", "R$", "C$", "A$", "$", "zł", "Kč", "kr.", "kr", "Ft", "lei", "лв.", "SFr.", "Fr.",
    };
    return signs;
}

const std::vector<std::string>& CurrencyCodes() {
    static const std::vector<std::string> codes = {
        "EUR", "USD", "GBP", "CHF", "JPY", "CNY", "PLN", "CZK", "HUF", "SEK", "NOK", "DKK", "ISK", "RON", "BGN",
        "TRY", "RUB", "UAH", "INR", "BRL", "CAD", "AUD", "NZD", "MXN", "ZAR", "KRW", "HKD", "SGD", "THB", "ILS",
    };
    return codes;
}

bool IsKnownCurrency(const std::string& symbol) {
    const auto& signs = CurrencySigns();
    const auto& codes = CurrencyCodes();
    return std::find(signs.begin(), signs.end(), symbol) != signs.end() ||
           std::find(codes.begin(), codes.end(), symbol) != codes.end();
}

// Takes one leading or trailing space off, no-break and narrow ones too.
bool TrimSpaceFront(std::string& text) {
    for (const char* space : { " ", "\t", "\xC2\xA0", "\xE2\x80\xAF", "\xE2\x80\x89" }) {
        const std::string s = space;
        if (text.compare(0, s.size(), s) == 0) { text.erase(0, s.size()); return true; }
    }
    return false;
}

bool TrimSpaceBack(std::string& text) {
    for (const char* space : { " ", "\t", "\r", "\xC2\xA0", "\xE2\x80\xAF", "\xE2\x80\x89" }) {
        const std::string s = space;
        if (text.size() >= s.size() && text.compare(text.size() - s.size(), s.size(), s) == 0) {
            text.erase(text.size() - s.size());
            return true;
        }
    }
    return false;
}

void Trim(std::string& text) {
    while (TrimSpaceFront(text)) {}
    while (TrimSpaceBack(text)) {}
}

// A sign in front ("-", "+", U+2212) taken off; 0 when there is none.
int TakeSign(std::string& text) {
    static const std::string kMinus = "\xE2\x88\x92";
    if (!text.empty() && (text[0] == '-' || text[0] == '+')) {
        const int sign = text[0] == '-' ? -1 : 1;
        text.erase(0, 1);
        return sign;
    }
    if (text.compare(0, kMinus.size(), kMinus) == 0) {
        text.erase(0, kMinus.size());
        return -1;
    }
    return 0;
}

// The digits, separators and exponent of an entry, unsigned. Spaces group only
// in an amount of money: "030 123 456" is a telephone number.
bool ParseUnsigned(const std::string& text, bool decimalComma, bool spacesGroup, double& value, int& decimals,
                   bool& grouped) {
    decimals = 0;
    grouped = false;
    if (text.empty()) return false;

    // Spaces and apostrophes group: "1 234", "1'250".
    std::string plain;
    size_t sinceMark = 0;
    bool marked = false;
    for (size_t i = 0; i < text.size();) {
        size_t skip = 0;
        for (const char* mark : { " ", "'", "\xC2\xA0", "\xE2\x80\xAF", "\xE2\x80\x99" }) {
            const std::string m = mark;
            const bool apostrophe = m == "'" || m == "\xE2\x80\x99";
            if ((apostrophe || spacesGroup) && text.compare(i, m.size(), m) == 0) { skip = m.size(); break; }
        }
        if (skip == 0) {
            plain += text[i];
            if (IsDigit(text[i])) ++sinceMark; else if (marked && sinceMark != 3) return false; else marked = false;
            ++i;
            continue;
        }
        // One to three digits before the first mark, three between two.
        if (sinceMark == 0 || (marked ? sinceMark != 3 : sinceMark > 3)) return false;
        if (plain.find_first_of(".,eE") != std::string::npos) return false;
        marked = grouped = true;
        sinceMark = 0;
        i += skip;
    }
    if (marked && sinceMark != 3) return false;

    std::string exponent;
    if (const size_t e = plain.find_first_of("eE"); e != std::string::npos) {
        exponent = plain.substr(e + 1);
        plain.erase(e);
        size_t k = !exponent.empty() && (exponent[0] == '+' || exponent[0] == '-') ? 1 : 0;
        if (k >= exponent.size() || exponent.find_first_not_of("0123456789", k) != std::string::npos ||
            exponent.size() - k > 3) return false;
    }
    if (plain.find_first_not_of("0123456789.,") != std::string::npos) return false;
    if (plain.find_first_of("0123456789") == std::string::npos) return false;

    const size_t points = static_cast<size_t>(std::count(plain.begin(), plain.end(), '.'));
    const size_t commas = static_cast<size_t>(std::count(plain.begin(), plain.end(), ','));
    char decimal = 0, group = 0;
    if (points && commas) {
        // The last one is the decimal point: 1,234.50 and 1.234,50.
        decimal = plain.rfind('.') > plain.rfind(',') ? '.' : ',';
        group = decimal == '.' ? ',' : '.';
        if (std::count(plain.begin(), plain.end(), decimal) != 1) return false;
    } else if (points == 1) {
        decimal = '.';
    } else if (points > 1) {
        group = '.';
    } else if (commas == 1 && decimalComma) {
        decimal = ',';
    } else if (commas) {
        group = ',';
    }
    std::string digits = plain, tail;
    if (decimal) {
        const size_t at = plain.rfind(decimal);
        digits = plain.substr(0, at);
        tail = plain.substr(at + 1);
        if (tail.find_first_not_of("0123456789") != std::string::npos) return false;
    }
    if (group) {
        // Groups of three behind a first one of one to three digits.
        std::string joined;
        size_t start = 0;
        bool first = true;
        while (true) {
            const size_t next = digits.find(group, start);
            const std::string part = digits.substr(start, next == std::string::npos ? std::string::npos : next - start);
            if (first ? (part.empty() || part.size() > 3) : part.size() != 3) return false;
            joined += part;
            first = false;
            if (next == std::string::npos) break;
            start = next + 1;
        }
        digits = joined;
        grouped = true;
    }
    decimals = static_cast<int>(tail.size());
    std::string classic = digits.empty() ? "0" : digits;
    if (!tail.empty()) classic += "." + tail;
    if (!exponent.empty()) classic += "e" + exponent;
    double parsed = std::numeric_limits<double>::quiet_NaN();   // stays so when the number is too large
    if (!TryParseFloat(classic, parsed) || !std::isfinite(parsed)) return false;
    value = parsed;
    return true;
}

} // namespace

// ============================================================================
// FORMAT CODES
// ============================================================================

bool LocaleUsesDecimalComma() {
    const std::lconv* conventions = std::localeconv();
    return conventions && conventions->decimal_point && conventions->decimal_point[0] == ',';
}

std::string FormatGeneralNumber(double value) {
    char buffer[64];
    if (value == std::floor(value) && std::fabs(value) < 1e15) {
        std::snprintf(buffer, sizeof(buffer), "%.0f", value);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.10G", value);   // locale-ok: shown to a person
    }
    return buffer;
}

std::string FormatFixedNumber(double value, int decimals, bool thousands) {
    const std::string plain = PlainFixed(value, decimals);
    std::string out;
    size_t i = 0;
    if (!plain.empty() && plain[0] == '-') { out += '-'; i = 1; }
    const size_t dot = std::min(plain.find('.'), plain.size());
    for (; i < dot; ++i) {
        out += plain[i];
        const size_t left = dot - i - 1;
        if (thousands && left > 0 && left % 3 == 0 && IsDigit(plain[i])) out += GroupChar();
    }
    if (dot < plain.size()) out += DecimalChar() + plain.substr(dot + 1);
    return out;
}

SpreadsheetFormattedValue FormatValueWithCode(double value, const std::string& code) {
    SpreadsheetFormattedValue result;
    if (code.empty()) {
        result.text = FormatGeneralNumber(value);
        return result;
    }
    std::vector<Section> sections;
    for (const std::string& part : SplitSections(code)) sections.push_back(ParseSection(part));

    // Which section writes it, and whether that section takes the sign.
    size_t index = 0;
    bool ownSign = false;
    const bool conditions = std::any_of(sections.begin(), sections.end(),
                                        [](const Section& s) { return !s.condition.empty(); });
    const size_t numeric = std::min<size_t>(sections.size(), 3);
    if (conditions) {
        index = numeric - 1;
        for (size_t i = 0; i < numeric; ++i) {
            if (!sections[i].condition.empty() && ConditionHolds(sections[i], value)) { index = i; break; }
        }
        // A section that only negatives reach has a sign of its own.
        const Section& chosen = sections[index];
        ownSign = chosen.condition.rfind("<", 0) == 0 && chosen.condition != "<>" && chosen.conditionValue <= 0.0;
    } else if (value < 0.0 && numeric >= 2) {
        index = 1;
        ownSign = true;
    } else if (value == 0.0 && numeric >= 3) {
        index = 2;
    }
    const Section& section = sections[index];
    result.color = section.color;
    if (section.date) {
        result.text = WriteDate(section, value);
        return result;
    }
    const std::string number = WriteNumber(section, std::fabs(value));
    // -0.001 with two places is 0.00, not -0.00.
    const bool allZero = number.find_first_of("123456789") == std::string::npos;
    result.text = value < 0.0 && !ownSign && !allZero ? "-" + number : number;
    return result;
}

SpreadsheetFormattedValue FormatTextWithCode(const std::string& text, const std::string& code) {
    SpreadsheetFormattedValue result;
    result.text = text;
    const std::vector<std::string> parts = SplitSections(code);
    std::string part;
    if (parts.size() >= 4) part = parts[3];
    else if (parts.size() == 1 && parts[0].find('@') != std::string::npos) part = parts[0];
    else return result;
    const Section section = ParseSection(part);
    result.text.clear();
    result.color = section.color;
    for (const Piece& piece : section.pieces) {
        if (piece.kind == PieceKind::Entry || piece.kind == PieceKind::General) result.text += text;
        else if (piece.kind == PieceKind::Literal) result.text += piece.text;
    }
    return result;
}

bool IsDateFormatCode(const std::string& code) {
    const std::vector<std::string> parts = SplitSections(code);
    return !parts.empty() && ParseSection(parts[0]).date;
}

std::vector<NumberFormatCodeSection> DescribeNumberFormatCode(const std::string& code) {
    std::vector<NumberFormatCodeSection> described;
    for (const std::string& part : SplitSections(code)) {
        if (described.size() == 3) break;
        const Section section = ParseSection(part);
        NumberFormatCodeSection out;
        out.color = section.color;
        std::string integers, exponents;
        bool behindPoint = false;
        for (size_t i = 0; i < section.pieces.size(); ++i) {
            const Piece& piece = section.pieces[i];
            switch (piece.kind) {
                case PieceKind::Literal: (out.digits || out.general ? out.after : out.before) += piece.text; break;
                case PieceKind::Slash: (out.digits ? out.after : out.before) += '/'; break;
                case PieceKind::Digit:
                    out.digits = true;
                    if (out.scientific) exponents += piece.text;
                    else if (behindPoint) ++out.decimals;
                    else integers += piece.text;
                    break;
                case PieceKind::Point: behindPoint = true; break;
                case PieceKind::Group: out.grouping = out.grouping || !behindPoint; break;
                case PieceKind::Percent: out.percent = true; (out.digits ? out.after : out.before) += '%'; break;
                case PieceKind::Exponent: out.scientific = true; break;
                case PieceKind::General:
                case PieceKind::Entry: out.general = true; break;
                case PieceKind::DatePart: break;
            }
        }
        out.integerDigits = static_cast<int>(std::count(integers.begin(), integers.end(), '0'));
        out.exponentDigits = static_cast<int>(exponents.size());
        described.push_back(out);
    }
    return described;
}

std::vector<DateFormatCodePart> DescribeDateFormatCode(const std::string& code) {
    std::vector<DateFormatCodePart> parts;
    const std::vector<std::string> sections = SplitSections(code);
    const Section section = ParseSection(sections.empty() ? std::string() : sections[0]);
    auto literal = [&parts](const std::string& text) {
        if (!parts.empty() && parts.back().literal) parts.back().text += text;
        else parts.push_back({ true, text });
    };
    for (size_t i = 0; i < section.pieces.size(); ++i) {
        const Piece& piece = section.pieces[i];
        if (piece.kind == PieceKind::DatePart) {
            std::string text = piece.text;
            if (text[0] == 'm' && text.size() <= 2 && IsMinutes(section, i)) text = std::string(text.size(), 'n');
            parts.push_back({ false, text });
        } else if (piece.kind == PieceKind::Literal || piece.kind == PieceKind::Digit) {
            literal(piece.text);
        } else if (piece.kind == PieceKind::Slash) {
            literal("/");
        } else if (piece.kind == PieceKind::Group) {
            literal(",");
        }
    }
    return parts;
}

bool CheckNumberFormatCode(const std::string& code, std::string& error) {
    error.clear();
    if (code.find_first_not_of(" \t") == std::string::npos) {
        error = Tr("Enter a format code, for example 0.00 or #,##0.00 \"kg\".");
        return false;
    }
    bool closed = true;
    const std::vector<std::string> parts = SplitSections(code, &closed);
    if (!closed) {
        error = Tr("A quotation mark or a bracket is not closed.");
        return false;
    }
    if (parts.size() > 4) {
        error = Tr("A format code has at most four parts: positive;negative;zero;text.");
        return false;
    }
    // Something of it has to show the value; a part may be empty (";;;" hides
    // the cell) or text only ("yes";"no").
    return true;
}

std::string AdjustFormatCodeDecimals(const std::string& code, int delta) {
    if (delta == 0 || IsDateFormatCode(code)) return code;
    auto placeholder = [](char c) { return c == '0' || c == '#' || c == '?'; };
    std::string out;
    size_t at = 0;
    bool done = false;   // this part's decimals
    while (at < code.size()) {
        const char c = code[at];
        // What is written as it is, or is no digit: quoted text, \x, _x, [Red].
        if (c == '"' || c == '[') {
            size_t end = code.find(c == '"' ? '"' : ']', at + 1);
            end = end == std::string::npos ? code.size() : end + 1;
            out += code.substr(at, end - at);
            at = end;
            continue;
        }
        if ((c == '\\' || c == '_' || c == '*') && at + 1 < code.size()) {
            out += code.substr(at, 2);
            at += 2;
            continue;
        }
        if (c == ';') done = false;
        if (done || !placeholder(c)) {
            out += c;
            ++at;
            continue;
        }
        // The digits up to the decimal point, then those behind it.
        while (at < code.size() && (placeholder(code[at]) || code[at] == ',')) out += code[at++];
        std::string decimals;
        if (at < code.size() && code[at] == '.') {
            ++at;
            while (at < code.size() && placeholder(code[at])) decimals += code[at++];
        }
        const int wanted = std::clamp(static_cast<int>(decimals.size()) + delta, 0, 15);
        decimals.resize(static_cast<size_t>(wanted), '0');
        if (!decimals.empty()) out += "." + decimals;
        done = true;
    }
    return out;
}

std::string NumberFormatToCode(const NumberFormat& format) {
    if (format.UsesFormatCode()) return format.formatCode;
    std::string digits = format.useThousandsSeparator ? "#,##0" : "0";
    if (format.decimalPlaces > 0) digits += "." + std::string(static_cast<size_t>(format.decimalPlaces), '0');
    std::string code;
    switch (format.category) {
        case NumberFormatCategory::General: code = "General"; break;
        case NumberFormatCategory::Number: code = digits; break;
        case NumberFormatCategory::Percentage: code = digits + "%"; break;
        case NumberFormatCategory::Scientific: code = digits + "E+00"; break;
        case NumberFormatCategory::Currency:
        case NumberFormatCategory::Accounting: {
            const std::string symbol = "\"" + format.currencySymbol + "\"";
            code = format.currencySymbolAfter ? digits + "\\ " + symbol : symbol + digits;
            if (format.category == NumberFormatCategory::Accounting) {
                return code + ";" + (format.negativeRed ? "[Red]" : "") + "(" + code + ")";
            }
            break;
        }
        case NumberFormatCategory::Text: return "@";
        default:
            return format.formatCode.empty() ? std::string("General") : format.formatCode;
    }
    return format.negativeRed ? code + ";[Red]-" + code : code;
}

NumberFormat NumberFormatFromCode(const std::string& code) {
    NumberFormat custom;
    custom.category = NumberFormatCategory::Custom;
    custom.formatCode = code;

    const std::vector<std::string> parts = SplitSections(code);
    if (parts.empty() || parts.size() > 2) return custom;
    const Section first = ParseSection(parts[0]);
    if (first.color || !first.condition.empty() || first.date) {
        if (first.date && parts.size() == 1) custom.category = NumberFormatCategory::Date;
        custom.useFormatCode = true;
        return custom;
    }

    // Read off the fields, then see whether they write the same code again.
    NumberFormat format;
    format.category = NumberFormatCategory::Number;
    format.decimalPlaces = 0;
    std::string before, after;
    bool digits = false, behindPoint = false, scientific = false, percent = false, simple = true;
    std::string places;
    for (const Piece& piece : first.pieces) {
        switch (piece.kind) {
            case PieceKind::Literal: (digits ? after : before) += piece.text; break;
            case PieceKind::Digit:
                if (!after.empty() || percent) simple = false;
                if (scientific) break;
                digits = true;
                if (behindPoint) { ++format.decimalPlaces; simple = simple && piece.text == "0"; }
                else places += piece.text;
                break;
            case PieceKind::Point: behindPoint = true; break;
            case PieceKind::Group:
                if (behindPoint) simple = false;
                format.useThousandsSeparator = true;
                places += ",";
                break;
            case PieceKind::Percent: percent = true; break;
            case PieceKind::Exponent: scientific = true; simple = simple && piece.text == "+"; break;
            case PieceKind::General: format.category = NumberFormatCategory::General; break;
            case PieceKind::Entry: format.category = NumberFormatCategory::Text; break;
            default: simple = false; break;
        }
    }
    const bool words = !before.empty() || !after.empty();
    if (format.category == NumberFormatCategory::General || format.category == NumberFormatCategory::Text) {
        simple = simple && !digits && !words && !percent;
        format.decimalPlaces = NumberFormat().decimalPlaces;
    } else {
        simple = simple && digits && (places == "0" || places == "#,##0");
        if (percent || scientific) {
            simple = simple && !words && !(percent && scientific);
            format.category = percent ? NumberFormatCategory::Percentage : NumberFormatCategory::Scientific;
        } else if (words) {
            // One currency, before or after: the menus' own kind of format.
            const bool behind = before.empty();
            std::string symbol = behind ? after : before;
            const bool spaced = behind ? TrimSpaceFront(symbol) : false;
            std::string bare = symbol;
            Trim(bare);
            simple = simple && (before.empty() || after.empty()) && IsKnownCurrency(bare) && (!behind || (spaced && bare == symbol));
            format.category = NumberFormatCategory::Currency;
            format.currencySymbol = symbol;   // a space behind a leading symbol stays with it
            format.currencySymbolAfter = behind;
        }
    }
    if (simple && parts.size() == 2) {
        // "...;[Red]-..." is the same format with its negatives in red.
        const Section second = ParseSection(parts[1]);
        const Section wanted = ParseSection("[Red]-" + parts[0]);
        bool same = second.color && *second.color == Color(255, 0, 0) && second.pieces.size() == wanted.pieces.size() &&
                    second.condition.empty();
        for (size_t i = 0; same && i < wanted.pieces.size(); ++i) {
            same = second.pieces[i].kind == wanted.pieces[i].kind && second.pieces[i].text == wanted.pieces[i].text;
        }
        simple = same;
        format.negativeRed = same;
    }
    if (!simple) return custom;
    format.formatCode = NumberFormatToCode(format);
    return format;
}

// ============================================================================
// TYPED ENTRIES
// ============================================================================

bool ParseSpreadsheetNumberEntry(const std::string& given, SpreadsheetNumberEntry& entry, bool decimalComma) {
    std::string text = given;
    Trim(text);
    if (text.empty() || text.size() > 64) return false;
    entry = SpreadsheetNumberEntry();

    // Money in brackets is negative in an account: "(121.50 €)".
    bool bracketed = false;
    if (text.size() > 2 && text.front() == '(' && text.back() == ')') {
        bracketed = true;
        text = text.substr(1, text.size() - 2);
        Trim(text);
    }
    int sign = TakeSign(text);

    if (!text.empty() && text.back() == '%') {
        entry.percent = true;
        text.pop_back();
        Trim(text);
    } else {
        auto take = [&](const std::string& symbol) {
            if (entry.currency || text.size() <= symbol.size()) return;
            const bool letters = std::isalpha(static_cast<unsigned char>(symbol.back()));
            if (text.compare(0, symbol.size(), symbol) == 0) {
                // "CHF5" is written, "krone 5" is not a currency.
                std::string rest = text.substr(symbol.size());
                if (letters && std::isalpha(static_cast<unsigned char>(rest[0]))) return;
                entry.currency = true;
                text = rest;
            } else if (text.compare(text.size() - symbol.size(), symbol.size(), symbol) == 0) {
                entry.currency = entry.symbolAfter = true;
                text.erase(text.size() - symbol.size());
            } else {
                return;
            }
            entry.currencySymbol = symbol;
            Trim(text);
        };
        for (const std::string& symbol : CurrencySigns()) take(symbol);
        for (const std::string& code : CurrencyCodes()) take(code);
        if (entry.currency) {
            // "$-20" and "€ -5" have the sign behind the symbol.
            if (sign == 0) sign = TakeSign(text);
            Trim(text);
            // "1250.-" and "1250,--" are whole amounts.
            for (const char* whole : { ".--", ",--", ".-", ",-", ".\xE2\x80\x93", ",\xE2\x80\x93", ".\xE2\x80\x94", ",\xE2\x80\x94" }) {
                const std::string ending = whole;
                if (text.size() > ending.size() &&
                    text.compare(text.size() - ending.size(), ending.size(), ending) == 0) {
                    text.erase(text.size() - ending.size());
                    break;
                }
            }
        }
    }
    if (bracketed) {
        if (sign != 0 || !entry.currency) return false;   // "(5)" may be a list's number
        sign = -1;
    }
    double value = 0.0;
    if (!ParseUnsigned(text, decimalComma, entry.currency, value, entry.decimals, entry.grouped)) return false;
    if (sign < 0) value = -value;
    entry.value = entry.percent ? value / 100.0 : value;
    return true;
}

NumberFormat CurrencyFormatOfEntry(const SpreadsheetNumberEntry& entry) {
    NumberFormat format = NumberFormat::Currency(entry.currencySymbol, entry.decimals > 0 ? std::max(2, std::min(entry.decimals, 15)) : 0,
                                                 entry.symbolAfter);
    // A code in front stands apart from the amount: "CHF 5", not "CHF5".
    if (!entry.symbolAfter && !entry.currencySymbol.empty() &&
        std::isalpha(static_cast<unsigned char>(entry.currencySymbol.back()))) {
        format.currencySymbol += " ";
    }
    format.useThousandsSeparator = entry.grouped;
    format.formatCode = NumberFormatToCode(format);
    return format;
}

} // namespace UltraCanvas
