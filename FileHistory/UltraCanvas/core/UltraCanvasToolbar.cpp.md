# UltraCanvas/core/UltraCanvasToolbar.cpp

- **1.15.1** (2026-12-27) 2026-12-27 - an item (or its badge) removed while it is in the overflow menu leaves the menu's list too: the next layout read it after it was gone
- **1.15.0** 2026-12-15 - SetItemBadgeGrowInward: the bar's item badges grow inward
- **1.14.0** 2026-12-13 - an item reorder whose release went to another window ends at the next move with no button held, or the next press: the item no longer follows the pointer, and the bar's clicks are no longer swallowed
- **1.13.0** 2026-12-05 - ApplyTheme puts the theme over each button's face, pressed fill and border before the appearance: they kept the theme the button was built under
- **1.10.1** a re-styling (SetAppearance, ApplyTheme, SetOrientation) keeps each button's useIconAsMask - an application's icon no longer turns into a black silhouette - and an icon size the host set; buttons still at the toolbar's size follow it
- **1.12.0** RefreshCommandStates presses a folded group of check commands on the checked one
- **1.11.0** SetOnContextMenu (a right click, watched at the window)
- **1.10.0** AddWidget, RefreshCommandStates
- **1.9.0** groupSpacing sets a separator's margins; ToolbarOverflowMode::Menu (Arrange takes what does not fit off the end, behind a chevron button)
- **1.8.1** a label is as wide as its text; a dropdown button shows its initial text (it opened empty)
- **1.8.0** ToolbarAppearance::FromTheme
- **1.7.1** buttons draw their icons at the size ToolbarAppearance::iconSize names (IconPixelSize), not at 20 px whatever it said
- **1.7.0** AddToolGroup
- **1.6.1** a movable bar is dragged by its own surface only, in window coordinates, with the mouse captured, and stays where it is dropped (its CSS position moves, not just its bounds)
- **1.6.0**
