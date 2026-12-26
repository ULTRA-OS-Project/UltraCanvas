- **Windows: a program that ended itself left no crash dump, no message and no
  log line.** The crash reporter was told only of faults: `abort()` - an
  exception nothing catches, a `std::thread` destroyed while it runs, a failed
  `assert()`, a GLib fatal error such as a block of memory it cannot get - and
  a corrupted heap go past it, and the window simply closed. ULTRA OS News
  Admin and UltraDesktop were reported crashing without a dump to look at
  afterwards. Both kinds now write the minidump and the report.
  - An abort's report gives its reason: the text of the C++ exception, also of
    one thrown on a worker thread, where the report used to say only where the
    unwinder was.
  - A stack overflow on the interface's thread has 128 KB kept back to be
    reported in, in place of the few kilobytes Windows leaves by itself.
  - Every report says how much memory the program and the whole system had in
    use, which tells a system that ran out from any other crash.
  - `CrashReporterTest`, on the Windows CI rows, crashes a program in each of
    these ways and checks that each leaves one dump and one report.
