- **Adjust is a panel beside the picture, not a menu of fourteen windows.**
  Choosing *Adjust* in the menu bar puts every adjustment in the place of the
  colour, tool option and layer cards; choosing it again, or *Back to Tools*,
  brings the cards back.
  - **One column, everything in reach:** one-click buttons for Auto
    Contrast, Equalize, Desaturate, Sepia and Invert, then foldable sections
    - *Light* (Brightness, Contrast, Gamma), *Colour* (Hue, Saturation,
    Lightness), *Levels*, *Curves* (the curve editor, RGB or one channel),
    *Effects* (Posterize, Threshold, Solarize, each with its switch) and
    *Colour to Alpha*.
  - **The picture follows the controls**, while a slider is dragged too, and
    several adjustments are shown together. *Apply* makes them one step to
    undo; *Reset* drops them, and each section has a Reset of its own.
  - **A histogram of all channels above the controls:** red, green and blue
    over the overall lightness - or one of the four alone - counted from the
    picture as it is shown, so it moves with the sliders.
  - A changed value is written in the accent colour, its section says
    *changed*, and the foot of the panel counts the adjustments. Leaving the
    panel with adjustments not applied asks first; saving applies them.
  - The sliders' tracks show what they do where that can be drawn: dark to
    light, round the colour circle, grey to colour.
  - The panel opens the way it was left: the sections that were unfolded
    are unfolded again at the next start (`adjust.sections` in the settings
    file; *Light* and *Colour* the first time).
  - Its texts come in all thirty languages.
  - The one-click buttons are half the panel each, and *Reset* and *Apply*
    the same width, in every language; a word that needs more than half
    ("Automatisch") keeps its width.
  - The Adjust submenu and the separate Curves and Colour to Alpha windows
    are gone; `Ctrl+M` opens the panel at Curves. Colour to Alpha keys out
    white, black, the foreground or the background colour.
  - The adjustments are applied in one fixed order whatever order they were
    set in (README, *The Adjust panel*). The stack behind the panel is
    tested without a window (`UltraPaintAdjustStackTest`, 33 checks).
