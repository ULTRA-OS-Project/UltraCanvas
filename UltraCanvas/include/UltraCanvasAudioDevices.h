// include/UltraCanvasAudioDevices.h
// Audio device enumeration and microphone permission helpers
// Version: 0.3.0 - CanCaptureSystemOutput
// Version: 0.2.0 - AudioDeviceInfo::id is the system's own name for the device, the same after a restart,
//                  and a stream opens the device its deviceId names (it opened the default whatever it said)
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASAUDIODEVICES_H
#define ULTRACANVASAUDIODEVICES_H

#include <string>
#include <vector>
#include <functional>

namespace UltraCanvas {

// ===== DEVICE DESCRIPTOR =====
struct AudioDeviceInfo {
    // "in:" or "out:", then what the system's sound API calls the device
    // (a PulseAudio source or sink, a WASAPI endpoint, a Core Audio UID):
    // the same after a restart and whatever else is plugged in, so it can
    // be kept in a settings file. Hand it to AudioCaptureConfig::deviceId,
    // AudioPlaybackConfig::deviceId or UltraCanvasAudioPlayer::
    // SetOutputDevice; a device that is not there (any more) opens nothing -
    // "" opens the system's default.
    std::string id;
    std::string name;                        // Human-readable label
    bool isDefault = false;
    bool isInput = false;                    // true = capture, false = playback
    int maxChannels = 2;
    std::vector<int> supportedSampleRates;
};

// ===== MICROPHONE PERMISSION =====
enum class MicrophonePermission {
    Undetermined,    // Not yet requested (macOS/Windows initial state)
    Granted,
    Denied,
    Restricted       // OS policy forbids (e.g. parental controls)
};

// ===== DEVICE & PERMISSION API =====
class UltraCanvasAudioDevices {
public:
    // Enumeration
    static std::vector<AudioDeviceInfo> ListInputDevices();
    static std::vector<AudioDeviceInfo> ListOutputDevices();
    static AudioDeviceInfo GetDefaultInputDevice();
    static AudioDeviceInfo GetDefaultOutputDevice();

    // Microphone permission (no-op on Linux, real on macOS / Windows / WASM)
    static MicrophonePermission GetMicrophonePermission();
    static void RequestMicrophonePermission(std::function<void(bool granted)> callback);

    // Whether a recorder can take what the computer plays
    // (AudioCaptureSource::SystemOutput): WASAPI on Windows, PulseAudio and
    // PipeWire's PulseAudio service on Linux. False on macOS, and without a
    // sound server.
    static bool CanCaptureSystemOutput();

    // Backend reflection
    static std::string GetBackendName();    // "miniaudio", "pulse", "wasapi", "coreaudio", ...
    static bool IsAvailable();              // false if compiled without audio support
};

} // namespace UltraCanvas

#endif // ULTRACANVASAUDIODEVICES_H
