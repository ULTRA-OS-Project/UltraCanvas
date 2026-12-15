- **A menu of a window on a monitor left of or above the main one opened
  somewhere else, or nowhere to be seen (Windows, macOS).** A popup - a menu,
  a dropdown's list, a tool bar's fold-out - is shown in a window of its own,
  made at the place on the screen under its anchor. Left of or above the
  primary monitor's corner that place is negative, and the Windows and macOS
  layers read a negative configured position as "none given": the window was
  made at the system's default place (the corner of the primary monitor on
  Windows), and was never moved, because the place it was meant for was already
  what its configuration said. A click on a menu of a program on such a
  monitor - or of one whose window hung a little over the screen's left edge,
  for its leftmost menu - did nothing the user could see. The popup's window
  is now put at its place when it is made, as the tooltip's window always was
  (`UltraCanvasWindowBase::CreatePopupHost`); nothing changes where the place
  is not negative.
  - `PopupOwnWindowTest` opens a menu in a window moved past the screen's
    top-left corner and checks its own window is under it. X11 always placed
    it right, so the test guards the behaviour there; the fault itself needs
    Windows or macOS with a second monitor to be seen.
