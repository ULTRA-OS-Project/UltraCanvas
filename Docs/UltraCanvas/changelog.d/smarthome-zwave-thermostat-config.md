- **SmartHome: thermostat fan mode.** `SmartHomeAPI::SetThermostatFanMode`;
  on Z-Wave, Thermostat Fan Mode and Fan State (set, read, the modes the
  thermostat lists; "off" keeps the mode underneath). A thermostat's modes
  are the ones it says it supports, and mode names match in any case
  ("autoChangeover" never matched).
- **Z-Wave: replace a failed device.** `ReplaceFailedNode`: the new device
  takes the failed one's node id, and is included, given keys and
  interviewed afresh; its name and room stay.
- **Z-Wave: every configuration parameter.** `RequestAllConfigParams` walks
  the Configuration properties (version 3 and later): each parameter's name,
  help text, range, default and whether it is read-only; a sleeping device
  is walked when it next wakes up.
