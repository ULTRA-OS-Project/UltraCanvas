- **Screen-area picker: the hint and the glass on one monitor.** With
  several monitors the hint line ("Drag an area · Enter · Esc") was centred
  on the whole desktop, across the seam of two monitors, and the mouse
  pointer magnification glass sat in a corner of the desktop's bounding
  rectangle - on another monitor, or where there is none. The hint is now
  centred on the monitor the pointer is on, or under a window the caller
  keeps over the picker (`UltraCanvasScreenAreaPicker::SetHintCentre`), and
  the glass lies in a corner of the monitor the pointer (or the drag) is on.
