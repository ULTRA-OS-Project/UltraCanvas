// Tests/AudioRecorderStartTest.cpp
// UltraCanvasAudioRecorder::Start against a device that delivers at once: a
// device records on its own thread, which may run before the device's Start
// has returned. What it delivers by then is kept, and nothing that thread
// writes is touched from outside while it runs - Start used to reset the
// packetiser and the buffer after the device was running, and a call that
// opened its microphone crashed now and then.
//
// The recorder is compiled into the test with a backend of its own, so no
// sound device is involved.
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraCanvasAudioRecorder.h"
#include "../UltraCanvas/libspecific/Audio/IAudioBackend.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>

using namespace UltraCanvas;

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        ++failures; \
    } \
} while (0)

namespace {

constexpr size_t kBlock = 480;          // 10 ms at 48 kHz

bool g_startWorks = true;               // whether the next device starts
int g_blocksInStart = 0;                // delivered before Start returns
bool g_keepsDelivering = false;         // ... and on a thread of its own, without a pause, until Stop

class TestInput final : public IAudioStream {
public:
    explicit TestInput(const AudioStreamConfig& config) : config_(config), block_(kBlock * config.channels, 1000) {}
    ~TestInput() override { Stop(); }

    bool Start() override {
        if (!g_startWorks) return false;
        running_ = true;
        for (int i = 0; i < g_blocksInStart; ++i) dataCallback(block_.data(), kBlock);
        if (g_keepsDelivering) {
            thread_ = std::thread([this]() {
                while (running_) {
                    dataCallback(block_.data(), kBlock);
                    ++delivered_;
                }
            });
            // On its way before Start returns, as a device's thread may be.
            while (delivered_ < 3) std::this_thread::yield();
        }
        return true;
    }

    bool Stop() override {
        running_ = false;
        if (thread_.joinable()) thread_.join();
        return true;
    }

    bool IsRunning() const override { return running_; }
    void SetVolume(float) override {}
    float GetVolume() const override { return 1.0f; }
    const AudioStreamConfig& GetConfig() const override { return config_; }
    AudioStreamDirection GetDirection() const override { return AudioStreamDirection::Input; }

private:
    AudioStreamConfig config_;
    std::vector<int16_t> block_;
    std::atomic<bool> running_{false};
    std::atomic<int> delivered_{0};
    std::thread thread_;
};

class TestBackend final : public IAudioBackend {
public:
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::string GetName() const override { return "test"; }
    std::vector<AudioDeviceInfo> ListInputDevices() override { return {}; }
    std::vector<AudioDeviceInfo> ListOutputDevices() override { return {}; }
    AudioDeviceInfo GetDefaultInputDevice() override { return {}; }
    AudioDeviceInfo GetDefaultOutputDevice() override { return {}; }
    MicrophonePermission GetMicrophonePermission() override { return MicrophonePermission::Granted; }
    void RequestMicrophonePermission(std::function<void(bool)> cb) override { if (cb) cb(true); }
    std::unique_ptr<IAudioStream> OpenOutputStream(const AudioStreamConfig&) override { return nullptr; }
    std::unique_ptr<IAudioStream> OpenInputStream(const AudioStreamConfig& config) override {
        return std::make_unique<TestInput>(config);
    }
    std::shared_ptr<UCAudio> DecodeFile(const std::string&) override { return nullptr; }
    std::shared_ptr<UCAudio> DecodeMemory(const uint8_t*, size_t) override { return nullptr; }
    bool EncodeFile(const std::string&, const UCAudio&, AudioFormat) override { return false; }
};

AudioCaptureConfig Config(AudioCaptureMode mode) {
    AudioCaptureConfig config;
    config.sampleRate = 48000;
    config.channels = 1;
    config.sampleType = AudioSampleType::PCM_S16;
    config.mode = mode;
    config.liveFrameMs = 20;
    return config;
}

// What arrives while the device is still starting belongs to the recording.
void TestDeliveredWhileStarting() {
    g_blocksInStart = 4;
    UltraCanvasAudioRecorder recorder;
    int frames = 0;
    uint64_t first = 1;
    recorder.onLiveFrame = [&](const AudioLiveFrame& frame) {
        if (frames++ == 0) first = frame.firstFrameIndex;
        CHECK(frame.frameCount == 2 * kBlock);
    };
    CHECK(recorder.Open(Config(AudioCaptureMode::Record)));
    CHECK(recorder.Start());
    CHECK(recorder.GetState() == AudioRecordingState::Recording);
    CHECK(recorder.GetSampleCount() == 4 * kBlock);
    CHECK(frames == 2);
    CHECK(first == 0);
    // Started again: a new recording, not the old one with more behind it.
    CHECK(recorder.Start());
    CHECK(recorder.GetSampleCount() == 4 * kBlock);
    CHECK(recorder.Stop());
    const auto audio = recorder.TakeBuffer();
    CHECK(audio && audio->GetData() && audio->GetInfo().frameCount == 4 * kBlock);
    g_blocksInStart = 0;
}

// A device that does not start leaves the recording made before.
void TestFailedStartKeepsTheRecording() {
    g_blocksInStart = 3;
    UltraCanvasAudioRecorder recorder;
    CHECK(recorder.Open(Config(AudioCaptureMode::Record)));
    CHECK(recorder.Start());
    CHECK(recorder.Stop());
    g_startWorks = false;
    CHECK(!recorder.Start());
    CHECK(recorder.GetState() == AudioRecordingState::Error);
    CHECK(recorder.GetSampleCount() == 3 * kBlock);
    g_startWorks = true;
    g_blocksInStart = 0;
}

// Started and stopped again and again with a device that never pauses: the
// packetiser is the device thread's own while it runs.
void TestDeviceThatNeverPauses() {
    g_keepsDelivering = true;
    for (int i = 0; i < 300; ++i) {
        UltraCanvasAudioRecorder recorder;
        std::atomic<int> wrong{0};
        uint64_t next = 0;              // the device's thread, then Stop's last frame
        recorder.onLiveFrame = [&](const AudioLiveFrame& frame) {
            if (frame.firstFrameIndex != next || frame.frameCount != 2 * kBlock) ++wrong;
            next += frame.frameCount;
        };
        CHECK(recorder.Open(Config(AudioCaptureMode::Live)));
        CHECK(recorder.Start());
        CHECK(recorder.Stop());
        CHECK(wrong == 0);
        CHECK(next > 0);
    }
    g_keepsDelivering = false;
}

} // namespace

namespace UltraCanvas {

IAudioBackend* GetAudioBackend() {
    static TestBackend backend;
    return &backend;
}

// Named by the recorder's SaveToFile, which this test does not call.
std::shared_ptr<UCAudio> UCAudio::FromRawPCM(const void*, size_t, const AudioBufferInfo&) { return nullptr; }
bool UCAudio::SaveToFile(const std::string&, AudioFormat) const { return false; }

} // namespace UltraCanvas

int main() {
    TestDeliveredWhileStarting();
    TestFailedStartKeepsTheRecording();
    TestDeviceThatNeverPauses();
    if (failures) {
        std::fprintf(stderr, "AudioRecorderStartTest: %d failure(s)\n", failures);
        return 1;
    }
    std::printf("AudioRecorderStartTest: all passed\n");
    return 0;
}
