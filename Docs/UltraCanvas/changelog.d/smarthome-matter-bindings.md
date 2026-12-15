- **SmartHome: bindings.** `SmartHomeAPI::BindDevices` / `UnbindDevices` /
  `GetBindings` let one device control another with no hub between them (a
  switch and a light), on Matter and Zigbee. On Matter the light's access
  list first lets the switch operate the bound clusters - this fabric's
  entries read and written back whole, never without this controller's
  administrator entry - then the switch's Binding list names the light; a
  refused second step takes the first back.
- **SmartHome: a device's other apps.** `GetDeviceControllers` lists the apps
  and hubs a device is shared with (a Matter device's fabrics, read
  unfiltered) and `RemoveDeviceController` takes one away; this app's own is
  refused (that is `RemoveDevice`).
- **Matter stack:** `MatterController::Bind`, `Unbind`, `ReadFabrics`,
  `RemoveFabricFromNode`, and `Read` without fabric filtering. The test
  device simulator keeps an access list, filters fabric-scoped lists and
  checks every command and write against the list; `SmartHomeMatterHandshakeTest`
  binds a simulated switch to a simulated light and removes a second app's
  fabric.
