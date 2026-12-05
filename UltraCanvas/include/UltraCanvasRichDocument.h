// include/UltraCanvasRichDocument.h
// UCRichDocument — shared intermediate model for word-processing documents.
// Format readers (ODT, DOCX) produce it; format writers and the
// Markdown/HTML/plain-text serializers consume it, so no format is ever
// coupled directly to a UI element. See Docs/UltraCanvas/ODT-DOCX-Support-Proposal.md.
// The model is deliberately UI-free: only std types, no framework headers.
// FromHTML reads Word's list paragraphs as list items.
// ConcatenateRunText counts the first run's line break.
// Version: 1.24.0 - RichTextRun::notBold: a regular word in a paragraph that is bold of its own (a heading)
// Version: 1.23.1 - RichTabStop::positionPt: from the column's right edge in a right-to-left paragraph
// Version: 1.23.0 - ParagraphStyleOf: what a paragraph takes from its style where it states nothing;
//                   a cell's fill is drawn and written whether or not its table's lines are the document's
// Version: 1.22.0 - RichPageSetup::furnitureSpacingPt: the room between a header or footer and the text
// Version: 1.21.0 - RichPageSetup and RichTabStop compare (operator==), for the page setup and
//                   paragraph dialogs' undo steps
// Version: 1.20.0 - RichChart: every chart of the framework a table can feed (Waterfall, Histogram, Funnel,
//                   Sankey, Gantt, Heatmap, Ternary ... - RichChart::Kind); RichChartSeries::labels, RichChart::bins
// Version: 1.19.0 - UCRichDocument::keptParts: package parts written back unchanged (a .docx theme and font table)
// Version: 1.18.0 - RichShape::ApplyPreset: connectors, double and notched arrows, more stars and polygons,
//                   snipped and rounded rectangles, callouts, more flowchart shapes
// Version: 1.17.0 - RichChart: Radar, Bubble and Stock; RichChartSeries::sizes, smooth; RichChart::filled
// Version: 1.16.0 - UCRichDocument::ChartAsShapes; RichChart's stated axis ranges
// Version: 1.15.0 - RichChart: a chart's data in its frame (RichTextFrame::chart)
// Version: 1.14.0 - RichTextRun::lineSpacing: a cell paragraph's own line multiple
// Version: 1.13.0 - RichDocBlock::tableAutoFit; UCRichDocument::breakAfterSlash
// Version: 1.12.0 - RichDocBlock::columnBreakBefore; RichTextFrame::nestedTable; RichTableCell::lineHeightPt,
//                   lineHeightAtLeast, lineSpacing; imageRotationDeg for a picture in the line too
// Version: 1.11.0 - RichDocumentHTMLOptions::headingId and codeBlock: anchors and highlighted code for a web page
// Version: 1.10.0 - RichTextRun::imageRotationDeg: a floating picture turned about its centre
// Version: 1.9.0 - RichTextRun::emptyLineHeightPt; UCRichDocument::letterKerning, fontLineGap, paragraphSpacingInCells
// Version: 1.8.0 - Pattern fills (RichShape::fillPattern, patternBackColor, PatternBit)
// Version: 1.7.0 - Gradient fills (RichShape::gradientStops), a drawing's own size
//                  (RichTextFrame::drawingWidthPt / drawingHeightPt)
// Version: 1.8.0 - a section's own header and footer (RichSectionSetup::furniture,
//                  UCRichDocument::sectionFurniture, FurnitureFor, AllFurniture) and its pages' margins
// Version: 1.7.0 - RichTableRow::heightPt / heightExact: a table row's height as the document sets it
// Version: 1.6.0 - Drawn shapes (RichShape, RichTextFrame::shapes)
// Version: 1.5.0 - Text frames (RichTextRun::frameIndex, UCRichDocument::frames)
//                  and floats placed from the page or its margins
//                  (floatHorizontalFrom / floatVerticalFrom / floatVerticalAlign)
// Version: 1.4.0 - RichTextRun::letterSpacingPt: a run's own room between its letters;
//                  RichStyleCharacter::letterSpacingPt: a character style's
// Version: 1.3.3
// Last Modified: 2026-11-27
// Author: UltraCanvas Framework
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <limits>
#include <string>
#include <vector>

namespace UltraCanvas {

enum class RichTextAlign {
    Default,
    Left,
    Center,
    Right,
    Justify
};

// One contiguous span of identically-formatted text inside a block.
struct RichTextRun {
    std::string text;               // UTF-8; may contain '\n' only via lineBreakBefore handling
    bool bold = false;
    // Set in a regular weight where its paragraph is bold of its own: a word
    // of a heading set font-weight:normal. A heading is bold whatever its
    // runs say, so a run that is only not bold is still drawn bold there.
    bool notBold = false;
    bool italic = false;
    bool underline = false;
    bool strikethrough = false;
    bool code = false;              // monospace/inline-code intent
    bool subscript = false;
    bool superscript = false;
    bool math = false;              // text is LaTeX math source, typeset inline ($...$)
    std::string linkTarget;         // non-empty => hyperlink around this run
    std::string fontFamily;         // empty = inherit
    float fontSizePt = 0.0f;        // 0 = inherit
    std::string color;              // "#RRGGBB" or empty = inherit
    std::string highlightColor;     // background behind the text, "#RRGGBB"; empty = none
    // Extra room between the letters of this run, in points - Word's
    // character spacing, CSS letter-spacing, a drawing's tracking of some of
    // its words; below 0 sets them closer. Unset = the view's own (the
    // editor's RichTextEditStyle::letterSpacing, normally the font's).
    std::optional<float> letterSpacingPt;
    bool lineBreakBefore = false;   // hard line break precedes this run (within the same paragraph)
    // An empty line exactly this tall (points; 0 = a line of the run's font):
    // set on a run without text that follows a line break. A table cell keeps
    // its paragraphs as lines, and the room between two of them - a
    // paragraph's space before and after - as such a line.
    float emptyLineHeightPt = 0.0f;
    // In a table cell: this run's lines are that multiple of its font's own
    // line (0 = as the cell says, RichTableCell::lineSpacing). A cell keeps
    // its paragraphs as lines; one set tighter or wider than the others - a
    // heading at 70% - says so on its runs.
    float lineSpacing = 0.0f;

    // ===== INLINE IMAGE =====
    // A run with mediaIndex >= 0 IS a picture sitting in the run of text - a
    // logo mid-sentence, an icon in a heading - rather than a paragraph of its
    // own (that is RichBlockType::Image). Its `text` is a single U+FFFC OBJECT
    // REPLACEMENT CHARACTER, the standard placeholder for an inline attachment:
    // it gives the picture one character's worth of the block's text, so the
    // caret steps over it, a selection covers it and Backspace deletes it, all
    // without any position needing to know it is not a letter.
    int mediaIndex = -1;                // index into UCRichDocument::media
    float imageWidthPt = 0.0f;          // 0 = use the image's own size
    float imageHeightPt = 0.0f;
    std::string imageAltText;

    // ===== FLOATING PICTURE =====
    // A picture anchored to its paragraph instead of sitting in the line -
    // Word's <wp:anchor>, ODF's paragraph- or character-anchored frame. Its
    // placeholder stays in the text where it was anchored (so it moves with
    // its paragraph and a selection still covers it), but it takes no room in
    // the line: it is placed at the paragraph's top, at the column's left or
    // right edge (or imageOffsetXPt from the left), and the text wraps round
    // it as imageWrap says.
    enum class ImageWrap {
        Inline,         // in the line (not floating)
        Square,         // text flows beside it
        TopAndBottom,   // text stops above it and resumes below it
        BehindText,     // drawn under the text, which ignores it
        InFrontOfText   // drawn over the text, which ignores it
    };
    ImageWrap imageWrap = ImageWrap::Inline;
    // Left / Right / Center of the text column; Default = imageOffsetXPt from
    // its left edge.
    RichTextAlign imageFloatAlign = RichTextAlign::Left;
    float imageOffsetXPt = 0.0f;
    float imageOffsetYPt = 0.0f;        // from the top of its paragraph
    // A picture turned about its centre, clockwise: its size and offsets are
    // those of the box before it is turned (Word's a:xfrm rot).
    float imageRotationDeg = 0.0f;
    // What the offsets and the alignment count from. By default a float is
    // placed across the text column and down from its paragraph; a
    // letterhead's frames are placed from the page's edges (Page) or from
    // the top-left corner of its text area (Margin). imageFloatAlign then
    // aligns within that area, and floatVerticalAlign aligns down it
    // (Top = imageOffsetYPt from its top).
    enum class FloatOrigin { Paragraph, Margin, Page };
    FloatOrigin floatHorizontalFrom = FloatOrigin::Margin;     // Paragraph counts as Margin across
    FloatOrigin floatVerticalFrom = FloatOrigin::Paragraph;
    enum class FloatVerticalAlign { Top, Middle, Bottom };
    FloatVerticalAlign floatVerticalAlign = FloatVerticalAlign::Top;

    bool IsFloatingImage() const { return IsInlineImage() && imageWrap != ImageWrap::Inline; }

    // ===== TEXT FRAME =====
    // A text box floating like a picture - a letterhead's sender block, a
    // boxed note: ODF's draw:frame with a draw:text-box, Word's text box. Its
    // paragraphs are UCRichDocument::frames[frameIndex]; the run is one U+FFFC
    // placeholder carrying its size (imageWidthPt; imageHeightPt 0 = as tall
    // as its text), wrap and placement in the image fields above.
    int frameIndex = -1;
    bool IsTextFrame() const { return frameIndex >= 0; }
    // A picture or text frame placed apart from the line.
    bool IsFloatingObject() const { return (IsInlineImage() || IsTextFrame()) && imageWrap != ImageWrap::Inline; }

    // A footnote or endnote reference: the note is UCRichDocument::notes
    // [noteIndex]. `text` is the mark as last shown ("3", "iv"), superscript;
    // views and writers number the references in document order.
    int noteIndex = -1;
    bool IsNoteReference() const { return noteIndex >= 0; }

    // The comments (UCRichDocument::comments) this text is under, by index.
    std::vector<int> commentIds;

    // A tracked change: text inserted, or deleted but kept (shown struck
    // through) until the change is accepted or rejected. `revision` is its
    // UCRichDocument::revisions entry (who, when). Exports that give the
    // text alone (Markdown, HTML, plain text) leave deleted text out.
    enum class Change { Unchanged, Inserted, Deleted };
    Change change = Change::Unchanged;
    int revision = -1;
    bool IsDeleted() const { return change == Change::Deleted; }

    // The named character style (UCRichDocument::styles) this run was given,
    // "" for none. Its properties are already in the run's own fields; the
    // name is what lets a change to the style reach the run.
    std::string characterStyleId;

    // A field whose text depends on where it is drawn: a header's "Page 3
    // of 7". `text` holds the value it was last shown with, which is what
    // plain-text output and a view without pages use.
    //   Sequence       a caption's number: the Nth `fieldArgument` ("Figure")
    //                  of the document (UCRichDocument::UpdateFields)
    //   Reference      the text of the bookmark `fieldArgument` - "Figure 3"
    //                  when the bookmark is on a caption, else its paragraph
    //   PageReference  the page the bookmark `fieldArgument` is on (a paged
    //                  view fills it in; a table of contents' page numbers)
    enum class Field { Plain, PageNumber, PageCount, Sequence, Reference, PageReference };
    Field field = Field::Plain;
    std::string fieldArgument;

    static constexpr const char* kObjectReplacement = "\xEF\xBF\xBC";   // U+FFFC

    bool IsInlineImage() const { return mediaIndex >= 0; }

    bool HasSameFormatting(const RichTextRun& other) const {
        // Two pictures are never one run, and a picture never merges into the
        // text beside it: each placeholder has to stay its own run, because the
        // run is what carries which picture it is.
        if (IsInlineImage() || other.IsInlineImage()) return false;
        if (IsTextFrame() || other.IsTextFrame()) return false;
        return bold == other.bold && notBold == other.notBold && italic == other.italic && underline == other.underline
            && strikethrough == other.strikethrough && code == other.code
            && subscript == other.subscript && superscript == other.superscript
            && math == other.math && linkTarget == other.linkTarget && fontFamily == other.fontFamily
            && fontSizePt == other.fontSizePt && color == other.color
            && letterSpacingPt == other.letterSpacingPt
            && lineSpacing == other.lineSpacing
            && highlightColor == other.highlightColor && characterStyleId == other.characterStyleId
            && commentIds == other.commentIds && change == other.change && revision == other.revision
            && field == Field::Plain && other.field == Field::Plain   // a field stays its own run
            && noteIndex < 0 && other.noteIndex < 0;                  // and so does a note mark
    }
};

// Embedded binary resource (images). Blocks reference media by index so the
// same picture used twice is stored once.
struct RichDocMedia {
    std::string name;               // package-local name, e.g. "image1.png"
    std::string mimeType;           // e.g. "image/png"
    std::vector<uint8_t> data;
};

// A part of the package a document was read from that the model has no place
// for, written back unchanged when the document is saved in the same format.
// The DOCX reader keeps the theme (its colour scheme and heading and body
// fonts, which Word's colour picker and font list offer) and the font table
// (each font's family, pitch and alternatives); a part that refers to other
// parts (an embedded font, a picture) is not kept, since those would be
// missing. Only the writer of `format` writes one.
struct RichDocKeptPart {
    std::string format;             // the writer that writes it: "docx"
    std::string name;               // its name in the package: "word/theme/theme1.xml"
    std::string contentType;
    std::string relationshipType;   // how the main part's relationships name it
    std::string data;
};

// How an ordered list level spells its number.
enum class RichNumberFormat {
    Decimal,        // 1 2 3
    DecimalZero,    // 01 02 ... 10
    LowerLetter,    // a b ... z aa
    UpperLetter,    // A B ... Z AA
    LowerRoman,     // i ii iii iv
    UpperRoman,     // I II III IV
    NoNumber        // the level shows no number of its own (not "None": X11 defines that)
};

// `number` spelled in `format` ("iv", "AB", "07"; "" for None).
std::string FormatListNumber(int number, RichNumberFormat format);

enum class RichBlockType {
    Paragraph,
    Heading,        // headingLevel 1..6
    ListItem,       // orderedList + listLevel (0-based nesting)
    CodeBlock,      // runs hold raw lines separated by lineBreakBefore
    BlockQuote,
    Table,
    Image,          // standalone image paragraph; mediaIndex into media
    HorizontalRule,
    PageBreak,
    MathBlock       // display formula; runs hold the LaTeX source lines (lineBreakBefore)
};

// ===== PARAGRAPH GEOMETRY =====
// Lengths are in points, the unit the formats use (ODF cm/in, Word twips) and
// the one run font sizes use, so a view keeps indents and tab stops in
// proportion to the text however it scales.

enum class RichTabKind {
    Left,       // text starts at the stop
    Center,     // text is centred on the stop
    Right,      // text ends at the stop
    Decimal     // the decimal separator sits on the stop (amounts in a column)
};

struct RichTabStop {
    // From the text column's left edge (not the indent); from its right edge
    // in a right-to-left paragraph, whose tab stops are mirrored.
    float positionPt = 0.0f;
    RichTabKind kind = RichTabKind::Left;
    bool operator==(const RichTabStop& other) const = default;
};

// A section of a document: its text in `columns` columns, `columnGapPt`
// apart, starting on a new page or (continuous) below the section before.
struct RichSectionSetup {
    int columns = 1;
    float columnGapPt = 36.0f;
    bool newPage = false;
    // The section's own header and footer: an index into
    // UCRichDocument::sectionFurniture, or -1 for the document's
    // (pageFurniture / firstPageFurniture). A letter of several page styles -
    // a cover without a header, pages with one - has a section each.
    int furniture = -1;
    // Where the section's pages put their body and furniture, when that
    // differs from the document's page (RichPageSetup's fields of the same
    // names, points); < 0 = the document's.
    float marginTopPt = -1.0f, marginBottomPt = -1.0f;
    float headerTopPt = -1.0f, footerBottomPt = -1.0f;
    bool operator==(const RichSectionSetup& other) const {
        return columns == other.columns && columnGapPt == other.columnGapPt && newPage == other.newPage
            && furniture == other.furniture && marginTopPt == other.marginTopPt
            && marginBottomPt == other.marginBottomPt && headerTopPt == other.headerTopPt
            && footerBottomPt == other.footerBottomPt;
    }
};

enum class RichVerticalAlign { Top, Middle, Bottom };

// How a border line is drawn. Formats name many more (Word has ~25 line
// types); these are the ones a reader keeps apart, and every other type maps
// to the nearest of them (thick-thin pairs to Double, dash-dot to Dashed).
enum class RichBorderStyle { Solid, Dotted, Dashed, Double };

// One side of a table cell's frame. widthPt 0 = no line.
struct RichBorder {
    float widthPt = 0.0f;
    std::string color;              // "#RRGGBB"; empty = automatic (black)
    RichBorderStyle style = RichBorderStyle::Solid;
    bool IsVisible() const { return widthPt > 0.0f; }
    bool operator==(const RichBorder& other) const {
        return widthPt == other.widthPt && color == other.color && style == other.style;
    }
};

// Word's w:val / ODF's line keyword for a style, and back. Unknown names read
// as the nearest drawable style, so "thinThickSmallGap" is still a double line.
const char* RichBorderStyleWordName(RichBorderStyle style);     // "single", "dotted", ...
const char* RichBorderStyleOdfName(RichBorderStyle style);      // "solid", "dotted", ...
RichBorderStyle RichBorderStyleFromName(const std::string& name);

struct RichTableCell {
    std::vector<RichTextRun> runs;
    int columnSpan = 1;
    int rowSpan = 1;
    // Horizontal alignment of the cell's text: a column of amounts is
    // right-aligned, a date column centred. Default = the table's left.
    RichTextAlign align = RichTextAlign::Default;
    // The cell's frame and fill, as the document drew them. The frame is
    // only used when the table's RichDocBlock::tableBordersFromDocument is
    // set; the fill always (a table on the view's own grid has shaded cells
    // too).
    RichBorder borderTop, borderBottom, borderLeft, borderRight;
    std::string backgroundColor;    // "#RRGGBB"; empty = none
    // Where the text sits in a cell taller than it, and the room between the
    // text and the cell's edges (points; < 0 = the view's default).
    RichVerticalAlign verticalAlign = RichVerticalAlign::Top;
    float paddingTopPt = -1.0f, paddingBottomPt = -1.0f, paddingLeftPt = -1.0f, paddingRightPt = -1.0f;
    // The height of the cell's lines of text where its paragraphs set one
    // (points; 0 = each font's own): exactly that, or at least that
    // (lineHeightAtLeast) - Word's w:spacing w:line with "exact" / "atLeast".
    float lineHeightPt = 0.0f;
    bool lineHeightAtLeast = false;
    // ...or a multiple of each font's own line (0 = single): Word's
    // w:line with "auto" (276 = 1.15).
    float lineSpacing = 0.0f;

    // Copies borders and background (a new cell next to this one looks
    // like it).
    void CopyCellFormat(const RichTableCell& from) {
        borderTop = from.borderTop;
        borderBottom = from.borderBottom;
        borderLeft = from.borderLeft;
        borderRight = from.borderRight;
        backgroundColor = from.backgroundColor;
        verticalAlign = from.verticalAlign;
        paddingTopPt = from.paddingTopPt;
        paddingBottomPt = from.paddingBottomPt;
        paddingLeftPt = from.paddingLeftPt;
        paddingRightPt = from.paddingRightPt;
    }
};

struct RichTableRow {
    std::vector<RichTableCell> cells;
    bool header = false;
    // The row's height as the document sets it (points; 0 = as tall as its
    // text): at least this tall, or - heightExact - this tall whatever its
    // text needs. A letter laid out in a table holds its address block down
    // the page with a tall row.
    float heightPt = 0.0f;
    bool heightExact = false;
};

struct RichDocBlock {
    RichBlockType type = RichBlockType::Paragraph;
    std::vector<RichTextRun> runs;      // Paragraph/Heading/ListItem/CodeBlock/BlockQuote
    int headingLevel = 0;               // Heading: 1..6
    bool orderedList = false;           // ListItem
    int listLevel = 0;                  // ListItem: 0-based nesting depth
    // Ordered ListItem: > 0 = the item carries this number, and the siblings
    // after it count on from it. 0 = count from the previous sibling (or 1).
    // Word processors keep one list's numbering running across paragraphs
    // placed between its items ("1. ... <note> 2. ..."), which the model's
    // flat block list cannot see on its own; readers set this on the first
    // item after such an interruption, and on a list that starts at N.
    int listStartNumber = 0;
    // Ordered ListItem: how the label reads. numberTemplate uses Word's
    // notation: %1..%9 stand for the number of list level 1..9 (level 1 =
    // listLevel 0), each in that level's numberFormat, around literal text -
    // "%1.%2." gives "2.3.", "(%1)" gives "(4)". Empty = "%<level>." with this
    // item's own number only, the view's default.
    RichNumberFormat numberFormat = RichNumberFormat::Decimal;
    std::string numberTemplate;
    // Unordered ListItem: the document's bullet (UTF-8, e.g. "–", "✓"). Empty
    // = the view's bullet for the level.
    std::string bulletText;
    // Unordered ListItem: a to-do item. The view draws a box in place of the
    // bullet, ticked when `checked`. Markdown spells it "- [ ]" / "- [x]";
    // ODT and DOCX have no check list of their own, so they carry it the way
    // Word's check boxes read in any word processor: a ☐ or ☒ opening the
    // item's text (see UCRichDocument::ReadCheckboxPrefixes).
    bool checkbox = false;
    bool checked = false;

    // Bookmarks at the start of this block: names, unique in the document,
    // that cross-references (RichTextRun::Field::Reference/PageReference)
    // and links to "#name" point at.
    std::vector<std::string> bookmarks;
    // This block starts a new section, laid out as `section` says; the
    // section runs to the next block that starts one. The first section's
    // setup is UCRichDocument::firstSection.
    bool sectionStart = false;
    RichSectionSetup section;
    // This block starts the next column of its section (Word's column
    // break, ODF's fo:break-before="column"); the next page where the
    // section has one column, or it was in the last.
    bool columnBreakBefore = false;

    // An entry of the table of contents, for a heading of this level (1..9);
    // 0 = an ordinary block. UCRichDocument::UpdateTableOfContents rebuilds
    // the entries.
    int tocLevel = 0;

    // The named paragraph style (UCRichDocument::styles) the block has, "" =
    // the document's default ("Normal"). Like a run's character style, its
    // properties are already in the block's own fields and its runs'.
    std::string styleId;

    // Paragraph geometry (Paragraph, Heading, BlockQuote, CodeBlock; list
    // items keep the view's own list indentation and use only the spacing).
    // Indents are from the text column's edges; firstLineIndentPt is relative
    // to leftIndentPt and negative for a hanging indent.
    float leftIndentPt = 0.0f;
    float rightIndentPt = 0.0f;
    float firstLineIndentPt = 0.0f;
    // Space above / below the paragraph. < 0 = not stated: the view uses its
    // own block spacing. Stated spacing is added, as Word and Writer do.
    float spaceBeforePt = -1.0f;
    float spaceAfterPt = -1.0f;
    // Line spacing as a multiple of single spacing (1.5 = one and a half
    // lines). 0 = single / not stated.
    float lineSpacing = 0.0f;
    // A fixed line height in points instead (Word "exactly" / "at least",
    // ODF fo:line-height="14pt" / style:line-height-at-least). 0 = not set.
    float lineHeightPt = 0.0f;
    bool lineHeightAtLeast = false;     // true: lines are at least this tall
    // The paragraph's own character size and font (its style's, or Word's
    // paragraph mark): what text without a size of its own takes, and what
    // an empty paragraph's line is measured with. 0 / empty = the view's.
    float paragraphFontSizePt = 0.0f;
    std::string paragraphFontFamily;
    // Paragraph frame and fill. Consecutive paragraphs with the same frame
    // form one box, as in Word and Writer (no line between them).
    RichBorder paragraphBorderTop, paragraphBorderBottom, paragraphBorderLeft, paragraphBorderRight;
    std::string paragraphBackground;    // "#RRGGBB"; empty = none
    // Explicit tab stops, sorted by position. Beyond the last one, tabs fall
    // on UCRichDocument::defaultTabStopPt.
    std::vector<RichTabStop> tabStops;

    // How many quotes the block sits inside: 1 for the text of a mail being
    // answered, 2 for what that mail quoted in turn. Unlike the BlockQuote
    // type, which is one quoted paragraph, a level applies to any block - a
    // quoted heading, list, table or picture stays what it is. Views draw a
    // bar per level beside it; HTML output nests <blockquote>, the text
    // serializers put "> " per level in front of its lines.
    int quoteLevel = 0;

    bool HasParagraphGeometry() const {
        return leftIndentPt != 0.0f || rightIndentPt != 0.0f || firstLineIndentPt != 0.0f
            || spaceBeforePt >= 0.0f || spaceAfterPt >= 0.0f || lineSpacing > 0.0f
            || lineHeightPt > 0.0f || HasParagraphFrame() || !tabStops.empty();
    }
    bool HasParagraphFrame() const {
        return paragraphBorderTop.IsVisible() || paragraphBorderBottom.IsVisible()
            || paragraphBorderLeft.IsVisible() || paragraphBorderRight.IsVisible()
            || !paragraphBackground.empty();
    }
    bool SameParagraphFrame(const RichDocBlock& other) const {
        return paragraphBorderTop == other.paragraphBorderTop
            && paragraphBorderBottom == other.paragraphBorderBottom
            && paragraphBorderLeft == other.paragraphBorderLeft
            && paragraphBorderRight == other.paragraphBorderRight
            && paragraphBackground == other.paragraphBackground
            && leftIndentPt == other.leftIndentPt && rightIndentPt == other.rightIndentPt
            && quoteLevel == other.quoteLevel;
    }
    // Copies indents, spacing, line spacing, frame, tab stops and quote
    // level - what a paragraph split in two (Enter) gives the new half.
    void CopyParagraphGeometry(const RichDocBlock& from) {
        quoteLevel = from.quoteLevel;
        leftIndentPt = from.leftIndentPt;
        rightIndentPt = from.rightIndentPt;
        firstLineIndentPt = from.firstLineIndentPt;
        spaceBeforePt = from.spaceBeforePt;
        spaceAfterPt = from.spaceAfterPt;
        lineSpacing = from.lineSpacing;
        lineHeightPt = from.lineHeightPt;
        lineHeightAtLeast = from.lineHeightAtLeast;
        paragraphFontSizePt = from.paragraphFontSizePt;
        paragraphFontFamily = from.paragraphFontFamily;
        paragraphBorderTop = from.paragraphBorderTop;
        paragraphBorderBottom = from.paragraphBorderBottom;
        paragraphBorderLeft = from.paragraphBorderLeft;
        paragraphBorderRight = from.paragraphBorderRight;
        paragraphBackground = from.paragraphBackground;
        tabStops = from.tabStops;
        rightToLeft = from.rightToLeft;
    }
    RichTextAlign align = RichTextAlign::Default;
    // A right-to-left paragraph (Arabic, Hebrew): it starts at the right,
    // and "left" and "right" indents and alignment mean the other side. Text
    // of either direction inside it is still ordered by the Unicode bidi rules.
    bool rightToLeft = false;
    std::string codeLanguage;           // CodeBlock fence language hint
    std::vector<RichTableRow> tableRows;
    // Table: relative column widths (any unit - points as read), one per grid
    // column. Empty = equal columns. A renderer scales them to its width.
    std::vector<float> tableColumnWidths;
    // Table: true when the cells' borders and backgrounds come from a
    // document (ODT/DOCX/DOC), so a cell without borders really has none - a
    // layout table in a letterhead. false (Markdown, a table built in the
    // editor): the view draws its own grid.
    bool tableBordersFromDocument = false;
    // Table: its width and where it sits in the text column. tableWidthPt
    // > 0 = that many points; else tableWidthPercent > 0 = that share of the
    // column; else the whole column. A table narrower than the column is
    // placed by tableAlign (Default/Left: tableIndentPt from the left edge).
    float tableWidthPt = 0.0f;
    float tableWidthPercent = 0.0f;
    RichTextAlign tableAlign = RichTextAlign::Default;
    float tableIndentPt = 0.0f;
    // Table: its columns give way to their content (Word's table layout
    // "autofit", its default): a column narrower than the longest word or
    // the widest picture in it is widened to hold it - at the cost of
    // columns with room to spare, then of the table's width. false: the
    // widths are kept as stated (Word's "fixed" layout, Writer's tables).
    bool tableAutoFit = false;
    int mediaIndex = -1;                // Image
    std::string imageAltText;           // Image
    float imageWidthPt = 0.0f;          // Image: 0 = unknown
    float imageHeightPt = 0.0f;
};

// ===== TABLE GRID =====
// Cells are stored SPARSELY: a cell spanning two columns is one RichTableCell
// with columnSpan 2, and the slot it covers holds no cell of its own; a cell
// spanning two rows appears only in its first row, and the row below simply has
// one fewer cell. So a cell's index within its row is NOT its column, and every
// piece of code that has to know where a cell actually sits - measuring one for
// layout, inserting a column, deleting a row - needs the same walk over the
// grid. This resolves it once.
struct RichTableGridSlot {
    int row = -1;           // model row owning the cell (its ORIGIN row)
    int cellIndex = -1;     // index into that row's cells
    bool origin = false;    // true only at the cell's top-left slot
    bool Occupied() const { return cellIndex >= 0; }
};

struct RichTableGrid {
    int rowCount = 0;
    int columnCount = 0;    // widest row, counting column spans
    std::vector<RichTableGridSlot> slots;   // rowCount * columnCount, row-major

    const RichTableGridSlot& At(int row, int column) const;
    // Grid position of a model cell's top-left corner. False when the cell is
    // not in the grid (an index past the row's cells).
    bool OriginOf(int row, int cellIndex, int& outRow, int& outColumn) const;
    // The model cell occupying (row, column), wherever it originates. False for
    // a slot no cell reaches - a ragged row that ends early.
    bool CellAt(int row, int column, int& outRow, int& outCellIndex) const;

private:
    static const RichTableGridSlot kEmpty;
};

// Resolves `table`'s cells onto the grid they occupy. A non-table block yields
// an empty grid. Spans are clamped so a malformed document (a span reaching
// past the last row, a zero span) still produces a consistent grid rather than
// reading out of bounds.
RichTableGrid BuildTableGrid(const RichDocBlock& table);

// The number an ordered ListItem at `index` displays: its own
// listStartNumber when it has one, else one more than the previous sibling at
// its level, counting back until a paragraph, a shallower item or a switch
// between ordered and bullet ends the list. 0 for anything that is not an
// ordered list item. The one definition renderers and readers share, so what
// a reader intends and what the view draws cannot disagree.
int RichDocOrderedItemNumber(const std::vector<RichDocBlock>& blocks, size_t index);

// The label an ordered ListItem at `index` displays ("3.", "b)", "1.2.",
// "iv."), built from its numberTemplate with each level's current number.
// An ancestor level's number is that of the nearest item of that level above
// (1 when the list has none). "" for anything that is not an ordered item.
std::string RichDocListLabel(const std::vector<RichDocBlock>& blocks, size_t index);

// Word-processor list numbering, as ODT, DOCX and DOC define it: one counter
// per list and nesting level. An item advances its level and restarts every
// deeper level, so a sublist begins again at its start value under each new
// parent item, while items of the same list keep counting across whatever
// paragraphs sit between them.
class RichListNumbering {
public:
    // Number of the next item of list `listKey` at `level` (0-based) whose
    // level starts at `startAt`.
    int Next(const std::string& listKey, int level, int startAt = 1);
    // Makes the next item of that list and level take `number`.
    void Restart(const std::string& listKey, int level, int number);
    // Stores `number` on the ordered item at `index` when the renderer's own
    // count (RichDocOrderedItemNumber) would show something else.
    static void Apply(std::vector<RichDocBlock>& blocks, size_t index, int number);

private:
    struct Counter { int value = 0; bool started = false; int restartAt = 0; };
    std::vector<std::pair<std::string, std::vector<Counter>>> lists_;
    std::vector<Counter>& LevelsOf(const std::string& listKey);
};

// ===== FOOTNOTES AND ENDNOTES =====
// A note's text, referenced from the body by a run with noteIndex. Footnotes
// go at the foot of the page the reference is on, endnotes after the body.
struct RichNote {
    enum class Kind { Footnote, Endnote };
    Kind kind = Kind::Footnote;
    std::vector<RichDocBlock> blocks;
};

// ===== DRAWN SHAPES =====
// A line, rectangle, ellipse or freeform drawn in a frame - Word's drawing
// shapes (DrawingML wps:wsp, VML, Word 97's OfficeArt), ODF's draw:rect,
// draw:line, draw:path - or a group of them. Its box is in points from its
// frame's top-left corner (a group member's from its group's).
struct RichShape {
    enum class Kind { Rectangle, RoundRectangle, Ellipse, Line, Path, Group };
    Kind kind = Kind::Rectangle;
    std::string name;
    float xPt = 0.0f, yPt = 0.0f, widthPt = 0.0f, heightPt = 0.0f;
    float rotationDeg = 0.0f;             // clockwise, about the box's centre
    // Mirrored across (flipH) or down (flipV). A Line runs from the box's
    // top-left to its bottom-right corner; flipped, from another corner.
    bool flipH = false, flipV = false;
    std::string fillColor;                // "#RRGGBB"; empty = not filled
    // A gradient fill: two or more colours along the box (fillColor holds
    // the first, for whatever draws one colour). Linear ones run at
    // gradientAngleDeg - 0 left to right, 90 top to bottom (clockwise);
    // radial ones from the box's centre (position 0) to its corners (1).
    struct GradientStop {
        float position = 0.0f;            // 0..1
        std::string color;                // "#RRGGBB"
    };
    std::vector<GradientStop> gradientStops;
    float gradientAngleDeg = 0.0f;
    bool gradientRadial = false;
    // A pattern fill: Word's preset name ("pct50", "horz", "dnDiag",
    // "smCheck", ...) in fillColor (its foreground) on patternBackColor.
    std::string fillPattern;
    std::string patternBackColor;         // "#RRGGBB"; empty = none (the foreground's lines alone)
    bool HasPattern() const { return !fillPattern.empty(); }
    // A tile of its own (Word 97 stores its patterns as bitmaps) is
    // "bits:" and 16 hex digits, its eight rows top to bottom, high bit left.
    // Whether pixel (x, y) of the pattern's 8 x 8 tile takes the foreground.
    static bool PatternBit(const std::string& pattern, int x, int y);
    // The preset name closest to `pattern` (itself when it is one), for a
    // format that names its patterns.
    static std::string NearestPresetPattern(const std::string& pattern);
    // A picture fill: UCRichDocument::media[fillMediaIndex] repeated at its
    // own size from the box's corner (tiled), or stretched over the box.
    int fillMediaIndex = -1;
    bool fillPictureTiled = true;
    bool HasPictureFill() const { return fillMediaIndex >= 0; }
    // A radial gradient's centre, from 0 to 1 across and down the box.
    float gradientCenterX = 0.5f, gradientCenterY = 0.5f;
    bool HasGradient() const { return gradientStops.size() >= 2; }
    // A drop shadow: the shape's outline again, moved by the offsets and
    // filled with this colour (empty = no shadow), `shadowOpacity` of it
    // showing (0..1), its edge softened over `shadowBlurPt`. A filled shape
    // throws one; a line does not.
    std::string shadowColor;
    float shadowOffsetXPt = 0.0f, shadowOffsetYPt = 0.0f;
    float shadowOpacity = 1.0f;
    float shadowBlurPt = 0.0f;
    bool HasShadow() const { return !shadowColor.empty(); }
    std::string lineColor;                // "#RRGGBB"; empty = no outline
    float lineWidthPt = 0.75f;
    enum class Dash { Solid, Dashed, Dotted };
    Dash dash = Dash::Solid;
    bool arrowStart = false, arrowEnd = false;   // arrowheads on a line or an open path
    float cornerRadius = 0.1667f;         // RoundRectangle: a share of the shorter side
    // Path: its outline, each point from 0 to 1 across and down its box.
    struct PathPoint {
        enum class Op { Move, Line, Curve, Close };
        Op op = Op::Line;
        float x = 0.0f, y = 0.0f;         // where it goes to
        float c1x = 0.0f, c1y = 0.0f, c2x = 0.0f, c2y = 0.0f;   // Curve's control points
    };
    std::vector<PathPoint> path;
    std::vector<RichShape> children;      // Group: its members
    // Text in a group member: UCRichDocument::frames[textFrame], laid out in
    // the member's box. (A lone shape's text is its frame's own blocks.)
    int textFrame = -1;
    float textPaddingPt = 3.6f;
    enum class TextAnchor { Top, Middle, Bottom };
    TextAnchor textAnchor = TextAnchor::Top;   // where its words sit down its box
    // A picture in a group (a letterhead's logo beside its words):
    // UCRichDocument::media[mediaIndex], drawn in the box instead of a fill.
    int mediaIndex = -1;

    // Takes a fill: anything but a line (an outline left open is filled as
    // if closed, as Word and Writer fill it).
    bool IsClosed() const { return kind != Kind::Line; }
    // Has two free ends, for arrowheads: a line, or an outline left open.
    bool IsOpen() const;
    // Takes the outline of a DrawingML preset geometry (Word 97's shape types
    // map onto the same names): "rect", "roundRect", "ellipse", "line",
    // "triangle", "diamond", "hexagon", "star5", "rightArrow", connectors
    // ("bentConnector3", "curvedConnector3": open paths), "leftRightArrow",
    // "star8", "decagon", "wedgeRectCallout", "flowChartDocument", ...
    // Returns false for a name it does not know, leaving a rectangle.
    bool ApplyPreset(const std::string& preset);
};

// ===== TEXT FRAMES =====
// ===== CHARTS =====
// A chart's data, as its file states it: what kind it is, its categories and
// its series of values. The view draws it with the chart engine
// (UltraCanvasRichDocumentChart.h); the model itself stays free of the UI
// stack. A chart lives in a frame (RichTextFrame::chart), which also holds
// it as drawn shapes - what a consumer without the engine shows, and what a
// format that cannot carry a chart is given.
struct RichChartSeries {
    std::string name;
    std::string color;                    // "#RRGGBB"; empty = from the palette
    std::vector<double> values;           // one per category (a scatter point's y)
    std::vector<double> xValues;          // Scatter / Bubble: each point's x
    std::vector<double> sizes;            // Bubble: each point's size
    // Words in place of numbers, one per point, for a kind that reads a
    // column of words as a series: a Sankey diagram's targets, a sunburst's
    // or treemap's deeper levels. Empty for every other kind.
    std::vector<std::string> labels;
    bool smooth = false;                  // Line / Scatter: a curve through its points, not straight lines
    bool joined = true;                   // Line / Scatter: its points are joined by a line
    bool marked = false;                  // Line / Scatter: ...and marked
};

struct RichChart {
    // (NoChart, not None: X11's Xlib.h #defines None.)
    // Radar: the series round the categories' spokes. Bubble: a Scatter
    // whose points have sizes. Stock: per category a high, a low and a
    // close - series in that order, an open before them where there are four.
    //
    // The kinds after Stock are the framework's other charts, each drawn by
    // its own element (CreateRichChartElement, UltraCanvasRichDocumentChart.h);
    // what each reads from the categories and series is listed there. Office
    // formats keep them as an extension beside a column chart of the same
    // data.
    enum class Kind { NoChart, Column, Bar, Line, Area, Pie, Doughnut, Scatter, Radar, Bubble, Stock,
                      // Column and bar
                      Waterfall, DivergingBar, PopulationPyramid, Dumbbell, Mekko,
                      // Line and area
                      CumulativeFlow, NestedArea,
                      // Pie and circular
                      Polar, RadialBar, CircularProgress, Gauge,
                      // Scatter and bubble
                      Quadrant, ImportancePerformance, Ternary, Hexbin, Scatter3D,
                      // Statistical
                      Histogram, BoxWhisker, Jitter, Ridgeline,
                      // Flow and hierarchy
                      Funnel, Pyramid, Sankey, Chord, Treemap, Sunburst, Gantt, Timeline,
                      // Matrix and maps
                      Heatmap, CalendarHeatmap, Contour, Surface,
                      // Other
                      WordCloud, Parliament };
    Kind kind = Kind::NoChart;
    bool stacked = false;                 // Column / Bar / Area: one on the other
    bool percent = false;                 // ...as shares of 100%
    bool legend = false;
    bool filled = false;                  // Radar: the series' shapes are filled
    int bins = 0;                         // Histogram: how many bins (0 = from the data)
    std::string title;
    std::vector<std::string> categories;
    std::vector<std::string> pointColors; // Pie / Doughnut: a slice's own colour ("" = from the palette)
    std::vector<RichChartSeries> series;
    // What the file states for the value axis, and for a scatter chart's x
    // axis (NaN = fitted to the data).
    double valueMin = std::numeric_limits<double>::quiet_NaN(), valueMax = std::numeric_limits<double>::quiet_NaN();
    double xMin = std::numeric_limits<double>::quiet_NaN(), xMax = std::numeric_limits<double>::quiet_NaN();
    bool IsChart() const { return kind != Kind::NoChart; }
};

// A text box's content and look, referenced by a run with frameIndex (which
// also carries where it floats).
struct RichTextFrame {
    std::vector<RichDocBlock> blocks;
    std::string name;                     // ODF draw:name / Word's shape name
    std::string backgroundColor;          // "#RRGGBB"; empty = none
    RichBorder border;                    // all four sides alike; widthPt 0 = none
    float paddingPt = 0.0f;               // between the border and the text
    // A drawing: the shapes drawn in the frame's box, under its text (a
    // rectangle with words in it, a rule, a logo drawn from shapes). A frame
    // with shapes is a drawing, not a box: it shows no frame of its own.
    std::vector<RichShape> shapes;
    bool IsDrawing() const { return !shapes.empty(); }
    // A chart: its data (the view draws it with the chart engine in place
    // of the shapes above, which are the same chart as a drawing).
    RichChart chart;
    // The box its shapes were drawn for, in points (0 = its run's size). A
    // drawing resized on the page keeps this, and its shapes are scaled from
    // it to the run's new size.
    float drawingWidthPt = 0.0f, drawingHeightPt = 0.0f;
    // Where the words sit down the frame when it is taller than they are
    // (a shape's text is centred in Word by default).
    RichShape::TextAnchor textAnchor = RichShape::TextAnchor::Top;
    // A text frame used only for a group member's text (RichShape::textFrame):
    // no run refers to it.
    bool shapeText = false;
    // A table nested in a table cell (its blocks are that table): it stands
    // in the cell's line with no box, padding or guide line of its own, as
    // wide as the cell's text where its run names no width.
    bool nestedTable = false;
};

// ===== COMMENTS =====
// A reviewer's comment on some text: the runs it covers carry its index in
// RichTextRun::commentIds. A comment no run refers to any more (its text was
// deleted, or it was removed) is not shown and not saved.
struct RichComment {
    std::string author;
    std::string initials;
    std::string date;            // ISO 8601, as the formats store it; may be empty
    std::string text;            // paragraphs separated by '\n'
    bool resolved = false;
};

// ===== TRACKED CHANGES =====
// Who made a tracked change, and when (RichTextRun::revision).
struct RichRevision {
    std::string author;
    std::string date;            // ISO 8601; may be empty
};

// ===== NAMED STYLES =====
// What a named style sets: every property is optional, and one it leaves
// unset comes from the style it is based on (or is left alone).
struct RichStyleCharacter {
    std::optional<bool> bold, italic, underline, strikethrough, code;
    std::optional<std::string> fontFamily;
    std::optional<float> fontSizePt;
    std::optional<std::string> color;
    std::optional<std::string> highlightColor;
    std::optional<float> letterSpacingPt;   // RichTextRun::letterSpacingPt

    bool IsEmpty() const {
        return !bold && !italic && !underline && !strikethrough && !code && !fontFamily
            && !fontSizePt && !color && !highlightColor && !letterSpacingPt;
    }
    // Sets `run`'s properties to the ones stated here.
    void ApplyTo(RichTextRun& run) const;
    // Takes every property `over` states.
    void Overlay(const RichStyleCharacter& over);
};

struct RichStyleParagraph {
    std::optional<int> headingLevel;        // 1..6 = a heading (outline level); 0 = body text
    std::optional<RichTextAlign> align;
    std::optional<float> leftIndentPt, rightIndentPt, firstLineIndentPt;
    std::optional<float> spaceBeforePt, spaceAfterPt;
    std::optional<float> lineSpacing;

    bool IsEmpty() const {
        return !headingLevel && !align && !leftIndentPt && !rightIndentPt && !firstLineIndentPt
            && !spaceBeforePt && !spaceAfterPt && !lineSpacing;
    }
    void ApplyTo(RichDocBlock& block) const;
    void Overlay(const RichStyleParagraph& over);
};

struct RichStyle {
    enum class Kind { Paragraph, Character };
    std::string id;                 // stable key: "Heading1", "Quote", "Emphasis"
    std::string name;               // shown to the user: "Heading 1"
    Kind kind = Kind::Paragraph;
    std::string basedOn;            // id of the style this one inherits from
    std::string nextStyle;          // paragraph: the next paragraph's style after Enter ("" = the same)
    RichStyleCharacter character;   // what the text of it looks like
    RichStyleParagraph paragraph;   // paragraph styles only
};

struct RichDocumentMetadata {
    std::string title;
    std::string author;
    std::string description;
    std::string createdDate;            // ISO-8601 when available
    std::string modifiedDate;
};

// ===== PAGES =====
// The page a document is laid out on, in points. widthPt 0 = the document
// states no page (Markdown): views lay it out as one continuous column.
struct RichPageSetup {
    float widthPt = 0.0f;
    float heightPt = 0.0f;
    // Where the body text starts and ends, from the page's edges.
    float marginTopPt = 0.0f;
    float marginBottomPt = 0.0f;
    float marginLeftPt = 0.0f;
    float marginRightPt = 0.0f;
    // Where the header starts from the top edge, and the footer ends from
    // the bottom edge (inside the top / bottom margin).
    float headerTopPt = 0.0f;
    float footerBottomPt = 0.0f;
    // Room between a header and the text below it, and between the text and
    // a footer (points); < 0 = Writer's 0.25 cm. Word keeps none: its text
    // starts right below a header taller than the top margin.
    float furnitureSpacingPt = -1.0f;

    bool HasPage() const { return widthPt > 0.0f && heightPt > 0.0f; }
    bool operator==(const RichPageSetup& other) const = default;
};

// What a page carries besides the body: its header and footer. A letterhead
// often gives its first page other ones than the pages after it.
struct RichPageFurniture {
    std::vector<RichDocBlock> header;
    std::vector<RichDocBlock> footer;
    bool IsEmpty() const { return header.empty() && footer.empty(); }
};

// A section's own header and footer (RichSectionSetup::furniture): those of
// its pages, and of its first page when that differs.
struct RichSectionFurniture {
    RichPageFurniture pages;
    RichPageFurniture firstPage;
    bool firstPageDiffers = false;
};

// Options for UCRichDocument::ToHTML.
struct RichDocumentHTMLOptions {
    // The src a picture gets, given its index into UCRichDocument::media.
    // Unset (the default): the picture's bytes inline, as a data: URI. A mail
    // client returns "cid:<id>" instead and sends the bytes as a part of the
    // message, which is how mail programs expect to find them.
    std::function<std::string(int mediaIndex)> imageSource;
    // The id a heading carries (<h2 id="...">), given its level and its
    // text: what a page's table of contents and a link's #anchor need.
    // Unset, or an empty answer: no id.
    std::function<std::string(int level, const std::string& text)> headingId;
    // The whole HTML of a code block, given its fence language (empty when
    // none) and its text: a web page highlights it here. Unset: the
    // <pre><code> it always was.
    std::function<std::string(const std::string& language, const std::string& code)> codeBlock;
};

// Options for UCRichDocument::ToMarkdown. When imageDirectory is set, the
// serializer writes each referenced media entry into that directory and the
// markdown references the written files (absolute paths), which is what the
// TextArea markdown renderer resolves. When empty, images degrade to their
// alt text in square brackets.
struct RichDocumentMarkdownOptions {
    std::string imageDirectory;
};

class UCRichDocument {
public:
    RichDocumentMetadata metadata;
    std::vector<RichDocBlock> blocks;
    std::vector<RichDocMedia> media;
    std::vector<RichDocKeptPart> keptParts;   // from the file it was read from
    // Distance between default tab stops (after a paragraph's own stops).
    // 0 = the view's default. ODF: style:tab-stop-distance; Word: defaultTabStop.
    float defaultTabStopPt = 0.0f;
    RichPageSetup page;
    // Whether letters are pair-kerned ("AV" set closer). A view kerns unless
    // the document says not to: Word sets text unkerned unless kerning is
    // turned on (w:kern), and its files say so (ODF style:letter-kerning) -
    // kerned, their lines come out a little shorter and break elsewhere.
    bool letterKerning = true;
    // Whether a line may be broken after a slash inside a word
    // ("she/her/hers", a path): Unicode's line breaking allows it, Word does
    // not - its documents keep such a word whole.
    bool breakAfterSlash = true;
    // Whether lines are a font's full height apart - its ascent and descent
    // and the line gap ("external leading") its designer gave it - as Word
    // and Writer set them. false: ascent and descent only, as documents from
    // older Writer versions keep (ODF setting AddExternalLeading).
    bool fontLineGap = true;
    // Whether a paragraph's space before and after counts inside a table
    // cell (ODF setting AddParaSpacingToTableCells; Word always counts it).
    bool paragraphSpacingInCells = true;
    // The first section's setup (until a block with sectionStart).
    RichSectionSetup firstSection;
    // The setup of the section block `index` is in.
    const RichSectionSetup& SectionFor(int index) const;
    bool HasColumns() const;
    // Header and footer of every page, and of the first one when it differs
    // (firstPageDiffers). Plain-text, Markdown and HTML output write the
    // first page's header before the body and its footer after it.
    RichPageFurniture pageFurniture;
    RichPageFurniture firstPageFurniture;
    bool firstPageDiffers = false;
    const RichPageFurniture& FurnitureForPage(int pageIndex) const {
        return (firstPageDiffers && pageIndex == 0) ? firstPageFurniture : pageFurniture;
    }
    // The headers and footers of sections that have their own
    // (RichSectionSetup::furniture indexes this).
    std::vector<RichSectionFurniture> sectionFurniture;
    // The header and footer of a page of `section`: the section's own where
    // it has some - its first page's on `firstPageOfSection` - else the
    // document's, as FurnitureForPage(pageIndex) gives them.
    const RichPageFurniture& FurnitureFor(const RichSectionSetup& section, bool firstPageOfSection,
                                          int pageIndex) const {
        if (section.furniture < 0 || section.furniture >= static_cast<int>(sectionFurniture.size())) {
            return FurnitureForPage(pageIndex);
        }
        const RichSectionFurniture& own = sectionFurniture[static_cast<size_t>(section.furniture)];
        return (own.firstPageDiffers && firstPageOfSection) ? own.firstPage : own.pages;
    }
    // Every header and footer the document has: its own two and each
    // section's (for whatever walks all of a document's text).
    std::vector<RichPageFurniture*> AllFurniture() {
        std::vector<RichPageFurniture*> all{&pageFurniture, &firstPageFurniture};
        for (RichSectionFurniture& own : sectionFurniture) {
            all.push_back(&own.pages);
            all.push_back(&own.firstPage);
        }
        return all;
    }
    std::vector<const RichPageFurniture*> AllFurniture() const {
        std::vector<const RichPageFurniture*> all{&pageFurniture, &firstPageFurniture};
        for (const RichSectionFurniture& own : sectionFurniture) {
            all.push_back(&own.pages);
            all.push_back(&own.firstPage);
        }
        return all;
    }

    bool IsEmpty() const { return blocks.empty(); }

    // ===== TEXT FRAMES =====
    std::vector<RichTextFrame> frames;    // indexed by RichTextRun::frameIndex
    // The frame a run refers to, or null when it refers to none (out of range).
    const RichTextFrame* FrameFor(const RichTextRun& run) const {
        return run.frameIndex >= 0 && run.frameIndex < static_cast<int>(frames.size())
            ? &frames[static_cast<size_t>(run.frameIndex)] : nullptr;
    }

    // ===== NOTES =====
    std::vector<RichNote> notes;
    // Every note reference in document order (body blocks and table cells):
    // {block, cell row, cell index, run index}. Cells use -1 for the body.
    struct NoteReference {
        int blockIndex = 0;
        int cellRow = -1;
        int cellIndex = -1;
        int runIndex = 0;
        int noteIndex = 0;
    };
    std::vector<NoteReference> NoteReferences() const;
    // The mark each note shows - footnotes 1, 2, 3 and endnotes i, ii, iii,
    // each counted in the order their references first appear - indexed by
    // note; "" for a note nothing refers to.
    std::vector<std::string> NoteMarks() const;
    // Sets every reference run's text to its note's mark. True when any
    // changed.
    bool UpdateNoteMarks();

    // ===== TRACKED CHANGES =====
    std::vector<RichRevision> revisions;
    bool HasTrackedChanges() const;

    // ===== COMMENTS =====
    std::vector<RichComment> comments;
    // The comments some text is under, in the order they first appear.
    std::vector<int> ActiveComments() const;

    // ===== BOOKMARKS, CAPTIONS, CROSS-REFERENCES, CONTENTS =====
    struct BookmarkInfo {
        std::string name;
        int blockIndex = 0;
    };
    std::vector<BookmarkInfo> Bookmarks() const;
    // The block a bookmark is on, or -1.
    int FindBookmark(const std::string& name) const;
    // `base`, or `base` with a number added, that no bookmark has yet.
    std::string UniqueBookmarkName(const std::string& base) const;
    // Numbers every Sequence field (per label, in document order) and sets
    // every Reference field's text from its bookmark. True when any changed.
    bool UpdateFields();
    // Sets every PageReference field from the page (1-based) each body block
    // is on. True when any changed.
    bool UpdatePageReferences(const std::vector<int>& blockPages);
    // The table of contents entries for the document's headings of level
    // 1..maxLevel, each linked to its heading (headings without a bookmark
    // are given one) and ending in its page number (a PageReference field).
    std::vector<RichDocBlock> BuildTableOfContents(int maxLevel = 3);
    // Replaces the first run of table of contents entries with fresh ones.
    // False when the document has none.
    bool UpdateTableOfContents(int maxLevel = 3);

    // ===== NAMED STYLES =====
    // Paragraph and character styles. A document read from a file has the
    // file's; UCRichDocument::DefaultStyles() is a word processor's basic set.
    std::vector<RichStyle> styles;
    const RichStyle* FindStyle(const std::string& id) const;
    // A style with its basedOn chain folded in: every property it ends up
    // with, from itself or an ancestor.
    RichStyle ResolveStyle(const std::string& id) const;
    // What `block` takes from its paragraph style where it states nothing
    // itself: its style's paragraph properties with the basedOn chain folded
    // in - Normal's for a paragraph that names no style, its level's
    // heading style for a heading that names none. Empty when the document
    // has no styles (a Markdown file's): such a paragraph is what it states.
    RichStyleParagraph ParagraphStyleOf(const RichDocBlock& block) const;
    // True when `id` is `ancestorId` or based on it, however indirectly.
    bool StyleDerivesFrom(const std::string& id, const std::string& ancestorId) const;
    // Normal, Title, Subtitle, Heading 1-6, Quote, Code; Strong, Emphasis,
    // Code (character). Readers without styles of their own leave `styles`
    // empty; the editing core adds these on first use.
    static std::vector<RichStyle> DefaultStyles();

    // Adds (or reuses an identical) media entry and returns its index.
    int AddMedia(std::string name, std::string mimeType, std::vector<uint8_t> data);

    // ===== SERIALIZERS =====
    // Markdown round-trip is the editable representation (Texter opens
    // documents in MarkdownHybrid mode). Formatting that Markdown cannot
    // express (fonts, colors, alignment, page layout) is dropped.
    std::string ToMarkdown(const RichDocumentMarkdownOptions& options = {}) const;
    // Parses a Markdown subset (headings, emphasis, lists, pipe tables,
    // fenced code, block quotes, images, links, rules) back into a document.
    // Relative image paths resolve against baseDirectory; readable image
    // files are re-embedded as media.
    static UCRichDocument FromMarkdown(const std::string& markdown,
                                       const std::string& baseDirectory = "");

    // Self-contained HTML fragment (images inlined as data: URIs) for the
    // HTMLConverter / read-only viewing path.
    std::string ToHTML() const { return ToHTML(RichDocumentHTMLOptions{}); }
    std::string ToHTML(const RichDocumentHTMLOptions& options) const;
    // Reads HTML as other applications put it on the clipboard (browsers,
    // Word, LibreOffice, mail clients), through the HTMLReader's importer
    // (ImportHTMLToRichDocument, HTMLRichDocumentImporter.h) and its CSS
    // cascade: paragraphs, headings, lists, quotes (as a quote level),
    // <pre> as a code block, tables, rules, links, right-to-left paragraphs,
    // pictures inlined as data: URIs (one only linked to becomes its alt
    // text), and character formatting from tags and CSS (bold, italic,
    // underline, strike-through, sub/superscript, colour, highlight, font,
    // size). Word's list paragraphs are list items (their typed labels the
    // markers; a numbered heading's number is left out) and a no-break space
    // is a space. Anything else (scripts, forms, unknown markup) is skipped,
    // its text kept.
    static UCRichDocument FromHTML(const std::string& html);

    std::string ToPlainText() const;
    // A copy whose body holds the first page's header, a rule, the body, a
    // rule and the footer - what the text serializers write.
    UCRichDocument WithFirstPageFurnitureInline() const;
    // A copy with every text frame's paragraphs in the text, before the
    // paragraph the frame is anchored in, and no frames: how Markdown, HTML
    // and plain text spell a letterhead's sender block.
    UCRichDocument WithFramesInline() const;
    // The same for one list of blocks (a header, a frame's own paragraphs):
    // each frame's paragraphs before the paragraph that anchors it.
    std::vector<RichDocBlock> WithFramesInlineIn(const std::vector<RichDocBlock>& blocks) const;

    // ===== CHECK LISTS IN FORMATS WITHOUT THEM =====
    // A list item or paragraph whose text opens with a ballot box (☐ U+2610,
    // ☑ U+2611, ☒ U+2612 - what Word's check box content control shows)
    // becomes a check list item, the box removed from its text. Readers call
    // it last. Returns how many blocks it converted.
    int ReadCheckboxPrefixes();
    // A copy in which every check list item carries its box as the first
    // character of its text, for writers of formats without check lists.
    UCRichDocument WithCheckboxesAsPrefixes() const;

    // ===== HELPERS SHARED BY FORMAT READERS/WRITERS =====
    static std::string MimeTypeForImageName(const std::string& fileName);
    static std::string FileExtensionForMimeType(const std::string& mimeType);
    // Reads PNG/GIF/JPEG pixel dimensions from raw bytes (0 on failure).
    static bool SniffImagePixelSize(const std::vector<uint8_t>& data, int& width, int& height);
    // A chart as drawn shapes, `width` x `height` points: one group of its
    // bars, lines or slices, its axes' rules and values, and its legend -
    // what a frame holds beside the chart's data (RichTextFrame::shapes), for
    // a consumer without the chart engine. The words are text frames added to
    // `frames` (pass the document's). False, and no shapes, for a chart with
    // nothing to show or a box under 40 points.
    static bool ChartAsShapes(const RichChart& chart, float width, float height,
                              std::vector<RichTextFrame>& frames, RichShape& group);
    // The runs' text as one string: each run's text, preceded by a '\n' for
    // every run carrying lineBreakBefore - the first run's too, so a block
    // that starts with an empty line keeps it. The concatenation the
    // editor's positions index into (UCRichDocumentEditor::RunsText).
    static std::string ConcatenateRunText(const std::vector<RichTextRun>& runs);
};

} // namespace UltraCanvas
