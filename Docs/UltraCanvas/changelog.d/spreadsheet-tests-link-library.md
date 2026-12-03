- **Six spreadsheet tests link again.** `SpreadsheetColumnSizingTest`,
  `SpreadsheetRangeSortTest`, `SpreadsheetAutoFillTest`,
  `SpreadsheetSheetNameTest`, `SpreadsheetValidationTest` and
  `SpreadsheetMoveReferencesTest` compiled `UltraCanvasSpreadsheetSheet.cpp`
  on its own. That file now calls the chart and formula code, so all six
  failed to link. They link the `UltraCanvas` library instead.
