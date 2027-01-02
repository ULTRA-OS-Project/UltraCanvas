# UltraCanvasRichTextEdit

<!-- doc-check: std::string path; void ShowError(const std::string& message); std::vector<uint8_t> BytesFor(const std::string& src); bool ShowMyOwnMenu(const UCEvent& event); -->

The WYSIWYG editing element: the caret sits in rendered text, and **bold is a
state of the selection** rather than two asterisks in a buffer.

- Header: `UltraCanvas/include/UltraCanvasRichTextEdit.h`
- Editing core (UI-free): `UltraCanvas/include/UltraCanvasRichDocumentEditor.h`
- Document model: `UltraCanvas/include/UltraCanvasRichDocument.h`
- Design notes: [`WYSIWYGElementInvestigation.md`](WYSIWYGElementInvestigation.md)

## Contents

- [When to use it (and when not to)](#when-to-use-it-and-when-not-to)
- [Three layers](#three-layers)
- [Minimal use](#minimal-use)
- [Opening and saving documents](#opening-and-saving-documents)
  - [From HTML, and back](#from-html-and-back)
  - [Quote levels](#quote-levels)
- [Building the toolbar](#building-the-toolbar)
- [The editing surface](#the-editing-surface)
  - [Character formatting](#character-formatting)
  - [Paragraph formatting](#paragraph-formatting)
  - [Named styles](#named-styles)
  - [Contents, captions, bookmarks and cross-references](#contents-captions-bookmarks-and-cross-references)
  - [Comments](#comments)
  - [Tracked changes](#tracked-changes)
  - [Tables](#tables)
  - [Pictures: selecting, resizing, alt text](#pictures-selecting-resizing-alt-text)
  - [Floating pictures](#floating-pictures)
  - [Check lists](#check-lists)
  - [Formulas](#formulas)
  - [Charts](#charts)
  - [Structure](#structure)
- [Document dialogs](#document-dialogs)
- [Navigator](#navigator)
- [Following the theme](#following-the-theme)
  - [A document's colours on a dark page](#a-documents-colours-on-a-dark-page)
- [Keyboard](#keyboard)
- [Autoformat as you type](#autoformat-as-you-type)
- [Input methods](#input-methods)
- [Right-to-left text](#right-to-left-text)
- [Fonts for other scripts](#fonts-for-other-scripts)
  - [Missing fonts](#missing-fonts)
- [Accessibility](#accessibility)
- [Drag and drop](#drag-and-drop)
- [Find and replace](#find-and-replace)
- [Spell checking](#spell-checking)
- [Undo](#undo)
- [Clipboard](#clipboard)
- [Style](#style)
- [Paragraph layout from documents](#paragraph-layout-from-documents)
- [Read-only rendering](#read-only-rendering)
- [Page view](#page-view)
- [PDF and printing](#pdf-and-printing)
- [Zoom and scrolling sideways](#zoom-and-scrolling-sideways)
- [What is not implemented yet](#what-is-not-implemented-yet)
- [Related](#related)

## When to use it (and when not to)

| Editing… | Element |
|---|---|
| Source code, logs, configuration, plain text | `UltraCanvasTextArea` (`PlainText`) |
| Markdown, with a live preview and the caret line showing its source | `UltraCanvasTextArea` (`MarkdownHybrid`) |
| A word-processing document — fonts, sizes, colours, alignment, headings, lists, tables, images | **`UltraCanvasRichTextEdit`** |

The dividing line is the document model, not the look. The TextArea's document
is a list of text lines, so formatting is re-derived from markup every frame
and anything Markdown cannot spell cannot be typed. This element's document is
a `UCRichDocument` — the same block/run model the ODT, DOCX, legacy `.doc` and
LaTeX readers and writers already produce — so a 14 pt Georgia run in red
survives a round trip through `.odt` or `.docx`.

## Three layers

```
UltraCanvasRichTextEdit    element: layout, rendering, mouse/keyboard, caret, scrolling
        |
UCRichDocumentEditor       editing core: positions, commands, formatting, undo   (UI-free)
        |
UCRichDocument             document model: blocks, runs, media, serializers      (UI-free)
```

Both lower layers are plain C++ over std types, so every editing rule is
testable without a display (`Tests/RichTextEditorTest.cpp`).

**Positions are `{blockIndex, cellRow, cellColumn, byteOffset}`** — the offset
is into the *concatenated run text* of one **text container**, never a
`{run, offset}` pair. A container is either a block's own runs
(`cellRow == cellColumn == -1`, which is every position outside a table) or one
cell of a table block. Applying a format splits
and merges runs constantly; a caret must not move when the run structure
changes underneath it. That same string is what the element hands to
`ITextLayout`, so hit testing and caret geometry need no translation layer.

## Minimal use

```cpp
#include "UltraCanvasRichTextEdit.h"

auto editor = CreateRichTextEdit("editor", 0, 0, 800, 600);
window->AddChild(editor);

editor->SetMarkdown("# Report\n\nSome **bold** text and a [link](https://example.com).\n");
editor->onDocumentChanged = [editor]() {
    // Title bar dirty marker, autosave timer, ...
    (void)editor->IsModified();
};
```

## Opening and saving documents

The element performs **no file I/O**, exactly like `UltraCanvasTextArea`:
applications load and save through the framework's document front door and hand
the result over.

```cpp
#include "UltraCanvasFileLoader.h"

std::string error;
if (auto document = UltraCanvasFileLoader::LoadTextDocument(path, error)) {
    editor->SetDocument(document);          // .odt / .docx / .doc / .tex / .md
} else {
    ShowError(error);
}

// Saving: the element hands back the same document, edits included. The
// Save dialog's types are AddTextDocumentSaveTypes (ODT, DOCX), its Open
// dialog's AddTextDocumentLoadTypes.
UltraCanvasFileLoader::SaveTextDocument(*editor->GetDocument(), savePath, error);
```

Because the element shares ownership of the document (`std::shared_ptr`), an
application can keep holding it — to save it, to inspect blocks the user never
touched, or to hand the same document to a read-only view.

### From HTML, and back

`HTMLRichDocumentImporter.h` turns HTML (a page, a fragment, a mail's HTML
body) into a `UCRichDocument`, through the same parser and style resolver the
HTML reader renders with, so `<style>` blocks, inline styles and the
presentational attributes mail is still written with (`<font color face
size>`, `bgcolor`, `align`) all count:

```cpp
#include "HTMLReader/HTMLRichDocumentImporter.h"

HTMLRichImportOptions options;
options.quoteLevel = 1;                                  // all of it inside a quote
options.resolveImage = [&](const std::string& src, HTMLRichImportImage& out) {
    out.data = BytesFor(src);                            // cid:, a file, a cached URL
    return !out.data.empty();                            // false: alt text instead
};
auto document = std::make_shared<UCRichDocument>(ImportHTMLToRichDocument(html, options));
editor->SetDocument(document);

// ...and out again, pictures pointing wherever the caller keeps them.
RichDocumentHTMLOptions out;
out.imageSource = [](int mediaIndex) { return "cid:part" + std::to_string(mediaIndex); };
std::string html = document->ToHTML(out);                // default: data: URIs
```

Two more hooks of `RichDocumentHTMLOptions` make the HTML a web page's:
`headingId` answers the `id` each heading carries, given its level and
text, so a table of contents and a link's `#anchor` can reach it; and
`codeBlock` writes a code block's whole HTML itself, given its fence
language and text - highlighted, say. Unset, the output is unchanged.
UltraSite's Markdown pages are written through both
(`Docs/Modules/UltraSite/README.md`).

| HTML | becomes |
|---|---|
| `<p>`, `<div>`, `<h1>`–`<h6>`, `<hr>` | paragraphs, headings, rules; `<br>` a line break; the space between blocks is the elements' margins, collapsed as CSS does |
| `<ul>`, `<ol start type>`, `<li value>` | list items with level, format and start number |
| `<blockquote>` | the blocks' quote level (below) |
| `<b> <i> <u> <s> <sub> <sup> <code> <a href>` | run formatting and links (`javascript:` links are dropped) |
| colours, `background-color` on inline text, font family and size | run colour, highlight, font; text at the base size gets no size of its own |
| `text-align`, `align`, `<center>`, left margin/padding | alignment and left indent (the right indent of a right-to-left paragraph, whose indents are mirrored) |
| `<img>` | a picture paragraph when it is alone in its block, else a picture in the line; sizes kept; 1×1 tracking pixels dropped |
| `<table>` with several columns | a table (spans, cell colours, borders, padding, widths) |
| a one-column `<table>` | unwrapped into the text flow: that is mail layout scaffolding |
| a table inside a table cell | lines of that cell (the model has no nested tables) |

### Quote levels

`RichDocBlock::quoteLevel` says how many quotes a block sits inside - a mail
reply's quoted text is level 1, what that mail quoted level 2. Unlike the
`BlockQuote` block type (one quoted paragraph), a level applies to any block:
a quoted heading, list, table or picture stays what it is. The element draws
one bar per level at the block's left and indents it by `style.quoteIndent`
per level; `ToHTML` nests `<blockquote type="cite">`, `ToPlainText` and
`ToMarkdown` put `> ` per level in front of the lines. Editing follows mail
programs: Enter keeps the level, Enter on an empty quoted line and Backspace
at the start of a quoted block each step one level out (undoable). For a
toolbar, `IncreaseQuoteLevel()` / `DecreaseQuoteLevel()` move every block the
selection touches (or the caret's) one level in or out, between 0 and 8.

UltraTexter does exactly this: a `.odt`/`.docx`/`.doc` tab holds the document
`UltraCanvasFileLoader::LoadTextDocument` produced, hands it to the element, and
hands the same object back to `SaveTextDocument` — no conversion in either
direction. See
`Apps/Texter/UltraCanvasTextEditor.cpp` (`LoadWordIntoDocument`,
`SaveRichDocumentAs`) for a worked integration, including how the element is
swapped into an existing tab layout and how a shared formatting toolbar drives
either this element or a Markdown text area.

## Building the toolbar

The element draws **no chrome**. Build the toolbar from real elements (framework
rule — see [AGENTS.md](../../AGENTS.md)) and drive it from `GetFormatState()`,
which reports every attribute as on, off or *mixed* across the selection:

```cpp
auto toolbar = std::make_shared<UltraCanvasToolbar>("format-bar", 0, 0, 800, 40);

// A toggle button carries its own on/off state: SetCanToggled(true) (which
// AddToggleButton does) makes it report through onToggle and hold its pressed
// look afterwards.
auto boldButton = toolbar->AddToggleButton("bold", "B", "",
    [editorRaw](bool) { editorRaw->ToggleBold(); SyncToolbar(); });
// Toolbar buttons must not take the focus, or pressing Bold and carrying on
// typing would type into the button.
boldButton->SetAcceptsFocus(false);

auto styleBox = toolbar->AddDropdownButton("style", "",
    {"Body text", "Heading 1", "Heading 2"}, nullptr);
styleBox->onSelectionChanged = [editorRaw](int index, const DropdownItem&) {
    editorRaw->SetHeadingLevel(index);       // 0 = body text
    SyncToolbar();
};

// Keep the toolbar in step with the caret.
void SyncToolbar() {
    RichCharFormatState state = editorRaw->GetFormatState();
    boldButton->SetPressed(RichCharFormatState::IsOn(state.bold));
    // `false` = do not re-notify, or writing the box back would re-apply the
    // style that was just read out of the document.
    styleBox->SetSelectedIndex(editorRaw->GetCurrentHeadingLevel(), false);
}
editor->onSelectionChanged = SyncToolbar;
editor->onDocumentChanged = SyncToolbar;
```

Two things that only show up once it is wired for real:

- **Call the sync after a toolbar action too.** Pressing Bold at a *collapsed*
  caret arms the format instead of editing anything, so it raises neither
  `onDocumentChanged` nor `onSelectionChanged` — the toolbar would show the old
  state until the caret next moved.
- **Point one direction of the wiring with raw pointers.** The element owns
  `onSelectionChanged`, and the container owns both the element and the
  toolbar; capturing the widgets' `shared_ptr`s in the element's callbacks
  *and* the element's in theirs closes an ownership cycle that never frees the
  page. `Apps/DemoApp/UltraCanvasWYSIWYGExamples.cpp` is the worked example.

`Tri::Mixed` is a real state: a selection spanning bold and plain text is
neither, and a toolbar should show that rather than lying in one direction.

## The editing surface

### Character formatting

```cpp
editor->ToggleBold();            // Ctrl+B
editor->ToggleItalic();          // Ctrl+I
editor->ToggleUnderline();       // Ctrl+U
editor->ToggleStrikethrough();
editor->ToggleInlineCode();
editor->ToggleSubscript();       // mutually exclusive with superscript
editor->ToggleSuperscript();
editor->SetFontFamily("Georgia");
editor->SetFontSize(14.0f);
editor->SetTextColor("#CC0000");
editor->SetHighlightColor("#FFF59D");  // the background behind the text; "" removes it
editor->SetLink("https://example.com");
editor->ClearFormatting();

RichCharFormatDelta exactly;     // set, rather than flip: a checkbox's state
exactly.setBold = true;
exactly.bold = false;
editor->ApplyCharFormat(exactly);
```

With a selection these apply to it. With a collapsed caret they **arm** the
format for the next typed character — pressing Bold and carrying on typing does
what a word processor does. `ApplyCharFormat` sets what the delta names to
the value given, where the toggles flip it - the call for a panel of
checkboxes, which knows what it wants rather than what the text has.

### Paragraph formatting

```cpp
editor->SetHeadingLevel(2);                     // 0 = body text
editor->SetAlignment(RichTextAlign::Center);
editor->ToggleBulletList();
editor->ToggleNumberedList();
editor->IndentList();                           // Tab inside a list
editor->OutdentList();                          // Shift+Tab
editor->ToggleBlockQuote();
editor->ToggleCodeBlock("cpp");
```

Each applies to every block the selection touches. A selection that ends exactly
at the start of a block does not include it, which is what users expect when
they drag down to the next paragraph.

A paragraph's whole layout - what a paragraph dialog shows - is one
`RichParagraphFormat`: alignment, indents (`firstLineIndentPt` negative for a
hanging indent), space before and after (below 0 = not stated: the view's own
spacing), line spacing as a multiple or a fixed height (`lineHeightPt`, at
least that with `lineHeightAtLeast`), and tab stops. `SetParagraphFormat`
gives it to every paragraph the selection touches, as one undo step; in a
table cell the alignment and the line spacing go to the cell (or to every
selected cell):

```cpp
RichParagraphFormat format = editor->GetParagraphFormat();   // the caret's paragraph
format.leftIndentPt = 36.0f;
format.firstLineIndentPt = -18.0f;              // hanging
format.spaceAfterPt = 6.0f;
format.lineSpacing = 1.5f;
format.tabStops = {{144.0f, RichTabKind::Right}};
editor->SetParagraphFormat(format);             // false when nothing changed
```

`GetParagraphFormat` says what the paragraph itself states. A tool panel
shows what applies instead: `GetEffectiveParagraphFormat` gives each value as
the paragraph is laid out - its own, else its paragraph style's
(`UCRichDocument::ParagraphStyleOf`: Normal's for a paragraph naming none, a
heading's level style), else the view's (no space before, the view's block
spacing after, single lines) - and flags the values the paragraphs of the
selection disagree on, the only ones to show as "-". A paragraph that states
no spacing is laid out with its style's, so a heading made with
`SetHeadingLevel` has Heading 1's 12 pt above it:

```cpp
const RichParagraphFormatState now = editor->GetEffectiveParagraphFormat();
if (!now.spaceBeforeMixed) {
    float before = now.format.spaceBeforePt;    // never "not stated" here
    (void)before;
}
```

A list's marker - a number in a format, a bullet, a check list's box - is a
`RichListMarker`; `SetListMarker` makes the selection's paragraphs list items
with it (one undo step), `EndList` makes them plain paragraphs again:

```cpp
RichListMarker lettered;
lettered.ordered = true;
lettered.numberFormat = RichNumberFormat::LowerLetter;   // a. b. c.
editor->SetListMarker(lettered);                         // also UpperLetter A. B., LowerRoman i. ii., UpperRoman I. II.
RichListMarker marker;
bool mixed = false;
const bool inList = editor->GetListMarker(marker, mixed);   // false: no list item
(void)inList;
editor->EndList();
```

Tracking - extra room between every two letters of the whole text, as a drawing
program's letter spacing - is part of the element's style, in pixels at 100%
(ArtCreator sets it for the text typed on its page):

```cpp
RichTextEditStyle style = editor->GetStyle();
style.letterSpacing = 1.5f;                     // 0 = the font's own spacing
editor->SetStyle(style);
```

Some words can have a letter spacing of their own, over the whole text's - a
run's `letterSpacingPt`, in points (below 0 sets the letters closer). It is a
character format like the font or the colour: `ApplyCharFormat` sets it on the
selection (or arms it for what is typed next), `GetFormatState` reports it, and
the ODT, DOCX and HTML writers and readers keep it (`fo:letter-spacing`,
`w:spacing`, CSS `letter-spacing`) - a character style's too:

```cpp
RichCharFormatDelta wider;
wider.setLetterSpacing = true;
wider.letterSpacingPt = 2.0f;                   // std::nullopt: the whole text's again
editor->ApplyCharFormat(wider);
const RichCharFormatState now = editor->GetFormatState();
// now.letterSpacingPt: the selection's, unset when it has none of its own
// or the selected runs disagree (now.letterSpacingMixed)
```

### Named styles

```cpp
editor->ApplyParagraphStyle("Heading2");        // a heading, with its look
editor->ApplyCharacterStyle("Emphasis");        // on the selection; "" removes it
RichStyle callout;                              // add one, or change one
callout.id = "Callout"; callout.name = "Call Out"; callout.basedOn = "Normal";
callout.character.bold = true;
callout.paragraph.leftIndentPt = 20.0f;
editor->UpdateStyle(callout);
editor->NewStyleFromCaret("My Title");          // from the paragraph at the caret
editor->UpdateStyleFromCaret();                 // its style redefined to match it
for (const RichStyle& s : editor->GetStyles()) { /* a style box */ }
```

`UCRichDocument::styles` holds the document's paragraph and character styles
(`RichStyle`: id, display name, `basedOn`, `nextStyle`, and optional character
and paragraph properties). A block names its paragraph style in `styleId`, a
run its character style in `characterStyleId`. The formatting itself stays on
the blocks and runs - every view, serializer and writer keeps working as before
- and the style is what lets a change reach them: `UpdateStyle` changes every
paragraph and run that has the style, or a style based on it, except in a
property formatted directly (one whose value is not what the style used to
give it). Styles and text change as one undo step. A heading style makes a
heading (`headingLevel`); Enter after a paragraph gives the next one the
style's `nextStyle` (body text after a heading). A document without styles gets
`UCRichDocument::DefaultStyles()` - Normal, Title, Subtitle, Heading 1-6,
Quote, Code; Strong, Emphasis, Source Text - the first time one is applied.
DOCX (`styles.xml`, `w:pStyle`, `w:rStyle`) and ODT (`office:styles`, text and
paragraph style names, Writer's "Standard" and "Heading_20_N" read as Normal
and HeadingN) keep them both ways.

### Contents, captions, bookmarks and cross-references

```cpp
editor->InsertTableOfContents();                 // headings 1-3, before the caret's paragraph
std::string fig = editor->InsertCaption("Figure", "The test rig");   // under the picture at the caret
editor->InsertCrossReference(fig);               // "Figure 1" - renumbers with the captions
editor->InsertCrossReference(fig, /*pageNumber*/ true);
editor->AddBookmark("method");                   // on the caret's paragraph
editor->GoToBookmark("method");
editor->UpdateTableOfContents();                 // after headings were added or renamed
```

A caption is a paragraph ("Figure 2: text", in the *Caption* style) whose
number is a `RichTextRun::Field::Sequence` field: captions number themselves
per label in document order, and a new one before the others moves them all
on. A cross-reference (`Field::Reference`) shows its bookmark's caption label
and number, or the bookmarked paragraph's text; `Field::PageReference` shows
its page. A table of contents is a run of paragraphs with
`RichDocBlock::tocLevel`, one per heading, each ending in a page reference to
a bookmark on its heading (headings without one are given one): in page view
the numbers are the pages the headings are on, and they follow every edit.
`UpdateTableOfContents()` rebuilds the entries (new, renamed or removed
headings); it is one undo step. Ctrl+click on an entry, a cross-reference or a
link to `#name` goes there. Bookmarks (`RichDocBlock::bookmarks`) are
paragraph-level; a pasted copy of a bookmarked paragraph does not take its
bookmark. DOCX (`SEQ`, `REF`, `PAGEREF`, `w:bookmarkStart`, TOC-styled
paragraphs, `w:hyperlink w:anchor`) and ODT (`text:sequence`,
`text:bookmark-ref`, `text:bookmark`, `text:table-of-content`) read and write
all of it; a LibreOffice table of contents' page numbers become page
references to its headings on the way in.

### Comments

```cpp
editor->SetCommentAuthor("Ada Lovelace");
int c = editor->AddComment("Is this right?");   // on the selection, or the word at the caret
editor->SetCommentResolved(c, true);
editor->onCommentActivated = [&](int index) { /* open an editor, then SetCommentText */ };
```

Commented text is shaded (`style.commentHighlightColor`, not for resolved
comments) and the comments are shown in a pane at the element's right
(`style.commentPaneWidth`), each box level with its text or just below the
box above; the text column narrows to make room, and the pane goes when the
last comment does (or `SetShowComments(false)`). The comment the caret is in
is outlined and joined to its text by a dotted line. Clicking a box selects
its text; double-clicking calls `onCommentActivated`. In the model a comment
is `UCRichDocument::comments` (`RichComment`: author, initials, date, text,
resolved) and the runs it covers carry its index in `RichTextRun::commentIds`,
so it moves and grows with its text; `RemoveComment` is one undo step, and a
comment whose text is deleted disappears. `GoToNextComment()` and
`GoToPreviousComment()` select the next or previous comment's text in document
order, wrapping round, and `GoToComment(index)` one comment's. Comments are not printed or
exported to PDF. DOCX (`comments.xml`, ranges that may cross paragraphs) and
ODT (`office:annotation`, with LibreOffice's resolved flag) read and write
them; DOCX does not keep the resolved flag.

### Tracked changes

```cpp
editor->SetCommentAuthor("Ada Lovelace");        // signs comments and changes
editor->SetTrackChanges(true);
// ... typing is marked inserted, deleting marks text deleted ...
editor->GoToNextChange();                        // selects it; GoToPreviousChange() goes back
editor->AcceptChangeAtCaret();                   // or RejectChangeAtCaret, AcceptAllChanges, RejectAllChanges
```

With tracking on, typed and pasted text is a tracked insertion (underlined,
`style.insertionColor`) and deleted text stays, struck through
(`style.deletionColor`), with the caret moving past it (before it for
Backspace). Deleting a tracked insertion removes it outright. Accepting keeps
insertions and drops deletions; rejecting does the opposite; each is one undo
step. In the model a change is `RichTextRun::change` (`Inserted`/`Deleted`)
with `revision` indexing `UCRichDocument::revisions` (author and date).
Paragraph breaks, tables and pictures are edited untracked, and so is text
typed with tracking off, even next to a change. Markdown, HTML and plain-text
export give the text as it would be with the changes accepted. DOCX (`w:ins`,
`w:del` with `w:delText`, moves as a deletion plus an insertion - they used to
be accepted silently on load) and ODT (`text:tracked-changes` with
change-start/end and deletion points) read and write them.

### Tables

The caret goes inside table cells: click into one, type, select, format, and
**Tab** / **Shift+Tab** walk the cells in reading order.

```cpp
RichDocPosition cell(tableBlock, /*row*/ 1, /*column*/ 0, /*byteOffset*/ 0);
editor->GetEditor().SetCaret(cell);
std::string text = editor->GetEditor().TextAt(cell);
```

Three rules make cell editing behave the way a word processor does rather than
the way a naive text model would:

- **Enter inside a cell adds a line to the cell**, it does not split the table's
  block in two.
- **Backspace at the start of a cell steps to the previous cell** and deletes
  nothing — cells cannot be merged by deleting the text between them, so there
  is nothing sensible to join.
- **A selection never spans two cells** (nor crosses into or out of one). The
  moving end is held at the edge of the anchor's container, because a range
  that spanned cells would describe an edit no table can honour.

**Merged cells are laid out on the grid.** A cell spanning columns is drawn that
many columns wide and the cells beside it shift past it; a cell spanning rows
stretches down over them and owns its column in every row it covers. A cell's
position stays `{row, index-within-row}` — the grid column is geometry only, so
spans never move a caret.

Search reaches into cells, so **find and replace now cover table content**.
`AllContainers()` enumerates every container in document order if you need to
walk the document yourself.

#### Editing a table's structure

Tables are created and reshaped from the caret, so a menu item says what the
user means — "insert a row below *this* one":

```cpp
editor->InsertTable(3, 4, /*headerRow=*/true);   // caret lands in the first cell
editor->InsertTable(3, 4, *FindRichTableDesign("grid"));   // with lines of its own, as Word and Writer insert one

editor->InsertRowAbove();      editor->InsertRowBelow();
editor->InsertColumnLeft();    editor->InsertColumnRight();
editor->DeleteCurrentRow();    editor->DeleteCurrentColumn();
editor->MergeWithCellRight();  editor->MergeWithCellBelow();
editor->SplitCurrentCell();
```

Each returns `false` when it does not apply — the caret is not in a table,
there is no neighbour to merge with, the cell is not merged — which is also
what a menu should ask to decide whether to offer the item:

```cpp
if (editor->IsCaretInTable()) {
    int rows = 0, columns = 0, row = 0, column = 0;
    editor->CaretTableGeometry(rows, columns, row, column);   // for "Delete row 2 of 5"
    MenuItemData split = MenuItemData::Action("Split Cell", [editor]() { editor->SplitCurrentCell(); });
    split.enabled = editor->CanSplitCurrentCell();            // greyed out when nothing is merged
}
```

Each operation is **one undo step**, and each keeps the grid rectangular:

- A span reaching across an insertion point **grows** rather than being cut in
  two, because the text in it lives in one cell and cannot be in two places.
- A span reaching into a deleted row or column **shrinks**; where the span
  *started* in the deleted row, the cell moves down into the next one instead,
  so its text is not deleted along with the row.
- **Merging keeps the text of every cell it absorbs**, appended to the
  surviving cell. A merge is a layout decision, and dropping what somebody
  typed would be a silent deletion.
- A merge whose rectangle would cut an existing span in half is **refused**:
  the model cannot store half a cell, so approximating it would corrupt the
  grid.
- Deleting the last row or the last column deletes the table, because a table
  with no cells has nothing to type into and no way back.

Cells are stored sparsely — a merged cell is one `RichTableCell` with a span,
and the slots it covers hold nothing — so **a cell's index within its row is
not its column**. `BuildTableGrid()` (in `UltraCanvasRichDocument.h`) resolves
which cell occupies each slot, and is what both the layout and these operations
use; positions keep addressing cells as `{row, index-within-row}`.
A damaged file may claim a grid no computer has room for (a few rows, each
millions of columns wide): it gets one of fewer columns, and `OriginOf()` is
false for a cell past them.

#### A table's properties

```cpp
RichTableProperties table;
if (editor->GetTableProperties(table)) {         // the caret's table
    table.widthPercent = 60.0f;                  // of the column; widthPt for a fixed width
    table.align = RichTextAlign::Center;
    table.headerRow = true;
    table.borderWidthPt = 0.5f;                  // < 0: the editor's own grid; 0: no lines
    table.borderColor = "#808080";
    table.borderStyle = RichBorderStyle::Dashed; // Solid, Dashed, Dotted or Double
    table.borderStyleMixed = false;              // every line takes it
    table.cellPaddingPt = 4.0f;                  // < 0: the view's default
    editor->SetTableProperties(table);           // one undo step
}
```

`RichTableProperties` is what a table dialog shows: the table's width
(`RichDocBlock::tableWidthPercent` / `tableWidthPt`), where a narrower one sits
(`tableAlign`, `tableIndentPt`), `tableAutoFit`, whether the first row is a
header row, and what every cell has in common - its lines, padding and
vertical alignment. A border of the document's own (`borderWidthPt >= 0`) sets
`tableBordersFromDocument`, so the cells' lines are drawn instead of the
editor's grid.

The lines' style - `borderStyle`, a `RichBorderStyle`: `Solid` (the default),
`Dashed`, `Dotted` or `Double` - is read from the first line a cell draws, and
`borderStyleMixed` says the cells' lines are not all of it (a Word table with
a double frame and single lines inside). Set back with the mixed flag still
on and the style as read - a header row turned on, the padding changed - each
line keeps its own style; with the flag off every line takes `borderStyle`.
On the view's own grid (`borderWidthPt < 0`) there are no lines to have a
style, and a style given with it changes nothing. The view draws a dashed or
dotted line with a dash pattern and a double one as two thin lines, and the
DOCX (`w:tcBorders` `w:val`), ODT (`fo:border`) and HTML (`border-*`) writers
and readers keep it.

The width and the colour work the same way, and so do the cells' padding and
vertical alignment: `borderWidthMixed`, `borderColorMixed`, `cellPaddingMixed`
and `verticalAlignMixed` say the lines or cells differ (a Word table's thick
frame round thin inner lines, lines on some sides only, cells padded at the
sides only). `SetTableProperties` changes a property only where it was
changed - a value other than the one read, or its mixed flag turned off - so
a header row turned on keeps every line and every cell as it was, a colour
chosen leaves each line its width, and a width chosen gives every line that
width.

`GetEffectiveTableProperties` gives the same as the table is drawn: where
the document states no lines, the width of the view's grid line (0.75 pt),
and where it states no padding, the view's. A cell's fill - the caret's
cell, or every selected cell - is `GetCellShading` / `SetCellShading`
(`"#RRGGBB"`, `""` for none; one undo step), drawn whether the table's lines
are the document's or the view's grid, and written by the DOCX and ODT
writers either way:

```cpp
RichTableProperties drawn;
if (editor->GetEffectiveTableProperties(drawn)) {
    float line = drawn.borderWidthPt;            // 0.75 on the view's own grid
    (void)line;
}
editor->SetCellShading("#FFC000");
std::string fill;
if (editor->GetCellShading(fill)) {              // false: no table, or cells that differ
    // fill == "#FFC000"
}
```

#### A table's lines and designs

Which cells a change is for is a `RichTableScope`: the selected `Cells` (or
the caret's), their whole `Row`s or `Column`s, or the `Table`. Which of their
lines, a `RichTableLines`: the four sides round the block and the lines inside
it. A line between two cells is one line: drawn or taken away on both.

```cpp
const RichBorder red{1.5f, "#C00000", RichBorderStyle::Solid};
editor->SetCellBorders(RichTableScope::Row, RichTableLines::Outside(), red);
editor->SetCellBorders(RichTableScope::Table, RichTableLines::Inside(), RichBorder());   // width 0: taken away
RichBorder dashed;
dashed.style = RichBorderStyle::Dashed;
editor->RestyleCellBorders(RichTableScope::Table, dashed, /*width*/ false, /*style*/ true, /*color*/ false);
editor->SetCellShading(RichTableScope::Column, "#FFF2CC");

RichCellBorderState state;
if (editor->GetCellBorders(RichTableScope::Cells, state)) {
    const bool framed = state.drawn.top && state.drawn.bottom && state.drawn.left && state.drawn.right;
    const bool oneWidth = state.anyDrawn && !state.widthMixed;   // then state.line.widthPt
    (void)framed; (void)oneWidth;
}
```

A `RichTableDesign` is a look of the whole table - its lines, its header row
and the fill of its rows. `RichTableDesigns()` lists the framework's ("grid",
"none" for invisible lines, "frame", "rows", "header", "threelines", "bands",
"blue"):

```cpp
if (const RichTableDesign* design = FindRichTableDesign("header")) editor->ApplyTableDesign(*design);
```

A table on the view's own grid gets lines of its own with the first of these
calls: the grid it was drawn with, changed as asked. A row or a column added
later takes the lines, the frame included, along. All of it in one box for a
person: [UltraCanvasTableFormatBox](UltraCanvasTableFormatBox.md).

#### Column widths

**A line between two columns is dragged with the mouse**: over it the pointer
is a left-right arrow; the columns follow while it is dragged, and letting go
is one undo step. The column on one side grows by what the other loses. The
right edge of the table changes the last column and the table's width; dragged
back to the text's edge the table is as wide as the text again. A column
keeps a least width, Escape takes a drag back, a line inside a merged cell is
none, and a read-only view drags nothing. In code:

```cpp
editor->SetTableColumnWidths({100.0f, 200.0f, 150.0f});             // points; their proportions count
editor->SetTableColumnWidths({100.0f, 100.0f}, /*tableWidthPt*/ 200.0f);   // a narrower table; 0: as wide as the text
```

`GetLaidOutColumnWidths(blockIndex)` says how wide the columns are drawn, and
`GetColumnLineAt(point, blockIndex, line)` whether there is a line to drag at
a point.

#### Selecting a block of cells

Drag (or Shift+arrow) from one cell into another and the selection becomes a
block of whole cells - the smallest grid rectangle holding both, grown until no
merged cell sticks out of it - drawn filled, without a caret:

```cpp
if (editor->HasCellSelection()) editor->MergeSelectedCells();   // "merge these six"
editor->GetEditor().SelectCellRange(tableBlock, /*top*/ 0, /*left*/ 0, /*bottom*/ 1, /*right*/ 2);
```

On a cell selection Delete and Backspace empty the cells (the table keeps its
shape), typing replaces them from the top-left cell, character formatting and
`SetAlignment` apply to every cell, and Copy copies the cells as a table (plain
text: a tab between cells, a line per row). Pasting a copied table into a cell
fills the grid from that cell on, as a spreadsheet does; pasting paragraphs
into a cell keeps them in the cell, a line each. Extending a selection out of
a table stops at its edge; extending one into a table from outside takes the
whole table.

### Pictures: selecting, resizing, alt text

A click on a picture - a paragraph of its own or one in the line - selects it:
a frame with eight handles is drawn round it. Dragging a corner handle resizes
it in proportion, a side handle stretches it; release commits the size as one
undo step (`imageWidthPt` / `imageHeightPt`, never wider than the column).
Delete removes a selected picture. A right-click selects the picture under the
pointer first, so a host's context menu can offer picture items.

Floating text frames and drawings are selected the same way (not one behind
the text, which leaves the text to the clicks), and anything floating is
**moved by dragging it**: on release it is no longer aligned but offset from
what it is placed from - its paragraph, the page or the page's text area -
by `UCRichDocumentEditor::SetFloatOffset`, one undo step, and both writers
save the new place. A resized drawing keeps the size its shapes were drawn for
(`RichTextFrame::drawingWidthPt` / `drawingHeightPt`) and its shapes scale to
the new one. Frames and pictures in a header or footer are picked up, moved
and resized the same way while that header or footer is being edited.

```cpp
// Move the floating object whose placeholder is at {block, offset}.
editor->GetEditor().SetFloatOffset(RichDocPosition(block, placeholderOffset), /*xPt*/ 72, /*yPt*/ 12);
```

```cpp
if (editor->HasSelectedImage()) {
    editor->SetSelectedImageAltText("Quarterly revenue by region");
    editor->SetSelectedImageSize(/*widthPt*/ 240, /*heightPt*/ 160);
    // The text beside it, the picture at the column's right (one undo step).
    editor->SetSelectedImageWrap(RichTextRun::ImageWrap::Square, RichTextAlign::Right);
}
editor->SelectImage(RichDocPosition(imageBlock, 0));
// Editing core: pictures are addressed by where they sit.
editor->GetEditor().SetImageAltText(RichDocPosition(block, placeholderOffset), "Logo");
```

`SetSelectedImageWrap` (the editing core's `SetImageWrap`) changes how the
text goes round a picture; `GetSelectedImageWrap` reads it. A picture of its
own paragraph (a `RichBlockType::Image` block) that is made to float becomes
the one picture in the line of a paragraph, at the same position (`{block,
0}`), so it stays selected and one undo gives the block back.

**A picture's size.** The editing core's `GetImageInfo` gives the size a
picture *states*, in points, and 0 means "its own pixel size" - Word and ODF
files leave some pictures so - which the core, holding no decoder, cannot
turn into a number. The element decodes pictures to draw them, so it answers
for them: `GetImageDisplaySize` is the size the picture is laid out at, in
points - the stated size on each side that states one, else the decoded
picture's pixels at one to each 1/96 inch (a 64 x 32 px PNG is 48 x 24 pt),
through the very code the layout sizes it with. A Windows metafile (EMF,
WMF) is drawn at twice its size so it stays sharp at 200 %, but laid out and
reported at its own - the size its frame gives - not at those pixels. A line or column narrower
than that still draws it narrower, in proportion; this is the size the
document holds. `GetImageNaturalSize` is its size at 100 %, whatever it
states. Both return false when nothing is at the position or, for a picture
of its own size, when its media cannot be decoded (a text frame or drawing
has no media: only a stated size answers there).

```cpp
float widthPt = 0, heightPt = 0;
if (editor->HasSelectedImage()
    && editor->GetImageDisplaySize(editor->GetSelectedImage(), widthPt, heightPt)) {
    // Twice as wide, in proportion: one undo step.
    editor->SetSelectedImageSize(widthPt * 2, heightPt * 2);
}
float naturalW = 0, naturalH = 0;
if (editor->GetImageNaturalSize(editor->GetSelectedImage(), naturalW, naturalH))
    editor->SetSelectedImageSize(naturalW, naturalH);   // back to 100 %
```

### Floating pictures

A picture run with `imageWrap` other than `Inline` floats: its placeholder stays
where it is anchored in the text (so it moves with its paragraph and a
selection or Backspace covers it), but it takes no room in the line. It is
placed at its paragraph's top plus `imageOffsetYPt`, at the column's left or
right edge, centred, or `imageOffsetXPt` from the left (`imageFloatAlign`
`Left` / `Right` / `Center` / `Default`), and text treats it as `imageWrap`
says:

| `imageWrap` | Text |
|---|---|
| `Square` | flows beside it; paragraphs level with it are narrowed |
| `TopAndBottom` (or a centred `Square`) | stops above it and resumes below |
| `BehindText` / `InFrontOfText` | ignores it; it is drawn under / over the text |

Text that stops above a picture goes on right below it, with no distance of
its own, and a paragraph whose first line does not fit above the picture
starts below it. Where nothing floats - in a text frame, in a table cell -
such a picture stands on a line of its own, at the side or in the middle it
is aligned to, with the paragraph's words below it; a paragraph of nothing
else keeps its empty line under the picture.

DOCX `<wp:anchor>` pictures (wrap, `wp:align` or `wp:posOffset`, vertical
offset from the paragraph) and ODT frames anchored to a paragraph or character
(`style:wrap`, `style:horizontal-pos`, `svg:x`/`svg:y`) read into this and
write back out; HTML output floats them with CSS. A floating picture is
selected, resized and described like any other. In a table cell it stays in
the line.

The offsets may be negative: a banner anchored in a page's first paragraph
starts above it, at the sheet's top edge, and left of the text in the margin.
A picture placed from the page (`floatHorizontalFrom` `Page`) keeps its size
when it is wider than the column - a banner across the whole sheet - and in
page view every floating object is cut at the edges of its paragraph's page,
so one taller or wider than the sheet does not show on the next page or on
the desk.

**In a header or footer** a floating picture or frame floats too: on every
page it is placed from that page (or from its header paragraph), drawn with
the header - under the body's text, as in Word - and the page's body wraps
round it like round one of its own. That is how a Word letterhead keeps its
logo and sender block in the header. A frame there shows each page's page
number and page count. It cannot be selected or resized from the page; edit
the header for that.

The wrap works line by line, as in Writer: a paragraph beside a picture is
narrowed only for the lines level with it, and its lines below the picture
take the column's full width again. A top-and-bottom picture set lower down
in its own paragraph (`imageOffsetYPt`) keeps the lines that fit above it
there and continues the paragraph below it. (Such a paragraph is laid out in
two parts joined into one layout, so the caret, clicks and selection treat
it as one.) A paragraph that would be left too narrow beside a picture
starts below it instead.

**In a table cell.** A picture, frame or drawing the text ignores (`BehindText`,
`InFrontOfText`) floats from its cell: across from the left edge of the
cell's text, down from the line it is anchored in, and over the rest of the
table if it is bigger than the cell - a card's background picture, anchored in
the first cell, lies under the whole card. It takes no room, and it is drawn
but not picked up, moved or resized from the page. Any other frame or drawing
in a cell stands in the cell's line, as wide and tall as it says (a frame at
least as tall as its words; a drawing with room for its outline) - a photo
drawn as the fill of a shape. (Square and
top-and-bottom *pictures* in a cell stay in the line as before.)

A **table nested in a table cell** is such a frame: its blocks are the inner
table and `RichTextFrame::nestedTable` is set, so it has no box, padding or
guide line of its own and is as wide as the cell's text where its run names no
width. Its words are part of `ToPlainText()`. The DOCX reader makes one for
every `w:tbl` inside a `w:tc`, the ODT reader for every `table:table` inside
a `table:table-cell`; both writers write it back as a table in the cell. A
double-click on it - or `EditFrame(frameIndex)` - opens it for editing in
place, as a text frame's words are: the caret moves through its cells, rows
and columns are added and removed as in any table, and the cell around it
grows and shrinks with what is typed. A click outside, or
`FinishHeaderFooterEditing()`, ends it.

A **chart** in a DOCX (DrawingML, `c:chartSpace`) is read as such a drawing:
columns (side by side, stacked or stacked to 100%), bars lying down, lines
or a pie's slices for its series from the values the file keeps with it, a
value axis with its grid, the categories beside it and a legend. It is a
picture of the chart - saved again it is a drawing, not a chart. A .doc's
chart is the metafile picture Word stored with it, drawn by the vector
readers (`RegisterVectorFormatsPlugin()`).

A **drawing set in a paragraph's line** (wrap `Inline`: Word's `wp:inline`
shape, ODF's `as-char` one) stands in that line in the body too, where the
paragraph's alignment puts it; it is no float.

**Turned.** `RichTextRun::imageRotationDeg` turns a picture clockwise about
its centre - a floating one where it is placed, one in the line in a line as
tall as the turned picture (read and written by DOCX and ODT alike). A
floating picture's size and offsets are those of the box before the turn
(Word's `a:xfrm rot`, ODF's `draw:transform`), so a 150 x 389 pt picture
turned three quarters covers 389 x 150 pt round the same centre.

```cpp
RichTextRun banner;
banner.text = RichTextRun::kObjectReplacement;
banner.mediaIndex = document->AddMedia("banner.jpg", "image/jpeg", bytes);
banner.imageWidthPt = 150.0f;                       // before the turn
banner.imageHeightPt = 389.0f;
banner.imageWrap = RichTextRun::ImageWrap::BehindText;
banner.imageFloatAlign = RichTextAlign::Default;    // at imageOffsetXPt
banner.imageOffsetXPt = 113.0f;
banner.imageOffsetYPt = -118.0f;
banner.imageRotationDeg = 270.0f;                   // lies on its side
```

A picture or drawn shape standing in a line makes that line as tall as it is;
alone in its line it stands on the line's foot, with no descent under it (a
row of 14.4 pt icons is a 14.4 pt line, as in Word).

**Placed from the page.** By default a float counts across from the text
column and down from its paragraph. `floatHorizontalFrom` and
`floatVerticalFrom` (`RichTextRun::FloatOrigin`: `Paragraph`, `Margin`,
`Page`) make the offsets and the alignment count from the page's text area or
from the page's edges instead, and `floatVerticalAlign` (`Top`, `Middle`,
`Bottom`) aligns it down that area. In page view it then sits on the page its
paragraph is on - a letterhead's sender block 13 cm from the page's left edge
stays there whatever the margins. Outside page view a page-placed float sits
at its paragraph.

**Text frames.** A run with `frameIndex` (into `UCRichDocument::frames`) is a
text box: a `RichTextFrame`'s paragraphs with its `backgroundColor`,
`border` and `paddingPt`, floating like a picture. Its width is
`imageWidthPt` (half the column when 0) and its height is its text's, at
least `imageHeightPt`. ODT `draw:text-box`, DOCX `wps:txbx` and VML text
boxes, and DOC text boxes read into it, and both writers save it. In a
header or footer it floats as described above; in a table cell or inside
another frame it does not (a cell drops it, a frame shows its text in
line).

```cpp
auto document = std::make_shared<UCRichDocument>();
RichTextFrame sender;
RichDocBlock line;
RichTextRun text;
text.text = "Example Company";
line.runs = {text};
sender.blocks = {line};
sender.backgroundColor = "#eeeeee";
document->frames.push_back(sender);

RichTextRun box;
box.text = RichTextRun::kObjectReplacement;
box.frameIndex = 0;
box.imageWidthPt = 170.0f;
box.imageWrap = RichTextRun::ImageWrap::Square;
box.imageFloatAlign = RichTextAlign::Default;
box.floatHorizontalFrom = RichTextRun::FloatOrigin::Page;
box.floatVerticalFrom = RichTextRun::FloatOrigin::Page;
box.imageOffsetXPt = 368.5f;          // 13 cm from the page's left edge
box.imageOffsetYPt = 56.7f;           // 2 cm from its top
RichDocBlock address;
RichTextRun name;
name.text = "Recipient Name";
address.runs = {box, name};
document->blocks.push_back(address);
editor->SetDocument(document);
```

**Drawings.** A frame with `shapes` is a drawing: each `RichShape` - a
`Line`, `Rectangle`, `RoundRectangle`, `Ellipse`, `Path` (an outline from 0
to 1 across its box) or `Group` - is drawn in the frame's box with its
`fillColor`, `lineColor`, `lineWidthPt`, `dash` and arrowheads, turned by
`rotationDeg` and mirrored by `flipH` / `flipV`. The frame's own words sit
over its shapes, at `textAnchor` (top, middle or bottom); a group member's
words are a frame of their own (`RichShape::textFrame`, with `shapeText`
set), and a group member with a `mediaIndex` is a picture. A shape with two
or more `gradientStops` is filled with a gradient: linear at
`gradientAngleDeg` (clockwise from left-to-right), or radial from
`gradientCenterX` / `gradientCenterY`. A `fillPattern` (Word's preset names
- `"pct50"`, `"dnDiag"`, `"smCheck"` ... - or an 8 x 8 tile of its own,
`"bits:"` and 16 hex digits) draws in `fillColor` on `patternBackColor`
(none when empty); a `fillMediaIndex` fills the shape with a picture,
repeated at its own size or stretched (`fillPictureTiled`). A drawing with no
words is exactly as tall as it was drawn, so a rule (a line with no height)
takes no room. `RichShape::ApplyPreset` takes Word's outline names
(`"star5"`, `"rightArrow"`, `"flowChartDecision"`, ...). ODT, DOCX (DrawingML
and VML) and DOC (OfficeArt) shapes and groups read into it, and both writers
save it. A drawing is moved and resized like a picture; the shapes in it are
not edited one by one.

**A frame's words, edited in place.** A double-click on a floating text frame
(or a drawing with words) in the body opens its paragraphs where the frame
stands: they are laid out at its inner width over its fill and border, and
typed, formatted and undone like the body's; a click outside the frame, or
Escape, goes back, and they are written into `UCRichDocument::frames`.
`EditFrame(frameIndex)` does the same from code, `IsEditingFrame()` says
whether it is open, and `FinishHeaderFooterEditing()` closes it.

```cpp
if (editor->EditFrame(0)) {
    editor->GetEditor().InsertText("Example Company");
    editor->FinishHeaderFooterEditing();
}
```

**Metafile pictures.** EMF and WMF pictures and picture fills (Word 97 keeps
many pictures, and Writer's DOC export its hatches, that way) are drawn
through the Vector plugin's readers, at twice their size so they stay sharp
when zoomed; an application that does not register the plugin shows an empty
box in their place.

```cpp
RichShape rule;
rule.kind = RichShape::Kind::Line;
rule.widthPt = 425.0f;                // across the column; no height
rule.lineColor = "#1F4E79";
rule.lineWidthPt = 1.5f;
RichTextFrame drawing;
drawing.shapes = {rule};
document->frames.push_back(drawing);

RichTextRun under;
under.text = RichTextRun::kObjectReplacement;
under.frameIndex = static_cast<int>(document->frames.size()) - 1;
under.imageWidthPt = 425.0f;
under.imageWrap = RichTextRun::ImageWrap::TopAndBottom;
```

### Check lists

```cpp
editor->ToggleCheckList();        // the selected paragraphs become to-do items
editor->ToggleCheckedAtCaret();   // tick / untick (a click on the box does the same)
```

A check list item is an unordered `ListItem` with `RichDocBlock::checkbox`
set, ticked when `checked`. The element draws a box where the bullet would
be; clicking it toggles the tick as one undo step. Enter continues the list
with an unticked box. Markdown spells it `- [ ]` / `- [x]`; ODT and DOCX have
no check list, so they carry a ☐ or ☒ in front of the text, which
`UCRichDocument::ReadCheckboxPrefixes()` (run by every reader) turns back into
a check list item - Word's own check box content controls read the same way.

### Formulas

A run with `RichTextRun::math` holds LaTeX source and is drawn typeset
(through `UltraCanvasInlineMath`, on the line's baseline, never broken over
two lines). Put the caret inside it and the source appears in its place for
editing; move the caret away and it is typeset again. A `MathBlock` is typeset
in display style and centred until the caret enters it. Without the LaTeX
module, both show their source.

### Charts

A chart in a document is a frame with the chart's data
(`RichTextFrame::chart`, a `RichChart`: its kind, categories, series of
values, legend and title). The view draws it with the chart engine - the
same charts an application uses as elements
([`UltraCanvasEngineCharts.md`](UltraCanvasEngineCharts.md)):

| `RichChart::Kind` | Drawn by |
|---|---|
| `Column`, `Bar` (side by side, `stacked`, `percent`) | `UltraCanvasEngineBarChart` |
| `Line`, `Area` | `UltraCanvasEngineLineChart` (`smooth`: a curved line) |
| `Pie`, `Doughnut` | `UltraCanvasEnginePieChart` |
| `Scatter` | `UltraCanvasEngineScatterChart`, each series over its own x values; a series with a line is a joined group, `smooth` a curve through its points |
| `Bubble` | `UltraCanvasEngineScatterChart` with its size channel (`RichChartSeries::sizes`) |
| `Radar` | `UltraCanvasEngineRadarChart`, the categories its spokes on one range (`filled`: the shapes filled) |
| `Stock` | `UltraCanvasEngineFinancialChart`: series in the order high, low, close - bars - or open, high, low, close - candles |

The chart is laid out for the frame's own size and scaled into its place, so
it prints and exports as vectors and keeps its proportions under zoom. There
is no dialog for its data yet; its kind, title and legend are changed through
the selection below.

```cpp
#include "UltraCanvasRichDocumentChart.h"

// The same chart as a live element of an application's own:
const RichTextFrame& frame = document->frames[frameIndex];
if (frame.chart.IsChart()) {
    auto element = CreateRichDocumentChart(frame.chart, 480, 300);
    container->AddChild(element);
}
```

The DOCX reader fills the data from the chart part (`c:chartSpace`) and the
writer writes it back as one; the ODT reader fills it from the chart object
(`Object N/content.xml`, a `chart:chart` over its own table - Writer's
charts) and the writer writes one back. So the chart is still a chart in
Word and in Writer, and through a conversion between the two formats. The
frame also holds the chart as drawn shapes (`RichTextFrame::shapes`, made by
`UCRichDocument::ChartAsShapes`): what a consumer without the UI stack has.

#### Selecting and changing a chart

A chart is **selected like a picture**: a click on it selects it, the
outline and handles are drawn round it, `HasSelectedImage` is true and its
size and wrapping are set as a picture's are. What a host's Chart panel asks
and changes:

| Call | |
|---|---|
| `GetSelectedChartFrame()` | the selected chart's frame index; -1 when no chart is selected (nothing, a picture, a text frame or a drawing) |
| `GetSelectedChart()` | its `RichChart`; null when none is selected |
| `SelectChart(frameIndex)` | selects the chart of that frame where a run of the body stands for it |
| `SetSelectedChart(chart)` | gives it another kind, title, legend or data: one undo step; the chart engine draws it anew and it stays selected. False when nothing changes |
| `RemoveSelectedChart()` | takes it out of its line, one undo step - as Delete does |
| `InsertChart(chart, widthPt, heightPt, select)` | `select`: the new chart is selected (the caret otherwise stands after it) |
| `onChartActivated(frameIndex)` | a chart was double-clicked: it is selected, and a host opens its data (UltraOffice's *Chart data*). Without a handler a double-click only selects it; it never opens the chart's frame for words |

The editing core does the same by the frame's index: `GetFrameIndexAt(position)`
(the frame a placeholder stands for), `FindFrame(frameIndex, position)`,
`GetChart(frameIndex)` and `SetChart(frameIndex, chart)`, which draws the
frame's shapes again for the new chart (its name and the run's alt text
follow the title) and records the frame in its undo step, so Undo and Redo
give the chart back as it was.

```cpp
// A chart of three categories, selected for a Chart panel.
RichChart chart;
chart.kind = RichChart::Kind::Column;
chart.title = "Sales";
chart.categories = {"North", "South", "West"};
RichChartSeries sales;
sales.name = "2026";
sales.values = {4.0, 7.0, 5.0};
chart.series.push_back(sales);
editor->InsertChart(chart, /*widthPt*/ 360, /*heightPt*/ 216, /*select*/ true);

// The panel's type list and legend toggle: each one undo step.
if (const RichChart* selected = editor->GetSelectedChart()) {
    RichChart changed = *selected;
    changed.kind = RichChart::Kind::Bar;
    changed.legend = true;
    editor->SetSelectedChart(changed);
}
if (editor->GetSelectedChartFrame() >= 0) editor->RemoveSelectedChart();

// A double-click on a chart: its figures to edit (the chart is selected).
editor->onChartActivated = [&](int frameIndex) {
    (void)frameIndex;
    if (const RichChart* selected = editor->GetSelectedChart()) {
        RichChart figures = *selected;
        figures.series[0].values[0] = 6.0;
        editor->SetSelectedChart(figures);
    }
};
```

### Structure

```cpp
editor->InsertHorizontalRule();
editor->InsertPageBreak();
editor->InsertImageFromFile("/path/diagram.png", "Architecture diagram");
editor->InsertImageFromMemory("chart.png", "image/png", bytes, "Q3 revenue");

// ...or INSIDE the line at the caret, rather than as a paragraph of its own:
editor->InsertInlineImageFromFile("/path/logo.png", "Logo");
editor->InsertInlineImageFromMemory("icon.png", "image/png", bytes, "warning");
```

The two `...FromFile` calls read the file through `LoadOfficePicture`
(`UltraCanvasOfficeClipboard.h`): PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, EMF
and WMF are stored as they are; any other picture this build reads (HEIC,
AVIF, TGA, QOI, a camera's raw ...), a drawing (DXF, CorelDRAW ...), a PDF's
first page or a 3D model is stored as PNG, or as JPEG where the PNG would be
large, no larger than 4096 pixels on its longer side; a file that is no picture
is refused (`false`), whatever its name says. A large model takes seconds: an
*Insert picture* reads it with `LoadOfficePictureInBackground` and passes the
bytes to `InsertImageFromMemory`. Saved as `.docx`, an SVG picture gets a PNG copy
beside it, which Word before 2016 and other programs draw
([UltraCanvasDrawingML](UltraCanvasDrawingML.md#an-svg-picture)).

**A picture can sit in the text.** A run with `mediaIndex >= 0` *is* a picture -
a logo mid-sentence, an icon in a heading - and its `text` is a single U+FFFC
OBJECT REPLACEMENT CHARACTER. That placeholder gives the picture one character's
worth of the block's text, so the caret steps over it, a selection covers it and
Backspace deletes it, with no position needing to know it is not a letter. The
layout reserves a box for it (`TextAttributeFactory::CreateShape`), so the line
grows to hold it and the text after it flows along.

Readers decide inline-versus-block by what else the paragraph holds: a picture
alone on a line is a standalone `RichBlockType::Image`, a picture among words is
a run. Both formats anchor the two the same way in their markup, so the markup
alone cannot tell them apart.

Images are copied into the document's media store, so the document stays
self-contained and saves to `.odt`/`.docx` with the picture inside it.

## Document dialogs

`UltraCanvasRichTextEditDialogs.h` has the dialogs a word processor puts over
this element, each a form (`UltraCanvasFormLayout`) of the framework's
elements in an `UltraCanvasModalDialog`, modal over the element's window:

| Dialog | Show | Values | What OK does |
|---|---|---|---|
| Page setup | `ShowPageSetupDialog` | `RichPageSetupDialogValues` (paper from `RichPaperSizes()`, orientation, size, margins, header and footer distance) | `SetPageSetup` |
| Paragraph | `ShowParagraphDialog` | `RichParagraphFormat` | `SetParagraphFormat` |
| Styles | `ShowStylesDialog` | `RichStylesDialogValues` (apply, change, new from the selection) | `ApplyParagraphStyle` / `ApplyCharacterStyle`, `UpdateStyle`, `NewStyleFromCaret` |
| Table properties | `ShowTablePropertiesDialog` | `RichTableProperties` | `SetTableProperties` |
| Picture | `ShowPictureDialog` | `RichPictureDialogValues` (alt text, wrapping, position, size - a picture of its own size read at that size, `GetImageDisplaySize`) | `SetSelectedImageAltText`, `SetSelectedImageSize`, `SetSelectedImageWrap` |
| Table of contents | `ShowContentsDialog` | `RichContentsDialogValues` (levels, rebuild the existing) | `InsertTableOfContents` / `UpdateTableOfContents` |
| Caption | `ShowCaptionDialog` | `RichCaptionDialogValues` (label, text) | `InsertCaption` |
| Cross-reference | `ShowCrossReferenceDialog` | `RichCrossReferenceDialogValues` (a target from `RichCrossReferenceTargets`, text or page) | `InsertCrossReference` |
| Footnote | `ShowNoteDialog` | `RichNoteDialogValues` (footnote or endnote, its text) | `InsertNote(kind, text)` |
| Comment | `ShowCommentDialog(edit, index)` | `RichCommentDialogValues` (text, resolved) | `AddComment` / `SetCommentText`, `SetCommentResolved` |
| Comments | `ShowCommentsDialog` | `RichCommentsDialogValues` (go to, resolve or reopen, delete; Edit opens the comment's own) | `GoToComment`, `SetCommentResolved`, `RemoveComment` |

Each comes in three parts, so what it does is tested without a window
(`Tests/RichTextDialogsTest.cpp`): `Read...DialogValues(edit)` is what the
form opens with, `Apply...DialogValues(edit, values)` is what OK does - true
when it changed the document, one undo step where the editor keeps one - and
`Show...Dialog(edit, onClosed)` is the window, which reads, lets the values be
changed and on OK applies them; Cancel changes nothing. `onClosed(applied)`
runs either way. A dialog holds the element weakly: a tab closed while its
dialog is open is not kept alive, and the dialog then does nothing. Lengths
are shown in centimetres and spacing in points; the document keeps points.

```cpp
#include "UltraCanvasRichTextEditDialogs.h"

ShowParagraphDialog(*editor, [](bool applied) { (void)applied; /* bring a toolbar into step */ });

RichPageSetupDialogValues page = ReadPageSetupDialogValues(*editor);
page.paper = 4;                    // RichPaperSizes()[4]: Letter
page.landscape = true;
ApplyPageSetupDialogValues(*editor, page);       // what the dialog's OK does
```

## Navigator

`UltraCanvasDocumentNavigator` ([doc](UltraCanvasDocumentNavigator.md)) is
the side panel a word processor puts beside this element: the headings as a
tree by level (the caret's heading selected, following it), the tables,
pictures, charts, comments, bookmarks, notes and tracked changes, a search
box that filters them and lists the finds, and buttons that promote, demote
and move a heading's section. It reads the model through
`BuildRichDocumentOutline` (`UltraCanvasRichDocumentOutline.h`, UI-free) and
uses what this element offers any such panel:

| Call | What it does |
|---|---|
| `AddDocumentObserver(fn)` / `RemoveDocumentObserver(id)` | Any number of listeners besides the host's `onDocumentChanged` / `onSelectionChanged`: `fn(true)` after every edit (undo and a new document included), `fn(false)` after the caret or the selection moved |
| `GoToPosition(pos)`, `GoToRange(range)` | The caret at a body position, or a body range selected, scrolled into view (a header or note being edited is finished first) |
| `MoveHeadingSection(heading, beforeBlock)` | A heading with its text and subheadings moved before another block (`GetBlockCount()` = to the end), one undo step |
| `MoveHeadingSectionUp(heading)` / `MoveHeadingSectionDown(heading)` | ...past the sibling heading of its level before or after it |
| `ChangeHeadingSectionLevel(heading, delta)` | The heading and every heading in its section one level up (-1) or down (+1); a heading in its level's style takes the new level's style |

The section rules are the editing core's, so they are tested without a
display: `UCRichDocumentEditor::HeadingSectionEnd` (a heading's section ends
at the next heading of its level or above) and `SiblingHeading`.

```cpp
#include "UltraCanvasDocumentNavigator.h"

auto navigator = std::make_shared<UltraCanvasDocumentNavigator>("navigator", 0, 0, 260, 600);
navigator->SetEdit(editor);                       // follows its document from now on
const int id = editor->AddDocumentObserver([](bool documentChanged) { (void)documentChanged; /* a word count */ });
editor->ChangeHeadingSectionLevel(0, +1);         // the first heading's chapter one level down
editor->Undo();                                   // ...and back, in one step
editor->RemoveDocumentObserver(id);
```

UltraOffice's document tab opens them from its Home, Insert, Layout and
Review tabs, and UltraTexter's word-processing tab from its context menu.

## Following the theme

`RichTextEditStyle::FromTheme` puts the framework theme's roles
(`UltraCanvasTheme.md`) over a base style's typography and metrics: the
well for the text; in page view the paper is the lighter of the well and the
panel (white in the light theme) and the desk a shade darker than the panel,
so the page stands out on it (the element roles `rich-text.page` and
`rich-text.desk` where a theme wants other colours); ink and the caret in ink, the soft accent for the
selection, the accent for links, muted ink for quotes and list markers,
the panel with hairlines for code, control-border rules and table grids,
hairline guides. The comment, tracked-change and font-notice colours keep
their own meaning, and the document's fonts (`baseFont`, `codeFontFamily`)
are the document's: they stay. Under the theme policy a new edit follows
the theme by itself (`ApplyTheme`); a `SetStyle` by hand stops that,
`SetFollowTheme(true)` after it keeps both.

```cpp
auto edit = std::make_shared<UltraCanvasRichTextEdit>("edit", 600, 400);
RichTextEditStyle serif = edit->GetStyle();
serif.baseFont.fontFamily = "Georgia";
edit->SetStyle(RichTextEditStyle::FromTheme(UltraCanvasTheme::Current(), serif));   // the roles over the document's font
edit->SetFollowTheme(true);
```

### A document's colours on a dark page

A document states its colours for white paper: black text, a pale grey table
header, a white box. On a dark theme the page is dark and the view's ink
light, so those colours are fitted to the page
(`RichTextEditStyle::adaptDocumentColors`, on by default): a colour's
lightness is turned over and set between the page's and the ink's, its hue
kept. Black text reads in the ink, a white fill is the page, a pale grey cell
a dark grey one with its text still readable on it, a dark red a lighter red.
This covers text colour and highlight, paragraph and cell fills, borders,
frames, drawn shapes and a chart's axes and words. Pictures are never
changed, and printing and PDF export are on white paper in the document's own
colours. The document itself is not touched: saved again, it has the colours
it came with.

```cpp
RichTextEditStyle style = edit->GetStyle();
style.adaptDocumentColors = false;      // always the document's own colours
edit->SetStyle(style);

// The same rule for an application's own drawing (UltraCanvasTheme.h):
Color shown = AdaptDocumentColorToPage(Color(0, 0, 0), style.pageColor, style.textColor);
```

## Keyboard

| Key | Action |
|---|---|
| Arrows | Character and visual-line motion (`+Ctrl`: word, `+Shift`: extend) |
| Home / End | Start / end of the paragraph (`+Ctrl`: document) |
| Page Up / Down | Scroll a screen and move the caret with it |
| Enter | New paragraph (a list continues the list; an empty list item leaves it; inside a code block, a new line) |
| Shift+Enter | Line break inside the paragraph |
| Tab / Shift+Tab | Indent / outdent, inside a list only |
| Backspace / Delete | Delete, joining paragraphs across a boundary |
| Ctrl+A / C / X / V | Select all, copy, cut, paste |
| Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z | Undo / redo |
| Ctrl+B / I / U | Bold, italic, underline |
| F7 | The suggestions of the misspelled word at or before the caret (see [Spell checking](#spell-checking)) |
| Context-menu key, Shift+F10 | The context menu at the caret, its first entry highlighted |
| Ctrl+click on a link | `onLinkClicked` (a plain click just places the caret, so links stay editable) |

## Autoformat as you type

On by default, as in a word processor:

| Typed | Becomes |
|---|---|
| `"` `'` | “ ” ‘ ’ (opening after a space or bracket, closing - the apostrophe - after a letter) |
| `a--b`, `a -- b` | `a—b` (em dash), `a – b` (en dash) |
| `...` | … |
| `(c)` `(r)` `(tm)` `->` `<-` `=>` | © ® ™ → ← ⇒ |
| `1. ` `3) ` `a) ` opening a paragraph | a numbered list (starting at that number / letter) |
| `- ` `* ` `+ ` | a bullet list |
| `[ ] ` `[x] ` | a check list item |
| `# ` … `###### ` | a heading of that level |
| `> ` | a quote |
| `---` `***` `___` then Enter | a horizontal rule |

Each correction is its own undo step, so Ctrl+Z right after it takes back only
the correction and leaves what was typed. Code (inline or a code block) and
formulas are never corrected, and pasted text is never corrected.

```cpp
editor->SetAutoFormatEnabled(false);            // everything off
RichAutoFormatOptions options = editor->GetAutoFormatOptions();
options.smartQuotes = false;                    // or just one of them
editor->SetAutoFormatOptions(options);
```

The editing core has the same switches (off by default there, because a
programmatic `InsertText` must insert exactly what it is given); typing goes
through `UCRichDocumentEditor::TypeText` / `TypeEnter`.

## Input methods

An input method's composition (Japanese, Chinese, Korean, dead-key
sequences) is shown in the text at the caret, underlined, as it is composed,
and the caret moves inside it; the document only changes when the input
method commits the text, which arrives as typing (one undo step, autoformat
and all). Composing over a selection replaces it. The framework delivers the
composition as `UCEventType::TextComposition` (`event.text`,
`event.compositionCursor`) to an element whose `DrawsTextComposition()` is
true: on X11 through an on-the-spot input context used while such an element
has focus (other widgets keep the input method's own window), on Windows
through the IMM composition string, on macOS through the window's
`NSTextInputClient` marked text (keys go through the input method only while
such an element has focus), and in the browser (WebAssembly) through a
transparent `<textarea>` that takes the keyboard while such an element has
focus and whose `compositionupdate` / `compositionend` events are forwarded.
`GetCompositionText()` reads it.

## Right-to-left text

Text is shaped and ordered by the Unicode bidirectional rules, so Arabic,
Hebrew and mixed lines display correctly; a paragraph whose first letter is
right-to-left starts at the right. `SetRightToLeft(true)` marks the selected
paragraphs right-to-left (`RichDocBlock::rightToLeft`), so they run right to
left whatever their first letter: that is their base direction, so a line of
mixed text is ordered as a right-to-left paragraph orders it (a Latin word
first is at the right end) and a justified paragraph's last line ends on the
right. Left and right alignment mean what they say on the page; a right-to-left list item has its number or bullet on the right.
A right-to-left paragraph's indents are the mirror image of a left-to-right
one's: its left indent (`leftIndentPt`, Word's and Writer's "before text") is
on the right, its right indent on the left, a first-line indent moves the
first line in from the right and a hanging first line reaches out to the
right. Its tab stops are measured from the column's right edge. In a paragraph with right-to-left letters Left and Right move the
caret the way the arrow points; Home/End and word steps stay logical. DOCX
`w:bidi`, ODT `style:writing-mode` and HTML `dir="rtl"` carry the direction.

## Fonts for other scripts

The element bundles no fonts: a run is drawn in its `fontFamily` (or the
system UI font), and a character that font lacks is taken from whichever
installed font has it (fontconfig on Linux and Windows, CoreText on macOS).
Windows and macOS always include Chinese, Arabic and Myanmar fonts; a Linux
system may not (minimal installs often lack CJK and Myanmar), and then the
text falls back to a poor bitmap font or shows boxes. An application that must
show a script everywhere ships the font and calls
`UltraCanvasApplication::GetInstance()->RegisterFontFile(path)` before the
text is laid out, and names that family on the runs. The demo's
*WYSIWYG — Chinese, Arabic & Myanmar* page does this with Noto Sans Myanmar
(`media/textsamples/fonts`, SIL OFL 1.1). Keep such fonts out of
`media/fonts`, which every application loads at start-up.

### Missing fonts

The element tells the reader which fonts the document needs and the
computer lacks. While anything is missing, a notice along the element's top
names it, and each font in it is a link to the page it is downloaded from.
The notice reports two kinds of font:

- **Scripts no font covers.** These characters are drawn as boxes of hex
  digits. Each script is named with a free Noto font that covers it, linked
  to its page on Google Fonts. For example, "Chinese text needs Noto Sans
  SC".
- **Families the document names that are not installed.** Pango draws this
  text in a substitute. Each family is linked to a search for it on Google
  Fonts.

The notice's x hides it until the report changes. The text, the scrollbars
and the comment pane start below the notice.

```cpp
auto edit = std::make_shared<UltraCanvasRichTextEdit>("doc", 0, 0, 800, 600);
edit->onFontReportChanged = [](const UltraCanvasRichTextEdit::FontReport& report) {
    for (const MissingScriptFont& script : report.missingScripts) {
        // script.script "Arabic", script.suggestedFont "Noto Sans Arabic",
        // script.downloadUrl, script.characters
    }
    for (const std::string& family : report.missingFamilies) {
        // FontDownloadUrl(family) is where the notice links it
    }
};
edit->onFontLinkClicked = [](const std::string& url) {
    return false;   // false: the element opens the page in the browser
};
edit->SetShowFontNotice(true);   // the default; false keeps the report only
```

| | |
|---|---|
| `const FontReport& GetFontReport()` | The fonts missing now: `missingFamilies` and `missingScripts`. It is worked out on the spot if the document changed. |
| `void SetShowFontNotice(bool)` / `IsShowingFontNotice()` | Turns the notice on or off. On by default. |
| `bool IsFontNoticeVisible()` | Whether the notice is on screen now. |
| `void DismissFontNotice()` | Hides the notice, as its x does, until the report changes. |
| `onFontReportChanged` | Called when the report changes, including when it becomes empty. |
| `onFontLinkClicked` | A link in the notice was clicked. Return true to handle it yourself; otherwise the element opens the page in the browser. The URLs are the element's own, never the document's. |
| `style.fontNoticeColor` / `fontNoticeBorderColor` / `fontNoticeTextColor` | The notice's colours. |

The report covers the body, the headers and footers, the notes and the table
cells. Pictures and formulas don't count. A code block's font is the
element's own style, not the document's, so it is never reported as
missing.

The report is worked out again:

- when a document is set;
- a second after an edit, so typing doesn't lay the whole document out on
  every key;
- when the fonts change. Registering a font file and Windows' system fonts
  arriving after a cold start both run
  `UltraCanvasWindowBase::RefreshAfterFontChange()`, which reaches the
  element through `InvalidateLayout()`.

The checks behind it are in `UltraCanvasFontCoverage.h`, for use outside the
editor; see [UltraCanvasFontFile](UltraCanvasFontFile.md#is-there-a-font-for-this-text).

## Accessibility

The element describes itself to assistive technology through
[`UltraCanvasAccessibility`](UltraCanvasAccessibility.md): role `Document`,
the document's title as its name, and `GetAccessibleTextInterface()` - the
paragraphs one per line (a table's cells tab-separated), caret and selection,
character boxes, words, lines and sentences, and per-run formatting including
headings, lists, links, tracked changes and comments. Edits, caret moves,
selection changes and focus are announced to listeners, and the platform
bridges hand all of it to screen readers: AT-SPI on Linux (Orca), UI
Automation on Windows (Narrator, NVDA, JAWS) and NSAccessibility on macOS
(VoiceOver) - see
[UltraCanvasAccessibility](UltraCanvasAccessibility.md#platform-bridges).

## Drag and drop

Press inside the selection and drag: the text moves to where the drop caret
shows, and stays selected; hold Ctrl at the drop to copy it instead. One undo
step takes the move back. A press inside the selection that does not move is
an ordinary click. Picture files dropped from another application are
inserted where they are dropped, as pictures in the line - every type
`IsOfficePictureFile` names, read as `InsertInlineImageFromFile` reads them;
`onFilesDropped` lets a host take other files (or all of them). A drop that
holds no picture is not handled (the event returns `false` and the caret
stays where it was), so it reaches the element's parents and the window's
event filters: UltraOffice opens a dropped document in a tab that way.
`enableDragAndDrop = false` turns dragging the selection off. The editing core's `MoveRange(range, target, copy)` does the
move.

## Find and replace

```cpp
RichFindOptions options;
options.caseSensitive = false;
options.wholeWord = true;
editor->SetFindOptions(options);

editor->FindNext("Berlin");        // selects the match and scrolls to it
editor->FindPrevious("Berlin");
editor->ReplaceCurrent("Berlin", "Munich");   // only if the selection IS a match
int replaced = editor->ReplaceAll("Berlin", "Munich");
int total = editor->CountMatches("Berlin");   // for a "3 of 12" readout
```

Two things worth knowing:

- **`ReplaceAll` is one undo step**, not one per match, so Ctrl+Z takes the
  whole replace back.
- **Replaced text keeps the formatting of the text it replaced.** Replacing a
  word inside a bold heading leaves it bold — the format is sampled from inside
  the match before it is deleted, because deleting it would otherwise leave the
  caret in the preceding run and the insert would adopt *that* formatting.

Search lives in `UCRichDocumentEditor` (`Find`, `FindAll`, `ReplaceAll`), so it
is testable without a display. Matches never span a block boundary, which is
what makes each one independently replaceable. Case folding is ASCII, the same
as `UltraCanvasTextArea`'s search: `report` finds `Report`, but `strasse` does
not find `STRASSE`.

## Spell checking

```cpp
editor->SetSpellCheckEnabled(true);
editor->RunSpellCheck();                     // after changing dictionary
```

Checking runs on the shared `UltraCanvasSpellChecker` worker thread, over the
document as one string with blocks joined by `\n` — one job per document rather
than one per block, so a long document does not flood the queue. Results are
drained while rendering and their byte offsets map back onto
`{blockIndex, byteOffset}`; squiggles are drawn only for blocks the viewport has
laid out.

Right-click offers the suggestions. A host that has its own context menu takes
the click first and puts them inside it:

```cpp
editor->onContextMenu = [this](const UCEvent& event) {
    return ShowMyOwnMenu(event);   // true = consumed, no built-in popup
};
```

This is the same contract `UltraCanvasTextArea` offers, and UltraTexter uses it
so a right-click in a `.docx` tab gives one menu rather than two.

The spelling entries of such a menu, and a toolbar button for it, are ready made;
UltraOffice's documents are built from them:

```cpp
std::vector<MenuItemData> items = editor->BuildSpellSuggestionItems(at);   // element-local; empty off a misspelled word
items.push_back(MenuItemData::Submenu("Spelling", [editor = editor]() { return editor->BuildSpellingMenuItems(); }));

editor->RequestSpellCheck(true);                // as a person's click: says so when there is no dictionary
editor->onSpellCheckChange = [](bool on) {
    // `on` for the settings, and what else the menu may have switched:
    const UltraCanvasSpellChecker& service = UltraCanvasSpellChecker::Instance();
    const bool detects = service.GetLanguageDetectionOptions().enabled;
    const bool corrects = service.GetAutoCorrectOptions().enabled;
};
```

Another dictionary, a word added or ignored anywhere: the document is checked
again by itself.

**By keyboard.** F7 opens that menu - the host's as well - at the misspelled word
the caret is in or behind, else at the last one before the caret, else at the
first one after it, with the first suggestion highlighted: arrow keys, Enter,
Escape. F7 again goes to the one before. `OpenSpellSuggestions()` does the same
and returns false when no word is marked; the key is
`UltraCanvasSpellChecker::SetSuggestionShortcut`.

**Correcting as you type.** With the service's switch on (off by default), a
misspelled word is replaced once it has been typed when there is no doubt what
was meant ([which ones](UltraCanvasSpellChecker.md#correcting-words-as-they-are-typed)):

```cpp
UltraCanvasSpellChecker::Instance().SetAutoCorrectEnabled(true);
editor->SetAutoCorrectEnabled(false);        // but not in this editor
```

The user's own [replacement list](UltraCanvasSpellChecker.md#the-replacement-list)
(`mfg`: *Mit freundlichen Grüßen*) works under the same switch.
The word keeps its formatting; code, formulas, fields and table cells are left
as typed. Each correction is an undo step of its own, and a word whose
correction was undone is not corrected again. The editing core's call is
`CorrectWord(range, replacement, automatic)`, which keeps the caret, the
selection and the format chosen for the next letter; undoing an automatic one
runs `onAutoCorrectionUndone`.

Text deleted while changes are tracked is not checked. The words of table cells
are not checked either.

## Undo

Undo is command-based, not snapshot-based: a step records the blocks an edit
replaced and what it replaced them with, so its cost is the edit rather than the
document (and the media store is never copied). Consecutive keystrokes coalesce,
so a typed word undoes in one go; moving the caret ends the run.

```cpp
if (editor->CanUndo()) editor->Undo();
editor->GetEditor().BreakUndoCoalescing();   // force a new step
```

Undo goes back 200 steps by default; `GetEditor().SetMaxUndoSteps(n)` changes
that (0 = unlimited).

## Clipboard

Copy puts the selection on the system clipboard twice: as HTML (formatting,
lists, tables, pictures inlined as `data:` URIs) and as plain text, so a word
processor, browser or mail client pastes it formatted and a terminal pastes
the text. The element also keeps the styled blocks in a process-local buffer:
a paste whose clipboard text still matches what was copied uses them, so
copy/paste **inside the application loses nothing** (between two documents the
pictures come along; notes, comments and bookmarks stay behind).

Pictures paste as pictures in the line at the caret
(`GetClipboardPictures`, `UltraCanvasOfficeClipboard.h`): picture files
copied in a file manager - the files, not their paths - and an image with no
text beside it (a screenshot, a picture copied in a browser or a drawing
program). Text with a picture of it beside it (a spreadsheet's cells, a
browser's selection) pastes as the text.

A paste from another application uses its HTML when it offers some
(`UCRichDocument::FromHTML`, which reads it through the HTMLReader's
`ImportHTMLToRichDocument` - the page's style sheets and inline CSS through
the same cascade a mail is shown with: paragraphs, headings, lists, quotes as
a quote level, `<pre>` as a code block, tables, rules, links, right-to-left
paragraphs, inlined pictures (a picture the clipboard only links to becomes
its alt text) and character formatting; Word's list paragraphs as list items,
its typed-out labels and conditional comments dropped, a no-break space pasted
as a space), and its
plain text otherwise. The transport is `SetClipboardHtml` / `GetClipboardHtml`
(`UltraCanvasClipboard.h`): `text/html` on X11 (UTF-16 from Firefox is
converted), `HTML Format` on Windows; other platforms fall back to plain text.

## Style

```cpp
RichTextEditStyle style = editor->GetStyle();
style.baseFont.fontFamily = "Georgia";
style.baseFont.fontSize = 13.0;
style.headingSizeMultipliers = {2.0f, 1.6f, 1.35f, 1.2f, 1.1f, 1.0f};
style.selectionColor = Color(180, 212, 253);
style.listIndent = 28.0f;
editor->SetStyle(style);
```

A run with no `fontFamily` or `fontSizePt` of its own inherits `baseFont` —
that is what "inherit" means in `UCRichDocument`, and it is why a document
authored elsewhere adopts the host application's typography until the user
overrides it.

## Paragraph layout from documents

A block read from `.odt`, `.docx` or `.doc` carries its paragraph geometry
(see `RichDocBlock` in `UltraCanvasRichDocument.h`), and the element lays it
out:

- **Indents:** `leftIndentPt` / `rightIndentPt` narrow the text column;
  `firstLineIndentPt` moves the first line, and when negative gives a hanging
  indent. List items keep `style.listIndent` instead.
- **Spacing:** when either neighbour states spacing, the gap between two blocks
  is `spaceAfterPt + spaceBeforePt`. Otherwise it is `style.blockSpacing`, so a
  document built from Markdown looks as before.
- **Line spacing:** `lineSpacing` (1.5 = one and a half lines).
- **Tab stops:** `tabStops` (left, centre, right, decimal) measured from the
  text column's edge where the lines start (the right edge in a right-to-left
  paragraph), then every `UCRichDocument::defaultTabStopPt` (or
  `style.defaultTabStop` when the document states none).

- **List labels:** an ordered item draws `RichDocListLabel()` - its
  `numberFormat` (1, 01, a, A, i, I) inside its `numberTemplate` (`"%1.%2)"`
  gives "1.2)") - and an unordered one its `bulletText`, else
  `style.bulletCharacters`. A level's text starts after its widest label, so
  "(iii)" and "(iv)" line up. Enter keeps the label format; indenting or
  outdenting an item takes the format of that level in the same list.
- **Highlight, line heights, paragraph frames:** a run's `highlightColor` is
  drawn behind its text. `lineHeightPt` sets each line's height, exactly or
  as a minimum (`lineHeightAtLeast`). A paragraph's frame and fill are drawn
  3 pt outside its text, and that room is added to the space around it;
  consecutive paragraphs with the same frame form one box.
- **Table size and cells:** a document table takes its own width
  (`tableWidthPt`, or `tableWidthPercent` of the column, never more than the
  column) and place (`tableAlign`, `tableIndentPt`). A cell's text sits inside
  its `padding*Pt` (default 4 px at the sides, 2 px above) and at the cell's
  top, middle or bottom (`verticalAlign`); drawing, caret and clicks all use
  the same text origin.
- **Table frames:** a table read from a document
  (`RichDocBlock::tableBordersFromDocument`) is drawn with its cells' own
  borders (`RichTableCell::borderTop` … `borderRight`, width and colour) and
  `backgroundColor`, and its rows abut so the lines are continuous. A side with
  no border draws nothing when read-only, and a faint `style.tableGuideColor`
  guide when editable. Tables from Markdown or built in the editor keep the
  `style.tableBorderColor` grid, its rows abutting too. Rows and columns
  inserted into a framed table copy their neighbour's lines and fill; the
  frame stays round the table.
- **Border line styles:** each `RichBorder` has a `style` - `Solid`,
  `Dotted`, `Dashed` or `Double` - read from and written to ODT and DOCX
  (read from DOC). A double border is drawn as two thin lines together as
  wide as the border.

Lengths are points and are drawn at 96/72 pixels per point - the scale run
font sizes get from Pango at the 96 DPI every context is pinned to - so
indents, tab stops, spacing and table widths stay in proportion to the text. Enter gives the
new paragraph the geometry of the one it was split from.

## Read-only rendering

```cpp
editor->SetReadOnly(true);       // no caret, no keys; still selectable and scrollable
```

This is the shortest path to a faithful `.odt`/`.docx` preview pane.

## Page view

```cpp
RichTextEditStyle style = editor->GetStyle();
style.padding = 0.0f;            // the pages bring their own margins
editor->SetStyle(style);
editor->SetPageView(true);       // like Writer's print layout
int pages = editor->GetPageCount();

RichPageSetup page = editor->GetEffectivePageSetup();   // A4 with 2 cm margins when the document states none
page.widthPt = 792.0f;           // US Letter, landscape
page.heightPt = 612.0f;
page.marginLeftPt = page.marginRightPt = 72.0f;
editor->SetPageSetup(page);      // one undo step; laid out again at once
```

`SetPageSetup` gives the document its page (`UCRichDocument::page`). The page
is part of the undo step (`UCRichDocumentEditor::SetPageSetup`), so an undo
puts the old size and margins back and the document is laid out on them again.

Page view draws the document's pages (`UCRichDocument::page`: size,
margins, header and footer distances - A4 with 2 cm margins when the
document states none) on a desk (`style.deskColor`), centred, `style.pageGap`
apart. The text column is the page's, between its side margins, so a table
sized for the page's column fills it. Blocks go onto pages in order, and a
page break starts a new one. A paragraph that does not fit in what is left of
a page continues on the next, broken between lines with widow and orphan
control (at least two lines stay together at the foot of one page and the
top of the next; a paragraph of three lines or fewer moves whole). A section may have a header and footer of its own
(`RichSectionSetup::furniture`, an index into
`UCRichDocument::sectionFurniture`; -1 = the document's) and its own room
above and below the text (`marginTopPt`, `marginBottomPt`, `headerTopPt`,
`footerBottomPt`; < 0 = the document's page): each page is framed by the
section it begins in, the section's first page with its first-page header
where it has one, and a double-click on a header edits the one that page
shows. ODF master pages and Word sections with their own header references
read into this and write back out. A row
is as tall as its text, or as the document says (`RichTableRow::heightPt`: at
least that, or exactly that with `heightExact` - Word's `w:trHeight`, ODF's
`style:min-row-height` / `style:row-height`, a .doc's `sprmTDyaRowHeight`), so
a letter laid out in a table keeps its address block where it was put. A
cell's lines are its paragraphs, empty ones included, and the room between two
of them (the one's space after and the other's before) is an empty line of
exactly that height (`RichTextRun::emptyLineHeightPt`); above the first and
below the last it is part of the cell's padding. Lines are a font's own
height apart, its line gap included - the last line of a paragraph or a cell
as tall as the others, so a one-line paragraph in Palatino at single spacing
is 1.2 em and at Word's 1.15 is 1.38 em, as in Word and Writer, and an empty
paragraph is a line of its paragraph mark's font - and letters are pair-kerned - unless the
document says otherwise (`UCRichDocument::fontLineGap`, `letterKerning`:
Word's files are unkerned, older Writer files have no line gap). A cell's
lines can have a set height (`RichTableCell::lineHeightPt`, exactly or - with
`lineHeightAtLeast` - at least that) or be a multiple of each font's own line
(`RichTableCell::lineSpacing`, Word's 1.15); a picture in such a line keeps
its own height. A paragraph of the cell set tighter or wider than the others
- a heading at 70% - says so on its runs (`RichTextRun::lineSpacing`), which
go before the cell's. A set height holds for a line without words too,
whatever its font: "exactly 14 pt" makes an empty 1 pt paragraph 14 pt high. An empty first or last line of a cell is a line of its own
font (Word's 2 pt paragraphs that set a signature's parts a hair apart), and a
picture lower than a line of its run's font stands in such a line. A table can
start left of its column (a negative `tableIndentPt`, Word's `w:tblInd`), and
a column whose width the document states is kept however narrow. A picture is
stretched to the size its document gives it - a picture alone in its
paragraph too (an Image block, which a .docx picture on a line of its own and
an ODT frame become), which also keeps its paragraph's indent, out into the
margin in page view where that is negative.

**Columns that give way to their content.** With `RichDocBlock::tableAutoFit`
(Word's "autofit" table layout, its default; `w:tblLayout w:type="fixed"`
turns it off) a column narrower than the longest word or the widest picture in
it is widened to hold it. The room comes from the columns that have some to
spare, each by its share, and then from the room beside the table; a table
without it keeps its stated widths, and a word too long for its column is
broken. A table's width in points is kept where it is a little wider than its
column (it reaches into the margin, as in Word). Spaces a line ends with take
no room, and - where `UCRichDocument::breakAfterSlash` is false, as for Word's
documents - a line is not broken after a slash inside a word ("she/her/hers"
stays whole).

```cpp
RichDocBlock table;
table.type = RichBlockType::Table;    // ...its rows and cells
table.tableColumnWidths = {60.0f, 400.0f};
table.tableWidthPt = 460.0f;
table.tableAutoFit = true;       // a long word in the first column widens it
```

A table
continues between rows - never through a cell spanning rows - and its
leading header rows (`RichTableRow::header`: Word's *repeat as header row*,
ODF's `table:table-header-rows`, a Markdown table's first row) are repeated at
the top of each page it continues on. A heading is kept with the start of the
paragraph after it. A block taller than a whole page is still broken, between
any two lines. The space between two blocks is dropped at the top of a page.
Caret, clicks, selection, spell marks and pictures all follow a block's pieces
across the page gap.

Each page carries its header and footer (`UCRichDocument::FurnitureForPage`:
`firstPageFurniture` on page one when `firstPageDiffers`, `pageFurniture`
otherwise), with page number and page count fields
(`RichTextRun::field`) filled in for that page. The body starts below the
top margin, or below the header when the header is taller than the margin
leaves room for; the footer likewise. Between them lies Writer's 0.25 cm, or
the document's own room (`RichPageSetup::furnitureSpacingPt`): none in a
.docx, where Word starts the text right below the header.

A heading is set in the size and font its document's style gives it
(`paragraphFontSizePt`, `paragraphFontFamily`), the document's first paragraph
keeps its space above, a hanging first line starts left of the column where
the paragraph's indent is smaller than the hang, and a paragraph whose picture
or frame would reach past the foot of the page goes to the next page with it.

**Column breaks.** `RichDocBlock::columnBreakBefore` starts the block in its
section's next column, at the height the columns began at - or on the next
page, from the last column or in a section of one column. It is Word's
`w:br w:type="column"` and ODF's `fo:break-before="column"`, read and written
by both formats.

```cpp
RichDocBlock heading;
heading.runs = {title};
heading.columnBreakBefore = true;       // top of the next column
document->blocks.push_back(heading);
```

**Sections and columns.** `InsertSectionBreak(newPage)` starts a new section
at the caret (`RichDocBlock::sectionStart`, its setup in
`RichDocBlock::section`; the first section's is `UCRichDocument::firstSection`)
and `SetSectionColumns(n, gapPt)` sets the caret's section in columns. In page
view a section's text fills its first column to the foot of the page, then the
next column from the section's top, then the next page; a continuous section
starts below the longest column of the one before, a new-page one on a new
page. A paragraph moves whole to the next column (columns are not balanced, and
a paragraph taller than a column is not broken across columns); outside page
view the text is one column. DOCX section breaks (`w:sectPr` in a paragraph,
`w:cols`, `w:type`) and ODT sections (`text:section` with `style:columns`) are
read and written.

**Editing a header or footer.** Double-click a page's header or footer - or
its top or bottom margin, to make one - or call `EditHeader(page)` /
`EditFooter(page)`. The body is then shown pale behind it, a dashed rule marks
the header's edge, and everything (typing, formatting, pictures, tables, page
fields, undo) acts on the header or footer; a header growing a line pushes the
body down as it is typed. Escape, a click in the body or
`FinishHeaderFooterEditing()` goes back. A document whose first page differs
edits the first page's own header on page 0. The changes go into
`UCRichDocument::pageFurniture` / `firstPageFurniture` as they are made, so
`GetDocument()` (which is the document, not the header, during editing) can be
saved at any moment; undo within the header works while it is edited, and the
edit as a whole is not an undo step of the body. `onHeaderFooterEditingChanged`
tells a host when to retarget its toolbar. Outside page view, the one header
and footer above and below the body are edited the same way.

**Footnotes and endnotes.** `InsertFootnote()` / `InsertEndnote()` put a
reference at the caret and open the new note for typing (it is edited the way
a header is: body pale behind it, Escape or a click in the body goes back);
double-clicking a note, or its reference, opens it again, and `EditNote(i)`
does the same from code. The marks number themselves in document order -
footnotes 1, 2, 3, endnotes i, ii, iii - and renumber when a reference is
added, moved or deleted. In page view a footnote sits at the foot of the page
its reference is on, under a short rule, and the page's text makes room for
it (the reference's line never ends up below its own note); endnotes follow
the body, onto further pages as they need. Outside page view both follow the
body. PDF export prints them. In the model a note is `UCRichDocument::notes`
(`RichNote`: kind and blocks) and its reference a run with `noteIndex`; DOCX
(`footnotes.xml` / `endnotes.xml`), ODT (`text:note`) and Markdown (`[^1]`
references with `[^1]: ...` definitions) read and write them, and HTML and
plain text put them after the body.

Page fields work in the body too: `InsertPageNumberField()` and
`InsertPageCountField()` put one at the caret, and in page view each shows
the page its paragraph landed on (the value is kept in the run's text, so a
save or plain-text copy carries it; DOCX and ODT save it as a real field).
Updating them is not an edit - no undo step, and the document stays
unmodified.

An editable page view marks the corners of each page's text area
(`style.pageMarginGuideColor`) and shows page breaks as dashed rules; a
read-only one shows neither.

Outside page view the text fills the element, and a document's first-page
header and footer are drawn above and below the body.

## PDF and printing

```cpp
std::string error;
editor->ExportToPdf("/home/me/report.pdf", error);    // or ExportToPdf(bytes, error)
```

The document goes out as page view lays it out - whether or not the element is
in page view - with headers, footers, page numbers, floating pictures and
formulas, as vectors with real (selectable, searchable) text, and without
anything that belongs to editing: no selection, caret, margin corners, dashed
page breaks or borderless-cell guides. The element needs no window for it.
`UltraCanvasPdfSurface` (the PDF writer behind it) draws any element into a
PDF, and `PrintDocumentWithDialog(name, pdfBytes, "application/pdf", window)`
prints one - which is what UltraTexter's Print does for a word-processing tab,
and File > Export as PDF writes.

A PDF reaches CUPS, and an IPP printer that reads PDF, as it is. The Windows
GDI renderer, GutenPrint and an IPP printer without PDF cannot lay one out, so
send the same pages along for them to draw:

```cpp
#include "UltraCanvasRichTextPrint.h"

PrintDocumentWithDialog(name, pdfBytes, "application/pdf", window,
                        CreateRichDocumentPrintPages(*editor));
```

A print and an export are on white paper, whatever colour the screen's theme
gives the page; under a dark theme, whose inks are light, they take the light
style's inks.

`CreateRichDocumentPrintPages` copies the document into an element of its own
(the one on screen keeps its view) and returns an `IPrintPageSource`: the pages
`ExportToPdf` writes, drawn straight into a printer page that has a render
context (GutenPrint, IPP's PWG raster), or drawn off screen at up to 300 dpi
and placed as an image on a Windows printer DC. A page the size of the sheet
prints 1:1, lined up with the sheet's edges; a larger one is scaled down to
fit, a smaller one centred.

To draw the pages into a context of your own, `BeginPrintLayout(ctx)` lays
the document out in the output state and returns the page count,
`RenderPrintPage(ctx, index)` draws one page with its top-left corner at the
context's origin (96 units to the inch), and `EndPrintLayout()` puts the view
back. `ExportToPdf` is built on the same three.

## Zoom and scrolling sideways

```cpp
editor->SetZoom(1.5f);            // 150%; 0.25 to 5, Ctrl+wheel too
editor->onZoomChanged = [](float zoom) { /* update a zoom box */ };
editor->SetZoomRange(1.0f / 64.0f, 64.0f);   // follow a canvas's zoom instead
editor->SetZoomFit(UltraCanvasRichTextEdit::ZoomFit::WholePage);   // or PageWidth
editor->ZoomToWidthShare(0.6f);   // the page is 60 % of the view's width, centred
float share = editor->GetZoomWidthShare();   // 0.6
```

`SetZoomFit` makes the zoom follow the element's size in page view, like a
word processor's "Page width" (the page and the desk either side fill the
width) and "Whole page" (all of the page is in view). It is worked out again
whenever the element is resized; `SetZoom`, Ctrl+wheel and `ZoomFit::Off`
end it, and printing and PDF export stay at 100 %. Outside page view there is
no page to fit and the zoom stays as it is.

`ZoomToWidthShare(share)` is the third fit, `ZoomFit::WidthShare`: the page
itself - not the desk beside it - is `share` of the view's width (0.1 to 1;
0.6 until another is chosen), centred on the desk, so a page on a wide
screen keeps a comfortable reading width instead of filling it. Like the
other two it keeps fitting as the element is resized, and
`SetZoomFit(ZoomFit::WidthShare)` returns to it with the share last chosen
(`GetZoomWidthShare`). The view's width is the element's less its padding,
the vertical scrollbar (always kept, so the fit does not jump as the
scrollbar comes and goes) and the comment pane while it shows.

Everything is drawn scaled: text, pictures, pages. Outside page view the text
rewraps to the zoomed width; in page view the page is simply larger, and when
it (with the desk either side) is wider than the element a horizontal
scrollbar appears - drag it, Shift+wheel, or let the caret take the view
along. `GetHorizontalScrollOffset` / `SetHorizontalScrollOffset` read and set
it. UltraTexter's zoom box sets a word-processing tab's zoom.

The text is laid out in document space and the zoom only scales the drawing,
so the same words at another zoom wrap and sit exactly as they do at 100 %.
That is what lets the element edit text lying on a zoomable canvas: a bitmap
editor's text layer is drawn by this element at 1:1, and edited on the
canvas by it at the canvas's zoom, with every glyph where the layer's pixels
will be ([text layers](UltraCanvasPaintSurface.md#text-layers)).
`SetZoomRange` widens the 0.25-5 range to whatever the canvas allows.

## What is not implemented yet

Honest limits of this first version — none of them silently misbehave:

- **Screen readers on Windows and macOS are untested.** The UI Automation
  and NSAccessibility bridges compile but have not yet been run against
  Narrator, NVDA, JAWS or VoiceOver; the AT-SPI bridge is tested end to end.
- **The input method's candidate window** is placed by the input method, not
  next to the caret, on X11 and Windows. On macOS and in the browser it opens
  at the caret (where the composition starts).
- **A text frame's text cannot be edited**, and a frame cannot be moved or
  resized; clicks go to the text underneath. Frames in table cells and in
  other frames do not float (see *Floating pictures*).

## Related

- `Apps/DemoApp/UltraCanvasWYSIWYGExamples.cpp` — the demo application's
  **WYSIWYG Editor** page (Document support): three toolbars built from real
  elements, a sample document carrying formatting Markdown cannot spell, and
  open/save through `UCWordDocumentIO`
- [`WYSIWYGElementInvestigation.md`](WYSIWYGElementInvestigation.md) — why this
  element exists, what was measured, and the phased plan it follows
- [`ODT-DOCX-Support-Proposal.md`](ODT-DOCX-Support-Proposal.md) — the format
  layer that produces and consumes `UCRichDocument`
- [`UltraCanvasTextAreaExamples.md`](UltraCanvasTextAreaExamples.md) — the plain
  text and Markdown surface
- [`UltraCanvasUIElements.md`](UltraCanvasUIElements.md) — the element catalogue
