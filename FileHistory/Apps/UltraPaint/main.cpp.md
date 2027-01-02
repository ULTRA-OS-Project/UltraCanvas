# Apps/UltraPaint/main.cpp

- **1.6.3** (2027-01-02) the timed copies of unsaved images run from the first window to the end of the main loop
- **1.6.2** (2027-01-02) told to quit without a question (a logout, a newer copy, the display gone), a copy of each unsaved image is kept and offered at the next start; SIGHUP is answered like SIGTERM
- **1.6.1** (2027-01-02) a signal to quit is answered by the main loop (RequestExitFromSignal); leaving from inside the handler could crash or hang
- **1.6.0** (2026-12-17) the browser build: the window fills the browser window, and follows it
- **1.5.0** the browser build: a main() for the page, one window, no single-instance lock
- **1.4.0** the fatal-error box in the person's language and in Unicode (the native dialog's MessageBoxW, not MessageBoxA)
- **1.3.0** a second start's images open as tabs of the window used last
- **1.2.0** one UltraPaint per user: a second start's images open in the running copy, a start without images brings it forward
- **1.1.1**
