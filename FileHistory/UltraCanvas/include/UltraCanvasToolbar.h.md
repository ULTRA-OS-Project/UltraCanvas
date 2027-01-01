# UltraCanvas/include/UltraCanvasToolbar.h

- **1.18.1** (2026-12-13) 2026-12-27 - removing an item that is in the overflow menu takes it off the menu's list
- **1.18.0** 2026-12-15 - SetItemBadgeGrowInward: every item badge of the bar grows towards its item's middle when it is wider than tall ("99+", "100"), so a count on a bar at the screen's edge is not cut off
- **1.17.0** 2026-12-13 - an item reorder ends when its press ended elsewhere (a move with no button held, a new press): an item no longer sticks to the pointer
- **1.16.0** 2026-12-05 - a theme change re-styles the buttons' faces, pressed fills and borders too: the toolbar's own SetStyle on them stops their following, and after a switch from dark to light they kept a dark face under dark text
- **1.10.1** re-applying the appearance keeps a button's useIconAsMask (an icon in its own colours stays so) and an icon size the host set itself
- **1.16.0** GetOverflowMode
- **1.15.1** a dragged item is placed by where the items are drawn, not by where they are in the list: a move changes the list at once and the rectangles only at the next layout, so two drag steps inside one frame put the item back where it started and the drop reordered nothing (ItemAtLocal / ItemSlotAtLocal)
- **1.15.0** the SetAppearance rule and the constructor tail of a bar that follows by default
- **1.14.0** RefreshCommandStates: a folded group of check commands shows the checked one, pressed
- **1.13.0** SetOnContextMenu: a right click on the bar or an item, with the item's id
- **1.12.0** AddWidget; SetCommandRegistry / RefreshCommandStates for a bar built from commands (MaterializeToolbar)
- **1.11.0** groupSpacing is the gap across a separator (it was never read); ToolbarOverflowMode::Menu works (it did nothing): the items past the end go into a menu behind a chevron button
- **1.10.0** ToolbarAppearance::FromTheme, ApplyTheme
- **1.9.0** ToolbarAppearance::IconPixelSize(); buttons use it
- **1.8.0** AddToolGroup: several tools sharing one slot, with a fold-out bar
- **1.7.0**
