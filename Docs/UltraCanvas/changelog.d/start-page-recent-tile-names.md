- **Start page: a name of the application's under a recent tile.**
  `UltraCanvasStartPage::SetRecentTiles` takes a `StartPageRecentTiles` with
  every choice in one place: how many, how many to a row, the icon, the rows
  seen before a scrollbar, and `nameFor`, the name under each tile. Without
  it, a tile shows the file's name without its extension. UltraFIBU uses it
  to tell two `buch.db` apart by their folders.
