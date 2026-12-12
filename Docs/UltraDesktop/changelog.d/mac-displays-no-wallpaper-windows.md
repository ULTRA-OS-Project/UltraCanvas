- **On a Mac with two displays the desktop stays one window.** The desktop
  module lists the Mac's displays now (it listed none), and UltraDesktop
  covers every monitor but its own with a wallpaper window - which is an
  ordinary window on macOS, where UltraDesktop runs as a program on the
  system's desktop. The wallpaper windows are opened only where the desktop
  module has a backend (X11, Wayland, Windows, Android's desktop mode); on a
  Mac the second display is left to macOS, as before.
- On a Mac the desktop knows the main display's size now: its panels stay
  on that display, and the info panel takes its compact form on a display
  under 960 points high.
- On a Mac a display whose size changes (another resolution, another main
  display) leaves the desktop's window where it is. Knowing the size, the
  desktop would have opened a new window for it and closed the one in use,
  as it does where it covers a monitor; it only measures its panels and
  notices anew there.
