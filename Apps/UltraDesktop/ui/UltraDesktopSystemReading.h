// Apps/UltraDesktop/ui/UltraDesktopSystemReading.h
// What the system monitor and memory widgets show, with no UI: how busy the
// processors are, how much memory is in use and what for, and how full the disk with the home folder
// is - read through UltraCanvasHardwareInfo (CPU time counters, free memory)
// and std::filesystem::space, so every platform the framework probes is
// covered the same way. The network's rates come from the desktop's own
// traffic history (UltraDesktopTraffic.h), not from here.
//
// A SystemSampler keeps the hardware snapshot between readings: the first
// Read captures it (and has no processor figure yet - one reading of the CPU
// time counters has nothing to compare with), every later one re-reads only
// the live values. Read blocks briefly (it reads /proc, GetSystemTimes,
// host_statistics and the volume's size): for a worker thread.
// Version: 0.2.0 - what the memory is used for (memoryUsage, SharesOfMemory)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasHardwareInfo.h"   // MemoryUsage: plain figures, no UI

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace UltraDesktop {

struct SystemReading {
    bool ok = false;                       // something could be read
    std::optional<double> cpuPercent;      // busy share since the reading before, 0..100
    bool cpuMeasured = false;              // the platform has CPU time counters (not Android, not the web)
    int logicalCores = 0;
    uint64_t memoryTotal = 0;              // bytes
    // Applications and system together where the platform divides the memory,
    // so the figure is the sum of the memory widget's lines; else what is not
    // available.
    uint64_t memoryUsed = 0;
    std::optional<UltraCanvas::MemoryUsage> memoryUsage;   // applications, system, cache, unused
    std::string diskPath;                  // the folder whose volume is measured: the home folder
    uint64_t diskTotal = 0;                // bytes
    uint64_t diskFree = 0;                 // available to the person (not to the system's reserve)
};

// The share of the memory in use and of the disk filled, 0..100; nothing
// when the total is not known.
std::optional<double> MemoryPercent(const SystemReading& reading);
std::optional<double> DiskUsedPercent(const SystemReading& reading);

// What the memory is used for as shares of all of it, 0..100: the memory
// widget's lines. Nothing when the platform does not say.
struct MemoryShares {
    double applications = 0;
    double system = 0;
    double cache = 0;
    double unused = 0;
};
std::optional<MemoryShares> SharesOfMemory(const SystemReading& reading);

class SystemSampler {
public:
    SystemSampler();
    ~SystemSampler();
    SystemReading Read();

private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace UltraDesktop
