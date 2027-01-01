# UltraCanvas/core/UltraCanvasZipPackage.cpp

- **1.4.3** (2026-12-12) the read callback of OpenFromMemory is UltraCanvasZipMemoryRead.h's, shared with the eBook and spreadsheet readers
- **1.4.2** OpenFromMemory reads through a callback of its own: miniz's adds an offset from a damaged directory to the buffer unchecked (found by ZipPackageFuzzer in CI)
- **1.4.1** ReadEntry refuses an entry that claims more than its compressed bytes can hold
- **1.4.0** ReadEntry checks an entry's declared size against the in-memory limit (SetMaxEntrySize) before miniz allocates it (found by ODGReaderFuzzer)
- **1.3.0** UCZipInflateRaw
- **1.2.0**
