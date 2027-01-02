// Apps/UltraSnip/ui/UltraSnipSound.cpp
// See the header.
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraSnipSound.h"

#include "UltraCanvasAudioDevices.h"
#include "UltraCanvasAudioRecorder.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace UltraCanvas;

namespace UltraSnip {

namespace {
enum Source { kComputer = 0, kMicrophone = 1 };

int64_t ToFrames(double seconds) {
    return static_cast<int64_t>(std::llround(seconds * SoundMixer::kSampleRate));
}
double ToSeconds(int64_t frames) {
    return static_cast<double>(frames) / SoundMixer::kSampleRate;
}
} // namespace

// ===== THE MIXER =====

void SoundMixer::Add(int source, const float* samples, size_t frames, double arrived) {
    if (source < 0 || source >= static_cast<int>(sources_.size()) || !samples || frames == 0) return;
    Source& s = sources_[static_cast<size_t>(source)];
    const int64_t due = ToFrames(arrived) - static_cast<int64_t>(frames);
    s.lastHeard = arrived;

    // Where the chunk goes: right after the last one, unless the source
    // paused or has run off the clock. A busy system delivers late and then
    // several chunks at once, so a delay counts only once every chunk of a
    // second has had it.
    const double lag = s.next < 0 ? 0.0 : ToSeconds(due - s.next);
    if (s.next < 0 || lag > kPauseSeconds || lag < -kDriftSeconds) {
        s.next = due;
        s.lag = 0.0;
        s.lagFrom = arrived;
    } else {
        s.lag = s.lagFrom == arrived ? lag : std::min(s.lag, lag);
        if (arrived - s.lagFrom >= 1.0) {
            if (s.lag > kDriftSeconds) s.next += ToFrames(s.lag);
            s.lag = lag;
            s.lagFrom = arrived;
        }
    }

    int64_t at = s.next;
    s.next += static_cast<int64_t>(frames);
    // Left out: what belongs to a time that is in the file already, and, set
    // back to the clock, what would lie over the source's own last chunks
    const int64_t free = std::max(taken_, s.written);
    if (at < free) {
        const int64_t late = std::min<int64_t>(free - at, static_cast<int64_t>(frames));
        samples += late * kChannels;
        frames -= static_cast<size_t>(late);
        at += late;
        if (frames == 0) return;
    }
    const size_t from = static_cast<size_t>(at - taken_) * kChannels;
    const size_t count = frames * kChannels;
    if (mixed_.size() < from + count) mixed_.resize(from + count, 0.0f);
    for (size_t i = 0; i < count; ++i) mixed_[from + i] += samples[i];
    s.written = at + static_cast<int64_t>(frames);
}

bool SoundMixer::Take(double until, std::vector<float>& out, double& at) {
    out.clear();
    const int64_t end = ToFrames(until);
    if (end <= taken_) return false;
    at = ToSeconds(taken_);
    const size_t count = static_cast<size_t>(end - taken_) * kChannels;
    const size_t there = std::min(count, mixed_.size());
    out.assign(mixed_.begin(), mixed_.begin() + static_cast<std::ptrdiff_t>(there));
    out.resize(count, 0.0f);
    for (float& sample : out) sample = std::clamp(sample, -1.0f, 1.0f);
    mixed_.erase(mixed_.begin(), mixed_.begin() + static_cast<std::ptrdiff_t>(there));
    taken_ = end;
    return true;
}

void SoundMixer::Restart(int source) {
    if (source >= 0 && source < static_cast<int>(sources_.size())) sources_[static_cast<size_t>(source)].next = -1;
}

double SoundMixer::LastHeard(int source) const {
    if (source < 0 || source >= static_cast<int>(sources_.size())) return -1.0;
    return sources_[static_cast<size_t>(source)].lastHeard;
}

// ===== THE DEVICES =====

UltraSnipSound::UltraSnipSound() = default;

UltraSnipSound::~UltraSnipSound() {
    Close();
}

bool UltraSnipSound::CanRecord() {
    return UltraCanvasAudioDevices::IsAvailable();
}

bool UltraSnipSound::CanRecordComputer() {
    return CanRecord() && UltraCanvasAudioDevices::CanCaptureSystemOutput();
}

bool UltraSnipSound::StartSource(int source, std::string& error) {
    auto& recorder = source == kComputer ? computer_ : microphone_;
    AudioCaptureConfig config;
    config.source = source == kComputer ? AudioCaptureSource::SystemOutput : AudioCaptureSource::Microphone;
    config.sampleRate = SoundMixer::kSampleRate;
    config.channels = SoundMixer::kChannels;      // a mono microphone is on both sides
    config.sampleType = AudioSampleType::PCM_F32;
    config.mode = AudioCaptureMode::Live;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        mixer_.Restart(source);
    }
    recorder = std::make_unique<UltraCanvasAudioRecorder>(config);
    recorder->onLiveFrame = [this, source](const AudioLiveFrame& frame) {
        const double now = clock_ ? clock_() : -1.0;
        if (now < 0.0) return;
        std::lock_guard<std::mutex> lock(mutex_);
        mixer_.Add(source, frame.samples, frame.frameCount, now);
    };
    if (recorder->Open() && recorder->Start()) return true;
    error = recorder->GetLastError();
    recorder.reset();
    return false;
}

bool UltraSnipSound::Open(bool computer, bool microphone, std::function<double()> clock, std::string* error) {
    Close();
    clock_ = std::move(clock);
    mixer_ = SoundMixer(2);
    computerMissing_ = false;
    microphoneSince_ = 0.0;
    std::string reason;
    if (microphone && !StartMicrophone(reason)) {
        if (error) *error = reason + " " + Tr("To record without it, switch Microphone off in Settings > Videos > Recording.");
        return false;
    }
    if (computer) computerMissing_ = !CanRecordComputer() || !StartSource(kComputer, reason);
    return true;
}

bool UltraSnipSound::StartMicrophone(std::string& reason) {
    const DesktopAudioInput input = UltraCanvasDesktopShell::ReadAudioInput();
    // available is false too where the system does not say: then the
    // recorder itself finds out
    if (input.count == 0) reason = Tr("No microphone is connected.");
    else if (input.available && input.muted) reason = Tr("The microphone is switched off for every program.");
    else if (!StartSource(kMicrophone, reason)) reason = TrF("The microphone could not be opened ({0}).", reason);
    return microphone_ != nullptr;
}

bool UltraSnipSound::SwitchComputer(bool on, std::string* error) {
    if (on == ComputerOn()) return true;
    computerMissing_ = false;
    if (!on) {
        computer_->Close();
        computer_.reset();
        return true;
    }
    std::string reason;
    if (StartSource(kComputer, reason)) return true;
    if (error) *error = TrF("The computer's sound could not be opened ({0}).", reason);
    return false;
}

bool UltraSnipSound::SwitchMicrophone(bool on, double now, std::string* error) {
    if (on == MicrophoneOn()) return true;
    if (!on) {
        microphone_->Close();
        microphone_.reset();
        return true;
    }
    std::string reason;
    if (!StartMicrophone(reason)) {
        if (error) *error = reason;
        return false;
    }
    microphoneSince_ = now;
    return true;
}

void UltraSnipSound::Close() {
    // Closing a recorder stops its device and waits for its thread
    if (computer_) computer_->Close();
    if (microphone_) microphone_->Close();
    computer_.reset();
    microphone_.reset();
}

bool UltraSnipSound::Take(double until, std::vector<float>& out, double& at) {
    std::lock_guard<std::mutex> lock(mutex_);
    return mixer_.Take(until, out, at);
}

double UltraSnipSound::MicrophoneStoppedAt(double end) {
    if (!microphone_) return -1.0;
    std::lock_guard<std::mutex> lock(mutex_);
    const double last = std::max(microphoneSince_, mixer_.LastHeard(kMicrophone));
    return end - last > 2.0 ? last : -1.0;
}

} // namespace UltraSnip
