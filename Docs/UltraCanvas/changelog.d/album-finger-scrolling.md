- **A finger's drag scrolls `UltraCanvasAlbum`.** The album keeps its own
  scroll position, so the application's finger-drag scrolling found nothing to
  move and a phone could scroll the grid only by its 6-pixel scrollbar. It now
  answers `CanScrollByTouch` / `ScrollByTouch` along its own axis (down for the
  grids, across for the filmstrip), flings on a fast release, and claims a drag
  that starts on its scrollbar, or on a tile in an edit mode, for the thumb and
  the reorder (`ClaimsTouchDrag`). `GetScrollPosition()` reads where it is
  scrolled to. `AlbumTouchScrollTest` drives it with finger events.
