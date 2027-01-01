// UltraAI/adapters/marian/src/MarianMessageText.h
// Cuts a chat message into what the models can translate - one sentence each -
// and what must come through as it was written: line breaks, links, mentions,
// emoji.
// Version: 0.2.0 - WriteWideMarks
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace UltraAI::Marian {

struct MessagePart {
    std::string text;
    bool translate = false;         // false: goes into the result unchanged
};

// The sentences of `text` and what lies between them. Put together again the
// parts are `text`, byte for byte. `language` ("de", "fr") says which
// abbreviations end in a full stop that ends no sentence.
std::vector<MessagePart> SplitSentences(std::string_view text, const std::string& language);

// The stretches of `text` that are never translated: links, e-mail addresses,
// @mentions, #hashtags, `code` and emoji. Again the parts add up to `text`.
std::vector<MessagePart> SplitProtected(std::string_view text);

// Whether there is a letter to translate at all.
bool HasLetters(std::string_view text);

// One sentence through `translate`, its protected stretches kept. Those at
// either end never reach the model. One in the middle is shown to it, for the
// sentence's sake; when the translation does not repeat it exactly, the text
// on either side of it is translated by itself instead.
std::string TranslateAroundProtected(
    const std::string& sentence,
    const std::function<std::string(const std::string&)>& translate);

// `text` in Japanese or Chinese with its own marks beside its characters: the
// models write "?" and "," for "？" and "，" (Japanese has "、").
std::string WriteWideMarks(std::string_view text, bool japanese);

} // namespace UltraAI::Marian
