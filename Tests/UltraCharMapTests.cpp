// Tests/UltraCharMapTests.cpp
// UltraCharMap's text half (Apps/UltraCharMap/core/CharMapText), headless:
//
//   - a code point written as UTF-8, as U+XXXX, as its UTF-8 bytes and its
//     UTF-16 units (a surrogate pair above the Basic Multilingual Plane),
//     and as HTML references; a surrogate or a number past U+10FFFF is no
//     character and writes as nothing;
//   - what the Find box takes, read back: one character (an ASCII letter is
//     the letter, not a hex digit; a four-byte emoji), U+20AC in its
//     spellings, 0x, \u, bare hex, &#8364; and &#x20AC;, with blanks around;
//     and what it refuses: an empty box, a word, a number past U+10FFFF, an
//     overlong UTF-8 sequence.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "core/CharMapText.h"

#include <cstdio>
#include <optional>
#include <string>

using namespace CharMap;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL: %s\n", what.c_str());
    }
}

void Equal(const std::string& got, const std::string& want, const std::string& what) {
    Check(got == want, what + ": got \"" + got + "\", want \"" + want + "\"");
}

void Parses(const std::string& query, std::optional<uint32_t> want) {
    const std::optional<uint32_t> got = ParseCodePointQuery(query);
    const auto show = [](std::optional<uint32_t> v) {
        return v ? FormatCodePoint(*v) : std::string("nothing");
    };
    Check(got == want, "\"" + query + "\" reads as " + show(got) + ", want " + show(want));
}

} // namespace

int main() {
    // ----- Writing a code point -----
    Equal(EncodeUtf8(U'A'), "A", "UTF-8 of A");
    Equal(EncodeUtf8(0xE9), "\xC3\xA9", "UTF-8 of e acute");
    Equal(EncodeUtf8(0x20AC), "\xE2\x82\xAC", "UTF-8 of the euro sign");
    Equal(EncodeUtf8(0x1F600), "\xF0\x9F\x98\x80", "UTF-8 of an emoji");
    Equal(EncodeUtf8(0xD800), "", "a lone surrogate writes as nothing");
    Equal(EncodeUtf8(0x110000), "", "past U+10FFFF writes as nothing");

    Equal(FormatCodePoint(0x41), "U+0041", "U+ of A");
    Equal(FormatCodePoint(0x20AC), "U+20AC", "U+ of the euro sign");
    Equal(FormatCodePoint(0x1F600), "U+1F600", "U+ of an emoji");

    Equal(FormatUtf8Bytes(0x20AC), "E2 82 AC", "UTF-8 bytes of the euro sign");
    Equal(FormatUtf8Bytes(0x41), "41", "UTF-8 bytes of A");
    Equal(FormatUtf16Units(0x20AC), "20AC", "UTF-16 of the euro sign");
    Equal(FormatUtf16Units(0x1F600), "D83D DE00", "UTF-16 of an emoji is a surrogate pair");
    Equal(FormatUtf16Units(0xDC00), "", "UTF-16 of a lone surrogate");

    Equal(FormatHtmlHex(0x20AC), "&#x20AC;", "HTML hex reference");
    Equal(FormatHtmlDecimal(0x20AC), "&#8364;", "HTML decimal reference");
    Equal(FormatHtmlDecimal(0), "&#0;", "HTML decimal reference of zero");

    Check(IsEncodable(0x10FFFF), "U+10FFFF is a character");
    Check(!IsEncodable(0xDFFF), "U+DFFF is half a pair");

    // ----- Reading the Find box -----
    Parses("A", 0x41);              // the letter, not hex A
    Parses("7", 0x37);              // the digit, not U+0007
    Parses("\xE2\x82\xAC", 0x20AC); // the euro sign itself
    Parses("\xF0\x9F\x98\x80", 0x1F600);
    Parses("  \xE2\x82\xAC  ", 0x20AC);
    Parses("U+20AC", 0x20AC);
    Parses("u+20ac", 0x20AC);
    Parses("U20AC", 0x20AC);
    Parses("0x20AC", 0x20AC);
    Parses("\\u20AC", 0x20AC);
    Parses("\\U0001F600", 0x1F600);
    Parses("20AC", 0x20AC);
    Parses("1f600", 0x1F600);
    Parses("ab", 0xAB);
    Parses("&#8364;", 0x20AC);
    Parses("&#8364", 0x20AC);
    Parses("&#x20AC;", 0x20AC);
    Parses("&#X20ac;", 0x20AC);

    Parses("", std::nullopt);
    Parses("   ", std::nullopt);
    Parses("euro", std::nullopt);
    Parses("umlaut", std::nullopt);
    Parses("U+", std::nullopt);
    Parses("U+110000", std::nullopt);
    Parses("FFFFFFFFF", std::nullopt);
    Parses("&#;", std::nullopt);
    Parses("\xC0\x81", std::nullopt);   // an overlong form of U+0001

    if (failures == 0) std::printf("UltraCharMapTests: all passed\n");
    return failures == 0 ? 0 : 1;
}
