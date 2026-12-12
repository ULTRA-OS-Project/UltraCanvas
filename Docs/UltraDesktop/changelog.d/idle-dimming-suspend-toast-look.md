- **The screen is dimmed and the computer suspended while nobody is at
  it.** On Linux that is the desktop's job, and where UltraDesktop was the
  only desktop in the session nobody did it. After 5 minutes without input
  the screen is now dimmed to 30 % of its brightness and lit again the
  moment the person is back; after 15 minutes on the battery the computer
  is suspended (never on mains power unless chosen). A film keeps the
  screen on: the desktop serves `org.freedesktop.ScreenSaver`, which
  browsers and players ask, and honours logind's idle inhibitors - and a
  player that only suspends or resets the X screen saver. In a Wayland
  session the idle time comes from the compositor. Beside
  another desktop's power manager, and on Windows and macOS, the system
  does this itself and the desktop leaves it alone. The three times are in
  UOS-Settings > Desktop (`idleDimMinutes`, `idleSuspendBatteryMinutes`,
  `idleSuspendMainsMinutes` in `desktop.json`).
- **Notifications wear the bars' theme.** The toasts were light also
  beside dark bars; they are dark there now, in the colours of the panels
  the bars open, and follow a change of theme.
- **The first battery warning is amber and stays.** Its stripe was the
  accent blue of any notification, and it left after 8 seconds, missed by
  whoever was not looking. It has the amber stripe of a warning now and
  stays, like the second, until it is closed or the battery charges.
- **The battery warnings and the battery panel say how long it lasts.**
  "About 40 min left." before the advice in a warning and in the panel,
  "Full in about 1 h 10 min." while the battery charges - where the system
  gives a time.
