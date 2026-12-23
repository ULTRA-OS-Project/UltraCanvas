- **The spinner can be an editable combo box.** `SpinnerLayout::DropdownRight`
  is a field to type in with one arrow that opens the list of values,
  `SetDropdownValues` says which values the list offers (instead of the
  min / max / step grid), and `SetUpdateWhileTyping` applies a value with every
  key rather than on Return; Escape goes back to the value before the typing.
  Alt+Down opens the list, and Up, Down and Return go through it. ArtCreator's
  line width is the first to use it.
  - A double click types into a numeric spinner whose click opens the list
    (`SetDropdownEnabled`), as its documentation said; it did nothing.
  - While a spinner's list was open, Up and Down stepped the value behind it.
    They move through the list now, and Return chooses.
