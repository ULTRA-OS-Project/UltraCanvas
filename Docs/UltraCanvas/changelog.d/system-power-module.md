- **New: `UltraCanvasSystemPower`, for a desktop that has to save power
  itself.** How long the person has been away (`GetIdleSeconds`), whether a
  program asked for the screen to stay on (`IsIdleInhibited`: logind's idle
  inhibitors, and `org.freedesktop.ScreenSaver.Inhibit` once
  `ServeIdleInhibition` serves it), the screen's backlight
  (`GetScreenBrightness`, `SetScreenBrightness`), `IsOnBattery`, and
  `CanSuspend` / `Suspend`. `HasSystemPowerManager` says whether something
  else already dims and suspends - Windows, macOS, or a desktop
  environment's power manager on Linux - so a desktop only steps in where
  nobody else does. Linux backend (the X server's idle counter or, in a
  Wayland build, the compositor's `ext-idle-notify`; logind;
  `/sys/class/backlight`). On X11 a program that suspends the X screen
  saver to keep the screen on counts as an inhibition too. `SystemPowerProbe`
  (with the tests) prints the readings on the computer it is run on and
  tries the backlight and the suspend there.
- **The battery reading says how long it lasts.**
  `DesktopDeviceActivity::batterySecondsToEmpty` and `batterySecondsToFull`
  (`UltraCanvasDesktopShell::ReadDeviceActivity`): the time at the rate of
  the moment, from the battery's energy and power on Linux and from
  Windows' own estimate (time to empty only), -1 while the system has none.
  On Linux a wireless mouse's or keyboard's battery is no longer taken for
  the computer's.
