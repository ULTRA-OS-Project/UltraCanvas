// Plugins/UltraIM/direct/DirectOwnDevices.cpp
// ChatCube Direct - this device among the owner's: the ID's device list kept,
// begun and brought in step with the relay's copy
//
// Every ChatCube ID has a list of its devices, signed with the ID's key
// (DirectDevices.h). This device keeps the list - every entry as it was
// signed - in its own record (the setting "own_devices", written as one) and
// follows it from its first entry again at every start. At the first sign-in
// of an ID that has
// none it begins one, with itself - the installation that holds the ID's key
// - as the main device. With a relay (1.10 or later) the two copies are
// compared at every sign-in: what the relay has more of is checked and
// taken, what this device has more of is handed over. The relay's word alone
// adds nothing: an entry the ID's key did not sign is not followed.
//
// Two lists that begin differently - this device began one with no relay in
// reach, another installation began one at the relay - cannot both stand.
// The relay's does: it is the one the owner's other devices and contacts
// follow. This device is then not on the ID's list, which is said
// (GetDeviceSafety: isNotListedHere). Its owner then makes it the main device
// by a recovery (StartRecovery), or links it (StartDeviceLink) - with the ID
// and the chats it has.
//
// Version: 0.4.2 - a device off the list: what it was allowed of the earlier chats is forgotten
// Version: 0.4.1 - LoginToRelay: an ID that was deleted (OnIdDeleted); the terms the owner accepted (NoteTerms)
// Version: 0.4.0 - a device that holds the ID and is not on its list says so (mainElsewhere_), and only when the
//                  relay has another list; the ID's list taken in the place of one begun here is no news
// Version: 0.3.3 - what waited for a device that is out goes to those that came (KeepOwnDevices)
// Version: 0.3.2 - ReadOwnDevicesThen: the list read again for a device that is new here, and whoever waits told
// Version: 0.3.1 - a sign-in that is let in ends the device's being logged out
// Version: 0.3.0 - a linked device writes nothing into the list, and is told when it is no longer on it; a
//                  change to the list is told (NoteOwnDevicesChanged)
// Version: 0.2.0 - this device signs in with its own key (LoginToRelay); one the ID's list does not name is
//                  written there first where it may be (EnrollDevice): a list's first entry, or a new main
//                  device after a recovery (AdoptRecoveredDevices)
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectShared.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

// The setting the owner's list is kept in: {"entries": [...]}, each as it was signed.

constexpr const char* kElsewhere =
    "This ChatCube ID's main device is another computer. Use \"Recover my ChatCube ID\" here to make this "
    "computer its main device.";

// Whether a relay's version ("1.10.0") is before major.minor.
bool IsOlderThan(const std::string& version, int major, int minor) {
    const size_t dot = version.find('.');
    if (dot == std::string::npos || dot == 0) return false;
    const int theirMajor = std::atoi(version.substr(0, dot).c_str());
    const int theirMinor = std::atoi(version.c_str() + dot + 1);
    return theirMajor < major || (theirMajor == major && theirMinor < minor);
}

} // namespace

// ============================================================================
// SIGNING IN
// A device signs in, with its own key (relay 1.11) - not the ID with the ID's.
// The relay lets in a device the ID's list names. One it does not name is
// written there first, where that is this device's to do: an ID that has no
// list yet begins one with it, and an ID that came to this computer by a
// recovery its owner approved makes it the main device. Otherwise the ID's
// main device is another computer, and this one is told so.
// ============================================================================

void DirectProvider::LoginToRelay(RelayClient* relay, std::function<void(const UltraIMResult&)> finish,
                                  bool enrolled) {
    const auto fail = [this, finish](const RelayResponse& r, const std::string& why) {
        UltraIMResult result = RelayError(r, UltraIMResultCode::AuthFailed);
        if (!why.empty()) result.message = why;
        SetState(UltraIMConnectionState::Error, result.message);
        finish(result);
    };
    JSONValue challenge = JSONValue::MakeObject();
    challenge.Set("user_id", JSONValue(identity_.userId));
    relay->Request("POST", "/v1/login/challenge", &challenge,
                   [this, relay, finish, fail, enrolled](const RelayResponse& c) {
        if (c.status == 410) return OnIdDeleted(c, finish);
        if (!c.Ok()) return fail(c, std::string());
        const std::string nonce = c.body["nonce"].GetString();
        const std::string device = GetDeviceId();
        JSONValue login = JSONValue::MakeObject();
        login.Set("user_id", JSONValue(identity_.userId));
        login.Set("device", JSONValue(device));
        login.Set("nonce", JSONValue(nonce));
        login.Set("signature", JSONValue(Sign(device_, LoginMessage(nonce, device))));
        // Whoever adds this ID waits until its owner lets them in (relay 1.8).
        login.Set("requests", JSONValue(true));
        relay->Request("POST", "/v1/login", &login, [this, relay, finish, fail, enrolled](const RelayResponse& l) {
            const std::string refused = l.body["error"].GetString();
            if (l.status == 403 && refused == "unknown_device" && !enrolled) return EnrollDevice(relay, finish);
            if (l.status == 403 && refused == "device_removed") {
                // Off the ID's list (relay 1.13 says so, and shows the list):
                // believed as far as the ID's key signed it, and then the ID
                // is on this device no more (DirectDevicesOut.cpp).
                bool erase = false;
                std::string why;
                if (!WasTakenOut(l.body["devices"], erase, why)) return fail(l, why);
                ForgetIdentityHere(erase, true, why, [finish, why]() {
                    finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed, why));
                });
                return;
            }
            if (l.status == 403 && refused == "logged_out") {
                // Not let in, and nothing forgotten: it goes on asking
                // (TendSession), and is in again once it is let back in.
                loggedOutHere_ = true;
                return fail(l, IsLinkedDevice()
                                   ? "This device was logged out from another of your devices. Your main device lets "
                                     "it back in - Settings > Networks > Devices there."
                                   : "This device was logged out from another of your devices. To let it back in, "
                                     "ask in Settings > Networks > Devices here - you confirm it by a link that is "
                                     "e-mailed to you.");
            }
            if (l.status == 401) {
                // A relay from before devices takes the signature for the
                // ID's own, and refuses it: said as what it is.
                relay->Request("GET", "/healthz", nullptr, [fail, l](const RelayResponse& h) {
                    const bool older = h.Ok() && IsOlderThan(h.body["version"].GetString(), 1, 11);
                    fail(l, older ? "This relay is older than this ChatCube - it needs ChatCube relay 1.11.0 or later"
                                  : std::string());
                });
                return;
            }
            if (!l.Ok()) return fail(l, std::string());
            relay->SetToken(l.body["token"].GetString());
            loggedOutHere_ = false;         // let back in, when it was out
            mainElsewhere_ = false;
            // Where the relay settled: https:// for a bare host, the
            // target of a redirect - so the next start goes straight there.
            start_.Set("relay_url", relay->GetBaseUrl());
            NoteRelay(l.body, relay->GetBaseUrl());
            NoteTerms(l.body);
            SetState(UltraIMConnectionState::Connected);
            finish(UltraIMResult::Ok());
            AfterLogin();
        });
    });
}

void DirectProvider::EnrollDevice(RelayClient* relay, std::function<void(const UltraIMResult&)> finish) {
    const auto refuse = [this, finish](const std::string& why) {
        SetState(UltraIMConnectionState::Error, why);
        finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed, why));
    };
    // Said, and known (GetDeviceSafety): from here on the ID may be recovered
    // on this device, or the device linked, with the ID it holds.
    const auto elsewhere = [this, refuse]() {
        mainElsewhere_ = true;
        refuse(kElsewhere);
    };
    // A linked device writes nothing into the ID's list. That the relay does
    // not know it means it was taken off it.
    if (IsLinkedDevice())
        return refuse("This device is no longer one of this ChatCube ID's devices - it was removed on the main "
                      "device. To use it again, link it again from there.");
    DeviceListState list;
    std::vector<DeviceEntry> entries;
    std::string token;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        list = ownDevices_;
        entries = ownEntries_;
        token = mainToken_;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("user_id", JSONValue(identity_.userId));
    DeviceEntry entry;
    bool becomesMain = false;
    if (list.Has(GetDeviceId()) && !entries.empty()) {
        // Begun here, and the relay has none of it: its first entry needs
        // nobody signed in. What follows it goes once this device is
        // (TendOwnDevices).
        entry = entries.front();
    } else if (!token.empty() && MakeDeviceEntry(identity_, list, "main", device_.signPublic, NowMs(), entry)) {
        body.Set("main_token", JSONValue(token));
        becomesMain = true;
    } else {
        return elsewhere();
    }
    body.Set("entry", entry.ToJson());
    relay->Request("POST", "/v1/devices", &body,
                   [this, relay, finish, refuse, elsewhere, list, entries, entry, becomesMain](const RelayResponse& r) {
        // The relay has another list for this ID, on which this device is not
        // - when that is what it says: one that is out of reach, or has a
        // trouble of its own, says nothing about whose main device is where.
        if (r.status == 401 || r.status == 403 || r.status == 409) return elsewhere();
        if (!r.Ok()) return refuse(RelayError(r, UltraIMResultCode::NetworkError).message);
        if (becomesMain) {
            DeviceListState after = list;
            std::vector<DeviceEntry> all = entries;
            std::string error;
            if (ApplyDeviceEntry(identity_.userId, identity_.signPublic, entry, after, error)) {
                all.push_back(entry);
                KeepOwnDevices(after, all);
            }
            std::lock_guard<std::mutex> lock(devicesMutex_);
            mainToken_.clear();
        }
        LoginToRelay(relay, finish, true);
    });
}

void DirectProvider::AdoptRecoveredDevices() {
    std::vector<DeviceEntry> shown;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        shown.swap(recoveredEntries_);
    }
    if (shown.empty()) return;
    // What the relay showed of the ID's list, by the ID's key alone.
    DeviceListState theirs;
    std::string error;
    if (FollowDeviceList(identity_.userId, identity_.signPublic, shown, theirs, error) == DeviceListStep::Followed)
        KeepOwnDevices(theirs, shown);
}

std::string DirectProvider::GetDeviceId() const {
    return DeviceIdFor(device_.signPublic);
}

DeviceListState DirectProvider::GetOwnDevices() const {
    std::lock_guard<std::mutex> lock(devicesMutex_);
    return ownDevices_;
}

void DirectProvider::LoadOwnDevices() {
    DeviceListState state;
    std::vector<DeviceEntry> entries;
    const std::string kept = store_.GetSetting(kOwnDevicesSetting);
    if (!kept.empty()) {
        UltraCanvas::JSONParseResult parsed;
        const JSONValue json = UltraCanvas::JSON::Parse(kept, &parsed);
        if (parsed.success && json.IsObject()) {
            // What was kept is followed again from its first entry: the
            // record is no more believed than a relay. As far as the ID
            // signed it - an entry that does not hold, and what comes after
            // it, is not there.
            for (const auto& entry : json["entries"].GetElements()) entries.push_back(DeviceEntry::FromJson(entry));
            std::string error;
            FollowDeviceList(identity_.userId, identity_.signPublic, entries, state, error);
            const size_t held = entries.size();
            entries.resize(static_cast<size_t>(std::min<int64_t>(state.seq, static_cast<int64_t>(held))));
            if (entries.size() != held) {
                KeepOwnDevices(state, entries);     // and is no longer in the record
                return;
            }
        }
    }
    std::lock_guard<std::mutex> lock(devicesMutex_);
    ownDevices_ = std::move(state);
    ownEntries_ = std::move(entries);
}

void DirectProvider::KeepOwnDevices(const DeviceListState& state, const std::vector<DeviceEntry>& entries) {
    JSONValue list = JSONValue::MakeArray();
    for (const DeviceEntry& entry : entries) list.Append(entry.ToJson());
    JSONValue kept = JSONValue::MakeObject();
    kept.Set("entries", list);
    store_.SetSetting(kOwnDevicesSetting, UltraCanvas::JSON::Serialize(kept));
    DeviceListState before;
    bool another = false;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        // The ID's list in the place of one this device had begun on its own:
        // who is on it is no news to tell.
        another = !ownEntries_.empty() && !entries.empty() &&
                  ownEntries_.front().Hash(identity_.userId) != entries.front().Hash(identity_.userId);
        before = ownDevices_;
        ownDevices_ = state;
        ownEntries_ = entries;
    }
    NoteOwnDevicesChanged(another ? DeviceListState() : before, state);
    bool added = false;
    for (const ListedDevice& device : state.devices) added = added || !before.Has(device.id);
    for (const ListedDevice& device : before.devices) {
        if (state.Has(device.id)) continue;
        // Off the list: no session with it, nothing waiting for it - and it
        // keeps no spare key any more as far as this device is concerned.
        PassOnOutbox(DeviceAddress(identity_.userId, device.id), state.seq);
        ForgetDevice(DeviceAddress(identity_.userId, device.id));
        ForgetHistoryGrant(device.id);
        for (const char* mark : {"spare_device", "spare_pending"}) {
            if (start_.Get(mark) == device.id) start_.Set(mark, std::string());
        }
    }
    // This device itself, by the list: the relay says the rest (CheckSession).
    if (before.Has(GetDeviceId()) && !state.Has(GetDeviceId())) CheckSession();
    if (added) {
        // The relay is asked for a new device's keys, and for what waits
        // there from it (ProcessEnvelope).
        std::lock_guard<std::mutex> lock(mutex_);
        prekeyAsks_.erase(identity_.userId);
    }
    if (queueAfterDevices_.exchange(false)) FetchQueue();
}

void DirectProvider::BeginOwnDevices() {
    if (!identity_.IsValid() || !device_.IsValid()) return;
    DeviceListState state = GetOwnDevices();
    if (state.seq != 0) return;
    DeviceEntry first;
    std::string error;
    if (!MakeDeviceEntry(identity_, state, "main", device_.signPublic, NowMs(), first) ||
        !ApplyDeviceEntry(identity_.userId, identity_.signPublic, first, state, error))
        return;
    KeepOwnDevices(state, {first});
}

void DirectProvider::TendOwnDevices(bool again) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !relayKnowsDevices_) {
        // A relay from before device lists: this device's own, as with none.
        BeginOwnDevices();
        return;
    }
    relay->Request("GET", "/v1/devices?since=0", nullptr, [this, again](const RelayResponse& r) {
        // (Whoever waits for this read is told when it is done, whatever came of it.)
        struct Told {
            DirectProvider* provider;
            ~Told() { provider->ToldOwnDevices(); }
        } told{this};
        if (!r.Ok()) {
            if (RelayLacksIt(r)) {
                relayKnowsDevices_ = false;
                BeginOwnDevices();
            }
            return;
        }
        NoteSkipped(identity_.userId, r.body["skip"]);
        NoteLogoutOffer(r.body);
        std::vector<DeviceEntry> shown;
        for (const auto& entry : r.body["entries"].GetElements()) shown.push_back(DeviceEntry::FromJson(entry));
        if (shown.empty()) {
            // The relay has none: this device's, begun now if need be, goes
            // there. (From the device that holds the ID's key: it signs them.)
            if (IsLinkedDevice()) return;
            BeginOwnDevices();
            PostOwnEntries(0, again);
            return;
        }
        // The relay's list from its first entry: only what the ID's key signed,
        // and all of it - a list with one entry that does not hold is not taken.
        DeviceListState theirs;
        std::string error;
        if (FollowDeviceList(identity_.userId, identity_.signPublic, shown, theirs, error) !=
            DeviceListStep::Followed)
            return;

        std::vector<DeviceEntry> mine;
        {
            std::lock_guard<std::mutex> lock(devicesMutex_);
            mine = ownEntries_;
        }
        const size_t both = std::min(mine.size(), shown.size());
        bool same = true;
        for (size_t i = 0; i < both && same; ++i)
            same = mine[i].seq == shown[i].seq && mine[i].Hash(identity_.userId) == shown[i].Hash(identity_.userId);
        if (!same || shown.size() > mine.size()) {
            // More than this device has - or another beginning than its own,
            // and then the relay's list stands.
            KeepOwnDevices(theirs, shown);
        } else if (mine.size() > shown.size() && !IsLinkedDevice()) {
            PostOwnEntries(theirs.seq, again);
        }
    });
}

namespace {
// The own list is not read again for a device that is on none sooner than this.
constexpr int64_t kOwnDevicesPatienceMs = 5000;
} // namespace

void DirectProvider::ReadOwnDevicesThen(std::function<void()> then) {
    bool read = false, wait = false;
    if (Relay() && relayKnowsDevices_ && HasRelaySession()) {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        const int64_t nowMs = NowMs();
        wait = !ownDevicesWaiters_.empty();                 // one is on its way: told with its answer
        read = !wait && nowMs - ownDevicesReadMs_ >= kOwnDevicesPatienceMs;
        if (read) ownDevicesReadMs_ = nowMs;
        if (read || wait) ownDevicesWaiters_.push_back(then);
    }
    if (read) TendOwnDevices();
    else if (!wait && then) then();     // no relay to ask, or asked a moment ago: with the list as it is
}

void DirectProvider::ToldOwnDevices() {
    std::vector<std::function<void()>> waiters;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        waiters.swap(ownDevicesWaiters_);
    }
    for (const auto& waiter : waiters) {
        if (waiter) waiter();
    }
}

bool DirectProvider::ForgetNewestOwnDevice() {
    std::lock_guard<std::mutex> lock(devicesMutex_);
    if (ownEntries_.size() < 2) return false;
    std::vector<DeviceEntry> entries(ownEntries_.begin(), ownEntries_.end() - 1);
    DeviceListState state;
    std::string error;
    if (FollowDeviceList(identity_.userId, identity_.signPublic, entries, state, error) != DeviceListStep::Followed)
        return false;
    ownDevices_ = state;
    ownEntries_ = entries;
    ownDevicesReadMs_ = 0;
    return true;
}

void DirectProvider::PostOwnEntries(int64_t afterSeq, bool again) {
    std::shared_ptr<RelayClient> relay = Relay();
    DeviceEntry next;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        const auto it = std::find_if(ownEntries_.begin(), ownEntries_.end(),
                                     [afterSeq](const DeviceEntry& e) { return e.seq == afterSeq + 1; });
        if (it == ownEntries_.end()) return;
        next = *it;
    }
    if (!relay) return;
    JSONValue body = JSONValue::MakeObject();
    body.Set("entry", next.ToJson());
    relay->Request("POST", "/v1/devices", &body, [this, afterSeq, again](const RelayResponse& r) {
        if (r.Ok()) {
            PostOwnEntries(afterSeq + 1, again);
        } else if (r.status == 409 && !again) {
            // The relay's list moved meanwhile - another device of the owner
            // wrote to it: read it, once more.
            TendOwnDevices(true);
        }
    });
}

} // namespace UltraIMDirect
