- **The Filer reads an entry's date and read-only flag through the wide
  Windows call.** `StatEntryForPath` - which reads the entries of a search
  or `ShowFileList`, the two sides of the paste and rename conflict
  questions, and now the rows of a delete question - asked `stat()` with
  the UTF-8 path, which Windows reads in the ANSI code page: a Thai, CJK or
  emoji name came back with no date and never read-only. It
  asks `GetFileAttributesExW` with the wide path now, as the folder listing
  does (the two share `FileTimeToTimeT`). **FilerNameEncodingTest** lists
  Thai, Chinese and emoji names through `ShowFileList` and checks each has
  its date and type, and that a read-only one says so.
- **A delete from the folder tree lists its entries as the display does.**
  Entries handed in by their path alone (`ConfirmDeletePaths`) are read
  before the question lists them (`ReadForDisplay`), so their rows have the
  type icon and the date - they were grey and undated.
- **The Modified column of an operation dialog's list is as wide as its
  dates.** It was a fixed 130 px, which cut an English date off at the
  minutes ("12/14/2026 4:05 …") while the list had room to spare at the
  right. The dates are measured in the row font, and the name column takes
  what the other columns leave of the list. **FilerDeleteDialogTest** checks
  the columns fill the list, and now waits for a permanent delete to finish
  before going on, where it had left the operation open when its window
  was torn down.
