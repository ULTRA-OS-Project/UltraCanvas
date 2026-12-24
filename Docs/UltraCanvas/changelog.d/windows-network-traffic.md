- **Windows: the bytes the network received and sent are read.**
  `NetworkInterfaceInfo::bytesReceived` and `bytesSent`, and with them
  `DesktopDeviceActivity`'s totals, were always 0 there, so whoever showed a
  rate showed none. They come from each adapter's 64-bit counters
  (`GetIfEntry2`) now, as Linux and macOS already had theirs.
  - `UltraCanvasHardwareInfo::RefreshSensors` reads them again on Windows,
    and with them whether an adapter is connected.
