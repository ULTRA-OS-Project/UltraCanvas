// Tests/VideoRecorderCloseTest.cpp
// A camera closed while it still has something to say. Apple's delivers its
// frames, and "the recording is finished", on threads of its own; one that was
// under way as the camera closed went on with a recorder that was gone.
//
// The camera here does the same: its Close() returns without having joined
// anything, and the end of a recording is told a while after Stop(). It lets
// its callbacks in through VideoCallbackGate, as the AVFoundation backend does
// (VideoBackendAVFoundation.mm), so this runs on every platform and needs no
// camera. The recorder's own source is compiled in, with this file's backend
// in place of the platform's.
// Version: 1.1.0 - a camera that fails while it opens, told from the system's thread
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasVideoRecorder.h"
#include "../UltraCanvas/libspecific/Video/IVideoBackend.h"
#include "../UltraCanvas/libspecific/Video/VideoCallbackGate.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
    std::printf("  [%s] %s\n", condition ? " OK " : "FAIL", what);
    std::fflush(stdout);
    if (!condition) ++g_failures;
}

void Wait(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

template <class Condition>
bool WaitUntil(const Condition& condition, int ms = 5000) {
    for (int i = 0; i < ms && !condition(); ++i) Wait(1);
    return condition();
}

// The threads the system runs its callbacks on: they belong to no camera, and
// are joined when the program ends.
struct SystemThreads {
    std::vector<std::thread> threads;
    ~SystemThreads() { Join(); }
    void Join() {
        for (auto& thread : threads) thread.join();
        threads.clear();
    }
} g_system;

// What the camera does as it opens: says from a thread of the system's that it
// failed, and then opens all the same or does not.
std::string g_failure;
bool g_opensAllTheSame = false;

class LateCamera : public IVideoCaptureSession {
public:
    explicit LateCamera(const VideoCaptureParams& p) : params(p) {}
    ~LateCamera() override { Close(); }

    bool Open() override {
        if (!g_failure.empty()) {
            std::thread([this] { if (onError) onError(g_failure); }).join();
            if (!g_opensAllTheSame) return false;
        }
        gate = std::make_shared<VideoCallbackGate<LateCamera>>(this);
        running = std::make_shared<std::atomic<bool>>(true);
        g_system.threads.emplace_back([way = gate, on = running] {
            while (*on) {
                auto frame = std::make_shared<UCVideoFrame>();
                way->Enter([&](LateCamera& self) {
                    if (self.onPreviewFrame) self.onPreviewFrame(frame);
                });
                Wait(1);
            }
        });
        return true;
    }
    void Close() override {
        if (running) *running = false;   // not joined, as with AVFoundation
        if (gate) { gate->Close(); gate.reset(); }
        recording = false;
    }
    bool IsOpen() const override { return gate != nullptr; }
    bool Start() override {
        recording = true;
        if (onStarted) onStarted();
        return true;
    }
    bool Pause() override { return false; }
    bool Resume() override { return false; }
    bool Stop() override {
        if (!recording) return false;
        recording = false;
        g_system.threads.emplace_back([way = gate] {
            Wait(30);
            way->Enter([](LateCamera& self) { if (self.onStopped) self.onStopped(); });
        });
        return true;
    }
    double GetElapsed() const override { return recording ? 1.0 : 0.0; }
    const VideoCaptureParams& GetParams() const override { return params; }

private:
    VideoCaptureParams params;
    std::shared_ptr<VideoCallbackGate<LateCamera>> gate;
    std::shared_ptr<std::atomic<bool>> running;
    std::atomic<bool> recording{false};
};

class LateBackend : public IVideoBackend {
public:
    bool Initialize() override { return true; }
    void Shutdown() override {}
    std::string GetName() const override { return "late"; }
    std::vector<VideoDeviceInfo> ListCameras() override { return {}; }
    VideoDeviceInfo GetDefaultCamera() override { return {}; }
    CameraPermission GetCameraPermission() override { return CameraPermission::Granted; }
    void RequestCameraPermission(std::function<void(bool)> cb) override { if (cb) cb(true); }
    std::unique_ptr<IVideoDecodeSession> OpenDecoder(const std::string&, const VideoDecodeOptions&) override {
        return nullptr;
    }
    std::unique_ptr<IVideoCaptureSession> OpenCapture(const VideoCaptureParams& p) override {
        return std::make_unique<LateCamera>(p);
    }
} g_backend;

} // namespace

// Where the recorder gets its camera (UltraCanvasVideoDevices.cpp in the library)
namespace UltraCanvas {
IVideoBackend* GetCameraBackend() { return &g_backend; }
}

namespace {

void TestGate() {
    std::printf("VideoCallbackGate\n");
    int object = 7;
    VideoCallbackGate<int> gate(&object);
    int seen = 0;
    Check(gate.Enter([&](int& value) { seen = value; }) && seen == 7, "an open gate lets a callback in");

    std::atomic<bool> inside{false};
    std::atomic<bool> left{false};
    std::thread slow([&] {
        gate.Enter([&](int&) {
            inside = true;
            Wait(100);
            left = true;
        });
    });
    WaitUntil([&] { return inside.load(); });
    gate.Close();
    Check(left, "closing waits for the callback that is inside");
    slow.join();
    seen = 0;
    Check(!gate.Enter([&](int& value) { seen = value; }) && seen == 0, "a closed gate lets none in");
    gate.Close();

    VideoCallbackGate<int> own(&object);
    Check(own.Enter([&](int&) { own.Close(); }) && !own.Enter([](int&) {}),
          "a callback may close its own gate, and does not wait for itself");
}

void TestDestroyedDuringAFrame() {
    std::printf("A recorder destroyed during a frame callback\n");
    std::atomic<bool> inCallback{false};
    std::atomic<bool> answered{false};
    std::atomic<bool> gone{false};
    std::atomic<int> late{0};
    auto recorder = std::make_unique<UltraCanvasVideoRecorder>();
    UltraCanvasVideoRecorder* const asked = recorder.get();
    recorder->onPreviewFrame = [&, asked](UCVideoFramePtr frame) {
        if (gone) ++late;
        const long holders = frame.use_count();   // the recorder is one of them
        if (inCallback.exchange(true)) return;
        Wait(200);   // until the recorder is on its way out
        // It used to have dropped its frame and its lock by now, and with
        // libc++ (macOS, iOS) all of itself: asking it ended the program there.
        answered = frame.use_count() == holders && asked->GetPreviewFrame() == frame &&
                   asked->GetElapsed() == 0.0 && asked->GetState() == VideoRecordingState::Ready;
    };
    Check(recorder->Open(), "the camera opens");
    Check(WaitUntil([&] { return inCallback.load(); }), "a frame callback is running");
    recorder.reset();
    gone = true;
    Check(answered, "the callback got its answers, and the recorder waited for it");
    Wait(20);
    Check(late == 0, "no frame comes after it");
}

void TestClosedAgainAndAgain() {
    std::printf("A camera closed while its frames come\n");
    std::atomic<int> late{0};
    int played = 0;
    constexpr int kTimes = 60;
    for (int i = 0; i < kTimes; ++i) {
        std::atomic<int> frames{0};
        std::atomic<bool> closed{false};
        UltraCanvasVideoRecorder recorder;
        recorder.onPreviewFrame = [&](UCVideoFramePtr) {
            if (closed) ++late;
            ++frames;
        };
        recorder.Open();
        if (WaitUntil([&] { return frames >= 2; })) ++played;
        recorder.Close();
        closed = true;
    }
    g_system.Join();
    Check(played == kTimes && late == 0, "60 times, and no frame after closing");
}

void TestClosedBeforeTheRecordingIsFinished() {
    std::printf("A camera closed before its recording is finished\n");
    std::atomic<int> saved{0};
    {
        // As a window does that is closed in the middle of a recording
        UltraCanvasVideoRecorder recorder;
        recorder.onSaved = [&](const std::string&) { ++saved; };
        Check(recorder.Open() && recorder.Start() &&
                  recorder.GetState() == VideoRecordingState::Recording, "it records");
        recorder.Stop();
        recorder.Close();
    }
    g_system.Join();   // the notice has come by then
    Check(saved == 0, "the notice finds no recorder, and does no harm");

    UltraCanvasVideoRecorder recorder;
    recorder.onSaved = [&](const std::string&) { ++saved; };
    recorder.Open();
    recorder.Start();
    recorder.Stop();
    Check(WaitUntil([&] { return saved == 1; }), "one that stays open is told that its file is there");
}

void TestFailsWhileItOpens() {
    std::printf("A camera that fails while it opens\n");
    for (const bool opens : {false, true}) {
        const std::thread::id here = std::this_thread::get_id();
        int told = 0;
        bool there = false;
        std::string what;
        UltraCanvasVideoRecorder recorder;
        recorder.onError = [&](const std::string& message) {
            ++told;
            what = message;
            there = std::this_thread::get_id() == here;
        };
        g_failure = "in use";
        g_opensAllTheSame = opens;
        const bool opened = recorder.Open();
        Check(opened == opens && told == 1 && there && what == "in use",
              opens ? "one that opens all the same is reported once, on the caller's thread"
                    : "one that does not open is reported once, on the caller's thread");
        Check(recorder.GetState() == VideoRecordingState::Error && recorder.GetLastError() == "in use",
              "and the recorder says so when asked");
        g_failure.clear();
        Check(recorder.Open() && recorder.GetState() == VideoRecordingState::Ready && told == 1,
              "the next try, with a camera that works, has no error left over");
        // Closed by the one who was told: then it is not open.
        recorder.onError = [&](const std::string&) { recorder.Close(); };
        g_failure = "in use";
        Check(!recorder.Open() && !recorder.IsOpen(), "closed by the one who was told, it is not open");
        g_failure.clear();
    }
}

} // namespace

int main() {
    TestGate();
    TestDestroyedDuringAFrame();
    TestClosedAgainAndAgain();
    TestClosedBeforeTheRecordingIsFinished();
    TestFailsWhileItOpens();
    g_system.Join();
    std::printf("\n%s\n", g_failures == 0 ? "All checks passed." : "Some checks FAILED.");
    return g_failures == 0 ? 0 : 1;
}
