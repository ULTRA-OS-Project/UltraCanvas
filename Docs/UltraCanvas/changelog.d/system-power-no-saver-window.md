- **UltraCanvasSystemPower: windows no longer stand still on a computer left
  alone.** On X11, `ServeIdleInhibition` put a 1x1 screen saver window up
  after 20 seconds without input, and while one is up the X server draws
  nothing of 32-bit windows: UltraDesktop's clock, widgets and background
  stopped until the mouse moved. The saver's state is now read without a
  window, and a locker started later gets the user's own timeout back.
