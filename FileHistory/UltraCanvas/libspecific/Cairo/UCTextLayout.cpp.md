# UltraCanvas/libspecific/Cairo/UCTextLayout.cpp

- **1.6.1** (2027-01-02) Layouts are made, changed, measured and freed under TextEngineLock
- **1.6.0** (2026-12-28) measuring a text no longer asks Pango for the font's metrics each time: only the vertical centring without a cap height uses them, and it was a quarter of laying out a long table
- **1.5.0** SetBaseDirection: a document layout's paragraphs right to left (or left to right) whatever their first letter; a justified right-to-left paragraph ends on the right
- **1.4.0** GetCursorRect: the strong cursor in fractional pixels
- **1.3.0** GetLineExtents gives each line's font height (LayoutLineExtent::fontHeight)
- **1.2.0** a layout with glyph positions left unrounded (a document's text); CreateFontFeatures
- **1.1.8** CreateLetterSpacing takes fractional pixels
- **1.1.7** GetCapHeight measures the font the text starts in, font attributes included, not the layout's own font alone
- **1.1.6** FontStyle::ToFontDesc names the Normal slant and weight (-Wswitch)
- **1.1.5** a new layout wraps a word too long for its line between characters (Pango's own default left it whole, running past the width it was given)
- **1.1.4** text that is not valid UTF-8 is repaired before it reaches Pango, which would otherwise log "Invalid UTF-8 string passed to pango_layout_set_text()" and drop the string.
