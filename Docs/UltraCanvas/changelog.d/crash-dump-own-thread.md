- **Windows: a program whose stack had overflowed could hang instead of
  ending.** The crash reporter wrote the crash dump on the crashed thread, on
  the little stack that was left. A thread of the reporter's own, started
  while the program is healthy, writes it now, for every kind of crash.
