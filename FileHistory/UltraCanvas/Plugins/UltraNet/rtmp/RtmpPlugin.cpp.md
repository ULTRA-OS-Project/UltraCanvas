# UltraCanvas/Plugins/UltraNet/rtmp/RtmpPlugin.cpp

- **0.2.0** (2026-11-10) an RTMP client of its own for rtmp://, through the proxy setting; libcurl only for the other schemes where it has RTMP
- **0.1.2** every entry point is guarded (UltraNetPluginGuard.h): an exception becomes a PluginError result or an invalid handle, never ends the process
- **0.1.1**
