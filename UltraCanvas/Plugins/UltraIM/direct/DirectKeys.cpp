// Plugins/UltraIM/direct/DirectKeys.cpp
// ChatCube Direct - the provider's side of the sessions with forward secrecy:
// the owner's prekeys published, the others' asked for, which key a copy is
// sealed with, and what could not be read asked for again
// Version: 0.1.0
// Last Modified: 2026-12-23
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
    if (!identity_.IsValid() || !sessions_.OwnPrekeys(identity_, NowMs(), bundle, error)) return;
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

// To a ChatCube on the local network, once its key is proven: no relay needed.
void DirectProvider::SendPrekeysNearby(const std::string& peerId) {
    JSONValue frame = JSONValue::MakeObject();
    frame.Set("t", JSONValue("prekeys"));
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
                for (const auto& id : some) sessions_.TakePrekeys(id, KeyOf(id), r.body["prekeys"][id]);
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

DirectProvider::Sealing DirectProvider::SealingFor(const std::string& to, int64_t nowMs, std::set<std::string>& ask) {
    if (sessions_.HasSession(to)) return Sealing::Now;
    // The relay is asked at the start of every session: prekeys are renewed,
    // and whoever has a new device has new ones.
    const bool linked = links_.IsOpen(to);
    if (Relay() && relayKnowsPrekeys_ && !HasRelaySession()) {
        if (!linked) return Sealing::Asking;        // what is here has to do for a link
    } else if (Relay() && relayKnowsPrekeys_) {
        std::lock_guard<std::mutex> lock(mutex_);
        PrekeyAsk& a = prekeyAsks_[to];
        if (a.askedMs != 0 && nowMs - a.askedMs < kPrekeysPatienceMs) return Sealing::Asking;
        if (a.answeredMs == 0 || nowMs - a.answeredMs > kPrekeysFreshMs) {
            if (nowMs - a.failedMs > kPrekeysRetryMs) {
                a.askedMs = nowMs;
                ask.insert(to);
                return Sealing::Asking;
            }
            if (!linked) return Sealing::Asking;
        }
    }
    if (sessions_.HasPrekeys(to)) return Sealing::Now;
    // They had sessions with us and nobody has prekeys of theirs: not under
    // the old key for that - it waits until they are online again.
    return sessions_.KnowsSessions(to) ? Sealing::Held : Sealing::Now;
}

bool DirectProvider::SealCopy(const OutboxEntry& copy, Envelope& envelope) {
    const std::vector<uint8_t> key = KeyOf(copy.recipient);
    std::string error;
    if (sessions_.HasSession(copy.recipient) || sessions_.HasPrekeys(copy.recipient))
        return sessions_.Seal(identity_, key, copy.recipient, copy.conversation, copy.clientId, copy.timestampMs,
                              NowMs(), copy.body, envelope, error);
    if (sessions_.KnowsSessions(copy.recipient)) return false;
    // A ChatCube from before there were sessions - or a relay that has no
    // prekeys of theirs for us: an old one, or one that keeps them back. So a
    // message brings ours along ("pk"), and the answer comes in a session. It
    // is no message of its own, which such a relay could keep back too.
    std::string body = copy.body;
    const std::string type = TypeOf(body);
    if ((type == "text" || type == "file") && body.size() > 2 && body.front() == '{') {
        std::lock_guard<std::mutex> lock(mutex_);
        if (ownPrekeys_.IsObject()) body.insert(1, "\"pk\":" + UltraCanvas::JSON::Serialize(ownPrekeys_) + ",");
    }
    return keyRing_.Seal(identity_, key, copy.recipient, copy.conversation, copy.clientId, copy.timestampMs, body,
                         envelope, error);
}

// What a recipient who could not read it needs again: words and files' names,
// not receipts or pictures (those are asked for in their own way), nor a
// file's parts, which are cut from the file again (QueuePartAgain).
bool DirectProvider::IsKeptUntilArrived(const OutboxEntry& copy) {
    if (copy.clientId.rfind("c-", 0) == 0) return false;
    const std::string type = TypeOf(copy.body);
    return type == "text" || type == "file" || type == "edit" || type == "delete" || type == "resend";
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
    std::lock_guard<std::mutex> lock(mutex_);
    Unreadable& u = unreadable_[envelope.from];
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
            prekeyAsks_.erase(from);        // theirs as they are now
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
    const std::string& to = envelope.from;
    if (IsGroupId(envelope.conversation) || !IsHeard(to)) return;
    if (envelope.version == 2) sessions_.Use(to, envelope.ratchet.session, NowMs());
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
    const bool theirs = conversation.isGroup
                            ? std::find(conversation.memberIds.begin(), conversation.memberIds.end(), to) !=
                                  conversation.memberIds.end()
                            : conversation.conversationId == to;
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
