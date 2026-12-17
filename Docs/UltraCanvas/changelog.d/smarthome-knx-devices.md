- **SmartHome: KNX group addresses become devices.** Lights (switching,
  dimming, brightness, colour, colour temperature), blinds (up/down, stop,
  position, slats), thermostats (setpoint, mode, temperature, valve),
  sockets, fans and sensors (presence, contact, alarm, temperature,
  humidity, light, pressure, air quality, power, energy), grouped by their
  ETS function or by name, English and German names understood.
- **SmartHome: ETS imports.** `SmartHomeAPI::ImportProtocolSetup` reads a
  group-address CSV (both layouts, any separator, UTF-8, UTF-16 or
  Windows-1252), a group-address XML or a `.knxproj` without a password, keeps
  its functions and rooms, saves the table as `knx-groups.json` and starts
  KNX. `SelectProtocolAdapter` / `GetProtocolAdapters` name a gateway the
  search does not find.
- **KNX: the tunnel works on real gateways.** 1-6 bit values travel in the
  APCI (switch telegrams were malformed), routing reads L_Data.ind at the
  right offset, the receive buffer lost its off-by-one, and L_Data.con,
  sequence numbers, one resend, keep-alive and reconnect follow the
  specification; the data endpoint and tunnel address come from the connect
  response. `SmartHomeKNXGatewayTest` runs it against a simulated gateway.
