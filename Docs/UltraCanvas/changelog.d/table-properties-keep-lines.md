- **Tables keep their own lines.** Changing a table's properties no longer
  makes every line the first cell's width and colour, or every cell the first
  cell's padding and alignment. Turning on the header row of a Word table with
  a thick frame round thin inner lines, or with lines on some sides only,
  keeps all of them. A width, colour, padding or alignment chosen in the Table
  properties dialog still goes to every line or cell, and the other
  properties stay as they were. `RichTableProperties` has the new
  `borderWidthMixed`, `borderColorMixed`, `cellPaddingMixed` and
  `verticalAlignMixed` flags.
- **A double-click on a document's chart selects it.** Before, it opened the
  chart's frame for words, an empty text box in the chart's place.
  `UltraCanvasRichTextEdit::onChartActivated` gives the chart to the host,
  which can open its data (UltraOffice's *Chart data*).
