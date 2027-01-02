- **A picked colour is kept exactly.** The colour picker holds its colour as HSV,
  and `HSV()` cut the decimals off on the way back, so most colours came out a
  step low: `#830209` taken off a picture read `#830109` in the *Hex* field. It
  rounds now, and every one of the 16.7 million colours comes back as it was.
- **The colour picker's pick button shows the eyedropper at once, and without a
  flicker.** Letting the button go put the arrow back until the mouse moved, and
  from then on each move set the pointer under it first and the eyedropper after.
  - `UltraCanvasWindowBase::HoldMouseCursor(shape)` keeps one pointer over a whole
    window, whatever element it is over, until `ReleaseMouseCursor()`; the element
    under the pointer then has its own back at once. For any mode in which the
    next click means the same everywhere.
  - A picker taken out of its window while it waits for the click gives the pick up.
