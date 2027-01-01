# UltraCanvas/core/UltraCanvasSpreadsheetFileIO.cpp

- **1.11.0** (2026-12-28) .ods: the sheet's pictures read and written (Pictures/, the manifest)
- **1.10.0** .ods: dates with their time of day, times over 24 hours, formulas' date, time and error results, error cells, whole columns and rows, a quote in a formula's text; a formula not calculated since it was read is written as ODF too; the settings of the calculation (texts without regard to case, wildcards in criteria)
- **1.9.0** a number format's code is written and read (uc:format-code beside the ODF elements); red negatives
- **1.8.1** a decrypted .ods package is read through UCZipReadMemory: miniz's own in-memory callback adds an offset from a damaged directory to the buffer unchecked
- **1.8.0** .ods keeps pivot tables: table:data-pilot-tables read and written (UltraCanvasSpreadsheetPivotIO.cpp)
- **1.7.0** .ods array formulas: table:number-matrix-*-spanned read (a fixed array) and written (a fixed array or a spill as it stands), A1# written as its block, inline arrays, COM.MICROSOFT. function names; a plain formula is read as one value; numbers in formulas are written to read back exactly
- **1.6.0** templates: .ots read and written as an .ods (its template media type), .xltx as an .xlsx, .xltm read
- **1.5.0** .ods keeps conditional formats (calcext:conditional-formats, their cell styles in styles.xml), validations (table:content-validations), comments (office:annotation) and links (text:a); a cell with only a note or a validation is written
- **1.4.0** .ods keeps a sheet's charts: draw:frame objects in table:shapes, read from cells too (UltraCanvasSpreadsheetChartIO.cpp)
- **1.3.0** a cell's number is written to read back exactly (it kept six significant digits)
- **1.2.0** .ods keeps what a sheet holds beyond its cells: frozen panes (settings.xml), hidden rows and columns (table:visibility), named ranges of the workbook and of each sheet (table:named-expressions), the auto-filter (table:database-range with filter buttons, value filters), the print area (table:print-ranges), print titles (header rows and columns), page breaks and the page layout, header and footer (styles.xml); merged cells written with covered cells and read with an empty first cell; content.xml numbers dot-decimal, and its "of:" formula namespace declared (LibreOffice read every formula as an error without it)
- **1.1.0** a password-protected .ods opened with its password (UltraCanvasOdfEncryption.h)
- **1.0.3** CSV rows through CSVFormatRecord (UltraCanvasCSVImport.h); with "quote all fields" an empty cell is written "" as every other field is
- **1.0.2**
