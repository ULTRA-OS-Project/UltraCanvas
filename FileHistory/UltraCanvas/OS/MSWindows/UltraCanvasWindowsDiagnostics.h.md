# UltraCanvas/OS/MSWindows/UltraCanvasWindowsDiagnostics.h

- **1.3.2** (2027-01-02) A crash report says which thread crashed and where every other thread was, is also written as text beside the dump, and shows the program's own functions however deep the crash was in a library; threads that crash together make one report
- **1.3.1** a second process writes the crash dump (comment)
- **1.3.0** the crash reporter also reports abort(), std::terminate(), a corrupted heap and a stack overflow of the interface's thread
- **1.2.1** the dump folder's rule is UltraCanvasCrashDumpFolder() (comment)
- **1.2.0** ArmWindowsExitWatchdog / DisarmWindowsExitWatchdog
- **1.1.0** the crash report names functions from the COFF symbol table too
- **1.0.0**
