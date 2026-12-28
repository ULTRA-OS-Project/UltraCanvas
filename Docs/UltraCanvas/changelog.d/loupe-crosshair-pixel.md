- **`UltraCanvasPaintSurface`'s loupe crosshair meets the pixel at its centre.**
  The diagonals run up to the corners of that image pixel, at whatever size it is
  shown, and cover none of it. They stopped 8 view pixels from the centre at every
  zoom. `SetLoupeCrosshair(show, gap)` counts `gap` from the pixel's corners now,
  and its default is 0.
