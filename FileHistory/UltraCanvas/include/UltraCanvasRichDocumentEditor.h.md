# UltraCanvas/include/UltraCanvasRichDocumentEditor.h

- **1.15.0** RichTableProperties: borderWidthMixed, borderColorMixed, cellPaddingMixed, verticalAlignMixed; SetTableProperties changes only the properties that were changed
- **1.14.1** CorrectWord keeps the formatting of each of two words
- **1.14.0** CorrectWord: a word replaced with the caret, the selection and the typing format kept; onAutoCorrectionUndone
- **1.13.0** tables: SetCellBorders / RestyleCellBorders / GetCellBorders (the lines round and between the selected cells, a row, a column or the table: RichTableScope, RichTableLines), GetCellShading / SetCellShading of a scope, ApplyTableDesign (RichTableDesign), SetTableColumnWidths; a header row switched on in a table with lines of its own looks like one; a row or column added at a table's edge keeps its frame; SetListMarker with only a caret changes the whole list level
- **1.12.0** a chart in a frame changed: GetFrameIndexAt, FindFrame, GetChart, SetChart (one undo step: the frame is part of it, UndoStep::frameChanged)
- **1.11.0** RichTableProperties::borderStyle / borderStyleMixed: the line style of a table's borders (solid, dashed, dotted, double), read and set with the rest
- **1.10.0** CaretInBoldParagraph
- **1.9.0** RichCharFormatDelta::setNotBold / notBold
- **1.8.0** what the tool panels show and set: GetEffectiveParagraphFormat (RichParagraphFormatState: each value as it applies - the paragraph's, its style's, the view's - and where the selection's paragraphs differ); GetListMarker / SetListMarker / EndList (RichListMarker, a list style); GetCellShading / SetCellShading; each set one undo step
- **1.7.0** heading sections, what a navigator moves: HeadingSectionEnd, MoveHeadingSection, MoveHeadingSectionUp / Down, ChangeHeadingSectionLevel (promote, demote), each one undo step; SiblingHeading
- **1.6.0** what the document dialogs set, each one undo step: SetParagraphFormat (RichParagraphFormat), SetPageSetup (the page is part of the step), SetTableProperties (RichTableProperties), SetImageWrap (a picture of its own paragraph floats as a picture in the line); PreviousChange, NextComment
- **1.5.0** InsertChart: a chart in the line at the caret (a frame holding its data and its drawing)
- **1.4.1** DocumentStart is the first cell of a table that opens the document, where a new document's caret starts too: on the table outside its cells it stood the whole table high
- **1.4.0** SetFloatOffset: a floating object moved to offsets; the picture calls (IsImageAt, SetImageSize) take text frames and drawings too
- **1.3.0** a run's own letter spacing as a format: RichCharFormatDelta:: setLetterSpacing, RichCharFormatState::letterSpacingPt
- **1.2.0** the highlight colour (background behind the text) as a format: RichCharFormatDelta::setHighlight, SetHighlightColor, RichCharFormatState::highlightColor
- **1.1.0**
