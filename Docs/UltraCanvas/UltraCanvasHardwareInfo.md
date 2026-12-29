# UltraCanvasHardwareInfo — the machine, described

`UltraCanvasHardwareInfo` answers "what is this computer made of, and how is it
doing?": CPU (with cache sizes and temperature), GPU, NPU, memory (down to the
individual module), storage (with connector, on-drive cache and temperature),
network interfaces including Wi-Fi association, USB controllers and everything
plugged into them, and Bluetooth adapters with their live connections.

Everything here is a **read**. Nothing is opened, configured, claimed or
operated.

Headers: `UltraCanvasHardwareInfo.h` (the data and the API),
`UltraCanvasHardwareInfoPanel.h` (a ready-made view).

## Why this is not part of IODeviceManager

The two modules sound adjacent and are not. **IODeviceManager** operates
peripherals: it enumerates scanners, cameras and printers, connects to one,
configures it, transfers data and disconnects — handles, ownership, protocol
drivers (SANE, TWAIN, WIA, ONVIF, V4L2, CUPS), hot-plug callbacks, a device
lifecycle. **UltraCanvasHardwareInfo** describes the host: an inventory plus the
sensors that report on it, with no handle to hold and nothing to release.

They differ in every dimension that matters for a module boundary:

| | IODeviceManager | UltraCanvasHardwareInfo |
|---|---|---|
| Verb | connect, configure, scan, capture, print | read |
| State | live device handles, sessions, callbacks | none — a value snapshot |
| Failure | a device error the caller must handle | a missing value with a reason |
| Dependencies | vendor SDKs and protocol stacks | the OS's own interfaces only |
| Caller | a scanning or capture workflow | a settings screen, an about box, a support bundle |

Folding the inventory into the device manager would put a permanently-loaded
read-only service behind a singleton that owns driver stacks, and would make
"show me the CPU temperature" depend on SANE being installed. They do meet in
one place — a USB device appears in both — and there the split is still clean:
this module reports *that a device is attached and what it is*; IODeviceManager
is what you use to *talk to it*.

## Quick start

```cpp
#include "UltraCanvasHardwareInfo.h"
using namespace UltraCanvas;

HardwareSnapshot machine = UltraCanvasHardwareInfo::Capture();

std::printf("%s, %d cores / %d threads\n",
            machine.cpu.model.c_str(), machine.cpu.physicalCores, machine.cpu.logicalCores);
std::printf("L3 cache: %s\n",
            UltraCanvasHardwareInfo::FormatBytes(machine.cpu.TotalCacheSize(3)).c_str());
if (machine.cpu.temperatureC)
    std::printf("CPU is at %s\n",
                UltraCanvasHardwareInfo::FormatTemperature(*machine.cpu.temperatureC).c_str());

for (const auto& drive : machine.storage) {
    std::string line = drive.model + "  " +
                       UltraCanvasHardwareInfo::FormatBytes(drive.capacityBytes) + "  " +
                       drive.connector;
    if (drive.temperatureC)
        line += "  " + UltraCanvasHardwareInfo::FormatTemperature(*drive.temperatureC);
    std::printf("%s\n", line.c_str());
}
```

Or ask for one category:

```cpp
CPUInfo cpu = UltraCanvasHardwareInfo::GetCPU();
std::vector<GPUInfo> adapters = UltraCanvasHardwareInfo::ListGPUs();
std::vector<USBDeviceInfo> plugged = UltraCanvasHardwareInfo::ListUSBDevices();
```

## Capturing

```cpp
static HardwareSnapshot Capture(HardwareQuery what = HardwareQuery::All,
                                bool forceRefresh = false);
static void RefreshSensors(HardwareSnapshot& snapshot);
```

`HardwareQuery` is a bit set — `System`, `CPU`, `GPU`, `NPU`, `Memory`,
`Storage`, `Network`, `USB`, `Bluetooth`, plus `Sensors` — because probing costs
differ by orders of magnitude: reading the CPU topology is microseconds, walking
the USB tree is milliseconds.

```cpp
auto quick = UltraCanvasHardwareInfo::Capture(HardwareQuery::CPU |
                                              HardwareQuery::Memory |
                                              HardwareQuery::Sensors);
```

`snapshot.Has(HardwareQuery::USB)` tells you whether a category was actually
filled, so an empty vector never has to be read as "no such hardware".

**`RefreshSensors` is the call a monitor loop makes.** It re-reads temperatures,
clocks, utilisation, the memory in use and link state into an existing snapshot
without walking the device trees again, and it never adds or removes a device —
indices into `storage`, `network` and `usbDevices` stay valid across it.

**How busy the processors are** is `cpu.utilizationPercent`: the share of time
all the cores were busy between a snapshot's previous reading and this one,
0 to 100. The snapshot keeps the platform's CPU time counters
(`cpuBusyTime`, `cpuTotalTime` - `/proc/stat` on Linux, `GetSystemTimes` on
Windows, `host_statistics` on macOS); a `Capture` reads them, and each
`RefreshSensors` works the figure out since the reading before and keeps the
new counters. So a capture alone has no figure - one reading has nothing to
compare with - and the first `RefreshSensors` after it does. Each snapshot
keeps its own counters, so two monitors refreshing at their own pace do not
disturb each other. Where the platform has no counters (Android, the web)
`utilizationPercent` stays empty. `loadPercent` is something else: the
1-minute load average per core on Linux and macOS, which lags and can pass
100 when processes wait for a core.

```cpp
HardwareSnapshot cpu = UltraCanvasHardwareInfo::Capture(HardwareQuery::CPU | HardwareQuery::Sensors, true);
// ... a few seconds later, on a timer:
UltraCanvasHardwareInfo::RefreshSensors(cpu);
if (cpu.cpu.utilizationPercent)
    std::printf("CPU busy: %.0f %%\n", *cpu.cpu.utilizationPercent);
```

`UltraCanvasHardwareInfo::CPUUtilization(previousBusy, previousTotal, busy,
total)` is the arithmetic on its own: nothing when there is no earlier
reading, no time passed or the counters went back.

**What went over the network** is `TotalNetworkTraffic` over
`ListNetworkTraffic`: two running totals, each byte in them once.

```cpp
const NetworkTraffic traffic =
    UltraCanvasHardwareInfo::TotalNetworkTraffic(UltraCanvasHardwareInfo::ListNetworkTraffic());
```

Adding up every adapter's `bytesReceived` does not give that: what comes
through a VPN has come through the network card under it as well. So only the
adapters that are hardware are summed - `NetworkAdapterTraffic::hardware`:

| | An adapter is hardware when |
|---|---|
| Linux | a device is behind it (`/sys/class/net/<name>/device`) |
| Windows | Windows says so (`HardwareInterface` of `MIB_IF_ROW2`); the list has every interface, also a card a Hyper-V switch has taken over, which `ListNetworkInterfaces` leaves out |
| macOS | its name is `en` and a number |

Where no hardware adapter has carried anything - in a container, or on a
modem's dial-up connection - the total is that of the busiest other adapter.
For a speed, keep a reading and divide the difference to the next by the time
between them.

**How much memory there is** is two figures. `memory.installedBytes` is what is
in the machine: the modules together. `memory.totalBytes` is the part of it the
system can use, and what `usedBytes`, `availableBytes` and `usage` are counted
against. A processor's built-in graphics and the firmware take the rest before
the system starts, which can be gigabytes: a laptop sold with 12 GB may have
9.85 GB to use. The report shows both, and the difference as *Reserved for
hardware*. `installedBytes` is 0 where it is not known - a virtual machine may
have no table of its modules - and then the report says *Usable* alone rather
than calling that figure installed.

**On Linux** the firmware's own records (`/sys/firmware/dmi/entries`) are for
root only. The device manager reads them as root when the system starts and
keeps the memory in its database, in `/run/udev/data/+dmi:id`, which everybody
can read; where the records themselves cannot be read, the installed memory,
the slots and the modules come from there. That needs systemd 248 (2021) or
later. The voltage of a module is only in the records: the database rounds it
to whole volts.

**What the memory is used for** is `memory.usage`, four parts that add up to
`memory.totalBytes`:

| | Linux (`/proc/meminfo`) | Windows (`GetPerformanceInfo`) | macOS (`host_statistics64`) |
|---|---|---|---|
| `applicationBytes` - held by processes | anonymous and shared memory, huge pages in use | what is in use and not the kernel's | app memory and what the compressor holds |
| `systemBytes` - held by the kernel, drivers, firmware | what the others leave | the paged and non-paged pools | wired memory and what the others leave |
| `cacheBytes` - files, given back when needed | buffers, page cache (less shared memory), reclaimable slab | the system cache, at most what is available | file-backed and purgeable pages |
| `freeBytes` - not used for anything | `MemFree` | available, less the cache | free pages, less those read ahead |

`usage` is empty where there is no native backend. `applicationBytes +
systemBytes` is what a person takes for the memory in use; `usedBytes` is
what is not *available*, which Linux and macOS estimate in their own way, so
the two differ a little. `RefreshSensors` reads them again, the swap too.

```cpp
HardwareSnapshot machine = UltraCanvasHardwareInfo::Capture(HardwareQuery::Memory, true);
if (machine.memory.usage) {
    const MemoryUsage& usage = *machine.memory.usage;
    std::printf("Applications %s, system %s, cache %s\n",
                UltraCanvasHardwareInfo::FormatBytes(usage.applicationBytes).c_str(),
                UltraCanvasHardwareInfo::FormatBytes(usage.systemBytes).c_str(),
                UltraCanvasHardwareInfo::FormatBytes(usage.cacheBytes).c_str());
}
```

`UltraCanvasHardwareInfo::DivideMemory(total, applications, cache, free)` is
the arithmetic on its own: the system gets what is left, and counters that add
up to more than there is are cut to the total.

**Which program holds how much** is `ListProcessMemory`, every process with the
memory only it holds, and `GroupProcessMemory`, the same by application, the
largest first - a browser runs a process per page, and a person wants to know
about the browser.

```cpp
for (const ApplicationMemory& application :
     UltraCanvasHardwareInfo::GroupProcessMemory(UltraCanvasHardwareInfo::ListProcessMemory())) {
    std::printf("%-30s %3d processes  %s\n", application.name.c_str(),
                static_cast<int>(application.processIds.size()),
                UltraCanvasHardwareInfo::FormatBytes(application.memoryBytes).c_str());
}
```

| | Linux | Windows | macOS |
|---|---|---|---|
| `memoryBytes` | anonymous memory (`RssAnon`) | private working set, as the task manager's "Memory" | physical footprint, as Activity Monitor's "Memory" |
| of whose processes | everybody's | everybody's, the services too | the person's own; the others are listed without it |
| `program` | the person's own, and what was started by its full path | what Windows lets the person ask about | nearly all |
| `description` | - | the program's version resource ("Microsoft Word") | - |

Memory that programs share - their code, files they both read - is in none of
these figures, so they add up to less than what is in use. Processes belong to
one application when they run the same program (on macOS, a program of the same
outermost `.app` bundle); one whose program the system does not tell goes with
the only program of its name. The kernel's own threads are not listed. The list
is not part of a snapshot: each call reads it anew, opening every process, so
call it on a worker thread. It is empty where there is no native backend.

Snapshots are cached for `HardwareInfoOptions::cacheLifetimeMs` (2 s by
default), so several widgets asking at once cost one probe. `forceRefresh`
bypasses that.

## Options

```cpp
HardwareInfoOptions options;
options.maskIdentifiers = true;   // default
options.includeSensors  = true;   // default
options.includeUsbHubs  = false;  // default
options.cacheLifetimeMs = 2000;   // default; 0 disables caching
UltraCanvasHardwareInfo::SetOptions(options);
```

**Identifiers are masked by default.** Serial numbers, MAC addresses and BSSIDs
identify the machine and its owner's network, and a hardware panel is exactly
the kind of screen that gets photographed or pasted into a bug report. Masking
keeps the last four characters of a serial (`**********3456`) and the last two
octets of an address (`**:**:**:**:34:56`) — enough to tell two drives apart,
not enough to identify the machine. `UltraCanvasHardwareInfo::MaskIdentifier`
applies the same rule to a string of your own. Turning masking off is a
deliberate call, and it clears the snapshot cache so nothing masked is reused.

## What a snapshot holds

| Struct | Notable fields |
|---|---|
| `HardwareWarning` | `note` (what is missing, shown translated), `detail` (why, in technical English) |
| `SystemInfo` | host name, OS and kernel, vendor/model/family, mainboard, firmware, chassis, uptime. `GetComputerModelName(system)` is the model as its owner knows it: `XPS 13 9310`, `ThinkPad X1 Carbon Gen 9` (the family, where Lenovo's product name is the type number `20XW004AGE`); empty for a board's placeholder (`To Be Filled By O.E.M.`) and for Apple's identifiers (`Mac14,2`). `GetComputerForm(system)` is its build, whatever the platform calls the chassis: `ComputerForm::Laptop` (convertibles and detachables too), `Tablet`, `AllInOne`, `Desktop`, or `Unknown` for a virtual machine, a server and a firmware that does not say (newer Macs among them) |
| `CPUInfo` | vendor, model, architecture, packages/cores/threads, base/max/current clock, `caches`, `coreGroups` (hybrid P/E tiers), `instructionSets`, `x86MicroarchitectureLevel`, `emulation`, `temperatureC`, `loadPercent`, `utilizationPercent` (with the counters `cpuBusyTime`, `cpuTotalTime`) |
| `CPUCacheInfo` | level, type, size, line size, associativity, `instanceCount`, `sharedByLogicalCores`, `Describe()` |
| `GPUInfo` | vendor, model, driver, PCI ids, `kind` (integrated/discrete/virtual/software), VRAM, compute units, clock, temperature, utilisation |
| `NPUInfo` | vendor, model, driver, `runtime` (OpenVINO / DirectML / Core ML / RKNN …), integrated flag |
| `MemoryInfo` | installed (`installedBytes`), usable (`totalBytes`), available, used, `usage`, swap, page size, slots, `modules` |
| `MemoryUsage` | what the memory is used for: `applicationBytes`, `systemBytes`, `cacheBytes`, `freeBytes` |
| `MemoryModuleInfo` | slot locator, type (DDR4/DDR5/LPDDR5), form factor, manufacturer, part and serial numbers, configured and rated MT/s, width and ECC, voltage |
| `StorageDeviceInfo` | device path, model, firmware, serial, `bus`, `media`, `connector`, capacity, on-drive `cacheBytes`, rotation, sector sizes, `temperatureC`, `volumes` |
| `NetworkInterfaceInfo` | name, description, MAC, driver, `type`, up/carrier, link speed, MTU, IPv4/IPv6, counters, `wifi` |
| `WiFiInfo` | SSID, BSSID, security, standard, band, channel, frequency, signal (% and dBm), TX/RX rate |
| `USBControllerInfo` / `USBDeviceInfo` | controller name, USB version, port count / VID:PID, names, class, speed, port path, bus power, hub flag, parent index |
| `BluetoothAdapterInfo` / `BluetoothDeviceInfo` | adapter name, address, power, discoverability / device name, address, class, paired, connected, RSSI, battery |

Optional readings use `std::optional`, so "0 °C" is never confused with "not
reported".

### Instruction sets: read from CPUID, and levelled

On x86 the feature list comes from **CPUID directly** — leaf 1, leaf 7 subleaf 0
and leaf 0x80000001 — on every platform, not from the OS's own feature query.
Win32's `IsProcessorFeaturePresent` has `PF_*` constants for only a handful of
extensions and none for **GFNI, VAES or VPCLMULQDQ**, and Linux's
`/proc/cpuinfo` flag list is easy to under-filter. Those three are exactly the
ones `-march=native` picks up without needing AVX-512, because they are
VEX-encoded — so a CPU can hold every feature a naive list prints and still
refuse the binary. The Ladybird port hit precisely that: an AVX2-capable
Ryzen 5 5500U faulting on `VGF2P8AFFINEQB` while the crash reporter read
`[SSE4.2 AVX AVX2]`.

`CPUInfo::x86MicroarchitectureLevel` is the actionable form: the highest x86-64
psABI level the CPU satisfies (1–4), shown as **Level: x86-64-v3** under
*Instruction sets*.
`-march=x86-64-v<N>` means exactly that feature set, so a build targeting it is
guaranteed to run here — something a packager can paste, rather than a vague
"lower the baseline". GFNI, VAES, VPCLMULQDQ and SHA are listed among the
instruction sets but deliberately **do not** raise the level: they belong to no
level, which is why no `-march=x86-64-vN` emits them and only `-march=native`
drags them in.

Off x86 the level is 0 and the names come from the platform's own list
(`/proc/cpuinfo` Features on ARM Linux, `hw.optional.*` on Apple Silicon, the
`PF_ARM_*` queries on Windows on ARM). The CPUID path is guarded on the
**architecture**, never on the compiler — MSYS2's CLANGARM64 toolchain defines
`__clang__`, so a "GCC or MSVC" split would ask an ARM64 target for `__cpuidex`
on a CPU that has no CPUID at all.

The bit assignments and the level rules are shared with
`OS/MSWindows/UltraCanvasWindowsDiagnostics.cpp`, which established them and
verified them flag-by-flag against `/proc/cpuinfo`. That file keeps its own copy
because it feeds the crash reporter and must not depend on this module; the two
must stay in step, and both are covered by tests over synthetic feature sets.

### Emulation: when half the struct describes something else

`CPUInfo::emulation` is set when the process is not running natively on the CPU
above — `"x64 → ARM64"` (Windows on ARM, via `IsWow64Process2`),
`"x86_64 → ARM64 (Rosetta)"` (via `sysctl.proc_translated`): what the program was
built for, and what it runs on. It is empty when native, and the panel shows it as
a **Translated program** row directly beneath the architecture, with what follows
from it as the tooltip.

It earns its place because the two halves of `CPUInfo` then describe different
things: `model`, the core counts and the caches come from the silicon, while
`instructionSets` is **what the emulator permits** — Windows on ARM implements a
subset of x86 and offers no AVX-512 at all; Rosetta implements no AVX. That gap
is not academic. The Ladybird port hit it in the field as `lagom-gfx.dll`
faulting with `0xC000001D` (`ILLEGAL_INSTRUCTION`) on a Windows 11 machine while
the same package ran on Windows 10 — a CPU difference, not an OS one. Anything
deciding at run time whether a code path is safe must branch on
`instructionSets`, never on `model`.

For the same reason the Windows backend reads features through
`IsProcessorFeaturePresent` rather than raw CPUID bits: it reports what the OS
*permits*, which is the set that actually decides whether an instruction faults.
The missing `PF_*` constants are defined to their ABI-fixed values rather than
`#ifdef`-ed out, so an older MinGW-w64 header under-reports nothing. Both of
these follow `OS/MSWindows/UltraCanvasWindowsDiagnostics.cpp`, which learned
them the hard way; see `Docs/UltraCanvas/UltraCanvasWindowsDiagnostics.md` and
`Docs/Ladybird/CHANGELOG.md`.

Linux has no equivalent first-class check — `qemu-user` reports the guest
architecture through `uname` — so `emulation` is left empty there rather than
guessed at.

### `warnings` is part of the answer

A capture always returns a snapshot. When a value cannot be read, a
`HardwareWarning` goes into `snapshot.warnings`. It has two parts, for two
readers:

| | For | Example |
|---|---|---|
| `note` (`HardwareNote`) | a person | `HardwareNote::DriveCaches`, shown as "Only an administrator can read the cache sizes of the drives." in the interface's language |
| `detail` | support, the JSON export; always English | "Drive cache size is unavailable: reading it needs ATA IDENTIFY on the block device, which requires root (try the disk group or run as root)." |

The panel shows each `note` once under **Notes**, however many reasons there
are for it. Prefer a warning to inventing a placeholder.

```cpp
HardwareSnapshot machine = UltraCanvasHardwareInfo::Capture();
for (const HardwareWarning& warning : machine.warnings)
    if (warning.note == HardwareNote::InstalledMemory)
        std::printf("%s\n", warning.detail.c_str());
```

## Platform coverage

Backends live in `OS/<Platform>/UltraCanvas*HardwareInfo.cpp` behind the
internal `UltraCanvasHardwareInfoBackend.h`. `GetBackendName()` returns
`"sysfs"`, `"win32"`, `"iokit"` or `"null"`.

| | Linux (`sysfs`) | Windows (`win32`) | macOS (`iokit`) |
|---|---|---|---|
| System, board, firmware | DMI under `/sys/class/dmi/id` | registry + SMBIOS | sysctl + device tree |
| CPU topology, caches | `/proc/cpuinfo`, `cpu*/cache` | `GetLogicalProcessorInformationEx` | `hw.*` sysctls |
| CPU clocks | `cpufreq` | `CallNtPowerInformation` | `hw.cpufrequency*` (Intel), perf levels (Apple Silicon) |
| CPU temperature | ✅ hwmon / thermal zones | ✖ needs WMI | ✖ private frameworks |
| Hybrid P/E cores | ✅ | ✅ (efficiency class) | ✅ (performance levels) |
| Instruction sets, psABI level | ✅ CPUID (x86), `/proc/cpuinfo` (ARM) | ✅ CPUID (x86), `PF_ARM_*` (ARM) | ✅ CPUID (Intel), `hw.optional.*` (Apple Silicon) |
| Emulation / translation | ✖ no reliable check | ✅ `IsWow64Process2` | ✅ `sysctl.proc_translated` |
| Memory totals, what it is used for | ✅ | ✅ | ✅ |
| Memory installed | ✅ the device manager's database, or DMI as root | ✅ `GetPhysicallyInstalledSystemMemory` | ✅ `hw.memsize` |
| Memory by process | ✅ `/proc/<pid>/status` | ✅ `NtQuerySystemInformation` | own processes (`proc_pid_rusage`) |
| Memory modules | ✅ the device manager's database, or DMI as root | ✅ `GetSystemFirmwareTable` | ✖ |
| GPU | ✅ DRM + PCI | ✅ display class registry | ✅ IOKit |
| GPU temperature / load | ✅ amdgpu, hwmon | ✖ vendor libraries | ✖ |
| NPU | ✅ `/sys/class/accel`, PCI class 12h | ✅ compute-accelerator class | ✅ Neural Engine service |
| Storage inventory | ✅ | ✅ storage IOCTLs | ✅ IOMedia |
| Storage connector | ✅ PCIe gen/width, SATA speed, USB speed | bus type | interconnect + location |
| Storage temperature | ✅ nvme / drivetemp hwmon | ✅ temperature IOCTL (Win10 1709+) | ✖ |
| Drive cache size | root only (ATA IDENTIFY) | ✖ | ✖ |
| Network | ✅ | ✅ IP Helper | ✅ getifaddrs |
| Wi-Fi association | ✅ wireless extensions | ✅ WLAN API (incl. security, PHY) | ✖ needs CoreWLAN |
| USB tree | ✅ full, with speed and power | ✅ names, class, location | ✅ names, speed, class |
| Bluetooth adapters | ✅ | ✅ | ✅ |
| Bluetooth devices | live connections only | ✅ paired and connected | ✖ needs IOBluetooth |

Everything marked ✖ produces a warning whose `detail` names the interface that
would be needed, not a zero. Platforms without a native backend (WASM, Android, the
BSDs) link a fallback that reports what the C++ runtime knows and says so.

No new third-party dependency is introduced on any platform: the Linux backend
reads procfs and sysfs, Windows uses documented Win32 (registry, SMBIOS,
storage IOCTLs, IP Helper, WLAN, SetupAPI, Bluetooth — no COM or WMI), and
macOS uses sysctl and the IOKit C API.

## Displaying it: `UltraCanvasHardwareInfoPanel`

A system-information view, ready to drop into a settings screen, an about box
or an OS control panel. It is an `UltraCanvasColumnsTreeView` that fills itself
from a snapshot — nothing in it is hand-painted.

```cpp
#include "UltraCanvasHardwareInfoPanel.h"

auto panel = CreateHardwareInfoPanel("SystemInfo", 0, 0, 640, 480);
window->AddChild(panel);

// Live temperatures and clocks, without disturbing the user's place in the tree.
auto* app = UltraCanvasApplication::GetInstance();
TimerId sensorTimer = app->StartTimer(2000, /*periodic*/ true,
                                      [panel](TimerId) { panel->RefreshSensors(); });
```

| Call | Does |
|---|---|
| `Refresh(force)` | re-probes and rebuilds, keeping open sections open |
| `RefreshSensors()` | re-reads live values into the existing rows — expansion, selection and scroll position all survive |
| `SetQuery(what)` | narrows what is shown (a storage-only panel, say) |
| `SetSnapshot(snapshot)` | shows a snapshot captured elsewhere — another thread, or a saved support bundle |
| `SetSectionsExpanded(bool)` | whether top-level categories start open |
| `ToText()` / `ToJSON()` | export what is on screen |
| `onSnapshotChanged` | fires after every capture |

Categories are section rows; each device (drive, adapter, USB device, memory
module) is a foldable row of its own; long values carry the full form on the
tooltip.

## Exporting

```cpp
std::string report = UltraCanvasHardwareInfo::ToText(machine);   // for a text box or a log
std::string json   = UltraCanvasHardwareInfo::ToJSON(machine);   // for a support bundle
```

`ToText` and the panel are both renderings of
`BuildReport(snapshot)` → `std::vector<HardwarePropertyGroup>`, so a third
rendering of your own starts from the same rows and cannot drift from them.
`ToJSON` serialises the snapshot with real types (byte counts as numbers, not
formatted strings) through `UltraCanvasJSON`, so it round-trips.

**The report is in the interface's language**, and so are the panel and
`ToText`: the names of the rows, the titles, the numbers ("9,85 GB" in German)
and the words a system answers with - a "Low Profile Desktop" and a "Pizza Box"
are both *Desktop*, translated; a product's name and a protocol are shown as
they are. **The JSON is English whatever the language**, with the words as the
system gave them: it is for programs and for support.

A row is therefore found by its `id`, never by its `name`. The ids are the same
in every language and unique within their group:

```cpp
HardwareSnapshot machine = UltraCanvasHardwareInfo::Capture(HardwareQuery::Memory);
for (const HardwarePropertyGroup& group : UltraCanvasHardwareInfo::BuildReport(machine))
    for (const HardwareProperty& property : group.properties)
        if (group.id == "memory" && property.id == "installed")
            std::printf("%s: %s\n", property.name.c_str(), property.value.c_str());
```

## Formatting helpers

`FormatBytes`, `FormatFrequencyMHz`, `FormatTemperature`, `FormatBitrateMbps`
and `FormatDuration` are the ones the report itself uses — use them so a value
you format by hand reads the same as the rest of the panel. They write numbers
and units as the interface's language does: "12.0 GB" in English, "12,0 GB" in
German; `FormatDuration` gives "04:15", and "3 days, 04:15" from a day on.

## Threading

Capture is safe to call from any thread; the options and the snapshot cache are
mutex-guarded. A capture takes single-digit milliseconds for CPU and memory and
tens of milliseconds for a full sweep with a large USB tree, so a UI that
refreshes on a timer should either narrow the query or capture on a worker
thread and hand the result to the panel with `SetSnapshot`.

## Testing

`Tests/HardwareInfoTest.cpp` (`ctest -R HardwareInfoTests`) covers the
formatters, masking, the query selector, report shape, and the invariants a live
capture must hold on the machine it runs on — cores ≥ 1, physical ≤ logical,
available memory ≤ usable ≤ installed, the parts of the memory adding up to what is
usable, the firmware's table with records that have no strings, the device
manager's database entry (Linux), processes grouped by application, the report in
another language with the same ids and no text left out, the JSON the same in both, the test finding itself among the processes, a narrowed query touching nothing else, a sensor
refresh preserving the device lists, and the JSON export parsing back.
