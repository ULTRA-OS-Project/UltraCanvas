- **The font viewer's information line stayed English in every language.**
  `UltraCanvasFontViewer` put its texts together from bare literals -
  "1194 glyphs", "(no character map: listed by glyph index)", "glyph 37",
  "No font loaded", "This font contains no glyphs", "Face 2" for an unnamed
  face of a collection - and the media viewer did the same for a font's
  status line ("1194 glyphs", "face 2 / 4"). They now go through `Tr`, `TrN`
  and `TrF`, with the seven texts translated in all 30 languages of the
  standard set; the glyph count takes the language's plural forms. UltraCharMap,
  FontFinder and every program that opens a font in the media viewer show it.
