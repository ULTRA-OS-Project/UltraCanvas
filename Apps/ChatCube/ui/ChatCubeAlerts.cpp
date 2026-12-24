// Apps/ChatCube/ui/ChatCubeAlerts.cpp
// The chime and the desktop notification of a new message (ChatCubeAlerts.h).
// Version: 0.2.2 - the chime plays on a thread of its own (ChimeLoop): the sound device's answers no longer
//                  hold up the window
// Version: 0.2.1 - the notification names ChatCube's own icon apart (appIcon): Windows heads its toasts
//                  with it, and a balloon that cannot draw the portrait (a JPEG) shows it, not the
//                  icon of the program hosting the broker (UltraDesktop's)
// Version: 0.2.0 - the toast activator: a click on a Windows notification after the broker's host
//                  has quit (or ChatCube itself) still opens the chat, from the notification's launch
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeAlerts.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasAudioPlayer.h"
#include "UltraCanvasNotificationActivation.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifdef CHATCUBE_HAVE_ULTRAMESSAGE
#include "UltraMessage/UltraMessage.h"
#include "UltraMessage/UltraMessageEndpoint.h"
#endif

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr const char* kAppId = "org.ultraos.chatcube";
constexpr auto kChimeGap = std::chrono::milliseconds(1500);

// Two soft notes, the second a fourth above the first, each dying away:
// 16-bit mono PCM at 44.1 kHz in a WAV file.
std::vector<char> MakeChimeWav() {
    constexpr int kRate = 44100;
    struct Note { double hz, start, length; };
    const Note notes[] = {{880.0, 0.0, 0.22}, {1174.66, 0.12, 0.34}};
    const int frames = static_cast<int>(kRate * 0.48);
    std::vector<int16_t> pcm(static_cast<size_t>(frames), 0);
    for (const Note& n : notes) {
        const int from = static_cast<int>(n.start * kRate);
        const int count = static_cast<int>(n.length * kRate);
        for (int i = 0; i < count && from + i < frames; ++i) {
            const double t = static_cast<double>(i) / kRate;
            const double attack = std::min(1.0, t / 0.006);                 // no click at the start
            const double decay = std::exp(-t * 9.0);
            const double tail = std::min(1.0, (n.length - t) / 0.02);       // nor at the end
            const double v = 0.28 * attack * decay * tail *
                             (std::sin(2.0 * 3.14159265358979 * n.hz * t) +
                              0.25 * std::sin(4.0 * 3.14159265358979 * n.hz * t));
            const int sum = pcm[static_cast<size_t>(from + i)] + static_cast<int>(v * 32767.0);
            pcm[static_cast<size_t>(from + i)] = static_cast<int16_t>(std::max(-32767, std::min(32767, sum)));
        }
    }
    std::vector<char> out;
    auto put32 = [&out](uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF)); };
    auto put16 = [&out](uint16_t v) { for (int i = 0; i < 2; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF)); };
    auto tag = [&out](const char* t) { out.insert(out.end(), t, t + 4); };
    const uint32_t dataBytes = static_cast<uint32_t>(pcm.size() * 2);
    tag("RIFF"); put32(36 + dataBytes); tag("WAVE");
    tag("fmt "); put32(16); put16(1); put16(1); put32(kRate); put32(kRate * 2); put16(2); put16(16);
    tag("data"); put32(dataBytes);
    for (int16_t s : pcm) put16(static_cast<uint16_t>(s));
    return out;
}

} // namespace

MessageAlerts::MessageAlerts(std::string cacheFolder) : cacheFolder_(std::move(cacheFolder)) {
    // A click on a notification once the program that showed it has quit
    // (Windows: the toast waits in the Action Center, and Windows starts
    // ChatCube for it): the chat is in the notification's launch string.
    // Elsewhere the click comes over the bus (Connect) and this does nothing.
    RegisterNotificationActivator(kAppId, [this](const NotificationActivation& click) {
        const auto fields = DecodeNotificationQuery(click.launch);
        const auto chat = fields.find("chat");
        if (chat != fields.end() && !chat->second.empty() && onClicked) onClicked(chat->second);
    });
}

MessageAlerts::~MessageAlerts() {
    {
        std::lock_guard<std::mutex> lock(chimeMutex_);
        chimeStop_ = true;
    }
    chimeWake_.notify_one();
    if (chimeThread_.joinable()) chimeThread_.join();
    Disconnect();
}

std::string MessageAlerts::ChimePath() {
    const std::filesystem::path path = PathFromUtf8(cacheFolder_) / "new-message.wav";
    if (!chimeWritten_) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        const std::vector<char> wav = MakeChimeWav();
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file.write(wav.data(), static_cast<std::streamsize>(wav.size()));
        if (!file) return std::string();
        chimeWritten_ = true;
    }
    return PathToUtf8(path);
}

void MessageAlerts::PlayChime() {
    const auto now = std::chrono::steady_clock::now();
    if (lastChime_.time_since_epoch().count() != 0 && now - lastChime_ < kChimeGap) return;
    lastChime_ = now;
    // The sound device is asked on the chime's own thread: opening it the
    // first time, and starting and stopping it, waits for the system's
    // sound server, and the window must not wait with it.
    std::lock_guard<std::mutex> lock(chimeMutex_);
    chimeWanted_ = true;
    if (!chimeThread_.joinable()) chimeThread_ = std::thread([this]() { ChimeLoop(); });
    chimeWake_.notify_one();
}

void MessageAlerts::ChimeLoop() {
    std::unique_lock<std::mutex> lock(chimeMutex_);
    for (;;) {
        chimeWake_.wait(lock, [this]() { return chimeWanted_ || chimeStop_; });
        if (chimeStop_) break;
        chimeWanted_ = false;
        lock.unlock();
        Ring();
        lock.lock();
    }
    lock.unlock();
    // The player goes on the thread that used it.
    if (chime_) chime_->Stop();
    chime_.reset();
}

void MessageAlerts::Ring() {
    if (!chime_) {
        const std::string path = ChimePath();
        if (path.empty()) return;
        auto player = std::make_shared<UltraCanvasAudioPlayer>();
        if (!player->LoadFromFile(path)) return;
        chime_ = player;
    }
    // From its start again: Stop rewinds.
    chime_->Stop();
    chime_->Play();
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
                           std::string key;
                           {
                               std::lock_guard<std::mutex> lock(mutex_);
                               for (const auto& [chat, shownId] : shown_)
                                   if (shownId == id->GetString()) key = chat;
                           }
                           if (key.empty()) return;
                           if (auto* app = UltraCanvasApplicationBase::GetCurrent())
                               app->PostToUIThread([this, key]() {
                                   if (onClicked) onClicked(key);
                               });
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
#ifdef CHATCUBE_HAVE_ULTRAMESSAGE
    if (!Connect()) return false;
    UltraMessage::SystemNotification n;
    n.appId = kAppId;
    n.appName = "ChatCube";
    n.category = "im.received";
    n.summary = summary;
    n.body = body;
    // The picture: the sender's portrait, else ChatCube's logo; ChatCube's
    // own icon apart, for what heads the notification.
    const std::string appIcon = NormalizePath(GetResourcesDir() + "media/appicon/ChatCube.png");
    n.icon = !icon.empty() ? icon : appIcon;
    n.appIcon = appIcon;
    n.actions = {{"default", Tr("Open")}};
    n.launch = EncodeNotificationQuery({{"chat", key}});   // for the toast activator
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
            options.replaces = it->second;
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
    shown_[key] = id;
    return true;
#else
    (void)key;
    (void)summary;
    (void)body;
    (void)icon;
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
        id = it->second;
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
