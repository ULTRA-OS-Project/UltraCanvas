// Apps/UltraMail/engine/UltraMailDateText.h
// When a message was sent, as the message list and the reading pane say it: in
// the reader's own time, with the date and time formats of the system's region
// settings and the month names of the interface language
// (UltraLocalisation::CurrentFormats). Plain C++, no UI.
// Version: 0.1.0 - moved out of ui/UltraMailMailView.cpp and ui/UltraMailMessagePreview.cpp, where
//                  the formats were fixed ("%b %d, %Y") and the months English
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstdint>
#include <ctime>
#include <string>

namespace UltraMail {

// A row of the message list: the time today ("14:02"), day and month this year
// ("14. Jan."), the whole date before that ("14.01.2025"). Empty for 0. `now`
// is the moment "today" is judged by.
std::string FormatListDate(int64_t epoch, std::time_t now = std::time(nullptr));

// Date and time ("14.01.2025 14:02"); empty for 0.
std::string FormatShortDate(int64_t epoch);

// A date pattern (TR35) without its year and what joins the year to the rest:
// "MMM d, yyyy" -> "MMM d", "dd.MM.yyyy" -> "dd.MM.", "yyyy年M月d日" -> "M月d日".
// The pattern itself when nothing sensible is left.
std::string DayMonthPattern(const std::string& pattern);

} // namespace UltraMail
