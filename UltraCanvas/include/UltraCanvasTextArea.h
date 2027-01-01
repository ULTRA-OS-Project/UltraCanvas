// UltraCanvasTextArea.h
// Advanced text area component with syntax highlighting and full UTF-8 support
// Version: 3.33.0 - the scrollbars are the theme's (TextAreaStyle::scrollbarStyle for the two colours, the width,
//                  the radius and the inset): stronger under the pointer, a click on the track turns a page
// Version: 3.32.0 - OnWheelTravel: a wheel event's measured travel scrolls the text
// Version: 3.31.1 - lineLayoutsWidth (was tablesLaidOutWidth): every line, not only a table, is laid out
//                  again when the area has another width than it was laid out for
// Version: 3.31.0 - Markdown task lists show real checkboxes that a click ticks (ToggleMarkdownCheckbox,
//                  MarkdownHybridStyle::checkbox...); ToggleMarkdownInlineFormat /
//                  HasMarkdownInlineFormat: bold, italic, strike-through, super- and subscript of the
//                  selection or the word at the caret switched on and off; ToggleMarkdownCodeBlock;
//                  InsertTextAroundSelection; formats inside one another are shown
// Version: 3.30.0 - ToggleMarkdownLineFormat / HasMarkdownLineFormat: lists, quotes and headings of
//                  the selected lines switched on and off (ApplyMarkdownLinePrefix only ever adds);
//                  in Markdown mode a selection over several lines shows the caret's line rendered
//                  like the others
// Version: 3.29.0 - SetAccessibleValueText: assistive technology and scripts replace the text
// Version: 3.28.0 - error and warning markers show: a wavy line, a bar beside the line number, the
//                  message as a tooltip (GetMarkerMessageAt, TextAreaStyle::errorMarkerColor /
//                  warningMarkerColor)
// Version: 3.27.0 - a misspelled word is corrected once it has been typed (SetAutoCorrectEnabled, with
//                 UltraCanvasSpellChecker's SpellAutoCorrectOptions); F7 opens the suggestions at a
//                 misspelled word (OpenSpellSuggestions), the context-menu key and Shift+F10 the
//                 context menu at the caret (OpenContextMenuAtCaret); a correction leaves the caret
//                 and the view where they were
// Version: 3.26.0 - an edit menu (Cut, Copy, Paste, Select All) at a right-click or where a finger rests on
//                 an editable area nobody else has a menu for (ShowEditContextMenu, SetEditContextMenu);
//                 a finger on the selection keeps it until it lifts
// Version: 3.25.0 - 2026-12-07 - one action is one undo step (typing over a selection, Replace, a spelling
//                  correction were two or three); typing and deleting join into a step per word; each
//                  step knows its kind and text: GetUndoSteps / GetRedoSteps, Undo(n) / Redo(n);
//                  Undo / Redo report the caret where they put it (onCursorPositionChanged)
// Version: 3.24.0 - 2026-12-05 - ApplyDarkTheme and ApplyTheme colour punctuation, assembly and
//                 registers: left at TokenStyle's black, ',' ';' '?' ':' vanished on a dark ground;
//                 ApplyLightTheme puts them and the default colour back after the dark preset
// Version: 3.23.1 - AppendText records no undo step (a full copy of the text per line appended,
//                  up to 100, in a build log) and drops the history the append made wrong
// Version: 3.23.0 - accessibility: a Markdown area reads as rendered, with headings, list items and
//                  misspelled words as attributes; a text change is told at the end of the frame
// Version: 3.22.0 - accessibility: role TextArea, named by SetAccessibleName() or the placeholder;
//                  IAccessibleText gives a screen reader the text, caret, selection, character
//                  boxes and laid-out lines (none in hex mode), and it hears them change
// Version: 3.21.0 - a finger's drag scrolls the text (CanScrollByTouch / ScrollByTouch)
// Version: 3.20.0 - MarkdownHybridStyle::styleCaretLine / markupColor: the caret's line is
//                 formatted like the rendered lines, its markup dimmed, a table row's
//                 cells under their columns (StyleMarkdownCaretLine)
// Version: 3.19.2 - a selection shows over rendered Markdown: in table cells (GetLineSelectionRange)
//                 and as a tint over a rule, a picture or a formula (DrawBlockSelection);
//                 the empty ApplySelectionAttributes / ClearSelectionAttributes are removed
// Version: 3.19.1 - a click is hit-tested against the line it lands on when the caret
//                 moved there before the next frame (currentLineIndex)
// Version: 3.19.0 - GetLineSpans: a subclass styles ranges of a plain line (colour,
//                 bold, italic, underline) - a mail reader's links, say;
//                 InvalidateLineSpans lays the lines out again when they change
// Version: 3.18.2 - tablesLaidOutWidth: tables are sized again once the visible width is known
// Version: 3.18.1 - a font change keeps the top line in view and the scroll offset inside the content
// Version: 3.18.0 - the SetStyle rule and the constructor tail of an area that follows by default
// Version: 3.17.0 - a read-only or display-only area opens a Copy / Select All menu on a
//                 right-click (ShowReadOnlyContextMenu, SetReadOnlyContextMenu)
// Version: 3.16.0 - SetShowHiddenCharacters: spaces, tabs, no-break and zero-width
//                 characters and line ends drawn as faint marks (hiddenCharacterColor),
//                 their name and code in a tooltip over each. HandleMarkdownHover takes the
//                 event, so its tooltips are placed in window coordinates (they were
//                 drawn up and left of the pointer by the element's offset in the window)
// Version: 3.15.0 - auto-completion: ShowAutoComplete opens a list of suggestions at the
//                 caret (it was a placeholder); IsAutoCompleteOpen, GetAutoCompletePrefix
// Version: 3.14.0 - every search match is marked in the text views and on the scrollbar
//                 (searchHighlightColor, HighlightMatches(text, caseSensitive))
// Version: 3.13.0 - MarkdownHeadingSlug: GitHub-style heading anchors in markdown mode
// Version: 3.12.0 - onFocusGained / onFocusLost, as the text input has them
// Version: 3.11.0 - ApplyTheme: the light or dark preset, the surfaces and ink from the theme roles
// Version: 3.10.0 - an input method's composition is drawn in the caret's line,
//                 underlined, instead of in the input method's own window
//                 (DrawsTextComposition, GetCompositionText)
// Version: 3.9.2 - SetCursorPosition(pos, true) extends the selection from its anchor
//                 (the flag was ignored); GetCursorPosition() is const
// Version: 3.9.1 - TextAreaStyle: scrollbarWidth, scrollbarCornerRadius, scrollbarThumbInset
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#pragma once

#include "UltraCanvasUI.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasInlineMath.h"
#include "UltraCanvasMarkdownInlineFormat.h"
#include "UltraCanvasMarkdownLineFormat.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasScrollbarPainter.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasSyntaxLineState.h"
#include "UltraCanvasTimer.h"
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <set>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <chrono>
#include <atomic>
#include <cstdint>
#include <unordered_map>

namespace UltraCanvas {

    // Forward declarations
    class SyntaxTokenizer;
    enum class TokenType;
    // The built-in image-click action opens the shared lightbox viewer
    // (UltraCanvasImageViewer, defined in UltraCanvasImageViewer.h). Held by
    // shared_ptr so a forward declaration suffices here.
    class UltraCanvasImageViewer;
    // The auto-completion list (UltraCanvasListView.h, UltraCanvasListModel.h).
    class UltraCanvasListView;
    class UltraCanvasSimpleListModel;

    // ===== HIT RECT FOR CLICKABLE ELEMENTS =====
    // Tracks clickable regions for links and images
    struct MarkdownHitRect {
        Rect2Di bounds;
        std::string url;
        std::string altText;
        bool isImage = false;
        bool isAbbreviation = false;
        bool isFootnote = false;
        bool isAnchorReturn = false;   // ↩ return icon on {#id} headings — scrolls back to jump source
    };

    // The checkbox of a task list item ("- [ ] text"): a drawn box, or in the caret's line,
    // which shows its source, the "[ ]" itself.
    struct MarkdownCheckboxMark {
        Rect2Df bounds;                 // in layout coordinates, as MarkdownHitRect's; left of the text
        bool checked = false;
        bool drawn = true;              // false: the "[ ]" is part of the layout's text
    };

    // A formula typeset by the LaTeX module and placed inline in a text layout: the layout
    // holds a U+FFFC placeholder at `byteIndex` whose shape attribute reserves the formula's
    // box; after the text is drawn the formula is drawn at the placeholder's baseline
    // (IndexToPos().x, IndexToBaseline()). See UltraCanvasInlineMath.h.
    struct MarkdownInlineMath {
        int byteIndex = 0;              // of the placeholder in the layout's text
        float ascent = 0.f;
        std::shared_ptr<UltraCanvasInlineMath> math;
    };

// Syntax highlighting mode
    struct TokenStyle {
        Color color = Color(0, 0, 0);
        bool bold = false;
        bool italic = false;
        bool underline = false;

        TokenStyle() = default;

        TokenStyle(const Color &c, bool b = false, bool i = false, bool u = false)
                : color(c), bold(b), italic(i), underline(u) {}
    };

    // A range of a plain line drawn in a style of its own (GetLineSpans):
    // [startByte, endByte) of the line's text, without its line end.
    struct TextAreaLineSpan {
        int startByte = 0;
        int endByte = 0;
        TokenStyle style;
    };


// ===== MARKDOWN HYBRID STYLE CONFIGURATION =====
// Configurable styling for markdown rendering within TextArea.
// Mirrors relevant properties from MarkdownStyle in UltraCanvasMarkdown.h.
    struct MarkdownHybridStyle {
        // Header colors per level (H1-H6)
        std::array<Color, 6> headerColors = {
                Color(20, 20, 20), Color(30, 30, 30), Color(40, 40, 40),
                Color(50, 50, 50), Color(60, 60, 60), Color(70, 70, 70)
        };

        // Header font size multipliers (relative to base font size)
        std::array<float, 6> headerSizeMultipliers = {1.8f, 1.5f, 1.3f, 1.2f, 1.1f, 1.0f};

        // The line holding the caret is shown as its source, so every character
        // can be edited where it stands. With styleCaretLine it is formatted as
        // the rendered lines are - a heading at its size, bold, italic, code and
        // links in their style, a table's cells in their columns - and the
        // markup that formatting comes from (#, **, `, [](url), |) is drawn in
        // markupColor. Off, the line is plain source in the syntax colours.
        bool styleCaretLine = true;
        Color markupColor = Color(165, 165, 165);

        // Code styling
        Color codeTextColor = Color(200, 50, 50);
        Color codeBackgroundColor = Color(245, 245, 245);
        Color codeBlockBackgroundColor = Color(248, 248, 248);
        Color codeBlockBorderColor = Color(120, 120, 120);
        Color codeBlockTextColor = Color(50, 50, 50);       // Default text color inside code blocks
        Color codeBlockCommentColor = Color(106, 153, 85);   // Green for comments in code blocks
        Color codeBlockKeywordColor = Color(0, 0, 200);      // Blue for keywords in code blocks
        Color codeBlockStringColor = Color(163, 21, 21);     // Red for strings in code blocks
        Color codeBlockNumberColor = Color(9, 134, 88);      // Green for numbers in code blocks
        // Small label rendered inside a fenced code block's top edge (e.g. "cpp", "python")
        Color codeBlockLanguageLabelColor = Color(100, 100, 100);
        std::string codeFont = "Courier New";

        // Link styling
        Color linkColor = Color(0, 102, 204);
        Color linkHoverColor = Color(0, 80, 160);
        bool linkUnderline = true;

        // List styling
        int listIndent = 20;
        std::string bulletCharacter = "\xe2\x80\xa2"; // UTF-8 bullet • (kept for compatibility)
        // Nested bullet characters per nesting level (0=•, 1=◦, 2=▪, deeper levels repeat ▪).
        // These three are drawn as shapes (the bundled UI font has no ◦ or ▪);
        // any other string is drawn as text.
        std::array<std::string, 3> nestedBulletCharacters = {
            "\xe2\x80\xa2",         // level 0: • (U+2022 BULLET)
            "\xe2\x97\xa6",         // level 1: ◦ (U+25E6 WHITE BULLET)
            "\xe2\x96\xaa"          // level 2: ▪ (U+25AA BLACK SMALL SQUARE)
        };
        Color bulletColor = Color(80, 80, 80);

        // Quote styling
        Color quoteBarColor = Color(200, 200, 200);
        Color quoteBackgroundColor = Color(250, 250, 250);
        Color quoteTextColor = Color(100, 100, 100);
        int quoteBarWidth = 3;          // Thin bar — matches reference visual
        int quoteBarGap = 10;           // Gap between bar and text (new)
        int quoteIndent = 26;           // Total indent from bar left edge to text
        int quoteNestingStep = 20;      // Horizontal step per nesting level

        // Horizontal rule
        Color horizontalRuleColor = Color(200, 200, 200);
        float horizontalRuleHeight = 2.0f;
        // Vertical inset for block backgrounds (code blocks, blockquotes)
        // Top border starts this many pixels lower on the first line of a block,
        // bottom border ends this many pixels earlier on the last line.
        int blockVerticalInset = 5;

        // Table styling
        Color tableBorderColor = Color(200, 200, 200);
        Color tableHeaderBackground = Color(240, 240, 240);
        float tableCellPadding = 4.0f;

        // Strikethrough
        Color strikethroughColor = Color(120, 120, 120);

        // Highlight
        Color highlightBackground = Color(255, 255, 0, 100);

        // Abbreviation styling
        Color abbreviationBackground = Color(230, 230, 230, 120);
        Color abbreviationUnderlineColor = Color(150, 150, 150);
        float abbreviationUnderlineDashLength = 2.0f;
        float abbreviationUnderlineGapLength = 2.0f;

        // Footnote reference styling
        Color footnoteRefColor = Color(0, 102, 204);

        // Task list checkbox
        Color checkboxBorderColor = Color(130, 130, 130);
        Color checkboxCheckedColor = Color(0, 120, 215);
        Color checkboxCheckmarkColor = Color(255, 255, 255);
        int checkboxSize = 12;          // in pixels beside 12-point text; follows the font size

        // Image placeholder
        Color imagePlaceholderBackground = Color(230, 230, 240);
        Color imagePlaceholderBorderColor = Color(180, 180, 200);
        Color imagePlaceholderTextColor = Color(100, 100, 140);

        // Math formula styling
        Color mathTextColor = Color(0, 120, 60);
        Color mathBackgroundColor = Color(240, 248, 240, 180);

        static MarkdownHybridStyle Default() {
            return MarkdownHybridStyle();
        }

        static MarkdownHybridStyle DarkMode() {
            MarkdownHybridStyle s;
            s.headerColors = {
                    Color(240, 240, 240), Color(220, 220, 240), Color(200, 200, 220),
                    Color(190, 190, 210), Color(180, 180, 200), Color(170, 170, 190)
            };
            s.codeTextColor = Color(255, 150, 150);
            s.codeBackgroundColor = Color(50, 50, 50);
            s.codeBlockBackgroundColor = Color(40, 40, 40);
            s.codeBlockBorderColor = Color(80, 80, 80);
            s.codeBlockTextColor = Color(210, 210, 210);
            s.codeBlockCommentColor = Color(106, 153, 85);
            s.codeBlockKeywordColor = Color(86, 156, 214);
            s.codeBlockStringColor = Color(206, 145, 120);
            s.codeBlockNumberColor = Color(181, 206, 168);
            s.codeBlockLanguageLabelColor = Color(160, 160, 160);
            s.linkColor = Color(100, 180, 255);
            s.linkHoverColor = Color(150, 200, 255);
            s.quoteBarColor = Color(100, 100, 100);
            s.quoteBackgroundColor = Color(40, 40, 40);
            s.quoteTextColor = Color(170, 170, 170);
            s.horizontalRuleColor = Color(100, 100, 100);
            s.tableBorderColor = Color(80, 80, 80);
            s.tableHeaderBackground = Color(50, 50, 50);
            s.strikethroughColor = Color(170, 170, 170);
            s.highlightBackground = Color(100, 100, 0, 100);
            s.bulletColor = Color(170, 170, 170);
            s.checkboxBorderColor = Color(120, 120, 120);
            s.imagePlaceholderBackground = Color(50, 50, 60);
            s.imagePlaceholderBorderColor = Color(80, 80, 100);
            s.imagePlaceholderTextColor = Color(140, 140, 170);
            s.mathTextColor = Color(100, 220, 140);
            s.mathBackgroundColor = Color(30, 50, 35, 150);
            s.abbreviationBackground = Color(70, 70, 80, 120);
            s.abbreviationUnderlineColor = Color(140, 140, 160);
            s.footnoteRefColor = Color(100, 180, 255);
            s.markupColor = Color(115, 115, 115);
            s.nestedBulletCharacters = {
                "\xe2\x80\xa2",     // level 0: •
                "\xe2\x97\xa6",     // level 1: ◦
                "\xe2\x96\xaa"      // level 2: ▪
            };
            return s;
        }
    };


// Text area style structure
    struct TextAreaStyle {
        // Font properties
        FontStyle fontStyle;
        FontStyle fixedFontStyle;
        float lineHeight;
        Color fontColor;

        // Background and borders
        Color backgroundColor;
        Color borderColor;
        float textPadding;

        // Selection and cursor
        Color selectionColor;
        Color currentLineHighlightColor;
        Color cursorColor;
        // Background of every search match (HighlightMatches); the current
        // match is the selection, painted over it in selectionColor.
        Color searchHighlightColor = Color(255, 200, 0, 110);

        // Placeholder hint shown when the document is empty
        Color placeholderColor = Color(150, 150, 150, 255);

        // The wavy line and the gutter bar of AddErrorMarker / AddWarningMarker
        Color errorMarkerColor = Color(220, 38, 38, 255);
        Color warningMarkerColor = Color(234, 138, 0, 255);

        // Marks drawn over spaces, tabs and line ends (SetShowHiddenCharacters)
        Color hiddenCharacterColor = Color(150, 150, 150, 200);

        // Line numbers
        bool showLineNumbers;
        Color lineNumbersColor;
        Color lineNumbersBackgroundColor;

        // Current line highlighting
        Color currentLineColor;

        // Syntax highlighting mode
        bool highlightSyntax;

        // The bars beside and below the text
        ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::Default());

        // Syntax highlighting colors
        struct TokenStyles {
            TokenStyle keywordStyle;
            TokenStyle typeStyle;
            TokenStyle functionStyle;
            TokenStyle numberStyle;
            TokenStyle stringStyle;
            TokenStyle characterStyle;
            TokenStyle commentStyle;
            TokenStyle operatorStyle;
            TokenStyle punctuationStyle;
            TokenStyle preprocessorStyle;
            TokenStyle constantStyle;
            TokenStyle identifierStyle;
            TokenStyle builtinStyle;
            TokenStyle assemblyStyle;
            TokenStyle registerStyle;
            TokenStyle defaultStyle;
        } tokenStyles;
    };

// Line ending type
    enum class LineEndingType {
        LF,     // Unix/macOS (\n)
        CRLF,   // Windows (\r\n)
        CR      // Classic Mac OS (\r)
    };

// Editing mode for text area (mutually exclusive)
    enum class TextAreaEditingMode {
        PlainText,      // Default text editing (with optional syntax highlighting)
        MarkdownHybrid, // Hybrid markdown rendering
        Hex             // Hex editor mode
    };

    // line layouts
    struct LineColumnIndex {
        int lineIndex = -1; // line index in lineLayout/lines vectors
        int columnIndex = -1; // codepoint index in line, should point to real line position not layout text position.
        bool IsValid() const {
            return (lineIndex >=0 && columnIndex >= 0);
        }
        static LineColumnIndex const INVALID;
    };
    constexpr LineColumnIndex const LineColumnIndex::INVALID = {-1, -1};

    enum LineLayoutType {
        PlainLine,
        MarkDownLine,
        HorizontalLine,
        Blockquote,
        CodeblockStart,
        CodeblockEnd,
        CodeblockContent,
        UnorderedListItem,
        OrderedListItem,
        DefinitionTerm,
        DefinitionContinuation,
        TableHederRow,
        TableSeparatorRow,
        TableRow,
        MarkdownImage,  // image-only line: custom-drawn decoded bitmap (layout == nullptr)
        MathBlock,          // closing $$ of a display-math block: draws the whole formula (layout == nullptr)
        MathBlockCollapsed  // opening $$ and the source lines of a block: zero height in rendered form
    };

    // Maps one contiguous visible-text segment back to its source-line position.
    // Each entry: at visible codepoint `visibleCp`, the source-line codepoint is `sourceCp`.
    // Inside a segment both indices advance in lockstep; a new entry starts after `sourceCp`
    // jumps over a stripped block prefix or inline-markup run.
    // The vector is sorted strictly ascending on `visibleCp`, has at least one entry
    // `{0, blockPrefixCp}`, and ends with a sentinel `{visibleCpCount, sourceCpCount}` so
    // range queries need no special-case for the last segment.
    struct CpRun {
        int visibleCp = 0;
        int sourceCp  = 0;
    };

    // Visible/layout codepoint → source-line codepoint. Always well-defined; the visible-cp
    // axis has no stripped regions. See LineLayoutBase::cpMap and the CpRun comment
    // above for the mapping invariant.
    inline int VisibleCpToSourceCp(const std::vector<CpRun>& cpMap, int visibleCp) {
        if (cpMap.empty()) return visibleCp;
        auto it = std::upper_bound(cpMap.begin(), cpMap.end(), visibleCp,
            [](int v, const CpRun& r) { return v < r.visibleCp; });
        if (it == cpMap.begin()) return cpMap.front().sourceCp;
        --it;
        return it->sourceCp + (visibleCp - it->visibleCp);
    }

    // Source-line codepoint → visible/layout codepoint. If `sourceCp` falls strictly inside
    // a stripped region (between two segments), the result is snapped to the start of the
    // next visible segment when `snapForward = true` (default), or to the end of the
    // previous one when `snapForward = false`. Pass `false` for selection-end so a
    // selection that ends at the trailing marker doesn't grow visually past it.
    inline int SourceCpToVisibleCp(const std::vector<CpRun>& cpMap, int sourceCp,
                                   bool snapForward = true) {
        if (cpMap.empty()) return sourceCp;
        auto it = std::upper_bound(cpMap.begin(), cpMap.end(), sourceCp,
            [](int s, const CpRun& r) { return s < r.sourceCp; });
        if (it == cpMap.begin()) return cpMap.front().visibleCp;
        auto prev = it - 1;
        int segVisibleEnd = (it == cpMap.end()) ? prev->visibleCp : it->visibleCp;
        int segSourceEnd  = prev->sourceCp + (segVisibleEnd - prev->visibleCp);
        if (sourceCp <= segSourceEnd) {
            return prev->visibleCp + (sourceCp - prev->sourceCp);
        }
        // Strictly inside a stripped region between this segment and the next.
        if (snapForward) {
            return (it == cpMap.end()) ? segVisibleEnd : it->visibleCp;
        }
        return segVisibleEnd;
    }

    struct LineLayoutBase {
        LineLayoutType layoutType = LineLayoutType::PlainLine;
        Rect2Df bounds = {0,0,0,0};
        std::vector<MarkdownHitRect> hitRects; // bounds inside layout
        std::vector<MarkdownInlineMath> inlineMath; // $...$ formulas placed in `layout`
        std::optional<MarkdownCheckboxMark> checkbox; // a task list item's
        std::unique_ptr<ITextLayout> layout;
        Point2Df layoutShift = {0, 0}; // for MD mode some elements render text layout shifted to right or bottom
        // Visible-cp ↔ source-line-cp mapping. See CpRun. Use VisibleCpToSourceCp /
        // SourceCpToVisibleCp helpers for lookups; do not arithmetically subtract any
        // single offset. The first entry's sourceCp is the block-prefix codepoint count.
        std::vector<CpRun> cpMap;
        int logicalLineNumber = 0;
        // Syntax highlighting: what the line above left open when this layout
        // was built, and what this line leaves open for the next. A layout
        // whose entry no longer matches the line above is rebuilt.
        SyntaxLineState syntaxEntry;
        SyntaxLineState syntaxExit;
        // True when the layout was highlighted from syntaxEntry: a plain line
        // with highlighting on, or a line of code inside a Markdown fence.
        bool syntaxTracked = false;
        virtual ~LineLayoutBase() {};
    };

    struct OrderedListItemLayout : LineLayoutBase {
        int orderedItemNumber = 0;
        int listDepth = 0;
    };
    struct UnorderedListItemLayout : LineLayoutBase {
        int listDepth = 0;
    };

    struct BlockquoteLayout : LineLayoutBase {
        int quoteLevel = 0;
    };

    struct CodeLayout : LineLayoutBase {
        std::string codeblockLanguage;
        bool isIndentedCode = false;    // true: indented (4-space / tab) block, not fenced
    };

    struct TableLineLayout : LineLayoutBase {
        int tableColumnCount = 0;
        bool lastTableRow = false;
        // Per-column alignment parsed from the separator row's `|:---|:--:|---:|` markers.
        // Populated on the separator row itself; NormalizeTableGroupWidths copies it to all
        // other rows in the group so every row can render with the correct alignment.
        std::vector<TextAlignment> columnAlignments;
        std::vector<std::unique_ptr<LineLayoutBase>> cellsLayouts;
    };

    // Image-only markdown line: the whole (block-stripped) payload is a single ![alt](url).
    // Rendered as a decoded bitmap (or a placeholder box when missing/remote) via the
    // MarkdownImage branch in RenderLineLayout; `layout` is null. Dimensions are resolved once
    // at build time (header-only load) and cached here so render doesn't re-probe every frame.
    struct ImageLineLayout : LineLayoutBase {
        std::string resolvedPath;   // absolute/joined local path (empty/unused if remote)
        std::string sourceUrl;      // original ![](url) target — passed to onMarkdownImageClick
        std::string altText;
        int  naturalWidth  = 0;
        int  naturalHeight = 0;
        bool isValid  = false;      // local file, header loaded, dims > 0
        bool isRemote = false;      // http/https/data: — placeholder only
    };

    // Display-math block: `$$` on a line of its own opens it, the next such line closes it.
    // The opening fence and the source lines collapse to zero height in rendered form (with
    // the caret anywhere in the block, all its lines show raw - see rawBlockLines); the closing
    // fence renders the whole formula, centred, from the source gathered off the collapsed lines.
    struct MathBlockLayout : LineLayoutBase {
        std::string source;             // a collapsed source line's text
        std::shared_ptr<UltraCanvasInlineMath> math;   // set on the closing fence only
        float mathWidth = 0.f;
    };

    // Inline styling run emitted by the markdown/plain-text parser and consumed by MakeLineLayout
    // to drive ITextLayout attribute insertion. Offsets are codepoint indices in the VISIBLE
    // layout text (markup prefixes and inline markers already stripped); use the line's `cpMap`
    // to translate between visible-text positions and source-line positions.
    struct TextStyleSpan {
        int startCp = 0;
        int endCp = 0;
        TokenStyle style;
    };

    // Text area control with integrated syntax highlighting and full UTF-8 support
    // What an undo step did, for an Undo / Redo history list.
    enum class TextEditKind {
        Edit,         // anything else (a Markdown prefix, a programmatic edit)
        Typing,       // typed text, a word at a time (a new line, a tab)
        Delete,       // Backspace / Delete, a run of them, or a selection
        Paste,
        Cut,
        Replace,      // one match, a spelling correction
        ReplaceAll,
        Indent,
        Outdent
    };

    struct TextEditStep {
        TextEditKind kind = TextEditKind::Edit;
        std::string text;          // what was typed, deleted, pasted, cut or replaced ("" for none);
                                   // at most 60 characters, cut with "..." (an ellipsis)
        std::string replacement;   // Replace: what took its place
    };

    class UltraCanvasTextArea : public UltraCanvasUIElement {
    public:
        // Constructor and destructor
        UltraCanvasTextArea(const std::string& name, float x, float y, float width, float height);

        UltraCanvasTextArea(const std::string& name, float width, float height)
            : UltraCanvasTextArea(name, -1, -1, width, height) {}

        explicit UltraCanvasTextArea(const std::string& name)
            : UltraCanvasTextArea(name, -1, -1, -1, -1) {}

        virtual ~UltraCanvasTextArea();

        // Display-only areas are pure viewers: they never take the keyboard
        // focus, so no caret is drawn and no key ever reaches them (see
        // SetDisplayOnly).
        bool AcceptsFocus() const override { return !displayOnly; }

        // ===== ACCESSIBILITY =====
        // Multi-line text to a screen reader, named by SetAccessibleName(),
        // else by its placeholder. The text interface counts characters over
        // GetText() (lines joined by line feeds) - in Markdown mode, once in
        // a window, over the text as rendered; none in hex mode, whose bytes
        // are not text.
        AccessibleRole GetAccessibleRole() const override { return AccessibleRole::TextArea; }
        std::string GetAccessibleName() const override;
        // Replaces the whole text as typing over all of it would: one undo
        // step, and the callbacks fire.
        bool SetAccessibleValueText(const std::string& text) override;
        IAccessibleText* GetAccessibleTextInterface() override;

        // An input method's composition is shown in the caret's line,
        // underlined, at the caret (TextComposition events), not in a window
        // of its own. It is not part of GetText(), fires no onTextChanged and
        // leaves no undo step; the committed text then arrives as typing. Not
        // in hex mode, where a key is a hex digit and not text.
        bool DrawsTextComposition() const override {
            return !isReadOnly && !displayOnly && !IsDisabled() && editingMode != TextAreaEditingMode::Hex;
        }
        // The text being composed ("" when nothing is).
        const std::string& GetCompositionText() const { return preeditText; }
        // Render method
        virtual void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;

        // CSS layout: externally sized (explicit size or parent stretch). The engine sets
        // finalBounds via Arrange; we flag the visible-area cache for recompute on resize.
        // (UpdateLineLayouts/CalculateVisibleArea still run lazily in Render via the flag.)
        void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;

        // Override SetBounds to trigger layout recalculation on resize
        void SetBounds(const Rect2Df& b) override {
            if (b.width != GetWidth() || b.height != GetHeight()) {
                isNeedRecalculateVisibleArea = true;
            }
            UltraCanvasUIElement::SetBounds(b);
        }

        // Event handling
        virtual bool OnEvent(const UCEvent& event) override;
        // A wheel event's measured travel scrolls the text, a touchpad's
        // fraction as it comes (UltraCanvasUIElement)
        bool OnWheelTravel(const UCEvent& event) override;
        // A finger's drag scrolls the text (UltraCanvasUIElement); one that
        // starts on a scrollbar's thumb is the thumb's. Not in hex mode,
        // which scrolls by rows.
        bool CanScrollByTouch(int dx, int dy) const override;
        bool ScrollByTouch(int dx, int dy) override;
        bool ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const override;
        // The theme's roles over the light or dark token colours: the well
        // behind the text, ink, the hover fill for the current line, the
        // accent behind a selection, faint ink for line numbers
        void ApplyTheme(const UltraCanvasTheme& theme) override;

        void Invalidate();
        void InvalidateAllLineLayouts();


        // Text manipulation - now UTF-8 aware
        void SetText(const std::string& text, bool runNotifications = true);
        // Programmatic append at the end (works on read-only areas; used for
        // console/log output). Auto-scrolls to the bottom. Records no undo
        // step, and drops the undo / redo history there was: an earlier step
        // would take the appended text away with it.
        void AppendText(const std::string& text);
        std::string GetText() const;
        // Text with internal \n converted to the detected lineEndingType sequence
        // (for file save / external export). GetText() itself returns normalized LF.
        std::string GetTextForSave() const;
        void InsertText(const std::string& text);
        void InsertCodepoint(char32_t codepoint);
        void InsertNewLine();
        void InsertTab();
        void DeleteCharacterBackward();  // Delete one grapheme cluster backward
        void DeleteCharacterForward();   // Delete one grapheme cluster forward
        void DeleteSelection();
        void Clear() { SetText(""); }

        // Prepends `prefix` to every line touched by the current selection
        // (or the cursor's line when no selection exists). Adjusts cursor
        // and selection columns so they remain over the same logical text.
        // Always adds, whatever the line starts with already: a list, quote or
        // heading button wants ToggleMarkdownLineFormat.
        // Pushes undo state. No-op when the area is read-only or `prefix` is empty.
        void ApplyMarkdownLinePrefix(const std::string& prefix);

        // Makes the lines the selection touches (the caret's line without one)
        // list items, quotes or headings, or plain lines again when all of
        // them are that already. A marker is replaced by another, never put in
        // front of it, numbers go on from the list above, and blank lines in
        // the selection stay blank. The caret and the selection stay on their
        // text; one undo step. On an empty line `sampleText` is put behind the
        // marker and selected, to be typed over; a line with text never gets
        // it. No-op when the area is read-only.
        void ToggleMarkdownLineFormat(MarkdownLineFormat format, const std::string& sampleText = {});
        // All of those lines have the format: a button for it is shown pressed,
        // and ToggleMarkdownLineFormat would take it away.
        bool HasMarkdownLineFormat(MarkdownLineFormat format) const;

        // Gives the selected text a format, or takes it away when all of it has
        // it already; line by line, behind the list and heading markers, since
        // no format of Markdown goes over the end of one. Without a selection
        // the word at the caret is meant, and between words the empty markup is
        // put around the caret to type into. The caret and the selection stay on
        // their text, so a second call undoes the first; one undo step. Only an
        // empty line gets `sampleText`, selected to be typed over. No-op when
        // the area is read-only. The rules are in UltraCanvasMarkdownInlineFormat.h.
        void ToggleMarkdownInlineFormat(MarkdownInlineFormat format, const std::string& sampleText = {});
        // All of the selected text has the format, or the caret stands in it: a
        // button for it is shown pressed.
        bool HasMarkdownInlineFormat(MarkdownInlineFormat format) const;

        // Puts the selected lines (the caret's without a selection) between two
        // "```" lines, or takes the fences of the block they are in away. An
        // empty line gets `sampleText` in the block, selected. One undo step;
        // no-op when the area is read-only.
        void ToggleMarkdownCodeBlock(const std::string& sampleText = {});

        // Puts `before` and `after` around the selection, or the word at the
        // caret when `wordAtCaret`, or else `sampleText`; and selects what is
        // between them - the sample, to be typed over, or the text it was put
        // around. A sample goes behind the word the caret is in. `before` and
        // `after` may have several lines. One undo step; no-op when the area
        // is read-only.
        void InsertTextAroundSelection(const std::string& before, const std::string& after,
                                       const std::string& sampleText, bool wordAtCaret = false);

        // Ticks the task list item ("- [ ] text") of a line, or takes the tick
        // away, as a click on its box in Markdown mode does. The caret and the
        // selection stay where they are; one undo step. False, changing nothing,
        // when the line has no checkbox or the area is read-only.
        bool ToggleMarkdownCheckbox(int lineIndex);

        // Markdown auto-list-continuation. If the cursor is on a line whose
        // visible prefix is a markdown list marker ("- ", "* ", "+ ", "N. ",
        // "N) ", each with a "[ ] " or "[x] " behind it or not), splits the line
        // and prepends the same marker (or the next number for ordered lists, and
        // an unticked box) to the new line.
        // If the current item is empty (only marker + whitespace), instead
        // clears the line so the user exits the list. Returns true when
        // a continuation/exit happened, false to let the regular Enter
        // handler run. Callers should gate on IsMarkdownHybridMode().
        bool TryContinueMarkdownList();

        // Cursor movement - now grapheme-aware
        void MoveCursorLeft(bool selecting = false);
        void MoveCursorRight(bool selecting = false);
        void MoveCursorWordLeft(bool selecting = false);
        void MoveCursorWordRight(bool selecting = false);
        void MoveCursorUp(bool selecting = false);
        void MoveCursorDown(bool selecting = false);        
        void MoveCursorToLineStart(bool selecting = false);
        void MoveCursorToLineEnd(bool selecting = false);
        void MoveCursorToStart(bool selecting = false);
        void MoveCursorToEnd(bool selecting = false);
        void MoveCursorPageDown(bool selecting = false);
        void MoveCursorPageUp(bool selecting = false);
        LineColumnIndex GetCursorPosition() const {
            return cursorPosition;
        }
        // Moves the caret to `pos`. With `selecting` the selection runs from
        // its anchor to `pos`, as Shift+arrow extends it: the anchor is the
        // start of the current selection, or the caret's old place when there
        // is none. Without it the selection is left as it is (the selection
        // methods set it and then place the caret through here).
        void SetCursorPosition(const LineColumnIndex& pos, bool selecting = false) {
            if (selecting && selectionStart.lineIndex < 0) selectionStart = cursorPosition;
            cursorPosition = pos;
            if (selecting) selectionEnd = pos;
            isCursorMoved = true;
            RequestRedraw();
        }

        // Selection - grapheme-based positions
        void SelectAll();
        void SelectLine(int lineIndex);
        void SelectWord();
        void SetSelection(int startGrapheme, int endGrapheme);
        void SetSelection(const LineColumnIndex& start, const LineColumnIndex& end) {
            selectionStart = start;
            selectionEnd = end;
            RequestRedraw();
        }
        void ClearSelection();
        bool HasSelection() const;
        std::string GetSelectedText() const;
        int GetSelectionMinGrapheme() const;
        LineColumnIndex GetSelectionStart() const { return selectionStart; }
        LineColumnIndex GetSelectionEnd() const { return selectionEnd; }
        // True when the element-local point falls inside the current selection.
        bool IsPositionInsideSelection(const Point2Di& pos);

        // Clipboard operations
        void CopySelection();
        void CutSelection();
        void PasteClipboard();

        // Syntax highlighting
        void SetHighlightSyntax(bool);
        bool GetHighlightSyntax() const { return style.highlightSyntax; }
        void SetProgrammingLanguage(const std::string& language);
        // Markdown mode: the language an indented (four-space) code block is
        // highlighted in. An indented block has no language tag, so by default
        // ("") each block's language is found from, in order: a clear guess
        // from its own content (DetectLanguageFromContent); the language the
        // nearest code fence above it names; a guess on a lower bar, since the
        // text is known to be code. A block none of them places stays plain.
        // A name - "C++", "python", "js" - highlights every indented block in
        // that language instead.
        void SetIndentedCodeLanguage(const std::string& language);
        const std::string& GetIndentedCodeLanguage() const { return indentedCodeLanguage; }
        bool SetProgrammingLanguageByExtension(const std::string& extension);
        bool SetProgrammingLanguageByFilename(const std::string& filename);
        // SetProgrammingLanguageByFilename, but an extension two languages
        // share (.cls: VBA or LaTeX, .m: MATLAB or Objective-C) is settled by
        // the text itself (SyntaxTokenizer::LanguageFromContent). Text in a
        // language without rules - a LaTeX .cls - is left as plain text
        // rather than coloured as the other one. Returns whether a language
        // was set.
        bool SetProgrammingLanguageForFile(const std::string& filename,
                                           const std::string& text);
        const std::string GetCurrentProgrammingLanguage();
        std::vector<std::string> GetSupportedLanguages();

        void SetSyntaxTheme(const std::string& theme);

        // Theme application
        void ApplyDarkTheme();
        void ApplyLightTheme();
        void ApplyCustomTheme(const TextAreaStyle& customStyle);

        // Quick style applications
        void ApplyCodeStyle(const std::string& language);
        void ApplyDarkCodeStyle(const std::string& language);
        void ApplyPlainTextStyle();

        // Line operations - line indices remain integer-based
        void GoToLine(int lineNumber);
        int GetCurrentLine() const;
        int GetCurrentColumn() const;  // Returns grapheme column
        int GetLineCount() const;
        std::string GetLine(int lineIndex) const;
        void SetLine(int lineIndex, const std::string& text);

        // Search and replace
        void SetTextToFind(const std::string& searchText, bool caseSensitive = false);
        void FindFirst();
        void FindNext();
        void FindPrevious();

        /// Capture the current caret (or selection start) as the anchor for an
        /// incremental "search as you type" session.
        void BeginIncrementalSearch();
        /// Select the first match at/after the incremental anchor (inclusive),
        /// WITHOUT advancing — so the selection stays put while the user types.
        void IncrementalFind(const std::string& searchText, bool caseSensitive = false);

        void ReplaceText(const std::string& findText, const std::string& replaceText, bool all = false);
        // Marks every match of searchText with style.searchHighlightColor. The
        // marks follow edits (re-run on every text change) until ClearHighlights.
        void HighlightMatches(const std::string& searchText);
        void HighlightMatches(const std::string& searchText, bool caseSensitive);
        void ClearHighlights();

        /// Count total occurrences of search text in document
        /// @return Total number of matches
        int CountMatches(const std::string& searchText, bool caseSensitive = false) const;

        /// Get the index (1-based) of the current match among all matches
        /// @return Current match index (1-based), or 0 if no current match
        int GetCurrentMatchIndex(const std::string& searchText, bool caseSensitive = false) const;

        // Undo/Redo. One action is one step: typing is joined into a step
        // per word (a run of Backspace / Delete likewise), typing over a
        // selection or a Replace is a single step.
        void Undo();
        void Redo();
        void Undo(int steps);      // that many at once (stops when none are left)
        void Redo(int steps);
        bool CanUndo() const;
        bool CanRedo() const;
        // The steps Undo would take back, the most recent first, and those
        // Redo would do again, the next first (none in hex mode). maxSteps 0:
        // all of them.
        std::vector<TextEditStep> GetUndoSteps(size_t maxSteps = 0) const;
        std::vector<TextEditStep> GetRedoSteps(size_t maxSteps = 0) const;

        // Properties
        void SetReadOnly(bool readOnly) {
            isReadOnly = readOnly;
            if (readOnly) ClearComposition();   // nothing is composed into a read-only area
            isNeedRecalculateVisibleArea = true;
            RequestRedraw();
        }
        bool IsReadOnly() const { return isReadOnly; }

        // Hides/shows the blinking caret without affecting focus or selection.
        // Useful for read-only viewers (e.g. a chat transcript) that should still
        // be clickable and copyable but must not show an editing caret.
        void SetCaretVisible(bool visible);
        bool IsCaretVisible() const { return caretVisible; }

        // Grey hint text drawn when the document is empty (like a TextInput
        // placeholder). Shown whether or not the widget is focused.
        void SetPlaceholder(const std::string& text) { placeholderText = text; RequestRedraw(); }
        const std::string& GetPlaceholder() const { return placeholderText; }

        // Display-only ("viewer") mode: implies read-only and additionally takes
        // the area out of the keyboard focus chain — no caret, no key handling —
        // so the hosting widget keeps the arrow keys for its own navigation
        // (UltraCanvasMediaViewer shows text files this way). Mouse wheel /
        // scrollbar scrolling and mouse selection keep working; a host that wants
        // keyboard scrolling drives ScrollUp()/ScrollDown() itself.
        void SetDisplayOnly(bool displayOnlyMode);
        bool IsDisplayOnly() const { return displayOnly; }

        void SetWordWrap(bool wrap);
        bool GetWordWrap() const { return wordWrap; }

        // Lays the text out at the element's current width using its render
        // context, then returns the total content height in pixels. Lets a
        // parent size itself to fit the text (e.g. an auto-sizing dialog)
        // before the first on-screen render. Requires the element to be
        // attached to a window with a render context and to have a definite
        // width already assigned by a layout pass; falls back to a line-count
        // estimate when no render context is available yet.
        float MeasureContentHeight();

        void SetHighlightCurrentLine(bool highlight) { highlightCurrentLine = highlight; isNeedRecalculateVisibleArea = true; RequestRedraw(); }
        bool GetHighlightCurrentLine() const { return highlightCurrentLine; }

        void SetShowLineNumbers(bool show) { style.showLineNumbers = show; isNeedRecalculateVisibleArea = true; RequestRedraw(); }
        bool GetShowLineNumbers() const { return style.showLineNumbers; }

        // Draws the characters that print nothing as faint marks in
        // style.hiddenCharacterColor: a dot for a space, an arrow for a tab, a
        // ring for a no-break space, a tick for a zero-width character and a
        // pilcrow at the end of every line. Display only - the text is unchanged.
        // Hovering a mark shows the character's name and code in a tooltip.
        void SetShowHiddenCharacters(bool show) { showHiddenCharacters = show; RequestRedraw(); }
        bool GetShowHiddenCharacters() const { return showHiddenCharacters; }

        void SetTabSize(int size) { tabSize = size; isNeedRecalculateVisibleArea = true; RequestRedraw(); }
        int GetTabSize() const { return tabSize; }

        std::pair<int, int> GetLineColumnFromPosition(int graphemePosition) const;

        // --- Segment helpers ---------------------------------------------------
        // Each entry in 'lines' is either a "terminal" segment ending with '\n'
        // (represents a real source-line break) or a "continuation" segment with
        // no trailing '\n' (artificial shard of a long line). textContent is the
        // simple concatenation of all segments.
        bool LineHasNewline(int lineIndex) const;
        int GetLineVisibleLength(int lineIndex) const;  // utf8 length minus trailing \n
        std::string GetLineContent(int lineIndex) const;
        std::string_view GetLineContentView(int lineIndex) const;

        // Style access
        void SetStyle(const TextAreaStyle& newStyle) { StyleSetByHand(); style = newStyle; }
        TextAreaStyle& GetStyle() { return style; }
        const TextAreaStyle& GetStyle() const { return style; }

        // Markdown hybrid style access. Setter invalidates layouts because indent/multiplier
        // fields are baked into MakeMarkdownLineLayout when each line is built.
        const MarkdownHybridStyle& GetMarkdownStyle() const { return markdownStyle; }
        MarkdownHybridStyle& GetMarkdownStyleMutable() { return markdownStyle; }
        void SetMarkdownStyle(const MarkdownHybridStyle& s) {
            markdownStyle = s;
            InvalidateAllLineLayouts();
            RequestRedraw();
        }

        // Font settings
        void SetFont(const std::string& family, float size);
        void SetFontFamily(const std::string& family);
        const std::string& GetFontFamily() { return style.fontStyle.fontFamily; }
        void SetFontSize(float size);
        float GetFontSize() { return style.fontStyle.fontSize; }

        // Color settings
        void SetTextColor(const Color& color);
        void SetSelectionColor(const Color& color) { style.selectionColor = color; RequestRedraw(); }
        void SetCursorColor(const Color& color) { style.cursorColor = color; RequestRedraw(); }

        // Line ending
        void SetLineEnding(LineEndingType type);
        LineEndingType GetLineEnding() const { return lineEndingType; }
        static LineEndingType DetectLineEnding(const std::string& text);
        static std::string LineEndingToString(LineEndingType type);
        static std::string LineEndingSequence(LineEndingType type);
        static LineEndingType GetSystemDefaultLineEnding();

        using LineEndingChangedCallback = std::function<void(LineEndingType)>;
        LineEndingChangedCallback onLineEndingChanged;

        // Scrolling
        // Largest scroll offset the content allows in each direction.
        float MaxVerticalScroll();
        float MaxHorizontalScroll() const;
        void ScrollTo(int line);
        // Pixels one scroll line is tall: the laid-out line height once known.
        float ScrollStepHeight() const;
        // Lines that fit the visible text area: one page for the page keys.
        int PageLineCount() const;
        void ScrollUp(int lines = 1);
        void ScrollDown(int lines = 1);
        void ScrollLeft(int chars = 1);
        void ScrollRight(int chars = 1);
        void EnsureCursorVisible();
        void SetFirstVisibleLine(int line);


        // Callbacks
        using TextChangedCallback = std::function<void(const std::string&)>;
        using CursorPositionChangedCallback = std::function<void(const LineColumnIndex& pos)>;
        using SelectionChangedCallback = std::function<void()>;

        void SetOnTextChanged(TextChangedCallback callback) { onTextChanged = callback; }
        void SetOnCursorPositionChanged(CursorPositionChangedCallback callback) { onCursorPositionChanged = callback; }
        void SetOnSelectionChanged(SelectionChangedCallback callback) { onSelectionChanged = callback; }

        // Auto-completion: a list of suggestions just under the caret, the
        // first one highlighted. While it is open Up, Down, Page Up and Page
        // Down move in it; Enter or Tab puts the highlighted suggestion in
        // place of the word before the caret (GetAutoCompletePrefix) and
        // closes it, as a click on a suggestion does; Escape closes it. Any
        // other key edits as usual and leaves the list as it is: the host
        // shows a new one from onTextChanged - narrowed to what is typed - or
        // hides it. An empty list hides it.
        void ShowAutoComplete(const std::vector<std::string>& suggestions);
        void HideAutoComplete();
        void AcceptAutoComplete();
        bool IsAutoCompleteOpen() const { return autoCompleteOpen; }
        // The word that ends at the caret - letters, digits, '_' and '$' and
        // any character beyond ASCII - which a suggestion replaces.
        std::string GetAutoCompletePrefix() const;

        // Bracket matching
        void HighlightMatchingBrackets();
        void JumpToMatchingBracket();

        // Indentation
        void IndentSelection();
        void UnindentSelection();
        void AutoIndentLine(int lineIndex);

        // Comments
        void ToggleLineComment();
        void ToggleBlockComment();

        // Bookmarks
        void ToggleBookmark(int lineIndex);
        void NextBookmark();
        void PreviousBookmark();
        void ClearAllBookmarks();

        // Error markers: what a compiler or a script says about a line (the
        // first is 0). The line's text gets a wavy line under it, its number a
        // bar beside it, and the message shows as a tooltip while the pointer
        // is on the line. A marker stays at its line number whatever is typed;
        // clear them when the text they speak of changes.
        void AddErrorMarker(int lineIndex, const std::string& message);
        void AddWarningMarker(int lineIndex, const std::string& message);
        void ClearMarkers();
        // The messages for the line at a point of the element, one under the
        // other; empty where no marked line is.
        std::string GetMarkerMessageAt(int x, int y);

        // ===== CHARACTER RANGE GEOMETRY =====
        // Maps a byte range of the document to the on-screen rectangles covering
        // it. One rectangle per visual line, because a range can cross a soft
        // wrap or a shard boundary; ranges scrolled out of view are omitted, so
        // an empty result is normal rather than an error.
        //
        // Not spell-check specific: search-result highlighting, inline diff
        // marks, comment anchors and collaborative cursors need the same map.
        std::vector<Rect2Df> GetCharacterRangeBounds(size_t startByte, size_t byteLength);

        // Replaces a byte range of the document. Goes through the selection and
        // undo machinery, so the edit is undoable and fires onTextChanged like
        // any other. Returns false on a read-only area or an out-of-range span.
        bool ReplaceTextRange(size_t startByte, size_t byteLength,
                              const std::string& replacement);

        // ===== SPELL CHECKING =====
        // Checking runs on the shared UltraCanvasSpellChecker worker thread; the
        // element only queues text and drains finished results while rendering.
        // Requires the service to be initialised and enabled as well.
        void SetSpellCheckEnabled(bool enabled);
        bool IsSpellCheckEnabled() const { return spellCheckEnabled; }
        void SetSpellCheckOptions(const SpellCheckOptions& options);
        const SpellCheckOptions& GetSpellCheckOptions() const { return spellOptions; }

        // Queues a check of the current text immediately.
        void RunSpellCheck();

        const std::vector<SpellError>& GetSpellErrors() const { return spellErrors; }

        // Error under a screen point, or nullptr. Used to open the suggestion
        // menu on right-click.
        const SpellError* GetSpellErrorAtPosition(int x, int y);

        // Replaces the flagged word with `replacement` and re-queues a check.
        // The caret keeps its place in the text, unless it is in the word: it
        // then goes behind it.
        bool ApplySpellSuggestion(const SpellError& error, const std::string& replacement);

        // Opens the suggestion menu if the event lands on a flagged word.
        // Returns false when it does not, so the caller can fall through to its
        // normal handling. Called from HandleMouseDown for right-clicks.
        bool ShowSpellSuggestionMenu(const UCEvent& event);

        // Opens the context menu at a misspelled word with its first
        // suggestion highlighted, so the arrow keys and Enter choose the
        // correction: what the key set with
        // UltraCanvasSpellChecker::SetSuggestionShortcut (F7) does. The word
        // is the one the caret is in or behind, else the last one before the
        // caret, else the first one after it; asked again with nothing changed
        // in between, the one before that. It is scrolled into view, and the
        // caret stays where it is. The menu is the one a right-click on the
        // word opens, onContextMenu's included. False when no word is marked.
        bool OpenSpellSuggestions();

        // The context menu at the caret, which the context-menu key and
        // Shift+F10 open: a right-click there, with the first entry
        // highlighted. A misspelled word at the caret counts as clicked.
        bool OpenContextMenuAtCaret();

        // Whether a misspelled word typed here is corrected, once
        // UltraCanvasSpellChecker::SetAutoCorrectOptions has switched that on
        // (on by default). Off for an area that holds something other than
        // prose. Each correction is an undo step, and a word whose correction
        // was undone is not corrected again.
        void SetAutoCorrectEnabled(bool enabled) { autoCorrectEnabled = enabled; }
        bool IsAutoCorrectEnabled() const { return autoCorrectEnabled; }

        // Opens the read-only context menu - Copy (Ctrl+C, dimmed without a
        // selection) and Select All (Ctrl+A) - at the click. Called from
        // HandleMouseDown for a right-click on a read-only or display-only
        // area that neither the host (onContextMenu) nor the spell checker
        // took, so text a viewer shows can be copied even though a
        // display-only area never gets the keys. Returns false in hex mode,
        // whose selection is its own. See SetReadOnlyContextMenu.
        bool ShowReadOnlyContextMenu(const UCEvent& event);

        // Whether a right-click on a read-only area opens the Copy / Select
        // All menu above (on by default). Off leaves the right-click to the
        // host's own handling, as before the menu existed.
        void SetReadOnlyContextMenu(bool enabled) { readOnlyContextMenu = enabled; }
        bool GetReadOnlyContextMenu() const { return readOnlyContextMenu; }

        // The same for an editable area: Cut, Copy, Paste and Select All (the
        // platform's own menu where it has one, UltraCanvasEditMenu.h), after
        // the host (onContextMenu) and the spell checker. Paste is a Ctrl+V,
        // which onBeforeKeyDown sees. False for a read-only area and in hex mode.
        bool ShowEditContextMenu(const UCEvent& event);
        void SetEditContextMenu(bool enabled) { editContextMenu = enabled; }   // on by default
        bool GetEditContextMenu() const { return editContextMenu; }

        // Callbacks
        TextChangedCallback onTextChanged;
        CursorPositionChangedCallback onCursorPositionChanged;
        SelectionChangedCallback onSelectionChanged;

        // Right-click hook for the host application, invoked before the
        // built-in spell suggestion popup so an application with a context menu
        // of its own can splice the suggestions into it instead of getting two
        // competing menus. Return true when the click was handled.
        //
        // The caret is moved to the click *after* this returns true (unless the
        // click landed inside the selection, which is kept), so a menu action
        // invoked later - Paste above all - acts where the user clicked. It is
        // deliberately not moved first: that would make this the caret line,
        // and GetSpellErrorAtPosition would then hit-test against the previous
        // caret line's layout. The selection, in contrast, is already updated,
        // so HasSelection() is what the menu's Cut and Copy will see.
        std::function<bool(const UCEvent&)> onContextMenu;

        // Called for every KeyDown before the area handles it, in every editing
        // mode and also when the area is read-only. Return true to consume the
        // key - the area then does nothing with it - or false to let it edit as
        // usual. This is how a host gives a key a meaning of its own without
        // reimplementing the editor: a chat box sends on Enter and keeps
        // Shift+Enter for a new line. Runs on the UI thread.
        std::function<bool(const UCEvent&)> onBeforeKeyDown;

        // Called when the area takes the keyboard focus, and when it loses it -
        // the same two the text input has, so a host that commits a field when
        // it is left treats a single line and a paragraph alike. Runs on the UI
        // thread, after the area's own handling (the caret hidden, the text
        // settled), so the callback reads the final text.
        std::function<void()> onFocusGained;
        std::function<void()> onFocusLost;

        // Called just before a check is queued, with the exact text about to be
        // checked. Lets the host rebuild content-dependent options: in
        // particular SpellCheckOptions::shouldSkipRange, whose byte ranges have
        // to be recomputed from the current text or they go stale after the
        // first edit. The options passed in are a copy of GetSpellCheckOptions()
        // and are used for this check only. Runs on the UI thread.
        std::function<void(SpellCheckOptions&, const std::string&)> onPrepareSpellCheck;

        // Called when a finished check carries a language suggestion - the
        // service's automatic detection found that another installed dictionary
        // fits this text far better (see SpellLanguageDetectionOptions). The
        // area does not switch by itself: the language is shared by every
        // checked element, so the host decides, normally with
        // UltraCanvasSpellChecker::Instance().SetLanguage(code). Runs on the UI
        // thread, outside the render pass.
        std::function<void(const std::string& /*languageCode*/)> onSpellLanguageSuggested;

    protected:
        // ----- Gutter / decoration extension points -----
        // The base class draws line numbers and the current-line highlight only.
        // Subclasses (e.g. UCCoderBoxTextArea) override these to add IDE visuals
        // such as breakpoint indicators and an execution-line highlight, without
        // the base class knowing anything about debugging.

        // Total width reserved for the gutter. Base = line-number width; a subclass
        // can add columns (e.g. a breakpoint column) by overriding and adding to it.
        virtual int GetGutterWidth(IRenderContext* ctx);
        // Per-visible-line hook called from DrawGutter after the line number is
        // drawn. gutterLineRect is that line's rect within the gutter.
        virtual void DrawGutterDecorations(IRenderContext* /*ctx*/, int /*logicalLine*/,
                                           const Rect2Dd& /*gutterLineRect*/) {}
        // Called from Render right after DrawCurrentLineBackground (so anything
        // painted here sits behind the text). Default: nothing.
        virtual void DrawLineOverlays(IRenderContext* /*ctx*/) {}
        // Called when a click lands in the gutter. logicalLine is 1-based. Return
        // true to consume the event. Default: ignore.
        virtual bool OnGutterClicked(int /*logicalLine*/) { return false; }
        // Ranges of a plain line (PlainText mode, and the raw line being
        // edited in Markdown mode) drawn in a style of their own, over the
        // syntax colours: a subclass marks what the text means to it - the
        // links written in a plain-text mail, say. `lineText` is the line
        // without its line end. Asked again whenever the line is laid out
        // again; call InvalidateLineSpans when what it answers changes for
        // text that did not. Default: none.
        virtual std::vector<TextAreaLineSpan> GetLineSpans(int /*lineIndex*/,
                                                           const std::string& /*lineText*/) {
            return {};
        }
        // Lays every line out again, so GetLineSpans is asked again.
        void InvalidateLineSpans();
        // On-screen content-row rect (x past the gutter, full content width) for a
        // visible 1-based logical line. Returns false if the line is not visible.
        bool GetLogicalLineContentRect(int logicalLine, Rect2Dd& out);

        // Drawing methods
        void DrawCurrentLineBackground(IRenderContext* context);
        void DrawBorder(IRenderContext* context);
        virtual void DrawGutter(IRenderContext* context);   // was DrawLineNumbers
        // Computes the cursor rect and reports it to the application-wide
        // UltraCanvasCaret, which paints and blinks it as a compositor overlay
        // (the widget itself no longer draws the cursor).
        void UpdateCaret(IRenderContext* context);
        void DrawScrollbars(IRenderContext* context);
        // Ticks on the vertical track for every search match and the current
        // match, so matches outside the view can be seen.
        void DrawScrollbarSearchMarks(IRenderContext* context, int trackX, int trackY,
                                      int trackWidth, int trackHeight);
        void LayoutScrollbars();
        // The room a bar takes of the text's
        int ScrollbarWidth() const { return style.scrollbarStyle.Gutter(); }
        // A press on a bar: its thumb is held, its track turns a page. False
        // where the press is not on a bar.
        bool PressScrollbars(const UCEvent& event);
        // The view where the held thumb is; false while none is held.
        bool DragScrollbars(const UCEvent& event);
        bool ReleaseScrollbars();
        // Whether the pointer is on a bar, which is stronger then.
        bool PointAtScrollbars(const Point2Dd& point);

        // Event handlers
        bool HandleMouseDown(const UCEvent& event);
        bool HandleMouseDoubleClick(const UCEvent& event);
        bool HandleMouseTripleClick(const UCEvent& event);
        bool HandleMouseMove(const UCEvent& event);
        bool HandleMouseUp(const UCEvent &event);
        bool HandleMouseWheel(const UCEvent& event);
        bool HandleKeyDown(const UCEvent& event);

        int MeasureTextWidth(const std::string& txt) const;
        
        // Helper methods - updated for UTF-8 support
        int GetPositionFromLineColumn(int line, int graphemeColumn) const;
        void CalculateVisibleArea();
        // Works out the visible area and the lines laid out in it, until the
        // width the lines have is the one the scrollbar leaves them.
        void FitLinesToVisibleArea(IRenderContext* ctx);
        int CalculateLineNumbersWidth(IRenderContext* ctx);
        void RebuildText();
        const TokenStyle& GetStyleForTokenType(TokenType type) const;
        float GetContentHeight();

        // Initialization
        void ApplyDefaultStyle();
        bool IsNeedVerticalScrollbar();
        bool IsNeedHorizontalScrollbar();

        // State management: an undo step before an edit. Inside an EditStep the
        // first call records the step (with the EditStep's kind) and the rest
        // do nothing, so one action is one step.
        void SaveState(TextEditKind kind = TextEditKind::Edit, const std::string& text = {},
                       const std::string& replacement = {});

        // One user action: everything it changes undoes as one step. With
        // join, a Typing or Delete step continues the one before when the
        // caret is where that left off (a new word starts a new step);
        // prepend puts the text in front (Backspace).
        struct EditStep {
            EditStep(UltraCanvasTextArea& area, TextEditKind kind, const std::string& text = {},
                     const std::string& replacement = {}, bool join = false, bool prepend = false);
            ~EditStep();
            EditStep(const EditStep&) = delete;
            EditStep& operator=(const EditStep&) = delete;
            UltraCanvasTextArea& area;
        };
        friend struct EditStep;


        // The logical lines the selection touches, or the caret's: the index
        // in `lines` of each one's first piece, top to bottom.
        std::vector<int> SelectedLogicalLines() const;
        // The part of each stored line the selection covers, in bytes; without
        // one the caret's place, start == end.
        struct LineRange {
            int line = 0;
            size_t start = 0;
            size_t end = 0;
        };
        std::vector<LineRange> SelectedLineRanges() const;
        // Ends an edit that wrote `changed` (indices in `lines`, ascending):
        // splits the lines that became too long for one piece, puts the caret
        // and the selection where they belong on the text as it is now, and
        // reports the change.
        void FinishLineEdits(const std::vector<int>& changed, LineColumnIndex caret,
                             LineColumnIndex start, LineColumnIndex end);

        // parse the line text and create/update line layout
        void UpdateLineLayouts(IRenderContext* ctx);
        // MarkdownHybrid: the caret's line is shown rendered like its
        // neighbours, not as source - a selection covers several lines, so
        // nothing is being edited at the caret. Not while the mouse still
        // draws the selection: its end is found on the source.
        bool ShowsCaretLineRendered() const;
        // Fills rawBlockLines when the caret sits in a MarkdownHybrid display-math block.
        void UpdateRawMathBlockLines(IRenderContext* ctx);

        // parse the line text and create line layout
        std::unique_ptr<LineLayoutBase> MakeLineLayout(IRenderContext* ctx, int lineIndex);
        // parse the plain line text and setup line layout. With `withComposition`
        // an input method's composition, if any, is spliced in at the caret
        // (the caret's line only; the layout of the line being edited).
        std::unique_ptr<LineLayoutBase> MakePlainLineLayout(IRenderContext* ctx, int lineIndex,
                                                            bool withComposition = false);
        // The syntax state line `lineIndex` starts in: what the cached layout
        // of the line above left open, less a string or line comment when a
        // real line break (not a length split) separates them. Empty when the
        // line above was not highlighted from a state (syntaxTracked).
        SyntaxLineState SyntaxStateBefore(int lineIndex) const;

        // MakeLineLayout dispatches here for MarkdownHybrid lines. Inspects lineLayouts[lineIndex-1]
        // for state like open fenced-code-block and returns the appropriate derived LineLayoutBase.
        std::unique_ptr<LineLayoutBase> MakeMarkdownLineLayout(IRenderContext* ctx, int lineIndex);

        // Resolve a markdown image url against the base directory (markdownBaseDirectory override,
        // else the directory of documentFilePath, else GetResourcesDir()). Sets outIsRemote for
        // http(s)/data:/ftp schemes (left unresolved). Returns the local path otherwise.
        std::string ResolveMarkdownImagePath(const std::string& url, bool& outIsRemote) const;

        // Open a (valid, local) image full size in a built-in lightbox viewer window,
        // styled like the Album photo viewer: the image fills the top (zoomable with
        // the wheel, pannable by dragging) above a dark info panel showing the title,
        // the source path and a hint. Closes on Esc. Default action for an image click
        // unless onMarkdownImageClick is set or markdownImageFullscreenEnabled is false.
        // displayPath is shown in the panel (the original markdown URL); empty falls
        // back to imagePath.
        void OpenMarkdownImageViewer(const std::string& imagePath, const std::string& title,
                                     const std::string& displayPath = "");

        // Doc-wide pre-scan: populates markdownAbbreviations, markdownFootnotes, markdownAnchors,
        // and markdownAnchorBacklinks. Run lazily when markdownIndexDirty is true — which
        // RebuildText() and SetText() both raise.
        void RebuildMarkdownIndex();
        // GitHub-style anchor id of a heading's text (after the leading #s).
        static std::string MarkdownHeadingSlug(const std::string& headingText);
        bool markdownIndexDirty = true;

        // Normalize per-column widths across every row of a contiguous table span. Each cell's
        // natural width is measured by temporarily clearing its wrap, then per-column maxes are
        // collected; if the total fits the available width the leftover is distributed evenly,
        // otherwise columns shrink proportionally. Row heights are re-measured after rewrap.
        void NormalizeTableGroupWidths(int startLine, int endLine);
        // The visible width the lines in lineLayouts were laid out for; -1
        // before the first time. UpdateLineLayouts builds them all again when
        // the area has another width by now.
        float lineLayoutsWidth = -1.0f;
        // Whether a line's layout depends on the visible width: it wraps at it,
        // or it is Markdown, whose tables, rules, code blocks and pictures are
        // as wide as the area with or without word wrap.
        bool LinesAreAsWideAsTheArea() const {
            return wordWrap || editingMode == TextAreaEditingMode::MarkdownHybrid;
        }

        // Inline markdown run (produced by ParseInlineMarkdownRuns) — byte offsets are within the
        // *visible* (markup-stripped) text, not the raw line.
        struct InlineRun {
            enum Kind { Bold, Italic, Code, Strike, Subscript, Superscript, Math, Link, Image, Footnote };
            int startByte = 0;
            int endByte   = 0;
            Kind kind = Bold;
            std::string url;    // link target (footnote: label after `^`)
            std::string alt;    // image alt text
        };
        // Walk rawLine emitting visible text (markup stripped) and a list of styling runs in
        // visible-text byte coords. Handles **bold**, *italic* / _italic_, `code`, ~~strike~~,
        // ~subscript~, ^superscript^, `$math$` / `$$math$$` (a U+FFFC placeholder carrying the
        // LaTeX in InlineRun::url when the LaTeX module is available, else a Unicode
        // substitution of the commands),
        // [text](url), ![alt](url), [^footnote], `:shortcode:` emoji, ASCII emoticons
        // (`:-)`, `;)`, `8-)`, `<3`, …), and backslash escapes. Sub/superscript content must
        // be non-empty and contain no whitespace. Formats nest: the runs of what is inside
        // another run follow it (`depth` counts the levels).
        // If `outCpMap` is non-null it is filled with codepoint-mapping segments (visible-cp
        // → rawLine-cp boundaries), with a sentinel entry at the end. Caller is responsible
        // for shifting sourceCp values when the rawLine here is a payload of a larger source
        // line (e.g. a heading body after the `### ` prefix).
        static void ParseInlineMarkdownRuns(const std::string& rawLine,
                                            std::string& visibleText,
                                            std::vector<InlineRun>& runs,
                                            std::vector<CpRun>* outCpMap = nullptr,
                                            int depth = 0);

        // Apply inline-run attributes (bold/italic/code/strike/link/image/footnote) to `layout`
        // and record link/image/footnote hit rects on `outHitRects`. Also scans `visibleText`
        // for known abbreviations (from markdownAbbreviations) and adds underline + hit rects
        // for each match. Byte offsets in `runs` and `layout` must both refer to `visibleText`.
        // Pixels per em for formulas at the current font size (points at 96 dpi).
        float MathPixelSize() const;

        // `outInlineMath` receives the $...$ formulas placed in the layout (typeset through
        // `ctx` when the LaTeX module is available); both may be null.
        // MarkdownHybrid: formats the caret's line (currentLine), which keeps
        // its source text, like the rendered lines around it, and puts a table
        // row's cells under their columns. Runs once the tables are sized.
        // See MarkdownHybridStyle::styleCaretLine.
        void StyleMarkdownCaretLine(LineLayoutBase* ll, int lineIndex);

        void ApplyInlineRunsAndAbbreviations(ITextLayout* layout,
                                             const std::string& visibleText,
                                             const std::vector<InlineRun>& runs,
                                             std::vector<MarkdownHitRect>& outHitRects,
                                             std::vector<MarkdownInlineMath>* outInlineMath = nullptr,
                                             IRenderContext* ctx = nullptr);

        // ===== SPELL CHECK INTERNALS =====
        // Byte offsets here are into textContent, which is the verbatim
        // concatenation of `lines`. Long logical lines are sharded across
        // several `lines` entries, so a spell result's own lineIndex (which
        // counts newlines) cannot be used as an index into `lines` - these
        // resolve positions from the byte offset instead.
        bool ByteOffsetToLineColumn(size_t byteOffset, LineColumnIndex& out) const;
        bool LineColumnToByteOffset(const LineColumnIndex& idx, size_t& out) const;
        void DrawSpellErrorMarks(IRenderContext* ctx);
        void QueueSpellCheck();
        // Moves the errors on hand onto the edited text: the ones after the edit
        // shift with it, the ones it touched are dropped. Without this every
        // mark below the caret vanished at each keystroke and came back with
        // the next result - the squiggles under the text flickered as one typed.
        void RebaseSpellErrors();
        // Asks the service to request a repaint when a result lands, so a check
        // finishing after the edit's frame still gets drawn.
        void RegisterSpellResultNotifier();
        // Hands the word that typing up to `caretByte` has completed to the
        // service, and makes the correction it comes back with.
        void RequestAutoCorrection(size_t caretByte);
        void ApplyAutoCorrection(const SpellAutoCorrection& correction);
        // ReplaceTextRange with the caret and the view left where they are; a
        // caret inside the range goes behind the replacement.
        bool ReplaceKeepingCaret(size_t startByte, size_t byteLength, const std::string& replacement);
        // The byte offset of the caret, npos when it is nowhere.
        size_t CaretByteOffset() const;
        // What a right-click at the lower left corner of `subject` - a word,
        // the caret - opens, from a key. The menu does not cover it.
        bool OpenContextMenuFor(const Rect2Di& subject);
        // The word's box, scrolled into view. False when it has no place on
        // screen.
        bool ShowSpellError(const SpellError& error, Rect2Di& outWord);
        // Emits one rectangle per visual line covered by [sourceStartCp, sourceEndCp)
        // within a single line layout, splitting on soft-wrap boundaries.
        void AppendLineRangeBounds(LineLayoutBase* line, int sourceStartCp, int sourceEndCp,
                                   std::vector<Rect2Df>& outBounds);

        // handle cursor position
        Rect2Di LineColumnToCursorPos(const LineColumnIndex& idx);
        LineColumnIndex PosToLineColumn(const Point2Di& pos);
        LineLayoutBase *GetLineLayoutForPos(const Point2Di& pos);
        LineLayoutBase *GetActualLineLayout(int idx);

        void RenderLineLayout(IRenderContext *ctx, LineLayoutBase* line);
        // A character SetShowHiddenCharacters marks, with where it is on screen
        // (element coordinates; for a line end, where its pilcrow is drawn).
        struct HiddenCharacterMark {
            enum class Kind { Space, Tab, NoBreakSpace, ZeroWidth, LineEnd };
            Kind kind = Kind::Space;
            char32_t codepoint = 0;
            Rect2Df bounds;
        };
        std::vector<HiddenCharacterMark> FindHiddenCharacters(LineLayoutBase* line, int lineIndex) const;
        // The SetShowHiddenCharacters marks over one line, drawn after its text.
        void DrawHiddenCharacters(IRenderContext* ctx, LineLayoutBase* line, int lineIndex);
        // Shows the name and code of the marked character under the pointer in
        // a tooltip; true when there is one.
        bool UpdateHiddenCharacterTooltip(const UCEvent& event);

    private:
        // Auto-completion (ShowAutoComplete)
        std::shared_ptr<UltraCanvasListView> autoCompleteList;
        std::shared_ptr<UltraCanvasSimpleListModel> autoCompleteModel;
        std::vector<std::string> autoCompleteItems;
        bool autoCompleteOpen = false;
        // The codepoint column the word before the caret starts at.
        int AutoCompleteWordStart() const;
        void AcceptAutoCompleteRow(int row);
        // Up / Down / Enter / Tab / Escape while the list is open; true when used.
        bool HandleAutoCompleteKey(const UCEvent& event);

        // Text data - std::string with GLib g_utf8_* for UTF-8 handling
        std::string textContent;
        std::vector<std::string> lines;

        std::vector<std::unique_ptr<LineLayoutBase>> lineLayouts; // cached layouts for each line
        LineColumnIndex cursorPosition = {0,0}; // cursor position for lineIndex and codepoint index in Line
        LineColumnIndex selectionStart;
        LineColumnIndex selectionEnd;
        // Last selection state observed by ReconcileLayoutState — used to invalidate
        // lines whose selection membership changed so MakeLineLayout reapplies background attrs.
        LineColumnIndex lastAppliedSelectionStart = {-1, -1};
        LineColumnIndex lastAppliedSelectionEnd = {-1, -1};

        // MarkdownHybrid current line. When the cursor enters a line, this line gets text
        // and used in rendering and measuring
        std::unique_ptr<LineLayoutBase> currentLine;
        // The line currentLine was laid out for. The caret can move to another
        // line before the next render lays that one out (a mouse press moves it,
        // and its release is hit-tested before a frame is drawn): until then
        // currentLine is the old caret line's layout and is not used for the new.
        int currentLineIndex = -1;
        // MarkdownHybrid display-math block holding the caret: every other line of it
        // (fences and LaTeX source) is shown raw too, since in rendered form those lines
        // collapse to zero height. rawBlockLines[k] stands in for line rawBlockStart + k;
        // the caret's own slot is null (currentLine covers it).
        std::vector<std::unique_ptr<LineLayoutBase>> rawBlockLines;
        int rawBlockStart = -1;

        // Input method composition: the text being composed and its caret (a
        // byte offset into it). Shown in currentLine at the caret, never in
        // `lines`. compositionColumn is where it sits in currentLine's layout
        // (a codepoint), set when that layout is built.
        std::string preeditText;
        int preeditCursor = 0;
        int compositionColumn = -1;
        bool HandleComposition(const UCEvent& event);
        void ClearComposition();

        // Cursor / selection state is LineColumnIndex (codepoint-based); see fields above.
        float computedLineHeight = 12;
        float computedLineNumbersWidth = 40;

        // Scrolling
        float horizontalScrollOffset;
        float verticalScrollOffset;
        // The line at the top of the view before a font change, restored by
        // Render() once the layouts are rebuilt (-1: nothing pending).
        int scrollAnchorLine = -1;
        float scrollAnchorFraction = 0.0f;
        void RememberScrollAnchor();
        // Explicit scrolling — the wheel and the ScrollUp/Down/Left/Right API the
        // page keys go through — glides to its target instead of jumping (see
        // UltraCanvasSmoothScroll.h). Following the caret does not: keeping the
        // cursor on screen has to be true the instant the key is handled, so
        // EnsureCursorVisible() cancels any glide and positions the view
        // directly, and so does dragging a scrollbar thumb.
        UltraCanvasSmoothScroll scrollAnimV;
        UltraCanvasSmoothScroll scrollAnimH;
        // The whole rows in a touchpad's travel over the hex view
        UltraCanvasWheelSteps wheelRows;
        // firstVisibleLine / maxVisibleLines removed in Step 8b — pixel-based verticalScrollOffset
        // is now the authoritative scroll state.
        int maxLineWidth;
        Rect2Df visibleTextArea;
        PaintedScrollbar verticalBar, horizontalBar;
        int laidOutBarWidth = -1;   // ScrollbarWidth() when the visible area was worked out
        bool isCursorMoved = false;
        // Accessibility: the text interface, and what assistive technology
        // last heard. A change of text is noted (AnnounceTextChange) and told
        // at the end of the next frame with the caret and the selection
        // (AnnounceAccessibility), after however many edits and steps.
        class AccessibleText;
        std::shared_ptr<AccessibleText> accessibleText;
        void AnnounceTextChange();
        void AnnounceAccessibility();
        bool accessibleTextChanged = false;
        LineColumnIndex announcedCursor = {0, 0};
        LineColumnIndex announcedSelectionStart = LineColumnIndex::INVALID;
        LineColumnIndex announcedSelectionEnd = LineColumnIndex::INVALID;
        bool isTextChanged = false;

        // Spell checking. spellContextId identifies this element to the shared
        // service; it is this pointer's value, which is unique for the lifetime
        // of the element and released in the destructor via CancelContext.
        bool spellCheckEnabled = false;
        std::vector<SpellError> spellErrors;
        // The text spellErrors' offsets refer to; RebaseSpellErrors diffs it
        // against textContent. Only held while there are errors to move.
        std::string spellErrorsText;
        // The job whose result describes the current text. A result for any
        // other job was computed for text that has since changed.
        uint64_t spellPendingJobId = 0;
        uint64_t spellContextId = 0;
        SpellCheckOptions spellOptions;
        bool autoCorrectEnabled = true;
        // Where OpenSpellSuggestions opened the menu last and where the caret
        // was, for the next press to go on from; npos once the text changed.
        size_t lastSuggestionByte = std::string::npos;
        size_t lastSuggestionCaret = std::string::npos;
        // Held so the popup outlives the click that opened it.
        std::shared_ptr<UltraCanvasMenu> spellSuggestionMenu;
        // The read-only Copy / Select All menu, held the same way.
        std::shared_ptr<UltraCanvasMenu> readOnlyMenu;
        bool readOnlyContextMenu = true;
        // The editable area's menu, held the same way.
        std::shared_ptr<UltraCanvasMenu> editMenu;
        bool editContextMenu = true;
        // The destructor clears this so a queued repaint that outlives the
        // element becomes a no-op instead of a dangling call.
        std::shared_ptr<std::atomic<bool>> spellAlive =
                std::make_shared<std::atomic<bool>>(true);

        // Mouse text selection state
        bool isSelectingText = false;
        LineColumnIndex selectionAnchor = {-1, -1};
        // A finger's press that has not moved past the slop yet: its tremor
        // selects nothing. Measured in the window, as the area itself can move
        // under the finger (the keyboard its press raised).
        bool fingerPress = false;
        Point2Di fingerPressAt;
        // ... and landed on the selection, which stays until the finger lifts
        // there (a tap) or drags: resting opens the menu that copies it.
        bool fingerOnSelection = false;
        // The line whose checkbox was pressed, until the button is let go there
        // (which ticks it) or drags away (which selects text); -1 for none.
        // And where in the element that was.
        int pressedCheckboxLine = -1;
        Point2Di checkboxPressAt;

        // Click counting for double/triple click detection
        int clickCount = 0;
        std::chrono::steady_clock::time_point lastClickTime;
        int lastClickX = 0;
        int lastClickY = 0;
        static constexpr int MultiClickDistanceThreshold = 5;
        static constexpr int MultiClickTimeThresholdMs = 400;

        // Properties
        bool isNeedRecalculateVisibleArea;
        bool isNeedRebuildLineLayouts;
        bool isReadOnly;
        bool caretVisible = true;   // opt-out: hide the blinking caret while staying focusable/selectable
        bool displayOnly = false;   // pure viewer: read-only + not focusable
        std::string placeholderText; // grey hint drawn when the document is empty
        bool wordWrap;
        bool highlightCurrentLine;
        bool showHiddenCharacters = false;
        bool hiddenCharacterTooltipShown = false;   // UpdateHiddenCharacterTooltip's, to hide only its own
        // needFirstVisibleLineFixup removed in Step 8b (pixel scroll has no analogous fixup).
        int tabSize = 4;
 
        // Style
        TextAreaStyle style;
        MarkdownHybridStyle markdownStyle;

        // Syntax highlighter
        std::unique_ptr<SyntaxTokenizer> syntaxTokenizer;

        // Cached syntax tokenizer for markdown code block highlighting
        std::unique_ptr<SyntaxTokenizer> codeBlockTokenizer;
        std::string codeBlockTokenizerLang;
        std::string indentedCodeLanguage;   // SetIndentedCodeLanguage; "" = guess per block
        // Colour one line of a Markdown code block (fenced or indented) in
        // `language`, continuing the line state from the code line above.
        // An empty or unknown language leaves the line plain.
        void HighlightCodeBlockLine(CodeLayout* cl, const std::string& text,
                                    const std::string& language, int lineIndex);
        // The language of the indented block whose text starts at lineIndex
        // (SetIndentedCodeLanguage unset): see the definition for the order.
        std::string GuessIndentedCodeLanguage(const std::string& blockText, int lineIndex);

        void InvalidateLineLayout(int logicalLine);
        void InvalidateLineLayoutsFrom(int fromLine);
        void InsertLineLayoutEntry(int logicalLine);  // insert nullptr at index (new line)
        void RemoveLineLayoutEntry(int logicalLine);  // erase entry (line deleted/merged)

        // Re-shard a single entry to honor the <= hardLimit invariant. Inserts extra
        // continuation segments after 'lineIndex' if needed; updates lineLayouts
        // accordingly. Returns the number of NEW entries inserted (0 if unchanged).
        int ReshardSegment(int lineIndex);

        // Selection rendering via Pango background-color attributes on each affected layout.
        // ApplyLineSelectionBackground is called from MakeLineLayout after layout construction;
        // it inserts a background-color attribute on the byte range of this line that falls
        // inside the current selection. When selection changes, ReconcileLayoutState
        // invalidates the union of old+new selected line ranges so MakeLineLayout runs again.
        void ApplyLineSelectionBackground(LineLayoutBase* ll, int lineIndex);
        // The part of line `lineIndex` (codepoints) the selection covers; false
        // when none of it is selected. A line the selection runs through is
        // selected even when empty (startCp == endCp).
        bool GetLineSelectionRange(int lineIndex, int& startCp, int& endCp) const;
        // Tints the whole row of a line that shows none of its own text (a rule,
        // a table's separator, a picture, a display formula) while it is selected.
        void DrawBlockSelection(IRenderContext* ctx, LineLayoutBase* ll, int lineIndex);
        // Search-match backgrounds of one line, applied before the selection so
        // the current match (the selection) shows over them.
        void ApplyLineSearchHighlights(LineLayoutBase* ll, int lineIndex);
        // Paints [startCp, endCp) of a real line (codepoints) in color.
        void ApplyLineBackgroundRange(LineLayoutBase* ll, int lineIndex,
                                      int startCp, int endCp, const Color& color);

        // Called at the top of UpdateLineLayouts each frame. Detects cursor-line
        // changes (to swap in/out MarkdownHybrid raw-editing mode) and selection-range changes
        // (to rebuild affected line layouts with fresh background-color attributes).
        void ReconcileLayoutState();

        // If editedLine holds a stash, move it back into lineLayouts[editedLineIndex] when
        // the raw text hasn't changed, or discard it otherwise (forcing a rebuild). Called on
        // cursor-line change and on focus loss.
        void RestoreEditedLine();

        // Search state
        std::string lastSearchText;
        int lastSearchPosition;
        bool lastSearchCaseSensitive;
        int incrementalSearchAnchor = -1;  // caret anchor for IncrementalFind (grapheme; byte in hex)
        
        // Search highlights (grapheme positions: start, end)
        std::vector<std::pair<int, int>> searchHighlights;
        // The same matches split per line, sorted by line, for the text views.
        struct SearchHighlightSegment { int lineIndex; int startCp; int endCp; };
        std::vector<SearchHighlightSegment> searchHighlightSegments;
        // Term and case of the live highlights; empty when none are shown.
        std::string searchHighlightText;
        bool searchHighlightCaseSensitive = false;
        void RecomputeSearchHighlights();
        void BuildSearchHighlightSegments();
        // A document this big re-finds its marks once typing pauses, not on
        // every keystroke: each search is a full pass over the text.
        static constexpr size_t searchHighlightDeferBytes = 256 * 1024;
        static constexpr unsigned int searchHighlightDeferMs = 200;
        TimerId searchHighlightTimer = InvalidTimerId;
        void ScheduleSearchHighlightRecompute();
        void CancelSearchHighlightRecompute();

        // Undo/Redo stacks. Positions are stored as LineColumnIndex (authoritative since Step 8b).
        struct TextState {
            std::string text;
            LineColumnIndex cursorPosition{0, 0};
            LineColumnIndex selectionStart{-1, -1};
            LineColumnIndex selectionEnd{-1, -1};
            // The edit that follows this state (undo) or led to it (redo).
            TextEditKind kind = TextEditKind::Edit;
            std::string editText;
            std::string editReplacement;
            bool autoCorrected = false;   // the edit was the spell checker's, not the user's
        };
        std::vector<TextState> undoStack;
        std::vector<TextState> redoStack;
        const size_t maxUndoStackSize = 100;
        // The EditStep being made (depth > 0) and the run of typing or
        // deleting the next keystroke may join.
        int editStepDepth = 0;
        bool editStepSaved = false;
        bool editStepJoin = false;
        bool editStepPrepend = false;
        TextEditKind editStepKind = TextEditKind::Edit;
        std::string editStepText;
        std::string editStepReplacement;
        bool editRunOpen = false;
        size_t editRunStackSize = 0;
        LineColumnIndex editRunEnd{-1, -1};
        TextState CurrentState() const;
        // False while AppendText adds the program's text: SaveState records
        // nothing (each step is a full copy of the text).
        bool recordingUndo = true;

        // Line ending type
        LineEndingType lineEndingType = GetSystemDefaultLineEnding();

        // Bookmarks
        std::vector<int> bookmarks;

        // Error/Warning markers
        struct Marker {
            enum Type { Error, Warning, Info };
            Type type;
            int line;
            std::string message;
        };
        std::vector<Marker> markers;
        void DrawMarkerUnderlines(IRenderContext* ctx);
        void DrawMarkerBar(IRenderContext* ctx, int lineIndex, const Rect2Dd& gutterLineRect);
        // The marker a line shows: an error before a warning; null without one.
        const Marker* MarkerOfLine(int lineIndex) const;
        void UpdateMarkerTooltip(const UCEvent& event);
        bool markerTooltipShown = false;            // UpdateMarkerTooltip's, to hide only its own

    public:
        // Markdown interaction callbacks
        using MarkdownLinkClickCallback = std::function<void(const std::string& url)>;
        using MarkdownImageClickCallback = std::function<void(const std::string& imagePath, const std::string& altText)>;
        MarkdownLinkClickCallback onMarkdownLinkClick;
        MarkdownImageClickCallback onMarkdownImageClick;
        /**
         * @brief Check if hybrid markdown mode is enabled
         * @return true if hybrid markdown mode is active
         */
        bool IsMarkdownHybridMode() const { return editingMode == TextAreaEditingMode::MarkdownHybrid; }
        /**
         * @brief Handle click on markdown link or image
         * @param mouseX Mouse X coordinate
         * @param mouseY Mouse Y coordinate
         * @return true if a clickable markdown element was hit
         */
        bool HandleMarkdownClick(int mouseX, int mouseY);

        /**
         * @brief Handle hover over markdown elements (updates cursor, shows
         *        footnote / abbreviation / anchor tooltips)
         * @param event The mouse move: its pointer (element coordinates) finds
         *        the element, its pointerWindow places the tooltip
         * @return true if hovering over a clickable element
         */
        bool HandleMarkdownHover(const UCEvent& event);

        void SetDocumentFilePath(const std::string& path) { documentFilePath = path; }
        std::string GetDocumentFilePath() const { return documentFilePath; }

        // Base directory for resolving relative markdown image paths. When empty, the directory
        // of documentFilePath is used; if that is also empty, GetResourcesDir() is the fallback.
        void SetMarkdownBaseDirectory(const std::string& dir) {
            markdownBaseDirectory = dir; isNeedRebuildLineLayouts = true; RequestRedraw();
        }
        std::string GetMarkdownBaseDirectory() const { return markdownBaseDirectory; }

        // When true (default), clicking a rendered markdown image opens it full size in a
        // built-in fullscreen viewer (unless a custom onMarkdownImageClick handler is set).
        void SetMarkdownImageFullscreenEnabled(bool enabled) { markdownImageFullscreenEnabled = enabled; }
        bool IsMarkdownImageFullscreenEnabled() const { return markdownImageFullscreenEnabled; }

        // ===== EDITING MODE PUBLIC API =====
        void SetEditingMode(TextAreaEditingMode mode);
        bool IsHexMode() const { return editingMode == TextAreaEditingMode::Hex; }
        TextAreaEditingMode GetEditingMode() const { return editingMode; }
        void SetRawBytes(const std::vector<uint8_t>& bytes);
        std::vector<uint8_t> GetRawBytes() const;
        int GetHexCursorByteOffset() const { return hexCursorByteOffset; }

    protected:
        /**
         * @brief Draw text with hybrid markdown rendering
         * 
         * Renders current line as syntax-highlighted raw text,
         * and all other lines as formatted markdown.
         */
        // DrawMarkdownHybridText removed in Step 8 — MD block rendering runs through
        // MakeMarkdownLineLayout + RenderLineLayout.
        
        // Iterates each cached LineLayoutBase's hitRects (layout-local) and translates them to
        // screen coords to perform hit-testing at the given screen position. Returns a pointer
        // to the matching rect or nullptr. The pointer is only valid until the layout cache is
        // invalidated, so callers should use it immediately and not store it.
        const MarkdownHitRect* FindHitRectAtScreenPos(int mouseX, int mouseY) const;

        // The line whose checkbox a press at this point in the element is on,
        // -1 for none or in a read-only area. A finger may miss by more.
        int FindCheckboxAt(const Point2Di& point, bool finger);
        // A press on a checkbox: remembered, and ticked when it is let go there.
        bool PressCheckbox(const UCEvent& event);

        /**
         * @brief Check if a line is a markdown list item
         * @param line Line to check
         * @return true if line starts with list marker
         */
        bool IsMarkdownListItem(const std::string& line) const;
        
        /**
         * @brief Trim whitespace from string
         * @param str String to trim
         * @return Trimmed string
         */
        std::string TrimWhitespace(const std::string& str) const;

        // ===== HEX MODE PROTECTED METHODS =====
        // Hex rendering
        void DrawHexView(IRenderContext* ctx);
        void DrawHexAddresses(IRenderContext* ctx);
        void DrawHexBytes(IRenderContext* ctx);
        void DrawHexAscii(IRenderContext* ctx);
        void DrawHexSelection(IRenderContext* ctx);
        void DrawHexCrossHighlight(IRenderContext* ctx);
        void DrawHexSearchHighlights(IRenderContext* ctx);
        void UpdateHexCaret(IRenderContext* ctx);
        void DrawHexCurrentRowHighlight(IRenderContext* ctx);
        void CalculateHexLayout();

        // Hex events
        bool HandleHexKeyDown(const UCEvent& event);
        bool HandleHexMouseDown(const UCEvent& event);
        bool HandleHexMouseMove(const UCEvent& event);

        // Hex editing
        void HexOverwriteNibble(int nibbleValue);
        void HexOverwriteAscii(char ch);
        void HexDeleteByte();
        void HexDeleteByteBackward();
        void HexSaveState();
        void HexUndo();
        void HexRedo();

        // Hex cursor
        void HexMoveCursorLeft(bool selecting = false);
        void HexMoveCursorRight(bool selecting = false);
        void HexMoveCursorUp(bool selecting = false);
        void HexMoveCursorDown(bool selecting = false);
        void HexMoveCursorPageUp(bool selecting = false);
        void HexMoveCursorPageDown(bool selecting = false);
        void HexMoveCursorToRowStart(bool selecting = false);
        void HexMoveCursorToRowEnd(bool selecting = false);
        void HexEnsureCursorVisible();

        // Hex helpers
        int HexGetRowForByte(int byteOffset) const;
        int HexGetColumnForByte(int byteOffset) const;
        std::pair<int,int> HexHitTestPoint(int mouseX, int mouseY) const;
        static std::string HexFormatAddress(int offset);
        static std::string HexFormatByte(uint8_t byte);
        static char HexPrintableChar(uint8_t byte);

    private:
        // Editing mode (PlainText, MarkdownHybrid, Hex)
        TextAreaEditingMode editingMode = TextAreaEditingMode::PlainText;
        // Clickable hit regions now live on each LineLayoutBase's `hitRects` vector in layout-local
        // coords. FindHitRectAtScreenPos translates + tests them. Legacy markdownHitRects removed.
        // Abbreviation definitions: abbreviation -> expansion text
        std::unordered_map<std::string, std::string> markdownAbbreviations;
        // Per-logical-line flag: true if line is an abbreviation definition (hidden from rendering)
        std::vector<bool> isAbbreviationDefinitionLine;
        // Footnote definitions: label -> content text
        std::unordered_map<std::string, std::string> markdownFootnotes;
        // Per-logical-line flag: true if line is a footnote definition (hidden from rendering)
        std::vector<bool> isFootnoteDefinitionLine;
        // Markdown anchor registry: anchor ID -> logical line number (rebuilt each render frame)
        std::unordered_map<std::string, int> markdownAnchors;
        // Backlink map: anchor ID -> source logical line (only for anchors with exactly 1 reference)
        std::unordered_map<std::string, int> markdownAnchorBacklinks;
        // Per-logical-line flag: true if line is a definition list term (rendered bold)
        std::vector<bool> isDefinitionTermLine;
        // Per-logical-line flag: true if line is hidden (lazy continuation merged into definition)
        std::vector<bool> isDefinitionHiddenLine;
        // Per-logical-line flag: true if line is a continuation paragraph of a definition
        std::vector<bool> isDefinitionContinuationLine;
        // Per-logical-line: for ": " lines, the full merged text (including lazy continuations)
        std::vector<std::string> definitionMergedText;
        // Path of the currently loaded document (for resolving relative image paths)
        std::string documentFilePath;
        // Optional explicit base directory for relative markdown image paths (overrides the
        // directory derived from documentFilePath when set). See SetMarkdownBaseDirectory.
        std::string markdownBaseDirectory;
        // Built-in lightbox image viewer (shared component; owns its window and
        // reuses it across opens). Lazily created on first image click.
        std::shared_ptr<UltraCanvasImageViewer> markdownImageViewer;
        bool markdownImageFullscreenEnabled = true;
        // Per-display-line cumulative Y offset from block images (rebuilt each frame)
        std::vector<int> markdownLineYOffsets;

        // ===== HEX MODE STATE =====
        std::vector<uint8_t> hexBuffer;
        int hexCursorByteOffset = 0;
        bool hexCursorInAsciiPanel = false;   // false=hex panel, true=ASCII panel
        int hexCursorNibble = 0;              // 0=high, 1=low nibble (hex panel only)
        int hexSelectionStart = -1;
        int hexSelectionEnd = -1;
        bool hexIsSelectingWithMouse = false;
        int hexSelectionAnchor = -1;

        // Hex layout (recomputed on resize)
        int hexBytesPerRow = 16;
        int hexAddressWidth = 0;
        int hexByteWidth = 0;
        int hexAsciiCharWidth = 0;
        int hexPanelStartX = 0;
        int hexAsciiPanelStartX = 0;
        int hexRowHeight = 0;
        int hexTotalRows = 0;
        int hexFirstVisibleRow = 0;
        int hexMaxVisibleRows = 0;
        Rect2Di hexVisibleArea;

        // Hex undo
        struct HexState {
            std::vector<uint8_t> data;
            int cursorByteOffset;
            bool cursorInAsciiPanel;
            int selectionStart;
            int selectionEnd;
        };
        std::vector<HexState> hexUndoStack;
        std::vector<HexState> hexRedoStack;

    };
} // namespace UltraCanvas
