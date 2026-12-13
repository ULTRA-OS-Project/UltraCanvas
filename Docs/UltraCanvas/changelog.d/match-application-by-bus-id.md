- **`UltraCanvasDesktopShell::MatchApplication` knows a window classed by a
  bus id.** It matched a window's class and instance against an entry's
  `StartupWMClass`, program, icon name and name as they stand, so a window
  whose class is a reverse-DNS id with no entry under it - an UltraCanvas
  application's bus id (`org.ultraos.ultramail`), a Flatpak's - belonged to
  no application in UltraDesktop's window list. When those passes find
  nothing, the id's parts after the domain (`ultramail`), the last first,
  are tried the same way, as `FindApplicationIcon` and `OpenApplication`
  read an id. Covered by `DesktopShellTest`.
