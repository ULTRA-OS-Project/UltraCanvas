// core/UltraRTC/UltraRTCVideoDevices.cpp
// UltraRTC - the camera of a video call, on the framework's video capture:
// UltraCanvasVideoRecorder's live preview (GStreamer, Media Foundation,
// AVFoundation, Android), with nothing recorded. Compiled into the core
// library, where that class lives.
// Version: 0.2.0 - FindCamera: the id a camera has now, by its name; Alive: whether it still delivers
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraRTCVideoDevices.h"

#include "UltraCanvasVideo.h"
#include "UltraCanvasVideoDevices.h"
#include "UltraCanvasVideoRecorder.h"

#include <atomic>
#include <chrono>

namespace UltraRtcInternal {

namespace {

// A camera that delivered no picture for this long is gone (one takes a
// moment to start, and few pictures a second in the dark).
constexpr int64_t kSilentCameraMs = 4000;

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

class RecorderCamera final : public CameraCapture {
public:
    bool Open(const std::string& deviceId, int width, int height, int fps, CameraFrameCallback onFrame,
              std::string& error) {
        UltraCanvas::VideoCaptureConfig config;
        config.width = width;
        config.height = height;
        config.frameRate = fps;
        config.cameraId = deviceId;
        config.captureAudio = false;            // the call's audio track has the microphone
        lastFrameMs_ = NowMs();
        recorder_.onPreviewFrame = [onFrame, this](UltraCanvas::UCVideoFramePtr frame) {
            if (!frame || !frame->IsValid()) return;
            lastFrameMs_ = NowMs();
            const int stride = frame->GetStride() > 0 ? frame->GetStride() : frame->GetWidth() * 4;
            onFrame(frame->GetData(), frame->GetWidth(), frame->GetHeight(), stride,
                    frame->GetInfo().pixelFormat == UltraCanvas::VideoPixelFormat::BGRA32);
        };
        if (!recorder_.Open(config)) {
            error = recorder_.GetLastError().empty() ? "The camera could not be opened" : recorder_.GetLastError();
            recorder_.onPreviewFrame = nullptr;
            return false;
        }
        return true;
    }

    void Stop() override {
        recorder_.Close();
        recorder_.onPreviewFrame = nullptr;
    }

    bool Alive() const override { return NowMs() - lastFrameMs_ < kSilentCameraMs; }

    ~RecorderCamera() override { Stop(); }

private:
    std::atomic<int64_t> lastFrameMs_{0};
    UltraCanvas::UltraCanvasVideoRecorder recorder_;
};

} // namespace

std::unique_ptr<CameraCapture> OpenCamera(const std::string& deviceId, int width, int height, int fps,
                                          CameraFrameCallback onFrame, std::string& error) {
    auto camera = std::make_unique<RecorderCamera>();
    if (!camera->Open(deviceId, width, height, fps, std::move(onFrame), error)) return nullptr;
    return camera;
}

std::string FindCamera(const std::string& name) {
    if (name.empty()) return std::string();
    for (const UltraCanvas::VideoDeviceInfo& camera : UltraCanvas::UltraCanvasVideoDevices::ListCameras())
        if (camera.name == name) return camera.id;
    return std::string();
}

} // namespace UltraRtcInternal
