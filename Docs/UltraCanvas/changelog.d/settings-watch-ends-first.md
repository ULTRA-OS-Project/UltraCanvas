- **A program that ends without having run its main loop no longer aborts now
  and then.** The settings folder is watched on a thread of its own, and that
  watch was stopped at the end of the main loop only. For an application that
  never ran it (a test, a command-line call) a settings file changed at the
  last moment was reported to an application half destroyed: "pure virtual
  method called". The watch now ends with the windows
  (`UltraCanvasApplicationBase::DestroyWindows()`), while the application is
  still whole.
