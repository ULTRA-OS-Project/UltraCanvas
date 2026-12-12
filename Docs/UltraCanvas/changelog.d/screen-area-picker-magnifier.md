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
