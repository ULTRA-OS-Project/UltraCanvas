// Tests/HTMLRichImportTest.cpp
// HTML → UCRichDocument (HTMLRichDocumentImporter), the quote level every
// block can carry, and the way the serializers and the editing core treat
// it: what a mail client needs to reply to and forward an HTML message
// with its formatting - and the options a rich paste reads it with
// (UCRichDocument::FromHTML).
//
// Builds without the UI stack (the parser, the style resolver, the model and
// the editing core are all UI-free), so it needs no display.
// Version: 1.7.0 - TestHeadingRegularWord: a font-weight:normal word in a heading stays regular
// Version: 1.6.0 - TestFontSizeQuarterPoints: 9 px is 6.75 pt, not 7, and is written back as it came
// Version: 1.5.0 - TestHeadingNotBoldTwice: a heading goes out without a <b> of its own
// Version: 1.4.0 - TestLineHeight: a paragraph's CSS line-height is read and written back
// Version: 1.3.1 - a right-to-left paragraph's left margin is its right indent (its indents are mirrored)
// Version: 1.3.0 - ToHTML writes a run's font size dot-decimal under a
//                  comma-decimal locale
// Version: 1.2.0 - Word list paragraphs; the newlines of a <pre>
// Version: 1.1.0 - dir="rtl", preAsCodeBlock, skipWordListLabels
// Version: 1.0.0
// Author: UltraCanvas Framework
#include "HTMLReader/HTMLRichDocumentImporter.h"
#include "UltraCanvasRichDocumentEditor.h"
#include "UltraCanvasTextUtils.h"

#include <algorithm>
#include <clocale>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; \
        ++failures; \
    } \
} while (0)

#define CHECK_EQ(actual, expected) do { \
    ++checks; \
    auto&& a_ = (actual); auto&& e_ = (expected); \
    if (!(a_ == e_)) { \
        std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #actual "\n" \
                  << "  expected: [" << e_ << "]\n  actual:   [" << a_ << "]\n"; \
        ++failures; \
    } \
} while (0)

// ===== HELPERS =====

static std::string Text(const RichDocBlock& block) {
    return UCRichDocumentEditor::RunsText(block.runs);
}

static bool Contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

// The first bytes of a PNG of the given size: enough for the importer, which
// only reads the size, and for the model, which stores the bytes as they are.
static std::vector<uint8_t> PngHeader(uint32_t width, uint32_t height) {
    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A,
                                0, 0, 0, 13, 'I', 'H', 'D', 'R'};
    for (uint32_t value : {width, height}) {
        png.push_back(static_cast<uint8_t>(value >> 24));
        png.push_back(static_cast<uint8_t>(value >> 16));
        png.push_back(static_cast<uint8_t>(value >> 8));
        png.push_back(static_cast<uint8_t>(value));
    }
    png.insert(png.end(), {8, 2, 0, 0, 0, 0, 0, 0, 0});
    return png;
}

static std::string DataUri(const std::vector<uint8_t>& bytes) {
    return "data:image/png;base64," + Base64Encode(bytes, false);
}

// ===== TESTS =====

static void TestParagraphsAndRuns() {
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<p>Hello <b>bold</b> <i>italic</i> <u>under</u> <s>gone</s></p><p>Two</p>");
    CHECK_EQ(doc.blocks.size(), size_t(2));
    CHECK_EQ(Text(doc.blocks[0]), std::string("Hello bold italic under gone"));
    CHECK_EQ(Text(doc.blocks[1]), std::string("Two"));
    bool bold = false, italic = false, underline = false, strike = false;
    for (const RichTextRun& run : doc.blocks[0].runs) {
        if (run.text == "bold") bold = run.bold;
        if (run.text == "italic") italic = run.italic;
        if (run.text == "under") underline = run.underline;
        if (run.text == "gone") strike = run.strikethrough;
    }
    CHECK(bold && italic && underline && strike);
    // <p> margins (1em = 16px) become the space between the paragraphs,
    // collapsed as CSS does: 12pt, not 24.
    CHECK_EQ(doc.blocks[0].spaceAfterPt, 12.0f);
    CHECK_EQ(doc.blocks[1].spaceBeforePt, 0.0f);

    // White space: collapsed within a line, kept between inline elements.
    doc = ImportHTMLToRichDocument("<div>  a \n\n  b <b>c</b> <i>d</i>  </div>");
    CHECK_EQ(Text(doc.blocks[0]), std::string("a b c d"));
}

static void TestLineBreaksAndDivs() {
    // How Gmail and most editors write text: a <div> per line, <div><br></div>
    // for an empty one.
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<div>one<br>two</div><div><br></div><div>three<br></div><div>four<br><br></div>");
    CHECK_EQ(doc.blocks.size(), size_t(4));
    CHECK_EQ(Text(doc.blocks[0]), std::string("one\ntwo"));
    CHECK_EQ(Text(doc.blocks[1]), std::string(""));
    CHECK_EQ(Text(doc.blocks[2]), std::string("three"));       // a trailing <br> draws nothing
    CHECK_EQ(Text(doc.blocks[3]), std::string("four\n"));      // the second one is an empty line
    CHECK_EQ(doc.blocks[0].spaceAfterPt, 0.0f);                 // divs have no margins
}

static void TestHeadingsAndAlignment() {
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<h2 style=\"text-align:center\">Title</h2><p align=\"right\">R</p><center>C</center>");
    CHECK_EQ(doc.blocks.size(), size_t(3));
    CHECK(doc.blocks[0].type == RichBlockType::Heading);
    CHECK_EQ(doc.blocks[0].headingLevel, 2);
    CHECK(doc.blocks[0].align == RichTextAlign::Center);
    CHECK_EQ(doc.blocks[0].runs[0].fontSizePt, 0.0f);          // the view's heading size
    CHECK(doc.blocks[1].align == RichTextAlign::Right);
    CHECK(doc.blocks[2].align == RichTextAlign::Center);
}

static void TestLists() {
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<ol start=\"3\"><li>three</li><li>four<ul><li>nested</li></ul></li></ol>"
        "<ol type=\"a\"><li><p>para</p><p>more</p></li></ol>");
    CHECK_EQ(doc.blocks.size(), size_t(4));
    CHECK(doc.blocks[0].type == RichBlockType::ListItem && doc.blocks[0].orderedList);
    CHECK_EQ(doc.blocks[0].listStartNumber, 3);
    CHECK_EQ(doc.blocks[1].listStartNumber, 0);                // counts on
    CHECK_EQ(Text(doc.blocks[1]), std::string("four"));
    CHECK(doc.blocks[2].type == RichBlockType::ListItem && !doc.blocks[2].orderedList);
    CHECK_EQ(doc.blocks[2].listLevel, 1);
    CHECK(doc.blocks[3].numberFormat == RichNumberFormat::LowerLetter);
    // Paragraphs inside one item stay one item, a line each.
    CHECK_EQ(Text(doc.blocks[3]), std::string("para\nmore"));
}

static void TestQuotes() {
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<p>reply</p><blockquote type=\"cite\"><p>quoted</p>"
        "<blockquote><p>older</p></blockquote><ul><li>item</li></ul></blockquote>");
    CHECK_EQ(doc.blocks.size(), size_t(4));
    CHECK_EQ(doc.blocks[0].quoteLevel, 0);
    CHECK_EQ(doc.blocks[1].quoteLevel, 1);
    CHECK_EQ(doc.blocks[2].quoteLevel, 2);
    CHECK_EQ(doc.blocks[3].quoteLevel, 1);
    CHECK(doc.blocks[3].type == RichBlockType::ListItem);      // a quoted list stays a list
    CHECK_EQ(doc.blocks[1].leftIndentPt, 0.0f);                // the bar replaces the margin

    // A reply puts the whole message one level in.
    HTMLRichImportOptions options;
    options.quoteLevel = 1;
    doc = ImportHTMLToRichDocument("<p>a</p><blockquote>b</blockquote>", options);
    CHECK_EQ(doc.blocks[0].quoteLevel, 1);
    CHECK_EQ(doc.blocks[1].quoteLevel, 2);
}

static void TestCharacterStyles() {
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<style>.warn { color: #cc0000; }</style>"
        "<p><font color=\"#0000ff\" face=\"Arial, sans-serif\" size=\"5\">big</font> "
        "<span style=\"background-color: yellow\">marked</span> "
        "<span class=\"warn\">warn</span> <span style=\"font-size:10pt\">small</span> "
        "H<sub>2</sub>O <code>x</code> <a href=\"https://example.com/\">link</a> "
        "<a href=\"javascript:alert(1)\">bad</a></p>");
    const auto& runs = doc.blocks.at(0).runs;
    auto find = [&](const std::string& text) -> const RichTextRun* {
        for (const auto& run : runs) if (run.text == text) return &run;
        return nullptr;
    };
    const RichTextRun* big = find("big");
    CHECK(big && big->color == "#0000FF" && big->fontFamily == "Arial" && big->fontSizePt == 18.0f);
    const RichTextRun* marked = find("marked");
    CHECK(marked && marked->highlightColor == "#FFFF00");
    const RichTextRun* warn = find("warn");
    CHECK(warn && warn->color == "#CC0000");
    const RichTextRun* small = find("small");
    CHECK(small && small->fontSizePt == 10.0f);
    const RichTextRun* two = find("2");
    CHECK(two && two->subscript && two->fontSizePt == 0.0f);
    const RichTextRun* code = find("x");
    CHECK(code && code->code);
    const RichTextRun* link = find("link");
    CHECK(link && link->linkTarget == "https://example.com/" && link->color.empty() && !link->underline);
    const RichTextRun* bad = find("bad");
    CHECK(bad && bad->linkTarget.empty());
}

static void TestImages() {
    const std::vector<uint8_t> logo = PngHeader(200, 100);
    // Standalone: a picture paragraph, sized as stated, centred by its block.
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<p style=\"text-align:center\"><img src=\"" + DataUri(logo) + "\" width=\"100\" alt=\"Logo\"></p>");
    CHECK_EQ(doc.blocks.size(), size_t(1));
    CHECK(doc.blocks[0].type == RichBlockType::Image);
    CHECK(doc.blocks[0].align == RichTextAlign::Center);
    CHECK_EQ(doc.blocks[0].imageWidthPt, 75.0f);
    CHECK_EQ(doc.blocks[0].imageHeightPt, 37.5f);               // half the width, as the picture is
    CHECK_EQ(doc.media.size(), size_t(1));
    CHECK_EQ(doc.media[0].mimeType, std::string("image/png"));

    // In a line of text: an inline picture run; cid: through the resolver.
    HTMLRichImportOptions options;
    int asked = 0;
    options.resolveImage = [&](const std::string& src, HTMLRichImportImage& out) {
        ++asked;
        if (src != "cid:icon@mail") return false;
        out.data = PngHeader(16, 16);
        return true;
    };
    doc = ImportHTMLToRichDocument(
        "<p>Look <img src=\"cid:icon@mail\"> here <img src=\"https://tracker/x.gif\" alt=\"banner\">"
        "<img src=\"https://tracker/p.gif\" width=\"1\" height=\"1\"></p>", options);
    CHECK_EQ(doc.blocks.size(), size_t(1));
    CHECK_EQ(asked, 2);                                         // the 1x1 pixel is never fetched
    int images = 0;
    for (const auto& run : doc.blocks[0].runs) if (run.IsInlineImage()) ++images;
    CHECK_EQ(images, 1);
    CHECK(Contains(Text(doc.blocks[0]), "[banner]"));           // an unresolved picture keeps its alt text
}

static void TestTables() {
    // A one-column layout table is unwrapped; a two-column one is a table.
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<table width=\"600\" bgcolor=\"#eeeeee\"><tr><td><p>Intro</p></td></tr>"
        "<tr><td><table border=\"1\"><tr><th>Item</th><th>Price</th></tr>"
        "<tr><td bgcolor=\"#ffffcc\">Tea</td><td align=\"right\">3.50</td></tr></table></td></tr></table>");
    CHECK_EQ(doc.blocks.size(), size_t(2));
    CHECK(doc.blocks[0].type == RichBlockType::Paragraph);
    CHECK_EQ(Text(doc.blocks[0]), std::string("Intro"));
    CHECK(doc.blocks[0].paragraphBackground.empty());           // no layout backdrop
    const RichDocBlock& table = doc.blocks[1];
    CHECK(table.type == RichBlockType::Table);
    CHECK_EQ(table.tableRows.size(), size_t(2));
    CHECK(table.tableRows[0].header);
    CHECK_EQ(UCRichDocument::ConcatenateRunText(table.tableRows[1].cells[0].runs), std::string("Tea"));
    CHECK_EQ(table.tableRows[1].cells[0].backgroundColor, std::string("#FFFFCC"));
    CHECK(table.tableRows[1].cells[1].align == RichTextAlign::Right);
    CHECK(table.tableRows[1].cells[0].borderTop.IsVisible());

    // A table inside a cell becomes lines of that cell.
    doc = ImportHTMLToRichDocument(
        "<table><tr><td>A</td><td><table><tr><td>x</td><td>y</td></tr><tr><td>z</td></tr></table></td></tr></table>");
    CHECK_EQ(doc.blocks.size(), size_t(1));
    CHECK_EQ(UCRichDocument::ConcatenateRunText(doc.blocks[0].tableRows[0].cells[1].runs),
             std::string("x y\nz"));
}

static void TestSerializingQuotes() {
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<p>answer</p><blockquote><p>q1</p><blockquote><p>q2</p></blockquote></blockquote>");
    const std::string html = doc.ToHTML();
    CHECK(Contains(html, "<p>answer</p>\n<blockquote type=\"cite\""));
    size_t opened = 0;
    for (size_t at = html.find("<blockquote"); at != std::string::npos; at = html.find("<blockquote", at + 1)) ++opened;
    CHECK_EQ(opened, size_t(2));
    CHECK(Contains(html, "</blockquote>\n</blockquote>"));

    const std::string text = doc.ToPlainText();
    CHECK(Contains(text, "answer\n"));
    CHECK(Contains(text, "> q1\n"));
    CHECK(Contains(text, "> > q2\n"));
    const std::string markdown = doc.ToMarkdown();
    CHECK(Contains(markdown, "answer\n\n> q1\n>\n> > q2"));

    // Pictures: data: URIs by default, whatever the hook says otherwise.
    UCRichDocument pictures = ImportHTMLToRichDocument(
        "<p><img src=\"" + DataUri(PngHeader(40, 20)) + "\" width=\"40\"></p>");
    CHECK(Contains(pictures.ToHTML(), "src=\"data:image/png;base64,"));
    RichDocumentHTMLOptions options;
    options.imageSource = [](int index) { return "cid:part" + std::to_string(index); };
    const std::string mail = pictures.ToHTML(options);
    CHECK(Contains(mail, "src=\"cid:part0\""));
    CHECK(Contains(mail, "width=\"40\" height=\"20\""));

    // Import - export - import keeps the structure.
    UCRichDocument again = ImportHTMLToRichDocument(doc.ToHTML());
    CHECK_EQ(again.blocks.size(), doc.blocks.size());
    for (size_t i = 0; i < again.blocks.size() && i < doc.blocks.size(); ++i) {
        CHECK_EQ(again.blocks[i].quoteLevel, doc.blocks[i].quoteLevel);
        CHECK_EQ(Text(again.blocks[i]), Text(doc.blocks[i]));
    }
}

static void TestEditingQuotes() {
    auto doc = std::make_shared<UCRichDocument>(
        ImportHTMLToRichDocument("<p>top</p><blockquote><p>first line</p></blockquote>"));
    UCRichDocumentEditor editor;
    editor.SetDocument(doc);

    // Enter inside a quote: the new half stays quoted.
    editor.SetCaret(RichDocPosition(1, 5));                     // "first| line"
    editor.SplitBlock();
    CHECK_EQ(doc->blocks.size(), size_t(3));
    CHECK_EQ(doc->blocks[2].quoteLevel, 1);
    CHECK_EQ(Text(doc->blocks[2]), std::string(" line"));

    // Enter again on the empty quoted line in between steps out of the quote -
    // room to answer between two quoted lines.
    editor.SetCaret(RichDocPosition(1, 5));
    editor.SplitBlock();                                        // empty quoted line at 2
    CHECK_EQ(doc->blocks[2].quoteLevel, 1);
    editor.SplitBlock();
    CHECK_EQ(doc->blocks[2].quoteLevel, 0);
    CHECK_EQ(doc->blocks.size(), size_t(4));

    // Backspace at the start of a quoted block takes it out of the quote
    // first, and undo puts it back.
    editor.SetCaret(RichDocPosition(3, 0));
    CHECK(editor.DeleteBackward());
    CHECK_EQ(doc->blocks[3].quoteLevel, 0);
    CHECK_EQ(doc->blocks.size(), size_t(4));
    editor.Undo();
    CHECK_EQ(doc->blocks[3].quoteLevel, 1);
}

static void TestQuoteLevelCommands() {
    auto doc = std::make_shared<UCRichDocument>(
        ImportHTMLToRichDocument("<p>one</p><p>two</p><p>three</p>"));
    UCRichDocumentEditor editor;
    editor.SetDocument(doc);

    // Every block the selection touches moves; one that it only ends at the
    // start of does not.
    editor.SetSelection(RichDocPosition(0, 1), RichDocPosition(2, 0));
    editor.IncreaseQuoteLevel();
    CHECK_EQ(doc->blocks[0].quoteLevel, 1);
    CHECK_EQ(doc->blocks[1].quoteLevel, 1);
    CHECK_EQ(doc->blocks[2].quoteLevel, 0);
    editor.IncreaseQuoteLevel();
    CHECK_EQ(doc->blocks[1].quoteLevel, 2);

    // Just the caret's paragraph, one level out; undo puts it back.
    editor.SetCaret(RichDocPosition(1, 2));
    editor.DecreaseQuoteLevel();
    CHECK_EQ(doc->blocks[1].quoteLevel, 1);
    CHECK_EQ(doc->blocks[0].quoteLevel, 2);
    CHECK(editor.Undo());
    CHECK_EQ(doc->blocks[1].quoteLevel, 2);

    // Out of an unquoted paragraph there is nowhere to go, and no undo step
    // is recorded for it.
    editor.SetCaret(RichDocPosition(2, 0));
    editor.DecreaseQuoteLevel();
    CHECK_EQ(doc->blocks[2].quoteLevel, 0);
    CHECK(editor.Undo());                                       // undoes the earlier change instead
    CHECK_EQ(doc->blocks[1].quoteLevel, 1);
    CHECK_EQ(doc->blocks[0].quoteLevel, 1);

    // The level has a ceiling. (Undo put the caret back where its edit was.)
    editor.SetCaret(RichDocPosition(2, 0));
    for (int i = 0; i < 20; ++i) editor.IncreaseQuoteLevel();
    CHECK_EQ(doc->blocks[2].quoteLevel, 8);
}

static void TestDirectionAndPasteOptions() {
    std::cout << "\n--- dir, preAsCodeBlock, skipWordListLabels ---\n";
    // dir="rtl" on the body or a block reaches its paragraphs; dir="ltr"
    // inside turns it back.
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<body dir=\"rtl\"><p>first</p><div dir=\"ltr\"><p>second</p></div><ul><li>item</li></ul></body>");
    CHECK(doc.blocks.size() == 3);
    if (doc.blocks.size() == 3) {
        CHECK(doc.blocks[0].rightToLeft);
        CHECK(!doc.blocks[1].rightToLeft);
        CHECK(doc.blocks[2].type == RichBlockType::ListItem && doc.blocks[2].rightToLeft);
    }
    // CSS margins are physical: a right-to-left paragraph's left margin is
    // its "right" indent (its indents are mirrored), a left-to-right one's
    // its left indent.
    doc = ImportHTMLToRichDocument(
        "<p dir=\"rtl\" style=\"margin-left: 48px\">first</p><p style=\"margin-left: 48px\">second</p>");
    CHECK(doc.blocks.size() == 2);
    if (doc.blocks.size() == 2) {
        CHECK_EQ(doc.blocks[0].leftIndentPt, 0.0f);
        CHECK_EQ(doc.blocks[0].rightIndentPt, 36.0f);
        CHECK_EQ(doc.blocks[1].leftIndentPt, 36.0f);
        CHECK_EQ(doc.blocks[1].rightIndentPt, 0.0f);
    }

    // <pre>: monospaced lines of a paragraph by default (a mail's quoted
    // plain text), a code block with preAsCodeBlock (a paste).
    const std::string pre = "<pre>int a;\n\treturn a;\n</pre>";
    doc = ImportHTMLToRichDocument(pre);
    CHECK(doc.blocks.size() == 1 && doc.blocks[0].type == RichBlockType::Paragraph);
    if (!doc.blocks.empty()) {
        CHECK_EQ(Text(doc.blocks[0]), std::string("int a;\n return a;"));   // a tab is a space in text
        CHECK(!doc.blocks[0].runs.empty() && doc.blocks[0].runs[0].code);
    }
    HTMLRichImportOptions paste;
    paste.preAsCodeBlock = true;
    paste.skipWordListLabels = true;
    doc = ImportHTMLToRichDocument("<p>before</p>" + pre + "<p>after</p>", paste);
    CHECK(doc.blocks.size() == 3);
    if (doc.blocks.size() == 3) {
        CHECK(doc.blocks[1].type == RichBlockType::CodeBlock);
        CHECK_EQ(Text(doc.blocks[1]), std::string("int a;\n\treturn a;"));   // a code line keeps its tab
        CHECK(!doc.blocks[1].runs.empty() && !doc.blocks[1].runs[0].code);   // the block is code already
        CHECK_EQ(Text(doc.blocks[2]), std::string("after"));
    }

    // A list label Word types out where no list item takes it - a numbered
    // heading: kept by default (a browser shows it), left out with
    // skipWordListLabels.
    const std::string heading =
        "<h2 style='mso-list:l1 level1 lfo2'><![if !supportLists]>"
        "<span style='mso-list:Ignore'>1.<span>&nbsp;&nbsp;</span></span><![endif]>Introduction</h2>";
    doc = ImportHTMLToRichDocument(heading);
    CHECK(doc.blocks.size() == 1 && doc.blocks[0].type == RichBlockType::Heading
          && Contains(Text(doc.blocks[0]), "1.") && Contains(Text(doc.blocks[0]), "Introduction"));
    doc = ImportHTMLToRichDocument(heading, paste);
    CHECK(doc.blocks.size() == 1 && Text(doc.blocks[0]) == "Introduction");
}

// One paragraph of Word's list HTML, as Word puts it on the clipboard and
// Outlook sends it: the level in mso-list, the label typed out in front.
static std::string WordItem(int level, const std::string& label, const std::string& text,
                            const std::string& labelFont = "") {
    return "<p class=MsoListParagraph style='margin-left:" + std::to_string(36 * level)
         + "pt;text-indent:-18pt;mso-list:l0 level" + std::to_string(level) + " lfo1'>"
         + "<![if !supportLists]>"
         + (labelFont.empty() ? std::string("<span>") : "<span style='font-family:" + labelFont + "'>")
         + "<span style='mso-list:Ignore'>" + label
         + "<span style='font:7.0pt \"Times New Roman\"'>&nbsp;&nbsp;&nbsp; </span></span></span>"
         + "<![endif]>" + text + "<o:p></o:p></p>";
}

static void TestWordLists() {
    std::cout << "\n--- Word list paragraphs ---\n";
    // Bullets in Word's symbol fonts, three levels deep.
    UCRichDocument doc = ImportHTMLToRichDocument(
        WordItem(1, "\xC2\xB7", "First", "Symbol") + WordItem(1, "\xC2\xB7", "Second", "Symbol")
        + WordItem(2, "o", "Inner", "\"Courier New\"") + WordItem(3, "\xC2\xA7", "Deepest", "Wingdings"));
    CHECK_EQ(doc.blocks.size(), size_t(4));
    if (doc.blocks.size() == 4) {
        for (const RichDocBlock& block : doc.blocks) {
            CHECK(block.type == RichBlockType::ListItem && !block.orderedList);
        }
        CHECK_EQ(Text(doc.blocks[0]), std::string("First"));   // the label is the marker, not text
        CHECK(doc.blocks[0].listLevel == 0 && doc.blocks[0].bulletText.empty());
        CHECK(doc.blocks[2].listLevel == 1 && doc.blocks[2].bulletText == "\xE2\x97\xA6");   // ◦
        CHECK(doc.blocks[3].listLevel == 2 && doc.blocks[3].bulletText == "\xE2\x96\xAA");   // ▪
    }

    // Numbers, letters under them, and the count going on after them.
    doc = ImportHTMLToRichDocument(WordItem(1, "1.", "One") + WordItem(1, "2.", "Two")
                                   + WordItem(2, "a.", "Two a") + WordItem(2, "b.", "Two b")
                                   + WordItem(1, "3.", "Three"));
    CHECK_EQ(doc.blocks.size(), size_t(5));
    if (doc.blocks.size() == 5) {
        CHECK(doc.blocks[0].orderedList && doc.blocks[0].numberFormat == RichNumberFormat::Decimal);
        CHECK(doc.blocks[2].orderedList && doc.blocks[2].listLevel == 1
              && doc.blocks[2].numberFormat == RichNumberFormat::LowerLetter);
        // The model counts these itself: no item needs a number of its own.
        for (const RichDocBlock& block : doc.blocks) CHECK_EQ(block.listStartNumber, 0);
        CHECK_EQ(RichDocOrderedItemNumber(doc.blocks, 4), 3);
        CHECK_EQ(RichDocOrderedItemNumber(doc.blocks, 3), 2);
        CHECK_EQ(Text(doc.blocks[4]), std::string("Three"));
    }

    // A list that starts at 4, and one Word continues past a paragraph.
    doc = ImportHTMLToRichDocument(WordItem(1, "4.", "Four") + WordItem(1, "5.", "Five")
                                   + "<p>A note.</p>" + WordItem(1, "6)", "Six"));
    CHECK_EQ(doc.blocks.size(), size_t(4));
    if (doc.blocks.size() == 4) {
        CHECK_EQ(doc.blocks[0].listStartNumber, 4);
        CHECK_EQ(doc.blocks[1].listStartNumber, 0);
        CHECK_EQ(RichDocOrderedItemNumber(doc.blocks, 1), 5);
        CHECK_EQ(RichDocOrderedItemNumber(doc.blocks, 3), 6);
    }

    // Roman numerals, and an "i." that is the ninth letter.
    doc = ImportHTMLToRichDocument(WordItem(1, "i.", "one") + WordItem(1, "ii.", "two")
                                   + WordItem(1, "iv.", "four") + WordItem(1, "(v)", "five"));
    CHECK_EQ(doc.blocks.size(), size_t(4));
    if (doc.blocks.size() == 4) {
        for (const RichDocBlock& block : doc.blocks) CHECK(block.numberFormat == RichNumberFormat::LowerRoman);
        CHECK_EQ(RichDocOrderedItemNumber(doc.blocks, 2), 4);   // iii. skipped
        CHECK_EQ(RichDocOrderedItemNumber(doc.blocks, 3), 5);
    }
    doc = ImportHTMLToRichDocument(WordItem(1, "h.", "eighth") + WordItem(1, "i.", "ninth")
                                   + WordItem(1, "A.", "upper") + WordItem(1, "IV.", "four"));
    CHECK_EQ(doc.blocks.size(), size_t(4));
    if (doc.blocks.size() == 4) {
        CHECK(doc.blocks[1].numberFormat == RichNumberFormat::LowerLetter);
        CHECK_EQ(RichDocOrderedItemNumber(doc.blocks, 1), 9);
        CHECK(doc.blocks[2].numberFormat == RichNumberFormat::UpperLetter);
        CHECK(doc.blocks[3].numberFormat == RichNumberFormat::UpperRoman);
        CHECK_EQ(RichDocOrderedItemNumber(doc.blocks, 3), 4);
    }

    // An item with nothing typed in it is still an item.
    doc = ImportHTMLToRichDocument(WordItem(1, "1.", "One") + WordItem(1, "2.", ""));
    CHECK(doc.blocks.size() == 2 && doc.blocks[1].type == RichBlockType::ListItem);

    // The same paragraphs in a table cell are lines of that cell, their
    // labels spelled out (the model has no list in a cell).
    doc = ImportHTMLToRichDocument("<table><tr><td>" + WordItem(1, "1.", "One") + WordItem(1, "2.", "Two")
                                   + "</td><td>x</td></tr></table>");
    CHECK(doc.blocks.size() == 1 && doc.blocks[0].type == RichBlockType::Table);
    if (doc.blocks.size() == 1 && !doc.blocks[0].tableRows.empty() && !doc.blocks[0].tableRows[0].cells.empty()) {
        const std::string cell = UCRichDocumentEditor::RunsText(doc.blocks[0].tableRows[0].cells[0].runs);
        CHECK(Contains(cell, "1.") && Contains(cell, "One") && Contains(cell, "2.") && Contains(cell, "\n"));
    }
}

static void TestPreNewlines() {
    std::cout << "\n--- <pre> and its newlines ---\n";
    HTMLRichImportOptions code;
    code.preAsCodeBlock = true;
    for (const HTMLRichImportOptions& options : {HTMLRichImportOptions{}, code}) {
        // The newline right after <pre> is not content - and only that one.
        UCRichDocument doc = ImportHTMLToRichDocument("<pre>\nfirst\nsecond</pre>", options);
        CHECK(doc.blocks.size() == 1 && Text(doc.blocks[0]) == "first\nsecond");
        doc = ImportHTMLToRichDocument("<pre>\n\nafter a blank line</pre>", options);
        CHECK(doc.blocks.size() == 1 && Text(doc.blocks[0]) == "\nafter a blank line");
        doc = ImportHTMLToRichDocument("<pre>\r\n\r\n\r\ntwo blank lines</pre>", options);
        CHECK(doc.blocks.size() == 1 && Text(doc.blocks[0]) == "\n\ntwo blank lines");
        // After <code> a newline is content again, as in a browser.
        doc = ImportHTMLToRichDocument("<pre><code>\nx</code></pre>", options);
        CHECK(doc.blocks.size() == 1 && Text(doc.blocks[0]) == "\nx");
    }
}

// A run's font size goes into the HTML as CSS, and CSS numbers are
// dot-decimal. ToHTML wrote it with std::to_string, which renders through
// LC_NUMERIC - and the Linux backend sets that from the desktop - so on a
// German or French desktop a 24.5 pt run came out as "24,500000pt", which no
// CSS reader takes: pasted, mailed or read back it lost its size. Skipped where
// the C library has no comma-decimal locale installed (a bare CI image often
// has only "C"), rather than failing for a missing locale.
static void TestFontSizeIgnoresLocale() {
    const char* original = std::setlocale(LC_NUMERIC, nullptr);
    const std::string saved = original ? original : "C";
    const char* commaLocale = nullptr;
    for (const char* candidate : {"de_DE.UTF-8", "de_DE.utf8", "fr_FR.UTF-8", "de_DE"}) {
        if (std::setlocale(LC_NUMERIC, candidate)) { commaLocale = candidate; break; }
    }
    if (!commaLocale) {
        std::cout << "SKIP TestFontSizeIgnoresLocale: no comma-decimal locale installed\n";
        return;
    }

    UCRichDocument doc;
    RichDocBlock block;
    RichTextRun run;
    run.text = "sized";
    run.fontSizePt = 24.5f;
    block.runs.push_back(run);
    doc.blocks.push_back(block);
    const std::string html = doc.ToHTML();
    CHECK(Contains(html, "font-size:24.5pt;"));
    CHECK(!Contains(html, "24,5"));
    UCRichDocument back = ImportHTMLToRichDocument(html);
    CHECK(!back.blocks.empty() && !back.blocks[0].runs.empty() &&
          back.blocks[0].runs[0].fontSizePt > 24.4f && back.blocks[0].runs[0].fontSizePt < 24.6f);

    std::setlocale(LC_NUMERIC, saved.c_str());
}

// A font-family list: with fontInstalled, a run takes the first entry this
// computer has - the font the reading pane drew - and without it the list's
// first name. The check is a fake here, so the result is the same on every
// machine CI runs on.
static void TestFontFamilyLists() {
    std::cout << "\n--- font-family lists ---\n";
    const std::string html =
        "<p><span style=\"font-family: NoSuchFont, sans-serif\">generic</span> "
        "<span style=\"font-family: 'NoSuchFont', Arial, sans-serif\">named</span> "
        "<span style=\"font-family: -apple-system, system-ui, Arial\">system</span> "
        "<span style=\"font-family: NoSuchFont, AlsoMissing\">none</span> "
        "<font face=\"NoSuchFont, Arial\">face</font> "
        "<span style=\"font-family: Georgia\">single</span></p>";
    auto run = [](const UCRichDocument& doc, const std::string& text) -> const RichTextRun* {
        for (const auto& r : doc.blocks.at(0).runs) if (r.text == text) return &r;
        return nullptr;
    };

    HTMLRichImportOptions options;
    std::vector<std::string> asked;
    options.fontInstalled = [&asked](const std::string& family) {
        asked.push_back(family);
        return family == "Arial";
    };
    UCRichDocument doc = ImportHTMLToRichDocument(html, options);
    const RichTextRun* generic = run(doc, "generic");
    CHECK(generic && generic->fontFamily == "sans-serif");
    const RichTextRun* named = run(doc, "named");
    CHECK(named && named->fontFamily == "Arial");
    // system-ui and its vendor names are the interface font: no font of the run's own
    const RichTextRun* system = run(doc, "system");
    CHECK(system && system->fontFamily.empty());
    const RichTextRun* none = run(doc, "none");
    CHECK(none && none->fontFamily.empty());
    const RichTextRun* face = run(doc, "face");
    CHECK(face && face->fontFamily == "Arial");
    // A single name is kept as written, without asking.
    const RichTextRun* single = run(doc, "single");
    CHECK(single && single->fontFamily == "Georgia");
    CHECK(std::find(asked.begin(), asked.end(), "Georgia") == asked.end());

    // Without the check, the list's first name, as before.
    UCRichDocument plain = ImportHTMLToRichDocument(html);
    const RichTextRun* firstName = run(plain, "generic");
    CHECK(firstName && firstName->fontFamily == "NoSuchFont");
}

// A pixel size is three quarters of a point: 9 px stays 6.75 pt (a half
// point made it 7 pt, written back as 9.33 px), round trip after round trip.
static void TestFontSizeQuarterPoints() {
    std::cout << "\n--- font size in quarter points ---\n";
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<p><span style=\"font-size:9px\">nine</span> <span style=\"font-size:13px\">thirteen</span> "
        "<span style=\"font-size:10pt\">ten</span></p>");
    CHECK_EQ(doc.blocks.size(), size_t(1));
    if (doc.blocks.empty()) return;
    auto size = [&](const UCRichDocument& d, const std::string& text) {
        for (const auto& run : d.blocks.at(0).runs) if (run.text == text) return run.fontSizePt;
        return -1.0f;
    };
    CHECK_EQ(size(doc, "nine"), 6.75f);
    CHECK_EQ(size(doc, "thirteen"), 9.75f);
    CHECK_EQ(size(doc, "ten"), 10.0f);
    const std::string html = doc.ToHTML();
    CHECK(Contains(html, "font-size:6.75pt;"));
    UCRichDocument back = ImportHTMLToRichDocument(html);
    CHECK_EQ(size(back, "nine"), 6.75f);
    CHECK_EQ(size(back, "thirteen"), 9.75f);
    CHECK_EQ(back.ToHTML(), html);
}

// A word in a heading set font-weight:normal stays regular: read as
// notBold (the heading's bold would take a plain run over), written back as
// font-weight:normal, and made bold again by the editor's bold.
static void TestHeadingRegularWord() {
    std::cout << "\n--- a regular word in a heading ---\n";
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<h2>Title <span style=\"font-weight:normal\">subtitle</span></h2>"
        "<h3 style=\"font-weight:normal\">quiet</h3>"
        "<p>plain <span style=\"font-weight:normal\">normal</span></p>");
    CHECK_EQ(doc.blocks.size(), size_t(3));
    if (doc.blocks.size() != 3) return;
    auto find = [](const RichDocBlock& block, const std::string& text) -> const RichTextRun* {
        for (const auto& run : block.runs) if (run.text == text) return &run;
        return nullptr;
    };
    const RichTextRun* title = find(doc.blocks[0], "Title ");
    const RichTextRun* subtitle = find(doc.blocks[0], "subtitle");
    CHECK(title && title->bold && !title->notBold);
    CHECK(subtitle && !subtitle->bold && subtitle->notBold);
    const RichTextRun* quiet = find(doc.blocks[1], "quiet");
    CHECK(quiet && !quiet->bold && quiet->notBold);
    // A paragraph is regular already: nothing to say there.
    for (const auto& run : doc.blocks[2].runs) CHECK(!run.notBold);

    const std::string html = doc.ToHTML();
    CHECK(Contains(html, "<h2>Title <span style=\"font-weight:normal;\">subtitle</span></h2>"));
    CHECK(Contains(html, "<h3><span style=\"font-weight:normal;\">quiet</span></h3>"));
    CHECK(Contains(html, "<p>plain normal</p>"));
    CHECK_EQ(ImportHTMLToRichDocument(html).ToHTML(), html);

    // Bold on makes it bold again; clearing the formatting, the heading's own.
    RichCharFormatDelta bold;
    bold.setBold = true;
    bold.bold = true;
    RichTextRun made = *subtitle;
    bold.ApplyTo(made);
    CHECK(made.bold && !made.notBold);
    RichTextRun cleared = *subtitle;
    RichCharFormatDelta none;
    none.setBold = none.setNotBold = true;
    none.ApplyTo(cleared);
    CHECK(!cleared.bold && !cleared.notBold);
}

// A heading is bold already: its text goes out without a <b> of its own,
// round trip after round trip, while a bold word in a paragraph keeps one.
static void TestHeadingNotBoldTwice() {
    std::cout << "\n--- heading not bold twice ---\n";
    UCRichDocument doc = ImportHTMLToRichDocument("<h2>Title <i>here</i></h2><p>a <b>bold</b> word</p>");
    CHECK_EQ(doc.blocks.size(), size_t(2));
    if (doc.blocks.size() != 2) return;
    CHECK(doc.blocks[0].type == RichBlockType::Heading);
    std::string html = doc.ToHTML();
    CHECK(Contains(html, "<h2>Title <i>here</i></h2>"));
    CHECK(!Contains(html, "<h2><b>"));
    CHECK(Contains(html, "<b>bold</b>"));
    // Written and read again, it is the same.
    const std::string again = ImportHTMLToRichDocument(html).ToHTML();
    CHECK_EQ(again, html);
    // A heading style's bold (a document made in the editor) too.
    UCRichDocument made;
    RichDocBlock heading;
    heading.type = RichBlockType::Heading;
    heading.headingLevel = 1;
    RichTextRun text;
    text.text = "Made";
    text.bold = true;
    heading.runs = {text};
    made.blocks = {heading};
    CHECK(Contains(made.ToHTML(), "<h1>Made</h1>"));
}

// line-height on a paragraph, a heading and a list item: read as the
// paragraph's line spacing and written back by ToHTML, so a text edited
// as a rich document (UltraPress's text blocks) keeps its page's spacing.
static void TestLineHeight() {
    std::cout << "\n--- line-height ---\n";
    UCRichDocument doc = ImportHTMLToRichDocument(
        "<p style=\"line-height:2\">double</p>"
        "<p style=\"line-height:1.5\">one and a half</p>"
        "<p style=\"line-height:28px\">set</p>"
        "<p style=\"font-size:20px;line-height:150%\">percent</p>"
        "<p style=\"line-height:normal\">normal</p>"
        "<p>none</p>"
        "<h2 style=\"line-height:1.2\">heading</h2>"
        "<ul><li style=\"line-height:2.4\">item</li></ul>"
        "<div style=\"line-height:2\"><p>inherited</p></div>");
    CHECK_EQ(doc.blocks.size(), size_t(9));
    if (doc.blocks.size() != 9) return;
    auto about = [](float a, float b) { return std::abs(a - b) < 0.005f; };
    // A plain number: a multiple of the font size, the same multiple of
    // CSS's normal 1.2-size line.
    CHECK(about(doc.blocks[0].lineSpacing, 2.0f / 1.2f) && doc.blocks[0].lineHeightPt == 0.0f);
    CHECK(about(doc.blocks[1].lineSpacing, 1.25f));
    // A length or percentage: a set height, exactly.
    CHECK(about(doc.blocks[2].lineHeightPt, 21.0f) && doc.blocks[2].lineSpacing == 0.0f && !doc.blocks[2].lineHeightAtLeast);
    CHECK(about(doc.blocks[3].lineHeightPt, 22.5f));                 // 150% of 20 px = 30 px
    // normal, or none: the font's own line.
    for (size_t i : {size_t(4), size_t(5)}) CHECK(doc.blocks[i].lineSpacing == 0.0f && doc.blocks[i].lineHeightPt == 0.0f);
    CHECK(doc.blocks[6].type == RichBlockType::Heading && about(doc.blocks[6].lineSpacing, 1.0f));
    CHECK(doc.blocks[7].type == RichBlockType::ListItem && about(doc.blocks[7].lineSpacing, 2.0f));
    CHECK(about(doc.blocks[8].lineSpacing, 2.0f / 1.2f));            // inherited from the div

    // Written back as the page had it, and read back the same.
    const std::string html = doc.ToHTML();
    CHECK(Contains(html, "<p style=\"line-height:2;\">double</p>"));
    CHECK(Contains(html, "<p style=\"line-height:1.5;\">one and a half</p>"));
    CHECK(Contains(html, "<p style=\"line-height:21pt;\">set</p>"));
    CHECK(Contains(html, "<p>normal</p>") && Contains(html, "<p>none</p>"));
    CHECK(Contains(html, "<h2 style=\"line-height:1.2;\">"));
    CHECK(Contains(html, "<li style=\"line-height:2.4;\">item"));
    UCRichDocument back = ImportHTMLToRichDocument(html);
    CHECK_EQ(back.blocks.size(), doc.blocks.size());
    for (size_t i = 0; i < std::min(back.blocks.size(), doc.blocks.size()); ++i) {
        CHECK(about(back.blocks[i].lineSpacing, doc.blocks[i].lineSpacing));
        CHECK(about(back.blocks[i].lineHeightPt, doc.blocks[i].lineHeightPt));
    }

    // Word's line spacing (a multiple of the font's line) goes out as the
    // CSS that sets it so: 1.15 lines are 1.38 font sizes.
    UCRichDocument word;
    RichDocBlock spaced;
    RichTextRun words;
    words.text = "Word";
    spaced.runs = {words};
    spaced.lineSpacing = 1.15f;
    word.blocks = {spaced};
    CHECK(Contains(word.ToHTML(), "line-height:1.38;"));
}

int main() {
    TestParagraphsAndRuns();
    TestLineBreaksAndDivs();
    TestHeadingsAndAlignment();
    TestLists();
    TestQuotes();
    TestCharacterStyles();
    TestImages();
    TestTables();
    TestSerializingQuotes();
    TestEditingQuotes();
    TestQuoteLevelCommands();
    TestDirectionAndPasteOptions();
    TestWordLists();
    TestPreNewlines();
    TestFontSizeIgnoresLocale();
    TestFontFamilyLists();
    TestLineHeight();
    TestHeadingNotBoldTwice();
    TestFontSizeQuarterPoints();
    TestHeadingRegularWord();

    if (failures == 0) {
        std::cout << "ALL TESTS PASSED (" << checks << " checks)\n";
        return 0;
    }
    std::cout << failures << " FAILURES of " << checks << " checks\n";
    return 1;
}
