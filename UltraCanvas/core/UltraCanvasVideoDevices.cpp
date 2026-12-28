// core/UltraCanvasVideoDevices.cpp
// Camera device enumeration + permission, delegating to the active backend
// Version: 0.2.0 - SetCameraBackend: the cameras of another backend, for a test
// Version: 0.1.1 - RequestCameraPermission answers on the UI thread whatever the backend's thread is
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasVideoDevices.h"
#include "UltraCanvasApplication.h"
#include "../libspecific/Video/IVideoBackend.h"

#include <utility>

namespace UltraCanvas {

namespace {
IVideoBackend* givenBackend = nullptr;
}

IVideoBackend* GetCameraBackend() { return givenBackend ? givenBackend : GetVideoBackend(); }
void SetCameraBackend(IVideoBackend* backend) { givenBackend = backend; }

std::vector<VideoDeviceInfo> UltraCanvasVideoDevices::ListCameras() {
    if (auto* b = GetCameraBackend()) return b->ListCameras();
    return {};
}

VideoDeviceInfo UltraCanvasVideoDevices::GetDefaultCamera() {
    if (auto* b = GetCameraBackend()) return b->GetDefaultCamera();
    return {};
}

CameraPermission UltraCanvasVideoDevices::GetCameraPermission() {
    if (auto* b = GetCameraBackend()) return b->GetCameraPermission();
    return CameraPermission::Denied;
}

void UltraCanvasVideoDevices::RequestCameraPermission(std::function<void(bool)> callback) {
    // Apple's answer comes on a queue of its own, the others' at once: the
    // caller gets every one of them the same way.
    auto answer = [callback = std::move(callback)](bool granted) {
        if (!callback) return;
        if (auto* app = UltraCanvasApplicationBase::GetCurrent())
            app->PostToUIThread([callback, granted]() { callback(granted); });
        else
            callback(granted);
    };
    if (auto* b = GetCameraBackend()) b->RequestCameraPermission(std::move(answer));
    else answer(false);
}

std::string UltraCanvasVideoDevices::GetBackendName() {
    if (auto* b = GetCameraBackend()) return b->GetName();
    return "null";
}

bool UltraCanvasVideoDevices::IsAvailable() {
    auto* b = GetCameraBackend();
    return b && b->GetName() != "null";
}

} // namespace UltraCanvas
