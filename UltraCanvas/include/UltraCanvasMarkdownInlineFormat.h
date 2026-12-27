// UltraCanvasMarkdownInlineFormat.h
// Bold, italic and the other formats inside a Markdown line: read, switched on and off
// Version: 1.0.0 - ReadMarkdownInlineSpan, MarkdownInlineHasFormat, SetMarkdownInlineFormat,
//                 ToggleMarkdownInlineFormatAt
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

// Works on one line of text and needs neither a window nor a text area. The
// Markdown view of UltraCanvasTextArea reads its emphasis through
// ReadMarkdownInlineSpan, so what a button takes for bold is what is shown
// bold; UltraCanvasTextArea::ToggleMarkdownInlineFormat applies the rest to
// the caret or a selection. All offsets are bytes.

namespace UltraCanvas {

    // What a toolbar button makes of a stretch of text inside a line.
    enum class MarkdownInlineFormat {
        Bold,            // "**text**", "__text__"
        Italic,          // "*text*", "_text_"
        Strikethrough,   // "~~text~~"
        Superscript,     // "^text^", no spaces in it
        Subscript        // "~text~", no spaces in it
    };

    // A formatted stretch and its markup: [open, textStart) and [textEnd, close).
    struct MarkdownInlineSpan {
        MarkdownInlineFormat format = MarkdownInlineFormat::Bold;
        size_t open = 0;
        size_t textStart = 0;
        size_t textEnd = 0;
        size_t close = 0;
    };

    // The format that starts at `at`, which is the first character of a run of
    // `*`, `_`, `~` or `^` that no backslash escapes. False when those are
    // plain characters there ("2 * 3", "snake_case"). Formats nest: the text of
    // the span may have more of them, "***x***" is bold with italic in it.
    bool ReadMarkdownInlineSpan(std::string_view line, size_t at, MarkdownInlineSpan& span);

    // Everything in [start, end) but spaces and markup has the format, so a
    // button for it is drawn pressed. With start == end: the caret stands in
    // such a stretch, or between the two halves of an empty one ("**|**").
    // List, quote and heading markers in front of the line do not count.
    bool MarkdownInlineHasFormat(const std::string& line, size_t start, size_t end, MarkdownInlineFormat format);

    // Something in [start, end) could be given a format: text, not only spaces,
    // markup and the markers in front of the line.
    bool MarkdownInlineHasText(const std::string& line, size_t start, size_t end);

    // A line after an edit, and where the text that was meant is in it now.
    struct MarkdownInlineEdit {
        std::string line;
        size_t start = 0;
        size_t end = 0;
    };

    // Gives [start, end) the format or takes it away, whatever part of it has
    // it already: "a **b** c" becomes "**a b c**", and the middle of
    // "**a b c**" taken away leaves "**a** b **c**". Markup goes around words,
    // never around the spaces beside them, and a stretch that ends inside a
    // code span, a link or another format is widened to all of that. The line
    // comes back unchanged when there is no text in the range.
    MarkdownInlineEdit SetMarkdownInlineFormat(const std::string& line, size_t start, size_t end,
                                               MarkdownInlineFormat format, bool on);

    // The same for a caret with nothing selected: takes the format it stands
    // in away, else gives it to the word at the caret, which keeps its place in
    // that word. Right beside a stretch that has the format, the caret only goes
    // into it, to write on in it. Between words the empty markup is put around the caret, for
    // what is typed next; behind a word too for super- and subscript, which are
    // added to one more often than laid over it ("m^2^"). Only a line without
    // any text gets `sampleText`, and then [start, end) is the sample.
    MarkdownInlineEdit ToggleMarkdownInlineFormatAt(const std::string& line, size_t caret,
                                                    MarkdownInlineFormat format, const std::string& sampleText = {});

    // The word at `caret`, or false between words. An apostrophe or underscore
    // inside a word belongs to it.
    bool FindMarkdownWord(const std::string& line, size_t caret, size_t& start, size_t& end);

} // namespace UltraCanvas
