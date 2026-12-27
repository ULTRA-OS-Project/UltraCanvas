// Apps/UltraCharMap/core/CharMapText.cpp
// See CharMapText.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "CharMapText.h"

#include <vector>

namespace CharMap {

namespace {

// Upper-case hex, at least `minDigits` long. Written out by hand rather than
// through a stream or printf, so no locale can group or reword it.
std::string Hex(uint32_t value, int minDigits) {
    static const char kDigits[] = "0123456789ABCDEF";
    std::string out;
    do {
        out.insert(out.begin(), kDigits[value & 0xF]);
        value >>= 4;
    } while (value != 0);
    while (static_cast<int>(out.size()) < minDigits) out.insert(out.begin(), '0');
    return out;
}

std::string Decimal(uint32_t value) {
    std::string out;
    do {
        out.insert(out.begin(), static_cast<char>('0' + value % 10));
        value /= 10;
    } while (value != 0);
    return out;
}

int HexDigitValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// The whole of `digits` as a number in `base` (10 or 16); nothing when it
// is empty, holds anything else, or passes the last code point.
std::optional<uint32_t> ParseNumber(const std::string& digits, int base) {
    if (digits.empty() || digits.size() > 8) return std::nullopt;
    uint32_t value = 0;
    for (char c : digits) {
        const int d = base == 16 ? HexDigitValue(c) : (c >= '0' && c <= '9' ? c - '0' : -1);
        if (d < 0) return std::nullopt;
        value = value * static_cast<uint32_t>(base) + static_cast<uint32_t>(d);
        if (value > kMaxCodePoint) return std::nullopt;
    }
    return value;
}

std::string Trim(const std::string& text) {
    const char* blanks = " \t\r\n";
    const size_t first = text.find_first_not_of(blanks);
    if (first == std::string::npos) return std::string();
    const size_t last = text.find_last_not_of(blanks);
    return text.substr(first, last - first + 1);
}

bool StartsWithNoCase(const std::string& text, const std::string& prefix) {
    if (text.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i) {
        char a = text[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (a != prefix[i]) return false;
    }
    return true;
}

// The one code point `text` is, when it is exactly one well-formed UTF-8
// sequence.
std::optional<uint32_t> SingleCharacter(const std::string& text) {
    if (text.empty()) return std::nullopt;
    const auto lead = static_cast<unsigned char>(text[0]);
    size_t length = 0;
    uint32_t value = 0;
    if (lead < 0x80) { length = 1; value = lead; }
    else if ((lead & 0xE0) == 0xC0) { length = 2; value = lead & 0x1F; }
    else if ((lead & 0xF0) == 0xE0) { length = 3; value = lead & 0x0F; }
    else if ((lead & 0xF8) == 0xF0) { length = 4; value = lead & 0x07; }
    else return std::nullopt;
    if (text.size() != length) return std::nullopt;
    for (size_t i = 1; i < length; ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if ((c & 0xC0) != 0x80) return std::nullopt;
        value = (value << 6) | (c & 0x3F);
    }
    // Overlong forms and surrogates are not characters.
    static const uint32_t kLeast[] = {0, 0, 0x80, 0x800, 0x10000};
    if (value < kLeast[length] || !IsEncodable(value)) return std::nullopt;
    return value;
}

} // namespace

bool IsEncodable(uint32_t codePoint) {
    return codePoint <= kMaxCodePoint && (codePoint < 0xD800 || codePoint > 0xDFFF);
}

std::string EncodeUtf8(uint32_t cp) {
    std::string out;
    if (!IsEncodable(cp)) return out;
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
    return out;
}

std::string FormatCodePoint(uint32_t codePoint) {
    return "U+" + Hex(codePoint, 4);
}

std::string FormatUtf8Bytes(uint32_t codePoint) {
    std::string out;
    for (char byte : EncodeUtf8(codePoint)) {
        if (!out.empty()) out += ' ';
        out += Hex(static_cast<unsigned char>(byte), 2);
    }
    return out;
}

std::string FormatUtf16Units(uint32_t codePoint) {
    if (!IsEncodable(codePoint)) return std::string();
    if (codePoint < 0x10000) return Hex(codePoint, 4);
    const uint32_t v = codePoint - 0x10000;
    return Hex(0xD800 + (v >> 10), 4) + " " + Hex(0xDC00 + (v & 0x3FF), 4);
}

std::string FormatHtmlHex(uint32_t codePoint) {
    return "&#x" + Hex(codePoint, 1) + ";";
}

std::string FormatHtmlDecimal(uint32_t codePoint) {
    return "&#" + Decimal(codePoint) + ";";
}

std::optional<uint32_t> ParseCodePointQuery(const std::string& rawQuery) {
    const std::string query = Trim(rawQuery);
    if (query.empty()) return std::nullopt;

    if (auto single = SingleCharacter(query)) return single;

    // An HTML reference: &#8364; or &#x20AC;
    if (StartsWithNoCase(query, "&#")) {
        std::string body = query.substr(2);
        if (!body.empty() && body.back() == ';') body.pop_back();
        if (StartsWithNoCase(body, "x")) return ParseNumber(body.substr(1), 16);
        return ParseNumber(body, 10);
    }

    for (const char* prefix : {"u+", "0x", "\\u", "u"}) {
        const std::string p(prefix);
        if (StartsWithNoCase(query, p)) return ParseNumber(query.substr(p.size()), 16);
    }

    // Bare hex: two digits at least, so a lone "7" stays the character 7
    // (handled above) and "ab" reads as U+00AB.
    if (query.size() >= 2) return ParseNumber(query, 16);
    return std::nullopt;
}

} // namespace CharMap
