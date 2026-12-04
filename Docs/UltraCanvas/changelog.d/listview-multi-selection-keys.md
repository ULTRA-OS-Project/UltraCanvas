- **`UltraCanvasListView`: a multi-selection from the keyboard, and the scroll
  position from code.** With a `UltraCanvasMultiSelection`, Shift with Up,
  Down, Page Up, Page Down, Home or End now extends the selected range from
  its anchor, and Ctrl+A (Cmd+A) selects every row; before, the keyboard could
  only move a single selection, so several rows could be chosen with the
  mouse alone. A second Shift+click moves the end of the range and leaves its
  start where it was (`UltraCanvasMultiSelection::GetAnchorRow`) - it used to
  start the new range at the previous Shift+click's target.
  `GetVerticalScrollOffset` / `SetVerticalScrollOffset` read and set where the
  rows are scrolled to, for a host that changes rows above the ones in view
  and puts the same rows back under the reader's eyes (UltraMail's message
  list on every mail check). Doc: `UltraCanvasListViewExamples.md`.
