// core/UltraCanvasVideoRecorder.cpp
// Non-visual video capture engine; wraps a backend capture session
// Version: 0.2.2
// Last Modified: 2026-12-31
// V0.2.2: a camera that fails while it opens is reported once, by Open on its
//   caller's thread; the backend's thread reported it as well, meanwhile.
// V0.2.1: a recorder destroyed with its camera open closes it first, so a frame
//   callback that asks the recorder something meanwhile gets an answer instead
//   of ending the program.
// V0.2.0: the light and the zoom of the open camera; a session reopened for a
//   recording keeps them.
// V0.1.2: the state and the last error may be written from the backend's thread
//   and the caller's at the same time, as when a camera fails to open.
// V0.1.1: Start() reopens the capture session when the chosen output path differs
//   from the one the session was built with, so recording a file after a path-less
//   preview no longer reuses a stale pipeline (0-byte output / hang on Stop()).
// Author: UltraCanvas Framework

#include "UltraCanvasVideoRecorder.h"
#include "../libspecific/Video/IVideoBackend.h"
#include <atomic>
#include <mutex>
#include <utility>
#include <algorithm>
#include <cmath>

namespace UltraCanvas {

namespace {
VideoCaptureParams ToParams(const VideoCaptureConfig& c) {
    VideoCaptureParams p;
    p.cameraId     = c.cameraId;
    p.width        = c.width;
    p.height       = c.height;
    p.frameRate    = c.frameRate;
    p.codec        = c.codec;
    p.container    = c.container;
    p.captureAudio = c.captureAudio;
    p.audioDeviceId= c.audioDeviceId;
    p.videoBitRate = c.videoBitRate;
    p.outputPath   = c.outputPath;
    return p;
}
} // namespace

struct UltraCanvasVideoRecorder::Impl {
    VideoCaptureConfig config;
    std::unique_ptr<IVideoCaptureSession> session;
    // The backend reports on a thread of its own (GStreamer's bus, a capture
    // queue), also while Open fails on the caller's.
    std::atomic<VideoRecordingState> state{VideoRecordingState::Idle};
    mutable std::mutex errorMutex;
    std::string lastError;                  // under errorMutex
    // While Open runs, what the backend reports is kept for it to say.
    bool opening = false;                   // under errorMutex
    std::string openingError;               // under errorMutex

    mutable std::mutex frameMutex;
    UCVideoFramePtr previewFrame;

    bool torchOn = false;
    double zoom = 1.0;

    UltraCanvasVideoRecorder* owner = nullptr;

    void SetState(VideoRecordingState s) {
        if (state.exchange(s) == s) return;
        if (owner->onRecordingStateChanged) owner->onRecordingStateChanged(s);
    }

    // An error from the session, on whichever thread it comes.
    void SessionFailed(const std::string& msg) {
        {
            std::lock_guard<std::mutex> lk(errorMutex);
            if (opening) {
                openingError = msg;
                return;
            }
        }
        Fail(msg);
    }
    void BeginOpening() {
        std::lock_guard<std::mutex> lk(errorMutex);
        opening = true;
        openingError.clear();
    }
    // What was reported meanwhile; from here on errors go out as they come.
    std::string EndOpening() {
        std::lock_guard<std::mutex> lk(errorMutex);
        opening = false;
        return std::exchange(openingError, {});
    }

    std::string LastError() const {
        std::lock_guard<std::mutex> lk(errorMutex);
        return lastError;
    }

    void Fail(const std::string& msg) {
        {
            std::lock_guard<std::mutex> lk(errorMutex);
            lastError = msg;
        }
        SetState(VideoRecordingState::Error);
        if (owner->onError) owner->onError(msg);
    }

    bool Open() {
        Close();
        auto* backend = GetCameraBackend();
        if (!backend) { Fail("No video backend available"); return false; }

        SetState(VideoRecordingState::Preparing);

        CameraPermission perm = backend->GetCameraPermission();
        if (owner->onPermissionChanged) owner->onPermissionChanged(perm);
        if (perm == CameraPermission::Denied || perm == CameraPermission::Restricted) {
            Fail("Camera permission denied");
            return false;
        }

        session = backend->OpenCapture(ToParams(config));
        if (!session) { Fail("Failed to open camera"); return false; }

        IVideoCaptureSession* s = session.get();
        s->onPreviewFrame = [this](UCVideoFramePtr f) {
            {
                std::lock_guard<std::mutex> lk(frameMutex);
                previewFrame = f;
            }
            if (owner->onPreviewFrame) owner->onPreviewFrame(f);
        };
        s->onStarted = [this]() { SetState(VideoRecordingState::Recording); };
        s->onStopped = [this]() {
            SetState(VideoRecordingState::Stopped);
            if (owner->onSaved) owner->onSaved(config.outputPath);
        };
        s->onError = [this](const std::string& msg) { SessionFailed(msg); };

        BeginOpening();
        if (!session->Open()) {
            const std::string reason = EndOpening();
            Fail(reason.empty() ? "Camera open failed" : reason);
            return false;
        }
        SetState(VideoRecordingState::Ready);
        // It opened and failed at once, as a camera does that another program uses
        const std::string reason = EndOpening();
        if (!reason.empty()) Fail(reason);
        return session != nullptr;   // the one told of it may have closed it
    }

    void Close() {
        if (session) { session->Close(); session.reset(); }
        torchOn = false;
        zoom = 1.0;
        {
            std::lock_guard<std::mutex> lk(frameMutex);
            previewFrame.reset();
        }
        state = VideoRecordingState::Idle;
    }

    bool SetTorch(bool on) {
        if (!session || !session->HasTorch() || !session->SetTorch(on)) return false;
        torchOn = on;
        return true;
    }

    bool SetZoom(double factor) {
        if (!session || !std::isfinite(factor)) return false;
        const double wanted = std::clamp(factor, 1.0, std::max(1.0, session->GetMaxZoom()));
        if (wanted == zoom) return true;
        if (!session->SetZoom(wanted)) return false;
        zoom = wanted;
        return true;
    }
};

UltraCanvasVideoRecorder::UltraCanvasVideoRecorder() : impl(std::make_unique<Impl>()) {
    impl->owner = this;
}
UltraCanvasVideoRecorder::UltraCanvasVideoRecorder(const VideoCaptureConfig& cfg)
    : impl(std::make_unique<Impl>()) {
    impl->owner = this;
    impl->config = cfg;
}
// The camera goes first, with everything else still in place: until it has
// stopped, a callback on the backend's thread stores its frame here and may
// ask this recorder for its state.
UltraCanvasVideoRecorder::~UltraCanvasVideoRecorder() { impl->Close(); }

bool UltraCanvasVideoRecorder::Open() { return impl->Open(); }
bool UltraCanvasVideoRecorder::Open(const VideoCaptureConfig& cfg) {
    impl->config = cfg;
    return impl->Open();
}
void UltraCanvasVideoRecorder::Close() { impl->Close(); }
bool UltraCanvasVideoRecorder::IsOpen() const { return impl->session && impl->session->IsOpen(); }

bool UltraCanvasVideoRecorder::Start() {
    // The capture session wires its file-writing branch (encoder/muxer/filesink)
    // from the output path at Open() time. A session opened for preview before a
    // file was chosen has no record branch, and one built for a different target
    // would write to the wrong file — so (re)open whenever the session's built
    // path doesn't match the path we're about to record to. Otherwise Start()
    // would silently record nothing (0-byte output).
    bool needReopen = !IsOpen() ||
                      impl->session->GetParams().outputPath != impl->config.outputPath;
    if (needReopen) {
        // The same camera, as far as the person can tell
        const bool torchOn = impl->torchOn;
        const double zoom = impl->zoom;
        if (!impl->Open()) return false;
        if (torchOn) impl->SetTorch(true);
        impl->SetZoom(zoom);
    }
    return impl->session->Start();
}
bool UltraCanvasVideoRecorder::Pause() {
    if (!impl->session) return false;
    bool ok = impl->session->Pause();
    if (ok) impl->SetState(VideoRecordingState::Paused);
    return ok;
}
bool UltraCanvasVideoRecorder::Resume() {
    if (!impl->session) return false;
    bool ok = impl->session->Resume();
    if (ok) impl->SetState(VideoRecordingState::Recording);
    return ok;
}
bool UltraCanvasVideoRecorder::Stop() {
    if (!impl->session) return false;
    return impl->session->Stop();
}

UCVideoFramePtr UltraCanvasVideoRecorder::GetPreviewFrame() const {
    std::lock_guard<std::mutex> lk(impl->frameMutex);
    return impl->previewFrame;
}

bool UltraCanvasVideoRecorder::HasTorch() const { return impl->session && impl->session->HasTorch(); }
bool UltraCanvasVideoRecorder::SetTorch(bool on) { return impl->SetTorch(on); }
bool UltraCanvasVideoRecorder::IsTorchOn() const { return impl->torchOn; }
double UltraCanvasVideoRecorder::GetMaxZoom() const {
    return impl->session ? std::max(1.0, impl->session->GetMaxZoom()) : 1.0;
}
bool UltraCanvasVideoRecorder::SetZoom(double factor) { return impl->SetZoom(factor); }
double UltraCanvasVideoRecorder::GetZoom() const { return impl->zoom; }

VideoRecordingState UltraCanvasVideoRecorder::GetState() const { return impl->state; }
double UltraCanvasVideoRecorder::GetElapsed() const {
    return impl->session ? impl->session->GetElapsed() : 0.0;
}
std::string UltraCanvasVideoRecorder::GetLastError() const { return impl->LastError(); }
const VideoCaptureConfig& UltraCanvasVideoRecorder::GetConfig() const { return impl->config; }

void UltraCanvasVideoRecorder::SetConfig(const VideoCaptureConfig& cfg) { impl->config = cfg; }
void UltraCanvasVideoRecorder::SetCamera(const std::string& deviceId) { impl->config.cameraId = deviceId; }
void UltraCanvasVideoRecorder::SetOutputPath(const std::string& path) { impl->config.outputPath = path; }

} // namespace UltraCanvas
