// core/UltraCanvasSpreadsheetFormulaValues.cpp
// The conversion rules of spreadsheet formulas (see the header).
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasSpreadsheetFormulaValues.h"
#include "UltraCanvasSpreadsheetNumberFormat.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

namespace UltraCanvas {

namespace {

constexpr double kNoise = 1.0 / (16777216.0 * 16777216.0);   // 2^-48, about 3.6E-15

bool IsDigitChar(char c) { return c >= '0' && c <= '9'; }

double PowerOfTen(int n) {
    // Exact up to 10^22; std::pow is not everywhere.
    static const double exact[] = {1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
                                   1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
    return n >= 0 && n <= 22 ? exact[n] : std::pow(10.0, n);
}

} // namespace

// ============================================================================
// NUMBERS
// ============================================================================

bool FormulaNumbersEqual(double a, double b) {
    if (a == b) return true;
    if (a == 0.0 || b == 0.0 || (a < 0.0) != (b < 0.0)) return false;
    const double off = std::fabs(a - b);
    if (!std::isfinite(off)) return false;
    const double x = std::fabs(a), y = std::fabs(b);
    if (off >= x * kNoise || off >= y * kNoise) return false;
    // Whole numbers a double holds exactly differ when they differ.
    constexpr double kExact = 9007199254740992.0;   // 2^53
    return !(x <= kExact && y <= kExact && x == std::floor(x) && y == std::floor(y));
}

double FormulaAddNumbers(double a, double b) {
    if ((a < 0.0) != (b < 0.0) && FormulaNumbersEqual(a, -b)) return 0.0;
    return a + b;
}

double FormulaCleanNumber(double v) {
    const double magnitude = std::fabs(v);
    if (!std::isfinite(v) || magnitude == 0.0 || magnitude >= 1e15 || magnitude < 1e-290) return v;
    const int places = 14 - static_cast<int>(std::floor(std::log10(magnitude)));
    const double scale = PowerOfTen(std::abs(places));
    if (!std::isfinite(scale)) return v;
    return places >= 0 ? std::round(v * scale) / scale : std::round(v / scale) * scale;
}

double FormulaRoundNumber(double v, int digits, FormulaRounding mode) {
    if (v == 0.0 || !std::isfinite(v)) return v;
    digits = std::clamp(digits, -308, 308);
    const double scale = PowerOfTen(std::abs(digits));
    const double scaled = digits >= 0 ? v * scale : v / scale;
    // Nothing to round behind the digits a number has.
    if (!std::isfinite(scaled) || std::fabs(scaled) >= 1e15) return v;
    const double clean = FormulaCleanNumber(scaled);
    double whole = 0.0;
    switch (mode) {
        case FormulaRounding::Nearest: whole = std::round(clean); break;
        case FormulaRounding::AwayFromZero: whole = clean < 0 ? std::floor(clean) : std::ceil(clean); break;
        case FormulaRounding::TowardZero: whole = std::trunc(clean); break;
    }
    if (whole == 0.0) return 0.0;
    return digits >= 0 ? whole / scale : whole * scale;
}

void FormulaSum::Add(double v) {
    const double next = sum_ + v;
    if (std::fabs(sum_) >= std::fabs(v)) lost_ += (sum_ - next) + v;
    else lost_ += (v - next) + sum_;
    sum_ = next;
    largest_ = std::max({largest_, std::fabs(next), std::fabs(v)});
    if (whole_ && v != std::floor(v)) whole_ = false;
}

double FormulaSum::Result() const {
    if (!std::isfinite(sum_)) return sum_;
    const double total = sum_ + lost_;
    return !whole_ && std::fabs(total) < largest_ * kNoise ? 0.0 : total;
}

// ============================================================================
// TEXT
// ============================================================================

std::string FormulaNumberText(double v) {
    if (v == 0.0) return "0";
    if (!std::isfinite(v)) return CellErrorToString(CellErrorType::NumError);
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "%.14e", std::fabs(v));   // locale-ok: only the digits are read
    std::string digits;
    const char* p = buffer;
    for (; *p && *p != 'e'; ++p) if (IsDigitChar(*p)) digits += *p;
    int exponent = 0, sign = 1;
    if (*p == 'e') {
        ++p;
        if (*p == '-' || *p == '+') sign = *p++ == '-' ? -1 : 1;
        for (; IsDigitChar(*p); ++p) exponent = exponent * 10 + (*p - '0');
        exponent *= sign;
    }
    while (digits.size() > 1 && digits.back() == '0') digits.pop_back();
    const int count = static_cast<int>(digits.size());

    const char* point = LocaleUsesDecimalComma() ? "," : ".";
    std::string out = v < 0 ? "-" : "";
    if (exponent >= 0 && exponent < 20) {
        if (count <= exponent + 1) return out + digits + std::string(static_cast<size_t>(exponent + 1 - count), '0');
        return out + digits.substr(0, static_cast<size_t>(exponent) + 1) + point +
               digits.substr(static_cast<size_t>(exponent) + 1);
    }
    if (exponent < 0 && 1 - exponent + count <= 20) {
        return out + "0" + point + std::string(static_cast<size_t>(-exponent - 1), '0') + digits;
    }
    out += digits.substr(0, 1);
    if (count > 1) out += point + digits.substr(1);
    const std::string power = std::to_string(std::abs(exponent));
    return out + (exponent < 0 ? "E-" : "E+") + (power.size() < 2 ? "0" : "") + power;
}

namespace {

template <typename Fn>
std::string MapLetters(const std::string& text, Fn change) {
    if (std::all_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) < 0x80; })) {
        std::string out = text;
        for (char& c : out) c = static_cast<char>(change(static_cast<gunichar>(static_cast<unsigned char>(c))));
        return out;
    }
    const std::string valid = utf8_make_valid(text);
    std::string out;
    for (const char* p = valid.c_str(); *p; p = g_utf8_next_char(p)) out += utf8_encode(change(g_utf8_get_char(p)));
    return out;
}

} // namespace

std::string FormulaLowerText(const std::string& text) {
    return MapLetters(text, [](gunichar c) { return g_unichar_tolower(c); });
}

std::string FormulaUpperText(const std::string& text) {
    return MapLetters(text, [](gunichar c) { return g_unichar_toupper(c); });
}

std::string FormulaProperText(const std::string& text) {
    bool start = true;
    return MapLetters(text, [&start](gunichar c) {
        const bool letter = g_unichar_isalpha(c) || g_unichar_ismark(c);
        const gunichar out = !letter ? c : start ? g_unichar_toupper(c) : g_unichar_tolower(c);
        start = !letter;
        return out;
    });
}

int CompareFormulaTexts(const std::string& a, const std::string& b) {
    const std::string x = FormulaLowerText(a), y = FormulaLowerText(b);
    if (x == y) return 0;
    // Signs, then digits, then letters; an accent decides only between texts
    // otherwise the same.
    auto key = [](const std::string& text) {
        std::vector<std::pair<int, gunichar>> out;
        gchar* parts = g_utf8_normalize(text.c_str(), static_cast<gssize>(text.size()), G_NORMALIZE_DEFAULT);
        const char* p = parts ? parts : "";
        for (; *p; p = g_utf8_next_char(p)) {
            const gunichar c = g_utf8_get_char(p);
            if (g_unichar_ismark(c) && c < 0x0370) continue;   // the accents of Latin letters
            out.emplace_back(g_unichar_isalpha(c) ? 2 : g_unichar_isdigit(c) ? 1 : 0, c);
        }
        g_free(parts);
        return out;
    };
    const auto kx = key(x), ky = key(y);
    if (kx != ky) return kx < ky ? -1 : 1;
    return x < y ? -1 : 1;
}

// ============================================================================
// DATES AND TIMES IN TEXT
// ============================================================================

namespace {

void TrimText(std::string& text) {
    auto space = [&](size_t at, size_t& length) {
        for (const char* s : {" ", "\t", "\n", "\r", "\xC2\xA0", "\xE2\x80\xAF"}) {
            const std::string mark = s;
            if (text.compare(at, mark.size(), mark) == 0) { length = mark.size(); return true; }
        }
        return false;
    };
    size_t length = 0;
    while (!text.empty() && space(0, length)) text.erase(0, length);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\n' || text.back() == '\r')) text.pop_back();
    while (text.size() >= 2 && text.compare(text.size() - 2, 2, "\xC2\xA0") == 0) text.erase(text.size() - 2);
}

int DaysOfMonth(int year, int month) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)) return 29;
    return days[month - 1];
}

// The month (1-12) a word names, in English or the language of the formats:
// "jan", "Januar", "Sept"; 0 when none.
int MonthOfWord(const std::string& word) {
    static const std::array<const char*, 12> kEnglish = {
        "january", "february", "march",     "april",   "may",      "june",
        "july",    "august",   "september", "october", "november", "december"};
    const std::string w = FormulaLowerText(word);
    for (size_t m = 0; m < kEnglish.size(); ++m) {
        const std::string name = kEnglish[m];
        if (w == name || (w.size() >= 3 && w.size() <= 4 && name.compare(0, w.size(), w) == 0)) return static_cast<int>(m) + 1;
    }
    const auto formats = UltraLocalisation::CurrentFormats();
    std::tm day{};
    day.tm_year = 124;
    day.tm_mday = 1;
    for (int m = 0; m < 12; ++m) {
        day.tm_mon = m;
        for (const char* pattern : {"MMM", "MMMM"}) {
            std::string name = FormulaLowerText(UltraLocalisation::FormatDatePattern(day, pattern, formats));
            while (!name.empty() && name.back() == '.') name.pop_back();
            if (!name.empty() && w == name) return m + 1;
        }
    }
    return 0;
}

bool DayBeforeMonth() {
    const std::string pattern = UltraLocalisation::CurrentFormats().shortDate;
    const size_t day = pattern.find('d'), month = pattern.find('M');
    return day != std::string::npos && month != std::string::npos && day < month;
}

// "2024-01-15", "1/15/2024", "15.1.2024", "15-Jan-2024", "January 15, 2024",
// "Jan 2024" (its first day). Nothing without a year: "1/2" is not a date.
bool ReadDate(std::string text, double& serial) {
    TrimText(text);
    if (text.empty() || text.size() > 40) return false;
    struct Part { bool number; std::string text; };
    std::vector<Part> parts;
    std::string marks;   // the separators between the numbers, one each
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (IsDigitChar(text[i])) {
            size_t e = i;
            while (e < text.size() && IsDigitChar(text[e])) ++e;
            parts.push_back({true, text.substr(i, e - i)});
            i = e;
        } else if (std::isalpha(c) || c >= 0x80) {
            size_t e = i;
            while (e < text.size() && (std::isalpha(static_cast<unsigned char>(text[e])) ||
                                       static_cast<unsigned char>(text[e]) >= 0x80)) ++e;
            parts.push_back({false, text.substr(i, e - i)});
            i = e;
        } else {
            size_t e = i;
            std::string between;
            while (e < text.size() && std::string(" ,.-/").find(text[e]) != std::string::npos) between += text[e++];
            if (e == i) return false;
            if (parts.empty() || (e == text.size() && between != ".")) return false;
            // One mark, with spaces around it at most: "Jan 15, 2024".
            const size_t signs = static_cast<size_t>(std::count_if(between.begin(), between.end(), [](char k) { return k != ' '; }));
            if (signs > 1) return false;
            const size_t at = between.find_first_not_of(' ');
            marks += at == std::string::npos ? ' ' : between[at];
            i = e;
        }
    }
    auto yearOf = [](const std::string& digits, int& year) {
        if (digits.size() != 4 && digits.size() > 2) return false;
        year = std::atoi(digits.c_str());
        if (digits.size() <= 2) year += year < 30 ? 2000 : 1900;
        return year >= 1900 && year <= 9999;
    };
    auto valid = [](int y, int m, int d) { return m >= 1 && m <= 12 && d >= 1 && d <= DaysOfMonth(y, m); };
    auto done = [&serial](int y, int m, int d) {
        serial = DateTimeValue::FromDate(y, m, d).serialNumber;
        return true;
    };

    int year = 0, month = 0;
    const size_t words = static_cast<size_t>(std::count_if(parts.begin(), parts.end(), [](const Part& p) { return !p.number; }));
    if (words == 1) {
        size_t at = 0;
        while (parts[at].number) ++at;
        month = MonthOfWord(parts[at].text);
        if (month == 0) return false;
        if (parts.size() == 2 && at == 0) {   // Jan 2024
            return parts[1].text.size() == 4 && yearOf(parts[1].text, year) && done(year, month, 1);
        }
        if (parts.size() != 3) return false;
        const std::string& dayText = at == 0 ? parts[1].text : parts[0].text;
        const std::string& yearText = parts[2].text;
        if (at == 2) return false;
        if (at == 1 && dayText.size() == 4) {   // 2024-Jan-15
            const int d = std::atoi(yearText.c_str());
            return yearText.size() <= 2 && yearOf(dayText, year) && valid(year, month, d) && done(year, month, d);
        }
        const int d = std::atoi(dayText.c_str());
        return dayText.size() <= 2 && yearOf(yearText, year) && valid(year, month, d) && done(year, month, d);
    }
    if (words != 0 || parts.size() != 3 || marks.size() != 2 || marks[0] != marks[1]) return false;
    if (marks[0] != '-' && marks[0] != '/' && marks[0] != '.') return false;
    if (parts[0].text.size() == 4) {   // the year first: year, month, day
        const int m = std::atoi(parts[1].text.c_str()), d = std::atoi(parts[2].text.c_str());
        return parts[1].text.size() <= 2 && parts[2].text.size() <= 2 && yearOf(parts[0].text, year) &&
               valid(year, m, d) && done(year, m, d);
    }
    if (parts[0].text.size() > 2 || parts[1].text.size() > 2 || !yearOf(parts[2].text, year)) return false;
    int first = std::atoi(parts[0].text.c_str()), second = std::atoi(parts[1].text.c_str());
    // Dots are written day first everywhere they are used.
    const bool dayFirst = marks[0] == '.' || DayBeforeMonth();
    if (!dayFirst) std::swap(first, second);
    if (valid(year, second, first)) return done(year, second, first);
    return marks[0] != '.' && valid(year, first, second) && done(year, first, second);
}

// "14:30", "2:30:15 PM", "0:0:1.5", "6 PM", "25:00" as a part of a day.
bool ReadTime(std::string text, double& days) {
    TrimText(text);
    int half = 0;   // 1 AM, 2 PM
    if (text.size() > 2) {
        std::string tail = FormulaLowerText(text.substr(text.size() - 2));
        if (tail == "am" || tail == "pm") {
            half = tail == "am" ? 1 : 2;
            text.erase(text.size() - 2);
            TrimText(text);
        }
    }
    std::vector<std::string> parts(1);
    for (char c : text) {
        if (c == ':') parts.emplace_back();
        else parts.back() += c;
    }
    if (parts.size() > 3 || (parts.size() == 1 && half == 0)) return false;
    double value[3] = {0, 0, 0};
    for (size_t i = 0; i < parts.size(); ++i) {
        const std::string& p = parts[i];
        const bool fraction = i == 2 && p.find('.') != std::string::npos;
        if (p.empty() || !IsDigitChar(p[0]) || p.size() > (fraction ? 12u : i == 0 ? 4u : 2u)) return false;
        if (p.find_first_not_of(fraction ? "0123456789." : "0123456789") != std::string::npos) return false;
        if (!TryParseFloat(p, value[i])) return false;
    }
    if (value[1] >= 60 || value[2] >= 60) return false;
    if (half != 0) {
        if (value[0] < 1 || value[0] > 12) return false;
        value[0] = (value[0] == 12 ? 0 : value[0]) + (half == 2 ? 12 : 0);
    }
    days = (value[0] * 3600.0 + value[1] * 60.0 + value[2]) / 86400.0;
    return true;
}

// A date, a time, or a date with a time behind it.
bool ReadDateTime(const std::string& given, double& date, bool& hasDate, double& time) {
    std::string text = given;
    TrimText(text);
    date = time = 0.0;
    hasDate = false;
    if (text.empty() || text.size() > 64 || text.find_first_of("0123456789") == std::string::npos) return false;
    if (ReadDate(text, date)) return hasDate = true;
    if (ReadTime(text, time)) return true;
    // The date ends at a space, or at the T of 2024-01-15T14:30.
    for (size_t at = text.find_first_of(" T"); at != std::string::npos; at = text.find_first_of(" T", at + 1)) {
        if (ReadDate(text.substr(0, at), date) && ReadTime(text.substr(at + 1), time)) return hasDate = true;
    }
    return false;
}

// "1 1/2", "0 3/4": a fraction has its whole number, "1/2" alone is none.
bool ReadFraction(std::string text, double& number) {
    double sign = 1.0;
    if (!text.empty() && (text[0] == '-' || text[0] == '+')) {
        if (text[0] == '-') sign = -1.0;
        text.erase(0, 1);
    }
    const size_t space = text.find(' '), slash = text.find('/');
    if (space == std::string::npos || slash == std::string::npos || slash < space) return false;
    const std::string whole = text.substr(0, space);
    std::string top = text.substr(space + 1, slash - space - 1), bottom = text.substr(slash + 1);
    TrimText(top);
    TrimText(bottom);
    for (const std::string& p : {whole, top, bottom}) {
        if (p.empty() || p.size() > 9 || p.find_first_not_of("0123456789") != std::string::npos) return false;
    }
    const double d = std::atoi(bottom.c_str());
    if (d == 0.0) return false;
    number = sign * (std::atoi(whole.c_str()) + std::atoi(top.c_str()) / d);
    return true;
}

} // namespace

bool FormulaTextNumber(const std::string& given, double& number) {
    std::string text = given;
    TrimText(text);
    if (text.find_first_of("0123456789") == std::string::npos) return false;
    const bool comma = LocaleUsesDecimalComma();
    SpreadsheetNumberEntry entry;
    if (ParseSpreadsheetNumberEntry(text, entry, comma)) { number = entry.value; return true; }
    // "(5)" and "5-" are negative.
    if (text.size() > 2 && ((text.front() == '(' && text.back() == ')') || (text.back() == '-' && IsDigitChar(text[0])))) {
        const bool brackets = text.front() == '(';
        const std::string inner = brackets ? text.substr(1, text.size() - 2) : text.substr(0, text.size() - 1);
        if (!inner.empty() && inner.find_first_of("+-(") == std::string::npos &&
            ParseSpreadsheetNumberEntry(inner, entry, comma)) {
            number = -entry.value;
            return true;
        }
    }
    if (ReadFraction(text, number)) return true;
    double date = 0.0, time = 0.0;
    bool hasDate = false;
    if (!ReadDateTime(text, date, hasDate, time)) return false;
    number = date + time;
    return true;
}

bool FormulaTextDate(const std::string& text, double& serial) {
    double time = 0.0;
    bool hasDate = false;
    return ReadDateTime(text, serial, hasDate, time) && hasDate;
}

// ============================================================================
// VALUES
// ============================================================================

CellErrorType FormulaValueToNumber(const FormulaValue& v, double& number) {
    number = 0.0;
    if (v.IsError()) return v.GetError();
    if (v.IsArray()) return FormulaValueToNumber(v.TopLeft(), number);
    if (v.IsLambda()) return CellErrorType::ValueError;
    if (v.IsText()) return FormulaTextNumber(v.GetText(), number) ? CellErrorType::NoError : CellErrorType::ValueError;
    number = v.GetNumber();   // TRUE is 1, an empty cell 0
    return CellErrorType::NoError;
}

CellErrorType FormulaValueToTruth(const FormulaValue& v, bool& truth) {
    truth = false;
    if (v.IsError()) return v.GetError();
    if (v.IsArray()) return FormulaValueToTruth(v.TopLeft(), truth);
    if (v.IsLambda()) return CellErrorType::ValueError;
    if (v.IsText()) {
        const std::string word = FormulaLowerText(v.GetText());
        if (word != "true" && word != "false") return CellErrorType::ValueError;
        truth = word == "true";
        return CellErrorType::NoError;
    }
    truth = v.GetBoolean();
    return CellErrorType::NoError;
}

int CompareFormulaValues(const FormulaValue& a, const FormulaValue& b) {
    auto rank = [](const FormulaValue& v, const FormulaValue& other) {
        const FormulaValue& kind = v.IsEmpty() ? other : v;   // an empty cell is of the other's kind
        return kind.IsText() ? 1 : kind.IsBoolean() ? 2 : kind.IsError() ? 3 : 0;
    };
    const int ra = rank(a, b), rb = rank(b, a);
    if (ra != rb) return ra < rb ? -1 : 1;
    if (ra == 1) return CompareFormulaTexts(a.GetText(), b.GetText());
    if (ra == 2) return static_cast<int>(a.GetBoolean()) - static_cast<int>(b.GetBoolean());
    if (ra == 3) return 0;
    const double x = a.GetNumber(), y = b.GetNumber();
    return FormulaNumbersEqual(x, y) ? 0 : x < y ? -1 : 1;
}

} // namespace UltraCanvas
