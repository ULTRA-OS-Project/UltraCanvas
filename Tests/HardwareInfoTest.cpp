// Tests/HardwareInfoTest.cpp
// Unit tests for the hardware inventory (include/UltraCanvasHardwareInfo.h):
// the value formatters, identifier masking, the query selector, the display
// report and the JSON export, plus the invariants a capture must hold on the
// machine the test runs on.
//
// Headless — the module has no UI dependency; the panel that renders it is
// tested through the demo app.
//
// Version: 1.7.0 - the report in another language, its ids the same; what is missing, said once and in
//                  words; the memory installed from the device manager's database (Linux)
// Version: 1.6.0 - the firmware's table with records without strings; the memory installed; the memory
//                  each program holds
// Version: 1.5.0 - the computer's form by the chassis types of every platform
// Version: 1.4.0 - the computer's model as its owner knows it
// Version: 1.3.0 - what went over the network as a whole: a VPN's bytes counted once
// Version: 1.2.1 - the bytes the network adapters received and sent, read again by a refresh
// Version: 1.2.0 - what the memory is used for: the division, the report, the JSON, a live reading
// Version: 1.1.0 - the CPU utilisation between two readings of the time counters
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasHardwareInfo.h"
#include "UltraCanvasHardwareInfoBackend.h"
#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#if defined(_WIN32)
    #include <process.h>   // _getpid
#elif !defined(__EMSCRIPTEN__)
    #include <unistd.h>
#endif

using namespace UltraCanvas;

static int g_failures = 0;

#define CHECK(cond, msg)                                             \
    do {                                                             \
        if (!(cond)) { std::printf("  FAIL: %s\n", msg); ++g_failures; } \
        else         { std::printf("  ok:   %s\n", msg); }           \
    } while (0)

// =============================================================================

static void TestFormatters() {
    std::printf("Value formatting\n");
    CHECK(UltraCanvasHardwareInfo::FormatBytes(0) == "0 B", "zero bytes");
    CHECK(UltraCanvasHardwareInfo::FormatBytes(512) == "512 B", "bytes below a kilobyte");
    CHECK(UltraCanvasHardwareInfo::FormatBytes(32ull * 1024) == "32 KB", "kilobytes are whole");
    CHECK(UltraCanvasHardwareInfo::FormatBytes(1536ull * 1024 * 1024) == "1.50 GB",
          "gigabytes keep two decimals below ten");
    CHECK(UltraCanvasHardwareInfo::FormatBytes(16ull * 1024 * 1024 * 1024) == "16.0 GB",
          "and one decimal below a hundred");

    CHECK(UltraCanvasHardwareInfo::FormatFrequencyMHz(0) == "-", "an unknown clock is a dash");
    CHECK(UltraCanvasHardwareInfo::FormatFrequencyMHz(800) == "800 MHz", "megahertz stay megahertz");
    CHECK(UltraCanvasHardwareInfo::FormatFrequencyMHz(3600) == "3.60 GHz", "and roll over to GHz");

    CHECK(UltraCanvasHardwareInfo::FormatBitrateMbps(0) == "-", "an unknown rate is a dash");
    CHECK(UltraCanvasHardwareInfo::FormatBitrateMbps(100) == "100 Mb/s", "megabits");
    CHECK(UltraCanvasHardwareInfo::FormatBitrateMbps(2500) == "2.5 Gb/s", "and gigabits");

    CHECK(UltraCanvasHardwareInfo::FormatDuration(90) == "00:01", "a minute and a half");
    CHECK(UltraCanvasHardwareInfo::FormatDuration(3600 * 26) == "1 day, 02:00" &&
              UltraCanvasHardwareInfo::FormatDuration(86400 * 3 + 300) == "3 days, 00:05", "over a day");
}

static void TestMasking() {
    std::printf("Identifier masking\n");
    CHECK(UltraCanvasHardwareInfo::MaskIdentifier("") == "", "an empty identifier stays empty");
    CHECK(UltraCanvasHardwareInfo::MaskIdentifier("S64ANS0T123456") == "**********3456",
          "a serial keeps only its last four characters");
    CHECK(UltraCanvasHardwareInfo::MaskIdentifier("ab:cd:ef:12:34:56") == "**:**:**:**:34:56",
          "a MAC address is masked by octet, not by character");
    CHECK(UltraCanvasHardwareInfo::MaskIdentifier("XY") == "*Y", "a short identifier keeps one char");
    CHECK(UltraCanvasHardwareInfo::MaskIdentifier("  spaced  ").find(' ') == std::string::npos,
          "surrounding whitespace is dropped");
}

static void TestQueryFlags() {
    std::printf("Query selector\n");
    const HardwareQuery pair = HardwareQuery::CPU | HardwareQuery::Memory;
    CHECK(HasQuery(pair, HardwareQuery::CPU), "a combined query contains its parts");
    CHECK(HasQuery(pair, HardwareQuery::Memory), "both of them");
    CHECK(!HasQuery(pair, HardwareQuery::USB), "and nothing else");
    CHECK(HasQuery(HardwareQuery::All, HardwareQuery::Bluetooth), "All contains every category");
    CHECK(HasQuery(HardwareQuery::All, HardwareQuery::Sensors), "including the sensor flag");
}

static void TestCacheHelpers() {
    std::printf("CPU cache helpers\n");
    CPUInfo cpu;
    CPUCacheInfo level1;
    level1.level = 1;
    level1.type = CPUCacheType::Data;
    level1.sizeBytes = 48ull * 1024;
    level1.instanceCount = 8;
    level1.associativity = 12;
    level1.lineSizeBytes = 64;
    cpu.caches.push_back(level1);

    CPUCacheInfo level3;
    level3.level = 3;
    level3.type = CPUCacheType::Unified;
    level3.sizeBytes = 24ull * 1024 * 1024;
    cpu.caches.push_back(level3);

    CHECK(cpu.TotalCacheSize(1) == 8 * 48ull * 1024, "L1 totals across every instance");
    CHECK(cpu.TotalCacheSize(3) == 24ull * 1024 * 1024, "a single L3 totals to itself");
    CHECK(cpu.TotalCacheSize(2) == 0, "a level the CPU does not have totals to zero");

    const std::string described = level1.Describe();
    CHECK(described.find("L1 data") == 0, "Describe names the level and the kind");
    CHECK(described.find("8 x 48 KB") != std::string::npos, "and the instance count");
    CHECK(described.find("12-way") != std::string::npos, "and the associativity");

    cpu.instructionSets = { "AVX2", "AES-NI" };
    CHECK(cpu.HasInstructionSet("avx2"), "instruction-set lookup ignores case");
    CHECK(!cpu.HasInstructionSet("AVX"), "and does not match a prefix");
}

static void TestReportShape() {
    std::printf("Report building\n");
    HardwareSnapshot snapshot;
    snapshot.captured = HardwareQuery::CPU | HardwareQuery::Memory;
    snapshot.cpu.model = "Test CPU";
    snapshot.cpu.physicalCores = 4;
    snapshot.cpu.logicalCores = 8;
    snapshot.cpu.socket = "";                 // absent: must not become a row
    snapshot.memory.totalBytes = 8ull * 1024 * 1024 * 1024;

    const auto groups = UltraCanvasHardwareInfo::BuildReport(snapshot);
    bool sawCPU = false, sawMemory = false, sawEmptyValue = false, sawSocket = false;
    for (const auto& group : groups) {
        if (group.id == "cpu") sawCPU = true;
        if (group.id == "memory") sawMemory = true;
        for (const auto& property : group.properties) {
            if (property.value.empty()) sawEmptyValue = true;
            if (property.id == "socket") sawSocket = true;
        }
    }
    CHECK(sawCPU, "a captured CPU produces a processor group");
    CHECK(sawMemory, "and captured memory produces a memory group");
    CHECK(!sawEmptyValue, "no row carries an empty value");
    CHECK(!sawSocket, "a value the platform could not read produces no row at all");

    // Categories that were never captured must not appear as empty sections.
    for (const auto& group : groups)
        CHECK(group.id != "usb" && group.id != "bluetooth",
              "an uncaptured category produces no group");

    // A natively-running process says nothing about emulation; one that is
    // emulated must say so, because the instruction sets then describe the
    // emulator rather than the machine.
    auto HasRow = [](const std::vector<HardwarePropertyGroup>& all,
                     const std::string& id) {
        for (const auto& group : all)
            for (const auto& property : group.properties)
                if (property.id == id) return true;
        return false;
    };
    CHECK(!HasRow(groups, "emulation"), "a native CPU produces no emulation row");

    snapshot.cpu.emulation = "x64 \xE2\x86\x92 ARM64";
    const auto emulated = UltraCanvasHardwareInfo::BuildReport(snapshot);
    CHECK(HasRow(emulated, "emulation"), "an emulated CPU is reported as such");
}

// The psABI level rules, checked against synthetic feature sets rather than
// whatever CPU the test happens to run on. These are the cases that matter: a
// level must not be raised by an extension that belongs to no level, and losing
// one member of a level must drop the whole level.
static void TestMicroarchitectureLevel() {
    std::printf("x86-64 microarchitecture level\n");
    using UltraCanvas::HardwareInfoBackend::X86CpuFeatures;
    using UltraCanvas::HardwareInfoBackend::X86MicroarchitectureLevel;

    X86CpuFeatures baseline;
    CHECK(X86MicroarchitectureLevel(baseline) == 1, "a featureless CPU is v1");

    X86CpuFeatures v2 = baseline;
    v2.cx16 = v2.lahf = v2.popcnt = v2.sse3 = v2.ssse3 = v2.sse41 = v2.sse42 = true;
    CHECK(X86MicroarchitectureLevel(v2) == 2, "the v2 feature set is v2");

    X86CpuFeatures v3 = v2;
    v3.avx = v3.avx2 = v3.bmi1 = v3.bmi2 = v3.f16c = v3.fma = v3.lzcnt = v3.movbe =
        v3.osxsave = true;
    CHECK(X86MicroarchitectureLevel(v3) == 3, "the v3 feature set is v3");

    X86CpuFeatures v4 = v3;
    v4.avx512f = v4.avx512bw = v4.avx512cd = v4.avx512dq = v4.avx512vl = true;
    CHECK(X86MicroarchitectureLevel(v4) == 4, "the v4 feature set is v4");

    // GFNI, VAES, VPCLMULQDQ and SHA belong to no level: -march=x86-64-vN never
    // emits them, so finding them must not raise the number a builder is told
    // to target.
    X86CpuFeatures v3PlusOptIn = v3;
    v3PlusOptIn.gfni = v3PlusOptIn.vaes = v3PlusOptIn.vpclmulqdq = v3PlusOptIn.sha = true;
    CHECK(X86MicroarchitectureLevel(v3PlusOptIn) == 3,
          "GFNI, VAES, VPCLMULQDQ and SHA do not raise the level");

    X86CpuFeatures v4MinusVL = v4;
    v4MinusVL.avx512vl = false;
    CHECK(X86MicroarchitectureLevel(v4MinusVL) == 3, "v4 without AVX512VL falls back to v3");

    X86CpuFeatures v3MinusOsxsave = v3;
    v3MinusOsxsave.osxsave = false;
    CHECK(X86MicroarchitectureLevel(v3MinusOsxsave) == 2, "v3 without OSXSAVE falls back to v2");

    X86CpuFeatures v2MinusPopcnt = v2;
    v2MinusPopcnt.popcnt = false;
    CHECK(X86MicroarchitectureLevel(v2MinusPopcnt) == 1, "v2 without POPCNT falls back to v1");
}

static void TestLiveCapture() {
    std::printf("Live capture on this machine\n");
    const std::string backend = UltraCanvasHardwareInfo::GetBackendName();
    CHECK(!backend.empty(), "the backend names itself");
    std::printf("  (backend: %s, available: %s)\n", backend.c_str(),
                UltraCanvasHardwareInfo::IsAvailable() ? "yes" : "no");

    HardwareSnapshot snapshot = UltraCanvasHardwareInfo::Capture();
    CHECK(snapshot.capturedAtUnixSeconds > 0, "the snapshot is stamped");
    CHECK(snapshot.Has(HardwareQuery::CPU), "a full capture reports the CPU as captured");

    // On x86 the shared CPUID detector must have run: a level of 0 there would
    // mean the architecture guard compiled it out.
#if defined(__i386__) || defined(__x86_64__) || defined(_M_IX86) || defined(_M_X64)
    CHECK(snapshot.cpu.x86MicroarchitectureLevel >= 1,
          "an x86 capture reports a microarchitecture level");
    CHECK(snapshot.cpu.x86MicroarchitectureLevel <= 4, "and it is in range");
    CHECK(!snapshot.cpu.instructionSets.empty(), "and names the instruction sets it found");
#else
    CHECK(snapshot.cpu.x86MicroarchitectureLevel == 0,
          "a non-x86 capture reports no x86 level");
#endif

    if (UltraCanvasHardwareInfo::IsAvailable()) {
        CHECK(snapshot.cpu.logicalCores >= 1, "at least one logical core is reported");
        CHECK(snapshot.cpu.physicalCores >= 1, "and at least one physical core");
        CHECK(snapshot.cpu.physicalCores <= snapshot.cpu.logicalCores,
              "physical cores never outnumber threads");
        CHECK(snapshot.memory.totalBytes > 0, "the memory the system can use is reported");
        CHECK(snapshot.memory.availableBytes <= snapshot.memory.totalBytes,
              "available memory never exceeds it");
        CHECK(snapshot.memory.installedBytes == 0 || snapshot.memory.installedBytes >= snapshot.memory.totalBytes,
              "and it never exceeds the installed memory, where that is known");
    }

    // A narrowed capture must leave everything else alone.
    const HardwareSnapshot cpuOnly =
        UltraCanvasHardwareInfo::Capture(HardwareQuery::CPU, /*forceRefresh*/ true);
    CHECK(cpuOnly.Has(HardwareQuery::CPU), "a CPU query reports the CPU");
    CHECK(!cpuOnly.Has(HardwareQuery::USB), "and does not claim to have walked the USB tree");
    CHECK(cpuOnly.usbDevices.empty(), "which it did not");
    CHECK(cpuOnly.storage.empty(), "nor the drives");

    // The same must hold when the answer comes from the cache the full capture
    // above left behind, rather than from a fresh probe.
    const HardwareSnapshot cached =
        UltraCanvasHardwareInfo::Capture(HardwareQuery::CPU, /*forceRefresh*/ false);
    CHECK(cached.Has(HardwareQuery::CPU), "a cache-served query still reports the CPU");
    CHECK(!cached.Has(HardwareQuery::Storage), "and reports only what was asked for");
    CHECK(cached.storage.empty(), "carrying none of the broader snapshot it came from");
    CHECK(cached.cpu.logicalCores == cpuOnly.cpu.logicalCores,
          "while still answering the part that was asked for");

    // Refreshing sensors must never add or drop devices: callers hold indices.
    const size_t storageCount = snapshot.storage.size();
    const size_t networkCount = snapshot.network.size();
    UltraCanvasHardwareInfo::RefreshSensors(snapshot);
    CHECK(snapshot.storage.size() == storageCount, "a sensor refresh keeps the drive list");
    CHECK(snapshot.network.size() == networkCount, "and the interface list");

    const std::string text = UltraCanvasHardwareInfo::ToText(snapshot);
    CHECK(!text.empty(), "the text report is not empty");

    JSONParseResult result;
    const JSONValue parsed = JSON::Parse(UltraCanvasHardwareInfo::ToJSON(snapshot), &result);
    CHECK(result.success, "the JSON export parses back");
    CHECK(parsed.IsObject(), "as an object");
    CHECK(parsed.Get("backend").GetString() == backend, "carrying the backend name");
    CHECK(parsed.Get("cpu").IsObject(), "and the CPU block");
}

static void TestMaskingAppliesToCapture() {
    std::printf("Masking is applied to captured values\n");
    HardwareInfoOptions options;
    options.maskIdentifiers = true;
    UltraCanvasHardwareInfo::SetOptions(options);
    const HardwareSnapshot masked =
        UltraCanvasHardwareInfo::Capture(HardwareQuery::Network, /*forceRefresh*/ true);
    bool anyAddress = false, allMasked = true;
    for (const auto& adapter : masked.network) {
        if (adapter.macAddress.empty()) continue;
        anyAddress = true;
        if (adapter.macAddress.find('*') == std::string::npos) allMasked = false;
    }
    CHECK(!anyAddress || allMasked, "every MAC address comes back masked");

    options.maskIdentifiers = false;
    UltraCanvasHardwareInfo::SetOptions(options);
    const HardwareSnapshot plain =
        UltraCanvasHardwareInfo::Capture(HardwareQuery::Network, /*forceRefresh*/ true);
    bool anyPlain = false;
    for (const auto& adapter : plain.network)
        if (!adapter.macAddress.empty() && adapter.macAddress.find('*') == std::string::npos)
            anyPlain = true;
    CHECK(!anyAddress || anyPlain, "and unmasked once the caller opts out");

    options.maskIdentifiers = true;
    UltraCanvasHardwareInfo::SetOptions(options);
}

// The busy share between two readings, and where there is none to give.
static void TestCPUUtilization() {
    std::printf("-- CPU utilisation --\n");
    const auto share = UltraCanvasHardwareInfo::CPUUtilization(100, 1000, 350, 2000);
    CHECK(share && std::fabs(*share - 25.0) < 1e-9, "250 busy of 1000 elapsed is 25 %");
    CHECK(!UltraCanvasHardwareInfo::CPUUtilization(0, 0, 50, 100), "no earlier reading, no figure");
    CHECK(!UltraCanvasHardwareInfo::CPUUtilization(10, 100, 10, 100), "no time elapsed, no figure");
    CHECK(!UltraCanvasHardwareInfo::CPUUtilization(90, 100, 10, 50), "counters that went back (a reset), no figure");
    const auto full = UltraCanvasHardwareInfo::CPUUtilization(0, 100, 150, 200);
    CHECK(full && *full == 100.0, "never above 100 %");

#if defined(ULTRACANVAS_HARDWAREINFO_NATIVE)
    uint64_t busy = 0, total = 0;
    CHECK(HardwareInfoBackend::ReadCPUTimes(busy, total) && total > 0 && busy <= total,
          "this machine's CPU time counters are read");
    HardwareSnapshot snapshot = UltraCanvasHardwareInfo::Capture(HardwareQuery::CPU | HardwareQuery::Sensors, true);
    CHECK(snapshot.cpu.cpuTotalTime > 0 && !snapshot.cpu.utilizationPercent,
          "a capture keeps the counters, and has no utilisation yet");
    volatile double sink = 0;
    for (int i = 0; i < 20000000; ++i) sink = sink + std::sqrt(static_cast<double>(i));
    UltraCanvasHardwareInfo::RefreshSensors(snapshot);
    CHECK(snapshot.cpu.utilizationPercent && *snapshot.cpu.utilizationPercent >= 0.0 &&
                  *snapshot.cpu.utilizationPercent <= 100.0,
          "RefreshSensors works the utilisation out since the capture");
#endif
}

// The four parts of the memory add up to what the system can use, whatever the counters say.
static void TestMemoryUsage() {
    std::printf("-- What the memory is used for --\n");
    auto sum = [](const MemoryUsage& u) {
        return u.applicationBytes + u.systemBytes + u.cacheBytes + u.freeBytes;
    };
    const MemoryUsage usual = UltraCanvasHardwareInfo::DivideMemory(1000, 400, 300, 200);
    CHECK(usual.applicationBytes == 400 && usual.cacheBytes == 300 && usual.freeBytes == 200,
          "what was counted is kept");
    CHECK(usual.systemBytes == 100, "the system has what is left");
    const MemoryUsage over = UltraCanvasHardwareInfo::DivideMemory(1000, 800, 300, 200);
    CHECK(sum(over) == 1000 && over.applicationBytes == 500 && over.systemBytes == 0,
          "counters that add up to too much are cut to the total");
    CHECK(sum(UltraCanvasHardwareInfo::DivideMemory(0, 5, 5, 5)) == 0, "nothing of nothing");

    HardwareSnapshot snapshot;
    snapshot.captured = HardwareQuery::Memory;
    snapshot.memory.totalBytes = 1000;
    auto hasRow = [&snapshot](const std::string& id) {
        for (const auto& group : UltraCanvasHardwareInfo::BuildReport(snapshot))
            for (const auto& property : group.properties)
                if (property.id == id) return true;
        return false;
    };
    CHECK(!hasRow("cache"), "no division, no rows");
    CHECK(!JSON::Parse(UltraCanvasHardwareInfo::ToJSON(snapshot)).Get("memory").Get("usage").IsObject(),
          "and none in the JSON");
    snapshot.memory.usage = usual;
    CHECK(hasRow("applications") && hasRow("system") && hasRow("cache") && hasRow("free"), "a row for each part");
    CHECK(JSON::Parse(UltraCanvasHardwareInfo::ToJSON(snapshot)).Get("memory").Get("usage")
                  .Get("cacheBytes").GetInteger() == 300,
          "and the JSON has them");

#if defined(ULTRACANVAS_HARDWAREINFO_NATIVE)
    HardwareSnapshot live = UltraCanvasHardwareInfo::Capture(HardwareQuery::Memory, true);
    CHECK(live.memory.usage.has_value(), "this machine says what its memory is used for");
    if (live.memory.usage) {
        CHECK(sum(*live.memory.usage) == live.memory.totalBytes, "the parts add up to what the system can use");
        CHECK(live.memory.usage->applicationBytes > 0, "the processes hold some of it, this test among them");
    }
    // 64 MB written to, so really there: the next reading of the same
    // snapshot is a new one. No figure is asserted: other processes move too.
    std::vector<char> held(64u * 1024 * 1024, 1);
    live.memory.usage.reset();
    UltraCanvasHardwareInfo::RefreshSensors(live);
    CHECK(live.memory.usage && sum(*live.memory.usage) == live.memory.totalBytes && held.back() == 1,
          "a refresh reads them again");
#endif
}

static void TestNetworkTotal() {
    std::printf("What went over the network as a whole\n");
    auto total = [](const std::vector<NetworkAdapterTraffic>& adapters, uint64_t received, uint64_t sent) {
        const NetworkTraffic traffic = UltraCanvasHardwareInfo::TotalNetworkTraffic(adapters);
        return traffic.bytesReceived == received && traffic.bytesSent == sent;
    };
    CHECK(total({{"wlan0", true, 1100, 550}, {"wg0", false, 1000, 500}}, 1100, 550),
          "a VPN's bytes are counted once, on the network card");
    CHECK(total({{"wg0", false, 1000, 500}, {"wlan0", true, 1100, 550}}, 1100, 550), "in whatever order");
    CHECK(total({{"eth0", true, 1000, 500}, {"wlan0", true, 200, 100}}, 1200, 600), "two network cards are both counted");
    CHECK(total({{"Ethernet", true, 5000, 900}, {"vEthernet (External)", false, 4000, 800}, {"Wi-Fi", true, 0, 0}},
                5000, 900),
          "a virtual switch over a card is not counted again");
    CHECK(total({{"eth0", false, 1000, 500}, {"tun0", false, 900, 450}}, 1000, 500),
          "with no hardware at all, the busiest adapter");
    CHECK(total({{"wlan0", true, 0, 0}, {"ppp0", false, 700, 300}}, 700, 300),
          "a dial-up connection counts while the network cards carried nothing");
    CHECK(total({}, 0, 0), "no adapter, no traffic");
}

static void TestNetworkTraffic() {
    std::printf("Network traffic\n");
#if defined(ULTRACANVAS_HARDWAREINFO_NATIVE)
    HardwareSnapshot live = UltraCanvasHardwareInfo::Capture(HardwareQuery::Network, /*forceRefresh*/ true);
    bool online = false;
    uint64_t received = 0, sent = 0;
    for (const auto& adapter : live.network) {
        if (adapter.type == NetworkLinkType::Loopback) continue;
        online = online || (adapter.up && adapter.connected && !adapter.ipv4Addresses.empty());
        received += adapter.bytesReceived;
        sent += adapter.bytesSent;
    }
    if (!online) {
        std::printf("  (no connected network adapter here: the counters are not checked)\n");
        return;
    }
    CHECK(received > 0 && sent > 0, "a connected adapter has received and sent something");
    for (auto& adapter : live.network) adapter.bytesReceived = adapter.bytesSent = 0;
    UltraCanvasHardwareInfo::RefreshSensors(live);
    uint64_t receivedNow = 0, sentNow = 0;
    for (const auto& adapter : live.network) {
        if (adapter.type == NetworkLinkType::Loopback) continue;
        receivedNow += adapter.bytesReceived;
        sentNow += adapter.bytesSent;
    }
    CHECK(receivedNow >= received && sentNow >= sent, "a refresh reads the totals again");

    bool hardware = false;
    for (const auto& adapter : UltraCanvasHardwareInfo::ListNetworkTraffic()) {
        std::printf("  %-28s %-9s %llu received, %llu sent\n", adapter.name.c_str(),
                    adapter.hardware ? "hardware" : "", static_cast<unsigned long long>(adapter.bytesReceived),
                    static_cast<unsigned long long>(adapter.bytesSent));
        hardware = hardware || adapter.hardware;
    }
    const NetworkTraffic all =
        UltraCanvasHardwareInfo::TotalNetworkTraffic(UltraCanvasHardwareInfo::ListNetworkTraffic());
    CHECK(all.bytesReceived > 0 && all.bytesSent > 0, "and the network as a whole has its totals");
    if (!hardware) std::printf("  (no hardware adapter here: the busiest one is taken)\n");
#endif
}

// One record of an SMBIOS table: header, formatted bytes, strings, terminators.
static void AppendRecord(std::vector<uint8_t>& table, uint8_t type, std::vector<uint8_t> body,
                         const std::vector<std::string>& strings) {
    table.push_back(type);
    table.push_back(static_cast<uint8_t>(4 + body.size()));
    table.push_back(static_cast<uint8_t>(table.size()));   // the handle: any number
    table.push_back(0);
    table.insert(table.end(), body.begin(), body.end());
    for (const std::string& text : strings) {
        table.insert(table.end(), text.begin(), text.end());
        table.push_back(0);
    }
    table.push_back(0);
    if (strings.empty()) table.push_back(0);
}

static void TestSmbiosTable() {
    std::printf("-- The firmware's table --\n");
    std::vector<uint8_t> table;
    AppendRecord(table, 1, {1, 2}, {"Maker", " Model  "});
    AppendRecord(table, 32, {0, 0, 0}, {});            // no strings: two zeros, both to be skipped
    AppendRecord(table, 16, {3, 3}, {});
    AppendRecord(table, 17, {0x34, 0x12, 0x78, 0x56, 1}, {"DIMM 0"});
    AppendRecord(table, 127, {}, {});
    table.insert(table.end(), 32, 0xFF);               // whatever follows the end is not read
    const auto records = HardwareInfoBackend::ParseSmbiosTable(table.data(), table.size());
    CHECK(records.size() == 5, "every record is found, the ones behind a record without strings too");
    if (records.size() == 5) {
        CHECK(records[0].String(4) == "Maker" && records[0].String(5) == "Model", "strings by their number, trimmed");
        CHECK(records[1].strings.empty() && records[3].type == 17, "the memory device is where it belongs");
        CHECK(records[3].Word(4) == 0x1234 && records[3].DWord(4) == 0x56781234u && records[3].String(8) == "DIMM 0",
              "and reads as it was written");
        CHECK(records[3].Word(200) == 0 && records[3].DWord(6) == 0 && records[3].String(200).empty(),
              "an offset past the record is nothing");
    }
    CHECK(HardwareInfoBackend::ParseSmbiosTable(table.data(), 0).empty(), "an empty table has no records");
    for (size_t length = 0; length < table.size(); ++length)   // never past the end, however it is cut
        HardwareInfoBackend::ParseSmbiosTable(std::vector<uint8_t>(table.begin(), table.begin() + static_cast<long>(length)).data(), length);
}

static void TestInstalledMemory() {
    std::printf("-- The memory installed --\n");
    constexpr uint64_t kGB = 1024ull * 1024 * 1024;
    MemoryInfo memory;
    memory.totalBytes = 10 * kGB;
    HardwareInfoBackend::SettleInstalledMemory(memory);
    CHECK(memory.installedBytes == 0, "not known without modules");
    memory.modules.resize(2);
    memory.modules[0].sizeBytes = 4 * kGB;
    memory.modules[1].sizeBytes = 8 * kGB;
    HardwareInfoBackend::SettleInstalledMemory(memory);
    CHECK(memory.installedBytes == 12 * kGB, "the modules together");
    memory.installedBytes = 16 * kGB;
    HardwareInfoBackend::SettleInstalledMemory(memory);
    CHECK(memory.installedBytes == 16 * kGB, "a backend's own figure is kept");
    memory.installedBytes = 1 * kGB;
    HardwareInfoBackend::SettleInstalledMemory(memory);
    CHECK(memory.installedBytes == 0, "less than the system uses is no answer");

    HardwareSnapshot snapshot;
    snapshot.captured = HardwareQuery::Memory;
    snapshot.memory.totalBytes = 10 * kGB;
    auto row = [&snapshot](const std::string& id) {
        for (const auto& group : UltraCanvasHardwareInfo::BuildReport(snapshot))
            for (const auto& property : group.properties)
                if (property.id == id) return property.value;
        return std::string();
    };
    CHECK(row("installed").empty() && row("usable") == "10.0 GB" && row("reserved").empty(),
          "what the system can use is not called installed");
    snapshot.memory.installedBytes = 12 * kGB;
    CHECK(row("installed") == "12.0 GB" && row("usable") == "10.0 GB" && row("reserved") == "2.00 GB",
          "installed, usable, and the difference");
    CHECK(JSON::Parse(UltraCanvasHardwareInfo::ToJSON(snapshot)).Get("memory").Get("installedBytes").GetInteger() ==
                  static_cast<int64_t>(12 * kGB),
          "and the JSON has it");
}

static void TestProcessMemory() {
    std::printf("-- The memory each program holds --\n");
    auto process = [](int id, const std::string& name, const std::string& program, const std::string& description,
                      std::optional<uint64_t> bytes) {
        ProcessMemory p;
        p.processId = id;
        p.name = name;
        p.program = program;
        p.description = description;
        p.memoryBytes = bytes;
        return p;
    };
    const auto windows = UltraCanvasHardwareInfo::GroupProcessMemory({
        process(1, "svchost", "", "", 50),
        process(2, "chrome", "C:\\Chrome\\chrome.exe", "Google Chrome", 100),
        process(3, "chrome", "c:\\chrome\\Chrome.exe", "Google Chrome", 200),
        process(4, "svchost", "C:\\Windows\\svchost.exe", "Host Process", 5),
        process(5, "setup", "C:\\A\\setup.exe", "", 7),
        process(6, "setup", "C:\\B\\setup.exe", "B", 8),
        process(7, "Setup", "", "", 9),
        process(8, "secret", "C:\\secret.exe", "", std::nullopt),
    });
    CHECK(windows.size() == 5, "a program is one application, whatever the case of its path");
    if (windows.size() == 5) {
        CHECK(windows[0].name == "Google Chrome" && windows[0].memoryBytes == 300 && windows[0].processIds.size() == 2,
              "the largest first, its processes together");
        CHECK(windows[1].name == "Host Process" && windows[1].memoryBytes == 55,
              "a process whose program is not told goes with the only one of its name");
        CHECK(windows[2].name == "Setup" && windows[2].program.empty() && windows[3].name == "B" &&
                      windows[4].name == "setup",
              "and stays apart where there are several");
    }
    const auto mac = UltraCanvasHardwareInfo::GroupProcessMemory({
        process(1, "Browser", "/Applications/Browser.app/Contents/MacOS/Browser", "", 10),
        process(2, "Browser Helper",
                "/Applications/Browser.app/Contents/Frameworks/Browser Helper.app/Contents/MacOS/Browser Helper", "", 20),
        process(3, "launchd", "/sbin/launchd", "", 5),
    });
    CHECK(mac.size() == 2 && mac[0].name == "Browser" && mac[0].program == "/Applications/Browser.app" &&
                  mac[0].memoryBytes == 30 && mac[1].name == "launchd",
          "a bundle's helpers are the bundle's");
    CHECK(UltraCanvasHardwareInfo::GroupProcessMemory({}).empty(), "nothing of nothing");

#if defined(ULTRACANVAS_HARDWAREINFO_NATIVE)
#if defined(_WIN32)
    const int self = _getpid();
#else
    const int self = static_cast<int>(::getpid());
#endif
    std::vector<char> held(64u * 1024 * 1024, 1);   // written to, so really there
    bool found = false;
    const auto processes = UltraCanvasHardwareInfo::ListProcessMemory();
    for (const auto& p : processes) {
        if (p.processId != self) continue;
        found = true;
        CHECK(p.memoryBytes && *p.memoryBytes >= held.size() && held.back() == 1, "this test holds what it filled");
        CHECK(!p.name.empty() && p.program.find(p.name) != std::string::npos, "its program is known");
    }
    CHECK(found, "this test is among the processes");
    const auto applications = UltraCanvasHardwareInfo::GroupProcessMemory(processes);
    std::printf("  %zu processes, %zu applications\n", processes.size(), applications.size());
    for (size_t i = 0; i < applications.size() && i < 5; ++i)
        std::printf("  %-32s %3zu  %s\n", applications[i].name.c_str(), applications[i].processIds.size(),
                    UltraCanvasHardwareInfo::FormatBytes(applications[i].memoryBytes).c_str());
#endif
}

// ----- The report in another language -----

// Every row and title of a report, by its place: "memory#installed" and
// "memory" to what is shown for it.
static std::map<std::string, std::string> Shown(const std::vector<HardwarePropertyGroup>& groups, bool names) {
    std::map<std::string, std::string> all;
    std::function<void(const HardwarePropertyGroup&)> add = [&](const HardwarePropertyGroup& group) {
        all[group.id] = group.title;
        for (const auto& property : group.properties)
            all[group.id + "#" + property.id] = names ? property.name : property.value;
        for (const auto& child : group.subGroups) add(child);
    };
    for (const auto& group : groups) add(group);
    return all;
}

// A machine with something in every part of the report.
static HardwareSnapshot FullMachine() {
    HardwareSnapshot machine;
    machine.captured = HardwareQuery::All;
    machine.system.osName = "Test OS";
    machine.system.chassisType = "Low Profile Desktop";
    machine.system.uptimeSeconds = 86400 * 3 + 3600;
    machine.cpu.model = "Test CPU";
    machine.cpu.physicalCores = 6;
    machine.cpu.utilizationPercent = 12.5;
    machine.cpu.coreGroups.push_back(CPUCoreGroup());
    machine.cpu.coreGroups.back().name = "Performance";
    machine.cpu.coreGroups.back().physicalCores = 2;
    // A hybrid processor has a first-level cache of each kind of core.
    machine.cpu.caches.resize(2);
    for (CPUCacheInfo& cache : machine.cpu.caches) {
        cache.level = 1;
        cache.type = CPUCacheType::Data;
        cache.sizeBytes = 32 * 1024;
        cache.instanceCount = 2;
        cache.lineSizeBytes = 64;
    }
    machine.memory.installedBytes = 12ull << 30;
    machine.memory.totalBytes = 10ull << 30;
    machine.memory.slotsTotal = machine.memory.slotsUsed = 2;
    machine.memory.modules.resize(2);
    machine.memory.modules[0].locator = machine.memory.modules[1].locator = "DIMM 0";
    machine.memory.modules[0].bankLocator = "CHANNEL A";
    machine.memory.modules[1].bankLocator = "CHANNEL B";
    machine.memory.modules[0].sizeBytes = 4ull << 30;
    machine.memory.modules[1].sizeBytes = 8ull << 30;
    machine.gpus.resize(1);
    machine.gpus[0].kind = GPUKind::Integrated;
    machine.npus.resize(1);
    machine.storage.resize(1);
    machine.storage[0].media = StorageMedia::SSD;
    machine.storage[0].connector = "SATA (Internal)";
    machine.network.resize(1);
    machine.network[0].name = "eth0";
    machine.network[0].duplex = "full";
    machine.usbControllers.resize(1);
    machine.usbDevices.resize(1);
    machine.usbDevices[0].deviceClass = "HIDClass";
    machine.bluetoothAdapters.resize(1);
    machine.warnings = {{HardwareNote::DriveTemperatures, "reason one"},
                        {HardwareNote::DriveTemperatures, "reason two"},
                        {HardwareNote::NoWiFiAdapter, "no radio"}};
    return machine;
}

static void TestReportLanguage() {
    std::printf("-- The report in another language --\n");
    const HardwareSnapshot machine = FullMachine();
    const auto english = Shown(UltraCanvasHardwareInfo::BuildReport(machine), true);
    const auto values = Shown(UltraCanvasHardwareInfo::BuildReport(machine), false);
    const std::string json = UltraCanvasHardwareInfo::ToJSON(machine);
    const auto at = [](const std::map<std::string, std::string>& map, const std::string& key) {
        const auto found = map.find(key);
        return found != map.end() ? found->second : std::string("(none)");
    };

    CHECK(at(english, "memory#installed") == "Installed" && at(values, "memory#installed") == "12.0 GB",
          "without a catalogue it is English");
    CHECK(at(values, "system#chassis") == "Desktop" && at(values, "usb.device.0#class") == "Input device" &&
              at(values, "network.0#duplex") == "Full duplex" && at(values, "storage.0#connector") == "SATA (Internal)",
          "a backend's words are the report's own");
    CHECK(at(values, "system#uptime") == "3 days, 01:00", "the days of the uptime are a word");
    CHECK(at(english, "cpu.cache#0") != "(none)" && at(english, "cpu.cache#1") != "(none)",
          "two caches of one name are two rows");
    CHECK(at(english, "memory.module.0") == "DIMM 0, CHANNEL A" && at(english, "memory.module.1") == "DIMM 0, CHANNEL B",
          "two modules the firmware names alike are told apart by their bank");
    CHECK(at(values, "notes#1") == "The temperatures of the drives cannot be read." &&
              at(values, "notes#2") == "No Wi-Fi adapter was found." && at(values, "notes#3") == "(none)",
          "what is missing is said once, without the technical reason");
    CHECK(json.find("reason one") != std::string::npos && json.find("reason two") != std::string::npos,
          "which the JSON has");

    // A catalogue that marks every text of the report: what comes out
    // unmarked was not translated. Written from the shipped English set, so a
    // text of the report that is missing there fails too.
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / PathFromUtf8("hardware-info-test-locale");
    std::error_code error;
    std::filesystem::remove_all(root, error);
    std::filesystem::create_directories(root / "de", error);
    std::string shipped;
    {
        std::ifstream stream(PathFromUtf8(std::string(HARDWAREINFO_LOCALE_DIR) + "/en/Standard.json"), std::ios::binary);
        shipped.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    }
    LocalisationCatalogue catalogue;
    std::string problem;
    CHECK(LocalisationCatalogue::Parse(shipped, catalogue, problem), "the shipped English set is read");
    catalogue.language = "de";
    for (auto& entry : catalogue.entries) entry.second = "\xC2\xAB" + entry.second + "\xC2\xBB";
    for (auto& entry : catalogue.plurals)
        for (auto& form : entry.second) form.second = "\xC2\xAB" + form.second + "\xC2\xBB";
    { std::ofstream(root / "de" / "Standard.json", std::ios::binary) << catalogue.Serialize(); }
    UltraLocalisation::SetFolders(PathToUtf8(root), std::string());
    UltraLocalisation::SetFormatSource(UltraLocalisation::FormatSource::Language);
    CHECK(UltraLocalisation::Load("de", "HardwareInfoTest"), "the marked language is loaded");

    const auto report = UltraCanvasHardwareInfo::BuildReport(machine);
    const auto marked = Shown(report, true);
    const auto markedValues = Shown(report, false);
    bool sameIds = marked.size() == english.size();
    for (const auto& entry : english) sameIds = sameIds && marked.count(entry.first) == 1;
    CHECK(sameIds, "the ids are the same in every language");

    // Names that are the machine's or a technology's, not words.
    const std::set<std::string> names = {"usb", "bluetooth", "gpu.0", "npu.0", "storage.0", "network.0",
                                         "memory.module.0", "memory.module.1", "network.0#mtu"};
    int unmarked = 0;
    for (const auto& entry : marked) {
        const bool number = entry.first.rfind("notes#", 0) == 0;   // a note's number
        if (names.count(entry.first) || number || entry.second.find("\xC2\xAB") != std::string::npos) continue;
        std::printf("  not translated: %s = %s\n", entry.first.c_str(), entry.second.c_str());
        ++unmarked;
    }
    for (const char* key : {"system#chassis", "system#uptime", "cpu.cores.0", "gpu.0#type", "storage.0#type",
                            "storage.0#connector", "storage.0#removable", "network.0#state", "network.0#duplex",
                            "usb.device.0#class", "bluetooth.0#none", "memory#slots", "notes#1", "notes#2"}) {
        if (at(markedValues, key).find("\xC2\xAB") != std::string::npos) continue;
        std::printf("  not translated: %s = %s\n", key, at(markedValues, key).c_str());
        ++unmarked;
    }
    CHECK(unmarked == 0, "every name, title and word of the report goes through the catalogue");
    CHECK(at(markedValues, "memory#installed") == "\xC2\xAB" "12,0 GB\xC2\xBB" &&
              at(markedValues, "cpu#usage").find("12,5") == 0,
          "numbers are written as the language writes them");
    CHECK(UltraCanvasHardwareInfo::ToJSON(machine) == json, "the JSON is the same in every language");

    UltraLocalisation::Reset();
    UltraLocalisation::SetFormatSource(UltraLocalisation::FormatSource::Language);
    std::filesystem::remove_all(root, error);
}

#if defined(__linux__) && !defined(__ANDROID__)
// What udev's dmi_memory_id (systemd 255) wrote for a machine with a module of
// 48 GB in the first slot, none in the second, and a laptop's module in the
// third, as the database keeps it.
static const char* const kUdevEntry =
    "I:4242\n"
    "E:MEMORY_ARRAY_LOCATION=System Board Or Motherboard\n"
    "E:MEMORY_ARRAY_MAX_CAPACITY=34359738368\n"
    "E:MEMORY_DEVICE_0_TOTAL_WIDTH=64\n"
    "E:MEMORY_DEVICE_0_DATA_WIDTH=64\n"
    "E:MEMORY_DEVICE_0_SIZE=51539607552\n"
    "E:MEMORY_DEVICE_0_FORM_FACTOR=DIMM\n"
    "E:MEMORY_DEVICE_0_LOCATOR=DIMM_A1\n"
    "E:MEMORY_DEVICE_0_BANK_LOCATOR=BANK 0\n"
    "E:MEMORY_DEVICE_0_TYPE=DDR5\n"
    "E:MEMORY_DEVICE_0_TYPE_DETAIL=Synchronous\n"
    "E:MEMORY_DEVICE_0_SPEED_MTS=5600\n"
    "E:MEMORY_DEVICE_0_MANUFACTURER=Micron\n"
    "E:MEMORY_DEVICE_0_SERIAL_NUMBER=AB\n"
    "E:MEMORY_DEVICE_0_ASSET_TAG=Asset\n"
    "E:MEMORY_DEVICE_0_PART_NUMBER=CT48G56\n"
    "E:MEMORY_DEVICE_0_RANK=1\n"
    "E:MEMORY_DEVICE_0_CONFIGURED_SPEED_MTS=4800\n"
    "E:MEMORY_DEVICE_0_MINIMUM_VOLTAGE=1\n"
    "E:MEMORY_DEVICE_0_MAXIMUM_VOLTAGE=1\n"
    "E:MEMORY_DEVICE_0_CONFIGURED_VOLTAGE=1\n"
    "E:MEMORY_DEVICE_0_MEMORY_TECHNOLOGY=<OUT OF SPEC>\n"
    "E:MEMORY_DEVICE_0_FIRMWARE_VERSION=Not Specified\n"
    "E:MEMORY_DEVICE_1_PRESENT=0\n"
    "E:MEMORY_DEVICE_1_FORM_FACTOR=DIMM\n"
    "E:MEMORY_DEVICE_1_LOCATOR=DIMM_A2\n"
    "E:MEMORY_DEVICE_1_BANK_LOCATOR=BANK 1\n"
    "E:MEMORY_DEVICE_1_TYPE=Unknown\n"
    "E:MEMORY_DEVICE_1_TYPE_DETAIL=Synchronous\n"
    "E:MEMORY_DEVICE_1_MANUFACTURER=Not Specified\n"
    "E:MEMORY_DEVICE_1_SERIAL_NUMBER=Not Specified\n"
    "E:MEMORY_DEVICE_1_ASSET_TAG=Asset\n"
    "E:MEMORY_DEVICE_1_PART_NUMBER=Not Specified\n"
    "E:MEMORY_DEVICE_1_RANK=1\n"
    "E:MEMORY_DEVICE_1_MEMORY_TECHNOLOGY=<OUT OF SPEC>\n"
    "E:MEMORY_DEVICE_1_FIRMWARE_VERSION=Not Specified\n"
    "E:MEMORY_ARRAY_NUM_DEVICES=4\n"
    "E:MEMORY_DEVICE_2_SIZE=8589934592\n"
    "E:MEMORY_DEVICE_2_FORM_FACTOR=SODIMM\n"
    "E:MEMORY_DEVICE_2_LOCATOR=DIMM 0\n"
    "E:MEMORY_DEVICE_2_BANK_LOCATOR=P0 CHANNEL B\n"
    "E:MEMORY_DEVICE_2_TYPE=DDR4\n"
    "E:MEMORY_DEVICE_2_SPEED_MTS=3200\n"
    "E:MEMORY_DEVICE_2_MANUFACTURER=SK Hynix\n"
    "E:MEMORY_DEVICE_2_PART_NUMBER=HMA81GS6DJR8N-XN\n"
    "E:MEMORY_DEVICE_2_CONFIGURED_SPEED_MTS=3200\n"
    "G:seat\n";

static void TestUdevMemory() {
    std::printf("-- The memory installed, from the device manager's database --\n");
    MemoryInfo memory;
    memory.totalBytes = 50ull << 30;
    CHECK(HardwareInfoBackend::ReadUdevMemory(kUdevEntry, memory), "the entry is read");
    CHECK(memory.slotsTotal == 3 && memory.slotsUsed == 2 && memory.modules.size() == 2,
          "a slot without a module is counted, not listed");
    const MemoryModuleInfo& first = memory.modules.front();
    CHECK(first.sizeBytes == 48ull << 30 && first.type == "DDR5" && first.formFactor == "DIMM" &&
              first.locator == "DIMM_A1" && first.bankLocator == "BANK 0" && first.manufacturer == "Micron" &&
              first.partNumber == "CT48G56" && first.serialNumber == "AB",
          "a module's figures and names");
    CHECK(first.ratedSpeedMTs == 5600 && first.speedMTs == 4800 && first.dataWidthBits == 64, "its speeds and width");
    CHECK(first.voltageVolts == 0.0, "its voltage is not taken: it is rounded to whole volts there");
    HardwareInfoBackend::SettleInstalledMemory(memory);
    CHECK(memory.installedBytes == 56ull << 30, "the memory installed is the modules together");

    MemoryInfo odd;
    CHECK(HardwareInfoBackend::ReadUdevMemory("E:MEMORY_DEVICE_10_SIZE=1024\nE:MEMORY_DEVICE_2_SIZE=2048\n"
                                              "E:MEMORY_DEVICE_2_MANUFACTURER=Not Specified\n"
                                              "E:MEMORY_DEVICE_2_PART_NUMBER=A=B\nE:MEMORY_DEVICE_2_SPEED_MTS=65535\n", odd) &&
              odd.modules.size() == 2 && odd.modules[0].sizeBytes == 2048 && odd.modules[0].manufacturer.empty() &&
              odd.modules[0].partNumber == "A=B" && odd.modules[0].speedMTs == 0,
          "slots in the order of their numbers, fields the firmware left empty as empty");

    MemoryInfo untouched;
    untouched.slotsTotal = 7;
    for (const char* text : {"", "E:ID_VENDOR=x\n", "E:MEMORY_DEVICE_\nE:MEMORY_DEVICE_=1\nE:MEMORY_DEVICE_1\n",
                             "E:MEMORY_DEVICE_0_PRESENT=0\n", "E:MEMORY_DEVICE_99999999999_SIZE=1\n"})
        if (HardwareInfoBackend::ReadUdevMemory(text, untouched)) untouched.slotsTotal = 0;
    CHECK(untouched.slotsTotal == 7 && untouched.modules.empty(), "an entry without a module changes nothing");
}
#endif

static void TestComputerModelName() {
    std::printf("The computer's model\n");
    const auto nameOf = [](const std::string& maker, const std::string& product, const std::string& family) {
        SystemInfo system;
        system.manufacturer = maker;
        system.productName = product;
        system.productFamily = family;
        return UltraCanvasHardwareInfo::GetComputerModelName(system);
    };
    CHECK(nameOf("Dell Inc.", "XPS 13 9310", "XPS") == "XPS 13 9310", "is the product's name");
    CHECK(nameOf("LENOVO", "20XW004AGE", "ThinkPad X1 Carbon Gen 9") == "ThinkPad X1 Carbon Gen 9",
          "the family's where the product is a type number");
    CHECK(nameOf("LENOVO", "20XW004AGE", " ") == "20XW004AGE", "and the number where no family is given");
    CHECK(nameOf("ASUS", "System Product Name", "To be filled by O.E.M.").empty(),
          "a board's placeholder is no name");
    CHECK(nameOf("Apple Inc.", "Mac14,2", "").empty(), "nor is Apple's identifier");
    CHECK(nameOf("", "", "").empty(), "nor nothing");
}

static void TestComputerForm() {
    std::printf("The computer's form\n");
    const auto formOf = [](const std::string& chassis) {
        SystemInfo system;
        system.chassisType = chassis;
        return UltraCanvasHardwareInfo::GetComputerForm(system);
    };
    bool laptops = true, desktops = true, unknown = true;
    for (const char* type : {"Laptop", "Notebook", "Sub Notebook", "Sub notebook", "Portable", "Convertible", "Detachable"})
        laptops = laptops && formOf(type) == ComputerForm::Laptop;
    CHECK(laptops, "a notebook by any of its names is a laptop");
    CHECK(formOf("Tablet") == ComputerForm::Tablet && formOf("Hand Held") == ComputerForm::Tablet, "a tablet is one");
    CHECK(formOf("All In One") == ComputerForm::AllInOne && formOf("All in one") == ComputerForm::AllInOne,
          "an all-in-one in either platform's spelling");
    for (const char* type : {"Desktop", "Low profile desktop", "Mini Tower", "Tower", "Mini PC", "Space-saving"})
        desktops = desktops && formOf(type) == ComputerForm::Desktop;
    CHECK(desktops, "a tower and a mini PC are desktops");
    for (const char* type : {"", "Other", "Unknown", "Virtual machine", "Main Server Chassis"})
        unknown = unknown && formOf(type) == ComputerForm::Unknown;
    CHECK(unknown, "a virtual machine, a server and a silent firmware are none of them");
}

int main() {
    std::printf("=== UltraCanvasHardwareInfo tests ===\n");
    // English's formats, whatever this machine's regional settings are.
    UltraLocalisation::SetFormatSource(UltraLocalisation::FormatSource::Language);
    TestFormatters();
    TestMasking();
    TestQueryFlags();
    TestCacheHelpers();
    TestMicroarchitectureLevel();
    TestReportShape();
    TestComputerModelName();
    TestComputerForm();
    TestLiveCapture();
    TestMaskingAppliesToCapture();
    TestCPUUtilization();
    TestMemoryUsage();
    TestSmbiosTable();
    TestInstalledMemory();
    TestReportLanguage();
#if defined(__linux__) && !defined(__ANDROID__)
    TestUdevMemory();
#endif
    TestProcessMemory();
    TestNetworkTotal();
    TestNetworkTraffic();
    std::printf("=== %s ===\n", g_failures == 0 ? "all tests passed" : "FAILURES");
    return g_failures == 0 ? 0 : 1;
}
