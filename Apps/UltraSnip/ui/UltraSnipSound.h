// Apps/UltraSnip/ui/UltraSnipSound.h
// The sound of a screen recording: what the computer plays and the
// microphone, each through the framework's recorder
// (UltraCanvasAudioRecorder), laid on one another along the recording's
// clock and handed over as one stereo track, a stretch at a time. The
// devices deliver on threads of their own; the recording's thread takes the
// mixed stretches (Take) and pushes them into the video file.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace UltraCanvas { class UltraCanvasAudioRecorder; }

namespace UltraSnip {

// Lays the chunks of several sources along one timeline. No device and no
// clock of its own: every call says what time it is. Not thread safe.
class SoundMixer {
public:
    static constexpr int kSampleRate = 48000;
    static constexpr int kChannels = 2;
    // A chunk this much later than where its source left off is a pause of
    // the source (Windows delivers nothing while nothing plays); a shorter
    // delay is the system being busy, and the chunk joins on to the last
    static constexpr double kPauseSeconds = 0.25;
    // How far a source may run off the clock before it is set right again:
    // two sound cards never count quite as fast as each other
    static constexpr double kDriftSeconds = 0.06;

    explicit SoundMixer(int sources) : sources_(static_cast<size_t>(sources)) {}

    // `frames` frames of interleaved stereo, the last of them heard at
    // `arrived` (seconds of recording)
    void Add(int source, const float* samples, size_t frames, double arrived);
    // The mixed sound up to `until`, silence where no source had any; `at`
    // is the first frame's time. False when that is taken already.
    bool Take(double until, std::vector<float>& out, double& at);
    // The source was opened anew: its next chunk belongs where it is heard,
    // however short the break was
    void Restart(int source);
    // When the source delivered last, in seconds of recording; negative: never
    double LastHeard(int source) const;

private:
    struct Source {
        int64_t next = -1;          // where its next chunk belongs; -1: nothing yet
        int64_t written = 0;        // up to where it is in the mix: never laid over itself
        double lag = 0.0;           // the smallest delay since lagFrom
        double lagFrom = 0.0;
        double lastHeard = -1.0;
    };
    std::vector<Source> sources_;
    std::vector<float> mixed_;      // from frame taken_ on
    int64_t taken_ = 0;
};

class UltraSnipSound {
public:
    UltraSnipSound();
    ~UltraSnipSound();
    UltraSnipSound(const UltraSnipSound&) = delete;
    UltraSnipSound& operator=(const UltraSnipSound&) = delete;

    // Whether this system lets the computer's own sound be recorded, and
    // whether sound can be recorded at all
    static bool CanRecordComputer();
    static bool CanRecord();

    // Starts the sources asked for. `clock` gives the seconds of recording
    // made so far and is called on the devices' threads; negative while
    // nothing is recorded (paused, not begun), when the sound is dropped.
    // False with the reason when the microphone was asked for and is not
    // there or switched off: a voice that is missing is found out too late.
    // The computer's sound missing is no failure - ComputerMissing says so.
    bool Open(bool computer, bool microphone, std::function<double()> clock, std::string* error);
    void Close();                   // idempotent; after it no callback runs

    // One source on or off while the recording runs, at `now` seconds of it.
    // Off closes the device, so the system no longer shows it as listening.
    // False with the reason when it cannot be opened; it is off then.
    bool SwitchComputer(bool on, std::string* error);
    bool SwitchMicrophone(bool on, double now, std::string* error);
    bool ComputerOn() const { return computer_ != nullptr; }
    bool MicrophoneOn() const { return microphone_ != nullptr; }
    // The computer's sound was asked for and is not there
    bool ComputerMissing() const { return computerMissing_; }

    // The mixed sound up to `until`; see SoundMixer. Call it for a moment a
    // little in the past (kReserveSeconds), so a chunk on its way is in it.
    static constexpr double kReserveSeconds = 0.3;
    bool Take(double until, std::vector<float>& out, double& at);

    // The seconds of recording at which the microphone stopped delivering
    // (unplugged), for a recording that ended at `end`; negative when it
    // ran to the end or was not asked for
    double MicrophoneStoppedAt(double end);

private:
    bool StartSource(int source, std::string& error);
    bool StartMicrophone(std::string& reason);

    std::function<double()> clock_;
    std::mutex mutex_;              // mixer_, between the devices and the recording
    SoundMixer mixer_{2};
    std::unique_ptr<UltraCanvas::UltraCanvasAudioRecorder> computer_;
    std::unique_ptr<UltraCanvas::UltraCanvasAudioRecorder> microphone_;
    bool computerMissing_ = false;
    double microphoneSince_ = 0.0;  // when it was switched on, in seconds of recording
};

} // namespace UltraSnip
