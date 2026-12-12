- **The screen-area picker opened behind the window in use.** Asked for by a
  key no window was given (Print Screen through
  `UltraCanvasGlobalShortcut::StartExclusive`) or by another start of the
  program, the picker's window was put under the foreground window and had
  no keyboard: the screen dimmed around that window, a drag began only
  outside it, Escape went elsewhere. `UltraCanvasScreenAreaPicker` 1.1.0
  keeps its window above every other (`alwaysOnTop`) and holds Escape and
  Enter for the whole desktop while it is open (Windows, X11), giving them
  back when it closes. UltraSnip and ChatCube's screenshot button get it
  without a change.
- **`UltraCanvasWindowBase::SetAlwaysOnTop(bool)`**: what
  `WindowConfig::alwaysOnTop` asks for when a window is made, changed while
  it lives - `HWND_TOPMOST` / `HWND_NOTOPMOST` on Windows,
  `_NET_WM_STATE_ABOVE` on X11 (asked of the window manager when the window
  is mapped, written to the property it reads at the next map when it is
  not), the floating level on macOS. For a window that belongs over the
  picker only while the picker is open (UltraSnip's bar). A window whose
  type decides its place (a notification, a tooltip, a popup, a lock screen,
  the desktop) keeps it.
- **Windows: `RaiseAndFocus` takes the foreground after a hooked key.**
  Where `SetForegroundWindow` was refused and attaching to the foreground
  thread's input did not help either, the window is given the foreground by
  an input of the program's own (an empty mouse event, which makes it the
  program the last input came from). A window that is refused even then is
  lifted over the foreground window all the same (into the topmost windows
  and out again), and a topmost window is raised among the topmost ones.
- **macOS: a window put on top lies over the screen-area picker.** The
  picker's window is at the screen saver's level there (above the menu bar
  and the Dock), and `SetAlwaysOnTop(true)` put a window at the floating
  level, far below it: a bar meant to lie over the picker was behind it for
  as long as the screen was dimmed. While a `WindowType::Overlay` window of
  the application exists, `SetAlwaysOnTop(true)` puts the window one level
  above it; otherwise at the floating level, as before. The level is read
  when it is called, so it is called once the picker is open.
- **macOS: `ListScreens`, `GetScreenSize` and `GetPointerPosition` answer.**
  `UltraCanvasDesktopShell` listed no screens on a Mac and never said where
  the pointer is, so a window placed from them - UltraSnip's bar on the
  screen in use, a slide show on the second screen - got no place there.
  They come from Quartz Display Services now
  (`OS/MacOS/UltraCanvasMacOSScreens.cpp`,
  `ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS`): the active displays, the one
  with the menu bar the primary at 0,0, y down, a display left of or above
  it at negative coordinates; no permission is asked and any thread may
  call. The units are points - what a window is placed and sized in on
  macOS - so a rectangle of `ListScreens` goes to `SetWindowPosition` as it
  is on every platform. The capture there still counts the main display's
  own pixels (its backing scale times as many on a Retina display).
- **`UltraCanvasScreenAreaPicker::GetPlacement`**: the rectangle of the
  screen the open picker covers, in the units of `ListScreens` - for a
  window kept above the picker, which belongs on a monitor the picker
  covers (macOS: the main display alone).
