- **`UltraCanvasDesktopShell::FindApplicationIcon` finds an UltraCanvas
  application by the id it posts on the bus.** It looked an id up only as an
  icon-theme name (and on Windows as an AppUserModelID), so a notification
  from UltraMail (`org.ultraos.ultramail`), ChatCube or any application whose
  id is not an icon name came without an icon - on the desktop's toasts and
  in UltraNotifications' list alike. When those find nothing it now looks in
  `ListApplications` for the entry whose AppUserModelID, `StartupWMClass`
  (the window class), program, icon name or name is the id or, for a
  reverse-DNS id, one of its parts after the domain (`ultramail`), the last
  first, and takes that entry's icon. The list is read at most once a minute.
  Covered by `DesktopShellTest`.
