## Contents

- [UltraCanvas Smart Home Module - Feature Overview](#ultracanvas-smart-home-module---feature-overview)
  - [Dashboard Panel (`SmartHomePanel`)](#dashboard-panel-smarthomepanel)
  - [Device Cards (`SmartHomeDeviceCard`)](#device-cards-smarthomedevicecard)
  - [Device-Specific Controls](#device-specific-controls)
  - [Dialogs, editors and views](#dialogs-editors-and-views)
  - [Protocol Support](#protocol-support)
  - [Store and automations](#store-and-automations)
  - [Application](#application)

## UltraCanvas Smart Home Module - Feature Overview

> **Status: partly implemented.** The engine, the facade (`SmartHomeAPI`), the
> store, the automation engine, the home's rooms, a simulated demo home and the
> sixteen widgets (`SmartHome/ui`) exist and are tested; the radio backends
> build but have met no hardware yet. Where each part stands:
> [`SmartHome/STATUS.md`](../../../SmartHome/STATUS.md). The demo application's
> Smart Home entry shows the dashboard panel on the simulated home.

Every widget is a container of UltraCanvas elements - switches, sliders,
buttons, spinners, segmented controls, list views, a colour picker, gauges,
line charts, a node diagram - so focus, keyboard, hover and theming are the
framework's. Only two pictures are drawn by the module itself: a blind in its
window and the scheduler's week grid. The element catalogue
([`UltraCanvasUIElements.md`](../../UltraCanvas/UltraCanvasUIElements.md#module-widgets--smart-home))
lists which elements each widget is made of.

### Dashboard Panel (`SmartHomePanel`)

-   **Six views** - device grid, rooms (the home's rooms, a heading and a row of cards each), list, scenes, automations (double-click turns one on or off) and the network as a topology graph, picked from the toolbar
-   **Search and filters** - a search field in the toolbar; `FilterByCategory`, `FilterByRoom`, `FilterByProtocol` for a host
-   **Scene Cards** - activate a scene with one press
-   **Pairing banner** - progress and Cancel while a radio is searching
-   **Live state** - the module reports changes on its own threads; the panel applies them on the UI thread twice a second

### Device Cards (`SmartHomeDeviceCard`)

Every device has an icon: the line icons in `media/icons/smarthome/`, chosen
by `SmartHomeDeviceIconName` (`UltraCanvasSmartHomeIcons.h`) from its
category, its kind of reading, or - for a plug - what its name says is
plugged in.

-   Visual cards showing device name, room, status, and quick toggle switch
-   Color-coded icons by category (lights=amber, locks=green, sensors=blue, etc.)
-   Long-press for device settings, tap for quick control
-   Battery indicator for wireless devices

### Device-Specific Controls

| Widget | Features |
|---|---|
| **Light Control** | On/off switch, brightness and colour-temperature sliders, a colour picker (hue and intensity bars), preset colours as a swatch bar |
| **Thermostat Control** | The target in a ring gauge coloured by what it is doing, the room's temperature and humidity, a spinner for the target (the wheel steps half a degree), a segmented control for the modes |
| **Lock Control** | A Lock / Unlock button (a jammed lock refuses), who used it last, a battery bar, the activity newest first in a list |
| **Blind Control** | A picture of the blind, Open / Stop / Close, position and tilt sliders, a button per preset |
| **Sensor Display** | The reading with its unit, coloured by the alert thresholds; the recent history as a line chart with a floor under its axis (2 °C, 10 %, 20 W, 50 lx), so a steady room draws a flat line |

### Dialogs, editors and views

| Dialog | Purpose |
|---|---|
| **Device Dialog** | The device's name, category, protocol, state, maker, model and firmware, the control that fits it, Rename and Remove |
| **Pairing Wizard** | A button per radio, then a search with a progress bar and Cancel until a device joins ("Added ...") or the time runs out (what went wrong, Back) |
| **Scene Editor** | A name, the actions in a list, a device dropdown to add one, Remove, Save |
| **Automation Editor** | A name, what starts it (WHEN), what must hold (AND IF), what it does (THEN), a switch for enabled, Save |
| **Network Topology** | Each device a card with its icon, name and room, under the router its radio's neighbour tables say it hangs off (`GetRadioLinks`), with this computer's adapter at the root and the link quality (0-255) as the link's colour and figure; for a radio without tables, linked to a router of its radio (in its own room where there is one), grey; force, radial or tree layout with no overlapping cards; filter by radio; its words translatable (`SetWords`) |
| **Energy Monitor** | Power now, the history as a line chart (power, energy or cost), today, average, peak and cost |
| **Scheduler** | Timed events on a day or week grid or in a list; turn one off, remove it; a press on empty time asks the host to make one |
| **Group Control** | All on / All off, brightness and colour temperature for the group, its devices in a list, add and remove |

### Protocol Support

Backends, none with a third-party SDK: **Matter** (and Thread devices through
the home's border router), **Zigbee** (EZSP sticks), **Z-Wave** (Serial API
sticks) and **KNX** (KNXnet/IP gateways; an ETS export imports through
`SmartHomeAPI::ImportProtocolSetup`).

**Bindings and shared devices.** `BindDevices(switch, light)` lets one device
control another with no hub between them, on Matter and Zigbee; on Matter the
light's access list first lets the switch operate it, then the switch's
binding list names the light. `GetDeviceControllers` lists the apps and hubs
a device is shared with (a Matter device's fabrics) and
`RemoveDeviceController` takes one away. Both talk to the devices, so call
them off the UI thread:

```cpp
if (!SMARTHOME_API.BindDevices(switchId, lightId)) {
    // not on one backend, or the switch cannot control the light
}
for (const SmartHomeDeviceController& app : SMARTHOME_API.GetDeviceControllers(lightId)) {
    if (!app.IsThisApp && app.Name == "Old hub") SMARTHOME_API.RemoveDeviceController(lightId, app.Index);
}
```

Which of these a device can do is in its `SmartHomeDeviceInfo::Capabilities`:
`"binding"` for a device that can switch others (a Zigbee device with an
On/Off output, a Matter device with the Binding cluster) and `"controllers"`
for one that can be shared with other apps (every Matter device).

**Device settings.** Some devices keep settings of their own, numbered by
their maker - a Z-Wave device's configuration parameters. A device with them
has the `"settings"` capability. `RefreshDeviceParameters(id)` asks the
device for every setting it lists (with a number, for that one alone; a
device that lists none is read by the numbers its manual gives), and
`GetDeviceParameters` returns what has arrived: each one's number, name and
help text where the device gives them, its value, range, default and whether
it is read-only. `IsReadingDeviceParameters` is true while answers are still
due - a battery device answers when it next wakes up. `SetDeviceParameter`
sends a new value, refusing one that is out of range or read-only.

```cpp
SMARTHOME_API.RefreshDeviceParameters(id);   // answers arrive over the radio
// ... later, once IsReadingDeviceParameters(id) is false:
for (const SmartHomeDeviceParameter& p : SMARTHOME_API.GetDeviceParameters(id)) {
    if (p.Name == "LED brightness" && !p.ReadOnly) SMARTHOME_API.SetDeviceParameter(id, p.Number, 20);
}
```

**Replacing a failed device.** `IsDeviceFailed` is true for a device its
backend has given up on (a Z-Wave node on the controller's failed list).
`ReplaceFailedDevice` puts a new device in its place: once it returns true
the backend waits for the new one to be put in pairing mode, and the device
that joins keeps the old one's id - so its name, room, scenes and automations
stay. A `DeviceJoined` notification says it is done. It talks to the radio,
so call it off the UI thread.

**Asked while a device is added.** A Z-Wave lock or alarm keypad joining
with S2 security needs the 5-digit PIN printed on it (the first group of its
key). The backend asks through the `PairingInput` notification
(`SmartHomeListener::PairingInput` or `SmartHomeAPI::SetOnPairingInput`): the
request carries the rest of the key in `Detail`, for the person to check
against the label, and how long the backend waits. Answer with
`SmartHomeAPI::ProvidePairingInput` - the PIN, or an empty string to refuse,
which adds the device without that security. While no listener takes
`PairingInput` the backend is answered no at once.

```cpp
SmartHomeListener listener;
listener.PairingInput = [](const SmartHomePairingInput& request) {
    if (request.Kind != "zwave-s2-pin") { SMARTHOME_API.ProvidePairingInput(""); return; }
    // Show request.Detail, ask for the PIN on the UI thread, then:
    SMARTHOME_API.ProvidePairingInput("12345");
};
SMARTHOME_API.AddListener(listener);
```

S0 devices (locks from before 2017) need no PIN. The network keys are kept in
`zwave-<home id>.keys` in the SmartHome data directory, readable by its owner
only.

The **simulated demo home** (`SmartHome/protocols/Simulated`) needs no
radio: 30 devices in 8 rooms answering commands and changing over time, for
development, tests and demos. Its motion and contact sensors can be bound to
its lights, plugs and switches; two devices are shared with a made-up second
app; its plugs and radiator valves have settings; and a device taken offline
(`simulateOffline`) counts as failed and can be replaced. Enabling the `Simulated` protocol type
through `SmartHomeAPI` brings it up.

### Store and automations

The home's own database, **smarthome.db** (UltraDatabase / SQLite): the
home's rooms (`SmartHomeRoom`, `GetRooms` and friends), scenes, automations,
the names and rooms given to devices, the home's location, the event log and
sensor history. **Automations run** in the module: device,
time, sunrise, sunset and location triggers, time, weekday, device and
presence conditions, and device commands, notifications, delays and scenes as
actions. The trigger and condition forms are documented on
`SmartHomeAutomation` in `SmartHome/include/UltraCanvasSmartHome.h`.

**Who is home.** A phone app, a geofence service or a button by the door
reports people: `SetPersonPresence(person, atHome)`, or
`SetPersonLocation(person, latitude, longitude)`, which is home within
`SetHomeRadius` metres (100 by default) of `SetHomeLocation`. A location
trigger fires on a change - `arrive`, `leave`, `firstArrive` into an empty
home, `lastLeave` - for one person or anyone; a person's first report is not
an arrival. The store keeps who is home, never a position.

```cpp
SMARTHOME_API.CreateAutomation({"welcome", "Welcome home", true, "location",
                                R"({"type":"location","event":"firstArrive"})",
                                {{"hall-light", "turnOn", {}}},
                                {"time between 17:00 and 23:30"}});
SMARTHOME_API.SetPersonLocation("Anna", 52.5201, 13.4049);
```

**Phones that say it themselves.** `StartPresenceHook(port, token)` listens
on the home network: a phone shortcut or automation opens
`http://<computer>:<port>/presence?person=Anna&state=home&token=<token>`
(`state=away`, or `lat=` and `lon=` for a position), and OwnTracks in HTTP
mode posts to `http://<computer>:<port>/owntracks` with the person as the
user name and the token as the password. Every request needs the token (at
least 16 characters; `NewPresenceToken` makes one). It is plain HTTP, for the
home network - not the open internet. `GetPresenceHookStatus` gives the port,
this computer's addresses and the last request; the port and token are kept
in the store (`GetPresenceHookSettings`) for the application to start it
again.

```cpp
const std::string token = SmartHomeAPI::NewPresenceToken();
std::string why;
if (!SMARTHOME_API.StartPresenceHook(8765, token, &why))
    std::printf("phones cannot report: %s\n", why.c_str());
```

**A reading not reported yet.** A thermostat that has not reported its
temperature is not at 0 °C: `HasReading(deviceId, "temperature")` - and
`target`, `humidity`, `position`, `tilt`, `value` - and the
`Has...` flags on `SmartHomeThermostatState` and `SmartHomeSensorReading`
say whether there is a reading. The widgets show "—" until there is; an
automation condition on a missing reading is false.

### Application

**SmartHome Center** (`Apps/SmartHomeCenter`) is the home control window
built on this module: Home with its device tiles, Rooms, Devices, a page per
device with its history, Scenes, Energy, Activity and Settings, and a
command line (`--list`, `--set`, `--scene`, `--history`, `--log`). It opens
the demo home when no radio is enabled.
