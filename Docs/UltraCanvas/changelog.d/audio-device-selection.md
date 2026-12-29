- **Audio: a stream opens the device it names.** The miniaudio backend read
  no stream's `deviceId`: `AudioCaptureConfig::deviceId`,
  `AudioPlaybackConfig::deviceId` and
  `UltraCanvasAudioPlayer::SetOutputDevice` were kept and never used, so
  every player, recorder and call opened the system's default device
  whatever was asked for. A stream now opens the device named, and one that
  is not there (any more) opens nothing - `""` opens the default, as before.
  `AudioDeviceInfo::id` is no longer the device's place in the list
  (`"in:2"`, another device after anything was plugged in) but what the
  system's own sound API calls it, behind `in:` / `out:` - a PulseAudio
  source or sink, a WASAPI endpoint, a Core Audio UID, an ALSA device - so
  it is the same after a restart and can be kept in a settings file.
- **UltraRTC: the devices an application chose for its calls** (API 0.3.0).
  `UltraRtc_SetPreferredDevices({microphone, speaker, camera})` sets what
  `UltraRtc_StartMicrophone`, `UltraRtc_StartPlayback` and
  `UltraRtc_StartCamera` open when their `deviceId` is `""` - the system's
  default for a field left empty, and where the chosen device will not open
  (unplugged since it was chosen): a call with the wrong microphone is
  heard, one with none is not. A device in use that was started with `""`
  moves to the new choice at once, so a call in progress goes on with it.
  `UltraRtc_GetPreferredDevices` reads the choice back. Kept before
  `UltraRtc_Initialize`, across `UltraRtc_Shutdown`, and in a build without
  an engine. ChatCube's *Settings > Calls and sounds > Devices* is built on
  it.
