- **`UltraCanvasLauncherCounts`: the numbers other programs put on their
  icons, for a taskbar to draw.** On Linux every program that shows an
  unread count in KDE's or GNOME's panel sends it as
  `com.canonical.Unity.LauncherEntry.Update` on the session bus; the new
  class (`UltraCanvasDesktopShell.h`) listens on a thread of its own and
  keeps them by desktop entry. `CountFor(DesktopWindowInfo)` finds a
  window's program's number by its class (the entry named after it, or the
  one whose `StartupWMClass=` it is); a program's number goes when it leaves
  the bus. Elsewhere `Start` answers false.
