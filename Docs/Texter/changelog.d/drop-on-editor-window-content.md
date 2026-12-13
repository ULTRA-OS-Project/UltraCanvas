- **A tab dropped on another editor window is found by that window's
  content.** The window under the drop was looked for from the corner of
  its frame with the size of its content, so the strip of the title bar
  counted as the editor and the same strip at the bottom did not - on
  Windows and macOS always, on Linux since the framework reports the
  frame's corner there too. It is measured from the content's corner now.
- **At a display scale above 100 % a dropped tab reaches the window under
  it.** The drop point arrived in the dragging window's logical units and
  was compared with the other windows' corners in the screen's pixels, so
  on Linux (X11) and Windows at 150 % or 200 % the tab missed the window it
  was dropped on and a new window was made instead. The point is turned
  into the screen's own units first.
- **A tab dropped on no window opens its new window at the drop point.**
  The new window appeared wherever the system puts a new window; its
  frame's corner is now where the tab was let go (the window manager may
  still shift it to keep it on the screen).
- **A tab dragged out and let go over its own window stays in it.** It
  opened a new window even when it was dropped on the editor it came from;
  it now keeps its place in the tab bar. Dropped on the window's title bar
  or beside the window it still opens a new window.
