- **Spreadsheet: `ROW`, `COLUMN`, `OFFSET` and `INDIRECT`**, which showed
  `#NAME?`. `OFFSET` and `INDIRECT` give cells to every function that reads a
  range, follow the cells they end up reading, and take arrays
  (`SUBTOTAL(103,OFFSET(...))` over a filtered list); `INDIRECT` reads other
  sheets, named ranges and R1C1 notation. `ROW()` works in conditional formats:
  `=MOD(ROW(),2)=0` colours every second row.
- **Spreadsheet formulas: the cells between two references, one of them
  calculated**: `=SUM(B2:OFFSET(B10,-1,0))`, `=SUM(A1:INDEX(A:A,9))`. An `.xls`
  file's formulas with such a range, or with an argument left out, are read as
  formulas; only their last results were.
- **Spreadsheet: `=A:A` below row 1 is `#SPILL!`**, as in Excel. It spilled the
  part of the column in use, which made that part longer with each calculation.
