// Apps/ChatCube/ui/ChatCubeCallDevices.h
// The microphone, speaker and camera ChatCube uses: which ones there are,
// which the person chose, and trying them before a call.
//
//   for (const DeviceEntry& d : ListMicrophones()) ...       // the dropdown
//   auto moved = ApplyCallDevices(settings.devices);          // the calls use them from now on
//   std::string note = DeviceMoveNote(moved);                 // what a call going on made of it, "" when all is well
//
//   MicrophoneTest test(onUI);                                // the echo test
//   test.onProgress = [](const MicrophoneTest::Progress& p) { ... };
//   test.Start(devices.microphone, devices.speaker);          // records five seconds, then plays them back
//
//   CameraPreview preview;                                    // the camera's picture
//   preview.Start(devices.camera, [tile](const uint8_t* rgba, int w, int h) { tile->PushFrame(rgba, w, h); }, error);
//
// A choice is kept as the device's id and its name. The id is what the
// system's sound API calls the device, the same after a restart; where the
// system gives the device another id (ALSA numbers its cards as they come),
// the name finds it again: in the lists (FindDevice), for the tests here
// (ResolveDevice), and for a call (UltraRTC, given both). A device that is not there at all
// - unplugged - leaves the choice as it is and the system's default in use:
// plugged in again, it is the chosen one again.
//
// Version: 0.3.0 - SilentCallDevices: the microphone or speaker of a call that was unplugged
// Version: 0.2.0 - ResolveDevice; the calls get the devices' names with their ids, the tests a DeviceChoice;
//                  ApplyCallDevices answers what became of a call's devices, DeviceMoveNote says it
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraRTC/UltraRTCTypes.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
class UltraCanvasVideoRecorder;
}

namespace ChatCube {

// One device the person chose; id "" = the system's default.
struct DeviceChoice {
    std::string id;
    std::string name;       // as it was listed when chosen, shown while it is unplugged

    bool IsDefault() const { return id.empty(); }
    bool operator==(const DeviceChoice& other) const { return id == other.id && name == other.name; }
    bool operator!=(const DeviceChoice& other) const { return !(*this == other); }
};

// The devices of Settings > Calls and sounds > Devices.
struct CallDevices {
    DeviceChoice microphone;
    DeviceChoice speaker;       // the other side's voice
    DeviceChoice ringer;        // the ring and ChatCube's other sounds
    DeviceChoice camera;

    bool operator==(const CallDevices& other) const {
        return microphone == other.microphone && speaker == other.speaker && ringer == other.ringer &&
               camera == other.camera;
    }
};

// A device there is now.
struct DeviceEntry {
    std::string id;
    std::string name;
    bool        isDefault = false;      // the one the system uses when none is chosen
};

std::vector<DeviceEntry> ListMicrophones();
std::vector<DeviceEntry> ListSpeakers();
std::vector<DeviceEntry> ListCameras();

// Where a choice is in `list`: the entry with its id, else the one with its
// name (the id changed), else -1 - the default, or a device not there now.
int FindDevice(const DeviceChoice& choice, const std::vector<DeviceEntry>& list);

// The id to open for a choice: the one its device has in `list`, the kept
// one when it is not there (it will not open), "" for the default.
std::string ResolveDevice(const DeviceChoice& choice, const std::vector<DeviceEntry>& list);

// Hands the microphone, speaker and camera to the calls
// (UltraRtc_SetPreferredDevices): used by the next call, and by one going
// on - the answer says what became of its devices.
UltraRtcDevicesMoved ApplyCallDevices(const CallDevices& devices);

// What the person is told of it: which device would not open, and what the
// call uses instead. "" when nothing went wrong.
std::string DeviceMoveNote(const UltraRtcDevicesMoved& moved);

// Which of a call's devices went silent while it goes on: a headset that was
// unplugged (UltraRtc_GetSilentDevices). ApplyCallDevices opens them again,
// or the system's own where they are still gone.
UltraRtcSilentDevices SilentCallDevices();

// The echo test: what the microphone hears for a few seconds, then played
// back on the speaker - through the same framework classes a call uses, so
// what works here works in a call. Runs on a thread of its own.
class MicrophoneTest {
public:
    enum class Phase {
        Idle,           // not running
        Recording,      // speak now
        Playing,        // listen
        Done,           // played to its end
        Failed          // a device would not open: `error` says which
    };
    struct Progress {
        Phase       phase = Phase::Idle;
        float       level = 0.0f;       // Recording: how loud the microphone is now, 0..1
        float       loudest = 0.0f;     // the loudest it was in this test, 0..1
        float       done = 0.0f;        // how far the phase is, 0..1
        bool        noMicrophone = false;   // Failed: the microphone (else the speaker)
        std::string error;              // Failed: the device's own words, may be empty
    };
    static constexpr double kRecordSeconds = 5.0;
    // Quieter than this at its loudest, the microphone heard nothing.
    static constexpr float kSilence = 0.02f;

    // onUI: runs a function on the UI thread.
    explicit MicrophoneTest(std::function<void(std::function<void()>)> onUI);
    ~MicrophoneTest();
    MicrophoneTest(const MicrophoneTest&) = delete;
    MicrophoneTest& operator=(const MicrophoneTest&) = delete;

    // Starts over when one is running.
    void Start(const DeviceChoice& microphone, const DeviceChoice& speaker);
    // Ends it; onProgress gets Idle.
    void Stop();
    bool IsRunning() const { return running_.load(); }

    // On the UI thread, about fifteen times a second while it runs.
    std::function<void(const Progress&)> onProgress;

private:
    void Run(DeviceChoice microphone, DeviceChoice speaker, std::shared_ptr<std::atomic<bool>> cancel);
    void Report(const Progress& progress, const std::shared_ptr<std::atomic<bool>>& cancel);

    std::function<void(std::function<void()>)> onUI_;
    std::thread thread_;
    std::shared_ptr<std::atomic<bool>> cancel_;     // the running test's
    std::atomic<bool> running_{false};
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

// The camera's picture, for the Settings window: RGBA frames on the capture
// thread, as a call's self view gets them.
class CameraPreview {
public:
    using FrameCallback = std::function<void(const uint8_t* rgba, int width, int height)>;

    CameraPreview();
    ~CameraPreview();
    CameraPreview(const CameraPreview&) = delete;
    CameraPreview& operator=(const CameraPreview&) = delete;

    // False and `error` when the camera will not open (in use by a call, not
    // allowed, none there).
    bool Start(const DeviceChoice& camera, FrameCallback onFrame, std::string& error);
    void Stop();
    bool IsRunning() const { return running_; }

private:
    std::unique_ptr<UltraCanvas::UltraCanvasVideoRecorder> recorder_;
    std::vector<uint8_t> rgba_;         // the capture thread's
    bool running_ = false;
};

} // namespace ChatCube
