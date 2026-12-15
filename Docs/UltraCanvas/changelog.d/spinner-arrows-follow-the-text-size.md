- **`UltraCanvasSpinner`: the step arrows follow the text size.** They were
  8 px whatever the field's text. Where the body text is small - Windows, 9 -
  they stood as tall as the digits and read as the heaviest thing in the
  field. `SpinnerVisualStyle::glyphSize` is now the glyph's extent at a
  12-size text and scales with the field's from there (6 px at 9, 8 px at 11
  and 12), in whole pixels and never past its button. `SpinnerGlyphSizeTest`
  measures it from the drawn pixels.
