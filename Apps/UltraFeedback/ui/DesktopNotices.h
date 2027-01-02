// Apps/UltraFeedback/ui/DesktopNotices.h
// What a feedback application tells on the desktop while nobody looks at its
// window - an answer of the team's, something new in the team's queue - as
// notifications on the UltraMessage bus. Without the bus (a build or a
// session that has none) nothing is told, and the window's own counts have
// to do.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAFEEDBACK_DESKTOPNOTICES_H
#define ULTRAFEEDBACK_DESKTOPNOTICES_H

#include "UltraCanvasApplication.h"

#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>

namespace UltraFeedback {

class DesktopNotices {
public:
    // Who tells it: `appId` is the identity the desktop knows the
    // application's notifications by, `entry` its desktop entry and the
    // name of its icon ("UltraFeedback"), `category` the sort of notice.
    struct Sender {
        std::string appId, name, entry, category;
    };
    // `onOpen` runs on the UI thread when somebody clicks a notification,
    // with the key it was posted with.
    DesktopNotices(UltraCanvas::UltraCanvasApplication& app, Sender sender, std::function<void(const std::string& key)> onOpen);
    ~DesktopNotices();
    DesktopNotices(const DesktopNotices&) = delete;
    DesktopNotices& operator=(const DesktopNotices&) = delete;

    // `launch`: what a click hands the application when it runs no more
    // (EncodeNotificationQuery). False when it was not told.
    bool Post(const std::string& key, const std::string& summary, const std::string& body, const std::string& launch);

private:
    UltraCanvas::UltraCanvasApplication& app_;
    Sender sender_;
    std::function<void(const std::string&)> onOpen_;
    uint64_t endpoint_ = 0;             // the bus, connected with the first notification
    bool busFailed_ = false;
    std::mutex postedMutex_;
    std::map<std::string, std::string> posted_;   // the notifications posted, by message id: the key of each
};

} // namespace UltraFeedback

#endif // ULTRAFEEDBACK_DESKTOPNOTICES_H
