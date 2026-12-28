// Apps/ChatCube/ui/ChatCubeSettings.cpp
// ChatCube's preferences in <settings folder>/ChatCube/settings.json.
// Version: 0.14.0 - cloud.large-files, cloud.delete-after-days, cloud.told
// Version: 0.13.0 - handling.translate.offered, handling.translate.into
// Version: 0.12.0 - handling.copy-messages.bar, handling.copy-messages.menu
// Version: 0.11.0 - messages.markdown (words written in Markdown shown formatted)
// Version: 0.10.0 - display.video-share (25 to 90 percent)
// Version: 0.9.0 - handling.video-previews (never, 10mb, 50mb, always)
// Version: 0.8.0 - handling.transfer-images (optimize, ask, original)
// Version: 0.7.0 - ChatMarks under "chats.muted" too
// Version: 0.6.0 - alerts.sound, alerts.desktop, alerts.taskbar
// Version: 0.5.0 - the magnification glass (display.magnifier.*)
// Version: 0.4.0 - features.<key> (field, menu, off) and features.emoji-set
// Version: 0.3.1 - ChatMarks under "chats.pinned" and "chats.unread"
// Version: 0.3.0 - the relay server (networks.relay)
// Version: 0.2.0 - the look is system, light or dark
// Version: 0.1.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeSettings.h"

#include "UltraCanvasAppSettings.h"
#include "UltraCanvasScreenAreaPicker.h"   // the magnification glass's limits
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>

namespace ChatCube {

namespace {

constexpr const char* kApp = "ChatCube";

const char* DateStyleKey(DateStyle style) {
    switch (style) {
        case DateStyle::YearMonthDay: return "ymd";
        case DateStyle::MonthDayYear: return "mdy";
        case DateStyle::DayMonthYear: break;
    }
    return "dmy";
}

const char* PictureTransferKey(PictureTransfer transfer) {
    switch (transfer) {
        case PictureTransfer::Ask: return "ask";
        case PictureTransfer::Original: return "original";
        case PictureTransfer::Optimize: break;
    }
    return "optimize";
}

PictureTransfer PictureTransferFromKey(const std::string& key) {
    if (key == "ask") return PictureTransfer::Ask;
    if (key == "original") return PictureTransfer::Original;
    return PictureTransfer::Optimize;
}

const char* VideoPreviewsKey(VideoPreviews choice) {
    switch (choice) {
        case VideoPreviews::Off: return "never";
        case VideoPreviews::UpTo50MB: return "50mb";
        case VideoPreviews::AnySize: return "always";
        case VideoPreviews::UpTo10MB: break;
    }
    return "10mb";
}

VideoPreviews VideoPreviewsFromKey(const std::string& key) {
    if (key == "never") return VideoPreviews::Off;
    if (key == "50mb") return VideoPreviews::UpTo50MB;
    if (key == "always") return VideoPreviews::AnySize;
    return VideoPreviews::UpTo10MB;
}

DateStyle DateStyleFromKey(const std::string& key) {
    if (key == "ymd") return DateStyle::YearMonthDay;
    if (key == "mdy") return DateStyle::MonthDayYear;
    return DateStyle::DayMonthYear;
}

} // namespace

long long VideoPreviewLimit(VideoPreviews choice) {
    switch (choice) {
        case VideoPreviews::Off: return 0;
        case VideoPreviews::UpTo10MB: return 10LL * 1024 * 1024;
        case VideoPreviews::UpTo50MB: return 50LL * 1024 * 1024;
        case VideoPreviews::AnySize: break;
    }
    return -1;
}

void Settings::Load() {
    UltraCanvas::UltraCanvasAppSettings file(kApp);
    file.Load();                // a missing file: the defaults below
    const Settings defaults;
    look = file.GetString("appearance.look", defaults.look);
    if (look != "light" && look != "dark") look = "system";
    clock24 = file.GetString("appearance.clock", defaults.clock24 ? "24h" : "12h") != "12h";
    dateStyle = DateStyleFromKey(file.GetString("appearance.date", DateStyleKey(defaults.dateStyle)));
    ctrlEnterSends = file.GetString("messages.send-key", defaults.ctrlEnterSends ? "ctrl-enter" : "enter")
                     == "ctrl-enter";
    sendTyping = file.GetBool("messages.send-typing", defaults.sendTyping);
    showTyping = file.GetBool("messages.show-typing", defaults.showTyping);
    showMarkdown = file.GetBool("messages.markdown", defaults.showMarkdown);
    alertSound = file.GetBool("alerts.sound", defaults.alertSound);
    alertDesktop = file.GetBool("alerts.desktop", defaults.alertDesktop);
    alertTaskbar = file.GetBool("alerts.taskbar", defaults.alertTaskbar);
    pictureTransfer = PictureTransferFromKey(
        file.GetString("handling.transfer-images", PictureTransferKey(defaults.pictureTransfer)));
    videoPreviews = VideoPreviewsFromKey(
        file.GetString("handling.video-previews", VideoPreviewsKey(defaults.videoPreviews)));
    copyChoosesFromBar = file.GetBool("handling.copy-messages.bar", defaults.copyChoosesFromBar);
    copyChoosesFromMenu = file.GetBool("handling.copy-messages.menu", defaults.copyChoosesFromMenu);
    translateMessages = file.GetBool("handling.translate.offered", defaults.translateMessages);
    translateInto = file.GetString("handling.translate.into", defaults.translateInto);
    showNearby = file.GetBool("networks.show-nearby", defaults.showNearby);
    relayServer = file.GetString("networks.relay", defaults.relayServer);
    cloudFiles = file.GetBool("cloud.large-files", defaults.cloudFiles);
    cloudDeleteAfterDays = std::clamp(file.GetInt("cloud.delete-after-days", defaults.cloudDeleteAfterDays), 0, 3650);
    cloudTold = file.GetBool("cloud.told", defaults.cloudTold);
    for (Feature f : kAllFeatures) {
        features.Set(f, PlaceFromKey(file.GetString(std::string("features.") + FeatureKey(f), ""),
                                     defaults.features.Get(f)));
    }
    emojiSet = file.GetString("features.emoji-set", defaults.emojiSet);
    videoShare = std::clamp(file.GetInt("display.video-share", defaults.videoShare), kVideoShareMin, kVideoShareMax);
    magnifierEnabled = file.GetBool("display.magnifier.enabled", defaults.magnifierEnabled);
    magnifierFactor = std::clamp(file.GetInt("display.magnifier.factor", defaults.magnifierFactor),
                                 UltraCanvas::ScreenArea::kMinMagnifierFactor,
                                 UltraCanvas::ScreenArea::kMaxMagnifierFactor);
    magnifierSize = std::clamp(file.GetInt("display.magnifier.size", defaults.magnifierSize),
                               UltraCanvas::ScreenArea::kMinMagnifierSize, UltraCanvas::ScreenArea::kMaxMagnifierSize);
}

bool Settings::Save() const {
    UltraCanvas::UltraCanvasAppSettings file(kApp);
    file.Load();                // keeps whatever else the file holds
    file.Set("appearance.look", look);
    file.Set("appearance.clock", clock24 ? "24h" : "12h");
    file.Set("appearance.date", DateStyleKey(dateStyle));
    file.Set("messages.send-key", ctrlEnterSends ? "ctrl-enter" : "enter");
    file.Set("messages.send-typing", sendTyping);
    file.Set("messages.show-typing", showTyping);
    file.Set("messages.markdown", showMarkdown);
    file.Set("alerts.sound", alertSound);
    file.Set("alerts.desktop", alertDesktop);
    file.Set("alerts.taskbar", alertTaskbar);
    file.Set("handling.transfer-images", PictureTransferKey(pictureTransfer));
    file.Set("handling.video-previews", VideoPreviewsKey(videoPreviews));
    file.Set("handling.copy-messages.bar", copyChoosesFromBar);
    file.Set("handling.copy-messages.menu", copyChoosesFromMenu);
    file.Set("handling.translate.offered", translateMessages);
    file.Set("handling.translate.into", translateInto);
    file.Set("networks.show-nearby", showNearby);
    file.Set("networks.relay", relayServer);
    file.Set("cloud.large-files", cloudFiles);
    file.Set("cloud.delete-after-days", cloudDeleteAfterDays);
    file.Set("cloud.told", cloudTold);
    for (Feature f : kAllFeatures) file.Set(std::string("features.") + FeatureKey(f), PlaceKey(features.Get(f)));
    file.Set("features.emoji-set", emojiSet);
    file.Set("display.video-share", videoShare);
    file.Set("display.magnifier.enabled", magnifierEnabled);
    file.Set("display.magnifier.factor", magnifierFactor);
    file.Set("display.magnifier.size", magnifierSize);
    return file.Save();
}

void ChatMarks::Load() {
    UltraCanvas::UltraCanvasAppSettings file(kApp);
    file.Load();
    const std::vector<std::string> p = file.GetList("chats.pinned");
    const std::vector<std::string> u = file.GetList("chats.unread");
    const std::vector<std::string> m = file.GetList("chats.muted");
    pinned = std::set<std::string>(p.begin(), p.end());
    unread = std::set<std::string>(u.begin(), u.end());
    muted = std::set<std::string>(m.begin(), m.end());
}

bool ChatMarks::Save() const {
    UltraCanvas::UltraCanvasAppSettings file(kApp);
    file.Load();                // keeps the Settings window's keys
    file.Set("chats.pinned", std::vector<std::string>(pinned.begin(), pinned.end()));
    file.Set("chats.unread", std::vector<std::string>(unread.begin(), unread.end()));
    file.Set("chats.muted", std::vector<std::string>(muted.begin(), muted.end()));
    return file.Save();
}

std::string Settings::File() {
    return UltraCanvas::UltraCanvasAppSettings(kApp).File();
}

std::string DateStyleExample(DateStyle style) {
    switch (style) {
        case DateStyle::YearMonthDay: return UltraCanvas::Tr("2026-10-31  (year, month, day)");
        case DateStyle::MonthDayYear: return UltraCanvas::Tr("10/31/2026  (month, day, year)");
        case DateStyle::DayMonthYear: break;
    }
    return UltraCanvas::Tr("31.10.2026  (day, month, year)");
}

} // namespace ChatCube
