- **An application is asked before its session ends on Windows and macOS too.**
  A logout, restart or shutdown calls `onApplicationExitRequest`, as a signal
  does on Linux, before the system ends the process; until now neither system's
  announcement was answered. An application without the callback ends as before.
  - **Windows:** the end of the session cannot be refused, and its shutdown
    screen shows *Saving…* while the callback runs. An installer that wants the
    program closed gets a `RequestExit()`.
  - **macOS:** *Quit* in the Dock and the application menu ask too. An
    application that refuses calls the logout off.
  - `SessionEndTest` covers each on its own system.
