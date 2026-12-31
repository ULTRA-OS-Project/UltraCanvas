// core/UltraCanvasRichTextEdit.cpp
// The WYSIWYG editing element. See UltraCanvasRichTextEdit.h for what it is
// and how it relates to UltraCanvasTextArea.
//
// Rendering model: one ITextLayout per block, holding the block's concatenated
// run text with each run's formatting applied as text attributes. Because the
// layout text and the editor's byte offsets are the same string, hit testing,
// caret geometry and selection painting need no translation layer.
//
// Version: 1.33.1 - a key with Super held types nothing (Super+Space typed a space)
// Version: 1.33.0 - a double-click on a chart selects it and calls onChartActivated; it no longer opens
//                   the chart's frame for words
// Version: 1.32.1 - a correction of two words, the space between them having been in the wrong place
// Version: 1.32.0 - the Spelling menu and the suggestions for a host's own (BuildSpellingMenuItems,
//                   BuildSpellSuggestionItems, RequestSpellCheck); the words of the replacement list
// Version: 1.31.0 - words corrected as they are typed (RequestAutoCorrection, ApplyAutoCorrection); the context
//                   menu from the keyboard (OpenSpellSuggestions, OpenContextMenuAtCaret); a chosen correction
//                   leaves the caret and the view; tracked deletions are blank to the spell checker
// Version: 1.30.0 - tables: the lines between columns dragged with the pointer (MoveColumnLine,
//                   FinishColumnDrag); the view's own grid drawn as one continuous grid, and every line of a
//                   table once, over the fills (DrawTableLines): of two cells' lines on one edge the wider;
//                   SetCellBorders and the other calls of RichTableScope, ApplyTableDesign
// Version: 1.29.0 - Paste takes pictures: a clipboard image with no text beside it and picture files copied in a
//                   file manager (GetClipboardPictures); a drop and InsertImageFromFile / InsertInlineImageFromFile
//                   take every picture type this build reads, stored as PNG where the document formats do not
//                   carry it (LoadOfficePicture), and refuse a file that is no picture; a drop holding no
//                   picture is left to the host
// Version: 1.28.0 - a selected chart: GetSelectedChartFrame, GetSelectedChart, SelectChart, SetSelectedChart (its
//                   engine chart made again), RemoveSelectedChart; InsertChart selects the new chart on request;
//                   an undo or redo makes the charts anew (a chart's data may have changed)
// Version: 1.27.0 - a notBold run (a regular word in a heading) is drawn regular
// Version: 1.26.1 - a space hidden at a line's end is out of the line's set height: a line of "exactly" or
//                   "at least" no longer grows by it, nor jumps as the caret comes to its end or leaves it
// Version: 1.26.0 - a paragraph marked right-to-left is laid out right to left whatever its first letter (its
//                   base direction): its mixed text ordered so, its tab stops from the right, Left and Right
//                   off its ends
// Version: 1.25.3 - a right-to-left paragraph's tab stops are measured from the column's right edge
// Version: 1.25.2 - a right-to-left paragraph's indents are the mirror image: its left indent on the right,
//                   its right indent on the left, a hanging first line reaching out to the right
// Version: 1.25.1 - the caret where the layout puts it, to the fraction of a pixel (ITextLayout::GetCursorRect):
//                   a paragraph's second line in DejaVu Serif showed its caret 0.6 px above the line
// Version: 1.25.0 - GetEffectiveParagraphFormat, GetEffectiveTableProperties, lists and cell shading; a paragraph
//                   stating no spacing has its style's; a cell's fill on the view's grid too
// Version: 1.24.1 - a Windows metafile picture of its own size is laid out (and tiled in a fill) at that
//                   size, not at the twice as large pixels it is drawn in (PictureOwnSizePx)
// Version: 1.24.0 - GetImageDisplaySize, GetImageNaturalSize: a picture's size through the layout's own
//                   resolution (PictureLayoutSize), its own pixels where it states 0
// Version: 1.23.0 - the font report names every family the document uses (FontReport::namedFamilies)
// Version: 1.22.0 - FromTheme: the page the lighter of well and panel, the desk a shade darker
// Version: 1.21.0 - a paragraph's last line is as tall as its others: a line spacing factor times its fonts'
//                   height, line gap included (SpacedLayoutHeight) - a one-line paragraph in Palatino at
//                   Word's single spacing was 1.0 em tall instead of 1.2, at 1.15 1.0 instead of 1.38;
//                   a picture paragraph (Image block) fills its frame and keeps its paragraph's indent
// Version: 1.20.0 - document observers; GoToPosition, GoToRange; heading sections moved and promoted
// Version: 1.19.0 - SetPageSetup, SetParagraphFormat, Get/SetTableProperties, Get/SetSelectedImageWrap,
//                   InsertNote with its text, GoToPreviousChange, GoToNextComment / GoToPreviousComment /
//                   GoToComment; an undo or redo that changes the page lays the document out again
// Version: 1.18.0 - InsertChart; Paste takes a chart copied from a spreadsheet (the office clipboard)
// Version: 1.17.0 - a document's stated colours follow a dark page (DocumentColor, AdaptDocumentColorToPage)
// Version: 1.16.0 - a frame's chart (RichTextFrame::chart) is drawn by the chart engine (UltraCanvasRichDocumentChart.h)
// Version: 1.15.1 - a document's own bullet is drawn in the text's colour, half as large again
// Version: 1.15.0 - a heading in its style's size and font; the first paragraph's space above; a hanging first
//                   line left of the column; a paragraph whose float does not fit its page moves on
// Version: 1.14.2 - a line without words has its paragraph's set line height (a cell's, a body paragraph's)
// Version: 1.14.1 - a cell's runs with a line multiple of their own (RichTextRun::lineSpacing)
// Version: 1.14.0 - columns that give way to their content; a table nested in a cell edited in place; spaces a
//                   line ends with take no room; no break after a slash where the document says so
// Version: 1.13.0 - column breaks; tables nested in cells; a cell's line heights; empty first and last lines of
//                   a cell; turned pictures and drawings in a line; pictures stretched to their size; white
//                   paper for print and export
// Version: 1.12.0 - in a table cell: a picture or drawing behind or in front of the text floats from the
//                   cell (turned when it says so), a frame or drawing stands in the line; a box in a
//                   line makes its line as tall as it is where lines keep their fonts' gap
// Version: 1.11.0 - document text layouts (glyphs not rounded to pixels), the font's line gap, kerning by the
//                   document, an empty line of a set height (paragraph spacing in a cell)
// Version: 1.10.0 - a section's own header, footer and page margins (RichSectionSetup::furniture):
//                   laid out page by page, and edited where they are shown
// Version: 1.9.4 - a table row is as tall as its document says (RichTableRow::heightPt); a picture placed
//                  from the page keeps its width; floats are cut at the edges of their page; an offset
//                  may put a float in a margin
// Version: 1.9.3 - the font report reads the text in text frames too, and the whole document
//                  while a header, a note or a frame is edited
// Version: 1.9.2 - the font report leaves out a family an installed font stands in for by name
//                  (FontFamilySubstitute: Helvetica drawn in Arial)
// Version: 1.9.1 - a picture anchored in a text frame stays in the line while the frame's words
//                  are edited (it vanished: no pass places a float there), and a frame anchored
//                  in it keeps its words before their paragraph (they were hidden) - those in its
//                  drawing's shapes too (LayoutAnchoredFrameWords)
// Version: 1.9.0 - a text frame's words edited in place (EditFrame); EMF and WMF pictures and
//                  fills drawn through the vector readers (LoadDocumentPicture)
// Version: 1.8.0 - pattern and picture fills; a header's or footer's floats are placed, picked up,
//                  moved and resized while it is edited (they used to vanish)
// Version: 1.7.0 - floating frames and drawings are selected, moved by dragging (their new
//                  offsets kept) and resized - a drawing's shapes scale with it; gradient fills
// Version: 1.6.0 - drawn shapes in frames (RichTextFrame::shapes): lines, rectangles,
//                  ellipses, outlines and groups, filled, outlined, dashed, with arrowheads,
//                  turned and mirrored; a group member's words in its box
// Version: 1.5.0 - a run's own letter spacing (RichTextRun::letterSpacingPt), over the tracking
// Version: 1.4.0 - RichTextEditStyle::letterSpacing: extra room between every two letters
// Version: 1.3.0 - the font report and its notice: the fonts the document needs that the
//                  computer lacks, each a link to its download page
// Version: 1.2.1 - list bullets "•" "◦" "▪" are drawn as shapes
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasInstalledFonts.h"   // IsInstalledFontName
#include "UltraCanvasRichDocumentChart.h"
#include "UltraCanvasDrawnMarks.h"
#include "UltraCanvasUI.h"
#include "UltraCanvasCaret.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasOfficeClipboard.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasPdfSurface.h"
#include "UltraCanvasSpellCheckDialogs.h"
#include "UltraCanvasUtils.h"           // OpenURL
#include "UltraCanvasVectorPreview.h"   // a metafile picture drawn through the vector readers
#include "DataFormats/UltraCanvasVectorStorage.h"
#include "miniz.h"                      // ...and handed to UCImage as a PNG

#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <numeric>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <cmath>
#include <fstream>
#include <optional>

namespace UltraCanvas {

std::vector<RichDocBlock> UltraCanvasRichTextEdit::internalClipboard;
std::string UltraCanvasRichTextEdit::internalClipboardText;
const UCRichDocument* UltraCanvasRichTextEdit::internalClipboardSource = nullptr;
std::vector<RichDocMedia> UltraCanvasRichTextEdit::internalClipboardMedia;

namespace {

// Document lengths are points; the view draws in pixels. Text sizes go to
// Pango as points at the 96 DPI every Cairo context is pinned to
// (RenderContextCairo), so indents, tab stops, spacing and table widths have
// to be scaled the same way or they come out a quarter too small beside the
// text they belong to.
constexpr float kPixelsPerPoint = 96.0f / 72.0f;
inline float Px(float points) { return points * kPixelsPerPoint; }

// The scale a Windows metafile picture is drawn at: twice its own size, so
// it stays sharp at 200 %. Its own size is its pixels divided by this.
constexpr float kMetafilePictureScale = 2.0f;

// "emf" or "wmf" for a Windows metafile (by its type or its bytes), else "".
std::string MetafileKind(const RichDocMedia& media) {
    const std::vector<uint8_t>& d = media.data;
    if (media.mimeType == "image/x-emf" || (d.size() > 44 && d[40] == ' ' && d[41] == 'E' && d[42] == 'M' && d[43] == 'F'))
        return "emf";
    if (media.mimeType == "image/x-wmf" || (d.size() > 4 && d[0] == 0xD7 && d[1] == 0xCD && d[2] == 0xC6 && d[3] == 0x9A))
        return "wmf";
    return "";
}

// A document's picture as pixels. PNG, JPEG, GIF and the rest load
// directly; a Windows metafile (EMF, WMF - Word 97's and its writers'
// pictures and fills) is read by the vector readers a registered plugin
// lends core and drawn at kMetafilePictureScale times its own size (at most
// 2048 px on its longer side), so it stays sharp at 200 % - its own size is
// PictureOwnSizePx's, not its pixels. Null when nothing can draw it.
std::shared_ptr<UCImage> LoadDocumentPicture(const RichDocMedia& media) {
    if (media.data.empty()) return nullptr;
    const std::string kind = MetafileKind(media);
    const std::vector<uint8_t>& d = media.data;
    if (kind.empty()) {
        auto image = UCImage::LoadFromMemory(media.data);
        return image && image->GetWidth() > 0 ? image : nullptr;
    }
    auto drawing = LoadVectorPreviewDocumentFromMemory(kind, d.data(), d.size());
    if (!drawing) return nullptr;
    // Its size in points (as the readers give it) as pixels, kept sane.
    double width = drawing->Size.width * 96.0 / 72.0, height = drawing->Size.height * 96.0 / 72.0;
    if (!(width > 0.0) || !(height > 0.0)) width = height = 256.0;
    const double fit = std::min(1.0, 2048.0 / std::max(width, height));
    const int w = std::max(1, static_cast<int>(std::lround(width * fit)));
    const int h = std::max(1, static_cast<int>(std::lround(height * fit)));
    auto pixmap = RenderVectorDocumentPixmap(*drawing, w, h, kMetafilePictureScale);
    if (!pixmap || pixmap->GetWidth() <= 0 || pixmap->GetHeight() <= 0) return nullptr;
    const int pw = pixmap->GetWidth(), ph = pixmap->GetHeight();
    std::vector<uint8_t> rgba(static_cast<size_t>(pw) * static_cast<size_t>(ph) * 4);
    for (int y = 0; y < ph; ++y) {
        for (int x = 0; x < pw; ++x) {
            const uint32_t p = pixmap->GetPixel(x, y);              // premultiplied ARGB
            const uint32_t a = p >> 24;
            uint8_t* out = &rgba[(static_cast<size_t>(y) * static_cast<size_t>(pw) + static_cast<size_t>(x)) * 4];
            auto channel = [&](uint32_t c) { return static_cast<uint8_t>(a ? std::min<uint32_t>(255, c * 255 / a) : 0); };
            out[0] = channel((p >> 16) & 0xFF);
            out[1] = channel((p >> 8) & 0xFF);
            out[2] = channel(p & 0xFF);
            out[3] = static_cast<uint8_t>(a);
        }
    }
    size_t length = 0;
    void* png = tdefl_write_image_to_png_file_in_memory_ex(rgba.data(), pw, ph, 4, &length, MZ_BEST_SPEED, MZ_FALSE);
    if (!png) return nullptr;
    std::vector<uint8_t> bytes(static_cast<uint8_t*>(png), static_cast<uint8_t*>(png) + length);
    mz_free(png);
    auto image = UCImage::LoadFromMemory(bytes);
    return image && image->GetWidth() > 0 ? image : nullptr;
}

// A decoded document picture's own size in pixels, one to each 1/96 inch:
// its pixels, a metafile's divided by the scale it was drawn at. Nullopt
// with no picture.
std::optional<Size2Df> PictureOwnSizePx(const RichDocMedia& media, const UCImage* image) {
    if (!image || image->GetWidth() <= 0 || image->GetHeight() <= 0) return std::nullopt;
    const float scale = MetafileKind(media).empty() ? 1.0f : kMetafilePictureScale;
    return Size2Df(static_cast<float>(image->GetWidth()) / scale, static_cast<float>(image->GetHeight()) / scale);
}
std::optional<Size2Df> PictureOwnSizePx(const UCRichDocument& document, int mediaIndex, const UCImage* image) {
    if (mediaIndex < 0 || mediaIndex >= static_cast<int>(document.media.size())) return std::nullopt;
    return PictureOwnSizePx(document.media[static_cast<size_t>(mediaIndex)], image);
}

// The size a picture is laid out at, in pixels, before its line or column
// narrows it: the size it states (points) on each side that states one; on a
// side stated as 0 ("its own size", as Word and ODF files leave some), the
// decoded picture's own size (PictureOwnSizePx: one pixel to each 1/96 inch -
// the resolution every context draws at), and `fallback` when nothing could
// decode it. The layout and GetImageDisplaySize both ask this, so they
// cannot disagree.
Size2Df PictureLayoutSize(float widthPt, float heightPt, const std::optional<Size2Df>& ownPx, const Size2Df& fallback) {
    return Size2Df(widthPt > 0.0f ? Px(widthPt) : (ownPx ? ownPx->width : fallback.width),
                   heightPt > 0.0f ? Px(heightPt) : (ownPx ? ownPx->height : fallback.height));
}
// resizeHandle's value while a float is dragged whole rather than resized.
constexpr int kMoveHandle = 8;

// Room between a paragraph's text and its frame (and what the frame adds to
// the space around the paragraph).
constexpr float kParagraphFramePadding = 3.0f;

// How tall a laid-out paragraph is, its last line spaced like the others.
// A line spacing factor puts the lines `factor x their fonts' height` apart,
// baseline to baseline - that height being the fonts' ascent, descent and the
// line gap their designers gave them (1.2 em for Palatino, 1.22 for Calibri),
// as Word and Writer space them - but the text layout ends at the last line's
// descent. So the last line lacked that room: a paragraph of one line at
// single spacing in Palatino was 1.0 em tall instead of 1.2, at Word's 1.15
// 1.0 instead of 1.38, and a page of short paragraphs ran a sixth short. Word
// and Writer give the last line its room below its text, which is where the
// next paragraph then starts. A line taller than that already (a stated
// height, a picture) keeps its own.
static float SpacedLayoutHeight(ITextLayout& layout) {
    const float height = static_cast<float>(layout.GetLayoutHeight());
    const float factor = layout.GetLineSpacing();
    if (factor <= 0.0f) return height;
    const std::vector<LayoutLineExtent> lines = layout.GetLineExtents();
    if (lines.empty() || lines.back().fontHeight <= 0.0f) return height;
    const float lastLine = height - lines.back().top;
    if (lastLine <= 0.0f) return height;
    return height + std::max(0.0f, factor * lines.back().fontHeight - lastLine);
}

// A paragraph wrapped round a floating picture or frame for only some of its
// lines: its first lines laid out narrow beside the float (`head`, the whole
// text, of which only the lines above `splitByte` are shown) and the rest at
// the column's full width (`tail`, the text from `splitByte`), shown below
// them `tailDx` to the side. To the view it is one layout with the paragraph's
// text and byte offsets, so caret, clicks, selection and line walking work on
// it unchanged; DrawSplitLayout draws it.
class SplitTextLayout : public ITextLayout {
public:
    // The head shows its lines above `headHeight`; the tail is drawn from
    // `tailTop` down (below a picture between them, or right after the head).
    SplitTextLayout(std::unique_ptr<ITextLayout> head, std::unique_ptr<ITextLayout> tail,
                    int splitByte, float headHeight, float tailDx, float tailTop)
        : head_(std::move(head)), tail_(std::move(tail)), split_(splitByte),
          headHeight_(headHeight), tailDx_(tailDx), tailTop_(tailTop) {
        for (const LayoutLineExtent& line : head_->GetLineExtents()) {
            if (line.startByte >= split_) break;
            headLines_.push_back(line);
        }
    }
    ITextLayout& Head() const { return *head_; }
    ITextLayout& Tail() const { return *tail_; }
    int SplitByte() const { return split_; }
    float HeadHeight() const { return headHeight_; }
    float TailDx() const { return tailDx_; }
    float TailTop() const { return tailTop_; }

    bool IsValid() const override { return head_->IsValid() && tail_->IsValid(); }
    void* GetHandle() const override { return head_->GetHandle(); }
    void SetExplicitWidth(double w) override { head_->SetExplicitWidth(w); }
    void SetExplicitHeight(double h) override { head_->SetExplicitHeight(h); }
    double GetExplicitWidth() const override { return head_->GetExplicitWidth(); }
    double GetExplicitHeight() const override { return head_->GetExplicitHeight(); }
    void SetText(const std::string& text) override { head_->SetText(text); }
    std::string GetText() const override { return head_->GetText(); }
    void SetMarkup(const std::string& markup) override { head_->SetMarkup(markup); }
    void SetFontStyle(const FontStyle& font) override { head_->SetFontStyle(font); tail_->SetFontStyle(font); }
    void SetAlignment(TextAlignment align) override { head_->SetAlignment(align); tail_->SetAlignment(align); }
    TextAlignment GetAlignment() const override { return head_->GetAlignment(); }
    void SetVerticalAlignment(VerticalAlignment align) override { head_->SetVerticalAlignment(align); }
    VerticalAlignment GetVerticalAlignment() override { return head_->GetVerticalAlignment(); }
    void SetWrap(TextWrap wrap) override { head_->SetWrap(wrap); tail_->SetWrap(wrap); }
    TextWrap GetWrap() const override { return head_->GetWrap(); }
    void SetEllipsize(EllipsizeMode mode) override { head_->SetEllipsize(mode); }
    EllipsizeMode GetEllipsize() const override { return head_->GetEllipsize(); }
    void SetIndent(int indent) override { head_->SetIndent(indent); }
    int GetIndent() const override { return head_->GetIndent(); }
    void SetLineSpacing(float factor) override { head_->SetLineSpacing(factor); tail_->SetLineSpacing(factor); }
    float GetLineSpacing() const override { return head_->GetLineSpacing(); }
    void SetSpacing(int spacing) override { head_->SetSpacing(spacing); }
    int GetSpacing() const override { return head_->GetSpacing(); }
    void SetSingleParagraphMode(bool single) override { head_->SetSingleParagraphMode(single); }
    bool GetSingleParagraphMode() const override { return head_->GetSingleParagraphMode(); }
    void SetAutoDir(bool autoDir) override { head_->SetAutoDir(autoDir); }
    bool SetBaseDirection(TextBaseDirection direction) override { return head_->SetBaseDirection(direction); }
    bool GetAutoDir() const override { return head_->GetAutoDir(); }
    // Attributes go to the head only: the view styles both parts while it
    // builds them (and the selection through ApplySelectionAttributes).
    void InsertAttribute(std::unique_ptr<ITextAttribute> attr) override { head_->InsertAttribute(std::move(attr)); }
    void ChangeAttribute(std::unique_ptr<ITextAttribute> attr) override { head_->ChangeAttribute(std::move(attr)); }
    void SetAttributesFromString(const std::string& str) override { head_->SetAttributesFromString(str); }
    std::string GetAttributesAsString() override { return head_->GetAttributesAsString(); }
    void RemoveAllAttributes() override { head_->RemoveAllAttributes(); }
    void UpdateAttributesAccordingToText(int pos, int added, int removed) override {
        head_->UpdateAttributesAccordingToText(pos, added, removed);
    }
    void ResetTabs() override { head_->ResetTabs(); }
    void SetTabs(const std::vector<UCLayoutTabPos>& tabs) override { head_->SetTabs(tabs); }
    std::vector<UCLayoutTabPos> GetTabs() override { return head_->GetTabs(); }

    UCLayoutExtents GetLayoutExtents() override {
        UCLayoutExtents extents = head_->GetLayoutExtents();
        const UCLayoutExtents tail = tail_->GetLayoutExtents();
        const double right = std::max(extents.logical.x + extents.logical.width,
                                      static_cast<double>(tailDx_) + tail.logical.x + tail.logical.width);
        const double left = std::min(extents.logical.x, static_cast<double>(tailDx_) + tail.logical.x);
        extents.logical.x = left;
        extents.logical.width = right - left;
        extents.logical.height = tailTop_ + tail.logical.height;
        extents.ink = extents.logical;
        return extents;
    }
    double GetLayoutVerticalOffset() override { return head_->GetLayoutVerticalOffset(); }
    double GetBaseline() const override { return head_->GetBaseline(); }
    double GetCapHeight() override { return head_->GetCapHeight(); }
    int GetLineCount() const override { return static_cast<int>(headLines_.size()) + tail_->GetLineCount(); }

    UCLayoutHitResult XYToIndex(int x, int y) const override {
        if (static_cast<float>(y) < (headHeight_ + tailTop_) * 0.5f) {
            UCLayoutHitResult hit = head_->XYToIndex(x, y);
            if (hit.index >= split_) { hit.index = split_; hit.trailing = 0; }
            return hit;
        }
        UCLayoutHitResult hit = tail_->XYToIndex(x - static_cast<int>(tailDx_), y - static_cast<int>(tailTop_));
        hit.index += split_;
        return hit;
    }
    Rect2Di IndexToPos(int index) const override {
        if (index < split_) return head_->IndexToPos(index);
        return Shift(tail_->IndexToPos(index - split_));
    }
    double IndexToBaseline(int index) const override {
        if (index < split_) return head_->IndexToBaseline(index);
        return tailTop_ + tail_->IndexToBaseline(index - split_);
    }
    UCLayoutLineXPos IndexToLineX(int index, bool trailing) const override {
        if (index < split_) return head_->IndexToLineX(index, trailing);
        UCLayoutLineXPos pos = tail_->IndexToLineX(index - split_, trailing);
        pos.line += static_cast<int>(headLines_.size());
        pos.xPos += static_cast<int>(tailDx_);
        return pos;
    }
    UCCursorPos GetCursorPos(int index) const override {
        if (index < split_) return head_->GetCursorPos(index);
        UCCursorPos pos = tail_->GetCursorPos(index - split_);
        pos.strongPos = Shift(pos.strongPos);
        pos.weakPos = Shift(pos.weakPos);
        return pos;
    }
    Rect2Df GetCursorRect(int index) const override {
        if (index < split_) return head_->GetCursorRect(index);
        Rect2Df rect = tail_->GetCursorRect(index - split_);
        rect.x += tailDx_;
        rect.y += tailTop_;
        return rect;
    }
    UCCursorMoveResult MoveCursorVisually(bool strong, int oldIndex, int oldTrailing, int direction) const override {
        if (oldIndex < split_ || (oldIndex == split_ && direction < 0)) {
            UCCursorMoveResult moved = head_->MoveCursorVisually(strong, oldIndex, oldTrailing, direction);
            if (moved.newIndex > split_ && moved.newIndex < static_cast<int>(head_->GetText().size())) {
                moved.newIndex = split_;
                moved.newTrailing = 0;
            }
            return moved;
        }
        UCCursorMoveResult moved = tail_->MoveCursorVisually(strong, oldIndex - split_, oldTrailing, direction);
        // Off the tail's start: back into the head's last line.
        if (moved.newIndex < 0) return head_->MoveCursorVisually(strong, split_, 0, direction);
        if (moved.newIndex < std::numeric_limits<int>::max() - split_) moved.newIndex += split_;
        return moved;
    }
    std::vector<LayoutLineRange> GetLineByteRanges() const override {
        std::vector<LayoutLineRange> lines;
        for (const LayoutLineExtent& line : headLines_) lines.push_back({line.startByte, line.lengthBytes});
        for (const LayoutLineRange& line : tail_->GetLineByteRanges()) lines.push_back({line.startByte + split_, line.lengthBytes});
        return lines;
    }
    std::vector<LayoutLineExtent> GetLineExtents() const override {
        std::vector<LayoutLineExtent> lines = headLines_;
        for (LayoutLineExtent line : tail_->GetLineExtents()) {
            line.startByte += split_;
            line.top += tailTop_;
            lines.push_back(line);
        }
        return lines;
    }

private:
    Rect2Di Shift(Rect2Di rect) const {
        rect.x += static_cast<int>(tailDx_);
        rect.y += static_cast<int>(tailTop_);
        return rect;
    }
    std::unique_ptr<ITextLayout> head_;
    std::unique_ptr<ITextLayout> tail_;
    int split_ = 0;
    float headHeight_ = 0.0f;
    float tailDx_ = 0.0f;
    float tailTop_ = 0.0f;
    std::vector<LayoutLineExtent> headLines_;
};

// Draws a layout - both parts of a split one.
void DrawLayout(IRenderContext* ctx, ITextLayout& layout, const Point2Dd& at) {
    auto* split = dynamic_cast<SplitTextLayout*>(&layout);
    if (!split) {
        ctx->DrawTextLayout(layout, at);
        return;
    }
    ctx->PushState();
    ctx->ClipRect(Rect2Dd(at.x - 100000.0, at.y - 100000.0, 200000.0, 100000.0 + split->HeadHeight()));
    ctx->DrawTextLayout(split->Head(), at);
    ctx->PopState();
    ctx->DrawTextLayout(split->Tail(), Point2Dd(at.x + split->TailDx(), at.y + split->TailTop()));
}

// The runs from layout byte `from` on (the bytes RunsText gives them,
// a line break counting one), for the tail of a split paragraph.
std::vector<RichTextRun> RunsFrom(const std::vector<RichTextRun>& runs, int from) {
    std::vector<RichTextRun> out;
    int position = 0;
    for (const RichTextRun& run : runs) {
        const int breakBytes = run.lineBreakBefore ? 1 : 0;
        const int textStart = position + breakBytes;
        const int end = textStart + static_cast<int>(run.text.size());
        if (end <= from) { position = end; continue; }
        RichTextRun piece = run;
        if (position < from) {
            piece.lineBreakBefore = false;
            piece.text = run.text.substr(static_cast<size_t>(std::max(0, from - textStart)));
        }
        out.push_back(std::move(piece));
        position = end;
    }
    return out;
}

Color ParseHexColor(const std::string& hex, const Color& fallback) {
    if (hex.size() != 7 || hex[0] != '#') return fallback;
    auto digit = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    int v[6];
    for (int i = 0; i < 6; i++) {
        v[i] = digit(hex[static_cast<size_t>(i) + 1]);
        if (v[i] < 0) return fallback;
    }
    return Color(v[0] * 16 + v[1], v[2] * 16 + v[3], v[4] * 16 + v[5]);
}

// One border line in its style: a dotted or dashed stroke, or for a double
// border two thin lines a line's width apart, together as wide as the border.
void DrawBorderLine(IRenderContext* ctx, const RichBorder& border, const Point2Dd& from,
                    const Point2Dd& to, const Color& color) {
    const double width = std::max(1.0, static_cast<double>(Px(border.widthPt)));
    ctx->PushState();
    switch (border.style) {
        case RichBorderStyle::Double: {
            const double line = std::max(1.0, width / 3.0);
            const double offset = std::max(1.0, width / 3.0);
            // Perpendicular to the line: sides are horizontal or vertical.
            const bool horizontal = std::abs(to.y - from.y) < std::abs(to.x - from.x);
            const double dx = horizontal ? 0.0 : offset, dy = horizontal ? offset : 0.0;
            ctx->SetStrokeWidth(line);
            ctx->DrawLine(Point2Dd(from.x - dx, from.y - dy), Point2Dd(to.x - dx, to.y - dy), color);
            ctx->DrawLine(Point2Dd(from.x + dx, from.y + dy), Point2Dd(to.x + dx, to.y + dy), color);
            break;
        }
        case RichBorderStyle::Dotted:
            ctx->SetStrokeWidth(width);
            ctx->SetLineDash(UCDashPattern({width, width * 1.5}));
            ctx->DrawLine(from, to, color);
            break;
        case RichBorderStyle::Dashed:
            ctx->SetStrokeWidth(width);
            ctx->SetLineDash(UCDashPattern({std::max(4.0, width * 3.0), std::max(3.0, width * 2.0)}));
            ctx->DrawLine(from, to, color);
            break;
        default:
            ctx->SetStrokeWidth(width);
            ctx->DrawLine(from, to, color);
            break;
    }
    ctx->PopState();
}

// A right-to-left paragraph - marked so, or starting with a right-to-left
// letter as its layout does - is the mirror image of a left-to-right one: its
// "left" indent is on the right and its "right" indent on the left (see
// RichDocBlock::rightToLeft).
bool IndentsMirrored(const RichDocBlock& block) {
    return block.rightToLeft
        || UCRichDocumentEditor::FirstStrongDirection(UCRichDocumentEditor::RunsText(block.runs)) > 0;
}

// The indent on the paragraph's left side, and on its right, in points.
float LeftSideIndentPt(const RichDocBlock& block) {
    return IndentsMirrored(block) ? block.rightIndentPt : block.leftIndentPt;
}

float RightSideIndentPt(const RichDocBlock& block) {
    return IndentsMirrored(block) ? block.leftIndentPt : block.rightIndentPt;
}

// Whether a hanging first line reaches out to the right: in a right-to-left
// paragraph whose lines the text layout sets against the right edge, where it
// puts the first-line indent (MakeRunsLayout: Default, Right and Justify).
bool HangsToTheRight(const RichDocBlock& block) {
    if (block.type == RichBlockType::ListItem || block.firstLineIndentPt >= 0.0f) return false;
    if (!IndentsMirrored(block)) return false;
    return block.align == RichTextAlign::Default || block.align == RichTextAlign::Right
        || block.align == RichTextAlign::Justify;
}

TextAlignment ToTextAlignment(RichTextAlign align) {
    switch (align) {
        case RichTextAlign::Center:  return TextAlignment::Center;
        case RichTextAlign::Right:   return TextAlignment::Right;
        case RichTextAlign::Justify: return TextAlignment::Justify;
        default:                     return TextAlignment::Left;
    }
}

} // namespace

// ===== CONSTRUCTION =====

UltraCanvasRichTextEdit::UltraCanvasRichTextEdit(const std::string& name, float x, float y,
                                                 float width, float height)
    : UltraCanvasUIElement(name, x, y, width, height) {
    style.baseFont.fontFamily = "";
    style.baseFont.fontSize = 14.0;

    editor.onChanged = [this]() {
        layoutsDirty = true;
        AnnounceAccessibility(AccessibilityEventType::TextChanged);
        // Editing a header or footer changes the document as it goes.
        if (furnitureEdit) SyncFurnitureToDocument();
        ScheduleFontReport();
        if (onDocumentChanged) onDocumentChanged();
        NotifyDocumentObservers(true);
    };
    editor.onSelectionChanged = [this]() {
        // Selection is painted as layout attributes, so a changed selection
        // invalidates the layouts it covers. Rebuilding all of them is only
        // the visible ones in practice (see EnsureLayouts).
        layoutsDirty = true;
        caretMoved = true;
        AnnounceAccessibility(editor.HasSelection() ? AccessibilityEventType::SelectionChanged
                                                    : AccessibilityEventType::CaretMoved);
        if (onSelectionChanged) onSelectionChanged();
        NotifyDocumentObservers(false);
    };
    // Taken back: the word was meant as it was typed.
    editor.onAutoCorrectionUndone = [](const std::string& word, bool undone) {
        UltraCanvasSpellChecker::Instance().RejectAutoCorrection(word, undone);
    };
    SetMouseCursor(UCMouseCursor::Text);
    // Typing gets a word processor's corrections (smart quotes, dashes,
    // lists from "1. "...); SetAutoFormatEnabled(false) turns them off.
    editor.SetAutoFormatEnabled(true);
    ApplyThemeIfFollowing();
}

UltraCanvasRichTextEdit::~UltraCanvasRichTextEdit() {
    UltraCanvasCaret::GetInstance().Hide(this);
    // The spell notifier hops through the worker and the UI thread; clearing
    // this before the service is told to forget us closes both.
    spellAlive->store(false);
    if (spellContextId != 0) {
        UltraCanvasSpellChecker::Instance().CancelContext(spellContextId);
    }
    if (fontReportTimer != 0) {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(fontReportTimer);
    }
}

// ===== DOCUMENT =====

void UltraCanvasRichTextEdit::SetDocument(std::shared_ptr<UCRichDocument> document) {
    if (furnitureEdit) FinishHeaderFooterEditing();
    editor.SetDocument(std::move(document));
    blockLayouts.clear();
    furnitureCache.clear();
    chartCache.clear();
    visibleAreaDirty = true;          // another page size
    scrollOffset = 0.0f;
    layoutsDirty = true;
    // Another document: the fonts it needs are looked at before it is drawn,
    // and a notice dismissed for the last one shows again.
    fontReportDirty = true;
    fontReportDue = true;
    fontNoticeDismissed = false;
    QueueSpellCheck();                // the marks on hand are the last document's
    RequestRedraw();
}

void UltraCanvasRichTextEdit::SetMarkdown(const std::string& markdown,
                                          const std::string& baseDirectory) {
    auto document = std::make_shared<UCRichDocument>(
        UCRichDocument::FromMarkdown(markdown, baseDirectory));
    SetDocument(std::move(document));
}

void UltraCanvasRichTextEdit::Clear() {
    SetDocument(std::make_shared<UCRichDocument>());
}

// A colour a document states, as it reads on `page` with the view's `ink`.
// Documents are written for white paper: on a light page the colour is the
// document's; on a dark one its lightness is turned over and fitted between
// the page's and the ink's - black text becomes the ink, a white fill the
// page, a pale grey cell a dark grey one - and its hue is kept, as word
// processors' dark modes do.
Color AdaptDocumentColorToPage(const Color& color, const Color& page, const Color& ink) {
    auto lightness = [](const Color& c) {
        return (std::max({c.r, c.g, c.b}) + std::min({c.r, c.g, c.b})) / 510.0;
    };
    const double pageL = lightness(page), inkL = lightness(ink);
    if (pageL >= 0.5 || inkL <= pageL || color.a == 0) return color;
    const double r = color.r / 255.0, g = color.g / 255.0, b = color.b / 255.0;
    const double high = std::max({r, g, b}), low = std::min({r, g, b});
    const double l = (high + low) * 0.5, spread = high - low;
    double hue = 0.0, saturation = 0.0;
    if (spread > 1e-9) {
        saturation = spread / (1.0 - std::abs(2.0 * l - 1.0));
        if (high == r) hue = std::fmod((g - b) / spread + 6.0, 6.0);
        else if (high == g) hue = (b - r) / spread + 2.0;
        else hue = (r - g) / spread + 4.0;
    }
    const double turned = pageL + (1.0 - l) * (inkL - pageL);
    const double chroma = (1.0 - std::abs(2.0 * turned - 1.0)) * std::min(1.0, saturation);
    const double second = chroma * (1.0 - std::abs(std::fmod(hue, 2.0) - 1.0));
    const double base = turned - chroma * 0.5;
    double rr = 0.0, gg = 0.0, bb = 0.0;
    switch (static_cast<int>(hue) % 6) {
        case 0: rr = chroma; gg = second; break;
        case 1: rr = second; gg = chroma; break;
        case 2: gg = chroma; bb = second; break;
        case 3: gg = second; bb = chroma; break;
        case 4: rr = second; bb = chroma; break;
        default: rr = chroma; bb = second; break;
    }
    auto channel = [&](double v) { return static_cast<uint8_t>(std::lround(std::clamp(v + base, 0.0, 1.0) * 255.0)); };
    return Color(channel(rr), channel(gg), channel(bb), color.a);
}

// A colour the document states ("#RRGGBB"), as this view shows it: the
// document's own on a light page, fitted to a dark one.
Color UltraCanvasRichTextEdit::DocumentColor(const std::string& hex, const Color& fallback) const {
    const Color unparsed(1, 2, 3, 0);
    const Color color = ParseHexColor(hex, unparsed);
    if (color == unparsed) return fallback;
    if (!style.adaptDocumentColors) return color;
    return AdaptDocumentColorToPage(color, pageView ? style.pageColor : style.backgroundColor, style.textColor);
}

void UltraCanvasRichTextEdit::InvalidateDocument() {
    layoutsDirty = true;
    blockLayouts.clear();
    furnitureCache.clear();
    chartCache.clear();
    RequestRedraw();
}

void UltraCanvasRichTextEdit::InvalidateBlock(int blockIndex) {
    if (blockIndex >= 0 && blockIndex < static_cast<int>(blockLayouts.size())) {
        blockLayouts[blockIndex].valid = false;
    }
    layoutsDirty = true;
    RequestRedraw();
}

void UltraCanvasRichTextEdit::SetReadOnly(bool value) {
    if (readOnly == value) return;
    readOnly = value;
    if (readOnly) UltraCanvasCaret::GetInstance().Hide(this);
    RequestRedraw();
}

void UltraCanvasRichTextEdit::SetPageView(bool enabled) {
    if (pageView == enabled) return;
    if (furnitureEdit) FinishHeaderFooterEditing();
    pageView = enabled;
    pages.clear();
    visibleAreaDirty = true;
    InvalidateDocument();
}

void UltraCanvasRichTextEdit::SetStyle(const RichTextEditStyle& s) {
    StyleSetByHand();
    style = s;
    InvalidateDocument();
}

// ===== LAYOUT =====

void UltraCanvasRichTextEdit::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
    UltraCanvasUIElement::Arrange(finalRect, ctx);
    visibleAreaDirty = true;
}

// The visible area is kept in document space - the element's pixels divided
// by the zoom - which is the space everything is laid out and hit-tested in.
// Its origin is the same in both spaces; drawing scales about it.
void UltraCanvasRichTextEdit::RecalculateVisibleArea() {
    // A fitting zoom follows the element's size before anything is measured.
    if (const float fit = FitZoom(); fit > 0.0f && std::abs(fit - zoom) > 0.001f) {
        zoom = fit;
        if (onZoomChanged) onZoomChanged(zoom);
    }
    Rect2Df bounds = TextBounds();
    const float bar = style.scrollbarWidth;
    float availableHeight = bounds.height - 2 * style.padding;
    const float vertical = (contentHeight * zoom > availableHeight) ? bar : 0.0f;
    const float pane = commentPaneShown ? style.commentPaneWidth : 0.0f;
    const float availableWidth = std::max(40.0f, bounds.width - 2 * style.padding - vertical - pane);
    // A page (and the desk either side of it) wider than the view scrolls
    // sideways.
    needsHorizontalScrollbar = false;
    if (pageView) {
        const float pageWidth = Px(EffectivePageSetup().widthPt) + 2.0f * style.pageGap;
        needsHorizontalScrollbar = pageWidth * zoom > availableWidth + 0.5f;
    }
    if (needsHorizontalScrollbar) availableHeight -= bar;
    visibleArea = Rect2Df(bounds.x + style.padding,
                          bounds.y + style.padding,
                          std::max(1.0f, availableWidth / zoom),
                          std::max(1.0f, availableHeight / zoom));
    visibleAreaDirty = false;
    UpdateColumnGeometry();
    hScrollOffset = std::clamp(hScrollOffset, 0.0f, MaxHorizontalScroll());
}

float UltraCanvasRichTextEdit::ContentWidth() const {
    return pageView ? pageWidthPx + 2.0f * style.pageGap : visibleArea.width;
}

float UltraCanvasRichTextEdit::MaxHorizontalScroll() const {
    return std::max(0.0f, ContentWidth() - visibleArea.width);
}

Point2Df UltraCanvasRichTextEdit::ToDocument(const Point2Df& p) const {
    return Point2Df(visibleArea.x + (p.x - visibleArea.x) / zoom, visibleArea.y + (p.y - visibleArea.y) / zoom);
}

Point2Df UltraCanvasRichTextEdit::ToDocument(const Point2Di& p) const {
    return ToDocument(Point2Df(static_cast<float>(p.x), static_cast<float>(p.y)));
}

Rect2Df UltraCanvasRichTextEdit::ToElement(const Rect2Df& r) const {
    return Rect2Df(visibleArea.x + (r.x - visibleArea.x) * zoom, visibleArea.y + (r.y - visibleArea.y) * zoom,
                   r.width * zoom, r.height * zoom);
}

void UltraCanvasRichTextEdit::SetZoomRange(float minimum, float maximum) {
    if (!(minimum > 0.0f) || !(maximum >= minimum)) return;
    minZoom = minimum;
    maxZoom = maximum;
    const ZoomFit fit = zoomFit;
    SetZoom(zoom);
    zoomFit = fit;
}

float UltraCanvasRichTextEdit::FitZoom() const {
    if (zoomFit == ZoomFit::Off || !pageView || printing) return 0.0f;   // printing is at 100%
    const Rect2Df bounds = TextBounds();
    // Room for the vertical scrollbar is always kept, so the fit does not
    // change as the scrollbar comes and goes.
    const float pane = commentPaneShown ? style.commentPaneWidth : 0.0f;
    const float width = bounds.width - 2 * style.padding - style.scrollbarWidth - pane;
    const float height = bounds.height - 2 * style.padding;
    if (width <= 1.0f || height <= 1.0f) return 0.0f;
    const RichPageSetup page = EffectivePageSetup();
    // WidthShare: the page alone, not the desk, is the share of the width.
    float fit = zoomFit == ZoomFit::WidthShare ? width * zoomWidthShare / Px(page.widthPt)
                                               : width / (Px(page.widthPt) + 2.0f * style.pageGap);
    if (zoomFit == ZoomFit::WholePage) fit = std::min(fit, height / (Px(page.heightPt) + 2.0f * style.pageGap));
    return std::clamp(fit, minZoom, maxZoom);
}

void UltraCanvasRichTextEdit::SetZoomFit(ZoomFit fit) {
    zoomFit = fit;
    visibleAreaDirty = true;
    RequestRedraw();
}

void UltraCanvasRichTextEdit::ZoomToWidthShare(float share) {
    if (!(share > 0.0f)) return;
    zoomWidthShare = std::clamp(share, 0.1f, 1.0f);
    SetZoomFit(ZoomFit::WidthShare);
}

void UltraCanvasRichTextEdit::SetZoom(float factor) {
    zoomFit = ZoomFit::Off;                  // a chosen zoom ends a fitting one
    factor = std::clamp(factor, minZoom, maxZoom);
    if (std::abs(factor - zoom) < 0.001f) return;
    // The scroll offset is in document pixels, so the view keeps its place.
    zoom = factor;
    visibleAreaDirty = true;
    InvalidateDocument();
    caretMoved = true;
    if (onZoomChanged) onZoomChanged(zoom);
}

void UltraCanvasRichTextEdit::SetHorizontalScrollOffset(float offset) {
    const float clamped = std::clamp(offset, 0.0f, MaxHorizontalScroll());
    if (std::abs(clamped - hScrollOffset) < 0.01f) return;
    hScrollOffset = clamped;
    RequestRedraw();
}

// ===== PAGES =====

// The document's page, or A4 portrait with 2 cm margins for a document that
// states none (Markdown, plain text) - what Writer gives a new document.
RichPageSetup UltraCanvasRichTextEdit::EffectivePageSetup() const {
    const std::shared_ptr<UCRichDocument>& document = editor.GetDocument();
    if (document && document->page.HasPage()) return document->page;
    RichPageSetup a4;
    a4.widthPt = 595.28f;
    a4.heightPt = 841.89f;
    a4.marginTopPt = a4.marginBottomPt = a4.marginLeftPt = a4.marginRightPt = 56.69f;
    a4.headerTopPt = a4.footerBottomPt = 56.69f;
    return a4;
}

// Where the text column is. In page view it is the page's, between its side
// margins, with the page centred on the desk (or at its left edge when the
// element is narrower than the page); otherwise the whole visible width.
void UltraCanvasRichTextEdit::UpdateColumnGeometry() {
    if (!pageView) {
        columnOffsetX = 0.0f;
        columnWidth = visibleArea.width;
        pageLeftX = 0.0f;
        pageWidthPx = pageHeightPx = 0.0f;
        return;
    }
    const RichPageSetup page = EffectivePageSetup();
    pageWidthPx = Px(page.widthPt);
    pageHeightPx = Px(page.heightPt);
    // Centred on the desk; when the page is wider than the view it starts a
    // desk's width in and the view scrolls sideways over it.
    pageLeftX = std::max(style.pageGap, (visibleArea.width - pageWidthPx) * 0.5f);
    const float left = Px(std::max(0.0f, page.marginLeftPt));
    const float right = Px(std::max(0.0f, page.marginRightPt));
    columnOffsetX = pageLeftX + left;
    columnWidth = std::max(24.0f, pageWidthPx - left - right);
}

namespace {

// A header or footer with its page fields spelt out for one page.
std::vector<RichDocBlock> FillPageFields(const std::vector<RichDocBlock>& blocks,
                                         int pageNumber, int pageCount, bool& hasFields) {
    std::vector<RichDocBlock> out = blocks;
    auto fill = [&](std::vector<RichTextRun>& runs) {
        for (RichTextRun& run : runs) {
            if (run.field == RichTextRun::Field::PageNumber) {
                run.text = std::to_string(pageNumber);
                hasFields = true;
            } else if (run.field == RichTextRun::Field::PageCount) {
                run.text = std::to_string(pageCount);
                hasFields = true;
            }
        }
    };
    for (RichDocBlock& block : out) {
        fill(block.runs);
        for (RichTableRow& row : block.tableRows) {
            for (RichTableCell& cell : row.cells) fill(cell.runs);
        }
    }
    return out;
}

bool HasPageFields(const std::vector<RichDocBlock>& blocks) {
    bool hasFields = false;
    FillPageFields(blocks, 1, 1, hasFields);
    return hasFields;
}

} // namespace

// Lays out a header or footer for one page. Layouts are cached by content and
// page, so only a furniture with page fields is laid out once per page.
std::shared_ptr<UltraCanvasRichTextEdit::FurnitureLayout> UltraCanvasRichTextEdit::LayoutFurniture(
        IRenderContext* ctx, const std::vector<RichDocBlock>& blocks, int pageNumber, int pageCount) {
    if (blocks.empty()) return nullptr;
    if (furnitureCacheWidth != ColumnWidth()) {
        furnitureCache.clear();
    chartCache.clear();
        furnitureCacheWidth = ColumnWidth();
    }
    const bool numbered = HasPageFields(blocks);
    const std::string key = std::to_string(reinterpret_cast<uintptr_t>(&blocks)) + "|"
                          + (numbered ? std::to_string(pageNumber) + "|" + std::to_string(pageCount) : "");
    auto found = furnitureCache.find(key);
    if (found != furnitureCache.end()) return found->second;

    auto furniture = std::make_shared<FurnitureLayout>();
    bool hasFields = false;
    furniture->blocks = FillPageFields(blocks, pageNumber, pageCount, hasFields);
    furniture->layouts.resize(furniture->blocks.size());
    float y = 0.0f;
    layingOutFurniture = true;                 // its floating pictures and frames float
    for (size_t i = 0; i < furniture->blocks.size(); i++) {
        BlockLayout& bl = furniture->layouts[i];
        BuildBlockLayout(ctx, furniture->blocks, static_cast<int>(i), bl, -1);
        bl.bounds.x = bl.textLeft;
        bl.bounds.y = y;
        y += bl.bounds.height + GapAfterBlock(furniture->blocks, static_cast<int>(i));
    }
    layingOutFurniture = false;
    furniture->height = y;
    furnitureCache[key] = furniture;
    return furniture;
}

// Page view: blocks go onto pages in order, and one that does not fit in
// what is left of a page's text area moves whole to the next page; a page
// break block ends its page. The space between two blocks is dropped at the
// top of a page. Each page's text area lies between its margins, pushed in
// further when a header or footer is taller than the margin leaves room for.
// Returns the content height.
float UltraCanvasRichTextEdit::PlaceBlocksOnPages(IRenderContext* ctx) {
    const UCRichDocument& document = *editor.GetDocument();
    const RichPageSetup page = EffectivePageSetup();
    const float gap = style.pageGap;
    const int blockCount = editor.GetBlockCount();

    // The frame of page `index`, header and footer included. The page count
    // is not known until the last block is placed, so furniture is laid for
    // `count` and the pages are re-framed once it is known.
    // `inSection` is the section the page begins in, `firstOfSection` whether
    // it is that section's first page: a section may have a header and footer
    // of its own, and its own room for them.
    auto frameFor = [&](int index, int count, const RichSectionSetup& inSection, bool firstOfSection) {
        PageFrame frame;
        frame.top = gap + static_cast<float>(index) * (pageHeightPx + gap);
        RichPageSetup page = EffectivePageSetup();
        if (inSection.marginTopPt >= 0.0f) page.marginTopPt = inSection.marginTopPt;
        if (inSection.marginBottomPt >= 0.0f) page.marginBottomPt = inSection.marginBottomPt;
        if (inSection.headerTopPt >= 0.0f) page.headerTopPt = inSection.headerTopPt;
        if (inSection.footerBottomPt >= 0.0f) page.footerBottomPt = inSection.footerBottomPt;
        const RichPageFurniture& furniture = document.FurnitureFor(inSection, firstOfSection, index);
        const bool ownSet = inSection.furniture >= 0
                            && inSection.furniture < static_cast<int>(document.sectionFurniture.size());
        frame.furnitureSet = ownSet ? inSection.furniture : -1;
        frame.firstPageFurniture = ownSet
            ? (firstOfSection && document.sectionFurniture[static_cast<size_t>(inSection.furniture)].firstPageDiffers)
            : (document.firstPageDiffers && index == 0);
        frame.header = LayoutFurniture(ctx, furniture.header, index + 1, count);
        frame.footer = LayoutFurniture(ctx, furniture.footer, index + 1, count);
        // Writer's 0.25 cm between header and text, or the document's own
        // (Word's none: RichPageSetup::furnitureSpacingPt).
        const float spacing = Px(page.furnitureSpacingPt >= 0.0f ? page.furnitureSpacingPt : 7.0f);
        frame.headerTop = frame.top + Px(page.headerTopPt > 0.0f ? page.headerTopPt : page.marginTopPt * 0.5f);
        frame.bodyTop = frame.top + Px(page.marginTopPt);
        if (frame.header) frame.bodyTop = std::max(frame.bodyTop, frame.headerTop + frame.header->height + spacing);
        const float pageBottom = frame.top + pageHeightPx;
        const float footerBottom = pageBottom - Px(page.footerBottomPt > 0.0f ? page.footerBottomPt
                                                                            : page.marginBottomPt * 0.5f);
        frame.bodyBottom = pageBottom - Px(page.marginBottomPt);
        frame.footerTop = footerBottom;
        if (frame.footer) {
            frame.footerTop = footerBottom - frame.footer->height;
            frame.bodyBottom = std::min(frame.bodyBottom, frame.footerTop - spacing);
        }
        // The page's footnotes sit at the foot of its text area.
        if (index < static_cast<int>(pageFootnoteRoom.size())) {
            frame.bodyBottom -= pageFootnoteRoom[static_cast<size_t>(index)];
        }
        // A page always keeps some room for text, whatever its furniture.
        frame.bodyBottom = std::max(frame.bodyBottom, frame.bodyTop + 24.0f);
        PlaceFurnitureFloats(ctx, frame, index + 1, count);
        return frame;
    };

    // Two passes when the page count changes what the furniture says ("Page
    // 1 / 3" can wrap differently from "Page 1 / 12"); usually one.
    int count = std::max(1, static_cast<int>(pages.size()));
    for (int pass = 0; pass < 2; pass++) {
        pages.clear();
        pages.push_back(frameFor(0, count, document.firstSection, true));
        float y = pages.back().bodyTop;
        bool pageEmpty = true;
        bool breakPending = false;
        placedFloats.clear();
        noteAreas.clear();
        std::vector<PlacedFloat> pageFloats;      // floats of the current page
        // The body wraps round its page's header and footer floats too.
        auto seedFurnitureFloats = [&]() {
            for (const PlacedFloat& placed : pages.back().furnitureFloats) {
                if (placed.wrap == RichTextRun::ImageWrap::Square || placed.wrap == RichTextRun::ImageWrap::TopAndBottom) {
                    pageFloats.push_back(placed);
                }
            }
        };
        auto keepBodyFloats = [&]() {
            for (const PlacedFloat& placed : pageFloats) {
                if (placed.blockIndex >= 0) placedFloats.push_back(placed);
            }
        };
        seedFurnitureFloats();
        // Sections of columns: blocks fill a column to the foot of the page,
        // then the next column from the section's top, then the next page.
        RichSectionSetup section = document.firstSection;
        bool sectionHasPage = true;               // the section has begun a page of its own already
        int columns = hasColumns ? std::max(1, section.columns) : 1;
        int column = 0;
        float columnTop = y;                      // where this page's columns of the section start
        float sectionBottom = y;                  // the lowest any of them reaches
        bool sectionFresh = false;                // at a section's top: no space before its first block
        auto columnX = [&]() {
            if (columns <= 1) return 0.0f;
            const float gap = Px(section.columnGapPt);
            const float width = (columnWidth - gap * static_cast<float>(columns - 1)) / static_cast<float>(columns);
            return static_cast<float>(column) * (width + gap);
        };
        auto newPage = [&]() {
            keepBodyFloats();
            pageFloats.clear();
            pages.push_back(frameFor(static_cast<int>(pages.size()), count, section, !sectionHasPage));
            sectionHasPage = true;
            seedFurnitureFloats();
            y = pages.back().bodyTop;
            pageEmpty = true;
            column = 0;
            columnTop = sectionBottom = y;
        };
        auto nextColumn = [&]() {
            if (column + 1 < columns) {
                column++;
                y = columnTop;
                pageEmpty = true;
            } else {
                newPage();
            }
        };
        for (int i = 0; i < blockCount; i++) {
            BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
            bl.slices.clear();
            const RichDocBlock& sourceBlock = editor.GetBlock(i);
            if (i > 0 && sourceBlock.sectionStart) {
                // A new section: on a new page, or below all of the last one.
                section = sourceBlock.section;
                sectionHasPage = false;
                columns = hasColumns ? std::max(1, section.columns) : 1;
                column = 0;
                if (section.newPage && pageEmpty && !breakPending && column == 0) {
                    // It starts on a page nothing is on yet: that page is its
                    // first, with its header, footer and margins.
                    pageFloats.clear();
                    pages.back() = frameFor(static_cast<int>(pages.size()) - 1, count, section, true);
                    sectionHasPage = true;
                    seedFurnitureFloats();
                    y = pages.back().bodyTop;
                    columnTop = sectionBottom = y;
                }
                if (section.newPage && !pageEmpty) {
                    breakPending = true;
                } else {
                    // Every column of the section starts at the same height.
                    y = std::max(y, sectionBottom) + (pageEmpty ? 0.0f : GapAfterBlock(i - 1));
                    columnTop = sectionBottom = y;
                    sectionFresh = true;
                }
            }
            // A column break: on in the next column - or on the next page,
            // from the last column or where there is only one.
            if (sourceBlock.columnBreakBefore && !pageEmpty && !breakPending) {
                if (column + 1 < columns) nextColumn();
                else breakPending = true;
            }
            const float before = (!pageEmpty && !sectionFresh && i > 0) ? GapAfterBlock(i - 1) : 0.0f;
            sectionFresh = false;
            // Fitted round this page's pictures first: that can change its
            // height, and so whether it fits.
            float top = pageEmpty ? y : y + before;
            // The document's first paragraph keeps its space above (a
            // title's); at the top of any later page it is dropped.
            if (i == 0 && sourceBlock.spaceBeforePt > 0.0f) top += Px(sourceBlock.spaceBeforePt);
            if (breakPending) {
                newPage();
                breakPending = false;
                top = FlowAroundFloats(ctx, i, y, pageFloats);
            } else {
                std::vector<PlacedFloat> trial = pageFloats;
                top = FlowAroundFloats(ctx, i, top, trial);
                // A picture or frame of its own that text flows round and
                // that reaches past the page's foot goes to the next page
                // with its paragraph (it was cut by the page's edge) - if a
                // page can hold it at all.
                bool floatOverflows = false;
                for (const PlacedFloat& placed : trial) {
                    if (placed.blockIndex != i || placed.inCell) continue;
                    if (placed.wrap != RichTextRun::ImageWrap::Square && placed.wrap != RichTextRun::ImageWrap::TopAndBottom) continue;
                    const float bodyHeight = pages.back().bodyBottom - pages.back().bodyTop;
                    floatOverflows = floatOverflows || (placed.rect.y + placed.rect.height > pages.back().bodyBottom + 0.5f
                                                        && placed.rect.height <= bodyHeight
                                                        && placed.rect.y >= pages.back().bodyTop - 0.5f);
                }
                if (floatOverflows && !pageEmpty && columns <= 1) {
                    newPage();
                    top = FlowAroundFloats(ctx, i, y, pageFloats);
                } else if (pageEmpty || top + bl.bounds.height <= pages.back().bodyBottom) {
                    pageFloats = std::move(trial);
                }
            }
            // A heading keeps with the start of what follows it: alone at the
            // foot of a page it goes to the next one.
            float keepWithNext = 0.0f;
            if (editor.GetBlock(i).type == RichBlockType::Heading && i + 1 < blockCount) {
                const std::vector<float> next = PageBreakCandidates(i + 1);
                const float nextHeight = blockLayouts[static_cast<size_t>(i + 1)].bounds.height;
                keepWithNext = GapAfterBlock(i) + (next.empty() ? std::min(nextHeight, pageHeightPx * 0.25f) : next.front());
            }
            const float bodyBottom = pages.back().bodyBottom;
            if (columns > 1 && top + bl.bounds.height > bodyBottom) {
                // In columns a block moves whole to the next column, or on
                // to the next page; one taller than a whole column stays at
                // the top of a page's first column and runs past its foot.
                for (int guard = 0; guard < 2 * columns + 2 && top + bl.bounds.height > pages.back().bodyBottom
                                    && !(column == 0 && std::abs(y - pages.back().bodyTop) < 0.5f); guard++) {
                    nextColumn();
                    top = FlowAroundFloats(ctx, i, y, pageFloats);
                }
            } else if (top + bl.bounds.height + keepWithNext > bodyBottom) {
                std::vector<float> candidates = keepWithNext > 0.0f ? std::vector<float>{} : PageBreakCandidates(i);
                const float available = bodyBottom - top;
                const bool someFits = !candidates.empty() && candidates.front() <= available;
                if (!someFits && !pageEmpty) {
                    // Nothing of it fits here: it starts on the next page.
                    newPage();
                    top = FlowAroundFloats(ctx, i, y, pageFloats);
                }
                // Still longer than what is left: it runs on over pages.
                if (top + bl.bounds.height > pages.back().bodyBottom && keepWithNext <= 0.0f) {
                    if (candidates.empty() && bl.layout) {
                        // Too short for widow and orphan control, but too tall
                        // for a page: break between any two lines.
                        for (const LayoutLineExtent& line : bl.layout->GetLineExtents()) {
                            if (line.top > 0.0f) candidates.push_back(line.top);
                        }
                    }
                    float from = 0.0f;
                    while (!candidates.empty()) {
                        const float header = bl.slices.empty() ? 0.0f : bl.headerRowsHeight;
                        const float room = pages.back().bodyBottom - top - header;
                        if (bl.bounds.height - from <= room) break;
                        float cut = -1.0f;
                        for (float c : candidates) {
                            // The header rows alone on a page are no use.
                            if (bl.slices.empty() && c <= bl.headerRowsHeight + 0.5f) continue;
                            if (c > from + 0.5f && c - from <= room) cut = c;
                        }
                        // Not even one piece fits a whole page: take the
                        // smallest and let it overflow.
                        if (cut < 0.0f) {
                            for (float c : candidates) {
                                if (c > from + 0.5f) { cut = c; break; }
                            }
                        }
                        if (cut < 0.0f) break;
                        bl.slices.push_back({from, cut, top, header});
                        from = cut;
                        newPage();
                        top = y;
                    }
                    if (!bl.slices.empty()) {
                        const float header = bl.headerRowsHeight;
                        bl.slices.push_back({from, bl.bounds.height, top, header});
                    }
                }
            }
            bl.bounds.y = bl.slices.empty() ? top : bl.slices.front().top;
            bl.bounds.x = bl.textLeft;
            bl.columnX = columnX();
            y = BlockVisualBottom(bl);
            sectionBottom = std::max(sectionBottom, y);
            pageEmpty = false;
            if (editor.GetBlock(i).type == RichBlockType::PageBreak) breakPending = true;
        }
        // Endnotes after the body (below all of its columns), going on to
        // further pages as they need.
        y = std::max(y, sectionBottom);
        const std::vector<std::string> marks = document.NoteMarks();
        std::vector<bool> placed(document.notes.size(), false);
        const float ruleSpace = NoteRuleSpace();
        bool firstEndnote = true;
        for (const UCRichDocument::NoteReference& reference : document.NoteReferences()) {
            const size_t note = static_cast<size_t>(reference.noteIndex);
            if (placed[note] || document.notes[note].kind != RichNote::Kind::Endnote) continue;
            placed[note] = true;
            NoteArea area;
            area.noteIndex = reference.noteIndex;
            area.layout = LayoutNote(ctx, reference.noteIndex, marks[note]);
            if (!area.layout) continue;
            area.ruleAbove = firstEndnote;
            const float above = firstEndnote ? ruleSpace : style.blockSpacing;
            float top = pageEmpty ? y : y + above;
            if (breakPending || (!pageEmpty && top + area.layout->height > pages.back().bodyBottom)) {
                newPage();
                breakPending = false;
                top = y + (firstEndnote ? ruleSpace : 0.0f);
            }
            area.page = static_cast<int>(pages.size()) - 1;
            area.top = top;
            y = top + area.layout->height;
            pageEmpty = false;
            firstEndnote = false;
            noteAreas.push_back(std::move(area));
        }
        keepBodyFloats();
        if (static_cast<int>(pages.size()) == count) break;
        count = static_cast<int>(pages.size());
    }
    return pages.back().top + pageHeightPx + gap;
}

// Where a floating picture or text frame goes: across within the column or
// the page, down from its paragraph's top (`paragraphTop`, `paragraphHeight`)
// or within `page` or its text area - at the paragraph when there is no page
// (the continuous view). A text frame is laid out, its page fields filled in
// for `page`, to know its height.
UltraCanvasRichTextEdit::PlacedFloat UltraCanvasRichTextEdit::PlaceFloat(
        IRenderContext* ctx, const BlockLayout::InlineImage& image, float paragraphTop, float paragraphHeight,
        const PageFrame* page, int pageNumber, int pageCount) {
    using Origin = RichTextRun::FloatOrigin;
    using VAlign = RichTextRun::FloatVerticalAlign;
    const RichPageSetup pageSetup = EffectivePageSetup();
    PlacedFloat placed;
    placed.byteOffset = image.byteOffset;
    placed.wrap = image.wrap;
    placed.image = image.image;
    placed.rotationDeg = image.rotationDeg;
    float height = image.height;
    if (image.frameIndex >= 0) {
        // A text frame is as tall as its text, and at least its own height.
        const float inset = TextFrameInset(image.frameIndex);
        placed.frameIndex = image.frameIndex;
        placed.frameContent = LayoutTextFrame(ctx, image.frameIndex, std::max(8.0f, image.width - 2.0f * inset),
                                              pageNumber, pageCount);
        if (placed.frameContent) height = std::max(height, placed.frameContent->height + 2.0f * inset);
        // A drawing is as tall as it was drawn - a rule has no height at
        // all; a box of text at least holds a line.
        const UCRichDocument& document = *editor.GetDocument();
        const bool drawingOnly = image.frameIndex < static_cast<int>(document.frames.size())
            && document.frames[static_cast<size_t>(image.frameIndex)].IsDrawing() && !placed.frameContent;
        if (!drawingOnly) height = std::max(height, 2.0f * inset + 8.0f);
    }
    const float column = ColumnWidth();
    // Across: within the column, or within the page (whose left edge lies
    // a margin left of the column).
    const bool fromPage = image.horizontalFrom == Origin::Page;
    const float areaLeft = fromPage ? -Px(pageSetup.marginLeftPt) : 0.0f;
    const float areaWidth = fromPage ? Px(pageSetup.widthPt) : column;
    float x = 0.0f;
    switch (image.floatAlign) {
        case RichTextAlign::Right:  x = areaLeft + areaWidth - image.width; break;
        case RichTextAlign::Center: x = areaLeft + (areaWidth - image.width) * 0.5f; break;
        case RichTextAlign::Default: x = areaLeft + image.offsetX; break;
        default: x = areaLeft; break;
    }
    // Kept on the sheet: in the column when it is aligned in it, anywhere on
    // the page when the document says where (an offset may reach into a margin).
    const bool anywhere = fromPage || image.floatAlign == RichTextAlign::Default;
    const float minX = anywhere ? -Px(pageSetup.marginLeftPt) : 0.0f;
    const float maxX = anywhere ? column + Px(pageSetup.marginRightPt) - image.width : column - image.width;
    x = std::clamp(x, minX, std::max(minX, maxX));
    // Down: from the paragraph's top, or within the page or its text area.
    float areaTop = paragraphTop, areaHeight = std::max(paragraphHeight, height);
    float offsetY = image.offsetY;
    if (image.verticalFrom != Origin::Paragraph) {
        if (page) {
            areaTop = image.verticalFrom == Origin::Page ? page->top : page->bodyTop;
            areaHeight = image.verticalFrom == Origin::Page ? pageHeightPx : page->bodyBottom - page->bodyTop;
        } else {
            offsetY = 0.0f;
        }
    }
    float y = areaTop + offsetY;
    if (image.verticalAlign == VAlign::Middle) y = areaTop + (areaHeight - height) * 0.5f;
    else if (image.verticalAlign == VAlign::Bottom) y = areaTop + areaHeight - height;
    placed.rect = Rect2Df(x, y, image.width, height);
    placed.areaLeft = areaLeft;
    placed.areaTop = areaTop;
    // Text passes beside a square-wrapped picture at a side of the column; a
    // centred one leaves no useful room either side.
    placed.beside = image.wrap == RichTextRun::ImageWrap::Square && image.floatAlign != RichTextAlign::Center;
    return placed;
}

// A header's or footer's floating pictures and frames on its page: placed
// from the page (or the header's own paragraphs), drawn with it, and wrapped
// round by the page's body text.
void UltraCanvasRichTextEdit::PlaceFurnitureFloats(IRenderContext* ctx, PageFrame& frame,
                                                   int pageNumber, int pageCount) {
    frame.furnitureFloats.clear();
    const PageFrame* page = pageView ? &frame : nullptr;
    auto place = [&](const std::shared_ptr<FurnitureLayout>& furniture, float top, bool footer) {
        if (!furniture) return;
        for (const BlockLayout& bl : furniture->layouts) {
            for (const BlockLayout::InlineImage& image : bl.inlineImages) {
                if (!image.floating) continue;
                PlacedFloat placed = PlaceFloat(ctx, image, top + bl.bounds.y, bl.bounds.height, page,
                                                pageNumber, pageCount);
                placed.blockIndex = -1;           // not the body's: picked up only while its part is edited
                placed.inFooter = footer;
                frame.furnitureFloats.push_back(std::move(placed));
            }
            // ...and those its tables' cells float.
            PlaceCellFloats(ctx, bl, top + bl.bounds.y, page, pageNumber, pageCount, [&](PlacedFloat placed) {
                placed.blockIndex = -1;
                placed.inFooter = footer;
                frame.furnitureFloats.push_back(std::move(placed));
            });
        }
    };
    place(frame.header, pageView ? frame.headerTop : 0.0f, false);
    place(frame.footer, frame.footerTop, true);
}

// A table's: what its cells float (behind or in front of the text) is
// placed from the cell's text - across from its left edge, down from the
// line the anchor stands in - and may reach over the whole table. `top` is
// the table's.
void UltraCanvasRichTextEdit::PlaceCellFloats(IRenderContext* ctx, const BlockLayout& bl, float top,
                                              const PageFrame* page, int pageNumber, int pageCount,
                                              const std::function<void(PlacedFloat)>& take) {
    for (const auto& cell : bl.cells) {
        if (!cell || !cell->layout) continue;
        for (const BlockLayout::InlineImage& image : cell->inlineImages) {
            if (!image.floating) continue;
            // The top of the anchor's line (its own place is on the baseline).
            Rect2Di anchor = cell->layout->IndexToPos(image.byteOffset);
            for (const LayoutLineExtent& line : cell->layout->GetLineExtents()) {
                if (image.byteOffset >= line.startByte && image.byteOffset <= line.startByte + line.lengthBytes) {
                    anchor.y = static_cast<int>(std::lround(line.top));
                    break;
                }
            }
            const float cellLeft = bl.columnX + cell->bounds.x + cell->textLeft;
            const float cellWidth = std::max(1.0f, cell->bounds.width - 2.0f * cell->textLeft);
            const float lineTop = top + cell->bounds.y + cell->textTop + static_cast<float>(anchor.y);
            PlacedFloat placed = PlaceFloat(ctx, image, lineTop, 0.0f, page, pageNumber, pageCount);
            if (image.horizontalFrom != RichTextRun::FloatOrigin::Page) {
                switch (image.floatAlign) {
                    case RichTextAlign::Right:  placed.rect.x = cellLeft + cellWidth - image.width; break;
                    case RichTextAlign::Center: placed.rect.x = cellLeft + (cellWidth - image.width) * 0.5f; break;
                    case RichTextAlign::Default: placed.rect.x = cellLeft + image.offsetX; break;
                    default: placed.rect.x = cellLeft; break;
                }
                placed.areaLeft = cellLeft;
            }
            placed.inCell = true;
            take(std::move(placed));
        }
    }
}

float UltraCanvasRichTextEdit::FlowAroundFloats(IRenderContext* ctx, int index, float top,
                                                std::vector<PlacedFloat>& pageFloats) {
    BlockLayout& bl = blockLayouts[static_cast<size_t>(index)];
    // Text goes on right below a picture it may not pass: Word and Writer
    // keep no distance above or below unless the picture states one (the
    // model has none), only at its sides.
    const float gap = 0.0f;
    // A block starting beside a picture text may not pass goes below it -
    // and so does one whose first line would not fit above the picture (it
    // started a hair above it and ran through it).
    float lineAbove = 0.0f;
    if (bl.layout) {
        const std::vector<LayoutLineExtent> lines = bl.layout->GetLineExtents();
        if (!lines.empty()) lineAbove = lines.front().height;
    }
    for (bool moved = true; moved;) {
        moved = false;
        for (const PlacedFloat& placed : pageFloats) {
            if (placed.beside || placed.wrap == RichTextRun::ImageWrap::BehindText
                || placed.wrap == RichTextRun::ImageWrap::InFrontOfText) continue;
            if (top + lineAbove > placed.rect.y + 0.5f && top < placed.rect.y + placed.rect.height + gap) {
                top = placed.rect.y + placed.rect.height + gap;
                moved = true;
            }
        }
    }
    // The block's own floating pictures and text frames: by default at its
    // top; from the page or its text area when they say so.
    bool ownBelow = false;
    float ownBottom = top;
    float ownTop = std::numeric_limits<float>::max();
    const PageFrame* onPage = pageView && !pages.empty() ? &pages.back() : nullptr;
    for (const BlockLayout::InlineImage& image : bl.inlineImages) {
        if (!image.floating) continue;
        PlacedFloat placed = PlaceFloat(ctx, image, top, bl.bounds.height, onPage);
        placed.blockIndex = index;
        if (image.wrap == RichTextRun::ImageWrap::TopAndBottom || (!placed.beside
            && image.wrap == RichTextRun::ImageWrap::Square)) {
            ownBelow = true;
            ownBottom = std::max(ownBottom, placed.rect.y + placed.rect.height + gap);
            ownTop = std::min(ownTop, placed.rect.y);
        }
        pageFloats.push_back(std::move(placed));
    }
    PlaceCellFloats(ctx, bl, top, onPage, 0, 0, [&](PlacedFloat placed) {
        placed.blockIndex = index;
        pageFloats.push_back(std::move(placed));
    });
    // Its text goes on below its own top-and-bottom picture: the lines that
    // fit above the picture stay there (a picture set lower down in its
    // paragraph), the rest continue below it; with no room above, all of it
    // starts below.
    float jumpFrom = 0.0f, jumpTo = 0.0f;
    if (ownBelow) {
        float firstLine = static_cast<float>(style.baseFont.fontSize) * 1.3f;
        if (bl.layout) {
            const std::vector<LayoutLineExtent> lines = bl.layout->GetLineExtents();
            if (!lines.empty()) firstLine = lines.front().height;
        }
        if (ownTop - top >= firstLine && bl.layout) {
            jumpFrom = ownTop - top;
            jumpTo = ownBottom - top;
        } else {
            top = ownBottom;
        }
    }

    // Beside square-wrapped pictures, the block is narrowed - down to the
    // last of them; its lines below take the full width again.
    float left = 0.0f, right = 0.0f, until = 0.0f;
    const float height = std::max(bl.bounds.height, 1.0f);
    for (const PlacedFloat& placed : pageFloats) {
        if (!placed.beside) continue;
        if (placed.rect.y + placed.rect.height <= top || placed.rect.y >= top + height) continue;
        const float middle = placed.rect.x + placed.rect.width * 0.5f;
        if (middle < ColumnWidth() * 0.5f) left = std::max(left, placed.rect.x + placed.rect.width + gap);
        else right = std::max(right, ColumnWidth() - placed.rect.x + gap);
        until = std::max(until, placed.rect.y + placed.rect.height - top);
    }
    // Never so narrow that nothing fits: then the text goes below instead.
    if (left + right > ColumnWidth() - 48.0f) {
        float below = top;
        for (const PlacedFloat& placed : pageFloats) {
            if (placed.beside && placed.rect.y < top + height) below = std::max(below, placed.rect.y + placed.rect.height + gap);
        }
        top = below;
        left = right = 0.0f;
    }
    if (left <= 0.0f && right <= 0.0f) until = 0.0f;
    if (std::abs(left - bl.intrudeLeft) > 0.5f || std::abs(right - bl.intrudeRight) > 0.5f
        || std::abs(until - bl.intrudeUntil) > 0.5f
        || std::abs(jumpFrom - bl.jumpFrom) > 0.5f || std::abs(jumpTo - bl.jumpTo) > 0.5f) {
        bl.intrudeLeft = left;
        bl.intrudeRight = right;
        bl.intrudeUntil = until;
        bl.jumpFrom = jumpFrom;
        bl.jumpTo = jumpTo;
        if (bl.valid) BuildBlockLayout(ctx, index);
        else bl.textLeft = std::max(0.0f, BlockIndentFor(editor.GetBlock(index)) + left);
    }
    return top;
}

void UltraCanvasRichTextEdit::DrawFloats(IRenderContext* ctx, bool behindText) {
    const float viewTop = scrollOffset, viewBottom = scrollOffset + visibleArea.height;
    for (const PlacedFloat& placed : placedFloats) {
        if ((placed.wrap == RichTextRun::ImageWrap::BehindText) != behindText) continue;
        if (placed.rect.y + placed.rect.height < viewTop || placed.rect.y > viewBottom) continue;
        // On its paragraph's page and no further: a banner taller or wider
        // than the sheet, or one that starts above it, is cut by its edges
        // (it showed on the page before, and on the desk between them).
        const PageFrame* page = nullptr;
        if (pageView && !furnitureEdit && placed.blockIndex >= 0
            && placed.blockIndex < static_cast<int>(blockLayouts.size())) {
            const float anchorY = blockLayouts[static_cast<size_t>(placed.blockIndex)].bounds.y;
            for (const PageFrame& frame : pages) {
                if (frame.top > anchorY) break;
                page = &frame;
            }
        }
        if (!page) {
            DrawPlacedFloat(ctx, placed);
            continue;
        }
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(visibleArea.x + pageLeftX, visibleArea.y + page->top - scrollOffset,
                              pageWidthPx, pageHeightPx));
        DrawPlacedFloat(ctx, placed);
        ctx->PopState();
    }
}

void UltraCanvasRichTextEdit::DrawPlacedFloat(IRenderContext* ctx, const PlacedFloat& placed) {
    const Rect2Dd target(ColumnLeft() + placed.rect.x, visibleArea.y + placed.rect.y - scrollOffset,
                         placed.rect.width, placed.rect.height);
    if (placed.frameIndex >= 0) {
        DrawTextFrame(ctx, placed, target);
        return;
    }
    // A turned picture: its box turned about its centre.
    const bool turned = placed.rotationDeg != 0.0f;
    Rect2Dd box = target;
    if (turned) {
        ctx->PushState();
        ctx->Translate(target.x + target.width * 0.5, target.y + target.height * 0.5);
        ctx->Rotate(static_cast<double>(placed.rotationDeg) * 3.14159265358979323846 / 180.0);
        box = Rect2Dd(-target.width * 0.5, -target.height * 0.5, target.width, target.height);
    }
    if (placed.image) {
        ctx->DrawImage(*placed.image, box, ImageFitMode::Fill);
    } else {
        ctx->DrawFilledRectangle(box, Colors::Transparent, 1.0f, style.imagePlaceholderColor);
    }
    if (turned) ctx->PopState();
}

// A text frame: its fill, its border, then its paragraphs inside them.
void UltraCanvasRichTextEdit::DrawTextFrame(IRenderContext* ctx, const PlacedFloat& placed, const Rect2Dd& target) {
    const RichTextFrame* frame = editor.GetDocument()->frames.size() > static_cast<size_t>(placed.frameIndex)
        ? &editor.GetDocument()->frames[static_cast<size_t>(placed.frameIndex)] : nullptr;
    if (!frame) return;
    if (placed.wordsOnly) {
        // Its paragraphs as they stand in the text of the frame around it.
    } else if (frame->IsDrawing()) {
        // A drawing: its shapes, scaled from the box they were drawn for to
        // the frame's (once it has been resized), then its words over them.
        const double drawnWidth = Px(frame->drawingWidthPt), drawnHeight = Px(frame->drawingHeightPt);
        if (frame->chart.IsChart()) {
            // A chart: the chart engine draws its data, laid out for the
            // size it was made for and scaled into the frame's. (Its shapes
            // and their words are the same chart as a drawing: not drawn.)
            const Size2Di natural(static_cast<int>(std::lround(drawnWidth > 0.0 ? drawnWidth : target.width)),
                                  static_cast<int>(std::lround(drawnHeight > 0.0 ? drawnHeight : target.height)));
            // (On a dark page its axes and words take the view's ink.)
            const Color& page = pageView ? style.pageColor : style.backgroundColor;
            const bool darkPage = page.r + page.g + page.b < 3 * 128;
            if (DrawRichDocumentChart(ctx, frame->chart, target, natural, &chartCache[placed.frameIndex],
                                      darkPage ? style.textColor : Color(0, 0, 0, 0))) return;
        }
        const double scaleX = drawnWidth > 0.0 ? target.width / drawnWidth : 1.0;
        const double scaleY = drawnHeight > 0.0 ? target.height / drawnHeight : 1.0;
        ctx->PushState();
        ctx->Translate(target.x, target.y);
        if (scaleX > 0.0 && scaleY > 0.0 && (scaleX != 1.0 || scaleY != 1.0)) ctx->Scale(scaleX, scaleY);
        for (const RichShape& shape : frame->shapes) DrawShape(ctx, shape, 0.0, 0.0, 0);
        ctx->PopState();
    }
    if (!placed.wordsOnly && !frame->backgroundColor.empty()) {
        ctx->DrawFilledRectangle(target, DocumentColor(frame->backgroundColor, Colors::Transparent),
                                 0.0f, Colors::Transparent);
    }
    if (placed.wordsOnly) {
    } else if (frame->border.IsVisible()) {
        const double width = std::max(1.0, static_cast<double>(Px(frame->border.widthPt)));
        const double half = width * 0.5;
        ctx->DrawFilledRectangle(Rect2Dd(target.x + half, target.y + half, target.width - width, target.height - width),
                                 Colors::Transparent, static_cast<float>(width),
                                 DocumentColor(frame->border.color, style.textColor));
    } else if (!readOnly && !printing && !frame->IsDrawing() && !frame->nestedTable) {
        // An editable view shows where a borderless frame is, as Writer does
        // (on the screen: a print or a PDF has no such line).
        ctx->DrawFilledRectangle(target, Colors::Transparent, 1.0f, style.tableGuideColor);
    }
    if (!placed.frameContent) return;
    const float inset = placed.wordsOnly ? 0.0f : TextFrameInset(placed.frameIndex);
    const FurnitureLayout& content = *placed.frameContent;
    // Words centred or at the foot of a frame taller than they are.
    float down = 0.0f;
    const float room = static_cast<float>(target.height) - 2.0f * inset - content.height;
    if (room > 0.0f && frame->textAnchor == RichShape::TextAnchor::Middle) down = room * 0.5f;
    else if (room > 0.0f && frame->textAnchor == RichShape::TextAnchor::Bottom) down = room;
    ctx->PushState();
    ctx->ClipRect(target);
    for (size_t i = 0; i < content.layouts.size(); i++) {
        const BlockLayout& bl = content.layouts[i];
        RenderBlock(ctx, content.blocks, static_cast<int>(i), bl,
                    static_cast<float>(target.x) + inset,
                    static_cast<float>(target.y) + inset + down + bl.bounds.y, -1);
    }
    ctx->PopState();
}

// The outline of `shape` in the box (x, y, w, h), as the current path.
void UltraCanvasRichTextEdit::TraceShape(IRenderContext* ctx, const RichShape& shape,
                                         double x, double y, double w, double h) {
    using Kind = RichShape::Kind;
    using Op = RichShape::PathPoint::Op;
    ctx->ClearPath();
    switch (shape.kind) {
        case Kind::Rectangle:
            ctx->Rect(x, y, w, h);
            break;
        case Kind::RoundRectangle: {
            const double radius = std::clamp(static_cast<double>(shape.cornerRadius), 0.0, 0.5) * std::min(w, h);
            if (radius > 0.0 && w > 0.0 && h > 0.0) ctx->RoundedRect(x, y, w, h, radius);
            else ctx->Rect(x, y, w, h);
            break;
        }
        case Kind::Ellipse:
            if (w > 0.0 && h > 0.0) ctx->Ellipse(x + w * 0.5, y + h * 0.5, w * 0.5, h * 0.5, 0.0);
            break;
        case Kind::Line:
            ctx->MoveTo(x, y);
            ctx->LineTo(x + w, y + h);
            break;
        case Kind::Path:
            for (const RichShape::PathPoint& point : shape.path) {
                switch (point.op) {
                    case Op::Move: ctx->MoveTo(x + point.x * w, y + point.y * h); break;
                    case Op::Line: ctx->LineTo(x + point.x * w, y + point.y * h); break;
                    case Op::Curve:
                        ctx->BezierCurveTo(x + point.c1x * w, y + point.c1y * h, x + point.c2x * w,
                                           y + point.c2y * h, x + point.x * w, y + point.y * h);
                        break;
                    case Op::Close: ctx->ClosePath(); break;
                }
            }
            break;
        case Kind::Group:
            break;
    }
}

// An arrowhead at `tip`, pointing away from `from`.
static void DrawArrowhead(IRenderContext* ctx, double fromX, double fromY, double tipX, double tipY,
                          double lineWidth, const Color& color) {
    const double dx = tipX - fromX, dy = tipY - fromY;
    const double length = std::hypot(dx, dy);
    if (length < 0.01) return;
    const double ux = dx / length, uy = dy / length;
    const double size = std::max(6.0, lineWidth * 3.5);
    const double baseX = tipX - ux * size, baseY = tipY - uy * size;
    ctx->ClearPath();
    ctx->MoveTo(tipX, tipY);
    ctx->LineTo(baseX - uy * size * 0.5, baseY + ux * size * 0.5);
    ctx->LineTo(baseX + uy * size * 0.5, baseY - ux * size * 0.5);
    ctx->ClosePath();
    ctx->SetFillPaint(color);
    ctx->FillPathPreserve();
    ctx->ClearPath();
}

// A drawn shape, its box from (originX, originY): turned and mirrored about
// its centre, filled, outlined; a group draws its members in its box; a
// member's words go in its box, turned with it but never mirrored.
void UltraCanvasRichTextEdit::DrawShape(IRenderContext* ctx, const RichShape& shape,
                                        double originX, double originY, int depth) {
    if (depth > 8) return;
    const UCRichDocument& document = *editor.GetDocument();
    const double x = originX + Px(shape.xPt), y = originY + Px(shape.yPt);
    const double w = Px(shape.widthPt), h = Px(shape.heightPt);
    const double cx = x + w * 0.5, cy = y + h * 0.5;
    constexpr double kDegrees = 3.14159265358979323846 / 180.0;
    ctx->PushState();
    if (shape.rotationDeg != 0.0f || shape.flipH || shape.flipV) {
        ctx->Translate(cx, cy);
        if (shape.rotationDeg != 0.0f) ctx->Rotate(shape.rotationDeg * kDegrees);
        ctx->Scale(shape.flipH ? -1.0 : 1.0, shape.flipV ? -1.0 : 1.0);
        ctx->Translate(-cx, -cy);
    }
    if (shape.kind == RichShape::Kind::Group) {
        for (const RichShape& member : shape.children) DrawShape(ctx, member, x, y, depth + 1);
    } else {
        if (shape.mediaIndex >= 0 && shape.mediaIndex < static_cast<int>(document.media.size())) {
            // A picture in a group.
            const RichDocMedia& media = document.media[static_cast<size_t>(shape.mediaIndex)];
            std::shared_ptr<UCImage>& image = shapeImages[{media.data.data(), media.data.size()}];
            if (!image) image = LoadDocumentPicture(media);
            if (image) ctx->DrawImage(*image, Rect2Dd(x, y, w, h), ImageFitMode::Fill);
        }
        // Its shadow first, under it: the outline moved and filled, with a
        // few ever wider, faint outlines round it where its edge is soft.
        if (shape.HasShadow() && shape.IsClosed() && (!shape.fillColor.empty() || shape.mediaIndex >= 0)
            && w > 0.0 && h > 0.0) {
            Color shadow = ParseHexColor(shape.shadowColor, Color(128, 128, 128));
            const double opacity = std::clamp(static_cast<double>(shape.shadowOpacity), 0.0, 1.0);
            const double sx = x + Px(shape.shadowOffsetXPt), sy = y + Px(shape.shadowOffsetYPt);
            const double blur = Px(std::max(0.0f, shape.shadowBlurPt));
            const int rings = blur > 0.5 ? 4 : 0;
            for (int ring = rings; ring >= 1; --ring) {
                shadow.a = static_cast<uint8_t>(std::lround(255.0 * opacity * 0.16));
                TraceShape(ctx, shape, sx, sy, w, h);
                ctx->SetStrokePaint(shadow);
                ctx->SetStrokeWidth(2.0 * blur * ring / rings);
                ctx->Stroke();
            }
            shadow.a = static_cast<uint8_t>(std::lround(255.0 * opacity * (rings > 0 ? 0.6 : 1.0)));
            TraceShape(ctx, shape, sx, sy, w, h);
            ctx->SetFillPaint(shadow);
            ctx->Fill();
        }
        TraceShape(ctx, shape, x, y, w, h);
        if (shape.IsClosed() && shape.HasGradient() && shape.mediaIndex < 0 && w > 0.0 && h > 0.0) {
            std::vector<GradientStop> stops;
            for (const RichShape::GradientStop& stop : shape.gradientStops) {
                stops.emplace_back(std::clamp(static_cast<double>(stop.position), 0.0, 1.0),
                                   DocumentColor(stop.color, Colors::Transparent));
            }
            std::shared_ptr<IPaintPattern> pattern;
            if (shape.gradientRadial) {
                // From its centre to the farthest corner.
                const double gx = x + w * std::clamp(static_cast<double>(shape.gradientCenterX), 0.0, 1.0);
                const double gy = y + h * std::clamp(static_cast<double>(shape.gradientCenterY), 0.0, 1.0);
                const double reach = std::hypot(std::max(gx - x, x + w - gx), std::max(gy - y, y + h - gy));
                pattern = ctx->CreateRadialGradientPattern(gx, gy, 0.0, gx, gy, std::max(1.0, reach), stops);
            } else {
                // Across the box at its angle: from the side it starts on to
                // the opposite one, through the centre.
                const double angle = static_cast<double>(shape.gradientAngleDeg) * kDegrees;
                const double ux = std::cos(angle), uy = std::sin(angle);
                const double half = (std::abs(w * ux) + std::abs(h * uy)) * 0.5;
                pattern = ctx->CreateLinearGradientPattern(cx - ux * half, cy - uy * half, cx + ux * half,
                                                           cy + uy * half, stops);
            }
            if (pattern) ctx->SetFillPaint(pattern);
            else ctx->SetFillPaint(DocumentColor(shape.gradientStops.front().color, Colors::Transparent));
            ctx->FillPathPreserve();
        } else if (shape.IsClosed() && shape.HasPictureFill() && shape.mediaIndex < 0
                   && shape.fillMediaIndex < static_cast<int>(document.media.size())) {
            // A picture fill: the picture repeated at its own size (a 96 DPI
            // pixel is a pixel of the page), or stretched over the box, inside
            // the outline.
            const RichDocMedia& media = document.media[static_cast<size_t>(shape.fillMediaIndex)];
            std::shared_ptr<UCImage>& image = shapeImages[{media.data.data(), media.data.size()}];
            if (!image) image = LoadDocumentPicture(media);
            if (image && image->GetWidth() > 0 && image->GetHeight() > 0 && w > 0.0 && h > 0.0) {
                ctx->PushState();
                ctx->ClipPath();
                std::shared_ptr<IPaintPattern> pattern;
                if (shape.fillPictureTiled) {
                    // A tile of the picture's own size (a metafile's, not the
                    // twice as large pixels it is drawn in).
                    const Size2Df tile = PictureOwnSizePx(media, image.get()).value_or(Size2Df(1.0f, 1.0f));
                    const int tileW = std::max(1, static_cast<int>(std::lround(tile.width)));
                    const int tileH = std::max(1, static_cast<int>(std::lround(tile.height)));
                    auto pixmap = image->GetPixmap(tileW, tileH, ImageFitMode::Fill, ctx->GetDeviceScale());
                    if (pixmap) {
                        pattern = ctx->CreatePixmapPattern(*pixmap, Rect2Dd(x, y, tileW, tileH), PatternExtend::Repeat);
                    }
                }
                if (pattern) {
                    ctx->SetFillPaint(pattern);
                    ctx->FillRectangle(Rect2Dd(x, y, w, h));
                } else {
                    ctx->DrawImage(*image, Rect2Dd(x, y, w, h), ImageFitMode::Fill);
                }
                ctx->PopState();
                TraceShape(ctx, shape, x, y, w, h);      // the clip took the outline
            } else if (!shape.fillColor.empty()) {
                ctx->SetFillPaint(DocumentColor(shape.fillColor, Colors::Transparent));
                ctx->FillPathPreserve();
            }
        } else if (shape.IsClosed() && shape.HasPattern() && !shape.fillColor.empty() && shape.mediaIndex < 0) {
            // A pattern: its 8 x 8 tile, one pixel per dot at 100%, repeated
            // from the box's corner.
            const Color fore = DocumentColor(shape.fillColor, Colors::Black);
            const Color back = shape.patternBackColor.empty() ? Colors::Transparent
                                                              : DocumentColor(shape.patternBackColor, Colors::White);
            auto argb = [](const Color& c) {
                return (static_cast<uint32_t>(c.a) << 24) | (static_cast<uint32_t>(c.r) << 16)
                     | (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
            };
            std::shared_ptr<IPaintPattern> pattern;
            UCPixmap tile;
            if (tile.Init(8, 8)) {
                for (int ty = 0; ty < 8; ++ty) {
                    for (int tx = 0; tx < 8; ++tx) {
                        tile.SetPixel(tx, ty, argb(RichShape::PatternBit(shape.fillPattern, tx, ty) ? fore : back));
                    }
                }
                tile.MarkDirty();
                pattern = ctx->CreatePixmapPattern(tile, Rect2Dd(x, y, Px(6.0f), Px(6.0f)), PatternExtend::Repeat);
            }
            if (pattern) {
                ctx->SetFillPaint(pattern);
            } else {
                // No pattern support: the colour it looks like from afar.
                int on = 0;
                for (int i = 0; i < 64; ++i) on += RichShape::PatternBit(shape.fillPattern, i % 8, i / 8) ? 1 : 0;
                const float share = static_cast<float>(on) / 64.0f;
                auto mix = [&](uint8_t a, uint8_t b) {
                    return static_cast<uint8_t>(std::lround(static_cast<float>(a) * share + static_cast<float>(b) * (1.0f - share)));
                };
                ctx->SetFillPaint(shape.patternBackColor.empty()
                                  ? Color(fore.r, fore.g, fore.b, static_cast<uint8_t>(std::lround(255.0f * share)))
                                  : Color(mix(fore.r, back.r), mix(fore.g, back.g), mix(fore.b, back.b), 255));
            }
            ctx->FillPathPreserve();
        } else if (shape.IsClosed() && !shape.fillColor.empty() && shape.mediaIndex < 0) {
            ctx->SetFillPaint(DocumentColor(shape.fillColor, Colors::Transparent));
            ctx->FillPathPreserve();
        }
        if (!shape.lineColor.empty()) {
            const double lineWidth = std::max(1.0, static_cast<double>(Px(shape.lineWidthPt)));
            const Color color = DocumentColor(shape.lineColor, style.textColor);
            ctx->SetStrokePaint(color);
            ctx->SetStrokeWidth(lineWidth);
            ctx->SetLineJoin(LineJoin::Miter);
            if (shape.dash == RichShape::Dash::Dashed) ctx->SetLineDash(UCDashPattern({lineWidth * 4.0, lineWidth * 3.0}));
            else if (shape.dash == RichShape::Dash::Dotted) ctx->SetLineDash(UCDashPattern({lineWidth, lineWidth * 2.0}));
            ctx->StrokePathPreserve();
            ctx->SetLineDash(UCDashPattern());
            // Arrowheads on a line's or an open path's ends.
            if ((shape.arrowStart || shape.arrowEnd) && shape.IsOpen()) {
                double sx = x, sy = y, s2x = x + w, s2y = y + h;    // start and the point after it
                double ex = x + w, ey = y + h, e2x = x, e2y = y;    // end and the point before it
                if (shape.kind == RichShape::Kind::Path && shape.path.size() >= 2) {
                    const auto& p = shape.path;
                    sx = x + p[0].x * w; sy = y + p[0].y * h;
                    const auto& second = p[1];
                    s2x = x + (second.op == RichShape::PathPoint::Op::Curve ? second.c1x : second.x) * w;
                    s2y = y + (second.op == RichShape::PathPoint::Op::Curve ? second.c1y : second.y) * h;
                    const auto& last = p.back();
                    ex = x + last.x * w; ey = y + last.y * h;
                    e2x = x + (last.op == RichShape::PathPoint::Op::Curve ? last.c2x : p[p.size() - 2].x) * w;
                    e2y = y + (last.op == RichShape::PathPoint::Op::Curve ? last.c2y : p[p.size() - 2].y) * h;
                }
                if (shape.arrowStart) DrawArrowhead(ctx, s2x, s2y, sx, sy, lineWidth, color);
                if (shape.arrowEnd) DrawArrowhead(ctx, e2x, e2y, ex, ey, lineWidth, color);
            }
        }
        ctx->ClearPath();
    }
    ctx->PopState();
    // A group member's words, in its box.
    if (shape.textFrame >= 0 && shape.textFrame < static_cast<int>(document.frames.size()) && w > 4.0 && h > 4.0) {
        const float inset = Px(std::max(0.0f, shape.textPaddingPt));
        auto content = LayoutTextFrame(ctx, shape.textFrame, std::max(8.0f, static_cast<float>(w) - 2.0f * inset));
        if (content) {
            ctx->PushState();
            if (shape.rotationDeg != 0.0f) {
                ctx->Translate(cx, cy);
                ctx->Rotate(shape.rotationDeg * kDegrees);
                ctx->Translate(-cx, -cy);
            }
            ctx->ClipRect(Rect2Dd(x, y, w, h));
            float down = 0.0f;
            const float room = static_cast<float>(h) - 2.0f * inset - content->height;
            if (room > 0.0f && shape.textAnchor == RichShape::TextAnchor::Middle) down = room * 0.5f;
            else if (room > 0.0f && shape.textAnchor == RichShape::TextAnchor::Bottom) down = room;
            for (size_t i = 0; i < content->layouts.size(); i++) {
                const BlockLayout& bl = content->layouts[i];
                RenderBlock(ctx, content->blocks, static_cast<int>(i), bl, static_cast<float>(x) + inset,
                            static_cast<float>(y) + inset + down + bl.bounds.y, -1);
            }
            ctx->PopState();
        }
    }
}

float UltraCanvasRichTextEdit::TextFrameInset(int frameIndex) const {
    const UCRichDocument& document = *editor.GetDocument();
    if (frameIndex < 0 || frameIndex >= static_cast<int>(document.frames.size())) return 0.0f;
    const RichTextFrame& frame = document.frames[static_cast<size_t>(frameIndex)];
    return Px(std::max(0.0f, frame.paddingPt) + (frame.border.IsVisible() ? frame.border.widthPt : 0.0f));
}

std::shared_ptr<UltraCanvasRichTextEdit::FurnitureLayout> UltraCanvasRichTextEdit::LayoutTextFrame(
        IRenderContext* ctx, int frameIndex, float width, int pageNumber, int pageCount) {
    const UCRichDocument& document = *editor.GetDocument();
    if (frameIndex < 0 || frameIndex >= static_cast<int>(document.frames.size())) return nullptr;
    const RichTextFrame& frame = document.frames[static_cast<size_t>(frameIndex)];
    if (frame.blocks.empty()) return nullptr;
    // Its own cache key: the frames' width is theirs, not the column's.
    // A header's "Page 2 of 5" box shows its page's numbers.
    const bool numbered = pageNumber > 0 && HasPageFields(frame.blocks);
    const std::string key = "frame|" + std::to_string(frameIndex) + "|" + std::to_string(std::lround(width * 10.0f))
                          + "|" + std::to_string(reinterpret_cast<uintptr_t>(&frame.blocks))
                          + (numbered ? "|" + std::to_string(pageNumber) + "|" + std::to_string(pageCount) : "");
    auto found = furnitureCache.find(key);
    if (found != furnitureCache.end()) return found->second;

    auto layout = std::make_shared<FurnitureLayout>();
    layout->blocks = document.WithFramesInlineIn(frame.blocks);
    if (numbered) {
        bool hasFields = false;
        layout->blocks = FillPageFields(layout->blocks, pageNumber, pageCount, hasFields);
    }
    LayoutFrameBlocks(ctx, *layout, width);
    furnitureCache[key] = layout;
    return layout;
}

void UltraCanvasRichTextEdit::LayoutFrameBlocks(IRenderContext* ctx, FurnitureLayout& layout, float width) {
    layout.layouts.resize(layout.blocks.size());
    const float savedOverride = columnWidthOverride;
    columnWidthOverride = width;
    float y = 0.0f;
    for (size_t i = 0; i < layout.blocks.size(); i++) {
        BlockLayout& bl = layout.layouts[i];
        BuildBlockLayout(ctx, layout.blocks, static_cast<int>(i), bl, -1);
        bl.bounds.x = bl.textLeft;
        bl.bounds.y = y;
        y += bl.bounds.height + GapAfterBlock(layout.blocks, static_cast<int>(i));
    }
    columnWidthOverride = savedOverride;
    layout.height = y;
}

std::shared_ptr<UltraCanvasRichTextEdit::FurnitureLayout> UltraCanvasRichTextEdit::LayoutAnchoredFrameWords(
        IRenderContext* ctx, int frameIndex, float width) {
    const UCRichDocument& document = *editor.GetDocument();
    if (frameIndex < 0 || frameIndex >= static_cast<int>(document.frames.size())) return nullptr;
    const RichTextFrame& frame = document.frames[static_cast<size_t>(frameIndex)];
    const std::string key = "anchored|" + std::to_string(frameIndex) + "|" + std::to_string(std::lround(width * 10.0f))
                          + "|" + std::to_string(reinterpret_cast<uintptr_t>(&frame.blocks));
    auto found = furnitureCache.find(key);
    if (found != furnitureCache.end()) return found->second;
    // What a paragraph anchoring only this frame becomes when the frame
    // around it is drawn: the frame's paragraphs, then the words in its
    // drawing's shapes (a group member's box of text).
    RichTextRun anchor;
    anchor.text = RichTextRun::kObjectReplacement;
    anchor.frameIndex = frameIndex;
    RichDocBlock paragraph;
    paragraph.runs = {anchor};
    auto layout = std::make_shared<FurnitureLayout>();
    layout->blocks = document.WithFramesInlineIn({paragraph});
    if (layout->blocks.empty()) layout = nullptr;
    else LayoutFrameBlocks(ctx, *layout, width);
    furnitureCache[key] = layout;
    return layout;
}

float UltraCanvasRichTextEdit::BlockToContentY(const BlockLayout& bl, float layoutY) const {
    if (bl.slices.empty()) return bl.bounds.y + layoutY;
    for (size_t i = 0; i < bl.slices.size(); i++) {
        const BlockLayout::PageSlice& slice = bl.slices[i];
        if (layoutY < slice.to || i + 1 == bl.slices.size()) {
            return slice.top + slice.headerHeight + std::max(0.0f, layoutY - slice.from);
        }
    }
    return bl.bounds.y + layoutY;
}

float UltraCanvasRichTextEdit::ContentToBlockY(const BlockLayout& bl, float contentY) const {
    if (bl.slices.empty()) return contentY - bl.bounds.y;
    for (size_t i = 0; i < bl.slices.size(); i++) {
        const BlockLayout::PageSlice& slice = bl.slices[i];
        const float bottom = slice.top + slice.headerHeight + (slice.to - slice.from);
        const float nextTop = i + 1 < bl.slices.size() ? bl.slices[i + 1].top : bottom;
        // A point in the gap between two pages belongs to the nearer piece.
        if (contentY < (bottom + nextTop) * 0.5f || i + 1 == bl.slices.size()) {
            if (contentY < slice.top + slice.headerHeight) {
                // On a repeated header: the header rows themselves.
                return i == 0 ? contentY - slice.top : std::max(0.0f, contentY - slice.top);
            }
            return slice.from + std::min(contentY - slice.top - slice.headerHeight, slice.to - slice.from);
        }
    }
    return contentY - bl.bounds.y;
}

float UltraCanvasRichTextEdit::BlockVisualBottom(const BlockLayout& bl) const {
    if (bl.slices.empty()) return bl.bounds.y + bl.bounds.height;
    const BlockLayout::PageSlice& last = bl.slices.back();
    return last.top + last.headerHeight + (last.to - last.from);
}

std::vector<float> UltraCanvasRichTextEdit::PageBreakCandidates(int index) const {
    std::vector<float> candidates;
    const BlockLayout& bl = blockLayouts[static_cast<size_t>(index)];
    if (!bl.valid) return candidates;
    if (!bl.rowBreaks.empty()) return bl.rowBreaks;
    if (!bl.layout) return candidates;
    const std::vector<LayoutLineExtent> lines = bl.layout->GetLineExtents();
    const int count = static_cast<int>(lines.size());
    // Two lines at least stay together at the bottom of a page (no orphan)
    // and at the top of the next (no widow).
    for (int k = 2; k + 2 <= count; k++) candidates.push_back(lines[static_cast<size_t>(k)].top);
    return candidates;
}

int UltraCanvasRichTextEdit::PageIndexAt(float contentY) const {
    if (!pageView || pages.empty()) return 0;
    for (size_t p = 0; p < pages.size(); p++) {
        if (contentY < pages[p].top + pageHeightPx + style.pageGap * 0.5f) return static_cast<int>(p);
    }
    return static_cast<int>(pages.size()) - 1;
}

// Sets every page field in the body to the page its block is on. The value
// lives in the run's text (the model's "value it was last shown with"), so
// plain-text output and a save carry it too. Not an edit: no undo step, and
// the document is not marked modified. True when any field changed.
bool UltraCanvasRichTextEdit::UpdateBodyPageFields() {
    const std::shared_ptr<UCRichDocument>& document = editor.GetDocument();
    if (!document) return false;
    const std::string count = std::to_string(std::max<size_t>(1, pages.size()));
    bool changed = false;
    for (size_t i = 0; i < document->blocks.size() && i < blockLayouts.size(); i++) {
        RichDocBlock& block = document->blocks[i];
        const std::string page = std::to_string(PageIndexAt(blockLayouts[i].bounds.y) + 1);
        bool blockChanged = false;
        auto fill = [&](std::vector<RichTextRun>& runs) {
            for (RichTextRun& run : runs) {
                const std::string* value = run.field == RichTextRun::Field::PageNumber ? &page
                                         : run.field == RichTextRun::Field::PageCount ? &count : nullptr;
                if (value && run.text != *value) {
                    run.text = *value;
                    blockChanged = true;
                }
            }
        };
        fill(block.runs);
        for (RichTableRow& row : block.tableRows) {
            for (RichTableCell& cell : row.cells) fill(cell.runs);
        }
        if (blockChanged) {
            blockLayouts[i].valid = false;
            changed = true;
        }
    }
    // Cross-references to a page, and the table of contents' page numbers.
    std::vector<int> blockPages(std::min(document->blocks.size(), blockLayouts.size()));
    for (size_t i = 0; i < blockPages.size(); i++) blockPages[i] = PageIndexAt(blockLayouts[i].bounds.y) + 1;
    if (document->UpdatePageReferences(blockPages)) {
        for (size_t i = 0; i < blockLayouts.size(); i++) blockLayouts[i].valid = false;
        changed = true;
    }
    if (changed) {
        // A caret past a number that got shorter is brought back inside it.
        const RichDocPosition caret = editor.GetCaret();
        const RichDocPosition clamped = editor.ClampPosition(caret);
        if (clamped != caret) editor.SetCaret(clamped, false);
    }
    return changed;
}

// Continuous view: one column, with the first page's header above the body
// and its footer below it (so a letterhead still shows its bank lines).
float UltraCanvasRichTextEdit::PlaceBlocksInColumn(IRenderContext* ctx) {
    const UCRichDocument& document = *editor.GetDocument();
    const RichPageFurniture& furniture = document.FurnitureForPage(0);
    pages.clear();
    PageFrame frame;
    frame.firstPageFurniture = document.firstPageDiffers;
    frame.header = LayoutFurniture(ctx, furniture.header, 1, 1);
    frame.footer = LayoutFurniture(ctx, furniture.footer, 1, 1);
    const float separation = style.blockSpacing * 3.0f;
    float y = frame.header ? frame.header->height + separation : 0.0f;
    frame.bodyTop = y;
    const int blockCount = editor.GetBlockCount();
    placedFloats.clear();
    std::vector<PlacedFloat> floats;
    {
        // The header's floats, at its paragraphs: the body wraps round them.
        PageFrame headerOnly = frame;
        headerOnly.footer.reset();
        PlaceFurnitureFloats(ctx, headerOnly, 1, 1);
        for (const PlacedFloat& placed : headerOnly.furnitureFloats) {
            if (placed.wrap == RichTextRun::ImageWrap::Square || placed.wrap == RichTextRun::ImageWrap::TopAndBottom) {
                floats.push_back(placed);
            }
        }
    }
    for (int i = 0; i < blockCount; i++) {
        BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
        y = FlowAroundFloats(ctx, i, y, floats);
        bl.bounds.x = bl.textLeft;
        bl.columnX = 0.0f;
        bl.bounds.y = y;
        y += bl.bounds.height + GapAfterBlock(i);
    }
    // The column ends below its last picture too.
    for (const PlacedFloat& placed : floats) y = std::max(y, placed.rect.y + placed.rect.height);
    for (const PlacedFloat& placed : floats) {
        if (placed.blockIndex >= 0) placedFloats.push_back(placed);
    }
    // Footnotes and endnotes follow the text.
    noteAreas.clear();
    y = PlaceEndnotes(ctx, y, /*footnotesToo*/ true);
    frame.bodyBottom = y;
    if (frame.footer) {
        frame.footerTop = y + separation;
        y = frame.footerTop + frame.footer->height;
    }
    PlaceFurnitureFloats(ctx, frame, 1, 1);
    for (const PlacedFloat& placed : frame.furnitureFloats) y = std::max(y, placed.rect.y + placed.rect.height);
    if (frame.header || frame.footer) pages.push_back(std::move(frame));
    return y;
}

float UltraCanvasRichTextEdit::QuoteInset(const RichDocBlock& block) const {
    return style.quoteIndent * static_cast<float>(std::max(0, block.quoteLevel));
}

float UltraCanvasRichTextEdit::BlockIndentFor(const RichDocBlock& block) const {
    // A document's own left indent adds to the view's indent for the block's
    // kind (a right-to-left paragraph's right indent: its sides are mirrored).
    // List items keep the view's list indentation only (see the model).
    // Every kind of block moves right by its quote levels, a table or a
    // picture as much as a paragraph.
    const float documentIndent = Px(std::max(0.0f, LeftSideIndentPt(block)));
    const float quote = QuoteInset(block);
    switch (block.type) {
        case RichBlockType::ListItem:
            return quote + style.listIndent * static_cast<float>(block.listLevel + 1);
        case RichBlockType::BlockQuote:
            return quote + style.quoteIndent + documentIndent;
        case RichBlockType::CodeBlock:
            return quote + style.codeIndent + documentIndent;
        case RichBlockType::Paragraph:
        case RichBlockType::Heading:
        case RichBlockType::MathBlock:
        case RichBlockType::Image:          // a picture keeps its paragraph's indent
            return quote + documentIndent;
        default:
            return quote;
    }
}

// One bar per quote level at the block's left, like a mail program's quoted
// text. A bar reaches down across the gap to the next block while that one
// is still inside the same quote, so a quoted reply reads as one column.
void UltraCanvasRichTextEdit::DrawQuoteBars(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks,
                                            int index, const BlockLayout& bl,
                                            float originX, float originY) const {
    const RichDocBlock& block = blocks[static_cast<size_t>(index)];
    if (block.quoteLevel <= 0) return;
    const size_t next = static_cast<size_t>(index) + 1;
    const int nextLevel = next < blocks.size() ? blocks[next].quoteLevel : 0;
    const float gap = GapAfterBlock(blocks, index);
    for (int level = 0; level < block.quoteLevel; ++level) {
        const float height = bl.bounds.height + (level < nextLevel ? gap : 0.0f);
        ctx->DrawFilledRectangle(Rect2Dd(originX + style.quoteIndent * static_cast<float>(level) + 1.0f,
                                         originY, 3.0, height),
                                 style.quoteBarColor, 0.0f, Colors::Transparent);
    }
}

// The number or bullet matches the item's own text: an 11 pt list must not
// carry 14 pt numbers.
FontStyle UltraCanvasRichTextEdit::MarkerFontFor(const RichDocBlock& block) const {
    FontStyle font = style.baseFont;
    for (const RichTextRun& run : block.runs) {
        if (run.IsInlineImage()) continue;
        if (run.fontSizePt > 0.0f) font.fontSize = run.fontSizePt;
        if (!run.fontFamily.empty()) font.fontFamily = run.fontFamily;
        break;
    }
    return font;
}

Rect2Df UltraCanvasRichTextEdit::CheckboxRect(const RichDocBlock& block, const BlockLayout& bl) const {
    const float size = std::max(8.0f, Px(static_cast<float>(MarkerFontFor(block).fontSize)) * 0.7f);
    float lineHeight = size * 1.4f;
    if (bl.layout) {
        const int first = bl.layout->GetCursorPos(0).strongPos.height;
        if (first > 0) lineHeight = static_cast<float>(first);
    }
    const float gap = std::max(4.0f, size * 0.5f);
    const float x = std::max(0.0f, std::min(bl.markerLeft, bl.textLeft - gap - size));
    return Rect2Df(x, std::max(0.0f, (lineHeight - size) * 0.5f), size, size);
}

int UltraCanvasRichTextEdit::CheckboxAtPoint(const Point2Df& localPoint) const {
    const float contentY = localPoint.y - visibleArea.y + scrollOffset;
    const float contentX = localPoint.x - ColumnLeft();
    const auto& blocks = editor.GetDocument()->blocks;
    for (size_t i = 0; i < blockLayouts.size() && i < blocks.size(); i++) {
        const BlockLayout& bl = blockLayouts[i];
        if (!bl.checkbox || !bl.valid) continue;
        if (contentY < bl.bounds.y - 4.0f || contentY > bl.bounds.y + bl.bounds.height) continue;
        Rect2Df box = CheckboxRect(blocks[i], bl);
        box.x += bl.columnX;
        // A little slack around the box: it is small, and a near miss should
        // still tick it rather than put the caret before the text.
        if (contentX >= box.x - 3.0f && contentX <= box.x + box.width + 3.0f
            && contentY >= bl.bounds.y + box.y - 3.0f && contentY <= bl.bounds.y + box.y + box.height + 3.0f) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// Width of the widest label among the ordered items of `blockIndex`'s list
// level - the siblings before and after it in the same list, up to a
// shallower item or the end of the list. Bounded, so a very long list costs
// no more than a few hundred measurements.
float UltraCanvasRichTextEdit::WidestSiblingLabel(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks,
                                                  int blockIndex) const {
    const RichDocBlock& block = blocks[static_cast<size_t>(blockIndex)];
    float widest = 0.0f;
    auto measure = [&](size_t i) {
        const RichDocBlock& sibling = blocks[i];
        ctx->PushState();
        ctx->SetFontStyle(MarkerFontFor(sibling));
        widest = std::max(widest, static_cast<float>(ctx->GetTextLineWidth(RichDocListLabel(blocks, i))));
        ctx->PopState();
    };
    // A sibling with another label format belongs to another list.
    auto sameList = [&](const RichDocBlock& other) {
        return other.numberFormat == block.numberFormat && other.numberTemplate == block.numberTemplate;
    };
    const size_t limit = 200;
    size_t seen = 0;
    for (size_t i = static_cast<size_t>(blockIndex) + 1; i-- > 0 && seen < limit;) {
        const RichDocBlock& other = blocks[i];
        if (other.type != RichBlockType::ListItem || other.listLevel < block.listLevel) break;
        if (other.listLevel == block.listLevel && other.orderedList) {
            if (!sameList(other)) break;
            measure(i);
            ++seen;
        }
    }
    for (size_t i = static_cast<size_t>(blockIndex) + 1; i < blocks.size() && seen < 2 * limit; ++i) {
        const RichDocBlock& other = blocks[i];
        if (other.type != RichBlockType::ListItem || other.listLevel < block.listLevel) break;
        if (other.listLevel == block.listLevel && other.orderedList) {
            if (!sameList(other)) break;
            measure(i);
            ++seen;
        }
    }
    return widest;
}

// Space between block `index` and the one after it: the document's stated
// spacing (after + before, added as word processors do) when either states
// any, otherwise the view's block spacing.
float UltraCanvasRichTextEdit::GapAfterBlock(int index) const {
    return GapAfterBlock(editor.GetDocument()->blocks, index);
}

float UltraCanvasRichTextEdit::GapAfterBlock(const std::vector<RichDocBlock>& blocks, int index) const {
    const int count = static_cast<int>(blocks.size());
    if (index < 0 || index + 1 >= count) return 0.0f;
    const RichDocBlock& block = blocks[static_cast<size_t>(index)];
    const RichDocBlock& next = blocks[static_cast<size_t>(index) + 1];
    // A paragraph that states no spacing has its style's, where the style
    // states some (a heading made with the style list); readers state it
    // on every paragraph, so this is a document edited here.
    const std::shared_ptr<UCRichDocument>& document = editor.GetDocument();
    auto styled = [&document](const RichDocBlock& b, bool after) {
        const float own = after ? b.spaceAfterPt : b.spaceBeforePt;
        const bool text = b.type == RichBlockType::Paragraph || b.type == RichBlockType::Heading ||
                          b.type == RichBlockType::ListItem || b.type == RichBlockType::BlockQuote;
        if (own >= 0.0f || !text || !document || document->styles.empty()) return own;
        const RichStyleParagraph fromStyle = document->ParagraphStyleOf(b);
        const std::optional<float>& value = after ? fromStyle.spaceAfterPt : fromStyle.spaceBeforePt;
        return value ? *value : own;
    };
    const float after = styled(block, true), before = styled(next, false);
    float gap = (after < 0.0f && before < 0.0f) ? style.blockSpacing
                                                : Px(std::max(0.0f, after) + std::max(0.0f, before));
    // A paragraph frame takes room of its own, as in a word processor: its
    // padding and line width below the last paragraph of a box and above the
    // first. Paragraphs within one box keep their plain spacing.
    const bool oneBox = block.HasParagraphFrame() && next.HasParagraphFrame() && block.SameParagraphFrame(next);
    if (!oneBox) {
        if (block.HasParagraphFrame()) {
            gap += kParagraphFramePadding + Px(std::max(0.0f, block.paragraphBorderBottom.widthPt));
        }
        if (next.HasParagraphFrame()) {
            gap += kParagraphFramePadding + Px(std::max(0.0f, next.paragraphBorderTop.widthPt));
        }
    }
    return gap;
}

// First-line indent, line spacing and tab stops of a paragraph's layout.
// `originX` is where the layout's left edge sits in the text column, which
// is what the column-relative tab positions are converted against.
void UltraCanvasRichTextEdit::ApplyParagraphGeometry(ITextLayout* layout, const RichDocBlock& block,
                                                     const std::string& text, float originX,
                                                     float wrapWidth) const {
    if (block.type != RichBlockType::ListItem && block.firstLineIndentPt != 0.0f) {
        layout->SetIndent(static_cast<int>(std::lround(Px(block.firstLineIndentPt))));
    }
    if (block.lineSpacing > 0.0f) layout->SetLineSpacing(block.lineSpacing);
    if (block.lineHeightPt > 0.0f && !text.empty()) {
        // A height in points is the whole line: no multiple of the font's.
        layout->SetLineSpacing(0.0f);
        // "Exactly" is the height as given; "at least" never squeezes the
        // text below its natural line height: its largest font's line, as
        // lines are spaced (MakeRunsLayout measured it).
        float height = Px(block.lineHeightPt);
        if (block.lineHeightAtLeast) {
            float fontSize = static_cast<float>(style.baseFont.fontSize);
            for (const RichTextRun& run : block.runs) {
                if (run.fontSizePt > 0.0f) fontSize = std::max(fontSize, run.fontSizePt);
            }
            height = std::max(height, layoutNaturalLinePx > 0.0f ? layoutNaturalLinePx : Px(fontSize * 1.2f));
        }
        auto attribute = TextAttributeFactory::CreateAbsoluteLineHeight(height);
        if (attribute) {
            attribute->SetRange(0, static_cast<int>(text.size()));
            layout->InsertAttribute(std::move(attribute));
        }
    }
    if (text.find('\t') == std::string::npos) return;

    // Tab stops are measured from the column's edge where the lines start:
    // its left edge, or its right one in a paragraph the text layout sets
    // right to left (marked so, or its first letter is right-to-left), whose
    // tabs the layout measures from its own right edge - a right-to-left
    // paragraph's tab stops are the mirror image, as its indents are. `edge`
    // is how far the layout's starting side is in from that column edge.
    const bool fromRight = block.rightToLeft || UCRichDocumentEditor::FirstStrongDirection(text) > 0;
    const float edge = fromRight ? std::max(0.0f, ColumnWidth() - originX - std::max(wrapWidth, 0.0f)) : originX;
    std::vector<UCLayoutTabPos> tabs;
    float last = 0.0f;
    for (const RichTabStop& stop : block.tabStops) {
        const float x = Px(stop.positionPt) - edge;
        if (x <= 0.0f) continue;
        UCLayoutTabPos tab;
        tab.xPos = static_cast<int>(std::lround(x));
        tab.align = stop.kind == RichTabKind::Center ? UCLayoutTabAlignment::TabCenter
                  : stop.kind == RichTabKind::Right ? UCLayoutTabAlignment::TabRight
                  : stop.kind == RichTabKind::Decimal ? UCLayoutTabAlignment::TabDecimal
                  : UCLayoutTabAlignment::TabLeft;
        tabs.push_back(tab);
        last = std::max(last, Px(stop.positionPt));
    }
    // Past the explicit stops, tabs fall on the document's default interval,
    // counted from the column edge like the stops themselves.
    const UCRichDocument* document = editor.GetDocument().get();
    const float interval = Px((document && document->defaultTabStopPt > 0.0f)
                              ? document->defaultTabStopPt : style.defaultTabStop);
    if (interval > 1.0f) {
        const float limit = edge + std::max(wrapWidth, 0.0f) + interval;
        float x = (std::floor(last / interval) + 1.0f) * interval;
        for (int guard = 0; x < limit && guard < 256; x += interval, ++guard) {
            if (x - edge <= 0.0f) continue;
            UCLayoutTabPos tab;
            tab.xPos = static_cast<int>(std::lround(x - edge));
            tabs.push_back(tab);
        }
    }
    if (!tabs.empty()) layout->SetTabs(tabs);
}

FontStyle UltraCanvasRichTextEdit::FontForBlock(const RichDocBlock& block) const {
    FontStyle font = style.baseFont;
    if (block.type == RichBlockType::Heading) {
        int level = std::max(1, std::min(block.headingLevel, 6));
        font.fontSize = style.baseFont.fontSize * style.headingSizeMultipliers[static_cast<size_t>(level - 1)];
        if (style.headingsBold) font.fontWeight = FontWeight::Bold;
        // A document's heading is set in its style's own size and font.
        if (block.paragraphFontSizePt > 0.0f) font.fontSize = block.paragraphFontSizePt;
        if (!block.paragraphFontFamily.empty()) font.fontFamily = block.paragraphFontFamily;
    } else if (block.type == RichBlockType::CodeBlock) {
        font.fontFamily = style.codeFontFamily;
    } else {
        if (block.paragraphFontSizePt > 0.0f) font.fontSize = block.paragraphFontSizePt;
        if (!block.paragraphFontFamily.empty()) font.fontFamily = block.paragraphFontFamily;
    }
    return font;
}

void UltraCanvasRichTextEdit::ApplyRunAttributes(ITextLayout* layout, const RichDocBlock& block,
                                                  const std::vector<RichTextRun>& runs,
                                                  std::vector<RichTextHitRect>* outHits,
                                                  int blockIndex,
                                                  std::vector<BlockLayout::InlineImage>* outInlineImages,
                                                  int cellRow, int cellColumn) const {
    if (!layout) return;

    // Tracking: the same extra room between every two letters of the text
    // (a drawing's text kerned as a whole), under what the runs set.
    if (std::fabs(style.letterSpacing) > 1e-6f) {
        if (auto spacing = TextAttributeFactory::CreateLetterSpacing(static_cast<double>(style.letterSpacing))) {
            spacing->SetRange(0, static_cast<int>(layout->GetText().size()));
            layout->InsertAttribute(std::move(spacing));
        }
    }

    // Spaces hidden at the ends of lines (below): kept out of the lines'
    // heights once every run has its attributes.
    std::vector<std::pair<int, int>> hiddenSpaces;
    int position = 0;
    for (size_t runIndex = 0; runIndex < runs.size(); ++runIndex) {
        const RichTextRun& run = runs[runIndex];
        int span = (run.lineBreakBefore ? 1 : 0) + static_cast<int>(run.text.size());
        int start = position + (run.lineBreakBefore ? 1 : 0);
        int end = position + span;
        position = end;
        if (start >= end) {
            // A run without text after a line break is an empty line, when
            // the next run breaks the line again: as tall as it says, or a
            // line of its own font. The line break that ends it carries
            // that (an empty line is measured where it starts).
            // (The first run too: an empty first line.)
            // (And the last: an empty last line, measured at the text's end.)
            const bool emptyLine = ((run.lineBreakBefore || runIndex == 0) && runIndex + 1 < runs.size()
                                    && runs[runIndex + 1].lineBreakBefore)
                                || (run.lineBreakBefore && runIndex + 1 == runs.size());
            if (emptyLine) {
                auto onBreak = [&](std::unique_ptr<ITextAttribute> attr) {
                    if (!attr) return;
                    attr->SetRange(end, end + 1);
                    layout->InsertAttribute(std::move(attr));
                };
                if (run.emptyLineHeightPt <= 0.0f && cellRow >= 0 && block.lineHeightPt > 0.0f && run.lineSpacing <= 0.0f) {
                    // A cell's lines of a set height: an empty one too,
                    // whatever its font ("exactly 14 pt" makes a 1 pt
                    // paragraph 14 pt high); "at least" keeps a larger font's.
                    const float fontLine = Px(run.fontSizePt > 0.0f ? run.fontSizePt
                                                                   : static_cast<float>(FontForBlock(block).fontSize)) * 1.2f;
                    const float height = block.lineHeightAtLeast ? std::max(fontLine, Px(block.lineHeightPt))
                                                                 : Px(block.lineHeightPt);
                    onBreak(TextAttributeFactory::CreateFontSize(1.0f));
                    onBreak(TextAttributeFactory::CreateAbsoluteLineHeight(static_cast<double>(height)));
                } else if (run.emptyLineHeightPt > 0.0f && emptyLineUnitPx > 0.0f && layoutLineGap) {
                    // Lines a font's height apart: the empty one is the
                    // font scaled to the height wanted.
                    onBreak(TextAttributeFactory::CreateScale(static_cast<double>(Px(run.emptyLineHeightPt) / emptyLineUnitPx)));
                } else if (run.emptyLineHeightPt > 0.0f) {
                    onBreak(TextAttributeFactory::CreateFontSize(1.0f));
                    onBreak(TextAttributeFactory::CreateAbsoluteLineHeight(static_cast<double>(Px(run.emptyLineHeightPt))));
                } else {
                    if (run.fontSizePt > 0.0f) onBreak(TextAttributeFactory::CreateFontSize(run.fontSizePt));
                    if (!run.fontFamily.empty()) onBreak(TextAttributeFactory::CreateFontFamily(run.fontFamily));
                }
            }
            continue;
        }

        auto add = [&](std::unique_ptr<ITextAttribute> attr) {
            if (!attr) return;
            attr->SetRange(start, end);
            layout->InsertAttribute(std::move(attr));
        };

        // A floating picture takes no room in the line: its placeholder is
        // squeezed to nothing and the placement pass puts the picture beside
        // the text. Only a body paragraph floats one; in a cell or a header it
        // stays in the line. So it does in a text frame whose words are being
        // edited, as it does when the frame is drawn (LayoutTextFrame): nothing
        // places a float there, and the picture would vanish for the edit.
        const bool inEditedFrame = IsEditingFrame() && !placingParkedBody;
        // A body table's cell floats what the text ignores (behind it or in
        // front of it): a card's background picture, anchored in its first
        // cell, lies under the whole card.
        const bool floatsInCell = cellRow >= 0 && (blockIndex >= 0 || layingOutFurniture)
            && (run.imageWrap == RichTextRun::ImageWrap::BehindText
                || run.imageWrap == RichTextRun::ImageWrap::InFrontOfText);
        const bool floats = run.IsFloatingObject() && (cellRow < 0 || floatsInCell)
                            && (blockIndex >= 0 || layingOutFurniture)
                            && !inEditedFrame && outInlineImages && block.type != RichBlockType::Table;
        if (floats) {
            std::shared_ptr<UCImage> image;
            const UCRichDocument& document = *editor.GetDocument();
            if (run.mediaIndex >= 0 && run.mediaIndex < static_cast<int>(document.media.size())) {
                image = LoadDocumentPicture(document.media[static_cast<size_t>(run.mediaIndex)]);
            }
            float width = 0.0f, height = 0.0f;
            if (run.IsTextFrame()) {
                // A text frame is as wide as it says (half the column when it
                // does not say) and at least as tall as it says; its text
                // decides the rest once it is laid out.
                width = run.imageWidthPt > 0.0f ? Px(run.imageWidthPt) : ColumnWidth() * 0.5f;
                height = Px(std::max(0.0f, run.imageHeightPt));
            } else {
                const Size2Df size = PictureLayoutSize(run.imageWidthPt, run.imageHeightPt,
                                                       PictureOwnSizePx(document, run.mediaIndex, image.get()),
                                                       Size2Df(16.0f, 16.0f));
                width = size.width;
                height = size.height;
                // Never wider than the column - unless it is placed on the
                // page, not in the column: a banner across the whole sheet
                // keeps its size, and the page's edge cuts it.
                const float maxWidth = std::max(16.0f, ColumnWidth());
                if (width > maxWidth && run.floatHorizontalFrom != RichTextRun::FloatOrigin::Page) {
                    height *= maxWidth / width;
                    width = maxWidth;
                }
            }
            add(TextAttributeFactory::CreateShape(0.0, 0.0, 0.0));
            // The placeholder is no character of any font: without this a
            // fallback font is found for it, and a line holding only the
            // anchor is as tall as that font's lines, not the paragraph's.
            add(TextAttributeFactory::CreateFallback(false));
            BlockLayout::InlineImage placed;
            placed.byteOffset = start;
            placed.width = width;
            placed.height = height;
            placed.image = image;
            placed.altText = run.imageAltText;
            placed.floating = true;
            placed.wrap = run.imageWrap;
            placed.floatAlign = run.imageFloatAlign;
            placed.offsetX = Px(run.imageOffsetXPt);
            placed.offsetY = Px(run.imageOffsetYPt);
            placed.horizontalFrom = run.floatHorizontalFrom;
            placed.verticalFrom = run.floatVerticalFrom;
            placed.verticalAlign = run.floatVerticalAlign;
            placed.frameIndex = run.frameIndex;
            placed.rotationDeg = run.imageRotationDeg;
            outInlineImages->push_back(std::move(placed));
            continue;
        }

        // A frame or drawing in a body table's cell stands in the line, as
        // big as it says (a frame at least as tall as its words): a badge's
        // photo drawn in a shape, a boxed note.
        // So does a drawing set in the line of a body paragraph (wrap
        // Inline: Word's wp:inline shape, ODF's as-char one).
        if (run.IsTextFrame() && (cellRow >= 0 || run.imageWrap == RichTextRun::ImageWrap::Inline)
            && blockIndex >= 0 && !layingOutFurniture && !inEditedFrame
            && outInlineImages && run.frameIndex < static_cast<int>(editor.GetDocument()->frames.size())) {
            const RichTextFrame& frame = editor.GetDocument()->frames[static_cast<size_t>(run.frameIndex)];
            const double lineWidth = layout->GetExplicitWidth();
            const float maxWidth = std::max(16.0f, lineWidth > 0.0 ? static_cast<float>(lineWidth) : ColumnWidth());
            float width = run.imageWidthPt > 0.0f ? Px(run.imageWidthPt)
                        : frame.nestedTable ? maxWidth : maxWidth * 0.5f;
            float height = Px(std::max(0.0f, run.imageHeightPt));
            if (width > maxWidth) {
                if (frame.IsDrawing()) height *= maxWidth / width;
                width = maxWidth;
            }
            const float inset = TextFrameInset(run.frameIndex);
            // Its paragraphs were laid out before the cell's (the table's
            // layout does that: this one has no context to draw with).
            std::shared_ptr<FurnitureLayout> content;
            if (auto found = cellFrameContent.find(run.frameIndex); found != cellFrameContent.end()) {
                content = found->second;
            }
            if (content) height = std::max(height, content->height + 2.0f * inset);
            if (frame.nestedTable) height = content ? content->height : 0.0f;
            else if (!frame.IsDrawing() || content) height = std::max(height, 2.0f * inset + 8.0f);
            // A drawing's outline lies half outside its box: the line makes
            // room for it (Word's wp:effectExtent), the drawing keeps its size.
            float outline = 0.0f;
            for (const RichShape& shape : frame.shapes) {
                if (!shape.lineColor.empty()) outline = std::max(outline, Px(shape.lineWidthPt) * 0.5f);
            }
            add(TextAttributeFactory::CreateShape(width + 2.0f * outline, height + 2.0f * outline, 0.0));
            layoutHasBox = true;
            add(TextAttributeFactory::CreateFallback(false));
            BlockLayout::InlineImage placed;
            placed.byteOffset = start;
            placed.width = width;
            placed.height = height;
            placed.lineOffsetX = outline;
            placed.lineOffsetY = outline;
            placed.altText = run.imageAltText;
            placed.frameIndex = run.frameIndex;
            placed.frameContent = std::move(content);
            outInlineImages->push_back(std::move(placed));
            continue;
        }

        // A text frame where nothing floats (a header, another frame, a
        // table in either): its placeholder takes no room. The header's and
        // frame's own layouts put the frame's text in line beforehand.
        if (run.IsTextFrame()) {
            add(TextAttributeFactory::CreateShape(0.0, 0.0, 0.0));
            add(TextAttributeFactory::CreateFallback(false));
            continue;
        }

        // A picture in the line: reserve a box over its placeholder so the text
        // flows around it, and record where to draw it once the layout is laid.
        if (run.IsInlineImage()) {
            std::shared_ptr<UCImage> image;
            const UCRichDocument& document = *editor.GetDocument();
            if (run.mediaIndex >= 0 && run.mediaIndex < static_cast<int>(document.media.size())) {
                image = LoadDocumentPicture(document.media[static_cast<size_t>(run.mediaIndex)]);
            }
            const Size2Df size = PictureLayoutSize(run.imageWidthPt, run.imageHeightPt,
                                                   PictureOwnSizePx(document, run.mediaIndex, image.get()),
                                                   Size2Df(16.0f, 16.0f));
            float width = size.width;
            float height = size.height;
            // Never wider than the line it sits in (a quoted or indented
            // paragraph's is narrower than the column); keep the aspect ratio.
            const double lineWidth = layout->GetExplicitWidth();
            const float maxWidth = std::max(16.0f, lineWidth > 0.0 ? static_cast<float>(lineWidth) : ColumnWidth());
            if (width > maxWidth) {
                height *= maxWidth / width;
                width = maxWidth;
            }
            // A picture text stops above and goes on below (wrap "none"),
            // kept in the line because nothing floats here - in a text
            // frame, a cell: it stands on a line of its own, as wide as the
            // line, at the side or the middle it is aligned to, and the
            // paragraph's words follow below it. A paragraph of nothing else
            // keeps its own (empty) line under the picture, as Writer sets it.
            // (A centred picture text may pass leaves no room at its sides
            // worth using: it is set the same way, as when it floats.)
            const bool ownLine = run.IsFloatingObject()
                && (run.imageWrap == RichTextRun::ImageWrap::TopAndBottom
                    || (run.imageWrap == RichTextRun::ImageWrap::Square && run.imageFloatAlign == RichTextAlign::Center));
            // A picture alone in its line stands on the line's foot: Word
            // keeps no descent under it (measured: a row of 14.4 pt icons is
            // a 14.4 pt line).
            // Turned (RichTextRun::imageRotationDeg): the line makes room
            // for the box round the turned picture.
            const float pictureWidth = width, pictureHeight = height;
            if (run.imageRotationDeg != 0.0f) {
                const float turn = run.imageRotationDeg * 3.14159265f / 180.0f;
                const float c = std::abs(std::cos(turn)), s = std::abs(std::sin(turn));
                width = pictureWidth * c + pictureHeight * s;
                height = pictureWidth * s + pictureHeight * c;
            }
            float boxWidth = width, below = 0.0f, lineOffsetX = 0.0f;
            if (ownLine) {
                boxWidth = std::max(width, maxWidth - 0.5f);
                if (run.imageFloatAlign == RichTextAlign::Center) lineOffsetX = (boxWidth - width) * 0.5f;
                else if (run.imageFloatAlign == RichTextAlign::Right) lineOffsetX = boxWidth - width;
                bool words = false;
                for (const RichTextRun& other : runs) {
                    words = words || (!other.IsInlineImage() && !other.IsTextFrame() && !other.text.empty());
                }
                below = words ? 0.0f : emptyLineUnitPx;
            }
            // A picture lower than a line of its run's font stands in such
            // a line, on the baseline (Word: a small icon before a phone
            // number keeps the line of the font its run is set in).
            float above = height, lineOffsetY = 0.0f;
            if (!ownLine) {
                FontStyle font = FontForBlock(block);
                if (run.fontSizePt > 0.0f) font.fontSize = run.fontSizePt;
                if (!run.fontFamily.empty()) font.fontFamily = run.fontFamily;
                const auto known = lineUnitCache.find(font.fontFamily + "|" + std::to_string(font.fontSize)
                                                      + (layoutLineGap ? "|gap" : ""));
                if (known != lineUnitCache.end() && height < known->second) {
                    below = known->second * 0.21f;
                    above = std::max(height, known->second - below);
                    lineOffsetY = above - height;
                }
            }
            // The picture sits on the baseline, which is where a word processor
            // puts an inline image.
            add(TextAttributeFactory::CreateShape(boxWidth, above, below));
            layoutHasBox = true;
            if (ownLine) add(TextAttributeFactory::CreateFallback(false));
            if (outInlineImages) {
                BlockLayout::InlineImage placed;
                placed.byteOffset = start;
                placed.width = width;
                placed.height = height;
                placed.lineOffsetX = lineOffsetX;
                placed.lineOffsetY = lineOffsetY;
                placed.rotationDeg = run.imageRotationDeg;
                placed.pictureWidth = pictureWidth;
                placed.pictureHeight = pictureHeight;
                placed.image = image;
                placed.altText = run.imageAltText;
                outInlineImages->push_back(std::move(placed));
            }
            continue;       // a picture carries no text formatting
        }

        // No line break after a slash inside a word, where the document's
        // program sets none (UCRichDocument::breakAfterSlash).
        if (!editor.GetDocument()->breakAfterSlash && !run.IsInlineImage() && !run.IsTextFrame()) {
            const std::string& all = layout->GetText();
            for (int at = start; at < end; at++) {
                if (all[static_cast<size_t>(at)] != '/' || at + 1 >= static_cast<int>(all.size())) continue;
                const char next = all[static_cast<size_t>(at) + 1];
                if (next == ' ' || next == '\n' || next == '\t') continue;
                auto whole = TextAttributeFactory::CreateAllowBreaks(false);
                whole->SetRange(at, UCRichDocumentEditor::NextCharOffset(all, at + 1));
                layout->InsertAttribute(std::move(whole));
            }
        }

        // Spaces a line ends with (before a line break, or at the text's
        // end) take no room: with them a line that just fits was broken a
        // word early. Not where the caret stands in or after them - a space
        // just typed moves the caret.
        if ((runIndex + 1 == runs.size() || runs[runIndex + 1].lineBreakBefore) && !run.text.empty()
            && run.text.back() == ' ' && !run.IsInlineImage() && !run.IsTextFrame()) {
            int spaces = 0;
            while (spaces < static_cast<int>(run.text.size())
                   && run.text[run.text.size() - 1 - static_cast<size_t>(spaces)] == ' ') spaces++;
            const int from = end - spaces;
            auto beside = [&](const RichDocPosition& p) {
                return p.blockIndex == blockIndex && p.cellRow == cellRow && p.cellColumn == cellColumn
                    && p.byteOffset >= from && p.byteOffset <= end;
            };
            const bool editing = !printing && blockIndex >= 0 && (beside(editor.GetCaret()) || beside(editor.GetAnchor()));
            if (!editing) {
                auto hidden = TextAttributeFactory::CreateShape(0.0, 0.0, 0.0);
                hidden->SetRange(from, end);
                layout->InsertAttribute(std::move(hidden));
                hiddenSpaces.emplace_back(from, end);
            }
        }

        // A cell's lines of a set height (RichTableCell::lineHeightPt): its
        // words' lines; a picture in the line keeps its own height. "At
        // least" leaves a line of a larger font as it is.
        // A multiple (RichTableCell::lineSpacing) is of the run's own font's
        // line, measured when the layout was made.
        // A run's own multiple (RichTextRun::lineSpacing) goes before the cell's.
        if (cellRow >= 0 && layoutStatedLines) {
            FontStyle font = FontForBlock(block);
            if (run.fontSizePt > 0.0f) font.fontSize = run.fontSizePt;
            if (!run.fontFamily.empty()) font.fontFamily = run.fontFamily;
            const auto known = lineUnitCache.find(font.fontFamily + "|" + std::to_string(font.fontSize)
                                                  + (layoutLineGap ? "|gap" : "") + "|spaced");
            const float natural = known != lineUnitCache.end() ? known->second
                                                               : Px(static_cast<float>(font.fontSize)) * 1.2f;
            float height = 0.0f;
            // (Every line states its height: such a cell's lines are not
            // spaced by their fonts' heights - see MakeRunsLayout.)
            if (block.lineHeightPt > 0.0f && run.lineSpacing <= 0.0f) {
                height = block.lineHeightAtLeast ? std::max(natural, Px(block.lineHeightPt)) : Px(block.lineHeightPt);
            } else {
                height = natural * (run.lineSpacing > 0.0f ? run.lineSpacing
                                    : block.lineSpacing > 0.0f ? block.lineSpacing : 1.0f);
            }
            if (height > 0.0f) add(TextAttributeFactory::CreateAbsoluteLineHeight(static_cast<double>(height)));
        }

        // A formula: typeset, and the run's source hidden behind it - unless
        // the caret is in it, when the source is what is being edited.
        if (run.math && blockIndex >= 0 && !CaretWithin(blockIndex, cellRow, cellColumn, start, end)
            && UltraCanvasInlineMath::IsAvailable()) {
            const float sizePt = run.fontSizePt > 0.0f ? run.fontSizePt
                               : static_cast<float>(FontForBlock(block).fontSize);
            const Color color = run.color.empty() ? style.textColor : DocumentColor(run.color, style.textColor);
            std::shared_ptr<UltraCanvasInlineMath> math =
                UltraCanvasInlineMath::Typeset(run.text, Px(sizePt), color, false);
            if (math) {
                const std::string& text = layout->GetText();
                const int firstEnd = std::min(end, UCRichDocumentEditor::NextCharOffset(text, start));
                layoutHasBox = true;
                auto shape = TextAttributeFactory::CreateShape(math->GetWidth(), math->GetAscent(),
                                                               math->GetDescent());
                shape->SetRange(start, firstEnd);
                layout->InsertAttribute(std::move(shape));
                if (firstEnd < end) {
                    auto hidden = TextAttributeFactory::CreateShape(0.0, 0.0, 0.0);
                    hidden->SetRange(firstEnd, end);
                    layout->InsertAttribute(std::move(hidden));
                }
                add(TextAttributeFactory::CreateAllowBreaks(false));
                if (outInlineImages) {
                    BlockLayout::InlineImage placed;
                    placed.byteOffset = start;
                    placed.width = math->GetWidth();
                    placed.height = math->GetHeight();
                    placed.math = math;
                    outInlineImages->push_back(std::move(placed));
                }
                continue;
            }
        }

        if (run.bold)          add(TextAttributeFactory::CreateFontWeight(FontWeight::Bold));
        // A regular word in a heading, which is set bold as a whole.
        else if (run.notBold)  add(TextAttributeFactory::CreateFontWeight(FontWeight::Normal));
        if (run.italic)        add(TextAttributeFactory::CreateFontStyle(FontSlant::Italic));
        if (run.underline)     add(TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle));
        if (run.strikethrough) add(TextAttributeFactory::CreateStrikethrough(true));
        if (run.code) {
            add(TextAttributeFactory::CreateFontFamily(style.codeFontFamily));
            add(TextAttributeFactory::CreateBackground(style.codeBackgroundColor));
            add(TextAttributeFactory::CreateForeground(style.codeTextColor));
        }
        // Sub- and superscript ride on the same scale+rise pair the Markdown
        // renderer uses, so the two surfaces agree visually.
        double lineHeight = style.baseFont.fontSize * 1.3;
        if (run.subscript) {
            add(TextAttributeFactory::CreateScale(0.7));
            add(TextAttributeFactory::CreateRise(static_cast<int>(-lineHeight * 0.15)));
        }
        if (run.superscript) {
            add(TextAttributeFactory::CreateScale(0.7));
            add(TextAttributeFactory::CreateRise(static_cast<int>(lineHeight * 0.25)));
        }
        if (!run.fontFamily.empty()) add(TextAttributeFactory::CreateFontFamily(run.fontFamily));
        if (run.fontSizePt > 0.0f)   add(TextAttributeFactory::CreateFontSize(run.fontSizePt));
        // A run's own letter spacing, over the whole text's (the later of
        // two attributes on the same letters is the one that counts).
        if (run.letterSpacingPt)
            add(TextAttributeFactory::CreateLetterSpacing(static_cast<double>(Px(*run.letterSpacingPt))));
        if (!run.color.empty()) {
            add(TextAttributeFactory::CreateForeground(DocumentColor(run.color, style.textColor)));
        }
        if (run.change == RichTextRun::Change::Inserted) {
            add(TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle));
            add(TextAttributeFactory::CreateForeground(style.insertionColor));
        } else if (run.change == RichTextRun::Change::Deleted) {
            add(TextAttributeFactory::CreateStrikethrough(true));
            add(TextAttributeFactory::CreateForeground(style.deletionColor));
        }
        if (!run.highlightColor.empty()) {
            add(TextAttributeFactory::CreateBackground(DocumentColor(run.highlightColor, Colors::Transparent)));
        } else if (!run.commentIds.empty() && showComments && !printing) {
            // Text under a comment that is still open.
            const auto& comments = editor.GetDocument()->comments;
            bool open = false;
            for (int id : run.commentIds) {
                open = open || (id >= 0 && id < static_cast<int>(comments.size()) && !comments[static_cast<size_t>(id)].resolved);
            }
            if (open) add(TextAttributeFactory::CreateBackground(style.commentHighlightColor));
        }
        if (!run.linkTarget.empty()) {
            add(TextAttributeFactory::CreateForeground(style.linkColor));
            add(TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle));
            if (outHits) {
                // One rect per layout line the run covers, so a link that wraps
                // is clickable on both lines.
                for (const LayoutLineRange& line : layout->GetLineByteRanges()) {
                    int from = std::max(start, line.startByte);
                    int to = std::min(end, line.startByte + line.lengthBytes);
                    if (from >= to) continue;
                    Rect2Di a = layout->IndexToPos(from);
                    Rect2Di b = layout->IndexToPos(to);
                    RichTextHitRect hit;
                    hit.bounds = Rect2Df(static_cast<float>(a.x), static_cast<float>(a.y),
                                         static_cast<float>(std::max(1, b.x - a.x)),
                                         static_cast<float>(std::max(1, a.height)));
                    hit.linkTarget = run.linkTarget;
                    hit.blockIndex = blockIndex;
                    outHits->push_back(hit);
                }
            }
        }
    }

    if (block.type == RichBlockType::BlockQuote) {
        auto fg = TextAttributeFactory::CreateForeground(style.quoteTextColor);
        fg->SetRange(0, position);
        layout->InsertAttribute(std::move(fg));
    }

    // A hidden space is a box of no height, which a line of a set height
    // (a paragraph's or a cell's "exactly" or "at least") would pad to the
    // whole height round the baseline - making its line taller, and taller
    // or not as the caret leaves its end or comes to it. Out of the line's
    // height, it takes no room up or down - unless it is all the line holds.
    const std::string& laidText = layout->GetText();
    for (const auto& [from, end] : hiddenSpaces) {
        if (from <= 0 || from > static_cast<int>(laidText.size()) || laidText[static_cast<size_t>(from - 1)] == '\n') continue;
        if (auto none = TextAttributeFactory::CreateAbsoluteLineHeight(0.0)) {
            none->SetRange(from, end);
            layout->InsertAttribute(std::move(none));
        }
    }
}

bool UltraCanvasRichTextEdit::CaretWithin(int blockIndex, int cellRow, int cellColumn,
                                          int start, int end) const {
    if (printing) return false;               // output shows formulas typeset
    auto inside = [&](const RichDocPosition& p) {
        return p.blockIndex == blockIndex && p.cellRow == cellRow && p.cellColumn == cellColumn
            && p.byteOffset > start && p.byteOffset < end;
    };
    // At either edge the caret is beside the formula, not in it; only a
    // caret strictly inside opens the source.
    return inside(editor.GetCaret()) || inside(editor.GetAnchor());
}

// Splits a paragraph that is narrowed beside a float into its narrow lines
// (the ones starting above bl.intrudeUntil) and the rest, laid out again at
// the column's full width from the first line below the float.
void UltraCanvasRichTextEdit::SplitBesideFloat(IRenderContext* ctx, const RichDocBlock& block, int blockIndex,
                                               BlockLayout& bl, float fullIndent) {
    const std::vector<LayoutLineExtent> lines = bl.layout->GetLineExtents();
    // Below its own top-and-bottom picture (jumpTo) the text goes on after
    // the last line that fits above it; beside a float, after the last line
    // that starts level with it.
    const bool jump = bl.jumpTo > 0.0f;
    int split = -1;
    float headHeight = 0.0f;
    for (size_t i = 1; i < lines.size(); i++) {
        const bool below = jump ? lines[i].top + lines[i].height > bl.jumpFrom + 0.5f
                                : lines[i].top >= bl.intrudeUntil - 0.5f;
        if (below) {
            split = lines[i].startByte;
            headHeight = lines[i].top;
            break;
        }
    }
    if (split <= 0) return;                     // the float is beside every line
    const float tailTop = jump ? std::max(headHeight, bl.jumpTo) : headHeight;

    // The rest goes on as further lines of the paragraph: no first-line
    // indent, at the paragraph's own indent across the whole column.
    RichDocBlock rest = block;
    rest.firstLineIndentPt = 0.0f;
    const float left = std::max(0.0f, fullIndent);
    const float width = block.type == RichBlockType::ListItem
        ? std::max(1.0f, ColumnWidth() - left)
        : std::max(1.0f, ColumnWidth() - left - Px(std::max(0.0f, RightSideIndentPt(block))));
    std::vector<BlockLayout::InlineImage> unused;      // the head already placed its pictures
    std::unique_ptr<ITextLayout> tail = MakeRunsLayout(ctx, rest, RunsFrom(block.runs, split), width,
                                                       nullptr, blockIndex, &unused, left);
    if (!tail) return;
    std::unique_ptr<ITextLayout> head = std::move(bl.layout);
    bl.layout = std::make_unique<SplitTextLayout>(std::move(head), std::move(tail), split, headHeight,
                                                  left - bl.textLeft, tailTop);
    // Links are found again through the joined layout.
    if (!bl.hitRects.empty()) {
        bl.hitRects.clear();
        int position = 0;
        for (const RichTextRun& run : block.runs) {
            const int start = position + (run.lineBreakBefore ? 1 : 0);
            const int end = start + static_cast<int>(run.text.size());
            position = end;
            if (run.linkTarget.empty() || start >= end) continue;
            for (const LayoutLineRange& line : bl.layout->GetLineByteRanges()) {
                const int from = std::max(start, line.startByte);
                const int to = std::min(end, line.startByte + line.lengthBytes);
                if (from >= to) continue;
                const Rect2Di a = bl.layout->IndexToPos(from);
                const Rect2Di b = bl.layout->IndexToPos(to);
                RichTextHitRect hit;
                hit.bounds = Rect2Df(static_cast<float>(a.x), static_cast<float>(a.y),
                                     static_cast<float>(std::max(1, b.x - a.x)), static_cast<float>(std::max(1, a.height)));
                hit.linkTarget = run.linkTarget;
                hit.blockIndex = blockIndex;
                bl.hitRects.push_back(hit);
            }
        }
    }
}

void UltraCanvasRichTextEdit::ApplySelectionAttributes(ITextLayout* layout, int blockIndex,
                                                       int cellRow, int cellColumn) const {
    if (!layout || !editor.HasSelection() || printing) return;
    RichDocRange range = editor.GetSelectionRange();
    if (blockIndex < range.start.blockIndex || blockIndex > range.end.blockIndex) return;

    // A block of whole cells is shown as a wash over each cell (see
    // RenderBlock), not as highlighted text.
    if (editor.HasCellSelection()) return;
    // Otherwise a cell's layout only carries the highlight when the selection
    // is in that cell - the selection is inside it, so start and end agree.
    const bool wantCell = (cellRow >= 0 && cellColumn >= 0);
    if (wantCell != range.start.InCell()) return;
    if (wantCell && (range.start.cellRow != cellRow || range.start.cellColumn != cellColumn)) return;

    int length = static_cast<int>(layout->GetText().size());
    int from = (blockIndex == range.start.blockIndex) ? range.start.byteOffset : 0;
    int to   = (blockIndex == range.end.blockIndex)   ? range.end.byteOffset   : length;
    from = std::max(0, std::min(from, length));
    to   = std::max(from, std::min(to, length));
    if (from == to) return;

    if (auto* split = dynamic_cast<SplitTextLayout*>(layout)) {
        // Both parts of a split paragraph carry their share.
        const int at = split->SplitByte();
        if (from < at) {
            auto head = TextAttributeFactory::CreateBackground(style.selectionColor);
            head->SetRange(from, std::min(to, at));
            split->Head().InsertAttribute(std::move(head));
        }
        if (to > at) {
            auto tail = TextAttributeFactory::CreateBackground(style.selectionColor);
            tail->SetRange(std::max(from, at) - at, to - at);
            split->Tail().InsertAttribute(std::move(tail));
        }
        return;
    }
    auto bg = TextAttributeFactory::CreateBackground(style.selectionColor);
    bg->SetRange(from, to);
    layout->InsertAttribute(std::move(bg));
}

std::unique_ptr<ITextLayout> UltraCanvasRichTextEdit::MakeRunsLayout(
        IRenderContext* ctx, const RichDocBlock& block, const std::vector<RichTextRun>& runs,
        float wrapWidth, std::vector<RichTextHitRect>* outHits, int blockIndex,
        std::vector<BlockLayout::InlineImage>* outInlineImages, float paragraphOriginX,
        int cellRow, int cellColumn) const {
    std::string text = UCRichDocumentEditor::RunsText(runs);
    // A document's layout: its words as wide as their fonts say, so its
    // lines break where they do in the program that wrote it.
    auto layout = ctx->CreateDocumentTextLayout(text);
    layout->SetFontStyle(FontForBlock(block));
    if (wrapWidth > 0) {
        layout->SetExplicitWidth(wrapWidth);
        layout->SetWrap(TextWrap::WrapWordChar);
    }
    // Right-to-left: the text layout takes its base direction from the first
    // letter, and mirrors left and right alignment in a paragraph that starts
    // with a right-to-left one. A paragraph marked right-to-left runs right to
    // left whatever its first letter (its base direction: its mixed text is
    // ordered so and its tabs measured from the right); there left and right
    // alignment are not mirrored.
    const int firstStrong = UCRichDocumentEditor::FirstStrongDirection(text);
    if (block.rightToLeft) layout->SetBaseDirection(TextBaseDirection::RightToLeft);
    if (block.rightToLeft || firstStrong > 0) {
        RichTextAlign visual = block.align;
        if (visual == RichTextAlign::Default) visual = RichTextAlign::Right;
        if (!block.rightToLeft && firstStrong > 0
            && (visual == RichTextAlign::Left || visual == RichTextAlign::Right)) {
            visual = visual == RichTextAlign::Left ? RichTextAlign::Right : RichTextAlign::Left;
        }
        layout->SetAlignment(ToTextAlignment(visual));
    } else if (block.align != RichTextAlign::Default) {
        layout->SetAlignment(ToTextAlignment(block.align));
    }
    // Lines a font's own distance apart: its ascent and descent and the line
    // gap its designer gave it, as a word processor sets them (without the
    // gap Arial's lines are 3% closer, and a page holds a line or two more
    // than it should). A paragraph's own spacing replaces it below.
    // Not where the document keeps its lines without the gap
    // (UCRichDocument::fontLineGap).
    const UCRichDocument* laidOut = editor.GetDocument().get();
    const bool lineGap = !laidOut || laidOut->fontLineGap;
    layout->SetLineSpacing(lineGap ? 1.0f : 0.0f);
    // An empty line of a set height (RichTextRun::emptyLineHeightPt) is a
    // multiple of the font's own line: how tall that is, measured once per font.
    // The same unit is the line a paragraph keeps below a picture that
    // stands on a line of its own.
    emptyLineUnitPx = 0.0f;
    layoutLineGap = lineGap;
    for (const RichTextRun& run : runs) {
        const bool ownLinePicture = run.IsInlineImage()
            && (run.imageWrap == RichTextRun::ImageWrap::TopAndBottom
                || (run.imageWrap == RichTextRun::ImageWrap::Square && run.imageFloatAlign == RichTextAlign::Center));
        if (run.emptyLineHeightPt <= 0.0f && !ownLinePicture) continue;
        const FontStyle font = FontForBlock(block);
        // (The line as lines are spaced: its fonts' height, line gap included.)
        const std::string key = font.fontFamily + "|" + std::to_string(font.fontSize) + (lineGap ? "|gap" : "")
                              + "|spaced";
        auto known = lineUnitCache.find(key);
        if (known == lineUnitCache.end()) {
            auto probe = ctx->CreateDocumentTextLayout("X");
            probe->SetFontStyle(font);
            probe->SetLineSpacing(lineGap ? 1.0f : 0.0f);
            known = lineUnitCache.emplace(key, SpacedLayoutHeight(*probe)).first;
        }
        emptyLineUnitPx = known->second;
        break;
    }
    // A cell's lines of a set height or multiple, and a picture in a line:
    // each run's own font's line.
    {
        layoutStatedLines = cellRow >= 0 && (block.lineHeightPt > 0.0f || block.lineSpacing > 0.0f);
        for (const RichTextRun& run : runs) layoutStatedLines = layoutStatedLines || (cellRow >= 0 && run.lineSpacing > 0.0f);
        const bool cellLines = layoutStatedLines;
        for (const RichTextRun& run : runs) {
            if (run.IsTextFrame() || run.text.empty()) continue;
            if (!run.IsInlineImage() && !cellLines) continue;
            FontStyle font = FontForBlock(block);
            if (run.fontSizePt > 0.0f) font.fontSize = run.fontSizePt;
            if (!run.fontFamily.empty()) font.fontFamily = run.fontFamily;
            // A picture stands in its font's line of text (ascent and
            // descent); a cell's stated line is a multiple of its font's
            // line as lines are spaced (line gap included).
            const bool spaced = !run.IsInlineImage();
            const std::string key = font.fontFamily + "|" + std::to_string(font.fontSize) + (lineGap ? "|gap" : "")
                                  + (spaced ? "|spaced" : "");
            if (lineUnitCache.count(key)) continue;
            auto probe = ctx->CreateDocumentTextLayout("X");
            probe->SetFontStyle(font);
            probe->SetLineSpacing(lineGap ? 1.0f : 0.0f);
            lineUnitCache.emplace(key, spaced ? SpacedLayoutHeight(*probe)
                                              : static_cast<float>(probe->GetLayoutHeight()));
        }
    }
    // A paragraph's lines "at least" so tall: the natural line they never go
    // below is its largest font's, line gap included.
    layoutNaturalLinePx = 0.0f;
    if (paragraphOriginX >= 0.0f && block.lineHeightPt > 0.0f && block.lineHeightAtLeast && !text.empty()) {
        FontStyle font = FontForBlock(block);
        float largest = 0.0f;
        for (const RichTextRun& run : runs) {
            if (run.IsInlineImage() || run.IsTextFrame() || run.text.empty()) continue;
            const float size = run.fontSizePt > 0.0f ? run.fontSizePt : static_cast<float>(FontForBlock(block).fontSize);
            if (size <= largest) continue;
            largest = size;
            font.fontSize = size;
            font.fontFamily = run.fontFamily.empty() ? FontForBlock(block).fontFamily : run.fontFamily;
        }
        const std::string key = font.fontFamily + "|" + std::to_string(font.fontSize) + (lineGap ? "|gap" : "")
                              + "|spaced";
        auto known = lineUnitCache.find(key);
        if (known == lineUnitCache.end()) {
            auto probe = ctx->CreateDocumentTextLayout("X");
            probe->SetFontStyle(font);
            probe->SetLineSpacing(lineGap ? 1.0f : 0.0f);
            known = lineUnitCache.emplace(key, SpacedLayoutHeight(*probe)).first;
        }
        layoutNaturalLinePx = known->second;
    }
    if (paragraphOriginX >= 0.0f) {
        ApplyParagraphGeometry(layout.get(), block, text, paragraphOriginX, wrapWidth);
    }
    // Unkerned where the document says so (UCRichDocument::letterKerning).
    if (const UCRichDocument* document = editor.GetDocument().get(); document && !document->letterKerning && !text.empty()) {
        if (auto unkerned = TextAttributeFactory::CreateFontFeatures("kern=0")) {
            unkerned->SetRange(0, static_cast<int>(text.size()));
            layout->InsertAttribute(std::move(unkerned));
        }
    }
    layoutHasBox = false;
    ApplyRunAttributes(layout.get(), block, runs, outHits, blockIndex, outInlineImages, cellRow, cellColumn);
    // A box standing in a line (a picture, a drawn shape, a formula) makes
    // its line as tall as it is - which Pango forgets when lines are spaced
    // by their fonts' heights: the box's line then is a line of text, and
    // the box lies over its neighbours. Such a paragraph is set without.
    // So is a cell whose lines have a set height or multiple: a height in
    // points is the whole line.
    const bool statedLines = layoutStatedLines;
    if (lineGap && (layoutHasBox || statedLines)) layout->SetLineSpacing(0.0f);
    return layout;
}

void UltraCanvasRichTextEdit::BuildBlockLayout(IRenderContext* ctx, int blockIndex) {
    // The block with the caret shows an input method's composition in its
    // text: laid out with it spliced in at the caret, underlined, and put back.
    const RichDocPosition caret = editor.GetCaret();
    if (!preeditText.empty() && caret.blockIndex == blockIndex
        && blockIndex < static_cast<int>(editor.GetDocument()->blocks.size())) {
        RichDocBlock& block = editor.GetDocument()->blocks[static_cast<size_t>(blockIndex)];
        std::vector<RichTextRun>* runs = &block.runs;
        if (caret.InCell()) {
            runs = nullptr;
            if (caret.cellRow < static_cast<int>(block.tableRows.size())
                && caret.cellColumn < static_cast<int>(block.tableRows[static_cast<size_t>(caret.cellRow)].cells.size())) {
                runs = &block.tableRows[static_cast<size_t>(caret.cellRow)].cells[static_cast<size_t>(caret.cellColumn)].runs;
            }
        }
        if (runs) {
            const std::vector<RichTextRun> saved = *runs;
            RichTextRun composing = editor.FormatAt(caret);
            composing.text = preeditText;
            composing.underline = true;
            composing.lineBreakBefore = false;
            // Split the run the caret is in and put the composition between.
            int offset = 0;
            size_t at = runs->size();
            for (size_t i = 0; i < runs->size(); i++) {
                RichTextRun& run = (*runs)[i];
                const int start = offset + (run.lineBreakBefore ? 1 : 0);
                const int end = start + static_cast<int>(run.text.size());
                if (caret.byteOffset <= start && (caret.byteOffset < start || !run.lineBreakBefore)) {
                    at = i;
                    break;
                }
                if (caret.byteOffset < end) {
                    RichTextRun tail = run;
                    tail.text = run.text.substr(static_cast<size_t>(caret.byteOffset - start));
                    tail.lineBreakBefore = false;
                    run.text.resize(static_cast<size_t>(caret.byteOffset - start));
                    runs->insert(runs->begin() + static_cast<std::ptrdiff_t>(i) + 1, tail);
                    at = i + 1;
                    break;
                }
                offset = end;
            }
            runs->insert(runs->begin() + static_cast<std::ptrdiff_t>(at), composing);
            BuildBlockLayoutFor(ctx, blockIndex);
            *runs = saved;
            return;
        }
    }
    BuildBlockLayoutFor(ctx, blockIndex);
}

void UltraCanvasRichTextEdit::BuildBlockLayoutFor(IRenderContext* ctx, int blockIndex) {
    // A block in a section of columns is laid out at its column's width.
    const bool bodyBlock = !furnitureEdit || placingParkedBody;
    const float width = bodyBlock && static_cast<size_t>(blockIndex) < blockColumnWidths.size()
                      ? blockColumnWidths[static_cast<size_t>(blockIndex)] : 0.0f;
    columnWidthOverride = width;
    BuildBlockLayout(ctx, editor.GetDocument()->blocks, blockIndex,
                     blockLayouts[static_cast<size_t>(blockIndex)], blockIndex);
    columnWidthOverride = 0.0f;
    blockLayouts[static_cast<size_t>(blockIndex)].builtWidth = width;
}

void UltraCanvasRichTextEdit::BuildBlockLayout(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks,
                                               int index, BlockLayout& bl, int blockIndex) {
    const RichDocBlock& block = blocks[static_cast<size_t>(index)];

    bl.layout.reset();
    bl.cells.clear();
    bl.cellColumns.clear();
    bl.cellRows.clear();
    bl.hitRects.clear();
    bl.markerText.clear();
    bl.checkbox = bl.checked = false;
    bl.image.reset();
    bl.displayMath.reset();
    bl.inlineImages.clear();
    bl.slices.clear();
    bl.rowBreaks.clear();
    bl.headerRowsHeight = 0.0f;

    // Floating pictures beside the block take room from the column's sides.
    const float intrudeLeft = blockIndex >= 0 ? bl.intrudeLeft : 0.0f;
    const float intrudeRight = blockIndex >= 0 ? bl.intrudeRight : 0.0f;
    float indent = BlockIndentFor(block) + intrudeLeft;
    bl.markerLeft = std::max(intrudeLeft, indent - style.listIndent * 0.8f);
    if (block.type == RichBlockType::ListItem && block.orderedList) {
        // A level's text starts after its widest label, as in a word
        // processor: "(III)" and "1.2.10." need more room than "1.", and
        // every item of the level lines up behind the widest one.
        const float labels = WidestSiblingLabel(ctx, blocks, index);
        const float needed = style.listIndent * static_cast<float>(block.listLevel) + labels
                           + std::max(4.0f, static_cast<float>(MarkerFontFor(block).fontSize) * 0.4f);
        indent = std::max(indent, needed);
    }
    bl.textLeft = indent;
    const float columnSpan = std::max(24.0f + indent, ColumnWidth() - intrudeRight);
    float wrapWidth = std::max(1.0f, columnSpan - indent);
    // A right-to-left list item is the mirror image: its indent and its
    // number or bullet are on the right, the text ends before them.
    bl.markerOnRight = false;
    if (block.type == RichBlockType::ListItem
        && (block.rightToLeft
            || UCRichDocumentEditor::FirstStrongDirection(UCRichDocumentEditor::RunsText(block.runs)) > 0)) {
        bl.markerOnRight = true;
        bl.textLeft = intrudeLeft;
        bl.markerLeft = columnSpan - (bl.markerLeft - intrudeLeft) ;    // mirrored: the marker's right edge
    }
    if (block.type != RichBlockType::ListItem) {
        // A hanging indent puts the first line left of the others: the layout
        // starts there, and its (negative) indent moves the rest back in.
        // (Left of the column even, where the indent is smaller than the
        // hang - Writer's headings - as far as the page's margin reaches.)
        // A right-to-left paragraph's first line hangs out to the right, as
        // far as the right margin: the layout ends there, and the text layout
        // moves the other lines back in from the right.
        const float hang = Px(std::min(0.0f, block.firstLineIndentPt));
        const float rightIndent = Px(std::max(0.0f, RightSideIndentPt(block)));
        if (HangsToTheRight(block)) {
            const float rightEdge = std::min(columnSpan + (pageView ? Px(EffectivePageSetup().marginRightPt) : 0.0f),
                                             columnSpan - rightIndent - hang);
            wrapWidth = std::max(1.0f, rightEdge - bl.textLeft);
        } else {
            bl.textLeft = std::max(pageView ? -Px(EffectivePageSetup().marginLeftPt) : 0.0f, indent + hang);
            wrapWidth = std::max(1.0f, columnSpan - bl.textLeft - rightIndent);
        }
    }

    switch (block.type) {
        case RichBlockType::HorizontalRule:
            bl.bounds.width = columnSpan;
            bl.bounds.height = std::max(8.0f, static_cast<float>(style.baseFont.fontSize));
            break;

        case RichBlockType::PageBreak:
            bl.bounds.width = columnSpan;
            bl.bounds.height = std::max(12.0f, static_cast<float>(style.baseFont.fontSize) * 1.2f);
            break;

        case RichBlockType::Image: {
            const UCRichDocument& document = *editor.GetDocument();
            if (block.mediaIndex >= 0
                && block.mediaIndex < static_cast<int>(document.media.size())) {
                bl.image = LoadDocumentPicture(document.media[static_cast<size_t>(block.mediaIndex)]);
            }
            const Size2Df size = PictureLayoutSize(block.imageWidthPt, block.imageHeightPt,
                                                   PictureOwnSizePx(document, block.mediaIndex, bl.image.get()),
                                                   Size2Df(160.0f, 120.0f));
            float width = size.width;
            float height = size.height;
            // Set out into the margin where its paragraph's left indent is
            // negative (a letterhead's logo), as far as the page's edge.
            if (pageView && LeftSideIndentPt(block) < 0.0f) {
                bl.textLeft = std::max(-Px(EffectivePageSetup().marginLeftPt), indent + Px(LeftSideIndentPt(block)));
            }
            // Never wider than the text column; keep the aspect ratio.
            const float room = std::max(8.0f, columnSpan - bl.textLeft - Px(std::max(0.0f, RightSideIndentPt(block))));
            if (width > room && width > 0) {
                height *= room / width;
                width = room;
            }
            bl.bounds.width = std::max(8.0f, width);
            bl.bounds.height = std::max(8.0f, height);
            // A centred or right-aligned picture paragraph sits where its
            // alignment puts it in the room it has.
            const float spare = std::max(0.0f, room - bl.bounds.width);
            if (block.align == RichTextAlign::Center) bl.textLeft += spare * 0.5f;
            else if (block.align == RichTextAlign::Right) bl.textLeft += spare;
            break;
        }

        case RichBlockType::Table: {
            // Where each cell actually sits is resolved by the shared grid
            // walk in the model, which the structural table operations use too
            // - two implementations of "which column is this cell in" would
            // drift, and a disagreement between layout and editing is a caret
            // landing in the wrong cell.
            const RichTableGrid grid = BuildTableGrid(block);
            const size_t columnCount = static_cast<size_t>(grid.columnCount);
            if (columnCount == 0) {
                bl.bounds.width = columnSpan;
                bl.bounds.height = static_cast<float>(style.baseFont.fontSize);
                break;
            }
            // The table's own width and place in the column: a fixed or
            // relative width from the document, else the whole column.
            const float columnSpace = std::max(24.0f * static_cast<float>(columnCount), columnSpan - indent);
            float tableWidth = columnSpace;
            // A width in points is kept where it is a little more than the
            // column's (Word lets such a table reach into the margin or the
            // gap between columns): squeezed, its words no longer fit its cells.
            if (block.tableWidthPt > 0.0f) {
                tableWidth = std::min(Px(block.tableWidthPt), columnSpace + Px(EffectivePageSetup().marginRightPt));
            }
            else if (block.tableWidthPercent > 0.0f) tableWidth = columnSpace * std::min(100.0f, block.tableWidthPercent) / 100.0f;
            // One of its column lines is being dragged: the widths it has now.
            const std::vector<float>* dragged = columnDrag && blockIndex >= 0 && columnDrag->blockIndex == blockIndex
                                                    && columnDrag->Moved() && columnDrag->widths.size() == columnCount
                                                ? &columnDrag->widths : nullptr;
            if (dragged) tableWidth = std::accumulate(dragged->begin(), dragged->end(), 0.0f);
            tableWidth = std::max(tableWidth, 24.0f * static_cast<float>(columnCount));
            float tableLeft = 0.0f;
            switch (block.tableAlign) {
                case RichTextAlign::Center: tableLeft = (columnSpace - tableWidth) * 0.5f; break;
                case RichTextAlign::Right: tableLeft = columnSpace - tableWidth; break;
                // Left of the column too (Word's negative w:tblInd), as
                // far as the page's margin reaches.
                default: tableLeft = std::clamp(Px(block.tableIndentPt), -Px(EffectivePageSetup().marginLeftPt),
                                                std::max(0.0f, columnSpace - tableWidth)); break;
            }
            float columnWidth = tableWidth / static_cast<float>(columnCount);
            // Column geometry: the document's own relative widths when it has
            // one per grid column (a narrow date column beside a wide text
            // one), otherwise equal shares - scaled to the text column either
            // way. A width list that no longer matches the grid (a column
            // inserted since) falls back to equal shares.
            std::vector<float> columnLeft(columnCount + 1, 0.0f);
            {
                const std::vector<float>& widths = dragged ? *dragged : block.tableColumnWidths;
                float total = 0.0f;
                bool usable = widths.size() == columnCount;
                for (float w : widths) {
                    if (!(w > 0.0f)) usable = false;
                    total += w;
                }
                for (size_t c = 0; c < columnCount; c++) {
                    float share = usable ? tableWidth * widths[c] / total : columnWidth;
                    // A width the document states is kept, however narrow
                    // (a hair of a column that only sets another off).
                    columnLeft[c + 1] = columnLeft[c] + std::max(usable ? 1.0f : 24.0f, share);
                }
            }

            // Columns that give way to their content (RichDocBlock::
            // tableAutoFit): one narrower than the longest word or the widest
            // picture in it takes what it needs from the columns with room
            // to spare, then from the room beside the table.
            if (block.tableAutoFit && !dragged && columnCount > 0) {
                std::vector<float> need(columnCount, 0.0f);
                std::vector<int> covered(columnCount, 0);
                for (const RichTableRow& row : block.tableRows) {
                    size_t gridColumn = 0;
                    for (const RichTableCell& modelCell : row.cells) {
                        while (gridColumn < columnCount && covered[gridColumn] > 0) gridColumn++;
                        if (gridColumn >= columnCount) break;
                        const size_t span = static_cast<size_t>(std::clamp(modelCell.columnSpan, 1,
                                                                static_cast<int>(columnCount - gridColumn)));
                        if (modelCell.rowSpan > 1) {
                            for (size_t c = gridColumn; c < gridColumn + span; c++) covered[c] = modelCell.rowSpan;
                        }
                        if (span == 1 && !modelCell.runs.empty()) {
                            const float padLeft = modelCell.paddingLeftPt >= 0.0f ? Px(modelCell.paddingLeftPt) : 4.0f;
                            const float padRight = modelCell.paddingRightPt >= 0.0f ? Px(modelCell.paddingRightPt) : 4.0f;
                            const float width = columnLeft[gridColumn + 1] - columnLeft[gridColumn];
                            RichDocBlock cellBlock;
                            cellBlock.type = RichBlockType::Paragraph;
                            // Laid out at the column's width (pictures keep
                            // the size they have there), then broken at
                            // every word: the widest line is what it needs.
                            // (As the cell itself is: what floats or
                            // stands in its line is taken as it is there.)
                            std::vector<BlockLayout::InlineImage> unused;
                            auto measure = MakeRunsLayout(ctx, cellBlock, modelCell.runs,
                                                          std::max(1.0f, width - padLeft - padRight), nullptr,
                                                          blockIndex, &unused, -1.0f, 0, 0);
                            measure->SetWrap(TextWrap::WrapWord);
                            measure->SetExplicitWidth(1.0);
                            need[gridColumn] = std::max(need[gridColumn],
                                                        static_cast<float>(measure->GetLayoutWidth()) + padLeft + padRight);
                        }
                        gridColumn += span;
                    }
                    for (int& rows : covered) rows = std::max(0, rows - 1);
                }
                std::vector<float> widths(columnCount, 0.0f);
                float grow = 0.0f, slack = 0.0f;
                for (size_t c = 0; c < columnCount; c++) {
                    widths[c] = columnLeft[c + 1] - columnLeft[c];
                    if (need[c] > widths[c] + 0.5f) grow += need[c] - widths[c];
                    else slack += widths[c] - need[c];
                }
                if (grow > 0.0f) {
                    // From the columns with room to spare, each by its share;
                    // the rest from the room the table has beside it.
                    const float taken = std::min(grow, slack);
                    const float beside = std::max(0.0f, columnSpace - tableLeft - tableWidth);
                    const float granted = taken + std::min(grow - taken, beside);
                    const float share = granted / grow;
                    for (size_t c = 0; c < columnCount; c++) {
                        if (need[c] > widths[c] + 0.5f) widths[c] += (need[c] - widths[c]) * share;
                        else if (slack > 0.0f) widths[c] -= (widths[c] - need[c]) * taken / slack;
                    }
                    for (size_t c = 0; c < columnCount; c++) columnLeft[c + 1] = columnLeft[c] + widths[c];
                }
            }

            // A cell's position is its GRID column, which is not its index in
            // the row once anything spans: a row-spanning cell above occupies a
            // column here, and the cells of this row shift past it. The model
            // indices (row, index-within-row) are what positions address, so
            // cellRows/cellColumns keep storing those while the geometry
            // follows the grid.
            //
            // Cells still growing downwards: index into bl.cells, and the row
            // they must reach. Their height is fixed up once rows are measured.
            struct PendingSpan { size_t cellIndex; size_t lastRow; };
            std::vector<PendingSpan> pendingSpans;
            std::vector<float> rowTop(block.tableRows.size(), 0.0f);
            // Rows abut: the lines between them are shared, a document's and
            // the view's own grid alike.
            std::vector<float> rowBottom(block.tableRows.size(), 0.0f);

            float y = 0.0f;
            for (size_t r = 0; r < block.tableRows.size(); r++) {
                const RichTableRow& row = block.tableRows[r];
                rowTop[r] = y;
                float rowHeight = 0.0f;
                const size_t firstCellOfRow = bl.cells.size();

                for (size_t gridColumn = 0; gridColumn < columnCount; ) {
                    const RichTableGridSlot& slot =
                        grid.At(static_cast<int>(r), static_cast<int>(gridColumn));
                    if (!slot.Occupied() || !slot.origin) {
                        // Covered by a cell from an earlier row, or a slot this
                        // row's cells never reach (a ragged row). Either way
                        // there is nothing to lay out here.
                        gridColumn++;
                        continue;
                    }
                    const size_t cellIndex = static_cast<size_t>(slot.cellIndex);
                    const RichTableCell& modelCell = row.cells[cellIndex];
                    // Clamped exactly as the grid clamped them, or the geometry
                    // would claim room the grid does not agree the cell has.
                    const int columnSpan = std::min(std::max(1, modelCell.columnSpan),
                                                    static_cast<int>(columnCount - gridColumn));
                    const int rowSpan = std::min(std::max(1, modelCell.rowSpan),
                                                 static_cast<int>(block.tableRows.size() - r));
                    const float cellWidth = columnLeft[gridColumn + static_cast<size_t>(columnSpan)]
                                          - columnLeft[gridColumn];

                    // The room around the text: the document's cell padding,
                    // else 4 at the sides and 2 above and below (3 on the
                    // view's own grid).
                    const float padLeft = modelCell.paddingLeftPt >= 0.0f ? Px(modelCell.paddingLeftPt) : 4.0f;
                    const float padRight = modelCell.paddingRightPt >= 0.0f ? Px(modelCell.paddingRightPt) : 4.0f;
                    const float padAcross = block.tableBordersFromDocument ? 2.0f : 3.0f;
                    const float padTop = modelCell.paddingTopPt >= 0.0f ? Px(modelCell.paddingTopPt) : padAcross;
                    const float padBottom = modelCell.paddingBottomPt >= 0.0f ? Px(modelCell.paddingBottomPt) : padAcross;

                    RichDocBlock cellBlock;
                    cellBlock.type = RichBlockType::Paragraph;
                    cellBlock.align = modelCell.align;
                    cellBlock.lineHeightPt = modelCell.lineHeightPt;
                    cellBlock.lineHeightAtLeast = modelCell.lineHeightAtLeast;
                    cellBlock.lineSpacing = modelCell.lineSpacing;
                    // A cell without words is a line of the font its (empty)
                    // first run names: a heading row's small type keeps the
                    // row low.
                    if (!modelCell.runs.empty() && UCRichDocument::ConcatenateRunText(modelCell.runs).empty()) {
                        cellBlock.paragraphFontSizePt = modelCell.runs.front().fontSizePt;
                        cellBlock.paragraphFontFamily = modelCell.runs.front().fontFamily;
                    }
                    // Frames standing in the cell's lines: their paragraphs
                    // first, so the lines know how tall each is.
                    if (blockIndex >= 0 && !layingOutFurniture) {
                        const float lineWidth = std::max(16.0f, cellWidth - padLeft - padRight);
                        for (const RichTextRun& run : modelCell.runs) {
                            if (!run.IsTextFrame()) continue;
                            const RichTextFrame* nested = editor.GetDocument()->FrameFor(run);
                            const float frameWidth = std::min(lineWidth, run.imageWidthPt > 0.0f
                                ? Px(run.imageWidthPt) : nested && nested->nestedTable ? lineWidth : lineWidth * 0.5f);
                            const float inset = TextFrameInset(run.frameIndex);
                            cellFrameContent[run.frameIndex]
                                = LayoutTextFrame(ctx, run.frameIndex, std::max(8.0f, frameWidth - 2.0f * inset));
                        }
                    }
                    auto cell = std::make_unique<BlockLayout>();
                    cell->layout = MakeRunsLayout(ctx, cellBlock, modelCell.runs,
                                                  std::max(1.0f, cellWidth - padLeft - padRight), nullptr,
                                                  blockIndex, &cell->inlineImages, -1.0f,
                                                  static_cast<int>(r), static_cast<int>(cellIndex));
                    ApplySelectionAttributes(cell->layout.get(), blockIndex,
                                             static_cast<int>(r), static_cast<int>(cellIndex));
                    float textHeight = SpacedLayoutHeight(*cell->layout);
                    // A cell without words whose lines have a set height is
                    // one such line.
                    if (modelCell.lineHeightPt > 0.0f && UCRichDocument::ConcatenateRunText(modelCell.runs).empty()) {
                        textHeight = modelCell.lineHeightAtLeast ? std::max(textHeight, Px(modelCell.lineHeightPt))
                                                                 : Px(modelCell.lineHeightPt);
                    }
                    cell->bounds = Rect2Df(indent + tableLeft + columnLeft[gridColumn], y,
                                           cellWidth, textHeight + padTop + padBottom);
                    cell->textLeft = padLeft;
                    cell->textTop = padTop;
                    cell->textHeight = textHeight;
                    cell->textBottomPad = padBottom;
                    cell->verticalAlign = modelCell.verticalAlign;
                    // A cell spanning rows must not force this row to its full
                    // height; it stretches over the rows below instead.
                    if (rowSpan == 1) rowHeight = std::max(rowHeight, cell->bounds.height);

                    bl.cellColumns.push_back(static_cast<int>(cellIndex));
                    bl.cellRows.push_back(static_cast<int>(r));
                    if (rowSpan > 1) {
                        pendingSpans.push_back(PendingSpan{
                            bl.cells.size(),
                            std::min(r + static_cast<size_t>(rowSpan) - 1,
                                     block.tableRows.size() - 1)});
                    }
                    bl.cells.push_back(std::move(cell));

                    gridColumn += static_cast<size_t>(columnSpan);
                }

                if (rowHeight <= 0.0f) rowHeight = static_cast<float>(style.baseFont.fontSize) * 1.3f;
                // The height the document gives the row: at least that, or
                // exactly that.
                if (row.heightPt > 0.0f) {
                    rowHeight = row.heightExact ? Px(row.heightPt) : std::max(rowHeight, Px(row.heightPt));
                }
                // Every cell that belongs to this row alone takes its height.
                for (size_t i = firstCellOfRow; i < bl.cells.size(); i++) {
                    bool spans = false;
                    for (const PendingSpan& pending : pendingSpans) {
                        if (pending.cellIndex == i) { spans = true; break; }
                    }
                    if (!spans) bl.cells[i]->bounds.height = rowHeight;
                }
                y += rowHeight;
                rowBottom[r] = y;
            }

            // Now that every row has a height, stretch the row-spanning cells
            // down to the bottom of the last row they cover.
            for (const PendingSpan& pending : pendingSpans) {
                BlockLayout& cell = *bl.cells[pending.cellIndex];
                const float bottom = rowBottom[pending.lastRow];
                cell.bounds.height = std::max(cell.bounds.height, bottom - cell.bounds.y);
            }
            // A cell taller than its text places the text at its top,
            // middle or bottom.
            for (auto& cell : bl.cells) {
                const float spare = cell->bounds.height - cell->textTop - cell->textHeight - cell->textBottomPad;
                if (spare <= 0.0f) continue;
                if (cell->verticalAlign == RichVerticalAlign::Middle) cell->textTop += spare * 0.5f;
                else if (cell->verticalAlign == RichVerticalAlign::Bottom) cell->textTop += spare;
            }

            // Where a page may break the table: between rows no cell spans.
            for (size_t r = 1; r < block.tableRows.size(); r++) {
                bool spanned = false;
                for (const PendingSpan& pending : pendingSpans) {
                    const size_t origin = static_cast<size_t>(bl.cellRows[pending.cellIndex]);
                    if (origin < r && pending.lastRow >= r) { spanned = true; break; }
                }
                if (!spanned) bl.rowBreaks.push_back(rowTop[r]);
            }
            // Leading header rows repeat at the top of every page the table
            // continues on - as long as something follows them.
            size_t headerRows = 0;
            while (headerRows < block.tableRows.size() && block.tableRows[headerRows].header) headerRows++;
            if (headerRows > 0 && headerRows < block.tableRows.size()) bl.headerRowsHeight = rowTop[headerRows];

            bl.bounds.width = tableLeft + columnLeft[columnCount];
            bl.bounds.height = y;
            bl.columnEdges.clear();
            for (float edge : columnLeft) bl.columnEdges.push_back(indent + tableLeft + edge);
            bl.tableRoom = std::max(columnSpace, columnLeft[columnCount]);
            break;
        }

        default: {
            if (block.type == RichBlockType::MathBlock && blockIndex >= 0
                && (printing || (editor.GetCaret().blockIndex != blockIndex
                                 && editor.GetAnchor().blockIndex != blockIndex))
                && UltraCanvasInlineMath::IsAvailable()) {
                std::string source = UCRichDocumentEditor::RunsText(block.runs);
                std::replace(source.begin(), source.end(), '\n', ' ');
                bl.displayMath = UltraCanvasInlineMath::Typeset(
                    source, Px(static_cast<float>(FontForBlock(block).fontSize)), style.textColor, true);
                if (bl.displayMath) {
                    bl.bounds.width = columnSpan;
                    bl.bounds.height = bl.displayMath->GetHeight() + 8.0f;
                    break;
                }
            }
            // Drawings standing in its lines: their words first, so the
            // lines know how tall each is.
            if (blockIndex >= 0 && !layingOutFurniture) {
                for (const RichTextRun& run : block.runs) {
                    if (!run.IsTextFrame() || run.imageWrap != RichTextRun::ImageWrap::Inline) continue;
                    const float frameWidth = std::min(std::max(16.0f, wrapWidth), run.imageWidthPt > 0.0f
                        ? Px(run.imageWidthPt) : wrapWidth * 0.5f);
                    const float inset = TextFrameInset(run.frameIndex);
                    cellFrameContent[run.frameIndex]
                        = LayoutTextFrame(ctx, run.frameIndex, std::max(8.0f, frameWidth - 2.0f * inset));
                }
            }
            bl.layout = MakeRunsLayout(ctx, block, block.runs, wrapWidth,
                                       blockIndex >= 0 ? &bl.hitRects : nullptr, blockIndex,
                                       &bl.inlineImages, std::max(0.0f, bl.textLeft));   // (no origin left of the column: < 0 means none)
            // Beside a float for only its first lines: those stay narrow, and
            // the lines below it take the column's full width again.
            if (blockIndex >= 0 && !bl.markerOnRight && !block.rightToLeft
                && ((bl.intrudeUntil > 0.0f && (intrudeLeft > 0.0f || intrudeRight > 0.0f)) || bl.jumpTo > 0.0f)) {
                SplitBesideFloat(ctx, block, blockIndex, bl, indent - intrudeLeft);
            }
            ApplySelectionAttributes(bl.layout.get(), blockIndex);
            bl.bounds.width = static_cast<float>(bl.layout->GetLayoutWidth());
            bl.bounds.height = SpacedLayoutHeight(*bl.layout) + style.paragraphLeading;
            if (block.type == RichBlockType::ListItem) {
                // The document's own label ("b)", "1.2.", "(iv)") or bullet
                // when it has one; the view's otherwise.
                if (block.checkbox && !block.orderedList) {
                    bl.checkbox = true;
                    bl.checked = block.checked;
                } else if (block.orderedList) {
                    bl.markerText = RichDocListLabel(blocks, static_cast<size_t>(index));
                } else if (!block.bulletText.empty()) {
                    bl.markerText = block.bulletText;
                } else {
                    bl.markerText = style.bulletCharacters[static_cast<size_t>(
                        std::min<int>(block.listLevel, static_cast<int>(style.bulletCharacters.size()) - 1))];
                }
            }
            break;
        }
    }

    // An empty block still needs a caret-sized box to click into: a line of
    // its own font (a paragraph that only anchors a picture is one line of
    // its 10 pt, not of the view's font), at its line spacing (Word's 1.15).
    if (bl.bounds.height <= 0.0f) {
        const UCRichDocument* laidOut = editor.GetDocument().get();
        auto probe = ctx->CreateDocumentTextLayout("");
        probe->SetFontStyle(FontForBlock(block));
        probe->SetLineSpacing(block.lineSpacing > 0.0f ? block.lineSpacing
                              : (!laidOut || laidOut->fontLineGap) ? 1.0f : 0.0f);
        bl.bounds.height = SpacedLayoutHeight(*probe);
        if (bl.bounds.height <= 0.0f) bl.bounds.height = static_cast<float>(style.baseFont.fontSize) * 1.3f;
    }
    // A paragraph without words whose lines have a set height is one such
    // line, whatever its font ("exactly 14 pt" between two tables).
    if ((block.type == RichBlockType::Paragraph || block.type == RichBlockType::Heading) && block.lineHeightPt > 0.0f
        && UCRichDocument::ConcatenateRunText(block.runs).empty()) {
        bl.bounds.height = block.lineHeightAtLeast ? std::max(bl.bounds.height, Px(block.lineHeightPt))
                                                   : Px(block.lineHeightPt);
    }
    bl.valid = true;
}

void UltraCanvasRichTextEdit::EnsureLayouts(IRenderContext* ctx) {
    int blockCount = editor.GetBlockCount();
    if (static_cast<int>(blockLayouts.size()) != blockCount) {
        blockLayouts.clear();
        blockLayouts.resize(static_cast<size_t>(blockCount));
        layoutsDirty = true;
    }
    if (lastWrapWidth != ColumnWidth()) {
        for (auto& bl : blockLayouts) bl.valid = false;
        lastWrapWidth = ColumnWidth();
        layoutsDirty = true;
    }
    // The selection is painted as a layout attribute, so a layout built under
    // the old selection is stale. Invalidate what the selection left and what
    // it entered — not the whole document.
    RichDocRange selection = editor.HasSelection()
            ? editor.GetSelectionRange()
            : RichDocRange(editor.GetCaret(), editor.GetCaret());
    if (selection.start != appliedSelection.start || selection.end != appliedSelection.end) {
        auto invalidateSpan = [this](const RichDocRange& range) {
            for (int i = std::max(0, range.start.blockIndex);
                 i <= range.end.blockIndex && i < static_cast<int>(blockLayouts.size()); i++) {
                blockLayouts[static_cast<size_t>(i)].valid = false;
            }
        };
        invalidateSpan(appliedSelection);
        invalidateSpan(selection);
        appliedSelection = selection;
        layoutsDirty = true;
    }

    if (!layoutsDirty) return;

    // Note marks number themselves in document order; a reference added,
    // moved or removed renumbers the others.
    // The comment pane comes and goes with the document's comments (and
    // narrows the text when it is there).
    if (!furnitureEdit && editor.GetDocument()) {
        const bool pane = showComments && !printing && !editor.GetDocument()->comments.empty()
                          && !editor.GetDocument()->ActiveComments().empty();
        if (pane != commentPaneShown) {
            commentPaneShown = pane;
            visibleAreaDirty = true;
        }
    }
    // So do caption numbers and cross-references.
    bool fieldsChanged = false;
    if (!furnitureEdit && editor.GetDocument()) fieldsChanged = editor.GetDocument()->UpdateFields();
    if (!furnitureEdit && editor.GetDocument()
        && ((!editor.GetDocument()->notes.empty() && editor.GetDocument()->UpdateNoteMarks()) || fieldsChanged)) {
        for (auto& bl : blockLayouts) bl.valid = false;
        const RichDocPosition caret = editor.GetCaret();
        const RichDocPosition clamped = editor.ClampPosition(caret);
        if (clamped != caret) editor.SetCaret(clamped, false);
    }

    // Sections of several columns (page view only): each block's width.
    // (The body's, also while a header or note is edited over it.)
    blockColumnWidths.clear();
    const UCRichDocument* body = furnitureEdit ? furnitureEdit->bodyEditor.GetDocument().get()
                                               : editor.GetDocument().get();
    hasColumns = pageView && body && body->HasColumns();
    if (hasColumns) {
        const UCRichDocument& document = *body;
        blockColumnWidths.resize(document.blocks.size(), 0.0f);
        RichSectionSetup section = document.firstSection;
        for (size_t i = 0; i < document.blocks.size(); i++) {
            if (document.blocks[i].sectionStart) section = document.blocks[i].section;
            if (section.columns > 1) {
                const float gap = Px(section.columnGapPt);
                blockColumnWidths[i] = std::max(24.0f, (columnWidth - gap * static_cast<float>(section.columns - 1))
                                                           / static_cast<float>(section.columns));
            }
        }
    }
    for (int i = 0; i < blockCount && !furnitureEdit; i++) {
        BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
        const float want = static_cast<size_t>(i) < blockColumnWidths.size() ? blockColumnWidths[static_cast<size_t>(i)] : 0.0f;
        if (bl.valid && std::abs(bl.builtWidth - want) > 0.5f) bl.valid = false;
    }

    // Continuous view: full layouts only for the blocks near the viewport.
    // Blocks outside it keep the height they had (or an estimate), so a long
    // document never pays for layouts nobody is looking at. Page view needs
    // every block's true height to know where the pages end, so it builds
    // them all.
    float y = 0.0f;
    float viewTop = scrollOffset - visibleArea.height;
    float viewBottom = scrollOffset + 2 * visibleArea.height;

    // A text frame's words are laid out at its inner width.
    const float savedWidthOverride = columnWidthOverride;
    if (IsEditingFrame()) columnWidthOverride = furnitureEdit->frameInnerWidth;
    for (int i = 0; i < blockCount; i++) {
        BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
        bool visible = pageView || furnitureEdit || ((y + bl.bounds.height >= viewTop) && (y <= viewBottom));
        if (!bl.valid && visible) {
            BuildBlockLayout(ctx, i);
        } else if (!bl.valid) {
            // Estimate: one line per block until it scrolls into view.
            const RichDocBlock& block = editor.GetBlock(i);
            bl.bounds.width = ColumnWidth();
            bl.bounds.height = static_cast<float>(style.baseFont.fontSize)
                             * (block.type == RichBlockType::Heading ? 2.0f : 1.4f);
            bl.textLeft = std::max(0.0f, BlockIndentFor(block)
                                       + (HangsToTheRight(block) ? 0.0f : Px(std::min(0.0f, block.firstLineIndentPt))));
        }
        y += bl.bounds.height + GapAfterBlock(i);
    }
    columnWidthOverride = savedWidthOverride;
    y = furnitureEdit ? PlaceFurnitureBeingEdited(ctx) : PlaceBody(ctx);
    // A page number in the body shows the page its block landed on, which is
    // only known now. Renumbering can change a block's width ("9" to "10"),
    // so the renumbered blocks are laid out and the pages placed again.
    if (pageView && !furnitureEdit && UpdateBodyPageFields()) {
        for (int i = 0; i < blockCount; i++) {
            BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
            if (!bl.valid) BuildBlockLayout(ctx, i);
        }
        y = PlaceBody(ctx);
    }
    contentHeight = std::max(0.0f, y);
    layoutsDirty = false;

    float maxScroll = std::max(0.0f, contentHeight - visibleArea.height);
    scrollOffset = std::max(0.0f, std::min(scrollOffset, maxScroll));
}

// ===== RENDERING =====

void UltraCanvasRichTextEdit::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    if (!IsVisible()) return;

    // The fonts the document needs, and the notice naming the missing ones,
    // which takes its strip off the top before the text is placed.
    if (fontReportDirty && fontReportDue) RefreshFontReport();
    const float noticeHeight = LayoutFontNotice(ctx);
    if (std::abs(noticeHeight - fontNoticeHeight) > 0.5f) {
        fontNoticeHeight = noticeHeight;
        visibleAreaDirty = true;
    }

    if (visibleAreaDirty) RecalculateVisibleArea();
    EnsureLayouts(ctx);
    // The scrollbar appearing or disappearing changes the wrap width, so the
    // visible area is settled before anything is drawn.
    float previousWidth = visibleArea.width;
    RecalculateVisibleArea();
    if (std::abs(previousWidth - visibleArea.width) > 0.5f) {
        layoutsDirty = true;
        EnsureLayouts(ctx);
    }

    if (caretMoved) {
        ScrollToCaret();
        caretMoved = false;
        EnsureLayouts(ctx);     // the scroll may have brought unbuilt blocks in
    }

    UltraCanvasUIElement::Render(ctx, dirtyRect);

    Rect2Df bounds = GetLocalBounds();
    ctx->DrawFilledRectangle(Rect2Dd(bounds.x, bounds.y, bounds.width, bounds.height),
                             pageView ? style.deskColor : style.backgroundColor,
                             style.drawBorder ? 1.0f : 0.0f,
                             style.drawBorder ? style.borderColor : Colors::Transparent);

    ctx->PushState();
    const Rect2Df view = ToElement(visibleArea);
    ctx->ClipRect(Rect2Dd(view.x, view.y, view.width, view.height));
    if (zoom != 1.0f) {
        // Drawn in document space, scaled about the view's origin.
        ctx->Translate(visibleArea.x, visibleArea.y);
        ctx->Scale(zoom, zoom);
        ctx->Translate(-visibleArea.x, -visibleArea.y);
    }
    RenderPages(ctx);
    if (furnitureEdit) RenderBodyBackdrop(ctx);
    DrawFloats(ctx, /*behindText*/ true);

    float viewTop = scrollOffset;
    float viewBottom = scrollOffset + visibleArea.height;
    for (int i = 0; i < static_cast<int>(blockLayouts.size()); i++) {
        const BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
        if (BlockVisualBottom(bl) < viewTop) continue;
        if (bl.bounds.y > viewBottom) { if (hasColumns) continue; break; }
        RenderBlock(ctx, i, bl);
    }
    DrawFloats(ctx, /*behindText*/ false);
    if (!furnitureEdit) RenderNotes(ctx);
    DrawSpellErrorMarks(ctx);
    DrawImageSelection(ctx);
    if (draggingText) {
        // Where the dragged text will land: a caret-shaped mark.
        const Rect2Df drop = PositionRect(dropPosition);
        if (drop.height > 0.0f) {
            ctx->DrawFilledRectangle(Rect2Dd(drop.x - 1.0, drop.y, 2.0, drop.height),
                                     style.cursorColor, 0.0f, Colors::Transparent);
        }
    }
    ctx->PopState();

    // A block of selected cells has no caret, as in a word processor.
    if (IsFocused() && !readOnly && !editor.HasCellSelection()) {
        UpdateCaret();
    } else {
        UltraCanvasCaret::GetInstance().Hide(this);
    }

    if (commentPaneShown) RenderCommentPane(ctx);
    DrawScrollbar(ctx);
    DrawHorizontalScrollbar(ctx);
    if (fontNoticeHeight > 0.0f) RenderFontNotice(ctx);
}

// Draws the pictures sitting inside a laid-out text. The layout reserved a box
// for each over its placeholder, so IndexToPos() gives the box's top-left and
// the picture goes straight into it.
void UltraCanvasRichTextEdit::DrawInlineImages(IRenderContext* ctx, const BlockLayout& bl,
                                               float originX, float originY) {
    if (bl.inlineImages.empty() || !bl.layout) return;
    for (const BlockLayout::InlineImage& placed : bl.inlineImages) {
        if (placed.floating) continue;        // drawn where the placement put it
        Rect2Di box = bl.layout->IndexToPos(placed.byteOffset);
        if (placed.math) {
            placed.math->Draw(ctx, originX + static_cast<double>(box.x),
                              originY + bl.layout->IndexToBaseline(placed.byteOffset));
            continue;
        }
        Rect2Dd target(originX + static_cast<double>(box.x) + placed.lineOffsetX,
                       originY + static_cast<double>(box.y) + placed.lineOffsetY,
                       placed.width, placed.height);
        // The frame whose words are being edited is drawn where it is edited.
        if (placed.frameIndex >= 0 && IsEditingFrame() && placed.frameIndex == furnitureEdit->frameIndex) continue;
        if (placed.frameIndex >= 0) {
            // A frame or drawing standing in the line.
            PlacedFloat frame;
            frame.frameIndex = placed.frameIndex;
            frame.frameContent = placed.frameContent;
            frame.rect = Rect2Df(0.0f, 0.0f, placed.width, placed.height);
            DrawTextFrame(ctx, frame, target);
            continue;
        }
        if (placed.image && placed.rotationDeg != 0.0f) {
            // Turned about the middle of its place in the line.
            ctx->PushState();
            ctx->Translate(target.x + target.width * 0.5, target.y + target.height * 0.5);
            ctx->Rotate(static_cast<double>(placed.rotationDeg) * 3.14159265358979323846 / 180.0);
            ctx->DrawImage(*placed.image, Rect2Dd(-placed.pictureWidth * 0.5, -placed.pictureHeight * 0.5,
                                                  placed.pictureWidth, placed.pictureHeight), ImageFitMode::Fill);
            ctx->PopState();
        } else if (placed.image) {
            ctx->DrawImage(*placed.image, target, ImageFitMode::Fill);
        } else {
            // Undecodable media: the same framed placeholder a block image
            // gets, so the picture's place in the line stays visible.
            ctx->DrawFilledRectangle(target, Colors::Transparent, 1.0f,
                                     style.imagePlaceholderColor);
        }
    }
}

// The pages under the text (page view), and every page's header and footer;
// outside page view, the first page's header and footer around the body.
void UltraCanvasRichTextEdit::RenderPages(IRenderContext* ctx) {
    const float viewTop = scrollOffset;
    const float viewBottom = scrollOffset + visibleArea.height;
    for (const PageFrame& frame : pages) {
        if (pageView) {
            const float bottom = frame.top + pageHeightPx;
            if (bottom < viewTop) continue;
            if (frame.top > viewBottom) break;
            const double x = visibleArea.x + pageLeftX - hScrollOffset;
            const double y = visibleArea.y + frame.top - scrollOffset;
            if (!printing) {
                ctx->DrawFilledRectangle(Rect2Dd(x + 3.0, y + 3.0, pageWidthPx, pageHeightPx),
                                         style.pageShadowColor, 0.0f, Colors::Transparent);
            }
            ctx->DrawFilledRectangle(Rect2Dd(x, y, pageWidthPx, pageHeightPx),
                                     style.pageColor, printing ? 0.0f : 1.0f,
                                     printing ? Colors::Transparent : style.borderColor);
            if (ShowsEditingMarks()) {
                // Writer's text boundaries: a corner mark at each corner of
                // the text area.
                const double left = ColumnLeft(), right = left + ColumnWidth();
                const double top = visibleArea.y + frame.bodyTop - scrollOffset;
                const double foot = visibleArea.y + frame.bodyBottom - scrollOffset;
                const double arm = 12.0;
                auto corner = [&](double cx, double cy, double dx, double dy) {
                    ctx->DrawLine(Point2Dd(cx, cy), Point2Dd(cx + dx * arm, cy), style.pageMarginGuideColor);
                    ctx->DrawLine(Point2Dd(cx, cy), Point2Dd(cx, cy + dy * arm), style.pageMarginGuideColor);
                };
                corner(left, top, -1, -1);
                corner(right, top, 1, -1);
                corner(left, foot, -1, 1);
                corner(right, foot, 1, 1);
            }
        }
        // The header or footer being edited is drawn live, as the blocks.
        const bool editedPage = furnitureEdit && furnitureEdit->noteIndex < 0
                                && static_cast<int>(&frame - pages.data()) == furnitureEdit->pageIndex;
        // Its header's and footer's floats: behind-text ones under the
        // header's text, the rest over it - all of them under the body's.
        const float viewTopFloat = scrollOffset, viewBottomFloat = scrollOffset + visibleArea.height;
        auto floats = [&](bool behind) {
            for (const PlacedFloat& placed : frame.furnitureFloats) {
                // The part being edited draws its own (and they can be picked up).
                if (editedPage && placed.inFooter == furnitureEdit->footer) continue;
                if ((placed.wrap == RichTextRun::ImageWrap::BehindText) != behind) continue;
                if (placed.rect.y + placed.rect.height < viewTopFloat || placed.rect.y > viewBottomFloat) continue;
                DrawPlacedFloat(ctx, placed);
            }
        };
        floats(true);
        if (frame.header && !(editedPage && !furnitureEdit->footer)) {
            RenderFurniture(ctx, *frame.header, pageView ? frame.headerTop : 0.0f);
        }
        if (frame.footer && !(editedPage && furnitureEdit->footer)) RenderFurniture(ctx, *frame.footer, frame.footerTop);
        floats(false);
    }
}

void UltraCanvasRichTextEdit::RenderFurniture(IRenderContext* ctx, const FurnitureLayout& furniture, float top) {
    for (size_t i = 0; i < furniture.layouts.size(); i++) {
        const BlockLayout& bl = furniture.layouts[i];
        const float originY = visibleArea.y + top + bl.bounds.y - scrollOffset;
        if (originY > visibleArea.y + visibleArea.height || originY + bl.bounds.height < visibleArea.y) continue;
        RenderBlock(ctx, furniture.blocks, static_cast<int>(i), bl, ColumnLeft(), originY, -1);
    }
}

void UltraCanvasRichTextEdit::RenderBlock(IRenderContext* ctx, int blockIndex,
                                          const BlockLayout& bl) {
    RenderBlockPieces(ctx, editor.GetDocument()->blocks, blockIndex, bl, blockIndex);
}

// A block at its place in the content, in however many page pieces it has.
// `selectionIndex` is its index for selection and links, -1 for none.
void UltraCanvasRichTextEdit::RenderBlockPieces(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks,
                                                int blockIndex, const BlockLayout& bl, int selectionIndex) {
    if (bl.slices.empty()) {
        RenderBlock(ctx, blocks, blockIndex, bl, BlockLeft(bl),
                    visibleArea.y + bl.bounds.y - scrollOffset, selectionIndex);
        return;
    }
    // A block running over pages: each piece drawn through a clip of its own,
    // the block shifted so that piece's part of it shows there. A table's
    // header rows are drawn again above every piece after the first.
    const double left = visibleArea.x;
    const double width = visibleArea.width;
    const float viewTop = scrollOffset, viewBottom = scrollOffset + visibleArea.height;
    for (const BlockLayout::PageSlice& slice : bl.slices) {
        const float height = slice.to - slice.from;
        if (slice.top + slice.headerHeight + height < viewTop || slice.top > viewBottom) continue;
        if (slice.headerHeight > 0.0f) {
            ctx->PushState();
            ctx->ClipRect(Rect2Dd(left, visibleArea.y + slice.top - scrollOffset, width, slice.headerHeight));
            RenderBlock(ctx, blocks, blockIndex, bl, BlockLeft(bl),
                        visibleArea.y + slice.top - scrollOffset, selectionIndex);
            ctx->PopState();
        }
        ctx->PushState();
        ctx->ClipRect(Rect2Dd(left, visibleArea.y + slice.top + slice.headerHeight - scrollOffset, width, height));
        RenderBlock(ctx, blocks, blockIndex, bl, BlockLeft(bl),
                    visibleArea.y + slice.top + slice.headerHeight - slice.from - scrollOffset, selectionIndex);
        ctx->PopState();
    }
}

void UltraCanvasRichTextEdit::RenderBlock(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks,
                                          int index, const BlockLayout& bl,
                                          float originX, float originY, int blockIndex) {
    const RichDocBlock& block = blocks[static_cast<size_t>(index)];
    float textX = originX + bl.textLeft;
    DrawQuoteBars(ctx, blocks, index, bl, originX, originY);
    const float ruleX = originX + QuoteInset(block);

    switch (block.type) {
        case RichBlockType::HorizontalRule: {
            float centerY = originY + bl.bounds.height / 2.0f;
            ctx->DrawLine(Point2Dd(ruleX, centerY),
                          Point2Dd(originX + ColumnWidth(), centerY), style.ruleColor);
            if (blockIndex >= 0) DrawSelectionForNonTextBlock(ctx, blockIndex, bl, originY);
            return;
        }
        case RichBlockType::PageBreak: {
            // In page view the break is the page's end; only an editable
            // view marks where it sits.
            if (pageView && !ShowsEditingMarks()) return;
            float centerY = originY + bl.bounds.height / 2.0f;
            ctx->PushState();
            ctx->SetLineDash(UCDashPattern({4.0, 3.0}));
            ctx->DrawLine(Point2Dd(ruleX, centerY),
                          Point2Dd(originX + ColumnWidth(), centerY), style.pageBreakColor);
            ctx->PopState();
            if (blockIndex >= 0) DrawSelectionForNonTextBlock(ctx, blockIndex, bl, originY);
            return;
        }
        case RichBlockType::Image: {
            // The picture fills its frame, as Word and Writer draw it: the
            // size its document gives it is the frame, whatever the picture's
            // own proportions (a 4:1 logo in a 4.5:1 frame is stretched).
            Rect2Dd target(textX, originY, bl.bounds.width, bl.bounds.height);
            if (bl.image) {
                ctx->DrawImage(*bl.image, target, ImageFitMode::Fill);
            } else {
                // Missing or undecodable media: a framed box with the alt text,
                // so the document's structure stays visible and editable.
                ctx->DrawFilledRectangle(target, Colors::Transparent, 1.0f,
                                         style.imagePlaceholderColor);
                if (!block.imageAltText.empty()) {
                    ctx->PushState();
                    ctx->SetFontStyle(style.baseFont);
                    ctx->SetTextPaint(style.imagePlaceholderColor);
                    ctx->DrawTextInRect(block.imageAltText, target);
                    ctx->PopState();
                }
            }
            if (blockIndex >= 0) DrawSelectionForNonTextBlock(ctx, blockIndex, bl, originY);
            return;
        }
        case RichBlockType::Table: {
            // A block of selected cells: each one filled whole, under its text.
            std::vector<RichDocPosition> selectedCells;
            if (blockIndex >= 0 && !printing && editor.HasCellSelection()
                && editor.GetCaret().blockIndex == blockIndex) {
                selectedCells = editor.SelectedCells();
            }
            // The lines over all the fills: a cell's fill does not cover half
            // of the line it shares with the cell before it.
            DrawTableLines(ctx, block, bl, originX, originY);
            for (size_t i = 0; i < bl.cells.size(); i++) {
                const BlockLayout* cell = bl.cells[i].get();
                if (!cell || !cell->layout) continue;
                Rect2Dd cellRect(originX + cell->bounds.x, originY + cell->bounds.y,
                                 cell->bounds.width, cell->bounds.height);
                for (const RichDocPosition& selected : selectedCells) {
                    if (selected.cellRow == bl.cellRows[i] && selected.cellColumn == bl.cellColumns[i]) {
                        ctx->DrawFilledRectangle(cellRect, style.selectionColor, 0.0f, Colors::Transparent);
                        break;
                    }
                }
                ctx->SetCurrentPaint(style.textColor);
                const Point2Dd textAt(cellRect.x + cell->textLeft, cellRect.y + cell->textTop);
                ctx->DrawTextLayout(*cell->layout, textAt);
                DrawInlineImages(ctx, *cell, static_cast<float>(textAt.x), static_cast<float>(textAt.y));
            }

            if (blockIndex >= 0) DrawSelectionForNonTextBlock(ctx, blockIndex, bl, originY);
            return;
        }
        default:
            break;
    }

    if (block.HasParagraphFrame()) DrawParagraphFrame(ctx, blocks, index, bl, originX, originY);

    if (block.type == RichBlockType::BlockQuote) {
        ctx->DrawFilledRectangle(Rect2Dd(originX, originY, 3.0, bl.bounds.height),
                                 style.quoteBarColor, 0.0f, Colors::Transparent);
    } else if (block.type == RichBlockType::CodeBlock) {
        ctx->DrawFilledRectangle(Rect2Dd(originX, originY, ColumnWidth(), bl.bounds.height),
                                 style.codeBackgroundColor, 1.0f, style.codeBorderColor);
    }

    if (bl.checkbox) {
        const Rect2Df box = CheckboxRect(block, bl);
        const Rect2Dd rect(originX + box.x, originY + box.y, box.width, box.height);
        ctx->DrawFilledRectangle(rect, style.backgroundColor, 1.0f, style.listMarkerColor, 2.0f);
        if (bl.checked) {
            // A tick: down to the lower third, then up to the far corner.
            ctx->PushState();
            ctx->SetStrokeWidth(std::max(1.5, box.width / 7.0));
            const Point2Dd a(rect.x + rect.width * 0.22, rect.y + rect.height * 0.52);
            const Point2Dd b(rect.x + rect.width * 0.42, rect.y + rect.height * 0.74);
            const Point2Dd c(rect.x + rect.width * 0.80, rect.y + rect.height * 0.28);
            ctx->DrawLine(a, b, style.listMarkerColor);
            ctx->DrawLine(b, c, style.listMarkerColor);
            ctx->PopState();
        }
    } else if (!bl.markerText.empty()) {
        const FontStyle markerFont = MarkerFontFor(block);
        // A document's own bullet is a word processor's: in the text's
        // colour, and as large as the symbol font's it was (the view's own
        // bullets are a text font's, in the marker colour).
        const bool documentBullet = !block.orderedList && !block.checkbox && !block.bulletText.empty();
        const Color markerColor = documentBullet ? style.textColor : style.listMarkerColor;
        ctx->PushState();
        ctx->SetFontStyle(markerFont);
        ctx->SetTextPaint(markerColor);
        // At the usual marker position, unless the label is too wide to fit
        // before the text there ("1.2.3.", "(viii)"): then it moves left to
        // end a small gap before the text, but never past the column edge.
        // The standard bullets are drawn, as wide as a "•": the bundled UI
        // font has no "◦" or "▪", which showed as hex boxes where no
        // fallback font has them either.
        const bool drawnBullet = IsDrawnBullet(bl.markerText);
        const double width = static_cast<double>(
                ctx->GetTextLineWidth(drawnBullet ? std::string("\xE2\x80\xA2") : bl.markerText));
        const double gap = std::max(4.0, markerFont.fontSize * 0.4);
        double markerX = std::max(static_cast<double>(originX),
                                  std::min(static_cast<double>(originX + bl.markerLeft),
                                           static_cast<double>(originX + bl.textLeft) - gap - width));
        if (bl.markerOnRight) {
            // Mirrored: just right of where the text ends, within the indent.
            const double textRight = originX + bl.textLeft + (bl.layout ? bl.layout->GetExplicitWidth() : 0.0);
            markerX = std::max(textRight + gap, static_cast<double>(originX + bl.markerLeft) - width);
        }
        if (!drawnBullet || !DrawBulletMark(ctx, bl.markerText, Point2Dd(markerX, originY), markerFont,
                                            markerColor, documentBullet ? 1.5 : 1.0)) {
            ctx->DrawText(bl.markerText, Point2Dd(markerX, originY));
        }
        ctx->PopState();
    }

    if (bl.displayMath) {
        const double width = bl.displayMath->GetWidth();
        const double x = originX + std::max(0.0, (static_cast<double>(ColumnWidth()) - width) * 0.5);
        bl.displayMath->Draw(ctx, x, originY + 4.0 + bl.displayMath->GetAscent());
    }
    if (bl.layout) {
        ctx->SetCurrentPaint(style.textColor);
        DrawLayout(ctx, *bl.layout, Point2Dd(textX, originY));
        DrawInlineImages(ctx, bl, static_cast<float>(textX), static_cast<float>(originY));
    }
}

// A table's fills and lines. The lines are the cells' own where they come from
// a document, each at its width, style and colour, and otherwise the view's
// grid. A line two cells share is drawn once, the wider of the two. Where
// neither has one, an editable view draws a faint guide so the cells can
// still be seen (Writer's "table boundaries"); a read-only view and a print
// draw nothing there.
void UltraCanvasRichTextEdit::DrawTableLines(IRenderContext* ctx, const RichDocBlock& block, const BlockLayout& bl,
                                             float originX, float originY) const {
    struct Line {
        Point2Dd from, to;
        const RichBorder* border = nullptr;
    };
    RichBorder grid;
    grid.widthPt = 1.0f / kPixelsPerPoint;
    std::map<std::array<int, 4>, Line> lines;       // by where they are, in quarters of a pixel
    for (size_t i = 0; i < bl.cells.size(); i++) {
        const BlockLayout* cell = bl.cells[i].get();
        if (!cell || i >= bl.cellRows.size() || i >= bl.cellColumns.size()) continue;
        const size_t r = static_cast<size_t>(bl.cellRows[i]), c = static_cast<size_t>(bl.cellColumns[i]);
        if (r >= block.tableRows.size() || c >= block.tableRows[r].cells.size()) continue;
        const RichTableCell& model = block.tableRows[r].cells[c];
        const double left = originX + cell->bounds.x, top = originY + cell->bounds.y;
        const double right = left + cell->bounds.width, bottom = top + cell->bounds.height;
        if (!model.backgroundColor.empty()) {
            ctx->DrawFilledRectangle(Rect2Dd(left, top, right - left, bottom - top),
                                     DocumentColor(model.backgroundColor, Colors::Transparent), 0.0f, Colors::Transparent);
        }
        auto side = [&](const RichBorder& own, const Point2Dd& from, const Point2Dd& to) {
            const RichBorder& border = block.tableBordersFromDocument ? own : grid;
            const std::array<int, 4> key{static_cast<int>(std::lround(from.x * 4)), static_cast<int>(std::lround(from.y * 4)),
                                         static_cast<int>(std::lround(to.x * 4)), static_cast<int>(std::lround(to.y * 4))};
            Line& line = lines[key];
            if (!line.border || border.widthPt > line.border->widthPt) line = Line{from, to, &border};
        };
        side(model.borderTop, Point2Dd(left, top), Point2Dd(right, top));
        side(model.borderBottom, Point2Dd(left, bottom), Point2Dd(right, bottom));
        side(model.borderLeft, Point2Dd(left, top), Point2Dd(left, bottom));
        side(model.borderRight, Point2Dd(right, top), Point2Dd(right, bottom));
    }
    if (ShowsEditingMarks()) {
        ctx->PushState();
        ctx->SetStrokeWidth(1.0);
        for (const auto& [key, line] : lines)
            if (!line.border->IsVisible()) ctx->DrawLine(line.from, line.to, style.tableGuideColor);
        ctx->PopState();
    }
    for (const auto& [key, line] : lines) {
        if (!line.border->IsVisible()) continue;
        Point2Dd from = line.from, to = line.to;
        // A solid line along a row reaches over the lines it meets, so that
        // the corners of a wide frame are filled.
        if (from.y == to.y && line.border->style == RichBorderStyle::Solid) {
            const double half = std::max(1.0, static_cast<double>(Px(line.border->widthPt))) * 0.5;
            from.x -= half;
            to.x += half;
        }
        DrawBorderLine(ctx, *line.border, from, to, line.border == &grid ? style.tableBorderColor
                                                                        : DocumentColor(line.border->color, style.textColor));
    }
}

// A paragraph's frame and fill, just outside its text. A run of paragraphs
// with the same frame is one box: the fill closes the gaps between them, and
// only the first draws the top line and only the last the bottom one.
void UltraCanvasRichTextEdit::DrawParagraphFrame(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks,
                                                 int blockIndex, const BlockLayout& bl,
                                                 float originX, float originY) const {
    const size_t at = static_cast<size_t>(blockIndex);
    const RichDocBlock& block = blocks[at];
    const bool withPrevious = at > 0 && blocks[at - 1].HasParagraphFrame()
                              && blocks[at - 1].SameParagraphFrame(block);
    const bool withNext = at + 1 < blocks.size() && blocks[at + 1].HasParagraphFrame()
                          && blocks[at + 1].SameParagraphFrame(block);
    const float padding = kParagraphFramePadding;
    const double left = originX + QuoteInset(block) + Px(std::max(0.0f, LeftSideIndentPt(block))) - padding;
    const double right = originX + ColumnWidth() - Px(std::max(0.0f, RightSideIndentPt(block)));
    // Grouped paragraphs meet halfway across the gap between them.
    const float gapBelow = GapAfterBlock(blocks, blockIndex);
    const float gapAbove = blockIndex > 0 ? GapAfterBlock(blocks, blockIndex - 1) : 0.0f;
    const double top = originY - (withPrevious ? gapAbove * 0.5f : padding);
    const double bottom = originY + bl.bounds.height + (withNext ? gapBelow * 0.5f : padding);

    if (!block.paragraphBackground.empty()) {
        ctx->DrawFilledRectangle(Rect2Dd(left, top, right - left, bottom - top),
                                 DocumentColor(block.paragraphBackground, Colors::Transparent),
                                 0.0f, Colors::Transparent);
    }
    auto line = [&](const RichBorder& border, const Point2Dd& from, const Point2Dd& to) {
        if (!border.IsVisible()) return;
        DrawBorderLine(ctx, border, from, to, DocumentColor(border.color, style.textColor));
    };
    if (!withPrevious) line(block.paragraphBorderTop, Point2Dd(left, top), Point2Dd(right, top));
    if (!withNext) line(block.paragraphBorderBottom, Point2Dd(left, bottom), Point2Dd(right, bottom));
    line(block.paragraphBorderLeft, Point2Dd(left, top), Point2Dd(left, bottom));
    line(block.paragraphBorderRight, Point2Dd(right, top), Point2Dd(right, bottom));
}

void UltraCanvasRichTextEdit::DrawSelectionForNonTextBlock(IRenderContext* ctx, int blockIndex,
                                                            const BlockLayout& bl, float originY) {
    // Blocks with no text cannot carry a selection attribute, so a selection
    // that swallows one is shown as a translucent wash over its box.
    if (!editor.HasSelection() || printing) return;
    // A selected picture shows its frame and handles instead.
    if (HasSelectedImage() && !selectedImage.InCell() && selectedImage.blockIndex == blockIndex) return;
    RichDocRange range = editor.GetSelectionRange();
    RichDocPosition here(blockIndex, 0);
    if (here < range.start || !(here < range.end)) return;
    Color wash = style.selectionColor;
    wash.a = 110;
    // At `originY`, where this call draws the block: for a block running over
    // pages that is shifted per piece, and clipped to it.
    ctx->DrawFilledRectangle(Rect2Dd(BlockLeft(bl), originY, bl.builtWidth > 0.0f ? bl.builtWidth : ColumnWidth(), bl.bounds.height),
                             wash, 0.0f, Colors::Transparent);
}

void UltraCanvasRichTextEdit::DrawScrollbar(IRenderContext* ctx) {
    if (contentHeight <= visibleArea.height) {
        thumbRect = Rect2Df(0, 0, 0, 0);
        return;
    }
    Rect2Df bounds = TextBounds();
    float trackX = bounds.x + bounds.width - style.scrollbarWidth;
    Rect2Dd track(trackX, bounds.y, style.scrollbarWidth, bounds.height);
    ctx->DrawFilledRectangle(track, Color(245, 245, 245), 0.0f, Colors::Transparent);

    float ratio = visibleArea.height / contentHeight;
    float thumbHeight = std::max(24.0f, bounds.height * ratio);
    float maxScroll = contentHeight - visibleArea.height;
    float travel = bounds.height - thumbHeight;
    float thumbY = bounds.y + (maxScroll > 0 ? (scrollOffset / maxScroll) * travel : 0.0f);

    thumbRect = Rect2Df(trackX + 2.0f, thumbY, style.scrollbarWidth - 4.0f, thumbHeight);
    ctx->DrawFilledRectangle(Rect2Dd(thumbRect.x, thumbRect.y, thumbRect.width, thumbRect.height),
                             Color(180, 180, 180), 0.0f, Colors::Transparent, 3.0f);
}

void UltraCanvasRichTextEdit::DrawHorizontalScrollbar(IRenderContext* ctx) {
    if (!needsHorizontalScrollbar || MaxHorizontalScroll() <= 0.0f) {
        hThumbRect = Rect2Df(0, 0, 0, 0);
        return;
    }
    Rect2Df bounds = TextBounds();
    const float bar = style.scrollbarWidth;
    const float trackWidth = bounds.width - (thumbRect.width > 0 ? bar : 0.0f);
    const float trackY = bounds.y + bounds.height - bar;
    ctx->DrawFilledRectangle(Rect2Dd(bounds.x, trackY, trackWidth, bar), Color(245, 245, 245), 0.0f, Colors::Transparent);
    const float ratio = visibleArea.width / ContentWidth();
    const float thumbWidth = std::max(24.0f, trackWidth * ratio);
    const float travel = trackWidth - thumbWidth;
    const float thumbX = bounds.x + (MaxHorizontalScroll() > 0 ? hScrollOffset / MaxHorizontalScroll() * travel : 0.0f);
    hThumbRect = Rect2Df(thumbX, trackY + 2.0f, thumbWidth, bar - 4.0f);
    ctx->DrawFilledRectangle(Rect2Dd(hThumbRect.x, hThumbRect.y, hThumbRect.width, hThumbRect.height),
                             Color(180, 180, 180), 0.0f, Colors::Transparent, 3.0f);
}

void UltraCanvasRichTextEdit::UpdateCaret() {
    auto& caret = UltraCanvasCaret::GetInstance();
    Rect2Df rect = CaretRect();
    if (rect.width <= 0 && rect.height <= 0) { caret.Hide(this); return; }

    if (rect.y + rect.height < visibleArea.y || rect.y > visibleArea.y + visibleArea.height
        || rect.x < visibleArea.x - 1.0f || rect.x > visibleArea.x + visibleArea.width + 1.0f) {
        caret.Hide(this);
        return;
    }
    rect = ToElement(rect);
    Point2Df windowPos = GetPositionInWindow();
    Rect2Di rectInWindow(static_cast<int>(windowPos.x + rect.x),
                         static_cast<int>(windowPos.y + rect.y),
                         2, static_cast<int>(std::max(4.0f, rect.height)));
    caret.Show(this, rectInWindow, style.cursorColor);
}

// ===== PICTURES =====

void UltraCanvasRichTextEdit::ForEachImage(
        const std::function<void(const RichDocPosition&, const Rect2Df&)>& visit) const {
    const auto& blocks = editor.GetDocument()->blocks;
    // originY is the layout's top in its block's own coordinates; the block
    // maps it to where it is drawn (through its page pieces).
    auto inlineImages = [&](const BlockLayout& owner, const BlockLayout& layout, float originX, float originY,
                            RichDocPosition at) {
        if (!layout.layout) return;
        for (const BlockLayout::InlineImage& placed : layout.inlineImages) {
            if (placed.math || placed.floating) continue;
            const Rect2Di box = layout.layout->IndexToPos(placed.byteOffset);
            at.byteOffset = placed.byteOffset;
            const float y = visibleArea.y + BlockToContentY(owner, originY + static_cast<float>(box.y)) - scrollOffset;
            visit(at, Rect2Df(originX + static_cast<float>(box.x) + placed.lineOffsetX, y + placed.lineOffsetY,
                              placed.width, placed.height));
        }
    };
    for (const PlacedFloat& placed : placedFloats) {
        // A frame or drawing behind the text leaves the text to the clicks;
        // the box of a frame whose words are being edited is not picked up.
        if (placed.frameIndex >= 0 && placed.wrap == RichTextRun::ImageWrap::BehindText) continue;
        if (placed.blockIndex < 0 || placed.inCell) continue;
        visit(RichDocPosition(placed.blockIndex, placed.byteOffset),
              Rect2Df(ColumnLeft() + placed.rect.x, visibleArea.y + placed.rect.y - scrollOffset,
                      placed.rect.width, placed.rect.height));
    }
    for (size_t i = 0; i < blockLayouts.size() && i < blocks.size(); i++) {
        const BlockLayout& bl = blockLayouts[i];
        if (!bl.valid) continue;
        const float top = visibleArea.y + bl.bounds.y - scrollOffset;
        const float bottom = visibleArea.y + BlockVisualBottom(bl) - scrollOffset;
        if (top > visibleArea.y + visibleArea.height || bottom < visibleArea.y) continue;
        const int index = static_cast<int>(i);
        if (blocks[i].type == RichBlockType::Image) {
            visit(RichDocPosition(index, 0), Rect2Df(BlockLeft(bl) + bl.textLeft, top, bl.bounds.width, bl.bounds.height));
            continue;
        }
        inlineImages(bl, bl, BlockLeft(bl) + bl.textLeft, 0.0f, RichDocPosition(index, 0));
        for (size_t c = 0; c < bl.cells.size(); c++) {
            const BlockLayout& cell = *bl.cells[c];
            inlineImages(bl, cell, BlockLeft(bl) + cell.bounds.x + cell.textLeft, cell.bounds.y + cell.textTop,
                         RichDocPosition(index, bl.cellRows[c], bl.cellColumns[c], 0));
        }
    }
}

bool UltraCanvasRichTextEdit::ImageAtPoint(const Point2Df& localPoint, RichDocPosition& outImage,
                                           Rect2Df& outRect) const {
    bool found = false;
    ForEachImage([&](const RichDocPosition& at, const Rect2Df& rect) {
        if (found) return;
        if (localPoint.x >= rect.x && localPoint.x <= rect.x + rect.width
            && localPoint.y >= rect.y && localPoint.y <= rect.y + rect.height) {
            outImage = at;
            outRect = rect;
            found = true;
        }
    });
    return found;
}

bool UltraCanvasRichTextEdit::ImageRectFor(const RichDocPosition& image, Rect2Df& outRect) const {
    bool found = false;
    ForEachImage([&](const RichDocPosition& at, const Rect2Df& rect) {
        if (!found && at == image) {
            outRect = rect;
            found = true;
        }
    });
    return found;
}

std::array<Point2Df, 8> UltraCanvasRichTextEdit::ImageHandleCentres(const Rect2Df& r) {
    const float cx = r.x + r.width * 0.5f, cy = r.y + r.height * 0.5f;
    const float right = r.x + r.width, bottom = r.y + r.height;
    return {Point2Df(r.x, r.y), Point2Df(cx, r.y), Point2Df(right, r.y), Point2Df(right, cy),
            Point2Df(right, bottom), Point2Df(cx, bottom), Point2Df(r.x, bottom), Point2Df(r.x, cy)};
}

int UltraCanvasRichTextEdit::ImageHandleAt(const Rect2Df& imageRect, const Point2Df& p) const {
    const std::array<Point2Df, 8> centres = ImageHandleCentres(imageRect);
    for (int i = 0; i < 8; i++) {
        if (std::abs(p.x - centres[static_cast<size_t>(i)].x) <= 6.0f
            && std::abs(p.y - centres[static_cast<size_t>(i)].y) <= 6.0f) {
            return i;
        }
    }
    return -1;
}

// The picture's rectangle while handle `resizeHandle` is dragged to
// `pointer`: the opposite side stays put; a corner keeps the proportions.
Rect2Df UltraCanvasRichTextEdit::ResizedImageRect(const Point2Df& pointer) const {
    const Rect2Df& r = resizeStartRect;
    float left = r.x, top = r.y, right = r.x + r.width, bottom = r.y + r.height;
    const float dx = pointer.x - resizeStartPoint.x, dy = pointer.y - resizeStartPoint.y;
    const int h = resizeHandle;
    if (h == kMoveHandle) return Rect2Df(r.x + dx, r.y + dy, r.width, r.height);   // a float dragged whole
    const bool west = h == 0 || h == 6 || h == 7, east = h == 2 || h == 3 || h == 4;
    const bool north = h == 0 || h == 1 || h == 2, south = h == 4 || h == 5 || h == 6;
    if (west) left += dx;
    if (east) right += dx;
    if (north) top += dy;
    if (south) bottom += dy;
    const float minimum = 8.0f;
    float width = std::max(minimum, right - left);
    float height = std::max(minimum, bottom - top);
    width = std::min(width, std::max(minimum, ColumnWidth()));
    const bool corner = (west || east) && (north || south);
    if (corner && r.width > 0.0f && r.height > 0.0f) {
        // The larger of the two changes decides; the other follows it.
        const float scale = std::max(width / r.width, height / r.height);
        width = std::min(std::max(minimum, r.width * scale), std::max(minimum, ColumnWidth()));
        height = std::max(minimum, width * r.height / r.width);
    }
    const float x = west ? r.x + r.width - width : r.x;
    const float y = north ? r.y + r.height - height : r.y;
    return Rect2Df(x, y, width, height);
}

const UltraCanvasRichTextEdit::PlacedFloat* UltraCanvasRichTextEdit::PlacedFloatAt(const RichDocPosition& object) const {
    if (object.InCell()) return nullptr;
    for (const PlacedFloat& placed : placedFloats) {
        if (placed.inCell) continue;
        if (placed.blockIndex == object.blockIndex && placed.byteOffset == object.byteOffset) return &placed;
    }
    return nullptr;
}

bool UltraCanvasRichTextEdit::HasSelectedImage() const {
    return imageSelected && editor.GetAnchor() == imageSelectionAnchor && editor.GetCaret() == imageSelectionCaret
        && editor.IsImageAt(selectedImage);
}

bool UltraCanvasRichTextEdit::SelectImage(const RichDocPosition& image) {
    if (!editor.IsImageAt(image)) return false;
    if (!image.InCell() && editor.GetBlock(image.blockIndex).type == RichBlockType::Image) {
        // The block, up to the start of what follows it (so Delete removes it).
        RichDocPosition next(image.blockIndex, 0);
        if (image.blockIndex + 1 < editor.GetBlockCount()) next = RichDocPosition(image.blockIndex + 1, 0);
        editor.SetSelection(image, next);
    } else {
        RichDocPosition end = image;
        end.byteOffset += static_cast<int>(std::string(RichTextRun::kObjectReplacement).size());
        editor.SetSelection(image, end);
    }
    selectedImage = image;
    imageSelectionAnchor = editor.GetAnchor();
    imageSelectionCaret = editor.GetCaret();
    imageSelected = true;
    editor.BreakUndoCoalescing();
    AfterSelectionChange();
    return true;
}

bool UltraCanvasRichTextEdit::SetSelectedImageSize(float widthPt, float heightPt) {
    if (readOnly || !HasSelectedImage()) return false;
    if (!editor.SetImageSize(selectedImage, widthPt, heightPt)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::GetImageDisplaySize(const RichDocPosition& image, float& widthPt, float& heightPt) const {
    float statedWidth = 0.0f, statedHeight = 0.0f;
    std::string alt;
    int media = -1;
    if (!editor.GetImageInfo(image, statedWidth, statedHeight, alt, media)) return false;
    if (statedWidth > 0.0f && statedHeight > 0.0f) {
        widthPt = statedWidth;
        heightPt = statedHeight;
        return true;
    }
    // A side of its own size: the picture decoded as the layout decodes it
    // (the image cache keeps it, keyed by its bytes), sized as it sizes it.
    const UCRichDocument* document = editor.GetDocument().get();
    if (!document || media < 0 || media >= static_cast<int>(document->media.size())) return false;
    const auto picture = LoadDocumentPicture(document->media[static_cast<size_t>(media)]);
    if (!picture) return false;
    const Size2Df size = PictureLayoutSize(statedWidth, statedHeight, PictureOwnSizePx(*document, media, picture.get()),
                                           Size2Df(0.0f, 0.0f));
    widthPt = size.width / kPixelsPerPoint;
    heightPt = size.height / kPixelsPerPoint;
    return true;
}

bool UltraCanvasRichTextEdit::GetImageNaturalSize(const RichDocPosition& image, float& widthPt, float& heightPt) const {
    float statedWidth = 0.0f, statedHeight = 0.0f;
    std::string alt;
    int media = -1;
    if (!editor.GetImageInfo(image, statedWidth, statedHeight, alt, media)) return false;
    const UCRichDocument* document = editor.GetDocument().get();
    if (!document || media < 0 || media >= static_cast<int>(document->media.size())) return false;
    const auto picture = LoadDocumentPicture(document->media[static_cast<size_t>(media)]);
    if (!picture) return false;
    const Size2Df size = PictureLayoutSize(0.0f, 0.0f, PictureOwnSizePx(*document, media, picture.get()), Size2Df(0.0f, 0.0f));
    widthPt = size.width / kPixelsPerPoint;
    heightPt = size.height / kPixelsPerPoint;
    return true;
}

std::string UltraCanvasRichTextEdit::GetSelectedImageAltText() const {
    float w = 0, h = 0;
    int media = -1;
    std::string alt;
    if (HasSelectedImage()) editor.GetImageInfo(selectedImage, w, h, alt, media);
    return alt;
}

bool UltraCanvasRichTextEdit::SetSelectedImageAltText(const std::string& altText) {
    if (readOnly || !HasSelectedImage()) return false;
    if (!editor.SetImageAltText(selectedImage, altText)) return false;
    AfterEdit();
    return true;
}

// ===== CHARTS =====

int UltraCanvasRichTextEdit::GetSelectedChartFrame() const {
    // (A frame's words being edited: the selection is in them, no chart.)
    if (furnitureEdit || !HasSelectedImage()) return -1;
    const int frame = editor.GetFrameIndexAt(selectedImage);
    return editor.GetChart(frame) ? frame : -1;
}

const RichChart* UltraCanvasRichTextEdit::GetSelectedChart() const {
    const int frame = GetSelectedChartFrame();
    return frame >= 0 ? editor.GetChart(frame) : nullptr;
}

bool UltraCanvasRichTextEdit::SelectChart(int frameIndex) {
    if (furnitureEdit || !editor.GetChart(frameIndex)) return false;
    RichDocPosition at;
    return editor.FindFrame(frameIndex, at) && SelectImage(at);
}

bool UltraCanvasRichTextEdit::SetSelectedChart(const RichChart& chart) {
    if (readOnly) return false;
    const int frame = GetSelectedChartFrame();
    if (frame < 0) return false;
    const RichDocPosition at = selectedImage;
    if (!editor.SetChart(frame, chart)) return false;
    // The engine's chart was made from the old data: made again at the next paint.
    chartCache.erase(frame);
    AfterEdit();
    SelectImage(at);
    return true;
}

bool UltraCanvasRichTextEdit::RemoveSelectedChart() {
    if (readOnly || GetSelectedChartFrame() < 0) return false;
    editor.DeleteSelection();
    imageSelected = false;
    AfterEdit();
    return true;
}

void UltraCanvasRichTextEdit::DrawImageSelection(IRenderContext* ctx) {
    if (!HasSelectedImage() || printing) return;
    Rect2Df rect;
    if (resizeHandle >= 0) {
        rect = resizePreview;
    } else if (!ImageRectFor(selectedImage, rect)) {
        return;
    }
    const Color frame(40, 110, 220);
    ctx->DrawFilledRectangle(Rect2Dd(rect.x, rect.y, rect.width, rect.height), Colors::Transparent, 1.0f, frame);
    if (readOnly) return;
    for (const Point2Df& c : ImageHandleCentres(rect)) {
        ctx->DrawFilledRectangle(Rect2Dd(c.x - 3.5, c.y - 3.5, 7.0, 7.0), Colors::White, 1.0f, frame);
    }
}

// ===== HIT TESTING =====

Rect2Df UltraCanvasRichTextEdit::CaretRect() const {
    // While composing, the caret is in the composition.
    RichDocPosition caret = editor.GetCaret();
    if (!preeditText.empty()) caret.byteOffset += preeditCursor;
    return PositionRect(caret);
}

bool UltraCanvasRichTextEdit::VisualStep(const RichDocPosition& pos, int direction, RichDocPosition& out) const {
    if (pos.blockIndex < 0 || pos.blockIndex >= static_cast<int>(blockLayouts.size())) return false;
    const BlockLayout* bl = pos.InCell() ? CellLayoutFor(pos) : &blockLayouts[static_cast<size_t>(pos.blockIndex)];
    if (!bl || !bl->layout) return false;
    const std::string text = bl->layout->GetText();
    if (!UCRichDocumentEditor::ContainsRightToLeft(text)) return false;
    const UCCursorMoveResult moved = bl->layout->MoveCursorVisually(true, pos.byteOffset, 0, direction);
    // Off either end of the paragraph: the logical neighbour (previous or
    // next paragraph) takes over.
    if (moved.newIndex < 0 || moved.newIndex > static_cast<int>(text.size())) {
        const bool rtlBlock = editor.GetBlock(pos.blockIndex).rightToLeft
                              || UCRichDocumentEditor::FirstStrongDirection(text) > 0;
        const bool forward = (direction > 0) != rtlBlock;
        out = forward ? editor.NextCharacter(editor.ContainerEnd(pos)) : editor.PreviousCharacter(editor.ContainerStart(pos));
        if (out == pos) return false;
        return true;
    }
    int index = moved.newIndex;
    for (int t = 0; t < moved.newTrailing && index < static_cast<int>(text.size()); t++) {
        index = UCRichDocumentEditor::NextCharOffset(text, index);
    }
    out = pos;
    out.byteOffset = std::clamp(index, 0, static_cast<int>(text.size()));
    return true;
}

// ===== ACCESSIBILITY =====

std::vector<UltraCanvasRichTextEdit::AccessSegment> UltraCanvasRichTextEdit::AccessSegments(std::string* joined) const {
    std::vector<AccessSegment> segments;
    std::string text;
    int characters = 0;
    auto add = [&](const RichDocPosition& container, const std::string& content, const char* separator) {
        segments.push_back({container, content, characters});
        text += content;
        characters += UltraCanvasAccessibility::CharacterCount(content);
        if (separator && *separator) {
            text += separator;
            characters += 1;
        }
    };
    const auto& blocks = editor.GetDocument()->blocks;
    for (size_t b = 0; b < blocks.size(); b++) {
        const RichDocBlock& block = blocks[b];
        const bool last = b + 1 == blocks.size();
        if (block.type == RichBlockType::Table) {
            for (size_t r = 0; r < block.tableRows.size(); r++) {
                const auto& cells = block.tableRows[r].cells;
                for (size_t c = 0; c < cells.size(); c++) {
                    const bool rowEnd = c + 1 == cells.size();
                    const bool tableEnd = rowEnd && r + 1 == block.tableRows.size();
                    add(RichDocPosition(static_cast<int>(b), static_cast<int>(r), static_cast<int>(c), 0),
                        UCRichDocumentEditor::RunsText(cells[c].runs), tableEnd ? (last ? "" : "\n") : rowEnd ? "\n" : "\t");
                }
            }
            continue;
        }
        add(RichDocPosition(static_cast<int>(b), 0), editor.BlockText(static_cast<int>(b)), last ? "" : "\n");
    }
    if (joined) *joined = std::move(text);
    return segments;
}

int UltraCanvasRichTextEdit::AccessOffsetOf(const RichDocPosition& position) const {
    for (const AccessSegment& segment : AccessSegments()) {
        if (segment.container.SameContainer(position)) {
            return segment.charStart + UltraCanvasAccessibility::CharacterOffsetOfByte(
                                           segment.text, static_cast<size_t>(std::max(0, position.byteOffset)));
        }
    }
    return 0;
}

RichDocPosition UltraCanvasRichTextEdit::AccessPositionOf(int offset) const {
    const std::vector<AccessSegment> segments = AccessSegments();
    if (segments.empty()) return RichDocPosition(0, 0);
    size_t index = 0;
    for (size_t i = 0; i < segments.size(); i++) {
        if (segments[i].charStart <= offset) index = i;
    }
    const AccessSegment& segment = segments[index];
    RichDocPosition position = segment.container;
    const int within = std::clamp(offset - segment.charStart, 0, UltraCanvasAccessibility::CharacterCount(segment.text));
    position.byteOffset = static_cast<int>(UltraCanvasAccessibility::ByteOffsetOfCharacter(segment.text, within));
    return position;
}

void UltraCanvasRichTextEdit::AnnounceAccessibility(AccessibilityEventType type) {
    if (!UltraCanvasAccessibility::HasListeners()) return;
    AccessibilityEvent event;
    event.type = type;
    event.element = this;
    if (type == AccessibilityEventType::CaretMoved || type == AccessibilityEventType::SelectionChanged) {
        event.offset = AccessOffsetOf(editor.GetCaret());
    }
    UltraCanvasAccessibility::Notify(event);
}

std::string UltraCanvasRichTextEdit::GetAccessibleName() const {
    const auto& document = editor.GetDocument();
    if (document && !document->metadata.title.empty()) return document->metadata.title;
    return GetIdentifier();
}

class UltraCanvasRichTextEdit::AccessibleText : public IAccessibleText {
public:
    explicit AccessibleText(UltraCanvasRichTextEdit& owner) : edit(owner) {}

    std::string GetAccessibleText() const override {
        std::string text;
        edit.AccessSegments(&text);
        return text;
    }
    int GetCharacterCount() const override { return UltraCanvasAccessibility::CharacterCount(GetAccessibleText()); }
    int GetCaretOffset() const override { return edit.AccessOffsetOf(edit.editor.GetCaret()); }
    bool IsReadOnly() const override { return edit.IsReadOnly(); }
    bool SetCaretOffset(int offset) override {
        edit.editor.SetCaret(edit.AccessPositionOf(offset));
        edit.AfterSelectionChange();
        return true;
    }
    bool GetSelection(int& start, int& end) const override {
        if (!edit.editor.HasSelection()) {
            start = end = GetCaretOffset();
            return false;
        }
        const RichDocRange range = edit.editor.GetSelectionRange();
        start = edit.AccessOffsetOf(range.start);
        end = edit.AccessOffsetOf(range.end);
        return true;
    }
    bool SetSelection(int start, int end) override {
        edit.editor.SetSelection(edit.AccessPositionOf(start), edit.AccessPositionOf(end));
        edit.AfterSelectionChange();
        return true;
    }
    Rect2Df GetCharacterBounds(int offset) const override {
        const RichDocPosition from = edit.AccessPositionOf(offset);
        const Rect2Df caret = edit.ToElement(edit.PositionRect(from));
        if (caret.height <= 0.0f) return Rect2Df(0, 0, 0, 0);
        RichDocPosition next = edit.editor.NextCharacter(from);
        float width = 0.0f;
        if (next.SameContainer(from) && next.byteOffset > from.byteOffset) {
            const Rect2Df after = edit.ToElement(edit.PositionRect(next));
            if (std::abs(after.y - caret.y) < 0.5f) width = std::abs(after.x - caret.x);
        }
        const Point2Df origin = edit.GetPositionInWindow();
        return Rect2Df(origin.x + caret.x, origin.y + caret.y, width, caret.height);
    }
    int GetOffsetAtPoint(const Point2Df& windowPoint) const override {
        const Point2Df origin = edit.GetPositionInWindow();
        const Point2Df local(windowPoint.x - origin.x, windowPoint.y - origin.y);
        if (!edit.GetLocalBounds().Contains(local)) return -1;
        return edit.AccessOffsetOf(edit.PositionFromPoint(edit.ToDocument(local)));
    }
    AccessibleTextAttributes GetAttributesAt(int offset, int& runStart, int& runEnd) const override {
        AccessibleTextAttributes attributes;
        const RichDocPosition position = edit.AccessPositionOf(offset);
        runStart = runEnd = offset;
        const auto& blocks = edit.editor.GetDocument()->blocks;
        if (position.blockIndex < 0 || position.blockIndex >= static_cast<int>(blocks.size())) return attributes;
        const RichDocBlock& block = blocks[static_cast<size_t>(position.blockIndex)];
        attributes.headingLevel = block.type == RichBlockType::Heading ? block.headingLevel : 0;
        attributes.listItem = block.type == RichBlockType::ListItem;
        const std::vector<RichTextRun>* runs = &block.runs;
        if (position.InCell()) {
            runs = &block.tableRows[static_cast<size_t>(position.cellRow)].cells[static_cast<size_t>(position.cellColumn)].runs;
        }
        const int containerStart = offset - UltraCanvasAccessibility::CharacterOffsetOfByte(
                                                UCRichDocumentEditor::RunsText(*runs), static_cast<size_t>(position.byteOffset));
        std::string text = UCRichDocumentEditor::RunsText(*runs);
        int byte = 0;
        for (const RichTextRun& run : *runs) {
            const int start = byte + (run.lineBreakBefore ? 1 : 0);
            const int end = start + static_cast<int>(run.text.size());
            byte = end;
            if (position.byteOffset < start || (position.byteOffset >= end && &run != &runs->back())) continue;
            attributes.bold = run.bold;
            attributes.italic = run.italic;
            attributes.underline = run.underline;
            attributes.strikethrough = run.strikethrough;
            attributes.superscript = run.superscript;
            attributes.subscript = run.subscript;
            attributes.fontFamily = run.fontFamily;
            attributes.fontSizePt = run.fontSizePt;
            attributes.color = run.color;
            attributes.backgroundColor = run.highlightColor;
            attributes.link = run.linkTarget;
            attributes.inserted = run.change == RichTextRun::Change::Inserted;
            attributes.deleted = run.change == RichTextRun::Change::Deleted;
            attributes.commented = !run.commentIds.empty();
            runStart = containerStart + UltraCanvasAccessibility::CharacterOffsetOfByte(text, static_cast<size_t>(start));
            runEnd = containerStart + UltraCanvasAccessibility::CharacterOffsetOfByte(text, static_cast<size_t>(end));
            break;
        }
        return attributes;
    }
    std::string GetTextAtOffset(int offset, AccessibleTextBoundary boundary, int& start, int& end) const override {
        if (boundary != AccessibleTextBoundary::Line) return IAccessibleText::GetTextAtOffset(offset, boundary, start, end);
        // A line as laid out: from its first character to the first of the
        // next, found by walking the positions of the same height.
        const std::string text = GetAccessibleText();
        const int count = UltraCanvasAccessibility::CharacterCount(text);
        offset = std::clamp(offset, 0, std::max(0, count - 1));
        const float y = GetCharacterBounds(offset).y;
        start = offset;
        while (start > 0 && std::abs(GetCharacterBounds(start - 1).y - y) < 0.5f) start--;
        end = offset;
        while (end < count && std::abs(GetCharacterBounds(end).y - y) < 0.5f) end++;
        if (end == offset) end = offset + 1;
        const size_t from = UltraCanvasAccessibility::ByteOffsetOfCharacter(text, start);
        const size_t to = UltraCanvasAccessibility::ByteOffsetOfCharacter(text, end);
        return text.substr(from, to - from);
    }

private:
    UltraCanvasRichTextEdit& edit;
};

IAccessibleText* UltraCanvasRichTextEdit::GetAccessibleTextInterface() {
    if (!accessibleText) accessibleText = std::make_shared<AccessibleText>(*this);
    return accessibleText.get();
}

bool UltraCanvasRichTextEdit::HandleComposition(const UCEvent& event) {
    const bool starting = preeditText.empty() && !event.text.empty();
    // Composing over a selection replaces it, as typing would.
    if (starting && editor.HasSelection()) {
        editor.DeleteSelection();
        AfterEdit();
    }
    preeditText = event.text;
    preeditCursor = std::clamp(event.compositionCursor < 0 ? static_cast<int>(preeditText.size()) : event.compositionCursor,
                               0, static_cast<int>(preeditText.size()));
    InvalidateBlock(editor.GetCaret().blockIndex);
    caretMoved = true;
    RequestRedraw();
    return true;
}

Rect2Df UltraCanvasRichTextEdit::PositionRect(const RichDocPosition& position) const {
    if (position.blockIndex < 0 || position.blockIndex >= static_cast<int>(blockLayouts.size())) {
        return Rect2Df(0, 0, 0, 0);
    }
    const BlockLayout& bl = blockLayouts[static_cast<size_t>(position.blockIndex)];
    float x = BlockLeft(bl) + bl.textLeft;
    float y = visibleArea.y + bl.bounds.y - scrollOffset;

    // Inside a table the caret belongs to a cell's layout, positioned at that
    // cell's origin rather than the table's.
    if (const BlockLayout* cell = CellLayoutFor(position)) {
        // Where the cell's text starts, as it is drawn (padding, vertical
        // alignment).
        const float cellX = BlockLeft(bl) + cell->bounds.x + cell->textLeft;
        const float cellTop = cell->bounds.y + cell->textTop;          // in the table's layout
        if (!cell->layout) {
            return Rect2Df(cellX, visibleArea.y + BlockToContentY(bl, cell->bounds.y) - scrollOffset,
                           2.0f, cell->bounds.height);
        }
        int cellLength = static_cast<int>(cell->layout->GetText().size());
        int cellOffset = std::max(0, std::min(position.byteOffset, cellLength));
        const Rect2Df cursor = cell->layout->GetCursorRect(cellOffset);
        float cellHeight = cursor.height > 0 ? cursor.height : static_cast<float>(style.baseFont.fontSize) * 1.3f;
        return Rect2Df(cellX + cursor.x, visibleArea.y + BlockToContentY(bl, cellTop + cursor.y) - scrollOffset,
                       2.0f, cellHeight);
    }

    if (!bl.layout) {
        // Structural block: a full-height bar at its left edge.
        return Rect2Df(x, y, 2.0f, bl.bounds.height);
    }
    int length = static_cast<int>(bl.layout->GetText().size());
    int offset = std::max(0, std::min(position.byteOffset, length));
    // Where the layout puts the cursor, to the fraction of a pixel: lines
    // 18.625 px apart must not show their caret at 18, 37, 55.
    const Rect2Df cursor = bl.layout->GetCursorRect(offset);
    float height = cursor.height > 0 ? cursor.height : static_cast<float>(style.baseFont.fontSize) * 1.3f;
    (void)y;
    return Rect2Df(x + cursor.x, visibleArea.y + BlockToContentY(bl, cursor.y) - scrollOffset, 2.0f, height);
}

// The laid-out cell a position addresses, or null when it addresses a block's
// own runs (or the table's layout has not been built yet).
const UltraCanvasRichTextEdit::BlockLayout* UltraCanvasRichTextEdit::CellLayoutFor(
        const RichDocPosition& pos) const {
    if (!pos.InCell()) return nullptr;
    if (pos.blockIndex < 0 || pos.blockIndex >= static_cast<int>(blockLayouts.size())) return nullptr;
    const BlockLayout& bl = blockLayouts[static_cast<size_t>(pos.blockIndex)];
    for (size_t i = 0; i < bl.cells.size(); i++) {
        if (bl.cellRows[i] == pos.cellRow && bl.cellColumns[i] == pos.cellColumn) {
            return bl.cells[i].get();
        }
    }
    return nullptr;
}

RichDocPosition UltraCanvasRichTextEdit::PositionFromPoint(const Point2Df& localPoint) const {
    if (blockLayouts.empty()) return RichDocPosition(0, 0);

    float contentY = localPoint.y - visibleArea.y + scrollOffset;
    float contentX = localPoint.x - ColumnLeft();

    int blockIndex = static_cast<int>(blockLayouts.size()) - 1;
    if (hasColumns) {
        // Blocks side by side in columns: the nearest one, across and down.
        float best = -1.0f;
        for (int i = 0; i < static_cast<int>(blockLayouts.size()); i++) {
            const BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
            const float width = bl.builtWidth > 0.0f ? bl.builtWidth : columnWidth;
            const float dx = std::max(0.0f, std::max(bl.columnX - contentX, contentX - (bl.columnX + width)));
            const float dy = std::max(0.0f, std::max(bl.bounds.y - contentY, contentY - BlockVisualBottom(bl)));
            const float distance = dx * dx * 4.0f + dy * dy;
            if (best < 0.0f || distance < best) {
                best = distance;
                blockIndex = i;
            }
        }
    } else {
        for (int i = 0; i < static_cast<int>(blockLayouts.size()); i++) {
            const BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
            // The gap below a block belongs half to it, half to the next one.
            const float bottom = BlockVisualBottom(bl);
            const float nextTop = i + 1 < static_cast<int>(blockLayouts.size())
                    ? blockLayouts[static_cast<size_t>(i + 1)].bounds.y : bottom;
            if (contentY < (bottom + nextTop) * 0.5f || contentY < bottom) {
                blockIndex = i;
                break;
            }
        }
    }
    const BlockLayout& bl = blockLayouts[static_cast<size_t>(blockIndex)];
    contentX -= bl.columnX;

    // A table has no layout of its own; the click lands in one of its cells.
    // The nearest cell wins, so a click in the padding between cells still puts
    // the caret somewhere sensible rather than nowhere.
    // In the block's own layout coordinates (through its page pieces).
    const float layoutContentY = ContentToBlockY(bl, contentY);
    if (!bl.cells.empty()) {
        const float cellY = layoutContentY;
        size_t best = 0;
        float bestDistance = -1.0f;
        for (size_t i = 0; i < bl.cells.size(); i++) {
            const Rect2Df& cb = bl.cells[i]->bounds;
            const float dx = std::max(0.0f, std::max(cb.x - contentX, contentX - (cb.x + cb.width)));
            const float dy = std::max(0.0f, std::max(cb.y - cellY, cellY - (cb.y + cb.height)));
            const float distance = dx * dx + dy * dy;
            if (bestDistance < 0.0f || distance < bestDistance) {
                bestDistance = distance;
                best = i;
            }
        }
        const BlockLayout& cell = *bl.cells[best];
        RichDocPosition out(blockIndex, bl.cellRows[best], bl.cellColumns[best], 0);
        if (cell.layout) {
            int layoutX = static_cast<int>(contentX - cell.bounds.x - cell.textLeft);
            int layoutY = static_cast<int>(cellY - cell.bounds.y - cell.textTop);
            UCLayoutHitResult hit = cell.layout->XYToIndex(std::max(0, layoutX), std::max(0, layoutY));
            std::string text = cell.layout->GetText();
            int offset = hit.index;
            if (hit.trailing > 0) offset = UCRichDocumentEditor::NextCharOffset(text, offset);
            out.byteOffset = std::max(0, std::min(offset, static_cast<int>(text.size())));
        }
        return out;
    }

    if (!bl.layout) return RichDocPosition(blockIndex, 0);

    int layoutX = static_cast<int>(contentX - bl.textLeft);
    int layoutY = static_cast<int>(layoutContentY);
    UCLayoutHitResult hit = bl.layout->XYToIndex(std::max(0, layoutX), std::max(0, layoutY));

    std::string text = bl.layout->GetText();
    int offset = hit.index;
    if (hit.trailing > 0) offset = UCRichDocumentEditor::NextCharOffset(text, offset);
    offset = std::max(0, std::min(offset, static_cast<int>(text.size())));
    return RichDocPosition(blockIndex, offset);
}

const RichTextHitRect* UltraCanvasRichTextEdit::LinkAtPoint(const Point2Df& localPoint) const {
    float contentY = localPoint.y - visibleArea.y + scrollOffset;
    float contentX = localPoint.x - ColumnLeft();
    for (const BlockLayout& bl : blockLayouts) {
        if (contentY < bl.bounds.y || contentY > BlockVisualBottom(bl)) continue;
        for (const RichTextHitRect& hit : bl.hitRects) {
            Rect2Df box(bl.columnX + bl.textLeft + hit.bounds.x, BlockToContentY(bl, hit.bounds.y),
                        hit.bounds.width, hit.bounds.height);
            if (contentX >= box.x && contentX <= box.x + box.width
                && contentY >= box.y && contentY <= box.y + box.height) {
                return &hit;
            }
        }
    }
    return nullptr;
}

float UltraCanvasRichTextEdit::CaretLayoutX() const {
    RichDocPosition position = editor.GetCaret();
    if (position.blockIndex < 0 || position.blockIndex >= static_cast<int>(blockLayouts.size())) {
        return 0.0f;
    }
    const BlockLayout& bl = blockLayouts[static_cast<size_t>(position.blockIndex)];
    if (!bl.layout) return 0.0f;
    int length = static_cast<int>(bl.layout->GetText().size());
    int offset = std::max(0, std::min(position.byteOffset, length));
    return static_cast<float>(bl.layout->GetCursorPos(offset).strongPos.x);
}

RichDocPosition UltraCanvasRichTextEdit::VerticalStep(const RichDocPosition& pos,
                                                       int direction) const {
    // Walk by visual line: within a wrapped block first, then into the
    // neighbouring block, keeping the goal x so the caret tracks a column.
    if (pos.blockIndex < 0 || pos.blockIndex >= static_cast<int>(blockLayouts.size())) return pos;
    const BlockLayout& bl = blockLayouts[static_cast<size_t>(pos.blockIndex)];

    float wantX = goalColumnX;
    if (bl.layout && wantX < 0) {
        wantX = static_cast<float>(bl.layout->GetCursorPos(pos.byteOffset).strongPos.x);
    }
    if (wantX < 0) wantX = 0;

    if (bl.layout) {
        Rect2Di here = bl.layout->GetCursorPos(pos.byteOffset).strongPos;
        int targetY = here.y + direction * std::max(1, here.height);
        if (targetY >= 0 && targetY < static_cast<int>(bl.layout->GetLayoutHeight())) {
            UCLayoutHitResult hit = bl.layout->XYToIndex(static_cast<int>(wantX), targetY);
            std::string text = bl.layout->GetText();
            int offset = hit.index;
            if (hit.trailing > 0) offset = UCRichDocumentEditor::NextCharOffset(text, offset);
            return RichDocPosition(pos.blockIndex, std::min(offset, static_cast<int>(text.size())));
        }
    }

    int nextBlock = pos.blockIndex + direction;
    if (nextBlock < 0 || nextBlock >= static_cast<int>(blockLayouts.size())) {
        return direction < 0 ? RichDocPosition(pos.blockIndex, 0)
                             : RichDocPosition(pos.blockIndex, editor.BlockTextLength(pos.blockIndex));
    }
    const BlockLayout& target = blockLayouts[static_cast<size_t>(nextBlock)];
    if (!target.layout) return RichDocPosition(nextBlock, 0);

    int lineY = (direction > 0) ? 0
                                : std::max(0, static_cast<int>(target.layout->GetLayoutHeight()) - 1);
    UCLayoutHitResult hit = target.layout->XYToIndex(static_cast<int>(wantX), lineY);
    std::string text = target.layout->GetText();
    int offset = hit.index;
    if (hit.trailing > 0) offset = UCRichDocumentEditor::NextCharOffset(text, offset);
    return RichDocPosition(nextBlock, std::min(offset, static_cast<int>(text.size())));
}

// ===== SCROLLING =====

void UltraCanvasRichTextEdit::SetScrollOffset(float offset) {
    float maxScroll = std::max(0.0f, contentHeight - visibleArea.height);
    float clamped = std::max(0.0f, std::min(offset, maxScroll));
    if (std::abs(clamped - scrollOffset) < 0.01f) return;
    scrollOffset = clamped;
    layoutsDirty = true;      // new blocks may scroll into view
    RequestRedraw();
}

void UltraCanvasRichTextEdit::ScrollToTop() {
    SetScrollOffset(0.0f);
}

void UltraCanvasRichTextEdit::ScrollToCaret() {
    const bool toTop = caretToTop;
    caretToTop = false;
    ScrollToPosition(editor.GetCaret(), toTop);
}

void UltraCanvasRichTextEdit::ScrollToPosition(const RichDocPosition& caret, bool toTop) {
    int blockIndex = caret.blockIndex;
    if (blockIndex < 0 || blockIndex >= static_cast<int>(blockLayouts.size())) return;
    const BlockLayout& bl = blockLayouts[static_cast<size_t>(blockIndex)];

    float top = bl.bounds.y;
    float bottom = BlockVisualBottom(bl);
    if (const BlockLayout* cell = CellLayoutFor(caret)) {
        // Scroll to the line inside the cell, not to the whole table — a tall
        // table would otherwise jump the view to its top on every keystroke.
        top = BlockToContentY(bl, cell->bounds.y);
        bottom = top + cell->bounds.height;
        if (cell->layout) {
            const Rect2Df cursor = cell->layout->GetCursorRect(caret.byteOffset);
            top = BlockToContentY(bl, cell->bounds.y + cell->textTop + cursor.y);
            bottom = top + std::max(cursor.height, 4.0f);
        }
    } else if (bl.layout) {
        const Rect2Df cursor = bl.layout->GetCursorRect(caret.byteOffset);
        top = BlockToContentY(bl, cursor.y);
        bottom = top + std::max(cursor.height, 4.0f);
    }
    if (toTop && (top < scrollOffset || bottom > scrollOffset + visibleArea.height)) {
        SetScrollOffset(std::max(0.0f, top - 24.0f));       // a little of what is above it shows
    } else if (top < scrollOffset) {
        SetScrollOffset(top);
    } else if (bottom > scrollOffset + visibleArea.height) {
        SetScrollOffset(bottom - visibleArea.height);
    }
    // Sideways too, when the page is wider than the view.
    if (MaxHorizontalScroll() > 0.0f) {
        // While composing, the caret is in the composition.
        const Rect2Df at = caret == editor.GetCaret() ? CaretRect() : PositionRect(caret);
        const float margin = 16.0f;
        if (at.x < visibleArea.x + margin) {
            SetHorizontalScrollOffset(hScrollOffset - (visibleArea.x + margin - at.x));
        } else if (at.x > visibleArea.x + visibleArea.width - margin) {
            SetHorizontalScrollOffset(hScrollOffset + (at.x - (visibleArea.x + visibleArea.width - margin)));
        }
    }
}

// ===== EDIT PLUMBING =====

// ===== SEARCH =====

void UltraCanvasRichTextEdit::SelectMatch(const RichDocRange& match) {
    editor.SetSelection(match.start, match.end);
    // A match is a caret move by any other means, so a typing run ends here:
    // typing over a found word must undo separately from what came before.
    editor.BreakUndoCoalescing();
    AfterSelectionChange();
    if (onSelectionChanged) onSelectionChanged();
}

bool UltraCanvasRichTextEdit::FindNext(const std::string& needle) {
    // From the end of the selection, so pressing Find again moves on rather
    // than finding the match the user is already looking at.
    const RichDocPosition from = editor.HasSelection()
        ? editor.GetSelectionRange().end : editor.GetCaret();
    RichDocRange match;
    if (!editor.Find(needle, from, /*backwards*/ false, findOptions, match)) return false;
    SelectMatch(match);
    return true;
}

bool UltraCanvasRichTextEdit::FindPrevious(const std::string& needle) {
    const RichDocPosition from = editor.HasSelection()
        ? editor.GetSelectionRange().start : editor.GetCaret();
    RichDocRange match;
    if (!editor.Find(needle, from, /*backwards*/ true, findOptions, match)) return false;
    SelectMatch(match);
    return true;
}

bool UltraCanvasRichTextEdit::ReplaceCurrent(const std::string& needle,
                                             const std::string& replacement) {
    if (readOnly || needle.empty()) return false;

    // Only replace what the user can see is selected. Pressing Replace before
    // Find should find, not overwrite whatever happens to be selected.
    if (editor.HasSelection()) {
        const RichDocRange selection = editor.GetSelectionRange();
        const std::string selected = editor.RangeToPlainText(selection);
        bool isMatch = selected.size() == needle.size();
        if (isMatch && findOptions.caseSensitive) {
            isMatch = selected == needle;
        } else if (isMatch) {
            for (size_t i = 0; i < needle.size() && isMatch; i++) {
                isMatch = std::tolower(static_cast<unsigned char>(selected[i]))
                       == std::tolower(static_cast<unsigned char>(needle[i]));
            }
        }
        if (isMatch) {
            editor.ReplaceRange(selection, replacement);
            AfterEdit();
            QueueSpellCheck();
            if (onDocumentChanged) onDocumentChanged();
        }
    }
    return FindNext(needle);
}

int UltraCanvasRichTextEdit::ReplaceAll(const std::string& needle,
                                        const std::string& replacement) {
    if (readOnly) return 0;
    const int count = editor.ReplaceAll(needle, replacement, findOptions);
    if (count > 0) {
        AfterEdit();
        QueueSpellCheck();
        if (onDocumentChanged) onDocumentChanged();
    }
    return count;
}

int UltraCanvasRichTextEdit::CountMatches(const std::string& needle) const {
    return static_cast<int>(editor.FindAll(needle, findOptions).size());
}

// ===== SPELL CHECKING =====

// One string for the whole document, blocks joined by '\n' — so the checker
// runs one job rather than one per block, and sees sentence context across a
// block the way it would across a line.
std::string UltraCanvasRichTextEdit::BuildSpellText(std::vector<int>& outBlockStarts) const {
    std::string text;
    outBlockStarts.assign(static_cast<size_t>(editor.GetBlockCount()), 0);
    for (int i = 0; i < editor.GetBlockCount(); i++) {
        if (i) text += '\n';
        // Recorded for every block, text or not, so the index of a block is
        // always usable as an index into this table.
        outBlockStarts[static_cast<size_t>(i)] = static_cast<int>(text.size());
        text += SpellBlockText(i);
    }
    return text;
}

// Text deleted with changes tracked is still in its block, struck out, and
// would be checked as one word with its replacement right beside it. It is
// blanked rather than left out, so an offset into this is one into the block.
std::string UltraCanvasRichTextEdit::SpellBlockText(int blockIndex) const {
    std::string text = editor.BlockText(blockIndex);
    if (text.empty()) return text;
    size_t at = 0;
    for (const RichTextRun& run : editor.GetBlock(blockIndex).runs) {
        if (run.lineBreakBefore) at++;
        const size_t length = run.text.size();
        if (run.IsDeleted() && at + length <= text.size()) text.replace(at, length, length, ' ');
        at += length;
    }
    return text;
}

RichDocPosition UltraCanvasRichTextEdit::SpellBytePosition(size_t byteOffset) const {
    return SpellBytePosition(spellBlockStarts, byteOffset);
}

RichDocPosition UltraCanvasRichTextEdit::SpellBytePosition(const std::vector<int>& blockStarts,
                                                           size_t byteOffset) const {
    if (blockStarts.empty()) return {0, 0};
    // The last block whose start is at or before byteOffset owns it.
    int block = 0;
    for (int i = 0; i < static_cast<int>(blockStarts.size()); i++) {
        if (static_cast<size_t>(blockStarts[static_cast<size_t>(i)]) > byteOffset) break;
        block = i;
    }
    const int within = static_cast<int>(byteOffset)
                     - blockStarts[static_cast<size_t>(block)];
    return editor.ClampPosition(RichDocPosition(block, within));
}

size_t UltraCanvasRichTextEdit::SpellCaretByte(const std::vector<int>& blockStarts) const {
    const RichDocPosition caret = editor.GetCaret();
    if (caret.InCell() || caret.blockIndex < 0 || caret.blockIndex >= static_cast<int>(blockStarts.size())) {
        return std::string::npos;
    }
    return static_cast<size_t>(blockStarts[static_cast<size_t>(caret.blockIndex)] + caret.byteOffset);
}

void UltraCanvasRichTextEdit::SetSpellCheckEnabled(bool enabled) {
    if (spellCheckEnabled == enabled) return;
    spellCheckEnabled = enabled;

    if (spellContextId == 0) spellContextId = reinterpret_cast<uint64_t>(this);

    if (enabled) {
        RegisterSpellResultNotifier();
        QueueSpellCheck();
    } else {
        UltraCanvasSpellChecker::Instance().CancelContext(spellContextId);
        spellErrors.clear();
        RequestRedraw();
    }
}

void UltraCanvasRichTextEdit::SetSpellCheckOptions(const SpellCheckOptions& options) {
    spellOptions = options;
    QueueSpellCheck();
}

void UltraCanvasRichTextEdit::RunSpellCheck() {
    QueueSpellCheck();
}

void UltraCanvasRichTextEdit::RequestSpellCheck(bool enabled) {
    if (enabled && !UltraCanvasSpellChecker::Instance().MakeReady()) {
        ShowSpellCheckUnavailable(GetWindow());
        return;
    }
    SetSpellCheckEnabled(enabled);
    if (onSpellCheckChange) onSpellCheckChange(enabled);
}

// Results are drained while rendering, so a check that finishes after an edit's
// repaint would sit undelivered until something else redrew. This asks for that
// frame. The notifier runs on the worker thread and can outlive this element,
// so it marshals to the UI thread and both hops test the liveness flag the
// destructor clears — the same pattern UltraCanvasTextArea uses.
void UltraCanvasRichTextEdit::RegisterSpellResultNotifier() {
    if (spellContextId == 0) spellContextId = reinterpret_cast<uint64_t>(this);

    std::shared_ptr<std::atomic<bool>> alive = spellAlive;
    UltraCanvasRichTextEdit* self = this;

    UltraCanvasSpellChecker::Instance().SetContextNotifier(spellContextId,
        [self, alive]() {
            if (!alive->load()) return;
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app) return;
            app->PostToUIThread([self, alive]() {
                if (!alive->load()) return;   // element destroyed meanwhile
                self->RequestRedraw();
            });
        });
}

void UltraCanvasRichTextEdit::QueueSpellCheck() {
    if (!spellCheckEnabled) return;
    lastSuggestionByte = std::string::npos;   // other text, other words to go through

    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    if (!service.IsEnabled()) return;

    if (spellContextId == 0) spellContextId = reinterpret_cast<uint64_t>(this);

    std::vector<int> starts;
    std::string text = BuildSpellText(starts);
    RebaseSpellErrors(text, starts);

    // Options that depend on the text — shouldSkipRange above all — have to be
    // rebuilt from the text this check will actually run on, so the host gets a
    // copy to fill in rather than the stored options being mutated.
    SpellCheckOptions options = spellOptions;
    if (onPrepareSpellCheck) onPrepareSpellCheck(options, text);

    // Queuing replaces any job still pending for this element, so holding a key
    // down builds no backlog.
    spellGeneration = service.GetDictionaryGeneration();
    spellPendingJobId = service.QueueCheckText(spellContextId, text, options);
}

// The errors on hand describe spellText. Until the next result arrives they
// are painted against the edited document, so they are carried across the edit
// (SpellCheckText::RebaseErrors): the marks after it move with it, the ones it
// touched go. Dropping every mark whose bytes no longer matched, as this used
// to, took all of them after the caret off at each keystroke - the squiggles
// below the line being typed blinked with every letter.
void UltraCanvasRichTextEdit::RebaseSpellErrors(const std::string& current,
                                                const std::vector<int>& starts) {
    if (spellErrors.empty() || spellText == current) return;

    const bool dropped = SpellCheckText::RebaseErrors(spellErrors, spellText, current);
    spellText = current;
    spellBlockStarts = starts;
    if (dropped) RequestRedraw();
}

const SpellError* UltraCanvasRichTextEdit::GetSpellErrorAtPosition(int x, int y) {
    if (!spellCheckEnabled || spellErrors.empty()) return nullptr;

    const RichDocPosition hit = PositionFromPoint(ToDocument(Point2Df(static_cast<float>(x),
                                                                      static_cast<float>(y))));
    if (hit.blockIndex < 0
        || hit.blockIndex >= static_cast<int>(spellBlockStarts.size())) {
        return nullptr;
    }
    const size_t byteOffset =
        static_cast<size_t>(spellBlockStarts[static_cast<size_t>(hit.blockIndex)]
                            + hit.byteOffset);
    return SpellCheckText::FindErrorAtByteOffset(spellErrors, byteOffset);
}

bool UltraCanvasRichTextEdit::ApplySpellSuggestion(const SpellError& error,
                                                   const std::string& replacement) {
    if (readOnly) return false;

    // `error` may point into spellErrors, which the edit below rebuilds, so the
    // span is copied out before anything is replaced.
    const size_t startByte = error.startByte;
    const size_t byteLength = error.byteLength;

    const RichDocPosition start = SpellBytePosition(startByte);
    const RichDocPosition end = SpellBytePosition(startByte + byteLength);
    if (start.blockIndex != end.blockIndex) return false;   // spans a block: not a word

    // The view stays where the word is, and does not go to a caret elsewhere.
    const bool scrollsToCaret = caretMoved;
    if (!editor.CorrectWord(RichDocRange(start, end), replacement)) return false;
    AfterEdit();
    caretMoved = scrollsToCaret;
    return true;
}

// ----- Correcting the word just typed -----

// Words, all of it: no code or formula, no field, nothing struck out.
bool UltraCanvasRichTextEdit::IsProse(int blockIndex, size_t fromByte, size_t toByte) const {
    const RichDocBlock& block = editor.GetBlock(blockIndex);
    if (block.type == RichBlockType::CodeBlock || block.type == RichBlockType::MathBlock) return false;
    size_t at = 0;
    for (const RichTextRun& run : block.runs) {
        const size_t from = at + (run.lineBreakBefore ? 1 : 0);
        at = from + run.text.size();
        if (from >= toByte || at <= fromByte) continue;
        if (run.code || run.math || run.field != RichTextRun::Field::Plain || run.IsDeleted()) return false;
    }
    return true;
}

void UltraCanvasRichTextEdit::RequestAutoCorrection() {
    if (!spellCheckEnabled || !autoCorrectEnabled || readOnly || editor.HasSelection()) return;
    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    if (!service.IsAutoCorrectEnabled()) return;
    const RichDocPosition caret = editor.GetCaret();
    if (caret.InCell() || caret.blockIndex < 0 || caret.blockIndex >= editor.GetBlockCount()) return;

    // The block of the word: the caret's, or the one Enter has just ended.
    // Looked at by itself first - most keys complete no word, and the text of
    // the whole document is not needed to see that.
    const int block = caret.byteOffset > 0 ? caret.blockIndex : caret.blockIndex - 1;
    if (block < 0) return;
    const std::string blockText = SpellBlockText(block) + "\n";
    const size_t completedAt = caret.byteOffset > 0 ? static_cast<size_t>(caret.byteOffset) : blockText.size();
    SpellCheckText::WordSpan word;
    if (!service.FindWordToCorrect(blockText, completedAt, word)) return;

    if (!IsProse(block, word.startByte, word.startByte + word.byteLength)) return;

    if (spellContextId == 0) spellContextId = reinterpret_cast<uint64_t>(this);
    std::vector<int> starts;
    const std::string text = BuildSpellText(starts);
    SpellCheckOptions options = spellOptions;
    if (onPrepareSpellCheck) onPrepareSpellCheck(options, text);

    // The answer comes on the worker thread and may outlive this element: the
    // same two guarded hops as RegisterSpellResultNotifier.
    std::shared_ptr<std::atomic<bool>> alive = spellAlive;
    service.QueueAutoCorrection(spellContextId, text, SpellCaretByte(starts), options,
        [this, alive](const SpellAutoCorrection& correction) {
            if (!alive->load()) return;
            auto* app = UltraCanvasApplication::GetInstance();
            if (!app) return;
            app->PostToUIThread([this, alive, correction]() {
                if (alive->load()) ApplyAutoCorrection(correction);
            });
        });
}

void UltraCanvasRichTextEdit::ApplyAutoCorrection(const SpellAutoCorrection& correction) {
    if (!spellCheckEnabled || !autoCorrectEnabled || readOnly) return;
    if (!UltraCanvasSpellChecker::Instance().IsAutoCorrectEnabled()) return;
    // Typing went on meanwhile; a composition is shown at the caret's place.
    if (editor.HasSelection() || !preeditText.empty()) return;

    std::vector<int> starts;
    const std::string text = BuildSpellText(starts);
    SpellError word = correction.error;
    if (!SpellCheckText::RelocateError(word, correction.text, text)) return;
    // The user has gone back to the word: it is theirs to finish.
    const size_t caret = SpellCaretByte(starts);
    if (caret != std::string::npos && caret >= word.startByte && caret <= word.startByte + word.byteLength) return;

    const RichDocPosition start = SpellBytePosition(starts, word.startByte);
    const RichDocPosition end = SpellBytePosition(starts, word.startByte + word.byteLength);
    if (start.blockIndex != end.blockIndex) return;
    // Two words, where the space between them was in the wrong place: only one
    // of them has been looked at.
    if (!IsProse(start.blockIndex, static_cast<size_t>(start.byteOffset), static_cast<size_t>(end.byteOffset))) return;

    // The apostrophe the document would have got, had it been typed.
    std::string replacement = correction.correction;
    if (editor.IsAutoFormatEnabled() && editor.GetAutoFormatOptions().smartQuotes) {
        for (size_t at = replacement.find('\''); at != std::string::npos; at = replacement.find('\'', at)) {
            replacement.replace(at, 1, "\xE2\x80\x99");
        }
    }
    if (editor.CorrectWord(RichDocRange(start, end), replacement, true)) AfterEdit();
}

// ----- The context menu from the keyboard -----

bool UltraCanvasRichTextEdit::ShowSpellError(const SpellError& error, Rect2Di& outWord) {
    IRenderContext* ctx = GetRenderContext();
    if (!ctx) return false;
    const RichDocPosition start = SpellBytePosition(error.startByte);
    const RichDocPosition end = SpellBytePosition(error.startByte + error.byteLength);
    if (start.blockIndex != end.blockIndex) return false;

    // Blocks far from the view have only an estimated height, so a word there
    // is reached in steps, each with the blocks around the last one laid out.
    if (visibleAreaDirty) RecalculateVisibleArea();
    EnsureLayouts(ctx);
    for (int step = 0; step < 4; step++) {
        const float before = scrollOffset;
        ScrollToPosition(start, false);
        EnsureLayouts(ctx);
        if (std::abs(scrollOffset - before) < 0.01f) break;
    }
    caretMoved = false;   // the view is at the word now, not at the caret

    const std::vector<Rect2Df> bounds = BlockRangeRects(start.blockIndex, start.byteOffset, end.byteOffset);
    if (bounds.empty()) return false;
    const Rect2Df word = ToElement(bounds.front());
    outWord = Rect2Di(static_cast<int>(word.x) + 1, static_cast<int>(word.y),
                      static_cast<int>(word.width), static_cast<int>(word.height));
    return true;
}

bool UltraCanvasRichTextEdit::OpenContextMenuFor(const Rect2Di& subject) {
    UltraCanvasWindowBase* window = GetWindow();
    if (!window) return false;
    // Still on it, for the hit test, and as low as that allows: the menu opens
    // below.
    const Point2Di position(subject.x, subject.y + subject.height - 1);
    const UCEvent click = UltraCanvasMenu::ContextMenuEventAt(*this, position);
    const bool opened = (onContextMenu && onContextMenu(click)) || ShowSpellSuggestionMenu(click);
    if (opened) {
        UltraCanvasMenu::HighlightFirstItemOf(
            *window, Rect2Di(click.pointerWindow.x, click.pointerWindow.y - position.y + subject.y,
                             subject.width, subject.height));
    }
    return opened;
}

bool UltraCanvasRichTextEdit::OpenSpellSuggestions() {
    if (!spellCheckEnabled || readOnly || spellErrors.empty()) return false;
    // In a table cell the caret has no place in the checked text: the table's.
    const RichDocPosition caretPosition = editor.GetCaret();
    size_t caret = SpellCaretByte(spellBlockStarts);
    if (caret == std::string::npos) {
        if (caretPosition.blockIndex < 0 || caretPosition.blockIndex >= static_cast<int>(spellBlockStarts.size())) return false;
        caret = static_cast<size_t>(spellBlockStarts[static_cast<size_t>(caretPosition.blockIndex)]);
    }

    const bool again = lastSuggestionByte != std::string::npos && lastSuggestionCaret == caret;
    const SpellError* found = again ? SpellCheckText::FindPreviousError(spellErrors, lastSuggestionByte)
                                    : SpellCheckText::FindErrorNearCaret(spellErrors, caret);
    Rect2Di word;
    if (!found || !ShowSpellError(*found, word)) return false;
    lastSuggestionByte = found->startByte;
    lastSuggestionCaret = caret;
    RequestRedraw();
    return OpenContextMenuFor(word);
}

bool UltraCanvasRichTextEdit::OpenContextMenuAtCaret() {
    IRenderContext* ctx = GetRenderContext();
    if (!ctx) return false;
    const size_t caret = SpellCaretByte(spellBlockStarts);
    if (spellCheckEnabled && !readOnly && !spellErrors.empty() && caret != std::string::npos) {
        const SpellError* error = SpellCheckText::FindErrorNearCaret(spellErrors, caret);
        Rect2Di word;
        if (error && caret >= error->startByte && caret <= error->startByte + error->byteLength &&
            ShowSpellError(*error, word)) return OpenContextMenuFor(word);
    }
    if (visibleAreaDirty) RecalculateVisibleArea();
    EnsureLayouts(ctx);
    ScrollToCaret();
    EnsureLayouts(ctx);
    const Rect2Df caretRect = ToElement(CaretRect());
    if (caretRect.height <= 0.0f) return false;
    return OpenContextMenuFor(Rect2Di(static_cast<int>(caretRect.x), static_cast<int>(caretRect.y),
                                      static_cast<int>(caretRect.width), static_cast<int>(caretRect.height)));
}

std::vector<MenuItemData> UltraCanvasRichTextEdit::BuildSpellSuggestionItems(const Point2Di& at) {
    if (!spellCheckEnabled) return {};
    const SpellError* hit = GetSpellErrorAtPosition(at.x, at.y);
    if (!hit) return {};
    // The menu outlives this call, and applying a suggestion re-runs the check
    // and rebuilds spellErrors — which `hit` points into. Copy the error so the
    // callbacks below never dereference freed storage.
    const SpellError error = *hit;
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    auto withSelf = [weakSelf](const std::function<void(UltraCanvasRichTextEdit&)>& act) {
        if (auto self = std::static_pointer_cast<UltraCanvasRichTextEdit>(weakSelf.lock())) act(*self);
    };
    return UltraCanvasSpellChecker::BuildCorrectionMenuItems(
        error,
        [withSelf](const SpellError& replaced, const std::string& replacement) {
            withSelf([&](UltraCanvasRichTextEdit& self) { self.ApplySpellSuggestion(replaced, replacement); });
        },
        [withSelf]() { withSelf([](UltraCanvasRichTextEdit& self) { self.RunSpellCheck(); }); });
}

std::vector<MenuItemData> UltraCanvasRichTextEdit::BuildSpellingMenuItems() {
    std::weak_ptr<UltraCanvasUIElement> weakSelf = weak_from_this();
    auto withSelf = [weakSelf](const std::function<void(UltraCanvasRichTextEdit&)>& act) {
        if (auto self = std::static_pointer_cast<UltraCanvasRichTextEdit>(weakSelf.lock())) act(*self);
    };
    SpellingMenuTarget target;
    target.isChecking = spellCheckEnabled;
    target.check = [withSelf](bool on) {
        withSelf([on](UltraCanvasRichTextEdit& self) { self.RequestSpellCheck(on); });
    };
    target.onSettingsChange = [withSelf]() {
        withSelf([](UltraCanvasRichTextEdit& self) {
            self.RunSpellCheck();
            if (self.onSpellCheckChange) self.onSpellCheckChange(self.IsSpellCheckEnabled());
        });
    };
    return UltraCanvasSpellChecker::BuildSpellingMenuItems(target);
}

bool UltraCanvasRichTextEdit::ShowSpellSuggestionMenu(const UCEvent& event) {
    if (!spellCheckEnabled) return false;

    std::vector<MenuItemData> items = BuildSpellSuggestionItems(Point2Di(event.pointer.x, event.pointer.y));
    auto window = GetWindow();
    if (items.empty() || !window) return false;

    spellSuggestionMenu = std::make_shared<UltraCanvasMenu>(
        "RichTextEditSpellSuggestions", 0, 0, 220, 0);
    spellSuggestionMenu->SetMenuType(MenuType::PopupMenu);
    for (MenuItemData& item : items) spellSuggestionMenu->AddItem(std::move(item));

    spellSuggestionMenu->OpenMenu(event.pointerWindow, *window, PopupElementSettings());
    return true;
}

// Element-local rectangles for a byte range of one block — one per visual line
// the range crosses, so a word broken across a wrap still gets a full mark.
std::vector<Rect2Df> UltraCanvasRichTextEdit::BlockRangeRects(int blockIndex,
                                                              int startByte,
                                                              int endByte) const {
    std::vector<Rect2Df> rects;
    if (blockIndex < 0 || blockIndex >= static_cast<int>(blockLayouts.size())) return rects;
    const BlockLayout& bl = blockLayouts[static_cast<size_t>(blockIndex)];
    if (!bl.layout || endByte <= startByte) return rects;

    const float originX = BlockLeft(bl) + bl.textLeft;

    for (const LayoutLineRange& line : bl.layout->GetLineByteRanges()) {
        const int from = std::max(startByte, line.startByte);
        const int to = std::min(endByte, line.startByte + line.lengthBytes);
        if (to <= from) continue;

        const Rect2Di head = bl.layout->IndexToPos(from);
        const Rect2Di tail = bl.layout->IndexToPos(to);
        // A trailing position at a line end reports the next line's origin, so
        // the width is taken from the head's line rather than across the wrap.
        float right = static_cast<float>(tail.x);
        if (tail.y != head.y) right = static_cast<float>(head.x + head.width);
        const float left = static_cast<float>(head.x);
        if (right <= left) continue;

        rects.emplace_back(originX + left,
                           visibleArea.y + BlockToContentY(bl, static_cast<float>(head.y)) - scrollOffset,
                           right - left, static_cast<float>(head.height));
    }
    return rects;
}

void UltraCanvasRichTextEdit::DrawSpellErrorMarks(IRenderContext* ctx) {
    if (!ctx || !spellCheckEnabled) return;

    UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();

    // Another dictionary, a word added or ignored: what was found holds no more.
    if (service.IsEnabled() && service.GetDictionaryGeneration() != spellGeneration) QueueSpellCheck();

    // Drain anything the worker finished since the last frame. The block table
    // is rebuilt with it: the offsets in a fresh result index the text as it is
    // now, which is the text the marks are about to be drawn against.
    SpellCheckResult fresh;
    if (service.TryTakeResult(spellContextId, fresh) && fresh.jobId == spellPendingJobId) {
        // Only the latest job describes the document as it is: an older result,
        // published just before the next keystroke queued its job, indexes text
        // that no longer exists, and the marks on hand were already moved.
        spellErrors = std::move(fresh.errors);
        spellText = BuildSpellText(spellBlockStarts);

        // Switching the language re-checks every element, this one included,
        // so it is not done from inside the render pass.
        if (!fresh.suggestedLanguage.empty() && onSpellLanguageSuggested) {
            if (auto* app = UltraCanvasApplication::GetInstance()) {
                std::shared_ptr<std::atomic<bool>> alive = spellAlive;
                const std::string languageCode = fresh.suggestedLanguage;
                app->PostToUIThread([this, alive, languageCode]() {
                    if (!alive->load()) return;   // element destroyed meanwhile
                    if (onSpellLanguageSuggested) onSpellLanguageSuggested(languageCode);
                });
            }
        }
    }
    if (spellErrors.empty()) return;

    const SpellCheckStyle markStyle = service.GetStyle();
    const float viewTop = scrollOffset;
    const float viewBottom = scrollOffset + visibleArea.height;

    ctx->PushState();
    for (const SpellError& error : spellErrors) {
        const RichDocPosition start = SpellBytePosition(error.startByte);
        const RichDocPosition end = SpellBytePosition(error.startByte + error.byteLength);
        if (start.blockIndex != end.blockIndex) continue;
        if (start.blockIndex >= static_cast<int>(blockLayouts.size())) continue;

        // Blocks outside the viewport have no built layout to measure against.
        const BlockLayout& bl = blockLayouts[static_cast<size_t>(start.blockIndex)];
        if (!bl.valid || BlockVisualBottom(bl) < viewTop) continue;
        if (bl.bounds.y > viewBottom) { if (hasColumns) continue; break; }

        for (const Rect2Df& wordBounds :
             BlockRangeRects(start.blockIndex, start.byteOffset, end.byteOffset)) {
            SpellCheckRendering::DrawSpellErrorMark(ctx, wordBounds, markStyle, error.kind);
        }
    }
    ctx->PopState();
}

void UltraCanvasRichTextEdit::AfterEdit() {
    // Marking the layouts dirty is not enough: the rebuild pass only rebuilds
    // blocks whose cached layout has been invalidated, and an edit that leaves
    // the caret where it was invalidates nothing. Such a block would keep
    // showing its old text - a paragraph centred with a collapsed caret stayed
    // left-aligned until something else moved the caret. So the blocks the
    // editor just changed are invalidated here, by name.
    int firstChanged = -1, lastChanged = -1;
    editor.GetLastChangedBlocks(firstChanged, lastChanged);
    if (firstChanged < 0) {
        for (auto& bl : blockLayouts) bl.valid = false;
    } else {
        for (int i = firstChanged; i <= lastChanged; i++) {
            if (i >= 0 && i < static_cast<int>(blockLayouts.size())) {
                blockLayouts[static_cast<size_t>(i)].valid = false;
            }
        }
    }
    layoutsDirty = true;
    caretMoved = true;
    QueueSpellCheck();
    RequestRedraw();
}

void UltraCanvasRichTextEdit::AfterSelectionChange() {
    layoutsDirty = true;
    caretMoved = true;
    RequestRedraw();
}

// ===== INPUT =====

bool UltraCanvasRichTextEdit::OnEvent(const UCEvent& event) {
    if (IsDisabled() || !IsVisible()) return false;

    switch (event.type) {
        case UCEventType::MouseDown:        return HandleMouseDown(event);
        case UCEventType::MouseUp:          return HandleMouseUp(event);
        case UCEventType::MouseMove:        return HandleMouseMove(event);
        case UCEventType::MouseDoubleClick: return HandleDoubleClick(event);
        case UCEventType::MouseWheel:       return HandleMouseWheel(event);
        case UCEventType::KeyDown:
            if (UltraCanvasMenu::IsContextMenuKey(event) && OpenContextMenuAtCaret()) return true;
            if (readOnly) return false;
            // Typed (committed) text ends any composition.
            if (!preeditText.empty() && !event.text.empty()) {
                preeditText.clear();
                InvalidateBlock(editor.GetCaret().blockIndex);
            }
            return HandleKeyDown(event);
        case UCEventType::TextComposition:  return readOnly ? false : HandleComposition(event);
        case UCEventType::DragEnter:
        case UCEventType::DragOver:
            if (readOnly || !Contains(event.pointer)) return false;
            // Show where a dropped file would go, with the same mark as an
            // internal drag.
            draggingText = true;
            dropPosition = PositionFromPoint(ToDocument(event.pointer));
            RequestRedraw();
            return true;
        case UCEventType::DragLeave:
            if (draggingText && !dragArmed) {
                draggingText = false;
                RequestRedraw();
            }
            return false;
        case UCEventType::Drop:
            return HandleFileDrop(event);
        case UCEventType::FocusGained:
            RequestRedraw();
            return true;
        case UCEventType::FocusLost:
            UltraCanvasCaret::GetInstance().Hide(this);
            FinishColumnDrag(false);
            editor.BreakUndoCoalescing();
            RequestRedraw();
            return true;
        default:
            return false;
    }
}

bool UltraCanvasRichTextEdit::HandleFileDrop(const UCEvent& event) {
    if (!dragArmed) draggingText = false;
    if (readOnly || !Contains(event.pointer) || event.droppedFiles.empty()) {
        RequestRedraw();
        return false;
    }
    const RichDocPosition at = PositionFromPoint(ToDocument(event.pointer));
    if (onFilesDropped && onFilesDropped(event.droppedFiles, at)) {
        RequestRedraw();
        return true;
    }
    // Every picture among them, of any type this build reads; a drop that
    // holds none is not this element's (a document dropped on the window is
    // its host's to open) and leaves the caret where it was.
    bool pictures = false;
    for (const std::string& path : event.droppedFiles) pictures = pictures || IsOfficePictureFile(path);
    if (!pictures) {
        RequestRedraw();
        return false;
    }
    bool inserted = false;
    editor.SetCaret(at, false);
    for (const std::string& path : event.droppedFiles) {
        if (!IsOfficePictureFile(path)) continue;
        inserted = InsertInlineImageFromFile(path) || inserted;
    }
    if (!inserted) AfterSelectionChange();
    return inserted;
}

bool UltraCanvasRichTextEdit::HandleMouseDown(const UCEvent& event) {
    if (!Contains(event.pointer)) return false;

    // The font notice is not text: a link opens, the x hides it.
    if (FontNoticeContains(event.pointer)) {
        PressFontNotice(event.pointer);
        return true;
    }

    // The comment pane: a click on a comment selects its text; the pane
    // itself is not text.
    if (commentPaneShown && static_cast<float>(event.pointer.x) >= CommentPaneLeft()
        && static_cast<float>(event.pointer.x) < CommentPaneLeft() + style.commentPaneWidth) {
        const int index = CommentBoxAt(event.pointer);
        RichDocRange range;
        if (index >= 0 && !furnitureEdit && editor.CommentRange(index, range)) {
            editor.SetSelection(range.start, range.end);
            AfterSelectionChange();
            if (event.type == UCEventType::MouseDoubleClick && onCommentActivated) onCommentActivated(index);
        }
        if (!IsFocused()) SetFocus(true);
        return true;
    }

    // While a header or footer is edited, a click outside it leaves it and
    // lands in the body as any click would.
    // A click on one of its floats (a logo placed from the page, away from
    // its lines) stays in it.
    if (furnitureEdit && !blockLayouts.empty()) {
        const float contentY = ToDocument(event.pointer).y - visibleArea.y + scrollOffset;
        float top = blockLayouts.front().bounds.y - 8.0f;
        float bottom = blockLayouts.back().bounds.y + blockLayouts.back().bounds.height + 8.0f;
        if (const PlacedFloat* frame = EditedFramePlacement()) {
            // A frame's words: a click outside the frame leaves them.
            const float contentX = ToDocument(event.pointer).x - ColumnLeft();
            const bool inside = contentX >= frame->rect.x && contentX <= frame->rect.x + frame->rect.width;
            top = frame->rect.y;
            bottom = std::max(frame->rect.y + frame->rect.height, blockLayouts.back().bounds.y + blockLayouts.back().bounds.height);
            if (!inside) top = bottom + 1.0f;     // anywhere across from it is outside
        }
        RichDocPosition object;
        Rect2Df objectRect;
        const bool onFloat = ImageAtPoint(ToDocument(event.pointer), object, objectRect) && PlacedFloatAt(object);
        bool onHandle = false;
        if (HasSelectedImage() && ImageRectFor(selectedImage, objectRect)) {
            onHandle = ImageHandleAt(objectRect, ToDocument(event.pointer)) >= 0;
        }
        if ((contentY < top || contentY > bottom) && !onFloat && !onHandle) FinishHeaderFooterEditing();
    }

    if (event.button == UCMouseButton::Right) {
        if (!IsFocused()) SetFocus(true);
        // A click inside the selection keeps it, so a host menu's Cut and Copy
        // still act on what is highlighted; a click outside moves the caret so
        // that Paste lands where the user clicked. The hit test runs before
        // either, while the layouts still describe what was on screen.
        const RichDocPosition hit = PositionFromPoint(ToDocument(event.pointer));
        // A right-click on a picture selects it, so a host menu can offer
        // what applies to a picture (alt text, size).
        {
            RichDocPosition image;
            Rect2Df rect;
            if (ImageAtPoint(ToDocument(event.pointer), image, rect) && !(HasSelectedImage() && selectedImage == image)) {
                SelectImage(image);
            }
        }
        const bool insideSelection =
            editor.HasSelection() && editor.GetSelectionRange().Contains(hit);

        // The host gets first refusal, which is how it puts the spell
        // suggestions inside its own context menu rather than a competing one.
        const bool handled = (onContextMenu && onContextMenu(event))
                          || ShowSpellSuggestionMenu(event);
        if (handled) {
            if (!insideSelection) {
                editor.SetCaret(hit, false);
                AfterSelectionChange();
            }
            return true;
        }
        // No menu of its own: the right press goes on to the elements around
        // the editor, so the menu of the pane or card it sits in can open -
        // as a button without a context menu lets it. Taking the focus and
        // selecting a picture above are what that menu then acts on.
        return false;
    }

    if (hThumbRect.width > 0 && hThumbRect.Contains(event.pointer)) {
        draggingHThumb = true;
        hThumbGrabOffset = static_cast<float>(event.pointer.x) - hThumbRect.x;
        UltraCanvasApplication::GetInstance()->CaptureMouse(this);
        return true;
    }
    if (thumbRect.width > 0 && thumbRect.Contains(event.pointer)) {
        draggingThumb = true;
        thumbGrabOffset = static_cast<float>(event.pointerGlobal.y) - GetYInWindow() - thumbRect.y;
        UltraCanvasApplication::GetInstance()->CaptureMouse(this);
        return true;
    }
    if (!IsFocused()) SetFocus(true);

    if (!readOnly && HasSelectedImage()) {
        Rect2Df rect;
        if (ImageRectFor(selectedImage, rect)) {
            int handle = ImageHandleAt(rect, ToDocument(event.pointer));
            // A press inside a selected float (off its handles) drags it.
            if (handle < 0 && PlacedFloatAt(selectedImage) && rect.Contains(ToDocument(event.pointer))) {
                handle = kMoveHandle;
            }
            if (handle >= 0) {
                resizeHandle = handle;
                resizeStartRect = rect;
                resizeStartPoint = ToDocument(event.pointer);
                resizePreview = rect;
                UltraCanvasApplication::GetInstance()->CaptureMouse(this);
                return true;
            }
        }
    }
    {
        RichDocPosition image;
        Rect2Df rect;
        if (!event.shift && ImageAtPoint(ToDocument(event.pointer), image, rect)) {
            SelectImage(image);
            return true;
        }
    }

    // A line between two columns of a table: pressed, it is dragged.
    if (!readOnly && !event.shift) {
        ColumnDrag drag;
        if (GetColumnLineAt(ToDocument(event.pointer), drag.blockIndex, drag.line)) {
            const BlockLayout& bl = blockLayouts[static_cast<size_t>(drag.blockIndex)];
            for (size_t c = 0; c + 1 < bl.columnEdges.size(); ++c)
                drag.startWidths.push_back(bl.columnEdges[c + 1] - bl.columnEdges[c]);
            drag.widths = drag.startWidths;
            drag.startX = ToDocument(event.pointer).x;
            drag.room = bl.tableRoom;
            columnDrag = std::move(drag);
            SetMouseCursor(UCMouseCursor::SizeWE);
            UltraCanvasApplication::GetInstance()->CaptureMouse(this);
            return true;
        }
    }

    if (!readOnly) {
        const int box = CheckboxAtPoint(ToDocument(event.pointer));
        if (box >= 0 && editor.ToggleChecked(box)) {
            AfterEdit();
            return true;
        }
    }

    if (const RichTextHitRect* link = LinkAtPoint(ToDocument(event.pointer))) {
        // Ctrl+click follows a link; a plain click places the caret, so a link
        // stays editable text rather than a trap. A link to "#name" inside
        // the document goes to that bookmark unless the host takes it.
        if (event.ctrl && onLinkClicked && onLinkClicked(link->linkTarget)) return true;
        if (event.ctrl && link->linkTarget.size() > 1 && link->linkTarget[0] == '#'
            && GoToBookmark(link->linkTarget.substr(1))) return true;
    }
    if (event.ctrl && !furnitureEdit) {
        const std::string target = BookmarkTargetAt(PositionFromPoint(ToDocument(event.pointer)));
        if (!target.empty() && GoToBookmark(target)) return true;
    }

    RichDocPosition position = PositionFromPoint(ToDocument(event.pointer));
    // A press inside the selection may be the start of dragging it away; it
    // is decided on the first move (or on release, a plain click).
    if (enableDragAndDrop && !readOnly && !event.shift && editor.HasSelection() && !editor.HasCellSelection()
        && editor.GetSelectionRange().start < position && position < editor.GetSelectionRange().end) {
        dragArmed = true;
        draggingText = false;
        dragStartPoint = Point2Df(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));
        dropPosition = position;
        UltraCanvasApplication::GetInstance()->CaptureMouse(this);
        return true;
    }
    editor.SetCaret(position, event.shift);
    goalColumnX = -1.0f;
    selecting = true;
    UltraCanvasApplication::GetInstance()->CaptureMouse(this);
    AfterSelectionChange();
    return true;
}

bool UltraCanvasRichTextEdit::HandleMouseUp(const UCEvent& event) {
    if (columnDrag) {
        MoveColumnLine(ToDocument(event.pointer).x);
        FinishColumnDrag(true);
        return true;
    }
    if (resizeHandle >= 0) {
        const Rect2Df rect = ResizedImageRect(ToDocument(event.pointer));
        const bool moving = resizeHandle == kMoveHandle;
        resizeHandle = -1;
        UltraCanvasApplication::GetInstance()->ReleaseMouse();
        const RichDocPosition image = selectedImage;
        if (moving) {
            // Its new offsets, from the corner it is placed from.
            const PlacedFloat* placed = PlacedFloatAt(image);
            const float dx = rect.x - resizeStartRect.x, dy = rect.y - resizeStartRect.y;
            if (placed && (std::abs(dx) >= 1.0f || std::abs(dy) >= 1.0f)) {
                const float x = placed->rect.x + dx - placed->areaLeft;
                const float y = placed->rect.y + dy - placed->areaTop;
                if (editor.SetFloatOffset(image, x / kPixelsPerPoint, y / kPixelsPerPoint)) {
                    AfterEdit();
                    SelectImage(image);
                }
            }
            RequestRedraw();
            return true;
        }
        if (std::abs(rect.width - resizeStartRect.width) >= 1.0f
            || std::abs(rect.height - resizeStartRect.height) >= 1.0f) {
            if (editor.SetImageSize(image, rect.width / kPixelsPerPoint, rect.height / kPixelsPerPoint)) {
                AfterEdit();
            }
        }
        RequestRedraw();
        return true;
    }
    if (dragArmed) {
        dragArmed = false;
        UltraCanvasApplication::GetInstance()->ReleaseMouse();
        const RichDocPosition here = PositionFromPoint(ToDocument(event.pointer));
        if (draggingText) {
            draggingText = false;
            SetMouseCursor(UCMouseCursor::Text);
            if (editor.MoveRange(editor.GetSelectionRange(), here, /*copy*/ event.ctrl)) {
                AfterEdit();
            } else {
                RequestRedraw();
            }
        } else {
            // Pressed and released without dragging: an ordinary click.
            editor.SetCaret(here, false);
            goalColumnX = -1.0f;
            AfterSelectionChange();
        }
        return true;
    }
    if (draggingThumb || selecting || draggingHThumb) {
        draggingHThumb = false;
        draggingThumb = false;
        selecting = false;
        UltraCanvasApplication::GetInstance()->ReleaseMouse();
        return true;
    }
    return false;
}

bool UltraCanvasRichTextEdit::HandleMouseMove(const UCEvent& event) {
    if (draggingThumb) {
        Rect2Df bounds = TextBounds();
        float thumbHeight = std::max(24.0f, thumbRect.height);
        float travel = std::max(1.0f, bounds.height - thumbHeight);
        float maxScroll = std::max(0.0f, contentHeight - visibleArea.height);
        float thumbY = static_cast<float>(event.pointerGlobal.y) - GetYInWindow()
                     - thumbGrabOffset - bounds.y;
        thumbY = std::max(0.0f, std::min(thumbY, travel));
        SetScrollOffset((thumbY / travel) * maxScroll);
        return true;
    }
    if (draggingHThumb) {
        Rect2Df bounds = TextBounds();
        const float trackWidth = bounds.width - (thumbRect.width > 0 ? style.scrollbarWidth : 0.0f);
        const float travel = std::max(1.0f, trackWidth - hThumbRect.width);
        const float thumbX = std::clamp(static_cast<float>(event.pointer.x) - hThumbGrabOffset - bounds.x, 0.0f, travel);
        SetHorizontalScrollOffset(thumbX / travel * MaxHorizontalScroll());
        return true;
    }
    if (resizeHandle >= 0) {
        resizePreview = ResizedImageRect(ToDocument(event.pointer));
        RequestRedraw();
        return true;
    }
    if (columnDrag) {
        MoveColumnLine(ToDocument(event.pointer).x);
        return true;
    }
    // Over the font notice: a hand on its links and its x, an arrow elsewhere.
    if (!selecting && !dragArmed) {
        const bool overNotice = FontNoticeContains(event.pointer);
        if (overNotice) {
            const Point2Df point(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));
            bool overLink = fontNoticeCloseRect.Contains(point);
            for (const FontNoticePiece& piece : fontNoticePieces)
                if (!piece.url.empty() && piece.rect.Contains(point)) overLink = true;
            SetMouseCursor(overLink ? UCMouseCursor::Hand : UCMouseCursor::Arrow);
            fontNoticeHover = true;
            return true;
        }
        if (fontNoticeHover) {
            fontNoticeHover = false;
            SetMouseCursor(UCMouseCursor::Text);
        }
    }
    // Over a selected picture's handle, the cursor says which way it resizes.
    if (!selecting && HasSelectedImage() && !readOnly) {
        Rect2Df rect;
        int handle = -1;
        bool inside = false;
        if (ImageRectFor(selectedImage, rect)) {
            handle = ImageHandleAt(rect, ToDocument(event.pointer));
            inside = PlacedFloatAt(selectedImage) && rect.Contains(ToDocument(event.pointer));
        }
        static const UCMouseCursor cursors[8] = {
            UCMouseCursor::SizeNWSE, UCMouseCursor::SizeNS, UCMouseCursor::SizeNESW, UCMouseCursor::SizeWE,
            UCMouseCursor::SizeNWSE, UCMouseCursor::SizeNS, UCMouseCursor::SizeNESW, UCMouseCursor::SizeWE};
        SetMouseCursor(handle >= 0 ? cursors[handle] : inside ? UCMouseCursor::SizeAll : UCMouseCursor::Text);
        if (handle >= 0) return true;
    }
    // Over a line between two columns: it can be dragged.
    if (!selecting && !dragArmed && !readOnly) {
        int block = -1, line = 0;
        const bool over = Contains(event.pointer) && GetColumnLineAt(ToDocument(event.pointer), block, line);
        if (over || columnLineHover) SetMouseCursor(over ? UCMouseCursor::SizeWE : UCMouseCursor::Text);
        columnLineHover = over;
        if (over) return true;
    }
    if (dragArmed) {
        const float dx = static_cast<float>(event.pointer.x) - dragStartPoint.x;
        const float dy = static_cast<float>(event.pointer.y) - dragStartPoint.y;
        if (!draggingText && dx * dx + dy * dy >= 16.0f) {
            draggingText = true;
            SetMouseCursor(UCMouseCursor::Hand);
        }
        if (draggingText) {
            // Near the top or bottom edge the view scrolls along.
            const float pointerY = ToDocument(event.pointer).y;
            if (pointerY < visibleArea.y + 8.0f) SetScrollOffset(scrollOffset - 12.0f);
            else if (pointerY > visibleArea.y + visibleArea.height - 8.0f) SetScrollOffset(scrollOffset + 12.0f);
            dropPosition = PositionFromPoint(ToDocument(event.pointer));
            RequestRedraw();
        }
        return true;
    }
    if (selecting) {
        editor.SetCaret(PositionFromPoint(ToDocument(event.pointer)), /*extend*/ true);
        goalColumnX = -1.0f;
        AfterSelectionChange();
        return true;
    }
    return false;
}

bool UltraCanvasRichTextEdit::HandleDoubleClick(const UCEvent& event) {
    if (!Contains(event.pointer)) return false;
    if (FontNoticeContains(event.pointer)) return true;
    if (commentPaneShown && static_cast<float>(event.pointer.x) >= CommentPaneLeft()) {
        const int index = CommentBoxAt(event.pointer);
        if (index >= 0 && onCommentActivated) onCommentActivated(index);
        return true;
    }
    // A double-click on a header or footer (or the margin where one would
    // be) edits it; one on the body while editing one goes back.
    if (!readOnly) {
        const float contentY = ToDocument(event.pointer).y - visibleArea.y + scrollOffset;
        int page = 0;
        bool footer = false;
        const bool inFurniture = FurnitureRegionAt(contentY, page, footer);
        // A note, or a note's reference, opens the note.
        const int noteArea = NoteAreaAt(contentY);
        // A text frame (or a drawing with words) opens its words.
        if (!furnitureEdit) {
            RichDocPosition object;
            Rect2Df rect;
            // A chart has no words: it is selected, and the host opens its data.
            if (ImageAtPoint(ToDocument(event.pointer), object, rect) && editor.GetChart(editor.GetFrameIndexAt(object))) {
                SelectImage(object);
                if (onChartActivated) onChartActivated(editor.GetFrameIndexAt(object));
                return true;
            }
            if (ImageAtPoint(ToDocument(event.pointer), object, rect)) {
                const PlacedFloat* placed = PlacedFloatAt(object);
                if (placed && placed->frameIndex >= 0 && EditFrame(placed->frameIndex)) {
                    editor.SetCaret(PositionFromPoint(ToDocument(event.pointer)), false);
                    AfterSelectionChange();
                    return true;
                }
            }
            // ...and so does a table nested in a cell, or a frame standing
            // in a line.
            const int inLine = InlineFrameAt(ToDocument(event.pointer));
            if (inLine >= 0 && !editor.GetChart(inLine) && EditFrame(inLine)) {
                editor.SetCaret(PositionFromPoint(ToDocument(event.pointer)), false);
                AfterSelectionChange();
                return true;
            }
        }
        if (IsEditingFrame()) {
            editor.SelectWordAt(PositionFromPoint(ToDocument(event.pointer)));
            AfterSelectionChange();
            return true;
        }
        if (!furnitureEdit) {
            const int referenced = noteArea >= 0 ? noteArea : editor.NoteAt(PositionFromPoint(ToDocument(event.pointer)));
            if (referenced >= 0 && EditNote(referenced)) return true;
        }
        if (IsEditingNote()) {
            if (noteArea != furnitureEdit->noteIndex) {
                FinishHeaderFooterEditing();
                return true;
            }
        } else {
            if (!furnitureEdit && inFurniture && (pageView || !pages.empty())) {
                if (BeginFurnitureEditing(page, footer)) return true;
            }
            if (furnitureEdit && !(inFurniture && page == furnitureEdit->pageIndex && footer == furnitureEdit->footer)) {
                FinishHeaderFooterEditing();
                return true;
            }
        }
    }
    {
        // On a column line: the press before it was a drag that went nowhere.
        int block = -1, line = 0;
        if (!readOnly && GetColumnLineAt(ToDocument(event.pointer), block, line)) return true;
    }
    editor.SelectWordAt(PositionFromPoint(ToDocument(event.pointer)));
    AfterSelectionChange();
    return true;
}

// ===== COLUMN LINES =====

bool UltraCanvasRichTextEdit::GetColumnLineAt(const Point2Df& localPoint, int& blockIndex, int& line) const {
    constexpr float kReach = 3.5f;      // either side of the line
    const float contentY = localPoint.y - visibleArea.y + scrollOffset;
    const float contentX = localPoint.x - ColumnLeft();
    for (size_t i = 0; i < blockLayouts.size() && static_cast<int>(i) < editor.GetBlockCount(); i++) {
        const BlockLayout& bl = blockLayouts[i];
        if (!bl.valid || bl.columnEdges.size() < 2 || bl.cells.empty()) continue;
        if (contentY < bl.bounds.y || contentY > BlockVisualBottom(bl)) continue;
        const float x = contentX - bl.columnX, y = ContentToBlockY(bl, contentY);
        if (x < bl.columnEdges.front() - kReach || x > bl.columnEdges.back() + kReach) continue;
        // The side of a cell beside the pointer: a line that stops at a
        // merged cell is not there on the merged cell's rows.
        float edge = 0.0f, nearest = kReach;
        bool found = false;
        for (const auto& cell : bl.cells) {
            const Rect2Df& r = cell->bounds;
            if (y < r.y || y > r.y + r.height) continue;
            for (float at : {r.x, r.x + r.width}) {
                if (std::fabs(x - at) > nearest) continue;
                nearest = std::fabs(x - at);
                edge = at;
                found = true;
            }
        }
        if (!found) continue;
        const int columns = static_cast<int>(bl.columnEdges.size()) - 1;
        int at = 0;
        for (int c = 1; c <= columns; ++c)
            if (std::fabs(bl.columnEdges[static_cast<size_t>(c)] - edge) < std::fabs(bl.columnEdges[static_cast<size_t>(at)] - edge)) at = c;
        // The table's own edges: the one it is not placed by moves.
        const RichTextAlign align = editor.GetBlock(static_cast<int>(i)).tableAlign;
        if (at == 0 && align != RichTextAlign::Right && align != RichTextAlign::Center) return false;
        if (at == columns && align == RichTextAlign::Right) return false;
        blockIndex = static_cast<int>(i);
        line = at;
        return true;
    }
    return false;
}

std::vector<float> UltraCanvasRichTextEdit::GetLaidOutColumnWidths(int blockIndex) const {
    std::vector<float> widths;
    if (blockIndex < 0 || blockIndex >= static_cast<int>(blockLayouts.size())) return widths;
    const std::vector<float>& edges = blockLayouts[static_cast<size_t>(blockIndex)].columnEdges;
    for (size_t c = 0; c + 1 < edges.size(); ++c) widths.push_back((edges[c + 1] - edges[c]) / kPixelsPerPoint);
    return widths;
}

// The dragged line at `x`: the columns beside it share their width anew, and
// at the table's edge the column there and the table grow or shrink. The
// table is laid out with the new widths at once.
void UltraCanvasRichTextEdit::MoveColumnLine(float x) {
    if (!columnDrag) return;
    constexpr float kLeast = 16.0f;
    ColumnDrag& drag = *columnDrag;
    const std::vector<float>& start = drag.startWidths;
    std::vector<float> widths = start;
    const size_t line = static_cast<size_t>(drag.line);
    const float dx = x - drag.startX;
    auto least = [&](size_t column) { return std::min(kLeast, start[column]); };
    if (!drag.AtEdge()) {
        const float both = start[line - 1] + start[line];
        widths[line - 1] = std::clamp(start[line - 1] + dx, least(line - 1), both - least(line));
        widths[line] = both - widths[line - 1];
    } else {
        const size_t column = line == 0 ? 0 : line - 1;
        const float total = std::accumulate(start.begin(), start.end(), 0.0f);
        // A centred table grows on both sides: its edge stays under the pointer.
        const bool centred = editor.GetBlock(drag.blockIndex).tableAlign == RichTextAlign::Center;
        const float grown = (line == 0 ? -dx : dx) * (centred ? 2.0f : 1.0f);
        const float most = std::max(start[column], start[column] + drag.room - total);
        widths[column] = std::clamp(start[column] + grown, least(column), most);
    }
    if (widths == drag.widths) return;
    drag.widths = std::move(widths);
    InvalidateBlock(drag.blockIndex);
}

void UltraCanvasRichTextEdit::FinishColumnDrag(bool keep) {
    if (!columnDrag) return;
    const ColumnDrag drag = std::move(*columnDrag);
    columnDrag.reset();
    columnLineHover = false;
    SetMouseCursor(UCMouseCursor::Text);
    UltraCanvasApplication::GetInstance()->ReleaseMouse();
    if (!drag.Moved()) return;
    InvalidateBlock(drag.blockIndex);
    if (!keep || drag.blockIndex >= editor.GetBlockCount()) return;
    std::vector<float> widths;
    for (float width : drag.widths) widths.push_back(width / kPixelsPerPoint);
    std::optional<float> tableWidth;
    if (drag.AtEdge()) {
        // As wide as the text again: the whole column, whatever the page is.
        const float total = std::accumulate(drag.widths.begin(), drag.widths.end(), 0.0f);
        tableWidth = total >= drag.room - 1.0f ? 0.0f : total / kPixelsPerPoint;
    }
    if (editor.SetTableColumnWidths(drag.blockIndex, widths, tableWidth)) AfterEdit();
}

bool UltraCanvasRichTextEdit::HandleMouseWheel(const UCEvent& event) {
    if (!Contains(event.pointer)) return false;
    if (event.ctrl) {
        SetZoom(zoom * (event.wheelDelta > 0 ? 1.1f : 1.0f / 1.1f));
        return true;
    }
    float step = static_cast<float>(style.baseFont.fontSize) * 3.0f;
    if (event.shift && MaxHorizontalScroll() > 0.0f) {
        SetHorizontalScrollOffset(hScrollOffset - (event.wheelDelta > 0 ? step : -step));
        return true;
    }
    SetScrollOffset(scrollOffset - (event.wheelDelta > 0 ? step : -step));
    return true;
}

bool UltraCanvasRichTextEdit::HandleKeyDown(const UCEvent& event) {
    UltraCanvasCaret::GetInstance().ResetBlink(this);
    if (spellCheckEnabled && UltraCanvasSpellChecker::Instance().IsSuggestionShortcut(event) &&
        OpenSpellSuggestions()) return true;

    bool handled = true;
    bool keepGoalColumn = false;
    bool typed = false;         // a word may be complete now

    const RichDocPosition caret = editor.GetCaret();

    switch (event.virtualKey) {
        case UCKeys::Escape:
            if (columnDrag) {
                FinishColumnDrag(false);
                return true;
            }
            if (furnitureEdit) {
                FinishHeaderFooterEditing();
                return true;
            }
            handled = false;
            break;
        case UCKeys::Left:
        case UCKeys::Right: {
            const bool right = event.virtualKey == UCKeys::Right;
            RichDocPosition target;
            if (!event.ctrl && VisualStep(caret, right ? 1 : -1, target)) {
                // Text with right-to-left letters: the arrow moves the way it
                // points, whichever way the text runs.
                editor.SetCaret(target, event.shift);
            } else if (right) {
                editor.SetCaret(event.ctrl ? editor.NextWord(caret) : editor.NextCharacter(caret), event.shift);
            } else {
                editor.SetCaret(event.ctrl ? editor.PreviousWord(caret) : editor.PreviousCharacter(caret), event.shift);
            }
            break;
        }
        case UCKeys::Up:
        case UCKeys::Down: {
            if (goalColumnX < 0) goalColumnX = CaretLayoutX();
            int direction = (event.virtualKey == UCKeys::Up) ? -1 : +1;
            editor.SetCaret(VerticalStep(caret, direction), event.shift);
            keepGoalColumn = true;
            break;
        }
        case UCKeys::Home:
            editor.SetCaret(event.ctrl ? editor.DocumentStart() : editor.BlockStart(caret),
                            event.shift);
            break;
        case UCKeys::End:
            editor.SetCaret(event.ctrl ? editor.DocumentEnd() : editor.BlockEnd(caret), event.shift);
            break;
        case UCKeys::PageUp:
        case UCKeys::PageDown: {
            int direction = (event.virtualKey == UCKeys::PageUp) ? -1 : 1;
            float page = visibleArea.height;
            SetScrollOffset(scrollOffset + direction * page);
            Point2Df probe(ColumnLeft() + 4.0f,
                           visibleArea.y + (direction < 0 ? 4.0f : visibleArea.height - 4.0f));
            editor.SetCaret(PositionFromPoint(probe), event.shift);
            break;
        }
        case UCKeys::Backspace:
            editor.DeleteBackward();
            break;
        case UCKeys::Delete:
            editor.DeleteForward();
            break;
        case UCKeys::Enter:
            if (event.shift) {
                editor.InsertLineBreak();
                typed = true;
            } else {
                // Enter may also end a list, which completes nothing.
                const int blocks = editor.GetBlockCount();
                editor.TypeEnter();
                typed = editor.GetBlockCount() > blocks;
            }
            break;
        case UCKeys::Tab:
            // Inside a table Tab walks the cells, which is what every word
            // processor does and the only way to reach a cell from the keyboard.
            if (caret.InCell()) {
                RichDocPosition target = caret;
                const bool moved = event.shift ? editor.PreviousContainer(target)
                                               : editor.NextContainer(target);
                // Only within this table: Tab out of the last cell is left to
                // focus traversal, as it is everywhere else.
                if (moved && target.blockIndex == caret.blockIndex && target.InCell()) {
                    editor.SetCaret(event.shift ? editor.ContainerEnd(target) : target);
                    AfterSelectionChange();
                } else {
                    handled = false;
                }
            } else if (editor.GetBlock(caret.blockIndex).type == RichBlockType::ListItem) {
                if (event.shift) editor.OutdentList(); else editor.IndentList();
            } else {
                handled = false;
            }
            break;
        case UCKeys::A:
            if (event.ctrl) { editor.SelectAll(); } else { handled = false; }
            break;
        case UCKeys::C:
            if (event.ctrl) { Copy(); } else { handled = false; }
            break;
        case UCKeys::X:
            if (event.ctrl) { Cut(); } else { handled = false; }
            break;
        case UCKeys::V:
            if (event.ctrl) { Paste(); } else { handled = false; }
            break;
        case UCKeys::Z:
            if (event.ctrl) {
                if (event.shift) editor.Redo(); else editor.Undo();
            } else {
                handled = false;
            }
            break;
        case UCKeys::Y:
            if (event.ctrl) { editor.Redo(); } else { handled = false; }
            break;
        case UCKeys::B:
            if (event.ctrl) { ToggleBold(); } else { handled = false; }
            break;
        case UCKeys::I:
            if (event.ctrl) { ToggleItalic(); } else { handled = false; }
            break;
        case UCKeys::U:
            if (event.ctrl) { ToggleUnderline(); } else { handled = false; }
            break;
        default:
            handled = false;
            break;
    }

    // With Super held the key is a shortcut too (Super+Space: the next
    // keyboard layout).
    if (!handled && !event.ctrl && !event.alt && !event.meta && !event.text.empty()) {
        editor.TypeText(event.text);
        handled = true;
        // At a block's start the text became something else ("- ", a list).
        typed = editor.GetCaret().byteOffset > 0;
    }
    if (handled) {
        if (!keepGoalColumn) goalColumnX = -1.0f;
        AfterEdit();
        if (typed) RequestAutoCorrection();
    }
    return handled;
}

// ===== EDITING API =====

void UltraCanvasRichTextEdit::InsertText(const std::string& utf8) {
    if (readOnly) return;
    editor.InsertText(utf8);
    AfterEdit();
}

void UltraCanvasRichTextEdit::SelectAll() {
    editor.SelectAll();
    AfterSelectionChange();
}

std::string UltraCanvasRichTextEdit::GetSelectedText() const {
    if (!editor.HasSelection()) return {};
    return editor.RangeToPlainText(editor.GetSelectionRange());
}

void UltraCanvasRichTextEdit::Copy() {
    if (!editor.HasSelection()) return;
    RichDocRange range = editor.GetSelectionRange();
    internalClipboard = editor.ExtractRange(range);
    internalClipboardText = editor.RangeToPlainText(range);
    internalClipboardSource = editor.GetDocument().get();
    internalClipboardMedia = editor.GetDocument()->media;
    // Other applications get it formatted, as HTML (pictures inlined), next
    // to the plain text.
    UCRichDocument fragment;
    fragment.blocks = internalClipboard;
    fragment.media = internalClipboardMedia;
    for (RichDocBlock& block : fragment.blocks) {
        for (RichTextRun& run : block.runs) run.noteIndex = -1;
    }
    SetClipboardHtml(fragment.ToHTML(), internalClipboardText);
}

void UltraCanvasRichTextEdit::AdoptForeignBlocks(std::vector<RichDocBlock>& blocks, const std::vector<RichDocMedia>& media) {
    UCRichDocument& document = *editor.GetDocument();
    std::map<int, int> mapped;
    auto remap = [&](int& index) {
        if (index < 0) return;
        if (index >= static_cast<int>(media.size())) {
            index = -1;
            return;
        }
        auto found = mapped.find(index);
        if (found == mapped.end()) {
            const RichDocMedia& source = media[static_cast<size_t>(index)];
            found = mapped.emplace(index, document.AddMedia(source.name, source.mimeType, source.data)).first;
        }
        index = found->second;
    };
    auto adopt = [&](std::vector<RichTextRun>& runs) {
        // A reference whose note stayed behind would be a bare number.
        runs.erase(std::remove_if(runs.begin(), runs.end(), [](const RichTextRun& r) { return r.IsNoteReference(); }),
                   runs.end());
        for (RichTextRun& run : runs) {
            remap(run.mediaIndex);
            run.commentIds.clear();
            run.revision = -1;
            // Text deleted there is not text here; inserted text simply is.
            run.change = RichTextRun::Change::Unchanged;
        }
    };
    for (RichDocBlock& block : blocks) {
        remap(block.mediaIndex);
        block.bookmarks.clear();
        adopt(block.runs);
        for (RichTableRow& row : block.tableRows) {
            for (RichTableCell& cell : row.cells) adopt(cell.runs);
        }
    }
}

void UltraCanvasRichTextEdit::Cut() {
    if (readOnly || !editor.HasSelection()) return;
    Copy();
    editor.DeleteSelection();
    AfterEdit();
}

void UltraCanvasRichTextEdit::Paste() {
    if (readOnly) return;
    // A chart copied from a spreadsheet, while the clipboard still holds it:
    // a chart, as large as it was there (a pixel at 96 to the inch).
    RichChart chart;
    int chartWidth = 0, chartHeight = 0;
    if (GetClipboardChart(chart, chartWidth, chartHeight) &&
        InsertChart(chart, static_cast<float>(chartWidth) * 0.75f, static_cast<float>(chartHeight) * 0.75f)) {
        return;
    }
    std::string text;
    const bool haveText = GetClipboardText(text);

    // Formatting survives a copy/paste inside the application: the system
    // clipboard carries the plain text, and when it still matches what was
    // copied the richer payload is used instead.
    if (haveText && !internalClipboard.empty() && text == internalClipboardText) {
        if (internalClipboardSource == editor.GetDocument().get()) {
            editor.InsertBlocks(internalClipboard);
        } else {
            std::vector<RichDocBlock> blocks = internalClipboard;
            AdoptForeignBlocks(blocks, internalClipboardMedia);
            editor.InsertBlocks(blocks);
        }
        AfterEdit();
        return;
    }
    // Pictures: a clipboard image with no text beside it (a screenshot, a
    // picture copied in a browser or a drawing program), or picture files
    // copied in a file manager - the files, not their names, which is the
    // text the clipboard holds beside them. Each goes into the line at the
    // caret, as a dropped one does.
    std::vector<OfficePicture> pictures;
    if (GetClipboardPictures(OfficePictureUse::Document, pictures)) {
        for (const OfficePicture& picture : pictures) {
            editor.InsertInlineImage(picture.name, picture.mimeType, picture.bytes, std::string());
        }
        AfterEdit();
        return;
    }
    if (!haveText) return;
    // From another application: its HTML, when it put some there.
    std::string html;
    if (GetClipboardHtml(html) && !html.empty()) {
        UCRichDocument pasted = UCRichDocument::FromHTML(html);
        if (!pasted.blocks.empty()) {
            AdoptForeignBlocks(pasted.blocks, pasted.media);
            editor.InsertBlocks(pasted.blocks);
            AfterEdit();
            return;
        }
    }
    if (!text.empty()) editor.InsertText(text);
    AfterEdit();
}

void UltraCanvasRichTextEdit::DeleteSelection() {
    if (readOnly) return;
    editor.DeleteSelection();
    AfterEdit();
}

bool UltraCanvasRichTextEdit::Undo() {
    if (readOnly) return false;
    const RichPageSetup page = editor.GetDocument()->page;
    bool done = editor.Undo();
    if (done) {
        // A chart's data may be what changed back: its engine chart is made anew.
        chartCache.clear();
        // A page setup undone: another page, so every block is laid out again.
        if (!(editor.GetDocument()->page == page)) {
            visibleAreaDirty = true;
            InvalidateDocument();
        }
        AfterEdit();
    }
    return done;
}

bool UltraCanvasRichTextEdit::Redo() {
    if (readOnly) return false;
    const RichPageSetup page = editor.GetDocument()->page;
    bool done = editor.Redo();
    if (done) {
        // A chart's data may be what changed back: its engine chart is made anew.
        chartCache.clear();
        if (!(editor.GetDocument()->page == page)) {
            visibleAreaDirty = true;
            InvalidateDocument();
        }
        AfterEdit();
    }
    return done;
}

// ===== WHAT THE DOCUMENT DIALOGS SET =====

bool UltraCanvasRichTextEdit::SetPageSetup(const RichPageSetup& page) {
    if (readOnly) return false;
    // The page is the body's: a header being edited goes back first.
    if (furnitureEdit) FinishHeaderFooterEditing();
    if (!editor.SetPageSetup(page)) return false;
    visibleAreaDirty = true;
    InvalidateDocument();
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::SetParagraphFormat(const RichParagraphFormat& format) {
    if (readOnly || !editor.SetParagraphFormat(format)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::GetTableProperties(RichTableProperties& out) const {
    const RichDocPosition caret = editor.GetCaret();
    return caret.InCell() && editor.GetTableProperties(caret.blockIndex, out);
}

bool UltraCanvasRichTextEdit::SetTableProperties(const RichTableProperties& properties) {
    const RichDocPosition caret = editor.GetCaret();
    if (readOnly || !caret.InCell() || !editor.SetTableProperties(caret.blockIndex, properties)) return false;
    AfterEdit();
    return true;
}

RichParagraphFormatState UltraCanvasRichTextEdit::GetEffectiveParagraphFormat() const {
    // What the layout does with a paragraph that states nothing: the view's
    // block spacing after it (GapAfterBlock), none before, single lines.
    RichParagraphFormat unstated;
    unstated.align = RichTextAlign::Left;
    unstated.spaceBeforePt = 0.0f;
    unstated.spaceAfterPt = style.blockSpacing / kPixelsPerPoint;
    unstated.lineSpacing = 1.0f;
    return editor.GetEffectiveParagraphFormat(unstated);
}

bool UltraCanvasRichTextEdit::GetEffectiveTableProperties(RichTableProperties& out) const {
    if (!GetTableProperties(out)) return false;
    // The view's own grid: a one-pixel line; its padding 4 px at the sides.
    if (out.borderWidthPt < 0.0f) out.borderWidthPt = 1.0f / kPixelsPerPoint;
    if (out.cellPaddingPt < 0.0f) out.cellPaddingPt = 4.0f / kPixelsPerPoint;
    return true;
}

bool UltraCanvasRichTextEdit::SetCellShading(const std::string& colour) {
    if (readOnly || !editor.SetCellShading(colour)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::SetCellShading(RichTableScope scope, const std::string& colour) {
    if (readOnly || !editor.SetCellShading(scope, colour)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::SetCellBorders(RichTableScope scope, const RichTableLines& lines, const RichBorder& line) {
    if (readOnly || !editor.SetCellBorders(scope, lines, line)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::RestyleCellBorders(RichTableScope scope, const RichBorder& line, bool width, bool lineStyle,
                                                 bool color) {
    if (readOnly || !editor.RestyleCellBorders(scope, line, width, lineStyle, color)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::ApplyTableDesign(const RichTableDesign& design) {
    const RichDocPosition caret = editor.GetCaret();
    if (readOnly || !caret.InCell() || !editor.ApplyTableDesign(caret.blockIndex, design)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::SetTableColumnWidths(const std::vector<float>& widths, std::optional<float> tableWidthPt) {
    const RichDocPosition caret = editor.GetCaret();
    if (readOnly || !caret.InCell() || !editor.SetTableColumnWidths(caret.blockIndex, widths, tableWidthPt)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::SetListMarker(const RichListMarker& marker) {
    if (readOnly || !editor.SetListMarker(marker)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::EndList() {
    if (readOnly || !editor.EndList()) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::GetSelectedImageWrap(RichTextRun::ImageWrap& wrap, RichTextAlign& align) const {
    return HasSelectedImage() && editor.GetImageWrap(selectedImage, wrap, align);
}

bool UltraCanvasRichTextEdit::SetSelectedImageWrap(RichTextRun::ImageWrap wrap, RichTextAlign align) {
    if (readOnly || !HasSelectedImage()) return false;
    if (!editor.SetImageWrap(selectedImage, wrap, align)) return false;
    // A float is placed with the page's, not only its own block's.
    InvalidateDocument();
    AfterEdit();
    return true;
}

int UltraCanvasRichTextEdit::InsertNote(RichNote::Kind kind, const std::string& text) {
    if (readOnly) return -1;
    // A note's reference goes into the body, never into a header or a note.
    if (furnitureEdit) FinishHeaderFooterEditing();
    const int noteIndex = editor.InsertNote(kind);
    if (noteIndex < 0) return -1;
    // One paragraph per line of the text; with none it opens for typing.
    RichNote& note = editor.GetDocument()->notes[static_cast<size_t>(noteIndex)];
    if (!text.empty()) note.blocks.clear();
    size_t start = 0;
    while (!text.empty() && start <= text.size()) {
        const size_t end = std::min(text.find('\n', start), text.size());
        RichDocBlock paragraph;
        RichTextRun run;
        run.text = text.substr(start, end - start);
        if (!run.text.empty()) paragraph.runs.push_back(std::move(run));
        note.blocks.push_back(std::move(paragraph));
        start = end + 1;
    }
    furnitureCache.clear();
    chartCache.clear();                 // the notes moved in memory
    AfterEdit();
    if (text.empty()) EditNote(noteIndex);
    return noteIndex;
}

// ===== FORMATTING API =====

#define UC_RTE_FORMAT_ACTION(name, call) \
    void UltraCanvasRichTextEdit::name { \
        if (readOnly) return; \
        call; \
        AfterEdit(); \
    }

UC_RTE_FORMAT_ACTION(ToggleBold(), editor.ToggleBold())
UC_RTE_FORMAT_ACTION(ToggleItalic(), editor.ToggleItalic())
UC_RTE_FORMAT_ACTION(ToggleUnderline(), editor.ToggleUnderline())
UC_RTE_FORMAT_ACTION(ToggleStrikethrough(), editor.ToggleStrikethrough())
UC_RTE_FORMAT_ACTION(ToggleInlineCode(), editor.ToggleCode())
UC_RTE_FORMAT_ACTION(ToggleSubscript(), editor.ToggleSubscript())
UC_RTE_FORMAT_ACTION(ToggleSuperscript(), editor.ToggleSuperscript())
UC_RTE_FORMAT_ACTION(ClearFormatting(), editor.ClearFormatting())
UC_RTE_FORMAT_ACTION(SetFontFamily(const std::string& family), editor.SetFontFamily(family))
UC_RTE_FORMAT_ACTION(SetFontSize(float pt), editor.SetFontSize(pt))
UC_RTE_FORMAT_ACTION(SetTextColor(const std::string& hexColor), editor.SetTextColor(hexColor))
UC_RTE_FORMAT_ACTION(SetHighlightColor(const std::string& hexColor), editor.SetHighlightColor(hexColor))
UC_RTE_FORMAT_ACTION(ApplyCharFormat(const RichCharFormatDelta& delta), editor.ApplyCharFormat(delta))
UC_RTE_FORMAT_ACTION(SetLink(const std::string& target), editor.SetLink(target))
UC_RTE_FORMAT_ACTION(SetHeadingLevel(int level), editor.SetHeadingLevel(level))
UC_RTE_FORMAT_ACTION(SetAlignment(RichTextAlign align), editor.SetAlignment(align))
UC_RTE_FORMAT_ACTION(SetRightToLeft(bool rightToLeft), editor.SetRightToLeft(rightToLeft))
UC_RTE_FORMAT_ACTION(ToggleBulletList(), editor.ToggleList(false))
UC_RTE_FORMAT_ACTION(ToggleNumberedList(), editor.ToggleList(true))
UC_RTE_FORMAT_ACTION(IndentList(), editor.IndentList())
UC_RTE_FORMAT_ACTION(OutdentList(), editor.OutdentList())
UC_RTE_FORMAT_ACTION(IncreaseQuoteLevel(), editor.IncreaseQuoteLevel())
UC_RTE_FORMAT_ACTION(DecreaseQuoteLevel(), editor.DecreaseQuoteLevel())
UC_RTE_FORMAT_ACTION(ToggleBlockQuote(), editor.ToggleBlockQuote())
UC_RTE_FORMAT_ACTION(ToggleCodeBlock(const std::string& language), editor.ToggleCodeBlock(language))
UC_RTE_FORMAT_ACTION(ToggleCheckList(), editor.ToggleCheckList())
UC_RTE_FORMAT_ACTION(InsertPageNumberField(), editor.InsertField(RichTextRun::Field::PageNumber))
UC_RTE_FORMAT_ACTION(InsertPageCountField(), editor.InsertField(RichTextRun::Field::PageCount))
UC_RTE_FORMAT_ACTION(InsertHorizontalRule(), editor.InsertHorizontalRule())
UC_RTE_FORMAT_ACTION(InsertPageBreak(), editor.InsertPageBreak())

#undef UC_RTE_FORMAT_ACTION

// ===== TABLES =====

// Every structural table operation is "do this where the caret is", so they
// share one shape: refuse when read-only, resolve the caret's cell to its grid
// position, call the editing core, and repaint. The core owns the span
// bookkeeping; the element owns only the translation from caret to grid.
#define UC_RTE_TABLE_ACTION(name, call)                                       \
    bool UltraCanvasRichTextEdit::name {                                      \
        if (readOnly) return false;                                           \
        int row = 0, column = 0;                                              \
        if (!editor.CaretGridPosition(row, column)) return false;             \
        const int block = editor.GetCaret().blockIndex;                       \
        (void)block; (void)row; (void)column;                                 \
        if (!(call)) return false;                                            \
        AfterEdit();                                                          \
        return true;                                                          \
    }

UC_RTE_TABLE_ACTION(InsertRowAbove(), editor.InsertTableRow(block, row, false))
UC_RTE_TABLE_ACTION(InsertRowBelow(), editor.InsertTableRow(block, row, true))
UC_RTE_TABLE_ACTION(InsertColumnLeft(), editor.InsertTableColumn(block, column, false))
UC_RTE_TABLE_ACTION(InsertColumnRight(), editor.InsertTableColumn(block, column, true))
UC_RTE_TABLE_ACTION(DeleteCurrentRow(), editor.DeleteTableRow(block, row))
UC_RTE_TABLE_ACTION(DeleteCurrentColumn(), editor.DeleteTableColumn(block, column))
UC_RTE_TABLE_ACTION(MergeWithCellRight(),
                    editor.MergeTableCells(block, editor.GetCaret().cellRow,
                                           editor.GetCaret().cellColumn, 1, 0))
UC_RTE_TABLE_ACTION(MergeWithCellBelow(),
                    editor.MergeTableCells(block, editor.GetCaret().cellRow,
                                           editor.GetCaret().cellColumn, 0, 1))
UC_RTE_TABLE_ACTION(MergeSelectedCells(), editor.MergeSelectedCells())
UC_RTE_TABLE_ACTION(SplitCurrentCell(),
                    editor.SplitTableCell(block, editor.GetCaret().cellRow,
                                          editor.GetCaret().cellColumn))

#undef UC_RTE_TABLE_ACTION

void UltraCanvasRichTextEdit::InsertTable(int rows, int columns, bool headerRow) {
    if (readOnly) return;
    if (editor.InsertTable(rows, columns, headerRow) < 0) return;
    AfterEdit();
}

void UltraCanvasRichTextEdit::InsertTable(int rows, int columns, const RichTableDesign& design) {
    if (readOnly) return;
    if (editor.InsertTable(rows, columns, design) < 0) return;
    AfterEdit();
}

bool UltraCanvasRichTextEdit::IsCaretInTable() const {
    int row = 0, column = 0;
    return editor.CaretGridPosition(row, column);
}

bool UltraCanvasRichTextEdit::CaretTableGeometry(int& outRows, int& outColumns,
                                                 int& outRow, int& outColumn) const {
    outRows = outColumns = 0;
    outRow = outColumn = -1;
    if (!editor.CaretGridPosition(outRow, outColumn)) return false;
    const RichTableGrid grid = editor.TableGrid(editor.GetCaret().blockIndex);
    outRows = grid.rowCount;
    outColumns = grid.columnCount;
    return true;
}

bool UltraCanvasRichTextEdit::CanSplitCurrentCell() const {
    const RichDocPosition caret = editor.GetCaret();
    if (!caret.InCell()) return false;
    const RichDocBlock& block = editor.GetBlock(caret.blockIndex);
    if (block.type != RichBlockType::Table) return false;
    if (caret.cellRow < 0 || caret.cellRow >= static_cast<int>(block.tableRows.size())) return false;
    const RichTableRow& row = block.tableRows[static_cast<size_t>(caret.cellRow)];
    if (caret.cellColumn < 0 || caret.cellColumn >= static_cast<int>(row.cells.size())) return false;
    const RichTableCell& cell = row.cells[static_cast<size_t>(caret.cellColumn)];
    return std::max(1, cell.columnSpan) > 1 || std::max(1, cell.rowSpan) > 1;
}

bool UltraCanvasRichTextEdit::ApplyParagraphStyle(const std::string& id) {
    if (readOnly || !editor.ApplyParagraphStyle(id)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::AddBookmark(const std::string& name) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    if (!editor.AddBookmark(name)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::RemoveBookmark(const std::string& name) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    if (!editor.RemoveBookmark(name)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::InsertCrossReference(const std::string& bookmark, bool pageNumber) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    if (!editor.InsertCrossReference(bookmark, pageNumber ? RichTextRun::Field::PageReference
                                                          : RichTextRun::Field::Reference)) return false;
    AfterEdit();
    return true;
}

std::string UltraCanvasRichTextEdit::InsertCaption(const std::string& label, const std::string& text) {
    if (readOnly) return "";
    if (furnitureEdit) FinishHeaderFooterEditing();
    const std::string name = editor.InsertCaption(label, text);
    if (!name.empty()) AfterEdit();
    return name;
}

bool UltraCanvasRichTextEdit::InsertTableOfContents(int maxLevel) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    if (!editor.InsertTableOfContents(maxLevel)) return false;
    InvalidateDocument();
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::UpdateTableOfContents(int maxLevel) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    if (!editor.UpdateTableOfContents(maxLevel)) return false;
    InvalidateDocument();
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::GoToBookmark(const std::string& name) {
    if (furnitureEdit) FinishHeaderFooterEditing();
    const int block = editor.GetDocument()->FindBookmark(name);
    if (block < 0) return false;
    editor.SetCaret(RichDocPosition(block, 0));
    caretMoved = true;
    AfterSelectionChange();
    RequestRedraw();
    return true;
}

// The bookmark a Ctrl+click at `position` leads to: a cross-reference's, or
// that of the table of contents entry clicked; "" for none.
std::string UltraCanvasRichTextEdit::BookmarkTargetAt(const RichDocPosition& position) const {
    if (position.InCell() || position.blockIndex < 0 || position.blockIndex >= editor.GetBlockCount()) return "";
    const RichDocBlock& block = editor.GetBlock(position.blockIndex);
    int offset = 0;
    for (const RichTextRun& run : block.runs) {
        const int start = offset + (run.lineBreakBefore ? 1 : 0);
        const int end = start + static_cast<int>(run.text.size());
        const bool reference = run.field == RichTextRun::Field::Reference
                            || run.field == RichTextRun::Field::PageReference;
        if (reference && position.byteOffset >= start && position.byteOffset <= end) return run.fieldArgument;
        offset = end;
    }
    if (block.tocLevel > 0) {
        for (const RichTextRun& run : block.runs) {
            if (run.field == RichTextRun::Field::PageReference) return run.fieldArgument;
        }
    }
    return "";
}

bool UltraCanvasRichTextEdit::ApplyCharacterStyle(const std::string& id) {
    if (readOnly || !editor.ApplyCharacterStyle(id)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::UpdateStyle(const RichStyle& style) {
    if (readOnly || !editor.UpdateStyle(style)) return false;
    InvalidateDocument();
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::DeleteStyle(const std::string& id) {
    if (readOnly || !editor.DeleteStyle(id)) return false;
    InvalidateDocument();
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::NewStyleFromCaret(const std::string& name) {
    if (readOnly || name.empty()) return false;
    // An id from the name, unique among the document's styles.
    std::string base;
    for (char c : name) {
        if (std::isalnum(static_cast<unsigned char>(c)) || static_cast<unsigned char>(c) >= 0x80) base += c;
    }
    if (base.empty()) base = "Style";
    std::string id = base;
    const std::vector<RichStyle> styles = editor.GetStyles();
    for (int n = 2; std::any_of(styles.begin(), styles.end(), [&](const RichStyle& s) { return s.id == id; }); n++) {
        id = base + std::to_string(n);
    }
    RichStyle style = editor.StyleFromCaret(id, name);
    if (!editor.UpdateStyle(style)) return false;
    editor.ApplyParagraphStyle(id);
    InvalidateDocument();
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::UpdateStyleFromCaret() {
    if (readOnly) return false;
    const std::string id = editor.CurrentParagraphStyle();
    const std::vector<RichStyle> styles = editor.GetStyles();
    auto existing = std::find_if(styles.begin(), styles.end(), [&](const RichStyle& s) { return s.id == id; });
    if (existing == styles.end()) return false;
    RichStyle style = editor.StyleFromCaret(id, existing->name);
    style.basedOn = existing->basedOn;
    style.nextStyle = existing->nextStyle;
    // The caret's formatting on top of what the style already said.
    RichStyle merged = *existing;
    merged.character.Overlay(style.character);
    merged.paragraph.Overlay(style.paragraph);
    return UpdateStyle(merged);
}

bool UltraCanvasRichTextEdit::ToggleCheckedAtCaret() {
    if (readOnly || editor.GetCaret().InCell()) return false;
    if (!editor.ToggleChecked(editor.GetCaret().blockIndex)) return false;
    AfterEdit();
    return true;
}

RichBlockType UltraCanvasRichTextEdit::GetCurrentBlockType() const {
    int blockIndex = editor.GetCaret().blockIndex;
    if (blockIndex < 0 || blockIndex >= editor.GetBlockCount()) return RichBlockType::Paragraph;
    return editor.GetBlock(blockIndex).type;
}

int UltraCanvasRichTextEdit::GetCurrentHeadingLevel() const {
    int blockIndex = editor.GetCaret().blockIndex;
    if (blockIndex < 0 || blockIndex >= editor.GetBlockCount()) return 0;
    const RichDocBlock& block = editor.GetBlock(blockIndex);
    return block.type == RichBlockType::Heading ? block.headingLevel : 0;
}

bool UltraCanvasRichTextEdit::InsertInlineImageFromFile(const std::string& path,
                                                        const std::string& altText) {
    if (readOnly) return false;
    // A picture of any type this build reads, kept in its type where the
    // document formats carry it and stored as PNG where they do not (HEIC,
    // AVIF, JPEG XL ...); a file that is no picture is refused.
    OfficePicture picture;
    if (!LoadOfficePicture(path, OfficePictureUse::Document, picture)) return false;
    InsertInlineImageFromMemory(picture.name, picture.mimeType, picture.bytes, altText);
    return true;
}

void UltraCanvasRichTextEdit::InsertInlineImageFromMemory(const std::string& name,
                                                          const std::string& mimeType,
                                                          const std::vector<uint8_t>& data,
                                                          const std::string& altText) {
    if (readOnly) return;
    editor.InsertInlineImage(name, mimeType, data, altText);
    AfterEdit();
}

bool UltraCanvasRichTextEdit::InsertChart(const RichChart& chart, float widthPt, float heightPt, bool select) {
    if (readOnly) return false;
    // No wider than the text: a chart copied from a wide sheet is scaled down.
    const RichPageSetup& page = editor.GetDocument()->page;
    const float column = page.HasPage() ? page.widthPt - page.marginLeftPt - page.marginRightPt : 0.0f;
    if (column > 40.0f && widthPt > column) {
        heightPt *= column / widthPt;
        widthPt = column;
    }
    const int frame = editor.InsertChart(chart, widthPt, heightPt);
    if (frame < 0) return false;
    AfterEdit();
    if (select) SelectChart(frame);
    return true;
}

void UltraCanvasRichTextEdit::InsertImageFromMemory(const std::string& name,
                                                    const std::string& mimeType,
                                                    const std::vector<uint8_t>& data,
                                                    const std::string& altText) {
    if (readOnly) return;
    editor.InsertImage(name, mimeType, data, altText);
    AfterEdit();
}

bool UltraCanvasRichTextEdit::InsertImageFromFile(const std::string& path,
                                                  const std::string& altText) {
    if (readOnly) return false;
    // As InsertInlineImageFromFile reads it.
    OfficePicture picture;
    if (!LoadOfficePicture(path, OfficePictureUse::Document, picture)) return false;
    InsertImageFromMemory(picture.name, picture.mimeType, picture.bytes, altText);
    return true;
}

// ===== EDITING A HEADER OR FOOTER =====

bool UltraCanvasRichTextEdit::EditHeader(int pageIndex) { return BeginFurnitureEditing(pageIndex, false); }
bool UltraCanvasRichTextEdit::EditFooter(int pageIndex) { return BeginFurnitureEditing(pageIndex, true); }

bool UltraCanvasRichTextEdit::BeginFurnitureEditing(int pageIndex, bool footer) {
    if (readOnly) return false;
    if (furnitureEdit) {
        if (furnitureEdit->noteIndex < 0 && furnitureEdit->pageIndex == pageIndex
            && furnitureEdit->footer == footer) return true;
        FinishHeaderFooterEditing();
    }
    // The pages must be laid out: which one is being edited, and where its
    // header is, come from them.
    if (pages.empty()) return false;
    pageIndex = std::clamp(pageIndex, 0, static_cast<int>(pages.size()) - 1);
    const std::shared_ptr<UCRichDocument> body = editor.GetDocument();
    // The page's own header and footer: its section's, or the document's.
    const PageFrame& editedPage = pages[static_cast<size_t>(pageIndex)];
    const int furnitureSet = editedPage.furnitureSet >= 0
                             && editedPage.furnitureSet < static_cast<int>(body->sectionFurniture.size())
        ? editedPage.furnitureSet : -1;
    const bool firstPage = editedPage.firstPageFurniture;
    const RichPageFurniture& furniture = furnitureSet >= 0
        ? (firstPage ? body->sectionFurniture[static_cast<size_t>(furnitureSet)].firstPage
                     : body->sectionFurniture[static_cast<size_t>(furnitureSet)].pages)
        : (firstPage ? body->firstPageFurniture : body->pageFurniture);

    auto furnitureDoc = std::make_shared<UCRichDocument>();
    furnitureDoc->blocks = footer ? furniture.footer : furniture.header;
    furnitureDoc->media = body->media;          // pictures keep their indices
    furnitureDoc->frames = body->frames;        // and text frames theirs
    furnitureDoc->page = body->page;
    furnitureDoc->defaultTabStopPt = body->defaultTabStopPt;
    furnitureDoc->letterKerning = body->letterKerning;
    furnitureDoc->fontLineGap = body->fontLineGap;

    auto state = std::make_unique<FurnitureEditState>();
    state->footer = footer;
    state->firstPage = firstPage;
    state->furnitureSet = furnitureSet;
    state->pageIndex = pageIndex;
    StartEditingPart(std::move(furnitureDoc), std::move(state));
    return true;
}

void UltraCanvasRichTextEdit::StartEditingPart(std::shared_ptr<UCRichDocument> part,
                                               std::unique_ptr<FurnitureEditState> state) {
    state->bodyContentHeight = contentHeight;
    state->bodyEditor = std::move(editor);
    editor = UCRichDocumentEditor(std::move(part));
    editor.onChanged = state->bodyEditor.onChanged;
    editor.onSelectionChanged = state->bodyEditor.onSelectionChanged;
    editor.onAutoCorrectionUndone = state->bodyEditor.onAutoCorrectionUndone;
    editor.SetAutoFormatEnabled(state->bodyEditor.IsAutoFormatEnabled());
    editor.SetAutoFormatOptions(state->bodyEditor.GetAutoFormatOptions());
    editor.SetMaxUndoSteps(state->bodyEditor.GetMaxUndoSteps());

    parkedLayouts = std::move(blockLayouts);
    blockLayouts.clear();
    parkedPages = pages;
    parkedFloats = placedFloats;
    placedFloats.clear();
    furnitureEdit = std::move(state);
    editor.SetCaret(editor.DocumentEnd());

    layoutsDirty = true;
    caretMoved = true;
    RequestRedraw();
    if (onHeaderFooterEditingChanged) onHeaderFooterEditingChanged(true);
    if (onSelectionChanged) onSelectionChanged();
}

void UltraCanvasRichTextEdit::SyncFurnitureToDocument() {
    if (!furnitureEdit) return;
    const std::shared_ptr<UCRichDocument>& body = furnitureEdit->bodyEditor.GetDocument();
    const std::shared_ptr<UCRichDocument>& edited = editor.GetDocument();
    if (furnitureEdit->frameIndex >= 0) {
        if (furnitureEdit->frameIndex < static_cast<int>(body->frames.size())) {
            body->frames[static_cast<size_t>(furnitureEdit->frameIndex)].blocks = edited->blocks;
        }
        for (size_t i = body->media.size(); i < edited->media.size(); i++) body->media.push_back(edited->media[i]);
        furnitureEdit->bodyEditor.SetModified(true);
        furnitureCache.clear();
    chartCache.clear();
        return;
    }
    if (furnitureEdit->noteIndex >= 0) {
        if (furnitureEdit->noteIndex < static_cast<int>(body->notes.size())) {
            body->notes[static_cast<size_t>(furnitureEdit->noteIndex)].blocks = edited->blocks;
        }
        for (size_t i = body->media.size(); i < edited->media.size(); i++) body->media.push_back(edited->media[i]);
        furnitureEdit->bodyEditor.SetModified(true);
        furnitureCache.clear();
    chartCache.clear();
        return;
    }
    const bool ownSet = furnitureEdit->furnitureSet >= 0
                        && furnitureEdit->furnitureSet < static_cast<int>(body->sectionFurniture.size());
    RichPageFurniture& furniture = ownSet
        ? (furnitureEdit->firstPage ? body->sectionFurniture[static_cast<size_t>(furnitureEdit->furnitureSet)].firstPage
                                    : body->sectionFurniture[static_cast<size_t>(furnitureEdit->furnitureSet)].pages)
        : (furnitureEdit->firstPage ? body->firstPageFurniture : body->pageFurniture);
    std::vector<RichDocBlock>& target = furnitureEdit->footer ? furniture.footer : furniture.header;
    // A header emptied of everything is no header at all.
    const bool empty = edited->blocks.size() == 1 && edited->blocks[0].type == RichBlockType::Paragraph
                       && UCRichDocumentEditor::RunsText(edited->blocks[0].runs).empty();
    target = empty ? std::vector<RichDocBlock>{} : edited->blocks;
    // Its frames carry what resizing a drawing recorded (the size its shapes
    // were drawn for); the edited copy began as the document's own.
    if (edited->frames.size() == body->frames.size()) body->frames = edited->frames;
    // Pictures inserted into it join the document's media.
    for (size_t i = body->media.size(); i < edited->media.size(); i++) body->media.push_back(edited->media[i]);
    furnitureEdit->bodyEditor.SetModified(true);
    furnitureCache.clear();
    chartCache.clear();
}

void UltraCanvasRichTextEdit::FinishHeaderFooterEditing() {
    if (!furnitureEdit) return;
    SyncFurnitureToDocument();
    const bool modified = editor.IsModified() || furnitureEdit->bodyEditor.IsModified();
    editor = std::move(furnitureEdit->bodyEditor);
    if (modified) editor.SetModified(true);
    blockLayouts = std::move(parkedLayouts);
    parkedLayouts.clear();
    parkedPages.clear();
    parkedFloats.clear();
    furnitureEdit.reset();
    // The header's new height moves the body; everything is laid out again.
    InvalidateDocument();
    caretMoved = true;
    if (onHeaderFooterEditingChanged) onHeaderFooterEditingChanged(false);
    if (onSelectionChanged) onSelectionChanged();
    // The body's caret is back: what it is in has changed for a listener.
    NotifyDocumentObservers(true);
}

float UltraCanvasRichTextEdit::PlaceFurnitureBeingEdited(IRenderContext* ctx) {
    // The body is placed again first, against the header as it now is (it is
    // written into the document as it is edited): a header growing a line
    // pushes the body down while it is typed, as it will once editing ends.
    std::swap(editor, furnitureEdit->bodyEditor);
    std::swap(blockLayouts, parkedLayouts);
    placingParkedBody = true;
    // A frame edited in a line of the body (a table nested in a cell): the
    // block it stands in is laid out again with the frame as it now is - it
    // grows and shrinks with what is typed.
    const int hostBlock = furnitureEdit->frameHostBlock;
    if (hostBlock >= 0 && hostBlock < static_cast<int>(blockLayouts.size())) {
        furnitureCache.clear();
    chartCache.clear();
        BuildBlockLayoutFor(ctx, hostBlock);
    }
    const float bodyHeight = PlaceBody(ctx);
    if (hostBlock >= 0) InlineFrameRect(blockLayouts, furnitureEdit->frameIndex, editedInlineFrame.rect, nullptr);
    placingParkedBody = false;
    parkedPages = pages;
    parkedFloats = placedFloats;
    std::swap(blockLayouts, parkedLayouts);
    std::swap(editor, furnitureEdit->bodyEditor);
    furnitureEdit->bodyContentHeight = bodyHeight;

    pages = parkedPages;
    placedFloats.clear();
    const int count = editor.GetBlockCount();
    float total = 0.0f;
    for (int i = 0; i < count; i++) total += blockLayouts[static_cast<size_t>(i)].bounds.height + GapAfterBlock(i);
    float y = 0.0f;
    if (furnitureEdit->frameIndex >= 0) {
        // A frame's words: inside the frame, where it stands on the page,
        // over its fill and border (drawn without its old words).
        const PlacedFloat* placed = EditedFramePlacement();
        if (placed) {
            const float inset = TextFrameInset(furnitureEdit->frameIndex);
            if (furnitureEdit->frameHostBlock < 0) {
                PlacedFloat box = *placed;
                box.frameContent.reset();
                box.blockIndex = -1;              // its box, not something to pick up
                placedFloats.push_back(std::move(box));
            }
            y = placed->rect.y + inset;
            const float left = placed->rect.x + inset;
            for (int i = 0; i < count; i++) {
                // A frame anchored in this one: its words stand before the
                // paragraph that anchors it, as when this frame is drawn
                // (WithFramesInlineIn) - shown, not edited, until this
                // frame's editing ends.
                for (const RichTextRun& run : editor.GetBlock(i).runs) {
                    if (!run.IsTextFrame() || run.frameIndex == furnitureEdit->frameIndex) continue;
                    std::shared_ptr<FurnitureLayout> words =
                        LayoutAnchoredFrameWords(ctx, run.frameIndex, furnitureEdit->frameInnerWidth);
                    if (!words || words->height <= 0.0f) continue;
                    PlacedFloat inner;
                    inner.blockIndex = -1;
                    inner.frameIndex = run.frameIndex;
                    inner.frameContent = words;
                    inner.wordsOnly = true;
                    inner.wrap = RichTextRun::ImageWrap::Square;
                    inner.rect = Rect2Df(left, y, furnitureEdit->frameInnerWidth, words->height);
                    placedFloats.push_back(std::move(inner));
                    y += words->height;
                }
                BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
                bl.columnX = left;
                bl.bounds.x = bl.textLeft;
                bl.bounds.y = y;
                y += bl.bounds.height + GapAfterBlock(i);
            }
        }
        return std::max(furnitureEdit->bodyContentHeight, y);
    }
    if (furnitureEdit->noteIndex >= 0) {
        // A note is edited where it is shown.
        y = furnitureEdit->bodyContentHeight;
        for (const NoteArea& area : noteAreas) {
            if (area.noteIndex == furnitureEdit->noteIndex) { y = area.top; break; }
        }
    } else if (!pages.empty()) {
        const PageFrame& frame = pages[static_cast<size_t>(std::clamp(furnitureEdit->pageIndex, 0,
                                                                      static_cast<int>(pages.size()) - 1))];
        if (furnitureEdit->footer) {
            // A footer grows upwards from where it ends.
            const float footerBottom = frame.footerTop + (frame.footer ? frame.footer->height : 0.0f);
            y = footerBottom - total;
        } else {
            y = pageView ? frame.headerTop : 0.0f;
        }
    }
    for (int i = 0; i < count; i++) {
        BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
        bl.bounds.x = bl.textLeft;
        bl.bounds.y = y;
        y += bl.bounds.height + GapAfterBlock(i);
    }
    // Its floating pictures, frames and drawings: placed on its page as when
    // the page is drawn, but as its own, so a click picks one up, a drag
    // moves it and its handles resize it.
    if (furnitureEdit->noteIndex < 0 && !pages.empty()) {
        const int pageIndex = std::clamp(furnitureEdit->pageIndex, 0, static_cast<int>(pages.size()) - 1);
        const PageFrame* page = pageView ? &pages[static_cast<size_t>(pageIndex)] : nullptr;
        for (int i = 0; i < count; i++) {
            const BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
            for (const BlockLayout::InlineImage& image : bl.inlineImages) {
                if (!image.floating) continue;
                PlacedFloat placed = PlaceFloat(ctx, image, bl.bounds.y, bl.bounds.height, page, pageIndex + 1,
                                                static_cast<int>(pages.size()));
                placed.blockIndex = i;
                placed.inFooter = furnitureEdit->footer;
                placedFloats.push_back(std::move(placed));
            }
        }
    }
    return std::max(furnitureEdit->bodyContentHeight, y);
}

bool UltraCanvasRichTextEdit::FurnitureRegionAt(float contentY, int& outPage, bool& outFooter) const {
    const std::vector<PageFrame>& frames = furnitureEdit ? parkedPages : pages;
    for (size_t p = 0; p < frames.size(); p++) {
        const PageFrame& frame = frames[p];
        if (pageView) {
            if (contentY < frame.top || contentY > frame.top + pageHeightPx) continue;
            outPage = static_cast<int>(p);
            if (contentY < frame.bodyTop) { outFooter = false; return true; }
            if (contentY > frame.bodyBottom) { outFooter = true; return true; }
            return false;
        }
        // One column: the header above the body, the footer below it.
        outPage = 0;
        if (frame.header && contentY < frame.bodyTop) { outFooter = false; return true; }
        if (frame.footer && contentY >= frame.footerTop) { outFooter = true; return true; }
    }
    return false;
}

// The body under the header being edited: drawn as it was, then washed pale,
// as a word processor does.
void UltraCanvasRichTextEdit::RenderBodyBackdrop(IRenderContext* ctx) {
    const auto& blocks = furnitureEdit->bodyEditor.GetDocument()->blocks;
    const float viewTop = scrollOffset, viewBottom = scrollOffset + visibleArea.height;
    for (size_t i = 0; i < parkedLayouts.size() && i < blocks.size(); i++) {
        const BlockLayout& bl = parkedLayouts[i];
        if (!bl.valid || BlockVisualBottom(bl) < viewTop) continue;
        if (bl.bounds.y > viewBottom) { if (hasColumns) continue; break; }
        RenderBlockPieces(ctx, blocks, static_cast<int>(i), bl, -1);
    }
    for (const PlacedFloat& placed : parkedFloats) {
        if (!placed.image) continue;
        ctx->DrawImage(*placed.image, Rect2Dd(ColumnLeft() + placed.rect.x, visibleArea.y + placed.rect.y - scrollOffset,
                                              placed.rect.width, placed.rect.height), ImageFitMode::Contain);
    }
    RenderNotes(ctx);
    // Pale over the body; the edited header or footer marked with a rule.
    Color wash = pageView ? style.pageColor : style.backgroundColor;
    wash.a = 150;
    for (const PageFrame& frame : pages) {
        const float top = pageView ? frame.top : 0.0f;
        const float height = pageView ? pageHeightPx : contentHeight;
        if (top + height < viewTop || top > viewBottom) continue;
        const double x = pageView ? visibleArea.x + pageLeftX - hScrollOffset : visibleArea.x;
        const double width = pageView ? pageWidthPx : visibleArea.width;
        ctx->DrawFilledRectangle(Rect2Dd(x, visibleArea.y + top - scrollOffset, width, height), wash, 0.0f,
                                 Colors::Transparent);
    }
    if (!blockLayouts.empty() && !pages.empty() && furnitureEdit->frameIndex < 0) {
        const BlockLayout& first = blockLayouts.front();
        const BlockLayout& last = blockLayouts.back();
        const bool below = furnitureEdit->footer || furnitureEdit->noteIndex >= 0;
        const float edge = below ? first.bounds.y - 4.0f : last.bounds.y + last.bounds.height + 4.0f;
        const double y = visibleArea.y + edge - scrollOffset;
        ctx->PushState();
        ctx->SetLineDash(UCDashPattern({4.0, 3.0}));
        ctx->DrawLine(Point2Dd(ColumnLeft(), y), Point2Dd(ColumnLeft() + ColumnWidth(), y), style.pageBreakColor);
        ctx->PopState();
        ctx->PushState();
        FontStyle label = style.baseFont;
        label.fontSize = std::max(7.0, style.baseFont.fontSize * 0.7);
        ctx->SetFontStyle(label);
        ctx->SetTextPaint(style.pageBreakColor);
        std::string name = std::string(furnitureEdit->firstPage ? "First Page " : "")
                         + (furnitureEdit->footer ? "Footer" : "Header");
        if (furnitureEdit->noteIndex >= 0) {
            const UCRichDocument& body = *furnitureEdit->bodyEditor.GetDocument();
            const size_t note = static_cast<size_t>(furnitureEdit->noteIndex);
            const std::vector<std::string> marks = body.NoteMarks();
            const std::string mark = note < marks.size() ? marks[note] : "";
            name = (note < body.notes.size() && body.notes[note].kind == RichNote::Kind::Endnote
                        ? "Endnote " : "Footnote ") + mark;
            // The note's mark, in front of its first line.
            if (!mark.empty()) {
                const double markX = ColumnLeft() - ctx->GetTextLineWidth(mark) - 4.0;
                ctx->DrawText(mark, Point2Dd(std::max<double>(visibleArea.x, markX),
                                             visibleArea.y + first.bounds.y - scrollOffset));
            }
        }
        // At the rule's right end, on the header's side of it.
        const double textY = below ? y + 2.0 : y - label.fontSize * 1.6;
        const double textX = ColumnLeft() + ColumnWidth() - ctx->GetTextLineWidth(name);
        ctx->DrawText(name, Point2Dd(textX, textY));
        ctx->PopState();
    }
}

// ===== FOOTNOTES AND ENDNOTES =====

bool UltraCanvasRichTextEdit::InsertFootnote() { return InsertNoteOf(RichNote::Kind::Footnote); }
bool UltraCanvasRichTextEdit::InsertEndnote() { return InsertNoteOf(RichNote::Kind::Endnote); }

bool UltraCanvasRichTextEdit::InsertNoteOf(RichNote::Kind kind) {
    if (readOnly) return false;
    // A note's reference goes into the body, never into a header or a note.
    if (furnitureEdit) FinishHeaderFooterEditing();
    const int noteIndex = editor.InsertNote(kind);
    if (noteIndex < 0) return false;
    furnitureCache.clear();
    chartCache.clear();                 // the notes moved in memory
    AfterEdit();
    return EditNote(noteIndex);
}

bool UltraCanvasRichTextEdit::EditNote(int noteIndex) { return BeginNoteEditing(noteIndex); }

// ===== EDITING A TEXT FRAME'S WORDS =====

const UltraCanvasRichTextEdit::PlacedFloat* UltraCanvasRichTextEdit::EditedFramePlacement() const {
    if (!furnitureEdit || furnitureEdit->frameIndex < 0) return nullptr;
    if (furnitureEdit->frameHostBlock >= 0) return &editedInlineFrame;
    for (const PlacedFloat& placed : parkedFloats) {
        if (placed.blockIndex >= 0 && placed.frameIndex == furnitureEdit->frameIndex) return &placed;
    }
    return nullptr;
}

bool UltraCanvasRichTextEdit::InlineFrameRect(const std::vector<BlockLayout>& layouts, int frameIndex,
                                              Rect2Df& outRect, int* outBlock) const {
    for (size_t i = 0; i < layouts.size(); i++) {
        const BlockLayout& bl = layouts[i];
        if (!bl.valid) continue;
        auto find = [&](const BlockLayout& layout, float originX, float originY) {
            if (!layout.layout) return false;
            for (const BlockLayout::InlineImage& placed : layout.inlineImages) {
                if (placed.floating || placed.frameIndex != frameIndex) continue;
                const Rect2Di box = layout.layout->IndexToPos(placed.byteOffset);
                outRect = Rect2Df(bl.columnX + originX + static_cast<float>(box.x) + placed.lineOffsetX,
                                  BlockToContentY(bl, originY + static_cast<float>(box.y)) + placed.lineOffsetY,
                                  placed.width, placed.height);
                if (outBlock) *outBlock = static_cast<int>(i);
                return true;
            }
            return false;
        };
        if (find(bl, bl.textLeft, 0.0f)) return true;
        for (const auto& cell : bl.cells) {
            if (cell && find(*cell, cell->bounds.x + cell->textLeft, cell->bounds.y + cell->textTop)) return true;
        }
    }
    return false;
}

int UltraCanvasRichTextEdit::InlineFrameAt(const Point2Df& documentPoint) const {
    const UCRichDocument& document = *editor.GetDocument();
    for (size_t f = 0; f < document.frames.size(); f++) {
        if (document.frames[f].blocks.empty()) continue;      // nothing to edit in it
        Rect2Df rect;
        if (!InlineFrameRect(blockLayouts, static_cast<int>(f), rect, nullptr)) continue;
        const float x = ColumnLeft() + rect.x, y = visibleArea.y + rect.y - scrollOffset;
        if (documentPoint.x >= x && documentPoint.x <= x + rect.width
            && documentPoint.y >= y && documentPoint.y <= y + rect.height) return static_cast<int>(f);
    }
    return -1;
}

bool UltraCanvasRichTextEdit::EditFrame(int frameIndex) {
    if (readOnly) return false;
    if (furnitureEdit) {
        if (furnitureEdit->frameIndex == frameIndex) return true;
        FinishHeaderFooterEditing();
    }
    const std::shared_ptr<UCRichDocument> body = editor.GetDocument();
    if (!body || frameIndex < 0 || frameIndex >= static_cast<int>(body->frames.size())) return false;
    // Only a frame placed in the body (it has a place to be edited at):
    // floating, or standing in a line - a table nested in a cell.
    const PlacedFloat* placed = nullptr;
    for (const PlacedFloat& candidate : placedFloats) {
        if (candidate.blockIndex >= 0 && !candidate.inCell && candidate.frameIndex == frameIndex) placed = &candidate;
    }
    int hostBlock = -1;
    if (!placed) {
        Rect2Df rect;
        if (!InlineFrameRect(blockLayouts, frameIndex, rect, &hostBlock)) return false;
        editedInlineFrame = PlacedFloat{};
        editedInlineFrame.frameIndex = frameIndex;
        editedInlineFrame.blockIndex = hostBlock;
        editedInlineFrame.rect = rect;
        placed = &editedInlineFrame;
    }
    auto frameDoc = std::make_shared<UCRichDocument>();
    frameDoc->blocks = body->frames[static_cast<size_t>(frameIndex)].blocks;
    if (frameDoc->blocks.empty()) frameDoc->blocks.emplace_back();
    frameDoc->media = body->media;
    frameDoc->frames = body->frames;            // its look is drawn from the document's own
    frameDoc->page = body->page;
    frameDoc->defaultTabStopPt = body->defaultTabStopPt;
    frameDoc->letterKerning = body->letterKerning;
    frameDoc->fontLineGap = body->fontLineGap;
    frameDoc->breakAfterSlash = body->breakAfterSlash;
    frameDoc->styles = body->styles;

    auto state = std::make_unique<FurnitureEditState>();
    state->frameIndex = frameIndex;
    state->frameHostBlock = hostBlock;
    state->frameInnerWidth = std::max(8.0f, placed->rect.width - 2.0f * TextFrameInset(frameIndex));
    StartEditingPart(std::move(frameDoc), std::move(state));
    return true;
}

bool UltraCanvasRichTextEdit::BeginNoteEditing(int noteIndex) {
    if (readOnly) return false;
    if (furnitureEdit) {
        if (furnitureEdit->noteIndex == noteIndex) return true;
        FinishHeaderFooterEditing();
    }
    const std::shared_ptr<UCRichDocument> body = editor.GetDocument();
    if (!body || noteIndex < 0 || noteIndex >= static_cast<int>(body->notes.size())) return false;

    auto noteDoc = std::make_shared<UCRichDocument>();
    noteDoc->blocks = body->notes[static_cast<size_t>(noteIndex)].blocks;
    if (noteDoc->blocks.empty()) noteDoc->blocks.emplace_back();
    noteDoc->media = body->media;
    noteDoc->page = body->page;
    noteDoc->defaultTabStopPt = body->defaultTabStopPt;
    noteDoc->letterKerning = body->letterKerning;
    noteDoc->fontLineGap = body->fontLineGap;
    noteDoc->styles = body->styles;

    auto state = std::make_unique<FurnitureEditState>();
    state->noteIndex = noteIndex;
    for (const NoteArea& area : noteAreas) {
        if (area.noteIndex == noteIndex) state->pageIndex = area.page;
    }
    StartEditingPart(std::move(noteDoc), std::move(state));
    return true;
}

std::shared_ptr<UltraCanvasRichTextEdit::FurnitureLayout> UltraCanvasRichTextEdit::LayoutNote(
        IRenderContext* ctx, int noteIndex, const std::string& mark) {
    const UCRichDocument& document = *editor.GetDocument();
    if (noteIndex < 0 || noteIndex >= static_cast<int>(document.notes.size())) return nullptr;
    if (furnitureCacheWidth != ColumnWidth()) {
        furnitureCache.clear();
    chartCache.clear();
        furnitureCacheWidth = ColumnWidth();
    }
    const RichNote& note = document.notes[static_cast<size_t>(noteIndex)];
    const std::string key = "note|" + std::to_string(noteIndex) + "|" + mark + "|"
                          + std::to_string(reinterpret_cast<uintptr_t>(&note.blocks));
    auto found = furnitureCache.find(key);
    if (found != furnitureCache.end()) return found->second;

    auto layout = std::make_shared<FurnitureLayout>();
    layout->blocks = note.blocks;
    if (layout->blocks.empty()) layout->blocks.emplace_back();
    // The mark in front of the note's first line, raised, then a space.
    RichDocBlock& first = layout->blocks.front();
    const bool hasText = first.type == RichBlockType::Paragraph || first.type == RichBlockType::Heading
                      || first.type == RichBlockType::ListItem || first.type == RichBlockType::BlockQuote;
    if (!mark.empty() && hasText) {
        RichTextRun look = first.runs.empty() ? RichTextRun{} : first.runs.front();
        look.text.clear();
        look.lineBreakBefore = false;
        look.mediaIndex = -1;
        look.frameIndex = -1;
        look.math = false;
        look.code = false;
        look.linkTarget.clear();
        look.field = RichTextRun::Field::Plain;
        look.noteIndex = -1;
        look.subscript = false;
        RichTextRun raised = look;
        raised.superscript = true;
        raised.text = mark;
        look.superscript = false;
        look.text = " ";
        first.runs.insert(first.runs.begin(), {raised, look});
    }
    layout->layouts.resize(layout->blocks.size());
    float y = 0.0f;
    for (size_t i = 0; i < layout->blocks.size(); i++) {
        BlockLayout& bl = layout->layouts[i];
        BuildBlockLayout(ctx, layout->blocks, static_cast<int>(i), bl, -1);
        bl.bounds.x = bl.textLeft;
        bl.bounds.y = y;
        y += bl.bounds.height + GapAfterBlock(layout->blocks, static_cast<int>(i));
    }
    layout->height = y;
    furnitureCache[key] = layout;
    return layout;
}

bool UltraCanvasRichTextEdit::PlaceFootnotes(IRenderContext* ctx) {
    const UCRichDocument& document = *editor.GetDocument();
    std::vector<float> room(pages.size(), 0.0f);
    std::vector<std::vector<NoteArea>> perPage(pages.size());
    const std::vector<std::string> marks = document.NoteMarks();
    std::vector<bool> placed(document.notes.size(), false);

    // Where a reference sits: the middle of its line (a reference in a table
    // counts from the table's top).
    auto referenceY = [&](const UCRichDocument::NoteReference& reference) {
        const BlockLayout& bl = blockLayouts[static_cast<size_t>(reference.blockIndex)];
        if (reference.cellRow >= 0 || !bl.layout) return bl.bounds.y;
        const std::vector<RichTextRun>& runs = document.blocks[static_cast<size_t>(reference.blockIndex)].runs;
        int offset = 0;
        for (int r = 0; r <= reference.runIndex && r < static_cast<int>(runs.size()); r++) {
            offset += runs[static_cast<size_t>(r)].lineBreakBefore ? 1 : 0;
            if (r < reference.runIndex) offset += static_cast<int>(runs[static_cast<size_t>(r)].text.size());
        }
        const Rect2Di box = bl.layout->IndexToPos(offset);
        return BlockToContentY(bl, static_cast<float>(box.y) + static_cast<float>(box.height) * 0.5f);
    };
    for (const UCRichDocument::NoteReference& reference : document.NoteReferences()) {
        const size_t note = static_cast<size_t>(reference.noteIndex);
        if (placed[note] || document.notes[note].kind != RichNote::Kind::Footnote) continue;
        if (reference.blockIndex >= static_cast<int>(blockLayouts.size())) continue;
        placed[note] = true;
        NoteArea area;
        area.noteIndex = reference.noteIndex;
        area.layout = LayoutNote(ctx, reference.noteIndex, marks[note]);
        if (!area.layout) continue;
        area.page = std::clamp(PageIndexAt(referenceY(reference)), 0, static_cast<int>(pages.size()) - 1);
        perPage[static_cast<size_t>(area.page)].push_back(std::move(area));
    }
    const float ruleSpace = NoteRuleSpace();
    const float gap = Px(2.0f);
    for (size_t p = 0; p < perPage.size(); p++) {
        std::vector<NoteArea>& areas = perPage[p];
        if (areas.empty()) continue;
        float height = ruleSpace;
        for (size_t k = 0; k < areas.size(); k++) height += areas[k].layout->height + (k > 0 ? gap : 0.0f);
        // No more than two thirds of the page's text area.
        const float old = p < pageFootnoteRoom.size() ? pageFootnoteRoom[p] : 0.0f;
        const float textArea = pages[p].bodyBottom + old - pages[p].bodyTop;
        room[p] = std::min(height, textArea * 0.66f);
        float top = pages[p].bodyBottom + old - height + ruleSpace;
        for (size_t k = 0; k < areas.size(); k++) {
            areas[k].top = top;
            areas[k].ruleAbove = k == 0;
            top += areas[k].layout->height + gap;
            noteAreas.push_back(std::move(areas[k]));
        }
    }
    bool changed = room.size() != pageFootnoteRoom.size();
    for (size_t p = 0; !changed && p < room.size(); p++) changed = std::abs(room[p] - pageFootnoteRoom[p]) > 0.5f;
    pageFootnoteRoom = std::move(room);
    return changed;
}

float UltraCanvasRichTextEdit::PlaceEndnotes(IRenderContext* ctx, float y, bool footnotesToo) {
    const UCRichDocument& document = *editor.GetDocument();
    if (document.notes.empty()) return y;
    const std::vector<std::string> marks = document.NoteMarks();
    const std::vector<UCRichDocument::NoteReference> references = document.NoteReferences();
    std::vector<bool> placed(document.notes.size(), false);
    bool first = true;
    for (RichNote::Kind kind : {RichNote::Kind::Footnote, RichNote::Kind::Endnote}) {
        if (kind == RichNote::Kind::Footnote && !footnotesToo) continue;
        for (const UCRichDocument::NoteReference& reference : references) {
            const size_t note = static_cast<size_t>(reference.noteIndex);
            if (placed[note] || document.notes[note].kind != kind) continue;
            placed[note] = true;
            NoteArea area;
            area.noteIndex = reference.noteIndex;
            area.layout = LayoutNote(ctx, reference.noteIndex, marks[note]);
            if (!area.layout) continue;
            area.ruleAbove = first;
            area.top = y + (first ? NoteRuleSpace() + style.blockSpacing : Px(2.0f));
            y = area.top + area.layout->height;
            first = false;
            noteAreas.push_back(std::move(area));
        }
    }
    return y;
}

// Page view: the pages are placed, then the footnotes of each page, and -
// since their room shortens the page's text - the pages again, until the
// footnotes stay on the pages they were given room on.
float UltraCanvasRichTextEdit::PlaceBody(IRenderContext* ctx) {
    if (!pageView) return PlaceBlocksInColumn(ctx);
    pageFootnoteRoom.clear();
    float height = PlaceBlocksOnPages(ctx);
    const bool hasNotes = editor.GetDocument() && !editor.GetDocument()->notes.empty();
    if (!hasNotes) return height;
    for (int pass = 0; pass < 4; pass++) {
        const std::vector<float> before = pageFootnoteRoom;
        if (!PlaceFootnotes(ctx)) return height;
        // A reference going back and forth over a page break settles on the
        // larger room.
        if (pass >= 2) {
            for (size_t p = 0; p < pageFootnoteRoom.size() && p < before.size(); p++) {
                pageFootnoteRoom[p] = std::max(pageFootnoteRoom[p], before[p]);
            }
        }
        height = PlaceBlocksOnPages(ctx);
    }
    PlaceFootnotes(ctx);
    return height;
}

int UltraCanvasRichTextEdit::NoteAreaAt(float contentY) const {
    for (const NoteArea& area : noteAreas) {
        if (!area.layout) continue;
        if (contentY >= area.top - 2.0f && contentY < area.top + area.layout->height + 2.0f) return area.noteIndex;
    }
    return -1;
}

void UltraCanvasRichTextEdit::RenderNotes(IRenderContext* ctx) {
    const float viewTop = scrollOffset, viewBottom = scrollOffset + visibleArea.height;
    for (const NoteArea& area : noteAreas) {
        if (!area.layout) continue;
        if (area.top + area.layout->height < viewTop || area.top - NoteRuleSpace() > viewBottom) continue;
        if (area.ruleAbove) {
            // The short rule a word processor puts above the notes.
            const double y = visibleArea.y + area.top - NoteRuleSpace() * 0.5f - scrollOffset;
            const double length = std::min<double>(ColumnWidth() / 3.0, Px(144.0f));
            ctx->DrawLine(Point2Dd(ColumnLeft(), y), Point2Dd(ColumnLeft() + length, y), style.textColor);
        }
        // The note being edited is drawn live, as the blocks.
        if (IsEditingNote() && area.noteIndex == furnitureEdit->noteIndex) continue;
        RenderFurniture(ctx, *area.layout, area.top);
    }
}

// ===== COMMENTS =====

// ===== SECTIONS =====

bool UltraCanvasRichTextEdit::InsertSectionBreak(bool newPage) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    if (!editor.InsertSectionBreak(newPage)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::SetSectionColumns(int columns, float gapPt) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    if (!editor.SetSectionColumns(columns, gapPt)) return false;
    AfterEdit();
    return true;
}

// ===== TRACKED CHANGES =====

std::string UltraCanvasRichTextEdit::CurrentIsoTime() {
    const std::time_t now = std::time(nullptr);
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    char text[32];
    std::snprintf(text, sizeof(text), "%04d-%02d-%02dT%02d:%02d:%02dZ", utc.tm_year + 1900, utc.tm_mon + 1,
                  utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec);
    return text;
}

void UltraCanvasRichTextEdit::SetTrackChanges(bool enabled) {
    if (furnitureEdit) FinishHeaderFooterEditing();
    editor.SetRevisionAuthor(commentAuthor, CurrentIsoTime());
    editor.SetTrackChanges(enabled);
}

bool UltraCanvasRichTextEdit::AcceptAllChanges() {
    if (readOnly || furnitureEdit || !editor.AcceptAllChanges()) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::RejectAllChanges() {
    if (readOnly || furnitureEdit || !editor.RejectAllChanges()) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::AcceptChangeAtCaret() {
    if (readOnly || furnitureEdit || !editor.AcceptChangeAt(editor.GetCaret())) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::RejectChangeAtCaret() {
    if (readOnly || furnitureEdit || !editor.RejectChangeAt(editor.GetCaret())) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::GoToPosition(const RichDocPosition& position) {
    return GoToRange(RichDocRange(position, position));
}

bool UltraCanvasRichTextEdit::GoToRange(const RichDocRange& range) {
    if (furnitureEdit) FinishHeaderFooterEditing();
    if (range.start.blockIndex < 0 || range.end.blockIndex >= editor.GetBlockCount()) return false;
    const RichDocPosition start = editor.ClampPosition(range.start);
    const RichDocPosition end = editor.ClampPosition(range.end);
    editor.BreakUndoCoalescing();
    if (start == end) editor.SetCaret(start);
    else editor.SetSelection(start, end);
    imageSelected = false;
    caretMoved = true;
    caretToTop = true;
    AfterSelectionChange();
    return true;
}

// ===== HEADING SECTIONS =====

bool UltraCanvasRichTextEdit::AfterBodyEdit(bool changed) {
    if (!changed) return false;
    imageSelected = false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::MoveHeadingSection(int headingBlock, int beforeBlock) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    return AfterBodyEdit(editor.MoveHeadingSection(headingBlock, beforeBlock));
}

bool UltraCanvasRichTextEdit::MoveHeadingSectionUp(int headingBlock) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    return AfterBodyEdit(editor.MoveHeadingSectionUp(headingBlock));
}

bool UltraCanvasRichTextEdit::MoveHeadingSectionDown(int headingBlock) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    return AfterBodyEdit(editor.MoveHeadingSectionDown(headingBlock));
}

bool UltraCanvasRichTextEdit::ChangeHeadingSectionLevel(int headingBlock, int delta) {
    if (readOnly) return false;
    if (furnitureEdit) FinishHeaderFooterEditing();
    return AfterBodyEdit(editor.ChangeHeadingSectionLevel(headingBlock, delta));
}

// ===== OBSERVERS =====

int UltraCanvasRichTextEdit::AddDocumentObserver(std::function<void(bool documentChanged)> observer) {
    if (!observer) return 0;
    const int id = nextObserverId++;
    documentObservers.emplace_back(id, std::move(observer));
    return id;
}

void UltraCanvasRichTextEdit::RemoveDocumentObserver(int id) {
    documentObservers.erase(std::remove_if(documentObservers.begin(), documentObservers.end(),
                                           [id](const auto& entry) { return entry.first == id; }),
                            documentObservers.end());
}

void UltraCanvasRichTextEdit::NotifyDocumentObservers(bool documentChanged) {
    // A copy: a listener may add or remove one.
    const auto observers = documentObservers;
    for (const auto& entry : observers) {
        if (entry.second) entry.second(documentChanged);
    }
}

bool UltraCanvasRichTextEdit::GoToNextChange() {
    if (furnitureEdit) FinishHeaderFooterEditing();
    RichDocRange change;
    if (!editor.NextChange(editor.GetCaret(), change)) return false;
    editor.SetSelection(change.start, change.end);
    caretMoved = true;
    AfterSelectionChange();
    return true;
}

bool UltraCanvasRichTextEdit::GoToPreviousChange() {
    if (furnitureEdit) FinishHeaderFooterEditing();
    // From the start of the selection: a change just gone to is selected,
    // with the caret at its end.
    RichDocRange change;
    if (!editor.PreviousChange(editor.GetSelectionRange().start, change)) return false;
    editor.SetSelection(change.start, change.end);
    caretMoved = true;
    AfterSelectionChange();
    return true;
}

bool UltraCanvasRichTextEdit::GoToComment(int index) {
    if (furnitureEdit) FinishHeaderFooterEditing();
    RichDocRange range;
    if (!editor.CommentRange(index, range)) return false;
    editor.SetSelection(range.start, range.end);
    caretMoved = true;
    AfterSelectionChange();
    return true;
}

bool UltraCanvasRichTextEdit::GoToNextComment() {
    if (furnitureEdit) FinishHeaderFooterEditing();
    int index = -1;
    if (!editor.NextComment(editor.GetSelectionRange().start, true, index)) return false;
    return GoToComment(index);
}

bool UltraCanvasRichTextEdit::GoToPreviousComment() {
    if (furnitureEdit) FinishHeaderFooterEditing();
    int index = -1;
    if (!editor.NextComment(editor.GetSelectionRange().start, false, index)) return false;
    return GoToComment(index);
}

int UltraCanvasRichTextEdit::AddComment(const std::string& text) {
    if (readOnly) return -1;
    if (furnitureEdit) FinishHeaderFooterEditing();
    const int index = editor.AddComment(text, commentAuthor, CurrentIsoTime());
    if (index >= 0) AfterEdit();
    return index;
}

bool UltraCanvasRichTextEdit::RemoveComment(int index) {
    if (readOnly || furnitureEdit || !editor.RemoveComment(index)) return false;
    AfterEdit();
    return true;
}

bool UltraCanvasRichTextEdit::SetCommentText(int index, const std::string& text) {
    if (readOnly || !(furnitureEdit ? furnitureEdit->bodyEditor : editor).SetCommentText(index, text)) return false;
    RequestRedraw();
    return true;
}

bool UltraCanvasRichTextEdit::SetCommentResolved(int index, bool resolved) {
    if (readOnly || furnitureEdit || !editor.SetCommentResolved(index, resolved)) return false;
    // The shading goes with the comment being open.
    for (auto& bl : blockLayouts) bl.valid = false;
    layoutsDirty = true;
    RequestRedraw();
    return true;
}

void UltraCanvasRichTextEdit::SetShowComments(bool show) {
    if (showComments == show) return;
    showComments = show;
    InvalidateDocument();
}

float UltraCanvasRichTextEdit::CommentPaneLeft() const {
    return visibleArea.x + visibleArea.width * zoom + style.padding;
}

// Each comment in a box in the pane, level with the start of its text (or
// just below the box above it), joined to the text by a line.
void UltraCanvasRichTextEdit::RenderCommentPane(IRenderContext* ctx) {
    commentBoxes.clear();
    const Rect2Df bounds = TextBounds();
    const float left = CommentPaneLeft();
    const float width = style.commentPaneWidth;
    const float top = bounds.y, bottom = bounds.y + bounds.height;
    ctx->PushState();
    ctx->ClipRect(Rect2Dd(left, top, width, bounds.height));
    ctx->DrawFilledRectangle(Rect2Dd(left, top, width, bounds.height), style.commentPaneColor, 0.0f, Colors::Transparent);

    const UCRichDocument& document = *editor.GetDocument();
    const std::vector<int> caretComments = editor.CommentsAt(editor.GetCaret());
    FontStyle textFont = style.baseFont;
    textFont.fontSize = std::max(8.0, style.baseFont.fontSize * 0.85);
    FontStyle authorFont = textFont;
    authorFont.fontWeight = FontWeight::Bold;
    const float inner = width - 20.0f;
    float nextFree = top + 6.0f;
    std::vector<std::pair<Point2Dd, Point2Dd>> connectors;
    for (int index : document.ActiveComments()) {
        RichDocRange range;
        if (!editor.CommentRange(index, range)) continue;
        const Rect2Df anchor = ToElement(PositionRect(range.start));
        const RichComment& comment = document.comments[static_cast<size_t>(index)];
        auto layout = ctx->CreateTextLayout(comment.text.empty() ? " " : comment.text, false);
        layout->SetFontStyle(textFont);
        layout->SetExplicitWidth(inner);
        layout->SetWrap(TextWrap::WrapWordChar);
        const float textHeight = static_cast<float>(layout->GetLayoutExtents().logical.height);
        const float header = static_cast<float>(textFont.fontSize) * 1.5f;
        const float height = header + textHeight + 10.0f;
        const float y = std::max(anchor.y, nextFree);
        nextFree = y + height + 6.0f;
        if (y > bottom || y + height < top) continue;
        const Rect2Df box(left + 6.0f, y, width - 12.0f, height);
        const bool current = std::find(caretComments.begin(), caretComments.end(), index) != caretComments.end();
        Color border = style.commentBorderColor;
        Color text = style.textColor;
        if (comment.resolved) {
            border.a = 90;
            text = style.pageBreakColor;
        }
        // The comment the caret is in is joined to its text by a line, drawn
        // once the pane is (over the text, so outside the pane's clip).
        if (current && anchor.height > 0.0f) {
            connectors.push_back({Point2Dd(anchor.x, anchor.y + anchor.height),
                                  Point2Dd(box.x, box.y + header * 0.5f)});
        }
        ctx->DrawFilledRectangle(Rect2Dd(box.x, box.y, box.width, box.height), style.commentBoxColor,
                                 current ? 2.0f : 1.0f, border);
        ctx->PushState();
        ctx->SetFontStyle(authorFont);
        ctx->SetTextPaint(comment.resolved ? style.pageBreakColor : style.commentAuthorColor);
        std::string title = comment.author.empty() ? "Comment" : comment.author;
        if (comment.resolved) title += " (resolved)";
        ctx->DrawText(title, Point2Dd(box.x + 4.0f, box.y + 3.0f));
        ctx->PopState();
        ctx->SetTextPaint(text);
        ctx->DrawTextLayout(*layout, Point2Dd(box.x + 4.0f, box.y + header));
        commentBoxes.push_back({index, box});
    }
    ctx->PopState();
    for (const auto& [from, to] : connectors) {
        ctx->PushState();
        ctx->SetLineDash(UCDashPattern({3.0, 2.0}));
        ctx->DrawLine(from, Point2Dd(left, from.y), style.commentBorderColor);
        ctx->DrawLine(Point2Dd(left, from.y), to, style.commentBorderColor);
        ctx->PopState();
    }
}

int UltraCanvasRichTextEdit::CommentBoxAt(const Point2Di& elementPoint) const {
    if (!commentPaneShown) return -1;
    const Point2Df point(static_cast<float>(elementPoint.x), static_cast<float>(elementPoint.y));
    for (const CommentBox& box : commentBoxes) {
        if (box.rect.Contains(point)) return box.index;
    }
    return -1;
}

// ===== FONTS THE DOCUMENT NEEDS =====

bool UltraCanvasRichTextEdit::FontReport::operator==(const FontReport& other) const {
    if (missingFamilies != other.missingFamilies || missingScripts.size() != other.missingScripts.size() ||
        namedFamilies != other.namedFamilies) return false;
    for (size_t i = 0; i < missingScripts.size(); ++i) {
        const MissingScriptFont& a = missingScripts[i];
        const MissingScriptFont& b = other.missingScripts[i];
        if (a.script != b.script || a.suggestedFont != b.suggestedFont || a.characters != b.characters) return false;
    }
    return true;
}

namespace {

std::string LowerAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return std::tolower(c); });
    return text;
}

// The notice's type: the text's, a size smaller.
FontStyle FontNoticeFont(const RichTextEditStyle& style) {
    FontStyle font = style.baseFont;
    font.fontSize = std::max(9.0, style.baseFont.fontSize * 0.85);
    font.fontWeight = FontWeight::Normal;
    font.fontSlant = FontSlant::Normal;
    return font;
}

constexpr float kFontNoticePadding = 6.0f;
constexpr float kFontNoticeCloseSize = 16.0f;
constexpr int kFontNoticeMaxLines = 4;

} // namespace

void UltraCanvasRichTextEdit::RefreshFontReport() {
    fontReportDirty = false;
    fontReportDue = false;

    FontReport report;
    // The whole document, also while one part of it is edited (a header, a
    // note, a frame's words: written into it as they are typed) - the report
    // is the document's, and must not change for a double-click.
    const std::shared_ptr<UCRichDocument> document = furnitureEdit ? furnitureEdit->bodyEditor.GetDocument()
                                                                   : editor.GetDocument();
    if (document) {
        // The text by the family it is set in ("" the base font), and the
        // families the document itself names, each once.
        std::map<std::string, std::string> textByFamily;
        std::vector<std::string> named;
        auto name = [&named](const std::string& family) {
            if (family.empty()) return;
            const std::string key = LowerAscii(family);
            for (const std::string& known : named)
                if (LowerAscii(known) == key) return;
            named.push_back(family);
        };
        auto addRuns = [&](const std::vector<RichTextRun>& runs, const std::string& blockFamily) {
            for (const RichTextRun& run : runs) {
                if (run.mediaIndex >= 0 || run.math || run.text.empty()) continue;
                name(run.fontFamily);
                const std::string family = !run.fontFamily.empty() ? run.fontFamily
                                         : run.code ? style.codeFontFamily : blockFamily;
                std::string& text = textByFamily[family];
                text += run.text;
                text += '\n';
            }
        };
        auto addBlocks = [&](const std::vector<RichDocBlock>& blocks) {
            for (const RichDocBlock& block : blocks) {
                name(block.paragraphFontFamily);
                const std::string family = block.type == RichBlockType::CodeBlock ? style.codeFontFamily
                                                                                  : block.paragraphFontFamily;
                addRuns(block.runs, family);
                for (const RichTableRow& row : block.tableRows)
                    for (const RichTableCell& cell : row.cells) addRuns(cell.runs, family);
            }
        };
        addBlocks(document->blocks);
        for (const RichNote& note : document->notes) addBlocks(note.blocks);
        // A letterhead's sender block is a text frame: its words, and those
        // in a drawing's shapes, are frames of the document too.
        for (const RichTextFrame& frame : document->frames) addBlocks(frame.blocks);
        for (const RichPageFurniture* furniture : std::as_const(*document).AllFurniture()) {
            addBlocks(furniture->header);
            addBlocks(furniture->footer);
        }

        report.namedFamilies = named;
        if (!named.empty()) {
            std::vector<std::string> installed = GetInstalledFontFamilies();
            for (std::string& family : installed) family = LowerAscii(family);
            for (const std::string& family : named) {
                // Not installed, and nothing installed stands in for it by
                // name (Helvetica is Arial on Windows, as in every program),
                // nor is it a face's own name ("Segoe UI Semibold", which
                // Word writes for a weight).
                if (std::find(installed.begin(), installed.end(), LowerAscii(family)) == installed.end()
                    && FontFamilySubstitute(family).empty() && !IsInstalledFontName(family))
                    report.missingFamilies.push_back(family);
            }
        }
        for (const auto& [family, text] : textByFamily) {
            for (const MissingScriptFont& missing :
                     FindScriptsWithoutFont(text, family.empty() ? style.baseFont.fontFamily : family)) {
                auto same = std::find_if(report.missingScripts.begin(), report.missingScripts.end(),
                    [&](const MissingScriptFont& known) {
                        return known.script == missing.script && known.suggestedFont == missing.suggestedFont;
                    });
                if (same == report.missingScripts.end()) report.missingScripts.push_back(missing);
                else same->characters += missing.characters;
            }
        }
    }

    if (report == fontReport) return;
    fontReport = std::move(report);
    fontNoticeDismissed = false;      // something else is missing now
    BuildFontNoticePieces();
    RequestRedraw();
    if (onFontReportChanged) onFontReportChanged(fontReport);
}

const UltraCanvasRichTextEdit::FontReport& UltraCanvasRichTextEdit::GetFontReport() {
    if (fontReportDirty) RefreshFontReport();
    return fontReport;
}

// An edit: looked at again a second after the first edit since the last look,
// so typing does not lay the whole document out at every key.
void UltraCanvasRichTextEdit::ScheduleFontReport() {
    fontReportDirty = true;
    if (fontReportTimer != 0) return;
    auto* app = UltraCanvasApplication::GetInstance();
    std::weak_ptr<UltraCanvasUIElement> weak = weak_from_this();
    if (!app || weak.expired()) {
        fontReportDue = true;         // no timer to wait for: the next frame
        return;
    }
    fontReportTimer = app->StartTimer(1000, false, [weak](TimerId) {
        auto self = std::static_pointer_cast<UltraCanvasRichTextEdit>(weak.lock());
        if (!self) return;
        self->fontReportTimer = 0;
        self->fontReportDue = true;
        self->RequestRedraw();
    });
}

void UltraCanvasRichTextEdit::InvalidateLayout() {
    UltraCanvasUIElement::InvalidateLayout();
    fontReportDirty = true;
    fontReportDue = true;
}

void UltraCanvasRichTextEdit::SetShowFontNotice(bool show) {
    if (showFontNotice == show) return;
    showFontNotice = show;
    RequestRedraw();
}

bool UltraCanvasRichTextEdit::IsFontNoticeVisible() const {
    return showFontNotice && !fontNoticeDismissed && !printing && !fontReport.IsEmpty();
}

void UltraCanvasRichTextEdit::DismissFontNotice() {
    if (fontNoticeDismissed) return;
    fontNoticeDismissed = true;
    RequestRedraw();
}

// "Missing fonts: Chinese text needs Noto Sans SC, Arabic text needs Noto
// Sans Arabic (until then it shows as boxes). Not installed, drawn in a
// substitute: Georgia." - word by word, so it wraps; the fonts are links.
void UltraCanvasRichTextEdit::BuildFontNoticePieces() {
    fontNoticePieces.clear();
    auto words = [this](const std::string& text, bool spaceBefore = true) {
        size_t start = 0;
        while (start < text.size()) {
            size_t end = text.find(' ', start);
            if (end == std::string::npos) end = text.size();
            if (end > start) {
                fontNoticePieces.push_back({text.substr(start, end - start), {}, spaceBefore});
                spaceBefore = true;
            }
            start = end + 1;
        }
    };
    auto link = [this](const std::string& text, const std::string& url) {
        fontNoticePieces.push_back({text, url, true});
    };
    const std::vector<MissingScriptFont>& scripts = fontReport.missingScripts;
    if (!scripts.empty()) {
        words("Missing fonts:");
        for (size_t i = 0; i < scripts.size(); ++i) {
            words(scripts[i].script + " text needs");
            link(scripts[i].suggestedFont, scripts[i].downloadUrl);
            if (i + 1 < scripts.size()) words(",", false);
        }
        words("(until then it shows as boxes).");
    }
    const std::vector<std::string>& families = fontReport.missingFamilies;
    if (!families.empty()) {
        words("Not installed, drawn in a substitute:");
        for (size_t i = 0; i < families.size(); ++i) {
            link(families[i], FontDownloadUrl(families[i]));
            words(i + 1 < families.size() ? "," : ".", false);
        }
    }
    if (!fontNoticePieces.empty()) fontNoticePieces.front().spaceBefore = false;
}

float UltraCanvasRichTextEdit::LayoutFontNotice(IRenderContext* ctx) {
    fontNoticeCloseRect = Rect2Df(0, 0, 0, 0);
    if (!ctx || !IsFontNoticeVisible()) return 0.0f;
    if (fontNoticePieces.empty()) BuildFontNoticePieces();
    const Rect2Df bounds = GetLocalBounds();
    ctx->PushState();
    ctx->SetFontStyle(FontNoticeFont(style));
    const float lineHeight = static_cast<float>(ctx->GetTextDimensions("Ag", Size2Di(0, 0)).height);
    const float space = static_cast<float>(FontNoticeFont(style).fontSize) * 0.3f;
    const float left = bounds.x + 8.0f;
    const float right = bounds.x + bounds.width - 12.0f - kFontNoticeCloseSize;
    float x = left;
    float y = bounds.y + kFontNoticePadding;
    int line = 0;
    for (FontNoticePiece& piece : fontNoticePieces) {
        const float width = static_cast<float>(ctx->GetTextDimensions(piece.text, Size2Di(0, 0)).width);
        float gap = (piece.spaceBefore && x > left) ? space : 0.0f;
        if (x > left && x + gap + width > right && piece.spaceBefore) {
            x = left;
            y += lineHeight;
            gap = 0.0f;
            ++line;
        }
        // A notice longer than its lines leaves the rest out.
        if (line >= kFontNoticeMaxLines) {
            piece.rect = Rect2Df(0, 0, 0, 0);
            continue;
        }
        piece.rect = Rect2Df(x + gap, y, width, lineHeight);
        x += gap + width;
    }
    ctx->PopState();
    const int lines = std::min(line + 1, kFontNoticeMaxLines);
    const float height = 2.0f * kFontNoticePadding + lineHeight * static_cast<float>(lines);
    fontNoticeCloseRect = Rect2Df(bounds.x + bounds.width - 8.0f - kFontNoticeCloseSize,
                                  bounds.y + kFontNoticePadding + (lineHeight - kFontNoticeCloseSize) * 0.5f,
                                  kFontNoticeCloseSize, kFontNoticeCloseSize);
    return std::min(height, bounds.height * 0.5f);
}

void UltraCanvasRichTextEdit::RenderFontNotice(IRenderContext* ctx) {
    const Rect2Df bounds = GetLocalBounds();
    ctx->PushState();
    ctx->ClipRect(Rect2Dd(bounds.x, bounds.y, bounds.width, fontNoticeHeight));
    ctx->DrawFilledRectangle(Rect2Dd(bounds.x, bounds.y, bounds.width, fontNoticeHeight),
                             style.fontNoticeColor, 0.0f, Colors::Transparent);
    const double bottom = bounds.y + fontNoticeHeight - 0.5;
    ctx->DrawLine(Point2Dd(bounds.x, bottom), Point2Dd(bounds.x + bounds.width, bottom), style.fontNoticeBorderColor);
    ctx->SetFontStyle(FontNoticeFont(style));
    for (const FontNoticePiece& piece : fontNoticePieces) {
        if (piece.rect.width <= 0.0f) continue;
        const bool isLink = !piece.url.empty();
        ctx->SetTextPaint(isLink ? style.linkColor : style.fontNoticeTextColor);
        ctx->DrawText(piece.text, Point2Dd(piece.rect.x, piece.rect.y));
        if (isLink) {
            const double underline = piece.rect.y + piece.rect.height - 1.5;
            ctx->DrawLine(Point2Dd(piece.rect.x, underline),
                          Point2Dd(piece.rect.x + piece.rect.width, underline), style.linkColor);
        }
    }
    // The x that hides it.
    const Rect2Df& close = fontNoticeCloseRect;
    const float inset = 4.0f;
    ctx->SetStrokeWidth(1.5);
    ctx->DrawLine(Point2Dd(close.x + inset, close.y + inset),
                  Point2Dd(close.x + close.width - inset, close.y + close.height - inset), style.fontNoticeTextColor);
    ctx->DrawLine(Point2Dd(close.x + close.width - inset, close.y + inset),
                  Point2Dd(close.x + inset, close.y + close.height - inset), style.fontNoticeTextColor);
    ctx->PopState();
}

bool UltraCanvasRichTextEdit::FontNoticeContains(const Point2Di& elementPoint) const {
    if (fontNoticeHeight <= 0.0f) return false;
    const Rect2Df bounds = GetLocalBounds();
    return Rect2Df(bounds.x, bounds.y, bounds.width, fontNoticeHeight)
        .Contains(Point2Df(static_cast<float>(elementPoint.x), static_cast<float>(elementPoint.y)));
}

void UltraCanvasRichTextEdit::PressFontNotice(const Point2Di& elementPoint) {
    const Point2Df point(static_cast<float>(elementPoint.x), static_cast<float>(elementPoint.y));
    if (fontNoticeCloseRect.Contains(point)) {
        DismissFontNotice();
        return;
    }
    for (const FontNoticePiece& piece : fontNoticePieces) {
        if (piece.url.empty() || !piece.rect.Contains(point)) continue;
        if (!onFontLinkClicked || !onFontLinkClicked(piece.url)) OpenURL(piece.url);
        return;
    }
}

Rect2Df UltraCanvasRichTextEdit::TextBounds() const {
    Rect2Df bounds = GetLocalBounds();
    bounds.y += fontNoticeHeight;
    bounds.height = std::max(0.0f, bounds.height - fontNoticeHeight);
    return bounds;
}

// ===== PDF =====

bool UltraCanvasRichTextEdit::ExportToPdf(const std::string& utf8Path, std::string& error) {
    const RichPageSetup page = EffectivePageSetup();
    auto pdf = UltraCanvasPdfSurface::CreateForFile(utf8Path, page.widthPt, page.heightPt, error);
    if (!pdf) return false;
    if (!ExportPdfPages(*pdf, error)) return false;
    return pdf->Finish(error);
}

bool UltraCanvasRichTextEdit::ExportToPdf(std::vector<uint8_t>& pdfBytes, std::string& error) {
    const RichPageSetup page = EffectivePageSetup();
    auto pdf = UltraCanvasPdfSurface::CreateInMemory(page.widthPt, page.heightPt, error);
    if (!pdf) return false;
    if (!ExportPdfPages(*pdf, error)) return false;
    if (!pdf->Finish(error)) return false;
    pdfBytes = pdf->GetBytes();
    return true;
}

// Exported as print draws it: laid out with the PDF's own context (its text
// is measured with the fonts it is drawn with), then page after page.
bool UltraCanvasRichTextEdit::ExportPdfPages(UltraCanvasPdfSurface& pdf, std::string& error) {
    IRenderContext* ctx = pdf.GetContext();
    if (!ctx) {
        error = "The PDF has no page to draw on";
        return false;
    }
    const std::shared_ptr<UCRichDocument>& document = editor.GetDocument();
    if (document) pdf.SetMetadata(document->metadata.title, document->metadata.author, document->metadata.description);

    const int count = BeginPrintLayout(ctx);
    const float pointsPerPixel = 1.0f / kPixelsPerPoint;
    for (int index = 0; index < count; index++) {
        if (index > 0) pdf.NextPage();
        ctx->PushState();
        ctx->Scale(pointsPerPixel, pointsPerPixel);
        RenderPrintPage(ctx, index);
        ctx->PopState();
    }
    EndPrintLayout();
    return true;
}

// ===== PRINTING =====

// Lays the document out as page view does, measuring with `ctx`, in the
// output state: page view at zoom 1, no editing marks. The view state is kept
// for EndPrintLayout().
int UltraCanvasRichTextEdit::BeginPrintLayout(IRenderContext* ctx) {
    if (!ctx) return 0;
    if (furnitureEdit) FinishHeaderFooterEditing();
    if (!printing) {
        savedOutputView.pageView = pageView;
        savedOutputView.zoom = zoom;
        savedOutputView.scrollOffset = scrollOffset;
        savedOutputView.hScrollOffset = hScrollOffset;
        savedOutputView.visibleArea = visibleArea;
        // Paper is white whatever the screen's theme paints the page with
        // (a grey well, a dark sheet): and on a dark theme, whose inks are
        // light, the output takes the light style's inks.
        savedScreenStyle = style;
        const RichTextEditStyle paper;
        style.pageColor = paper.pageColor;
        style.backgroundColor = paper.backgroundColor;
        const int ink = (style.textColor.r * 299 + style.textColor.g * 587 + style.textColor.b * 114) / 1000;
        if (ink > 128) {
            style.textColor = paper.textColor;
            style.linkColor = paper.linkColor;
            style.quoteBarColor = paper.quoteBarColor;
            style.quoteTextColor = paper.quoteTextColor;
            style.codeTextColor = paper.codeTextColor;
            style.codeBackgroundColor = paper.codeBackgroundColor;
            style.codeBorderColor = paper.codeBorderColor;
            style.ruleColor = paper.ruleColor;
            style.pageBreakColor = paper.pageBreakColor;
            style.listMarkerColor = paper.listMarkerColor;
            style.tableBorderColor = paper.tableBorderColor;
            style.tableGuideColor = paper.tableGuideColor;
            style.imagePlaceholderColor = paper.imagePlaceholderColor;
            style.borderColor = paper.borderColor;
        }
    }

    printing = true;
    pageView = true;
    zoom = 1.0f;
    hScrollOffset = 0.0f;
    RecalculateVisibleArea();
    // Tall enough that no block of a page is culled while it is drawn.
    const RichPageSetup page = EffectivePageSetup();
    visibleArea.height = std::max(visibleArea.height, Px(page.heightPt) + 2.0f * style.pageGap);
    blockLayouts.clear();
    furnitureCache.clear();
    chartCache.clear();
    layoutsDirty = true;
    EnsureLayouts(ctx);
    return static_cast<int>(pages.size());
}

// One page of the print layout, its top-left corner at the context's origin.
void UltraCanvasRichTextEdit::RenderPrintPage(IRenderContext* ctx, int pageIndex) {
    if (!ctx || !printing || pageIndex < 0 || pageIndex >= static_cast<int>(pages.size())) return;
    const PageFrame frame = pages[static_cast<size_t>(pageIndex)];
    const float savedScroll = scrollOffset;
    scrollOffset = frame.top;
    ctx->PushState();
    // The page's top-left corner to the context's origin.
    ctx->Translate(-(visibleArea.x + pageLeftX), -visibleArea.y);
    ctx->ClipRect(Rect2Dd(visibleArea.x + pageLeftX, visibleArea.y, pageWidthPx, pageHeightPx));
    const std::vector<PageFrame> onePage{frame};
    std::vector<PageFrame> allPages;
    allPages.swap(pages);
    pages = onePage;
    RenderPages(ctx);
    pages.swap(allPages);
    DrawFloats(ctx, true);
    const float top = frame.top, bottom = frame.top + pageHeightPx;
    for (int i = 0; i < static_cast<int>(blockLayouts.size()); i++) {
        const BlockLayout& bl = blockLayouts[static_cast<size_t>(i)];
        if (BlockVisualBottom(bl) < top) continue;
        if (bl.bounds.y > bottom) break;
        RenderBlock(ctx, i, bl);
    }
    DrawFloats(ctx, false);
    RenderNotes(ctx);
    ctx->PopState();
    scrollOffset = savedScroll;
}

// Back to the screen: its own context lays everything out again.
void UltraCanvasRichTextEdit::EndPrintLayout() {
    if (!printing) return;
    printing = false;
    style = savedScreenStyle;
    pageView = savedOutputView.pageView;
    zoom = savedOutputView.zoom;
    scrollOffset = savedOutputView.scrollOffset;
    hScrollOffset = savedOutputView.hScrollOffset;
    visibleArea = savedOutputView.visibleArea;
    visibleAreaDirty = true;
    pages.clear();
    InvalidateDocument();
}


// ===== THE THEME =====
RichTextEditStyle RichTextEditStyle::FromTheme(const UltraCanvasTheme& theme, const RichTextEditStyle& base) {
    RichTextEditStyle s = base;
    const ThemeRoles& r = theme.roles;
    s.textColor = r.ink;
    s.backgroundColor = r.well;
    s.selectionColor = r.accentSoft;
    s.cursorColor = r.ink;
    s.linkColor = r.accent;
    s.quoteBarColor = r.lineStrong;
    s.quoteTextColor = r.inkMuted;
    s.codeTextColor = r.ink;
    s.codeBackgroundColor = r.panel;
    s.codeBorderColor = r.line;
    s.ruleColor = r.lineStrong;
    s.pageBreakColor = r.inkFaint;
    s.listMarkerColor = r.inkMuted;
    s.tableBorderColor = r.lineStrong;
    s.tableGuideColor = r.line;
    s.imagePlaceholderColor = r.inkFaint;
    s.borderColor = r.lineStrong;
    // Page view: the paper is the lighter of the well and the panel (white in
    // the light theme, as on paper), the desk a shade darker than the panel so
    // the page stands out on it - in the light theme a mid-light grey, in a
    // dark one darker still. A theme may set either through the element's own
    // roles ("rich-text.page", "rich-text.desk").
    const bool wellLighter = UltraCanvasTheme::Luminance(r.well) > UltraCanvasTheme::Luminance(r.panel);
    const Color paper = wellLighter ? r.well : r.panel;
    const bool darkTheme = UltraCanvasTheme::Luminance(r.panel) < 0.18;
    auto shade = [](const Color& c, float by) {
        return Color(static_cast<uint8_t>(c.r * (1.0f - by)), static_cast<uint8_t>(c.g * (1.0f - by)),
                     static_cast<uint8_t>(c.b * (1.0f - by)), c.a);
    };
    s.pageColor = theme.Role("rich-text.page", paper);
    s.deskColor = theme.Role("rich-text.desk", shade(r.panel, darkTheme ? 0.35f : 0.12f));
    s.pageMarginGuideColor = r.line;
    return s;
}
} // namespace UltraCanvas
