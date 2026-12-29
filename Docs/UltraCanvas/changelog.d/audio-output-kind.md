- **`UltraCanvasDesktopShell::ReadAudioOutput` says what the sound is played
  through.** `DesktopAudioOutput::headphones` is true for headphones, a headset
  or earphones, `bluetooth` for an output connected by Bluetooth: from the
  active port, the form factor and the bus on Linux (PulseAudio and PipeWire),
  the endpoint's form factor and the sound card behind it on Windows, and the
  device's name where they do not say headphones.
