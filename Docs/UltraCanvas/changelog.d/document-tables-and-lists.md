- **UltraCanvasRichTextEdit: column widths of a table by dragging.** The
  lines between the columns, and the table's right edge, can be dragged with
  the mouse: a left-right arrow over them, the columns following live, one
  undo step, Escape to take it back; a line inside a merged cell is none, and
  a read-only view drags nothing. `SetTableColumnWidths`,
  `GetLaidOutColumnWidths`, `GetColumnLineAt`.
- **UltraCanvasRichTextEdit: a table's lines, designs and fills.**
  `GetCellBorders` / `SetCellBorders` / `RestyleCellBorders` and
  `SetCellShading` for the selected cells, their rows, their columns or the
  whole table (`RichTableScope`); `ApplyTableDesign` with eight ready-made
  looks (`RichTableDesigns`), and `InsertTable(rows, columns, design)`. A line
  between two cells is changed on both; a row or a column added at the edge
  keeps the table's frame round it.
- **A table on the view's own grid is drawn as one grid.** Its rows were
  boxes with a gap between them; they abut now, and each line is drawn once.
- **New: UltraCanvasTableFormatBox**, those table tools in one box - for a
  tool panel, or as a popup under a button. See
  `Docs/UltraCanvas/UltraCanvasTableFormatBox.md`; test: `TableFormatBoxTest`.
- **Tables saved from the editor keep their width and look in other
  programs.** In .docx a table as wide as the text shrank to its words when
  it was opened in Word or LibreOffice, and its header row was always bold;
  in .odt the line between two cells was drawn twice as thick as set (the
  tables are now written with `table:border-model="collapsing"`); in HTML the
  width, the columns' shares and the header's own look are written too.
- **UltraCanvasSegmentedControl: captions that shrink to fit.**
  `SegmentedControlStyle::minFontSize`: captions too wide for the control are
  drawn smaller before they are shortened with an ellipsis.
- **Numbered lists: the format is the level's.** `SetListMarker` on an item
  changes the whole list's level, not that one item.
