// Apps/UltraMail/engine/UltraMailDateText.cpp
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailDateText.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <string_view>

using UltraCanvas::UltraLocalisation;

namespace UltraMail {

namespace {

// In the reader's own time (as the account bar's New today): in UTC a message
// from late last evening showed a time of day as if it were today's, east of
// Greenwich, and today's early mail a date, west of it.
std::tm LocalTime(std::time_t t) {
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return tm;
}

} // namespace

std::string DayMonthPattern(const std::string& pattern) {
    // The run of y outside quotes.
    std::size_t from = std::string::npos, to = 0;
    bool quoted = false;
    for (std::size_t i = 0; i < pattern.size() && from == std::string::npos; ++i) {
        if (pattern[i] == '\'') quoted = !quoted;
        else if (!quoted && pattern[i] == 'y') from = i;
    }
    if (from == std::string::npos) return pattern;
    to = pattern.find_first_not_of('y', from);
    if (to == std::string::npos) to = pattern.size();

    std::string rest;
    if (pattern.find_first_of("dM") > from) {
        // The year comes first: with it goes everything up to the month or day.
        rest = pattern.substr(pattern.find_first_of("dM", to) == std::string::npos
                              ? to : pattern.find_first_of("dM", to));
    } else {
        // The year comes last: with it goes what follows (Russian 'г.') and
        // what joins it - a comma, a slash, a word in quotes ('de'), a mark of
        // direction - but not the full stop of "14.01.".
        rest = pattern.substr(0, from);
        for (bool again = true; again && !rest.empty();) {
            again = false;
            if (const char last = rest.back(); last == ' ' || last == ',' || last == '/' || last == '-') {
                rest.pop_back();
                again = true;
            } else if (last == '\'') {
                const std::size_t open = rest.rfind('\'', rest.size() - 2);
                if (rest.size() > 1 && open != std::string::npos) {
                    rest.erase(open);
                    again = true;
                }
            } else {
                for (std::string_view mark : { std::string_view("\xE2\x80\x8F"), std::string_view("\xE2\x80\x8E") })
                    if (rest.size() >= mark.size() &&
                        rest.compare(rest.size() - mark.size(), mark.size(), mark) == 0) {
                        rest.erase(rest.size() - mark.size());
                        again = true;
                    }
            }
        }
    }
    const bool whole = rest.find('d') != std::string::npos && rest.find('M') != std::string::npos;
    return whole ? rest : pattern;
}

std::string FormatListDate(int64_t epoch, std::time_t now) {
    if (epoch <= 0) return "";
    const std::tm tm = LocalTime(static_cast<std::time_t>(epoch));
    const std::tm today = LocalTime(now);
    if (tm.tm_year != today.tm_year)
        return UltraLocalisation::FormatDate(tm, UltraLocalisation::DateStyle::Medium);
    if (tm.tm_yday == today.tm_yday) return UltraLocalisation::FormatTime(tm);
    const UltraLocalisation::LocaleFormats formats = UltraLocalisation::CurrentFormats();
    return UltraLocalisation::FormatDatePattern(tm, DayMonthPattern(formats.mediumDate), formats);
}

std::string FormatShortDate(int64_t epoch) {
    if (epoch <= 0) return "";
    return UltraLocalisation::FormatDateTime(static_cast<std::time_t>(epoch), UltraLocalisation::DateStyle::Medium,
                                             UltraLocalisation::TimeStyle::Short);
}

} // namespace UltraMail
