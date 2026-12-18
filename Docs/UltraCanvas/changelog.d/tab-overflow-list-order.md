- **TabbedContainer: the overflow list can show the tabs in another order
  than the strip's.** `SetOverflowListOrder(OverflowListOrder)` orders the
  overflow button's plain list and its search popup as the tabs stand in
  the strip (`TabOrder`, the default and the old behaviour), with the tab
  used last first (`RecentFirst` - each `SetActiveTab` and `AddTab` stamps
  the tab's new `TabData::lastUsedSerial`), or by title (`Alphabetical`).
  `GetOverflowListIndices()` returns the visible tabs in that order.
