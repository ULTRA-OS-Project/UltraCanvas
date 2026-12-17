- **SmartHome: the KNX and Zigbee backends are in the standard build.**
  `ULTRACANVAS_SMARTHOME_KNX` and `ULTRACANVAS_SMARTHOME_ZIGBEE` are now ON
  by default; neither needs a third party (KNXnet/IP is plain sockets, ASH and
  EZSP are in-tree). Matter, Thread and Z-Wave stay OFF until their SDKs are
  vendored. An existing build directory keeps the OFF it cached: configure it
  with `-DULTRACANVAS_SMARTHOME_KNX=ON -DULTRACANVAS_SMARTHOME_ZIGBEE=ON` or
  start a fresh one.
- **KNX: hardware is "available" only when a gateway answers.**
  `KNXProtocol::IsHardwareAvailable()` said yes always, since a socket can
  always be opened, so an application that enables what is available took
  every machine for a KNX home, with no gateway anywhere. It now sends one
  KNXnet/IP search (multicast and broadcast, at most 800 ms, ending at the
  first answer), keeps the answer, and tunnels to the gateway that replied; a
  gateway set by hand (`SetGateway`, `SelectAdapter`, `Configure`) counts
  without a search.
- **KNX builds with MSVC**, which has no `ssize_t`: the `sendto` / `recvfrom`
  results are `auto`. Its progress lines (`[KNX] Initialized`, ...) go to
  stderr, not into an application's own output.
