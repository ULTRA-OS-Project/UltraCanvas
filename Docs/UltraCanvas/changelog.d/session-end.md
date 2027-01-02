- **Quit asks about unsaved work on macOS.** *Quit* in the application menu
  (Cmd+Q) and the Dock ended every application at once; unsaved changes were
  lost without a question. Every window is now asked to close, as by its close
  button, one after the other; *Cancel* keeps the application open.
  - `RequestQuit()` does it, for a *Quit* of one's own too, and an application
    that needs to answer in its own way sets `onQuitRequest`.
  - An application that stays in the background when its window closes ends, as
    *Quit* means.
  - The main loop now ends in its usual way, so what an application does after
    it is done after this *Quit* as well.
- **An application is asked before its session ends on Windows and macOS too.**
  A logout, restart or shutdown calls `onApplicationExitRequest`, as a signal
  does on Linux, before the system ends the process; until now neither system's
  announcement was answered. An application without the callback ends as before.
  - **Windows:** the end of the session cannot be refused, and its shutdown
    screen shows *Saving…* while the callback runs. An installer that wants the
    program closed gets a `RequestExit()`.
  - **macOS:** an application that refuses calls the logout off.
