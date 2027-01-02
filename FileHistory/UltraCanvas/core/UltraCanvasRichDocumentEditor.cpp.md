# UltraCanvas/core/UltraCanvasRichDocumentEditor.cpp

- **1.15.0** Set/GetTableProperties: a line's width and colour, a cell's padding and alignment change only where that property was changed (the mixed flags); a Word table's frame and inner lines, its cells' own paddings, survive the header row turned on
- **1.14.1** CorrectWord keeps the formatting of each of two words
- **1.14.0** CorrectWord; Undo and Redo report an automatic correction
- **1.13.0** table lines and looks: CellsOfScope, GetCellBorders, SetCellBorders, RestyleCellBorders, Get / SetCellShading of a scope, RichTableDesigns, ApplyTableDesign, InsertTable with a design, SetTableColumnWidths; SetTableProperties shows a header row; rows and columns added or deleted at a table's edge keep its frame; SetListMarker's whole list level
- **1.12.0** GetFrameIndexAt, FindFrame, GetChart, SetChart: a frame's chart changed in one undo step (the frame recorded in it)
- **1.11.0** Get/SetTableProperties: the borders' line style (RichTableProperties::borderStyle, mixed when the lines differ; set with the style as read, each line keeps its own)
- **1.10.0** bold in a heading as it is drawn: GetFormatState reads a heading's text as bold unless notBold, and bold off there sets it notBold (regular)
- **1.9.0** RichCharFormatDelta::setNotBold; bold on, or clearing the formatting, clears notBold
- **1.8.0** GetEffectiveParagraphFormat, GetListMarker / SetListMarker / EndList, GetCellShading / SetCellShading; SplitTableCell fills every slot it frees (cells after the span no longer slide into them)
- **1.7.0** heading sections: HeadingSectionEnd, SiblingHeading, MoveHeadingSection (up / down), ChangeHeadingSectionLevel
- **1.6.0** SetParagraphFormat, SetPageSetup (the page in the undo step), SetTableProperties, SetImageWrap / GetImageWrap, PreviousChange, NextComment
- **1.5.0** InsertChart: a chart frame in the line at the caret
- **1.4.0** SetFloatOffset; text frames and drawings are addressed like pictures, and a resized drawing keeps the size its shapes were drawn for
- **1.3.0** letter spacing: a delta sets a run's own, the format state reports it, a changed character style restyles it
- **1.2.1** RunsText is UCRichDocument::ConcatenateRunText (one definition of the text positions index into)
- **1.2.0**
