// core/UltraRTC/UltraRTCAudioDevices.cpp
// UltraRTC - the microphone and speaker of a call, on the framework's audio
// backend: UltraCanvasAudioRecorder in live mode (20 ms frames as they are
// captured) and UltraCanvasAudioPlayer's push sink. Compiled into the core
// library, where those classes live.
// Version: 0.2.0 - FindMicrophone, FindSpeaker: the id a device has now, by its name;
//                  Alive: whether a device still delivers or plays
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraRTCAudioDevices.h"

#include "UltraCanvasAudioDevices.h"
#include "UltraCanvasAudioPlayer.h"
#include "UltraCanvasAudioRecorder.h"
#include "UltraCanvasAudioStreaming.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <vector>

namespace UltraRtcInternal {

namespace {

constexpr int kRate = 48000;
// More than this queued for the speaker and the oldest audio is dropped:
// a call keeps its delay short rather than playing everything.
constexpr double kMaxQueuedSeconds = 0.12;
// A microphone that delivered nothing for this long is gone; so is a speaker
// that took nothing out of its buffer while as much was pushed.
constexpr int64_t kSilentDeviceMs = 2000;

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

class RecorderCapture final : public MicrophoneCapture {
public:
    bool Open(const std::string& deviceId, PcmCallback onPcm, std::string& error) {
        UltraCanvas::AudioCaptureConfig config;
        config.sampleRate = kRate;
        config.channels = 1;
        config.deviceId = deviceId;
        config.mode = UltraCanvas::AudioCaptureMode::Live;
        config.liveFrameMs = 20;
        config.echoCancel = true;          // a hint the backend may honour
        config.noiseSuppress = true;
        lastFrameMs_ = NowMs();
        recorder_.onLiveFrame = [onPcm, this](const UltraCanvas::AudioLiveFrame& frame) {
            lastFrameMs_ = NowMs();
            pcm_.resize(frame.frameCount);
            for (size_t i = 0; i < frame.frameCount; ++i) {
                // Mono: the first channel of each frame.
                const float v = frame.samples[i * static_cast<size_t>(std::max(1, frame.channels))];
                pcm_[i] = static_cast<int16_t>(std::clamp(v, -1.0f, 1.0f) * 32767.0f);
            }
            onPcm(pcm_.data(), pcm_.size());
        };
        if (!recorder_.Open(config) || !recorder_.Start()) {
            error = recorder_.GetLastError().empty() ? "The microphone could not be opened" : recorder_.GetLastError();
            return false;
        }
        return true;
    }

    void Stop() override {
        recorder_.Stop();
        recorder_.Close();
        recorder_.onLiveFrame = nullptr;
    }

    bool Alive() const override { return NowMs() - lastFrameMs_ < kSilentDeviceMs; }

    ~RecorderCapture() override { Stop(); }

private:
    std::atomic<int64_t> lastFrameMs_{0};
    UltraCanvas::UltraCanvasAudioRecorder recorder_;
    std::vector<int16_t> pcm_;      // touched only on the audio thread
};

class SinkPlayback final : public SpeakerPlayback {
public:
    bool Open(const std::string& deviceId, std::string& error) {
        if (!deviceId.empty()) player_.SetOutputDevice(deviceId);
        UltraCanvas::AudioSinkConfig config;
        config.sampleRate = kRate;
        config.channels = 1;
        config.bufferMs = 200;
        if (!player_.OpenSink(config)) {
            error = "The speaker could not be opened";
            return false;
        }
        return true;
    }

    void Push(const int16_t* samples, size_t count) override {
        const double queued = player_.GetSinkQueuedSeconds();
        const bool played = queued <= 0.0 || queued < queuedAfterPush_;
        unplayed_ = played ? 0 : unplayed_ + count;
        if (queued > kMaxQueuedSeconds) player_.ClearSink();
        buffer_.resize(count);
        for (size_t i = 0; i < count; ++i) buffer_[i] = static_cast<float>(samples[i]) / 32768.0f;
        player_.PushSinkFrames(buffer_.data(), count);
        queuedAfterPush_ = player_.GetSinkQueuedSeconds();
    }

    void Stop() override { player_.CloseSink(); }

    bool Alive() const override { return unplayed_ < static_cast<size_t>(kRate * kSilentDeviceMs / 1000); }

    ~SinkPlayback() override { Stop(); }

private:
    UltraCanvas::UltraCanvasAudioPlayer player_;
    std::vector<float> buffer_;
    double queuedAfterPush_ = 0.0;
    size_t unplayed_ = 0;           // samples pushed since the buffer last got shorter
};

std::string FindByName(const std::vector<UltraCanvas::AudioDeviceInfo>& devices, const std::string& name) {
    if (name.empty()) return std::string();
    for (const UltraCanvas::AudioDeviceInfo& device : devices)
        if (device.name == name) return device.id;
    return std::string();
}

} // namespace

std::unique_ptr<MicrophoneCapture> OpenMicrophone(const std::string& deviceId, PcmCallback onPcm, std::string& error) {
    auto capture = std::make_unique<RecorderCapture>();
    if (!capture->Open(deviceId, std::move(onPcm), error)) return nullptr;
    return capture;
}

std::unique_ptr<SpeakerPlayback> OpenSpeaker(const std::string& deviceId, std::string& error) {
    auto playback = std::make_unique<SinkPlayback>();
    if (!playback->Open(deviceId, error)) return nullptr;
    return playback;
}

std::string FindMicrophone(const std::string& name) {
    return FindByName(UltraCanvas::UltraCanvasAudioDevices::ListInputDevices(), name);
}

std::string FindSpeaker(const std::string& name) {
    return FindByName(UltraCanvas::UltraCanvasAudioDevices::ListOutputDevices(), name);
}

} // namespace UltraRtcInternal
