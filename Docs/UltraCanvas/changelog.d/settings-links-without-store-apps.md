- **Windows: the links into Settings are no longer offered where Settings
  cannot open.** Settings is a Microsoft Store application, and those show a
  window only while someone holds the session's shell window - Explorer, or
  the host UltraCanvasShellGuard starts on Windows 11. With a desktop instead
  of Explorer on Windows 10 nobody does, and `ms-settings:` then starts a
  window that never shows while the call reports success.
  `UltraCanvasDesktopShell::CanOpenDisplaySettings()` and
  `UltraCanvasWireless::HasSystemSettings()` answered true all the same; they
  are false there now, and `OpenDisplaySettings` / `OpenSystemSettings` fail
  with the reason (a new standard text, drafted in every language) instead of
  opening nothing. One rule for both backends:
  `DesktopShellBackend::Win32::StoreApplicationsCanShow`
  (`UltraCanvasWindowsDesktopShellInternal.h`). `DesktopShellTest` holds the
  display settings to it.
