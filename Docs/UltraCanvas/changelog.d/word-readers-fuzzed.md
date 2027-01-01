- **Damaged Word files no longer crash or stall the program that opens them.**
  The readers of .docx and of the .doc of Word 97-2003 are now fuzzed: fed
  damaged files by the hundred thousand, and a few thousand in every build.
  What that found, and what reading on from there found, is fixed.
  - **.doc:** a page of formatting was read past the end of the file, and a
    file of 1 KB could ask for 34 GB. Groups inside groups, notes that share
    one text, styles based on one another by the thousand and fields inside
    fields each filled the memory, overflowed the stack or took seconds.
  - **.docx:** a list level or a column span of 2147483647 asked for gigabytes,
    as did a very long link or header that many parts of the document have a
    copy of. A text of a million spaces took seconds, and a hundred tables
    inside one another could overflow a thread's stack.
  - Documents read as before. The limits are far past what Word writes: nine
    list levels, 1024 columns to a cell, 8 KB for a link's target, 40 tables
    inside one another.
- **For code:** `BuildTableGrid` keeps a table's grid in proportion to its
  cells: one that claims a vast grid gets fewer columns, and `OriginOf` is
  false for a cell past them. `kRichTableMaxColumnSpan` is the widest span a
  reader takes from a file.
- **For tests:** `DocxReaderFuzz` and `DocReaderFuzz` in `Tests/Fuzz`, their
  seeds written as the file's parts one after the other (`FuzzParts.h`), so a
  mutation lands in the document and not in its zip.
