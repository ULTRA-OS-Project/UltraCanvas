# UltraCanvas/OS/MSWindows/UltraCanvasWindowsDiagnostics.cpp

- **1.3.2** (2027-01-02) A crash report says which thread crashed and where every other thread was, is also written as text beside the dump, and shows the program's own functions however deep the crash was in a library; threads that crash together make one report
- **1.3.1** a second process writes the crash dump: written by the crashed one, it hung for good when another thread was allocating or loading a library
- **1.3.0** a program that ends itself (abort(), std::terminate(), a GLib fatal error) and a corrupted heap are reported and dumped too: neither reaches the unhandled-exception filter. A stack overflow of the interface's thread leaves the filter room to run. The report says how much memory the program and the system had in use
- **1.2.1** the crash dump folder's rule is UltraCanvasCrashDumpFolder() (its own header), so tools can show the user the same folder; a custom folder gets its parents created too
- **1.2.0** the exit watchdog: a process whose main loop ended but which does not end is reported and ended
- **1.1.0** the crash report's function names also come from the module file's COFF symbol table: an application's .exe, lambdas, anonymous namespaces
- **1.0.1** the crash dump folder, FONTCONFIG_FILE and the debug log path read as UTF-8 (GetEnvUtf8); Widen then sees the UTF-8 it expects
- **1.0.0**
