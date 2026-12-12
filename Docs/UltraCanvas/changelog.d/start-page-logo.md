- **`UltraCanvasStartPage::SetLogo`: the application's logo above the title.**
  `SetLogo(imagePath, size = 64)` puts an SVG or an image in a square at the
  margin and moves the title and the hint down by it - on a page with a side
  column only those two, on a page without one every part added so far. The
  image is fitted whole, carries the title as its accessible name (a later
  `SetTitle` renames it), a second call replaces it, and an empty path - or
  one with no file at it - takes it away, the title back at the top. UltraOffice's Start tab is the first user. `StartPageTest` covers
  both layouts.
