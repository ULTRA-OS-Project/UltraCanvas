// Plugins/UltraIM/direct/DirectLinkDevices.cpp
// ChatCube Direct - the account's devices as their owner sees them, and one
// more linked: the two sides of a pairing carried through the relay
//
// A device is linked in a pairing (DirectLinking.h says how the two come to
// trust each other). This file is what carries it: the new device opens the
// pairing at the relay with nobody signed in and shows its code; the ID's
// main device joins with that code; each leaves its frames there and asks for
// the other's (POST /v1/link/{id}, once a second - a pairing lasts minutes).
// When the owner has said yes, the main device signs the new device's key
// into the ID's list, tells the relay, and hands the new device the grant:
// the ID's public key, its name, the relay, the list. The new device keeps
// that - never the ID's key - and signs in with its own.
//
// What a linked device cannot do, for want of the ID's key, it says so
// instead of doing (IsLinkedDevice): adding and removing devices, changing a
// group's members, direct links and calls. Those move to a device's own key
// with the next phase.
//
// Version: 0.2.0 - a device that holds the ID's key and is not on its list is linked too: it gives the key up and
//                  keeps its chats
// Version: 0.1.1 - what the owner writes while the entry for a new device is on its way is for that device too
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectShared.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr size_t kMaxDeviceName = 40;       // bytes, as the relay keeps it
constexpr int    kGrantTries = 3;

std::string Trim(const std::string& text) {
    size_t first = 0, last = text.size();
    while (first < last && std::isspace(static_cast<unsigned char>(text[first]))) ++first;
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) --last;
    return text.substr(first, last - first);
}

// A name as the relay keeps it: trimmed, and no longer than it takes - cut
// between two characters, never inside one.
std::string DeviceName(const std::string& text) {
    std::string name = Trim(text);
    if (name.size() > kMaxDeviceName) {
        size_t cut = kMaxDeviceName;
        while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0) == 0x80) --cut;
        name = Trim(name.substr(0, cut));
    }
    return name;
}

// A relay's address without what does not tell two apart: the scheme, a
// slash at the end, upper case.
std::string RelayName(std::string url) {
    const size_t scheme = url.find("://");
    if (scheme != std::string::npos) url = url.substr(scheme + 3);
    while (!url.empty() && url.back() == '/') url.pop_back();
    std::transform(url.begin(), url.end(), url.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return url;
}

UltraIMResult LinkError(const RelayResponse& r) {
    if (RelayLacksIt(r))
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                    "This relay cannot link devices yet - it needs ChatCube relay 1.12.0 or later");
    return RelayError(r, UltraIMResultCode::InvalidArgument);
}

bool SameLink(const UltraIMDeviceLink& a, const UltraIMDeviceLink& b) {
    return a.step == b.step && a.number == b.number && a.deviceName == b.deviceName && a.code == b.code &&
           a.accountName == b.accountName && a.errorText == b.errorText;
}

} // namespace

// ============================================================================
// THE ACCOUNT'S DEVICES
// ============================================================================

void DirectProvider::FetchDevices(UltraIMDevicesCallback onResult) {
    if (!onResult) return;
    if (!identity_.IsKnown()) {
        onResult(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"), {});
        return;
    }
    // Which devices are the ID's is what the ID signed, as this device
    // follows it. The relay adds what it tells their owner - a name, times -
    // and nothing it says puts a device on the list or takes one off.
    const DeviceListState list = GetOwnDevices();
    const std::string own = GetDeviceId();
    std::vector<UltraIMDevice> devices;
    for (const ListedDevice& listed : list.devices) {
        UltraIMDevice device;
        device.deviceId = listed.id;
        device.isMain = listed.id == list.mainDevice;
        device.isThisDevice = listed.id == own;
        if (device.isThisDevice) {
            device.name = start_.Get("device_name");
            device.isOnline = HasRelaySession();
        }
        device.isLoggedOut = IsSkipped(identity_.userId, listed.id) || (device.isThisDevice && loggedOutHere_);
        devices.push_back(device);
    }
    // Which of them keeps the spare key, as far as this device knows: itself,
    // or - on the main device - the one it gave it to.
    const UltraIMDeviceSafety safety = GetDeviceSafety();
    for (UltraIMDevice& device : devices) {
        device.keepsSpareKey = device.isThisDevice ? safety.keepsSpareKey
                                                   : (!safety.spareKeyDeviceId.empty() &&
                                                      device.deviceId == safety.spareKeyDeviceId);
    }
    std::stable_sort(devices.begin(), devices.end(),
                     [](const UltraIMDevice& a, const UltraIMDevice& b) { return a.isMain && !b.isMain; });
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession()) {
        onResult(UltraIMResult::Ok(), devices);
        return;
    }
    relay->Request("GET", "/v1/devices?since=" + std::to_string(list.seq), nullptr,
                   [this, onResult, devices](const RelayResponse& r) mutable {
        if (r.Ok()) {
            // Whether a device can be logged out from here, and what
            // confirms it (relay 1.13; an authenticator's code: 1.14).
            NoteLogoutOffer(r.body);
            for (const auto& told : r.body["devices"].GetElements()) {
                const std::string id = told["device"].GetString();
                for (UltraIMDevice& device : devices) {
                    if (device.deviceId != id) continue;
                    if (!told["name"].GetString().empty()) device.name = told["name"].GetString();
                    device.addedMs = told["added_at"].GetInteger(0) * 1000;
                    device.lastOnlineMs = told["last_seen"].GetInteger(0) * 1000;
                    device.isOnline = device.isOnline || told["online"].GetBoolean(false);
                    device.loggedOutMs = told["logged_out_at"].GetInteger(0) * 1000;
                    device.isLoggedOut = device.loggedOutMs != 0;
                }
            }
        }
        onResult(UltraIMResult::Ok(), devices);
    });
}

void DirectProvider::RenameDevice(const std::string& deviceId, const std::string& name,
                                  UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!identity_.IsKnown() || !relay || !HasRelaySession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "The relay is not connected"));
        return;
    }
    const std::string named = DeviceName(name);
    if (deviceId != GetDeviceId() && IsLinkedDevice()) {
        finish(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                    "Another device is named on your main device"));
        return;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("name", JSONValue(named));
    relay->Request("PUT", "/v1/devices/" + deviceId, &body, [this, finish, deviceId, named](const RelayResponse& r) {
        if (!r.Ok()) return finish(LinkError(r));
        if (deviceId == GetDeviceId()) {
            start_.Set("device_name", named);
            start_.Set("device_name_sent", named);
        }
        finish(UltraIMResult::Ok());
        UltraIMEvent event;
        event.type = UltraIMEventType::DevicesChange;
        event.providerId = providerId_;
        Emit(event);
    });
}

void DirectProvider::SendDeviceName() {
    std::shared_ptr<RelayClient> relay = Relay();
    const std::string name = start_.Get("device_name");
    if (!relay || name.empty() || start_.Get("device_name_sent") == name) return;
    JSONValue body = JSONValue::MakeObject();
    body.Set("name", JSONValue(name));
    relay->Request("PUT", "/v1/devices/" + GetDeviceId(), &body, [this, name](const RelayResponse& r) {
        if (r.Ok()) start_.Set("device_name_sent", name);
    });
}

void DirectProvider::NoteOwnDevicesChanged(const DeviceListState& before, const DeviceListState& after) {
    // (Not the list read at a start, nor its beginning: a change to one that
    // was there.)
    if (before.seq == 0 || after.seq <= before.seq) return;
    const std::string own = GetDeviceId();
    std::vector<std::string> added;
    for (const ListedDevice& device : after.devices) {
        if (!before.Has(device.id) && device.id != own) added.push_back(device.id);
    }
    if (added.empty()) added.push_back(std::string());
    for (const std::string& device : added) {
        UltraIMEvent event;
        event.type = UltraIMEventType::DevicesChange;
        event.providerId = providerId_;
        event.contactId = device;       // a device that was just linked ("" : another change)
        Emit(event);
    }
}

// ============================================================================
// A PAIRING, CARRIED
// ============================================================================

UltraIMDeviceLink DirectProvider::GetDeviceLink() const {
    std::lock_guard<std::mutex> lock(linkMutex_);
    return linking_.shown;
}

void DirectProvider::TellLink(const UltraIMDeviceLink& shown) {
    UltraIMEvent event;
    event.type = UltraIMEventType::DeviceLinkChange;
    event.providerId = providerId_;
    event.deviceLink = shown;
    event.errorText = shown.errorText;
    Emit(event);
}

void DirectProvider::CloseLink(const std::string& linkId, const std::string& token) {
    if (linkId.empty()) return;
    // The new device with its own client and its token; the main device
    // with its session.
    std::shared_ptr<RelayClient> relay = token.empty() ? Relay() : linkRelay_;
    if (!relay) return;
    JSONValue body = JSONValue::MakeObject();
    if (!token.empty()) body.Set("token", JSONValue(token));
    relay->Request("POST", "/v1/link/" + linkId + "/close", &body, [](const RelayResponse&) {});
}

void DirectProvider::FailLink(const std::string& why) {
    UltraIMDeviceLink shown;
    std::string linkId, token;
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        if (!linking_.active) return;
        linking_.active = false;
        linking_.shown.step = UltraIMDeviceLinkStep::Failed;
        linking_.shown.errorText = why;
        shown = linking_.shown;
        linkId = linking_.linkId;
        token = linking_.token;
    }
    CloseLink(linkId, token);
    TellLink(shown);
}

void DirectProvider::CancelDeviceLink() {
    std::string linkId, token;
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        if (!linking_.active) {
            linking_.shown = UltraIMDeviceLink();
            return;
        }
        linking_.active = false;
        linkId = linking_.linkId;
        token = linking_.token;
        linking_.shown = UltraIMDeviceLink();
    }
    CloseLink(linkId, token);
    TellLink(UltraIMDeviceLink());
}

void DirectProvider::StartDeviceLink(const std::string& server, const std::string& deviceName,
                                     UltraIMDeviceLinkCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r, const UltraIMDeviceLink& l) { if (onResult) onResult(r, l); };
    // (Or one that does not let this device in: linked, it is a device of
    // that ID - FinishLinkHere.)
    if (!TakesAnIdentity()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "This device has a ChatCube ID already - a device is linked while it has none"), {});
        return;
    }
    const std::string url = Trim(server).empty() ? start_.Get("relay_url") : Trim(server);
    if (url.empty()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "A device is linked through your relay - type its address"), {});
        return;
    }
    // The key this device will sign in with: made now, so that the main
    // device can sign for it.
    std::string error;
    if (!EnsureDeviceKey(error)) {
        finish(UltraIMResult::Error(UltraIMResultCode::PluginError, error), {});
        return;
    }
    CancelDeviceLink();         // one at a time
    // A client of its own: there is no session yet. The one before is stopped
    // here, on the caller's thread, never inside its own callback.
    if (linkRelay_) linkRelay_->Stop();
    linkRelay_ = std::make_shared<RelayClient>();
    linkRelay_->SetBaseUrl(url);
    std::string name = DeviceName(deviceName);
    if (name.empty()) name = "New device";
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        linking_ = Linking();
        if (linking_.fresh.Begin(device_, name, error)) {
            linking_.active = true;
            linking_.asNew = true;
            linking_.busy = true;
            linking_.shown.isNewDevice = true;
            linking_.shown.deviceName = name;
            linking_.shown.step = UltraIMDeviceLinkStep::Waiting;
        }
    }
    if (!error.empty()) {
        finish(UltraIMResult::Error(UltraIMResultCode::PluginError, error), {});
        return;
    }
    RelayClient* relay = linkRelay_.get();      // its callbacks run before Stop() returns
    relay->Request("POST", "/v1/link", nullptr, [this, relay, finish](const RelayResponse& r) {
        // (Nobody is called back under the lock.)
        UltraIMDeviceLink shown;
        UltraIMResult result = UltraIMResult::Ok();
        {
            std::lock_guard<std::mutex> lock(linkMutex_);
            if (!linking_.active || !linking_.asNew) {
                result = UltraIMResult::Error(UltraIMResultCode::InvalidState, "The pairing was ended");
            } else if (!r.Ok() || r.body["link_id"].GetString().empty()) {
                linking_ = Linking();
                result = r.Ok() ? UltraIMResult::Error(UltraIMResultCode::NetworkError, "The relay opened no pairing")
                                : LinkError(r);
            } else {
                linking_.busy = false;
                linking_.linkId = r.body["link_id"].GetString();
                linking_.token = r.body["token"].GetString();
                linking_.shown.code = LinkCodeShown(r.body["code"].GetString());
                linking_.shown.qrText = linking_.fresh.Qr(relay->GetBaseUrl(), linking_.linkId).ToText();
                linking_.shown.expiresAtMs = NowMs() + r.body["expires_in"].GetInteger(600) * 1000;
                linking_.toSend.push_back(linking_.fresh.Hello());
                shown = linking_.shown;
            }
        }
        finish(result, shown);
        Wake();
    });
}

void DirectProvider::JoinDeviceLink(const UltraIMDeviceLinkRequest& request, UltraIMDeviceLinkCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r, const UltraIMDeviceLink& l) { if (onResult) onResult(r, l); };
    if (IsLinkedDevice()) {
        finish(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                    "A device is linked from your main device - this one is a linked device itself"),
               {});
        return;
    }
    if (!identity_.IsValid() || !Relay() || !HasRelaySession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "The relay is not connected"), {});
        return;
    }
    // (The password is stretched to check it: on the worker thread.)
    Enqueue([this, request, onResult]() { JoinDeviceLinkNow(request, onResult); });
}

void DirectProvider::JoinDeviceLinkNow(const UltraIMDeviceLinkRequest& request, UltraIMDeviceLinkCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r, const UltraIMDeviceLink& l) { if (onResult) onResult(r, l); };
    // Whoever sits at an open ChatCube does not link a device with it: what
    // protects the sign-in is asked for again.
    const UltraIMSignInProtection protection = GetSignInProtection();
    if (UltraIM_ProtectionHasPassword(protection)) {
        if (request.password.empty()) {
            finish(UltraIMResult::Error(UltraIMResultCode::NeedsInput, "Type your ChatCube password to link a device"),
                   {});
            return;
        }
        // The password opens the vault, or it is not the password.
        const bool opens = vault_.UseWithPassphrase(request.password, [](UltraVault::DeviceKeyVault&) {}) ==
                           UltraVault::UnlockStatus::Ok;
        if (!opens) {
            finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed, "That is not your ChatCube password"), {});
            return;
        }
    }
    if (UltraIM_ProtectionHasCode(protection)) {
        if (Trim(request.otpCode).empty()) {
            finish(UltraIMResult::Error(UltraIMResultCode::NeedsInput,
                                        "Type the code your authenticator app shows for ChatCube to link a device"),
                   {});
            return;
        }
        uint64_t step = 0;
        std::string why;
        bool right = false;
        {
            std::lock_guard<std::mutex> lock(accountMutex_);
            right = CheckCode(totpSecret_, request.otpCode,
                              static_cast<uint64_t>(std::strtoull(start_.Get("totp_last_step").c_str(), nullptr, 10)),
                              step, why);
        }
        if (!right) {
            finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed, why), {});
            return;
        }
        start_.Set("totp_last_step", std::to_string(step));
    }

    // What the new device shows: its QR code, read, or its pairing code, typed.
    LinkQr qr;
    const bool fromQr = LinkQr::FromText(Trim(request.code), qr);
    const std::string code = fromQr ? std::string() : LinkCodeTyped(request.code);
    if (!fromQr && code.empty()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                    "A pairing code has eight letters and digits, as the new device shows them"), {});
        return;
    }
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession()) {
        finish(UltraIMResult::Error(UltraIMResultCode::NotConnected, "The relay is not connected"), {});
        return;
    }
    CancelDeviceLink();
    std::string error;
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        linking_ = Linking();
        if (linking_.main.Begin(fromQr ? &qr : nullptr, error)) {
            linking_.active = true;
            linking_.busy = true;
            linking_.shown.step = UltraIMDeviceLinkStep::Waiting;
        }
    }
    if (!error.empty()) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, error), {});
        return;
    }
    JSONValue body = JSONValue::MakeObject();
    if (fromQr) body.Set("link_id", JSONValue(qr.linkId));
    else body.Set("code", JSONValue(code));
    const std::string theirRelay = fromQr ? qr.relay : std::string();
    relay->Request("POST", "/v1/link/join", &body, [this, relay, finish, theirRelay](const RelayResponse& r) {
        UltraIMDeviceLink shown;
        UltraIMResult result = UltraIMResult::Ok();
        {
            std::lock_guard<std::mutex> lock(linkMutex_);
            if (!linking_.active || linking_.asNew) {
                result = UltraIMResult::Error(UltraIMResultCode::InvalidState, "The pairing was ended");
            } else if (!r.Ok()) {
                linking_ = Linking();
                result = LinkError(r);
                // A QR code names its relay: the two must be at the same one.
                if (r.status == 404 && !theirRelay.empty() && RelayName(theirRelay) != RelayName(relay->GetBaseUrl()))
                    result.message = "The new device is at another relay (" + RelayName(theirRelay) +
                                     ") than this ChatCube ID (" + RelayName(relay->GetBaseUrl()) +
                                     ") - give it this one's address and start again there";
            } else {
                linking_.busy = false;
                linking_.linkId = r.body["link_id"].GetString();
                linking_.shown.expiresAtMs = NowMs() + r.body["expires_in"].GetInteger(600) * 1000;
                shown = linking_.shown;
            }
        }
        finish(result, shown);
        Wake();
    });
}

void DirectProvider::ConfirmDeviceLink(bool confirmed, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!confirmed) {
        CancelDeviceLink();
        finish(UltraIMResult::Ok());
        return;
    }
    bool asked = false;
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        Linking& l = linking_;
        asked = l.active && (l.shown.step == UltraIMDeviceLinkStep::Compare ||
                             l.shown.step == UltraIMDeviceLinkStep::Approve);
        if (asked && l.asNew) {
            l.fresh.Confirm();
        } else if (asked) {
            l.main.Confirm();
            l.approved = true;
        }
    }
    if (!asked) {
        finish(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "No device is waiting to be linked"));
        return;
    }
    AdvanceLink();
    finish(UltraIMResult::Ok());
    Wake();
}

void DirectProvider::TendLinking(int64_t nowMs) {
    std::shared_ptr<RelayClient> relay;
    JSONValue body = JSONValue::MakeObject();
    std::string linkId;
    bool sends = false, expired = false, advance = false;
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        Linking& l = linking_;
        if (!l.active || l.linkId.empty()) return;
        if (l.shown.expiresAtMs != 0 && nowMs > l.shown.expiresAtMs) {
            expired = true;
        } else {
            // (A grant that waits for the list to be read again.)
            advance = !l.asNew && l.approved && !l.granting && !l.granted && nowMs >= l.grantAfterMs;
            if (!l.busy && (!l.toSend.empty() || nowMs - l.askedMs >= timings_.linkPollMs)) {
                relay = l.asNew ? linkRelay_ : Relay();
                if (relay) {
                    l.busy = true;
                    l.askedMs = nowMs;
                    linkId = l.linkId;
                    if (l.asNew) body.Set("token", JSONValue(l.token));
                    if (!l.toSend.empty()) {
                        body.Set("frame", JSONValue(l.toSend.front()));
                        sends = true;
                    }
                    body.Set("after", JSONValue(l.read));
                }
            }
        }
    }
    if (expired) return FailLink("The pairing took too long - start again on the new device");
    if (advance) AdvanceLink();
    if (relay) {
        relay->Request("POST", "/v1/link/" + linkId, &body,
                       [this, sends](const RelayResponse& r) { OnLinkAnswer(r, sends); });
    }
}

void DirectProvider::OnLinkAnswer(const RelayResponse& r, bool sent) {
    std::string failed;
    bool done = false;
    UltraIMDeviceLink shown;
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        Linking& l = linking_;
        if (!l.active) return;
        l.busy = false;
        if (r.status == 0) return;          // out of reach just now: asked again
        if (!r.Ok()) {
            failed = r.status == 404 ? "The pairing has ended - start again on the new device"
                                     : LinkError(r).message;
        } else {
            if (sent && !l.toSend.empty()) l.toSend.erase(l.toSend.begin());
            std::string error;
            for (const auto& frame : r.body["frames"].GetElements()) {
                std::vector<std::string> out;
                const bool taken = l.asNew ? l.fresh.Take(frame.GetString(), out, error)
                                           : l.main.Take(frame.GetString(), out, error);
                if (!taken) {
                    failed = error.empty() ? "The pairing failed" : error;
                    break;
                }
                l.toSend.insert(l.toSend.end(), out.begin(), out.end());
            }
            l.read = r.body["next"].GetInteger(l.read);
            // The main device is done once the new one's grant is at the relay.
            if (failed.empty() && !l.asNew && l.granted && l.toSend.empty()) {
                l.active = false;
                l.shown.step = UltraIMDeviceLinkStep::Done;
                shown = l.shown;
                done = true;
            }
        }
    }
    if (!failed.empty()) return FailLink(failed);
    if (done) return TellLink(shown);
    AdvanceLink();
    Wake();
}

void DirectProvider::AdvanceLink() {
    UltraIMDeviceLink shown;
    bool changed = false, finishHere = false, grant = false;
    LinkGrant granted;
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        Linking& l = linking_;
        if (!l.active) return;
        UltraIMDeviceLink next = l.shown;
        if (l.asNew) {
            switch (l.fresh.GetStep()) {
                case LinkStep::Compare:
                    next.step = UltraIMDeviceLinkStep::Compare;
                    next.number = l.fresh.Number();
                    break;
                case LinkStep::Agreed:
                    next.step = UltraIMDeviceLinkStep::Linking;
                    break;
                case LinkStep::Done:
                    next.step = UltraIMDeviceLinkStep::Linking;
                    if (!l.finishing) {
                        l.finishing = true;
                        finishHere = true;
                        granted = l.fresh.Grant();
                    }
                    break;
                default:
                    break;
            }
        } else if (l.main.HasDevice()) {
            // Only once the new device has said who it is: that is what the
            // owner is asked about.
            next.deviceName = l.main.Device().name;
            if (l.main.GetStep() == LinkStep::Compare) {
                next.step = UltraIMDeviceLinkStep::Compare;
                next.number = l.main.Number();
            } else if (l.main.GetStep() == LinkStep::Agreed) {
                if (!l.approved) {
                    next.step = UltraIMDeviceLinkStep::Approve;
                } else {
                    next.step = UltraIMDeviceLinkStep::Linking;
                    if (!l.granting && !l.granted && NowMs() >= l.grantAfterMs) {
                        l.granting = true;
                        grant = true;
                    }
                }
            }
        }
        changed = !SameLink(next, l.shown);
        l.shown = next;
        shown = next;
    }
    if (changed) TellLink(shown);
    if (finishHere) FinishLinkHere(granted);
    if (grant) GrantLink();
}

// ============================================================================
// THE MAIN DEVICE LINKS
// ============================================================================

void DirectProvider::GrantLink() {
    LinkedDevice device;
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        if (!linking_.active) return;
        device = linking_.main.Device();
    }
    std::shared_ptr<RelayClient> relay = Relay();
    if (!identity_.IsValid() || !relay || !HasRelaySession())
        return FailLink("The relay is not connected - the device was not linked");
    DeviceListState list;
    std::vector<DeviceEntry> entries;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        list = ownDevices_;
        entries = ownEntries_;
    }
    // The new device's key into the ID's list, signed with the ID's key -
    // which is why this is the main device's to do, and nobody else's.
    DeviceEntry entry;
    DeviceListState after = list;
    std::string error;
    if (!MakeDeviceEntry(identity_, list, "add", device.key, NowMs(), entry) ||
        !ApplyDeviceEntry(identity_.userId, identity_.signPublic, entry, after, error))
        return FailLink(error.empty() ? "This device cannot be linked" : "This device cannot be linked: " + error);
    JSONValue body = JSONValue::MakeObject();
    body.Set("entry", entry.ToJson());
    addingDevice_ = true;           // what the owner writes from here on is for it too (QueueForOwnDevices)
    relay->Request("POST", "/v1/devices", &body,
                   [this, relay, list, after, entries, entry, device](const RelayResponse& r) {
        if (!r.Ok()) addingDevice_ = false;
        if (r.status == 409) {
            // The list moved on meanwhile: read it, and sign again.
            bool again = false;
            {
                std::lock_guard<std::mutex> lock(linkMutex_);
                again = linking_.active && ++linking_.grantTries < kGrantTries;
                linking_.granting = false;
                linking_.grantAfterMs = NowMs() + 1500;
            }
            if (again) return TendOwnDevices();
        }
        if (!r.Ok()) {
            if (r.body["error"].GetString() == "too_many_devices")
                return FailLink("This ChatCube ID has as many linked devices as it may - remove one first");
            return FailLink(LinkError(r).message);
        }
        std::vector<DeviceEntry> all = entries;
        all.push_back(entry);
        KeepOwnDevices(after, all);
        addingDevice_ = false;
        const std::string id = DeviceIdFor(device.key);
        if (!device.name.empty()) {
            JSONValue name = JSONValue::MakeObject();
            name.Set("name", JSONValue(device.name));
            relay->Request("PUT", "/v1/devices/" + id, &name, [](const RelayResponse&) {});
        }
        // Whose device it is now: the ID's public key, and the list with the
        // new device on it. Not the ID's key.
        LinkGrant grant;
        grant.userId = identity_.userId;
        grant.idKey = identity_.signPublic;
        grant.displayName = OwnDisplayName();
        grant.relay = relay->GetBaseUrl();
        grant.entries = all;
        std::string frame, error;
        bool sealed = false;
        {
            std::lock_guard<std::mutex> lock(linkMutex_);
            if (!linking_.active) return;
            sealed = linking_.main.Seal(grant, frame, error);
            if (sealed) {
                linking_.toSend.push_back(frame);
                linking_.granted = true;
            }
        }
        if (!sealed) return FailLink(error);
        Wake();
    });
}

// ============================================================================
// THE NEW DEVICE IS LINKED
// ============================================================================

void DirectProvider::FinishLinkHere(const LinkGrant& grant) {
    // Whose device this is: the ID's public key. The secret one stays on the
    // main device - this device signs in, and seals, with its own.
    const bool here = HasIdentityHere();
    if (here && (!mainElsewhere_ || grant.userId != identity_.userId))
        return FailLink("That device has another ChatCube ID than the one on this device. Nothing was changed here - "
                        "remove this device again there, in Settings > Networks > Devices.");
    JSONValue linked = JSONValue::MakeObject();
    linked.Set("user", JSONValue(grant.userId));
    linked.Set("key", JSONValue(Base64(grant.idKey)));
    const std::string text = UltraCanvas::JSON::Serialize(linked);
    std::string kept;
    WithVault([&](UltraVault::DeviceKeyVault& v) { v.Store("linked", text); });
    WithVault([&](UltraVault::DeviceKeyVault& v) { v.Retrieve("linked", kept); });
    if (kept != text) return FailLink("The link could not be stored in the key vault");
    if (here) {
        // The ID's secret key was here as well, from before its devices had
        // keys of their own: a linked device has none. What it was signed in
        // to with that one - the local network - ends, too.
        std::string left;
        WithVault([&](UltraVault::DeviceKeyVault& v) { v.Remove("identity"); });
        WithVault([&](UltraVault::DeviceKeyVault& v) { v.Retrieve("identity", left); });
        if (!left.empty()) {
            UltraCrypt_SecureZero(left.data(), left.size());
            WithVault([&](UltraVault::DeviceKeyVault& v) { v.Remove("linked"); });
            return FailLink("The link could not be stored in the key vault");
        }
        SignOut();
        identity_.signSecret = UltraCryptSecureBuffer();
        identity_.exchangeSecret = UltraCryptSecureBuffer();
        mainElsewhere_ = false;     // it is on the list now
    }

    std::string name, linkId, token;
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        name = linking_.shown.deviceName;
        linkId = linking_.linkId;
        token = linking_.token;
    }
    // The relay as this device reached it; the name the owner has.
    start_.Set("relay_url", linkRelay_ ? linkRelay_->GetBaseUrl() : grant.relay);
    start_.Set("display_name", grant.displayName);
    start_.Set("device_name", name);
    start_.Set("device_name_sent", name);       // the main device named it at the relay
    SetOwnDisplayName(grant.displayName);
    if (!here) {        // (else what protects signing in here stays as it is)
        start_.Set("signin_code", "0");
        start_.Set("totp_last_step", "0");
        std::lock_guard<std::mutex> lock(accountMutex_);
        vaultPassword_.clear();
        codeAccepted_ = true;
    }
    {
        // The ID's list as the main device gave it, kept once the record is
        // open (AdoptRecoveredDevices).
        std::lock_guard<std::mutex> lock(devicesMutex_);
        mainToken_.clear();
        recoveredEntries_ = grant.entries;
    }
    UltraIMDeviceLink shown;
    {
        std::lock_guard<std::mutex> lock(linkMutex_);
        linking_.active = false;
        linking_.shown.step = UltraIMDeviceLinkStep::Done;
        linking_.shown.accountName = grant.displayName;
        shown = linking_.shown;
    }
    CloseLink(linkId, token);
    TellLink(shown);
}

} // namespace UltraIMDirect
