# UltraCanvasTextArea Documentation

## Contents

- [Overview](#overview)
- [Class Hierarchy](#class-hierarchy)
- [Key Features](#key-features)
- [Constructor](#constructor)
  - [Parameters](#parameters)
- [Core Properties](#core-properties)
  - [TextAreaStyle Structure](#textareastyle-structure)
  - [TokenStyle Structure](#tokenstyle-structure)
- [Public Methods](#public-methods)
  - [Text Manipulation](#text-manipulation)
  - [Cursor Movement](#cursor-movement)
  - [Selection Management](#selection-management)
  - [Clipboard Operations](#clipboard-operations)
  - [Undo and Redo](#undo-and-redo)
  - [Syntax Highlighting](#syntax-highlighting)
  - [Property Setters](#property-setters)
  - [Styling](#styling)
  - [Theme Application](#theme-application)
  - [Scrolling](#scrolling)
  - [Auto-Completion](#auto-completion)
- [Callbacks](#callbacks)
- [Event Handling](#event-handling)
  - [Keyboard Events](#keyboard-events)
  - [Mouse Events](#mouse-events)
  - [Input Method Composition](#input-method-composition)
- [Usage Example](#usage-example)
- [Advanced Features](#advanced-features)
  - [Custom Syntax Highlighting](#custom-syntax-highlighting)
  - [Styled Ranges of a Line](#styled-ranges-of-a-line)
  - [CSS Highlighting](#css-highlighting)
  - [Constructs Spanning Lines](#constructs-spanning-lines)
  - [Single Selection](#single-selection)
  - [Performance Optimization](#performance-optimization)
- [Integration with Other Components](#integration-with-other-components)
- [Error and Warning Markers](#error-and-warning-markers)
- [Spell Checking](#spell-checking)
  - [Options](#options)
  - [Correcting as you type](#correcting-as-you-type)
  - [Suggestions by keyboard](#suggestions-by-keyboard)
  - [Supplying your own context menu](#supplying-your-own-context-menu)
  - [Reading and applying results](#reading-and-applying-results)
  - [API](#api)
- [Character Range Geometry](#character-range-geometry)
- [Links in Markdown mode](#links-in-markdown-mode)
- [The caret's line in Markdown mode](#the-carets-line-in-markdown-mode)
- [List, quote and heading buttons](#list-quote-and-heading-buttons)
- [Bold, italic, code and link buttons](#bold-italic-code-and-link-buttons)
- [Task lists](#task-lists)
- [Math in Markdown mode](#math-in-markdown-mode)
- [Accessibility](#accessibility)
- [Notes and Best Practices](#notes-and-best-practices)
- [Related Components](#related-components)
- [Platform-Specific Notes](#platform-specific-notes)
- [Version History](#version-history)

## Overview
The **UltraCanvasTextArea** is an advanced multi-line text editing control within the UltraCanvas framework, designed for sophisticated text manipulation with features including syntax highlighting, line numbers, selection management, and extensive customization options.

**Header:** `UltraCanvasTextArea.h`  
**Implementation:** `UltraCanvasTextArea.cpp`  
**Version:** 3.27.0 - misspelled words corrected as they are typed; the suggestions by keyboard  
**Last Modified:** 2026-12-23  
**Author:** UltraCanvas Framework  

<!-- doc-check: void SendChatText(); void SaveNote(const std::string& text); std::vector<std::pair<size_t, size_t>> FindNoSpellRanges(const std::string& text); bool RangesOverlap(const std::vector<std::pair<size_t, size_t>>& ranges, size_t startByte, size_t byteLength); std::vector<std::string> lines; std::vector<size_t> matchOffsets; std::string term; -->

## Class Hierarchy
```
UltraCanvasUIElement
    └── UltraCanvasTextArea
```

## Key Features
- Multi-line text editing with full Unicode support
- Syntax highlighting for multiple programming languages
- Line numbers display with customizable styling
- Text selection with keyboard and mouse
- Clipboard operations (copy, cut, paste)
- Horizontal and vertical scrolling
- Current line highlighting
- Word wrap support
- Read-only mode
- Customizable themes (Light/Dark)
- Undo/Redo functionality
- Tab size configuration
- Cursor animation and customization

## Constructor
```cpp
UltraCanvasTextArea(const std::string& name, float x, float y, float width, float height);
UltraCanvasTextArea(const std::string& name, float width, float height);   // position -1, -1
explicit UltraCanvasTextArea(const std::string& name);                     // size -1, -1 (layout decides);
```

### Parameters
- `name`: Unique identifier name for the text area
- `x`: X-coordinate position
- `y`: Y-coordinate position
- `width`: Width of the text area
- `height`: Height of the text area

## Core Properties

### TextAreaStyle Structure
The `TextAreaStyle` structure encapsulates all visual properties:

```cpp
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

    // Placeholder hint shown when the document is empty
    Color placeholderColor = Color(150, 150, 150, 255);

    // Marks drawn over spaces, tabs and line ends (SetShowHiddenCharacters)
    Color hiddenCharacterColor = Color(150, 150, 150, 200);
    
    // Line numbers
    bool showLineNumbers;
    Color lineNumbersColor;
    Color lineNumbersBackgroundColor;
    
    // Current line highlighting
    Color currentLineColor;
    
    // Syntax highlighting
    bool highlightSyntax;
    
    // Scrollbars
    Color scrollbarTrackColor;
    Color scrollbarColor;
    int   scrollbarWidth = 15;          // track thickness in px
    float scrollbarCornerRadius = 0.0f; // 0 = square; 6 with width 12 matches ScrollbarStyle::Modern()
    int   scrollbarThumbInset = 2;      // gap between track edge and thumb (0 = thumb fills the track)
    
    // Token styles for syntax highlighting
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
```

### TokenStyle Structure
```cpp
struct TokenStyle {
    Color color = Color(0, 0, 0);
    bool bold = false;
    bool italic = false;
    bool underline = false;

    TokenStyle() = default;
    TokenStyle(const Color &c, bool b = false, bool i = false, bool u = false);
};
```

## Public Methods

### Text Manipulation

#### SetText
```cpp
void SetText(const std::string& text, bool runNotifications = true);
```
Sets the entire content of the text area. Pass `runNotifications = false` to
skip the change callbacks.

#### GetText
```cpp
std::string GetText() const;
```
Returns the complete text content.

#### InsertText
```cpp
void InsertText(const std::string& text);
```
Inserts text at the current cursor position.

#### InsertCodepoint
```cpp
void InsertCodepoint(char32_t codepoint);
```
Inserts a single Unicode character at cursor position.

#### InsertNewLine
```cpp
void InsertNewLine();
```
Inserts a line break at cursor position.

#### InsertTab
```cpp
void InsertTab();
```
Inserts a tab character or spaces based on tab settings.

#### DeleteCharacterBackward
```cpp
void DeleteCharacterBackward();
```
Deletes character before cursor (backspace behavior).

#### DeleteCharacterForward
```cpp
void DeleteCharacterForward();
```
Deletes character after cursor (delete key behavior).

#### DeleteSelection
```cpp
void DeleteSelection();
```
Removes currently selected text.

#### Clear
```cpp
void Clear();
```
Removes all text content.

### Cursor Movement

#### MoveCursorLeft
```cpp
void MoveCursorLeft(bool selecting = false);
```
Moves cursor one character left, optionally selecting text.

#### MoveCursorRight
```cpp
void MoveCursorRight(bool selecting = false);
```
Moves cursor one character right, optionally selecting text.

#### MoveCursorUp
```cpp
void MoveCursorUp(bool selecting = false);
```
Moves cursor one line up, maintaining column position.

#### MoveCursorDown
```cpp
void MoveCursorDown(bool selecting = false);
```
Moves cursor one line down, maintaining column position.

#### MoveCursorToLineStart
```cpp
void MoveCursorToLineStart(bool selecting = false);
```
Moves cursor to beginning of current line.

#### MoveCursorToLineEnd
```cpp
void MoveCursorToLineEnd(bool selecting = false);
```
Moves cursor to end of current line.

#### MoveCursorToStart
```cpp
void MoveCursorToStart(bool selecting = false);
```
Moves cursor to beginning of document.

#### MoveCursorToEnd
```cpp
void MoveCursorToEnd(bool selecting = false);
```
Moves cursor to end of document.

#### SetCursorPosition
```cpp
void SetCursorPosition(const LineColumnIndex& pos, bool selecting = false);
```
Sets the cursor to a line and column (`pos.lineIndex`, `pos.columnIndex`, both
0-based; the column counts codepoints). With `selecting` set, the selection is
extended to `pos` from its anchor, as Shift+arrow does: the anchor is the start
of the current selection, or the cursor's previous place when nothing is
selected. Without it the selection is left unchanged; call `ClearSelection()`
to drop it.

```cpp
textArea->SetCursorPosition({0, 2});           // caret after "he" in "hello"
textArea->SetCursorPosition({0, 5}, true);     // selects "llo"
```

#### GetCursorPosition
```cpp
LineColumnIndex GetCursorPosition() const;
```
Returns the current cursor position as a line / column pair.

### Selection Management

#### SelectAll
```cpp
void SelectAll();
```
Selects entire text content.

#### SelectLine
```cpp
void SelectLine(int lineIndex);
```
Selects specified line by index.

#### SelectWord
```cpp
void SelectWord();
```
Selects word at cursor position.

#### SetSelection
```cpp
void SetSelection(int startGrapheme, int endGrapheme);
void SetSelection(const LineColumnIndex& start, const LineColumnIndex& end);
```
Sets the selection range by grapheme indices, or by line / column positions.

#### ClearSelection
```cpp
void ClearSelection();
```
Removes current selection.

#### HasSelection
```cpp
bool HasSelection() const;
```
Returns true if text is selected.

#### GetSelectedText
```cpp
std::string GetSelectedText() const;
```
Returns currently selected text.

### Clipboard Operations

#### CopySelection
```cpp
void CopySelection();
```
Copies selected text to clipboard.

#### CutSelection
```cpp
void CutSelection();
```
Cuts selected text to clipboard.

#### PasteClipboard
```cpp
void PasteClipboard();
```
Pastes clipboard content at cursor position.

#### The edit menu
```cpp
bool ShowEditContextMenu(const UCEvent& event);
void SetEditContextMenu(bool enabled);
bool GetEditContextMenu() const;
```
A right-click on an editable area, or a finger resting on it, opens a menu with
**Cut**, **Copy**, **Paste** and **Select All** - on iOS Apple's own. It opens
only when neither `onContextMenu` nor the spell checker took the click, so a
host with a menu of its own keeps it. Each entry reaches the area as the key it
stands for, so `onBeforeKeyDown` sees the menu's Paste as it sees Ctrl+V.
`SetEditContextMenu(false)` turns it off. A read-only area has the Copy / Select
All menu instead (`SetReadOnlyContextMenu`).

### Undo and Redo

```cpp
void Undo();
void Redo();
void Undo(int steps);    // several at once; the text is set once
void Redo(int steps);
bool CanUndo() const;
bool CanRedo() const;
std::vector<TextEditStep> GetUndoSteps(size_t maxSteps = 0) const;   // the most recent first
std::vector<TextEditStep> GetRedoSteps(size_t maxSteps = 0) const;   // the next first
```

One action is one step: typing over a selection, Enter or Tab over one, a
Replace (one match or all of them), a spelling correction
(`ReplaceTextRange`), Cut and Paste each undo with a single Undo. Typing joins
into a step per word: a word typed after a space starts a new step, and a new
line goes with the word before it. A run of Backspace or Delete is one step.
Moving the caret, or an Undo, ends the run.

Text a program adds with `AppendText` is no step at all, and it drops the
undo / redo history there was: an earlier step would take the appended text
away with it.

Each step says what it did, for a history list beside an Undo button:

| `TextEditStep` field | Meaning |
|---|---|
| `kind` | `TextEditKind::Typing`, `Delete`, `Paste`, `Cut`, `Replace`, `ReplaceAll`, `Indent`, `Outdent`, or `Edit` for anything else |
| `text` | What was typed, deleted, pasted, cut or replaced; at most 60 characters, cut with an ellipsis |
| `replacement` | For `Replace` / `ReplaceAll`: what took its place |

<!-- doc-check: std::shared_ptr<UltraCanvasTextArea> editor; std::vector<std::string> labels; -->
```cpp
for (const TextEditStep& step : editor->GetUndoSteps(20)) {
    switch (step.kind) {
        case TextEditKind::Typing: labels.push_back("Typing \"" + step.text + "\""); break;
        case TextEditKind::Delete: labels.push_back("Delete \"" + step.text + "\""); break;
        default:                   labels.push_back("Edit"); break;
    }
}
editor->Undo(3);   // the three most recent steps, as choosing the third entry would
```

Hex mode keeps its own steps: `Undo` / `Redo` work there, `GetUndoSteps` and
`GetRedoSteps` are empty.

### Syntax Highlighting

#### SetHighlightSyntax
```cpp
void SetHighlightSyntax(bool on);
```
Enables or disables syntax highlighting.

#### SetProgrammingLanguage
```cpp
void SetProgrammingLanguage(const std::string& language);
```
Sets language for syntax highlighting (e.g., "cpp", "python", "javascript").

#### SetProgrammingLanguageByExtension
```cpp
bool SetProgrammingLanguageByExtension(const std::string& extension);
```
Auto-detects language from file extension (e.g., ".cpp", ".py", ".js").
Returns whether a language was found.

#### SetProgrammingLanguageForFile
```cpp
bool SetProgrammingLanguageForFile(const std::string& filename, const std::string& text);
```
Picks the language for a file being opened: a full-filename match first
(`pom.xml`), then the extension. An extension two languages share - `.cls`
(VBA class module or LaTeX class) and `.m` (MATLAB or Objective-C) - is
settled by the file's first lines through
`SyntaxTokenizer::LanguageFromContent(extension, text)`. Text in a language
the highlighter has no rules for (a LaTeX `.cls`, an Objective-C `.m`) is left
as plain text instead of being coloured as the other language. Returns
whether a language was set.

#### Picking a language for text with no file name
Text that arrives without a file name - a paste into a new document, a
clipboard entry, a stream - can be given its language from its content with
`DetectLanguageFromContent` (`UltraCanvasLanguageDetect.h`, a free function
with no dependency beyond the standard library). It returns a language name
`SetProgrammingLanguage` takes, `"Markdown"` for Markdown, or `""` when the
text does not clearly say (prose, a word or two) - leave such text plain.

<!-- doc-check: std::string pasted; -->
```cpp
#include "UltraCanvasLanguageDetect.h"

const std::string lang = DetectLanguageFromContent(pasted);
if (lang == "Markdown") {
    textArea->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
} else if (!lang.empty()) {
    textArea->SetHighlightSyntax(true);
    textArea->SetProgrammingLanguage(lang);
}
```

It decides in this order: a `#!` line names its interpreter; a text that is
wholly one document is that document (`<?php`, `<?xml` and its SVG / RSS /
KML / POM roots, HTML, a complete JSON value, JSONC with comments, GeoJSON);
otherwise each line votes for the languages it can only be, and the winner
must score at least 4 and lead every language outside its family by 2 (C++
and C, TypeScript and JavaScript are families: there any lead decides, and a
tie goes to C++ / JavaScript). Lines inside a Markdown ``` fence vote for
Markdown, not for the code they show. Only the first 64 KB is read.
UltraTexter calls it when text is pasted into a new, empty tab whose language
nobody chose; `UltraCanvasMediaViewer` for a `.txt` / `.text` file; the
clipboard history to file a copy as `Code` (UltraClipboard then colours it in
*Edit* and offers its extension in *Save as*).

### Property Setters

#### SetReadOnly
```cpp
void SetReadOnly(bool readOnly);
```
Enables or disables read-only mode.

#### SetDisplayOnly
```cpp
void SetDisplayOnly(bool displayOnlyMode);
bool IsDisplayOnly() const;
```
Turns the area into a pure viewer. Display-only implies read-only and, on top of
that, takes the area out of the keyboard focus chain: `AcceptsFocus()` returns
false, no caret is drawn and no key event ever reaches it — so a hosting widget
keeps the arrow keys for its own navigation (this is how `UltraCanvasMediaViewer`
shows text files while Left/Right still browse the folder). Mouse wheel and
scrollbar scrolling plus mouse selection keep working; a host that wants
keyboard scrolling calls `ScrollUp()` / `ScrollDown()` itself.

```cpp
auto viewer = std::make_shared<UltraCanvasTextArea>("LogView", 0, 0, 600, 400);
viewer->SetDisplayOnly(true);          // read-only AND not focusable
viewer->SetText(logContents);
```

A display-only area never gets the copy keys, so a right-click on it - and on
any read-only area - opens a small menu of its own: **Copy** (Ctrl+C, dimmed
without a selection) and **Select All** (Ctrl+A). It opens only when neither
`onContextMenu` nor the spell checker took the click, so a host with a menu of
its own keeps it. A host that drives a display-only area's keys (as
`UltraCanvasMediaViewer` does) calls `CopySelection()` / `SelectAll()` itself.

```cpp
viewer->SetReadOnlyContextMenu(false); // right-click does nothing, as before
bool on = viewer->GetReadOnlyContextMenu();
```

#### SetWordWrap
```cpp
void SetWordWrap(bool wrap);
```
Enables or disables word wrapping.

#### SetHighlightCurrentLine
```cpp
void SetHighlightCurrentLine(bool highlight);
```
Enables or disables current line highlighting.

#### SetShowLineNumbers
```cpp
void SetShowLineNumbers(bool show);
```
Shows or hides line numbers.

#### SetShowHiddenCharacters
```cpp
void SetShowHiddenCharacters(bool show);
bool GetShowHiddenCharacters() const;
```
Shows the characters that print nothing as faint marks in
`style.hiddenCharacterColor`, the way a code editor's *Show Whitespace* does:

| Character | Mark |
|---|---|
| space, ideographic space (U+3000) | a dot in the middle of the space |
| tab | an arrow across the tab's width |
| no-break space (U+00A0, U+202F) | a small ring |
| zero-width space and joiners (U+200B-U+200D), word joiner (U+2060), byte order mark (U+FEFF), soft hyphen (U+00AD) | a short vertical tick |
| end of a line | a pilcrow (¶) after the last character |

The marks are drawn over the laid-out text, so they follow word wrap,
horizontal scrolling and right-to-left runs; the text, the caret and the
selection are unchanged. In Markdown mode they are drawn on the lines that
show their own text (paragraphs, lists, quotes, code blocks), not on tables,
rules, formulas or pictures. Off by default; `ApplyLightTheme`,
`ApplyDarkTheme` and `ApplyTheme` set the colour.

Resting the pointer on a mark shows a tooltip (through
`UltraCanvasTooltipManager`) with the character's Unicode name, its code
(`U+00A0`), its decimal value and its UTF-8 bytes. Over a pilcrow it names the
document's line ending (`LF`, `CRLF` or `CR`, see `GetLineEnding()`) and its
codes. A zero-width character is found within a few pixels of its tick.

```cpp
auto editor = std::make_shared<UltraCanvasTextArea>("Editor", 0, 0, 800, 600);
editor->SetShowHiddenCharacters(true);
editor->GetStyle().hiddenCharacterColor = Color(200, 120, 120, 180);
```

#### SetTabSize
```cpp
void SetTabSize(int size);
```
Sets number of spaces for tab character.

### Styling

#### SetStyle
```cpp
void SetStyle(const TextAreaStyle& newStyle);
```
Applies complete style configuration.

#### SetFont
```cpp
void SetFont(const std::string& family, float size);
```
Sets font family and size.

#### SetFontFamily
```cpp
void SetFontFamily(const std::string& family);
```
Sets font family name.

#### SetFontSize
```cpp
void SetFontSize(float size);
```
Sets font size in points.

#### Color Settings
```cpp
void SetTextColor(const Color& color);
void SetBackgroundColor(const Color& color);   // inherited from UltraCanvasUIElement
void SetSelectionColor(const Color& color);
void SetCursorColor(const Color& color);
```

### Theme Application

#### ApplyDarkTheme
```cpp
void ApplyDarkTheme();
```
Applies dark color scheme with syntax highlighting. Every token colour is
set, punctuation, assembly and registers included, so each one shows on the
dark ground.

#### ApplyTheme
```cpp
void ApplyTheme(const UltraCanvasTheme& theme);
```
The light or dark preset by the theme's `dark` flag (the token colours),
then the theme's roles for the surfaces and ink: the well behind the text,
ink, the hover fill on the current line, the accent behind a selection,
faint ink for the line numbers over the panel; plain text and punctuation
in the ink. A text area asked to follow
the theme (`SetFollowTheme(true)`) does this on every theme change; see
`Docs/UltraCanvas/UltraCanvasTheme.md`.

#### ApplyLightTheme
```cpp
void ApplyLightTheme();
```
Applies light color scheme with syntax highlighting. It sets every token
colour the dark preset sets, so calling it after `ApplyDarkTheme` leaves no
light grey behind.

### Scrolling

#### ScrollTo
```cpp
void ScrollTo(int line);
```
Scrolls to specific line number.

#### ScrollUp/ScrollDown
```cpp
void ScrollUp(int lines = 1);
void ScrollDown(int lines = 1);
```
Scrolls vertically by specified number of lines.

#### ScrollLeft/ScrollRight
```cpp
void ScrollLeft(int chars = 1);
void ScrollRight(int chars = 1);
```
Scrolls horizontally by specified number of characters.

#### EnsureCursorVisible
```cpp
void EnsureCursorVisible();
```
Automatically scrolls to make cursor visible.

### Auto-Completion

```cpp
void ShowAutoComplete(const std::vector<std::string>& suggestions);
void HideAutoComplete();
void AcceptAutoComplete();
bool IsAutoCompleteOpen() const;
std::string GetAutoCompletePrefix() const;
```

`ShowAutoComplete` opens a list of suggestions just under the caret (above
it near the window's bottom), the first one highlighted; an empty list hides
it. While it is open, Up, Down, Page Up and Page Down move in it; Enter or Tab
puts the highlighted suggestion in place of the word before the caret
(`GetAutoCompletePrefix()`: letters, digits, `_`, `$` and any character beyond
ASCII) and closes it, as a click on a suggestion does; Escape closes it. Every
other key edits as usual and leaves the list alone, so the host narrows it
from `onTextChanged`:

```cpp
auto editor = std::make_shared<UltraCanvasTextArea>("code");
const std::vector<std::string> names = { "customers", "customer_id", "orders" };
editor->SetOnTextChanged([editor, names](const std::string&) {
    const std::string typed = editor->GetAutoCompletePrefix();
    std::vector<std::string> matches;
    for (const std::string& name : names)
        if (typed.size() >= 2 && name.rfind(typed, 0) == 0) matches.push_back(name);
    editor->ShowAutoComplete(matches);        // none: the list closes
});
```

UltraDBAdmin's SQL tab builds its suggestions from the connection's tables and
columns (`Apps/UltraDBAdmin/engine/DbAdminCompletion`).

## Callbacks

The text area supports various event callbacks:

```cpp
// Text change notification
using TextChangedCallback = std::function<void(const std::string&)>;
void SetOnTextChanged(TextChangedCallback callback);

// Cursor position change
using CursorPositionChangedCallback = std::function<void(const LineColumnIndex& pos)>;
void SetOnCursorPositionChanged(CursorPositionChangedCallback callback);

// Selection change
using SelectionChangedCallback = std::function<void()>;
void SetOnSelectionChanged(SelectionChangedCallback callback);

// Right-click, before the built-in spell suggestion popup. Return true when
// the application opened a menu of its own. See Spell Checking below.
std::function<bool(const UCEvent&)> onContextMenu;

// Called with the exact text about to be spell checked, so content-dependent
// options can be rebuilt. See Spell Checking below.
std::function<void(SpellCheckOptions&, const std::string&)> onPrepareSpellCheck;

// Every KeyDown, before the area handles it (any editing mode, read-only too).
// Return true to consume the key; false lets the area edit as usual.
std::function<bool(const UCEvent&)> onBeforeKeyDown;

// The keyboard focus arriving and leaving, the same two the text input has;
// fired after the area's own handling, so onFocusLost reads the final text.
std::function<void()> onFocusGained;
std::function<void()> onFocusLost;
```

A field that keeps its text when it is left, whether it is a line or a
paragraph:

```cpp
auto note = std::make_shared<UltraCanvasTextArea>("note", 0, 0, 400, 120);
note->onFocusLost = [raw = note.get()]() { SaveNote(raw->GetText()); };   // your own save
```

`onBeforeKeyDown` gives a key a meaning of its own without reimplementing the
editor. A chat box that sends on Enter and starts a new line on Shift+Enter:

```cpp
auto message = std::make_shared<UltraCanvasTextArea>("chat-message", 0, 0, 400, 72);
message->SetWordWrap(true);
message->onBeforeKeyDown = [](const UCEvent& e) {
    const bool enter = e.virtualKey == UCKeys::Return || e.virtualKey == UCKeys::NumPadEnter;
    if (!enter || e.shift) return false;   // Shift+Enter: the area inserts the line break
    SendChatText();                        // your own send function
    return true;                           // consumed: no line break
};
```

`IsPositionInsideSelection(const Point2Di&)` answers whether an element-local
point falls inside the current selection — what a context menu needs to decide
whether opening it should move the caret.

## Event Handling

The text area handles the following events:

### Keyboard Events
- **Text Input**: Character insertion; a key with Super (Command on a Mac), Ctrl or Alt held is a shortcut and types nothing
- **Arrow Keys**: Cursor navigation
- **Home/End**: Line navigation
- **Page Up/Down**: Page scrolling
- **Ctrl+A**: Select all
- **Ctrl+C**: Copy
- **Ctrl+V**: Paste
- **Ctrl+X**: Cut
- **Ctrl+Z**: Undo
- **Ctrl+Y**: Redo
- **Backspace/Delete**: Character deletion
- **Tab**: Tab insertion or indentation
- **F7**: the suggestions of the misspelled word at or before the caret (see [Spell Checking](#spell-checking))
- **Context-menu key, Shift+F10**: the context menu at the caret, its first entry highlighted

### Mouse Events
- **Click**: Position cursor
- **Double-click**: Select word
- **Triple-click**: Select line
- **Drag**: Text selection
- **Right-click, or a finger resting on the text**: the edit menu
- **Tap on the selection**: Drops it and puts the caret there, when the finger lifts
- **Wheel**: Vertical scrolling (3 lines per notch)

### Input Method Composition

While an input method (Japanese, Chinese, Korean, ...) is composing, the text
it has so far is laid out **in the caret's line, at the caret, underlined**,
with the caret inside it where the input method puts it; the view scrolls to
keep that caret visible, and a wrapped line grows as the composition does.
The area says so through `DrawsTextComposition()`, and the platform backend
then sends it `UCEventType::TextComposition` events instead of opening the
input method's own composition window (on a backend that does not report
compositions the window is used as before).

- The composition is **not** part of the text: `GetText()`, `onTextChanged`,
  syntax state and the undo stack never see it. `GetCompositionText()` returns
  it (`""` when nothing is being composed).
- The committed result arrives as ordinary typing (`KeyDown` with `text`),
  which ends the composition and is inserted like any typed text.
- An empty composition ends it without typing anything, and so does losing
  the focus, turning the area read-only or changing the editing mode.
- Starting to compose over a selection deletes the selection, as typing would
  (that deletion is a normal edit: one undo step, one `onTextChanged`).
- A composition never breaks the line: a line break in it is shown as a space.
- `DrawsTextComposition()` is `false` for a read-only or display-only area and
  in hex mode, where a key is a hex digit rather than text.

```cpp
auto notes = std::make_shared<UltraCanvasTextArea>("Notes", 0, 0, 400, 200);
bool inPlace = notes->DrawsTextComposition();          // true: editable
const std::string& composing = notes->GetCompositionText();
```

## Usage Example

```cpp
// Create text area
auto textArea = std::make_shared<UltraCanvasTextArea>(
    "codeEditor", 10, 10, 800, 600
);

// Configure for code editing
textArea->SetHighlightSyntax(true);
textArea->SetProgrammingLanguage("cpp");
textArea->SetShowLineNumbers(true);
textArea->SetTabSize(4);
textArea->ApplyDarkTheme();

// Set initial content
textArea->SetText("#include <iostream>\n\nint main() {\n    std::cerr << \"Hello World!\" << std::endl;\n    return 0;\n}");

// Add text change callback
textArea->SetOnTextChanged([](const std::string& text) {
    std::cerr << "Text changed, length: " << text.length() << std::endl;
});

// Add cursor position callback
textArea->SetOnCursorPositionChanged([](const LineColumnIndex& pos) {
    std::cerr << "Cursor at line " << pos.lineIndex << ", column " << pos.columnIndex << std::endl;
});

// Add to window
window->AddChild(textArea);
```

## Advanced Features

### Custom Syntax Highlighting
The text area uses a `SyntaxTokenizer` class for language-specific highlighting:

```cpp
// Custom token style
TokenStyle customKeywordStyle;
customKeywordStyle.color = Color(86, 156, 214, 255);
customKeywordStyle.bold = true;

// Apply to style
TextAreaStyle style = textArea->GetStyle();
style.tokenStyles.keywordStyle = customKeywordStyle;
textArea->SetStyle(style);
```

### Styled Ranges of a Line
A subclass can draw ranges of a plain line in a style of their own - what the
text means to it rather than to a language: the web addresses written in a
plain-text mail, say. It overrides the protected `GetLineSpans`, which is asked
for each line whenever that line is laid out, and answers byte ranges of the
line (without its line end) with a `TokenStyle`. The ranges are drawn over the
syntax colours, in PlainText mode and on the raw line being edited in Markdown
mode. When the answer changes for text that did not (a theme change alters the
colour), `InvalidateLineSpans()` lays every line out again.

```cpp
class LinkTextArea : public UltraCanvasTextArea {
public:
    using UltraCanvasTextArea::UltraCanvasTextArea;
    using UltraCanvasTextArea::InvalidateLineSpans;   // for a theme follower

protected:
    std::vector<TextAreaLineSpan> GetLineSpans(int /*lineIndex*/,
                                               const std::string& lineText) override {
        std::vector<TextAreaLineSpan> spans;
        for (std::size_t at = lineText.find("https://"); at != std::string::npos;
             at = lineText.find("https://", at + 1)) {
            std::size_t end = lineText.find(' ', at);
            if (end == std::string::npos) end = lineText.size();
            TextAreaLineSpan span;
            span.startByte = static_cast<int>(at);
            span.endByte = static_cast<int>(end);
            span.style = TokenStyle(Color(0, 102, 204), false, false, /*underline=*/true);
            spans.push_back(span);
        }
        return spans;
    }
};
```

UltraMail's plain-text message body draws its links this way.

### CSS Highlighting
CSS (`.css`, language name `"CSS"`) is not highlighted from keyword lists: a
word's colour depends on where it sits, so `color` is a property before a `:`
inside a block and a value after one. The token types it produces, and the
`tokenStyles` slot each one is drawn with:

| Where | Examples | Token type / style |
|---|---|---|
| Selector | `div`, `li`, `from` | `Keyword` |
| Selector | `.nav-link`, `[type=search]` attribute | `Identifier` |
| Selector | `#main` | `Constant` |
| Selector | `:hover`, `::before`, `:not` | `Builtin` |
| Selector | `,` `>` `+` `~` `*` | `Operator` |
| Block | `margin`, `-webkit-appearance`, `--bs-gutter-x` (property) | `Keyword` |
| Value | `none`, `flex`, `border-box` | `Constant` |
| Value | `var(`, `calc(`, `rgba(`, `url(` | `Function` |
| Value | `--bs-border-width` inside `var()` | `Identifier` |
| Value | `1.5rem`, `-.25rem`, `50%`, `#d3d4d5` | `Number` |
| Value | `"..."`, `url(unquoted)` | `String` |
| Anywhere | `@media`, `@font-face`, `!important` | `Preprocessor` |
| Anywhere | `/* ... */` | `Comment` |

Each line continues from where the line above left the rules — inside a
selector list, a declaration block or an at-rule prelude, and how many blocks
are open — so a multi-line stylesheet, and a minified one the text area splits
into 8000-character segments, is classified the same as if it were scanned in
one go. (Called without a state, `TokenizeLine(line)` still infers the start
of a line from its own braces and semicolons.)

### Constructs Spanning Lines
The text area highlights one line at a time, carrying a `SyntaxLineState`
from each line to the next: a block comment still open (`/* */`, `(* *)`,
`<!-- -->`, … — whichever the language defines), and, across the segments of a
line split for length, a string or line comment cut at the split. Each cached
line layout remembers the state it was built from, so an edit that opens or
closes a comment recolours every line below it on the next frame.

```cpp
SyntaxTokenizer tk;
tk.SetLanguage("C++");
SyntaxLineState state;                       // the first line starts empty
for (const std::string& line : lines) {
    auto tokens = tk.TokenizeLine(line, state);  // updates state
    state = state.AtLineBreak();             // strings / line comments end here
}
```

`SyntaxTokenizer::Tokenize(text)` does the same over a whole text: it splits it
at `\n` (or `\r\n`), carries the state from line to line, and puts one
`TokenType::Newline` token at each break - the tokens the text area colours.

A string ends at its line unless the language lets it run on. Eight switches
in `SyntaxTokenizationRules` say which strings do:

| Rule | Languages | Example |
|---|---|---|
| `multiLineStrings` (delimiter pairs) | Python, Dart (`"""`, `'''`); Kotlin, Swift, Java, Scala, Elixir (`"""`) | a docstring |
| `multiLineStringDelimiters` (quotes whose strings span lines) | JavaScript / TypeScript, Go (`` ` ``); Shell, Ruby, PHP, Perl (`"`, `'`); Rust (`"`) | a template literal |
| `stringLineContinuation` (a `\` ends the line) | C, C++, Python, JavaScript / TypeScript | `"abc\` then `def"` |
| `delimitedRawStrings` (`R"delim( … )delim"`, optional `u8` / `u` / `U` / `L`) | C++ | a raw string ends only at its own `)delim"` |
| `levelledLongBrackets` (`[[ … ]]`, `[==[ … ]==]`, and after `--` a comment) | Lua | `[==[` ends only at `]==]` |
| `hashRawStrings` (`r"…"`, `r#"…"#`, `br`, `cr`) | Rust | `r"C:\"` is complete; `r#"say "hi""#` holds quotes |
| `verbatimStrings` (`@"…"`, `$@"…"`, `@$"…"`) | C# | `@"C:\"` is complete; `""` inside is a quote; spans lines |
| `quotedRawStrings` (three or more quotes, optional `$` / `$$`) | C# | `"""…"""` ends only at the same run of quotes; no escapes |

A string the language does not let span lines - an unclosed `"` in Java -
still ends at the line, so a typo colours one line rather than the rest of the
file.

Letters written directly against a string's opening quote that belong to
it - `stringPrefixes`: Python's `r`, `b`, `u`, `f` and their pairs (`rb`,
`fr`, in any case), C and C++'s `L`, `u`, `U`, `u8` - are coloured with the
string. A prefix never changes where the string ends: in Python a backslash
keeps a quote from closing even a raw string, so `r"\""` is one string and
`r"C:\"` is unterminated, as Python reads them.

In C, C++, C# and GLSL a preprocessor directive - a line whose first
character is `#`, indented or not, and the lines after it while each ends in
`\` - is tokenized like code and then drawn in the preprocessor colour,
except its strings, characters and comments: `#include "config.h"` shows its
path as a string, a trailing `// note` as a comment, and a raw string or
`/* comment */` that a `#define` opens carries on to the lines below.

Block comments are matched before line comments, so a block opener that
starts with the line-comment marker - Lua's `--[[ … ]]` (at any level,
`--[==[ … ]==]`), MATLAB's `%{ … %}` - opens the block rather than being read
as a line comment.

In Markdown mode the lines of a fenced code block (```` ```cpp ````) carry the
state the same way, with the fence's language: a `/* comment */` over several
lines is coloured on all of them. The opening fence starts every block empty,
so a comment left open in one block ends at its closing fence. The raw line
under the cursor is read with the Markdown rules and starts empty too - it
never takes a code block's state.

An indented (four-space) code block has no language tag. Each block's
language is found once, on its first line, from - in order:

1. a clear guess from the block's own text (`DetectLanguageFromContent`);
2. the language the nearest code fence above it names, where the author said
   what the document's code is;
3. a guess on a lower bar (`LanguageDetectOptions{1, 1}`): the text is known to
   be code, so a short snippet such as `console.log(x);` need not pile up the
   points a paste of unknown text would.

A block none of them places - indented prose - stays plain. An application
that knows the language sets it for every indented block:

```cpp
textArea->SetIndentedCodeLanguage("C++");   // "" (the default): guess per block
```

A blank line between two indented code lines belongs to the block, as in
CommonMark, so a comment left open across it stays a comment.

The fence's info string names the language through
`SyntaxTokenizer::SetLanguageByTag`: its first word, matched against the
language names in any case (`python`, `C++`), then file extensions (`py`,
`cpp`, `js`), then common aliases (`golang`, `shell`, `csharp`); `{.rust}`
works too. A tag that names no known language, such as `foo` or `text`,
clears the language, and the block is shown plain.

### Single Selection
The text area has one cursor and one selection; there is no multi-cursor API.

### Performance Optimization
The text area includes several optimizations:
- **Lazy rendering**: Only visible lines are drawn
- **Text caching**: Tokenization results are cached
- **Dirty region tracking**: Only changed areas are redrawn
- **Virtual scrolling**: Large documents handled efficiently

## Integration with Other Components

The text area can be integrated with other UltraCanvas components:

```cpp
// The text area draws its own scrollbars, so it needs no scroll container.
// Editor beside a preview, with a draggable divider:
auto splitView = CreateHorizontalSplitPane("EditorSplit", 0, 0, 1000, 600);
auto editorPane  = splitView->AddPane(1.0);
auto previewPane = splitView->AddPane(1.0);

editorPane->layout.SetFlexColumn();
editorPane->AddChild(textArea);
textArea->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
previewPane->AddChild(previewPanel);
```

## Error and Warning Markers

What a compiler, a linter or a script says about a line (drawn since 3.28.0;
before, a marker was only kept):

```cpp
textArea->ClearMarkers();                                  // those of the last run
textArea->AddErrorMarker(11, "lgo is not defined. Did you mean log?");
textArea->AddWarningMarker(3, "total is never used");      // the first line is 0
```

The line's text gets a wavy line under it, and with line numbers on a bar
beside its number, in `TextAreaStyle::errorMarkerColor` or
`warningMarkerColor`. The message shows as a tooltip while the pointer is on
the line or its number; `GetMarkerMessageAt(x, y)` returns it for a point of the
element. Of several markers on one line an error is the one drawn, and all
their messages are told. An empty line gets a short mark where its text would
begin.

A marker stays at its line number whatever is typed, so clear them once the
text they speak of changes:

```cpp
textArea->SetOnTextChanged([textArea](const std::string&) { textArea->ClearMarkers(); });
```

## Spell Checking

Backed by the shared [UltraCanvasSpellChecker](UltraCanvasSpellChecker.md)
service. Checking runs on that service's worker thread; the element queues text
on every edit and drains the finished result while it draws, so typing is never
blocked by a dictionary lookup.

```cpp
UltraCanvasSpellChecker::Instance().Initialize();   // once, at startup
textArea->SetSpellCheckEnabled(true);
```

That is the whole integration. Misspellings get a red squiggle, and
right-clicking one opens a menu of suggestions plus **Add to Dictionary** and
**Ignore**. **F7** opens the same menu without the mouse, and with
`SetAutoCorrectEnabled(true)` on the service a word is corrected once it has
been typed (both below).

### Options

```cpp
SpellCheckOptions options;
options.skipUpperCaseWords = false;    // do check "HTTP"
options.fetchSuggestions   = true;     // pre-fill, instead of on right-click
textArea->SetSpellCheckOptions(options);
```

Markdown mode can keep code, links and math out of the check without the spell
module knowing any markdown. **The hook runs on the worker thread** — capture an
immutable snapshot rather than reading live element state:

```cpp
// An immutable snapshot, taken on the UI thread and shared with the worker
auto skip = std::make_shared<const std::vector<std::pair<size_t, size_t>>>(
        FindNoSpellRanges(textArea->GetText()));
options.shouldSkipRange = [skip](size_t startByte, size_t byteLength) {
    return RangesOverlap(*skip, startByte, byteLength);
};
```

`FindNoSpellRanges` and `RangesOverlap` stand for your own markdown scanner
(byte ranges of code, links and math) and an overlap test; UltraTexter's
scanner is in `Apps/Texter/UltraCanvasMarkdownSpellRanges.h`.

Those are byte ranges of the text being checked, so they go stale on the first
edit. `onPrepareSpellCheck` is called with the exact text about to be checked,
on the UI thread, and hands over a copy of the options used for that one check —
which is where a content-dependent hook belongs:

```cpp
textArea->onPrepareSpellCheck = [](SpellCheckOptions& options, const std::string& text) {
    auto skip = std::make_shared<const std::vector<std::pair<size_t, size_t>>>(FindNoSpellRanges(text));
    options.shouldSkipRange = [skip](size_t startByte, size_t byteLength) {
        return RangesOverlap(*skip, startByte, byteLength);
    };
};
```

### Correcting as you type

Switched on for the whole application, off by default:

```cpp
UltraCanvasSpellChecker::Instance().SetAutoCorrectEnabled(true);
textArea->SetAutoCorrectEnabled(false);      // except here: this area holds code, not prose
```

`teh ` becomes `the ` while the typing goes on; the caret and the view stay
where they are. Only a word where there is no doubt what was meant is replaced -
[which ones](UltraCanvasSpellChecker.md#correcting-words-as-they-are-typed) -
and only one typed here, never pasted or loaded text. Ctrl+Z right after it
brings back the word as typed, which is then left alone.

### Suggestions by keyboard

**F7** opens the context menu at the misspelled word the caret is in or behind,
else at the last one before the caret, else at the first one after it. The first
suggestion is highlighted: arrow keys, Enter, Escape. F7 again goes to the one
before that. The word is scrolled into view, the caret does not move, and your
own menu (`onContextMenu`, below) opens in the same way. The key is
`UltraCanvasSpellChecker::SetSuggestionShortcut`; `OpenSpellSuggestions()` does
the same from a menu entry or a button and returns false when no word is marked.

The **context-menu key** and **Shift+F10** open the context menu at the caret
(`OpenContextMenuAtCaret()`), spell check or not.

### Supplying your own context menu

An application with its own editor context menu sets `onContextMenu` and
splices the suggestions into it, instead of getting two menus. It is called on
right-click - and for the keys above, with an event that stands for one at the
word - before the built-in popup; return `true` when handled, `false` to fall
through to it:

```cpp
UltraCanvasTextArea* area = textArea.get();   // the area owns the hook: no shared_ptr cycle
textArea->onContextMenu = [area](const UCEvent& event) -> bool {
    const SpellError* hit = area->GetSpellErrorAtPosition(event.pointer.x,
                                                          event.pointer.y);
    // ... build one menu: UltraCanvasSpellChecker::BuildCorrectionMenuItems(*hit, ...)
    //     first when hit is non-null, then Cut / Copy / Paste ...
    return true;
};
```

The caret moves to the click once the hook returns `true` — not before, or
`GetSpellErrorAtPosition` would hit-test against the previous caret line's
layout — so **Paste** acts where the user clicked. A click inside the selection
keeps it, so **Cut** and **Copy** still act on what is highlighted.

### Reading and applying results

```cpp
for (const SpellError& error : textArea->GetSpellErrors()) {
    debugOutput << error.word << " at byte " << error.startByte << std::endl;
}

textArea->RunSpellCheck();                     // queue a check now
const SpellError* hit = textArea->GetSpellErrorAtPosition(mouseX, mouseY);
if (hit) textArea->ApplySpellSuggestion(*hit, "correction");
```

Errors carry offsets into the text as it was when the check ran. After an edit,
any whose span no longer holds the word it was raised for is dropped
immediately, so a mark is never painted over the wrong text while the next
result is on its way.

### API

```cpp
void SetSpellCheckEnabled(bool enabled);
bool IsSpellCheckEnabled() const;
void SetSpellCheckOptions(const SpellCheckOptions& options);
const SpellCheckOptions& GetSpellCheckOptions() const;
void RunSpellCheck();
const std::vector<SpellError>& GetSpellErrors() const;
const SpellError* GetSpellErrorAtPosition(int x, int y);
bool ApplySpellSuggestion(const SpellError& error, const std::string& replacement);
bool ShowSpellSuggestionMenu(const UCEvent& event);
bool OpenSpellSuggestions();            // what F7 does
bool OpenContextMenuAtCaret();          // what the context-menu key and Shift+F10 do
void SetAutoCorrectEnabled(bool enabled);   // on by default; needs the service's switch
bool IsAutoCorrectEnabled() const;

// Hooks for a host application
std::function<bool(const UCEvent&)> onContextMenu;
std::function<void(SpellCheckOptions&, const std::string&)> onPrepareSpellCheck;
```

## Character Range Geometry

Maps a byte range of the document to where it actually is on screen, accounting
for soft wrap, both scroll offsets, the line-number gutter and markdown mode
(where rendered runs do not correspond one-to-one with source bytes).

```cpp
std::vector<Rect2Df> GetCharacterRangeBounds(size_t startByte, size_t byteLength);
```

One rectangle per visual line — a range crossing a soft wrap yields two. A
range scrolled out of view yields none, which is normal rather than an error.

This is what draws spell marks, but it is not spell-specific: search-result
highlighting, inline diff marks, comment anchors and collaborative-editing
cursors all need the same mapping.

```cpp
// Highlight every match of a search term
for (size_t offset : matchOffsets) {
    for (const Rect2Df& box : textArea->GetCharacterRangeBounds(offset, term.size())) {
        ctx->SetFillPaint(Color(255, 235, 59, 90));
        ctx->FillRectangle(box);
    }
}
```

Its counterpart replaces a byte range, going through the selection and undo
machinery so the edit is undoable and raises `onTextChanged` like a typed one:

```cpp
bool ReplaceTextRange(size_t startByte, size_t byteLength, const std::string& replacement);
```

## Links in Markdown mode

A `[text](url)` link is drawn in `MarkdownHybridStyle::linkColor`, underlined
while `linkUnderline` is true (the default), with the hand cursor over it; a
click reaches `onMarkdownLinkClick` with the address. A view whose links are
file names and addresses full of hyphens and underscores reads better with
the colour alone:

```cpp
auto& md = area->GetMarkdownStyleMutable();
md.linkColor = Color(37, 99, 235);
md.linkUnderline = false;
area->onMarkdownLinkClick = [](const std::string& url) { OpenURL(url); };
```

## The caret's line in Markdown mode

In `MarkdownHybrid` mode every line is shown rendered except the one holding
the caret, which is shown as its source so each character can be edited where
it stands. With `MarkdownHybridStyle::styleCaretLine` (the default) that source
is formatted like the rendered lines around it: a heading at its size and bold,
bold, italic, struck-through, code and link text in their styles, and a table
row with each `|` on its column's divider and each cell's text where the
rendered cell's starts. The markup the formatting comes from - `#`, `**`, `` ` ``,
`](url)`, `|`, a quote's `>` - is drawn in `markupColor`; a list marker in
`bulletColor`. Code blocks and display formulas keep their syntax colours. The
text, the caret's columns and the selection are those of the source: only how
it looks changes. Turned off, the line is plain source in the syntax colours.

```cpp
auto& md = area->GetMarkdownStyleMutable();
md.markupColor = Color(150, 150, 150);   // the dimmed markup
md.styleCaretLine = true;                // false: the caret's line is plain source
```

A selection covers the rendered lines too: inside a table's cells, and as a
tint across a rule, a picture or a display formula. While it covers more than
one line, the caret's line is shown rendered like the others - except a line
with no text of its own to put the caret in, such as a table row - and as its
source again once the selection is gone.

## List, quote and heading buttons

`ToggleMarkdownLineFormat` is what a toolbar button for a list, a quote or a
heading calls. It works on the lines the selection touches, or on the caret's
line: the first call makes all of them list items, the next makes them plain
lines again. Another format replaces the marker instead of being put in front
of it, so *Numbered list* on a bullet list renumbers it and *Heading 2* on a
list item gives a heading. `HasMarkdownLineFormat` is the button's pressed
state: true when a click would take the format away.

```cpp
auto bullets = CreateButton("Bullets", 0, 0, 32, 32, "");
bullets->SetOnClick([area, bullets]() {
    area->ToggleMarkdownLineFormat(MarkdownLineFormat::BulletList, "list item");
    bullets->SetPressed(area->HasMarkdownLineFormat(MarkdownLineFormat::BulletList));
});
area->SetOnCursorPositionChanged([area, bullets](const LineColumnIndex&) {
    bullets->SetPressed(area->HasMarkdownLineFormat(MarkdownLineFormat::BulletList));
});
```

- The formats are `BulletList`, `NumberedList`, `Checklist`, `Quote` and
  `Heading1` to `Heading6`. A quote goes around the others: a quoted list
  stays a list.
- The second argument is a sample for an **empty** line, selected so that
  typing replaces it. A line that has text never gets it.
- Numbers go on from the list right above, each indent counting for itself.
- Ticks, indents, blank lines, the caret and the selection stay as they are;
  the call is one undo step.
- Markers piled up in front of a line (`1. 1. - - text`) are taken for one,
  and a checkbox typed as `- [ x]` is written as `- [x]`.

The same without a text area, on lines of text, is `ToggleMarkdownLines` in
`UltraCanvasMarkdownLineFormat.h`.

## Bold, italic, code and link buttons

`ToggleMarkdownInlineFormat` is the same for a format inside a line: `Bold`,
`Italic`, `Strikethrough`, `Superscript` and `Subscript` of
`MarkdownInlineFormat`. The first call gives the format to the selection, or
to the word the caret is in; the next takes it away.
`HasMarkdownInlineFormat` is the button's pressed state.

```cpp
auto bold = CreateButton("Bold", 0, 0, 32, 32, "B");
bold->SetOnClick([area, bold]() {
    area->ToggleMarkdownInlineFormat(MarkdownInlineFormat::Bold, "bold text");
    bold->SetPressed(area->HasMarkdownInlineFormat(MarkdownInlineFormat::Bold));
});
auto code = CreateButton("Code", 40, 0, 32, 32, "{ }");
code->SetOnClick([area]() { area->ToggleMarkdownCodeBlock("code"); });
auto link = CreateButton("Link", 80, 0, 32, 32, "Link");
link->SetOnClick([area]() {
    area->InsertTextAroundSelection("[", "](https://www.example.com/)", "title", /*wordAtCaret=*/true);
});
```

- The second argument is a sample for an **empty** line, selected so that
  typing replaces it. In a line that has text and with the caret between two
  words, the markers go around the caret, to type between them.
- A selection of several lines is formatted line by line, behind the list and
  heading markers. Part of a bold stretch can be made plain, and a selection
  that is partly bold becomes bold as a whole. Code, links and the other
  formats are never cut by a marker: they are taken in whole.
- Superscript and subscript have no spaces inside (`x^2^`), so each selected
  word gets its own.
- `ToggleMarkdownCodeBlock` puts the selected lines between two ` ``` ` lines,
  and takes them away when the caret is in a block already.
- `InsertTextAroundSelection` is for everything else that goes around a text:
  the selection, the word at the caret or the sample stays selected.
- Each call is one undo step, and the caret and the selection stay on their
  text.

The same for a single line of text, without a text area, is
`UltraCanvasMarkdownInlineFormat.h`. The renderer reads the formats with it
too, so formats inside one another are shown (`***both***`,
`**bold *and italic***`), while the underscores of `my_file_name` and the
stars of `2 * 3 * 4` stay text.

## Task lists

A list item that begins with `[ ]` or `[x]` shows a checkbox in Markdown mode,
whatever its marker:

```markdown
- [ ] open
- [x] done
1. [ ] a numbered step
```

A click on the box writes the `x` into the text, or takes it out again: one
undo step, raising `onTextChanged` like typing. The caret, the selection and
the scroll position stay where they are. In the caret's line, which is shown as
source, the click goes on the `[ ]` itself. A press that is dragged off the box
ticks nothing, and in a read-only area the boxes are shown but not ticked.

Enter in a task goes on with an open one. Brackets typed another way (`[]`,
`[ x]`) are text; the *Checklist* format above puts them right.

```cpp
area->ToggleMarkdownCheckbox(3);          // the fourth line, false when it has no box
auto& md = area->GetMarkdownStyleMutable();
md.checkboxSize = 14;                     // beside 12-point text; follows the font size
md.checkboxCheckedColor = Color(40, 167, 69);
md.checkboxCheckmarkColor = Colors::White;
md.checkboxBorderColor = Color(130, 130, 130);
```

A list inside a quote is not rendered as a list, so its tasks have no box.

## Math in Markdown mode

In `MarkdownHybrid` editing mode a formula between dollar signs is typeset
by the framework's LaTeX engine and set into the line like a word:

```markdown
Einstein wrote $E = mc^2$; the roots are $x = \frac{-b \pm \sqrt{b^2-4ac}}{2a}$.

$$
\int_0^1 x^2 \, dx = \frac{1}{3}
$$
```

- `$...$` is text-style math (fractions and operators sized for a line of
  text); `$$...$$` on one line is display-style math inline.
- `$$` alone on a line opens a display block; the next `$$` line closes it.
  The block is rendered centred at the closing fence. While the caret is on
  any line of the block - either fence or a source line - the whole block
  shows as raw source, one line under the other, so the formula being edited
  is always in view; moving the caret out renders it again.
- A pair of dollar signs counts as math only when it looks like one: no space
  right after the opener or before the closer, and no digit after the closer,
  so `costs $5 and $10` stays text.
- Formulas take the Markdown style's `mathTextColor` and the area's font size
  (in points; the engine works in pixels at 96 dpi). They work inside table
  cells, list items, headings and blockquotes.
- The rendering is baseline-aligned: the engine reports the formula's width,
  ascent and descent, the text layout reserves that box with a shape
  attribute on a U+FFFC placeholder (`TextAttributeFactory::CreateShape`),
  and the formula is drawn after the text at `IndexToPos()` /
  `IndexToBaseline()` of the placeholder. `UltraCanvasInlineMath.h` is the
  handle any other text-laying element can use the same way.
- Without the LaTeX module (not built, or its math font missing) the old
  behaviour remains: the commands are substituted with Unicode
  (`\alpha` becomes α) and the run is shown in italics.

Word and ODT documents keep their equations this way: the importers turn
OMML / MathML into `$latex$` runs, the Markdown serializer leaves them
unescaped, and the document view typesets them.

## Accessibility

To a screen reader a text area is a `TextArea`, named by `SetAccessibleName()`
or else by its placeholder. `GetAccessibleTextInterface()` hands out its text
(`GetText()`, the lines joined by line feeds), the caret and the selection,
settable, in characters rather than lines and columns; each character's box
and the character under a point once it is laid out; and its lines as drawn,
so a wrapped paragraph reads as several lines. It is read-only when the area
is read-only, display-only or disabled. The area announces a change of text,
then of its caret or selection, when it is next drawn, once a frame. In hex
mode it hands out no text. See
[UltraCanvasAccessibility](UltraCanvasAccessibility.md).

In Markdown mode, once drawn, the text reads as it is shown: no markup, a list
item's bullet or number, a table row's cells between tabs, a picture's alt
text. Offsets, boxes and hit-testing map back to the source, and a heading or a
list item is a text attribute (`headingLevel`, `listItem`). With spell checking
on, a word the checker flagged is a `misspelled` run, which a screen reader
reads out as misspelled.

```cpp
auto doc = std::make_shared<UltraCanvasTextArea>("doc", 10, 220, 400, 200);
doc->SetEditingMode(TextAreaEditingMode::MarkdownHybrid);
doc->SetSpellCheckEnabled(true);
doc->SetText("# Plan\n- **ship** it");
// Once drawn, the text reads "Plan\n• ship it"; GetAttributesAt(0, ...) has
// headingLevel 1 for "Plan\n", and a flagged word is a misspelled run.
```

```cpp
auto notes = std::make_shared<UltraCanvasTextArea>("notes", 10, 10, 400, 200);
notes->SetPlaceholder("Notes");            // its name to a screen reader
notes->SetText("First line\nSecond line");
if (IAccessibleText* text = notes->GetAccessibleTextInterface()) {
    text->SetCaretOffset(13);              // "Se|cond": line 1, column 2
    int start = 0, end = 0;
    std::string line = text->GetTextAtOffset(13, AccessibleTextBoundary::Line, start, end);
}
```

## Notes and Best Practices

1. **Memory Management**: Use smart pointers for component lifecycle management
2. **Event Handling**: Return true from event handlers to prevent propagation
3. **Performance**: Enable syntax highlighting only when needed
4. **Accessibility**: Ensure proper focus management and keyboard navigation
5. **Theming**: Use consistent color schemes across the application
6. **Input Validation**: Implement max length restrictions for large documents

## Related Components
- **UltraCanvasTextInput**: Single-line text input
- **UltraCanvasMarkdownDisplay**: Read-only markdown rendering (`Plugins/Text/UltraCanvasMarkdown.h`)
- **SyntaxTokenizer**: The highlighter behind the text area (`UltraCanvasSyntaxTokenizer.h`)
- **DetectLanguageFromContent**: The language of text with no file name (`UltraCanvasLanguageDetect.h`)
- **UltraCanvasSpellChecker**: The shared spell-check service

## Platform-Specific Notes
- **Linux**: Uses X11/Wayland clipboard integration
- **Windows**: Native Win32 clipboard support
- **macOS**: Cocoa clipboard integration

## Version History
- **3.31.0** (2026-12-26): Task lists show checkboxes that a click ticks (`ToggleMarkdownCheckbox()`); `ToggleMarkdownInlineFormat()`, `HasMarkdownInlineFormat()`, `ToggleMarkdownCodeBlock()` and `InsertTextAroundSelection()`; formats inside one another are shown, and underscores in a name and stars between spaces stay text
- **3.30.0** (2026-12-25): `ToggleMarkdownLineFormat()` and `HasMarkdownLineFormat()` - list, quote and heading markers of the selected lines switched on, off or for one another; a selection over several lines shows the caret's line rendered in Markdown mode
- **3.27.0** (2026-12-23): A misspelled word is corrected once it has been typed (`SetAutoCorrectEnabled()`, with the spell checker's `SetAutoCorrectEnabled()`); F7 opens the suggestions of a misspelled word (`OpenSpellSuggestions()`), the context-menu key and Shift+F10 the context menu at the caret (`OpenContextMenuAtCaret()`); applying a suggestion leaves the caret and the view where they were
- **3.25.0** (2026-12-07): One action is one undo step (typing over a selection, Replace and a spelling correction were two or three); typing joins into a step per word, a run of Backspace / Delete into one; `TextEditStep` / `TextEditKind`, `GetUndoSteps()`, `GetRedoSteps()`, `Undo(n)`, `Redo(n)`
- **3.24.0** (2026-12-05): `ApplyDarkTheme` sets the punctuation, assembly and register colours (they stayed black, unreadable on the dark ground); `ApplyTheme` draws punctuation in the ink; `ApplyLightTheme` puts them and the default colour back after the dark preset
- **3.23.0** (2026-12-02): Accessibility in Markdown mode - the text as shown, mapped back to the source; headings and list items as attributes; words the spell checker flagged as `misspelled` runs; the text change told at the end of the frame
- **3.22.0** (2026-12-02): Accessibility - role `TextArea`, named by the placeholder; `GetAccessibleTextInterface()` with the text, caret, selection, character boxes and drawn lines; the events when they change
- **3.20.0** (2026-11-26): `MarkdownHybridStyle::styleCaretLine` and `markupColor` - the caret's line in Markdown mode is formatted like the rendered lines, its markup dimmed and a table row under its columns; a selection shows in table cells and over rules, pictures and formulas
- **3.19.0** (2026-11-25): `GetLineSpans()` (protected, virtual) and `TextAreaLineSpan` - a subclass styles ranges of a plain line; `InvalidateLineSpans()`
- **3.16.0** (2026-10-28): `SetShowHiddenCharacters()` / `GetShowHiddenCharacters()` and `TextAreaStyle::hiddenCharacterColor` - spaces, tabs, no-break and zero-width characters and line ends drawn as marks, with each one's name and code in a tooltip
- **3.15.0** (2026-10-24): Auto-completion - `ShowAutoComplete` opens a list at the caret (it was a placeholder), `IsAutoCompleteOpen()`, `GetAutoCompletePrefix()`
- **3.10.0** (2026-10-14): An input method's composition is drawn in the caret's line (`DrawsTextComposition()`, `GetCompositionText()`)
- **3.9.0** (2026-08-28): `onContextMenu`, `onPrepareSpellCheck`, `IsPositionInsideSelection()`
- **3.8.0** (2026-08-24): Spell checking, `GetCharacterRangeBounds()`, `ReplaceTextRange()`
- **2.0.0** (2024-12-20): Added syntax highlighting and themes
- **1.5.0**: Added line numbers and word wrap
- **1.0.0**: Initial implementation with basic editing
