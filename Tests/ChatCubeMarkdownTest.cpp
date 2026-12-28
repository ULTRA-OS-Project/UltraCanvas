// Tests/ChatCubeMarkdownTest.cpp
// A message written in Markdown, as ChatCube shows it
// (Apps/ChatCube/ui/ChatCubeMarkdown.cpp, ParseMarkdown / LooksLikeMarkdown):
//   - what reads as Markdown and what stays plain: a heading, a fenced block,
//     a table, a quote, **bold**, `code`, ~~struck~~, a [link](url) or a list
//     of two items do; a lone *word*, snake_case, "C# 2*3" do not;
//   - the words without their marks, and each style where its words are:
//     headings, emphasis (nested too), code, struck words, quotes, rules,
//     lists with their bullets and task boxes, a table's lined-up columns;
//   - links: [label](url) opens only http, https and www.; a bare address is
//     a link, except in code; \ keeps a mark as it is.
// Opens no window.
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework

#include "ChatCubeMarkdown.h"

#include <iostream>
#include <string>

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

// Whether a span of `style` covers exactly the first `words` in the text.
static bool Styled(const MarkdownText& md, const std::string& words, MarkdownStyle style) {
    const size_t at = md.text.find(words);
    if (at == std::string::npos) return false;
    for (const MarkdownSpan& s : md.spans) {
        if (s.style == style && s.begin == at && s.end == at + words.size()) return true;
    }
    return false;
}

static bool AnyStyle(const MarkdownText& md, MarkdownStyle style) {
    for (const MarkdownSpan& s : md.spans) {
        if (s.style == style) return true;
    }
    return false;
}

// The links, "label=url" each, joined by " | ".
static std::string Links(const MarkdownText& md) {
    std::string out;
    for (const TextLink& l : md.links) {
        if (!out.empty()) out += " | ";
        out += md.text.substr(l.begin, l.end - l.begin) + "=" + l.url;
    }
    return out;
}

static void ExpectText(const std::string& name, const std::string& markdown, const std::string& expected) {
    const std::string got = ParseMarkdown(markdown).text;
    if (got != expected) std::cerr << "      got \"" << got << "\", expected \"" << expected << "\"" << std::endl;
    TEST(name, got == expected);
}

static void ExpectLinks(const std::string& name, const std::string& markdown, const std::string& expected) {
    const std::string got = Links(ParseMarkdown(markdown));
    if (got != expected) std::cerr << "      got \"" << got << "\", expected \"" << expected << "\"" << std::endl;
    TEST(name, got == expected);
}

int main() {
    // What reads as Markdown.
    TEST("plain words are no Markdown", !LooksLikeMarkdown("See you at 5, ok?"));
    TEST("a lone *word* is not", !LooksLikeMarkdown("that was *so* good"));
    TEST("a lone _word_ is not", !LooksLikeMarkdown("I _really_ mean it"));
    TEST("snake_case and C# are not", !LooksLikeMarkdown("call my_function_name in C# 2*3"));
    TEST("a single dash line is not", !LooksLikeMarkdown("- one thing only"));
    TEST("a heading is", LooksLikeMarkdown("# Notes\nsome words"));
    TEST("#hashtag is no heading", !LooksLikeMarkdown("#weekend fun"));
    TEST("**bold** is", LooksLikeMarkdown("this is **important**"));
    TEST("`code` is", LooksLikeMarkdown("run `make` first"));
    TEST("a fenced block is", LooksLikeMarkdown("```\nx = 1\n```"));
    TEST("a two-item list is", LooksLikeMarkdown("- milk\n- bread"));
    TEST("a quote is", LooksLikeMarkdown("> as he said"));
    TEST("a link is", LooksLikeMarkdown("[docs](https://example.org)"));
    TEST("a table is", LooksLikeMarkdown("| a | b |\n|---|---|\n| 1 | 2 |"));

    // Headings.
    {
        const MarkdownText md = ParseMarkdown("# Title\n## Part ##\n#### Deep");
        TEST("headings lose their marks", md.text == "Title\nPart\nDeep");
        TEST("# is Heading1", Styled(md, "Title", MarkdownStyle::Heading1));
        TEST("## is Heading2, its closing #s gone", Styled(md, "Part", MarkdownStyle::Heading2));
        TEST("#### is Heading3", Styled(md, "Deep", MarkdownStyle::Heading3));
    }
    // Emphasis.
    {
        const MarkdownText md = ParseMarkdown("a **b** c *d* e __f__ g _h_ i ***j*** k ~~l~~");
        TEST("emphasis loses its marks", md.text == "a b c d e f g h i j k l");
        TEST("**b** bold", Styled(md, "b", MarkdownStyle::Bold));
        TEST("*d* italic", Styled(md, "d", MarkdownStyle::Italic));
        TEST("__f__ bold", Styled(md, "f", MarkdownStyle::Bold));
        TEST("_h_ italic", Styled(md, "h", MarkdownStyle::Italic));
        TEST("***j*** bold", Styled(md, "j", MarkdownStyle::Bold));
        TEST("***j*** italic", Styled(md, "j", MarkdownStyle::Italic));
        TEST("~~l~~ struck", Styled(md, "l", MarkdownStyle::Strike));
    }
    {
        const MarkdownText md = ParseMarkdown("**bold with *italic* inside**");
        TEST("nested: the words", md.text == "bold with italic inside");
        TEST("nested: the bold", Styled(md, "bold with italic inside", MarkdownStyle::Bold));
        TEST("nested: the italic", Styled(md, "italic", MarkdownStyle::Italic));
    }
    ExpectText("snake_case keeps its underscores", "**x** my_var_name", "x my_var_name");
    ExpectText("a spaced * is no emphasis", "**x** 2 * 3 * 4", "x 2 * 3 * 4");
    ExpectText("an unclosed ** stays", "**x** and **y", "x and **y");
    ExpectText("\\ keeps a mark", "**x** \\*not italic\\*", "x *not italic*");
    // Code.
    {
        const MarkdownText md = ParseMarkdown("use `a **b**` now");
        TEST("code: its words as they are", md.text == "use a **b** now");
        TEST("code: styled", Styled(md, "a **b**", MarkdownStyle::Code));
        TEST("code: no bold in it", !AnyStyle(md, MarkdownStyle::Bold));
    }
    ExpectText("double backticks hold one", "``a ` b``", "a ` b");
    {
        const MarkdownText md = ParseMarkdown("Before\n```cpp\nint x = 1;\n  if (x) **y**;\n```\nAfter");
        TEST("block: the words, the fences gone", md.text == "Before\nint x = 1;\n  if (x) **y**;\nAfter");
        TEST("block: styled", Styled(md, "int x = 1;\n  if (x) **y**;", MarkdownStyle::CodeBlock));
        TEST("block: no bold in it", !AnyStyle(md, MarkdownStyle::Bold));
    }
    ExpectText("an unclosed block runs to the end", "```\na\nb", "a\nb");
    // Blocks.
    {
        const MarkdownText md = ParseMarkdown("> one\n> **two**\nthree");
        TEST("quote: the marks gone, an em space before each line",
             md.text == "\xE2\x80\x83one\n\xE2\x80\x83two\nthree");
        TEST("quote: its lines styled", Styled(md, "\xE2\x80\x83one\n\xE2\x80\x83two", MarkdownStyle::Quote));
        TEST("quote: bold in it", Styled(md, "two", MarkdownStyle::Bold));
    }
    {
        const MarkdownText md = ParseMarkdown("- milk\n  - oat\n* bread\n1. first\n2) second\n- [ ] todo\n- [x] done");
        TEST("lists: bullets, numbers, boxes",
             md.text == "\xE2\x80\xA2 milk\n   \xE2\x80\xA2 oat\n\xE2\x80\xA2 bread\n1. first\n2) second\n"
                        "\xE2\x98\x90 todo\n\xE2\x98\x91 done");
        TEST("lists: a bullet is muted", Styled(md, "\xE2\x80\xA2", MarkdownStyle::Muted));
    }
    {
        const MarkdownText md = ParseMarkdown("a\n\n\n\nb\n---\nc");
        TEST("blank lines: one at most, a rule drawn",
             md.text == "a\n\nb\n" + [] { std::string r; for (int i = 0; i < 16; ++i) r += "\xE2\x94\x80"; return r; }() + "\nc");
        TEST("a rule is styled", AnyStyle(md, MarkdownStyle::Rule));
    }
    {
        const MarkdownText md = ParseMarkdown("| Name | Qty |\n|:-----|----:|\n| apple | 3 |\n| **kiwi** | 12 |");
        const std::string bar = " \xE2\x94\x82 ";
        std::string expected = "Name " + bar + "Qty\n";
        for (int i = 0; i < 5; ++i) expected += "\xE2\x94\x80";
        expected += "\xE2\x94\x80\xE2\x94\xBC\xE2\x94\x80";
        for (int i = 0; i < 3; ++i) expected += "\xE2\x94\x80";
        expected += "\napple" + bar + "3\nkiwi " + bar + "12";
        if (md.text != expected) std::cerr << "      got \"" << md.text << "\"" << std::endl;
        TEST("table: the columns lined up", md.text == expected);
        TEST("table: styled", Styled(md, md.text, MarkdownStyle::Table));
        TEST("table: the heading row bold", Styled(md, "Name " + bar + "Qty", MarkdownStyle::Bold));
        TEST("table: bold in a cell", Styled(md, "kiwi", MarkdownStyle::Bold));
    }
    // Links.
    ExpectLinks("a link: its label opens its address", "see [the docs](https://example.org/d) now",
                "the docs=https://example.org/d");
    ExpectLinks("a www. link opens with https", "[x](www.example.org)", "x=https://www.example.org");
    ExpectLinks("javascript: opens nothing", "[click](javascript:alert(1))", "");
    ExpectText("javascript: keeps its label", "[click](javascript:alert(1))", "click");
    ExpectLinks("a bare address is a link", "**x** at https://example.org.", "https://example.org=https://example.org");
    ExpectLinks("no link in code", "`https://example.org`", "");
    ExpectLinks("an autolink", "<https://example.org/a>", "https://example.org/a=https://example.org/a");
    ExpectText("an image: its alt", "![a cat](https://example.org/c.png)", "\xF0\x9F\x96\xBC a cat");
    ExpectLinks("a title is no part of the address", "[a](https://example.org \"Title\")", "a=https://example.org");
    {
        const MarkdownText md = ParseMarkdown("# T\n| a | b |\n|---|---|\n| [x](https://x.org) | y |");
        TEST("a link in a table cell", Links(md) == "x=https://x.org");
    }

    std::cerr << std::endl << testCount << " tests, " << failCount << " failures" << std::endl;
    return failCount == 0 ? 0 : 1;
}
