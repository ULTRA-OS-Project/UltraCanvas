# UltraCanvas/include/UltraCanvasHardwareInfo.h

- **0.8.0** (2026-12-28) the report is in the interface's language (UltraLocalisation), its rows have an id that is the same in every one; HardwareSnapshot::warnings says which value is missing (HardwareWarning, HardwareNote) beside the technical reason
- **0.7.0** MemoryInfo::installedBytes: the memory in the machine, of which the system can use totalBytes; ListProcessMemory, GroupProcessMemory: the memory each program holds
- **0.6.0** ComputerForm, GetComputerForm: a laptop, a tablet, an all-in-one or a desktop
- **0.5.0** SystemInfo::productFamily; GetComputerModelName: the model as its owner knows it ("ThinkPad X1 Carbon Gen 9", not "20XW004AGE")
- **0.4.0** ListNetworkTraffic, TotalNetworkTraffic: what went over the network, each byte once (a VPN's bytes are its network card's too)
- **0.3.0** MemoryInfo::usage: what the memory is used for (applications, the system, the file cache, nothing), read again by RefreshSensors; DivideMemory
- **0.2.0** CPUInfo::utilizationPercent: the share of time the processors were busy between two readings (a snapshot and its RefreshSensors), from the platform's CPU time counters
- **0.1.0**
