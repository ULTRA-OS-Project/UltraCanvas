- **Screen-area picker: a drag stays on one monitor.** With several
  monitors, the rectangle dragged in `UltraCanvasScreenAreaPicker` stops at
  the edges of the monitor the drag began on, however far the pointer goes
  on; an area could run across onto the next monitor. The monitors are
  `ListScreens`', read when the picker opens (on macOS the capture is one
  display already).
- **The size label keeps to that monitor.** It goes over the rectangle when
  the rectangle comes near the monitor's bottom, and just inside its foot
  when it fills the monitor's height. It was placed by the whole desktop's
  height, so on a monitor shorter than the one beside it the label went
  below the monitor's edge, out of sight. Pure helpers for both:
  `ScreenArea::ScreenIndexAt`, `KeepInRect` and `PlaceSizeLabel`, checked in
  `UltraSnipCaptureTest`.
