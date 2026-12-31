// Apps/ChatCube/ui/ChatCubeCallDevices.cpp
// The microphone, speaker and camera ChatCube uses, and trying them
// (ChatCubeCallDevices.h).
// Version: 0.3.0 - SilentCallDevices
// Version: 0.2.0 - a device whose id changed since it was chosen is found by its name in a call and in the
//                  tests too, not only in the Settings lists; DeviceMoveNote
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeCallDevices.h"

#include "UltraCanvasAudioDevices.h"
#include "UltraCanvasAudioPlayer.h"
#include "UltraCanvasAudioRecorder.h"
#include "UltraCanvasVideoDevices.h"
#include "UltraCanvasVideoRecorder.h"
#include "UltraLocalisation/UltraLocalisation.h"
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

std::string ResolveDevice(const DeviceChoice& choice, const std::vector<DeviceEntry>& list) {
    const int at = FindDevice(choice, list);
    return at >= 0 ? list[static_cast<size_t>(at)].id : choice.id;
}

UltraRtcDevicesMoved ApplyCallDevices(const CallDevices& devices) {
    // The names with them: a call finds the device by its name when the
    // system gave it another id since - looked up when it is opened, not
    // here, where nothing may be plugged in yet.
    UltraRtcDevices chosen;
    chosen.microphone = devices.microphone.id;
    chosen.microphoneName = devices.microphone.name;
    chosen.speaker = devices.speaker.id;
    chosen.speakerName = devices.speaker.name;
    chosen.camera = devices.camera.id;
    chosen.cameraName = devices.camera.name;
    return UltraRtc_SetPreferredDevices(chosen);
}

UltraRtcSilentDevices SilentCallDevices() {
    return UltraRtc_GetSilentDevices();
}

std::string DeviceMoveNote(const UltraRtcDevicesMoved& moved) {
    std::string note;
    auto say = [&note](UltraRtcDeviceMove move, const std::string& notOpened) {
        if (move == UltraRtcDeviceMove::NotInUse || move == UltraRtcDeviceMove::Moved) return;
        if (!note.empty()) note += " ";
        note += notOpened;
        if (move == UltraRtcDeviceMove::FellBack) note += " " + Tr("The call uses the system's choice instead.");
        if (move == UltraRtcDeviceMove::Kept) note += " " + Tr("The call goes on with the one before.");
    };
    say(moved.microphone, Tr("The microphone could not be opened."));
    say(moved.speaker, Tr("The speaker could not be opened."));
    say(moved.camera, Tr("The camera could not be opened."));
    return note;
}

// ===== THE ECHO TEST =====

MicrophoneTest::MicrophoneTest(std::function<void(std::function<void()>)> onUI) : onUI_(std::move(onUI)) {}

MicrophoneTest::~MicrophoneTest() {
    *alive_ = false;
    if (cancel_) cancel_->store(true);
    if (thread_.joinable()) thread_.join();
}

void MicrophoneTest::Start(const DeviceChoice& microphone, const DeviceChoice& speaker) {
    if (cancel_) cancel_->store(true);
    if (thread_.joinable()) thread_.join();
    cancel_ = std::make_shared<std::atomic<bool>>(false);
    running_.store(true);
    thread_ = std::thread([this, microphone, speaker, cancel = cancel_]() { Run(microphone, speaker, cancel); });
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

void MicrophoneTest::Run(DeviceChoice microphone, DeviceChoice speaker, std::shared_ptr<std::atomic<bool>> cancel) {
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
        if (!microphone.IsDefault()) config.deviceId = ResolveDevice(microphone, ListMicrophones());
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
    if (!speaker.IsDefault()) player.SetOutputDevice(ResolveDevice(speaker, ListSpeakers()));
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

bool CameraPreview::Start(const DeviceChoice& camera, FrameCallback onFrame, std::string& error) {
    Stop();
    recorder_ = std::make_unique<UltraCanvasVideoRecorder>();
    VideoCaptureConfig config;
    config.width = 640;
    config.height = 480;
    config.frameRate = 24;
    config.cameraId = camera.id;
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
    bool open = recorder_->Open(config);
    if (!open && !camera.IsDefault()) {
        // Not under the id it had: the one it has now, when that is another.
        config.cameraId = ResolveDevice(camera, ListCameras());
        open = config.cameraId != camera.id && recorder_->Open(config);
    }
    if (!open) {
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
