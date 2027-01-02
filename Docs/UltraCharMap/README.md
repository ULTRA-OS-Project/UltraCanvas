# UltraCharMap

UltraCharMap is the character map of ULTRA OS. It shows every character of
any font - one installed on this computer, or a font file that is not - and
puts the one you pick into a text you are writing, or on the clipboard. Use
it for the characters a keyboard does not have: accented letters, currency
signs, arrows, mathematical signs, the symbols of a dingbat font, emoji.

## Contents

- [Using it](#using-it)
- [Choosing a font](#choosing-a-font)
- [Finding a character](#finding-a-character)
- [What is shown about a character](#what-is-shown-about-a-character)
- [Keys](#keys)
- [Where things are kept](#where-things-are-kept)
- [Command line](#command-line)
- [Building](#building)

## Using it

| Part | What it does |
|---|---|
| Font list (top left) | every installed family, each drawn in itself; a family with several styles (Light, Bold Italic, Condensed ...) opens them beside it |
| *Open font file* | shows a font file from disk without installing it. On a Mac also a font opened with UltraCharMap in Finder, or dropped on its icon in the Dock |
| *Find* (top right) | jumps to a character: the character itself, or its code |
| The grid | every glyph of the font, with its code under it; a range list over it jumps to a Unicode block, a slider sets the size |
| The panel on the right | the selected character drawn large, and its codes |
| *Insert* | puts the selected character into *Your text*, where the caret is |
| *Copy* | puts the selected character on the clipboard |
| *Your text* | a text set in the chosen font: type into it as well as inserting characters |
| *Copy text* / *Clear* | the whole text to the clipboard, or empty it |

A **double-click** on a glyph inserts it, as *Insert* does, so a word in
another script or a row of symbols is a series of double-clicks followed by
*Copy text*.

## Choosing a font

The font list is the framework's font picker (`UltraCanvasFontPicker`): every
installed family, the ones chosen last on top. Choosing a style of a family
shows that style's own file - its glyphs can differ from the regular
style's (a few fonts have alternates only in their italics).

*Open font file* shows a font that is not installed, through the file dialog
every application opens files with (`UltraCanvasFileLoader`, the font types
this build reads: TrueType, OpenType, collections, WOFF and WOFF2). For this
run the font is also handed to the text engine (`RegisterFontFile`), so
*Your text* is set in it as well; nothing is installed and nothing outlives
the program. A collection (`.ttc`) gets a face list above the grid.

A glyph some fonts have that no character reaches - a ligature, an
alternate form reached only through the font's substitutions - is shown in
the grid with its glyph number, and cannot be inserted or copied: there is
no character to insert.

## Finding a character

The *Find* box takes any of these and selects the character, when the
font has it:

| Typed | Finds |
|---|---|
| `€` | the character itself (one character - a letter `A` is the letter, not the number) |
| `U+20AC`, `u+20ac`, `U20AC` | the Unicode code |
| `0x20AC`, `€`, `\U0001F600` | the code as programming languages write it |
| `20AC`, `1f600` | bare hex, two digits or more |
| `&#8364;`, `&#x20AC;` | an HTML character reference |

When the font has no such character the status line says so.

## What is shown about a character

| Line | Example |
|---|---|
| Code | `U+20AC` |
| Glyph name | the font's own name for the glyph, where the font carries names (`Euro`, `uni20AC`) |
| Block | the Unicode block of its range (`Currency Symbols`) |
| UTF-8 | its bytes, `E2 82 AC` |
| UTF-16 | its units, `20AC`, or a surrogate pair for a character beyond U+FFFF (`D83D DE00`) |
| HTML | `&#x20AC;  &#8364;` |

## Keys

In the grid: the arrow keys, Page Up, Page Down, Home and End move the
selection; **Return** inserts the selected character into *Your text*;
**Ctrl+C** copies it. In the *Find* box, Return finds.

## Where things are kept

The font shown last (a family and style, or a font file's path), the recent
fonts of the font list and the size of *Your text* are kept in
`settings.json` in UltraCharMap's data folder (`UltraCanvasDataFolder`:
`~/.local/share/UltraCharMap` on Linux), and come back at the
next start. *Your text* itself is not kept.

## Command line

```
UltraCharMap                 the window, on the font shown last
UltraCharMap <font file>     the window, on that font file
UltraCharMap --version
```

## Building

UltraCharMap is built with the framework (`BUILD_ULTRACHARMAP`, on by
default); it needs nothing beyond the core. Its text half - code points
written as UTF-8, UTF-16 and HTML, and the *Find* box's forms read back - is
the `UltraCharMapCore` library, tested headless by
`Tests/UltraCharMapTests.cpp` (`ctest -R UltraCharMapTests`).
