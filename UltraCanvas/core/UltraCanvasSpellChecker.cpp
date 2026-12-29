// core/UltraCanvasSpellChecker.cpp
// Implementation of the cross-platform spell checking service
// Version: 1.10.0 - the same letters in another order are one slip ("fliter": "filter", "dymanic":
//                  "dynamic"); between two as close the far more common word is meant ("wierd":
//                  "weird")
// Version: 1.9.1 - a new text's words are not judged by the check of the text it replaced; the
//                  neighbours of a misspelled word are found without counting through the text
// Version: 1.9.0 - a space in the wrong place (SpellCheckSpacing.h): two words corrected together,
//                  one parted, both offered in the menu
// Version: 1.8.0 - a hyphenated word keeps its other half: "cross-platfrom" is offered "cross-platform"
// Version: 1.7.0 - suggestions come closest first (SortByCloseness), a capitalised word's from its
//                  lower-case spelling too; the user's replacement list (SetReplacement), its file
//                  beside the user dictionary
// Version: 1.6.0 - words are corrected once they are typed (QueueAutoCorrection), the
//                  suggestion shortcut; punctuation outside ASCII - curly quotes, dashes,
//                  the ellipsis - no longer counts as part of the word next to it
// Version: 1.5.0 - the dictionary generation (RaiseDictionaryGeneration)
// Version: 1.4.0 - the suggestion menu's labels go through Tr
// Version: 1.3.0 - DetectPreferredLanguage asks the desktop (UltraCanvasSystemLanguage.h), not the POSIX variables alone
// Version: 1.2.0 - automatic language detection: DetectLanguage, and the worker
//                  suggests another dictionary when a check flags most words
// Version: 1.1.1 - the user dictionary lives in the framework's data folder rule
//                  (UltraCanvasDataFolder.h): Application Support on macOS, with the
//                  folder an earlier version left in ~/.local/share moved there once
// Version: 1.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasSpellCheckDialogs.h"
#include "SpellCheckSpacing.h"
#include "UltraCanvasSystemLanguage.h"
#include "UltraCanvasDebug.h"

#include <fstream>
#include <iterator>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include "UltraCanvasDataFolder.h"   // UltraCanvasDataFolderRoot / AdoptLegacyDataFolder
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

namespace UltraCanvas {

// ===================================================================
// TEXT UTILITIES
// ===================================================================
namespace SpellCheckText {

// The codepoint starting at byte `at` and how many bytes it takes. A byte that
// starts no valid sequence is one codepoint of its own.
uint32_t DecodeCodepoint(const std::string& text, size_t at, size_t& byteCount) {
    const unsigned char lead = static_cast<unsigned char>(text[at]);
    byteCount = 1;
    size_t length = 1;
    uint32_t codepoint = lead;
    if (lead >= 0xF0 && lead < 0xF8) { length = 4; codepoint = lead & 0x07; }
    else if (lead >= 0xE0 && lead < 0xF0) { length = 3; codepoint = lead & 0x0F; }
    else if (lead >= 0xC0 && lead < 0xE0) { length = 2; codepoint = lead & 0x1F; }
    if (length == 1 || at + length > text.size()) return lead;
    for (size_t i = 1; i < length; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[at + i]);
        if ((c & 0xC0) != 0x80) return lead;
        codepoint = (codepoint << 6) | (c & 0x3F);
    }
    byteCount = length;
    return codepoint;
}

// The start of the codepoint that ends at byte `end` (> 0).
static size_t PreviousCodepoint(const std::string& text, size_t end) {
    size_t at = end - 1;
    while (at > 0 && end - at < 4 && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80) --at;
    return at;
}

void AppendCodepoint(std::string& out, uint32_t codepoint) {
    if (codepoint < 0x80) {
        out += static_cast<char>(codepoint);
    } else if (codepoint < 0x800) {
        out += static_cast<char>(0xC0 | (codepoint >> 6));
        out += static_cast<char>(0x80 | (codepoint & 0x3F));
    } else if (codepoint < 0x10000) {
        out += static_cast<char>(0xE0 | (codepoint >> 12));
        out += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (codepoint & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (codepoint >> 18));
        out += static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (codepoint & 0x3F));
    }
}

// ASCII letters and digits are word content, and outside ASCII everything is
// that is not punctuation, a symbol or a space: that keeps accented Latin,
// Greek and Cyrillic words whole without a full Unicode table, and a word in
// curly quotes or next to a dash is still the word alone.
static bool IsWordCodepoint(uint32_t cp) {
    if (cp < 0x80) return std::isalnum(static_cast<int>(cp)) != 0;
    if (cp < 0xC0) return cp == 0xAA || cp == 0xB5 || cp == 0xBA;
    if (cp == 0xD7 || cp == 0xF7) return false;                           // multiplication, division
    if (cp < 0x2000) {
        switch (cp) {
            case 0x037E: case 0x0387:                                     // Greek
            case 0x05BE: case 0x05C0: case 0x05C3:                        // Hebrew
            case 0x060C: case 0x061B: case 0x061F: case 0x06D4:           // Arabic
            case 0x0964: case 0x0965:                                     // Devanagari
                return false;
            default:
                return true;
        }
    }
    if (cp <= 0x206F) return cp == 0x200C || cp == 0x200D;                // spaces, quotes, dashes
    if (cp >= 0x20A0 && cp <= 0x20CF) return false;                       // currency signs
    if (cp == 0x2120 || cp == 0x2122) return false;                       // service mark, trade mark
    if (cp >= 0x2190 && cp <= 0x2BFF) return false;                       // arrows, operators, symbols
    if (cp >= 0x2E00 && cp <= 0x2E7F) return false;                       // more punctuation
    if (cp >= 0x3000 && cp <= 0x303F) return cp >= 0x3005 && cp <= 0x3007;  // CJK punctuation
    if (cp >= 0xFE00 && cp <= 0xFE0F) return false;                       // variation selectors
    if (cp == 0xFEFF || cp == 0xFFFC || cp == 0xFFFD) return false;
    if ((cp >= 0xFF01 && cp <= 0xFF0F) || (cp >= 0xFF1A && cp <= 0xFF20) ||
        (cp >= 0xFF3B && cp <= 0xFF40) || (cp >= 0xFF5B && cp <= 0xFF65)) return false;
    if (cp >= 0x1F000 && cp <= 0x1FAFF) return false;                     // emoji
    return true;
}

// Apostrophes and hyphens only count as word content when letters sit on both
// sides: "don't" and "well-known" stay whole, but "'quoted'" loses its quotes.
static bool IsInnerJoiner(uint32_t cp) {
    switch (cp) {
        case '\'': case '-': case '_': case '.': case '@':
        case 0x00AD: case 0x00B7:                          // soft hyphen, middle dot
        case 0x2010: case 0x2011: case 0x2019: case 0x2027:  // hyphens, curly apostrophe, hyphenation point
            return true;
        default:
            return false;
    }
}

static bool IsApostrophe(uint32_t cp) { return cp == '\'' || cp == 0x2019; }

static bool IsSpaceCodepoint(uint32_t cp) {
    return cp == ' ' || (cp >= '\t' && cp <= '\r') || cp == 0xA0 || (cp >= 0x2000 && cp <= 0x200B) ||
           cp == 0x2028 || cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000;
}

// Lower case of the alphabets a spelling dictionary is likely to be for:
// Latin, Greek and Cyrillic.
uint32_t LowerCodepoint(uint32_t cp) {
    if (cp < 0x80) return static_cast<uint32_t>(std::tolower(static_cast<int>(cp)));
    if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) return cp + 0x20;
    if (cp == 0x0130) return 'i';
    if (cp == 0x0178) return 0xFF;
    if ((cp >= 0x0100 && cp <= 0x0137) || (cp >= 0x014A && cp <= 0x0177)) return cp | 1u;
    if ((cp >= 0x0139 && cp <= 0x0148) || (cp >= 0x0179 && cp <= 0x017E)) return (cp & 1u) ? cp + 1 : cp;
    if (cp == 0x0218 || cp == 0x021A) return cp + 1;       // Romanian
    if (cp >= 0x0391 && cp <= 0x03A9) return cp + 0x20;    // Greek
    if (cp == 0x0386) return 0x03AC;
    if (cp >= 0x0388 && cp <= 0x038A) return cp + 0x25;
    if (cp == 0x038C) return 0x03CC;
    if (cp == 0x038E || cp == 0x038F) return cp + 0x3F;
    if (cp >= 0x0410 && cp <= 0x042F) return cp + 0x20;    // Cyrillic
    if (cp >= 0x0400 && cp <= 0x040F) return cp + 0x50;
    if (cp == 0x0490) return 0x0491;
    return cp;
}

static uint32_t UpperCodepoint(uint32_t cp) {
    if (cp < 0x80) return static_cast<uint32_t>(std::toupper(static_cast<int>(cp)));
    // Every pair above is less than 0x51 apart, the capital first.
    for (uint32_t capital = cp > 0x50 ? cp - 0x50 : 0; capital < cp; ++capital) {
        if (LowerCodepoint(capital) == cp) return capital;
    }
    return cp == 0xFF ? 0x0178 : cp;
}

// The letter without its accent, for a lower-case Latin, Greek or Cyrillic one.
static uint32_t BaseLetter(uint32_t cp) {
    struct Range { uint32_t first, last; char base; };
    static const Range ranges[] = {
        {0xE0, 0xE5, 'a'}, {0xE7, 0xE7, 'c'}, {0xE8, 0xEB, 'e'}, {0xEC, 0xEF, 'i'}, {0xF1, 0xF1, 'n'},
        {0xF2, 0xF6, 'o'}, {0xF8, 0xF8, 'o'}, {0xF9, 0xFC, 'u'}, {0xFD, 0xFD, 'y'}, {0xFF, 0xFF, 'y'},
        {0x0101, 0x0105, 'a'}, {0x0107, 0x010D, 'c'}, {0x010F, 0x0111, 'd'}, {0x0113, 0x011B, 'e'},
        {0x011D, 0x0123, 'g'}, {0x0125, 0x0127, 'h'}, {0x0129, 0x0131, 'i'}, {0x0135, 0x0135, 'j'},
        {0x0137, 0x0137, 'k'}, {0x013A, 0x0142, 'l'}, {0x0144, 0x0148, 'n'}, {0x014D, 0x0151, 'o'},
        {0x0155, 0x0159, 'r'}, {0x015B, 0x0161, 's'}, {0x0163, 0x0167, 't'}, {0x0169, 0x0173, 'u'},
        {0x0175, 0x0175, 'w'}, {0x0177, 0x0177, 'y'}, {0x017A, 0x017E, 'z'}, {0x0219, 0x0219, 's'},
        {0x021B, 0x021B, 't'},
    };
    for (const Range& range : ranges) {
        if (cp >= range.first && cp <= range.last) return static_cast<uint32_t>(range.base);
    }
    switch (cp) {
        case 0x03AC: return 0x03B1;                 // Greek with tonos
        case 0x03AD: return 0x03B5;
        case 0x03AE: return 0x03B7;
        case 0x03AF: case 0x03CA: case 0x0390: return 0x03B9;
        case 0x03CC: return 0x03BF;
        case 0x03CD: case 0x03CB: case 0x03B0: return 0x03C5;
        case 0x03CE: return 0x03C9;
        case 0x0451: return 0x0435;                 // Cyrillic io, written ie as often as not
        default: return cp;
    }
}

// Whether `first` and `second` stand for `letter` where a keyboard has none:
// "fuer", "heissen", "coeur".
static bool IsSpelledOut(uint32_t letter, uint32_t first, uint32_t second) {
    switch (letter) {
        case 0xE4: case 0xE6: return first == 'a' && second == 'e';
        case 0xF6: case 0x0153: return first == 'o' && second == 'e';
        case 0xFC: return first == 'u' && second == 'e';
        case 0xDF: return first == 's' && second == 's';
        default: return false;
    }
}

static std::vector<uint32_t> Codepoints(const std::string& text) {
    std::vector<uint32_t> out;
    out.reserve(text.size());
    for (size_t at = 0; at < text.size();) {
        size_t byteCount = 1;
        out.push_back(DecodeCodepoint(text, at, byteCount));
        at += byteCount;
    }
    return out;
}

size_t CountCodepoints(const std::string& text) {
    size_t count = 0;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

size_t ByteOffsetToCharIndex(const std::string& text, size_t byteOffset) {
    size_t limit = std::min(byteOffset, text.size());
    size_t index = 0;
    for (size_t i = 0; i < limit; ++i) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if ((c & 0xC0) != 0x80) ++index;
    }
    return index;
}

size_t CharIndexToByteOffset(const std::string& text, size_t charIndex) {
    size_t index = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if ((c & 0xC0) != 0x80) {
            if (index == charIndex) return i;
            ++index;
        }
    }
    return text.size();
}

bool ContainsDigit(const std::string& word) {
    for (unsigned char c : word) {
        if (std::isdigit(c)) return true;
    }
    return false;
}

bool IsAllUpperCase(const std::string& word) {
    bool sawLetter = false;
    for (unsigned char c : word) {
        if (c >= 0x80) return false;           // Non-ASCII: do not guess
        if (std::isalpha(c)) {
            sawLetter = true;
            if (std::islower(c)) return false;
        }
    }
    return sawLetter;
}

bool IsMixedCase(const std::string& word) {
    // True for camelCase / PascalCase style identifiers: an upper-case letter
    // appearing after the first character. A normally capitalised word such as
    // "Berlin" is NOT mixed case and stays checkable.
    bool sawUpperAfterFirst = false;
    bool sawLower = false;
    for (size_t i = 0; i < word.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(word[i]);
        if (c >= 0x80) continue;
        if (std::islower(c)) sawLower = true;
        if (i > 0 && std::isupper(c)) sawUpperAfterFirst = true;
    }
    return sawUpperAfterFirst && sawLower;
}

bool LooksLikeUrlOrEmail(const std::string& word) {
    if (word.find('@') != std::string::npos) return true;
    if (word.find("://") != std::string::npos) return true;
    if (word.rfind("www.", 0) == 0) return true;
    // A dot with letters on both sides and no space: "example.com"
    size_t dot = word.find('.');
    if (dot != std::string::npos && dot > 0 && dot + 1 < word.size()) {
        if (std::isalpha(static_cast<unsigned char>(word[dot - 1])) &&
            std::isalpha(static_cast<unsigned char>(word[dot + 1]))) {
            return true;
        }
    }
    return false;
}

std::string ToLowerAscii(const std::string& word) {
    std::string out;
    out.reserve(word.size());
    for (unsigned char c : word) {
        out += (c < 0x80) ? static_cast<char>(std::tolower(c)) : static_cast<char>(c);
    }
    return out;
}

std::vector<WordSpan> TokenizeWords(const std::string& text) {
    std::vector<WordSpan> spans;
    spans.reserve(text.size() / 6 + 8);

    size_t i = 0;
    size_t charIndex = 0;
    int lineIndex = 0;
    int columnIndex = 0;

    auto advance = [&](size_t byteCount) {
        for (size_t k = 0; k < byteCount && i < text.size(); ++k, ++i) {
            unsigned char c = static_cast<unsigned char>(text[i]);
            if ((c & 0xC0) != 0x80) {
                ++charIndex;
                if (c == '\n') {
                    ++lineIndex;
                    columnIndex = 0;
                } else {
                    ++columnIndex;
                }
            }
        }
    };

    while (i < text.size()) {
        size_t byteCount = 1;
        if (!IsWordCodepoint(DecodeCodepoint(text, i, byteCount))) {
            advance(byteCount);
            continue;
        }

        WordSpan span;
        span.startByte = i;
        span.startChar = charIndex;
        span.lineIndex = lineIndex;
        span.columnIndex = columnIndex;

        size_t end = i;
        while (end < text.size()) {
            const uint32_t cur = DecodeCodepoint(text, end, byteCount);
            if (IsWordCodepoint(cur)) {
                end += byteCount;
                continue;
            }
            size_t nextBytes = 1;
            if (IsInnerJoiner(cur) && end + byteCount < text.size() &&
                IsWordCodepoint(DecodeCodepoint(text, end + byteCount, nextBytes))) {
                end += byteCount;
                continue;
            }
            break;
        }

        span.byteLength = end - i;
        span.text = text.substr(i, span.byteLength);
        span.charLength = CountCodepoints(span.text);
        spans.push_back(std::move(span));

        advance(end - i);
    }

    return spans;
}

// The edit is found as the span between the longest common prefix and the
// longest common suffix of the two texts - a typed character, a deletion, a
// paste or a replaced selection is always one such span. Errors before it
// stay, errors after it move by the size difference, and errors it touched go:
// their word may have changed. An error merely adjacent to the edit is kept
// unless the edit extended its word - a space typed after a misspelling keeps
// the mark, a letter does not.
bool RebaseErrors(std::vector<SpellError>& errors,
                  const std::string& before,
                  const std::string& after) {
    if (errors.empty() || before == after) return false;

    const size_t shorter = std::min(before.size(), after.size());
    size_t prefix = 0;
    while (prefix < shorter && before[prefix] == after[prefix]) ++prefix;
    size_t suffix = 0;
    while (suffix < shorter - prefix &&
           before[before.size() - 1 - suffix] == after[after.size() - 1 - suffix]) {
        ++suffix;
    }
    // Two characters may share their first or last bytes (the curly quotes
    // do); the edit is whole characters.
    auto isInsideCodepoint = [](const std::string& text, size_t at) {
        return at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80;
    };
    while (prefix > 0 && (isInsideCodepoint(before, prefix) || isInsideCodepoint(after, prefix))) --prefix;
    while (suffix > 0 && isInsideCodepoint(before, before.size() - suffix)) --suffix;
    const size_t beforeEditEnd = before.size() - suffix;
    const size_t afterEditEnd = after.size() - suffix;

    auto countSpan = [](const std::string& text, size_t from, size_t to,
                        long long& codepoints, long long& newlines) {
        codepoints = 0;
        newlines = 0;
        for (size_t i = from; i < to; ++i) {
            const unsigned char c = static_cast<unsigned char>(text[i]);
            if ((c & 0xC0) != 0x80) ++codepoints;
            if (c == '\n') ++newlines;
        }
    };
    long long removedCp = 0, removedLines = 0, insertedCp = 0, insertedLines = 0;
    countSpan(before, prefix, beforeEditEnd, removedCp, removedLines);
    countSpan(after, prefix, afterEditEnd, insertedCp, insertedLines);
    const long long byteDelta = static_cast<long long>(after.size()) -
                                static_cast<long long>(before.size());

    size_t byteCount = 1;
    const bool keepTouchingBefore =
        prefix >= after.size() || !IsWordCodepoint(DecodeCodepoint(after, prefix, byteCount));
    const bool keepTouchingAfter =
        afterEditEnd == 0 ||
        !IsWordCodepoint(DecodeCodepoint(after, PreviousCodepoint(after, afterEditEnd), byteCount));

    // An error after the edit but still on the line the edit ends on changes
    // column by however much the edit moved that line's tail - the same for
    // all of them, so it is worked out once rather than per error (a document
    // that is one long line would otherwise make this quadratic).
    const size_t editLineEndBefore = before.find('\n', beforeEditEnd);
    auto columnOf = [&countSpan](const std::string& text, size_t offset) {
        size_t lineStart = 0;
        if (offset > 0) {
            const size_t newline = text.rfind('\n', offset - 1);
            if (newline != std::string::npos) lineStart = newline + 1;
        }
        long long column = 0, ignored = 0;
        countSpan(text, lineStart, offset, column, ignored);
        return column;
    };
    const long long columnDelta = columnOf(after, afterEditEnd) - columnOf(before, beforeEditEnd);

    std::vector<SpellError> rebased;
    rebased.reserve(errors.size());
    for (SpellError& error : errors) {
        const size_t errorEnd = error.startByte + error.byteLength;
        if (errorEnd > before.size()) continue;   // does not describe `before` at all

        if (errorEnd < prefix || (errorEnd == prefix && keepTouchingBefore)) {
            rebased.push_back(std::move(error));
            continue;
        }
        if (error.startByte < beforeEditEnd ||
            (error.startByte == beforeEditEnd && !keepTouchingAfter)) {
            continue;   // inside the edit, or its word was extended by it
        }

        const bool onEditLine = editLineEndBefore == std::string::npos ||
                                error.startByte <= editLineEndBefore;

        error.startByte = static_cast<size_t>(static_cast<long long>(error.startByte) + byteDelta);
        error.startChar = static_cast<size_t>(static_cast<long long>(error.startChar) +
                                              insertedCp - removedCp);
        if (error.lineIndex >= 0) {
            error.lineIndex += static_cast<int>(insertedLines - removedLines);
        }
        if (onEditLine && error.columnIndex >= 0) {
            error.columnIndex = static_cast<int>(error.columnIndex + columnDelta);
        }
        rebased.push_back(std::move(error));
    }

    // Belt and braces: a mark is only ever drawn over the word it was raised for.
    rebased.erase(
        std::remove_if(rebased.begin(), rebased.end(),
                       [&after](const SpellError& error) {
                           return error.startByte + error.byteLength > after.size() ||
                                  after.compare(error.startByte, error.byteLength,
                                                error.word) != 0;
                       }),
        rebased.end());

    // Nor is it the half of a word that is no longer beside it.
    for (SpellError& error : rebased) {
        const size_t length = error.wordBefore.size(), end = error.startByte + error.byteLength;
        if (length > 0 && (error.startByte <= length ||
                           after.compare(error.startByte - length - 1, length + 1, error.wordBefore + " ") != 0))
            error.wordBefore.clear();
        if (!error.wordAfter.empty() &&
            after.compare(end, error.wordAfter.size() + 1, " " + error.wordAfter) != 0) error.wordAfter.clear();
    }

    const bool dropped = rebased.size() != errors.size();
    errors = std::move(rebased);
    return dropped;
}

bool RelocateError(SpellError& error, const std::string& before, const std::string& after) {
    std::vector<SpellError> moved{error};
    RebaseErrors(moved, before, after);
    if (moved.empty()) return false;
    // RebaseErrors has nothing to do for equal texts, so the word is checked here.
    const SpellError& found = moved.front();
    if (found.startByte + found.byteLength > after.size() ||
        after.compare(found.startByte, found.byteLength, found.word) != 0) return false;
    error = std::move(moved.front());
    return true;
}

const SpellError* FindErrorAtByteOffset(const std::vector<SpellError>& errors,
                                        size_t byteOffset) {
    for (const SpellError& error : errors) {
        if (error.ContainsByte(byteOffset)) return &error;
    }
    return nullptr;
}

const SpellError* FindErrorNearCaret(const std::vector<SpellError>& errors, size_t caretByte) {
    const SpellError* before = nullptr;
    for (const SpellError& error : errors) {
        if (error.startByte > caretByte) return before ? before : &error;
        before = &error;
        if (caretByte <= error.startByte + error.byteLength) return &error;
    }
    return before;
}

const SpellError* FindPreviousError(const std::vector<SpellError>& errors, size_t startByte) {
    const SpellError* previous = nullptr;
    for (const SpellError& error : errors) {
        if (error.startByte >= startByte) break;
        previous = &error;
    }
    if (previous) return previous;
    return errors.empty() ? nullptr : &errors.back();
}

// Punctuation that ends the word in front of it as soon as it is typed.
static bool IsClosingPunctuation(uint32_t cp) {
    switch (cp) {
        case ',': case ';': case '!': case '?': case ')': case ']': case '"':
        case 0x00AB: case 0x00BB:                    // guillemets, which close either way round
        case 0x201C: case 0x201D: case 0x2026:       // curly quotes, ellipsis
            return true;
        default:
            return false;
    }
}

// Characters of paths, addresses, markup and code: the word is part of
// something that is not prose.
static bool IsCodeCharacter(uint32_t cp) {
    switch (cp) {
        case '/': case '\\': case '@': case '#': case '$': case '%': case '^': case '&': case '*':
        case '_': case '=': case '+': case '<': case '>': case '{': case '}': case '|': case '~':
        case '`':
            return true;
        default:
            return cp >= '0' && cp <= '9';
    }
}

// The characters between two spaces that are still looked at as one word.
static constexpr size_t kLongestToken = 120;

// The character, line and column of a span whose bytes are known.
static void LocateSpan(const std::string& text, WordSpan& span) {
    span.startChar = ByteOffsetToCharIndex(text, span.startByte);
    span.charLength = CountCodepoints(span.text);
    span.lineIndex = static_cast<int>(
        std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(span.startByte), '\n'));
    const size_t newline = span.startByte == 0 ? std::string::npos : text.rfind('\n', span.startByte - 1);
    const size_t lineStart = newline == std::string::npos ? 0 : newline + 1;
    span.columnIndex = static_cast<int>(
        CountCodepoints(text.substr(lineStart, span.startByte - lineStart)));
}

// FindCompletedWord without the word's character, line and column: those are
// counted from the start of the text, too long a way to go for every word of it.
static bool FindCompletedWordBytes(const std::string& text, size_t caretByte, WordSpan& outWord) {
    if (caretByte == 0 || caretByte > text.size()) return false;

    size_t byteCount = 1;
    size_t end = caretByte;
    bool sawSpace = false;
    while (end > 0) {
        const size_t at = PreviousCodepoint(text, end);
        if (!IsSpaceCodepoint(DecodeCodepoint(text, at, byteCount))) break;
        sawSpace = true;
        end = at;
    }
    if (end == 0) return false;
    if (!sawSpace &&
        !IsClosingPunctuation(DecodeCodepoint(text, PreviousCodepoint(text, end), byteCount))) return false;

    // The punctuation behind the word: more than one is common ('word."').
    while (end > 0) {
        const size_t at = PreviousCodepoint(text, end);
        const uint32_t cp = DecodeCodepoint(text, at, byteCount);
        if (!IsClosingPunctuation(cp) && cp != '.' && cp != ':' && !IsApostrophe(cp)) break;
        end = at;
    }

    // Everything back to the white space before it, however it is written:
    // "teh" in "C:/teh" is not a word.
    size_t start = end;
    while (start > 0) {
        const size_t at = PreviousCodepoint(text, start);
        const uint32_t cp = DecodeCodepoint(text, at, byteCount);
        if (IsSpaceCodepoint(cp)) break;
        if (IsCodeCharacter(cp) || cp == ':') return false;
        start = at;
        if (end - start > kLongestToken) return false;
    }
    if (start == end) return false;
    // "--verbose", "-force": an option, not a word.
    const size_t firstLetter = text.find_first_not_of("([\"'", start);
    if (firstLetter != std::string::npos && text[firstLetter] == '-') return false;

    const std::string token = text.substr(start, end - start);
    const std::vector<WordSpan> words = TokenizeWords(token);
    if (words.empty()) return false;
    const WordSpan& last = words.back();
    if (last.startByte + last.byteLength != token.size()) return false;

    outWord = last;
    outWord.startByte += start;
    return true;
}

bool FindCompletedWord(const std::string& text, size_t caretByte, WordSpan& outWord) {
    if (!FindCompletedWordBytes(text, caretByte, outWord)) return false;
    LocateSpan(text, outWord);
    return true;
}

// The word in front of `word`, with one space and nothing else between them.
// Its text and bytes only: LocateSpan adds the rest.
static bool FindWordBefore(const std::string& text, const WordSpan& word, WordSpan& outBefore) {
    return word.startByte > 1 && text[word.startByte - 1] == ' ' &&
           FindCompletedWordBytes(text, word.startByte, outBefore) &&
           outBefore.startByte + outBefore.byteLength + 1 == word.startByte;
}

namespace {
// What the steps between two words cost that are one letter each. All alike
// they say how far a correction is from what was typed; told apart they put
// one correction before another.
struct LetterWeights {
    double missing = 1.0;    // the finger left one out
    double silentH = 1.0;    // an "h" behind a consonant, left out or put in: "wich"
    double vowel = 1.0;      // one vowel for another: "seperate"
};

bool IsPlainVowel(uint32_t cp) {
    return cp == 'a' || cp == 'e' || cp == 'i' || cp == 'o' || cp == 'u' || cp == 'y';
}
} // namespace

// The optimal string alignment distance - insert, remove, replace, swap two
// neighbours - with each step weighed by how easily a finger makes it.
static double WeighedDistance(const std::string& typed, const std::string& correction,
                              const LetterWeights& weights) {
    if (typed == correction) return 0.0;

    constexpr double kLetter = 1.0;
    constexpr double kFirstLetter = 1.5;   // seldom the wrong one: "async" is not "sync"
    constexpr double kSlip = 0.5;      // swapped neighbours, a doubled letter
    constexpr double kDetail = 0.25;   // apostrophe, accent, capitals

    std::vector<uint32_t> from = Codepoints(typed);
    std::vector<uint32_t> to = Codepoints(correction);
    bool caseDiffers = false;
    {
        const std::vector<uint32_t> fromCase = from, toCase = to;
        for (uint32_t& cp : from) cp = LowerCodepoint(cp);
        for (uint32_t& cp : to) cp = LowerCodepoint(cp);
        // The capitals differ when the letters are the same without them, or
        // when the words start in a different case.
        caseDiffers = (from == to && fromCase != toCase) ||
                      (!from.empty() && !to.empty() && from[0] == to[0] && fromCase[0] != toCase[0]);
    }

    // The cost of having `letters[at]` in one word and not in the other:
    // typed and not meant (`letter` is kLetter), or the other way round.
    auto extra = [&weights](const std::vector<uint32_t>& letters, size_t at, double letter) {
        if (IsApostrophe(letters[at])) return kDetail;
        const bool doubled = (at > 0 && letters[at - 1] == letters[at]) ||
                             (at + 1 < letters.size() && letters[at + 1] == letters[at]);
        if (doubled) return kSlip;
        if (at == 0) return kFirstLetter;
        if (letters[at] == 'h' && !IsPlainVowel(BaseLetter(letters[at - 1]))) return std::min(letter, weights.silentH);
        return letter;
    };

    const size_t rows = from.size() + 1;
    const size_t columns = to.size() + 1;
    std::vector<double> distance(rows * columns, 0.0);
    auto cell = [&distance, columns](size_t row, size_t column) -> double& {
        return distance[row * columns + column];
    };
    for (size_t i = 1; i < rows; ++i) cell(i, 0) = cell(i - 1, 0) + extra(from, i - 1, kLetter);
    for (size_t j = 1; j < columns; ++j) cell(0, j) = cell(0, j - 1) + extra(to, j - 1, weights.missing);
    for (size_t i = 1; i < rows; ++i) {
        for (size_t j = 1; j < columns; ++j) {
            const uint32_t a = from[i - 1];
            const uint32_t b = to[j - 1];
            double replace = i == 1 && j == 1 ? kFirstLetter : kLetter;
            if (a == b || (IsApostrophe(a) && IsApostrophe(b))) replace = 0.0;
            else if (BaseLetter(a) == BaseLetter(b)) replace = kDetail;
            else if (replace == kLetter && IsPlainVowel(BaseLetter(a)) && IsPlainVowel(BaseLetter(b))) replace = weights.vowel;

            double best = cell(i - 1, j - 1) + replace;
            best = std::min(best, cell(i - 1, j) + extra(from, i - 1, kLetter));
            best = std::min(best, cell(i, j - 1) + extra(to, j - 1, weights.missing));
            if (i > 1 && j > 1 && a == to[j - 2] && from[i - 2] == b) {
                best = std::min(best, cell(i - 2, j - 2) + kSlip);
            }
            // A letter spelled out with two, or the other way round.
            if (i > 1 && IsSpelledOut(b, from[i - 2], a)) best = std::min(best, cell(i - 2, j - 1) + kDetail);
            if (j > 1 && IsSpelledOut(a, to[j - 2], b)) best = std::min(best, cell(i - 1, j - 2) + kDetail);
            cell(i, j) = best;
        }
    }
    return cell(rows - 1, columns - 1) + (caseDiffers ? kDetail : 0.0);
}

double CorrectionDistance(const std::string& typed, const std::string& correction) {
    return WeighedDistance(typed, correction, LetterWeights());
}

static std::string WithFirstLetter(const std::string& word, uint32_t (*change)(uint32_t));

// 1 for the most common word of its language, 0 for one that is not among
// them; at the start of a sentence too.
static int CommonRank(const SpellCheckSpacing::CommonWords& commonWords, const std::string& word) {
    return commonWords.GetRank(WithFirstLetter(word, LowerCodepoint));
}

// Whether the word with `rank` is written several times as often as the one
// with `otherRank`: a word twice as far down the list is about half as common.
static bool IsFarMoreCommon(int rank, int otherRank) {
    constexpr int kTimes = 5;
    return rank != 0 && (otherRank == 0 || rank * kTimes <= otherRank);
}

// The most places a letter is moved by, for the fingers to have mixed up the
// order: "dymanic", "envorinment". Farther, it is another word.
static constexpr size_t kMixedUpPlaces = 4;

// Over how many places in a row `correction` has the letters that were typed
// in another order: 2 for two neighbours swapped, 3 for "dymanic". 0 when it
// has other letters, or another first one.
static size_t MixedUpLetters(const std::string& typed, const std::string& correction) {
    std::vector<uint32_t> from = Codepoints(typed);
    std::vector<uint32_t> to = Codepoints(correction);
    if (from.size() != to.size()) return 0;
    for (uint32_t& cp : from) cp = LowerCodepoint(cp);
    for (uint32_t& cp : to) cp = LowerCodepoint(cp);
    size_t start = 0;
    size_t end = from.size();
    while (start < end && from[start] == to[start]) ++start;
    while (end > start && from[end - 1] == to[end - 1]) --end;
    if (start == 0 || start == end) return 0;
    if (!std::is_permutation(from.begin() + start, from.begin() + end, to.begin() + start)) return 0;
    return end - start;
}

// Most words of a language have several others one letter away, so the letter
// itself has to tell them apart: "wich" is "which" before it is "wish" or
// "rich"; and then how common the words are. A word of as many letters as were
// typed is not the likelier one for that - a letter left out or typed twice is
// the most frequent slip of all - but one of the very same letters is.
//
// Measured on misspellings that people corrected in their own texts (GitHub
// Typo Corpus, English dictionary) the word meant stands first for 71 of 100,
// 69 without the common words, and 47 with those of the same length first.
void SortByCloseness(const std::string& typed, std::vector<std::string>& suggestions,
                     const std::string& languageCode) {
    LetterWeights weights;
    weights.missing = 0.8;
    weights.silentH = 0.6;
    weights.vowel = 0.9;
    // "wi ch" is seldom what "wich" was meant to be.
    constexpr double kTakenApart = 1.0;
    constexpr double kMixedUp = 1.0;     // the same letters in another order, at most
    constexpr double kSameLetters = 0.1;
    constexpr double kCommon = 0.3;      // one of the kCommonWords most common ones
    constexpr double kLessCommon = 0.2;  // another one of the list
    constexpr int kCommonWords = 3000;
    const SpellCheckSpacing::CommonWords& commonWords = SpellCheckSpacing::CommonWords::ForLanguage(languageCode);

    const auto joints = [](const std::string& text) {
        return std::count_if(text.begin(), text.end(), [](char c) { return c == ' ' || c == '-'; });
    };
    const auto typedJoints = joints(typed);
    // Whole thousandths: the same steps added up in another order are the same.
    std::vector<std::pair<long, std::string>> ranked;
    ranked.reserve(suggestions.size());
    for (std::string& suggestion : suggestions) {
        double distance = WeighedDistance(typed, suggestion, weights);
        if (joints(suggestion) > typedJoints) distance += kTakenApart;
        if (const size_t places = MixedUpLetters(typed, suggestion); places > 0) {
            if (places <= kMixedUpPlaces) distance = std::min(distance, kMixedUp);
            distance -= kSameLetters;
        }
        if (const int rank = CommonRank(commonWords, suggestion); rank != 0) {
            distance -= rank <= kCommonWords ? kCommon : kLessCommon;
        }
        const long rank = std::lround(distance * 1000.0);
        ranked.emplace_back(rank, std::move(suggestion));
    }
    std::stable_sort(ranked.begin(), ranked.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    for (size_t i = 0; i < ranked.size(); ++i) suggestions[i] = std::move(ranked[i].second);
}

// ----- What GetAutoCorrection asks about a word's letters -----

static bool StartsWithCapital(const std::string& word) {
    if (word.empty()) return false;
    size_t byteCount = 1;
    const uint32_t first = DecodeCodepoint(word, 0, byteCount);
    return LowerCodepoint(first) != first;
}

static std::string WithFirstLetter(const std::string& word, uint32_t (*change)(uint32_t)) {
    if (word.empty()) return word;
    size_t byteCount = 1;
    const uint32_t first = DecodeCodepoint(word, 0, byteCount);
    std::string out;
    AppendCodepoint(out, change(first));
    return out + word.substr(byteCount);
}

// A capital after the first letter, in any alphabet: "NATO", "iPhone", "McKay".
static bool HasInnerCapital(const std::string& word) {
    const std::vector<uint32_t> letters = Codepoints(word);
    for (size_t i = 1; i < letters.size(); ++i) {
        if (LowerCodepoint(letters[i]) != letters[i]) return true;
    }
    return false;
}

} // namespace SpellCheckText

// ===================================================================
// SQUIGGLE RENDERING
// ===================================================================
namespace SpellCheckRendering {

void DrawWavyUnderline(IRenderContext* ctx,
                       float x, float y, float width,
                       const Color& color,
                       float amplitude, float waveLength, float strokeWidth) {
    if (!ctx || width <= 0.0f) return;
    if (waveLength <= 0.5f) waveLength = 0.5f;

    // A zig-zag polyline reads as a squiggle at UI sizes and avoids any
    // ambiguity around the path-completion API. IRenderContext draws in
    // doubles, so the point list is built as Point2Dd rather than converted
    // element by element at the call.
    std::vector<Point2Dd> points;
    points.reserve(static_cast<size_t>(width / waveLength) + 3);

    float cursor = x;
    bool up = true;
    points.emplace_back(static_cast<double>(cursor), static_cast<double>(y));
    while (cursor < x + width) {
        cursor = std::min(cursor + waveLength, x + width);
        points.emplace_back(static_cast<double>(cursor),
                            static_cast<double>(up ? (y - amplitude) : (y + amplitude)));
        up = !up;
    }
    if (points.size() < 2) return;

    ctx->SetStrokePaint(color);
    ctx->SetStrokeWidth(strokeWidth);
    ctx->DrawLinePath(points, false);
}

void DrawDottedUnderline(IRenderContext* ctx,
                         float x, float y, float width,
                         const Color& color, float strokeWidth) {
    if (!ctx || width <= 0.0f) return;

    const float dotLength = 1.5f;
    const float gapLength = 1.5f;

    ctx->SetStrokePaint(color);
    ctx->SetStrokeWidth(strokeWidth);

    float cursor = x;
    while (cursor < x + width) {
        float segmentEnd = std::min(cursor + dotLength, x + width);
        ctx->DrawLine(Point2Dd(cursor, y), Point2Dd(segmentEnd, y));
        cursor = segmentEnd + gapLength;
    }
}

void DrawSpellErrorMark(IRenderContext* ctx,
                        const Rect2Df& wordRect,
                        const SpellCheckStyle& style,
                        SpellErrorKind kind) {
    if (!ctx || wordRect.width <= 0.0f) return;

    const Color color = style.ColorForKind(kind);
    const float baseY = wordRect.y + wordRect.height + style.verticalOffset;

    switch (style.markStyle) {
        case SpellErrorMarkStyle::WavyUnderline:
            DrawWavyUnderline(ctx, wordRect.x, baseY, wordRect.width,
                              color, style.waveAmplitude, style.waveLength,
                              style.strokeWidth);
            break;

        case SpellErrorMarkStyle::DottedUnderline:
            DrawDottedUnderline(ctx, wordRect.x, baseY, wordRect.width,
                                color, style.strokeWidth);
            break;

        case SpellErrorMarkStyle::SolidUnderline:
            ctx->SetStrokePaint(color);
            ctx->SetStrokeWidth(style.strokeWidth);
            ctx->DrawLine(Point2Dd(wordRect.x, baseY),
                          Point2Dd(wordRect.x + wordRect.width, baseY));
            break;

        case SpellErrorMarkStyle::Highlight:
            ctx->SetFillPaint(style.highlightColor);
            ctx->FillRectangle(wordRect);
            break;
    }
}

} // namespace SpellCheckRendering

// ===================================================================
// SERVICE - CONSTRUCTION AND LIFECYCLE
// ===================================================================

UltraCanvasSpellChecker& UltraCanvasSpellChecker::Instance() {
    static UltraCanvasSpellChecker instance;
    return instance;
}

UltraCanvasSpellChecker::UltraCanvasSpellChecker() {
    userDictionaryPath = ResolveDefaultUserDictionaryPath();
    // Beside it, under the same rule.
    const std::filesystem::path dictionary = UltraCanvas::PathFromUtf8(userDictionaryPath);
    replacementListPath = UltraCanvas::PathToUtf8(
        dictionary.has_parent_path() ? dictionary.parent_path() / "ReplacementList.txt"
                                     : UltraCanvas::PathFromUtf8("UltraCanvasReplacementList.txt"));
}

UltraCanvasSpellChecker::~UltraCanvasSpellChecker() {
    Shutdown();
}

static SpellError ErrorOf(const SpellCheckText::WordSpan& span) {
    SpellError error;
    error.startByte = span.startByte;
    error.byteLength = span.byteLength;
    error.startChar = span.startChar;
    error.charLength = span.charLength;
    error.lineIndex = span.lineIndex;
    error.columnIndex = span.columnIndex;
    error.word = span.text;
    return error;
}

// Two neighbours and the space between them, as one.
static SpellError Joined(SpellError first, const SpellError& second) {
    first.byteLength += 1 + second.byteLength;
    first.charLength += 1 + second.charLength;
    first.word += " " + second.word;
    first.wordAfter = second.wordAfter;
    first.suggestions.clear();
    return first;
}

// The neighbour of a misspelled word by itself; the check left only its text.
static SpellError NeighbourOf(const SpellError& error, bool isBefore) {
    SpellError neighbour;
    neighbour.word = isBefore ? error.wordBefore : error.wordAfter;
    neighbour.byteLength = neighbour.word.size();
    neighbour.charLength = SpellCheckText::CountCodepoints(neighbour.word);
    neighbour.lineIndex = error.lineIndex;
    neighbour.startByte = isBefore ? error.startByte - neighbour.byteLength - 1 : error.startByte + error.byteLength + 1;
    neighbour.startChar = isBefore ? error.startChar - neighbour.charLength - 1 : error.startChar + error.charLength + 1;
    if (error.columnIndex >= 0) {
        neighbour.columnIndex = error.columnIndex + static_cast<int>(neighbour.startChar) - static_cast<int>(error.startChar);
    }
    return neighbour;
}

bool UltraCanvasSpellChecker::Initialize() {
    if (initialized.load()) return true;
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    return false;   // the browser build without threads has nowhere to run the worker
#endif

    std::unique_ptr<ISpellCheckBackend> selected = CreateNativeSpellCheckBackend();
    if (!selected || !selected->Initialize()) {
        selected = CreateHunspellSpellCheckBackend();
        if (selected && !selected->Initialize()) {
            selected.reset();
        }
    }
    if (!selected) return false;

    {
        std::lock_guard<std::mutex> lock(backendMutex);
        backend = std::move(selected);
    }

    // Cache the language list once - enumeration walks the filesystem on
    // Linux and is far too slow to run while a menu is being built.
    std::vector<SpellLanguageInfo> languages;
    {
        std::lock_guard<std::mutex> lock(backendMutex);
        if (backend) languages = backend->EnumerateLanguages();
    }
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        cachedLanguages = std::move(languages);
    }

    LoadUserDictionary();
    LoadReplacementList();

    // Live before the language is picked: SetLanguage() raises
    // onSpellLanguageChange, and a host that re-checks its open documents from
    // that callback would otherwise queue work at a service still reporting
    // itself disabled, and the check would be dropped.
    initialized.store(true);
    StartWorker();

    if (!StartInPreferredLanguage()) SetLanguage(DetectPreferredLanguage());

    // The one line that tells a bug report whether checking can work at all:
    // which backend answered, how many dictionaries it found, and which one is
    // loaded. An empty language here means every word will look correct.
    debugOutput << "UltraCanvasSpellChecker: backend " << GetBackendName()
                << ", dictionaries: " << GetAvailableLanguages().size()
                << ", language: '" << GetLanguage() << "'" << std::endl;
    return true;
}

bool UltraCanvasSpellChecker::MakeReady() {
    if (!IsInitialized() && !Initialize()) return false;
    if (GetAvailableLanguages().empty()) return false;
    if (!IsEnabled()) SetMode(SpellCheckMode::AsYouType);
    return true;
}

void UltraCanvasSpellChecker::Shutdown() {
    StopWorker();

    if (initialized.load()) {
        SaveUserDictionary();
    }

    std::lock_guard<std::mutex> lock(backendMutex);
    if (backend) {
        backend->Shutdown();
        backend.reset();
    }
    initialized.store(false);
}

bool UltraCanvasSpellChecker::IsInitialized() const {
    return initialized.load();
}

void UltraCanvasSpellChecker::SetBackend(std::unique_ptr<ISpellCheckBackend> newBackend) {
    if (!newBackend) return;
    newBackend->Initialize();

    std::vector<SpellLanguageInfo> languages = newBackend->EnumerateLanguages();
    {
        std::lock_guard<std::mutex> lock(backendMutex);
        if (backend) backend->Shutdown();
        backend = std::move(newBackend);
    }
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        cachedLanguages = std::move(languages);
    }
    initialized.store(true);
    StartWorker();
    StartInPreferredLanguage();
}

bool UltraCanvasSpellChecker::StartInPreferredLanguage() {
    std::string preferred;
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        preferred = preferredLanguage;
    }
    return !preferred.empty() && SetLanguage(preferred);
}

void UltraCanvasSpellChecker::SetPreferredLanguage(const std::string& languageCode) {
    std::lock_guard<std::mutex> lock(stateMutex);
    preferredLanguage = languageCode;
}

std::string UltraCanvasSpellChecker::GetBackendName() const {
    std::lock_guard<std::mutex> lock(backendMutex);
    return backend ? backend->GetBackendName() : std::string("(none)");
}

// ===================================================================
// SERVICE - LANGUAGE MANAGEMENT
// ===================================================================

// "de_DE.UTF-8", "de-DE" and "De_de" all have to compare equal to the dictionary
// code "de-DE": enchant spells its codes with an underscore, Windows and macOS
// with a hyphen, and the POSIX variables carry a charset and a modifier as well.
// Everything is folded to lower case with an underscore separator before it is
// compared, so no lookup depends on which backend produced the list.
static std::string NormaliseLanguageTag(std::string value) {
    size_t cut = value.find('.');            // "de_DE.UTF-8" -> "de_DE"
    if (cut != std::string::npos) value.erase(cut);
    cut = value.find('@');                   // "sr_RS@latin"  -> "sr_RS"
    if (cut != std::string::npos) value.erase(cut);
    cut = value.find(':');                   // LANGUAGE holds a priority list
    if (cut != std::string::npos) value.erase(cut);
    std::replace(value.begin(), value.end(), '-', '_');
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

static std::string NormalisedTagBase(const std::string& normalisedTag) {
    return normalisedTag.substr(0, normalisedTag.find('_'));
}

std::vector<SpellLanguageInfo> UltraCanvasSpellChecker::GetAvailableLanguages() const {
    std::lock_guard<std::mutex> lock(stateMutex);
    return cachedLanguages;
}

SpellLanguageInfo UltraCanvasSpellChecker::GetLanguageInfo(const std::string& languageCode) const {
    std::lock_guard<std::mutex> lock(stateMutex);
    for (const SpellLanguageInfo& info : cachedLanguages) {
        if (info.code == languageCode) return info;
    }
    return SpellLanguageInfo(languageCode, languageCode, languageCode, false);
}

bool UltraCanvasSpellChecker::SetLanguage(const std::string& languageCode) {
    if (languageCode.empty()) return false;

    // A code out of a saved setting is not necessarily spelled the way this
    // backend spells it - "en_US" was written by an enchant machine, "en-US" by
    // Windows - so it is resolved against the enumerated list before use.
    // Without this a settings file carried between platforms silently leaves
    // the backend with no dictionary loaded, which reads downstream as "every
    // word is spelled correctly".
    const std::string wanted = ResolveAvailableLanguageCode(languageCode);

    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(backendMutex);
        if (!backend) return false;
        if (backend->GetLanguage() == wanted) return true;
        changed = backend->SetLanguage(wanted);
    }
    if (!changed) return false;

    // Results produced with the previous dictionary are meaningless now.
    {
        std::lock_guard<std::mutex> lock(resultMutex);
        completedResults.clear();
    }
    {
        std::lock_guard<std::mutex> lock(jobMutex);
        pendingJobs.clear();
        ClearCorrectionsLocked();
        checkTallies.clear();   // how the text fared against the other dictionary
    }

    RaiseDictionaryGeneration();

    // The resolved spelling is what the host should store, so the next start
    // asks for exactly what the backend enumerated.
    if (onSpellLanguageChange) onSpellLanguageChange(wanted);
    return true;
}

// Returns the enumerated code that `requested` names, whatever separator and
// case it was written with, or `requested` itself when the list holds nothing
// like it - a backend may still accept a dictionary it did not enumerate.
std::string UltraCanvasSpellChecker::ResolveAvailableLanguageCode(
    const std::string& requested) const {

    if (requested.empty()) return requested;

    std::vector<SpellLanguageInfo> languages;
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        languages = cachedLanguages;
    }

    const std::string tag = NormaliseLanguageTag(requested);
    for (const SpellLanguageInfo& info : languages) {
        if (info.isAvailable && NormaliseLanguageTag(info.code) == tag) return info.code;
    }

    // "de" on a machine that only has "de-DE" still means German.
    const std::string base = NormalisedTagBase(tag);
    for (const SpellLanguageInfo& info : languages) {
        if (info.isAvailable && NormalisedTagBase(NormaliseLanguageTag(info.code)) == base) {
            return info.code;
        }
    }
    return requested;
}

std::string UltraCanvasSpellChecker::GetLanguage() const {
    std::lock_guard<std::mutex> lock(backendMutex);
    return backend ? backend->GetLanguage() : std::string();
}

std::string UltraCanvasSpellChecker::DetectPreferredLanguage() const {
    std::vector<SpellLanguageInfo> languages;
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        languages = cachedLanguages;
    }
    if (languages.empty()) return std::string();

    // The candidates, best first: the person's languages as the desktop
    // knows them (UltraCanvasSystemLanguage.h: the POSIX variables, then the
    // platform's own list - Windows' preferred UI languages, macOS's
    // Language & Region), then what the backend itself would pick. Without
    // the platform's answer every first run on Windows, where the variables
    // are normally unset, got whatever dictionary happened to enumerate
    // first - "English (India)" for a German desktop.
    std::vector<std::string> wanted;
    for (const std::string& language : SystemLanguageTags()) {
        const std::string tag = NormaliseLanguageTag(language);
        if (!tag.empty()) wanted.push_back(tag);
    }
    {
        std::lock_guard<std::mutex> lock(backendMutex);
        if (backend) {
            const std::string hint = NormaliseLanguageTag(backend->GetPreferredLanguageHint());
            if (!hint.empty()) wanted.push_back(hint);
        }
    }

    for (const std::string& tag : wanted) {
        for (const SpellLanguageInfo& info : languages) {
            if (info.isAvailable && NormaliseLanguageTag(info.code) == tag) return info.code;
        }
        // Fall back to the same base language with a different region, matching
        // whole tag components so "en" never matches "eng" or "enm".
        const std::string base = NormalisedTagBase(tag);
        for (const SpellLanguageInfo& info : languages) {
            if (info.isAvailable && NormalisedTagBase(NormaliseLanguageTag(info.code)) == base) {
                return info.code;
            }
        }
    }

    for (const SpellLanguageInfo& info : languages) {
        if (info.isAvailable) return info.code;
    }
    return std::string();
}

// ===================================================================
// SERVICE - MODE AND STYLE
// ===================================================================

void UltraCanvasSpellChecker::SetMode(SpellCheckMode newMode) {
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (mode == newMode) return;
        mode = newMode;
    }
    if (newMode == SpellCheckMode::Disabled) {
        std::lock_guard<std::mutex> lock(jobMutex);
        pendingJobs.clear();
        ClearCorrectionsLocked();
    }
    if (onSpellModeChange) onSpellModeChange(newMode);
}

SpellCheckMode UltraCanvasSpellChecker::GetMode() const {
    std::lock_guard<std::mutex> lock(stateMutex);
    return mode;
}

bool UltraCanvasSpellChecker::IsEnabled() const {
    return initialized.load() && GetMode() != SpellCheckMode::Disabled;
}

void UltraCanvasSpellChecker::SetStyle(const SpellCheckStyle& newStyle) {
    std::lock_guard<std::mutex> lock(stateMutex);
    style = newStyle;
}

SpellCheckStyle UltraCanvasSpellChecker::GetStyle() const {
    std::lock_guard<std::mutex> lock(stateMutex);
    return style;
}

// ===================================================================
// SERVICE - CHECKING
// ===================================================================

bool UltraCanvasSpellChecker::IsWordAcceptable(const std::string& word) const {
    const std::string lowered = SpellCheckText::ToLowerAscii(word);
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    if (userDictionary.count(lowered) != 0) return true;
    if (ignoredWords.count(lowered) != 0) return true;
    return false;
}

bool UltraCanvasSpellChecker::IsCorrect(const std::string& word) const {
    if (word.empty()) return true;
    if (IsWordAcceptable(word)) return true;

    std::lock_guard<std::mutex> lock(backendMutex);
    if (!backend) return true;
    return backend->IsWordCorrect(word);
}

// The words a hyphen joins, "cross" and "platform", and the byte each starts at.
// A suggestion may have a space there.
struct HyphenatedPart {
    size_t start = 0;
    std::string text;
};

static bool IsJoint(uint32_t cp) { return cp == '-' || cp == ' ' || cp == 0x2010 || cp == 0x2011; }

static std::vector<HyphenatedPart> SplitAtHyphens(const std::string& word) {
    std::vector<HyphenatedPart> parts(1);
    size_t byteCount = 1;
    for (size_t at = 0; at < word.size(); at += byteCount) {
        if (IsJoint(SpellCheckText::DecodeCodepoint(word, at, byteCount))) parts.push_back({at + byteCount, std::string()});
        else parts.back().text.append(word, at, byteCount);
    }
    // Not a word at each side of every hyphen: nothing to take apart.
    for (const HyphenatedPart& part : parts) {
        if (part.text.empty()) return {};
    }
    return parts;
}

static std::string WithoutHyphens(const std::string& word) {
    std::string letters;
    size_t byteCount = 1;
    for (size_t at = 0; at < word.size(); at += byteCount) {
        const uint32_t cp = SpellCheckText::DecodeCodepoint(word, at, byteCount);
        if (!IsJoint(cp)) letters.append(word, at, byteCount);
    }
    return letters;
}

std::vector<std::string> UltraCanvasSpellChecker::GetSuggestions(const std::string& word,
                                                                int maxCount) const {
    using namespace SpellCheckText;
    // More than asked for: the closest one is not always among the first.
    constexpr int kLookedAt = 15;
    std::vector<std::string> suggestions = LookUpSuggestions(word, std::max(maxCount, kLookedAt));
    // At the start of a sentence a dictionary looks for names: "Teh" gets
    // "Te" and "Th", and only "teh" gets "the".
    if (StartsWithCapital(word) && !HasInnerCapital(word)) {
        for (const std::string& ordinary : LookUpSuggestions(WithFirstLetter(word, LowerCodepoint), kLookedAt)) {
            std::string suggestion = WithFirstLetter(ordinary, UpperCodepoint);
            if (suggestion != word && std::find(suggestions.begin(), suggestions.end(), suggestion) == suggestions.end())
                suggestions.push_back(std::move(suggestion));
        }
    }
    SortByCloseness(word, suggestions, GetLanguage());
    if (maxCount >= 0 && suggestions.size() > static_cast<size_t>(maxCount)) suggestions.resize(static_cast<size_t>(maxCount));
    return suggestions;
}

std::vector<std::string> UltraCanvasSpellChecker::LookUpSuggestions(const std::string& word, int maxCount) const {
    if (word.empty()) return {};
    const auto lookUp = [this, maxCount](const std::string& text) {
        std::lock_guard<std::mutex> lock(backendMutex);
        return backend ? backend->GetSuggestions(text, maxCount) : std::vector<std::string>();
    };
    std::vector<std::string> suggestions = lookUp(word);
    const std::vector<HyphenatedPart> parts = SplitAtHyphens(word);
    if (parts.size() < 2) return suggestions;

    // The checkers of macOS and Windows take a hyphen for the end of a word:
    // for "cross-platfrom" they suggest "platform", which would replace both
    // halves. So each half that is wrong is looked up by itself and put back
    // where it stood.
    std::vector<size_t> wrong;
    std::vector<std::vector<std::string>> forPart(parts.size());
    for (size_t i = 0; i < parts.size(); ++i) {
        if (IsCorrect(parts[i].text)) continue;
        wrong.push_back(i);
        for (std::string& suggestion : lookUp(parts[i].text)) {
            // "plat from" takes apart what the hyphen already has.
            if (suggestion.find_first_of(" -") == std::string::npos) forPart[i].push_back(std::move(suggestion));
        }
    }

    constexpr double kSameWord = 2.0;   // farther apart, one is no misspelling of the other
    const auto isForOnePart = [&](const std::string& suggestion) {
        for (const std::vector<std::string>& offered : forPart) {
            if (std::find(offered.begin(), offered.end(), suggestion) != offered.end()) return true;
        }
        // "email" for "e-mial" is the whole of it, "platform" is not.
        return SpellCheckText::CorrectionDistance(WithoutHyphens(word), WithoutHyphens(suggestion)) > kSameWord;
    };
    std::vector<std::string> whole;
    const auto add = [&whole, &word](std::string suggestion) {
        if (suggestion != word && std::find(whole.begin(), whole.end(), suggestion) == whole.end())
            whole.push_back(std::move(suggestion));
    };
    // What the dictionary has for the whole word, unless half of it is lost or
    // still misspelled.
    for (std::string& suggestion : suggestions) {
        const bool isKept = SplitAtHyphens(suggestion).size() >= parts.size() ? IsHyphenatedCorrect(suggestion)
                                                                              : !isForOnePart(suggestion);
        if (isKept) add(std::move(suggestion));
    }

    // One half corrected; "multi" may be no word by itself and right all the same.
    const size_t before = whole.size();
    for (const size_t i : wrong) {
        for (const std::string& suggestion : forPart[i]) {
            std::string corrected = word;
            corrected.replace(parts[i].start, parts[i].text.size(), suggestion);
            if (IsHyphenatedCorrect(corrected)) add(std::move(corrected));
        }
    }
    // Several are wrong: the closest for each of them. One that is close to
    // nothing is a name, and stays: "UltraCanvas-baesd".
    if (whole.size() == before && wrong.size() > 1) {
        std::string corrected = word;
        for (auto i = wrong.rbegin(); i != wrong.rend(); ++i) {   // from the end, so the places stay right
            if (forPart[*i].empty()) continue;
            SpellCheckText::SortByCloseness(parts[*i].text, forPart[*i], GetLanguage());
            const std::string& closest = forPart[*i].front();
            if (SpellCheckText::CorrectionDistance(parts[*i].text, closest) <= kSameWord)
                corrected.replace(parts[*i].start, parts[*i].text.size(), closest);
        }
        add(std::move(corrected));
    }
    return whole;
}

bool UltraCanvasSpellChecker::IsHyphenatedCorrect(const std::string& word) const {
    if (IsCorrect(word)) return true;
    for (const HyphenatedPart& part : SplitAtHyphens(word)) {
        if (!IsCorrect(part.text)) return false;
    }
    return true;
}

// The words CheckText never looks up. Shared with DetectLanguage, so a
// detection is decided on exactly the words a check would flag.
static bool IsSpanSkipped(const SpellCheckText::WordSpan& span, const SpellCheckOptions& options) {
    const std::string& word = span.text;
    if (static_cast<int>(span.charLength) < options.minimumWordLength) return true;
    if (options.shouldSkipRange && options.shouldSkipRange(span.startByte, span.byteLength)) return true;
    if (options.skipUrlsAndEmails && SpellCheckText::LooksLikeUrlOrEmail(word)) return true;
    if (options.skipWordsWithUnderscore && word.find('_') != std::string::npos) return true;
    if (options.skipWordsWithDigits && SpellCheckText::ContainsDigit(word)) return true;
    if (options.skipUpperCaseWords && SpellCheckText::IsAllUpperCase(word)) return true;
    if (options.skipMixedCaseWords && SpellCheckText::IsMixedCase(word)) return true;
    return false;
}

std::vector<SpellError> UltraCanvasSpellChecker::CheckText(const std::string& text,
                                                           const SpellCheckOptions& options) const {
    int checkedWordCount = 0;
    return CheckTextCounted(text, options, checkedWordCount);
}

std::vector<SpellError> UltraCanvasSpellChecker::CheckTextCounted(const std::string& text,
                                                                  const SpellCheckOptions& options,
                                                                  int& checkedWordCount,
                                                                  const std::function<void()>& betweenWords) const {
    std::vector<SpellError> errors;
    checkedWordCount = 0;
    if (text.empty()) return errors;
    if (!initialized.load()) return errors;

    const std::vector<SpellCheckText::WordSpan> spans = SpellCheckText::TokenizeWords(text);

    std::string previousLowered;
    int previousLine = -1;

    for (size_t i = 0; i < spans.size(); ++i) {
        const SpellCheckText::WordSpan& span = spans[i];
        const std::string& word = span.text;
        if (betweenWords) betweenWords();

        if (IsSpanSkipped(span, options)) {
            previousLowered.clear();
            continue;
        }

        const std::string lowered = SpellCheckText::ToLowerAscii(word);

        // Repeated word detection runs before the dictionary lookup so that
        // "the the" is reported even though "the" is spelled correctly.
        if (options.detectRepeatedWords &&
            !previousLowered.empty() &&
            previousLowered == lowered &&
            previousLine == span.lineIndex) {

            SpellError repeated = ErrorOf(span);
            repeated.kind = SpellErrorKind::RepeatedWord;
            errors.push_back(std::move(repeated));

            previousLowered = lowered;
            previousLine = span.lineIndex;
            continue;
        }

        previousLowered = lowered;
        previousLine = span.lineIndex;

        if (IsWordAcceptable(word)) continue;

        ++checkedWordCount;
        bool correct = true;
        {
            // Locked per word, not per document, so a long background check
            // never starves a synchronous lookup on the render thread.
            std::lock_guard<std::mutex> lock(backendMutex);
            if (!backend) return errors;
            correct = backend->IsWordCorrect(word);
        }
        if (correct) continue;

        SpellError error = ErrorOf(span);
        error.kind = SpellErrorKind::Misspelled;
        const auto isVetoed = [&options](const SpellCheckText::WordSpan& neighbour) {
            return options.shouldSkipRange && options.shouldSkipRange(neighbour.startByte, neighbour.byteLength);
        };
        SpellCheckText::WordSpan before;
        if (i > 0 && SpellCheckText::FindWordBefore(text, span, before) && !isVetoed(before))
            error.wordBefore = before.text;
        if (i + 1 < spans.size() && SpellCheckText::FindWordBefore(text, spans[i + 1], before) &&
            before.startByte == span.startByte && !isVetoed(spans[i + 1])) error.wordAfter = spans[i + 1].text;

        if (options.fetchSuggestions) error.suggestions = GetSuggestions(word, options.maxSuggestions);

        errors.push_back(std::move(error));
    }

    return errors;
}

// ===================================================================
// SERVICE - AUTOMATIC CORRECTION
// ===================================================================

void UltraCanvasSpellChecker::SetAutoCorrectOptions(const SpellAutoCorrectOptions& options) {
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        changed = autoCorrectOptions.enabled != options.enabled;
        autoCorrectOptions = options;
    }
    if (!options.enabled) {
        std::lock_guard<std::mutex> lock(jobMutex);
        ClearCorrectionsLocked();
    }
    if (changed && onSpellAutoCorrectChange) onSpellAutoCorrectChange(options.enabled);
}

SpellAutoCorrectOptions UltraCanvasSpellChecker::GetAutoCorrectOptions() const {
    std::lock_guard<std::mutex> lock(stateMutex);
    return autoCorrectOptions;
}

void UltraCanvasSpellChecker::SetAutoCorrectEnabled(bool enabled) {
    SpellAutoCorrectOptions options = GetAutoCorrectOptions();
    options.enabled = enabled;
    SetAutoCorrectOptions(options);
}

bool UltraCanvasSpellChecker::IsAutoCorrectEnabled() const {
    return IsEnabled() && GetAutoCorrectOptions().enabled;
}

void UltraCanvasSpellChecker::RejectAutoCorrection(const std::string& word, bool reject) {
    if (word.empty()) return;
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    if (reject) rejectedCorrections.insert(SpellCheckText::ToLowerAscii(word));
    else rejectedCorrections.erase(SpellCheckText::ToLowerAscii(word));
}

bool UltraCanvasSpellChecker::IsAutoCorrectionRejected(const std::string& word) const {
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    return rejectedCorrections.count(SpellCheckText::ToLowerAscii(word)) != 0;
}

void UltraCanvasSpellChecker::ClearRejectedAutoCorrections() {
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    rejectedCorrections.clear();
}

std::string UltraCanvasSpellChecker::GetAutoCorrection(const std::string& word) const {
    if (word.empty() || IsAutoCorrectionRejected(word)) return std::string();
    // The user's own list is not in doubt.
    const std::string replacement = GetReplacement(word);
    if (!replacement.empty()) return replacement == word ? std::string() : replacement;
    return LookUpCorrection(word);
}

std::string UltraCanvasSpellChecker::LookUpCorrection(const std::string& word) const {
    using namespace SpellCheckText;

    const SpellAutoCorrectOptions options = GetAutoCorrectOptions();
    const size_t length = CountCodepoints(word);
    if (static_cast<int>(length) < options.minimumWordLength) return std::string();
    // Whatever the element's options say about flagging these, they are not
    // words a dictionary can put right.
    if (LooksLikeUrlOrEmail(word) || word.find('_') != std::string::npos || ContainsDigit(word) ||
        HasInnerCapital(word)) return std::string();
    if (IsInReplacement(word) || IsCorrect(word)) return std::string();
    bool runTogether = false;      // "frontend", "itcomes": may be two words without the space
    if (options.correctSpaces) {
        const std::string language = GetLanguage();
        const auto isWord = [this](const std::string& part) { return IsCorrect(part); };
        const std::string parted = SpellCheckSpacing::PartWord(word, language, isWord, SpellCheckSpacing::Certainty::Correct);
        if (!parted.empty()) return parted;
        runTogether = !SpellCheckSpacing::PartWord(word, language, isWord, SpellCheckSpacing::Certainty::Suggest).empty();
    }

    constexpr double kSameLetters = 0.25;   // within this, nothing else can have been meant
    constexpr double kDoubtful = 0.5;       // the most a word gets that may well be right
    constexpr double kMargin = 0.5;         // clearly closer than every other suggestion
    constexpr size_t kShortLength = 5;      // below it a word has too many neighbours
    constexpr size_t kMixedUpLength = 6;    // and below it too many of the same letters

    // In the dictionary's own order, which says what it takes for likeliest;
    // and more than the menu offers: the apostrophe's place is often the last.
    constexpr int kSuggestions = 15;
    const bool capitalised = StartsWithCapital(word);
    std::vector<std::vector<std::string>> lists{LookUpSuggestions(word, kSuggestions)};
    // At the start of a sentence a dictionary looks for names: "Teh" gets
    // "Te" and "Th", and only "teh" gets "the".
    if (capitalised) lists.push_back(LookUpSuggestions(WithFirstLetter(word, LowerCodepoint), kSuggestions));

    const bool curlyApostrophe = word.find("\xE2\x80\x99") != std::string::npos;
    const bool hyphenated = word.find('-') != std::string::npos;

    const SpellCheckSpacing::CommonWords& commonWords = SpellCheckSpacing::CommonWords::ForLanguage(GetLanguage());
    struct Candidate {
        std::string text;
        double distance = 0.0;
        size_t mixedUp = 0;        // the same letters, in another order over this many places
        int rank = 0;              // how common it is: 1 for the most common word, 0 for none of them
        bool isFirst = false;      // the dictionary's own first choice
        bool isOrdinary = false;   // for a capitalised word: the dictionary has it in lower case, no name
    };
    std::vector<Candidate> candidates;
    // "asa" is "as a" at least as likely as a name or "ass".
    const bool isParted = runTogether;
    if (isParted && length < kShortLength) return std::string();
    for (size_t list = 0; list < lists.size(); ++list) {
        bool isFirst = true;
        for (const std::string& suggestion : lists[list]) {
            std::string candidate = suggestion;
            const size_t gap = candidate.find_first_of(hyphenated ? " " : " -");
            if (gap != std::string::npos) {
                // Two words for one ("a lot") is a guess of another kind.
                if (length < kShortLength) isFirst = false;
                runTogether = runTogether || (gap >= 3 && candidate.size() - gap > 3);
                continue;
            }
            // A correction may add a capital ("Monday"), never take one away.
            const bool isOrdinary = list == 1 && !StartsWithCapital(candidate);
            if (capitalised) candidate = WithFirstLetter(candidate, UpperCodepoint);
            if (curlyApostrophe) {
                for (size_t at = candidate.find('\''); at != std::string::npos; at = candidate.find('\'', at))
                    candidate.replace(at, 1, "\xE2\x80\x99");
            }
            if (candidate.empty() || candidate == word) continue;

            const double distance = CorrectionDistance(word, candidate);
            if (HasInnerCapital(candidate)) {
                // Whether an abbreviation or a brand is written in its
                // capitals ("BTW", "GitHub") is a matter of taste - and the
                // word is that one, not something close to it.
                if (distance <= kSameLetters) return std::string();
                continue;
            }
            const auto known = std::find_if(candidates.begin(), candidates.end(),
                                            [&candidate](const Candidate& other) { return other.text == candidate; });
            if (known != candidates.end()) {
                known->isFirst = known->isFirst || isFirst;
                known->isOrdinary = known->isOrdinary || isOrdinary;
            } else {
                candidates.push_back({ candidate, distance, MixedUpLetters(word, candidate),
                                       CommonRank(commonWords, candidate), isFirst, isOrdinary });
            }
            // One with another first letter ("dress" for "adress") does not
            // count as the dictionary's choice.
            if (distance < 1.5) isFirst = false;
        }
    }
    if (candidates.empty()) return std::string();

    // "dymanic", "procotol": every letter is there, a few of them in the wrong
    // order, and no word is closer. By its steps that is two wrong letters,
    // but there is nothing else it could be.
    if (length >= kMixedUpLength) {
        const Candidate* mixedUp = nullptr;
        size_t count = 0;
        bool isOtherCloser = false;
        for (const Candidate& candidate : candidates) {
            if (candidate.mixedUp > 2 && candidate.mixedUp <= kMixedUpPlaces) {
                mixedUp = &candidate;
                ++count;
            } else if (candidate.distance <= 1.0) {
                isOtherCloser = true;
            }
        }
        // No name is made of another, nor of a word.
        const bool isName = capitalised ? mixedUp && !mixedUp->isOrdinary : mixedUp && StartsWithCapital(mixedUp->text);
        if (count == 1 && !isOtherCloser && !isName) return mixedUp->text;
    }

    double bestDistance = candidates.front().distance;
    for (const Candidate& candidate : candidates) bestDistance = std::min(bestDistance, candidate.distance);
    std::vector<const Candidate*> closest;
    for (const Candidate& candidate : candidates) {
        if (candidate.distance <= bestDistance) closest.push_back(&candidate);
    }
    // Of several as close, the one that is far more common than the others is
    // meant: "wierd" is "weird" before it is "wired". Are none of them common,
    // it is the one with the letters that were typed. Not in a short word,
    // though: "alot" is neither "alto" nor "allot", and the dictionary has
    // "a lot" before both.
    const Candidate* chosen = closest.front();
    if (closest.size() > 1) {
        const auto isAlone = [&closest](const Candidate* one, auto&& isBefore) {
            return std::all_of(closest.begin(), closest.end(),
                               [&](const Candidate* other) { return other == one || isBefore(*one, *other); });
        };
        const bool anyCommon = std::any_of(closest.begin(), closest.end(),
                                           [](const Candidate* candidate) { return candidate->rank != 0; });
        const auto found = std::find_if(closest.begin(), closest.end(), [&](const Candidate* candidate) {
            if (anyCommon) {
                return isAlone(candidate, [](const Candidate& one, const Candidate& other) {
                    return IsFarMoreCommon(one.rank, other.rank);
                });
            }
            return length >= kShortLength && candidate->mixedUp > 0 &&
                   isAlone(candidate, [](const Candidate&, const Candidate& other) { return other.mixedUp == 0; });
        });
        if (found == closest.end()) return std::string();
        const bool isFirstAmongThem = std::any_of(closest.begin(), closest.end(),
                                                  [](const Candidate* candidate) { return candidate->isFirst; });
        if (length < kShortLength && !isFirstAmongThem) return std::string();
        chosen = *found;
    }

    double nextDistance = 1000.0;   // the closest of the others
    for (const Candidate& candidate : candidates) {
        if (&candidate == chosen || candidate.distance <= bestDistance) continue;
        nextDistance = std::min(nextDistance, candidate.distance);
        // "fiter" is one slip from "fitter" and little more from "filter",
        // which is the word people write. But the very letters that were typed
        // say more than that where they make a common word too - "thye" is
        // "they", not "the" - or the other one has a wrong letter: German
        // "Schritf" is "Schrift", not "Schritt".
        if (!IsFarMoreCommon(candidate.rank, chosen->rank) || candidate.distance > bestDistance + kMargin) continue;
        const bool isWrongLetter = length >= kMixedUpLength && CountCodepoints(candidate.text) == length;
        if (chosen->mixedUp > 0 && (chosen->rank != 0 || isWrongLetter)) continue;
        return std::string();
    }
    const std::string& best = chosen->text;
    const double ahead = nextDistance - bestDistance;
    // Capitals alone say little: "wiederrum" is "wiederum" with a slip, not
    // the noun the German dictionary makes up for it.
    const bool addsCapital = !capitalised && StartsWithCapital(best);
    if (addsCapital && (closest.size() > 1 || ahead < kMargin)) return std::string();
    // The dictionary's first choice, or one so much closer that its order
    // does not matter: it has "final" before "finally" for "finaly".
    const bool clearlyCloser = length >= kShortLength && bestDistance <= kDoubtful && ahead >= kMargin;
    if (closest.size() == 1 && !chosen->isFirst && bestDistance > kSameLetters && !clearlyCloser) return std::string();

    const size_t bestLength = CountCodepoints(best);
    double limit = options.maximumDistance;
    // A capitalised word is a name more often than not, and a letter too many
    // may be the end of another word.
    if (length < kShortLength || capitalised || isParted || (runTogether && bestLength < length)) limit = std::min(limit, kDoubtful);
    if (bestDistance > limit) return std::string();
    // Names double their letters and spell out their umlauts as they please -
    // "Andersson", "Weiss", "Mueller" - so none is taken away, and one name is
    // not made into a longer one.
    if (capitalised && (bestLength < length || (bestLength > length && !chosen->isOrdinary))) return std::string();
    return best;
}

std::string UltraCanvasSpellChecker::LookUpSpaceCorrection(const std::string& leftWord,
                                                           const std::string& rightWord) const {
    // The user's own words mean what they say.
    for (const std::string& word : {leftWord, rightWord}) {
        if (IsWordAcceptable(word) || IsInReplacement(word) || IsAutoCorrectionRejected(word)) return std::string();
    }
    const std::vector<SpellCheckSpacing::Repair> repairs = SpellCheckSpacing::RepairPair(
        leftWord, rightWord, GetLanguage(), [this](const std::string& word) { return IsCorrect(word); },
        SpellCheckSpacing::Certainty::Correct);
    return repairs.empty() ? std::string() : repairs.front().text;
}

// A worker held up for long (a dictionary being loaded) comes back to the
// words still near the caret.
static constexpr size_t kLongestCorrectionQueue = 8;

bool UltraCanvasSpellChecker::QueueAutoCorrection(
    uint64_t contextId, const std::string& text, size_t caretByte, const SpellCheckOptions& options,
    std::function<void(const SpellAutoCorrection&)> onCorrection) {

    if (!onCorrection || !IsAutoCorrectEnabled()) return false;

    SpellCheckText::WordSpan word, before;
    std::string replacement;
    if (!FindReplacement(text, caretByte, word, replacement)) {
        if (!SpellCheckText::FindCompletedWord(text, caretByte, word)) return false;
        if (IsWordAcceptable(word.text) || IsAutoCorrectionRejected(word.text)) return false;
        // However short, it may be the rest of the word before it: "recei ve".
        const SpellAutoCorrectOptions autoCorrect = GetAutoCorrectOptions();
        if (autoCorrect.correctSpaces && SpellCheckText::FindWordBefore(text, word, before))
            SpellCheckText::LocateSpan(text, before);
        else
            before.text.clear();
        if (before.text.empty() && static_cast<int>(word.charLength) < autoCorrect.minimumWordLength) return false;
    }

    AutoCorrectJob job;
    job.correction.correction = std::move(replacement);
    job.correction.contextId = contextId;
    job.correction.text = text;
    job.correction.error = ErrorOf(word);
    if (!before.text.empty()) job.before = ErrorOf(before);
    job.options = options;
    job.onCorrection = std::move(onCorrection);

    {
        std::lock_guard<std::mutex> lock(jobMutex);
        pendingCorrections.push_back(std::move(job));
        while (pendingCorrections.size() > kLongestCorrectionQueue) pendingCorrections.pop_front();
        pendingCorrectionCount = static_cast<int>(pendingCorrections.size());
    }
    jobSignal.notify_one();
    return true;
}

// A rich text document curls the apostrophe the user typed.
static std::string WithStraightApostrophes(std::string text) {
    for (size_t at = text.find("\xE2\x80\x99"); at != std::string::npos; at = text.find("\xE2\x80\x99", at))
        text.replace(at, 3, "'");
    return text;
}

void UltraCanvasSpellChecker::ClearCorrectionsLocked() {
    pendingCorrections.clear();
    waitingCorrections.clear();
    pendingCorrectionCount = 0;
}

bool UltraCanvasSpellChecker::ServeAutoCorrection() {
    if (pendingCorrectionCount.load() == 0) return false;   // the usual answer, without the lock

    AutoCorrectJob job;
    bool isInAnotherLanguage = false;
    LastCorrection last;
    {
        std::lock_guard<std::mutex> lock(jobMutex);
        if (pendingCorrections.empty()) return false;
        job = std::move(pendingCorrections.front());
        pendingCorrections.pop_front();
        pendingCorrectionCount = static_cast<int>(pendingCorrections.size());
        auto it = checkTallies.find(job.correction.contextId);
        if (it != checkTallies.end()) {
            // Most words unknown: the text is in another language than the
            // dictionary, and its words are not slips of the finger.
            const CheckTally& tally = it->second;
            isInAnotherLanguage = tally.misspelled >= 3 && tally.misspelled * 2 > tally.checked;
            // Unless that was another text, replaced since: this one's check
            // is on its way, and the word waits for it. Once only, or a word
            // would wait for as long as typing goes on.
            const auto latest = latestJobPerContext.find(job.correction.contextId);
            if (isInAnotherLanguage && job.correction.correction.empty() && job.awaitedJobId == 0 &&
                latest != latestJobPerContext.end() && latest->second > tally.jobId) {
                job.awaitedJobId = latest->second;
                waitingCorrections.push_back(std::move(job));
                if (waitingCorrections.size() > kLongestCorrectionQueue) waitingCorrections.pop_front();
                return true;
            }
        }
        const auto corrected = lastCorrections.find(job.correction.contextId);
        if (corrected != lastCorrections.end()) last = corrected->second;
    }
    // From the user's own list: there is nothing to look up, and only code is
    // left alone.
    if (!job.correction.correction.empty()) {
        const SpellError& word = job.correction.error;
        if (job.options.shouldSkipRange && job.options.shouldSkipRange(word.startByte, word.byteLength)) return true;
        if (IsAutoCorrectEnabled()) job.onCorrection(job.correction);
        return true;
    }
    if (isInAnotherLanguage) return true;

    const uint64_t generation = GetDictionaryGeneration();
    // Looked up in a dictionary that has been changed since, or switched off.
    const auto handOut = [this, &job, generation]() {
        if (generation != GetDictionaryGeneration() || !IsAutoCorrectEnabled()) return;
        {
            std::lock_guard<std::mutex> lock(jobMutex);
            const SpellError& error = job.correction.error;
            lastCorrections[job.correction.contextId] = {error.startByte, error.word, job.correction.correction};
        }
        job.onCorrection(job.correction);
    };

    // What a check would not look at - code, a link - is not corrected either.
    const auto isVetoed = [&job](const SpellError& error) {
        return job.options.shouldSkipRange && job.options.shouldSkipRange(error.startByte, error.byteLength);
    };
    if (!job.before.word.empty() && !isVetoed(job.before) && !isVetoed(job.correction.error)) {
        const std::string& second = job.correction.error.word;
        SpellError both = Joined(job.before, job.correction.error);
        if (IsAutoCorrectionRejected(both.word)) return true;   // taken back: neither half is touched again
        // By what was typed, and only then by what has been made of it:
        // "importantn" is "important" by now, and "a mor" may be "am or".
        std::string repaired;
        const size_t end = job.before.startByte + job.before.byteLength;
        if (!last.typed.empty() && last.startByte < end &&
            WithStraightApostrophes(job.correction.text.substr(last.startByte, end - last.startByte)) ==
                WithStraightApostrophes(last.correction)) {
            const size_t space = last.typed.rfind(' ');
            const size_t firstAt = space == std::string::npos ? 0 : space + 1;
            // Two that were put right are not looked at again for a word that is one.
            if (firstAt == 0 || SpellCheckText::CountCodepoints(second) == 1 || !IsCorrect(second)) {
                repaired = LookUpSpaceCorrection(last.typed.substr(firstAt), second);
            }
            if (!repaired.empty()) {
                repaired.insert(0, last.typed, 0, firstAt);
                SpellCheckText::WordSpan span;
                span.startByte = last.startByte;
                span.byteLength = both.startByte + both.byteLength - last.startByte;
                span.text = job.correction.text.substr(span.startByte, span.byteLength);
                SpellCheckText::LocateSpan(job.correction.text, span);
                both = ErrorOf(span);
                if (IsAutoCorrectionRejected(both.word)) return true;
            }
        }
        if (repaired.empty()) repaired = LookUpSpaceCorrection(job.before.word, second);
        if (!repaired.empty()) {
            if (repaired == both.word) return true;   // already put right
            job.correction.error = both;
            job.correction.correction = std::move(repaired);
            handOut();
            return true;
        }
    }

    SpellCheckText::WordSpan word;
    word.startByte = job.correction.error.startByte;
    word.byteLength = job.correction.error.byteLength;
    word.charLength = job.correction.error.charLength;
    word.text = job.correction.error.word;
    if (IsSpanSkipped(word, job.options)) return true;
    job.correction.correction = LookUpCorrection(job.correction.error.word);
    if (!job.correction.correction.empty()) handOut();
    return true;
}

// ===================================================================
// SERVICE - REPLACEMENT LIST
// ===================================================================

// One of the user's lists - the dictionary, the replacements - a line each.
static bool WriteListFile(const std::string& path, const std::string& heading, const std::vector<std::string>& lines) {
    if (path.empty()) return false;
    // The default path lives under a directory the framework owns and which
    // will not exist on first run; without this every added word is lost.
    const std::filesystem::path target(UltraCanvas::PathFromUtf8(path));
    if (target.has_parent_path()) {
        std::error_code directoryError;
        std::filesystem::create_directories(target.parent_path(), directoryError);
    }

    std::ofstream output(target, std::ios::trunc);
    if (!output) return false;
    output << heading << "\n";
    for (const std::string& line : lines) output << line << "\n";
    return output.good();
}

bool UltraCanvasSpellChecker::CanBeReplaced(const std::string& typed) {
    using namespace SpellCheckText;
    if (typed.empty() || typed.size() > kLongestToken) return false;
    size_t byteCount = 1;
    for (size_t at = 0; at < typed.size(); at += byteCount) {
        const uint32_t cp = DecodeCodepoint(typed, at, byteCount);
        if (cp < 0x20 || cp == 0x7F || IsSpaceCodepoint(cp)) return false;
    }
    return true;
}

bool UltraCanvasSpellChecker::SetReplacement(const std::string& typed, const std::string& replacement) {
    const std::string key = WithStraightApostrophes(typed);
    if (!CanBeReplaced(key) || replacement.empty() || replacement == typed) return false;
    for (const char c : replacement) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) return false;   // one line of text
    }
    LoadReplacementList();   // another program may have added to it meanwhile
    {
        std::lock_guard<std::mutex> lock(dictionaryMutex);
        std::string& now = replacements[key];
        if (now == replacement) return true;
        now = replacement;
        // The word was meant as typed until now.
        rejectedCorrections.erase(SpellCheckText::ToLowerAscii(key));
        CollectReplacementWords();
    }
    SaveReplacementList();
    if (onSpellReplacementsChange) onSpellReplacementsChange();
    return true;
}

bool UltraCanvasSpellChecker::RemoveReplacement(const std::string& typed) {
    LoadReplacementList();
    {
        std::lock_guard<std::mutex> lock(dictionaryMutex);
        if (replacements.erase(WithStraightApostrophes(typed)) == 0) return false;
        CollectReplacementWords();
    }
    SaveReplacementList();
    if (onSpellReplacementsChange) onSpellReplacementsChange();
    return true;
}

std::vector<SpellReplacement> UltraCanvasSpellChecker::GetReplacements() const {
    std::vector<SpellReplacement> list;
    {
        std::lock_guard<std::mutex> lock(dictionaryMutex);
        for (const auto& [typed, replacement] : replacements) list.push_back({typed, replacement});
    }
    // As a person looks a word up: "Vg" beside "vg".
    std::sort(list.begin(), list.end(), [](const SpellReplacement& a, const SpellReplacement& b) {
        const std::string left = SpellCheckText::ToLowerAscii(a.typed), right = SpellCheckText::ToLowerAscii(b.typed);
        return left != right ? left < right : a.typed < b.typed;
    });
    return list;
}

std::string UltraCanvasSpellChecker::GetReplacement(const std::string& word) const {
    using namespace SpellCheckText;
    const std::string typed = WithStraightApostrophes(word);
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    if (replacements.empty() || typed.empty()) return std::string();
    const auto exact = replacements.find(typed);
    if (exact != replacements.end()) return exact->second;
    // "Teh" at the start of a sentence is "teh" too; "MFG" is something else.
    if (!StartsWithCapital(typed) || HasInnerCapital(typed)) return std::string();
    const auto ordinary = replacements.find(WithFirstLetter(typed, LowerCodepoint));
    if (ordinary == replacements.end()) return std::string();
    // "iPhone" is written that way there as well.
    const std::string& replacement = ordinary->second;
    return HasInnerCapital(replacement.substr(0, replacement.find(' '))) ? replacement
                                                                         : WithFirstLetter(replacement, UpperCodepoint);
}

bool UltraCanvasSpellChecker::FindReplacement(const std::string& text, size_t caretByte,
                                              SpellCheckText::WordSpan& outWord, std::string& outReplacement) const {
    using namespace SpellCheckText;
    if (caretByte == 0 || caretByte > text.size()) return false;
    {
        std::lock_guard<std::mutex> lock(dictionaryMutex);
        if (replacements.empty()) return false;
    }

    // One character ends a word. A second space behind it does not end it
    // again: what stands there now may be the replacement.
    size_t byteCount = 1;
    size_t end = PreviousCodepoint(text, caretByte);
    const uint32_t ending = DecodeCodepoint(text, end, byteCount);
    if (!IsSpaceCodepoint(ending)) {
        if (!IsClosingPunctuation(ending)) return false;
        end = caretByte;
    }
    size_t start = end;
    while (start > 0) {
        const size_t at = PreviousCodepoint(text, start);
        if (IsSpaceCodepoint(DecodeCodepoint(text, at, byteCount))) break;
        start = at;
        if (end - start > kLongestToken) return false;
    }

    auto isListed = [&](size_t from, size_t to) {
        if (from >= to) return false;
        const std::string typed = text.substr(from, to - from);
        std::string replacement = GetReplacement(typed);
        if (replacement.empty() || IsAutoCorrectionRejected(typed)) return false;
        // Already there: "GmbH" for "mfg GmbH", ended once more.
        if (to >= replacement.size() && text.compare(to - replacement.size(), replacement.size(), replacement) == 0)
            return false;
        outWord = WordSpan();
        outWord.text = typed;
        outWord.startByte = from;
        outWord.byteLength = typed.size();
        outReplacement = std::move(replacement);
        return true;
    };
    // All of it first: "(c)", "z.b.", ":-)".
    if (!isListed(start, end)) {
        while (end > start) {
            const size_t at = PreviousCodepoint(text, end);
            const uint32_t cp = DecodeCodepoint(text, at, byteCount);
            if (!IsClosingPunctuation(cp) && cp != '.' && cp != ':' && !IsApostrophe(cp)) break;
            end = at;
        }
        while (start < end) {
            const uint32_t cp = DecodeCodepoint(text, start, byteCount);
            if (cp != '(' && cp != '[' && cp != 0x201E && cp != 0x201A && !IsClosingPunctuation(cp) && !IsApostrophe(cp)) break;
            start += byteCount;
        }
        if (!isListed(start, end)) return false;
    }
    LocateSpan(text, outWord);
    return true;
}

bool UltraCanvasSpellChecker::FindWordToCorrect(const std::string& text, size_t caretByte,
                                                SpellCheckText::WordSpan& outWord) const {
    std::string replacement;
    return FindReplacement(text, caretByte, outWord, replacement) ||
           SpellCheckText::FindCompletedWord(text, caretByte, outWord);
}

void UltraCanvasSpellChecker::CollectReplacementWords() {
    replacementWords.clear();
    for (const auto& [typed, replacement] : replacements) {
        for (const SpellCheckText::WordSpan& word : SpellCheckText::TokenizeWords(replacement))
            replacementWords.insert(SpellCheckText::ToLowerAscii(word.text));
    }
}

bool UltraCanvasSpellChecker::IsInReplacement(const std::string& word) const {
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    return replacementWords.count(SpellCheckText::ToLowerAscii(WithStraightApostrophes(word))) != 0;
}

void UltraCanvasSpellChecker::SetReplacementListPath(const std::string& filePath) {
    {
        std::lock_guard<std::mutex> lock(dictionaryMutex);
        replacementListPath = filePath;
        replacements.clear();
        replacementWords.clear();
    }
    LoadReplacementList();
    if (onSpellReplacementsChange) onSpellReplacementsChange();
}

std::string UltraCanvasSpellChecker::GetReplacementListPath() const {
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    return replacementListPath;
}

// A line is a pair when it has a tab, which neither side can hold; any other
// line is a comment.
bool UltraCanvasSpellChecker::LoadReplacementList() {
    const std::string path = GetReplacementListPath();
    if (path.empty()) return false;
    std::ifstream input(UltraCanvas::PathFromUtf8(path));
    if (!input) return false;   // none yet

    std::unordered_map<std::string, std::string> loaded;
    std::string line;
    while (std::getline(input, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        const size_t tab = line.find('\t');
        if (tab == std::string::npos || tab + 1 >= line.size()) continue;
        const std::string typed = WithStraightApostrophes(line.substr(0, tab));
        if (CanBeReplaced(typed)) loaded[typed] = line.substr(tab + 1);
    }

    std::lock_guard<std::mutex> lock(dictionaryMutex);
    replacements = std::move(loaded);
    CollectReplacementWords();
    return true;
}

bool UltraCanvasSpellChecker::SaveReplacementList() const {
    std::vector<std::string> lines;
    for (const SpellReplacement& pair : GetReplacements()) lines.push_back(pair.typed + "\t" + pair.replacement);
    return WriteListFile(GetReplacementListPath(), "# UltraCanvas replacement list: what is typed, a tab, what replaces it",
                         lines);
}

// ===================================================================
// SERVICE - SUGGESTION SHORTCUT
// ===================================================================

std::string SpellSuggestionShortcut::ToText() const {
    std::string name;
    if (key >= UCKeys::F1 && key <= UCKeys::F12) {
        name = "F" + std::to_string(static_cast<int>(key) - static_cast<int>(UCKeys::F1) + 1);
    } else if ((key >= UCKeys::A && key <= UCKeys::Z) || (key >= UCKeys::Key0 && key <= UCKeys::Key9)) {
        name = std::string(1, static_cast<char>(key));
    } else if (key > UCKeys::Space && static_cast<int>(key) < 0x7F) {
        name = std::string(1, static_cast<char>(key));   // punctuation carries its ASCII value
    }
    if (name.empty()) return name;
    std::string text;
    if (ctrl) text += "Ctrl+";
    if (alt) text += "Alt+";
    if (shift) text += "Shift+";
    if (meta) text += "Meta+";
    return text + name;
}

void UltraCanvasSpellChecker::SetSuggestionShortcut(const SpellSuggestionShortcut& shortcut) {
    std::lock_guard<std::mutex> lock(stateMutex);
    suggestionShortcut = shortcut;
}

SpellSuggestionShortcut UltraCanvasSpellChecker::GetSuggestionShortcut() const {
    std::lock_guard<std::mutex> lock(stateMutex);
    return suggestionShortcut;
}

bool UltraCanvasSpellChecker::IsSuggestionShortcut(const UCEvent& event) const {
    return GetSuggestionShortcut().Matches(event);
}

// ===================================================================
// SERVICE - LANGUAGE DETECTION
// ===================================================================

void UltraCanvasSpellChecker::SetLanguageDetectionOptions(
    const SpellLanguageDetectionOptions& options) {
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        detectionOptions = options;
    }
    // Thresholds that changed make the remembered verdicts meaningless.
    std::lock_guard<std::mutex> lock(jobMutex);
    detectionMemos.clear();
}

SpellLanguageDetectionOptions UltraCanvasSpellChecker::GetLanguageDetectionOptions() const {
    std::lock_guard<std::mutex> lock(stateMutex);
    return detectionOptions;
}

// One dictionary per base language: loading every dictionary costs time, and
// en-US against en-GB tells nothing about which language the text is in. The
// current language comes first, so it is the one a tie keeps; for the others
// the variant named after the language itself (de-DE, fr-FR, en-US) is
// preferred over regional ones.
std::vector<std::string> UltraCanvasSpellChecker::LanguageDetectionCandidates() const {
    const std::vector<SpellLanguageInfo> languages = GetAvailableLanguages();
    const std::string current = GetLanguage();
    const std::string currentBase = LanguageTagBase(NormaliseLanguageTag(current));

    std::vector<std::string> candidates;
    std::vector<std::string> bases;
    std::vector<bool> preferred;
    if (!current.empty()) {
        candidates.push_back(current);
        bases.push_back(currentBase);
        preferred.push_back(true);
    }

    for (const SpellLanguageInfo& info : languages) {
        if (!info.isAvailable || info.code.empty()) continue;
        const std::string tag = NormaliseLanguageTag(info.code);
        const std::string base = LanguageTagBase(tag);
        const bool isPreferred = (tag == base + "_" + base) || tag == "en_us";

        auto it = std::find(bases.begin(), bases.end(), base);
        if (it == bases.end()) {
            candidates.push_back(info.code);
            bases.push_back(base);
            preferred.push_back(isPreferred);
            continue;
        }
        const size_t index = static_cast<size_t>(it - bases.begin());
        if (isPreferred && !preferred[index]) {
            candidates[index] = info.code;
            preferred[index] = true;
        }
    }
    return candidates;
}

SpellLanguageGuess UltraCanvasSpellChecker::DetectLanguage(const std::string& text,
                                                           const SpellCheckOptions& options,
                                                           int maximumSampleWords) const {
    SpellLanguageGuess guess;
    if (text.empty() || !initialized.load()) return guess;

    std::vector<std::string> words;
    for (const SpellCheckText::WordSpan& span : SpellCheckText::TokenizeWords(text)) {
        if (IsSpanSkipped(span, options)) continue;
        if (IsWordAcceptable(span.text)) continue;   // the user's words fit every language
        words.push_back(span.text);
    }
    if (words.empty()) return guess;

    // Spread the sample over the whole text rather than taking its start, so a
    // long document is judged by all of it.
    const size_t limit = static_cast<size_t>(std::max(1, maximumSampleWords));
    if (words.size() > limit) {
        std::vector<std::string> sample;
        sample.reserve(limit);
        for (size_t i = 0; i < limit; ++i) {
            sample.push_back(std::move(words[i * words.size() / limit]));
        }
        words = std::move(sample);
    }
    guess.sampledWords = static_cast<int>(words.size());

    const std::vector<std::string> candidates = LanguageDetectionCandidates();
    if (candidates.empty()) return guess;

    // The backend is held for the whole pass: switching it per candidate and
    // letting other callers in between would hand them answers from whichever
    // dictionary happened to be loaded. A language picked by the user meanwhile
    // waits here and is applied afterwards, on top of the restored original.
    std::lock_guard<std::mutex> lock(backendMutex);
    if (!backend) return guess;
    const std::string original = backend->GetLanguage();

    size_t bestErrors = words.size() + 1;
    for (const std::string& candidate : candidates) {
        if (backend->GetLanguage() != candidate && !backend->SetLanguage(candidate)) continue;

        size_t errors = 0;
        for (const std::string& word : words) {
            if (!backend->IsWordCorrect(word)) ++errors;
            if (errors >= bestErrors) break;   // already worse than the best so far
        }
        if (errors < bestErrors) {
            bestErrors = errors;
            guess.languageCode = candidate;
        }
    }

    if (!original.empty() && backend->GetLanguage() != original) {
        backend->SetLanguage(original);
    }

    if (!guess.languageCode.empty()) {
        guess.errorRate = static_cast<double>(bestErrors) / static_cast<double>(words.size());
    }
    return guess;
}

void UltraCanvasSpellChecker::SuggestLanguageForResult(const SpellCheckJob& job,
                                                       SpellCheckResult& result) {
    const SpellLanguageDetectionOptions options = GetLanguageDetectionOptions();
    if (!options.enabled) return;
    if (result.checkedWordCount < std::max(1, options.minimumWords)) return;

    const double errorRate = static_cast<double>(result.misspelledCount) /
                             static_cast<double>(result.checkedWordCount);
    if (errorRate <= options.triggerErrorRate) return;

    {
        std::lock_guard<std::mutex> lock(jobMutex);
        auto it = detectionMemos.find(job.contextId);
        if (it != detectionMemos.end() &&
            it->second.checkedLanguage == result.languageCode &&
            result.checkedWordCount < it->second.checkedWordCount * 3 / 2) {
            // Detected recently against this same language. Its finding is
            // repeated rather than recomputed - the result that first carried
            // it may have been dropped as stale while the user kept typing.
            result.suggestedLanguage = it->second.suggestedLanguage;
            result.suggestedLanguageErrorRate = it->second.suggestedErrorRate;
            return;
        }

        // A newer edit makes this text obsolete; its own check will decide.
        auto latest = latestJobPerContext.find(job.contextId);
        if (latest == latestJobPerContext.end() || latest->second != job.jobId) return;
    }

    const SpellLanguageGuess guess = DetectLanguage(job.text, job.options,
                                                    options.maximumSampleWords);

    LanguageDetectionMemo memo;
    memo.checkedLanguage = result.languageCode;
    memo.checkedWordCount = result.checkedWordCount;
    if (!guess.languageCode.empty() && guess.languageCode != result.languageCode &&
        guess.errorRate < options.acceptErrorRate) {
        memo.suggestedLanguage = guess.languageCode;
        memo.suggestedErrorRate = guess.errorRate;
    }

    debugOutput << "UltraCanvasSpellChecker: " << result.misspelledCount << " of "
                << result.checkedWordCount << " words misspelled in '" << result.languageCode
                << "'; best fit '" << guess.languageCode << "' flags "
                << static_cast<int>(guess.errorRate * 100.0 + 0.5) << "% of "
                << guess.sampledWords << " sampled words"
                << (memo.suggestedLanguage.empty() ? " - no switch" : " - suggested")
                << std::endl;

    result.suggestedLanguage = memo.suggestedLanguage;
    result.suggestedLanguageErrorRate = memo.suggestedErrorRate;

    std::lock_guard<std::mutex> lock(jobMutex);
    detectionMemos[job.contextId] = std::move(memo);
}

// ===================================================================
// SERVICE - ASYNCHRONOUS CHECKING
// ===================================================================

uint64_t UltraCanvasSpellChecker::QueueCheckText(uint64_t contextId,
                                                 const std::string& text,
                                                 const SpellCheckOptions& options) {
    if (!IsEnabled()) return 0;

    SpellCheckJob job;
    job.contextId = contextId;
    const uint64_t jobId = nextJobId.fetch_add(1);
    job.jobId = jobId;
    job.text = text;
    job.options = options;

    {
        std::lock_guard<std::mutex> lock(jobMutex);
        // Coalesce: a queued but unstarted job for this element is obsolete.
        pendingJobs.erase(
            std::remove_if(pendingJobs.begin(), pendingJobs.end(),
                           [contextId](const SpellCheckJob& queued) {
                               return queued.contextId == contextId;
                           }),
            pendingJobs.end());

        latestJobPerContext[contextId] = job.jobId;
        pendingJobs.push_back(std::move(job));
    }
    jobSignal.notify_one();

    return jobId;
}

bool UltraCanvasSpellChecker::TryTakeResult(uint64_t contextId, SpellCheckResult& outResult) {
    std::lock_guard<std::mutex> lock(resultMutex);
    auto it = completedResults.find(contextId);
    if (it == completedResults.end()) return false;
    outResult = std::move(it->second);
    completedResults.erase(it);
    return true;
}

void UltraCanvasSpellChecker::SetContextNotifier(uint64_t contextId,
                                                 std::function<void()> notifier) {
    std::lock_guard<std::mutex> lock(resultMutex);
    if (notifier) {
        contextNotifiers[contextId] = std::move(notifier);
    } else {
        contextNotifiers.erase(contextId);
    }
}

void UltraCanvasSpellChecker::CancelContext(uint64_t contextId) {
    {
        std::lock_guard<std::mutex> lock(jobMutex);
        pendingJobs.erase(
            std::remove_if(pendingJobs.begin(), pendingJobs.end(),
                           [contextId](const SpellCheckJob& queued) {
                               return queued.contextId == contextId;
                           }),
            pendingJobs.end());
        for (auto* corrections : {&pendingCorrections, &waitingCorrections}) {
            corrections->erase(
                std::remove_if(corrections->begin(), corrections->end(),
                               [contextId](const AutoCorrectJob& queued) {
                                   return queued.correction.contextId == contextId;
                               }),
                corrections->end());
        }
        pendingCorrectionCount = static_cast<int>(pendingCorrections.size());
        latestJobPerContext.erase(contextId);
        detectionMemos.erase(contextId);
        checkTallies.erase(contextId);
        lastCorrections.erase(contextId);
    }
    {
        std::lock_guard<std::mutex> lock(resultMutex);
        completedResults.erase(contextId);
        contextNotifiers.erase(contextId);
    }
}

bool UltraCanvasSpellChecker::HasPendingWork() const {
    std::lock_guard<std::mutex> lock(jobMutex);
    return !pendingJobs.empty() || !pendingCorrections.empty() || !waitingCorrections.empty();
}

void UltraCanvasSpellChecker::StartWorker() {
    if (workerRunning.exchange(true)) return;
    workerThread = std::thread(&UltraCanvasSpellChecker::WorkerLoop, this);
}

void UltraCanvasSpellChecker::StopWorker() {
    {
        // The flag must be cleared while holding jobMutex. Clearing it outside
        // lets the worker evaluate the wait predicate as false and then block
        // after the notify has already fired, so join() would never return.
        std::lock_guard<std::mutex> lock(jobMutex);
        if (!workerRunning.exchange(false)) return;
    }
    jobSignal.notify_all();
    if (workerThread.joinable()) workerThread.join();

    std::lock_guard<std::mutex> lock(jobMutex);
    pendingJobs.clear();
    ClearCorrectionsLocked();
    latestJobPerContext.clear();
    detectionMemos.clear();
    checkTallies.clear();
    lastCorrections.clear();
}

void UltraCanvasSpellChecker::WorkerLoop() {
    while (workerRunning.load()) {
        SpellCheckJob job;
        {
            std::unique_lock<std::mutex> lock(jobMutex);
            jobSignal.wait(lock, [this] {
                return !workerRunning.load() || !pendingJobs.empty() || !pendingCorrections.empty();
            });
            if (!workerRunning.load()) return;
            if (pendingCorrections.empty()) {
                job = std::move(pendingJobs.front());
                pendingJobs.pop_front();
            }
        }
        // The word just typed goes first: the user is waiting for it.
        if (job.jobId == 0) {
            ServeAutoCorrection();
            continue;
        }

        SpellCheckResult result;
        result.contextId = job.contextId;
        result.jobId = job.jobId;
        result.languageCode = GetLanguage();
        result.errors = CheckTextCounted(job.text, job.options, result.checkedWordCount,
                                         [this]() { while (ServeAutoCorrection()) {} });
        result.misspelledCount = static_cast<int>(std::count_if(
            result.errors.begin(), result.errors.end(), [](const SpellError& error) {
                return error.kind == SpellErrorKind::Misspelled;
            }));
        // What the replacement list put in the text ("Mit freundlichen Grüßen"
        // in an English letter) does not make it one in another language.
        const int fromTheList = static_cast<int>(std::count_if(
            result.errors.begin(), result.errors.end(), [this](const SpellError& error) {
                return error.kind == SpellErrorKind::Misspelled && IsInReplacement(error.word);
            }));
        {
            std::lock_guard<std::mutex> lock(jobMutex);
            if (latestJobPerContext.count(job.contextId) != 0) {
                checkTallies[job.contextId] = {job.jobId, result.checkedWordCount - fromTheList,
                                               result.misspelledCount - fromTheList};
                // The words that waited for this check, or for one it replaced:
                // typed first, they go first.
                const auto released = std::stable_partition(
                    waitingCorrections.begin(), waitingCorrections.end(), [&job](const AutoCorrectJob& waiting) {
                        return waiting.correction.contextId != job.contextId || waiting.awaitedJobId > job.jobId;
                    });
                pendingCorrections.insert(pendingCorrections.begin(), std::make_move_iterator(released),
                                          std::make_move_iterator(waitingCorrections.end()));
                waitingCorrections.erase(released, waitingCorrections.end());
                pendingCorrectionCount = static_cast<int>(pendingCorrections.size());
            }
        }
        SuggestLanguageForResult(job, result);

        // Drop the result if a newer edit arrived while we were checking.
        {
            std::lock_guard<std::mutex> lock(jobMutex);
            auto it = latestJobPerContext.find(job.contextId);
            if (it == latestJobPerContext.end() || it->second != job.jobId) continue;
        }
        std::function<void()> notifier;
        {
            std::lock_guard<std::mutex> lock(resultMutex);
            completedResults[job.contextId] = std::move(result);
            auto notifierIt = contextNotifiers.find(job.contextId);
            if (notifierIt != contextNotifiers.end()) notifier = notifierIt->second;
        }
        // Invoked outside the lock: the notifier marshals to the UI thread, and
        // holding resultMutex across that would let a drain on the render
        // thread block this one.
        if (notifier) notifier();
    }
}

// ===================================================================
// SERVICE - DICTIONARY MANAGEMENT
// ===================================================================

// <data root>/UltraCanvas/UserDictionary.txt, the data root being the
// framework's rule (UltraCanvasDataFolder.h): %APPDATA% on Windows, Application
// Support on macOS, $XDG_DATA_HOME or ~/.local/share elsewhere, every variable
// read as UTF-8 since the file is opened through PathFromUtf8. Up to 1.1.0
// macOS was treated like Linux, so the words a person added went to
// ~/.local/share/UltraCanvas; that folder is moved into place once, whole.
// The working directory when the environment names no home.
std::string UltraCanvasSpellChecker::ResolveDefaultUserDictionaryPath() const {
    namespace fs = std::filesystem;
    const fs::path root = UltraCanvas::UltraCanvasDataFolderRoot();
    if (root.empty()) return "UltraCanvasUserDictionary.txt";
    const fs::path folder = root / "UltraCanvas";
    if (UltraCanvas::CurrentDataFolderPlatform() == UltraCanvas::DataFolderPlatform::MacOS) {
        const std::string home = UltraCanvas::DataFolderHome();
        if (!home.empty()) {
            std::string error;   // a failed move leaves the old folder; the new path is used
            UltraCanvas::AdoptLegacyDataFolder(
                UltraCanvas::PathToUtf8(folder),
                {UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(home) / ".local" / "share" / "UltraCanvas")},
                {"UserDictionary.txt"}, error);
        }
    }
    return UltraCanvas::PathToUtf8(folder / "UserDictionary.txt");
}

void UltraCanvasSpellChecker::SetUserDictionaryPath(const std::string& filePath) {
    {
        std::lock_guard<std::mutex> lock(dictionaryMutex);
        userDictionaryPath = filePath;
    }
    LoadUserDictionary();
}

std::string UltraCanvasSpellChecker::GetUserDictionaryPath() const {
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    return userDictionaryPath;
}

bool UltraCanvasSpellChecker::LoadUserDictionary() {
    std::string path;
    {
        std::lock_guard<std::mutex> lock(dictionaryMutex);
        path = userDictionaryPath;
    }
    if (path.empty()) return false;

    std::ifstream input(UltraCanvas::PathFromUtf8(path));
    if (!input) return false;   // Absent file is not an error on first run

    std::unordered_set<std::string> loaded;
    std::string line;
    while (std::getline(input, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        loaded.insert(SpellCheckText::ToLowerAscii(line));
    }

    std::lock_guard<std::mutex> lock(dictionaryMutex);
    userDictionary = std::move(loaded);
    return true;
}

bool UltraCanvasSpellChecker::SaveUserDictionary() const {
    std::string path;
    std::vector<std::string> words;
    {
        std::lock_guard<std::mutex> lock(dictionaryMutex);
        path = userDictionaryPath;
        words.assign(userDictionary.begin(), userDictionary.end());
    }
    if (path.empty()) return false;

    std::sort(words.begin(), words.end());
    return WriteListFile(path, "# UltraCanvas user dictionary", words);
}

bool UltraCanvasSpellChecker::AddToUserDictionary(const std::string& word) {
    if (word.empty()) return false;

    // Give the backend first refusal so native user dictionaries stay in sync
    // with the rest of the desktop. A backend that reports true has persisted
    // the word itself (macOS, Windows, enchant), so storing a second copy here
    // would only make the two lists drift apart - see ISpellCheckBackend.h.
    bool storedByBackend = false;
    {
        std::lock_guard<std::mutex> lock(backendMutex);
        if (backend) storedByBackend = backend->AddWordToBackendDictionary(word);
    }
    if (!storedByBackend) {
        {
            std::lock_guard<std::mutex> lock(dictionaryMutex);
            userDictionary.insert(SpellCheckText::ToLowerAscii(word));
        }
        SaveUserDictionary();
    }

    RaiseDictionaryGeneration();
    if (onSpellDictionaryChange) onSpellDictionaryChange(word);
    return true;
}

bool UltraCanvasSpellChecker::RemoveFromUserDictionary(const std::string& word) {
    size_t removed = 0;
    {
        std::lock_guard<std::mutex> lock(dictionaryMutex);
        removed = userDictionary.erase(SpellCheckText::ToLowerAscii(word));
    }
    if (removed == 0) return false;

    SaveUserDictionary();
    RaiseDictionaryGeneration();
    if (onSpellDictionaryChange) onSpellDictionaryChange(word);
    return true;
}

std::vector<std::string> UltraCanvasSpellChecker::GetUserDictionary() const {
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    std::vector<std::string> words(userDictionary.begin(), userDictionary.end());
    std::sort(words.begin(), words.end());
    return words;
}

void UltraCanvasSpellChecker::RequestRecheck() {
    // Dropping the session ignore list and any cached result makes the next
    // queued check re-evaluate from scratch; the callback is what tells open
    // documents to queue one.
    ClearIgnoredWords();
    {
        std::lock_guard<std::mutex> lock(resultMutex);
        completedResults.clear();
    }
    RaiseDictionaryGeneration();
    if (onSpellDictionaryChange) onSpellDictionaryChange(std::string());
}

void UltraCanvasSpellChecker::IgnoreWord(const std::string& word) {
    if (word.empty()) return;
    {
        std::lock_guard<std::mutex> lock(dictionaryMutex);
        ignoredWords.insert(SpellCheckText::ToLowerAscii(word));
    }
    RaiseDictionaryGeneration();
}

void UltraCanvasSpellChecker::RaiseDictionaryGeneration() {
    ++dictionaryGeneration;
    // Called without the lock: a notifier may come back to the service.
    std::vector<std::function<void()>> notifiers;
    {
        std::lock_guard<std::mutex> lock(resultMutex);
        for (const auto& [context, notifier] : contextNotifiers) {
            if (notifier) notifiers.push_back(notifier);
        }
    }
    for (const auto& notifier : notifiers) notifier();
}

void UltraCanvasSpellChecker::ClearIgnoredWords() {
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    ignoredWords.clear();
}

bool UltraCanvasSpellChecker::IsWordIgnored(const std::string& word) const {
    std::lock_guard<std::mutex> lock(dictionaryMutex);
    return ignoredWords.count(SpellCheckText::ToLowerAscii(word)) != 0;
}

// ===================================================================
// SERVICE - HOST APPLICATION MENU INTEGRATION
// ===================================================================

namespace {
// Every language entry shares one radio group so UltraCanvasMenu enforces
// exclusivity itself; the value only has to be distinct from other groups in
// the same menu.
constexpr int kSpellLanguageRadioGroup = 9101;
} // namespace

std::vector<MenuItemData> UltraCanvasSpellChecker::BuildLanguageMenuItems(
    bool useNativeNames, std::function<void(const std::string&)> onSelect) {
    UltraCanvasSpellChecker& service = Instance();
    std::vector<MenuItemData> items;

    std::vector<SpellLanguageInfo> languages = service.GetAvailableLanguages();
    const std::string current = service.GetLanguage();

    // Alphabetical by the label the user will actually read.
    std::sort(languages.begin(), languages.end(),
              [useNativeNames](const SpellLanguageInfo& a, const SpellLanguageInfo& b) {
                  const std::string& left = useNativeNames ? a.nativeName : a.displayName;
                  const std::string& right = useNativeNames ? b.nativeName : b.displayName;
                  return left < right;
              });

    for (const SpellLanguageInfo& info : languages) {
        if (!info.isAvailable) continue;

        std::string label = useNativeNames ? info.nativeName : info.displayName;
        if (label.empty()) label = info.code;

        const std::string code = info.code;
        items.push_back(MenuItemData::Radio(label, kSpellLanguageRadioGroup, code == current,
            [code, onSelect]() {
                if (onSelect) {
                    onSelect(code);
                } else {
                    UltraCanvasSpellChecker::Instance().SetLanguage(code);
                }
            }));
    }

    return items;
}

std::vector<MenuItemData> UltraCanvasSpellChecker::BuildSpellCheckMenuItems(
    const SpellMenuOptions& options) {

    UltraCanvasSpellChecker& service = Instance();
    std::vector<MenuItemData> items;

    if (options.showEnableToggle) {
        items.push_back(MenuItemData::Checkbox(options.enableLabel, service.IsEnabled(),
            [](bool checked) {
                UltraCanvasSpellChecker::Instance().SetMode(
                    checked ? SpellCheckMode::AsYouType : SpellCheckMode::Disabled);
            }));
    }

    if (options.showAutoCorrectToggle) {
        const std::string label = options.autoCorrectLabel.empty() ? Tr("Correct Spelling as You Type")
                                                                   : options.autoCorrectLabel;
        items.push_back(MenuItemData::Checkbox(label, service.GetAutoCorrectOptions().enabled,
            [](bool checked) { UltraCanvasSpellChecker::Instance().SetAutoCorrectEnabled(checked); }));
    }
    if (options.showReplacementList) items.push_back(BuildReplacementListMenuItem());

    if (options.showLanguageList) {
        if (!items.empty()) items.push_back(MenuItemData::Separator());

        std::vector<MenuItemData> languageItems =
            BuildLanguageMenuItems(options.useNativeLanguageNames);

        if (languageItems.empty()) {
            // A visible explanation beats an empty submenu the user cannot
            // interpret. The callback is intentionally inert.
            items.push_back(MenuItemData::Action(options.noDictionaryLabel, []() {}));
        } else {
            for (MenuItemData& item : languageItems) {
                items.push_back(std::move(item));
            }
        }
    }

    if (options.showDictionaryActions) {
        items.push_back(MenuItemData::Separator());
        items.push_back(MenuItemData::Action(options.recheckLabel, []() {
            UltraCanvasSpellChecker::Instance().RequestRecheck();
        }));
    }

    return items;
}

MenuItemData UltraCanvasSpellChecker::BuildReplacementListMenuItem() {
    return MenuItemData::Action(Tr("Replacement List..."), []() { ShowSpellReplacementsDialog(); });
}

std::vector<MenuItemData> UltraCanvasSpellChecker::BuildSpellingMenuItems(const SpellingMenuTarget& target) {
    std::vector<MenuItemData> items;
    const auto check = target.check;
    const auto settingsChanged = target.onSettingsChange;
    items.push_back(MenuItemData::Checkbox(Tr("Check spelling"), target.isChecking, [check](bool on) {
        if (check) check(on);
    }));
    MenuItemData correct = MenuItemData::Checkbox(
        Tr("Correct Spelling as You Type"), Instance().GetAutoCorrectOptions().enabled, [settingsChanged](bool on) {
            Instance().SetAutoCorrectEnabled(on);
            if (settingsChanged) settingsChanged();
        });
    correct.enabled = target.isChecking;
    items.push_back(correct);
    items.push_back(BuildReplacementListMenuItem());
    items.push_back(MenuItemData::Separator());

    // Asked for when it opens: until then no dictionary is looked for.
    const bool isChecking = target.isChecking;
    items.push_back(MenuItemData::Submenu(Tr("Dictionary"), [check, isChecking]() {
        std::vector<MenuItemData> languages;
        if (Instance().IsInitialized() || Instance().Initialize()) {
            // Picking a dictionary is how a person says "check my spelling, in
            // this language": it turns checking on.
            languages = BuildLanguageMenuItems(true, [check, isChecking](const std::string& language) {
                if (Instance().SetLanguage(language) && !isChecking && check) check(true);
            });
        }
        if (languages.empty()) {
            MenuItemData none = MenuItemData::Action(Tr("(no dictionaries installed)"), []() {});
            none.enabled = false;
            languages.push_back(none);
        }
        return languages;
    }));
    items.push_back(MenuItemData::Checkbox(
        Tr("Detect Language Automatically"), Instance().GetLanguageDetectionOptions().enabled, [settingsChanged](bool on) {
            SpellLanguageDetectionOptions options = Instance().GetLanguageDetectionOptions();
            options.enabled = on;
            Instance().SetLanguageDetectionOptions(options);
            if (settingsChanged) settingsChanged();
        }));
    MenuItemData recheck = MenuItemData::Action(Tr("Recheck Document"), []() { Instance().RequestRecheck(); });
    recheck.enabled = target.isChecking;
    items.push_back(recheck);
    return items;
}

MenuItemData UltraCanvasSpellChecker::BuildSpellCheckMenu(const SpellMenuOptions& options) {
    // A lambda-provided submenu is rebuilt every time it opens, so the enable
    // check mark and the active-language radio always show live state without
    // the host application having to rebuild its menu bar.
    auto provider = [options]() { return BuildSpellCheckMenuItems(options); };

    if (!options.iconPath.empty()) {
        return MenuItemData::Submenu(options.menuLabel, options.iconPath, provider);
    }
    return MenuItemData::Submenu(options.menuLabel, provider);
}

std::vector<MenuItemData> UltraCanvasSpellChecker::BuildSuggestionMenuItems(
    const SpellError& error,
    std::function<void(const std::string&)> onApply,
    std::function<void()> onRecheck) {

    SpellError alone = error;
    alone.wordBefore.clear();
    alone.wordAfter.clear();
    return BuildCorrectionMenuItems(
        alone,
        [onApply = std::move(onApply)](const SpellError&, const std::string& replacement) {
            if (onApply) onApply(replacement);
        },
        std::move(onRecheck));
}

std::vector<MenuItemData> UltraCanvasSpellChecker::BuildCorrectionMenuItems(
    const SpellError& error,
    std::function<void(const SpellError&, const std::string&)> onApply,
    std::function<void()> onRecheck) {

    UltraCanvasSpellChecker& service = Instance();
    const auto suggest = [&onApply](const SpellError& replaced, const std::string& replacement) {
        return MenuItemData::Action(replacement, [replaced, replacement, onApply]() {
            if (onApply) onApply(replaced, replacement);
        });
    };

    // With the word next to it, the space being in the wrong place: first where
    // that would be corrected without asking, else behind the dictionary's words.
    const std::string language = service.GetLanguage();
    const auto isWord = [&service](const std::string& word) { return service.IsCorrect(word); };
    std::vector<MenuItemData> certain, possible;
    for (const bool isBefore : {true, false}) {
        if ((isBefore ? error.wordBefore : error.wordAfter).empty()) continue;
        const SpellError neighbour = NeighbourOf(error, isBefore);
        const SpellError both = isBefore ? Joined(neighbour, error) : Joined(error, neighbour);
        const std::string& first = isBefore ? neighbour.word : error.word;
        const std::string& second = isBefore ? error.word : neighbour.word;
        const std::string sure = service.LookUpSpaceCorrection(first, second);
        if (!sure.empty()) certain.push_back(suggest(both, sure));
        constexpr size_t kMostPossible = 2;
        for (const SpellCheckSpacing::Repair& repair : SpellCheckSpacing::RepairPair(
                 first, second, language, isWord, SpellCheckSpacing::Certainty::Suggest)) {
            if (repair.text != sure && possible.size() < kMostPossible) possible.push_back(suggest(both, repair.text));
        }
    }

    std::vector<std::string> suggestions = error.suggestions;
    if (suggestions.empty()) {
        suggestions = service.GetSuggestions(error.word, 8);
    }
    const auto putFirst = [&suggestions](const std::string& suggestion) {
        suggestions.erase(std::remove(suggestions.begin(), suggestions.end(), suggestion), suggestions.end());
        suggestions.insert(suggestions.begin(), suggestion);
    };
    if (error.kind == SpellErrorKind::Misspelled) {
        const std::string parted = SpellCheckSpacing::PartWord(error.word, language, isWord, SpellCheckSpacing::Certainty::Correct);
        if (!parted.empty()) putFirst(parted);
    }
    // What the user's own list has for it comes before every guess.
    const std::string replacement = service.GetReplacement(error.word);
    if (!replacement.empty() && replacement != error.word) {
        putFirst(replacement);
    }

    std::vector<MenuItemData> items = std::move(certain);
    for (const std::string& suggestion : suggestions) items.push_back(suggest(error, suggestion));
    for (MenuItemData& item : possible) items.push_back(std::move(item));
    if (items.empty()) items.push_back(MenuItemData::Action(Tr("(no suggestions)"), []() {}));

    items.push_back(MenuItemData::Separator());

    const std::string word = error.word;
    items.push_back(MenuItemData::Action(Tr("Add to Dictionary"),
        [word, onRecheck]() {
            UltraCanvasSpellChecker::Instance().AddToUserDictionary(word);
            if (onRecheck) onRecheck();
        }));

    items.push_back(MenuItemData::Action(Tr("Ignore"),
        [word, onRecheck]() {
            UltraCanvasSpellChecker::Instance().IgnoreWord(word);
            if (onRecheck) onRecheck();
        }));

    // Filled in with the word and the closest suggestion.
    const std::string closest = suggestions.empty() ? std::string() : suggestions.front();
    items.push_back(MenuItemData::Action(Tr("Add to Replacement List..."),
        [word, closest]() { ShowSpellReplacementsDialog(nullptr, word, closest); }));

    return items;
}

} // namespace UltraCanvas
