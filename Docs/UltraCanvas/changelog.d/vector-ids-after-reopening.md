- **A new or copied vector shape no longer gets the Id of one already in the
  drawing.** `VectorEdit::GenerateId` counts from 1 in every run of a
  program, so a drawing saved and opened again held the next Ids already, and
  selection and undo could go to the wrong shape. `EnsureIds` now moves the
  count past the Ids of the document it is given, and `ReserveId` does so for
  a single one.
