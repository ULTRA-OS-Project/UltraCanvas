- **`UltraCanvasWireless`: the reasons a call fails with are translated.**
  Every `error` a Wi-Fi or Bluetooth call answers with, a status' `error`
  and a Bluetooth device's `kind` were English text put together with `+`,
  shown to the person as they were - English in every language. They now go
  through `Tr` / `TrF` (98 texts in the standard catalogue,
  `media/locale/<language>/Standard.json`, translated in all 30 languages),
  with the network's name, the device's address and the system's own message
  as placeholders ("Could not join {0} - is the password right?"), in the
  shared half (`core/UltraCanvasWireless.cpp`) and the Linux, Windows and
  macOS backends. What NetworkManager, BlueZ, Windows or macOS said itself
  stays in the system's words.
  - "Wi-Fi / Bluetooth could not be switched on / off" are four whole
    sentences instead of one glued from halves.
  - The backends no longer tell "no adapter" from "no answer" by comparing
    the message text (which a translation would have broken) but by a flag
    (`FindWifiDevice`, `ReadTree`, `OpenWlan`).
  - "This build has no Wi-Fi / Bluetooth support" no longer names the header
    that was missing at build time.
