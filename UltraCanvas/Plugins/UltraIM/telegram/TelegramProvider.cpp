// Plugins/UltraIM/telegram/TelegramProvider.cpp
// Telegram as an UltraIM provider, on TDLib's JSON interface
// Version: 0.2.18 - EditMessage takes a caption too (editMessageCaption), and tells when Telegram refused
//                   (MessageEditFailed); a picture sent again as a file has the caption as it is by then; a
//                   message still going out keeps the application's client id when the chat is read again
// Version: 0.2.17 - BlockContact, UnblockContact (setMessageSenderBlockList with the main list or none),
//                   FetchBlockedContacts (getBlockedMessageSenders)
// Version: 0.2.16 - Report: reportChat, and what Telegram asks next (an option, a text, the messages)
// Version: 0.2.15 - a group's bans: BlockGroupMember (banChatMember for good, what they wrote kept),
//                   UnblockGroupMember (the status set to left), FetchBlockedMembers (a supergroup's banned,
//                   supergroupMembersFilterBanned; none for a basic group, where a ban is a removal)
// Version: 0.2.14 - when someone was last online: was_online of userStatusOffline (Telegram gives no time for
//                   one who hides it, only "recently" and the like)
// Version: 0.2.13 - HasStoredSession no longer opens the vault each time (DeviceKeyVault::Holds)
// Version: 0.2.12 - reacting: SetReaction (addMessageReaction, removeMessageReaction) and what a message
//                   takes (getMessageAvailableReactions); which reactions are our own (ownReactions)
// Version: 0.2.11 - reactions: a message's emoji and their counts from its interaction_info (a paid one
//                   as a star; a Premium custom emoji, which has no character, left out), and a
//                   MessageUpdate when updateMessageInteractionInfo changes them
// Version: 0.2.10 - the media requests follow the loaded TDLib's version (Request::SetNestedMedia): 1.8.65
//                   and later read a photo's, a video's, a file's and a voice note's file inside an object of
//                   its own, and refused every one ChatCube sent ("400 InputFile is not specified")
// Version: 0.2.9 - SendImage follows UltraIMSendOptions::picture: the original as a file (Telegram
//                  compresses every photo again), a picture the application prepared as the photo it is
// Version: 0.2.8 - SendImage sends what Telegram takes as a photo: a JPEG of at most 2560 pixels a side
//                  from the application's preview maker (the picture itself when it is a small JPEG or
//                  PNG), with its size; an animation, or a shape of more than 20 to 1, as a file; and a
//                  photo Telegram refuses all the same goes again as a file under the same client id
//                  (photoFallbacks_, SendPictureAsFile) instead of being reported as not sent
// Version: 0.2.7 - FlushDownloads takes nothing off its queues while the client is not open: what was
//                  asked for then was dropped; a new session starts with no file of the last one's
// Version: 0.2.6 - OnDownloadFailed: a profile picture's download that failed is tried again - at once,
//                  then twice more with the next pass (FlushDownloads) after a pause; after that its
//                  user or chat forgets the file, so the next update that names it asks again
// Version: 0.2.5 - a message that was not sent says why: TDLib's error (code and words) rides on the
//                  MessageDelivered event's errorText, from a refused send and from updateMessageSendFailed
// Version: 0.2.4 - FetchMessages reads TDLib's database first (only_local) and asks the network only
//                  for what it does not hold: a chat opens without waiting on round trips
// Version: 0.2.3 - a Lottie sticker's file (.tgs) is fetched by itself, as a picture's is, for the app to play
// Version: 0.2.2 - an animated emoji (messageAnimatedEmoji) comes as a sticker: its preview picture, or
//                  its emoji; a sticker's preview that is an animation itself is not fetched
// Version: 0.2.1 - a failed step sets the connection state before it answers the caller (SetState, then
//                  Finish), so the caller reads the new state at once
// Version: 0.2.0 - the shared proxy setting reaches TDLib: told before its parameters (addProxy /
//                  disableProxy), followed while the session is open, the proxies it no longer uses
//                  taken out of its database; a proxy it cannot use fails the sign-in, or takes
//                  Telegram off the network until the setting changes; "connecting to the proxy" names it
// Version: 0.1.10 - TransferProgress while a photo, video, file or voice note goes out or comes in
// Version: 0.1.9 - SendVoiceNote: an Ogg Opus recording as Telegram's own voice message, with its length
// Version: 0.1.8 - a supergroup's members (the first 200), its creator and its member count
// Version: 0.1.7 - a group renamed, members added and taken out, a group left and a private chat deleted;
//                  a basic group's members and creator on its conversation (getBasicGroupFullInfo)
// Version: 0.1.6 - a file sent that is a picture (an SVG drawing) goes with its preview picture too
// Version: 0.1.5 - a video sent goes with its preview picture (UltraIM_MakePreview)
// Version: 0.1.4 - avatars; photos, videos, files and stickers with their files (downloadFile, updateFile);
//                  SendImage, SendVideo, SendFile; DownloadAttachment
// Version: 0.1.2 - where the code went said plainly; the code asked for another way (resendAuthenticationCode)
// Version: 0.1.1 - TDLib's connection state reported while signing in; a step TDLib does not
//                  answer times out instead of hanging; TDLib's own log in the data folder
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "TelegramProvider.h"
#include "TelegramRequests.h"

#include "UltraCanvasDebug.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#include "UltraCrypt/UltraCryptCore.h"
#include "UltraIM/UltraIMCore.h"
#ifdef ULTRACANVAS_HAS_NET
#include "UltraNet/UltraNetCore.h"      // the proxy setting (UltraNet_ResolveTunnelProxy)
#endif

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <system_error>

// The application's API credentials (my.telegram.org), when the build has
// them (CMake: ULTRAIM_TELEGRAM_API_ID / ULTRAIM_TELEGRAM_API_HASH).
#ifndef ULTRAIM_TELEGRAM_API_ID
#define ULTRAIM_TELEGRAM_API_ID 0
#endif
#ifndef ULTRAIM_TELEGRAM_API_HASH
#define ULTRAIM_TELEGRAM_API_HASH ""
#endif

namespace UltraIMTelegram {

using UltraCanvas::JSONValue;

namespace {

constexpr size_t kRecentCap = 300;      // messages kept per chat in memory
// downloadFile priorities (1 lowest .. 32): what the application waits for
// first, then what a message brings by itself, then profile pictures.
constexpr int32_t kPriorityAsked = 32;
constexpr int32_t kPriorityMedia = 8;
constexpr int32_t kPriorityAvatar = 4;
// A profile picture that could not be fetched is tried this often again:
// the first time at once, the others no sooner than this after the last.
constexpr int kAvatarRetries = 3;
constexpr std::chrono::seconds kAvatarRetryPause{30};
constexpr int32_t kSupergroupMembersPage = 200;   // a supergroup's members asked for: TDLib's most per call
constexpr int32_t kBlockedPage = 100;             // the people blocked asked for: TDLib's most per call
// A photo's size to fetch: the smallest whose longer side is at least this
// (TDLib's "x", 800), else the largest there is.
constexpr int64_t kPhotoSide = 800;

// Telegram's paid reaction (Telegram Stars), shown as a star.
const std::string kPaidReaction = "\xE2\xAD\x90";
constexpr int32_t kReactionsPerRow = 8;   // as TDLib sorts them for: the first row are those used most

// A message's reactions from its interaction_info into `out`, each emoji
// with how many chose it and whether we did: the paid star first, then the most chosen, as Telegram shows
// them. TDLib now puts them in a messageReactions object ({"reactions":
// {"reactions": [...]}}); older versions sent the array itself. A paid
// reaction (Telegram Stars) is shown as a star; a custom emoji (a Premium
// pack's) has no character to show it by and is left out.
void TakeReactions(const TdObject& info, UltraIMMessage& message) {
    std::vector<std::pair<std::string, int>>& out = message.reactions;
    out.clear();
    message.ownReactions.clear();
    const TdObject& holder = info["reactions"];
    const TdObject& list = holder.IsArray() ? holder : holder["reactions"];
    for (const TdObject& r : list.GetElements()) {
        const int count = static_cast<int>(r["total_count"].GetInteger(0));
        if (count <= 0) continue;
        const TdObject& kind = r["type"];
        const std::string type = TdType(kind);
        std::string emoji;
        if (type == "reactionTypeEmoji") emoji = kind["emoji"].GetString();
        else if (type == "reactionTypePaid") emoji = kPaidReaction;
        if (emoji.empty()) continue;
        if (r["is_chosen"].GetBoolean(false)) message.ownReactions.push_back(emoji);
        auto same = std::find_if(out.begin(), out.end(), [&emoji](const auto& e) { return e.first == emoji; });
        if (same != out.end()) same->second += count;
        else out.emplace_back(emoji, count);
    }
    // The paid star first, as Telegram shows it; then the most chosen.
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        if ((a.first == kPaidReaction) != (b.first == kPaidReaction)) return a.first == kPaidReaction;
        return a.second > b.second;
    });
}

// A TDLib file as far as this provider cares: its id, and its local path
// once it is here.
struct TdFile {
    int32_t     id = 0;
    std::string path;
    bool        done = false;
    int64_t     size = 0;
};

TdFile FileFrom(const TdObject& file) {
    TdFile f;
    if (!file.IsObject()) return f;
    f.id = static_cast<int32_t>(TdInt(file["id"]));
    f.path = file["local"]["path"].GetString();
    f.done = file["local"]["is_downloading_completed"].GetBoolean(false) && !f.path.empty();
    f.size = TdInt(file["size"]);
    if (!f.size) f.size = TdInt(file["expected_size"]);
    return f;
}

// The photoSize to show, of a photo's sizes.
TdObject BestPhotoSize(const TdObject& sizes) {
    TdObject best;
    int64_t bestSide = 0;
    for (const auto& size : sizes.GetElements()) {
        const int64_t side = std::max(TdInt(size["width"]), TdInt(size["height"]));
        const bool enough = side >= kPhotoSide;
        const bool bestEnough = bestSide >= kPhotoSide;
        if (!best.IsObject() || (enough && (!bestEnough || side < bestSide)) || (!enough && !bestEnough && side > bestSide)) {
            best = size;
            bestSide = side;
        }
    }
    return best;
}

bool IsError(const TdObject& o) {
    return TdType(o) == "error";
}

std::string ErrorText(const TdObject& o) {
    return o["message"].GetString("TDLib error " + std::to_string(o["code"].GetInteger(0)));
}

// Why a message was not sent, for the person who asks: Telegram's code and
// its words ("400 PHOTO_INVALID_DIMENSIONS"). From an error object, or from
// updateMessageSendFailed - whose error is an object since TDLib 1.8.20 and
// error_code / error_message before.
std::string SendErrorText(const TdObject& error) {
    const int64_t code = error["code"].GetInteger(0);
    const std::string words = error["message"].GetString();
    if (words.empty()) return code ? "TDLib error " + std::to_string(code) : std::string();
    return code ? std::to_string(code) + " " + words : words;
}

// Whether a refusal is about the picture as a photo - Telegram's
// PHOTO_INVALID_DIMENSIONS, PHOTO_EXT_INVALID, PHOTO_SAVE_FILE_INVALID,
// IMAGE_PROCESS_FAILED, MEDIA_INVALID, a chat that takes no photos; TDLib's
// own "... is too big for a photo", "Wrong photo width" - so that the same
// picture as a file has a chance. (Anything else - no rights at all, a
// blocked user, too many messages - would fail the file the same way.)
bool IsPhotoRefusal(const std::string& why) {
    std::string lower = why;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (const char* word : {"photo", "image_process", "dimensions", "media_invalid", "media_empty"}) {
        if (lower.find(word) != std::string::npos) return true;
    }
    return false;
}

std::string SendFailedText(const TdObject& update) {
    std::string why = SendErrorText(update["error"]);
    if (why.empty()) {
        const int64_t code = update["error_code"].GetInteger(0);
        const std::string words = update["error_message"].GetString();
        why = code ? std::to_string(code) + (words.empty() ? "" : " " + words) : words;
    }
    return why;
}

std::string Trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return std::string();
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

int64_t ToId(const std::string& s) {
    if (s.empty()) return 0;
    char* end = nullptr;
    const long long v = std::strtoll(s.c_str(), &end, 10);
    return end && *end == '\0' ? static_cast<int64_t>(v) : 0;
}

UltraIMPresence PresenceFrom(const TdObject& status) {
    const std::string t = TdType(status);
    if (t == "userStatusOnline") return UltraIMPresence::Online;
    if (t == "userStatusRecently") return UltraIMPresence::Away;
    if (t == "userStatusOffline" || t == "userStatusLastWeek" || t == "userStatusLastMonth")
        return UltraIMPresence::Offline;
    return UltraIMPresence::Unknown;
}

// When they were last online, in ms: 0 while they are, and for one who hides
// it, of whom Telegram says only "recently", "within a week" or "a month".
int64_t LastSeenFrom(const TdObject& status) {
    if (TdType(status) != "userStatusOffline") return 0;
    return std::max<int64_t>(0, status["was_online"].GetInteger(0)) * 1000;
}

std::string SnippetOf(const UltraIMMessage& m) {
    std::string text = m.text;
    // A caption when there is one, else the file's name.
    const std::string named = m.text.empty() ? m.attachment.fileName : m.text;
    switch (m.type) {
        case UltraIMMessageType::Image: text = "[photo] " + m.text; break;
        case UltraIMMessageType::File:  text = "[file] " + named; break;
        case UltraIMMessageType::Audio: text = "[audio] " + named; break;
        case UltraIMMessageType::Video: text = "[video] " + named; break;
        case UltraIMMessageType::Sticker: text = m.text + " (sticker)"; break;
        default: break;
    }
    const size_t nl = text.find('\n');
    if (nl != std::string::npos) text = text.substr(0, nl);
    return text.size() > 120 ? text.substr(0, 120) : text;
}

std::string SystemName() {
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#else
    return "Linux";
#endif
}

std::string LibraryName() {
#if defined(_WIN32)
    return "tdjson.dll";
#elif defined(__APPLE__)
    return "libtdjson.dylib";
#else
    return "libtdjson.so";
#endif
}

// An address: "+44 20 ..." -> a phone number (digits and the plus), else a
// username without "@" or a t.me link.
bool IsPhone(const std::string& address) {
    if (address.empty() || (address[0] != '+' && !std::isdigit(static_cast<unsigned char>(address[0])))) return false;
    for (char c : address) {
        if (!std::isdigit(static_cast<unsigned char>(c)) && c != '+' && c != ' ' && c != '-' && c != '(' && c != ')')
            return false;
    }
    return true;
}

std::string Username(std::string address) {
    for (const char* prefix : {"https://t.me/", "http://t.me/", "t.me/", "@"}) {
        if (address.rfind(prefix, 0) == 0) address = address.substr(std::string(prefix).size());
    }
    return address;
}

} // namespace

// ============================================================================
// LIFECYCLE
// ============================================================================

TelegramProvider::TelegramProvider(std::string providerId) : providerId_(std::move(providerId)) {}

TelegramProvider::~TelegramProvider() {
    Shutdown();
}

UltraIMCapabilityFlags TelegramProvider::GetCapabilities() const {
    using F = UltraIMCapabilityFlags;
    return F::TextMessages | F::GroupChats | F::ReadReceipts | F::TypingIndicator | F::EditMessage |
           F::DeleteMessage | F::ReplyToMessage | F::OfflineMessages | F::MultiDevice | F::AddContact |
           F::CreateGroup | F::Channels | F::ImageMessages | F::FileTransfer | F::Stickers | F::SearchMessages | F::VoiceNotes |
           F::ManageGroups | F::LeaveConversation | F::Reactions;
}

UltraIMResult TelegramProvider::Initialize(const UltraIMConfig& config, UltraIMEventSink sink) {
    config_ = config;
    sink_ = std::move(sink);
    if (config.dataDirectory.empty())
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "The Telegram provider needs a data directory (UltraIMConfig::dataDirectory)");
    std::error_code ec;
    const std::filesystem::path dir = UltraCanvas::PathFromUtf8(DataPath(""));
    std::filesystem::create_directories(dir, ec);
    vault_ = UltraVault::DeviceKeyVault(UltraCanvas::PathToUtf8(dir), {"telegram.vault", config.appId + "." + providerId_ + "."});
    vaultReady_ = true;
    {
        std::lock_guard<std::mutex> lock(watchMutex_);
        watchStop_ = false;
        watchArmed_ = false;
    }
    if (!watchdog_.joinable()) watchdog_ = std::thread([this]() { WatchdogLoop(); });
    debugOutput << "[Telegram] provider '" << providerId_ << "' initialised; data in " << DataPath("") << std::endl;
    return UltraIMResult::Ok();
}

void TelegramProvider::Shutdown() {
    SignOut();
    {
        std::lock_guard<std::mutex> lock(watchMutex_);
        watchStop_ = true;
        watchArmed_ = false;
    }
    watchCv_.notify_all();
    if (watchdog_.joinable()) watchdog_.join();
    sink_ = nullptr;
}

// ============================================================================
// THE WATCHDOG OVER A SIGN-IN STEP
// TDLib answers a step only once Telegram's servers have: with no network it
// retries in silence for as long as it takes, and the application would
// wait forever with its button disabled. So every step is timed, and one
// that gets no answer fails with Timeout and says what TDLib's connection
// was doing - the step itself may still complete later, and then its state
// change reaches the application as an event.
// ============================================================================

void TelegramProvider::ArmStep(const std::string& what) {
    {
        std::lock_guard<std::mutex> lock(watchMutex_);
        watchArmed_ = true;
        watchWhat_ = what;
        watchDeadline_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(stepTimeoutMs_);
    }
    watchCv_.notify_all();
    debugOutput << "[Telegram] waiting for TDLib: " << what << " (up to " << stepTimeoutMs_ << " ms)" << std::endl;
}

void TelegramProvider::DisarmStep() {
    {
        std::lock_guard<std::mutex> lock(watchMutex_);
        watchArmed_ = false;
    }
    watchCv_.notify_all();
}

// The thread also looks at the proxy setting while a session is open
// (FollowProxy): whichever of the two is due next wakes it.
void TelegramProvider::WatchdogLoop() {
    std::unique_lock<std::mutex> lock(watchMutex_);
    while (!watchStop_) {
        const auto now = std::chrono::steady_clock::now();
        if (watchArmed_ && now >= watchDeadline_) {
            // Still armed and the deadline has passed.
            const std::string what = watchWhat_;
            watchArmed_ = false;
            lock.unlock();
            OnStepTimeout(what);
            lock.lock();
            continue;
        }
        if (watchProxy_ && now >= proxyCheckAt_) {
            proxyCheckAt_ = now + std::chrono::milliseconds(proxyCheckMs_);
            lock.unlock();
            FollowProxy();
            lock.lock();
            continue;
        }
        if (!watchArmed_ && !watchProxy_) {
            watchCv_.wait(lock);
            continue;
        }
        auto next = watchArmed_ ? watchDeadline_ : proxyCheckAt_;
        if (watchArmed_ && watchProxy_ && proxyCheckAt_ < next) next = proxyCheckAt_;
        watchCv_.wait_until(lock, next);
    }
}

std::string TelegramProvider::ConnectionText() const {
    std::string connection, proxy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        connection = connection_;
        if (proxy_.kind == ProxyChoice::Kind::Through) proxy = proxy_.text;
    }
    if (connection == "connectionStateWaitingForNetwork") return "TDLib is waiting for the network";
    if (connection == "connectionStateConnectingToProxy")
        return "TDLib is connecting to the proxy" + (proxy.empty() ? std::string() : " " + proxy);
    if (connection == "connectionStateConnecting") return "TDLib is still connecting to Telegram's servers";
    if (connection == "connectionStateUpdating") return "TDLib is fetching updates";
    if (connection == "connectionStateReady") return "TDLib is connected to Telegram";
    return "TDLib has not reported its connection yet";
}

void TelegramProvider::OnStepTimeout(const std::string& what) {
    bool pending = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending = pendingSignIn_ != nullptr;
    }
    const std::string why = "Telegram has not answered in " + std::to_string(stepTimeoutMs_ / 1000) + " s (" + what +
                            "): " + ConnectionText() + ". Check the connection and try again.";
    debugOutput << "[Telegram] " << why << (pending ? "" : " (nobody waiting)") << std::endl;
    if (!pending) return;
    SetState(UltraIMConnectionState::Error, why);
    Finish(UltraIMResult::Error(UltraIMResultCode::Timeout, why));
}

std::string TelegramProvider::DataPath(const std::string& name) const {
    std::filesystem::path dir = UltraCanvas::PathFromUtf8(config_.dataDirectory) / UltraCanvas::PathFromUtf8(providerId_);
    if (!name.empty()) dir /= UltraCanvas::PathFromUtf8(name);
    return UltraCanvas::PathToUtf8(dir);
}

void TelegramProvider::Emit(const UltraIMEvent& event) {
    if (sink_) sink_(event);
}

void TelegramProvider::SetState(UltraIMConnectionState state, const std::string& error) {
    if (state_.exchange(state) == state && error.empty()) return;
    debugOutput << "[Telegram] state " << static_cast<int>(state) << (error.empty() ? "" : ": " + error) << std::endl;
    UltraIMEvent event;
    event.type = UltraIMEventType::ConnectionStateChange;
    event.providerId = providerId_;
    event.connectionState = state;
    event.errorText = error;
    Emit(event);
}

// Where a failed step also changes the connection state, the state is set
// first (SetState, then Finish): a caller woken by the result reads the new
// state at once. The other way round, a sign-in refused for its proxy could
// still read the old state on the caller's thread (seen on Windows CI).
void TelegramProvider::Finish(const UltraIMResult& result) {
    DisarmStep();
    UltraIMResultCallback done;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        done = std::move(pendingSignIn_);
        pendingSignIn_ = nullptr;
    }
    if (done) {
        // Not the QR code's link: it holds the sign-in token.
        const bool link = result.message.rfind("tg://login", 0) == 0;
        debugOutput << "[Telegram] sign-in step answered: "
                    << (result ? "ok" : link ? "the link to show as a QR code" : result.message)
                    << " (code " << static_cast<int>(result.code) << ")" << std::endl;
        done(result);
    }
}

std::shared_ptr<TdClient> TelegramProvider::Client() const {
    static const std::shared_ptr<TdClient> closed = std::make_shared<TdClient>();
    std::lock_guard<std::mutex> lock(clientMutex_);
    return client_ ? client_ : closed;
}

std::string TelegramProvider::GetLocalUserId() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return myId_ ? std::to_string(myId_) : std::string();
}

UltraIMAuthStep TelegramProvider::GetAuthStep() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return authStep_;
}

std::string TelegramProvider::GetAuthHint() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return authHint_;
}

std::string TelegramProvider::GetAuthResendHint() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return authStep_ == UltraIMAuthStep::Code ? authResendHint_ : std::string();
}

void TelegramProvider::ResendAuthCode(UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (authStep_ != UltraIMAuthStep::Code) {
            finish(UltraIMResult::Error(UltraIMResultCode::InvalidState, "No code is being waited for"));
            return;
        }
        if (authResendHint_.empty()) {
            finish(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                        "Telegram offers no other way to send the code to this number"));
            return;
        }
    }
    debugOutput << "[Telegram] asking for the code the next way" << std::endl;
    // The new code info arrives as authorizationStateWaitCode again; the
    // answer here is the request's own.
    Client()->Send(Request::ResendCode(), [finish](const TdObject& answer) {
        if (IsError(answer)) finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed, ErrorText(answer)));
        else finish(UltraIMResult::Ok());
    });
}

// ============================================================================
// THE PROXY
// TDLib connects by itself: nothing of UltraNet's is between it and Telegram,
// so the proxy the applications share reached everything in ChatCube but
// this. It is told to TDLib here - see TelegramProvider.h.
// ============================================================================

TelegramProvider::ProxyChoice TelegramProvider::ChooseProxy() {
    ProxyChoice choice;
#ifdef ULTRACANVAS_HAS_NET
    // As IRC and XMPP take theirs (UltraNet_ResolveTunnelProxy): the proxy
    // chosen, the system's SOCKS proxy, or - where it names no other - its
    // web proxy, which tunnels to Telegram's servers on port 443 (CONNECT;
    // what Telegram's own desktop application does with the system's
    // settings). A name of Telegram's stands for all of them in the
    // exceptions and in a PAC script.
    const UltraNetProxyConfig found = UltraNet_ResolveTunnelProxy("telegram.org", 443);
    if (!found.IsEnabled() || found.host.empty()) return choice;
    choice.text = UltraNet_DescribeProxy(found);
    if (found.type != UltraNetProxyType::Socks5 && found.type != UltraNetProxyType::Http) {
        choice.kind = ProxyChoice::Kind::Unusable;
        choice.text = "Telegram cannot connect through the proxy " + choice.text +
                      ": it takes a SOCKS 5 or an HTTP proxy. Choose one of those in the proxy settings.";
        return choice;
    }
    choice.kind = ProxyChoice::Kind::Through;
    choice.proxy.kind = found.type == UltraNetProxyType::Http ? Request::Proxy::Kind::Http : Request::Proxy::Kind::Socks5;
    choice.proxy.server = found.host;
    choice.proxy.port = static_cast<int32_t>(found.port);
    choice.proxy.username = found.credentials.username;
    choice.proxy.password = found.credentials.password;
#endif
    return choice;
}

bool TelegramProvider::StartProxy() {
    const ProxyChoice choice = ChooseProxy();
    if (choice.kind == ProxyChoice::Kind::Unusable) {
        debugOutput << "[Telegram] " << choice.text << std::endl;
        SetState(UltraIMConnectionState::Error, choice.text);
        Finish(UltraIMResult::Error(UltraIMResultCode::Unsupported, choice.text));
        return false;
    }
    {
        std::lock_guard<std::recursive_mutex> order(proxyOrder_);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            proxyTold_ = true;
            proxyTrouble_.clear();
        }
        TellProxy(choice);
    }
    WatchProxy(true);
    return true;
}

void TelegramProvider::FollowProxy() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!proxyTold_) return;
    }
    const ProxyChoice choice = ChooseProxy();      // may ask the operating system: no lock held
    std::string trouble;
    {
        std::lock_guard<std::recursive_mutex> order(proxyOrder_);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!proxyTold_ || choice == proxy_) return;
        }
        trouble = TellProxy(choice);
    }
    if (!trouble.empty()) SetState(UltraIMConnectionState::Error, trouble);
}

void TelegramProvider::WatchProxy(bool on) {
    {
        std::lock_guard<std::mutex> lock(watchMutex_);
        watchProxy_ = on;
        proxyCheckAt_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(proxyCheckMs_);
    }
    watchCv_.notify_all();
}

std::string TelegramProvider::TellProxy(const ProxyChoice& choice) {
    uint64_t serial = 0;
    bool wasOff = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        proxy_ = choice;
        serial = ++proxySerial_;
        wasOff = !proxyTrouble_.empty();
        proxyTrouble_ = choice.kind == ProxyChoice::Kind::Unusable ? choice.text : std::string();
    }
    const std::shared_ptr<TdClient> client = Client();
    if (choice.kind == ProxyChoice::Kind::Unusable) {
        // Not directly instead: off the network until the setting names a
        // proxy TDLib can use.
        debugOutput << "[Telegram] off the network: " << choice.text << std::endl;
        client->Send(Request::SetNetworkAvailable(false));
        return choice.text;
    }
    debugOutput << "[Telegram] proxy: "
                << (choice.kind == ProxyChoice::Kind::Through ? choice.text : std::string("none, connecting directly"))
                << std::endl;
    auto answered = [this, serial](const TdObject& answer) { OnProxyAnswer(serial, answer); };
    if (choice.kind == ProxyChoice::Kind::Through) client->Send(Request::AddProxy(choice.proxy), answered);
    else client->Send(Request::DisableProxy(), answered);
    if (wasOff) client->Send(Request::SetNetworkAvailable(true));
    return std::string();
}

void TelegramProvider::OnProxyAnswer(uint64_t serial, const TdObject& answer) {
    std::string trouble;
    {
        std::lock_guard<std::recursive_mutex> order(proxyOrder_);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!proxyTold_ || serial != proxySerial_) return;     // a newer telling stands, or the session ended
            if (IsError(answer)) {
                // TDLib would go on as it was - directly, or through a proxy
                // it kept - so it is taken off the network instead.
                trouble = "Telegram's library did not take the proxy" +
                          (proxy_.kind == ProxyChoice::Kind::Through ? " " + proxy_.text : std::string()) + ": " +
                          ErrorText(answer);
                proxyTrouble_ = trouble;
            }
        }
        if (trouble.empty()) {
            // The one in use (0: none, after disableProxy) stays in TDLib's
            // database; the rest go. An added one without an id cannot be
            // told from the rest: then they all stay.
            const bool added = TdType(answer) != "ok";
            const int64_t keepId = added ? TdInt(answer["id"]) : 0;
            if (added && !keepId) return;
            Client()->Send(Request::GetProxies(),
                           [this, serial, keepId](const TdObject& list) { OnProxyList(serial, keepId, list); });
            return;
        }
        debugOutput << "[Telegram] off the network: " << trouble << std::endl;
        Client()->Send(Request::SetNetworkAvailable(false));
    }
    SetState(UltraIMConnectionState::Error, trouble);
    Finish(UltraIMResult::Error(UltraIMResultCode::NetworkError, trouble));
}

void TelegramProvider::OnProxyList(uint64_t serial, int64_t keepId, const TdObject& list) {
    std::lock_guard<std::recursive_mutex> order(proxyOrder_);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!proxyTold_ || serial != proxySerial_) return;
    }
    const std::shared_ptr<TdClient> client = Client();
    for (const auto& entry : list["proxies"].GetElements()) {
        const int64_t id = TdInt(entry["id"]);
        if (id && id != keepId) client->Send(Request::RemoveProxy(static_cast<int32_t>(id)));
    }
}

std::string TelegramProvider::ProxyTrouble() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return proxyTrouble_;
}

void TelegramProvider::SetOnline() {
    const std::string trouble = ProxyTrouble();
    if (trouble.empty()) SetState(UltraIMConnectionState::Connected);
    else SetState(UltraIMConnectionState::Error, trouble);
}

// ============================================================================
// SESSION
// ============================================================================

bool TelegramProvider::SaveSession(int64_t userId) {
    if (!vaultReady_) return false;
    JSONValue session = JSONValue::MakeObject();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        session.Set("api_id", JSONValue(static_cast<int64_t>(apiId_)));
        session.Set("api_hash", JSONValue(apiHash_));
        session.Set("test_dc", JSONValue(testDc_));
        session.Set("phone", JSONValue(phone_));
    }
    session.Set("user_id", JSONValue(userId));
    bool stored = false;
    vault_.Use([&](UltraVault::DeviceKeyVault& v) { stored = v.Store("session", UltraCanvas::JSON::Serialize(session)); });
    return stored;
}

bool TelegramProvider::LoadSession(int32_t& apiId, std::string& apiHash, bool& testDc, std::string& phone) const {
    if (!vaultReady_) return false;
    std::string text;
    vault_.Use([&](UltraVault::DeviceKeyVault& v) { v.Retrieve("session", text); });
    if (text.empty()) return false;
    UltraCanvas::JSONParseResult parsed;
    const JSONValue session = UltraCanvas::JSON::Parse(text, &parsed);
    apiId = static_cast<int32_t>(session["api_id"].GetInteger(0));
    apiHash = session["api_hash"].GetString();
    testDc = session["test_dc"].GetBoolean(false);
    phone = session["phone"].GetString();
    return apiId != 0 && !apiHash.empty();
}

bool TelegramProvider::HasStoredSession() const {
    std::error_code ec;
    return vaultReady_ && vault_.Holds("session") &&
           std::filesystem::exists(UltraCanvas::PathFromUtf8(DataPath("td")), ec);
}

// TDLib's database is encrypted with a key of ours, kept in the vault.
std::string TelegramProvider::DatabaseKey() {
    std::string encoded;
    vault_.Use([&](UltraVault::DeviceKeyVault& v) { v.Retrieve("database_key", encoded); });
    std::vector<uint8_t> key = UltraCanvas::Base64Decode(encoded);
    if (key.size() != 32) {
        if (!UltraCrypt_RandomBytes(key, 32)) return std::string();
        const std::string fresh = UltraCanvas::Base64Encode(key, false);
        bool stored = false;
        vault_.Use([&](UltraVault::DeviceKeyVault& v) { stored = v.Store("database_key", fresh); });
        if (!stored) return std::string();
    }
    std::string out(key.begin(), key.end());
    UltraCrypt_SecureZero(key.data(), key.size());
    return out;
}

void TelegramProvider::SignIn(const UltraIMCredentials& credentials, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (state_ == UltraIMConnectionState::Connected) {
        finish(UltraIMResult::Ok());
        return;
    }
    const bool qr = credentials.loginType == UltraIMLoginType::QRCode;
    const std::string phone = Trim(credentials.phoneNumber);
    // A sign-in under way: this is the next step's answer. Not a phone number
    // while a QR code waits: TDLib takes none in that state, so that one
    // starts over with the number, below.
    {
        const bool open = Client()->IsOpen();
        std::unique_lock<std::mutex> lock(mutex_);
        const bool startOver = authStep_ == UltraIMAuthStep::OtherDevice && !qr && !phone.empty();
        if (open && authStep_ != UltraIMAuthStep::Idle && !startOver) {
            const UltraIMAuthStep step = authStep_;
            TdObject request;
            if (qr && (step == UltraIMAuthStep::PhoneNumber || step == UltraIMAuthStep::Code)) {
                // Instead of the number, or of a code that never came.
                request = Request::RequestQrCode();
            } else if (step == UltraIMAuthStep::PhoneNumber && !phone.empty()) {
                phone_ = phone;
                request = Request::SetPhoneNumber(phone_);
            } else if (step == UltraIMAuthStep::Code && !Trim(credentials.otpCode).empty()) {
                request = Request::CheckCode(Trim(credentials.otpCode));
            } else if (step == UltraIMAuthStep::Password && !credentials.password.empty()) {
                request = Request::CheckPassword(credentials.password);
            } else if (step == UltraIMAuthStep::Registration && !Trim(credentials.displayName).empty()) {
                const std::string name = Trim(credentials.displayName);
                const size_t space = name.find(' ');
                request = Request::RegisterUser(name.substr(0, space),
                                                space == std::string::npos ? std::string() : Trim(name.substr(space)));
            } else {
                lock.unlock();
                finish(UltraIMResult::Error(UltraIMResultCode::NeedsInput, GetAuthHint()));
                return;
            }
            UltraIMResultCallback earlier = std::move(pendingSignIn_);
            pendingSignIn_ = onResult;
            lock.unlock();
            if (earlier) earlier(UltraIMResult::Error(UltraIMResultCode::InvalidState, "Superseded by a newer sign-in"));
            debugOutput << "[Telegram] sign-in step " << static_cast<int>(step) << ": sending " << TdType(request) << std::endl;
            ArmStep(TdType(request));
            Client()->Send(request, [this](const TdObject& answer) { OnAuthAnswer(answer); });
            return;
        }
    }
    SignOut();      // whatever is left of an earlier one

    // The application's API credentials: given, kept from the last sign-in,
    // built in, or from the environment.
    int32_t storedId = 0;
    std::string storedHash, storedPhone;
    bool storedTest = false;
    const bool stored = LoadSession(storedId, storedHash, storedTest, storedPhone);
    int32_t apiId = static_cast<int32_t>(ToId(Trim(credentials.apiId)));
    std::string apiHash = Trim(credentials.apiHash);
    if (!apiId || apiHash.empty()) {
        apiId = storedId;
        apiHash = storedHash;
    }
    if (!apiId || apiHash.empty()) {
        apiId = ULTRAIM_TELEGRAM_API_ID;
        apiHash = ULTRAIM_TELEGRAM_API_HASH;
    }
    if (!apiId || apiHash.empty()) {
        apiId = static_cast<int32_t>(ToId(UltraCanvas::GetEnvUtf8("ULTRAIM_TELEGRAM_API_ID")));
        apiHash = UltraCanvas::GetEnvUtf8("ULTRAIM_TELEGRAM_API_HASH");
    }
    if (!apiId || apiHash.empty()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "Telegram needs this application's API ID and API hash (from my.telegram.org)"));
        return;
    }
    if (phone.empty() && !qr && !HasStoredSession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated,
                                    "Sign in to Telegram with your phone number, or with a QR code"));
        return;
    }
    debugOutput << "[Telegram] sign-in: "
                << (!phone.empty() ? "a phone number given" : qr ? "a QR code asked for" : "resuming the stored session")
                << ", API ID " << apiId << " (" << (credentials.apiId.empty() ? "" : "given, ")
                << (stored ? "stored, " : "") << (ULTRAIM_TELEGRAM_API_ID ? "built in" : "not built in") << ")"
                << (credentials.server == "test" ? ", test servers" : "") << std::endl;

    std::string error;
    std::vector<std::string> candidates;
    if (!libraryPath_.empty()) candidates.push_back(libraryPath_);
    if (!config_.pluginDirectory.empty()) {
        const std::filesystem::path plugins = UltraCanvas::PathFromUtf8(config_.pluginDirectory);
        candidates.push_back(UltraCanvas::PathToUtf8(plugins / "tdlib" / UltraCanvas::PathFromUtf8(LibraryName())));
        candidates.push_back(UltraCanvas::PathToUtf8(plugins / UltraCanvas::PathFromUtf8(LibraryName())));
    }
    if (!TdJsonLibrary::Instance().Load(candidates, error)) {
        finish(UltraIMResult::Error(UltraIMResultCode::PluginError, error));
        return;
    }
    // TDLib's own log, next to its database: warnings and errors, or more
    // when the framework's debug stream is on (ULTRACANVAS_DEBUG_LOG,
    // ChatCube --debug).
    TdJsonLibrary::Instance().SetLogFile(DataPath("tdlib.log"), UltraCanvas::IsDebugOutputEnabled() ? 3 : 2);
    // A photo, a video, a file or a voice note goes in the layout this
    // library reads (TelegramRequests.h: TDLib 1.8.65 changed it).
    const std::string tdlibVersion = TdJsonLibrary::Instance().GetVersion();
    Request::SetNestedMedia(Request::NestedMediaFor(tdlibVersion));
    debugOutput << "[Telegram] TDLib " << (tdlibVersion.empty() ? std::string("(version unknown)") : tdlibVersion)
                << " from " << TdJsonLibrary::Instance().GetPath() << ", media sent in its "
                << (Request::NestedMedia() ? "1.8.65" : "earlier") << " layout" << std::endl;
    auto client = std::make_shared<TdClient>();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        apiId_ = apiId;
        apiHash_ = apiHash;
        testDc_ = credentials.server == "test" || (credentials.server.empty() && phone.empty() && storedTest);
        phone_ = phone.empty() ? storedPhone : phone;
        qrSignIn_ = qr;
        // TDLib numbers its files per session: none of the last one's is
        // asked of this one.
        downloadQueue_.clear();
        fileUses_.clear();
        avatarRetries_.clear();
        photoFallbacks_.clear();
        authStep_ = UltraIMAuthStep::Idle;
        authHint_.clear();
        ready_ = false;
        closing_ = false;
        connection_.clear();
        pendingSignIn_ = onResult;
    }
    if (!client->Open([this](const TdObject& update) { OnUpdate(update); }, error)) {
        Finish(UltraIMResult::Error(UltraIMResultCode::PluginError, error));
        return;
    }
    {
        std::lock_guard<std::mutex> lock(clientMutex_);
        client_ = client;
    }
    SetState(UltraIMConnectionState::Connecting, "Starting TDLib");
    // The first request starts the client; its first update asks for the
    // parameters.
    ArmStep("starting TDLib");
    Client()->Send(Request::GetVersion());
}

void TelegramProvider::SignOut() {
    DisarmStep();
    WatchProxy(false);
    std::shared_ptr<TdClient> client;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closing_ = true;
        // The next session is told the proxy afresh; this one's answers are let go.
        proxyTold_ = false;
        ++proxySerial_;
        proxyTrouble_.clear();
    }
    {
        std::lock_guard<std::mutex> lock(clientMutex_);
        client = std::move(client_);
        client_.reset();
    }
    // After Close no handler of it runs any more.
    if (client) client->Close();
    client.reset();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        chats_.clear();
        users_.clear();
        tempToClient_.clear();
        photoFallbacks_.clear();
        fileUses_.clear();
        fileWaiters_.clear();      // their downloads end with the client; nobody is told
        downloadQueue_.clear();
        avatarRetries_.clear();
        authStep_ = UltraIMAuthStep::Idle;
        authHint_.clear();
        ready_ = false;
        myId_ = 0;
    }
    SetState(UltraIMConnectionState::Disconnected);
    Finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Signed out"));
}

// The next step, asked for: the step is set, the SignIn waiting is answered
// NeedsInput, and only then is AuthStepChange raised - so an application
// that answers the event with the next SignIn cannot have that SignIn
// resolved by this step's own answer (it did, when the answer followed the
// event: the step's NeedsInput landed on the SignIn that carried the code).
void TelegramProvider::AskFor(UltraIMAuthStep step, const std::string& hint) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        authStep_ = step;
        authHint_ = hint;
    }
    Finish(UltraIMResult::Error(UltraIMResultCode::NeedsInput, hint));
    UltraIMEvent event;
    event.type = UltraIMEventType::AuthStepChange;
    event.providerId = providerId_;
    event.authStep = step;
    event.errorText = hint;
    Emit(event);
}

void TelegramProvider::OnAuthAnswer(const TdObject& answer) {
    // Ok answers say nothing: the next state does. An error is this step's.
    if (IsError(answer)) {
        debugOutput << "[Telegram] the step was refused: " << answer["code"].GetInteger(0) << " " << ErrorText(answer)
                    << std::endl;
        Finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed, ErrorText(answer)));
    }
}

void TelegramProvider::OnAuthorizationState(const TdObject& state) {
    const std::string type = TdType(state);
    debugOutput << "[Telegram] authorization state: " << type << std::endl;
    if (type == "authorizationStateWaitTdlibParameters") {
        Request::Parameters p;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            p.useTestDc = testDc_;
            p.apiId = apiId_;
            p.apiHash = apiHash_;
        }
        p.databaseDirectory = DataPath("td");
        p.filesDirectory = DataPath("files");
        p.databaseKey = DatabaseKey();
        p.systemVersion = SystemName();
        p.applicationVersion = config_.appId;
        if (p.databaseKey.empty()) {
            SetState(UltraIMConnectionState::Error, "The vault does not keep Telegram's key");
            Finish(UltraIMResult::Error(UltraIMResultCode::PluginError, "The vault does not keep Telegram's key"));
            return;
        }
        // The proxy first: TDLib keeps it until the parameters are in and
        // applies it with them, so its first connection is already through it.
        if (!StartProxy()) return;
        debugOutput << "[Telegram] setTdlibParameters: database " << p.databaseDirectory
                    << (p.useTestDc ? " (test servers)" : "") << std::endl;
        ArmStep("setTdlibParameters");
        Client()->Send(Request::SetTdlibParameters(p), [this](const TdObject& answer) {
            if (!IsError(answer)) return;
            SetState(UltraIMConnectionState::Error, ErrorText(answer));
            Finish(UltraIMResult::Error(UltraIMResultCode::PluginError, ErrorText(answer)));
        });
    } else if (type == "authorizationStateWaitPhoneNumber") {
        std::string phone;
        bool qr = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            phone = phone_;
            qr = qrSignIn_;
        }
        if (phone.empty() && !qr) {
            AskFor(UltraIMAuthStep::PhoneNumber, "Your phone number, with the country code");
            return;
        }
        // Asked for, as the step to come back to if Telegram refuses it.
        {
            std::lock_guard<std::mutex> lock(mutex_);
            authStep_ = UltraIMAuthStep::PhoneNumber;
            authHint_ = "Your phone number, with the country code";
        }
        if (qr) {
            ArmStep("requestQrCodeAuthentication - Telegram making the link");
            Client()->Send(Request::RequestQrCode(), [this](const TdObject& answer) { OnAuthAnswer(answer); });
            return;
        }
        ArmStep("setAuthenticationPhoneNumber - Telegram sending the code");
        Client()->Send(Request::SetPhoneNumber(phone), [this](const TdObject& answer) { OnAuthAnswer(answer); });
    } else if (type == "authorizationStateWaitOtherDeviceConfirmation") {
        // The link to show as a QR code; Telegram sends a fresh one before
        // the last expires (every half minute or so), and goes on by itself
        // once one is scanned. The link holds the sign-in token: not logged.
        const std::string link = state["link"].GetString();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            authResendHint_.clear();
        }
        debugOutput << "[Telegram] a link to show as a QR code (" << link.size() << " characters)" << std::endl;
        AskFor(UltraIMAuthStep::OtherDevice, link);
    } else if (type == "authorizationStateWaitCode") {
        // Where the code went, said so that a person knows where to look:
        // Telegram sends it to the apps the number is already signed in on
        // whenever there are any, and by SMS only when it offers that (the
        // code info's next_type, which may be none).
        const TdObject& info = state["code_info"];
        const std::string how = TdType(info["type"]);
        const std::string number = info["phone_number"].GetString();
        const int64_t length = info["type"]["length"].GetInteger(0);
        const std::string digits = length > 0 ? std::to_string(length) + "-digit " : "";
        std::string hint = "The " + digits + "code Telegram sent";
        if (how == "authenticationCodeTypeTelegramMessage")
            hint = "Telegram sent the " + digits + "code as a message to the Telegram apps where " + number +
                   " is signed in (your phone's 'Telegram' chat) - type it here";
        else if (how == "authenticationCodeTypeSms")
            hint = "The " + digits + "code sent by SMS to " + number;
        else if (how == "authenticationCodeTypeCall")
            hint = "The " + digits + "code you are told in a call to " + number;
        else if (how == "authenticationCodeTypeFlashCall" || how == "authenticationCodeTypeMissedCall")
            hint = "The last digits of the number that calls " + number + " are the code";
        else if (how == "authenticationCodeTypeFragment")
            hint = "The code is in your Fragment account (fragment.com) for " + number;
        else if (how == "authenticationCodeTypeFirebaseAndroid" || how == "authenticationCodeTypeFirebaseIos")
            hint = "The " + digits + "code sent to the Telegram app on this phone";
        const std::string next = TdType(info["next_type"]);
        std::string resend;
        if (next == "authenticationCodeTypeSms") resend = "Send it by SMS instead";
        else if (next == "authenticationCodeTypeCall") resend = "Call me with the code instead";
        else if (next == "authenticationCodeTypeTelegramMessage") resend = "Send it to my Telegram app instead";
        else if (next == "authenticationCodeTypeFlashCall" || next == "authenticationCodeTypeMissedCall")
            resend = "Send it by a call instead";
        else if (!next.empty()) resend = "Send the code another way";
        {
            std::lock_guard<std::mutex> lock(mutex_);
            authResendHint_ = resend;
        }
        debugOutput << "[Telegram] code sent as " << how << (next.empty() ? " (no other way offered)" : ", next " + next)
                    << std::endl;
        AskFor(UltraIMAuthStep::Code, hint);
    } else if (type == "authorizationStateWaitPassword") {
        std::string hint = "Your two-step verification password";
        const std::string given = state["password_hint"].GetString();
        if (!given.empty()) hint += " (hint: " + given + ")";
        AskFor(UltraIMAuthStep::Password, hint);
    } else if (type == "authorizationStateWaitRegistration") {
        AskFor(UltraIMAuthStep::Registration, "A new Telegram account: your name");
    } else if (type == "authorizationStateWaitEmailAddress" || type == "authorizationStateWaitEmailCode" ||
               type == "authorizationStateWaitPremiumPurchase") {
        const std::string why = "Telegram asks for a sign-in step ChatCube cannot do yet (" + type.substr(18) + ")";
        SetState(UltraIMConnectionState::Error, why);
        Finish(UltraIMResult::Error(UltraIMResultCode::Unsupported, why));
    } else if (type == "authorizationStateReady") {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            authStep_ = UltraIMAuthStep::Idle;
            authHint_.clear();
            ready_ = true;
        }
        ArmStep("getMe");
        Client()->Send(Request::GetMe(), [this](const TdObject& me) {
            if (IsError(me)) {
                Finish(UltraIMResult::Error(UltraIMResultCode::NetworkError, ErrorText(me)));
                return;
            }
            const int64_t id = TdInt(me["id"]);
            std::vector<UltraIMEvent> none;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                myId_ = id;
                User& u = users_[id];
                u.id = id;
                u.firstName = me["first_name"].GetString();
                u.lastName = me["last_name"].GetString();
                u.phone = me["phone_number"].GetString();
                if (!u.phone.empty() && phone_.empty()) phone_ = "+" + u.phone;
            }
            SaveSession(id);
            SetOnline();
            Finish(UltraIMResult::Ok());
            // The main list: loadChats until TDLib says it has all (404).
            auto more = std::make_shared<std::function<void()>>();
            *more = [this, more]() {
                Client()->Send(Request::LoadChats(100), [more](const TdObject& answer) {
                    if (!IsError(answer)) (*more)();
                    else *more = nullptr;
                });
            };
            (*more)();
        });
    } else if (type == "authorizationStateLoggingOut") {
        // Ended from elsewhere (another device, the account deleted).
        vault_.Use([](UltraVault::DeviceKeyVault& v) { v.Remove("session"); });
        UltraIMEvent event;
        event.type = UltraIMEventType::AuthRequire;
        event.providerId = providerId_;
        Emit(event);
    } else if (type == "authorizationStateClosed") {
        bool ours = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ours = closing_;
            ready_ = false;
        }
        if (!ours) {
            SetState(UltraIMConnectionState::Disconnected);
            Finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Telegram closed the session"));
        }
    }
}

// ============================================================================
// UPDATES (receive thread)
// ============================================================================

void TelegramProvider::OnUpdate(const TdObject& update) {
    const std::string type = TdType(update);
    if (type == "updateAuthorizationState") {
        OnAuthorizationState(update["authorization_state"]);
        return;
    }
    if (type == "updateFile") {
        OnFile(update["file"]);
        return;
    }
    if (type == "updateConnectionState") {
        const std::string s = TdType(update["state"]);
        bool ready = false;
        std::string trouble, proxy;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ready = ready_ && myId_ != 0;
            connection_ = s;
            trouble = proxyTrouble_;
            if (proxy_.kind == ProxyChoice::Kind::Through) proxy = proxy_.text;
        }
        if (!ready) {
            // Still signing in: say what TDLib is doing, so a sign-in that
            // waits on the network is seen to wait rather than hang.
            if (state_ == UltraIMConnectionState::Connecting) SetState(UltraIMConnectionState::Connecting, ConnectionText());
            return;
        }
        if (s == "connectionStateReady") SetState(UltraIMConnectionState::Connected);
        else if (!trouble.empty()) SetState(UltraIMConnectionState::Error, trouble);    // off the network, and why
        else if (s == "connectionStateWaitingForNetwork") SetState(UltraIMConnectionState::Reconnecting, "Waiting for the network");
        else if (s == "connectionStateConnectingToProxy")
            SetState(UltraIMConnectionState::Reconnecting, "Connecting to the proxy" + (proxy.empty() ? std::string() : " " + proxy));
        else SetState(UltraIMConnectionState::Reconnecting);
        return;
    }

    std::vector<UltraIMEvent> events;
    // Photos Telegram refused, to go as files: the failed message's id, the
    // client id and what to send (done below, outside the lock).
    struct Refused {
        int64_t       failedId = 0;
        std::string   clientId;
        PhotoFallback fallback;
    };
    std::vector<Refused> refused;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (type == "updateUser") {
            const TdObject& u = update["user"];
            User& user = users_[TdInt(u["id"])];
            user.id = TdInt(u["id"]);
            user.firstName = u["first_name"].GetString();
            user.lastName = u["last_name"].GetString();
            user.phone = u["phone_number"].GetString();
            const auto& names = u["usernames"]["active_usernames"].GetElements();
            user.username = names.empty() ? u["username"].GetString() : names.front().GetString();
            user.presence = PresenceFrom(u["status"]);
            user.lastSeenMs = LastSeenFrom(u["status"]);
            TakeUserPhoto(user, u["profile_photo"]);
            for (const auto& entry : chats_) {
                if (entry.second.userId == user.id) ConversationChanged(entry.second, events);
            }
        } else if (type == "updateUserStatus") {
            const int64_t id = TdInt(update["user_id"]);
            User& user = users_[id];
            user.id = id;
            const UltraIMPresence presence = PresenceFrom(update["status"]);
            const int64_t lastSeen = LastSeenFrom(update["status"]);
            if (presence != user.presence || lastSeen != user.lastSeenMs) {
                user.presence = presence;
                user.lastSeenMs = lastSeen;
                for (const auto& entry : chats_) {
                    if (entry.second.userId != id || entry.second.order == 0) continue;
                    UltraIMEvent e;
                    e.type = UltraIMEventType::PresenceChange;
                    e.providerId = providerId_;
                    e.contactId = std::to_string(id);
                    e.conversationId = std::to_string(entry.first);
                    e.presence = presence;
                    e.lastSeenMs = lastSeen;
                    events.push_back(e);
                }
            }
        } else if (type == "updateNewChat") {
            StoreChat(update["chat"], events);
        } else if (type == "updateSupergroupFullInfo") {
            const int64_t supergroupId = TdInt(update["supergroup_id"]);
            const int count = static_cast<int>(update["supergroup_full_info"]["member_count"].GetInteger(0));
            for (auto& entry : chats_) {
                Chat& chat = entry.second;
                if (chat.kind != ChatKind::Supergroup || chat.supergroupId != supergroupId) continue;
                if (count > 0 && count != chat.memberCount) {
                    chat.memberCount = count;
                    supergroupQueue_.push_back(supergroupId);   // who they are now
                    ConversationChanged(chat, events);
                }
            }
        } else if (type == "updateBasicGroupFullInfo") {
            TakeBasicGroupInfo(TdInt(update["basic_group_id"]), update["basic_group_full_info"], events);
        } else if (type == "updateChatTitle") {
            auto it = chats_.find(TdInt(update["chat_id"]));
            if (it != chats_.end()) {
                it->second.title = update["title"].GetString();
                ConversationChanged(it->second, events);
            }
        } else if (type == "updateChatPhoto") {
            auto it = chats_.find(TdInt(update["chat_id"]));
            if (it != chats_.end()) {
                TakeChatPhoto(it->second, update["photo"]);
                ConversationChanged(it->second, events);
            }
        } else if (type == "updateChatPosition" || type == "updateChatLastMessage") {
            auto it = chats_.find(TdInt(update["chat_id"]));
            if (it != chats_.end()) {
                Chat& chat = it->second;
                const bool wasListed = chat.order != 0;
                std::vector<TdObject> positions;
                if (type == "updateChatPosition") positions.push_back(update["position"]);
                else for (const auto& p : update["positions"].GetElements()) positions.push_back(p);
                for (const auto& p : positions) {
                    if (TdType(p["list"]) == "chatListMain") chat.order = TdInt(p["order"]);
                }
                if (type == "updateChatLastMessage") {
                    UltraIMMessage last;
                    chat.hasLast = update["last_message"].IsObject() && MessageFrom(update["last_message"], last);
                    if (chat.hasLast) chat.last = last;
                }
                if (wasListed && chat.order == 0) {
                    UltraIMEvent e;
                    e.type = UltraIMEventType::ConversationRemove;
                    e.providerId = providerId_;
                    e.conversationId = std::to_string(chat.id);
                    events.push_back(e);
                } else {
                    ConversationChanged(chat, events);
                }
            }
        } else if (type == "updateChatReadInbox") {
            auto it = chats_.find(TdInt(update["chat_id"]));
            if (it != chats_.end()) {
                it->second.unread = static_cast<int>(update["unread_count"].GetInteger(0));
                ConversationChanged(it->second, events);
            }
        } else if (type == "updateChatReadOutbox") {
            auto it = chats_.find(TdInt(update["chat_id"]));
            if (it != chats_.end()) {
                Chat& chat = it->second;
                chat.lastReadOutbox = TdInt(update["last_read_outbox_message_id"]);
                // Our messages up to there are read.
                for (auto& m : chat.recent) {
                    if (!m.isOwn || m.deliveryStatus == UltraIMDeliveryStatus::Read ||
                        ToId(m.messageId) > chat.lastReadOutbox)
                        continue;
                    m.deliveryStatus = UltraIMDeliveryStatus::Read;
                    UltraIMEvent e;
                    e.type = UltraIMEventType::MessageDelivered;
                    e.providerId = providerId_;
                    e.conversationId = std::to_string(chat.id);
                    e.message = m;
                    e.deliveryStatus = UltraIMDeliveryStatus::Read;
                    events.push_back(e);
                }
            }
        } else if (type == "updateNewMessage") {
            const TdObject& message = update["message"];
            UltraIMMessage m;
            auto it = chats_.find(TdInt(message["chat_id"]));
            if (it != chats_.end() && MessageFrom(message, m)) {
                Remember(it->second, m);
                FetchMedia(it->second, m);
                // Someone joined or left a supergroup: its members asked for again
                // (TDLib tells of a basic group's itself, updateBasicGroupFullInfo).
                const std::string content = TdType(message["content"]);
                if (it->second.kind == ChatKind::Supergroup && it->second.supergroupId &&
                    (content == "messageChatAddMembers" || content == "messageChatDeleteMember" ||
                     content == "messageChatJoinByLink" || content == "messageChatJoinByRequest"))
                    supergroupQueue_.push_back(it->second.supergroupId);
                // Ours on its way out: the optimistic row stands for it until
                // updateMessageSendSucceeded.
                if (m.deliveryStatus != UltraIMDeliveryStatus::Sending) {
                    UltraIMEvent e;
                    e.type = UltraIMEventType::MessageReceive;
                    e.providerId = providerId_;
                    e.conversationId = m.conversationId;
                    e.contactId = m.senderId;
                    e.message = m;
                    events.push_back(e);
                }
            }
        } else if (type == "updateMessageSendSucceeded" || type == "updateMessageSendFailed") {
            const TdObject& message = update["message"];
            const int64_t oldId = TdInt(update["old_message_id"]);
            UltraIMMessage m;
            auto it = chats_.find(TdInt(message["chat_id"]));
            if (it != chats_.end() && MessageFrom(message, m)) {
                Chat& chat = it->second;
                auto client = tempToClient_.find(oldId);
                const bool known = client != tempToClient_.end();
                m.clientMessageId = known ? client->second : m.messageId;
                if (known) tempToClient_.erase(client);
                const bool failed = type == "updateMessageSendFailed";
                if (failed) m.deliveryStatus = UltraIMDeliveryStatus::Failed;
                for (auto r = chat.recent.begin(); r != chat.recent.end(); ++r) {
                    if (r->messageId == std::to_string(oldId)) {
                        chat.recent.erase(r);
                        break;
                    }
                }
                chat.media.erase(std::to_string(oldId));
                // A photo Telegram would not take goes again as a file, under
                // the same client id: nothing is reported as not sent, and the
                // failed message is taken out of the chat.
                bool asFile = false;
                auto fallback = known ? photoFallbacks_.find(m.clientMessageId) : photoFallbacks_.end();
                if (fallback != photoFallbacks_.end()) {
                    if (failed && IsPhotoRefusal(SendFailedText(update))) {
                        refused.push_back({TdInt(message["id"]), m.clientMessageId, fallback->second});
                        asFile = true;
                    }
                    photoFallbacks_.erase(fallback);
                }
                if (!asFile) {
                Remember(chat, m);
                FetchMedia(chat, m);
                UltraIMEvent e;
                e.type = UltraIMEventType::MessageDelivered;
                e.providerId = providerId_;
                e.conversationId = m.conversationId;
                e.message = m;
                e.deliveryStatus = m.deliveryStatus;
                if (failed) e.errorText = SendFailedText(update);
                events.push_back(e);
                }
                if (!failed) {
                    // And the message itself, as the echo of our own.
                    UltraIMEvent echo;
                    echo.type = UltraIMEventType::MessageReceive;
                    echo.providerId = providerId_;
                    echo.conversationId = m.conversationId;
                    echo.contactId = m.senderId;
                    echo.message = m;
                    events.push_back(echo);
                }
            }
        } else if (type == "updateMessageContent") {
            auto it = chats_.find(TdInt(update["chat_id"]));
            const std::string id = std::to_string(TdInt(update["message_id"]));
            if (it != chats_.end()) {
                for (auto& m : it->second.recent) {
                    if (m.messageId != id) continue;
                    const TdObject& content = update["new_content"];
                    const std::string c = TdType(content);
                    if (c == "messageText") m.text = content["text"]["text"].GetString();
                    else m.text = content["caption"]["text"].GetString(m.text);
                    m.isEdited = true;
                    UltraIMEvent e;
                    e.type = UltraIMEventType::MessageUpdate;
                    e.providerId = providerId_;
                    e.conversationId = m.conversationId;
                    e.message = m;
                    events.push_back(e);
                    if (it->second.hasLast && it->second.last.messageId == id) it->second.last = m;
                    break;
                }
            }
        } else if (type == "updateMessageInteractionInfo") {
            // Reactions (and views, replies) changed: the message's reactions anew.
            auto it = chats_.find(TdInt(update["chat_id"]));
            const std::string id = std::to_string(TdInt(update["message_id"]));
            if (it != chats_.end()) {
                for (auto& m : it->second.recent) {
                    if (m.messageId != id) continue;
                    const auto before = m.reactions;
                    const auto ownBefore = m.ownReactions;
                    TakeReactions(update["interaction_info"], m);
                    if (before == m.reactions && ownBefore == m.ownReactions) break;      // views or replies only
                    UltraIMEvent e;
                    e.type = UltraIMEventType::MessageUpdate;
                    e.providerId = providerId_;
                    e.conversationId = m.conversationId;
                    e.message = m;
                    events.push_back(e);
                    if (it->second.hasLast && it->second.last.messageId == id) it->second.last = m;
                    break;
                }
            }
        } else if (type == "updateDeleteMessages") {
            // Gone for good, not dropped from TDLib's cache.
            if (update["is_permanent"].GetBoolean(false) && !update["from_cache"].GetBoolean(false)) {
                const int64_t chatId = TdInt(update["chat_id"]);
                auto it = chats_.find(chatId);
                for (const auto& raw : update["message_ids"].GetElements()) {
                    const std::string id = std::to_string(TdInt(raw));
                    UltraIMEvent e;
                    e.type = UltraIMEventType::MessageDelete;
                    e.providerId = providerId_;
                    e.conversationId = std::to_string(chatId);
                    e.message.messageId = id;
                    e.message.conversationId = e.conversationId;
                    if (it != chats_.end()) {
                        auto& recent = it->second.recent;
                        for (auto r = recent.begin(); r != recent.end(); ++r) {
                            if (r->messageId != id) continue;
                            e.message = *r;
                            recent.erase(r);
                            break;
                        }
                        it->second.media.erase(id);
                    }
                    events.push_back(e);
                }
            }
        } else if (type == "updateChatAction") {
            const TdObject& sender = update["sender_id"];
            const int64_t user = TdInt(sender["user_id"]);
            if (TdType(sender) == "messageSenderUser" && user != myId_) {
                UltraIMEvent e;
                e.type = UltraIMEventType::TypingChange;
                e.providerId = providerId_;
                e.conversationId = std::to_string(TdInt(update["chat_id"]));
                e.contactId = std::to_string(user);
                e.isTyping = TdType(update["action"]) == "chatActionTyping";
                events.push_back(e);
            }
        }
    }
    for (const auto& e : events) Emit(e);
    for (const Refused& r : refused) {
        debugOutput << "[Telegram] photo refused: sent as a file instead (" << r.clientId << ")" << std::endl;
        Client()->Send(Request::DeleteMessages(r.fallback.chatId, {r.failedId}, false));
        SendPictureAsFile(r.clientId, r.fallback);
    }
    FlushDownloads();
}

// ============================================================================
// FILES (pictures, videos, documents, profile photos)
// TDLib keeps a message's media as files it downloads on request into its
// files directory. What a message brings by itself - its photo, the preview
// picture of its video or document - is asked for as the message is kept
// (FetchMedia); the rest when the application asks (DownloadAttachment).
// A file's arrival is updateFile, or downloadFile's own answer when it was
// there already; then everything it was for is told.
// ============================================================================

void TelegramProvider::WantFile(int32_t fileId, const FileUse& use, int32_t priority) {
    if (!fileId) return;
    auto& uses = fileUses_[fileId];
    bool known = false;
    for (const FileUse& u : uses) {
        if (u.kind == use.kind && u.id == use.id && u.messageId == use.messageId) known = true;
    }
    if (!known) uses.push_back(use);
    // Asked again (with a higher priority, say): TDLib takes it as the new priority.
    downloadQueue_.push_back({fileId, priority});
}

void TelegramProvider::FlushDownloads() {
    std::vector<std::pair<int32_t, int32_t>> queue;
    std::vector<int64_t> groups;
    std::vector<int64_t> supergroups;
    // Not open (yet, or any more): nothing is taken off the queues, so what
    // was asked for goes with the next pass instead of being lost. (Closing
    // the client empties them; a new session starts them empty.)
    std::shared_ptr<TdClient> client = Client();
    if (!client->IsOpen()) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        // The profile pictures whose time to be asked for again has come.
        const auto now = std::chrono::steady_clock::now();
        for (auto& entry : avatarRetries_) {
            AvatarRetry& retry = entry.second;
            if (!retry.waiting || now < retry.due) continue;
            retry.waiting = false;
            for (const FileUse& use : retry.uses) WantFile(entry.first, use, kPriorityAvatar);
        }
        queue.swap(downloadQueue_);
        groups.swap(groupInfoQueue_);
        supergroups.swap(supergroupQueue_);
    }
    if (queue.empty() && groups.empty() && supergroups.empty()) return;
    std::sort(supergroups.begin(), supergroups.end());
    supergroups.erase(std::unique(supergroups.begin(), supergroups.end()), supergroups.end());
    for (const int64_t supergroupId : supergroups) {
        // One page, the most recently active first: what a menu can show. The
        // count says how many more there are.
        client->Send(Request::GetSupergroupMembers(supergroupId, 0, kSupergroupMembersPage),
                     [this, supergroupId](const TdObject& members) {
            if (IsError(members)) return;
            std::vector<UltraIMEvent> events;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                TakeSupergroupMembers(supergroupId, members, events);
            }
            for (const auto& e : events) Emit(e);
        });
    }
    for (const int64_t basicGroupId : groups) {
        client->Send(Request::GetBasicGroupFullInfo(basicGroupId), [this, basicGroupId](const TdObject& info) {
            if (IsError(info)) return;
            std::vector<UltraIMEvent> events;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                TakeBasicGroupInfo(basicGroupId, info, events);
            }
            for (const auto& e : events) Emit(e);
        });
    }
    for (const auto& entry : queue) {
        const int32_t id = entry.first;
        debugOutput << "[Telegram] downloading file " << id << " (priority " << entry.second << ")" << std::endl;
        client->Send(Request::DownloadFile(id, entry.second), [this, id](const TdObject& answer) {
            if (IsError(answer)) OnDownloadFailed(id, ErrorText(answer));
            else OnFile(answer);
        });
    }
}

void TelegramProvider::OnDownloadFailed(int32_t fileId, const std::string& why) {
    debugOutput << "[Telegram] file " << fileId << " could not be downloaded: " << why << std::endl;
    std::vector<UltraIMAttachmentCallback> waiters;
    bool again = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        // A profile picture is tried again: nobody waits on it who could ask
        // a second time, and TDLib names it only when it changes.
        std::vector<FileUse> avatars;
        auto uses = fileUses_.find(fileId);
        if (uses != fileUses_.end()) {
            for (const FileUse& use : uses->second) {
                if (use.kind == FileUse::Kind::UserAvatar || use.kind == FileUse::Kind::ChatAvatar) avatars.push_back(use);
            }
            fileUses_.erase(uses);
        }
        if (!avatars.empty()) {
            AvatarRetry& retry = avatarRetries_[fileId];
            retry.uses = avatars;
            if (retry.tries < kAvatarRetries) {
                ++retry.tries;
                if (retry.tries == 1) {
                    // At once: most failures are a connection that just dropped.
                    for (const FileUse& use : avatars) WantFile(fileId, use, kPriorityAvatar);
                    again = true;
                } else {
                    retry.waiting = true;
                    retry.due = std::chrono::steady_clock::now() + kAvatarRetryPause;
                }
            } else {
                // Given up for now: the file forgotten, so the next update
                // that names this picture asks for it afresh.
                for (const FileUse& use : avatars) {
                    if (use.kind == FileUse::Kind::UserAvatar) {
                        auto user = users_.find(use.id);
                        if (user != users_.end() && user->second.avatarFileId == fileId) user->second.avatarFileId = 0;
                    } else {
                        auto chat = chats_.find(use.id);
                        if (chat != chats_.end() && chat->second.avatarFileId == fileId) chat->second.avatarFileId = 0;
                    }
                }
                avatarRetries_.erase(fileId);
            }
        }
        auto it = fileWaiters_.find(fileId);
        if (it != fileWaiters_.end()) {
            waiters = std::move(it->second);
            fileWaiters_.erase(it);
        }
    }
    for (const auto& waiter : waiters)
        waiter(UltraIMResult::Error(UltraIMResultCode::NetworkError, "Telegram could not fetch the file: " + why),
               UltraIMAttachment());
    if (again) FlushDownloads();
}

// The file a message being sent uploads: its video, document, voice note or
// photo (0 when it has none).
static int32_t UploadedFileOf(const TdObject& content) {
    const std::string type = TdType(content);
    TdObject file;
    if (type == "messageVideo") file = content["video"]["video"];
    else if (type == "messageDocument") file = content["document"]["document"];
    else if (type == "messageVoiceNote") file = content["voice_note"]["voice"];
    else if (type == "messageAudio") file = content["audio"]["audio"];
    else if (type == "messagePhoto") file = BestPhotoSize(content["photo"]["sizes"])["photo"];
    return static_cast<int32_t>(TdInt(file["id"]));
}

void TelegramProvider::ReportFileProgress(const TdObject& file) {
    const int32_t id = static_cast<int32_t>(TdInt(file["id"]));
    int64_t total = TdInt(file["size"]);
    if (!total) total = TdInt(file["expected_size"]);
    if (!id || total <= 0) return;
    UltraIMEvent progress;
    progress.type = UltraIMEventType::TransferProgress;
    progress.providerId = providerId_;
    progress.totalBytes = total;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto up = uploads_.find(id);
        if (up != uploads_.end()) {
            const bool complete = file["remote"]["is_uploading_completed"].GetBoolean(false);
            const int64_t sent = complete ? total : std::min(total, TdInt(file["remote"]["uploaded_size"]));
            const int percent = static_cast<int>(sent * 100 / total);
            if (percent == up->second.lastPercent && !complete) return;
            up->second.lastPercent = percent;
            progress.conversationId = up->second.conversationId;
            progress.message.conversationId = up->second.conversationId;
            progress.message.clientMessageId = up->second.clientId;
            progress.message.messageId = up->second.clientId;
            progress.transferredBytes = sent;
            progress.isUpload = true;
            if (complete) uploads_.erase(up);
        } else {
            auto uses = fileUses_.find(id);
            if (uses == fileUses_.end()) return;
            const FileUse* use = nullptr;
            for (const FileUse& u : uses->second) {
                if (u.kind == FileUse::Kind::MessageContent) use = &u;
            }
            if (!use) return;
            const int64_t here = std::min(total, TdInt(file["local"]["downloaded_size"]));
            const int percent = static_cast<int>(here * 100 / total);
            int& last = downloadPercent_[id];
            if (percent <= last && here < total) return;
            last = percent;
            if (here >= total) downloadPercent_.erase(id);
            auto chat = chats_.find(use->id);
            if (chat == chats_.end()) return;
            for (const auto& m : chat->second.recent) {
                if (m.messageId == use->messageId) progress.message = m;
            }
            if (progress.message.messageId.empty()) return;
            progress.conversationId = progress.message.conversationId;
            progress.contactId = progress.message.senderId;
            progress.transferredBytes = here;
            progress.isUpload = false;
        }
    }
    Emit(progress);
}

void TelegramProvider::OnFile(const TdObject& file) {
    ReportFileProgress(file);
    const TdFile f = FileFrom(file);
    if (!f.id || !f.done) return;       // on its way: nothing to say yet
    std::vector<UltraIMEvent> events;
    std::vector<UltraIMAttachmentCallback> waiters;
    UltraIMAttachment handed;           // what the waiters get
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto uses = fileUses_.find(f.id);
        if (uses != fileUses_.end()) {
            for (const FileUse& use : uses->second) {
                if (use.kind == FileUse::Kind::UserAvatar) {
                    auto user = users_.find(use.id);
                    if (user == users_.end()) continue;
                    user->second.avatarPath = f.path;
                    for (const auto& entry : chats_) {
                        if (entry.second.userId == use.id) ConversationChanged(entry.second, events);
                    }
                } else if (use.kind == FileUse::Kind::ChatAvatar) {
                    auto chat = chats_.find(use.id);
                    if (chat == chats_.end()) continue;
                    chat->second.avatarPath = f.path;
                    ConversationChanged(chat->second, events);
                } else {
                    auto chat = chats_.find(use.id);
                    if (chat == chats_.end()) continue;
                    for (auto& m : chat->second.recent) {
                        if (m.messageId != use.messageId) continue;
                        if (use.kind == FileUse::Kind::MessageContent) {
                            m.attachment.localPath = f.path;
                            m.attachment.isDownloaded = true;
                            if (f.size) m.attachment.fileSizeBytes = f.size;
                            handed = m.attachment;
                        } else {
                            m.attachment.thumbnailPath = f.path;
                        }
                        if (chat->second.hasLast && chat->second.last.messageId == m.messageId) chat->second.last = m;
                        UltraIMEvent e;
                        e.type = UltraIMEventType::MessageUpdate;
                        e.providerId = providerId_;
                        e.conversationId = m.conversationId;
                        e.contactId = m.senderId;
                        e.message = m;
                        events.push_back(e);
                        break;
                    }
                }
            }
            fileUses_.erase(uses);
        }
        avatarRetries_.erase(f.id);
        auto it = fileWaiters_.find(f.id);
        if (it != fileWaiters_.end()) {
            waiters = std::move(it->second);
            fileWaiters_.erase(it);
        }
    }
    if (!waiters.empty() && handed.localPath.empty()) {
        // The message is no longer kept here; the file is, all the same.
        handed.localPath = f.path;
        handed.isDownloaded = true;
        handed.fileSizeBytes = f.size;
        handed.remoteUrl = std::to_string(f.id);
    }
    debugOutput << "[Telegram] file " << f.id << " downloaded (" << events.size() << " updates, " << waiters.size()
                << " waiting)" << std::endl;
    for (const auto& e : events) Emit(e);
    for (const auto& waiter : waiters) waiter(UltraIMResult::Ok(), handed);
}

void TelegramProvider::TakeUserPhoto(User& user, const TdObject& profilePhoto) {
    const TdFile small = FileFrom(profilePhoto["small"]);
    if (!small.id) {
        user.avatarFileId = 0;
        user.avatarPath.clear();
        return;
    }
    if (small.id == user.avatarFileId && (!user.avatarPath.empty() || !small.done)) return;
    user.avatarFileId = small.id;
    user.avatarPath = small.done ? small.path : std::string();
    if (!small.done) WantFile(small.id, {FileUse::Kind::UserAvatar, user.id, std::string()}, kPriorityAvatar);
}

void TelegramProvider::TakeChatPhoto(Chat& chat, const TdObject& chatPhoto) {
    const TdFile small = FileFrom(chatPhoto["small"]);
    if (!small.id) {
        chat.avatarFileId = 0;
        chat.avatarPath.clear();
        return;
    }
    if (small.id == chat.avatarFileId && (!chat.avatarPath.empty() || !small.done)) return;
    chat.avatarFileId = small.id;
    chat.avatarPath = small.done ? small.path : std::string();
    if (!small.done) WantFile(small.id, {FileUse::Kind::ChatAvatar, chat.id, std::string()}, kPriorityAvatar);
}

void TelegramProvider::FetchMedia(Chat& chat, const UltraIMMessage& message) {
    auto it = chat.media.find(message.messageId);
    if (it == chat.media.end()) return;
    const Media& media = it->second;
    const UltraIMAttachment& a = message.attachment;
    // A picture comes by itself; a video, a file or a voice note is large,
    // so its preview picture comes and the rest waits to be asked for.
    // A Lottie sticker or animated emoji (.tgs) is a few kilobytes, and
    // the app plays it: it comes by itself too.
    const bool picture = message.type == UltraIMMessageType::Image ||
                         (message.type == UltraIMMessageType::Sticker &&
                          (a.mimeType == "image/webp" || a.mimeType == "application/x-tgsticker"));
    if (picture && !a.isDownloaded)
        WantFile(media.fileId, {FileUse::Kind::MessageContent, chat.id, message.messageId}, kPriorityMedia);
    // A Lottie sticker's preview picture comes as well: an app that cannot
    // play the animation shows it instead.
    const bool lottie = message.type == UltraIMMessageType::Sticker && a.mimeType == "application/x-tgsticker";
    if ((!picture || lottie) && a.thumbnailPath.empty())
        WantFile(media.thumbnailId, {FileUse::Kind::MessageThumbnail, chat.id, message.messageId}, kPriorityMedia);
}

void TelegramProvider::DownloadAttachment(const std::string& conversationId, const std::string& messageId,
                                          UltraIMAttachmentCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r, const UltraIMAttachment& a) { if (onResult) onResult(r, a); };
    int64_t chatId = 0;
    const UltraIMResult r = Connected(chatId, conversationId);
    if (!r) {
        finish(r, UltraIMAttachment());
        return;
    }
    UltraIMAttachment attachment;
    bool found = false, here = false;
    int32_t fileId = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto chat = chats_.find(chatId);
        if (chat != chats_.end()) {
            for (const auto& m : chat->second.recent) {
                if (m.messageId != messageId) continue;
                found = true;
                attachment = m.attachment;
                here = attachment.isDownloaded && !attachment.localPath.empty();
                break;
            }
            auto media = chat->second.media.find(messageId);
            if (media != chat->second.media.end()) fileId = media->second.fileId;
            if (found && !here && fileId) {
                fileWaiters_[fileId].push_back(finish);
                WantFile(fileId, {FileUse::Kind::MessageContent, chatId, messageId}, kPriorityAsked);
            }
        }
    }
    if (!found || (!here && !fileId)) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotFound,
                                    found ? "That message has no attachment" : "No such message"),
               UltraIMAttachment());
        return;
    }
    if (here) {
        finish(UltraIMResult::Ok(), attachment);
        return;
    }
    FlushDownloads();
}

// ============================================================================
// VIEWS OF THE STATE (mutex held)
// ============================================================================

TelegramProvider::Chat& TelegramProvider::StoreChat(const TdObject& object, std::vector<UltraIMEvent>& events) {
    const int64_t id = TdInt(object["id"]);
    Chat& chat = chats_[id];
    chat.id = id;
    chat.title = object["title"].GetString(chat.title);
    const TdObject& type = object["type"];
    const std::string t = TdType(type);
    if (t == "chatTypePrivate") {
        chat.kind = ChatKind::Private;
        chat.userId = TdInt(type["user_id"]);
    } else if (t == "chatTypeSecret") {
        chat.kind = ChatKind::Secret;
        chat.userId = TdInt(type["user_id"]);
    } else if (t == "chatTypeBasicGroup") {
        chat.kind = ChatKind::BasicGroup;
        chat.basicGroupId = TdInt(type["basic_group_id"]);
        // Its members and creator: asked once (FlushDownloads), then kept
        // current by updateBasicGroupFullInfo.
        if (chat.basicGroupId && !chat.fullInfoAsked) {
            chat.fullInfoAsked = true;
            groupInfoQueue_.push_back(chat.basicGroupId);
        }
    } else if (t == "chatTypeSupergroup") {
        chat.kind = type["is_channel"].GetBoolean(false) ? ChatKind::Channel : ChatKind::Supergroup;
        chat.supergroupId = TdInt(type["supergroup_id"]);
        // A supergroup's members (not a channel's subscribers): asked once, and
        // again when updateSupergroupFullInfo says their number changed.
        if (chat.kind == ChatKind::Supergroup && chat.supergroupId && !chat.fullInfoAsked) {
            chat.fullInfoAsked = true;
            supergroupQueue_.push_back(chat.supergroupId);
        }
    }
    if (object.Contains("photo")) TakeChatPhoto(chat, object["photo"]);
    for (const auto& p : object["positions"].GetElements()) {
        if (TdType(p["list"]) == "chatListMain") chat.order = TdInt(p["order"]);
    }
    chat.unread = static_cast<int>(object["unread_count"].GetInteger(chat.unread));
    chat.lastReadOutbox = TdInt(object["last_read_outbox_message_id"], chat.lastReadOutbox);
    UltraIMMessage last;
    if (object["last_message"].IsObject() && MessageFrom(object["last_message"], last)) {
        chat.last = last;
        chat.hasLast = true;
    }
    ConversationChanged(chat, events);
    return chat;
}

void TelegramProvider::TakeSupergroupMembers(int64_t supergroupId, const TdObject& members,
                                             std::vector<UltraIMEvent>& events) {
    for (auto& entry : chats_) {
        Chat& chat = entry.second;
        if (chat.kind != ChatKind::Supergroup || chat.supergroupId != supergroupId) continue;
        chat.members.clear();
        for (const auto& member : members["members"].GetElements()) {
            const TdObject& sender = member["member_id"];
            if (TdType(sender) != "messageSenderUser") continue;
            const int64_t user = TdInt(sender["user_id"]);
            chat.members.push_back(user);
            if (TdType(member["status"]) == "chatMemberStatusCreator") chat.creatorId = user;
        }
        chat.memberCount = static_cast<int>(members["total_count"].GetInteger(static_cast<int64_t>(chat.members.size())));
        ConversationChanged(chat, events);
    }
}

void TelegramProvider::TakeBasicGroupInfo(int64_t basicGroupId, const TdObject& info,
                                          std::vector<UltraIMEvent>& events) {
    for (auto& entry : chats_) {
        Chat& chat = entry.second;
        if (chat.kind != ChatKind::BasicGroup || chat.basicGroupId != basicGroupId) continue;
        chat.members.clear();
        for (const auto& member : info["members"].GetElements()) {
            const TdObject& sender = member["member_id"];
            if (TdType(sender) == "messageSenderUser") chat.members.push_back(TdInt(sender["user_id"]));
        }
        chat.creatorId = TdInt(info["creator_user_id"]);
        ConversationChanged(chat, events);
    }
}

void TelegramProvider::ConversationChanged(const Chat& chat, std::vector<UltraIMEvent>& events) const {
    if (chat.order == 0) return;        // not in the list (yet)
    UltraIMEvent e;
    e.type = UltraIMEventType::ConversationUpdate;
    e.providerId = providerId_;
    e.conversationId = std::to_string(chat.id);
    e.conversation = ConversationOf(chat);
    events.push_back(e);
}

std::string TelegramProvider::NameOf(int64_t userId) const {
    auto it = users_.find(userId);
    if (it == users_.end()) return std::to_string(userId);
    std::string name = it->second.firstName;
    if (!it->second.lastName.empty()) name += (name.empty() ? "" : " ") + it->second.lastName;
    if (name.empty()) name = it->second.username.empty() ? std::to_string(userId) : it->second.username;
    return name;
}

std::string TelegramProvider::AvatarOf(int64_t userId) const {
    auto it = users_.find(userId);
    return it == users_.end() ? std::string() : it->second.avatarPath;
}

bool TelegramProvider::MessageFrom(const TdObject& message, UltraIMMessage& out) {
    out = UltraIMMessage();
    const int64_t chatId = TdInt(message["chat_id"]);
    out.messageId = std::to_string(TdInt(message["id"]));
    out.clientMessageId = out.messageId;
    out.providerId = providerId_;
    out.conversationId = std::to_string(chatId);
    const TdObject& sender = message["sender_id"];
    if (TdType(sender) == "messageSenderUser") {
        const int64_t user = TdInt(sender["user_id"]);
        out.senderId = std::to_string(user);
        out.senderName = NameOf(user);
        out.senderAvatarPath = AvatarOf(user);
    } else {
        const int64_t from = TdInt(sender["chat_id"]);
        out.senderId = std::to_string(from);
        auto c = chats_.find(from);
        out.senderName = c != chats_.end() ? c->second.title : out.senderId;
        if (c != chats_.end()) out.senderAvatarPath = c->second.avatarPath;
    }
    out.timestampMs = message["date"].GetInteger(0) * 1000;
    out.isEdited = message["edit_date"].GetInteger(0) > 0;
    TakeReactions(message["interaction_info"], out);
    out.isOwn = message["is_outgoing"].GetBoolean(false);
    const std::string sending = TdType(message["sending_state"]);
    out.deliveryStatus = sending == "messageSendingStatePending" ? UltraIMDeliveryStatus::Sending
                       : sending == "messageSendingStateFailed"  ? UltraIMDeliveryStatus::Failed
                                                                 : UltraIMDeliveryStatus::Sent;
    // Still going out: the application knows it by the id it gave it.
    if (out.deliveryStatus == UltraIMDeliveryStatus::Sending) {
        auto client = tempToClient_.find(TdInt(message["id"]));
        if (client != tempToClient_.end()) out.clientMessageId = client->second;
    }
    auto chat = chats_.find(chatId);
    if (out.isOwn && out.deliveryStatus == UltraIMDeliveryStatus::Sent && chat != chats_.end() &&
        TdInt(message["id"]) <= chat->second.lastReadOutbox)
        out.deliveryStatus = UltraIMDeliveryStatus::Read;

    const TdObject& content = message["content"];
    const std::string type = TdType(content);
    const std::string caption = content["caption"]["text"].GetString();
    const std::string who = out.senderName;
    Media media;
    if (type == "messageText") {
        out.text = content["text"]["text"].GetString();
    } else if (type == "messagePhoto") {
        out.type = UltraIMMessageType::Image;
        out.text = caption;
        AttachmentFrom(content, out, media);
    } else if (type == "messageDocument") {
        out.type = UltraIMMessageType::File;
        AttachmentFrom(content, out, media);
        out.text = caption;
    } else if (type == "messageVideo" || type == "messageAnimation" || type == "messageVideoNote") {
        out.type = UltraIMMessageType::Video;
        out.text = caption;
        AttachmentFrom(content, out, media);
    } else if (type == "messageAudio") {
        out.type = UltraIMMessageType::Audio;
        out.text = content["audio"]["title"].GetString(caption);
        AttachmentFrom(content, out, media);
    } else if (type == "messageVoiceNote") {
        out.type = UltraIMMessageType::Audio;
        out.text = caption.empty() ? std::string("voice message") : caption;
        AttachmentFrom(content, out, media);
    } else if (type == "messageSticker") {
        out.type = UltraIMMessageType::Sticker;
        out.text = content["sticker"]["emoji"].GetString();
        AttachmentFrom(content, out, media);
    } else if (type == "messageAnimatedEmoji") {
        // An emoji sent alone, which Telegram plays as an animation: a
        // sticker (its first frame as a picture where one can be drawn),
        // the emoji itself where it has none.
        out.type = UltraIMMessageType::Sticker;
        out.text = content["emoji"].GetString();
        AttachmentFrom(content, out, media);
    } else if (type == "messageBasicGroupChatCreate" || type == "messageSupergroupChatCreate") {
        out.type = UltraIMMessageType::SystemEvent;
        out.text = who + " created the group \"" + content["title"].GetString() + "\"";
    } else if (type == "messageChatChangeTitle") {
        out.type = UltraIMMessageType::SystemEvent;
        out.text = who + " named the group \"" + content["title"].GetString() + "\"";
    } else if (type == "messageChatAddMembers") {
        out.type = UltraIMMessageType::SystemEvent;
        std::string names;
        for (const auto& u : content["member_user_ids"].GetElements())
            names += (names.empty() ? "" : ", ") + NameOf(TdInt(u));
        out.text = who + " added " + names;
    } else if (type == "messageChatJoinByLink" || type == "messageChatJoinByRequest") {
        out.type = UltraIMMessageType::SystemEvent;
        out.text = who + " joined";
    } else if (type == "messageChatDeleteMember") {
        out.type = UltraIMMessageType::SystemEvent;
        const int64_t user = TdInt(content["user_id"]);
        out.text = user == TdInt(sender["user_id"]) ? who + " left" : who + " removed " + NameOf(user);
    } else if (type == "messageContactRegistered") {
        out.type = UltraIMMessageType::SystemEvent;
        out.text = who + " joined Telegram";
    } else {
        out.text = "[" + (type.size() > 7 ? type.substr(7) : type) + " - not shown in ChatCube yet]";
    }

    if (chat != chats_.end() && (media.fileId || media.thumbnailId)) chat->second.media[out.messageId] = media;

    const TdObject& reply = message["reply_to"];
    if (TdType(reply) == "messageReplyToMessage" && TdInt(reply["chat_id"], chatId) == chatId) {
        out.replyTo.messageId = std::to_string(TdInt(reply["message_id"]));
        if (chat != chats_.end()) {
            for (const auto& m : chat->second.recent) {
                if (m.messageId != out.replyTo.messageId) continue;
                out.replyTo.senderId = m.senderId;
                out.replyTo.senderName = m.senderName;
                out.replyTo.textSnippet = SnippetOf(m).substr(0, 80);
                break;
            }
        }
    }
    return true;
}

void TelegramProvider::AttachmentFrom(const TdObject& content, UltraIMMessage& out, Media& media) const {
    const std::string type = TdType(content);
    UltraIMAttachment& a = out.attachment;
    TdFile file, thumbnail;
    if (type == "messagePhoto") {
        const TdObject size = BestPhotoSize(content["photo"]["sizes"]);
        file = FileFrom(size["photo"]);
        a.width = static_cast<int>(TdInt(size["width"]));
        a.height = static_cast<int>(TdInt(size["height"]));
        a.mimeType = "image/jpeg";
    } else if (type == "messageVideo" || type == "messageAnimation") {
        const TdObject& v = content[type == "messageVideo" ? "video" : "animation"];
        file = FileFrom(v[type == "messageVideo" ? "video" : "animation"]);
        thumbnail = FileFrom(v["thumbnail"]["file"]);
        a.width = static_cast<int>(TdInt(v["width"]));
        a.height = static_cast<int>(TdInt(v["height"]));
        a.durationSeconds = static_cast<double>(TdInt(v["duration"]));
        a.fileName = v["file_name"].GetString();
        a.mimeType = v["mime_type"].GetString();
    } else if (type == "messageVideoNote") {
        const TdObject& v = content["video_note"];
        file = FileFrom(v["video"]);
        thumbnail = FileFrom(v["thumbnail"]["file"]);
        a.width = a.height = static_cast<int>(TdInt(v["length"]));
        a.durationSeconds = static_cast<double>(TdInt(v["duration"]));
        a.mimeType = "video/mp4";
    } else if (type == "messageDocument") {
        const TdObject& d = content["document"];
        file = FileFrom(d["document"]);
        thumbnail = FileFrom(d["thumbnail"]["file"]);
        a.fileName = d["file_name"].GetString();
        a.mimeType = d["mime_type"].GetString();
    } else if (type == "messageAudio") {
        const TdObject& au = content["audio"];
        file = FileFrom(au["audio"]);
        a.durationSeconds = static_cast<double>(TdInt(au["duration"]));
        a.fileName = au["file_name"].GetString();
        a.mimeType = au["mime_type"].GetString();
    } else if (type == "messageVoiceNote") {
        const TdObject& vn = content["voice_note"];
        file = FileFrom(vn["voice"]);
        a.durationSeconds = static_cast<double>(TdInt(vn["duration"]));
        a.mimeType = vn["mime_type"].GetString("audio/ogg");
    } else if (type == "messageSticker" || type == "messageAnimatedEmoji") {
        const TdObject& st = type == "messageSticker" ? content["sticker"] : content["animated_emoji"]["sticker"];
        file = FileFrom(st["sticker"]);
        // Its preview picture, when it is one: an animated sticker's can be
        // an animation itself (Lottie, a video), which nothing here draws.
        const std::string preview = TdType(st["thumbnail"]["format"]);
        if (preview != "thumbnailFormatTgs" && preview != "thumbnailFormatWebm" && preview != "thumbnailFormatMpeg4")
            thumbnail = FileFrom(st["thumbnail"]["file"]);
        a.width = static_cast<int>(TdInt(st["width"]));
        a.height = static_cast<int>(TdInt(st["height"]));
        const std::string format = TdType(st["format"]);
        a.mimeType = format == "stickerFormatWebp" ? "image/webp"
                   : format == "stickerFormatWebm" ? "video/webm"
                                                   : "application/x-tgsticker";
    }
    a.remoteUrl = file.id ? std::to_string(file.id) : std::string();
    a.fileSizeBytes = file.size;
    a.localPath = file.done ? file.path : std::string();
    a.isDownloaded = file.done;
    a.thumbnailPath = thumbnail.done ? thumbnail.path : std::string();
    media.fileId = file.id;
    media.thumbnailId = thumbnail.id;
}

void TelegramProvider::Remember(Chat& chat, const UltraIMMessage& message) {
    for (auto& m : chat.recent) {
        if (m.messageId == message.messageId) {
            m = message;
            return;
        }
    }
    auto at = std::upper_bound(chat.recent.begin(), chat.recent.end(), message,
                               [](const UltraIMMessage& a, const UltraIMMessage& b) {
                                   return a.timestampMs < b.timestampMs;
                               });
    chat.recent.insert(at, message);
    while (chat.recent.size() > kRecentCap) {
        chat.media.erase(chat.recent.front().messageId);
        chat.recent.pop_front();
    }
    if (!chat.hasLast || message.timestampMs >= chat.last.timestampMs) {
        chat.last = message;
        chat.hasLast = true;
    }
}

UltraIMConversation TelegramProvider::ConversationOf(const Chat& chat) const {
    UltraIMConversation c;
    c.conversationId = std::to_string(chat.id);
    c.providerId = providerId_;
    c.title = chat.title;
    c.avatarPath = chat.avatarPath;
    if (chat.kind == ChatKind::Private || chat.kind == ChatKind::Secret) {
        c.directContactId = std::to_string(chat.userId);
        if (c.title.empty()) c.title = NameOf(chat.userId);
        if (c.avatarPath.empty()) c.avatarPath = AvatarOf(chat.userId);
        if (myId_) c.memberIds.push_back(std::to_string(myId_));
        c.memberIds.push_back(c.directContactId);
        auto u = users_.find(chat.userId);
        if (u != users_.end()) {
            c.presence = u->second.presence;
            c.lastSeenMs = u->second.lastSeenMs;
        }
    }
    if (chat.kind == ChatKind::BasicGroup || chat.kind == ChatKind::Supergroup) {
        for (const int64_t m : chat.members) c.memberIds.push_back(std::to_string(m));
        if (chat.creatorId) c.ownerId = std::to_string(chat.creatorId);
        // A supergroup lists a first page; the count is everyone.
        if (chat.kind == ChatKind::Supergroup && chat.memberCount > static_cast<int>(chat.members.size()))
            c.memberCount = chat.memberCount;
    }
    for (const std::string& m : c.memberIds) {
        const std::string name = NameOf(ToId(m));
        if (!name.empty()) c.memberNames[m] = name;
    }
    c.isGroup = c.directContactId.empty();
    c.isEncrypted = chat.kind == ChatKind::Secret;
    if (chat.hasLast) {
        c.lastMessageSnippet = SnippetOf(chat.last);
        c.lastMessageTimeMs = chat.last.timestampMs;
    }
    c.unreadCount = chat.unread;
    return c;
}

// ============================================================================
// DATA
// ============================================================================

void TelegramProvider::FetchConversations(UltraIMConversationsCallback onResult) {
    std::vector<std::pair<int64_t, UltraIMConversation>> listed;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& entry : chats_) {
            if (entry.second.order != 0) listed.push_back({entry.second.order, ConversationOf(entry.second)});
        }
    }
    // TDLib's own order: pinned first, then by the last message.
    std::sort(listed.begin(), listed.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<UltraIMConversation> list;
    for (auto& entry : listed) list.push_back(std::move(entry.second));
    onResult(UltraIMResult::Ok(), list);
}

void TelegramProvider::FetchContacts(UltraIMContactsCallback onResult) {
    std::vector<UltraIMContact> out;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& entry : chats_) {
            const Chat& chat = entry.second;
            if (chat.kind != ChatKind::Private || chat.order == 0) continue;
            UltraIMContact contact;
            contact.contactId = std::to_string(chat.userId);
            contact.providerId = providerId_;
            contact.displayName = NameOf(chat.userId);
            contact.avatarPath = AvatarOf(chat.userId);
            auto u = users_.find(chat.userId);
            if (u != users_.end()) {
                contact.presence = u->second.presence;
                contact.lastSeenMs = u->second.lastSeenMs;
            }
            out.push_back(contact);
        }
    }
    onResult(UltraIMResult::Ok(), out);
}

UltraIMResult TelegramProvider::Connected(int64_t& chatId, const std::string& conversationId) {
    if (!Client()->IsOpen() || state_ == UltraIMConnectionState::Disconnected || GetLocalUserId().empty())
        return UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in to Telegram");
    chatId = ToId(conversationId);
    std::lock_guard<std::mutex> lock(mutex_);
    if (!chatId || !chats_.count(chatId)) return UltraIMResult::Error(UltraIMResultCode::NotFound, "No such chat");
    return UltraIMResult::Ok();
}

void TelegramProvider::FetchMessages(const std::string& conversationId, const std::string& beforeMessageId, int limit,
                                     UltraIMMessagesCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult r = Connected(chatId, conversationId);
    if (!r) {
        onResult(r, {});
        return;
    }
    if (limit <= 0) limit = 50;
    // TDLib answers a page with what it has at hand, often fewer than asked:
    // ask again from the oldest until the page is full or history ends.
    // What its database holds first (no network: milliseconds), the network
    // only for what it does not hold - each network round costs a round trip,
    // and a chat that waited for ten of them took seconds to open.
    struct Page {
        std::vector<UltraIMMessage> messages;   // newest first
        int64_t before = 0;
        int wanted = 0;
        int rounds = 0;                         // network rounds
        int localRounds = 0;
        bool local = true;
    };
    auto page = std::make_shared<Page>();
    page->before = ToId(beforeMessageId);
    page->wanted = limit;
    auto next = std::make_shared<std::function<void()>>();
    *next = [this, chatId, page, next, onResult]() {
        const int64_t from = page->messages.empty() ? page->before : ToId(page->messages.back().messageId);
        const int ask = std::min(100, page->wanted - static_cast<int>(page->messages.size()) + 1);
        Client()->Send(Request::GetChatHistory(chatId, from, ask, page->local),
                       [this, chatId, page, next, onResult](const TdObject& a) {
            if (IsError(a)) {
                onResult(UltraIMResult::Error(UltraIMResultCode::NetworkError, ErrorText(a)), {});
                *next = nullptr;
                return;
            }
            size_t added = 0;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto chat = chats_.find(chatId);
                for (const auto& raw : a["messages"].GetElements()) {
                    UltraIMMessage m;
                    if (!MessageFrom(raw, m)) continue;
                    // from_message_id itself comes back too.
                    const int64_t id = ToId(m.messageId);
                    const int64_t bound =
                        page->messages.empty() ? page->before : ToId(page->messages.back().messageId);
                    if (bound && id >= bound) continue;
                    page->messages.push_back(m);
                    if (chat != chats_.end()) {
                        Remember(chat->second, m);
                        FetchMedia(chat->second, m);
                    }
                    ++added;
                }
            }
            FlushDownloads();
            const bool short_ = static_cast<int>(page->messages.size()) < page->wanted;
            if (page->local) {
                // The database has no more of it: the network for the rest.
                if (!added || ++page->localRounds >= 20) page->local = false;
                if (short_) {
                    (*next)();
                    return;
                }
            } else if (added && short_ && ++page->rounds < 10) {
                (*next)();
                return;
            }
            std::vector<UltraIMMessage> out(page->messages.rbegin(), page->messages.rend());
            if (static_cast<int>(out.size()) > page->wanted)
                out.erase(out.begin(), out.begin() + (static_cast<std::ptrdiff_t>(out.size()) - page->wanted));
            onResult(UltraIMResult::Ok(), out);
            *next = nullptr;
        });
    };
    (*next)();
}

void TelegramProvider::SearchMessages(const UltraIMMessageSearch& search, UltraIMSearchCallback onResult) {
    if (search.conversationId.empty()) {
        onResult(Unsupported("searching every conversation at once"), UltraIMSearchPage());
        return;
    }
    int64_t chatId = 0;
    const UltraIMResult r = Connected(chatId, search.conversationId);
    if (!r) {
        onResult(r, UltraIMSearchPage());
        return;
    }
    const char* filter = "searchMessagesFilterEmpty";
    switch (search.kind) {
        case UltraIMSearchKind::AnyKind: break;
        case UltraIMSearchKind::Images:  filter = "searchMessagesFilterPhoto"; break;
        case UltraIMSearchKind::Videos:  filter = "searchMessagesFilterVideo"; break;
        case UltraIMSearchKind::Media:   filter = "searchMessagesFilterPhotoAndVideo"; break;
        case UltraIMSearchKind::Files:   filter = "searchMessagesFilterDocument"; break;
        case UltraIMSearchKind::Links:   filter = "searchMessagesFilterUrl"; break;
        case UltraIMSearchKind::Audio:   filter = "searchMessagesFilterVoiceNote"; break;
    }
    const int limit = std::min(100, search.limit > 0 ? search.limit : 50);      // TDLib's most
    const int64_t from = ToId(search.cursor);
    Client()->Send(Request::SearchChatMessages(chatId, Trim(search.text), from, limit, filter),
                   [this, chatId, from, onResult](const TdObject& a) {
                       if (IsError(a)) {
                           onResult(UltraIMResult::Error(UltraIMResultCode::NetworkError, ErrorText(a)),
                                    UltraIMSearchPage());
                           return;
                       }
                       UltraIMSearchPage page;
                       {
                           std::lock_guard<std::mutex> lock(mutex_);
                           auto chat = chats_.find(chatId);
                           for (const auto& raw : a["messages"].GetElements()) {        // newest first
                               UltraIMMessage m;
                               if (!MessageFrom(raw, m)) continue;
                               if (from && ToId(m.messageId) > from) continue;     // newer than asked for
                               // "X joined the group" is not something a person looks for.
                               if (m.type == UltraIMMessageType::SystemEvent) continue;
                               page.messages.push_back(m);
                               if (chat != chats_.end()) {
                                   Remember(chat->second, m);
                                   FetchMedia(chat->second, m);
                               }
                           }
                       }
                       // 0: Telegram has nothing older that matches.
                       const int64_t next = TdInt(a["next_from_message_id"]);
                       if (next) page.nextCursor = std::to_string(next);
                       FlushDownloads();
                       onResult(UltraIMResult::Ok(), page);
                   });
}

void TelegramProvider::ResolveUser(const std::string& address,
                                   std::function<void(const UltraIMResult&, int64_t)> done) {
    const std::string a = Trim(address);
    if (const int64_t id = ToId(a); id > 0 && a[0] != '+' && a.size() < 15) {
        // A user id we know already.
        std::lock_guard<std::mutex> lock(mutex_);
        if (users_.count(id)) {
            done(UltraIMResult::Ok(), id);
            return;
        }
    }
    if (IsPhone(a)) {
        std::string digits;
        for (char c : a) {
            if (std::isdigit(static_cast<unsigned char>(c))) digits += c;
        }
        Client()->Send(Request::SearchUserByPhone(digits), [done, a](const TdObject& user) {
            if (IsError(user)) {
                done(UltraIMResult::Error(UltraIMResultCode::NotFound, "Nobody on Telegram has the number " + a), 0);
                return;
            }
            done(UltraIMResult::Ok(), TdInt(user["id"]));
        });
        return;
    }
    const std::string name = Username(a);
    if (name.empty()) {
        done(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                  "A Telegram contact is a @username or a phone number with its country code"),
             0);
        return;
    }
    Client()->Send(Request::SearchPublicChat(name), [done, name](const TdObject& chat) {
        if (IsError(chat) || TdType(chat["type"]) != "chatTypePrivate") {
            done(UltraIMResult::Error(UltraIMResultCode::NotFound, "No Telegram user is called @" + name), 0);
            return;
        }
        done(UltraIMResult::Ok(), TdInt(chat["type"]["user_id"]));
    });
}

void TelegramProvider::AddContact(const std::string& address, UltraIMConversationCallback onResult) {
    if (!Client()->IsOpen() || GetLocalUserId().empty()) {
        onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in to Telegram"), {});
        return;
    }
    ResolveUser(address, [this, onResult](const UltraIMResult& r, int64_t userId) {
        if (!r) return onResult(r, {});
        if (std::to_string(userId) == GetLocalUserId())
            return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "That is you"), {});
        Client()->Send(Request::CreatePrivateChat(userId), [this, onResult](const TdObject& chat) {
            if (IsError(chat)) return onResult(UltraIMResult::Error(UltraIMResultCode::Unknown, ErrorText(chat)), {});
            std::vector<UltraIMEvent> events;
            UltraIMConversation c;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                Chat& stored = StoreChat(chat, events);
                c = ConversationOf(stored);
            }
            for (const auto& e : events) Emit(e);
            FlushDownloads();
            onResult(UltraIMResult::Ok(), c);
        });
    });
}

void TelegramProvider::CreateGroup(const std::string& title, const std::vector<std::string>& memberIds,
                                   UltraIMConversationCallback onResult) {
    if (!Client()->IsOpen() || GetLocalUserId().empty()) {
        onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in to Telegram"), {});
        return;
    }
    if (Trim(title).empty()) {
        onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "A group needs a name"), {});
        return;
    }
    // Everyone resolved one after another, then the group.
    struct Members {
        std::vector<std::string> addresses;
        std::vector<int64_t> ids;
    };
    auto members = std::make_shared<Members>();
    members->addresses = memberIds;
    auto next = std::make_shared<std::function<void()>>();
    *next = [this, title, members, next, onResult]() {
        if (members->ids.size() < members->addresses.size()) {
            ResolveUser(members->addresses[members->ids.size()], [members, next, onResult](const UltraIMResult& r, int64_t id) {
                if (!r) {
                    onResult(r, {});
                    *next = nullptr;
                    return;
                }
                members->ids.push_back(id);
                (*next)();
            });
            return;
        }
        Client()->Send(Request::CreateBasicGroup(members->ids, Trim(title)), [this, next, onResult](const TdObject& created) {
            *next = nullptr;    // (not from inside itself: its captures would go with it)
            if (IsError(created))
                return onResult(UltraIMResult::Error(UltraIMResultCode::Unknown, ErrorText(created)), {});
            // TDLib 1.8.32 and later answer createdBasicGroupChat, earlier ones the chat.
            const int64_t chatId = TdType(created) == "chat" ? TdInt(created["id"]) : TdInt(created["chat_id"]);
            Client()->Send(Request::GetChat(chatId), [this, onResult](const TdObject& chat) {
                if (IsError(chat)) return onResult(UltraIMResult::Error(UltraIMResultCode::Unknown, ErrorText(chat)), {});
                std::vector<UltraIMEvent> events;
                UltraIMConversation c;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    c = ConversationOf(StoreChat(chat, events));
                }
                for (const auto& e : events) Emit(e);
                FlushDownloads();
                onResult(UltraIMResult::Ok(), c);
            });
        });
    };
    (*next)();
}

UltraIMResult TelegramProvider::ResultOf(const TdObject& answer) {
    if (!IsError(answer)) return UltraIMResult::Ok();
    const std::string text = ErrorText(answer);
    // What the account may not do here: an administrator's right, or none.
    const bool forbidden = answer["code"].GetInteger(0) == 403 || text.find("ADMIN_REQUIRED") != std::string::npos ||
                           text.find("RIGHT_FORBIDDEN") != std::string::npos ||
                           text.find("Not enough rights") != std::string::npos;
    return UltraIMResult::Error(forbidden ? UltraIMResultCode::PermissionDenied : UltraIMResultCode::Unknown, text);
}

void TelegramProvider::RenameGroup(const std::string& conversationId, const std::string& title,
                                   UltraIMConversationCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult target = Connected(chatId, conversationId);
    if (!target) return onResult(target, {});
    const std::string name = Trim(title);
    Client()->Send(Request::SetChatTitle(chatId, name), [this, chatId, name, onResult](const TdObject& answer) {
        const UltraIMResult r = ResultOf(answer);
        if (!r) return onResult(r, {});
        // updateChatTitle tells everyone; the answer has the name at once.
        UltraIMConversation c;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = chats_.find(chatId);
            if (it != chats_.end()) {
                it->second.title = name;
                c = ConversationOf(it->second);
            }
        }
        onResult(UltraIMResult::Ok(), c);
    });
}

void TelegramProvider::AddGroupMembers(const std::string& conversationId, const std::vector<std::string>& memberIds,
                                       UltraIMConversationCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult target = Connected(chatId, conversationId);
    if (!target) return onResult(target, {});
    // Everyone resolved one after another (as for CreateGroup), then added.
    struct Members {
        std::vector<std::string> addresses;
        std::vector<int64_t> ids;
    };
    auto members = std::make_shared<Members>();
    members->addresses = memberIds;
    auto next = std::make_shared<std::function<void()>>();
    *next = [this, chatId, members, next, onResult]() {
        if (members->ids.size() < members->addresses.size()) {
            ResolveUser(members->addresses[members->ids.size()], [members, next, onResult](const UltraIMResult& r, int64_t id) {
                if (!r) {
                    onResult(r, {});
                    *next = nullptr;
                    return;
                }
                members->ids.push_back(id);
                (*next)();
            });
            return;
        }
        Client()->Send(Request::AddChatMembers(chatId, members->ids), [this, chatId, members, next, onResult](const TdObject& answer) {
            *next = nullptr;    // (not from inside itself: its captures would go with it)
            const UltraIMResult r = ResultOf(answer);
            if (!r) return onResult(r, {});
            // TDLib 1.8.34 and later answer the ones it could not add (their
            // privacy settings), earlier ones ok.
            const size_t refused = answer["failed_to_add_members"].GetElements().size();
            UltraIMConversation c;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = chats_.find(chatId);
                if (it != chats_.end()) {
                    // The full info that follows confirms them; until then they are in.
                    Chat& chat = it->second;
                    for (const int64_t id : members->ids) {
                        if (std::find(chat.members.begin(), chat.members.end(), id) == chat.members.end())
                            chat.members.push_back(id);
                    }
                    c = ConversationOf(chat);
                }
            }
            {
                // A supergroup's page of members, as it is now.
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = chats_.find(chatId);
                if (it != chats_.end() && it->second.kind == ChatKind::Supergroup && it->second.supergroupId)
                    supergroupQueue_.push_back(it->second.supergroupId);
            }
            FlushDownloads();
            if (refused > 0) {
                return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                     std::to_string(refused) + " of them could not be added: "
                                                     "their Telegram privacy settings do not allow it"), c);
            }
            onResult(UltraIMResult::Ok(), c);
        });
    };
    (*next)();
}

void TelegramProvider::RemoveGroupMember(const std::string& conversationId, const std::string& memberId,
                                         UltraIMResultCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult target = Connected(chatId, conversationId);
    if (!target) return onResult(target);
    const int64_t userId = ToId(Trim(memberId));
    if (userId <= 0) return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a Telegram user id"));
    if (userId == myId_) return LeaveConversation(conversationId, onResult);
    Client()->Send(Request::RemoveChatMember(chatId, userId), [this, chatId, onResult](const TdObject& answer) {
        const UltraIMResult r = ResultOf(answer);
        if (r) {
            // A supergroup's page of members, as it is now.
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = chats_.find(chatId);
                if (it != chats_.end() && it->second.kind == ChatKind::Supergroup && it->second.supergroupId)
                    supergroupQueue_.push_back(it->second.supergroupId);
            }
            FlushDownloads();
        }
        onResult(r);
    });
}

void TelegramProvider::BlockGroupMember(const std::string& conversationId, const std::string& memberId,
                                        UltraIMResultCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult target = Connected(chatId, conversationId);
    if (!target) return onResult(target);
    const int64_t userId = ToId(Trim(memberId));
    if (userId <= 0) return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a Telegram user id"));
    if (userId == myId_)
        return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "You cannot ban yourself"));
    Client()->Send(Request::BanChatMember(chatId, userId), [this, chatId, onResult](const TdObject& answer) {
        const UltraIMResult r = ResultOf(answer);
        if (r) {
            // The members, as they are now.
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = chats_.find(chatId);
                if (it != chats_.end() && it->second.kind == ChatKind::Supergroup && it->second.supergroupId)
                    supergroupQueue_.push_back(it->second.supergroupId);
            }
            FlushDownloads();
        }
        onResult(r);
    });
}

void TelegramProvider::UnblockGroupMember(const std::string& conversationId, const std::string& memberId,
                                          UltraIMResultCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult target = Connected(chatId, conversationId);
    if (!target) return onResult(target);
    const int64_t userId = ToId(Trim(memberId));
    if (userId <= 0) return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a Telegram user id"));
    Client()->Send(Request::UnbanChatMember(chatId, userId),
                   [onResult](const TdObject& answer) { onResult(ResultOf(answer)); });
}

void TelegramProvider::FetchBlockedMembers(const std::string& conversationId, UltraIMContactsCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult target = Connected(chatId, conversationId);
    if (!target) return onResult(target, {});
    int64_t supergroupId = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = chats_.find(chatId);
        if (it != chats_.end() && it->second.kind == ChatKind::Supergroup) supergroupId = it->second.supergroupId;
    }
    // A basic group keeps no list: a ban there takes the member out, no more.
    if (!supergroupId) return onResult(UltraIMResult::Ok(), {});
    Client()->Send(Request::GetBannedSupergroupMembers(supergroupId, 0, kSupergroupMembersPage),
                   [this, onResult](const TdObject& members) {
        const UltraIMResult r = ResultOf(members);
        if (!r) return onResult(r, {});
        std::vector<UltraIMContact> list;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (const auto& member : members["members"].GetElements()) {
                const TdObject& sender = member["member_id"];
                if (TdType(sender) != "messageSenderUser") continue;    // a chat banned from writing: not a person
                const int64_t user = TdInt(sender["user_id"]);
                UltraIMContact person;
                person.contactId = std::to_string(user);
                person.displayName = NameOf(user);
                person.avatarPath = AvatarOf(user);
                list.push_back(person);
            }
        }
        onResult(UltraIMResult::Ok(), list);
    });
}

void TelegramProvider::BlockContact(const std::string& contactId, UltraIMResultCallback onResult) {
    if (!Client()->IsOpen() || state_ == UltraIMConnectionState::Disconnected || GetLocalUserId().empty())
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in to Telegram"));
    const int64_t userId = ToId(Trim(contactId));
    if (userId <= 0) return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a Telegram user id"));
    if (userId == myId_)
        return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "You cannot block yourself"));
    Client()->Send(Request::SetUserBlocked(userId, true),
                   [onResult](const TdObject& answer) { onResult(ResultOf(answer)); });
}

void TelegramProvider::UnblockContact(const std::string& contactId, UltraIMResultCallback onResult) {
    if (!Client()->IsOpen() || state_ == UltraIMConnectionState::Disconnected || GetLocalUserId().empty())
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in to Telegram"));
    const int64_t userId = ToId(Trim(contactId));
    if (userId <= 0) return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a Telegram user id"));
    Client()->Send(Request::SetUserBlocked(userId, false),
                   [onResult](const TdObject& answer) { onResult(ResultOf(answer)); });
}

void TelegramProvider::FetchBlockedContacts(UltraIMContactsCallback onResult) {
    if (!Client()->IsOpen() || state_ == UltraIMConnectionState::Disconnected || GetLocalUserId().empty())
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in to Telegram"), {});
    Client()->Send(Request::GetBlockedUsers(0, kBlockedPage), [this, onResult](const TdObject& senders) {
        const UltraIMResult r = ResultOf(senders);
        if (!r) return onResult(r, {});
        std::vector<UltraIMContact> list;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (const auto& sender : senders["senders"].GetElements()) {
                if (TdType(sender) != "messageSenderUser") continue;     // a channel blocked: not a person
                const int64_t user = TdInt(sender["user_id"]);
                UltraIMContact person;
                person.contactId = std::to_string(user);
                person.displayName = NameOf(user);
                person.avatarPath = AvatarOf(user);
                list.push_back(person);
            }
        }
        onResult(UltraIMResult::Ok(), list);
    });
}

void TelegramProvider::Report(const std::string& conversationId, const std::vector<std::string>& messageIds,
                              const std::string& optionId, const std::string& text, UltraIMReportCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult target = Connected(chatId, conversationId);
    if (!target) return onResult(target, {});
    std::vector<int64_t> ids;
    for (const std::string& id : messageIds) {
        const int64_t message = ToId(Trim(id));
        if (message <= 0)
            return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a Telegram message id"), {});
        ids.push_back(message);
    }
    Client()->Send(Request::ReportChat(chatId, optionId, ids, text), [onResult](const TdObject& answer) {
        const UltraIMResult r = ResultOf(answer);
        if (!r) return onResult(r, {});
        UltraIMReportState state;
        const std::string type = TdType(answer);
        if (type == "reportChatResultOptionRequired") {
            state.step = UltraIMReportStep::ChooseOption;
            state.title = answer["title"].GetString();
            for (const auto& option : answer["options"].GetElements())
                state.options.push_back({option["id"].GetString(), option["text"].GetString()});
            if (state.options.empty())
                return onResult(UltraIMResult::Error(UltraIMResultCode::Unknown, "Telegram offered no reason to choose"),
                                {});
        } else if (type == "reportChatResultTextRequired") {
            state.step = UltraIMReportStep::AddText;
            state.optionId = answer["option_id"].GetString();
            state.textOptional = answer["is_optional"].GetBoolean(false);
        } else if (type == "reportChatResultMessagesRequired") {
            state.step = UltraIMReportStep::ChooseMessages;
        } else if (type != "reportChatResultOk") {
            return onResult(UltraIMResult::Error(UltraIMResultCode::Unknown, "Telegram answered " + type), {});
        }
        onResult(UltraIMResult::Ok(), state);
    });
}

void TelegramProvider::LeaveConversation(const std::string& conversationId, UltraIMResultCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult target = Connected(chatId, conversationId);
    if (!target) return onResult(target);
    bool personal = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const Chat& chat = chats_[chatId];
        personal = chat.kind == ChatKind::Private || chat.kind == ChatKind::Secret;
    }
    // A private chat cannot be left: its history goes, for us alone, and the chat off the list.
    const TdObject request = personal ? Request::DeleteChatHistory(chatId) : Request::LeaveChat(chatId);
    Client()->Send(request, [this, chatId, onResult](const TdObject& answer) {
        const UltraIMResult r = ResultOf(answer);
        if (!r) return onResult(r);
        // Off the list now; the updateChatPosition that follows finds it gone.
        bool listed = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = chats_.find(chatId);
            if (it != chats_.end()) {
                listed = it->second.order != 0;
                it->second.order = 0;
            }
        }
        if (listed) {
            UltraIMEvent e;
            e.type = UltraIMEventType::ConversationRemove;
            e.providerId = providerId_;
            e.conversationId = std::to_string(chatId);
            Emit(e);
        }
        onResult(UltraIMResult::Ok());
    });
}

// ============================================================================
// SENDING
// ============================================================================

UltraIMResult TelegramProvider::SendText(const std::string& conversationId, const std::string& text,
                                         const UltraIMSendOptions& options) {
    int64_t chatId = 0;
    const UltraIMResult r = Connected(chatId, conversationId);
    if (!r) return r;
    return SendContent(conversationId, Request::SendText(chatId, text, ToId(options.replyToMessageId)), options);
}

namespace {

UltraIMResult CheckLocalFile(const std::string& localPath) {
    std::error_code ec;
    if (localPath.empty() || !std::filesystem::is_regular_file(UltraCanvas::PathFromUtf8(localPath), ec))
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "There is no file " + localPath);
    return UltraIMResult::Ok();
}

std::string LowerExtensionOf(const std::string& path) {
    std::string ext = UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(path).extension());
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

// A photo as Telegram's own apps send one: its longer side at most this
// (their "high quality"); the server makes the smaller sizes.
constexpr int kPhotoSendSide = 2560;
// A JPEG or PNG no larger than that, and no heavier than this, goes as it
// is - a second compression would only cost it.
constexpr int64_t kPhotoKeepBytes = 5 * 1024 * 1024;

// A picture as a document: the file as it is, with a preview picture when
// the application makes one, so the other side sees it in the bubble.
TdObject PictureAsDocument(int64_t chatId, const std::string& localPath, const std::string& caption, int64_t replyTo) {
    Request::Thumbnail thumbnail;
    thumbnail.localPath = UltraIM_MakePreview(localPath, "image/jpeg", 320, thumbnail.width, thumbnail.height);
    return Request::SendDocument(chatId, localPath, caption, replyTo, thumbnail);
}

} // namespace

UltraIMResult TelegramProvider::SendImage(const std::string& conversationId, const std::string& localPath,
                                          const std::string& caption, const UltraIMSendOptions& options) {
    int64_t chatId = 0;
    UltraIMResult r = Connected(chatId, conversationId);
    if (!r) return r;
    if (!(r = CheckLocalFile(localPath))) return r;
    const int64_t replyTo = ToId(options.replyToMessageId);
    const std::string ext = LowerExtensionOf(localPath);
    // An animation is no photo (Telegram would keep its first picture, or
    // none): as a file, which its apps play. So is the original the person
    // asked to be sent as it is: Telegram compresses every photo again, and
    // a file is what its own apps send "without compression".
    if (ext == ".gif" || options.picture == UltraIMPictureHandling::Original)
        return SendContent(conversationId, PictureAsDocument(chatId, localPath, caption, replyTo), options);

    // Telegram takes as a photo at most 10 MB, a width and height of 10000
    // together, a shape of 20 to 1, and a JPEG or PNG - and refuses the rest
    // (PHOTO_INVALID_DIMENSIONS, "too big for a photo", PHOTO_EXT_INVALID,
    // IMAGE_PROCESS_FAILED): a camera's picture as it comes off the card is
    // often one of those. Its own apps therefore never hand the file over
    // as it is but a JPEG of moderate size, and so does this, through the
    // application's preview maker (which reads every format the build does).
    int width = 0, height = 0;
    // (What the application prepared itself goes as it is: a second JPEG
    // of a JPEG only costs it.)
    std::string photo;
    if (options.picture != UltraIMPictureHandling::Prepared)
        photo = UltraIM_MakePreview(localPath, "image/jpeg", kPhotoSendSide, width, height);
    if (!photo.empty() && width > 0 && height > 0) {
        // A strip Telegram takes as no photo: a file from the start.
        if (width > 20 * height || height > 20 * width)
            return SendContent(conversationId, PictureAsDocument(chatId, localPath, caption, replyTo), options);
        // Not scaled down (the maker never enlarges), light, and a kind
        // Telegram takes: the picture itself.
        std::error_code ec;
        const auto bytes = std::filesystem::file_size(UltraCanvas::PathFromUtf8(localPath), ec);
        if (!ec && std::max(width, height) < kPhotoSendSide && (ext == ".jpg" || ext == ".jpeg" || ext == ".png") &&
            static_cast<int64_t>(bytes) <= kPhotoKeepBytes)
            photo = localPath;
    } else {
        // Prepared by the application; or no maker, or a picture it cannot
        // read: as it is.
        photo = localPath;
        width = height = 0;
    }
    // Refused all the same, it goes as a file (SendContent, OnUpdate).
    UltraIMSendOptions sending = options;
    if (sending.clientMessageId.empty()) sending.clientMessageId = UltraIM_NewClientMessageId();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        photoFallbacks_[sending.clientMessageId] = {chatId, conversationId, localPath, caption, replyTo};
    }
    return SendContent(conversationId, Request::SendPhoto(chatId, photo, caption, replyTo, width, height), sending);
}

void TelegramProvider::SendPictureAsFile(const std::string& clientId, const PhotoFallback& fallback) {
    UltraIMSendOptions options;
    options.clientMessageId = clientId;
    const std::string caption = UltraIM_WordsToSend(providerId_, clientId, fallback.caption);
    SendContent(fallback.conversationId,
                PictureAsDocument(fallback.chatId, fallback.localPath, caption, fallback.replyTo), options);
}

UltraIMResult TelegramProvider::SendVideo(const std::string& conversationId, const std::string& localPath,
                                          const std::string& caption, const UltraIMSendOptions& options) {
    int64_t chatId = 0;
    UltraIMResult r = Connected(chatId, conversationId);
    if (!r) return r;
    if (!(r = CheckLocalFile(localPath))) return r;
    // The preview picture, when the application makes one: shown to the
    // other side before the video is fetched.
    Request::Thumbnail thumbnail;
    thumbnail.localPath = UltraIM_MakePreview(localPath, "video/mp4", 320, thumbnail.width, thumbnail.height);
    return SendContent(conversationId,
                       Request::SendVideo(chatId, localPath, caption, ToId(options.replyToMessageId), thumbnail), options);
}

UltraIMResult TelegramProvider::SendVoiceNote(const std::string& conversationId, const std::string& localPath,
                                              const UltraIMSendOptions& options) {
    int64_t chatId = 0;
    UltraIMResult r = Connected(chatId, conversationId);
    if (!r) return r;
    if (!(r = CheckLocalFile(localPath))) return r;
    std::string ext = UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(localPath).extension());
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (ext != ".ogg" && ext != ".opus" && ext != ".oga") return SendFile(conversationId, localPath, options);
    const int32_t seconds = static_cast<int32_t>(std::max(1.0, options.durationSeconds + 0.5));
    return SendContent(conversationId,
                       Request::SendVoiceNote(chatId, localPath, seconds, ToId(options.replyToMessageId)), options);
}

UltraIMResult TelegramProvider::SendFile(const std::string& conversationId, const std::string& localPath,
                                         const UltraIMSendOptions& options) {
    int64_t chatId = 0;
    UltraIMResult r = Connected(chatId, conversationId);
    if (!r) return r;
    if (!(r = CheckLocalFile(localPath))) return r;
    // A document that is a picture - an SVG drawing, which Telegram takes as
    // no photo - goes with its preview picture, when the application makes
    // one, so the other side sees the drawing in the bubble.
    Request::Thumbnail thumbnail;
    std::string ext = UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(localPath).extension());
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (ext == ".svg" || ext == ".svgz")
        thumbnail.localPath = UltraIM_MakePreview(localPath, "image/svg+xml", 320, thumbnail.width, thumbnail.height);
    return SendContent(conversationId,
                       Request::SendDocument(chatId, localPath, std::string(), ToId(options.replyToMessageId), thumbnail),
                       options);
}

UltraIMResult TelegramProvider::SendContent(const std::string& conversationId, const TdObject& request,
                                            const UltraIMSendOptions& options) {
    const std::string clientId = options.clientMessageId.empty() ? UltraIM_NewClientMessageId() : options.clientMessageId;
    Client()->Send(request, [this, conversationId, clientId](const TdObject& sent) {
        if (IsError(sent)) {
            // A photo TDLib itself will not take ("too big for a photo"):
            // as a file instead, once.
            PhotoFallback fallback;
            bool asFile = false;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = photoFallbacks_.find(clientId);
                if (it != photoFallbacks_.end()) {
                    fallback = it->second;
                    asFile = IsPhotoRefusal(SendErrorText(sent));
                    photoFallbacks_.erase(it);
                }
            }
            if (asFile) {
                debugOutput << "[Telegram] photo refused (" << SendErrorText(sent) << "): sent as a file instead"
                            << std::endl;
                SendPictureAsFile(clientId, fallback);
                return;
            }
            UltraIMEvent e;
            e.type = UltraIMEventType::MessageDelivered;
            e.providerId = providerId_;
            e.conversationId = conversationId;
            e.message.conversationId = conversationId;
            e.message.clientMessageId = clientId;
            e.message.messageId = clientId;
            e.deliveryStatus = UltraIMDeliveryStatus::Failed;
            e.errorText = SendErrorText(sent);
            Emit(e);
            return;
        }
        // The message as TDLib holds it while it goes out: its temporary
        // id leads updateMessageSendSucceeded back to our client id; its
        // file, when it has one, is followed as it uploads.
        std::lock_guard<std::mutex> lock(mutex_);
        tempToClient_[TdInt(sent["id"])] = clientId;
        if (const int32_t file = UploadedFileOf(sent["content"])) {
            Upload& upload = uploads_[file];
            upload.conversationId = conversationId;
            upload.clientId = clientId;
        }
    });
    return UltraIMResult::Ok();
}

UltraIMResult TelegramProvider::EditMessage(const std::string& conversationId, const std::string& messageId,
                                            const std::string& newText) {
    int64_t chatId = 0;
    const UltraIMResult r = Connected(chatId, conversationId);
    if (!r) return r;
    const int64_t id = ToId(messageId);
    if (!id) return UltraIMResult::Error(UltraIMResultCode::NotFound, "No such message");
    UltraIMMessage before;
    before.messageId = messageId;
    before.conversationId = conversationId;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto chat = chats_.find(chatId);
        if (chat != chats_.end()) {
            for (const auto& m : chat->second.recent) {
                if (m.messageId == messageId) before = m;
            }
        }
    }
    const bool isKnown = before.isOwn;
    // The edit arrives back as updateMessageContent: a MessageUpdate.
    const auto edit = [this, chatId, id, newText](const UltraIMMessage& message) {
        Client()->Send(message.type == UltraIMMessageType::Text ? Request::EditText(chatId, id, newText)
                                                                : Request::EditCaption(chatId, id, newText),
                       [this, message](const TdObject& answer) {
            if (!IsError(answer)) return;
            UltraIMEvent e;
            e.type = UltraIMEventType::MessageEditFailed;
            e.providerId = providerId_;
            e.conversationId = message.conversationId;
            e.message = message;
            e.errorText = SendErrorText(answer);
            Emit(e);
        });
    };
    if (isKnown) {
        edit(before);
        return UltraIMResult::Ok();
    }
    // One further back than those kept here: what it is decides the request.
    Client()->Send(Request::ReadMessage(chatId, id), [this, before, edit](const TdObject& message) {
        UltraIMMessage read;
        bool isRead = false;
        if (!IsError(message)) {
            std::lock_guard<std::mutex> lock(mutex_);
            isRead = MessageFrom(message, read);
        }
        edit(isRead ? read : before);
    });
    return UltraIMResult::Ok();
}

void TelegramProvider::SetReaction(const std::string& conversationId, const std::string& messageId,
                                   const std::string& emoji, bool chosen, UltraIMResultCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult r = Connected(chatId, conversationId);
    if (!r) return onResult(r);
    const int64_t id = ToId(messageId);
    if (!id || emoji.empty())
        return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "No message or no reaction"));
    if (emoji == kPaidReaction)
        return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                             "The star is paid with Telegram Stars - give it in Telegram's own app"));
    // TDLib says how the message stands at once (updateMessageInteractionInfo:
    // a MessageUpdate), and again if Telegram refuses after all.
    Client()->Send(chosen ? Request::AddReaction(chatId, id, emoji) : Request::RemoveReaction(chatId, id, emoji),
                   [this, chatId, id, messageId, onResult](const TdObject& answer) {
        const UltraIMResult result = ResultOf(answer);
        onResult(result);
        if (!result) return;
        // A message further back than those kept here: the update found
        // nothing to change, so it is read as it is now.
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto chat = chats_.find(chatId);
            if (chat == chats_.end()) return;
            for (const auto& m : chat->second.recent) {
                if (m.messageId == messageId) return;
            }
        }
        Client()->Send(Request::ReadMessage(chatId, id), [this](const TdObject& message) {
            if (IsError(message)) return;
            UltraIMEvent e;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (!MessageFrom(message, e.message)) return;
            }
            e.type = UltraIMEventType::MessageUpdate;
            e.providerId = providerId_;
            e.conversationId = e.message.conversationId;
            Emit(e);
        });
    });
}

void TelegramProvider::FetchReactionChoices(const std::string& conversationId, const std::string& messageId,
                                            UltraIMReactionsCallback onResult) {
    int64_t chatId = 0;
    const UltraIMResult r = Connected(chatId, conversationId);
    if (!r) return onResult(r, {});
    Client()->Send(Request::GetAvailableReactions(chatId, ToId(messageId), kReactionsPerRow),
                   [onResult](const TdObject& answer) {
        const UltraIMResult result = ResultOf(answer);
        if (!result) return onResult(result, {});
        // Others may, we may not: TDLib says why.
        const std::string why = TdType(answer["unavailability_reason"]);
        if (!why.empty()) {
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 why == "reactionUnavailabilityReasonGuest"
                                                     ? "Join the group to react to its messages"
                                                     : "You may not react in this chat"),
                            {});
        }
        // Emoji only: a custom one and the paid star are not given from here,
        // and one that takes Telegram Premium would be refused.
        std::vector<std::string> emoji;
        for (const char* list : {"top_reactions", "recent_reactions", "popular_reactions"}) {
            for (const TdObject& one : answer[list].GetElements()) {
                if (TdType(one["type"]) != "reactionTypeEmoji" || one["needs_premium"].GetBoolean(false)) continue;
                const std::string e = one["type"]["emoji"].GetString();
                if (!e.empty() && std::find(emoji.begin(), emoji.end(), e) == emoji.end()) emoji.push_back(e);
            }
        }
        onResult(UltraIMResult::Ok(), emoji);
    });
}

UltraIMDeleteChoices TelegramProvider::GetDeleteChoices(const std::string& conversationId,
                                                        const std::string& messageId) const {
    UltraIMDeleteChoices choices;
    std::lock_guard<std::mutex> lock(mutex_);
    auto chat = chats_.find(ToId(conversationId));
    if (chat == chats_.end()) return choices;
    for (const auto& m : chat->second.recent) {
        if (m.messageId != messageId || m.type == UltraIMMessageType::SystemEvent) continue;
        choices.forMe = true;
        choices.forEveryone = m.isOwn;      // (Telegram has the last word: it may still refuse)
    }
    return choices;
}

UltraIMResult TelegramProvider::DeleteMessage(const std::string& conversationId, const std::string& messageId,
                                              UltraIMDeleteScope scope) {
    int64_t chatId = 0;
    const UltraIMResult r = Connected(chatId, conversationId);
    if (!r) return r;
    Client()->Send(Request::DeleteMessages(chatId, {ToId(messageId)}, scope == UltraIMDeleteScope::ForEveryone));
    return UltraIMResult::Ok();
}

UltraIMResult TelegramProvider::MarkRead(const std::string& conversationId, const std::string& upToMessageId) {
    int64_t chatId = 0;
    const UltraIMResult r = Connected(chatId, conversationId);
    if (!r) return r;
    int64_t upTo = ToId(upToMessageId);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const Chat& chat = chats_[chatId];
        if (!upTo && chat.hasLast) upTo = ToId(chat.last.messageId);
    }
    if (!upTo) return UltraIMResult::Ok();
    Client()->Send(Request::ViewMessages(chatId, {upTo}));
    return UltraIMResult::Ok();
}

UltraIMResult TelegramProvider::SetTyping(const std::string& conversationId, bool isTyping) {
    int64_t chatId = 0;
    if (!Connected(chatId, conversationId)) return UltraIMResult::Ok();
    Client()->Send(Request::SendTyping(chatId, isTyping));
    return UltraIMResult::Ok();
}

} // namespace UltraIMTelegram
