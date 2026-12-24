// Apps/ChatCube/ui/ChatCubeScreenShare.cpp
// ChatCube - the screen shared in a call, captured on a thread of its own
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework

#include "ChatCubeScreenShare.h"

#include "UltraCanvasDesktopShell.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraIM/UltraIMCore.h"

#include <chrono>
#include <cstring>

namespace ChatCube {

using namespace UltraCanvas;

ChatCubeScreenShare::~ChatCubeScreenShare() {
    Stop();
}

bool ChatCubeScreenShare::Start(const std::string& providerId, const std::string& callId, const Rect2Di& area,
                                Preview preview, Failed onFailed) {
    if (IsRunning() || area.width < 2 || area.height < 2) return false;
    providerId_ = providerId;
    callId_ = callId;
    area_ = area;
    preview_ = std::move(preview);
    onFailed_ = std::move(onFailed);
    stop_.store(false);
    thread_ = std::thread([this]() { Run(); });
    return true;
}

void ChatCubeScreenShare::Stop() {
    stop_.store(true);
    if (thread_.joinable()) thread_.join();
}

void ChatCubeScreenShare::ToRgba(const uint8_t* bgrx, int width, int height, int stride, std::vector<uint8_t>& rgba) {
    rgba.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    for (int row = 0; row < height; ++row) {
        const uint8_t* src = bgrx + static_cast<size_t>(row) * static_cast<size_t>(stride);
        uint8_t* dst = rgba.data() + static_cast<size_t>(row) * static_cast<size_t>(width) * 4;
        for (int col = 0; col < width; ++col, src += 4, dst += 4) {
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
            dst[3] = 255;       // the fourth byte of a capture means nothing
        }
    }
}

void ChatCubeScreenShare::Run() {
    using clock = std::chrono::steady_clock;
    const auto interval = std::chrono::milliseconds(1000 / kFramesPerSecond);
    auto next = clock::now();
    DesktopScreenImage shot;
    std::vector<uint8_t> rgba;
    int failures = 0;
    std::string reason;
    while (!stop_.load()) {
        std::string error;
        if (UltraCanvasDesktopShell::CaptureScreenArea(area_.x, area_.y, area_.width, area_.height, shot, &error) &&
            shot.IsValid()) {
            failures = 0;
            ToRgba(shot.pixels.data(), shot.width, shot.height, shot.stride, rgba);
            UltraIM_SendCallScreenFrame(providerId_, callId_, rgba.data(), shot.width, shot.height);
            if (preview_) preview_(rgba.data(), shot.width, shot.height);
        } else if (++failures >= kFailuresToStop) {
            reason = error.empty() ? Tr("The screen could not be captured.") : error;
            break;
        }
        next += interval;
        const auto now = clock::now();
        if (next > now) {
            // Asleep in short steps, so Stop does not wait a whole picture.
            while (!stop_.load() && clock::now() < next) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        } else {
            next = now;     // the capture is slower than the rate: no catching up
        }
    }
    if (!reason.empty() && onFailed_) onFailed_(reason);
}

} // namespace ChatCube
