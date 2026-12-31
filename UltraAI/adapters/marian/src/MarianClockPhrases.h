// UltraAI/adapters/marian/src/MarianClockPhrases.h
// Clock times in digits, for the languages whose ways of saying them fit in a
// table: "half acht" is 7:30, "v půl osmé" too, "साढ़े सात बजे" too. German,
// English, French, Portuguese, Russian and Spanish have rules of their own in
// MarianClockTimes.cpp, which asks this for the others.
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include <string>
#include <string_view>

namespace UltraAI::Marian {

// `text` without links and the like (WriteClockTimes sees to that), as it is
// for a language that is not in the table.
std::string WriteClockPhrases(std::string_view text, const std::string& language);

} // namespace UltraAI::Marian
