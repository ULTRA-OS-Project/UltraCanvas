# Tests/HTMLRichImportTest.cpp

- **1.7.0** TestHeadingRegularWord: a font-weight:normal word in a heading stays regular
- **1.6.0** TestFontSizeQuarterPoints: 9 px is 6.75 pt, not 7, and is written back as it came
- **1.5.0** TestHeadingNotBoldTwice: a heading goes out without a <b> of its own
- **1.4.0** TestLineHeight: a paragraph's CSS line-height is read and written back
- **1.3.1** a right-to-left paragraph's left margin is its right indent (its indents are mirrored)
- **1.3.0** ToHTML writes a run's font size dot-decimal under a comma-decimal locale
- **1.2.0** Word list paragraphs; the newlines of a <pre>
- **1.1.0** dir="rtl", preAsCodeBlock, skipWordListLabels
- **1.0.0**
