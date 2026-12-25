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
// (GetOwnDevices: its id is not among the devices); becoming the main device
// there is a later step (the proposal's section 11.4).
//
// Version: 0.1.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectShared.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

// The setting the owner's list is kept in: {"entries": [...]}, each as it was signed.
constexpr const char* kOwnDevices = "own_devices";

} // namespace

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
    const std::string kept = store_.GetSetting(kOwnDevices);
    if (!kept.empty()) {
        UltraCanvas::JSONParseResult parsed;
        const JSONValue json = UltraCanvas::JSON::Parse(kept, &parsed);
        if (parsed.success && json.IsObject()) {
            // What was kept is followed again from its first entry: the
            // record is no more believed than a relay.
            for (const auto& entry : json["entries"].GetElements()) entries.push_back(DeviceEntry::FromJson(entry));
            std::string error;
            if (FollowDeviceList(identity_.userId, identity_.signPublic, entries, state, error) ==
                    DeviceListStep::Refused ||
                state.seq != static_cast<int64_t>(entries.size())) {
                state = DeviceListState();
                entries.clear();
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
    store_.SetSetting(kOwnDevices, UltraCanvas::JSON::Serialize(kept));
    std::lock_guard<std::mutex> lock(devicesMutex_);
    ownDevices_ = state;
    ownEntries_ = entries;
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
        if (!r.Ok()) {
            if (RelayLacksIt(r)) {
                relayKnowsDevices_ = false;
                BeginOwnDevices();
            }
            return;
        }
        std::vector<DeviceEntry> shown;
        for (const auto& entry : r.body["entries"].GetElements()) shown.push_back(DeviceEntry::FromJson(entry));
        if (shown.empty()) {
            // The relay has none: this device's, begun now if need be, goes there.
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
        } else if (mine.size() > shown.size()) {
            PostOwnEntries(theirs.seq, again);
        }
    });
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
