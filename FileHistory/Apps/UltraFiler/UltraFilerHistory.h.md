# Apps/UltraFiler/UltraFilerHistory.h

- **1.4.0** (2026-12-26) Forget: only what was deleted leaves the lists. An entry whose drive was not connected was dropped for good (ForgetMissing, Paths)
- **1.3.0** ShownPaths: the lists without touching the disk; SetMissing / ForgetMissing, which entries are gone being found out on a worker thread
- **1.2.0** the system's own recent files join the lists (SetSystemItems, a merged Paths()); Clear / ClearAll remember when, so they hide those too
- **1.1.1** a name outside the Windows code page is no longer forgotten
