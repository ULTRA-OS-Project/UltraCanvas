- **`UltraCanvasTreeView::SetNodeVisible`: show or hide a node and keep the
  scrollbar right.** Setting `node->data.visible` by hand changes what is
  drawn but not the scroll range, so the scrollbar stayed sized for the rows
  there were before. `SetNodeVisible(node, visible)` sets the flag, measures
  the rows again, drops a hover or drop target inside a hidden subtree and
  repaints.
