- **UltraCanvasTrayIcon: a program's own icon in the notification area.** Until
  now the framework could only *host* other programs' icons
  (`UltraCanvasTrayHost`); a program that keeps running without a window had no
  way to show one. `UltraCanvasTrayIcon` puts an icon in the system tray on
  Windows (`Shell_NotifyIcon`, a pop-up menu on right click, back after
  Explorer restarts), as a StatusNotifierItem with a dbusmenu on Linux and the
  BSDs (KDE, Xfce, Cinnamon, MATE, LXQt, UltraDesktop, GNOME with the
  AppIndicator extension; served on a thread of its own, and registered again
  when the panel restarts) and in the macOS menu bar (`NSStatusItem`). A click
  and the menu's entries - plain items, check marks, separators - call back on
  the UI thread. Where there is no notification area `Show` says why.
  - Tested by `TrayIconTest` against `UltraCanvasTrayHost` under
    `dbus-run-session`. See `Docs/UltraCanvas/UltraCanvasTrayIcon.md`.
