# Apps/UltraMail/main.cpp

- **0.12.0** (2026-12-28) every text goes through Tr
- **0.11.0** closed while mail is being fetched, it ends in order instead of crashing (WaitForWorkers)
- **0.10.0** the interface texts go through Tr / TrF / TrN (UltraLocalisation)
- **0.9.0** --minimized: started in the background, the window minimized (UltraDesktop's "start with the desktop")
- **0.8.0** the vault opens before the mailbox, and a Primary Password is asked for first; the data folder made owner-only before anything is written
- **0.7.1** the data folder is Application Support on macOS (UltraMailPaths.h), and a folder left in ~/.local/share there is moved into place once
- **0.7.0** one UltraMail per user: a second start brings the first one's window forward instead of opening another copy
- **0.6.2** WinMain: Windows Release builds have no console window
- **0.6.1** says whether the system fonts were ready at the start
- **0.6.0** the timing trace: each step of the start, with its time, on the console and in trace.log (UltraMailTrace.h)
- **0.5.2** the data folder's location is read as UTF-8
