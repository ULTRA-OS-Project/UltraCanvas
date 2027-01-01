# UltraCanvas/core/UltraCanvasSpreadsheetFormula.cpp

- **1.5.0** (2026-12-22) ROW, COLUMN, OFFSET, INDIRECT: an expression's cells as a result (EvaluateReference), of which OFFSET(A1,{0;1},0) gives several; A1:INDEX(A:A,9)
- **1.4.0** every operator checked against LibreOffice and Excel: 2^3^2 is 64; a text that is no number is #VALUE! in a calculation; comparison across types and to 15 digits; a result too large is #NUM!; =A1 of an empty cell is 0; IF, IFERROR, IFS, SWITCH and CHOOSE evaluate only what they give; an old file's formula intersects a range inside a function's argument too; whole columns and rows, read as far as cells are in use
- **1.3.0** arrays and spills: array constants, element-wise operators and functions, A1#, @, LET / LAMBDA, omitted arguments; spills (#SPILL!) and fixed array formulas
- **1.2.0** Recalculate follows changes to every formula that reads them, through chains and across sheets (it recalculated only formulas already marked dirty)
- **1.1.0**
