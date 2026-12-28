- **A label measures its text once per width.** A layout pass asks each label
  for its size many times over - for a table cell its narrowest, its natural
  and its final width, and again for every flex box and scrollbar pass around
  it - and every answer shaped the text anew. `UltraCanvasLabel` now keeps
  what it measured until the text, the font, the wrap or an inline image
  changes. Laying out an HTML page of tables takes about a third of the time
  (a 120-row table in UltraMail's reading pane: 290 ms before, 92 ms now).
  `GetTextMeasurementCount()` counts the measurements, for a test.
- `UCTextLayout` asks Pango for the font's ascent and descent only where it
  uses them (centring a line in a font without a cap height), not at every
  measurement.
