- **`UltraCanvasWindowBase::RequestAttention(bool)`**: draws the person's eye
  to a window without taking the focus - a message came in, say. The taskbar
  button flashes and stays lit until the window is activated
  (`FlashWindowEx`) on Windows; the urgency hint and
  `_NET_WM_STATE_DEMANDS_ATTENTION` on X11; the Dock icon bounces on macOS.
  `false` ends it; nothing happens while the window is the active one.
- **`UltraCanvasWindowBase::SetBadgeCount(int)`**: a number on the window's
  taskbar button - a red disc as its overlay icon, `9+` above nine
  (`ITaskbarList3::SetOverlayIcon`) - on Windows, and the Dock tile's badge
  on macOS; `0` takes it away. X11 has no common badge, so an application
  shows the number in its title there too. Elsewhere both do nothing.
