- **Spreadsheet: every calculation checked against LibreOffice**, and against
  Excel's rules where the two differ. 5,600 formulas over all functions and operators, with the results they must
  have, are a test now (`SpreadsheetFormulaReferenceTest`,
  `scripts/make_formula_reference.py`), and what is calculated outside
  formulas is another (`SpreadsheetCalculationTest`). What was wrong:
- **Spreadsheet formulas: one set of rules for what counts as a number.** A
  number, percentage, amount or date in a text is read by every function and
  operator the same way; texts and TRUE in a range are passed over by sums and
  averages; numbers, texts and truth values compare in Excel's order; the
  first error is the result. Criteria of `COUNTIF`, `SUMIF` and their kin,
  `MATCH` and the lookups follow Excel's.
- **Spreadsheet formulas: no rounding noise.** Sums, averages and deviations
  are exact to the last digit, `=0.1+0.2-0.3` is 0, `=ROUND(2.675,2)` is 2.68
  and `=INT(4.35*100)` is 435.
- **Spreadsheet formulas: a formula is read as a whole or not at all.**
  `=A1A2`, `=SUM(A1:A)` or `=1.2.3` gave the result of a part of them; they
  are `#NAME?`. `A:A`, `1:3` and `Sheet1!A1` are read, `CEILING.MATH` and
  `FLOOR.MATH` are new.
- **Spreadsheet: sorting keeps formulas right.** A formula's relative
  references move with its row, so `=D3/C3` still gives its own row's result;
  the warning comes only for formulas that read other rows. Errors sort after
  everything else, also those a formula gives.
- **Spreadsheet: `SUBTOTAL` follows filters and hidden rows**, and tells a row
  hidden by hand from one hidden by the filter. Filters compare numbers with
  numbers only and texts without regard to case; above and below the average
  and the largest and smallest numbers work. A filter covers the selected
  block, so a total under the list stays.
- **Spreadsheet: conditional formats, the fill handle and pivot tables** compare
  and add as formulas do: duplicates by value, `0.1, 0.2` filled on as exactly
  `0.3`, dates month by month, `Item 007`; a pivot's deviations are right for
  large numbers, an error in its source shows, `East` and `east` are one item.
- **Spreadsheet files: values that came out wrong.** An `.xlsx` that shares one
  formula between cells kept it in the first cell only; dates of a workbook
  counting from 1904 were four years early; errors were texts; dates lost their
  time of day and times over 24 hours their days. An `.ods` keeps the brackets a
  formula needs, whole columns, and the settings that make LibreOffice
  calculate the same results.
- **`FormulaSum`, `FormulaTextNumber`, `CompareFormulaValues`** and the other
  shared rules are public in `UltraCanvasSpreadsheetFormulaValues.h`;
  `SpreadsheetCell::HasError` is also true for a formula whose result is an
  error, `TryGetNumber` gives an amount of money.
