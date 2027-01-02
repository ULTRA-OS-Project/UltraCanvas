# UltraCanvas/OS/Linux/UltraCanvasLinuxHardwareInfo.cpp

- **0.7.0** (2026-12-28) the memory installed, its slots and modules without root, from the device manager's database (ReadUdevMemory); the notes on what is missing say which value it is (HardwareWarning)
- **0.6.0** QueryProcessMemory: the anonymous memory of each process
- **0.5.0** the product family (DMI)
- **0.4.0** ReadNetworkTraffic: the adapters' totals, hardware being what has a device
- **0.3.0** ReadMemoryCounters: what the memory is used for, from /proc/meminfo
- **0.2.0** ReadCPUTimes: the busy and all time of /proc/stat's "cpu" line
- **0.1.1** pci.ids / usb.ids ids parsed from a named string: the end pointer strtoul returned read a destroyed temporary
- **0.1.0**
