# UltraCanvas/libspecific/Audio/AudioBackendMiniaudio.cpp

- **0.5.1** (2027-01-02) an input stream of what the computer plays (AudioStreamConfig::systemOutput): WASAPI's loopback, the default output's monitor source on PulseAudio and PipeWire
- **0.5.0** (2026-12-27) a stream opens the device its deviceId names (it was read by nobody: every stream opened the system's default); a device's id is what the system's sound API calls it, the same after a restart or another device plugged in (it was the place in the list)
- **0.4.0** MP3 decoded as it comes in (OpenStreamDecoder)
- **0.3.0** iOS: the audio session per stream, iOS's microphone permission
- **0.2.0**
