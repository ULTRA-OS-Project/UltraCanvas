- **Instead of Explorer, Windows Settings and the other Microsoft Store apps
  open on Windows 11** - the shell guard starts Windows' ShellAppRuntime
  before UltraDesktop (framework changelog, *UltraCanvasShellGuard: Microsoft
  Store applications*). The manual and the README said Applications >
  Settings worked everywhere; they now say what holds: Windows 11 with the
  host, a plain background in those apps, and on Windows 10 the Control Panel
  or UltraDesktop beside Explorer.
- **Instead of Explorer on Windows 10, UltraDesktop no longer offers what
  opens nothing:** *Display settings...* on the wallpaper's menu and *System
  settings* on the Wi-Fi and Bluetooth panels are left out there (framework
  changelog, *the links into Settings are no longer offered where Settings
  cannot open*).
- **Instead of Explorer on Windows 10, a Store app chosen in Applications
  says why it could not start** instead of seeming to start and showing
  nothing; packaged desktop programs such as Windows Terminal start as ever
  (framework changelog, *a Store application that nobody would draw is not
  started*).
