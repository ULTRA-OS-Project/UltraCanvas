// Apps/UltraSnip/ui/UltraSnipRecorder.cpp
// See the header.
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraSnipRecorder.h"

#include "UltraSnipCapture.h"   // FormatElapsed
#include "UltraSnipSound.h"

#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <VideoFX/VideoFX.h>

#include <algorithm>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;
using namespace VideoFX;

namespace UltraSnip {

UltraSnipRecorder::UltraSnipRecorder() = default;

UltraSnipRecorder::~UltraSnipRecorder() {
    onFailed = nullptr;
    Stop();
}

std::string UltraSnipRecorder::UnavailableReason() {
    if (!VideoFX_IsAvailable()) return Tr("This build has no video engine (VideoFX was built without FFmpeg).");
    if (!VideoFX_IsVideoEncoderAvailable(VideoFXVideoCodec::H264) &&
        !VideoFX_IsVideoEncoderAvailable(VideoFXVideoCodec::MPEG4))
        return Tr("This build's FFmpeg has no encoder a recording could use.");
    if (!UltraCanvasDesktopShell::IsAvailable()) return Tr("The screen cannot be captured on this platform yet.");
    return "";
}

bool UltraSnipRecorder::Start(const Rect2Di& area, const std::string& path, const Options& options, std::string* error) {
    if (running_.load()) {
        if (error) *error = Tr("A recording is already running.");
        return false;
    }
    const std::string reason = UnavailableReason();
    if (!reason.empty()) {
        if (error) *error = reason;
        return false;
    }
    if (area.width <= 0 || area.height <= 0) {
        if (error) *error = Tr("The area to record is empty.");
        return false;
    }
    namespace fs = std::filesystem;
    const fs::path target = PathFromUtf8(path);
    std::error_code ec;
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
    if (ec) {
        if (error) *error = TrF("The folder {0} could not be created: {1}", PathToUtf8(target.parent_path()), ec.message());
        return false;
    }

    // The sound first: a microphone that is not there is said before a file
    // is made. Nothing is recorded until the clock runs (SoundClock). With
    // both off it is there too: a file says at its beginning whether it has a
    // sound track, and either may be switched on later; until then it is silent.
    soundNote_.clear();
    sound_.reset();
    if (UltraSnipSound::CanRecord() || options.microphone) {
        sound_ = std::make_unique<UltraSnipSound>();
        if (!sound_->Open(options.computerSound, options.microphone, [this]() { return SoundClock(); }, error)) {
            sound_.reset();
            return false;
        }
    } else if (options.computerSound) {
        soundNote_ = Tr("the computer's sound could not be recorded");
    }

    recorder_ = std::make_unique<VideoFXFrameRecorder>();
    VideoFXRecorderSettings settings;
    settings.width = area.width;
    settings.height = area.height;
    settings.frameRate = std::clamp(options.frameRate, 5, 60);
    if (sound_) {
        settings.audioSampleRate = SoundMixer::kSampleRate;
        settings.audioChannels = SoundMixer::kChannels;
    }
    VideoFXResult opened = recorder_->Open(path, settings);
    if (opened == VideoFXResult::EncoderNotAvailable && sound_ && !options.microphone) {
        // An engine without a sound encoder for this file type still records
        // the picture, as long as no voice is lost by it
        settings.audioSampleRate = 0;
        opened = recorder_->Open(path, settings);
        sound_.reset();
        if (options.computerSound) soundNote_ = Tr("the computer's sound could not be recorded");
    }
    if (opened != VideoFXResult::Ok) {
        if (error) *error = TrF("The recording could not be started: {0}", VideoFX_GetLastError());
        recorder_.reset();
        sound_.reset();
        return false;
    }
    area_ = area;
    path_ = path;
    frameRate_ = std::clamp(options.frameRate, 5, 60);
    pointer_ = options.pointer && UltraCanvasDesktopShell::CanCapturePointer();
    frames_.store(0);
    failure_.clear();
    stopRequested_.store(false);
    paused_.store(false);
    {
        std::lock_guard<std::mutex> lock(clockMutex_);
        recordedBeforePause_ = 0.0;
        activeSince_ = std::chrono::steady_clock::now();
        clockRunning_ = true;
    }
    running_.store(true);
    thread_ = std::thread([this]() { Run(); });
    return true;
}

bool UltraSnipRecorder::SwitchComputerSound(bool on, std::string* error) {
    return sound_ && sound_->SwitchComputer(on, error);
}

bool UltraSnipRecorder::SwitchMicrophone(bool on, std::string* error) {
    return sound_ && sound_->SwitchMicrophone(on, ElapsedSeconds(), error);
}

bool UltraSnipRecorder::ComputerSoundOn() const { return sound_ && sound_->ComputerOn(); }
bool UltraSnipRecorder::MicrophoneOn() const { return sound_ && sound_->MicrophoneOn(); }

double UltraSnipRecorder::ElapsedSeconds() const {
    std::lock_guard<std::mutex> lock(clockMutex_);
    double seconds = recordedBeforePause_;
    if (clockRunning_)
        seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - activeSince_).count();
    return seconds;
}

double UltraSnipRecorder::SoundClock() const {
    std::lock_guard<std::mutex> lock(clockMutex_);
    if (!clockRunning_) return -1.0;
    return recordedBeforePause_ +
           std::chrono::duration<double>(std::chrono::steady_clock::now() - activeSince_).count();
}

void UltraSnipRecorder::Pause() {
    if (!running_.load() || paused_.load()) return;
    std::lock_guard<std::mutex> lock(clockMutex_);
    if (clockRunning_) {
        recordedBeforePause_ += std::chrono::duration<double>(std::chrono::steady_clock::now() - activeSince_).count();
        clockRunning_ = false;
    }
    paused_.store(true);
}

void UltraSnipRecorder::Resume() {
    if (!running_.load() || !paused_.load()) return;
    std::lock_guard<std::mutex> lock(clockMutex_);
    activeSince_ = std::chrono::steady_clock::now();
    clockRunning_ = true;
    paused_.store(false);
}

bool UltraSnipRecorder::Stop(std::string* error) {
    if (!recorder_) return true;
    stopRequested_.store(true);
    if (thread_.joinable()) thread_.join();
    {
        std::lock_guard<std::mutex> lock(clockMutex_);
        if (clockRunning_) {
            recordedBeforePause_ +=
                std::chrono::duration<double>(std::chrono::steady_clock::now() - activeSince_).count();
            clockRunning_ = false;
        }
    }
    running_.store(false);
    paused_.store(false);
    if (sound_) {
        const double stopped = sound_->MicrophoneStoppedAt(recordedBeforePause_);
        if (stopped >= 0.0) soundNote_ = TrF("the microphone stopped at {0}", FormatElapsed(stopped));
        else if (sound_->ComputerMissing()) soundNote_ = Tr("the computer's sound could not be recorded");
        sound_.reset();
    }
    const VideoFXResult closed = recorder_->Close();
    recorder_.reset();
    if (!failure_.empty()) {
        if (error) *error = failure_;
        return false;
    }
    if (closed != VideoFXResult::Ok) {
        if (error) *error = TrF("The recording could not be completed: {0}", VideoFX_GetLastError());
        return false;
    }
    return true;
}

bool UltraSnipRecorder::PushSound(double until) {
    double at = 0.0;
    if (!sound_ || !sound_->Take(until, soundChunk_, at)) return true;
    return recorder_->PushAudio(soundChunk_.data(), soundChunk_.size() / SoundMixer::kChannels, at) == VideoFXResult::Ok;
}

void UltraSnipRecorder::Run() {
    using clock = std::chrono::steady_clock;
    const auto interval = std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(1.0 / frameRate_));
    auto next = clock::now();
    DesktopScreenImage frame;
    while (!stopRequested_.load()) {
        if (paused_.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            next = clock::now();
            continue;
        }
        const double at = ElapsedSeconds();
        std::string error;
        if (!UltraCanvasDesktopShell::CaptureScreenArea(area_.x, area_.y, area_.width, area_.height, frame, &error,
                                                         pointer_)) {
            failure_ = TrF("The screen could not be captured: {0}", error);
            break;
        }
        if (recorder_->PushFrame(frame.pixels.data(), frame.width, frame.height, frame.stride, at,
                                 VideoFXPixelLayout::BGRA) != VideoFXResult::Ok ||
            !PushSound(at - UltraSnipSound::kReserveSeconds)) {
            failure_ = TrF("The recording failed: {0}", VideoFX_GetLastError());
            break;
        }
        frames_.store(recorder_->GetFrameCount());
        next += interval;
        const auto now = clock::now();
        if (next > now) std::this_thread::sleep_until(next);
        else next = now;        // the capture is slower than the rate: no catching up, the clock places the frames
    }
    if (failure_.empty() && sound_) {
        // The sound up to this moment is still on its way from the devices
        const double end = ElapsedSeconds();
        if (!paused_.load()) std::this_thread::sleep_for(std::chrono::milliseconds(80));
        if (!PushSound(end)) failure_ = TrF("The recording failed: {0}", VideoFX_GetLastError());
    }
    if (!failure_.empty()) {
        running_.store(false);
        if (onFailed) onFailed(failure_);
    }
}

} // namespace UltraSnip
