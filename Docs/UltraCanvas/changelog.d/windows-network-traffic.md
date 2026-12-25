- **Windows: the bytes the network received and sent are read.**
  `NetworkInterfaceInfo::bytesReceived` and `bytesSent`, and with them
  `DesktopDeviceActivity`'s totals, were always 0 there, so whoever showed a
  rate showed none. They come from each adapter's 64-bit counters
  (`GetIfEntry2`) now, as Linux and macOS already had theirs.
  - `UltraCanvasHardwareInfo::RefreshSensors` reads them again on Windows,
    and with them whether an adapter is connected.
- **What went over the network is counted once.** `DesktopDeviceActivity`'s
  `bytesReceived` and `bytesSent` summed every adapter, so with a VPN on, the
  same bytes were in them twice: through the VPN and through the network card
  under it. They are the hardware adapters' totals now, on every system.
  - New: `UltraCanvasHardwareInfo::ListNetworkTraffic` lists every adapter's
    totals and says which are hardware (`NetworkAdapterTraffic::hardware`),
    `TotalNetworkTraffic` is their sum with each byte in it once.
