- **Colours an application sets by hand follow a change of look
  (`UltraCanvasThemeFollow.h`).** An element that follows the theme takes its
  own style from it, but not what an application put on it from its design -
  a card's fill, a surface's border, a caption in the danger colour, a button
  style of its own: those stayed as they were when the look changed, a white
  card on a dark window. `UltraCanvasThemeFollow::Fill`, `Ink` and `Frame`
  (a theme role, or a function of the application's that returns a colour)
  and `Style(element, slot, apply)` set the colour at once and again after
  every `UltraCanvasTheme::SetCurrent`, after the application's own walk of
  its windows; an entry ends with its element. UltraPaint, UltraStoreAdmin
  and UltraAIServerAdmin get their dark look through it. Covered by
  `UltraCanvasThemeTest`; see *Colours set by hand that follow the look* in
  `Docs/UltraCanvas/UltraCanvasTheme.md`.
- **`UltraCanvasSidebarNavigation`: line icons show on a dark look.** An icon
  was always drawn as the picture it is, so a set of black line icons
  vanished on a dark column. `SetIconsAsMask(true)`
  (`SidebarStyle::iconsAsMask`) draws every icon as a mask in its item's text
  colour; `SetItemIconInOwnColors(id, true)` (`SidebarItem::iconInOwnColors`)
  keeps a coloured icon among them as it is. Off by default.
- **Charts: the title, the axes and their labels are no longer fixed black.**
  `UltraCanvasChartElementBase` gains `SetAxisColor` (the title, the axes,
  the axis and value labels; black by default), `SetPlotBorderColor` and
  `SetValueLabelColor`, so a chart on a dark panel can be read. The defaults
  draw what was drawn before.
