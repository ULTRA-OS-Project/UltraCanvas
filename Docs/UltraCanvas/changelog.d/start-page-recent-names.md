- **A recent file's name on the start page was cut off, and its size was not the theme's.**
  `UltraCanvasStartPage::SetRecentTiles` gave the name under each picture a
  box 40 px tall and a 12 pt font of its own: a name of more than two lines
  lost the rest, and where the font's lines are taller than 20 px (Segoe UI
  on Windows, any larger text size) the second line was cut in half as well.
  The name is now in the theme's body font, which it follows, and shown
  whole at any length: wrapped onto as many lines as it has - inside a word
  too long for one, without a hyphen the name does not have - with every
  tile of a row as tall as the row's longest name needs. The page measures
  the names when the tiles are made (on a surface of its own, so
  `PreferredHeight()` is right before the page is in a window) and again
  when the theme changes, moving the parts under the tiles by the
  difference. The scrolled box (`visibleRows`) counts the rows at their own
  heights. The gap between picture and name is the card's (8 px; the page
  counted 6).
- **`UltraCanvasLabel::SetInsertHyphens` / `LabelStyle::insertHyphens`,
  `TextLayoutKey::insertHyphens`.** A word broken across lines gets a hyphen
  at the break; `false` leaves the text as written - a file name, a code, an
  address.
