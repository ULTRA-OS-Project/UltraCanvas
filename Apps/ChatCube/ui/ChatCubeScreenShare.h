// Apps/ChatCube/ui/ChatCubeScreenShare.h
// ChatCube - the screen shared in a call: an area of the screen (a monitor,
// a window's rectangle, an area dragged) captured about ten times a second on
// a thread of its own and handed to the call (UltraIM_SendCallScreenFrame)
// Version: 1.1.0 - Follow: a window's rectangle looked up each second, the capture going where it moved and
//                  the call told its new size
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ChatCube {

class ChatCubeScreenShare {
public:
    // Every picture sent, as RGBA (rows top first, width * 4 bytes per row),
    // on the capture thread: for the self view (UltraCanvasVideoTile::PushFrame).
    using Preview = std::function<void(const uint8_t* rgba, int width, int height)>;
    // The screen could no longer be captured: once, on the capture thread,
    // which then ends. The reason, in words for the status line.
    using Failed = std::function<void(const std::string& reason)>;

    static constexpr int kFramesPerSecond = 10;
    // A capture failing this many times in a row ends the share (a passing
    // hiccup of the window system does not).
    static constexpr int kFailuresToStop = 5;
    // A window followed is looked up this often.
    static constexpr int kFollowEveryMs = 1000;
    // The followed window has another size: on the capture thread, which
    // sends pictures of it meanwhile (the call fits them to its size).
    using Resized = std::function<void(int width, int height)>;

    ChatCubeScreenShare() = default;
    ~ChatCubeScreenShare();
    ChatCubeScreenShare(const ChatCubeScreenShare&) = delete;
    ChatCubeScreenShare& operator=(const ChatCubeScreenShare&) = delete;

    // `area` in the capture's pixels (UltraCanvasDesktopShell::CaptureScreenArea).
    // False when it is already running or the area is empty.
    bool Start(const std::string& providerId, const std::string& callId, const UltraCanvas::Rect2Di& area,
               Preview preview, Failed onFailed);
    // Before Start: the area is window `windowId`'s (UltraCanvasDesktopShell),
    // followed - moved, the capture goes with it, kept on `desktop` (the
    // whole screen, capture pixels; empty for no limit); resized, `onResized`
    // is told; closed, the share ends (Failed). 0: an area that stays.
    void Follow(uint64_t windowId, const UltraCanvas::Rect2Di& desktop, Resized onResized);
    // Waits for the thread: once this returns, neither callback runs again.
    void Stop();
    bool IsRunning() const { return thread_.joinable(); }
    UltraCanvas::Rect2Di Area() const;

    // BGRX (the capture's layout, `stride` bytes per row) to RGBA, opaque,
    // rows packed: what the call takes.
    static void ToRgba(const uint8_t* bgrx, int width, int height, int stride, std::vector<uint8_t>& rgba);

private:
    void Run();

    std::string providerId_;
    std::string callId_;
    mutable std::mutex areaMutex_;
    UltraCanvas::Rect2Di area_;
    uint64_t windowId_ = 0;
    UltraCanvas::Rect2Di desktop_;
    Resized onResized_;
    // The followed window's rectangle now, kept on the desktop; false when it
    // is gone (`area` as it was)
    bool Lookup(UltraCanvas::Rect2Di& area) const;
    Preview preview_;
    Failed onFailed_;
    std::atomic<bool> stop_{false};
    std::thread thread_;
};

} // namespace ChatCube
