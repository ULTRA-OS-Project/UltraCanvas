# UltraCanvas/core/UltraCanvasSpreadsheetFormulaFunctions.cpp

- **1.3.0** (2026-12-22) ROW, COLUMN, OFFSET, INDIRECT (worked out by the evaluator, which knows the cells)
- **1.2.0** all functions in this file, on one set of conversion rules (UltraCanvasSpreadsheetFormulaValues.h): an error or a text that is no number in an argument is the result, dates and percentages are read from text, criteria too; ATAN2's arguments were swapped, TEXT ignored its format, TODAY and NOW gave UTC; ROUND, INT, MOD without binary rounding noise; SUBTOTAL leaves out hidden and filtered rows and other subtotals; INDEX gives whole rows and columns
- **1.1.0** FILTER, SORT, SORTBY, UNIQUE, SEQUENCE, RANDARRAY, TRANSPOSE, XMATCH, LET, LAMBDA, MAP, BYROW, BYCOL, REDUCE, SCAN, MAKEARRAY; XLOOKUP returns rows / columns, takes match and search modes; NPER, RATE, IPMT, PPMT, CUMIPMT, CUMPRINC, IRR, XIRR, XNPV, MIRR, SLN, SYD, DB, DDB, VDB, EFFECT, NOMINAL; ApplyArrayBehaviour
- **1.0.0**
