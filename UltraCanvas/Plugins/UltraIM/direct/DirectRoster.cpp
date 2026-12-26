// Plugins/UltraIM/direct/DirectRoster.cpp
// ChatCube Direct - a group's signed member list (see DirectRoster.h)
// Version: 0.2.0 - an entry signed by a device of its actor (see DirectRoster.h)
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DirectRoster.h"

#include "DirectDevices.h"

#include <algorithm>

namespace UltraIMDirect {

namespace {

constexpr size_t kMaxMembers = 5000;

bool IsHex(const std::string& text, size_t length) {
    return text.size() == length && std::all_of(text.begin(), text.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    });
}

bool IsUserId(const std::string& text) {
    return IsHex(text, 32);
}

std::string Sha256Hex(const std::string& text) {
    std::vector<uint8_t> digest;
    if (!UltraCrypt_Hash(UltraCryptHashAlgorithm::SHA256, text.data(), text.size(), digest)) return std::string();
    return UltraCrypt_ToHex(digest);
}

} // namespace

std::string RosterEntry::Statement(const std::string& groupId) const {
    // What a device signs says so, and names the device.
    const std::string said = groupId + "\n" + std::to_string(seq) + "\n" + prev + "\n" + action + "\n" + actor + "\n" +
                             subject + "\n" + std::to_string(atMs) + "\n" + note;
    return device.empty() ? "chatcube-group-v1\n" + said : "chatcube-group-v2\n" + said + "\n" + device;
}

std::string RosterEntry::Hash(const std::string& groupId) const {
    // The signature's bytes written one way, however they came.
    return Sha256Hex(Statement(groupId) + "\n" + Base64(FromBase64(signature)));
}

std::vector<std::string> RosterEntry::Subjects() const {
    std::vector<std::string> out;
    size_t at = 0;
    while (at <= subject.size()) {
        const size_t comma = std::min(subject.find(',', at), subject.size());
        out.push_back(subject.substr(at, comma - at));
        at = comma + 1;
    }
    return out;
}

UltraCanvas::JSONValue RosterEntry::ToJson() const {
    using UltraCanvas::JSONValue;
    JSONValue o = JSONValue::MakeObject();
    o.Set("seq", JSONValue(static_cast<int64_t>(seq)));
    o.Set("prev", JSONValue(prev));
    o.Set("action", JSONValue(action));
    o.Set("actor", JSONValue(actor));
    o.Set("subject", JSONValue(subject));
    o.Set("at", JSONValue(static_cast<int64_t>(atMs)));
    o.Set("note", JSONValue(note));
    o.Set("key", JSONValue(key));
    o.Set("sig", JSONValue(signature));
    if (!device.empty()) {
        o.Set("device", JSONValue(device));
        o.Set("dkey", JSONValue(deviceKey));
        o.Set("cert", JSONValue(cert));
    }
    return o;
}

RosterEntry RosterEntry::FromJson(const UltraCanvas::JSONValue& json) {
    RosterEntry e;
    e.seq = json["seq"].GetInteger(0);
    e.prev = json["prev"].GetString();
    e.action = json["action"].GetString();
    e.actor = json["actor"].GetString();
    e.subject = json["subject"].GetString();
    e.atMs = json["at"].GetInteger(0);
    e.note = json["note"].GetString();
    e.key = json["key"].GetString();
    e.signature = json["sig"].GetString();
    e.device = json["device"].GetString();
    e.deviceKey = json["dkey"].GetString();
    e.cert = json["cert"].GetString();
    return e;
}

bool RosterState::Has(const std::string& userId) const {
    return std::find(members.begin(), members.end(), userId) != members.end();
}

std::string SignedGroupId(const std::string& owner, const std::string& nonce) {
    return "s" + Sha256Hex("chatcube-group-id-v1\n" + owner + "\n" + nonce).substr(0, 39);
}

bool IsSignedGroupId(const std::string& groupId) {
    return groupId.size() == 40 && groupId[0] == 's' && IsHex(groupId.substr(1), 39);
}

std::string NewRosterNonce() {
    std::vector<uint8_t> bytes;
    if (!UltraCrypt_RandomBytes(bytes, 16)) return std::string();
    return UltraCrypt_ToHex(bytes);
}

bool MakeRosterEntry(const Identity& me, const std::string& groupId, const RosterState& state,
                     const std::string& action, const std::string& subject, const std::string& note, int64_t nowMs,
                     RosterEntry& out) {
    if (!me.IsValid()) return false;
    RosterEntry e;
    e.seq = state.seq + 1;
    e.prev = state.head;
    e.action = action;
    e.actor = me.userId;
    e.subject = subject;
    e.atMs = nowMs;
    e.note = note;
    e.key = Base64(me.signPublic);
    e.signature = Sign(me, e.Statement(groupId));
    if (e.signature.empty()) return false;
    out = std::move(e);
    return true;
}

bool MakeRosterEntry(const std::string& userId, const std::vector<uint8_t>& idKey, const Identity& device,
                     const std::string& cert, const std::string& groupId, const RosterState& state,
                     const std::string& action, const std::string& subject, const std::string& note, int64_t nowMs,
                     RosterEntry& out) {
    if (!device.IsValid() || cert.empty() || UserIdFor(idKey) != userId) return false;
    RosterEntry e;
    e.seq = state.seq + 1;
    e.prev = state.head;
    e.action = action;
    e.actor = userId;
    e.subject = subject;
    e.atMs = nowMs;
    e.note = note;
    e.key = Base64(idKey);
    e.device = DeviceIdFor(device.signPublic);
    e.deviceKey = Base64(device.signPublic);
    e.cert = cert;
    e.signature = Sign(device, e.Statement(groupId));
    if (e.signature.empty()) return false;
    out = std::move(e);
    return true;
}

bool ApplyRosterEntry(const std::string& groupId, const RosterEntry& entry, RosterState& state, std::string& error) {
    const auto refuse = [&error](const char* why) {
        error = why;
        return false;
    };
    if (entry.seq != state.seq + 1 || entry.prev != state.head) return refuse("the entry does not follow the last one");
    if (!IsUserId(entry.actor)) return refuse("the entry names nobody");
    const std::vector<std::string> subjects = entry.Subjects();
    if (subjects.empty() || subjects.size() > kMaxMembers) return refuse("the entry has no usable member list");
    for (const std::string& id : subjects)
        if (!IsUserId(id)) return refuse("the entry names someone who is none");
    const std::vector<uint8_t> key = FromBase64(entry.key);
    if (UserIdFor(key) != entry.actor) return refuse("the key is not its actor's");
    // Signed by a device: its key is the one named, and the actor's own key
    // says that it is the actor's device.
    std::vector<uint8_t> signer = key;
    if (!entry.device.empty()) {
        signer = FromBase64(entry.deviceKey);
        if (signer.size() != 32 || DeviceIdFor(signer) != entry.device ||
            !VerifyDeviceCert(key, entry.actor, signer, entry.cert))
            return refuse("the device is not its actor's");
    }

    RosterState next = state;
    const std::string& who = subjects.front();
    const bool one = subjects.size() == 1;
    if (entry.action == "create" || entry.action == "adopt") {
        if (entry.seq != 1) return refuse("the group has a list already");
        const bool create = entry.action == "create";
        for (const std::string& id : subjects)
            if (!next.Has(id)) next.members.push_back(id);
        if (next.members.size() != subjects.size()) return refuse("someone is named twice");
        if (create) {
            if (!IsHex(entry.note, 32) || SignedGroupId(entry.actor, entry.note) != groupId)
                return refuse("the group is not its actor's");
            if (who != entry.actor) return refuse("the owner comes first");
            next.owner = entry.actor;
            next.isPublic = false;
        } else {
            // A group whose id says who made it has its own first entry.
            if (IsSignedGroupId(groupId)) return refuse("the group cannot be adopted");
            if (!next.Has(entry.actor)) return refuse("only a member writes the list down");
            const size_t colon = entry.note.find(':');
            const std::string owner = entry.note.substr(0, colon);
            const std::string open = colon == std::string::npos ? std::string() : entry.note.substr(colon + 1);
            if (!IsUserId(owner) || (open != "public" && open != "private")) return refuse("the note is not complete");
            next.owner = owner;
            next.isPublic = open == "public";
        }
    } else {
        if (entry.seq == 1) return refuse("the list has no beginning");
        if (!one || !entry.note.empty()) return refuse("the entry is about one person");
        const bool member = state.Has(entry.actor);
        const bool owns = member && entry.actor == state.owner;
        if (entry.action == "add") {
            if (!member) return refuse("only a member adds someone");
            if (!next.Has(who)) next.members.push_back(who);
        } else if (entry.action == "join") {
            if (who != entry.actor || !state.isPublic) return refuse("the group is not open to join");
            if (!next.Has(who)) next.members.push_back(who);
        } else if (entry.action == "remove" || entry.action == "leave") {
            if (entry.action == "leave" ? (who != entry.actor || !member) : (!owns || who == entry.actor))
                return refuse("only the owner takes someone out");
            next.members.erase(std::remove(next.members.begin(), next.members.end(), who), next.members.end());
        } else if (entry.action == "public" || entry.action == "private") {
            if (!owns || who != entry.actor) return refuse("only the owner opens or closes the group");
            next.isPublic = entry.action == "public";
        } else {
            return refuse("the entry says nothing known");
        }
        if (next.members.size() > kMaxMembers) return refuse("the group is full");
    }
    if (!Verify(signer, entry.Statement(groupId), entry.signature)) return refuse("the signature does not hold");
    next.seq = entry.seq;
    next.head = entry.Hash(groupId);
    if (next.head.empty()) return refuse("the entry could not be hashed");
    state = std::move(next);
    return true;
}

} // namespace UltraIMDirect
