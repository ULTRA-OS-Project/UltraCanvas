# SmartHome/protocols/KNX/KNXProtocol.h

- **1.2.0** (2025-12-09) devices made of group addresses (lights, switches, blinds, thermostats, sensors), imported from any ETS export and kept between runs; telegrams as the bus expects them (one-bit values in the APCI, routing as L_Data.ind); the tunnel is opened at start, watched and re-opened; nothing a caller is told about runs on the receive thread
- **1.1.0** IsHardwareAvailable: a gateway that answers a search, or one set by hand - not "always" (it made every start a KNX home, with no gateway anywhere)
- **1.0.0**
