- **`UltraCanvasDesktopShell::OpenApplication` starts an UltraCanvas
  application by the id it posts on the bus.** A notification's *Open* from
  an application that offered no action of its own - UltraMail
  (`org.ultraos.ultramail`) while it was not running - failed with "not an
  application this desktop can start", because its id matched no window
  class and no entry. A reverse-DNS id now also names a window or a
  `ListApplications` entry by one of its parts after the domain
  (`ultramail`, the window class), the last first, as `FindApplicationIcon`
  does; the two share the matching. Covered by `DesktopShellTest`.
