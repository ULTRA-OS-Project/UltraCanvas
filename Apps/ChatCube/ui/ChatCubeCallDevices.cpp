// Apps/ChatCube/ui/ChatCubeCallDevices.cpp
// The microphone, speaker and camera ChatCube uses, and trying them
// (ChatCubeCallDevices.h).
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeCallDevices.h"

#include "UltraCanvasAudioDevices.h"
#include "UltraCanvasAudioPlayer.h"
#include "UltraCanvasAudioRecorder.h"
#include "UltraCanvasVideoDevices.h"
#include "UltraCanvasVideoRecorder.h"
#include "UltraRTC/UltraRTC.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

std::vector<DeviceEntry> FromAudio(const std::vector<AudioDeviceInfo>& devices) {
    std::vector<DeviceEntry> list;
    for (const AudioDeviceInfo& d : devices) {
        if (d.id.empty()) continue;
        DeviceEntry entry;
        entry.id = d.id;
        entry.name = d.name.empty() ? d.id : d.name;
        entry.isDefault = d.isDefault;
        list.push_back(std::move(entry));
    }
    return list;
}

} // namespace

std::vector<DeviceEntry> ListMicrophones() {
    return FromAudio(UltraCanvasAudioDevices::ListInputDevices());
}

std::vector<DeviceEntry> ListSpeakers() {
    return FromAudio(UltraCanvasAudioDevices::ListOutputDevices());
}

std::vector<DeviceEntry> ListCameras() {
    std::vector<DeviceEntry> list;
    for (const VideoDeviceInfo& d : UltraCanvasVideoDevices::ListCameras()) {
        if (d.id.empty()) continue;
        DeviceEntry entry;
        entry.id = d.id;
        entry.name = d.name.empty() ? d.id : d.name;
        entry.isDefault = d.isDefault;
        list.push_back(std::move(entry));
    }
    return list;
}

int FindDevice(const DeviceChoice& choice, const std::vector<DeviceEntry>& list) {
    if (choice.IsDefault()) return -1;
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].id == choice.id) return static_cast<int>(i);
    if (!choice.name.empty())
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].name == choice.name) return static_cast<int>(i);
    return -1;
}

void ApplyCallDevices(const CallDevices& devices) {
    UltraRtcDevices chosen;
    chosen.microphone = devices.microphone.id;
    chosen.speaker = devices.speaker.id;
    chosen.camera = devices.camera.id;
    UltraRtc_SetPreferredDevices(chosen);
}

// ===== THE ECHO TEST =====

MicrophoneTest::MicrophoneTest(std::function<void(std::function<void()>)> onUI) : onUI_(std::move(onUI)) {}

MicrophoneTest::~MicrophoneTest() {
    *alive_ = false;
    if (cancel_) cancel_->store(true);
    if (thread_.joinable()) thread_.join();
}

void MicrophoneTest::Start(const std::string& microphoneId, const std::string& speakerId) {
    if (cancel_) cancel_->store(true);
    if (thread_.joinable()) thread_.join();
    cancel_ = std::make_shared<std::atomic<bool>>(false);
    running_.store(true);
    thread_ = std::thread([this, microphoneId, speakerId, cancel = cancel_]() { Run(microphoneId, speakerId, cancel); });
}

void MicrophoneTest::Stop() {
    const bool was = running_.load();
    if (cancel_) cancel_->store(true);
    if (thread_.joinable()) thread_.join();
    running_.store(false);
    if (was && onProgress) onProgress(Progress());
}

void MicrophoneTest::Report(const Progress& progress, const std::shared_ptr<std::atomic<bool>>& cancel) {
    if (!onUI_) return;
    std::weak_ptr<bool> alive = alive_;
    onUI_([this, alive, progress, cancel]() {
        if (auto a = alive.lock(); !a || !*a) return;
        // A test stopped or started over says nothing more.
        if (cancel->load() || !onProgress) return;
        onProgress(progress);
    });
}

void MicrophoneTest::Run(std::string microphoneId, std::string speakerId, std::shared_ptr<std::atomic<bool>> cancel) {
    constexpr int kRate = 48000;
    constexpr auto kTick = std::chrono::milliseconds(66);
    // What the microphone's thread fills.
    struct Captured {
        std::mutex mutex;
        std::vector<float> samples;
        float peak = 0.0f;      // since the last look
    };
    auto captured = std::make_shared<Captured>();
    Progress progress;
    // The last word: it ends the test for IsRunning before the window hears of it.
    auto finish = [&](Progress last) {
        running_.store(false);
        Report(last, cancel);
    };

    {
        UltraCanvasAudioRecorder recorder;
        AudioCaptureConfig config;
        config.sampleRate = kRate;
        config.channels = 1;
        config.deviceId = microphoneId;
        config.mode = AudioCaptureMode::Live;
        config.liveFrameMs = 20;
        recorder.onLiveFrame = [captured](const AudioLiveFrame& frame) {
            const size_t step = static_cast<size_t>(std::max(1, frame.channels));
            std::lock_guard<std::mutex> lock(captured->mutex);
            for (size_t i = 0; i < frame.frameCount; ++i) {
                const float v = frame.samples[i * step];     // mono: the first channel
                captured->samples.push_back(v);
                captured->peak = std::max(captured->peak, std::fabs(v));
            }
        };
        if (!recorder.Open(config) || !recorder.Start()) {
            progress.phase = Phase::Failed;
            progress.noMicrophone = true;
            progress.error = recorder.GetLastError();
            recorder.Close();
            recorder.onLiveFrame = nullptr;
            finish(progress);
            return;
        }
        progress.phase = Phase::Recording;
        const auto began = std::chrono::steady_clock::now();
        for (;;) {
            const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
            if (elapsed >= kRecordSeconds || cancel->load()) break;
            std::this_thread::sleep_for(kTick);
            {
                std::lock_guard<std::mutex> lock(captured->mutex);
                progress.level = std::min(1.0f, captured->peak);
                captured->peak = 0.0f;
            }
            progress.loudest = std::max(progress.loudest, progress.level);
            progress.done = static_cast<float>(std::min(1.0, elapsed / kRecordSeconds));
            Report(progress, cancel);
        }
        recorder.Stop();
        recorder.Close();
        recorder.onLiveFrame = nullptr;
    }
    if (cancel->load()) {
        running_.store(false);
        return;
    }

    std::vector<float> samples;
    {
        std::lock_guard<std::mutex> lock(captured->mutex);
        samples.swap(captured->samples);
    }
    UltraCanvasAudioPlayer player;
    if (!speakerId.empty()) player.SetOutputDevice(speakerId);
    AudioSinkConfig sink;
    sink.sampleRate = kRate;
    sink.channels = 1;
    sink.bufferMs = 200;
    if (!player.OpenSink(sink)) {
        progress.phase = Phase::Failed;
        progress.noMicrophone = false;
        progress.error = player.GetLastError();
        finish(progress);
        return;
    }
    progress.phase = Phase::Playing;
    progress.level = 0.0f;
    progress.done = 0.0f;
    Report(progress, cancel);
    // Kept a tenth of a second ahead of the device, so Stop is heard at once.
    size_t at = 0;
    auto reported = std::chrono::steady_clock::now();
    while (at < samples.size() && !cancel->load()) {
        if (player.GetSinkQueuedSeconds() < 0.1) {
            const size_t count = std::min<size_t>(static_cast<size_t>(kRate) / 25, samples.size() - at);
            const size_t queued = player.PushSinkFrames(samples.data() + at, count);
            at += queued;
            if (queued == 0) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        const auto now = std::chrono::steady_clock::now();
        if (now - reported >= kTick) {
            reported = now;
            progress.done = samples.empty() ? 1.0f : static_cast<float>(at) / static_cast<float>(samples.size());
            Report(progress, cancel);
        }
    }
    // What is queued is played out (half a second at most), and what the
    // device itself still holds after it - unless stopped.
    for (int i = 0; i < 50 && !cancel->load() && player.GetSinkQueuedFrames() > 0; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    for (int i = 0; i < 30 && !cancel->load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    player.CloseSink();
    if (cancel->load()) {
        running_.store(false);
        return;
    }
    progress.phase = Phase::Done;
    progress.done = 1.0f;
    finish(progress);
}

// ===== THE CAMERA'S PICTURE =====

CameraPreview::CameraPreview() = default;

CameraPreview::~CameraPreview() {
    Stop();
}

bool CameraPreview::Start(const std::string& cameraId, FrameCallback onFrame, std::string& error) {
    Stop();
    recorder_ = std::make_unique<UltraCanvasVideoRecorder>();
    VideoCaptureConfig config;
    config.width = 640;
    config.height = 480;
    config.frameRate = 24;
    config.cameraId = cameraId;
    config.captureAudio = false;
    recorder_->onPreviewFrame = [this, onFrame](UCVideoFramePtr frame) {
        if (!frame || !frame->IsValid() || !onFrame) return;
        const int width = frame->GetWidth();
        const int height = frame->GetHeight();
        const int stride = frame->GetStride() > 0 ? frame->GetStride() : width * 4;
        const bool bgra = frame->GetInfo().pixelFormat == VideoPixelFormat::BGRA32;
        const uint8_t* pixels = frame->GetData();
        if (!bgra && stride == width * 4) {
            onFrame(pixels, width, height);
            return;
        }
        rgba_.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
        for (int row = 0; row < height; ++row) {
            const uint8_t* src = pixels + static_cast<size_t>(row) * static_cast<size_t>(stride);
            uint8_t* dst = rgba_.data() + static_cast<size_t>(row) * static_cast<size_t>(width) * 4;
            if (!bgra) {
                std::memcpy(dst, src, static_cast<size_t>(width) * 4);
                continue;
            }
            for (int col = 0; col < width; ++col) {
                dst[col * 4 + 0] = src[col * 4 + 2];
                dst[col * 4 + 1] = src[col * 4 + 1];
                dst[col * 4 + 2] = src[col * 4 + 0];
                dst[col * 4 + 3] = src[col * 4 + 3];
            }
        }
        onFrame(rgba_.data(), width, height);
    };
    if (!recorder_->Open(config)) {
        error = recorder_->GetLastError();
        recorder_->onPreviewFrame = nullptr;
        recorder_.reset();
        return false;
    }
    running_ = true;
    return true;
}

void CameraPreview::Stop() {
    if (recorder_) {
        recorder_->Close();
        recorder_->onPreviewFrame = nullptr;
        recorder_.reset();
    }
    running_ = false;
}

} // namespace ChatCube
