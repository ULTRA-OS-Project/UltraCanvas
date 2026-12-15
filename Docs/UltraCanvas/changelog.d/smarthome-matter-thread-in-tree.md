- **SmartHome: Matter is built by default, with no third party.** The Matter
  backend no longer links connectedhomeip. `SmartHome/protocols/Matter/stack/`
  is a controller written from the specification: setup codes (manual and
  QR), PASE with SPAKE2+, CASE, message framing with retransmission, the
  Interaction Model (read, subscribe, invoke, timed invoke, write) and
  commissioning over the home's IP network with device attestation. Its
  crypto (SHA-256, HKDF, PBKDF2, AES-CCM, P-256) is in-tree too, so mbedTLS
  is gone from the dependency list. It adds devices already on the network
  or shared from another Matter app (not ones that still need Bluetooth
  set-up), keeps a subscription to each so changes show at once, opens a
  pairing window to share a device onwards, and keeps its fabric in
  `matter-fabric.bin` (owner-only). `ULTRACANVAS_SMARTHOME_MATTER` is now ON.
  Tested end to end against matter.js; no real device has been tried yet.
- **SmartHome: Matter devices are device objects.** `GetDevice()` on the
  Matter backend returns an `ISmartLight`, `ISmartSwitch`, `ISmartBlind`,
  `ISmartThermostat`, `ISmartLock` or `ISmartSensor`, one per node, or one
  per device behind a bridge.
- **SmartHome: Thread is built by default, with no third party.** The Thread
  backend no longer hosts an OpenThread radio: it finds the home's Thread
  border routers over mDNS and shows each with its network, and Thread
  devices are added through Matter. `ULTRACANVAS_SMARTHOME_THREAD` is now ON
  and OpenThread is gone from the dependency list.
- **SmartHome: an mDNS / DNS-SD querier for the backends**
  (`SmartHome/protocols/Shared/SmartHomeMdns`), IPv6 and IPv4, as the
  framework's mDNS plug-in resolves IPv4 only.
- **SmartHome: `SmartHomeMatterCrypto` and `SmartHomeMatterStack`** replace
  `SmartHomeMatterLink`; `SmartHomeMdns` and `SmartHomeThreadBorderRouter`
  replace `SmartHomeThreadLink`.
