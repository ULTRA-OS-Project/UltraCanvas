- **Windows: a desktop instead of Explorer is offered only where Store
  applications still open without Explorer - Windows 11.** Windows' own
  Settings, Windows Security, the Store and the other Microsoft Store
  applications sit in frames the session's shell host draws, and without
  Explorer Windows has such a host only where it ships `ShellAppRuntime.exe`,
  which UltraCanvasShellGuard starts. On Windows 10 a desktop instead of
  Explorer left the user without them. So there
  `CanReplaceSystemDesktop(DesktopReplacement::Instead)` is false and
  `ReplaceSystemDesktop(..., Instead)` is refused, writing nothing, with the
  reason; `Beside` is unchanged everywhere.
  - `GetSystemDesktopSwitchUnavailableReason` takes the kind of switch
    (`how`, `Beside` by default, so existing callers read as before) and gives
    that reason for `Instead`: a new standard text, drafted in every language.
    The backend's `SystemDesktopSwitchUnavailableReason(how)` follows.
  - An account that already runs instead of Explorer on such a Windows is not
    touched: it reads back as `Instead`, keeps starting the guard, and goes
    `Beside` or back with `RestoreSystemDesktop`.
  - `DesktopShellTest` holds both sides: with the host, the switch as before;
    without it, the refusal, nothing written, and the two ways out of an
    account switched before.
