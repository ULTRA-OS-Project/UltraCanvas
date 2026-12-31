# UltraCanvas/include/UltraCanvasSpreadsheetTypes.h

- **1.5.0** (2026-12-28) UndoActionType::PictureChange: a picture inserted, changed, moved or removed
- **1.4.1** DateTimeValue::FromDate takes months below 1 and above 12 (DATE(2024,14,1))
- **1.4.0** NumberFormat::useFormatCode / UsesFormatCode: a format written by its code (UltraCanvasSpreadsheetNumberFormat.h); a new sheet's columns are as wide as LibreOffice's (DefaultColumnWidth 85, Excel's 64 stays ExcelColumnWidth)
- **1.3.1** UndoActionType::RulesChange: conditional formats and validation rules changed
- **1.3.0** conditional formats: ConditionalThreshold (colour scale and data bar points), Top10 / AboveAverage settings, ApplyConditionalStyle (what a rule's style sets); IsRangeListSource (a list rule taken from cells)
- **1.2.0** UndoActionType::ChartChange: a chart inserted, changed, moved or removed
- **1.1.0** PrintSettings: the rows and columns repeated on every printed page (repeatRowsFirst / Last, repeatColumnsFirst / Last), kept by .xlsx and .ods
- **1.0.0**
