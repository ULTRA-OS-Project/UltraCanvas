- **UltraRTC: a preferred device is found by its name, and a change answers
  what came of it** (API 0.4.0). `UltraRtcDevices` has `microphoneName`,
  `speakerName` and `cameraName` beside the ids: a device that is not there
  under its id - ALSA numbers its cards, and Linux its cameras, as they come -
  is looked for by the name it is listed with before the system's default is
  used. `UltraRtc_SetPreferredDevices` returns `UltraRtcDevicesMoved`: for the
  microphone, the speaker and the camera whether the one in use moved, fell
  back to the default, was kept because neither opened, or was lost. A track
  whose Start call failed, or that lost its device, is given one at the next
  choice, or when the same one is set again and is there by now - so is one
  whose device went silent because it was unplugged; it was forgotten, and
  stayed without for the rest of the call.
