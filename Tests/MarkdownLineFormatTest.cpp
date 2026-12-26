// Tests/MarkdownLineFormatTest.cpp
// UltraCanvasMarkdownLineFormat.h: the markers in front of Markdown lines. A
// list button in UltraTexter's Markdown toolbar put another marker in front of
// the line at every click ("1. 1. - - - - text"). Checked here:
//   - a click switches a marker on, the same click takes it away again;
//   - another format replaces the marker instead of joining it;
//   - markers already piled up go with the first click;
//   - text that only looks like a marker ("3. October") is not eaten;
//   - numbers count on per indent, and go on from the list above;
//   - no sequence of clicks makes a line grow.
//   - a task's checkbox is found, and one typed wrong is none.
// Version: 1.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasMarkdownLineFormat.h"

#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;
using Format = MarkdownLineFormat;
using Lines = std::vector<std::string>;

static int testCount = 0;
static int failCount = 0;

static std::string Joined(const Lines& lines) {
    std::string all;
    for (const std::string& line : lines) all += "|" + line + "|";
    return all;
}

static void CheckLines(const std::string& name, const Lines& got, const Lines& expected) {
    ++testCount;
    const bool passed = got == expected;
    std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl;
    if (!passed) {
        ++failCount;
        std::cerr << "      got      " << Joined(got) << "\n      expected " << Joined(expected) << std::endl;
    }
}

static void Check(const std::string& name, bool passed) {
    ++testCount;
    if (!passed) ++failCount;
    std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl;
}

static Lines Click(const Lines& lines, Format format, const Lines& above = {}) {
    Lines out;
    for (const MarkdownToggledLine& line : ToggleMarkdownLines(lines, format, above)) out.push_back(line.line);
    return out;
}

int main() {
    std::cerr << "--- On and off ---" << std::endl;
    CheckLines("Bullets on", Click({"one", "two"}, Format::BulletList), {"- one", "- two"});
    CheckLines("Bullets off", Click({"- one", "- two"}, Format::BulletList), {"one", "two"});
    CheckLines("Numbers on", Click({"one", "two"}, Format::NumberedList), {"1. one", "2. two"});
    CheckLines("Numbers off", Click({"1. one", "2. two"}, Format::NumberedList), {"one", "two"});
    CheckLines("Checklist on", Click({"one", "two"}, Format::Checklist), {"- [ ] one", "- [ ] two"});
    CheckLines("Checklist off, ticked or not", Click({"- [x] one", "- [ ] two"}, Format::Checklist), {"one", "two"});
    CheckLines("Heading on", Click({"Title"}, Format::Heading2), {"## Title"});
    CheckLines("Heading off", Click({"## Title"}, Format::Heading2), {"Title"});
    CheckLines("Quote on", Click({"one", "", "two"}, Format::Quote), {"> one", ">", "> two"});
    CheckLines("Quote off", Click({"> one", ">", "> two"}, Format::Quote), {"one", "", "two"});
    CheckLines("* and + are bullets too", Click({"* one", "+ two"}, Format::BulletList), {"one", "two"});

    std::cerr << "\n--- One format instead of another ---" << std::endl;
    CheckLines("Bullets to numbers", Click({"- one", "- two"}, Format::NumberedList), {"1. one", "2. two"});
    CheckLines("Numbers to bullets", Click({"1. one", "2) two"}, Format::BulletList), {"- one", "- two"});
    CheckLines("Bullets to checklist", Click({"- one"}, Format::Checklist), {"- [ ] one"});
    CheckLines("Checklist to numbers", Click({"- [x] one", "- [ ] two"}, Format::NumberedList), {"1. one", "2. two"});
    CheckLines("Bullet to heading", Click({"  - one"}, Format::Heading1), {"# one"});
    CheckLines("Heading to bullet", Click({"### one"}, Format::BulletList), {"- one"});
    CheckLines("Heading 1 to heading 3", Click({"# one"}, Format::Heading3), {"### one"});
    CheckLines("A selection with both gets the format everywhere",
               Click({"- one", "two"}, Format::BulletList), {"- one", "- two"});
    CheckLines("...ticks stay", Click({"- [x] one", "two"}, Format::Checklist), {"- [x] one", "- [ ] two"});
    CheckLines("...and the bullet in use", Click({"* one", "two"}, Format::BulletList), {"* one", "* two"});
    CheckLines("A quoted line's list is inside the quote",
               Click({"> one", "> two"}, Format::BulletList), {"> - one", "> - two"});
    CheckLines("...and a list is quoted as it is",
               Click({"- one", "  - two"}, Format::Quote), {"> - one", ">   - two"});

    std::cerr << "\n--- Markers piled up by earlier clicks ---" << std::endl;
    const Lines piled = {"1. 1. 1. - - - -MCP", "1. 1. 1. - - - - Easy multi-colour shadings"};
    CheckLines("Numbers off takes them all", Click(piled, Format::NumberedList), {"-MCP", "Easy multi-colour shadings"});
    CheckLines("Bullets replace them all", Click(piled, Format::BulletList), {"- -MCP", "- Easy multi-colour shadings"});
    CheckLines("Checklist over checklist", Click({"- [ ] - [ ] one"}, Format::Checklist), {"one"});
    CheckLines("Headings", Click({"# # # one"}, Format::Heading1), {"one"});
    CheckLines("A heading takes none of them on", Click({"1. 1. - - one"}, Format::Heading1), {"# one"});

    std::cerr << "\n--- A checkbox typed not quite right ---" << std::endl;
    CheckLines("[ x] is mended", Click({"- [ x] Meeting function"}, Format::Checklist), {"- [x] Meeting function"});
    CheckLines("[] is mended", Click({"- [] one"}, Format::Checklist), {"- [ ] one"});
    CheckLines("The dash left out", Click({"[x] one"}, Format::Checklist), {"- [x] one"});
    CheckLines("A link is no checkbox", Click({"- [x](http://a.b)"}, Format::Checklist), {"- [ ] [x](http://a.b)"});

    std::cerr << "\n--- Text that only looks like a marker ---" << std::endl;
    CheckLines("A date in a bullet stays", Click({"- 3. October"}, Format::BulletList), {"3. October"});
    CheckLines("...and in a checklist", Click({"- 3. October"}, Format::Checklist), {"- [ ] 3. October"});
    CheckLines("A numbered title keeps its number", Click({"1. Introduction"}, Format::Heading1), {"# 1. Introduction"});
    CheckLines("...and gets it back", Click({"# 1. Introduction"}, Format::Heading1), {"1. Introduction"});
    CheckLines("...and is not numbered twice", Click({"# 1. Introduction"}, Format::NumberedList), {"1. Introduction"});
    CheckLines("Bold text is no bullet", Click({"**one** two"}, Format::BulletList), {"- **one** two"});
    CheckLines("-5 is no bullet", Click({"-5 degrees"}, Format::BulletList), {"- -5 degrees"});
    CheckLines("#tag is no heading", Click({"#tag"}, Format::Heading1), {"# #tag"});
    CheckLines("2.5 is no number", Click({"2.5 litres"}, Format::NumberedList), {"1. 2.5 litres"});

    std::cerr << "\n--- Numbers and indents ---" << std::endl;
    CheckLines("A nested list counts for itself",
               Click({"a", "  b", "  c", "d", "  e"}, Format::NumberedList),
               {"1. a", "  1. b", "  2. c", "2. d", "  1. e"});
    CheckLines("Blank lines are left out and counted over",
               Click({"a", "", "b"}, Format::NumberedList), {"1. a", "", "2. b"});
    CheckLines("The list above goes on", Click({"c"}, Format::NumberedList, {"1. a", "2. b"}), {"3. c"});
    CheckLines("...as it is shown, not as it is typed", Click({"c"}, Format::NumberedList, {"1. a", "1. b"}), {"3. c"});
    CheckLines("...over its nested lines", Click({"c"}, Format::NumberedList, {"4) a", "   - b"}), {"5) c"});
    CheckLines("...not over a bullet", Click({"c"}, Format::NumberedList, {"1. a", "- b"}), {"1. c"});
    CheckLines("The bullet above is used", Click({"b"}, Format::BulletList, {"* a"}), {"* b"});

    std::cerr << "\n--- Blank lines ---" << std::endl;
    CheckLines("One blank line gets the marker", Click({""}, Format::BulletList), {"- "});
    CheckLines("...and loses it", Click({"- "}, Format::BulletList), {""});
    CheckLines("...or changes it", Click({"- "}, Format::NumberedList), {"1. "});
    CheckLines("...also with its space gone", Click({"- [ ]"}, Format::Checklist), {"- [ ] "});
    CheckLines("...or half of it", Click({"-"}, Format::BulletList), {"- "});

    std::cerr << "\n--- Where the text starts ---" << std::endl;
    {
        const auto t = ToggleMarkdownLines({"  - one"}, Format::Checklist);
        Check("Behind the marker, before and after", t[0].oldTextStart == 4 && t[0].newTextStart == 8);
        const auto q = ToggleMarkdownLines({"> - one"}, Format::Quote);
        Check("...and with a quote taken away", q[0].oldTextStart == 4 && q[0].newTextStart == 2);
    }

    std::cerr << "\n--- Pressed ---" << std::endl;
    Check("A bullet", MarkdownLineHasFormat("- one", Format::BulletList));
    Check("...is no checklist", !MarkdownLineHasFormat("- one", Format::Checklist));
    Check("A checklist is no bullet list", !MarkdownLineHasFormat("- [x] one", Format::BulletList));
    Check("A list in a quote is both", MarkdownLineHasFormat("> - one", Format::Quote) &&
                                       MarkdownLineHasFormat("> - one", Format::BulletList));
    Check("A selection half of it is not", !MarkdownLinesHaveFormat({"- one", "two"}, Format::BulletList));
    Check("...blank lines do not count", MarkdownLinesHaveFormat({"- one", "", "- two"}, Format::BulletList));
    Check("...nothing but blank lines is not", !MarkdownLinesHaveFormat({"", ""}, Format::BulletList));

    std::cerr << "\n--- A checkbox ---" << std::endl;
    {
        // Where the box and the text behind it are, "x" when it is ticked.
        auto box = [](const std::string& line) -> std::string {
            MarkdownCheckbox found;
            if (!FindMarkdownCheckbox(line, found)) return "none";
            return line.substr(found.open, 3) + (found.checked ? "x " : "  ") + line.substr(found.textStart);
        };
        Check("An open one", box("- [ ] one") == "[ ]  one");
        Check("A ticked one", box("* [x] one") == "[x]x one" && box("+ [X] one") == "[X]x one");
        Check("Behind a number, in a quote, indented",
              box("12) [x] one") == "[x]x one" && box("> - [ ] one") == "[ ]  one" && box("    - [ ] one") == "[ ]  one");
        Check("Without text yet", box("- [ ] ") == "[ ]  ");
        Check("Typed wrong it is none", box("- [ x] one") == "none" && box("- [] one") == "none" &&
                                        box("- [y] one") == "none" && box("- [x]one") == "none" && box("-[x] one") == "none");
        Check("Without a list it is none", box("[x] one") == "none" && box("# [x] one") == "none" && box("") == "none");
        Check("A link is none", box("- [x](y)") == "none");
    }

    std::cerr << "\n--- Any clicks in any order ---" << std::endl;
    {
        // Every sequence of five clicks over the ten formats, on lines of
        // every kind: never longer than a quoted heading with its number.
        const Lines starts = {"text", "- text", "1. text", "- [x] text", "# text", "> text",
                              "  - text", "1. 1. - - text"};
        bool grew = false, lostText = false, twiceIsBack = true;
        for (const std::string& start : starts) {
            for (int sequence = 0; sequence < 100000; ++sequence) {
                std::string line = start;
                for (int click = 0, rest = sequence; click < 5; ++click, rest /= 10) {
                    line = Click({line}, static_cast<Format>(rest % 10))[0];
                    if (line.size() > std::string("> ###### 1. text").size()) grew = true;
                    if (line.size() < 4 || line.compare(line.size() - 4, 4, "text") != 0) lostText = true;
                }
                if (sequence >= 10) continue;
                const Format format = static_cast<Format>(sequence);
                const std::string plain = "text";
                if (Click(Click({plain}, format), format)[0] != plain) twiceIsBack = false;
            }
        }
        Check("No line grows", !grew);
        Check("The text is never touched", !lostText);
        Check("Two clicks are none", twiceIsBack);
    }

    std::cerr << "\n" << testCount - failCount << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
