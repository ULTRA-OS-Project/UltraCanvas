// Apps/ChatCube/ui/ChatCubeAlerts.h
// How ChatCube tells the person a message came while they look elsewhere:
// a short chime, and a notification on the desktop. The taskbar's part
// (the button flashing, the count on it, the count in the title) is the
// window's own - UltraCanvasWindowBase::RequestAttention / SetBadgeCount.
//
//   alerts.PlayChime();                                  // at most every 1.5 s
//   alerts.Notify(conversationId, "Bob", "Are you there?", avatarPath);
//   alerts.Withdraw(conversationId);                     // the chat was opened
//   alerts.onClicked = [](const std::string& conversationId) { ... };
//
// The chime is made here, two soft notes, written once into ChatCube's cache
// folder as a WAV and played from there - no sound file to ship. The
// notification goes on the UltraMessage bus as a `system.notification`
// (which the bus hands to the desktop's notification service: a Windows
// toast, the freedesktop server, macOS's notification centre); one per chat,
// a newer message replacing the one shown, taken away when the chat is
// opened. A click on it comes back over the bus and reaches onClicked on the
// UI thread. A build without UltraMessage, or a session without a bus,
// shows none, and the chime and the taskbar still tell.
//
// Version: 0.2.1 - PlayChime returns at once: the chime plays on a thread of its own
// Version: 0.2.0 - the Windows toast activator (RegisterNotificationActivator): a click on a
//                  notification after its broker's host has quit reaches onClicked too
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace UltraCanvas {
class UltraCanvasAudioPlayer;
}

namespace ChatCube {

class MessageAlerts {
public:
    // cacheFolder: where the chime's WAV is written (UTF-8).
    explicit MessageAlerts(std::string cacheFolder);
    ~MessageAlerts();
    MessageAlerts(const MessageAlerts&) = delete;
    MessageAlerts& operator=(const MessageAlerts&) = delete;

    // The chime; nothing when one played less than 1.5 seconds ago (a
    // burst of messages rings once). Returns at once: the sound plays on a
    // thread of its own.
    void PlayChime();

    // A notification for the chat `key`: `summary` its heading (who, and
    // where), `body` the message, `icon` a picture file or "" (ChatCube's).
    // Replaces the one shown for the same chat. False without a bus.
    bool Notify(const std::string& key, const std::string& summary, const std::string& body,
                const std::string& icon);
    // Takes the chat's notification away, if one is shown.
    void Withdraw(const std::string& key);

    // A click on a notification: its chat, on the UI thread.
    std::function<void(const std::string& key)> onClicked;

private:
    bool Connect();
    void Disconnect();
    std::string ChimePath();
    void ChimeLoop();               // the chime's thread
    void Ring();                    // on it: the chime from its start

    std::string cacheFolder_;
    std::chrono::steady_clock::time_point lastChime_{};    // the UI thread's
    // The chime's thread, started by the first chime. The player and its
    // WAV file are its alone.
    std::thread chimeThread_;
    std::mutex chimeMutex_;
    std::condition_variable chimeWake_;
    bool chimeWanted_ = false;      // under chimeMutex_
    bool chimeStop_ = false;        // under chimeMutex_
    std::shared_ptr<UltraCanvas::UltraCanvasAudioPlayer> chime_;
    bool chimeWritten_ = false;

    uint64_t endpoint_ = 0;         // the bus endpoint (UltraMsgHandle), 0 none
    bool busFailed_ = false;        // no bus in this session: not asked again
    std::mutex mutex_;              // shown_, read on the bus thread
    std::map<std::string, std::string> shown_;   // chat -> bus id of its notification
};

} // namespace ChatCube
