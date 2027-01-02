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
// And the word a double-click selects (WordAt): letters and digits of any
// script, '_' and an apostrophe inside a word; a mark alone; a space nothing.
// And what of a message no spell check looks at (PartsNotSpelled): code,
// addresses, @names, #tags, :smileys: and a command at the start.
// Opens no window.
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

    // WordAt: the word under a byte of the text, as text.
    auto word = [](const std::string& text, size_t at) {
        const WordSpan r = WordAt(text, at);
        return r.end > r.begin ? text.substr(r.begin, r.end - r.begin) : std::string();
    };
    auto expectWord = [&](const std::string& name, const std::string& text, size_t at, const std::string& expected) {
        const std::string got = word(text, at);
        if (got != expected) std::cerr << "      got \"" << got << "\", expected \"" << expected << "\"" << std::endl;
        TEST(name, got == expected);
    };
    const std::string hello = "Hello, world_2 again";
    expectWord("a word's first letter", hello, 0, "Hello");
    expectWord("a word's last letter", hello, 4, "Hello");
    expectWord("digits and '_' are the word's", hello, 9, "world_2");
    expectWord("the last word, to the end", hello, hello.size() - 1, "again");
    expectWord("a comma alone", hello, 5, ",");
    expectWord("a space selects nothing", hello, 6, "");
    expectWord("past the end nothing", hello, hello.size(), "");
    expectWord("an apostrophe inside a word", "I don't know", 4, "don't");
    expectWord("on the apostrophe itself", "I don't know", 5, "don't");
    expectWord("a closing quote is no apostrophe", "say 'yes' now", 6, "yes");
    expectWord("a typographic apostrophe", "l\xE2\x80\x99\xC3\xA9t\xC3\xA9 ici", 0,
               "l\xE2\x80\x99\xC3\xA9t\xC3\xA9");
    const std::string german = "Gr\xC3\xBC\xC3\x9F" "e an alle";
    expectWord("umlauts are letters", german, 0, "Gr\xC3\xBC\xC3\x9F" "e");
    expectWord("a byte inside a letter counts as the letter", german, 3, "Gr\xC3\xBC\xC3\x9F" "e");
    expectWord("Cyrillic", "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 \xD0\xBC\xD0\xB8\xD1\x80", 0,
               "\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82");
    // 你好，世界。 - Chinese up to its punctuation; the full-width comma alone.
    const std::string chinese = "\xE4\xBD\xA0\xE5\xA5\xBD\xEF\xBC\x8C\xE4\xB8\x96\xE7\x95\x8C\xE3\x80\x82";
    expectWord("Chinese to its comma", chinese, 3, "\xE4\xBD\xA0\xE5\xA5\xBD");
    expectWord("a full-width comma alone", chinese, 6, "\xEF\xBC\x8C");
    expectWord("Chinese to its full stop", chinese, 9, "\xE4\xB8\x96\xE7\x95\x8C");
    expectWord("an ellipsis alone", "wait\xE2\x80\xA6 ok", 4, "\xE2\x80\xA6");
    expectWord("an emoji alone", "hi \xF0\x9F\x98\x80 there", 3, "\xF0\x9F\x98\x80");
    expectWord("a no-break space selects nothing", "a\xC2\xA0" "b", 1, "");
    expectWord("an address's parts", "see https://example.org/path now", 6, "https");

    // PartsNotSpelled: what a spell check leaves alone, one after another.
    auto expectParts = [](const std::string& name, const std::string& text, const std::string& expected) {
        std::string got;
        for (const WordSpan& part : PartsNotSpelled(text)) {
            if (!got.empty()) got += " | ";
            got += text.substr(part.begin, part.end - part.begin);
        }
        if (got != expected) std::cerr << "      got \"" << got << "\", expected \"" << expected << "\"" << std::endl;
        TEST(name, got == expected);
    };
    expectParts("none in plain words", "Hello, how are you: fine? 50/50 at 12:30", "");
    expectParts("an address", "see https://x.org/abc now", "https://x.org/abc");
    expectParts("code in a line", "run `make all` and `ctest`", "`make all` | `ctest`");
    expectParts("a lone backquote is no code", "it` s\nfine` ok", "");
    expectParts("a fenced block over lines", "so:\n```\nint mian\n```\nok", "```\nint mian\n```");
    expectParts("a fenced block not closed yet", "so ```int mian", "```int mian");
    expectParts("names", "@Serge and @anna.m-k:matrix.org, hi", "@Serge | @anna.m-k:matrix.org");
    expectParts("an e-mail address is no name", "me@home", "");
    expectParts("a tag", "done #standup", "#standup");
    expectParts("a sign alone", "a # b @ c", "");
    expectParts("a smiley by its name", "great :thumbs_up: ok", ":thumbs_up:");
    expectParts("a command, at the start alone", "/join and/or /me", "/join");
    expectParts("umlauts in a name", "@J\xC3\xBCrgen hallo", "@J\xC3\xBCrgen");

    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount ? 1 : 0;
}
