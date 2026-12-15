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
- **Holders behind administrator rights (Windows).** Not elevated, a
  program sees only its user's own programs; `AdministratorWouldSeeMore()`
  says so, for a caller to tell the person that starting it as administrator
  finds the rest. Elevated, `ListDriveHolders` switches the debug privilege
  on for the scan and looks into other users' programs and the system's
  services as well. `ListDriveHoldersAsAdministrator` gets that list without
  restarting the program: an elevated copy of it, started after one consent
  prompt, does the scan and hands the list back (`CanLookAsAdministrator`
  says when it can be offered).
- **A holder says whether it can be closed.** `DriveHolder::isService` marks
  a system service (Windows: session 0; Linux and macOS: a system account),
  and `DriveHolder::canClose` whether this program may ask it to quit or end
  it - not a service, not Explorer or Finder, not another user's program nor
  one running as administrator while this one does not. A caller names such
  a holder without offering to close it.
- **Closing as administrator (Windows).** `DriveHolder::canCloseAsAdministrator`
  marks a holder only an elevated program may close - one started as
  administrator in the person's own session - and
  `CloseHoldersAsAdministrator(mountPoints, pids, force)` closes it through
  the elevated helper, after one consent prompt, and hands back what stayed
  and who holds the drive now. The elevated copy closes a program only while
  its own list shows it holding the drive and closable, so a program that
  went meanwhile, or a reused process number, is left alone.
- **Never a process Windows cannot run without.** `CloseHolder` and
  `canClose` leave out the processes Windows marks critical (csrss,
  lsass...), and on Windows a holder running under a system account
  (LocalSystem, LocalService, NetworkService, the window manager's) that is
  not the caller's own counts as a service. `CanCloseHolder` refuses such a
  program itself, and both checks refuse one whose account is not known:
  an administrator with the debug privilege on opens winlogon too, which
  not every Windows reports critical (the CI runner's did not). A program's
  account is its token's user or, where that is not readable, the session
  manager's (`WTSEnumerateProcessesW`, what Task Manager shows).
- **UltraCanvasElevatedFileOperations runs other modules' tasks as
  administrator.** `RegisterHelperTask(flag, task)` adds a task to the
  elevated helper that deletes protected files, and `RunElevatedTask(flag,
  arguments)` runs it in an elevated copy of the program - one consent
  prompt - and returns its exit code and report. Only a registered flag is
  ever started elevated. `ProcessIsElevated` now also asks the token's
  integrity level: a program started with a token restricted from an
  elevated one (`runas /trustlevel`) is a plain user's, and is offered the
  administrator's retry like one.
