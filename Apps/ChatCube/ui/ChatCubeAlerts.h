// Apps/ChatCube/ui/ChatCubeAlerts.h
// How ChatCube tells the person something came while they look elsewhere: a
// notification on the desktop - of a message, or of someone calling. The
// sound is ChatCubeSounds'; the taskbar's part (the button flashing, the
// count on it, the count in the title) is the window's own -
// UltraCanvasWindowBase::RequestAttention / SetBadgeCount.
//
//   alerts.Notify(conversationId, "Bob", "Are you there?", avatarPath);
//   alerts.Withdraw(conversationId);                     // the chat was opened
//   alerts.onClicked = [](const std::string& conversationId) { ... };
//
//   alerts.NotifyCall("call:" + callId, contactId, "Bob is calling", "Video call", avatarPath);
//   alerts.onAction = [](const std::string& key, const std::string& action) { ... };   // "accept", "decline"
//   alerts.Withdraw("call:" + callId);                   // answered, declined, given up
//
// The notification goes on the UltraMessage bus as a `system.notification`
// (which the bus hands to the desktop's notification service: a Windows
// toast, the freedesktop server, macOS's notification centre); one per chat,
// a newer message replacing the one shown, taken away when the chat is
// opened. A call's stays until the call is answered or over (its urgency is
// "critical", which a notification service does not time out) and carries
// two buttons where the service shows buttons. A click comes back over the
// bus and reaches onClicked or onAction on the UI thread. A build without
// UltraMessage, or a session without a bus, shows none, and the sound and
// the taskbar still tell.
//
// Version: 0.3.0 - NotifyCall and onAction: someone calling, with Accept and Decline; the chime is
//                  ChatCubeSounds' now (PlayChime is gone)
// Version: 0.2.1 - PlayChime returns at once: the chime plays on a thread of its own
// Version: 0.2.0 - the Windows toast activator (RegisterNotificationActivator): a click on a
//                  notification after its broker's host has quit reaches onClicked too
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>

namespace ChatCube {

class MessageAlerts {
public:
    MessageAlerts();
    ~MessageAlerts();
    MessageAlerts(const MessageAlerts&) = delete;
    MessageAlerts& operator=(const MessageAlerts&) = delete;

    // A notification for the chat `key`: `summary` its heading (who, and
    // where), `body` the message, `icon` a picture file or "" (ChatCube's).
    // Replaces the one shown for the same chat. False without a bus.
    bool Notify(const std::string& key, const std::string& summary, const std::string& body,
                const std::string& icon);
    // Someone calls: a notification under `key` (the call's own, not a
    // chat's) that stays until Withdraw, with Accept and Decline on it.
    // `chat` is the caller's chat, which a click on the notification itself
    // opens (onClicked). False without a bus.
    bool NotifyCall(const std::string& key, const std::string& chat, const std::string& summary,
                    const std::string& body, const std::string& icon);
    // Takes the notification of `key` away, if one is shown.
    void Withdraw(const std::string& key);

    // A click on a notification: its chat, on the UI thread.
    std::function<void(const std::string& chat)> onClicked;
    // A button on a call's notification: the call's key and "accept" or
    // "decline", on the UI thread.
    std::function<void(const std::string& key, const std::string& action)> onAction;

private:
    // What is shown for a key.
    struct Shown {
        std::string id;         // the bus id of its notification
        std::string chat;       // the chat a click opens
    };
    bool Connect();
    void Disconnect();
    bool Post(const std::string& key, const std::string& chat, const std::string& summary, const std::string& body,
              const std::string& icon, bool call);
    // A click, from the bus or the toast activator, on the UI thread.
    void Clicked(const std::string& key, const std::string& chat, const std::string& action);

    uint64_t endpoint_ = 0;         // the bus endpoint (UltraMsgHandle), 0 none
    bool busFailed_ = false;        // no bus in this session: not asked again
    std::mutex mutex_;              // shown_, read on the bus thread
    std::map<std::string, Shown> shown_;
};

} // namespace ChatCube
