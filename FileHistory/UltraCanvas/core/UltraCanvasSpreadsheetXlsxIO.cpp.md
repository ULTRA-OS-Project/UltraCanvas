# UltraCanvas/core/UltraCanvasSpreadsheetXlsxIO.cpp

- **1.9.0** (2026-12-22) the formulas cells share (filled down in Excel) read in every cell, not the first only; errors read as errors; dates from 1904 and ISO dates; times over 24 hours; a formula nobody can read is written as text, since Excel refuses a file with one
- **1.8.0** number formats read with their decimals, thousands, currency and red negatives, or kept as their code, and written back (custom codes, [Red], any count of decimals, date patterns); a cell whose style is only its number format keeps it when read; the default column width (sheetFormatPr) written
- **1.7.0** array formulas: <f t="array" ref>, dynamic ones with cm and xl/metadata.xml (XLDAPR) read and written; a plain formula is read as one value; a formula's text, Boolean or error result is written with its type
- **1.6.0** conditional formats (conditionalFormatting, dxfs), data validations (dataValidations), hyperlinks (with their relationships) and comments (the comments part and the legacy VML drawing Excel shows them with) read and written; one relationships part per sheet for its links, comments and charts
- **1.6.0** pivot tables: their cache definitions, records and table parts read and written (UltraCanvasSpreadsheetPivotIO.cpp)
- **1.5.0** charts: a sheet's drawing with its charts read and written (UltraCanvasSpreadsheetChartIO.cpp)
- **1.4.0** a cell's number is written to read back exactly (it kept six significant digits)
- **1.3.0** keeps what a sheet holds beyond its cells: frozen panes (sheetViews), hidden rows and columns, named ranges of the workbook and of each sheet (definedNames), the auto-filter (autoFilter, _xlnm._FilterDatabase, value filters), and the print area and print settings (_xlnm.Print_Area, _xlnm.Print_Titles, printOptions, pageMargins, pageSetup, headerFooter, rowBreaks / colBreaks); worksheet numbers written dot-decimal
- **1.2.0**
