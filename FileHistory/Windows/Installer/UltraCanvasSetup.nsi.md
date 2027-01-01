# Windows/Installer/UltraCanvasSetup.nsi

- **0.7.0** (2026-12-30) the wrong processor is refused (UltraCanvasCheckMachine.nsh); the desktop layout page and /LAYOUT=
- **0.6.1** an update takes away the Start-menu entry Texter, now UltraTexter
- **0.6.0** every program running from the folder is closed before the files are copied or removed, not only UltraDesktop: a second install no longer stops at "Error opening file for writing" on UltraClipboard.exe (started in the background by the desktop) or on any other open program (UltraCanvasClosePrograms.nsh, shared with the single-application installer)
- **0.5.3** the uninstaller removes the activator classes in the 64-bit registry view, where the programs wrote them
- **0.5.2** the uninstaller also closes a desktop still running (one started by hand) before removing the files
- **0.5.1** the uninstaller ends a shell guard that has not finished within five seconds (Explorer started if none runs) instead of waiting twenty seconds for it
- **0.5.0** a running desktop is closed before the files are copied and started again after; the finish-page checkbox label fits on its one line
- **0.4.0** the directory page warns about a folder holding another package's DLLs
- **0.3.0** the uninstaller removes the notification identities (the AppUserModelId and activator CLSID keys the list names)
- **0.2.0** instead of Explorer: the shell setting cleared on uninstall, the guard waited for; App Paths for UltraDesktop
- **0.1.0**
