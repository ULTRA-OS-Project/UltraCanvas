// UltraCanvasMarkdownLineFormat.h
// List, quote and heading markers in front of Markdown lines: read, switched on and off
// Version: 1.1.0 - FindMarkdownCheckbox: the box of a task list item
// Version: 1.0.0 - ParseMarkdownLine, MarkdownLineHasFormat, ToggleMarkdownLines
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#include <cstddef>
#include <string>
#include <vector>

// Dependency-free (the standard library only), so it can be used - and
// tested - without a window or a text area. UltraCanvasTextArea applies it to
// the lines of a selection: ToggleMarkdownLineFormat / HasMarkdownLineFormat.

namespace UltraCanvas {

    // What a toolbar button makes of a whole Markdown line.
    enum class MarkdownLineFormat {
        BulletList,      // "- item"
        NumberedList,    // "1. item"
        Checklist,       // "- [ ] item"
        Quote,           // "> text"
        Heading1, Heading2, Heading3, Heading4, Heading5, Heading6
    };

    enum class MarkdownMarker { NoMarker, Bullet, Number, Checkbox, Heading };

    // What stands in front of a line's text. All offsets are bytes; everything
    // before textStart is ASCII, so they are columns too.
    struct MarkdownLineParts {
        size_t quoteEnd = 0;       // behind the "> " (every level of it), 0 without one
        size_t markerStart = 0;    // behind the indent that follows
        size_t textStart = 0;      // the line's own text: behind the marker, and behind
                                   // the markers stacked on it ("1. 1. - - text")
        MarkdownMarker marker = MarkdownMarker::NoMarker;   // the first one
        bool wellFormed = false;   // shown as what it is; "- [ x] text" is a checkbox
                                   // somebody typed that no Markdown reader takes for one
        char symbol = 0;           // Bullet: '-', '*' or '+'; Number: '.' or ')'
        int number = 0;            // Number
        int level = 0;             // Heading, 1-6
        bool checked = false;      // Checkbox
    };

    MarkdownLineParts ParseMarkdownLine(const std::string& line);

    // The box of a task list item, as Markdown readers show one: "- [ ] text",
    // "* [x] text", "1. [X] text", quoted or not. Offsets are bytes, and
    // columns too: only ASCII is in front of them.
    struct MarkdownCheckbox {
        size_t open = 0;           // the "["; the ' ' or 'x' is right behind it
        size_t textStart = 0;      // behind "[ ] "
        bool checked = false;
    };
    // False for a box typed wrong ("[ x]", no "- " in front): it stays text.
    bool FindMarkdownCheckbox(const std::string& line, MarkdownCheckbox& box);

    // No text and no list or heading marker; an empty quoted line is blank too.
    bool IsBlankMarkdownLine(const std::string& line);

    // The line is shown in this format: a button for it is drawn pressed.
    bool MarkdownLineHasFormat(const std::string& line, MarkdownLineFormat format);

    // Every line that has text has the format, so ToggleMarkdownLines would
    // take it away. False when no line has any.
    bool MarkdownLinesHaveFormat(const std::vector<std::string>& lines, MarkdownLineFormat format);

    // One line as ToggleMarkdownLines leaves it, and where its text starts now
    // and started before (columns): what a caret in the text moves by.
    struct MarkdownToggledLine {
        std::string line;
        size_t oldTextStart = 0;
        size_t newTextStart = 0;
    };

    // Switches the lines to the format, or back to plain text when all of them
    // have it already. A line has one format: a list item made a heading is no
    // list item any more, and a marker is replaced, never put in front of
    // another. Numbers count on, per indent, from the list in `above` (the
    // lines right above the first, top to bottom; may be empty). A quote goes
    // around the others instead: a quoted list stays a list. Blank lines are
    // left alone unless there is nothing else.
    std::vector<MarkdownToggledLine> ToggleMarkdownLines(const std::vector<std::string>& lines,
                                                         MarkdownLineFormat format,
                                                         const std::vector<std::string>& above = {});

} // namespace UltraCanvas
