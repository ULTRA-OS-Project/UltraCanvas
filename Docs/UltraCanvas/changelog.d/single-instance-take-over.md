- **`UltraCanvasSingleInstance`: a newer build takes over from an older copy**
  (1.8.0). `TakeOverOlderCopies(version, endCopiesThatCannotYield)` before
  `Claim()`: the start asks the running copy on `<appId>.yield`; one of an
  older version answers, refuses further `show` requests and quits
  (`RequestExit`, or `SetOnYield`), and `Claim()` answers `First` once it
  has gone (`TookOver()`). A copy built before there was a take-over cannot
  be asked; with the flag it is ended - the endpoint on the bus longest,
  only when it still cannot be asked on the next try, and never while
  another copy answered. `CompareVersions` compares two versions part by
  part. For applications kept running in the background, whose old build
  otherwise outlived every update.
- **`UltraCanvasDesktopShell::KillProcess(processId, &error)`** (1.18.0):
  "End task" for a program known by its process id rather than a window.
