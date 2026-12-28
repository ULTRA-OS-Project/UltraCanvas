// Plugins/UltraIM/direct/DirectKeys.cpp
// ChatCube Direct - the provider's side of the sessions with forward secrecy:
// the owner's prekeys published, the others' asked for, which key a copy is
// sealed with, and what could not be read asked for again
// Version: 0.2.4 - a device the relay has no keys of may be off its ID's list: the list is read again
// Version: 0.2.3 - prekeys nearby go to a device, by its address
// Version: 0.2.2 - what the owner did on one device ("state") is kept for their others until they confirm it
// Version: 0.2.1 - a copy for the owner's own device is kept until that device confirms it; a device whose
//                  keys are not there yet is asked about again soon
// Version: 0.2.0 - prekeys and sessions are a device's: published with this device's key, asked for by person
//                  and taken by device; a copy is sealed for the device it is addressed to, never under the
//                  two IDs' one key; what could not be read is asked of the device it came from
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectShared.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraIM/UltraIMCore.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr int64_t kPrekeysFreshMs = 10 * 60 * 1000;     // an answer of the relay's is good for this long
constexpr int64_t kPrekeysRetryMs = 10 * 1000;
constexpr int64_t kPrekeysMissingMs = 15 * 1000;        // while a device's keys are not there at all
constexpr int64_t kPrekeysPatienceMs = 60 * 1000;       // an answer that never came
constexpr size_t  kMostAsked = 100;                     // people, in one request
constexpr int64_t kTendMs = 3600 * 1000;
constexpr int64_t kTendUnpublishedMs = 60 * 1000;
constexpr int64_t kGatherMs = 700;                      // unreadable messages come in bursts
constexpr size_t  kMostIds = 200;                       // in one "resend"
constexpr int     kMostPartsAgain = 3;

std::string TypeOf(const std::string& body) {
    UltraCanvas::JSONParseResult parsed;
    return UltraCanvas::JSON::Parse(body, &parsed)["type"].GetString();
}

} // namespace

// ============================================================================
// PREKEYS
// ============================================================================

void DirectProvider::PublishPrekeys() {
    PrekeyBundle bundle;
    std::string error;
    // This device's own, signed with its key: a session is with a device.
    if (!device_.IsValid() || !sessions_.OwnPrekeys(device_, NowMs(), bundle, error)) return;
    const JSONValue json = bundle.ToJson();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ownPrekeys_ = json;
        if (publishedPrekeys_ == bundle.id) return;
    }
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !HasRelaySession() || !relayKnowsPrekeys_) return;
    JSONValue body = JSONValue::MakeObject();
    body.Set("prekeys", json);
    relay->Request("PUT", "/v1/prekeys", &body, [this, id = bundle.id](const RelayResponse& r) {
        if (RelayLacksIt(r)) relayKnowsPrekeys_ = false;
        if (!r.Ok()) return;
        std::lock_guard<std::mutex> lock(mutex_);
        publishedPrekeys_ = id;
    });
}

// Once an hour (and at the start): new prekeys when it is time, and what no
// message can need any more goes.
void DirectProvider::TendSessions(int64_t nowMs) {
    bool publish = false, purge = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const int64_t gap = publishedPrekeys_.empty() ? kTendUnpublishedMs : kTendMs;
        publish = nowMs < tendedMs_ || nowMs - tendedMs_ >= gap;
        purge = nowMs < purgedMs_ || nowMs - purgedMs_ >= kTendMs;
        if (publish) tendedMs_ = nowMs;
        if (purge) purgedMs_ = nowMs;
    }
    if (publish) PublishPrekeys();
    if (purge) sessions_.Purge(nowMs);
}

// To a device on the local network, once it has proved itself: no relay
// needed. With them goes this device's key and its certificate - the ID's
// word that the device is one of its own.
void DirectProvider::SendPrekeysNearby(const std::string& peerId) {
    std::string cert = OwnCert();
    if (cert.empty() && identity_.IsValid()) cert = MakeDeviceCert(identity_, device_.signPublic);
    if (cert.empty()) return;
    JSONValue frame = JSONValue::MakeObject();
    frame.Set("t", JSONValue("prekeys"));
    frame.Set("dk", JSONValue(Base64(device_.signPublic)));
    frame.Set("cert", JSONValue(cert));
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!ownPrekeys_.IsObject()) return;
        frame.Set("b", ownPrekeys_);
    }
    lan_.Send(peerId, frame);
}

void DirectProvider::AskForPrekeys(const std::set<std::string>& people) {
    std::shared_ptr<RelayClient> relay = Relay();
    std::vector<std::string> ids(people.begin(), people.end());
    for (size_t at = 0; relay && at < ids.size(); at += kMostAsked) {
        const std::vector<std::string> some(ids.begin() + static_cast<std::ptrdiff_t>(at),
                                            ids.begin() + static_cast<std::ptrdiff_t>(std::min(ids.size(), at + kMostAsked)));
        JSONValue list = JSONValue::MakeArray();
        for (const auto& id : some) list.Append(JSONValue(id));
        JSONValue body = JSONValue::MakeObject();
        body.Set("ids", list);
        relay->Request("POST", "/v1/prekeys/query", &body, [this, some](const RelayResponse& r) {
            const bool lacks = RelayLacksIt(r);
            if (lacks) relayKnowsPrekeys_ = false;
            if (r.Ok()) {
                // Each device's own, signed with that device's key - which
                // their list of devices names.
                for (const auto& id : some) {
                    bool lacking = false;
                    for (const std::string& address : AddressesOf(id)) {
                        const JSONValue& keys = r.body["prekeys"][id][DeviceOfAddress(address)];
                        if (!keys.IsObject()) lacking = true;
                        else sessions_.TakePrekeys(address, DeviceKeyOf(address), keys);
                    }
                    // A device with no keys there was linked a moment ago -
                    // or is on their list no more, and what waits for its
                    // keys would wait for ever: the list says which.
                    if (lacking) RefreshDevices(id, nullptr, true);
                }
            }
            {
                std::lock_guard<std::mutex> lock(mutex_);
                for (const auto& id : some) {
                    PrekeyAsk& ask = prekeyAsks_[id];
                    ask.askedMs = 0;
                    if (r.Ok() || lacks) ask.answeredMs = NowMs();
                    else ask.failedMs = NowMs();
                }
            }
            Wake();
        });
    }
}

// ============================================================================
// SEALING
// ============================================================================

// `to` is a device's address: a copy is sealed for one device, in the session
// with it. The relay is asked by person, and answers for each of their devices.
DirectProvider::Sealing DirectProvider::SealingFor(const std::string& to, int64_t nowMs, std::set<std::string>& ask) {
    if (sessions_.HasSession(to)) return Sealing::Now;
    // The relay is asked at the start of every session: prekeys are renewed,
    // and whoever has a new device has new ones.
    const std::string user = UserOfAddress(to);
    const bool linked = links_.IsOpen(to);
    if (Relay() && relayKnowsPrekeys_ && !HasRelaySession()) {
        if (!linked) return Sealing::Asking;        // what is here has to do for a link
    } else if (Relay() && relayKnowsPrekeys_) {
        std::lock_guard<std::mutex> lock(mutex_);
        PrekeyAsk& a = prekeyAsks_[user];
        if (a.askedMs != 0 && nowMs - a.askedMs < kPrekeysPatienceMs) return Sealing::Asking;
        // (A device nothing is known of yet - linked a moment ago, not signed
        // in since - is asked about again soon: its keys come when it does.)
        const int64_t fresh = sessions_.HasPrekeys(to) ? kPrekeysFreshMs : kPrekeysMissingMs;
        if (a.answeredMs == 0 || nowMs - a.answeredMs > fresh) {
            if (nowMs - a.failedMs > kPrekeysRetryMs) {
                a.askedMs = nowMs;
                ask.insert(user);
                return Sealing::Asking;
            }
            if (!linked) return Sealing::Asking;
        }
    }
    if (sessions_.HasPrekeys(to)) return Sealing::Now;
    // Nobody has prekeys of that device: nothing is sealed any other way -
    // the copy waits until they are there.
    return Sealing::Held;
}

// From this device, with its own key, for the device the copy is addressed
// to. Never with the ID's key: that signs the list of devices and no message.
bool DirectProvider::SealCopy(const OutboxEntry& copy, Envelope& envelope) {
    const std::vector<uint8_t> key = DeviceKeyOf(copy.recipient);
    if (key.empty() || !(sessions_.HasSession(copy.recipient) || sessions_.HasPrekeys(copy.recipient))) return false;
    std::string error;
    return sessions_.Seal(device_, identity_.userId, key, copy.recipient, copy.conversation, copy.clientId,
                          copy.timestampMs, NowMs(), copy.body, envelope, error);
}

// What a recipient who could not read it needs again: words and files' names,
// not receipts or pictures (those are asked for in their own way), nor a
// file's parts, which are cut from the file again (QueuePartAgain).
bool DirectProvider::IsKeptUntilArrived(const OutboxEntry& copy) {
    if (copy.clientId.rfind("c-", 0) == 0) return false;
    const std::string type = TypeOf(copy.body);
    // (A copy for the owner's other device - a message, or whom they let
    // in: until that device confirms it.)
    return type == "text" || type == "file" || type == "edit" || type == "delete" || type == "resend" ||
           type == "own" || type == "state";
}

// ============================================================================
// WHAT COULD NOT BE READ
// ============================================================================

// Someone we answer: a contact, or a member of a group we are in.
bool DirectProvider::IsHeard(const std::string& userId) {
    const ContactState state = store_.GetContactState(userId);
    if (state == ContactState::Accepted) return true;
    if (state == ContactState::Blocked) return false;
    for (const UltraIMConversation& c : store_.ListConversations()) {
        if (c.isGroup && !c.isRequest &&
            std::find(c.memberIds.begin(), c.memberIds.end(), userId) != c.memberIds.end())
            return true;
    }
    return false;
}

// Sealed for a record this device does not have (it was lost, or restored
// from an old copy), or altered on the way: it is asked for again. The relay
// lets go of it only when the question is in the outbox.
void DirectProvider::NoteUnreadable(const Envelope& envelope, int64_t relayId) {
    // By the device it came from - or, from before devices, by the person:
    // then every device of theirs is asked, and the one that has it answers.
    std::lock_guard<std::mutex> lock(mutex_);
    Unreadable& u = unreadable_[DeviceAddress(envelope.from, envelope.fromDevice)];
    u.lastMs = NowMs();
    if (std::find(u.ids.begin(), u.ids.end(), envelope.id) == u.ids.end()) u.ids.push_back(envelope.id);
    if (relayId > 0) u.relayIds.push_back(relayId);
}

void DirectProvider::AskAgain(int64_t nowMs) {
    std::map<std::string, Unreadable> now;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = unreadable_.begin(); it != unreadable_.end();) {
            if (nowMs >= it->second.lastMs && nowMs - it->second.lastMs < kGatherMs) {
                ++it;
                continue;
            }
            now.insert(*it);
            it = unreadable_.erase(it);
        }
    }
    for (const auto& entry : now) {
        const std::string& from = entry.first;
        const Unreadable& u = entry.second;
        if (sessions_.BeginAnew(from, nowMs)) {
            std::lock_guard<std::mutex> lock(mutex_);
            prekeyAsks_.erase(UserOfAddress(from));     // theirs as they are now
        }
        for (size_t at = 0; at < u.ids.size(); at += kMostIds) {
            JSONValue ids = JSONValue::MakeArray();
            for (size_t i = at; i < std::min(u.ids.size(), at + kMostIds); ++i) ids.Append(JSONValue(u.ids[i]));
            JSONValue body = JSONValue::MakeObject();
            body.Set("type", JSONValue("resend"));
            body.Set("ids", ids);
            QueueBody(kDirectConversation, {from}, "u-" + UltraIM_NewClientMessageId(),
                      UltraCanvas::JSON::Serialize(body), nowMs, false);
        }
        std::shared_ptr<RelayClient> relay = Relay();
        if (!relay || u.relayIds.empty()) continue;
        JSONValue ids = JSONValue::MakeArray();
        for (const int64_t id : u.relayIds) ids.Append(JSONValue(id));
        JSONValue body = JSONValue::MakeObject();
        body.Set("ids", ids);
        relay->Request("POST", "/v1/messages/ack", &body, [](const RelayResponse&) {});
    }
}

// They could not read these: again, in the session they ask in.
void DirectProvider::HandleResend(const Envelope& envelope, const JSONValue& body) {
    // The device that asks is the one that gets it again.
    const std::string to = DeviceAddress(envelope.from, envelope.fromDevice);
    if (IsGroupId(envelope.conversation) || !(envelope.from == identity_.userId || IsHeard(envelope.from))) return;
    sessions_.Use(to, envelope.ratchet.session, NowMs());
    size_t count = 0;
    for (const auto& entry : body["ids"].GetElements()) {
        if (++count > kMostIds) break;
        const std::string id = entry.GetString();
        if (!store_.SendAgain(id, to)) QueuePartAgain(id, to);
        std::lock_guard<std::mutex> lock(mutex_);
        attempts_.erase(AttemptKey(id, to));
    }
    Wake();
}

// A part of a file of ours, by its outbox id "c-<file id>-<seq>", from the
// file as it lies here - for whoever it was sent to, while it is not old.
void DirectProvider::QueuePartAgain(const std::string& outboxId, const std::string& to) {
    const size_t dash = outboxId.rfind('-');
    if (outboxId.rfind("c-", 0) != 0 || dash == std::string::npos || dash <= 2) return;
    const std::string fileId = outboxId.substr(2, dash - 2);
    const int seq = std::atoi(outboxId.c_str() + dash + 1);
    UltraIMMessage message;
    UltraIMConversation conversation;
    if (!store_.FindMessageByFile(identity_.userId, fileId, message) || !message.isOwn ||
        NowMs() - message.timestampMs > Sessions::kKeepGroupCopyMs || message.attachment.localPath.empty() ||
        !store_.GetConversation(message.conversationId, conversation))
        return;
    const std::string user = UserOfAddress(to);
    const bool theirs = conversation.isGroup
                            ? std::find(conversation.memberIds.begin(), conversation.memberIds.end(), user) !=
                                  conversation.memberIds.end()
                            : conversation.conversationId == user;
    if (!theirs) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (++partsAgain_[AttemptKey(outboxId, to)] > kMostPartsAgain) return;
    }
    const std::string body = PartBody(message.attachment.localPath, message.attachment.fileSizeBytes, fileId, seq);
    if (body.empty()) return;
    QueueBody(conversation.isGroup ? conversation.conversationId : std::string(kDirectConversation), {to}, outboxId,
              body, NowMs(), false);
}

} // namespace UltraIMDirect
