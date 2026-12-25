- **The System monitor widget shows the network's speed on Windows.** Its
  network line stayed at 0 B/s in both directions whatever was downloaded.
- **With a VPN on, the network's speed is no longer shown twice as high.**
  The same data passes through the VPN and through the network card under it,
  and the System monitor widget added both up. It counts the real network
  cards now, on every system; a bridge, a virtual machine's switch or a
  container's network is not counted on top either.
- **The network's speed is measured over the time that passed.** It was
  worked out for two seconds, but reading the devices takes time as well, so
  the speed shown was too high the longer that took.
