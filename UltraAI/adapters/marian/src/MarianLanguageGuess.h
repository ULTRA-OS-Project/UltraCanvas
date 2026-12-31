// UltraAI/adapters/marian/src/MarianLanguageGuess.h
// Which language a chat message is written in, from its letters and words
// alone. Knows the languages there are models for and 14 more, so that a
// Slovak message is not taken for a Czech one.
// Version: 0.3.0 - Japanese and Chinese
// Version: 0.2.0 - 41 languages
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace UltraAI::Marian {

struct LanguageScore {
    std::string language;
    double score = 0.0;             // a log probability, so only differences say anything
};

// Every language it knows, the likeliest first. Empty when there is no word
// to go by (an emoji, a number, a link, "haha") or it is in another script.
std::vector<LanguageScore> ScoreLanguages(std::string_view text);

// The language, or nothing when two are about as likely. `sameWriter`: other
// messages of the same person. They decide when `text` alone does not and
// does not speak against it.
std::string GuessLanguage(std::string_view text, const std::vector<std::string>& sameWriter = {});

} // namespace UltraAI::Marian
