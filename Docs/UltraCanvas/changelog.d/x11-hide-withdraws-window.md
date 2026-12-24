- **Linux: a window hidden while it is on another virtual desktop stays
  hidden.** `Hide()` only unmapped the window. The window manager had already
  done that when its desktop was left, so it learned nothing, kept the window,
  and showed it again - black, as nothing painted it - when the person went
  back to that desktop. The same held for a window hidden while minimized.
  `Hide()` now withdraws the window (`XWithdrawWindow`), which the window
  manager is told of. `WindowCurrentDesktopTest` covers it.
