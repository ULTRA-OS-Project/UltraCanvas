- **`UltraCanvasHardwareInfo` says what the memory is used for.**
  `MemoryInfo::usage` divides the installed memory into applications, the
  system, the file cache and what is free - four parts that add up to
  `totalBytes` - from `/proc/meminfo` on Linux, `GetPerformanceInfo` on
  Windows and `host_statistics64` on macOS; it is empty where there is no
  native backend. `RefreshSensors` reads it again, and the swap figures with
  it, which until now kept their first reading on Windows and macOS. The
  report has a row for each part and the JSON export a `usage` object;
  `DivideMemory` is the arithmetic on its own.
