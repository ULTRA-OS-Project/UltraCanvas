// include/SpellCheckSpacing.h
// The space in the wrong place: "mor eintelligent", "t he", "ofthe" - what the spell checker proposes
// Version: 1.0.1 - the lists of common words have 5000 words, in two parts
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#pragma once

// Internal to the spell checker, as ISpellCheckBackend.h is: applications use
// UltraCanvasSpellChecker, which corrects these slips as the user types and
// offers them in the suggestion menu.
//
// Three slips of the thumb:
//   the space a letter too early or too late   "mor eintelligent", "tot he"
//   a space inside a word                      "t he", "recei ve"
//   no space between two words                 "ofthe"
//
// The dictionary alone cannot tell them from words it does not know:
// "Walloons and" would become "Walloon sand". So what was typed and what would
// stand there are weighed by how common their words are. Where a language has
// no list, only the clearest case is repaired: both halves are no words, and
// moving the space, or taking it out, makes words of them.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace UltraCanvas {

namespace SpellCheckText {
    // Defined in UltraCanvasSpellChecker.cpp.
    uint32_t DecodeCodepoint(const std::string& text, size_t at, size_t& byteCount);
    void AppendCodepoint(std::string& out, uint32_t codepoint);
    uint32_t LowerCodepoint(uint32_t codepoint);
}

namespace SpellCheckSpacing {

// ===== THE COMMON WORDS OF A LANGUAGE =====
struct CommonWordList {
    const char* language;         // "de"
    const char* oneLetterWords;   // "a i": no other letter is a word by itself
    const char* words;            // the 3000 most common, lower case, the most common first, a space between them
    const char* moreWords;        // the 2000 after them
};
extern const CommonWordList commonWordLists[];   // SpellCheckCommonWords.cpp, generated
extern const size_t commonWordListCount;

class CommonWords {
public:
    explicit CommonWords(const CommonWordList* list = nullptr);
    // The list for "de", "de-AT" or "pt_BR"; an empty one when there is none.
    static const CommonWords& ForLanguage(const std::string& languageCode);

    bool IsEmpty() const { return ranks.empty(); }
    // 1 for the most common word, 0 for one that is not in the list. Lower case.
    int GetRank(const std::string& word) const;
    bool IsOneLetterWord(const std::string& letter) const;
    // Whether a common word, neither `first` nor `second`, is one slip away
    // from `word`: a letter wrong, missing or too many, or two swapped.
    bool HasNeighbour(const std::string& word, const std::string& first, const std::string& second) const;

private:
    std::unordered_map<std::string, int> ranks;
    std::vector<std::string> oneLetterWords;
};

// ===== THE REPAIRS =====
struct Repair {
    std::string text;      // "more intelligent", "the", "of the"
    double score = 0.0;    // how much likelier than what was typed: 1 is ten times
};

// Whether the dictionary, or the user, has the word.
using IsWord = std::function<bool(const std::string&)>;

enum class Certainty {
    Correct,   // sure enough to replace what was typed without asking
    Suggest    // worth a line in the suggestion menu
};

// What the two words `first` and `second`, one space between them, were meant
// to be. The likeliest first. With Certainty::Correct there is one, or none
// when two are about as likely.
std::vector<Repair> RepairPair(const std::string& first, const std::string& second,
                               const std::string& languageCode, const IsWord& isWord, Certainty certainty);

// The two words `word` was meant to be: both of them common ones. Empty when
// it is a word itself or, with Certainty::Correct, a common word is as close.
std::string PartWord(const std::string& word, const std::string& languageCode, const IsWord& isWord, Certainty certainty);

} // namespace SpellCheckSpacing
} // namespace UltraCanvas
