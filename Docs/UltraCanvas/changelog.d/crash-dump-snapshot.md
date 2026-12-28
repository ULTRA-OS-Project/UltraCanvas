- **Windows: a crashed program could hang instead of ending.** Writing the
  crash dump suspended every other thread; when one of them was just allocating
  memory or loading a library, the program waited for it for good, with no
  report and an empty dump. The dump is written from a snapshot of the program
  now, which suspends nothing. `CrashReporterTest` crashes a program while four
  threads allocate without a pause.
