# UltraCanvas/OS/MSWindows/UltraCanvasWindowsHostFileIcons.cpp

- **1.3.0** (2026-11-01) the shell is asked with HostFileIconProbeName, never the file's path, so ".exe" is the type's icon and not the first program's
- **1.2.0** a type no program is registered for answers no icon, not the shell's blank page, so the caller draws its own
- **1.1.0**
