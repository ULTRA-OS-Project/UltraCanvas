# UltraCanvas/Plugins/UltraNet/ssh/SshPlugin.cpp

- **0.3.0** (2026-10-24) through the proxy setting: the connection is made through it by UltraNet (SOCKS or an HTTP CONNECT tunnel) and handed to libssh
- **0.2.0** host keys checked (known_hosts or a pinned fingerprint); ISshTunnelPlugin: local port forwarding
- **0.1.2** every entry point is guarded (UltraNetPluginGuard.h): an exception becomes a PluginError result or an invalid handle, never ends the process
- **0.1.1**
