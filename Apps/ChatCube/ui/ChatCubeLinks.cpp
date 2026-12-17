// Apps/ChatCube/ui/ChatCubeLinks.cpp
// The web addresses in a message's words (ChatCubeLinks.h).
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "ChatCubeLinks.h"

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

}  // namespace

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
