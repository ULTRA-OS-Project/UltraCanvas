- **A dialog keeps the width its row of buttons needs.** The footer is one
  row that does not wrap, and each button is as wide as its label, so five
  buttons - or four in German or Finnish - need more than the 500 or 600
  pixels a dialog is usually given. `ShowModal` already widened the dialog
  to the row, but the widening did not stick: `GetWidth()` follows
  `SetWindowSize()` only at the next render, so the height step that came
  after read the old width back and narrowed the dialog again, and the last
  buttons ran off its right edge. `AutoSizeToContent` now lays the dialog
  out at the width it chose, wraps the message there, and sets width and
  height in one resize; `DialogConfig::maxWidth`, when set, caps the
  widening. A caller gives the width the message reads well at and never
  estimates its labels. New window test `DialogFooterWidthTest` (Linux,
  virtual display) shows five German buttons at 520 and four Finnish ones
  at 460 and checks that every button lies inside the dialog.
