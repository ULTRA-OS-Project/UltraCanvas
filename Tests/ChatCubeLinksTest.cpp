// Tests/ChatCubeLinksTest.cpp
// Which parts of a message's words ChatCube shows as links, and what each
// opens (Apps/ChatCube/ui/ChatCubeLinks.cpp, FindLinks):
//   - http and https addresses, in any case, and "www." ones (opened with
//     https:// before them);
//   - an address ends at a space, a line break, '<', '>', '"' or '`';
//     sentence punctuation after it (ASCII, or the full-width marks of
//     Chinese and Japanese) and a closing bracket that opens nowhere in it
//     are not part of it, while a balanced one is (Wikipedia's "C_(language)");
//   - none inside a longer word ("xhttp://", "me@www.x.org"), none without a
//     host, no "www." one without a dot after it, and never another scheme
//     (javascript:, file:);
//   - the offsets are bytes into the UTF-8 text, past letters of any script.
// Opens no window.
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "ChatCubeLinks.h"

#include <iostream>
#include <string>
#include <vector>

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

// The links' texts and addresses, "text=url" each, joined by " | ".
static std::string Found(const std::string& text) {
    std::string out;
    for (const TextLink& link : FindLinks(text)) {
        if (!out.empty()) out += " | ";
        out += text.substr(link.begin, link.end - link.begin) + "=" + link.url;
    }
    return out;
}

static void Expect(const std::string& name, const std::string& text, const std::string& expected) {
    const std::string got = Found(text);
    if (got != expected) std::cerr << "      got \"" << got << "\", expected \"" << expected << "\"" << std::endl;
    TEST(name, got == expected);
}

int main() {
    Expect("an https address alone", "https://example.org", "https://example.org=https://example.org");
    Expect("in a sentence, its full stop left out", "See http://example.org/a/b?c=1#d.",
           "http://example.org/a/b?c=1#d=http://example.org/a/b?c=1#d");
    Expect("any case", "HTTPS://Example.ORG/X", "HTTPS://Example.ORG/X=HTTPS://Example.ORG/X");
    Expect("www. opens with https", "go to www.example.org, now",
           "www.example.org=https://www.example.org");
    Expect("two in one message", "https://a.org and https://b.org/x",
           "https://a.org=https://a.org | https://b.org/x=https://b.org/x");
    Expect("brackets around it are the sentence's", "(see https://x.org/a)", "https://x.org/a=https://x.org/a");
    Expect("a balanced bracket is the address's", "https://en.wikipedia.org/wiki/C_(language).",
           "https://en.wikipedia.org/wiki/C_(language)=https://en.wikipedia.org/wiki/C_(language)");
    Expect("ends at a quote, '<' and a line break", "\"https://q.org/x\" <https://r.org>\nhttps://s.org/y\nz",
           "https://q.org/x=https://q.org/x | https://r.org=https://r.org | https://s.org/y=https://s.org/y");
    Expect("Chinese runs into it, its full stop left out",
           "\xE8\xAF\xB7\xE7\x9C\x8Bhttps://example.cn/\xE4\xB8\xAD\xE3\x80\x82",
           "https://example.cn/\xE4\xB8\xAD=https://example.cn/\xE4\xB8\xAD");
    Expect("a closing quotation mark left out", "\xE2\x80\x9Chttps://x.org/q\xE2\x80\x9D",
           "https://x.org/q=https://x.org/q");
    Expect("none inside a longer word", "xhttp://a.org me@www.x.org a-www.b.org", "");
    Expect("none without a host", "http:// https:///path www. www.foo", "");
    Expect("no other scheme", "javascript:alert(1) file:///etc/passwd ftp://x.org mailto:a@b.org", "");
    Expect("nothing in plain words", "Hello, how are you? 3.14 and www", "");

    const std::string umlaut = "Grüße: https://ä.de/ö";
    const std::vector<TextLink> links = FindLinks(umlaut);
    TEST("offsets are bytes into the UTF-8 text",
         links.size() == 1 && umlaut.substr(links[0].begin, links[0].end - links[0].begin) == "https://ä.de/ö" &&
             links[0].end == umlaut.size());

    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount ? 1 : 0;
}
