# UltraCanvas/core/HTMLReader/HTMLRichDocumentImporter.cpp

- **1.7.0** (2026-12-04) a cell's border keeps its line style (dashed, dotted, double)
- **1.6.0** a word of a heading that is not bold (font-weight:normal) is notBold
- **1.5.1** a run's font size to the hundredth of a point, not the half: 9 px stays 6.75 pt
- **1.5.0** line-height: a paragraph's set height (a length or percentage) or multiple of its font's line (a plain number, as one of CSS's normal 1.2-size line)
- **1.4.1** a right-to-left paragraph's left margin is its right indent (its indents are mirrored)
- **1.4.0** with HTMLRichImportOptions::fontInstalled, a run's font is the first installed entry of its font-family list, as the reading pane draws it
- **1.3.0** letter-spacing: a run's own (RichTextRun::letterSpacingPt), with the fonts
- **1.2.0** Word's list paragraphs (mso-list) are list items, their typed label the marker; every newline of a <pre> counts (the parser drops the one right after the start tag)
- **1.1.0** dir="rtl" paragraphs; preAsCodeBlock; skipWordListLabels
- **1.0.1** a cell border is the widest of its four sides
