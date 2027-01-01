// UltraAI/adapters/marian/src/MarianClockTimes.h
// Clock times written in digits before a model reads them. The models know
// "7:30" and get "halb acht", "sept heures et demie" and "полвосьмого" wrong, by
// an hour or altogether.
// Version: 0.2.0 - DropInventedDayHalf
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include <string>
#include <string_view>

namespace UltraAI::Marian {

// `text` with its clock times as H:MM: "halb acht" and "half past seven" are
// 7:30, "2:30 pm" is 14:30. A time that does not say which half of the day it
// means does not say so afterwards either. Everything else stays as it is, and
// so does text in a language without rules here (they are: "de", "en", "es",
// "fr", "pt", "ru").
std::string WriteClockTimes(std::string_view text, const std::string& language);

// `english`, translated from `sentence` in Japanese or Chinese, without an "am"
// or "p.m." that no word of it says: the models put one after about one
// time in three, after "19:00" too.
std::string DropInventedDayHalf(std::string_view english, std::string_view sentence);

// The same the other way: `chinese` without a "晚上" before a time where the
// English `sentence` says neither "tonight" nor "20:00".
std::string DropInventedEvening(std::string_view chinese, std::string_view sentence);

} // namespace UltraAI::Marian
