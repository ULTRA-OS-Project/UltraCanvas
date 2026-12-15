- **A dropdown's items can be pictures.** `DropdownItem::picture` is an image
  made in memory (`UCImage::FromRgba` of a rendered sample) drawn where the
  icon is, on the button and in the rows; `DropdownStyle::iconWidth` makes the
  icon box as wide as the sample needs (0, the default, keeps the square of
  `iconSize`), and `DropdownStyle::listShowsText = false` shows the rows as
  their pictures alone, as `buttonShowsText = false` already does for the
  button. Until now an item's icon was a square file on disk, so a choice
  that is better seen than named - a line with its arrowhead, a dash pattern,
  a colour run - could only be named. The text still names the item to a
  screen reader and to type-ahead. ArtCreator's line, bevel and colour lists
  are the first users. `DropdownFitWidthTest` covers the width, the drawing in
  the wide box and the mask.
