# SmartHome/include/UltraCanvasSmartHome.h

- **1.7.0** (2026-12-15) HasReading and the Has* flags: a reading not reported yet is not 0; radio links (GetRadioLinks / RefreshRadioLinks): who hears whom in a mesh, and how well; the presence hook (StartPresenceHook): a phone says who is home over HTTP
- **1.6.0** device parameters (GetDeviceParameters / SetDeviceParameter), IsDeviceFailed / ReplaceFailedDevice
- **1.5.0** presence (SetPersonPresence / SetPersonLocation, location triggers), bindings, GetDeviceControllers / RemoveDeviceController, SetThermostatFanMode
- **1.4.0** PairingInput: a backend's question while it adds a device (a Z-Wave S2 PIN)
- **1.3.0** HasProtocolFactory: whether this build carries a backend, before one is built
- **1.2.0** several listeners per notification (SmartHomeListener, AddListener)
