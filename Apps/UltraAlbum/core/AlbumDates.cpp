// Apps/UltraAlbum/core/AlbumDates.cpp
// See AlbumDates.h.
// Version: 0.1.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework / ULTRA OS
#include "AlbumDates.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <vector>

using UltraCanvas::Tr;
using UltraCanvas::UltraLocalisation;

namespace UltraAlbum {

namespace {

std::tm LocalTime(int64_t seconds) {
    const std::time_t when = static_cast<std::time_t>(seconds);
    std::tm out{};
#ifdef _WIN32
    localtime_s(&out, &when);
#else
    localtime_r(&when, &out);
#endif
    return out;
}

bool SameDay(const std::tm& a, const std::tm& b) {
    return a.tm_year == b.tm_year && a.tm_yday == b.tm_yday;
}

// A pattern's parts: a run of one field letter, or the text between two.
struct Part {
    char field = 0;      // 0 for text
    std::string text;    // as written, quotes included
};

std::vector<Part> PartsOf(std::string_view pattern) {
    std::vector<Part> parts;
    auto literal = [&parts]() -> std::string& {
        if (parts.empty() || parts.back().field) parts.push_back({});
        return parts.back().text;
    };
    for (size_t i = 0; i < pattern.size();) {
        const char c = pattern[i];
        if (c == '\'') {
            size_t end = pattern.find('\'', i + 1);
            end = end == std::string_view::npos ? pattern.size() : end + 1;
            literal().append(pattern.substr(i, end - i));
            i = end;
        } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            size_t end = i;
            while (end < pattern.size() && pattern[end] == c) ++end;
            parts.push_back({c, std::string(pattern.substr(i, end - i))});
            i = end;
        } else {
            literal() += c;
            ++i;
        }
    }
    return parts;
}

// Text that belongs to the field before it rather than joining two: the 月
// after a month's number.
bool IsSuffix(const std::string& text) {
    return !text.empty() && static_cast<unsigned char>(text[0]) >= 0xE3;   // CJK and Hangul, not the Arabic comma
}

} // namespace

std::string PatternWithout(std::string_view pattern, char field) {
    std::vector<Part> parts = PartsOf(pattern);
    const auto found = std::find_if(parts.begin(), parts.end(), [field](const Part& p) { return p.field == field; });
    if (found == parts.end()) return std::string(pattern);
    size_t at = static_cast<size_t>(found - parts.begin());

    const bool textAfter = at + 1 < parts.size() && !parts[at + 1].field;
    const bool fieldAfter = at + (textAfter ? 2 : 1) < parts.size();
    const bool textBefore = at > 0 && !parts[at - 1].field;
    const bool fieldBefore = at > (textBefore ? 1u : 0u);

    std::string before, after;
    for (size_t i = 0; i < at; ++i) {
        // At the end of the date nothing is left for the text before to join.
        if (i + 1 == at && textBefore && !fieldAfter && !IsSuffix(parts[i].text)) break;
        before += parts[i].text;
    }
    for (size_t i = at + (textAfter ? 2 : 1); i < parts.size(); ++i) after += parts[i].text;
    if (!fieldBefore) before.clear();
    std::string out = before + after;
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::string MonthTitle(int64_t takenAt) {
    const auto formats = UltraLocalisation::CurrentFormats();
    return UltraLocalisation::FormatDatePattern(LocalTime(takenAt), PatternWithout(formats.longDate, 'd'), formats);
}

std::string GroupTitle(int64_t takenAt, Grouping grouping, int64_t now) {
    if (grouping == Grouping::Months) return MonthTitle(takenAt);
    const std::tm when = LocalTime(takenAt);
    if (grouping == Grouping::Years) return std::to_string(when.tm_year + 1900);

    const std::tm today = LocalTime(now);
    if (SameDay(when, today)) return Tr("Today");
    // The calendar's day before, also when the clocks changed that night.
    std::tm yesterday = today;
    yesterday.tm_mday -= 1;
    yesterday.tm_hour = 12;
    yesterday.tm_isdst = -1;
    const std::time_t noon = std::mktime(&yesterday);
    if (noon != static_cast<std::time_t>(-1) && SameDay(when, LocalTime(static_cast<int64_t>(noon))))
        return Tr("Yesterday");
    if (when.tm_year != today.tm_year)
        return UltraLocalisation::FormatDate(when, UltraLocalisation::DateStyle::Full);
    const auto formats = UltraLocalisation::CurrentFormats();
    return UltraLocalisation::FormatDatePattern(when, PatternWithout(formats.fullDate, 'y'), formats);
}

std::string LengthText(int64_t durationMs) {
    // A clip shorter than a second is still not "0:00".
    const int64_t seconds = std::max<int64_t>(durationMs > 0 ? 1 : 0, (durationMs + 500) / 1000);
    char text[32];
    if (seconds >= 3600)
        std::snprintf(text, sizeof text, "%d:%02d:%02d", static_cast<int>(seconds / 3600),
                      static_cast<int>(seconds / 60 % 60), static_cast<int>(seconds % 60));
    else
        std::snprintf(text, sizeof text, "%d:%02d", static_cast<int>(seconds / 60), static_cast<int>(seconds % 60));
    return text;
}

} // namespace UltraAlbum
