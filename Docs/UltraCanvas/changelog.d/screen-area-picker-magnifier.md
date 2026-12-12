- **The screen-area picker has a mouse pointer magnification glass.** A
  corner of an area could only be placed as finely as the pointer could be
  seen. `UltraCanvasScreenAreaPicker` 1.3.0 shows the glass UltraPaint has
  for its rectangle selection: a square in a corner of the screen with the
  capture's pixels around the pointer enlarged, a crosshair on the
  pointer's own pixel, and the rectangle being dragged drawn over them. It
  moves to another corner when the pointer comes near and takes no click.
  On by default at four times and 180 pixels across;
  `SetMagnifier(enabled, factor, size)` turns it off or sets the factor (2
  to 6) and the size (100 to 400). UltraSnip and ChatCube's screenshot
  button show it without a change.
- **The glass lies in the very corner of the screen.** Its top corners
  started where the hint line starts, so under UltraSnip's bar the glass
  sat about 100 pixels down although the bar ends well before the corner.
  `UltraCanvasScreenAreaPicker` 1.3.1 has `SetCoveredArea(area)`: the
  caller names the rectangle its window covers over the picker, in the
  units of `GetPlacement`, and only a corner that would lie under it is
  moved - below the window for a top corner, above it for a bottom one.
  `SetHintTop` places the hint line alone again.
