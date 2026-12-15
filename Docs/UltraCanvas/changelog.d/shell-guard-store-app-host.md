- **UltraCanvasShellGuard: Microsoft Store applications - Windows Settings
  among them - open when a desktop runs instead of Explorer, on Windows 11.**
  A Store application's window is drawn by the part of Windows Explorer
  brings up as the session's shell; with the guard as the shell nothing did,
  so `ActivateApplication` and every `ms-settings:` link ended in
  `0x80040900` or at a splash screen that stayed. As the session's shell the
  guard now starts `%SystemRoot%\System32\ShellAppRuntime.exe` - the host
  Windows 11 has for a session whose shell is another program - before the
  desktop, every time it starts it, unless someone already holds the shell
  window, and waits up to five seconds for the host to hold it (a host
  started after the desktop leaves the applications at their splash screen).
  - Where the host holds the shell window the guard leaves the programs that
    start with Windows to it: it starts them itself, as Explorer does, and
    each would otherwise start twice.
  - The guard ends the host before it starts Explorer - the way back, a
    desktop that cannot start, three crashes within a minute - because
    Explorer takes the desktop only while no one holds the shell window.
  - A Windows without the file (Windows 10) goes without, as before: Store
    applications do not open there instead of Explorer, and the documents now
    say so instead of pointing at Applications > Settings.
  - `ShellGuard.log` says what happened; `StartShellAppRuntime` = 0 and
    `StartupProgramsByGuard` = 1 (`DWORD`s under
    `HKEY_CURRENT_USER\Software\UltraCanvas\DesktopShell`) switch the host
    off and the guard's own startup run on.
  - Not yet run on Windows: the session-shell path needs a sign-in without
    Explorer, which no CI job has. Built for Windows and exercised under Wine
    with a stand-in host.
