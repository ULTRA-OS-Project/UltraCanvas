- **`UltraCanvasHardwareInfo` measures how busy the processors are.**
  `CPUInfo::utilizationPercent` is the share of time all the cores were busy
  between a snapshot's previous reading and this one, 0 to 100: a `Capture`
  keeps the platform's CPU time counters (`cpuBusyTime`, `cpuTotalTime`) and
  each `RefreshSensors` works the figure out since the reading before. The
  counters come from a new backend call, `ReadCPUTimes` - `/proc/stat` on
  Linux, `GetSystemTimes` on Windows, `host_statistics(HOST_CPU_LOAD_INFO)` on
  macOS; Android and the web have none and leave the figure empty. Before,
  Windows had no processor load at all and Linux and macOS only the 1-minute
  load average (`loadPercent`, unchanged), which lags and can pass 100.
  `CPUUtilization(previousBusy, previousTotal, busy, total)` is the arithmetic
  on its own; the text report has an "Utilisation" row and the JSON a
  `utilizationPercent` field. Tested by `Tests/HardwareInfoTest.cpp`.
