// core/SpellCheckSpacing.cpp
// The space in the wrong place: a letter too early or too late, inside a word, or missing
// Version: 1.0.1 - the word lists are longer; the repairs go by the same 3000 words as before
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "SpellCheckSpacing.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>

namespace UltraCanvas {
namespace SpellCheckSpacing {

namespace {

// The thresholds were set with text of the FineWeb collections the word lists
// were not counted in, 100 000 to 400 000 words for each of 27 languages, and
// with real slips from corrections on GitHub. With them eight to nine in ten
// misplaced spaces are repaired, three in four words that a space parts, and
// one in five spaces that are missing; about ten places in 100 000 words of
// web text are changed, most of them slips themselves.
constexpr double kMoved = 3.0;            // what a repair has to be likelier by: 1000 times
constexpr double kMovedUncommon = 1.0;    // more, when a word it leaves is not a common one
constexpr double kMovedRealWords = 0.75;  // more, when both were words as typed: "int he"
constexpr double kDoubled = 1.0;          // more, when it takes a letter from a pair: "thiss word"
constexpr double kJoined = 3.0;
constexpr double kParted = 2.0;
constexpr double kNeighbour = 1.5;        // more, with a common word a slip away: "forhead", "for head"
constexpr double kPartedOneLetter = 0.25; // more, for "alot"
constexpr double kPartedName = 2.0;       // more, for "Toby"
constexpr double kSuggested = 1.0;        // enough for the menu
constexpr double kMargin = 1.0;           // the likeliest is this far ahead of the next

constexpr int kListedWords = 3000;        // of the list; the measured weights are for as many
constexpr double kWholeScale = 9.0;       // the frequencies are in words per thousand million

using Letters = std::vector<uint32_t>;

Letters ToLetters(const std::string& word) {
    Letters letters;
    size_t byteCount = 1;
    for (size_t at = 0; at < word.size(); at += byteCount) {
        letters.push_back(SpellCheckText::DecodeCodepoint(word, at, byteCount));
    }
    return letters;
}

std::string ToText(const Letters& letters) {
    std::string text;
    for (const uint32_t cp : letters) SpellCheckText::AppendCodepoint(text, cp);
    return text;
}

Letters Part(const Letters& letters, size_t from, size_t to) {
    return Letters(letters.begin() + static_cast<std::ptrdiff_t>(from), letters.begin() + static_cast<std::ptrdiff_t>(to));
}

Letters Join(Letters first, const Letters& second) {
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

bool IsApostrophe(uint32_t cp) { return cp == '\'' || cp == 0x2019; }

// A letter of an alphabet that writes one after the other with spaces between
// the words. A combining mark is none: it goes where its letter goes.
bool IsLetter(uint32_t cp) {
    if (cp < 0x80) return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z');
    return (cp >= 0xC0 && cp <= 0x024F && cp != 0xD7 && cp != 0xF7) ||
           (cp >= 0x0370 && cp <= 0x0482 && cp != 0x037E && cp != 0x0387) || (cp >= 0x048A && cp <= 0x0587) ||
           (cp >= 0x05D0 && cp <= 0x05EA) || (cp >= 0x0620 && cp <= 0x064A) || (cp >= 0x0671 && cp <= 0x06D3) ||
           (cp >= 0x10A0 && cp <= 0x10FF) || (cp >= 0x1E00 && cp <= 0x1FFF);
}

bool IsCapital(uint32_t cp) { return SpellCheckText::LowerCodepoint(cp) != cp; }

bool HasOnlyLetters(const Letters& word) {
    if (word.empty()) return false;
    for (const uint32_t cp : word) {
        if (!IsLetter(cp) && !IsApostrophe(cp)) return false;
    }
    return true;
}

// Written as a word is: "more", "More", "don't" - not "moRe" or "'more".
bool LooksLikeWord(const Letters& word) {
    if (word.empty() || !IsLetter(word.front()) || !IsLetter(word.back())) return false;
    for (size_t i = 1; i < word.size(); ++i) {
        if (!IsLetter(word[i]) && !IsApostrophe(word[i])) return false;
        if (IsCapital(word[i])) return false;
    }
    return true;
}

// How common the word of that rank is, as the logarithm of how often it stands
// in a thousand million words. The same curve for every language, within 0.2.
double FrequencyOfRank(int rank) {
    const double magnitude = std::log10(static_cast<double>(rank));
    if (magnitude < 1.0) return 7.7 - 0.75 * magnitude;
    if (magnitude < 2.0) return 6.95 - 1.05 * (magnitude - 1.0);
    return 5.9 - 0.9 * (magnitude - 2.0) - (magnitude > 3.0 ? 0.1 * (magnitude - 3.0) : 0.0);
}

class Weigher {
public:
    Weigher(const std::string& languageCode, const IsWord& isWordFunction)
        : common(CommonWords::ForLanguage(languageCode)), isWord(isWordFunction),
          rarestListed(FrequencyOfRank(kListedWords)) {
        if (languageCode.compare(0, 2, "en") != 0) english = &CommonWords::ForLanguage("en");
    }

    const CommonWords& Common() const { return common; }
    static int RankIn(const CommonWords& words, const Letters& word) {
        const int rank = words.GetRank(Key(word));
        return rank <= kListedWords ? rank : 0;
    }
    static std::string Key(const Letters& word) {
        std::string key;
        for (const uint32_t cp : word) {
            SpellCheckText::AppendCodepoint(key, IsApostrophe(cp) ? '\'' : SpellCheckText::LowerCodepoint(cp));
        }
        return key;
    }
    int Rank(const Letters& word) const { return RankIn(common, word); }
    // "such as" in a Spanish text is not "suc has".
    bool IsEnglish(const Letters& word) const { return english && RankIn(*english, word) != 0; }
    bool IsOneLetterWord(const Letters& word) const { return word.size() == 1 && common.IsOneLetterWord(Key(word)); }
    // A single letter was typed on purpose: "T cells".
    bool IsKnown(const Letters& word) const { return word.size() == 1 || isWord(ToText(word)); }

    // What a repair may leave.
    bool IsGood(const Letters& word) const {
        if (!LooksLikeWord(word)) return false;
        return word.size() == 1 ? IsOneLetterWord(word) : isWord(ToText(word));
    }
    // An unlisted word is given the benefit of the doubt where it was typed,
    // and not where it would be put.
    double Typed(const Letters& word, bool isKnown) const {
        constexpr double kUnknown = 1.5;
        const int rank = Rank(word);
        return rank ? FrequencyOfRank(rank) : isKnown ? rarestListed : kUnknown;
    }
    double Repaired(const Letters& word) const {
        const int rank = Rank(word);
        return rank ? FrequencyOfRank(rank) : rarestListed - 0.5;
    }

private:
    const CommonWords& common;
    const CommonWords* english = nullptr;
    const IsWord& isWord;
    double rarestListed;
};

std::vector<std::string> SplitAtSpaces(const char* text) {
    std::vector<std::string> words;
    for (const char* at = text; *at;) {
        const char* end = std::strchr(at, ' ');
        if (!end) end = at + std::strlen(at);
        if (end > at) words.emplace_back(at, end);
        at = *end ? end + 1 : end;
    }
    return words;
}

} // namespace

// ===================================================================
// COMMON WORDS
// ===================================================================

CommonWords::CommonWords(const CommonWordList* list) {
    if (!list) return;
    oneLetterWords = SplitAtSpaces(list->oneLetterWords);
    int rank = 0;
    for (const char* words : { list->words, list->moreWords }) {
        for (std::string& word : SplitAtSpaces(words)) ranks.emplace(std::move(word), ++rank);
    }
}

const CommonWords& CommonWords::ForLanguage(const std::string& languageCode) {
    static const CommonWords none;
    static std::mutex mutex;
    static std::vector<std::unique_ptr<CommonWords>> loaded(commonWordListCount);   // each when it is first asked for

    std::string language = languageCode.substr(0, languageCode.find_first_of("-_"));
    for (char& c : language) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
    if (language == "no" || language == "nn") language = "nb";
    for (size_t i = 0; i < commonWordListCount; ++i) {
        if (language != commonWordLists[i].language) continue;
        std::lock_guard<std::mutex> lock(mutex);
        if (!loaded[i]) loaded[i] = std::make_unique<CommonWords>(&commonWordLists[i]);
        return *loaded[i];
    }
    return none;
}

int CommonWords::GetRank(const std::string& word) const {
    const auto found = ranks.find(word);
    return found == ranks.end() ? 0 : found->second;
}

bool CommonWords::IsOneLetterWord(const std::string& letter) const {
    return std::find(oneLetterWords.begin(), oneLetterWords.end(), letter) != oneLetterWords.end();
}

bool CommonWords::HasNeighbour(const std::string& word, const std::string& first, const std::string& second) const {
    const Letters typed = ToLetters(word);
    for (const auto& [listed, rank] : ranks) {
        if (listed.size() + 4 < word.size() || listed.size() > word.size() + 4) continue;   // bytes: a letter has four at most
        if (rank > kListedWords || listed == first || listed == second) continue;
        const Letters other = ToLetters(listed);
        const size_t shorter = std::min(typed.size(), other.size());
        size_t before = 0;
        while (before < shorter && typed[before] == other[before]) ++before;
        size_t behind = 0;
        while (behind < shorter - before && typed[typed.size() - 1 - behind] == other[other.size() - 1 - behind]) ++behind;
        const size_t typedLeft = typed.size() - before - behind, otherLeft = other.size() - before - behind;
        if (typedLeft <= 1 && otherLeft <= 1) return true;
        if (typedLeft == 2 && otherLeft == 2 && typed[before] == other[before + 1] && typed[before + 1] == other[before]) return true;
    }
    return false;
}

// ===================================================================
// THE REPAIRS
// ===================================================================

std::vector<Repair> RepairPair(const std::string& first, const std::string& second,
                               const std::string& languageCode, const IsWord& isWord, Certainty certainty) {
    const Letters a = ToLetters(first), b = ToLetters(second);
    if (!HasOnlyLetters(a) || !HasOnlyLetters(b) || a.size() + b.size() < 3) return {};
    const Weigher weigher(languageCode, isWord);
    if (weigher.IsEnglish(a) && weigher.IsEnglish(b)) return {};

    const bool knownA = weigher.IsKnown(a), knownB = weigher.IsKnown(b);
    const double typed = weigher.Typed(a, knownA) + weigher.Typed(b, knownB);
    const bool isListed = weigher.Rank(a) != 0 || weigher.Rank(b) != 0;
    const bool isSuggesting = certainty == Certainty::Suggest;
    // After a word that is one, half a word may be all there is so far, or a
    // slip of its own: "a mor" is not "am or" when "eintelligent" may follow.
    const auto isElseMeant = [&](const Letters& x, const Letters& y, double score, double needed) {
        return knownA && !knownB && score < needed + kNeighbour &&
               weigher.Common().HasNeighbour(Weigher::Key(b), Weigher::Key(x), Weigher::Key(y));
    };

    // ----- The space a letter further -----
    std::vector<Repair> repairs;
    bool hasCommonMove = false, hasOtherMove = false;
    const auto move = [&](const Letters& x, const Letters& y) {
        if (!weigher.IsGood(x) || !weigher.IsGood(y)) return;
        const bool bothCommon = weigher.Rank(x) != 0 && weigher.Rank(y) != 0;
        const double score = weigher.Repaired(x) + weigher.Repaired(y) - typed;
        bool isLikely = true;   // of two that are no words, words are made: that says enough
        if (knownA && knownB) {
            isLikely = bothCommon && score >= kMoved + kMovedRealWords;
        } else if (knownA || knownB) {
            const bool isDoubled = !knownA && x.size() < a.size() && x.size() > 1 && x.back() == a.back();
            const double needed = kMoved + (bothCommon ? 0.0 : kMovedUncommon) + (isDoubled ? kDoubled : 0.0);
            isLikely = score >= needed && !(a.size() == 1 && isElseMeant(x, y, score, needed));
        } else if (isListed) {
            isLikely = score >= kMoved;
        }
        if (!isLikely && !(isSuggesting && bothCommon && score >= kSuggested)) return;
        (bothCommon ? hasCommonMove : hasOtherMove) = true;
        repairs.push_back({ToText(x) + " " + ToText(y), score});
    };
    if (a.size() + b.size() > 3) {
        if (b.size() > 1 && IsLetter(b.front())) move(Join(a, Part(b, 0, 1)), Part(b, 1, b.size()));
        if (a.size() > 1 && IsLetter(a.back())) move(Part(a, 0, a.size() - 1), Join(Part(a, a.size() - 1, a.size()), b));
    }

    // ----- No space at all -----
    // A single letter that is no word is the piece of one; but an "s" is more
    // likely to have lost its apostrophe: "it s".
    const bool isPieceA = !knownA || (a.size() == 1 && !weigher.IsOneLetterWord(a));
    const bool isPieceB = !knownB || (b.size() == 1 && !weigher.IsOneLetterWord(b));
    const bool isLostS = b.size() == 1 && SpellCheckText::LowerCodepoint(b.front()) == 's';
    const Letters joined = Join(a, b);
    if ((isPieceA || isPieceB) && !isLostS && weigher.IsGood(joined)) {
        const double score = weigher.Repaired(joined) + kWholeScale - typed;
        const bool isCommon = weigher.Rank(joined) != 0;
        // German and its relatives make a word of any two: "Parity check".
        const bool onlyPieces = isPieceA && isPieceB && !(a.size() > 1 && weigher.Rank(a)) && !(b.size() > 1 && weigher.Rank(b));
        const bool isLikely = isCommon ? score >= kJoined && !isElseMeant(joined, joined, score, kJoined)
                                       : onlyPieces && !hasCommonMove;
        if (isLikely || (isSuggesting && isCommon && score >= kSuggested)) {
            // Either could be meant, and nothing says which.
            if (!isCommon && hasOtherMove && !isSuggesting) return {};
            repairs.push_back({ToText(joined), score});
        }
    }

    std::stable_sort(repairs.begin(), repairs.end(), [](const Repair& x, const Repair& y) { return x.score > y.score; });
    if (!isSuggesting && repairs.size() > 1) {
        if (repairs[0].score - repairs[1].score < kMargin) return {};
        repairs.resize(1);
    }
    return repairs;
}

std::string PartWord(const std::string& word, const std::string& languageCode, const IsWord& isWord,
                     Certainty certainty) {
    const Letters letters = ToLetters(word);
    // Three letters are an abbreviation as often as not: "isa".
    if (letters.size() < (certainty == Certainty::Suggest ? 3u : 4u) || !LooksLikeWord(letters)) return std::string();
    const Weigher weigher(languageCode, isWord);
    if (weigher.Common().IsEmpty() || weigher.IsEnglish(letters) || isWord(word)) return std::string();

    const double typed = weigher.Typed(letters, false) + kWholeScale;
    double best = -kWholeScale, next = best;
    size_t bestAt = 0;
    for (size_t at = 1; at < letters.size(); ++at) {
        if (!IsLetter(letters[at - 1]) || !IsLetter(letters[at])) continue;
        const Letters first = Part(letters, 0, at), second = Part(letters, at, letters.size());
        // Any word has two shorter ones in it: only common ones count.
        if (weigher.Rank(first) == 0 || weigher.Rank(second) == 0) continue;
        if (!weigher.IsGood(first) || !weigher.IsGood(second)) continue;
        const double score = weigher.Repaired(first) + weigher.Repaired(second) - typed;
        if (score > best) { next = best; best = score; bestAt = at; }
        else next = std::max(next, score);
    }
    if (bestAt == 0) return std::string();

    const Letters first = Part(letters, 0, bestAt), second = Part(letters, bestAt, letters.size());
    const std::string parted = ToText(first) + " " + ToText(second);
    if (certainty == Certainty::Suggest) return best >= kSuggested ? parted : std::string();
    if (best - next < kMargin) return std::string();
    const double needed = kParted + (IsCapital(letters.front()) ? kPartedName : 0.0) +
                          (first.size() == 1 || second.size() == 1 ? kPartedOneLetter : 0.0);
    if (best < needed) return std::string();
    if (best < needed + kNeighbour &&
        weigher.Common().HasNeighbour(Weigher::Key(letters), Weigher::Key(first), Weigher::Key(second))) return std::string();
    return parted;
}

} // namespace SpellCheckSpacing
} // namespace UltraCanvas
