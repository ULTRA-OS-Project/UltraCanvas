- **A window that follows its content stopped doing so on X11.** With
  `WindowConfig::autoResizeToContent`, the window manager's late report of the
  size before the window's own resize was taken for a person dragging it, so
  the next, taller content was cut off - the QR code in ChatCube's sign-in
  windows. Such reports are now told apart (`UltraCanvasWindowBase::
  HandleResizeEvent`). A size the window manager refuses is asked for a few
  times and then given up.
