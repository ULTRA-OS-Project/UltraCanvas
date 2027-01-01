// Plugins/UltraIM/direct/DirectDevicesOut.cpp
// ChatCube Direct - a device taken out of its ID: removed on the main
// device, signed out by itself, or logged out at the relay
//
// Three ways out, and who may take which:
//
//   remove   the main device signs the device off the ID's list
//            (RemoveDevice). From then on nobody seals for it - on the
//            list's word, which the ID's key signed - and the relay lets it
//            in no more. With "erase" the device is asked to delete its
//            chats as well.
//   leave    a linked device signs itself off the list, with its own key
//            (LeaveDevice): "Sign out of this device".
//   log out  any device asks the relay to let another one in no more, at
//            once (LogOutDevice) - the main device too, which may be the one
//            that was stolen. That is the relay's doing and not the list's:
//            it holds as far as the relay is honest, it needs the owner's
//            confirmation by a link e-mailed to them, and the main device
//            undoes it (LetDeviceBackIn). What makes it final is the list.
//
// A device that is out learns so from the relay - at its sign-in, or when
// its connection ends and it asks why (CheckSession). It believes the relay
// only as far as the ID's key bears it out: the relay shows the list, and
// the device follows it from the entries it has itself. Then the ID is on
// this device no more (ForgetIdentityHere): its keys leave the vault, its
// sessions go, and so do the chats when the entry said "erase". A relay
// alone can lock a device out; it cannot make one forget anything.
//
// Version: 0.4.4 - NoteSkipped: what a device that is logged out was allowed of the earlier chats is forgotten
// Version: 0.4.3 - RenewSession: an ID that was deleted (OnIdDeleted), or blocked by the operator of the relay
// Version: 0.4.2 - GetDeviceSafety: isNotListedHere
// Version: 0.4.1 - a link that could not be e-mailed is an error of its own (PluginError; relay 1.16.1)
// Version: 0.4.0 - what left by an older list of devices goes to those that were linked by then as well
//                  (NoteLeftBy, SendLate)
// Version: 0.3.0 - a copy for a device that is logged out as far as is known is held back and asked about, not
//                  left out (HoldBack, AskAboutWithheld): a device that is back a moment longer misses nothing
// Version: 0.2.0 - a logout confirmed by an authenticator's code instead of the e-mailed link (relay 1.14): the
//                  main device registers one (StartLogOutCodeSetup, FinishLogOutCodeSetup, RemoveLogOutCode);
//                  LogOutDevice and AskBackIn take its code
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectShared.h"
#include "DirectSpareKey.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCrypt/OtpAuthUri.h"
#include "UltraCrypt/UltraOtp.h"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr int kWriteTries = 3;

// The question about copies held back for a device that is logged out as far
// as is known here (AskAboutWithheld).
constexpr int64_t kWithheldRetryMs = 10 * 1000;         // the relay did not answer
constexpr int64_t kWithheldPatienceMs = 60 * 1000;      // no answer at all

const char* const kNotConnected = "The relay is not connected - try again when it is";
const char* const kMainOnly = "That is done on your main device - this is a linked device";
const char* const kLoggedOut =
    "This device was logged out from another of your devices. Your main device lets it back in - Settings > "
    "Networks > Devices there.";

const char* const kTypeTheCode = "Type the code your authenticator shows for logging a ChatCube device out";

void WipeText(std::string& text) {
    if (!text.empty()) UltraCrypt_SecureZero(text.data(), text.size());
    text.clear();
}

// Whether anything was typed. (The spaces some authenticators show a code
// with are the relay's to drop.)
bool Typed(const std::string& code) {
    return code.find_first_not_of(" \t") != std::string::npos;
}

UltraIMResult LogoutError(const RelayResponse& r) {
    if (RelayLacksIt(r))
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                    "This relay cannot log a device out yet - it needs ChatCube relay 1.13.0 or later");
    const std::string error = r.body["error"].GetString();
    // The owner has it confirmed by an authenticator's code (relay 1.14).
    if (error == "code_required") return UltraIMResult::Error(UltraIMResultCode::NeedsInput, kTypeTheCode);
    if (error == "wrong_code")
        return UltraIMResult::Error(UltraIMResultCode::AuthFailed,
                                    "That is not the code your authenticator shows now - a code is good once, so "
                                    "wait for the next one if you used this one already");
    // The mail server did not take the e-mail: no link comes, and nothing changed.
    if (error == "not_sent")
        return UltraIMResult::Error(UltraIMResultCode::PluginError,
                                    "The e-mail with the link could not be sent - try again later");
    if (error == "not_configured")
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                    "A device is logged out by a link e-mailed to you. Give your e-mail address in "
                                    "Edit profile and confirm it first - or remove the device on your main device.");
    return RelayError(r, UltraIMResultCode::InvalidArgument);
}

} // namespace

// ============================================================================
// WHAT THIS DEVICE CAN DO
// ============================================================================

UltraIMDeviceSafety DirectProvider::GetDeviceSafety() const {
    UltraIMDeviceSafety safety;
    if (!identity_.IsKnown()) return safety;
    safety.isLinkedDevice = IsLinkedDevice();
    safety.isNotListedHere = mainElsewhere_;
    // (By a list it began on its own, a device that is not on the ID's would
    // be the main one.)
    safety.isMainDevice = !safety.isLinkedDevice && !safety.isNotListedHere &&
                          GetOwnDevices().mainDevice == GetDeviceId();
    safety.isLoggedOutHere = loggedOutHere_;
    safety.isDeletedAtService = idDeleted_;
    std::string copy;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        safety.canLogOutDevices = logoutOffered_;
        if (safety.canLogOutDevices) safety.logOutAddress = logoutAddress_;
        copy = spareCopy_;
    }
    safety.logOutByCode = start_.Get("logout_by_code") == "1";
    safety.canSetLogOutCode = safety.isMainDevice && !safety.isLoggedOutHere && logoutCodeOffered_;
    // (A copy made for this device as it is now: one from before it was
    // linked anew is another device's, and opens nothing here.)
    SpareKeyNote note;
    if (!copy.empty() && ReadSpareKeyNote(copy, note) && note.userId == identity_.userId &&
        note.deviceId == GetDeviceId()) {
        safety.keepsSpareKey = true;
        safety.spareKeyMadeMs = note.madeMs;
    }
    if (safety.isMainDevice) {
        safety.spareKeyDeviceId = start_.Get("spare_device");
        safety.spareKeyPendingId = start_.Get("spare_pending");
    }
    return safety;
}

// ============================================================================
// AN ENTRY INTO THE ID'S LIST
// ============================================================================

void DirectProvider::WriteOwnEntry(MakeEntry make, int tries, std::function<void(const UltraIMResult&)> finish) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession())
        return finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, kNotConnected));
    DeviceListState list;
    std::vector<DeviceEntry> entries;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        list = ownDevices_;
        entries = ownEntries_;
    }
    DeviceEntry entry;
    DeviceListState after = list;
    std::string error;
    if (!make(list, entry, error) ||
        !ApplyDeviceEntry(identity_.userId, identity_.signPublic, entry, after, error))
        return finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                           error.empty() ? "The list of devices could not be changed" : error));
    JSONValue body = JSONValue::MakeObject();
    body.Set("entry", entry.ToJson());
    RelayClient* client = relay.get();      // its callbacks run before Stop() returns
    client->Request("POST", "/v1/devices", &body,
                    [this, client, make, tries, finish, after, entries, entry](const RelayResponse& r) {
        if (r.status == 409 && tries > 1) {
            // The list moved on meanwhile - another entry got there first:
            // read it, and sign again over what it is now.
            client->Request("GET", "/v1/devices?since=0", nullptr,
                            [this, make, tries, finish](const RelayResponse& g) {
                if (!g.Ok()) return finish(RelayError(g, UltraIMResultCode::NetworkError));
                std::vector<DeviceEntry> shown;
                for (const auto& e : g.body["entries"].GetElements()) shown.push_back(DeviceEntry::FromJson(e));
                DeviceListState theirs;
                std::string ignored;
                if (FollowDeviceList(identity_.userId, identity_.signPublic, shown, theirs, ignored) ==
                    DeviceListStep::Followed)
                    KeepOwnDevices(theirs, shown);
                WriteOwnEntry(make, tries - 1, finish);
            });
            return;
        }
        if (!r.Ok()) return finish(RelayError(r, UltraIMResultCode::InvalidArgument));
        std::vector<DeviceEntry> all = entries;
        all.push_back(entry);
        KeepOwnDevices(after, all);
        finish(UltraIMResult::Ok());
    });
}

// ============================================================================
// REMOVED, ON THE MAIN DEVICE
// ============================================================================

void DirectProvider::RemoveDevice(const std::string& deviceId, bool eraseHistory, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!identity_.IsKnown()) return finish(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"));
    if (IsLinkedDevice()) return finish(UltraIMResult::Error(UltraIMResultCode::PermissionDenied, kMainOnly));
    if (deviceId == GetDeviceId())
        return finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                           "The main device is replaced by another, not removed"));
    const Identity& id = identity_;
    WriteOwnEntry([&id, deviceId, eraseHistory](const DeviceListState& list, DeviceEntry& entry, std::string& error) {
        if (!list.Has(deviceId)) {
            error = "That device is not one of this ChatCube ID's devices any more";
            return false;
        }
        return MakeDeviceRemoval(id, list, deviceId, eraseHistory, NowMs(), entry);
    }, kWriteTries, finish);
}

// ============================================================================
// SIGNED OUT, BY ITSELF
// ============================================================================

void DirectProvider::LeaveDevice(bool eraseHistory, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!identity_.IsKnown()) return finish(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"));
    if (!IsLinkedDevice())
        return finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                           "This is your main device: it holds your ChatCube ID's key, and is "
                                           "replaced by another device rather than signed out"));
    const std::string me = identity_.userId;
    const Identity& device = device_;
    WriteOwnEntry([&device, me](const DeviceListState& list, DeviceEntry& entry, std::string&) {
        return MakeDeviceLeave(device, me, list, NowMs(), entry);
    }, kWriteTries, [this, eraseHistory, finish](const UltraIMResult& r) {
        if (!r) return finish(r);
        // The owner is at this device and sends it away: a spare key it
        // keeps goes with the rest.
        ForgetIdentityHere(eraseHistory, false, "You signed this device out of your ChatCube ID.",
                           [finish]() { finish(UltraIMResult::Ok()); });
    });
}

// ============================================================================
// LOGGED OUT, AT THE RELAY
// ============================================================================

void DirectProvider::LogOutDevice(const std::string& deviceId, const std::string& code,
                                  UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession())
        return finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, kNotConnected));
    if (deviceId == GetDeviceId() || !GetOwnDevices().Has(deviceId))
        return finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                           "A device logs out another of the ChatCube ID's devices"));
    // Without a code it is asked for, not done: the relay mails the owner a
    // link, and logs the device out when they confirmed there. With the code
    // of the authenticator the owner registered for it, it is done at once.
    // (A DevicesChange follows either.)
    JSONValue body = JSONValue::MakeObject();
    if (Typed(code)) body.Set("code", JSONValue(code));
    relay->Request("POST", "/v1/devices/" + deviceId + "/logout", Typed(code) ? &body : nullptr,
                   [this, finish](const RelayResponse& r) {
        if (r.Ok()) return finish(UltraIMResult::Ok());
        // What the relay wants is said by its answer, should this device not know yet.
        if (r.body["error"].GetString() == "code_required") SetLogoutByCode(true);
        finish(LogoutError(r));
    });
}

void DirectProvider::LetDeviceBackIn(const std::string& deviceId, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (IsLinkedDevice()) return finish(UltraIMResult::Error(UltraIMResultCode::PermissionDenied, kMainOnly));
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession())
        return finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, kNotConnected));
    relay->Request("DELETE", "/v1/devices/" + deviceId + "/logout", nullptr, [this, finish](const RelayResponse& r) {
        if (!r.Ok()) return finish(LogoutError(r));
        NoteSkipped(identity_.userId, r.body["skip"]);
        finish(UltraIMResult::Ok());
    });
}

// The main device itself, logged out: nobody is there to let it back in, so
// it asks the relay, which asks the owner - by the link it e-mails them, as
// for the logout. It has no sign-in; it shows that it is that device as it
// does to sign in.
void DirectProvider::AskBackIn(const std::string& code, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    const std::string typed = Typed(code) ? code : std::string();
    if (!loggedOutHere_)
        return finish(UltraIMResult::Error(UltraIMResultCode::InvalidState, "This device is not logged out"));
    if (IsLinkedDevice())
        return finish(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                           "A linked device is let back in on your main device - Settings > "
                                           "Networks > Devices there"));
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, kNotConnected));
    RelayClient* client = relay.get();      // its callbacks run before Stop() returns
    JSONValue challenge = JSONValue::MakeObject();
    challenge.Set("user_id", JSONValue(identity_.userId));
    client->Request("POST", "/v1/login/challenge", &challenge, [this, client, finish, typed](const RelayResponse& c) {
        if (!c.Ok()) return finish(RelayError(c, UltraIMResultCode::NetworkError));
        const std::string nonce = c.body["nonce"].GetString();
        const std::string device = GetDeviceId();
        JSONValue ask = JSONValue::MakeObject();
        ask.Set("user_id", JSONValue(identity_.userId));
        ask.Set("device", JSONValue(device));
        ask.Set("nonce", JSONValue(nonce));
        ask.Set("signature", JSONValue(Sign(device_, LoginMessage(nonce, device))));
        // (The authenticator's code, where the owner has it confirmed by one.)
        if (!typed.empty()) ask.Set("code", JSONValue(typed));
        client->Request("POST", "/v1/devices/back-in", &ask, [this, finish](const RelayResponse& r) {
            // Let back in - by the code just now (200), or meanwhile (409):
            // the next look signs it in (TendSession). 202: a link was sent.
            if (r.status == 200 || r.status == 409) {
                sessionCheckedMs_ = 0;
                Wake();
                return finish(UltraIMResult::Ok());
            }
            if (r.Ok()) return finish(UltraIMResult::Ok());
            if (r.body["error"].GetString() == "code_required") SetLogoutByCode(true);
            finish(LogoutError(r));
        });
    });
}

// ============================================================================
// A LOGOUT CONFIRMED BY AN AUTHENTICATOR'S CODE
// The link that confirms a logout goes to the owner's e-mail address - which
// whoever took a device may read on that very device. An owner for whom that
// is so has a logout confirmed by the code of an authenticator instead. The
// relay has to check the code, so it is given the authenticator's key (and
// keeps it sealed); it is not the authenticator that protects this device's
// sign-in, whose key never leaves the device. Choosing is the main device's:
// a linked device that could register an authenticator of its own would need
// nothing else to log the others out.
// ============================================================================

void DirectProvider::SetLogoutByCode(bool byCode) {
    const char* const value = byCode ? "1" : "0";
    if (start_.Get("logout_by_code") != value) start_.Set("logout_by_code", value);
}

void DirectProvider::NoteLogoutOffer(const JSONValue& body) {
    if (!body["logout_available"].IsBoolean()) return;      // a relay from before logouts says nothing of it
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        logoutOffered_ = body["logout_available"].GetBoolean(false);
        logoutAddress_ = body["logout_address"].GetString();
    }
    logoutCodeOffered_ = body["logout_code_available"].GetBoolean(false);
    SetLogoutByCode(body["logout_by"].GetString() == "code");
}

UltraIMResult DirectProvider::StartLogOutCodeSetup(std::string& outOtpAuthUri) {
    outOtpAuthUri.clear();
    if (!identity_.IsKnown()) return UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in");
    if (IsLinkedDevice()) return UltraIMResult::Error(UltraIMResultCode::PermissionDenied, kMainOnly);
    if (!logoutCodeOffered_)
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                    "This relay keeps no authenticator for logging a device out - it needs ChatCube "
                                    "relay 1.14.0 or later, set up for account recovery");
    namespace Otp = UltraCanvas::Otp;
    UltraCryptSecureBuffer secret;
    const Otp::Result made = Otp::NewTotpSecret(secret);
    if (!made) return UltraIMResult::Error(UltraIMResultCode::PluginError, "No authenticator secret: " + made.message);
    Otp::Parameters params;                 // TOTP, SHA-1, 6 digits, 30 s: what every authenticator reads
    // Its own line in the authenticator, beside the one that protects sign-in.
    params.issuer = "ChatCube logout";
    params.accountName = AuthenticatorAccount();
    const Otp::Result built = Otp::BuildOtpAuthUri(params, secret, outOtpAuthUri);
    if (!built) return UltraIMResult::Error(UltraIMResultCode::PluginError, built.message);
    // The key as the link carries it (Base32) is what the relay is given.
    const size_t at = outOtpAuthUri.find("secret=");
    const size_t end = at == std::string::npos ? at : outOtpAuthUri.find('&', at);
    if (at == std::string::npos) return UltraIMResult::Error(UltraIMResultCode::PluginError, "No authenticator key");
    std::lock_guard<std::mutex> lock(accountMutex_);
    WipeText(pendingLogoutKey_);
    pendingLogoutKey_ = outOtpAuthUri.substr(at + 7, end == std::string::npos ? std::string::npos : end - at - 7);
    return UltraIMResult::Ok();
}

void DirectProvider::FinishLogOutCodeSetup(const std::string& code, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (IsLinkedDevice()) return finish(UltraIMResult::Error(UltraIMResultCode::PermissionDenied, kMainOnly));
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession())
        return finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, kNotConnected));
    JSONValue body = JSONValue::MakeObject();
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        if (pendingLogoutKey_.empty())
            return finish(UltraIMResult::Error(UltraIMResultCode::InvalidState, "No authenticator is being set up"));
        body.Set("secret", JSONValue(pendingLogoutKey_));
    }
    if (!Typed(code)) return finish(UltraIMResult::Error(UltraIMResultCode::NeedsInput, kTypeTheCode));
    body.Set("code", JSONValue(code));
    relay->Request("PUT", "/v1/profile/authenticator", &body, [this, finish](const RelayResponse& r) {
        if (!r.Ok()) {
            if (RelayLacksIt(r) || r.body["error"].GetString() == "not_configured")
                return finish(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                                   "This relay keeps no authenticator for logging a device out - it "
                                                   "needs ChatCube relay 1.14.0 or later, set up for account recovery"));
            if (r.body["error"].GetString() == "wrong_code")
                return finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed,
                                                   "That is not the code your authenticator shows for it - type the "
                                                   "one it shows now"));
            return finish(RelayError(r, UltraIMResultCode::InvalidArgument));
        }
        {
            std::lock_guard<std::mutex> lock(accountMutex_);
            WipeText(pendingLogoutKey_);
        }
        NoteLogoutOffer(r.body);
        TellDevices();
        finish(UltraIMResult::Ok());
    });
}

void DirectProvider::RemoveLogOutCode(UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    // (From a linked device the relay refuses it: that is its to decide.)
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession())
        return finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, kNotConnected));
    relay->Request("DELETE", "/v1/profile/authenticator", nullptr, [this, finish](const RelayResponse& r) {
        // (None registered: that is what was asked for.)
        if (!r.Ok() && r.status != 404) return finish(RelayError(r, UltraIMResultCode::InvalidArgument));
        if (r.Ok()) NoteLogoutOffer(r.body);
        else SetLogoutByCode(false);
        TellDevices();
        finish(UltraIMResult::Ok());
    });
}

void DirectProvider::NoteSkipped(const std::string& userId, const JSONValue& list) {
    if (!list.IsArray()) return;        // a relay from before logouts says nothing: nobody is skipped
    std::set<std::string> now;
    for (const auto& device : list.GetElements()) now.insert(device.GetString());
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        const auto it = skipped_.find(userId);
        changed = it == skipped_.end() ? !now.empty() : it->second != now;
        if (now.empty()) skipped_.erase(userId);
        else skipped_[userId] = std::move(now);
    }
    // The owner's own: the list they look at says who is logged out - and
    // what such a device was allowed of the earlier chats is forgotten: let
    // back in, it asks anew.
    if (userId == identity_.userId) {
        for (const auto& device : list.GetElements()) ForgetHistoryGrant(device.GetString());
    }
    if (changed && userId == identity_.userId) TellDevices();
}

bool DirectProvider::IsSkipped(const std::string& userId, const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(devicesMutex_);
    const auto it = skipped_.find(userId);
    return it != skipped_.end() && it->second.count(deviceId) != 0;
}

void DirectProvider::AssumeSkipped(const std::string& userId, const std::set<std::string>& devices) {
    std::lock_guard<std::mutex> lock(devicesMutex_);
    skipped_[userId] = devices;
}

// ============================================================================
// WHAT A DEVICE THAT IS BACK WOULD MISS
// The relay tells everybody that a device was let back in, one after the
// other, and what somebody writes before it has told them has no copy for
// that device. Such a copy is therefore held back, not left out, and the
// relay asked at once: its answer is about that moment, just after the
// message was written. Still out, the copy is dropped - what is written
// while a device is logged out does not reach it when it comes back. (With
// no relay in reach the question waits, as the message itself does, and is
// about the moment the message can leave in.)
// ============================================================================

std::vector<std::string> DirectProvider::SkippedAddressesOf(const std::string& userId) {
    std::vector<std::string> out;
    const bool own = userId == identity_.userId;
    for (const ListedDevice& device : DevicesOf(userId).devices) {
        if (IsSkipped(userId, device.id) && !(own && device.id == GetDeviceId()))
            out.push_back(DeviceAddress(userId, device.id));
    }
    return out;
}

void DirectProvider::HoldBack(const std::string& conversation, const std::vector<std::string>& skipped,
                              const std::string& clientId, const std::string& bodyJson, int64_t timestampMs,
                              int64_t listSeq) {
    if (skipped.empty()) return;
    OutboxEntry entry;
    entry.clientId = clientId;
    entry.conversation = conversation;
    entry.body = bodyJson;
    entry.timestampMs = timestampMs;
    entry.withheld = true;
    entry.listSeq = listSeq;
    // What a device must not miss: messages, and what changes them - not
    // receipts or pictures, which would have the relay asked for each of
    // them. (Nor a file's parts, which can be sixty-four megabytes: they are
    // cut from the file again when its message is sent after all.)
    if (!IsKeptUntilArrived(entry)) return;
    for (const std::string& address : skipped) {
        entry.recipient = address;
        store_.AddOutbox(entry);
    }
    std::lock_guard<std::mutex> lock(devicesMutex_);
    withheldAsks_[UserOfAddress(skipped.front())].wanted = true;
}

void DirectProvider::AskAboutWithheld(int64_t nowMs) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession()) return;
    std::vector<std::string> ask;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        for (auto& entry : withheldAsks_) {
            WithheldAsk& a = entry.second;
            const bool lost = a.askedMs != 0 && nowMs - a.askedMs >= kWithheldPatienceMs;
            if ((a.askedMs != 0 && !lost) || !(a.wanted || lost) || nowMs < a.notBeforeMs) continue;
            a.wanted = false;
            a.askedMs = nowMs;
            ask.push_back(entry.first);
        }
    }
    for (const std::string& userId : ask) {
        // Whose list is here by now, far enough: nothing to ask.
        {
            std::lock_guard<std::mutex> late(lateMutex_);
            for (const OutboxEntry& note : store_.LateCopies(userId, DevicesOf(userId).seq)) SendLate(note);
        }
        // Settled with the answer are the copies that are here now: one held
        // back from here on is a question of its own.
        if (!store_.AskedWithheld(userId)) {
            std::lock_guard<std::mutex> lock(devicesMutex_);
            withheldAsks_[userId].askedMs = 0;
            continue;
        }
        relay->Request("GET", "/v1/users/" + userId + "/devices?since=" + std::to_string(DevicesOf(userId).seq),
                       nullptr, [this, userId](const RelayResponse& r) {
            const bool retry = r.status == 0 || r.status >= 500 || r.status == 401 || r.status == 429;
            if (!retry) SettleWithheld(userId, r);
            {
                std::lock_guard<std::mutex> lock(devicesMutex_);
                WithheldAsk& a = withheldAsks_[userId];
                a.askedMs = 0;
                if (retry) {
                    a.wanted = true;
                    a.notBeforeMs = NowMs() + kWithheldRetryMs;
                }
            }
            Wake();
        });
    }
}

void DirectProvider::SettleWithheld(const std::string& userId, const RelayResponse& answer) {
    if (answer.Ok()) {
        if (userId != identity_.userId) {
            TakeDevices(userId, answer.body);
        } else {
            NoteSkipped(userId, answer.body["skip"]);
            TakeOwnEntries(answer.body);
            if (answer.body["seq"].GetInteger(0) > GetOwnDevices().seq) TendOwnDevices();
        }
    }
    // Who is out by this answer - and by what was known before, when it does
    // not say (we may not see their devices any more).
    std::set<std::string> out;
    const bool said = answer.Ok() && answer.body["skip"].IsArray();
    if (said) {
        for (const auto& device : answer.body["skip"].GetElements()) out.insert(device.GetString());
    }
    std::set<std::string> dropped;
    std::lock_guard<std::mutex> late(lateMutex_);
    for (const OutboxEntry& copy : store_.Withheld(userId)) {
        const std::string device = DeviceOfAddress(copy.recipient);
        // (By the list as it is here now: as far as their ID signed it, and
        // as we may see it.)
        if (device.empty()) {
            SendLate(copy);
            continue;
        }
        if (said ? out.count(device) != 0 : IsSkipped(userId, device)) dropped.insert(copy.recipient);
        else SendHeldBack(copy);
    }
    for (const std::string& address : dropped) store_.DropWithheld(address);
}

void DirectProvider::SendHeldBack(const OutboxEntry& copy) {
    QueuePartsFor(copy);
    store_.ReleaseWithheld(copy.clientId, copy.recipient);
}

void DirectProvider::QueuePartsFor(const OutboxEntry& copy) {
    UltraCanvas::JSONParseResult parsed;
    const JSONValue body = UltraCanvas::JSON::Parse(copy.body, &parsed);
    const bool own = body["type"].GetString() == "own";
    const JSONValue& said = own ? body["body"] : body;
    // A file of ours: its parts too, from the file as it lies here.
    if (said["type"].GetString() == "file" && said["parts"].GetInteger(0) > 0) {
        const std::string fileId = said["file"].GetString();
        UltraIMMessage message;
        if (store_.FindMessageByFile(identity_.userId, fileId, message) && message.isOwn) {
            for (int64_t seq = 0; seq < said["parts"].GetInteger(0); ++seq) {
                std::string part = PartBody(message.attachment.localPath, message.attachment.fileSizeBytes, fileId,
                                            static_cast<int>(seq));
                if (own && !part.empty()) part = OwnCopyOf(body["peer"].GetString(), part);
                if (part.empty()) break;
                QueueBody(copy.conversation, {copy.recipient}, "c-" + fileId + "-" + std::to_string(seq), part,
                          copy.timestampMs, false);
            }
        }
    }
}

// ============================================================================
// WHAT A DEVICE LINKED A MOMENT AGO WOULD MISS
// A message is written for the devices its writer knows of. One that was
// linked since - the relay tells everybody, one after the other - is not
// among them, and nobody would ever send it that message again: what comes
// from before a device was linked is its owner's to bring over, not ours.
// So each message keeps by which state of the list it was written
// (OutboxEntry::listSeq), and whoever takes it says how far the list is
// then: the relay with its answer, the device at the other end of a direct
// link with its confirmation. When that is further, the list is read, and
// the devices that came on it in between get the message as well. Those that
// are linked after it left do not.
// The relay's word is exact: it holds the list. So is a main device's: it
// writes it. A linked device may hear of a new one late, so its word only
// counts for what it does know of.
// ============================================================================

void DirectProvider::AssumeDevices(const std::string& userId, const DeviceListState& list, bool adding) {
    std::lock_guard<std::mutex> lock(devicesMutex_);
    if (userId != identity_.userId) {
        peerDevices_[userId] = list;
        return;
    }
    ownDevices_ = list;
    ownEntries_.resize(std::min(ownEntries_.size(), static_cast<size_t>(list.seq)));
    addingDevice_ = adding;
}

bool DirectProvider::NoteLeftBy(const std::string& clientId, const std::string& userId, int64_t listSeq, bool exact) {
    if (!store_.NoteLeft(clientId, userId, listSeq, exact)) return false;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        withheldAsks_[userId].wanted = true;
    }
    Wake();
    return true;
}

void DirectProvider::SendLate(const OutboxEntry& note) {
    const std::string userId = note.recipient;
    const bool own = userId == identity_.userId;
    for (const ListedDevice& device : DevicesOf(userId).devices) {
        if (device.sinceSeq <= note.listSeq || device.sinceSeq > note.listUpTo) continue;
        if (own && device.id == GetDeviceId()) continue;
        OutboxEntry copy = note;
        copy.recipient = DeviceAddress(userId, device.id);
        copy.withheld = false;
        copy.attempts = 0;
        copy.listSeq = -1;          // the others are seen to here
        copy.listUpTo = 0;
        if (IsSkipped(userId, device.id)) {
            HoldBack(copy.conversation, {copy.recipient}, copy.clientId, copy.body, copy.timestampMs);
            continue;
        }
        QueuePartsFor(copy);
        store_.AddOutbox(copy);
    }
    store_.RemoveOutbox(note.clientId, userId);
}

void DirectProvider::PassOnOutbox(const std::string& address, int64_t listSeq) {
    for (OutboxEntry copy : store_.Outbox(address)) {
        if (copy.listSeq < 0) continue;
        if (listSeq != 0) {
            NoteLeftBy(copy.clientId, UserOfAddress(address), listSeq, false);
            continue;
        }
        // Known by its certificate alone, and so the only one known: written
        // again to whoever is known now (Pump).
        copy.recipient = UserOfAddress(address);
        copy.listSeq = -1;
        store_.AddOutbox(copy);
    }
}

void DirectProvider::TakeOwnEntries(const JSONValue& shown) {
    DeviceListState list;
    std::vector<DeviceEntry> entries;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        list = ownDevices_;
        entries = ownEntries_;
    }
    const int64_t before = list.seq;
    if (before == 0) return;            // none yet: begun, or read whole (TendOwnDevices)
    std::vector<DeviceEntry> more;
    for (const auto& entry : shown["entries"].GetElements()) more.push_back(DeviceEntry::FromJson(entry));
    std::string error;
    FollowDeviceList(identity_.userId, identity_.signPublic, more, list, error);
    if (list.seq == before) return;
    for (const DeviceEntry& entry : more) {
        if (entry.seq > before && entry.seq <= list.seq) entries.push_back(entry);
    }
    KeepOwnDevices(list, entries);
}

void DirectProvider::TellDevices(const std::string& note) {
    UltraIMEvent event;
    event.type = UltraIMEventType::DevicesChange;
    event.providerId = providerId_;
    event.errorText = note;
    Emit(event);
}

void DirectProvider::ForgetDevice(const std::string& address) {
    sessions_.ForgetPeer(address);
    // And a link with it ends: it is its owner's device no more.
    links_.Close(address);
}

// ============================================================================
// IS THIS DEVICE STILL LET IN?
// ============================================================================

void DirectProvider::TendSession(int64_t nowMs) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !(HasRelaySession() || loggedOutHere_) || relay->IsSocketOpen()) return;
    if (nowMs - sessionCheckedMs_ < timings_.sessionCheckMs) return;
    CheckSession();
}

void DirectProvider::CheckSession() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !(HasRelaySession() || loggedOutHere_) || checkingSession_.exchange(true)) return;
    sessionCheckedMs_ = NowMs();
    RelayClient* client = relay.get();      // its callbacks run before Stop() returns
    client->Request("GET", "/v1/devices?since=" + std::to_string(GetOwnDevices().seq), nullptr,
                    [this, client](const RelayResponse& r) {
        // Not let in with the sign-in it has: it ended - or this device is out.
        if (r.status == 401) return RenewSession(client);
        checkingSession_ = false;
    });
}

void DirectProvider::RenewSession(RelayClient* relay) {
    JSONValue challenge = JSONValue::MakeObject();
    challenge.Set("user_id", JSONValue(identity_.userId));
    relay->Request("POST", "/v1/login/challenge", &challenge, [this, relay](const RelayResponse& c) {
        if (!c.Ok()) {
            checkingSession_ = false;
            if (c.status == 410) OnIdDeleted(c, nullptr);
            return;
        }
        const std::string nonce = c.body["nonce"].GetString();
        const std::string device = GetDeviceId();
        JSONValue login = JSONValue::MakeObject();
        login.Set("user_id", JSONValue(identity_.userId));
        login.Set("device", JSONValue(device));
        login.Set("nonce", JSONValue(nonce));
        login.Set("signature", JSONValue(Sign(device_, LoginMessage(nonce, device))));
        login.Set("requests", JSONValue(true));
        relay->Request("POST", "/v1/login", &login, [this, relay](const RelayResponse& l) {
            checkingSession_ = false;
            const std::string refused = l.body["error"].GetString();
            if (l.Ok()) {
                // Only the sign-in had ended - or this device was let back
                // in: the connection comes back with the new one.
                relay->SetToken(l.body["token"].GetString());
                if (loggedOutHere_.exchange(false)) {
                    // Away for a while - or never in, when it was logged out
                    // before it started: what a sign-in does, done now.
                    SetState(UltraIMConnectionState::Reconnecting);
                    AfterLogin();
                }
                relay->ReconnectNow();
            } else if (l.status == 403 && refused == "device_removed") {
                bool erase = false;
                std::string why;
                if (WasTakenOut(l.body["devices"], erase, why)) ForgetIdentityHere(erase, true, why);
                else SetState(UltraIMConnectionState::Error, why);
            } else if (l.status == 403 && refused == "logged_out") {
                // Said once; asked again from time to time (TendSession).
                if (!loggedOutHere_.exchange(true)) SetState(UltraIMConnectionState::Error, kLoggedOut);
            } else if (l.status == 403 && refused == "id_blocked") {
                // By the operator of the relay (1.18), which says why.
                SetState(UltraIMConnectionState::Error, l.error);
            } else if (l.status == 403 && refused == "unknown_device") {
                SetState(UltraIMConnectionState::Error,
                         "This device is no longer one of this ChatCube ID's devices.");
            }
        });
    });
}

bool DirectProvider::WasTakenOut(const JSONValue& shown, bool& erase, std::string& why) {
    erase = false;
    const std::string mine = GetDeviceId();
    DeviceListState state;
    std::vector<DeviceEntry> held;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        state = ownDevices_;
        held = ownEntries_;
    }
    const bool wasMain = state.mainDevice == mine;
    std::vector<DeviceEntry> entries;
    for (const auto& entry : shown["entries"].GetElements()) entries.push_back(DeviceEntry::FromJson(entry));
    // The relay's word is not enough to forget an ID: the list it shows has
    // to continue the one this device holds, entry by entry under the ID's
    // key, and has to be what takes this device off.
    std::string error;
    const DeviceListStep step = FollowDeviceList(identity_.userId, identity_.signPublic, entries, state, error);
    if ((step != DeviceListStep::Followed && step != DeviceListStep::Same) || state.Has(mine) ||
        !state.WasRemoved(mine)) {
        why = "The relay says this device was taken off your ChatCube ID, but cannot show that your ID said so. "
              "Nothing was changed on this device.";
        return false;
    }
    for (const DeviceEntry& entry : entries) {
        if (entry.device == mine && entry.action == "remove") erase = entry.note == "erase";
    }
    if (wasMain) {
        why = "Your ChatCube ID has a new main device, and this device is no longer one of its devices. To use "
              "it again, link it from the new main device.";
    } else if (erase) {
        why = "This device was removed from your ChatCube ID on the main device, and the chats kept on it were "
              "deleted, as was asked there.";
    } else {
        why = "This device was removed from your ChatCube ID on the main device. To use it again, link it again "
              "from there.";
    }
    return true;
}

// ============================================================================
// THE ID IS ON THIS DEVICE NO MORE
// ============================================================================

void DirectProvider::ForgetIdentityHere(bool erase, bool keepSpare, const std::string& why,
                                        std::function<void()> done) {
    Enqueue([this, erase, keepSpare, why, done]() {
        ForgetIdentityNow(erase, keepSpare);
        if (done) done();
        UltraIMEvent event;
        event.type = UltraIMEventType::AccountGone;
        event.providerId = providerId_;
        event.errorText = why;
        Emit(event);
    });
}

void DirectProvider::ForgetIdentityNow(bool erase, bool keepSpare) {
    SignOut();
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        linking_ = Linking();
    }
    // The chats first, while the vault still has their key.
    if (erase) {
        EraseContent();
    } else if (store_.IsOpen()) {
        // Kept, should the ID come back to this device. What goes is what
        // was this device's as a device of the ID: its sessions - they were
        // with the key it had - what waited to go out, and the list.
        store_.DropSessions();
        store_.DropOutbox();
        store_.SetSetting(kOwnDevicesSetting, std::string());
        store_.Close();
    }
    std::string password;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        password = vaultPassword_;
    }
    WithVault([keepSpare](UltraVault::DeviceKeyVault& v) {
        for (const char* item : {"identity", "linked", "device", "totp", "profile"}) v.Remove(item);
        // A spare key stays where a device was only told that it is out -
        // "erase" too leaves it: the main device that says so may be the one
        // in the wrong hands, and the copy is what its owner comes back with.
        if (!keepSpare) v.Remove("spare");
    });
    // A password that protected the ID's sign-in protects nothing now: the
    // vault opens with this device's key again, as a new one does.
    if (!password.empty()) {
        vault_.ChangePassphrase(password, UltraVault::DeviceKeyVault::NewDeviceKey(), true);
        vault_.Lock();
    }
    UltraCrypt_SecureZero(password.data(), password.size());
    identitySettled_ = false;
    identity_ = Identity();
    device_ = Identity();
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        ownDevices_ = DeviceListState();
        ownEntries_.clear();
        mainToken_.clear();
        recoveredEntries_.clear();
        skipped_.clear();
        withheldAsks_.clear();
    }
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        vaultPassword_.clear();
        totpSecret_ = UltraCryptSecureBuffer();
        pendingTotp_.Clear();
        codeAccepted_ = false;
        email_.clear();
        phone_.clear();
        profileUnsent_ = 0;
        profileRelay_.clear();
        logoutAddress_.clear();
        spareWords_.clear();
        spareFor_.clear();
        if (!keepSpare) spareCopy_.clear();
    }
    logoutOffered_ = false;
    loggedOutHere_ = false;
    waitsForEmail_ = false;
    mainElsewhere_ = false;
    for (const char* key : {"device_name", "device_name_sent", "spare_device", "spare_pending"})
        start_.Set(key, std::string());
    start_.Set("signin_code", "0");
    start_.Set("totp_last_step", "0");
}

void DirectProvider::EraseContent() {
    namespace fs = std::filesystem;
    store_.Close();
    std::error_code ec;
    for (const char* suffix : {"", "-wal", "-shm", "-journal"})
        fs::remove(UltraCanvas::PathFromUtf8(databasePath_ + suffix), ec);
    const fs::path dir = UltraCanvas::PathFromUtf8(config_.dataDirectory) / UltraCanvas::PathFromUtf8(providerId_);
    for (const char* folder : {"media", "pictures", "cloud"}) fs::remove_all(dir / folder, ec);
    WithVault([](UltraVault::DeviceKeyVault& v) { v.Remove("store-key"); });
    std::lock_guard<std::mutex> lock(accountMutex_);
    storeKey_.reset();
}

} // namespace UltraIMDirect
