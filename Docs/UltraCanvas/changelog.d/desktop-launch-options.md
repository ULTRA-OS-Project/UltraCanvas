- **An application can be started as administrator, and on Windows in a
  compatibility mode.** `UltraCanvasDesktopShell::LaunchApplication` takes
  `DesktopLaunchOptions`: `asAdministrator` goes through the shell's `runas`
  verb on Windows (the UAC prompt) and through `pkexec` on Linux and the BSDs;
  `compatibilityMode` - one of `CompatibilityModes()`, Windows 95 to Windows 8 -
  reaches the program as `__COMPAT_LAYER` for that start alone, without
  touching the registry. `CanLaunchAsAdministrator()` says whether it can work
  here. Underneath is the new `ShellLaunchProcess` (`UltraCanvasUtils.h`).
- **`ApplicationEntryFromFile`** turns a file dropped on a launcher into an
  entry, as `ListApplications` lists one: a desktop entry, a Windows shortcut,
  a macOS `.app` bundle or a program file, with the icon read from the file
  where it has one.
- **`UCDesktopEntry::entryFile`**: the `.desktop` file `ReadDesktopEntry` read
  an entry from.
