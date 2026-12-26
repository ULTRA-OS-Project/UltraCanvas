// Plugins/UltraIM/direct/DirectPeerDevices.cpp
// ChatCube Direct - the devices of the people this device writes to
//
// What is sealed is sealed for a device (DirectSessions.h), so before a copy
// leaves, the devices of its recipient have to be known: their list, as the
// relay hands it out and their ID's key signed it (DirectDevices.h). This
// device follows each list from its first entry, keeps where it stands in
// its record (the setting "devices:<user id>") and reads on when it hears of
// a change - the relay's push, the answer to a post, a message from a device
// it does not know. An entry the ID did not sign is not followed, and a list
// that does not continue the one held is refused: the list here stays as it
// was.
//
// Of someone who has not let the owner in, and of a ChatCube met on the local
// network with no relay in reach, one device is known by its certificate
// alone - the ID's signature over its key. That is enough to seal a few
// words for it; such a list has no entries (its number is 0) and is begun
// from the first entry once the whole of it can be read.
//
// Version: 0.2.1 - a device known by its certificate is no new one when the list is read; what waited for a device
//                  that is out goes to those that came (KeepDevices)
// Version: 0.2.0 - a line in the chat when a contact's devices change; a list that was rewritten is said
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectShared.h"

#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr int64_t kDevicesRetryMs = 10 * 1000;      // an answer that did not come, or said nothing new
constexpr int64_t kDevicesPatienceMs = 60 * 1000;   // one that never came

std::string SettingOf(const std::string& userId) {
    return "devices:" + userId;
}

} // namespace

DeviceListState DirectProvider::DevicesOf(const std::string& userId) {
    if (userId == identity_.userId) return GetOwnDevices();
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        const auto it = peerDevices_.find(userId);
        if (it != peerDevices_.end()) return it->second;
    }
    DeviceListState state;
    const std::string kept = store_.GetSetting(SettingOf(userId));
    if (!kept.empty()) {
        UltraCanvas::JSONParseResult parsed;
        const JSONValue json = UltraCanvas::JSON::Parse(kept, &parsed);
        if (parsed.success && json.IsObject()) state = DeviceListState::FromJson(json);
    }
    std::lock_guard<std::mutex> lock(devicesMutex_);
    return peerDevices_.emplace(userId, std::move(state)).first->second;
}

void DirectProvider::KeepDevices(const std::string& userId, const DeviceListState& read) {
    const DeviceListState before = DevicesOf(userId);
    DeviceListState state = read;
    if (before.seq == 0) {
        // Known by its certificate until now: it had its copy of what was
        // written by then, whatever entry of the list it is.
        for (ListedDevice& device : state.devices) {
            if (before.Has(device.id)) device.sinceSeq = 0;
        }
    }
    store_.SetSetting(SettingOf(userId), UltraCanvas::JSON::Serialize(state.ToJson()));
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        peerDevices_[userId] = state;
    }
    bool added = false, removed = false;
    for (const ListedDevice& device : state.devices) added = added || !before.Has(device.id);
    for (const ListedDevice& device : before.devices) {
        if (state.Has(device.id)) continue;
        removed = true;
        // Off their list: nothing is sealed for it any more, and no session
        // with it is kept - on the list's word, which their ID signed.
        PassOnOutbox(DeviceAddress(userId, device.id), state.seq);
        ForgetDevice(DeviceAddress(userId, device.id));
    }
    if (added) {
        // A device new to us: the relay is asked for its keys, whatever it
        // said of this person a moment ago.
        std::lock_guard<std::mutex> lock(mutex_);
        prekeyAsks_.erase(userId);
    }
    // One quiet line in their chat, so that a device nobody expected is
    // noticed - of a list that was followed before, not of one first read.
    if (before.seq == 0 || state.seq <= before.seq) return;
    UltraIMConversation chat;
    if (!IsAccepted(userId) || !store_.GetConversation(userId, chat)) return;
    std::vector<Notice> notices;
    const std::string id = "devices-" + std::to_string(state.seq);
    const bool mainChanged = !before.mainDevice.empty() && state.mainDevice != before.mainDevice;
    if (mainChanged) notices.push_back({UltraIMNotice::MainDeviceChanged, {userId}, id + "-main"});
    // (A main device that was replaced is out, and its successor new: that
    // is the one line above, not two more.)
    else if (added) notices.push_back({UltraIMNotice::DeviceLinked, {userId}, id + "-linked"});
    else if (removed) notices.push_back({UltraIMNotice::DeviceRemoved, {userId}, id + "-removed"});
    AddNotices(userId, notices);
}

std::vector<std::string> DirectProvider::AddressesOf(const std::string& userId) {
    std::vector<std::string> out;
    for (const ListedDevice& device : DevicesOf(userId).devices) {
        // Not for a device its owner had logged out (the relay says which):
        // it is let in no more, and reads nothing that is not sent.
        if (!IsSkipped(userId, device.id)) out.push_back(DeviceAddress(userId, device.id));
    }
    return out;
}

std::vector<uint8_t> DirectProvider::DeviceKeyOf(const std::string& address) {
    return DevicesOf(UserOfAddress(address)).KeyOf(DeviceOfAddress(address));
}

bool DirectProvider::LearnDevice(const std::string& userId, const std::vector<uint8_t>& deviceKey,
                                 const std::string& cert) {
    const std::vector<uint8_t> idKey = KeyOf(userId);
    if (idKey.empty() || !VerifyDeviceCert(idKey, userId, deviceKey, cert)) return false;
    DeviceListState list = DevicesOf(userId);
    const std::string device = DeviceIdFor(deviceKey);
    // A list that was followed says more than a certificate: a device it
    // took out stays out, whatever is shown of it.
    if (list.seq != 0) return list.Has(device);
    if (list.Has(device)) return true;
    list.devices = {{device, Base64(deviceKey)}};
    list.mainDevice.clear();
    KeepDevices(userId, list);
    return true;
}

std::string DirectProvider::OwnCert() {
    const std::string mine = GetDeviceId();
    std::lock_guard<std::mutex> lock(devicesMutex_);
    for (const DeviceEntry& entry : ownEntries_)
        if (entry.device == mine && !entry.cert.empty()) return entry.cert;
    return std::string();
}

void DirectProvider::RefreshDevices(const std::string& userId, std::function<void()> onDone, bool now) {
    const auto done = [onDone]() { if (onDone) onDone(); };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession() || userId == identity_.userId || KeyOf(userId).empty()) return done();
    // One question at a time: whoever asks while it is on its way is told
    // with its answer. (Nothing is called back under the lock.)
    bool ask = false, wait = false;
    {
        std::lock_guard<std::mutex> lock(devicesMutex_);
        DevicesAsk& a = devicesAsks_[userId];
        const int64_t nowMs = NowMs();
        if (a.askedMs != 0 && nowMs - a.askedMs < kDevicesPatienceMs) {
            wait = true;
            if (onDone) a.waiting.push_back(onDone);
        } else if (now || a.answeredMs == 0 || nowMs - a.answeredMs >= kDevicesRetryMs) {
            ask = true;
            a.askedMs = nowMs;
        }
    }
    if (wait) return;
    if (!ask) return done();
    const DeviceListState held = DevicesOf(userId);
    relay->Request("GET", "/v1/users/" + userId + "/devices?since=" + std::to_string(held.seq), nullptr,
                   [this, userId, done](const RelayResponse& r) {
        std::vector<std::function<void()>> waiting;
        {
            std::lock_guard<std::mutex> lock(devicesMutex_);
            DevicesAsk& a = devicesAsks_[userId];
            a.askedMs = 0;
            a.answeredMs = NowMs();
            waiting.swap(a.waiting);
        }
        if (r.Ok()) TakeDevices(userId, r.body);
        done();
        for (const auto& told : waiting) told();
        Wake();
    });
}

void DirectProvider::TakeDevices(const std::string& userId, const JSONValue& shown) {
    const std::vector<uint8_t> idKey = KeyOf(userId);
    if (idKey.empty() || shown["user_id"].GetString() != userId) return;
    NoteSkipped(userId, shown["skip"]);
    if (!shown["entries"].IsArray()) {
        // Not let in: the main device alone, by its certificate.
        const JSONValue& main = shown["main"];
        if (main.IsObject()) LearnDevice(userId, FromBase64(main["key"].GetString()), main["cert"].GetString());
        return;
    }
    std::vector<DeviceEntry> entries;
    for (const auto& entry : shown["entries"].GetElements()) entries.push_back(DeviceEntry::FromJson(entry));
    DeviceListState list = DevicesOf(userId);
    // Known by a certificate until now: the list itself begins at its first
    // entry, which the relay was not asked for - once more, from there.
    if (list.seq == 0) {
        if (!entries.empty() && entries.front().seq != 1) return;
        list = DeviceListState();
    }
    // As far as the ID signed it: an entry that does not hold ends the
    // reading, and what came before it - which does - is kept.
    const int64_t before = list.seq;
    std::string error;
    const DeviceListStep step = FollowDeviceList(userId, idKey, entries, list, error);
    if (list.seq > before) KeepDevices(userId, list);
    // Another list than the one followed so far: not taken, and said - only
    // somebody with their ID's key can have written it.
    UltraIMConversation chat;
    if (step == DeviceListStep::Forked && IsAccepted(userId) && store_.GetConversation(userId, chat))
        AddNotices(userId, {{UltraIMNotice::DeviceListConflict, {userId}, "devices-fork-" + std::to_string(before)}});
}

} // namespace UltraIMDirect
