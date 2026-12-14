- **A folder watch no longer keeps a USB stick from being removed (Windows).**
  `UltraCanvasFolderWatcher` holds the folder it watches open, and an open
  handle vetoes "Safely remove" - Windows' own, Explorer's, UltraFiler's - so
  any UltraCanvas program showing a folder on a stick kept it from being
  removed. The watch now registers for the drive's removal events
  (`CM_Register_Notification`): asked whether the drive may go, it lets go of
  the folder; if the removal is refused after all it watches again (and
  reports one change); if the drive goes, `onFailed` runs. macOS and Linux
  watches never held a drive.
- **UltraCanvasRemovableDrives: the steps after a refused removal.**
  `ListDriveHolders(mountPoints)` names the programs holding a drive - with
  the files they have open there, a current folder on it (a terminal left
  there), or the program itself started from it - from `/proc` on Linux, the
  system's handle table on Windows and `libproc` on macOS.
  `CloseHolder(pid, force)` asks one to quit as its Quit command would, or
  ends it; `CloseFileManagerWindows(mountPoints)` closes Explorer's windows
  showing the drive (Explorer itself is never closed: it is the taskbar too);
  `ForceRemove(id)` writes out what the system holds, dismounts the volumes
  from under the programs and ejects the drive (Windows, macOS -
  `CanForceRemove`; Linux has no safe way). **DriveHoldersTest** checks the
  holders and closing against a temporary folder and a child process.
