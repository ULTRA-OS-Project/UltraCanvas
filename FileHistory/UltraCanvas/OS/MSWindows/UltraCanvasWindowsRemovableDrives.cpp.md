# UltraCanvas/OS/MSWindows/UltraCanvasWindowsRemovableDrives.cpp

- **1.2.2** (2026-12-27) a program's description from UltraCanvasWindowsFileDescription.h, where it moved
- **1.2.1** a program's account also from the session manager (WTSEnumerateProcessesW) when its token is not readable; CanCloseHolder refuses a system account not this process's own, and both CanClose* refuse a program whose account is not known
- **1.2.0** ListHolders (with the debug privilege when elevated; a session-0 holder, or one under a system account not this process's own, is a service), AdministratorWouldSeeMore, CanCloseHolder, CanCloseHolderAsAdministrator, CloseHolder (never a critical process), ForceRemove
- **1.1.0** the reasons a drive is not removed, and the labels beside it, go through Tr
- **1.0.0**
