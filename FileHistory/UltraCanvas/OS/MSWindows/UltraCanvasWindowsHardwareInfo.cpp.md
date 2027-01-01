# UltraCanvas/OS/MSWindows/UltraCanvasWindowsHardwareInfo.cpp

- **0.7.0** (2026-12-28) the notes on what is missing say which value it is (HardwareWarning)
- **0.6.0** the memory modules, slots and chassis are found again (ParseSmbiosTable); the memory installed (GetPhysicallyInstalledSystemMemory); QueryProcessMemory
- **0.5.1** the chassis types "All in one" and "Hand held", which were left empty
- **0.5.0** the product family (SystemFamily)
- **0.4.0** ReadNetworkTraffic: every adapter's totals, and which of them are hardware
- **0.3.1** Network: the bytes each adapter received and sent (they were always 0), read again by RefreshSensors with its link
- **0.3.0** ReadMemoryCounters: what the memory is used for, from GetPerformanceInfo
- **0.2.0** ReadCPUTimes: GetSystemTimes (the kernel time includes the idle time)
- **0.1.2** USB: a device property is read only as far as SetupAPI filled it (a string filling the buffer has no terminator), long ones read at their size, non-string ones as none
- **0.1.1** Wi-Fi: the WLAN record found by the adapter's GUID with braces and case aside (none was found, every adapter read as not joined); joined from the enumeration's state when the details are refused
- **0.1.0**
