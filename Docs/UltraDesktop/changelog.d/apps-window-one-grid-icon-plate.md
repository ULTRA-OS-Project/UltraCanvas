- **The Apps window's icons stand in one grid.** In a category split into
  its sub-categories each sub-category was as wide as its own content - at
  least 140 px, for its heading - and 12 px from the next, so the icons of
  one line stood between those of the line above: *Calendar*, *Databases*
  and *Finance* at one set of places, *Planning* and *Presentations* under
  them at another. A sub-category now takes the columns of one grid its
  tiles stand in, and the next one beside it starts on a column again
  (`UltraDesktopAppStarter::AddSections`, `TileGrid`). Its heading has those
  columns and the gap after them; a longer one ends in "…" as before, and
  its tooltip now has it whole.
  - The group boxes share their columns across the window: a box across it
    (*Recently used apps*, the *ULTRA OS app suite*) holds twice the columns
    of one of two side by side, at the same places, so an icon up there
    stands over the icons of the two boxes under it. Between two tiles is
    what lies between the last tile of the left box and the first of the
    right one, and the tiles take the width that leaves (104 px at least),
    so a box is filled to its right edge rather than ending in a strip too
    narrow for one more tile.
  - The group boxes' tiles follow the window's width, so any change of it
    lays them out again; the cards' still only when a line holds another
    number of tiles.
  - The width of a line was reckoned 16 px too wide - the scrolling area's
    own scrollbar track was not counted - so a line could be given one tile
    more than it held, which then went to the next line. It is counted now
    (`PageWidthOf`).
  - The cards and the group boxes reach to the scrollbar. Each kept 16 px
    free at its right "for the scrollbar", which the scrolling area already
    keeps clear of them itself, so a strip of nothing as wide as a second
    scrollbar stood beside the first. They stop 6 px short of it now, enough
    for their own right edge to show (`kScrollbarGap`), and a line has the
    10 px more.
- **The plate behind an icon is a choice, and off to begin with.** Each icon
  stood on a light rounded square - white in the light look. It stands
  alone now unless *App icons: On a background plate* is ticked in
  UOS-Settings > Launcher > Display (`appsIconPlate` in the desktop's
  settings, `Hooks::iconPlate`). The icon is in the same place either way.
- **What UOS-Settings changes about the Apps window reaches a running
  desktop.** The desktop took the taskbar, the wallpaper, the widgets and
  the rest from the settings file within a second, but not the Apps
  window's display, its *Sub-categories* or *Recent shows*: it kept its own
  and wrote them back over the choice with its next save, so the three
  fields only worked while no desktop ran. They, and the plate, are taken
  over now, and an open Apps window is built again with them
  (`UltraDesktopWindow::CheckSettingsFile`, `UltraDesktopAppStarter::
  SetOptions`).
