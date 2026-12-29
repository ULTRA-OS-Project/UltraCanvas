// Apps/ChatCube/ui/ChatCubeAlerts.cpp
// The desktop notification of a new message and of someone calling (ChatCubeAlerts.h).
// Version: 0.3.0 - NotifyCall: a call's notification, with Accept and Decline (onAction); the chime moved to
//                  ChatCubeSounds
// Version: 0.2.2 - the chime plays on a thread of its own (ChimeLoop): the sound device's answers no longer
//                  hold up the window
// Version: 0.2.1 - the notification names ChatCube's own icon apart (appIcon): Windows heads its toasts
//                  with it, and a balloon that cannot draw the portrait (a JPEG) shows it, not the
//                  icon of the program hosting the broker (UltraDesktop's)
// Version: 0.2.0 - the toast activator: a click on a Windows notification after the broker's host
//                  has quit (or ChatCube itself) still opens the chat, from the notification's launch
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeAlerts.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasNotificationActivation.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifdef CHATCUBE_HAVE_ULTRAMESSAGE
#include "UltraMessage/UltraMessage.h"
#include "UltraMessage/UltraMessageEndpoint.h"
#endif

#include <iostream>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr const char* kAppId = "org.ultraos.chatcube";

} // namespace

MessageAlerts::MessageAlerts() {
    // A click on a notification once the program that showed it has quit
    // (Windows: the toast waits in the Action Center, and Windows starts
    // ChatCube for it): the chat, and a call's key, are in the
    // notification's launch string. Elsewhere the click comes over the bus
    // (Connect) and this does nothing.
    RegisterNotificationActivator(kAppId, [this](const NotificationActivation& click) {
        const auto fields = DecodeNotificationQuery(click.launch);
        const auto chat = fields.find("chat");
        const auto call = fields.find("call");
        Clicked(call != fields.end() ? call->second : std::string(),
                chat != fields.end() ? chat->second : std::string(), click.actionId);
    });
}

MessageAlerts::~MessageAlerts() {
    Disconnect();
}

void MessageAlerts::Clicked(const std::string& key, const std::string& chat, const std::string& action) {
    // A button of a call's notification; anything else opens the chat.
    if (!key.empty() && (action == "accept" || action == "decline")) {
        if (onAction) onAction(key, action);
        return;
    }
    if (!chat.empty() && onClicked) onClicked(chat);
}

bool MessageAlerts::Connect() {
#ifdef CHATCUBE_HAVE_ULTRAMESSAGE
    if (busFailed_) return false;
    if (endpoint_ != 0 && UltraMsg_IsConnected(static_cast<UltraMsgHandle>(endpoint_))) return true;
    endpoint_ = 0;
    UltraMsgConnectOptions options;
    options.appId = kAppId;
    options.displayName = "ChatCube";
    options.deliverOnUIThread = false;   // its one subscription runs on the bus thread
    UltraMsgResult error;
    const UltraMsgHandle handle = UltraMsg_Connect(options, &error);
    if (handle == UltraMsgInvalidHandle) {
        // No bus in this session: the chime and the taskbar have to do.
        busFailed_ = true;
        std::cerr << "ChatCube: no notifications on the desktop: " << error.message << "\n";
        return false;
    }
    endpoint_ = static_cast<uint64_t>(handle);
    // A click on one of ChatCube's notifications comes back naming it.
    UltraMsgSubscribeOptions subscribe;
    subscribe.onWorkerThread = true;
    UltraMsg_Subscribe(handle, UltraMsgTopics::SystemNotificationAction,
                       [this](const UltraMsgMessage& m) {
                           const JSONValue* id = m.body.Find("notificationId");
                           if (!id || !id->IsString()) return;
                           const JSONValue* actionId = m.body.Find("actionId");
                           const std::string action = actionId && actionId->IsString() ? actionId->GetString()
                                                                                       : std::string("default");
                           std::string key, chat;
                           {
                               std::lock_guard<std::mutex> lock(mutex_);
                               for (const auto& [shownKey, shown] : shown_) {
                                   if (shown.id != id->GetString()) continue;
                                   key = shownKey;
                                   chat = shown.chat;
                               }
                           }
                           if (key.empty()) return;
                           if (auto* app = UltraCanvasApplicationBase::GetCurrent())
                               app->PostToUIThread([this, key, chat, action]() { Clicked(key, chat, action); });
                       },
                       subscribe);
    return true;
#else
    return false;
#endif
}

void MessageAlerts::Disconnect() {
#ifdef CHATCUBE_HAVE_ULTRAMESSAGE
    if (endpoint_ != 0) UltraMsg_Disconnect(static_cast<UltraMsgHandle>(endpoint_));
#endif
    endpoint_ = 0;
}

bool MessageAlerts::Notify(const std::string& key, const std::string& summary, const std::string& body,
                           const std::string& icon) {
    return Post(key, key, summary, body, icon, false);
}

bool MessageAlerts::NotifyCall(const std::string& key, const std::string& chat, const std::string& summary,
                               const std::string& body, const std::string& icon) {
    return Post(key, chat, summary, body, icon, true);
}

bool MessageAlerts::Post(const std::string& key, const std::string& chat, const std::string& summary,
                         const std::string& body, const std::string& icon, bool call) {
#ifdef CHATCUBE_HAVE_ULTRAMESSAGE
    if (!Connect()) return false;
    UltraMessage::SystemNotification n;
    n.appId = kAppId;
    n.appName = "ChatCube";
    n.category = call ? "call.incoming" : "im.received";
    // A call's stays until it is answered or over: a notification service
    // does not time a critical one out.
    if (call) n.urgency = "critical";
    n.summary = summary;
    n.body = body;
    // The picture: the sender's portrait, else ChatCube's logo; ChatCube's
    // own icon apart, for what heads the notification.
    const std::string appIcon = NormalizePath(GetResourcesDir() + "media/appicon/ChatCube.png");
    n.icon = !icon.empty() ? icon : appIcon;
    n.appIcon = appIcon;
    if (call) n.actions = {{"accept", Tr("Accept")}, {"decline", Tr("Decline")}, {"default", Tr("Open")}};
    else n.actions = {{"default", Tr("Open")}};
    // For the toast activator.
    n.launch = call ? EncodeNotificationQuery({{"chat", chat}, {"call", key}})
                    : EncodeNotificationQuery({{"chat", chat}});
    JSONValue message = UltraMessage::MakeSystemNotification(n);
    // The desktop entry (ChatCube.desktop) lets the notification server name
    // and badge the notification as ChatCube's.
    message.Set("desktopEntry", "ChatCube");
    UltraMsgSendOptions options;
    options.flags = UltraMsgFlag_NoJournal;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = shown_.find(key);
        if (it != shown_.end()) {
            options.flags |= UltraMsgFlag_Replace;
            options.replaces = it->second.id;
        }
    }
    std::string id;
    const UltraMsgResult r = UltraMsg_Post(static_cast<UltraMsgHandle>(endpoint_), UltraMsgTopics::SystemNotification,
                                           message, options, &id);
    if (!r) {
        Disconnect();
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    shown_[key] = Shown{id, chat};
    return true;
#else
    (void)key;
    (void)chat;
    (void)summary;
    (void)body;
    (void)icon;
    (void)call;
    return false;
#endif
}

void MessageAlerts::Withdraw(const std::string& key) {
#ifdef CHATCUBE_HAVE_ULTRAMESSAGE
    std::string id;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = shown_.find(key);
        if (it == shown_.end()) return;
        id = it->second.id;
        shown_.erase(it);
    }
    if (endpoint_ == 0 || !UltraMsg_IsConnected(static_cast<UltraMsgHandle>(endpoint_))) return;
    JSONValue body = JSONValue::MakeObject();
    body.Set("notificationId", id);
    body.Set("reason", "read");
    UltraMsgSendOptions options;
    options.flags = UltraMsgFlag_NoJournal;
    UltraMsg_Post(static_cast<UltraMsgHandle>(endpoint_), UltraMsgTopics::SystemNotificationDismissed, body,
                  options, nullptr);
#else
    (void)key;
#endif
}

} // namespace ChatCube
