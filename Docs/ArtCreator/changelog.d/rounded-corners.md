- **Rounded corners for rectangles, polygons and stars.** The Rectangle and
  Quick Shape tools have a *Rounded corners* section: a button that switches rounded
  corners on (it stays pressed while they are) and the *Corner radius*, typed
  or stepped in the page's unit. Both apply to the shapes drawn next and, at
  once, to the selected rectangles, polygons and stars (one undo step; a
  held arrow is one step too). A selected one of those shows two round blue
  grips on the sides of its first corner, where the rounding starts:
  dragging a grip along its side rounds every corner of the shape, and the
  status bar shows the radius. Selecting a shape shows its radius in the
  section.
- A rounded polygon or star is a path of straight sides and circular
  corners, so every file format keeps it; ArtCreator reads the corners and
  the radius back from that path, so it can still be rounded more or less
  after it was saved and opened again - as can a rounded rectangle saved as
  XAR, and a plain polygon from any file.
