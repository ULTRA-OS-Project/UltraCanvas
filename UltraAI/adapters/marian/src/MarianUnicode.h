// UltraAI/adapters/marian/src/MarianUnicode.h
// The little of Unicode the Marian adapter needs: reading UTF-8 one
// character at a time, letters' case, and what counts as an emoji.
// Version: 0.3.0 - Japanese and Chinese
// Version: 0.2.0 - small letters and writing UTF-8
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace UltraAI::Marian {

// What DecodeUtf8 answers for bytes that are not UTF-8 (one byte is used).
constexpr char32_t kInvalidCharacter = 0xFFFFFFFF;

// The character at byte `at` of `text`, and how many bytes it takes.
inline char32_t DecodeUtf8(std::string_view text, size_t at, size_t& used) {
    used = at < text.size() ? 1 : 0;
    if (used == 0) return kInvalidCharacter;
    const auto byte = [&](size_t i) { return static_cast<unsigned char>(text[i]); };
    const unsigned char lead = byte(at);
    if (lead < 0x80) return lead;
    size_t length = 0;
    char32_t value = 0;
    if ((lead & 0xE0) == 0xC0)      { length = 2; value = lead & 0x1F; }
    else if ((lead & 0xF0) == 0xE0) { length = 3; value = lead & 0x0F; }
    else if ((lead & 0xF8) == 0xF0) { length = 4; value = lead & 0x07; }
    else return kInvalidCharacter;
    if (length > text.size() - at) return kInvalidCharacter;
    for (size_t i = 1; i < length; ++i) {
        if ((byte(at + i) & 0xC0) != 0x80) return kInvalidCharacter;
        value = (value << 6) | (byte(at + i) & 0x3F);
    }
    // Too long a spelling, a surrogate, or past the last character.
    if ((length == 2 && value < 0x80) || (length == 3 && value < 0x800) ||
        (length == 4 && value < 0x10000) || (value >= 0xD800 && value <= 0xDFFF) ||
        value > 0x10FFFF) return kInvalidCharacter;
    used = length;
    return value;
}

inline void AppendUtf8(std::string& out, char32_t c) {
    if (c < 0x80) {
        out += static_cast<char>(c);
        return;
    }
    if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
    } else {
        if (c < 0x10000) {
            out += static_cast<char>(0xE0 | (c >> 12));
        } else {
            out += static_cast<char>(0xF0 | (c >> 18));
            out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
        }
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
    }
    out += static_cast<char>(0x80 | (c & 0x3F));
}

// Small letters of the Latin, Greek and Cyrillic alphabets.
inline bool IsSmallLetter(char32_t c) {
    if (c >= 'a' && c <= 'z') return true;
    if (c >= 0xDF && c <= 0xFF) return c != 0xF7;
    if (c >= 0x100 && c <= 0x17F) {
        // Pairs of a capital and its small letter; which of the two is odd
        // changes at U+0139 and back at U+014A, and again at U+0179.
        const bool capitalIsOdd = (c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E);
        return capitalIsOdd ? c % 2 == 0 : c % 2 == 1;
    }
    if (c >= 0x1E00 && c <= 0x1EFF) return c % 2 == 1;             // Vietnamese
    if (c == 0x1A1 || c == 0x1B0) return true;                      // its o and u with a horn
    return (c >= 0x430 && c <= 0x45F) || (c >= 0x3AC && c <= 0x3CE && c != 0x3B0) || c == 0x390 || c == 0x3B0;
}

// The small letter of a capital, in the same alphabets; any other character
// as it is.
inline char32_t SmallLetter(char32_t c) {
    if (c < 0x80) return c >= 'A' && c <= 'Z' ? c + 32 : c;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    if (c == 0x130) return 'i';
    if (c == 0x178) return 0xFF;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return c % 2 == 1 ? c + 1 : c;
    if ((c >= 0x100 && c <= 0x177) || (c >= 0x218 && c <= 0x21B) || c == 0x490) return c % 2 == 0 ? c + 1 : c;
    if (c == 0x1A0 || c == 0x1AF) return c + 1;
    if (c == 0x386) return 0x3AC;
    if (c >= 0x388 && c <= 0x38A) return c + 37;
    if (c == 0x38C) return 0x3CC;
    if (c == 0x38E || c == 0x38F) return c + 63;
    if (c >= 0x391 && c <= 0x3AB && c != 0x3A2) return c + 32;
    if (c >= 0x410 && c <= 0x42F) return c + 32;
    if (c >= 0x400 && c <= 0x40F) return c + 80;
    if (c >= 0x1E00 && c <= 0x1EFF && c != 0x1E9E) return c % 2 == 0 && (c < 0x1E96 || c > 0x1E9F) ? c + 1 : c;
    return c;
}

// What Japanese and Chinese are written with: the two kana, and Chinese
// characters. No spaces stand between words, nor after a sentence.
inline bool IsKana(char32_t c) { return (c >= 0x3041 && c <= 0x3096) || (c >= 0x30A1 && c <= 0x30FA) || (c >= 0xFF66 && c <= 0xFF9F); }
inline bool IsHan(char32_t c) {
    return (c >= 0x3400 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0x20000 && c <= 0x3FFFF) || c == 0x3005;
}
inline bool IsEastAsian(char32_t c) { return IsKana(c) || IsHan(c); }
// And their punctuation: "。", "，", "「", the full-width "？".
inline bool IsEastAsianMark(char32_t c) {
    return (c >= 0x3001 && c <= 0x301F && c != 0x3005) || c == 0x30FB || c == 0x30FC || (c >= 0xFF01 && c <= 0xFF0F) ||
           (c >= 0xFF1A && c <= 0xFF20) || (c >= 0xFF3B && c <= 0xFF40) || (c >= 0xFF5B && c <= 0xFF65);
}

// Letters, and the signs that are written on and around them: the vowels of
// Arabic, Hebrew, Hindi and Thai.
inline bool IsLetter(char32_t c) {
    return IsSmallLetter(c) || (c >= 'A' && c <= 'Z') ||
           (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7) ||
           (c >= 0x370 && c <= 0x52F && c != 0x37E && c != 0x387) ||
           (c >= 0x591 && c <= 0x5F2 && c != 0x5BE && c != 0x5C0 && c != 0x5C3 && c != 0x5C6) ||
           (c >= 0x620 && c <= 0x65F) || (c >= 0x66E && c <= 0x6D3) || (c >= 0x750 && c <= 0x77F) ||
           (c >= 0x900 && c <= 0x963) || (c >= 0x971 && c <= 0x97F) ||
           (c >= 0xE01 && c <= 0xE3A) || (c >= 0xE40 && c <= 0xE4E) ||
           (c >= 0x1100 && c <= 0x11FF) || (c >= 0x3131 && c <= 0x318E) || (c >= 0xAC00 && c <= 0xD7A3) ||
           (c >= 0x1E00 && c <= 0x1FFF) || IsEastAsian(c);
}

inline bool IsDigit(char32_t c) { return c >= '0' && c <= '9'; }

// Emoji and the pictures and symbols written like them, with what joins them
// into one (skin tones, the zero-width joiner, the variation selector).
inline bool IsEmoji(char32_t c) {
    return (c >= 0x1F000 && c <= 0x1FAFF) || (c >= 0x2600 && c <= 0x27BF) ||
           (c >= 0x2B00 && c <= 0x2BFF) || (c >= 0x2300 && c <= 0x23FF) ||
           (c >= 0xE0020 && c <= 0xE007F) || c == 0xFE0F || c == 0x200D || c == 0x20E3;
}

} // namespace UltraAI::Marian
