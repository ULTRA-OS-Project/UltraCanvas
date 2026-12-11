- **`UltraCanvasGoToLineDialog`: Go to Line for any text editor.** Texter's
  dialog moved into the library (`UltraCanvasGoToLineDialog.h`), so another
  editor need not ask through the system's input box. "Line number:", a field
  with the current line, Go and Cancel; Enter is Go, and the dialog centres
  on the window it is opened over. Given a current column
  (`Initialize(line, lines, column)`) the field reads `line:column` and takes
  a column too (`27:5`, `27 5`, `27,5`); `onGoToLineColumn` reports both,
  `onGoToLine` the line. An answer that is not a line keeps the dialog open.
  `ParseLineColumn` is the reading on its own. Its texts ("Go to Line",
  "Line number:", "Go") moved from UltraTexter's catalogues to the standard
  set, with their translations. Doc: `Docs/UltraCanvas/UltraCanvasGoToLineDialog.md`;
  tested by `Tests/GoToLineDialogTest.cpp`.
