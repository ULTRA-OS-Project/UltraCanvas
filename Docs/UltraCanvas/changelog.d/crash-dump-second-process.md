- **Windows: a crashed program could hang instead of ending.** Writing the
  crash dump stopped every other thread; when one of them was just allocating
  memory or loading a library, the program waited for it for good, with no
  report and an empty dump. A second process writes the dump now: the program
  itself, started once more for only that. `CrashReporterTest` crashes a
  program while four threads allocate without a pause.
