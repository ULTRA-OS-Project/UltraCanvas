- **Every screen has its own bars.** Until now the taskbar and the toolbar
  were on the main monitor only, and the others showed the wallpaper. Each
  screen now has its own layout, and its taskbar and toolbar are shown or not
  and lie on any of the four edges (`screens`, `taskbarShown`,
  `toolbarShown`, `toolbarEdge`, and `right` for `taskbarEdge` and `--edge`).
  All bars show the same applications, badges and icons; what is clicked
  opens on the screen it was clicked on. *Desktop layout* and *Taskbar
  position* on the right-click menus change the screen they are opened on.
  A screen that is not chosen shows the wallpaper alone, as before.
- **The application used last is first on the taskbar**: on top of a vertical
  bar, on the right of a horizontal one, or at the other end
  (`appOrderVertical`, `appOrderHorizontal`). The buttons keep their places
  while the pointer is on them. With `appOrder` `manual` they stay where they
  are dragged, as before.
- The panel layout can be on the right edge, and the dock layout without its
  dock or without its strip.
- *Taskbar position* on the settings button's menu is offered only where the
  taskbar has an edge to choose, as on the other menus.
- After the bars were rebuilt with many running applications, their buttons
  kept the size of the bar before until the next window opened or closed.
