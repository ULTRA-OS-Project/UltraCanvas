- **`UltraCanvasWireless`: the reasons a call fails with are translated.**
  Every `error` a Wi-Fi or Bluetooth call answers with, a status' `error`
  and a Bluetooth device's `kind` were English text put together with `+`,
  shown to the person as they were - English in every language. They now go
  through `Tr` / `TrF` (99 texts in the standard catalogue,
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
  - "The system bus is not reachable" (`UltraCanvasLinuxSystemBus.h`), which
    stands inside those sentences when NetworkManager, BlueZ or UDisks cannot
    be asked at all, is translated too; only GLib's own message after it is
    not.
  - Where a language has one word for joining a network and connecting a
    device (German, Greek, Spanish, Hungarian, Italian, Japanese, Korean,
    Norwegian, Dutch, both Portuguese, Swedish, Vietnamese), the Wi-Fi
    sentences name the network ("... mit dem Netzwerk {0} ..."), so they do
    not read like the Bluetooth ones.
