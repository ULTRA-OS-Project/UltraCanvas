- **`UltraCanvasTreeView::SetNodeVisible`: show or hide a node and keep the
  scrollbar right.** Setting `node->data.visible` by hand changes what is
  drawn but not the scroll range, so the scrollbar stayed sized for the rows
  there were before. `SetNodeVisible(node, visible)` sets the flag, measures
  the rows again, drops a hover or drop target inside a hidden subtree and
  repaints.
- **`MenuItemData::closesMenu`: a tick that closes the menu.** A Checkbox or
  Radio entry leaves the menu open once toggled, so several can be set in one
  visit; with `closesMenu` set it closes the menu like an Action - for a tick
  that is the only choice the menu offers.
