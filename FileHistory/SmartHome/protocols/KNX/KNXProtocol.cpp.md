# SmartHome/protocols/KNX/KNXProtocol.cpp

- **1.2.0** (2026-12-15) devices made of group addresses, imported from any ETS export and kept; the tunnel opened at start, watched with heartbeats and opened again; one-bit values in the APCI (a switch telegram was malformed); routing sends L_Data.ind and reads its own frames; received data no longer cut short; a telegram waits for its own acknowledgement; callbacks off the receive thread; commands parse their numbers without throwing
- **1.1.0** IsHardwareAvailable searches for a gateway (once, up to 800 ms) instead of answering yes; recvfrom / sendto results are auto (MSVC has no POSIX size type); its progress lines go to stderr, not into an application's output
- **1.0.0**
