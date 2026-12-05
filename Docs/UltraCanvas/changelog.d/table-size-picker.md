- **UltraCanvasTableSizePicker: a new table's size picked on a grid.** The
  "Insert table" grid of a word processor as an element: the pointer lights
  the rows and columns from the top-left square to the one under it, a label
  under the grid says "3 × 4 table", and a click picks that size
  (`onPick(rows, columns)`). The grid starts at 6 × 8 and grows by a row or a
  column when the pointer or the keyboard reaches its last one, up to
  `SetMaximumSize` (15 × 20) and what the window has room for. The arrow keys
  move the lit corner, Enter picks, Escape cancels (`onCancel`). It opens as a
  popup under a button (`OpenBelow`, `Toggle`, or `AttachTo(button)` in one
  call), above it where there is no room below, takes the keyboard while it
  is up and gives it back after. It follows the theme
  (`TableSizePickerStyle::FromTheme`), and to assistive technology it is a
  group whose value is the size lit. Doc:
  `Docs/UltraCanvas/UltraCanvasTableSizePicker.md`; test:
  `TableSizePickerTest` (among the framework window tests in CI).
