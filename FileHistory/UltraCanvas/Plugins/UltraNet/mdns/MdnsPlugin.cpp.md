# UltraCanvas/Plugins/UltraNet/mdns/MdnsPlugin.cpp

- **0.4.0** (2026-10-21) IServiceDiscoveryPlugin::Advertise / StopAdvertising (Avahi entry group, Bonjour DNSServiceRegister, DnsServiceRegister)
- **0.3.2** every entry point is guarded (UltraNetPluginGuard.h): an exception becomes a PluginError result or an invalid handle, never ends the process
- **0.3.1**
