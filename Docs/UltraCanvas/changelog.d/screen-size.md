- **`UltraCanvasDesktopShell::ListScreens` says how large a monitor is.**
  `DesktopScreenInfo::widthMillimetres` and `heightMillimetres` are the size the
  monitor reports, `DiagonalInches()` and `Dpi()` what follows from it (27.0
  inches and 163 DPI for 597 x 336 mm and 3840 x 2160), `pixelWidth` and
  `pixelHeight` the resolution in the monitor's own pixels, also on a scaled
  Wayland output and a Retina display. On Windows and X11 from the EDID, on
  Wayland from the compositor, on macOS from Quartz. 0 where the monitor gives
  no size, sends an aspect ratio in its place, or the platform made one up.
