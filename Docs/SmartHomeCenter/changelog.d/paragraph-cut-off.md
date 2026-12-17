- **Texts that wrap no longer lose their last line.** A paragraph was given
  a fixed height of its line count times a line that was too short, so on the
  first-run card "No radio adapter was found…" and the note under *Where is
  the home?* stopped halfway through their last line. A paragraph is now as
  tall as its wrapped text, on the first-run steps, the device and scene
  pages and Settings alike.
- **The first-run card grows with its step.** It was a fixed 640 × 520, so a
  step whose texts took more room than that (now that they are as tall as
  they need) would have spilled out of it. It keeps 520 as its least height,
  so the buttons do not jump between short steps, and grows when a step
  needs more.
- **Zigbee and KNX are part of SmartHome Center.** The radio list on the
  first run and in Settings said "Not in this build" for every protocol: the
  backends were left out of the build. Zigbee (through a USB stick) and KNX
  (through an IP gateway) are in now and read "No adapter found" until a stick
  is plugged in or a gateway answers on the network, then "On" - and the home
  is then the real one, not the demo. Matter, Thread and Z-Wave still read
  "Not in this build". A start with no gateway on the network takes up to
  0.8 s longer, the time the gateway search waits for an answer.
