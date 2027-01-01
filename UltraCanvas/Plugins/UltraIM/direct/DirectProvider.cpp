// Plugins/UltraIM/direct/DirectProvider.cpp
// ChatCube Direct - the ULTRA OS native messenger as an UltraIM provider
// Version: 0.28.0 - "history-wait": the history given later than at linking is the owner's to allow
// Version: 0.27.3 - somebody who let the owner in while the contacts were being read stays online: the older list no
//                   longer undoes the news (PresenceNews, TakePresence)
// Version: 0.27.2 - a file is put together once (assembleMutex_): opened as its last part came, it was written by
//                   both threads, and read while the second had just emptied it (TryAssemble); a part whose message
//                   came in the same moment by another way looks for it too (HandleChunkBody)
// Version: 0.27.1 - a file asked for in the moment it became whole is told of too: it was here, and whoever had asked
//                   waited for good (DownloadAttachment)
// Version: 0.27.0 - an ID whose e-mail address is not confirmed does not chat (relay 1.20): what is for others stays in
//                   the outbox until it is (Pump, PostToRelay), and the relay says at once when it was
//                   ("profile.update"); the ID's e-mail address and phone number are the relay's: a device sends
//                   what was changed on it, not all it knows (TakeRelayProfile)
// Version: 0.26.0 - CancelRecovery: the computer that asked for a recovery gives it up and forgets it
// Version: 0.25.0 - UltraShield (relay 1.19): a relay that asks a puzzle before it makes an ID gets it solved
//                   (RegisterWithPuzzle, DirectPuzzle.h), on the worker thread and once
// Version: 0.24.0 - what an SMS costs (relay 1.19): ShowPlanPass hands the relay the pass for a paid plan; an ID
//                   back by the link texted to its number (StartRecovery with the number), kept in the start file
//                   while it waits (GetPendingRecovery), stopped from any of its devices (StopRecovery)
// Version: 0.20.1 - Shutdown ends a connection begun after an earlier Shutdown too: it did nothing the second
//                   time, and the provider was destroyed under the answers still coming in
// Version: 0.20.0 - the terms the owner accepted, reports to the operator of the relay, deleting the ID (relay 1.18;
//                   DirectAccount.cpp): FetchAccountProfile, SignInNow
// Version: 0.19.3 - AddContact: they may be adding the owner in the same moment; SignOut closes calls and links
//                   once more when nobody can signal any longer
// Version: 0.19.2 - the worker leaves the identity alone while a sign-in is writing it (identitySettled_); the
//                   owner's name is a SharedText
// Version: 0.19.1 - an edit of a message that has not left yet waits for it: a copy of the edit goes to a device
//                   once the message's own has (Pump), and a large file still being stored takes the new words
//                   along (LeavesLater)
// Version: 0.19.0 - StartRecovery, FinishRecovery on a device that holds the ID and is not on its list: it becomes
//                   the main device and keeps what it has, also with recovery off (AskForRecovery: the ID's key
//                   signs what it asks for)
// Version: 0.18.3 - an e-mail address's link and a phone number's code the relay could not send (relay 1.16): in
//                   the profile, and told by a ProfileChange event when the profile was sent (SendProfileToRelay)
// Version: 0.18.2 - each copy knows by which list of devices it was written, and what takes it says how far the
//                  list is (NoteLeftBy): the relay's answer to a post, "devices" in a link's "ack"
// Version: 0.18.1 - a copy for a device that is logged out as far as is known is held back, not left out (HoldBack:
//                  QueueBody, QueueForOwnDevices, Pump); OwnCopyOf
// Version: 0.18.0 - SendMedia looks at a file's size before it reads it, and gives one over 64 MiB to a storage
//                  (DirectLargeFiles.cpp); FileArrived, ArrivedPath, TakeMediaWaiters: what TryAssemble shares with it
// Version: 0.17.3 - MayLinkTo (tests)
// Version: 0.17.2 - a signal from a device of the owner's that is not on the list here yet: the own list is read
//                   first (ReadOwnDevicesThen), not dropped
// Version: 0.17.1 - TryOwnLinksAfresh
// Version: 0.17.0 - a file of an earlier message is fetched from another of the owner's devices when it is asked
//                   for (DirectOwnFiles.cpp): DownloadAttachment, "file-request" / "file-part"; a device that
//                   was away for long catches up (NoteOnline at sign-in, sign-out and now and then)
// Version: 0.16.0 - the history from another of the owner's devices (DirectOwnHistory.cpp): its bodies, TendHistory;
//                   ReadHistoryPreview, KeepHistoryPreview
// Version: 0.15.0 - LinkWithOwnDevice: two devices of the owner link through the relay too (relay 1.15)
// Version: 0.10.1 - signing in again after the relay was not reached leaves the local network as it is and goes on
//                   with the same relay client; what one that is replaced had under way is sent again
// Version: 0.10.0 - a call rings on every device of the person called: a signal to a person names no device
//                   ("*", for calls alone), a call is taken from any device of theirs, and a linked device
//                   calls (SendSignal, TakeSignal, CanCall)
// Version: 0.9.0 - the local network is between devices (DirectLan 0.2.0): peers by address, a linked device
//                  takes part, the owner's own devices link to each other at home (StartLan, OnLanPeerUp,
//                  OnLanFrame, AcceptsLanDevice; Pump and TakeSignal know the owner's own devices)
// Version: 0.8.0 - a direct link is between two devices (LinkManager by address): a copy goes over the link
//                  to the device it is for; signalling is signed by the device that sends it and names
//                  both (SendSignal, TakeSignal); a linked device links directly, too
// Version: 0.7.1 - a chat read here, and a message deleted for oneself, are told to the owner's other devices
//                  (MarkRead, DeleteMessage); what they did comes back as "state" (HandleOwnBody)
// Version: 0.7.0 - a device that is out: asked for when the connection ends (CheckSession), not sealed for when
//                  its owner had it logged out (IsSkipped); the record knows whose chats it holds (OpenContent);
//                  the spare key read from the vault
// Version: 0.6.0 - a linked device: opened from the vault's "linked", signed in without registering, and with
//                  no local network, links or calls; what the owner writes goes to their other devices (own
//                  copies: QueueOwnCopies, HandleOwnBody); a confirmation that comes before its message
// Version: 0.5.0 - the device signs in, not the ID; copies are kept and sealed by device (an outbox row's
//                  recipient is an address); an envelope is for this device, from a device on its sender's
//                  list; what was sealed before devices is asked for again
// Version: 0.4.0 - this device's own key, made at the first sign-in and kept in the vault (EnsureDeviceKey); the
//                  owner's device list read and tended at sign-in (DirectOwnDevices.cpp)
// Version: 0.3.1 - sharing the screen in a call: CanShareScreen, SetCallScreenShare, SendCallScreenFrame
// Version: 0.3.0 - messages sealed in sessions with forward secrecy (DirectSessions.h, DirectKeys.cpp); what the
//                  relay took kept until its arrival is confirmed; PartBody
// Version: 0.2.0 - whoever is no contact asks first: a few words, and nothing goes back until the owner accepts
//                  (requests, blocking: DirectPeople.cpp); a group's members are those its signed list names
//                  (DirectGroups.cpp); a file's parts count only from who sent it; an old edit changes nothing;
//                  the database encrypted with a key from the vault, opened at the sign-in
// Version: 0.1.14 - last online: the relay's last_seen on contacts and presence, SetLastSeenShared; a presence
//                   that changed while the relay's socket was closed is told when the contacts are read again
// Version: 0.1.13 - HasStoredSession no longer opens the vault each time (DeviceKeyVault::Holds)
// Version: 0.1.12 - MediaPath with the data, MoveMediaOutOfCache: the files that arrived are no cache
// Version: 0.1.11 - RefreshContacts: the contacts (and the groups) read again whenever the relay's socket
//                  opens, so an add pushed while it was closed is not missed; PicturePath,
//                  MovePicturesOutOfCache: the profile pictures kept with the data; PlausiblePhone as the
//                  relay's rule (at most 25 characters)
// Version: 0.1.10 - the profile picture checked for: a copy counts as sent once it has left (NotePictureLeft),
//                  "pv" on what is written and "picture-request" for a newer or lost one (CheckContactPicture,
//                  HandlePictureRequest); a conversation handed back by AddContact has its picture; a request
//                  the relay refuses is split (Attempt::relaySplit), one bad copy no longer drops the rest
// Version: 0.1.9 - SignOut sets Disconnected before it answers the pending contact adds, outside the lock
// Version: 0.1.8 - the profile picture: SetOwnPicture, SharePicture, HandlePictureBody; the contacts' pictures
//                  filled in on every conversation and message the host is given
// Version: 0.1.7 - TransferProgress while a picture, video or file goes out or comes in
// Version: 0.1.6 - a contact added by someone else (the relay's contact.added, the local network's
//                  "contact" frame): their chat appears before their first message
// Version: 0.1.5 - the e-mail and phone confirmed by the relay's codes; account recovery
// Version: 0.1.4 - the account's profile (name, e-mail, phone); a password and/or an authenticator code to sign in
// Version: 0.1.3 - a file that is a picture (an SVG drawing) goes with a preview picture, as a photo does
// Version: 0.1.2 - pictures, videos and files sent and received in parts; DownloadAttachment
// Version: 0.1.1 - FetchSharedCredentials: the Telegram application's keys from the relay
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectPuzzle.h"
#include "DirectHistory.h"
#include "DirectShared.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCrypt/OtpAuthUri.h"
#include "UltraCrypt/UltraOtp.h"
#include "UltraDatabase/UltraDatabaseEncryption.h"
#include "UltraIM/UltraIMCore.h"
#include "UltraNet/UltraNetUrl.h"
#include "UltraRTC/UltraRTCCore.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <system_error>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr size_t kMostEarlyReceipts = 512;      // confirmations that came before their message (ApplyEarlyReceipt)

// ---- the account's sign-in -------------------------------------------------------
constexpr size_t kMinPasswordLength = 8;
constexpr int    kFreeCodeAttempts = 5;         // wrong codes before the first pause
constexpr int64_t kCodePauseSeconds = 30;       // doubled with each further wrong one
constexpr int64_t kMaxCodePauseSeconds = 15 * 60;

// How long parts of a file wait for its message (OpenContent clears them).
constexpr int64_t kOrphanPartsKeptMs = 7 * 24 * 3600 * 1000LL;

int64_t NowSeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

long long SettingNumber(const std::string& text) {
    return text.empty() ? 0 : std::strtoll(text.c_str(), nullptr, 10);
}

// The same rules as the relay's (chatcube_relay/app.py): plausible, not
// proven - an address is proven by the mail that reaches it.
bool PlausibleEmail(const std::string& email) {
    const size_t at = email.find('@');
    if (at == std::string::npos || at == 0 || email.find('@', at + 1) != std::string::npos) return false;
    const size_t dot = email.find('.', at + 2);
    if (dot == std::string::npos || dot + 1 >= email.size()) return false;
    for (const char c : email)
        if (std::isspace(static_cast<unsigned char>(c))) return false;
    return email.size() <= 254;
}

// International form: "+" and 7 to 15 digits, spaces, dashes and brackets
// as people write them - 24 characters after the "+" at most, which is the
// relay's rule (chatcube_relay/app.py, PHONE_PATTERN): a longer one passed
// here and was refused there, after the rest of the profile was stored.
constexpr size_t kMaxPhoneCharacters = 25;

bool PlausiblePhone(const std::string& phone) {
    if (phone.empty() || phone[0] != '+' || phone.size() > kMaxPhoneCharacters) return false;
    int digits = 0;
    for (size_t i = 1; i < phone.size(); ++i) {
        const char c = phone[i];
        if (std::isdigit(static_cast<unsigned char>(c))) ++digits;
        else if (c != ' ' && c != '-' && c != '(' && c != ')') return false;
    }
    return digits >= 7 && digits <= 15;
}

void Wipe(std::string& text) {
    if (!text.empty()) UltraCrypt_SecureZero(text.data(), text.size());
    text.clear();
}

std::string SecretToText(const UltraCryptSecureBuffer& secret) {
    const std::vector<uint8_t> bytes(secret.Data(), secret.Data() + secret.GetSize());
    std::string text = Base64(bytes);
    std::vector<uint8_t> copy = bytes;
    if (!copy.empty()) UltraCrypt_SecureZero(copy.data(), copy.size());
    return text;
}

UltraCryptSecureBuffer SecretFromText(const std::string& text) {
    std::vector<uint8_t> bytes = FromBase64(text);
    UltraCryptSecureBuffer secret(bytes.data(), bytes.size());
    if (!bytes.empty()) UltraCrypt_SecureZero(bytes.data(), bytes.size());
    return secret;
}

} // namespace

// ============================================================================
// LIFECYCLE
// ============================================================================

DirectProvider::DirectProvider(std::string providerId) : providerId_(std::move(providerId)) {}

DirectProvider::~DirectProvider() {
    Shutdown();
}

UltraIMCapabilityFlags DirectProvider::GetCapabilities() const {
    using F = UltraIMCapabilityFlags;
    return F::TextMessages | F::GroupChats | F::ReadReceipts | F::TypingIndicator | F::E2EEncryption |
           F::OfflineMessages | F::PeerToPeer | F::ReplyToMessage | F::AnonymousLogin | F::AddContact |
           F::CreateGroup | F::VoiceCalls | F::VideoCalls | F::ImageMessages | F::FileTransfer |
           F::AccountProfile | F::SignInProtection | F::AccountRecovery | F::SearchMessages | F::DeleteMessage |
           F::ManageGroups | F::LeaveConversation | F::EditMessage | F::VoiceNotes;
}

UltraIMResult DirectProvider::Initialize(const UltraIMConfig& config, UltraIMEventSink sink) {
    config_ = config;
    sink_ = std::move(sink);
    if (config.dataDirectory.empty())
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "ChatCube Direct needs a data directory (UltraIMConfig::dataDirectory)");

    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path dir = UltraCanvas::PathFromUtf8(config.dataDirectory) / UltraCanvas::PathFromUtf8(providerId_);
    fs::create_directories(dir, ec);
    MakePrivate(UltraCanvas::PathToUtf8(dir));
    // What is needed before the vault is open. Until 0.2.0 it was among the
    // database's settings, which nobody reads now without the vault's key.
    const std::string startPath = UltraCanvas::PathToUtf8(dir / "direct.json");
    databasePath_ = UltraCanvas::PathToUtf8(dir / "direct.sqlite3");
    start_.Open(startPath);
    if (!start_.Exists()) {
        const std::map<std::string, std::string> before = Store::SettingsOfPlainFile(databasePath_);
        for (const char* key : {"relay_url", "local_network", "signin_code", "display_name", "totp_last_step",
                                "code_failures", "code_paused_until"}) {
            const auto it = before.find(key);
            if (it != before.end() && !it->second.empty()) start_.Set(key, it->second);
        }
    }
    initialized_ = true;
    vault_ = UltraVault::DeviceKeyVault(UltraCanvas::PathToUtf8(dir),
                                        {"direct.vault", "com.cloverleaf.chatcube." + providerId_ + "."});

    auto sendSignal = [this](const std::string& to, const std::string& kind, const std::string& session,
                             const std::string& data) { return SendSignal(to, kind, session, data); };
    links_.sendSignal = sendSignal;
    calls_.sendSignal = sendSignal;
    calls_.emit = [this](const UltraIMEvent& event) { Emit(event); };
    calls_.SetProviderId(providerId_);
    lan_.onPeerUp = [this](const std::string& address, const std::vector<uint8_t>& idKey,
                           const std::vector<uint8_t>&, const std::string& name) { OnLanPeerUp(address, idKey, name); };
    lan_.onPeerDown = [this](const std::string& address) {
        const std::string user = UserOfAddress(address);
        if (user != identity_.userId) EmitPresence(user);
    };
    lan_.onFrame = [this](const std::string& address, const JSONValue& frame) { OnLanFrame(address, frame); };
    lan_.acceptPeer = [this](const std::string& user, const std::vector<uint8_t>&, const std::vector<uint8_t>& deviceKey) {
        return AcceptsLanDevice(user, deviceKey);
    };
    lan_.onNearbyChanged = [this]() {
        UltraIMEvent event;
        event.type = UltraIMEventType::NearbyChange;
        event.providerId = providerId_;
        Emit(event);
    };
    links_.onOpen = [this](const std::string& address) {
        // Reachable directly: a picture the relay would not take for them
        // (someone on the local network only) can go now.
        const std::string peer = UserOfAddress(address);
        bool refused = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            const std::string theirs = peer + "|";
            for (auto it = pictureRefused_.begin(); it != pictureRefused_.end();) {
                if (it->compare(0, theirs.size(), theirs) == 0) {
                    it = pictureRefused_.erase(it);
                    refused = true;
                } else {
                    ++it;
                }
            }
        }
        if (refused) SharePictureWith(peer);
        Wake();
    };
    links_.onMessage = [this](const std::string& peer, const std::string& text) { OnLinkMessage(peer, text); };
    links_.onClosed = [this](const std::string& address) {
        std::lock_guard<std::mutex> lock(mutex_);
        // It did not open, or it ended: not tried again at once (MayTryLink).
        linkFailedMs_[address] = NowMs();
        // (A copy is kept by "<message>|<user>/<device>".)
        const std::string theirs = "|" + address;
        for (auto& entry : attempts_) {
            if (entry.first.size() >= theirs.size() &&
                entry.first.compare(entry.first.size() - theirs.size(), theirs.size(), theirs) == 0)
                entry.second.linkSentMs = 0;
        }
    };

    stopping_ = false;
    worker_ = std::thread([this]() { WorkerLoop(); });
    return UltraIMResult::Ok();
}

// A signal for every device of a person names none of them: "*".
static const char* const kEveryDevice = "*";

bool DirectProvider::SendSignal(const std::string& to, const std::string& kind, const std::string& session,
                                const std::string& data) {
    // Signalling is a device's: signed with its own key, which every device
    // holds, and saying whom it is for - one device of theirs (a link, and
    // what follows in a call once it is with one), or every device of the
    // person ("*": a call rings on all of them). The relay hands it to all
    // of that person's devices; those it is for take it (TakeSignal).
    const std::string user = UserOfAddress(to);
    const std::string named = DeviceOfAddress(to);
    const std::string device = named.empty() ? std::string(kEveryDevice) : named;
    const std::string mine = GetDeviceId();
    if (!identity_.IsKnown() || !device_.IsValid() || mine.empty() || user.empty()) return false;
    const std::string signature = Sign(device_, SignalMessage(identity_.userId, mine, user, device, session, kind, data));
    // The local network for whichever of those devices is on it: no server
    // in between.
    JSONValue lanFrame = JSONValue::MakeObject();
    lanFrame.Set("t", JSONValue("signal"));
    lanFrame.Set("kind", JSONValue(kind));
    lanFrame.Set("session", JSONValue(session));
    lanFrame.Set("d", JSONValue(data));
    lanFrame.Set("s", JSONValue(signature));
    lanFrame.Set("fd", JSONValue(mine));
    lanFrame.Set("td", JSONValue(device));
    bool sent = false;
    if (named.empty()) {
        // Every device: those nearby this way, and all of them through the
        // relay as well - one that hears it twice knows the call already.
        for (const std::string& address : lan_.ConnectedOf(user)) sent = lan_.Send(address, lanFrame) || sent;
    } else if (lan_.IsConnected(to) && lan_.Send(to, lanFrame)) {
        return true;
    }
    // (To another device of the owner's: a relay from 1.15 passes it on to
    // the ID's other devices; an older one says it went nowhere, and the
    // local network is the only way.)
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return sent;
    JSONValue payload = JSONValue::MakeObject();
    payload.Set("d", JSONValue(data));
    payload.Set("s", JSONValue(signature));
    payload.Set("fd", JSONValue(mine));
    payload.Set("td", JSONValue(device));
    JSONValue frame = JSONValue::MakeObject();
    frame.Set("type", JSONValue("signal"));
    frame.Set("to", JSONValue(user));
    frame.Set("kind", JSONValue(kind));
    frame.Set("session", JSONValue(session));
    frame.Set("payload", payload);
    return relay->SendFrame(frame) || sent;
}

void DirectProvider::Shutdown() {
    // Every step again when it was shut down before: a sign-in after that has
    // a connection without there being a worker, and its answers must not
    // find a provider that is being destroyed (the destructor comes here).
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
        wake_.notify_all();
    }
    if (worker_.joinable()) worker_.join();
    if (recoveryRelay_) {
        recoveryRelay_->Stop();
        recoveryRelay_.reset();
    }
    if (linkRelay_) {
        linkRelay_->Stop();
        linkRelay_.reset();
    }
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        linking_ = Linking();
    }
    SignOut();
    store_.Close();
    initialized_ = false;
    sink_ = nullptr;
}

// ============================================================================
// SESSION
// ============================================================================

// The vault is opened for each access and closed after (DeviceKeyVault::Use):
// the process has one open store, and other modules' vaults take turns with it.
// Behind a password it is opened with the password it was opened with at
// sign-in (UseWithPassphrase), which the provider keeps while it runs - as it
// keeps the identity's key itself.
bool DirectProvider::WithVault(const std::function<void(UltraVault::DeviceKeyVault& vault)>& use) {
    std::string password;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        password = vaultPassword_;
    }
    const bool ok = vault_.UseWithPassphrase(password, use) == UltraVault::UnlockStatus::Ok;
    Wipe(password);
    return ok;
}

DirectProvider::VaultOpen DirectProvider::OpenVault(const std::string& password, std::string& error) {
    std::string secret, totp, profile, storeKey, deviceSecret, linked, spare;
    auto read = [&](UltraVault::DeviceKeyVault& v) {
        v.Retrieve("spare", spare);
        v.Retrieve("identity", secret);
        v.Retrieve("linked", linked);
        v.Retrieve("device", deviceSecret);
        v.Retrieve("totp", totp);
        v.Retrieve("profile", profile);
        v.Retrieve("store-key", storeKey);
    };
    bool behindPassword = vault_.NeedsPassphrase();
    if (behindPassword && password.empty()) return VaultOpen::NeedsPassword;
    UltraVault::UnlockStatus status = vault_.UseWithPassphrase(behindPassword ? password : std::string(), read);
    if (!behindPassword && status == UltraVault::UnlockStatus::WrongPassphrase) {
        // A device key left by a change to a password that did not finish:
        // it no longer opens the file, the password does.
        if (password.empty()) return VaultOpen::NeedsPassword;
        status = vault_.UseWithPassphrase(password, read);
        if (status == UltraVault::UnlockStatus::Ok) {
            vault_.ForgetDeviceKey();
            behindPassword = true;
        }
    }
    if (status == UltraVault::UnlockStatus::WrongPassphrase) return VaultOpen::WrongPassword;
    if (status != UltraVault::UnlockStatus::Ok) {
        error = "The key vault cannot be opened: " + UltraVault::DeviceKeyVault::DescribeUnlockStatus(status);
        return VaultOpen::Failed;
    }
    if (secret.empty() && linked.empty()) {
        error.clear();
        return VaultOpen::Empty;
    }
    if (secret.empty()) {
        // A linked device (DirectLinkDevices.cpp): whose it is - the ID's
        // public key. The ID's secret key was never here.
        UltraCanvas::JSONParseResult parsed;
        const JSONValue whose = UltraCanvas::JSON::Parse(linked, &parsed);
        Identity id;
        id.signPublic = FromBase64(whose["key"].GetString());
        id.userId = whose["user"].GetString();
        if (!parsed.success || id.signPublic.size() != 32 || id.userId != UserIdFor(id.signPublic)) {
            error = "What this device kept of the ChatCube ID it is linked to cannot be read";
            return VaultOpen::Failed;
        }
        identity_ = std::move(id);
    } else {
        UltraCryptSecureBuffer buffer = SecretFromText(secret);
        Wipe(secret);
        if (!IdentityFromSecret(buffer, identity_, error)) return VaultOpen::Failed;
    }
    // This device's own key; none yet in a vault from before there was one
    // (EnsureDeviceKey makes it).
    device_ = Identity();
    if (!deviceSecret.empty()) {
        std::string ignored;
        UltraCryptSecureBuffer deviceBuffer = SecretFromText(deviceSecret);
        Wipe(deviceSecret);
        if (!IdentityFromSecret(deviceBuffer, device_, ignored)) device_ = Identity();
    }
    std::lock_guard<std::mutex> lock(accountMutex_);
    spareCopy_ = spare;
    vaultPassword_ = behindPassword ? password : std::string();
    totpSecret_ = totp.empty() ? UltraCryptSecureBuffer() : SecretFromText(totp);
    Wipe(totp);
    codeAccepted_ = totpSecret_.IsEmpty();
    storeKey_ = storeKey.empty() ? nullptr
                                 : std::make_shared<const UltraCryptSecureBuffer>(SecretFromText(storeKey));
    Wipe(storeKey);
    if (!profile.empty()) {
        UltraCanvas::JSONParseResult parsed;
        const JSONValue json = UltraCanvas::JSON::Parse(profile, &parsed);
        if (parsed.success) {
            email_ = json["email"].GetString();
            phone_ = json["phone"].GetString();
            profileUnsent_ = static_cast<unsigned>(json["unsent"].GetInteger(0));
            profileRelay_ = json["relay"].GetString();
        }
    }
    return VaultOpen::Opened;
}

bool DirectProvider::SaveIdentity() {
    const std::string secret = SecretToText(identity_.signSecret);
    bool stored = false;
    WithVault([&](UltraVault::DeviceKeyVault& v) { stored = v.Store("identity", secret); });
    std::string wipe = secret;
    Wipe(wipe);
    return stored;
}

// Made once and kept: a key that was not kept would be another device at the
// next start. The vault gives it back before it is used.
bool DirectProvider::EnsureDeviceKey(std::string& error) {
    if (device_.IsValid()) return true;
    Identity made;
    if (!CreateIdentity(made, error)) return false;
    std::string text = SecretToText(made.signSecret), kept;
    WithVault([&](UltraVault::DeviceKeyVault& v) { v.Store("device", text); });
    WithVault([&](UltraVault::DeviceKeyVault& v) { v.Retrieve("device", kept); });
    const bool same = kept == text;
    Wipe(text);
    Wipe(kept);
    if (!same) {
        error = "This device's key could not be stored in the key vault";
        return false;
    }
    device_ = std::move(made);
    return true;
}

// The database's key: 32 random bytes in the vault, made once - the first
// time, or when the vault is a new one. The file is encrypted only after the
// vault has given the key back: a key that was not kept would lose the chats.
bool DirectProvider::OpenContent(std::string& error) {
    if (store_.IsOpen()) return true;
    if (!UltraDb_SqliteEncryptionAvailable()) {
        error = "The chats cannot be kept encrypted on this computer";
        return false;
    }
    StoreKey key;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        key = storeKey_;
    }
    if (!key || key->GetSize() != 32) {
        std::vector<uint8_t> bytes;
        if (!UltraCrypt_RandomBytes(bytes, 32)) {
            error = "No key for the chats could be made";
            return false;
        }
        std::string text = Base64(bytes), kept;
        WithVault([&](UltraVault::DeviceKeyVault& v) { v.Store("store-key", text); });
        WithVault([&](UltraVault::DeviceKeyVault& v) { v.Retrieve("store-key", kept); });
        const bool same = kept == text;
        if (same) key = std::make_shared<const UltraCryptSecureBuffer>(bytes.data(), bytes.size());
        UltraCrypt_SecureZero(bytes.data(), bytes.size());
        Wipe(text);
        Wipe(kept);
        if (!same) {
            error = "The key of the chats could not be stored in the key vault";
            return false;
        }
        std::lock_guard<std::mutex> lock(accountMutex_);
        storeKey_ = key;
    }
    if (!store_.Open(databasePath_, providerId_, error, key)) {
        error = "Cannot open the message store: " + error;
        return false;
    }
    waitsForEmail_ = store_.GetSetting("waits_for_email") == "1";       // until the relay says it again
    // Whose chats these are. A device that left its ID keeps them, should
    // the ID come back to it (DirectDevicesOut.cpp) - another ID that comes
    // instead begins with none: they are not its to read.
    const std::string owner = store_.GetSetting("owner");
    if (!owner.empty() && owner != identity_.userId) {
        EraseContent();
        return OpenContent(error);
    }
    if (owner.empty()) store_.SetSetting("owner", identity_.userId);
    // Sessions are between devices now (DirectSessions.h): those this record
    // has from before were between two IDs, and open nothing any more.
    if (store_.GetSetting("sessions") != "devices") {
        store_.DropSessions();
        store_.SetSetting("sessions", "devices");
    }
    // Parts of files whose message never came.
    store_.RemoveOrphanParts(NowMs() - kOrphanPartsKeptMs);
    // Copies held back when ChatCube was closed: asked about now.
    {
        const std::vector<std::string> users = store_.WithheldUsers();
        std::lock_guard<std::mutex> lock(devicesMutex_);
        withheldAsks_.clear();
        for (const std::string& user : users) withheldAsks_[user].wanted = true;
    }
    // The pictures first: they leave the media folder for one of their own.
    MovePicturesOutOfCache();
    MoveMediaOutOfCache();
    return true;
}

bool DirectProvider::SaveProfile() {
    JSONValue json = JSONValue::MakeObject();
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        json.Set("email", JSONValue(email_));
        json.Set("phone", JSONValue(phone_));
        json.Set("unsent", JSONValue(static_cast<int64_t>(profileUnsent_)));
        json.Set("relay", JSONValue(profileRelay_));
    }
    const std::string text = UltraCanvas::JSON::Serialize(json);
    bool stored = false;
    WithVault([&](UltraVault::DeviceKeyVault& v) { stored = v.Store("profile", text); });
    return stored;
}

bool DirectProvider::HasStoredSession() const {
    // An identity is a session: with a relay remembered, or for the local
    // network alone.
    if (!initialized_) return false;
    if (start_.Get("relay_url").empty() && start_.Get("local_network") != "1") return false;
    // Behind a password: the identity is there, SignIn asks for the password.
    if (vault_.NeedsPassphrase()) return true;
    return const_cast<DirectProvider*>(this)->vault_.Holds("identity") ||
           const_cast<DirectProvider*>(this)->vault_.Holds("linked");
}

std::string DirectProvider::GetAuthHint() const {
    std::lock_guard<std::mutex> lock(accountMutex_);
    return authHint_;
}

std::string DirectProvider::GetLocalUserId() const {
    return identity_.userId;
}

void DirectProvider::SetState(UltraIMConnectionState state, const std::string& error, bool always) {
    if (state_.exchange(state) == state && error.empty() && !always) return;
    UltraIMEvent event;
    event.type = UltraIMEventType::ConnectionStateChange;
    event.providerId = providerId_;
    event.connectionState = state;
    event.errorText = error;
    Emit(event);
}

void DirectProvider::Emit(const UltraIMEvent& event) {
    if (!sink_) return;
    // The contacts' pictures on what the host is told (every event passes here).
    UltraIMEvent out = event;
    if (!out.conversation.conversationId.empty()) FillPictures(out.conversation);
    if (!out.message.senderId.empty()) FillPictures(out.message);
    sink_(out);
}

void DirectProvider::SignIn(const UltraIMCredentials& credentials, UltraIMResultCallback onResult) {
    // A typed password is stretched (Argon2id) before the vault opens: that
    // takes a moment, so it is done on the worker thread.
    if (!identity_.IsKnown() && !credentials.password.empty()) {
        Enqueue([this, credentials, onResult]() { SignInNow(credentials, onResult); });
        return;
    }
    SignInNow(credentials, onResult);
}

void DirectProvider::SignInNow(const UltraIMCredentials& credentials, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (state_ == UltraIMConnectionState::Connected || state_ == UltraIMConnectionState::Connecting) {
        finish(UltraIMResult::Ok());
        return;
    }
    // A step the user is asked for: SignIn again with it.
    auto ask = [this, finish](UltraIMAuthStep step, UltraIMResultCode code, const std::string& text) {
        {
            std::lock_guard<std::mutex> lock(accountMutex_);
            authHint_ = text;
        }
        authStep_ = step;
        UltraIMEvent event;
        event.type = UltraIMEventType::AuthStepChange;
        event.providerId = providerId_;
        event.authStep = step;
        event.errorText = text;
        Emit(event);
        finish(UltraIMResult::Error(code, text));
    };
    // No relay at all: the local network only.
    const std::string relayUrl = credentials.server.empty() ? start_.Get("relay_url") : credentials.server;
    if (credentials.localNetwork) start_.Set("local_network", "1");
    lanOn_ = relayUrl.empty() || start_.Get("local_network") == "1";
    if (relayUrl.empty()) start_.Set("local_network", "1");

    std::string error;
    if (!identity_.IsKnown()) {
        switch (OpenVault(credentials.password, error)) {
            case VaultOpen::Opened:
                break;
            case VaultOpen::NeedsPassword:
                ask(UltraIMAuthStep::Password, UltraIMResultCode::NeedsInput, "Type your ChatCube password");
                return;
            case VaultOpen::WrongPassword:
                ask(UltraIMAuthStep::Password, UltraIMResultCode::AuthFailed,
                    "That is not your ChatCube password - type it again");
                return;
            case VaultOpen::Failed:
                finish(UltraIMResult::Error(UltraIMResultCode::PluginError, error));
                return;
            case VaultOpen::Empty: {
                if (!credentials.createAccount) {
                    finish(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated,
                                                "This device has no ChatCube identity yet - create one"));
                    return;
                }
                const std::string email = Trimmed(credentials.email);
                const std::string phone = Trimmed(credentials.phoneNumber);
                if (!email.empty() && !PlausibleEmail(email)) {
                    finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                                "That does not look like an e-mail address"));
                    return;
                }
                if (!phone.empty() && !PlausiblePhone(phone)) {
                    finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                                "Type the phone number with + and the country code (+49 151 ...), "
                                                "24 characters at most"));
                    return;
                }
                if (!CreateIdentity(identity_, error) || !SaveIdentity()) {
                    identity_ = Identity();
                    finish(UltraIMResult::Error(UltraIMResultCode::PluginError,
                                                error.empty() ? "The new identity could not be stored" : error));
                    return;
                }
                {
                    std::lock_guard<std::mutex> lock(accountMutex_);
                    email_ = email;
                    phone_ = phone;
                    codeAccepted_ = true;
                }
                if (!email.empty() || !phone.empty()) SaveProfile();
                start_.Set("signin_code", "0");
                break;
            }
        }
    }
    // The authenticator's code, when one is asked for: good once.
    bool needCode = false;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        needCode = !codeAccepted_ && !totpSecret_.IsEmpty();
    }
    if (needCode) {
        if (Trimmed(credentials.otpCode).empty()) {
            ask(UltraIMAuthStep::Code, UltraIMResultCode::NeedsInput,
                "Type the code your authenticator app (UltraAuthenticator) shows for ChatCube");
            return;
        }
        uint64_t step = 0;
        bool right = false;
        {
            std::lock_guard<std::mutex> lock(accountMutex_);
            right = CheckCode(totpSecret_, credentials.otpCode,
                              static_cast<uint64_t>(SettingNumber(start_.Get("totp_last_step"))), step, error);
            if (right) codeAccepted_ = true;
        }
        if (!right) {
            ask(UltraIMAuthStep::Code, UltraIMResultCode::AuthFailed, error);
            return;
        }
        start_.Set("totp_last_step", std::to_string(step));
    }
    // The password was right, and the code: the chats open.
    if (!OpenContent(error) || !EnsureDeviceKey(error)) {
        finish(UltraIMResult::Error(UltraIMResultCode::PluginError, error));
        return;
    }
    identitySettled_ = true;    // written, both keys: the worker may look at them
    StartCloudFiles();
    LoadOwnDevices();
    // The ID's list of devices: taken from a recovery that brought the ID
    // here, or begun with this device when the ID has none.
    AdoptRecoveredDevices();
    BeginOwnDevices();
    if (authStep_ != UltraIMAuthStep::Idle) {
        {
            std::lock_guard<std::mutex> lock(accountMutex_);
            authHint_.clear();
        }
        authStep_ = UltraIMAuthStep::Idle;
        UltraIMEvent event;
        event.type = UltraIMEventType::AuthStepChange;
        event.providerId = providerId_;
        event.authStep = UltraIMAuthStep::Idle;
        Emit(event);
    }
    const std::string nameBefore = displayName_;
    std::string name = !credentials.displayName.empty() ? credentials.displayName : start_.Get("display_name");
    if (name.empty()) name = "ChatCube user";
    displayName_ = name;
    start_.Set("display_name", name);
    // A link is between two devices: this one's address.
    links_.SetLocalUserId(DeviceAddress(identity_.userId, GetDeviceId()));
    calls_.SetLocalUserId(identity_.userId);

    relayKnowsPrekeys_ = true;
    TendSessions(NowMs());      // the local network's first hello has our prekeys
    // Running from a try before, when the relay was not reached: it stays as
    // it is, with its connections - unless it says another name.
    const bool lanStays = lan_.IsRunning() && name == nameBefore;
    if (lanOn_ && !lanStays && !StartLan(error)) {
        // Without a relay that is the end of it; with one, the relay still works.
        if (relayUrl.empty()) {
            SetState(UltraIMConnectionState::Error, error);
            finish(UltraIMResult::Error(UltraIMResultCode::NetworkError, error));
            return;
        }
    }
    if (relayUrl.empty()) {
        NoteWaitsForEmail(false);       // no relay: nobody to confirm an address with
        SetState(UltraIMConnectionState::Connected);
        finish(UltraIMResult::Ok());
        Wake();
        return;
    }

    auto relayOwner = std::make_shared<RelayClient>();
    relayOwner->SetBaseUrl(relayUrl);
    std::shared_ptr<RelayClient> previous = Relay();
    if (previous && !previous->HasToken() && !loggedOutHere_ && previous->GetBaseUrl() == relayOwner->GetBaseUrl()) {
        // The same relay, which let nobody in so far: tried again with the
        // same client, and what it has under way is answered.
        relayOwner = previous;
    } else {
        {
            std::lock_guard<std::mutex> lock(relayMutex_);
            relay_ = relayOwner;
        }
        // The client before ends here, its callbacks done - not in one of
        // them, should that hold it last (as SignOut does). What it had asked
        // is not answered any more.
        if (previous) {
            previous->Stop();
            checkingSession_ = false;
        }
    }
    // The sign-in chain below runs inside this client's own callbacks, which
    // Stop() waits for, so a raw pointer is valid wherever it is used.
    RelayClient* relay = relayOwner.get();
    relay->onFrame = [this](const JSONValue& frame) { OnFrame(frame); };
    relay->onSocketOpen = [this]() {
        // Reported even when already Connected: what the socket carries
        // (calls, presence) is available from now, and a UI re-checks.
        SetState(UltraIMConnectionState::Connected, std::string(), true);
        FetchQueue();
        // What the relay pushes is not kept for a socket that is closed: who
        // added us, a group we were put in. Read again now that it is open -
        // at the start too, where the lists were fetched before it was.
        RefreshContacts();
        RefreshGroups();
        Wake();
    };
    relay->onSocketClose = [this]() {
        if (state_ == UltraIMConnectionState::Connected) SetState(UltraIMConnectionState::Reconnecting);
        // The relay ends the connection of a device that is out - taken off
        // its ID's list, or logged out: asked, so that it is known at once.
        CheckSession();
    };
    SetState(UltraIMConnectionState::Connecting);

    // A linked device's ID is registered already - by its main device, with
    // the key that device holds. This one only signs in.
    if (IsLinkedDevice()) {
        LoginToRelay(relay, finish, false);
        return;
    }
    const std::string publicKey = Base64(identity_.signPublic);
    JSONValue reg = JSONValue::MakeObject();
    reg.Set("public_key", JSONValue(publicKey));
    reg.Set("display_name", JSONValue(displayName_));
    reg.Set("signature", JSONValue(Sign(identity_, RegisterMessage(publicKey, displayName_))));

    auto fail = [this, finish](const RelayResponse& r) {
        UltraIMResult result = RelayError(r, UltraIMResultCode::AuthFailed);
        SetState(UltraIMConnectionState::Error, result.message);
        finish(result);
    };
    // The ID is registered with its own key; who signs in is this device,
    // with the device's (LoginToRelay, DirectOwnDevices.cpp).
    relay->Request("POST", "/v1/register", &reg, [this, relay, reg, finish, fail](const RelayResponse& r) {
        if (r.status == 410) return OnIdDeleted(r, finish);
        // A relay that was asked for many IDs from this network makes one
        // only for a computer that solves its puzzle first (UltraShield,
        // relay 1.19; DirectPuzzle.h).
        if (r.status == 428 && r.body["error"].GetString() == "puzzle_required")
            return RegisterWithPuzzle(relay, reg, r.body["puzzle"], finish);
        if (!r.Ok()) return fail(r);
        LoginToRelay(relay, finish, false);
    });
}

void DirectProvider::RegisterWithPuzzle(RelayClient* relay, const JSONValue& registration, const JSONValue& puzzle,
                                        std::function<void(const UltraIMResult&)> finish) {
    const std::string challenge = puzzle["challenge"].GetString();
    const int bits = static_cast<int>(puzzle["bits"].GetInteger(-1));
    auto fail = [this, finish](const UltraIMResult& result) {
        SetState(UltraIMConnectionState::Error, result.message);
        finish(result);
    };
    // Only the puzzle this ChatCube knows, and no more work than an ID is
    // worth: a relay does not get hours of this computer by asking.
    if (challenge.empty() || bits < 0 || bits > kPuzzleMostBits || puzzle["algorithm"].GetString() != "sha256")
        return fail(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                         "This relay asks for work this ChatCube does not do before it makes an "
                                         "ID - update ChatCube, or try again in an hour"));
    // On the worker thread, not the relay client's: the work takes from a
    // fraction of a second to a minute or more, and ends when ChatCube does.
    // (The client is held while it lasts: a sign-out meanwhile makes another.)
    const std::shared_ptr<RelayClient> held = Relay();
    if (held.get() != relay) return fail(UltraIMResult::Error(UltraIMResultCode::InvalidState, "Making the ID was stopped"));
    Enqueue([this, held, registration, challenge, bits, finish, fail]() {
        RelayClient* relay = held.get();
        std::string nonce;
        const bool solved = SolvePuzzle(challenge, bits, [this]() {
            std::lock_guard<std::mutex> lock(mutex_);
            return stopping_;
        }, nonce);
        if (!solved || Relay() != held)
            return fail(UltraIMResult::Error(UltraIMResultCode::InvalidState, "Making the ID was stopped"));
        JSONValue again = registration;
        JSONValue answer = JSONValue::MakeObject();
        answer.Set("challenge", JSONValue(challenge));
        answer.Set("nonce", JSONValue(nonce));
        again.Set("puzzle", answer);
        relay->Request("POST", "/v1/register", &again, [this, relay, finish](const RelayResponse& r) {
            // Solved once: a relay that still says no (too many IDs from
            // here, or another puzzle) says why, and is not asked in a loop.
            if (!r.Ok()) {
                UltraIMResult result = RelayError(r, r.status == 429 ? UltraIMResultCode::RateLimited
                                                                     : UltraIMResultCode::AuthFailed);
                SetState(UltraIMConnectionState::Error, result.message);
                return finish(result);
            }
            LoginToRelay(relay, finish, false);
        });
    });
}

void DirectProvider::AfterLogin() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return;
    PublishPrekeys();
    TendOwnDevices();
    SendDeviceName();
    RefreshContacts();
    RefreshGroups();
    relay->Request("GET", "/v1/turn-credentials", nullptr, [this](const RelayResponse& r) {
        if (!r.Ok()) return;
        std::vector<UltraRtcIceServer> servers;
        for (const auto& s : r.body["ice_servers"].GetElements()) {
            UltraRtcIceServer server;
            server.url = s["url"].GetString();
            server.username = s["username"].GetString();
            server.credential = s["credential"].GetString();
            if (!server.url.empty()) servers.push_back(server);
        }
        links_.SetIceServers(servers);
        calls_.SetIceServers(servers);
    });
    // What the owner gave to recover the account with (the relay keeps it
    // for them alone): what was changed while the relay was away goes there
    // now, and all of it to a relay this ID did not use before. The main
    // device's name goes along each time; a linked device only reads.
    const bool linked = IsLinkedDevice();
    bool send = false;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        if (!linked && (!email_.empty() || !phone_.empty())) {
            profileUnsent_ |= ProfileName;
            if (profileRelay_ != relay->GetBaseUrl()) {
                if (!email_.empty()) profileUnsent_ |= ProfileEmail;
                if (!phone_.empty()) profileUnsent_ |= ProfilePhone;
            }
        }
        send = profileUnsent_ != 0;
    }
    if (send) SendProfileToRelay(nullptr);
    else FetchAccountProfile([](const UltraIMResult&, const UltraIMAccountProfile&) {});
    relay->StartSocket();
}

// ============================================================================
// THE ACCOUNT: PROFILE AND SIGN-IN PROTECTION
// ============================================================================

void DirectProvider::Enqueue(std::function<void()> job) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        jobs_.push_back(std::move(job));
    }
    Wake();
}

void DirectProvider::SendProfileToRelay(std::function<void(const UltraIMResult&)> onDone) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession()) {
        if (onDone) onDone(UltraIMResult::Ok());     // the next sign-in sends it
        return;
    }
    JSONValue body = JSONValue::MakeObject();
    unsigned sent = 0;
    const std::string name = displayName_;
    std::string email, phone;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        sent = profileUnsent_;
        email = email_;
        phone = phone_;
    }
    if (sent & ProfileName) body.Set("display_name", JSONValue(name));
    if (sent & ProfileEmail) body.Set("email", JSONValue(email));
    if (sent & ProfilePhone) body.Set("phone", JSONValue(phone));
    // Nothing to send: what the relay has is read instead - whether the
    // address's link went out, and whether another device changed it.
    const std::string url = relay->GetBaseUrl();
    relay->Request(sent ? "PUT" : "GET", "/v1/profile", sent ? &body : nullptr, [this, onDone, sent, name, email, phone, url](const RelayResponse& r) {
        if (r.Ok()) {
            {
                // Taken - unless it was changed again meanwhile: that is still to go.
                std::lock_guard<std::mutex> lock(accountMutex_);
                if ((sent & ProfileName) && displayName_.Get() == name) profileUnsent_ &= ~static_cast<unsigned>(ProfileName);
                if ((sent & ProfileEmail) && email_ == email) profileUnsent_ &= ~static_cast<unsigned>(ProfileEmail);
                if ((sent & ProfilePhone) && phone_ == phone) profileUnsent_ &= ~static_cast<unsigned>(ProfilePhone);
            }
            SaveProfile();
            TakeRelayProfile(r.body, url);      // first: a changed address is to be confirmed before the ID chats
        }
        // Out of reach (no answer at all) is no refusal: the profile is
        // stored here, and the next sign-in sends it - as with no session.
        if (onDone)
            onDone(r.Ok() || r.status == 0 ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::InvalidArgument));
        // Saved, but the address's link or the number's code did not go out:
        // the owner would wait for it - after a sign-in, which nobody else
        // tells them of.
        // Or a recovery of this ID by its phone number waits to be handed
        // over (relay 1.19), confirmed while this device was away.
        if (!r.Ok() || !(r.body["email_link_failed"].GetBoolean() || r.body["phone_code_failed"].GetBoolean() ||
                         r.body["recovery_waiting"]["release_at"].GetInteger(0) > 0))
            return;
        UltraIMEvent event;
        event.type = UltraIMEventType::ProfileChange;
        event.providerId = providerId_;
        Emit(event);
    });
}

void DirectProvider::TakeRelayProfile(const JSONValue& body, const std::string& relayUrl) {
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        const auto take = [&changed](std::string& mine, const std::string& theirs) {
            changed = changed || mine != theirs;
            mine = theirs;
        };
        if ((profileUnsent_ & ProfileEmail) == 0) take(email_, body["email"].GetString());
        if ((profileUnsent_ & ProfilePhone) == 0) take(phone_, body["phone"].GetString());
        take(profileRelay_, relayUrl);
    }
    if (changed) SaveProfile();
    NoteWaitsForEmail(body["waits_for_email"].GetBoolean(false));
}

void DirectProvider::FetchAccountProfile(UltraIMAccountProfileCallback onResult) {
    if (!onResult) return;
    if (!identity_.IsKnown()) {
        onResult(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"), UltraIMAccountProfile());
        return;
    }
    UltraIMAccountProfile profile;
    profile.displayName = displayName_;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        profile.email = email_;
        profile.phoneNumber = phone_;
    }
    profile.acceptedTerms = GetAcceptedTerms();
    profile.waitsForEmail = waitsForEmail_;
    profile.pictureSupported = true;
    profile.picturePath = store_.GetSetting("picture_path");
    // What only the relay knows: whether the codes came back, and recovery.
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession()) {
        onResult(UltraIMResult::Ok(), profile);
        return;
    }
    const std::string url = relay->GetBaseUrl();
    relay->Request("GET", "/v1/profile", nullptr, [this, onResult, profile, url](const RelayResponse& r) mutable {
        if (r.Ok()) {
            TakeRelayProfile(r.body, url);
            {
                std::lock_guard<std::mutex> lock(accountMutex_);
                profile.email = email_;
                profile.phoneNumber = phone_;
            }
            profile.waitsForEmail = waitsForEmail_;
            profile.emailVerified = r.body["email_verified"].GetBoolean();
            profile.phoneVerified = r.body["phone_verified"].GetBoolean();
            profile.recoveryAvailable = r.body["recovery_available"].GetBoolean();
            profile.phoneCodesAvailable = r.body["phone_codes_available"].GetBoolean();
            // (Both false from a relay before 1.16, which does not say.)
            profile.emailLinkFailed = r.body["email_link_failed"].GetBoolean();
            profile.phoneCodeFailed = r.body["phone_code_failed"].GetBoolean();
            profile.recoveryEnabled = r.body["recovery_enabled"].GetBoolean();
            // (None of these from a relay before 1.19: no plan, and no
            // recovery by the phone.)
            profile.paidPlan = r.body["paid_plan"].GetBoolean();
            profile.paidUntil = r.body["paid_until"].GetInteger(0);
            profile.phoneRecoveryAvailable = r.body["phone_recovery_available"].GetBoolean();
            profile.recoveryWaitingUntil = r.body["recovery_waiting"]["release_at"].GetInteger(0);
            // A relay before 1.7 says nothing of it: it has no such switch.
            profile.lastSeenSupported = r.body.Contains("share_last_seen");
            profile.lastSeenShared = r.body["share_last_seen"].GetBoolean(true);
        }
        onResult(UltraIMResult::Ok(), profile);
    });
}

// ============================================================================
// CONFIRMING THE E-MAIL AND PHONE; ACCOUNT RECOVERY
// ============================================================================

namespace {
const char* ChannelName(UltraIMContactChannel channel) {
    return channel == UltraIMContactChannel::Email ? "email" : "phone";
}
} // namespace

void DirectProvider::VerifyContact(UltraIMContactChannel channel, const std::string& code,
                                   UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "The relay is not connected"));
        return;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("channel", JSONValue(ChannelName(channel)));
    body.Set("code", JSONValue(Trimmed(code)));
    relay->Request("POST", "/v1/profile/verify", &body, [finish](const RelayResponse& r) {
        finish(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::AuthFailed));
    });
}

void DirectProvider::ResendContactCode(UltraIMContactChannel channel, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "The relay is not connected"));
        return;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("channel", JSONValue(ChannelName(channel)));
    relay->Request("POST", "/v1/profile/verify/resend", &body, [finish](const RelayResponse& r) {
        // (402: no paid plan - the relay texts no code without one, 1.19.)
        finish(r.Ok() ? UltraIMResult::Ok()
                      : RelayError(r, r.status == 402 ? UltraIMResultCode::PermissionDenied
                                                      : UltraIMResultCode::InvalidArgument));
    });
}

void DirectProvider::ShowPlanPass(const std::string& pass, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!identity_.IsKnown() || !relay || !HasRelaySession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "The relay is not connected"));
        return;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("plan_pass", JSONValue(Trimmed(pass)));
    relay->Request("PUT", "/v1/profile/plan", &body, [finish](const RelayResponse& r) {
        if (r.Ok()) return finish(UltraIMResult::Ok());
        // A relay before 1.19 has no such address, and one that knows no
        // account service checks no plan.
        if (r.status == 404 || r.status == 405 || r.status == 503)
            return finish(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                               "This relay does not check plans"));
        finish(RelayError(r, r.status == 402 || r.status == 403 ? UltraIMResultCode::PermissionDenied
                                                                : UltraIMResultCode::InvalidArgument));
    });
}

void DirectProvider::StopRecovery(UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!identity_.IsKnown() || !relay || !HasRelaySession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "The relay is not connected"));
        return;
    }
    relay->Request("DELETE", "/v1/recovery/waiting", nullptr, [finish](const RelayResponse& r) {
        finish(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::NetworkError));
    });
}

// ---- a recovery by the phone number, kept while it waits ------------------------

void DirectProvider::KeepRecovery(const std::string& relayUrl, const std::string& address, int64_t expiresAt) {
    start_.Set("recovery_id", recoveryId_);
    start_.Set("recovery_poll", recoveryPollToken_);
    start_.Set("recovery_relay", relayUrl);
    start_.Set("recovery_address", address);
    start_.Set("recovery_release_at", "0");
    start_.Set("recovery_expires_at", std::to_string(expiresAt));
}

void DirectProvider::ForgetRecovery() {
    if (start_.Get("recovery_id").empty()) return;
    for (const char* key : {"recovery_id", "recovery_poll", "recovery_relay", "recovery_address",
                            "recovery_release_at", "recovery_expires_at"})
        start_.Set(key, std::string());
}

bool DirectProvider::ResumeRecovery(const std::string& recoveryId) {
    const std::string kept = start_.Get("recovery_id");
    const std::string url = start_.Get("recovery_relay");
    if (kept.empty() || kept != recoveryId || url.empty() || start_.Get("recovery_poll").empty()) return false;
    if (recoveryRelay_) recoveryRelay_->Stop();
    recoveryRelay_ = std::make_shared<RelayClient>();
    recoveryRelay_->SetBaseUrl(url);
    recoveryId_ = kept;
    recoveryPollToken_ = start_.Get("recovery_poll");
    return true;
}

bool DirectProvider::GetPendingRecovery(UltraIMPendingRecovery& outRecovery) {
    const std::string id = start_.Get("recovery_id");
    if (id.empty()) return false;
    // Run out with nobody asking: nothing waits any more.
    const int64_t expiresAt = SettingNumber(start_.Get("recovery_expires_at"));
    if (expiresAt > 0 && expiresAt < NowMs() / 1000) {
        ForgetRecovery();
        return false;
    }
    outRecovery.server = start_.Get("recovery_relay");
    outRecovery.recoveryId = id;
    outRecovery.address = start_.Get("recovery_address");
    outRecovery.releaseAt = SettingNumber(start_.Get("recovery_release_at"));
    return true;
}

void DirectProvider::CancelRecovery() {
    // The poll token is the only way to the ID that was asked for: without
    // it the relay hands it to nobody, and lets the recovery run out.
    // (Stop: what was being asked is answered before it returns.)
    if (recoveryRelay_) recoveryRelay_->Stop();
    recoveryRelay_.reset();
    recoveryId_.clear();
    Wipe(recoveryPollToken_);
    ForgetRecovery();
}

void DirectProvider::SetRecoveryEnabled(bool enabled, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!identity_.IsKnown() || !relay || !HasRelaySession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "The relay is not connected"));
        return;
    }
    // The copy the relay keeps is of the ID's key: only the device that
    // holds it turns recovery on or off.
    if (IsLinkedDevice()) {
        finish(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                    "Recovery is turned on and off on your main device"));
        return;
    }
    if (!enabled) {
        relay->Request("DELETE", "/v1/recovery/escrow", nullptr, [finish](const RelayResponse& r) {
            finish(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::InvalidArgument));
        });
        return;
    }
    // The relay keeps this copy encrypted with its own recovery key - and can
    // read it: that is what turning recovery on means (README).
    std::string secret = SecretToText(identity_.signSecret);
    JSONValue body = JSONValue::MakeObject();
    body.Set("secret_key", JSONValue(secret));
    Wipe(secret);
    relay->Request("PUT", "/v1/recovery/escrow", &body, [finish](const RelayResponse& r) {
        finish(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::InvalidArgument));
    });
}

void DirectProvider::SetLastSeenShared(bool shared, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!identity_.IsKnown() || !relay || !HasRelaySession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "The relay is not connected"));
        return;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("share_last_seen", JSONValue(shared));
    relay->Request("PUT", "/v1/profile", &body, [finish, shared](const RelayResponse& r) {
        if (!r.Ok()) return finish(RelayError(r, UltraIMResultCode::InvalidArgument));
        // An older relay takes the request and ignores the field: only its
        // answer says that it is done.
        if (!r.body.Contains("share_last_seen") || r.body["share_last_seen"].GetBoolean(!shared) != shared)
            return finish(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                               "This relay cannot hide when you were last online yet - it needs "
                                               "ChatCube relay 1.7.0 or later"));
        finish(UltraIMResult::Ok());
    });
}

// Signed in to the relay: a session token, whether or not the socket is up
// right now (it reconnects by itself; REST calls do not need it).
bool DirectProvider::HasRelaySession() const {
    const UltraIMConnectionState state = state_.load();
    return state == UltraIMConnectionState::Connected || state == UltraIMConnectionState::Reconnecting;
}

bool DirectProvider::HasIdentityHere() {
    return identity_.IsKnown() || vault_.NeedsPassphrase() || vault_.Holds("identity") || vault_.Holds("linked");
}

void DirectProvider::StartRecovery(const std::string& server, const std::string& address,
                                   UltraIMRecoveryChallengeCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r, const UltraIMRecoveryChallenge& c) {
        if (onResult) onResult(r, c);
    };
    if (!TakesAnIdentity()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "This computer has a ChatCube ID already - recovery puts one on a computer "
                                    "without one"), {});
        return;
    }
    const std::string url = Trimmed(server).empty() ? start_.Get("relay_url") : Trimmed(server);
    if (url.empty()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "Recovery goes through your relay - type its address"), {});
        return;
    }
    if (Trimmed(address).empty()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "Type the e-mail address of your ID"), {});
        return;
    }
    // A client of its own: there is no session yet. The one before is stopped
    // here, on the caller's thread, never inside its own callback.
    if (recoveryRelay_) recoveryRelay_->Stop();
    recoveryRelay_ = std::make_shared<RelayClient>();
    recoveryRelay_->SetBaseUrl(url);
    recoveryId_.clear();
    Wipe(recoveryPollToken_);
    ForgetRecovery();                               // one at a time: a new one takes the place of one that waits
    RelayClient* relay = recoveryRelay_.get();      // its callbacks run before Stop() returns
    const std::string to = Trimmed(address);
    // By the phone number the relay asks nothing of the key here: the number
    // is all that is shown, and the ID comes back as to any computer.
    if (!identity_.IsKnown() || to.find('@') == std::string::npos)
        return AskForRecovery(relay, to, std::string(), finish);
    // The ID's key is here, and says so: the relay needs no recovery copy
    // then, and only the owner's word (relay 1.17; an older one takes it for
    // a computer without the ID).
    JSONValue whose = JSONValue::MakeObject();
    whose.Set("user_id", JSONValue(identity_.userId));
    relay->Request("POST", "/v1/login/challenge", &whose, [this, relay, to, finish](const RelayResponse& c) {
        const std::string nonce = c.body["nonce"].GetString();
        if (!c.Ok() || nonce.empty() || !identity_.IsKnown())
            return finish(RelayError(c, UltraIMResultCode::NetworkError), {});
        AskForRecovery(relay, to, nonce, finish);
    });
}

void DirectProvider::AskForRecovery(RelayClient* relay, const std::string& address, const std::string& nonce,
                                    UltraIMRecoveryChallengeCallback finish) {
    JSONValue body = JSONValue::MakeObject();
    body.Set("address", JSONValue(address));
    if (!nonce.empty()) {
        body.Set("user_id", JSONValue(identity_.userId));
        body.Set("nonce", JSONValue(nonce));
        body.Set("signature", JSONValue(Sign(identity_, RecoverMessage(nonce, address))));
    }
    const bool byPhone = address.find('@') == std::string::npos;
    relay->Request("POST", "/v1/recovery/start", &body, [this, relay, address, byPhone, finish](const RelayResponse& r) {
        if (!r.Ok()) {
            // (Said to a computer that has the ID's key alone.)
            if (r.body["error"].GetString() == "not_sent")
                return finish(UltraIMResult::Error(UltraIMResultCode::PluginError,
                                                   "The e-mail with the link could not be sent - try again later"), {});
            // The relay's SMS of the day are used up, or too many links
            // were asked for with this number: said as the relay says it.
            if (r.body["error"].GetString() == "sms_paused" || r.status == 429)
                return finish(RelayError(r, UltraIMResultCode::RateLimited), {});
            // ("unavailable" is a relay whose database is away for a moment: it offers it all the same.)
            const bool notOffered = r.status == 503 && r.body["error"].GetString() != "unavailable";
            if (byPhone && notOffered)
                return finish(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                                   "This relay texts no recovery link - recover your ID by its "
                                                   "e-mail address"), {});
            if (notOffered)
                return finish(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                                   "This relay offers no account recovery"), {});
            return finish(RelayError(r, UltraIMResultCode::InvalidArgument), {});
        }
        UltraIMRecoveryChallenge challenge;
        challenge.recoveryId = r.body["recovery_id"].GetString();
        challenge.expiresInSeconds = static_cast<int>(r.body["expires_in"].GetInteger());
        challenge.linkSent = r.body["by_key"].GetBoolean();
        challenge.byPhone = r.body["by_phone"].GetBoolean();
        challenge.waitSeconds = static_cast<int>(r.body["wait"].GetInteger(0));
        // A relay before 1.19 takes a number for an address nobody has: it
        // answers, and no link ever comes.
        if (byPhone && !challenge.byPhone)
            return finish(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                               "This relay cannot text a recovery link yet - it needs ChatCube "
                                               "relay 1.19.0 or later. Recover your ID by its e-mail address"), {});
        recoveryId_ = challenge.recoveryId;
        recoveryPollToken_ = r.body["poll_token"].GetString();
        // It is handed over a day after the link was confirmed: kept, so
        // that a ChatCube closed meanwhile still gets it.
        if (challenge.byPhone)
            KeepRecovery(relay->GetBaseUrl(), address, NowMs() / 1000 + challenge.expiresInSeconds);
        finish(UltraIMResult::Ok(), challenge);
    });
}

void DirectProvider::FinishRecovery(const UltraIMRecoveryAnswer& answer, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!TakesAnIdentity()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "This computer has a ChatCube ID already"));
        return;
    }
    // Only the recovery this computer started (the client it made, which has
    // followed any redirect, and the poll token the relay gave it) - or the
    // one by the phone number it started before it was closed.
    if ((!recoveryRelay_ || recoveryPollToken_.empty() || answer.recoveryId != recoveryId_) &&
        !ResumeRecovery(answer.recoveryId)) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Start the recovery first"));
        return;
    }
    RelayClient* relay = recoveryRelay_.get();      // its callbacks run before Stop() returns
    JSONValue body = JSONValue::MakeObject();
    body.Set("recovery_id", JSONValue(recoveryId_));
    body.Set("poll_token", JSONValue(recoveryPollToken_));
    relay->Request("POST", "/v1/recovery/poll", &body, [this, relay, finish](const RelayResponse& r) {
        if (r.status == 202) {
            const bool kept = start_.Get("recovery_id") == recoveryId_ && !recoveryId_.empty();
            if (kept) start_.Set("recovery_expires_at", std::to_string(NowMs() / 1000 + r.body["expires_in"].GetInteger(0)));
            // Confirmed by the texted link, and not handed over yet: from
            // when it is (UltraIM_GetPendingRecovery).
            if (r.body["status"].GetString() == "waiting") {
                if (kept) start_.Set("recovery_release_at",
                                     std::to_string(NowMs() / 1000 + r.body["release_in"].GetInteger(0)));
                return finish(UltraIMResult::Error(UltraIMResultCode::NeedsInput,
                                                   "The link was confirmed - your ChatCube ID is handed over after "
                                                   "the wait"));
            }
            return finish(UltraIMResult::Error(UltraIMResultCode::NeedsInput,
                                               kept ? "Open the link we texted you and confirm there"
                                                    : "Open the link we e-mailed you and confirm there"));
        }
        if (!r.Ok()) {
            if (r.status == 410) {
                recoveryId_.clear();
                Wipe(recoveryPollToken_);
                ForgetRecovery();
                return finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed,
                                                   r.body["error"].GetString() == "stopped"
                                                       ? "The recovery was stopped by the owner of the ChatCube ID"
                                                       : "The recovery has expired - start again"));
            }
            return finish(RelayError(r, UltraIMResultCode::NetworkError));
        }
        recoveryId_.clear();
        Wipe(recoveryPollToken_);
        ForgetRecovery();
        // To a computer that showed that it has the key none comes back: the
        // leave alone.
        const bool byKey = r.body["by_key"].GetBoolean() && identity_.IsKnown();
        const std::string recoveredId = r.body["user_id"].GetString();
        Identity recovered;
        if (!byKey) {
            std::string secret = r.body["secret_key"].GetString();
            UltraCryptSecureBuffer buffer = SecretFromText(secret);
            Wipe(secret);
            std::string error;
            if (buffer.GetSize() != 64 || !IdentityFromSecret(buffer, recovered, error) ||
                recovered.userId != recoveredId) {
                return finish(UltraIMResult::Error(UltraIMResultCode::PluginError,
                                                   "The relay gave back a key that is not this ID's"));
            }
        }
        if (!TakesAnIdentity())
            return finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                               "This computer has a ChatCube ID already"));
        // The ID that is here, and was not let in: what came back is the
        // leave to become its main device. Another one does not take its
        // place - the chats here are not that one's.
        const bool here = HasIdentityHere();
        if (here && recoveredId != identity_.userId)
            return finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed,
                                               "That e-mail address belongs to another ChatCube ID than the one on "
                                               "this device - nothing was changed here"));
        if (!here) {
            // Stored as if it had been made here: the device key opens the
            // vault, no password and no code yet - those are this computer's
            // to choose.
            identity_ = std::move(recovered);
            if (!SaveIdentity()) {
                identity_ = Identity();
                return finish(UltraIMResult::Error(UltraIMResultCode::PluginError, "The ID could not be stored"));
            }
        }
        {
            std::lock_guard<std::mutex> lock(accountMutex_);
            email_ = r.body["email"].GetString();
            phone_ = r.body["phone"].GetString();
            profileUnsent_ = 0;
            profileRelay_ = relay->GetBaseUrl();
            if (!here) {
                vaultPassword_.clear();
                codeAccepted_ = true;
            }
        }
        SaveProfile();
        // The ID's list of devices as it stands, and what lets this computer
        // write itself there as the main device at its sign-in (EnrollDevice).
        {
            std::lock_guard<std::mutex> lock(devicesMutex_);
            mainToken_ = r.body["main_token"].GetString();
            recoveredEntries_.clear();
            for (const auto& entry : r.body["devices"]["entries"].GetElements())
                recoveredEntries_.push_back(DeviceEntry::FromJson(entry));
        }
        mainElsewhere_ = false;     // it may be the main device now: its sign-in says whether it is
        displayName_ = r.body["display_name"].GetString();
        start_.Set("display_name", displayName_);
        start_.Set("relay_url", relay->GetBaseUrl());
        if (!here) {
            start_.Set("signin_code", "0");
            start_.Set("totp_last_step", "0");
        }
        finish(UltraIMResult::Ok());
    });
}

void DirectProvider::UpdateAccountProfile(const UltraIMAccountProfile& profile, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!identity_.IsKnown()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"));
        return;
    }
    const std::string name = Trimmed(profile.displayName);
    const std::string email = Trimmed(profile.email);
    const std::string phone = Trimmed(profile.phoneNumber);
    if (name.empty() || name.size() > 64) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "The name must be 1 to 64 characters"));
        return;
    }
    // What the account already has is not judged again: a save that only
    // changes the picture or the name must not fail on a number stored
    // under an older rule.
    std::string emailNow, phoneNow;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        emailNow = email_;
        phoneNow = phone_;
    }
    if (!email.empty() && email != emailNow && !PlausibleEmail(email)) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "That does not look like an e-mail address"));
        return;
    }
    if (!phone.empty() && phone != phoneNow && !PlausiblePhone(phone)) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "Type the phone number with + and the country code (+49 151 ...), "
                                    "24 characters at most"));
        return;
    }
    // The picture first: one that cannot be taken changes nothing else.
    if (profile.pictureChanged) {
        UltraIMResult refused = UltraIMResult::Ok();
        if (!SetOwnPicture(profile.picturePath, refused)) {
            finish(refused);
            return;
        }
        SharePicture();
    }
    const bool renamed = displayName_.Get() != name;
    displayName_ = name;
    start_.Set("display_name", name);
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        if (renamed) profileUnsent_ |= ProfileName;
        if (email != email_) profileUnsent_ |= ProfileEmail;
        if (phone != phone_) profileUnsent_ |= ProfilePhone;
        email_ = email;
        phone_ = phone;
    }
    if (!SaveProfile()) {
        finish(UltraIMResult::Error(UltraIMResultCode::PluginError, "The profile could not be stored in the key vault"));
        return;
    }
    SendProfileToRelay(finish);
}

UltraIMSignInProtection DirectProvider::GetSignInProtection() const {
    const bool password = vault_.NeedsPassphrase();
    bool code = false;
    if (identity_.IsKnown()) {
        std::lock_guard<std::mutex> lock(accountMutex_);
        code = !totpSecret_.IsEmpty();
    } else {
        // Before the vault is open: what the last change said (the vault
        // itself decides - a code is asked for whenever it holds a secret).
        code = start_.Get("signin_code") == "1";
    }
    if (password && code) return UltraIMSignInProtection::PasswordAndAuthenticatorCode;
    if (password) return UltraIMSignInProtection::Password;
    if (code) return UltraIMSignInProtection::AuthenticatorCode;
    return UltraIMSignInProtection::DeviceKey;
}

UltraIMResult DirectProvider::StartAuthenticatorSetup(std::string& outOtpAuthUri) {
    outOtpAuthUri.clear();
    if (!identity_.IsKnown())
        return UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in");
    namespace Otp = UltraCanvas::Otp;
    UltraCryptSecureBuffer secret;
    const Otp::Result made = Otp::NewTotpSecret(secret);
    if (!made) return UltraIMResult::Error(UltraIMResultCode::PluginError, "No authenticator secret: " + made.message);
    Otp::Parameters params;                 // TOTP, SHA-1, 6 digits, 30 s: what every authenticator reads
    params.issuer = "ChatCube";
    params.accountName = AuthenticatorAccount();
    const Otp::Result built = Otp::BuildOtpAuthUri(params, secret, outOtpAuthUri);
    if (!built) return UltraIMResult::Error(UltraIMResultCode::PluginError, built.message);
    std::lock_guard<std::mutex> lock(accountMutex_);
    pendingTotp_ = std::move(secret);
    return UltraIMResult::Ok();
}

// The name an authenticator lists the ID under: the person's, and the start
// of the ID so two identities on one phone differ.
std::string DirectProvider::AuthenticatorAccount() const {
    std::string account;
    for (const char c : displayName_.Get())
        if (c != ':' && static_cast<unsigned char>(c) >= 0x20) account += c;
    account = Trimmed(account);
    return account + (account.empty() ? "" : " ") + ("(" + identity_.userId.substr(0, 8) + ")");
}

bool DirectProvider::CheckCode(const UltraCryptSecureBuffer& secret, const std::string& code, uint64_t lastStep,
                               uint64_t& outStep, std::string& error) {
    const int64_t now = NowSeconds();
    const int64_t pausedUntil = SettingNumber(start_.Get("code_paused_until"));
    if (now < pausedUntil) {
        error = "Too many wrong codes - try again in " + std::to_string(pausedUntil - now) + " seconds";
        return false;
    }
    UltraCanvas::Otp::Parameters params;
    const UltraCanvas::Otp::Result r = UltraCanvas::Otp::VerifyTotp(secret, params, now, code, 1, lastStep, outStep);
    if (r) {
        start_.Set("code_failures", "0");
        return true;
    }
    const long long failures = SettingNumber(start_.Get("code_failures")) + 1;
    start_.Set("code_failures", std::to_string(failures));
    if (failures >= kFreeCodeAttempts) {
        const long long extra = std::min<long long>(failures - kFreeCodeAttempts, 10);
        const int64_t pause = std::min<int64_t>(kCodePauseSeconds << extra, kMaxCodePauseSeconds);
        start_.Set("code_paused_until", std::to_string(now + pause));
        error = "That is not the code - try again in " + std::to_string(pause) + " seconds";
    } else {
        error = "That is not the code your authenticator shows for ChatCube - type the one it shows now";
    }
    return false;
}

void DirectProvider::SetSignInProtection(const UltraIMProtectionChange& change, UltraIMResultCallback onResult) {
    if (!identity_.IsKnown()) {
        if (onResult) onResult(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"));
        return;
    }
    Enqueue([this, change, onResult]() { ChangeProtection(change, onResult); });
}

void DirectProvider::ChangeProtection(const UltraIMProtectionChange& change, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    auto refuse = [&finish](UltraIMResultCode code, const std::string& text) {
        finish(UltraIMResult::Error(code, text));
    };
    namespace UV = UltraVault;
    const bool hadPassword = vault_.NeedsPassphrase();
    const bool hasPassword = UltraIM_ProtectionHasPassword(change.protection);
    const bool hasCode = UltraIM_ProtectionHasCode(change.protection);
    std::string error;

    // ---- what it is now, proven -------------------------------------------------
    std::string current;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        current = vaultPassword_;
    }
    if (hadPassword) {
        if (change.currentPassword.empty()) return refuse(UltraIMResultCode::InvalidArgument, "Type your current password");
        if (vault_.UseWithPassphrase(change.currentPassword, nullptr) != UV::UnlockStatus::Ok)
            return refuse(UltraIMResultCode::AuthFailed, "That is not your current password");
        current = change.currentPassword;
    }
    bool hadCode = false;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        hadCode = !totpSecret_.IsEmpty();
        if (hadCode) {
            if (Trimmed(change.currentCode).empty()) {
                error = "Type the code your authenticator shows now";
            } else {
                uint64_t step = 0;
                const uint64_t last = static_cast<uint64_t>(SettingNumber(start_.Get("totp_last_step")));
                if (CheckCode(totpSecret_, change.currentCode, last, step, error))
                    start_.Set("totp_last_step", std::to_string(step));
                else if (error.empty())
                    error = "That is not the code";
                else
                    error = "Current code: " + error;
            }
        }
    }
    if (!error.empty()) return refuse(UltraIMResultCode::AuthFailed, error);

    // ---- what it becomes ----------------------------------------------------------
    std::string password;
    if (hasPassword) {
        password = change.newPassword.empty() && hadPassword ? current : change.newPassword;
        if (password.empty()) return refuse(UltraIMResultCode::InvalidArgument, "Choose a password");
        if (password.size() < kMinPasswordLength)
            return refuse(UltraIMResultCode::InvalidArgument,
                          "The password needs at least " + std::to_string(kMinPasswordLength) + " characters");
    }
    UltraCryptSecureBuffer newSecret;
    bool newAuthenticator = false;
    uint64_t newStep = 0;
    if (hasCode) {
        std::lock_guard<std::mutex> lock(accountMutex_);
        if (!pendingTotp_.IsEmpty()) {
            if (Trimmed(change.newCode).empty()) {
                error = "Type the code the authenticator shows for ChatCube, to show it was added";
            } else if (!CheckCode(pendingTotp_, change.newCode, 0, newStep, error)) {
                error = "New authenticator: " + error;
            } else {
                newSecret = pendingTotp_.Clone();
                newAuthenticator = true;
            }
        } else if (hadCode) {
            newSecret = totpSecret_.Clone();
        } else {
            error = "Set up the authenticator first: scan the QR code with UltraAuthenticator";
        }
    }
    if (!error.empty()) return refuse(UltraIMResultCode::InvalidArgument, error);

    // ---- written: the vault re-keyed, then the authenticator into it ---------
    if (hasPassword && (!hadPassword || password != current)) {
        const UV::UnlockStatus s = vault_.ChangePassphrase(hadPassword ? current : std::string(), password, false);
        vault_.Lock();
        if (s != UV::UnlockStatus::Ok)
            return refuse(UltraIMResultCode::PluginError,
                          "The password could not be set: " + UV::DeviceKeyVault::DescribeUnlockStatus(s));
    } else if (!hasPassword && hadPassword) {
        const UV::UnlockStatus s = vault_.ChangePassphrase(current, UV::DeviceKeyVault::NewDeviceKey(), true);
        vault_.Lock();
        if (s != UV::UnlockStatus::Ok)
            return refuse(UltraIMResultCode::PluginError,
                          "The password could not be removed: " + UV::DeviceKeyVault::DescribeUnlockStatus(s));
    }
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        vaultPassword_ = hasPassword ? password : std::string();
    }
    Wipe(password);
    Wipe(current);
    const std::string secretText = hasCode ? SecretToText(newSecret) : std::string();
    bool written = false;
    WithVault([&](UV::DeviceKeyVault& v) {
        written = hasCode ? v.Store("totp", secretText) : (v.Remove("totp") || !v.Has("totp"));
    });
    std::string wipe = secretText;
    Wipe(wipe);
    if (!written) return refuse(UltraIMResultCode::PluginError, "The authenticator could not be stored in the key vault");
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        totpSecret_ = std::move(newSecret);
        if (newAuthenticator) pendingTotp_.Clear();
        codeAccepted_ = true;
    }
    start_.Set("signin_code", hasCode ? "1" : "0");
    if (newAuthenticator) start_.Set("totp_last_step", std::to_string(newStep));
    if (!hasCode) start_.Set("totp_last_step", "0");
    finish(UltraIMResult::Ok());
}

void DirectProvider::SignOut() {
    if (HasRelaySession()) {        // (from when it is away is counted from here)
        lastOnlineNotedMs_ = 0;
        NoteOnline(NowMs(), false);
    }
    cloudFiles_.Stop();
    calls_.EndAll("signed out");      // while the relay and the local network can still carry the hang-ups
    links_.CloseAll();
    lan_.Stop();
    std::shared_ptr<RelayClient> relay;
    {
        std::lock_guard<std::mutex> lock(relayMutex_);
        relay.swap(relay_);
    }
    if (relay) relay->Stop();
    // Once more, now that nobody can signal any longer: a call or a link that
    // was begun from there while the ones above were being closed.
    calls_.EndAll("signed out");
    links_.CloseAll();
    {
        std::lock_guard<std::mutex> lock(letInMutex_);
        letIn_.clear();
    }
    std::vector<PendingAdd> unanswered;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        attempts_.clear();
        presence_.clear();
        presenceTold_.clear();
        lastSeen_.clear();
        lanKeys_.clear();
        pictureRefused_.clear();
        pictureAsked_.clear();
        pictureRequestedMs_.clear();
        earlyReceipts_.clear();
        ownPrekeys_ = JSONValue();
        publishedPrekeys_.clear();
        prekeyAsks_.clear();
        unreadable_.clear();
        partsAgain_.clear();
        tendedMs_ = 0;
        unanswered.swap(pendingAdds_);
    }
    sessions_.Forget();
    loggedOutHere_ = false;
    checkingSession_ = false;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        peerDevices_.clear();
        devicesAsks_.clear();
    }
    // The state first, then the answers, outside the lock: a caller told
    // "Signed out" reads Disconnected, and may call back into the provider.
    SetState(UltraIMConnectionState::Disconnected);
    for (auto& pending : unanswered) {
        if (pending.onResult) pending.onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Signed out"), {});
    }
}

// ============================================================================
// CONTACTS, CONVERSATIONS, GROUPS
// ============================================================================

std::vector<uint8_t> DirectProvider::KeyOf(const std::string& userId) {
    StoredContact contact;
    if (store_.GetContact(userId, contact)) return FromBase64(contact.publicKey);
    // Someone on the local network who proved their key but is no contact.
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = lanKeys_.find(userId);
    return it == lanKeys_.end() ? std::vector<uint8_t>() : it->second.first;
}

UltraIMPresence DirectProvider::EffectivePresence(const std::string& userId) {
    if (lan_.IsUserConnected(userId)) return UltraIMPresence::Online;
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = presence_.find(userId);
    if (it != presence_.end()) return it->second;
    return Relay() ? UltraIMPresence::Unknown : UltraIMPresence::Offline;
}

int64_t DirectProvider::EffectiveLastSeen(const std::string& userId) {
    if (EffectivePresence(userId) == UltraIMPresence::Online) return 0;
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = lastSeen_.find(userId);
    return it == lastSeen_.end() ? 0 : it->second;
}

// Whether somebody is online comes by the socket the moment it changes, and
// with the answers about contacts, on a thread of its own: a list asked for
// before they let the owner in ("unknown") can be dealt with after the news
// that they did and are online. It would hold until they come or go again -
// and nobody writes over a direct link to somebody who is not online.

bool DirectProvider::NotePresence(const std::string& userId, const std::string& status, const JSONValue& record) {
    std::lock_guard<std::mutex> lock(mutex_);
    presenceTold_[userId] = ++presenceNews_;
    return SetPresenceLocked(userId, status, record);
}

uint64_t DirectProvider::PresenceNews() {
    std::lock_guard<std::mutex> lock(mutex_);
    return presenceNews_;
}

bool DirectProvider::TakePresence(const std::string& userId, const std::string& status, const JSONValue& record,
                                  uint64_t asked) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto told = presenceTold_.find(userId);
    if (told != presenceTold_.end() && told->second > asked) return false;
    return SetPresenceLocked(userId, status, record);
}

bool DirectProvider::SetPresenceLocked(const std::string& userId, const std::string& status, const JSONValue& record) {
    const UltraIMPresence presence = PresenceFrom(status);
    const int64_t lastSeen = std::max<int64_t>(0, record["last_seen"].GetInteger(0)) * 1000;
    UltraIMPresence& known = presence_[userId];
    int64_t& seen = lastSeen_[userId];
    const bool changed = known != presence || seen != lastSeen;
    known = presence;
    seen = lastSeen;
    return changed;
}

void DirectProvider::EmitPresence(const std::string& userId) {
    UltraIMEvent event;
    event.type = UltraIMEventType::PresenceChange;
    event.providerId = providerId_;
    event.contactId = userId;
    event.conversationId = userId;
    event.presence = EffectivePresence(userId);
    event.lastSeenMs = EffectiveLastSeen(userId);
    Emit(event);
    if (event.presence == UltraIMPresence::Online) Wake();
}

// ============================================================================
// THE LOCAL NETWORK
// ============================================================================

bool DirectProvider::StartLan(std::string& error) {
    // A connection there is between two devices: this one proves its own
    // key and shows the ID's certificate for it - which a linked device has
    // from its ID's list, and the main device can write itself.
    LanSelf self;
    self.userId = identity_.userId;
    self.idKey = identity_.signPublic;
    self.device = &device_;
    self.cert = OwnCert();
    if (self.cert.empty() && identity_.IsValid()) self.cert = MakeDeviceCert(identity_, device_.signPublic);
    self.displayName = displayName_;
    if (!lan_.Start(self, true, timings_.lanDiscoveryMs, error)) return false;
    // Whom to connect to when they are seen: the contacts - and the owner,
    // for their other devices.
    std::set<std::string> wanted = {identity_.userId};
    for (const auto& c : store_.ListContacts(ContactState::Accepted)) wanted.insert(c.userId);
    lan_.SetWanted(wanted);
    return true;
}

bool DirectProvider::AcceptsLanDevice(const std::string& userId, const std::vector<uint8_t>& deviceKey) {
    // The certificate it showed says the ID signed for the device once. A
    // list that was followed says more: a device it took out stays out,
    // whatever it shows. (Nobody's list is followed for a stranger nearby.)
    const DeviceListState list = DevicesOf(userId);
    if (list.seq == 0 || list.Has(DeviceIdFor(deviceKey))) return true;
    // Linked a moment ago, perhaps: their list is read again for the next try.
    RefreshDevices(userId);
    return false;
}

void DirectProvider::OnLanPeerUp(const std::string& address, const std::vector<uint8_t>& key, const std::string& name) {
    const std::string peerId = UserOfAddress(address);
    if (peerId == identity_.userId) {
        // Another device of the owner's: a link with it can be set up now.
        // (Nobody is told that the owner is nearby.)
        RetryLinksOf(peerId);
        Wake();
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        lanKeys_[peerId] = {key, name};
    }
    // A contact's record learns its name if the relay never gave one.
    StoredContact contact;
    if (store_.GetContact(peerId, contact) && contact.displayName.empty() && !name.empty()) {
        contact.displayName = name;
        store_.UpsertContact(contact);
    }
    SendPrekeysNearby(address);
    RetryLinksOf(peerId);
    EmitPresence(peerId);
    UltraIMEvent event;
    event.type = UltraIMEventType::NearbyChange;
    event.providerId = providerId_;
    Emit(event);
}

void DirectProvider::OnLanFrame(const std::string& address, const JSONValue& frame) {
    // The connection is with one device of theirs - or with another of the owner's own.
    const std::string peerId = UserOfAddress(address);
    const bool own = peerId == identity_.userId;
    // A ChatCube nearby added us (TellLanContactAdded): the connection proved
    // its key, so it is known, with its chat
    if (frame["t"].GetString() == "contact") {
        if (own) return;
        // - as one who asks, unless the owner had let them in.
        const ContactState state = store_.GetContactState(peerId);
        if (state == ContactState::Blocked) return;
        if (state != ContactState::Accepted) StoreLanContact(peerId, false);
        NoteLetIn(peerId);
        if (state == ContactState::Accepted) SharePictureWith(peerId);
        return;
    }
    if (frame["t"].GetString() == "prekeys") {
        // The device at the other end, by its certificate - the connection
        // proved the ID's key, the certificate is that key's word for the
        // device's - and the keys to begin a session with it.
        const std::vector<uint8_t> deviceKey = FromBase64(frame["dk"].GetString());
        if (LearnDevice(peerId, deviceKey, frame["cert"].GetString()))
            sessions_.TakePrekeys(DeviceAddress(peerId, DeviceIdFor(deviceKey)), deviceKey, frame["b"]);
        Wake();
        return;
    }
    // A call, or a direct link, which tells our address: contacts only.
    // Signed like the relay's signals: the connection proved who it is, the
    // signature proves this message - and which device of theirs sent it.
    if (frame["t"].GetString() != "signal") return;
    TakeSignal(peerId, frame["fd"].GetString(), frame["td"].GetString(), frame["kind"].GetString(),
               frame["session"].GetString(), frame["d"].GetString(), frame["s"].GetString());
}

void DirectProvider::TakeSignal(const std::string& from, const std::string& fromDevice, const std::string& toDevice,
                                const std::string& kind, const std::string& session, const std::string& data,
                                const std::string& signature) {
    // From contacts alone - and the owner's own other devices: answering
    // anybody else would tell them our address. And for this device: the
    // relay hands a signal to every device of the person it is for.
    const bool own = from == identity_.userId;
    // Every device of a person is meant by a call's signals alone - the
    // invite, and that it is over or taken: a link is with the device named.
    const bool forMe = toDevice == GetDeviceId() ||
                       (toDevice == kEveryDevice && CallManager::IsCallSession(session));
    if ((!own && !IsAccepted(from)) || fromDevice.empty() || !forMe) return;
    const std::string address = DeviceAddress(from, fromDevice);
    const auto take = [this, from, fromDevice, toDevice, address, kind, session, data, signature]() {
        // Only a device on their list - one that was taken out is not, and
        // has no key here (nothing verifies with none; said outright all
        // the same) - and only with its own key.
        const std::vector<uint8_t> key = DeviceKeyOf(address);
        if (key.empty()) return;
        if (!Verify(key, SignalMessage(from, fromDevice, identity_.userId, toDevice, session, kind, data), signature))
            return;
        if (CallManager::IsCallSession(session)) {
            // A call is with the device that invites, or the first to answer.
            calls_.HandleSignal(from, kind, session, data, fromDevice);
            return;
        }
        links_.HandleSignal(address, kind, session, data);
    };
    FetchUser(from, [this, from, address, take](bool known) {
        if (!known) return;
        // A device not heard of yet - linked a moment ago: their list is
        // read again first. The owner's own list is another question than
        // a contact's (RefreshDevices answers at once for it): without it,
        // what a device of the owner's that is new here says - through a
        // relay that passes such signals (1.15) - would be dropped unheard.
        if (!DeviceKeyOf(address).empty()) take();
        else if (from == identity_.userId) ReadOwnDevicesThen(take);
        else RefreshDevices(from, take, true);
    });
}

void DirectProvider::RetryLinksOf(const std::string& userId) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::string theirs = userId + "/";
    for (auto it = linkFailedMs_.begin(); it != linkFailedMs_.end();)
        it = it->first.compare(0, theirs.size(), theirs) == 0 ? linkFailedMs_.erase(it) : std::next(it);
}

bool DirectProvider::MayTryLink(const std::string& address, int64_t nowMs, int64_t retryAfterMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = linkFailedMs_.find(address);
    return it == linkFailedMs_.end() || nowMs - it->second >= (retryAfterMs >= 0 ? retryAfterMs : timings_.linkRetryMs);
}

bool DirectProvider::MayLinkTo(const std::string& address) { return MayTryLink(address, NowMs()); }

void DirectProvider::TryOwnLinksAfresh() {
    const std::string own = identity_.userId + "/";
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = linkFailedMs_.begin(); it != linkFailedMs_.end();) {
        if (it->first.compare(0, own.size(), own) == 0) it = linkFailedMs_.erase(it);
        else ++it;
    }
}

bool DirectProvider::LinkWithOwnDevice(const std::string& address, int64_t nowMs, int64_t retryAfterMs) {
    if (DeviceOfAddress(address) == GetDeviceId()) return false;        // not with itself
    if (links_.Has(address)) return true;
    // Only a device on the owner's list: nothing is offered to one that was taken out.
    if (DeviceKeyOf(address).empty()) return false;
    const bool reachable = lan_.IsConnected(address) || (relayPassesOwnSignals_ && HasRelaySession());
    if (!reachable || !MayTryLink(address, nowMs, retryAfterMs)) return false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++linkAttempts_[address];
    }
    links_.Ensure(address);
    return true;
}

bool DirectProvider::AskLinkWithOwnDevice(const std::string& deviceId) {
    return LinkWithOwnDevice(DeviceAddress(identity_.userId, deviceId), NowMs());
}

void DirectProvider::CloseLinksOf(const std::string& userId) {
    for (const ListedDevice& device : DevicesOf(userId).devices) links_.Close(DeviceAddress(userId, device.id));
}

UltraIMConversation DirectProvider::StoreLanContact(const std::string& userId, bool accepted) {
    StoredContact contact;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = lanKeys_.find(userId);
        if (it == lanKeys_.end()) return {};
        contact.userId = userId;
        contact.publicKey = Base64(it->second.first);
        contact.displayName = it->second.second;
    }
    StoredContact existing;
    if (store_.GetContact(userId, existing) && !existing.displayName.empty()) contact.displayName = existing.displayName;
    contact.presence = UltraIMPresence::Online;
    store_.UpsertContact(contact);
    ForgetNames();
    if (!accepted) return MakeRequest(userId);
    AcceptLocally(userId);
    lan_.AddWanted(userId);
    return EnsureDirectConversation(userId);
}

void DirectProvider::TellLanContactAdded(const std::string& userId) {
    JSONValue frame = JSONValue::MakeObject();
    frame.Set("t", JSONValue("contact"));
    for (const std::string& address : lan_.ConnectedOf(userId)) lan_.Send(address, frame);
}

void DirectProvider::CompletePendingAdds(int64_t nowMs) {
    std::vector<PendingAdd> done, expired;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = pendingAdds_.begin(); it != pendingAdds_.end();) {
            if (lanKeys_.count(it->userId)) {
                done.push_back(*it);
                it = pendingAdds_.erase(it);
            } else if (nowMs > it->deadlineMs) {
                expired.push_back(*it);
                it = pendingAdds_.erase(it);
            } else {
                ++it;
            }
        }
    }
    for (auto& p : done) {
        p.onResult(UltraIMResult::Ok(), StoreLanContact(p.userId, true));
        TellLanContactAdded(p.userId);
    }
    for (auto& p : expired)
        p.onResult(UltraIMResult::Error(UltraIMResultCode::Timeout, "That ChatCube did not answer on this network"), {});
}

void DirectProvider::FetchNearbyContacts(UltraIMContactsCallback onResult) {
    std::vector<UltraIMContact> out;
    std::set<std::string> seen;
    auto add = [&](const std::string& id, const std::string& name) {
        const ContactState state = store_.GetContactState(id);
        if (id == identity_.userId || seen.count(id) || state == ContactState::Accepted ||
            state == ContactState::Blocked)
            return;
        seen.insert(id);
        UltraIMContact contact;
        contact.contactId = id;
        contact.providerId = providerId_;
        contact.displayName = name.empty() ? id.substr(0, 8) : name;
        contact.presence = UltraIMPresence::Online;
        out.push_back(contact);
    };
    std::vector<std::pair<std::string, std::string>> proven;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& entry : lanKeys_) proven.push_back({entry.first, entry.second.second});
    }
    for (const auto& p : proven) {
        if (lan_.IsUserConnected(p.first)) add(p.first, p.second);
    }
    for (const LanPeer& peer : lan_.Nearby()) add(peer.userId, peer.displayName);
    onResult(UltraIMResult::Ok(), out);
}

void DirectProvider::FetchUser(const std::string& userId, std::function<void(bool known)> onDone) {
    if (!KeyOf(userId).empty()) {
        onDone(true);
        return;
    }
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) {
        onDone(false);
        return;
    }
    relay->Request("GET", "/v1/users/" + userId, nullptr, [this, userId, onDone](const RelayResponse& r) {
        if (!r.Ok()) return onDone(false);
        StoredContact contact;
        contact.userId = r.body["user_id"].GetString();
        contact.displayName = r.body["display_name"].GetString();
        contact.publicKey = r.body["public_key"].GetString();
        // The relay serves keys; the id proves them.
        if (contact.userId != userId || UserIdFor(FromBase64(contact.publicKey)) != userId) return onDone(false);
        StoredContact existing;
        if (store_.GetContact(userId, existing)) contact.presence = existing.presence;
        store_.UpsertContact(contact);
        ForgetNames();
        onDone(true);
    });
}

UltraIMConversation DirectProvider::EnsureDirectConversation(const std::string& userId) {
    // A contact has the owner's picture once; someone who asks has not.
    SharePictureWith(userId);
    UltraIMConversation conversation;
    if (store_.GetConversation(userId, conversation)) {
        // Handed back to whoever asked (AddContact), not through Emit: with
        // the contact's picture, or the host's row for it loses its own.
        FillPictures(conversation);
        return conversation;
    }
    store_.UpsertConversation(NewDirectConversation(userId));
    return TellOfNewConversation(userId);
}

UltraIMConversation DirectProvider::NewDirectConversation(const std::string& userId) {
    UltraIMConversation conversation;
    conversation.conversationId = userId;
    conversation.providerId = providerId_;
    conversation.title = NameFor(userId);
    conversation.directContactId = userId;
    conversation.memberIds = {identity_.userId, userId};
    return conversation;
}

UltraIMConversation DirectProvider::TellOfNewConversation(const std::string& userId) {
    UltraIMConversation conversation;
    store_.GetConversation(userId, conversation);
    conversation.presence = EffectivePresence(userId);
    conversation.lastSeenMs = EffectiveLastSeen(userId);
    UltraIMEvent event;
    event.type = UltraIMEventType::ConversationUpdate;
    event.providerId = providerId_;
    event.conversationId = userId;
    event.conversation = conversation;
    Emit(event);
    FillPictures(conversation);
    return conversation;
}

void DirectProvider::FetchConversations(UltraIMConversationsCallback onResult) {
    std::vector<UltraIMConversation> list = store_.ListConversations();
    for (auto& c : list) {
        if (!c.isGroup && !c.directContactId.empty()) {
            c.presence = EffectivePresence(c.directContactId);
            c.lastSeenMs = EffectiveLastSeen(c.directContactId);
        }
        if (c.isGroup) FillGroupDetails(c);
        FillPictures(c);
    }
    onResult(UltraIMResult::Ok(), list);
}

void DirectProvider::FetchMessages(const std::string& conversationId, const std::string& beforeMessageId, int limit,
                                   UltraIMMessagesCallback onResult) {
    std::vector<UltraIMMessage> messages = store_.Messages(conversationId, beforeMessageId, limit);
    for (UltraIMMessage& m : messages) {
        FillReply(m);
        FillPictures(m);
    }
    onResult(UltraIMResult::Ok(), messages);
}

// The history is all on this device, in the store: one conversation or all.
void DirectProvider::SearchMessages(const UltraIMMessageSearch& search, UltraIMSearchCallback onResult) {
    UltraIMConversation conversation;
    if (!search.conversationId.empty() && !store_.GetConversation(search.conversationId, conversation)) {
        onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "No such conversation"), UltraIMSearchPage());
        return;
    }
    UltraIMSearchPage page = store_.Search(search);
    for (UltraIMMessage& m : page.messages) {
        FillReply(m);
        FillPictures(m);
    }
    onResult(UltraIMResult::Ok(), page);
}

void DirectProvider::FetchContacts(UltraIMContactsCallback onResult) {
    std::vector<UltraIMContact> out;
    for (const auto& c : store_.ListContacts(ContactState::Accepted)) {
        UltraIMContact contact;
        contact.contactId = c.userId;
        contact.providerId = providerId_;
        contact.displayName = NameFor(c.userId);
        contact.presence = EffectivePresence(c.userId);
        contact.lastSeenMs = EffectiveLastSeen(c.userId);
        contact.avatarPath = PictureOf(c.userId);
        out.push_back(contact);
    }
    onResult(UltraIMResult::Ok(), out);
}

void DirectProvider::FetchSharedCredentials(const std::string& forProviderId,
                                            UltraIMSharedCredentialsCallback onResult) {
    if (forProviderId != "telegram") {
        onResult(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                      "The relay keeps no credentials for '" + forProviderId + "'"),
                 UltraIMCredentials());
        return;
    }
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) {
        onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected,
                                      "Not signed in to a relay - the Telegram keys come from it"),
                 UltraIMCredentials());
        return;
    }
    relay->Request("GET", "/v1/telegram-credentials", nullptr, [onResult](const RelayResponse& r) {
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), UltraIMCredentials());
        UltraIMCredentials credentials;
        credentials.loginType = UltraIMLoginType::PhoneOTP;
        credentials.apiId = std::to_string(r.body["api_id"].GetInteger(0));
        credentials.apiHash = r.body["api_hash"].GetString();
        if (credentials.apiId == "0" || credentials.apiHash.empty()) {
            return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound,
                                                 "The relay keeps no Telegram application keys"),
                            UltraIMCredentials());
        }
        onResult(UltraIMResult::Ok(), credentials);
    });
}

void DirectProvider::AddContact(const std::string& address, UltraIMConversationCallback onResult) {
    const std::string userId = NormalizeUserId(address);
    if (userId.empty()) {
        onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                      "A ChatCube id is 32 hexadecimal characters"), {});
        return;
    }
    if (state_ != UltraIMConnectionState::Connected) {
        onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in"), {});
        return;
    }
    if (const UltraIMResult chats = MayChat(); !chats) return onResult(chats, {});
    std::shared_ptr<RelayClient> relay = Relay();
    // On the local network and proven: no server needed. (The relay, when
    // there is one, still learns the contact for presence.)
    bool proven = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        proven = lanKeys_.count(userId) > 0;
    }
    if (proven) {
        if (relay) relay->Request("PUT", "/v1/contacts/" + userId, nullptr, [](const RelayResponse&) {});
        onResult(UltraIMResult::Ok(), StoreLanContact(userId, true));
        TellLanContactAdded(userId);
        return;
    }
    // Seen nearby but not connected yet: connect, and finish once its
    // handshake proves the key (CompletePendingAdds).
    if (lanOn_ && (!relay || !relay->IsSocketOpen())) {
        bool nearby = false;
        for (const LanPeer& peer : lan_.Nearby()) nearby = nearby || peer.userId == userId;
        if (!nearby && !relay) {
            onResult(UltraIMResult::Error(UltraIMResultCode::NotFound,
                                          "That ChatCube is not on this network (no relay server is set)"), {});
            return;
        }
        if (nearby) {
            lan_.AddWanted(userId);
            std::lock_guard<std::mutex> lock(mutex_);
            pendingAdds_.push_back({userId, onResult, NowMs() + timings_.lanAddTimeoutMs});
            return;
        }
    }
    const uint64_t asked = LetInNews(), presenceAsked = PresenceNews();
    relay->Request("PUT", "/v1/contacts/" + userId, nullptr,
                   [this, userId, onResult, asked, presenceAsked](const RelayResponse& r) {
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        StoredContact contact;
        contact.userId = r.body["user_id"].GetString();
        contact.displayName = r.body["display_name"].GetString();
        contact.publicKey = r.body["public_key"].GetString();
        contact.presence = PresenceFrom(r.body["presence"].GetString());
        if (contact.userId != userId || UserIdFor(FromBase64(contact.publicKey)) != userId)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 "The relay returned a key that does not match the id"), {});
        store_.UpsertContact(contact);
        ForgetNames();
        const bool theyDid = r.body["accepted_you"].GetBoolean(true);               // a relay before 1.8 does not say
        TakeLetIn(userId, theyDid, asked);
        AcceptLocally(userId);
        TellOwnDevicesAccepted(userId);
        TakePresence(userId, r.body["presence"].GetString(), r.body, presenceAsked);
        if (lanOn_) lan_.AddWanted(userId);
        if (!theyDid && LetInSince(userId, asked)) {
            // They added the owner at the same moment, and the news of it was
            // here before this answer: what OnContactAccepted does with it,
            // and whether they are online asked again.
            TellRelayAccepted(userId);
            RefreshDevices(userId, nullptr, true);
        }
        onResult(UltraIMResult::Ok(), EnsureDirectConversation(userId));
    });
}

// ============================================================================
// INCOMING
// ============================================================================

void DirectProvider::FetchQueue() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return;
    relay->Request("GET", "/v1/messages?since=0", nullptr, [this](const RelayResponse& r) {
        if (!r.Ok()) return;
        for (const auto& m : r.body["messages"].GetElements())
            ProcessEnvelope(m["envelope"].GetString(), m["id"].GetInteger(0), false);
    });
}

void DirectProvider::OnFrame(const JSONValue& frame) {
    const std::string type = frame["type"].GetString();
    if (type == "hello" || type == "profile.update") {
        // Relay 1.20 says with each connection whether the ID may chat, and
        // the moment that changes: the e-mailed link was opened somewhere.
        NoteWaitsForEmail(frame["waits_for_email"].GetBoolean(false));
    } else if (type == "message.new") {
        const JSONValue& m = frame["message"];
        ProcessEnvelope(m["envelope"].GetString(), m["id"].GetInteger(0), false);
    } else if (type == "presence") {
        const std::string from = frame["from"].GetString();
        const UltraIMPresence presence = PresenceFrom(frame["status"].GetString());
        NotePresence(from, frame["status"].GetString(), frame);
        UltraIMEvent event;
        event.type = UltraIMEventType::PresenceChange;
        event.providerId = providerId_;
        event.contactId = from;
        event.conversationId = from;
        event.presence = presence;
        event.lastSeenMs = EffectiveLastSeen(from);
        Emit(event);
        if (presence == UltraIMPresence::Online) {
            // Back online: what waits for keys of theirs asks for them anew -
            // a device publishes its own when it signs in.
            {
                std::lock_guard<std::mutex> lock(mutex_);
                prekeyAsks_.erase(from);
            }
            RetryLinksOf(from);
            Wake();
        }
    } else if (type == "signal") {
        const JSONValue& payload = frame["payload"];
        TakeSignal(frame["from"].GetString(), payload["fd"].GetString(), payload["td"].GetString(),
                   frame["kind"].GetString(), frame["session"].GetString(), payload["d"].GetString(),
                   payload["s"].GetString());
    } else if (type == "signal.undeliverable") {
        const std::string session = frame["session"].GetString();
        if (CallManager::IsCallSession(session)) calls_.HandleUndeliverable(frame["to"].GetString(), session);
        // A link with another of the owner's devices, and none of them is
        // connected: given up now, so that what waits for it (the history)
        // says so, or turns to another way, at once.
        else if (frame["to"].GetString() == identity_.userId) links_.GiveUp(session);
    } else if (type == "typing") {
        const std::string from = frame["from"].GetString();
        const std::string conversation = frame["conversation"].GetString();
        if (IsGroupId(conversation) ? !IsMemberOf(conversation, from) : !IsAccepted(from)) return;
        UltraIMEvent event;
        event.type = UltraIMEventType::TypingChange;
        event.providerId = providerId_;
        event.contactId = from;
        event.conversationId = IsGroupId(conversation) ? conversation : from;
        event.isTyping = frame["typing"].GetBoolean(false);
        Emit(event);
    } else if (type == "group.update") {
        UpsertGroup(frame["group"]);
    } else if (type == "devices.update") {
        // Somebody's list of devices changed: the owner's own, or one this
        // device seals for.
        const std::string user = frame["user_id"].GetString();
        if (notTold_) return;
        // Who of them is skipped just now - logged out by their owner - is
        // in the frame itself (relay 1.13): that changes without the list.
        NoteSkipped(user, frame["skip"]);
        if (user == identity_.userId) TendOwnDevices();
        else if (frame["seq"].GetInteger(0) > DevicesOf(user).seq) RefreshDevices(user, nullptr, true);
    } else if (type == "device.logged_out") {
        // One of the owner's devices was logged out from another: said on
        // every device that is left (the list that follows says which).
        TellDevices();
    } else if (type == "recovery.waiting" || type == "recovery.stopped" || type == "recovery.done") {
        // A recovery of this ID by its phone number was confirmed and waits
        // to be handed over, was stopped, or is done (relay 1.19): the
        // profile says which (recoveryWaitingUntil), and the owner is told.
        UltraIMEvent event;
        event.type = UltraIMEventType::ProfileChange;
        event.providerId = providerId_;
        Emit(event);
    } else if (type == "contact.added") {
        OnContactAdded(frame["contact"]);
    } else if (type == "contact.accepted") {
        OnContactAccepted(frame["contact"]);
    }
}

void DirectProvider::OnLinkMessage(const std::string& peerAddress, const std::string& text) {
    UltraCanvas::JSONParseResult parsed;
    JSONValue frame = UltraCanvas::JSON::Parse(text, &parsed);
    if (!parsed.success) return;
    // The link is with one device of theirs.
    const std::string peerId = UserOfAddress(peerAddress), peerDevice = DeviceOfAddress(peerAddress);
    const bool own = peerId == identity_.userId;        // another device of the owner's
    if (!own && !IsAccepted(peerId)) return;
    const std::string t = frame["t"].GetString();
    if (t == "env") {
        const JSONValue& env = frame["env"];
        // A channel speaks only for its peer - the person, and that device of theirs.
        if (env["from"].GetString() != peerId || env["fd"].GetString() != peerDevice) return;
        // Not read: not acknowledged - it is sent again, in the session we
        // ask for it in.
        if (!ProcessEnvelope(UltraCanvas::JSON::Serialize(env), 0, true)) return;
        JSONValue ack = JSONValue::MakeObject();
        ack.Set("t", JSONValue("ack"));
        ack.Set("id", JSONValue(env["id"].GetString()));
        // How far the list of the owner's devices is: whoever wrote by an
        // older one sends it to those they did not know of (NoteLeftBy).
        ack.Set("devices", JSONValue(static_cast<int64_t>(GetOwnDevices().seq)));
        links_.Send(peerAddress, UltraCanvas::JSON::Serialize(ack));
    } else if (t == "ack") {
        // From the device the link reaches: its copy has arrived.
        const std::string id = frame["id"].GetString();
        NoteLeftBy(id, peerId, frame["devices"].GetInteger(-1), DevicesOf(peerId).mainDevice == peerDevice);
        store_.RemoveOutbox(id, peerAddress);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            attempts_.erase(AttemptKey(id, peerAddress));
        }
        NotePartLeft(id);
        NotePictureLeft(id, peerId);
        // (From the owner's own device this marks nothing: there is no chat with oneself.)
        MarkDelivered(peerId, id, UltraIMDeliveryStatus::Delivered);
    } else if (t == "typing") {
        UltraIMEvent event;
        event.type = UltraIMEventType::TypingChange;
        event.providerId = providerId_;
        event.contactId = peerId;
        event.conversationId = peerId;
        event.isTyping = frame["on"].GetBoolean(false);
        Emit(event);
    }
}

bool DirectProvider::ProcessEnvelope(const std::string& envelopeJson, int64_t relayId, bool overLink,
                                     bool groupRead, bool devicesRead) {
    auto acknowledge = [this, relayId]() {
        std::shared_ptr<RelayClient> relay = Relay();
        if (relayId <= 0 || !relay) return;
        JSONValue body = JSONValue::MakeObject();
        JSONValue ids = JSONValue::MakeArray();
        ids.Append(JSONValue(static_cast<int64_t>(relayId)));
        body.Set("ids", ids);
        relay->Request("POST", "/v1/messages/ack", &body, [](const RelayResponse&) {});
    };

    Envelope envelope;
    if (!Envelope::FromJson(envelopeJson, envelope) || envelope.to != identity_.userId) {
        acknowledge();          // not for us or not an envelope: drop it from the queue
        return true;
    }
    // From another device of the owner's: what they wrote there (HandleOwnBody).
    const bool own = envelope.from == identity_.userId;
    if (!own && store_.GetContactState(envelope.from) == ContactState::Blocked) {
        // Someone blocked - in a group they share with us they are still heard.
        if (!IsGroupId(envelope.conversation)) {
            acknowledge();
            return true;
        }
    }
    const std::vector<uint8_t> key = own ? identity_.signPublic : KeyOf(envelope.from);
    if (key.empty()) {
        FetchUser(envelope.from, [this, envelopeJson, relayId, overLink, groupRead, devicesRead,
                                  acknowledge](bool known) {
            if (known) ProcessEnvelope(envelopeJson, relayId, overLink, groupRead, devicesRead);
            else acknowledge();
        });
        return true;
    }
    // Sealed before there were devices (or with the two IDs' one key, before
    // there were sessions): nothing here opens that any more. Somebody we
    // answer is asked for it again, and seals it for this device then.
    if (envelope.version != 2 || envelope.toDevice.empty() || envelope.fromDevice.empty()) {
        if (!own && IsHeard(envelope.from)) {
            NoteUnreadable(envelope, relayId);
            return false;
        }
        acknowledge();
        return true;
    }
    // For another device of the owner's: not this one's to read.
    if (envelope.toDevice != GetDeviceId()) {
        acknowledge();
        return true;
    }
    // The device it comes from has to be one of its sender's - by their
    // list, read again once when it does not name it: the message may have
    // been faster than the news of a new device.
    const std::vector<uint8_t> deviceKey = DeviceKeyOf(DeviceAddress(envelope.from, envelope.fromDevice));
    if (deviceKey.empty() && own) {
        // A device of the owner's that the list here does not name - yet:
        // the copy stays at the relay, and is fetched again once the list
        // was read. A device the ID did not sign for is not on it then either.
        if (devicesRead || !Relay()) {
            acknowledge();
            return true;
        }
        queueAfterDevices_ = true;
        TendOwnDevices();
        return false;
    }
    if (deviceKey.empty()) {
        if (devicesRead || !Relay()) {
            acknowledge();
            return true;
        }
        RefreshDevices(envelope.from, [this, envelopeJson, relayId, overLink, groupRead]() {
            ProcessEnvelope(envelopeJson, relayId, overLink, groupRead, true);
        }, true);
        return true;
    }
    // A group not here yet, or a member who is not on our list of it: the
    // message was faster than the news of it. The group is read again, once;
    // whoever is not in it then is not heard.
    if (IsGroupId(envelope.conversation) && !IsMemberOf(envelope.conversation, envelope.from)) {
        if (groupRead) {
            acknowledge();
            return true;
        }
        RefreshGroup(envelope.conversation, [this, envelopeJson, relayId, overLink, devicesRead](bool answered) {
            // Out of reach: the relay keeps the message for the next time.
            if (answered) ProcessEnvelope(envelopeJson, relayId, overLink, true, devicesRead);
        });
        return true;
    }
    std::string bodyText;
    const Sessions::Opened opened =
        sessions_.Open(device_, identity_.userId, deviceKey, envelope, NowMs(), bodyText);
    if (opened == Sessions::Opened::No && (own || IsHeard(envelope.from))) {
        NoteUnreadable(envelope, relayId);
        return false;
    }
    if (opened != Sessions::Opened::Yes) {
        acknowledge();
        return true;
    }
    UltraCanvas::JSONParseResult parsed;
    JSONValue body = UltraCanvas::JSON::Parse(bodyText, &parsed);
    if (parsed.success && body.IsObject()) HandleBody(envelope, body);
    sessions_.Done(envelope);
    acknowledge();
    return true;
}

void DirectProvider::HandleBody(const Envelope& envelope, const JSONValue& body) {
    const std::string type = body["type"].GetString();
    const bool inGroup = IsGroupId(envelope.conversation);
    // Between the two ChatCubes; a group's members need not be contacts.
    if (type == "resend") {
        HandleResend(envelope, body);
        return;
    }
    // From another device of the owner's: unwrapped, and back here as what
    // the owner wrote (envelope.ownCopy).
    const bool own = envelope.ownCopy;
    if (envelope.from == identity_.userId && !own) {
        HandleOwnBody(envelope, body);
        return;
    }
    // Someone the owner has not let in, or a group they were put into by one.
    if (!own && IsRequest(envelope)) {
        HandleRequestBody(envelope, body);
        return;
    }
    // What they write says which picture of theirs is current ("pv").
    if (!own && IsAccepted(envelope.from)) CheckContactPicture(envelope.from, body["pv"].GetString());
    if (inGroup && !own) CheckRosterOf(envelope, body);
    // Whom the owner let in on that device is let in on this one.
    if (own && type == "accept") {
        if (inGroup) return;
        const std::string peer = ChatOf(envelope);
        FetchUser(peer, [this, peer](bool known) {
            if (!known) return;
            AcceptLocally(peer);
            EnsureDirectConversation(peer);
            EmitConversation(peer);
        });
        return;
    }
    // Of what the owner wrote elsewhere: the words, the files, and what was
    // changed or taken back.
    if (own && type != "text" && type != "file" && type != "chunk" && type != "edit" && type != "delete") return;
    if (type == "receipt") {
        if (inGroup) return;
        const UltraIMDeliveryStatus status = body["status"].GetString() == "read"
                                                 ? UltraIMDeliveryStatus::Read
                                                 : UltraIMDeliveryStatus::Delivered;
        for (const auto& id : body["ids"].GetElements()) {
            // Kept until now, should this device of theirs need it again.
            store_.ConfirmOutbox(id.GetString(), DeviceAddress(envelope.from, envelope.fromDevice));
            // What the owner wrote on another device can be confirmed here
            // before its copy has arrived: remembered until it does.
            UltraIMMessage known;
            if (!store_.FindMessage(envelope.from, id.GetString(), known)) {
                std::lock_guard<std::mutex> lock(mutex_);
                if (earlyReceipts_.size() >= kMostEarlyReceipts) earlyReceipts_.clear();
                UltraIMDeliveryStatus& kept = earlyReceipts_[AttemptKey(id.GetString(), envelope.from)];
                if (status == UltraIMDeliveryStatus::Read || kept != UltraIMDeliveryStatus::Read) kept = status;
                continue;
            }
            MarkDelivered(envelope.from, id.GetString(), status);
        }
        return;
    }
    // A file in a storage comes as a text that ChatCubes from before 0.9.0 can show.
    if (type == "text" && body["cloud_file"].IsObject() && HandleStoredFileBody(envelope, body["cloud_file"])) return;
    if (type == "chunk") {
        HandleChunkBody(envelope, body);
        return;
    }
    if (type == "file") {
        HandleFileBody(envelope, body);
        return;
    }
    if (type == "delete") {
        HandleDeleteBody(envelope, body);
        return;
    }
    if (type == "edit") {
        HandleEditBody(envelope, body);
        return;
    }
    if (type == "picture") {
        if (!inGroup) HandlePictureBody(envelope, body);
        return;
    }
    if (type == "picture-request") {
        if (!inGroup) HandlePictureRequest(envelope);
        return;
    }
    if (type != "text") return;

    // Deleted before: a copy that comes once more opens no chat again.
    if (IsDeletedBeforeArrival(envelope)) return;
    const bool group = inGroup;
    UltraIMConversation conversation;
    if (group) {
        if (!store_.GetConversation(envelope.conversation, conversation)) return;
    } else {
        conversation = EnsureDirectConversation(ChatOf(envelope));
    }

    UltraIMMessage message;
    message.providerId = providerId_;
    message.conversationId = conversation.conversationId;
    message.clientMessageId = envelope.id;
    message.messageId = envelope.id;
    message.senderId = envelope.from;
    message.senderName = own ? displayName_ : NameFor(envelope.from, body["sender_name"].GetString());
    message.timestampMs = envelope.timestampMs;
    message.type = UltraIMMessageType::Text;
    message.text = body["text"].GetString();
    message.replyTo.messageId = body["reply_to"].GetString();
    // The owner's own, written on another device: it left there.
    message.deliveryStatus = own ? UltraIMDeliveryStatus::Sent : UltraIMDeliveryStatus::Delivered;
    message.isOwn = own;
    if (!store_.AddMessage(message)) return;    // seen already (it came by two paths)
    if (own) ApplyEarlyReceipt(message);
    FillReply(message);

    UltraIMEvent received;
    received.type = UltraIMEventType::MessageReceive;
    received.providerId = providerId_;
    received.conversationId = conversation.conversationId;
    received.contactId = envelope.from;
    received.message = message;
    Emit(received);

    UltraIMEvent updated;
    updated.type = UltraIMEventType::ConversationUpdate;
    updated.providerId = providerId_;
    updated.conversationId = conversation.conversationId;
    store_.GetConversation(conversation.conversationId, updated.conversation);
    FillGroupDetails(updated.conversation);   // a group's owner and names, which the store does not keep
    Emit(updated);

    if (!group && !own) SendReceipt(envelope.from, {envelope.id}, "delivered");
}

// ============================================================================
// THE OWNER'S OTHER DEVICES
// What the owner writes on one device is theirs on all of them. Each message
// goes to the owner's other devices as it goes to everybody else - sealed,
// one copy for each device - with its body wrapped: who it was for is not
// what the envelope says (that names the owner, on both ends), so the
// wrapping does.
// ============================================================================

std::vector<std::string> DirectProvider::OwnOtherDevices() {
    std::vector<std::string> out;
    const std::string mine = GetDeviceId();
    for (const ListedDevice& device : GetOwnDevices().devices) {
        if (device.id != mine && !IsSkipped(identity_.userId, device.id))
            out.push_back(DeviceAddress(identity_.userId, device.id));
    }
    return out;
}

bool DirectProvider::HasOwnOthers() {
    return addingDevice_ || !SkippedAddressesOf(identity_.userId).empty() || !OwnOtherDevices().empty();
}

std::string DirectProvider::OwnCopyOf(const std::string& peer, const std::string& bodyJson) {
    UltraCanvas::JSONParseResult parsed;
    JSONValue wrapped = JSONValue::MakeObject();
    wrapped.Set("type", JSONValue("own"));
    wrapped.Set("peer", JSONValue(peer));
    wrapped.Set("body", UltraCanvas::JSON::Parse(bodyJson, &parsed));
    return parsed.success ? UltraCanvas::JSON::Serialize(wrapped) : std::string();
}

void DirectProvider::QueueOwnCopies(const std::string& conversation, const std::string& peer,
                                    const std::string& clientId, const std::string& bodyJson, int64_t timestampMs) {
    if (!HasOwnOthers()) return;
    const std::string wrapped = OwnCopyOf(peer, bodyJson);
    if (!wrapped.empty()) QueueForOwnDevices(conversation, clientId, wrapped, timestampMs);
}

void DirectProvider::QueueForOwnDevices(const std::string& conversation, const std::string& clientId,
                                        const std::string& bodyJson, int64_t timestampMs) {
    // (First who is skipped, then who is not: one the relay says is back in
    // between is among both - and gets the second copy, which takes the
    // first one's place - never among neither. How far the list is even
    // before that: a device that comes on it in between gets a second copy
    // rather than none.)
    const bool adding = addingDevice_;
    const int64_t listSeq = GetOwnDevices().seq;
    HoldBack(conversation, SkippedAddressesOf(identity_.userId), clientId, bodyJson, timestampMs, listSeq);
    const std::vector<std::string> others = OwnOtherDevices();
    if (adding && others.empty()) {
        // The first other device is being linked here right now, and may be
        // on the list at the relay already: it gets this too, once the list
        // here says so. (With others there is a copy to say it: NoteLeftBy.)
        OutboxEntry note;
        note.clientId = clientId;
        note.conversation = conversation;
        note.recipient = identity_.userId;
        note.body = bodyJson;
        note.timestampMs = timestampMs;
        note.withheld = true;
        note.listSeq = listSeq;
        note.listUpTo = listSeq + 1;
        if (IsKeptUntilArrived(note)) {
            store_.AddOutbox(note);
            std::lock_guard<std::mutex> lock(devicesMutex_);
            withheldAsks_[identity_.userId].wanted = true;
        }
    }
    if (!others.empty()) QueueBody(conversation, others, clientId, bodyJson, timestampMs, true, listSeq);
    else Wake();
}

// The owner's own message, just here from another of their devices: the
// other person's ChatCube may have confirmed it to this device already.
void DirectProvider::ApplyEarlyReceipt(UltraIMMessage& message) {
    UltraIMDeliveryStatus status = UltraIMDeliveryStatus::Sent;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = earlyReceipts_.find(AttemptKey(message.clientMessageId, message.conversationId));
        if (it == earlyReceipts_.end()) return;
        status = it->second;
        earlyReceipts_.erase(it);
    }
    if (store_.UpdateStatus(message.conversationId, message.clientMessageId, status)) message.deliveryStatus = status;
}

std::string DirectProvider::ChatOf(const Envelope& envelope) const {
    if (IsGroupId(envelope.conversation)) return envelope.conversation;
    return envelope.ownCopy ? envelope.ownPeer : envelope.from;
}

void DirectProvider::HandleOwnBody(const Envelope& envelope, const JSONValue& body) {
    const std::string type = body["type"].GetString();
    const std::string sender = DeviceAddress(envelope.from, envelope.fromDevice);
    if (type == "own-receipt") {
        // That device has what was kept for it, should it have needed it again.
        for (const auto& id : body["ids"].GetElements()) store_.ConfirmOutbox(id.GetString(), sender);
        return;
    }
    // The spare key, between the main device and the one that keeps it.
    if (HandleSpareBody(envelope, body)) return;
    // The history, asked for and given (DirectOwnHistory.cpp). Nothing of it
    // is confirmed or kept to be sent again: what got lost is asked for again.
    if (type == "history-request") {
        HandleHistoryRequest(envelope, body);
        return;
    }
    if (type == "history") {
        HandleHistoryAnswer(envelope, body);
        return;
    }
    if (type == "history-wait") {
        HandleHistoryWait(envelope, body);
        return;
    }
    // A file of an earlier message, asked for and given (DirectOwnFiles.cpp).
    if (type == "file-request") {
        HandleFileRequest(envelope, body);
        return;
    }
    if (type == "file-part") {
        HandleFilePart(envelope, body);
        return;
    }
    // What the owner did there: read a chat, deleted something for
    // themselves, blocked somebody (DirectOwnState.cpp).
    if (type == "state") {
        HandleStateBody(envelope, body);
        ConfirmOwnBody(envelope);
        return;
    }
    if (type != "own" || !body["body"].IsObject()) return;
    Envelope inner = envelope;
    inner.ownCopy = true;
    inner.ownPeer = NormalizeUserId(body["peer"].GetString());
    const bool group = IsGroupId(envelope.conversation);
    // A chat with somebody: not with nobody, and not with oneself.
    if (!group && (inner.ownPeer.empty() || inner.ownPeer == identity_.userId)) return;
    if (body["via"].GetString() == "main") {
        // What somebody who is not let in yet wrote: it reached the main
        // device alone, which passes it on (HandleRequestBody). From the
        // main device, a text, of one person - and then it is theirs, not
        // the owner's: handled as if it had come from them.
        const std::string peer = inner.ownPeer;
        if (group || body["body"]["type"].GetString() != "text" ||
            envelope.fromDevice != GetOwnDevices().mainDevice)
            return;
        Envelope theirs = envelope;
        theirs.from = peer;
        const JSONValue said = body["body"];
        FetchUser(peer, [this, theirs, said](bool known) {
            if (known) HandleBody(theirs, said);
        });
    } else {
        // Somebody this device has not heard of yet - added on the other one
        // a moment ago: the relay's list of contacts has them.
        if (!group && !IsAccepted(inner.ownPeer)) RefreshContacts();
        HandleBody(inner, body["body"]);
    }
    // Confirmed, as a message is - a file's parts are not (they are cut again).
    if (envelope.id.rfind("c-", 0) != 0) ConfirmOwnBody(envelope);
}

void DirectProvider::ConfirmOwnBody(const Envelope& envelope) {
    JSONValue receipt = JSONValue::MakeObject();
    receipt.Set("type", JSONValue("own-receipt"));
    JSONValue ids = JSONValue::MakeArray();
    ids.Append(JSONValue(envelope.id));
    receipt.Set("ids", ids);
    QueueBody(kDirectConversation, {DeviceAddress(envelope.from, envelope.fromDevice)},
              "o-" + UltraIM_NewClientMessageId(), UltraCanvas::JSON::Serialize(receipt), NowMs());
}

// ============================================================================
// FILES
// A picture, a video or a file goes out as one "file" body - the message
// with the file's name, size, kind and preview picture - followed by its
// bytes in "chunk" bodies, each a sealed envelope of its own on the same
// path as a text (the link, else the relay's queue). The other side keeps
// the parts until all are here, then puts the file together.
// ============================================================================

namespace {

constexpr size_t kChunkBytes = kFilePartBytes;     // raw bytes per part: base64 and sealed, under the relay's 64 KiB
constexpr int64_t kMaxFileBytes = kMaxFileInPartsBytes;
constexpr size_t kMaxPreviewBytes = 24 * 1024;     // a preview picture that still fits the file body
constexpr int kPreviewSide = 320;
constexpr int kMaxParts = static_cast<int>(kMaxFileBytes / static_cast<int64_t>(kChunkBytes));
constexpr int kMaxOrphanParts = kMaxParts;         // from one person, for files whose message is not here

// A file is its sender's: the same id from someone else is another file.
std::string FileKey(const std::string& sender, const std::string& fileId) {
    return sender + "/" + fileId;
}

std::string Sha256Of(const std::vector<uint8_t>& bytes) {
    std::vector<uint8_t> digest;
    if (!UltraCrypt_Hash(UltraCryptHashAlgorithm::SHA256, bytes.data(), bytes.size(), digest)) return std::string();
    return UltraCrypt_ToHex(digest);
}

// One part's body.
std::string ChunkBody(const std::string& fileId, int seq, int parts, const std::vector<uint8_t>& bytes) {
    JSONValue chunk = JSONValue::MakeObject();
    chunk.Set("type", JSONValue("chunk"));
    chunk.Set("file", JSONValue(fileId));
    chunk.Set("seq", JSONValue(static_cast<int64_t>(seq)));
    chunk.Set("parts", JSONValue(static_cast<int64_t>(parts)));
    chunk.Set("data", JSONValue(Base64(bytes)));
    return UltraCanvas::JSON::Serialize(chunk);
}

int ChunkCount(int64_t size) { return FilePartCount(size); }

bool ReadWholeFile(const std::string& path, std::vector<uint8_t>& out) {
    std::FILE* f = UltraCanvas::OpenFileUtf8(path, "rb");
    if (!f) return false;
    out.clear();
    uint8_t buffer[65536];
    size_t n = 0;
    while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) out.insert(out.end(), buffer, buffer + n);
    const bool ok = !std::ferror(f);
    std::fclose(f);
    return ok;
}

bool WriteWholeFile(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::FILE* f = UltraCanvas::OpenFileUtf8(path, "wb");
    if (!f) return false;
    MakePrivate(path);
    const bool ok = bytes.empty() || std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    return (std::fclose(f) == 0) && ok;
}

std::string LowerExtension(const std::string& name) {
    const size_t dot = name.find_last_of('.');
    if (dot == std::string::npos || dot + 1 >= name.size() || name.find('/', dot) != std::string::npos) return std::string();
    std::string ext = name.substr(dot);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

std::string MimeFor(const std::string& path) {
    static const std::pair<const char*, const char*> kTypes[] = {
        {".jpg", "image/jpeg"}, {".jpeg", "image/jpeg"}, {".png", "image/png"},   {".gif", "image/gif"},
        {".webp", "image/webp"}, {".bmp", "image/bmp"},  {".heic", "image/heic"},
        {".svg", "image/svg+xml"}, {".svgz", "image/svg+xml"},
        {".mp4", "video/mp4"},  {".m4v", "video/mp4"},   {".mov", "video/quicktime"}, {".webm", "video/webm"},
        {".mkv", "video/x-matroska"}, {".avi", "video/x-msvideo"},
        {".mp3", "audio/mpeg"}, {".ogg", "audio/ogg"},   {".opus", "audio/ogg"},   {".wav", "audio/wav"},
        {".pdf", "application/pdf"}, {".txt", "text/plain"}, {".zip", "application/zip"},
    };
    const std::string ext = LowerExtension(path);
    for (const auto& entry : kTypes) {
        if (ext == entry.first) return entry.second;
    }
    return "application/octet-stream";
}

const char* KindOf(UltraIMMessageType type) {
    switch (type) {
        case UltraIMMessageType::Image: return "image";
        case UltraIMMessageType::Video: return "video";
        case UltraIMMessageType::Audio: return "audio";
        default: return "file";
    }
}

UltraIMMessageType TypeOfKind(const std::string& kind) {
    if (kind == "image") return UltraIMMessageType::Image;
    if (kind == "video") return UltraIMMessageType::Video;
    if (kind == "audio") return UltraIMMessageType::Audio;
    return UltraIMMessageType::File;
}

} // namespace

// The preview pictures of the messages that come from another of the
// owner's devices (DirectOwnHistory.cpp): where a file's preview is kept.
std::string DirectProvider::ReadHistoryPreview(const std::string& path) const {
    if (path.empty()) return std::string();
    std::error_code ec;
    const auto size = std::filesystem::file_size(UltraCanvas::PathFromUtf8(path), ec);
    if (ec || size == 0 || size > kHistoryPreviewLimit) return std::string();
    std::vector<uint8_t> bytes;
    if (!ReadWholeFile(path, bytes)) return std::string();
    return std::string(bytes.begin(), bytes.end());
}

std::string DirectProvider::KeepHistoryPreview(const std::string& sender, const std::string& fileId,
                                               const std::string& bytes) const {
    // (Who sent it and the file's id are what DirectHistory.h takes for one: no path is made of anything else.)
    if (bytes.empty() || fileId.empty()) return std::string();
    const std::string path = MediaPath(sender + "-" + fileId, ".preview.jpg");
    return WriteWholeFile(path, std::vector<uint8_t>(bytes.begin(), bytes.end())) ? path : std::string();
}

std::string DirectProvider::MediaPath(const std::string& fileId, const std::string& suffix) const {
    namespace fs = std::filesystem;
    const fs::path dir = UltraCanvas::PathFromUtf8(config_.dataDirectory) / UltraCanvas::PathFromUtf8(providerId_) /
                         "media";
    std::error_code ec;
    if (fs::create_directories(dir, ec)) MakePrivate(UltraCanvas::PathToUtf8(dir));
    std::string name;
    for (char c : fileId) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '-') name += c;
    }
    return UltraCanvas::PathToUtf8(dir / UltraCanvas::PathFromUtf8(name + suffix));
}

// ============================================================================
// THE PROFILE PICTURE
// ============================================================================
// The owner's picture goes to each contact as a sealed "picture" body, like
// a message: over the link, else through the relay's queue, which holds it
// sealed until the contact is back - the relay never has it in the clear and
// keeps nothing once it is delivered. A contact keeps the newest version it
// was sent; one that only wrote to us is sent none.
//
// A copy counts as sent once it has left - the relay took it, or the
// contact's link acknowledged it - not when it is queued: one the relay
// refuses is queued again the next session. And every message says which
// version its sender has ("pv"), so a contact that missed one, or whose file
// of it is gone, asks ("picture-request") and is sent it again.

namespace {

// One sealed body: a part of a file is as large (kChunkBytes).
constexpr size_t kMaxPictureBytes = 32 * 1024;

// The kind of picture from its first bytes: ".jpg", ".png", ".webp", or ""
// for anything else - what the sender says it is is never taken.
std::string PictureSuffix(const std::vector<uint8_t>& b) {
    if (b.size() >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF) return ".jpg";
    if (b.size() >= 8 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G') return ".png";
    if (b.size() >= 12 && std::memcmp(b.data(), "RIFF", 4) == 0 && std::memcmp(b.data() + 8, "WEBP", 4) == 0)
        return ".webp";
    return std::string();
}

int64_t VersionNumber(const std::string& version) {
    int64_t n = 0;
    for (char c : version) {
        if (c < '0' || c > '9') return 0;
        if (n > (INT64_MAX - 9) / 10) return 0;
        n = n * 10 + (c - '0');
    }
    return n;
}

void RemoveMediaFile(const std::string& path) {
    if (path.empty()) return;
    std::error_code ec;
    std::filesystem::remove(UltraCanvas::PathFromUtf8(path), ec);
}

// A picture's copy in the outbox: "p-<version>-<unique>", so what happens to
// it (left, refused) can be told for that version. ("p-<unique>", from
// before the version was in it, names none.)
std::string PictureOutboxPrefix(const std::string& version) {
    return "p-" + version + "-";
}

std::string PictureVersionOfOutboxId(const std::string& outboxId) {
    if (outboxId.rfind("p-", 0) != 0) return std::string();
    const size_t dash = outboxId.find('-', 2);
    if (dash == std::string::npos || dash == 2) return std::string();
    const std::string version = outboxId.substr(2, dash - 2);
    return VersionNumber(version) > 0 ? version : std::string();
}

// A contact that asks for the picture again is answered this often at most.
constexpr int64_t kPictureRequestGapMs = 60 * 1000;

} // namespace

bool DirectProvider::SetOwnPicture(const std::string& path, UltraIMResult& error) {
    // A new version every time, removing included, so a contact that has the
    // old one hears of the change.
    const std::string version = std::to_string(std::max<int64_t>(NowMs(), VersionNumber(store_.GetSetting("picture_version")) + 1));
    std::string kept;
    if (!path.empty()) {
        std::vector<uint8_t> bytes;
        if (!ReadWholeFile(path, bytes) || bytes.empty()) {
            error = UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "The picture could not be read");
            return false;
        }
        if (bytes.size() > kMaxPictureBytes) {
            error = UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                         "The picture is larger than 32 KB; choose it again to make it smaller");
            return false;
        }
        const std::string suffix = PictureSuffix(bytes);
        if (suffix.empty()) {
            error = UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                         "The picture must be a JPEG, PNG or WebP file");
            return false;
        }
        kept = PicturePath("own-picture-" + version, suffix);
        if (!WriteWholeFile(kept, bytes)) {
            error = UltraIMResult::Error(UltraIMResultCode::PluginError, "The picture could not be stored");
            return false;
        }
    }
    const std::string before = store_.GetSetting("picture_path");
    store_.SetSetting("picture_path", kept);
    store_.SetSetting("picture_version", version);
    if (before != kept && (IsPictureFile(before) || IsMediaFile(before))) RemoveMediaFile(before);
    return true;
}

void DirectProvider::SharePictureWith(const std::string& userId, bool wake) {
    if (userId.empty() || userId == identity_.userId || !identity_.IsKnown()) return;
    const std::string version = store_.GetSetting("picture_version");
    if (version.empty()) return;                        // never set: nothing to tell
    // Once per version, to contacts who have let us in too (anybody else's
    // ChatCube takes no picture yet): one that has left, one waiting in the
    // outbox, and
    // one the relay would not take this session are not queued again.
    if (store_.GetSetting("picture_sent/" + userId) == version) return;
    StoredContact contact;
    if (!store_.GetContact(userId, contact) || contact.state != ContactState::Accepted || !contact.theyAccepted)
        return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (pictureRefused_.count(userId + "|" + version) > 0) return;
    }
    if (store_.HasOutbox(PictureOutboxPrefix(version), userId)) return;
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("picture"));
    body.Set("version", JSONValue(version));
    const std::string path = store_.GetSetting("picture_path");
    if (!path.empty()) {
        std::vector<uint8_t> bytes;
        if (!ReadWholeFile(path, bytes) || bytes.empty() || bytes.size() > kMaxPictureBytes) return;
        body.Set("data", JSONValue(Base64(bytes)));
    }
    // Into the outbox: delivered like a message, the relay's queue holding
    // it for someone away. It counts as sent when it has left (NotePictureLeft).
    QueueBody(kDirectConversation, {userId}, PictureOutboxPrefix(version) + UltraIM_NewClientMessageId(),
              UltraCanvas::JSON::Serialize(body), NowMs(), wake);
}

void DirectProvider::NotePictureLeft(const std::string& outboxId, const std::string& recipient) {
    const std::string version = PictureVersionOfOutboxId(outboxId);
    if (version.empty() || recipient.empty()) return;
    // Forward only: an older copy leaving late does not undo a newer one.
    const std::string sentKey = "picture_sent/" + recipient;
    if (VersionNumber(version) > VersionNumber(store_.GetSetting(sentKey))) store_.SetSetting(sentKey, version);
}

void DirectProvider::NotePictureRefused(const std::string& outboxId, const std::string& recipient) {
    const std::string version = PictureVersionOfOutboxId(outboxId);
    if (version.empty() || recipient.empty()) return;
    std::lock_guard<std::mutex> lock(mutex_);
    pictureRefused_.insert(recipient + "|" + version);
}

void DirectProvider::SharePicture() {
    // All of them queued, then one pass: the copies for those away go to
    // the relay in one request, not one each.
    for (const auto& c : store_.ListContacts(ContactState::Accepted)) SharePictureWith(c.userId, false);
    Wake();
}

bool DirectProvider::ContactPictureMissing(const std::string& userId) {
    const std::string path = store_.GetSetting("contact_picture/" + userId);
    if (path.empty()) return false;
    std::error_code ec;
    return !std::filesystem::exists(UltraCanvas::PathFromUtf8(path), ec);
}

void DirectProvider::CheckContactPicture(const std::string& from, const std::string& theirVersion) {
    const int64_t theirs = VersionNumber(theirVersion);
    if (theirs <= 0 || from.empty() || from == identity_.userId) return;
    const int64_t ours = VersionNumber(store_.GetSetting("contact_picture_version/" + from));
    // Theirs is newer than what we were sent, or it is the one we were sent
    // and its file is no longer here (a cache emptied, a disk restored).
    if (theirs < ours || (theirs == ours && !ContactPictureMissing(from))) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!pictureAsked_.insert(from + "|" + theirVersion).second) return;    // once a session
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("picture-request"));
    QueueBody(kDirectConversation, {from}, "q-" + UltraIM_NewClientMessageId(), UltraCanvas::JSON::Serialize(body),
              NowMs());
}

void DirectProvider::HandlePictureRequest(const Envelope& envelope) {
    const std::string& from = envelope.from;
    StoredContact contact;
    if (from.empty() || from == identity_.userId || !store_.GetContact(from, contact)) return;
    const int64_t now = NowMs();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        int64_t& last = pictureRequestedMs_[from];
        if (last != 0 && now - last < kPictureRequestGapMs) return;
        last = now;
        const std::string theirs = from + "|";
        for (auto it = pictureRefused_.begin(); it != pictureRefused_.end();) {
            if (it->compare(0, theirs.size(), theirs) == 0) it = pictureRefused_.erase(it);
            else ++it;
        }
    }
    // They do not have what was sent: sent again (unless a copy still waits).
    store_.SetSetting("picture_sent/" + from, std::string());
    SharePictureWith(from);
}

void DirectProvider::HandlePictureBody(const Envelope& envelope, const JSONValue& body) {
    const std::string& from = envelope.from;
    StoredContact contact;
    if (from.empty() || from == identity_.userId || !store_.GetContact(from, contact)) return;
    // Only a newer one: two versions can arrive in either order. The one we
    // have is taken again when its file is gone (asked for: CheckContactPicture).
    const int64_t version = VersionNumber(body["version"].GetString());
    const std::string versionKey = "contact_picture_version/" + from;
    const int64_t known = VersionNumber(store_.GetSetting(versionKey));
    if (version <= 0 || version < known) return;
    if (version == known && !ContactPictureMissing(from)) return;
    const std::string pathKey = "contact_picture/" + from;
    const std::string before = store_.GetSetting(pathKey);
    std::string kept;
    const std::string data = body["data"].GetString();
    if (!data.empty()) {
        const std::vector<uint8_t> bytes = FromBase64(data);
        const std::string suffix = PictureSuffix(bytes);
        if (bytes.empty() || bytes.size() > kMaxPictureBytes || suffix.empty()) return;
        // A new name for each version: a picture cached under the old name is
        // never shown in its place.
        kept = PicturePath("picture-" + from + "-" + std::to_string(version), suffix);
        if (!WriteWholeFile(kept, bytes)) return;
    }
    store_.SetSetting(pathKey, kept);
    store_.SetSetting(versionKey, std::to_string(version));
    if (before != kept && (IsPictureFile(before) || IsMediaFile(before))) RemoveMediaFile(before);
    // Their chat with the new picture (Emit fills it in).
    UltraIMConversation conversation;
    if (store_.GetConversation(from, conversation)) {
        conversation.presence = EffectivePresence(from);
        conversation.lastSeenMs = EffectiveLastSeen(from);
        UltraIMEvent updated;
        updated.type = UltraIMEventType::ConversationUpdate;
        updated.providerId = providerId_;
        updated.conversationId = from;
        updated.conversation = conversation;
        Emit(updated);
    }
}

std::string DirectProvider::PictureOf(const std::string& userId) {
    if (userId.empty()) return std::string();
    return store_.GetSetting("contact_picture/" + userId);
}

void DirectProvider::FillPictures(UltraIMConversation& conversation) {
    if (!conversation.isGroup && !conversation.directContactId.empty())
        conversation.avatarPath = PictureOf(conversation.directContactId);
}

void DirectProvider::FillPictures(UltraIMMessage& message) {
    if (!message.isOwn && message.senderAvatarPath.empty()) message.senderAvatarPath = PictureOf(message.senderId);
}

UltraIMResult DirectProvider::SendImage(const std::string& conversationId, const std::string& localPath,
                                        const std::string& caption, const UltraIMSendOptions& options) {
    return SendMedia(conversationId, localPath, caption, UltraIMMessageType::Image, options);
}

UltraIMResult DirectProvider::SendVideo(const std::string& conversationId, const std::string& localPath,
                                        const std::string& caption, const UltraIMSendOptions& options) {
    return SendMedia(conversationId, localPath, caption, UltraIMMessageType::Video, options);
}

UltraIMResult DirectProvider::SendFile(const std::string& conversationId, const std::string& localPath,
                                       const UltraIMSendOptions& options) {
    return SendMedia(conversationId, localPath, std::string(), UltraIMMessageType::File, options);
}

UltraIMResult DirectProvider::SendVoiceNote(const std::string& conversationId, const std::string& localPath,
                                            const UltraIMSendOptions& options) {
    return SendMedia(conversationId, localPath, std::string(), UltraIMMessageType::Audio, options);
}

std::string DirectProvider::PartBody(const std::string& localPath, int64_t fileSize, const std::string& fileId,
                                     int seq) {
    const int parts = ChunkCount(fileSize);
    std::error_code ec;
    if (seq < 0 || seq >= parts ||
        static_cast<int64_t>(std::filesystem::file_size(UltraCanvas::PathFromUtf8(localPath), ec)) != fileSize || ec)
        return std::string();
    const int64_t at = static_cast<int64_t>(seq) * static_cast<int64_t>(kChunkBytes);
    std::vector<uint8_t> bytes(static_cast<size_t>(std::min<int64_t>(static_cast<int64_t>(kChunkBytes), fileSize - at)));
    std::FILE* f = UltraCanvas::OpenFileUtf8(localPath, "rb");
    if (!f) return std::string();
    const bool ok = std::fseek(f, static_cast<long>(at), SEEK_SET) == 0 &&
                    std::fread(bytes.data(), 1, bytes.size(), f) == bytes.size();
    std::fclose(f);
    return ok ? ChunkBody(fileId, seq, parts, bytes) : std::string();
}

UltraIMResult DirectProvider::SendMedia(const std::string& conversationId, const std::string& localPath,
                                        const std::string& caption, UltraIMMessageType type,
                                        const UltraIMSendOptions& options) {
    if (!identity_.IsKnown() || state_ == UltraIMConnectionState::Disconnected)
        return UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in");
    UltraIMConversation conversation;
    if (!store_.GetConversation(conversationId, conversation))
        return UltraIMResult::Error(UltraIMResultCode::NotFound, "No such conversation");
    std::vector<std::string> recipients;
    if (conversation.isGroup) {
        for (const auto& m : conversation.memberIds) {
            if (m != identity_.userId) recipients.push_back(m);
        }
        if (recipients.empty())
            return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "The group has no other members");
    } else {
        recipients.push_back(conversationId);
    }
    const UltraIMResult allowed = MayWrite(conversation, true);
    if (!allowed) return allowed;
    // How large it is comes first: one too large for the relay is never read
    // into memory, it goes through a storage (DirectCloudFiles.h) or not at all.
    std::error_code sizeError;
    int64_t size = localPath.empty()
                       ? 0
                       : static_cast<int64_t>(std::filesystem::file_size(UltraCanvas::PathFromUtf8(localPath), sizeError));
    const bool large = !sizeError && size > kMaxFileBytes;
    std::vector<uint8_t> bytes;
    if (large) {
        const UltraIMResult taken = StorageTakes(size);
        if (!taken) return taken;
        if (type == UltraIMMessageType::Image) type = UltraIMMessageType::File;     // a picture comes by itself, this does not
    } else {
        if (localPath.empty() || !ReadWholeFile(localPath, bytes))
            return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "There is no file " + localPath);
        size = static_cast<int64_t>(bytes.size());
    }

    const int64_t now = NowMs();
    const std::string clientId = options.clientMessageId.empty() ? UltraIM_NewClientMessageId() : options.clientMessageId;
    const std::string fileId = UltraIM_NewClientMessageId();
    const std::string name = UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(localPath).filename());
    const std::string mime = MimeFor(localPath);
    const int parts = ChunkCount(size);

    // The preview picture, when the application makes one and it is small
    // enough to ride in the file body.
    UltraIMMessage message;
    message.attachment.localPath = localPath;
    message.attachment.isDownloaded = true;
    message.attachment.remoteUrl = fileId;
    message.attachment.fileName = name;
    message.attachment.mimeType = mime;
    message.attachment.fileSizeBytes = size;
    message.attachment.durationSeconds = options.durationSeconds > 0 ? options.durationSeconds : 0.0;
    // A file that is a picture (an SVG drawing goes as a file) gets one too,
    // so the other side sees the drawing before the file is here.
    std::string previewBase64;
    if (type == UltraIMMessageType::Image || type == UltraIMMessageType::Video || mime.rfind("image/", 0) == 0) {
        int w = 0, h = 0;
        const std::string preview = UltraIM_MakePreview(localPath, mime, kPreviewSide, w, h);
        std::vector<uint8_t> previewBytes;
        if (!preview.empty() && ReadWholeFile(preview, previewBytes) && previewBytes.size() <= kMaxPreviewBytes) {
            previewBase64 = Base64(previewBytes);
            message.attachment.thumbnailPath = preview;
            if (type == UltraIMMessageType::Image && message.attachment.width == 0) {
                // The preview keeps the picture's shape: good enough for the bubble.
                message.attachment.width = w;
                message.attachment.height = h;
            }
        }
    }

    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("file"));
    const std::string pictureVersion = store_.GetSetting("picture_version");
    if (!pictureVersion.empty()) body.Set("pv", JSONValue(pictureVersion));
    body.Set("kind", JSONValue(KindOf(type)));
    body.Set("file", JSONValue(fileId));
    body.Set("name", JSONValue(name));
    body.Set("mime", JSONValue(mime));
    body.Set("size", JSONValue(size));
    if (!large) body.Set("parts", JSONValue(static_cast<int64_t>(parts)));
    body.Set("text", JSONValue(caption));
    body.Set("w", JSONValue(static_cast<int64_t>(message.attachment.width)));
    body.Set("h", JSONValue(static_cast<int64_t>(message.attachment.height)));
    // What the parts must come to at the other end.
    if (!large) body.Set("sha256", JSONValue(Sha256Of(bytes)));
    if (!previewBase64.empty()) body.Set("preview", JSONValue(previewBase64));
    if (message.attachment.durationSeconds > 0)
        body.Set("ms", JSONValue(static_cast<int64_t>(message.attachment.durationSeconds * 1000.0 + 0.5)));
    body.Set("sender_name", JSONValue(displayName_));
    if (!options.replyToMessageId.empty()) body.Set("reply_to", JSONValue(options.replyToMessageId));
    if (conversation.isGroup) {
        body.Set("group_title", JSONValue(conversation.title));
        SetRosterOf(conversationId, body);
    }

    message.providerId = providerId_;
    message.conversationId = conversationId;
    message.clientMessageId = clientId;
    message.messageId = clientId;
    message.senderId = identity_.userId;
    message.senderName = displayName_;
    message.timestampMs = now;
    message.type = type;
    message.text = caption;
    message.replyTo.messageId = options.replyToMessageId;
    message.deliveryStatus = UltraIMDeliveryStatus::Sending;
    message.isOwn = true;
    if (!store_.AddMessage(message))
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "This client message id was already sent");

    if (large) {
        // Its message leaves once the file is stored (SendStoredFile).
        StoreForSending(message, body);
        EmitConversation(conversationId);
        return UltraIMResult::Ok();
    }

    const std::string wire = conversation.isGroup ? conversationId : kDirectConversation;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Upload& upload = uploads_[fileId];
        upload.conversationId = conversationId;
        upload.clientId = clientId;
        upload.bytes = size;
        upload.copies = parts * static_cast<int>(recipients.size());
    }
    // (To the owner's other devices too, the file and its parts: there the
    // message is theirs as it is here.)
    const std::string ownPeer = conversation.isGroup ? std::string() : conversationId;
    const std::string fileBody = UltraCanvas::JSON::Serialize(body);
    QueueBody(wire, recipients, clientId, fileBody, now);
    QueueOwnCopies(wire, ownPeer, clientId, fileBody, now);
    // The parts, in order, each under an id of its own (their delivery is
    // nobody's business but the outbox's).
    for (int seq = 0; seq < parts; ++seq) {
        const size_t at = static_cast<size_t>(seq) * kChunkBytes;
        const size_t n = std::min(kChunkBytes, bytes.size() - at);
        const std::string part = ChunkBody(fileId, seq, parts,
                                           std::vector<uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(at),
                                                                bytes.begin() + static_cast<std::ptrdiff_t>(at + n)));
        QueueBody(wire, recipients, "c-" + fileId + "-" + std::to_string(seq), part, now);
        QueueOwnCopies(wire, ownPeer, "c-" + fileId + "-" + std::to_string(seq), part, now);
    }

    UltraIMEvent updated;
    updated.type = UltraIMEventType::ConversationUpdate;
    updated.providerId = providerId_;
    updated.conversationId = conversationId;
    store_.GetConversation(conversationId, updated.conversation);
    FillGroupDetails(updated.conversation);   // a group's owner and names, which the store does not keep
    Emit(updated);
    return UltraIMResult::Ok();
}

void DirectProvider::HandleFileBody(const Envelope& envelope, const JSONValue& body, StoredCloudFile* stored) {
    const bool group = IsGroupId(envelope.conversation);
    const std::string fileId = body["file"].GetString();
    const int64_t size = body["size"].GetInteger(0);
    if (!IsFileId(fileId) || size < 0 || (!stored && size > kMaxFileBytes)) return;
    if (IsDeletedBeforeArrival(envelope)) {
        // Its parts, here already or still to come, are not wanted either.
        store_.NoteDeleted(Store::DeletedFileKey(envelope.from, fileId), NowMs());
        store_.RemoveParts(envelope.from, fileId);
        return;
    }
    // One file, one message: a second one naming it would change what the
    // first is waiting for.
    const auto where = [&](const std::string& conversationId) {
        stored->sender = envelope.from;
        stored->fileId = fileId;
        stored->conversationId = conversationId;
        stored->clientId = envelope.id;
        stored->state = CloudFileState::ThereForUs;
        stored->createdMs = NowMs();
    };
    UltraIMMessage other;
    if (store_.FindMessageByFile(envelope.from, fileId, other)) {
        // This very message may have come from another of the owner's devices
        // before (DirectOwnHistory.cpp), which did not know yet where its
        // file is stored: this does.
        if (stored && other.clientMessageId == envelope.id && other.attachment.fileSizeBytes == size &&
            !other.attachment.isDownloaded) {
            where(other.conversationId);
            cloudFiles_.Add(*stored);
        }
        return;
    }
    const bool own = envelope.ownCopy;      // the owner's, sent from another of their devices
    UltraIMConversation conversation;
    if (group) {
        if (!store_.GetConversation(envelope.conversation, conversation)) return;
    } else {
        conversation = EnsureDirectConversation(ChatOf(envelope));
    }

    UltraIMMessage message;
    message.providerId = providerId_;
    message.conversationId = conversation.conversationId;
    message.clientMessageId = envelope.id;
    message.messageId = envelope.id;
    message.senderId = envelope.from;
    message.senderName = own ? displayName_ : NameFor(envelope.from, body["sender_name"].GetString());
    message.timestampMs = envelope.timestampMs;
    message.type = TypeOfKind(body["kind"].GetString());
    message.text = body["text"].GetString();
    message.replyTo.messageId = body["reply_to"].GetString();
    message.deliveryStatus = own ? UltraIMDeliveryStatus::Sent : UltraIMDeliveryStatus::Delivered;
    message.isOwn = own;
    message.attachment.remoteUrl = fileId;
    message.attachment.fileName = body["name"].GetString();
    message.attachment.mimeType = body["mime"].GetString();
    message.attachment.fileSizeBytes = size;
    message.attachment.width = static_cast<int>(body["w"].GetInteger(0));
    message.attachment.height = static_cast<int>(body["h"].GetInteger(0));
    message.attachment.durationSeconds = static_cast<double>(body["ms"].GetInteger(0)) / 1000.0;
    const std::vector<uint8_t> preview = FromBase64(body["preview"].GetString());
    if (!preview.empty() && preview.size() <= kMaxPreviewBytes) {
        const std::string path = MediaPath(envelope.from + "-" + fileId, ".preview.jpg");
        if (WriteWholeFile(path, preview)) message.attachment.thumbnailPath = path;
    }
    // How it is fetched comes into the record before the message does: a
    // message without it would be one nobody can open.
    bool added = false;
    if (stored) {
        where(conversation.conversationId);
        added = cloudFiles_.Add(*stored);
    }
    if (!store_.AddMessage(message)) {          // seen already
        if (added) cloudFiles_.MessageGone(envelope.from, fileId, false);
        return;
    }
    if (own) ApplyEarlyReceipt(message);
    if (!stored) store_.SetFileHash(conversation.conversationId, envelope.id, body["sha256"].GetString());
    FillReply(message);

    UltraIMEvent received;
    received.type = UltraIMEventType::MessageReceive;
    received.providerId = providerId_;
    received.conversationId = conversation.conversationId;
    received.contactId = envelope.from;
    received.message = message;
    Emit(received);
    UltraIMEvent updated;
    updated.type = UltraIMEventType::ConversationUpdate;
    updated.providerId = providerId_;
    updated.conversationId = conversation.conversationId;
    store_.GetConversation(conversation.conversationId, updated.conversation);
    FillGroupDetails(updated.conversation);   // a group's owner and names, which the store does not keep
    Emit(updated);
    if (!group && !own) SendReceipt(envelope.from, {envelope.id}, "delivered");
    if (!stored) TryAssemble(envelope.from, fileId);        // the parts may have come first
}

void DirectProvider::HandleChunkBody(const Envelope& envelope, const JSONValue& body) {
    const std::string& from = envelope.from;
    const std::string fileId = body["file"].GetString();
    const int64_t seq = body["seq"].GetInteger(-1);
    if (!IsFileId(fileId) || seq < 0 || seq >= kMaxParts) return;
    const std::vector<uint8_t> data = FromBase64(body["data"].GetString());
    if (data.empty() || data.size() > kChunkBytes) return;
    if (store_.IsDeleted(Store::DeletedFileKey(from, fileId))) return;      // deleted while it was arriving
    // A part goes into the file of whoever sent it, and of nobody else.
    UltraIMMessage message;
    const bool known = store_.FindMessageByFile(from, fileId, message);
    if (known ? (message.attachment.isDownloaded || seq >= ChunkCount(message.attachment.fileSizeBytes) ||
                 cloudFiles_.Knows(from, fileId))
              : store_.CountOrphanParts(from) >= kMaxOrphanParts)
        return;
    store_.AddPart(from, fileId, static_cast<int>(seq), data, NowMs());
    if (known) ReportDownload(message, from, fileId);
    // (Not "if known": its message can have come since, on another way in,
    // and have looked for the parts before this one was here.)
    TryAssemble(from, fileId);
}

void DirectProvider::ReportDownload(const UltraIMMessage& message, const std::string& sender,
                                    const std::string& fileId) {
    const int64_t total = message.attachment.fileSizeBytes;
    if (total <= 0) return;
    const int64_t here = std::min<int64_t>(total, static_cast<int64_t>(store_.CountParts(sender, fileId)) *
                                                      static_cast<int64_t>(kChunkBytes));
    const int percent = static_cast<int>(here * 100 / total);
    bool report = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        int& last = downloadPercent_[FileKey(sender, fileId)];
        report = percent > last || here == total;
        if (report) last = percent;
        if (here == total) downloadPercent_.erase(FileKey(sender, fileId));
    }
    if (!report) return;
    UltraIMEvent progress;
    progress.type = UltraIMEventType::TransferProgress;
    progress.providerId = providerId_;
    progress.conversationId = message.conversationId;
    progress.contactId = message.senderId;
    progress.message = message;
    progress.transferredBytes = here;
    progress.totalBytes = total;
    progress.isUpload = false;
    Emit(progress);
}

void DirectProvider::NotePartLeft(const std::string& outboxId) {
    // A part's id is "c-<file id>-<seq>".
    if (outboxId.rfind("c-", 0) != 0) return;
    const size_t dash = outboxId.rfind('-');
    if (dash == std::string::npos || dash <= 2) return;
    const std::string fileId = outboxId.substr(2, dash - 2);
    UltraIMEvent progress;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = uploads_.find(fileId);
        if (it == uploads_.end()) return;
        Upload& upload = it->second;
        upload.left = std::min(upload.copies, upload.left + 1);
        const int percent = upload.copies > 0 ? upload.left * 100 / upload.copies : 100;
        if (percent == upload.lastPercent) return;
        upload.lastPercent = percent;
        progress.type = UltraIMEventType::TransferProgress;
        progress.providerId = providerId_;
        progress.conversationId = upload.conversationId;
        progress.message.providerId = providerId_;
        progress.message.conversationId = upload.conversationId;
        progress.message.clientMessageId = upload.clientId;
        progress.message.messageId = upload.clientId;
        progress.totalBytes = upload.bytes;
        progress.transferredBytes = upload.copies > 0 ? upload.bytes * upload.left / upload.copies : upload.bytes;
        progress.isUpload = true;
        if (upload.left >= upload.copies) uploads_.erase(it);
    }
    Emit(progress);
}

void DirectProvider::TryAssemble(const std::string& sender, const std::string& fileId) {
    UltraIMMessage message;
    {
        // One at a time: the thread its last part came on and whoever opens
        // the file just then (DownloadAttachment) are both here. The second
        // would write the file again - empty for a moment - that the first
        // has handed out.
        std::lock_guard<std::mutex> lock(assembleMutex_);
        // (A file sent from here is here - "downloaded" from the start. One the
        // owner sent from another device arrives in parts like anybody's.)
        if (!store_.FindMessageByFile(sender, fileId, message) || message.attachment.isDownloaded) return;
        const int parts = ChunkCount(message.attachment.fileSizeBytes);
        if (store_.CountParts(sender, fileId) < parts) return;
        std::vector<uint8_t> bytes;
        for (const std::vector<uint8_t>& part : store_.Parts(sender, fileId)) bytes.insert(bytes.end(), part.begin(), part.end());
        // The file its message announced, to the byte (a ChatCube before 0.2.0
        // gives no hash, only the size).
        const std::string hash = store_.FileHash(message.conversationId, message.clientMessageId);
        if (static_cast<int64_t>(bytes.size()) != message.attachment.fileSizeBytes ||
            (!hash.empty() && hash != Sha256Of(bytes))) {
            // Not this file. Start over.
            store_.RemoveParts(sender, fileId);
            return;
        }
        message.attachment.localPath = ArrivedPath(message);
        if (!WriteWholeFile(message.attachment.localPath, bytes)) return;
        message.attachment.isDownloaded = true;
        store_.UpdateAttachment(message.conversationId, message.clientMessageId, message.attachment);
        store_.RemoveParts(sender, fileId);
    }
    FileArrived(message, message.attachment.localPath);
}

std::string DirectProvider::ArrivedPath(const UltraIMMessage& message) const {
    return MediaPath(message.senderId + "-" + message.attachment.remoteUrl, LowerExtension(message.attachment.fileName));
}

std::vector<UltraIMAttachmentCallback> DirectProvider::TakeMediaWaiters(const UltraIMMessage& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = mediaWaiters_.find(FileKey(message.senderId, message.attachment.remoteUrl));
    if (it == mediaWaiters_.end()) return {};
    std::vector<UltraIMAttachmentCallback> waiters = std::move(it->second);
    mediaWaiters_.erase(it);
    return waiters;
}

void DirectProvider::FileArrived(UltraIMMessage message, const std::string& path) {
    message.attachment.localPath = path;
    message.attachment.isDownloaded = true;
    store_.UpdateAttachment(message.conversationId, message.clientMessageId, message.attachment);

    const std::vector<UltraIMAttachmentCallback> waiters = TakeMediaWaiters(message);
    UltraIMEvent updated;
    updated.type = UltraIMEventType::MessageUpdate;
    updated.providerId = providerId_;
    updated.conversationId = message.conversationId;
    updated.contactId = message.senderId;
    updated.message = message;
    Emit(updated);
    for (const auto& waiter : waiters) waiter(UltraIMResult::Ok(), message.attachment);
}

void DirectProvider::DownloadAttachment(const std::string& conversationId, const std::string& messageId,
                                        UltraIMAttachmentCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r, const UltraIMAttachment& a) { if (onResult) onResult(r, a); };
    UltraIMMessage message;
    if (!store_.FindMessage(conversationId, messageId, message)) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotFound, "No such message"), UltraIMAttachment());
        return;
    }
    if (message.attachment.remoteUrl.empty()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotFound, "That message has no attachment"), UltraIMAttachment());
        return;
    }
    if (message.attachment.isDownloaded && !message.attachment.localPath.empty()) {
        finish(UltraIMResult::Ok(), message.attachment);
        return;
    }
    // On its way: the sender pushes the parts; told when the last is here.
    {
        std::lock_guard<std::mutex> lock(mutex_);
        mediaWaiters_[FileKey(message.senderId, message.attachment.remoteUrl)].push_back(finish);
    }
    // Looked at once more: it can have become whole since the look above, and
    // whoever waited by then was told before this one did.
    if (store_.FindMessage(conversationId, messageId, message) && message.attachment.isDownloaded &&
        !message.attachment.localPath.empty()) {
        for (const auto& waiter : TakeMediaWaiters(message)) waiter(UltraIMResult::Ok(), message.attachment);
        return;
    }
    // In a storage: fetched from there, now that it is asked for.
    if (cloudFiles_.Fetch(message.senderId, message.attachment.remoteUrl)) return;
    // Too large to come in parts, and it is not known here where it is
    // stored: its message was brought from another of the owner's devices,
    // which did not say (a ChatCube that kept no key to what it had).
    if (message.attachment.fileSizeBytes > kMaxFileBytes) {
        const UltraIMResult why =
            UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                 "This file is too large to come from another device of this ChatCube ID - open it on "
                                 "the device that has it");
        for (const auto& waiter : TakeMediaWaiters(message)) waiter(why, message.attachment);
        return;
    }
    TryAssemble(message.senderId, message.attachment.remoteUrl);
    // A message brought from another of the owner's devices came without
    // its file: fetched from there, now that it is asked for (DirectOwnFiles.cpp).
    if (store_.FindMessage(conversationId, messageId, message) && !message.attachment.isDownloaded) WantFile(message);
}

// ============================================================================
// OUTGOING
// ============================================================================

UltraIMResult DirectProvider::SendText(const std::string& conversationId, const std::string& text,
                                       const UltraIMSendOptions& options) {
    if (!identity_.IsKnown() || state_ == UltraIMConnectionState::Disconnected)
        return UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in");
    UltraIMConversation conversation;
    if (!store_.GetConversation(conversationId, conversation))
        return UltraIMResult::Error(UltraIMResultCode::NotFound, "No such conversation");

    std::vector<std::string> recipients;
    if (conversation.isGroup) {
        for (const auto& m : conversation.memberIds) {
            if (m != identity_.userId) recipients.push_back(m);
        }
        if (recipients.empty())
            return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "The group has no other members");
    } else {
        recipients.push_back(conversationId);
    }

    const UltraIMResult allowed = MayWrite(conversation, false);
    if (!allowed) return allowed;

    const int64_t now = NowMs();
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("text"));
    body.Set("text", JSONValue(text));
    body.Set("sender_name", JSONValue(displayName_));
    const std::string pictureVersion = store_.GetSetting("picture_version");
    if (!pictureVersion.empty()) body.Set("pv", JSONValue(pictureVersion));
    if (!options.replyToMessageId.empty()) body.Set("reply_to", JSONValue(options.replyToMessageId));
    if (conversation.isGroup) {
        body.Set("group_title", JSONValue(conversation.title));
        SetRosterOf(conversationId, body);
    }

    UltraIMMessage message;
    message.providerId = providerId_;
    message.conversationId = conversationId;
    message.clientMessageId = options.clientMessageId;
    message.messageId = options.clientMessageId;
    message.senderId = identity_.userId;
    message.senderName = displayName_;
    message.timestampMs = now;
    message.text = text;
    message.replyTo.messageId = options.replyToMessageId;
    message.deliveryStatus = UltraIMDeliveryStatus::Sending;
    message.isOwn = true;
    if (!store_.AddMessage(message))
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "This client message id was already sent");

    const std::string wire = conversation.isGroup ? conversationId : std::string(kDirectConversation);
    const std::string sealedBody = UltraCanvas::JSON::Serialize(body);
    QueueBody(wire, recipients, options.clientMessageId, sealedBody, now);
    QueueOwnCopies(wire, conversation.isGroup ? std::string() : conversationId, options.clientMessageId, sealedBody,
                   now);

    UltraIMEvent updated;
    updated.type = UltraIMEventType::ConversationUpdate;
    updated.providerId = providerId_;
    updated.conversationId = conversationId;
    store_.GetConversation(conversationId, updated.conversation);
    FillGroupDetails(updated.conversation);   // a group's owner and names, which the store does not keep
    Emit(updated);
    return UltraIMResult::Ok();
}

// ============================================================================
// DELETING
// ============================================================================

namespace {

// A message that is, or carries, a file: a picture, a video, a document, a
// voice note, a sticker.
bool HasFile(const UltraIMMessage& m) {
    return m.type != UltraIMMessageType::Text && m.type != UltraIMMessageType::SystemEvent;
}

// The rules, in one place for the menu, the request and the other side's check.
UltraIMDeleteChoices ChoicesFor(const UltraIMMessage& m, bool group) {
    UltraIMDeleteChoices choices;
    choices.forMe = true;
    choices.forEveryone = m.isOwn && (group || HasFile(m) || m.deliveryStatus != UltraIMDeliveryStatus::Read);
    return choices;
}

} // namespace

UltraIMDeleteChoices DirectProvider::GetDeleteChoices(const std::string& conversationId,
                                                      const std::string& messageId) const {
    UltraIMMessage message;
    if (!store_.FindMessage(conversationId, messageId, message)) return UltraIMDeleteChoices();
    return ChoicesFor(message, IsGroupId(conversationId));
}

bool DirectProvider::IsDeletedBeforeArrival(const Envelope& envelope) {
    const std::string conversationId = ChatOf(envelope);
    return store_.IsDeleted(Store::DeletedMessageKey(conversationId, envelope.from, envelope.id));
}

bool DirectProvider::IsMediaFile(const std::string& path) const {
    if (path.empty()) return false;
    namespace fs = std::filesystem;
    const fs::path media = UltraCanvas::PathFromUtf8(MediaPath("x", "")).parent_path();
    const fs::path parent = UltraCanvas::PathFromUtf8(path).parent_path().lexically_normal();
    if (parent == media.lexically_normal()) return true;
    const fs::path legacy = LegacyMediaDir();
    return !legacy.empty() && parent == legacy.lexically_normal();
}

std::filesystem::path DirectProvider::LegacyMediaDir() const {
    namespace fs = std::filesystem;
    if (config_.cacheDirectory.empty()) return fs::path();
    const fs::path legacy = UltraCanvas::PathFromUtf8(config_.cacheDirectory) / UltraCanvas::PathFromUtf8(providerId_) /
                            "media";
    const fs::path media = UltraCanvas::PathFromUtf8(MediaPath("x", "")).parent_path();
    return legacy.lexically_normal() == media.lexically_normal() ? fs::path() : legacy;
}

void DirectProvider::MoveMediaOutOfCache() {
    namespace fs = std::filesystem;
    if (store_.GetSetting("media_with_data") == "1") return;
    const fs::path legacy = LegacyMediaDir();
    std::error_code ec;
    if (!legacy.empty() && fs::is_directory(legacy, ec)) {
        const fs::path media = UltraCanvas::PathFromUtf8(MediaPath("x", "")).parent_path();
        for (fs::directory_iterator it(legacy, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code step;
            if (!it->is_regular_file(step)) continue;
            const fs::path target = media / it->path().filename();
            fs::rename(it->path(), target, step);
            if (step) {
                // Another volume: a copy, then the original goes. One that
                // cannot be copied stays where it is, and its message with it.
                step.clear();
                fs::copy_file(it->path(), target, fs::copy_options::overwrite_existing, step);
                if (step) continue;
                fs::remove(it->path(), step);
            }
        }
        // The messages that name a file moved: told where it is now.
        const fs::path from = legacy.lexically_normal();
        store_.RewriteAttachmentPaths([&from, &media](const std::string& path) {
            const fs::path was = UltraCanvas::PathFromUtf8(path);
            if (was.parent_path().lexically_normal() != from) return std::string();
            const fs::path now = media / was.filename();
            std::error_code there;
            return fs::is_regular_file(now, there) ? UltraCanvas::PathToUtf8(now) : std::string();
        });
        ec.clear();
        fs::remove(legacy, ec);     // when empty
    }
    store_.SetSetting("media_with_data", "1");
}

std::string DirectProvider::PicturePath(const std::string& name, const std::string& suffix) const {
    namespace fs = std::filesystem;
    const fs::path dir = UltraCanvas::PathFromUtf8(config_.dataDirectory) / UltraCanvas::PathFromUtf8(providerId_) /
                         "pictures";
    std::error_code ec;
    if (fs::create_directories(dir, ec)) MakePrivate(UltraCanvas::PathToUtf8(dir));
    std::string safe;
    for (char c : name) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '-') safe += c;
    }
    return UltraCanvas::PathToUtf8(dir / UltraCanvas::PathFromUtf8(safe + suffix));
}

bool DirectProvider::IsPictureFile(const std::string& path) const {
    if (path.empty()) return false;
    namespace fs = std::filesystem;
    const fs::path pictures = UltraCanvas::PathFromUtf8(PicturePath("x", "")).parent_path();
    return UltraCanvas::PathFromUtf8(path).parent_path().lexically_normal() == pictures.lexically_normal();
}

void DirectProvider::MovePicturesOutOfCache() {
    namespace fs = std::filesystem;
    if (store_.GetSetting("pictures_with_data") == "1") return;
    const auto move = [this](const std::string& key) {
        const std::string path = store_.GetSetting(key);
        if (!IsMediaFile(path)) return;
        const fs::path from = UltraCanvas::PathFromUtf8(path);
        std::error_code ec;
        // Gone with a cache that was emptied: a contact's is asked for again
        // with their next message; the record stays so that it is.
        if (!fs::is_regular_file(from, ec)) return;
        const std::string to = PicturePath(UltraCanvas::PathToUtf8(from.stem()), UltraCanvas::PathToUtf8(from.extension()));
        const fs::path target = UltraCanvas::PathFromUtf8(to);
        fs::rename(from, target, ec);
        if (ec) {
            // Another volume: a copy, then the original goes.
            ec.clear();
            fs::copy_file(from, target, fs::copy_options::overwrite_existing, ec);
            if (ec) return;
            fs::remove(from, ec);
        }
        store_.SetSetting(key, to);
    };
    move("picture_path");
    for (const auto& c : store_.ListContacts()) move("contact_picture/" + c.userId);
    store_.SetSetting("pictures_with_data", "1");
}

bool DirectProvider::RemoveLocally(const std::string& conversationId, const std::string& clientId, bool everywhere) {
    UltraIMMessage removed;
    if (!store_.RemoveMessage(conversationId, clientId, removed)) return false;
    {
        // A file still going out or coming in reports no more progress.
        std::lock_guard<std::mutex> lock(mutex_);
        if (removed.isOwn) uploads_.erase(removed.attachment.remoteUrl);
        else downloadPercent_.erase(FileKey(removed.senderId, removed.attachment.remoteUrl));
    }
    if (!removed.attachment.remoteUrl.empty())
        cloudFiles_.MessageGone(removed.senderId, removed.attachment.remoteUrl, everywhere && removed.isOwn);
    // The file it brought here goes with it. A file that was sent lies
    // where its owner keeps it and is none of ours to remove.
    std::error_code ec;
    for (const std::string& path : {removed.attachment.localPath, removed.attachment.thumbnailPath}) {
        if (IsMediaFile(path)) std::filesystem::remove(UltraCanvas::PathFromUtf8(path), ec);
    }
    UltraIMEvent gone;
    gone.type = UltraIMEventType::MessageDelete;
    gone.providerId = providerId_;
    gone.conversationId = conversationId;
    gone.message.providerId = providerId_;
    gone.message.conversationId = conversationId;
    gone.message.messageId = clientId;
    gone.message.clientMessageId = clientId;
    Emit(gone);
    UltraIMEvent updated;
    updated.type = UltraIMEventType::ConversationUpdate;
    updated.providerId = providerId_;
    updated.conversationId = conversationId;
    if (store_.GetConversation(conversationId, updated.conversation)) {
        FillGroupDetails(updated.conversation);   // a group's owner and names, which the store does not keep
        Emit(updated);
    }
    return true;
}

UltraIMResult DirectProvider::DeleteMessage(const std::string& conversationId, const std::string& messageId,
                                            UltraIMDeleteScope scope) {
    UltraIMConversation conversation;
    UltraIMMessage message;
    if (!store_.GetConversation(conversationId, conversation) || !store_.FindMessage(conversationId, messageId, message))
        return UltraIMResult::Error(UltraIMResultCode::NotFound, "No such message");
    if (scope == UltraIMDeleteScope::ForMe) {
        // For the owner, so on all their devices - and nobody else hears of it.
        if (RemoveLocally(conversationId, messageId))
            TellOwnDevicesDeleted(conversationId, messageId, message.senderId);
        return UltraIMResult::Ok();
    }
    if (!identity_.IsKnown() || state_ == UltraIMConnectionState::Disconnected)
        return UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in");
    if (!ChoicesFor(message, conversation.isGroup).forEveryone) {
        return UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                    message.isOwn ? "This message has been read: it can only be deleted for you now"
                                                  : "Only its sender can delete a message for everyone");
    }
    std::vector<std::string> recipients;
    if (conversation.isGroup) {
        for (const auto& m : conversation.memberIds) {
            if (m != identity_.userId) recipients.push_back(m);
        }
    } else {
        recipients.push_back(conversationId);
    }
    RemoveLocally(conversationId, messageId, true);
    // The others are told like a message is sent: over the link, else
    // through the relay's queue, so someone away hears of it when back.
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("delete"));
    JSONValue ids = JSONValue::MakeArray();
    ids.Append(JSONValue(messageId));
    body.Set("ids", ids);
    if (!recipients.empty()) {
        const std::string wire = conversation.isGroup ? conversationId : std::string(kDirectConversation);
        const std::string id = "d-" + UltraIM_NewClientMessageId();
        const std::string sealedBody = UltraCanvas::JSON::Serialize(body);
        const int64_t now = NowMs();
        QueueBody(wire, recipients, id, sealedBody, now);
        QueueOwnCopies(wire, conversation.isGroup ? std::string() : conversationId, id, sealedBody, now);
    }
    return UltraIMResult::Ok();
}

void DirectProvider::HandleDeleteBody(const Envelope& envelope, const JSONValue& body) {
    const bool group = IsGroupId(envelope.conversation);
    const bool own = envelope.ownCopy;      // the owner took it back, on another of their devices
    const std::string conversationId = ChatOf(envelope);
    for (const auto& id : body["ids"].GetElements()) {
        UltraIMMessage message;
        if (!store_.FindMessage(conversationId, id.GetString(), message)) {
            // Not here yet: it is not to appear when it comes.
            if (!id.GetString().empty())
                store_.NoteDeleted(Store::DeletedMessageKey(conversationId, envelope.from, id.GetString()), NowMs());
            continue;
        }
        // Only what the asker sent, and by the same rules they were held to:
        // a text read here stays here, whatever the other side says.
        if (message.isOwn != own || message.senderId != envelope.from) continue;
        if (!own && !group && !HasFile(message) && store_.IsReadReported(conversationId, message.clientMessageId))
            continue;
        RemoveLocally(conversationId, message.clientMessageId, true);
    }
}

// ============================================================================
// EDITING
// ============================================================================

UltraIMResult DirectProvider::EditMessage(const std::string& conversationId, const std::string& messageId,
                                          const std::string& newText) {
    UltraIMConversation conversation;
    UltraIMMessage message;
    if (!store_.GetConversation(conversationId, conversation) || !store_.FindMessage(conversationId, messageId, message))
        return UltraIMResult::Error(UltraIMResultCode::NotFound, "No such message");
    if (!message.isOwn || message.type == UltraIMMessageType::SystemEvent)
        return UltraIMResult::Error(UltraIMResultCode::PermissionDenied, "Only its sender can change a message");
    if (message.type == UltraIMMessageType::Text && newText.empty())
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "A text cannot be empty - delete it instead");
    if (!identity_.IsKnown() || state_ == UltraIMConnectionState::Disconnected)
        return UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in");
    if (message.text == newText) return UltraIMResult::Ok();
    if (const UltraIMResult chats = MayChat(); !chats) return chats;
    // Edits are applied in the order they were made, whatever order they
    // arrive in: each has a time of its own, later than the one before.
    const int64_t when = std::max(NowMs(), store_.EditedMs(conversationId, message.clientMessageId) + 1);
    bool leavesLater = false;
    {
        // Not while the message is being written (SendStoredFile): it has
        // either the new words, or left before them.
        std::lock_guard<std::mutex> lock(storedFileMutex_);
        if (!store_.EditText(conversationId, message.clientMessageId, newText, when))
            return UltraIMResult::Error(UltraIMResultCode::PluginError, "The message could not be changed");
        leavesLater = LeavesLater(message.clientMessageId);
    }
    store_.FindMessage(conversationId, message.clientMessageId, message);
    FillReply(message);
    UltraIMEvent updated;
    updated.type = UltraIMEventType::MessageUpdate;
    updated.providerId = providerId_;
    updated.conversationId = conversationId;
    updated.message = message;
    Emit(updated);
    // A large file still on its way to the storage: its message is written
    // when it is there, with the words as they are then.
    if (leavesLater) return UltraIMResult::Ok();

    std::vector<std::string> recipients;
    if (conversation.isGroup) {
        for (const auto& m : conversation.memberIds) {
            if (m != identity_.userId) recipients.push_back(m);
        }
    } else {
        recipients.push_back(conversationId);
    }
    // On the message's own path: the link, else the relay's queue.
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("edit"));
    body.Set("id", JSONValue(message.clientMessageId));
    body.Set("text", JSONValue(newText));
    if (!recipients.empty()) {
        const std::string wire = conversation.isGroup ? conversationId : std::string(kDirectConversation);
        const std::string id = "e-" + UltraIM_NewClientMessageId();
        const std::string sealedBody = UltraCanvas::JSON::Serialize(body);
        QueueBody(wire, recipients, id, sealedBody, when);
        QueueOwnCopies(wire, conversation.isGroup ? std::string() : conversationId, id, sealedBody, when);
    }
    return UltraIMResult::Ok();
}

void DirectProvider::HandleEditBody(const Envelope& envelope, const JSONValue& body) {
    const std::string conversationId = ChatOf(envelope);
    UltraIMMessage message;
    if (!store_.FindMessage(conversationId, body["id"].GetString(), message)) return;
    // Only what the asker sent themselves - the owner's own from the owner's
    // other device, and nobody else's.
    if (message.isOwn != envelope.ownCopy || message.senderId != envelope.from ||
        message.type == UltraIMMessageType::SystemEvent)
        return;
    const std::string text = body["text"].GetString();
    if (message.type == UltraIMMessageType::Text && text.empty()) return;
    // The time is sealed with the edit: one sent to us once more (whoever
    // kept it) does not bring an older text back.
    if (!store_.EditText(conversationId, message.clientMessageId, text, envelope.timestampMs)) return;
    store_.FindMessage(conversationId, message.clientMessageId, message);
    FillReply(message);
    UltraIMEvent updated;
    updated.type = UltraIMEventType::MessageUpdate;
    updated.providerId = providerId_;
    updated.conversationId = conversationId;
    updated.contactId = envelope.from;
    updated.message = message;
    Emit(updated);
    UltraIMEvent conversationChanged;
    conversationChanged.type = UltraIMEventType::ConversationUpdate;
    conversationChanged.providerId = providerId_;
    conversationChanged.conversationId = conversationId;
    if (store_.GetConversation(conversationId, conversationChanged.conversation)) {
        FillGroupDetails(conversationChanged.conversation);
        Emit(conversationChanged);
    }
}

void DirectProvider::FillReply(UltraIMMessage& message) {
    if (message.replyTo.messageId.empty() || !message.replyTo.textSnippet.empty()) return;
    UltraIMMessage original;
    if (!store_.FindMessage(message.conversationId, message.replyTo.messageId, original)) return;
    message.replyTo.senderId = original.senderId;
    message.replyTo.senderName = original.isOwn ? displayName_ : original.senderName;
    std::string snippet = original.text;
    if (snippet.empty()) snippet = original.attachment.fileName;
    if (snippet.size() > 80) {
        size_t cut = 80;
        while (cut > 0 && (static_cast<unsigned char>(snippet[cut]) & 0xC0) == 0x80) --cut;   // not inside a letter
        snippet = snippet.substr(0, cut) + "\xE2\x80\xA6";
    }
    std::replace(snippet.begin(), snippet.end(), '\n', ' ');
    message.replyTo.textSnippet = snippet;
}

UltraIMResult DirectProvider::MarkRead(const std::string& conversationId, const std::string& upToMessageId) {
    (void)upToMessageId;
    UltraIMConversation conversation;
    if (!store_.GetConversation(conversationId, conversation))
        return UltraIMResult::Error(UltraIMResultCode::NotFound, "No such conversation");
    // Someone who asks is not told that they were read; once let in, they are.
    const std::vector<std::string> ids =
        conversation.isRequest ? std::vector<std::string>() : store_.UnreadIncoming(conversationId);
    store_.ClearUnread(conversationId);
    if (!conversation.isGroup && !ids.empty()) SendReceipt(conversationId, ids, "read");
    // Read here is read on the owner's other devices - told when there was
    // something to read, not at every look at the chat.
    if (!conversation.isRequest && (!ids.empty() || conversation.unreadCount > 0))
        TellOwnDevicesRead(conversationId);
    UltraIMEvent updated;
    updated.type = UltraIMEventType::ConversationUpdate;
    updated.providerId = providerId_;
    updated.conversationId = conversationId;
    store_.GetConversation(conversationId, updated.conversation);
    FillGroupDetails(updated.conversation);   // a group's owner and names, which the store does not keep
    Emit(updated);
    return UltraIMResult::Ok();
}

UltraIMResult DirectProvider::SetTyping(const std::string& conversationId, bool isTyping) {
    UltraIMConversation conversation;
    if (!store_.GetConversation(conversationId, conversation))
        return UltraIMResult::Error(UltraIMResultCode::NotFound, "No such conversation");
    if (conversation.isRequest || waitsForEmail_) return UltraIMResult::Ok();
    if (!conversation.isGroup && IsLinkOpen(conversationId)) {
        // To each device of theirs a link reaches.
        JSONValue frame = JSONValue::MakeObject();
        frame.Set("t", JSONValue("typing"));
        frame.Set("on", JSONValue(isTyping));
        const std::string text = UltraCanvas::JSON::Serialize(frame);
        for (const std::string& address : AddressesOf(conversationId)) links_.Send(address, text);
        return UltraIMResult::Ok();
    }
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return UltraIMResult::Ok();
    std::vector<std::string> targets;
    if (conversation.isGroup) {
        for (const auto& m : conversation.memberIds) {
            if (m != identity_.userId) targets.push_back(m);
        }
    } else {
        targets.push_back(conversationId);
    }
    for (const auto& to : targets) {
        JSONValue frame = JSONValue::MakeObject();
        frame.Set("type", JSONValue("typing"));
        frame.Set("to", JSONValue(to));
        frame.Set("conversation", JSONValue(conversation.isGroup ? conversationId : std::string(kDirectConversation)));
        frame.Set("typing", JSONValue(isTyping));
        relay->SendFrame(frame);
    }
    return UltraIMResult::Ok();
}

bool DirectProvider::CanCall(const std::string& conversationId, bool video) const {
    // 1:1, voice or video, with the relay's socket up (it carries the
    // signalling); group calls come later.
    if (conversationId.empty() || IsGroupId(conversationId) || waitsForEmail_) return false;
    const UltraRtcCapabilities caps = UltraRtc_GetCapabilities();
    if (state_.load() != UltraIMConnectionState::Connected || !caps.audio || (video && !caps.video)) return false;
    // Both have let each other in.
    StoredContact contact;
    if (!store_.GetContact(conversationId, contact) || contact.state != ContactState::Accepted ||
        !contact.theyAccepted)
        return false;
    if (lan_.IsUserConnected(conversationId)) return true;
    std::shared_ptr<RelayClient> relay = Relay();
    return relay && relay->IsSocketOpen();
}

UltraIMResult DirectProvider::StartCall(const std::string& conversationId, bool video, std::string& outCallId) {
    outCallId.clear();
    if (const UltraIMResult chats = MayChat(); !chats) return chats;
    if (!CanCall(conversationId, video))
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing, "Calls are not available in this conversation");
    return calls_.Start(conversationId, video, outCallId);
}

UltraIMResult DirectProvider::AcceptCall(const std::string& callId, bool video) {
    if (const UltraIMResult chats = MayChat(); !chats) return chats;
    return calls_.Accept(callId, video);
}

UltraIMResult DirectProvider::SetCallCamera(const std::string& callId, bool on) {
    return calls_.SetCamera(callId, on);
}

UltraIMResult DirectProvider::SetCallVideoSinks(const std::string& callId, UltraIMVideoFrameCallback remote,
                                                UltraIMVideoFrameCallback local) {
    return calls_.SetVideoSinks(callId, std::move(remote), std::move(local));
}

bool DirectProvider::CanShareScreen(const std::string& callId) {
    return calls_.CanShareScreen(callId);
}

UltraIMResult DirectProvider::SetCallScreenShare(const std::string& callId, bool on, int width, int height) {
    return calls_.SetScreenShare(callId, on, width, height);
}

UltraIMResult DirectProvider::SendCallScreenFrame(const std::string& callId, const uint8_t* rgba, int width,
                                                  int height) {
    return calls_.SendScreenFrame(callId, rgba, width, height);
}

UltraIMResult DirectProvider::EndCall(const std::string& callId) {
    return calls_.End(callId);
}

UltraIMResult DirectProvider::SetCallMuted(const std::string& callId, bool muted) {
    return calls_.SetMuted(callId, muted);
}

bool DirectProvider::IsLinkOpen(const std::string& userId) {
    for (const std::string& address : AddressesOf(userId)) {
        if (links_.IsOpen(address)) return true;
    }
    return false;
}

void DirectProvider::QueueBody(const std::string& conversation, const std::vector<std::string>& recipients,
                               const std::string& clientId, const std::string& bodyJson, int64_t timestampMs,
                               bool wake, int64_t listSeq) {
    OutboxEntry entry;
    entry.clientId = clientId;
    entry.conversation = conversation;
    entry.body = bodyJson;
    entry.timestampMs = timestampMs;
    const bool counts = IsKeptUntilArrived(entry);      // a message, or what changes one: NoteLeftBy
    // A copy for each device of each recipient (an address names one device
    // already). Somebody whose devices are not known yet gets one row under
    // their user id, which the pump turns into their devices' once it knows.
    for (const auto& recipient : recipients) {
        std::vector<std::string> addresses, skipped;
        int64_t by = listSeq;
        if (DeviceOfAddress(recipient).empty()) {
            by = DevicesOf(recipient).seq;
            skipped = SkippedAddressesOf(recipient);        // first: QueueForOwnDevices
            addresses = AddressesOf(recipient);
        }
        // (All of them logged out: the row under their id waits for one that
        // is not, and is turned into copies then.)
        if (addresses.empty()) addresses.push_back(recipient);
        else HoldBack(conversation, skipped, clientId, bodyJson, timestampMs, by);
        entry.listSeq = counts ? by : -1;
        for (const std::string& address : addresses) {
            entry.recipient = address;
            store_.AddOutbox(entry);
        }
    }
    if (wake) Wake();
}

void DirectProvider::SendReceipt(const std::string& to, const std::vector<std::string>& ids, const char* status) {
    if (!IsAccepted(to)) return;
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("receipt"));
    body.Set("status", JSONValue(status));
    JSONValue list = JSONValue::MakeArray();
    for (const auto& id : ids) list.Append(JSONValue(id));
    body.Set("ids", list);
    QueueBody(kDirectConversation, {to}, "r-" + UltraIM_NewClientMessageId(), UltraCanvas::JSON::Serialize(body),
              NowMs());
}

void DirectProvider::MarkDelivered(const std::string& conversation, const std::string& clientId,
                                   UltraIMDeliveryStatus status, const std::string& why) {
    if (!store_.UpdateStatus(conversation, clientId, status)) return;
    UltraIMEvent event;
    event.type = UltraIMEventType::MessageDelivered;
    event.providerId = providerId_;
    event.conversationId = conversation;
    event.message.providerId = providerId_;
    event.message.conversationId = conversation;
    event.message.clientMessageId = clientId;
    event.message.messageId = clientId;
    event.deliveryStatus = status;
    event.message.deliveryStatus = status;
    event.errorText = why;
    Emit(event);
}

void DirectProvider::PostToRelay(const std::vector<OutboxEntry>& copies) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || copies.empty()) return;
    JSONValue list = JSONValue::MakeArray();
    std::vector<OutboxEntry> sealed;
    std::vector<bool> kept;         // until its arrival is confirmed
    for (const auto& copy : copies) {
        Envelope envelope;
        if (!SealCopy(copy, envelope)) continue;
        JSONValue m = JSONValue::MakeObject();
        m.Set("to", JSONValue(UserOfAddress(copy.recipient)));
        m.Set("device", JSONValue(DeviceOfAddress(copy.recipient)));
        m.Set("message_id", JSONValue(copy.clientId));
        m.Set("conversation", JSONValue(copy.conversation));
        m.Set("envelope", JSONValue(envelope.ToJson()));
        list.Append(m);
        sealed.push_back(copy);
        kept.push_back(IsKeptUntilArrived(copy));
    }
    if (sealed.empty()) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& copy : sealed) attempts_[AttemptKey(copy.clientId, copy.recipient)].postedBy = relay;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("messages", list);
    relay->Request("POST", "/v1/messages", &body, [this, sealed, kept](const RelayResponse& r) {
        // The ID's address is to be confirmed first - one that was changed on
        // another device just now, say: nothing is lost, it goes after that.
        const bool waits = r.status == 403 && r.body["error"].GetString() == "email_not_confirmed";
        if (waits) NoteWaitsForEmail(true);
        const bool retry = r.status == 0 || r.status >= 500 || r.status == 401 || r.status == 429 || waits;
        // The relay refuses a request as a whole - for one recipient it does
        // not know (someone met on the local network, an ID of another
        // relay), or one envelope too large - which says nothing about the
        // other copies in it: they are posted again in smaller requests
        // (Pump), each recipient's on their own, then each copy alone.
        // (A group's copies are one message: they stand or fall together.)
        int splitTo = 0;
        if (!r.Ok() && !retry && sealed.size() > 1 && !IsGroupId(sealed.front().conversation)) {
            bool oneRecipient = true;
            for (const auto& copy : sealed)
                oneRecipient = oneRecipient && UserOfAddress(copy.recipient) == UserOfAddress(sealed.front().recipient);
            if (!oneRecipient) splitTo = 1;
            else if (r.status == 413) splitTo = 2;
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (const auto& copy : sealed) {
                const std::string key = AttemptKey(copy.clientId, copy.recipient);
                if (splitTo != 0) {
                    Attempt& attempt = attempts_[key];
                    attempt.postedBy.reset();
                    attempt.relaySplit = std::max(attempt.relaySplit, splitTo);
                } else if (r.Ok() || !retry) {
                    attempts_.erase(key);
                } else {
                    attempts_[key].postedBy.reset();
                }
            }
        }
        if (splitTo != 0) {
            Wake();
            return;
        }
        if (!r.Ok() && retry) return;      // stays in the outbox for the next pass
        // A device that left its owner's list meanwhile: the relay kept
        // nothing for it, and nothing is kept for it here.
        std::set<std::string> gone;
        for (const auto& taken : r.body["accepted"].GetElements()) {
            if (taken["gone"].GetBoolean(false))
                gone.insert(DeviceAddress(taken["to"].GetString(), taken["device"].GetString()));
        }
        // How far the list of each recipient's devices was when the relay
        // took their copies: who was linked by then, and not known here yet,
        // gets the message too - and one whose copy came too late for the
        // device it was for goes to the device that took its place.
        // (While the copies' rows are still here.)
        std::set<std::string> behind;
        if (r.Ok()) {
            std::set<std::string> noted;
            for (const auto& copy : sealed) {
                const std::string user = UserOfAddress(copy.recipient);
                const int64_t listSeq = r.body["devices"][user].GetInteger(-1);
                if (copy.listSeq < 0 || !noted.insert(AttemptKey(copy.clientId, user)).second) continue;
                if (NoteLeftBy(copy.clientId, user, listSeq, true)) behind.insert(user);
            }
        }
        for (size_t i = 0; i < sealed.size(); ++i) {
            if (r.Ok() && kept[i] && gone.count(sealed[i].recipient) == 0)
                store_.SettleOutbox(sealed[i].clientId, sealed[i].recipient, NowMs());
            else store_.RemoveOutbox(sealed[i].clientId, sealed[i].recipient);
        }
        if (r.Ok()) sentOverRelay_ += static_cast<int>(sealed.size());
        // Somebody's list of devices is further than the one their copies
        // were sealed by: it is read again. (For a message it is on the way
        // to devices of theirs: AskAboutWithheld asks.)
        std::set<std::string> asked = behind;
        for (const auto& copy : sealed) {
            const std::string user = UserOfAddress(copy.recipient);
            if (r.Ok() && asked.insert(user).second &&
                (gone.count(copy.recipient) != 0 || r.body["devices"][user].GetInteger(0) > DevicesOf(user).seq))
                RefreshDevices(user, nullptr, true);
        }
        for (const auto& copy : sealed) {
            if (r.Ok()) {
                NotePartLeft(copy.clientId);
                NotePictureLeft(copy.clientId, UserOfAddress(copy.recipient));
            } else {
                NotePictureRefused(copy.clientId, UserOfAddress(copy.recipient));
            }
        }
        // One mark per message (a group's copies share the client id; a
        // file's parts have ids of their own, which no message carries).
        std::set<std::string> marked;
        for (const auto& copy : sealed) {
            // (A copy for the owner's own device says nothing of whether the
            // message left for the person it was written to.)
            if (UserOfAddress(copy.recipient) == identity_.userId) continue;
            if (!marked.insert(copy.clientId).second) continue;
            const std::string local = IsGroupId(copy.conversation) ? copy.conversation : UserOfAddress(copy.recipient);
            MarkDelivered(local, copy.clientId, r.Ok() ? UltraIMDeliveryStatus::Sent : UltraIMDeliveryStatus::Failed,
                          r.Ok() ? std::string() : r.error);
        }
    });
}

std::shared_ptr<RelayClient> DirectProvider::Relay() const {
    std::lock_guard<std::mutex> lock(relayMutex_);
    return relay_;
}

void DirectProvider::Pump() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!identitySettled_ || (!relay && !lan_.IsRunning())) return;
    const int64_t now = NowMs();
    links_.ExpireStale(now, timings_.linkTimeoutMs);
    calls_.ExpireStale(now);
    CompletePendingAdds(now);
    TendSessions(now);
    AskAgain(now);
    AskAboutWithheld(now);

    // Whom a copy can be sealed for now, and whose prekeys the relay is to be
    // asked for first; a group's copies wait for all of theirs.
    std::map<std::string, Sealing> sealing;
    std::set<std::string> ask, waitingGroups;
    const auto sealingFor = [&](const std::string& to) {
        const auto it = sealing.find(to);
        return it != sealing.end() ? it->second : sealing[to] = SealingFor(to, now, ask);
    };
    std::map<std::string, std::vector<OutboxEntry>> groupCopies;   // client id -> copies
    std::vector<OutboxEntry> relayCopies;                          // 1:1 copies for the relay, one request
    // Copies of a request the relay refused (PostToRelay): by recipient,
    // or one by one.
    std::map<std::string, std::vector<OutboxEntry>> splitCopies;
    const std::vector<OutboxEntry> outbox = store_.Outbox();
    // An edit goes to a device after the message it changes: one that gets
    // there first changes nothing, and the old words would stay.
    const auto isEdit = [](const OutboxEntry& entry) { return entry.clientId.rfind("e-", 0) == 0; };
    std::set<std::string> stillHere;    // the copies of messages, while there is an edit
    if (std::any_of(outbox.begin(), outbox.end(), isEdit)) {
        for (const auto& entry : outbox) {
            if (entry.clientId.rfind("c-", 0) != 0) stillHere.insert(AttemptKey(entry.clientId, entry.recipient));
        }
    }
    for (const auto& entry : outbox) {
        if (isEdit(entry)) {
            UltraCanvas::JSONParseResult parsed;
            const JSONValue body = UltraCanvas::JSON::Parse(entry.body, &parsed);
            const JSONValue& edit = body["type"].GetString() == "own" ? body["body"] : body;    // (OwnCopyOf)
            if (stillHere.count(AttemptKey(edit["id"].GetString(), entry.recipient))) continue;
        }
        const std::string user = UserOfAddress(entry.recipient);
        if (waitsForEmail_ && user != identity_.userId) continue;       // until the address is confirmed
        if (KeyOf(user).empty()) {
            FetchUser(user, [this](bool known) { if (known) Wake(); });
            continue;
        }
        // For somebody whose devices were not known when it was written: a
        // copy for each of them now, or their list is asked for.
        if (DeviceOfAddress(entry.recipient).empty()) {
            const int64_t by = DevicesOf(user).seq;         // in this order: QueueForOwnDevices
            const std::vector<std::string> skipped = SkippedAddressesOf(user);
            const std::vector<std::string> addresses = AddressesOf(user);
            if (addresses.empty()) {
                RefreshDevices(user);
                continue;
            }
            store_.RemoveOutbox(entry.clientId, entry.recipient);
            HoldBack(entry.conversation, skipped, entry.clientId, entry.body, entry.timestampMs, by);
            for (const std::string& address : addresses) {
                OutboxEntry copy = entry;
                copy.recipient = address;
                copy.listSeq = IsKeptUntilArrived(entry) ? by : -1;
                store_.AddOutbox(copy);
            }
            Wake();
            continue;
        }
        Attempt attempt;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            attempt = attempts_[AttemptKey(entry.clientId, entry.recipient)];
        }
        if (relay && attempt.postedBy.lock() == relay) continue;

        if (IsGroupId(entry.conversation)) {
            const Sealing how = relay ? sealingFor(entry.recipient) : Sealing::Held;
            if (how == Sealing::Now) groupCopies[entry.clientId].push_back(entry);
            else if (how == Sealing::Asking) waitingGroups.insert(entry.clientId);
            continue;
        }

        // A direct link is between two devices: a copy goes over the link
        // to the device it is for, and through the relay while there is
        // none.
        if (links_.IsOpen(entry.recipient)) {
            if ((attempt.linkSentMs == 0 || now - attempt.linkSentMs > timings_.linkAckTimeoutMs) &&
                sealingFor(entry.recipient) == Sealing::Now) {
                Envelope envelope;
                if (SealCopy(entry, envelope)) {
                    UltraCanvas::JSONParseResult parsed;
                    JSONValue frame = JSONValue::MakeObject();
                    frame.Set("t", JSONValue("env"));
                    frame.Set("env", UltraCanvas::JSON::Parse(envelope.ToJson(), &parsed));
                    if (links_.Send(entry.recipient, UltraCanvas::JSON::Serialize(frame))) {
                        ++sentOverLink_;
                        std::lock_guard<std::mutex> lock(mutex_);
                        attempts_[AttemptKey(entry.clientId, entry.recipient)].linkSentMs = now;
                    }
                }
            }
            continue;
        }

        // Their being online says that one of their devices is: a link to
        // a device that does not answer is given up, and not tried again
        // for every message (MayTryLink).
        // (The owner's own device: when it is on the local network, which
        // carries the signalling the relay does not.)
        const bool online = (user == identity_.userId
                                 ? lan_.IsConnected(entry.recipient)
                                 : EffectivePresence(user) == UltraIMPresence::Online && IsAccepted(user)) &&
                            MayTryLink(entry.recipient, now);
        if (online) {
            if (!links_.Has(entry.recipient)) {
                std::lock_guard<std::mutex> lock(mutex_);
                ++linkAttempts_[entry.recipient];
            }
            links_.Ensure(entry.recipient);
        }
        // Without a relay a message waits in the outbox until the link is up.
        if (relay && (!online || now - entry.timestampMs > timings_.relayFallbackMs) &&
            sealingFor(entry.recipient) == Sealing::Now) {
            if (attempt.relaySplit == 0) relayCopies.push_back(entry);
            else if (attempt.relaySplit == 1) splitCopies[user].push_back(entry);
            else splitCopies[AttemptKey(entry.clientId, entry.recipient)].push_back(entry);
        }
    }
    if (relay) {
        // A file's parts go in a few requests, not one each.
        constexpr size_t kBatch = 64;
        const auto post = [this](const std::vector<OutboxEntry>& copies) {
            for (size_t at = 0; at < copies.size(); at += kBatch) {
                PostToRelay(std::vector<OutboxEntry>(copies.begin() + static_cast<std::ptrdiff_t>(at),
                                                     copies.begin() + static_cast<std::ptrdiff_t>(std::min(copies.size(), at + kBatch))));
            }
        };
        post(relayCopies);
        for (const auto& part : splitCopies) post(part.second);
        for (const auto& group : groupCopies) {
            if (waitingGroups.count(group.first) == 0) PostToRelay(group.second);
        }
        AskForPrekeys(ask);
    }
}

void DirectProvider::Wake() {
    std::lock_guard<std::mutex> lock(mutex_);
    woken_ = true;
    wake_.notify_all();
}

void DirectProvider::WorkerLoop() {
    std::vector<std::function<void()>> jobs;   // SignIn with a password, SetSignInProtection
    for (;;) {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait_for(lock, std::chrono::milliseconds(timings_.tickMs), [this]() { return stopping_ || woken_; });
            if (stopping_) return;
            woken_ = false;
            jobs.swap(jobs_);
        }
        for (auto& job : jobs) job();
        jobs.clear();
        TendLinking(NowMs());
        TendSession(NowMs());
        if (HasRelaySession()) NoteOnline(NowMs(), false);
        TendHistory(NowMs());
        TendHistoryAsks(NowMs());
        TendFiles(NowMs());
        Pump();
    }
}

} // namespace UltraIMDirect
