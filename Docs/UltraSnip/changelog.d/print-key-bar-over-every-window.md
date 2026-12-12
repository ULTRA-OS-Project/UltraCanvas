- **Print Screen showed the selection behind the window in use.** With
  UltraSnip resident on the desktop, the key dimmed the screen around the
  window you were working in: that window stayed bright, a drag began only
  outside it, and Escape did nothing - it went to that window, which still
  had the keyboard. The system does not hand the foreground to a program
  whose key came through a hook, and put the selection under the window in
  use. The selection is now kept above every window, and Escape and Enter
  are held for it while it is open, so it answers wherever the keyboard was
  (the framework's `UltraCanvasScreenAreaPicker`; the same holds for a snip
  from the desktop's button and Super+Shift+S).
- **Print Screen brings up the bar.** The key opened the selection with its
  hint and nothing else; it now gives what starting UltraSnip gives: the bar
  at the top centre of the screen over the dimmed screen. Drag at once with
  the shape last chosen, or choose another shape, a video or a delay first.
  A delay chosen on the bar passes before the screen is frozen; with *Full
  screen* as the shape the whole screen is taken at once, as before.
- **Escape puts everything back.** A selection the key opened and Escape (or
  a right click) cancelled leaves UltraSnip's window as it was: hidden again
  where it was hidden, a snip that was on show on show again, the bar's line
  of news saying what it said. A cancelled selection used to leave "Drag an
  area on the screen now" on the bar.
- **The selection's hint is under the bar, not behind it.** "Drag an area ·
  Enter: the whole screen · Esc: cancel" was placed for a bar without a
  title bar and lay behind the bar the system frames. It is placed below
  where the bar's content really ends.
- **On a Mac the bar is over the dimmed screen, at the top centre.** The
  bar was behind the selection, which lies above the menu bar and the Dock
  there, and it opened where the system put a new window rather than at the
  top centre: macOS listed no screens to the desktop module, and the bar was
  then not placed at all. It is put one level above the selection while the
  screen is dimmed and placed in points, as is the hint under it. The
  desktop module lists the Mac's displays and says where the pointer is
  now, so the bar opens on the display the pointer is on, as on Windows and
  X11.
- **A Mac's second display can be snipped.** Only the main display - the
  one with the menu bar - was ever captured, dimmed and chosen from. The
  display the mouse pointer is on is taken now: move the pointer to the
  display you want before you start (or before the delay runs out), and the
  dimmed picture, the bar and the hint open there. *Full screen* takes that
  display; a recording records the area on it, with its bar beside the
  area. One display at a time, as with the system's own selection.
- **The bar stays with the dimmed screen.** While the screen is dimmed the
  bar opens on a screen the selection covers, also when the pointer has
  moved to another display since.
- **On a Retina Mac the recording bar is beside the area.** It was placed
  from the capture's pixels where macOS places a window in points - at
  twice the distance from the corner, usually off the area. It is placed in
  points there now.
- **The dimmed screen is no longer magnified at 125 %, 150 % or 200 %.**
  With the display scaled (Windows' *Scale*, a HiDPI X11 desktop) the frozen
  screen was shown that much too large and ran off the screen's right and
  bottom edges, so what you dragged over was not what the snip held. It is
  shown at its real size now, pixel for pixel.
- **Recording on a Mac takes less of the processor.** Every frame of a
  recording was a screenshot of the whole display, cut down to the area. A
  recording now reads a stream of the area alone; its first frames, and all
  of them where macOS refuses the stream, are taken as before.
