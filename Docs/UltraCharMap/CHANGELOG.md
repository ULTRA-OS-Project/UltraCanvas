#### 2026-12-26 *0.1.3*
- **The range picker and a character's Unicode block read in your
  language.** "Basic Latin", "Cyrillic", "Arrows" and the other 72 block
  names were English everywhere; they are translated in all 30 languages.

#### 2026-12-16 *0.1.2*
- The glyph grid no longer takes the keyboard focus itself on a click:
  `UltraCanvasFontViewer` now does that, so the app's workaround is gone.
  Return, Ctrl+C and the arrows still work after a click.

#### 2026-12-16 *0.1.1*
- **UltraCharMap speaks all 30 languages.** Its 27 texts had no
  translation in any language; all are translated now and read a second
  time by an independent reader.

#### 2026-12-14 *0.1.0*
- **UltraCharMap, the character map of ULTRA OS.** Every character of any
  font, to insert into a text or to copy - the characters a keyboard does
  not have: accented letters, currency and mathematical signs, arrows, the
  symbols of a dingbat font, emoji.
- **Any font**: every installed family from the font list, each drawn in
  itself, with its styles (Light, Bold Italic, Condensed ...); or a font
  file that is not installed, from *Open font file* - for this run it is
  also handed to the text engine, so your text is set in it too.
- **The grid** is the framework's glyph browser (`UltraCanvasFontViewer`):
  every glyph with its code, a list of the Unicode blocks the font covers,
  a size slider. A click describes the glyph on the right - drawn large,
  its code, the font's name for it, its block, its UTF-8 bytes, its UTF-16
  units and its HTML references.
- **Insert** (or a double-click, or Return) puts the character into *Your
  text* at the caret; **Copy** (or Ctrl+C) puts it on the clipboard; *Copy
  text* the whole text.
- **Find** takes the character itself, `U+20AC`, `0x20AC`, `€`, bare
  hex or an HTML reference (`&#8364;`, `&#x20AC;`).
- The font shown last, the recent fonts and the text size come back at the
  next start.
