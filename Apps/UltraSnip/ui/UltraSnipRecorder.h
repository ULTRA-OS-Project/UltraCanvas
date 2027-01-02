// Apps/UltraSnip/ui/UltraSnipRecorder.h
// The screen recording: a thread that captures one rectangle of the screen
// at the chosen rate (UltraCanvasDesktopShell::CaptureScreenArea) and hands
// each frame, with the moment it was taken, to VideoFX's frame recorder,
// which encodes it into the file as it comes, with the sound of the computer
// and the microphone (UltraSnipSound) where they are asked for. Pause stops
// the clock as well as the capture, so the recording holds no still stretch;
// Stop finishes the file.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasCommonTypes.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace VideoFX { class VideoFXFrameRecorder; }

namespace UltraSnip {

class UltraSnipSound;

class UltraSnipRecorder {
public:
    struct Options {
        int frameRate = 20;          // 5..60
        bool pointer = true;         // the mouse pointer in the picture, where the system can draw it
        bool computerSound = false;  // what the computer plays
        bool microphone = false;
    };

    UltraSnipRecorder();
    ~UltraSnipRecorder();                    // stops a running recording

    // Why a recording cannot start on this build: "" when it can
    static std::string UnavailableReason();

    // Starts recording `area` (screen pixels) into `path`; the file's folder
    // is created. False with the reason - also when the microphone was asked
    // for and is not there or switched off.
    bool Start(const UltraCanvas::Rect2Di& area, const std::string& path, const Options& options,
               std::string* error = nullptr);
    void Pause();
    void Resume();
    // Ends the capture, finishes the file; false with the reason when the
    // file could not be completed (it may still be partly playable).
    bool Stop(std::string* error = nullptr);

    // The computer's sound and the microphone, on or off while the recording
    // runs (or is paused), where CanSwitchSound. False with the reason when a
    // source cannot be opened; the recording goes on without it.
    bool CanSwitchSound() const { return sound_ != nullptr; }
    bool SwitchComputerSound(bool on, std::string* error = nullptr);
    bool SwitchMicrophone(bool on, std::string* error = nullptr);
    bool ComputerSoundOn() const;
    bool MicrophoneOn() const;

    bool IsRecording() const { return running_.load(); }
    bool IsPaused() const { return paused_.load(); }
    // Seconds of recording made so far (pauses left out)
    double ElapsedSeconds() const;
    int64_t FrameCount() const { return frames_.load(); }
    const std::string& Path() const { return path_; }
    const UltraCanvas::Rect2Di& Area() const { return area_; }
    // What of the sound asked for is not in the recording, for the user to
    // read after Stop; "" when it is complete.
    const std::string& SoundNote() const { return soundNote_; }

    // The capture or the encoder failed mid-way: called on the capture
    // thread with the reason; the recording has stopped itself (Stop still
    // finishes the file).
    std::function<void(const std::string&)> onFailed;

private:
    void Run();
    // The mixed sound up to `until` into the file; false when that failed
    bool PushSound(double until);
    // The time a sound heard now has in the recording; negative while paused
    double SoundClock() const;

    std::unique_ptr<VideoFX::VideoFXFrameRecorder> recorder_;
    std::unique_ptr<UltraSnipSound> sound_;      // null: the file has no sound track
    std::vector<float> soundChunk_;
    std::string soundNote_;
    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> paused_{false};
    std::atomic<int64_t> frames_{0};
    UltraCanvas::Rect2Di area_;
    std::string path_;
    int frameRate_ = 20;
    bool pointer_ = true;

    // The recording clock: active time only
    mutable std::mutex clockMutex_;
    double recordedBeforePause_ = 0.0;
    std::chrono::steady_clock::time_point activeSince_;
    bool clockRunning_ = false;
    std::string failure_;
};

} // namespace UltraSnip
