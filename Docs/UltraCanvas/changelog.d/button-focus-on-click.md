- **`UltraCanvasButton::SetFocusOnClick(false)`: a button a click does not
  give the keyboard to.** A press always took the focus, so a toolbar beside
  a list kept it after the click and the list's shortcuts stopped working -
  in UltraFiler, Ctrl+V reached the Copy button just clicked instead of the
  folder listing. With the switch off the click leaves the focus where it
  was; Tab still reaches the button and Space / Enter still click it.
  `SetAcceptsFocus(false)` stays the way to take a button out of the Tab
  order altogether. On by default, so every other button behaves as before.
