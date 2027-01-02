- **A file display removed from a window that stays open is no longer called.**
  Closed with its *Compress* / *Extract* dialog open, it left that dialog's key
  filter on the window, which called the freed display on the next key press;
  closed in the middle of a drag, it left the badge of the dragged file, which
  was drawn with the freed display on every frame. Both go with it now, and so
  does the mouse it held for the drag. Moved into another window, an open dialog
  has the keys of that window, not of the one it left.
- **An element's drag overlay goes when it leaves the window**
  (`UltraCanvasUIElement::SetWindow`), as its keyboard focus does: the file icon
  of the save dialog left its badge behind the same way.
