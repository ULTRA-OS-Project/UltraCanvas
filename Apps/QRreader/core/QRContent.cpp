// Apps/QRreader/core/QRContent.cpp
// See QRContent.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "QRContent.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace QRreader {

namespace {

constexpr std::string_view kReplacement = "\xEF\xBF\xBD";   // U+FFFD

// ASCII only, whatever the locale: these are addresses, not words.
char LowerChar(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
bool IsLetter(char c) { return LowerChar(c) >= 'a' && LowerChar(c) <= 'z'; }
bool IsDigit(char c) { return c >= '0' && c <= '9'; }
bool IsBlank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

std::string Lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = LowerChar(c);
    return out;
}

bool StartsWithWord(std::string_view text, std::string_view lowerPrefix) {
    return text.size() >= lowerPrefix.size() && Lower(text.substr(0, lowerPrefix.size())) == lowerPrefix;
}

std::string_view Trim(std::string_view text) {
    while (!text.empty() && IsBlank(text.front())) text.remove_prefix(1);
    while (!text.empty() && IsBlank(text.back())) text.remove_suffix(1);
    return text;
}

// The character at `at` and how many bytes it takes; 0 bytes when what
// stands there is not UTF-8.
std::size_t DecodeAt(std::string_view text, std::size_t at, std::uint32_t& codePoint) {
    const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    const unsigned char first = byte(at);
    std::size_t length = 0;
    std::uint32_t lowest = 0;
    if (first < 0x80) { codePoint = first; return 1; }
    if (first >= 0xC2 && first <= 0xDF) { length = 2; codePoint = first & 0x1Fu; lowest = 0x80; }
    else if (first >= 0xE0 && first <= 0xEF) { length = 3; codePoint = first & 0x0Fu; lowest = 0x800; }
    else if (first >= 0xF0 && first <= 0xF4) { length = 4; codePoint = first & 0x07u; lowest = 0x10000; }
    else return 0;
    if (at + length > text.size()) return 0;
    for (std::size_t i = 1; i < length; ++i) {
        if ((byte(at + i) & 0xC0) != 0x80) return 0;
        codePoint = (codePoint << 6) | (byte(at + i) & 0x3Fu);
    }
    if (codePoint < lowest || codePoint > 0x10FFFF || (codePoint >= 0xD800 && codePoint <= 0xDFFF)) return 0;
    return length;
}

// Marks that turn the reading direction around: with one, an address can be
// shown as another than it is.
bool TurnsReadingDirection(std::uint32_t c) {
    return c == 0x061C || c == 0x200E || c == 0x200F || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069);
}

struct CleanText {
    std::string text;
    bool misleading = false;   // it held marks that turn the reading direction
};

// Valid UTF-8 without what cannot be shown: a code may hold any bytes, and
// a picture misread as a code holds just that.
CleanText Clean(const std::string& data) {
    CleanText out;
    for (std::size_t at = 0; at < data.size();) {
        std::uint32_t c = 0;
        const std::size_t length = DecodeAt(data, at, c);
        const bool control = length > 0 && (c < 0x20 || (c >= 0x7F && c < 0xA0)) && !(length == 1 && IsBlank(data[at]));
        if (length == 0 || control) out.text += kReplacement;
        else out.text.append(data, at, length);
        if (length > 0 && TurnsReadingDirection(c)) out.misleading = true;
        at += length == 0 ? 1 : length;
    }
    out.text = std::string(Trim(out.text));
    return out;
}

bool HasBlank(std::string_view text) {
    for (char c : text)
        if (IsBlank(c)) return true;
    return false;
}

// As it goes into an address's query: everything but the letters, digits
// and marks that stand for themselves is written as %XX.
std::string Escaped(std::string_view text) {
    static const char* const kDigits = "0123456789ABCDEF";
    std::string out;
    for (char c : text) {
        if (IsLetter(c) || IsDigit(c) || c == '-' || c == '.' || c == '_' || c == '~') {
            out += c;
        } else {
            const unsigned char byte = static_cast<unsigned char>(c);
            out += '%';
            out += kDigits[byte >> 4];
            out += kDigits[byte & 15];
        }
    }
    return out;
}

// ----- Web -----

// A web address whose site is `rest` up to its first "/", "\", "?" or "#",
// as a browser reads it; false when that is no site.
bool ReadWebAddress(std::string_view scheme, std::string_view rest, QRContent& content) {
    while (!rest.empty() && (rest.front() == '/' || rest.front() == '\\')) rest.remove_prefix(1);
    const std::size_t end = std::min(rest.find_first_of("/\\?#"), rest.size());
    const std::string_view authority = rest.substr(0, end);
    const std::size_t at = authority.rfind('@');
    const std::string_view site = at == std::string_view::npos ? authority : authority.substr(at + 1);
    if (site.empty() || site.front() == ':' || site.front() == '.') return false;
    if (authority.find_first_of(" \t\r\n<>\"'`^|{}") != std::string_view::npos) return false;
    if (authority.find(kReplacement) != std::string_view::npos) return false;

    std::string address = Lower(scheme) + "://" + std::string(authority);
    bool inPath = true;
    for (char c : rest.substr(end)) {
        if (c == '?' || c == '#') inPath = false;
        if (c == '\t' || c == '\r' || c == '\n') return false;
        if (c == ' ') address += "%20";
        // A browser takes "\" for "/" here and other programs do not; written
        // as "/" they all agree on where the site ends.
        else if (c == '\\' && inPath) address += '/';
        else address += c;
    }
    content.kind = QRContentKind::Link;
    content.title = Lower(site);
    content.address = address;
    return true;
}

// "example.com/menu": a name with a dot and letters at its end, and a path.
bool LooksLikeSiteWithPath(std::string_view text) {
    const std::size_t slash = text.find('/');
    if (slash == std::string_view::npos) return false;
    const std::string_view site = text.substr(0, slash);
    const std::size_t dot = site.rfind('.');
    if (dot == std::string_view::npos || dot == 0 || site.size() - dot - 1 < 2) return false;
    for (char c : site.substr(dot + 1))
        if (!IsLetter(c)) return false;
    char before = '.';
    for (char c : site) {
        if (!IsLetter(c) && !IsDigit(c) && c != '-' && c != '.') return false;
        if (c == '.' && before == '.') return false;
        before = c;
    }
    return true;
}

bool ReadWeb(std::string_view text, QRContent& content) {
    // How some codes mark a bookmark: "URL:https://...", "URLTO:Title:https://..."
    if (StartsWithWord(text, "urlto:")) {
        const std::string_view rest = text.substr(6);
        const std::size_t colon = rest.find(':');
        if (colon != std::string_view::npos) text = Trim(rest.substr(colon + 1));
    } else if (StartsWithWord(text, "url:")) {
        text = Trim(text.substr(4));
    }
    if (StartsWithWord(text, "https:")) return ReadWebAddress("https", text.substr(6), content);
    if (StartsWithWord(text, "http:")) return ReadWebAddress("http", text.substr(5), content);
    if (HasBlank(text)) return false;
    if (StartsWithWord(text, "www.") || LooksLikeSiteWithPath(text)) return ReadWebAddress("https", text, content);
    return false;
}

// The first web address inside a longer text: the site on a business card,
// "Table 5: https://...".
bool ReadWebInside(std::string_view text, QRContent& content) {
    const std::string lower = Lower(text);
    for (std::size_t at = lower.find("http"); at != std::string::npos; at = lower.find("http", at + 4)) {
        const std::string_view found = text.substr(at);
        if (!StartsWithWord(found, "http://") && !StartsWithWord(found, "https://")) continue;
        // Only one that stands by itself, not a part of another address
        // ("otpauth://...&image=https://...").
        if (at > 0 && !IsBlank(text[at - 1]) &&
            std::string_view(":;,(<[\"'").find(text[at - 1]) == std::string_view::npos) continue;
        std::string_view link = found.substr(0, found.find_first_of(" \t\r\n<>\""));
        while (!link.empty() && std::string_view(".,;:!?)]}'*").find(link.back()) != std::string_view::npos)
            link.remove_suffix(1);
        const std::size_t colon = link.find(':');
        // A site with no dot in it is where a broken address was cut off
        QRContent there;
        if (colon == std::string_view::npos || !ReadWebAddress(link.substr(0, colon), link.substr(colon + 1), there) ||
            there.title.find('.') == std::string::npos) continue;
        there.text = std::move(content.text);
        content = std::move(there);
        return true;
    }
    return false;
}

// ----- Mail -----

bool LooksLikeMailAddress(std::string_view text) {
    const std::size_t at = text.find('@');
    if (at == std::string_view::npos || at == 0 || text.find('@', at + 1) != std::string_view::npos) return false;
    const std::string_view site = text.substr(at + 1);
    const std::size_t dot = site.find('.');
    return dot != std::string_view::npos && dot != 0 && site.back() != '.' &&
           text.find_first_of(" \t\r\n<>\"'`\\/:;,?&%()[]{}|^=") == std::string_view::npos;
}

// The value of "KEY:value;" in a MATMSG text, with "\" before a character
// that would end it.
std::string MatMsgField(std::string_view text, std::string_view key) {
    std::size_t at = 0;
    while (at < text.size()) {
        const bool here = text.substr(at, key.size()) == key;
        std::string value;
        std::size_t i = here ? at + key.size() : at;
        for (; i < text.size() && text[i] != ';'; ++i) {
            if (text[i] == '\\' && i + 1 < text.size()) ++i;
            value += text[i];
        }
        if (here) return value;
        at = i + 1;
    }
    return {};
}

bool ReadMail(std::string_view text, QRContent& content) {
    std::string to, query;
    const auto add = [&query](std::string_view name, const std::string& escaped) {
        if (escaped.empty()) return;
        query += query.empty() ? '?' : '&';
        query += std::string(name) + "=" + escaped;
    };
    if (StartsWithWord(text, "mailto:")) {
        const std::string_view rest = text.substr(7);
        const std::size_t mark = rest.find('?');
        to = std::string(Trim(rest.substr(0, mark)));
        // Subject, text and who else gets it. Nothing more is handed on: a
        // mail program may know "attach", and that is for its owner to do.
        std::string_view fields = mark == std::string_view::npos ? std::string_view() : rest.substr(mark + 1);
        while (!fields.empty()) {
            const std::string_view field = fields.substr(0, fields.find('&'));
            fields.remove_prefix(std::min(fields.size(), field.size() + 1));
            const std::size_t equals = field.find('=');
            if (equals == std::string_view::npos) continue;
            const std::string name = Lower(field.substr(0, equals));
            if (name != "subject" && name != "body" && name != "cc" && name != "bcc") continue;
            std::string value;
            for (char c : field.substr(equals + 1)) value += IsBlank(c) ? Escaped(std::string_view(&c, 1)) : std::string(1, c);
            add(name, value);
        }
    } else if (StartsWithWord(text, "matmsg:")) {
        const std::string_view fields = text.substr(7);
        to = MatMsgField(fields, "TO:");
        add("subject", Escaped(MatMsgField(fields, "SUB:")));
        add("body", Escaped(MatMsgField(fields, "BODY:")));
    } else {
        to = std::string(text);
    }
    if (!LooksLikeMailAddress(to)) return false;
    content.kind = QRContentKind::EmailAddress;
    content.title = to;
    content.address = "mailto:" + to + query;
    return true;
}

// ----- Phone -----

bool ReadPhone(std::string_view text, QRContent& content) {
    std::string_view rest, scheme;
    for (std::string_view prefix : {"tel:", "sms:", "smsto:"}) {
        if (!StartsWithWord(text, prefix)) continue;
        rest = text.substr(prefix.size());
        scheme = prefix == "tel:" ? "tel:" : "sms:";
        break;
    }
    if (scheme.empty()) return false;
    // "smsto:number:what to write", "sms:number?body=...": the number alone
    // is kept, the words stand in the text.
    const std::string_view number = Trim(rest.substr(0, rest.find_first_of(":?;,")));
    std::string dialled;
    int digits = 0;
    for (char c : number) {
        if (IsDigit(c)) ++digits;
        if (IsDigit(c) || c == '*' || (c == '+' && dialled.empty())) dialled += c;
        else if (c != ' ' && c != '-' && c != '.' && c != '(' && c != ')' && c != '/') return false;
    }
    if (digits < 2) return false;
    content.kind = QRContentKind::PhoneNumber;
    content.title = std::string(number);
    content.address = std::string(scheme) + dialled;
    return true;
}

} // namespace

QRContent ReadQRContent(const std::string& data) {
    const CleanText clean = Clean(data);
    QRContent content;
    content.text = clean.text;
    // A text made to be read as another is shown, never opened.
    if (clean.misleading || clean.text.empty()) return content;
    if (ReadWeb(clean.text, content)) return content;
    if (ReadMail(clean.text, content)) return content;
    if (ReadPhone(clean.text, content)) return content;
    ReadWebInside(clean.text, content);
    return content;
}

} // namespace QRreader
