// Apps/UltraDesktop/ui/UltraDesktopSystemReading.cpp
// The system monitor's and the memory widget's readings. See the header.
// Version: 0.2.0 - what the memory is used for
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopSystemReading.h"

#include "UltraCanvasDataFolder.h"   // DataFolderHome
#include "UltraCanvasHardwareInfo.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;

namespace UltraDesktop {

std::optional<double> MemoryPercent(const SystemReading& reading) {
    if (reading.memoryTotal == 0) return std::nullopt;
    return std::clamp(100.0 * static_cast<double>(reading.memoryUsed) / static_cast<double>(reading.memoryTotal),
                      0.0, 100.0);
}

std::optional<double> DiskUsedPercent(const SystemReading& reading) {
    if (reading.diskTotal == 0) return std::nullopt;
    const uint64_t used = reading.diskTotal - std::min(reading.diskFree, reading.diskTotal);
    return 100.0 * static_cast<double>(used) / static_cast<double>(reading.diskTotal);
}

std::optional<MemoryShares> SharesOfMemory(const SystemReading& reading) {
    if (reading.memoryTotal == 0 || !reading.memoryUsage) return std::nullopt;
    auto share = [&reading](uint64_t bytes) {
        return std::clamp(100.0 * static_cast<double>(bytes) / static_cast<double>(reading.memoryTotal), 0.0, 100.0);
    };
    const MemoryUsage& usage = *reading.memoryUsage;
    return MemoryShares{share(usage.applicationBytes), share(usage.systemBytes), share(usage.cacheBytes),
                        share(usage.freeBytes)};
}

struct SystemSampler::State {
    HardwareSnapshot snapshot;
    bool captured = false;
    std::string home;
};

SystemSampler::SystemSampler() : state_(std::make_unique<State>()) {}
SystemSampler::~SystemSampler() = default;

SystemReading SystemSampler::Read() {
    State& s = *state_;
    if (!s.captured) {
        // The inventory once; the CPU time counters are read with it.
        s.snapshot = UltraCanvasHardwareInfo::Capture(HardwareQuery::CPU | HardwareQuery::Memory |
                                                      HardwareQuery::Sensors, true);
        s.captured = true;
        s.home = DataFolderHome();
    } else {
        UltraCanvasHardwareInfo::RefreshSensors(s.snapshot);
    }
    SystemReading reading;
    reading.cpuPercent = s.snapshot.cpu.utilizationPercent;
    reading.cpuMeasured = s.snapshot.cpu.cpuTotalTime > 0;
    reading.logicalCores = s.snapshot.cpu.logicalCores;
    reading.memoryTotal = s.snapshot.memory.totalBytes;
    reading.memoryUsed = s.snapshot.memory.usedBytes;
    if (reading.memoryUsed == 0 && reading.memoryTotal >= s.snapshot.memory.availableBytes &&
        s.snapshot.memory.availableBytes > 0) {
        reading.memoryUsed = reading.memoryTotal - s.snapshot.memory.availableBytes;
    }
    reading.memoryUsage = s.snapshot.memory.usage;
    if (reading.memoryUsage) {
        reading.memoryUsed = reading.memoryUsage->applicationBytes + reading.memoryUsage->systemBytes;
    }
    if (!s.home.empty()) {
        std::error_code error;
        const std::filesystem::space_info space = std::filesystem::space(PathFromUtf8(s.home), error);
        if (!error && space.capacity != static_cast<std::uintmax_t>(-1)) {
            reading.diskPath = s.home;
            reading.diskTotal = static_cast<uint64_t>(space.capacity);
            reading.diskFree = static_cast<uint64_t>(space.available);
        }
    }
    // The first reading has no processor figure yet, but counters were read.
    reading.ok = s.snapshot.cpu.cpuTotalTime > 0 || reading.memoryTotal > 0 || reading.diskTotal > 0;
    return reading;
}

} // namespace UltraDesktop
