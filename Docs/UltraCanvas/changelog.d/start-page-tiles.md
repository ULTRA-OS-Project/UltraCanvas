- **Start pages with tiles.** `UltraCanvasStartPage` can put its title and
  hint in a column of their own at the left of a wide page (the
  constructor's `sideWidth`), with every other part beside them from the
  top. `SetRecentTiles` shows the files opened last as tiles: a picture of
  each, drawn by the file preview providers one per tick after the page
  shows, with its name under it. `AddTiles` shows a choice as tiles, an
  icon above each text. `AddActionBeside` puts a second button at the right
  of the action, and `SetRecentTiles`' `visibleRows` puts more rows than
  that in a box with a scrollbar.
