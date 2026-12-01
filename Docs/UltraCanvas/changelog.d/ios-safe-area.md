- **iOS: the safe area and the keyboard.** The window is laid out inside the
  safe area, with the status bar and home indicator shown, and above the
  software keyboard while it is docked. A field near the bottom of the screen
  is no longer hidden under the keyboard it raised.
  - No new API: the window's size is the area inside the safe area and above
    the keyboard, and its frames are shown in a layer placed there. Touches,
    the pointer and the input method's caret rectangle are shifted by that
    layer's origin.
  - The margins - under the status bar, beside the notch or Dynamic Island,
    below the home indicator - take the colour of the frame's top-left
    pixel, and the status bar's text is light or dark to contrast with it.
  - A floating or split keyboard on an iPad covers nothing, and the window
    keeps its size.
