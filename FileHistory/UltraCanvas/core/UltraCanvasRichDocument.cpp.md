# UltraCanvas/core/UltraCanvasRichDocument.cpp

- **1.14.0** (2026-12-04) ToHTML: a table with lines of its own is as wide as it is laid out, its columns too, and its header cells are as their words say (a browser centres them in bold)
- **1.13.0** ToHTML writes a notBold run (a regular word in a heading) as font-weight:normal
- **1.12.1** ToHTML writes a heading's text without a <b> of its own: <hN> is bold already
- **1.12.0** ToHTML writes a paragraph's, heading's and list item's line spacing as CSS line-height: a set height in pt, a multiple of the font's line as a plain number
- **1.11.0** ParagraphStyleOf
- **1.10.0** ApplyPreset: connectors (bent, curved), double and notched arrows, stars of 6 to 32 points, hepta-, deca- and dodecagons, snipped and rounded rectangles, callouts, more flowchart shapes
- **1.9.1** ChartAsShapes: bubble, radar and stock charts
- **1.9.0** ChartAsShapes: a chart's data as drawn shapes (moved from the DOCX reader)
- **1.8.0** WithFramesInline: a frame's or nested table's words in a table cell's lines
- **1.7.1** ToHTML: a nested list inside its parent item (<li>one<ul>...</ul></li>), not beside it
- **1.7.0** ToHTML: the headingId and codeBlock hooks of RichDocumentHTMLOptions
- **1.6.0** RichShape::PatternBit: Word's preset pattern tiles
- **1.5.0** Drawn shapes: RichShape presets; plain text, Markdown and HTML spell a drawing's group members' words
- **1.4.0** ToHTML writes a run's own letter-spacing; a character style's letter spacing applies and overlays
- **1.3.2** ToHTML writes font sizes dot-decimal under any locale
- **1.3.1** ConcatenateRunText counts the first run's line break, as the editor's positions do: a block's leading empty line is kept
- **1.3.0** FromHTML reads through the HTMLReader's importer (ImportHTMLToRichDocument); its own tokenizer, entity table and CSS reader are gone
- **1.2.0**
