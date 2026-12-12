- **`UltraCanvasTreeView::ScrollTo` reaches a row that came on show since the
  last frame.** The scroll range was the one the last frame measured, so a
  row under a parent just opened through `TreeNode::Expand()` - which, unlike
  `ExpandNode`, measures nothing - was stopped short of at the old end of the
  list. `ScrollTo` measures the rows first. UltraFiler's folder tree opens
  its branches that way when it follows the folder display. Tested by
  `TreeViewRebuildScrollTest`.
