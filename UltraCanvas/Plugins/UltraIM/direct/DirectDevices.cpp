// Plugins/UltraIM/direct/DirectDevices.cpp
// ChatCube Direct - the devices of a ChatCube ID, in a list the ID signs (see DirectDevices.h)
// Version: 0.2.1 - ListedDevice::sinceSeq
// Version: 0.2.0 - a device's address
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DirectDevices.h"

#include <algorithm>

namespace UltraIMDirect {

namespace {

bool IsHex(const std::string& text, size_t length) {
    return text.size() == length && std::all_of(text.begin(), text.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    });
}

std::string Sha256Hex(const std::string& text) {
    std::vector<uint8_t> digest;
    if (!UltraCrypt_Hash(UltraCryptHashAlgorithm::SHA256, text.data(), text.size(), digest)) return std::string();
    return UltraCrypt_ToHex(digest);
}

// An entry after `state`, all but its signature.
DeviceEntry Following(const DeviceListState& state, const std::string& action, const std::string& device,
                      int64_t nowMs) {
    DeviceEntry e;
    e.seq = state.seq + 1;
    e.prev = state.head;
    e.action = action;
    e.device = device;
    e.atMs = nowMs;
    return e;
}

} // namespace

std::string DeviceIdFor(const std::vector<uint8_t>& signPublic) {
    if (signPublic.size() != 32) return std::string();
    return UserIdFor(signPublic).substr(0, 16);
}

std::string DeviceAddress(const std::string& userId, const std::string& deviceId) {
    return deviceId.empty() ? userId : userId + "/" + deviceId;
}

std::string UserOfAddress(const std::string& address) {
    return address.substr(0, address.find('/'));
}

std::string DeviceOfAddress(const std::string& address) {
    const size_t slash = address.find('/');
    return slash == std::string::npos ? std::string() : address.substr(slash + 1);
}

std::string DeviceCertMessage(const std::string& userId, const std::string& keyBase64) {
    return "chatcube-device-cert-v1\n" + userId + "\n" + keyBase64;
}

std::string MakeDeviceCert(const Identity& id, const std::vector<uint8_t>& deviceSignPublic) {
    if (!id.IsValid() || deviceSignPublic.size() != 32) return std::string();
    return Sign(id, DeviceCertMessage(id.userId, Base64(deviceSignPublic)));
}

bool VerifyDeviceCert(const std::vector<uint8_t>& idSignPublic, const std::string& userId,
                      const std::vector<uint8_t>& deviceSignPublic, const std::string& certBase64) {
    if (deviceSignPublic.size() != 32 || certBase64.empty() || UserIdFor(idSignPublic) != userId) return false;
    return Verify(idSignPublic, DeviceCertMessage(userId, Base64(deviceSignPublic)), certBase64);
}

std::string DeviceEntry::Statement(const std::string& userId) const {
    return "chatcube-device-v1\n" + userId + "\n" + std::to_string(seq) + "\n" + prev + "\n" + action + "\n" +
           device + "\n" + key + "\n" + std::to_string(atMs) + "\n" + note;
}

std::string DeviceEntry::Hash(const std::string& userId) const {
    // The signature's bytes written one way, however they came.
    return Sha256Hex(Statement(userId) + "\n" + Base64(FromBase64(signature)));
}

UltraCanvas::JSONValue DeviceEntry::ToJson() const {
    using UltraCanvas::JSONValue;
    JSONValue o = JSONValue::MakeObject();
    o.Set("seq", JSONValue(static_cast<int64_t>(seq)));
    o.Set("prev", JSONValue(prev));
    o.Set("action", JSONValue(action));
    o.Set("device", JSONValue(device));
    o.Set("key", JSONValue(key));
    o.Set("at", JSONValue(static_cast<int64_t>(atMs)));
    o.Set("note", JSONValue(note));
    o.Set("cert", JSONValue(cert));
    o.Set("sig", JSONValue(signature));
    return o;
}

DeviceEntry DeviceEntry::FromJson(const UltraCanvas::JSONValue& json) {
    DeviceEntry e;
    e.seq = json["seq"].GetInteger(0);
    e.prev = json["prev"].GetString();
    e.action = json["action"].GetString();
    e.device = json["device"].GetString();
    e.key = json["key"].GetString();
    e.atMs = json["at"].GetInteger(0);
    e.note = json["note"].GetString();
    e.cert = json["cert"].GetString();
    e.signature = json["sig"].GetString();
    return e;
}

bool DeviceListState::Has(const std::string& deviceId) const {
    return std::any_of(devices.begin(), devices.end(), [&](const ListedDevice& d) { return d.id == deviceId; });
}

bool DeviceListState::WasRemoved(const std::string& deviceId) const {
    return std::find(removed.begin(), removed.end(), deviceId) != removed.end();
}

std::vector<uint8_t> DeviceListState::KeyOf(const std::string& deviceId) const {
    for (const ListedDevice& d : devices)
        if (d.id == deviceId) return FromBase64(d.key);
    return {};
}

std::vector<std::string> DeviceListState::Linked() const {
    std::vector<std::string> out;
    for (const ListedDevice& d : devices)
        if (d.id != mainDevice) out.push_back(d.id);
    return out;
}

UltraCanvas::JSONValue DeviceListState::ToJson() const {
    using UltraCanvas::JSONValue;
    JSONValue o = JSONValue::MakeObject();
    o.Set("seq", JSONValue(static_cast<int64_t>(seq)));
    o.Set("head", JSONValue(head));
    o.Set("main", JSONValue(mainDevice));
    JSONValue listed = JSONValue::MakeArray();
    for (const ListedDevice& d : devices) {
        JSONValue one = JSONValue::MakeObject();
        one.Set("device", JSONValue(d.id));
        one.Set("key", JSONValue(d.key));
        if (d.sinceSeq != 0) one.Set("since", JSONValue(static_cast<int64_t>(d.sinceSeq)));
        listed.Append(one);
    }
    o.Set("devices", listed);
    JSONValue gone = JSONValue::MakeArray();
    for (const std::string& id : removed) gone.Append(JSONValue(id));
    o.Set("removed", gone);
    return o;
}

DeviceListState DeviceListState::FromJson(const UltraCanvas::JSONValue& json) {
    DeviceListState s;
    s.seq = json["seq"].GetInteger(0);
    s.head = json["head"].GetString();
    s.mainDevice = json["main"].GetString();
    for (const auto& one : json["devices"].GetElements())
        s.devices.push_back({one["device"].GetString(), one["key"].GetString(), one["since"].GetInteger(0)});
    for (const auto& id : json["removed"].GetElements()) s.removed.push_back(id.GetString());
    return s;
}

bool MakeDeviceEntry(const Identity& id, const DeviceListState& state, const std::string& action,
                     const std::vector<uint8_t>& deviceSignPublic, int64_t nowMs, DeviceEntry& out) {
    if (!id.IsValid() || deviceSignPublic.size() != 32 || (action != "main" && action != "add")) return false;
    DeviceEntry e = Following(state, action, DeviceIdFor(deviceSignPublic), nowMs);
    e.key = Base64(deviceSignPublic);
    e.cert = MakeDeviceCert(id, deviceSignPublic);
    e.signature = Sign(id, e.Statement(id.userId));
    if (e.cert.empty() || e.signature.empty()) return false;
    out = std::move(e);
    return true;
}

bool MakeDeviceRemoval(const Identity& id, const DeviceListState& state, const std::string& deviceId, bool erase,
                       int64_t nowMs, DeviceEntry& out) {
    if (!id.IsValid()) return false;
    DeviceEntry e = Following(state, "remove", deviceId, nowMs);
    e.note = erase ? "erase" : "";
    e.signature = Sign(id, e.Statement(id.userId));
    if (e.signature.empty()) return false;
    out = std::move(e);
    return true;
}

bool MakeDeviceLeave(const Identity& device, const std::string& userId, const DeviceListState& state, int64_t nowMs,
                     DeviceEntry& out) {
    if (!device.IsValid()) return false;
    DeviceEntry e = Following(state, "leave", DeviceIdFor(device.signPublic), nowMs);
    e.signature = Sign(device, e.Statement(userId));
    if (e.signature.empty()) return false;
    out = std::move(e);
    return true;
}

bool ApplyDeviceEntry(const std::string& userId, const std::vector<uint8_t>& idSignPublic, const DeviceEntry& entry,
                      DeviceListState& state, std::string& error) {
    const auto refuse = [&error](const char* why) {
        error = why;
        return false;
    };
    // Whose list it is: nobody's key but the ID's own signs for it.
    if (UserIdFor(idSignPublic) != userId) return refuse("the key is not the ID's");
    if (entry.seq != state.seq + 1 || entry.prev != state.head) return refuse("the entry does not follow the last one");
    if (!IsHex(entry.device, 16)) return refuse("the entry names no device");

    DeviceListState next = state;
    std::vector<uint8_t> signer = idSignPublic;
    const auto take = [&next](const std::string& id) {
        next.devices.erase(std::remove_if(next.devices.begin(), next.devices.end(),
                                          [&](const ListedDevice& d) { return d.id == id; }),
                           next.devices.end());
        next.removed.push_back(id);
    };
    if (entry.action == "main" || entry.action == "add") {
        const std::vector<uint8_t> key = FromBase64(entry.key);
        // One spelling of a key, so that everyone hashes the same statement.
        if (key.size() != 32 || Base64(key) != entry.key) return refuse("the entry has no usable key");
        if (DeviceIdFor(key) != entry.device) return refuse("the key is not the device's");
        if (!entry.note.empty()) return refuse("the entry says more than it may");
        if (state.WasRemoved(entry.device)) return refuse("a device that was taken out stays out");
        if (!VerifyDeviceCert(idSignPublic, userId, key, entry.cert)) return refuse("the certificate does not hold");
        if (entry.action == "main") {
            if (entry.device == state.mainDevice) return refuse("that is the main device already");
            // Replaced: the device that was main is out.
            if (!state.mainDevice.empty()) take(state.mainDevice);
            if (!next.Has(entry.device)) next.devices.push_back({entry.device, entry.key, entry.seq});
            next.mainDevice = entry.device;
        } else {
            if (entry.seq == 1) return refuse("the list has no beginning");
            if (state.Has(entry.device)) return refuse("the device is on the list already");
            next.devices.push_back({entry.device, entry.key, entry.seq});
            if (next.devices.size() > kMaxListedDevices) return refuse("the list is full");
        }
    } else if (entry.action == "remove" || entry.action == "leave") {
        if (entry.seq == 1) return refuse("the list has no beginning");
        const bool leave = entry.action == "leave";
        if (!entry.key.empty() || !entry.cert.empty() ||
            !(entry.note.empty() || (!leave && entry.note == "erase")))
            return refuse("the entry says more than it may");
        if (!state.Has(entry.device)) return refuse("the device is not on the list");
        if (entry.device == state.mainDevice) return refuse("the main device is replaced, not taken out");
        if (leave) signer = state.KeyOf(entry.device);
        take(entry.device);
    } else {
        return refuse("the entry says nothing known");
    }
    if (signer.size() != 32 || !Verify(signer, entry.Statement(userId), entry.signature))
        return refuse("the signature does not hold");
    next.seq = entry.seq;
    next.head = entry.Hash(userId);
    if (next.head.empty()) return refuse("the entry could not be hashed");
    state = std::move(next);
    return true;
}

DeviceListStep FollowDeviceList(const std::string& userId, const std::vector<uint8_t>& idSignPublic,
                                const std::vector<DeviceEntry>& entries, DeviceListState& state,
                                std::string& error) {
    DeviceListStep step = DeviceListStep::Same;
    for (const DeviceEntry& entry : entries) {
        if (entry.seq <= state.seq) continue;           // had already
        if (entry.seq == state.seq + 1 && entry.prev != state.head) {
            error = "the list shown does not continue the one held";
            return DeviceListStep::Forked;
        }
        if (!ApplyDeviceEntry(userId, idSignPublic, entry, state, error)) return DeviceListStep::Refused;
        step = DeviceListStep::Followed;
    }
    return step;
}

} // namespace UltraIMDirect
