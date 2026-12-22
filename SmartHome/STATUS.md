# Smart Home module — integration status

Source dropped in 2025-12-08, written against the design in
*Smart Home Protocol Research / Ultra OS Integration Guide* (same date).
This file records what compiles today and what is still to do. It is a
working document: delete it once the module builds.

**The module is in the build.** `BUILD_SMARTHOME` is ON by default and builds
two targets: `SmartHome` (engine and facade) and `SmartHomeUI` (the widgets
that have implementations). Every protocol backend is behind its own option.
All five are ON (2026-12-14): none needs a third party. Matter's controller
stack and crypto (`protocols/Matter/stack/`) and Thread's border-router
discovery over mDNS (`protocols/Shared/`) are written in-tree, as Zigbee's
ASH/EZSP and the Z-Wave Serial API are.
`ULTRACANVAS_BUILD_SMARTHOME_TESTS=ON` adds the two test executables to ctest.

## Layout

Follows §4.1 of the research document, with the directory renamed from
`UltraCanvasSmartHome/` to `SmartHome/` to match the sibling modules
(`UltraAI/`, `UltraCloud/`, `UltraNet/`, `VirtualFS/`), none of which carry
the `UltraCanvas` prefix.

| Path | Contents |
|---|---|
| `include/` | Public API, the two core interfaces, protocol base class |
| `core/` | `SmartHomeManager` singleton (registry, command queue, threads) |
| `protocols/<Name>/` | Matter, Thread, Zigbee, ZWave, KNX backends |
| `ui/` | Panel, per-device controls, advanced widgets |

`devices/` from §4.1 is not present; device abstractions currently live in
`include/ISmartHomeDevice.h`.

## Compile status

Header syntax checked with the repository's own include paths, `-std=gnu++20`.
The `core/` sources and the facade test are fully compiled, linked and run.
The protocol backends remain a header-only check: their `.cpp` files include
vendor SDKs that are absent (see §2).

| Component | Errors | State |
|---|---|---|
| `include/UltraCanvasSmartHome.h` | 0 | clean |
| `include/ISmartHomeDevice.h` | 0 | clean |
| `include/ISmartHomeProtocol.h` | 0 | clean |
| `include/SmartHomeProtocolBase.h` | 0 | clean (was 6) |
| `core/UltraCanvasSmartHomeManager.h` | 0 | clean |
| `protocols/Matter` | 0 | clean (was 32) |
| `protocols/Thread` | 0 | clean (was 30) |
| `protocols/Zigbee` | 0 | clean (was 23) |
| `protocols/ZWave` | 0 | clean (was 5) |
| `protocols/KNX` | 0 | clean (was 6) |
| `core/*.cpp` | 0 | **compiles and links** |
| `tests/FacadeTest.cpp` | 0 | **compiles, links and passes** |
| `ui/*.h` | 0 | clean (was 116) — ported |
| `ui/UltraCanvasSmartHomeDeviceCard.cpp` | 0 | **builds and passes** |
| `ui/UltraCanvasSmartHomePanel.cpp` | 0 | **builds and passes** |
| `ui/UltraCanvasSmartHomeDeviceControl.cpp` | 0 | **builds and passes** |
| `ui/UltraCanvasSmartHomeDialogs.cpp` | 0 | **builds and passes** |
| `ui/UltraCanvasSmartHomeEditors.cpp` | 0 | **builds and passes** |
| `ui/UltraCanvasSmartHomeAdvanced.cpp` | 0 | **builds and passes** |

### How the backends were fixed

One pattern accounted for nearly all 96 backend errors: **the interfaces in
`ISmartHomeProtocol.h` were an early sketch, and the backends had moved on.**
Where all five backends agreed with each other — and with the two programs in
`examples/` — the interface was treated as the stale side and brought up to
the code that actually works.

- `FormNetwork()` took no arguments; every backend and both examples pass a
  network name. Now `FormNetwork(const std::string& = "")`.
- The info-level device API (`GetPairedDevices`, `PairDevice`, `UnpairDevice`,
  `GetDeviceState`) existed in all five backends and in no interface.
- Groups, binding and OTA had capability queries (`SupportsGroups()` and
  friends) but no methods behind them. Added with default implementations, so
  Z-Wave and KNX — which do not implement them — stay concrete.
- `IZigbeeProtocol` and `IThreadProtocol` were stringly typed
  (`std::string GetPanId()`); the backends and the examples use the protocols'
  real widths (`uint16_t` PAN ID, `uint64_t` extended PAN ID), Thread datasets
  as TLV byte vectors, and a commissioner/joiner API the sketch lacked.
- `GetSecurityLevel()` returned a bare `int` — `return 5`, against a four-value
  `SmartHomeSecurityLevel` enum. Now returns the enum: `Encrypted` for
  Zigbee and Thread, `Certified` for Matter, which has attestation.
- Protocol-internal types stay out of the core header: the ZCL calls
  (`ReadAttribute` with `ZigbeeAttributeValue`) and Matter's fabric objects are
  backend-only and no longer claim to override anything.
- Matter used `OnAttributeChange` as a callback type that was never defined,
  and declared `OnCommissioningComplete` twice. `KNXProtocol.h` used
  `std::condition_variable` without including `<condition_variable>`.

### The two-layer split, settled

`SmartHomeAPI` (public, `include/`) and `SmartHomeManager` (engine, `core/`)
are two layers, not duplicates, and both stay:

| | `SmartHomeAPI` | `SmartHomeManager` |
|---|---|---|
| Audience | application developer, and the widgets | protocol-backend author |
| Vocabulary | `SmartHomeDeviceInfo`, `SmartHomeLightState` — values | `shared_ptr<ISmartHomeProtocol>` — live objects |
| Owns | nothing; it delegates | registries, command queue, three worker threads |

Neither is touched by the end user, who sees only the widgets.

The facade used to be incomplete: it had no way to register a protocol backend,
so an application could `EnableProtocol(Zigbee)` but never supply a Zigbee
backend — `examples/DevicePairing.cpp` had the call commented out with the note
"In real code, this would be done through SmartHomeManager". It is complete now:

- `SmartHomeAPI::RegisterProtocol` / `UnregisterProtocol` / `HasProtocolBackend`,
  taking the backend as a `shared_ptr` to a forward-declared type, so
  applications that only drive devices never see `ISmartHomeProtocol`.
- `RegisterProtocolFactory` / `UnregisterProtocolFactory` /
  `CreateSmartHomeProtocol` — declared in the original source but **never
  defined**, so any caller would have failed to link. Defined in
  `core/SmartHomeProtocolRegistry.cpp`.
- `RegisterBuiltinProtocols()` registers whichever backends CMake compiled in
  (`ULTRACANVAS_SMARTHOME_<NAME>`); `SmartHomeAPI::Initialize()` calls it, and
  `EnableProtocol()` builds a backend on demand from its factory.

**The rule worth keeping: if application code has to include `core/`, the
facade has a hole.**

`tests/FacadeTest.cpp` holds this line. It compiles and passes today.

### Bugs this uncovered

Two were found by actually building and running the module for the first time:

- `SmartHomeProtocolBase`'s destructor called `Shutdown()`, which is pure
  virtual on the interface — undefined behaviour during destruction, and an
  undefined reference at link time. Every backend already shuts itself down in
  its own destructor, so the base call was redundant as well as wrong. Removed.
- `SmartHomeManager::commandMutex` was the only one of five mutexes not
  declared `mutable`, while `GetPendingCommandCount() const` locks it. Would
  not compile. Fixed.
- `SmartHomeDeviceDialog` declared its own `IsVisible()` over a `bool visible`
  member. `UltraCanvasUIElement::IsVisible()` is **not** virtual, so that only
  hid it: the dialog would report itself closed while the framework's dispatch
  and focus handling, which call the base, carried on as though it were open.
  The member is gone; `Show()` and `Hide()` drive `SetVisible()`, so there is
  one answer. `tests/WidgetTest.cpp` asserts the two agree.

### The simulated home, and what it found (2026-10-20)

`protocols/Simulated/` is a backend with no radio: the demo home of the
SmartHome Center proposal (`Docs/Research/SmartHomeCenterDesignProposal.md`
§4.7). 30 devices in 8 rooms, each a real `ISmartLight` / `ISmartThermostat`
/ ... object, on a clock that moves them. It is always built, registered by
`RegisterBuiltinProtocols()` under its own `SmartHomeProtocolType::Simulated`,
and `tests/SimulatedTest.cpp` drives it through the facade (51 checks, under
`de_DE.UTF-8`, clean under ThreadSanitizer).

It was the first backend ever to run end to end through the manager, and it
found these, all fixed:

- **Deadlock on the first join.** `RegisterDevice` called
  `DispatchDeviceDiscover` with `deviceMutex` held; that function locks it
  again. `UpdateDeviceInfo` and `UpdateDeviceState` dispatched under it too,
  so any callback that read the API back would have deadlocked. Every
  dispatch now runs with no registry lock held.
- **Devices a backend has at start-up were never registered** - only joins
  were, and a backend resuming a saved network (Zigbee's `networkInit`, the
  demo home) has devices before anyone joins. `EnableProtocol` adopts
  `GetPairedDevices()` once its callbacks are wired.
- A join registered **no device object** (`nullptr`), pairing **never
  completed** (nothing called `DispatchPairingComplete`), and an update
  **never refreshed** the registry's copy of the info, so `GetDevices()`
  reported every device as it was when it joined.
- **Every state query returned an empty struct**: `GetLightState` and the
  rest were `return {}`. They read the device objects now; the facade gains
  `GetBlindPosition`, `GetBatteryLevel`, `GetPowerUsage`, `GetEnergyUsage`,
  and `SmartHomeDeviceInfo` a `Room`.
- `SetThermostatTarget` wrote `std::to_string(float)`, which is
  "23,500000" under a comma-decimal locale.
- `DisableProtocol` left the protocol's devices in the registry.

### The store and the automation engine (2026-10-20)

**smarthome.db** (`core/SmartHomeStore.*`) is an UltraDatabase (SQLite)
store, opened with `SmartHomeAPI::OpenStore(path)`: settings (the home's
location), the names and rooms a person gives devices (`RenameDevice`,
`SetDeviceRoom`, laid over the backend's on every refresh), scenes and
automations with their actions, the event log and sensor history. The schema
is a versioned migration list; every change to a scene or automation is
written through; the history drops rows older than 90 days and the log keeps
the last 20 000 events. `ExportStore` writes a consistent copy (`VACUUM
INTO`); `SaveConfiguration` / `LoadConfiguration` are that copy and an open.
Without SQLite the store compiles to one that refuses to open and says why.

`GetSensorHistory` answers from it: a sensor's value, a thermostat's room
temperature and a metered plug's power are recorded when they move past a
deadband (a tenth of a degree, a percent of humidity, a watt or 2 %) and at
least every 15 minutes.

**Automations run** (`core/SmartHomeAutomationEngine.*`). The engine reads
the forms `SmartHomeAutomationEditor` writes - the trigger JSON, the
condition strings - documented on `SmartHomeAutomation` in the public
header: device triggers (edge-triggered, with `forMinutes`), time triggers,
sunrise and sunset (NOAA approximation, `SetHomeLocation`), conditions on
time, weekday and device attributes, and the actions `notify`, `delay` and
`activateScene` besides device commands. The automation thread evaluates
once a second and at once when a device changes. An automation that runs
four times in ten seconds is switched off as a loop. Every run, notice and
scene activation goes to the event log (`GetEventLog`, `SetOnEvent`).

`tests/AutomationTest.cpp` covers both on the simulated home with a clock of
its own, and passed 40 runs in a row and under ThreadSanitizer.

Location triggers run since 2026-12-15 (presence, below). Still open: the
safety opt-in for automations that unlock, and the hub service that keeps
automations running with no window open.

### The home's rooms (2026-10-21)

Rooms belong to the module now (proposal §4.3): `SmartHomeRoom` (id, name,
icon, floor, sort order) and `GetRooms`, `GetRoom`, `CreateRoom`,
`UpdateRoom`, `DeleteRoom`, `AssignDeviceToRoom`, `GetDeviceRoom` and
`SetOnHomeChange` on the facade. A room name a backend reports becomes a
room the first time a device brings it; `SmartHomeDeviceInfo::Room` is the
name of the home's room the device is in and `RoomId` its id. The person's
choice is kept by id, so a renamed room keeps its devices and the backend's
old name does not bring the old room back; a deleted room leaves its
devices in no room. smarthome.db migration 2 adds the `room` table and the
id column, and turns a version-1 store's room names into rooms on its first
open. `tests/HomeModelTest.cpp` covers it with and without the store.

`WaitForCommands(timeoutMs)` waits until every queued command has been sent
- for a command-line tool that exits right after one (SmartHome Center's
`--set` and `--scene`), and for tests.

`SmartHomePanel` drew every card at its own origin, so the grid showed one
card on top of the others; it now draws each where it is laid out, and its
room view groups by the home's rooms when the panel was given none of its
own. The demo application's Smart Home entry opens the panel on the
simulated home.

### Several listeners per notification (2026-10-21)

Each `SetOn*` setter held one callback, so a `SmartHomePanel` and the
application hosting it took the slot from each other. `SmartHomeListener`
holds any of the twelve callbacks; `AddListener` adds one and returns the id
`RemoveListener` takes. A notification calls the `SetOn*` slot first, then
every listener with that member set, in the order they were added, with no
module lock held. Once `RemoveListener` returns, its listener is not running
and is not called again - except when it is called from inside a
notification on the same thread, which may be the listener's own call; it
stops all later calls. `SmartHomePanel` and SmartHome Center now listen
this way and leave the slots to whoever else hosts them.
`tests/ListenerTest.cpp` covers it, with removal raced against a
notifying thread.

### The backends grown up (2026-12-15)

What each backend does beyond pairing and switching, and the module APIs
that came with it:

- **KNX** - group addresses become device objects (lights with dimming and
  colour, blinds with slats, thermostats, sockets, fans, sensors), grouped
  by ETS function or by name in English or German. ETS exports import
  (group-address CSV and XML, `.knxproj` without a password) through
  `SmartHomeAPI::ImportProtocolSetup`; a gateway the search does not find is
  named with `SelectProtocolAdapter`. The tunnel was rebuilt to the
  specification (sequence numbers, resend, L_Data.con, keep-alive and
  reconnect). `tests/KNXGatewayTest.cpp` runs it against a simulated
  gateway.
- **Zigbee** - a ZCL attribute cache with reporting configured at
  interview, device objects for lights, switches, blinds, thermostats,
  locks and sensors, the node table saved per network; install codes
  (CRC-16/X-25, the MMO hash) and `CommissionWithCode` / `CommissionWithQR`;
  scenes stored on the devices; the neighbour and routing tables of the
  coordinator and every router (`RefreshTopology`, `GetTopology` with real
  parents, depths and link quality). `tests/ZigbeeNcpTest.cpp` runs it all
  against a fake EZSP stick.
- **Z-Wave** - thermostat fan mode and fan state
  (`SmartHomeAPI::SetThermostatFanMode`), the thermostat's own list of
  modes, `ReplaceFailedNode`, and every configuration parameter with its
  name, help text, range and default (Configuration v3/v4 properties).
- **Matter** - bindings: `BindDevices` writes the target's access list
  (never without this controller's administrator entry) and then the
  source's Binding list, and takes the first back when the second is
  refused; `GetDeviceControllers` lists the apps a device is shared with
  (its fabrics, read unfiltered) and `RemoveDeviceController` takes one
  away. The test simulator enforces its access list, so the handshake test
  shows the administrator entry being kept.
- **Presence** - `SetPersonPresence`, `SetPersonLocation` (a geofence around
  `SetHomeLocation`, `SetHomeRadius`), `GetPresence`, `IsAnyoneHome`;
  `location` triggers (arrive, leave, firstArrive, lastLeave, for one person
  or anyone) and the conditions "someone home", "nobody home", "<person> is
  home / away". The store keeps who is home, not where anyone is.
- **Bindings and shared devices on the facade** - `BindDevices`,
  `UnbindDevices`, `GetBindings`, `GetDeviceControllers`,
  `RemoveDeviceController`, routed to the device's backend.
- **Device settings and failed devices on the facade** -
  `GetDeviceParameters`, `RefreshDeviceParameters`, `SetDeviceParameter`,
  `IsReadingDeviceParameters` (Z-Wave configuration parameters, 8-, 16- and
  32-bit, unsigned ones above 2^31 too), `IsDeviceFailed` and
  `ReplaceFailedDevice`. The capability tags `binding`, `controllers` and
  `settings` say which device can do what. The simulated home does all of
  it, and SmartHome Center's device page shows it (Linked devices, Shared
  with, Device settings, and a banner to replace a device that stopped
  answering).

### Readings, the mesh and who is home (2026-12-15)

- **A reading not reported yet is not 0.** `ISmartHomeDevice::HasReading`
  (and `SmartHomeAPI::HasReading`, the thermostat state's
  `HasCurrentTemperature` / `HasTargetTemperature` / `HasHumidity`, the
  sensor reading's `HasValue`) says whether a device has reported a
  temperature, set point, humidity, position, tilt or value. Every backend
  answers it from what it holds: the Zigbee and Matter attribute caches, the
  Z-Wave command-class values, the KNX group objects. An automation
  condition on a reading not reported yet is false rather than a comparison
  with 0, and the history skips it. The simulated home's replaced device
  reports two seconds after joining, so the tests see both sides.
- **The mesh as the routers measured it.** `SmartHomeAPI::GetRadioLinks` /
  `RefreshRadioLinks`: who hears whom and how well (0-255), and who is whose
  parent or child, from the neighbour tables (Zigbee `Mgmt_Lqi`, and the
  simulated home's own). `SmartHomeNetworkTopology` draws them: this
  computer's adapter, each device under its parent, link quality as colour
  and figure; a radio with no tables keeps the guessed router links, drawn
  grey. Its words can be translated (`SetWords`).
- **Phones say who is home.** `SmartHomeAPI::StartPresenceHook` listens on
  the home network for a shortcut opening `/presence?person=…&state=home`
  and for OwnTracks posting to `/owntracks`; a token of at least 16
  characters on every request (query, Basic sign-in or Bearer), 16 KB and
  five seconds a connection, one connection at a time. Plain HTTP, for the
  home network. `tests/PresenceHookTest.cpp` covers the request forms, the
  token, the limits, a real connection on the loopback and the facade.
  SmartHome Center's Settings page has a switch per person and turns the
  hook on.

Not done here: HTTPS for the hook (behind a reverse proxy it works now),
OwnTracks' encrypted payloads (`_type: encrypted`, libsodium secretbox), and
the link figures of Z-Wave (its routing table has no link quality) and
Matter over Thread (the border router's `NeighborTable`).

The `MatterProtocol::SubscribeAttribute` callbacks that were never called
(noted here before) have been dispatched from `OnAttribute` since the Matter
backend moved to the in-tree stack.

Not built yet, each for a reason:

| What | Why not yet |
|---|---|
| Zigbee OTA server (`StartOTAUpdate`) | needs image files from each maker and the OTA cluster's block server; nothing to test it against here |
| Zigbee Touchlink, Green Power | Touchlink needs inter-PAN frames the EZSP layer does not send yet; Green Power needs a proxy table and a GP sink |
| TI Z-Stack sticks | a second serial protocol (MT/ZNP) beside EZSP |
| Z-Wave SmartStart, S2 multicast | SmartStart needs the provisioning list and the QR's DSK flow; multicast needs the MPAN state |
| Z-Wave parameters above 255 by Bulk Get | Properties Get covers them one by one; Bulk Get is an optimisation |
| KNX Secure, password-protected `.knxproj` | the AES-CCM secure sessions and the project's encrypted ZIP |
| Thread commissioner, dataset, SRP | Thread devices are reached as Matter over the home's border router; a commissioner of our own is a separate stack |
| Matter OTA provider, Bluetooth commissioning | an OTA provider serves images over BDX; BLE needs a platform Bluetooth layer the framework does not have |

## What is left

### 1. UI layer — done

The three widget headers were written against a different element API. That
port is finished, and **all sixteen widgets now have implementations**:

| Written against | This framework |
|---|---|
| `class UIElement` | `UltraCanvasUIElement` — no `UIElement` type exists |
| `Render(IRenderContext*)` | `Render(IRenderContext*, const Rect2Df&)` |
| `OnMouseDown/Up/Move/Wheel/KeyDown/TouchStart/Move/End` | one `OnEvent(const UCEvent&)` |
| raw `uint32_t` colours | `Color` (the literals were RGBA, so `Color::FromRGBA` takes them as they stand) |

Mouse and touch share a path, because `UCEvent` carries both in the same
`pointer` / `pointerId` fields.

| File | Widgets |
|---|---|
| `ui/UltraCanvasSmartHomeDeviceCard.cpp` | device card, scene card |
| `ui/UltraCanvasSmartHomePanel.cpp` | the dashboard |
| `ui/UltraCanvasSmartHomeDeviceControl.cpp` | light, thermostat, lock, blind, sensor display |
| `ui/UltraCanvasSmartHomeDialogs.cpp` | device dialog, pairing wizard |
| `ui/UltraCanvasSmartHomeEditors.cpp` | scene editor, automation editor |
| `ui/UltraCanvasSmartHomeAdvanced.cpp` | topology, energy monitor, scheduler, group control |

Every widget drives its device through `SmartHomeAPI` and also reports through
its own callback, so a host can let the widget talk to the module or intercept
the change.

**They are built from framework elements** (2026-10-21, proposal §4.8): each
is an `UltraCanvasContainer` laid out by flex, holding switches, sliders,
buttons, spinners, segmented controls, list views, a colour picker, gauges,
line charts and a node diagram. The first port had kept them painting their
own controls and hit-testing fixed positions, and the panel and the device
dialog drew their children by hand and passed them events themselves - the
bug class behind the panel drawing every card at its origin. Now the window
dispatches to every element. Two pictures stay drawn by the module (a
blind in its window, the scheduler's week grid); the device and scene cards
are drawn tiles, real children of the panel. `scripts/check_ui_reuse.py`
scans `SmartHome/ui`. The panel applies what the module reports from its
threads on the UI thread, from an application timer.

`SmartHomeAutomation` stores its trigger as a type string plus a
`TriggerConfig` the public header documents as JSON, while the editor works in
the structured `AutomationTrigger`. The two are bridged with UltraCanvasJSON
rather than by pasting strings together, so a config holding a quote or a
backslash survives the round trip; the test asserts it by saving, reopening,
saving again and comparing the two configs.

`tests/WidgetTest.cpp` builds them all against `libUltraCanvas` and drives them
(48 checks). The controls, dialog, wizard (a simulated device pairs through
it), editors, topology, energy monitor, scheduler, group control and panel
are pressed at window coordinates through the application's dispatch, on the
elements their getters return; that part opens a window, so it runs under
Xvfb (CI's Linux row has a step for it) and skips without a display.

### 2. Third-party dependencies — decided, not yet installed

No backend needs a vendor SDK any more, and all five are ON. CMake keeps
the check that names a missing one at configure time, for a backend that
one day does:

| Backend | Needs | Licence |
|---|---|---|
| Matter | nothing — controller, PASE/CASE, Interaction Model and crypto in `protocols/Matter/stack/` | — |
| Thread | nothing — border routers found over mDNS (`protocols/Shared/SmartHomeMdns.cpp`) | — |
| Zigbee | nothing - ASH and EZSP in `protocols/Zigbee/ezsp/` | - |
| Z-Wave | nothing — the Serial API in `protocols/ZWave/serialapi/` | — |
| KNX | nothing — KNXnet/IP over sockets | — |

**KNX and Z-Wave build with no third party.** KNX speaks KNXnet/IP over
sockets. Z-Wave (2026-12-14) no longer uses OpenZWave: the controller's Serial
API is written in-tree in `protocols/ZWave/serialapi/` - frames and their
ACK/NAK/CAN retransmission, the serial port (POSIX termios with `flock` and
`TIOCEXCL`; Windows `CreateFileW` and the `SERIALCOMM` registry list), the
controller's requests and callbacks, and the command classes a home uses
(binary and multilevel switch, colour, binary and multilevel sensor, meter,
notification, battery, door lock, thermostat mode / setpoint / state, wake-up,
association, configuration, central scene; multi channel, supervision, CRC-16
and multi command unwrapped). That removed the only LGPL component.
`tests/ZWaveSerialTest.cpp` checks the byte layouts against the
specifications and runs the whole backend against a fake controller on a
pseudo terminal (POSIX only).

**Z-Wave does S0 and S2 security (2026-12-15).** A device that asks for keys
when it joins gets them before it joins the home, on a thread of its own
(`ZWaveProtocolSecurity.cpp`): S2 for one that lists Security 2 - KEX
Get/Report/Set, an X25519 key exchange, the PIN for Authenticated and Access
Control keys (asked through `SmartHomeAPI`'s pairing input, or given with
`PairDevice(..., {{"pin", ...}})`), each granted key sent and proved, Transfer
End - and S0 otherwise (the network key under the all-zero key, then
verified). Then it is asked which classes it takes only encrypted; those
commands go encrypted from then on, in S2 on a SPAN of the highest class it
holds or in S0 with a fresh nonce each time, and a report of such a class
that arrives in the clear is ignored. `security/` holds the layer: AES-CMAC,
AES-OFB, the S0 MAC, X25519, the S2 key derivations and CTR_DRBG
(`ZWaveSecurityCrypto`, on top of Matter's AES-CCM and random numbers), and
`SecurityManager` - nonces, SPANs, the duplicate check, S0's two-frame
messages. The network keys, and which node holds which and its DSK, are kept
per network in `zwave-<home id>.keys` next to the home's data (owner-only;
`SetSecurityStoragePath` / `SetUserPath` move it), written only once a device
holds a key. `tests/ZWaveSecurityTest.cpp` checks the crypto against RFC 4493,
RFC 7748 and values zwave-js makes from the same inputs (key derivations,
nonces, whole S2 and S0 frames), the layer between two ends of its own, and
the whole backend against a fake stick with locks that join as real ones do:
S2 with the PIN asked for, S0, a wrong PIN; lock and unlock encrypted, a
report in the clear refused, the keys read back after a restart. It runs clean
under ThreadSanitizer, AddressSanitizer and UBSan, and SmartHome Center has
added a fake S2 lock through its own PIN dialog and locked it. Not done:
S2 multicast (MPAN), SmartStart (adding from a QR code before the device is
powered), the controller joining another controller's network securely.
Nothing has been tried against a real stick yet: the fake controller is all
it has met.

One macro gates the real code inside a backend and is easy to miss:
`ULTRACANVAS_WITH_EZSP`. Selecting the backend's source file is not enough -
without it the file compiles into a shell that links successfully and does
nothing.

**What each backend actually contains** (counted, not assumed — a backend can
compile and link while calling nothing at all):

| Backend | Lines | Real SDK calls | State |
|---|---|---|---|
| Z-Wave | 3897 + 1220 + 868 | Serial API and S0/S2 written in-tree | **builds and links**; tested against a fake controller and fake locks |
| KNX | 1994 | none needed — implements KNXnet/IP itself | **builds and links** |
| Thread | 941 + 790 | mDNS / DNS-SD written in-tree | **builds and links**; lists border routers, their networks and state |
| Matter | 2383 + 6511 | the whole controller written in-tree (+ 1337 lines of generated root certificates) | **builds and links**; tested end to end against matter.js and an in-process simulated device |
| Zigbee | 2036 + 550 | ASH/EZSP written in-tree | **builds and links** |

**Matter is written in-tree (2026-12-14).** The connectedhomeip build below
is gone, and with it `scripts/package-chip.sh`, `tests/MatterLinkTest.cpp`
and mbedTLS. `protocols/Matter/stack/` is a controller written from the
specification: TLV, manual and QR setup codes, SPAKE2+ and PASE, Matter
certificates and the controller's own fabric, CASE (Sigma1-3), message
framing with MRP, the Interaction Model (read, subscribe, invoke, timed
invoke, write) and on-network commissioning with device attestation: the
DAC -> PAI -> PAA chain and the Certification Declaration are checked against
the official trust store (`MatterTrustStoreData.cpp`, generated from
connectedhomeip's `credentials/` by `scripts/generate_matter_trust_store.py`:
the production PAAs and CD signers, and the CSA test roots, which make a
device "Development" rather than "Certified"); a node keeps its level, and the
controller can be told the lowest it accepts. Its crypto (`MatterCrypto.cpp`: SHA-256, HMAC, HKDF, PBKDF2,
AES-CCM, P-256 ECDSA and ECDH) is checked against published vectors
(`SmartHomeMatterCrypto`), the codecs and SPAKE2+ against values from
matter.js (`SmartHomeMatterStack`). Against a matter.js light it
commissions in about 2.5 s and then switches, subscribes, writes, reads,
opens and closes a multi-admin pairing window, removes the device, and
resumes from its saved fabric after a restart. The same handshake runs in
CI with no matter.js: `SmartHomeMatterHandshake` commissions an in-process
simulated light (`tests/MatterDeviceSimulator.cpp`, the stack in responder
mode) and switches, subscribes, writes, shares it with a second controller,
resumes and removes it. `MatterProtocol` keeps one
device per node (one per bridged endpoint behind a bridge), the device
objects in `MatterDevices.cpp` read the subscription's cache, and the
fabric is saved in `matter-fabric.bin`, owner-only. Not reached: devices
that still need Wi-Fi or Thread credentials over Bluetooth (no BLE here),
and no real device has been tried yet - matter.js is all it has met. The
paragraphs below about connectedhomeip, OpenThread and mbedTLS are history.

**Zigbee: the transport is now written, in-tree.** The backend's `EZSP_*` and
`ZStack_*` functions were all `return false; // Not implemented`, including
`InitializeEZSP()`, and the includes named Silicon Labs' own host headers
(`ezsp/ash-host.h`) which this project does not ship — Legrand's libezsp has no
such header, so no library install would have satisfied them either.

Rather than adopt a vendor library, the two layers underneath are implemented
here, in `protocols/Zigbee/ezsp/`:

- `AshCodec` — ASH framing per UG101: byte stuffing, CRC-16/CCITT, data
  randomisation, the frame types, and a stream reader that reassembles frames
  split across serial reads. Every rule is a function from bytes to bytes,
  which is the point: `tests/AshCodecTest.cpp` exercises all of it with no
  radio attached, and checks the CRC against the published CRC-16/CCITT-FALSE
  value for "123456789" (0x29B1) rather than against itself, so a wrong
  polynomial or seed cannot pass by agreeing with its own mistake.
- `AshTransport` — the part that genuinely needs a port and a clock: termios
  setup, the RST/RSTACK handshake, sequence numbers, acknowledgement,
  retransmission on NAK or timeout.
- `EzspFrame` — EZSP frame encode/decode for both header formats, and the
  version command, which has to go out in the legacy format because its answer
  is what decides the format of everything after it.

`InitializeEZSP()` opens the port, resets the NCP, negotiates the protocol
version, configures the NCP and initialises whatever network it holds.

**APS, ZDO and ZCL are now unpacked (2026-09-09).** `EzspFrame` grew the layers
above the EZSP header: the 11-byte `EmberApsFrame`, `sendUnicast` /
`sendMulticast` parameter blocks, `incomingMessageHandler` decoding, the seven
ZDO requests the interview and binding need (Active_EP, Simple_Desc,
Node_Desc, IEEE_addr, Bind, Unbind, Mgmt_Leave) with their responses and
Device_annce, and the ZCL header plus attribute-record walker (Report
Attributes / Read Attributes Response, all fixed-width types, both string
lengths). `tests/EzspFrameTest.cpp` checks 59 byte layouts written from
UG100, the ZDP tables and ZCL 2.6 — not from the code — and cross-checked
against bellows' command tables where UG100 is ambiguous (addEndpoint's bare
cluster lists, networkInit's bitmask from v6, setPolicy's single-byte
decision through v8).

On top of that, in `ZigbeeStack`:

- Unicasts and groupcasts carry a real APS frame (HA profile, host endpoint
  1, retry + route discovery for unicasts). The previous `EZSP_SendUnicast`
  sent `nwk, ep, cluster, len, data` with no APS frame at all — the NCP would
  have rejected every frame.
- ZDO requests register under their transaction sequence number in a map of
  their own (the ZCL map is keyed by ZCL TSN; the two spaces would collide),
  and `incomingMessageHandler` routes profile-0 responses back by that number.
  Bind, unbind and leave block until the device's status response, so `true`
  means the device confirmed, not that bytes left the port.
- ZCL: a reply with our TSN completes the pending request (this is how the
  synchronous `ReadAttribute` gets its answer); Report Attributes and
  unsolicited Read responses become `OnAttributeReport` calls per attribute;
  everything else goes to `OnZCLResponse`. Every message updates the sender's
  LQI/RSSI/last-seen.
- `Device_annce` from an unknown IEEE is treated as a join and starts the
  interview; from a known one it refreshes the network address.
- The interview no longer holds references into the node table across
  asynchronous callbacks (the previous `[this, &node]` captures dangled the
  moment a node was erased); each step is keyed by device id and waits for its
  answer before the next.

**Network formation (2026-09-09, second pass).** The start-up and formation
sequence is now the real one, and commands that need their answer get it:

- `SendEzspAndWait` matches a response by sequence number *and* frame id, so
  a callback whose sequence happens to coincide cannot be mistaken for it.
  The data path (`sendUnicast` etc.) stays fire-and-forget; the device's
  reply is what counts there.
- Start-up: `setConfigurationValue` (stack profile 2, security level 5,
  application ZDO flags, TC address cache), `addEndpoint` (host endpoint 1,
  HA profile, Basic/Identify served, the usual clusters as client),
  `setPolicy` (joins allowed — bitmask from v8, legacy decision before — TC
  key requests answered with the current key, app keys denied), then
  `networkInit`. `NOT_JOINED` is the normal answer on a fresh dongle; success
  means the NCP resumed its saved network, in which case the parameters it is
  running are read back with `getNetworkParameters` / `getEui64` /
  `getNodeId` and reported through `OnNetworkUp`, so the protocol knows it
  has a network without anyone calling `FormNetwork`.
- `FormNetwork`: `setInitialSecurityState` (preconfigured ZigBeeAlliance09
  link key, the generated network key, TC global link key, encrypted-key
  required), then `formNetwork` with the 20-byte `EmberNetworkParameters`
  (channel mask set to the one channel), then wait for `NETWORK_UP` and read
  back.
- `PermitJoin`: `addTransientLinkKey` with the well-known key (warning only
  if the firmware lacks it), `permitJoining`, and a `Mgmt_Permit_Joining_req`
  broadcast to routers so devices can join through them.
- `stackStatusHandler` maintains network-up state on which waiters block —
  state, not event, so an answer that arrives before the wait starts is not
  missed. `NETWORK_DOWN` clears the protocol's network. A `NETWORK_UP` nobody
  asked for is read back on a thread of its own, because the receive thread
  cannot wait for its own answers.
- `trustCenterJoinHandler` with `DEVICE_LEFT` forgets the node (no leave
  request goes back out — it is gone, and this runs on the receive thread).
- The bug where `SmartHomeNetworkInfo::PanId`, a string, was assigned a
  `uint16_t` (compiling as a single character) is fixed; PAN and extended PAN
  ids are formatted as hex.

**Third pass (2026-09-09):** the last Zigbee TODOs.

- `messageSentHandler` is decoded. With the message-contents-in-callback
  policy set at start-up, a failed unicast's report carries the frame, so
  the ZCL or ZDO request waiting on its answer is failed at once instead of
  at its 10 s timeout. Broadcasts and multicasts have nothing waiting.
- `ChangeChannel` is the network-manager procedure: `Mgmt_NWK_Update_req`
  (channel-change form, new network update id) broadcast to every awake
  device; the NCP moves itself on hearing it, and if it has not within five
  seconds `setRadioChannel` moves it by hand. `SetChannel` on the facade
  reaches this.
- `UpdateNetworkKey` is the two-step rotation: `broadcastNextNetworkKey`
  now, `broadcastNetworkKeySwitch` sixty seconds later on a thread
  `Shutdown()` joins; the key on record changes when the switch succeeds.

**What is still not done:** source routing and the address table (fine for
a home-sized network; the stack routes on its own), OTA image serving
(`StartOTAUpdate` returns false, as it always did), and Green Power —
`EnableGreenPowerProxy(true)` and `AddGreenPowerDevice` used to return
true while only setting a flag and storing a key; they now return false and
say why. Since 2026-12-15 `RefreshTopology` reads the neighbour and routing
tables (`Mgmt_Lqi_req`, `Mgmt_Rtg_req`) and `GetTopology` / `GetRadioLinks`
report them.

**None of it has met a real NCP.** It is verified by compilation and by the
framing and layout tests. First contact with hardware should be at 115200 8N1
on the adapter's serial node, watching for RSTACK.

**Thread builds and links against OpenThread (2026-09-09).** OpenThread was
built here from a checkout at `f34c5e5` with `OT_PLATFORM=posix` (the recipe,
including the two switches it took to find — `OT_UPTIME=ON` because the posix
logging config demands it, `OT_RCP=OFF` because the RCP-only library does not
build under that config — is in `Docs/Dependencies.md`). Against it the
backend had 32 real errors, all API drift since it was written:

- `otSysInit` takes an `otPlatformConfig` (radio URL, interface name,
  real-time signal) and *returns* the instance; there is no separate
  `otInstanceInitSingle` on POSIX. `otSysProcessDrivers` is gone; the host
  runs the select() mainloop (`otSysMainloopUpdate` / `Poll` / `Process`),
  which `OpenThreadInstance::Process()` now does one turn of.
- The POSIX platform leaves `otPlatReset` to the application. It is defined
  here: it records the request and the process thread restarts the stack.
- `otCommissionerStart` takes the state and joiner callbacks itself; the
  `otCommissionerSet*Callback` functions do not exist.
- `otSecurityPolicy` is bit-fields, not `mFlags`; `otLeaderData` has no
  `mLeaderRloc` (RLOC16 is the router id shifted); `otNeighborInfo` has no
  outbound link quality; `otIcmp6SendEchoRequest` takes a message and a
  message info, not an address.
- A member named `otInstance` shadowed the C typedef inside the nested
  class — renamed `openThread`.
- The class had four unimplemented pure virtuals (`GetDevices`,
  `GetDevice`, `GetPairedDevices`, `PairDevice`) plus `UnpairDevice`,
  `GetDeviceState`, `GetHardwareInfo`; and used `NetworkNode` /
  `SmartHomeNetworkInfo` fields that do not exist, as Zigbee had.

`tests/ThreadLinkTest.cpp` constructs the backend and checks that
`GetHardwareInfo()` carries `otGetVersionString()`'s answer
(`OPENTHREAD/<commit>; POSIX; <date>`), which only the real library can
supply. It does not call `Initialize()`: the POSIX `otSysInit` exits the
process on a missing radio rather than returning.

OpenThread does not install (`cmake --install` yields one binary), so CMake
takes `OPENTHREAD_SOURCE_DIR` and `OPENTHREAD_BUILD_DIR` and links the
seventeen archives in the order OpenThread's own `ot-cli` does. mbedTLS
comes from inside that build; the system package is not needed for Thread.

**Still not done in Thread:** `RegisterService` (SRP client) returned true
while doing nothing; it now returns false and says so. `PingDevice` reports
that the echo request went out, not that a reply came back.

**Watch for the gating macros.** `ULTRACANVAS_WITH_OPENTHREAD` and
`ULTRACANVAS_WITH_EZSP` each gate their backend's real code. Selecting the
source file is not enough: without the macro the file compiles into a shell
that links successfully and does nothing. That is how the old OpenZWave
backend first built here - cleanly, with zero undefined `OpenZWave::`
symbols, which is what gave it away. (Z-Wave has no such macro any more.)

**Backend plan (decided 2026-09-09).** KNX first, because it needs nothing.
Zigbee on **EZSP only** — the backend also carries TI Z-Stack branches, but
every one is `return false; // Not implemented`, so offering the choice would
only invite someone to pick the half that does nothing; nothing defines
`ULTRACANVAS_WITH_ZSTACK` and those branches stay inert. Matter was deferred
that morning and taken up the same evening; see the next section.

**Matter builds against connectedhomeip (2026-09-09, evening).** The SDK was
built here without its `bootstrap.sh` — CIPD and googlesource are not
reachable from this network — with `gn` from Ubuntu's `generate-ninja`,
pigweed from its GitHub mirror, a hand-made empty
`build_overrides/pigweed_environment.gni`, and the ZAP generator from its
GitHub release (`v2026.08.24`; the CIPD tag `v2026.08.24.2` has no release
asset). The whole route is in `Docs/Dependencies.md`. The GN build installs
nothing and chip-tool links 179 loose objects plus 51 archives from one
ninja edge, so `scripts/package-chip.sh` reads that edge, drops chip-tool's
own code, and writes one archive and a link list for CMake.

The backend had never compiled, not even in stub mode: the wrapper was a
namespace-scope class while the header forward-declared a nested one, seven
interface methods were unimplemented, and the same nonexistent
`NetworkNode` / `SmartHomeNetworkInfo` fields appeared as in the others. Its
SDK wrapper was rewritten rather than patched, because what it called did
not exist (`ClusterCommand::SendCommand` is chip-tool example code, not SDK
API), what it configured no longer exists (`SetupParams::storageDelegate`),
and half of it returned true while doing nothing (`ReadAttribute` answered
"0"; write, subscribe, bind and OTA were `return true`). `MatterSDKWrapper`
now follows chip-tool's own controller set-up:

- file-backed storage (`ExamplePersistentStorage`, an ini file under the
  storage directory) so the fabric survives restarts; persistent operational
  keystore and certificate store; group data provider with the default IPK
  installed for the fabric, without which nothing can be commissioned;
- the controller's own NOC chain minted by `ExampleOperationalCredentialsIssuer`
  — the **provisioning decision** from the morning's list: this is the
  issuer chip-tool uses and it is not a production PKI; a real deployment
  replaces it with an `OperationalCredentialsDelegate` backed by its CA;
- device attestation against the SDK's test PAAs unless `paaTrustStorePath`
  names a directory of production PAA certificates (`FileAttestationTrustStore`),
  logged plainly at start-up;
- a `DevicePairingDelegate` whose `OnCommissioningComplete` is what reports a
  node as paired, and a `DeviceDiscoveryDelegate` collecting commissionable
  nodes from mDNS;
- every SDK call scheduled onto the SDK's event-loop thread
  (`PlatformMgr().ScheduleWork`) — its objects may not be touched from any
  other — with the synchronous facade methods waiting on a condition
  variable; commands go `GetConnectedDevice` → CASE session →
  `InvokeCommandRequest`, with the timed-invoke deadline for commands that
  require it (door locks); reads and subscriptions use a `ReadClient` and
  render primitive TLV values as text; writes encode text as bool / integer
  / double / string and let the device's schema check refuse a mismatch;
  bindings write the source's Binding list (replacing it — the ACL on the
  target is not written yet); OTA provider returns false and says why.

`tests/MatterLinkTest.cpp` checks that `GetHardwareInfo()` carries text the
SDK's error formatter produced. It does not call `Initialize()`: that brings
up the CHIP stack, which wants storage, mDNS and a network. Verified: the
CMake build with `ULTRACANVAS_SMARTHOME_MATTER=ON` compiles the backend with
0 errors, links it (the test binary defines 5583 `chip::` functions, 221 of
them in `chip::Controller`), and the test passes — its description reads
"connectedhomeip linked (Success)", which is `chip::ErrorStr(CHIP_NO_ERROR)`
answering from inside the library.

**None of it has met a Matter device.** Commissioning, commands, reads and
subscriptions are written against the SDK's API as chip-tool uses it, and
compile; whether the first `PairDevice` with a real setup code succeeds is
the next thing to find out, on a machine with mDNS and a device in pairing
mode.

**Crypto backend: mbedTLS** (decided 2026-09-09). Matter's device attestation
and OpenThread's commissioner both need X.509 and ECDSA on P-256. Neither asks
UltraCrypt for it, so the only question was which backend those SDKs are built
against. mbedTLS is what both default to, so they share one stack; it is ~1 MB
static against OpenSSL's ~4–5 MB, which matters on the ARM and RISC-V boards
ULTRA OS targets; and OpenSSL is linked only on Linux and Android today
(Windows uses Schannel, macOS SecureTransport), so it would be new on two of the
three desktop platforms — the point
`Docs/Modules/UltraCrypt/README.md` §3 makes as *"there is no free ride"*.

**UltraCrypt is unaffected.** libsodium remains the framework's crypto backend.
It has no P-256 and no X.509, so it was never a candidate for this job, and the
2026-08-10 ruling did not cover PKI. Nothing about that ruling changes.

`Docs/Dependencies.md`, the demo's dependency table and
`THIRD_PARTY_LICENSES.md` all record this now. (OpenZWave, LGPL 2.1, was the
only copyleft component; the Z-Wave backend no longer uses it.)

### 3. Two framework gaps the design assumes

- **No BLE transport.** Commissioning a Matter device that is not yet on the
  network needs Bluetooth LE; the only Bluetooth here is adapter *detection*
  in `UltraCanvasHardwareInfo`. Devices already on the network, or shared
  from another Matter app, are commissioned over IP.
- **Public-key crypto — solved in-tree (2026-12-14).** `MatterCrypto.cpp`
  has the P-256, X.509 parsing and AES-CCM that Matter needs; what follows
  is the earlier reasoning, kept for the record.
- **Public-key crypto — probably NOT UltraCrypt's problem.** Matter device
  attestation needs X.509 and ECDSA on P-256, which
  `Docs/Modules/UltraCrypt/README.md` §2 puts out of scope. But
  `protocols/Matter/MatterProtocol.cpp` does not ask UltraCrypt for any of it:
  it includes connectedhomeip's own
  `credentials/DeviceAttestationCredsProvider.h`, so the PKI lives inside the
  SDK and comes with whichever crypto backend that SDK is built against
  (mbedTLS by default; OpenSSL and PSA are the alternatives). Reopening the
  UltraCrypt ruling is therefore a choice, not a prerequisite — an earlier
  version of this file called it a prerequisite, which overstated it.

  What *is* a real problem in that file: it uses
  `credentials/examples/DeviceAttestationCredsExample.h`, the SDK's **test**
  credentials, alongside `chip::TestPersistentStorageDelegate`. Both must be
  replaced with real device credentials and real storage before anything
  ships. That is credential provisioning, not a missing crypto library.

mDNS/DNS-SD, by contrast, already exists
(`UltraCanvas/Plugins/UltraNet/mdns/MdnsPlugin.cpp`, Avahi / Bonjour / Win32),
but resolves IPv4 only — Matter and Thread need AAAA, so the backends use
their own querier (`protocols/Shared/SmartHomeMdns.cpp`, IPv6 and IPv4).

### 4. Examples

`examples/DevicePairing.cpp` (Thread) and `examples/ZigbeePairing.cpp` are
interactive command-line drivers. They were decisive in resolving the
interface-versus-backend disagreements above: where the sketch and the backend
differed, these showed which side real calling code uses. Two fixes were needed
in them: `DevicePairing.cpp` used `std::istringstream` without including
`<sstream>`, and its call to `GetDiagnostics()` became `GetThreadDiagnostics()`
after that method was renamed to stop it hiding the interface's virtual.

Neither is wired into CMake yet; they need the backends to link first.
