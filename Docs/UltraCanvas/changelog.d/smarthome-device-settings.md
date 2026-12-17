- **SmartHome: device settings.** `SmartHomeAPI::GetDeviceParameters`,
  `RefreshDeviceParameters`, `SetDeviceParameter` and
  `IsReadingDeviceParameters` read and change the settings a device keeps
  itself - a Z-Wave device's configuration parameters, with the name, help
  text, range, default and read-only flag the device gives. A value out of
  range or for a read-only setting is refused before it is sent.
- **SmartHome: replacing a failed device.** `IsDeviceFailed` and
  `ReplaceFailedDevice` put a new device in the place of one that stopped
  answering (Z-Wave's replace-failed-node); the new one keeps the old id, so
  its name, room, scenes and automations stay.
- **SmartHome: what a device can do.** `SmartHomeDeviceInfo::Capabilities`
  carries `binding` (it can switch other devices directly: Zigbee On/Off
  outputs, the Matter Binding cluster), `controllers` (it can be shared with
  other apps: every Matter device) and `settings` (Z-Wave Configuration).
- **SmartHome simulated home:** its motion and contact sensors bind to
  lights, plugs and switches and switch them; two devices are shared with a
  second app; plugs and radiator valves have settings; a device taken offline
  counts as failed and can be replaced.
