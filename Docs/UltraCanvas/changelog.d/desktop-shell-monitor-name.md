- **`DesktopScreenInfo` has the monitor's `name`** (`HDMI-1`, `DISPLAY2`), on
  X11, Windows and Wayland, so a program can keep a setting per monitor.
- **`ReserveScreenEdges` on Windows reserves the edges of the monitor the
  window is on.** It measured from the primary monitor's edges, so a bar on
  another monitor reserved room on the wrong one.
