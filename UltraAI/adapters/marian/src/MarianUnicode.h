// UltraAI/adapters/marian/src/MarianUnicode.h
// The little of Unicode the Marian adapter needs: reading UTF-8 one
// character at a time, letters' case, and what counts as an emoji.
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module
#pragma once

#include <cstddef>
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

// Small letters of the Latin and Cyrillic alphabets.
inline bool IsSmallLetter(char32_t c) {
    if (c >= 'a' && c <= 'z') return true;
    if (c >= 0xDF && c <= 0xFF) return c != 0xF7;
    if (c >= 0x100 && c <= 0x17F) {
        // Pairs of a capital and its small letter; which of the two is odd
        // changes at U+0139 and back at U+014A, and again at U+0179.
        const bool capitalIsOdd = (c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E);
        return capitalIsOdd ? c % 2 == 0 : c % 2 == 1;
    }
    return c >= 0x430 && c <= 0x45F;
}

inline bool IsLetter(char32_t c) {
    return IsSmallLetter(c) || (c >= 'A' && c <= 'Z') ||
           (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7) ||
           (c >= 0x370 && c <= 0x52F);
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
