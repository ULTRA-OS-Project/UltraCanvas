- **`UltraCanvasToolbar::SetItemBadgeGrowInward`: a bar's count badges stay
  inside the bar.** An item badge wider than a round one - "99+", "100",
  "DEU" - is centred on its item's corner, so half of the extra width hangs
  over the item's edge, and on a bar along the edge of the screen that half
  was cut off. A host could set `UltraCanvasBadge::SetGrowInward` on each
  badge it got back from `SetItemBadge`, and forgot it for every count that
  only sometimes grows wide. `SetItemBadgeGrowInward(true)` on the bar sets
  it for all of the bar's badges, the ones it has and the ones set later;
  `GetItemBadgeGrowInward` reads it. Off by default: nothing changes for a
  bar that does not ask.
