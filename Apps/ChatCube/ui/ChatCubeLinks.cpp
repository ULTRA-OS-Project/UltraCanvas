// Apps/ChatCube/ui/ChatCubeLinks.cpp
// The web addresses in a message's words, the word a double-click selects,
// and the parts that are not spelled (ChatCubeLinks.h).
// Author: UltraCanvas Framework

#include "ChatCubeLinks.h"

#include <algorithm>
#include <cctype>

namespace {

bool StartsWithNoCase(const std::string& text, size_t at, const char* prefix) {
    for (size_t i = 0; prefix[i]; ++i) {
        if (at + i >= text.size()) return false;
        if (std::tolower(static_cast<unsigned char>(text[at + i])) != prefix[i]) return false;
    }
    return true;
}

// A character an address cannot run on past.
bool Ends(unsigned char c) {
    return c <= 0x20 || c == 0x7f || c == '<' || c == '>' || c == '"' || c == '`';
}

// A character that, before "http" or "www.", makes it part of a longer word.
// Not a letter past ASCII: Chinese and Japanese run an address on from the
// words before it ("请看https://...").
bool Joins(unsigned char c) {
    return std::isalnum(c) || c == '@' || c == '.' || c == '_' || c == '-';
}

// Punctuation past ASCII that ends a sentence or a quotation rather than an
// address: the ideographic full stop and comma, full-width brackets and
// marks, closing quotation marks, the ellipsis.
const char* const kWidePunctuation[] = {
    "\xE3\x80\x82", "\xE3\x80\x81", "\xEF\xBC\x8C", "\xEF\xBC\x89", "\xE3\x80\x8D", "\xE3\x80\x8F",
    "\xEF\xBC\x81", "\xEF\xBC\x9F", "\xEF\xBC\x9B", "\xEF\xBC\x9A", "\xE2\x80\xA6", "\xE2\x80\x9D",
    "\xE2\x80\x99", "\xC2\xBB",
};

// The length of the wide punctuation that [from, end) ends with; 0 for none.
size_t WidePunctuationAtEnd(const std::string& text, size_t from, size_t end) {
    for (const char* mark : kWidePunctuation) {
        const std::string m(mark);
        if (end - from > m.size() && text.compare(end - m.size(), m.size(), m) == 0) return m.size();
    }
    return 0;
}

// The host's characters, after the scheme or "www.": up to '/', '?', '#' or
// the end of the address.
std::string HostOf(const std::string& text, size_t from, size_t end) {
    size_t i = from;
    while (i < end && text[i] != '/' && text[i] != '?' && text[i] != '#') ++i;
    return text.substr(from, i - from);
}

// The character at byte `at` (the first of its UTF-8 bytes) and its length
// in bytes. A broken sequence is one byte long.
char32_t CharAt(const std::string& text, size_t at, size_t& length) {
    const unsigned char lead = static_cast<unsigned char>(text[at]);
    size_t n = lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2 : (lead >> 4) == 0xE ? 3 : (lead >> 3) == 0x1E ? 4 : 1;
    if (at + n > text.size()) n = 1;
    char32_t c = n == 1 ? lead : n == 2 ? (lead & 0x1F) : n == 3 ? (lead & 0x0F) : (lead & 0x07);
    for (size_t i = 1; i < n; ++i) {
        const unsigned char next = static_cast<unsigned char>(text[at + i]);
        if ((next & 0xC0) != 0x80) {
            n = 1;
            c = lead;
            break;
        }
        c = (c << 6) | (next & 0x3F);
    }
    length = n;
    return c;
}

// The first byte of the character that ends at byte `at`.
size_t CharBefore(const std::string& text, size_t at) {
    size_t i = at - 1;
    for (int n = 0; n < 3 && i > 0 && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80; ++n) --i;
    return i;
}

bool IsSpace(char32_t c) {
    return c == ' ' || (c >= 0x09 && c <= 0x0D) || c == 0xA0 || (c >= 0x2000 && c <= 0x200B) || c == 0x2028 ||
           c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000 || c == 0xFEFF;
}

bool IsApostrophe(char32_t c) { return c == '\'' || c == 0x2019; }

// A letter or a digit of a word: in ASCII the letters, the digits and '_';
// past it all but spaces, punctuation and symbols (Latin-1's marks, the
// general punctuation, arrows, mathematical and technical signs, shapes,
// CJK and full-width punctuation, emoji).
bool IsWordChar(char32_t c) {
    if (c < 0x80) return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
    if (c <= 0xBF) return c == 0xAA || c == 0xB5 || c == 0xBA;   // ª µ º
    if (c == 0xD7 || c == 0xF7) return false;                     // × ÷
    if (c >= 0x2000 && c <= 0x206F) return false;
    if (c >= 0x2190 && c <= 0x2BFF) return false;
    if (c >= 0x3000 && c <= 0x303F) return false;
    if (c >= 0xFE30 && c <= 0xFE4F) return false;
    if (c == 0xFEFF) return false;
    if ((c >= 0xFF01 && c <= 0xFF0F) || (c >= 0xFF1A && c <= 0xFF20) || (c >= 0xFF3B && c <= 0xFF40) ||
        (c >= 0xFF5B && c <= 0xFF65))
        return false;
    if (c >= 0x1F000 && c <= 0x1FAFF) return false;
    return true;
}

}  // namespace

WordSpan WordAt(const std::string& text, size_t at) {
    if (at >= text.size()) return {text.size(), text.size()};
    // To the first byte of the character `at` is in.
    while (at > 0 && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80) --at;
    size_t length = 0;
    const char32_t c = CharAt(text, at, length);
    // A word character before byte `i` (and one at it, for an apostrophe).
    auto wordBefore = [&](size_t i) {
        if (i == 0) return false;
        size_t n = 0;
        return IsWordChar(CharAt(text, CharBefore(text, i), n));
    };
    auto wordAt = [&](size_t i) {
        if (i >= text.size()) return false;
        size_t n = 0;
        return IsWordChar(CharAt(text, i, n));
    };
    const bool inWord = IsWordChar(c) || (IsApostrophe(c) && wordBefore(at) && wordAt(at + length));
    if (!inWord) {
        if (IsSpace(c)) return {at, at};
        return {at, at + length};
    }
    size_t begin = at;
    while (begin > 0) {
        const size_t prev = CharBefore(text, begin);
        size_t n = 0;
        const char32_t p = CharAt(text, prev, n);
        if (IsWordChar(p) || (IsApostrophe(p) && wordBefore(prev) && wordAt(begin))) begin = prev;
        else break;
    }
    size_t end = at + length;
    while (end < text.size()) {
        size_t n = 0;
        const char32_t e = CharAt(text, end, n);
        if (IsWordChar(e) || (IsApostrophe(e) && wordBefore(end) && wordAt(end + n))) end += n;
        else break;
    }
    return {begin, end};
}

std::vector<TextLink> FindLinks(const std::string& text) {
    std::vector<TextLink> links;
    size_t i = 0;
    while (i < text.size()) {
        size_t prefix = 0;
        bool www = false;
        if (StartsWithNoCase(text, i, "https://")) {
            prefix = 8;
        } else if (StartsWithNoCase(text, i, "http://")) {
            prefix = 7;
        } else if (StartsWithNoCase(text, i, "www.")) {
            prefix = 4;
            www = true;
        }
        if (!prefix || (i > 0 && Joins(static_cast<unsigned char>(text[i - 1])))) {
            ++i;
            continue;
        }
        size_t end = i + prefix;
        while (end < text.size() && !Ends(static_cast<unsigned char>(text[end]))) ++end;
        // Sentence punctuation after it, and closing brackets with no
        // opening one inside it, are the sentence's.
        while (end > i + prefix) {
            if (const size_t wide = WidePunctuationAtEnd(text, i + prefix, end)) {
                end -= wide;
                continue;
            }
            const char last = text[end - 1];
            if (last == '.' || last == ',' || last == ';' || last == ':' || last == '!' || last == '?' ||
                last == '\'') {
                --end;
                continue;
            }
            const char open = last == ')' ? '(' : last == ']' ? '[' : last == '}' ? '{' : 0;
            if (open) {
                int depth = 0;
                for (size_t k = i; k < end; ++k) {
                    if (text[k] == open) ++depth;
                    else if (text[k] == last) --depth;
                }
                if (depth < 0) {
                    --end;
                    continue;
                }
            }
            break;
        }
        const std::string host = HostOf(text, i + prefix, end);
        // A host there must be; after "www." one with a dot of its own
        // ("www.example.org", not "www." or "www.foo").
        const size_t dot = host.find('.');
        const bool valid = !host.empty() && host[0] != '.' &&
                           (!www || (dot != std::string::npos && dot > 0 && dot + 1 < host.size()));
        if (!valid) {
            i = end > i ? end : i + 1;
            continue;
        }
        TextLink link;
        link.begin = i;
        link.end = end;
        link.url = (www ? std::string("https://") : std::string()) + text.substr(i, end - i);
        links.push_back(std::move(link));
        i = end;
    }
    return links;
}

std::vector<WordSpan> PartsNotSpelled(const std::string& text) {
    std::vector<WordSpan> parts;
    for (const TextLink& link : FindLinks(text)) parts.push_back({link.begin, link.end});

    // Where the name that starts at `from` ends: letters, digits and what
    // joins them in an address ("anna.m-k", "user:example.org").
    const auto nameEnd = [&text](size_t from) {
        size_t i = from;
        while (i < text.size()) {
            size_t n = 0;
            const char32_t c = CharAt(text, i, n);
            if (!IsWordChar(c) && c != '.' && c != '-' && c != ':') break;
            i += n;
        }
        return i;
    };
    for (size_t i = 0; i < text.size();) {
        size_t length = 0;
        const char32_t c = CharAt(text, i, length);
        size_t end = i;                                     // of the part that starts here; i: none does
        if (c == '`') {
            if (text.compare(i, 3, "```") == 0) {
                const size_t close = text.find("```", i + 3);
                end = close == std::string::npos ? text.size() : close + 3;
            } else {
                const size_t close = text.find_first_of("`\n", i + 1);
                if (close != std::string::npos && text[close] == '`') end = close + 1;
            }
        } else if (c == '@' || c == '#' || c == ':' || (c == '/' && i == 0)) {
            size_t n = 0;
            const bool joined = i > 0 && IsWordChar(CharAt(text, CharBefore(text, i), n));   // "me@home", "12:30"
            if (!joined && c == ':') {
                size_t k = i + 1;
                while (k < text.size() && (std::isalnum(static_cast<unsigned char>(text[k])) || text[k] == '_' ||
                                           text[k] == '-' || text[k] == '+'))
                    ++k;
                if (k > i + 1 && k < text.size() && text[k] == ':') end = k + 1;
            } else if (!joined) {
                end = nameEnd(i + 1);
                if (end == i + 1) end = i;                  // the sign alone
            }
        }
        if (end > i) {
            parts.push_back({i, end});
            i = end;
        } else {
            i += length;
        }
    }
    std::sort(parts.begin(), parts.end(), [](const WordSpan& a, const WordSpan& b) { return a.begin < b.begin; });
    return parts;
}
