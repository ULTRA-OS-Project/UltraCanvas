- **`onWindowMove` hears a move on X11.** A window dragged by its title bar,
  or moved by the program, never reached the callback on Linux: X11 reports
  a move with the same event as a resize (`ConfigureNotify`), which was
  taken as a resize alone, so an application that follows its window - a
  bar with something placed beside it - followed it on Windows and macOS
  only. The X11 window now compares its position at each of those events
  and tells `onWindowMove` when it changed, with the position
  `GetWindowPosition` gives. `GetConfig()`'s x and y stay as they were set,
  as before; Wayland tells a window no position, so nothing is told there.
