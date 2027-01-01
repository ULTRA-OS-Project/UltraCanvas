# UltraCanvas/include/UltraCanvasSpreadsheetSheet.h

- **1.11.0** (2026-12-28) the sheet's pictures (GetPictures / SetPictures, UltraCanvasSpreadsheetPicture.h)
- **1.10.0** CountFormulasReadingOtherRows; Sort moves a formula's references with its row
- **1.9.0** SetCellValueFromString takes the decimal style of what is typed
- **1.8.0** the sheet's pivot tables (GetPivotTables, UltraCanvasSpreadsheetPivot.h); NotifyCellsChanged for cells written directly
- **1.7.0** SetArrayFormula: a legacy (Ctrl+Shift+Enter) array formula over a range
- **1.6.0** conditional formats drawn: GetConditionalFormatting (styles, colour scales, data bars, formula rules), SetConditionalFormats; validation: Custom (formula) rules and lists taken from cells (GetValidationListItems), GetValidations
- **1.5.0** the sheet's charts (GetCharts / SetCharts, UltraCanvasSpreadsheetChart.h)
- **1.4.0** GetColumnDefinitions / GetRowDefinitions: the sized and hidden columns and rows, for the .xlsx / .ods writers
- **1.3.0** PasteCells pastes formulas (PasteType All), their references moved from where they were copied
- **1.2.0** inserting / deleting rows and columns moves the references in formulas (MoveFormulaReferencesForRowsColumns)
- **1.1.0** GetEffectiveValidation; SetCellValueFromString (a typed entry, notified)
- **1.0.1** ValidateCell falls back to the cell's own rule
- **1.0.0**
