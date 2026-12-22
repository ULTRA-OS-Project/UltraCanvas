// Plugins/UltraIM/direct/DirectProvider.cpp
// ChatCube Direct - the ULTRA OS native messenger as an UltraIM provider
// Version: 0.1.13 - last online: the relay's last_seen on contacts and presence, SetLastSeenShared; a presence
//                   that changed while the relay's socket was closed is told when the contacts are read again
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
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "DirectProvider.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCrypt/OtpAuthUri.h"
#include "UltraCrypt/UltraOtp.h"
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

const char* const kDirectConversation = "dm";   // the envelope's conversation for 1:1
const char* const kGroupPrefix = "group:";

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

bool IsGroupId(const std::string& id) {
    return id.rfind(kGroupPrefix, 0) == 0;
}

std::string AttemptKey(const std::string& clientId, const std::string& recipient) {
    return clientId + "|" + recipient;
}

UltraIMPresence PresenceFrom(const std::string& text) {
    if (text == "online") return UltraIMPresence::Online;
    if (text == "offline") return UltraIMPresence::Offline;
    return UltraIMPresence::Unknown;
}


// A user id typed or pasted by a person: spaces and case do not matter.
std::string NormalizeUserId(const std::string& address) {
    std::string id;
    for (char c : address) {
        if (std::isspace(static_cast<unsigned char>(c)) || c == '-') continue;
        id += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (id.size() != 32) return std::string();
    for (char c : id) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) return std::string();
    }
    return id;
}

// ---- the account's sign-in -------------------------------------------------------
constexpr size_t kMinPasswordLength = 8;
constexpr int    kFreeCodeAttempts = 5;         // wrong codes before the first pause
constexpr int64_t kCodePauseSeconds = 30;       // doubled with each further wrong one
constexpr int64_t kMaxCodePauseSeconds = 15 * 60;

int64_t NowSeconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

long long SettingNumber(const std::string& text) {
    return text.empty() ? 0 : std::strtoll(text.c_str(), nullptr, 10);
}

std::string Trimmed(const std::string& text) {
    size_t first = 0, last = text.size();
    while (first < last && std::isspace(static_cast<unsigned char>(text[first]))) ++first;
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) --last;
    return text.substr(first, last - first);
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

UltraIMResult RelayError(const RelayResponse& r, UltraIMResultCode fallback) {
    UltraIMResultCode code = fallback;
    if (r.status == 0) code = UltraIMResultCode::NetworkError;
    else if (r.status == 401) code = UltraIMResultCode::NotAuthenticated;
    else if (r.status == 404) code = UltraIMResultCode::NotFound;
    else if (r.status == 403) code = UltraIMResultCode::PermissionDenied;
    else if (r.status == 429) code = UltraIMResultCode::RateLimited;
    return UltraIMResult::Error(code, r.error.empty() ? "The relay refused the request" : r.error);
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
    std::string error;
    if (!store_.Open(UltraCanvas::PathToUtf8(dir / "direct.sqlite3"), providerId_, error))
        return UltraIMResult::Error(UltraIMResultCode::PluginError, "Cannot open the message store: " + error);
    storeOpen_ = true;
    // The pictures first: they leave the media folder for one of their own.
    MovePicturesOutOfCache();
    MoveMediaOutOfCache();
    vault_ = UltraVault::DeviceKeyVault(UltraCanvas::PathToUtf8(dir),
                                        {"direct.vault", "com.cloverleaf.chatcube." + providerId_ + "."});

    auto sendSignal = [this](const std::string& to, const std::string& kind, const std::string& session,
                             const std::string& data) { return SendSignal(to, kind, session, data); };
    links_.sendSignal = sendSignal;
    calls_.sendSignal = sendSignal;
    calls_.emit = [this](const UltraIMEvent& event) { Emit(event); };
    calls_.SetProviderId(providerId_);
    lan_.onPeerUp = [this](const std::string& peer, const std::vector<uint8_t>& key, const std::string& name) {
        OnLanPeerUp(peer, key, name);
    };
    lan_.onPeerDown = [this](const std::string& peer) { EmitPresence(peer); };
    lan_.onFrame = [this](const std::string& peer, const JSONValue& frame) { OnLanFrame(peer, frame); };
    lan_.onNearbyChanged = [this]() {
        UltraIMEvent event;
        event.type = UltraIMEventType::NearbyChange;
        event.providerId = providerId_;
        Emit(event);
    };
    links_.onOpen = [this](const std::string& peer) {
        // Reachable directly: a picture the relay would not take for them
        // (someone on the local network only) can go now.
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
    links_.onClosed = [this](const std::string& peer) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& entry : attempts_) {
            if (entry.first.size() > peer.size() &&
                entry.first.compare(entry.first.size() - peer.size(), peer.size(), peer) == 0)
                entry.second.linkSentMs = 0;
        }
    };

    stopping_ = false;
    worker_ = std::thread([this]() { WorkerLoop(); });
    return UltraIMResult::Ok();
}

bool DirectProvider::SendSignal(const std::string& to, const std::string& kind, const std::string& session,
                                const std::string& data) {
    const std::string signature = Sign(identity_, SignalMessage(identity_.userId, to, session, kind, data));
    // The local network when they are on it: no server in between.
    if (lan_.IsConnected(to)) {
        JSONValue frame = JSONValue::MakeObject();
        frame.Set("t", JSONValue("signal"));
        frame.Set("kind", JSONValue(kind));
        frame.Set("session", JSONValue(session));
        frame.Set("d", JSONValue(data));
        frame.Set("s", JSONValue(signature));
        if (lan_.Send(to, frame)) return true;
    }
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return false;
    JSONValue payload = JSONValue::MakeObject();
    payload.Set("d", JSONValue(data));
    payload.Set("s", JSONValue(signature));
    JSONValue frame = JSONValue::MakeObject();
    frame.Set("type", JSONValue("signal"));
    frame.Set("to", JSONValue(to));
    frame.Set("kind", JSONValue(kind));
    frame.Set("session", JSONValue(session));
    frame.Set("payload", payload);
    return relay->SendFrame(frame);
}

void DirectProvider::Shutdown() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_ && !worker_.joinable()) return;
        stopping_ = true;
        wake_.notify_all();
    }
    if (worker_.joinable()) worker_.join();
    if (recoveryRelay_) {
        recoveryRelay_->Stop();
        recoveryRelay_.reset();
    }
    SignOut();
    if (storeOpen_) {
        store_.Close();
        storeOpen_ = false;
    }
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
    std::string secret, totp, profile;
    auto read = [&](UltraVault::DeviceKeyVault& v) {
        v.Retrieve("identity", secret);
        v.Retrieve("totp", totp);
        v.Retrieve("profile", profile);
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
    if (secret.empty()) {
        error.clear();
        return VaultOpen::Empty;
    }
    UltraCryptSecureBuffer buffer = SecretFromText(secret);
    Wipe(secret);
    if (!IdentityFromSecret(buffer, identity_, error)) return VaultOpen::Failed;
    std::lock_guard<std::mutex> lock(accountMutex_);
    vaultPassword_ = behindPassword ? password : std::string();
    totpSecret_ = totp.empty() ? UltraCryptSecureBuffer() : SecretFromText(totp);
    Wipe(totp);
    codeAccepted_ = totpSecret_.IsEmpty();
    if (!profile.empty()) {
        UltraCanvas::JSONParseResult parsed;
        const JSONValue json = UltraCanvas::JSON::Parse(profile, &parsed);
        if (parsed.success) {
            email_ = json["email"].GetString();
            phone_ = json["phone"].GetString();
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

bool DirectProvider::SaveProfile() {
    JSONValue json = JSONValue::MakeObject();
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        json.Set("email", JSONValue(email_));
        json.Set("phone", JSONValue(phone_));
    }
    const std::string text = UltraCanvas::JSON::Serialize(json);
    bool stored = false;
    WithVault([&](UltraVault::DeviceKeyVault& v) { stored = v.Store("profile", text); });
    return stored;
}

bool DirectProvider::HasStoredSession() const {
    auto* self = const_cast<DirectProvider*>(this);
    // An identity is a session: with a relay remembered, or for the local
    // network alone.
    if (!storeOpen_) return false;
    if (self->store_.GetSetting("relay_url").empty() && self->store_.GetSetting("local_network") != "1") return false;
    // Behind a password: the identity is there, SignIn asks for the password.
    if (vault_.NeedsPassphrase()) return true;
    bool has = false;
    self->vault_.Use([&](UltraVault::DeviceKeyVault& v) { has = v.Has("identity"); });
    return has;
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
    if (!identity_.IsValid() && !credentials.password.empty()) {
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
    const std::string relayUrl = credentials.server.empty() ? store_.GetSetting("relay_url") : credentials.server;
    if (credentials.localNetwork) store_.SetSetting("local_network", "1");
    lanOn_ = relayUrl.empty() || store_.GetSetting("local_network") == "1";
    if (relayUrl.empty()) store_.SetSetting("local_network", "1");

    std::string error;
    if (!identity_.IsValid()) {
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
                store_.SetSetting("signin_code", "0");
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
                              static_cast<uint64_t>(SettingNumber(store_.GetSetting("totp_last_step"))), step, error);
            if (right) codeAccepted_ = true;
        }
        if (!right) {
            ask(UltraIMAuthStep::Code, UltraIMResultCode::AuthFailed, error);
            return;
        }
        store_.SetSetting("totp_last_step", std::to_string(step));
    }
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
    displayName_ = !credentials.displayName.empty() ? credentials.displayName : store_.GetSetting("display_name");
    if (displayName_.empty()) displayName_ = "ChatCube user";
    store_.SetSetting("display_name", displayName_);
    links_.SetLocalUserId(identity_.userId);
    calls_.SetLocalUserId(identity_.userId);

    if (lanOn_ && !StartLan(error)) {
        // Without a relay that is the end of it; with one, the relay still works.
        if (relayUrl.empty()) {
            SetState(UltraIMConnectionState::Error, error);
            finish(UltraIMResult::Error(UltraIMResultCode::NetworkError, error));
            return;
        }
    }
    if (relayUrl.empty()) {
        SetState(UltraIMConnectionState::Connected);
        finish(UltraIMResult::Ok());
        Wake();
        return;
    }

    auto relayOwner = std::make_shared<RelayClient>();
    {
        std::lock_guard<std::mutex> lock(relayMutex_);
        relay_ = relayOwner;
    }
    // The sign-in chain below runs inside this client's own callbacks, which
    // Stop() waits for, so a raw pointer is valid wherever it is used.
    RelayClient* relay = relayOwner.get();
    relay->SetBaseUrl(relayUrl);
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
    };
    SetState(UltraIMConnectionState::Connecting);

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
    relay->Request("POST", "/v1/register", &reg, [this, relay, finish, fail](const RelayResponse& r) {
        if (!r.Ok()) return fail(r);
        JSONValue challenge = JSONValue::MakeObject();
        challenge.Set("user_id", JSONValue(identity_.userId));
        relay->Request("POST", "/v1/login/challenge", &challenge,
                       [this, relay, finish, fail](const RelayResponse& c) {
            if (!c.Ok()) return fail(c);
            const std::string nonce = c.body["nonce"].GetString();
            JSONValue login = JSONValue::MakeObject();
            login.Set("user_id", JSONValue(identity_.userId));
            login.Set("nonce", JSONValue(nonce));
            login.Set("signature", JSONValue(Sign(identity_, LoginMessage(nonce))));
            relay->Request("POST", "/v1/login", &login, [this, relay, finish, fail](const RelayResponse& l) {
                if (!l.Ok()) return fail(l);
                relay->SetToken(l.body["token"].GetString());
                // Where the relay settled: https:// for a bare host, the
                // target of a redirect - so the next start goes straight there.
                store_.SetSetting("relay_url", relay->GetBaseUrl());
                SetState(UltraIMConnectionState::Connected);
                finish(UltraIMResult::Ok());
                AfterLogin();
            });
        });
    });
}

void DirectProvider::RefreshContacts() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return;
    relay->Request("GET", "/v1/contacts", nullptr, [this](const RelayResponse& r) {
        if (!r.Ok()) return;
        for (const auto& c : r.body["contacts"].GetElements()) {
            StoredContact contact;
            contact.userId = c["user_id"].GetString();
            contact.displayName = c["display_name"].GetString();
            contact.publicKey = c["public_key"].GetString();
            contact.presence = PresenceFrom(c["presence"].GetString());
            if (UserIdFor(FromBase64(contact.publicKey)) != contact.userId) continue;
            store_.UpsertContact(contact);
            const bool changed = NotePresence(contact.userId, c["presence"].GetString(), c);
            EnsureDirectConversation(contact.userId);
            // Who came or went while the socket was closed: no frame said so.
            if (changed) EmitPresence(contact.userId);
        }
        // Contacts from before a picture was set, or before pictures were sent.
        SharePicture();
        Wake();
    });
}

void DirectProvider::AfterLogin() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return;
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
    // for them alone): sent at every sign-in, so a profile made while the
    // relay was away, or before it was set, gets there.
    bool hasRecovery = false;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        hasRecovery = !email_.empty() || !phone_.empty();
    }
    if (hasRecovery) SendProfileToRelay(nullptr);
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
    body.Set("display_name", JSONValue(displayName_));
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        body.Set("email", JSONValue(email_));
        body.Set("phone", JSONValue(phone_));
    }
    relay->Request("PUT", "/v1/profile", &body, [onDone](const RelayResponse& r) {
        if (!onDone) return;
        // Out of reach (no answer at all) is no refusal: the profile is
        // stored here, and the next sign-in sends it - as with no session.
        onDone(r.Ok() || r.status == 0 ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::InvalidArgument));
    });
}

void DirectProvider::FetchAccountProfile(UltraIMAccountProfileCallback onResult) {
    if (!onResult) return;
    if (!identity_.IsValid()) {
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
    profile.pictureSupported = true;
    profile.picturePath = store_.GetSetting("picture_path");
    // What only the relay knows: whether the codes came back, and recovery.
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession()) {
        onResult(UltraIMResult::Ok(), profile);
        return;
    }
    relay->Request("GET", "/v1/profile", nullptr, [onResult, profile](const RelayResponse& r) mutable {
        if (r.Ok()) {
            profile.emailVerified = r.body["email_verified"].GetBoolean();
            profile.phoneVerified = r.body["phone_verified"].GetBoolean();
            profile.recoveryAvailable = r.body["recovery_available"].GetBoolean();
            profile.phoneCodesAvailable = r.body["phone_codes_available"].GetBoolean();
            profile.recoveryEnabled = r.body["recovery_enabled"].GetBoolean();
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
        finish(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::InvalidArgument));
    });
}

void DirectProvider::SetRecoveryEnabled(bool enabled, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!identity_.IsValid() || !relay || !HasRelaySession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "The relay is not connected"));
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
    if (!identity_.IsValid() || !relay || !HasRelaySession()) {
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
    if (identity_.IsValid() || vault_.NeedsPassphrase()) return true;
    bool has = false;
    vault_.Use([&](UltraVault::DeviceKeyVault& v) { has = v.Has("identity"); });
    return has;
}

void DirectProvider::StartRecovery(const std::string& server, const std::string& address,
                                   UltraIMRecoveryChallengeCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r, const UltraIMRecoveryChallenge& c) {
        if (onResult) onResult(r, c);
    };
    if (HasIdentityHere()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "This computer has a ChatCube ID already - recovery puts one on a computer "
                                    "without one"), {});
        return;
    }
    const std::string url = Trimmed(server).empty() ? store_.GetSetting("relay_url") : Trimmed(server);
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
    JSONValue body = JSONValue::MakeObject();
    body.Set("address", JSONValue(Trimmed(address)));
    recoveryId_.clear();
    Wipe(recoveryPollToken_);
    recoveryRelay_->Request("POST", "/v1/recovery/start", &body, [this, finish](const RelayResponse& r) {
        if (!r.Ok()) {
            if (r.status == 503)
                return finish(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                                   "This relay offers no account recovery"), {});
            return finish(RelayError(r, UltraIMResultCode::InvalidArgument), {});
        }
        UltraIMRecoveryChallenge challenge;
        challenge.recoveryId = r.body["recovery_id"].GetString();
        challenge.expiresInSeconds = static_cast<int>(r.body["expires_in"].GetInteger());
        recoveryId_ = challenge.recoveryId;
        recoveryPollToken_ = r.body["poll_token"].GetString();
        finish(UltraIMResult::Ok(), challenge);
    });
}

void DirectProvider::FinishRecovery(const UltraIMRecoveryAnswer& answer, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (HasIdentityHere()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "This computer has a ChatCube ID already"));
        return;
    }
    // Only the recovery this computer started (the client it made, which has
    // followed any redirect, and the poll token the relay gave it).
    if (!recoveryRelay_ || recoveryPollToken_.empty() || answer.recoveryId != recoveryId_) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Start the recovery first"));
        return;
    }
    RelayClient* relay = recoveryRelay_.get();      // its callbacks run before Stop() returns
    JSONValue body = JSONValue::MakeObject();
    body.Set("recovery_id", JSONValue(recoveryId_));
    body.Set("poll_token", JSONValue(recoveryPollToken_));
    relay->Request("POST", "/v1/recovery/poll", &body, [this, relay, finish](const RelayResponse& r) {
        if (r.status == 202)
            return finish(UltraIMResult::Error(UltraIMResultCode::NeedsInput,
                                               "Open the link we e-mailed you and confirm there"));
        if (!r.Ok()) {
            if (r.status == 410) {
                recoveryId_.clear();
                Wipe(recoveryPollToken_);
                return finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed,
                                                   "The recovery has expired - start again"));
            }
            return finish(RelayError(r, UltraIMResultCode::NetworkError));
        }
        recoveryId_.clear();
        Wipe(recoveryPollToken_);
        std::string secret = r.body["secret_key"].GetString();
        UltraCryptSecureBuffer buffer = SecretFromText(secret);
        Wipe(secret);
        Identity recovered;
        std::string error;
        if (buffer.GetSize() != 64 || !IdentityFromSecret(buffer, recovered, error) ||
            recovered.userId != r.body["user_id"].GetString()) {
            return finish(UltraIMResult::Error(UltraIMResultCode::PluginError,
                                               "The relay gave back a key that is not this ID's"));
        }
        if (HasIdentityHere())
            return finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                               "This computer has a ChatCube ID already"));
        // Stored as if it had been made here: the device key opens the vault,
        // no password and no code yet - those are this computer's to choose.
        identity_ = std::move(recovered);
        if (!SaveIdentity()) {
            identity_ = Identity();
            return finish(UltraIMResult::Error(UltraIMResultCode::PluginError, "The ID could not be stored"));
        }
        {
            std::lock_guard<std::mutex> lock(accountMutex_);
            email_ = r.body["email"].GetString();
            phone_ = r.body["phone"].GetString();
            vaultPassword_.clear();
            codeAccepted_ = true;
        }
        SaveProfile();
        displayName_ = r.body["display_name"].GetString();
        store_.SetSetting("display_name", displayName_);
        store_.SetSetting("relay_url", relay->GetBaseUrl());
        store_.SetSetting("signin_code", "0");
        store_.SetSetting("totp_last_step", "0");
        finish(UltraIMResult::Ok());
    });
}

void DirectProvider::UpdateAccountProfile(const UltraIMAccountProfile& profile, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!identity_.IsValid()) {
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
    displayName_ = name;
    store_.SetSetting("display_name", name);
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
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
    if (identity_.IsValid()) {
        std::lock_guard<std::mutex> lock(accountMutex_);
        code = !totpSecret_.IsEmpty();
    } else {
        // Before the vault is open: what the last change said (the vault
        // itself decides - a code is asked for whenever it holds a secret).
        code = const_cast<DirectProvider*>(this)->store_.GetSetting("signin_code") == "1";
    }
    if (password && code) return UltraIMSignInProtection::PasswordAndAuthenticatorCode;
    if (password) return UltraIMSignInProtection::Password;
    if (code) return UltraIMSignInProtection::AuthenticatorCode;
    return UltraIMSignInProtection::DeviceKey;
}

UltraIMResult DirectProvider::StartAuthenticatorSetup(std::string& outOtpAuthUri) {
    outOtpAuthUri.clear();
    if (!identity_.IsValid())
        return UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in");
    namespace Otp = UltraCanvas::Otp;
    UltraCryptSecureBuffer secret;
    const Otp::Result made = Otp::NewTotpSecret(secret);
    if (!made) return UltraIMResult::Error(UltraIMResultCode::PluginError, "No authenticator secret: " + made.message);
    Otp::Parameters params;                 // TOTP, SHA-1, 6 digits, 30 s: what every authenticator reads
    params.issuer = "ChatCube";
    // The name the authenticator lists it under: the person's, and the
    // start of the ID so two identities on one phone differ.
    std::string account;
    for (const char c : displayName_)
        if (c != ':' && static_cast<unsigned char>(c) >= 0x20) account += c;
    account = Trimmed(account);
    account += (account.empty() ? "" : " ") + ("(" + identity_.userId.substr(0, 8) + ")");
    params.accountName = account;
    const Otp::Result built = Otp::BuildOtpAuthUri(params, secret, outOtpAuthUri);
    if (!built) return UltraIMResult::Error(UltraIMResultCode::PluginError, built.message);
    std::lock_guard<std::mutex> lock(accountMutex_);
    pendingTotp_ = std::move(secret);
    return UltraIMResult::Ok();
}

bool DirectProvider::CheckCode(const UltraCryptSecureBuffer& secret, const std::string& code, uint64_t lastStep,
                               uint64_t& outStep, std::string& error) {
    const int64_t now = NowSeconds();
    const int64_t pausedUntil = SettingNumber(store_.GetSetting("code_paused_until"));
    if (now < pausedUntil) {
        error = "Too many wrong codes - try again in " + std::to_string(pausedUntil - now) + " seconds";
        return false;
    }
    UltraCanvas::Otp::Parameters params;
    const UltraCanvas::Otp::Result r = UltraCanvas::Otp::VerifyTotp(secret, params, now, code, 1, lastStep, outStep);
    if (r) {
        store_.SetSetting("code_failures", "0");
        return true;
    }
    const long long failures = SettingNumber(store_.GetSetting("code_failures")) + 1;
    store_.SetSetting("code_failures", std::to_string(failures));
    if (failures >= kFreeCodeAttempts) {
        const long long extra = std::min<long long>(failures - kFreeCodeAttempts, 10);
        const int64_t pause = std::min<int64_t>(kCodePauseSeconds << extra, kMaxCodePauseSeconds);
        store_.SetSetting("code_paused_until", std::to_string(now + pause));
        error = "That is not the code - try again in " + std::to_string(pause) + " seconds";
    } else {
        error = "That is not the code your authenticator shows for ChatCube - type the one it shows now";
    }
    return false;
}

void DirectProvider::SetSignInProtection(const UltraIMProtectionChange& change, UltraIMResultCallback onResult) {
    if (!identity_.IsValid()) {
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
                const uint64_t last = static_cast<uint64_t>(SettingNumber(store_.GetSetting("totp_last_step")));
                if (CheckCode(totpSecret_, change.currentCode, last, step, error))
                    store_.SetSetting("totp_last_step", std::to_string(step));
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
    store_.SetSetting("signin_code", hasCode ? "1" : "0");
    if (newAuthenticator) store_.SetSetting("totp_last_step", std::to_string(newStep));
    if (!hasCode) store_.SetSetting("totp_last_step", "0");
    finish(UltraIMResult::Ok());
}

void DirectProvider::SignOut() {
    calls_.EndAll("signed out");      // while the relay and the local network can still carry the hang-ups
    links_.CloseAll();
    lan_.Stop();
    std::shared_ptr<RelayClient> relay;
    {
        std::lock_guard<std::mutex> lock(relayMutex_);
        relay.swap(relay_);
    }
    if (relay) relay->Stop();
    std::vector<PendingAdd> unanswered;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        attempts_.clear();
        presence_.clear();
        lastSeen_.clear();
        lanKeys_.clear();
        pictureRefused_.clear();
        pictureAsked_.clear();
        pictureRequestedMs_.clear();
        unanswered.swap(pendingAdds_);
    }
    keyRing_.Clear();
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
    if (lan_.IsConnected(userId)) return UltraIMPresence::Online;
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

bool DirectProvider::NotePresence(const std::string& userId, const std::string& status, const JSONValue& record) {
    const UltraIMPresence presence = PresenceFrom(status);
    const int64_t lastSeen = std::max<int64_t>(0, record["last_seen"].GetInteger(0)) * 1000;
    std::lock_guard<std::mutex> lock(mutex_);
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
    if (!lan_.Start(&identity_, displayName_, true, timings_.lanDiscoveryMs, error)) return false;
    std::set<std::string> wanted;
    for (const auto& c : store_.ListContacts()) wanted.insert(c.userId);
    lan_.SetWanted(wanted);
    return true;
}

void DirectProvider::OnLanPeerUp(const std::string& peerId, const std::vector<uint8_t>& key, const std::string& name) {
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
    EmitPresence(peerId);
    UltraIMEvent event;
    event.type = UltraIMEventType::NearbyChange;
    event.providerId = providerId_;
    Emit(event);
}

void DirectProvider::OnLanFrame(const std::string& peerId, const JSONValue& frame) {
    // A ChatCube nearby added us (TellLanContactAdded): the connection proved
    // its key, so it becomes a contact, with its chat.
    if (frame["t"].GetString() == "contact") {
        UltraIMConversation existing;
        if (!store_.GetConversation(peerId, existing)) StoreLanContact(peerId);
        return;
    }
    if (frame["t"].GetString() != "signal") return;
    const std::string kind = frame["kind"].GetString();
    const std::string session = frame["session"].GetString();
    const std::string data = frame["d"].GetString();
    // Signed like the relay's signals: the connection proved who it is, the
    // signature proves this message.
    if (!Verify(KeyOf(peerId), SignalMessage(peerId, identity_.userId, session, kind, data), frame["s"].GetString()))
        return;
    if (CallManager::IsCallSession(session)) calls_.HandleSignal(peerId, kind, session, data);
    else links_.HandleSignal(peerId, kind, session, data);
}

UltraIMConversation DirectProvider::StoreLanContact(const std::string& userId) {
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
    lan_.AddWanted(userId);
    return EnsureDirectConversation(userId);
}

void DirectProvider::TellLanContactAdded(const std::string& userId) {
    JSONValue frame = JSONValue::MakeObject();
    frame.Set("t", JSONValue("contact"));
    lan_.Send(userId, frame);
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
        p.onResult(UltraIMResult::Ok(), StoreLanContact(p.userId));
        TellLanContactAdded(p.userId);
    }
    for (auto& p : expired)
        p.onResult(UltraIMResult::Error(UltraIMResultCode::Timeout, "That ChatCube did not answer on this network"), {});
}

void DirectProvider::FetchNearbyContacts(UltraIMContactsCallback onResult) {
    std::vector<UltraIMContact> out;
    std::set<std::string> seen;
    auto add = [&](const std::string& id, const std::string& name) {
        StoredContact existing;
        if (id == identity_.userId || seen.count(id) || store_.GetContact(id, existing)) return;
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
        if (lan_.IsConnected(p.first)) add(p.first, p.second);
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
        onDone(true);
    });
}

UltraIMConversation DirectProvider::EnsureDirectConversation(const std::string& userId) {
    // A contact (added by us, or who added us) has the owner's picture once;
    // someone who only wrote to us does not.
    SharePictureWith(userId);
    UltraIMConversation conversation;
    if (store_.GetConversation(userId, conversation)) {
        // Handed back to whoever asked (AddContact), not through Emit: with
        // the contact's picture, or the host's row for it loses its own.
        FillPictures(conversation);
        return conversation;
    }
    StoredContact contact;
    store_.GetContact(userId, contact);
    conversation.conversationId = userId;
    conversation.providerId = providerId_;
    conversation.title = contact.displayName.empty() ? userId.substr(0, 8) : contact.displayName;
    conversation.directContactId = userId;
    conversation.memberIds = {identity_.userId, userId};
    store_.UpsertConversation(conversation);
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

UltraIMConversation DirectProvider::UpsertGroup(const JSONValue& group) {
    const std::string id = group["conversation"].GetString();
    if (!IsGroupId(id)) return {};
    const bool removed = group["removed"].GetBoolean(false);
    // The relay's pushes (the socket's thread) and its replies to our own
    // requests (UltraNet's request thread) arrive in no set order. From
    // relay 1.6 each record carries the group's revision, one more with
    // every change: one older than the newest we applied is dropped, and so
    // is a record at the revision of our removal from the group, which the
    // others' record of that same change would otherwise undo. A relay
    // before 1.6 sends none (0), and every record is applied as it comes.
    // The check and the write are one step under groupOrderMutex_, or two
    // records could both pass the check and the older be written last.
    std::unique_lock<std::mutex> order(groupOrderMutex_);
    const int64_t revision = group["revision"].GetInteger(0);
    if (revision > 0) {
        GroupRevision& newest = groupRevisions_[id];
        const bool stale = revision < newest.revision ||
                           (revision == newest.revision && newest.removed && !removed);
        if (stale) {
            order.unlock();
            // What we hold is newer: the caller is told that.
            UltraIMConversation current;
            if (!store_.GetConversation(id, current)) return {};
            FillGroupDetails(current);
            return current;
        }
        newest.revision = revision;
        newest.removed = removed;
    }
    if (removed) {
        store_.RemoveConversation(id);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            groupOwners_.erase(id);
            publicGroups_.erase(id);
            groupDescriptions_.erase(id);
        }
        order.unlock();
        EmitRemoved(id);
        return {};
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        groupOwners_[id] = group["owner"].GetString();
        if (group["public"].GetBoolean(false)) publicGroups_.insert(id);
        else publicGroups_.erase(id);
        groupDescriptions_[id] = group["description"].GetString();
    }
    UltraIMConversation conversation;
    store_.GetConversation(id, conversation);
    conversation.conversationId = id;
    conversation.providerId = providerId_;
    conversation.title = group["title"].GetString();
    conversation.isGroup = true;
    conversation.memberIds.clear();
    for (const auto& m : group["members"].GetElements()) conversation.memberIds.push_back(m.GetString());
    store_.UpsertConversation(conversation);
    store_.GetConversation(id, conversation);
    order.unlock();
    // What this record says wins over the re-read: with a relay before 1.6
    // nothing orders the records, and an older one applied after our write
    // would otherwise be read back - a rename's caller then told the old
    // title. (The store ends right either way: the relay pushes the new
    // state too, in order on the socket.)
    conversation.title = group["title"].GetString();
    conversation.isGroup = true;
    conversation.memberIds.clear();
    for (const auto& m : group["members"].GetElements()) conversation.memberIds.push_back(m.GetString());
    FillGroupDetails(conversation);
    conversation.ownerId = group["owner"].GetString();
    conversation.isPublic = group["public"].GetBoolean(false);
    conversation.description = group["description"].GetString();
    // A member we have no key for yet: fetched, and the group told again
    // with their name once it is here.
    for (const auto& member : conversation.memberIds) {
        if (member == identity_.userId || !KeyOf(member).empty()) continue;
        FetchUser(member, [this, id](bool known) {
            if (known) EmitGroup(id);
        });
    }
    UltraIMEvent event;
    event.type = UltraIMEventType::ConversationUpdate;
    event.providerId = providerId_;
    event.conversationId = id;
    event.conversation = conversation;
    Emit(event);
    return conversation;
}

void DirectProvider::RefreshGroups() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return;
    relay->Request("GET", "/v1/groups", nullptr, [this](const RelayResponse& r) {
        if (!r.Ok()) return;
        for (const auto& g : r.body["groups"].GetElements()) UpsertGroup(g);
        Wake();
    });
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
    for (const auto& c : store_.ListContacts()) {
        UltraIMContact contact;
        contact.contactId = c.userId;
        contact.providerId = providerId_;
        contact.displayName = c.displayName;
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
        onResult(UltraIMResult::Ok(), StoreLanContact(userId));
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
    relay->Request("PUT", "/v1/contacts/" + userId, nullptr, [this, userId, onResult](const RelayResponse& r) {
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
        NotePresence(userId, r.body["presence"].GetString(), r.body);
        if (lanOn_) lan_.AddWanted(userId);
        onResult(UltraIMResult::Ok(), EnsureDirectConversation(userId));
    });
}

void DirectProvider::CreateGroup(const std::string& title, const std::vector<std::string>& memberIds,
                                 UltraIMConversationCallback onResult) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (state_ != UltraIMConnectionState::Connected) {
        onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in"), {});
        return;
    }
    if (!relay) {
        onResult(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                      "Groups need a relay server - this ChatCube uses the local network only"), {});
        return;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("title", JSONValue(title));
    JSONValue members = JSONValue::MakeArray();
    for (const auto& m : memberIds) members.Append(JSONValue(m));
    body.Set("members", members);
    relay->Request("POST", "/v1/groups", &body, [this, onResult](const RelayResponse& r) {
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        onResult(UltraIMResult::Ok(), UpsertGroup(r.body));
    });
}

void DirectProvider::FillGroupDetails(UltraIMConversation& conversation) {
    if (!conversation.isGroup) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto found = groupOwners_.find(conversation.conversationId);
        if (found != groupOwners_.end()) conversation.ownerId = found->second;
        conversation.isPublic = publicGroups_.count(conversation.conversationId) > 0;
        const auto described = groupDescriptions_.find(conversation.conversationId);
        if (described != groupDescriptions_.end()) conversation.description = described->second;
    }
    for (const std::string& member : conversation.memberIds) {
        StoredContact contact;
        if (member == identity_.userId) {
            if (!displayName_.empty()) conversation.memberNames[member] = displayName_;
        } else if (store_.GetContact(member, contact) && !contact.displayName.empty()) {
            conversation.memberNames[member] = contact.displayName;
        }
    }
}

void DirectProvider::EmitGroup(const std::string& conversationId) {
    UltraIMEvent event;
    event.type = UltraIMEventType::ConversationUpdate;
    event.providerId = providerId_;
    event.conversationId = conversationId;
    if (!store_.GetConversation(conversationId, event.conversation)) return;
    FillGroupDetails(event.conversation);
    Emit(event);
}

void DirectProvider::EmitRemoved(const std::string& conversationId) {
    UltraIMEvent event;
    event.type = UltraIMEventType::ConversationRemove;
    event.providerId = providerId_;
    event.conversationId = conversationId;
    Emit(event);
}

UltraIMResult DirectProvider::GroupRequestTarget(const std::string& conversationId,
                                                 std::shared_ptr<RelayClient>& relay, std::string& groupId) const {
    if (!IsGroupId(conversationId))
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a group");
    if (state_ != UltraIMConnectionState::Connected)
        return UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in");
    relay = Relay();
    if (!relay)
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                    "Groups need a relay server - this ChatCube uses the local network only");
    groupId = conversationId.substr(std::string(kGroupPrefix).size());
    return UltraIMResult::Ok();
}

void DirectProvider::RenameGroup(const std::string& conversationId, const std::string& title,
                                 UltraIMConversationCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    JSONValue body = JSONValue::MakeObject();
    body.Set("title", JSONValue(title));
    relay->Request("PATCH", "/v1/groups/" + groupId, &body, [this, onResult](const RelayResponse& r) {
        // A relay before 1.3.0 has the group's address for GET alone.
        if (r.status == 405)
            return onResult(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                                 "This relay cannot rename groups yet - it needs ChatCube relay 1.3.0 "
                                                 "or later (its operator updates it)"), {});
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        onResult(UltraIMResult::Ok(), UpsertGroup(r.body));
    });
}

void DirectProvider::AddGroupMembers(const std::string& conversationId, const std::vector<std::string>& memberIds,
                                     UltraIMConversationCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    std::vector<std::string> ids;
    for (const std::string& address : memberIds) {
        const std::string id = NormalizeUserId(address);
        if (id.empty())
            return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                                 address + " is not a ChatCube ID (32 hexadecimal characters)"), {});
        ids.push_back(id);
    }
    AddMembersFrom(relay, groupId, conversationId, ids, 0, onResult);
}

void DirectProvider::AddMembersFrom(std::shared_ptr<RelayClient> relay, std::string groupId,
                                    std::string conversationId, std::vector<std::string> ids, size_t index,
                                    UltraIMConversationCallback onResult) {
    if (index >= ids.size()) {
        UltraIMConversation conversation;
        store_.GetConversation(conversationId, conversation);
        FillGroupDetails(conversation);
        onResult(UltraIMResult::Ok(), conversation);
        return;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("user_id", JSONValue(ids[index]));
    relay->Request("POST", "/v1/groups/" + groupId + "/members", &body,
                   [this, relay, groupId, conversationId, ids, index, onResult](const RelayResponse& r) {
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        const UltraIMConversation conversation = UpsertGroup(r.body);
        // The last member's reply is the group as it now is: reported as
        // the relay gave it, not read back from the store (see UpsertGroup).
        if (index + 1 >= ids.size()) return onResult(UltraIMResult::Ok(), conversation);
        AddMembersFrom(relay, groupId, conversationId, ids, index + 1, onResult);
    });
}

void DirectProvider::RemoveGroupMember(const std::string& conversationId, const std::string& memberId,
                                       UltraIMResultCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target);
    const std::string id = NormalizeUserId(memberId);
    if (id.empty())
        return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a ChatCube ID"));
    if (id == identity_.userId) return LeaveConversation(conversationId, onResult);
    // The relay tells every member, this device too (group.update).
    relay->Request("DELETE", "/v1/groups/" + groupId + "/members/" + id, nullptr, [onResult](const RelayResponse& r) {
        onResult(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::Unknown));
    });
}

void DirectProvider::LeaveConversation(const std::string& conversationId, UltraIMResultCallback onResult) {
    if (!IsGroupId(conversationId)) {
        // A 1:1 conversation is this device's alone: deleted here, the
        // contact kept (a new message from them starts it again).
        if (!store_.RemoveConversation(conversationId))
            return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "No such conversation"));
        EmitRemoved(conversationId);
        return onResult(UltraIMResult::Ok());
    }
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target);
    relay->Request("DELETE", "/v1/groups/" + groupId + "/members/" + identity_.userId, nullptr,
                   [this, conversationId, onResult](const RelayResponse& r) {
        // Gone already (the last member left, or we were taken out) is gone.
        if (!r.Ok() && r.status != 404) return onResult(RelayError(r, UltraIMResultCode::Unknown));
        store_.RemoveConversation(conversationId);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            groupOwners_.erase(conversationId);
            publicGroups_.erase(conversationId);
            groupDescriptions_.erase(conversationId);
        }
        EmitRemoved(conversationId);
        onResult(UltraIMResult::Ok());
    });
}

// ---- public groups -------------------------------------------------------------

namespace {
// A relay before 1.5 has no public groups: it does not know the address.
// An address the relay does not have answers 404 with the generic "error"
// (405 when it has the address for another method); its own refusals name theirs.
bool RelayLacksIt(const RelayResponse& r) {
    return r.status == 405 || (r.status == 404 && r.body["error"].GetString() == "error");
}

UltraIMResult NoPublicGroupsYet() {
    return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                "This relay has no public groups yet - it needs ChatCube relay 1.5 or later "
                                "(its operator updates it)");
}
} // namespace

void DirectProvider::FetchPublicGroups(const std::string& query, UltraIMPublicGroupsCallback onResult) {
    if (state_ != UltraIMConnectionState::Connected)
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in"), {});
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay)
        return onResult(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                             "Groups need a relay server - this ChatCube uses the local network only"),
                        {});
    relay->Request("GET", "/v1/public-groups?q=" + UltraNet_UrlEncode(query), nullptr,
                   [onResult](const RelayResponse& r) {
        if (r.status == 404 || r.status == 405) return onResult(NoPublicGroupsYet(), {});
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        std::vector<UltraIMPublicGroup> groups;
        for (const auto& g : r.body["groups"].GetElements()) {
            UltraIMPublicGroup group;
            group.conversationId = g["conversation"].GetString();
            if (!IsGroupId(group.conversationId)) continue;
            group.title = g["title"].GetString();
            group.description = g["description"].GetString();
            group.ownerId = g["owner"].GetString();
            group.memberCount = static_cast<int>(g["member_count"].GetInteger(0));
            group.joined = g["joined"].GetBoolean(false);
            groups.push_back(group);
        }
        onResult(UltraIMResult::Ok(), groups);
    });
}

void DirectProvider::JoinGroup(const std::string& conversationId, UltraIMConversationCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    relay->Request("POST", "/v1/groups/" + groupId + "/join", nullptr,
                   [this, onResult](const RelayResponse& r) {
        if (r.status == 405) return onResult(NoPublicGroupsYet(), {});
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 "The group's owner took you out of this group"), {});
        if (r.status == 404)
            return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "The group is not public any more"), {});
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        // The members' keys come with UpsertGroup (fetched when missing):
        // what we send there is sealed for each of them.
        onResult(UltraIMResult::Ok(), UpsertGroup(r.body));
    });
}

void DirectProvider::SetGroupDescription(const std::string& conversationId, const std::string& description,
                                         UltraIMConversationCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    if (description.size() > 500)
        return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                             "A description holds at most 500 characters"), {});
    JSONValue body = JSONValue::MakeObject();
    body.Set("description", JSONValue(description));
    relay->Request("PATCH", "/v1/groups/" + groupId, &body, [this, onResult](const RelayResponse& r) {
        if (r.status == 405 || r.status == 422)
            return onResult(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                                 "This relay keeps no group descriptions yet - it needs ChatCube "
                                                 "relay 1.5 or later (its operator updates it)"), {});
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 "Only the owner changes a public group's description"), {});
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        onResult(UltraIMResult::Ok(), UpsertGroup(r.body));
    });
}

void DirectProvider::BlockGroupMember(const std::string& conversationId, const std::string& memberId,
                                      UltraIMResultCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target);
    const std::string id = NormalizeUserId(memberId);
    if (id.empty()) return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a ChatCube ID"));
    // The relay takes them out and tells every member (group.update).
    relay->Request("PUT", "/v1/groups/" + groupId + "/blocked/" + id, nullptr, [onResult](const RelayResponse& r) {
        if (RelayLacksIt(r)) return onResult(NoPublicGroupsYet());
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied, "Only the group's owner blocks"));
        onResult(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::Unknown));
    });
}

void DirectProvider::UnblockGroupMember(const std::string& conversationId, const std::string& memberId,
                                        UltraIMResultCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target);
    const std::string id = NormalizeUserId(memberId);
    if (id.empty()) return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a ChatCube ID"));
    relay->Request("DELETE", "/v1/groups/" + groupId + "/blocked/" + id, nullptr, [onResult](const RelayResponse& r) {
        if (RelayLacksIt(r)) return onResult(NoPublicGroupsYet());
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied, "Only the group's owner unblocks"));
        onResult(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::Unknown));
    });
}

void DirectProvider::FetchBlockedMembers(const std::string& conversationId, UltraIMContactsCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    relay->Request("GET", "/v1/groups/" + groupId + "/blocked", nullptr, [this, onResult](const RelayResponse& r) {
        if (RelayLacksIt(r)) return onResult(NoPublicGroupsYet(), {});
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 "Only the group's owner sees whom it blocked"), {});
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        std::vector<UltraIMContact> list;
        for (const auto& u : r.body["blocked"].GetElements()) {
            UltraIMContact c;
            c.contactId = u["user_id"].GetString();
            c.providerId = providerId_;
            c.displayName = u["display_name"].GetString();
            list.push_back(c);
        }
        onResult(UltraIMResult::Ok(), list);
    });
}

void DirectProvider::SetGroupPublic(const std::string& conversationId, bool isPublic,
                                    UltraIMConversationCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    JSONValue body = JSONValue::MakeObject();
    body.Set("public", JSONValue(isPublic));
    relay->Request("PUT", "/v1/groups/" + groupId + "/public", &body,
                   [this, onResult](const RelayResponse& r) {
        if (r.status == 405) return onResult(NoPublicGroupsYet(), {});
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 "Only the group's owner makes it public or private"), {});
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        onResult(UltraIMResult::Ok(), UpsertGroup(r.body));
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
    if (type == "message.new") {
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
        if (presence == UltraIMPresence::Online) Wake();
    } else if (type == "signal") {
        const std::string from = frame["from"].GetString();
        const std::string kind = frame["kind"].GetString();
        const std::string session = frame["session"].GetString();
        const std::string data = frame["payload"]["d"].GetString();
        const std::string signature = frame["payload"]["s"].GetString();
        FetchUser(from, [this, from, kind, session, data, signature](bool known) {
            if (!known) return;
            // Only the contact's own key may set up a link with us.
            if (!Verify(KeyOf(from), SignalMessage(from, identity_.userId, session, kind, data), signature)) return;
            if (CallManager::IsCallSession(session)) calls_.HandleSignal(from, kind, session, data);
            else links_.HandleSignal(from, kind, session, data);
        });
    } else if (type == "signal.undeliverable") {
        const std::string session = frame["session"].GetString();
        if (CallManager::IsCallSession(session)) calls_.HandleUndeliverable(frame["to"].GetString(), session);
    } else if (type == "typing") {
        const std::string from = frame["from"].GetString();
        const std::string conversation = frame["conversation"].GetString();
        UltraIMEvent event;
        event.type = UltraIMEventType::TypingChange;
        event.providerId = providerId_;
        event.contactId = from;
        event.conversationId = IsGroupId(conversation) ? conversation : from;
        event.isTyping = frame["typing"].GetBoolean(false);
        Emit(event);
    } else if (type == "group.update") {
        UpsertGroup(frame["group"]);
    } else if (type == "contact.added") {
        // Someone added us: their chat now, not at their first message.
        const JSONValue& c = frame["contact"];
        StoredContact contact;
        contact.userId = c["user_id"].GetString();
        contact.displayName = c["display_name"].GetString();
        contact.publicKey = c["public_key"].GetString();
        contact.presence = PresenceFrom(c["presence"].GetString());
        if (contact.userId.empty() || contact.userId == identity_.userId ||
            UserIdFor(FromBase64(contact.publicKey)) != contact.userId)
            return;                                         // the key must be the id's
        StoredContact known;
        if (store_.GetContact(contact.userId, known) && contact.displayName.empty())
            contact.displayName = known.displayName;
        store_.UpsertContact(contact);
        NotePresence(contact.userId, c["presence"].GetString(), c);
        if (lanOn_) lan_.AddWanted(contact.userId);
        EnsureDirectConversation(contact.userId);
        EmitPresence(contact.userId);
    }
}

void DirectProvider::OnLinkMessage(const std::string& peerId, const std::string& text) {
    UltraCanvas::JSONParseResult parsed;
    JSONValue frame = UltraCanvas::JSON::Parse(text, &parsed);
    if (!parsed.success) return;
    const std::string t = frame["t"].GetString();
    if (t == "env") {
        const JSONValue& env = frame["env"];
        if (env["from"].GetString() != peerId) return;      // a channel speaks only for its peer
        ProcessEnvelope(UltraCanvas::JSON::Serialize(env), 0, true);
        JSONValue ack = JSONValue::MakeObject();
        ack.Set("t", JSONValue("ack"));
        ack.Set("id", JSONValue(env["id"].GetString()));
        links_.Send(peerId, UltraCanvas::JSON::Serialize(ack));
    } else if (t == "ack") {
        const std::string id = frame["id"].GetString();
        store_.RemoveOutbox(id, peerId);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            attempts_.erase(AttemptKey(id, peerId));
        }
        NotePartLeft(id);
        NotePictureLeft(id, peerId);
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

void DirectProvider::ProcessEnvelope(const std::string& envelopeJson, int64_t relayId, bool overLink) {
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
        return;
    }
    const std::vector<uint8_t> key = KeyOf(envelope.from);
    if (key.empty()) {
        FetchUser(envelope.from, [this, envelopeJson, relayId, overLink, acknowledge](bool known) {
            if (known) ProcessEnvelope(envelopeJson, relayId, overLink);
            else acknowledge();
        });
        return;
    }
    std::string bodyText, error;
    if (!keyRing_.Open(identity_, key, envelope, bodyText, error)) {
        acknowledge();
        return;
    }
    UltraCanvas::JSONParseResult parsed;
    JSONValue body = UltraCanvas::JSON::Parse(bodyText, &parsed);
    if (parsed.success && body.IsObject()) HandleBody(envelope, body);
    acknowledge();
}

void DirectProvider::HandleBody(const Envelope& envelope, const JSONValue& body) {
    const std::string type = body["type"].GetString();
    // What they write says which picture of theirs is current ("pv").
    CheckContactPicture(envelope.from, body["pv"].GetString());
    if (type == "receipt") {
        const UltraIMDeliveryStatus status = body["status"].GetString() == "read"
                                                 ? UltraIMDeliveryStatus::Read
                                                 : UltraIMDeliveryStatus::Delivered;
        for (const auto& id : body["ids"].GetElements()) MarkDelivered(envelope.from, id.GetString(), status);
        return;
    }
    if (type == "chunk") {
        HandleChunkBody(body);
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
        HandlePictureBody(envelope, body);
        return;
    }
    if (type == "picture-request") {
        HandlePictureRequest(envelope);
        return;
    }
    if (type != "text") return;

    const bool group = IsGroupId(envelope.conversation);
    UltraIMConversation conversation;
    if (group) {
        if (!store_.GetConversation(envelope.conversation, conversation)) {
            conversation.conversationId = envelope.conversation;
            conversation.providerId = providerId_;
            conversation.title = body["group_title"].GetString("Group");
            conversation.isGroup = true;
            store_.UpsertConversation(conversation);
            RefreshGroups();
        }
        if (!store_.GetConversation(envelope.conversation, conversation)) return;
        // A member list we know must contain the sender.
        if (!conversation.memberIds.empty() &&
            std::find(conversation.memberIds.begin(), conversation.memberIds.end(), envelope.from) ==
                conversation.memberIds.end())
            return;
    } else {
        conversation = EnsureDirectConversation(envelope.from);
    }

    StoredContact sender;
    store_.GetContact(envelope.from, sender);
    UltraIMMessage message;
    message.providerId = providerId_;
    message.conversationId = conversation.conversationId;
    message.clientMessageId = envelope.id;
    message.messageId = envelope.id;
    message.senderId = envelope.from;
    message.senderName = sender.displayName.empty() ? body["sender_name"].GetString() : sender.displayName;
    message.timestampMs = envelope.timestampMs;
    message.type = UltraIMMessageType::Text;
    message.text = body["text"].GetString();
    message.replyTo.messageId = body["reply_to"].GetString();
    message.deliveryStatus = UltraIMDeliveryStatus::Delivered;
    message.isOwn = false;
    if (IsDeletedBeforeArrival(message)) return;
    if (!store_.AddMessage(message)) return;    // seen already (it came by two paths)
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

    if (!group) SendReceipt(envelope.from, {envelope.id}, "delivered");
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

constexpr size_t kChunkBytes = 32 * 1024;          // raw bytes per part: base64 and sealed, under the relay's 64 KiB
constexpr int64_t kMaxFileBytes = 64 * 1024 * 1024;
constexpr size_t kMaxPreviewBytes = 24 * 1024;     // a preview picture that still fits the file body
constexpr int kPreviewSide = 320;

int ChunkCount(int64_t size) {
    return size <= 0 ? 0 : static_cast<int>((size + static_cast<int64_t>(kChunkBytes) - 1) / static_cast<int64_t>(kChunkBytes));
}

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

std::string DirectProvider::MediaPath(const std::string& fileId, const std::string& suffix) const {
    namespace fs = std::filesystem;
    const fs::path dir = UltraCanvas::PathFromUtf8(config_.dataDirectory) / UltraCanvas::PathFromUtf8(providerId_) /
                         "media";
    std::error_code ec;
    fs::create_directories(dir, ec);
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
    if (userId.empty() || userId == identity_.userId || !identity_.IsValid()) return;
    const std::string version = store_.GetSetting("picture_version");
    if (version.empty()) return;                        // never set: nothing to tell
    // Once per version: one that has left, one waiting in the outbox, and
    // one the relay would not take this session are not queued again.
    if (store_.GetSetting("picture_sent/" + userId) == version) return;
    StoredContact contact;
    if (!store_.GetContact(userId, contact)) return;    // contacts only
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
    for (const auto& c : store_.ListContacts()) SharePictureWith(c.userId, false);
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

UltraIMResult DirectProvider::SendMedia(const std::string& conversationId, const std::string& localPath,
                                        const std::string& caption, UltraIMMessageType type,
                                        const UltraIMSendOptions& options) {
    if (!identity_.IsValid() || state_ == UltraIMConnectionState::Disconnected)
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
    std::vector<uint8_t> bytes;
    if (localPath.empty() || !ReadWholeFile(localPath, bytes))
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "There is no file " + localPath);
    if (static_cast<int64_t>(bytes.size()) > kMaxFileBytes)
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "ChatCube sends files up to 64 MiB");

    const int64_t now = NowMs();
    const std::string clientId = options.clientMessageId.empty() ? UltraIM_NewClientMessageId() : options.clientMessageId;
    const std::string fileId = UltraIM_NewClientMessageId();
    const std::string name = UltraCanvas::PathToUtf8(UltraCanvas::PathFromUtf8(localPath).filename());
    const std::string mime = MimeFor(localPath);
    const int parts = ChunkCount(static_cast<int64_t>(bytes.size()));

    // The preview picture, when the application makes one and it is small
    // enough to ride in the file body.
    UltraIMMessage message;
    message.attachment.localPath = localPath;
    message.attachment.isDownloaded = true;
    message.attachment.remoteUrl = fileId;
    message.attachment.fileName = name;
    message.attachment.mimeType = mime;
    message.attachment.fileSizeBytes = static_cast<int64_t>(bytes.size());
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
    body.Set("size", JSONValue(static_cast<int64_t>(bytes.size())));
    body.Set("parts", JSONValue(static_cast<int64_t>(parts)));
    body.Set("text", JSONValue(caption));
    body.Set("w", JSONValue(static_cast<int64_t>(message.attachment.width)));
    body.Set("h", JSONValue(static_cast<int64_t>(message.attachment.height)));
    if (!previewBase64.empty()) body.Set("preview", JSONValue(previewBase64));
    if (message.attachment.durationSeconds > 0)
        body.Set("ms", JSONValue(static_cast<int64_t>(message.attachment.durationSeconds * 1000.0 + 0.5)));
    body.Set("sender_name", JSONValue(displayName_));
    if (!options.replyToMessageId.empty()) body.Set("reply_to", JSONValue(options.replyToMessageId));
    if (conversation.isGroup) body.Set("group_title", JSONValue(conversation.title));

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

    const std::string wire = conversation.isGroup ? conversationId : kDirectConversation;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        Upload& upload = uploads_[fileId];
        upload.conversationId = conversationId;
        upload.clientId = clientId;
        upload.bytes = static_cast<int64_t>(bytes.size());
        upload.copies = parts * static_cast<int>(recipients.size());
    }
    QueueBody(wire, recipients, clientId, UltraCanvas::JSON::Serialize(body), now);
    // The parts, in order, each under an id of its own (their delivery is
    // nobody's business but the outbox's).
    for (int seq = 0; seq < parts; ++seq) {
        const size_t at = static_cast<size_t>(seq) * kChunkBytes;
        const size_t n = std::min(kChunkBytes, bytes.size() - at);
        JSONValue chunk = JSONValue::MakeObject();
        chunk.Set("type", JSONValue("chunk"));
        chunk.Set("file", JSONValue(fileId));
        chunk.Set("seq", JSONValue(static_cast<int64_t>(seq)));
        chunk.Set("parts", JSONValue(static_cast<int64_t>(parts)));
        chunk.Set("data", JSONValue(Base64(std::vector<uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(at),
                                                                bytes.begin() + static_cast<std::ptrdiff_t>(at + n)))));
        QueueBody(wire, recipients, "c-" + fileId + "-" + std::to_string(seq), UltraCanvas::JSON::Serialize(chunk), now);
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

void DirectProvider::HandleFileBody(const Envelope& envelope, const JSONValue& body) {
    const bool group = IsGroupId(envelope.conversation);
    UltraIMConversation conversation;
    if (group) {
        if (!store_.GetConversation(envelope.conversation, conversation)) {
            conversation.conversationId = envelope.conversation;
            conversation.providerId = providerId_;
            conversation.title = body["group_title"].GetString("Group");
            conversation.isGroup = true;
            store_.UpsertConversation(conversation);
            RefreshGroups();
        }
        if (!store_.GetConversation(envelope.conversation, conversation)) return;
        if (!conversation.memberIds.empty() &&
            std::find(conversation.memberIds.begin(), conversation.memberIds.end(), envelope.from) ==
                conversation.memberIds.end())
            return;
    } else {
        conversation = EnsureDirectConversation(envelope.from);
    }
    const std::string fileId = body["file"].GetString();
    if (fileId.empty()) return;

    StoredContact sender;
    store_.GetContact(envelope.from, sender);
    UltraIMMessage message;
    message.providerId = providerId_;
    message.conversationId = conversation.conversationId;
    message.clientMessageId = envelope.id;
    message.messageId = envelope.id;
    message.senderId = envelope.from;
    message.senderName = sender.displayName.empty() ? body["sender_name"].GetString() : sender.displayName;
    message.timestampMs = envelope.timestampMs;
    message.type = TypeOfKind(body["kind"].GetString());
    message.text = body["text"].GetString();
    message.replyTo.messageId = body["reply_to"].GetString();
    message.deliveryStatus = UltraIMDeliveryStatus::Delivered;
    message.isOwn = false;
    message.attachment.remoteUrl = fileId;
    message.attachment.fileName = body["name"].GetString();
    message.attachment.mimeType = body["mime"].GetString();
    message.attachment.fileSizeBytes = body["size"].GetInteger(0);
    message.attachment.width = static_cast<int>(body["w"].GetInteger(0));
    message.attachment.height = static_cast<int>(body["h"].GetInteger(0));
    message.attachment.durationSeconds = static_cast<double>(body["ms"].GetInteger(0)) / 1000.0;
    if (IsDeletedBeforeArrival(message)) {
        // Its parts, here already or still to come, are not wanted either.
        store_.NoteDeleted(Store::DeletedFileKey(fileId), NowMs());
        store_.RemoveParts(fileId);
        return;
    }
    const std::string preview = body["preview"].GetString();
    if (!preview.empty()) {
        const std::string path = MediaPath(fileId, ".preview.jpg");
        if (WriteWholeFile(path, FromBase64(preview))) message.attachment.thumbnailPath = path;
    }
    if (!store_.AddMessage(message)) return;    // seen already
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
    if (!group) SendReceipt(envelope.from, {envelope.id}, "delivered");
    TryAssemble(fileId);        // the parts may have come first
}

void DirectProvider::HandleChunkBody(const JSONValue& body) {
    const std::string fileId = body["file"].GetString();
    const int64_t seq = body["seq"].GetInteger(-1);
    const std::string data = body["data"].GetString();
    if (fileId.empty() || seq < 0 || seq >= 1000000 || data.empty()) return;
    if (store_.IsDeleted(Store::DeletedFileKey(fileId))) return;      // deleted while it was arriving
    store_.AddPart(fileId, static_cast<int>(seq), data);
    // How far the file is: TransferProgress at each percent.
    UltraIMMessage message;
    if (store_.FindMessageByFile(fileId, message) && !message.attachment.isDownloaded &&
        message.attachment.fileSizeBytes > 0) {
        const int64_t total = message.attachment.fileSizeBytes;
        const int64_t here = std::min<int64_t>(total, static_cast<int64_t>(store_.CountParts(fileId)) *
                                                          static_cast<int64_t>(kChunkBytes));
        const int percent = static_cast<int>(here * 100 / total);
        bool report = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            int& last = downloadPercent_[fileId];
            report = percent > last || here == total;
            if (report) last = percent;
            if (here == total) downloadPercent_.erase(fileId);
        }
        if (report) {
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
    }
    TryAssemble(fileId);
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

void DirectProvider::TryAssemble(const std::string& fileId) {
    UltraIMMessage message;
    if (!store_.FindMessageByFile(fileId, message) || message.attachment.isDownloaded) return;
    const int parts = ChunkCount(message.attachment.fileSizeBytes);
    if (store_.CountParts(fileId) < parts) return;
    std::vector<uint8_t> bytes;
    for (const std::string& part : store_.Parts(fileId)) {
        const std::vector<uint8_t> raw = FromBase64(part);
        bytes.insert(bytes.end(), raw.begin(), raw.end());
    }
    if (static_cast<int64_t>(bytes.size()) != message.attachment.fileSizeBytes) {
        // Parts of another size than said: not this file. Start over.
        store_.RemoveParts(fileId);
        return;
    }
    const std::string path = MediaPath(fileId, LowerExtension(message.attachment.fileName));
    if (!WriteWholeFile(path, bytes)) return;
    store_.RemoveParts(fileId);
    message.attachment.localPath = path;
    message.attachment.isDownloaded = true;
    store_.UpdateAttachment(message.conversationId, message.clientMessageId, message.attachment);

    std::vector<UltraIMAttachmentCallback> waiters;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = mediaWaiters_.find(fileId);
        if (it != mediaWaiters_.end()) {
            waiters = std::move(it->second);
            mediaWaiters_.erase(it);
        }
    }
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
        mediaWaiters_[message.attachment.remoteUrl].push_back(finish);
    }
    TryAssemble(message.attachment.remoteUrl);
}

// ============================================================================
// OUTGOING
// ============================================================================

UltraIMResult DirectProvider::SendText(const std::string& conversationId, const std::string& text,
                                       const UltraIMSendOptions& options) {
    if (!identity_.IsValid() || state_ == UltraIMConnectionState::Disconnected)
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

    const int64_t now = NowMs();
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("text"));
    body.Set("text", JSONValue(text));
    body.Set("sender_name", JSONValue(displayName_));
    const std::string pictureVersion = store_.GetSetting("picture_version");
    if (!pictureVersion.empty()) body.Set("pv", JSONValue(pictureVersion));
    if (!options.replyToMessageId.empty()) body.Set("reply_to", JSONValue(options.replyToMessageId));
    if (conversation.isGroup) body.Set("group_title", JSONValue(conversation.title));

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

    QueueBody(conversation.isGroup ? conversationId : kDirectConversation, recipients, options.clientMessageId,
              UltraCanvas::JSON::Serialize(body), now);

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
// A message its sender deleted before it got here (the "delete" came by
// another path first): the key it is noted under.
std::string DeletedMessageKey(const std::string& conversationId, const std::string& senderId, const std::string& id) {
    return "m/" + conversationId + "/" + senderId + "/" + id;
}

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

bool DirectProvider::IsDeletedBeforeArrival(const UltraIMMessage& message) {
    return store_.IsDeleted(DeletedMessageKey(message.conversationId, message.senderId, message.clientMessageId));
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
    fs::create_directories(dir, ec);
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

bool DirectProvider::RemoveLocally(const std::string& conversationId, const std::string& clientId) {
    UltraIMMessage removed;
    if (!store_.RemoveMessage(conversationId, clientId, removed)) return false;
    {
        // A file still going out or coming in reports no more progress.
        std::lock_guard<std::mutex> lock(mutex_);
        uploads_.erase(removed.attachment.remoteUrl);
        downloadPercent_.erase(removed.attachment.remoteUrl);
    }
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
        RemoveLocally(conversationId, messageId);
        return UltraIMResult::Ok();
    }
    if (!identity_.IsValid() || state_ == UltraIMConnectionState::Disconnected)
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
    RemoveLocally(conversationId, messageId);
    // The others are told like a message is sent: over the link, else
    // through the relay's queue, so someone away hears of it when back.
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("delete"));
    JSONValue ids = JSONValue::MakeArray();
    ids.Append(JSONValue(messageId));
    body.Set("ids", ids);
    if (!recipients.empty())
        QueueBody(conversation.isGroup ? conversationId : kDirectConversation, recipients,
                  "d-" + UltraIM_NewClientMessageId(), UltraCanvas::JSON::Serialize(body), NowMs());
    return UltraIMResult::Ok();
}

void DirectProvider::HandleDeleteBody(const Envelope& envelope, const JSONValue& body) {
    const bool group = IsGroupId(envelope.conversation);
    const std::string conversationId = group ? envelope.conversation : envelope.from;
    for (const auto& id : body["ids"].GetElements()) {
        UltraIMMessage message;
        if (!store_.FindMessage(conversationId, id.GetString(), message)) {
            // Not here yet: it is not to appear when it comes.
            if (!id.GetString().empty())
                store_.NoteDeleted(DeletedMessageKey(conversationId, envelope.from, id.GetString()), NowMs());
            continue;
        }
        // Only what the asker sent, and by the same rules they were held to:
        // a text read here stays here, whatever the other side says.
        if (message.isOwn || message.senderId != envelope.from) continue;
        if (!group && !HasFile(message) && store_.IsReadReported(conversationId, message.clientMessageId)) continue;
        RemoveLocally(conversationId, message.clientMessageId);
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
    if (!identity_.IsValid() || state_ == UltraIMConnectionState::Disconnected)
        return UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in");
    if (message.text == newText) return UltraIMResult::Ok();
    store_.EditText(conversationId, message.clientMessageId, newText);
    store_.FindMessage(conversationId, message.clientMessageId, message);
    FillReply(message);
    UltraIMEvent updated;
    updated.type = UltraIMEventType::MessageUpdate;
    updated.providerId = providerId_;
    updated.conversationId = conversationId;
    updated.message = message;
    Emit(updated);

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
    if (!recipients.empty())
        QueueBody(conversation.isGroup ? conversationId : kDirectConversation, recipients,
                  "e-" + UltraIM_NewClientMessageId(), UltraCanvas::JSON::Serialize(body), NowMs());
    return UltraIMResult::Ok();
}

void DirectProvider::HandleEditBody(const Envelope& envelope, const JSONValue& body) {
    const bool group = IsGroupId(envelope.conversation);
    const std::string conversationId = group ? envelope.conversation : envelope.from;
    UltraIMMessage message;
    if (!store_.FindMessage(conversationId, body["id"].GetString(), message)) return;
    // Only what the asker sent themselves.
    if (message.isOwn || message.senderId != envelope.from || message.type == UltraIMMessageType::SystemEvent) return;
    const std::string text = body["text"].GetString();
    if (message.type == UltraIMMessageType::Text && text.empty()) return;
    if (!store_.EditText(conversationId, message.clientMessageId, text)) return;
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
    const std::vector<std::string> ids = store_.UnreadIncoming(conversationId);
    store_.ClearUnread(conversationId);
    if (!conversation.isGroup && !ids.empty()) SendReceipt(conversationId, ids, "read");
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
    if (!conversation.isGroup && links_.IsOpen(conversationId)) {
        JSONValue frame = JSONValue::MakeObject();
        frame.Set("t", JSONValue("typing"));
        frame.Set("on", JSONValue(isTyping));
        links_.Send(conversationId, UltraCanvas::JSON::Serialize(frame));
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
    if (conversationId.empty() || IsGroupId(conversationId)) return false;
    const UltraRtcCapabilities caps = UltraRtc_GetCapabilities();
    if (state_.load() != UltraIMConnectionState::Connected || !caps.audio || (video && !caps.video)) return false;
    if (lan_.IsConnected(conversationId)) return true;
    std::shared_ptr<RelayClient> relay = Relay();
    return relay && relay->IsSocketOpen();
}

UltraIMResult DirectProvider::StartCall(const std::string& conversationId, bool video, std::string& outCallId) {
    outCallId.clear();
    if (!CanCall(conversationId, video))
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing, "Calls are not available in this conversation");
    return calls_.Start(conversationId, video, outCallId);
}

UltraIMResult DirectProvider::AcceptCall(const std::string& callId, bool video) {
    return calls_.Accept(callId, video);
}

UltraIMResult DirectProvider::SetCallCamera(const std::string& callId, bool on) {
    return calls_.SetCamera(callId, on);
}

UltraIMResult DirectProvider::SetCallVideoSinks(const std::string& callId, UltraIMVideoFrameCallback remote,
                                                UltraIMVideoFrameCallback local) {
    return calls_.SetVideoSinks(callId, std::move(remote), std::move(local));
}

UltraIMResult DirectProvider::EndCall(const std::string& callId) {
    return calls_.End(callId);
}

UltraIMResult DirectProvider::SetCallMuted(const std::string& callId, bool muted) {
    return calls_.SetMuted(callId, muted);
}

bool DirectProvider::IsLinkOpen(const std::string& userId) {
    return links_.IsOpen(userId);
}

void DirectProvider::QueueBody(const std::string& conversation, const std::vector<std::string>& recipients,
                               const std::string& clientId, const std::string& bodyJson, int64_t timestampMs,
                               bool wake) {
    for (const auto& recipient : recipients) {
        OutboxEntry entry;
        entry.clientId = clientId;
        entry.conversation = conversation;
        entry.recipient = recipient;
        entry.body = bodyJson;
        entry.timestampMs = timestampMs;
        store_.AddOutbox(entry);
    }
    if (wake) Wake();
}

void DirectProvider::SendReceipt(const std::string& to, const std::vector<std::string>& ids, const char* status) {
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
                                   UltraIMDeliveryStatus status) {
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
    Emit(event);
}

void DirectProvider::PostToRelay(const std::vector<OutboxEntry>& copies) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || copies.empty()) return;
    JSONValue list = JSONValue::MakeArray();
    std::vector<OutboxEntry> sealed;
    for (const auto& copy : copies) {
        Envelope envelope;
        std::string error;
        if (!keyRing_.Seal(identity_, KeyOf(copy.recipient), copy.recipient, copy.conversation, copy.clientId,
                           copy.timestampMs, copy.body, envelope, error))
            continue;
        JSONValue m = JSONValue::MakeObject();
        m.Set("to", JSONValue(copy.recipient));
        m.Set("message_id", JSONValue(copy.clientId));
        m.Set("conversation", JSONValue(copy.conversation));
        m.Set("envelope", JSONValue(envelope.ToJson()));
        list.Append(m);
        sealed.push_back(copy);
    }
    if (sealed.empty()) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& copy : sealed) attempts_[AttemptKey(copy.clientId, copy.recipient)].relayInFlight = true;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("messages", list);
    relay->Request("POST", "/v1/messages", &body, [this, sealed](const RelayResponse& r) {
        const bool retry = r.status == 0 || r.status >= 500 || r.status == 401 || r.status == 429;
        // The relay refuses a request as a whole - for one recipient it does
        // not know (someone met on the local network, an ID of another
        // relay), or one envelope too large - which says nothing about the
        // other copies in it: they are posted again in smaller requests
        // (Pump), each recipient's on their own, then each copy alone.
        // (A group's copies are one message: they stand or fall together.)
        int splitTo = 0;
        if (!r.Ok() && !retry && sealed.size() > 1 && !IsGroupId(sealed.front().conversation)) {
            bool oneRecipient = true;
            for (const auto& copy : sealed) oneRecipient = oneRecipient && copy.recipient == sealed.front().recipient;
            if (!oneRecipient) splitTo = 1;
            else if (r.status == 413) splitTo = 2;
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (const auto& copy : sealed) {
                const std::string key = AttemptKey(copy.clientId, copy.recipient);
                if (splitTo != 0) {
                    Attempt& attempt = attempts_[key];
                    attempt.relayInFlight = false;
                    attempt.relaySplit = std::max(attempt.relaySplit, splitTo);
                } else if (r.Ok() || !retry) {
                    attempts_.erase(key);
                } else {
                    attempts_[key].relayInFlight = false;
                }
            }
        }
        if (splitTo != 0) {
            Wake();
            return;
        }
        if (!r.Ok() && retry) return;      // stays in the outbox for the next pass
        for (const auto& copy : sealed) store_.RemoveOutbox(copy.clientId, copy.recipient);
        if (r.Ok()) sentOverRelay_ += static_cast<int>(sealed.size());
        for (const auto& copy : sealed) {
            if (r.Ok()) {
                NotePartLeft(copy.clientId);
                NotePictureLeft(copy.clientId, copy.recipient);
            } else {
                NotePictureRefused(copy.clientId, copy.recipient);
            }
        }
        // One mark per message (a group's copies share the client id; a
        // file's parts have ids of their own, which no message carries).
        std::set<std::string> marked;
        for (const auto& copy : sealed) {
            if (!marked.insert(copy.clientId).second) continue;
            const std::string local = IsGroupId(copy.conversation) ? copy.conversation : copy.recipient;
            MarkDelivered(local, copy.clientId, r.Ok() ? UltraIMDeliveryStatus::Sent : UltraIMDeliveryStatus::Failed);
        }
    });
}

std::shared_ptr<RelayClient> DirectProvider::Relay() const {
    std::lock_guard<std::mutex> lock(relayMutex_);
    return relay_;
}

void DirectProvider::Pump() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!identity_.IsValid() || (!relay && !lan_.IsRunning())) return;
    const int64_t now = NowMs();
    links_.ExpireStale(now, timings_.linkTimeoutMs);
    calls_.ExpireStale(now);
    CompletePendingAdds(now);

    std::map<std::string, std::vector<OutboxEntry>> groupCopies;   // client id -> copies
    std::vector<OutboxEntry> relayCopies;                          // 1:1 copies for the relay, one request
    // Copies of a request the relay refused (PostToRelay): by recipient,
    // or one by one.
    std::map<std::string, std::vector<OutboxEntry>> splitCopies;
    for (const auto& entry : store_.Outbox()) {
        if (KeyOf(entry.recipient).empty()) {
            FetchUser(entry.recipient, [this](bool known) { if (known) Wake(); });
            continue;
        }
        Attempt attempt;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            attempt = attempts_[AttemptKey(entry.clientId, entry.recipient)];
        }
        if (attempt.relayInFlight) continue;

        if (IsGroupId(entry.conversation)) {
            groupCopies[entry.clientId].push_back(entry);
            continue;
        }

        if (links_.IsOpen(entry.recipient)) {
            if (attempt.linkSentMs == 0 || now - attempt.linkSentMs > timings_.linkAckTimeoutMs) {
                Envelope envelope;
                std::string error;
                if (keyRing_.Seal(identity_, KeyOf(entry.recipient), entry.recipient, entry.conversation,
                                  entry.clientId, entry.timestampMs, entry.body, envelope, error)) {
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

        const bool online = EffectivePresence(entry.recipient) == UltraIMPresence::Online;
        if (online) links_.Ensure(entry.recipient);
        // Without a relay a message waits in the outbox until the link is up.
        if (relay && (!online || now - entry.timestampMs > timings_.relayFallbackMs)) {
            if (attempt.relaySplit == 0) relayCopies.push_back(entry);
            else if (attempt.relaySplit == 1) splitCopies[entry.recipient].push_back(entry);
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
        for (const auto& group : groupCopies) PostToRelay(group.second);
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
        Pump();
    }
}

} // namespace UltraIMDirect
