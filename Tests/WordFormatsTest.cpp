// Tests/WordFormatsTest.cpp
// Standalone round-trip test for the UltraCanvas Word document module.
// Exercises: Markdown -> UCRichDocument -> ODT/DOCX -> UCRichDocument -> Markdown,
// signature-based format detection, cross-format conversion, HTML output,
// and the ODF package invariants (mimetype first entry, stored); templates
// (.ott, .dotx written with their media types, .dotm read).
// Builds without the UI stack: only the Word module sources, miniz and
// tinyxml2 (see Tests/CMakeLists.txt).
// Usage: WordFormatsTest [output-dir]
//   (default: wordformats-test-out in the system temp directory - never the
//   current directory, where a run from the repository root left some fifty
//   sample documents in the source tree; ctest passes a directory in the
//   build tree)
#include "UltraCanvasRichDocument.h"
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"
#include "UltraCanvasRichDocumentEditor.h"
#include "UltraCanvasZipPackage.h"
#include "UltraCanvasWordFormatInternal.h"
#include "UltraCanvasDrawingML.h"
#include "UltraCanvasCompoundFile.h"
#include "Fuzz/FuzzParts.h"

#include <tinyxml2.h>

#include <algorithm>
#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "UltraCanvasPathUtf8.h"

using namespace UltraCanvas;

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; \
        ++failures; \
    } \
} while (0)

#define CHECK_MSG(cond, msg) do { \
    if (!(cond)) { \
        std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond "  [" << (msg) << "]\n"; \
        ++failures; \
    } \
} while (0)

// Minimal valid 1x1 red PNG.
static const unsigned char kTinyPng[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x02, 0x00, 0x00, 0x00, 0x90, 0x77, 0x53,
    0xDE, 0x00, 0x00, 0x00, 0x0C, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0xF8, 0xCF, 0xC0, 0x00,
    0x00, 0x03, 0x01, 0x01, 0x00, 0xC9, 0xFE, 0x92, 0xEF, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E,
    0x44, 0xAE, 0x42, 0x60, 0x82
};

static std::string gTmpDir;

static std::string TmpPath(const std::string& name) { return gTmpDir + "/" + name; }

static void WriteFile(const std::string& path, const void* data, size_t size) {
    std::ofstream out(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
}

// Finds the first block whose text contains `needle` (nullptr if none).
static const RichDocBlock* FindBlock(const UCRichDocument& d, const std::string& needle,
                                     size_t* index = nullptr) {
    for (size_t i = 0; i < d.blocks.size(); ++i) {
        if (UCRichDocument::ConcatenateRunText(d.blocks[i].runs).find(needle) != std::string::npos) {
            if (index) *index = i;
            return &d.blocks[i];
        }
    }
    return nullptr;
}

// Finds the run whose text is exactly `text` in block `b`.
static const RichTextRun* FindRun(const RichDocBlock* b, const std::string& text) {
    if (!b) return nullptr;
    for (const auto& run : b->runs) {
        if (run.text == text) return &run;
    }
    return nullptr;
}

static std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static bool Near(float a, float b) { return std::abs(a - b) < 0.6f; }

static const RichTableCell* FindCell(const UCRichDocument& d, const std::string& text,
                                     const RichDocBlock** tableOut = nullptr) {
    for (const auto& b : d.blocks) {
        for (const auto& row : b.tableRows) {
            for (const auto& cell : row.cells) {
                if (UCRichDocument::ConcatenateRunText(cell.runs) == text) {
                    if (tableOut) *tableOut = &b;
                    return &cell;
                }
            }
        }
    }
    return nullptr;
}

// Number formats, multi-level labels and document bullets.
static void CheckListLabels(const UCRichDocument& d, const std::string& label) {
    auto labelOf = [&](const std::string& text) {
        size_t index = 0;
        return FindBlock(d, text, &index) ? RichDocListLabel(d.blocks, index) : std::string("<missing>");
    };
    CHECK_MSG(labelOf("outline one") == "1.", label + ": " + labelOf("outline one"));
    CHECK_MSG(labelOf("outline one one") == "1.1.", label + ": " + labelOf("outline one one"));
    CHECK_MSG(labelOf("outline one two") == "1.2.", label + ": " + labelOf("outline one two"));
    CHECK_MSG(labelOf("outline letter a") == "a)", label + ": " + labelOf("outline letter a"));
    CHECK_MSG(labelOf("outline letter b") == "b)", label + ": " + labelOf("outline letter b"));
    CHECK_MSG(labelOf("outline two") == "2.", label + ": " + labelOf("outline two"));
    CHECK_MSG(labelOf("roman one") == "(I)", label + ": " + labelOf("roman one"));
    CHECK_MSG(labelOf("roman four") == "(IV)", label + ": " + labelOf("roman four"));
    CHECK_MSG(labelOf("step three") == "3.", label + ": " + labelOf("step three"));
    const RichDocBlock* square = FindBlock(d, "square item");
    CHECK_MSG(square && square->bulletText == "\xE2\x96\xAA", label + ": Wingdings bullet is a small square");
    // LibreOffice writes the en dash bullet to Word formats as a Symbol-font
    // minus, which is what comes back from those.
    const RichDocBlock* dash = FindBlock(d, "dash item");
    CHECK_MSG(dash && (dash->bulletText == "\xE2\x80\x93" || dash->bulletText == "\xE2\x88\x92"),
              label + ": dash bullet");
}

// The narrow table: 3in wide, centred; a vertically centred, padded cell.
static void CheckTablePlacement(const UCRichDocument& d, const std::string& label) {
    const RichDocBlock* narrow = nullptr;
    const RichTableCell* middle = FindCell(d, "middle cell", &narrow);
    CHECK_MSG(narrow && Near(narrow->tableWidthPt, 216.0f) && narrow->tableAlign == RichTextAlign::Center,
              label + ": narrow centred table");
    CHECK_MSG(middle && middle->verticalAlign == RichVerticalAlign::Middle, label + ": vertically centred cell");
    CHECK_MSG(middle && Near(middle->paddingTopPt, 7.2f) && Near(middle->paddingLeftPt, 7.2f)
              && Near(middle->paddingBottomPt, 7.2f) && Near(middle->paddingRightPt, 7.2f), label + ": cell padding");
    const RichDocBlock* wide = nullptr;
    FindCell(d, "Date", &wide);
    CHECK_MSG(wide && Near(wide->tableWidthPt, 432.0f), label + ": 6in table");
}

// The page: US Letter with its own margins, a header with page number and
// count fields, a footer, and another header and footer on the first page.
// ODF's body top is the header's start plus its minimum height; Word's is
// where LibreOffice put it on export, below the header's actual text.
static void CheckPageLayout(const UCRichDocument& d, const std::string& label) {
    const RichPageSetup& page = d.page;
    CHECK_MSG(Near(page.widthPt, 612.0f) && Near(page.heightPt, 792.0f), label + ": page size");
    CHECK_MSG(Near(page.marginLeftPt, 86.4f) && Near(page.marginRightPt, 64.8f), label + ": side margins");
    CHECK_MSG(page.marginTopPt > 55.0f && page.marginTopPt < 74.0f && Near(page.headerTopPt, 36.0f),
              label + ": top margin and header distance");
    CHECK_MSG(page.marginBottomPt > 48.0f && page.marginBottomPt < 60.0f && Near(page.footerBottomPt, 28.8f),
              label + ": bottom margin and footer distance");
    CHECK_MSG(d.firstPageDiffers, label + ": first page differs");
    auto text = [](const std::vector<RichDocBlock>& blocks) {
        std::string all;
        for (const RichDocBlock& b : blocks) all += UCRichDocument::ConcatenateRunText(b.runs);
        return all;
    };
    CHECK_MSG(text(d.firstPageFurniture.header) == "First page header", label + ": first page header");
    CHECK_MSG(text(d.firstPageFurniture.footer) == "First page footer", label + ": first page footer");
    CHECK_MSG(text(d.pageFurniture.footer) == "Fixture footer", label + ": footer");
    bool pageNumber = false, pageCount = false;
    for (const RichDocBlock& b : d.pageFurniture.header) {
        for (const RichTextRun& run : b.runs) {
            pageNumber = pageNumber || run.field == RichTextRun::Field::PageNumber;
            pageCount = pageCount || run.field == RichTextRun::Field::PageCount;
        }
    }
    CHECK_MSG(text(d.pageFurniture.header).rfind("Fixture header page ", 0) == 0 && pageNumber && pageCount,
              label + ": header with page fields");
    CHECK_MSG(&d.FurnitureForPage(0) == &d.firstPageFurniture && &d.FurnitureForPage(1) == &d.pageFurniture,
              label + ": furniture per page");
}

// Tests/fixtures/word-frames: a letterhead-like page. A page-anchored sender
// frame 13 cm / 2 cm from the page's corner, beside the address; a note box
// anchored to a paragraph that wraps round it; a picture at the right of the
// text column, which text goes above and below.
static void CheckPositionedFrames(const UCRichDocument& d, const std::string& label, bool pictureFromPage) {
    using Origin = RichTextRun::FloatOrigin;
    auto frameRun = [&](const std::string& paragraph) -> const RichTextRun* {
        const RichDocBlock* block = FindBlock(d, paragraph);
        if (!block) return nullptr;
        for (const RichTextRun& run : block->runs) if (run.IsTextFrame()) return &run;
        return nullptr;
    };
    auto frameText = [&](const RichTextRun* run) {
        std::string text;
        const RichTextFrame* frame = run ? d.FrameFor(*run) : nullptr;
        if (frame) for (const RichDocBlock& b : frame->blocks) text += UCRichDocument::ConcatenateRunText(b.runs) + "|";
        return text;
    };
    CHECK_MSG(d.frames.size() == 2, label + ": two text frames");
    const RichTextRun* sender = frameRun("Recipient Name");
    CHECK_MSG(sender && frameText(sender) == "Sender Company GmbH|Example Street 1|12345 Sample Town|",
              label + ": sender frame's text");
    CHECK_MSG(sender && sender->floatHorizontalFrom == Origin::Page && sender->floatVerticalFrom == Origin::Page
              && sender->imageFloatAlign == RichTextAlign::Default
              && Near(sender->imageOffsetXPt, 368.5f) && Near(sender->imageOffsetYPt, 56.7f)
              && Near(sender->imageWidthPt, 170.1f) && sender->imageWrap == RichTextRun::ImageWrap::Square,
              label + ": sender frame placed from the page");
    const RichTextFrame* senderFrame = sender ? d.FrameFor(*sender) : nullptr;
    CHECK_MSG(senderFrame && Lower(senderFrame->backgroundColor) == "#eeeeee", label + ": sender frame's fill");

    const RichTextRun* note = frameRun("This paragraph flows to the right");
    CHECK_MSG(note && frameText(note) == "Boxed note|", label + ": note frame's text");
    CHECK_MSG(note && note->floatHorizontalFrom == Origin::Margin && note->floatVerticalFrom == Origin::Paragraph
              && note->imageFloatAlign == RichTextAlign::Left && Near(note->imageWidthPt, 113.4f)
              && note->imageWrap == RichTextRun::ImageWrap::Square, label + ": note frame at its paragraph");

    const RichDocBlock* withPicture = FindBlock(d, "A paragraph with a picture");
    const RichTextRun* picture = nullptr;
    if (withPicture) for (const RichTextRun& run : withPicture->runs) if (run.IsFloatingImage()) picture = &run;
    CHECK_MSG(picture && picture->imageFloatAlign == RichTextAlign::Right
              && picture->imageWrap == RichTextRun::ImageWrap::TopAndBottom
              && picture->floatVerticalFrom == Origin::Paragraph && Near(picture->imageOffsetYPt, 14.1f)
              && picture->floatHorizontalFrom == (pictureFromPage ? Origin::Page : Origin::Margin),
              label + ": floating picture");

    // Text output spells the frames before the paragraph that anchors them.
    const std::string plain = d.ToPlainText();
    const size_t senderAt = plain.find("Sender Company GmbH"), addressAt = plain.find("Recipient Name");
    CHECK_MSG(senderAt != std::string::npos && addressAt != std::string::npos && senderAt < addressAt,
              label + ": frames in the plain text");
}

// Tests/fixtures/word-header-frames: a letterhead whose logo and sender
// block are floats in the header, placed from the page: the logo 2.5 cm /
// 0.8 cm from the page's corner over the text, the sender frame 13 cm /
// 2.5 cm with text flowing beside it.
static void CheckHeaderFrames(const UCRichDocument& d, const std::string& label) {
    using Origin = RichTextRun::FloatOrigin;
    const RichTextRun* logo = nullptr;
    const RichTextRun* sender = nullptr;
    for (const RichDocBlock& b : d.pageFurniture.header) {
        for (const RichTextRun& run : b.runs) {
            if (run.IsFloatingImage()) logo = &run;
            if (run.IsTextFrame()) sender = &run;
        }
    }
    CHECK_MSG(logo && logo->floatHorizontalFrom == Origin::Page && logo->floatVerticalFrom == Origin::Page
              && Near(logo->imageOffsetXPt, 70.9f) && Near(logo->imageOffsetYPt, 22.7f)
              && logo->imageWrap == RichTextRun::ImageWrap::InFrontOfText, label + ": logo in the header");
    const RichTextFrame* frame = sender ? d.FrameFor(*sender) : nullptr;
    std::string text;
    if (frame) for (const RichDocBlock& b : frame->blocks) text += UCRichDocument::ConcatenateRunText(b.runs) + "|";
    CHECK_MSG(text == "Sender Company GmbH|Example Street 1|12345 Sample Town|", label + ": sender frame in the header");
    CHECK_MSG(sender && sender->floatHorizontalFrom == Origin::Page && sender->floatVerticalFrom == Origin::Page
              && Near(sender->imageOffsetXPt, 368.5f) && Near(sender->imageOffsetYPt, 70.9f)
              && sender->imageWrap == RichTextRun::ImageWrap::Square, label + ": sender frame placed from the page");
    CHECK_MSG(!d.blocks.empty() && UCRichDocument::ConcatenateRunText(d.blocks.front().runs) == "Recipient Name",
              label + ": the body starts with the address");
}

// The floating drawings and frames of the body, in reading order.
static std::vector<const RichTextRun*> FloatingFrames(const UCRichDocument& d) {
    std::vector<const RichTextRun*> out;
    for (const RichDocBlock& b : d.blocks) {
        for (const RichTextRun& run : b.runs) {
            if (run.IsTextFrame()) out.push_back(&run);
        }
    }
    return out;
}

static std::string FrameText(const UCRichDocument& d, int frameIndex) {
    std::string text;
    if (frameIndex < 0 || frameIndex >= static_cast<int>(d.frames.size())) return text;
    for (const RichDocBlock& b : d.frames[static_cast<size_t>(frameIndex)].blocks) {
        text += UCRichDocument::ConcatenateRunText(b.runs) + "|";
    }
    return text;
}

// Drawn shapes (word-shapes.*): a rule, a box of words, an ellipse, a dashed
// arrow, a triangle, a group of a box with words and a dot, a turned box.
static void CheckDrawnShapes(const UCRichDocument& d, const std::string& label) {
    using Kind = RichShape::Kind;
    const std::vector<const RichTextRun*> runs = FloatingFrames(d);
    CHECK_MSG(runs.size() == 7, label + ": seven drawings");
    if (runs.size() != 7) return;
    auto only = [&](size_t i) -> const RichShape* {
        const RichTextFrame* frame = d.FrameFor(*runs[i]);
        return frame && frame->shapes.size() == 1 ? &frame->shapes.front() : nullptr;
    };
    const RichShape* rule = only(0);
    CHECK_MSG(rule && rule->kind == Kind::Line && Lower(rule->lineColor) == "#1f4e79" && Near(rule->lineWidthPt, 1.5f)
              && Near(runs[0]->imageWidthPt, 453.5f) && Near(runs[0]->imageHeightPt, 0.0f), label + ": the rule");
    // The box: a drawn rectangle, or (read as Word's text box) a frame with
    // the same fill and outline.
    const RichTextFrame* boxFrame = d.FrameFor(*runs[1]);
    const RichShape* box = only(1);
    const std::string boxFill = box ? box->fillColor : boxFrame ? boxFrame->backgroundColor : "";
    CHECK_MSG(Lower(boxFill) == "#ffe699" && FrameText(d, runs[1]->frameIndex) == "Boxed words|"
              && runs[1]->imageFloatAlign == RichTextAlign::Right
              && boxFrame && boxFrame->textAnchor == RichShape::TextAnchor::Middle, label + ": the box of words");
    const RichShape* ellipse = only(2);
    CHECK_MSG(ellipse && ellipse->kind == Kind::Ellipse && Lower(ellipse->fillColor) == "#70ad47"
              && ellipse->lineColor.empty() && runs[2]->imageWrap == RichTextRun::ImageWrap::Square, label + ": the ellipse");
    const RichShape* arrow = only(3);
    CHECK_MSG(arrow && arrow->kind == Kind::Line && arrow->dash != RichShape::Dash::Solid && arrow->arrowEnd
              && !arrow->arrowStart && Near(runs[3]->imageWidthPt, 170.1f) && Near(runs[3]->imageHeightPt, 28.4f),
              label + ": the dashed arrow");
    const RichShape* triangle = only(4);
    CHECK_MSG(triangle && triangle->kind == Kind::Path && triangle->path.size() >= 3
              && Lower(triangle->fillColor) == "#5b9bd5" && Near(runs[4]->imageOffsetXPt, 226.8f), label + ": the triangle");
    const RichShape* group = only(5);
    CHECK_MSG(group && group->kind == Kind::Group && group->children.size() == 2, label + ": the group");
    if (group && group->children.size() == 2) {
        const RichShape& member = group->children[0];
        const RichShape& dot = group->children[1];
        CHECK_MSG(member.kind == Kind::Rectangle && Lower(member.fillColor) == "#d9e2f3"
                  && FrameText(d, member.textFrame) == "Group text|", label + ": the group's box of words");
        CHECK_MSG(dot.kind == Kind::Ellipse && Lower(dot.fillColor) == "#ed7d31" && Near(dot.xPt, 184.3f)
                  && Near(dot.widthPt, 28.3f), label + ": the group's dot");
    }
    const RichShape* turned = only(6);
    CHECK_MSG(turned && turned->kind == Kind::Rectangle && Near(turned->rotationDeg, 30.0f)
              && Lower(turned->fillColor) == "#a5a5a5" && Near(runs[6]->imageOffsetXPt, 313.2f)
              && Near(runs[6]->imageWidthPt, 85.0f), label + ": the turned box");
    // Text output spells the group's words.
    CHECK_MSG(d.ToPlainText().find("Group text") != std::string::npos, label + ": the group's words in plain text");
}

// Shapes as Word writes them (word-shapes-word.docx): theme colours, a custom
// outline, a group with a picture and words, VML shapes.
static void CheckWordShapes(const UCRichDocument& d, const std::string& label) {
    using Kind = RichShape::Kind;
    const std::vector<const RichTextRun*> runs = FloatingFrames(d);
    CHECK_MSG(runs.size() == 9, label + ": nine drawings");
    if (runs.size() != 9) return;
    auto only = [&](size_t i) -> const RichShape* {
        const RichTextFrame* frame = d.FrameFor(*runs[i]);
        return frame && frame->shapes.size() == 1 ? &frame->shapes.front() : nullptr;
    };
    // ODF names no such pattern: through .odt it is its tile, repeated.
    const RichShape* checks = only(7);
    const bool throughOdt = label.size() > 4 && label.compare(label.size() - 4, 4, ".odt") == 0;
    CHECK_MSG(checks && (throughOdt ? checks->HasPictureFill() && checks->fillPictureTiled
                                    : checks->fillPattern == "smCheck" && Lower(checks->fillColor) == "#7030a0"
                                      && Lower(checks->patternBackColor) == "#ffff00"),
              label + ": a pattern fill");
    const RichShape* tiled = only(8);
    CHECK_MSG(tiled && tiled->fillMediaIndex >= 0 && tiled->fillMediaIndex < static_cast<int>(d.media.size())
              && tiled->fillPictureTiled, label + ": a tiled picture fill");
    const RichShape* themed = only(0);
    const RichTextFrame* themedFrame = d.FrameFor(*runs[0]);
    CHECK_MSG(themed && themed->kind == Kind::RoundRectangle && Near(themed->cornerRadius * 100.0f, 25.0f)
              && Lower(themed->fillColor) == "#4472c4" && Lower(themed->lineColor) == "#223962", label + ": theme colours");
    const RichTextRun* word = themedFrame && !themedFrame->blocks.empty() && !themedFrame->blocks[0].runs.empty()
        ? &themedFrame->blocks[0].runs[0] : nullptr;
    CHECK_MSG(word && word->text == "White words" && Lower(word->color) == "#ffffff"
              && themedFrame->textAnchor == RichShape::TextAnchor::Middle, label + ": the theme's white words, centred");
    const RichShape* custom = only(1);
    bool curved = false;
    if (custom) {
        for (const RichShape::PathPoint& point : custom->path) curved = curved || point.op == RichShape::PathPoint::Op::Curve;
    }
    CHECK_MSG(custom && custom->kind == Kind::Path && curved && Lower(custom->fillColor) == "#c55a11"
              && custom->lineColor.empty(), label + ": the custom outline");
    const RichShape* group = only(2);
    CHECK_MSG(group && group->kind == Kind::Group && group->children.size() == 2, label + ": the group");
    if (group && group->children.size() == 2) {
        const RichShape& logo = group->children[0];
        const RichShape& sender = group->children[1];
        CHECK_MSG(logo.mediaIndex >= 0 && logo.mediaIndex < static_cast<int>(d.media.size()) && Near(logo.widthPt, 60.0f),
                  label + ": the group's picture, scaled into the group");
        CHECK_MSG(FrameText(d, sender.textFrame) == "Sender block|" && Near(sender.xPt, 80.0f) && Near(sender.yPt, 10.0f)
                  && Near(sender.widthPt, 130.0f), label + ": the group's words");
    }
    const RichShape* pointer = only(3);
    CHECK_MSG(pointer && pointer->kind == Kind::Line && pointer->flipV && pointer->dash == RichShape::Dash::Dotted
              && pointer->arrowStart && !pointer->arrowEnd && Lower(pointer->lineColor) == "#7030a0", label + ": the pointer");
    const RichShape* vml = only(4);
    CHECK_MSG(vml && vml->kind == Kind::Group && vml->children.size() == 3, label + ": the VML group");
    if (vml && vml->children.size() == 3) {
        CHECK_MSG(vml->children[0].kind == Kind::Rectangle && Lower(vml->children[0].fillColor) == "#ff0000"
                  && Near(vml->children[0].widthPt, 100.0f), label + ": the VML rectangle");
        CHECK_MSG(vml->children[1].kind == Kind::Ellipse && vml->children[1].lineColor.empty()
                  && Near(vml->children[1].xPt, 100.0f), label + ": the VML oval");
        CHECK_MSG(vml->children[2].kind == Kind::Line && vml->children[2].flipV != vml->children[2].flipH,
                  label + ": the VML line, rising");
    }
    const RichShape* rule = only(5);
    CHECK_MSG(rule && rule->kind == Kind::Line && Lower(rule->lineColor) == "#00b050" && Near(rule->lineWidthPt, 2.0f)
              && Near(runs[5]->imageWidthPt, 300.0f), label + ": the VML rule");
    // A rectangle coloured by its theme style keeps the colour, words and all.
    const RichShape* labelled = only(6);
    const RichTextFrame* labelledFrame = d.FrameFor(*runs[6]);
    const std::string labelledFill = labelled ? labelled->fillColor : labelledFrame ? labelledFrame->backgroundColor : "";
    CHECK_MSG(Lower(labelledFill) == "#70ad47" && FrameText(d, runs[6]->frameIndex) == "Label|",
              label + ": a themed rectangle with words");
    // A VML picture (v:imagedata) floats at the column's right.
    const RichTextRun* logo = nullptr;
    for (const RichDocBlock& b : d.blocks) {
        for (const RichTextRun& run : b.runs) {
            if (run.IsFloatingImage()) logo = &run;
        }
    }
    CHECK_MSG(logo && logo->mediaIndex >= 0 && Near(logo->imageWidthPt, 90.0f) && Near(logo->imageHeightPt, 45.0f)
              && logo->imageFloatAlign == RichTextAlign::Right && logo->imageWrap == RichTextRun::ImageWrap::Square,
              label + ": the VML picture");
}

// Pattern fills (word-patterns.*): red lines rising on white, a blue grid
// with no background.
static void CheckPatterns(const UCRichDocument& d, const std::string& label) {
    const std::vector<const RichTextRun*> runs = FloatingFrames(d);
    CHECK_MSG(runs.size() == 2, label + ": two hatched shapes");
    if (runs.size() != 2) return;
    auto only = [&](size_t i) -> const RichShape* {
        const RichTextFrame* frame = d.FrameFor(*runs[i]);
        return frame && frame->shapes.size() == 1 ? &frame->shapes.front() : nullptr;
    };
    const RichShape* rising = only(0);
    CHECK_MSG(rising && rising->fillPattern.find("pDiag") != std::string::npos && Lower(rising->fillColor) == "#c00000"
              && Lower(rising->patternBackColor) == "#ffffff", label + ": lines rising, on white");
    const RichShape* grid = only(1);
    CHECK_MSG(grid && (grid->fillPattern == "lgGrid" || grid->fillPattern == "smGrid" || grid->fillPattern == "cross")
              && Lower(grid->fillColor) == "#1f4e79" && grid->patternBackColor.empty(), label + ": a grid with no background");
}

// Gradient fills (word-gradients.*): top to bottom, axial at 45 degrees,
// round from the corner.
static void CheckGradients(const UCRichDocument& d, const std::string& label) {
    const std::vector<const RichTextRun*> runs = FloatingFrames(d);
    CHECK_MSG(runs.size() == 3, label + ": three filled shapes");
    if (runs.size() != 3) return;
    auto only = [&](size_t i) -> const RichShape* {
        const RichTextFrame* frame = d.FrameFor(*runs[i]);
        return frame && frame->shapes.size() == 1 ? &frame->shapes.front() : nullptr;
    };
    const RichShape* down = only(0);
    CHECK_MSG(down && down->gradientStops.size() == 2 && !down->gradientRadial && Near(down->gradientAngleDeg, 90.0f)
              && Lower(down->gradientStops.front().color) == "#1f4e79" && Lower(down->gradientStops.back().color) == "#ffffff",
              label + ": a top-to-bottom gradient");
    const RichShape* across = only(1);
    CHECK_MSG(across && across->gradientStops.size() == 3 && Near(across->gradientAngleDeg, 45.0f)
              && Lower(across->gradientStops.front().color) == "#c00000"
              && Lower(across->gradientStops[1].color) == "#ffc000" && Lower(across->gradientStops.back().color) == "#c00000",
              label + ": an axial gradient at 45 degrees");
    const RichShape* round = only(2);
    CHECK_MSG(round && round->gradientRadial && round->gradientStops.size() == 2
              && Lower(round->gradientStops.front().color) == "#ffffff" && Lower(round->gradientStops.back().color) == "#70ad47"
              && Near(round->gradientCenterX * 10.0f, 0.0f) && Near(round->gradientCenterY * 10.0f, 0.0f),
              label + ": a round gradient from the corner");
}

// Highlight, fixed line heights and paragraph frames.
static void CheckHighlightAndFrames(const UCRichDocument& d, const std::string& label) {
    const RichDocBlock* marked = FindBlock(d, "marked");
    const RichTextRun* run = FindRun(marked, "marked");
    CHECK_MSG(run && Lower(run->highlightColor) == "#ffff00", label + ": highlight");
    const RichTextRun* plain = FindRun(marked, " word.");
    CHECK_MSG(plain && plain->highlightColor.empty(), label + ": no highlight after it");

    const RichDocBlock* fixed = FindBlock(d, "fixed height line");
    CHECK_MSG(fixed && Near(fixed->lineHeightPt, 20.0f) && !fixed->lineHeightAtLeast, label + ": exact line height");
    const RichDocBlock* atLeast = FindBlock(d, "at least height line");
    CHECK_MSG(atLeast && Near(atLeast->lineHeightPt, 18.0f) && atLeast->lineHeightAtLeast,
              label + ": at-least line height");

    const RichDocBlock* boxOne = FindBlock(d, "boxed one");
    const RichDocBlock* boxTwo = FindBlock(d, "boxed two");
    CHECK_MSG(boxOne && Near(boxOne->paragraphBorderTop.widthPt, 0.5f) && Near(boxOne->paragraphBorderLeft.widthPt, 0.5f)
              && Lower(boxOne->paragraphBackground) == "#eeeeee", label + ": boxed paragraph");
    CHECK_MSG(boxOne && boxTwo && boxOne->SameParagraphFrame(*boxTwo), label + ": one box");
    const RichDocBlock* ruled = FindBlock(d, "ruled paragraph");
    CHECK_MSG(ruled && Near(ruled->paragraphBorderTop.widthPt, 1.0f) && Lower(ruled->paragraphBorderTop.color) == "#808080"
              && !ruled->paragraphBorderBottom.IsVisible() && ruled->paragraphBackground.empty(),
              label + ": rule above");
}

// Cell borders and fills of the fixture's tables.
static void CheckCellFrames(const UCRichDocument& d, const std::string& label) {
    const RichDocBlock* table = nullptr;
    const RichTableCell* header = FindCell(d, "Date", &table);
    CHECK_MSG(table && table->tableBordersFromDocument, label + ": borders come from the document");
    auto lower = [](std::string v) { for (char& c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return v; };
    CHECK_MSG(header && lower(header->backgroundColor) == "#ddeeff", label + ": header fill");
    CHECK_MSG(header && Near(header->borderTop.widthPt, 0.5f) && Near(header->borderLeft.widthPt, 0.5f)
              && (header->borderTop.color.empty() || header->borderTop.color == "#000000"), label + ": grid line");
    const RichTableCell* thick = FindCell(d, "250.50");
    CHECK_MSG(thick && Near(thick->borderBottom.widthPt, 2.0f) && lower(thick->borderBottom.color) == "#0000ff"
              && Near(thick->borderRight.widthPt, 0.5f), label + ": thick blue bottom line");
    CHECK_MSG(thick && thick->backgroundColor.empty(), label + ": no fill");
    const RichTableCell* layout = FindCell(d, "layout left");
    CHECK_MSG(layout && !layout->borderTop.IsVisible() && !layout->borderBottom.IsVisible()
              && !layout->borderLeft.IsVisible() && !layout->borderRight.IsVisible(),
              label + ": borderless layout table");
}

// Paragraph geometry and symbol fonts of the fixture (and of what the
// writers make of it).
static void CheckGeometry(const UCRichDocument& d, const std::string& label) {
    CHECK_MSG(Near(d.defaultTabStopPt, 36.0f), label + ": default tab 0.5in");

    const RichDocBlock* indented = FindBlock(d, "Indented paragraph");
    CHECK_MSG(indented && Near(indented->leftIndentPt, 72.0f) && Near(indented->rightIndentPt, 36.0f)
              && Near(indented->firstLineIndentPt, 18.0f), label + ": indents");
    CHECK_MSG(indented && Near(indented->spaceBeforePt, 12.0f) && Near(indented->spaceAfterPt, 6.0f),
              label + ": spacing");
    CHECK_MSG(indented && std::abs(indented->lineSpacing - 1.5f) < 0.01f, label + ": line spacing");

    const RichDocBlock* hanging = FindBlock(d, "Hanging:");
    CHECK_MSG(hanging && Near(hanging->leftIndentPt, 36.0f) && Near(hanging->firstLineIndentPt, -36.0f),
              label + ": hanging indent");

    const RichDocBlock* tabbed = FindBlock(d, "centre");
    CHECK_MSG(tabbed && tabbed->tabStops.size() == 4, label + ": tab stops");
    if (tabbed && tabbed->tabStops.size() == 4) {
        const RichTabKind kinds[4] = {RichTabKind::Left, RichTabKind::Center, RichTabKind::Right,
                                      RichTabKind::Decimal};
        const float positions[4] = {72.0f, 216.0f, 360.0f, 432.0f};
        for (size_t i = 0; i < 4; ++i) {
            CHECK_MSG(tabbed->tabStops[i].kind == kinds[i] && Near(tabbed->tabStops[i].positionPt, positions[i]),
                      label + ": tab " + std::to_string(i));
        }
    }

    // Wingdings "(*" is a telephone and an envelope; the symbol font is gone.
    const RichDocBlock* symbols = FindBlock(d, "symbols");
    CHECK_MSG(symbols && UCRichDocument::ConcatenateRunText(symbols->runs).rfind("\xE2\x98\x8E\xE2\x9C\x89", 0) == 0,
              label + ": Wingdings mapped to Unicode");
    if (symbols) {
        for (const auto& run : symbols->runs) CHECK_MSG(Lower(run.fontFamily) != "wingdings", label);
    }
}

// Tests/fixtures/word97-formatting.{fodt,odt,doc,docx} are one document: the .fodt
// is the hand-written source, the .odt and .doc are LibreOffice's saves of it
// (soffice --convert-to odt / "doc:MS Word 97"). Every reader has to recover
// the same structure from them.
static void CheckFormattingFixture(const UCRichDocument& d, const std::string& label) {
    CHECK_MSG(!d.blocks.empty() && d.blocks[0].type == RichBlockType::Heading
              && d.blocks[0].headingLevel == 1, label);

    const RichDocBlock* styled = FindBlock(d, "Plain");
    CHECK_MSG(styled != nullptr, label);
    if (styled) {
        // Spaces between two styled spans are real spaces.
        CHECK_MSG(UCRichDocument::ConcatenateRunText(styled->runs)
                      == "Plain bold red under struck E=mc2 big link text.", label);
        const RichTextRun* run = FindRun(styled, "bold");
        CHECK_MSG(run && run->bold, label + ": bold");
        run = FindRun(styled, "red");
        CHECK_MSG(run && Lower(run->color) == "#c00000", label + ": colour");
        run = FindRun(styled, "under");
        CHECK_MSG(run && run->underline, label + ": underline");
        run = FindRun(styled, "struck");
        CHECK_MSG(run && run->strikethrough, label + ": strike");
        run = FindRun(styled, "2");
        CHECK_MSG(run && run->superscript, label + ": superscript");
        run = FindRun(styled, "big");
        CHECK_MSG(run && run->fontSizePt == 16.0f, label + ": size");
        run = FindRun(styled, "link text");
        CHECK_MSG(run && run->linkTarget == "https://example.org/doc", label + ": link");
    }

    const RichDocBlock* centred = FindBlock(d, "Centred line");
    CHECK_MSG(centred && centred->align == RichTextAlign::Center, label + ": alignment");

    const RichDocBlock* nested = FindBlock(d, "bullet A.1");
    CHECK_MSG(nested && nested->type == RichBlockType::ListItem && !nested->orderedList
              && nested->listLevel == 1, label + ": nested bullet");

    // Numbering runs on across the interrupting paragraph, and a list can
    // start at 5.
    auto numberOf = [&](const std::string& text) {
        size_t index = 0;
        return FindBlock(d, text, &index) ? RichDocOrderedItemNumber(d.blocks, index) : -1;
    };
    CHECK_MSG(numberOf("step one") == 1, label + ": step one");
    CHECK_MSG(numberOf("step two") == 2, label + ": step two");
    CHECK_MSG(numberOf("step three") == 3, label + ": numbering continues");
    CHECK_MSG(numberOf("item five") == 5, label + ": start value");
    CHECK_MSG(numberOf("item six") == 6, label + ": after start value");

    const RichDocBlock* table = nullptr;
    for (const auto& b : d.blocks) {
        if (b.type == RichBlockType::Table) { table = &b; break; }
    }
    // Word 97 has no separator between two adjacent tables, so the .doc (like
    // Word itself) shows the layout table as further rows of this one.
    CHECK_MSG(table && table->tableRows.size() >= 3, label + ": table");
    if (table && table->tableRows.size() >= 3) {
        CHECK_MSG(table->tableRows[0].header, label + ": header row");
        CHECK_MSG(table->tableRows[0].cells[0].align == RichTextAlign::Center, label + ": header centred");
        CHECK_MSG(table->tableRows[1].cells[1].align == RichTextAlign::Right, label + ": amount right");
        CHECK_MSG(UCRichDocument::ConcatenateRunText(table->tableRows[1].cells[1].runs) == "1,000.00",
                  label);
        CHECK_MSG(table->tableColumnWidths.size() == 2, label + ": column widths");
        if (table->tableColumnWidths.size() == 2) {
            const float ratio = table->tableColumnWidths[1] / table->tableColumnWidths[0];
            CHECK_MSG(ratio > 2.9f && ratio < 3.1f, label + ": 1.5in : 4.5in");
        }
    }

    const RichDocBlock* picture = FindBlock(d, "Picture:");
    bool inlinePicture = false;
    if (picture) {
        for (const auto& run : picture->runs) {
            if (run.IsInlineImage() && run.mediaIndex >= 0
                && run.mediaIndex < static_cast<int>(d.media.size())
                && d.media[static_cast<size_t>(run.mediaIndex)].mimeType == "image/png") {
                inlinePicture = true;
            }
        }
    }
    CHECK_MSG(inlinePicture, label + ": inline PNG picture");

    size_t afterBreak = 0;
    CHECK_MSG(FindBlock(d, "After the page break.", &afterBreak) && afterBreak > 0
              && d.blocks[afterBreak - 1].type == RichBlockType::PageBreak, label + ": page break");

    CheckGeometry(d, label);
    CheckCellFrames(d, label);
    CheckListLabels(d, label);
    CheckHighlightAndFrames(d, label);
    CheckTablePlacement(d, label);
    CheckPageLayout(d, label);
}

static UCRichDocument BuildSampleDocument() {
    std::string imgPath = TmpPath("sample.png");
    WriteFile(imgPath, kTinyPng, sizeof(kTinyPng));

    std::string markdown =
        "# Title Heading\n"
        "\n"
        "Plain paragraph with **bold**, *italic*, ***both***, ~~strike~~ and `code`.\n"
        "A [link](https://example.com/page) in a line.\n"
        "\n"
        "## Second level\n"
        "\n"
        "- first bullet\n"
        "- second bullet\n"
        "  - nested bullet\n"
        "1. first number\n"
        "2. second number\n"
        "\n"
        "> a block quote line\n"
        "\n"
        "```cpp\n"
        "int main() { return 0; }\n"
        "```\n"
        "\n"
        "| Name | Value |\n"
        "| --- | --- |\n"
        "| alpha | 1 |\n"
        "| beta | 2 |\n"
        "\n"
        "![tiny](" + imgPath + ")\n"
        "\n"
        "---\n"
        "\n"
        "Final paragraph.\n";

    UCRichDocument doc = UCRichDocument::FromMarkdown(markdown);
    doc.metadata.title = "Round Trip Sample";
    doc.metadata.author = "UltraCanvas Test";
    return doc;
}

static void CheckModelShape(const UCRichDocument& doc, const char* label) {
    int headings = 0, lists = 0, orderedItems = 0, tables = 0, images = 0,
        quotes = 0, codeBlocks = 0, rules = 0;
    bool sawBold = false, sawItalic = false, sawStrike = false, sawCode = false, sawLink = false;
    for (const auto& b : doc.blocks) {
        switch (b.type) {
            case RichBlockType::Heading: ++headings; break;
            case RichBlockType::ListItem: ++lists; if (b.orderedList) ++orderedItems; break;
            case RichBlockType::Table: ++tables; break;
            case RichBlockType::Image: ++images; break;
            case RichBlockType::BlockQuote: ++quotes; break;
            case RichBlockType::CodeBlock: ++codeBlocks; break;
            case RichBlockType::HorizontalRule: ++rules; break;
            default: break;
        }
        for (const auto& r : b.runs) {
            if (r.bold) sawBold = true;
            if (r.italic) sawItalic = true;
            if (r.strikethrough) sawStrike = true;
            if (r.code) sawCode = true;
            if (!r.linkTarget.empty()) sawLink = true;
        }
    }
    CHECK_MSG(headings == 2, label);
    CHECK_MSG(lists == 5, label);
    CHECK_MSG(orderedItems == 2, label);
    CHECK_MSG(tables == 1, label);
    CHECK_MSG(images == 1, label);
    CHECK_MSG(quotes == 1, label);
    CHECK_MSG(codeBlocks == 1, label);
    CHECK_MSG(rules >= 1, label);
    CHECK_MSG(sawBold && sawItalic && sawStrike && sawCode && sawLink, label);
    CHECK_MSG(!doc.media.empty(), label);
    if (!doc.media.empty()) {
        CHECK_MSG(doc.media[0].data.size() == sizeof(kTinyPng), label);
    }
    // Table content check
    for (const auto& b : doc.blocks) {
        if (b.type != RichBlockType::Table) continue;
        CHECK_MSG(b.tableRows.size() == 3, label);
        if (b.tableRows.size() == 3 && b.tableRows[1].cells.size() == 2) {
            CHECK_MSG(UCRichDocument::ConcatenateRunText(b.tableRows[1].cells[0].runs) == "alpha", label);
        }
    }
    // Inline text sanity
    std::string plain = doc.ToPlainText();
    CHECK_MSG(plain.find("Plain paragraph with bold, italic, both, strike and code.") != std::string::npos, label);
    CHECK_MSG(plain.find("int main() { return 0; }") != std::string::npos, label);
}

int main(int argc, char** argv) {
    gTmpDir = (argc > 1)
        ? std::string(argv[1])
        : UltraCanvas::PathToUtf8(std::filesystem::temp_directory_path() /
                                  "wordformats-test-out");
    std::filesystem::create_directories(UltraCanvas::PathFromUtf8(gTmpDir));

    // ===== 1. Markdown parse sanity =====
    UCRichDocument doc = BuildSampleDocument();
    CheckModelShape(doc, "markdown-parse");

    // ===== 2. ODT round trip =====
    {
        std::string err;
        CHECK_MSG(UCWordDocumentIO::SaveOdt(TmpPath("sample.odt"), doc, err), err);
        UCRichDocument back;
        CHECK_MSG(UCWordDocumentIO::LoadOdt(TmpPath("sample.odt"), back, err), err);
        CheckModelShape(back, "odt-roundtrip");
        CHECK(back.metadata.title == "Round Trip Sample");
        CHECK(back.metadata.author == "UltraCanvas Test");

        // Second generation must be stable: Save(Load(Save(x))) == same shape.
        CHECK_MSG(UCWordDocumentIO::SaveOdt(TmpPath("sample2.odt"), back, err), err);
        UCRichDocument gen2;
        CHECK_MSG(UCWordDocumentIO::LoadOdt(TmpPath("sample2.odt"), gen2, err), err);
        CheckModelShape(gen2, "odt-gen2");
    }

    // ===== 3. DOCX round trip =====
    {
        std::string err;
        CHECK_MSG(UCWordDocumentIO::SaveDocx(TmpPath("sample.docx"), doc, err), err);
        UCRichDocument back;
        CHECK_MSG(UCWordDocumentIO::LoadDocx(TmpPath("sample.docx"), back, err), err);
        CheckModelShape(back, "docx-roundtrip");
        CHECK(back.metadata.title == "Round Trip Sample");

        CHECK_MSG(UCWordDocumentIO::SaveDocx(TmpPath("sample2.docx"), back, err), err);
        UCRichDocument gen2;
        CHECK_MSG(UCWordDocumentIO::LoadDocx(TmpPath("sample2.docx"), gen2, err), err);
        CheckModelShape(gen2, "docx-gen2");
    }

    // ===== 4. Cross-format conversion docx -> odt =====
    {
        std::string err;
        UCRichDocument fromDocx;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("sample.docx"), fromDocx, err), err);
        CHECK_MSG(UCWordDocumentIO::Save(TmpPath("converted.odt"), fromDocx, err), err);
        UCRichDocument converted;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("converted.odt"), converted, err), err);
        CheckModelShape(converted, "docx-to-odt");
    }

    // ===== 5. Signature-based detection =====
    {
        CHECK(DetectWordDocumentFormat(TmpPath("sample.odt")) == WordDocumentFormat::Odt);
        CHECK(DetectWordDocumentFormat(TmpPath("sample.docx")) == WordDocumentFormat::Docx);

        // Renamed files must still classify by content.
        std::ifstream src(TmpPath("sample.docx"), std::ios::binary);
        std::ofstream dst(TmpPath("renamed.odt"), std::ios::binary);
        dst << src.rdbuf();
        src.close(); dst.close();
        CHECK(DetectWordDocumentFormat(TmpPath("renamed.odt")) == WordDocumentFormat::Docx);

        // CFB magic -> legacy .doc; a truncated CFB fails extraction with a
        // friendly convert-to-.docx message.
        const unsigned char cfb[16] = {0xD0,0xCF,0x11,0xE0,0xA1,0xB1,0x1A,0xE1,0,0,0,0,0,0,0,0};
        WriteFile(TmpPath("legacy.doc"), cfb, sizeof(cfb));
        CHECK(DetectWordDocumentFormat(TmpPath("legacy.doc")) == WordDocumentFormat::LegacyDoc);
        UCRichDocument dummy;
        std::string err;
        CHECK(!UCWordDocumentIO::Load(TmpPath("legacy.doc"), dummy, err));
        CHECK(err.find(".docx") != std::string::npos);

        // Garbage is Unknown with a clear error.
        WriteFile(TmpPath("garbage.docx"), "not a zip file at all", 21);
        CHECK(DetectWordDocumentFormat(TmpPath("garbage.docx")) == WordDocumentFormat::Unknown);
        CHECK(!UCWordDocumentIO::Load(TmpPath("garbage.docx"), dummy, err));
        CHECK(!err.empty());
    }

    // ===== 5a. A .docx the way other producers write it =====
    // Word for the web names the main part word/document2.xml; a Python XML
    // library writes ns0:p for w:p; others use the WordprocessingML
    // namespace as the default one. Each read as no Word document at all -
    // Texter showed the file as hex - or as one without a body.
    {
        // A space between two differently formatted words is a run of its
        // own, which the reader has to keep (ProtectWhitespaceRuns).
        {
            std::string err;
            CHECK_MSG(UCWordDocumentIO::SaveDocx(TmpPath("spaces.docx"),
                                                 UCRichDocument::FromMarkdown("Word **bold** *italic* end.\n"), err), err);
        }
        // Every entry of spaces.docx, with the given changes.
        auto rewriteSample = [](const std::string& target,
                                const std::function<void(std::string& name, std::string& data)>& change) {
            UCZipPackageReader in;
            UCZipPackageWriter out;
            if (!in.Open(TmpPath("spaces.docx")) || !out.Open(target)) return false;
            for (const std::string& entry : in.EntryNames()) {
                std::string name = entry, data;
                if (!in.ReadEntry(entry, data)) return false;
                change(name, data);
                if (!out.AddEntry(name, data)) return false;
            }
            return out.Finalize();
        };
        auto replaceAll = [](std::string& text, const std::string& from, const std::string& to) {
            for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size())
                text.replace(at, from.size(), to);
        };
        const std::string wml = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
        auto checkReads = [](const std::string& path, const char* label) {
            CHECK_MSG(DetectWordDocumentFormat(path) == WordDocumentFormat::Docx, label);
            UCRichDocument read;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(path, read, err), std::string(label) + ": " + err);
            CHECK_MSG(read.ToPlainText().find("Word bold italic end.") != std::string::npos,
                      std::string(label) + ": " + read.ToPlainText());
        };

        CHECK(rewriteSample(TmpPath("main-part-document2.docx"), [&](std::string& name, std::string& data) {
            if (name == "word/document.xml") name = "word/document2.xml";
            if (name == "word/_rels/document.xml.rels") name = "word/_rels/document2.xml.rels";
            replaceAll(data, "word/document.xml", "word/document2.xml");   // _rels/.rels
            replaceAll(data, "/word/document.xml", "/word/document2.xml"); // [Content_Types].xml
        }));
        checkReads(TmpPath("main-part-document2.docx"), "docx-main-part-document2");

        CHECK(rewriteSample(TmpPath("prefix-ns0.docx"), [&](std::string& name, std::string& data) {
            if (name != "word/document.xml") return;
            replaceAll(data, "<w:", "<ns0:");
            replaceAll(data, "</w:", "</ns0:");
            replaceAll(data, " w:", " ns0:");
            replaceAll(data, "xmlns:w=", "xmlns:ns0=");
        }));
        checkReads(TmpPath("prefix-ns0.docx"), "docx-prefix-ns0");

        CHECK(rewriteSample(TmpPath("default-namespace.docx"), [&](std::string& name, std::string& data) {
            if (name != "word/document.xml") return;
            replaceAll(data, "<w:", "<");
            replaceAll(data, "</w:", "</");
            replaceAll(data, "xmlns:w=\"" + wml + "\"",
                       "xmlns=\"" + wml + "\" xmlns:w=\"" + wml + "\"");
        }));
        checkReads(TmpPath("default-namespace.docx"), "docx-default-namespace");

        // A package whose office document is not a Word one (a workbook)
        // stays unknown, not a Word document missing its body.
        UCZipPackageWriter workbook;
        CHECK(workbook.Open(TmpPath("workbook.docx")));
        workbook.AddEntry("[Content_Types].xml",
            "<?xml version=\"1.0\"?><Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
            "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/"
            "vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/></Types>");
        workbook.AddEntry("_rels/.rels",
            "<?xml version=\"1.0\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/"
            "relationships/officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>");
        workbook.AddEntry("xl/workbook.xml", "<workbook/>");
        CHECK(workbook.Finalize());
        CHECK(DetectWordDocumentFormat(TmpPath("workbook.docx")) == WordDocumentFormat::Unknown);
    }

    // ===== 5a2. Templates: .ott and .dotx are their documents' packages =====
    // under the template's media type; written as templates by the
    // extension, read back as documents, detected as their format. A .dotm
    // is read, not written.
    {
        auto entry = [](const std::string& path, const char* name) {
            UCZipPackageReader zip;
            std::string data;
            if (zip.Open(path)) zip.ReadEntry(name, data);
            return data;
        };
        CHECK(WordDocumentFormatFromExtension("ott") == WordDocumentFormat::Odt);
        CHECK(WordDocumentFormatFromExtension(".DOTX") == WordDocumentFormat::Docx);
        CHECK(WordDocumentFormatFromExtension("dotm") == WordDocumentFormat::Docx);
        CHECK(IsWordTemplateExtension("letter.ott") && IsWordTemplateExtension("DOTX") &&
              IsWordTemplateExtension("/a/b/c.dotm"));
        CHECK(!IsWordTemplateExtension("letter.odt") && !IsWordTemplateExtension("docx") &&
              !IsWordTemplateExtension("/a.ott/b.docx"));

        std::string err;
        CHECK_MSG(UCWordDocumentIO::Save(TmpPath("template.ott"), doc, err), err);
        CHECK(entry(TmpPath("template.ott"), "mimetype") == "application/vnd.oasis.opendocument.text-template");
        CHECK(entry(TmpPath("template.ott"), "META-INF/manifest.xml")
                  .find("manifest:media-type=\"application/vnd.oasis.opendocument.text-template\"") != std::string::npos);
        CHECK(DetectWordDocumentFormat(TmpPath("template.ott")) == WordDocumentFormat::Odt);
        UCRichDocument fromOtt;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("template.ott"), fromOtt, err), err);
        CheckModelShape(fromOtt, "ott-roundtrip");

        CHECK_MSG(UCWordDocumentIO::Save(TmpPath("template.dotx"), doc, err), err);
        const std::string types = entry(TmpPath("template.dotx"), "[Content_Types].xml");
        CHECK(types.find("wordprocessingml.template.main+xml") != std::string::npos);
        CHECK(types.find("wordprocessingml.document.main+xml") == std::string::npos);
        CHECK(DetectWordDocumentFormat(TmpPath("template.dotx")) == WordDocumentFormat::Docx);
        UCRichDocument fromDotx;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("template.dotx"), fromDotx, err), err);
        CheckModelShape(fromDotx, "dotx-roundtrip");

        // A document saved as .odt / .docx keeps its own media type.
        CHECK(entry(TmpPath("sample.odt"), "mimetype") == "application/vnd.oasis.opendocument.text");
        CHECK(entry(TmpPath("sample.docx"), "[Content_Types].xml").find("template.main+xml") == std::string::npos);

        // A .dotm (a .dotx under the macro-enabled name) reads; it is not written.
        std::filesystem::copy_file(UltraCanvas::PathFromUtf8(TmpPath("template.dotx")),
                                   UltraCanvas::PathFromUtf8(TmpPath("macros.dotm")),
                                   std::filesystem::copy_options::overwrite_existing);
        UCRichDocument fromDotm;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("macros.dotm"), fromDotm, err), err);
        CHECK(fromDotm.ToPlainText() == fromDotx.ToPlainText());
        CHECK(!UCWordDocumentIO::Save(TmpPath("written.dotm"), doc, err) && err.find(".dotx") != std::string::npos);
        CHECK(!std::filesystem::exists(UltraCanvas::PathFromUtf8(TmpPath("written.dotm"))));
    }

    // ===== 5b. Legacy .doc import (real Word 97 fixture) =====
#ifdef WORDTEST_FIXTURE_DIR
    {
        std::string fixture = std::string(WORDTEST_FIXTURE_DIR) + "/legacy-word97.doc";
        if (std::ifstream(UltraCanvas::PathFromUtf8(fixture), std::ios::binary).good()) {
            UCRichDocument legacy;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(fixture, legacy, err), err);
            std::string plain = legacy.ToPlainText();
            CHECK(plain.find("Real Document") != std::string::npos);
            CHECK(plain.find("Normal text with bold part and italic part and a link.")
                  != std::string::npos);
            CHECK(plain.find("numbered two") != std::string::npos);
            CHECK(plain.find("cell 1\tcell 2") != std::string::npos);
            CHECK(plain.find("Closing paragraph.") != std::string::npos);
            // Field instructions (e.g. "HYPERLINK http://...") must be dropped.
            CHECK(plain.find("HYPERLINK") == std::string::npos);
        } else {
            std::cerr << "NOTE: fixture missing, skipping legacy .doc check: "
                      << fixture << "\n";
        }
    }
#endif

    // ===== 5c. Formatted import: the same document as .odt and as .doc =====
#ifdef WORDTEST_FIXTURE_DIR
    {
        for (const char* name : {"word97-formatting.odt", "word97-formatting.doc", "word97-formatting.docx"}) {
            const std::string fixture = std::string(WORDTEST_FIXTURE_DIR) + "/" + name;
            UCRichDocument imported;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(fixture, imported, err), err);
            CheckFormattingFixture(imported, name);

            // What was read survives a save: list numbers, cell alignment and
            // column widths go back out through both writers.
            for (const char* ext : {".odt", ".docx"}) {
                const std::string saved = TmpPath(std::string("resaved-") + name + ext);
                CHECK_MSG(UCWordDocumentIO::Save(saved, imported, err), err);
                UCRichDocument back;
                CHECK_MSG(UCWordDocumentIO::Load(saved, back, err), err);
                const std::string label = std::string(name) + " -> " + ext;
                const RichDocBlock* table = nullptr;
                for (const auto& b : back.blocks) {
                    if (b.type == RichBlockType::Table) { table = &b; break; }
                }
                CHECK_MSG(table && table->tableRows.size() >= 3
                          && table->tableRows[1].cells[1].align == RichTextAlign::Right, label);
                CheckCellFrames(back, label);
                CheckListLabels(back, label);
                CHECK_MSG(table && table->tableColumnWidths.size() == 2
                          && table->tableColumnWidths[1] > 2.9f * table->tableColumnWidths[0], label);
                CheckGeometry(back, label);
                CheckPageLayout(back, label);
                // What an empty paragraph is measured with survives too.
                size_t sized = 0;
                for (size_t b = 0; b < imported.blocks.size(); ++b) {
                    if (imported.blocks[b].type == RichBlockType::Paragraph
                        && imported.blocks[b].paragraphFontSizePt > 0.0f) { sized = b; break; }
                }
                CHECK_MSG(sized > 0 && sized < back.blocks.size()
                          && Near(back.blocks[sized].paragraphFontSizePt, imported.blocks[sized].paragraphFontSizePt),
                          label + ": paragraph font size");
                if (std::string(ext) == ".odt") {
                    size_t index = 0;
                    CHECK_MSG(FindBlock(back, "step three", &index)
                              && RichDocOrderedItemNumber(back.blocks, index) == 3, label);
                    CHECK_MSG(FindBlock(back, "item five", &index)
                              && RichDocOrderedItemNumber(back.blocks, index) == 5, label);
                }
            }
        }
    }
#endif

    // ===== 5d. Positioned frames: the same page as .odt, .docx and .doc =====
#ifdef WORDTEST_FIXTURE_DIR
    {
        for (const char* name : {"word-frames.odt", "word-frames.docx", "word-frames.doc"}) {
            const std::string fixture = std::string(WORDTEST_FIXTURE_DIR) + "/" + name;
            UCRichDocument imported;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(fixture, imported, err), err);
            // LibreOffice saves the picture's "right of the text area" in
            // .doc as right of the page, and reads it back that way.
            const bool docFile = std::string(name).find(".doc") + 4 == std::string(name).size();
            CheckPositionedFrames(imported, name, docFile);
            // Both writers keep the frames, their text, look and placement.
            for (const char* ext : {".odt", ".docx"}) {
                const std::string saved = TmpPath(std::string("resaved-") + name + ext);
                CHECK_MSG(UCWordDocumentIO::Save(saved, imported, err), err);
                UCRichDocument back;
                CHECK_MSG(UCWordDocumentIO::Load(saved, back, err), err);
                CheckPositionedFrames(back, std::string(name) + " -> " + ext, docFile);
            }
        }
    }
#endif

    // ===== 5d2. Frames in the header: the same letterhead as .odt, .docx, .doc =====
#ifdef WORDTEST_FIXTURE_DIR
    {
        for (const char* name : {"word-header-frames.odt", "word-header-frames.docx", "word-header-frames.doc"}) {
            const std::string fixture = std::string(WORDTEST_FIXTURE_DIR) + "/" + name;
            UCRichDocument imported;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(fixture, imported, err), err);
            CheckHeaderFrames(imported, name);
            for (const char* ext : {".odt", ".docx"}) {
                const std::string saved = TmpPath(std::string("resaved-") + name + ext);
                CHECK_MSG(UCWordDocumentIO::Save(saved, imported, err), err);
                UCRichDocument back;
                CHECK_MSG(UCWordDocumentIO::Load(saved, back, err), err);
                CheckHeaderFrames(back, std::string(name) + " -> " + ext);
            }
        }
    }
#endif

    // ===== 5d3. Drawn shapes: lines, boxes, outlines and groups =====
#ifdef WORDTEST_FIXTURE_DIR
    {
        for (const char* name : {"word-patterns.odt", "word-patterns.docx"}) {
            const std::string fixture = std::string(WORDTEST_FIXTURE_DIR) + "/" + name;
            UCRichDocument imported;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(fixture, imported, err), err);
            CheckPatterns(imported, name);
            for (const char* ext : {".odt", ".docx"}) {
                const std::string saved = TmpPath(std::string("resaved-") + name + ext);
                CHECK_MSG(UCWordDocumentIO::Save(saved, imported, err), err);
                UCRichDocument back;
                CHECK_MSG(UCWordDocumentIO::Load(saved, back, err), err);
                CheckPatterns(back, std::string(name) + " -> " + ext);
            }
        }
        // Writer's DOC keeps those hatches as EMF textures: inflated, and
        // kept as EMF pictures repeated across the shapes.
        {
            UCRichDocument d;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(std::string(WORDTEST_FIXTURE_DIR) + "/word-patterns.doc", d, err), err);
            std::vector<const RichTextRun*> runs = FloatingFrames(d);
            const RichTextFrame* frame = runs.empty() ? nullptr : d.FrameFor(*runs[0]);
            const RichShape* shape = frame && frame->shapes.size() == 1 ? &frame->shapes.front() : nullptr;
            const RichDocMedia* texture = shape && shape->fillMediaIndex >= 0
                && shape->fillMediaIndex < static_cast<int>(d.media.size()) ? &d.media[static_cast<size_t>(shape->fillMediaIndex)] : nullptr;
            CHECK_MSG(texture && texture->mimeType == "image/x-emf" && texture->data.size() > 44
                      && texture->data[40] == ' ' && texture->data[41] == 'E' && shape->fillPictureTiled,
                      "word-patterns.doc: the hatch's EMF texture");
        }
        // Metafile pictures in a DOCX (a WMF, an EMF) are kept as they are.
        for (const char* name : {"word-metafile-wmf.docx", "word-metafile-emf.docx"}) {
            UCRichDocument d;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(std::string(WORDTEST_FIXTURE_DIR) + "/" + name, d, err), err);
            const bool wmf = std::string(name).find("wmf") != std::string::npos;
            CHECK_MSG(d.media.size() == 1 && d.media[0].mimeType == (wmf ? "image/x-wmf" : "image/x-emf"),
                      std::string(name) + ": the metafile picture");
        }
        // A pattern tile of its own (Word 97 keeps its patterns as bitmaps):
        // read bit by bit, and named by its nearest preset where a format names them.
        CHECK(RichShape::PatternBit("bits:AA55AA55AA55AA55", 0, 0) && !RichShape::PatternBit("bits:AA55AA55AA55AA55", 1, 0));
        CHECK(RichShape::NearestPresetPattern("bits:AA55AA55AA55AA55") == "pct50");
        CHECK(RichShape::NearestPresetPattern("bits:FF000000FF000000") == "ltHorz");
        for (const char* name : {"word-gradients.odt", "word-gradients.docx", "word-gradients.doc"}) {
            const std::string fixture = std::string(WORDTEST_FIXTURE_DIR) + "/" + name;
            UCRichDocument imported;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(fixture, imported, err), err);
            CheckGradients(imported, name);
            for (const char* ext : {".odt", ".docx"}) {
                const std::string saved = TmpPath(std::string("resaved-") + name + ext);
                CHECK_MSG(UCWordDocumentIO::Save(saved, imported, err), err);
                UCRichDocument back;
                CHECK_MSG(UCWordDocumentIO::Load(saved, back, err), err);
                CheckGradients(back, std::string(name) + " -> " + ext);
            }
        }
        // A drawing resized on the page is saved at its new size, its
        // members scaled with it.
        {
            UCRichDocument d;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(std::string(WORDTEST_FIXTURE_DIR) + "/word-shapes.docx", d, err), err);
            std::vector<const RichTextRun*> runs = FloatingFrames(d);
            if (runs.size() == 7) {
                RichTextRun& group = const_cast<RichTextRun&>(*runs[5]);
                RichTextFrame& frame = d.frames[static_cast<size_t>(group.frameIndex)];
                frame.drawingWidthPt = group.imageWidthPt;
                frame.drawingHeightPt = group.imageHeightPt;
                group.imageWidthPt *= 2.0f;
                group.imageHeightPt *= 2.0f;
                for (const char* ext : {".odt", ".docx"}) {
                    const std::string saved = TmpPath(std::string("resized-drawing") + ext);
                    CHECK_MSG(UCWordDocumentIO::Save(saved, d, err), err);
                    UCRichDocument back;
                    CHECK_MSG(UCWordDocumentIO::Load(saved, back, err), err);
                    std::vector<const RichTextRun*> again = FloatingFrames(back);
                    const RichTextFrame* drawn = again.size() == 7 ? back.FrameFor(*again[5]) : nullptr;
                    const RichShape* g = drawn && drawn->shapes.size() == 1 ? &drawn->shapes.front() : nullptr;
                    // The dot, in its group's box, at twice its place.
                    float dotX = 0.0f, scale = 1.0f;
                    if (g && g->children.size() == 2) {
                        scale = g->widthPt > 0.0f ? again[5]->imageWidthPt / g->widthPt : 1.0f;
                        dotX = g->children[1].xPt * scale;
                    }
                    CHECK_MSG(g && Near(again[5]->imageWidthPt, 425.2f) && Near(dotX, 368.6f),
                              std::string("a resized drawing saved as ") + ext + ": " + std::to_string(dotX));
                }
            }
        }
        // A .docx saved again keeps its theme and font table, byte for byte,
        // named in [Content_Types].xml and the main part's relationships;
        // an embedded font's reference is taken out of the table, and a
        // theme that refers to another part is not kept.
        {
            const std::string fixture = std::string(WORDTEST_FIXTURE_DIR) + "/word-frames.docx";
            UCZipPackageReader source;
            std::string theme, fonts;
            CHECK(source.Open(fixture) && source.ReadEntry("word/theme/theme1.xml", theme)
                  && source.ReadEntry("word/fontTable.xml", fonts));
            UCRichDocument d;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(fixture, d, err), err);
            CHECK_MSG(d.keptParts.size() == 2, std::to_string(d.keptParts.size()) + " parts kept");
            const std::string saved = TmpPath("kept-parts.docx");
            CHECK_MSG(UCWordDocumentIO::SaveDocx(saved, d, err), err);
            UCZipPackageReader out;
            std::string savedTheme, savedFonts, types, rels;
            CHECK(out.Open(saved));
            CHECK(out.ReadEntry("word/theme/theme1.xml", savedTheme) && savedTheme == theme);
            CHECK(out.ReadEntry("word/fontTable.xml", savedFonts) && savedFonts == fonts);
            CHECK(out.ReadEntry("[Content_Types].xml", types)
                  && types.find("/word/theme/theme1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.theme+xml") != std::string::npos
                  && types.find("/word/fontTable.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.fontTable+xml") != std::string::npos);
            CHECK(out.ReadEntry("word/_rels/document.xml.rels", rels)
                  && rels.find("relationships/theme\" Target=\"theme/theme1.xml\"") != std::string::npos
                  && rels.find("relationships/fontTable\" Target=\"fontTable.xml\"") != std::string::npos);
            // Read back, the kept parts come along again, so a second save
            // keeps them too.
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(saved, back, err), err);
            CHECK(back.keptParts.size() == 2);
            // Saved as OpenDocument, they are not written.
            CHECK_MSG(UCWordDocumentIO::SaveOdt(TmpPath("kept-parts.odt"), d, err), err);
            UCZipPackageReader odt;
            CHECK(odt.Open(TmpPath("kept-parts.odt")) && !odt.HasEntry("word/fontTable.xml"));

            // A package with an embedded font and a theme with a picture fill.
            UCZipPackageWriter edited;
            CHECK(edited.Open(TmpPath("embedded-font.docx")));
            const std::string embed = "<w:embedRegular r:id=\"rId1\" w:fontKey=\"{00000000-0000-0000-0000-000000000000}\"/>";
            std::string fontsWithEmbed = fonts;
            const size_t arial = fontsWithEmbed.find("<w:font w:name=\"Arial\">");
            CHECK(arial != std::string::npos);
            if (arial != std::string::npos) fontsWithEmbed.insert(fontsWithEmbed.find("</w:font>", arial), embed);
            std::string themeWithPicture = theme;
            themeWithPicture.insert(themeWithPicture.rfind("</a:theme>"), "<a:extLst><a:blip r:embed=\"rId9\"/></a:extLst>");
            for (const std::string& name : source.EntryNames()) {
                std::string data;
                source.ReadEntry(name, data);
                if (name == "word/fontTable.xml") data = fontsWithEmbed;
                if (name == "word/theme/theme1.xml") data = themeWithPicture;
                edited.AddEntry(name, data);
            }
            CHECK(edited.Finalize());
            UCRichDocument withEmbed;
            CHECK_MSG(UCWordDocumentIO::Load(TmpPath("embedded-font.docx"), withEmbed, err), err);
            CHECK_MSG(withEmbed.keptParts.size() == 1 && withEmbed.keptParts[0].name == "word/fontTable.xml",
                      std::to_string(withEmbed.keptParts.size()) + " parts kept from the edited package");
            CHECK(!withEmbed.keptParts.empty() && withEmbed.keptParts[0].data == fonts);
        }
        for (const char* name : {"word-shapes.odt", "word-shapes.docx", "word-shapes.doc", "word-shapes-word.docx"}) {
            const std::string fixture = std::string(WORDTEST_FIXTURE_DIR) + "/" + name;
            UCRichDocument imported;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(fixture, imported, err), err);
            const bool word = std::string(name) == "word-shapes-word.docx";
            if (word) CheckWordShapes(imported, name);
            else CheckDrawnShapes(imported, name);
            // Both writers keep the shapes, their look, words and places.
            for (const char* ext : {".odt", ".docx"}) {
                const std::string saved = TmpPath(std::string("resaved-") + name + ext);
                CHECK_MSG(UCWordDocumentIO::Save(saved, imported, err), err);
                UCRichDocument back;
                CHECK_MSG(UCWordDocumentIO::Load(saved, back, err), err);
                if (word) CheckWordShapes(back, std::string(name) + " -> " + ext);
                else CheckDrawnShapes(back, std::string(name) + " -> " + ext);
            }
        }
    }
#endif

    // ===== 5e. Symbol fonts: the three encodings of one character =====
    {
        CHECK(WordFormatInternal::SymbolFontCharToUnicode("Wingdings", 0x28) == 0x260E);    // telephone
        CHECK(WordFormatInternal::SymbolFontCharToUnicode("Wingdings", 0xF028) == 0x260E);  // U+F000 + code
        CHECK(WordFormatInternal::SymbolFontCharToUnicode("Wingdings", 0xFC) == 0x2713);    // check mark
        CHECK(WordFormatInternal::SymbolFontCharToUnicode("Webdings", 0xF09C) == 0x2709);   // e-mail
        CHECK(WordFormatInternal::SymbolFontCharToUnicode("Webdings", 0xCA) == 0x1F5A8);    // printer
        CHECK(WordFormatInternal::SymbolFontCharToUnicode("Symbol", 0x61) == 0x03B1);       // alpha
        CHECK(WordFormatInternal::SymbolFontCharToUnicode("SYMBOL", 0xB3) == 0x2265);       // >=
        CHECK(WordFormatInternal::SymbolFontCharToUnicode("Arial", 0x28) == 0);             // not a symbol font
        CHECK(WordFormatInternal::SymbolFontCharToUnicode("Symbola", 0x61) == 0);

        UCRichDocument symbolDoc;
        RichDocBlock paragraph;
        RichTextRun run;
        run.text = "(";
        run.fontFamily = "Wingdings";
        paragraph.runs.push_back(run);
        RichDocBlock table;
        table.type = RichBlockType::Table;
        table.tableRows.resize(1);
        RichTableCell cell;
        RichTextRun alpha;
        alpha.text = "a";
        alpha.fontFamily = "Symbol";
        cell.runs.push_back(alpha);
        table.tableRows[0].cells.push_back(cell);
        symbolDoc.blocks = {paragraph, table};
        WordFormatInternal::MapSymbolFontRuns(symbolDoc);
        CHECK(symbolDoc.blocks[0].runs[0].text == "\xE2\x98\x8E");
        CHECK(symbolDoc.blocks[0].runs[0].fontFamily.empty());
        CHECK(symbolDoc.blocks[1].tableRows[0].cells[0].runs[0].text == "\xCE\xB1");
    }

    // ===== 5f. Enter keeps the paragraph's geometry =====
    {
        auto geometryDoc = std::make_shared<UCRichDocument>();
        RichDocBlock paragraph;
        RichTextRun run;
        run.text = "first second";
        paragraph.runs.push_back(run);
        paragraph.leftIndentPt = 36.0f;
        paragraph.spaceAfterPt = 6.0f;
        paragraph.tabStops.push_back(RichTabStop{100.0f, RichTabKind::Right});
        geometryDoc->blocks.push_back(paragraph);
        UCRichDocumentEditor editor;
        editor.SetDocument(geometryDoc);
        editor.SetCaret(RichDocPosition(0, 5));
        editor.SplitBlock();
        CHECK(geometryDoc->blocks.size() == 2);
        if (geometryDoc->blocks.size() == 2) {
            const RichDocBlock& second = geometryDoc->blocks[1];
            CHECK(second.leftIndentPt == 36.0f && second.spaceAfterPt == 6.0f
                  && second.tabStops.size() == 1);
        }
    }

    // ===== 5g. Rows and columns added to a framed table look like it =====
    {
        auto framedDoc = std::make_shared<UCRichDocument>();
        RichDocBlock table;
        table.type = RichBlockType::Table;
        table.tableBordersFromDocument = true;
        table.tableRows.resize(1);
        RichTableCell cell;
        cell.borderTop.widthPt = cell.borderBottom.widthPt = 1.0f;
        cell.borderLeft.widthPt = cell.borderRight.widthPt = 1.0f;
        cell.borderBottom.color = "#FF0000";
        cell.backgroundColor = "#EEEEEE";
        table.tableRows[0].cells = {cell, cell};
        framedDoc->blocks.push_back(table);
        UCRichDocumentEditor editor;
        editor.SetDocument(framedDoc);
        CHECK(editor.InsertTableRow(0, 0, true));
        CHECK(editor.InsertTableColumn(0, 1, true));
        const RichDocBlock& grown = framedDoc->blocks[0];
        CHECK(grown.tableRows.size() == 2);
        for (const auto& row : grown.tableRows) {
            CHECK(row.cells.size() == 3);
            for (const auto& added : row.cells) {
                CHECK(added.borderBottom.color == "#FF0000" && added.backgroundColor == "#EEEEEE"
                      && added.borderLeft.IsVisible());
            }
        }
    }

    // ===== 5g1. A table made in the editor survives ODT and DOCX =====
    // As it was inserted, its lines, header and column widths changed; and it
    // is as wide as the text in the file too, not as its words.
    {
        auto made = std::make_shared<UCRichDocument>();
        made->page.widthPt = 595.0f;
        made->page.heightPt = 842.0f;
        made->page.marginLeftPt = made->page.marginRightPt = 72.0f;
        made->page.marginTopPt = made->page.marginBottomPt = 72.0f;
        UCRichDocumentEditor editor;
        editor.SetDocument(made);
        const int at = editor.InsertTable(3, 2, *FindRichTableDesign("header"));
        CHECK(at >= 0);
        const char* words[3][2] = {{"head one", "head two"}, {"body one", "body two"}, {"last one", "last two"}};
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 2; ++c) {
                editor.SetCaret(RichDocPosition(at, r, c, 0));
                editor.InsertText(words[r][c]);
            }
        }
        // The last row: no line under it, a thick red one over it.
        RichTableLines bottom, top;
        bottom.bottom = top.top = true;
        CHECK(editor.SetCellBorders(RichTableScope::Row, bottom, RichBorder()));
        CHECK(editor.SetCellBorders(RichTableScope::Row, top, RichBorder{2.25f, "#C00000", RichBorderStyle::Solid}));
        CHECK(editor.SetCellShading(RichTableScope::Cells, "#FFF2CC"));
        CHECK(editor.SetTableColumnWidths(at, {100.0f, 351.0f}));
        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("madetable.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *made, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            const RichDocBlock* table = nullptr;
            for (const RichDocBlock& block : back.blocks) {
                if (block.type == RichBlockType::Table) { table = &block; break; }
            }
            CHECK_MSG(table && table->tableRows.size() == 3, ext);
            if (!table || table->tableRows.size() != 3) continue;
            CHECK_MSG(table->tableWidthPt == 0.0f && (table->tableWidthPercent == 0.0f || table->tableWidthPercent == 100.0f), ext);
            CHECK_MSG(table->tableColumnWidths.size() == 2 && !table->tableAutoFit
                      && std::fabs(table->tableColumnWidths[1] / table->tableColumnWidths[0] - 3.51f) < 0.03f, ext);
            CHECK_MSG(table->tableRows[0].header && !table->tableRows[1].header, ext);
            const RichTableCell* head = FindCell(back, "head one");
            const RichTableCell* body = FindCell(back, "body one");
            const RichTableCell* last = FindCell(back, "last two");
            CHECK_MSG(head && body && last, ext);
            if (!head || !body || !last) continue;
            CHECK_MSG(head->backgroundColor == "#E7E6E6" && head->runs.front().bold && !body->runs.front().bold, ext);
            CHECK_MSG(std::fabs(head->borderTop.widthPt - 0.5f) < 0.01f && head->borderTop.style == RichBorderStyle::Solid, ext);
            CHECK_MSG(!last->borderBottom.IsVisible() && std::fabs(last->borderTop.widthPt - 2.25f) < 0.05f
                      && last->borderTop.color == "#C00000" && last->backgroundColor == "#FFF2CC", ext);
        }
        // In a web page: its width and its columns' shares.
        const std::string html = made->ToHTML();
        CHECK(html.find("width:100%") != std::string::npos && html.find("<colgroup><col style=\"width:22") != std::string::npos);
        CHECK(html.find("<th style=\"text-align:left;font-weight:normal;") != std::string::npos);

        // Every numbering survives: a list of each.
        auto lists = std::make_shared<UCRichDocument>();
        const RichNumberFormat formats[] = {RichNumberFormat::LowerLetter, RichNumberFormat::UpperLetter,
                                            RichNumberFormat::LowerRoman, RichNumberFormat::UpperRoman};
        for (const RichNumberFormat format : formats) {
            for (int i = 0; i < 2; ++i) {
                RichDocBlock item;
                item.type = RichBlockType::ListItem;
                item.orderedList = true;
                item.numberFormat = format;
                RichTextRun run;
                run.text = "item";
                item.runs = {run};
                lists->blocks.push_back(item);
            }
            RichDocBlock between;
            between.type = RichBlockType::Paragraph;
            RichTextRun run;
            run.text = "between";
            between.runs = {run};
            lists->blocks.push_back(between);
        }
        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("numberings.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *lists, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            std::vector<RichNumberFormat> found;
            for (const RichDocBlock& block : back.blocks) {
                if (block.type == RichBlockType::ListItem) found.push_back(block.numberFormat);
            }
            CHECK_MSG(found.size() == 8 && found[0] == formats[0] && found[3] == formats[1] && found[4] == formats[2]
                      && found[7] == formats[3], ext);
        }
    }

    // ===== 5g2. Border line styles survive ODT and DOCX =====
    {
        CHECK(RichBorderStyleFromName("double") == RichBorderStyle::Double);
        CHECK(RichBorderStyleFromName("thinThickSmallGap") == RichBorderStyle::Double);
        CHECK(RichBorderStyleFromName("dotDash") == RichBorderStyle::Dashed);
        CHECK(RichBorderStyleFromName("dotted") == RichBorderStyle::Dotted);
        CHECK(RichBorderStyleFromName("single") == RichBorderStyle::Solid);

        UCRichDocument styled;
        RichDocBlock table;
        table.type = RichBlockType::Table;
        table.tableBordersFromDocument = true;
        table.tableRows.resize(1);
        RichTableCell cell;
        cell.borderTop = {1.5f, "#000000", RichBorderStyle::Double};
        cell.borderBottom = {1.0f, "#000000", RichBorderStyle::Dotted};
        cell.borderLeft = {1.0f, "#000000", RichBorderStyle::Dashed};
        cell.borderRight = {1.0f, "#000000", RichBorderStyle::Solid};
        RichTextRun run;
        run.text = "styled border cell";
        cell.runs.push_back(run);
        table.tableRows[0].cells = {cell};
        styled.blocks.push_back(table);
        RichDocBlock para;
        para.type = RichBlockType::Paragraph;
        para.paragraphBorderBottom = {1.0f, "#000000", RichBorderStyle::Dashed};
        run.text = "framed paragraph";
        para.runs.push_back(run);
        styled.blocks.push_back(para);

        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("borderstyles.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, styled, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            const RichTableCell* found = FindCell(back, "styled border cell");
            CHECK_MSG(found, ext);
            if (found) {
                CHECK_MSG(found->borderTop.style == RichBorderStyle::Double, ext);
                CHECK_MSG(found->borderBottom.style == RichBorderStyle::Dotted, ext);
                CHECK_MSG(found->borderLeft.style == RichBorderStyle::Dashed, ext);
                CHECK_MSG(found->borderRight.style == RichBorderStyle::Solid, ext);
            }
            const RichDocBlock* framed = FindBlock(back, "framed paragraph");
            CHECK_MSG(framed && framed->paragraphBorderBottom.style == RichBorderStyle::Dashed, ext);
        }

        // A web page: the HTML writer states each side's style, and the
        // importer reads a cell's border (its widest side) back in its style.
        // Two columns: a one-column table is a layout's scaffolding to it.
        for (RichBorderStyle style : {RichBorderStyle::Dashed, RichBorderStyle::Dotted, RichBorderStyle::Double}) {
            UCRichDocument page = styled;
            RichTableCell& only = page.blocks[0].tableRows[0].cells[0];
            only.borderTop = only.borderBottom = only.borderLeft = only.borderRight = {1.5f, "#000000", style};
            RichTableCell next = only;
            next.runs[0].text = "next cell";
            page.blocks[0].tableRows[0].cells.push_back(next);
            const std::string html = page.ToHTML();
            CHECK(html.find(std::string("pt ") + RichBorderStyleOdfName(style) + " #000000") != std::string::npos);
            const UCRichDocument back = UCRichDocument::FromHTML(html);
            const RichTableCell* found = FindCell(back, "styled border cell");
            CHECK_MSG(found && found->borderTop.style == style, RichBorderStyleOdfName(style));
        }
    }

    // ===== 5g3. Check lists: Markdown, ODT, DOCX, editing =====
    {
        UCRichDocument md = UCRichDocument::FromMarkdown("- [ ] buy milk\n- [x] pay rent\n- plain bullet\n");
        CHECK(md.blocks.size() == 3);
        if (md.blocks.size() == 3) {
            CHECK(md.blocks[0].checkbox && !md.blocks[0].checked);
            CHECK(md.blocks[1].checkbox && md.blocks[1].checked);
            CHECK(!md.blocks[2].checkbox);
            CHECK(UCRichDocument::ConcatenateRunText(md.blocks[0].runs) == "buy milk");
        }
        const std::string back = md.ToMarkdown();
        CHECK_MSG(back.find("- [ ] buy milk") != std::string::npos && back.find("- [x] pay rent") != std::string::npos, back);

        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("checklist.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, md, err), err);
            UCRichDocument loaded;
            CHECK_MSG(UCWordDocumentIO::Load(path, loaded, err), err);
            const RichDocBlock* milk = FindBlock(loaded, "buy milk");
            const RichDocBlock* rent = FindBlock(loaded, "pay rent");
            const RichDocBlock* plain = FindBlock(loaded, "plain bullet");
            CHECK_MSG(milk && milk->checkbox && !milk->checked
                      && UCRichDocument::ConcatenateRunText(milk->runs) == "buy milk", ext);
            CHECK_MSG(rent && rent->checkbox && rent->checked, ext);
            CHECK_MSG(plain && !plain->checkbox, ext);
        }

        // A Word check box: a paragraph opening with the box glyph.
        UCRichDocument word;
        RichDocBlock para;
        RichTextRun run;
        run.text = "\xE2\x98\x92 done already";
        para.runs.push_back(run);
        word.blocks.push_back(para);
        CHECK(word.ReadCheckboxPrefixes() == 1);
        CHECK(word.blocks[0].type == RichBlockType::ListItem && word.blocks[0].checkbox && word.blocks[0].checked);
        CHECK(UCRichDocument::ConcatenateRunText(word.blocks[0].runs) == "done already");

        auto editDoc = std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown("one\n\ntwo\n"));
        UCRichDocumentEditor editor;
        editor.SetDocument(editDoc);
        editor.SelectAll();
        editor.ToggleCheckList();
        CHECK(editDoc->blocks[0].checkbox && editDoc->blocks[1].checkbox);
        CHECK(editor.ToggleChecked(1) && editDoc->blocks[1].checked);
        editor.Undo();
        CHECK(!editDoc->blocks[1].checked);
        editor.SetCaret(RichDocPosition(0, 3));
        editor.SplitBlock();
        CHECK(editDoc->blocks[1].checkbox && !editDoc->blocks[1].checked);
        editor.SelectAll();
        editor.ToggleCheckList();
        CHECK(editDoc->blocks[0].type == RichBlockType::Paragraph && !editDoc->blocks[0].checkbox);
    }

    // ===== 5g4. Floating pictures keep their wrap and place =====
    {
        UCRichDocument floating;
        const std::vector<uint8_t> png(kTinyPng, kTinyPng + sizeof(kTinyPng));
        const int media = floating.AddMedia("dot.png", "image/png", png);
        auto paragraph = [&](RichTextRun::ImageWrap wrap, RichTextAlign align, float offsetX,
                             const std::string& text) {
            RichDocBlock block;
            RichTextRun picture;
            picture.text = RichTextRun::kObjectReplacement;
            picture.mediaIndex = media;
            picture.imageWidthPt = 60.0f;
            picture.imageHeightPt = 40.0f;
            picture.imageAltText = "dot";
            picture.imageWrap = wrap;
            picture.imageFloatAlign = align;
            picture.imageOffsetXPt = offsetX;
            picture.imageOffsetYPt = 12.0f;
            RichTextRun words;
            words.text = text;
            block.runs = {picture, words};
            return block;
        };
        floating.blocks.push_back(paragraph(RichTextRun::ImageWrap::Square, RichTextAlign::Right, 0, "square right"));
        floating.blocks.push_back(paragraph(RichTextRun::ImageWrap::TopAndBottom, RichTextAlign::Left, 0, "top bottom"));
        floating.blocks.push_back(paragraph(RichTextRun::ImageWrap::BehindText, RichTextAlign::Default, 100, "behind"));
        floating.blocks.push_back(paragraph(RichTextRun::ImageWrap::InFrontOfText, RichTextAlign::Center, 0, "in front"));

        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("floating.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, floating, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            auto pictureIn = [&](const std::string& text) -> const RichTextRun* {
                const RichDocBlock* block = FindBlock(back, text);
                if (!block) return nullptr;
                for (const auto& run : block->runs) if (run.IsInlineImage()) return &run;
                return nullptr;
            };
            const RichTextRun* square = pictureIn("square right");
            CHECK_MSG(square && square->imageWrap == RichTextRun::ImageWrap::Square
                      && square->imageFloatAlign == RichTextAlign::Right, ext);
            CHECK_MSG(square && Near(square->imageOffsetYPt, 12.0f) && Near(square->imageWidthPt, 60.0f), ext);
            const RichTextRun* topBottom = pictureIn("top bottom");
            CHECK_MSG(topBottom && topBottom->imageWrap == RichTextRun::ImageWrap::TopAndBottom, ext);
            const RichTextRun* behind = pictureIn("behind");
            CHECK_MSG(behind && behind->imageWrap == RichTextRun::ImageWrap::BehindText
                      && behind->imageFloatAlign == RichTextAlign::Default && Near(behind->imageOffsetXPt, 100.0f), ext);
            const RichTextRun* front = pictureIn("in front");
            CHECK_MSG(front && front->imageWrap == RichTextRun::ImageWrap::InFrontOfText
                      && front->imageFloatAlign == RichTextAlign::Center, ext);
        }
        // A floating picture alone in its paragraph stays floating there.
        RichDocBlock promoted;
        RichTextRun lone = floating.blocks[0].runs[0];
        CHECK(!WordFormatInternal::ParagraphIsOneInlineImage({lone}, promoted));
    }

    // ===== 5g4b. An SVG picture in .docx: a PNG copy the blip names, the SVG in its extension =====
    // (The copy here is Tests/OfficeSvgPngCopyStandIn.cpp's: this test builds
    // without the image pipeline.)
    {
        UCRichDocument drawn;
        const std::string svgText =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"40\" height=\"20\"><rect width=\"40\" height=\"20\"/></svg>";
        const std::vector<uint8_t> svg(svgText.begin(), svgText.end());
        const int media = drawn.AddMedia("drawing.svg", "image/svg+xml", svg);
        RichDocBlock block;
        RichTextRun picture;
        picture.text = RichTextRun::kObjectReplacement;
        picture.mediaIndex = media;
        picture.imageWidthPt = 60.0f;
        picture.imageHeightPt = 30.0f;
        RichTextRun words;
        words.text = "an svg";
        block.runs = {picture, words};
        drawn.blocks.push_back(block);
        const std::string path = TmpPath("svg-picture.docx");
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Save(path, drawn, err), err);
        UCZipPackageReader zip;
        std::string documentXml, rels, types, svgPart, pngPart;
        CHECK(zip.Open(path) && zip.ReadEntry("word/document.xml", documentXml)
              && zip.ReadEntry("word/_rels/document.xml.rels", rels) && zip.ReadEntry("[Content_Types].xml", types));
        CHECK_MSG(documentXml.find("<a:blip r:embed=\"rIdImgPng1\"><a:extLst><a:ext uri=\"{96DAC541-7B7A-43D3-8B79-37D633B846F1}\">"
                                   "<asvg:svgBlip xmlns:asvg=\"http://schemas.microsoft.com/office/drawing/2016/SVG/main\" "
                                   "r:embed=\"rIdImg1\"/></a:ext></a:extLst></a:blip>") != std::string::npos,
                  "the blip names the PNG copy, its extension the SVG");
        CHECK(rels.find("Id=\"rIdImg1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" "
                        "Target=\"media/image1.svg\"") != std::string::npos);
        CHECK(rels.find("Id=\"rIdImgPng1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" "
                        "Target=\"media/image1.png\"") != std::string::npos);
        CHECK(zip.ReadEntry("word/media/image1.svg", svgPart) && svgPart == svgText);
        CHECK(zip.ReadEntry("word/media/image1.png", pngPart) && pngPart.compare(0, 4, "\x89PNG") == 0);
        CHECK(types.find("Extension=\"svg\" ContentType=\"image/svg+xml\"") != std::string::npos
              && types.find("Extension=\"png\" ContentType=\"image/png\"") != std::string::npos);
        // Read back: the SVG, not its copy; saved again, one copy.
        UCRichDocument back;
        CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
        CHECK_MSG(back.media.size() == 1 && back.media[0].mimeType == "image/svg+xml" && back.media[0].data == svg,
                  "read back as the SVG (" + std::to_string(back.media.size()) + " pictures)");
        // A program that kept the copy and dropped the SVG's relationship: the PNG.
        std::string dropped = rels;
        const size_t svgRel = dropped.find("<Relationship Id=\"rIdImg1\"");
        if (svgRel != std::string::npos) dropped.erase(svgRel, dropped.find("/>", svgRel) + 2 - svgRel);
        const std::string pngOnly = TmpPath("svg-picture-png-only.docx");
        {
            UCZipPackageWriter edited;
            bool copied = edited.Open(pngOnly);
            for (const std::string& name : zip.EntryNames()) {
                std::string data;
                if (name == "word/_rels/document.xml.rels") data = dropped;
                else if (!zip.ReadEntry(name, data)) copied = false;
                copied = copied && edited.AddEntry(name, data);
            }
            CHECK(copied && edited.Finalize());
        }
        UCRichDocument fallback;
        CHECK_MSG(UCWordDocumentIO::Load(pngOnly, fallback, err), err);
        CHECK_MSG(fallback.media.size() == 1 && fallback.media[0].mimeType == "image/png"
                  && std::string(fallback.media[0].data.begin(), fallback.media[0].data.end()) == pngPart,
                  "without the SVG's relationship, the PNG copy");
    }

    // ===== 5g5. Named styles survive ODT and DOCX =====
    {
        auto styled = std::make_shared<UCRichDocument>();
        styled->styles = UCRichDocument::DefaultStyles();
        RichStyle callout;
        callout.id = "Callout";
        callout.name = "Call Out";
        callout.basedOn = "Normal";
        callout.nextStyle = "Normal";
        callout.character.bold = true;
        callout.character.color = "#AA0000";
        callout.paragraph.leftIndentPt = 20.0f;
        callout.paragraph.align = RichTextAlign::Center;
        styled->styles.push_back(callout);
        RichStyle term;
        term.id = "KeyTerm";
        term.name = "Key Term";
        term.kind = RichStyle::Kind::Character;
        term.character.italic = true;
        styled->styles.push_back(term);

        RichDocBlock heading;
        heading.type = RichBlockType::Heading;
        heading.headingLevel = 2;
        heading.styleId = "Heading2";
        RichTextRun run;
        run.text = "Styled heading";
        heading.runs = {run};
        styled->blocks.push_back(heading);

        UCRichDocumentEditor editor;
        editor.SetDocument(styled);
        editor.SetCaret(RichDocPosition(0, editor.BlockTextLength(0)));
        editor.SplitBlock();
        editor.InsertText("A callout with a key term inside");
        CHECK(editor.ApplyParagraphStyle("Callout"));
        editor.SetSelection(RichDocPosition(1, 17), RichDocPosition(1, 25));
        CHECK(editor.ApplyCharacterStyle("KeyTerm"));

        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("styles.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *styled, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            const RichStyle* readCallout = back.FindStyle("Callout");
            CHECK_MSG(readCallout, ext);
            if (readCallout) {
                CHECK_MSG(readCallout->name == "Call Out" && readCallout->basedOn == "Normal"
                          && readCallout->nextStyle == "Normal", ext);
                CHECK_MSG(readCallout->character.bold.value_or(false) && readCallout->character.color.value_or("") == "#AA0000"
                          && Near(readCallout->paragraph.leftIndentPt.value_or(0), 20.0f), ext);
            }
            const RichStyle* readTerm = back.FindStyle("KeyTerm");
            CHECK_MSG(readTerm && readTerm->kind == RichStyle::Kind::Character
                      && readTerm->character.italic.value_or(false), ext);
            const RichDocBlock* paragraph = FindBlock(back, "A callout");
            CHECK_MSG(paragraph && paragraph->styleId == "Callout" && paragraph->align == RichTextAlign::Center, ext);
            bool termRun = false;
            if (paragraph) {
                for (const auto& r : paragraph->runs) {
                    if (r.text == "key term") termRun = r.characterStyleId == "KeyTerm" && r.italic && r.bold;
                }
            }
            CHECK_MSG(termRun, ext);
            const RichDocBlock* h = FindBlock(back, "Styled heading");
            CHECK_MSG(h && h->type == RichBlockType::Heading && h->headingLevel == 2 && h->styleId == "Heading2", ext);
        }
    }

    // ===== 5g6. Footnotes and endnotes survive ODT and DOCX =====
    {
        auto noted = std::make_shared<UCRichDocument>();
        RichDocBlock paragraph;
        RichTextRun run;
        run.text = "A claim that needs support.";
        paragraph.runs = {run};
        noted->blocks.push_back(paragraph);
        run.text = "Closing words.";
        paragraph.runs = {run};
        noted->blocks.push_back(paragraph);

        UCRichDocumentEditor editor;
        editor.SetDocument(noted);
        editor.SetCaret(RichDocPosition(0, 7));                 // after "A claim"
        const int footnote = editor.InsertNote(RichNote::Kind::Footnote);
        editor.SetCaret(RichDocPosition(1, editor.BlockTextLength(1)));
        const int endnote = editor.InsertNote(RichNote::Kind::Endnote);
        CHECK(footnote == 0 && endnote == 1);
        RichTextRun noteText;
        noteText.text = "See the appendix.";
        noted->notes[0].blocks[0].runs = {noteText};
        noteText.text = "Written in 2026.";
        noted->notes[1].blocks[0].runs = {noteText};
        RichDocBlock second;
        noteText.text = "A second paragraph of the note.";
        second.runs = {noteText};
        noted->notes[0].blocks.push_back(second);
        CHECK(editor.BlockText(0) == "A claim1 that needs support.");
        CHECK(editor.BlockText(1) == "Closing words.i");

        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("notes.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *noted, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            CHECK_MSG(back.notes.size() == 2, ext);
            const RichDocBlock* claim = FindBlock(back, "A claim");
            int footnoteIndex = -1, endnoteIndex = -1;
            if (claim) {
                for (const auto& r : claim->runs) if (r.IsNoteReference()) footnoteIndex = r.noteIndex;
            }
            const RichDocBlock* closing = FindBlock(back, "Closing");
            if (closing) {
                for (const auto& r : closing->runs) if (r.IsNoteReference()) endnoteIndex = r.noteIndex;
            }
            CHECK_MSG(claim && UCRichDocument::ConcatenateRunText(claim->runs) == "A claim1 that needs support.", ext);
            CHECK_MSG(footnoteIndex >= 0 && endnoteIndex >= 0 && footnoteIndex != endnoteIndex, ext);
            if (footnoteIndex >= 0 && endnoteIndex >= 0 && back.notes.size() == 2) {
                const RichNote& f = back.notes[static_cast<size_t>(footnoteIndex)];
                const RichNote& e = back.notes[static_cast<size_t>(endnoteIndex)];
                CHECK_MSG(f.kind == RichNote::Kind::Footnote && e.kind == RichNote::Kind::Endnote, ext);
                CHECK_MSG(f.blocks.size() == 2 && UCRichDocument::ConcatenateRunText(f.blocks[0].runs) == "See the appendix."
                          && UCRichDocument::ConcatenateRunText(f.blocks[1].runs) == "A second paragraph of the note.",
                          std::string(ext) + ": " + (f.blocks.empty() ? "" : UCRichDocument::ConcatenateRunText(f.blocks[0].runs)));
                CHECK_MSG(!e.blocks.empty() && UCRichDocument::ConcatenateRunText(e.blocks[0].runs) == "Written in 2026.", ext);
            }
        }
        // Markdown: footnote syntax both ways.
        const std::string md = noted->ToMarkdown();
        CHECK_MSG(md.find("A claim[^1] that") != std::string::npos && md.find("[^1]: See the appendix.") != std::string::npos, md);
        UCRichDocument fromMd = UCRichDocument::FromMarkdown(md);
        CHECK(fromMd.notes.size() == 2);
    }

    // ===== 5g7. Bookmarks, captions, cross-references and contents survive ODT and DOCX =====
    {
        auto doc = std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown(
            "# Introduction\n\nThe method.\n\n## Results\n\nSee the figure.\n"));
        UCRichDocumentEditor editor;
        editor.SetDocument(doc);
        editor.SetCaret(RichDocPosition(1, 0));
        const std::string caption = editor.InsertCaption("Figure", "The setup");
        editor.SetCaret(RichDocPosition(editor.GetBlockCount() - 1, editor.BlockTextLength(editor.GetBlockCount() - 1)));
        editor.InsertText(" ");
        CHECK(editor.InsertCrossReference(caption, RichTextRun::Field::Reference));
        editor.InsertText(" on page ");
        CHECK(editor.InsertCrossReference(caption, RichTextRun::Field::PageReference));
        editor.SetCaret(RichDocPosition(0, 0));
        CHECK(editor.InsertTableOfContents());

        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("fields.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *doc, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            int tocEntries = 0, tocLevel2 = 0;
            for (const auto& b : back.blocks) {
                if (b.tocLevel > 0) tocEntries++;
                if (b.tocLevel == 2) tocLevel2++;
            }
            CHECK_MSG(tocEntries == 2 && tocLevel2 == 1, std::string(ext) + " toc entries " + std::to_string(tocEntries));
            const RichDocBlock* captionBlock = FindBlock(back, "Figure 1");
            CHECK_MSG(captionBlock && !captionBlock->bookmarks.empty() && captionBlock->bookmarks[0] == caption, ext);
            bool sequence = false;
            if (captionBlock) {
                for (const auto& r : captionBlock->runs) {
                    sequence = sequence || (r.field == RichTextRun::Field::Sequence && r.fieldArgument == "Figure" && r.text == "1");
                }
            }
            CHECK_MSG(sequence, ext);
            const RichDocBlock* seeBlock = FindBlock(back, "See the figure.");
            bool reference = false, pageReference = false;
            if (seeBlock) {
                for (const auto& r : seeBlock->runs) {
                    reference = reference || (r.field == RichTextRun::Field::Reference && r.fieldArgument == caption
                                              && r.text == "Figure 1");
                    pageReference = pageReference || (r.field == RichTextRun::Field::PageReference && r.fieldArgument == caption);
                }
            }
            CHECK_MSG(reference && pageReference, ext);
            // The contents' page numbers still point at the headings.
            bool entryPoints = false;
            for (const auto& b : back.blocks) {
                if (b.tocLevel != 1 || b.runs.empty()) continue;
                const RichTextRun& number = b.runs.back();
                const int target = back.FindBookmark(number.fieldArgument);
                entryPoints = number.field == RichTextRun::Field::PageReference && target >= 0
                              && back.blocks[static_cast<size_t>(target)].type == RichBlockType::Heading;
            }
            CHECK_MSG(entryPoints, ext);
        }
    }

    // ===== 5g8. Comments survive ODT and DOCX =====
    {
        auto doc = std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown(
            "First paragraph with a remark.\n\nSecond paragraph goes on.\n\nThird one.\n"));
        UCRichDocumentEditor editor;
        editor.SetDocument(doc);
        editor.SetSelection(RichDocPosition(0, 6), RichDocPosition(0, 15));
        editor.AddComment("Say more.\nWith two lines.", "Ada Lovelace", "2026-09-29T10:00:00Z");
        // One crossing a paragraph break.
        editor.SetSelection(RichDocPosition(0, 23), RichDocPosition(1, 6));
        const int crossing = editor.AddComment("Across paragraphs", "Grace Hopper");
        editor.SetCommentResolved(crossing, true);
        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("comments.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *doc, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            const std::vector<int> active = back.ActiveComments();
            CHECK_MSG(active.size() == 2, std::string(ext) + " " + std::to_string(active.size()));
            if (active.size() != 2) continue;
            UCRichDocumentEditor reader;
            reader.SetDocument(std::make_shared<UCRichDocument>(back));
            RichDocRange range;
            const RichComment& a = back.comments[static_cast<size_t>(active[0])];
            CHECK_MSG(a.author == "Ada Lovelace" && a.text == "Say more.\nWith two lines." && a.date == "2026-09-29T10:00:00Z", ext);
            CHECK_MSG(reader.CommentRange(active[0], range) && range.start == RichDocPosition(0, 6)
                      && range.end == RichDocPosition(0, 15), ext);
            const RichComment& b = back.comments[static_cast<size_t>(active[1])];
            CHECK_MSG(b.author == "Grace Hopper" && b.text == "Across paragraphs", ext);
            CHECK_MSG(reader.CommentRange(active[1], range) && range.start == RichDocPosition(0, 23)
                      && range.end == RichDocPosition(1, 6), ext);
            if (std::string(ext) == "odt") CHECK_MSG(b.resolved, ext);
        }
    }

    // ===== 5g9. Tracked changes survive ODT and DOCX =====
    {
        auto doc = std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown("The quick brown fox.\n"));
        UCRichDocumentEditor editor;
        editor.SetDocument(doc);
        editor.SetRevisionAuthor("Ada Lovelace", "2026-09-29T10:00:00Z");
        editor.SetTrackChanges(true);
        editor.SetCaret(RichDocPosition(0, 4));
        editor.InsertText("very ");
        editor.SetSelection(RichDocPosition(0, 15), RichDocPosition(0, 21));
        editor.DeleteSelection();
        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("changes.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *doc, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            const RichDocBlock* block = FindBlock(back, "The ");
            bool inserted = false, deleted = false;
            std::string all;
            if (block) {
                for (const auto& r : block->runs) {
                    all += r.text;
                    const RichRevision* rev = r.revision >= 0 && r.revision < static_cast<int>(back.revisions.size())
                                            ? &back.revisions[static_cast<size_t>(r.revision)] : nullptr;
                    const bool byAda = rev && rev->author == "Ada Lovelace" && rev->date == "2026-09-29T10:00:00Z";
                    inserted = inserted || (r.text == "very " && r.change == RichTextRun::Change::Inserted && byAda);
                    deleted = deleted || (r.text == "brown " && r.IsDeleted() && byAda);
                }
            }
            CHECK_MSG(all == "The very quick brown fox.", std::string(ext) + ": " + all);
            CHECK_MSG(inserted && deleted, ext);
            CHECK_MSG(back.ToPlainText().find("The very quick fox.") != std::string::npos, ext);
        }
    }

    // ===== 5g10. Sections and columns survive ODT and DOCX =====
    {
        auto doc = std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown(
            "Intro across the page.\n\nColumn text one.\n\nColumn text two.\n\nBack to one column.\n"));
        doc->blocks[1].sectionStart = true;
        doc->blocks[1].section.columns = 2;
        doc->blocks[1].section.columnGapPt = 18.0f;
        doc->blocks[3].sectionStart = true;
        doc->blocks[3].section.columns = 1;
        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("sections.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *doc, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            int columnBlock = -1, afterBlock = -1, introBlock = -1;
            for (size_t i = 0; i < back.blocks.size(); i++) {
                const std::string text = UCRichDocument::ConcatenateRunText(back.blocks[i].runs);
                if (text == "Column text one.") columnBlock = static_cast<int>(i);
                if (text == "Back to one column.") afterBlock = static_cast<int>(i);
                if (text == "Intro across the page.") introBlock = static_cast<int>(i);
            }
            CHECK_MSG(columnBlock >= 0 && afterBlock >= 0 && introBlock >= 0, ext);
            if (columnBlock < 0 || afterBlock < 0 || introBlock < 0) continue;
            CHECK_MSG(back.SectionFor(introBlock).columns == 1, ext);
            CHECK_MSG(back.SectionFor(columnBlock).columns == 2 && Near(back.SectionFor(columnBlock).columnGapPt, 18.0f),
                      std::string(ext) + " columns " + std::to_string(back.SectionFor(columnBlock).columns));
            CHECK_MSG(back.SectionFor(columnBlock + 1).columns == 2, ext);
            CHECK_MSG(back.SectionFor(afterBlock).columns == 1, ext);
        }
    }

    // ===== 5g11. Right-to-left paragraphs survive ODT and DOCX =====
    {
        auto doc = std::make_shared<UCRichDocument>(UCRichDocument::FromMarkdown("Mixed paragraph.\n\nPlain.\n"));
        doc->blocks[0].rightToLeft = true;
        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("rtl.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *doc, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            const RichDocBlock* mixed = FindBlock(back, "Mixed");
            const RichDocBlock* plain = FindBlock(back, "Plain");
            CHECK_MSG(mixed && mixed->rightToLeft && plain && !plain->rightToLeft, ext);
        }
        CHECK(doc->ToHTML().find("<p dir=\"rtl\">Mixed") != std::string::npos);
        CHECK(UCRichDocument::FromHTML(doc->ToHTML()).blocks[0].rightToLeft);
    }

    // ===== 5g12. A code block's leading empty line survives ODT and DOCX =====
    {
        UCRichDocument doc = UCRichDocument::FromMarkdown("```\n\nint a;\nreturn a;\n```\n");
        CHECK(!doc.blocks.empty() && doc.blocks[0].type == RichBlockType::CodeBlock);
        CHECK(!doc.blocks.empty() && UCRichDocument::ConcatenateRunText(doc.blocks[0].runs) == "\nint a;\nreturn a;");
        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("leading-blank.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, doc, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            const RichDocBlock* code = FindBlock(back, "int a;");
            CHECK_MSG(code && UCRichDocument::ConcatenateRunText(code->runs) == "\nint a;\nreturn a;",
                      std::string(ext) + ": " + (code ? UCRichDocument::ConcatenateRunText(code->runs) : "<missing>"));
        }
    }

    // ===== 5h. List labels: formats, templates, editing =====
    {
        CHECK(FormatListNumber(4, RichNumberFormat::LowerRoman) == "iv");
        CHECK(FormatListNumber(1994, RichNumberFormat::UpperRoman) == "MCMXCIV");
        CHECK(FormatListNumber(28, RichNumberFormat::LowerLetter) == "bb");
        CHECK(FormatListNumber(3, RichNumberFormat::UpperLetter) == "C");
        CHECK(FormatListNumber(7, RichNumberFormat::DecimalZero) == "07");
        CHECK(FormatListNumber(12, RichNumberFormat::DecimalZero) == "12");
        CHECK(FormatListNumber(5, RichNumberFormat::NoNumber).empty());

        auto item = [](int level, RichNumberFormat format, const std::string& templ) {
            RichDocBlock b;
            b.type = RichBlockType::ListItem;
            b.orderedList = true;
            b.listLevel = level;
            b.numberFormat = format;
            b.numberTemplate = templ;
            RichTextRun run;
            run.text = "x";
            b.runs.push_back(run);
            return b;
        };
        auto listDoc = std::make_shared<UCRichDocument>();
        listDoc->blocks = {item(0, RichNumberFormat::UpperRoman, "%1."),
                           item(1, RichNumberFormat::LowerLetter, "%1.%2)"),
                           item(1, RichNumberFormat::LowerLetter, "%1.%2)"),
                           item(0, RichNumberFormat::UpperRoman, "%1.")};
        CHECK(RichDocListLabel(listDoc->blocks, 0) == "I.");
        CHECK(RichDocListLabel(listDoc->blocks, 2) == "I.b)");
        CHECK(RichDocListLabel(listDoc->blocks, 3) == "II.");
        CHECK(RichDocListLabel(listDoc->blocks, 1).find("a)") != std::string::npos);

        // Enter continues the label format; indenting takes the new level's.
        UCRichDocumentEditor editor;
        editor.SetDocument(listDoc);
        editor.SetCaret(RichDocPosition(3, 1));
        editor.SplitBlock();
        CHECK(listDoc->blocks.size() == 5 && listDoc->blocks[4].numberFormat == RichNumberFormat::UpperRoman
              && listDoc->blocks[4].numberTemplate == "%1.");
        editor.SetCaret(RichDocPosition(4, 0));
        editor.IndentList();
        CHECK(listDoc->blocks[4].listLevel == 1 && listDoc->blocks[4].numberFormat == RichNumberFormat::LowerLetter
              && listDoc->blocks[4].numberTemplate == "%1.%2)");
        CHECK(RichDocListLabel(listDoc->blocks, 4) == "II.a)");
    }

    // ===== 5d. List numbering: per list and level =====
    {
        RichListNumbering numbering;
        CHECK(numbering.Next("a", 0) == 1);
        CHECK(numbering.Next("a", 0) == 2);
        CHECK(numbering.Next("a", 1) == 1);
        CHECK(numbering.Next("a", 1) == 2);
        CHECK(numbering.Next("b", 0, 7) == 7);     // another list, its own start
        CHECK(numbering.Next("a", 0) == 3);         // "a" ran on past "b"
        CHECK(numbering.Next("a", 1) == 1);         // a sublist restarts under a new parent
        numbering.Restart("a", 0, 10);
        CHECK(numbering.Next("a", 0) == 10);

        // Apply stores a number only where the renderer's count differs.
        std::vector<RichDocBlock> blocks(3);
        for (auto& b : blocks) { b.type = RichBlockType::ListItem; b.orderedList = true; }
        blocks[1].type = RichBlockType::Paragraph;
        blocks[1].orderedList = false;
        RichListNumbering::Apply(blocks, 0, 1);
        RichListNumbering::Apply(blocks, 2, 2);
        CHECK(blocks[0].listStartNumber == 0);
        CHECK(blocks[2].listStartNumber == 2);
        CHECK(RichDocOrderedItemNumber(blocks, 2) == 2);
        UCRichDocument numbered;
        numbered.blocks = blocks;
        CHECK(numbered.ToMarkdown().find("2. ") != std::string::npos);
    }

    // ===== 6. Markdown emission and re-parse =====
    {
        RichDocumentMarkdownOptions opts;
        opts.imageDirectory = TmpPath("mdmedia");
        std::string md = doc.ToMarkdown(opts);
        CHECK(md.find("# Title Heading") != std::string::npos);
        CHECK(md.find("**bold**") != std::string::npos);
        CHECK(md.find("*italic*") != std::string::npos);
        CHECK(md.find("~~strike~~") != std::string::npos);
        CHECK(md.find("`code`") != std::string::npos);
        CHECK(md.find("[link](https://example.com/page)") != std::string::npos);
        CHECK(md.find("| alpha | 1 |") != std::string::npos);
        CHECK(md.find("```cpp") != std::string::npos);
        CHECK(md.find("![") != std::string::npos);

        UCRichDocument reparsed = UCRichDocument::FromMarkdown(md);
        CheckModelShape(reparsed, "markdown-reemit");
    }

    // ===== 7. HTML output =====
    {
        std::string html = doc.ToHTML();
        CHECK(html.find("<h1>") != std::string::npos);
        CHECK(html.find("<table") != std::string::npos);
        CHECK(html.find("data:image/png;base64,") != std::string::npos);
        CHECK(html.find("<ol>") != std::string::npos);
        CHECK(html.find("<ul>") != std::string::npos);
        CHECK(html.find("<blockquote>") != std::string::npos);
    }

    // ===== 8. ODF package invariants (mimetype first + stored) =====
    {
        std::ifstream odt(TmpPath("sample.odt"), std::ios::binary);
        char header[64] = {};
        odt.read(header, sizeof(header));
        // Local file header: name length at offset 26, name at offset 30.
        CHECK(std::string(header + 30, 8) == "mimetype");
        // Compression method (offset 8) must be 0 (stored).
        CHECK(header[8] == 0 && header[9] == 0);
    }

    // ===== 9. Embedded math import (OMML in DOCX, MathML in ODT) =====
    {
        // Minimal DOCX whose single paragraph is an OMML fraction b/2a.
        std::string documentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
            "xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\">"
            "<w:body><w:p><w:r><w:t xml:space=\"preserve\">value: </w:t></w:r>"
            "<m:oMath><m:f><m:num><m:r><m:t>b</m:t></m:r></m:num>"
            "<m:den><m:r><m:t>2a</m:t></m:r></m:den></m:f></m:oMath>"
            "</w:p></w:body></w:document>";
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("math.docx")));
            zip.AddEntry("[Content_Types].xml",
                std::string("<?xml version=\"1.0\"?>"
                "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
                "</Types>"));
            zip.AddEntry("_rels/.rels",
                std::string("<?xml version=\"1.0\"?>"
                "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
                "</Relationships>"));
            zip.AddEntry("word/document.xml", documentXml);
            CHECK(zip.Finalize());
        }
        UCRichDocument mathDoc;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("math.docx"), mathDoc, err), err);
        std::string plain = mathDoc.ToPlainText();
        CHECK_MSG(plain.find("$\\frac{b}{2a}$") != std::string::npos, plain);
        // The Markdown serializer keeps the equation verbatim (no backslash
        // escaping inside $...$) so the Markdown pipeline can typeset it.
        std::string mathMd = mathDoc.ToMarkdown();
        CHECK_MSG(mathMd.find("$\\frac{b}{2a}$") != std::string::npos, mathMd);

        // Minimal ODT with an embedded MathML formula object (x^2).
        std::string contentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-content "
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" "
            "xmlns:xlink=\"http://www.w3.org/1999/xlink\" office:version=\"1.2\">"
            "<office:body><office:text>"
            "<text:p>square: <draw:frame><draw:object xlink:href=\"./Object 1\"/></draw:frame></text:p>"
            "</office:text></office:body></office:document-content>";
        std::string mathMl =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<math:math xmlns:math=\"http://www.w3.org/1998/Math/MathML\">"
            "<math:semantics><math:msup><math:mi>x</math:mi><math:mn>2</math:mn></math:msup>"
            "</math:semantics></math:math>";
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("math.odt")));
            zip.AddEntry("mimetype", std::string("application/vnd.oasis.opendocument.text"), false);
            zip.AddEntry("content.xml", contentXml);
            zip.AddEntry("Object 1/content.xml", mathMl);
            zip.AddEntry("META-INF/manifest.xml",
                std::string("<?xml version=\"1.0\"?>"
                "<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">"
                "<manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.text\"/>"
                "<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/>"
                "</manifest:manifest>"));
            CHECK(zip.Finalize());
        }
        UCRichDocument odtMathDoc;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("math.odt"), odtMathDoc, err), err);
        plain = odtMathDoc.ToPlainText();
        CHECK_MSG(plain.find("$x^{2}$") != std::string::npos, plain);
    }

    // ===== 10. ODT letterhead features: text-box frames, master-page =====
    // header/footer, hidden sections, "./"-prefixed picture hrefs.
    {
        std::string contentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-content "
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
            "xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
            "xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" "
            "xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" "
            "xmlns:xlink=\"http://www.w3.org/1999/xlink\" office:version=\"1.2\">"
            "<office:body><office:text>"
            // Paragraph-anchored frame with a text box (the letterhead sender
            // block) — its paragraphs must appear as separate blocks.
            "<text:p>"
            "<draw:frame draw:name=\"SenderBox\" text:anchor-type=\"paragraph\">"
            "<draw:text-box>"
            "<text:p>Example GmbH</text:p>"
            "<text:p>Sample Street 1</text:p>"
            "<text:p>phone +49 123 456</text:p>"
            "</draw:text-box></draw:frame>"
            "Dear applicant,</text:p>"
            // Page-anchored frame directly in the text flow with a picture
            // whose href carries the "./" prefix.
            "<draw:frame draw:name=\"Signature\" svg:width=\"96pt\" svg:height=\"48pt\">"
            "<draw:image xlink:href=\"./Pictures/sig.png\" xlink:type=\"simple\"/>"
            "</draw:frame>"
            "<text:p>body paragraph</text:p>"
            // A switched-off section must not render.
            "<text:section text:name=\"Hidden\" text:display=\"none\">"
            "<text:p>Payment and Order Details</text:p>"
            "</text:section>"
            "</office:text></office:body></office:document-content>";
        std::string stylesXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-styles "
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
            "xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
            "office:version=\"1.2\">"
            "<office:master-styles><style:master-page style:name=\"Standard\">"
            "<style:header><text:p>Example GmbH - Sample Street 1</text:p></style:header>"
            "<style:footer><table:table table:name=\"FooterTable\">"
            "<table:table-row>"
            "<table:table-cell><text:p>Bank Ltd</text:p><text:p>Konto: 12345</text:p></table:table-cell>"
            "<table:table-cell><text:p>Register B 7741</text:p></table:table-cell>"
            "</table:table-row>"
            "</table:table></style:footer>"
            "</style:master-page></office:master-styles>"
            "</office:document-styles>";
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("letter.odt")));
            zip.AddEntry("mimetype", std::string("application/vnd.oasis.opendocument.text"), false);
            zip.AddEntry("content.xml", contentXml);
            zip.AddEntry("styles.xml", stylesXml);
            zip.AddEntry("Pictures/sig.png", kTinyPng, sizeof(kTinyPng));
            CHECK(zip.Finalize());
        }
        UCRichDocument letter;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("letter.odt"), letter, err), err);
        std::string plain = letter.ToPlainText();

        // Text-box (sender block) content survives as separate lines.
        CHECK_MSG(plain.find("Example GmbH") != std::string::npos, plain);
        CHECK_MSG(plain.find("Sample Street 1") != std::string::npos, plain);
        CHECK_MSG(plain.find("phone +49 123 456") != std::string::npos, plain);
        CHECK(plain.find("Dear applicant,") != std::string::npos);

        // The master page's header and footer are the page's, not the body's:
        // a paged view draws them on every page, text output writes them
        // before and after the body.
        const RichPageFurniture& furniture = letter.FurnitureForPage(0);
        CHECK(furniture.header.size() == 1 && furniture.footer.size() == 1);
        if (!furniture.header.empty() && !furniture.footer.empty()) {
            CHECK(UCRichDocument::ConcatenateRunText(furniture.header.front().runs)
                  == "Example GmbH - Sample Street 1");
            CHECK(furniture.footer.back().type == RichBlockType::Table);
        }
        CHECK_MSG(plain.find("Bank Ltd\nKonto: 12345\tRegister B 7741") != std::string::npos, plain);
        size_t headerPos = plain.find("Example GmbH - Sample Street 1");
        size_t bodyPos = plain.find("Dear applicant,");
        size_t footerPos = plain.find("Bank Ltd");
        CHECK(headerPos != std::string::npos && bodyPos != std::string::npos
              && footerPos != std::string::npos && headerPos < bodyPos && bodyPos < footerPos);

        // Hidden section content must not render.
        CHECK_MSG(plain.find("Payment and Order Details") == std::string::npos, plain);

        // "./"-prefixed picture href loads; the page-anchored frame emits an image block.
        CHECK(letter.media.size() == 1);
        bool sawSignature = false;
        for (const auto& b : letter.blocks) {
            if (b.type == RichBlockType::Image && b.imageAltText == "Signature") sawSignature = true;
        }
        CHECK(sawSignature);
    }

    // ===== 11. Letterhead: applied first-page master, pinned by a table =====
    // Mirrors the real "IK Softwareportal" letterhead. The letterhead chrome
    // (logo, sender, four-line contact block) sits in PAGE-ANCHORED FRAMES in
    // the body, not in any header. Page 1 draws from the "First Page" master,
    // pinned by the leading layout TABLE's style (table:style-name), and that
    // master carries only the bank-details footer. The unrelated "Standard"
    // continuation master (written first) owns a "Seite N / 1" page-number
    // header that only ever shows on page 2+, so it must NOT be rendered for a
    // one-page letter.
    {
        std::string contentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-content "
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
            "xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
            "xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" "
            "xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" "
            "xmlns:xlink=\"http://www.w3.org/1999/xlink\" office:version=\"1.2\">"
            "<office:automatic-styles>"
            // A TABLE style pins the first-page master (as the real file does).
            "<style:style style:name=\"TB\" style:family=\"table\" "
            "style:master-page-name=\"First_20_Page\"/>"
            "</office:automatic-styles>"
            "<office:body><office:text>"
            // Leading non-flow nodes: page-anchored logo and contact frames.
            "<draw:frame draw:name=\"Logo\" text:anchor-type=\"page\" "
            "svg:width=\"72pt\" svg:height=\"48pt\">"
            "<draw:image xlink:href=\"Pictures/logo.png\"/></draw:frame>"
            "<draw:frame draw:name=\"Contacts\" text:anchor-type=\"page\">"
            "<draw:text-box>"
            "<text:p>phone +49 (0) 2761 82 81 69</text:p>"
            "<text:p>fax +49 (0) 911 308 44 77 844</text:p>"
            "<text:p>mobile +49 (0) 170 754 22 91</text:p>"
            "<text:p>info@interkontakt.net</text:p>"
            "</draw:text-box></draw:frame>"
            // First FLOW block is the reference table, which pins First Page.
            "<table:table table:name=\"Ref\" table:style-name=\"TB\">"
            "<table:table-row>"
            "<table:table-cell><text:p>Datum</text:p></table:table-cell>"
            "<table:table-cell><text:p>9.2.2021</text:p></table:table-cell>"
            "</table:table-row></table:table>"
            "<text:p>Business Bonus Payment</text:p>"
            "<text:p>The company pays a bonus every month.</text:p>"
            "</office:text></office:body></office:document-content>";
        std::string stylesXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-styles "
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
            "xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
            "office:version=\"1.2\">"
            "<office:master-styles>"
            // Continuation master (written first): page-number header only.
            "<style:master-page style:name=\"Standard\">"
            "<style:header>"
            "<text:p>Seite <text:page-number text:select-page=\"current\"/> / "
            "<text:page-count>1</text:page-count></text:p>"
            "</style:header></style:master-page>"
            // First-page master: bank-details footer only, no header.
            "<style:master-page style:name=\"First_20_Page\">"
            "<style:footer><table:table table:name=\"F\">"
            "<table:table-row>"
            "<table:table-cell><text:p>Deutsche Bank 24</text:p></table:table-cell>"
            "<table:table-cell><text:p>Handelsregister B 126110</text:p></table:table-cell>"
            "<table:table-cell><text:p>Finanzamt</text:p></table:table-cell>"
            "</table:table-row></table:table></style:footer>"
            "</style:master-page>"
            "</office:master-styles></office:document-styles>";
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("letterhead.odt")));
            zip.AddEntry("mimetype", std::string("application/vnd.oasis.opendocument.text"), false);
            zip.AddEntry("content.xml", contentXml);
            zip.AddEntry("styles.xml", stylesXml);
            zip.AddEntry("Pictures/logo.png", kTinyPng, sizeof(kTinyPng));
            CHECK(zip.Finalize());
        }
        UCRichDocument letter;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("letterhead.odt"), letter, err), err);
        std::string plain = letter.ToPlainText();

        // Logo and contact block come from the body's page-anchored frames:
        // floating on the page, carried by the first paragraph after them.
        CHECK_MSG(letter.media.size() == 1, "logo image loaded");
        bool sawLogo = false;
        for (const auto& b : letter.blocks) {
            for (const auto& run : b.runs) {
                if (run.IsFloatingImage() && run.floatVerticalFrom == RichTextRun::FloatOrigin::Page) sawLogo = true;
            }
        }
        CHECK_MSG(sawLogo, "logo floats on the page");
        CHECK_MSG(plain.find("+49 (0) 2761 82 81 69") != std::string::npos, plain);
        CHECK_MSG(plain.find("+49 (0) 911 308 44 77 844") != std::string::npos, plain);
        CHECK_MSG(plain.find("+49 (0) 170 754 22 91") != std::string::npos, plain);
        CHECK_MSG(plain.find("info@interkontakt.net") != std::string::npos, plain);

        // The First-Page master's footer is rendered even though the header is
        // on the (different) Standard master.
        CHECK_MSG(plain.find("Deutsche Bank 24") != std::string::npos, plain);
        CHECK_MSG(plain.find("Handelsregister B 126110") != std::string::npos, plain);
        CHECK_MSG(plain.find("Finanzamt") != std::string::npos, plain);
        CHECK_MSG(plain.find("Business Bonus Payment") != std::string::npos, plain);

        // The Standard continuation master's page-number header must NOT leak
        // in — it never displays on a one-page letter (matches OpenOffice).
        CHECK_MSG(plain.find("Seite") == std::string::npos, plain);

        // Ordering: contacts (body) before body text, footer after it.
        size_t contactPos = plain.find("+49 (0) 2761 82 81 69");
        size_t bodyPos = plain.find("Business Bonus Payment");
        size_t footerPos = plain.find("Deutsche Bank 24");
        CHECK(contactPos < bodyPos && bodyPos < footerPos);
    }

    // ===== 11b. Header page furniture: page-number field + empty layout table =====
    // When a header IS displayed (default "Standard" master, no pin), a
    // text:page-number field must render as page 1 (not an empty gap), and a
    // text-free layout table must not inject a stray cell separator.
    {
        std::string contentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-content "
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "office:version=\"1.2\">"
            "<office:body><office:text>"
            "<text:p>body</text:p>"
            "</office:text></office:body></office:document-content>";
        std::string stylesXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-styles "
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
            "xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
            "office:version=\"1.2\">"
            "<office:master-styles><style:master-page style:name=\"Standard\">"
            "<style:header>"
            "<table:table table:name=\"Layout\">"
            "<table:table-row><table:table-cell><text:p/></table:table-cell>"
            "<table:table-cell><text:p/></table:table-cell></table:table-row></table:table>"
            "<text:p>Seite <text:page-number text:select-page=\"current\"/> / "
            "<text:page-count>1</text:page-count></text:p>"
            "</style:header></style:master-page></office:master-styles>"
            "</office:document-styles>";
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("furniture.odt")));
            zip.AddEntry("mimetype", std::string("application/vnd.oasis.opendocument.text"), false);
            zip.AddEntry("content.xml", contentXml);
            zip.AddEntry("styles.xml", stylesXml);
            CHECK(zip.Finalize());
        }
        UCRichDocument doc3;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("furniture.odt"), doc3, err), err);
        std::string plain = doc3.ToPlainText();
        CHECK_MSG(plain.find("Seite 1 / 1") != std::string::npos, plain);
        // No table block precedes the page-number line (empty table skipped).
        CHECK(!doc3.blocks.empty());
        CHECK_MSG(doc3.blocks.front().type != RichBlockType::Table, "empty layout table skipped");
    }

    // ===== 11c. Page breaks apply only to the main text flow =====
    // A paragraph carrying fo:break-before="page" inside a positioned text box
    // (a letterhead contact line) must NOT start a new page, while the same
    // property on a main-flow paragraph must. Otherwise the letterhead's
    // contact block is split by a stray page break / thematic rule.
    {
        std::string contentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-content "
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
            "xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" "
            "office:version=\"1.2\">"
            "<office:automatic-styles>"
            "<style:style style:name=\"PB\" style:family=\"paragraph\">"
            "<style:paragraph-properties fo:break-before=\"page\"/></style:style>"
            "</office:automatic-styles>"
            "<office:body><office:text>"
            "<text:p><draw:frame draw:name=\"C\" text:anchor-type=\"paragraph\">"
            "<draw:text-box>"
            "<text:p>contact line one</text:p>"
            "<text:p text:style-name=\"PB\">contact line two</text:p>"
            "</draw:text-box></draw:frame>anchor</text:p>"
            "<text:p text:style-name=\"PB\">after real break</text:p>"
            "</office:text></office:body></office:document-content>";
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("pgbreak.odt")));
            zip.AddEntry("mimetype", std::string("application/vnd.oasis.opendocument.text"), false);
            zip.AddEntry("content.xml", contentXml);
            CHECK(zip.Finalize());
        }
        UCRichDocument doc4;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("pgbreak.odt"), doc4, err), err);
        int breaks = 0;
        for (const auto& b : doc4.blocks) {
            if (b.type == RichBlockType::PageBreak) ++breaks;
        }
        // Exactly one page break, from the main-flow "after real break"
        // paragraph — none from the text-box contact line, which is in the
        // anchor's text frame without one.
        CHECK_MSG(breaks == 1, std::to_string(breaks));
        bool contactInFrame = false, breakInFrame = false;
        for (const RichTextFrame& frame : doc4.frames) {
            for (const auto& b : frame.blocks) {
                if (b.type == RichBlockType::PageBreak) breakInFrame = true;
                if (UCRichDocument::ConcatenateRunText(b.runs) == "contact line two") contactInFrame = true;
            }
        }
        CHECK_MSG(contactInFrame && !breakInFrame, "no page break splits the contact block");
    }

    // ===== 11d. A table of contents shows the text it was built into =====
    {
        std::string contentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-content "
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "office:version=\"1.2\">"
            "<office:body><office:text>"
            "<text:table-of-content text:name=\"TOC\">"
            "<text:table-of-content-source><text:index-title-template>Contents"
            "</text:index-title-template></text:table-of-content-source>"
            "<text:index-body>"
            "<text:index-title><text:p>Contents</text:p></text:index-title>"
            "<text:p>Introduction\t1</text:p><text:p>Results\t4</text:p>"
            "</text:index-body></text:table-of-content>"
            "<text:h text:outline-level=\"1\">Introduction</text:h>"
            "</office:text></office:body></office:document-content>";
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("toc.odt")));
            zip.AddEntry("mimetype", std::string("application/vnd.oasis.opendocument.text"), false);
            zip.AddEntry("content.xml", contentXml);
            CHECK(zip.Finalize());
        }
        UCRichDocument tocDoc;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("toc.odt"), tocDoc, err), err);
        const std::string plain = tocDoc.ToPlainText();
        CHECK_MSG(plain.find("Contents") != std::string::npos, plain);
        CHECK_MSG(plain.find("Results") != std::string::npos, plain);
        // The source template is not content.
        CHECK_MSG(plain.find("Contents") == plain.rfind("Contents"), plain);
    }

    // ===== 12. Table cells preserve non-paragraph block content =====
    // A cell can hold headings, lists and nested tables, not just text:p. All
    // of it must survive into the flattened cell text.
    {
        std::string contentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-content "
            "xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" "
            "xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
            "office:version=\"1.2\">"
            "<office:body><office:text>"
            "<table:table table:name=\"T\">"
            "<table:table-row>"
            "<table:table-cell>"
            "<text:h text:outline-level=\"3\">Cell Heading</text:h>"
            "<text:list><text:list-item><text:p>bullet one</text:p></text:list-item>"
            "<text:list-item><text:p>bullet two</text:p></text:list-item></text:list>"
            "</table:table-cell>"
            "<table:table-cell><text:p>plain cell</text:p></table:table-cell>"
            "</table:table-row></table:table>"
            "</office:text></office:body></office:document-content>";
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("cellcontent.odt")));
            zip.AddEntry("mimetype", std::string("application/vnd.oasis.opendocument.text"), false);
            zip.AddEntry("content.xml", contentXml);
            CHECK(zip.Finalize());
        }
        UCRichDocument doc2;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("cellcontent.odt"), doc2, err), err);
        CHECK(!doc2.blocks.empty());
        bool foundTable = false;
        for (const auto& b : doc2.blocks) {
            if (b.type != RichBlockType::Table || b.tableRows.empty()) continue;
            foundTable = true;
            const auto& cell0 = b.tableRows[0].cells[0];
            std::string cellText = UCRichDocument::ConcatenateRunText(cell0.runs);
            CHECK_MSG(cellText.find("Cell Heading") != std::string::npos, cellText);
            CHECK_MSG(cellText.find("bullet one") != std::string::npos, cellText);
            CHECK_MSG(cellText.find("bullet two") != std::string::npos, cellText);
        }
        CHECK(foundTable);
    }

    // ===== EDIT THEN SAVE =====
    // The seam an application sits on (UltraTexter opens .odt/.docx in
    // UltraCanvasRichTextEdit and saves the same document back): a document
    // that has been edited through UCRichDocumentEditor must still write out
    // with the formatting the reader recovered, plus the edit.
    {
        std::cout << "\n--- Edit then save ---\n";

        auto document = std::make_shared<UCRichDocument>(BuildSampleDocument());
        const size_t blocksBefore = document->blocks.size();
        const size_t mediaBefore = document->media.size();

        UCRichDocumentEditor editor;
        editor.SetDocument(document);

        // Type into the first paragraph and bold what was typed, the way a
        // user would through the element.
        int paragraph = -1;
        for (int i = 0; i < editor.GetBlockCount(); i++) {
            if (editor.GetBlock(i).type == RichBlockType::Paragraph
                && editor.BlockTextLength(i) > 0) {
                paragraph = i;
                break;
            }
        }
        CHECK(paragraph >= 0);
        editor.SetCaret({paragraph, 0});
        editor.InsertText("EDITED ");
        editor.SetSelection({paragraph, 0}, {paragraph, 6});
        editor.ToggleBold();
        editor.SetFontFamily("Georgia");
        editor.SetFontSize(14.0f);
        editor.SetTextColor("#CC0000");

        CHECK(editor.GetDocument() == document);
        CHECK(editor.GetBlockCount() == static_cast<int>(blocksBefore));
        CHECK_MSG(document->media.size() == mediaBefore, "editing must not touch the media store");

        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("edited.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *document, err), err);

            UCRichDocument reloaded;
            CHECK_MSG(UCWordDocumentIO::Load(path, reloaded, err), err);

            // The edit survived...
            const std::string plain = reloaded.ToPlainText();
            CHECK_MSG(plain.find("EDITED ") != std::string::npos, ext);

            // ...as a bold 14 pt Georgia run in red, not as plain text.
            bool styled = false;
            for (const auto& b : reloaded.blocks) {
                for (const auto& r : b.runs) {
                    if (r.text.find("EDITED") == std::string::npos) continue;
                    if (r.bold && r.fontFamily == "Georgia"
                        && r.fontSizePt > 13.0f && r.fontSizePt < 15.0f) {
                        styled = true;
                    }
                }
            }
            CHECK_MSG(styled, ext);

            // ...and everything the reader had recovered is still there.
            CheckModelShape(reloaded, ext);
        }

        // Undo puts the document back where it started, media included.
        while (editor.CanUndo()) editor.Undo();
        CHECK(editor.GetBlockCount() == static_cast<int>(blocksBefore));
        CHECK(document->media.size() == mediaBefore);
        CHECK(document->ToPlainText().find("EDITED") == std::string::npos);
    }

    // ===== MERGED CELLS SURVIVE A ROUND TRIP =====
    // A table whose cells span columns and rows must come back spanning them.
    // Spans are structure, not decoration: losing one silently re-flows the
    // whole table, and the reader already recovers them.
    {
        std::cout << "\n--- Merged cells ---\n";

        auto makeCell = [](const std::string& text, int cols, int rows) {
            RichTableCell cell;
            RichTextRun run;
            run.text = text;
            cell.runs.push_back(run);
            cell.columnSpan = cols;
            cell.rowSpan = rows;
            return cell;
        };

        UCRichDocument doc;
        RichDocBlock table;
        table.type = RichBlockType::Table;
        {
            RichTableRow row;                       // one cell across both columns
            row.cells.push_back(makeCell("banner", 2, 1));
            table.tableRows.push_back(row);
        }
        {
            RichTableRow row;                       // left cell down both rows
            row.cells.push_back(makeCell("tall", 1, 2));
            row.cells.push_back(makeCell("right-top", 1, 1));
            table.tableRows.push_back(row);
        }
        {
            RichTableRow row;
            row.cells.push_back(makeCell("right-bottom", 1, 1));
            table.tableRows.push_back(row);
        }
        doc.blocks.push_back(table);

        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("spans.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, doc, err), err);

            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);

            const RichDocBlock* reloaded = nullptr;
            for (const auto& b : back.blocks) {
                if (b.type == RichBlockType::Table) { reloaded = &b; break; }
            }
            CHECK_MSG(reloaded != nullptr, ext);
            if (!reloaded) continue;

            int maxColumnSpan = 0;
            int maxRowSpan = 0;
            for (const auto& row : reloaded->tableRows) {
                for (const auto& cell : row.cells) {
                    maxColumnSpan = std::max(maxColumnSpan, cell.columnSpan);
                    maxRowSpan = std::max(maxRowSpan, cell.rowSpan);
                }
            }
            CHECK_MSG(maxColumnSpan == 2, std::string(ext) + " column span lost");
            CHECK_MSG(maxRowSpan == 2, std::string(ext) + " row span lost");
        }
    }

    // ===== A TABLE BUILT IN THE EDITOR SURVIVES A SAVE =====
    // The structural operations write spans; the writers have to put those on
    // the wire. Building the table the way a user does - insert, then merge -
    // is what catches a mismatch between what the editor produces and what the
    // writers were tested against.
    {
        std::cout << "\n--- Editor-built tables ---\n";

        auto document = std::make_shared<UCRichDocument>();
        document->blocks.push_back(RichDocBlock{});
        UCRichDocumentEditor editor(document);

        const int t = editor.InsertTable(3, 3, /*headerRow=*/true);
        CHECK(t >= 0);
        const char* text[3][3] = {{"h1", "h2", "h3"},
                                  {"a", "b", "c"},
                                  {"d", "e", "f"}};
        for (int r = 0; r < 3; r++) {
            for (int c = 0; c < 3; c++) {
                editor.SetCaret(RichDocPosition(t, r, c, 0));
                editor.InsertText(text[r][c]);
            }
        }
        // A banner across the top row, and a cell reaching down the left.
        CHECK(editor.MergeTableCells(t, 0, 0, 2, 0));
        CHECK(editor.MergeTableCells(t, 1, 0, 0, 1));

        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("built.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, *document, err), err);

            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);

            const RichDocBlock* reloaded = nullptr;
            for (const auto& b : back.blocks) {
                if (b.type == RichBlockType::Table) { reloaded = &b; break; }
            }
            CHECK_MSG(reloaded != nullptr, ext);
            if (!reloaded) continue;

            // The grid the reader rebuilds must be the grid the editor wrote:
            // same size, same cell in every slot.
            const RichTableGrid original = editor.TableGrid(t);
            const RichTableGrid reread = BuildTableGrid(*reloaded);
            CHECK_MSG(reread.rowCount == original.rowCount,
                      std::string(ext) + " row count changed");
            CHECK_MSG(reread.columnCount == original.columnCount,
                      std::string(ext) + " column count changed");

            const RichDocBlock& source = editor.GetBlock(t);
            bool sameShape = true;
            for (int r = 0; r < original.rowCount && sameShape; r++) {
                for (int c = 0; c < original.columnCount; c++) {
                    const RichTableGridSlot& a = original.At(r, c);
                    const RichTableGridSlot& b = reread.At(r, c);
                    if (a.Occupied() != b.Occupied() || a.origin != b.origin) {
                        sameShape = false;
                        break;
                    }
                    if (!a.Occupied()) continue;
                    const std::string wrote = UCRichDocument::ConcatenateRunText(
                        source.tableRows[a.row].cells[a.cellIndex].runs);
                    const std::string read = UCRichDocument::ConcatenateRunText(
                        reloaded->tableRows[b.row].cells[b.cellIndex].runs);
                    if (wrote != read) { sameShape = false; break; }
                }
            }
            CHECK_MSG(sameShape, std::string(ext) + " grid shape or cell text changed");
        }
    }

    // ===== AN INLINE PICTURE STAYS IN ITS SENTENCE =====
    // A logo mid-sentence, an icon in a heading: these are runs, not
    // paragraphs. Pulling one out into a block of its own re-flows the text
    // around it and is what used to happen to every image on load.
    {
        std::cout << "\n--- Inline images ---\n";

        const std::string imgPath = TmpPath("inline.png");
        WriteFile(imgPath, kTinyPng, sizeof(kTinyPng));

        UCRichDocument doc;
        doc.media.push_back(RichDocMedia{
            "inline.png", "image/png",
            std::vector<uint8_t>(kTinyPng, kTinyPng + sizeof(kTinyPng))});

        RichDocBlock para;
        para.type = RichBlockType::Paragraph;
        RichTextRun before;
        before.text = "Logo ";
        RichTextRun picture;
        picture.text = RichTextRun::kObjectReplacement;
        picture.mediaIndex = 0;
        picture.imageWidthPt = 12.0f;
        picture.imageHeightPt = 12.0f;
        picture.imageAltText = "the logo";
        RichTextRun after;
        after.text = " follows.";
        para.runs.push_back(before);
        para.runs.push_back(picture);
        para.runs.push_back(after);
        doc.blocks.push_back(para);

        CHECK(doc.blocks.size() == 1);

        for (const char* ext : {"odt", "docx"}) {
            const std::string path = TmpPath(std::string("inline.") + ext);
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, doc, err), err);

            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);

            // It must still be ONE paragraph: an inline picture turned into a
            // block is exactly the regression this guards.
            int paragraphs = 0, imageBlocks = 0;
            for (const auto& b : back.blocks) {
                if (b.type == RichBlockType::Paragraph) paragraphs++;
                if (b.type == RichBlockType::Image) imageBlocks++;
            }
            CHECK_MSG(imageBlocks == 0, std::string(ext) + ": picture became its own block");
            CHECK_MSG(paragraphs == 1, std::string(ext) + ": paragraph count changed");

            // ...with the picture as a run between the two pieces of text.
            bool foundInline = false;
            int runIndex = -1, imageRunIndex = -1;
            for (const auto& b : back.blocks) {
                if (b.type != RichBlockType::Paragraph) continue;
                for (const auto& run : b.runs) {
                    runIndex++;
                    if (!run.IsInlineImage()) continue;
                    foundInline = true;
                    imageRunIndex = runIndex;
                    CHECK_MSG(run.mediaIndex >= 0
                              && run.mediaIndex < static_cast<int>(back.media.size()),
                              std::string(ext) + ": media index lost");
                }
            }
            CHECK_MSG(foundInline, std::string(ext) + ": no inline image run came back");
            CHECK_MSG(imageRunIndex > 0, std::string(ext) + ": picture is not after the text");

            // The surrounding words are still around it, in order.
            const std::string plain = back.ToPlainText();
            CHECK_MSG(plain.find("Logo") != std::string::npos, ext);
            CHECK_MSG(plain.find("follows.") != std::string::npos, ext);
            // The placeholder itself must never reach a reader.
            CHECK_MSG(plain.find(RichTextRun::kObjectReplacement) == std::string::npos,
                      std::string(ext) + ": U+FFFC leaked into plain text");
        }

        // A block image must still round-trip as a block, not become inline.
        {
            UCRichDocument blockDoc;
            blockDoc.media = doc.media;
            RichDocBlock imageBlock;
            imageBlock.type = RichBlockType::Image;
            imageBlock.mediaIndex = 0;
            imageBlock.imageAltText = "standalone";
            blockDoc.blocks.push_back(imageBlock);

            const std::string path = TmpPath("blockimage.docx");
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Save(path, blockDoc, err), err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), err);
            bool sawImageBlock = false;
            for (const auto& b : back.blocks) {
                if (b.type == RichBlockType::Image) sawImageBlock = true;
            }
            CHECK_MSG(sawImageBlock, "a standalone image must stay a block");
        }
    }

    // ===== Letter spacing of some words: the editor, ODT and HTML =====
    // A run's own letter spacing (RichTextRun::letterSpacingPt) - what the
    // text bar gives the selected words - is a format like any other: it
    // keeps two runs apart, a delta sets it, the format state reports it,
    // and ODT (UltraPaint's text layers), DOCX and HTML (UltraVideo's
    // titles) carry it - a character style's too.
    {
        auto spaced = std::make_shared<UCRichDocument>();
        RichDocBlock para;
        RichTextRun plain; plain.text = "Plain ";
        RichTextRun wide; wide.text = "wide"; wide.letterSpacingPt = 2.5f;
        RichTextRun tight; tight.text = " tight"; tight.letterSpacingPt = -0.5f;
        para.runs = {plain, wide, tight};
        spaced->blocks.push_back(para);
        CHECK_MSG(!plain.HasSameFormatting(wide), "a run's own letter spacing keeps it apart");
        CHECK_MSG(!wide.HasSameFormatting(tight), "two letter spacings are two runs");

        auto spacingOf = [](const UCRichDocument& d, const std::string& text) -> std::optional<float> {
            for (const auto& b : d.blocks)
                for (const auto& r : b.runs)
                    if (r.text == text) return r.letterSpacingPt;
            return std::optional<float>(-999.0f);   // not found
        };
        auto closeTo = [](std::optional<float> v, float want) { return v && std::fabs(*v - want) < 0.01f; };

        std::string err;
        CHECK_MSG(UCWordDocumentIO::SaveOdt(TmpPath("spacing.odt"), *spaced, err), err);
        UCRichDocument odt;
        CHECK_MSG(UCWordDocumentIO::LoadOdt(TmpPath("spacing.odt"), odt, err), err);
        CHECK_MSG(closeTo(spacingOf(odt, "wide"), 2.5f), "ODT: fo:letter-spacing read back");
        CHECK_MSG(closeTo(spacingOf(odt, " tight"), -0.5f), "ODT: a negative letter spacing read back");
        CHECK_MSG(!spacingOf(odt, "Plain ").has_value(), "ODT: a run without its own has none");

        CHECK_MSG(UCWordDocumentIO::SaveDocx(TmpPath("spacing.docx"), *spaced, err), err);
        UCRichDocument docx;
        CHECK_MSG(UCWordDocumentIO::LoadDocx(TmpPath("spacing.docx"), docx, err), err);
        CHECK_MSG(closeTo(spacingOf(docx, "wide"), 2.5f), "DOCX: w:spacing read back");
        CHECK_MSG(closeTo(spacingOf(docx, " tight"), -0.5f), "DOCX: a negative w:spacing read back");
        CHECK_MSG(!spacingOf(docx, "Plain ").has_value(), "DOCX: a run without its own has none");
        {
            std::string documentXml;
            UCZipPackageReader zip;
            CHECK(zip.Open(TmpPath("spacing.docx")) && zip.ReadEntry("word/document.xml", documentXml));
            // Twentieths of a point, after w:color and before w:sz in CT_RPr's order.
            CHECK_MSG(documentXml.find("<w:spacing w:val=\"50\"/>") != std::string::npos, "DOCX: 2.5 pt is w:spacing 50");
            CHECK_MSG(documentXml.find("<w:spacing w:val=\"-10\"/>") != std::string::npos, "DOCX: -0.5 pt is w:spacing -10");
        }

        // A character style with a letter spacing: its runs take it, through
        // DOCX and ODT alike.
        {
            UCRichDocument styled;
            RichStyle wideStyle;
            wideStyle.id = "Spread";
            wideStyle.name = "Spread";
            wideStyle.kind = RichStyle::Kind::Character;
            wideStyle.character.letterSpacingPt = 3.0f;
            styled.styles.push_back(wideStyle);
            RichDocBlock block;
            RichTextRun spread;
            spread.text = "spread";
            spread.characterStyleId = "Spread";
            spread.letterSpacingPt = 3.0f;
            block.runs.push_back(spread);
            styled.blocks.push_back(block);
            for (const char* name : {"styled-spacing.docx", "styled-spacing.odt"}) {
                CHECK_MSG(UCWordDocumentIO::Save(TmpPath(name), styled, err), err);
                UCRichDocument back;
                CHECK_MSG(UCWordDocumentIO::Load(TmpPath(name), back, err), err);
                const RichStyle* style = back.FindStyle("Spread");
                CHECK_MSG(style && style->character.letterSpacingPt &&
                          std::fabs(*style->character.letterSpacingPt - 3.0f) < 0.01f,
                          std::string(name) + ": a character style keeps its letter spacing");
                CHECK_MSG(closeTo(spacingOf(back, "spread"), 3.0f), std::string(name) + ": its run is spread");
            }
        }

        const std::string html = spaced->ToHTML();
        CHECK_MSG(html.find("letter-spacing:2.5pt") != std::string::npos, "HTML: letter-spacing written");
        const UCRichDocument fromHtml = UCRichDocument::FromHTML(html);
        CHECK_MSG(closeTo(spacingOf(fromHtml, "wide"), 2.5f), "HTML: letter-spacing read back");
        CHECK_MSG(closeTo(spacingOf(fromHtml, " tight"), -0.5f), "HTML: a negative one read back");
        CHECK_MSG(!spacingOf(fromHtml, "Plain ").has_value(), "HTML: none where none was set");

        UCRichDocumentEditor editor;
        editor.SetDocument(spaced);
        editor.SetSelection(RichDocPosition(0, 6), RichDocPosition(0, 10));   // "wide"
        RichCharFormatState state = editor.GetFormatState();
        CHECK_MSG(!state.letterSpacingMixed && closeTo(state.letterSpacingPt, 2.5f), "the format state reports a run's spacing");
        editor.SetSelection(RichDocPosition(0, 0), RichDocPosition(0, 10));   // "Plain wide"
        state = editor.GetFormatState();
        CHECK_MSG(state.letterSpacingMixed && !state.letterSpacingPt, "two spacings are mixed");
        editor.SetSelection(RichDocPosition(0, 0), RichDocPosition(0, 5));    // "Plain"
        RichCharFormatDelta delta;
        delta.setLetterSpacing = true;
        delta.letterSpacingPt = 1.0f;
        CHECK(!delta.IsEmpty());
        editor.ApplyCharFormat(delta);
        CHECK_MSG(closeTo(spacingOf(*spaced, "Plain"), 1.0f), "a delta gives the selected words their own spacing");
        CHECK_MSG(!spacingOf(*spaced, " ").has_value(), "the rest of the run keeps none");
        CHECK_MSG(closeTo(spacingOf(*spaced, "wide"), 2.5f), "the words beside keep theirs");
        delta.letterSpacingPt.reset();
        editor.SetSelection(RichDocPosition(0, 6), RichDocPosition(0, 10));
        editor.ApplyCharFormat(delta);
        state = editor.GetFormatState();
        CHECK_MSG(!state.letterSpacingPt && !state.letterSpacingMixed, "an unset delta gives the words back to the view's spacing");
    }

    // ===== A LETTER LAID OUT IN A TABLE =====
    // What a letter template needs of a table and of the pictures round it:
    // rows as tall as the document says, the empty paragraphs that space a
    // cell's text, a banner that starts above its paragraph and left of the
    // margin - written and read back by both formats.
    {
        UCRichDocument letter;
        RichDocBlock anchor;
        RichTextRun banner;
        banner.text = RichTextRun::kObjectReplacement;
        banner.mediaIndex = letter.AddMedia("dot.png", "image/png",
                                            std::vector<uint8_t>(kTinyPng, kTinyPng + sizeof(kTinyPng)));
        banner.imageWidthPt = 612.0f;
        banner.imageHeightPt = 52.0f;
        banner.imageWrap = RichTextRun::ImageWrap::BehindText;
        banner.imageFloatAlign = RichTextAlign::Default;
        banner.floatHorizontalFrom = RichTextRun::FloatOrigin::Page;
        banner.floatVerticalFrom = RichTextRun::FloatOrigin::Paragraph;
        banner.imageOffsetXPt = 0.0f;
        banner.imageOffsetYPt = -42.5f;
        anchor.runs = {banner};
        RichDocBlock table;
        table.type = RichBlockType::Table;
        table.tableBordersFromDocument = true;
        auto line = [](const std::string& text, bool breakBefore) {
            RichTextRun run;
            run.text = text;
            run.lineBreakBefore = breakBefore;
            return run;
        };
        RichTableCell address;
        address.runs = {line("Name", false), line("", true), line("Date", true), line("", true)};
        RichTableRow tall, exact;
        tall.cells = {address};
        tall.heightPt = 561.6f;
        RichTableCell logo;
        logo.runs = {line("NP", false)};
        exact.cells = {logo};
        exact.heightPt = 50.4f;
        exact.heightExact = true;
        table.tableRows = {tall, exact};
        letter.blocks = {anchor, table};

        for (const char* format : {"odt", "docx"}) {
            const std::string label = std::string("letter table (") + format + ")";
            const std::string path = TmpPath(std::string("letter.") + format);
            std::string err;
            const bool saved = std::string(format) == "odt" ? UCWordDocumentIO::SaveOdt(path, letter, err)
                                                            : UCWordDocumentIO::SaveDocx(path, letter, err);
            CHECK_MSG(saved, label + ": " + err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), label + ": " + err);
            const RichDocBlock* read = nullptr;
            const RichTextRun* floating = nullptr;
            for (const RichDocBlock& block : back.blocks) {
                if (block.type == RichBlockType::Table) read = &block;
                for (const RichTextRun& run : block.runs) if (run.IsFloatingObject()) floating = &run;
            }
            CHECK_MSG(read && read->tableRows.size() == 2, label + ": the table");
            if (read && read->tableRows.size() == 2) {
                CHECK_MSG(Near(read->tableRows[0].heightPt, 561.6f) && !read->tableRows[0].heightExact,
                          label + ": a row at least so tall");
                CHECK_MSG(Near(read->tableRows[1].heightPt, 50.4f) && read->tableRows[1].heightExact,
                          label + ": a row exactly so tall");
                CHECK_MSG(UCRichDocument::ConcatenateRunText(read->tableRows[0].cells[0].runs) == "Name\n\nDate\n",
                          label + ": the cell's empty lines, got \""
                          + UCRichDocument::ConcatenateRunText(read->tableRows[0].cells[0].runs) + "\"");
            }
            CHECK_MSG(floating != nullptr, label + ": the banner still floats");
            if (floating) {
                CHECK_MSG(Near(floating->imageOffsetYPt, -42.5f), label + ": it starts above its paragraph");
                CHECK_MSG(Near(floating->imageWidthPt, 612.0f), label + ": it keeps its width");
            }
        }
    }

    // ===== PARAGRAPH SPACING IN A CELL, KERNING AND THE LINE GAP =====
    // The room between two paragraphs of a cell is a line of that height
    // (RichTextRun::emptyLineHeightPt); written as the next paragraph's space
    // before and read back the same, however often. The document's kerning
    // and line-gap settings travel too.
    {
        UCRichDocument spaced;
        spaced.letterKerning = false;
        RichDocBlock table;
        table.type = RichBlockType::Table;
        table.tableBordersFromDocument = true;
        RichTextRun first, spacer, second;
        first.text = "Date";
        spacer.lineBreakBefore = true;
        spacer.emptyLineHeightPt = 18.0f;
        second.text = "Name";
        second.lineBreakBefore = true;
        RichTableCell cell;
        cell.runs = {first, spacer, second};
        cell.paddingTopPt = 24.0f;
        cell.paddingBottomPt = 6.0f;
        cell.paddingLeftPt = cell.paddingRightPt = 0.0f;
        RichTableRow row;
        row.cells = {cell};
        table.tableRows = {row};
        spaced.blocks = {table};
        for (const char* format : {"odt", "docx"}) {
            const std::string label = std::string("cell spacing (") + format + ")";
            UCRichDocument current = spaced;
            for (int pass = 0; pass < 2; ++pass) {
                const std::string path = TmpPath(std::string("cellspacing") + std::to_string(pass) + "." + format);
                std::string err;
                const bool saved = std::string(format) == "odt" ? UCWordDocumentIO::SaveOdt(path, current, err)
                                                                : UCWordDocumentIO::SaveDocx(path, current, err);
                CHECK_MSG(saved, label + ": " + err);
                UCRichDocument back;
                CHECK_MSG(UCWordDocumentIO::Load(path, back, err), label + ": " + err);
                const RichTableCell* read = FindCell(back, "Date\n\nName", nullptr);
                CHECK_MSG(read != nullptr, label + ": the cell");
                if (read) {
                    float gap = 0.0f;
                    for (const RichTextRun& run : read->runs) gap = std::max(gap, run.emptyLineHeightPt);
                    CHECK_MSG(UCRichDocument::ConcatenateRunText(read->runs) == "Date\n\nName" && Near(gap, 18.0f),
                              label + ": the room between its paragraphs, pass " + std::to_string(pass) + ": "
                              + std::to_string(gap));
                    CHECK_MSG(Near(read->paddingTopPt, 24.0f) && Near(read->paddingBottomPt, 6.0f),
                              label + ": its padding stays as it was, pass " + std::to_string(pass) + ": "
                              + std::to_string(read->paddingTopPt) + " / " + std::to_string(read->paddingBottomPt));
                }
                CHECK_MSG(!back.letterKerning, label + ": the text stays unkerned");
                current = back;
            }
        }
        // Writer's compatibility options: no line gap, no paragraph spacing in cells.
        UCRichDocument old = spaced;
        old.fontLineGap = false;
        old.paragraphSpacingInCells = false;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::SaveOdt(TmpPath("oldwriter.odt"), old, err), err);
        UCRichDocument back;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("oldwriter.odt"), back, err), err);
        CHECK_MSG(!back.fontLineGap && !back.paragraphSpacingInCells,
                  "odt: the line-gap and cell-spacing options are kept (settings.xml)");
    }

    // ===== A .DOC'S LATER SECTIONS AND ITS SHAPES' SHADOWS =====
    // word-sections.doc is word-sections.fodt saved as Word 97 by LibreOffice:
    // a cover with the document's header and a shadowed rectangle, a chapter
    // with a header and footer of its own and a wider top margin, and an
    // appendix back under the document's header.
#ifdef WORDTEST_FIXTURE_DIR
    {
        UCRichDocument doc;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(std::string(WORDTEST_FIXTURE_DIR) + "/word-sections.doc", doc, err), err);
        auto headerText = [](const RichPageFurniture& furniture) {
            std::string text;
            for (const RichDocBlock& block : furniture.header) text += UCRichDocument::ConcatenateRunText(block.runs);
            return text;
        };
        int chapterAt = -1, appendixAt = -1;
        const RichShape* box = nullptr;
        for (size_t i = 0; i < doc.blocks.size(); ++i) {
            const std::string text = UCRichDocument::ConcatenateRunText(doc.blocks[i].runs);
            if (text == "Chapter words") chapterAt = static_cast<int>(i);
            if (text == "Appendix words") appendixAt = static_cast<int>(i);
        }
        for (const RichTextFrame& frame : doc.frames) {
            if (!frame.shapes.empty()) box = &frame.shapes.front();
        }
        CHECK_MSG(headerText(doc.pageFurniture) == "Document header", "doc: the first section's header is the document's");
        CHECK_MSG(chapterAt > 0 && appendixAt > chapterAt, "doc: the three sections' words");
        if (chapterAt > 0 && appendixAt > chapterAt) {
            const RichSectionSetup& chapter = doc.SectionFor(chapterAt);
            const RichSectionSetup& appendix = doc.SectionFor(appendixAt);
            CHECK_MSG(doc.blocks[static_cast<size_t>(chapterAt)].sectionStart && chapter.newPage,
                      "doc: the second section starts at its paragraph, on a new page");
            const RichPageFurniture& chapterPages = doc.FurnitureFor(chapter, false, 1);
            CHECK_MSG(headerText(chapterPages) == "Chapter header", "doc: ...with its own header, got \""
                      + headerText(chapterPages) + "\"");
            CHECK_MSG(!chapterPages.footer.empty()
                      && UCRichDocument::ConcatenateRunText(chapterPages.footer[0].runs) == "Chapter footer",
                      "doc: ...and its own footer");
            CHECK_MSG(chapter.marginTopPt > doc.page.marginTopPt + 20.0f, "doc: ...and its wider top margin: "
                      + std::to_string(chapter.marginTopPt) + " against " + std::to_string(doc.page.marginTopPt));
            const RichPageFurniture& appendixPages = doc.FurnitureFor(appendix, false, 2);
            CHECK_MSG(headerText(appendixPages) == "Document header" && appendixPages.footer.empty(),
                      "doc: the third is back under the document's header, without a footer");
        }
        CHECK_MSG(box != nullptr, "doc: the rectangle");
        if (box) {
            CHECK_MSG(box->HasShadow() && Lower(box->shadowColor) == "#5e5e5e", "doc: its shadow's colour, got \""
                      + box->shadowColor + "\"");
            CHECK_MSG(Near(box->shadowOffsetXPt, 2.83f) && Near(box->shadowOffsetYPt, 5.67f),
                      "doc: where it falls (0.1 cm right, 0.2 cm down): " + std::to_string(box->shadowOffsetXPt)
                      + ", " + std::to_string(box->shadowOffsetYPt));
            CHECK_MSG(std::abs(box->shadowOpacity - 0.65f) < 0.03f, "doc: how much of it shows: "
                      + std::to_string(box->shadowOpacity));
        }
    }
#endif

    // ===== A SHAPE'S DROP SHADOW =====
    // A page frame drawn as a rectangle throws a shadow: its colour, where it
    // falls and how much of it shows, through both formats.
    {
        UCRichDocument shadowed;
        RichShape box;
        box.widthPt = 200.0f;
        box.heightPt = 100.0f;
        box.fillColor = "#FFFFFF";
        box.lineColor = "#395398";
        box.shadowColor = "#5E5E5E";
        box.shadowOffsetXPt = 0.0f;
        box.shadowOffsetYPt = 4.0f;
        box.shadowOpacity = 0.65f;
        RichTextFrame drawing;
        drawing.shapes = {box};
        drawing.drawingWidthPt = 200.0f;
        drawing.drawingHeightPt = 100.0f;
        shadowed.frames = {drawing};
        RichTextRun anchor;
        anchor.text = RichTextRun::kObjectReplacement;
        anchor.frameIndex = 0;
        anchor.imageWidthPt = 200.0f;
        anchor.imageHeightPt = 100.0f;
        anchor.imageWrap = RichTextRun::ImageWrap::BehindText;
        RichDocBlock paragraph;
        paragraph.runs = {anchor};
        shadowed.blocks = {paragraph};
        for (const char* format : {"odt", "docx"}) {
            const std::string label = std::string("shape shadow (") + format + ")";
            const std::string path = TmpPath(std::string("shadow.") + format);
            std::string err;
            const bool saved = std::string(format) == "odt" ? UCWordDocumentIO::SaveOdt(path, shadowed, err)
                                                            : UCWordDocumentIO::SaveDocx(path, shadowed, err);
            CHECK_MSG(saved, label + ": " + err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), label + ": " + err);
            const RichShape* read = nullptr;
            for (const RichTextFrame& frame : back.frames) {
                if (!frame.shapes.empty()) read = &frame.shapes.front();
            }
            CHECK_MSG(read != nullptr, label + ": the shape");
            if (!read) continue;
            CHECK_MSG(read->HasShadow() && Lower(read->shadowColor) == "#5e5e5e", label + ": its shadow's colour, got \""
                      + read->shadowColor + "\"");
            CHECK_MSG(Near(read->shadowOffsetXPt, 0.0f) && Near(read->shadowOffsetYPt, 4.0f),
                      label + ": where it falls: " + std::to_string(read->shadowOffsetXPt) + ", "
                      + std::to_string(read->shadowOffsetYPt));
            CHECK_MSG(std::abs(read->shadowOpacity - 0.65f) < 0.02f, label + ": how much of it shows: "
                      + std::to_string(read->shadowOpacity));
        }
    }

    // ===== A DOCX KEEPS NO PARAGRAPH OF THE WRITER'S OWN =====
    // Word wants a paragraph after a table and one to carry a section break;
    // the writer's are a point high and the reader takes them out again, so
    // a document converted to DOCX has the blocks it had - however often -
    // with a table's room below it, one page break where a section starts a
    // page, and its lines without the font's line gap where it had none.
    {
        auto paragraphOf = [](const std::string& text) {
            RichDocBlock block;
            RichTextRun run;
            run.text = text;
            block.runs = {run};
            return block;
        };
        auto tableOf = [](const std::string& text) {
            RichDocBlock table;
            table.type = RichBlockType::Table;
            table.tableBordersFromDocument = true;
            RichTextRun run;
            run.text = text;
            RichTableCell cell;
            cell.runs = {run};
            RichTableRow row;
            row.cells = {cell};
            table.tableRows = {row};
            return table;
        };
        UCRichDocument converted;
        converted.fontLineGap = false;
        RichDocBlock address = tableOf("Address");
        address.spaceAfterPt = 17.0f;
        RichDocBlock pageBreak;
        pageBreak.type = RichBlockType::PageBreak;
        RichDocBlock second = paragraphOf("Second page");
        second.sectionStart = true;
        second.section.newPage = true;
        converted.blocks = {address, tableOf("Reference"), paragraphOf("Body"), pageBreak, second};
        UCRichDocument current = converted;
        for (int pass = 0; pass < 2; ++pass) {
            const std::string label = "docx conversion, pass " + std::to_string(pass);
            const std::string path = TmpPath("converted" + std::to_string(pass) + ".docx");
            std::string err;
            CHECK_MSG(UCWordDocumentIO::SaveDocx(path, current, err), label + ": " + err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), label + ": " + err);
            std::string kinds;
            for (const RichDocBlock& block : back.blocks) {
                kinds += block.type == RichBlockType::Table ? 'T' : block.type == RichBlockType::PageBreak ? 'B'
                       : block.runs.empty() ? 'e' : 'P';
            }
            CHECK_MSG(kinds == "TTPP", label + ": two tables and two paragraphs, nothing between: " + kinds);
            if (kinds == "TTPP") {
                CHECK_MSG(Near(back.blocks[0].spaceAfterPt, 17.0f), label + ": the first table's room below: "
                          + std::to_string(back.blocks[0].spaceAfterPt));
                CHECK_MSG(back.blocks[1].spaceAfterPt < 0.0f, label + ": the second states none");
                CHECK_MSG(back.blocks[3].sectionStart && back.blocks[3].section.newPage,
                          label + ": the section starts its page (once)");
            }
            CHECK_MSG(!back.fontLineGap, label + ": lines stay without the font's line gap");
            current = back;
        }
    }

    // ===== SECTIONS WITH THEIR OWN HEADER AND FOOTER =====
    // A cover without a header, pages with one, an appendix back to the
    // document's: each a section, written and read back by both formats.
    {
        auto paragraphOf = [](const std::string& text) {
            RichDocBlock block;
            RichTextRun run;
            run.text = text;
            block.runs = {run};
            return block;
        };
        auto headerText = [](const RichPageFurniture& furniture) {
            std::string text;
            for (const RichDocBlock& block : furniture.header) text += UCRichDocument::ConcatenateRunText(block.runs);
            return text;
        };
        UCRichDocument sectioned;
        sectioned.page.widthPt = 595.0f;
        sectioned.page.heightPt = 842.0f;
        sectioned.page.marginTopPt = sectioned.page.marginBottomPt = 72.0f;
        sectioned.page.marginLeftPt = sectioned.page.marginRightPt = 72.0f;
        sectioned.page.headerTopPt = sectioned.page.footerBottomPt = 36.0f;
        sectioned.pageFurniture.header = {paragraphOf("Document header")};
        RichSectionFurniture own;
        own.pages.header = {paragraphOf("Chapter header")};
        own.pages.footer = {paragraphOf("Chapter footer")};
        own.firstPage.header = {paragraphOf("Chapter opening")};
        own.firstPageDiffers = true;
        sectioned.sectionFurniture = {own};
        RichDocBlock cover = paragraphOf("Cover words");
        RichDocBlock chapter = paragraphOf("Chapter words");
        chapter.sectionStart = true;
        chapter.section.newPage = true;
        chapter.section.furniture = 0;
        chapter.section.marginTopPt = 108.0f;
        RichDocBlock appendix = paragraphOf("Appendix words");
        appendix.sectionStart = true;
        appendix.section.newPage = true;
        sectioned.blocks = {cover, chapter, appendix};

        for (const char* format : {"odt", "docx"}) {
            const std::string label = std::string("section furniture (") + format + ")";
            const std::string path = TmpPath(std::string("sections.") + format);
            std::string err;
            const bool saved = std::string(format) == "odt" ? UCWordDocumentIO::SaveOdt(path, sectioned, err)
                                                            : UCWordDocumentIO::SaveDocx(path, sectioned, err);
            CHECK_MSG(saved, label + ": " + err);
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Load(path, back, err), label + ": " + err);
            int coverAt = -1, chapterAt = -1, appendixAt = -1;
            for (size_t i = 0; i < back.blocks.size(); ++i) {
                const std::string text = UCRichDocument::ConcatenateRunText(back.blocks[i].runs);
                if (text == "Cover words") coverAt = static_cast<int>(i);
                if (text == "Chapter words") chapterAt = static_cast<int>(i);
                if (text == "Appendix words") appendixAt = static_cast<int>(i);
            }
            CHECK_MSG(coverAt >= 0 && chapterAt > coverAt && appendixAt > chapterAt, label + ": the three sections' words");
            if (coverAt < 0 || chapterAt < 0 || appendixAt < 0) continue;
            const RichSectionSetup& first = back.SectionFor(coverAt);
            const RichSectionSetup& second = back.SectionFor(chapterAt);
            const RichSectionSetup& third = back.SectionFor(appendixAt);
            CHECK_MSG(headerText(back.FurnitureFor(first, true, 0)) == "Document header",
                      label + ": the first section has the document's header");
            CHECK_MSG(second.furniture >= 0, label + ": the second has a header and footer of its own");
            CHECK_MSG(headerText(back.FurnitureFor(second, false, 2)) == "Chapter header",
                      label + ": ...its pages' header, got \"" + headerText(back.FurnitureFor(second, false, 2)) + "\"");
            CHECK_MSG(headerText(back.FurnitureFor(second, true, 1)) == "Chapter opening",
                      label + ": ...and its first page's, got \"" + headerText(back.FurnitureFor(second, true, 1)) + "\"");
            const RichPageFurniture& secondPages = back.FurnitureFor(second, false, 2);
            CHECK_MSG(!secondPages.footer.empty()
                      && UCRichDocument::ConcatenateRunText(secondPages.footer[0].runs) == "Chapter footer",
                      label + ": ...and its footer");
            CHECK_MSG(Near(second.marginTopPt, 108.0f), label + ": ...and its own room above the text: "
                      + std::to_string(second.marginTopPt));
            CHECK_MSG(headerText(back.FurnitureFor(third, false, 3)) == "Document header",
                      label + ": the third is back to the document's header, got \""
                      + headerText(back.FurnitureFor(third, false, 3)) + "\"");
            CHECK_MSG(back.FurnitureFor(third, false, 3).footer.empty(), label + ": ...and has no footer");
            CHECK_MSG(third.marginTopPt < 0.0f || Near(third.marginTopPt, 72.0f), label + ": ...and the document's margin");
        }
    }

    // ===== AN ODT AS WORD WRITES ONE =====
    // Word's ODT export: the font and size in the default paragraph style
    // only, a cell's spacing done with empty paragraphs, and a picture turned
    // about its centre ("translate rotate translate") in a group.
    {
        const std::string styles =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-styles xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
            " xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\""
            " xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\""
            " xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\">"
            "<office:font-face-decls><style:font-face style:name=\"Posterama\" svg:font-family=\"Posterama\"/>"
            "</office:font-face-decls><office:styles>"
            "<style:default-style style:family=\"paragraph\"><style:paragraph-properties fo:margin-bottom=\"0.1527in\"/>"
            "<style:text-properties style:font-name=\"Posterama\" fo:font-size=\"11pt\" fo:color=\"#000000\"/>"
            "</style:default-style>"
            "<style:style style:name=\"Normal\" style:family=\"paragraph\">"
            "<style:paragraph-properties fo:margin-bottom=\"0in\"/></style:style>"
            "<style:style style:name=\"Loose\" style:family=\"paragraph\"/>"
            "<style:style style:name=\"Small\" style:family=\"paragraph\" style:parent-style-name=\"Normal\">"
            "<style:text-properties fo:font-size=\"10pt\"/></style:style>"
            "</office:styles></office:document-styles>";
        const std::string content =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
            " xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\""
            " xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\""
            " xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\""
            " xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\""
            " xmlns:xlink=\"http://www.w3.org/1999/xlink\""
            " xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\""
            " xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\">"
            "<office:automatic-styles>"
            "<style:style style:name=\"R1\" style:family=\"table-row\">"
            "<style:table-row-properties style:min-row-height=\"7.8in\"/></style:style>"
            "<style:style style:name=\"g\" style:family=\"graphic\"><style:graphic-properties style:wrap=\"run-through\""
            " style:run-through=\"background\" style:horizontal-rel=\"page-content\" style:vertical-rel=\"paragraph\""
            " style:horizontal-pos=\"from-left\" style:vertical-pos=\"from-top\"/></style:style>"
            "</office:automatic-styles><office:body><office:text>"
            "<text:p text:style-name=\"Normal\">Body words</text:p>"
            "<text:p text:style-name=\"Loose\">Loose words</text:p>"
            "<text:p text:style-name=\"Small\">Small words</text:p>"
            "<text:p text:style-name=\"Normal\"><draw:g draw:style-name=\"g\" text:anchor-type=\"paragraph\">"
            "<draw:frame draw:transform=\"translate(-4in -0.36in) rotate(-1.5708) translate(0in 2.74in)\""
            " svg:width=\"8in\" svg:height=\"0.72in\"><draw:image xlink:href=\"media/dot.png\"/></draw:frame>"
            "</draw:g></text:p>"
            "<table:table><table:table-column/>"
            "<table:table-row table:style-name=\"R1\"><table:table-cell>"
            "<text:p text:style-name=\"Normal\">Name</text:p><text:p text:style-name=\"Normal\"/>"
            "<text:p text:style-name=\"Normal\"/><text:p text:style-name=\"Normal\">Date</text:p>"
            "<text:p text:style-name=\"Normal\"/></table:table-cell></table:table-row></table:table>"
            "</office:text></office:body></office:document-content>";
        const std::string path = TmpPath("word-export.odt");
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(path));
            zip.AddEntry("mimetype", std::string("application/vnd.oasis.opendocument.text"), false);
            zip.AddEntry("styles.xml", styles);
            zip.AddEntry("content.xml", content);
            zip.AddEntry("media/dot.png", kTinyPng, sizeof(kTinyPng));
            CHECK(zip.Finalize());
        }
        UCRichDocument doc;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(path, doc, err), err);
        const RichDocBlock* body = FindBlock(doc, "Body words");
        const RichDocBlock* loose = FindBlock(doc, "Loose words");
        const RichDocBlock* small = FindBlock(doc, "Small words");
        CHECK_MSG(body && body->paragraphFontFamily == "Posterama" && Near(body->paragraphFontSizePt, 11.0f),
                  "odt: a style based on nothing takes the default paragraph style's font and size");
        CHECK_MSG(body && Near(body->spaceAfterPt, 0.0f), "odt: ...and keeps the spacing it states itself");
        CHECK_MSG(loose && Near(loose->spaceAfterPt, 0.1527f * 72.0f), "odt: ...or the default's when it states none");
        CHECK_MSG(small && small->paragraphFontFamily == "Posterama" && Near(small->paragraphFontSizePt, 10.0f),
                  "odt: a style based on another gets the default's font through it");
        if (body && !body->runs.empty()) {
            CHECK_MSG(body->runs[0].color.empty(), "odt: the default style's colour is the view's ink, not the runs'");
        }
        const RichDocBlock* table = nullptr;
        const RichTextRun* group = nullptr;
        for (const RichDocBlock& block : doc.blocks) {
            if (block.type == RichBlockType::Table) table = &block;
            for (const RichTextRun& run : block.runs) if (run.IsTextFrame()) group = &run;
        }
        CHECK_MSG(table && table->tableRows.size() == 1 && Near(table->tableRows[0].heightPt, 7.8f * 72.0f)
                  && !table->tableRows[0].heightExact, "odt: a row's least height");
        if (table && !table->tableRows.empty() && !table->tableRows[0].cells.empty()) {
            const std::string text = UCRichDocument::ConcatenateRunText(table->tableRows[0].cells[0].runs);
            CHECK_MSG(text == "Name\n\n\nDate\n", "odt: a cell's empty paragraphs are empty lines, got \"" + text + "\"");
        }
        // Turned a quarter about its centre at (0, 2.74in): 0.72in wide and
        // 8in tall, from 0.36in left of the text area and 1.26in above the
        // paragraph.
        CHECK_MSG(group != nullptr, "odt: the group is a drawing");
        if (group) {
            CHECK_MSG(Near(group->imageWidthPt, 0.72f * 72.0f) && Near(group->imageHeightPt, 8.0f * 72.0f),
                      "odt: a member turned a quarter stands tall: " + std::to_string(group->imageWidthPt)
                      + " x " + std::to_string(group->imageHeightPt));
            CHECK_MSG(Near(group->imageOffsetXPt, -0.36f * 72.0f) && Near(group->imageOffsetYPt, (2.74f - 4.0f) * 72.0f),
                      "odt: ...where its transforms put it: " + std::to_string(group->imageOffsetXPt)
                      + ", " + std::to_string(group->imageOffsetYPt));
        }
    }

    // ===== A name badge the way Word writes it =====
    // One table row: a picture on its side behind the whole card, anchored
    // in the first cell; a photo as the fill of a shape with rounded top
    // corners, standing in the line; a name in the theme's heading font, in
    // capitals by its style.
    {
        std::cout << "\n--- A card: theme fonts, capitals, a turned picture, a shape in a cell ---\n";
        const std::string wml = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"";
        const std::string documentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<w:document " + wml + " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
            "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
            "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
            "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" "
            "xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\">"
            "<w:body><w:tbl><w:tblPr><w:tblW w:w=\"7776\" w:type=\"dxa\"/></w:tblPr>"
            "<w:tblGrid><w:gridCol w:w=\"3060\"/><w:gridCol w:w=\"4716\"/></w:tblGrid>"
            "<w:tr><w:trPr><w:trHeight w:val=\"3024\"/></w:trPr>"
            "<w:tc><w:tcPr><w:tcW w:w=\"3060\" w:type=\"dxa\"/></w:tcPr>"
            "<w:p><w:r><w:drawing><wp:anchor behindDoc=\"1\" layoutInCell=\"1\" simplePos=\"0\" relativeHeight=\"1\" "
            "locked=\"0\" allowOverlap=\"1\" distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:simplePos x=\"0\" y=\"0\"/>"
            "<wp:positionH relativeFrom=\"column\"><wp:posOffset>1438275</wp:posOffset></wp:positionH>"
            "<wp:positionV relativeFrom=\"paragraph\"><wp:posOffset>-1501140</wp:posOffset></wp:positionV>"
            "<wp:extent cx=\"1910715\" cy=\"4937760\"/><wp:wrapNone/><wp:docPr id=\"1\" name=\"Back\"/>"
            "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
            "<pic:pic><pic:nvPicPr><pic:cNvPr id=\"1\" name=\"Back\"/><pic:cNvPicPr/></pic:nvPicPr>"
            "<pic:blipFill><a:blip r:embed=\"rId1\"/><a:stretch/></pic:blipFill>"
            "<pic:spPr><a:xfrm rot=\"16200000\"><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1910715\" cy=\"4937760\"/></a:xfrm>"
            "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic>"
            "</a:graphicData></a:graphic></wp:anchor></w:drawing></w:r><w:r><w:t>3</w:t></w:r></w:p>"
            "<w:p><w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\">"
            "<wp:extent cx=\"1270000\" cy=\"1905000\"/><wp:docPr id=\"2\" name=\"Photo\"/>"
            "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\">"
            "<wps:wsp><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1905000\"/></a:xfrm>"
            "<a:prstGeom prst=\"round2SameRect\"><a:avLst><a:gd name=\"adj1\" fmla=\"val 50000\"/>"
            "<a:gd name=\"adj2\" fmla=\"val 0\"/></a:avLst></a:prstGeom>"
            "<a:blipFill><a:blip r:embed=\"rId1\"/><a:stretch><a:fillRect/></a:stretch></a:blipFill>"
            "<a:ln w=\"28575\"><a:solidFill><a:srgbClr val=\"000000\"/></a:solidFill></a:ln></wps:spPr>"
            "<wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p></w:tc>"
            "<w:tc><w:tcPr><w:tcW w:w=\"4716\" w:type=\"dxa\"/></w:tcPr>"
            "<w:p><w:pPr><w:pStyle w:val=\"Heading1\"/></w:pPr><w:r><w:t>Ana Bowman</w:t></w:r></w:p>"
            "<w:p><w:r><w:t>(she/her)</w:t></w:r></w:p></w:tc></w:tr></w:tbl>"
            "<w:sectPr><w:pgSz w:w=\"8640\" w:h=\"5760\"/>"
            "<w:pgMar w:top=\"360\" w:right=\"360\" w:bottom=\"360\" w:left=\"360\"/></w:sectPr></w:body></w:document>";
        const std::string stylesXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><w:styles " + wml + ">"
            "<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:asciiTheme=\"minorHAnsi\" w:hAnsiTheme=\"minorHAnsi\"/>"
            "<w:sz w:val=\"22\"/></w:rPr></w:rPrDefault></w:docDefaults>"
            "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style>"
            "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/>"
            "<w:rPr><w:rFonts w:asciiTheme=\"majorHAnsi\" w:hAnsiTheme=\"majorHAnsi\"/><w:caps/><w:sz w:val=\"60\"/></w:rPr>"
            "</w:style></w:styles>";
        const std::string themeXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<a:theme xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" name=\"Card\"><a:themeElements>"
            "<a:fontScheme name=\"Card\"><a:majorFont><a:latin typeface=\"Heading Face\"/></a:majorFont>"
            "<a:minorFont><a:latin typeface=\"Body Face\"/></a:minorFont></a:fontScheme>"
            "</a:themeElements></a:theme>";
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("card.docx")));
            zip.AddEntry("[Content_Types].xml", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                "<Default Extension=\"png\" ContentType=\"image/png\"/>"
                "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument."
                "wordprocessingml.document.main+xml\"/></Types>"));
            zip.AddEntry("_rels/.rels", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
                "officeDocument\" Target=\"word/document.xml\"/></Relationships>"));
            zip.AddEntry("word/_rels/document.xml.rels", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
                "image\" Target=\"media/image1.png\"/></Relationships>"));
            zip.AddEntry("word/document.xml", documentXml);
            zip.AddEntry("word/styles.xml", stylesXml);
            zip.AddEntry("word/theme/theme1.xml", themeXml);
            zip.AddEntry("word/media/image1.png", kTinyPng, sizeof(kTinyPng));
            CHECK(zip.Finalize());
        }
        // The card's facts, as read from `path`.
        auto checkCard = [&](const std::string& path, const std::string& label, bool original) {
            UCRichDocument card;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(path, card, err), label + ": " + err);
            const RichDocBlock* table = nullptr;
            for (const RichDocBlock& block : card.blocks) {
                if (block.type == RichBlockType::Table && !table) table = &block;
            }
            CHECK_MSG(table && table->tableRows.size() == 1 && table->tableRows[0].cells.size() == 2,
                      label + ": one row of two cells");
            if (!table || table->tableRows.empty() || table->tableRows[0].cells.size() < 2) return;
            const RichTableCell& left = table->tableRows[0].cells[0];
            const RichTableCell& right = table->tableRows[0].cells[1];
            const RichTextRun* back = nullptr;
            const RichTextRun* photo = nullptr;
            for (const RichTextRun& run : left.runs) {
                if (run.IsInlineImage()) back = &run;
                if (run.IsTextFrame()) photo = &run;
            }
            CHECK_MSG(back != nullptr, label + ": the picture behind the card is in the first cell");
            if (back) {
                CHECK_MSG(back->imageWrap == RichTextRun::ImageWrap::BehindText, label + ": ...behind the text");
                CHECK_MSG(Near(std::fmod(back->imageRotationDeg + 360.0f, 360.0f), 270.0f),
                          label + ": ...turned three quarters, got " + std::to_string(back->imageRotationDeg));
                CHECK_MSG(Near(back->imageWidthPt, 150.45f) && Near(back->imageHeightPt, 388.8f),
                          label + ": ...its size as before the turn: " + std::to_string(back->imageWidthPt) + " x "
                          + std::to_string(back->imageHeightPt));
                CHECK_MSG(Near(back->imageOffsetXPt, 113.25f) && Near(back->imageOffsetYPt, -118.2f),
                          label + ": ...and its place: " + std::to_string(back->imageOffsetXPt) + ", "
                          + std::to_string(back->imageOffsetYPt));
            }
            CHECK_MSG(photo != nullptr, label + ": the shape stays in the first cell");
            if (photo && photo->frameIndex < static_cast<int>(card.frames.size())) {
                const RichTextFrame& frame = card.frames[static_cast<size_t>(photo->frameIndex)];
                CHECK_MSG(frame.shapes.size() == 1 && frame.shapes[0].kind == RichShape::Kind::Path
                          && frame.shapes[0].HasPictureFill(), label + ": an outline filled with the photo");
                CHECK_MSG(Near(photo->imageWidthPt, 100.0f) && Near(photo->imageHeightPt, 150.0f),
                          label + ": ...100 x 150 pt, got " + std::to_string(photo->imageWidthPt) + " x "
                          + std::to_string(photo->imageHeightPt));
                if (frame.shapes.size() == 1 && frame.shapes[0].kind == RichShape::Kind::Path) {
                    // Both top corners rounded by half the width: the outline
                    // reaches the top only at its middle, and the sides
                    // start a third of the way down (50 of 150 pt).
                    float topLeft = 1.0f, topRight = 0.0f, sideTop = 1.0f;
                    for (const RichShape::PathPoint& point : frame.shapes[0].path) {
                        if (point.op == RichShape::PathPoint::Op::Close) continue;
                        if (point.y < 0.01f) { topLeft = std::min(topLeft, point.x); topRight = std::max(topRight, point.x); }
                        if (point.x < 0.01f) sideTop = std::min(sideTop, point.y);
                    }
                    CHECK_MSG(std::abs(topLeft - 0.5f) < 0.02f && std::abs(topRight - 0.5f) < 0.02f
                              && std::abs(sideTop - 1.0f / 3.0f) < 0.02f,
                              label + ": ...an arch: top from " + std::to_string(topLeft) + " to " + std::to_string(topRight)
                              + ", sides from " + std::to_string(sideTop));
                }
            }
            const std::string name = UCRichDocument::ConcatenateRunText(right.runs);
            CHECK_MSG(name.rfind("ANA BOWMAN", 0) == 0 && name.find("(she/her)") != std::string::npos,
                      label + ": capitals by the heading's style only, got \"" + name + "\"");
            if (original && right.runs.size() >= 2) {
                CHECK_MSG(right.runs.front().fontFamily == "Heading Face",
                          label + ": the theme's heading font, got \"" + right.runs.front().fontFamily + "\"");
                CHECK_MSG(right.runs.back().fontFamily == "Body Face",
                          label + ": the theme's body font, got \"" + right.runs.back().fontFamily + "\"");
            }
        };
        checkCard(TmpPath("card.docx"), "docx", true);
        UCRichDocument card;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("card.docx"), card, err), err);
        for (const char* ext : {"docx", "odt"}) {
            const std::string path = TmpPath(std::string("card-saved.") + ext);
            CHECK_MSG(UCWordDocumentIO::Save(path, card, err), err);
            checkCard(path, std::string("saved as ") + ext, false);
        }
    }

    // ===== Signatures in tables, in two columns, the way Word writes them =====
    // A table nested in a table cell, a column break, a cell's lines of a
    // set height and of a multiple, a table left of its column, a cell's
    // empty first paragraph in a 2 pt font, a break at a paragraph's end, a
    // turned picture and a drawn shape standing in a line.
    {
        std::cout << "\n--- Signatures: nested tables, column breaks, cell line heights ---\n";
        const std::string wml = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"";
        const std::string inlinePicture =
            "<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"1270000\" cy=\"254000\"/>"
            "<wp:docPr id=\"1\" name=\"Turned\"/><a:graphic><a:graphicData "
            "uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic><pic:nvPicPr>"
            "<pic:cNvPr id=\"1\" name=\"Turned\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed=\"rId1\"/>"
            "<a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm rot=\"5400000\"><a:off x=\"0\" y=\"0\"/>"
            "<a:ext cx=\"1270000\" cy=\"254000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr>"
            "</pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing>";
        const std::string inlineShape =
            "<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"635000\" cy=\"635000\"/>"
            "<wp:docPr id=\"2\" name=\"Dot\"/><a:graphic><a:graphicData "
            "uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr/><wps:spPr>"
            "<a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"635000\" cy=\"635000\"/></a:xfrm>"
            "<a:prstGeom prst=\"ellipse\"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val=\"C8005F\"/></a:solidFill>"
            "</wps:spPr><wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:inline></w:drawing>";
        const std::string documentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<w:document " + wml + " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
            "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
            "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
            "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" "
            "xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><w:body>"
            "<w:p><w:r><w:t>First column</w:t></w:r></w:p>"
            "<w:tbl><w:tblPr><w:tblW w:w=\"4000\" w:type=\"dxa\"/><w:tblInd w:w=\"-255\" w:type=\"dxa\"/></w:tblPr>"
            "<w:tblGrid><w:gridCol w:w=\"4000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"4000\" w:type=\"dxa\"/></w:tcPr>"
            "<w:p><w:pPr><w:rPr><w:sz w:val=\"4\"/></w:rPr></w:pPr></w:p>"
            "<w:p><w:pPr><w:spacing w:line=\"300\" w:lineRule=\"atLeast\"/><w:rPr><w:sz w:val=\"6\"/></w:rPr></w:pPr>"
            "<w:r><w:rPr><w:sz w:val=\"16\"/></w:rPr><w:t>Outer line</w:t></w:r><w:r><w:br/></w:r></w:p>"
            "<w:tbl><w:tblPr><w:tblW w:w=\"2000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/>"
            "<w:gridCol w:w=\"1000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>inner one</w:t></w:r></w:p></w:tc>"
            "<w:tc><w:p><w:r><w:t>inner two</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/></w:tc></w:tr>"
            "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"4000\" w:type=\"dxa\"/></w:tcPr>"
            "<w:p><w:pPr><w:spacing w:line=\"276\" w:lineRule=\"auto\"/></w:pPr><w:r><w:t>Spaced</w:t></w:r></w:p>"
            "<w:p><w:pPr><w:spacing w:line=\"168\" w:lineRule=\"auto\"/></w:pPr><w:r><w:t>Tight</w:t></w:r></w:p>"
            "</w:tc></w:tr></w:tbl>"
            "<w:p><w:r><w:br w:type=\"column\"/></w:r><w:r><w:t>Second column</w:t></w:r></w:p>"
            "<w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr><w:r><w:rPr><w:sz w:val=\"8\"/></w:rPr>" + inlinePicture + "</w:r>"
            "<w:r>" + inlineShape + "</w:r></w:p>"
            "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"720\" w:right=\"720\" w:bottom=\"720\" "
            "w:left=\"720\"/><w:cols w:num=\"2\" w:space=\"720\"/></w:sectPr></w:body></w:document>";
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("signatures.docx")));
            zip.AddEntry("[Content_Types].xml", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                "<Default Extension=\"png\" ContentType=\"image/png\"/>"
                "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument."
                "wordprocessingml.document.main+xml\"/></Types>"));
            zip.AddEntry("_rels/.rels", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
                "officeDocument\" Target=\"word/document.xml\"/></Relationships>"));
            zip.AddEntry("word/_rels/document.xml.rels", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
                "image\" Target=\"media/image1.png\"/></Relationships>"));
            zip.AddEntry("word/document.xml", documentXml);
            zip.AddEntry("word/media/image1.png", kTinyPng, sizeof(kTinyPng));
            CHECK(zip.Finalize());
        }
        auto checkSignatures = [&](const std::string& path, const std::string& label, bool docx) {
            UCRichDocument read;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(path, read, err), label + ": " + err);
            const RichDocBlock* table = nullptr;
            const RichDocBlock* broken = nullptr;
            const RichDocBlock* pictured = nullptr;
            for (const RichDocBlock& block : read.blocks) {
                if (block.type == RichBlockType::Table && !table) table = &block;
                if (block.columnBreakBefore) broken = &block;
                for (const RichTextRun& run : block.runs) {
                    if (run.IsInlineImage() || run.IsTextFrame()) pictured = &block;
                }
            }
            CHECK_MSG(broken && UCRichDocument::ConcatenateRunText(broken->runs) == "Second column",
                      label + ": the column break is its paragraph's, not a line break");
            CHECK_MSG(read.ToPlainText().find("inner two") != std::string::npos,
                      label + ": the nested table's words are in the plain text");
            CHECK_MSG(!read.breakAfterSlash, label + ": no line break after a slash, as in Word");
            CHECK_MSG(table && table->tableRows.size() == 2, label + ": the outer table's two rows");
            if (docx && table) CHECK_MSG(table->tableAutoFit, label + ": the table's columns give way to their content");
            if (!table || table->tableRows.size() != 2) return;
            CHECK_MSG(Near(table->tableIndentPt, -12.75f), label + ": the table starts left of its column, got "
                      + std::to_string(table->tableIndentPt));
            const RichTableCell& first = table->tableRows[0].cells[0];
            CHECK_MSG(first.runs.size() == 4, label + ": an empty line, a line, the break's line, the table: "
                      + std::to_string(first.runs.size()) + " runs");
            if (first.runs.size() == 4) {
                CHECK_MSG(first.runs[0].text.empty() && !first.runs[0].lineBreakBefore && Near(first.runs[0].fontSizePt, 2.0f),
                          label + ": the empty first paragraph is a 2 pt line, got "
                          + std::to_string(first.runs[0].fontSizePt));
                CHECK_MSG(first.runs[2].text.empty() && first.runs[2].lineBreakBefore && Near(first.runs[2].fontSizePt, 3.0f),
                          label + ": the line a break at the paragraph's end leaves is its mark's (3 pt), got "
                          + std::to_string(first.runs[2].fontSizePt));
                const RichTextFrame* nested = read.FrameFor(first.runs[3]);
                CHECK_MSG(nested && nested->nestedTable && nested->blocks.size() == 1
                          && nested->blocks[0].type == RichBlockType::Table && nested->blocks[0].tableRows.size() == 1
                          && nested->blocks[0].tableRows[0].cells.size() == 2,
                          label + ": the nested table is a table of its own, one row of two cells");
                CHECK_MSG(first.runs[3].lineBreakBefore && Near(first.runs[3].imageWidthPt, 100.0f),
                          label + ": ...on a line of its own, 100 pt wide");
            }
            if (docx) CHECK_MSG(first.lineHeightPt <= 0.0f, label + ": the first paragraph sets no line height");
            else CHECK_MSG(Near(first.lineHeightPt, 15.0f) && first.lineHeightAtLeast, label + ": a cell's lines at least 15 pt");
            const RichTableCell& second = table->tableRows[1].cells[0];
            // A cell's lines 1.15 times their font's (the cell's, or - from
            // an ODT - each line's own), and one paragraph in it at 70%.
            float spaced = second.lineSpacing, tight = 0.0f;
            for (const RichTextRun& run : second.runs) {
                if (run.text == "Spaced" && run.lineSpacing > 0.0f) spaced = run.lineSpacing;
                if (run.text == "Tight") tight = run.lineSpacing;
            }
            CHECK_MSG(std::abs(spaced - 1.15f) < 0.01f, label + ": lines 1.15 times their font's, got "
                      + std::to_string(spaced));
            CHECK_MSG(std::abs(tight - 0.7f) < 0.01f, label + ": a paragraph of its own at 70%, got " + std::to_string(tight));
            CHECK_MSG(pictured != nullptr, label + ": the picture and the shape are in a paragraph's line");
            if (pictured) {
                const RichTextRun* picture = nullptr;
                const RichTextRun* shape = nullptr;
                for (const RichTextRun& run : pictured->runs) {
                    if (run.IsInlineImage()) picture = &run;
                    if (run.IsTextFrame()) shape = &run;
                }
                CHECK_MSG(picture && Near(std::fmod(picture->imageRotationDeg + 360.0f, 360.0f), 90.0f)
                          && !picture->IsFloatingObject(), label + ": the picture in the line is turned a quarter");
                CHECK_MSG(picture && Near(picture->imageWidthPt, 100.0f) && Near(picture->imageHeightPt, 20.0f),
                          label + ": ...its size as before the turn: " + std::to_string(picture ? picture->imageWidthPt : 0.0f)
                          + " x " + std::to_string(picture ? picture->imageHeightPt : 0.0f));
                CHECK_MSG(picture && Near(picture->fontSizePt, 4.0f), label + ": ...in its run's 4 pt font");
                CHECK_MSG(shape && shape->imageWrap == RichTextRun::ImageWrap::Inline,
                          label + ": the shape stands in the line, it does not float");
            }
        };
        checkSignatures(TmpPath("signatures.docx"), "docx", true);
        UCRichDocument signatures;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("signatures.docx"), signatures, err), err);
        // A cell's line height, set on its first paragraph.
        for (RichDocBlock& block : signatures.blocks) {
            if (block.type != RichBlockType::Table) continue;
            block.tableRows[0].cells[0].lineHeightPt = 15.0f;
            block.tableRows[0].cells[0].lineHeightAtLeast = true;
        }
        CHECK_MSG(UCWordDocumentIO::Save(TmpPath("signatures-saved.docx"), signatures, err), err);
        {
            UCRichDocument again;
            CHECK_MSG(UCWordDocumentIO::Load(TmpPath("signatures-saved.docx"), again, err), err);
            for (RichDocBlock& block : again.blocks) {
                if (block.type != RichBlockType::Table) continue;
                CHECK_MSG(Near(block.tableRows[0].cells[0].lineHeightPt, 15.0f) && block.tableRows[0].cells[0].lineHeightAtLeast,
                          "saved as docx: a cell's lines at least 15 pt");
                block.tableRows[0].cells[0].lineHeightPt = 0.0f;
                block.tableRows[0].cells[0].lineHeightAtLeast = false;
            }
            CHECK_MSG(UCWordDocumentIO::Save(TmpPath("signatures-saved2.docx"), again, err), err);
        }
        checkSignatures(TmpPath("signatures-saved2.docx"), "saved as docx", true);
        CHECK_MSG(UCWordDocumentIO::Save(TmpPath("signatures-saved.odt"), signatures, err), err);
        checkSignatures(TmpPath("signatures-saved.odt"), "saved as odt", false);
        // ...and an ODT of an ODT is still the same.
        {
            UCRichDocument fromOdt;
            CHECK_MSG(UCWordDocumentIO::Load(TmpPath("signatures-saved.odt"), fromOdt, err), err);
            CHECK_MSG(UCWordDocumentIO::Save(TmpPath("signatures-saved2.odt"), fromOdt, err), err);
            checkSignatures(TmpPath("signatures-saved2.odt"), "saved as odt twice", false);
        }
        // A fixed table layout is kept: its columns stay as stated.
        {
            for (RichDocBlock& block : signatures.blocks) {
                if (block.type == RichBlockType::Table) block.tableAutoFit = false;
            }
            CHECK_MSG(UCWordDocumentIO::Save(TmpPath("signatures-fixed.docx"), signatures, err), err);
            UCRichDocument fixed;
            CHECK_MSG(UCWordDocumentIO::Load(TmpPath("signatures-fixed.docx"), fixed, err), err);
            bool any = false, allFixed = true;
            for (const RichDocBlock& block : fixed.blocks) {
                if (block.type != RichBlockType::Table) continue;
                any = true;
                allFixed = allFixed && !block.tableAutoFit;
            }
            CHECK_MSG(any && allFixed, "docx: a fixed table layout is written and read back");
        }
    }

    // ===== A document the way Writer saves it as DOCX =====
    // The shared DrawingML chart reader directly: a part that binds the chart
    // namespace to another prefix, a theme colour with a luminance change,
    // stated axis ranges and a title.
    {
        std::cout << "\n--- DrawingML chart reader (UltraCanvasDrawingML) ---\n";
        const std::string xml =
            "<ch:chartSpace xmlns:ch=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" "
            "xmlns:dm=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><ch:chart>"
            "<ch:title><ch:tx><ch:rich><dm:p><dm:r><dm:t>Sales </dm:t></dm:r><dm:r><dm:t>2026</dm:t></dm:r></dm:p>"
            "</ch:rich></ch:tx></ch:title><ch:plotArea><ch:barChart><ch:barDir val=\"bar\"/><ch:grouping val=\"stacked\"/>"
            "<ch:ser><ch:tx><ch:strRef><ch:strCache><ch:pt idx=\"0\"><ch:v>North</ch:v></ch:pt></ch:strCache></ch:strRef></ch:tx>"
            "<ch:spPr><dm:solidFill><dm:schemeClr val=\"accent2\"><dm:lumMod val=\"50000\"/></dm:schemeClr></dm:solidFill></ch:spPr>"
            "<ch:cat><ch:strRef><ch:strCache><ch:pt idx=\"0\"><ch:v>Q1</ch:v></ch:pt><ch:pt idx=\"1\"><ch:v>Q2</ch:v></ch:pt>"
            "</ch:strCache></ch:strRef></ch:cat>"
            "<ch:val><ch:numRef><ch:numCache><ch:pt idx=\"0\"><ch:v>1.5</ch:v></ch:pt><ch:pt idx=\"1\"><ch:v>2.25</ch:v></ch:pt>"
            "</ch:numCache></ch:numRef></ch:val></ch:ser>"
            "<ch:ser><ch:val><ch:numRef><ch:numCache><ch:pt idx=\"0\"><ch:v>3</ch:v></ch:pt><ch:pt idx=\"1\"><ch:v>4</ch:v></ch:pt>"
            "</ch:numCache></ch:numRef></ch:val></ch:ser></ch:barChart>"
            "<ch:valAx><ch:scaling><ch:min val=\"0\"/><ch:max val=\"10\"/></ch:scaling><ch:axPos val=\"b\"/></ch:valAx>"
            "</ch:plotArea><ch:legend/></ch:chart></ch:chartSpace>";
        RichChart chart;
        CHECK_MSG(ReadDrawingMLChart(xml, DrawingMLDefaultThemeColors(), chart), "drawingml: a chart with another prefix reads");
        CHECK_MSG(chart.kind == RichChart::Kind::Bar && chart.stacked && !chart.percent, "drawingml: stacked bars lying down");
        CHECK_MSG(chart.title == "Sales 2026" && chart.legend, "drawingml: the title's runs joined, the legend");
        CHECK_MSG(chart.categories.size() == 2 && chart.categories[1] == "Q2", "drawingml: the categories");
        CHECK_MSG(chart.series.size() == 2 && chart.series[0].name == "North"
                  && chart.series[0].values.size() == 2 && chart.series[0].values[1] == 2.25,
                  "drawingml: the series' names and values");
        // accent2 ED7D31 at half its lightness.
        CHECK_MSG(chart.series.size() == 2 && chart.series[0].color == "#843C0B" && chart.series[1].color.empty(),
                  "drawingml: a stated theme colour resolved, an unstated one left to the viewer (" +
                  (chart.series.empty() ? std::string() : chart.series[0].color) + ")");
        CHECK_MSG(chart.valueMin == 0.0 && chart.valueMax == 10.0, "drawingml: the value axis' stated range");
        RichChart untouched;
        untouched.title = "kept";
        CHECK_MSG(!ReadDrawingMLChart("<c:chartSpace xmlns:c=\"x\"><c:chart><c:plotArea/></c:chart></c:chartSpace>",
                                      DrawingMLDefaultThemeColors(), untouched) && untouched.title == "kept",
                  "drawingml: a chart without series is refused and leaves the model alone");
        CHECK_MSG(!ReadDrawingMLChart("not xml <", DrawingMLDefaultThemeColors(), untouched), "drawingml: broken XML refused");
        // Written by WriteDrawingMLChart and read back: the same chart, its
        // stated axis range kept.
        RichChart again;
        CHECK_MSG(ReadDrawingMLChart(WriteDrawingMLChart(chart), DrawingMLDefaultThemeColors(), again) &&
                      again.kind == chart.kind && again.stacked && again.title == chart.title &&
                      again.series.size() == 2 && again.series[0].values == chart.series[0].values &&
                      again.series[0].color == chart.series[0].color && again.categories == chart.categories &&
                      again.valueMin == 0.0 && again.valueMax == 10.0 && again.legend,
                  "drawingml: written and read back, the axis range too");
    }

    // Every paragraph with borders of "nil", headings in a numbering whose
    // levels show nothing, fonts named with their alternatives, and a chart.
    {
        std::cout << "\n--- Writer's DOCX: nil borders, silent numbering, font lists, a chart ---\n";
        const std::string wml = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"";
        const std::string documentXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<w:document " + wml + " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
            "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
            "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><w:body>"
            "<w:p><w:pPr><w:pBdr><w:top w:val=\"nil\"/><w:left w:val=\"nil\"/><w:bottom w:val=\"nil\"/><w:right w:val=\"nil\"/>"
            "</w:pBdr></w:pPr></w:p>"
            "<w:p><w:pPr><w:pStyle w:val=\"Heading1\"/><w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr>"
            "<w:ind w:left=\"0\" w:hanging=\"432\"/></w:pPr><w:r><w:t>A heading</w:t></w:r></w:p>"
            "<w:p><w:r><w:rPr><w:rFonts w:ascii=\"Open Sans;Arial\" w:hAnsi=\"Open Sans;Arial\"/></w:rPr><w:t>Body</w:t></w:r></w:p>"
            "<w:p><w:pPr><w:pBdr><w:bottom w:val=\"single\" w:sz=\"6\" w:space=\"1\" w:color=\"808080\"/></w:pBdr></w:pPr></w:p>"
            "<w:p><w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"3810000\" cy=\"1905000\"/>"
            "<wp:docPr id=\"1\" name=\"\"/><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\">"
            "<c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"rId7\"/>"
            "</a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>"
            "</w:body></w:document>";
        auto seriesXml = [](const char* name, const char* color, const char* values) {
            std::string xml = std::string("<c:ser><c:tx><c:strRef><c:strCache><c:pt idx=\"0\"><c:v>") + name
                + "</c:v></c:pt></c:strCache></c:strRef></c:tx><c:spPr><a:solidFill><a:srgbClr val=\"" + color
                + "\"/></a:solidFill></c:spPr><c:cat><c:strRef><c:strCache><c:pt idx=\"0\"><c:v>Row 1</c:v></c:pt>"
                  "<c:pt idx=\"1\"><c:v>Row 2</c:v></c:pt></c:strCache></c:strRef></c:cat><c:val><c:numRef><c:numCache>";
            int index = 0;
            std::istringstream list(values);
            for (std::string value; list >> value; index++) {
                xml += "<c:pt idx=\"" + std::to_string(index) + "\"><c:v>" + value + "</c:v></c:pt>";
            }
            return xml + "</c:numCache></c:numRef></c:val></c:ser>";
        };
        const std::string chartXml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
            "<c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" "
            "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><c:chart><c:plotArea><c:barChart>"
            "<c:barDir val=\"col\"/>" + seriesXml("Column 1", "004586", "9.1 2.4") + seriesXml("Column 2", "ff420e", "3.2 8.8")
            + "</c:barChart></c:plotArea><c:legend><c:legendPos val=\"r\"/></c:legend></c:chart></c:chartSpace>";
        auto writePackage = [&](const std::string& path, const std::string& chartPart) {
            UCZipPackageWriter zip;
            CHECK(zip.Open(path));
            zip.AddEntry("[Content_Types].xml", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument."
                "wordprocessingml.document.main+xml\"/></Types>"));
            zip.AddEntry("_rels/.rels", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
                "officeDocument\" Target=\"word/document.xml\"/></Relationships>"));
            zip.AddEntry("word/_rels/document.xml.rels", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId7\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
                "chart\" Target=\"charts/chart1.xml\"/></Relationships>"));
            zip.AddEntry("word/document.xml", documentXml);
            zip.AddEntry("word/styles.xml", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><w:styles " + wml + ">"
                "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style>"
                "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/>"
                "<w:rPr><w:rFonts w:ascii=\"Liberation Sans;Arial\" w:hAnsi=\"Liberation Sans;Arial\"/><w:b/><w:sz w:val=\"36\"/>"
                "</w:rPr></w:style></w:styles>"));
            zip.AddEntry("word/numbering.xml", std::string(
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><w:numbering " + wml + ">"
                "<w:abstractNum w:abstractNumId=\"1\"><w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"none\"/>"
                "<w:suff w:val=\"nothing\"/><w:lvlText w:val=\"\"/></w:lvl></w:abstractNum>"
                "<w:num w:numId=\"1\"><w:abstractNumId w:val=\"1\"/></w:num></w:numbering>"));
            zip.AddEntry("word/charts/chart1.xml", chartPart);
            CHECK(zip.Finalize());
        };
        writePackage(TmpPath("writer.docx"), chartXml);
        UCRichDocument writer;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(TmpPath("writer.docx"), writer, err), err);
        int rules = 0;
        const RichDocBlock* heading = nullptr;
        const RichTextRun* body = nullptr;
        const RichTextRun* chart = nullptr;
        for (const RichDocBlock& block : writer.blocks) {
            if (block.type == RichBlockType::HorizontalRule) rules++;
            if (block.type == RichBlockType::Heading) heading = &block;
            CHECK_MSG(block.type != RichBlockType::ListItem, "docx: a level without number or bullet makes no list item");
            for (const RichTextRun& run : block.runs) {
                if (run.text == "Body") body = &run;
                if (run.IsTextFrame()) chart = &run;
            }
        }
        CHECK_MSG(rules == 1, "docx: only a border that is drawn is a rule (\"nil\" is none), got " + std::to_string(rules));
        CHECK_MSG(heading && UCRichDocument::ConcatenateRunText(heading->runs) == "A heading",
                  "docx: the heading in a silent numbering is a heading");
        if (heading) {
            CHECK_MSG(heading->paragraphFontFamily == "Liberation Sans" && Near(heading->paragraphFontSizePt, 18.0f),
                      "docx: ...in its style's font and size, the first of the names: \"" + heading->paragraphFontFamily
                      + "\" " + std::to_string(heading->paragraphFontSizePt));
            CHECK_MSG(Near(heading->firstLineIndentPt, -21.6f), "docx: ...its first line hanging 21.6 pt");
        }
        CHECK_MSG(body && body->fontFamily == "Open Sans", "docx: a run's font is the first of its names, got \""
                  + (body ? body->fontFamily : std::string()) + "\"");
        CHECK_MSG(chart && chart->imageWrap == RichTextRun::ImageWrap::Inline && Near(chart->imageWidthPt, 300.0f)
                  && Near(chart->imageHeightPt, 150.0f), "docx: the chart stands in its line, 300 x 150 pt");
        if (chart && chart->frameIndex < static_cast<int>(writer.frames.size())) {
            const RichTextFrame& frame = writer.frames[static_cast<size_t>(chart->frameIndex)];
            CHECK_MSG(frame.shapes.size() == 1 && frame.shapes[0].kind == RichShape::Kind::Group, "docx: ...drawn as a group of shapes");
            if (frame.shapes.size() == 1) {
                // Two series of two values: four columns, in the series' colours, the 9.1 the tallest.
                int blue = 0, red = 0;
                float tallest = 0.0f, shortest = 1e9f;
                std::string words;
                for (const RichShape& shape : frame.shapes[0].children) {
                    if (shape.kind == RichShape::Kind::Rectangle && shape.heightPt > 8.0f && !shape.fillColor.empty()) {
                        if (Lower(shape.fillColor) == "#004586") blue++;
                        if (Lower(shape.fillColor) == "#ff420e") red++;
                        tallest = std::max(tallest, shape.heightPt);
                        shortest = std::min(shortest, shape.heightPt);
                    }
                    if (shape.textFrame >= 0 && shape.textFrame < static_cast<int>(writer.frames.size())) {
                        for (const RichDocBlock& block : writer.frames[static_cast<size_t>(shape.textFrame)].blocks) {
                            words += UCRichDocument::ConcatenateRunText(block.runs) + "|";
                        }
                    }
                }
                CHECK_MSG(blue == 2 && red == 2, "docx: ...two columns for each of its two series, got " + std::to_string(blue)
                          + " and " + std::to_string(red));
                CHECK_MSG(tallest > 0.0f && std::abs(shortest / tallest - 2.4f / 9.1f) < 0.02f,
                          "docx: ...as tall as their values: " + std::to_string(shortest) + " and " + std::to_string(tallest));
                CHECK_MSG(words.find("Row 1|") != std::string::npos && words.find("Column 2|") != std::string::npos
                          && words.find("10|") != std::string::npos, "docx: ...with its categories, legend and axis values: " + words);
            }
        }
        // The other kinds: bars lying down, columns one on the other, a pie.
        {
            auto shapesOf = [&](const std::string& name, const std::string& plot) {
                const std::string part =
                    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" "
                    "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><c:chart><c:plotArea>" + plot
                    + "</c:plotArea><c:legend><c:legendPos val=\"r\"/></c:legend></c:chart></c:chartSpace>";
                writePackage(TmpPath("writer-" + name + ".docx"), part);
                UCRichDocument read;
                std::string error;
                CHECK_MSG(UCWordDocumentIO::Load(TmpPath("writer-" + name + ".docx"), read, error), error);
                std::vector<RichShape> shapes;
                for (const RichDocBlock& block : read.blocks) {
                    for (const RichTextRun& run : block.runs) {
                        const RichTextFrame* frame = run.IsTextFrame() ? read.FrameFor(run) : nullptr;
                        if (frame && frame->shapes.size() == 1) shapes = frame->shapes[0].children;
                    }
                }
                return shapes;
            };
            const std::string two = seriesXml("Column 1", "004586", "9.1 2.4") + seriesXml("Column 2", "ff420e", "3.2 8.8");
            // Lying down: a bar is as long as its value, across the chart.
            float longest = 0.0f, thickest = 0.0f;
            for (const RichShape& shape : shapesOf("bar", "<c:barChart><c:barDir val=\"bar\"/><c:grouping val=\"clustered\"/>"
                                                          + two + "</c:barChart>")) {
                if (shape.kind != RichShape::Kind::Rectangle || Lower(shape.fillColor) != "#004586" || shape.widthPt <= 8.0f) continue;
                longest = std::max(longest, shape.widthPt);
                thickest = std::max(thickest, shape.heightPt);
            }
            CHECK_MSG(longest > 100.0f && thickest > 0.0f && thickest < 40.0f,
                      "docx: a bar chart's bars lie down: " + std::to_string(longest) + " long, " + std::to_string(thickest) + " thick");
            // Stacked: the second series stands on the first, in the same column.
            float blueTop = -1.0f, redBottom = -1.0f, blueLeft = -1.0f, redLeft = -2.0f;
            for (const RichShape& shape : shapesOf("stacked", "<c:barChart><c:barDir val=\"col\"/><c:grouping val=\"stacked\"/>"
                                                              + two + "</c:barChart>")) {
                if (shape.kind != RichShape::Kind::Rectangle || shape.heightPt <= 8.0f || shape.fillColor.empty()) continue;
                if (Lower(shape.fillColor) == "#004586" && blueTop < 0.0f) { blueTop = shape.yPt; blueLeft = shape.xPt; }
                if (Lower(shape.fillColor) == "#ff420e" && redBottom < 0.0f) { redBottom = shape.yPt + shape.heightPt; redLeft = shape.xPt; }
            }
            CHECK_MSG(Near(blueTop, redBottom) && Near(blueLeft, redLeft),
                      "docx: stacked columns stand one on the other: " + std::to_string(redBottom) + " on " + std::to_string(blueTop));
            // A pie: a slice for each value of its first series, 9.1 of 11.5 more than half the round.
            int slices = 0, curves = 0;
            for (const RichShape& shape : shapesOf("pie", "<c:pieChart><c:varyColors val=\"1\"/>"
                                                          + seriesXml("Column 1", "004586", "9.1 2.4") + "</c:pieChart>")) {
                if (shape.kind != RichShape::Kind::Path) continue;
                slices++;
                int arcs = 0;
                for (const RichShape::PathPoint& point : shape.path) arcs += point.op == RichShape::PathPoint::Op::Curve ? 1 : 0;
                curves = std::max(curves, arcs);
            }
            CHECK_MSG(slices == 2 && curves == 4, "docx: a pie's slices, the larger of four arcs: " + std::to_string(slices)
                      + " slices, " + std::to_string(curves) + " arcs");
            // A scatter chart: each point over its own x, on an axis of
            // values - (1, 2), (2, 4) and (10, 8), the last far to the right.
            auto points = [](const char* tag, const char* values) {
                std::string xml = std::string("<") + tag + "><c:numRef><c:numCache>";
                int index = 0;
                std::istringstream list(values);
                for (std::string value; list >> value; index++) {
                    xml += "<c:pt idx=\"" + std::to_string(index) + "\"><c:v>" + value + "</c:v></c:pt>";
                }
                return xml + "</c:numCache></c:numRef></" + tag + ">";
            };
            std::vector<float> markX, markY;
            int joins = 0;
            std::string scatterWords;
            for (const RichShape& shape : shapesOf("scatter", "<c:scatterChart><c:scatterStyle val=\"lineMarker\"/><c:ser>"
                     "<c:spPr><a:ln><a:solidFill><a:srgbClr val=\"004586\"/></a:solidFill></a:ln></c:spPr>"
                     + points("c:xVal", "1 2 10") + points("c:yVal", "2 4 8") + "</c:ser></c:scatterChart>"
                     "<c:valAx><c:scaling/><c:axPos val=\"b\"/></c:valAx><c:valAx><c:scaling/><c:axPos val=\"l\"/></c:valAx>")) {
                if (shape.kind == RichShape::Kind::Ellipse) {
                    markX.push_back(shape.xPt + shape.widthPt * 0.5f);
                    markY.push_back(shape.yPt + shape.heightPt * 0.5f);
                }
                if (shape.kind == RichShape::Kind::Path && Lower(shape.lineColor) == "#004586") joins += static_cast<int>(shape.path.size());
            }
            {
                // Every kind keeps its data through a DOCX and an ODT of our own.
                struct Case { const char* name; RichChart::Kind kind; bool stacked; const char* ext; };
                for (const Case& one : {Case{"bar", RichChart::Kind::Bar, false, ".docx"}, Case{"stacked", RichChart::Kind::Column, true, ".docx"},
                                        Case{"pie", RichChart::Kind::Pie, false, ".docx"}, Case{"scatter", RichChart::Kind::Scatter, false, ".docx"},
                                        Case{"bar", RichChart::Kind::Bar, false, ".odt"}, Case{"stacked", RichChart::Kind::Column, true, ".odt"},
                                        Case{"pie", RichChart::Kind::Pie, false, ".odt"}, Case{"scatter", RichChart::Kind::Scatter, false, ".odt"}}) {
                    UCRichDocument read, again;
                    std::string error;
                    const std::string saved = TmpPath(std::string("writer-") + one.name + "-saved" + one.ext);
                    CHECK_MSG(UCWordDocumentIO::Load(TmpPath(std::string("writer-") + one.name + ".docx"), read, error)
                                  && UCWordDocumentIO::Save(saved, read, error) && UCWordDocumentIO::Load(saved, again, error), error);
                    const RichChart* before = nullptr;
                    const RichChart* after = nullptr;
                    for (const RichTextFrame& frame : read.frames) if (frame.chart.IsChart()) before = &frame.chart;
                    for (const RichTextFrame& frame : again.frames) if (frame.chart.IsChart()) after = &frame.chart;
                    bool same = before && after && before->kind == one.kind && after->kind == one.kind
                             && after->stacked == one.stacked && before->series.size() == after->series.size();
                    for (size_t s = 0; same && s < before->series.size(); s++) {
                        same = before->series[s].values == after->series[s].values
                            && before->series[s].xValues == after->series[s].xValues
                            && before->series[s].joined == after->series[s].joined
                            && before->series[s].marked == after->series[s].marked;
                    }
                    same = same && before->categories == after->categories && before->legend == after->legend;
                    for (size_t s = 0; same && s < before->series.size(); s++) {
                        same = before->series[s].name == after->series[s].name
                            && Lower(before->series[s].color) == Lower(after->series[s].color);
                    }
                    CHECK_MSG(same, std::string("a ") + one.name + " chart keeps its kind and data when saved as " + one.ext);
                    // ...and is still drawn shapes too, for whoever has no chart engine.
                    bool shapes = false;
                    for (const RichTextFrame& frame : again.frames) shapes = shapes || (frame.chart.IsChart() && frame.IsDrawing());
                    CHECK_MSG(shapes, std::string("...and is held as shapes beside it (") + one.name + one.ext + ")");
                }
            }
            CHECK_MSG(markX.size() == 3 && joins == 3, "docx: a scatter chart's three points, marked and joined: "
                      + std::to_string(markX.size()) + " marks, " + std::to_string(joins) + " joined");
            if (markX.size() == 3) {
                // Along a value axis the third point is eight times as far
                // from the second as the second from the first (over
                // categories they would be evenly spaced).
                const float firstGap = markX[1] - markX[0], secondGap = markX[2] - markX[1];
                CHECK_MSG(firstGap > 1.0f && std::abs(secondGap / firstGap - 8.0f) < 0.1f,
                          "docx: ...each over its own x: " + std::to_string(firstGap) + " and " + std::to_string(secondGap));
                CHECK_MSG(std::abs((markY[0] - markY[1]) / (markY[1] - markY[2]) - 0.5f) < 0.02f, "docx: ...and at its value's height");
            }

            // Radar, bubble and stock charts, and smoothed lines: read from
            // DOCX as what they are, and kept through DOCX and ODT.
            {
                auto chartOf = [&](const std::string& name, const std::string& plot) {
                    const std::string part =
                        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                        "<c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" "
                        "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><c:chart><c:plotArea>" + plot
                        + "</c:plotArea><c:legend><c:legendPos val=\"r\"/></c:legend></c:chart></c:chartSpace>";
                    writePackage(TmpPath("kind-" + name + ".docx"), part);
                    auto document = std::make_shared<UCRichDocument>();
                    std::string error;
                    CHECK_MSG(UCWordDocumentIO::Load(TmpPath("kind-" + name + ".docx"), *document, error), error);
                    return document;
                };
                auto chartIn = [](const UCRichDocument& document) -> const RichChart* {
                    for (const RichTextFrame& frame : document.frames) if (frame.chart.IsChart()) return &frame.chart;
                    return nullptr;
                };
                auto sameData = [](const RichChart& a, const RichChart& b) {
                    if (a.kind != b.kind || a.filled != b.filled || a.series.size() != b.series.size() || a.categories != b.categories) return false;
                    for (size_t s = 0; s < a.series.size(); s++) {
                        if (a.series[s].name != b.series[s].name || a.series[s].values != b.series[s].values
                            || a.series[s].xValues != b.series[s].xValues || a.series[s].sizes != b.series[s].sizes
                            || a.series[s].smooth != b.series[s].smooth) return false;
                    }
                    return true;
                };
                auto keeps = [&](const std::string& name, const UCRichDocument& document) {
                    const RichChart* before = chartIn(document);
                    for (const char* ext : {".docx", ".odt"}) {
                        const std::string saved = TmpPath("kind-" + name + "-saved" + ext);
                        UCRichDocument again;
                        std::string error;
                        CHECK_MSG(UCWordDocumentIO::Save(saved, document, error) && UCWordDocumentIO::Load(saved, again, error), error);
                        const RichChart* after = chartIn(again);
                        CHECK_MSG(before && after && sameData(*before, *after), "a " + name + " chart keeps its kind and data when saved as " + ext);
                    }
                };
                const std::string two = seriesXml("Column 1", "004586", "9.1 2.4 5.5") + seriesXml("Column 2", "ff420e", "3.2 8.8 1.5");

                auto radar = chartOf("radar", "<c:radarChart><c:radarStyle val=\"filled\"/>" + two + "</c:radarChart>");
                const RichChart* web = chartIn(*radar);
                CHECK_MSG(web && web->kind == RichChart::Kind::Radar && web->filled && web->series.size() == 2
                              && web->series[1].values == std::vector<double>({3.2, 8.8, 1.5}), "docx: a radar chart is read as one, filled");
                keeps("radar", *radar);

                auto bubble = chartOf("bubble", "<c:bubbleChart><c:ser><c:tx><c:v>Sizes</c:v></c:tx>" + points("c:xVal", "1 2 10")
                                      + points("c:yVal", "2 4 8") + points("c:bubbleSize", "5 20 10") + "</c:ser></c:bubbleChart>");
                const RichChart* bubbles = chartIn(*bubble);
                CHECK_MSG(bubbles && bubbles->kind == RichChart::Kind::Bubble && bubbles->series.size() == 1
                              && bubbles->series[0].xValues == std::vector<double>({1.0, 2.0, 10.0})
                              && bubbles->series[0].values == std::vector<double>({2.0, 4.0, 8.0})
                              && bubbles->series[0].sizes == std::vector<double>({5.0, 20.0, 10.0})
                              && !bubbles->series[0].joined, "docx: a bubble chart's points have their x, y and size");
                keeps("bubble", *bubble);

                auto stock = chartOf("stock", "<c:stockChart>" + seriesXml("Open", "000000", "10 12") + seriesXml("High", "000000", "15 14")
                                     + seriesXml("Low", "000000", "8 11") + seriesXml("Close", "000000", "12 13") + "</c:stockChart>");
                const RichChart* prices = chartIn(*stock);
                CHECK_MSG(prices && prices->kind == RichChart::Kind::Stock && prices->series.size() == 4
                              && prices->series[1].name == "High" && prices->series[1].values == std::vector<double>({15.0, 14.0})
                              && prices->series[2].name == "Low" && prices->series[3].values == std::vector<double>({12.0, 13.0}),
                          "docx: a stock chart's open, high, low and close");
                keeps("stock", *stock);
                {
                    // In ODF the series run open, low, high, close.
                    std::string error, content;
                    UCZipPackageReader zip;
                    const bool opened = zip.Open(TmpPath("kind-stock-saved.odt")) && zip.ReadEntry("Object 1/content.xml", content);
                    const size_t lowAt = content.find("<text:p>Low</text:p>"), highAt = content.find("<text:p>High</text:p>");
                    CHECK_MSG(opened && content.find("chart:class=\"chart:stock\"") != std::string::npos
                                  && lowAt != std::string::npos && lowAt < highAt, "odt: a stock chart is written in ODF's order (low before high)");
                }

                auto smooth = chartOf("smooth", "<c:scatterChart><c:scatterStyle val=\"smoothMarker\"/><c:ser>" + points("c:xVal", "1 2 10")
                                      + points("c:yVal", "2 4 8") + "<c:smooth val=\"1\"/></c:ser><c:ser>" + points("c:xVal", "1 2 10")
                                      + points("c:yVal", "3 1 2") + "<c:smooth val=\"0\"/></c:ser></c:scatterChart>");
                const RichChart* curve = chartIn(*smooth);
                CHECK_MSG(curve && curve->kind == RichChart::Kind::Scatter && curve->series.size() == 2 && curve->series[0].smooth
                              && !curve->series[1].smooth, "docx: c:smooth makes a scatter series a curve, each series for itself");
                {
                    std::string error;
                    UCRichDocument again;
                    CHECK_MSG(UCWordDocumentIO::Save(TmpPath("kind-smooth-saved.docx"), *smooth, error)
                                  && UCWordDocumentIO::Load(TmpPath("kind-smooth-saved.docx"), again, error), error);
                    const RichChart* kept = chartIn(again);
                    CHECK_MSG(kept && kept->series.size() == 2 && kept->series[0].smooth && !kept->series[1].smooth,
                              "saved as docx: each series' smoothing is kept");
                    // (ODF smooths a chart's lines together: one curved series makes them all curves.)
                    UCRichDocument viaOdt;
                    CHECK_MSG(UCWordDocumentIO::Save(TmpPath("kind-smooth-saved.odt"), *smooth, error)
                                  && UCWordDocumentIO::Load(TmpPath("kind-smooth-saved.odt"), viaOdt, error), error);
                    const RichChart* odt = chartIn(viaOdt);
                    CHECK_MSG(odt && odt->series.size() == 2 && odt->series[0].smooth, "saved as odt: the chart's lines are curves");
                }
            }
        }

        // The chart's data is in its frame, for the view's chart engine.
        if (chart && chart->frameIndex < static_cast<int>(writer.frames.size())) {
            const RichChart& data = writer.frames[static_cast<size_t>(chart->frameIndex)].chart;
            CHECK_MSG(data.kind == RichChart::Kind::Column && !data.stacked && data.legend, "docx: the chart's data: columns with a legend");
            CHECK_MSG(data.categories == std::vector<std::string>({"Row 1", "Row 2"}), "docx: ...its categories");
            CHECK_MSG(data.series.size() == 2 && data.series[0].name == "Column 1" && Lower(data.series[0].color) == "#004586"
                          && data.series[0].values == std::vector<double>({9.1, 2.4})
                          && data.series[1].values == std::vector<double>({3.2, 8.8}), "docx: ...its series' names, colours and values");
        }

        // Saved and read again, the chart is still a chart: a chart part of
        // its own in DOCX, a chart object of its own in ODT.
        for (const char* ext : {"docx", "odt"}) {
            const std::string path = TmpPath(std::string("writer-saved.") + ext);
            CHECK_MSG(UCWordDocumentIO::Save(path, writer, err), err);
            UCRichDocument again;
            CHECK_MSG(UCWordDocumentIO::Load(path, again, err), err);
            bool drawing = false;
            const RichChart* kept = nullptr;
            for (const RichDocBlock& block : again.blocks) {
                for (const RichTextRun& run : block.runs) {
                    drawing = drawing || run.IsTextFrame();
                    if (const RichTextFrame* frame = run.IsTextFrame() ? again.FrameFor(run) : nullptr) {
                        if (frame->chart.IsChart()) kept = &frame->chart;
                    }
                }
            }
            {
                CHECK_MSG(kept && kept->kind == RichChart::Kind::Column && kept->legend && kept->series.size() == 2
                              && kept->categories.size() == 2 && kept->series[1].name == "Column 2"
                              && kept->series[0].values == std::vector<double>({9.1, 2.4})
                              && Lower(kept->series[1].color) == "#ff420e", std::string("saved as ") + ext + ": the chart is a chart, with its data");
            }
            CHECK_MSG(drawing, std::string("saved as ") + ext + ": the chart is kept as a drawing");
            CHECK_MSG(again.ToPlainText().find("Row 2") != std::string::npos, std::string("saved as ") + ext + ": ...with its words");
        }
    }

    // ===== WRITER'S OWN CHART OBJECT =====
    // word-chart.odt is a document with a column chart saved by LibreOffice
    // Writer: the chart is an object of its own in the package ("Object
    // 2/content.xml"), with a replacement picture beside it.
#ifdef WORDTEST_FIXTURE_DIR
    {
        UCRichDocument doc;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(std::string(WORDTEST_FIXTURE_DIR) + "/word-chart.odt", doc, err), err);
        const RichChart* chart = nullptr;
        const RichTextRun* at = nullptr;
        int pictures = 0;
        for (const RichDocBlock& block : doc.blocks) {
            pictures += block.type == RichBlockType::Image ? 1 : 0;
            for (const RichTextRun& run : block.runs) {
                pictures += run.IsInlineImage() && !run.IsTextFrame() ? 1 : 0;
                const RichTextFrame* frame = run.IsTextFrame() ? doc.FrameFor(run) : nullptr;
                if (frame && frame->chart.IsChart()) { chart = &frame->chart; at = &run; }
            }
        }
        CHECK_MSG(chart && chart->kind == RichChart::Kind::Column && chart->legend, "odt: Writer's chart object is read as a chart");
        CHECK_MSG(pictures == 0, "odt: ...not as its replacement picture");
        if (chart) {
            CHECK_MSG(chart->categories == std::vector<std::string>({"Row 1", "Row 2"}), "odt: ...its categories, from the chart's table");
            CHECK_MSG(chart->series.size() == 2 && chart->series[0].name == "Column 1" && chart->series[1].name == "Column 2"
                          && chart->series[0].values == std::vector<double>({9.1, 2.4})
                          && chart->series[1].values == std::vector<double>({3.2, 8.8}), "odt: ...its series' names and values");
            CHECK_MSG(Lower(chart->series[0].color) == "#004586" && Lower(chart->series[1].color) == "#ff420e",
                      "odt: ...and their colours (" + chart->series[0].color + ", " + chart->series[1].color + ")");
            CHECK_MSG(at && at->imageWidthPt > 100.0f && at->imageHeightPt > 50.0f, "odt: ...in a frame of the object's size");
        }
    }
#endif

    // ===== WRITER'S OWN STOCK AND BUBBLE CHARTS =====
    // word-chart-stock.odt and word-chart-bubble.odt were converted from DOCX
    // by LibreOffice Writer: the stock chart's series still in Word's order
    // (open, high, low, close), the bubble series' values its sizes, standing
    // over its y and then its x.
#ifdef WORDTEST_FIXTURE_DIR
    {
        auto chartOf = [](const std::string& file, UCRichDocument& doc) -> const RichChart* {
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(std::string(WORDTEST_FIXTURE_DIR) + "/" + file, doc, err), err);
            for (const RichTextFrame& frame : doc.frames) if (frame.chart.IsChart()) return &frame.chart;
            return nullptr;
        };
        UCRichDocument stockDoc, bubbleDoc;
        const RichChart* stock = chartOf("word-chart-stock.odt", stockDoc);
        CHECK_MSG(stock && stock->kind == RichChart::Kind::Stock && stock->series.size() == 4, "odt: Writer's stock chart is read as one");
        if (stock && stock->series.size() == 4) {
            CHECK_MSG(stock->series[0].values == std::vector<double>({10.0, 12.0}) && stock->series[1].values == std::vector<double>({15.0, 14.0})
                          && stock->series[2].values == std::vector<double>({8.0, 11.0}) && stock->series[3].values == std::vector<double>({12.0, 13.0}),
                      "odt: ...its open, high, low and close, the high over the low");
            CHECK_MSG(stock->categories == std::vector<std::string>({"Row 1", "Row 2"}), "odt: ...and its categories");
        }
        const RichChart* bubble = chartOf("word-chart-bubble.odt", bubbleDoc);
        CHECK_MSG(bubble && bubble->kind == RichChart::Kind::Bubble && bubble->series.size() == 1, "odt: Writer's bubble chart is read as one");
        if (bubble && bubble->series.size() == 1) {
            CHECK_MSG(bubble->series[0].xValues == std::vector<double>({1.0, 2.0, 10.0})
                          && bubble->series[0].values == std::vector<double>({2.0, 4.0, 8.0})
                          && bubble->series[0].sizes == std::vector<double>({5.0, 20.0, 10.0}), "odt: ...its points' x, y and size");
        }
    }
#endif

    // ===== A .DOC'S FOOTNOTES AND ENDNOTES =====
    // word-notes.doc is word-notes.fodt saved as Word 97 by LibreOffice: two
    // footnotes (the second of two paragraphs) and an endnote.
#ifdef WORDTEST_FIXTURE_DIR
    {
        UCRichDocument doc;
        std::string err;
        CHECK_MSG(UCWordDocumentIO::Load(std::string(WORDTEST_FIXTURE_DIR) + "/word-notes.doc", doc, err), err);
        CHECK_MSG(doc.notes.size() == 3, "doc: two footnotes and an endnote are read");
        if (doc.notes.size() == 3) {
            auto words = [](const RichNote& note) {
                std::string text;
                for (const RichDocBlock& block : note.blocks) text += UCRichDocument::ConcatenateRunText(block.runs) + "|";
                return text;
            };
            CHECK_MSG(doc.notes[0].kind == RichNote::Kind::Footnote && words(doc.notes[0]) == "Source of the first claim.|",
                      "doc: the first footnote's words (" + words(doc.notes[0]) + ")");
            CHECK_MSG(doc.notes[1].kind == RichNote::Kind::Footnote
                          && words(doc.notes[1]) == "Second source, first paragraph.|Second source, second paragraph.|",
                      "doc: a footnote of two paragraphs (" + words(doc.notes[1]) + ")");
            CHECK_MSG(doc.notes[2].kind == RichNote::Kind::Endnote && words(doc.notes[2]) == "Kept for the end of the document.|",
                      "doc: the endnote's words (" + words(doc.notes[2]) + ")");
        }
        // The references stand where the body refers to them, numbered.
        std::string marks;
        std::vector<int> referred;
        for (const RichDocBlock& block : doc.blocks) {
            for (const RichTextRun& run : block.runs) {
                if (run.noteIndex < 0) continue;
                referred.push_back(run.noteIndex);
                marks += run.text + (run.superscript ? "^" : "") + " ";
            }
        }
        CHECK_MSG(referred == std::vector<int>({0, 1, 2}), "doc: one reference to each note, in the body's order");
        CHECK_MSG(marks == "1^ 2^ i^ ", "doc: the references are numbered and set high (" + marks + ")");
        CHECK_MSG(doc.blocks.size() == 2
                      && UCRichDocument::ConcatenateRunText(doc.blocks[0].runs) == "The first claim1 stands here, and a second2 follows it.",
                  "doc: the body's words round the references are whole");

        // Saved as DOCX and ODT the notes go along.
        for (const char* ext : {".docx", ".odt"}) {
            const std::string path = UltraCanvas::PathToUtf8(std::filesystem::temp_directory_path() / (std::string("uc_doc_notes") + ext));
            UCRichDocument again;
            CHECK_MSG(UCWordDocumentIO::Save(path, doc, err) && UCWordDocumentIO::Load(path, again, err), err);
            CHECK_MSG(again.notes.size() == 3 && again.notes[1].blocks.size() == 2
                          && again.notes[2].kind == RichNote::Kind::Endnote,
                      std::string("saved as ") + ext + ": the .doc's notes are kept");
            std::remove(path.c_str());
        }
    }
#endif

    // ===== A regular word in a heading =====
    // A heading is bold of its own: a word set regular in it (notBold) is
    // written as bold off (w:b w:val="0", fo:font-weight="normal") and read
    // back regular, in both formats; the heading's other words stay bold.
    {
        std::cout << "\n--- a regular word in a heading ---\n";
        UCRichDocument doc;
        RichDocBlock heading;
        heading.type = RichBlockType::Heading;
        heading.headingLevel = 2;
        RichTextRun title, regular;
        title.text = "Title ";
        regular.text = "subtitle";
        regular.notBold = true;
        heading.runs = {title, regular};
        RichDocBlock paragraph;
        RichTextRun plain;
        plain.text = "plain";
        paragraph.runs = {plain};
        doc.blocks = {heading, paragraph};
        for (const char* ext : {".docx", ".odt"}) {
            const std::string path = TmpPath(std::string("heading-regular") + ext);
            std::string err;
            UCRichDocument back;
            CHECK_MSG(UCWordDocumentIO::Save(path, doc, err) && UCWordDocumentIO::Load(path, back, err), err);
            const RichTextRun* titleBack = nullptr;
            const RichTextRun* regularBack = nullptr;
            if (!back.blocks.empty() && back.blocks[0].type == RichBlockType::Heading) {
                for (const auto& run : back.blocks[0].runs) {
                    if (run.text == "Title ") titleBack = &run;
                    if (run.text == "subtitle") regularBack = &run;
                }
            }
            CHECK_MSG(regularBack && regularBack->notBold && !regularBack->bold,
                      std::string(ext) + ": the heading's regular word is read back regular");
            CHECK_MSG(titleBack && !titleBack->notBold, std::string(ext) + ": the rest of the heading stays bold");
            bool paragraphRegular = back.blocks.size() >= 2;
            if (paragraphRegular)
                for (const auto& run : back.blocks[1].runs) paragraphRegular = paragraphRegular && !run.notBold;
            CHECK_MSG(paragraphRegular, std::string(ext) + ": a paragraph's text is not marked regular");
            // And once more, unchanged.
            UCRichDocument again;
            CHECK_MSG(UCWordDocumentIO::Save(path, back, err) && UCWordDocumentIO::Load(path, again, err), err);
            bool still = false;
            if (!again.blocks.empty())
                for (const auto& run : again.blocks[0].runs) still = still || (run.text == "subtitle" && run.notBold);
            CHECK_MSG(still, std::string(ext) + ": still regular after a second round trip");
        }
    }

    // ===== A drawn outline's arc (a:arcTo) of an angle no drawing needs =====
    // Each quarter turn is a curve, and the angle - 60000ths of a degree, as
    // many digits as the file likes - had no limit: a file of 1 KB filled the
    // memory, or asked for more curves than an int counts.
    {
        // The outline of a shape with one arc of `swing`, then a line.
        auto outline = [&](const std::string& swing) {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("arc.docx")));
            zip.AddEntry("[Content_Types].xml", std::string("<?xml version=\"1.0\"?>"
                "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument."
                "wordprocessingml.document.main+xml\"/></Types>"));
            zip.AddEntry("_rels/.rels", std::string("<?xml version=\"1.0\"?>"
                "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
                "officeDocument\" Target=\"word/document.xml\"/></Relationships>"));
            zip.AddEntry("word/document.xml", std::string("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""
                " xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\""
                " xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\""
                " xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\">"
                "<w:body><w:p><w:r><w:drawing><wp:inline><wp:extent cx=\"1800000\" cy=\"1800000\"/><wp:docPr id=\"1\" name=\"Arc\"/>"
                "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp>"
                "<wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1800000\" cy=\"1800000\"/></a:xfrm>"
                "<a:custGeom><a:pathLst><a:path w=\"1800000\" h=\"1800000\"><a:moveTo><a:pt x=\"1800000\" y=\"900000\"/></a:moveTo>"
                "<a:arcTo wR=\"900000\" hR=\"900000\" stAng=\"0\" swAng=\"") + swing + "\"/><a:lnTo><a:pt x=\"900000\" y=\"900000\"/></a:lnTo>"
                "<a:close/></a:path></a:pathLst></a:custGeom><a:solidFill><a:srgbClr val=\"FF0000\"/></a:solidFill></wps:spPr>"
                "<wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p></w:body></w:document>");
            CHECK(zip.Finalize());
            UCRichDocument drawn;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(TmpPath("arc.docx"), drawn, err), err);
            return !drawn.frames.empty() && !drawn.frames[0].shapes.empty() ? drawn.frames[0].shapes[0].path
                                                                            : std::vector<RichShape::PathPoint>();
        };
        using Op = RichShape::PathPoint::Op;
        // How many curves the arc has (-1: the line after it is missing), and where it ends.
        auto arc = [&](const std::string& swing, float& x, float& y) {
            const std::vector<RichShape::PathPoint> path = outline(swing);
            int curves = 0;
            bool line = false;
            for (const RichShape::PathPoint& point : path) {
                if (point.op == Op::Curve) { ++curves; x = point.x; y = point.y; }
                line = line || (point.op == Op::Line && std::abs(point.x - 0.5f) < 0.001f && std::abs(point.y - 0.5f) < 0.001f);
            }
            return line ? curves : -1;
        };
        auto check = [&](const std::string& swing, int curves, const std::string& sameEndAs) {
            float x = -1.0f, y = -1.0f, endX = -2.0f, endY = -2.0f;
            const int drawn = arc(swing, x, y);
            arc(sameEndAs, endX, endY);
            CHECK_MSG(drawn == curves, "docx: an arc of " + swing + ": " + std::to_string(drawn) + " curves, not " + std::to_string(curves));
            CHECK_MSG(std::abs(x - endX) < 0.001f && std::abs(y - endY) < 0.001f,
                      "docx: an arc of " + swing + " ends at " + std::to_string(x) + ", " + std::to_string(y) + ", where "
                      + sameEndAs + " ends at " + std::to_string(endX) + ", " + std::to_string(endY));
        };
        check("5400000", 1, "5400000");               // 90 degrees: one quarter turn
        check("-16200000", 3, "-16200000");           // 270 back
        check("24000000", 5, "2400000");              // 400: as the file says
        check("5400005400000", 5, "5400000");         // 250000 turns and 90 degrees: once round, and 90
        check("-5400005400000", 5, "-5400000");       // and the other way round
        check("9000000000000000000", 7, "14400000");  // more quarter turns than an int counts, and 240 degrees
    }

    // ===== Damaged files: a few bytes that ask for more than there is =====
    // The inputs are seeds of the fuzz targets (Tests/Fuzz/corpus/docx, doc
    // and odt, README.md there says what each one did), which run them under
    // the sanitizers; here it is what the document still says that counts.
#ifdef WORDTEST_FIXTURE_DIR
    {
        auto seed = [&](const std::string& name, const std::string& format) {
            std::ifstream in(PathFromUtf8(std::string(WORDTEST_FIXTURE_DIR) + "/../Fuzz/corpus/" + format + "/" + name),
                             std::ios::binary);
            const std::string input((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            CHECK_MSG(!input.empty(), "cannot read the seed " + name);
            const std::string path = TmpPath("damaged." + format);
            if (format != "doc") {
                UCZipPackageWriter zip;
                CHECK(zip.Open(path));
                for (const auto& part : UltraCanvasFuzz::SplitFuzzParts(input, format == "odt" ? "content.xml" : "word/document.xml")) {
                    zip.AddEntry(part.name, std::string(part.content));
                }
                CHECK(zip.Finalize());
            } else {
                UCCompoundFileWriter container;
                for (const auto& part : UltraCanvasFuzz::SplitFuzzParts(input, "WordDocument")) {
                    CHECK(container.AddStream(part.name, std::vector<uint8_t>(part.content.begin(), part.content.end())));
                }
                const std::vector<uint8_t> bytes = container.Build();
                WriteFile(path, bytes.data(), bytes.size());
            }
            UCRichDocument document;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::Load(path, document, err), name + ": " + err);
            return document;
        };

        // A list level is one of Word's nine: the exporters indent by it.
        UCRichDocument list = seed("list-level-out-of-range.parts", "docx");
        CHECK(list.blocks.size() == 3);
        if (list.blocks.size() == 3) {
            CHECK(list.blocks[0].listLevel == 8 && list.blocks[1].listLevel == 0 && list.blocks[2].listLevel == 1);
        }
        CHECK(list.ToMarkdown().find("one in") != std::string::npos);

        // Spans of 2147483647 columns, two in a row.
        UCRichDocument table = seed("column-span-of-millions.parts", "docx");
        CHECK(table.blocks.size() == 1 && table.blocks[0].type == RichBlockType::Table);
        if (table.blocks.size() == 1) {
            const RichTableGrid grid = BuildTableGrid(table.blocks[0]);
            CHECK(grid.rowCount == 2 && grid.columnCount == 2 * kRichTableMaxColumnSpan);
            int row = -1, column = -1;
            CHECK(grid.OriginOf(1, 1, row, column) && row == 1 && column == kRichTableMaxColumnSpan);
        }

        // Each of these .doc files begins with the same two paragraphs.
        for (const char* name : {"characters-past-the-file.streams", "runs-past-the-page.streams",
                                 "styles-based-on-each-other.streams", "groups-in-groups.streams",
                                 "corners-far-apart.streams"}) {
            const std::string text = seed(name, "doc").ToPlainText();
            CHECK_MSG(text.find("Hello") != std::string::npos && text.find("World") != std::string::npos,
                      std::string(name) + " reads \"" + text.substr(0, 60) + "\"");
        }
        // 12000 fields inside one another, none of them ended: what they show is text.
        CHECK(seed("fields-in-fields.streams", "doc").ToPlainText().find("Hello " + std::string(12000, 'x')) != std::string::npos);
        // A group of groups: as many shapes as the file could draw, not 8^14.
        const UCRichDocument groups = seed("groups-in-groups.streams", "doc");
        CHECK(groups.frames.size() == 1 && !groups.frames[0].shapes.empty());
        // 1500 notes, and the text of every other one is the whole story: the
        // first have it.
        const UCRichDocument notes = seed("notes-share-a-story.streams", "doc");
        CHECK(notes.notes.size() == 1500);
        size_t noteText = 0;
        for (const RichNote& note : notes.notes) {
            for (const RichDocBlock& block : note.blocks) noteText += UCRichDocument::ConcatenateRunText(block.runs).size();
        }
        CHECK_MSG(noteText >= 15000 && noteText <= 16 * (15000 + 2000), "the notes hold " + std::to_string(noteText) + " characters");

        // OpenDocument: as many spaces as Writer makes of one element.
        CHECK(UCRichDocument::ConcatenateRunText(seed("spaces-by-the-billion.parts", "odt").blocks.at(0).runs)
              == "a" + std::string(65535, ' ') + "b");
        // Levels of a list style that no list has; and a list that starts at
        // the last number there is, where its other items stay.
        const UCRichDocument levels = seed("list-level-out-of-range.parts", "odt");
        CHECK(levels.blocks.size() == 2 && RichDocOrderedItemNumber(levels.blocks, 1) == 2);
        const UCRichDocument last = seed("list-past-the-last-number.parts", "odt");
        CHECK(last.blocks.size() == 3);
        for (size_t i = 0; i < last.blocks.size(); ++i) {
            CHECK(RichDocOrderedItemNumber(last.blocks, i) == std::numeric_limits<int>::max());
        }
        // A series of cells that no table has is left out, and the chart has
        // the other one.
        for (const char* name : {"chart-cell-in-row-zero.parts", "chart-cell-past-any-sheet.parts", "chart-range-of-millions.parts"}) {
            const UCRichDocument charted = seed(name, "odt");
            const RichTextFrame* chart = nullptr;
            for (const RichTextFrame& frame : charted.frames) {
                if (frame.chart.kind != RichChart::Kind::NoChart) chart = &frame;
            }
            CHECK_MSG(chart && !chart->chart.series.empty() && chart->chart.series[0].values == (std::vector<double>{1, 3, 5}),
                      std::string(name) + " has no chart of its first series");
            CHECK(charted.ToPlainText().find("Before") != std::string::npos);
        }
        // An axis whose step is lost in the size of its numbers, and a pile of
        // columns higher than a number can be: each a chart of a few shapes.
        for (const char* name : {"chart-axis-past-counting.parts", "chart-sum-past-a-double.parts"}) {
            const UCRichDocument charted = seed(name, "odt");
            const auto drawn = std::find_if(charted.frames.begin(), charted.frames.end(), [](const RichTextFrame& frame) {
                return frame.chart.kind != RichChart::Kind::NoChart;
            });
            CHECK_MSG(drawn != charted.frames.end() && drawn->shapes.size() == 1 && !drawn->shapes[0].children.empty()
                      && charted.frames.size() < 100, std::string(name) + " has " + std::to_string(charted.frames.size()) + " frames");
        }
    }
#endif

    // What a .docx says once and many parts of the document have a copy of.
    {
        auto read = [&](const std::string& body, const std::vector<std::pair<std::string, std::string>>& parts,
                        bool opens = true) {
            const std::string ns = " xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""
                                   " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("repeated.docx")));
            zip.AddEntry("word/document.xml", "<w:document" + ns + "><w:body>" + body + "</w:body></w:document>");
            for (const auto& [name, content] : parts) {
                const size_t root = content.find("<w:hdr>");
                zip.AddEntry(name, root == std::string::npos ? content : "<w:hdr" + ns + content.substr(root + 6));
            }
            CHECK(zip.Finalize());
            UCRichDocument document;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::LoadDocx(TmpPath("repeated.docx"), document, err) == opens, err);
            CHECK(opens || !err.empty());
            return document;
        };
        auto repeated = [](const std::string& text, int count) {
            std::string out;
            for (int i = 0; i < count; ++i) out += text;
            return out;
        };
        const std::string rels = "word/_rels/document.xml.rels";
        const std::string run = "<w:r><w:t>x</w:t></w:r>";

        // A link's target is in every run of the link: a usual one, one that
        // is long, and one of a length no program follows.
        for (const size_t length : {size_t{40}, size_t{8000}, size_t{100000}}) {
            const std::string target = "https://example.org/" + std::string(length, 'a');
            const UCRichDocument linked = read("<w:p><w:hyperlink r:id=\"l\">" + run + "</w:hyperlink></w:p>",
                {{rels, "<Relationships><Relationship Id=\"l\" Type=\"/hyperlink\" TargetMode=\"External\" Target=\"" + target + "\"/></Relationships>"}});
            CHECK(linked.blocks.size() == 1 && linked.blocks[0].runs.size() == 1);
            if (linked.blocks.size() != 1 || linked.blocks[0].runs.size() != 1) continue;
            CHECK(linked.blocks[0].runs[0].text == "x");
            CHECK_MSG(linked.blocks[0].runs[0].linkTarget == (length < 10000 ? target : std::string()),
                      "docx: a link of " + std::to_string(length) + " characters has a target of "
                      + std::to_string(linked.blocks[0].runs[0].linkTarget.size()));
        }

        // Tables in tables: 30 are read whole, and of 160 the outer 40, for
        // the stack is a thread's. tinyxml2 reads 500 elements deep, before
        // version 10 (Ubuntu 22.04) 100: there the 160 are no XML it reads,
        // and the document is refused with a message.
        for (const int depth : {5, 30, 160}) {
            const int elements = 3 * depth + 5;      // and document, body, p, r and t
            const bool opens = elements < TINYXML2_MAX_ELEMENT_DEPTH;
            CHECK(opens || depth == 160);
            const UCRichDocument nested = read(repeated("<w:tbl><w:tr><w:tc>", depth) + "<w:p>" + run + "</w:p>"
                                               + repeated("</w:tc></w:tr></w:tbl>", depth), {}, opens);
            if (!opens) continue;
            CHECK(nested.blocks.size() == 1 && nested.blocks[0].type == RichBlockType::Table);
            CHECK_MSG(static_cast<int>(nested.frames.size()) == std::min(depth, 40) - 1,
                      "docx: " + std::to_string(depth) + " tables in one another are " + std::to_string(nested.frames.size() + 1));
        }

        // A text of nothing but spaces, each kept (it took time by their square).
        const UCRichDocument spaces = read("<w:p><w:r><w:t xml:space=\"preserve\">" + std::string(1000000, ' ') + "</w:t></w:r></w:p>", {});
        CHECK(spaces.blocks.size() == 1 && UCRichDocument::ConcatenateRunText(spaces.blocks[0].runs) == std::string(1000000, ' '));

        // Every section has a copy of the header it inherits: of a usual one
        // each does, of one of thousands of paragraphs as many as there is room for.
        for (const int paragraphs : {2, 3000}) {
            const int sections = paragraphs == 2 ? 300 : 1000;
            const UCRichDocument sectioned = read(
                "<w:p><w:pPr><w:sectPr><w:headerReference w:type=\"default\" r:id=\"h\"/></w:sectPr></w:pPr>" + run + "</w:p>"
                "<w:p><w:pPr><w:sectPr><w:headerReference w:type=\"default\" r:id=\"h\"/></w:sectPr></w:pPr>" + run + "</w:p>"
                + repeated("<w:p><w:pPr><w:sectPr/></w:pPr>" + run + "</w:p>", sections - 2),
                {{rels, "<Relationships><Relationship Id=\"h\" Type=\"/header\" Target=\"header1.xml\"/></Relationships>"},
                 {"word/header1.xml", "<w:hdr>" + repeated("<w:p>" + run + "</w:p>", paragraphs) + "</w:hdr>"}});
            CHECK(static_cast<int>(sectioned.blocks.size()) == sections);
            size_t size = 0, own = 0;
            for (const RichDocBlock& block : sectioned.blocks) {
                if (!block.sectionStart || block.section.furniture < 0) continue;
                const RichSectionFurniture& furniture = sectioned.sectionFurniture[static_cast<size_t>(block.section.furniture)];
                CHECK(static_cast<int>(furniture.pages.header.size()) == paragraphs);
                size += WordFormatInternal::ApproximateSize(furniture.pages);
                ++own;
            }
            CHECK_MSG(size <= WordFormatInternal::kMaxFurnitureBytes, "docx: the sections' headers take " + std::to_string(size) + " bytes");
            CHECK_MSG(paragraphs == 2 ? own == static_cast<size_t>(sections) - 1 : own > 10,
                      "docx: " + std::to_string(own) + " sections of " + std::to_string(sections) + " have their header");
        }
    }

    // What an .odt says once and many parts of the document have a copy of,
    // and what it holds inside one another.
    {
        auto read = [&](const std::string& body, const std::string& styles = "", const std::string& object = "",
                        bool opens = true) {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("repeated.odt")));
            zip.AddEntry("content.xml", "<office:document-content><office:automatic-styles>" + styles
                         + "</office:automatic-styles><office:body><office:text>" + body + "</office:text></office:body></office:document-content>");
            if (!object.empty()) zip.AddEntry("Object 1/content.xml", object);
            CHECK(zip.Finalize());
            UCRichDocument document;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::LoadOdt(TmpPath("repeated.odt"), document, err) == opens, err);
            CHECK(opens || !err.empty());
            return document;
        };
        auto repeated = [](const std::string& text, int count) {
            std::string out;
            for (int i = 0; i < count; ++i) out += text;
            return out;
        };

        // A link's target is in every run of the link, a style's font and
        // colour in every run of the style: a usual one, a long one, and one
        // of a length that is none.
        for (const size_t length : {size_t{40}, size_t{900}, size_t{100000}}) {
            const std::string name(length, 'a');
            const UCRichDocument styled = read("<text:p><text:a xlink:href=\"https://example.org/" + name + "\"><text:span text:style-name=\"T\">x</text:span></text:a></text:p>",
                "<style:style style:name=\"T\" style:family=\"text\"><style:text-properties fo:font-family=\"" + name + "\"/></style:style>");
            CHECK(styled.blocks.size() == 1 && styled.blocks[0].runs.size() == 1);
            if (styled.blocks.size() != 1 || styled.blocks[0].runs.size() != 1) continue;
            const RichTextRun& run = styled.blocks[0].runs[0];
            CHECK(run.text == "x");
            CHECK_MSG(run.linkTarget == (length < 10000 ? "https://example.org/" + name : std::string()),
                      "odt: a link of " + std::to_string(length) + " characters has a target of " + std::to_string(run.linkTarget.size()));
            CHECK_MSG(run.fontFamily == (length < 10000 ? name : std::string()),
                      "odt: a font's name of " + std::to_string(length) + " characters is one of " + std::to_string(run.fontFamily.size()));
        }

        // Every paragraph has its style's tab stops: Word's 64 of them.
        std::string stops, tabs;
        for (int i = 1; i <= 200; ++i) {
            stops += "<style:tab-stop style:position=\"" + std::to_string(i) + "cm\"/>";
            tabs += "<w:tab w:val=\"left\" w:pos=\"" + std::to_string(i * 100) + "\"/>";
        }
        const UCRichDocument tabbed = read("<text:p text:style-name=\"P\">x</text:p>",
            "<style:style style:name=\"P\" style:family=\"paragraph\"><style:paragraph-properties><style:tab-stops>" + stops + "</style:tab-stops></style:paragraph-properties></style:style>");
        CHECK(tabbed.blocks.size() == 1 && tabbed.blocks[0].tabStops.size() == 64);
        {
            UCZipPackageWriter zip;
            CHECK(zip.Open(TmpPath("tabs.docx")));
            zip.AddEntry("word/document.xml", "<w:document><w:body><w:p><w:pPr><w:tabs>" + tabs + "</w:tabs></w:pPr><w:r><w:t>x</w:t></w:r></w:p></w:body></w:document>");
            CHECK(zip.Finalize());
            UCRichDocument document;
            std::string err;
            CHECK_MSG(UCWordDocumentIO::LoadDocx(TmpPath("tabs.docx"), document, err), err);
            CHECK(document.blocks.size() == 1 && document.blocks[0].tabStops.size() == 64);
        }

        // Comments that are never closed: a run lists the first of them.
        std::string comments;
        for (int i = 0; i < 300; ++i) {
            comments += "<office:annotation office:name=\"c" + std::to_string(i) + "\"><text:p>note</text:p></office:annotation>x";
        }
        const UCRichDocument commented = read("<text:p>" + comments + "</text:p>");
        CHECK(commented.comments.size() == 300 && commented.blocks.size() == 1);
        size_t most = 0;
        for (const RichTextRun& run : commented.blocks.at(0).runs) most = std::max(most, run.commentIds.size());
        CHECK_MSG(most == 256, "odt: a run is in " + std::to_string(most) + " comments");

        // Containers inside one another: 12 are read whole, and of hundreds
        // the outer ones, for the stack is a thread's. (Before version 10
        // tinyxml2 reads 100 elements deep: a document deeper than that is
        // refused with a message.)
        const struct { const char* open; const char* close; int elements; bool wordsStay; } kinds[] = {
            {"<text:section>", "</text:section>", 1, false},
            {"<text:list><text:list-item>", "</text:list-item></text:list>", 2, false},
            {"<table:table><table:table-row><table:table-cell>", "</table:table-cell></table:table-row></table:table>", 3, false},
            {"<text:p><draw:frame><draw:text-box>", "</draw:text-box></draw:frame></text:p>", 3, false},
            {"<text:p><text:note><text:note-body>", "</text:note-body></text:note></text:p>", 3, false},
            {"<text:p><text:span>", "</text:span></text:p>", 0, true},
        };
        for (const auto& kind : kinds) {
            const bool spans = kind.elements == 0;
            for (const int elements : {36, 450}) {
                const int depth = spans ? elements : elements / kind.elements;
                const bool opens = elements + 10 < TINYXML2_MAX_ELEMENT_DEPTH;
                CHECK(opens || elements == 450);
                const UCRichDocument nested = read(spans ? "<text:p>" + repeated("<text:span>", depth) + "innermost" + repeated("</text:span>", depth) + "</text:p>"
                                                         : repeated(kind.open, depth) + "<text:p>innermost</text:p>" + repeated(kind.close, depth), "", "", opens);
                if (!opens) continue;
                bool found = nested.ToPlainText().find("innermost") != std::string::npos;
                auto search = [&](const std::vector<RichDocBlock>& blocks) {
                    for (const RichDocBlock& block : blocks) {
                        if (UCRichDocument::ConcatenateRunText(block.runs).find("innermost") != std::string::npos) found = true;
                        for (const RichTableRow& row : block.tableRows) {       // (a table in a table is a frame)
                            for (const RichTableCell& cell : row.cells) {
                                if (UCRichDocument::ConcatenateRunText(cell.runs).find("innermost") != std::string::npos) found = true;
                            }
                        }
                    }
                };
                for (const RichTextFrame& frame : nested.frames) search(frame.blocks);
                for (const RichNote& note : nested.notes) search(note.blocks);
                CHECK_MSG(found || (elements == 450 && !kind.wordsStay),
                          "odt: the text in " + std::to_string(depth) + " of " + kind.open + " is not read");
            }
        }

        // A field in hidden text shows nothing, and the text before it stays
        // text (it was taken for the field).
        const UCRichDocument hidden = read("<text:p>shown<text:span text:style-name=\"H\"><text:page-number>7</text:page-number></text:span></text:p>",
            "<style:style style:name=\"H\" style:family=\"text\"><style:text-properties text:display=\"none\"/></style:style>");
        CHECK(hidden.blocks.size() == 1 && hidden.blocks[0].runs.size() == 1);
        if (hidden.blocks.size() == 1 && hidden.blocks[0].runs.size() == 1) {
            CHECK(hidden.blocks[0].runs[0].text == "shown" && hidden.blocks[0].runs[0].field == RichTextRun::Field::Plain);
        }

        // One formula and one chart, shown twice.
        const std::string frame = "<draw:frame svg:width=\"8cm\" svg:height=\"5cm\"><draw:object xlink:href=\"./Object 1\"/></draw:frame>";
        const UCRichDocument formulas = read("<text:p>" + frame + " and " + frame + "</text:p>", "", "<math><mi>x</mi></math>");
        CHECK(formulas.ToPlainText().find("x") != formulas.ToPlainText().rfind("x"));
        const UCRichDocument charts = read("<text:p>" + frame + " and " + frame + "</text:p>", "",
            "<office:document-content><office:body><office:chart><chart:chart chart:class=\"chart:bar\"><chart:plot-area>"
            "<chart:series chart:values-cell-range-address=\"t.$A$1:.$A$2\"/></chart:plot-area><table:table>"
            "<table:table-row><table:table-cell office:value=\"4\"/></table:table-row><table:table-row><table:table-cell office:value=\"2\"/></table:table-row>"
            "</table:table></chart:chart></office:chart></office:body></office:document-content>");
        int shown = 0;
        for (const RichTextFrame& one : charts.frames) {
            if (one.chart.kind == RichChart::Kind::NoChart) continue;
            ++shown;
            CHECK(one.chart.series.size() == 1 && one.chart.series[0].values == (std::vector<double>{4, 2}) && one.shapes.size() == 1);
        }
        CHECK_MSG(shown == 2, "odt: one chart in two frames is shown " + std::to_string(shown) + " times");

        // A list of 2500 items is numbered to its end, and so that no item's
        // number has to be counted back to the first.
        const std::string listStyle = "<text:list-style style:name=\"L\"><text:list-level-style-number text:level=\"1\" style:num-format=\"1\"/></text:list-style>";
        const UCRichDocument list = read("<text:list text:style-name=\"L\">" + repeated("<text:list-item><text:p>x</text:p></text:list-item>", 2500) + "</text:list>", listStyle);
        CHECK(list.blocks.size() == 2500);
        int stated = 0;
        for (size_t i = 0; i < list.blocks.size(); ++i) {
            stated += list.blocks[i].listStartNumber > 0 ? 1 : 0;
            if (RichDocOrderedItemNumber(list.blocks, i) == static_cast<int>(i) + 1) continue;
            CHECK_MSG(false, "odt: item " + std::to_string(i + 1) + " has the number " + std::to_string(RichDocOrderedItemNumber(list.blocks, i)));
            break;
        }
        CHECK_MSG(stated == 2, "odt: " + std::to_string(stated) + " of 2500 items state their number");
    }

    // A table of few cells that claims a vast grid: 30000 rows of one cell
    // under a row of 30000 (900 million places). The grid has fewer columns;
    // what is in it is right, and what is past it is said not to be there.
    {
        RichDocBlock table;
        table.type = RichBlockType::Table;
        table.tableRows.resize(30000);
        for (RichTableRow& row : table.tableRows) row.cells.resize(1);
        table.tableRows[0].cells.resize(30000);
        const RichTableGrid grid = BuildTableGrid(table);
        CHECK(grid.rowCount == 30000);
        CHECK_MSG(grid.columnCount >= 63 && grid.slots.size() <= (size_t{1} << 22),
                  "the grid is " + std::to_string(grid.columnCount) + " columns wide");
        int row = -1, column = -1;
        CHECK(grid.OriginOf(29999, 0, row, column) && row == 29999 && column == 0);
        CHECK(grid.OriginOf(0, 62, row, column) && row == 0 && column == 62);
        CHECK(!grid.OriginOf(0, 29999, row, column));
        // A full Word table has its whole grid: 32767 rows of 63 columns.
        table.tableRows.assign(32767, RichTableRow{});
        for (RichTableRow& full : table.tableRows) {
            full.cells.resize(1);
            full.cells[0].columnSpan = 63;
        }
        CHECK(BuildTableGrid(table).columnCount == 63);
    }

    if (failures == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return 0;
    }
    std::cout << failures << " FAILURES\n";
    return 1;
}
