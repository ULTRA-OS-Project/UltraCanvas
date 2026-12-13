- **Full screen with more than one monitor asks which.** With two or more
  monitors connected, *Full screen* (the shape on the bar, the Print Screen
  key with that shape, `UltraSnip --screen`) no longer takes all of them at
  once: the screen freezes, dimmed, and a small window over it shows a panel
  for each monitor - its own part of the screen on it, its number under it
  (1, 2, 3 ...; on Windows the numbers its display settings show) - and
  *All*. Click one, or press its number; A or Enter takes all of them,
  Escape cancels, and a drag on the dimmed screen takes an area instead. A
  video works the same way. With one monitor, and on a Mac (which takes the
  display the pointer is on), the whole screen is taken at once as before.
- **Each monitor's number on the monitor too.** While the panels are up,
  the dimmed screen shows each monitor's number large in its middle, so
  panel 2 is plainly the screen marked 2 (the framework's
  `UltraCanvasScreenAreaPicker::SetScreenMarks`).
- **The choice of monitor in every language.** Its texts have machine
  drafts in the 29 other languages UltraSnip ships.
