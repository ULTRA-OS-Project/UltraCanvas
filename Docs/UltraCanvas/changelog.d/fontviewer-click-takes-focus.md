- **A click on `UltraCanvasFontViewer`'s glyph grid left the keyboard focus
  where it was.** The press selected the glyph, but the arrows, Page Up /
  Page Down, Home / End and a host's own keys still went to whatever had the
  focus before, so the grid could not be driven from the keyboard until it
  was tabbed to. A press anywhere in the grid (on a cell, between two, or past
  the last glyph) now takes the focus, as a list view's does. A press on the
  control bar or the info bar is unchanged. New window test
  `FontViewerFocusTest`.
