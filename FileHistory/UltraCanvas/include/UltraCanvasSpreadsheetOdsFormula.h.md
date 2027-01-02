# UltraCanvas/include/UltraCanvasSpreadsheetOdsFormula.h

- **1.2.0** $Sheet1.A1 is Sheet1.A1; a reference to deleted cells is #REF!; OpenDocument's CEILING and FLOOR are CEILING.MATH and FLOOR.MATH; RANK.EQ, STDEV.S and their like stored in Excel's namespace, without which LibreOffice does not know them
- **1.1.0** inline arrays ({1;2|3;4} <-> {1,2;3,4}), Excel's functions in their ODF namespace (COM.MICROSOFT.SEQUENCE, NativeFunctionToOds), _xlpm. names; text in quotes is copied as it is (a '[' or '.' in it was dropped)
- **1.0.0**
