// Tests/MarkdownInlineFormatTest.cpp
// Bold, italic and the other formats inside a Markdown line
// (UltraCanvasMarkdownInlineFormat.h): what is read as one, and what switching
// one on and off does to a line, as the buttons of UltraTexter's Markdown
// toolbar do it. The strings mark the caret with "|", or a selection with
// "{" and "}". No window and no display needed.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasMarkdownInlineFormat.h"

#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;
using F = MarkdownInlineFormat;

static int testCount = 0;
static int failCount = 0;

static void Check(const std::string& name, const std::string& got, const std::string& expected) {
    const bool passed = got == expected;
    std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl;
    if (!passed) {
        std::cerr << "   expected [" << expected << "]\n   got      [" << got << "]" << std::endl;
        ++failCount;
    }
    ++testCount;
}

namespace {

// Bold as <b>, italic <i>, strike <s>, super <^>, sub <_>; what is inside too.
std::string Read(const std::string& line) {
    std::string out;
    for (size_t i = 0; i < line.size();) {
        MarkdownInlineSpan span;
        const char c = line[i];
        if (c == '\\' && i + 1 < line.size()) {
            out += line[i + 1];
            i += 2;
        } else if (ReadMarkdownInlineSpan(line, i, span)) {
            static const char* const names[] = {"b", "i", "s", "^", "_"};
            const std::string name = names[static_cast<int>(span.format)];
            out += "<" + name + ">" + Read(line.substr(span.textStart, span.textEnd - span.textStart)) + "</" + name + ">";
            i = span.close;
        } else {
            do out += line[i++]; while ((c == '*' || c == '_') && i < line.size() && line[i] == c);
        }
    }
    return out;
}

struct Marked {
    std::string line;
    size_t start = 0, end = 0;
    bool selection = false;
};

Marked Parse(const std::string& text) {
    Marked marked;
    for (char c : text) {
        if (c == '|') marked.start = marked.end = marked.line.size();
        else if (c == '{') marked.start = marked.line.size(), marked.selection = true;
        else if (c == '}') marked.end = marked.line.size();
        else marked.line += c;
    }
    return marked;
}

std::string Show(const MarkdownInlineEdit& edit, bool selection) {
    std::string out = edit.line;
    if (selection || edit.start != edit.end) return out.insert(edit.end, "}").insert(edit.start, "{");
    return out.insert(edit.start, "|");
}

std::string Click(const std::string& text, F format, const std::string& sample = "sample") {
    const Marked m = Parse(text);
    if (!m.selection) return Show(ToggleMarkdownInlineFormatAt(m.line, m.start, format, sample), false);
    const bool on = !MarkdownInlineHasFormat(m.line, m.start, m.end, format);
    return Show(SetMarkdownInlineFormat(m.line, m.start, m.end, format, on), true);
}

bool Pressed(const std::string& text, F format) {
    const Marked m = Parse(text);
    return MarkdownInlineHasFormat(m.line, m.start, m.end, format);
}

// One click, the button's state, and a second click.
void OnOff(const std::string& name, const std::string& before, F format, const std::string& after,
           const std::string& again) {
    const std::string on = Click(before, format);
    Check(name, on, after);
    Check("...the button is pressed", Pressed(on, format) ? "pressed" : "up", "pressed");
    Check("...the second click takes it off", Click(on, format), again);
}

} // namespace

int main() {
    std::cerr << "--- What is read as a format ---" << std::endl;
    Check("bold and italic", Read("a **b** *c* __d__ _e_"), "a <b>b</b> <i>c</i> <b>d</b> <i>e</i>");
    Check("strike, super, sub", Read("~~a~~ m^2^ H~2~O"), "<s>a</s> m<^>2</^> H<_>2</_>O");
    Check("both at once", Read("***x***"), "<b><i>x</i></b>");
    Check("italic in bold", Read("**a *b* c**"), "<b>a <i>b</i> c</b>");
    Check("...at its start", Read("***a* b**"), "<b><i>a</i> b</b>");
    Check("...at its end", Read("**a *b***"), "<b>a <i>b</i></b>");
    Check("bold in italic", Read("*a **b** c*"), "<i>a <b>b</b> c</i>");
    Check("...at its start", Read("***a** b*"), "<i><b>a</b> b</i>");
    Check("...at its end", Read("*a **b***"), "<i>a <b>b</b></i>");
    Check("two after one another", Read("**a** b **c**"), "<b>a</b> b <b>c</b>");
    Check("a product", Read("2 * 3 * 4"), "2 * 3 * 4");
    Check("a name with underscores", Read("my_file_name and __init__"), "my_file_name and <b>init</b>");
    Check("...in Cyrillic", Read("\xD0\xB0_\xD0\xB1_\xD0\xB2"), "\xD0\xB0_\xD0\xB1_\xD0\xB2");
    Check("an escaped star", Read("*\\**"), "<i>*</i>");
    Check("a star in code", Read("*a `*` b*"), "<i>a `*` b</i>");
    Check("never closed", Read("**a and *b"), "**a and *b");
    Check("a space inside bold", Read("**Note: **text"), "<b>Note: </b>text");
    Check("only stars", Read("**** and **"), "**** and **");
    Check("super- and subscript have no spaces", Read("a^b c^ d~e f~"), "a^b c^ d~e f~");
    Check("strike in subscript", Read("~~~a~~b~ ~a~~b~~~"), "<_><s>a</s>b</_> <_>a<s>b</s></_>");
    Check("...a space inside strike", Read("~~ a ~~"), "<s> a </s>");

    std::cerr << "\n--- A selection ---" << std::endl;
    OnOff("A word", "a {word} here", F::Bold, "a **{word}** here", "a {word} here");
    OnOff("Spaces at its ends stay outside", "a{ word }here", F::Bold, "a **{word}** here", "a {word} here");
    OnOff("Part of it has it already", "{a **b** c}", F::Bold, "**{a b c}**", "{a b c}");
    OnOff("It ends inside a stretch that has it", "{a **b} c** d", F::Bold, "**{a b c}** d", "{a b c} d");
    OnOff("Italic on bold", "**{word}**", F::Italic, "***{word}***", "**{word}**");
    OnOff("Bold on italic, its markers selected", "{*word*}", F::Bold, "**{*word*}**", "{*word*}");
    OnOff("Non-Latin text", "\xD1\x8D\xD1\x82\xD0\xBE {\xD1\x82\xD0\xB5\xD0\xBA\xD1\x81\xD1\x82}", F::Italic,
          "\xD1\x8D\xD1\x82\xD0\xBE *{\xD1\x82\xD0\xB5\xD0\xBA\xD1\x81\xD1\x82}*",
          "\xD1\x8D\xD1\x82\xD0\xBE {\xD1\x82\xD0\xB5\xD0\xBA\xD1\x81\xD1\x82}");
    OnOff("The markers in front of the line are left out", "{- [x] task}", F::Bold, "- [x] **{task}**", "- [x] {task}");
    OnOff("...a heading's too", "{## Title}", F::Italic, "## *{Title}*", "## {Title}");
    OnOff("All of a code span or none", "a `co{de} x` b", F::Bold, "a **{`code x`}** b", "a {`code x`} b");
    OnOff("A link's text", "[{text}](u_r_l)", F::Bold, "[**{text}**](u_r_l)", "[{text}](u_r_l)");
    OnOff("...and what goes into its address", "a {b [text](u}rl) c", F::Bold, "a **{b [text](url)}** c", "a {b [text](url)} c");
    OnOff("Superscript word by word", "{a b} c", F::Superscript, "^{a^ ^b}^ c", "{a b} c");
    OnOff("...inside bold", "{**a b**}", F::Superscript, "{**^a^ ^b^**}", "{**a b**}");
    OnOff("A star in the text is escaped", "2 {* 3} * 4", F::Bold, "2 **\\{* 3}** * 4", "2 \\{* 3} * 4");
    OnOff("...one beside it too", "2 *{3} 4", F::Bold, "2 \\***{3}** 4", "2 \\*{3} 4");
    OnOff("...one that is escaped goes with its backslash", "a\\{*b} c", F::Bold, "a**{\\*b}** c", "a{\\*b} c");
    OnOff("A path's backslash does not escape the marker", "C:\\{dir\\} x", F::Bold, "C:\\\\**{dir\\\\}** x",
          "C:\\\\{dir\\\\} x");
    Check("...not on code with a space", Click("{a `b c` d}", F::Superscript), "^{a^ `b c` ^d}^");
    Check("Taken off the middle", Click("**a {b} c**", F::Bold), "**a** {b} **c**");
    Check("...the start", Click("**{a} b c**", F::Bold), "{a} **b c**");
    Check("...the end", Click("**a b {c}**", F::Bold), "**a b** {c}");
    Check("...underscores stay underscores", Click("__a {b}__", F::Bold), "__a__ {b}");
    Check("......but not in a word", Click("_on{e} two_", F::Italic), "*on*{e} *two*");
    Check("...a word in italic in it goes as one", Click("**a *b {c}* d**", F::Bold), "**a** *b {c}* **d**");
    Check("Only spaces: nothing", Click("a{  }b", F::Bold), "a{  }b");
    Check("Selected with its markers", Click("a {**b**} c", F::Bold), "a {b} c");
    Check("Two stretches with a space between", Click("{**a** **b**}", F::Bold), "{a b}");
    Check("Bold off both-at-once", Click("***{x}***", F::Bold), "*{x}*");
    Check("Italic off both-at-once", Click("***{x}***", F::Italic), "**{x}**");

    std::cerr << "\n--- A caret ---" << std::endl;
    OnOff("In a word", "some te|xt here", F::Bold, "some **te|xt** here", "some te|xt here");
    OnOff("At its start", "some |text here", F::Italic, "some *|text* here", "some |text here");
    OnOff("At its end", "some text| here", F::Bold, "some **text|** here", "some text| here");
    OnOff("With an apostrophe", "do|n't", F::Bold, "**do|n't**", "do|n't");
    OnOff("With an underscore", "my_na|me", F::Bold, "**my_na|me**", "my_na|me");
    OnOff("Non-Latin", "\xC3\xBC" "b|er", F::Bold, "**\xC3\xBC" "b|er**", "\xC3\xBC" "b|er");
    OnOff("Between words: to type into, no sample", "a |, b", F::Bold, "a **|**, b", "a |, b");
    OnOff("In front of a list item", "|- item", F::Bold, "- **|item**", "- |item");
    OnOff("In a word in code", "`so|me code`", F::Bold, "**`so|me code`**", "`so|me code`");
    OnOff("Superscript behind a word", "m| per", F::Superscript, "m^|^ per", "m| per");
    OnOff("...in one", "m |2 per", F::Superscript, "m ^|2^ per", "m |2 per");
    OnOff("Both, to type into", "a **|** b", F::Italic, "a ***|*** b", "a **|** b");
    Check("Out of a longer stretch", Click("a **b c| d** e", F::Bold), "a b c| d e");
    Check("...from inside its marker", Click("a *|*b** c", F::Bold), "a |b c");
    Check("Bold is not italic", Pressed("**a|b**", F::Italic) ? "pressed" : "up", "up");
    Check("...both are both", Pressed("***a|b***", F::Italic) && Pressed("***a|b***", F::Bold) ? "both" : "no", "both");
    Check("Behind the marker is outside", Pressed("**ab**|", F::Bold) ? "pressed" : "up", "up");

    std::cerr << "\n--- A line without text ---" << std::endl;
    Check("Empty: the sample, selected", Click("|", F::Bold), "**{sample}**");
    Check("An empty list item", Click("- |", F::Italic), "- *{sample}*");
    Check("...with the caret in front", Click("|- [ ] ", F::Italic), "- [ ] *{sample}*");
    Check("No sample given", Click("|", F::Bold, ""), "**|**");

    // Whatever is selected in whatever line: the button does what its state
    // says, twice is where it began, and the text stays the text.
    std::cerr << "\n--- Every selection of every line ---" << std::endl;
    const std::vector<std::string> texts = {
        "one two three", "**one two** three", "one **two *three* four**", "*one **two** three* four",
        "***one*** two", "a `bc` d", "[one two](http://x_y_z) three", "**[one](u)** `two`", "- **one** two",
        "~~one~~ ^two^ ~three~", "__one__ _two three_", "2 * 3 * 4", "a\\*b **c\\*d**", "![one](u) two",
        "1. [ ] one *two*", "\xD1\x8D\xD1\x82\xD0\xBE **\xD0\xBE\xD0\xBD** \xC3\xBC" "ber"};
    int cases = 0, wrongState = 0, textChanged = 0, notOff = 0;
    auto plain = [](const std::string& line) {
        std::string out;
        for (char c : Read(line)) out += c;
        for (const char* tag : {"<b>", "</b>", "<i>", "</i>", "<s>", "</s>", "<^>", "</^>", "<_>", "</_>"}) {
            const std::string t = tag;
            for (size_t at; (at = out.find(t)) != std::string::npos;) out.erase(at, t.size());
        }
        return out;
    };
    for (const std::string& line : texts) {
        for (F format : {F::Bold, F::Italic, F::Strikethrough, F::Superscript, F::Subscript}) {
            for (size_t start = 0; start <= line.size(); ++start) {
                for (size_t end = start; end <= line.size(); ++end) {
                    if ((start < line.size() && (line[start] & 0xC0) == 0x80) ||
                        (end < line.size() && (line[end] & 0xC0) == 0x80)) continue;
                    if (start < end && !MarkdownInlineHasText(line, start, end)) continue;
                    const bool had = MarkdownInlineHasFormat(line, start, end, format);
                    const auto click = [&](const MarkdownInlineEdit& e, bool on) {
                        return start == end ? ToggleMarkdownInlineFormatAt(e.line, e.start, format)
                                            : SetMarkdownInlineFormat(e.line, e.start, e.end, format, on);
                    };
                    const MarkdownInlineEdit once = click({line, start, end}, !had);
                    const bool has = MarkdownInlineHasFormat(once.line, once.start, once.end, format);
                    ++cases;
                    const auto report = [&](const char* what, int& count) {
                        if (++count <= 12) {
                            std::cerr << "   " << what << " format " << static_cast<int>(format) << ": ["
                                      << Show({line, start, end}, start != end) << "] -> ["
                                      << Show(once, start != end) << "]" << std::endl;
                        }
                    };
                    if (has == had) report("state", wrongState);
                    // The empty markers of a caret between words are no text.
                    if (start != end && plain(once.line) != plain(line)) report("text", textChanged);
                    const MarkdownInlineEdit twice = click(once, had);
                    if (MarkdownInlineHasFormat(twice.line, twice.start, twice.end, format) != had) report("twice", notOff);
                }
            }
        }
    }
    std::cerr << "   " << cases << " cases" << std::endl;
    Check("A click changes the button's state", std::to_string(wrongState), "0");
    Check("The text itself is never changed", std::to_string(textChanged), "0");
    Check("The second click changes it back", std::to_string(notOff), "0");

    std::cerr << "\n" << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
