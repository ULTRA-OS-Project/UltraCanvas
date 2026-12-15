- **SmartHome: a reading not reported yet is not 0.**
  `ISmartHomeDevice::HasReading` and `SmartHomeAPI::HasReading` (temperature,
  target, humidity, position, tilt, value), and the flags
  `HasCurrentTemperature`, `HasTargetTemperature`, `HasHumidity` on
  `SmartHomeThermostatState` and `HasValue` on `SmartHomeSensorReading`. Every
  backend answers from what the device has reported. An automation condition
  on a missing reading is false, and the history skips it.
  `SmartHomeDeviceControl` shows "—" until there is a reading.
- **SmartHome: the mesh as the routers measured it.**
  `SmartHomeAPI::GetRadioLinks` (cheap, from the tables already read) and
  `RefreshRadioLinks` (asks the routers; off the UI thread):
  `SmartHomeRadioLink` gives who hears whom, the link quality (0-255) and
  who is whose parent or child. Zigbee answers from `Mgmt_Lqi`, the simulated
  home from its demo mesh.
- **SmartHome: `SmartHomeNetworkTopology` draws measured links.** This
  computer's adapter at the root, each device under its parent, the link
  quality as colour (strong, fair, weak) and figure; the tree layout has as
  many levels as the mesh. A radio without tables keeps the guessed router
  links, drawn grey. Its words take a translation (`SetWords`,
  `SmartHomeNetworkTopologyWords`).
- **SmartHome: phones say who is home.** `SmartHomeAPI::StartPresenceHook`,
  `StopPresenceHook`, `GetPresenceHookStatus`, `GetPresenceHookSettings` and
  `NewPresenceToken`: a small listener on the home network for a phone
  shortcut (`/presence?person=…&state=home|away`, or `lat` and `lon`) and
  OwnTracks in HTTP mode (`/owntracks`). Every request needs the token (at
  least 16 characters). Plain HTTP, for the home network only. The port and
  token are kept in the store.
