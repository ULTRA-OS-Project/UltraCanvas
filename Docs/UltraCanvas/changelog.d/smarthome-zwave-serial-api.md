- **SmartHome: Z-Wave is built by default, with no third party.** The
  backend no longer uses OpenZWave: the controller's Serial API is written
  in-tree (`SmartHome/protocols/ZWave/serialapi/`) for any 500- or 700-series
  USB stick, with serial ports for Linux, macOS and Windows (only Linux has run
  it so far, against a fake controller). It finds the stick,
  includes and excludes devices, and reads and controls switches, dimmers,
  colour lights, covers, sensors, meters, thermostats, door locks and battery
  levels. Commands for a sleeping battery device wait until it next wakes up.
  `ULTRACANVAS_SMARTHOME_ZWAVE` is now ON. OpenZWave, the only LGPL component,
  is gone from the dependency list.
- **SmartHome: Z-Wave devices are device objects.** `GetDevice()` on the
  Z-Wave backend returns an `ISmartLight`, `ISmartSwitch`, `ISmartBlind`,
  `ISmartThermostat`, `ISmartLock` or `ISmartSensor`, so the home shows a
  Z-Wave device's state as it does a simulated one's.
- **SmartHome: Z-Wave has no S0/S2 security yet.** Devices are included
  without security, so a device that only works securely (most door locks)
  joins but cannot be controlled.
- **SmartHome: a Zigbee stick is held exclusively.** The Zigbee transport now
  sets `TIOCEXCL` on its port, as Z-Wave does, so neither backend can probe a
  stick the other is using.
- **SmartHome: `SmartHomeZWaveSerialTest`** replaces `SmartHomeZWaveLinkTest`.
  It checks frames, command classes and encapsulation against the
  specifications, and runs the backend against a fake controller on a pseudo
  terminal.
