// include/UltraCanvasRichTextEdit.h
// UltraCanvasRichTextEdit — the WYSIWYG editing element: the caret sits in
// rendered text, and bold is a state of the selection rather than two
// asterisks in the buffer.
//
// It edits a UCRichDocument through UCRichDocumentEditor (which owns every
// editing rule and the undo history, UI-free) and renders each block through
// one ITextLayout carrying the runs' formatting as text attributes. That is
// what separates it from UltraCanvasTextArea: the TextArea edits plain text
// and re-derives formatting from Markdown every frame, so anything Markdown
// cannot spell cannot be typed; here the formatting lives in the document.
//
// The element performs no file I/O, exactly like the TextArea: applications
// load and save through UltraCanvasFileLoader::LoadTextDocument /
// UCWordDocumentIO and hand the resulting document over with SetDocument.
//
// Toolbars are NOT drawn by this element — build them from UltraCanvasToolbar,
// UltraCanvasDropdown, UltraCanvasButton and UltraCanvasColorPicker, and drive
// them from GetFormatState() plus the formatting methods below.
//
// Version: 1.34.0 - the scrollbars are the theme's (RichTextEditStyle::scrollbarStyle for the width): stronger
//                  under the pointer, a click on the track turns a page
// Version: 1.33.0 - onChartActivated: a double-click on a chart selects it and gives it to the host (its
//                   data), instead of opening the chart's frame for words
// Version: 1.32.0 - RequestSpellCheck, BuildSpellingMenuItems, BuildSpellSuggestionItems, onSpellCheckChange: the
//                   spelling entries of an application's own menu and toolbar, as UltraCanvasSpreadsheet has them
// Version: 1.31.0 - a misspelled word is corrected once it has been typed (SetAutoCorrectEnabled, with
//                   UltraCanvasSpellChecker's SpellAutoCorrectOptions); F7 opens the suggestions at a misspelled
//                   word (OpenSpellSuggestions), the context-menu key and Shift+F10 the context menu at the caret
//                   (OpenContextMenuAtCaret); a correction leaves the caret and the view where they were; text
//                   deleted with changes tracked is not checked
// Version: 1.30.0 - tables: the columns' lines are dragged with the pointer (their widths, one undo step); the
//                   view's own grid is one continuous grid; SetCellBorders, RestyleCellBorders, GetCellBorders,
//                   ApplyTableDesign, shading of a row, a column or the table (RichTableScope), InsertTable with
//                   a look of its own (RichTableDesign), SetTableColumnWidths
// Version: 1.29.0 - Paste takes a clipboard picture and picture files copied in a file manager; a drop and
//                   InsertImageFromFile / InsertInlineImageFromFile take every picture type this build
//                   reads (UltraCanvasOfficeClipboard.h: LoadOfficePicture) and refuse a file that is none
// Version: 1.28.0 - a chart selected like a picture, for a host's Chart panel: GetSelectedChartFrame,
//                   GetSelectedChart, SelectChart, SetSelectedChart (one undo step; the engine's chart made
//                   again), RemoveSelectedChart; InsertChart(..., select)
// Version: 1.27.0 - what the tool panels show and set: GetEffectiveParagraphFormat (the values as they
//                   apply: the paragraph's, its style's, the view's own spacing), GetEffectiveTableProperties
//                   (the view's grid line and padding where the document states none), GetListMarker /
//                   SetListMarker / EndList, GetCellShading / SetCellShading; a paragraph's spacing taken
//                   from its style where it states none, a cell's fill drawn on the view's grid too
// Version: 1.26.0 - GetImageDisplaySize, GetImageNaturalSize: a picture's size as laid out, in points
//                   (its own pixel size where it states 0), and at 100 %
// Version: 1.25.0 - FontReport::namedFamilies: every family the document names, for a font list's
//                   "in this document" section (UltraCanvasFontPicker)
// Version: 1.24.0 - ZoomFit::WidthShare, ZoomToWidthShare: the page fills a share of the view's width,
//                   centred, and keeps fitting as the element is resized
// Version: 1.23.0 - page view: a white page on a grey desk in the light theme (FromTheme: the paper
//                   the lighter of well and panel, the desk a shade darker; role "rich-text.desk")
// Version: 1.22.1 - a paragraph's last line as tall as its others (its fonts' height times the line
//                   spacing, line gap included); "at least" measured against the font's own line
// Version: 1.22.0 - what a navigator needs (UltraCanvasDocumentNavigator.h): AddDocumentObserver /
//                   RemoveDocumentObserver, more than one listener to edits and caret moves;
//                   GoToPosition, GoToRange; MoveHeadingSection, MoveHeadingSectionUp / Down,
//                   ChangeHeadingSectionLevel on the body, each one undo step
// Version: 1.21.0 - what the document dialogs (UltraCanvasRichTextEditDialogs.h) set, each one undo
//                   step: SetParagraphFormat, SetPageSetup, SetTableProperties,
//                   SetSelectedImageWrap; InsertNote with its text; GoToPreviousChange,
//                   GoToNextComment / GoToPreviousComment / GoToComment
// Version: 1.20.0 - InsertChart; Paste takes a chart copied from a spreadsheet (UltraCanvasOfficeClipboard.h)
// Version: 1.19.0 - RichTextEditStyle::adaptDocumentColors; AdaptDocumentColorToPage
// Version: 1.18.0 - chartCache: a frame's chart drawn by the chart engine
// Version: 1.17.1 - layoutStatedLines
// Version: 1.17.0 - a frame standing in a line (a table nested in a cell) is edited in place
//                   (InlineFrameRect, FurnitureEditState::frameHostBlock)
// Version: 1.16.0 - tables nested in cells and drawings in a body line stand in the line; PlaceCellFloats
//                   (headers and footers too); a print is on white paper
// Version: 1.15.0 - a table cell floats what its text ignores (PlacedFloat::inCell, a turned picture's
//                   rotationDeg) and keeps a frame or drawing in its line (InlineImage::frameContent)
// Version: 1.14.0 - a section's own header, footer and page margins are laid out and edited
//                   (PageFrame::furnitureSet)
// Version: 1.13.1 - PlacedFloat::wordsOnly: a frame anchored in the frame being edited shows its words
//                   (LayoutAnchoredFrameWords: its paragraphs and those in its drawing's shapes)
// Version: 1.13.0 - EditFrame / IsEditingFrame: a text frame's words edited in place
// Version: 1.12.0 - PlacedFloat::inFooter: a header's or footer's floats picked up while it is edited
// Version: 1.11.0 - floating frames and drawings selected, moved and resized like pictures;
//                   gradient fills; GetFloatRectForTest
// Version: 1.10.0 - DrawShape / TraceShape: a drawing's shapes (RichTextFrame::shapes)
// Version: 1.9.0 - RichTextEditStyle::FromTheme, ApplyTheme: the edit follows the theme (its chrome and inks;
//                  the document's fonts stay); a SetStyle by hand stops the following
// Version: 1.8.0 - a run's own letter spacing (RichTextRun::letterSpacingPt) is drawn
// Version: 1.7.0 - RichTextEditStyle::letterSpacing: the whole text tracked wider or tighter
// Version: 1.6.0 - spell marks move with an edit instead of vanishing below the caret;
//                 onSpellLanguageSuggested
// Version: 1.5.0 - SetHighlightColor: the background behind the selected text
// Version: 1.4.0 - GetFontReport and the font notice: the fonts a document needs that the
//                  computer lacks, each a link to the page it is downloaded from
// Version: 1.3.0 - SetZoomRange: follow a canvas zoom beyond 0.25 to 5;
//                  ApplyCharFormat: set formatting exactly
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasRichDocumentEditor.h"
#include "UltraCanvasScrollbarPainter.h"
#include "UltraCanvasSpellChecker.h"
#include "UltraCanvasInlineMath.h"
#include "UltraCanvasTheme.h"   // AdaptDocumentColorToPage
#include "UltraCanvasFontCoverage.h"
#include "UltraCanvasTimer.h"

#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace UltraCanvas {

class UltraCanvasChartEngineElement;      // Plugins/Charts/Engine: draws a document's charts

// ===== STYLE =====

struct RichTextEditStyle {
    // Base typography. A run with no fontFamily / fontSizePt of its own
    // inherits these, which is what "inherit" means in UCRichDocument.
    FontStyle baseFont;
    std::string codeFontFamily = "Courier New";

    Color textColor = Color(20, 20, 20);
    Color backgroundColor = Color(255, 255, 255);
    Color selectionColor = Color(180, 212, 253);
    Color cursorColor = Color(0, 0, 0);
    Color linkColor = Color(0, 102, 204);
    Color quoteBarColor = Color(200, 200, 200);
    Color quoteTextColor = Color(90, 90, 90);
    Color codeTextColor = Color(50, 50, 50);
    Color codeBackgroundColor = Color(246, 246, 246);
    Color codeBorderColor = Color(220, 220, 220);
    Color ruleColor = Color(200, 200, 200);
    Color pageBreakColor = Color(170, 170, 170);
    Color listMarkerColor = Color(80, 80, 80);
    Color tableBorderColor = Color(200, 200, 200);   // grid of tables without document borders
    Color tableGuideColor = Color(225, 225, 225);    // borderless document cells, editable view only
    Color imagePlaceholderColor = Color(150, 150, 150);
    Color borderColor = Color(170, 170, 170);
    // Page view: the desk around the pages, the paper, and its shadow.
    Color deskColor = Color(212, 212, 212);
    Color pageColor = Color(255, 255, 255);
    Color pageShadowColor = Color(0, 0, 0, 40);
    Color pageMarginGuideColor = Color(210, 210, 210);  // text area corners, editable view only

    // Heading sizes as multiples of the base font size (H1..H6).
    std::array<float, 6> headingSizeMultipliers = {2.0f, 1.6f, 1.35f, 1.2f, 1.1f, 1.0f};
    bool headingsBold = true;

    // Nested bullet characters (level 0, 1, 2+; UTF-8). These three are drawn
    // as shapes (the bundled UI font has no ◦ or ▪); any other string is
    // drawn as text.
    std::array<std::string, 3> bulletCharacters = {
        "\xe2\x80\xa2",         // •
        "\xe2\x97\xa6",         // ◦
        "\xe2\x96\xaa"          // ▪
    };

    float padding = 8.0f;             // inside the element, around the page
    float listIndent = 24.0f;         // per nesting level
    float quoteIndent = 16.0f;
    float codeIndent = 12.0f;
    float blockSpacing = 6.0f;        // between blocks that state no spacing of their own
    float defaultTabStop = 36.0f;     // tab interval when the document states none
    float paragraphLeading = 0.0f;    // extra leading inside a paragraph
    // Extra room between every two letters, in pixels at 100% (CSS
    // letter-spacing, a drawing's tracking): the whole text, under what its
    // runs set (a run with a letterSpacingPt of its own keeps that). 0, the
    // default, is the font's own spacing.
    float letterSpacing = 0.0f;
    ScrollbarStyle scrollbarStyle = GetDefaultScrollbarStyleOr(ScrollbarStyle::Default());
    float pageGap = 16.0f;            // page view: desk between and around pages
    bool drawBorder = true;
    // A document states its colours for white paper. On a dark page (a dark
    // theme) they are fitted to it: lightness turned over, hue kept - black
    // text reads in the view's ink, a pale cell fill becomes a dark one.
    // false = always the document's own colours. Pictures are never changed,
    // and print and PDF export are on white paper with the document's colours.
    bool adaptDocumentColors = true;
    // Comments: the text they are on, and the pane beside the text.
    Color commentHighlightColor = Color(255, 236, 160);
    Color commentPaneColor = Color(238, 238, 238);
    Color commentBoxColor = Color(255, 255, 250);
    Color commentBorderColor = Color(222, 170, 40);
    Color commentAuthorColor = Color(150, 100, 0);
    float commentPaneWidth = 230.0f;
    // Tracked changes: inserted text underlined, deleted text struck through.
    Color insertionColor = Color(0, 105, 180);
    Color deletionColor = Color(185, 30, 30);    // The notice along the top naming the fonts the document needs that the
    // computer lacks (GetFontReport).
    Color fontNoticeColor = Color(255, 244, 214);
    Color fontNoticeBorderColor = Color(230, 180, 80);
    Color fontNoticeTextColor = Color(110, 70, 0);

    // The theme's roles over a base's own typography and metrics: the well
    // for the text; in page view the lighter of the well and the panel for the
    // page and the panel a shade darker for the desk (the element roles
    // "rich-text.page" and "rich-text.desk" where a theme wants others), ink and
    // the caret in ink, the soft accent for the selection, the accent for
    // links, muted ink for quotes and list markers, the panel with hairlines
    // for code, control-border rules and table grids, hairline guides; the
    // comment, tracked-change and font-notice colours keep their own
    // meaning. The document's fonts (baseFont, codeFontFamily) are the
    // document's: they stay
    static RichTextEditStyle FromTheme(const UltraCanvasTheme& theme, const RichTextEditStyle& base);
    static RichTextEditStyle FromTheme(const UltraCanvasTheme& theme) { return FromTheme(theme, RichTextEditStyle()); }
    static RichTextEditStyle FromTheme() { return FromTheme(UltraCanvasTheme::Current()); }
};

// A clickable region inside a rendered block (hyperlinks today).
struct RichTextHitRect {
    Rect2Df bounds;                   // content coordinates, before scrolling
    std::string linkTarget;
    int blockIndex = 0;
};

// ===== THE ELEMENT =====

class UltraCanvasRichTextEdit : public UltraCanvasUIElement {
public:
    UltraCanvasRichTextEdit(const std::string& name, float x, float y, float width, float height);
    UltraCanvasRichTextEdit(const std::string& name, float width, float height)
        : UltraCanvasRichTextEdit(name, -1, -1, width, height) {}
    explicit UltraCanvasRichTextEdit(const std::string& name)
        : UltraCanvasRichTextEdit(name, -1, -1, -1, -1) {}
    ~UltraCanvasRichTextEdit() override;

    // ===== ELEMENT PROTOCOL =====
    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    bool OnEvent(const UCEvent& event) override;
    void Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) override;
    bool AcceptsFocus() const override { return !readOnly; }
    // An input method's composition is shown in the text, underlined, at the
    // caret (TextComposition events), not in a window of its own.
    bool DrawsTextComposition() const override { return !readOnly; }

    // ===== ACCESSIBILITY =====
    // A document to a screen reader: its text is the paragraphs one per line
    // (a table's cells separated by tabs, its rows by line breaks), with the
    // caret, selection, character positions and formatting (headings, lists,
    // links, tracked changes, comments, spelling errors) of each part. Edits
    // and caret moves are announced through UltraCanvasAccessibility.
    AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Document; }
    std::string GetAccessibleName() const override;
    IAccessibleText* GetAccessibleTextInterface() override;
    const std::string& GetCompositionText() const { return preeditText; }

    // ===== DOCUMENT =====
    // The element shares ownership of the document, so an application can keep
    // holding it (to save it, or to re-emit blocks the editor never touched).
    void SetDocument(std::shared_ptr<UCRichDocument> document);
    // The document - also while a header or footer is being edited, when the
    // editing core (GetEditor) is working on that header's blocks instead.
    const std::shared_ptr<UCRichDocument>& GetDocument() const {
        return furnitureEdit ? furnitureEdit->bodyEditor.GetDocument() : editor.GetDocument();
    }
    // Convenience for simple cases and for tests.
    void SetMarkdown(const std::string& markdown, const std::string& baseDirectory = "");
    std::string GetMarkdown() const { return GetDocument()->ToMarkdown(); }
    std::string GetPlainText() const { return GetDocument()->ToPlainText(); }
    void Clear();

    // The editing core, for callers that need positions or block access
    // directly. Mutating it is fine; call InvalidateDocument() afterwards.
    UCRichDocumentEditor& GetEditor() { return editor; }
    const UCRichDocumentEditor& GetEditor() const { return editor; }
    // Drops every cached layout and re-measures on the next render.
    void InvalidateDocument();
    // Drops the cached layout of one block (after an edit inside it).
    void InvalidateBlock(int blockIndex);

    bool IsModified() const {
        return editor.IsModified() || (furnitureEdit && furnitureEdit->bodyEditor.IsModified());
    }
    void SetModified(bool modified) {
        editor.SetModified(modified);
        if (furnitureEdit) furnitureEdit->bodyEditor.SetModified(modified);
    }

    // ===== HEADERS AND FOOTERS =====
    // Double-click a page's header or footer (or its top or bottom margin, to
    // make one) to edit it; Escape, or a click in the body, goes back. While
    // it is edited the body is shown greyed, and everything - typing,
    // formatting, pictures, tables, page fields, undo - acts on the header or
    // footer. A document whose first page differs (firstPageDiffers) has two
    // of each; page 0 edits the first page's. Changes go into the document as
    // they are made. Outside page view, the one header and footer above and
    // below the body can be edited the same way.
    bool EditHeader(int pageIndex = 0);
    bool EditFooter(int pageIndex = 0);
    // Footnotes and endnotes. Footnotes are drawn at the foot of the page
    // their reference is on (below a short rule; the page's text makes room),
    // endnotes after the body - outside page view, both after the body.
    // Inserting one puts its reference at the caret and opens the note for
    // typing; double-clicking a note (or its reference) edits it, Escape goes
    // back. The marks number themselves: footnotes 1, 2, 3, endnotes i, ii.
    bool InsertFootnote();
    // A footnote or endnote at the caret holding `text`; with no text it
    // opens for typing, as InsertFootnote does. Returns the note's index, or
    // -1.
    int InsertNote(RichNote::Kind kind, const std::string& text);
    bool InsertEndnote();
    bool EditNote(int noteIndex);
    bool IsEditingNote() const { return furnitureEdit && furnitureEdit->noteIndex >= 0; }
    // A floating text frame's (or a drawing's) words, edited in place: a
    // double-click on the frame opens them where it stands, a click outside
    // it or Escape goes back; they are written into UCRichDocument::frames.
    bool EditFrame(int frameIndex);
    bool IsEditingFrame() const { return furnitureEdit && furnitureEdit->frameIndex >= 0; }
    bool IsEditingHeaderOrFooter() const { return furnitureEdit != nullptr; }
    bool IsEditingFooter() const { return furnitureEdit && furnitureEdit->footer; }
    void FinishHeaderFooterEditing();
    std::function<void(bool editing)> onHeaderFooterEditingChanged;

    // ===== MODE =====
    void SetReadOnly(bool value);
    bool IsReadOnly() const { return readOnly; }

    // Page view, like a word processor's print layout: the document's pages
    // (UCRichDocument::page - A4 with 2 cm margins when it states none) drawn
    // on a desk, each with its header and footer, and the text column as wide
    // as the page's. Blocks move to the next page whole; a page break starts
    // one. Off (the default), the text fills the element and a document's
    // first-page header and footer sit above and below it.
    void SetPageView(bool enabled);
    bool IsPageView() const { return pageView; }
    // Pages laid out so far: 1 outside page view.
    int GetPageCount() const { return pageView ? std::max(1, static_cast<int>(pages.size())) : 1; }

    // ===== STYLE =====
    const RichTextEditStyle& GetStyle() const { return style; }
    RichTextEditStyle& GetStyleMutable() { return style; }
    void SetStyle(const RichTextEditStyle& s);
    void ApplyTheme(const UltraCanvasTheme& theme) override { SetStyle(RichTextEditStyle::FromTheme(theme, style)); }

    // ===== EDITING (also the toolbar surface) =====
    void InsertText(const std::string& utf8);
    void SelectAll();
    bool HasSelection() const { return editor.HasSelection(); }
    std::string GetSelectedText() const;
    void Cut();
    void Copy();
    // What the clipboard holds, the first of: a chart copied from a
    // spreadsheet; this editor's own copy, with its formatting; pictures - an
    // image with no text beside it, or picture files copied in a file
    // manager (GetClipboardPictures) - each in the line at the caret;
    // another program's HTML; text.
    void Paste();
    void DeleteSelection();
    bool Undo();
    bool Redo();
    bool CanUndo() const { return editor.CanUndo(); }
    bool CanRedo() const { return editor.CanRedo(); }

    // Character formatting.
    void ToggleBold();
    void ToggleItalic();
    void ToggleUnderline();
    void ToggleStrikethrough();
    void ToggleInlineCode();
    void ToggleSubscript();
    void ToggleSuperscript();
    void SetFontFamily(const std::string& family);
    void SetFontSize(float pt);
    void SetTextColor(const std::string& hexColor);
    // The background behind the text, as a highlighter marks it ("#RRGGBB";
    // empty removes it). Written to HTML as background-color.
    void SetHighlightColor(const std::string& hexColor);
    // Sets what `delta` names exactly - bold on, italic off - where the
    // toggles flip it: a checkbox's state, applied as it reads. Like the
    // others, to the selection, or armed for what is typed next.
    void ApplyCharFormat(const RichCharFormatDelta& delta);
    void SetLink(const std::string& target);
    void ClearFormatting();
    // What a toolbar should show for the current selection.
    RichCharFormatState GetFormatState() const { return editor.GetFormatState(); }

    // Paragraph formatting.
    void SetHeadingLevel(int level);          // 0 = body text
    void SetAlignment(RichTextAlign align);
    // Right-to-left paragraphs (RichDocBlock::rightToLeft): the selected ones
    // start at the right. Text with right-to-left letters is shaped and
    // ordered by the Unicode bidi rules either way, and Left/Right move the
    // caret the way the arrow points in it.
    void SetRightToLeft(bool rightToLeft);
    bool IsRightToLeft() const {
        const RichDocPosition caret = editor.GetCaret();
        return caret.blockIndex >= 0 && caret.blockIndex < editor.GetBlockCount()
               && editor.GetBlock(caret.blockIndex).rightToLeft;
    }
    void ToggleBulletList();
    void ToggleNumberedList();
    void IndentList();
    void OutdentList();
    void IncreaseQuoteLevel();                // quote bars (RichDocBlock::quoteLevel)
    void DecreaseQuoteLevel();
    void ToggleBlockQuote();
    void ToggleCodeBlock(const std::string& language = "");
    // Named styles (UCRichDocument::styles; a word processor's basic set
    // when the document has none). See UCRichDocumentEditor for the rules.
    std::vector<RichStyle> GetStyles() const { return editor.GetStyles(); }
    bool ApplyParagraphStyle(const std::string& id);
    bool ApplyCharacterStyle(const std::string& id);
    bool UpdateStyle(const RichStyle& style);
    bool DeleteStyle(const std::string& id);
    // Makes the caret paragraph's formatting into a new style and gives the
    // paragraph that style; or redefines its current style to match it.
    bool NewStyleFromCaret(const std::string& name);
    bool UpdateStyleFromCaret();
    std::string GetCurrentParagraphStyle() const { return editor.CurrentParagraphStyle(); }
    std::string GetCurrentCharacterStyle() const { return editor.CurrentCharacterStyle(); }
    // Check lists: a box in place of the bullet, ticked by clicking it (or by
    // ToggleCheckedAtCaret, for a keyboard shortcut).
    void ToggleCheckList();
    bool ToggleCheckedAtCaret();
    // The block type at the caret, for a style dropdown.
    RichBlockType GetCurrentBlockType() const;
    int GetCurrentHeadingLevel() const;

    // ===== BOOKMARKS, CROSS-REFERENCES, CAPTIONS, CONTENTS =====
    // See UCRichDocumentEditor. Cross-references, caption numbers and the
    // table of contents' page numbers keep themselves up to date as the
    // document changes (page numbers in page view).
    std::vector<UCRichDocument::BookmarkInfo> GetBookmarks() const { return GetDocument()->Bookmarks(); }
    bool AddBookmark(const std::string& name);
    bool RemoveBookmark(const std::string& name);
    bool InsertCrossReference(const std::string& bookmark, bool pageNumber = false);
    std::string InsertCaption(const std::string& label, const std::string& text = "");
    bool InsertTableOfContents(int maxLevel = 3);
    bool UpdateTableOfContents(int maxLevel = 3);
    // Puts the caret at a bookmark and scrolls it into view. Ctrl+click on a
    // cross-reference, a table of contents entry or a link to "#name" does it.
    bool GoToBookmark(const std::string& name);
    // Puts the caret at a body position (or selects a body range) and
    // scrolls it into view - near the view's top when it was out of view -
    // ending the editing of a header, footer, note or frame first. False
    // when the position is not in the document.
    bool GoToPosition(const RichDocPosition& position);
    bool GoToRange(const RichDocRange& range);

    // ===== HEADING SECTIONS =====
    // A heading with the text and subheadings under it, moved or promoted
    // in the body as a navigator does it (UCRichDocumentEditor, which
    // defines the section): one undo step each, laid out again at once.
    bool MoveHeadingSection(int headingBlock, int beforeBlock);
    bool MoveHeadingSectionUp(int headingBlock);
    bool MoveHeadingSectionDown(int headingBlock);
    bool ChangeHeadingSectionLevel(int headingBlock, int delta);

    // ===== OBSERVERS =====
    // Besides onDocumentChanged and onSelectionChanged (the host's own), any
    // number of listeners - a navigator, an outline, a word count - are told
    // of every change: `documentChanged` true after an edit (undo, a new
    // document, a header's text included), false after the caret or the
    // selection moved. Returns an id for RemoveDocumentObserver. A listener
    // that does not outlive the element removes itself when it goes.
    int AddDocumentObserver(std::function<void(bool documentChanged)> observer);
    void RemoveDocumentObserver(int id);

    // Structure.
    void InsertHorizontalRule();
    void InsertPageBreak();
    // A page number or page count field at the caret: in page view it shows
    // the page it is on (or how many there are), and DOCX/ODT save it as a
    // field, so a word processor numbers it too.
    void InsertPageNumberField();
    void InsertPageCountField();
    // A picture as a paragraph of its own, from a file (UTF-8 path) of any
    // picture type this build reads: kept in its type where the document
    // formats carry it (PNG, JPEG, GIF, BMP, TIFF, SVG, WebP, EMF, WMF), stored
    // as PNG where they do not - HEIC, AVIF, JPEG XL ... (LoadOfficePicture,
    // UltraCanvasOfficeClipboard.h). False for a file that is missing, empty
    // or no picture; nothing is inserted then.
    bool InsertImageFromFile(const std::string& path, const std::string& altText = "");
    void InsertImageFromMemory(const std::string& name, const std::string& mimeType,
                               const std::vector<uint8_t>& data,
                               const std::string& altText = "");
    // The same two, but placing the picture INSIDE the line at the caret
    // rather than as a paragraph of its own.
    bool InsertInlineImageFromFile(const std::string& path, const std::string& altText = "");
    void InsertInlineImageFromMemory(const std::string& name, const std::string& mimeType,
                                     const std::vector<uint8_t>& data,
                                     const std::string& altText = "");
    // A chart in the line at the caret, `widthPt` x `heightPt`
    // (UCRichDocumentEditor::InsertChart). Paste puts one there when the
    // clipboard holds a chart copied from a spreadsheet. `select`: the new
    // chart is selected afterwards, as a click on it selects it (a host's
    // Chart panel then shows it); otherwise the caret stands after it.
    bool InsertChart(const RichChart& chart, float widthPt, float heightPt, bool select = false);

    // ===== PICTURES =====
    // Clicking a picture selects it: a frame with eight handles is drawn round
    // it, and dragging a handle resizes it (a corner keeps its proportions).
    // Delete removes a selected picture, like any selection. Floating text
    // frames and drawings are selected the same way (not one behind the
    // text), and a floating one is moved by dragging it: it keeps the new
    // place as offsets from what it is placed from, which both writers save.
    bool HasSelectedImage() const;
    // {block, 0} for an Image block, the placeholder's offset for a picture
    // in the line (see UCRichDocumentEditor::IsImageAt).
    RichDocPosition GetSelectedImage() const { return selectedImage; }
    // Selects the picture at `image`; false when there is none.
    bool SelectImage(const RichDocPosition& image);
    bool SetSelectedImageSize(float widthPt, float heightPt);
    std::string GetSelectedImageAltText() const;
    bool SetSelectedImageAltText(const std::string& altText);
    // How the text goes round the selected picture, and where a floating one
    // sits (UCRichDocumentEditor::SetImageWrap). One undo step.
    bool GetSelectedImageWrap(RichTextRun::ImageWrap& wrap, RichTextAlign& align) const;
    bool SetSelectedImageWrap(RichTextRun::ImageWrap wrap, RichTextAlign align = RichTextAlign::Left);
    // The size the picture at `image` is laid out at, in points: the size it
    // states (UCRichDocumentEditor::GetImageInfo) where it states one, else -
    // on a side stated as 0, "its own size", which Word and ODF files use for
    // some pictures - its decoded pixels at one to each 1/96 inch, exactly as
    // the layout sizes it. A line or column narrower than that still draws it
    // narrower, keeping its proportions; this is the size the document holds
    // it at. False when nothing is there, or its size is its own and its
    // media cannot be decoded (or it is a text frame or drawing that states
    // no size).
    bool GetImageDisplaySize(const RichDocPosition& image, float& widthPt, float& heightPt) const;
    // Its size at 100 %: its decoded pixels at one to each 1/96 inch,
    // whatever size it states. False when nothing is there or it has no
    // media that decodes (a text frame, a drawing).
    bool GetImageNaturalSize(const RichDocPosition& image, float& widthPt, float& heightPt) const;

    // ===== CHARTS =====
    // A chart (a frame holding a RichChart, RichTextFrame::chart) is selected
    // as a picture is - a click on it, the outline and handles round it,
    // HasSelectedImage true - and these ask for it and change it, for a host's
    // Chart panel. Delete removes a selected chart, like any selection.
    // The frame index of the selected chart; -1 when no chart is selected
    // (nothing, or a picture, a text frame or a drawing).
    int GetSelectedChartFrame() const;
    // The selected chart's data; null when no chart is selected.
    const RichChart* GetSelectedChart() const;
    // Selects the chart of frame `frameIndex` where a run of the body stands
    // for it; false when there is none.
    bool SelectChart(int frameIndex);
    // Gives the selected chart `chart` (UCRichDocumentEditor::SetChart: its
    // kind, title, legend, data), one undo step; the chart engine draws it
    // anew and it stays selected. False when no chart is selected, the
    // element is read-only or nothing changes.
    bool SetSelectedChart(const RichChart& chart);
    // Removes the selected chart from its line, one undo step; false when
    // no chart is selected.
    bool RemoveSelectedChart();

    // ===== PARAGRAPH LAYOUT =====
    // The caret paragraph's indents, spacing, line spacing, alignment and tab
    // stops, and the same given to every paragraph the selection touches (one
    // undo step; see UCRichDocumentEditor::SetParagraphFormat).
    RichParagraphFormat GetParagraphFormat() const { return editor.GetParagraphFormat(); }
    bool SetParagraphFormat(const RichParagraphFormat& format);
    // The same as it is laid out, for a panel that shows the values in
    // effect: what the paragraph states, else its style's, else the view's
    // (UCRichDocumentEditor::GetEffectiveParagraphFormat) - a paragraph that
    // states no spacing has the view's block spacing after it and none
    // before, and single lines. The flags name what the selection's
    // paragraphs disagree on.
    RichParagraphFormatState GetEffectiveParagraphFormat() const;

    // ===== LISTS =====
    // The caret paragraph's list marker (false: no list item; `mixed`: the
    // selection's paragraphs differ), and every paragraph the selection
    // touches given one, or made plain paragraphs again: one undo step each.
    bool GetListMarker(RichListMarker& out, bool& mixed) const { return editor.GetListMarker(out, mixed); }
    bool SetListMarker(const RichListMarker& marker);
    bool EndList();

    // ===== TABLES =====
    // Structural table editing, addressed from the caret: a menu item says
    // "insert row below" and means the row the caret is in, so the element
    // resolves the caret's cell to its grid position and the editing core does
    // the span bookkeeping. Each returns false when the caret is not in a
    // table (or the operation does not apply), which is also what tells a menu
    // whether to offer the item.
    //
    // The lines between a table's columns can be dragged with the pointer
    // (it turns into a left-right arrow over one): the two columns beside a
    // line share their width anew, and the table's right edge - the left one
    // of a table at the right, both of a centred one - sets the last
    // (first) column's width and the table's. One undo step on release,
    // Escape while dragging takes it back; see SetTableColumnWidths.
    void InsertTable(int rows, int columns, bool headerRow = false);
    // With lines and fills of its own (RichTableDesigns): it looks on the
    // page as it does in the saved file.
    void InsertTable(int rows, int columns, const RichTableDesign& design);
    bool IsCaretInTable() const;
    // Geometry of the table the caret is in, for a menu that wants to say
    // "Delete row 2 of 5". Zeroes when the caret is not in a table.
    bool CaretTableGeometry(int& outRows, int& outColumns,
                            int& outRow, int& outColumn) const;

    bool InsertRowAbove();
    bool InsertRowBelow();
    bool InsertColumnLeft();
    bool InsertColumnRight();
    bool DeleteCurrentRow();
    bool DeleteCurrentColumn();
    // Merges the caret's cell with the one to its right / below it. False when
    // there is nothing there, or when the neighbour's own span would have to be
    // cut in half to do it.
    bool MergeWithCellRight();
    bool MergeWithCellBelow();
    // A selection dragged (or Shift+arrowed) from one cell into another is a
    // block of whole cells: Delete empties them, formatting and alignment
    // apply to all of them, Copy copies them as a table, and this merges them
    // into one. False without such a selection.
    bool HasCellSelection() const { return editor.HasCellSelection(); }
    bool MergeSelectedCells();
    bool CanSplitCurrentCell() const;
    bool SplitCurrentCell();
    // The caret's table's width, alignment, header row, borders and cell
    // padding (RichTableProperties); false when the caret is not in a table.
    bool GetTableProperties(RichTableProperties& out) const;
    bool SetTableProperties(const RichTableProperties& properties);
    // The same as the table is drawn: where the document states no lines
    // (borderWidthPt < 0) the width of the view's own grid line, where it
    // states no cell padding the view's default, in points.
    bool GetEffectiveTableProperties(RichTableProperties& out) const;
    // The fill of the caret's cell, or of every selected cell ("#RRGGBB",
    // "" for none; false outside a table or for cells that differ), and
    // the same given to them: one undo step.
    bool GetCellShading(std::string& colour) const { return editor.GetCellShading(colour); }
    bool SetCellShading(const std::string& colour);
    bool GetCellShading(RichTableScope scope, std::string& colour) const { return editor.GetCellShading(scope, colour); }
    bool SetCellShading(RichTableScope scope, const std::string& colour);
    // The lines round and between the cells of a scope - the selected cells
    // (the caret's), their rows, their columns or the whole table: read, set
    // (a width of 0 takes them away), and those already there given another
    // width, style or colour. See UCRichDocumentEditor's of the same names.
    bool GetCellBorders(RichTableScope scope, RichCellBorderState& out) const { return editor.GetCellBorders(scope, out); }
    bool SetCellBorders(RichTableScope scope, const RichTableLines& lines, const RichBorder& line);
    bool RestyleCellBorders(RichTableScope scope, const RichBorder& line, bool width, bool style, bool color);
    // The caret's table given a ready-made look (RichTableDesigns).
    bool ApplyTableDesign(const RichTableDesign& design);
    // The caret's table's column widths (UCRichDocumentEditor::SetTableColumnWidths).
    bool SetTableColumnWidths(const std::vector<float>& widths, std::optional<float> tableWidthPt = std::nullopt);
    // The line between two columns (or the table's edge) at an element-local
    // point that a press there would drag; false for none. `line` counts from
    // the table's left edge: 1 is the right side of the first column.
    bool GetColumnLineAt(const Point2Df& localPoint, int& blockIndex, int& line) const;
    // The width of each column of that table as it is laid out, in points
    // (empty for a block that is no table, or before it is laid out).
    std::vector<float> GetLaidOutColumnWidths(int blockIndex) const;

    // ===== AUTOFORMAT AS YOU TYPE =====
    // On by default: typed quotes become “curly”, "--" a dash, "..." an
    // ellipsis, (c) ©, and "1. ", "- ", "[ ] ", "# " or "> " opening a
    // paragraph make it a list, check list, heading or quote; a paragraph of
    // "---" becomes a rule on Enter. Each correction is its own undo step,
    // so Ctrl+Z straight after takes back just the correction.
    void SetAutoFormatEnabled(bool enabled) { editor.SetAutoFormatEnabled(enabled); }
    bool IsAutoFormatEnabled() const { return editor.IsAutoFormatEnabled(); }
    void SetAutoFormatOptions(const RichAutoFormatOptions& options) { editor.SetAutoFormatOptions(options); }
    const RichAutoFormatOptions& GetAutoFormatOptions() const { return editor.GetAutoFormatOptions(); }

    // ===== SEARCH =====
    // FindNext starts at the end of the selection (so repeated calls walk
    // forwards through matches) and FindPrevious at its start. A match becomes
    // the selection and is scrolled into view.
    void SetFindOptions(const RichFindOptions& options) { findOptions = options; }
    const RichFindOptions& GetFindOptions() const { return findOptions; }
    bool FindNext(const std::string& needle);
    bool FindPrevious(const std::string& needle);
    // Replaces the selection when it already holds a match of `needle`, then
    // moves to the next one — the usual behaviour of a Replace button, which
    // does nothing destructive when the user has not found anything yet.
    bool ReplaceCurrent(const std::string& needle, const std::string& replacement);
    int ReplaceAll(const std::string& needle, const std::string& replacement);
    // How many matches the document holds, for a "3 of 12" readout.
    int CountMatches(const std::string& needle) const;

    // ===== SPELL CHECKING =====
    // Checking runs on the shared UltraCanvasSpellChecker worker thread, over
    // the document's text with blocks joined by '\n' — one job for the
    // document, not one per block. Results are drained while rendering.
    void SetSpellCheckEnabled(bool enabled);
    bool IsSpellCheckEnabled() const { return spellCheckEnabled; }
    void SetSpellCheckOptions(const SpellCheckOptions& options);
    const SpellCheckOptions& GetSpellCheckOptions() const { return spellOptions; }
    // Re-checks now (after changing dictionary or user words).
    void RunSpellCheck();
    // SetSpellCheckEnabled as a menu or a toolbar button runs it: the service
    // is started, and a message says why when there is no dictionary.
    void RequestSpellCheck(bool enabled);
    // Check spelling, correcting as typed, the replacement list, the
    // dictionaries, automatic detection and a recheck: the Spelling entry of
    // an application's own menu.
    std::vector<MenuItemData> BuildSpellingMenuItems();
    // The corrections for the misspelled word at an element-local point, for
    // the top of an application's own context menu; empty when there is none.
    std::vector<MenuItemData> BuildSpellSuggestionItems(const Point2Di& at);
    const std::vector<SpellError>& GetSpellErrors() const { return spellErrors; }
    // The error under an element-local point, or null.
    const SpellError* GetSpellErrorAtPosition(int x, int y);
    // Replaces the flagged word and re-queues a check. The caret keeps its
    // place in the text, unless it is in the word: it then goes behind it.
    bool ApplySpellSuggestion(const SpellError& error, const std::string& replacement);
    // Opens the built-in suggestion popup for a right-click; false when the
    // click was not on a flagged word, so a host can show its own menu.
    bool ShowSpellSuggestionMenu(const UCEvent& event);

    // Opens the context menu at a misspelled word with its first suggestion
    // highlighted, so the arrow keys and Enter choose the correction: what the
    // key set with UltraCanvasSpellChecker::SetSuggestionShortcut (F7) does.
    // Which word, and the rest, as UltraCanvasTextArea::OpenSpellSuggestions.
    bool OpenSpellSuggestions();
    // The context menu at the caret, which the context-menu key and Shift+F10
    // open: a right-click there, with the first entry highlighted. A
    // misspelled word at the caret counts as clicked.
    bool OpenContextMenuAtCaret();

    // Whether a misspelled word typed here is corrected, once
    // UltraCanvasSpellChecker::SetAutoCorrectOptions has switched that on (on
    // by default). Code, formulas, fields and table cells are left as typed.
    // Each correction is an undo step, and a word whose correction was undone
    // is not corrected again.
    void SetAutoCorrectEnabled(bool enabled) { autoCorrectEnabled = enabled; }
    bool IsAutoCorrectEnabled() const { return autoCorrectEnabled; }

    // ===== PDF =====
    // The document as a PDF: its pages as page view lays them out (whether or
    // not the element is in page view), with headers, footers and page
    // numbers, as vectors with real text - and without anything that belongs
    // to editing (selection, caret, margin marks, table guides). Works on an
    // element that has never been shown.
    bool ExportToPdf(const std::string& utf8Path, std::string& error);
    // The same, into memory (for printing, attaching, uploading).
    bool ExportToPdf(std::vector<uint8_t>& pdfBytes, std::string& error);

    // ===== PRINTING =====
    // The pages ExportToPdf writes, drawn into any context - a printer's
    // page, an off-screen bitmap. CreateRichDocumentPrintPages()
    // (UltraCanvasRichTextPrint.h) drives these for the print dialog.
    //
    // Lays the document out as pages, measuring with `ctx`, and returns how
    // many there are. Until EndPrintLayout() the element is in its output
    // state (page view, zoom 1, no editing marks) and should not be shown.
    int BeginPrintLayout(IRenderContext* ctx);
    // Draws page `pageIndex` (0-based), its top-left corner at the context's
    // origin, one unit per view pixel (96 to the inch). Only between
    // BeginPrintLayout() and EndPrintLayout().
    void RenderPrintPage(IRenderContext* ctx, int pageIndex);
    // Puts the view back as it was and lets the screen lay it out again.
    void EndPrintLayout();
    // The page the document is laid out on: its own, or A4 with 2 cm margins.
    RichPageSetup GetEffectivePageSetup() const { return EffectivePageSetup(); }
    // Gives the document that page (size, margins, header and footer
    // distance): one undo step, laid out again at once.
    bool SetPageSetup(const RichPageSetup& page);

    // ===== ZOOM =====
    // 1 = 100%. Everything is drawn scaled - text, pictures, pages - and
    // outside page view the text rewraps to the zoomed width, as a word
    // processor's web view does. Ctrl+wheel zooms too. 0.25 to 5, unless
    // SetZoomRange widened it.
    void SetZoom(float factor);
    float GetZoom() const { return zoom; }
    // The zoom SetZoom (and Ctrl+wheel) stays within. An element that edits
    // text lying on a zoomable canvas - a bitmap editor's text layer - follows
    // the canvas's zoom, which goes well past a word processor's 0.25 to 5.
    void SetZoomRange(float minimum, float maximum);
    // Zoom that follows the element's size, as a word processor's "Page
    // width" and "Whole page": the page (with the desk either side) fills the
    // width, or the whole page fits in the view. WidthShare makes the page
    // itself a share of the view's width (GetZoomWidthShare, 0.6 unless
    // ZoomToWidthShare chose another), centred on the desk - a page of
    // comfortable reading width on a wide screen. It is worked out again
    // whenever the element is resized; SetZoom, Ctrl+wheel and Off end it.
    // Only page view has a page to fit; outside it the zoom stays as it is.
    // The view's width is the element's less its padding, the vertical
    // scrollbar and the comment pane while it is shown.
    enum class ZoomFit { Off, PageWidth, WholePage, WidthShare };
    void SetZoomFit(ZoomFit fit);
    ZoomFit GetZoomFit() const { return zoomFit; }
    // ZoomFit::WidthShare with `share` of the view's width (0.1 to 1).
    void ZoomToWidthShare(float share);
    float GetZoomWidthShare() const { return zoomWidthShare; }
    std::function<void(float zoom)> onZoomChanged;

    // ===== SCROLLING =====
    // A page wider than the view (a landscape page, or zoomed in) scrolls
    // sideways too: a horizontal scrollbar appears, Shift+wheel scrolls it.
    float GetHorizontalScrollOffset() const { return hScrollOffset; }
    void SetHorizontalScrollOffset(float offset);
    void ScrollToTop();
    void ScrollToCaret();
    float GetScrollOffset() const { return scrollOffset; }
    void SetScrollOffset(float offset);
    float GetContentHeight() const { return contentHeight; }

    // ===== CALLBACKS =====
    std::function<void()> onDocumentChanged;
    std::function<void()> onSelectionChanged;
    // Return true to consume a link click (otherwise it is ignored; the
    // element never launches a browser on its own).
    std::function<bool(const std::string& target)> onLinkClicked;
    // A comment's box was double-clicked: a host opens its editor
    // (SetCommentText). Its text is selected already.
    std::function<void(int commentIndex)> onCommentActivated;
    // A chart was double-clicked: a host opens its data (SetSelectedChart).
    // The chart is selected already. Without it a double-click only selects.
    std::function<void(int frameIndex)> onChartActivated;

    // ===== FONTS THE DOCUMENT NEEDS =====
    // What this computer lacks to show the document as it was written: the
    // font families its text names that are not installed (drawn in a
    // substitute), and the scripts no font covers at all (drawn as boxes of
    // hex digits), each with a free font that covers it and the page it is
    // downloaded from. The headers, footers, notes and table cells count;
    // pictures and formulas do not. Worked out when a document is set, after
    // edits (at most once a second) and when the fonts change - a font
    // registered or installed, Windows' fonts arriving after a cold start.
    struct FontReport {
        std::vector<std::string> missingFamilies;
        std::vector<MissingScriptFont> missingScripts;
        // Every family the document's text names, installed or not, each
        // once in the order it first appears - the "in this document"
        // section of a font list (UltraCanvasFontPicker::SetDocumentFonts).
        // Not part of IsEmpty: a document set in installed fonts has
        // nothing to report.
        std::vector<std::string> namedFamilies;
        bool IsEmpty() const { return missingFamilies.empty() && missingScripts.empty(); }
        bool operator==(const FontReport& other) const;
    };
    const FontReport& GetFontReport();
    // While the report is not empty, a notice along the element's top names
    // the fonts, each a link to its download page; its x hides it until the
    // report changes. On by default.
    void SetShowFontNotice(bool show);
    bool IsShowingFontNotice() const { return showFontNotice; }
    // Whether the notice is on screen now (shown, not dismissed, and a
    // report with something in it).
    bool IsFontNoticeVisible() const;
    void DismissFontNotice();
    // A link in the notice was clicked. Return true to consume it; otherwise
    // the page is opened in the browser. (Unlike onLinkClicked these are the
    // element's own links, never the document's.)
    std::function<bool(const std::string& url)> onFontLinkClicked;
    // The report changed (also when it became empty).
    std::function<void(const FontReport& report)> onFontReportChanged;
    // Fonts may have changed (RefreshAfterFontChange calls it on every
    // element): the report is worked out again before the next frame.
    void InvalidateLayout() override;

    // ===== COMMENTS =====
    // A comment on the selection (the word at the caret without one). The
    // commented text is shaded and the comments are shown in a pane at the
    // element's right, each level with its text; clicking one selects its
    // text. Resolved comments are shown pale.
    int AddComment(const std::string& text);
    bool RemoveComment(int index);
    bool SetCommentText(int index, const std::string& text);
    bool SetCommentResolved(int index, bool resolved);
    std::vector<int> GetCommentsAtCaret() const { return editor.CommentsAt(editor.GetCaret()); }
    // The name new comments and tracked changes are signed with.
    void SetCommentAuthor(const std::string& name) {
        commentAuthor = name;
        editor.SetRevisionAuthor(name, CurrentIsoTime());
    }

    // ===== SECTIONS =====
    // A section break at the caret, and the caret's section in columns. In
    // page view a section's text fills its columns one after the other, each
    // to the foot of the page (a paragraph moves whole to the next column);
    // outside page view the text is one column.
    bool InsertSectionBreak(bool newPage);
    bool SetSectionColumns(int columns, float gapPt = 36.0f);
    RichSectionSetup GetCurrentSection() const { return editor.CurrentSection(); }

    // ===== TRACKED CHANGES =====
    // See UCRichDocumentEditor::SetTrackChanges. Inserted text is shown
    // underlined (style.insertionColor), deleted text struck through
    // (style.deletionColor), until accepted or rejected.
    void SetTrackChanges(bool enabled);
    bool IsTrackingChanges() const { return editor.IsTrackingChanges(); }
    bool AcceptAllChanges();
    bool RejectAllChanges();
    // The change at the caret, or every change in the selection.
    bool AcceptChangeAtCaret();
    bool RejectChangeAtCaret();
    // Selects the next tracked change after the caret (wrapping round).
    bool GoToNextChange();
    // ...or the one before it.
    bool GoToPreviousChange();
    // Selects the text of the next / previous comment (wrapping round), or of
    // comment `index`; false when there is none.
    bool GoToNextComment();
    bool GoToPreviousComment();
    bool GoToComment(int index);
    // "2026-09-29T10:00:00Z": the time stamp comments and changes get.
    static std::string CurrentIsoTime();
    const std::string& GetCommentAuthor() const { return commentAuthor; }
    // Whether comments (their shading and pane) are shown; on by default.
    void SetShowComments(bool show);
    bool IsShowingComments() const { return showComments; }
    bool IsCommentPaneVisible() const { return commentPaneShown; }
    // The caret's rectangle, element coordinates (for tests and hosts that
    // place a popup at the caret); empty when it is not laid out.
    Rect2Df GetCaretRectForTest() const { return ToElement(CaretRect()); }
    // Where the body's `index`th floating picture, frame or drawing was placed
    // (x from the column's left edge, y in content pixels); empty if none.
    Rect2Df GetFloatRectForTest(size_t index) const {
        return index < placedFloats.size() ? placedFloats[index].rect : Rect2Df(0, 0, 0, 0);
    }
    // A colour the document states, as this view shows it (the fallback,
    // (1, 1, 1), for one it cannot read).
    Color DocumentColorForTest(const std::string& hex) const { return DocumentColor(hex, Color(1, 1, 1)); }
    // The engine chart that drew frame `frameIndex`'s chart on the last
    // paint; null when the frame has none or was not painted.
    std::shared_ptr<UltraCanvasChartEngineElement> GetChartElementForTest(int frameIndex) const {
        auto found = chartCache.find(frameIndex);
        return found != chartCache.end() ? found->second : nullptr;
    }
    // ...and where it is on the element, for a pointer to press on.
    Rect2Df GetFloatElementRectForTest(size_t index) const {
        if (index >= placedFloats.size()) return Rect2Df(0, 0, 0, 0);
        const Rect2Df& r = placedFloats[index].rect;
        return ToElement(Rect2Df(ColumnLeft() + r.x, visibleArea.y + r.y - scrollOffset, r.width, r.height));
    }
    // Drag and drop: on by default. A drag moves the selection; with Ctrl held
    // at the drop it copies it.
    bool enableDragAndDrop = true;
    // Files dropped from another application, with the document position
    // under the drop. Return true to consume them; otherwise the picture
    // files among them (IsOfficePictureFile) are inserted there as pictures
    // in the line. A drop that holds no picture is not handled, so it reaches
    // the element's parents and the window - a host opens a dropped document
    // from there.
    std::function<bool(const std::vector<std::string>& paths, const RichDocPosition& at)> onFilesDropped;
    // Right-click, before the built-in spell popup. Return true to consume it,
    // which is how a host puts the suggestions inside its own context menu.
    std::function<bool(const UCEvent& event)> onContextMenu;
    // Called with a copy of the options and the text about to be checked, so a
    // host can fill in SpellCheckOptions::shouldSkipRange for that text.
    // THREADING: see SpellCheckOptions::shouldSkipRange — the hook it installs
    // runs on the spell worker thread.
    std::function<void(SpellCheckOptions&, const std::string&)> onPrepareSpellCheck;
    // Checking turned on or off by RequestSpellCheck or from the Spelling menu,
    // or correcting as typed or automatic detection switched there: for an
    // application that remembers them.
    std::function<void(bool)> onSpellCheckChange;
    // A finished check suggests another dictionary (automatic detection, see
    // SpellLanguageDetectionOptions). The element does not switch: the language
    // is shared, so the host decides. UI thread, outside the render pass.
    std::function<void(const std::string& /*languageCode*/)> onSpellLanguageSuggested;

private:
    // ===== BLOCK LAYOUT CACHE =====
    // One entry per document block. Entries are built lazily and only for
    // blocks the viewport needs, so a long document does not pay for layouts
    // nobody sees; `bounds` is in content coordinates (before scrolling).
    struct FurnitureLayout;                       // a frame's paragraphs laid out; defined with the pages
    struct BlockLayout {
        std::unique_ptr<ITextLayout> layout;      // null for image/rule/break/table
        Rect2Df bounds{0, 0, 0, 0};
        // In a section of several columns (page view): how far right of the
        // text column's left edge its column is, and the width it was laid
        // out at (0 = the whole column).
        float columnX = 0.0f;
        float builtWidth = -1.0f;
        float textLeft = 0.0f;                    // indent of the text inside bounds
        float markerLeft = 0.0f;                  // list bullet / number position
        std::string markerText;
        bool checkbox = false;                    // check list item: a box instead of markerText
        bool markerOnRight = false;               // a right-to-left list item: marker right of the text
        bool checked = false;
        std::vector<RichTextHitRect> hitRects;
        // Table blocks: one layout per cell, plus the geometry to draw them.
        std::vector<std::unique_ptr<BlockLayout>> cells;
        std::vector<int> cellColumns;
        std::vector<int> cellRows;
        // Tables: the x of every column line (one more than there are
        // columns), and the room the table may take from the block's left.
        std::vector<float> columnEdges;
        float tableRoom = 0.0f;
        // Table cells: where the text sits inside `bounds` (padding plus
        // vertical alignment) - used alike by drawing, caret and hit testing.
        float textTop = 0.0f;
        float textHeight = 0.0f;
        float textBottomPad = 0.0f;
        RichVerticalAlign verticalAlign = RichVerticalAlign::Top;
        std::shared_ptr<UCImage> image;           // image blocks
        // Pictures sitting inside this block's text. The layout reserves a box
        // for each (a CreateShape attribute over its U+FFFC placeholder) and
        // leaves the drawing to the caller, which is what these record.
        struct InlineImage {
            int byteOffset = 0;                   // the placeholder, in layout text
            float rotationDeg = 0.0f;             // turned about its centre, clockwise
            // A turned picture in the line: its own size (width and height
            // are then those of the box round it).
            float pictureWidth = 0.0f, pictureHeight = 0.0f;
            float width = 0.0f;
            float height = 0.0f;
            // A picture on a line of its own, centred or at the right: how
            // far from the placeholder's left it is drawn.
            float lineOffsetX = 0.0f;
            float lineOffsetY = 0.0f;             // and how far under its top (a drawing's outline)
            std::shared_ptr<UCImage> image;
            std::string altText;
            // A typeset formula (a math run) instead of a picture: drawn with
            // its baseline on the line's, over the run's first character.
            std::shared_ptr<UltraCanvasInlineMath> math;
            // A floating picture: no room in the line; placed by the page
            // layout (see PlacedFloat) at its paragraph's top.
            bool floating = false;
            RichTextRun::ImageWrap wrap = RichTextRun::ImageWrap::Inline;
            RichTextAlign floatAlign = RichTextAlign::Left;
            float offsetX = 0.0f;                 // pixels
            float offsetY = 0.0f;
            // What the offsets count from (the column and paragraph, the
            // page's text area, or the page) and the vertical alignment.
            RichTextRun::FloatOrigin horizontalFrom = RichTextRun::FloatOrigin::Margin;
            RichTextRun::FloatOrigin verticalFrom = RichTextRun::FloatOrigin::Paragraph;
            RichTextRun::FloatVerticalAlign verticalAlign = RichTextRun::FloatVerticalAlign::Top;
            // A text frame (UCRichDocument::frames) instead of a picture:
            // `height` is its least height until its text is laid out.
            int frameIndex = -1;
            // A frame or drawing standing in the line (a table cell's): its
            // paragraphs, laid out with the cell.
            std::shared_ptr<FurnitureLayout> frameContent;
        };
        std::vector<InlineImage> inlineImages;
        // A display formula (MathBlock) typeset whole, centred in the column;
        // set only while the caret is elsewhere - editing shows the source.
        std::shared_ptr<UltraCanvasInlineMath> displayMath;
        // Room taken from the column's left and right by floating pictures
        // beside this block (pixels); set by the placement pass.
        float intrudeLeft = 0.0f;
        float intrudeRight = 0.0f;
        // How far down the block (layout pixels) that room is taken; 0 = all
        // of it. Lines below take the column's full width again.
        float intrudeUntil = 0.0f;
        // Its own top-and-bottom picture lower down in it: the lines below
        // `jumpFrom` (layout pixels) go on from `jumpTo`, under the picture.
        float jumpFrom = 0.0f;
        float jumpTo = 0.0f;
        // Page view: the pieces of a block that runs over a page end, one per
        // page - layout y range [from, to) drawn at content y `top`, below a
        // repeat of the table's header rows `headerHeight` tall. Empty = the
        // block is whole, at bounds.y.
        struct PageSlice {
            float from = 0.0f;
            float to = 0.0f;
            float top = 0.0f;
            float headerHeight = 0.0f;
        };
        std::vector<PageSlice> slices;
        // Tables: layout y of each row boundary a page may break at (no cell
        // spans across it), and the height of the leading header rows.
        std::vector<float> rowBreaks;
        float headerRowsHeight = 0.0f;
        bool valid = false;
    };

    // ===== LAYOUT =====
    void EnsureLayouts(IRenderContext* ctx);
    void BuildBlockLayout(IRenderContext* ctx, int blockIndex);
    // Lays out blocks[index] into `bl`. `blockIndex` is the block's index in
    // the edited document, which selection and link hits refer to; -1 for a
    // header or footer block, which carries neither.
    void BuildBlockLayout(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks, int index,
                          BlockLayout& bl, int blockIndex);
    std::unique_ptr<ITextLayout> MakeRunsLayout(IRenderContext* ctx,
                                                const RichDocBlock& block,
                                                const std::vector<RichTextRun>& runs,
                                                float wrapWidth,
                                                std::vector<RichTextHitRect>* outHits,
                                                int blockIndex,
                                                std::vector<BlockLayout::InlineImage>* outInlineImages = nullptr,
                                                float paragraphOriginX = -1.0f,
                                                int cellRow = -1, int cellColumn = -1) const;
    void ApplyParagraphGeometry(ITextLayout* layout, const RichDocBlock& block,
                                const std::string& text, float originX, float wrapWidth) const;
    float GapAfterBlock(int index) const;
    float GapAfterBlock(const std::vector<RichDocBlock>& blocks, int index) const;
    FontStyle MarkerFontFor(const RichDocBlock& block) const;
    // A check list item's box, relative to the block's origin (content x of
    // the column, top of the block).
    Rect2Df CheckboxRect(const RichDocBlock& block, const BlockLayout& bl) const;
    // The check list item whose box is under an element-local point, or -1.
    int CheckboxAtPoint(const Point2Df& localPoint) const;
    float WidestSiblingLabel(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks, int index) const;
    void DrawTableLines(IRenderContext* ctx, const RichDocBlock& block, const BlockLayout& bl,
                        float originX, float originY) const;
    void DrawParagraphFrame(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks, int index,
                            const BlockLayout& bl, float originX, float originY) const;
    void ApplyRunAttributes(ITextLayout* layout, const RichDocBlock& block,
                            const std::vector<RichTextRun>& runs,
                            std::vector<RichTextHitRect>* outHits, int blockIndex,
                            std::vector<BlockLayout::InlineImage>* outInlineImages = nullptr,
                            int cellRow = -1, int cellColumn = -1) const;
    // True when the caret (or a selection end) sits inside [start, end) of
    // the container {blockIndex, cellRow, cellColumn}: a formula being
    // edited shows its source.
    bool CaretWithin(int blockIndex, int cellRow, int cellColumn, int start, int end) const;
    // cellRow/cellColumn identify a table cell's layout; -1/-1 is a block's own.
    void ApplySelectionAttributes(ITextLayout* layout, int blockIndex,
                                  int cellRow = -1, int cellColumn = -1) const;
    float BlockIndentFor(const RichDocBlock& block) const;
    float QuoteInset(const RichDocBlock& block) const;
    void DrawQuoteBars(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks, int index,
                       const BlockLayout& bl, float originX, float originY) const;
    FontStyle FontForBlock(const RichDocBlock& block) const;
    void RecalculateVisibleArea();

    // ===== FLOATING PICTURES =====
    // A floating picture where the placement pass put it: x from the text
    // column's left edge, y in content coordinates.
    struct PlacedFloat {
        int blockIndex = 0;
        int byteOffset = 0;
        Rect2Df rect{0, 0, 0, 0};
        RichTextRun::ImageWrap wrap = RichTextRun::ImageWrap::Square;
        bool beside = true;                       // text flows beside it (else above and below)
        std::shared_ptr<UCImage> image;
        // A text frame: its look and its laid-out paragraphs.
        int frameIndex = -1;
        std::shared_ptr<FurnitureLayout> frameContent;
        // A frame anchored in the frame being edited: only its paragraphs are
        // drawn, in the text of the frame around it (no box, no padding).
        bool wordsOnly = false;
        float rotationDeg = 0.0f;                 // a picture turned about its centre, clockwise
        // Anchored in a table cell (blockIndex is the table's): drawn, but
        // not picked up, moved or edited as a body float is.
        bool inCell = false;
        // The corner its offsets count from (its paragraph, the page or the
        // page's text area), in the same coordinates as `rect`: a float
        // dragged elsewhere gets its offsets from it.
        float areaLeft = 0.0f, areaTop = 0.0f;
        bool inFooter = false;                    // a page's furniture float: the footer's, else the header's
    };
    // The placed float whose placeholder is at `object`, or null.
    const PlacedFloat* PlacedFloatAt(const RichDocPosition& object) const;
    // A text frame's paragraphs laid out `width` pixels wide (its inner
    // width, inside padding and border).
    // With a page number, page fields in it show that page's.
    std::shared_ptr<FurnitureLayout> LayoutTextFrame(IRenderContext* ctx, int frameIndex, float width,
                                                     int pageNumber = 0, int pageCount = 0);
    // Lays `layout.blocks` out `width` pixels wide, one under the other.
    void LayoutFrameBlocks(IRenderContext* ctx, FurnitureLayout& layout, float width);
    // The words a frame anchored in another frame adds to that frame's text
    // (its paragraphs, then those in its drawing's shapes), laid out `width`
    // wide: shown while the frame around it is edited. Null when it has none.
    std::shared_ptr<FurnitureLayout> LayoutAnchoredFrameWords(IRenderContext* ctx, int frameIndex, float width);
    // The room a text frame's border and padding take on each side (pixels).
    float TextFrameInset(int frameIndex) const;
    void DrawTextFrame(IRenderContext* ctx, const PlacedFloat& placed, const Rect2Dd& target);
    // A drawing's shapes (RichTextFrame::shapes), their boxes from (originX, originY).
    void DrawShape(IRenderContext* ctx, const RichShape& shape, double originX, double originY, int depth);
    Color DocumentColor(const std::string& hex, const Color& fallback) const;
    static void TraceShape(IRenderContext* ctx, const RichShape& shape, double x, double y, double w, double h);
    std::map<std::pair<const void*, size_t>, std::shared_ptr<UCImage>> shapeImages;   // pictures in groups, by their bytes
    std::vector<PlacedFloat> placedFloats;
    // Places block `index`'s floats at `top` and fits the block round the
    // floats placed so far (moving it below a top-and-bottom one, narrowing it
    // beside a square one - relaying it out when that changes). Returns the
    // block's top.
    float FlowAroundFloats(IRenderContext* ctx, int index, float top, std::vector<PlacedFloat>& pageFloats);
    struct PageFrame;
    // Places what the cells of the table `bl` float (its top at `top`), each handed to `take`.
    void PlaceCellFloats(IRenderContext* ctx, const BlockLayout& bl, float top, const PageFrame* page,
                         int pageNumber, int pageCount, const std::function<void(PlacedFloat)>& take);
    void SplitBesideFloat(IRenderContext* ctx, const RichDocBlock& block, int blockIndex, BlockLayout& bl,
                          float fullIndent);
    void DrawFloats(IRenderContext* ctx, bool behindText);

    // ===== EDITING A HEADER OR FOOTER =====
    // The body's editing state, parked while `editor` edits the furniture.
    struct FurnitureEditState {
        bool footer = false;
        bool firstPage = false;               // the first page's own furniture
        int furnitureSet = -1;                // a section's own (sectionFurniture), or the document's
        int pageIndex = 0;
        int noteIndex = -1;                   // >= 0: a note is edited, not a header
        int frameIndex = -1;                  // >= 0: a text frame's words are edited
        float frameInnerWidth = 0.0f;         // ...laid out this wide (pixels)
        // The body block whose line the edited frame stands in (a table
        // nested in a cell, a frame in a cell's line); -1: it floats.
        int frameHostBlock = -1;
        UCRichDocumentEditor bodyEditor;
        float bodyContentHeight = 0.0f;
    };
    std::unique_ptr<FurnitureEditState> furnitureEdit;
    bool BeginFurnitureEditing(int pageIndex, bool footer);
    // The body's placed float of the frame being edited, or null.
    const PlacedFloat* EditedFramePlacement() const;
    // Where the frame `frameIndex` stands in a line of `layouts` (a cell's
    // or a paragraph's): x from the column's left edge, y in content
    // pixels, and the block it is in. False when it stands in none.
    bool InlineFrameRect(const std::vector<BlockLayout>& layouts, int frameIndex, Rect2Df& outRect, int* outBlock) const;
    // The frame standing in a line under a point of the element, or -1.
    int InlineFrameAt(const Point2Df& documentPoint) const;
    PlacedFloat editedInlineFrame;                // the place of the frame edited in a line (frameHostBlock)
    // Parks the body and hands `editor` a document of `part`'s blocks.
    void StartEditingPart(std::shared_ptr<UCRichDocument> part, std::unique_ptr<FurnitureEditState> state);
    // Writes the furniture being edited into the document.
    void SyncFurnitureToDocument();
    // Places the furniture's blocks where it sits on its page. Returns the
    // content height (the body's).
    float PlaceFurnitureBeingEdited(IRenderContext* ctx);
    // The header (true) or footer region of the page under a content point,
    // for a double-click; false outside both.
    bool FurnitureRegionAt(float contentY, int& outPage, bool& outFooter) const;
    void RenderBodyBackdrop(IRenderContext* ctx);

    // ===== PAGES =====
    // A header or footer as laid out for one page (its page number filled in).
    struct FurnitureLayout {
        std::vector<RichDocBlock> blocks;
        std::vector<BlockLayout> layouts;         // bounds.y relative to the first block
        float height = 0.0f;
    };
    struct PageFrame {
        float top = 0.0f;                         // content coordinates
        float bodyTop = 0.0f;
        float bodyBottom = 0.0f;
        float headerTop = 0.0f;
        float footerTop = 0.0f;
        std::shared_ptr<FurnitureLayout> header;
        std::shared_ptr<FurnitureLayout> footer;
        // Whose header and footer they are: a section's own
        // (UCRichDocument::sectionFurniture[furnitureSet]) or, -1, the
        // document's; and whether its first page's.
        int furnitureSet = -1;
        bool firstPageFurniture = false;
        // The header's and footer's floating pictures and text frames on
        // this page (blockIndex -1), which the page's body wraps round.
        std::vector<PlacedFloat> furnitureFloats;
    };
    PlacedFloat PlaceFloat(IRenderContext* ctx, const BlockLayout::InlineImage& image, float paragraphTop,
                           float paragraphHeight, const PageFrame* page, int pageNumber = 0, int pageCount = 0);
    void PlaceFurnitureFloats(IRenderContext* ctx, PageFrame& frame, int pageNumber, int pageCount);
    void DrawPlacedFloat(IRenderContext* ctx, const PlacedFloat& placed);
    // Set while a header or footer is laid out: its floats float too.
    bool layingOutFurniture = false;
    // ===== NOTES =====
    // A footnote or endnote laid out where it is drawn: `top` in content
    // coordinates; `ruleAbove` for the first footnote of a page and the first
    // endnote, which get the short separating rule.
    struct NoteArea {
        int noteIndex = -1;
        int page = 0;
        float top = 0.0f;
        bool ruleAbove = false;
        std::shared_ptr<FurnitureLayout> layout;
    };
    std::vector<NoteArea> noteAreas;
    std::vector<float> pageFootnoteRoom;      // per page: height the footnotes take
    bool BeginNoteEditing(int noteIndex);
    std::string BookmarkTargetAt(const RichDocPosition& position) const;
    bool InsertNoteOf(RichNote::Kind kind);
    // Room above the first note of a page (or of the endnotes) for its rule.
    float NoteRuleSpace() const { return static_cast<float>(style.baseFont.fontSize) * 1.2f; }
    // The note laid out at the column's width, its mark in front.
    std::shared_ptr<FurnitureLayout> LayoutNote(IRenderContext* ctx, int noteIndex, const std::string& mark);
    // Page view: sets each page's footnotes below its text, returning true
    // when the room they take changed (the pages must then be placed again).
    bool PlaceFootnotes(IRenderContext* ctx);
    // Endnotes (and, outside page view, footnotes too) from `y` on. Returns
    // the y below the last one.
    float PlaceEndnotes(IRenderContext* ctx, float y, bool footnotesToo);
    // Places the body (pages, footnotes, endnotes); the content height.
    float PlaceBody(IRenderContext* ctx);
    // The note under a content point, or -1.
    int NoteAreaAt(float contentY) const;
    void RenderNotes(IRenderContext* ctx);

    bool PageViewActive() const { return pageView; }
    RichPageSetup EffectivePageSetup() const;
    void UpdateColumnGeometry();
    // The text column: its left edge in element coordinates and its width.
    float ColumnLeft() const { return visibleArea.x + columnOffsetX - hScrollOffset; }
    float ColumnWidth() const { return columnWidthOverride > 0.0f ? columnWidthOverride : columnWidth; }
    // Page view with multi-column sections: each body block's column width
    // (0 = the whole text column), and whether any section has columns.
    std::vector<float> blockColumnWidths;
    bool hasColumns = false;
    mutable float columnWidthOverride = 0.0f;
    // A line of a font, in pixels, by family and size (MakeRunsLayout), and
    // that of the layout being made: the unit an empty line of a set height
    // (RichTextRun::emptyLineHeightPt) is scaled from.
    mutable std::map<std::string, float> lineUnitCache;
    mutable float emptyLineUnitPx = 0.0f;
    // The natural line of the paragraph being laid out "at least" so high
    // (its largest font's, line gap included), in pixels; 0 = not measured.
    mutable float layoutNaturalLinePx = 0.0f;
    mutable bool layoutStatedLines = false;       // the layout being made is a cell's with set line heights
    mutable bool layoutHasBox = false;            // the layout being made has a box standing in a line
    // The paragraphs of the frames standing in a table cell's lines, by
    // frame: laid out by the table's layout just before the cell's.
    std::map<int, std::shared_ptr<FurnitureLayout>> cellFrameContent;
    mutable bool layoutLineGap = true;            // the layout being made has the font's line gap
    bool placingParkedBody = false;           // PlaceFurnitureBeingEdited placing the body
    // Input method composition: the text being composed and its caret (a
    // byte offset in it), laid out in the caret's block but not in the model.
    std::string preeditText;
    int preeditCursor = 0;
    bool HandleComposition(const UCEvent& event);
    // The accessible text, container by container (see GetAccessibleTextInterface).
    struct AccessSegment {
        RichDocPosition container;            // byteOffset 0
        std::string text;
        int charStart = 0;
    };
    class AccessibleText;
    std::shared_ptr<AccessibleText> accessibleText;     // made on first request
    std::vector<AccessSegment> AccessSegments(std::string* joined = nullptr) const;
    int AccessOffsetOf(const RichDocPosition& position) const;
    RichDocPosition AccessPositionOf(int offset) const;
    void AnnounceAccessibility(AccessibilityEventType type);
    // Left/Right through text with right-to-left letters: one character the
    // way the arrow points. False when the text has none (logical steps do).
    bool VisualStep(const RichDocPosition& pos, int direction, RichDocPosition& out) const;
    void BuildBlockLayoutFor(IRenderContext* ctx, int blockIndex);
    // Where a body block's column starts, in element coordinates.
    float BlockLeft(const BlockLayout& bl) const { return ColumnLeft() + bl.columnX; }
    std::shared_ptr<FurnitureLayout> LayoutFurniture(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks,
                                                     int pageNumber, int pageCount);
    // Positions every block: on pages in page view, one column otherwise.
    float PlaceBlocksOnPages(IRenderContext* ctx);
    float PlaceBlocksInColumn(IRenderContext* ctx);
    void RenderPages(IRenderContext* ctx);
    // Page view slicing. Where a block's layout y is drawn, and back; the
    // bottom of its last piece.
    float BlockToContentY(const BlockLayout& bl, float layoutY) const;
    float ContentToBlockY(const BlockLayout& bl, float contentY) const;
    float BlockVisualBottom(const BlockLayout& bl) const;
    // Layout y's at which block `index` may continue on the next page, with
    // widow and orphan control (two lines at least either side), ascending.
    std::vector<float> PageBreakCandidates(int index) const;
    // Page view: which page a content y is on (0 outside page view).
    int PageIndexAt(float contentY) const;
    bool UpdateBodyPageFields();
    void RenderFurniture(IRenderContext* ctx, const FurnitureLayout& furniture, float top);

    // ===== RENDERING =====
    void RenderBlock(IRenderContext* ctx, int blockIndex, const BlockLayout& bl);
    void RenderBlockPieces(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks, int blockIndex,
                           const BlockLayout& bl, int selectionIndex);
    void RenderBlock(IRenderContext* ctx, const std::vector<RichDocBlock>& blocks, int index,
                     const BlockLayout& bl, float originX, float originY, int blockIndex);
    void DrawInlineImages(IRenderContext* ctx, const BlockLayout& bl,
                          float originX, float originY);
    void DrawSelectionForNonTextBlock(IRenderContext* ctx, int blockIndex, const BlockLayout& bl, float originY);
    void LayoutScrollbars();
    void DrawScrollbars(IRenderContext* ctx);
    // A press on a bar: its thumb is held, its track turns a page. False where
    // the press is not on a bar.
    bool PressScrollbars(const UCEvent& event);
    // Element-local point -> the document space everything is laid out in
    // (the zoom undone), and a document rectangle back to element-local.
    Point2Df ToDocument(const Point2Di& elementPoint) const;
    Point2Df ToDocument(const Point2Df& elementPoint) const;
    Rect2Df ToElement(const Rect2Df& documentRect) const;
    // The width of what is laid out (a page and its desk in page view).
    float ContentWidth() const;
    float MaxHorizontalScroll() const;
    void UpdateCaret();

    // ===== SEARCH / SPELL INTERNALS =====
    // The whole document as one string, blocks joined by '\n', plus the start
    // offset of each block in it. This is what the spell checker is given, and
    // what maps its byte offsets back onto {blockIndex, byteOffset}.
    std::string BuildSpellText(std::vector<int>& outBlockStarts) const;
    // One block of it.
    std::string SpellBlockText(int blockIndex) const;
    RichDocPosition SpellBytePosition(size_t byteOffset) const;
    // The same for any table BuildSpellText filled.
    RichDocPosition SpellBytePosition(const std::vector<int>& blockStarts, size_t byteOffset) const;
    // The caret as an offset into that text; npos in a table cell, whose text
    // is not part of it.
    size_t SpellCaretByte(const std::vector<int>& blockStarts) const;
    // Hands the word the caret has just completed to the spell checker, and
    // makes the correction it comes back with.
    bool IsProse(int blockIndex, size_t fromByte, size_t toByte) const;
    void RequestAutoCorrection();
    void ApplyAutoCorrection(const SpellAutoCorrection& correction);
    // What a right-click at the lower left corner of `subject` - a word, the
    // caret - opens, from a key. The menu does not cover it.
    bool OpenContextMenuFor(const Rect2Di& subject);
    // The word's box, scrolled into view.
    bool ShowSpellError(const SpellError& error, Rect2Di& outWord);
    void ScrollToPosition(const RichDocPosition& position, bool toTop);
    // Element-local rectangles covering a byte range of one block, one per
    // visual line the range crosses.
    std::vector<Rect2Df> BlockRangeRects(int blockIndex, int startByte, int endByte) const;
    void QueueSpellCheck();
    // Moves the errors on hand onto `current` (built by BuildSpellText with
    // `starts`), so an edit never leaves a mark on the wrong text.
    void RebaseSpellErrors(const std::string& current, const std::vector<int>& starts);
    void RegisterSpellResultNotifier();
    void DrawSpellErrorMarks(IRenderContext* ctx);
    // Selects `match`, scrolls it into view and notifies.
    void SelectMatch(const RichDocRange& match);

    // The laid-out cell a position addresses, or null when it is not in one.
    const BlockLayout* CellLayoutFor(const RichDocPosition& pos) const;

    // ===== PICTURES (internal) =====
    // Every laid-out picture, with its element-local rectangle.
    void ForEachImage(const std::function<void(const RichDocPosition&, const Rect2Df&)>& visit) const;
    bool ImageAtPoint(const Point2Df& localPoint, RichDocPosition& outImage, Rect2Df& outRect) const;
    bool ImageRectFor(const RichDocPosition& image, Rect2Df& outRect) const;
    // Handle 0..7 (clockwise from the top-left corner) under the point, or -1.
    int ImageHandleAt(const Rect2Df& imageRect, const Point2Df& localPoint) const;
    static std::array<Point2Df, 8> ImageHandleCentres(const Rect2Df& rect);
    Rect2Df ResizedImageRect(const Point2Df& pointer) const;
    void DrawImageSelection(IRenderContext* ctx);

    // ===== HIT TESTING =====
    // Element-local point -> document position. Snaps to the nearest block.
    RichDocPosition PositionFromPoint(const Point2Df& localPoint) const;
    const RichTextHitRect* LinkAtPoint(const Point2Df& localPoint) const;
    // Caret rectangle in element-local coordinates; invalid when off-screen.
    Rect2Df CaretRect() const;
    // The same for any position (the drop point of a drag).
    Rect2Df PositionRect(const RichDocPosition& position) const;
    // Vertical motion: the position one visual line above/below `pos`.
    RichDocPosition VerticalStep(const RichDocPosition& pos, int direction) const;
    // The caret's x inside its block's layout — the column Up/Down aims for.
    float CaretLayoutX() const;

    // ===== INPUT =====
    bool HandleMouseDown(const UCEvent& event);
    bool HandleMouseUp(const UCEvent& event);
    bool HandleMouseMove(const UCEvent& event);
    bool HandleDoubleClick(const UCEvent& event);
    bool HandleMouseWheel(const UCEvent& event);
    bool HandleFileDrop(const UCEvent& event);
    bool HandleKeyDown(const UCEvent& event);

    void AfterEdit();                 // invalidate, notify, keep the caret visible
    void AfterSelectionChange();

    UCRichDocumentEditor editor;
    RichTextEditStyle style;
    std::vector<BlockLayout> blockLayouts;

    Rect2Df visibleArea{0, 0, 0, 0};  // text area inside padding and scrollbar
    // Page view state. The text column sits columnOffsetX right of
    // visibleArea.x and is columnWidth wide (the whole visible width outside
    // page view).
    bool pageView = false;
    float columnOffsetX = 0.0f;
    float columnWidth = 1.0f;
    float pageLeftX = 0.0f;           // page's left edge, from visibleArea.x
    float pageWidthPx = 0.0f;
    float pageHeightPx = 0.0f;
    std::vector<PageFrame> pages;     // page view: every page; else one frame for the furniture
    // The body's layout while a header or footer is edited (drawn greyed).
    std::vector<BlockLayout> parkedLayouts;
    std::vector<PageFrame> parkedPages;
    std::vector<PlacedFloat> parkedFloats;
    // Header and footer layouts by furniture, page number and page count, so
    // scrolling does not re-lay them. Cleared with the block layouts.
    std::map<std::string, std::shared_ptr<FurnitureLayout>> furnitureCache;
    float furnitureCacheWidth = -1.0f;
    // The engine chart drawing each chart frame (by frame index).
    std::map<int, std::shared_ptr<UltraCanvasChartEngineElement>> chartCache;
    float scrollOffset = 0.0f;
    float hScrollOffset = 0.0f;       // document pixels, page view only
    float zoom = 1.0f;
    ZoomFit zoomFit = ZoomFit::Off;
    float zoomWidthShare = 0.6f;      // ZoomFit::WidthShare's share of the view's width
    // The zoom zoomFit asks for at the element's present size (0 = none).
    float FitZoom() const;
    float minZoom = 0.25f;
    float maxZoom = 5.0f;
    bool needsHorizontalScrollbar = false;
    PaintedScrollbar verticalBar, horizontalBar;
    bool scrollbarHover = false;   // the pointer is on one of them
    float contentHeight = 0.0f;
    float lastWrapWidth = -1.0f;
    // Selection the cached layouts were built under, so a moved selection
    // invalidates exactly the blocks it entered and left.
    RichDocRange appliedSelection;
    bool layoutsDirty = true;
    bool visibleAreaDirty = true;
    bool caretMoved = false;
    // GoToPosition / GoToRange: the place, when out of view, comes in at the
    // view's top (as a navigator's jump does), not just inside its edge.
    bool caretToTop = false;

    // ===== FONT REPORT AND NOTICE =====
    FontReport fontReport;
    bool fontReportDirty = true;      // the document or the fonts changed since
    bool fontReportDue = true;        // ... and it is time to work it out again
    TimerId fontReportTimer = 0;      // the second after an edit
    bool showFontNotice = true;
    bool fontNoticeDismissed = false;
    float fontNoticeHeight = 0.0f;    // the strip the notice takes, 0 when hidden
    bool fontNoticeHover = false;     // the pointer is over it (its cursor is set)
    struct FontNoticePiece {
        std::string text;
        std::string url;              // a link when not empty
        bool spaceBefore = true;
        Rect2Df rect{0, 0, 0, 0};     // element coordinates, once laid out
    };
    std::vector<FontNoticePiece> fontNoticePieces;
    Rect2Df fontNoticeCloseRect{0, 0, 0, 0};
    void RefreshFontReport();
    void ScheduleFontReport();
    void BuildFontNoticePieces();
    // Lays the notice out at the element's width; returns its height.
    float LayoutFontNotice(IRenderContext* ctx);
    void RenderFontNotice(IRenderContext* ctx);
    bool FontNoticeContains(const Point2Di& elementPoint) const;
    // Handles a press on the notice: a link opens, the x hides it.
    void PressFontNotice(const Point2Di& elementPoint);
    // The element's bounds below the notice: where the text, the scrollbars
    // and the comment pane go.
    Rect2Df TextBounds() const;

    bool readOnly = false;
    // Drawing for output (PDF, print): no selection, caret, guides or marks.
    bool printing = false;
    // Comments' pane: shown while the document has comments and showComments.
    std::string commentAuthor;
    bool showComments = true;
    bool commentPaneShown = false;
    // AddDocumentObserver's listeners, by id.
    std::vector<std::pair<int, std::function<void(bool)>>> documentObservers;
    int nextObserverId = 1;
    void NotifyDocumentObservers(bool documentChanged);
    // A body edit made through the editing core by one of the calls above:
    // laid out again, the host told.
    bool AfterBodyEdit(bool changed);
    struct CommentBox {
        int index = -1;
        Rect2Df rect{0, 0, 0, 0};             // element coordinates
    };
    std::vector<CommentBox> commentBoxes;
    float CommentPaneLeft() const;
    void RenderCommentPane(IRenderContext* ctx);
    int CommentBoxAt(const Point2Di& elementPoint) const;
    bool ShowsEditingMarks() const { return !readOnly && !printing; }
    bool ExportPdfPages(class UltraCanvasPdfSurface& pdf, std::string& error);
    // The view as it was before BeginPrintLayout(), for EndPrintLayout().
    struct OutputViewState {
        bool pageView = false;
        float zoom = 1.0f;
        float scrollOffset = 0.0f;
        float hScrollOffset = 0.0f;
        Rect2Df visibleArea{0, 0, 0, 0};
    };
    OutputViewState savedOutputView;
    RichTextEditStyle savedScreenStyle;           // the screen's style while a print or an export is laid out
    bool selecting = false;           // mouse drag in progress
    // Drag and drop of the selection: a press inside it arms a drag, which
    // starts once the pointer has moved a few pixels (a press and release
    // without moving just places the caret there).
    bool dragArmed = false;
    bool draggingText = false;
    Point2Df dragStartPoint{0, 0};
    RichDocPosition dropPosition;
    // The selected picture, and a resize in progress.
    bool imageSelected = false;
    RichDocPosition selectedImage;
    RichDocPosition imageSelectionAnchor, imageSelectionCaret;   // what SelectImage set
    // A column line being dragged: the table's columns as they are laid out
    // meanwhile (pixels), and as they were when it began.
    struct ColumnDrag {
        int blockIndex = -1;
        int line = 0;
        float startX = 0.0f;
        std::vector<float> startWidths;
        std::vector<float> widths;
        float room = 0.0f;          // the widest the table may get
        bool Moved() const { return widths != startWidths; }
        bool AtEdge() const { return line == 0 || line == static_cast<int>(widths.size()); }
    };
    std::optional<ColumnDrag> columnDrag;
    bool columnLineHover = false;   // the pointer is over one: the cursor says so
    void MoveColumnLine(float x);
    void FinishColumnDrag(bool keep);

    int resizeHandle = -1;
    Rect2Df resizeStartRect{0, 0, 0, 0};
    Point2Df resizeStartPoint{0, 0};
    Rect2Df resizePreview{0, 0, 0, 0};
    // Preferred x for Up/Down motion, so walking through short lines does not
    // drag the caret leftwards. -1 = recompute from the caret.
    float goalColumnX = -1.0f;

    RichFindOptions findOptions;

    // Spell checking. spellContextId identifies this element to the shared
    // service; spellBlockStarts maps a result's byte offsets back onto blocks.
    bool spellCheckEnabled = false;
    std::vector<SpellError> spellErrors;
    std::vector<int> spellBlockStarts;
    uint64_t spellGeneration = 0;     // the dictionary's, at the last check asked for
    std::string spellText;            // the text the errors on hand describe
    uint64_t spellPendingJobId = 0;   // the job whose result describes the document now
    uint64_t spellContextId = 0;
    SpellCheckOptions spellOptions;
    bool autoCorrectEnabled = true;
    // Where OpenSpellSuggestions opened the menu last and where the caret was,
    // for the next press to go on from; npos once the text changed.
    size_t lastSuggestionByte = std::string::npos;
    size_t lastSuggestionCaret = std::string::npos;
    std::shared_ptr<UltraCanvasMenu> spellSuggestionMenu;
    // Cleared by the destructor: the worker-thread notifier can outlive the
    // element, and both of its hops test this before touching it.
    std::shared_ptr<std::atomic<bool>> spellAlive =
        std::make_shared<std::atomic<bool>>(true);

    // Rich clipboard within the process: the system clipboard carries the
    // plain text, and a paste whose text matches what was copied restores the
    // formatting too. Cross-application rich paste needs the clipboard MIME
    // flavours that UltraCanvasClipboardBackend does not carry yet.
    static std::vector<RichDocBlock> internalClipboard;
    static std::string internalClipboardText;
    // The document the copy came from, and its pictures (a paste into
    // another document takes the pictures along).
    static const UCRichDocument* internalClipboardSource;
    static std::vector<RichDocMedia> internalClipboardMedia;
    // Blocks from another document made this one's: pictures added to its
    // media, and what points into the other document (notes, comments,
    // tracked-change authors, bookmarks) dropped.
    void AdoptForeignBlocks(std::vector<RichDocBlock>& blocks, const std::vector<RichDocMedia>& media);
};

// ===== FACTORY =====

inline std::shared_ptr<UltraCanvasRichTextEdit> CreateRichTextEdit(
        const std::string& name, float x, float y, float width, float height) {
    return std::make_shared<UltraCanvasRichTextEdit>(name, x, y, width, height);
}

} // namespace UltraCanvas
