- **A program started from another opens on the monitor it was started from.**
  The first Standard window with neither a place nor a parent opened on the
  primary monitor (Windows, macOS) or wherever the window manager put it (X11).
  `LaunchDetachedProcess`, `ShellLaunchProcess`, `LaunchProgram` and
  `LaunchApplication` now hand the program the monitor of the active window
  (`UltraCanvasLaunchScreen.h`), and `Create()` centres the window there. A
  desktop names the clicked monitor with `SetLaunchScreenProvider`. On Windows
  a program of someone else's started through the shell is given the monitor too
  (`SEE_MASK_HMONITOR`); whether it follows is its own choice. On Wayland the
  compositor places windows, as before.
- **A start handed to a running copy takes its monitor along**
  (`UltraCanvasSingleInstance`): a hidden window opens there, and one that is
  open moves there when the desktop asked for it.
- `UltraCanvasWindowBase::MoveToScreenArea` and `MoveToScreenOfWindow` move an
  open window to another monitor, a maximised one maximised.
