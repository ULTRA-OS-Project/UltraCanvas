- **`onWindowMove` hears a move on X11.** A window dragged by its title bar,
  or moved by the program, never reached the callback on Linux: X11 reports
  a move with the same event as a resize (`ConfigureNotify`), which was
  taken as a resize alone, so an application that follows its window - a
  bar with something placed beside it - followed it on Windows and macOS
  only. The X11 window now compares where its content is at each of those
  events, from where it was when it appeared, and tells `onWindowMove` when
  that changed. Wayland tells a window no position, so nothing is told
  there.
- **A window's position on X11 is its frame's corner.** `GetWindowPosition`
  answered the corner of the window's content, inside the frame the window
  manager draws, while `SetWindowPosition` places that frame - and Windows
  and macOS answer the frame's corner. A position read and set again
  therefore put the window lower by its title bar each time: a settings
  window built again "where it was" after a theme change, a viewer opened
  over its host, a window kept on its monitor after growing. X11 now takes
  the frame (`_NET_FRAME_EXTENTS`) off, so the three platforms agree and a
  position read is a position that can be set; `onWindowMove` gives the
  same corner. The content's corner is `GetContentScreenOrigin`, which X11
  now answers itself - popups, tooltips and screen readers are placed from
  it as before.
- **`GetConfig()`'s x and y follow a moved window on X11.** They stayed
  where the window was made, however far it was dragged; Windows and macOS
  kept them current. They are now taken when the window appears, when the
  window manager frames it and at every move. A popup's and a tooltip's own
  window keep the place they were given, as on Windows.
- **`WindowPositionX11Test`.** A window's position against the X server's
  own account and the frame the window manager gave it, a position set and
  read back, three rounds of reading and setting it, a move by the program
  and one from outside reaching `onWindowMove` and `GetConfig()`, and a
  resize that is no move. It runs with and without a window manager; CI's
  virtual-display step runs it without one.
