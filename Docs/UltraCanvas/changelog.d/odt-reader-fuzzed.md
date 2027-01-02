- **Damaged OpenDocument files no longer crash or stall the program that opens
  them.** The reader of .odt and .ott is now fuzzed like those of .docx and
  .doc: fed damaged files by the hundred thousand, and a few thousand in every
  build. What that found, and what reading on from there found, is fixed.
  - **Charts in .odt, .ods and .odp files:** a cell in row 0 was read from
    outside the table, and a range of twenty characters could ask for
    gigabytes. A scatter chart's axis that begins at a very large number never
    ended; that one a .docx file could bring too.
  - **.odt:** one element could ask for two thousand million spaces, and a
    list level for as many parts of a number. Very long link targets, fonts or
    style names that many parts of the document have a copy of filled the
    memory. Text boxes, notes and sections deep inside one another overflowed
    the stack.
  - **Long documents open faster:** a list of 60,000 items or as many tracked
    changes took more than six seconds, and takes under half a second now
    (long lists and very long formulas in .docx as well).
  - Documents read as before. The limits are far past what Writer and Word
    write: ten list levels, 64 tab stops to a paragraph, 65535 spaces from one
    element, 16 text boxes or notes inside one another.
- **Fixed:** in an .odt, a page number or another field inside hidden text
  turned the text before it into that field.
- **For code:** `RichListNumbering::Apply` states an item's number at least
  once in a thousand items, so `RichDocOrderedItemNumber` never counts back
  further in a list a reader has numbered. `UCRichDocument::ChartAsShapes`
  draws at most 20,000 shapes.
- **For tests:** `OdtReaderFuzz` in `Tests/Fuzz`.
