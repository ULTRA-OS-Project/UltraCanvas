// core/UltraCanvasTextArea.cpp
// Advanced text area component with syntax highlighting and full UTF-8 support
// Version: 3.24.1 - a key with Super held types nothing (Super+Space typed a space), in the hex view too
// Version: 3.24.0 - OnWheelTravel: a wheel event's measured travel scrolls the text, a touchpad's fraction as it comes
// Version: 3.23.1 - lines are laid out again whenever the visible width is another one than they were
//                 laid out for (FitLinesToVisibleArea): an area a container resized through
//                 SetBounds kept the old line breaks, and the ends of the lines were cut off.
//                 The line at the top of the view stays there
// Version: 3.23.0 - a Markdown task list shows checkboxes, ticked when a press is let go on one; a press
//                 dragged off it selects text; they are read as part of the line
// Version: 3.22.0 - error and warning markers are drawn (they were only kept)
// Version: 3.21.0 - typing asks for the correction of the word it completed; F7, the context-menu key and
//                 Shift+F10 open the context menu; undoing a correction keeps the word as typed
// Version: 3.20.0 - a right press on an editable area nobody has a menu for opens the edit menu
//                 (ShowEditContextMenu); a finger's press on the selection keeps it, its tremor
//                 selects nothing
// Version: 3.19.0 - 2026-12-05 - ApplyDarkTheme and ApplyTheme set the punctuation, assembly and
//                 register colours (black, unreadable on a dark ground, until now); ApplyLightTheme
//                 puts them and the default colour back to black after the dark preset
// Version: 3.18.1 - AppendText records no undo step and drops the history it made wrong: a
//                  build log saved a full copy of its text per line appended, up to 100
// Version: 3.18.0 - accessibility: in Markdown mode the text is read as rendered (markup gone,
//                  list markers, cells between tabs, alt text), headings and list items as
//                  attributes; spelling errors are misspelled runs; the text change is told
//                  with the caret, at the end of the frame
// Version: 3.17.0 - accessibility: GetAccessibleName, the text interface (AccessibleText) in
//                  characters over the lines; SetText and RebuildText announce the text,
//                  Render the caret and selection moves since the last frame
// Version: 3.16.0 - a finger's drag scrolls the text, as far as the wheel can; one on a thumb is the thumb's
// Version: 3.15.0 - the caret's line in Markdown is formatted like the rendered lines
//                 (StyleMarkdownCaretLine, after the tables are sized)
// Version: 3.14.2 - a selection or a search match paints inside a Markdown table's cells, and a
//                 selected rule, picture or display formula is tinted across its row;
//                 the empty ApplySelectionAttributes / ClearSelectionAttributes are gone
// Version: 3.14.1 - GetActualLineLayout: the caret's layout only for the line it was laid
//                 out for (a press moving the caret, then the release hit-tested
//                 before a frame, missed the line)
// Version: 3.14.0 - GetLineSpans: a subclass's own styled ranges on a plain line
// Version: 3.13.1 - Render lays the lines out again when tables were sized before the visible width
//                  was known (no word wrap: the first frame, a resize, a scrollbar)
// Version: 3.13.0 - a right-click on a read-only or display-only area the host and the
//                 spell checker leave alone opens Copy / Select All
// Version: 3.12.1 - Markdown tables: the grid in the border colour on pixel centres, the
//                 header fill meeting the rule under it
// Version: 3.12.0 - hidden characters: spaces, tabs, no-break and zero-width
//                 characters and line ends marked over the text (SetShowHiddenCharacters);
//                 a tooltip over a mark gives the character's name and code
// Version: 3.11.0 - auto-completion: a list of suggestions at the caret, chosen with the keys
//                 or a click, replacing the word before the caret
// Version: 3.10.0 - search matches marked in the line layouts and on the scrollbar,
//                 re-found after edits (deferred in large documents)
// Version: 3.9.1 - onFocusGained / onFocusLost fired after the area's own focus handling
// Version: 3.9.0 - ApplyTheme
// Version: 3.8.0 - an input method's composition is laid out in the caret's line
//                 at the caret, underlined, with the caret inside it; the view
//                 follows that caret. Composing over a selection replaces it;
//                 committed text, an empty composition or losing the focus
//                 ends it. It never enters the text, callbacks or undo stack.
// Version: 3.7.5 - scrolling down to the caret puts a whole line at the top of
//                 the view, not the tail of one (consoles that append); a line
//                 ending at the viewport's top edge is not drawn
// Version: 3.7.4 - list bullets "•" "◦" "▪" are drawn as shapes; an image placeholder
//                 says "Remote image:" / "Missing image:" instead of "🌐" / "⚠"
// Version: 3.7.3 - style.scrollbarWidth / scrollbarCornerRadius / scrollbarThumbInset
//                 replace the fixed 15px square scrollbar
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasTextArea.h"
#include "UltraCanvasDrawnMarks.h"
#include "UltraCanvasSyntaxTokenizer.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasCaret.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasEditMenu.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasListModel.h"
#include "UltraCanvasListDelegate.h"
#include "UltraCanvasListSelection.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasMenu.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include <algorithm>
#include <sstream>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <cctype>
#include <cstdlib>
#include "UltraCanvasPathUtf8.h"

namespace UltraCanvas {
// Constructor
    constexpr int lineShardSoftLimit = 4000;
    constexpr int lineShardHardLimit = 12000;

    UltraCanvasTextArea::UltraCanvasTextArea(const std::string& name, float x, float y,
                                             float width, float height)
            : UltraCanvasUIElement(name, x, y, width, height),
              horizontalScrollOffset(0),
              verticalScrollOffset(0),
              isReadOnly(false),
              wordWrap(false),
              highlightCurrentLine(false),
              isNeedRebuildLineLayouts(true),
              isNeedRecalculateVisibleArea(true)  {

        // Initialize with empty line
        lines.push_back(std::string());

        // Initialize style with defaults
        ApplyDefaultStyle();

        // Explicit scrolling glides; each eased step writes the offset and
        // repaints (see UltraCanvasSmoothScroll.h).
        scrollAnimV.Bind([this] { return static_cast<double>(verticalScrollOffset); },
                         [this](double v) {
                             verticalScrollOffset = static_cast<float>(v);
                             RequestRedraw();
                         });
        scrollAnimH.Bind([this] { return static_cast<double>(horizontalScrollOffset); },
                         [this](double v) {
                             horizontalScrollOffset = static_cast<float>(v);
                             RequestRedraw();
                         });

        // Initialize syntax highlighter if needed
        if (style.highlightSyntax) {
            syntaxTokenizer = std::make_unique<SyntaxTokenizer>();
        }
        ApplyThemeIfFollowing();
    }

// Destructor
    UltraCanvasTextArea::~UltraCanvasTextArea() {
        UltraCanvasCaret::GetInstance().Hide(this);
        CancelSearchHighlightRecompute();
        // Clear the liveness flag first, so a notifier already running on the
        // worker thread drops its repaint instead of touching a dying element,
        // then drop the queued job and any undelivered result: the service keys
        // those by this pointer's value, which a later element could reuse.
        spellAlive->store(false);
        if (spellContextId != 0) {
            UltraCanvasSpellChecker::Instance().CancelContext(spellContextId);
        }
    }

// Initialize default style
    void UltraCanvasTextArea::ApplyDefaultStyle() {
        auto* app = UltraCanvasApplication::GetInstance();
        if (app) {
            style.fontStyle.fontFamily = app->GetSystemFontStyle().fontFamily;
            style.fixedFontStyle.fontFamily = app->GetDefaultMonospacedFontStyle().fontFamily;
        }
        backgroundColor = {255, 255, 255, 255};

        style.fontStyle.fontSize = 11;
        style.fixedFontStyle.fontSize = 11;
        style.fontColor = {0, 0, 0, 255};
        style.lineHeight = 1.1;
        style.borderColor = {200, 200, 200, 255};
        style.selectionColor = {51, 153, 255, 100};
        style.cursorColor = {0, 0, 0, 255};
        style.currentLineColor = {240, 240, 240, 255};
        style.lineNumbersColor = {128, 128, 128, 255};
        style.lineNumbersBackgroundColor = {248, 248, 248, 255};
        style.currentLineHighlightColor = {255, 255, 0, 30};
        style.scrollbarTrackColor = {128, 128, 128, 255};
        style.scrollbarColor = {200, 200, 200, 255};
        style.textPadding = 5;
        style.showLineNumbers = false;
        style.highlightSyntax = false;

        // Syntax highlighting colors
        style.tokenStyles.keywordStyle.color = {0, 0, 255, 255};
        style.tokenStyles.typeStyle.color = {0x26, 0x7f, 0x99, 255};
        style.tokenStyles.functionStyle.color = {128, 0, 128, 255};
        style.tokenStyles.stringStyle.color = {0, 128, 0, 255};
        style.tokenStyles.characterStyle.color = {0, 128, 0, 255};
        style.tokenStyles.commentStyle.color = {128, 128, 128, 255};
        style.tokenStyles.numberStyle.color = {255, 128, 0, 255};
        style.tokenStyles.identifierStyle.color = {0, 128, 128, 255};
        style.tokenStyles.operatorStyle.color = {128, 0, 0, 255};
        style.tokenStyles.constantStyle.color = {0, 0, 128, 255};
        style.tokenStyles.preprocessorStyle.color = {64, 128, 128, 255};
        style.tokenStyles.builtinStyle.color = {128, 0, 255, 255};

    }

// ===== LINE ENDING HELPERS =====

    LineEndingType UltraCanvasTextArea::GetSystemDefaultLineEnding() {
#ifdef _WIN32
        return LineEndingType::CRLF;
#else
        return LineEndingType::LF;
#endif
    }

    LineEndingType UltraCanvasTextArea::DetectLineEnding(const std::string& text) {
        int lfCount = 0;
        int crlfCount = 0;
        int crCount = 0;

        for (size_t i = 0; i < text.size(); i++) {
            if (text[i] == '\r') {
                if (i + 1 < text.size() && text[i + 1] == '\n') {
                    crlfCount++;
                    i++; // skip the \n
                } else {
                    crCount++;
                }
            } else if (text[i] == '\n') {
                lfCount++;
            }
        }

        // No line endings found — use system default
        if (lfCount == 0 && crlfCount == 0 && crCount == 0) {
            return GetSystemDefaultLineEnding();
        }

        // Return the dominant type
        if (crlfCount >= lfCount && crlfCount >= crCount) return LineEndingType::CRLF;
        if (crCount >= lfCount && crCount >= crlfCount) return LineEndingType::CR;
        return LineEndingType::LF;
    }

    std::string UltraCanvasTextArea::LineEndingToString(LineEndingType type) {
        switch (type) {
            case LineEndingType::LF:   return "LF";
            case LineEndingType::CRLF: return "CRLF";
            case LineEndingType::CR:   return "CR";
        }
        return "LF";
    }

    std::string UltraCanvasTextArea::LineEndingSequence(LineEndingType type) {
        switch (type) {
            case LineEndingType::LF:   return "\n";
            case LineEndingType::CRLF: return "\r\n";
            case LineEndingType::CR:   return "\r";
        }
        return "\n";
    }

    void UltraCanvasTextArea::SetLineEnding(LineEndingType type) {
        if (lineEndingType != type) {
            lineEndingType = type;
            RebuildText();
            if (onLineEndingChanged) {
                onLineEndingChanged(lineEndingType);
            }
        }
    }

// ===== POSITION CONVERSION =====

    // Convert grapheme position to line/column (both in graphemes). Terminal segments
    // contribute visibleLen + 1 (the \n is one grapheme); continuation segments
    // contribute only their visible length (no boundary between them).
    std::pair<int, int> UltraCanvasTextArea::GetLineColumnFromPosition(int graphemePosition) const {
        int line = 0;
        int col = 0;
        int currentPos = 0;

        for (size_t i = 0; i < lines.size(); i++) {
            int vis = GetLineVisibleLength(static_cast<int>(i));
            int span = vis + (LineHasNewline(static_cast<int>(i)) ? 1 : 0);
            if (currentPos + vis >= graphemePosition) {
                line = static_cast<int>(i);
                col = graphemePosition - currentPos;
                return {line, col};
            }
            currentPos += span;
            line = static_cast<int>(i);
        }
        return {line, col};
    }

    // Convert line/column (in graphemes) to absolute grapheme position.
    int UltraCanvasTextArea::GetPositionFromLineColumn(int line, int graphemeColumn) const {
        int position = 0;

        for (int i = 0; i < line && i < static_cast<int>(lines.size()); i++) {
            int vis = GetLineVisibleLength(i);
            position += vis + (LineHasNewline(i) ? 1 : 0);
        }

        if (line < static_cast<int>(lines.size())) {
            position += std::min(graphemeColumn, GetLineVisibleLength(line));
        }

        return position;
    }

// ===== TEXT MANIPULATION METHODS =====

    void UltraCanvasTextArea::SetText(const std::string& newText, bool runNotifications) {
        // Detect and set line ending type from content (used only for save-side conversion)
        LineEndingType detectedEOL = DetectLineEnding(newText);
        bool eolChanged = (detectedEOL != lineEndingType);
        lineEndingType = detectedEOL;

        // Normalize to LF, keep \n inside terminal segments, shard long logical lines.
        lines = utf8_split_lines_sharded(newText, lineShardSoftLimit, lineShardHardLimit);
        if (lines.empty()) {
            lines.push_back(std::string());
        }

        // textContent is the verbatim concatenation of all segments.
        textContent.clear();
        size_t total = 0;
        for (const auto& l : lines) total += l.size();
        textContent.reserve(total);
        for (const auto& l : lines) textContent.append(l);

        // Full text replacement: invalidate the layout cache + MD index.
        SetCursorPosition({0, 0});
        currentLine.reset();
        currentLineIndex = -1;
        rawBlockLines.clear();
        rawBlockStart = -1;
        selectionStart = LineColumnIndex::INVALID;
        selectionEnd   = LineColumnIndex::INVALID;
        isNeedRebuildLineLayouts = true;
        isNeedRecalculateVisibleArea = true;
        RequestRedraw();
        QueueSpellCheck();
        AnnounceTextChange();   // whether or not the owner is told
        if (runNotifications && onTextChanged) {
            onTextChanged(textContent);
        }
        if (eolChanged && onLineEndingChanged) {
            onLineEndingChanged(lineEndingType);
        }
    }

    std::string UltraCanvasTextArea::GetText() const {
        return textContent;
    }

// ===== ACCESSIBILITY =====

    std::string UltraCanvasTextArea::GetAccessibleName() const {
        // The placeholder says what belongs in the area when nothing else does.
        return GetAccessibleNameOverride().empty() ? placeholderText : GetAccessibleNameOverride();
    }

    bool UltraCanvasTextArea::SetAccessibleValueText(const std::string& text) {
        if (isReadOnly || IsDisabled()) return false;
        SelectAll();
        if (!text.empty()) InsertText(text);
        else DeleteSelection();
        return true;
    }

    // The text as a screen reader moves through it, in characters (code
    // points) where the area keeps a line and a column. Each line is read as
    // it is shown:
    //   - plain text: the line itself;
    //   - Markdown mode, in a window: the line as rendered - its markup gone,
    //     a list item with its bullet or number, a table row's cells between
    //     tabs, a picture's alt text, a rule or a table's separator row as an
    //     empty line, a formula's lines as written. The line the caret is on
    //     reads so too, although it shows its source while it is edited, so
    //     the text does not change under a screen reader as the caret moves.
    //     Until the area is first drawn in a window nothing is rendered,
    //     and the source is read.
    // A long line is kept in several shards with no line feed between them;
    // the end of one is the start of the next.
    class UltraCanvasTextArea::AccessibleText : public IAccessibleText {
    public:
        explicit AccessibleText(UltraCanvasTextArea& owner) : area(owner) {}

        std::string GetAccessibleText() const override {
            if (!Rendered()) return area.textContent;
            std::string all;
            for (int i = 0; i < area.GetLineCount(); i++) {
                all += Shown(i).text;
                if (area.LineHasNewline(i)) all += '\n';
            }
            return all;
        }
        int GetCharacterCount() const override {
            if (!Rendered()) return UltraCanvasAccessibility::CharacterCount(area.textContent);
            int count = 0;
            for (int i = 0; i < area.GetLineCount(); i++) {
                count += ShownLength(i) + (area.LineHasNewline(i) ? 1 : 0);
            }
            return count;
        }
        int GetCaretOffset() const override { return OffsetOf(area.cursorPosition); }
        bool SetCaretOffset(int offset) override {
            area.ClearSelection();
            area.SetCursorPosition(SourceOf(offset));
            return true;
        }
        bool GetSelection(int& start, int& end) const override {
            if (!area.HasSelection()) {
                start = end = GetCaretOffset();
                return false;
            }
            start = OffsetOf(area.selectionStart);
            end = OffsetOf(area.selectionEnd);
            if (start > end) std::swap(start, end);
            return true;
        }
        bool SetSelection(int start, int end) override {
            if (start == end) return SetCaretOffset(start);
            const LineColumnIndex to = SourceOf(end);
            area.SetSelection(SourceOf(start), to);
            area.SetCursorPosition(to);
            return true;
        }
        bool IsReadOnly() const override { return area.isReadOnly || area.displayOnly || area.IsDisabled(); }

        Rect2Df GetCharacterBounds(int offset) const override {
            if (offset < 0 || offset > GetCharacterCount()) return Rect2Df(0, 0, 0, 0);
            const ShownPosition at = PositionOf(offset);
            const ShownLine line = Shown(at.line);
            const Rect2Di box = BoxOf(at.line, line, at.column);
            if (box.height <= 0) return Rect2Df(0, 0, 0, 0);
            // A picture or a formula is one box; a character is as wide as
            // the step to the next one on the same row - a line feed, or the
            // last character before a wrap, has no width.
            int width = box.width;
            if (width <= 0 && at.column < utf8_length(line.text)) {
                const Rect2Di next = BoxOf(at.line, line, at.column + 1);
                if (next.height > 0 && next.y == box.y) width = std::abs(next.x - box.x);
            }
            const Point2Df origin = area.GetPositionInWindow();
            return Rect2Df(origin.x + static_cast<float>(box.x), origin.y + static_cast<float>(box.y),
                           static_cast<float>(std::max(0, width)), static_cast<float>(box.height));
        }
        int GetOffsetAtPoint(const Point2Df& windowPoint) const override {
            const Point2Df origin = area.GetPositionInWindow();
            const Point2Df local(windowPoint.x - origin.x, windowPoint.y - origin.y);
            if (!area.GetLocalBounds().Contains(local)) return -1;
            LineColumnIndex at = area.PosToLineColumn(Point2Di(static_cast<int>(local.x), static_cast<int>(local.y)));
            if (!at.IsValid()) return -1;
            // A click on a table row puts the caret at the row's start, where
            // its source is then shown; a screen reader asks for the text of
            // the cell under the point.
            if (Rendered()) {
                if (auto* table = dynamic_cast<TableLineLayout*>(area.GetActualLineLayout(at.lineIndex))) {
                    const float x = area.visibleTextArea.x + table->bounds.x - area.horizontalScrollOffset;
                    const float y = area.visibleTextArea.y + table->bounds.y - area.verticalScrollOffset;
                    const float padding = area.markdownStyle.tableCellPadding;
                    const LineLayoutBase* under = nullptr;
                    for (const auto& cell : table->cellsLayouts) {
                        if (cell && cell->layout && (!under || local.x >= x + cell->bounds.x - padding)) under = cell.get();
                    }
                    if (under) {
                        const UCLayoutHitResult hit = under->layout->XYToIndex(
                                std::max(0, static_cast<int>(local.x - x - under->bounds.x)),
                                std::max(0, static_cast<int>(local.y - y - under->bounds.y)));
                        const std::string cellText = under->layout->GetText();
                        const int cp = utf8_byte_to_cp(cellText, hit.index) + hit.trailing;
                        at.columnIndex = VisibleCpToSourceCp(under->cpMap, cp);
                    }
                }
            }
            return OffsetOf(at);
        }

        AccessibleTextAttributes GetAttributesAt(int offset, int& runStart, int& runEnd) const override {
            AccessibleTextAttributes attributes;
            const int count = GetCharacterCount();
            runStart = 0;
            runEnd = count;
            if (count == 0) return attributes;
            offset = std::clamp(offset, 0, count - 1);
            const ShownPosition at = PositionOf(offset);
            // In Markdown mode a line's own look - a heading, a list item -
            // holds for that line alone.
            if (Rendered()) {
                runStart = offset - at.column;
                runEnd = runStart + ShownLength(at.line) + (area.LineHasNewline(at.line) ? 1 : 0);
                attributes.headingLevel = HeadingLevel(at.line);
                if (LineLayoutBase* line = RenderedLayout(at.line)) {
                    attributes.listItem = line->layoutType == LineLayoutType::UnorderedListItem ||
                                          line->layoutType == LineLayoutType::OrderedListItem;
                }
            }
            NarrowToSpelling(offset, at, attributes.misspelled, runStart, runEnd);
            return attributes;
        }

        std::string GetTextAtOffset(int offset, AccessibleTextBoundary boundary, int& start, int& end) const override {
            const int count = GetCharacterCount();
            if (count == 0) {
                start = end = 0;
                return "";
            }
            offset = std::clamp(offset, 0, count - 1);
            const ShownPosition at = PositionOf(offset);
            const ShownLine line = Shown(at.line);

            // A line as laid out: the characters whose caret sits on the same
            // row as this one's, with the line feed at the end of the last.
            if (boundary == AccessibleTextBoundary::Line) {
                const Rect2Di here = BoxOf(at.line, line, at.column);
                if (here.height > 0) {
                    const int length = utf8_length(line.text);
                    auto onThisRow = [&](int column) {
                        const Rect2Di box = BoxOf(at.line, line, column);
                        return box.height > 0 && box.y == here.y;
                    };
                    int from = at.column;
                    int to = at.column + 1;
                    while (from > 0 && onThisRow(from - 1)) from--;
                    while (to < length && onThisRow(to)) to++;
                    if (to >= length) to = area.LineHasNewline(at.line) ? length + 1 : length;
                    start = offset - (at.column - from);
                    end = offset + (to - at.column);
                    return utf8_substr(line.text + (area.LineHasNewline(at.line) ? "\n" : ""), from, to - from);
                }
                // Not laid out yet: the line up to its line feed.
            }

            // Words, sentences and paragraphs never reach past a line feed, so
            // they are looked for in the paragraph alone - the shards from the
            // last line feed to the next - not in all of the text.
            int first = at.line;
            int last = at.line;
            while (first > 0 && !area.LineHasNewline(first - 1)) first--;
            while (last + 1 < area.GetLineCount() && !area.LineHasNewline(last)) last++;
            std::string paragraph;
            int ahead = at.column;   // the paragraph's characters before `offset`
            for (int i = first; i <= last; i++) {
                const std::string text = i == at.line ? line.text : Shown(i).text;
                if (i < at.line) ahead += utf8_length(text);
                paragraph += text;
                if (area.LineHasNewline(i)) paragraph += '\n';
            }
            const int paragraphStart = offset - ahead;
            const std::string unit = UltraCanvasAccessibility::TextUnitAt(paragraph, ahead, boundary, start, end);
            start += paragraphStart;
            end += paragraphStart;
            return unit;
        }

    private:
        // One line as it is read: its text without the line feed, and where
        // each of its characters is in the source line (empty: the same).
        struct ShownLine {
            std::string text;
            std::vector<CpRun> cpMap;
        };
        // A place in the text read: a line, and a character of its ShownLine.
        struct ShownPosition {
            int line = 0;
            int column = 0;
        };

        // Lines are read as rendered: Markdown mode, in a window, once the
        // area has been measured for its first frame (layouts built before
        // that would be laid out at no width).
        bool Rendered() const {
            return area.editingMode == TextAreaEditingMode::MarkdownHybrid && area.GetRenderContext() != nullptr &&
                   area.visibleTextArea.width > 0.0f;
        }

        // The line's rendered layout - never the source the caret's line is
        // edited in - built if it is not yet; null when it cannot be.
        LineLayoutBase* RenderedLayout(int i) const {
            if (i < 0 || i >= area.GetLineCount()) return nullptr;
            const bool stale = area.isNeedRebuildLineLayouts || area.lineLayouts.size() != area.lines.size() ||
                               !area.lineLayouts[static_cast<size_t>(i)];
            if (stale) {
                IRenderContext* ctx = area.GetRenderContext();
                if (!ctx) return nullptr;
                area.UpdateLineLayouts(ctx);
                if (area.lineLayouts.size() != area.lines.size()) return nullptr;
            }
            return area.lineLayouts[static_cast<size_t>(i)].get();
        }

        // Appends a step of a map, keeping it in order: a step at the same
        // place as the last one replaces it.
        static void AddStep(std::vector<CpRun>& map, CpRun step) {
            while (!map.empty() && map.back().visibleCp >= step.visibleCp) map.pop_back();
            map.push_back(step);
        }

        ShownLine Shown(int i) const {
            ShownLine shown;
            LineLayoutBase* line = Rendered() ? RenderedLayout(i) : nullptr;
            if (!line) {
                shown.text = area.GetLineContent(i);
                return shown;
            }
            switch (line->layoutType) {
                case LineLayoutType::TableSeparatorRow:
                case LineLayoutType::HorizontalLine:
                case LineLayoutType::MathBlock:
                    // Nothing but lines (the closing fence draws the formula,
                    // whose lines read as written).
                    shown.cpMap = {{0, 0}};
                    return shown;
                case LineLayoutType::MathBlockCollapsed:
                    shown.text = area.GetLineContent(i);
                    return shown;
                case LineLayoutType::MarkdownImage:
                    if (auto* image = dynamic_cast<ImageLineLayout*>(line)) shown.text = image->altText;
                    shown.cpMap = {{0, 0}};
                    return shown;
                case LineLayoutType::TableHederRow:
                case LineLayoutType::TableRow:
                    if (auto* table = dynamic_cast<TableLineLayout*>(line)) {
                        // The cells, a tab between each two; a tab stands
                        // where the previous cell ends in the source.
                        int length = 0;
                        int lastSource = 0;
                        for (size_t c = 0; c < table->cellsLayouts.size(); c++) {
                            if (c > 0) {
                                AddStep(shown.cpMap, {length, lastSource});
                                shown.text += '\t';
                                length++;
                            }
                            const auto& cell = table->cellsLayouts[c];
                            if (!cell || !cell->layout) continue;
                            const std::string text = cell->layout->GetText();
                            const int cellLength = utf8_length(text);
                            if (cell->cpMap.empty()) AddStep(shown.cpMap, {length, 0});
                            for (const CpRun& step : cell->cpMap) AddStep(shown.cpMap, {length + step.visibleCp, step.sourceCp});
                            shown.text += text;
                            length += cellLength;
                            lastSource = VisibleCpToSourceCp(cell->cpMap, cellLength);
                        }
                        if (shown.cpMap.empty()) shown.cpMap = {{0, 0}};
                        return shown;
                    }
                    break;
                default:
                    break;
            }
            if (!line->layout) {
                shown.cpMap = {{0, 0}};
                return shown;
            }
            // A list item's bullet or number is drawn beside its text; it is
            // read as part of it, as it would be in a document.
            std::string marker;
            if (auto* bulleted = dynamic_cast<UnorderedListItemLayout*>(line)) {
                const auto& bullets = area.markdownStyle.nestedBulletCharacters;
                const int depth = std::clamp(bulleted->listDepth - 1, 0, static_cast<int>(bullets.size()) - 1);
                marker = line->checkbox ? std::string() : bullets[static_cast<size_t>(depth)] + " ";
            } else if (auto* numbered = dynamic_cast<OrderedListItemLayout*>(line)) {
                marker = std::to_string(numbered->orderedItemNumber) + ". ";
            }
            if (line->checkbox && line->checkbox->drawn) {
                marker += line->checkbox->checked ? "\xE2\x98\x91 " : "\xE2\x98\x90 ";   // a ticked or an empty box
            }
            const int markerLength = utf8_length(marker);
            shown.text = marker + line->layout->GetText();
            if (markerLength > 0) AddStep(shown.cpMap, {0, 0});
            if (line->cpMap.empty() && markerLength > 0) AddStep(shown.cpMap, {markerLength, 0});
            for (const CpRun& step : line->cpMap) AddStep(shown.cpMap, {markerLength + step.visibleCp, step.sourceCp});
            return shown;
        }

        int ShownLength(int i) const {
            return Rendered() ? utf8_length(Shown(i).text) : area.GetLineVisibleLength(i);
        }

        // A source line's character as read, and back.
        int ShownColumn(int i, int sourceColumn) const {
            if (!Rendered()) return sourceColumn;
            const ShownLine line = Shown(i);
            return std::clamp(SourceCpToVisibleCp(line.cpMap, sourceColumn), 0, utf8_length(line.text));
        }
        int SourceColumn(int i, const ShownLine& line, int column) const {
            if (!Rendered()) return column;
            return std::clamp(VisibleCpToSourceCp(line.cpMap, column), 0, area.GetLineVisibleLength(i));
        }

        int OffsetOf(const LineColumnIndex& position) const {
            if (!position.IsValid()) return 0;
            if (!Rendered()) return area.GetPositionFromLineColumn(position.lineIndex, position.columnIndex);
            int offset = 0;
            for (int i = 0; i < position.lineIndex && i < area.GetLineCount(); i++) {
                offset += ShownLength(i) + (area.LineHasNewline(i) ? 1 : 0);
            }
            return offset + ShownColumn(position.lineIndex, position.columnIndex);
        }
        ShownPosition PositionOf(int offset) const {
            int remaining = std::max(0, offset);
            const int lineCount = area.GetLineCount();
            for (int i = 0; i < lineCount; i++) {
                const int length = ShownLength(i);
                const bool newline = area.LineHasNewline(i);
                if (remaining < length || (remaining == length && (newline || i + 1 == lineCount))) return {i, remaining};
                remaining -= length + (newline ? 1 : 0);
            }
            return {std::max(0, lineCount - 1), ShownLength(lineCount - 1)};
        }
        LineColumnIndex SourceOf(int offset) const {
            const ShownPosition at = PositionOf(offset);
            return {at.line, SourceColumn(at.line, Shown(at.line), at.column)};
        }

        // Where the caret before a character is drawn, in the element: in
        // Markdown mode on whatever the line shows now (its rendering, or its
        // source while the caret is on it).
        Rect2Di BoxOf(int i, const ShownLine& line, int column) const {
            if (!Rendered()) return area.LineColumnToCursorPos({i, column});
            const int sourceColumn = SourceColumn(i, line, column);
            LineLayoutBase* drawn = area.GetActualLineLayout(i);
            if (!drawn) return Rect2Di(0, 0, 0, 0);
            const float x = area.visibleTextArea.x + drawn->bounds.x - area.horizontalScrollOffset;
            const float y = area.visibleTextArea.y + drawn->bounds.y - area.verticalScrollOffset;
            auto caretIn = [&](const ITextLayout& layout, const std::vector<CpRun>& cpMap, float dx, float dy) {
                const std::string text = layout.GetText();
                const int at = std::clamp(SourceCpToVisibleCp(cpMap, sourceColumn), 0, utf8_length(text));
                Rect2Di caret = layout.GetCursorPos(static_cast<int>(utf8_cp_to_byte(text, at))).strongPos;
                caret.x += static_cast<int>(dx);
                caret.y += static_cast<int>(dy);
                return caret;
            };
            if (auto* table = dynamic_cast<TableLineLayout*>(drawn)) {
                // The cell whose source holds the character, else the last.
                const LineLayoutBase* last = nullptr;
                for (const auto& cell : table->cellsLayouts) {
                    if (!cell || !cell->layout) continue;
                    last = cell.get();
                    const int end = VisibleCpToSourceCp(cell->cpMap, utf8_length(cell->layout->GetText()));
                    if (sourceColumn <= end) break;
                }
                if (last) return caretIn(*last->layout, last->cpMap, x + last->bounds.x, y + last->bounds.y);
            }
            if (!drawn->layout) {
                // A picture, a formula, a rule: the whole of it.
                return Rect2Di(static_cast<int>(x + drawn->layoutShift.x), static_cast<int>(y + drawn->layoutShift.y),
                               static_cast<int>(drawn->bounds.width), static_cast<int>(drawn->bounds.height));
            }
            return caretIn(*drawn->layout, drawn->cpMap, x + drawn->layoutShift.x, y + drawn->layoutShift.y);
        }

        // A Markdown heading's level (# to ######), else 0.
        int HeadingLevel(int i) const {
            LineLayoutBase* line = RenderedLayout(i);
            if (!line || line->layoutType != LineLayoutType::MarkDownLine) return 0;
            const std::string source = area.GetLineContent(i);
            size_t at = source.find_first_not_of(' ');
            if (at == std::string::npos || at > 3) return 0;
            int level = 0;
            while (at < source.size() && source[at] == '#') { level++; at++; }
            return (level >= 1 && level <= 6 && (at == source.size() || source[at] == ' ')) ? level : 0;
        }

        // The offset of a byte of the source text.
        int OffsetOfByte(size_t byte) const {
            LineColumnIndex position;
            if (!area.ByteOffsetToLineColumn(byte, position)) return byte == 0 ? 0 : GetCharacterCount();
            return OffsetOf(position);
        }

        // Narrows [runStart, runEnd) to the word the spell checker flagged at
        // `offset`, or to the stretch between the flagged words around it.
        void NarrowToSpelling(int offset, const ShownPosition& at, bool& misspelled, int& runStart, int& runEnd) const {
            misspelled = false;
            if (!area.spellCheckEnabled) return;
            area.RebaseSpellErrors();   // carried over the edits since the last check, as drawn
            if (area.spellErrors.empty() || area.spellErrorsText != area.textContent) return;
            size_t byte = 0;
            if (!area.LineColumnToByteOffset({at.line, SourceColumn(at.line, Shown(at.line), at.column)}, byte)) return;
            bool before = false, after = false;
            size_t lastEnd = 0, nextStart = 0;
            for (const SpellError& error : area.spellErrors) {
                const size_t from = error.startByte;
                const size_t to = error.startByte + error.byteLength;
                if (byte >= from && byte < to) {
                    misspelled = true;
                    runStart = std::max(runStart, OffsetOfByte(from));
                    runEnd = std::min(runEnd, OffsetOfByte(to));
                    break;
                }
                if (to <= byte && (!before || to > lastEnd)) { lastEnd = to; before = true; }
                if (from > byte && (!after || from < nextStart)) { nextStart = from; after = true; }
            }
            if (!misspelled) {
                if (before) runStart = std::max(runStart, OffsetOfByte(lastEnd));
                if (after) runEnd = std::min(runEnd, OffsetOfByte(nextStart));
            }
            // Whatever the mapping did, the run holds the character asked about.
            runStart = std::min(runStart, offset);
            runEnd = std::max(runEnd, offset + 1);
        }

        UltraCanvasTextArea& area;
    };

    IAccessibleText* UltraCanvasTextArea::GetAccessibleTextInterface() {
        if (editingMode == TextAreaEditingMode::Hex) return nullptr;
        if (!accessibleText) accessibleText = std::make_shared<AccessibleText>(*this);
        return accessibleText.get();
    }

    void UltraCanvasTextArea::AnnounceTextChange() {
        // Told when the area is next drawn, when the layouts a Markdown area's
        // text is read from are built again for it.
        accessibleTextChanged = true;
    }

    void UltraCanvasTextArea::AnnounceAccessibility() {
        if (editingMode == TextAreaEditingMode::Hex || !UltraCanvasAccessibility::HasListeners()) {
            accessibleTextChanged = false;
            return;
        }
        // The text first; the bridges work out what was inserted or deleted.
        if (accessibleTextChanged) {
            accessibleTextChanged = false;
            NotifyAccessibility(AccessibilityEventType::TextChanged);
        }
        auto same = [](const LineColumnIndex& a, const LineColumnIndex& b) {
            return a.lineIndex == b.lineIndex && a.columnIndex == b.columnIndex;
        };
        const bool selected = HasSelection();
        const bool selectionMoved = selected != announcedSelectionStart.IsValid() ||
                                    (selected && (!same(selectionStart, announcedSelectionStart) ||
                                                  !same(selectionEnd, announcedSelectionEnd)));
        const bool caretMoved = !same(cursorPosition, announcedCursor);
        announcedCursor = cursorPosition;
        announcedSelectionStart = selected ? selectionStart : LineColumnIndex::INVALID;
        announcedSelectionEnd = selected ? selectionEnd : LineColumnIndex::INVALID;
        // The bridges report a selection change with the caret's place in it.
        if (selectionMoved) NotifyAccessibility(AccessibilityEventType::SelectionChanged);
        else if (caretMoved) NotifyAccessibility(AccessibilityEventType::CaretMoved);
    }

    void UltraCanvasTextArea::InsertText(const std::string& textToInsert) {
        if (isReadOnly) return;

        // Typing over a selection is one step, the deletion with it.
        EditStep step(*this, TextEditKind::Typing, textToInsert);
        SaveState();
        if (HasSelection()) {
            DeleteSelection();
        }

        int line = std::max(0, cursorPosition.lineIndex);
        int col  = std::max(0, cursorPosition.columnIndex);
        int startLine = line;

        if (lines.empty()) {
            lines.push_back(std::string());
            InsertLineLayoutEntry(0);
            line = 0;
            col  = 0;
        }

        // Ensure cursor sits inside the visible portion, not at/after the trailing \n.
        if (col > GetLineVisibleLength(line)) col = GetLineVisibleLength(line);

        const char* p   = textToInsert.c_str();
        const char* end = p + textToInsert.size();
        while (p < end) {
            if (*p == '\r' || *p == '\n') {
                bool isCRLF = (*p == '\r' && p + 1 < end && *(p + 1) == '\n');
                int vis = GetLineVisibleLength(line);
                bool wasTerminal = LineHasNewline(line);
                std::string cur = lines[line];
                std::string left  = utf8_substr(cur, 0, col);
                std::string right = utf8_substr(cur, col, vis - col);
                if (wasTerminal) right.append("\n");
                left.append("\n");
                lines[line] = std::move(left);
                lines.insert(lines.begin() + line + 1, std::move(right));
                InsertLineLayoutEntry(line + 1);
                line++;
                col = 0;
                p += isCRLF ? 2 : 1;
            } else {
                const char* next = g_utf8_next_char(p);
                std::string ch(p, static_cast<size_t>(next - p));
                utf8_insert(lines[line], col, ch);
                col++;
                p = next;
            }
        }

        // Remember cursor as absolute grapheme position, then re-shard touched range
        // (which may insert new entries and shift line indices), then resolve cursor.
        int cursorAbs = GetPositionFromLineColumn(line, col);

        for (int i = startLine; i <= line && i < static_cast<int>(lines.size()); ) {
            InvalidateLineLayout(i);
            int added = ReshardSegment(i);
            line += added;
            i += 1 + added;
        }

        auto lc = GetLineColumnFromPosition(cursorAbs);
        SetCursorPosition({lc.first, lc.second});

        RebuildText();
    }

    void UltraCanvasTextArea::AppendText(const std::string& text) {
        if (text.empty()) return;
        // Programmatic append for consoles/logs. InsertText() refuses to edit a
        // read-only area, so lift the flag for the duration of the append. Reuses
        // InsertText's incremental line-layout handling and cursor auto-scroll.
        bool wasReadOnly = isReadOnly;
        isReadOnly = false;
        ClearSelection();
        int last = std::max(0, GetLineCount() - 1);
        cursorPosition = LineColumnIndex{last, GetLineVisibleLength(last)};
        // The program's text, not an edit of the person's: no undo step.
        // InsertText saved one - a full copy of the text - for every line a
        // log or a build output appended, up to 100 of them. A step from
        // before the append would take the appended text away with it when
        // undone, so the history goes as well (an output panel has none).
        undoStack.clear();
        redoStack.clear();
        editRunOpen = false;   // no run to join across the append
        recordingUndo = false;
        InsertText(text);
        recordingUndo = true;
        isReadOnly = wasReadOnly;
    }

    void UltraCanvasTextArea::InsertCodepoint(char32_t codepoint) {
        if (isReadOnly) return;

        InsertText(utf8_encode(codepoint));
    }

    void UltraCanvasTextArea::InsertNewLine() {
        if (isReadOnly) return;

        SaveState(TextEditKind::Typing, "\n");
        int line = cursorPosition.lineIndex;
        int col  = cursorPosition.columnIndex;

        if (lines.empty()) {
            lines.push_back(std::string());
            InsertLineLayoutEntry(0);
            line = 0;
            col  = 0;
        }

        int vis = GetLineVisibleLength(line);
        if (col > vis) col = vis;
        bool wasTerminal = LineHasNewline(line);

        std::string cur = lines[line];
        std::string left  = utf8_substr(cur, 0, col);
        std::string right = utf8_substr(cur, col, vis - col);
        if (wasTerminal) right.append("\n");
        left.append("\n");
        lines[line] = std::move(left);
        lines.insert(lines.begin() + line + 1, std::move(right));
        InvalidateLineLayout(line);
        InsertLineLayoutEntry(line + 1);

        SetCursorPosition({line + 1, 0});

        RebuildText();
    }

    void UltraCanvasTextArea::InsertTab() {
        if (isReadOnly) return;

        // Insert spaces for tab
        std::string tabStr(tabSize, ' ');
        InsertText(tabStr);
    }

    // Delete one codepoint backward (backspace)
    void UltraCanvasTextArea::DeleteCharacterBackward() {
        if (isReadOnly) return;
        if (cursorPosition.lineIndex == 0 && cursorPosition.columnIndex == 0) return;

        int line = cursorPosition.lineIndex;
        int col  = cursorPosition.columnIndex;
        SaveState(TextEditKind::Delete,
                  col > 0 && line < static_cast<int>(lines.size()) ? utf8_char_at(lines[line], col - 1)
                                                                  : std::string("\n"));

        if (col > 0) {
            utf8_erase(lines[line], col - 1, 1);
            InvalidateLineLayout(line);
            SetCursorPosition({line, col - 1});
        } else if (line > 0) {
            int prevVis = GetLineVisibleLength(line - 1);
            bool prevTerminal = LineHasNewline(line - 1);
            if (prevTerminal) {
                // Strip \n from previous segment (the "deleted" character)
                lines[line - 1].pop_back();
            }
            // Current segment carries its own \n forward if it is terminal.
            lines[line - 1].append(lines[line]);
            lines.erase(lines.begin() + line);
            InvalidateLineLayout(line - 1);
            RemoveLineLayoutEntry(line);
            SetCursorPosition({line - 1, prevVis});
            ReshardSegment(line - 1);
        }

        RebuildText();
    }

    // Delete one codepoint forward (delete key)
    void UltraCanvasTextArea::DeleteCharacterForward() {
        if (isReadOnly) return;

        int line = cursorPosition.lineIndex;
        int col  = cursorPosition.columnIndex;
        SaveState(TextEditKind::Delete,
                  line < static_cast<int>(lines.size()) && col < GetLineVisibleLength(line)
                      ? utf8_char_at(lines[line], col) : std::string("\n"));

        if (line < static_cast<int>(lines.size())) {
            int vis = GetLineVisibleLength(line);
            if (col < vis) {
                utf8_erase(lines[line], col, 1);
                InvalidateLineLayout(line);
            } else if (line < static_cast<int>(lines.size()) - 1) {
                if (LineHasNewline(line)) {
                    lines[line].pop_back();  // strip \n (the "deleted" character)
                }
                lines[line].append(lines[line + 1]);
                lines.erase(lines.begin() + line + 1);
                InvalidateLineLayout(line);
                RemoveLineLayoutEntry(line + 1);
                ReshardSegment(line);
            }

            RebuildText();
        }
    }

    void UltraCanvasTextArea::DeleteSelection() {
        if (!HasSelection() || isReadOnly) return;

        SaveState(TextEditKind::Delete, GetSelectedText());
        // Lexicographic ordering on (lineIndex, columnIndex).
        LineColumnIndex a = selectionStart, b = selectionEnd;
        if (a.lineIndex > b.lineIndex ||
            (a.lineIndex == b.lineIndex && a.columnIndex > b.columnIndex)) {
            std::swap(a, b);
        }
        int startLine = a.lineIndex, startCol = a.columnIndex;
        int endLine   = b.lineIndex, endCol   = b.columnIndex;

        int sv = GetLineVisibleLength(startLine);
        int ev = GetLineVisibleLength(endLine);
        if (startCol > sv) startCol = sv;
        if (endCol > ev) endCol = ev;

        if (startLine == endLine) {
            utf8_erase(lines[startLine], startCol, endCol - startCol);
            InvalidateLineLayout(startLine);
        } else {
            bool endTerminal = LineHasNewline(endLine);
            std::string newLine = utf8_substr(lines[startLine], 0, startCol);
            std::string tail = utf8_substr(lines[endLine], endCol, ev - endCol);
            if (endTerminal) tail.append("\n");
            newLine.append(tail);
            lines[startLine] = std::move(newLine);
            lines.erase(lines.begin() + startLine + 1, lines.begin() + endLine + 1);
            InvalidateLineLayout(startLine);
            for (int i = endLine; i > startLine; i--) {
                RemoveLineLayoutEntry(i);
            }
        }

        SetCursorPosition({startLine, startCol});
        selectionStart = LineColumnIndex::INVALID;
        selectionEnd   = LineColumnIndex::INVALID;

        ReshardSegment(startLine);
        RebuildText();
    }
// ===== CURSOR MOVEMENT METHODS (Grapheme-aware) =====

    void UltraCanvasTextArea::MoveCursorLeft(bool selecting) {
        if (cursorPosition.lineIndex == 0 && cursorPosition.columnIndex == 0) return;

        LineColumnIndex oldPos = cursorPosition;
        int line = cursorPosition.lineIndex;
        int col  = cursorPosition.columnIndex;

        // Try layout-based cursor movement (correct bidi/complex-script handling).
        if (col > 0) {
            SetCursorPosition({line, col - 1});
        } else if (line > 0) {
            SetCursorPosition({line - 1, GetLineVisibleLength(line - 1)});
        }

        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }
        RequestRedraw();
        if (onCursorPositionChanged) {
            onCursorPositionChanged(cursorPosition);
        }
    }

    void UltraCanvasTextArea::MoveCursorRight(bool selecting) {
        int totalLines = (int)lines.size();
        if (cursorPosition.lineIndex >= totalLines - 1 &&
            (totalLines == 0 || cursorPosition.columnIndex >= GetLineVisibleLength(cursorPosition.lineIndex))) {
            return;
        }

        LineColumnIndex oldPos = cursorPosition;
        int line = cursorPosition.lineIndex;
        int col  = cursorPosition.columnIndex;

        int lineCps = GetLineVisibleLength(line);
        if (col < lineCps) {
            SetCursorPosition({line, col + 1});
        } else if (line + 1 < totalLines) {
            SetCursorPosition({line + 1, 0});
        }

        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }
        RequestRedraw();
        if (onCursorPositionChanged) {
            onCursorPositionChanged(cursorPosition);
        }
    }

    // Vertical cursor movement uses the layout-based cursor rect to walk across wrapped sub-lines
    // inside a single ITextLayout (handled by PosToLineColumn → Pango XYToIndex) as well as
    // across logical line boundaries. No displayLines table needed.
    void UltraCanvasTextArea::MoveCursorUp(bool selecting) {
        LineColumnIndex oldPos = cursorPosition;
        Rect2Di curRect = LineColumnToCursorPos(cursorPosition);
        LineColumnIndex newPos = cursorPosition;
        if (curRect.IsValid()) {
            int targetX = curRect.x;
            int targetY = curRect.y - 2;
            LineColumnIndex hit = PosToLineColumn({targetX, targetY});
            if (hit.lineIndex >= 0 &&
                (hit.lineIndex < cursorPosition.lineIndex ||
                 (hit.lineIndex == cursorPosition.lineIndex && hit.columnIndex < cursorPosition.columnIndex))) {
                newPos = hit;
            } else if (cursorPosition.lineIndex > 0) {
                newPos.lineIndex = cursorPosition.lineIndex - 1;
                newPos.columnIndex = std::min(cursorPosition.columnIndex,
                                              GetLineVisibleLength(newPos.lineIndex));
            }
        } else if (cursorPosition.lineIndex > 0) {
            newPos.lineIndex = cursorPosition.lineIndex - 1;
            newPos.columnIndex = std::min(cursorPosition.columnIndex,
                                          GetLineVisibleLength(newPos.lineIndex));
        } else {
            return;
        }
        SetCursorPosition(newPos);
        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }
        RequestRedraw();
        if (onCursorPositionChanged) {
            onCursorPositionChanged(newPos);
        }
    }

    void UltraCanvasTextArea::MoveCursorDown(bool selecting) {
        LineColumnIndex oldPos = cursorPosition;
        Rect2Di curRect = LineColumnToCursorPos(cursorPosition);
        LineColumnIndex newPos = cursorPosition;
        if (curRect.IsValid()) {
            int targetX = curRect.x;
            int targetY = curRect.y + curRect.height + 2;
            LineColumnIndex hit = PosToLineColumn({targetX, targetY});
            if (hit.lineIndex >= 0 &&
                (hit.lineIndex > cursorPosition.lineIndex ||
                 (hit.lineIndex == cursorPosition.lineIndex && hit.columnIndex > cursorPosition.columnIndex))) {
                newPos = hit;
            } else if (cursorPosition.lineIndex < (int)lines.size() - 1) {
                newPos.lineIndex = cursorPosition.lineIndex + 1;
                newPos.columnIndex = std::min(cursorPosition.columnIndex,
                                              GetLineVisibleLength(newPos.lineIndex));
            }
        } else if (cursorPosition.lineIndex < (int)lines.size() - 1) {
            newPos.lineIndex = cursorPosition.lineIndex + 1;
            newPos.columnIndex = std::min(cursorPosition.columnIndex,
                                          GetLineVisibleLength(newPos.lineIndex));
        } else {
            return;
        }
        SetCursorPosition(newPos);
        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }
        RequestRedraw();
        if (onCursorPositionChanged) {
            onCursorPositionChanged(newPos);
        }
    }

    void UltraCanvasTextArea::MoveCursorWordLeft(bool selecting) {
        int line = cursorPosition.lineIndex;
        int col  = cursorPosition.columnIndex;
        if (line >= static_cast<int>(lines.size())) return;

        LineColumnIndex oldPos = cursorPosition;

        if (col == 0) {
            if (line > 0) {
                line--;
                col = GetLineVisibleLength(line);
            } else {
                if (selecting) {
                    if (selectionStart.lineIndex < 0) selectionStart = cursorPosition;
                    selectionEnd = cursorPosition;
                } else {
                    selectionStart = LineColumnIndex::INVALID;
                    selectionEnd   = LineColumnIndex::INVALID;
                }
                return;
            }
        } else {
            const std::string& currentLine = lines[line];
            while (col > 0) {
                gunichar cp = utf8_get_cp(currentLine, col - 1);
                if (g_unichar_isalnum(cp) || cp == '_') break;
                col--;
            }
            while (col > 0) {
                gunichar cp = utf8_get_cp(currentLine, col - 1);
                if (!g_unichar_isalnum(cp) && cp != '_') break;
                col--;
            }
        }

        SetCursorPosition({line, col});

        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }

        RequestRedraw();
        if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
    }

    void UltraCanvasTextArea::MoveCursorWordRight(bool selecting) {
        int line = cursorPosition.lineIndex;
        int col  = cursorPosition.columnIndex;
        if (line >= static_cast<int>(lines.size())) return;

        LineColumnIndex oldPos = cursorPosition;
        const std::string& currentLine = lines[line];
        int lineLen = GetLineVisibleLength(line);

        if (col >= lineLen) {
            if (line + 1 < static_cast<int>(lines.size())) {
                line++;
                col = 0;
            } else {
                if (selecting) {
                    if (selectionStart.lineIndex < 0) selectionStart = cursorPosition;
                    selectionEnd = cursorPosition;
                } else {
                    selectionStart = LineColumnIndex::INVALID;
                    selectionEnd   = LineColumnIndex::INVALID;
                }
                return;
            }
        } else {
            while (col < lineLen) {
                gunichar cp = utf8_get_cp(currentLine, col);
                if (g_unichar_isalnum(cp) || cp == '_') break;
                col++;
            }
            while (col < lineLen) {
                gunichar cp = utf8_get_cp(currentLine, col);
                if (!g_unichar_isalnum(cp) && cp != '_') break;
                col++;
            }
        }

        SetCursorPosition({line, col});

        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }

        RequestRedraw();
        if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
    }

    void UltraCanvasTextArea::MoveCursorPageUp(bool selecting) {
        LineColumnIndex oldPos = cursorPosition;
        Rect2Di curRect = LineColumnToCursorPos(cursorPosition);
        LineColumnIndex newPos = cursorPosition;
        if (curRect.IsValid()) {
            int targetY = curRect.y - visibleTextArea.height;
            LineColumnIndex hit = PosToLineColumn({curRect.x, targetY});
            if (hit.lineIndex >= 0) newPos = hit;
        } else if (cursorPosition.lineIndex > 0) {
            newPos.lineIndex  = std::max(0, cursorPosition.lineIndex - PageLineCount());
            newPos.columnIndex = std::min(cursorPosition.columnIndex,
                                          GetLineVisibleLength(newPos.lineIndex));
        } else {
            return;
        }
        SetCursorPosition(newPos);
        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }

        RequestRedraw();
        if (onCursorPositionChanged) onCursorPositionChanged(newPos);
    }

    void UltraCanvasTextArea::MoveCursorPageDown(bool selecting) {
        LineColumnIndex oldPos = cursorPosition;
        Rect2Di curRect = LineColumnToCursorPos(cursorPosition);
        LineColumnIndex newPos = cursorPosition;
        if (curRect.IsValid()) {
            int targetY = curRect.y + visibleTextArea.height;
            LineColumnIndex hit = PosToLineColumn({curRect.x, targetY});
            if (hit.lineIndex >= 0) newPos = hit;
        } else if (cursorPosition.lineIndex < (int)lines.size() - 1) {
            newPos.lineIndex  = std::min((int)lines.size() - 1, cursorPosition.lineIndex + PageLineCount());
            newPos.columnIndex = std::min(cursorPosition.columnIndex,
                                          GetLineVisibleLength(newPos.lineIndex));
        } else {
            return;
        }

        SetCursorPosition(newPos);
        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }

        if (onCursorPositionChanged) onCursorPositionChanged(newPos);
    }

    void UltraCanvasTextArea::MoveCursorToLineStart(bool selecting) {
        int line = cursorPosition.lineIndex;
        LineColumnIndex oldPos = cursorPosition;
        int targetCol = 0;
        if (wordWrap) {
            Rect2Di curRect = LineColumnToCursorPos(cursorPosition);
            if (curRect.IsValid()) {
                LineColumnIndex hit = PosToLineColumn(Point2Di(visibleTextArea.x, curRect.y + 3));
                if (hit.lineIndex == line) targetCol = hit.columnIndex;
            }
        }
        SetCursorPosition({line, targetCol});
        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }

        RequestRedraw();
        if (onCursorPositionChanged) {
            onCursorPositionChanged(cursorPosition);
        }
    }

    void UltraCanvasTextArea::MoveCursorToLineEnd(bool selecting) {
        int line = cursorPosition.lineIndex;
        LineColumnIndex oldPos = cursorPosition;

        if (line < static_cast<int>(lines.size())) {
            int vis = GetLineVisibleLength(line);
            int targetCol = vis;
            if (wordWrap) {
                Rect2Di curRect = LineColumnToCursorPos(cursorPosition);
                if (curRect.IsValid()) {
                    int farRight = 0x7fffffff / 1024;
                    LineColumnIndex hit = PosToLineColumn({farRight, curRect.y + 3});
                    if (hit.lineIndex == line) targetCol = std::min(hit.columnIndex, vis);
                }
            }
            SetCursorPosition({line, targetCol});
            if (selecting) {
                if (selectionStart.lineIndex < 0) selectionStart = oldPos;
                selectionEnd = cursorPosition;
            } else {
                selectionStart = LineColumnIndex::INVALID;
                selectionEnd   = LineColumnIndex::INVALID;
            }

            RequestRedraw();
            if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
        }
    }

    void UltraCanvasTextArea::MoveCursorToStart(bool selecting) {
        LineColumnIndex oldPos = cursorPosition;
        SetCursorPosition({0, 0});
        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }

        if (onCursorPositionChanged) onCursorPositionChanged({0, 0});
    }

    void UltraCanvasTextArea::MoveCursorToEnd(bool selecting) {
        LineColumnIndex oldPos = cursorPosition;
        int toLine = std::max(static_cast<int>(lines.size()) - 1, 0);
        int lineLength = GetLineVisibleLength(toLine);
        SetCursorPosition({toLine, lineLength});
        if (selecting) {
            if (selectionStart.lineIndex < 0) selectionStart = oldPos;
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
        }

        if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
    }

// ===== SELECTION METHODS =====

    void UltraCanvasTextArea::SelectAll() {
        if (lines.empty()) {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd = LineColumnIndex::INVALID;
            return;
        }
        selectionStart = {0, 0};
        int last = (int)lines.size() - 1;
        selectionEnd  = {last, GetLineVisibleLength(last)};
        SetCursorPosition(selectionEnd);

        RequestRedraw();
    }

    void UltraCanvasTextArea::SelectLine(int lineIndex) {
        if (lineIndex >= 0 && lineIndex < static_cast<int>(lines.size())) {
            selectionStart = {lineIndex, 0};
            selectionEnd   = {lineIndex, GetLineVisibleLength(lineIndex)};
            SetCursorPosition(selectionEnd);
            RequestRedraw();
        }
    }

    void UltraCanvasTextArea::SelectWord() {
        int line = cursorPosition.lineIndex;
        int col  = cursorPosition.columnIndex;
        if (line >= static_cast<int>(lines.size())) return;

        const std::string& currentLine = lines[line];
        int lineLen = GetLineVisibleLength(line);
        if (lineLen == 0) return;

        int wordStart = col;
        while (wordStart > 0) {
            gunichar cp = utf8_get_cp(currentLine, wordStart - 1);
            if (!g_unichar_isalnum(cp) && cp != '_') break;
            wordStart--;
        }
        int wordEnd = col;
        while (wordEnd < lineLen) {
            gunichar cp = utf8_get_cp(currentLine, wordEnd);
            if (!g_unichar_isalnum(cp) && cp != '_') break;
            wordEnd++;
        }

        selectionStart = {line, wordStart};
        selectionEnd   = {line, wordEnd};
        SetCursorPosition(selectionEnd);
    }

    // Public API: arguments are flat codepoint positions.
    void UltraCanvasTextArea::SetSelection(int startGrapheme, int endGrapheme) {
        auto [sLine, sCol] = GetLineColumnFromPosition(startGrapheme);
        auto [eLine, eCol] = GetLineColumnFromPosition(endGrapheme);
        selectionStart = {sLine, sCol};
        selectionEnd   = {eLine, eCol};
        RequestRedraw();
    }

    void UltraCanvasTextArea::ClearSelection() {
        selectionStart = LineColumnIndex::INVALID;
        selectionEnd   = LineColumnIndex::INVALID;
        RequestRedraw();
    }

    bool UltraCanvasTextArea::HasSelection() const {
        if (selectionStart.lineIndex < 0 || selectionEnd.lineIndex < 0) return false;
        return !(selectionStart.lineIndex == selectionEnd.lineIndex &&
                 selectionStart.columnIndex == selectionEnd.columnIndex);
    }

    // Hit test against the current selection, used by the right-click handler to
    // decide whether opening a context menu should move the caret.
    bool UltraCanvasTextArea::IsPositionInsideSelection(const Point2Di& pos) {
        if (!HasSelection()) return false;

        const LineColumnIndex hit = PosToLineColumn(pos);
        if (!hit.IsValid()) return false;

        LineColumnIndex a = selectionStart, b = selectionEnd;
        if (a.lineIndex > b.lineIndex ||
            (a.lineIndex == b.lineIndex && a.columnIndex > b.columnIndex)) std::swap(a, b);

        if (hit.lineIndex < a.lineIndex || hit.lineIndex > b.lineIndex) return false;
        if (hit.lineIndex == a.lineIndex && hit.columnIndex < a.columnIndex) return false;
        if (hit.lineIndex == b.lineIndex && hit.columnIndex >= b.columnIndex) return false;
        return true;
    }

    int UltraCanvasTextArea::GetSelectionMinGrapheme() const {
        if (!HasSelection()) return -1;
        LineColumnIndex a = selectionStart, b = selectionEnd;
        if (a.lineIndex > b.lineIndex ||
            (a.lineIndex == b.lineIndex && a.columnIndex > b.columnIndex)) std::swap(a, b);
        return GetPositionFromLineColumn(a.lineIndex, a.columnIndex);
    }

    std::string UltraCanvasTextArea::GetSelectedText() const {
        if (!HasSelection()) return std::string();
        LineColumnIndex a = selectionStart, b = selectionEnd;
        if (a.lineIndex > b.lineIndex ||
            (a.lineIndex == b.lineIndex && a.columnIndex > b.columnIndex)) std::swap(a, b);
        int startLine = a.lineIndex, startCol = a.columnIndex;
        int endLine   = b.lineIndex, endCol   = b.columnIndex;

        std::string result;
        for (int i = startLine; i <= endLine && i < static_cast<int>(lines.size()); i++) {
            int vis = GetLineVisibleLength(i);
            int colStart = (i == startLine) ? std::min(startCol, vis) : 0;
            int colEnd   = (i == endLine)   ? std::min(endCol, vis)   : vis;
            result.append(utf8_substr(lines[i], colStart, colEnd - colStart));
            // Only emit \n between terminal segments. Continuation segments flow directly
            // into the next piece, so the copied text spans shard boundaries seamlessly.
            if (i < endLine && LineHasNewline(i)) {
                result.append("\n");
            }
        }
        return result;
    }

// ===== CLIPBOARD OPERATIONS =====

    void UltraCanvasTextArea::CopySelection() {
        if (!HasSelection()) return;

        std::string selectedText = GetSelectedText();
        SetClipboardText(selectedText);
    }

    bool UltraCanvasTextArea::ShowReadOnlyContextMenu(const UCEvent& event) {
        if (!readOnlyContextMenu || !(isReadOnly || displayOnly)) return false;
        if (editingMode == TextAreaEditingMode::Hex) return false;
        auto window = GetWindow();
        if (!window) return false;

        readOnlyMenu = std::make_shared<UltraCanvasMenu>("TextAreaReadOnlyMenu", 0, 0, 180, 0);
        readOnlyMenu->SetMenuType(MenuType::PopupMenu);

        // The area owns the menu; a weak capture keeps a click on an item that
        // outlives a destroyed area harmless.
        std::weak_ptr<UltraCanvasTextArea> weakSelf =
            std::static_pointer_cast<UltraCanvasTextArea>(shared_from_this());

        MenuItemData copy = MenuItemData::ActionWithShortcut(Tr("Copy"), "Ctrl+C", [weakSelf]() {
            if (auto self = weakSelf.lock()) self->CopySelection();
        });
        copy.enabled = HasSelection();
        readOnlyMenu->AddItem(std::move(copy));
        MenuItemData all = MenuItemData::ActionWithShortcut(Tr("Select All"), "Ctrl+A", [weakSelf]() {
            if (auto self = weakSelf.lock()) self->SelectAll();
        });
        all.enabled = !textContent.empty();
        readOnlyMenu->AddItem(std::move(all));

        readOnlyMenu->OpenMenu(event.pointerWindow, *window, PopupElementSettings());
        return true;
    }

    bool UltraCanvasTextArea::ShowEditContextMenu(const UCEvent& event) {
        if (!editContextMenu || isReadOnly || displayOnly) return false;
        return ShowEditMenu(*this, event, editMenu);   // nothing to offer in hex mode
    }

    void UltraCanvasTextArea::CutSelection() {
        if (!HasSelection() || isReadOnly) return;

        EditStep step(*this, TextEditKind::Cut, GetSelectedText());
        CopySelection();
        DeleteSelection();
    }

    void UltraCanvasTextArea::PasteClipboard() {
        if (isReadOnly) return;

        std::string clipboardText;
        auto result = GetClipboardText(clipboardText);
        if (result && !clipboardText.empty()) {
            EditStep step(*this, TextEditKind::Paste, clipboardText);
            InsertText(clipboardText);
        }
    }

// ===== LINE OPERATIONS =====

    int UltraCanvasTextArea::GetCurrentLine() const {
        return cursorPosition.lineIndex;
    }

    int UltraCanvasTextArea::GetCurrentColumn() const {
        return cursorPosition.columnIndex;
    }

    int UltraCanvasTextArea::GetLineCount() const {
        return static_cast<int>(lines.size());
    }

    std::string UltraCanvasTextArea::GetLine(int lineIndex) const {
        // Callers shouldn't see the internal \n marker.
        return GetLineContent(lineIndex);
    }

    void UltraCanvasTextArea::SetLine(int lineIndex, const std::string& text) {
        if (lineIndex >= 0 && lineIndex < static_cast<int>(lines.size())) {
            bool wasTerminal = LineHasNewline(lineIndex);
            lines[lineIndex] = text;
            // Preserve this segment's terminal/continuation status.
            if (wasTerminal) lines[lineIndex].append("\n");
            InvalidateLineLayout(lineIndex);
            ReshardSegment(lineIndex);
            RebuildText();
        }
    }

    void UltraCanvasTextArea::GoToLine(int lineNumber) {
        int lineIndex = std::max(0, std::min(lineNumber, static_cast<int>(lines.size()) - 1));
        SetCursorPosition({lineIndex, 0});
    }

// ===== RENDERING METHODS =====
    void UltraCanvasTextArea::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        // to make line layouts need to know visibleArea.width so precalculate it here
        if (isNeedRecalculateVisibleArea && wordWrap) {
            ctx->PushState();
            if (editingMode == TextAreaEditingMode::Hex) {
                CalculateHexLayout();
            } else {
                CalculateVisibleArea();
            }
            ctx->PopState();
        }

        UpdateLineLayouts(ctx);

        if (isNeedRecalculateVisibleArea) {
            if (editingMode == TextAreaEditingMode::Hex) {
                ctx->PushState();
                CalculateHexLayout();
                ctx->PopState();
            } else {
                FitLinesToVisibleArea(ctx);
            }
            isNeedRecalculateVisibleArea = false;
        }

        // A relayout (smaller font, wider wrap) can shrink the content below
        // the current scroll position: bring the line that was at the top
        // back to the top, then keep the view inside the content, or nothing
        // is drawn and the scrollbar thumb leaves its track.
        if (editingMode != TextAreaEditingMode::Hex) {
            if (scrollAnchorLine >= 0) {
                if (auto anchor = GetActualLineLayout(scrollAnchorLine)) {
                    scrollAnimV.Cancel();
                    verticalScrollOffset = anchor->bounds.y + scrollAnchorFraction * anchor->bounds.height;
                }
                scrollAnchorLine = -1;
            }
            const float maxV = MaxVerticalScroll();
            if (verticalScrollOffset > maxV) verticalScrollOffset = maxV;
            if (verticalScrollOffset < 0.0f) verticalScrollOffset = 0.0f;
        }

        if (isCursorMoved) {
            EnsureCursorVisible();
            isCursorMoved = false;
        }

        UltraCanvasUIElement::Render(ctx, dirtyRect);

        DrawCurrentLineBackground(ctx);
        // Subclass overlays (e.g. execution-line highlight) paint behind the text.
        DrawLineOverlays(ctx);

        if (editingMode == TextAreaEditingMode::Hex) {
            DrawHexView(ctx);
        } else {
            if (style.showLineNumbers) {
                DrawGutter(ctx);
            }

            // New render path: iterate the per-line layout cache and dispatch each visible line
            // through RenderLineLayout. Selection backgrounds and syntax colors are already
            // baked in as ITextLayout attributes (Step 4 / 4b / 6).
            ctx->PushState();
            ctx->ClipRect(visibleTextArea);
            int viewportTop    = verticalScrollOffset;
            int viewportBottom = viewportTop + visibleTextArea.height;
            LineLayoutBase* ll;
            for (int i = 0; i < (int)lineLayouts.size(); i++) {
                ll = GetActualLineLayout(i);
                if (!ll) continue;
                int lineTop    = ll->bounds.y;
                int lineBottom = lineTop + ll->bounds.height;
                // A line that ends at the viewport's top has no visible pixel.
                if (lineBottom <= viewportTop) continue;
                if (lineTop    >= viewportBottom) break;

                RenderLineLayout(ctx, ll);
                DrawBlockSelection(ctx, ll, i);
                if (showHiddenCharacters) DrawHiddenCharacters(ctx, ll, i);
            }
            // Inside the text clip so marks never bleed over the gutter or the
            // scrollbars, and after the glyphs so they sit on top of them.
            DrawSpellErrorMarks(ctx);
            DrawMarkerUnderlines(ctx);
            ctx->PopState();

            // Grey hint drawn over the (empty) text area, whether focused or not,
            // so an empty composer still prompts the user. Mirrors the TextInput
            // placeholder using the same render-context text API.
            if (!placeholderText.empty() && GetText().empty() && preeditText.empty()) {
                ctx->PushState();
                ctx->ClipRect(visibleTextArea);
                ctx->SetFontStyle(style.fontStyle);
                ctx->SetTextPaint(style.placeholderColor);
                ctx->SetTextVerticalAlignment(VerticalAlignment::Top);
                ctx->DrawTextInRect(placeholderText,
                    Rect2Dd(visibleTextArea.x, visibleTextArea.y,
                            visibleTextArea.width, visibleTextArea.height));
                ctx->PopState();
            }

            if (IsFocused() && caretVisible) {
                UpdateCaret(ctx);
            } else {
                UltraCanvasCaret::GetInstance().Hide(this);
            }
        }

        DrawScrollbars(ctx);

        // However many edits and steps since the last frame, a screen reader
        // hears once of the text, and of where the caret is now - with the
        // layouts it reads a Markdown area's text from built for this frame.
        AnnounceAccessibility();
    }

    // DrawPlainText / DrawHighlightedText removed in Step 8 — rendering goes through
    // RenderLineLayout driven from Render().

    int UltraCanvasTextArea::GetGutterWidth(IRenderContext* ctx) {
        return CalculateLineNumbersWidth(ctx);
    }

    bool UltraCanvasTextArea::GetLogicalLineContentRect(int logicalLine, Rect2Dd& out) {
        if (logicalLine <= 0) return false;
        auto bounds = GetLocalBounds();
        float gutterW = style.showLineNumbers ? computedLineNumbersWidth : 0;
        int viewportTop    = verticalScrollOffset;
        int viewportBottom = viewportTop + visibleTextArea.height;
        for (int i = 0; i < (int)lineLayouts.size(); i++) {
            auto* ll = GetActualLineLayout(i);
            if (!ll || !ll->layout) continue;
            if (ll->logicalLineNumber != logicalLine) continue;
            int lineTop = ll->bounds.y;
            if (lineTop + ll->bounds.height < viewportTop) return false;
            if (lineTop > viewportBottom) return false;
            float y = visibleTextArea.y + lineTop - verticalScrollOffset;
            out = Rect2Dd(bounds.x + gutterW, y, bounds.width - gutterW, ll->bounds.height);
            return true;
        }
        return false;
    }

    void UltraCanvasTextArea::DrawGutter(IRenderContext* context) {
        auto bounds = GetLocalBounds();
        float gutterW = computedLineNumbersWidth;

        // Element-local coordinates (ctx is translated to our origin): the gutter occupies
        // [0 .. gutterW] on the left, matching visibleTextArea which starts just past it.
        context->SetFillPaint(style.lineNumbersBackgroundColor);
        context->FillRectangle(Rect2Dd(bounds.x, bounds.y, gutterW, bounds.height));

        context->SetStrokePaint(style.borderColor);
        context->SetStrokeWidth(1);
        context->DrawLine({bounds.x + gutterW, bounds.y},
                          {bounds.x + gutterW, bounds.y + bounds.height});

        context->SetFontFace(style.fontStyle.fontFamily, style.fontStyle.fontWeight, style.fontStyle.fontSlant);
        context->SetFontSize(style.fontStyle.fontSize);
        context->SetTextAlignment(TextAlignment::Right);

        Rect2Dd gutterClip{bounds.x, visibleTextArea.y, gutterW, visibleTextArea.height};
        context->PushState();
        context->ClipRect(gutterClip);

        // Iterate the per-line layout cache; draw the number for each logical line at the Y of
        // its layout's bounds. Numbers are right-aligned, so a subclass that widens the gutter
        // (GetGutterWidth) keeps a free column on the left for its own decorations.
        int viewportTop    = verticalScrollOffset;
        int viewportBottom = viewportTop + visibleTextArea.height;
        for (int i = 0; i < (int)lineLayouts.size(); i++) {
            const auto& ll = GetActualLineLayout(i);
            if (!ll || !ll->layout) continue;
            int lineTop    = ll->bounds.y;
            int lineBottom = lineTop + ll->bounds.height;
            if (lineBottom < viewportTop) continue;
            if (lineTop    > viewportBottom) break;
            int numY = visibleTextArea.y + lineTop - verticalScrollOffset;
            if (IsFocused() && i == cursorPosition.lineIndex) {
                Rect2Di cursorRect = LineColumnToCursorPos(cursorPosition);
                context->SetFillPaint(Color(255, 128, 128, 255));
                context->FillRectangle(Rect2Dd(bounds.x+1, cursorRect.y, gutterW, cursorRect.height));
                context->SetTextPaint(style.fontColor);
                context->SetFontWeight(FontWeight::Normal);
            } else {
                context->SetTextPaint(style.lineNumbersColor);
                context->SetFontWeight(FontWeight::Normal);
            }
            DrawMarkerBar(context, i, Rect2Dd(bounds.x, numY, gutterW, ll->bounds.height));
            if (ll->logicalLineNumber) {
                context->DrawTextInRect(std::to_string(ll->logicalLineNumber),
                                        Rect2Dd(bounds.x, numY, gutterW - 4, ll->bounds.height));
                // Subclass hook: draw breakpoint / execution markers in this line's
                // gutter rect (left of the right-aligned number).
                DrawGutterDecorations(context, ll->logicalLineNumber,
                                      Rect2Dd(bounds.x, numY, gutterW, ll->bounds.height));
            }
        }
        context->PopState();
    }

    // DrawSelection removed in Step 8 — selection is now rendered as a Pango background-color
    // attribute inside each line's ITextLayout (applied in ApplyLineSelectionBackground).

    void UltraCanvasTextArea::DrawCurrentLineBackground(IRenderContext* context) {
        auto bounds = GetContentRect();

        const LineLayoutBase* caretLine = currentLine.get();
        if (!caretLine && ShowsCaretLineRendered()) caretLine = lineLayouts[cursorPosition.lineIndex].get();
        if (highlightCurrentLine && caretLine) {
            float highlightX = style.showLineNumbers ? computedLineNumbersWidth : 0;
            float highlightW = bounds.width - (style.showLineNumbers ? computedLineNumbersWidth : 0);
            float highlightY = visibleTextArea.y + caretLine->bounds.y - verticalScrollOffset;
            context->PushState();
            context->ClipRect(visibleTextArea);
            context->SetFillPaint(style.currentLineHighlightColor);
            context->FillRectangle(Rect2Dd(highlightX, highlightY, highlightW, caretLine->bounds.height));
            context->PopState();
        }
    }

    void UltraCanvasTextArea::UpdateCaret(IRenderContext* context) {
        auto& caret = UltraCanvasCaret::GetInstance();

        Rect2Di cursorRect = LineColumnToCursorPos(cursorPosition);
        if (!cursorRect.IsValid()) { caret.Hide(this); return; }

        // Clip to visible text area.
        if (cursorRect.y + cursorRect.height < visibleTextArea.y ||
            cursorRect.y > visibleTextArea.y + visibleTextArea.height ||
            cursorRect.x > visibleTextArea.x + visibleTextArea.width ||
            cursorRect.x < visibleTextArea.x) {
            caret.Hide(this);
            return;
        }

        int caretHeight = cursorRect.height > 0 ? cursorRect.height
                                                : (computedLineHeight > 0 ? computedLineHeight : 16);

        // Report the cursor rect (window coordinates) to the shared caret,
        // which owns blinking and painting from here on. The 2px width matches
        // the stroke the widget used to draw.
        Point2Df winPos = GetPositionInWindow();
        Rect2Di rectInWindow(static_cast<int>(winPos.x) + cursorRect.x - 1,
                             static_cast<int>(winPos.y) + cursorRect.y,
                             2, caretHeight);
        caret.Show(this, rectInWindow, style.cursorColor);
    }

    void UltraCanvasTextArea::FillScrollbarRect(IRenderContext* context, const Rect2Dd& r) {
        // The radius never exceeds half the short side, so a short thumb stays a pill.
        const double radius = std::min<double>(style.scrollbarCornerRadius,
                                               std::min(r.width, r.height) * 0.5);
        if (radius > 0.0) context->FillRoundedRectangle(r, radius);
        else              context->FillRectangle(r);
    }

    void UltraCanvasTextArea::DrawScrollbars(IRenderContext* context) {
        auto bounds = GetLocalBounds();
        const int sbw = ScrollbarWidth();
        const int in  = std::max(0, std::min(style.scrollbarThumbInset, (sbw - 1) / 2));

        // Element-local coordinates: scrollbars hug the element's right/bottom edge at
        // origin 0,0. (visibleTextArea already reserves the track.)
        if (IsNeedVerticalScrollbar()) {
            int scrollbarX = bounds.x + bounds.width - sbw;
            int scrollbarHeight = bounds.height - (IsNeedHorizontalScrollbar() ? sbw : 0);

            // Hex mode still uses row-index scrolling; text mode uses pixel content height
            // derived from the built line layouts.
            int thumbHeight, thumbY = bounds.y, maxThumbY;
            if (editingMode == TextAreaEditingMode::Hex) {
                int totalLines  = hexTotalRows;
                int visibleLines = hexMaxVisibleRows;
                int firstLine    = hexFirstVisibleRow;
                thumbHeight = std::max(20, (visibleLines * scrollbarHeight) / std::max(1, totalLines));
                maxThumbY = scrollbarHeight - thumbHeight;
                if (totalLines > visibleLines && maxThumbY > 0) {
                    thumbY = bounds.y + (firstLine * maxThumbY) / (totalLines - visibleLines);
                }
            } else {
                int contentHeight = GetContentHeight();
                int viewportH = visibleTextArea.height;
                thumbHeight = std::max(20, (viewportH * scrollbarHeight) / std::max(1, contentHeight));
                maxThumbY = scrollbarHeight - thumbHeight;
                if (contentHeight > viewportH && maxThumbY > 0) {
                    thumbY = bounds.y + (verticalScrollOffset * maxThumbY) / (contentHeight - viewportH);
                }
            }

            context->SetFillPaint(style.scrollbarTrackColor);
            FillScrollbarRect(context, Rect2Dd(scrollbarX, bounds.y, sbw, scrollbarHeight));

            verticalScrollThumb = {scrollbarX, thumbY, sbw, thumbHeight};

            context->SetFillPaint(style.scrollbarColor);
            FillScrollbarRect(context, Rect2Dd(scrollbarX + in, thumbY + in, sbw - 2 * in, thumbHeight - 2 * in));

            DrawScrollbarSearchMarks(context, scrollbarX, bounds.y, sbw, scrollbarHeight);
        }

        if (IsNeedHorizontalScrollbar()) {
            float scrollbarY = static_cast<float>(bounds.y + bounds.height - sbw);
            float scrollbarWidth = static_cast<float>(bounds.width - (IsNeedVerticalScrollbar() ? sbw : 0));

            float thumbWidthRatio = static_cast<float>(visibleTextArea.width) / static_cast<float>(maxLineWidth);
            float thumbWidth = std::max(20.0f, scrollbarWidth * thumbWidthRatio);

            float maxThumbX = scrollbarWidth - thumbWidth;
            float thumbX = static_cast<float>(bounds.x);

            if (maxLineWidth > visibleTextArea.width && maxThumbX > 0) {
                float scrollRatio = static_cast<float>(horizontalScrollOffset) /
                                    static_cast<float>(maxLineWidth - visibleTextArea.width);
                thumbX = static_cast<float>(bounds.x) + scrollRatio * maxThumbX;
            }

            context->SetFillPaint(style.scrollbarTrackColor);
            FillScrollbarRect(context, Rect2Dd(static_cast<float>(bounds.x), scrollbarY, scrollbarWidth, sbw));

            horizontalScrollThumb = {static_cast<int>(thumbX), static_cast<int>(scrollbarY), static_cast<int>(thumbWidth), sbw};

            context->SetFillPaint(style.scrollbarColor);
            FillScrollbarRect(context, Rect2Dd(thumbX + in, scrollbarY + in, thumbWidth - 2 * in, sbw - 2 * in));
        }
    }

    void UltraCanvasTextArea::DrawScrollbarSearchMarks(IRenderContext* context, int trackX, int trackY,
                                                       int trackWidth, int trackHeight) {
        if (searchHighlights.empty() || trackHeight <= 0) return;
        const bool hex = editingMode == TextAreaEditingMode::Hex;
        const int markHeight = 2;
        const int inset = std::max(1, trackWidth / 4);
        const double contentHeight = hex ? std::max(1, hexTotalRows)
                                         : std::max(1.0f, GetContentHeight());

        // Where a document position sits along the track: hex by row, text by
        // the top of its line, so wrapped lines take the room they take on screen.
        auto trackOffset = [&](int lineOrRow) -> int {
            double top;
            if (hex) {
                top = lineOrRow;
            } else if (lineOrRow >= 0 && lineOrRow < static_cast<int>(lineLayouts.size()) &&
                       lineLayouts[lineOrRow]) {
                top = lineLayouts[lineOrRow]->bounds.y;
            } else {
                top = lineOrRow * std::max(1.0f, computedLineHeight);
            }
            return trackY + static_cast<int>(top / contentHeight * (trackHeight - markHeight));
        };
        auto drawMark = [&](int y) {
            context->FillRectangle(Rect2Dd(trackX + inset, y, trackWidth - 2 * inset, markHeight));
        };

        // Matches come in document order, so a tick on the same pixel row as
        // the last one adds nothing and is skipped.
        context->SetFillPaint(style.searchHighlightColor.WithAlpha(255));
        int lastY = -1;
        if (hex) {
            const int bytesPerRow = std::max(1, hexBytesPerRow);
            for (const auto& [matchStart, matchEnd] : searchHighlights) {
                int y = trackOffset(matchStart / bytesPerRow);
                if (y != lastY) drawMark(y);
                lastY = y;
            }
        } else {
            for (const auto& seg : searchHighlightSegments) {
                int y = trackOffset(seg.lineIndex);
                if (y != lastY) drawMark(y);
                lastY = y;
            }
        }

        // The current match (the selection) in the selection colour, on top.
        int currentLineOrRow = -1;
        if (hex) {
            if (hexSelectionStart >= 0 && hexSelectionEnd > hexSelectionStart) {
                currentLineOrRow = hexSelectionStart / std::max(1, hexBytesPerRow);
            }
        } else if (HasSelection()) {
            currentLineOrRow = std::min(selectionStart.lineIndex, selectionEnd.lineIndex);
        }
        if (currentLineOrRow >= 0) {
            context->SetFillPaint(style.selectionColor.WithAlpha(255));
            drawMark(trackOffset(currentLineOrRow));
        }
    }

// ===== EVENT HANDLING =====

    void UltraCanvasTextArea::SetCaretVisible(bool visible) {
        if (caretVisible == visible) return;
        caretVisible = visible;
        // Toggling off should drop the caret right away rather than waiting for
        // the next focus change; the render path keeps it hidden thereafter.
        if (!visible) UltraCanvasCaret::GetInstance().Hide(this);
        RequestRedraw();
    }

    void UltraCanvasTextArea::SetDisplayOnly(bool displayOnlyMode) {
        if (displayOnly == displayOnlyMode) return;
        displayOnly = displayOnlyMode;
        if (displayOnly) {
            SetReadOnly(true);
            // Drop the focus (and with it the caret) the moment the area turns
            // into a viewer; AcceptsFocus() now refuses to take it back.
            SetFocus(false);
            UltraCanvasCaret::GetInstance().Hide(this);
            ClearSelection();
        }
        RequestRedraw();
    }

    bool UltraCanvasTextArea::OnEvent(const UCEvent& event) {
        // FocusLost always gets through, so a hidden or disabled area releases
        // the shared caret (see UltraCanvasTextInput::OnEvent).
        if ((IsDisabled() || !IsVisible()) && event.type != UCEventType::FocusLost) return false;

        // A display-only area never consumes keys: it cannot hold the focus, and
        // returning false leaves them to the hosting widget.
        if (displayOnly && event.IsKeyboardEvent()) return false;

        // Typed (committed) text ends any composition: it is what the input
        // method composed, and is inserted as typing.
        if (event.type == UCEventType::KeyDown && !preeditText.empty() && !event.text.empty())
            ClearComposition();

        // An open completion list takes its keys first, then the host sees
        // the key (onBeforeKeyDown in the header).
        if (HandleAutoCompleteKey(event)) return true;
        if (event.type == UCEventType::KeyDown && onBeforeKeyDown && onBeforeKeyDown(event))
            return true;

        // Hex mode delegates to its own handlers
        if (editingMode == TextAreaEditingMode::Hex) {
            switch (event.type) {
                case UCEventType::MouseDown:
                    return HandleHexMouseDown(event);
                case UCEventType::MouseUp:
                    if (isDraggingVerticalThumb) {
                        isDraggingVerticalThumb = false;
                        return true;
                    }
                    if (hexIsSelectingWithMouse) {
                        hexIsSelectingWithMouse = false;
                        hexSelectionAnchor = -1;
                        RequestRedraw();
                    }
                    return true;
                case UCEventType::MouseMove:
                    return HandleHexMouseMove(event);
                case UCEventType::KeyDown:
                    return HandleHexKeyDown(event);
                case UCEventType::MouseWheel:
                    return HandleMouseWheel(event);
                case UCEventType::FocusGained:
                    // The render pass claims the shared caret with the current rect
                    RequestRedraw();
                    if (onFocusGained) onFocusGained();
                    return true;
                case UCEventType::FocusLost:
                    UltraCanvasCaret::GetInstance().Hide(this);
                    ClearComposition();
                    RequestRedraw();
                    if (onFocusLost) onFocusLost();
                    return true;
                default:
                    return false;
            }
        }

        switch (event.type) {
            case UCEventType::MouseDown:
                return HandleMouseDown(event);
            case UCEventType::MouseUp:
                return HandleMouseUp(event);
            case UCEventType::MouseMove:
                return HandleMouseMove(event);
            case UCEventType::MouseLeave:
                if (hiddenCharacterTooltipShown) {
                    UltraCanvasTooltipManager::HideTooltip();
                    hiddenCharacterTooltipShown = false;
                }
                if (markerTooltipShown) {
                    UltraCanvasTooltipManager::HideTooltip();
                    markerTooltipShown = false;
                }
                return false;
            case UCEventType::MouseDoubleClick:
                return HandleMouseDoubleClick(event);
            case UCEventType::KeyDown:
                return HandleKeyDown(event);
            case UCEventType::MouseWheel:
                return HandleMouseWheel(event);
            case UCEventType::TextComposition:
                return HandleComposition(event);
            case UCEventType::FocusGained:
                // The render pass claims the shared caret with the current rect
                RequestRedraw();
                if (onFocusGained) onFocusGained();
                return true;
            case UCEventType::FocusLost:
                UltraCanvasCaret::GetInstance().Hide(this);
                // A composition belongs to the focused area; leaving drops it
                // (the input method commits or abandons it on its own side).
                ClearComposition();
                // Return the in-edit line to its formatted MD layout while the widget is idle
                // (or discard the stash if the line was modified). On focus regain, the swap
                // re-runs via ReconcileLayoutState.
                currentLine.reset();
                currentLineIndex = -1;
                rawBlockLines.clear();
                rawBlockStart = -1;
                RequestRedraw();
                if (onFocusLost) onFocusLost();
                return true;
            default:
                return false;
        }
    }

    bool UltraCanvasTextArea::HandleComposition(const UCEvent& event) {
        if (!DrawsTextComposition()) return false;

        // The composition goes into the caret's line, so a line break (or any
        // other control character) in it shows as a space - byte for byte, so
        // the caret offset still fits.
        std::string composing = utf8_make_valid(event.text);
        for (char& c : composing) {
            const unsigned char uc = static_cast<unsigned char>(c);
            if (uc < 32 || uc == 127) c = ' ';
        }

        // Composing over a selection replaces it, as typing would. That is a
        // real edit (an undo step, a change report); the composition is not.
        const bool starting = preeditText.empty() && !composing.empty();
        if (starting && HasSelection()) {
            DeleteSelection();
        }

        preeditText = composing;
        const size_t cursor = event.compositionCursor < 0
                ? preeditText.size()
                : std::min(static_cast<size_t>(event.compositionCursor), preeditText.size());
        preeditCursor = static_cast<int>(utf8_align_boundary(preeditText, cursor));
        if (preeditText.empty()) compositionColumn = -1;

        UltraCanvasCaret::GetInstance().ResetBlink(this);
        isCursorMoved = true;   // the view follows the caret inside it
        RequestRedraw();
        return true;
    }

    void UltraCanvasTextArea::ClearComposition() {
        if (preeditText.empty()) return;
        preeditText.clear();
        preeditCursor = 0;
        compositionColumn = -1;
        isCursorMoved = true;
        RequestRedraw();
    }

    bool UltraCanvasTextArea::HandleMouseDown(const UCEvent& event) {
        if (!Contains(event.pointer)) return false;

        // Scrollbar thumb dragging takes priority
        // dragStartOffset is the pixel offset between the pointer and the thumb origin,
        // stored as (global pointer) - (local thumb coordinate) so the drag math in
        // HandleMouseMove (which mixes global pointer and local bounds) stays consistent.
        if (IsNeedVerticalScrollbar() && verticalScrollThumb.Contains(event.pointer)) {
            isDraggingVerticalThumb = true;
            // local_thumb_y = pointerGlobal.y - GetYInWindow() - (pointer.y - verticalScrollThumb.y)
            // We want newThumbY = pointerGlobal.y - dragStartOffset.y - GetYInWindow().
            // Solve: dragStartOffset.y = pointerGlobal.y - GetYInWindow() - verticalScrollThumb.y
            dragStartOffset.y = event.pointerGlobal.y - GetYInWindow() - verticalScrollThumb.y;
            UltraCanvasApplication::GetInstance()->CaptureMouse(this);
            return true;
        }

        if (IsNeedHorizontalScrollbar() && horizontalScrollThumb.Contains(event.pointer)) {
            isDraggingHorizontalThumb = true;
            dragStartOffset.x = event.pointerGlobal.x - GetXInWindow() - horizontalScrollThumb.x;
            UltraCanvasApplication::GetInstance()->CaptureMouse(this);
            return true;
        }

        // --- Gutter click: dispatch to the subclass (e.g. toggle a breakpoint) ---
        if (style.showLineNumbers && editingMode != TextAreaEditingMode::Hex) {
            auto lb = GetLocalBounds();
            if (event.pointer.x >= lb.x && event.pointer.x < lb.x + computedLineNumbersWidth) {
                int clickedLogicalLine = -1;
                for (int i = 0; i < (int)lineLayouts.size(); i++) {
                    auto* ll = GetActualLineLayout(i);
                    if (!ll || !ll->layout) continue;
                    float top = visibleTextArea.y + ll->bounds.y - verticalScrollOffset;
                    float bot = top + ll->bounds.height;
                    if (event.pointer.y >= top && event.pointer.y < bot) {
                        clickedLogicalLine = ll->logicalLineNumber;
                        break;
                    }
                }
                if (clickedLogicalLine > 0 && OnGutterClicked(clickedLogicalLine)) {
                    return true;
                }
            }
        }


        // --- Right-click: context menu ---
        // After the scrollbar and gutter checks: a click on either still
        // hit-tests to a text position, so testing earlier could open a menu
        // from the scrollbar. Falls through when neither the host nor the spell
        // checker wants the click, so ordinary right-click behaviour is
        // unchanged.
        if (event.button == UCMouseButton::Right) {
            // Hex view has its own selection and hit test, so the caret is left
            // to it; the menu still opens.
            const bool textMode = (editingMode != TextAreaEditingMode::Hex);

            // Hit test and build the menu before the caret moves. Moving it
            // makes this the caret line, and until the next render
            // GetActualLineLayout still hands back the previous caret line's
            // layout - so a hit test run after the move resolves against the
            // wrong line and lands at column 0.
            //
            // A click inside the selection keeps it, so Cut and Copy still act
            // on what is highlighted; a click outside drops it, so the menu is
            // built with the selection state its actions will actually see.
            LineColumnIndex hit = LineColumnIndex::INVALID;
            bool keepSelection = true;
            if (textMode) {
                hit = PosToLineColumn(event.pointer);
                keepSelection = IsPositionInsideSelection(event.pointer);
                if (!keepSelection) {
                    ClearSelection();
                }
            }
            if (!IsFocused()) {
                SetFocus(true);
            }

            const bool handled = (onContextMenu && onContextMenu(event)) ||
                                 ShowSpellSuggestionMenu(event) ||
                                 ShowReadOnlyContextMenu(event) ||
                                 ShowEditContextMenu(event);
            if (handled) {
                fingerOnSelection = false;   // the release that ends the press is no tap
                // Safe now that the menu is built: an action that works at the
                // caret - Paste above all - acts where the user clicked.
                if (textMode && !keepSelection && hit.IsValid()) {
                    SetCursorPosition(hit);
                }
                return true;
            }
            // Neither wanted the click: fall through to ordinary handling,
            // which does its own hit test against an unmoved caret.
        }

        // --- A task's checkbox and a Markdown link/image: intercept before cursor move ---
        if (PressCheckbox(event)) return true;
        if (editingMode == TextAreaEditingMode::MarkdownHybrid && HandleMarkdownClick(event.pointer.x, event.pointer.y)) {
            return true;
        }

        if (!IsFocused()) {
            SetFocus(true);
        }

        // --- Click counting for single / double / triple click ---
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastClickTime).count();
        int dx = std::abs(event.pointer.x - lastClickX);
        int dy = std::abs(event.pointer.y - lastClickY);

        if (elapsed <= MultiClickTimeThresholdMs &&
            dx <= MultiClickDistanceThreshold &&
            dy <= MultiClickDistanceThreshold) {
            clickCount++;
        } else {
            clickCount = 1;
        }

        lastClickTime = now;
        lastClickX = event.pointer.x;
        lastClickY = event.pointer.y;

        // --- Compute clicked text position ---
        LineColumnIndex clicked = PosToLineColumn({event.pointer.x, event.pointer.y});
        int clickedLine = std::max(0, clicked.lineIndex);
        int clickedCol  = std::max(0, clicked.columnIndex);

        // --- Act on click count ---
        if (clickCount >= 3) {
            // Triple click: select entire line
            clickCount = 3; // Cap to prevent quad-click escalation
            HandleMouseTripleClick(event);
            return true;
        }

        if (clickCount == 2) {
            // cursorPosition = {clickedLine, clickedCol};
            // currentLineIndex = clickedLine;
            // SelectWord();
            // selectionAnchor = selectionStart;
            // isSelectingText = true;
            // UltraCanvasApplication::GetInstance()->CaptureMouse(this);
            return true;
        }

        // --- Single click ---
        // A finger on the selection leaves it be for now (fingerOnSelection).
        fingerPress = event.fromTouch;
        fingerPressAt = event.pointerWindow;
        fingerOnSelection = event.fromTouch && !event.shift && IsPositionInsideSelection(event.pointer);
        if (fingerOnSelection) {
            selectionAnchor = {clickedLine, clickedCol};
            isSelectingText = true;
            UltraCanvasApplication::GetInstance()->CaptureMouse(this);
            return true;
        }
        SetCursorPosition({clickedLine, clickedCol});

        if (event.shift && selectionStart.lineIndex >= 0) {
            selectionEnd = cursorPosition;
        } else {
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
            selectionAnchor = cursorPosition;
        }

        if (onCursorPositionChanged) {
            onCursorPositionChanged(cursorPosition);
        }

        // Begin text drag selection tracking
        isSelectingText = true;
        UltraCanvasApplication::GetInstance()->CaptureMouse(this);

        RequestRedraw();
        return true;
    }

    bool UltraCanvasTextArea::HandleMouseDoubleClick(const UCEvent& event) {
        if (!Contains(event.pointer)) return false;

        // The second press of two quick ones on a checkbox: one more tick.
        if (PressCheckbox(event)) return true;

        LineColumnIndex clicked = PosToLineColumn({event.pointer.x, event.pointer.y});
        if (clicked.lineIndex < 0) return true;
        SetCursorPosition(clicked);

        SelectWord();
        selectionAnchor = selectionStart;
        //isSelectingText = true;
        clickCount = 2;
        //UltraCanvasApplication::GetInstance()->CaptureMouse(this);
        if (onCursorPositionChanged) {
            onCursorPositionChanged(cursorPosition);
        }
        return true;
    }

    bool UltraCanvasTextArea::HandleMouseTripleClick(const UCEvent& event) {
        if (!Contains(event.pointer)) return false;

        LineColumnIndex clicked = PosToLineColumn({event.pointer.x, event.pointer.y});
        if (clicked.lineIndex < 0) return true;
        SelectLine(clicked.lineIndex);
        selectionAnchor = selectionStart;
        //isSelectingText = true;
        //UltraCanvasApplication::GetInstance()->CaptureMouse(this);
        return true;
    }

    bool UltraCanvasTextArea::HandleMouseMove(const UCEvent& event) {
        // Scrollbar thumb dragging (pixel-based). The view follows the grabbed
        // thumb exactly, so a glide in flight is dropped rather than fought.
        if (isDraggingVerticalThumb || isDraggingHorizontalThumb) {
            scrollAnimV.Cancel();
            scrollAnimH.Cancel();
        }
        if (isDraggingVerticalThumb) {
            auto bounds = GetLocalBounds();
            float scrollbarHeight = bounds.height - (IsNeedHorizontalScrollbar() ? ScrollbarWidth() : 0);
            float thumbHeight = verticalScrollThumb.height;
            float maxThumbY = scrollbarHeight - thumbHeight;

            float contentHeight = GetContentHeight();
            float viewportH = visibleTextArea.height;

            // Result is in element-local space; dragStartOffset was computed accordingly.
            float newThumbY = event.pointerGlobal.y - dragStartOffset.y - GetYInWindow();
            newThumbY = std::max(0.0f, std::min(newThumbY, maxThumbY));

            if (maxThumbY > 0 && contentHeight > viewportH) {
                verticalScrollOffset =
                    (newThumbY * (contentHeight - viewportH)) / maxThumbY;
                verticalScrollOffset = std::max(0.0f, std::min(verticalScrollOffset, contentHeight - viewportH));
            }

            RequestRedraw();
            return true;
        }

        if (isDraggingHorizontalThumb) {
            auto bounds = GetLocalBounds();
            float scrollbarWidth = bounds.width - (IsNeedVerticalScrollbar() ? ScrollbarWidth() : 0);
            float thumbWidth = horizontalScrollThumb.width;
            float maxThumbX = scrollbarWidth - thumbWidth;

            float newThumbX = static_cast<float>(event.pointerGlobal.x - dragStartOffset.x - GetXInWindow());
            newThumbX = std::max(0.0f, std::min(newThumbX, maxThumbX));

            if (maxThumbX > 0 && maxLineWidth > visibleTextArea.width) {
                horizontalScrollOffset = (newThumbX / maxThumbX) *
                                                          static_cast<float>(maxLineWidth - visibleTextArea.width);
                horizontalScrollOffset = std::max(0.0f, std::min(horizontalScrollOffset, static_cast<float>(maxLineWidth - visibleTextArea.width)));
            }

            RequestRedraw();
            return true;
        }

        // --- Hidden characters: the code of the one under the pointer ---
        const bool overHiddenCharacter = !isSelectingText && UpdateHiddenCharacterTooltip(event);
        // --- Markers: what is wrong with the line under the pointer ---
        if (!overHiddenCharacter && !isSelectingText) UpdateMarkerTooltip(event);

        // --- Scrollbar hover cursor --- (element-local coordinates)
        if (!isSelectingText) {
            auto bounds = GetLocalBounds();
            if (IsNeedVerticalScrollbar() &&
                event.pointer.x >= bounds.width - ScrollbarWidth() && event.pointer.x <= bounds.width &&
                event.pointer.y >= 0 && event.pointer.y <= bounds.height) {
                SetMouseCursor(UCMouseCursor::SizeNS);
                return true;
            }
            if (IsNeedHorizontalScrollbar() &&
                event.pointer.y >= bounds.height - ScrollbarWidth() && event.pointer.y <= bounds.height &&
                event.pointer.x >= 0 && event.pointer.x <= bounds.width) {
                SetMouseCursor(UCMouseCursor::SizeWE);
                return true;
            }
            SetMouseCursor(UCMouseCursor::Text);
        }

        // --- Markdown hover: update cursor for links/images ---
        if (editingMode == TextAreaEditingMode::MarkdownHybrid && !isSelectingText && !overHiddenCharacter) {
            if (!HandleMarkdownHover(event)) {
                SetMouseCursor(UCMouseCursor::Text);
            }
        }

        // A press on a checkbox dragged off it selects text from there.
        if (pressedCheckboxLine >= 0) {
            if (FindCheckboxAt(event.pointer, event.fromTouch) == pressedCheckboxLine) return true;
            pressedCheckboxLine = -1;
            selectionAnchor = PosToLineColumn(checkboxPressAt);
            isSelectingText = true;
        }

        // --- Text drag selection ---
        if (isSelectingText && selectionAnchor.lineIndex >= 0) {
            if (fingerPress) {
                const int dx = event.pointerWindow.x - fingerPressAt.x;
                const int dy = event.pointerWindow.y - fingerPressAt.y;
                constexpr int slop = UltraCanvasApplicationBase::TouchDragSlop;
                if (dx * dx + dy * dy < slop * slop) return true;
                fingerPress = fingerOnSelection = false;
            }
            LineColumnIndex drag = PosToLineColumn({event.pointer.x, event.pointer.y});
            if (drag.lineIndex < 0) return true;

            selectionStart = selectionAnchor;
            selectionEnd   = drag;
            SetCursorPosition(selectionEnd);

            if (event.pointer.y < visibleTextArea.y)                             ScrollUp(1);
            else if (event.pointer.y > visibleTextArea.y + visibleTextArea.height) ScrollDown(1);
            if (event.pointer.x < visibleTextArea.x)                             ScrollLeft(1);
            else if (event.pointer.x > visibleTextArea.x + visibleTextArea.width) ScrollRight(1);

            if (onSelectionChanged) {
                onSelectionChanged();
            }
            return true;
        }

        return false;
    }

    bool UltraCanvasTextArea::HandleMouseUp(const UCEvent& event) {
        bool wasHandled = false;

        // Finalize scrollbar dragging
        if (isDraggingVerticalThumb || isDraggingHorizontalThumb) {
            isDraggingVerticalThumb = false;
            isDraggingHorizontalThumb = false;
            return true;
        }

        if (pressedCheckboxLine >= 0) {
            const int line = std::exchange(pressedCheckboxLine, -1);
            if (FindCheckboxAt(event.pointer, event.fromTouch) == line) ToggleMarkdownCheckbox(line);
            return true;
        }

        // Finalize text selection dragging
        if (isSelectingText) {
            isSelectingText = false;
            // A tap on the selection puts the caret there, as elsewhere.
            if (fingerOnSelection && Contains(event.pointer)) {
                ClearSelection();
                SetCursorPosition(selectionAnchor);
                if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
            }
            fingerPress = fingerOnSelection = false;
            selectionAnchor = LineColumnIndex::INVALID;

            // If start equals end, there's no real selection — clear it
            if (selectionStart.lineIndex >= 0 &&
                selectionStart.lineIndex  == selectionEnd.lineIndex &&
                selectionStart.columnIndex == selectionEnd.columnIndex) {
                selectionStart = LineColumnIndex::INVALID;
                selectionEnd   = LineColumnIndex::INVALID;
            }

            RequestRedraw();
            wasHandled = true;
        }

        return wasHandled;
    }

    // ===== FINGER-DRAG SCROLLING =====

    bool UltraCanvasTextArea::CanScrollByTouch(int dx, int dy) const {
        if (editingMode == TextAreaEditingMode::Hex) return false;
        // The range queries keep their layout caches up to date, so they are
        // not const; asking them changes nothing the caller can see.
        auto* self = const_cast<UltraCanvasTextArea*>(this);
        if (std::abs(dy) >= std::abs(dx)) {
            if (dy < 0) return verticalScrollOffset < self->MaxVerticalScroll();
            return dy > 0 && verticalScrollOffset > 0.0f;
        }
        if (wordWrap) return false;
        if (dx < 0) return horizontalScrollOffset < MaxHorizontalScroll();
        return dx > 0 && horizontalScrollOffset > 0.0f;
    }

    bool UltraCanvasTextArea::ScrollByTouch(int dx, int dy) {
        if (editingMode == TextAreaEditingMode::Hex) return false;
        bool moved = false;
        if (dy != 0) {
            const float before = verticalScrollOffset;
            // Jump: the finger leads, no glide behind it.
            scrollAnimV.Jump(static_cast<double>(verticalScrollOffset - static_cast<float>(dy)), 0.0,
                             MaxVerticalScroll());
            moved = verticalScrollOffset != before;
        }
        if (dx != 0 && !wordWrap) {
            const float before = horizontalScrollOffset;
            scrollAnimH.Jump(static_cast<double>(horizontalScrollOffset - static_cast<float>(dx)), 0.0,
                             MaxHorizontalScroll());
            moved = moved || horizontalScrollOffset != before;
        }
        if (moved) RequestRedraw();
        return moved;
    }

    bool UltraCanvasTextArea::ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const {
        (void)dx;
        (void)dy;
        auto* self = const_cast<UltraCanvasTextArea*>(this);
        const Point2Df origin = GetPositionInWindow();
        const Point2Df local(static_cast<float>(pressInWindow.x) - origin.x,
                             static_cast<float>(pressInWindow.y) - origin.y);
        return (self->IsNeedVerticalScrollbar() && verticalScrollThumb.Contains(local)) ||
               (self->IsNeedHorizontalScrollbar() && horizontalScrollThumb.Contains(local));
    }

    bool UltraCanvasTextArea::HandleMouseWheel(const UCEvent& event) {
        if (!Contains(event.pointer)) return false;

        int scrollAmount = 1;

        if (editingMode == TextAreaEditingMode::Hex) {
            if (event.wheelDelta > 0) {
                hexFirstVisibleRow = std::max(0, hexFirstVisibleRow - scrollAmount);
            } else {
                int maxFirstRow = std::max(0, hexTotalRows - hexMaxVisibleRows);
                hexFirstVisibleRow = std::min(maxFirstRow, hexFirstVisibleRow + scrollAmount);
            }
        } else {
            if (event.wheelDelta > 0) {
                ScrollUp(3);
            } else {
                ScrollDown(3);
            }
        }

        RequestRedraw();
        return true;
    }

    bool UltraCanvasTextArea::OnWheelTravel(const UCEvent& event) {
        if (IsDisabled() || !IsVisible() || !Contains(event.pointer)) return false;
        const double travel = static_cast<double>(event.WheelTravel());
        if (editingMode == TextAreaEditingMode::Hex) {
            // Rows, one to a notch as HandleMouseWheel: a touchpad's
            // fractions add up to whole ones.
            const int rows = wheelRows.Add(travel, event.timestamp);
            if (rows != 0) {
                const int maxFirstRow = std::max(0, hexTotalRows - hexMaxVisibleRows);
                hexFirstVisibleRow = std::clamp(hexFirstVisibleRow - rows, 0, maxFirstRow);
                RequestRedraw();
            }
            return true;
        }
        // Three lines to a notch, as HandleMouseWheel; a touchpad's
        // fraction moves its share of them as it comes.
        if (scrollAnimV.MoveByTravel(-travel * 3.0, ScrollStepHeight(), 0.0, MaxVerticalScroll()))
            RequestRedraw();
        return true;
    }

    bool UltraCanvasTextArea::HandleKeyDown(const UCEvent& event) {
        bool handled = true;

        // Keep the cursor solid while the user is typing or navigating
        UltraCanvasCaret::GetInstance().ResetBlink(this);

        if (spellCheckEnabled && UltraCanvasSpellChecker::Instance().IsSuggestionShortcut(event) &&
            OpenSpellSuggestions()) return true;
        if (UltraCanvasMenu::IsContextMenuKey(event) && OpenContextMenuAtCaret()) return true;

        switch (event.virtualKey) {
            case UCKeys::Left:
                if (event.ctrl && !event.alt) {
                    MoveCursorWordLeft(event.shift);
                } else {
                    MoveCursorLeft(event.shift);
                }
                break;
            case UCKeys::Right:
                if (event.ctrl && !event.alt) {
                    MoveCursorWordRight(event.shift);
                } else {
                    MoveCursorRight(event.shift);
                }
                break;
            case UCKeys::Up:
                if (event.ctrl && !event.alt) {
                    ScrollUp(1);
                } else {
                    MoveCursorUp(event.shift);
                }
                break;
            case UCKeys::Down:
                if (event.ctrl && !event.alt) {
                    ScrollDown(1);
                } else {
                    MoveCursorDown(event.shift);
                }
                break;
            case UCKeys::Home:
                if (event.ctrl) {
                    MoveCursorToStart(event.shift);
                } else {
                    MoveCursorToLineStart(event.shift);
                }
                break;
            case UCKeys::End:
                if (event.ctrl) {
                    MoveCursorToEnd(event.shift);
                } else {
                    MoveCursorToLineEnd(event.shift);
                }
                break;
            case UCKeys::PageUp:
                MoveCursorPageUp(event.shift);
                break;
            case UCKeys::PageDown:
                MoveCursorPageDown(event.shift);
                break;
            case UCKeys::Backspace: {
                // A run of Backspace is one step, its text in front.
                EditStep step(*this, TextEditKind::Delete, {}, {}, /*join*/true, /*prepend*/true);
                if (HasSelection()) DeleteSelection();
                else DeleteCharacterBackward();
                break;
            }
            case UCKeys::Delete:
                if (!event.shift && event.ctrl && !event.alt) {
                    CutSelection();
                } else {
                    EditStep step(*this, TextEditKind::Delete, {}, {}, /*join*/true);
                    if (HasSelection()) DeleteSelection();
                    else DeleteCharacterForward();
                }
                break;
            case UCKeys::Enter: {
                // A new line joins the typing before it; Enter over a
                // selection replaces it in the same step.
                EditStep step(*this, TextEditKind::Typing, "\n", {}, /*join*/true);
                if (HasSelection()) DeleteSelection();
                if (!IsMarkdownHybridMode() || !TryContinueMarkdownList()) {
                    InsertNewLine();
                }
                // Behind the line break, in front of a list marker it added.
                size_t lineStart = 0;
                if (LineColumnToByteOffset({cursorPosition.lineIndex, 0}, lineStart)) RequestAutoCorrection(lineStart);
                break;
            }
            case UCKeys::Tab:
                if (!event.alt && !event.ctrl && !event.shift) {
                    EditStep step(*this, TextEditKind::Typing, "\t", {}, /*join*/true);
                    if (HasSelection()) DeleteSelection();
                    InsertTab();
                    RequestAutoCorrection(CaretByteOffset());
                } else {
                    handled = false;
                }
                break;
            case UCKeys::A:
                if (!event.shift && event.ctrl && !event.alt) {
                    SelectAll();
                } else {
                    handled = false;
                }
                break;
            case UCKeys::C:
                if (!event.shift && event.ctrl && !event.alt) {
                    CopySelection();
                } else {
                    handled = false;
                }
                break;
            case UCKeys::X:
                if (!event.shift && event.ctrl && !event.alt) {
                    CutSelection();
                } else {
                    handled = false;
                }
                break;
            case UCKeys::V:
                if (!event.shift && event.ctrl && !event.alt) { 
                    PasteClipboard();
                } else {
                    handled = false;
                }
                break;
            case UCKeys::Insert:
                if (event.shift && !event.ctrl && !event.alt) { 
                    PasteClipboard();
                } else if (!event.shift && event.ctrl && !event.alt) {
                    CopySelection();
                } else {
                    handled = false;
                }
                break;
            case UCKeys::Z:
                if (event.ctrl) {
                    if (event.shift) Redo();
                    else Undo();
                } else handled = false;
                break;
            case UCKeys::Y:
                if (event.ctrl) {
                    Redo();
                }
                else handled = false;
                break;
            case UCKeys::Escape:
                // Nothing in a text area to cancel, so leave the key to the
                // window: a dialog maps it to Cancel. Swallowing it here kept
                // every dialog with a notes field open on Escape while the
                // caret was in that field. Returned straight away rather than
                // falling through, so the key's "\x1b" text is never typed.
                return false;
            default:
                handled = false;
                break;
        }

        // Handle UTF-8 text input; with Super held the key is a shortcut too
        // (Super+Space: the next keyboard layout).
        if (!handled && !event.ctrl && !event.alt && !event.meta) {
            std::string insertTxt = event.text;
            if (insertTxt.empty() && event.character != 0 && std::isprint(event.character)) {
                std::string charStr(1, event.character);
                insertTxt = charStr;
            }
            if (!event.text.empty()) {
                // Typing over a selection is one step; typing goes on in the
                // step before it a word at a time.
                EditStep step(*this, TextEditKind::Typing, event.text, {}, /*join*/true);
                if (HasSelection()) {
                    DeleteSelection();
                }
                InsertText(event.text);
                RequestAutoCorrection(CaretByteOffset());
                handled = true;
            }
        }

        return handled;
    }

// ===== HELPER METHODS =====

    void UltraCanvasTextArea::EnsureCursorVisible() {
        int cursorContentTop = 0;
        int cursorContentBottom = 0;
        int cursorX = 0;

        Rect2Di cursorRect = LineColumnToCursorPos(cursorPosition);
        if (cursorRect.IsValid()) {
            // LineColumnToCursorPos returns screen coords; convert back to content coords.
            cursorContentTop = cursorRect.y - visibleTextArea.y + verticalScrollOffset;
            cursorContentBottom = cursorContentTop + cursorRect.height;
            cursorX = cursorRect.x - visibleTextArea.x + horizontalScrollOffset;
        } else {
            int li = cursorPosition.lineIndex;
            if (li >= 0 && li < static_cast<int>(lineLayouts.size()) && lineLayouts[li]) {
                cursorContentTop = lineLayouts[li]->bounds.y;
                cursorContentBottom = cursorContentTop + lineLayouts[li]->bounds.height;
            } else if (currentLine) {
                cursorContentTop = currentLine->bounds.y;
                cursorContentBottom = cursorContentTop + currentLine->bounds.height;
            } else {
                return;
            }
        }

        // Keeping the caret on screen has to hold the instant the keystroke is
        // handled — every typed character passes here — so this positions the
        // view directly and drops any glide the wheel or a page key started.
        scrollAnimV.Cancel();
        scrollAnimH.Cancel();
        if (cursorContentTop < verticalScrollOffset) {
            verticalScrollOffset = cursorContentTop;
        } else if (cursorContentBottom > verticalScrollOffset + visibleTextArea.height) {
            // Scrolling down to the caret - what every append to a console does -
            // puts a whole line at the top of the view rather than the tail of
            // one: the lowest line top at or past the minimal offset, as long as
            // the caret's line still fits. The gap this leaves at the bottom is
            // less than a line.
            const float minimal = static_cast<float>(cursorContentBottom) - visibleTextArea.height;
            // The caret's line itself is a candidate (its top is known); the
            // lines above it come from the layout cache.
            float aligned = static_cast<float>(cursorContentTop) >= minimal
                                ? static_cast<float>(cursorContentTop) : -1.0f;
            for (int li = cursorPosition.lineIndex - 1; li >= 0 && li < static_cast<int>(lineLayouts.size()); --li) {
                const LineLayoutBase* layout = GetActualLineLayout(li);
                if (!layout) break;
                const float top = layout->bounds.y;
                if (top < minimal) break;
                aligned = top;
            }
            verticalScrollOffset = aligned >= 0.0f ? aligned : minimal;
        }
        if (verticalScrollOffset < 0) verticalScrollOffset = 0;

        // Horizontal scroll (only when not word-wrapping).
        if (!wordWrap) {
            int line = cursorPosition.lineIndex;
            int col  = cursorPosition.columnIndex;
            // A composition's caret can be off column 0 while the caret is on it.
            const bool composing = !preeditText.empty();
            if ((col > 0 || composing) && line < static_cast<int>(lines.size())) {
                float visibleWidth = visibleTextArea.width;
                if (cursorX < horizontalScrollOffset) {
                    horizontalScrollOffset = cursorX;
                } else if (cursorX > horizontalScrollOffset + visibleWidth) {
                    horizontalScrollOffset = cursorX - visibleWidth;
                }
                // The line being composed into is wider than its text by the
                // composition, which no other line's width accounts for.
                float widest = static_cast<float>(maxLineWidth);
                if (composing && currentLine) widest = std::max(widest, currentLine->bounds.width + 2.0f);
                if (widest > visibleWidth) {
                    horizontalScrollOffset = std::min(horizontalScrollOffset, widest - visibleWidth);
                }
            } else {
                horizontalScrollOffset = 0;
            }
        } else {
            horizontalScrollOffset = 0;
        }
        RequestRedraw();
    }

    void UltraCanvasTextArea::CalculateVisibleArea() {
        auto ctx = GetRenderContext();
        if (!ctx) return;

        // visibleTextArea is in element-local space (ctx is translated to element origin)
        visibleTextArea = GetLocalBounds();
        visibleTextArea.x += style.textPadding;
        visibleTextArea.y += style.textPadding;
        visibleTextArea.width -= style.textPadding * 2;
        visibleTextArea.height -= style.textPadding * 2;
        
        if (style.showLineNumbers) {
            computedLineNumbersWidth = GetGutterWidth(ctx);   // virtual: subclasses may widen
            visibleTextArea.x += (computedLineNumbersWidth + 5);
            visibleTextArea.width -= (computedLineNumbersWidth + 5);
        }

        ctx->PushState();
        ctx->SetFontStyle(style.fontStyle);
        ctx->SetFontWeight(FontWeight::Normal);
        computedLineHeight = static_cast<int>(static_cast<float>(ctx->GetTextLineHeight("M")) * style.lineHeight);
        if (wordWrap) {
            maxLineWidth = visibleTextArea.width;
        } else {
            maxLineWidth = 0;
            for (int i = 0; i < static_cast<int>(lineLayouts.size()); i++) {
                // Don't measure the trailing \n — it wouldn't add width, but Pango may
                // treat it as a mandatory break and return a misleading result.
                auto ll = lineLayouts[i]->layout.get();
                if (ll) {
                    maxLineWidth = std::max(maxLineWidth, static_cast<int>(ll->GetLayoutWidth()));
                }
            }
        }
        ctx->PopState();
        // Reserve space for the scrollbars. visibleTextArea gets shrunk so downstream layout
        // width/height calculations use the true text area.
        bool needVerticalScrollbar   = false;
        bool needHorizontalScrollbar = false;
        if (IsNeedHorizontalScrollbar()) {
            needHorizontalScrollbar = true;
            visibleTextArea.height -= ScrollbarWidth();
            if (IsNeedVerticalScrollbar()) {
                needVerticalScrollbar = true;
                visibleTextArea.width -= ScrollbarWidth();
            }
        } else if (IsNeedVerticalScrollbar()) {
            needVerticalScrollbar = true;
            visibleTextArea.width -= ScrollbarWidth();
            if (IsNeedHorizontalScrollbar()) {
                needHorizontalScrollbar = true;
                visibleTextArea.height -= ScrollbarWidth();
            }
        }

        // UpdateLineLayouts lays the lines out again when they were laid out
        // for another width (lineLayoutsWidth).

        if (!needVerticalScrollbar && IsNeedVerticalScrollbar()) {
            visibleTextArea.width -= ScrollbarWidth();
            if (!needHorizontalScrollbar && IsNeedHorizontalScrollbar()) {
                visibleTextArea.height -= ScrollbarWidth();
            }
        }
    }

    // The lines need the visible width to break at, and the width needs the
    // lines: their height decides whether the scrollbar takes a strip of it.
    // So the two are worked out in turn until they agree. Text gets no lower
    // in a narrower area, so for text they always do. A picture does (it is
    // scaled to the width), so a page can need the scrollbar at the full width
    // and not beside it: back at a width it had just before, the area stays as
    // narrow as its lines, or the scrollbar would cover their ends.
    void UltraCanvasTextArea::FitLinesToVisibleArea(IRenderContext* ctx) {
        float widthBefore = -1.0f;
        // From another width to the full one, beside the scrollbar and back
        // takes four turns; the bound is for a width that never settles.
        for (int turn = 0; turn < 5; ++turn) {
            CalculateVisibleArea();
            if (!LinesAreAsWideAsTheArea() || lineLayoutsWidth == visibleTextArea.width) return;
            if (visibleTextArea.width > lineLayoutsWidth && visibleTextArea.width == widthBefore) {
                visibleTextArea.width = lineLayoutsWidth;
                return;
            }
            widthBefore = lineLayoutsWidth;
            UpdateLineLayouts(ctx);
        }
    }

    float UltraCanvasTextArea::GetContentHeight() {
        if (!lineLayouts.empty() && lineLayouts.back()) {
            return lineLayouts.back()->bounds.y + lineLayouts.back()->bounds.height;
        } else {
            return static_cast<float>(lines.size()) * std::max(1.0f, computedLineHeight);
        }
    }

    float UltraCanvasTextArea::MeasureContentHeight() {
        auto ctx = GetRenderContext();
        if (!ctx) return GetContentHeight();

        // Mirror the layout half of Render(): resolve the visible-area width
        // first (word wrap needs it), then build the per-line layouts so
        // GetContentHeight() reflects real wrapped/markdown heights. No pixels
        // are drawn — this only populates the layout cache.
        ctx->PushState();
        if (editingMode == TextAreaEditingMode::Hex) {
            CalculateHexLayout();
        } else {
            CalculateVisibleArea();
        }
        const float widthDrawn = lineLayoutsWidth;
        UpdateLineLayouts(ctx);
        ctx->PopState();
        // Laid out for another width than the last frame: the next one works
        // out again what of it the scrollbar takes.
        if (lineLayoutsWidth != widthDrawn) isNeedRecalculateVisibleArea = true;

        return GetContentHeight();
    }

    void UltraCanvasTextArea::SetWordWrap(bool wrap) {
        if (wordWrap == wrap) return;
        wordWrap = wrap;
        horizontalScrollOffset = 0;
        InvalidateAllLineLayouts();
    }

    // ===== LINE LAYOUT CACHE =====

    void UltraCanvasTextArea::InvalidateAllLineLayouts() {
        for (auto& ll : lineLayouts) {
            ll.reset();
        }
        isNeedRecalculateVisibleArea = true;
        RequestRedraw();
    }

    void UltraCanvasTextArea::InvalidateLineLayout(int logicalLine) {
        if (logicalLine >= 0 && logicalLine < static_cast<int>(lineLayouts.size())) {
            lineLayouts[logicalLine].reset();
            if (logicalLine == cursorPosition.lineIndex) {
                currentLine.reset();
                currentLineIndex = -1;
            }
        }
    }

    void UltraCanvasTextArea::InsertLineLayoutEntry(int logicalLine) {
        if (logicalLine < 0) return;
        if (logicalLine > static_cast<int>(lineLayouts.size())) {
            lineLayouts.resize(logicalLine);
        }
        lineLayouts.insert(lineLayouts.begin() + logicalLine, nullptr);
    }

    void UltraCanvasTextArea::RemoveLineLayoutEntry(int logicalLine) {
        if (logicalLine >= 0 && logicalLine < static_cast<int>(lineLayouts.size())) {
            lineLayouts.erase(lineLayouts.begin() + logicalLine);
        }
    }

    // ===== SEGMENT HELPERS =====

    bool UltraCanvasTextArea::LineHasNewline(int i) const {
        if (i < 0 || i >= static_cast<int>(lines.size())) return false;
        const std::string& s = lines[i];
        return !s.empty() && s.back() == '\n';
    }

    int UltraCanvasTextArea::GetLineVisibleLength(int i) const {
        if (i < 0 || i >= static_cast<int>(lines.size())) return 0;
        int n = utf8_length(lines[i]);
        return LineHasNewline(i) ? n - 1 : n;
    }

    std::string UltraCanvasTextArea::GetLineContent(int i) const {
        if (i < 0 || i >= static_cast<int>(lines.size())) return {};
        const std::string& s = lines[i];
        if (!s.empty() && s.back() == '\n') {
            return s.substr(0, s.size() - 1);
        }
        return s;
    }

    std::string_view UltraCanvasTextArea::GetLineContentView(int i) const {
        if (i < 0 || i >= static_cast<int>(lines.size())) return {};
        const std::string& s = lines[i];
        size_t sz = s.size();
        if (sz > 0 && s[sz - 1] == '\n') sz--;
        return std::string_view(s.data(), sz);
    }

    int UltraCanvasTextArea::ReshardSegment(int i) {
        if (i < 0 || i >= static_cast<int>(lines.size())) return 0;

        if (GetLineVisibleLength(i) <= lineShardHardLimit) return 0;

        bool wasTerminal = LineHasNewline(i);
        std::string body = wasTerminal
            ? lines[i].substr(0, lines[i].size() - 1)
            : lines[i];

        std::vector<std::string> shards = utf8_split_lines_sharded(body, lineShardSoftLimit, lineShardHardLimit);
        if (shards.empty()) shards.emplace_back();
        if (wasTerminal) shards.back().append("\n");

        lines[i] = std::move(shards[0]);
        InvalidateLineLayout(i);
        for (int k = 1; k < static_cast<int>(shards.size()); k++) {
            lines.insert(lines.begin() + i + k, std::move(shards[k]));
            InsertLineLayoutEntry(i + k);
        }
        return static_cast<int>(shards.size()) - 1;
    }

    std::string UltraCanvasTextArea::GetTextForSave() const {
        if (lineEndingType == LineEndingType::LF) {
            return textContent;  // already normalized
        }
        std::string eol = LineEndingSequence(lineEndingType);
        std::string out;
        out.reserve(textContent.size() + 32);
        for (char c : textContent) {
            if (c == '\n') out.append(eol);
            else out.push_back(c);
        }
        return out;
    }

    // Called at the top of UpdateLineLayouts each frame. Detects cursor-line changes
    // (so MarkdownHybrid can swap in/out raw editing) and selection-range changes (so affected
    // line layouts rebuild with fresh background-color attributes).
    void UltraCanvasTextArea::ReconcileLayoutState() {
        // If the selection endpoints changed since the attributes were last applied, invalidate
        // the union of old & new line ranges so MakeLineLayout rebuilds them with fresh
        // background-color attributes (Step 6).
        bool selectionMoved =
            !(lastAppliedSelectionStart.lineIndex  == selectionStart.lineIndex &&
              lastAppliedSelectionStart.columnIndex == selectionStart.columnIndex &&
              lastAppliedSelectionEnd.lineIndex    == selectionEnd.lineIndex &&
              lastAppliedSelectionEnd.columnIndex  == selectionEnd.columnIndex);
        if (selectionMoved) {
            auto lineRange = [](LineColumnIndex s, LineColumnIndex e, int& first, int& last) {
                if (s.lineIndex < 0 || e.lineIndex < 0) { first = last = -1; return; }
                first = std::min(s.lineIndex, e.lineIndex);
                last  = std::max(s.lineIndex, e.lineIndex);
            };
            int oldFirst, oldLast, newFirst, newLast;
            lineRange(lastAppliedSelectionStart, lastAppliedSelectionEnd, oldFirst, oldLast);
            lineRange(selectionStart, selectionEnd, newFirst, newLast);
            int invStart = -1, invEnd = -1;
            if (oldFirst >= 0) { invStart = oldFirst; invEnd = oldLast; }
            if (newFirst >= 0) {
                invStart = (invStart < 0) ? newFirst : std::min(invStart, newFirst);
                invEnd   = (invEnd   < 0) ? newLast  : std::max(invEnd,   newLast);
            }
            for (int i = invStart; invStart >= 0 && i <= invEnd && i < (int)lineLayouts.size(); i++) {
                lineLayouts[i].reset();
            }
            lastAppliedSelectionStart = selectionStart;
            lastAppliedSelectionEnd   = selectionEnd;
        }
    }

    // VisibleCpToSourceCp / SourceCpToVisibleCp moved to UltraCanvasTextArea.h so
    // other translation units of this component (spell check, markdown) can use
    // the mapping the CpRun documentation already points them at.

    // Apply the selection background-color attribute to the portion of this line's layout text
    // that falls inside the current selection. Coordinates:
    //   selection* is in real-line codepoints (columnIndex); layout text has block prefixes
    //   and inline markup stripped, so we route through SourceCpToVisibleCp via the line's
    //   cpMap to translate before converting to layout-text bytes via utf8_cp_to_byte.
    bool UltraCanvasTextArea::GetLineSelectionRange(int lineIndex, int& startCp, int& endCp) const {
        if (selectionStart.lineIndex < 0 || selectionEnd.lineIndex < 0) return false;

        LineColumnIndex a = selectionStart, b = selectionEnd;
        if (a.lineIndex > b.lineIndex ||
            (a.lineIndex == b.lineIndex && a.columnIndex > b.columnIndex)) {
            std::swap(a, b);
        }
        if (lineIndex < a.lineIndex || lineIndex > b.lineIndex) return false;
        if (a.lineIndex == b.lineIndex && a.columnIndex == b.columnIndex) return false;

        startCp = (lineIndex == a.lineIndex) ? a.columnIndex : 0;
        endCp   = (lineIndex == b.lineIndex) ? b.columnIndex : GetLineVisibleLength(lineIndex);
        // A line the selection runs through (it goes on past the line's end) is
        // selected even when it is empty or shows no text of its own.
        return startCp < endCp || lineIndex < b.lineIndex;
    }

    // Lines whose rendered form shows none of the line's text: a rule, a table's
    // separator, a picture, a display formula. A selection over one cannot be a
    // text background, so it is drawn over the whole row (DrawBlockSelection).
    static bool LineShowsNoSourceText(const LineLayoutBase* ll) {
        switch (ll->layoutType) {
            case LineLayoutType::HorizontalLine:
            case LineLayoutType::TableSeparatorRow:
            case LineLayoutType::MarkdownImage:
            case LineLayoutType::MathBlock:
                return true;
            default:
                return false;
        }
    }

    void UltraCanvasTextArea::DrawBlockSelection(IRenderContext* ctx, LineLayoutBase* ll, int lineIndex) {
        if (!ll || ll->bounds.height <= 0 || !LineShowsNoSourceText(ll)) return;
        int startCp = 0, endCp = 0;
        if (!GetLineSelectionRange(lineIndex, startCp, endCp)) return;
        const float width = ll->bounds.width > 0 ? ll->bounds.width : visibleTextArea.width;
        ctx->SetFillPaint(style.selectionColor);
        ctx->FillRectangle(Rect2Dd(visibleTextArea.x + ll->bounds.x - horizontalScrollOffset,
                                   visibleTextArea.y + ll->bounds.y - verticalScrollOffset,
                                   width, ll->bounds.height));
    }

    void UltraCanvasTextArea::ApplyLineSelectionBackground(LineLayoutBase* ll, int lineIndex) {
        if (!ll) return;
        int startCp = 0, endCp = 0;
        if (!GetLineSelectionRange(lineIndex, startCp, endCp)) return;
        ApplyLineBackgroundRange(ll, lineIndex, startCp, endCp, style.selectionColor);
    }

    void UltraCanvasTextArea::ApplyLineSearchHighlights(LineLayoutBase* ll, int lineIndex) {
        if (!ll || searchHighlightSegments.empty()) return;
        auto it = std::lower_bound(searchHighlightSegments.begin(), searchHighlightSegments.end(), lineIndex,
            [](const SearchHighlightSegment& seg, int line) { return seg.lineIndex < line; });
        for (; it != searchHighlightSegments.end() && it->lineIndex == lineIndex; ++it) {
            ApplyLineBackgroundRange(ll, lineIndex, it->startCp, it->endCp, style.searchHighlightColor);
        }
    }

    void UltraCanvasTextArea::ApplyLineBackgroundRange(LineLayoutBase* ll, int lineIndex,
                                                       int startCp, int endCp, const Color& color) {
        if (!ll) return;
        // A table row has no layout of its own: each cell is a layout with a map
        // into the source line, and a range covers whatever part of each cell
        // falls inside it.
        if (auto* tbl = dynamic_cast<TableLineLayout*>(ll)) {
            for (auto& cell : tbl->cellsLayouts) {
                if (cell && cell->layout && !cell->cpMap.empty())
                    ApplyLineBackgroundRange(cell.get(), lineIndex, startCp, endCp, color);
            }
            return;
        }
        if (!ll->layout) return;
        // Translate from real-line codepoints to layout-text codepoints. The end snaps
        // backward so a range ending at a trailing marker doesn't visually grow over
        // it; the start snaps forward so a range starting at a leading marker doesn't
        // visually grow into it either.
        startCp = SourceCpToVisibleCp(ll->cpMap, startCp, /*snapForward=*/true);
        endCp   = SourceCpToVisibleCp(ll->cpMap, endCp,   /*snapForward=*/false);
        if (startCp < 0) startCp = 0;
        std::string layoutText = ll->layout->GetText();
        int layoutCpCount = utf8_length(layoutText);
        if (endCp > layoutCpCount) endCp = layoutCpCount;
        if (startCp >= endCp) return;

        int startByte = static_cast<int>(utf8_cp_to_byte(layoutText, startCp));
        int endByte   = static_cast<int>(utf8_cp_to_byte(layoutText, endCp));

        auto bgAttr = TextAttributeFactory::CreateBackground(color);
        bgAttr->SetRange(startByte, endByte);
        ll->layout->ChangeAttribute(std::move(bgAttr));
    }

    // BuildLineLayout removed in Step 8b — the single layout cache is populated by
    // MakeLineLayout via UpdateLineLayouts, which also applies syntax highlighting.

    // RecalculateDisplayLines / GetDisplayLineForCursor / GetDisplayLineCount removed in Step 8b —
    // wrapping and line-range queries go through each ITextLayout's GetLineByteRanges directly,
    // and vertical scroll is pixel-based from lineLayouts[i]->bounds.y.

    void UltraCanvasTextArea::RebuildText() {
        textContent.clear();
        size_t total = 0;
        for (const auto& l : lines) total += l.size();
        textContent.reserve(total);
        for (const auto& l : lines) textContent.append(l);
        // Match positions shift with the edit; find them again in the new text.
        if (!searchHighlightText.empty()) {
            if (textContent.size() > searchHighlightDeferBytes) ScheduleSearchHighlightRecompute();
            else RecomputeSearchHighlights();
        }
        isNeedRebuildLineLayouts = true;
        isNeedRecalculateVisibleArea = true;
        RequestRedraw();

        QueueSpellCheck();
        AnnounceTextChange();
        if (onTextChanged) {
            onTextChanged(textContent);
        }
    }

    int UltraCanvasTextArea::MeasureTextWidth(const std::string& txt) const {
        auto context = GetRenderContext();
        if (!context || txt.empty()) return 0;

        context->PushState();
        context->SetFontStyle(style.fontStyle);
        context->SetFontWeight(FontWeight::Normal);
        int width = context->GetTextLineWidth(txt);
        context->PopState();
        return width;
    }



    bool UltraCanvasTextArea::IsNeedVerticalScrollbar() {
        if (editingMode == TextAreaEditingMode::Hex) {
            return hexTotalRows > hexMaxVisibleRows;
        }
        // Total content height > viewport height.
        return GetContentHeight() > visibleTextArea.height;
    }

    bool UltraCanvasTextArea::IsNeedHorizontalScrollbar() {
        if (editingMode == TextAreaEditingMode::Hex) return false;
        if (wordWrap) return false;
        return maxLineWidth > visibleTextArea.width;
    }

    const TokenStyle& UltraCanvasTextArea::GetStyleForTokenType(TokenType type) const {
        switch (type) {
            case TokenType::Keyword: return style.tokenStyles.keywordStyle;
            case TokenType::Type: return style.tokenStyles.typeStyle;
            case TokenType::Function: return style.tokenStyles.functionStyle;
            case TokenType::String: return style.tokenStyles.stringStyle;
            case TokenType::Character: return style.tokenStyles.characterStyle;
            case TokenType::Comment: return style.tokenStyles.commentStyle;
            case TokenType::Number: return style.tokenStyles.numberStyle;
            case TokenType::Identifier: return style.tokenStyles.identifierStyle;
            case TokenType::Operator: return style.tokenStyles.operatorStyle;
            case TokenType::Constant: return style.tokenStyles.constantStyle;
            case TokenType::Preprocessor: return style.tokenStyles.preprocessorStyle;
            case TokenType::Punctuation: return style.tokenStyles.punctuationStyle;
            case TokenType::Builtin: return style.tokenStyles.builtinStyle;
            case TokenType::Assembly: return style.tokenStyles.assemblyStyle;
            case TokenType::Register: return style.tokenStyles.registerStyle;
            default: return style.tokenStyles.defaultStyle;
        }
    }

    void UltraCanvasTextArea::Invalidate() {
        isNeedRecalculateVisibleArea = true;
        RequestRedraw();
    }

// ===== SCROLLING =====

    void UltraCanvasTextArea::ScrollTo(int line) {
        // Pixel scroll: find the content Y of the requested line from the layout cache.
        if (line < 0) line = 0;
        int targetY = 0;
        auto lineLayout = GetActualLineLayout(line);
        if (lineLayout) {
            targetY = lineLayout->bounds.y;
        }
        // Programmatic positioning (Go to line, SetFirstVisibleLine) lands at
        // once: the jump can be thousands of lines and easing it would just be
        // a blur.
        scrollAnimV.Cancel();
        verticalScrollOffset = std::max(0.0f, static_cast<float>(targetY));
        RequestRedraw();
    }

    // Remembers which logical line is at the top of the view (and how far
    // into it) so Render() can put it back there after a relayout that
    // changes every line's height, such as a new font size.
    void UltraCanvasTextArea::RememberScrollAnchor() {
        if (scrollAnchorLine >= 0) return;          // an earlier change is still pending
        for (int i = 0; i < static_cast<int>(lineLayouts.size()); i++) {
            const auto& ll = lineLayouts[i];
            if (!ll) continue;
            const float bottom = ll->bounds.y + ll->bounds.height;
            if (bottom <= verticalScrollOffset) continue;
            scrollAnchorLine = i;
            scrollAnchorFraction = ll->bounds.height > 0.0f
                ? std::max(0.0f, (verticalScrollOffset - ll->bounds.y) / ll->bounds.height) : 0.0f;
            return;
        }
    }

    float UltraCanvasTextArea::MaxVerticalScroll() {
        return std::max(0.0f, GetContentHeight() - visibleTextArea.height);
    }

    float UltraCanvasTextArea::MaxHorizontalScroll() const {
        return std::max(0.0f, static_cast<float>(maxLineWidth) - visibleTextArea.width);
    }

    // The wheel, Ctrl+Up/Down and the drag autoscroll come through here, so
    // all of them glide. Consecutive steps chain onto the pending target,
    // which is what turns a held-down key into one continuous move instead
    // of a series of jumps. (The page keys move the caret by a page and let
    // the view follow it: see MoveCursorPageUp / PageLineCount.)
    // One step is one line as laid out (computedLineHeight, the measured
    // font line height times style.lineHeight), so a wheel notch moves the
    // text by whole lines. It used to guess 1.3 x the font size, which
    // drifted from the real height by a few pixels a notch and left the
    // top line cut part-way through after a few turns. Before the first
    // layout pass the measured value is not there yet; the estimate stands
    // in until it is.
    float UltraCanvasTextArea::ScrollStepHeight() const {
        return computedLineHeight > 0 ? computedLineHeight : style.fontStyle.fontSize * 1.3f;
    }

    // Lines that fit the visible text area: what one PageUp / PageDown moves
    // by when the caret has no on-screen rectangle to measure a page from
    // (before the first layout, or with the caret in a collapsed line). It
    // was a fixed ten, which is most of a small area and a fraction of a
    // tall one. Never less than one line, so the keys always move.
    int UltraCanvasTextArea::PageLineCount() const {
        float step = std::max(1.0f, ScrollStepHeight());
        return std::max(1, static_cast<int>(visibleTextArea.height / step));
    }

    void UltraCanvasTextArea::ScrollUp(int lineCount) {
        scrollAnimV.AnimateBy(-lineCount * ScrollStepHeight(), 0.0, MaxVerticalScroll());
    }

    void UltraCanvasTextArea::ScrollDown(int lineCount) {
        scrollAnimV.AnimateBy(lineCount * ScrollStepHeight(), 0.0, MaxVerticalScroll());
    }

    void UltraCanvasTextArea::ScrollLeft(int chars) {
        if (wordWrap) return; // No horizontal scrolling when word wrap is on
        scrollAnimH.AnimateBy(-chars * 10.0, 0.0, MaxHorizontalScroll());
    }

    void UltraCanvasTextArea::ScrollRight(int chars) {
        if (wordWrap) return; // No horizontal scrolling when word wrap is on
        scrollAnimH.AnimateBy(chars * 10.0, 0.0, MaxHorizontalScroll());
    }

    void UltraCanvasTextArea::SetFirstVisibleLine(int line) {
        // Public API: pixel-scroll to the given logical line's top.
        ScrollTo(line);
    }
// ===== UNDO/REDO =====

    UltraCanvasTextArea::TextState UltraCanvasTextArea::CurrentState() const {
        TextState state;
        state.text           = textContent;
        state.cursorPosition = cursorPosition;
        state.selectionStart = selectionStart;
        state.selectionEnd   = selectionEnd;
        return state;
    }

    namespace {
        bool IsSpaceText(const std::string& t) {
            return !t.empty() && (t[0] == ' ' || t[0] == '\t' || t[0] == '\n' || t[0] == '\r');
        }
        bool EndsInSpace(const std::string& t) {
            return !t.empty() && (t.back() == ' ' || t.back() == '\t' || t.back() == '\n' || t.back() == '\r');
        }
    } // namespace

    UltraCanvasTextArea::EditStep::EditStep(UltraCanvasTextArea& a, TextEditKind kind,
                                            const std::string& text, const std::string& replacement,
                                            bool join, bool prepend)
            : area(a) {
        if (area.editStepDepth++ > 0) return;   // inside another action: that one is the step
        area.editStepSaved   = false;
        area.editStepKind    = kind;
        area.editStepText    = text;
        area.editStepReplacement = replacement;
        area.editStepJoin    = join;
        area.editStepPrepend = prepend;
    }

    UltraCanvasTextArea::EditStep::~EditStep() {
        if (--area.editStepDepth > 0 || !area.editStepSaved) return;
        // A run of typing or deleting goes on from where this left the caret.
        const bool runs = area.editStepKind == TextEditKind::Typing ||
                          area.editStepKind == TextEditKind::Delete;
        area.editRunOpen      = runs && area.editStepJoin && !area.undoStack.empty();
        area.editRunStackSize = area.undoStack.size();
        area.editRunEnd       = area.cursorPosition;
    }

    void UltraCanvasTextArea::SaveState(TextEditKind kind, const std::string& text,
                                        const std::string& replacement) {
        if (!recordingUndo) return;   // AppendText: the program's text
        if (editStepDepth > 0) {
            if (editStepSaved) return;            // this action has its step
            editStepSaved = true;
            kind = editStepKind;
            const std::string joined = editStepText.empty() ? text : editStepText;
            // Join the run the last keystroke left: same kind, caret where it
            // stopped, nothing selected and nothing undone since; a word typed
            // after a space starts a step of its own.
            if (editStepJoin && editRunOpen && !undoStack.empty() &&
                editRunStackSize == undoStack.size() && redoStack.empty() &&
                undoStack.back().kind == kind && !HasSelection() &&
                cursorPosition.lineIndex == editRunEnd.lineIndex &&
                cursorPosition.columnIndex == editRunEnd.columnIndex &&
                !(kind == TextEditKind::Typing && EndsInSpace(undoStack.back().editText) &&
                  !IsSpaceText(joined))) {
                std::string& run = undoStack.back().editText;
                run = editStepPrepend ? joined + run : run + joined;
                return;
            }
            TextState state = CurrentState();
            state.kind = kind;
            state.editText = joined;
            state.editReplacement = editStepReplacement.empty() ? replacement : editStepReplacement;
            undoStack.push_back(std::move(state));
        } else {
            TextState state = CurrentState();
            state.kind = kind;
            state.editText = text;
            state.editReplacement = replacement;
            undoStack.push_back(std::move(state));
            editRunOpen = false;
        }
        if (undoStack.size() > maxUndoStackSize) {
            undoStack.erase(undoStack.begin());
        }
        redoStack.clear();
    }

    void UltraCanvasTextArea::Undo() {
        Undo(1);
    }

    void UltraCanvasTextArea::Redo() {
        Redo(1);
    }

    void UltraCanvasTextArea::Undo(int steps) {
        if (editingMode == TextAreaEditingMode::Hex) {
            for (int i = 0; i < steps && CanUndo(); ++i) HexUndo();
            return;
        }
        if (steps <= 0 || undoStack.empty()) return;
        editRunOpen = false;

        // Each step undone goes to the redo stack as the state it left,
        // carrying the edit that made it; the text is set once.
        TextState current = CurrentState();
        for (int i = 0; i < steps && !undoStack.empty(); ++i) {
            TextState previous = std::move(undoStack.back());
            undoStack.pop_back();
            current.kind            = previous.kind;
            current.editText        = previous.editText;
            current.editReplacement = previous.editReplacement;
            current.autoCorrected   = previous.autoCorrected;
            // Taken back: the word was meant as it was typed.
            if (previous.autoCorrected) UltraCanvasSpellChecker::Instance().RejectAutoCorrection(previous.editText);
            redoStack.push_back(std::move(current));
            current = std::move(previous);
        }
        SetText(current.text);
        SetCursorPosition(current.cursorPosition);
        selectionStart = current.selectionStart;
        selectionEnd   = current.selectionEnd;
        // SetText reported the caret at the start; a status bar's Line / Col
        // follow the caret to where it was put back.
        if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
        RequestRedraw();
    }

    void UltraCanvasTextArea::Redo(int steps) {
        if (editingMode == TextAreaEditingMode::Hex) {
            for (int i = 0; i < steps && CanRedo(); ++i) HexRedo();
            return;
        }
        if (steps <= 0 || redoStack.empty()) return;
        editRunOpen = false;

        TextState current = CurrentState();
        for (int i = 0; i < steps && !redoStack.empty(); ++i) {
            TextState next = std::move(redoStack.back());
            redoStack.pop_back();
            current.kind            = next.kind;
            current.editText        = next.editText;
            current.editReplacement = next.editReplacement;
            current.autoCorrected   = next.autoCorrected;
            if (next.autoCorrected) UltraCanvasSpellChecker::Instance().RejectAutoCorrection(next.editText, false);
            undoStack.push_back(std::move(current));
            current = std::move(next);
        }
        SetText(current.text);
        SetCursorPosition(current.cursorPosition);
        selectionStart = current.selectionStart;
        selectionEnd   = current.selectionEnd;
        // SetText reported the caret at the start; a status bar's Line / Col
        // follow the caret to where it was put back.
        if (onCursorPositionChanged) onCursorPositionChanged(cursorPosition);
        RequestRedraw();
    }

    namespace {
        // At most 60 characters, cut with an ellipsis.
        std::string ShortEditText(const std::string& text) {
            const size_t limit = 60;
            size_t chars = 0, i = 0;
            while (i < text.size()) {
                if (chars == limit) return text.substr(0, i) + "\xE2\x80\xA6";
                const unsigned char c = static_cast<unsigned char>(text[i]);
                i += c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : 4;
                ++chars;
            }
            return text;
        }

        template <typename Stack>
        std::vector<TextEditStep> StepsOf(const Stack& stack, size_t maxSteps) {
            std::vector<TextEditStep> steps;
            for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
                if (maxSteps && steps.size() == maxSteps) break;
                steps.push_back(TextEditStep{it->kind, ShortEditText(it->editText),
                                             ShortEditText(it->editReplacement)});
            }
            return steps;
        }
    } // namespace

    std::vector<TextEditStep> UltraCanvasTextArea::GetUndoSteps(size_t maxSteps) const {
        if (editingMode == TextAreaEditingMode::Hex) return {};
        return StepsOf(undoStack, maxSteps);
    }

    std::vector<TextEditStep> UltraCanvasTextArea::GetRedoSteps(size_t maxSteps) const {
        if (editingMode == TextAreaEditingMode::Hex) return {};
        return StepsOf(redoStack, maxSteps);
    }

    bool UltraCanvasTextArea::CanUndo() const {
        if (editingMode == TextAreaEditingMode::Hex) return !hexUndoStack.empty();
        return !undoStack.empty();
    }
    bool UltraCanvasTextArea::CanRedo() const {
        if (editingMode == TextAreaEditingMode::Hex) return !hexRedoStack.empty();
        return !redoStack.empty();
    }

// ===== SYNTAX HIGHLIGHTING =====

    void UltraCanvasTextArea::SetHighlightSyntax(bool on) {
        style.highlightSyntax = on;
        if (on && !syntaxTokenizer) {
            syntaxTokenizer = std::make_unique<SyntaxTokenizer>();
        }
        InvalidateAllLineLayouts();
        RequestRedraw();
    }

    void UltraCanvasTextArea::SetProgrammingLanguage(const std::string& language) {
        if (style.highlightSyntax) {
            if (!syntaxTokenizer) {
                syntaxTokenizer = std::make_unique<SyntaxTokenizer>();
            }
            syntaxTokenizer->SetLanguage(language);
            InvalidateAllLineLayouts();
            RequestRedraw();
        }
    }

    bool UltraCanvasTextArea::SetProgrammingLanguageByExtension(const std::string& extension) {
        if (!syntaxTokenizer) {
            syntaxTokenizer = std::make_unique<SyntaxTokenizer>();
        }
        auto result = syntaxTokenizer->SetLanguageByExtension(extension);
        if (style.highlightSyntax) {
            InvalidateAllLineLayouts();
            RequestRedraw();
        }
        return result;
    }

    bool UltraCanvasTextArea::SetProgrammingLanguageByFilename(const std::string& filename) {
        if (!syntaxTokenizer) {
            syntaxTokenizer = std::make_unique<SyntaxTokenizer>();
        }
        auto result = syntaxTokenizer->SetLanguageByFilename(filename);
        if (result && style.highlightSyntax) {
            InvalidateAllLineLayouts();
            RequestRedraw();
        }
        if (!result) {
            std::filesystem::path p(UltraCanvas::PathFromUtf8(filename));
            std::string ext = PathToUtf8(p.extension());
            if (!ext.empty() && ext[0] == '.') {
                ext = ext.substr(1);
            }
            result = SetProgrammingLanguageByExtension(ext);
        }
        return result;
    }

    bool UltraCanvasTextArea::SetProgrammingLanguageForFile(const std::string& filename,
                                                            const std::string& text) {
        const std::string sniffed = SyntaxTokenizer::LanguageFromContent(
                PathToUtf8(PathFromUtf8(filename).extension()), text);
        if (sniffed.empty()) return SetProgrammingLanguageByFilename(filename);
        if (!syntaxTokenizer) {
            syntaxTokenizer = std::make_unique<SyntaxTokenizer>();
        }
        const bool result = syntaxTokenizer->SetLanguage(sniffed);
        if (!result) syntaxTokenizer->ClearLanguage();
        if (style.highlightSyntax) {
            InvalidateAllLineLayouts();
            RequestRedraw();
        }
        return result;
    }

    const std::string UltraCanvasTextArea::GetCurrentProgrammingLanguage() {
        if (!syntaxTokenizer) return "Plain text";
        return syntaxTokenizer->GetCurrentProgrammingLanguage();
    }

    std::vector<std::string> UltraCanvasTextArea::GetSupportedLanguages() {
        if (!syntaxTokenizer) {
            syntaxTokenizer = std::make_unique<SyntaxTokenizer>();
        }
        return syntaxTokenizer->GetSupportedLanguages();
    }

    void UltraCanvasTextArea::SetSyntaxTheme(const std::string& theme) {
        // Theme application would go here
        RequestRedraw();
    }

// ===== THEMES =====

    void UltraCanvasTextArea::ApplyDarkTheme() {
        backgroundColor = {30, 30, 30, 255};
        style.fontColor = {210, 210, 210, 255};
        style.currentLineColor = {60, 60, 60, 255};
        style.lineNumbersColor = {80, 80, 80, 255};           // Dimmer — less visual noise in dark mode
        style.lineNumbersBackgroundColor = {35, 35, 35, 255}; // Dark gutter background
        style.selectionColor = {60, 90, 150, 100};
        style.searchHighlightColor = {160, 120, 0, 140};
        style.hiddenCharacterColor = {120, 120, 120, 200};
        style.cursorColor = {255, 255, 255, 255};
        style.scrollbarTrackColor = {50, 50, 50, 255};
        style.scrollbarColor = {100, 100, 100, 255};
        style.lineNumbersColor = {160, 160, 160, 255};  // Match tab title brightness

        style.tokenStyles.keywordStyle.color = {0x4c, 0xbb, 0xc9, 255};
        style.tokenStyles.typeStyle.color = {0x4e, 0xc9, 0xb0, 255};
        style.tokenStyles.functionStyle.color = {0xdc, 0xd6, 0xa2, 255};
        style.tokenStyles.stringStyle.color = {0xce, 0x91, 0x78, 255};
        style.tokenStyles.characterStyle.color = {0xce, 0x91, 0x78, 255};
        style.tokenStyles.commentStyle.color = {0x68, 0x86, 0x42, 255};
        style.tokenStyles.numberStyle.color = {0xa2, 0xcc, 0x9d, 255};
        style.tokenStyles.identifierStyle.color = {0xdc, 0xd6, 0xa2, 255};
        style.tokenStyles.operatorStyle.color = {0xce, 0xbd, 0x88, 255};
        style.tokenStyles.constantStyle.color = {0xa2, 0xcc, 0x9d, 255};
        style.tokenStyles.preprocessorStyle.color = {0xb5, 0x89, 0xbd, 255};
        style.tokenStyles.builtinStyle.color = {0x4c, 0xbb, 0xc9, 255};
        style.tokenStyles.defaultStyle.color = {210, 210, 210, 255};
        // Left at TokenStyle's black, these vanished on the dark ground: the
        // ',' ';' '?' ':' of every line, and an assembly listing whole.
        style.tokenStyles.punctuationStyle.color = {210, 210, 210, 255};
        style.tokenStyles.assemblyStyle.color = {0x4c, 0xbb, 0xc9, 255};
        style.tokenStyles.registerStyle.color = {0x9c, 0xdc, 0xfe, 255};

        SetMarkdownStyle(MarkdownHybridStyle::DarkMode());
        RequestRedraw();
    }
    void UltraCanvasTextArea::ApplyLightTheme() {
        backgroundColor = {255, 255, 255, 255};
        style.fontColor = {0, 0, 0, 255};
        style.borderColor = {200, 200, 200, 255};
        style.selectionColor = {51, 153, 255, 100};
        style.searchHighlightColor = {255, 200, 0, 110};
        style.hiddenCharacterColor = {150, 150, 150, 200};
        style.cursorColor = {0, 0, 0, 255};
        style.currentLineColor = {240, 240, 240, 255};
        style.lineNumbersColor = {128, 128, 128, 255};
        style.lineNumbersBackgroundColor = {248, 248, 248, 255};
        style.currentLineHighlightColor = {255, 255, 0, 30};
        style.scrollbarTrackColor = {128, 128, 128, 255};
        style.scrollbarColor = {200, 200, 200, 255};
        style.scrollbarTrackColor = {128, 128, 128, 255};
        style.scrollbarColor = {200, 200, 200, 255};

        // Syntax highlighting colors
        style.tokenStyles.keywordStyle.color = {0, 0, 255, 255};
        style.tokenStyles.typeStyle.color = {0x26, 0x7f, 0x99, 255};
        style.tokenStyles.functionStyle.color = {128, 0, 128, 255};
        style.tokenStyles.stringStyle.color = {0, 128, 0, 255};
        style.tokenStyles.characterStyle.color = {0, 128, 0, 255};
        style.tokenStyles.commentStyle.color = {128, 128, 128, 255};
        style.tokenStyles.numberStyle.color = {255, 128, 0, 255};
        style.tokenStyles.identifierStyle.color = {0, 128, 128, 255};
        style.tokenStyles.operatorStyle.color = {128, 0, 0, 255};
        style.tokenStyles.constantStyle.color = {0, 0, 128, 255};
        style.tokenStyles.preprocessorStyle.color = {64, 128, 128, 255};
        style.tokenStyles.builtinStyle.color = {128, 0, 255, 255};
        // Back from the dark preset's light greys (black, TokenStyle's own).
        style.tokenStyles.defaultStyle.color = {0, 0, 0, 255};
        style.tokenStyles.punctuationStyle.color = {0, 0, 0, 255};
        style.tokenStyles.assemblyStyle.color = {0, 0, 0, 255};
        style.tokenStyles.registerStyle.color = {0, 0, 0, 255};

        SetMarkdownStyle(MarkdownHybridStyle::Default());
    }

    void UltraCanvasTextArea::ApplyCustomTheme(const TextAreaStyle& customStyle) {
        style = customStyle;
        RequestRedraw();
    }

    void UltraCanvasTextArea::ApplyCodeStyle(const std::string& language) {
        SetHighlightSyntax(true);
        SetShowLineNumbers(true);
        SetHighlightCurrentLine(true);
        SetProgrammingLanguage(language);
    }

    void UltraCanvasTextArea::ApplyDarkCodeStyle(const std::string& language) {
        ApplyDarkTheme();
        ApplyCodeStyle(language);
    }

    void UltraCanvasTextArea::ApplyPlainTextStyle() {
        SetHighlightSyntax(false);
        SetShowLineNumbers(false);
        SetHighlightCurrentLine(false);
    }

// ===== SEARCH =====

    void UltraCanvasTextArea::SetTextToFind(const std::string& searchText, bool caseSensitive) {
        lastSearchText = searchText;
        lastSearchCaseSensitive = caseSensitive;
        // lastSearchPosition is semantically "start of the last match", not cursor.
        // After FindNext the cursor sits at match END (selectionEnd); seeding from cursor
        // would cause a subsequent FindPrevious to re-select the same match. Prefer the
        // selection start when available — that equals the match start after any Find.
        if (editingMode == TextAreaEditingMode::Hex) {
            lastSearchPosition = (hexSelectionStart >= 0) ? hexSelectionStart : hexCursorByteOffset;
        } else {
            int selMin = GetSelectionMinGrapheme();
            lastSearchPosition = (selMin >= 0)
                ? selMin
                : GetPositionFromLineColumn(cursorPosition.lineIndex, cursorPosition.columnIndex);
        }
    }

    void UltraCanvasTextArea::FindFirst() {
        lastSearchPosition = -1;
        FindNext();
    }

    // Capture the current caret (or selection start) as the anchor for an
    // incremental "search as you type" session. Mirrors SetTextToFind's anchor
    // logic so a subsequent IncrementalFind starts from the same place each time.
    void UltraCanvasTextArea::BeginIncrementalSearch() {
        if (editingMode == TextAreaEditingMode::Hex) {
            incrementalSearchAnchor = (hexSelectionStart >= 0) ? hexSelectionStart
                                                               : hexCursorByteOffset;
        } else {
            int selMin = GetSelectionMinGrapheme();
            incrementalSearchAnchor = (selMin >= 0)
                ? selMin
                : GetPositionFromLineColumn(cursorPosition.lineIndex, cursorPosition.columnIndex);
        }
    }

    // Select the first match at/after the incremental anchor (inclusive) WITHOUT
    // advancing. Re-applying the fixed anchor each keystroke keeps the selection on
    // the first match from the search start while the user types.
    void UltraCanvasTextArea::IncrementalFind(const std::string& searchText, bool caseSensitive) {
        lastSearchText = searchText;
        lastSearchCaseSensitive = caseSensitive;
        int anchor = (incrementalSearchAnchor >= 0) ? incrementalSearchAnchor : 0;
        lastSearchPosition = anchor - 1;   // FindNext() searches from +1 → inclusive of anchor
        FindNext();
    }

    void UltraCanvasTextArea::FindNext() {
        if (lastSearchText.empty()) return;

        if (editingMode == TextAreaEditingMode::Hex) {
            std::string haystack(hexBuffer.begin(), hexBuffer.end());
            std::string needle = lastSearchText;
            if (!lastSearchCaseSensitive) {
                std::transform(haystack.begin(), haystack.end(), haystack.begin(), ::tolower);
                std::transform(needle.begin(), needle.end(), needle.begin(), ::tolower);
            }
            size_t startFrom = (lastSearchPosition >= 0) ? lastSearchPosition + 1 : 0;
            size_t found = haystack.find(needle, startFrom);
            if (found == std::string::npos && lastSearchPosition > 0) {
                found = haystack.find(needle, 0);
            }
            if (found != std::string::npos) {
                int pos = static_cast<int>(found);
                int len = static_cast<int>(lastSearchText.size());
                hexSelectionStart = pos;
                hexSelectionEnd = pos + len;
                hexCursorByteOffset = pos;
                lastSearchPosition = pos;
                HexEnsureCursorVisible();
                RequestRedraw();
            }
            return;
        }

        int foundPos = utf8_find(textContent, lastSearchText, lastSearchPosition + 1, lastSearchCaseSensitive);

        if (foundPos < 0 && lastSearchPosition > 0) {
            foundPos = utf8_find(textContent, lastSearchText, 0, lastSearchCaseSensitive);
        }

        if (foundPos >= 0) {
            int searchLen = utf8_length(lastSearchText);
            auto [sLine, sCol] = GetLineColumnFromPosition(foundPos);
            auto [eLine, eCol] = GetLineColumnFromPosition(foundPos + searchLen);
            selectionStart = {sLine, sCol};
            selectionEnd   = {eLine, eCol};
            SetCursorPosition(selectionEnd);
            lastSearchPosition = foundPos;
            RequestRedraw();
        }
    }

    void UltraCanvasTextArea::FindPrevious() {
        if (lastSearchText.empty()) return;

        if (editingMode == TextAreaEditingMode::Hex) {
            std::string haystack(hexBuffer.begin(), hexBuffer.end());
            std::string needle = lastSearchText;
            if (!lastSearchCaseSensitive) {
                std::transform(haystack.begin(), haystack.end(), haystack.begin(), ::tolower);
                std::transform(needle.begin(), needle.end(), needle.begin(), ::tolower);
            }
            size_t found = std::string::npos;
            if (lastSearchPosition > 0) {
                found = haystack.rfind(needle, lastSearchPosition - 1);
            }
            if (found == std::string::npos) {
                found = haystack.rfind(needle);
                if (found != std::string::npos && static_cast<int>(found) == lastSearchPosition) {
                    return; // Only one match, already selected
                }
            }
            if (found != std::string::npos) {
                int pos = static_cast<int>(found);
                int len = static_cast<int>(lastSearchText.size());
                hexSelectionStart = pos;
                hexSelectionEnd = pos + len;
                hexCursorByteOffset = pos;
                lastSearchPosition = pos;
                HexEnsureCursorVisible();
                RequestRedraw();
            }
            return;
        }

        int foundPos = -1;

        // Search backwards from position BEFORE the current match start
        if (lastSearchPosition > 0) {
            foundPos = utf8_rfind(textContent, lastSearchText, lastSearchPosition - 1, lastSearchCaseSensitive);
        }

        // Wrap around to end of document if nothing found before current position
        if (foundPos < 0) {
            foundPos = utf8_rfind(textContent, lastSearchText, -1, lastSearchCaseSensitive);

            // Don't accept if it's the same position we started from (no other match exists)
            if (foundPos >= 0 && foundPos == lastSearchPosition) {
                return; // Only one match in document, already selected
            }
        }

        if (foundPos >= 0) {
            int searchLen = utf8_length(lastSearchText);
            auto [sLine, sCol] = GetLineColumnFromPosition(foundPos);
            auto [eLine, eCol] = GetLineColumnFromPosition(foundPos + searchLen);
            selectionStart = {sLine, sCol};
            selectionEnd   = {eLine, eCol};
            SetCursorPosition(selectionStart);
            lastSearchPosition = foundPos;
            RequestRedraw();
        }
    }

    void UltraCanvasTextArea::ReplaceText(const std::string& findText, const std::string& replaceText, bool all) {
        if (findText.empty()) return;

        // One step, however many matches, and the deletion and insertion with it.
        EditStep step(*this, all ? TextEditKind::ReplaceAll : TextEditKind::Replace, findText, replaceText);
        SaveState();
        int replaceLen = utf8_length(replaceText);

        if (all) {
            SetText(utf8_replace_all(textContent, findText, replaceText, lastSearchCaseSensitive));
        } else {
            if (HasSelection()) {
                std::string selected = GetSelectedText();
                // Case-insensitive comparison for single replace
                bool match;
                if (lastSearchCaseSensitive) {
                    match = (selected == findText);
                } else {
                    gchar* lSel = g_utf8_strdown(selected.c_str(), -1);
                    gchar* lFind = g_utf8_strdown(findText.c_str(), -1);
                    match = (strcmp(lSel, lFind) == 0);
                    g_free(lSel);
                    g_free(lFind);
                }
                if (match) {
                    int replaceStart = lastSearchPosition;
                    DeleteSelection();
                    InsertText(replaceText);
                    // FindNext() searches from lastSearchPosition + 1; land it at the
                    // last grapheme of the replacement so the next search resumes past
                    // the inserted text and cannot re-match inside it.
                    lastSearchPosition = replaceStart + replaceLen - 1;
                }
            }
            FindNext();
        }
    }

    void UltraCanvasTextArea::HighlightMatches(const std::string& searchText) {
        HighlightMatches(searchText, lastSearchCaseSensitive);
    }

    void UltraCanvasTextArea::HighlightMatches(const std::string& searchText, bool caseSensitive) {
        searchHighlightText = searchText;
        searchHighlightCaseSensitive = caseSensitive;
        RecomputeSearchHighlights();
        RequestRedraw();
    }

    void UltraCanvasTextArea::ClearHighlights() {
        searchHighlightText.clear();
        RecomputeSearchHighlights();
        RequestRedraw();
    }

    void UltraCanvasTextArea::ScheduleSearchHighlightRecompute() {
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) {
            RecomputeSearchHighlights();
            return;
        }
        // Each keystroke pushes the search back; the marks stay where they
        // were until typing pauses.
        CancelSearchHighlightRecompute();
        searchHighlightTimer = app->StartTimer(searchHighlightDeferMs, false, [this](TimerId) {
            searchHighlightTimer = InvalidTimerId;
            RecomputeSearchHighlights();
            RequestRedraw();
        });
    }

    void UltraCanvasTextArea::CancelSearchHighlightRecompute() {
        if (searchHighlightTimer == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(searchHighlightTimer);
        searchHighlightTimer = InvalidTimerId;
    }

    void UltraCanvasTextArea::RecomputeSearchHighlights() {
        CancelSearchHighlightRecompute();
        std::vector<SearchHighlightSegment> oldSegments = std::move(searchHighlightSegments);
        searchHighlightSegments.clear();
        searchHighlights.clear();

        if (!searchHighlightText.empty()) {
            if (editingMode == TextAreaEditingMode::Hex) {
                std::string haystack(hexBuffer.begin(), hexBuffer.end());
                std::string needle = searchHighlightText;
                if (!searchHighlightCaseSensitive) {
                    std::transform(haystack.begin(), haystack.end(), haystack.begin(), ::tolower);
                    std::transform(needle.begin(), needle.end(), needle.begin(), ::tolower);
                }
                int searchLen = static_cast<int>(needle.size());
                size_t pos = 0;
                while ((pos = haystack.find(needle, pos)) != std::string::npos) {
                    searchHighlights.push_back({static_cast<int>(pos), static_cast<int>(pos) + searchLen});
                    pos += searchLen;
                }
            } else {
                int searchLen = utf8_length(searchHighlightText);
                const std::vector<int> matches =
                    utf8_find_all(textContent, searchHighlightText, searchHighlightCaseSensitive);
                searchHighlights.reserve(matches.size());
                for (int pos : matches) {
                    searchHighlights.push_back({pos, pos + searchLen});
                }
                BuildSearchHighlightSegments();
            }
        }

        // The marks live in the line layouts: rebuild the lines that gained or
        // lost one. Both lists are sorted by line, so one merge walk finds them.
        auto sameSegment = [](const SearchHighlightSegment& x, const SearchHighlightSegment& y) {
            return x.lineIndex == y.lineIndex && x.startCp == y.startCp && x.endCp == y.endCp;
        };
        auto invalidate = [this](int line) {
            if (line >= 0 && line < static_cast<int>(lineLayouts.size())) lineLayouts[line].reset();
        };
        size_t a = 0, b = 0;
        const auto& newSegments = searchHighlightSegments;
        while (a < oldSegments.size() || b < newSegments.size()) {
            if (b >= newSegments.size() ||
                (a < oldSegments.size() && oldSegments[a].lineIndex < newSegments[b].lineIndex)) {
                invalidate(oldSegments[a++].lineIndex);
            } else if (a >= oldSegments.size() || newSegments[b].lineIndex < oldSegments[a].lineIndex) {
                invalidate(newSegments[b++].lineIndex);
            } else {
                if (!sameSegment(oldSegments[a], newSegments[b])) invalidate(newSegments[b].lineIndex);
                a++; b++;
            }
        }
        isNeedRecalculateVisibleArea = true;
    }

    // Splits searchHighlights (document codepoints, ascending) into per-line
    // codepoint ranges in one walk over the lines.
    void UltraCanvasTextArea::BuildSearchHighlightSegments() {
        const int lineCount = static_cast<int>(lines.size());
        int line = 0;
        int lineStart = 0;   // document codepoint where `line` begins
        for (const auto& [matchStart, matchEnd] : searchHighlights) {
            while (line < lineCount) {
                int lineEnd = lineStart + GetLineVisibleLength(line);
                int nextStart = lineEnd + (LineHasNewline(line) ? 1 : 0);
                if (matchStart >= nextStart && line + 1 < lineCount) {
                    lineStart = nextStart;
                    line++;
                    continue;
                }
                int from = std::max(matchStart, lineStart) - lineStart;
                int to   = std::min(matchEnd, lineEnd) - lineStart;
                if (to > from) searchHighlightSegments.push_back({line, from, to});
                // A match running past this line (a term with a newline) goes on.
                if (matchEnd <= nextStart || line + 1 >= lineCount) break;
                lineStart = nextStart;
                line++;
            }
        }
    }

// ===== BOOKMARKS =====

    void UltraCanvasTextArea::ToggleBookmark(int lineIndex) {
        auto it = std::find(bookmarks.begin(), bookmarks.end(), lineIndex);
        if (it != bookmarks.end()) {
            bookmarks.erase(it);
        } else {
            bookmarks.push_back(lineIndex);
            std::sort(bookmarks.begin(), bookmarks.end());
        }
        RequestRedraw();
    }

    void UltraCanvasTextArea::NextBookmark() {
        if (bookmarks.empty()) return;
        for (int bm : bookmarks) {
            if (bm > cursorPosition.lineIndex) {
                GoToLine(bm + 1);
                return;
            }
        }
        GoToLine(bookmarks[0] + 1);
    }

    void UltraCanvasTextArea::PreviousBookmark() {
        if (bookmarks.empty()) return;
        for (auto it = bookmarks.rbegin(); it != bookmarks.rend(); ++it) {
            if (*it < cursorPosition.lineIndex) {
                GoToLine(*it + 1);
                return;
            }
        }
        GoToLine(bookmarks.back() + 1);
    }

    void UltraCanvasTextArea::ClearAllBookmarks() {
        bookmarks.clear();
        RequestRedraw();
    }

// ===== MARKERS =====

    void UltraCanvasTextArea::AddErrorMarker(int lineIndex, const std::string& message) {
        markers.push_back({Marker::Error, lineIndex, message});
        RequestRedraw();
    }

    void UltraCanvasTextArea::AddWarningMarker(int lineIndex, const std::string& message) {
        markers.push_back({Marker::Warning, lineIndex, message});
        RequestRedraw();
    }

    void UltraCanvasTextArea::ClearMarkers() {
        if (markers.empty()) return;
        markers.clear();
        if (markerTooltipShown) {
            UltraCanvasTooltipManager::HideTooltip();
            markerTooltipShown = false;
        }
        RequestRedraw();
    }

    const UltraCanvasTextArea::Marker* UltraCanvasTextArea::MarkerOfLine(int lineIndex) const {
        const Marker* found = nullptr;
        for (const Marker& marker : markers) {
            if (marker.line == lineIndex && (!found || marker.type < found->type)) found = &marker;
        }
        return found;
    }

    void UltraCanvasTextArea::DrawMarkerBar(IRenderContext* ctx, int lineIndex, const Rect2Dd& gutterLineRect) {
        const Marker* marker = MarkerOfLine(lineIndex);
        if (!marker) return;
        ctx->SetFillPaint(marker->type == Marker::Error ? style.errorMarkerColor : style.warningMarkerColor);
        ctx->FillRectangle(Rect2Dd(gutterLineRect.x, gutterLineRect.y, 4, gutterLineRect.height));
    }

    void UltraCanvasTextArea::DrawMarkerUnderlines(IRenderContext* ctx) {
        if (markers.empty()) return;
        SpellCheckStyle wave;       // the look of a misspelling's line, in the marker's colour
        // At the foot of the line, not below it: a caret put on the line scrolls
        // it just into view, and the view's edge would cut the wave off.
        wave.verticalOffset = -(wave.waveAmplitude + wave.strokeWidth * 0.5f);
        ctx->PushState();
        for (const Marker& marker : markers) {
            if (marker.line < 0 || marker.line >= static_cast<int>(std::min(lines.size(), lineLayouts.size()))) continue;
            // What is in view only: a build log can have thousands.
            const LineLayoutBase* line = GetActualLineLayout(marker.line);
            if (!line) continue;
            const float top = static_cast<float>(line->bounds.y) - static_cast<float>(verticalScrollOffset);
            if (top >= visibleTextArea.height || top + line->bounds.height <= 0) continue;
            if (MarkerOfLine(marker.line) != &marker) continue;         // one line, one colour
            // From the first letter to the last: not under the indentation.
            const std::string& text = lines[marker.line];
            const size_t first = text.find_first_not_of(" \t\r\n");
            size_t lineStart = 0;
            wave.markColor = marker.type == Marker::Error ? style.errorMarkerColor : style.warningMarkerColor;
            if (first != std::string::npos && LineColumnToByteOffset({marker.line, 0}, lineStart)) {
                const size_t last = text.find_last_not_of(" \t\r\n");
                for (const Rect2Df& part : GetCharacterRangeBounds(lineStart + first, last + 1 - first))
                    SpellCheckRendering::DrawSpellErrorMark(ctx, part, wave, SpellErrorKind::Misspelled);
                continue;
            }
            // An empty line, a script that ends too early: a short one where
            // the text would begin.
            SpellCheckRendering::DrawSpellErrorMark(
                ctx, Rect2Df(static_cast<float>(visibleTextArea.x), static_cast<float>(visibleTextArea.y) + top,
                             12.0f, static_cast<float>(line->bounds.height)),
                wave, SpellErrorKind::Misspelled);
        }
        ctx->PopState();
    }

    std::string UltraCanvasTextArea::GetMarkerMessageAt(int x, int y) {
        std::string messages;
        if (markers.empty() || editingMode == TextAreaEditingMode::Hex) return messages;
        // The text and the gutter beside it, not the scrollbars.
        if (x < 0 || x >= visibleTextArea.x + visibleTextArea.width) return messages;
        if (y < visibleTextArea.y || y >= visibleTextArea.y + visibleTextArea.height) return messages;
        const float contentY = static_cast<float>(y - visibleTextArea.y) + verticalScrollOffset;
        for (int i = 0; i < static_cast<int>(lineLayouts.size()); ++i) {
            const LineLayoutBase* line = GetActualLineLayout(i);
            if (!line) continue;
            if (line->bounds.y > contentY) break;
            if (contentY >= line->bounds.y + line->bounds.height) continue;
            for (const Marker& marker : markers) {
                if (marker.line != i || marker.message.empty()) continue;
                if (!messages.empty()) messages += "\n";
                messages += marker.message;
            }
            break;
        }
        return messages;
    }

    void UltraCanvasTextArea::UpdateMarkerTooltip(const UCEvent& event) {
        const std::string message = GetMarkerMessageAt(event.pointer.x, event.pointer.y);
        auto* win = GetWindow();
        if (message.empty() || !win) {
            if (markerTooltipShown) {
                UltraCanvasTooltipManager::HideTooltip();
                markerTooltipShown = false;
            }
            return;
        }
        UltraCanvasTooltipManager::UpdateAndShowTooltip(win, message, event.pointerWindow);
        markerTooltipShown = true;
    }

// ===== AUTO-COMPLETE =====

    namespace {
        // Part of a word a suggestion replaces: an identifier's characters,
        // and any codepoint beyond ASCII (a name in another script).
        bool IsCompletionWordChar(uint32_t c) {
            return c >= 0x80 || std::isalnum(static_cast<int>(c)) || c == '_' || c == '$';
        }

        // The codepoints of a UTF-8 line (a malformed byte is taken alone).
        std::vector<uint32_t> LineCodepoints(const std::string& text) {
            std::vector<uint32_t> out;
            for (size_t i = 0; i < text.size();) {
                const unsigned char b = static_cast<unsigned char>(text[i]);
                const int length = b < 0x80 ? 1 : (b >> 5) == 0x6 ? 2 : (b >> 4) == 0xE ? 3 : (b >> 3) == 0x1E ? 4 : 1;
                uint32_t c = length == 1 ? b : b & (0xFF >> (length + 1));
                for (int k = 1; k < length && i + k < text.size(); ++k)
                    c = (c << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3F);
                out.push_back(c);
                i += static_cast<size_t>(length);
            }
            return out;
        }
    } // namespace

    int UltraCanvasTextArea::AutoCompleteWordStart() const {
        if (cursorPosition.lineIndex < 0 || cursorPosition.lineIndex >= static_cast<int>(lines.size())) return -1;
        const std::vector<uint32_t> points = LineCodepoints(lines[cursorPosition.lineIndex]);
        int start = std::min(cursorPosition.columnIndex, static_cast<int>(points.size()));
        while (start > 0 && IsCompletionWordChar(points[start - 1])) --start;
        return start;
    }

    std::string UltraCanvasTextArea::GetAutoCompletePrefix() const {
        const int start = AutoCompleteWordStart();
        if (start < 0) return std::string();
        const std::string& line = lines[cursorPosition.lineIndex];
        const std::vector<uint32_t> points = LineCodepoints(line);
        // Byte offsets of the word's first codepoint and of the caret.
        size_t from = 0, to = 0, at = 0;
        for (int i = 0; i <= static_cast<int>(points.size()) && at <= line.size(); ++i) {
            if (i == start) from = at;
            if (i == cursorPosition.columnIndex) { to = at; break; }
            if (i == static_cast<int>(points.size())) { to = at; break; }
            const unsigned char b = static_cast<unsigned char>(line[at]);
            at += b < 0x80 ? 1 : (b >> 5) == 0x6 ? 2 : (b >> 4) == 0xE ? 3 : (b >> 3) == 0x1E ? 4 : 1;
        }
        return to > from ? line.substr(from, to - from) : std::string();
    }

    void UltraCanvasTextArea::ShowAutoComplete(const std::vector<std::string>& suggestions) {
        if (suggestions.empty() || isReadOnly || !GetWindow()) {
            HideAutoComplete();
            return;
        }
        const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
        if (!autoCompleteList) {
            autoCompleteModel = std::make_shared<UltraCanvasSimpleListModel>();
            autoCompleteList = std::make_shared<UltraCanvasListView>(GetIdentifier() + "_completion", 0, 0, 240, 100);
            autoCompleteList->SetModel(autoCompleteModel);
            autoCompleteList->SetShowHeader(false);
            auto delegate = std::make_shared<UltraCanvasDefaultListDelegate>();
            delegate->SetTextPadding(8);
            delegate->SetFontSize(style.fontStyle.fontSize);
            delegate->SetTextColor(theme.roles.ink);
            delegate->SetSelectedTextColor(theme.roles.ink);
            autoCompleteList->SetDelegate(delegate);
            autoCompleteList->SetSelection(std::make_shared<UltraCanvasSingleSelection>());
            ListViewStyle listStyle;
            listStyle.backgroundColor = theme.roles.raised;
            listStyle.rowHeight = static_cast<int>(std::ceil(style.fontStyle.fontSize * 1.9f));
            listStyle.selectionBackgroundColor = theme.roles.accentSoft;
            listStyle.hoverBackgroundColor = theme.roles.hover;
            autoCompleteList->SetStyle(listStyle);
            autoCompleteList->SetBorders(1, theme.roles.lineStrong);
            autoCompleteList->onItemClicked = [this](int row) { AcceptAutoCompleteRow(row); };
            autoCompleteList->onItemActivated = [this](int row) { AcceptAutoCompleteRow(row); };
            autoCompleteList->onPopupClosed = [this](ClosePopupReason) { autoCompleteOpen = false; };
        }
        autoCompleteList->SetWindow(GetWindow());
        autoCompleteItems = suggestions;
        std::vector<ListItem> rows;
        rows.reserve(suggestions.size());
        for (const std::string& suggestion : suggestions) rows.emplace_back(suggestion);
        autoCompleteModel->SetItems(rows);

        // As wide as the longest suggestion (an estimate from its length), at
        // most ten rows tall; under the caret's line, or above it near the
        // window's bottom.
        size_t longest = 0;
        for (const std::string& suggestion : suggestions) longest = std::max(longest, suggestion.size());
        const int rowHeight = autoCompleteList->GetStyle().rowHeight;
        const int width = std::clamp(static_cast<int>(longest * style.fontStyle.fontSize * 0.62f) + 24, 160, 420);
        const int height = static_cast<int>(std::min<size_t>(suggestions.size(), 10)) * rowHeight + 2;
        autoCompleteList->SetElementSize(Size2Df(static_cast<float>(width), static_cast<float>(height)));
        const Rect2Di caret = LineColumnToCursorPos(cursorPosition);
        const Point2Df origin = GetPositionInWindow();
        auto* window = GetWindow();
        int x = static_cast<int>(origin.x) + std::max(0, caret.x);
        int y = static_cast<int>(origin.y) + caret.y + std::max(caret.height, 1) + 2;
        if (y + height > static_cast<int>(window->GetHeight())) y = std::max(0, static_cast<int>(origin.y) + caret.y - height - 2);
        x = std::max(0, std::min(x, static_cast<int>(window->GetWidth()) - width));

        if (autoCompleteOpen) window->ClosePopup(*autoCompleteList);
        PopupElementSettings settings;
        settings.popupOwner = shared_from_this();
        settings.closeByEscapeKey = true;
        settings.closeByClickOutside = true;
        window->OpenPopup(Point2Di(x, y), *autoCompleteList, settings);
        autoCompleteOpen = true;
        autoCompleteList->ResetSelection();
        UCEvent down;
        down.type = UCEventType::KeyDown;
        down.virtualKey = UCKeys::Down;
        autoCompleteList->OnEvent(down);       // the first suggestion highlighted
        RequestRedraw();
    }

    void UltraCanvasTextArea::HideAutoComplete() {
        if (!autoCompleteOpen) return;
        autoCompleteOpen = false;
        if (autoCompleteList && GetWindow()) GetWindow()->ClosePopup(*autoCompleteList);
    }

    void UltraCanvasTextArea::AcceptAutoComplete() {
        if (!autoCompleteOpen || !autoCompleteList) return;
        const IListSelection* selection = autoCompleteList->GetSelection();
        const std::vector<int> rows = selection ? selection->GetSelectedRows() : std::vector<int>();
        AcceptAutoCompleteRow(rows.empty() ? 0 : rows.front());
    }

    void UltraCanvasTextArea::AcceptAutoCompleteRow(int row) {
        if (row < 0 || row >= static_cast<int>(autoCompleteItems.size())) return;
        // A copy: the edit below calls onTextChanged, which may show a new list.
        const std::string chosen = autoCompleteItems[static_cast<size_t>(row)];
        HideAutoComplete();
        const int start = AutoCompleteWordStart();
        if (start < 0) return;
        SetSelection(LineColumnIndex{cursorPosition.lineIndex, start}, cursorPosition);
        InsertText(chosen);   // one step: the word typed so far goes with it
        SetFocus(true);
        RequestRedraw();
    }

    bool UltraCanvasTextArea::HandleAutoCompleteKey(const UCEvent& event) {
        if (!autoCompleteOpen || event.type != UCEventType::KeyDown || event.ctrl || event.alt) return false;
        switch (event.virtualKey) {
            case UCKeys::Up:
            case UCKeys::Down:
            case UCKeys::PageUp:
            case UCKeys::PageDown:
                if (autoCompleteList) autoCompleteList->OnEvent(event);
                return true;
            case UCKeys::Return:
            case UCKeys::Tab:
                if (event.shift) return false;
                AcceptAutoComplete();
                return true;
            case UCKeys::Escape:
                HideAutoComplete();
                return true;
            default:
                return false;
        }
    }

// ===== BRACKET MATCHING =====

    void UltraCanvasTextArea::HighlightMatchingBrackets() {
        // Implementation placeholder
    }

    void UltraCanvasTextArea::JumpToMatchingBracket() {
        // Implementation placeholder
    }

// ===== INDENTATION =====

    void UltraCanvasTextArea::IndentSelection() {
        if (!HasSelection()) return;

        LineColumnIndex a = selectionStart, b = selectionEnd;
        if (a.lineIndex > b.lineIndex ||
            (a.lineIndex == b.lineIndex && a.columnIndex > b.columnIndex)) std::swap(a, b);
        int startLine = a.lineIndex, endLine = b.lineIndex;

        SaveState(TextEditKind::Indent);
        std::string indent(tabSize, ' ');
        for (int i = startLine; i <= endLine; ) {
            lines[i].insert(0, indent);
            InvalidateLineLayout(i);
            int added = ReshardSegment(i);
            endLine += added;
            i += 1 + added;
        }
        RebuildText();
    }

    void UltraCanvasTextArea::UnindentSelection() {
        if (!HasSelection()) return;

        LineColumnIndex a = selectionStart, b = selectionEnd;
        if (a.lineIndex > b.lineIndex ||
            (a.lineIndex == b.lineIndex && a.columnIndex > b.columnIndex)) std::swap(a, b);
        int startLine = a.lineIndex, endLine = b.lineIndex;

        SaveState(TextEditKind::Outdent);
        
        for (int i = startLine; i <= endLine; i++) {
            int spacesToRemove = 0;
            for (int j = 0; j < tabSize && j < GetLineVisibleLength(i); j++) {
                std::string ch = utf8_char_at(lines[i], j);
                if (ch == " " || ch == "\t") {
                    spacesToRemove++;
                } else {
                    break;
                }
            }
            if (spacesToRemove > 0) {
                // Leading whitespace is ASCII, so byte erase at 0 is safe
                lines[i].erase(0, spacesToRemove);
                InvalidateLineLayout(i);
            }
        }

        RebuildText();
    }

    int UltraCanvasTextArea::CalculateLineNumbersWidth(IRenderContext* ctx) {
        if (!style.showLineNumbers) return 0;

        int maxLineNumber = static_cast<int>(lines.size());

        // Count digits needed
        int digits = 1;
        int temp = maxLineNumber;
        while (temp >= 10) {
            digits++;
            temp /= 10;
        }

        // Minimum 2 digits (lines 1-99 should not produce a tiny gutter)
        digits = std::max(digits, 2);

        // Measure the width of the widest digit string at current font
        // Use '9' repeated since it's typically the widest digit
        std::string maxNumberStr(digits, '9');

        ctx->PushState();
        ctx->SetFontStyle(style.fontStyle);
        ctx->SetFontWeight(FontWeight::Normal);
        int textWidth = ctx->GetTextLineWidth(maxNumberStr);
        ctx->PopState();

        // Add padding: left margin + right margin before the separator line
        int padding = 8; // 4px left + 4px right
        return textWidth + padding;
    }

    void UltraCanvasTextArea::AutoIndentLine(int lineIndex) {
        // Implementation placeholder
    }

// ===== COMMENTS =====

    void UltraCanvasTextArea::ToggleLineComment() {
        // Implementation placeholder
    }

    void UltraCanvasTextArea::ToggleBlockComment() {
        // Implementation placeholder
    }

    int UltraCanvasTextArea::CountMatches(const std::string& searchText, bool caseSensitive) const {
        if (searchText.empty()) return 0;

        if (editingMode == TextAreaEditingMode::Hex) {
            std::string haystack(hexBuffer.begin(), hexBuffer.end());
            std::string needle = searchText;
            if (!caseSensitive) {
                std::transform(haystack.begin(), haystack.end(), haystack.begin(), ::tolower);
                std::transform(needle.begin(), needle.end(), needle.begin(), ::tolower);
            }
            int count = 0;
            size_t pos = 0;
            while ((pos = haystack.find(needle, pos)) != std::string::npos) {
                count++;
                pos += needle.size();
            }
            return count;
        }

        return static_cast<int>(utf8_find_all(textContent, searchText, caseSensitive).size());
    }

    int UltraCanvasTextArea::GetCurrentMatchIndex(const std::string& searchText, bool caseSensitive) const {
        if (searchText.empty()) return 0;

        if (editingMode == TextAreaEditingMode::Hex) {
            if (hexSelectionStart < 0 || hexSelectionEnd < 0) return 0;
            int currentPos = std::min(hexSelectionStart, hexSelectionEnd);

            std::string haystack(hexBuffer.begin(), hexBuffer.end());
            std::string needle = searchText;
            if (!caseSensitive) {
                std::transform(haystack.begin(), haystack.end(), haystack.begin(), ::tolower);
                std::transform(needle.begin(), needle.end(), needle.begin(), ::tolower);
            }
            int index = 0;
            size_t pos = 0;
            while ((pos = haystack.find(needle, pos)) != std::string::npos) {
                index++;
                if (static_cast<int>(pos) == currentPos) return index;
                pos += needle.size();
            }
            return 0;
        }

        if (!HasSelection()) return 0;

        // The current match is the one at the lesser selection endpoint.
        int currentPos = GetSelectionMinGrapheme();
        if (currentPos < 0) currentPos = 0;

        const std::vector<int> matches = utf8_find_all(textContent, searchText, caseSensitive);
        for (size_t i = 0; i < matches.size(); i++) {
            if (matches[i] == currentPos) return static_cast<int>(i) + 1;
        }
        return 0; // Current selection doesn't match any occurrence
    }

// ===== EDITING MODE SWITCHING =====

    void UltraCanvasTextArea::SetEditingMode(TextAreaEditingMode mode) {
        if (editingMode == mode) return;

        TextAreaEditingMode oldMode = editingMode;
        ClearComposition();   // the line it was composed into is laid out anew

        // Leaving hex mode: convert buffer back to text
        if (oldMode == TextAreaEditingMode::Hex && mode != TextAreaEditingMode::Hex) {
            textContent = std::string(hexBuffer.begin(), hexBuffer.end());
            lineEndingType = DetectLineEnding(textContent);
            lines = utf8_split_lines(textContent);
            if (lines.empty()) lines.push_back(std::string());

            SetCursorPosition({0, 0});
            selectionStart = LineColumnIndex::INVALID;
            selectionEnd   = LineColumnIndex::INVALID;
            hexUndoStack.clear();
            hexRedoStack.clear();
        }

        // Entering hex mode: convert text to buffer
        if (mode == TextAreaEditingMode::Hex && oldMode != TextAreaEditingMode::Hex) {
            hexBuffer.assign(textContent.begin(), textContent.end());
            hexCursorByteOffset = 0;
            hexCursorInAsciiPanel = false;
            hexCursorNibble = 0;
            hexSelectionStart = -1;
            hexSelectionEnd = -1;
            hexFirstVisibleRow = 0;
            hexUndoStack.clear();
            hexRedoStack.clear();
        }

        // Entering markdown mode: set up syntax highlighting for raw markdown
        if (mode == TextAreaEditingMode::MarkdownHybrid && oldMode != TextAreaEditingMode::MarkdownHybrid) {
            SetHighlightSyntax(true);
            if (syntaxTokenizer) {
                syntaxTokenizer->SetLanguage("Markdown");
            }
        }

        editingMode = mode;
        isNeedRecalculateVisibleArea = true;
        RequestRedraw();
    }

    // Line Layouts — all coordinates in these helpers are SCREEN coords (relative to the root
    // canvas), not widget-local or content-local. The translation chain is:
    //   screen.x = visibleTextArea.x + lineLayout.bounds.x + lineLayout.layoutShift.x
    //   screen.y = visibleTextArea.y + lineLayout.bounds.y + lineLayout.layoutShift.y
    //              - verticalScrollOffset
    // Real-line codepoints translate to layout-text codepoints via the line's `cpMap`,
    // which records every stripped block-prefix and inline-markup region.
    //   layoutCp = SourceCpToVisibleCp(cpMap, columnIndex)
    //   layoutByte = utf8_cp_to_byte(layout.GetText(), layoutCp)
    LineLayoutBase *UltraCanvasTextArea::GetLineLayoutForPos(const Point2Di& pos) {
        int contentY = pos.y - visibleTextArea.y + verticalScrollOffset;
        for (auto const& ll : lineLayouts) {
            if (!ll) continue;
            if (ll->bounds.y > contentY) break;
            if (contentY < ll->bounds.y + ll->bounds.height) return ll.get();
        }
        return nullptr;
    }

    Rect2Di UltraCanvasTextArea::LineColumnToCursorPos(const LineColumnIndex& idx) {
        if (!idx.IsValid()) {
            return Rect2Di::INVALID;
        }
        LineLayoutBase* line = GetActualLineLayout(idx.lineIndex);
        if (!line) {
            return Rect2Di::INVALID;
        }
        // make plain line for formatted line as plain line will be edited then
        // (a caret line that stays rendered has its caret in the rendered text)
        std::unique_ptr<LineLayoutBase> tmplPLainLineLayoutPtr;
        if (line->layoutType != LineLayoutType::PlainLine &&
            !(idx.lineIndex == cursorPosition.lineIndex && ShowsCaretLineRendered())) {
            tmplPLainLineLayoutPtr = MakePlainLineLayout(GetRenderContext(), idx.lineIndex);
            tmplPLainLineLayoutPtr->bounds.x = line->bounds.x;
            tmplPLainLineLayoutPtr->bounds.y = line->bounds.y;
            line = tmplPLainLineLayoutPtr.get();
        }

        if (!line || !line->layout) return Rect2Di::INVALID;

        std::string layoutText = line->layout->GetText();
        int layoutCpCount = utf8_length(layoutText);
        // After the temp-plain-line construction above, `line` has an identity
        // cpMap, so SourceCpToVisibleCp returns idx.columnIndex unchanged for in-bounds
        // queries; the rendered caret line of a selection maps through its own.
        int layoutCol = std::max(0, std::min(SourceCpToVisibleCp(line->cpMap, idx.columnIndex),
                                             layoutCpCount));
        // While composing, the caret is in the composition.
        if (!preeditText.empty() && line == currentLine.get() && compositionColumn >= 0
            && idx.lineIndex == cursorPosition.lineIndex && idx.columnIndex == cursorPosition.columnIndex) {
            layoutCol = std::min(compositionColumn + utf8_byte_to_cp(preeditText, preeditCursor), layoutCpCount);
        }
        int byteIndex = static_cast<int>(utf8_cp_to_byte(layoutText, layoutCol));

        Rect2Di cursorRect = line->layout->GetCursorPos(byteIndex).strongPos;
        cursorRect.x += visibleTextArea.x + line->bounds.x + line->layoutShift.x
                        - horizontalScrollOffset;
        cursorRect.y += visibleTextArea.y + line->bounds.y + line->layoutShift.y
                        - verticalScrollOffset;
        return cursorRect;
    }

    LineColumnIndex UltraCanvasTextArea::PosToLineColumn(const Point2Di& pos) {
        // Convert screen → content coords (pre-scroll, relative to visibleTextArea top-left).
        int contentY = pos.y - visibleTextArea.y + verticalScrollOffset;
        int contentX = pos.x - visibleTextArea.x + horizontalScrollOffset;
        auto frontSourceCp = [](LineLayoutBase* ll) {
            return ll->cpMap.empty() ? 0 : ll->cpMap.front().sourceCp;
        };
        for (int i = 0; i < (int)lineLayouts.size(); i++) {
            auto* ll = GetActualLineLayout(i);
            if (!ll) continue;
            if (ll->bounds.y > contentY) {
                // Clicked above this line but past all prior lines → snap to start of this line.
                return {i, frontSourceCp(ll)};
            }
            if (contentY >= ll->bounds.y + ll->bounds.height) continue;
            if (!ll->layout) return {i, frontSourceCp(ll)};

            // Translate to layout-local coords.
            int layoutX = contentX - (ll->bounds.x + ll->layoutShift.x);
            int layoutY = contentY - (ll->bounds.y + ll->layoutShift.y);
            auto hit = ll->layout->XYToIndex(std::max(0, layoutX), std::max(0, layoutY));

            std::string layoutText = ll->layout->GetText();
            int layoutCp = utf8_byte_to_cp(layoutText, hit.index) + hit.trailing;
            // A hit on a composition is a hit at the caret it sits at; the
            // text after it is that much further along in the layout.
            if (!preeditText.empty() && ll == currentLine.get() && compositionColumn >= 0) {
                const int preCp = utf8_length(preeditText);
                if (layoutCp >= compositionColumn + preCp) layoutCp -= preCp;
                else if (layoutCp > compositionColumn) layoutCp = compositionColumn;
                return {i, layoutCp};
            }
            return {i, VisibleCpToSourceCp(ll->cpMap, layoutCp)};
        }
        // Past the last line — land at the end of the document.
        if (!lineLayouts.empty() && lineLayouts.back()) {
            int last = (int)lineLayouts.size() - 1;
            return {last, GetLineVisibleLength(last)};
        }
        return LineColumnIndex::INVALID;
    }

    LineLayoutBase* UltraCanvasTextArea::GetActualLineLayout(int idx) {
        // The caret's own layout - only once it is laid out for the caret's
        // line: straight after the caret moved, the line's ordinary layout.
        if (currentLine && cursorPosition.lineIndex == idx && currentLineIndex == idx) {
            return currentLine.get();
        }
        if (rawBlockStart >= 0 && idx >= rawBlockStart &&
            idx - rawBlockStart < (int)rawBlockLines.size() && rawBlockLines[idx - rawBlockStart]) {
            return rawBlockLines[idx - rawBlockStart].get();
        }
        // Layouts are built through the render context, and an element that is
        // not in a window yet has none (a ScrollTo() or a cursor query straight
        // after SetText() on a detached text area). Nothing is laid out then;
        // the first Render builds the layouts.
        IRenderContext* ctx = GetRenderContext();
        if (lineLayouts.empty()) {
            if (!ctx) return nullptr;
            UpdateLineLayouts(ctx);
        }
        if (idx >= 0 && idx < (int)lineLayouts.size()) {
            if (!lineLayouts[idx]) {
                if (!ctx) return nullptr;
                UpdateLineLayouts(ctx);
            }
            return lineLayouts[idx].get();
        }
        return nullptr;
    }

    bool UltraCanvasTextArea::ShowsCaretLineRendered() const {
        if (editingMode != TextAreaEditingMode::MarkdownHybrid || isSelectingText || !preeditText.empty() ||
            !HasSelection() || selectionStart.lineIndex == selectionEnd.lineIndex) return false;
        // A line without a text layout of its own (a table row, a rule) has
        // no place for a caret: it stays source.
        const int caretLine = cursorPosition.lineIndex;
        return caretLine >= 0 && caretLine < static_cast<int>(lineLayouts.size()) &&
               lineLayouts[caretLine] && lineLayouts[caretLine]->layout;
    }

    void UltraCanvasTextArea::UpdateLineLayouts(IRenderContext* ctx) {
        // Refresh the markdown-wide index (abbreviations / footnotes / anchors / backlinks)
        // before line layouts query it. Lazy — only reruns when content changed.
        if (editingMode == TextAreaEditingMode::MarkdownHybrid && isNeedRebuildLineLayouts) {
            RebuildMarkdownIndex();
        }
        // Lines laid out for another width have their breaks in the wrong places
        // and the wrong heights: a resize (SetBounds tells only the visible area),
        // a scrollbar that came or went, a gutter that grew.
        const bool otherWidth = LinesAreAsWideAsTheArea() && lineLayoutsWidth != visibleTextArea.width;
        lineLayoutsWidth = visibleTextArea.width;
        // The lines above the view get other heights as well: the line at the
        // top of it stays there.
        if (otherWidth) RememberScrollAnchor();
        if (isNeedRebuildLineLayouts || otherWidth) {
            for (auto& ll : lineLayouts) ll.reset();
            isNeedRebuildLineLayouts = false;
        }

        ReconcileLayoutState();

        lineLayouts.resize(lines.size());

        // Pass 1: build any missing line layouts. Track contiguous table row spans so we can
        // normalize their column widths in a second pass (each table's cell widths depend on
        // the widest content across all its rows, not just one line).
        //
        // Grouping uses the RAW line text (trimmed leading `|`) rather than the cached layout
        // type. Under MarkdownHybrid, the cursor line is built as PlainLine (raw-edit mode),
        // which would otherwise split a table into two groups — one above and one below the
        // cursor — and they'd negotiate different column widths. Using raw text keeps the
        // table contiguous; NormalizeTableGroupWidths skips rows that aren't TableLineLayout.
        std::vector<std::pair<int,int>> tableSpans;   // inclusive [start, end] line indices
        int groupStart = -1;
        auto isTableRowByText = [&](int idx) -> bool {
            if (idx < 0 || idx >= (int)lines.size()) return false;
            std::string t = TrimWhitespace(GetLineContent(idx));
            return !t.empty() && t[0] == '|';
        };
        int prevLogicalLineNumber = 0;
        int currentLogicalLineNumber = 1;
        for(int i = 0; i < (int)lines.size(); i++) {
            // A line highlighted from what the line above used to leave open
            // (an edit opened or closed a /* comment */ further up) is stale.
            if (lineLayouts[i] && lineLayouts[i]->syntaxTracked &&
                lineLayouts[i]->syntaxEntry != SyntaxStateBefore(i)) {
                lineLayouts[i].reset();
            }
            if (!lineLayouts[i]) {
                lineLayouts[i] = MakeLineLayout(ctx, i);
            }
            if (prevLogicalLineNumber != currentLogicalLineNumber) {
                lineLayouts[i]->logicalLineNumber = currentLogicalLineNumber;
                prevLogicalLineNumber = currentLogicalLineNumber;
            } else {
                lineLayouts[i]->logicalLineNumber = 0;
            }
            if (LineHasNewline(i)) {
                currentLogicalLineNumber++;
            }
            bool inTable = isTableRowByText(i);
            if (inTable) {
                if (groupStart < 0) groupStart = i;
            } else if (groupStart >= 0) {
                tableSpans.push_back({groupStart, i - 1});
                groupStart = -1;
            }
        }

        if (cursorPosition.lineIndex >= 0 && !ShowsCaretLineRendered() &&
            !(isReadOnly && editingMode == TextAreaEditingMode::MarkdownHybrid)) {
            currentLine = MakePlainLineLayout(ctx, cursorPosition.lineIndex, /*withComposition=*/true);
            currentLineIndex = cursorPosition.lineIndex;
            currentLine->logicalLineNumber = lineLayouts[cursorPosition.lineIndex]->logicalLineNumber;
        } else {
            currentLine.reset();
            currentLineIndex = -1;
        }
        UpdateRawMathBlockLines(ctx);

        if (groupStart >= 0) tableSpans.push_back({groupStart, (int)lines.size() - 1});

        // Pass 2: normalize per-table column widths. Updates each cell's layout wrap width,
        // finalBounds.x / width, and the row's finalBounds.height (so Pass 3 sees correct heights).
        for (auto [s, e] : tableSpans) {
            NormalizeTableGroupWidths(s, e);
        }

        // The caret's line is laid out as its source; formatted once the tables
        // are sized, so a table row can put its cells under their columns.
        if (currentLine && editingMode == TextAreaEditingMode::MarkdownHybrid &&
            markdownStyle.styleCaretLine) {
            StyleMarkdownCaretLine(currentLine.get(), cursorPosition.lineIndex);
        }

        // Pass 3: cascade cumulative Y positions. Must run after table heights are finalized.
        int prevLineBottomPos = 0;
        for (int i = 0; i < (int)lineLayouts.size(); i++) {
            if (!lineLayouts[i]) continue;

            lineLayouts[i]->bounds.y = prevLineBottomPos;
            LineLayoutBase* actual = lineLayouts[i].get();
            if (currentLine && cursorPosition.lineIndex == i) {
                actual = currentLine.get();
            } else if (rawBlockStart >= 0 && i >= rawBlockStart &&
                       i - rawBlockStart < (int)rawBlockLines.size() && rawBlockLines[i - rawBlockStart]) {
                actual = rawBlockLines[i - rawBlockStart].get();
            }
            actual->bounds.y = prevLineBottomPos;
            prevLineBottomPos += actual->bounds.height;
        }
    }

    void UltraCanvasTextArea::UpdateRawMathBlockLines(IRenderContext* ctx) {
        rawBlockLines.clear();
        rawBlockStart = -1;
        const int cur = cursorPosition.lineIndex;
        if (!currentLine || editingMode != TextAreaEditingMode::MarkdownHybrid ||
            cur < 0 || cur >= (int)lineLayouts.size()) return;

        // Opening fence and source lines are MathBlockCollapsed, the closing fence MathBlock.
        auto mathType = [&](int k) -> int {   // 0 none, 1 collapsed, 2 closing fence
            auto* m = (k >= 0 && k < (int)lineLayouts.size())
                      ? dynamic_cast<MathBlockLayout*>(lineLayouts[k].get()) : nullptr;
            if (!m) return 0;
            return m->layoutType == LineLayoutType::MathBlock ? 2 : 1;
        };
        if (mathType(cur) == 0) return;

        // A block never starts with its closing fence, so walking up over collapsed lines
        // stops at the previous block's closing fence or at a non-math line.
        int first = cur;
        while (mathType(first - 1) == 1) first--;
        int last = cur;
        if (mathType(cur) == 1) {
            while (mathType(last + 1) == 1) last++;
            if (mathType(last + 1) == 2) last++;
        }
        if (first == last) return;

        rawBlockStart = first;
        rawBlockLines.resize(last - first + 1);
        for (int k = first; k <= last; k++) {
            if (k == cur) continue;
            auto ll = MakePlainLineLayout(ctx, k, /*withComposition=*/false);
            ll->logicalLineNumber = lineLayouts[k]->logicalLineNumber;
            rawBlockLines[k - first] = std::move(ll);
        }
    }

    void UltraCanvasTextArea::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
        bool sizeChanged = (finalRect.width != GetWidth() || finalRect.height != GetHeight());
        UltraCanvasUIElement::Arrange(finalRect, ctx);   // sets finalBounds + damage
        // Engine-driven resize doesn't call SetBounds, so refresh the visible-area cache here.
        if (sizeChanged) {
            isNeedRecalculateVisibleArea = true;
            isNeedRebuildLineLayouts = true;
        }
    }

    std::unique_ptr<LineLayoutBase> UltraCanvasTextArea::MakePlainLineLayout(IRenderContext* ctx, int lineIndex,
                                                                            bool withComposition) {
        auto ll = std::make_unique<LineLayoutBase>();
        // Content without the trailing \n — Pango must never see the line terminator,
        // or it would generate a phantom wrapped line under the segment.
        std::string txt = GetLineContent(lineIndex);
        int txtCp = utf8_length(txt);

        // The caret's line shows an input method's composition at the caret:
        // laid out with it spliced in, underlined. The source line itself is
        // untouched; the cpMap skips the composition, so every source column
        // after the caret lands past it.
        const bool composing = withComposition && !preeditText.empty()
                               && lineIndex == cursorPosition.lineIndex;
        int compositionCp = 0;
        int compositionByte = 0;
        int compositionBytes = 0;
        std::string layoutText = txt;
        if (composing) {
            compositionCp = std::clamp(cursorPosition.columnIndex, 0, txtCp);
            compositionByte = static_cast<int>(utf8_cp_to_byte(txt, compositionCp));
            compositionBytes = static_cast<int>(preeditText.size());
            layoutText.insert(static_cast<size_t>(compositionByte), preeditText);
            compositionColumn = compositionCp;
        }

        ll->layoutType = LineLayoutType::PlainLine;
        ll->layout = ctx->CreateTextLayout(layoutText, false);
        if (composing) {
            const int preCp = utf8_length(preeditText);
            // {0,0} .. {col,col} is the text before it, {col+pre,col} on the
            // text after it; the composition between maps to no source column.
            ll->cpMap = {{0, 0}};
            if (compositionCp > 0) ll->cpMap.push_back({compositionCp, compositionCp});
            ll->cpMap.push_back({compositionCp + preCp, compositionCp});
            if (compositionCp < txtCp) ll->cpMap.push_back({txtCp + preCp, txtCp});
        } else {
            // Identity cpMap: layout text is the source line verbatim, no markup stripped.
            ll->cpMap = {{0, 0}, {txtCp, txtCp}};
        }
        ll->layout->SetFontStyle(style.fontStyle);
        //ll->layout->SetLineSpacing(style.lineHeight);
        if (wordWrap && visibleTextArea.width > 0) {
            ll->layout->SetExplicitWidth(visibleTextArea.width);
            ll->layout->SetWrap(TextWrap::WrapWordChar);
        }

        auto applyTokenStyle = [&](const TokenStyle& tokenStyle, int startByte, int endByte) {
            if (startByte >= endByte) return;
            auto fgAttr = TextAttributeFactory::CreateForeground(tokenStyle.color);
            fgAttr->SetRange(startByte, endByte);
            ll->layout->InsertAttribute(std::move(fgAttr));

            if (tokenStyle.bold) {
                auto wAttr = TextAttributeFactory::CreateFontWeight(FontWeight::Bold);
                wAttr->SetRange(startByte, endByte);
                ll->layout->InsertAttribute(std::move(wAttr));
            }
            if (tokenStyle.italic) {
                auto sAttr = TextAttributeFactory::CreateFontStyle(FontSlant::Italic);
                sAttr->SetRange(startByte, endByte);
                ll->layout->InsertAttribute(std::move(sAttr));
            }
            if (tokenStyle.underline) {
                auto uAttr = TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle);
                uAttr->SetRange(startByte, endByte);
                ll->layout->InsertAttribute(std::move(uAttr));
            }
        };

        if (style.highlightSyntax && syntaxTokenizer) {
            // In Markdown mode a plain line is the raw source of one Markdown
            // line, read with the Markdown rules: it neither takes nor hands on
            // state (a fence's code lines carry theirs among themselves).
            const bool chain = editingMode == TextAreaEditingMode::PlainText;
            SyntaxLineState state = chain ? SyntaxStateBefore(lineIndex) : SyntaxLineState{};
            ll->syntaxEntry = state;
            ll->syntaxTracked = chain;
            auto tokens = syntaxTokenizer->TokenizeLine(txt, state);  // txt is already content-only
            ll->syntaxExit = state;

            int currentByte = 0;
            for (const auto& token : tokens) {
                int startByte = currentByte;
                int endByte = currentByte + static_cast<int>(token.text.size());
                const TokenStyle& tokenStyle = GetStyleForTokenType(token.type);
                if (!composing || endByte <= compositionByte) {
                    applyTokenStyle(tokenStyle, startByte, endByte);
                } else if (startByte >= compositionByte) {
                    // Past the composition: its offsets move along by its length.
                    applyTokenStyle(tokenStyle, startByte + compositionBytes, endByte + compositionBytes);
                } else {
                    // A token the composition splits keeps its style on both sides.
                    applyTokenStyle(tokenStyle, startByte, compositionByte);
                    applyTokenStyle(tokenStyle, compositionByte + compositionBytes, endByte + compositionBytes);
                }
                currentByte = endByte;
            }
        }
        // The subclass's own ranges, over the syntax colours; a composition
        // moves the ones after it along, as it does the tokens.
        for (const TextAreaLineSpan& span : GetLineSpans(lineIndex, txt)) {
            const int startByte = std::clamp(span.startByte, 0, static_cast<int>(txt.size()));
            const int endByte = std::clamp(span.endByte, startByte, static_cast<int>(txt.size()));
            if (!composing || endByte <= compositionByte) {
                applyTokenStyle(span.style, startByte, endByte);
            } else if (startByte >= compositionByte) {
                applyTokenStyle(span.style, startByte + compositionBytes, endByte + compositionBytes);
            } else {
                applyTokenStyle(span.style, startByte, compositionByte);
                applyTokenStyle(span.style, compositionByte + compositionBytes, endByte + compositionBytes);
            }
        }
        if (composing) {
            auto uAttr = TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle);
            uAttr->SetRange(compositionByte, compositionByte + compositionBytes);
            ll->layout->InsertAttribute(std::move(uAttr));
        }
        ApplyLineSearchHighlights(ll.get(), lineIndex);
        ApplyLineSelectionBackground(ll.get(), lineIndex);

        ll->bounds.width = ll->layout->GetLayoutWidth();
        ll->bounds.height = ll->layout->GetLayoutHeight();
        return ll;
    }

    void UltraCanvasTextArea::InvalidateLineSpans() {
        isNeedRebuildLineLayouts = true;
        RequestRedraw();
    }

    SyntaxLineState UltraCanvasTextArea::SyntaxStateBefore(int lineIndex) const {
        int prev = lineIndex - 1;
        if (prev < 0 || prev >= static_cast<int>(lineLayouts.size()) || !lineLayouts[prev] ||
            !lineLayouts[prev]->syntaxTracked) {
            return {};   // nothing above, or a line not highlighted with the same rules
        }
        const SyntaxLineState& exit = lineLayouts[prev]->syntaxExit;
        return LineHasNewline(prev) ? exit.AtLineBreak() : exit;
    }

    std::unique_ptr<LineLayoutBase> UltraCanvasTextArea::MakeLineLayout(IRenderContext* ctx, int lineIndex) {
        if (lineIndex < 0 || lineIndex >= (int)lines.size()) return nullptr;

        if (editingMode == TextAreaEditingMode::MarkdownHybrid) {
            auto md = MakeMarkdownLineLayout(ctx, lineIndex);
            ApplyLineSearchHighlights(md.get(), lineIndex);
            ApplyLineSelectionBackground(md.get(), lineIndex);
            return md;
        }

        // PlainText path: full-line layout with optional syntax highlighting attributes.
        return MakePlainLineLayout(ctx, lineIndex);
    }

    std::vector<UltraCanvasTextArea::HiddenCharacterMark>
    UltraCanvasTextArea::FindHiddenCharacters(LineLayoutBase* line, int lineIndex) const {
        std::vector<HiddenCharacterMark> marks;
        if (!line || !line->layout) return marks;
        // Only the layouts that hold the line's own text: a table's cells, a
        // rule, a formula or a picture have no spaces of the source to mark.
        switch (line->layoutType) {
            case LineLayoutType::PlainLine:
            case LineLayoutType::MarkDownLine:
            case LineLayoutType::Blockquote:
            case LineLayoutType::CodeblockStart:
            case LineLayoutType::CodeblockEnd:
            case LineLayoutType::CodeblockContent:
            case LineLayoutType::UnorderedListItem:
            case LineLayoutType::OrderedListItem:
                break;
            default:
                return marks;
        }

        const ITextLayout& layout = *line->layout;
        const std::string text = layout.GetText();
        const float originX = visibleTextArea.x + line->bounds.x + line->layoutShift.x - horizontalScrollOffset;
        const float originY = visibleTextArea.y + line->bounds.y + line->layoutShift.y - verticalScrollOffset;

        for (size_t i = 0; i < text.size(); i++) {
            const unsigned char b0 = static_cast<unsigned char>(text[i]);
            const unsigned char b1 = i + 1 < text.size() ? static_cast<unsigned char>(text[i + 1]) : 0;
            const unsigned char b2 = i + 2 < text.size() ? static_cast<unsigned char>(text[i + 2]) : 0;
            HiddenCharacterMark mark;
            size_t length = 1;
            if (b0 == ' ') {
                mark = {HiddenCharacterMark::Kind::Space, 0x20};
            } else if (b0 == '\t') {
                mark = {HiddenCharacterMark::Kind::Tab, 0x09};
            } else if (b0 == 0xC2 && (b1 == 0xA0 || b1 == 0xAD)) {      // U+00A0 no-break space, U+00AD soft hyphen
                mark = {b1 == 0xA0 ? HiddenCharacterMark::Kind::NoBreakSpace : HiddenCharacterMark::Kind::ZeroWidth,
                        static_cast<char32_t>(b1)};
                length = 2;
            } else if (b0 == 0xE2 && b1 == 0x80 && b2 == 0xAF) {        // U+202F narrow no-break space
                mark = {HiddenCharacterMark::Kind::NoBreakSpace, 0x202F}; length = 3;
            } else if (b0 == 0xE2 && b1 == 0x80 && b2 >= 0x8B && b2 <= 0x8D) {   // U+200B..U+200D
                mark = {HiddenCharacterMark::Kind::ZeroWidth, static_cast<char32_t>(0x2000 + (b2 - 0x80))}; length = 3;
            } else if (b0 == 0xE2 && b1 == 0x81 && b2 == 0xA0) {        // U+2060 word joiner
                mark = {HiddenCharacterMark::Kind::ZeroWidth, 0x2060}; length = 3;
            } else if (b0 == 0xEF && b1 == 0xBB && b2 == 0xBF) {        // U+FEFF byte order mark
                mark = {HiddenCharacterMark::Kind::ZeroWidth, 0xFEFF}; length = 3;
            } else if (b0 == 0xE3 && b1 == 0x80 && b2 == 0x80) {        // U+3000 ideographic space
                mark = {HiddenCharacterMark::Kind::Space, 0x3000}; length = 3;
            } else {
                continue;
            }
            // A right-to-left run reports a negative width.
            const Rect2Di pos = layout.IndexToPos(static_cast<int>(i));
            mark.bounds = Rect2Df(originX + std::min(pos.x, pos.x + pos.width), originY + pos.y,
                                  static_cast<float>(std::abs(pos.width)), static_cast<float>(pos.height));
            marks.push_back(mark);
            i += length - 1;
        }

        // The line break itself, after the line's last character. A shard of
        // a long line (no '\n') and the last line of the text have none.
        if (LineHasNewline(lineIndex)) {
            const Rect2Di end = layout.IndexToPos(static_cast<int>(text.size()));
            HiddenCharacterMark mark{HiddenCharacterMark::Kind::LineEnd, 0x0A};
            // Where the pilcrow is drawn: just after the text, about as wide as a letter.
            mark.bounds = Rect2Df(originX + end.x + 2.0f, originY + end.y,
                                  std::max(4.0f, end.height * 0.6f), static_cast<float>(end.height));
            marks.push_back(mark);
        }
        return marks;
    }

    void UltraCanvasTextArea::DrawHiddenCharacters(IRenderContext* ctx, LineLayoutBase* line, int lineIndex) {
        const std::vector<HiddenCharacterMark> marks = FindHiddenCharacters(line, lineIndex);
        if (marks.empty()) return;
        const Color& color = style.hiddenCharacterColor;

        ctx->PushState();
        ctx->SetStrokeWidth(1.0);
        for (const HiddenCharacterMark& mark : marks) {
            const double left = mark.bounds.x;
            const double width = mark.bounds.width;
            const double top = mark.bounds.y;
            const double height = mark.bounds.height;
            const double centerX = left + width / 2.0;
            // 1px lines on a pixel's centre, or they blur across two.
            const double centerY = std::floor(top + height / 2.0) + 0.5;
            const double dot = std::max(1.0, height * 0.08);

            switch (mark.kind) {
                case HiddenCharacterMark::Kind::Space:
                    ctx->DrawFilledCircle(Point2Dd(centerX, centerY), static_cast<float>(dot), color);
                    break;
                case HiddenCharacterMark::Kind::NoBreakSpace:
                    ctx->DrawFilledCircle(Point2Dd(centerX, centerY), static_cast<float>(std::max(2.5, height * 0.2)),
                                          Colors::Transparent, color, 1.0f);
                    break;
                case HiddenCharacterMark::Kind::Tab: {
                    // An arrow across the tab's whole advance.
                    const double head = std::min(height * 0.2, width / 3.0);
                    const double x0 = left + 2.0;
                    const double x1 = left + width - 2.0;
                    if (x1 <= x0) break;
                    ctx->DrawLine(Point2Dd(x0, centerY), Point2Dd(x1, centerY), color);
                    ctx->DrawLine(Point2Dd(x1 - head, centerY - head), Point2Dd(x1, centerY), color);
                    ctx->DrawLine(Point2Dd(x1 - head, centerY + head), Point2Dd(x1, centerY), color);
                    break;
                }
                case HiddenCharacterMark::Kind::ZeroWidth: {
                    // A tick with a dot on top on a narrow band, so it shows
                    // even against the stem of the letter that follows.
                    const double x = std::floor(left) + 0.5;
                    const double inset = height * 0.15;
                    ctx->DrawFilledRectangle(Rect2Dd(x - 2.0, top, 4.0, height),
                                             color.WithAlpha(static_cast<uint8_t>(color.a / 3)), 0.0f, Colors::Transparent);
                    ctx->DrawLine(Point2Dd(x, top + inset), Point2Dd(x, top + height - inset), color);
                    ctx->DrawFilledCircle(Point2Dd(x, top + inset), static_cast<float>(dot * 1.5), color);
                    break;
                }
                case HiddenCharacterMark::Kind::LineEnd:
                    ctx->SetFontStyle(style.fontStyle);
                    ctx->SetTextPaint(color);
                    ctx->SetTextVerticalAlignment(VerticalAlignment::Top);
                    ctx->DrawText("\u00B6", Point2Dd(left, top));
                    break;
            }
        }
        ctx->PopState();
    }

    // The name and code of a marked character, for its tooltip.
    static TooltipContent DescribeHiddenCharacter(char32_t codepoint, bool lineEnd, LineEndingType lineEnding) {
        auto hex = [](unsigned value, int digits) {
            char buffer[16];
            std::snprintf(buffer, sizeof(buffer), "%0*X", digits, value);
            return std::string(buffer);
        };
        TooltipContent content;
        if (lineEnd) {
            // Lines are held with '\n'; the file gets the document's line ending.
            content.AddTitle("Line end");
            content.AddRow("Type", UltraCanvasTextArea::LineEndingToString(lineEnding));
            switch (lineEnding) {
                case LineEndingType::CRLF:
                    content.AddRow("Code", "U+000D U+000A");
                    content.AddRow("UTF-8", "0D 0A");
                    break;
                case LineEndingType::CR:
                    content.AddRow("Code", "U+000D");
                    content.AddRow("UTF-8", "0D");
                    break;
                default:
                    content.AddRow("Code", "U+000A");
                    content.AddRow("UTF-8", "0A");
                    break;
            }
            return content;
        }

        const char* name = "";
        switch (codepoint) {
            case 0x0009: name = "CHARACTER TABULATION (TAB)"; break;
            case 0x0020: name = "SPACE"; break;
            case 0x00A0: name = "NO-BREAK SPACE"; break;
            case 0x00AD: name = "SOFT HYPHEN"; break;
            case 0x200B: name = "ZERO WIDTH SPACE"; break;
            case 0x200C: name = "ZERO WIDTH NON-JOINER"; break;
            case 0x200D: name = "ZERO WIDTH JOINER"; break;
            case 0x202F: name = "NARROW NO-BREAK SPACE"; break;
            case 0x2060: name = "WORD JOINER"; break;
            case 0x3000: name = "IDEOGRAPHIC SPACE"; break;
            case 0xFEFF: name = "ZERO WIDTH NO-BREAK SPACE (BYTE ORDER MARK)"; break;
            default: break;
        }
        std::string utf8;
        if (codepoint < 0x80) {
            utf8 = hex(codepoint, 2);
        } else if (codepoint < 0x800) {
            utf8 = hex(0xC0 | (codepoint >> 6), 2) + " " + hex(0x80 | (codepoint & 0x3F), 2);
        } else {
            utf8 = hex(0xE0 | (codepoint >> 12), 2) + " " + hex(0x80 | ((codepoint >> 6) & 0x3F), 2)
                   + " " + hex(0x80 | (codepoint & 0x3F), 2);
        }
        content.AddTitle(name);
        content.AddRow("Code", "U+" + hex(static_cast<unsigned>(codepoint), 4));
        content.AddRow("Decimal", std::to_string(static_cast<unsigned>(codepoint)));
        content.AddRow("UTF-8", utf8);
        return content;
    }

    bool UltraCanvasTextArea::UpdateHiddenCharacterTooltip(const UCEvent& event) {
        const HiddenCharacterMark* hit = nullptr;
        std::vector<HiddenCharacterMark> marks;
        const Point2Df pointer(static_cast<float>(event.pointer.x), static_cast<float>(event.pointer.y));
        if (showHiddenCharacters && editingMode != TextAreaEditingMode::Hex
            && visibleTextArea.Contains(pointer)) {
            const float contentY = pointer.y - visibleTextArea.y + verticalScrollOffset;
            for (int i = 0; i < static_cast<int>(lineLayouts.size()) && !hit; i++) {
                LineLayoutBase* ll = GetActualLineLayout(i);
                if (!ll) continue;
                if (ll->bounds.y > contentY) break;
                if (contentY >= ll->bounds.y + ll->bounds.height) continue;
                marks = FindHiddenCharacters(ll, i);
                // A zero-width character is found within a few pixels of it,
                // and before the letters either side of it.
                for (int pass = 0; pass < 2 && !hit; pass++) {
                    for (const HiddenCharacterMark& mark : marks) {
                        const bool zeroWidth = mark.kind == HiddenCharacterMark::Kind::ZeroWidth;
                        if (zeroWidth != (pass == 0)) continue;
                        Rect2Df area = mark.bounds;
                        if (zeroWidth) area = Rect2Df(area.x - 3.0f, area.y, area.width + 6.0f, area.height);
                        if (area.Contains(pointer)) { hit = &mark; break; }
                    }
                }
            }
        }

        auto* win = GetWindow();
        if (!hit || !win) {
            if (hiddenCharacterTooltipShown) {
                UltraCanvasTooltipManager::HideTooltip();
                hiddenCharacterTooltipShown = false;
            }
            return false;
        }
        UltraCanvasTooltipManager::UpdateAndShowTooltip(win,
            DescribeHiddenCharacter(hit->codepoint, hit->kind == HiddenCharacterMark::Kind::LineEnd, lineEndingType),
            event.pointerWindow);
        hiddenCharacterTooltipShown = true;
        return true;
    }

    void UltraCanvasTextArea::RenderLineLayout(IRenderContext *ctx, LineLayoutBase* line) {
        if (!line) return;

        // All style values sourced from markdownStyle so callers can customize via
        // SetMarkdownStyle() / GetMarkdownStyleMutable().
        const int quoteBarWidth    = markdownStyle.quoteBarWidth;
        const int quoteNestingStep = markdownStyle.quoteNestingStep;
        const int listIndentPx     = markdownStyle.listIndent;
        const Color& quoteBarColor = markdownStyle.quoteBarColor;
        const Color& codeBgColor   = markdownStyle.codeBlockBackgroundColor;
        const Color& hrColor       = markdownStyle.horizontalRuleColor;
        const Color& markerColor   = markdownStyle.bulletColor;

        // finalBounds.x/y are content-relative (top of text area, before scroll). verticalScrollOffset
        // is the pixel Y-offset into the content that corresponds to the top of visibleTextArea.
        Point2Di posOrigin{visibleTextArea.x + line->bounds.x - horizontalScrollOffset,
                              visibleTextArea.y + line->bounds.y - verticalScrollOffset};
        Point2Di layoutOrigin{posOrigin.x + line->layoutShift.x,
                              posOrigin.y + line->layoutShift.y};

        // Formulas placed in a layout ($...$) are drawn after its text at their
        // placeholder's position, on the line's baseline.
        auto drawInlineMath = [&](const LineLayoutBase* l, double ox, double oy) {
            if (!l || !l->layout) return;
            for (const auto& m : l->inlineMath) {
                if (!m.math) continue;
                const Rect2Di pos = l->layout->IndexToPos(m.byteIndex);
                m.math->Draw(ctx, ox + pos.x, oy + l->layout->IndexToBaseline(m.byteIndex));
            }
        };
        auto drawLayout = [&]() {
            if (line->layout) {
                ctx->SetCurrentPaint(style.fontColor);
                ctx->DrawTextLayout(*line->layout,
                    Point2Dd(layoutOrigin.x,
                             layoutOrigin.y));
                drawInlineMath(line, layoutOrigin.x, layoutOrigin.y);
            }
        };

        // A task list item's box; the caret's line has it as text.
        auto drawCheckbox = [&]() {
            if (!line->checkbox || !line->checkbox->drawn) return;
            const Rect2Df& box = line->checkbox->bounds;
            DrawCheckboxMark(ctx, Rect2Dd(layoutOrigin.x + box.x, layoutOrigin.y + box.y, box.width, box.height),
                             line->checkbox->checked, markdownStyle.checkboxBorderColor,
                             markdownStyle.checkboxCheckedColor, markdownStyle.checkboxCheckmarkColor);
        };

        switch (line->layoutType) {
            case LineLayoutType::PlainLine:
            case LineLayoutType::MarkDownLine: {
                drawLayout();
                return;
            }
            case LineLayoutType::HorizontalLine: {
                // Horizontal rule: draw a single line centered in the bounds.
                int centerY = posOrigin.y + line->bounds.height / 2;
                ctx->DrawLine(
                        Point2Dd(static_cast<float>(posOrigin.x),
                                 static_cast<float>(centerY)),
                        Point2Dd(static_cast<float>(posOrigin.x + line->bounds.width),
                                 static_cast<float>(centerY)),
                        hrColor);
                return;
            }
            case LineLayoutType::Blockquote: {
                auto bq = dynamic_cast<BlockquoteLayout*>(line);
                int depth = bq ? bq->quoteLevel : 1;
                for (int d = 1; d <= depth; d++) {
                    int barX = posOrigin.x + (d - 1) * quoteNestingStep;
                    ctx->DrawFilledRectangle(
                        Rect2Dd(static_cast<float>(barX),
                                static_cast<float>(posOrigin.y),
                                static_cast<float>(quoteBarWidth),
                                static_cast<float>(line->bounds.height)),
                        quoteBarColor, 0.0f, Colors::Transparent);
                }
                drawLayout();
                return;
            }
            case LineLayoutType::CodeblockStart:
            case LineLayoutType::CodeblockEnd:
            case LineLayoutType::CodeblockContent: {
                // Background always spans the full visible text area width, not just the
                // measured content width — so contiguous code rows visually merge into one
                // uniform block regardless of per-line text length.

                float borderTop = (line->layoutType == LineLayoutType::CodeblockStart) ? 1 : 0;
                float borderBottom = (line->layoutType == LineLayoutType::CodeblockEnd) ? 1 : 0;
                float y = (line->layoutType == LineLayoutType::CodeblockStart)
                        ? (posOrigin.y + line->bounds.height / 2 + 2) : posOrigin.y;
                float h = (line->layoutType == LineLayoutType::CodeblockEnd || line->layoutType == LineLayoutType::CodeblockStart)
                        ? line->bounds.height / 2 : line->bounds.height;
                ctx->SetFillPaint(codeBgColor);
                const Color& cbBorder = markdownStyle.codeBlockBorderColor;
                ctx->DrawRoundedRectangleWidthBorders(
                    Rect2Dd(visibleTextArea.x,
                            y,
                            visibleTextArea.width,
                            h),
                    true,
                    1, 1, borderTop, borderBottom,
                    cbBorder, cbBorder,
                    cbBorder, cbBorder,
                    0,0,0,0,
                    UCDashPattern::EMPTY, UCDashPattern::EMPTY,
                    UCDashPattern::EMPTY, UCDashPattern::EMPTY
                );
                if (line->layout) {
                    ctx->SetCurrentPaint(markdownStyle.codeTextColor);
                    ctx->DrawTextLayout(*line->layout, layoutOrigin);
                }
                return;
            }
            case LineLayoutType::UnorderedListItem: {
                auto ul = dynamic_cast<UnorderedListItemLayout*>(line);
                int depth = ul ? ul->listDepth : 1;
                const auto& bullets = markdownStyle.nestedBulletCharacters;
                int bulletIdx = std::min(std::max(depth - 1, 0),
                                         static_cast<int>(bullets.size()) - 1);
                const std::string& bullet = bullets[bulletIdx];
                int markerX = posOrigin.x + (depth - 1) * listIndentPx;
                if (line->checkbox) {
                    drawCheckbox();
                    drawLayout();
                    return;
                }
                const Point2Dd markerPos(static_cast<float>(markerX), static_cast<float>(posOrigin.y));
                // The standard bullets are drawn: the bundled UI font has no
                // "◦" or "▪", which showed as hex boxes where no fallback font
                // has them either. Any other bullet string is drawn as text.
                if (!DrawBulletMark(ctx, bullet, markerPos, style.fontStyle, markerColor)) {
                    ctx->PushState();
                    ctx->SetFontStyle(style.fontStyle);
                    ctx->SetTextPaint(markerColor);
                    ctx->DrawText(bullet, markerPos);
                    ctx->PopState();
                }
                drawLayout();
                return;
            }
            case LineLayoutType::OrderedListItem: {
                auto ol = dynamic_cast<OrderedListItemLayout*>(line);
                int number = ol ? ol->orderedItemNumber : 1;
                int depth = ol ? ol->listDepth : 1;
                std::string numStr = std::to_string(number) + ".";
                int markerX = posOrigin.x + (depth - 1) * listIndentPx;
                ctx->PushState();
                ctx->SetFontStyle(style.fontStyle);
                ctx->SetTextPaint(markerColor);
                ctx->DrawText(numStr, Point2Dd(static_cast<float>(markerX),
                                               static_cast<float>(posOrigin.y)));
                ctx->PopState();
                drawCheckbox();
                drawLayout();
                return;
            }
            case LineLayoutType::TableHederRow:
            case LineLayoutType::TableSeparatorRow:
            case LineLayoutType::TableRow: {
                auto tbl = dynamic_cast<TableLineLayout*>(line);
                if (!tbl) {
                    drawLayout(); return;
                }
                const Color& tableBorderColor = markdownStyle.tableBorderColor;
                const Color& tableHeaderBg    = markdownStyle.tableHeaderBackground;
                // Every rule of the grid is one pixel wide in the border colour,
                // drawn on a pixel centre (x + 0.5) so it covers exactly one column
                // or row of pixels: on a whole coordinate a 1 px line smears over
                // two at half strength and the header fill no longer meets it.
                const double rowTop    = static_cast<double>(posOrigin.y);
                const double rowBottom = rowTop + static_cast<double>(tbl->bounds.height);
                const double rowLeft   = static_cast<double>(posOrigin.x);
                const double rowRight  = rowLeft + static_cast<double>(tbl->bounds.width);
                ctx->PushState();
                ctx->SetStrokeWidth(1.0f);
                auto hRule = [&](double y) {
                    ctx->DrawLine(Point2Dd(rowLeft, y + 0.5), Point2Dd(rowRight, y + 0.5),
                                  tableBorderColor);
                };

                // Header row background: the whole row, so it meets the rule
                // under it (the separator row's top edge) and the dividers.
                if (line->layoutType == LineLayoutType::TableHederRow) {
                    ctx->SetFillPaint(tableHeaderBg);
                    ctx->FillRectangle(Rect2Dd(rowLeft, rowTop,
                                               static_cast<double>(tbl->bounds.width),
                                               static_cast<double>(tbl->bounds.height)));
                }

                if (line->layoutType == LineLayoutType::TableSeparatorRow) {
                    // The rule under the header sits at the top of the separator
                    // row, against the header's fill, not in the middle of it.
                    hRule(rowTop);
                } else {
                    // Render each cell at its layout-local origin.
                    for (const auto& cell : tbl->cellsLayouts) {
                        if (!cell || !cell->layout) continue;
                        ctx->SetCurrentPaint(style.fontColor);
                        ctx->DrawTextLayout(*cell->layout,
                            Point2Dd(static_cast<float>(posOrigin.x + cell->bounds.x),
                                     static_cast<float>(posOrigin.y + cell->bounds.y)));
                        drawInlineMath(cell.get(), posOrigin.x + cell->bounds.x, posOrigin.y + cell->bounds.y);
                    }
                }

                // Vertical dividers between columns. Each cell's right edge (in layout-local
                // coords) is `cell->bounds.x + cell->bounds.width + cellPadding`; we place a
                // divider there for every cell except the last.
                const int cellPadding = static_cast<int>(markdownStyle.tableCellPadding);
                for (size_t c = 0; c + 1 < tbl->cellsLayouts.size(); c++) {
                    const auto& cell = tbl->cellsLayouts[c];
                    if (!cell) continue;
                    const double bx = static_cast<double>(
                            posOrigin.x + static_cast<int>(cell->bounds.x + cell->bounds.width) + cellPadding) - 0.5;
                    ctx->DrawLine(Point2Dd(bx, rowTop), Point2Dd(bx, rowBottom), tableBorderColor);
                }
                if (line->layoutType != LineLayoutType::TableSeparatorRow && tbl->lastTableRow) {
                    hRule(rowBottom - 1.0);
                }
                ctx->PopState();
                return;
            }
            case LineLayoutType::MathBlockCollapsed:
                return;   // zero height; the closing fence draws the block
            case LineLayoutType::MathBlock: {
                auto* ml = dynamic_cast<MathBlockLayout*>(line);
                if (!ml || !ml->math) return;
                // Centre in the text area as it is now (the block was built before the
                // visible area was known when the document was first laid out).
                const float avail = std::max(0.f, visibleTextArea.width - 2 * line->layoutShift.x);
                const double x = layoutOrigin.x + std::max(0.f, (avail - ml->mathWidth) / 2.f);
                ml->math->Draw(ctx, x, layoutOrigin.y + ml->math->GetAscent());
                return;
            }
            case LineLayoutType::MarkdownImage: {
                // Block image (layout == nullptr). Draw the decoded bitmap at the layout origin
                // (which already includes the indent + padding via layoutShift), or a placeholder
                // box with the alt text / url when the image is missing, invalid, or remote.
                auto* il = dynamic_cast<ImageLineLayout*>(line);
                if (!il) { drawLayout(); return; }
                drawCheckbox();
                Rect2Dd dst(static_cast<double>(layoutOrigin.x),
                            static_cast<double>(layoutOrigin.y),
                            static_cast<double>(line->bounds.width  - 2 * style.textPadding),
                            static_cast<double>(line->bounds.height - 2 * il->layoutShift.y));
                if (il->isValid) {
                    ctx->DrawImage(il->resolvedPath, dst, ImageFitMode::Contain);
                } else {
                    ctx->DrawFilledRectangle(dst, markdownStyle.imagePlaceholderBackground,
                                             1.0f, markdownStyle.imagePlaceholderBorderColor);
                    std::string label = !il->altText.empty()
                            ? il->altText
                            : ((il->isRemote ? std::string("Remote image: ")
                                             : std::string("Missing image: "))
                               + il->sourceUrl);
                    ctx->PushState();
                    ctx->SetFontStyle(style.fontStyle);
                    ctx->SetTextPaint(markdownStyle.imagePlaceholderTextColor);
                    float tw = static_cast<float>(ctx->GetTextLineWidth(label));
                    float tx = static_cast<float>(dst.x) +
                               std::max(0.0f, (static_cast<float>(dst.width) - tw) / 2.0f);
                    // A single line centred in the box: on its capitals, as every
                    // other single-line label in the framework is.
                    float ty = static_cast<float>(ctx->TextTopCentredOnCaps(dst, style.fontStyle));
                    ctx->DrawText(label, Point2Dd(tx, ty));
                    ctx->PopState();
                }
                return;
            }
            case LineLayoutType::DefinitionTerm:
            case LineLayoutType::DefinitionContinuation:
                // Definition term / continuation share the paragraph render path. The term has
                // a bold-weight attribute applied at build time; the continuation uses layoutShift
                // for its indent. No additional decoration needed.
                drawLayout();
                return;
        }
    }

    void UltraCanvasTextArea::SetFontFamily(const std::string &family) {
        style.fontStyle.fontFamily = family;
        isNeedRecalculateVisibleArea = true;
        isNeedRebuildLineLayouts = true;
        RequestRedraw();
    }

    void UltraCanvasTextArea::SetFont(const std::string &family, float size) {
        RememberScrollAnchor();
        style.fontStyle.fontFamily = family,
        style.fontStyle.fontSize = size;
        isNeedRecalculateVisibleArea = true;
        isNeedRebuildLineLayouts = true;
        RequestRedraw();
    }

    void UltraCanvasTextArea::SetFontSize(float size) {
        RememberScrollAnchor();
        style.fontStyle.fontSize = size;
        isNeedRecalculateVisibleArea = true;
        isNeedRebuildLineLayouts = true;
        RequestRedraw();
    }

    void UltraCanvasTextArea::SetTextColor(const Color &color) {
        style.fontColor = color;
        isNeedRecalculateVisibleArea = true;
        isNeedRebuildLineLayouts = true;
        RequestRedraw();
    }

    void UltraCanvasTextArea::ApplyTheme(const UltraCanvasTheme& theme) {
        // the token colours of the light or dark preset, the surfaces and
        // ink from the roles
        if (theme.dark) ApplyDarkTheme(); else ApplyLightTheme();
        const ThemeRoles& r = theme.roles;
        backgroundColor = r.well;
        style.fontColor = r.ink;
        style.borderColor = r.lineStrong;
        style.currentLineColor = r.hover;
        style.lineNumbersColor = r.inkFaint;
        style.lineNumbersBackgroundColor = r.panel;
        style.selectionColor = r.accent.WithAlpha(100);
        style.cursorColor = r.ink;
        style.placeholderColor = r.inkFaint;
        style.hiddenCharacterColor = r.inkFaint;
        style.scrollbarTrackColor = r.panel;
        style.scrollbarColor = r.lineStrong;
        style.tokenStyles.defaultStyle.color = r.ink;
        style.tokenStyles.punctuationStyle.color = r.ink;
        markdownStyle.checkboxBorderColor = r.lineStrong;
        markdownStyle.checkboxCheckedColor = r.accent;
        markdownStyle.checkboxCheckmarkColor = r.onAccent;
        RequestRedraw();
    }
} // namespace UltraCanvas
