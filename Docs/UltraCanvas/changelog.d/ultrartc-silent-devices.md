- **UltraRTC: `UltraRtc_GetSilentDevices` tells of a headset unplugged during
  a call** (API 0.5.0). No error says that a microphone or speaker in use is
  gone; the call answers it now from the sound that stopped, two seconds after
  the last: `UltraRtcSilentDevices` for the microphone and the speaker, cheap
  enough to ask once a second.
