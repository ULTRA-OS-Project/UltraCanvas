// core/UltraCanvasRichDocumentEditor.cpp
// The editing core over UCRichDocument. See UltraCanvasRichDocumentEditor.h
// for the position model and the undo strategy.
//
// A block's text is the concatenation of its runs, with one '\n' byte
// contributed by every run carrying lineBreakBefore (a hard break inside the
// paragraph). That byte belongs to the run it precedes, so a run's byte span
// is [start, start + (lineBreakBefore ? 1 : 0) + text.size()).
//
// Version: 1.15.0 - Set/GetTableProperties: a line's width and colour, a cell's padding and alignment
//                   change only where that property was changed (the mixed flags); a Word table's frame
//                   and inner lines, its cells' own paddings, survive the header row turned on
// Version: 1.14.1 - CorrectWord keeps the formatting of each of two words
// Version: 1.14.0 - CorrectWord; Undo and Redo report an automatic correction
// Version: 1.13.0 - table lines and looks: CellsOfScope, GetCellBorders, SetCellBorders, RestyleCellBorders,
//                   Get / SetCellShading of a scope, RichTableDesigns, ApplyTableDesign, InsertTable with a
//                   design, SetTableColumnWidths; SetTableProperties shows a header row; rows and columns
//                   added or deleted at a table's edge keep its frame; SetListMarker's whole list level
// Version: 1.12.0 - GetFrameIndexAt, FindFrame, GetChart, SetChart: a frame's chart changed in one undo step
//                   (the frame recorded in it)
// Version: 1.11.0 - Get/SetTableProperties: the borders' line style (RichTableProperties::borderStyle, mixed
//                   when the lines differ; set with the style as read, each line keeps its own)
// Version: 1.10.0 - bold in a heading as it is drawn: GetFormatState reads a heading's text as bold
//                  unless notBold, and bold off there sets it notBold (regular)
// Version: 1.9.0 - RichCharFormatDelta::setNotBold; bold on, or clearing the formatting, clears notBold
// Version: 1.8.0 - GetEffectiveParagraphFormat, GetListMarker / SetListMarker / EndList, GetCellShading / SetCellShading;
//                  SplitTableCell fills every slot it frees (cells after the span no longer slide into them)
// Version: 1.7.0 - heading sections: HeadingSectionEnd, SiblingHeading, MoveHeadingSection (up / down),
//                  ChangeHeadingSectionLevel
// Version: 1.6.0 - SetParagraphFormat, SetPageSetup (the page in the undo step), SetTableProperties,
//                  SetImageWrap / GetImageWrap, PreviousChange, NextComment
// Version: 1.5.0 - InsertChart: a chart frame in the line at the caret
// Version: 1.4.0 - SetFloatOffset; text frames and drawings are addressed like pictures, and
//                  a resized drawing keeps the size its shapes were drawn for
// Version: 1.3.0 - letter spacing: a delta sets a run's own, the format state reports it, a
//                  changed character style restyles it
// Version: 1.2.1 - RunsText is UCRichDocument::ConcatenateRunText (one definition of
//                  the text positions index into)
// Version: 1.2.0
// Author: UltraCanvas Framework

#include "UltraCanvasRichDocumentEditor.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace UltraCanvas {

namespace {

// A list item that moved to another level (or changed between bullets and
// numbers) takes that level's label format from the same list - the nearest
// item of that level and kind above it, else below it - so "a)" items stay
// "a)" when one more joins them. With no such item the view's default applies.
void AdoptListLevelFormat(std::vector<RichDocBlock>& blocks, size_t index) {
    RichDocBlock& item = blocks[index];
    auto matches = [&](const RichDocBlock& other) {
        return other.listLevel == item.listLevel && other.orderedList == item.orderedList;
    };
    const RichDocBlock* model = nullptr;
    for (size_t i = index; i-- > 0 && blocks[i].type == RichBlockType::ListItem;) {
        if (matches(blocks[i])) { model = &blocks[i]; break; }
    }
    for (size_t i = index + 1; !model && i < blocks.size() && blocks[i].type == RichBlockType::ListItem; ++i) {
        if (matches(blocks[i])) model = &blocks[i];
    }
    item.numberFormat = model ? model->numberFormat : RichNumberFormat::Decimal;
    item.numberTemplate = model ? model->numberTemplate : std::string();
    item.bulletText = model ? model->bulletText : std::string();
}

bool IsContinuationByte(unsigned char c) { return (c & 0xC0) == 0x80; }

// Word characters for double-click and Ctrl+Arrow. Every byte above ASCII
// counts as a word byte, so accented and CJK text behaves like a word rather
// than like punctuation.
bool IsWordByte(unsigned char c) {
    if (c >= 0x80) return true;
    return std::isalnum(c) != 0 || c == '_';
}

// A heading is bold of its own (RichTextRun::notBold): its text is bold
// unless a run says it is regular.
bool IsBoldParagraph(const RichDocBlock& block) {
    return block.type == RichBlockType::Heading;
}

bool RunLooksBold(const RichTextRun& run, bool boldParagraph) {
    return run.bold || (boldParagraph && !run.notBold);
}

// Bold off in a heading sets its text regular: plain bold off would leave it
// as bold as the heading. A delta that says what notBold is (clearing the
// formatting, a copied format) is left as it is.
RichCharFormatDelta DeltaForParagraph(const RichCharFormatDelta& delta, bool boldParagraph) {
    if (!boldParagraph || !delta.setBold || delta.bold || delta.setNotBold) return delta;
    RichCharFormatDelta regular = delta;
    regular.setNotBold = regular.notBold = true;
    return regular;
}

bool IsTextBlockType(RichBlockType type) {
    switch (type) {
        case RichBlockType::Paragraph:
        case RichBlockType::Heading:
        case RichBlockType::ListItem:
        case RichBlockType::CodeBlock:
        case RichBlockType::BlockQuote:
        case RichBlockType::MathBlock:
            return true;
        default:
            return false;   // Table, Image, HorizontalRule, PageBreak
    }
}

// A block's style id as the style system reads it: none is Normal, and a
// heading that names none is its level's heading style.
std::string EffectiveStyleId(const RichDocBlock& block) {
    if (!block.styleId.empty()) return block.styleId;
    if (block.type == RichBlockType::Heading) return "Heading" + std::to_string(std::clamp(block.headingLevel, 1, 6));
    return "Normal";
}

// Byte length a run contributes to its block's text.
int RunSpan(const RichTextRun& run) {
    return (run.lineBreakBefore ? 1 : 0) + static_cast<int>(run.text.size());
}

// Clears what makes a run an object rather than formatted text: a picture's
// media, a field's kind.
void StripObjectIdentity(RichTextRun& run) {
    run.mediaIndex = -1;
    run.imageWidthPt = run.imageHeightPt = 0.0f;
    run.imageAltText.clear();
    run.field = RichTextRun::Field::Plain;
    run.fieldArgument.clear();
    run.change = RichTextRun::Change::Unchanged;
    run.revision = -1;
    // A note mark is raised because it is a mark; the text next to it is not.
    if (run.noteIndex >= 0) run.superscript = false;
    run.noteIndex = -1;
}

} // namespace

// ===== RichCharFormatDelta =====

void RichCharFormatDelta::ApplyTo(RichTextRun& run) const {
    if (setBold) {
        run.bold = bold;
        if (bold) run.notBold = false;   // made bold: no longer a regular word
    }
    if (setNotBold)       run.notBold = notBold;
    if (setItalic)        run.italic = italic;
    if (setUnderline)     run.underline = underline;
    if (setStrikethrough) run.strikethrough = strikethrough;
    if (setCode)          run.code = code;
    if (setSubscript) {
        run.subscript = subscript;
        if (subscript) run.superscript = false;
    }
    if (setSuperscript) {
        run.superscript = superscript;
        if (superscript) run.subscript = false;
    }
    if (setFontFamily) run.fontFamily = fontFamily;
    if (setFontSize)   run.fontSizePt = fontSizePt;
    if (setColor)      run.color = color;
    if (setHighlight)  run.highlightColor = highlightColor;
    if (setLetterSpacing) run.letterSpacingPt = letterSpacingPt;
    if (setLink)       run.linkTarget = linkTarget;
    if (addComment >= 0 && std::find(run.commentIds.begin(), run.commentIds.end(), addComment) == run.commentIds.end()) {
        run.commentIds.push_back(addComment);
    }
    if (removeComment >= 0) {
        run.commentIds.erase(std::remove(run.commentIds.begin(), run.commentIds.end(), removeComment),
                             run.commentIds.end());
    }
}

// ===== UTF-8 HELPERS =====

int UCRichDocumentEditor::NextCharOffset(const std::string& text, int byteOffset) {
    int n = static_cast<int>(text.size());
    if (byteOffset >= n) return n;
    int i = byteOffset + 1;
    while (i < n && IsContinuationByte(static_cast<unsigned char>(text[i]))) i++;
    return i;
}

int UCRichDocumentEditor::PreviousCharOffset(const std::string& text, int byteOffset) {
    if (byteOffset <= 0) return 0;
    int i = std::min(byteOffset, static_cast<int>(text.size())) - 1;
    while (i > 0 && IsContinuationByte(static_cast<unsigned char>(text[i]))) i--;
    return i;
}

int UCRichDocumentEditor::SnapToCharStart(const std::string& text, int byteOffset) {
    int n = static_cast<int>(text.size());
    if (byteOffset <= 0) return 0;
    if (byteOffset >= n) return n;
    int i = byteOffset;
    while (i > 0 && IsContinuationByte(static_cast<unsigned char>(text[i]))) i--;
    return i;
}

// ===== RUN PLUMBING =====

std::string UCRichDocumentEditor::RunsText(const std::vector<RichTextRun>& runs) {
    return UCRichDocument::ConcatenateRunText(runs);
}

int UCRichDocumentEditor::SplitRunAt(std::vector<RichTextRun>& runs, int byteOffset) {
    if (byteOffset <= 0) return 0;
    int pos = 0;
    for (size_t i = 0; i < runs.size(); i++) {
        int span = RunSpan(runs[i]);
        if (byteOffset == pos) return static_cast<int>(i);
        if (byteOffset < pos + span) {
            // Inside this run. Offset 0 of a break-carrying run sits before the
            // '\n', which is the boundary handled above, so `local` >= 1 there.
            int local = byteOffset - pos;
            int textLocal = runs[i].lineBreakBefore ? local - 1 : local;
            textLocal = std::max(0, std::min(textLocal, static_cast<int>(runs[i].text.size())));

            RichTextRun tail = runs[i];
            tail.text = runs[i].text.substr(static_cast<size_t>(textLocal));
            tail.lineBreakBefore = false;
            runs[i].text = runs[i].text.substr(0, static_cast<size_t>(textLocal));
            runs.insert(runs.begin() + static_cast<long>(i) + 1, tail);
            return static_cast<int>(i) + 1;
        }
        pos += span;
    }
    return static_cast<int>(runs.size());
}

void UCRichDocumentEditor::CoalesceRuns(std::vector<RichTextRun>& runs) {
    // Drop empty runs that carry nothing at all (an empty run with a break
    // still contributes its '\n' and must survive).
    for (size_t i = runs.size(); i-- > 0;) {
        if (runs[i].text.empty() && !runs[i].lineBreakBefore && runs.size() > 1) {
            runs.erase(runs.begin() + static_cast<long>(i));
        }
    }
    for (size_t i = 0; i + 1 < runs.size();) {
        // A break on the following run is a real boundary; merging would move
        // the '\n', so only break-free neighbours merge.
        if (!runs[i + 1].lineBreakBefore && runs[i].HasSameFormatting(runs[i + 1])) {
            runs[i].text += runs[i + 1].text;
            runs.erase(runs.begin() + static_cast<long>(i) + 1);
        } else {
            i++;
        }
    }
}

void UCRichDocumentEditor::EraseRunRange(std::vector<RichTextRun>& runs, int startByte, int endByte) {
    if (endByte <= startByte) return;
    // Split at the START first: splitting at the end first would leave that
    // index stale the moment the start split inserts a run before it. The end
    // split lands at or after the start boundary, so it cannot move startIdx.
    int startIdx = SplitRunAt(runs, startByte);
    int endIdx = SplitRunAt(runs, endByte);
    startIdx = std::min(startIdx, static_cast<int>(runs.size()));
    endIdx = std::min(std::max(endIdx, startIdx), static_cast<int>(runs.size()));
    runs.erase(runs.begin() + startIdx, runs.begin() + endIdx);
    CoalesceRuns(runs);
}

const RichTextRun* UCRichDocumentEditor::RunAtOffset(const std::vector<RichTextRun>& runs,
                                                     int byteOffset) {
    if (runs.empty()) return nullptr;
    int pos = 0;
    const RichTextRun* previous = nullptr;
    for (const auto& run : runs) {
        int span = RunSpan(run);
        if (byteOffset < pos + span) {
            // At a run boundary the caret inherits the run to its left, which
            // is what continuing to type after a bold word should do.
            if (byteOffset == pos && previous) return previous;
            return &run;
        }
        if (span > 0) previous = &run;
        pos += span;
    }
    return previous ? previous : &runs.back();
}

void UCRichDocumentEditor::InsertIntoRuns(std::vector<RichTextRun>& runs, int byteOffset,
                                          const std::string& text, const RichTextRun* format,
                                          bool lineBreakBefore) {
    RichTextRun inserted;
    if (format) {
        inserted = *format;
    } else if (const RichTextRun* source = RunAtOffset(runs, byteOffset)) {
        inserted = *source;
        // Typed text takes its neighbour's formatting, not what it IS: text
        // typed after a picture is not a picture, and after a page number
        // field it is not part of the number (which the next layout would
        // overwrite).
        StripObjectIdentity(inserted);
    }
    inserted.text = text;
    inserted.lineBreakBefore = lineBreakBefore;
    // Typed text is a change of its own, or none - never its neighbour's.
    if (trackChanges) {
        inserted.change = RichTextRun::Change::Inserted;
        inserted.revision = CurrentRevision();
    } else {
        inserted.change = RichTextRun::Change::Unchanged;
        inserted.revision = -1;
    }

    int idx = SplitRunAt(runs, byteOffset);
    idx = std::min(idx, static_cast<int>(runs.size()));
    runs.insert(runs.begin() + idx, inserted);
    CoalesceRuns(runs);
}

std::vector<RichTextRun> UCRichDocumentEditor::SliceRuns(const std::vector<RichTextRun>& runs,
                                                         int startByte, int endByte) {
    std::vector<RichTextRun> copy = runs;
    int total = static_cast<int>(RunsText(copy).size());
    startByte = std::max(0, std::min(startByte, total));
    endByte = std::max(startByte, std::min(endByte, total));
    EraseRunRange(copy, endByte, total);
    EraseRunRange(copy, 0, startByte);
    if (!copy.empty()) copy.front().lineBreakBefore = false;
    return copy;
}

// ===== EDIT SCOPE =====

UCRichDocumentEditor::EditScope::EditScope(UCRichDocumentEditor& e, int first, int count,
                                           bool isTyping)
    : ed(e), typing(isTyping) {
    int total = static_cast<int>(ed.doc->blocks.size());
    firstBlock = std::max(0, std::min(first, total));
    int span = std::max(0, std::min(count, total - firstBlock));
    tailCount = total - firstBlock - span;
    before.assign(ed.doc->blocks.begin() + firstBlock,
                  ed.doc->blocks.begin() + firstBlock + span);
    caretBefore = ed.caret;
    anchorBefore = ed.anchor;
}

UCRichDocumentEditor::EditScope::~EditScope() {
    int total = static_cast<int>(ed.doc->blocks.size());
    int newCount = std::max(0, std::min(total - firstBlock - tailCount, total - firstBlock));

    UndoStep step;
    step.firstBlock = firstBlock;
    step.before = std::move(before);
    step.after.assign(ed.doc->blocks.begin() + firstBlock,
                      ed.doc->blocks.begin() + firstBlock + newCount);
    step.caretBefore = caretBefore;
    step.anchorBefore = anchorBefore;
    step.caretAfter = ed.caret;
    step.anchorAfter = ed.anchor;
    step.typing = typing;
    if (captureStyles) {
        step.stylesChanged = true;
        step.stylesBefore = std::move(stylesBefore);
        step.stylesAfter = ed.doc->styles;
    }
    if (capturePage) {
        step.pageChanged = true;
        step.pageBefore = pageBefore;
        step.pageAfter = ed.doc->page;
    }
    if (captureFrame >= 0 && captureFrame < static_cast<int>(ed.doc->frames.size())) {
        step.frameChanged = captureFrame;
        step.frameBefore = std::move(frameBefore);
        step.frameAfter = ed.doc->frames[static_cast<size_t>(captureFrame)];
    }
    ed.CommitStep(std::move(step));
}

// ===== CONSTRUCTION =====

UCRichDocumentEditor::UCRichDocumentEditor() {
    SetDocument(nullptr);
}

UCRichDocumentEditor::UCRichDocumentEditor(std::shared_ptr<UCRichDocument> document) {
    SetDocument(std::move(document));
}

void UCRichDocumentEditor::SetDocument(std::shared_ptr<UCRichDocument> document) {
    doc = document ? std::move(document) : std::make_shared<UCRichDocument>();
    EnsureNotEmpty();
    caret = DocumentStart();
    anchor = caret;
    undoStack.clear();
    redoStack.clear();
    coalescing = false;
    pendingFormatValid = false;
    modified = false;
    NotifyChanged();
    NotifySelectionChanged();
}

void UCRichDocumentEditor::EnsureNotEmpty() {
    if (doc->blocks.empty()) {
        RichDocBlock block;
        block.type = RichBlockType::Paragraph;
        doc->blocks.push_back(block);
    }
}

// ===== BLOCK TEXT =====

// ===== TEXT CONTAINERS =====

const std::vector<RichTextRun>* UCRichDocumentEditor::RunsAt(const RichDocPosition& pos) const {
    if (pos.blockIndex < 0 || pos.blockIndex >= GetBlockCount()) return nullptr;
    const RichDocBlock& block = doc->blocks[static_cast<size_t>(pos.blockIndex)];

    if (!pos.InCell()) {
        return IsTextBlockType(block.type) ? &block.runs : nullptr;
    }
    if (block.type != RichBlockType::Table) return nullptr;
    if (pos.cellRow >= static_cast<int>(block.tableRows.size())) return nullptr;
    const RichTableRow& row = block.tableRows[static_cast<size_t>(pos.cellRow)];
    if (pos.cellColumn >= static_cast<int>(row.cells.size())) return nullptr;
    return &row.cells[static_cast<size_t>(pos.cellColumn)].runs;
}

std::vector<RichTextRun>* UCRichDocumentEditor::MutableRunsAt(const RichDocPosition& pos) {
    // Same lookup; const_cast keeps the two in step rather than duplicating the
    // bounds checks, which is where a divergence would hurt.
    return const_cast<std::vector<RichTextRun>*>(
        static_cast<const UCRichDocumentEditor*>(this)->RunsAt(pos));
}

std::string UCRichDocumentEditor::TextAt(const RichDocPosition& pos) const {
    const std::vector<RichTextRun>* runs = RunsAt(pos);
    return runs ? RunsText(*runs) : std::string();
}

int UCRichDocumentEditor::TextLengthAt(const RichDocPosition& pos) const {
    return static_cast<int>(TextAt(pos).size());
}

bool UCRichDocumentEditor::IsTextContainer(const RichDocPosition& pos) const {
    return RunsAt(pos) != nullptr;
}

RichDocPosition UCRichDocumentEditor::ContainerStart(const RichDocPosition& pos) const {
    RichDocPosition out = pos;
    out.byteOffset = 0;
    return out;
}

RichDocPosition UCRichDocumentEditor::ContainerEnd(const RichDocPosition& pos) const {
    RichDocPosition out = pos;
    out.byteOffset = TextLengthAt(pos);
    return out;
}

int UCRichDocumentEditor::TableRowCount(int blockIndex) const {
    if (blockIndex < 0 || blockIndex >= GetBlockCount()) return 0;
    const RichDocBlock& block = doc->blocks[static_cast<size_t>(blockIndex)];
    if (block.type != RichBlockType::Table) return 0;
    return static_cast<int>(block.tableRows.size());
}

int UCRichDocumentEditor::TableColumnCount(int blockIndex, int row) const {
    if (row < 0 || row >= TableRowCount(blockIndex)) return 0;
    const RichDocBlock& block = doc->blocks[static_cast<size_t>(blockIndex)];
    return static_cast<int>(block.tableRows[static_cast<size_t>(row)].cells.size());
}

// The first container of a block: a table opens at its top-left cell, anything
// else is its own runs. Returns false for a block with no editable text at all
// (an image, a rule, a page break, or a table with no cells).
static bool FirstContainerOfBlock(const UCRichDocumentEditor& editor, int blockIndex,
                                  RichDocPosition& out) {
    if (blockIndex < 0 || blockIndex >= editor.GetBlockCount()) return false;
    const RichDocBlock& block = editor.GetBlock(blockIndex);
    if (block.type == RichBlockType::Table) {
        for (int r = 0; r < editor.TableRowCount(blockIndex); r++) {
            if (editor.TableColumnCount(blockIndex, r) > 0) {
                out = RichDocPosition(blockIndex, r, 0, 0);
                return true;
            }
        }
        return false;
    }
    RichDocPosition candidate(blockIndex, 0);
    if (!editor.IsTextContainer(candidate)) return false;
    out = candidate;
    return true;
}

static bool LastContainerOfBlock(const UCRichDocumentEditor& editor, int blockIndex,
                                 RichDocPosition& out) {
    if (blockIndex < 0 || blockIndex >= editor.GetBlockCount()) return false;
    const RichDocBlock& block = editor.GetBlock(blockIndex);
    if (block.type == RichBlockType::Table) {
        for (int r = editor.TableRowCount(blockIndex) - 1; r >= 0; r--) {
            const int columns = editor.TableColumnCount(blockIndex, r);
            if (columns > 0) {
                out = RichDocPosition(blockIndex, r, columns - 1, 0);
                return true;
            }
        }
        return false;
    }
    RichDocPosition candidate(blockIndex, 0);
    if (!editor.IsTextContainer(candidate)) return false;
    out = candidate;
    return true;
}

std::vector<RichDocPosition> UCRichDocumentEditor::AllContainers() const {
    std::vector<RichDocPosition> out;
    RichDocPosition pos;
    if (!FirstContainerOfBlock(*this, 0, pos)) {
        // The first block holds no text; NextContainer finds the first that does.
        pos = RichDocPosition(0, 0);
        if (!IsTextContainer(pos) && !NextContainer(pos)) return out;
        if (!IsTextContainer(pos)) return out;
    }
    out.push_back(pos);
    while (NextContainer(pos)) out.push_back(pos);
    return out;
}

void UCRichDocumentEditor::ForEachContainer(
        const std::function<void(const RichDocPosition&)>& fn) const {
    for (const RichDocPosition& container : AllContainers()) fn(container);
}

bool UCRichDocumentEditor::NextContainer(RichDocPosition& pos) const {
    // Inside a table: along the row, then down to the next row's first cell.
    if (pos.InCell()) {
        const int columns = TableColumnCount(pos.blockIndex, pos.cellRow);
        if (pos.cellColumn + 1 < columns) {
            pos = RichDocPosition(pos.blockIndex, pos.cellRow, pos.cellColumn + 1, 0);
            return true;
        }
        for (int r = pos.cellRow + 1; r < TableRowCount(pos.blockIndex); r++) {
            if (TableColumnCount(pos.blockIndex, r) > 0) {
                pos = RichDocPosition(pos.blockIndex, r, 0, 0);
                return true;
            }
        }
    }
    // Otherwise (or falling out of the last cell): the next block that holds text.
    for (int b = pos.blockIndex + 1; b < GetBlockCount(); b++) {
        RichDocPosition first;
        if (FirstContainerOfBlock(*this, b, first)) {
            pos = first;
            return true;
        }
    }
    return false;
}

bool UCRichDocumentEditor::PreviousContainer(RichDocPosition& pos) const {
    if (pos.InCell()) {
        if (pos.cellColumn > 0) {
            pos = RichDocPosition(pos.blockIndex, pos.cellRow, pos.cellColumn - 1, 0);
            return true;
        }
        for (int r = pos.cellRow - 1; r >= 0; r--) {
            const int columns = TableColumnCount(pos.blockIndex, r);
            if (columns > 0) {
                pos = RichDocPosition(pos.blockIndex, r, columns - 1, 0);
                return true;
            }
        }
    }
    for (int b = pos.blockIndex - 1; b >= 0; b--) {
        RichDocPosition last;
        if (LastContainerOfBlock(*this, b, last)) {
            pos = last;
            return true;
        }
    }
    return false;
}

std::string UCRichDocumentEditor::BlockText(int blockIndex) const {
    if (blockIndex < 0 || blockIndex >= GetBlockCount()) return {};
    const RichDocBlock& block = doc->blocks[blockIndex];
    if (!IsTextBlockType(block.type)) return {};
    return RunsText(block.runs);
}

int UCRichDocumentEditor::BlockTextLength(int blockIndex) const {
    return static_cast<int>(BlockText(blockIndex).size());
}

bool UCRichDocumentEditor::IsTextBlock(int blockIndex) const {
    if (blockIndex < 0 || blockIndex >= GetBlockCount()) return false;
    return IsTextBlockType(doc->blocks[blockIndex].type);
}

// ===== CARET AND SELECTION =====

RichDocPosition UCRichDocumentEditor::ClampPosition(const RichDocPosition& pos) const {
    RichDocPosition out = pos;
    int blockCount = GetBlockCount();
    out.blockIndex = std::max(0, std::min(out.blockIndex, blockCount - 1));

    // Cell coordinates that no longer address a cell (the block changed type,
    // or rows were removed) fall back to the block's own runs rather than
    // leaving the caret pointing at nothing.
    if (out.InCell() && !IsTextContainer(out)) {
        out.cellRow = -1;
        out.cellColumn = -1;
    }

    std::string text = TextAt(out);
    out.byteOffset = std::max(0, std::min(out.byteOffset, static_cast<int>(text.size())));
    out.byteOffset = SnapToCharStart(text, out.byteOffset);
    return out;
}

// Shapes the moving end of a selection so the range is one an edit can honour.
// Text between two cells cannot be deleted - cells are not joined by it - so:
// - both ends in cells of one table: kept, and the selection is a block of
//   cells (see HasCellSelection);
// - from a cell out of its table: held at the table's first or last cell, a
//   cell selection reaching the table's edge;
// - from outside a table into it: the table is taken whole, the end moving
//   past it (or, travelling back towards the anchor, before it).
RichDocPosition UCRichDocumentEditor::ClampToAnchorContainer(const RichDocPosition& pos) const {
    if (pos.SameContainer(anchor)) return pos;
    if (!pos.InCell() && !anchor.InCell()) return pos;    // ordinary block selection
    if (pos.InCell() && anchor.InCell() && pos.blockIndex == anchor.blockIndex) return pos;

    if (anchor.InCell()) {
        RichDocPosition edge;
        const bool forward = anchor < pos;
        if (forward ? LastContainerOfBlock(*this, anchor.blockIndex, edge)
                    : FirstContainerOfBlock(*this, anchor.blockIndex, edge)) {
            return forward ? ContainerEnd(edge) : ContainerStart(edge);
        }
        return anchor;
    }

    // The anchor is outside the table the moving end reached.
    const int table = pos.blockIndex;
    const bool anchorBefore = anchor.blockIndex < table;
    // Coming back towards the anchor from the far side of the table stops
    // short of it; otherwise the table is included.
    const bool retreating = anchorBefore ? caret.blockIndex > table : caret.blockIndex < table;
    auto afterTable = [&]() {
        // The first container past the table's last cell.
        RichDocPosition probe;
        if (LastContainerOfBlock(*this, table, probe) && NextContainer(probe) && probe.blockIndex != table) {
            return probe;
        }
        return RichDocPosition(table, 0);
    };
    auto beforeTable = [&]() {
        RichDocPosition first;
        if (FirstContainerOfBlock(*this, table, first)) {
            RichDocPosition previous = first;
            if (PreviousContainer(previous) && previous.blockIndex != table) return ContainerEnd(previous);
        }
        return RichDocPosition(table, 0);
    };
    if (anchorBefore) return retreating ? beforeTable() : afterTable();
    return retreating ? afterTable() : beforeTable();
}

// ===== CELL SELECTION =====

bool UCRichDocumentEditor::CellRectBetween(const RichDocPosition& a, const RichDocPosition& b,
                                           int& top, int& left, int& bottom, int& right) const {
    if (!a.InCell() || !b.InCell() || a.blockIndex != b.blockIndex || a.SameContainer(b)) return false;
    if (a.blockIndex < 0 || a.blockIndex >= GetBlockCount()) return false;
    const RichDocBlock& table = doc->blocks[static_cast<size_t>(a.blockIndex)];
    const RichTableGrid grid = BuildTableGrid(table);
    int aRow = 0, aColumn = 0, bRow = 0, bColumn = 0;
    if (!grid.OriginOf(a.cellRow, a.cellColumn, aRow, aColumn)) return false;
    if (!grid.OriginOf(b.cellRow, b.cellColumn, bRow, bColumn)) return false;
    top = std::min(aRow, bRow);
    bottom = std::max(aRow, bRow);
    left = std::min(aColumn, bColumn);
    right = std::max(aColumn, bColumn);
    // Grow until every cell the rectangle touches lies inside it: half of a
    // merged cell cannot be selected.
    for (bool grown = true; grown;) {
        grown = false;
        for (int r = top; r <= bottom; ++r) {
            for (int c = left; c <= right; ++c) {
                const RichTableGridSlot& slot = grid.At(r, c);
                if (!slot.Occupied()) continue;
                int originRow = 0, originColumn = 0;
                if (!grid.OriginOf(slot.row, slot.cellIndex, originRow, originColumn)) continue;
                const RichTableCell& cell = table.tableRows[static_cast<size_t>(slot.row)]
                                                .cells[static_cast<size_t>(slot.cellIndex)];
                const int lastRow = std::min(grid.rowCount - 1, originRow + std::max(1, cell.rowSpan) - 1);
                const int lastColumn = std::min(grid.columnCount - 1, originColumn + std::max(1, cell.columnSpan) - 1);
                if (originRow < top) { top = originRow; grown = true; }
                if (originColumn < left) { left = originColumn; grown = true; }
                if (lastRow > bottom) { bottom = lastRow; grown = true; }
                if (lastColumn > right) { right = lastColumn; grown = true; }
            }
        }
    }
    return true;
}

bool UCRichDocumentEditor::HasCellSelection() const {
    return anchor.InCell() && caret.InCell() && anchor.blockIndex == caret.blockIndex
        && !anchor.SameContainer(caret);
}

bool UCRichDocumentEditor::GetCellSelectionRect(int& top, int& left, int& bottom, int& right) const {
    return CellRectBetween(anchor, caret, top, left, bottom, right);
}

namespace {
// The model cells whose top-left slot lies in the rectangle, row by row.
std::vector<RichDocPosition> CellsInRect(const RichDocBlock& table, int blockIndex,
                                         int top, int left, int bottom, int right) {
    std::vector<RichDocPosition> cells;
    const RichTableGrid grid = BuildTableGrid(table);
    for (int r = top; r <= bottom; ++r) {
        for (int c = left; c <= right; ++c) {
            const RichTableGridSlot& slot = grid.At(r, c);
            if (slot.Occupied() && slot.origin) cells.emplace_back(blockIndex, slot.row, slot.cellIndex, 0);
        }
    }
    return cells;
}
} // namespace

std::vector<RichDocPosition> UCRichDocumentEditor::SelectedCells() const {
    int top = 0, left = 0, bottom = 0, right = 0;
    if (!GetCellSelectionRect(top, left, bottom, right)) return {};
    return CellsInRect(doc->blocks[static_cast<size_t>(caret.blockIndex)], caret.blockIndex,
                       top, left, bottom, right);
}

bool UCRichDocumentEditor::SelectCellRange(int blockIndex, int top, int left, int bottom, int right) {
    const RichTableGrid grid = TableGrid(blockIndex);
    if (grid.rowCount == 0) return false;
    top = std::clamp(top, 0, grid.rowCount - 1);
    bottom = std::clamp(bottom, 0, grid.rowCount - 1);
    left = std::clamp(left, 0, grid.columnCount - 1);
    right = std::clamp(right, 0, grid.columnCount - 1);
    int fromRow = 0, fromCell = 0, toRow = 0, toCell = 0;
    if (!grid.CellAt(std::min(top, bottom), std::min(left, right), fromRow, fromCell)) return false;
    if (!grid.CellAt(std::max(top, bottom), std::max(left, right), toRow, toCell)) return false;
    anchor = RichDocPosition(blockIndex, fromRow, fromCell, 0);
    caret = RichDocPosition(blockIndex, toRow, toCell, 0);
    if (anchor.SameContainer(caret)) caret = ContainerEnd(caret);
    coalescing = false;
    pendingFormatValid = false;
    NotifySelectionChanged();
    return true;
}

void UCRichDocumentEditor::ClearSelectedCellsInternal() {
    int top = 0, left = 0, bottom = 0, right = 0;
    if (!GetCellSelectionRect(top, left, bottom, right)) return;
    const int blockIndex = caret.blockIndex;
    RichDocBlock& table = doc->blocks[static_cast<size_t>(blockIndex)];
    const std::vector<RichDocPosition> cells = CellsInRect(table, blockIndex, top, left, bottom, right);
    for (const RichDocPosition& cell : cells) {
        std::vector<RichTextRun>& runs = table.tableRows[static_cast<size_t>(cell.cellRow)]
                                             .cells[static_cast<size_t>(cell.cellColumn)].runs;
        // The first run stays, empty, so what is typed next keeps its look.
        if (runs.empty()) continue;
        runs.resize(1);
        runs[0].text.clear();
        runs[0].lineBreakBefore = false;
        if (runs[0].IsInlineImage() || runs[0].field != RichTextRun::Field::Plain || runs[0].IsNoteReference()) {
            runs[0] = RichTextRun{};
        }
    }
    caret = cells.empty() ? ClampPosition(caret) : cells.front();
    anchor = caret;
}

bool UCRichDocumentEditor::MergeSelectedCells() {
    int top = 0, left = 0, bottom = 0, right = 0;
    if (!GetCellSelectionRect(top, left, bottom, right)) return false;
    const int blockIndex = caret.blockIndex;
    const RichTableGrid grid = TableGrid(blockIndex);
    int row = 0, cellIndex = 0;
    if (!grid.CellAt(top, left, row, cellIndex)) return false;
    const RichTableCell& origin = doc->blocks[static_cast<size_t>(blockIndex)]
                                      .tableRows[static_cast<size_t>(row)].cells[static_cast<size_t>(cellIndex)];
    const int extraColumns = right - (left + std::max(1, origin.columnSpan) - 1);
    const int extraRows = bottom - (top + std::max(1, origin.rowSpan) - 1);
    if (extraColumns < 0 || extraRows < 0 || (extraColumns == 0 && extraRows == 0)) return false;
    return MergeTableCells(blockIndex, row, cellIndex, extraColumns, extraRows);
}

void UCRichDocumentEditor::SetCaret(const RichDocPosition& pos, bool extend) {
    RichDocPosition clamped = ClampPosition(pos);
    if (extend) clamped = ClampPosition(ClampToAnchorContainer(clamped));
    if (clamped == caret && (extend || anchor == caret)) return;
    caret = clamped;
    if (!extend) anchor = caret;
    coalescing = false;         // a moved caret ends the current typing run
    pendingFormatValid = false;
    NotifySelectionChanged();
}

void UCRichDocumentEditor::SetSelection(const RichDocPosition& from, const RichDocPosition& to) {
    anchor = ClampPosition(from);
    caret = ClampPosition(ClampToAnchorContainer(ClampPosition(to)));
    coalescing = false;
    pendingFormatValid = false;
    NotifySelectionChanged();
}

void UCRichDocumentEditor::SelectAll() {
    // From before everything, not from DocumentStart: from the first cell of
    // an opening table the selection would be held inside that table.
    SetSelection(RichDocPosition(0, 0), DocumentEnd());
}

void UCRichDocumentEditor::SelectBlock(int blockIndex) {
    if (blockIndex < 0 || blockIndex >= GetBlockCount()) return;
    SetSelection({blockIndex, 0}, {blockIndex, BlockTextLength(blockIndex)});
}

void UCRichDocumentEditor::SelectWordAt(const RichDocPosition& pos) {
    RichDocRange word = WordAt(pos);
    SetSelection(word.start, word.end);
}

void UCRichDocumentEditor::ClearSelection() {
    if (anchor == caret) return;
    anchor = caret;
    NotifySelectionChanged();
}

// ===== NAVIGATION =====

RichDocPosition UCRichDocumentEditor::NextCharacter(const RichDocPosition& pos) const {
    RichDocPosition p = ClampPosition(pos);
    std::string text = TextAt(p);
    if (p.byteOffset < static_cast<int>(text.size())) {
        RichDocPosition out = p;
        out.byteOffset = NextCharOffset(text, p.byteOffset);
        return out;
    }
    // At the end of this container, step into the next one — the following
    // cell of a table, or the next block.
    RichDocPosition next = p;
    if (NextContainer(next)) return next;
    return p;
}

RichDocPosition UCRichDocumentEditor::PreviousCharacter(const RichDocPosition& pos) const {
    RichDocPosition p = ClampPosition(pos);
    if (p.byteOffset > 0) {
        std::string text = TextAt(p);
        RichDocPosition out = p;
        out.byteOffset = PreviousCharOffset(text, p.byteOffset);
        return out;
    }
    RichDocPosition previous = p;
    if (PreviousContainer(previous)) return ContainerEnd(previous);
    return p;
}

RichDocPosition UCRichDocumentEditor::NextWord(const RichDocPosition& pos) const {
    RichDocPosition p = ClampPosition(pos);
    std::string text = TextAt(p);
    int n = static_cast<int>(text.size());
    if (p.byteOffset >= n) {
        RichDocPosition next = p;
        if (NextContainer(next)) return next;
        return p;
    }
    int i = p.byteOffset;
    // Out of the current word, then over the gap to the next word's first byte.
    while (i < n && IsWordByte(static_cast<unsigned char>(text[i]))) i = NextCharOffset(text, i);
    while (i < n && !IsWordByte(static_cast<unsigned char>(text[i]))) i = NextCharOffset(text, i);
    RichDocPosition out = p;
    out.byteOffset = i;
    return out;
}

RichDocPosition UCRichDocumentEditor::PreviousWord(const RichDocPosition& pos) const {
    RichDocPosition p = ClampPosition(pos);
    if (p.byteOffset == 0) {
        RichDocPosition previous = p;
        if (PreviousContainer(previous)) return ContainerEnd(previous);
        return p;
    }
    std::string text = TextAt(p);
    int i = p.byteOffset;
    auto prevByteIsWord = [&](int at) {
        int prev = PreviousCharOffset(text, at);
        return IsWordByte(static_cast<unsigned char>(text[prev]));
    };
    while (i > 0 && !prevByteIsWord(i)) i = PreviousCharOffset(text, i);
    while (i > 0 && prevByteIsWord(i)) i = PreviousCharOffset(text, i);
    RichDocPosition out = p;
    out.byteOffset = i;
    return out;
}

RichDocPosition UCRichDocumentEditor::BlockEnd(const RichDocPosition& pos) const {
    return ContainerEnd(ClampPosition(pos));
}

RichDocPosition UCRichDocumentEditor::DocumentStart() const {
    RichDocPosition start;
    if (GetBlockCount() > 0 && GetBlock(0).type == RichBlockType::Table
        && FirstContainerOfBlock(*this, 0, start)) {
        return start;
    }
    return {0, 0};
}

RichDocPosition UCRichDocumentEditor::DocumentEnd() const {
    int last = std::max(0, GetBlockCount() - 1);
    RichDocPosition end;
    if (LastContainerOfBlock(*this, last, end)) return ContainerEnd(end);
    return {last, 0};
}

RichDocRange UCRichDocumentEditor::WordAt(const RichDocPosition& pos) const {
    RichDocPosition p = ClampPosition(pos);
    std::string text = TextAt(p);
    int n = static_cast<int>(text.size());
    if (n == 0) return RichDocRange(p, p);

    int at = std::min(p.byteOffset, n - 1);
    at = SnapToCharStart(text, at);
    bool wordRun = IsWordByte(static_cast<unsigned char>(text[at]));

    int start = at;
    while (start > 0) {
        int prev = PreviousCharOffset(text, start);
        if (IsWordByte(static_cast<unsigned char>(text[prev])) != wordRun) break;
        start = prev;
    }
    int end = at;
    while (end < n && IsWordByte(static_cast<unsigned char>(text[end])) == wordRun) {
        end = NextCharOffset(text, end);
    }
    return RichDocRange({p.blockIndex, start}, {p.blockIndex, end});
}

// ===== UNDO =====

void UCRichDocumentEditor::NoteChangedBlocks(int first, int count) {
    const int blockCount = GetBlockCount();
    if (blockCount == 0) {
        lastChangedFirst = lastChangedLast = -1;
        return;
    }
    lastChangedFirst = std::max(0, std::min(first, blockCount - 1));
    // An edit that removed blocks reports the span it left behind; one that
    // added them reports all of them. Either way the range is clamped to what
    // the document now holds, so a caller can index with it directly.
    lastChangedLast = std::max(lastChangedFirst,
                               std::min(first + std::max(0, count) - 1, blockCount - 1));
}

void UCRichDocumentEditor::CommitStep(UndoStep step) {
    NoteChangedBlocks(step.firstBlock, static_cast<int>(step.after.size()));
    if (applyingUndo) return;
    modified = true;

    if (coalescing && step.typing && !undoStack.empty()) {
        UndoStep& last = undoStack.back();
        if (last.typing && !last.stylesChanged && !step.stylesChanged && !last.pageChanged && !step.pageChanged
            && last.frameChanged < 0 && step.frameChanged < 0
            && last.firstBlock == step.firstBlock
            && last.after.size() == step.before.size()) {
            // Same span, still typing: fold this keystroke into the open step
            // so a typed word undoes in one go.
            last.after = std::move(step.after);
            last.caretAfter = step.caretAfter;
            last.anchorAfter = step.anchorAfter;
            redoStack.clear();
            return;
        }
    }

    undoStack.push_back(std::move(step));
    if (maxUndoSteps > 0 && undoStack.size() > maxUndoSteps) {
        undoStack.erase(undoStack.begin());
    }
    redoStack.clear();
    coalescing = undoStack.back().typing;
}

bool UCRichDocumentEditor::Undo() {
    if (undoStack.empty()) return false;
    UndoStep step = std::move(undoStack.back());
    undoStack.pop_back();

    applyingUndo = true;
    int first = std::min(step.firstBlock, static_cast<int>(doc->blocks.size()));
    int count = std::min(static_cast<int>(step.after.size()),
                         static_cast<int>(doc->blocks.size()) - first);
    doc->blocks.erase(doc->blocks.begin() + first, doc->blocks.begin() + first + count);
    doc->blocks.insert(doc->blocks.begin() + first, step.before.begin(), step.before.end());
    if (step.stylesChanged) doc->styles = step.stylesBefore;
    if (step.pageChanged) doc->page = step.pageBefore;
    if (step.frameChanged >= 0 && step.frameChanged < static_cast<int>(doc->frames.size()))
        doc->frames[static_cast<size_t>(step.frameChanged)] = step.frameBefore;
    EnsureNotEmpty();
    caret = ClampPosition(step.caretBefore);
    anchor = ClampPosition(step.anchorBefore);
    applyingUndo = false;
    NoteChangedBlocks(first, static_cast<int>(step.before.size()));
    if (!step.correctedWord.empty() && onAutoCorrectionUndone) onAutoCorrectionUndone(step.correctedWord, true);

    redoStack.push_back(std::move(step));
    coalescing = false;
    modified = true;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::Redo() {
    if (redoStack.empty()) return false;
    UndoStep step = std::move(redoStack.back());
    redoStack.pop_back();

    applyingUndo = true;
    int first = std::min(step.firstBlock, static_cast<int>(doc->blocks.size()));
    int count = std::min(static_cast<int>(step.before.size()),
                         static_cast<int>(doc->blocks.size()) - first);
    doc->blocks.erase(doc->blocks.begin() + first, doc->blocks.begin() + first + count);
    doc->blocks.insert(doc->blocks.begin() + first, step.after.begin(), step.after.end());
    if (step.stylesChanged) doc->styles = step.stylesAfter;
    if (step.pageChanged) doc->page = step.pageAfter;
    if (step.frameChanged >= 0 && step.frameChanged < static_cast<int>(doc->frames.size()))
        doc->frames[static_cast<size_t>(step.frameChanged)] = step.frameAfter;
    EnsureNotEmpty();
    caret = ClampPosition(step.caretAfter);
    anchor = ClampPosition(step.anchorAfter);
    applyingUndo = false;
    NoteChangedBlocks(first, static_cast<int>(step.after.size()));
    if (!step.correctedWord.empty() && onAutoCorrectionUndone) onAutoCorrectionUndone(step.correctedWord, false);

    undoStack.push_back(std::move(step));
    coalescing = false;
    modified = true;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

void UCRichDocumentEditor::SetMaxUndoSteps(size_t steps) {
    maxUndoSteps = steps;
    if (maxUndoSteps > 0 && undoStack.size() > maxUndoSteps) {
        undoStack.erase(undoStack.begin(),
                        undoStack.begin() + static_cast<long>(undoStack.size() - maxUndoSteps));
    }
}

void UCRichDocumentEditor::ClearUndoHistory() {
    undoStack.clear();
    redoStack.clear();
    coalescing = false;
}

void UCRichDocumentEditor::NotifyChanged() {
    if (onChanged) onChanged();
}

void UCRichDocumentEditor::NotifySelectionChanged() {
    if (onSelectionChanged) onSelectionChanged();
}

void UCRichDocumentEditor::SelectedBlockRange(int& firstBlock, int& lastBlock) const {
    RichDocRange range = GetSelectionRange();
    firstBlock = range.start.blockIndex;
    lastBlock = range.end.blockIndex;
    // A selection ending exactly at the start of a block does not include it.
    if (lastBlock > firstBlock && range.end.byteOffset == 0) lastBlock--;
}

// ===== TEXT EDITING =====

void UCRichDocumentEditor::DeleteRange(const RichDocRange& range) {
    if (range.IsEmpty()) return;
    int first = range.start.blockIndex;
    int count = range.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        DeleteRangeInternal(range);
    }
    NotifyChanged();
    NotifySelectionChanged();
}

void UCRichDocumentEditor::DeleteRangeInternal(const RichDocRange& range) {
    if (range.IsEmpty()) return;
    if (trackChanges && MarkRangeDeleted(range)) return;
    // Two cells of one table: the cells between them are emptied, not joined.
    int top = 0, left = 0, bottom = 0, right = 0;
    if (CellRectBetween(range.start, range.end, top, left, bottom, right)) {
        caret = range.end;
        anchor = range.start;
        ClearSelectedCellsInternal();
        return;
    }
    int firstBlock = range.start.blockIndex;
    int lastBlock = std::min(range.end.blockIndex, GetBlockCount() - 1);

    if (range.start.SameContainer(range.end)) {
        // One container — a block's own runs, or a single table cell.
        if (std::vector<RichTextRun>* runs = MutableRunsAt(range.start)) {
            EraseRunRange(*runs, range.start.byteOffset, range.end.byteOffset);
        }
        EnsureNotEmpty();
        caret = ClampPosition(range.start);
        anchor = caret;
        return;
    }

    if (firstBlock == lastBlock) {
        RichDocBlock& block = doc->blocks[firstBlock];
        if (IsTextBlockType(block.type)) {
            EraseRunRange(block.runs, range.start.byteOffset, range.end.byteOffset);
        }
    } else {
        // Keep the head of the first block and the tail of the last, drop
        // everything between, then join the two survivors into one block.
        RichDocBlock& head = doc->blocks[firstBlock];
        RichDocBlock tail = doc->blocks[lastBlock];

        if (IsTextBlockType(head.type)) {
            int headLen = static_cast<int>(RunsText(head.runs).size());
            EraseRunRange(head.runs, range.start.byteOffset, headLen);
        } else {
            head.runs.clear();
        }
        std::vector<RichTextRun> tailRuns;
        if (IsTextBlockType(tail.type)) {
            tailRuns = SliceRuns(tail.runs, range.end.byteOffset,
                                 static_cast<int>(RunsText(tail.runs).size()));
        }
        doc->blocks.erase(doc->blocks.begin() + firstBlock + 1,
                          doc->blocks.begin() + lastBlock + 1);

        RichDocBlock& merged = doc->blocks[firstBlock];
        if (!IsTextBlockType(merged.type)) {
            // The surviving head was an image or a rule: it cannot hold text,
            // so the selection consumed it entirely and the tail takes over.
            merged = tail;
            merged.runs = tailRuns;
            if (!merged.runs.empty()) merged.runs.front().lineBreakBefore = false;
        } else {
            for (auto& run : tailRuns) merged.runs.push_back(run);
            CoalesceRuns(merged.runs);
        }
    }
    EnsureNotEmpty();
    caret = ClampPosition(range.start);
    anchor = caret;
}

bool UCRichDocumentEditor::DeleteSelection() {
    if (!HasSelection()) return false;
    DeleteRange(GetSelectionRange());
    return true;
}

namespace {
// Every attribute of `run` as a delta, so replaced text can be given the
// formatting of the text it replaced.
RichCharFormatDelta DeltaFromRun(const RichTextRun& run) {
    RichCharFormatDelta delta;
    delta.setBold = true;          delta.bold = run.bold;
    delta.setNotBold = true;       delta.notBold = run.notBold;
    delta.setItalic = true;        delta.italic = run.italic;
    delta.setUnderline = true;     delta.underline = run.underline;
    delta.setStrikethrough = true; delta.strikethrough = run.strikethrough;
    delta.setCode = true;          delta.code = run.code;
    delta.setSubscript = true;     delta.subscript = run.subscript;
    delta.setSuperscript = true;   delta.superscript = run.superscript;
    delta.setFontFamily = true;    delta.fontFamily = run.fontFamily;
    delta.setFontSize = true;      delta.fontSizePt = run.fontSizePt;
    delta.setColor = true;         delta.color = run.color;
    delta.setHighlight = true;     delta.highlightColor = run.highlightColor;
    delta.setLink = true;          delta.linkTarget = run.linkTarget;
    return delta;
}
} // namespace

void UCRichDocumentEditor::ReplaceRange(const RichDocRange& range, const std::string& utf8) {
    int first = range.start.blockIndex;
    int count = range.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        ReplaceRangeInternal(range, utf8);
    }
    NotifyChanged();
    NotifySelectionChanged();
}

bool UCRichDocumentEditor::HasMixedFormatting(const RichDocPosition& start, const RichDocPosition& end) const {
    const RichTextRun* first = nullptr;
    int at = 0;
    for (const RichTextRun& run : GetBlock(start.blockIndex).runs) {
        const int from = at + (run.lineBreakBefore ? 1 : 0);
        at = from + static_cast<int>(run.text.size());
        if (from >= end.byteOffset || at <= start.byteOffset) continue;
        if (first && !first->HasSameFormatting(run)) return true;
        first = &run;
    }
    return false;
}

bool UCRichDocumentEditor::CorrectWord(const RichDocRange& range, const std::string& replacement, bool automatic) {
    const RichDocPosition start = ClampPosition(range.start);
    const RichDocPosition end = ClampPosition(range.end);
    if (replacement.empty() || start.InCell() || !start.SameContainer(end) || !(start < end)) return false;

    const std::string before = BlockText(start.blockIndex);
    const std::string word = before.substr(static_cast<size_t>(start.byteOffset),
                                           static_cast<size_t>(end.byteOffset - start.byteOffset));
    const RichDocPosition oldCaret = caret, oldAnchor = anchor;
    const bool hadPendingFormat = pendingFormatValid;
    const RichTextRun oldPendingFormat = pendingFormat;
    pendingFormatValid = false;
    {
        EditScope scope(*this, start.blockIndex, 1);
        // Two words, or the parts of one: where they are formatted differently,
        // only the letters that change are replaced, and the rest keeps its look.
        size_t same = 0, sameBehind = 0;
        if (!trackChanges && word.find(' ') != replacement.find(' ') && HasMixedFormatting(start, end)) {
            const auto isInsideLetter = [](const std::string& text, size_t at) {
                return at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80;
            };
            const size_t shorter = std::min(word.size(), replacement.size());
            while (same < shorter && word[same] == replacement[same]) same++;
            while (same > 0 && (isInsideLetter(word, same) || isInsideLetter(replacement, same))) same--;
            while (sameBehind < shorter - same &&
                   word[word.size() - 1 - sameBehind] == replacement[replacement.size() - 1 - sameBehind]) sameBehind++;
            while (sameBehind > 0 && isInsideLetter(word, word.size() - sameBehind)) sameBehind--;
        }
        ReplaceRangeInternal(
            RichDocRange({start.blockIndex, start.byteOffset + static_cast<int>(same)},
                         {start.blockIndex, end.byteOffset - static_cast<int>(sameBehind)}),
            replacement.substr(same, replacement.size() - same - sameBehind));

        // What follows the word has moved by what the block grew: with changes
        // tracked, the word stays in the text beside its replacement.
        const int grown = BlockTextLength(start.blockIndex) - static_cast<int>(before.size());
        const auto moved = [&](RichDocPosition position) {
            if (!position.SameContainer(start) || position.byteOffset <= start.byteOffset) return position;
            position.byteOffset = position.byteOffset >= end.byteOffset
                                      ? position.byteOffset + grown
                                      : start.byteOffset + static_cast<int>(replacement.size());
            return position;
        };
        caret = ClampPosition(moved(oldCaret));
        anchor = ClampPosition(moved(oldAnchor));
    }
    // The scope has closed the step as the last one of the history.
    if (automatic && !undoStack.empty()) undoStack.back().correctedWord = word;
    pendingFormat = oldPendingFormat;
    pendingFormatValid = hadPendingFormat;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

// Replaces `range` with `utf8`, which keeps the formatting of the text it
// replaced: deleting the range leaves the caret at the end of whatever preceded
// it, so a plain insert would silently adopt that run's formatting instead —
// replacing a bold word would leave plain text behind. No undo step of its own,
// so ReplaceAll can put a whole replace into one.
void UCRichDocumentEditor::ReplaceRangeInternal(const RichDocRange& range,
                                                const std::string& utf8) {
    // Sample from inside the match, before it is gone. A single-block range is
    // all Find produces, and a multi-block one takes its start block's format.
    RichCharFormatDelta format;
    bool haveFormat = false;
    if (range.start.blockIndex == range.end.blockIndex
        && range.end.byteOffset > range.start.byteOffset) {
        const int middle = range.start.byteOffset
                         + (range.end.byteOffset - range.start.byteOffset) / 2;
        format = DeltaFromRun(FormatAt(RichDocPosition(range.start.blockIndex, middle)));
        haveFormat = true;
    }

    caret = range.start;
    anchor = range.start;
    DeleteRangeInternal(range);
    caret = range.start;
    anchor = range.start;
    if (utf8.empty()) return;

    InsertTextInternal(utf8);
    if (haveFormat) {
        ApplyCharFormatToRangeInternal(
            RichDocRange(range.start,
                         RichDocPosition(range.start.blockIndex,
                                         range.start.byteOffset
                                             + static_cast<int>(utf8.size()))),
            format);
    }
}

// ===== SEARCH =====

namespace {

// ASCII case folding, as UltraCanvasTextArea's search uses. See the comment on
// RichFindOptions for what that does and does not cover.
inline char FoldAscii(char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

// A byte that can be part of a word for the whole-word test. Every byte of a
// multi-byte UTF-8 sequence counts, so "Straße" is one word rather than two
// either side of the ß.
inline bool IsWordByte(char c) {
    unsigned char u = static_cast<unsigned char>(c);
    return u >= 0x80 || std::isalnum(u) != 0 || u == '_';
}

bool MatchesAt(const std::string& haystack, const std::string& needle,
               size_t at, bool caseSensitive) {
    if (at + needle.size() > haystack.size()) return false;
    if (caseSensitive) {
        return haystack.compare(at, needle.size(), needle) == 0;
    }
    for (size_t i = 0; i < needle.size(); i++) {
        if (FoldAscii(haystack[at + i]) != FoldAscii(needle[i])) return false;
    }
    return true;
}

bool IsWholeWordAt(const std::string& haystack, size_t at, size_t length) {
    if (at > 0 && IsWordByte(haystack[at - 1])) return false;
    const size_t after = at + length;
    if (after < haystack.size() && IsWordByte(haystack[after])) return false;
    return true;
}

// First match at or after `fromByte` (at or before it, searching backwards),
// or std::string::npos. Byte-wise scanning is safe for UTF-8: a match can only
// start on a lead byte, because a needle that starts mid-sequence cannot equal
// a well-formed needle's bytes.
size_t FindInText(const std::string& haystack, const std::string& needle,
                  size_t fromByte, bool backwards,
                  bool caseSensitive, bool wholeWord) {
    if (needle.empty() || needle.size() > haystack.size()) return std::string::npos;
    const size_t last = haystack.size() - needle.size();

    if (!backwards) {
        for (size_t at = std::min(fromByte, last + 1); at <= last; at++) {
            if (!MatchesAt(haystack, needle, at, caseSensitive)) continue;
            if (wholeWord && !IsWholeWordAt(haystack, at, needle.size())) continue;
            return at;
        }
        return std::string::npos;
    }

    // Backwards: the match must END at or before fromByte, so that repeatedly
    // searching back from a match's start walks through matches one at a time.
    if (fromByte < needle.size()) return std::string::npos;
    for (size_t at = std::min(fromByte - needle.size(), last) + 1; at-- > 0; ) {
        if (!MatchesAt(haystack, needle, at, caseSensitive)) continue;
        if (wholeWord && !IsWholeWordAt(haystack, at, needle.size())) continue;
        return at;
    }
    return std::string::npos;
}

} // namespace

bool UCRichDocumentEditor::Find(const std::string& needle,
                                const RichDocPosition& from,
                                bool backwards,
                                const RichFindOptions& options,
                                RichDocRange& outMatch) const {
    if (needle.empty() || doc->blocks.empty()) return false;

    const std::vector<RichDocPosition> containers = AllContainers();
    if (containers.empty()) return false;

    const RichDocPosition start = ClampPosition(from);
    // Where `start` sits in the container order. A position whose container
    // holds no text (an image block) falls to the nearest one in the search
    // direction, so a search from there still goes somewhere sensible.
    size_t startIndex = 0;
    bool startIsOwnContainer = false;
    for (size_t i = 0; i < containers.size(); i++) {
        if (containers[i].SameContainer(start)) {
            startIndex = i;
            startIsOwnContainer = true;
            break;
        }
        if (containers[i] < start) startIndex = i;
    }

    // Visit every container once from `start`, then — with wrapAround — the
    // ones before it. The starting container is searched from the offset;
    // every other one from its far end.
    const size_t count = containers.size();
    const size_t limit = options.wrapAround ? count : (backwards ? startIndex + 1 : count - startIndex);

    for (size_t step = 0; step < limit; step++) {
        size_t index;
        if (!backwards) {
            index = (startIndex + step) % count;
        } else {
            index = (startIndex + count - (step % count)) % count;
        }
        const RichDocPosition& container = containers[index];
        const std::string text = TextAt(container);
        if (text.empty()) continue;

        size_t origin;
        if (step == 0 && startIsOwnContainer) {
            origin = std::min(static_cast<size_t>(start.byteOffset), text.size());
        } else {
            origin = backwards ? text.size() : 0;
        }

        const size_t at = FindInText(text, needle, origin, backwards,
                                     options.caseSensitive, options.wholeWord);
        if (at != std::string::npos) {
            RichDocPosition matchStart = container;
            matchStart.byteOffset = static_cast<int>(at);
            RichDocPosition matchEnd = container;
            matchEnd.byteOffset = static_cast<int>(at + needle.size());
            outMatch = RichDocRange(matchStart, matchEnd);
            return true;
        }
    }
    return false;
}

std::vector<RichDocRange> UCRichDocumentEditor::FindAll(
        const std::string& needle, const RichFindOptions& options) const {
    std::vector<RichDocRange> matches;
    if (needle.empty()) return matches;

    // Every container in document order: each block's own runs, and every cell
    // of a table, so a search reaches inside tables as well.
    ForEachContainer([&](const RichDocPosition& container) {
        const std::string text = TextAt(container);
        if (text.empty()) return;
        size_t at = 0;
        while ((at = FindInText(text, needle, at, /*backwards*/ false,
                                options.caseSensitive, options.wholeWord))
               != std::string::npos) {
            RichDocPosition start = container;
            start.byteOffset = static_cast<int>(at);
            RichDocPosition end = container;
            end.byteOffset = static_cast<int>(at + needle.size());
            matches.emplace_back(start, end);
            // Matches do not overlap: carry on past this one.
            at += needle.size();
            if (at > text.size()) break;
        }
    });
    return matches;
}

int UCRichDocumentEditor::ReplaceAll(const std::string& needle,
                                     const std::string& replacement,
                                     const RichFindOptions& options) {
    const std::vector<RichDocRange> matches = FindAll(needle, options);
    if (matches.empty()) return 0;

    {
        // One scope over the whole document, so the whole replace is one undo
        // step. Applied back to front: every match lies inside a single block,
        // so replacing a later one never moves an earlier one's offsets.
        EditScope scope(*this, 0, static_cast<int>(doc->blocks.size()));
        // Back to front: every match lies inside a single block, so replacing a
        // later one never moves an earlier one's offsets.
        for (auto it = matches.rbegin(); it != matches.rend(); ++it) {
            ReplaceRangeInternal(*it, replacement);
        }
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return static_cast<int>(matches.size());
}

void UCRichDocumentEditor::InsertTextInternal(const std::string& utf8) {
    if (utf8.empty()) return;

    // Line feeds in inserted text become paragraph breaks — what pasting
    // multi-line plain text into a word processor does.
    std::vector<std::string> paragraphs;
    std::string current;
    for (char c : utf8) {
        if (c == '\r') continue;
        if (c == '\n') {
            paragraphs.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    paragraphs.push_back(current);

    const RichTextRun* format = pendingFormatValid ? &pendingFormat : nullptr;
    for (size_t i = 0; i < paragraphs.size(); i++) {
        if (i > 0) {
            // A cell holds one paragraph: a newline inside it becomes a line
            // break rather than splitting the table's block in two.
            if (caret.InCell()) InsertLineBreakInternal();
            else SplitBlockInternal();
        }
        if (paragraphs[i].empty()) continue;

        if (!caret.InCell() && !IsTextBlockType(doc->blocks[caret.blockIndex].type)) {
            // Typing at an image or a rule starts a paragraph after it.
            RichDocBlock paragraph;
            paragraph.type = RichBlockType::Paragraph;
            doc->blocks.insert(doc->blocks.begin() + caret.blockIndex + 1, paragraph);
            caret = RichDocPosition(caret.blockIndex + 1, 0);
        }
        std::vector<RichTextRun>* target = MutableRunsAt(caret);
        if (!target) continue;
        InsertIntoRuns(*target, caret.byteOffset, paragraphs[i], format);
        caret.byteOffset += static_cast<int>(paragraphs[i].size());
        anchor = caret;
    }
    pendingFormatValid = false;
}

void UCRichDocumentEditor::InsertText(const std::string& utf8) {
    if (utf8.empty()) return;
    RichDocRange selection = GetSelectionRange();
    // An edit inside a cell still replaces the whole table block in the undo
    // step: a block span is the unit the step records, and a table is one block.
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count, /*typing*/ true);
        if (HasSelection()) DeleteRangeInternal(selection);
        InsertTextInternal(utf8);
    }
    NotifyChanged();
    NotifySelectionChanged();
}

// The break itself, with no undo step of its own, so InsertTextInternal can use
// it for a newline typed inside a table cell.
void UCRichDocumentEditor::InsertLineBreakInternal() {
    std::vector<RichTextRun>* runs = MutableRunsAt(caret);
    if (!runs) return;
    const RichTextRun* format = pendingFormatValid ? &pendingFormat : nullptr;
    InsertIntoRuns(*runs, caret.byteOffset, "", format, /*lineBreakBefore*/ true);
    caret.byteOffset += 1;      // the '\n' the break contributes
    anchor = caret;
}

void UCRichDocumentEditor::InsertLineBreak() {
    RichDocRange selection = GetSelectionRange();
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        if (HasSelection()) DeleteRangeInternal(selection);
        InsertLineBreakInternal();
    }
    NotifyChanged();
    NotifySelectionChanged();
}

void UCRichDocumentEditor::SplitBlockInternal() {
    // Enter inside a table cell adds a line to the cell; splitting the table's
    // block there would tear the table in half.
    if (caret.InCell()) {
        InsertLineBreakInternal();
        return;
    }

    RichDocBlock& block = doc->blocks[caret.blockIndex];

    if (!IsTextBlockType(block.type)) {
        RichDocBlock paragraph;
        paragraph.type = RichBlockType::Paragraph;
        paragraph.quoteLevel = block.quoteLevel;   // typing after a quoted picture stays in the quote
        doc->blocks.insert(doc->blocks.begin() + caret.blockIndex + 1, paragraph);
        caret = RichDocPosition(caret.blockIndex + 1, 0);
        anchor = caret;
        return;
    }

    // Enter on an empty list item leaves the list instead of adding another
    // bullet — the behaviour every word processor and editor has.
    if (block.type == RichBlockType::ListItem && RunsText(block.runs).empty()) {
        if (block.listLevel > 0) {
            block.listLevel--;
            AdoptListLevelFormat(doc->blocks, static_cast<size_t>(caret.blockIndex));
        } else {
            block.type = RichBlockType::Paragraph;
            block.orderedList = false;
            block.checkbox = block.checked = false;
        }
        caret.byteOffset = 0;
        anchor = caret;
        return;
    }

    // Enter on an empty quoted line steps out of the quote, one level at a
    // time: how a reply interleaves its answers with the quoted text.
    if (block.quoteLevel > 0 && block.type != RichBlockType::ListItem
        && RunsText(block.runs).empty()) {
        block.quoteLevel--;
        caret.byteOffset = 0;
        anchor = caret;
        return;
    }

    int textLength = static_cast<int>(RunsText(block.runs).size());
    std::vector<RichTextRun> tailRuns = SliceRuns(block.runs, caret.byteOffset, textLength);
    EraseRunRange(block.runs, caret.byteOffset, textLength);

    RichDocBlock next;
    next.align = block.align;
    next.quoteLevel = block.quoteLevel;   // also after a heading, whose geometry is not copied
    switch (block.type) {
        case RichBlockType::ListItem:
            next.type = RichBlockType::ListItem;
            next.orderedList = block.orderedList;
            next.listLevel = block.listLevel;
            next.numberFormat = block.numberFormat;
            next.numberTemplate = block.numberTemplate;
            next.bulletText = block.bulletText;
            // The next item of a check list is another box, not yet ticked.
            next.checkbox = block.checkbox;
            break;
        case RichBlockType::BlockQuote:
            next.type = RichBlockType::BlockQuote;
            break;
        case RichBlockType::CodeBlock:
            next.type = RichBlockType::CodeBlock;
            next.codeLanguage = block.codeLanguage;
            break;
        default:
            // A heading's continuation is body text, not another heading.
            next.type = RichBlockType::Paragraph;
            break;
    }
    // The second half of a paragraph is laid out like the first: same
    // indents, spacing and tab stops. Not so after a heading, whose
    // continuation is body text.
    if (next.type == block.type) next.CopyParagraphGeometry(block);
    // A named style says what follows it (a heading: body text).
    if (!block.styleId.empty()) {
        const RichStyle* style = doc->FindStyle(block.styleId);
        next.styleId = style && !style->nextStyle.empty() ? style->nextStyle : block.styleId;
        if (next.styleId == "Normal") next.styleId.clear();
        if (next.styleId != block.styleId) {
            RestyleBlock(next, doc->ResolveStyle(block.styleId), doc->ResolveStyle(EffectiveStyleId(next)), true);
        }
    }
    next.runs = std::move(tailRuns);
    doc->blocks.insert(doc->blocks.begin() + caret.blockIndex + 1, next);
    caret = RichDocPosition(caret.blockIndex + 1, 0);
    anchor = caret;
}

void UCRichDocumentEditor::SplitBlock() {
    RichDocRange selection = GetSelectionRange();
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        if (HasSelection()) DeleteRangeInternal(selection);
        // Inside a code block Enter adds a line, it does not end the block.
        if (doc->blocks[caret.blockIndex].type == RichBlockType::CodeBlock) {
            RichDocBlock& block = doc->blocks[caret.blockIndex];
            InsertIntoRuns(block.runs, caret.byteOffset, "", nullptr, true);
            caret.byteOffset += 1;
            anchor = caret;
        } else {
            SplitBlockInternal();
        }
    }
    NotifyChanged();
    NotifySelectionChanged();
}

bool UCRichDocumentEditor::DeleteBackward() {
    if (HasSelection()) return DeleteSelection();

    if (caret.byteOffset > 0) {
        std::string text = TextAt(caret);
        RichDocPosition from = caret;
        from.byteOffset = PreviousCharOffset(text, caret.byteOffset);
        trackBackward = true;
        DeleteRange(RichDocRange(from, caret));
        trackBackward = false;
        return true;
    }
    // Tracking: a paragraph break is not a tracked change; Backspace at a
    // paragraph's start just moves back into the previous one.
    if (trackChanges && !caret.InCell() && caret.blockIndex > 0 && IsTextBlock(caret.blockIndex - 1)) {
        SetCaret(RichDocPosition(caret.blockIndex - 1, BlockTextLength(caret.blockIndex - 1)));
        return true;
    }
    // At the very start of a cell, Backspace moves to the previous cell rather
    // than deleting anything: joining cells is not an edit a table supports.
    if (caret.InCell()) {
        RichDocPosition previous = caret;
        if (PreviousContainer(previous) && previous.blockIndex == caret.blockIndex) {
            SetCaret(ContainerEnd(previous));
            return true;
        }
        return false;
    }
    // At the start of a quoted block Backspace takes it out of its innermost
    // quote first; joining it onto the block above comes after.
    if (doc->blocks[caret.blockIndex].quoteLevel > 0) {
        {
            EditScope scope(*this, caret.blockIndex, 1);
            doc->blocks[caret.blockIndex].quoteLevel--;
        }
        NotifyChanged();
        return true;
    }
    if (caret.blockIndex == 0) return false;

    int previous = caret.blockIndex - 1;
    if (!IsTextBlock(previous)) {
        // An image or a rule above: Backspace removes it whole.
        {
            EditScope scope(*this, previous, 1);
            doc->blocks.erase(doc->blocks.begin() + previous);
            EnsureNotEmpty();
            caret = ClampPosition({previous, 0});
            anchor = caret;
        }
        NotifyChanged();
        NotifySelectionChanged();
        return true;
    }
    // Join this block onto the previous one.
    RichDocPosition join(previous, BlockTextLength(previous));
    DeleteRange(RichDocRange(join, {caret.blockIndex, 0}));
    return true;
}

bool UCRichDocumentEditor::DeleteForward() {
    if (HasSelection()) return DeleteSelection();

    std::string text = TextAt(caret);
    if (caret.byteOffset < static_cast<int>(text.size())) {
        RichDocPosition to = caret;
        to.byteOffset = NextCharOffset(text, caret.byteOffset);
        DeleteRange(RichDocRange(caret, to));
        return true;
    }
    if (caret.InCell()) {
        RichDocPosition next = caret;
        if (NextContainer(next) && next.blockIndex == caret.blockIndex) {
            SetCaret(ContainerStart(next));
            return true;
        }
        return false;
    }
    if (caret.blockIndex + 1 >= GetBlockCount()) return false;
    if (trackChanges && !caret.InCell() && IsTextBlock(caret.blockIndex + 1)) {
        SetCaret(RichDocPosition(caret.blockIndex + 1, 0));
        return true;
    }

    int next = caret.blockIndex + 1;
    if (!IsTextBlock(next)) {
        {
            EditScope scope(*this, next, 1);
            doc->blocks.erase(doc->blocks.begin() + next);
            EnsureNotEmpty();
            caret = ClampPosition(caret);
            anchor = caret;
        }
        NotifyChanged();
        NotifySelectionChanged();
        return true;
    }
    DeleteRange(RichDocRange(caret, {next, 0}));
    return true;
}

// ===== CHARACTER FORMATTING =====

// The formatting itself, with no undo step of its own, so a caller already
// inside an EditScope (ReplaceAll) does not commit a second one.
void UCRichDocumentEditor::ApplyCharFormatToRangeInternal(const RichDocRange& range,
                                                          const RichCharFormatDelta& delta) {
    if (delta.IsEmpty() || range.IsEmpty()) return;

    int top = 0, left = 0, bottom = 0, right = 0;
    if (CellRectBetween(range.start, range.end, top, left, bottom, right)) {
        RichDocBlock& table = doc->blocks[static_cast<size_t>(range.start.blockIndex)];
        for (const RichDocPosition& cell : CellsInRect(table, range.start.blockIndex, top, left, bottom, right)) {
            std::vector<RichTextRun>& runs = table.tableRows[static_cast<size_t>(cell.cellRow)]
                                                 .cells[static_cast<size_t>(cell.cellColumn)].runs;
            for (RichTextRun& run : runs) delta.ApplyTo(run);
            CoalesceRuns(runs);
        }
        return;
    }

    if (range.start.InCell()) {
        std::vector<RichTextRun>* runs = MutableRunsAt(range.start);
        if (!runs) return;
        const int textLength = static_cast<int>(RunsText(*runs).size());
        int from = std::max(0, std::min(range.start.byteOffset, textLength));
        int to = std::max(from, std::min(range.end.byteOffset, textLength));
        if (from == to) return;
        // Start boundary first — see EraseRunRange for why the order matters.
        int startIdx = SplitRunAt(*runs, from);
        int endIdx = SplitRunAt(*runs, to);
        for (int i = startIdx; i < endIdx && i < static_cast<int>(runs->size()); i++) {
            delta.ApplyTo((*runs)[static_cast<size_t>(i)]);
        }
        CoalesceRuns(*runs);
        return;
    }

    for (int b = range.start.blockIndex; b <= range.end.blockIndex && b < GetBlockCount(); b++) {
        RichDocBlock& block = doc->blocks[b];
        if (!IsTextBlockType(block.type)) continue;

        int textLength = static_cast<int>(RunsText(block.runs).size());
        int from = (b == range.start.blockIndex) ? range.start.byteOffset : 0;
        int to   = (b == range.end.blockIndex)   ? range.end.byteOffset   : textLength;
        from = std::max(0, std::min(from, textLength));
        to   = std::max(from, std::min(to, textLength));
        if (from == to) continue;

        // Start boundary first — see EraseRunRange for why the order matters.
        int startIdx = SplitRunAt(block.runs, from);
        int endIdx = SplitRunAt(block.runs, to);
        const RichCharFormatDelta blockDelta = DeltaForParagraph(delta, IsBoldParagraph(block));
        for (int i = startIdx; i < endIdx && i < static_cast<int>(block.runs.size()); i++) {
            blockDelta.ApplyTo(block.runs[i]);
        }
        CoalesceRuns(block.runs);
    }
}

void UCRichDocumentEditor::ApplyCharFormatToRange(const RichDocRange& range,
                                                   const RichCharFormatDelta& delta) {
    if (delta.IsEmpty() || range.IsEmpty()) return;
    int first = range.start.blockIndex;
    int count = range.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        ApplyCharFormatToRangeInternal(range, delta);
    }
    NotifyChanged();
}

void UCRichDocumentEditor::ApplyCharFormat(const RichCharFormatDelta& delta) {
    if (delta.IsEmpty()) return;
    if (HasSelection()) {
        ApplyCharFormatToRange(GetSelectionRange(), delta);
        return;
    }
    // Collapsed caret: arm the format for whatever is typed next.
    if (!pendingFormatValid) {
        pendingFormat = FormatAt(caret);
        pendingFormat.text.clear();
        pendingFormat.lineBreakBefore = false;
        pendingFormatValid = true;
    }
    DeltaForParagraph(delta, CaretInBoldParagraph()).ApplyTo(pendingFormat);
    NotifySelectionChanged();
}

bool UCRichDocumentEditor::CaretInBoldParagraph() const {
    const RichDocPosition at = ClampPosition(caret);
    return !at.InCell() && at.blockIndex >= 0 && at.blockIndex < GetBlockCount()
        && IsBoldParagraph(doc->blocks[static_cast<size_t>(at.blockIndex)]);
}

RichTextRun UCRichDocumentEditor::FormatAt(const RichDocPosition& pos) const {
    RichDocPosition p = ClampPosition(pos);
    const std::vector<RichTextRun>* runs = RunsAt(p);
    if (!runs) return {};
    if (const RichTextRun* run = RunAtOffset(*runs, p.byteOffset)) {
        RichTextRun copy = *run;
        copy.text.clear();
        copy.lineBreakBefore = false;
        StripObjectIdentity(copy);      // a format, not the object it came from
        return copy;
    }
    return {};
}

RichCharFormatState UCRichDocumentEditor::GetFormatState() const {
    using Tri = RichCharFormatState::Tri;
    RichCharFormatState state;

    auto fold = [](Tri current, bool value, bool first) {
        if (first) return value ? Tri::On : Tri::Off;
        if (current == Tri::Mixed) return Tri::Mixed;
        if ((current == Tri::On) != value) return Tri::Mixed;
        return current;
    };
    auto foldString = [](std::string& current, bool& mixed, const std::string& value, bool first) {
        if (first) { current = value; return; }
        if (!mixed && current != value) { mixed = true; current.clear(); }
    };

    // Bold as it is drawn: a heading's text is bold unless set regular.
    auto absorb = [&](const RichTextRun& run, bool first, bool boldParagraph = false) {
        state.bold = fold(state.bold, RunLooksBold(run, boldParagraph), first);
        state.italic = fold(state.italic, run.italic, first);
        state.underline = fold(state.underline, run.underline, first);
        state.strikethrough = fold(state.strikethrough, run.strikethrough, first);
        state.code = fold(state.code, run.code, first);
        state.subscript = fold(state.subscript, run.subscript, first);
        state.superscript = fold(state.superscript, run.superscript, first);
        foldString(state.fontFamily, state.fontFamilyMixed, run.fontFamily, first);
        foldString(state.color, state.colorMixed, run.color, first);
        foldString(state.highlightColor, state.highlightMixed, run.highlightColor, first);
        foldString(state.linkTarget, state.linkMixed, run.linkTarget, first);
        if (first) {
            state.fontSizePt = run.fontSizePt;
        } else if (!state.fontSizeMixed && state.fontSizePt != run.fontSizePt) {
            state.fontSizeMixed = true;
            state.fontSizePt = 0.0f;
        }
        if (first) {
            state.letterSpacingPt = run.letterSpacingPt;
        } else if (!state.letterSpacingMixed && state.letterSpacingPt != run.letterSpacingPt) {
            state.letterSpacingMixed = true;
            state.letterSpacingPt.reset();
        }
    };

    if (!HasSelection()) {
        absorb(pendingFormatValid ? pendingFormat : FormatAt(caret), true, CaretInBoldParagraph());
        return state;
    }

    RichDocRange range = GetSelectionRange();
    bool first = true;

    // A block of cells: every run of every cell in it.
    if (HasCellSelection()) {
        for (const RichDocPosition& cell : SelectedCells()) {
            if (const std::vector<RichTextRun>* cellRuns = RunsAt(cell)) {
                for (const auto& run : *cellRuns) {
                    if (run.text.empty() && !run.lineBreakBefore && cellRuns->size() > 1) continue;
                    absorb(run, first);
                    first = false;
                }
            }
        }
        if (first) absorb(FormatAt(range.start), true);
        return state;
    }

    // Otherwise a selection involving a cell stays inside that cell, so it
    // is read straight off that cell's runs.
    if (range.start.InCell()) {
        if (const std::vector<RichTextRun>* cellRuns = RunsAt(range.start)) {
            int pos = 0;
            for (const auto& run : *cellRuns) {
                int span = RunSpan(run);
                int runStart = pos;
                int runEnd = pos + span;
                pos = runEnd;
                if (runEnd <= range.start.byteOffset || runStart >= range.end.byteOffset) continue;
                absorb(run, first);
                first = false;
            }
        }
        if (first) absorb(FormatAt(range.start), true);
        return state;
    }

    for (int b = range.start.blockIndex; b <= range.end.blockIndex && b < GetBlockCount(); b++) {
        const RichDocBlock& block = doc->blocks[b];
        if (!IsTextBlockType(block.type)) continue;

        int textLength = static_cast<int>(RunsText(block.runs).size());
        int from = (b == range.start.blockIndex) ? range.start.byteOffset : 0;
        int to   = (b == range.end.blockIndex)   ? range.end.byteOffset   : textLength;
        if (from >= to) continue;

        int pos = 0;
        for (const auto& run : block.runs) {
            int span = RunSpan(run);
            int runStart = pos;
            int runEnd = pos + span;
            pos = runEnd;
            if (runEnd <= from || runStart >= to) continue;
            absorb(run, first, IsBoldParagraph(block));
            first = false;
        }
    }
    if (first) absorb(FormatAt(range.start), true,
                      !range.start.InCell() && range.start.blockIndex >= 0 && range.start.blockIndex < GetBlockCount()
                          && IsBoldParagraph(doc->blocks[static_cast<size_t>(range.start.blockIndex)]));
    return state;
}

void UCRichDocumentEditor::ToggleBold() {
    RichCharFormatDelta delta;
    delta.setBold = true;
    delta.bold = !RichCharFormatState::IsOn(GetFormatState().bold);
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::ToggleItalic() {
    RichCharFormatDelta delta;
    delta.setItalic = true;
    delta.italic = !RichCharFormatState::IsOn(GetFormatState().italic);
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::ToggleUnderline() {
    RichCharFormatDelta delta;
    delta.setUnderline = true;
    delta.underline = !RichCharFormatState::IsOn(GetFormatState().underline);
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::ToggleStrikethrough() {
    RichCharFormatDelta delta;
    delta.setStrikethrough = true;
    delta.strikethrough = !RichCharFormatState::IsOn(GetFormatState().strikethrough);
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::ToggleCode() {
    RichCharFormatDelta delta;
    delta.setCode = true;
    delta.code = !RichCharFormatState::IsOn(GetFormatState().code);
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::ToggleSubscript() {
    RichCharFormatDelta delta;
    delta.setSubscript = true;
    delta.subscript = !RichCharFormatState::IsOn(GetFormatState().subscript);
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::ToggleSuperscript() {
    RichCharFormatDelta delta;
    delta.setSuperscript = true;
    delta.superscript = !RichCharFormatState::IsOn(GetFormatState().superscript);
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::SetFontFamily(const std::string& family) {
    RichCharFormatDelta delta;
    delta.setFontFamily = true;
    delta.fontFamily = family;
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::SetFontSize(float pt) {
    RichCharFormatDelta delta;
    delta.setFontSize = true;
    delta.fontSizePt = pt;
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::SetTextColor(const std::string& hexColor) {
    RichCharFormatDelta delta;
    delta.setColor = true;
    delta.color = hexColor;
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::SetHighlightColor(const std::string& hexColor) {
    RichCharFormatDelta delta;
    delta.setHighlight = true;
    delta.highlightColor = hexColor;
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::SetLink(const std::string& target) {
    RichCharFormatDelta delta;
    delta.setLink = true;
    delta.linkTarget = target;
    ApplyCharFormat(delta);
}

void UCRichDocumentEditor::ClearFormatting() {
    RichCharFormatDelta delta;
    delta.setBold = delta.setNotBold = delta.setItalic = delta.setUnderline = true;
    delta.setStrikethrough = delta.setCode = true;
    delta.setSubscript = delta.setSuperscript = true;
    delta.setFontFamily = delta.setFontSize = delta.setColor = delta.setHighlight = true;
    delta.bold = delta.italic = delta.underline = false;
    delta.strikethrough = delta.code = false;
    delta.subscript = delta.superscript = false;
    delta.fontSizePt = 0.0f;
    ApplyCharFormat(delta);
}

// ===== BLOCK FORMATTING =====

void UCRichDocumentEditor::SetBlockType(RichBlockType type, int headingLevel) {
    // A table cell holds runs and nothing else: RichTableCell carries no
    // paragraph properties, so there is nowhere to record a heading, a list, an
    // alignment or a quote for one. Applying the command to the enclosing table
    // block instead would silently re-align or restyle the whole table, which
    // is not what a caret sitting in one cell asks for.
    if (caret.InCell()) return;
    switch (type) {
        case RichBlockType::Paragraph:
        case RichBlockType::Heading:
        case RichBlockType::ListItem:
        case RichBlockType::CodeBlock:
        case RichBlockType::BlockQuote:
            break;
        default:
            return;     // structural blocks are inserted, never converted into
    }

    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last && b < GetBlockCount(); b++) {
            RichDocBlock& block = doc->blocks[b];
            if (!IsTextBlockType(block.type)) continue;
            block.type = type;
            if (type == RichBlockType::Heading) {
                block.headingLevel = std::max(1, std::min(headingLevel == 0 ? 1 : headingLevel, 6));
            } else {
                block.headingLevel = 0;
            }
            if (type != RichBlockType::ListItem) {
                block.orderedList = false;
                block.listLevel = 0;
                block.checkbox = block.checked = false;
            }
            if (type != RichBlockType::CodeBlock) block.codeLanguage.clear();
        }
    }
    NotifyChanged();
}

void UCRichDocumentEditor::SetHeadingLevel(int level) {
    if (level <= 0) {
        SetBlockType(RichBlockType::Paragraph);
    } else {
        SetBlockType(RichBlockType::Heading, level);
    }
}

void UCRichDocumentEditor::SetAlignment(RichTextAlign align) {
    // In a table the alignment is the cell's own (RichTableCell::align): the
    // caret's cell, or every cell of a cell selection.
    if (caret.InCell()) {
        std::vector<RichDocPosition> cells = HasCellSelection() ? SelectedCells()
                                                                 : std::vector<RichDocPosition>{caret};
        {
            EditScope scope(*this, caret.blockIndex, 1);
            RichDocBlock& table = doc->blocks[static_cast<size_t>(caret.blockIndex)];
            for (const RichDocPosition& cell : cells) {
                if (cell.cellRow < 0 || cell.cellRow >= static_cast<int>(table.tableRows.size())) continue;
                RichTableRow& row = table.tableRows[static_cast<size_t>(cell.cellRow)];
                if (cell.cellColumn < 0 || cell.cellColumn >= static_cast<int>(row.cells.size())) continue;
                row.cells[static_cast<size_t>(cell.cellColumn)].align = align;
            }
        }
        NotifyChanged();
        return;
    }
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last && b < GetBlockCount(); b++) {
            doc->blocks[b].align = align;
        }
    }
    NotifyChanged();
}

void UCRichDocumentEditor::SetRightToLeft(bool rightToLeft) {
    int first = 0, last = 0;
    if (caret.InCell()) {
        first = last = caret.blockIndex;
    } else {
        SelectedBlockRange(first, last);
    }
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last && b < GetBlockCount(); b++) doc->blocks[static_cast<size_t>(b)].rightToLeft = rightToLeft;
    }
    NotifyChanged();
}

namespace {

// Code points of the right-to-left scripts' blocks.
bool IsRightToLeftCodePoint(uint32_t cp) {
    return (cp >= 0x0590 && cp <= 0x08FF) || (cp >= 0xFB1D && cp <= 0xFDFF) || (cp >= 0xFE70 && cp <= 0xFEFF)
        || (cp >= 0x10800 && cp <= 0x10FFF) || (cp >= 0x1E800 && cp <= 0x1EFFF);
}

// Letters of the left-to-right scripts, roughly: what is neither RTL nor a
// digit, space, punctuation or symbol.
bool IsLeftToRightLetter(uint32_t cp) {
    if (cp < 0x80) return std::isalpha(static_cast<int>(cp)) != 0;
    if (IsRightToLeftCodePoint(cp)) return false;
    if (cp >= 0x2000 && cp <= 0x2BFF) return false;       // punctuation, symbols, arrows
    if (cp >= 0x3000 && cp <= 0x303F) return false;       // CJK punctuation
    if (cp == 0xA0 || (cp >= 0xA1 && cp <= 0xBF) || cp == 0xD7 || cp == 0xF7) return false;
    return true;
}

template <typename Visit>
void ForEachCodePoint(const std::string& utf8, Visit visit) {
    for (size_t i = 0; i < utf8.size();) {
        const unsigned char c = static_cast<unsigned char>(utf8[i]);
        const int length = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        uint32_t cp = length == 1 ? c : length == 2 ? (c & 0x1F) : length == 3 ? (c & 0x0F) : (c & 0x07);
        for (int k = 1; k < length && i + static_cast<size_t>(k) < utf8.size(); k++) {
            cp = (cp << 6) | (static_cast<unsigned char>(utf8[i + static_cast<size_t>(k)]) & 0x3F);
        }
        if (!visit(cp)) return;
        i += static_cast<size_t>(length);
    }
}

} // namespace

bool UCRichDocumentEditor::ContainsRightToLeft(const std::string& utf8) {
    bool found = false;
    ForEachCodePoint(utf8, [&](uint32_t cp) {
        found = IsRightToLeftCodePoint(cp);
        return !found;
    });
    return found;
}

int UCRichDocumentEditor::FirstStrongDirection(const std::string& utf8) {
    int direction = 0;
    ForEachCodePoint(utf8, [&](uint32_t cp) {
        if (IsRightToLeftCodePoint(cp)) direction = 1;
        else if (IsLeftToRightLetter(cp)) direction = -1;
        return direction == 0;
    });
    return direction;
}

void UCRichDocumentEditor::SetListStyle(bool ordered) {
    // A table cell holds runs and nothing else: RichTableCell carries no
    // paragraph properties, so there is nowhere to record a heading, a list, an
    // alignment or a quote for one. Applying the command to the enclosing table
    // block instead would silently re-align or restyle the whole table, which
    // is not what a caret sitting in one cell asks for.
    if (caret.InCell()) return;
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last && b < GetBlockCount(); b++) {
            RichDocBlock& block = doc->blocks[b];
            if (!IsTextBlockType(block.type)) continue;
            if (block.type != RichBlockType::ListItem) {
                block.listLevel = 0;
                block.headingLevel = 0;
            }
            block.type = RichBlockType::ListItem;
            block.orderedList = ordered;
            block.checkbox = block.checked = false;
            AdoptListLevelFormat(doc->blocks, static_cast<size_t>(b));
        }
    }
    NotifyChanged();
}

void UCRichDocumentEditor::ToggleList(bool ordered) {
    // A table cell holds runs and nothing else: RichTableCell carries no
    // paragraph properties, so there is nowhere to record a heading, a list, an
    // alignment or a quote for one. Applying the command to the enclosing table
    // block instead would silently re-align or restyle the whole table, which
    // is not what a caret sitting in one cell asks for.
    if (caret.InCell()) return;
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    bool allSameList = true;
    for (int b = first; b <= last && b < GetBlockCount(); b++) {
        const RichDocBlock& block = doc->blocks[b];
        if (!IsTextBlockType(block.type)) continue;
        if (block.type != RichBlockType::ListItem || block.orderedList != ordered || block.checkbox) {
            allSameList = false;
            break;
        }
    }
    if (allSameList) {
        SetBlockType(RichBlockType::Paragraph);
    } else {
        SetListStyle(ordered);
    }
}

void UCRichDocumentEditor::IndentList() {
    // A table cell holds runs and nothing else: RichTableCell carries no
    // paragraph properties, so there is nowhere to record a heading, a list, an
    // alignment or a quote for one. Applying the command to the enclosing table
    // block instead would silently re-align or restyle the whole table, which
    // is not what a caret sitting in one cell asks for.
    if (caret.InCell()) return;
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last && b < GetBlockCount(); b++) {
            RichDocBlock& block = doc->blocks[b];
            if (block.type == RichBlockType::ListItem && block.listLevel < 8) {
                block.listLevel++;
                AdoptListLevelFormat(doc->blocks, static_cast<size_t>(b));
            }
        }
    }
    NotifyChanged();
}

void UCRichDocumentEditor::ChangeQuoteLevel(int delta) {
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    bool changes = false;
    for (int b = first; b <= last && b < GetBlockCount(); b++) {
        const int level = std::clamp(doc->blocks[b].quoteLevel + delta, 0, kMaxQuoteLevel);
        if (level != doc->blocks[b].quoteLevel) changes = true;
    }
    if (!changes) return;   // no empty undo step at level 0 or at the limit
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last && b < GetBlockCount(); b++) {
            RichDocBlock& block = doc->blocks[b];
            block.quoteLevel = std::clamp(block.quoteLevel + delta, 0, kMaxQuoteLevel);
        }
    }
    NotifyChanged();
}

void UCRichDocumentEditor::IncreaseQuoteLevel() { ChangeQuoteLevel(+1); }
void UCRichDocumentEditor::DecreaseQuoteLevel() { ChangeQuoteLevel(-1); }

void UCRichDocumentEditor::OutdentList() {
    // A table cell holds runs and nothing else: RichTableCell carries no
    // paragraph properties, so there is nowhere to record a heading, a list, an
    // alignment or a quote for one. Applying the command to the enclosing table
    // block instead would silently re-align or restyle the whole table, which
    // is not what a caret sitting in one cell asks for.
    if (caret.InCell()) return;
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last && b < GetBlockCount(); b++) {
            RichDocBlock& block = doc->blocks[b];
            if (block.type != RichBlockType::ListItem) continue;
            if (block.listLevel > 0) {
                block.listLevel--;
                AdoptListLevelFormat(doc->blocks, static_cast<size_t>(b));
            } else {
                block.type = RichBlockType::Paragraph;
                block.orderedList = false;
                block.checkbox = block.checked = false;
            }
        }
    }
    NotifyChanged();
}

void UCRichDocumentEditor::ToggleBlockQuote() {
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    bool allQuoted = true;
    for (int b = first; b <= last && b < GetBlockCount(); b++) {
        if (doc->blocks[b].type != RichBlockType::BlockQuote) { allQuoted = false; break; }
    }
    SetBlockType(allQuoted ? RichBlockType::Paragraph : RichBlockType::BlockQuote);
}

void UCRichDocumentEditor::ToggleCodeBlock(const std::string& language) {
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    bool allCode = true;
    for (int b = first; b <= last && b < GetBlockCount(); b++) {
        if (doc->blocks[b].type != RichBlockType::CodeBlock) { allCode = false; break; }
    }
    if (allCode) {
        SetBlockType(RichBlockType::Paragraph);
        return;
    }
    SetBlockType(RichBlockType::CodeBlock);
    if (language.empty()) return;
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last && b < GetBlockCount(); b++) {
            if (doc->blocks[b].type == RichBlockType::CodeBlock) {
                doc->blocks[b].codeLanguage = language;
            }
        }
    }
    NotifyChanged();
}

void UCRichDocumentEditor::ToggleCheckList() {
    if (caret.InCell()) return;
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    bool allChecklist = true;
    for (int b = first; b <= last && b < GetBlockCount(); b++) {
        const RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
        if (!IsTextBlockType(block.type)) continue;
        if (block.type != RichBlockType::ListItem || !block.checkbox) { allChecklist = false; break; }
    }
    if (allChecklist) {
        SetBlockType(RichBlockType::Paragraph);
        return;
    }
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last && b < GetBlockCount(); b++) {
            RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
            if (!IsTextBlockType(block.type)) continue;
            if (block.type != RichBlockType::ListItem) {
                block.listLevel = 0;
                block.headingLevel = 0;
            }
            block.type = RichBlockType::ListItem;
            block.orderedList = false;
            if (!block.checkbox) block.checked = false;
            block.checkbox = true;
        }
    }
    NotifyChanged();
}

bool UCRichDocumentEditor::ToggleChecked(int blockIndex) {
    if (blockIndex < 0 || blockIndex >= GetBlockCount()) return false;
    const RichDocBlock& current = doc->blocks[static_cast<size_t>(blockIndex)];
    if (current.type != RichBlockType::ListItem || !current.checkbox) return false;
    {
        EditScope scope(*this, blockIndex, 1);
        RichDocBlock& block = doc->blocks[static_cast<size_t>(blockIndex)];
        block.checked = !block.checked;
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

// ===== NAMED STYLES =====

namespace {

// Sets property `value` to what `after` states, or takes back what `before`
// stated: with force, `after`'s value is set regardless; otherwise only a
// value still equal to `before`'s (not formatted directly) changes.
template <typename T, typename D>
void Restyle(T& value, const std::optional<D>& before, const std::optional<D>& after, bool force, const T& none) {
    const bool following = before ? value == static_cast<T>(*before) : false;
    if (after) {
        if (force || following || !before) value = static_cast<T>(*after);
    } else if (following) {
        value = none;
    }
}

void RestyleRun(RichTextRun& run, const RichStyleCharacter& before, const RichStyleCharacter& after, bool force) {
    if (run.IsInlineImage()) return;
    Restyle(run.bold, before.bold, after.bold, force, false);
    Restyle(run.italic, before.italic, after.italic, force, false);
    Restyle(run.underline, before.underline, after.underline, force, false);
    Restyle(run.strikethrough, before.strikethrough, after.strikethrough, force, false);
    Restyle(run.code, before.code, after.code, force, false);
    Restyle(run.fontFamily, before.fontFamily, after.fontFamily, force, std::string());
    Restyle(run.fontSizePt, before.fontSizePt, after.fontSizePt, force, 0.0f);
    Restyle(run.color, before.color, after.color, force, std::string());
    Restyle(run.highlightColor, before.highlightColor, after.highlightColor, force, std::string());
    Restyle(run.letterSpacingPt, before.letterSpacingPt, after.letterSpacingPt, force, std::optional<float>());
}

} // namespace

void UCRichDocumentEditor::RestyleBlock(RichDocBlock& block, const RichStyle& before, const RichStyle& after,
                                        bool force) const {
    const RichStyleParagraph& a = after.paragraph;
    const RichStyleParagraph& b = before.paragraph;
    if (block.type == RichBlockType::Paragraph || block.type == RichBlockType::Heading) {
        // Headings are a style's outline level.
        int level = block.type == RichBlockType::Heading ? block.headingLevel : 0;
        Restyle(level, b.headingLevel, a.headingLevel, force, 0);
        if (level >= 1 && level <= 6) {
            block.type = RichBlockType::Heading;
            block.headingLevel = level;
        } else {
            block.type = RichBlockType::Paragraph;
            block.headingLevel = 0;
        }
    }
    Restyle(block.align, b.align, a.align, force, RichTextAlign::Default);
    Restyle(block.leftIndentPt, b.leftIndentPt, a.leftIndentPt, force, 0.0f);
    Restyle(block.rightIndentPt, b.rightIndentPt, a.rightIndentPt, force, 0.0f);
    Restyle(block.firstLineIndentPt, b.firstLineIndentPt, a.firstLineIndentPt, force, 0.0f);
    Restyle(block.spaceBeforePt, b.spaceBeforePt, a.spaceBeforePt, force, -1.0f);
    Restyle(block.spaceAfterPt, b.spaceAfterPt, a.spaceAfterPt, force, -1.0f);
    Restyle(block.lineSpacing, b.lineSpacing, a.lineSpacing, force, 0.0f);
    for (RichTextRun& run : block.runs) {
        // A run with a character style of its own keeps that style's look.
        if (!run.characterStyleId.empty()) continue;
        RestyleRun(run, before.character, after.character, force);
    }
}

void UCRichDocumentEditor::EnsureStyles() {
    if (doc->styles.empty()) doc->styles = UCRichDocument::DefaultStyles();
}

std::vector<RichStyle> UCRichDocumentEditor::GetStyles() const {
    return doc->styles.empty() ? UCRichDocument::DefaultStyles() : doc->styles;
}

bool UCRichDocumentEditor::ApplyParagraphStyle(const std::string& id) {
    if (caret.InCell()) return false;
    const bool hadStyles = !doc->styles.empty();
    if (!hadStyles && !UCRichDocument::DefaultStyles().empty()) {
        // Checked against the defaults before they are added, so an unknown
        // id changes nothing.
        bool known = false;
        for (const RichStyle& style : UCRichDocument::DefaultStyles()) known = known || style.id == id;
        if (!known) return false;
    } else if (!doc->FindStyle(id)) {
        return false;
    }
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    {
        EditScope scope(*this, first, last - first + 1);
        if (!hadStyles) {
            scope.CaptureStyles();
            EnsureStyles();
        }
        const RichStyle after = doc->ResolveStyle(id);
        if (after.kind != RichStyle::Kind::Paragraph) return false;
        for (int b = first; b <= last && b < GetBlockCount(); b++) {
            RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
            if (!IsTextBlockType(block.type)) continue;
            const RichStyle before = doc->ResolveStyle(EffectiveStyleId(block));
            RestyleBlock(block, before, after, /*force*/ true);
            block.styleId = id == "Normal" ? std::string() : id;
        }
    }
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::ApplyCharacterStyle(const std::string& id) {
    if (!id.empty()) {
        const RichStyle* known = doc->FindStyle(id);
        if (!known && doc->styles.empty()) {
            for (const RichStyle& style : UCRichDocument::DefaultStyles()) {
                if (style.id == id) { known = &style; break; }
            }
            if (!known) return false;
        } else if (!known) {
            return false;
        }
    }
    if (!HasSelection()) return false;
    const RichDocRange range = GetSelectionRange();
    {
        EditScope scope(*this, range.start.blockIndex, range.end.blockIndex - range.start.blockIndex + 1);
        if (doc->styles.empty() && !id.empty()) {
            scope.CaptureStyles();
            EnsureStyles();
        }
        const RichStyle after = id.empty() ? RichStyle{} : doc->ResolveStyle(id);
        auto restyle = [&](std::vector<RichTextRun>& runs, int from, int to) {
            if (from >= to) return;
            const int startIdx = SplitRunAt(runs, from);
            const int endIdx = SplitRunAt(runs, to);
            for (int i = startIdx; i < endIdx && i < static_cast<int>(runs.size()); i++) {
                RichTextRun& run = runs[static_cast<size_t>(i)];
                const RichStyle before = run.characterStyleId.empty() ? RichStyle{}
                                                                      : doc->ResolveStyle(run.characterStyleId);
                RestyleRun(run, before.character, after.character, /*force*/ true);
                run.characterStyleId = id;
            }
            CoalesceRuns(runs);
        };
        int top = 0, left = 0, bottom = 0, right = 0;
        if (CellRectBetween(range.start, range.end, top, left, bottom, right)) {
            for (const RichDocPosition& cell : SelectedCells()) {
                std::vector<RichTextRun>* runs = MutableRunsAt(cell);
                if (runs) restyle(*runs, 0, static_cast<int>(RunsText(*runs).size()));
            }
        } else if (range.start.InCell()) {
            if (std::vector<RichTextRun>* runs = MutableRunsAt(range.start)) {
                restyle(*runs, range.start.byteOffset, range.end.byteOffset);
            }
        } else {
            for (int b = range.start.blockIndex; b <= range.end.blockIndex && b < GetBlockCount(); b++) {
                RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
                if (!IsTextBlockType(block.type)) continue;
                const int length = static_cast<int>(RunsText(block.runs).size());
                const int from = b == range.start.blockIndex ? range.start.byteOffset : 0;
                const int to = b == range.end.blockIndex ? range.end.byteOffset : length;
                restyle(block.runs, std::clamp(from, 0, length), std::clamp(to, 0, length));
            }
        }
    }
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::UpdateStyle(const RichStyle& style) {
    if (style.id.empty()) return false;
    {
        EditScope scope(*this, 0, GetBlockCount());
        scope.CaptureStyles();
        EnsureStyles();
        // What every style resolves to now, for each one the change reaches.
        std::vector<std::pair<std::string, RichStyle>> before;
        for (const RichStyle& existing : doc->styles) {
            if (doc->StyleDerivesFrom(existing.id, style.id)) before.emplace_back(existing.id, doc->ResolveStyle(existing.id));
        }
        bool replaced = false;
        for (RichStyle& existing : doc->styles) {
            if (existing.id == style.id) {
                existing = style;
                replaced = true;
            }
        }
        if (!replaced) doc->styles.push_back(style);
        auto resolvedBefore = [&](const std::string& id) -> const RichStyle* {
            for (const auto& [known, resolved] : before) if (known == id) return &resolved;
            return nullptr;
        };
        for (RichDocBlock& block : doc->blocks) {
            const std::string id = EffectiveStyleId(block);
            if (const RichStyle* old = resolvedBefore(id); old && style.kind == RichStyle::Kind::Paragraph) {
                RestyleBlock(block, *old, doc->ResolveStyle(id), /*force*/ false);
            }
            auto runsOf = [&](std::vector<RichTextRun>& runs) {
                for (RichTextRun& run : runs) {
                    if (run.characterStyleId.empty()) continue;
                    if (const RichStyle* old = resolvedBefore(run.characterStyleId)) {
                        RestyleRun(run, old->character, doc->ResolveStyle(run.characterStyleId).character, false);
                    }
                }
            };
            runsOf(block.runs);
            for (RichTableRow& row : block.tableRows) {
                for (RichTableCell& cell : row.cells) runsOf(cell.runs);
            }
        }
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::DeleteStyle(const std::string& id) {
    const RichStyle* existing = doc->FindStyle(id);
    if (!existing || id == "Normal") return false;
    const std::string parent = existing->basedOn;
    const RichStyle::Kind kind = existing->kind;
    {
        EditScope scope(*this, 0, GetBlockCount());
        scope.CaptureStyles();
        const RichStyle before = doc->ResolveStyle(id);
        doc->styles.erase(std::remove_if(doc->styles.begin(), doc->styles.end(),
                                         [&](const RichStyle& s) { return s.id == id; }),
                          doc->styles.end());
        // Styles based on it are based on its parent now.
        for (RichStyle& other : doc->styles) {
            if (other.basedOn == id) other.basedOn = parent;
        }
        const RichStyle after = parent.empty() ? RichStyle{} : doc->ResolveStyle(parent);
        for (RichDocBlock& block : doc->blocks) {
            if (kind == RichStyle::Kind::Paragraph && block.styleId == id) {
                RestyleBlock(block, before, after, false);
                block.styleId = parent == "Normal" ? std::string() : parent;
            }
            auto runsOf = [&](std::vector<RichTextRun>& runs) {
                for (RichTextRun& run : runs) {
                    if (run.characterStyleId != id) continue;
                    RestyleRun(run, before.character, after.character, false);
                    run.characterStyleId = kind == RichStyle::Kind::Character ? parent : std::string();
                }
            };
            runsOf(block.runs);
            for (RichTableRow& row : block.tableRows) {
                for (RichTableCell& cell : row.cells) runsOf(cell.runs);
            }
        }
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

RichStyle UCRichDocumentEditor::StyleFromCaret(const std::string& id, const std::string& name) const {
    RichStyle style;
    style.id = id;
    style.name = name.empty() ? id : name;
    style.basedOn = "Normal";
    if (caret.InCell() || caret.blockIndex < 0 || caret.blockIndex >= GetBlockCount()) return style;
    const RichDocBlock& block = doc->blocks[static_cast<size_t>(caret.blockIndex)];
    if (block.align != RichTextAlign::Default) style.paragraph.align = block.align;
    if (block.leftIndentPt != 0.0f) style.paragraph.leftIndentPt = block.leftIndentPt;
    if (block.rightIndentPt != 0.0f) style.paragraph.rightIndentPt = block.rightIndentPt;
    if (block.firstLineIndentPt != 0.0f) style.paragraph.firstLineIndentPt = block.firstLineIndentPt;
    if (block.spaceBeforePt >= 0.0f) style.paragraph.spaceBeforePt = block.spaceBeforePt;
    if (block.spaceAfterPt >= 0.0f) style.paragraph.spaceAfterPt = block.spaceAfterPt;
    if (block.lineSpacing > 0.0f) style.paragraph.lineSpacing = block.lineSpacing;
    if (block.type == RichBlockType::Heading) style.paragraph.headingLevel = block.headingLevel;
    const RichTextRun format = FormatAt(caret);
    if (format.bold) style.character.bold = true;
    if (format.italic) style.character.italic = true;
    if (format.underline) style.character.underline = true;
    if (format.strikethrough) style.character.strikethrough = true;
    if (!format.fontFamily.empty()) style.character.fontFamily = format.fontFamily;
    if (format.fontSizePt > 0.0f) style.character.fontSizePt = format.fontSizePt;
    if (!format.color.empty()) style.character.color = format.color;
    return style;
}

std::string UCRichDocumentEditor::CurrentParagraphStyle() const {
    if (caret.blockIndex < 0 || caret.blockIndex >= GetBlockCount()) return "Normal";
    return EffectiveStyleId(doc->blocks[static_cast<size_t>(caret.blockIndex)]);
}

std::string UCRichDocumentEditor::CurrentCharacterStyle() const {
    const std::vector<RichTextRun>* runs = RunsAt(caret);
    if (!runs) return {};
    const RichTextRun* run = RunAtOffset(*runs, caret.byteOffset);
    return run ? run->characterStyleId : std::string();
}

// ===== PARAGRAPH LAYOUT, PAGE, TABLE =====

RichParagraphFormat UCRichDocumentEditor::GetParagraphFormat() const {
    RichParagraphFormat format;
    if (caret.blockIndex < 0 || caret.blockIndex >= GetBlockCount()) return format;
    const RichDocBlock& block = doc->blocks[static_cast<size_t>(caret.blockIndex)];
    if (caret.InCell()) {
        if (caret.cellRow < static_cast<int>(block.tableRows.size())) {
            const RichTableRow& row = block.tableRows[static_cast<size_t>(caret.cellRow)];
            if (caret.cellColumn >= 0 && caret.cellColumn < static_cast<int>(row.cells.size())) {
                const RichTableCell& cell = row.cells[static_cast<size_t>(caret.cellColumn)];
                format.align = cell.align;
                format.lineSpacing = cell.lineSpacing;
                format.lineHeightPt = cell.lineHeightPt;
                format.lineHeightAtLeast = cell.lineHeightAtLeast;
            }
        }
        return format;
    }
    format.align = block.align;
    format.leftIndentPt = block.leftIndentPt;
    format.rightIndentPt = block.rightIndentPt;
    format.firstLineIndentPt = block.firstLineIndentPt;
    format.spaceBeforePt = block.spaceBeforePt;
    format.spaceAfterPt = block.spaceAfterPt;
    format.lineSpacing = block.lineSpacing;
    format.lineHeightPt = block.lineHeightPt;
    format.lineHeightAtLeast = block.lineHeightAtLeast;
    format.tabStops = block.tabStops;
    return format;
}

bool UCRichDocumentEditor::SetParagraphFormat(const RichParagraphFormat& requested) {
    RichParagraphFormat format = requested;
    std::sort(format.tabStops.begin(), format.tabStops.end(),
              [](const RichTabStop& a, const RichTabStop& b) { return a.positionPt < b.positionPt; });
    // Exactly / at least a height, or a multiple: a fixed height wins.
    if (format.lineHeightPt > 0.0f) format.lineSpacing = 0.0f;
    else format.lineHeightAtLeast = false;

    if (caret.InCell()) {
        const std::vector<RichDocPosition> cells = HasCellSelection() ? SelectedCells()
                                                                      : std::vector<RichDocPosition>{caret};
        auto cellAt = [this](const RichDocPosition& at) -> RichTableCell* {
            RichDocBlock& table = doc->blocks[static_cast<size_t>(at.blockIndex)];
            if (at.cellRow < 0 || at.cellRow >= static_cast<int>(table.tableRows.size())) return nullptr;
            RichTableRow& row = table.tableRows[static_cast<size_t>(at.cellRow)];
            if (at.cellColumn < 0 || at.cellColumn >= static_cast<int>(row.cells.size())) return nullptr;
            return &row.cells[static_cast<size_t>(at.cellColumn)];
        };
        bool differs = false;
        for (const RichDocPosition& at : cells) {
            const RichTableCell* cell = cellAt(at);
            if (cell && (cell->align != format.align || cell->lineSpacing != format.lineSpacing
                         || cell->lineHeightPt != format.lineHeightPt
                         || cell->lineHeightAtLeast != format.lineHeightAtLeast)) {
                differs = true;
            }
        }
        if (!differs) return false;
        {
            EditScope scope(*this, caret.blockIndex, 1);
            for (const RichDocPosition& at : cells) {
                if (RichTableCell* cell = cellAt(at)) {
                    cell->align = format.align;
                    cell->lineSpacing = format.lineSpacing;
                    cell->lineHeightPt = format.lineHeightPt;
                    cell->lineHeightAtLeast = format.lineHeightAtLeast;
                }
            }
        }
        coalescing = false;
        NotifyChanged();
        return true;
    }

    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    last = std::min(last, GetBlockCount() - 1);
    auto apply = [&format](RichDocBlock& block) {
        block.align = format.align;
        block.leftIndentPt = format.leftIndentPt;
        block.rightIndentPt = format.rightIndentPt;
        block.firstLineIndentPt = format.firstLineIndentPt;
        block.spaceBeforePt = format.spaceBeforePt;
        block.spaceAfterPt = format.spaceAfterPt;
        block.lineSpacing = format.lineSpacing;
        block.lineHeightPt = format.lineHeightPt;
        block.lineHeightAtLeast = format.lineHeightAtLeast;
        block.tabStops = format.tabStops;
    };
    bool differs = false;
    for (int b = first; b <= last; b++) {
        const RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
        if (block.type == RichBlockType::Table) continue;
        differs = differs || block.align != format.align || block.leftIndentPt != format.leftIndentPt
               || block.rightIndentPt != format.rightIndentPt || block.firstLineIndentPt != format.firstLineIndentPt
               || block.spaceBeforePt != format.spaceBeforePt || block.spaceAfterPt != format.spaceAfterPt
               || block.lineSpacing != format.lineSpacing || block.lineHeightPt != format.lineHeightPt
               || block.lineHeightAtLeast != format.lineHeightAtLeast || block.tabStops != format.tabStops;
    }
    if (!differs) return false;
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last; b++) {
            RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
            if (block.type != RichBlockType::Table) apply(block);
        }
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

// ===== THE VALUES IN EFFECT (what the tool panels show) =====

namespace {

const RichTableCell* CellOf(const UCRichDocument& doc, const RichDocPosition& at) {
    if (at.blockIndex < 0 || at.blockIndex >= static_cast<int>(doc.blocks.size())) return nullptr;
    const RichDocBlock& table = doc.blocks[static_cast<size_t>(at.blockIndex)];
    if (at.cellRow < 0 || at.cellRow >= static_cast<int>(table.tableRows.size())) return nullptr;
    const RichTableRow& row = table.tableRows[static_cast<size_t>(at.cellRow)];
    if (at.cellColumn < 0 || at.cellColumn >= static_cast<int>(row.cells.size())) return nullptr;
    return &row.cells[static_cast<size_t>(at.cellColumn)];
}

// One paragraph's layout as it applies: its own values, its style's where it
// states none, `unstated`'s where neither does.
RichParagraphFormat EffectiveFormatOf(const UCRichDocument& doc, const RichDocBlock& block,
                                      const RichParagraphFormat& unstated) {
    const RichStyleParagraph style = doc.ParagraphStyleOf(block);
    RichParagraphFormat format;
    format.align = block.align != RichTextAlign::Default ? block.align : style.align.value_or(unstated.align);
    format.leftIndentPt = block.leftIndentPt;
    format.rightIndentPt = block.rightIndentPt;
    format.firstLineIndentPt = block.firstLineIndentPt;
    format.spaceBeforePt = block.spaceBeforePt >= 0.0f ? block.spaceBeforePt
                         : style.spaceBeforePt.value_or(unstated.spaceBeforePt);
    format.spaceAfterPt = block.spaceAfterPt >= 0.0f ? block.spaceAfterPt
                        : style.spaceAfterPt.value_or(unstated.spaceAfterPt);
    format.lineHeightPt = block.lineHeightPt;
    format.lineHeightAtLeast = block.lineHeightAtLeast;
    if (block.lineHeightPt > 0.0f) format.lineSpacing = 0.0f;
    else format.lineSpacing = block.lineSpacing > 0.0f ? block.lineSpacing : style.lineSpacing.value_or(unstated.lineSpacing);
    format.tabStops = block.tabStops;
    return format;
}

// A cell's: its alignment and line spacing; cells hold no spacing or indents.
RichParagraphFormat EffectiveFormatOf(const RichTableCell& cell, const RichParagraphFormat& unstated) {
    RichParagraphFormat format;
    format.align = cell.align != RichTextAlign::Default ? cell.align : unstated.align;
    format.spaceBeforePt = format.spaceAfterPt = 0.0f;
    format.lineHeightPt = cell.lineHeightPt;
    format.lineHeightAtLeast = cell.lineHeightAtLeast;
    format.lineSpacing = cell.lineHeightPt > 0.0f ? 0.0f : (cell.lineSpacing > 0.0f ? cell.lineSpacing : unstated.lineSpacing);
    return format;
}

// Marks in `state` what `other` disagrees with it on.
void MarkDifferences(RichParagraphFormatState& state, const RichParagraphFormat& other) {
    const RichParagraphFormat& f = state.format;
    state.alignMixed = state.alignMixed || other.align != f.align;
    state.leftIndentMixed = state.leftIndentMixed || other.leftIndentPt != f.leftIndentPt;
    state.rightIndentMixed = state.rightIndentMixed || other.rightIndentPt != f.rightIndentPt;
    state.firstLineIndentMixed = state.firstLineIndentMixed || other.firstLineIndentPt != f.firstLineIndentPt;
    state.spaceBeforeMixed = state.spaceBeforeMixed || other.spaceBeforePt != f.spaceBeforePt;
    state.spaceAfterMixed = state.spaceAfterMixed || other.spaceAfterPt != f.spaceAfterPt;
    state.lineSpacingMixed = state.lineSpacingMixed || other.lineSpacing != f.lineSpacing ||
                             other.lineHeightPt != f.lineHeightPt || other.lineHeightAtLeast != f.lineHeightAtLeast;
}

RichListMarker MarkerOf(const RichDocBlock& block) {
    RichListMarker marker;
    marker.ordered = block.orderedList;
    if (block.orderedList) {
        marker.numberFormat = block.numberFormat;
    } else {
        marker.bulletText = block.bulletText;
        marker.checkbox = block.checkbox;
    }
    return marker;
}

} // namespace

RichParagraphFormatState UCRichDocumentEditor::GetEffectiveParagraphFormat(const RichParagraphFormat& unstated) const {
    RichParagraphFormatState state;
    if (caret.blockIndex < 0 || caret.blockIndex >= GetBlockCount()) {
        state.format = unstated;
        return state;
    }
    if (caret.InCell()) {
        const RichTableCell* own = CellOf(*doc, caret);
        state.format = own ? EffectiveFormatOf(*own, unstated) : unstated;
        if (HasCellSelection())
            for (const RichDocPosition& at : SelectedCells())
                if (const RichTableCell* cell = CellOf(*doc, at)) MarkDifferences(state, EffectiveFormatOf(*cell, unstated));
        return state;
    }
    state.format = EffectiveFormatOf(*doc, doc->blocks[static_cast<size_t>(caret.blockIndex)], unstated);
    if (!HasSelection()) return state;
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    last = std::min(last, GetBlockCount() - 1);
    for (int b = std::max(0, first); b <= last; b++) {
        const RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
        if (!IsTextBlockType(block.type)) continue;
        MarkDifferences(state, EffectiveFormatOf(*doc, block, unstated));
    }
    return state;
}

bool UCRichDocumentEditor::GetListMarker(RichListMarker& out, bool& mixed) const {
    mixed = false;
    if (caret.InCell() || caret.blockIndex < 0 || caret.blockIndex >= GetBlockCount()) return false;
    const RichDocBlock& at = doc->blocks[static_cast<size_t>(caret.blockIndex)];
    const bool isList = at.type == RichBlockType::ListItem;
    if (isList) out = MarkerOf(at);
    if (HasSelection()) {
        int first = 0, last = 0;
        SelectedBlockRange(first, last);
        last = std::min(last, GetBlockCount() - 1);
        for (int b = std::max(0, first); b <= last; b++) {
            const RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
            if (!IsTextBlockType(block.type)) continue;
            const bool blockIsList = block.type == RichBlockType::ListItem;
            if (blockIsList != isList || (isList && !(MarkerOf(block) == out))) mixed = true;
        }
    }
    return isList;
}

bool UCRichDocumentEditor::SetListMarker(const RichListMarker& marker) {
    if (caret.InCell()) return false;
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    last = std::min(last, GetBlockCount() - 1);
    // Only a caret, in a list item: its whole level of that list, up to a
    // shallower item, another kind of list or the end of the list.
    int level = -1;
    if (!HasSelection() && first >= 0 && first < GetBlockCount()
        && doc->blocks[static_cast<size_t>(first)].type == RichBlockType::ListItem) {
        const RichDocBlock own = doc->blocks[static_cast<size_t>(first)];
        level = own.listLevel;
        auto sameList = [&](int b) {
            const RichDocBlock& other = doc->blocks[static_cast<size_t>(b)];
            if (other.type != RichBlockType::ListItem || other.listLevel < level) return false;
            return other.listLevel > level || (other.orderedList == own.orderedList && other.checkbox == own.checkbox);
        };
        while (first > 0 && sameList(first - 1)) --first;
        while (last + 1 < GetBlockCount() && sameList(last + 1)) ++last;
    }
    auto changes = [&marker, level](const RichDocBlock& block) {
        if (level >= 0 && block.listLevel != level) return false;
        if (!IsTextBlockType(block.type) || block.type == RichBlockType::CodeBlock ||
            block.type == RichBlockType::MathBlock)
            return false;
        return block.type != RichBlockType::ListItem || !(MarkerOf(block) == marker);
    };
    bool any = false;
    for (int b = std::max(0, first); b <= last; b++) any = any || changes(doc->blocks[static_cast<size_t>(b)]);
    if (!any) return false;
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = std::max(0, first); b <= last; b++) {
            RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
            if (!changes(block)) continue;
            if (block.type != RichBlockType::ListItem) {
                block.type = RichBlockType::ListItem;
                block.headingLevel = 0;
                block.listLevel = 0;
            }
            block.orderedList = marker.ordered;
            block.numberFormat = marker.ordered ? marker.numberFormat : RichNumberFormat::Decimal;
            block.bulletText = marker.ordered ? std::string() : marker.bulletText;
            block.checkbox = !marker.ordered && marker.checkbox;
            if (!block.checkbox) block.checked = false;
            if (!marker.ordered) block.numberTemplate.clear();
        }
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::EndList() {
    if (caret.InCell()) return false;
    int first = 0, last = 0;
    SelectedBlockRange(first, last);
    last = std::min(last, GetBlockCount() - 1);
    bool any = false;
    for (int b = std::max(0, first); b <= last; b++)
        any = any || doc->blocks[static_cast<size_t>(b)].type == RichBlockType::ListItem;
    if (!any) return false;
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = std::max(0, first); b <= last; b++) {
            RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
            if (block.type != RichBlockType::ListItem) continue;
            block.type = RichBlockType::Paragraph;
            block.orderedList = false;
            block.listLevel = 0;
            block.checkbox = block.checked = false;
        }
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::GetCellShading(std::string& colour) const {
    return GetCellShading(RichTableScope::Cells, colour);
}

bool UCRichDocumentEditor::SetCellShading(const std::string& colour) {
    return SetCellShading(RichTableScope::Cells, colour);
}

bool UCRichDocumentEditor::GetCellShading(RichTableScope scope, std::string& colour) const {
    const std::vector<RichDocPosition> cells = CellsOfScope(scope);
    if (cells.empty()) return false;
    const RichTableCell* own = CellOf(*doc, scope == RichTableScope::Cells ? caret : cells.front());
    if (!own) return false;
    colour = own->backgroundColor;
    for (const RichDocPosition& at : cells)
        if (const RichTableCell* cell = CellOf(*doc, at); cell && cell->backgroundColor != colour) return false;
    return true;
}

bool UCRichDocumentEditor::SetCellShading(RichTableScope tableScope, const std::string& colour) {
    const std::vector<RichDocPosition> cells = CellsOfScope(tableScope);
    bool differs = false;
    for (const RichDocPosition& at : cells)
        if (const RichTableCell* cell = CellOf(*doc, at); cell && cell->backgroundColor != colour) differs = true;
    if (!differs) return false;
    {
        EditScope scope(*this, caret.blockIndex, 1);
        RichDocBlock& table = doc->blocks[static_cast<size_t>(caret.blockIndex)];
        for (const RichDocPosition& at : cells) {
            if (at.blockIndex != caret.blockIndex || at.cellRow < 0 ||
                at.cellRow >= static_cast<int>(table.tableRows.size()))
                continue;
            RichTableRow& row = table.tableRows[static_cast<size_t>(at.cellRow)];
            if (at.cellColumn < 0 || at.cellColumn >= static_cast<int>(row.cells.size())) continue;
            row.cells[static_cast<size_t>(at.cellColumn)].backgroundColor = colour;
        }
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

// ===== CELL BORDERS =====

namespace {

// Where a cell sits: the grid rows and columns it covers, ends included.
struct CellExtent { int top = 0, left = 0, bottom = 0, right = 0; };

template <typename Block>
auto& CellAtPosition(Block& table, const RichDocPosition& at) {
    return table.tableRows[static_cast<size_t>(at.cellRow)].cells[static_cast<size_t>(at.cellColumn)];
}

bool ExtentOf(const RichDocBlock& table, const RichTableGrid& grid, int row, int cellIndex, CellExtent& out) {
    if (!grid.OriginOf(row, cellIndex, out.top, out.left)) return false;
    const RichTableCell& cell = table.tableRows[static_cast<size_t>(row)].cells[static_cast<size_t>(cellIndex)];
    out.bottom = std::min(out.top + std::max(1, cell.rowSpan), grid.rowCount) - 1;
    out.right = std::min(out.left + std::max(1, cell.columnSpan), grid.columnCount) - 1;
    return true;
}

// Every line of every cell `line`: what a table on the view's grid looks
// like, as lines of its own.
void GiveOwnLines(RichDocBlock& table, const RichBorder& line) {
    if (table.tableBordersFromDocument) return;
    for (RichTableRow& row : table.tableRows)
        for (RichTableCell& cell : row.cells) cell.borderTop = cell.borderBottom = cell.borderLeft = cell.borderRight = line;
    table.tableBordersFromDocument = true;
}

// Which side of a cell a line is, and whether it lies at the edge of the
// scope's cells or between two of them.
enum class CellSide { Top, Bottom, Left, Right };

template <typename Cell>
auto& SideOf(Cell& cell, CellSide side) {
    switch (side) {
        case CellSide::Top: return cell.borderTop;
        case CellSide::Bottom: return cell.borderBottom;
        case CellSide::Left: return cell.borderLeft;
        default: return cell.borderRight;
    }
}

CellSide Facing(CellSide side) {
    switch (side) {
        case CellSide::Top: return CellSide::Bottom;
        case CellSide::Bottom: return CellSide::Top;
        case CellSide::Left: return CellSide::Right;
        default: return CellSide::Left;
    }
}

// Calls `take(cell, extent, side, inside, neighbours)` for each side of each
// cell of `cells`: `inside` when a cell of the scope is on its other side,
// `neighbours` the (row, cellIndex) of the cells there, in the scope or not.
template <typename Take>
void ForEachSide(const RichDocBlock& table, const RichTableGrid& grid, const std::vector<RichDocPosition>& cells, Take take) {
    std::vector<char> covered(static_cast<size_t>(grid.rowCount) * static_cast<size_t>(grid.columnCount), 0);
    auto slot = [&](int r, int c) -> char& {
        return covered[static_cast<size_t>(r) * static_cast<size_t>(grid.columnCount) + static_cast<size_t>(c)];
    };
    std::vector<CellExtent> extents(cells.size());
    for (size_t i = 0; i < cells.size(); ++i) {
        if (!ExtentOf(table, grid, cells[i].cellRow, cells[i].cellColumn, extents[i])) continue;
        for (int r = extents[i].top; r <= extents[i].bottom; ++r)
            for (int c = extents[i].left; c <= extents[i].right; ++c) slot(r, c) = 1;
    }
    for (size_t i = 0; i < cells.size(); ++i) {
        const CellExtent& e = extents[i];
        for (CellSide side : {CellSide::Top, CellSide::Bottom, CellSide::Left, CellSide::Right}) {
            const bool across = side == CellSide::Top || side == CellSide::Bottom;
            const int beside = side == CellSide::Top ? e.top - 1 : side == CellSide::Bottom ? e.bottom + 1
                             : side == CellSide::Left ? e.left - 1 : e.right + 1;
            bool inside = beside >= 0 && beside < (across ? grid.rowCount : grid.columnCount);
            std::vector<std::pair<int, int>> neighbours;
            if (inside) {
                for (int along = across ? e.left : e.top; along <= (across ? e.right : e.bottom); ++along) {
                    const int r = across ? beside : along, c = across ? along : beside;
                    if (!slot(r, c)) inside = false;
                    int ownerRow = 0, ownerCell = 0;
                    if (!grid.CellAt(r, c, ownerRow, ownerCell)) continue;
                    const std::pair<int, int> id{ownerRow, ownerCell};
                    if (std::find(neighbours.begin(), neighbours.end(), id) == neighbours.end()) neighbours.push_back(id);
                }
            }
            take(cells[i], e, side, inside, neighbours);
        }
    }
}

bool IsLineWanted(const RichTableLines& lines, CellSide side, bool inside) {
    switch (side) {
        case CellSide::Top: return inside ? lines.insideHorizontal : lines.top;
        case CellSide::Bottom: return inside ? lines.insideHorizontal : lines.bottom;
        case CellSide::Left: return inside ? lines.insideVertical : lines.left;
        default: return inside ? lines.insideVertical : lines.right;
    }
}

bool SameTableLines(const RichDocBlock& a, const RichDocBlock& b) {
    if (a.tableBordersFromDocument != b.tableBordersFromDocument || a.tableRows.size() != b.tableRows.size()) return false;
    for (size_t r = 0; r < a.tableRows.size(); ++r) {
        if (a.tableRows[r].cells.size() != b.tableRows[r].cells.size()) return false;
        for (size_t c = 0; c < a.tableRows[r].cells.size(); ++c) {
            const RichTableCell &x = a.tableRows[r].cells[c], &y = b.tableRows[r].cells[c];
            if (!(x.borderTop == y.borderTop && x.borderBottom == y.borderBottom && x.borderLeft == y.borderLeft &&
                  x.borderRight == y.borderRight))
                return false;
        }
    }
    return true;
}

// The first row set as a header row, or as a plain one: bold, on `fill`. A
// cell without words keeps an empty bold run, so what is typed there is bold.
void SetHeaderLook(RichTableRow& row, bool header, const std::string& fill) {
    for (RichTableCell& cell : row.cells) {
        if (header && cell.runs.empty()) cell.runs.emplace_back();
        for (RichTextRun& run : cell.runs) run.bold = header;
        cell.backgroundColor = fill;
    }
}

constexpr const char* kHeaderFill = "#E7E6E6";

} // namespace

std::vector<RichDocPosition> UCRichDocumentEditor::CellsOfScope(RichTableScope scope) const {
    if (!caret.InCell()) return {};
    const RichDocBlock& table = doc->blocks[static_cast<size_t>(caret.blockIndex)];
    const RichTableGrid grid = BuildTableGrid(table);
    if (grid.rowCount == 0 || grid.columnCount == 0) return {};
    if (scope == RichTableScope::Table)
        return CellsInRect(table, caret.blockIndex, 0, 0, grid.rowCount - 1, grid.columnCount - 1);
    int top = 0, left = 0, bottom = 0, right = 0;
    if (!HasCellSelection() || !GetCellSelectionRect(top, left, bottom, right)) {
        CellExtent own;
        if (!ExtentOf(table, grid, caret.cellRow, caret.cellColumn, own)) return {};
        if (scope == RichTableScope::Cells) return {RichDocPosition(caret.blockIndex, caret.cellRow, caret.cellColumn, 0)};
        top = own.top, left = own.left, bottom = own.bottom, right = own.right;
    }
    if (scope == RichTableScope::Row) left = 0, right = grid.columnCount - 1;
    else if (scope == RichTableScope::Column) top = 0, bottom = grid.rowCount - 1;
    // A merged cell reaching into the row or column from outside it is one
    // of its cells too.
    std::vector<RichDocPosition> cells;
    for (int r = top; r <= bottom; ++r) {
        for (int c = left; c <= right; ++c) {
            int ownerRow = 0, ownerCell = 0;
            if (!grid.CellAt(r, c, ownerRow, ownerCell)) continue;
            const RichDocPosition at(caret.blockIndex, ownerRow, ownerCell, 0);
            if (std::find(cells.begin(), cells.end(), at) == cells.end()) cells.push_back(at);
        }
    }
    return cells;
}

bool UCRichDocumentEditor::GetCellBorders(RichTableScope scope, RichCellBorderState& out,
                                          const RichBorder& gridLine) const {
    out = RichCellBorderState();
    const std::vector<RichDocPosition> cells = CellsOfScope(scope);
    if (cells.empty()) return false;
    const RichDocBlock& table = doc->blocks[static_cast<size_t>(caret.blockIndex)];
    const bool ownLines = table.tableBordersFromDocument;     // else every line is the grid's
    const RichTableGrid grid = BuildTableGrid(table);
    bool top = true, bottom = true, left = true, right = true, horizontal = true, vertical = true;
    ForEachSide(table, grid, cells, [&](const RichDocPosition& at, const CellExtent&, CellSide side, bool inside,
                                        const std::vector<std::pair<int, int>>& neighbours) {
        // The line is there when either of the cells it lies between has it.
        const RichBorder* line = ownLines ? &SideOf(CellAtPosition(table, at), side) : &gridLine;
        if (!line->IsVisible() && !neighbours.empty()) {
            bool all = true;
            const RichBorder* theirs = nullptr;
            for (const auto& [r, c] : neighbours) {
                theirs = &SideOf(table.tableRows[static_cast<size_t>(r)].cells[static_cast<size_t>(c)], Facing(side));
                all = all && theirs->IsVisible();
            }
            if (all) line = theirs;
        }
        const bool visible = line->IsVisible();
        switch (side) {
            case CellSide::Top:
            case CellSide::Bottom:
                if (inside) { out.present.insideHorizontal = true; horizontal = horizontal && visible; }
                else if (side == CellSide::Top) { out.present.top = true; top = top && visible; }
                else { out.present.bottom = true; bottom = bottom && visible; }
                break;
            default:
                if (inside) { out.present.insideVertical = true; vertical = vertical && visible; }
                else if (side == CellSide::Left) { out.present.left = true; left = left && visible; }
                else { out.present.right = true; right = right && visible; }
                break;
        }
        if (!visible) return;
        if (!out.anyDrawn) {
            out.anyDrawn = true;
            out.line = *line;
            return;
        }
        out.widthMixed = out.widthMixed || std::fabs(line->widthPt - out.line.widthPt) > 0.01f;
        out.styleMixed = out.styleMixed || line->style != out.line.style;
        out.colorMixed = out.colorMixed || line->color != out.line.color;
    });
    out.drawn.top = out.present.top && top;
    out.drawn.bottom = out.present.bottom && bottom;
    out.drawn.left = out.present.left && left;
    out.drawn.right = out.present.right && right;
    out.drawn.insideHorizontal = out.present.insideHorizontal && horizontal;
    out.drawn.insideVertical = out.present.insideVertical && vertical;
    return true;
}

bool UCRichDocumentEditor::SetCellBorders(RichTableScope tableScope, const RichTableLines& lines, const RichBorder& line,
                                          const RichBorder& gridLine) {
    const std::vector<RichDocPosition> cells = CellsOfScope(tableScope);
    if (cells.empty() || !lines.Any()) return false;
    RichBorder wanted = line;
    if (!wanted.IsVisible()) wanted = RichBorder();      // no line has no colour either
    const RichDocBlock& before = doc->blocks[static_cast<size_t>(caret.blockIndex)];
    RichDocBlock table = before;
    GiveOwnLines(table, gridLine);
    const RichTableGrid grid = BuildTableGrid(table);
    ForEachSide(table, grid, cells, [&](const RichDocPosition& at, const CellExtent& extent, CellSide side, bool inside,
                                        const std::vector<std::pair<int, int>>& neighbours) {
        if (!IsLineWanted(lines, side, inside)) return;
        SideOf(CellAtPosition(table, at), side) = wanted;
        // The cell on the other side draws the same line: it is taken away
        // there too, and drawn there alike where that cell is not longer
        // than this one (its line would go on beside other cells).
        for (const auto& [r, c] : neighbours) {
            CellExtent other;
            if (!ExtentOf(table, grid, r, c, other)) continue;
            const bool across = side == CellSide::Top || side == CellSide::Bottom;
            const bool within = across ? other.left >= extent.left && other.right <= extent.right
                                       : other.top >= extent.top && other.bottom <= extent.bottom;
            if (wanted.IsVisible() && !within && !inside) continue;
            SideOf(table.tableRows[static_cast<size_t>(r)].cells[static_cast<size_t>(c)], Facing(side)) = wanted;
        }
    });
    if (SameTableLines(before, table)) return false;
    {
        EditScope scope(*this, caret.blockIndex, 1);
        doc->blocks[static_cast<size_t>(caret.blockIndex)] = std::move(table);
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::RestyleCellBorders(RichTableScope tableScope, const RichBorder& line, bool width, bool style,
                                              bool color, const RichBorder& gridLine) {
    const std::vector<RichDocPosition> cells = CellsOfScope(tableScope);
    if (cells.empty()) return false;
    const RichDocBlock& before = doc->blocks[static_cast<size_t>(caret.blockIndex)];
    RichDocBlock table = before;
    GiveOwnLines(table, gridLine);
    const RichTableGrid grid = BuildTableGrid(table);
    auto restyle = [&](RichBorder& side) {
        if (!side.IsVisible()) return;
        if (width) side.widthPt = std::max(0.0f, line.widthPt);
        if (style) side.style = line.style;
        if (color) side.color = line.color;
        if (!side.IsVisible()) side = RichBorder();
    };
    ForEachSide(table, grid, cells, [&](const RichDocPosition& at, const CellExtent&, CellSide side, bool inside,
                                        const std::vector<std::pair<int, int>>& neighbours) {
        restyle(SideOf(CellAtPosition(table, at), side));
        if (inside) return;      // the other cell of the scope restyles its own
        for (const auto& [r, c] : neighbours)
            restyle(SideOf(table.tableRows[static_cast<size_t>(r)].cells[static_cast<size_t>(c)], Facing(side)));
    });
    if (SameTableLines(before, table)) return false;
    {
        EditScope scope(*this, caret.blockIndex, 1);
        doc->blocks[static_cast<size_t>(caret.blockIndex)] = std::move(table);
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

// ===== TABLE DESIGNS =====

const std::vector<RichTableDesign>& RichTableDesigns() {
    static const std::vector<RichTableDesign> designs = []() {
        const RichBorder thin{0.5f, std::string(), RichBorderStyle::Solid};
        const RichBorder thick{1.5f, std::string(), RichBorderStyle::Solid};
        const RichBorder blue{0.5f, "#8EAADB", RichBorderStyle::Solid};
        const RichBorder none;
        std::vector<RichTableDesign> all;
        auto add = [&all](const char* id, const RichBorder& outerTop, const RichBorder& outerBottom,
                          const RichBorder& outerSides, const RichBorder& rows, const RichBorder& columns) -> RichTableDesign& {
            RichTableDesign design;
            design.id = id;
            design.outerTop = outerTop;
            design.outerBottom = outerBottom;
            design.outerSides = outerSides;
            design.rows = rows;
            design.columns = columns;
            all.push_back(design);
            return all.back();
        };
        add("grid", thin, thin, thin, thin, thin);
        add("none", none, none, none, none, none);
        add("frame", thin, thin, thin, none, none);
        add("rows", thin, thin, none, thin, none);
        {
            RichTableDesign& header = add("header", thin, thin, thin, thin, thin);
            header.headerRow = true;
            header.headerFill = kHeaderFill;
        }
        {
            RichTableDesign& book = add("threelines", thick, thick, none, none, none);
            book.headerRow = true;
            book.underHeader = RichBorder{0.75f, std::string(), RichBorderStyle::Solid};
        }
        {
            RichTableDesign& bands = add("bands", thin, thin, none, none, none);
            bands.headerRow = true;
            bands.underHeader = thin;
            bands.bandFill = "#F2F2F2";
        }
        {
            RichTableDesign& coloured = add("blue", blue, blue, blue, blue, blue);
            coloured.headerRow = true;
            coloured.headerFill = "#D9E2F3";
        }
        return all;
    }();
    return designs;
}

const RichTableDesign* FindRichTableDesign(const std::string& id) {
    for (const RichTableDesign& design : RichTableDesigns())
        if (design.id == id) return &design;
    return nullptr;
}

namespace {

void GiveDesign(RichDocBlock& table, const RichTableDesign& design) {
    const RichTableGrid grid = BuildTableGrid(table);
    const bool wasHeader = !table.tableRows.empty() && table.tableRows.front().header;
    table.tableBordersFromDocument = true;
    for (size_t r = 0; r < table.tableRows.size(); ++r) {
        RichTableRow& row = table.tableRows[r];
        const bool header = design.headerRow && r == 0;
        const size_t belowHeader = design.headerRow ? r - 1 : r;      // the header itself is not counted
        const std::string fill = header ? design.headerFill
                               : !design.bandFill.empty() && belowHeader % 2 == 0 ? design.bandFill : std::string();
        if (header || (wasHeader && r == 0)) SetHeaderLook(row, header, fill);
        row.header = header;
        for (size_t c = 0; c < row.cells.size(); ++c) {
            RichTableCell& cell = row.cells[c];
            cell.backgroundColor = fill;
            CellExtent e;
            if (!ExtentOf(table, grid, static_cast<int>(r), static_cast<int>(c), e)) continue;
            const bool ruled = design.headerRow && design.underHeader.IsVisible();
            cell.borderTop = e.top == 0 ? design.outerTop : ruled && e.top == 1 ? design.underHeader : design.rows;
            cell.borderBottom = e.bottom == grid.rowCount - 1 ? design.outerBottom
                              : ruled && e.bottom == 0 ? design.underHeader : design.rows;
            cell.borderLeft = e.left == 0 ? design.outerSides : design.columns;
            cell.borderRight = e.right == grid.columnCount - 1 ? design.outerSides : design.columns;
        }
    }
}

} // namespace

bool UCRichDocumentEditor::ApplyTableDesign(int blockIndex, const RichTableDesign& design) {
    if (blockIndex < 0 || blockIndex >= GetBlockCount()
        || doc->blocks[static_cast<size_t>(blockIndex)].type != RichBlockType::Table)
        return false;
    {
        EditScope scope(*this, blockIndex, 1);
        GiveDesign(doc->blocks[static_cast<size_t>(blockIndex)], design);
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();      // the caret's text may be bold now
    return true;
}

bool UCRichDocumentEditor::SetTableColumnWidths(int blockIndex, const std::vector<float>& widths,
                                                std::optional<float> tableWidthPt) {
    if (blockIndex < 0 || blockIndex >= GetBlockCount()) return false;
    const RichDocBlock& table = doc->blocks[static_cast<size_t>(blockIndex)];
    if (table.type != RichBlockType::Table) return false;
    if (static_cast<int>(widths.size()) != BuildTableGrid(table).columnCount) return false;
    for (float width : widths)
        if (!(width > 0.0f)) return false;
    const float width = tableWidthPt ? std::max(0.0f, *tableWidthPt) : table.tableWidthPt;
    const float percent = tableWidthPt ? 0.0f : table.tableWidthPercent;
    if (table.tableColumnWidths == widths && table.tableWidthPt == width && table.tableWidthPercent == percent
        && !table.tableAutoFit)
        return false;
    {
        EditScope scope(*this, blockIndex, 1);
        RichDocBlock& block = doc->blocks[static_cast<size_t>(blockIndex)];
        block.tableColumnWidths = widths;
        block.tableWidthPt = width;
        block.tableWidthPercent = percent;
        block.tableAutoFit = false;
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::SetPageSetup(const RichPageSetup& page) {
    if (!page.HasPage() || page == doc->page) return false;
    {
        EditScope scope(*this, 0, 0);
        scope.CapturePage();
        doc->page = page;
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::GetTableProperties(int blockIndex, RichTableProperties& out) const {
    if (blockIndex < 0 || blockIndex >= GetBlockCount()) return false;
    const RichDocBlock& block = doc->blocks[static_cast<size_t>(blockIndex)];
    if (block.type != RichBlockType::Table) return false;
    out = RichTableProperties();
    out.widthPercent = block.tableWidthPercent;
    out.widthPt = block.tableWidthPt;
    out.align = block.tableAlign;
    out.indentPt = block.tableIndentPt;
    out.autoFit = block.tableAutoFit;
    out.headerRow = !block.tableRows.empty() && block.tableRows.front().header;
    const RichTableCell* first = nullptr;
    for (const RichTableRow& row : block.tableRows) {
        if (!row.cells.empty()) { first = &row.cells.front(); break; }
    }
    if (block.tableBordersFromDocument) {
        // The width, colour and style of the first line a cell draws (0 when
        // none does), and whether every other side is of them too: a side
        // with no line differs in width from one with a line.
        out.borderWidthPt = 0.0f;
        out.borderColor = first ? first->borderTop.color : std::string();
        bool seen = false;
        for (const RichTableRow& row : block.tableRows) {
            for (const RichTableCell& cell : row.cells) {
                for (const RichBorder* side : {&cell.borderTop, &cell.borderBottom, &cell.borderLeft, &cell.borderRight}) {
                    if (!side->IsVisible()) continue;
                    if (!seen) {
                        out.borderWidthPt = side->widthPt;
                        out.borderColor = side->color;
                        out.borderStyle = side->style;
                    } else {
                        if (side->color != out.borderColor) out.borderColorMixed = true;
                        if (side->style != out.borderStyle) out.borderStyleMixed = true;
                    }
                    seen = true;
                }
            }
        }
        for (const RichTableRow& row : block.tableRows) {
            for (const RichTableCell& cell : row.cells) {
                for (const RichBorder* side : {&cell.borderTop, &cell.borderBottom, &cell.borderLeft, &cell.borderRight}) {
                    if (side->widthPt != out.borderWidthPt) out.borderWidthMixed = true;
                }
            }
        }
        if (!seen && first) out.borderStyle = first->borderTop.style;
    }
    if (first) {
        out.cellPaddingPt = first->paddingLeftPt;
        out.verticalAlign = first->verticalAlign;
        for (const RichTableRow& row : block.tableRows) {
            for (const RichTableCell& cell : row.cells) {
                for (float side : {cell.paddingTopPt, cell.paddingBottomPt, cell.paddingLeftPt, cell.paddingRightPt}) {
                    if (side != out.cellPaddingPt) out.cellPaddingMixed = true;
                }
                if (cell.verticalAlign != out.verticalAlign) out.verticalAlignMixed = true;
            }
        }
    }
    return true;
}

bool UCRichDocumentEditor::SetTableProperties(int blockIndex, const RichTableProperties& wanted) {
    // On the view's own grid there are no lines of the document's to have a
    // style: a style given with it changes nothing.
    RichTableProperties properties = wanted;
    if (properties.borderWidthPt < 0.0f) {
        properties.borderStyle = RichBorderStyle::Solid;
        properties.borderStyleMixed = false;
        properties.borderWidthMixed = properties.borderColorMixed = false;
    }
    RichTableProperties now;
    if (!GetTableProperties(blockIndex, now) || now == properties) return false;
    // A property is changed when its value is not the one read, or its mixed
    // flag was turned off (every line or cell to have it now). One left as
    // read stays as each line and cell had it.
    const bool linesFromDocument = properties.borderWidthPt >= 0.0f;
    const bool linesTurnedOn = linesFromDocument && now.borderWidthPt < 0.0f;
    auto changed = [](bool differs, bool wasMixed, bool isMixed) { return differs || (wasMixed && !isMixed); };
    const bool setWidth = linesTurnedOn ||
        changed(properties.borderWidthPt != now.borderWidthPt, now.borderWidthMixed, properties.borderWidthMixed);
    const bool setColour = linesTurnedOn ||
        changed(properties.borderColor != now.borderColor, now.borderColorMixed, properties.borderColorMixed);
    const bool setStyle = linesTurnedOn ||
        changed(properties.borderStyle != now.borderStyle, now.borderStyleMixed, properties.borderStyleMixed);
    const bool setPadding =
        changed(properties.cellPaddingPt != now.cellPaddingPt, now.cellPaddingMixed, properties.cellPaddingMixed);
    const bool setVertical =
        changed(properties.verticalAlign != now.verticalAlign, now.verticalAlignMixed, properties.verticalAlignMixed);
    {
        EditScope scope(*this, blockIndex, 1);
        RichDocBlock& block = doc->blocks[static_cast<size_t>(blockIndex)];
        block.tableWidthPercent = std::max(0.0f, properties.widthPercent);
        block.tableWidthPt = std::max(0.0f, properties.widthPt);
        block.tableAlign = properties.align;
        block.tableIndentPt = properties.indentPt;
        block.tableAutoFit = properties.autoFit;
        for (size_t r = 0; r < block.tableRows.size(); r++) {
            // The header is the first row's; turning it off clears every row's.
            block.tableRows[r].header = properties.headerRow && r == 0;
        }
        block.tableBordersFromDocument = linesFromDocument;
        // Where the document has the table's lines, it has its header's look
        // too: bold on a grey fill, or - switched off - neither.
        if (block.tableBordersFromDocument && properties.headerRow != now.headerRow && !block.tableRows.empty()) {
            RichTableRow& first = block.tableRows.front();
            const std::string fill = first.cells.empty() ? std::string() : first.cells.front().backgroundColor;
            SetHeaderLook(first, properties.headerRow, !properties.headerRow ? std::string() : fill.empty() ? kHeaderFill : fill);
        }
        const float lineWidth = std::max(0.0f, properties.borderWidthPt);
        const float padding = properties.cellPaddingPt >= 0.0f ? properties.cellPaddingPt : -1.0f;
        for (RichTableRow& row : block.tableRows) {
            for (RichTableCell& cell : row.cells) {
                if (linesFromDocument) {
                    for (RichBorder* side : {&cell.borderTop, &cell.borderBottom, &cell.borderLeft, &cell.borderRight}) {
                        if (setWidth) side->widthPt = lineWidth;
                        if (setColour) side->color = properties.borderColor;
                        if (setStyle) side->style = properties.borderStyle;
                    }
                }
                if (setPadding) cell.paddingTopPt = cell.paddingBottomPt = cell.paddingLeftPt = cell.paddingRightPt = padding;
                if (setVertical) cell.verticalAlign = properties.verticalAlign;
            }
        }
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

// ===== STRUCTURE =====

void UCRichDocumentEditor::InsertStructuralBlock(RichBlockType type) {
    RichDocRange selection = GetSelectionRange();
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        if (HasSelection()) DeleteRangeInternal(selection);

        RichDocBlock block;
        block.type = type;

        RichDocBlock& current = doc->blocks[caret.blockIndex];
        bool currentIsEmpty = IsTextBlockType(current.type) && RunsText(current.runs).empty();
        if (currentIsEmpty) {
            // Replace the empty paragraph the caret sits in, then leave a fresh
            // one after the inserted block so there is somewhere to type.
            doc->blocks[caret.blockIndex] = block;
        } else {
            SplitBlockInternal();
            doc->blocks.insert(doc->blocks.begin() + caret.blockIndex, block);
        }
        // Either way the structural block now sits at caret.blockIndex: the
        // empty paragraph was replaced by it, or it was inserted ahead of the
        // tail the split produced.
        int afterIndex = caret.blockIndex + 1;
        if (afterIndex >= GetBlockCount() || !IsTextBlock(afterIndex)) {
            RichDocBlock paragraph;
            paragraph.type = RichBlockType::Paragraph;
            doc->blocks.insert(doc->blocks.begin() + afterIndex, paragraph);
        }
        caret = ClampPosition({afterIndex, 0});
        anchor = caret;
    }
    NotifyChanged();
    NotifySelectionChanged();
}

// ===== TABLES =====

namespace {

RichTableCell FreshCell() {
    return RichTableCell{};
}

RichDocBlock EmptyTable(int rows, int columns) {
    RichDocBlock table;
    table.type = RichBlockType::Table;
    table.tableRows.resize(static_cast<size_t>(rows));
    for (RichTableRow& row : table.tableRows) row.cells.assign(static_cast<size_t>(columns), FreshCell());
    return table;
}

// An empty cell formatted like the cell covering (row, gridColumn), if any:
// a row or column added to a table with a document's borders gets the same
// frame and fill as its neighbours instead of a gap in the lines.
RichTableCell FreshCellLike(const RichDocBlock& table, int row, int gridColumn) {
    RichTableCell cell = FreshCell();
    const RichTableGrid grid = BuildTableGrid(table);
    if (grid.rowCount == 0 || grid.columnCount == 0) return cell;
    row = std::clamp(row, 0, grid.rowCount - 1);
    gridColumn = std::clamp(gridColumn, 0, grid.columnCount - 1);
    int ownerRow = 0, ownerCell = 0;
    if (grid.CellAt(row, gridColumn, ownerRow, ownerCell)) {
        const RichTableRow& model = table.tableRows[static_cast<size_t>(ownerRow)];
        const RichTableCell& like = model.cells[static_cast<size_t>(ownerCell)];
        cell.CopyCellFormat(like);
        // A cell added to a header row set in bold is typed in bold too.
        if (model.header && !like.runs.empty() && like.runs.front().bold) {
            cell.runs.emplace_back();
            cell.runs.back().bold = true;
        }
    }
    return cell;
}

// ===== THE LINES ROUND A ROW OR COLUMN THAT COMES OR GOES =====
// A new row copied from its neighbour copies that neighbour's lines with it,
// and at the edge of the table - or beside its header - those are not the
// lines between two rows: a table with only a frame got a line across it,
// one with a heavy last line got two. So the lines round a new row are set
// from what the table draws there: a row put between two others repeats the
// line it splits, one put at the edge takes the edge's line, and the line
// left inside is the one the table has between its other rows. `rows` false:
// the same for columns.
struct TableEdges {
    RichDocBlock& table;
    RichTableGrid grid;
    bool rows;

    TableEdges(RichDocBlock& t, bool r) : table(t), grid(BuildTableGrid(t)), rows(r) {}
    int Count() const { return rows ? grid.rowCount : grid.columnCount; }
    int Along() const { return rows ? grid.columnCount : grid.rowCount; }
    RichTableCell* Cell(int line, int along) const {
        if (line < 0 || line >= Count()) return nullptr;
        int r = 0, c = 0;
        if (!grid.CellAt(rows ? line : along, rows ? along : line, r, c)) return nullptr;
        return &table.tableRows[static_cast<size_t>(r)].cells[static_cast<size_t>(c)];
    }
    RichBorder& Before(RichTableCell& cell) const { return rows ? cell.borderTop : cell.borderLeft; }
    RichBorder& After(RichTableCell& cell) const { return rows ? cell.borderBottom : cell.borderRight; }
    bool IsHeader(int line) const {
        return rows && line >= 0 && line < static_cast<int>(table.tableRows.size()) && table.tableRows[static_cast<size_t>(line)].header;
    }
};

void SetInsertedLines(RichDocBlock& table, bool rows, int inserted) {
    if (!table.tableBordersFromDocument) return;
    const TableEdges edges(table, rows);
    const int count = edges.Count();
    if (count < 2 || inserted < 0 || inserted >= count) return;
    // With no other line between rows to go by: a neighbour with a line on
    // both sides has one between too, the thinner of them; else none.
    auto guess = [&](RichTableCell& cell) {
        const RichBorder &before = edges.Before(cell), &after = edges.After(cell);
        if (!before.IsVisible() || !after.IsVisible()) return RichBorder();
        return before.widthPt < after.widthPt ? before : after;
    };
    for (int along = 0; along < edges.Along(); ++along) {
        RichTableCell* fresh = edges.Cell(inserted, along);
        RichTableCell* previous = edges.Cell(inserted - 1, along);
        RichTableCell* next = edges.Cell(inserted + 1, along);
        if (!fresh || fresh == previous || fresh == next || (previous && previous == next)) continue;   // inside a merged cell
        if (previous && next) {
            const RichBorder split = edges.After(*previous).IsVisible() ? edges.After(*previous) : edges.Before(*next);
            RichBorder below = split;
            if (edges.IsHeader(inserted - 1)) below = inserted + 1 < count - 1 ? edges.After(*next) : guess(*next);
            edges.Before(*fresh) = edges.After(*previous) = split;
            edges.After(*fresh) = edges.Before(*next) = below;
        } else if (previous) {
            const RichBorder outer = edges.After(*previous);
            const RichBorder inner = inserted - 1 >= 1 && !edges.IsHeader(inserted - 2) ? edges.Before(*previous) : guess(*previous);
            edges.After(*fresh) = outer;
            edges.Before(*fresh) = edges.After(*previous) = edges.IsHeader(inserted - 1) ? outer : inner;
        } else if (next) {
            const RichBorder outer = edges.Before(*next);
            const RichBorder inner = inserted + 1 < count - 1 && !edges.IsHeader(inserted + 1) ? edges.After(*next) : guess(*next);
            edges.Before(*fresh) = outer;
            edges.After(*fresh) = edges.Before(*next) = inner;
        }
    }
}

// The outer lines of the first or last row (column) that is about to go, for
// the one that takes its place at the edge.
std::vector<RichBorder> EdgeLinesOf(RichDocBlock& table, bool rows, int line) {
    const TableEdges edges(table, rows);
    std::vector<RichBorder> lines;
    if (!table.tableBordersFromDocument || (line != 0 && line != edges.Count() - 1)) return lines;
    for (int along = 0; along < edges.Along(); ++along) {
        RichTableCell* cell = edges.Cell(line, along);
        lines.push_back(!cell ? RichBorder() : line == 0 ? edges.Before(*cell) : edges.After(*cell));
    }
    return lines;
}

void SetEdgeLines(RichDocBlock& table, bool rows, bool first, const std::vector<RichBorder>& lines) {
    if (lines.empty() || table.tableRows.empty()) return;
    const TableEdges edges(table, rows);
    for (int along = 0; along < edges.Along() && along < static_cast<int>(lines.size()); ++along) {
        RichTableCell* cell = edges.Cell(first ? 0 : edges.Count() - 1, along);
        if (!cell) continue;
        (first ? edges.Before(*cell) : edges.After(*cell)) = lines[static_cast<size_t>(along)];
    }
}

// Index in `row`'s cell vector at which a cell starting at `gridColumn`
// belongs: after every cell of that row whose own column is to its left.
int CellInsertIndexForColumn(const RichTableGrid& grid, int row, int gridColumn) {
    int index = 0;
    for (int c = 0; c < gridColumn && c < grid.columnCount; ++c) {
        const RichTableGridSlot& slot = grid.At(row, c);
        if (slot.origin && slot.row == row) index++;
    }
    return index;
}

// Puts an empty 1x1 cell into row `row` before the row's cells that start at
// or after `gridColumn`: into that slot when it is free, or - a span still
// covering it, as SplitTableCell has it - where it lands once the span goes.
void InsertFreshCellAt(RichDocBlock& table, int row, int gridColumn) {
    const RichTableGrid grid = BuildTableGrid(table);
    if (row < 0 || row >= static_cast<int>(table.tableRows.size())) return;
    RichTableRow& modelRow = table.tableRows[static_cast<size_t>(row)];
    const int at = std::min(CellInsertIndexForColumn(grid, row, gridColumn),
                            static_cast<int>(modelRow.cells.size()));
    // Formatted like its left neighbour (or the right one at the left edge).
    RichTableCell cell = FreshCellLike(table, row, gridColumn > 0 ? gridColumn - 1 : gridColumn + 1);
    modelRow.cells.insert(modelRow.cells.begin() + at, std::move(cell));
}

} // namespace

RichTableGrid UCRichDocumentEditor::TableGrid(int blockIndex) const {
    if (blockIndex < 0 || blockIndex >= GetBlockCount()) return RichTableGrid{};
    return BuildTableGrid(doc->blocks[static_cast<size_t>(blockIndex)]);
}

bool UCRichDocumentEditor::CaretGridPosition(int& outRow, int& outColumn) const {
    if (!caret.InCell()) return false;
    const RichTableGrid grid = TableGrid(caret.blockIndex);
    return grid.OriginOf(caret.cellRow, caret.cellColumn, outRow, outColumn);
}

int UCRichDocumentEditor::InsertTable(int rows, int columns, bool headerRow) {
    if (rows < 1 || columns < 1) return -1;
    RichDocBlock table = EmptyTable(rows, columns);
    table.tableRows.front().header = headerRow;
    return InsertTableBlock(std::move(table));
}

int UCRichDocumentEditor::InsertTable(int rows, int columns, const RichTableDesign& design) {
    if (rows < 1 || columns < 1) return -1;
    RichDocBlock table = EmptyTable(rows, columns);
    GiveDesign(table, design);
    return InsertTableBlock(std::move(table));
}

int UCRichDocumentEditor::InsertTableBlock(RichDocBlock table) {
    RichDocRange selection = GetSelectionRange();
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    int tableIndex = -1;
    {
        EditScope scope(*this, first, count);
        if (HasSelection()) DeleteRangeInternal(selection);

        RichDocBlock& current = doc->blocks[static_cast<size_t>(caret.blockIndex)];
        const bool currentIsEmpty = IsTextBlockType(current.type) && RunsText(current.runs).empty();
        if (currentIsEmpty) {
            doc->blocks[static_cast<size_t>(caret.blockIndex)] = table;
        } else {
            SplitBlockInternal();
            doc->blocks.insert(doc->blocks.begin() + caret.blockIndex, table);
        }
        tableIndex = caret.blockIndex;

        // A table is not something you can type after unless a paragraph
        // follows it, and a document ending in one would trap the caret.
        const int afterIndex = tableIndex + 1;
        if (afterIndex >= GetBlockCount() || !IsTextBlock(afterIndex)) {
            RichDocBlock paragraph;
            paragraph.type = RichBlockType::Paragraph;
            doc->blocks.insert(doc->blocks.begin() + afterIndex, paragraph);
        }
        // Unlike a rule or a page break, a table is something you fill in, so
        // the caret goes into its first cell rather than past it.
        caret = RichDocPosition(tableIndex, 0, 0, 0);
        anchor = caret;
    }
    NotifyChanged();
    NotifySelectionChanged();
    return tableIndex;
}

bool UCRichDocumentEditor::InsertTableRow(int blockIndex, int row, bool below) {
    const RichTableGrid grid = TableGrid(blockIndex);
    if (grid.rowCount == 0) return false;
    if (row < 0 || row >= grid.rowCount) return false;

    const int newRow = below ? row + 1 : row;
    {
        EditScope scope(*this, blockIndex, 1);
        RichDocBlock& table = doc->blocks[static_cast<size_t>(blockIndex)];

        // A cell reaching across the new boundary grows by a row instead of
        // being split: its text lives in one place and cannot be in two rows.
        std::vector<bool> coveredColumn(static_cast<size_t>(grid.columnCount), false);
        std::vector<std::pair<int, int>> growing;       // (row, cellIndex), deduped
        for (int c = 0; c < grid.columnCount; ++c) {
            const RichTableGridSlot& slot = grid.At(newRow - 1, c);
            if (!slot.Occupied()) continue;
            const RichTableCell& cell = table.tableRows[static_cast<size_t>(slot.row)]
                                             .cells[static_cast<size_t>(slot.cellIndex)];
            const int lastRow = slot.row + std::max(1, cell.rowSpan) - 1;
            if (slot.row >= newRow || lastRow < newRow) continue;
            coveredColumn[static_cast<size_t>(c)] = true;
            const std::pair<int, int> id{slot.row, slot.cellIndex};
            if (std::find(growing.begin(), growing.end(), id) == growing.end()) {
                growing.push_back(id);
            }
        }
        for (const auto& [r, cellIndex] : growing) {
            RichTableCell& cell = table.tableRows[static_cast<size_t>(r)]
                                       .cells[static_cast<size_t>(cellIndex)];
            cell.rowSpan = std::max(1, cell.rowSpan) + 1;
        }

        // The new row supplies cells only for the columns no span covers.
        // Below a header row the row under it is the model, not the header.
        const int model = below && table.tableRows[static_cast<size_t>(row)].header && row + 1 < grid.rowCount ? row + 1 : row;
        RichTableRow fresh;
        for (int c = 0; c < grid.columnCount; ++c) {
            // Formatted like the cell of the row it was inserted next to.
            if (!coveredColumn[static_cast<size_t>(c)]) fresh.cells.push_back(FreshCellLike(table, model, c));
        }
        table.tableRows.insert(table.tableRows.begin() + newRow, std::move(fresh));
        SetInsertedLines(table, true, newRow);

        // A caret below the insertion point is now a row further down.
        if (caret.blockIndex == blockIndex && caret.InCell() && caret.cellRow >= newRow) {
            caret.cellRow++;
            anchor = caret;
        }
    }
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::DeleteTableRow(int blockIndex, int row) {
    const RichTableGrid grid = TableGrid(blockIndex);
    if (grid.rowCount == 0) return false;
    if (row < 0 || row >= grid.rowCount) return false;

    // The last row taking the table with it is the only sane end state: a table
    // with no rows has no cell to put the caret in.
    if (grid.rowCount == 1) {
        DeleteBlock(blockIndex);
        return true;
    }

    {
        EditScope scope(*this, blockIndex, 1);
        RichDocBlock& table = doc->blocks[static_cast<size_t>(blockIndex)];

        // Cells starting in this row but reaching below it have to survive, so
        // they move into the next row one span shorter. Collected first, in
        // column order, because moving them invalidates cell indices.
        struct Moving { int column; RichTableCell cell; };
        std::vector<Moving> moving;
        std::vector<std::pair<int, int>> shrinking;     // spans crossing from above

        for (int c = 0; c < grid.columnCount; ++c) {
            const RichTableGridSlot& slot = grid.At(row, c);
            if (!slot.Occupied() || !slot.origin) {
                if (slot.Occupied() && slot.row < row) {
                    const std::pair<int, int> id{slot.row, slot.cellIndex};
                    if (std::find(shrinking.begin(), shrinking.end(), id) == shrinking.end()) {
                        shrinking.push_back(id);
                    }
                }
                continue;
            }
            const RichTableCell& cell = table.tableRows[static_cast<size_t>(row)]
                                             .cells[static_cast<size_t>(slot.cellIndex)];
            if (std::max(1, cell.rowSpan) > 1) {
                RichTableCell moved = cell;
                moved.rowSpan = std::max(1, cell.rowSpan) - 1;
                moving.push_back(Moving{c, std::move(moved)});
            }
        }
        for (const auto& [r, cellIndex] : shrinking) {
            RichTableCell& cell = table.tableRows[static_cast<size_t>(r)]
                                       .cells[static_cast<size_t>(cellIndex)];
            cell.rowSpan = std::max(1, std::max(1, cell.rowSpan) - 1);
        }

        const std::vector<RichBorder> edge = EdgeLinesOf(table, true, row);
        table.tableRows.erase(table.tableRows.begin() + row);

        // Re-home the survivors into what is now `row`, each at the index its
        // column calls for. Rightmost first so earlier insertions do not shift
        // the indices computed for later ones.
        for (auto it = moving.rbegin(); it != moving.rend(); ++it) {
            const RichTableGrid after = BuildTableGrid(table);
            RichTableRow& target = table.tableRows[static_cast<size_t>(row)];
            const int at = std::min(CellInsertIndexForColumn(after, row, it->column),
                                    static_cast<int>(target.cells.size()));
            target.cells.insert(target.cells.begin() + at, it->cell);
        }
        SetEdgeLines(table, true, row == 0, edge);

        if (caret.blockIndex == blockIndex && caret.InCell()) {
            if (caret.cellRow > row) caret.cellRow--;
            caret = ClampPosition(caret);
            anchor = caret;
        }
    }
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::InsertTableColumn(int blockIndex, int gridColumn, bool right) {
    const RichTableGrid grid = TableGrid(blockIndex);
    if (grid.columnCount == 0) return false;
    if (gridColumn < 0 || gridColumn >= grid.columnCount) return false;

    const int newColumn = right ? gridColumn + 1 : gridColumn;
    {
        EditScope scope(*this, blockIndex, 1);
        RichDocBlock& table = doc->blocks[static_cast<size_t>(blockIndex)];

        // Walk bottom-up so the fresh cells inserted for one row never shift
        // the indices the grid reported for another.
        for (int r = grid.rowCount - 1; r >= 0; --r) {
            const RichTableGridSlot& slot = grid.At(r, newColumn - 1);
            bool grew = false;
            if (slot.Occupied()) {
                RichTableCell& cell = table.tableRows[static_cast<size_t>(slot.row)]
                                           .cells[static_cast<size_t>(slot.cellIndex)];
                int originRow = 0, originColumn = 0;
                if (grid.OriginOf(slot.row, slot.cellIndex, originRow, originColumn)) {
                    const int lastColumn = originColumn + std::max(1, cell.columnSpan) - 1;
                    if (originColumn < newColumn && lastColumn >= newColumn) {
                        // Only the row that owns the cell may grow it, or a cell
                        // spanning three rows would be widened three times.
                        if (slot.row == r) cell.columnSpan = std::max(1, cell.columnSpan) + 1;
                        grew = true;
                    }
                }
            }
            if (!grew) InsertFreshCellAt(table, r, newColumn);
        }
        // The new column takes the width of the one it was inserted beside,
        // so the document's own column proportions survive the edit.
        std::vector<float>& widths = table.tableColumnWidths;
        if (static_cast<int>(widths.size()) == grid.columnCount) {
            widths.insert(widths.begin() + newColumn, widths[static_cast<size_t>(gridColumn)]);
        }
        SetInsertedLines(table, false, newColumn);

        if (caret.blockIndex == blockIndex && caret.InCell()) {
            // The caret's cell may have gained an index if a fresh cell landed
            // to its left in the same row.
            const RichTableGrid after = BuildTableGrid(table);
            int caretColumn = 0, caretRow = 0;
            if (grid.OriginOf(caret.cellRow, caret.cellColumn, caretRow, caretColumn)) {
                const int shifted = caretColumn >= newColumn ? caretColumn + 1 : caretColumn;
                int ownerRow = 0, ownerCell = 0;
                if (after.CellAt(caret.cellRow, shifted, ownerRow, ownerCell)) {
                    caret.cellRow = ownerRow;
                    caret.cellColumn = ownerCell;
                }
            }
            caret = ClampPosition(caret);
            anchor = caret;
        }
    }
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::DeleteTableColumn(int blockIndex, int gridColumn) {
    const RichTableGrid grid = TableGrid(blockIndex);
    if (grid.columnCount == 0) return false;
    if (gridColumn < 0 || gridColumn >= grid.columnCount) return false;

    if (grid.columnCount == 1) {
        DeleteBlock(blockIndex);
        return true;
    }

    {
        EditScope scope(*this, blockIndex, 1);
        RichDocBlock& table = doc->blocks[static_cast<size_t>(blockIndex)];

        const std::vector<RichBorder> edge = EdgeLinesOf(table, false, gridColumn);
        std::vector<std::pair<int, int>> narrowing;  // spans that lose a column
        std::vector<std::pair<int, int>> removing;   // cells that go entirely
        for (int r = 0; r < grid.rowCount; ++r) {
            const RichTableGridSlot& slot = grid.At(r, gridColumn);
            if (!slot.Occupied()) continue;
            const RichTableCell& cell = table.tableRows[static_cast<size_t>(slot.row)]
                                             .cells[static_cast<size_t>(slot.cellIndex)];
            const std::pair<int, int> id{slot.row, slot.cellIndex};
            auto& target = std::max(1, cell.columnSpan) > 1 ? narrowing : removing;
            if (std::find(target.begin(), target.end(), id) == target.end()) {
                target.push_back(id);
            }
        }
        std::vector<float>& widths = table.tableColumnWidths;
        if (static_cast<int>(widths.size()) == grid.columnCount) {
            widths.erase(widths.begin() + gridColumn);
        }
        for (const auto& [r, cellIndex] : narrowing) {
            RichTableCell& cell = table.tableRows[static_cast<size_t>(r)]
                                       .cells[static_cast<size_t>(cellIndex)];
            cell.columnSpan = std::max(1, std::max(1, cell.columnSpan) - 1);
        }
        // Highest index first: erasing a cell shifts everything after it.
        std::sort(removing.begin(), removing.end(),
                  [](const auto& a, const auto& b) {
                      return a.first != b.first ? a.first < b.first : a.second > b.second;
                  });
        for (const auto& [r, cellIndex] : removing) {
            RichTableRow& modelRow = table.tableRows[static_cast<size_t>(r)];
            if (cellIndex < static_cast<int>(modelRow.cells.size())) {
                modelRow.cells.erase(modelRow.cells.begin() + cellIndex);
            }
        }
        // A row left with no cells at all is a row with nothing in it.
        table.tableRows.erase(
            std::remove_if(table.tableRows.begin(), table.tableRows.end(),
                           [](const RichTableRow& r) { return r.cells.empty(); }),
            table.tableRows.end());
        SetEdgeLines(table, false, gridColumn == 0, edge);

        if (table.tableRows.empty()) {
            doc->blocks.erase(doc->blocks.begin() + blockIndex);
            EnsureNotEmpty();
            caret = ClampPosition(RichDocPosition(std::min(blockIndex, GetBlockCount() - 1), 0));
            anchor = caret;
        } else if (caret.blockIndex == blockIndex && caret.InCell()) {
            caret = ClampPosition(caret);
            anchor = caret;
        }
    }
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::MergeTableCells(int blockIndex, int row, int cellIndex,
                                           int extraColumns, int extraRows) {
    if (extraColumns < 0 || extraRows < 0) return false;
    if (extraColumns == 0 && extraRows == 0) return false;

    const RichTableGrid grid = TableGrid(blockIndex);
    if (grid.rowCount == 0) return false;
    int top = 0, left = 0;
    if (!grid.OriginOf(row, cellIndex, top, left)) return false;

    const RichDocBlock& readOnly = doc->blocks[static_cast<size_t>(blockIndex)];
    const RichTableCell& anchorCell = readOnly.tableRows[static_cast<size_t>(row)]
                                              .cells[static_cast<size_t>(cellIndex)];
    const int bottom = top + std::max(1, anchorCell.rowSpan) - 1 + extraRows;
    const int rightColumn = left + std::max(1, anchorCell.columnSpan) - 1 + extraColumns;
    if (bottom >= grid.rowCount || rightColumn >= grid.columnCount) return false;

    // Every cell the rectangle touches must sit entirely inside it. Otherwise
    // the merge would need half of somebody else's span, which the model cannot
    // express - so it is refused rather than approximated.
    std::vector<std::pair<int, int>> absorbed;
    for (int r = top; r <= bottom; ++r) {
        for (int c = left; c <= rightColumn; ++c) {
            const RichTableGridSlot& slot = grid.At(r, c);
            if (!slot.Occupied()) return false;         // ragged row: nothing to merge with
            const RichTableCell& cell = readOnly.tableRows[static_cast<size_t>(slot.row)]
                                                .cells[static_cast<size_t>(slot.cellIndex)];
            int cellTop = 0, cellLeft = 0;
            if (!grid.OriginOf(slot.row, slot.cellIndex, cellTop, cellLeft)) return false;
            const int cellBottom = cellTop + std::max(1, cell.rowSpan) - 1;
            const int cellRight = cellLeft + std::max(1, cell.columnSpan) - 1;
            if (cellTop < top || cellLeft < left || cellBottom > bottom || cellRight > rightColumn) {
                return false;
            }
            const std::pair<int, int> id{slot.row, slot.cellIndex};
            if (id != std::pair<int, int>{row, cellIndex} &&
                std::find(absorbed.begin(), absorbed.end(), id) == absorbed.end()) {
                absorbed.push_back(id);
            }
        }
    }

    {
        EditScope scope(*this, blockIndex, 1);
        RichDocBlock& table = doc->blocks[static_cast<size_t>(blockIndex)];
        RichTableCell& keep = table.tableRows[static_cast<size_t>(row)]
                                   .cells[static_cast<size_t>(cellIndex)];

        // The absorbed cells' text is appended rather than discarded: merging
        // cells is a layout decision, and losing what somebody wrote in them
        // would be a silent deletion.
        for (const auto& [r, ci] : absorbed) {
            const RichTableCell& source = table.tableRows[static_cast<size_t>(r)]
                                               .cells[static_cast<size_t>(ci)];
            if (RunsText(source.runs).empty()) continue;
            bool first = true;
            for (const RichTextRun& run : source.runs) {
                RichTextRun copy = run;
                if (first) {
                    copy.lineBreakBefore = !RunsText(keep.runs).empty();
                    first = false;
                }
                keep.runs.push_back(std::move(copy));
            }
        }
        keep.columnSpan = rightColumn - left + 1;
        keep.rowSpan = bottom - top + 1;

        std::vector<std::pair<int, int>> ordered = absorbed;
        std::sort(ordered.begin(), ordered.end(),
                  [](const auto& a, const auto& b) {
                      return a.first != b.first ? a.first < b.first : a.second > b.second;
                  });
        for (const auto& [r, ci] : ordered) {
            RichTableRow& modelRow = table.tableRows[static_cast<size_t>(r)];
            if (ci < static_cast<int>(modelRow.cells.size())) {
                modelRow.cells.erase(modelRow.cells.begin() + ci);
            }
        }

        // The caret may have been in a cell that no longer exists, and the
        // surviving cell's own index may have moved. Either way the caret
        // belongs in the merged cell; it keeps its offset only if it was
        // already there, since any other offset meant another cell's text.
        const bool caretWasInKeptCell =
            caret.blockIndex == blockIndex && caret.cellRow == row && caret.cellColumn == cellIndex;
        const RichTableGrid after = BuildTableGrid(table);
        int ownerRow = 0, ownerCell = 0;
        if (after.CellAt(top, left, ownerRow, ownerCell)) {
            caret = ClampPosition(RichDocPosition(blockIndex, ownerRow, ownerCell,
                                                  caretWasInKeptCell ? caret.byteOffset : 0));
        } else {
            caret = ClampPosition(caret);
        }
        anchor = caret;
    }
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::SplitTableCell(int blockIndex, int row, int cellIndex) {
    const RichTableGrid grid = TableGrid(blockIndex);
    if (grid.rowCount == 0) return false;
    int top = 0, left = 0;
    if (!grid.OriginOf(row, cellIndex, top, left)) return false;

    const RichTableCell& readOnly = doc->blocks[static_cast<size_t>(blockIndex)]
                                       .tableRows[static_cast<size_t>(row)]
                                       .cells[static_cast<size_t>(cellIndex)];
    const int rowSpan = std::max(1, readOnly.rowSpan);
    const int columnSpan = std::max(1, readOnly.columnSpan);
    if (rowSpan == 1 && columnSpan == 1) return false;      // nothing merged to undo

    {
        EditScope scope(*this, blockIndex, 1);
        RichDocBlock& table = doc->blocks[static_cast<size_t>(blockIndex)];
        // Every slot the cell gives up needs a cell of its own. They are put
        // in while the span still covers those slots: a row's cells fill the
        // free slots in order, so with the span gone first the cells after it
        // slid left into the freed slots, and the row came out a cell short
        // at its end. The text stays with the top-left one, where it was
        // written.
        for (int r = top; r < top + rowSpan; ++r) {
            for (int c = left; c < left + columnSpan; ++c) {
                if (r == top && c == left) continue;
                InsertFreshCellAt(table, r, c);
            }
        }
        table.tableRows[static_cast<size_t>(row)].cells[static_cast<size_t>(cellIndex)].rowSpan = 1;
        table.tableRows[static_cast<size_t>(row)].cells[static_cast<size_t>(cellIndex)].columnSpan = 1;
        caret = ClampPosition(caret);
        anchor = caret;
    }
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

void UCRichDocumentEditor::InsertHorizontalRule() {
    InsertStructuralBlock(RichBlockType::HorizontalRule);
}

void UCRichDocumentEditor::InsertPageBreak() {
    InsertStructuralBlock(RichBlockType::PageBreak);
}

int UCRichDocumentEditor::InsertInlineImage(const std::string& name,
                                            const std::string& mimeType,
                                            const std::vector<uint8_t>& data,
                                            const std::string& altText) {
    if (data.empty()) return -1;
    // A picture in the line is a run, so it goes in exactly where typed text
    // would: same container, same offset, same undo step.
    if (!IsTextContainer(caret)) return -1;
    const int mediaIndex = doc->AddMedia(name, mimeType, data);

    RichTextRun picture;
    picture.text = RichTextRun::kObjectReplacement;
    picture.mediaIndex = mediaIndex;
    picture.imageAltText = altText;
    int width = 0, height = 0;
    if (UCRichDocument::SniffImagePixelSize(data, width, height)) {
        picture.imageWidthPt = static_cast<float>(width) * 72.0f / 96.0f;    // a pixel at 96 DPI
        picture.imageHeightPt = static_cast<float>(height) * 72.0f / 96.0f;
    }

    RichDocRange selection = GetSelectionRange();
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        if (HasSelection()) DeleteRangeInternal(selection);
        std::vector<RichTextRun>* runs = MutableRunsAt(caret);
        if (!runs) return -1;
        InsertIntoRuns(*runs, caret.byteOffset, picture.text, &picture);
        caret.byteOffset += static_cast<int>(picture.text.size());
        anchor = caret;
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return mediaIndex;
}

int UCRichDocumentEditor::InsertChart(const RichChart& chart, float widthPt, float heightPt) {
    if (!chart.IsChart() || widthPt < 40.0f || heightPt < 40.0f) return -1;
    // The chart as drawn shapes, its words frames of the document's own.
    RichShape group;
    if (!UCRichDocument::ChartAsShapes(chart, widthPt, heightPt, doc->frames, group)) return -1;

    RichTextFrame frame;
    frame.name = chart.title.empty() ? "Chart" : chart.title;
    frame.shapes.push_back(std::move(group));
    frame.drawingWidthPt = widthPt;
    frame.drawingHeightPt = heightPt;
    frame.chart = chart;
    const int frameIndex = static_cast<int>(doc->frames.size());
    doc->frames.push_back(std::move(frame));

    RichTextRun run;
    run.text = RichTextRun::kObjectReplacement;
    run.frameIndex = frameIndex;
    run.imageWidthPt = widthPt;
    run.imageHeightPt = heightPt;
    run.imageWrap = RichTextRun::ImageWrap::Inline;
    run.imageAltText = chart.title.empty() ? std::string("Chart") : chart.title;

    if (!IsTextContainer(caret)) {
        // The caret on a table or a picture, not in a line: a paragraph of
        // its own holding the chart.
        RichDocBlock paragraph;
        paragraph.runs.push_back(std::move(run));
        InsertBlocks({paragraph});
        return frameIndex;
    }
    RichDocRange selection = GetSelectionRange();
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        if (HasSelection()) DeleteRangeInternal(selection);
        std::vector<RichTextRun>* runs = MutableRunsAt(caret);
        if (!runs) return -1;
        InsertIntoRuns(*runs, caret.byteOffset, run.text, &run);
        caret.byteOffset += static_cast<int>(run.text.size());
        anchor = caret;
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return frameIndex;
}

namespace {
// The run holding the picture whose placeholder starts at `byteOffset`.
const RichTextRun* ImageRunAt(const std::vector<RichTextRun>& runs, int byteOffset) {
    int position = 0;
    for (const RichTextRun& run : runs) {
        const int start = position + (run.lineBreakBefore ? 1 : 0);
        position = start + static_cast<int>(run.text.size());
        if ((run.IsInlineImage() || run.IsTextFrame()) && start == byteOffset) return &run;
        if (start > byteOffset) break;
    }
    return nullptr;
}
} // namespace

bool UCRichDocumentEditor::IsImageAt(const RichDocPosition& image) const {
    float w = 0, h = 0;
    std::string alt;
    int media = -1;
    return GetImageInfo(image, w, h, alt, media);
}

bool UCRichDocumentEditor::GetImageInfo(const RichDocPosition& image, float& widthPt, float& heightPt,
                                        std::string& altText, int& mediaIndex) const {
    if (image.blockIndex < 0 || image.blockIndex >= GetBlockCount()) return false;
    const RichDocBlock& block = doc->blocks[static_cast<size_t>(image.blockIndex)];
    if (!image.InCell() && block.type == RichBlockType::Image) {
        widthPt = block.imageWidthPt;
        heightPt = block.imageHeightPt;
        altText = block.imageAltText;
        mediaIndex = block.mediaIndex;
        return true;
    }
    const std::vector<RichTextRun>* runs = RunsAt(image);
    if (!runs) return false;
    const RichTextRun* run = ImageRunAt(*runs, image.byteOffset);
    if (!run) return false;
    widthPt = run->imageWidthPt;
    heightPt = run->imageHeightPt;
    altText = run->imageAltText;
    mediaIndex = run->mediaIndex;
    return true;
}

bool UCRichDocumentEditor::SetImageSize(const RichDocPosition& image, float widthPt, float heightPt) {
    if (!(widthPt > 0.0f) || !(heightPt > 0.0f) || !IsImageAt(image)) return false;
    {
        EditScope scope(*this, image.blockIndex, 1);
        RichDocBlock& block = doc->blocks[static_cast<size_t>(image.blockIndex)];
        if (!image.InCell() && block.type == RichBlockType::Image) {
            block.imageWidthPt = widthPt;
            block.imageHeightPt = heightPt;
        } else {
            RichTextRun* run = const_cast<RichTextRun*>(ImageRunAt(*MutableRunsAt(image), image.byteOffset));
            // A drawing remembers the size its shapes were drawn for, so they
            // scale to the new one. (Not undone: it only names the size the
            // shapes already have.)
            if (run->frameIndex >= 0 && run->frameIndex < static_cast<int>(doc->frames.size())) {
                RichTextFrame& frame = doc->frames[static_cast<size_t>(run->frameIndex)];
                if (frame.IsDrawing() && frame.drawingWidthPt <= 0.0f && frame.drawingHeightPt <= 0.0f) {
                    frame.drawingWidthPt = run->imageWidthPt;
                    frame.drawingHeightPt = run->imageHeightPt;
                }
            }
            run->imageWidthPt = widthPt;
            run->imageHeightPt = heightPt;
        }
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::SetFloatOffset(const RichDocPosition& object, float offsetXPt, float offsetYPt) {
    if (object.blockIndex < 0 || object.blockIndex >= GetBlockCount()) return false;
    const std::vector<RichTextRun>* runs = RunsAt(object);
    const RichTextRun* found = runs ? ImageRunAt(*runs, object.byteOffset) : nullptr;
    if (!found || !found->IsFloatingObject()) return false;
    {
        EditScope scope(*this, object.blockIndex, 1);
        RichTextRun* run = const_cast<RichTextRun*>(ImageRunAt(*MutableRunsAt(object), object.byteOffset));
        run->imageFloatAlign = RichTextAlign::Default;
        run->floatVerticalAlign = RichTextRun::FloatVerticalAlign::Top;
        run->imageOffsetXPt = offsetXPt;
        run->imageOffsetYPt = offsetYPt;
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::SetImageAltText(const RichDocPosition& image, const std::string& altText) {
    if (!IsImageAt(image)) return false;
    {
        EditScope scope(*this, image.blockIndex, 1);
        RichDocBlock& block = doc->blocks[static_cast<size_t>(image.blockIndex)];
        if (!image.InCell() && block.type == RichBlockType::Image) {
            block.imageAltText = altText;
        } else {
            RichTextRun* run = const_cast<RichTextRun*>(ImageRunAt(*MutableRunsAt(image), image.byteOffset));
            run->imageAltText = altText;
        }
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::GetImageWrap(const RichDocPosition& image, RichTextRun::ImageWrap& wrap,
                                        RichTextAlign& align) const {
    if (!IsImageAt(image)) return false;
    const RichDocBlock& block = doc->blocks[static_cast<size_t>(image.blockIndex)];
    if (!image.InCell() && block.type == RichBlockType::Image) {
        wrap = RichTextRun::ImageWrap::Inline;
        align = block.align;
        return true;
    }
    const RichTextRun* run = ImageRunAt(*RunsAt(image), image.byteOffset);
    wrap = run->imageWrap;
    align = run->imageFloatAlign;
    return true;
}

bool UCRichDocumentEditor::SetImageWrap(const RichDocPosition& image, RichTextRun::ImageWrap wrap,
                                        RichTextAlign align) {
    RichTextRun::ImageWrap nowWrap = RichTextRun::ImageWrap::Inline;
    RichTextAlign nowAlign = RichTextAlign::Default;
    if (!GetImageWrap(image, nowWrap, nowAlign)) return false;
    const bool floating = wrap != RichTextRun::ImageWrap::Inline;
    // Where a picture in the line sits is its paragraph's alignment, not its own.
    if (nowWrap == wrap && (!floating || align == RichTextAlign::Default || align == nowAlign)) return false;
    {
        EditScope scope(*this, image.blockIndex, 1);
        RichDocBlock& block = doc->blocks[static_cast<size_t>(image.blockIndex)];
        if (!image.InCell() && block.type == RichBlockType::Image) {
            // A picture of its own paragraph floats as the one picture in the
            // line of a paragraph: the same place, {block, 0}.
            RichTextRun picture;
            picture.text = RichTextRun::kObjectReplacement;
            picture.mediaIndex = block.mediaIndex;
            picture.imageAltText = block.imageAltText;
            picture.imageWidthPt = block.imageWidthPt;
            picture.imageHeightPt = block.imageHeightPt;
            if ((picture.imageWidthPt <= 0.0f || picture.imageHeightPt <= 0.0f) && block.mediaIndex >= 0
                && block.mediaIndex < static_cast<int>(doc->media.size())) {
                int width = 0, height = 0;
                if (UCRichDocument::SniffImagePixelSize(doc->media[static_cast<size_t>(block.mediaIndex)].data,
                                                        width, height)) {
                    picture.imageWidthPt = static_cast<float>(width) * 72.0f / 96.0f;
                    picture.imageHeightPt = static_cast<float>(height) * 72.0f / 96.0f;
                }
            }
            picture.imageWrap = wrap;
            picture.imageFloatAlign = align == RichTextAlign::Default ? RichTextAlign::Left : align;
            RichDocBlock paragraph;
            paragraph.type = RichBlockType::Paragraph;
            paragraph.bookmarks = block.bookmarks;
            paragraph.sectionStart = block.sectionStart;
            paragraph.section = block.section;
            paragraph.quoteLevel = block.quoteLevel;
            paragraph.runs.push_back(std::move(picture));
            block = std::move(paragraph);
            if (caret.blockIndex == image.blockIndex) caret = RichDocPosition(image.blockIndex, 0);
            if (anchor.blockIndex == image.blockIndex) anchor = RichDocPosition(image.blockIndex, 0);
        } else {
            RichTextRun* run = const_cast<RichTextRun*>(ImageRunAt(*MutableRunsAt(image), image.byteOffset));
            run->imageWrap = wrap;
            if (floating && align != RichTextAlign::Default) {
                run->imageFloatAlign = align;
                run->imageOffsetXPt = 0.0f;
            }
        }
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

// ===== CHARTS =====

namespace {
bool SameNumber(double a, double b) {
    return (std::isnan(a) && std::isnan(b)) || a == b;
}

bool SameChart(const RichChart& a, const RichChart& b) {
    if (a.kind != b.kind || a.stacked != b.stacked || a.percent != b.percent || a.legend != b.legend
        || a.filled != b.filled || a.bins != b.bins || a.title != b.title || a.categories != b.categories
        || a.pointColors != b.pointColors || a.series.size() != b.series.size()
        || !SameNumber(a.valueMin, b.valueMin) || !SameNumber(a.valueMax, b.valueMax)
        || !SameNumber(a.xMin, b.xMin) || !SameNumber(a.xMax, b.xMax)) return false;
    for (size_t i = 0; i < a.series.size(); i++) {
        const RichChartSeries& x = a.series[i];
        const RichChartSeries& y = b.series[i];
        if (x.name != y.name || x.color != y.color || x.values != y.values || x.xValues != y.xValues
            || x.sizes != y.sizes || x.labels != y.labels || x.smooth != y.smooth || x.joined != y.joined
            || x.marked != y.marked) return false;
    }
    return true;
}

// The first run of `runs` standing for frame `frameIndex`: its offset.
bool FrameRunIn(const std::vector<RichTextRun>& runs, int frameIndex, int& byteOffset) {
    int position = 0;
    for (const RichTextRun& run : runs) {
        const int start = position + (run.lineBreakBefore ? 1 : 0);
        if (run.frameIndex == frameIndex && run.IsTextFrame()) {
            byteOffset = start;
            return true;
        }
        position = start + static_cast<int>(run.text.size());
    }
    return false;
}
} // namespace

int UCRichDocumentEditor::GetFrameIndexAt(const RichDocPosition& object) const {
    if (object.blockIndex < 0 || object.blockIndex >= GetBlockCount()) return -1;
    const std::vector<RichTextRun>* runs = RunsAt(object);
    const RichTextRun* run = runs ? ImageRunAt(*runs, object.byteOffset) : nullptr;
    if (!run || !run->IsTextFrame()) return -1;
    return run->frameIndex >= 0 && run->frameIndex < static_cast<int>(doc->frames.size()) ? run->frameIndex : -1;
}

bool UCRichDocumentEditor::FindFrame(int frameIndex, RichDocPosition& out) const {
    if (frameIndex < 0 || frameIndex >= static_cast<int>(doc->frames.size())) return false;
    for (int b = 0; b < GetBlockCount(); b++) {
        const RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
        int offset = 0;
        if (IsTextBlockType(block.type) && FrameRunIn(block.runs, frameIndex, offset)) {
            out = RichDocPosition(b, offset);
            return true;
        }
        if (block.type != RichBlockType::Table) continue;
        for (size_t r = 0; r < block.tableRows.size(); r++) {
            const std::vector<RichTableCell>& cells = block.tableRows[r].cells;
            for (size_t c = 0; c < cells.size(); c++) {
                if (FrameRunIn(cells[c].runs, frameIndex, offset)) {
                    out = RichDocPosition(b, static_cast<int>(r), static_cast<int>(c), offset);
                    return true;
                }
            }
        }
    }
    return false;
}

const RichChart* UCRichDocumentEditor::GetChart(int frameIndex) const {
    if (frameIndex < 0 || frameIndex >= static_cast<int>(doc->frames.size())) return nullptr;
    const RichChart& chart = doc->frames[static_cast<size_t>(frameIndex)].chart;
    return chart.IsChart() ? &chart : nullptr;
}

bool UCRichDocumentEditor::SetChart(int frameIndex, const RichChart& chart) {
    const RichChart* now = GetChart(frameIndex);
    if (!now || !chart.IsChart() || SameChart(*now, chart)) return false;
    // The run standing for it carries the title as its alt text; a chart no
    // run of the body stands for (a header's) changes alone.
    RichDocPosition at;
    const bool placed = FindFrame(frameIndex, at);
    {
        EditScope scope(*this, placed ? at.blockIndex : 0, placed ? 1 : 0);
        scope.CaptureFrame(frameIndex);
        // The box its shapes were drawn for (the run's size where none is kept).
        float width = doc->frames[static_cast<size_t>(frameIndex)].drawingWidthPt;
        float height = doc->frames[static_cast<size_t>(frameIndex)].drawingHeightPt;
        RichTextRun* run = nullptr;
        if (placed) {
            run = const_cast<RichTextRun*>(ImageRunAt(*MutableRunsAt(at), at.byteOffset));
            if (run && (width <= 0.0f || height <= 0.0f)) {
                width = run->imageWidthPt;
                height = run->imageHeightPt;
            }
        }
        // (The shapes' words are new frames at the end: the frame is taken
        // by its index afterwards, the vector having grown.)
        RichShape group;
        const bool drawn = UCRichDocument::ChartAsShapes(chart, width, height, doc->frames, group);
        RichTextFrame& frame = doc->frames[static_cast<size_t>(frameIndex)];
        if (drawn) {
            frame.shapes.clear();
            frame.shapes.push_back(std::move(group));
            frame.drawingWidthPt = width;
            frame.drawingHeightPt = height;
        }
        frame.chart = chart;
        frame.name = chart.title.empty() ? "Chart" : chart.title;
        if (run) run->imageAltText = frame.name;
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

int UCRichDocumentEditor::InsertNote(RichNote::Kind kind) {
    if (!IsTextContainer(caret)) return -1;
    RichNote note;
    note.kind = kind;
    note.blocks.emplace_back();
    const int noteIndex = static_cast<int>(doc->notes.size());
    doc->notes.push_back(std::move(note));
    RichDocRange selection = GetSelectionRange();
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        if (HasSelection()) DeleteRangeInternal(selection);
        std::vector<RichTextRun>* runs = MutableRunsAt(caret);
        if (!runs) return -1;
        RichTextRun reference = FormatAt(caret);
        reference.noteIndex = noteIndex;
        reference.superscript = true;
        reference.text = "*";                 // numbered just below
        InsertIntoRuns(*runs, caret.byteOffset, reference.text, &reference);
        // Every mark after it moves on by one.
        doc->UpdateNoteMarks();
        caret = ClampPosition(caret);
        // After the mark, whatever its length turned out to be.
        const std::vector<RichTextRun>* after = RunsAt(caret);
        int position = 0;
        for (const RichTextRun& run : *after) {
            position += (run.lineBreakBefore ? 1 : 0) + static_cast<int>(run.text.size());
            if (run.noteIndex == noteIndex) break;
        }
        caret.byteOffset = position;
        anchor = caret;
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return noteIndex;
}

int UCRichDocumentEditor::NoteAt(const RichDocPosition& pos) const {
    const std::vector<RichTextRun>* runs = RunsAt(pos);
    if (!runs) return -1;
    int position = 0;
    for (const RichTextRun& run : *runs) {
        const int start = position + (run.lineBreakBefore ? 1 : 0);
        const int end = start + static_cast<int>(run.text.size());
        if (run.noteIndex >= 0 && pos.byteOffset >= start && pos.byteOffset <= end) return run.noteIndex;
        position = end;
    }
    return -1;
}

// ===== SECTIONS =====

bool UCRichDocumentEditor::InsertSectionBreak(bool newPage) {
    if (caret.InCell()) return false;
    const RichSectionSetup current = CurrentSection();
    {
        EditScope scope(*this, caret.blockIndex, 1);
        if (HasSelection()) DeleteRangeInternal(GetSelectionRange());
        const bool atStart = caret.byteOffset == 0 && caret.blockIndex > 0;
        if (!atStart) SplitBlockInternal();
        RichDocBlock& start = doc->blocks[static_cast<size_t>(caret.blockIndex)];
        start.sectionStart = true;
        start.section = current;
        start.section.newPage = newPage;
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::SetSectionColumns(int columns, float gapPt) {
    columns = std::clamp(columns, 1, 9);
    int start = -1;
    for (int i = std::min(caret.blockIndex, GetBlockCount() - 1); i >= 0; i--) {
        if (doc->blocks[static_cast<size_t>(i)].sectionStart) { start = i; break; }
    }
    if (start < 0) {
        // The first section's setup is the document's: not an undo step.
        doc->firstSection.columns = columns;
        doc->firstSection.columnGapPt = gapPt;
        modified = true;
    } else {
        EditScope scope(*this, start, 1);
        doc->blocks[static_cast<size_t>(start)].section.columns = columns;
        doc->blocks[static_cast<size_t>(start)].section.columnGapPt = gapPt;
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

RichSectionSetup UCRichDocumentEditor::CurrentSection() const {
    return doc->SectionFor(caret.blockIndex);
}

// ===== TRACKED CHANGES =====

void UCRichDocumentEditor::SetTrackChanges(bool enabled) {
    trackChanges = enabled;
    currentRevision = -1;             // a new session: a new revision entry
    pendingFormatValid = false;
}

void UCRichDocumentEditor::SetRevisionAuthor(const std::string& author, const std::string& date) {
    revisionAuthor = author;
    revisionDate = date;
    currentRevision = -1;
}

int UCRichDocumentEditor::CurrentRevision() {
    if (currentRevision < 0 || currentRevision >= static_cast<int>(doc->revisions.size())) {
        doc->revisions.push_back({revisionAuthor, revisionDate});
        currentRevision = static_cast<int>(doc->revisions.size()) - 1;
    }
    return currentRevision;
}

bool UCRichDocumentEditor::MarkRangeDeleted(const RichDocRange& range) {
    // Cells of a table selected as a block are emptied untracked.
    int top = 0, left = 0, bottom = 0, right = 0;
    if (CellRectBetween(range.start, range.end, top, left, bottom, right)) return false;
    const int revision = CurrentRevision();
    int caretBlock = range.end.blockIndex;
    int caretOffset = range.end.byteOffset;
    auto mark = [&](std::vector<RichTextRun>& runs, int from, int to, bool lastContainer) {
        const int length = static_cast<int>(RunsText(runs).size());
        from = std::clamp(from, 0, length);
        to = std::clamp(to, from, length);
        if (from == to) return;
        const int startIdx = SplitRunAt(runs, from);
        const int endIdx = SplitRunAt(runs, to);
        int removed = 0;
        for (int i = endIdx - 1; i >= startIdx && i < static_cast<int>(runs.size()); i--) {
            RichTextRun& run = runs[static_cast<size_t>(i)];
            if (run.change == RichTextRun::Change::Inserted) {
                // Deleting a tracked insertion takes it back.
                removed += static_cast<int>(run.text.size()) + (run.lineBreakBefore ? 1 : 0);
                runs.erase(runs.begin() + i);
            } else if (run.change == RichTextRun::Change::Unchanged) {
                run.change = RichTextRun::Change::Deleted;
                run.revision = revision;
            }
        }
        CoalesceRuns(runs);
        if (lastContainer) caretOffset = to - removed;
    };
    if (range.start.SameContainer(range.end)) {
        std::vector<RichTextRun>* runs = MutableRunsAt(range.start);
        if (!runs) return false;
        mark(*runs, range.start.byteOffset, range.end.byteOffset, true);
        caret = trackBackward ? ClampPosition(range.start)
                              : ClampPosition(range.start.InCell()
                                    ? RichDocPosition(range.start.blockIndex, range.start.cellRow, range.start.cellColumn, caretOffset)
                                    : RichDocPosition(range.start.blockIndex, caretOffset));
        anchor = caret;
        return true;
    }
    if (range.start.InCell() || range.end.InCell()) return false;
    const int lastBlock = std::min(range.end.blockIndex, GetBlockCount() - 1);
    for (int b = range.start.blockIndex; b <= lastBlock; b++) {
        RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
        if (!IsTextBlockType(block.type)) continue;
        const int length = static_cast<int>(RunsText(block.runs).size());
        const int from = b == range.start.blockIndex ? range.start.byteOffset : 0;
        const int to = b == range.end.blockIndex ? range.end.byteOffset : length;
        mark(block.runs, from, to, b == range.end.blockIndex);
    }
    caret = trackBackward ? ClampPosition(range.start) : ClampPosition(RichDocPosition(caretBlock, caretOffset));
    anchor = caret;
    return true;
}

void UCRichDocumentEditor::ResolveChanges(const RichDocRange& range, bool accept, bool wholeDocument) {
    auto resolve = [&](std::vector<RichTextRun>& runs, int from, int to) {
        if (!wholeDocument) {
            const int length = static_cast<int>(RunsText(runs).size());
            from = std::clamp(from, 0, length);
            to = std::clamp(to, from, length);
        }
        const int startIdx = wholeDocument ? 0 : SplitRunAt(runs, from);
        const int endIdx = wholeDocument ? static_cast<int>(runs.size()) : SplitRunAt(runs, to);
        for (int i = endIdx - 1; i >= startIdx && i < static_cast<int>(runs.size()); i--) {
            RichTextRun& run = runs[static_cast<size_t>(i)];
            if (run.change == RichTextRun::Change::Unchanged) continue;
            const bool drop = accept ? run.change == RichTextRun::Change::Deleted
                                     : run.change == RichTextRun::Change::Inserted;
            if (drop) {
                runs.erase(runs.begin() + i);
            } else {
                run.change = RichTextRun::Change::Unchanged;
                run.revision = -1;
            }
        }
        CoalesceRuns(runs);
    };
    const int first = wholeDocument ? 0 : range.start.blockIndex;
    const int last = wholeDocument ? GetBlockCount() - 1 : std::min(range.end.blockIndex, GetBlockCount() - 1);
    for (int b = first; b <= last; b++) {
        RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
        const bool edgeStart = !wholeDocument && b == range.start.blockIndex;
        const bool edgeEnd = !wholeDocument && b == range.end.blockIndex;
        if (!range.start.InCell() || wholeDocument) {
            const int length = static_cast<int>(RunsText(block.runs).size());
            resolve(block.runs, edgeStart ? range.start.byteOffset : 0, edgeEnd ? range.end.byteOffset : length);
        }
        for (size_t r = 0; r < block.tableRows.size(); r++) {
            for (size_t c = 0; c < block.tableRows[r].cells.size(); c++) {
                std::vector<RichTextRun>& runs = block.tableRows[r].cells[c].runs;
                const bool here = range.start.InCell() && static_cast<int>(r) == range.start.cellRow
                                  && static_cast<int>(c) == range.start.cellColumn;
                if (wholeDocument || (!range.start.InCell() && b > range.start.blockIndex && b < range.end.blockIndex)) {
                    resolve(runs, 0, static_cast<int>(RunsText(runs).size()));
                } else if (here) {
                    resolve(runs, range.start.byteOffset, range.end.byteOffset);
                }
            }
        }
    }
    EnsureNotEmpty();
    caret = ClampPosition(caret);
    anchor = ClampPosition(anchor);
}

bool UCRichDocumentEditor::AcceptAllChanges() {
    if (!doc->HasTrackedChanges()) return false;
    {
        EditScope scope(*this, 0, GetBlockCount());
        ResolveChanges(RichDocRange(), true, true);
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::RejectAllChanges() {
    if (!doc->HasTrackedChanges()) return false;
    {
        EditScope scope(*this, 0, GetBlockCount());
        ResolveChanges(RichDocRange(), false, true);
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

namespace {

// The extent of the tracked change a position is in: the run it touches
// with a change, widened over its neighbours with the same change.
bool ChangeExtent(const std::vector<RichTextRun>& runs, int offset, int& from, int& to) {
    int position = 0;
    int hit = -1;
    std::vector<std::pair<int, int>> spans;
    for (size_t i = 0; i < runs.size(); i++) {
        const int start = position + (runs[i].lineBreakBefore ? 1 : 0);
        const int end = start + static_cast<int>(runs[i].text.size());
        spans.emplace_back(position, end);
        if (runs[i].change != RichTextRun::Change::Unchanged && offset >= start && offset <= end && hit < 0) {
            hit = static_cast<int>(i);
        }
        position = end;
    }
    if (hit < 0) return false;
    int a = hit, b = hit;
    while (a > 0 && runs[static_cast<size_t>(a - 1)].change == runs[static_cast<size_t>(hit)].change
           && runs[static_cast<size_t>(a - 1)].revision == runs[static_cast<size_t>(hit)].revision) a--;
    while (b + 1 < static_cast<int>(runs.size()) && runs[static_cast<size_t>(b + 1)].change == runs[static_cast<size_t>(hit)].change
           && runs[static_cast<size_t>(b + 1)].revision == runs[static_cast<size_t>(hit)].revision) b++;
    from = spans[static_cast<size_t>(a)].first;
    to = spans[static_cast<size_t>(b)].second;
    return true;
}

} // namespace

bool UCRichDocumentEditor::AcceptChangeAt(const RichDocPosition& pos) {
    RichDocRange range = GetSelectionRange();
    if (range.IsEmpty()) {
        const std::vector<RichTextRun>* runs = RunsAt(ClampPosition(pos));
        int from = 0, to = 0;
        if (!runs || !ChangeExtent(*runs, pos.byteOffset, from, to)) return false;
        range = RichDocRange(pos, pos);
        range.start.byteOffset = from;
        range.end.byteOffset = to;
    }
    {
        EditScope scope(*this, range.start.blockIndex, range.end.blockIndex - range.start.blockIndex + 1);
        ResolveChanges(range, true, false);
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::RejectChangeAt(const RichDocPosition& pos) {
    RichDocRange range = GetSelectionRange();
    if (range.IsEmpty()) {
        const std::vector<RichTextRun>* runs = RunsAt(ClampPosition(pos));
        int from = 0, to = 0;
        if (!runs || !ChangeExtent(*runs, pos.byteOffset, from, to)) return false;
        range = RichDocRange(pos, pos);
        range.start.byteOffset = from;
        range.end.byteOffset = to;
    }
    {
        EditScope scope(*this, range.start.blockIndex, range.end.blockIndex - range.start.blockIndex + 1);
        ResolveChanges(range, false, false);
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

namespace {
// The tracked changes of the body's runs, in document order: a run of the
// same change by the same revision is one.
struct FoundChange { int block; int from; int to; };
std::vector<FoundChange> CollectChanges(const std::vector<RichDocBlock>& blocks) {
    std::vector<FoundChange> changes;
    for (int b = 0; b < static_cast<int>(blocks.size()); b++) {
        const std::vector<RichTextRun>& runs = blocks[static_cast<size_t>(b)].runs;
        int position = 0;
        for (size_t i = 0; i < runs.size(); i++) {
            const int start = position + (runs[i].lineBreakBefore ? 1 : 0);
            const int end = start + static_cast<int>(runs[i].text.size());
            position = end;
            if (runs[i].change == RichTextRun::Change::Unchanged) continue;
            if (i > 0 && runs[i - 1].change == runs[i].change && runs[i - 1].revision == runs[i].revision) {
                changes.back().to = end;
                continue;
            }
            changes.push_back({b, start, end});
        }
    }
    return changes;
}
} // namespace

bool UCRichDocumentEditor::PreviousChange(const RichDocPosition& pos, RichDocRange& out) const {
    const std::vector<FoundChange> changes = CollectChanges(doc->blocks);
    if (changes.empty()) return false;
    for (auto it = changes.rbegin(); it != changes.rend(); ++it) {
        if (it->block < pos.blockIndex || (it->block == pos.blockIndex && it->from < pos.byteOffset)) {
            out = RichDocRange(RichDocPosition(it->block, it->from), RichDocPosition(it->block, it->to));
            return true;
        }
    }
    out = RichDocRange(RichDocPosition(changes.back().block, changes.back().from),
                       RichDocPosition(changes.back().block, changes.back().to));
    return true;
}

bool UCRichDocumentEditor::NextChange(const RichDocPosition& pos, RichDocRange& out) const {
    // Body runs only, in document order; wraps round to the first.
    using Found = FoundChange;
    const std::vector<FoundChange> changes = CollectChanges(doc->blocks);
    if (changes.empty()) return false;
    for (const Found& found : changes) {
        if (found.block > pos.blockIndex || (found.block == pos.blockIndex && found.from > pos.byteOffset)) {
            out = RichDocRange(RichDocPosition(found.block, found.from), RichDocPosition(found.block, found.to));
            return true;
        }
    }
    out = RichDocRange(RichDocPosition(changes.front().block, changes.front().from),
                       RichDocPosition(changes.front().block, changes.front().to));
    return true;
}

int UCRichDocumentEditor::AddComment(const std::string& text, const std::string& author, const std::string& date) {
    RichDocRange range = GetSelectionRange();
    if (range.IsEmpty()) range = WordAt(caret);       // the word at the caret
    if (range.IsEmpty()) return -1;
    RichComment comment;
    comment.text = text;
    comment.author = author;
    comment.date = date;
    // Initials: the first letter of each word of the name.
    for (size_t i = 0; i < author.size();) {
        if (author[i] == ' ') { i++; continue; }
        const int next = NextCharOffset(author, static_cast<int>(i));
        comment.initials += author.substr(i, static_cast<size_t>(next) - i);       // a whole UTF-8 character
        while (i < author.size() && author[i] != ' ') i++;
    }
    doc->comments.push_back(std::move(comment));
    const int index = static_cast<int>(doc->comments.size()) - 1;
    RichCharFormatDelta delta;
    delta.addComment = index;
    coalescing = false;
    ApplyCharFormatToRange(range, delta);
    return index;
}

bool UCRichDocumentEditor::RemoveComment(int index) {
    if (index < 0 || index >= static_cast<int>(doc->comments.size())) return false;
    RichDocRange range;
    if (!CommentRange(index, range)) return false;
    RichCharFormatDelta delta;
    delta.removeComment = index;
    coalescing = false;
    // Whole blocks: a comment in a table is taken off every cell it covers.
    const int first = range.start.blockIndex, last = range.end.blockIndex;
    {
        EditScope scope(*this, first, last - first + 1);
        for (int b = first; b <= last; b++) {
            RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
            for (RichTextRun& run : block.runs) delta.ApplyTo(run);
            CoalesceRuns(block.runs);
            for (RichTableRow& row : block.tableRows) {
                for (RichTableCell& cell : row.cells) {
                    for (RichTextRun& run : cell.runs) delta.ApplyTo(run);
                    CoalesceRuns(cell.runs);
                }
            }
        }
    }
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::SetCommentText(int index, const std::string& text) {
    if (index < 0 || index >= static_cast<int>(doc->comments.size())) return false;
    doc->comments[static_cast<size_t>(index)].text = text;
    modified = true;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::SetCommentResolved(int index, bool resolved) {
    if (index < 0 || index >= static_cast<int>(doc->comments.size())) return false;
    doc->comments[static_cast<size_t>(index)].resolved = resolved;
    modified = true;
    NotifyChanged();
    return true;
}

std::vector<int> UCRichDocumentEditor::CommentsAt(const RichDocPosition& pos) const {
    const std::vector<RichTextRun>* runs = RunsAt(ClampPosition(pos));
    if (!runs) return {};
    // The run the position is inside, or the one it ends.
    int offset = 0;
    const RichTextRun* found = nullptr;
    for (const RichTextRun& run : *runs) {
        const int start = offset + (run.lineBreakBefore ? 1 : 0);
        const int end = start + static_cast<int>(run.text.size());
        if (pos.byteOffset >= start && pos.byteOffset <= end && !run.commentIds.empty()) {
            found = &run;
            if (pos.byteOffset < end) break;
        }
        offset = end;
    }
    return found ? found->commentIds : std::vector<int>{};
}

bool UCRichDocumentEditor::CommentRange(int index, RichDocRange& out) const {
    bool any = false;
    auto consider = [&](const std::vector<RichTextRun>& runs, int block, int row, int column) {
        int offset = 0;
        for (const RichTextRun& run : runs) {
            const int start = offset + (run.lineBreakBefore ? 1 : 0);
            const int end = start + static_cast<int>(run.text.size());
            offset = end;
            if (std::find(run.commentIds.begin(), run.commentIds.end(), index) == run.commentIds.end()) continue;
            const RichDocPosition from = row >= 0 ? RichDocPosition(block, row, column, start) : RichDocPosition(block, start);
            const RichDocPosition to = row >= 0 ? RichDocPosition(block, row, column, end) : RichDocPosition(block, end);
            if (!any) out.start = from;
            out.end = to;
            any = true;
        }
    };
    for (int b = 0; b < GetBlockCount(); b++) {
        const RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
        consider(block.runs, b, -1, -1);
        for (size_t r = 0; r < block.tableRows.size(); r++) {
            for (size_t c = 0; c < block.tableRows[r].cells.size(); c++) {
                consider(block.tableRows[r].cells[c].runs, b, static_cast<int>(r), static_cast<int>(c));
            }
        }
    }
    return any;
}

bool UCRichDocumentEditor::NextComment(const RichDocPosition& pos, bool forward, int& outIndex) const {
    std::vector<std::pair<RichDocPosition, int>> starts;
    for (int index : doc->ActiveComments()) {
        RichDocRange range;
        if (CommentRange(index, range)) starts.emplace_back(range.start, index);
    }
    if (starts.empty()) return false;
    std::stable_sort(starts.begin(), starts.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    if (forward) {
        for (const auto& [start, index] : starts) {
            if (start > pos) { outIndex = index; return true; }
        }
        outIndex = starts.front().second;
        return true;
    }
    for (auto it = starts.rbegin(); it != starts.rend(); ++it) {
        if (it->first < pos) { outIndex = it->second; return true; }
    }
    outIndex = starts.back().second;
    return true;
}

bool UCRichDocumentEditor::AddBookmark(const std::string& name) {
    if (name.empty() || doc->FindBookmark(name) >= 0) return false;
    const int block = ClampPosition(caret).blockIndex;
    if (block < 0 || block >= static_cast<int>(doc->blocks.size())) return false;
    {
        EditScope scope(*this, block, 1);
        doc->blocks[static_cast<size_t>(block)].bookmarks.push_back(name);
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::RemoveBookmark(const std::string& name) {
    const int block = doc->FindBookmark(name);
    if (block < 0) return false;
    {
        EditScope scope(*this, block, 1);
        std::vector<std::string>& marks = doc->blocks[static_cast<size_t>(block)].bookmarks;
        marks.erase(std::remove(marks.begin(), marks.end(), name), marks.end());
    }
    coalescing = false;
    NotifyChanged();
    return true;
}

bool UCRichDocumentEditor::InsertCrossReference(const std::string& bookmark, RichTextRun::Field kind) {
    if (kind != RichTextRun::Field::Reference && kind != RichTextRun::Field::PageReference) return false;
    if (doc->FindBookmark(bookmark) < 0 || !IsTextContainer(caret)) return false;
    RichDocRange selection = GetSelectionRange();
    const int first = selection.start.blockIndex;
    // The whole document: filling the field in may touch any block.
    {
        EditScope scope(*this, 0, static_cast<int>(doc->blocks.size()));
        if (HasSelection()) DeleteRangeInternal(selection);
        std::vector<RichTextRun>* runs = MutableRunsAt(caret);
        if (!runs) return false;
        RichTextRun run = FormatAt(caret);
        run.field = kind;
        run.fieldArgument = bookmark;
        run.text = "1";
        InsertIntoRuns(*runs, caret.byteOffset, run.text, &run);
        doc->UpdateFields();
        // After the field, whatever it now says.
        int position = 0;
        for (const RichTextRun& r : *runs) {
            position += (r.lineBreakBefore ? 1 : 0) + static_cast<int>(r.text.size());
            if (r.field == kind && r.fieldArgument == bookmark && position > caret.byteOffset) break;
        }
        caret.byteOffset = position;
        anchor = caret;
    }
    (void)first;
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

std::string UCRichDocumentEditor::InsertCaption(const std::string& label, const std::string& text) {
    if (label.empty()) return "";
    const int block = ClampPosition(caret).blockIndex;
    if (block < 0 || block >= static_cast<int>(doc->blocks.size())) return "";
    const std::string name = doc->UniqueBookmarkName("_Ref" + label);
    {
        EditScope scope(*this, 0, static_cast<int>(doc->blocks.size()));
        RichDocBlock caption;
        caption.bookmarks.push_back(name);
        RichTextRun lead;
        lead.text = label + " ";
        RichTextRun number;
        number.field = RichTextRun::Field::Sequence;
        number.fieldArgument = label;
        number.text = "1";
        caption.runs = {lead, number};
        if (!text.empty()) {
            RichTextRun tail;
            tail.text = ": " + text;
            caption.runs.push_back(tail);
        }
        if (doc->FindStyle("Caption")) {
            caption.styleId = "Caption";
            const RichStyle style = doc->ResolveStyle("Caption");
            style.paragraph.ApplyTo(caption);
            for (RichTextRun& run : caption.runs) style.character.ApplyTo(run);
        } else {
            for (RichTextRun& run : caption.runs) run.italic = true;
        }
        doc->blocks.insert(doc->blocks.begin() + block + 1, caption);
        doc->UpdateFields();
        caret = ClampPosition({block + 1, BlockTextLength(block + 1)});
        anchor = caret;
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return name;
}

bool UCRichDocumentEditor::InsertTableOfContents(int maxLevel) {
    int block = ClampPosition(caret).blockIndex;
    if (block < 0 || block >= static_cast<int>(doc->blocks.size())) return false;
    {
        EditScope scope(*this, 0, static_cast<int>(doc->blocks.size()));
        const std::vector<RichDocBlock> entries = doc->BuildTableOfContents(maxLevel);
        const RichDocBlock& here = doc->blocks[static_cast<size_t>(block)];
        const bool emptyParagraph = here.type == RichBlockType::Paragraph && RunsText(here.runs).empty()
                                    && here.bookmarks.empty();
        if (emptyParagraph) doc->blocks.erase(doc->blocks.begin() + block);
        doc->blocks.insert(doc->blocks.begin() + block, entries.begin(), entries.end());
        const int after = block + static_cast<int>(entries.size());
        if (after >= static_cast<int>(doc->blocks.size())) doc->blocks.emplace_back();
        caret = ClampPosition({after, 0});
        anchor = caret;
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::UpdateTableOfContents(int maxLevel) {
    bool updated = false;
    {
        EditScope scope(*this, 0, static_cast<int>(doc->blocks.size()));
        updated = doc->UpdateTableOfContents(maxLevel);
        caret = ClampPosition(caret);
        anchor = ClampPosition(anchor);
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return updated;
}

bool UCRichDocumentEditor::InsertField(RichTextRun::Field field) {
    if (field == RichTextRun::Field::Plain) return false;
    if (!IsTextContainer(caret)) return false;
    RichDocRange selection = GetSelectionRange();
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        if (HasSelection()) DeleteRangeInternal(selection);
        std::vector<RichTextRun>* runs = MutableRunsAt(caret);
        if (!runs) return false;
        RichTextRun run = FormatAt(caret);
        run.field = field;
        // The value until a paged view fills in the real one.
        run.text = "1";
        InsertIntoRuns(*runs, caret.byteOffset, run.text, &run);
        caret.byteOffset += static_cast<int>(run.text.size());
        anchor = caret;
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

int UCRichDocumentEditor::InsertImage(const std::string& name, const std::string& mimeType,
                                      const std::vector<uint8_t>& data,
                                      const std::string& altText) {
    if (data.empty()) return -1;
    int mediaIndex = doc->AddMedia(name, mimeType, data);

    int blockIndex = -1;
    RichDocRange selection = GetSelectionRange();
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        if (HasSelection()) DeleteRangeInternal(selection);

        RichDocBlock image;
        image.type = RichBlockType::Image;
        image.mediaIndex = mediaIndex;
        image.imageAltText = altText;
        int width = 0, height = 0;
        if (UCRichDocument::SniffImagePixelSize(data, width, height)) {
            image.imageWidthPt = static_cast<float>(width) * 72.0f / 96.0f;      // a pixel at 96 DPI
            image.imageHeightPt = static_cast<float>(height) * 72.0f / 96.0f;
        }

        RichDocBlock& current = doc->blocks[caret.blockIndex];
        if (IsTextBlockType(current.type) && RunsText(current.runs).empty()) {
            doc->blocks[caret.blockIndex] = image;
            blockIndex = caret.blockIndex;
        } else {
            SplitBlockInternal();
            doc->blocks.insert(doc->blocks.begin() + caret.blockIndex, image);
            blockIndex = caret.blockIndex;
        }
        int afterIndex = blockIndex + 1;
        if (afterIndex >= GetBlockCount() || !IsTextBlock(afterIndex)) {
            RichDocBlock paragraph;
            paragraph.type = RichBlockType::Paragraph;
            doc->blocks.insert(doc->blocks.begin() + afterIndex, paragraph);
        }
        caret = ClampPosition({afterIndex, 0});
        anchor = caret;
    }
    NotifyChanged();
    NotifySelectionChanged();
    return blockIndex;
}

void UCRichDocumentEditor::DeleteBlock(int blockIndex) {
    if (blockIndex < 0 || blockIndex >= GetBlockCount()) return;
    {
        EditScope scope(*this, blockIndex, 1);
        doc->blocks.erase(doc->blocks.begin() + blockIndex);
        EnsureNotEmpty();
        caret = ClampPosition({std::min(blockIndex, GetBlockCount() - 1), 0});
        anchor = caret;
    }
    NotifyChanged();
    NotifySelectionChanged();
}

// ===== AUTOFORMAT =====

namespace {

bool EndsWith(const std::string& text, size_t end, const std::string& tail) {
    return end >= tail.size() && text.compare(end - tail.size(), tail.size(), tail) == 0;
}

// The UTF-8 character that ends at `end` (empty at the start).
std::string CharBefore(const std::string& text, int end) {
    if (end <= 0) return {};
    const int start = UCRichDocumentEditor::PreviousCharOffset(text, end);
    return text.substr(static_cast<size_t>(start), static_cast<size_t>(end - start));
}

bool IsSpaceChar(const std::string& c) {
    return c.empty() || c == " " || c == "\t" || c == "\n" || c == "\xC2\xA0";
}

} // namespace

std::string UCRichDocumentEditor::ApplySmartQuotes(const std::string& typed) const {
    if (!autoFormatEnabled || !autoFormat.smartQuotes) return typed;
    if (typed != "\"" && typed != "'") return typed;
    const std::vector<RichTextRun>* runs = RunsAt(caret);
    if (!runs) return typed;
    if (!caret.InCell() && (doc->blocks[static_cast<size_t>(caret.blockIndex)].type == RichBlockType::CodeBlock
                            || doc->blocks[static_cast<size_t>(caret.blockIndex)].type == RichBlockType::MathBlock)) {
        return typed;
    }
    const RichTextRun format = pendingFormatValid ? pendingFormat : FormatAt(caret);
    if (format.code || format.math) return typed;     // code and formulas mean the straight quote

    const std::string text = RunsText(*runs);
    const int at = HasSelection() ? GetSelectionRange().start.byteOffset : caret.byteOffset;
    const std::string before = CharBefore(text, std::min(at, static_cast<int>(text.size())));
    // Opening after nothing, a space, an opening bracket, a dash or another
    // opening quote; closing (which is also the apostrophe) after anything else.
    static const char* const openers[] = {"(", "[", "{", "<", "\xE2\x80\x94", "\xE2\x80\x93",
                                          "\xE2\x80\x9C", "\xE2\x80\x98", "-", "/"};
    bool opening = IsSpaceChar(before);
    for (const char* opener : openers) opening = opening || before == opener;
    if (typed == "\"") return opening ? "\xE2\x80\x9C" : "\xE2\x80\x9D";   // “ ”
    return opening ? "\xE2\x80\x98" : "\xE2\x80\x99";                       // ‘ ’
}

bool UCRichDocumentEditor::AutoFormatBeforeCaret() {
    if (!autoFormatEnabled || HasSelection()) return false;
    std::vector<RichTextRun>* runs = MutableRunsAt(caret);
    if (!runs) return false;
    const RichDocBlock& owner = doc->blocks[static_cast<size_t>(caret.blockIndex)];
    if (!caret.InCell() && (owner.type == RichBlockType::CodeBlock || owner.type == RichBlockType::MathBlock)) {
        return false;
    }
    const std::string text = RunsText(*runs);
    const int end = std::min(caret.byteOffset, static_cast<int>(text.size()));
    if (end <= 0) return false;
    if (const RichTextRun* run = RunAtOffset(*runs, end)) {
        if (run->code || run->math || run->field != RichTextRun::Field::Plain) return false;
    }

    // ---- replacements of what the caret just finished ----
    int replaceFrom = -1;
    std::string replacement;
    const std::string last = CharBefore(text, end);
    const size_t e = static_cast<size_t>(end);
    if (autoFormat.ellipsis && EndsWith(text, e, "...") && !EndsWith(text, e, "....")) {
        replaceFrom = end - 3;
        replacement = "\xE2\x80\xA6";                                 // …
    } else if (autoFormat.symbols) {
        static const std::pair<const char*, const char*> symbols[] = {
            {"(c)", "\xC2\xA9"}, {"(C)", "\xC2\xA9"}, {"(r)", "\xC2\xAE"}, {"(R)", "\xC2\xAE"},
            {"(tm)", "\xE2\x84\xA2"}, {"(TM)", "\xE2\x84\xA2"},
            {"->", "\xE2\x86\x92"}, {"<-", "\xE2\x86\x90"}, {"=>", "\xE2\x87\x92"}};
        for (const auto& [from, to] : symbols) {
            const std::string pattern = from;
            // "-->" is an arrow drawn with a longer shaft, not a dash and an arrow.
            if (EndsWith(text, e, pattern) && !(pattern == "->" && EndsWith(text, e, "-->"))) {
                replaceFrom = end - static_cast<int>(pattern.size());
                replacement = to;
                break;
            }
        }
    }
    if (replaceFrom < 0 && autoFormat.dashes && last != "-" && !last.empty()) {
        // "word--word" (an em dash) or "word -- word" (an en dash), decided
        // once the character after the hyphens is typed.
        const int hyphens = end - static_cast<int>(last.size());
        if (hyphens >= 2 && EndsWith(text, static_cast<size_t>(hyphens), "--")
            && !EndsWith(text, static_cast<size_t>(hyphens), "---")) {
            const std::string before = CharBefore(text, hyphens - 2);
            if (!before.empty()) {
                const bool spaced = IsSpaceChar(before) && IsSpaceChar(last);
                const bool joined = !IsSpaceChar(before) && !IsSpaceChar(last);
                if (spaced || joined) {
                    replaceFrom = hyphens - 2;
                    replacement = std::string(spaced ? "\xE2\x80\x93" : "\xE2\x80\x94") + last;
                }
            }
        }
    }
    if (replaceFrom >= 0) {
        {
            EditScope scope(*this, caret.blockIndex, 1);
            std::vector<RichTextRun>* target = MutableRunsAt(caret);
            EraseRunRange(*target, replaceFrom, end);
            InsertIntoRuns(*target, replaceFrom, replacement, nullptr);
            caret.byteOffset = replaceFrom + static_cast<int>(replacement.size());
            anchor = caret;
        }
        coalescing = false;
        NotifyChanged();
        NotifySelectionChanged();
        return true;
    }

    // ---- a paragraph's opening characters turning it into something ----
    if (caret.InCell() || last != " " || owner.type != RichBlockType::Paragraph) return false;
    const std::string head = text.substr(0, e - 1);        // what precedes the space
    RichDocBlock changed = owner;
    bool matched = false;
    if (autoFormat.headings && !head.empty() && head.size() <= 6
        && head.find_first_not_of('#') == std::string::npos) {
        changed.type = RichBlockType::Heading;
        changed.headingLevel = static_cast<int>(head.size());
        matched = true;
    } else if (autoFormat.lists && (head == "-" || head == "*" || head == "+")) {
        changed.type = RichBlockType::ListItem;
        changed.orderedList = false;
        matched = true;
    } else if (autoFormat.lists && (head == "[ ]" || head == "[x]" || head == "[X]")) {
        changed.type = RichBlockType::ListItem;
        changed.orderedList = false;
        changed.checkbox = true;
        changed.checked = head != "[ ]";
        matched = true;
    } else if (autoFormat.lists && head.size() >= 2 && (head.back() == '.' || head.back() == ')')) {
        const std::string label = head.substr(0, head.size() - 1);
        const bool digits = label.size() <= 4 && label.find_first_not_of("0123456789") == std::string::npos;
        const bool letter = label.size() == 1 && std::isalpha(static_cast<unsigned char>(label[0]));
        if (digits || letter) {
            changed.type = RichBlockType::ListItem;
            changed.orderedList = true;
            if (digits) {
                const int number = std::stoi(label);   // locale-ok: ASCII digits only
                changed.listStartNumber = number > 1 ? number : 0;
                changed.numberFormat = RichNumberFormat::Decimal;
            } else {
                const bool upper = std::isupper(static_cast<unsigned char>(label[0])) != 0;
                changed.numberFormat = upper ? RichNumberFormat::UpperLetter : RichNumberFormat::LowerLetter;
                const int number = std::tolower(static_cast<unsigned char>(label[0])) - 'a' + 1;
                changed.listStartNumber = number > 1 ? number : 0;
            }
            if (head.back() == ')') changed.numberTemplate = "%1)";
            matched = true;
        }
    } else if (autoFormat.lists && head == ">") {
        changed.type = RichBlockType::BlockQuote;
        matched = true;
    }
    if (!matched) return false;
    {
        EditScope scope(*this, caret.blockIndex, 1);
        RichDocBlock& block = doc->blocks[static_cast<size_t>(caret.blockIndex)];
        changed.runs = block.runs;
        EraseRunRange(changed.runs, 0, end);
        block = std::move(changed);
        caret.byteOffset = 0;
        anchor = caret;
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::TypeText(const std::string& utf8) {
    if (!autoFormatEnabled) {
        InsertText(utf8);
        return false;
    }
    InsertText(ApplySmartQuotes(utf8));
    // Only a keystroke's worth of text triggers a correction; a paste does not.
    if (utf8.size() > 4) return false;
    return AutoFormatBeforeCaret();
}

void UCRichDocumentEditor::TypeEnter() {
    if (autoFormatEnabled && autoFormat.rules && !HasSelection() && !caret.InCell()
        && doc->blocks[static_cast<size_t>(caret.blockIndex)].type == RichBlockType::Paragraph) {
        const std::string text = BlockText(caret.blockIndex);
        const bool rule = text.size() >= 3 && caret.byteOffset == static_cast<int>(text.size())
                       && (text.find_first_not_of('-') == std::string::npos
                           || text.find_first_not_of('*') == std::string::npos
                           || text.find_first_not_of('_') == std::string::npos);
        if (rule) {
            {
                EditScope scope(*this, caret.blockIndex, 1);
                RichDocBlock& block = doc->blocks[static_cast<size_t>(caret.blockIndex)];
                block = RichDocBlock{};
                block.type = RichBlockType::HorizontalRule;
                RichDocBlock paragraph;
                doc->blocks.insert(doc->blocks.begin() + caret.blockIndex + 1, paragraph);
                caret = RichDocPosition(caret.blockIndex + 1, 0);
                anchor = caret;
            }
            coalescing = false;
            NotifyChanged();
            NotifySelectionChanged();
            return;
        }
    }
    SplitBlock();
}

// ===== CLIPBOARD SUPPORT =====

std::vector<RichDocBlock> UCRichDocumentEditor::ExtractRange(const RichDocRange& range) const {
    std::vector<RichDocBlock> out;
    if (range.IsEmpty()) return out;

    // A block of cells copies as a table of just those cells.
    int top = 0, left = 0, bottom = 0, right = 0;
    if (CellRectBetween(range.start, range.end, top, left, bottom, right)) {
        const RichDocBlock& source = doc->blocks[static_cast<size_t>(range.start.blockIndex)];
        const RichTableGrid grid = BuildTableGrid(source);
        RichDocBlock table = source;
        table.tableRows.clear();
        for (int r = top; r <= bottom; ++r) {
            RichTableRow row;
            row.header = source.tableRows[static_cast<size_t>(r)].header;
            for (int c = left; c <= right; ++c) {
                const RichTableGridSlot& slot = grid.At(r, c);
                if (slot.Occupied() && slot.origin) {
                    row.cells.push_back(source.tableRows[static_cast<size_t>(slot.row)]
                                            .cells[static_cast<size_t>(slot.cellIndex)]);
                }
            }
            table.tableRows.push_back(std::move(row));
        }
        if (static_cast<int>(source.tableColumnWidths.size()) == grid.columnCount) {
            table.tableColumnWidths.assign(source.tableColumnWidths.begin() + left,
                                           source.tableColumnWidths.begin() + right + 1);
        } else {
            table.tableColumnWidths.clear();
        }
        // A copied part of a table is as wide as its own columns, not the page.
        table.tableWidthPt = 0.0f;
        table.tableWidthPercent = 0.0f;
        out.push_back(std::move(table));
        return out;
    }

    // Copying inside a cell yields the selected run slice as a paragraph, so it
    // pastes as ordinary text wherever it lands.
    if (range.start.InCell()) {
        if (const std::vector<RichTextRun>* runs = RunsAt(range.start)) {
            RichDocBlock block;
            block.type = RichBlockType::Paragraph;
            block.runs = SliceRuns(*runs, range.start.byteOffset, range.end.byteOffset);
            out.push_back(std::move(block));
        }
        return out;
    }

    for (int b = range.start.blockIndex; b <= range.end.blockIndex && b < GetBlockCount(); b++) {
        RichDocBlock block = doc->blocks[b];
        if (IsTextBlockType(block.type)) {
            int textLength = static_cast<int>(RunsText(block.runs).size());
            int from = (b == range.start.blockIndex) ? range.start.byteOffset : 0;
            int to   = (b == range.end.blockIndex)   ? range.end.byteOffset   : textLength;
            if (b == range.end.blockIndex && from >= to && range.start.blockIndex != b) continue;
            block.runs = SliceRuns(block.runs, from, to);
        }
        out.push_back(block);
    }
    return out;
}

std::string UCRichDocumentEditor::RangeToPlainText(const RichDocRange& range) const {
    std::string out;
    for (const RichDocBlock& block : ExtractRange(range)) {
        if (!out.empty()) out += '\n';
        if (IsTextBlockType(block.type)) {
            out += RunsText(block.runs);
        } else if (block.type == RichBlockType::Table) {
            for (const auto& row : block.tableRows) {
                for (size_t c = 0; c < row.cells.size(); c++) {
                    if (c) out += '\t';
                    out += UCRichDocument::ConcatenateRunText(row.cells[c].runs);
                }
                out += '\n';
            }
        } else if (block.type == RichBlockType::Image) {
            out += block.imageAltText;
        }
    }
    return out;
}

namespace {
// Where `pos` ends up once `range` has been deleted (pos not inside it).
RichDocPosition PositionAfterDelete(const RichDocPosition& pos, const RichDocRange& range) {
    if (pos <= range.start) return pos;
    if (pos.SameContainer(range.end)) {
        RichDocPosition out = range.start;
        out.byteOffset = range.start.byteOffset + (pos.byteOffset - range.end.byteOffset);
        return out;
    }
    if (!range.start.InCell() && !range.end.InCell() && pos.blockIndex > range.end.blockIndex) {
        RichDocPosition out = pos;
        out.blockIndex -= range.end.blockIndex - range.start.blockIndex;
        return out;
    }
    return pos;
}
} // namespace

bool UCRichDocumentEditor::MoveRange(const RichDocRange& range, const RichDocPosition& target, bool copy) {
    if (range.IsEmpty()) return false;
    const RichDocPosition to = ClampPosition(target);
    // Onto itself: nothing to do. Its edges are fine for a copy.
    if (to > range.start && to < range.end) return false;
    if (!copy && (to == range.start || to == range.end)) return false;
    int top = 0, left = 0, bottom = 0, right = 0;
    if (CellRectBetween(range.start, range.end, top, left, bottom, right)) return false;
    const std::vector<RichDocBlock> moving = ExtractRange(range);
    if (moving.empty()) return false;

    const int first = std::min(range.start.blockIndex, to.blockIndex);
    const int last = std::max(range.end.blockIndex, to.blockIndex);
    {
        EditScope scope(*this, first, last - first + 1);
        RichDocPosition at = to;
        if (!copy) {
            DeleteRangeInternal(range);
            at = ClampPosition(PositionAfterDelete(to, range));
        }
        caret = anchor = at;
        pendingFormatValid = false;
        InsertBlocksInternal(moving);
        // The dropped text ends up selected, as it does in a word processor.
        anchor = at;
    }
    coalescing = false;
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

// Pasting into a table cell. A cell holds runs, not blocks, so:
// - a table pastes cell by cell into the grid from the caret's cell on, as a
//   spreadsheet does (cells past the table's edge are dropped);
// - anything else flows into the cell, one line per pasted paragraph.
void UCRichDocumentEditor::InsertBlocksIntoCellInternal(const std::vector<RichDocBlock>& blocks) {
    RichDocBlock& table = doc->blocks[static_cast<size_t>(caret.blockIndex)];
    if (blocks.size() == 1 && blocks[0].type == RichBlockType::Table) {
        const RichTableGrid target = BuildTableGrid(table);
        const RichTableGrid source = BuildTableGrid(blocks[0]);
        int originRow = 0, originColumn = 0;
        if (!target.OriginOf(caret.cellRow, caret.cellColumn, originRow, originColumn)) return;
        for (int r = 0; r < source.rowCount; ++r) {
            for (int c = 0; c < source.columnCount; ++c) {
                const RichTableGridSlot& from = source.At(r, c);
                if (!from.Occupied() || !from.origin) continue;
                int row = 0, cellIndex = 0;
                if (!target.CellAt(originRow + r, originColumn + c, row, cellIndex)) continue;
                const RichTableGridSlot& to = target.At(originRow + r, originColumn + c);
                if (!to.origin) continue;       // inside a merged cell: its origin already took one
                table.tableRows[static_cast<size_t>(row)].cells[static_cast<size_t>(cellIndex)].runs =
                    blocks[0].tableRows[static_cast<size_t>(from.row)].cells[static_cast<size_t>(from.cellIndex)].runs;
            }
        }
        caret = ClampPosition(ContainerEnd(caret));
        anchor = caret;
        return;
    }

    std::vector<RichTextRun> flowing;
    for (const RichDocBlock& block : blocks) {
        std::vector<RichTextRun> runs;
        if (IsTextBlockType(block.type)) {
            runs = block.runs;
        } else if (block.type == RichBlockType::Table) {
            // A table's text, a cell per tab and a row per line.
            for (const RichTableRow& row : block.tableRows) {
                RichTextRun line;
                line.lineBreakBefore = !runs.empty();
                for (size_t c = 0; c < row.cells.size(); ++c) {
                    if (c) line.text += '\t';
                    line.text += RunsText(row.cells[c].runs);
                }
                runs.push_back(line);
            }
        } else {
            continue;
        }
        if (runs.empty()) runs.emplace_back();
        runs.front().lineBreakBefore = !flowing.empty();
        flowing.insert(flowing.end(), runs.begin(), runs.end());
    }
    if (flowing.empty()) return;
    std::vector<RichTextRun>* target = MutableRunsAt(caret);
    if (!target) return;
    const int at = SplitRunAt(*target, caret.byteOffset);
    target->insert(target->begin() + at, flowing.begin(), flowing.end());
    CoalesceRuns(*target);
    caret.byteOffset += static_cast<int>(RunsText(flowing).size());
    caret = ClampPosition(caret);
    anchor = caret;
}

void UCRichDocumentEditor::InsertBlocks(const std::vector<RichDocBlock>& blocks) {
    if (blocks.empty()) return;
    RichDocRange selection = GetSelectionRange();
    int first = selection.start.blockIndex;
    int count = selection.end.blockIndex - first + 1;
    {
        EditScope scope(*this, first, count);
        if (HasSelection()) DeleteRangeInternal(selection);
        InsertBlocksInternal(blocks);
    }
    NotifyChanged();
    NotifySelectionChanged();
}

void UCRichDocumentEditor::InsertBlocksInternal(const std::vector<RichDocBlock>& incoming) {
    if (incoming.empty()) return;
    // A pasted copy of a bookmarked paragraph does not take its bookmark:
    // names are unique, and references stay with the original.
    std::vector<RichDocBlock> blocks = incoming;
    // Pasted text is a tracked insertion when tracking is on.
    if (trackChanges) {
        const int revision = CurrentRevision();
        auto mark = [revision](std::vector<RichTextRun>& runs) {
            for (RichTextRun& run : runs) {
                if (run.change == RichTextRun::Change::Deleted) continue;
                run.change = RichTextRun::Change::Inserted;
                run.revision = revision;
            }
        };
        for (RichDocBlock& block : blocks) {
            mark(block.runs);
            for (RichTableRow& row : block.tableRows) {
                for (RichTableCell& cell : row.cells) mark(cell.runs);
            }
        }
    }
    for (RichDocBlock& block : blocks) {
        auto& marks = block.bookmarks;
        marks.erase(std::remove_if(marks.begin(), marks.end(),
                                   [this](const std::string& name) { return doc->FindBookmark(name) >= 0; }),
                    marks.end());
    }
    {
        if (caret.InCell()) {
            InsertBlocksIntoCellInternal(blocks);
        } else if (blocks.size() == 1 && IsTextBlockType(blocks[0].type)
            && IsTextBlock(caret.blockIndex)) {
            // A single-paragraph paste flows into the current paragraph,
            // keeping its own run formatting.
            RichDocBlock& target = doc->blocks[caret.blockIndex];
            int at = SplitRunAt(target.runs, caret.byteOffset);
            std::vector<RichTextRun> inserted = blocks[0].runs;
            if (!inserted.empty()) inserted.front().lineBreakBefore = false;
            target.runs.insert(target.runs.begin() + at, inserted.begin(), inserted.end());
            int insertedBytes = static_cast<int>(RunsText(inserted).size());
            CoalesceRuns(target.runs);
            caret.byteOffset += insertedBytes;
            anchor = caret;
        } else {
            // Multi-block paste: the first pasted block flows into the current
            // paragraph and the last one keeps the text that followed the
            // caret, so pasting mid-sentence reads as one continuous edit.
            SplitBlockInternal();                       // caret now starts the tail
            int headIndex = caret.blockIndex - 1;
            int tailIndex = caret.blockIndex;
            RichDocBlock tailBlock = doc->blocks[tailIndex];
            doc->blocks.erase(doc->blocks.begin() + tailIndex);

            std::vector<RichDocBlock> pasted = blocks;
            if (IsTextBlockType(pasted.front().type) && IsTextBlock(headIndex)) {
                RichDocBlock& head = doc->blocks[headIndex];
                size_t joinAt = head.runs.size();
                head.runs.insert(head.runs.end(),
                                 pasted.front().runs.begin(), pasted.front().runs.end());
                if (joinAt < head.runs.size()) head.runs[joinAt].lineBreakBefore = false;
                CoalesceRuns(head.runs);
                pasted.erase(pasted.begin());
            }
            int insertAt = headIndex + 1;
            doc->blocks.insert(doc->blocks.begin() + insertAt, pasted.begin(), pasted.end());

            int lastIndex = pasted.empty() ? headIndex
                                           : insertAt + static_cast<int>(pasted.size()) - 1;
            caret = ClampPosition({lastIndex, BlockTextLength(lastIndex)});
            anchor = caret;

            if (IsTextBlock(lastIndex) && IsTextBlockType(tailBlock.type)) {
                RichDocBlock& last = doc->blocks[lastIndex];
                size_t joinAt = last.runs.size();
                last.runs.insert(last.runs.end(), tailBlock.runs.begin(), tailBlock.runs.end());
                if (joinAt < last.runs.size()) last.runs[joinAt].lineBreakBefore = false;
                CoalesceRuns(last.runs);
            } else if (!IsTextBlockType(tailBlock.type)
                       || !RunsText(tailBlock.runs).empty()) {
                doc->blocks.insert(doc->blocks.begin() + lastIndex + 1, tailBlock);
            }
        }
    }
}

// ===== HEADING SECTIONS =====

namespace {

// The level of the heading at `index` (1..6), or 0 for any other block.
int HeadingLevelOf(const std::vector<RichDocBlock>& blocks, int index) {
    if (index < 0 || index >= static_cast<int>(blocks.size())) return 0;
    const RichDocBlock& block = blocks[static_cast<size_t>(index)];
    if (block.type != RichBlockType::Heading) return 0;
    return block.headingLevel >= 1 && block.headingLevel <= 6 ? block.headingLevel : 0;
}

} // namespace

int UCRichDocumentEditor::HeadingSectionEnd(const std::vector<RichDocBlock>& blocks, int headingBlock) {
    const int level = HeadingLevelOf(blocks, headingBlock);
    if (level == 0) return -1;
    const int count = static_cast<int>(blocks.size());
    for (int i = headingBlock + 1; i < count; ++i) {
        const int other = HeadingLevelOf(blocks, i);
        if (other != 0 && other <= level) return i;
    }
    return count;
}

int UCRichDocumentEditor::SiblingHeading(const std::vector<RichDocBlock>& blocks, int headingBlock, bool forward) {
    const int level = HeadingLevelOf(blocks, headingBlock);
    if (level == 0) return -1;
    if (forward) {
        // The section ends at the next heading of its level or above: a
        // sibling when it is of the same level, the parent's next otherwise.
        const int end = HeadingSectionEnd(blocks, headingBlock);
        return HeadingLevelOf(blocks, end) == level ? end : -1;
    }
    for (int i = headingBlock - 1; i >= 0; --i) {
        const int other = HeadingLevelOf(blocks, i);
        if (other == 0 || other > level) continue;     // text, or a subheading of the sibling
        return other == level ? i : -1;                // a higher heading is the parent
    }
    return -1;
}

bool UCRichDocumentEditor::MoveHeadingSection(int headingBlock, int beforeBlock) {
    const int end = HeadingSectionEnd(headingBlock);
    if (end < 0) return false;
    const int count = GetBlockCount();
    beforeBlock = std::clamp(beforeBlock, 0, count);
    if (beforeBlock >= headingBlock && beforeBlock <= end) return false;   // into itself, or where it is
    {
        const int first = std::min(beforeBlock, headingBlock);
        const int last = std::max(beforeBlock, end);
        EditScope scope(*this, first, last - first);
        auto blocks = doc->blocks.begin();
        int moved = beforeBlock;
        if (beforeBlock < headingBlock) {
            std::rotate(blocks + beforeBlock, blocks + headingBlock, blocks + end);
        } else {
            std::rotate(blocks + headingBlock, blocks + end, blocks + beforeBlock);
            moved = beforeBlock - (end - headingBlock);
        }
        caret = anchor = RichDocPosition(moved, 0);
        pendingFormatValid = false;
        coalescing = false;
    }
    NotifyChanged();
    NotifySelectionChanged();
    return true;
}

bool UCRichDocumentEditor::MoveHeadingSectionUp(int headingBlock) {
    const int sibling = SiblingHeading(doc->blocks, headingBlock, false);
    return sibling >= 0 && MoveHeadingSection(headingBlock, sibling);
}

bool UCRichDocumentEditor::MoveHeadingSectionDown(int headingBlock) {
    const int sibling = SiblingHeading(doc->blocks, headingBlock, true);
    return sibling >= 0 && MoveHeadingSection(headingBlock, HeadingSectionEnd(sibling));
}

bool UCRichDocumentEditor::ChangeHeadingSectionLevel(int headingBlock, int delta) {
    const int end = HeadingSectionEnd(headingBlock);
    if (end < 0 || delta == 0) return false;
    for (int b = headingBlock; b < end; ++b) {
        const int level = HeadingLevelOf(doc->blocks, b);
        if (level != 0 && (level + delta < 1 || level + delta > 6)) return false;
    }
    {
        EditScope scope(*this, headingBlock, end - headingBlock);
        coalescing = false;
        for (int b = headingBlock; b < end; ++b) {
            const int level = HeadingLevelOf(doc->blocks, b);
            if (level == 0) continue;
            RichDocBlock& block = doc->blocks[static_cast<size_t>(b)];
            const int newLevel = level + delta;
            const std::string oldId = "Heading" + std::to_string(level);
            const std::string newId = "Heading" + std::to_string(newLevel);
            // A heading in its level's style follows the style of its new
            // level where its text still looks as the old one made it (a
            // document's own sizes), as a changed style is followed - not
            // where it was formatted by hand; one in a style of its own
            // keeps it and changes level only.
            if ((block.styleId.empty() || block.styleId == oldId) && doc->FindStyle(newId)) {
                RestyleBlock(block, doc->ResolveStyle(EffectiveStyleId(block)), doc->ResolveStyle(newId), false);
                if (!block.styleId.empty()) block.styleId = newId;
            }
            block.type = RichBlockType::Heading;
            block.headingLevel = newLevel;
        }
    }
    NotifyChanged();
    return true;
}

} // namespace UltraCanvas
