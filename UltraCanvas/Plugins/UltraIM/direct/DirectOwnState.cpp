// Plugins/UltraIM/direct/DirectOwnState.cpp
// ChatCube Direct - what the owner did on one device, told to their others
//
// A message the owner writes is on all their devices (QueueOwnCopies). This
// file is the same for what they *do* to a chat, which nobody else is told:
//
//   read     a chat opened and read. The other devices count it as read up
//            to the newest message that was there - and report nothing to
//            its sender: the device it was read on did.
//   deleted  a message deleted for oneself. Gone on the others too; one that
//            is still on its way to a device does not appear there.
//   gone     a chat with one person deleted. Gone on the others, unless a
//            newer message has come there meanwhile.
//   block    somebody blocked, or let out of it. A block reaches the other
//            devices from the relay as well (RefreshContacts), at their next
//            sign-in; this one is there at once, and sealed.
//
// Each travels as a body of its own - {"type": "state", "<what>": {...}} -
// sealed for every other device of the owner's, kept until that device
// confirms it ("own-receipt"), and taken from the owner's own devices alone:
// HandleBody hands a body here only when its envelope came from this ID, and
// an envelope's sender is proved by its session. What somebody else calls
// "state" is nothing.
//
// Kept per device, on purpose: what the look is, what is notified, and the
// sign-ins to other networks.
// Version: 0.1.2 - a device that is being linked right now hears of it too
// Version: 0.1.1 - told through QueueForOwnDevices: a device that is back a moment longer hears of it too
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DirectProvider.h"

#include "DirectShared.h"

#include "UltraIM/UltraIMCore.h"

#include <algorithm>
#include <set>
#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

// Messages named in one body.
constexpr size_t kMaxNamed = 500;

} // namespace

// ============================================================================
// TOLD
// ============================================================================

void DirectProvider::TellOwnDevices(const char* what, const JSONValue& said) {
    if (!HasOwnOthers()) return;
    JSONValue body = JSONValue::MakeObject();
    body.Set("type", JSONValue("state"));
    body.Set(what, said);
    QueueForOwnDevices(kDirectConversation, "s-" + UltraIM_NewClientMessageId(), UltraCanvas::JSON::Serialize(body),
                       NowMs());
}

void DirectProvider::TellOwnDevicesRead(const std::string& conversationId) {
    const int64_t upTo = store_.NewestIncomingMs(conversationId);
    if (upTo <= 0) return;
    JSONValue read = JSONValue::MakeObject();
    read.Set("chat", JSONValue(conversationId));
    read.Set("upTo", JSONValue(upTo));
    TellOwnDevices("read", read);
}

void DirectProvider::TellOwnDevicesDeleted(const std::string& conversationId, const std::string& messageId,
                                           const std::string& senderId) {
    JSONValue message = JSONValue::MakeObject();
    message.Set("id", JSONValue(messageId));
    message.Set("from", JSONValue(senderId));
    JSONValue messages = JSONValue::MakeArray();
    messages.Append(message);
    JSONValue deleted = JSONValue::MakeObject();
    deleted.Set("chat", JSONValue(conversationId));
    deleted.Set("messages", messages);
    TellOwnDevices("deleted", deleted);
}

void DirectProvider::TellOwnDevicesGone(const std::string& conversationId, int64_t upToMs) {
    JSONValue gone = JSONValue::MakeObject();
    gone.Set("chat", JSONValue(conversationId));
    gone.Set("upTo", JSONValue(upToMs));
    TellOwnDevices("gone", gone);
}

void DirectProvider::TellOwnDevicesBlocked(const std::string& userId, bool blocked) {
    JSONValue block = JSONValue::MakeObject();
    block.Set("user", JSONValue(userId));
    block.Set("on", JSONValue(blocked));
    TellOwnDevices("block", block);
}

// ============================================================================
// TAKEN
// ============================================================================

// A chat as a body names it: a group, or the other person of a 1:1 chat.
// (One that is not here - there is none with the owner - is nothing to act on.)
std::string DirectProvider::StateChat(const JSONValue& said) const {
    const std::string chat = said["chat"].GetString();
    return IsGroupId(chat) ? chat : NormalizeUserId(chat);
}

void DirectProvider::HandleStateBody(const Envelope& envelope, const JSONValue& body) {
    (void)envelope;     // whose it is was settled before it got here (HandleBody)

    if (body["read"].IsObject()) {
        const JSONValue& read = body["read"];
        const std::string chat = StateChat(read);
        const int64_t upTo = ReadMarkWithin(read["upTo"].GetInteger(), NowMs());
        UltraIMConversation conversation;
        // (A request is not read this way: the device it was looked at on does not say so - MarkRead.)
        if (!chat.empty() && upTo > 0 && store_.GetConversation(chat, conversation) &&
            store_.MarkReadElsewhere(chat, upTo) > 0)
            EmitConversation(chat);
    }

    if (body["deleted"].IsObject()) {
        const JSONValue& deleted = body["deleted"];
        const std::string chat = StateChat(deleted);
        size_t taken = 0;
        for (const auto& named : deleted["messages"].GetElements()) {
            if (chat.empty() || ++taken > kMaxNamed) break;
            const std::string id = named["id"].GetString();
            const std::string from = NormalizeUserId(named["from"].GetString());
            if (id.empty() || from.empty()) continue;
            UltraIMMessage message;
            if (store_.FindMessage(chat, id, message)) {
                // The message its sender wrote - another with that id is not it.
                if (message.senderId == from) RemoveLocally(chat, id);
            } else {
                // Not here yet: it is not to appear when it comes.
                store_.NoteDeleted(Store::DeletedMessageKey(chat, from, id), NowMs());
            }
        }
    }

    if (body["gone"].IsObject()) {
        const JSONValue& gone = body["gone"];
        const std::string chat = StateChat(gone);
        const int64_t upTo = gone["upTo"].GetInteger();
        UltraIMConversation conversation;
        // A chat with one person; a group is left, and its list says so.
        // What came here after the chat was deleted there began it anew, on
        // both devices - it stays.
        if (!chat.empty() && !IsGroupId(chat) && store_.GetConversation(chat, conversation) &&
            conversation.lastMessageTimeMs <= upTo && store_.RemoveConversation(chat)) {
            if (!IsAccepted(chat)) store_.SetContactState(chat, ContactState::Known);
            EmitRemoved(chat);
        }
    }

    if (body["block"].IsObject()) {
        const JSONValue& block = body["block"];
        const std::string user = NormalizeUserId(block["user"].GetString());
        if (user.empty() || user == identity_.userId) return;
        if (block["on"].GetBoolean(false)) {
            FetchUser(user, [this, user](bool known) {
                if (known) BlockLocally(user);
            });
        } else if (store_.GetContactState(user) == ContactState::Blocked) {
            store_.SetContactState(user, ContactState::Known);
        }
    }
}

} // namespace UltraIMDirect
