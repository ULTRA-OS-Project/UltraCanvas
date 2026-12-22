- **Spreadsheet: a sum left out amounts with a currency sign.** `-1481.11 €`
  typed into a cell was kept as text, and `SUM` skips text. What is typed as
  money, a percentage or with thousands separators is a number now, with that
  format, in the computer's own decimal style. *Convert text to numbers* in the
  cell menu (`ConvertSelectionTextToNumbers`) repairs the amounts older files
  hold as text.
- **Spreadsheet: Delete had no effect.** Delete, the number pad's Del and
  Backspace empty the selected cells in one undo step; their formats stay.
- **Spreadsheet: a text runs over the empty cells beside it**, on screen and on
  paper, and is cut at the first one that holds something. Numbers never do.
- **Spreadsheet: what is typed in the formula bar shows in the cell at once**,
  as it already did the other way round.
- **Spreadsheet: cut cells are pale until they are pasted**, in a tone that
  suits a light and a dark cell; Escape ends the cut.
- **Spreadsheet: help with a formula.** Function names are suggested while one
  is typed, the missing arguments stand greyed behind the caret, a box explains
  the one being typed, open brackets and quotation marks are closed on Enter,
  and `=SUM(` and the other aggregates propose the numbers above or left of the
  cell. A range dragged for a formula is tinted while it is dragged.
- **Spreadsheet: rows and columns from their headers.** A header has a menu of
  its own (insert, delete, hide, show, size, optimal size, clear, cut, copy,
  paste), a drag over headers selects several, and the cell menu has *Insert*
  and *Delete*: `InsertSelectedRows`, `DeleteSelectedColumns` and the others.
- **Spreadsheet: number formats by code**, `0.0 "kg"` or `#,##0;[Red]-#,##0`,
  typed in a dialog with a live sample (`ShowNumberFormatDialog`) and kept to
  the letter in `.xlsx` and `.ods`; *Highlight negative numbers*
  (`SetSelectionNegativeRed`). A cell of an `.xlsx` or `.xls` that has only a
  number format keeps it when read, which it did not.
- **Spreadsheet: spell checking** with UltraTexter's checker and dictionaries
  (`SetSpellCheckEnabled`): marks in the cells and in the text being typed,
  corrections on a right-click.
- **Spreadsheet: new columns are 85 pixels wide** instead of 64, as in
  LibreOffice; Excel files keep Excel's 64. A formula's number is right-aligned
  like any other, and the outline of a whole selected column no longer thickens
  at the edge of the view.
- **`UltraCanvasTextInput`**: `SetCompletionHint`, `SetTextMarks`,
  `GetTextPositionAt`, `onRightClick`. **`UltraCanvasAutoComplete`**:
  `onApplyItem` and `SetTabCompletes` for suggestions that complete a part of
  the text. **`UltraCanvasSpellChecker::GetDictionaryGeneration`**.
