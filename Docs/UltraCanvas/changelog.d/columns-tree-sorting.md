- **`UltraCanvasColumnsTreeView` can be sorted by its columns.** A click on a
  column's title calls the new `onHeaderClicked` with its index, and
  `SetSortIndicator(column, ascending)` shows a small triangle beside the title
  of the sorted column, as `UltraCanvasListView` does it. The owner sorts: the
  cells are texts, and only it knows the numbers behind them.
  `TreeColumnStyle::sortIndicatorSize` is the triangle's size.
- **A click on the column titles of an `UltraCanvasColumnsTreeView` no longer
  clears the selection.** It was taken for a click beside the rows.
