# UltraCanvas/include/UltraCanvasSpreadsheetCell.h

- **1.8.0** (2026-12-22) TryGetNumber gives an amount of money too; CompareValue as formulas compare: numbers, texts, TRUE and FALSE, errors, empty cells last in either direction; HasError also for the result of a formula
- **1.7.0** a typed amount of money ("-1481.11 €", "$1,234.50", "CHF 1'250.-") is a number in a currency format, not text (SetValueFromString; SetTypedNumber); custom format codes (UltraCanvasSpreadsheetNumberFormat.h, GetFormatColor); GetEditText: a number in full for the editor, so editing a rounded cell does not round its value
- **1.6.0** array formulas: FormulaArrayMode (Spilling / SingleValue / FixedRange), the anchor's extent and #SPILL! state, spilled values (SetSpilledValue, IsSpilledValue, GetSpillAnchor); every setter makes a spilled cell ordinary again
- **1.5.0** ReadDataValidationBound (the .xlsx / .ods writers); Custom rules are evaluated by SpreadsheetSheet::ValidateCell
- **1.4.0** a typed "nan", "inf" or "0x10" is text, not a number
- **1.3.0** a typed "45%" is the percentage 0.45 (it was text); a percentage under General shows as one
- **1.2.0** DataValidationListItems
- **1.1.0** ValidateValue checks the cell's rule (it accepted everything); CheckDataValidation
- **1.0.1** default bodies mark unused parameters (void): no -Wunused-parameter
- **1.0.0**
