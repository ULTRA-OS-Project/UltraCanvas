# UltraCanvas/core/UltraCanvasSpreadsheetSheet.cpp

- **1.9.0** (2026-12-28) pictures: cloned with the sheet, moved with inserted / deleted rows and columns, their size kept when unsized columns are fitted under them
- **1.8.0** checked against LibreOffice and Excel: Sort moves references with their formulas; filters and conditional formats compare numbers as formulas do; AutoFill without rounding noise, uneven series along their trend, months by the calendar; A:C and 1:3 in moved and copied formulas; a sheet called Q1 is not taken for a cell; filters above / below the average and by the largest or smallest numbers (they left every row)
- **1.7.1** CheckSheetName's messages through Tr
- **1.7.0** pivot tables: cloned with the sheet
- **1.6.0** conditional formats evaluated for drawing (GetConditionalFormatting: formula rules, colour scales, data bars, top / average / duplicates); Custom validation rules and lists taken from cells
- **1.5.0** charts: cloned with the sheet, moved with inserted / deleted rows and columns
- **1.4.0** PasteCells pastes formulas with their references moved from where they were copied; a values paste of a formula cell is its result
- **1.3.0** inserting / deleting rows and columns rewrites the formulas' references
- **1.2.0** GetEffectiveValidation, DataValidationListItems
- **1.1.0** data validation: one checker (CheckDataValidation) for range and cell rules; text is not a number, unreadable bounds fail, Date/Time bounds as YYYY-MM-DD / HH:MM
- **1.0.0**
