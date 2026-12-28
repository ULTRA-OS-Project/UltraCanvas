- **`UltraCanvasDesktopShell::ListScreens` says what a monitor is called.**
  `DesktopScreenInfo::model` is the monitor's own name (`DELL U2720Q`), where
  `name` is only its connection (`DISPLAY2`, `HDMI-1`), and
  `DesktopScreenInfo::builtIn` marks the computer's own panel. From the EDID on
  X11 and Windows, the compositor's word on Wayland, the display's name in
  System Settings on macOS; empty where the monitor does not say.
- **`UltraCanvasHardwareInfo::GetComputerModelName`**: the computer's model as
  its owner knows it - `XPS 13 9310`, `ThinkPad X1 Carbon Gen 9` instead of
  Lenovo's type number `20XW004AGE` - empty for a board's placeholder.
  `SystemInfo::productFamily` is new with it (Linux and Windows).
