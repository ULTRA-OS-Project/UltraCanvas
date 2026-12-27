// Apps/ChatCube/ui/ChatCubeMarkdown.h
// A message written in Markdown - pasted from a document or an assistant's
// answer - shown formatted: its words without the marks, and where each
// style lies in them.
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework
#pragma once

#include "ChatCubeLinks.h"

#include <cstddef>
#include <string>
#include <vector>

// How a part of the words is shown.
enum class MarkdownStyle {
    Bold,
    Italic,
    Strike,
    Code,         // `code` in a line: in the fixed-width font, on a shade
    CodeBlock,    // a fenced block (```): fixed-width, on a shade the width of the bubble
    Heading1,     // "# ": larger and bold
    Heading2,     // "## "
    Heading3,     // "### " and deeper: bold
    Quote,        // "> ": each line after an em space, where a bar is drawn; the ink muted
    Rule,         // "---": a line across
    Table,        // a pipe table: its cells lined up in the fixed-width font
    Muted         // a mark that stays, in the muted ink (a list's bullet, a table's lines)
};

// One styled part: the words' bytes [begin, end).
struct MarkdownSpan {
    size_t begin = 0;
    size_t end = 0;
    MarkdownStyle style = MarkdownStyle::Bold;
};

// A Markdown text as it is shown.
struct MarkdownText {
    std::string text;                   // the words, without the marks
    std::vector<MarkdownSpan> spans;    // in the order they were found; they may nest
    std::vector<TextLink> links;        // [label](https://...) and bare addresses, in order
    // Whether it reads as Markdown: a heading, a fenced block, a table, a
    // quote, **bold**, `code`, ~~struck~~ or a [link](url), or a list of two
    // items or more. A lone *word* or _word_ is not enough - it is a chat's
    // own emphasis, or a sigh - nor is a number in a sentence.
    bool markdown = false;
};

// `markdown` read: blocks (headings, fenced code, quotes, lists, task boxes,
// pipe tables, rules) and, in their lines, **bold**, __bold__, *italic*,
// _italic_, ***both***, ~~struck~~, `code`, [label](url), ![alt](url) and
// <https://...>, with \ before a mark keeping it. A link opens only http and
// https (and www.); any other scheme leaves its label alone. A bare address
// in the words is a link as in FindLinks, except inside code.
MarkdownText ParseMarkdown(const std::string& markdown);

// Whether `text` reads as Markdown (ParseMarkdown(text).markdown), with a
// quick look first: words with none of Markdown's marks are not parsed.
bool LooksLikeMarkdown(const std::string& text);
