// Apps/UltraCharMap/core/CharMapText.h
// The text half of UltraCharMap, free of any window: a code point written
// the ways a person pastes it elsewhere (the character, U+20AC, its UTF-8
// and UTF-16 units, an HTML reference), and what the Find box was typed -
// "€", "U+20AC", "20ac", "0x20AC", "&#8364;", "&#x20AC;", "€" - read
// back as a code point. Tests/UltraCharMapTests.cpp pins every form.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace CharMap {

// The highest code point Unicode has; anything above is no character.
constexpr uint32_t kMaxCodePoint = 0x10FFFF;

// Whether a code point can be written as text: in range and not one half of
// a UTF-16 surrogate pair (U+D800 to U+DFFF), which never stands alone.
bool IsEncodable(uint32_t codePoint);

// The character as UTF-8; empty for a code point IsEncodable refuses.
std::string EncodeUtf8(uint32_t codePoint);

// "U+0041", "U+20AC", "U+1F600": four hex digits at least, upper case.
std::string FormatCodePoint(uint32_t codePoint);

// The UTF-8 bytes in hex, "E2 82 AC"; empty when not encodable.
std::string FormatUtf8Bytes(uint32_t codePoint);

// The UTF-16 units in hex, "20AC" or "D83D DE00"; empty when not encodable.
std::string FormatUtf16Units(uint32_t codePoint);

// The HTML numeric reference, "&#x20AC;", and its decimal form, "&#8364;".
std::string FormatHtmlHex(uint32_t codePoint);
std::string FormatHtmlDecimal(uint32_t codePoint);

// What a Find box holds, read as one code point. Leading and trailing
// blanks are ignored. In order:
//   - exactly one character: that character ("A" is U+0041, not hex A);
//   - an HTML reference: "&#8364;", "&#x20AC;" (the semicolon optional);
//   - hex with a prefix: "U+20AC", "u+20ac", "U20AC", "0x20AC", "€",
//     "\U0001F600";
//   - two or more bare hex digits: "20AC", "1f600".
// Nothing for an empty text, a word that is none of these, or a number
// beyond U+10FFFF.
std::optional<uint32_t> ParseCodePointQuery(const std::string& query);

} // namespace CharMap
