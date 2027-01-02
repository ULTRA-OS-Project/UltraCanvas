// Apps/UltraFeedback/ui/DesktopNotices.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "DesktopNotices.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"
#ifdef ULTRAFEEDBACK_HAVE_ULTRAMESSAGE
#include "UltraMessage/UltraMessage.h"
#include "UltraMessage/UltraMessageEndpoint.h"
#endif

#include <utility>

using namespace UltraCanvas;

namespace UltraFeedback {

DesktopNotices::DesktopNotices(UltraCanvasApplication& app, Sender sender, std::function<void(const std::string& key)> onOpen)
    : app_(app), sender_(std::move(sender)), onOpen_(std::move(onOpen)) {}

DesktopNotices::~DesktopNotices() {
#ifdef ULTRAFEEDBACK_HAVE_ULTRAMESSAGE
    if (endpoint_ != 0) UltraMsg_Disconnect(static_cast<UltraMsgHandle>(endpoint_));
#endif
}

bool DesktopNotices::Post(const std::string& key, const std::string& summary, const std::string& text, const std::string& launch) {
#ifdef ULTRAFEEDBACK_HAVE_ULTRAMESSAGE
    if (busFailed_) return false;
    if (endpoint_ == 0 || !UltraMsg_IsConnected(static_cast<UltraMsgHandle>(endpoint_))) {
        endpoint_ = 0;
        UltraMsgConnectOptions options;
        options.appId = sender_.appId;
        options.displayName = sender_.name;
        options.deliverOnUIThread = false;   // its one subscription runs on the bus thread
        UltraMsgResult error;
        const UltraMsgHandle handle = UltraMsg_Connect(options, &error);
        if (handle == UltraMsgInvalidHandle) {
            busFailed_ = true;   // no bus in this session
            return false;
        }
        endpoint_ = static_cast<uint64_t>(handle);
        UltraMsgSubscribeOptions subscribe;
        subscribe.onWorkerThread = true;
        UltraMsg_Subscribe(handle, UltraMsgTopics::SystemNotificationAction,
                           [this](const UltraMsgMessage& m) {
                               const JSONValue* id = m.body.Find("notificationId");
                               if (!id || !id->IsString()) return;
                               std::string about;
                               {
                                   std::lock_guard<std::mutex> lock(postedMutex_);
                                   const auto it = posted_.find(id->GetString());
                                   if (it == posted_.end()) return;
                                   about = it->second;
                               }
                               app_.PostToUIThread([this, about]() {
                                   if (onOpen_) onOpen_(about);
                               });
                           },
                           subscribe);
    }
    UltraMessage::SystemNotification n;
    n.appId = sender_.appId;
    n.appName = sender_.name;
    n.category = sender_.category;
    n.summary = summary;
    n.body = text;
    n.icon = NormalizePath(GetResourcesDir() + "media/appicon/" + sender_.entry + ".png");
    n.actions = {{"default", Tr("Open")}};
    n.launch = launch;
    JSONValue body = UltraMessage::MakeSystemNotification(n);
    body.Set("desktopEntry", sender_.entry);
    std::string messageId;
    const UltraMsgResult r = UltraMsg_Post(static_cast<UltraMsgHandle>(endpoint_), UltraMsgTopics::SystemNotification, body, {}, &messageId);
    if (!r) {
        UltraMsg_Disconnect(static_cast<UltraMsgHandle>(endpoint_));
        endpoint_ = 0;
        return false;
    }
    std::lock_guard<std::mutex> lock(postedMutex_);
    posted_[messageId] = key;
    return true;
#else
    (void)key;
    (void)summary;
    (void)text;
    (void)launch;
    return false;
#endif
}

} // namespace UltraFeedback
