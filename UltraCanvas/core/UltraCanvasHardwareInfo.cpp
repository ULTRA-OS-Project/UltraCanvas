// core/UltraCanvasHardwareInfo.cpp
// Platform-independent half of the hardware inventory: capture orchestration,
// snapshot caching, identifier masking, the display report and its text/JSON
// renderings. Every value shown here is read by a platform backend under
// OS/<Platform>/ - this file never touches the machine directly.
// Version: 0.8.0 - the report in the interface's language, sizes and numbers as it writes them; ids for its
//                  rows; a kind of core and a USB controller is a group of its own
// Version: 0.7.0 - the memory installed and what of it is reserved for hardware, in the report and the
//                  JSON; ListProcessMemory, GroupProcessMemory; ParseSmbiosTable
// Version: 0.6.0 - GetComputerForm
// Version: 0.5.0 - GetComputerModelName; the product family in the JSON
// Version: 0.4.0 - ListNetworkTraffic, TotalNetworkTraffic
// Version: 0.3.0 - what the memory is used for (DivideMemory), in the report and the JSON
// Version: 0.2.0 - CPU utilisation between a snapshot's readings (CPUUtilization, ReadCPUTimes);
//                  the report's Utilisation row
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasHardwareInfoBackend.h"
#include "DataFormats/UltraCanvasJSON.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <initializer_list>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>

namespace UltraCanvas {

// ===== LOCAL HELPERS =====
namespace {

int64_t NowUnixSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

// ASCII letters only: file names are compared, and theirs beyond ASCII come
// from the same system in the same spelling.
std::string ToLowerAscii(std::string text) {
    for (char& ch : text)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return text;
}

int64_t NowMilliseconds() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

std::string TrimCopy(const std::string& text) {
    size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return std::string();
    size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::string JoinStrings(const std::vector<std::string>& parts, const std::string& separator) {
    std::string result;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) result += separator;
        result += parts[i];
    }
    return result;
}

// As the interface's language writes it: "9,85" in a German one.
std::string FormatDouble(double value, int decimals) {
    return UltraLocalisation::FormatNumber(value, decimals, /*grouped*/ false);   // locale-ok: shown to a person
}

// A snapshot is cached whole, with the flags it was captured under: a later
// request for a subset is served from it, a request for a category it does not
// carry re-probes. Guarded because a monitor thread and the UI thread commonly
// ask at the same time.
std::mutex               g_stateMutex;
HardwareInfoOptions      g_options;
HardwareSnapshot         g_cachedSnapshot;
HardwareQuery            g_cachedQuery = HardwareQuery::Nothing;
int64_t                  g_cachedAtMs  = 0;

// Reduce a snapshot to the categories a caller asked for. A cached snapshot is
// often broader than the request; returning it whole would make Capture's answer
// depend on what some other caller happened to ask for a moment earlier.
void TrimSnapshotTo(HardwareSnapshot& snapshot, HardwareQuery what) {
    if (!HasQuery(what, HardwareQuery::System))    snapshot.system = SystemInfo();
    if (!HasQuery(what, HardwareQuery::CPU))       snapshot.cpu = CPUInfo();
    if (!HasQuery(what, HardwareQuery::Memory))    snapshot.memory = MemoryInfo();
    if (!HasQuery(what, HardwareQuery::GPU))       snapshot.gpus.clear();
    if (!HasQuery(what, HardwareQuery::NPU))       snapshot.npus.clear();
    if (!HasQuery(what, HardwareQuery::Storage))   snapshot.storage.clear();
    if (!HasQuery(what, HardwareQuery::Network))   snapshot.network.clear();
    if (!HasQuery(what, HardwareQuery::USB))     { snapshot.usbControllers.clear();
                                                   snapshot.usbDevices.clear(); }
    if (!HasQuery(what, HardwareQuery::Bluetooth)) snapshot.bluetoothAdapters.clear();
    snapshot.captured = what;
}

void MaskIdentifiersInPlace(HardwareSnapshot& snapshot) {
    for (auto& module : snapshot.memory.modules)
        module.serialNumber = UltraCanvasHardwareInfo::MaskIdentifier(module.serialNumber);
    for (auto& device : snapshot.storage)
        device.serialNumber = UltraCanvasHardwareInfo::MaskIdentifier(device.serialNumber);
    for (auto& interfaceInfo : snapshot.network) {
        interfaceInfo.macAddress = UltraCanvasHardwareInfo::MaskIdentifier(interfaceInfo.macAddress);
        if (interfaceInfo.wifi)
            interfaceInfo.wifi->bssid = UltraCanvasHardwareInfo::MaskIdentifier(interfaceInfo.wifi->bssid);
    }
    for (auto& device : snapshot.usbDevices)
        device.serialNumber = UltraCanvasHardwareInfo::MaskIdentifier(device.serialNumber);
    for (auto& adapter : snapshot.bluetoothAdapters) {
        adapter.address = UltraCanvasHardwareInfo::MaskIdentifier(adapter.address);
        for (auto& device : adapter.devices)
            device.address = UltraCanvasHardwareInfo::MaskIdentifier(device.address);
    }
}

} // namespace

// ===== x86 FEATURE DETECTION =====
// Guarded on the architecture, never on the compiler: MSYS2's CLANGARM64
// toolchain defines __clang__, and a "GCC or MSVC" split would ask an ARM64
// target for __cpuidex on a CPU that has no CPUID at all.
#if defined(__i386__) || defined(__x86_64__) || defined(_M_IX86) || defined(_M_X64)
    #define ULTRACANVAS_HARDWAREINFO_HAS_CPUID 1
#endif

#if defined(ULTRACANVAS_HARDWAREINFO_HAS_CPUID)
    #if defined(__GNUC__) || defined(__clang__)
        // GCC's and clang's own header, preferred over hand-written asm because
        // it gets the 32-bit-PIC EBX save/restore right.
        #include <cpuid.h>
    #elif defined(_MSC_VER)
        #include <intrin.h>
    #endif
#endif

namespace HardwareInfoBackend {
namespace {

#if defined(ULTRACANVAS_HARDWAREINFO_HAS_CPUID)
// Inside the guard: off x86 the body of ReadX86CpuFeatures is compiled out,
// which would leave these defined and unused.
bool CpuIdRaw(unsigned int leaf, unsigned int subleaf, unsigned int out[4]) {
    #if defined(__GNUC__) || defined(__clang__)
    return __get_cpuid_count(leaf, subleaf, &out[0], &out[1], &out[2], &out[3]) != 0;
    #elif defined(_MSC_VER)
    __cpuidex(reinterpret_cast<int*>(out), static_cast<int>(leaf), static_cast<int>(subleaf));
    return true;
    #else
    (void)leaf; (void)subleaf; (void)out;
    return false;
    #endif
}

bool Bit(unsigned int value, int index) { return (value & (1u << index)) != 0; }
#endif

} // namespace

bool ReadX86CpuFeatures(X86CpuFeatures& out) {
#if defined(ULTRACANVAS_HARDWAREINFO_HAS_CPUID)
    unsigned int registers[4] = {};
    if (!CpuIdRaw(0, 0, registers)) return false;
    const unsigned int maxLeaf = registers[0];

    if (maxLeaf >= 1 && CpuIdRaw(1, 0, registers)) {
        const unsigned int ecx = registers[2];
        out.sse3    = Bit(ecx, 0);   out.pclmul = Bit(ecx, 1);
        out.ssse3   = Bit(ecx, 9);   out.fma    = Bit(ecx, 12);
        out.cx16    = Bit(ecx, 13);  out.sse41  = Bit(ecx, 19);
        out.sse42   = Bit(ecx, 20);  out.movbe  = Bit(ecx, 22);
        out.popcnt  = Bit(ecx, 23);  out.aes    = Bit(ecx, 25);
        out.osxsave = Bit(ecx, 27);  out.avx    = Bit(ecx, 28);
        out.f16c    = Bit(ecx, 29);
    }
    if (maxLeaf >= 7 && CpuIdRaw(7, 0, registers)) {
        const unsigned int ebx = registers[1];
        const unsigned int ecx = registers[2];
        out.bmi1       = Bit(ebx, 3);   out.avx2       = Bit(ebx, 5);
        out.bmi2       = Bit(ebx, 8);   out.avx512f    = Bit(ebx, 16);
        out.avx512dq   = Bit(ebx, 17);  out.avx512cd   = Bit(ebx, 28);
        out.sha        = Bit(ebx, 29);  out.avx512bw   = Bit(ebx, 30);
        out.avx512vl   = Bit(ebx, 31);
        out.gfni       = Bit(ecx, 8);   out.vaes       = Bit(ecx, 9);
        out.vpclmulqdq = Bit(ecx, 10);  out.avx512vnni = Bit(ecx, 11);
    }
    if (CpuIdRaw(0x80000000u, 0, registers) && registers[0] >= 0x80000001u &&
        CpuIdRaw(0x80000001u, 0, registers)) {
        out.lahf  = Bit(registers[2], 0);
        out.lzcnt = Bit(registers[2], 5);
    }
    return true;
#else
    (void)out;
    return false;
#endif
}

int X86MicroarchitectureLevel(const X86CpuFeatures& features) {
    const bool v2 = features.cx16 && features.lahf && features.popcnt && features.sse3 &&
                    features.ssse3 && features.sse41 && features.sse42;
    const bool v3 = v2 && features.avx && features.avx2 && features.bmi1 && features.bmi2 &&
                    features.f16c && features.fma && features.lzcnt && features.movbe &&
                    features.osxsave;
    const bool v4 = v3 && features.avx512f && features.avx512bw && features.avx512cd &&
                    features.avx512dq && features.avx512vl;
    if (v4) return 4;
    if (v3) return 3;
    if (v2) return 2;
    return 1;
}

void AppendX86FeatureNames(const X86CpuFeatures& features, std::vector<std::string>& out) {
    struct Named { bool present; const char* name; };
    const Named named[] = {
        { features.sse3,       "SSE3"       },
        { features.ssse3,      "SSSE3"      },
        { features.sse41,      "SSE4.1"     },
        { features.sse42,      "SSE4.2"     },
        { features.avx,        "AVX"        },
        { features.avx2,       "AVX2"       },
        { features.fma,        "FMA"        },
        { features.f16c,       "F16C"       },
        { features.bmi1,       "BMI1"       },
        { features.bmi2,       "BMI2"       },
        { features.popcnt,     "POPCNT"     },
        { features.aes,        "AES"        },
        { features.pclmul,     "PCLMULQDQ"  },
        { features.sha,        "SHA"        },
        // The ones that bite: present on the build machine and absent here is
        // how a -march=native binary earns an illegal-instruction fault.
        { features.gfni,       "GFNI"       },
        { features.vaes,       "VAES"       },
        { features.vpclmulqdq, "VPCLMULQDQ" },
        { features.avx512f,    "AVX512F"    },
        { features.avx512bw,   "AVX512BW"   },
        { features.avx512cd,   "AVX512CD"   },
        { features.avx512dq,   "AVX512DQ"   },
        { features.avx512vl,   "AVX512VL"   },
        { features.avx512vnni, "AVX512VNNI" }
    };
    for (const Named& entry : named)
        if (entry.present) out.push_back(entry.name);
}

} // namespace HardwareInfoBackend

// ===== STRUCT METHODS =====

std::string CPUCacheInfo::Describe() const {
    std::ostringstream out;
    out << "L" << level << " " << UltraCanvasHardwareInfo::ToString(type);
    out << ", ";
    if (instanceCount > 1)
        out << instanceCount << " x " << UltraCanvasHardwareInfo::FormatBytes(sizeBytes);
    else
        out << UltraCanvasHardwareInfo::FormatBytes(sizeBytes);
    if (associativity > 0) out << ", " << associativity << "-way";
    else if (associativity < 0) out << ", fully associative";
    if (lineSizeBytes > 0) out << ", " << lineSizeBytes << " B line";
    return out.str();
}

uint64_t CPUInfo::TotalCacheSize(int level) const {
    uint64_t total = 0;
    for (const auto& cache : caches) {
        if (cache.level != level) continue;
        total += cache.sizeBytes * static_cast<uint64_t>(cache.instanceCount > 0 ? cache.instanceCount : 1);
    }
    return total;
}

bool CPUInfo::HasInstructionSet(const std::string& name) const {
    return std::any_of(instructionSets.begin(), instructionSets.end(),
                       [&name](const std::string& entry) {
                           if (entry.size() != name.size()) return false;
                           for (size_t i = 0; i < entry.size(); ++i) {
                               if (std::tolower(static_cast<unsigned char>(entry[i])) !=
                                   std::tolower(static_cast<unsigned char>(name[i]))) return false;
                           }
                           return true;
                       });
}

// ===== OPTIONS =====

void UltraCanvasHardwareInfo::SetOptions(const HardwareInfoOptions& options) {
    std::lock_guard<std::mutex> lock(g_stateMutex);
    g_options = options;
    // The cache holds values shaped by the old options (masked or not, sensors
    // or not), so it cannot answer for the new ones.
    g_cachedQuery = HardwareQuery::Nothing;
    g_cachedAtMs = 0;
}

HardwareInfoOptions UltraCanvasHardwareInfo::GetOptions() {
    std::lock_guard<std::mutex> lock(g_stateMutex);
    return g_options;
}

// ===== BACKEND REFLECTION =====

std::string UltraCanvasHardwareInfo::GetBackendName() {
    return HardwareInfoBackend::BackendName();
}

bool UltraCanvasHardwareInfo::IsAvailable() {
    return HardwareInfoBackend::IsAvailable();
}

// ===== CAPTURE =====

HardwareSnapshot UltraCanvasHardwareInfo::Capture(HardwareQuery what, bool forceRefresh) {
    HardwareInfoOptions options;
    {
        std::lock_guard<std::mutex> lock(g_stateMutex);
        options = g_options;
        // The cached snapshot answers only when it covers every category asked
        // for - HasQuery would accept a single shared bit and hand back a
        // snapshot with the rest of the request missing.
        const bool cacheCoversRequest =
            (static_cast<uint32_t>(g_cachedQuery) & static_cast<uint32_t>(what)) ==
            static_cast<uint32_t>(what);
        if (!forceRefresh && options.cacheLifetimeMs > 0 && cacheCoversRequest &&
            (NowMilliseconds() - g_cachedAtMs) < options.cacheLifetimeMs) {
            HardwareSnapshot served = g_cachedSnapshot;
            TrimSnapshotTo(served, what);
            return served;
        }
    }

    const bool sensors = options.includeSensors && HasQuery(what, HardwareQuery::Sensors);

    HardwareSnapshot snapshot;
    snapshot.capturedAtUnixSeconds = NowUnixSeconds();
    snapshot.captured = what;

    if (HasQuery(what, HardwareQuery::System))
        HardwareInfoBackend::QuerySystem(snapshot.system, snapshot.warnings);
    if (HasQuery(what, HardwareQuery::CPU)) {
        HardwareInfoBackend::QueryCPU(snapshot.cpu, sensors, snapshot.warnings);
        // The counters the next RefreshSensors works the utilisation out from.
        if (sensors) {
            uint64_t busy = 0, total = 0;
            if (HardwareInfoBackend::ReadCPUTimes(busy, total)) {
                snapshot.cpu.cpuBusyTime = busy;
                snapshot.cpu.cpuTotalTime = total;
            }
        }
    }
    if (HasQuery(what, HardwareQuery::Memory)) {
        HardwareInfoBackend::QueryMemory(snapshot.memory, snapshot.warnings);
        HardwareInfoBackend::SettleInstalledMemory(snapshot.memory);
    }
    if (HasQuery(what, HardwareQuery::GPU))
        HardwareInfoBackend::QueryGPUs(snapshot.gpus, sensors, snapshot.warnings);
    if (HasQuery(what, HardwareQuery::NPU))
        HardwareInfoBackend::QueryNPUs(snapshot.npus, sensors, snapshot.warnings);
    if (HasQuery(what, HardwareQuery::Storage))
        HardwareInfoBackend::QueryStorage(snapshot.storage, sensors, snapshot.warnings);
    if (HasQuery(what, HardwareQuery::Network))
        HardwareInfoBackend::QueryNetwork(snapshot.network, snapshot.warnings);
    if (HasQuery(what, HardwareQuery::USB))
        HardwareInfoBackend::QueryUSB(snapshot.usbControllers, snapshot.usbDevices,
                                      options.includeUsbHubs, snapshot.warnings);
    if (HasQuery(what, HardwareQuery::Bluetooth))
        HardwareInfoBackend::QueryBluetooth(snapshot.bluetoothAdapters, snapshot.warnings);

    if (options.maskIdentifiers) MaskIdentifiersInPlace(snapshot);

    // Backends report what they find; duplicated warnings from repeated probes
    // (one per drive, say) would bury the distinct ones.
    std::sort(snapshot.warnings.begin(), snapshot.warnings.end());
    snapshot.warnings.erase(std::unique(snapshot.warnings.begin(), snapshot.warnings.end()),
                            snapshot.warnings.end());

    {
        std::lock_guard<std::mutex> lock(g_stateMutex);
        g_cachedSnapshot = snapshot;
        g_cachedQuery = what;
        g_cachedAtMs = NowMilliseconds();
    }
    return snapshot;
}

void UltraCanvasHardwareInfo::RefreshSensors(HardwareSnapshot& snapshot) {
    {
        std::lock_guard<std::mutex> lock(g_stateMutex);
        if (!g_options.includeSensors) return;
    }
    HardwareInfoBackend::RefreshSensors(snapshot);
    if (snapshot.Has(HardwareQuery::CPU)) {
        uint64_t busy = 0, total = 0;
        if (HardwareInfoBackend::ReadCPUTimes(busy, total)) {
            const std::optional<double> share =
                    CPUUtilization(snapshot.cpu.cpuBusyTime, snapshot.cpu.cpuTotalTime, busy, total);
            if (share) snapshot.cpu.utilizationPercent = share;
            snapshot.cpu.cpuBusyTime = busy;
            snapshot.cpu.cpuTotalTime = total;
        }
    }
    snapshot.capturedAtUnixSeconds = NowUnixSeconds();
}

std::optional<double> UltraCanvasHardwareInfo::CPUUtilization(uint64_t previousBusy, uint64_t previousTotal,
                                                              uint64_t busy, uint64_t total) {
    if (previousTotal == 0 || total <= previousTotal || busy < previousBusy) return std::nullopt;
    const double share = 100.0 * static_cast<double>(busy - previousBusy) /
                         static_cast<double>(total - previousTotal);
    return std::clamp(share, 0.0, 100.0);
}

MemoryUsage UltraCanvasHardwareInfo::DivideMemory(uint64_t totalBytes, uint64_t applicationBytes,
                                                  uint64_t cacheBytes, uint64_t freeBytes) {
    MemoryUsage usage;
    uint64_t rest = totalBytes;
    auto take = [&rest](uint64_t wanted) {
        const uint64_t part = std::min(wanted, rest);
        rest -= part;
        return part;
    };
    usage.freeBytes = take(freeBytes);
    usage.cacheBytes = take(cacheBytes);
    usage.applicationBytes = take(applicationBytes);
    usage.systemBytes = rest;
    return usage;
}

// ===== MEMORY BY PROGRAM =====

std::vector<ProcessMemory> UltraCanvasHardwareInfo::ListProcessMemory() {
    std::vector<ProcessMemory> processes;
    HardwareInfoBackend::QueryProcessMemory(processes);
    return processes;
}

std::vector<ApplicationMemory> UltraCanvasHardwareInfo::GroupProcessMemory(
        const std::vector<ProcessMemory>& processes) {
    // A Windows path is the same in any case, and is told by its backslash.
    auto pathKey = [](const std::string& program) {
        return program.find('\\') != std::string::npos ? ToLowerAscii(program) : program;
    };
    // "/Applications/Browser.app/.../Browser Helper.app/Contents/MacOS/Browser Helper"
    // is the browser's: the outermost bundle, "" outside one.
    auto bundleOf = [](const std::string& program) {
        const size_t end = program.find(".app/Contents/");
        return end == std::string::npos ? std::string() : program.substr(0, end + 4);
    };

    std::vector<ApplicationMemory> applications;
    std::map<std::string, size_t> byProgram;                // path or bundle -> application
    std::map<std::string, std::vector<size_t>> byName;      // file name -> its applications
    auto add = [&applications](size_t index, const ProcessMemory& process) {
        applications[index].processIds.push_back(process.processId);
        applications[index].memoryBytes += *process.memoryBytes;
    };
    for (const ProcessMemory& process : processes) {
        if (!process.memoryBytes || process.program.empty()) continue;
        const std::string bundle = bundleOf(process.program);
        const std::string& program = bundle.empty() ? process.program : bundle;
        auto [found, isNew] = byProgram.try_emplace(pathKey(program), applications.size());
        if (isNew) {
            ApplicationMemory application;
            application.program = program;
            if (!bundle.empty()) {
                const size_t slash = bundle.find_last_of('/');
                application.name = bundle.substr(slash + 1, bundle.size() - slash - 1 - 4);
            }
            if (application.name.empty())
                application.name = process.description.empty() ? process.name : process.description;
            applications.push_back(std::move(application));
        }
        std::vector<size_t>& named = byName[ToLowerAscii(process.name)];
        if (std::find(named.begin(), named.end(), found->second) == named.end()) named.push_back(found->second);
        add(found->second, process);
    }
    // Services of the system run the same program as the person's own ones,
    // but only of the latter is the program told: with one program of that
    // name the others are taken for it, with several or none they stay apart.
    std::map<std::string, size_t> pathless;
    for (const ProcessMemory& process : processes) {
        if (!process.memoryBytes || !process.program.empty()) continue;
        const std::string name = ToLowerAscii(process.name);
        const auto named = byName.find(name);
        if (named != byName.end() && named->second.size() == 1) {
            add(named->second.front(), process);
            continue;
        }
        auto [found, isNew] = pathless.try_emplace(name, applications.size());
        if (isNew) {
            ApplicationMemory application;
            application.name = process.description.empty() ? process.name : process.description;
            applications.push_back(std::move(application));
        }
        add(found->second, process);
    }
    std::sort(applications.begin(), applications.end(), [](const ApplicationMemory& a, const ApplicationMemory& b) {
        return a.memoryBytes != b.memoryBytes ? a.memoryBytes > b.memoryBytes : a.name < b.name;
    });
    return applications;
}

// ===== SMBIOS TABLE =====

namespace HardwareInfoBackend {

uint8_t SmbiosStructure::Byte(size_t offset) const { return offset < data.size() ? data[offset] : 0; }

uint16_t SmbiosStructure::Word(size_t offset) const {
    return offset + 1 < data.size() ? static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8)) : 0;
}

uint32_t SmbiosStructure::DWord(size_t offset) const {
    if (offset + 3 >= data.size()) return 0;
    return static_cast<uint32_t>(data[offset]) |
           (static_cast<uint32_t>(data[offset + 1]) << 8) |
           (static_cast<uint32_t>(data[offset + 2]) << 16) |
           (static_cast<uint32_t>(data[offset + 3]) << 24);
}

std::string SmbiosStructure::String(size_t offset) const {
    const uint8_t index = Byte(offset);
    if (index == 0 || index > strings.size()) return std::string();
    return strings[index - 1];
}

std::vector<SmbiosStructure> ParseSmbiosTable(const uint8_t* table, size_t length) {
    constexpr uint8_t kEndOfTable = 127;
    constexpr size_t kMostRecords = 4096;   // a malformed table does not run on for ever
    std::vector<SmbiosStructure> structures;
    size_t cursor = 0;
    while (cursor + 4 <= length && structures.size() < kMostRecords) {
        SmbiosStructure structure;
        structure.type = table[cursor];
        const size_t formattedLength = table[cursor + 1];
        if (formattedLength < 4 || cursor + formattedLength > length) break;
        structure.data.assign(table + cursor, table + cursor + formattedLength);
        cursor += formattedLength;

        // Its strings, each with a zero after it, and a zero after the last.
        // A record without strings ends in two zeros as well: skipping only
        // one put every record behind it a byte off, and the memory modules
        // usually come after such a record.
        while (cursor < length && table[cursor] != 0) {
            std::string text;
            while (cursor < length && table[cursor] != 0) text.push_back(static_cast<char>(table[cursor++]));
            ++cursor;
            const size_t first = text.find_first_not_of(" \t");
            structure.strings.push_back(first == std::string::npos
                                            ? std::string()
                                            : text.substr(first, text.find_last_not_of(" \t") - first + 1));
        }
        cursor += structure.strings.empty() ? 2 : 1;
        const bool last = structure.type == kEndOfTable;
        structures.push_back(std::move(structure));
        if (last) break;
    }
    return structures;
}

void SettleInstalledMemory(MemoryInfo& memory) {
    if (memory.installedBytes == 0)
        for (const MemoryModuleInfo& module : memory.modules) memory.installedBytes += module.sizeBytes;
    if (memory.installedBytes < memory.totalBytes) memory.installedBytes = 0;
}

} // namespace HardwareInfoBackend

// ===== SINGLE-CATEGORY CONVENIENCE =====

CPUInfo UltraCanvasHardwareInfo::GetCPU() {
    return Capture(HardwareQuery::CPU | HardwareQuery::Sensors).cpu;
}
MemoryInfo UltraCanvasHardwareInfo::GetMemory() {
    return Capture(HardwareQuery::Memory).memory;
}
SystemInfo UltraCanvasHardwareInfo::GetSystem() {
    return Capture(HardwareQuery::System).system;
}

std::string UltraCanvasHardwareInfo::GetComputerModelName(const SystemInfo& system) {
    const auto lowered = [](const std::string& text) {
        std::string lower;
        for (const char c : text) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return lower;
    };
    // What a board carries where its maker left the field as it came.
    const auto named = [&lowered](const std::string& text) {
        const std::string lower = lowered(text);
        for (const char* placeholder : {"", "system product name", "product name", "to be filled by o.e.m.",
                                        "o.e.m.", "oem", "default string", "not applicable", "not specified",
                                        "invalid", "unknown", "none", "n/a", "type1family", "type1productconfigid"}) {
            if (lower == placeholder) return false;
        }
        return true;
    };
    const std::string maker = lowered(system.manufacturer);
    if (maker.rfind("apple", 0) == 0) return "";   // "Mac14,2": no name anybody knows the machine by
    const std::string product = TrimCopy(system.productName);
    const std::string family = TrimCopy(system.productFamily);
    if (maker == "lenovo" && named(family)) return family;   // the product is a type number, "20XW004AGE"
    return named(product) ? product : std::string();
}

ComputerForm UltraCanvasHardwareInfo::GetComputerForm(const SystemInfo& system) {
    // "All In One", "All in one", "All-in-One": the letters alone.
    std::string type;
    for (const char c : system.chassisType) {
        if (std::isalnum(static_cast<unsigned char>(c))) type += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    const auto isOneOf = [&type](std::initializer_list<const char*> types) {
        return std::any_of(types.begin(), types.end(), [&type](const char* one) { return type == one; });
    };
    if (isOneOf({"laptop", "notebook", "subnotebook", "portable", "convertible", "detachable"})) return ComputerForm::Laptop;
    if (isOneOf({"tablet", "handheld"})) return ComputerForm::Tablet;
    if (type == "allinone") return ComputerForm::AllInOne;
    if (isOneOf({"desktop", "lowprofiledesktop", "pizzabox", "minitower", "tower", "spacesaving", "lunchbox",
                 "sealedcasepc", "minipc", "stickpc"})) {
        return ComputerForm::Desktop;
    }
    return ComputerForm::Unknown;
}
std::vector<GPUInfo> UltraCanvasHardwareInfo::ListGPUs() {
    return Capture(HardwareQuery::GPU | HardwareQuery::Sensors).gpus;
}
std::vector<NPUInfo> UltraCanvasHardwareInfo::ListNPUs() {
    return Capture(HardwareQuery::NPU | HardwareQuery::Sensors).npus;
}
std::vector<StorageDeviceInfo> UltraCanvasHardwareInfo::ListStorageDevices() {
    return Capture(HardwareQuery::Storage | HardwareQuery::Sensors).storage;
}
std::vector<NetworkInterfaceInfo> UltraCanvasHardwareInfo::ListNetworkInterfaces() {
    return Capture(HardwareQuery::Network).network;
}
std::vector<USBDeviceInfo> UltraCanvasHardwareInfo::ListUSBDevices() {
    return Capture(HardwareQuery::USB).usbDevices;
}
std::vector<USBControllerInfo> UltraCanvasHardwareInfo::ListUSBControllers() {
    return Capture(HardwareQuery::USB).usbControllers;
}
std::vector<BluetoothAdapterInfo> UltraCanvasHardwareInfo::ListBluetoothAdapters() {
    return Capture(HardwareQuery::Bluetooth).bluetoothAdapters;
}

std::vector<NetworkAdapterTraffic> UltraCanvasHardwareInfo::ListNetworkTraffic() {
    std::vector<NetworkAdapterTraffic> adapters;
    HardwareInfoBackend::ReadNetworkTraffic(adapters);
    return adapters;
}

NetworkTraffic UltraCanvasHardwareInfo::TotalNetworkTraffic(const std::vector<NetworkAdapterTraffic>& adapters) {
    NetworkTraffic hardware, busiest;
    for (const NetworkAdapterTraffic& adapter : adapters) {
        if (adapter.hardware) {
            hardware.bytesReceived += adapter.bytesReceived;
            hardware.bytesSent += adapter.bytesSent;
        } else {
            busiest.bytesReceived = std::max(busiest.bytesReceived, adapter.bytesReceived);
            busiest.bytesSent = std::max(busiest.bytesSent, adapter.bytesSent);
        }
    }
    return hardware.bytesReceived > 0 || hardware.bytesSent > 0 ? hardware : busiest;
}

// ===== FORMATTING =====

std::string UltraCanvasHardwareInfo::FormatBytes(uint64_t bytes) {
    // Binary multiples with the decimal names users read on a spec sheet, which
    // is what every OS information panel shows.
    using LocalisationDetail::Substitute;
    if (bytes < 1024ull) return Substitute(TrC("file size", "{0} B"), {std::to_string(bytes)});
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < 5) { value /= 1024.0; ++unit; }
    const int decimals = (value >= 100.0 || unit <= 1) ? 0 : (value >= 10.0 ? 1 : 2);
    const std::string number = FormatDouble(value, decimals);
    switch (unit) {
        case 1:  return Substitute(TrC("file size", "{0} KB"), {number});
        case 2:  return Substitute(TrC("file size", "{0} MB"), {number});
        case 3:  return Substitute(TrC("file size", "{0} GB"), {number});
        case 4:  return Substitute(TrC("file size", "{0} TB"), {number});
        default: return Substitute(TrC("file size", "{0} PB"), {number});
    }
}

std::string UltraCanvasHardwareInfo::FormatFrequencyMHz(double megahertz) {
    if (megahertz <= 0.0) return "-";
    if (megahertz >= 1000.0) return FormatDouble(megahertz / 1000.0, 2) + " GHz";
    return FormatDouble(megahertz, 0) + " MHz";
}

std::string UltraCanvasHardwareInfo::FormatTemperature(double celsius) {
    return FormatDouble(celsius, 1) + " \xC2\xB0" "C";
}

std::string UltraCanvasHardwareInfo::FormatBitrateMbps(double megabitsPerSecond) {
    if (megabitsPerSecond <= 0.0) return "-";
    if (megabitsPerSecond >= 1000.0) return FormatDouble(megabitsPerSecond / 1000.0, 1) + " Gb/s";
    return FormatDouble(megabitsPerSecond, 0) + " Mb/s";
}

std::string UltraCanvasHardwareInfo::FormatDuration(uint64_t seconds) {
    const uint64_t days = seconds / 86400;
    char clock[16];
    std::snprintf(clock, sizeof(clock), "%02d:%02d", static_cast<int>((seconds % 86400) / 3600),
                  static_cast<int>((seconds % 3600) / 60));
    if (days == 0) return clock;
    return TrN("{n} day", "{n} days", static_cast<long long>(days)) + ", " + clock;
}

std::string UltraCanvasHardwareInfo::MaskIdentifier(const std::string& value) {
    const std::string trimmed = TrimCopy(value);
    if (trimmed.empty()) return trimmed;

    // A MAC address is masked by octet, keeping the last two: a tail of four
    // raw characters would cut an octet in half and read as corruption.
    const bool looksLikeMac = trimmed.size() == 17 &&
                              trimmed[2] == ':' && trimmed[5] == ':' && trimmed[8] == ':' &&
                              trimmed[11] == ':' && trimmed[14] == ':';
    if (looksLikeMac) return "**:**:**:**" + trimmed.substr(11);

    // Otherwise keep the tail: enough to tell two drives apart or match a
    // label, too little to identify the machine.
    const size_t keep = trimmed.size() <= 4 ? 1 : 4;
    std::string masked(trimmed.size() - keep, '*');
    masked += trimmed.substr(trimmed.size() - keep);
    return masked;
}

// ===== ENUM NAMES =====

std::string UltraCanvasHardwareInfo::ToString(HardwareCategory category) {
    switch (category) {
        case HardwareCategory::System:    return "System";
        case HardwareCategory::CPU:       return "Processor";
        case HardwareCategory::GPU:       return "Graphics";
        case HardwareCategory::NPU:       return "AI accelerator";
        case HardwareCategory::Memory:    return "Memory";
        case HardwareCategory::Storage:   return "Storage";
        case HardwareCategory::Network:   return "Network";
        case HardwareCategory::USB:       return "USB";
        case HardwareCategory::Bluetooth: return "Bluetooth";
    }
    return "Unknown";
}

std::string UltraCanvasHardwareInfo::ToString(CPUCacheType type) {
    switch (type) {
        case CPUCacheType::Data:        return "data";
        case CPUCacheType::Instruction: return "instruction";
        case CPUCacheType::Unified:     return "unified";
        case CPUCacheType::Trace:       return "trace";
        case CPUCacheType::Unknown:     break;
    }
    return "cache";
}

std::string UltraCanvasHardwareInfo::ToString(GPUKind kind) {
    switch (kind) {
        case GPUKind::Integrated: return "Integrated";
        case GPUKind::Discrete:   return "Discrete";
        case GPUKind::Virtual:    return "Virtual";
        case GPUKind::Software:   return "Software";
        case GPUKind::Unknown:    break;
    }
    return "Unknown";
}

std::string UltraCanvasHardwareInfo::ToString(StorageBus bus) {
    switch (bus) {
        case StorageBus::NVMe:        return "NVMe";
        case StorageBus::SATA:        return "SATA";
        case StorageBus::SAS:         return "SAS";
        case StorageBus::SCSI:        return "SCSI";
        case StorageBus::IDE:         return "IDE";
        case StorageBus::USB:         return "USB";
        case StorageBus::Thunderbolt: return "Thunderbolt";
        case StorageBus::MMC:         return "eMMC";
        case StorageBus::SD:          return "SD";
        case StorageBus::Virtual:     return "Virtual";
        case StorageBus::Unknown:     break;
    }
    return "Unknown";
}

std::string UltraCanvasHardwareInfo::ToString(StorageMedia media) {
    switch (media) {
        case StorageMedia::HDD:     return "Hard disk";
        case StorageMedia::SSD:     return "Solid state";
        case StorageMedia::Optical: return "Optical";
        case StorageMedia::Flash:   return "Flash";
        case StorageMedia::RAM:     return "RAM disk";
        case StorageMedia::Unknown: break;
    }
    return "Unknown";
}

std::string UltraCanvasHardwareInfo::ToString(NetworkLinkType type) {
    switch (type) {
        case NetworkLinkType::Ethernet:  return "Ethernet";
        case NetworkLinkType::WiFi:      return "Wi-Fi";
        case NetworkLinkType::Loopback:  return "Loopback";
        case NetworkLinkType::Bluetooth: return "Bluetooth";
        case NetworkLinkType::Cellular:  return "Cellular";
        case NetworkLinkType::Virtual:   return "Virtual";
        case NetworkLinkType::Bridge:    return "Bridge";
        case NetworkLinkType::Tunnel:    return "Tunnel";
        case NetworkLinkType::Unknown:   break;
    }
    return "Unknown";
}

// ===== REPORT =====
namespace {

void AddRow(HardwarePropertyGroup& group, const std::string& id, const std::string& name,
            const std::string& value, const std::string& tooltip = std::string()) {
    // An empty value is a value the platform could not reach; a panel full of
    // blank rows reads as broken, so those rows are simply not emitted. What is
    // missing and why is in HardwareSnapshot::warnings.
    const std::string trimmed = TrimCopy(value);
    if (trimmed.empty()) return;
    // Drivers write "unknown" into sysfs attributes they cannot answer, and the
    // firmware has a chassis type for it; that is an absent value wearing a
    // word, and it belongs in the same bin as empty.
    const std::string word = ToLowerAscii(trimmed);
    if (word == "unknown" || word == "n/a" || word == "undefined" || word == "not specified") return;
    HardwareProperty property;
    property.id = id;
    property.name = name;
    property.value = value;
    property.tooltip = tooltip;
    group.properties.push_back(std::move(property));
}

void AddRow(HardwarePropertyGroup& group, const std::string& id, const std::string& name, uint64_t bytes) {
    if (bytes == 0) return;
    AddRow(group, id, name, UltraCanvasHardwareInfo::FormatBytes(bytes));
}

void AddCount(HardwarePropertyGroup& group, const std::string& id, const std::string& name, long long count) {
    if (count <= 0) return;
    AddRow(group, id, name, std::to_string(count));
}

HardwarePropertyGroup MakeGroup(const std::string& id, const std::string& title,
                                HardwareCategory category) {
    HardwarePropertyGroup group;
    group.id = id;
    group.title = title;
    group.category = category;
    return group;
}

// ----- The words of the report -----
// Every one is an entry with the context "hardware", but for the few the
// standard set has in the same sense ("Type", "Size"): "Model", "Bus", "Driver"
// and the like mean something else elsewhere.

std::string ShownPercent(double percent, int decimals) {
    return UltraLocalisation::FormatPercent(percent / 100.0, decimals);   // locale-ok: shown to a person
}

std::string YesOrNo(bool yes) { return yes ? Tr("Yes") : Tr("No"); }

// "4 GB of 12 GB"-like texts with a context: TrF has none.
std::string Filled(const std::string& text, std::initializer_list<std::string> values) {
    return LocalisationDetail::Substitute(text, std::vector<std::string>(values));
}

// A word a backend found, in the interface's language: the snapshot and the
// JSON keep the backend's, which are English and differ in detail between the
// systems ("Low Profile Desktop", "HIDClass"). What is not a word of this list
// - a product's name, a protocol - is shown as it is.
std::string ShownTerm(const std::string& term) {
    static const std::map<std::string, std::string (*)()> terms = [] {
        using Shown = std::string (*)();
        std::map<std::string, Shown> list;
        const auto add = [&list](Shown shown, std::initializer_list<const char*> words) {
            for (const char* word : words) list[word] = shown;
        };
        // the chassis
        add([] { return TrC("hardware", "Desktop"); },
            {"desktop", "low profile desktop", "pizza box", "space-saving", "lunch box", "sealed-case pc"});
        add([] { return TrC("hardware", "Tower"); }, {"tower", "mini tower"});
        add([] { return TrC("hardware", "Laptop"); }, {"laptop", "notebook", "sub notebook", "portable"});
        add([] { return TrC("hardware", "Handheld"); }, {"hand held"});
        add([] { return TrC("hardware", "Docking station"); }, {"docking station"});
        add([] { return TrC("hardware", "All-in-one"); }, {"all in one"});
        add([] { return TrC("hardware", "Tablet"); }, {"tablet"});
        add([] { return TrC("hardware", "Convertible"); }, {"convertible", "detachable"});
        add([] { return TrC("hardware", "Mini PC"); }, {"mini pc", "stick pc"});
        add([] { return TrC("hardware", "Embedded computer"); }, {"embedded pc", "iot gateway"});
        add([] { return TrC("hardware", "Server"); },
            {"main server chassis", "rack mount chassis", "raid chassis", "expansion chassis", "sub chassis",
             "bus expansion chassis", "peripheral chassis", "multi-system", "blade", "blade enclosure"});
        add([] { return TrC("hardware", "Virtual machine"); }, {"virtual machine"});
        // how memory is built in
        add([] { return TrC("hardware", "Chip"); }, {"chip", "die"});
        add([] { return TrC("hardware", "Soldered chips"); }, {"row of chips"});
        // the processor's kinds of core
        add([] { return TrC("hardware", "Performance cores"); }, {"performance", "performance cores"});
        add([] { return TrC("hardware", "Efficiency cores"); }, {"efficiency", "efficiency cores"});
        // a network link
        add([] { return TrC("hardware", "Full duplex"); }, {"full"});
        add([] { return TrC("hardware", "Half duplex"); }, {"half"});
        add([] { return TrC("hardware", "Open, without a password"); }, {"open"});
        // where a drive is connected
        add([] { return TrC("hardware", "SD card"); }, {"sd card"});
        add([] { return TrC("hardware", "Internal"); }, {"internal"});
        add([] { return TrC("hardware", "External"); }, {"external"});
        // what a USB device is: the standard's classes, and Windows' names for its own
        add([] { return TrC("hardware", "Audio"); }, {"audio", "media"});
        add([] { return TrC("hardware", "Video"); }, {"video"});
        add([] { return TrC("hardware", "Audio and video"); }, {"audio/video"});
        add([] { return TrC("hardware", "Communications"); }, {"communications", "cdc data"});
        add([] { return TrC("hardware", "Input device"); }, {"human interface device", "hidclass", "keyboard", "mouse"});
        add([] { return TrC("hardware", "Camera or scanner"); }, {"imaging", "image"});
        add([] { return TrC("hardware", "Camera"); }, {"camera"});
        add([] { return TrC("hardware", "Printer"); }, {"printer"});
        add([] { return TrC("hardware", "Mass storage"); }, {"mass storage", "diskdrive"});
        add([] { return TrC("hardware", "Hub"); }, {"hub"});
        add([] { return TrC("hardware", "Smart card"); }, {"smart card", "smartcardreader"});
        add([] { return TrC("hardware", "Health device"); }, {"personal healthcare"});
        add([] { return TrC("hardware", "Fingerprint or face recognition"); }, {"biometric"});
        add([] { return TrC("hardware", "Wireless adapter"); }, {"wireless controller"});
        add([] { return TrC("hardware", "Manufacturer-specific"); }, {"vendor specific", "application specific"});
        add([] { return TrC("hardware", "Other"); },
            {"other", "miscellaneous", "physical", "content security", "billboard", "diagnostic"});
        return list;
    }();
    const auto known = terms.find(ToLowerAscii(TrimCopy(term)));
    return known != terms.end() ? known->second() : term;
}

// "SD card", "SATA (Internal)": the words of a connector, its protocol as it is.
std::string ShownConnector(const std::string& connector) {
    const size_t open = connector.rfind(" (");
    if (open == std::string::npos || connector.back() != ')') return ShownTerm(connector);
    return ShownTerm(connector.substr(0, open)) + " (" +
           ShownTerm(connector.substr(open + 2, connector.size() - open - 3)) + ")";
}

std::string ShownKind(GPUKind kind) {
    switch (kind) {
        case GPUKind::Integrated: return TrC("hardware", "Integrated");
        case GPUKind::Discrete:   return TrC("hardware", "Dedicated");
        case GPUKind::Virtual:    return TrC("hardware", "Virtual");
        case GPUKind::Software:   return TrC("hardware", "Software");
        case GPUKind::Unknown:    break;
    }
    return std::string();
}

std::string ShownMedia(StorageMedia media) {
    switch (media) {
        case StorageMedia::HDD:     return TrC("hardware", "Hard disk");
        case StorageMedia::SSD:     return TrC("hardware", "Solid-state drive");
        case StorageMedia::Optical: return TrC("hardware", "Optical drive");
        case StorageMedia::Flash:   return TrC("hardware", "Flash memory");
        case StorageMedia::RAM:     return TrC("hardware", "RAM disk");
        case StorageMedia::Unknown: break;
    }
    return std::string();
}

std::string ShownBus(StorageBus bus) {
    if (bus == StorageBus::Unknown) return std::string();
    if (bus == StorageBus::Virtual) return TrC("hardware", "Virtual");
    return UltraCanvasHardwareInfo::ToString(bus);   // a protocol's name
}

std::string ShownLink(NetworkLinkType type) {
    switch (type) {
        case NetworkLinkType::WiFi:     return TrC("hardware", "Wi-Fi");
        case NetworkLinkType::Loopback: return TrC("hardware", "Loopback");
        case NetworkLinkType::Cellular: return TrC("hardware", "Mobile network");
        case NetworkLinkType::Virtual:  return TrC("hardware", "Virtual");
        case NetworkLinkType::Bridge:   return TrC("hardware", "Network bridge");
        case NetworkLinkType::Tunnel:   return TrC("hardware", "Tunnel");
        case NetworkLinkType::Unknown:  return std::string();
        case NetworkLinkType::Ethernet:
        case NetworkLinkType::Bluetooth: break;
    }
    return UltraCanvasHardwareInfo::ToString(type);   // a technology's name
}

std::string ShownCacheName(const CPUCacheInfo& cache) {
    const std::string level = std::to_string(cache.level);
    switch (cache.type) {
        case CPUCacheType::Data:        return Filled(TrC("hardware", "L{0}, data"), {level});
        case CPUCacheType::Instruction: return Filled(TrC("hardware", "L{0}, instructions"), {level});
        default:                        return "L" + level;
    }
}

std::string ShownConnected(bool connected) {
    return connected ? TrC("hardware", "Connected") : TrC("hardware", "Not connected");
}

std::string ShownNote(HardwareNote note) {
    switch (note) {
        case HardwareNote::NoProbe:
            return Tr("On this platform the hardware cannot be read.");
        case HardwareNote::ComputerIdentity:
            return Tr("The manufacturer and model of this computer are not known.");
        case HardwareNote::TranslatedProgram:
            return Tr("This program runs translated for another processor. The instruction sets shown are those the translation allows, not all the processor has.");
        case HardwareNote::ProcessorTemperature:
            return Tr("The temperature of the processor cannot be read.");
        case HardwareNote::ProcessorCaches:
            return Tr("The cache sizes of the processor cannot be read.");
        case HardwareNote::InstalledMemory:
            return Tr("Only an administrator can read how much memory is installed, and its modules.");
        case HardwareNote::MemoryModules:
            return Tr("The memory modules cannot be read.");
        case HardwareNote::NoGraphicsAdapter:
            return Tr("No graphics adapter was found.");
        case HardwareNote::GraphicsSensors:
            return Tr("The temperature and usage of the graphics adapter cannot be read.");
        case HardwareNote::DriveTemperatures:
            return Tr("The temperatures of the drives cannot be read.");
        case HardwareNote::DriveHealth:
            return Tr("The health and operating hours of the drives cannot be read.");
        case HardwareNote::DriveCaches:
            return Tr("Only an administrator can read the cache sizes of the drives.");
        case HardwareNote::NetworkAdapters:
            return Tr("The network adapters cannot be read.");
        case HardwareNote::NoNetworkAdapter:
            return Tr("No network adapter was found.");
        case HardwareNote::NoWiFiAdapter:
            return Tr("No Wi-Fi adapter was found.");
        case HardwareNote::WiFiDetails:
            return Tr("The details of the Wi-Fi connection cannot be read.");
        case HardwareNote::USBDevices:
            return Tr("The USB devices cannot be read.");
        case HardwareNote::USBSpeeds:
            return Tr("The speed and power draw of the USB devices cannot be read.");
        case HardwareNote::NoBluetoothAdapter:
            return Tr("No Bluetooth adapter was found.");
        case HardwareNote::BluetoothState:
            return Tr("The state of Bluetooth cannot be read.");
        case HardwareNote::BluetoothDevices:
            return Tr("The paired Bluetooth devices cannot be read.");
    }
    return std::string();
}

std::string DescribeStorageDevice(const StorageDeviceInfo& device) {
    std::string title = device.model.empty() ? device.devicePath : device.model;
    if (title.empty()) title = TrC("hardware", "Drive");
    return title;
}

// "8086:15B8"
std::string IdPair(uint16_t vendor, uint16_t product) {
    char ids[32];
    std::snprintf(ids, sizeof(ids), "%04X:%04X", vendor, product);
    return ids;
}

HardwarePropertyGroup BuildSystemGroup(const SystemInfo& system) {
    auto group = MakeGroup("system", Tr("System"), HardwareCategory::System);
    AddRow(group, "hostName", TrC("hardware", "Computer name"), system.hostName);
    AddRow(group, "osName", TrC("hardware", "Operating system"), system.osName);
    AddRow(group, "osVersion", TrC("hardware", "System version"), system.osVersion);
    AddRow(group, "kernel", TrC("hardware", "Kernel"), system.kernelVersion);
    AddRow(group, "architecture", TrC("hardware", "Architecture"), system.architecture);
    AddRow(group, "manufacturer", TrC("hardware", "Manufacturer"), system.manufacturer);
    AddRow(group, "model", TrC("hardware", "Model"), system.productName);
    AddRow(group, "chassis", TrC("hardware", "Chassis"), ShownTerm(system.chassisType));
    if (!system.boardVendor.empty() || !system.boardName.empty())
        AddRow(group, "mainboard", TrC("hardware", "Mainboard"),
               TrimCopy(system.boardVendor + " " + system.boardName));
    if (!system.biosVendor.empty() || !system.biosVersion.empty())
        AddRow(group, "firmware", TrC("hardware", "Firmware"),
               TrimCopy(system.biosVendor + " " + system.biosVersion +
                        (system.biosDate.empty() ? "" : " (" + system.biosDate + ")")));
    if (system.uptimeSeconds > 0)
        AddRow(group, "uptime", TrC("hardware", "Running for"),
               UltraCanvasHardwareInfo::FormatDuration(system.uptimeSeconds));
    return group;
}

HardwarePropertyGroup BuildCPUGroup(const CPUInfo& cpu) {
    auto group = MakeGroup("cpu", TrC("hardware", "Processor"), HardwareCategory::CPU);
    AddRow(group, "model", TrC("hardware", "Model"), cpu.model);
    AddRow(group, "manufacturer", TrC("hardware", "Manufacturer"), cpu.vendor);
    AddRow(group, "architecture", TrC("hardware", "Architecture"), cpu.architecture);
    // Directly under the architecture, because that is the row it qualifies.
    AddRow(group, "emulation", TrC("hardware", "Translated program"), cpu.emulation,
           ShownNote(HardwareNote::TranslatedProgram));
    AddRow(group, "socket", TrC("hardware", "Socket"), cpu.socket);
    AddRow(group, "stepping", TrC("hardware", "Stepping"), cpu.stepping);
    if (cpu.packages > 1) AddCount(group, "packages", TrC("hardware", "Processors"), cpu.packages);
    AddCount(group, "cores", TrC("hardware", "Cores"), cpu.physicalCores);
    AddCount(group, "threads", TrC("hardware", "Threads"), cpu.logicalCores);
    if (cpu.baseClockMHz > 0)
        AddRow(group, "baseClock", TrC("hardware", "Base clock"),
               UltraCanvasHardwareInfo::FormatFrequencyMHz(cpu.baseClockMHz));
    if (cpu.maxClockMHz > 0)
        AddRow(group, "maxClock", TrC("hardware", "Maximum clock"),
               UltraCanvasHardwareInfo::FormatFrequencyMHz(cpu.maxClockMHz));
    if (cpu.currentClockMHz > 0)
        AddRow(group, "currentClock", TrC("hardware", "Current clock"),
               UltraCanvasHardwareInfo::FormatFrequencyMHz(cpu.currentClockMHz));
    if (cpu.temperatureC)
        AddRow(group, "temperature", TrC("hardware", "Temperature"),
               UltraCanvasHardwareInfo::FormatTemperature(*cpu.temperatureC));
    if (cpu.loadPercent)
        AddRow(group, "load", TrC("hardware", "Load average"), ShownPercent(*cpu.loadPercent, 1));
    if (cpu.utilizationPercent)
        AddRow(group, "usage", TrC("hardware", "Usage"), ShownPercent(*cpu.utilizationPercent, 1));

    if (!cpu.coreGroups.empty()) {
        auto cores = MakeGroup("cpu.cores", TrC("hardware", "Kinds of core"), HardwareCategory::CPU);
        for (size_t i = 0; i < cpu.coreGroups.size(); ++i) {
            const auto& coreGroup = cpu.coreGroups[i];
            auto kind = MakeGroup("cpu.cores." + std::to_string(i), ShownTerm(coreGroup.name),
                                  HardwareCategory::CPU);
            AddCount(kind, "cores", TrC("hardware", "Cores"), coreGroup.physicalCores);
            AddCount(kind, "threads", TrC("hardware", "Threads"), coreGroup.logicalCores);
            if (coreGroup.maxClockMHz > 0)
                AddRow(kind, "maxClock", TrC("hardware", "Maximum clock"),
                       UltraCanvasHardwareInfo::FormatFrequencyMHz(coreGroup.maxClockMHz));
            cores.subGroups.push_back(std::move(kind));
        }
        group.subGroups.push_back(std::move(cores));
    }

    if (!cpu.caches.empty()) {
        auto caches = MakeGroup("cpu.cache", TrC("hardware", "Cache"), HardwareCategory::CPU);
        for (size_t i = 0; i < cpu.caches.size(); ++i) {
            const auto& cache = cpu.caches[i];
            std::string value = UltraCanvasHardwareInfo::FormatBytes(cache.sizeBytes);
            if (cache.instanceCount > 1)
                value = std::to_string(cache.instanceCount) + " \xC3\x97 " + value + " = " +
                        UltraCanvasHardwareInfo::FormatBytes(
                            cache.sizeBytes * static_cast<uint64_t>(cache.instanceCount));
            std::vector<std::string> details = {value};
            if (cache.associativity > 0)
                details.push_back(Filled(TrC("hardware", "associativity: {0}"),
                                         {std::to_string(cache.associativity)}));
            else if (cache.associativity < 0)
                details.push_back(TrC("hardware", "fully associative"));
            if (cache.lineSizeBytes > 0)
                details.push_back(Filled(TrC("hardware", "line size: {0}"),
                                         {UltraCanvasHardwareInfo::FormatBytes(
                                             static_cast<uint64_t>(cache.lineSizeBytes))}));
            AddRow(caches, std::to_string(i), ShownCacheName(cache), value, JoinStrings(details, "\n"));
        }
        group.subGroups.push_back(std::move(caches));
    }

    if (!cpu.instructionSets.empty() || cpu.x86MicroarchitectureLevel > 0) {
        auto features = MakeGroup("cpu.isa", TrC("hardware", "Instruction sets"), HardwareCategory::CPU);
        if (cpu.x86MicroarchitectureLevel > 0)
            AddRow(features, "level", TrC("hardware", "Level"),
                   "x86-64-v" + std::to_string(cpu.x86MicroarchitectureLevel),
                   Tr("The highest x86-64 level this processor reaches. Programs built for it or a lower one run here."));
        AddRow(features, "supported", TrC("hardware", "Supported"), JoinStrings(cpu.instructionSets, ", "));
        group.subGroups.push_back(std::move(features));
    }
    return group;
}

HardwarePropertyGroup BuildMemoryGroup(const MemoryInfo& memory) {
    auto group = MakeGroup("memory", TrC("hardware", "Memory"), HardwareCategory::Memory);
    AddRow(group, "installed", TrC("hardware", "Installed"), memory.installedBytes);   // no row where it is not known
    AddRow(group, "usable", TrC("hardware", "Usable"), memory.totalBytes);
    if (memory.installedBytes > memory.totalBytes)
        AddRow(group, "reserved", TrC("hardware", "Reserved for hardware"),
               memory.installedBytes - memory.totalBytes);
    AddRow(group, "available", TrC("hardware", "Available"), memory.availableBytes);
    AddRow(group, "used", TrC("hardware", "In use"), memory.usedBytes);
    if (memory.totalBytes > 0 && memory.usedBytes > 0) {
        const double percent = 100.0 * static_cast<double>(memory.usedBytes) /
                               static_cast<double>(memory.totalBytes);
        AddRow(group, "usage", TrC("hardware", "Usage"), ShownPercent(percent, 1));
    }
    if (memory.usage) {
        AddRow(group, "applications", TrC("hardware", "Applications"), memory.usage->applicationBytes);
        AddRow(group, "system", Tr("System"), memory.usage->systemBytes);
        AddRow(group, "cache", TrC("hardware", "Cache"), memory.usage->cacheBytes);
        AddRow(group, "free", TrC("hardware", "Unused"), memory.usage->freeBytes);
    }
    AddRow(group, "swapTotal", TrC("hardware", "Swap space"), memory.swapTotalBytes);
    AddRow(group, "swapFree", TrC("hardware", "Swap space, free"), memory.swapFreeBytes);
    AddRow(group, "pageSize", TrC("hardware", "Page size"), memory.pageSizeBytes);
    if (memory.slotsTotal > 0)
        AddRow(group, "slots", TrC("hardware", "Memory slots"),
               Filled(TrC("hardware", "{0} of {1} in use"),
                      {std::to_string(memory.slotsUsed), std::to_string(memory.slotsTotal)}));

    for (size_t i = 0; i < memory.modules.size(); ++i) {
        const auto& module = memory.modules[i];
        std::string title = module.locator.empty()
            ? Filled(TrC("hardware", "Memory module {0}"), {std::to_string(i + 1)}) : module.locator;
        // A firmware that calls every slot "DIMM 0" tells them apart by the bank.
        const bool named = std::count_if(memory.modules.begin(), memory.modules.end(),
                                         [&module](const MemoryModuleInfo& other) {
                                             return other.locator == module.locator;
                                         }) == 1;
        if (!named && !module.locator.empty() && !module.bankLocator.empty())
            title += ", " + module.bankLocator;
        auto moduleGroup = MakeGroup("memory.module." + std::to_string(i), title, HardwareCategory::Memory);
        AddRow(moduleGroup, "size", Tr("Size"), module.sizeBytes);
        AddRow(moduleGroup, "type", Tr("Type"), module.type);
        AddRow(moduleGroup, "formFactor", TrC("hardware", "Form factor"), ShownTerm(module.formFactor));
        if (module.speedMTs > 0)
            AddRow(moduleGroup, "speed", Tr("Speed"), std::to_string(module.speedMTs) + " MT/s");
        if (module.ratedSpeedMTs > 0 && module.ratedSpeedMTs != module.speedMTs)
            AddRow(moduleGroup, "ratedSpeed", TrC("hardware", "Rated speed"),
                   std::to_string(module.ratedSpeedMTs) + " MT/s");
        AddRow(moduleGroup, "manufacturer", TrC("hardware", "Manufacturer"), module.manufacturer);
        AddRow(moduleGroup, "partNumber", TrC("hardware", "Part number"), module.partNumber);
        AddRow(moduleGroup, "serialNumber", TrC("hardware", "Serial number"), module.serialNumber);
        if (module.dataWidthBits > 0) {
            std::string width = Filled(TrC("hardware", "{0} bit"), {std::to_string(module.dataWidthBits)});
            if (module.totalWidthBits > module.dataWidthBits) width += " + ECC";
            AddRow(moduleGroup, "dataWidth", TrC("hardware", "Data width"), width);
        }
        if (module.voltageVolts > 0)
            AddRow(moduleGroup, "voltage", TrC("hardware", "Voltage"), FormatDouble(module.voltageVolts, 2) + " V");
        AddRow(moduleGroup, "bank", TrC("hardware", "Memory bank"), module.bankLocator);
        group.subGroups.push_back(std::move(moduleGroup));
    }
    return group;
}

HardwarePropertyGroup BuildGPUGroup(const std::vector<GPUInfo>& gpus) {
    auto group = MakeGroup("gpu", TrC("hardware", "Graphics"), HardwareCategory::GPU);
    for (size_t i = 0; i < gpus.size(); ++i) {
        const auto& gpu = gpus[i];
        const std::string title = !gpu.model.empty() ? gpu.model
                                  : !gpu.vendor.empty() ? gpu.vendor : TrC("hardware", "Graphics adapter");
        auto adapter = MakeGroup("gpu." + std::to_string(i), title, HardwareCategory::GPU);
        AddRow(adapter, "manufacturer", TrC("hardware", "Manufacturer"), gpu.vendor);
        AddRow(adapter, "model", TrC("hardware", "Model"), gpu.model);
        AddRow(adapter, "type", Tr("Type"), ShownKind(gpu.kind));
        AddRow(adapter, "driver", TrC("hardware", "Driver"), TrimCopy(gpu.driverName + " " + gpu.driverVersion));
        AddRow(adapter, "videoMemory", TrC("hardware", "Video memory"), gpu.videoMemoryBytes);
        if (gpu.videoMemoryUsedBytes)
            AddRow(adapter, "videoMemoryUsed", TrC("hardware", "Video memory in use"), *gpu.videoMemoryUsedBytes);
        AddRow(adapter, "sharedMemory", TrC("hardware", "Shared memory"), gpu.sharedMemoryBytes);
        AddCount(adapter, "computeUnits", TrC("hardware", "Compute units"), gpu.computeUnits);
        if (gpu.coreClockMHz > 0)
            AddRow(adapter, "clock", TrC("hardware", "Current clock"),
                   UltraCanvasHardwareInfo::FormatFrequencyMHz(gpu.coreClockMHz));
        if (gpu.temperatureC)
            AddRow(adapter, "temperature", TrC("hardware", "Temperature"),
                   UltraCanvasHardwareInfo::FormatTemperature(*gpu.temperatureC));
        if (gpu.utilizationPercent)
            AddRow(adapter, "usage", TrC("hardware", "Usage"), ShownPercent(*gpu.utilizationPercent, 0));
        AddRow(adapter, "bus", TrC("hardware", "Bus address"), gpu.busId);
        if (gpu.pciVendorId || gpu.pciDeviceId)
            AddRow(adapter, "pciId", TrC("hardware", "PCI ID"), IdPair(gpu.pciVendorId, gpu.pciDeviceId));
        group.subGroups.push_back(std::move(adapter));
    }
    return group;
}

HardwarePropertyGroup BuildNPUGroup(const std::vector<NPUInfo>& npus) {
    auto group = MakeGroup("npu", TrC("hardware", "AI accelerators"), HardwareCategory::NPU);
    for (size_t i = 0; i < npus.size(); ++i) {
        const auto& npu = npus[i];
        const std::string title = !npu.model.empty() ? npu.model
                                  : !npu.vendor.empty() ? npu.vendor : TrC("hardware", "AI accelerator");
        auto device = MakeGroup("npu." + std::to_string(i), title, HardwareCategory::NPU);
        AddRow(device, "manufacturer", TrC("hardware", "Manufacturer"), npu.vendor);
        AddRow(device, "model", TrC("hardware", "Model"), npu.model);
        AddRow(device, "type", Tr("Type"), ShownKind(npu.integrated ? GPUKind::Integrated : GPUKind::Discrete));
        AddRow(device, "driver", TrC("hardware", "Driver"), TrimCopy(npu.driverName + " " + npu.driverVersion));
        AddRow(device, "runtime", TrC("hardware", "Software interface"), npu.runtime);
        if (npu.peakTOPS > 0)
            AddRow(device, "peak", TrC("hardware", "Peak performance"), FormatDouble(npu.peakTOPS, 1) + " TOPS");
        if (!npu.precisions.empty())
            AddRow(device, "precisions", TrC("hardware", "Number formats"), JoinStrings(npu.precisions, ", "));
        if (npu.temperatureC)
            AddRow(device, "temperature", TrC("hardware", "Temperature"),
                   UltraCanvasHardwareInfo::FormatTemperature(*npu.temperatureC));
        if (npu.utilizationPercent)
            AddRow(device, "usage", TrC("hardware", "Usage"), ShownPercent(*npu.utilizationPercent, 0));
        AddRow(device, "bus", TrC("hardware", "Bus address"), npu.busId);
        group.subGroups.push_back(std::move(device));
    }
    return group;
}

HardwarePropertyGroup BuildStorageGroup(const std::vector<StorageDeviceInfo>& devices) {
    auto group = MakeGroup("storage", TrC("hardware", "Drives"), HardwareCategory::Storage);
    for (size_t i = 0; i < devices.size(); ++i) {
        const auto& device = devices[i];
        auto item = MakeGroup("storage." + std::to_string(i), DescribeStorageDevice(device),
                              HardwareCategory::Storage);
        AddRow(item, "device", TrC("hardware", "Device"), device.devicePath);
        AddRow(item, "model", TrC("hardware", "Model"), device.model);
        AddRow(item, "manufacturer", TrC("hardware", "Manufacturer"), device.vendor);
        AddRow(item, "capacity", TrC("hardware", "Capacity"), device.capacityBytes);
        AddRow(item, "type", Tr("Type"), ShownMedia(device.media));
        AddRow(item, "bus", TrC("hardware", "Bus"), ShownBus(device.bus));
        AddRow(item, "connector", TrC("hardware", "Connection"), ShownConnector(device.connector));
        AddRow(item, "cache", TrC("hardware", "Cache"), device.cacheBytes);
        if (device.rotationRateRPM > 0)
            AddRow(item, "rotation", TrC("hardware", "Rotational speed"),
                   Filled(TrC("hardware", "{0} rpm"), {std::to_string(device.rotationRateRPM)}));
        if (device.temperatureC)
            AddRow(item, "temperature", TrC("hardware", "Temperature"),
                   UltraCanvasHardwareInfo::FormatTemperature(*device.temperatureC));
        if (device.healthPercent)
            AddRow(item, "health", TrC("hardware", "Health"), ShownPercent(*device.healthPercent, 0));
        if (device.powerOnHours)
            AddRow(item, "hours", TrC("hardware", "Operating hours"), std::to_string(*device.powerOnHours));
        AddRow(item, "firmware", TrC("hardware", "Firmware"), device.firmwareVersion);
        AddRow(item, "serialNumber", TrC("hardware", "Serial number"), device.serialNumber);
        AddRow(item, "removable", TrC("hardware", "Removable"), YesOrNo(device.removable));
        if (device.logicalSectorSize > 0)
            AddRow(item, "sectorSize", TrC("hardware", "Sector size"),
                   Filled(TrC("hardware", "{0} logical, {1} physical"),
                          {UltraCanvasHardwareInfo::FormatBytes(static_cast<uint64_t>(device.logicalSectorSize)),
                           UltraCanvasHardwareInfo::FormatBytes(static_cast<uint64_t>(
                               device.physicalSectorSize > 0 ? device.physicalSectorSize
                                                             : device.logicalSectorSize))}));
        if (!device.volumes.empty()) {
            auto volumes = MakeGroup("storage." + std::to_string(i) + ".volumes", TrC("hardware", "Volumes"),
                                     HardwareCategory::Storage);
            for (const auto& volume : device.volumes) {
                std::string value = UltraCanvasHardwareInfo::FormatBytes(volume.totalBytes);
                if (volume.freeBytes > 0)
                    value += ", " + Filled(TrC("hardware", "{0} free"),
                                           {UltraCanvasHardwareInfo::FormatBytes(volume.freeBytes)});
                if (!volume.fileSystem.empty()) value += ", " + volume.fileSystem;
                if (volume.readOnly) value += ", " + TrC("hardware", "read-only");
                const std::string& name = volume.mountPoint.empty() ? volume.label : volume.mountPoint;
                AddRow(volumes, name, name, value);
            }
            item.subGroups.push_back(std::move(volumes));
        }
        group.subGroups.push_back(std::move(item));
    }
    return group;
}

HardwarePropertyGroup BuildNetworkGroup(const std::vector<NetworkInterfaceInfo>& interfaces) {
    auto group = MakeGroup("network", Tr("Network"), HardwareCategory::Network);
    for (size_t i = 0; i < interfaces.size(); ++i) {
        const auto& adapter = interfaces[i];
        std::string title = adapter.description.empty() ? adapter.name
                                                        : adapter.name + " - " + adapter.description;
        auto item = MakeGroup("network." + std::to_string(i), title, HardwareCategory::Network);
        AddRow(item, "type", Tr("Type"), ShownLink(adapter.type));
        AddRow(item, "state", Tr("State"),
               adapter.connected || adapter.up ? ShownConnected(adapter.connected) : TrC("hardware", "Off"));
        if (adapter.linkSpeedMbps > 0)
            AddRow(item, "linkSpeed", TrC("hardware", "Link speed"),
                   UltraCanvasHardwareInfo::FormatBitrateMbps(adapter.linkSpeedMbps));
        AddRow(item, "duplex", TrC("hardware", "Transmission"), ShownTerm(adapter.duplex));
        AddRow(item, "mac", TrC("hardware", "MAC address"), adapter.macAddress);
        AddRow(item, "driver", TrC("hardware", "Driver"), adapter.driver);
        if (adapter.mtu > 0) AddRow(item, "mtu", "MTU", std::to_string(adapter.mtu));
        if (!adapter.ipv4Addresses.empty())
            AddRow(item, "ipv4", "IPv4", JoinStrings(adapter.ipv4Addresses, ", "));
        if (!adapter.ipv6Addresses.empty())
            AddRow(item, "ipv6", "IPv6", JoinStrings(adapter.ipv6Addresses, ", "));
        AddRow(item, "received", TrC("hardware", "Received"), adapter.bytesReceived);
        AddRow(item, "sent", TrC("hardware", "Sent"), adapter.bytesSent);

        if (adapter.wifi) {
            const auto& wifi = *adapter.wifi;
            auto wireless = MakeGroup("network." + std::to_string(i) + ".wifi", TrC("hardware", "Wi-Fi"),
                                      HardwareCategory::Network);
            AddRow(wireless, "state", Tr("State"), ShownConnected(wifi.connected));
            AddRow(wireless, "ssid", TrC("hardware", "Network (SSID)"), wifi.ssid);
            AddRow(wireless, "bssid", TrC("hardware", "Access point (BSSID)"), wifi.bssid);
            AddRow(wireless, "security", TrC("hardware", "Security"), ShownTerm(wifi.security));
            AddRow(wireless, "standard", TrC("hardware", "Wi-Fi standard"), wifi.standard);
            AddRow(wireless, "band", TrC("hardware", "Frequency band"), wifi.band);
            if (wifi.channel > 0)
                AddRow(wireless, "channel", TrC("hardware", "Channel"), std::to_string(wifi.channel));
            if (wifi.frequencyMHz > 0)
                AddRow(wireless, "frequency", TrC("hardware", "Frequency"), std::to_string(wifi.frequencyMHz) + " MHz");
            if (wifi.signalPercent > 0)
                AddRow(wireless, "signal", TrC("hardware", "Signal strength"),
                       ShownPercent(wifi.signalPercent, 0) +
                           (wifi.signalDbm != 0 ? " (" + std::to_string(wifi.signalDbm) + " dBm)" : ""));
            else if (wifi.signalDbm != 0)
                AddRow(wireless, "signal", TrC("hardware", "Signal strength"),
                       std::to_string(wifi.signalDbm) + " dBm");
            if (wifi.txRateMbps > 0)
                AddRow(wireless, "sendRate", TrC("hardware", "Send rate"),
                       UltraCanvasHardwareInfo::FormatBitrateMbps(wifi.txRateMbps));
            if (wifi.rxRateMbps > 0)
                AddRow(wireless, "receiveRate", TrC("hardware", "Receive rate"),
                       UltraCanvasHardwareInfo::FormatBitrateMbps(wifi.rxRateMbps));
            item.subGroups.push_back(std::move(wireless));
        }
        group.subGroups.push_back(std::move(item));
    }
    return group;
}

HardwarePropertyGroup BuildUSBGroup(const std::vector<USBControllerInfo>& controllers,
                                    const std::vector<USBDeviceInfo>& devices) {
    auto group = MakeGroup("usb", "USB", HardwareCategory::USB);
    if (!controllers.empty()) {
        auto controllerGroup = MakeGroup("usb.controllers", TrC("hardware", "USB controllers"),
                                         HardwareCategory::USB);
        for (size_t i = 0; i < controllers.size(); ++i) {
            const auto& controller = controllers[i];
            std::string title = controller.name;
            if (title.empty())
                title = Filled(TrC("hardware", "USB controller {0}"),
                               {std::to_string(controller.busNumber > 0 ? controller.busNumber
                                                                        : static_cast<int>(i) + 1)});
            auto item = MakeGroup("usb.controller." + std::to_string(i), title, HardwareCategory::USB);
            AddRow(item, "version", Tr("Version"), controller.version);
            AddCount(item, "ports", TrC("hardware", "Ports"), controller.portCount);
            AddRow(item, "driver", TrC("hardware", "Driver"), controller.driver);
            AddRow(item, "bus", TrC("hardware", "Bus address"), controller.busId);
            controllerGroup.subGroups.push_back(std::move(item));
        }
        group.subGroups.push_back(std::move(controllerGroup));
    }

    auto connected = MakeGroup("usb.devices", TrC("hardware", "Connected devices"), HardwareCategory::USB);
    for (size_t i = 0; i < devices.size(); ++i) {
        const auto& device = devices[i];
        const std::string ids = IdPair(device.vendorId, device.productId);
        const std::string title = !device.productName.empty()
                                      ? device.productName : Filled(TrC("hardware", "USB device {0}"), {ids});
        auto item = MakeGroup("usb.device." + std::to_string(i), title, HardwareCategory::USB);
        AddRow(item, "manufacturer", TrC("hardware", "Manufacturer"), device.vendorName);
        AddRow(item, "model", TrC("hardware", "Model"), device.productName);
        AddRow(item, "usbId", TrC("hardware", "USB ID"), ids);
        AddRow(item, "class", TrC("hardware", "Kind of device"), ShownTerm(device.deviceClass));
        AddRow(item, "speed", Tr("Speed"), device.speed);
        AddRow(item, "port", Tr("Port"), device.portPath);
        if (device.maxPowerMilliAmps > 0)
            AddRow(item, "power", TrC("hardware", "Power draw"), std::to_string(device.maxPowerMilliAmps) + " mA");
        AddRow(item, "serialNumber", TrC("hardware", "Serial number"), device.serialNumber);
        if (device.isHub) AddRow(item, "hub", TrC("hardware", "Hub"), Tr("Yes"));
        connected.subGroups.push_back(std::move(item));
    }
    if (connected.subGroups.empty())
        AddRow(connected, "none", TrC("hardware", "Devices"), TrC("hardware", "None connected"));
    group.subGroups.push_back(std::move(connected));
    return group;
}

HardwarePropertyGroup BuildBluetoothGroup(const std::vector<BluetoothAdapterInfo>& adapters) {
    auto group = MakeGroup("bluetooth", "Bluetooth", HardwareCategory::Bluetooth);
    for (size_t i = 0; i < adapters.size(); ++i) {
        const auto& adapter = adapters[i];
        auto item = MakeGroup("bluetooth." + std::to_string(i),
                              adapter.name.empty() ? TrC("hardware", "Bluetooth adapter") : adapter.name,
                              HardwareCategory::Bluetooth);
        AddRow(item, "address", Tr("Address"), adapter.address);
        AddRow(item, "manufacturer", TrC("hardware", "Manufacturer"), adapter.manufacturer);
        AddRow(item, "version", Tr("Version"), adapter.version);
        AddRow(item, "state", Tr("State"), adapter.powered ? TrC("hardware", "On") : TrC("hardware", "Off"));
        AddRow(item, "discoverable", TrC("hardware", "Visible to other devices"), YesOrNo(adapter.discoverable));
        for (size_t d = 0; d < adapter.devices.size(); ++d) {
            const auto& device = adapter.devices[d];
            auto deviceGroup = MakeGroup("bluetooth." + std::to_string(i) + ".device." + std::to_string(d),
                                         device.name.empty() ? device.address : device.name,
                                         HardwareCategory::Bluetooth);
            AddRow(deviceGroup, "address", Tr("Address"), device.address);
            AddRow(deviceGroup, "class", TrC("hardware", "Kind of device"), ShownTerm(device.deviceClass));
            AddRow(deviceGroup, "state", Tr("State"), ShownConnected(device.connected));
            AddRow(deviceGroup, "paired", TrC("hardware", "Paired"), YesOrNo(device.paired));
            if (device.rssiDbm)
                AddRow(deviceGroup, "signal", TrC("hardware", "Signal strength"),
                       std::to_string(*device.rssiDbm) + " dBm");
            if (device.batteryPercent)
                AddRow(deviceGroup, "battery", TrC("hardware", "Battery"), ShownPercent(*device.batteryPercent, 0));
            item.subGroups.push_back(std::move(deviceGroup));
        }
        if (adapter.devices.empty())
            AddRow(item, "none", TrC("hardware", "Devices"), TrC("hardware", "None connected"));
        group.subGroups.push_back(std::move(item));
    }
    return group;
}

// The characters of a UTF-8 text: its bytes but for the ones that continue one.
size_t CharacterCount(const std::string& text) {
    return static_cast<size_t>(std::count_if(text.begin(), text.end(), [](char byte) {
        return (static_cast<unsigned char>(byte) & 0xC0) != 0x80;
    }));
}

void AppendGroupText(const HardwarePropertyGroup& group, int depth, std::ostringstream& out) {
    const std::string indent(static_cast<size_t>(depth) * 2, ' ');
    out << indent << group.title << "\n";
    size_t widest = 0;
    for (const auto& property : group.properties) widest = std::max(widest, CharacterCount(property.name));
    for (const auto& property : group.properties) {
        out << indent << "  " << property.name
            << std::string(widest - CharacterCount(property.name) + 2, ' ')
            << property.value << "\n";
    }
    for (const auto& child : group.subGroups) AppendGroupText(child, depth + 1, out);
}

JSONValue CacheToJSON(const CPUCacheInfo& cache) {
    JSONValue value = JSONValue::MakeObject();
    value.Set("level", static_cast<int64_t>(cache.level));
    value.Set("type", UltraCanvasHardwareInfo::ToString(cache.type));
    value.Set("sizeBytes", static_cast<int64_t>(cache.sizeBytes));
    value.Set("lineSizeBytes", static_cast<int64_t>(cache.lineSizeBytes));
    value.Set("associativity", static_cast<int64_t>(cache.associativity));
    value.Set("instanceCount", static_cast<int64_t>(cache.instanceCount));
    value.Set("sharedByLogicalCores", static_cast<int64_t>(cache.sharedByLogicalCores));
    return value;
}

void SetOptionalNumber(JSONValue& object, const std::string& key, const std::optional<double>& value) {
    if (value) object.Set(key, *value);
}

} // namespace

std::vector<HardwarePropertyGroup> UltraCanvasHardwareInfo::BuildReport(const HardwareSnapshot& snapshot) {
    std::vector<HardwarePropertyGroup> groups;
    if (snapshot.Has(HardwareQuery::System))  groups.push_back(BuildSystemGroup(snapshot.system));
    if (snapshot.Has(HardwareQuery::CPU))     groups.push_back(BuildCPUGroup(snapshot.cpu));
    if (snapshot.Has(HardwareQuery::GPU))     groups.push_back(BuildGPUGroup(snapshot.gpus));
    if (snapshot.Has(HardwareQuery::NPU) && !snapshot.npus.empty())
        groups.push_back(BuildNPUGroup(snapshot.npus));
    if (snapshot.Has(HardwareQuery::Memory))  groups.push_back(BuildMemoryGroup(snapshot.memory));
    if (snapshot.Has(HardwareQuery::Storage)) groups.push_back(BuildStorageGroup(snapshot.storage));
    if (snapshot.Has(HardwareQuery::Network)) groups.push_back(BuildNetworkGroup(snapshot.network));
    if (snapshot.Has(HardwareQuery::USB) &&
        !(snapshot.usbControllers.empty() && snapshot.usbDevices.empty()))
        groups.push_back(BuildUSBGroup(snapshot.usbControllers, snapshot.usbDevices));
    if (snapshot.Has(HardwareQuery::Bluetooth) && !snapshot.bluetoothAdapters.empty())
        groups.push_back(BuildBluetoothGroup(snapshot.bluetoothAdapters));

    // A group with neither rows nor children says nothing; drop it rather than
    // show an empty heading.
    groups.erase(std::remove_if(groups.begin(), groups.end(),
                                [](const HardwarePropertyGroup& group) {
                                    return group.properties.empty() && group.subGroups.empty();
                                }),
                 groups.end());

    if (!snapshot.warnings.empty()) {
        // One line for each value that is missing, whatever number of reasons
        // there are: the technical ones are in the JSON.
        auto notes = MakeGroup("notes", TrC("hardware", "Notes"), HardwareCategory::System);
        std::set<HardwareNote> said;
        for (const HardwareWarning& warning : snapshot.warnings) {
            if (!said.insert(warning.note).second) continue;
            const std::string number = std::to_string(said.size());
            AddRow(notes, number, number, ShownNote(warning.note));
        }
        groups.push_back(std::move(notes));
    }
    return groups;
}

std::string UltraCanvasHardwareInfo::ToText(const HardwareSnapshot& snapshot) {
    std::ostringstream out;
    for (const auto& group : BuildReport(snapshot)) {
        AppendGroupText(group, 0, out);
        out << "\n";
    }
    return out.str();
}

std::string UltraCanvasHardwareInfo::ToJSON(const HardwareSnapshot& snapshot) {
    JSONValue root = JSONValue::MakeObject();
    root.Set("backend", GetBackendName());
    root.Set("capturedAt", static_cast<int64_t>(snapshot.capturedAtUnixSeconds));

    if (snapshot.Has(HardwareQuery::System)) {
        JSONValue system = JSONValue::MakeObject();
        system.Set("hostName", snapshot.system.hostName);
        system.Set("osName", snapshot.system.osName);
        system.Set("osVersion", snapshot.system.osVersion);
        system.Set("kernelVersion", snapshot.system.kernelVersion);
        system.Set("architecture", snapshot.system.architecture);
        system.Set("manufacturer", snapshot.system.manufacturer);
        system.Set("productName", snapshot.system.productName);
        system.Set("productFamily", snapshot.system.productFamily);
        system.Set("boardVendor", snapshot.system.boardVendor);
        system.Set("boardName", snapshot.system.boardName);
        system.Set("biosVendor", snapshot.system.biosVendor);
        system.Set("biosVersion", snapshot.system.biosVersion);
        system.Set("biosDate", snapshot.system.biosDate);
        system.Set("chassisType", snapshot.system.chassisType);
        system.Set("uptimeSeconds", static_cast<int64_t>(snapshot.system.uptimeSeconds));
        root.Set("system", std::move(system));
    }

    if (snapshot.Has(HardwareQuery::CPU)) {
        const auto& cpu = snapshot.cpu;
        JSONValue value = JSONValue::MakeObject();
        value.Set("vendor", cpu.vendor);
        value.Set("model", cpu.model);
        value.Set("architecture", cpu.architecture);
        value.Set("socket", cpu.socket);
        value.Set("stepping", cpu.stepping);
        value.Set("emulation", cpu.emulation);
        value.Set("x86MicroarchitectureLevel",
                  static_cast<int64_t>(cpu.x86MicroarchitectureLevel));
        value.Set("packages", static_cast<int64_t>(cpu.packages));
        value.Set("physicalCores", static_cast<int64_t>(cpu.physicalCores));
        value.Set("logicalCores", static_cast<int64_t>(cpu.logicalCores));
        value.Set("baseClockMHz", cpu.baseClockMHz);
        value.Set("maxClockMHz", cpu.maxClockMHz);
        value.Set("currentClockMHz", cpu.currentClockMHz);
        SetOptionalNumber(value, "temperatureC", cpu.temperatureC);
        SetOptionalNumber(value, "loadPercent", cpu.loadPercent);
        SetOptionalNumber(value, "utilizationPercent", cpu.utilizationPercent);
        JSONValue caches = JSONValue::MakeArray();
        for (const auto& cache : cpu.caches) caches.Append(CacheToJSON(cache));
        value.Set("caches", std::move(caches));
        JSONValue coreGroups = JSONValue::MakeArray();
        for (const auto& coreGroup : cpu.coreGroups) {
            JSONValue entry = JSONValue::MakeObject();
            entry.Set("name", coreGroup.name);
            entry.Set("physicalCores", static_cast<int64_t>(coreGroup.physicalCores));
            entry.Set("logicalCores", static_cast<int64_t>(coreGroup.logicalCores));
            entry.Set("maxClockMHz", coreGroup.maxClockMHz);
            coreGroups.Append(std::move(entry));
        }
        value.Set("coreGroups", std::move(coreGroups));
        JSONValue isa = JSONValue::MakeArray();
        for (const auto& feature : cpu.instructionSets) isa.Append(JSONValue(feature));
        value.Set("instructionSets", std::move(isa));
        root.Set("cpu", std::move(value));
    }

    if (snapshot.Has(HardwareQuery::Memory)) {
        const auto& memory = snapshot.memory;
        JSONValue value = JSONValue::MakeObject();
        if (memory.installedBytes > 0) value.Set("installedBytes", static_cast<int64_t>(memory.installedBytes));
        value.Set("totalBytes", static_cast<int64_t>(memory.totalBytes));
        value.Set("availableBytes", static_cast<int64_t>(memory.availableBytes));
        value.Set("usedBytes", static_cast<int64_t>(memory.usedBytes));
        value.Set("swapTotalBytes", static_cast<int64_t>(memory.swapTotalBytes));
        value.Set("swapFreeBytes", static_cast<int64_t>(memory.swapFreeBytes));
        value.Set("pageSizeBytes", static_cast<int64_t>(memory.pageSizeBytes));
        if (memory.usage) {
            JSONValue usage = JSONValue::MakeObject();
            usage.Set("applicationBytes", static_cast<int64_t>(memory.usage->applicationBytes));
            usage.Set("systemBytes", static_cast<int64_t>(memory.usage->systemBytes));
            usage.Set("cacheBytes", static_cast<int64_t>(memory.usage->cacheBytes));
            usage.Set("freeBytes", static_cast<int64_t>(memory.usage->freeBytes));
            value.Set("usage", std::move(usage));
        }
        value.Set("slotsTotal", static_cast<int64_t>(memory.slotsTotal));
        value.Set("slotsUsed", static_cast<int64_t>(memory.slotsUsed));
        JSONValue modules = JSONValue::MakeArray();
        for (const auto& module : memory.modules) {
            JSONValue entry = JSONValue::MakeObject();
            entry.Set("locator", module.locator);
            entry.Set("type", module.type);
            entry.Set("formFactor", module.formFactor);
            entry.Set("manufacturer", module.manufacturer);
            entry.Set("partNumber", module.partNumber);
            entry.Set("serialNumber", module.serialNumber);
            entry.Set("sizeBytes", static_cast<int64_t>(module.sizeBytes));
            entry.Set("speedMTs", static_cast<int64_t>(module.speedMTs));
            entry.Set("ratedSpeedMTs", static_cast<int64_t>(module.ratedSpeedMTs));
            entry.Set("dataWidthBits", static_cast<int64_t>(module.dataWidthBits));
            entry.Set("totalWidthBits", static_cast<int64_t>(module.totalWidthBits));
            modules.Append(std::move(entry));
        }
        value.Set("modules", std::move(modules));
        root.Set("memory", std::move(value));
    }

    if (snapshot.Has(HardwareQuery::GPU)) {
        JSONValue gpus = JSONValue::MakeArray();
        for (const auto& gpu : snapshot.gpus) {
            JSONValue entry = JSONValue::MakeObject();
            entry.Set("vendor", gpu.vendor);
            entry.Set("model", gpu.model);
            entry.Set("kind", ToString(gpu.kind));
            entry.Set("driverName", gpu.driverName);
            entry.Set("driverVersion", gpu.driverVersion);
            entry.Set("busId", gpu.busId);
            entry.Set("videoMemoryBytes", static_cast<int64_t>(gpu.videoMemoryBytes));
            entry.Set("sharedMemoryBytes", static_cast<int64_t>(gpu.sharedMemoryBytes));
            entry.Set("computeUnits", static_cast<int64_t>(gpu.computeUnits));
            entry.Set("coreClockMHz", gpu.coreClockMHz);
            SetOptionalNumber(entry, "temperatureC", gpu.temperatureC);
            SetOptionalNumber(entry, "utilizationPercent", gpu.utilizationPercent);
            gpus.Append(std::move(entry));
        }
        root.Set("gpus", std::move(gpus));
    }

    if (snapshot.Has(HardwareQuery::NPU)) {
        JSONValue npus = JSONValue::MakeArray();
        for (const auto& npu : snapshot.npus) {
            JSONValue entry = JSONValue::MakeObject();
            entry.Set("vendor", npu.vendor);
            entry.Set("model", npu.model);
            entry.Set("driverName", npu.driverName);
            entry.Set("driverVersion", npu.driverVersion);
            entry.Set("runtime", npu.runtime);
            entry.Set("busId", npu.busId);
            entry.Set("integrated", npu.integrated);
            entry.Set("peakTOPS", npu.peakTOPS);
            SetOptionalNumber(entry, "temperatureC", npu.temperatureC);
            SetOptionalNumber(entry, "utilizationPercent", npu.utilizationPercent);
            npus.Append(std::move(entry));
        }
        root.Set("npus", std::move(npus));
    }

    if (snapshot.Has(HardwareQuery::Storage)) {
        JSONValue devices = JSONValue::MakeArray();
        for (const auto& device : snapshot.storage) {
            JSONValue entry = JSONValue::MakeObject();
            entry.Set("devicePath", device.devicePath);
            entry.Set("model", device.model);
            entry.Set("vendor", device.vendor);
            entry.Set("firmwareVersion", device.firmwareVersion);
            entry.Set("serialNumber", device.serialNumber);
            entry.Set("bus", ToString(device.bus));
            entry.Set("media", ToString(device.media));
            entry.Set("connector", device.connector);
            entry.Set("capacityBytes", static_cast<int64_t>(device.capacityBytes));
            entry.Set("cacheBytes", static_cast<int64_t>(device.cacheBytes));
            entry.Set("rotationRateRPM", static_cast<int64_t>(device.rotationRateRPM));
            entry.Set("removable", device.removable);
            SetOptionalNumber(entry, "temperatureC", device.temperatureC);
            if (device.healthPercent) entry.Set("healthPercent", static_cast<int64_t>(*device.healthPercent));
            if (device.powerOnHours) entry.Set("powerOnHours", static_cast<int64_t>(*device.powerOnHours));
            JSONValue volumes = JSONValue::MakeArray();
            for (const auto& volume : device.volumes) {
                JSONValue item = JSONValue::MakeObject();
                item.Set("mountPoint", volume.mountPoint);
                item.Set("fileSystem", volume.fileSystem);
                item.Set("label", volume.label);
                item.Set("totalBytes", static_cast<int64_t>(volume.totalBytes));
                item.Set("freeBytes", static_cast<int64_t>(volume.freeBytes));
                item.Set("readOnly", volume.readOnly);
                volumes.Append(std::move(item));
            }
            entry.Set("volumes", std::move(volumes));
            devices.Append(std::move(entry));
        }
        root.Set("storage", std::move(devices));
    }

    if (snapshot.Has(HardwareQuery::Network)) {
        JSONValue interfaces = JSONValue::MakeArray();
        for (const auto& adapter : snapshot.network) {
            JSONValue entry = JSONValue::MakeObject();
            entry.Set("name", adapter.name);
            entry.Set("description", adapter.description);
            entry.Set("macAddress", adapter.macAddress);
            entry.Set("driver", adapter.driver);
            entry.Set("type", ToString(adapter.type));
            entry.Set("up", adapter.up);
            entry.Set("connected", adapter.connected);
            entry.Set("linkSpeedMbps", adapter.linkSpeedMbps);
            entry.Set("mtu", static_cast<int64_t>(adapter.mtu));
            JSONValue ipv4 = JSONValue::MakeArray();
            for (const auto& address : adapter.ipv4Addresses) ipv4.Append(JSONValue(address));
            entry.Set("ipv4", std::move(ipv4));
            JSONValue ipv6 = JSONValue::MakeArray();
            for (const auto& address : adapter.ipv6Addresses) ipv6.Append(JSONValue(address));
            entry.Set("ipv6", std::move(ipv6));
            if (adapter.wifi) {
                JSONValue wifi = JSONValue::MakeObject();
                wifi.Set("connected", adapter.wifi->connected);
                wifi.Set("ssid", adapter.wifi->ssid);
                wifi.Set("bssid", adapter.wifi->bssid);
                wifi.Set("security", adapter.wifi->security);
                wifi.Set("standard", adapter.wifi->standard);
                wifi.Set("band", adapter.wifi->band);
                wifi.Set("channel", static_cast<int64_t>(adapter.wifi->channel));
                wifi.Set("frequencyMHz", static_cast<int64_t>(adapter.wifi->frequencyMHz));
                wifi.Set("signalPercent", static_cast<int64_t>(adapter.wifi->signalPercent));
                wifi.Set("signalDbm", static_cast<int64_t>(adapter.wifi->signalDbm));
                wifi.Set("txRateMbps", adapter.wifi->txRateMbps);
                wifi.Set("rxRateMbps", adapter.wifi->rxRateMbps);
                entry.Set("wifi", std::move(wifi));
            }
            interfaces.Append(std::move(entry));
        }
        root.Set("network", std::move(interfaces));
    }

    if (snapshot.Has(HardwareQuery::USB)) {
        JSONValue controllers = JSONValue::MakeArray();
        for (const auto& controller : snapshot.usbControllers) {
            JSONValue entry = JSONValue::MakeObject();
            entry.Set("name", controller.name);
            entry.Set("version", controller.version);
            entry.Set("driver", controller.driver);
            entry.Set("busId", controller.busId);
            entry.Set("busNumber", static_cast<int64_t>(controller.busNumber));
            entry.Set("portCount", static_cast<int64_t>(controller.portCount));
            controllers.Append(std::move(entry));
        }
        root.Set("usbControllers", std::move(controllers));

        JSONValue devices = JSONValue::MakeArray();
        for (const auto& device : snapshot.usbDevices) {
            JSONValue entry = JSONValue::MakeObject();
            char ids[32];
            std::snprintf(ids, sizeof(ids), "%04X:%04X", device.vendorId, device.productId);
            entry.Set("id", ids);
            entry.Set("vendorName", device.vendorName);
            entry.Set("productName", device.productName);
            entry.Set("serialNumber", device.serialNumber);
            entry.Set("deviceClass", device.deviceClass);
            entry.Set("speed", device.speed);
            entry.Set("portPath", device.portPath);
            entry.Set("busNumber", static_cast<int64_t>(device.busNumber));
            entry.Set("deviceAddress", static_cast<int64_t>(device.deviceAddress));
            entry.Set("maxPowerMilliAmps", static_cast<int64_t>(device.maxPowerMilliAmps));
            entry.Set("isHub", device.isHub);
            devices.Append(std::move(entry));
        }
        root.Set("usbDevices", std::move(devices));
    }

    if (snapshot.Has(HardwareQuery::Bluetooth)) {
        JSONValue adapters = JSONValue::MakeArray();
        for (const auto& adapter : snapshot.bluetoothAdapters) {
            JSONValue entry = JSONValue::MakeObject();
            entry.Set("name", adapter.name);
            entry.Set("address", adapter.address);
            entry.Set("manufacturer", adapter.manufacturer);
            entry.Set("version", adapter.version);
            entry.Set("powered", adapter.powered);
            entry.Set("discoverable", adapter.discoverable);
            JSONValue devices = JSONValue::MakeArray();
            for (const auto& device : adapter.devices) {
                JSONValue item = JSONValue::MakeObject();
                item.Set("name", device.name);
                item.Set("address", device.address);
                item.Set("deviceClass", device.deviceClass);
                item.Set("paired", device.paired);
                item.Set("connected", device.connected);
                item.Set("trusted", device.trusted);
                if (device.rssiDbm) item.Set("rssiDbm", static_cast<int64_t>(*device.rssiDbm));
                if (device.batteryPercent)
                    item.Set("batteryPercent", static_cast<int64_t>(*device.batteryPercent));
                devices.Append(std::move(item));
            }
            entry.Set("devices", std::move(devices));
            adapters.Append(std::move(entry));
        }
        root.Set("bluetoothAdapters", std::move(adapters));
    }

    JSONValue warnings = JSONValue::MakeArray();
    for (const auto& warning : snapshot.warnings) warnings.Append(JSONValue(warning.detail));
    root.Set("warnings", std::move(warnings));

    JSONSerializeOptions options;
    options.pretty = true;
    options.indentWidth = 2;
    return JSON::Serialize(root, options);
}

// ===== FALLBACK BACKEND =====
// Platforms without a native probe (WASM, Android, the BSDs) still answer, with
// what the C++ runtime itself knows plus a note naming what is unavailable and
// why - so a caller never has to special-case the platform it runs on.
#ifndef ULTRACANVAS_HARDWAREINFO_NATIVE
namespace HardwareInfoBackend {

namespace {
const char* kNoBackend =
    "No native hardware probe is compiled for this platform; only values the C++ "
    "runtime reports itself are available.";
}

std::string BackendName() { return "null"; }
bool IsAvailable() { return false; }

void QuerySystem(SystemInfo& out, std::vector<HardwareWarning>& warnings) {
    (void)out;
    warnings.push_back({HardwareNote::NoProbe, kNoBackend});
}

void QueryCPU(CPUInfo& out, bool includeSensors, std::vector<HardwareWarning>& warnings) {
    (void)includeSensors;
    // std::thread::hardware_concurrency() is the one hardware fact the standard
    // library guarantees, and it is worth more than an empty panel.
    out.logicalCores = static_cast<int>(std::thread::hardware_concurrency());
    warnings.push_back({HardwareNote::NoProbe, kNoBackend});
}

void QueryMemory(MemoryInfo& out, std::vector<HardwareWarning>& warnings) {
    (void)out;
    warnings.push_back({HardwareNote::NoProbe, kNoBackend});
}

void QueryGPUs(std::vector<GPUInfo>& out, bool includeSensors, std::vector<HardwareWarning>& warnings) {
    (void)out; (void)includeSensors;
    warnings.push_back({HardwareNote::NoProbe, kNoBackend});
}

void QueryNPUs(std::vector<NPUInfo>& out, bool includeSensors, std::vector<HardwareWarning>& warnings) {
    (void)out; (void)includeSensors;
    warnings.push_back({HardwareNote::NoProbe, kNoBackend});
}

void QueryStorage(std::vector<StorageDeviceInfo>& out, bool includeSensors,
                  std::vector<HardwareWarning>& warnings) {
    (void)out; (void)includeSensors;
    warnings.push_back({HardwareNote::NoProbe, kNoBackend});
}

void QueryNetwork(std::vector<NetworkInterfaceInfo>& out, std::vector<HardwareWarning>& warnings) {
    (void)out;
    warnings.push_back({HardwareNote::NoProbe, kNoBackend});
}

void QueryUSB(std::vector<USBControllerInfo>& controllers, std::vector<USBDeviceInfo>& devices,
              bool includeHubs, std::vector<HardwareWarning>& warnings) {
    (void)controllers; (void)devices; (void)includeHubs;
    warnings.push_back({HardwareNote::NoProbe, kNoBackend});
}

void QueryBluetooth(std::vector<BluetoothAdapterInfo>& out, std::vector<HardwareWarning>& warnings) {
    (void)out;
    warnings.push_back({HardwareNote::NoProbe, kNoBackend});
}

void RefreshSensors(HardwareSnapshot& snapshot) { (void)snapshot; }

bool ReadCPUTimes(uint64_t& busy, uint64_t& total) {
    busy = total = 0;
    return false;
}

void ReadNetworkTraffic(std::vector<NetworkAdapterTraffic>& out) { (void)out; }

void QueryProcessMemory(std::vector<ProcessMemory>& out) { (void)out; }

} // namespace HardwareInfoBackend
#endif // !ULTRACANVAS_HARDWAREINFO_NATIVE

} // namespace UltraCanvas
