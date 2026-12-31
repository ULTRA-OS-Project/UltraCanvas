// Plugins/UltraIM/direct/DirectPeople.cpp
// ChatCube Direct - who is let in: contacts, requests, people blocked, names
//
// Anyone who knows the ChatCube ID can write to it. What they write waits as
// a request until the owner accepts them: a few messages, text only, and
// nothing goes back - no receipt, no picture, no typing sign, no answer to a
// call or a direct link, which would tell them the owner's address. What the
// owner said (DirectStore's ContactState) is kept here and decides; the relay
// is told, so that it stops the same things sooner (relay 1.8), but its word
// lets nobody in - except the first time, on a device that knows nobody yet.
//
// Version: 0.3.6 - the contacts read from the relay say who is online only as of when they were asked for: news that
//                  came since stays (TakePresence)
// Version: 0.3.5 - an ID whose e-mail address is not confirmed does not chat yet (relay 1.20): MayChat, MayWrite,
//                  AcceptRequest
// Version: 0.3.4 - two people who add each other in the same moment: whom the owner lets in stays in (LetIn,
//                  AddRequest), and an answer of the relay's from before they let the owner in does not
//                  undo that (NoteLetIn, TakeLetIn)
// Version: 0.3.3 - a stranger's words are passed on through QueueForOwnDevices
// Version: 0.3.2 - NoteRelay: how long the relay keeps a message (keeps_seconds), and that this device is connected
//                  again (NoteOnline: after a long absence it catches up)
// Version: 0.3.1 - a block, and its end, are told to the owner's other devices (BlockLocally,
//                  TellOwnDevicesBlocked)
// Version: 0.3.0 - whom the owner lets in is told to their other devices (TellOwnDevicesAccepted); a
//                  stranger's words are passed on by the main device
// Version: 0.2.2 - FetchSecurityCode: forward secrecy once any device of theirs is known
// Version: 0.2.1 - NoteRelay: whether the relay keeps device lists (relay 1.10)
// Version: 0.2.0 - FetchSecurityCode, SetContactVerified
// Version: 0.1.1 - blocked: the copies the relay took go too
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectShared.h"

#include "UltraIM/UltraIMCore.h"

#include <algorithm>
#include <set>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr int    kMaxRequests = 100;            // waiting at once; the ones after are not shown
constexpr int    kMaxRequestMessages = 10;      // kept of what one of them writes
constexpr size_t kMaxRequestText = 4000;        // bytes of each

// Two names that look alike: case, spaces and characters nobody sees left out.
std::string LooksLike(const std::string& name) {
    const std::string folded = UltraIM_FoldCase(name);
    std::string out;
    for (size_t i = 0; i < folded.size();) {
        const unsigned char c = static_cast<unsigned char>(folded[i]);
        const auto next = [&](size_t n) -> unsigned char {
            return i + n < folded.size() ? static_cast<unsigned char>(folded[i + n]) : 0;
        };
        if (c <= 0x20 || c == 0x7F) { ++i; continue; }
        if (c == 0xC2 && (next(1) == 0xA0 || next(1) == 0xAD)) { i += 2; continue; }      // no-break space, soft hyphen
        if (c == 0xE2 && next(1) == 0x80 &&                                                // spaces, zero width, direction
            (next(2) <= 0x8F || (next(2) >= 0xA8 && next(2) <= 0xAF))) { i += 3; continue; }
        if (c == 0xE2 && next(1) == 0x81 && next(2) >= 0x9F && next(2) <= 0xAF) { i += 3; continue; }
        if (c == 0xEF && next(1) == 0xBB && next(2) == 0xBF) { i += 3; continue; }
        out += folded[i++];
    }
    return out;
}

// Cut to `size` bytes, not inside a letter.
void CutText(std::string& text, size_t size) {
    if (text.size() <= size) return;
    while (size > 0 && (static_cast<unsigned char>(text[size]) & 0xC0) == 0x80) --size;
    text.resize(size);
}

} // namespace

// ============================================================================
// NAMES
// ============================================================================

void DirectProvider::ForgetNames() {
    std::lock_guard<std::mutex> lock(namesMutex_);
    namesRead_ = false;
}

// A name is what its owner chose, and nothing keeps two people from choosing
// the same: one that is the name of a contact (or the owner's) is shown with
// the beginning of its ID.
std::string DirectProvider::NameFor(const std::string& userId, const std::string& otherwise) {
    if (userId == identity_.userId) return displayName_;
    StoredContact contact;
    store_.GetContact(userId, contact);
    const std::string name = contact.displayName.empty() ? otherwise : contact.displayName;
    const std::string look = LooksLike(name);
    if (look.empty()) return userId.substr(0, 8);
    bool taken = look == LooksLike(displayName_);
    if (!taken) {
        std::lock_guard<std::mutex> lock(namesMutex_);
        if (!namesRead_) {
            contactNames_.clear();
            for (const StoredContact& c : store_.ListContacts(ContactState::Accepted))
                contactNames_[LooksLike(c.displayName)].insert(c.userId);
            namesRead_ = true;
        }
        const auto it = contactNames_.find(look);
        taken = it != contactNames_.end() && it->second.size() > it->second.count(userId);
    }
    return taken ? name + " (" + userId.substr(0, 8) + ")" : name;
}

// ============================================================================
// CONTACTS AND REQUESTS
// ============================================================================

bool DirectProvider::IsAccepted(const std::string& userId) const {
    return store_.GetContactState(userId) == ContactState::Accepted;
}

// Someone met on the local network can be known by their connection alone.
bool DirectProvider::EnsureContactRow(const std::string& userId) {
    StoredContact contact;
    if (store_.GetContact(userId, contact)) return true;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = lanKeys_.find(userId);
        if (it == lanKeys_.end()) return false;
        contact.userId = userId;
        contact.publicKey = Base64(it->second.first);
        contact.displayName = it->second.second;
    }
    store_.UpsertContact(contact);
    return true;
}

void DirectProvider::AcceptLocally(const std::string& userId) {
    if (!EnsureContactRow(userId)) return;
    store_.LetIn(userId);
    ForgetNames();
}

// Whom the owner lets in, they let in on all their devices - and each takes
// that from the device it was said on, sealed, not from the relay: a relay's
// word alone lets nobody in (RefreshContactList).
void DirectProvider::TellOwnDevicesAccepted(const std::string& userId) {
    QueueOwnCopies(kDirectConversation, userId, "a-" + UltraIM_NewClientMessageId(), "{\"type\":\"accept\"}",
                   NowMs());
}

UltraIMConversation DirectProvider::MakeRequest(const std::string& userId) {
    UltraIMConversation conversation;
    if (store_.GetConversation(userId, conversation)) return conversation;
    if (!EnsureContactRow(userId) || store_.CountRequests() >= kMaxRequests) return {};
    // The owner may be letting them in at this very moment, on another
    // thread: then it is a contact's chat, not a request.
    bool added = false;
    if (!store_.AddRequest(NewDirectConversation(userId), added)) return {};
    if (added) return TellOfNewConversation(userId);
    store_.GetConversation(userId, conversation);
    return conversation;
}

// ---- whether they let the owner in -------------------------------------------
//
// The relay's answer to a question about somebody can be older than its news
// that they let the owner in (contact.accepted, contact.added): the news comes
// by the socket, on a thread of its own, and may be dealt with first. A "no"
// from before the news does not undo it.

void DirectProvider::NoteLetIn(const std::string& userId) {
    std::lock_guard<std::mutex> lock(letInMutex_);
    letIn_[userId] = ++letInNews_;
    store_.SetTheyAccepted(userId, true);
}

uint64_t DirectProvider::LetInNews() {
    std::lock_guard<std::mutex> lock(letInMutex_);
    return letInNews_;
}

bool DirectProvider::LetInSince(const std::string& userId, uint64_t asked) {
    std::lock_guard<std::mutex> lock(letInMutex_);
    const auto news = letIn_.find(userId);
    return news != letIn_.end() && news->second > asked;
}

void DirectProvider::TakeLetIn(const std::string& userId, bool theyDid, uint64_t asked) {
    std::lock_guard<std::mutex> lock(letInMutex_);
    const auto news = letIn_.find(userId);
    store_.SetTheyAccepted(userId, theyDid || (news != letIn_.end() && news->second > asked));
}

void DirectProvider::NoteRelay(const JSONValue& login, const std::string& url) {
    const bool knows = login["requests"].GetBoolean(false);
    relayKnowsRequests_ = knows;
    relayKnowsDevices_ = login["devices"].GetBoolean(false);
    relayTakesDeviceEntries_ = login["device_entries"].GetBoolean(false);
    relayPassesOwnSignals_ = login["own_signals"].GetBoolean(false);
    relayKeepsMs_ = std::max<int64_t>(0, login["keeps_seconds"].GetInteger(0)) * 1000;
    NoteWaitsForEmail(login["waits_for_email"].GetBoolean(false));      // a relay before 1.20 does not say: no
    NoteOnline(NowMs(), true);
    // Groups were signed with this relay once: it does not lose that, and one
    // that says so would put people into new groups on its own again.
    if (knows) store_.SetSetting("relay_signs", url);
    relaySignsGroups_ = knows || store_.GetSetting("relay_signs") == url;
}

void DirectProvider::NoteWaitsForEmail(bool waits) {
    if (waitsForEmail_.exchange(waits) == waits) return;
    store_.SetSetting("waits_for_email", waits ? "1" : "");
    UltraIMEvent event;
    event.type = UltraIMEventType::ProfileChange;
    event.providerId = providerId_;
    Emit(event);
    if (waits) return;
    // Confirmed: whom the owner let in is told to the relay, which did not
    // take it before, and what waited in the outbox goes.
    if (HasRelaySession()) RefreshContacts();
    Wake();
}

UltraIMResult DirectProvider::MayChat() const {
    if (!waitsForEmail_) return UltraIMResult::Ok();
    return UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                "Confirm your e-mail address first: open the link e-mailed to it. Until then you "
                                "cannot chat - Edit profile sends a new link");
}

// A contact's record from the relay: the key must be the id's.
bool DirectProvider::ReadContact(const JSONValue& json, StoredContact& contact) {
    contact.userId = json["user_id"].GetString();
    contact.displayName = json["display_name"].GetString();
    contact.publicKey = json["public_key"].GetString();
    contact.presence = PresenceFrom(json["presence"].GetString());
    if (contact.userId.empty() || contact.userId == identity_.userId ||
        UserIdFor(FromBase64(contact.publicKey)) != contact.userId)
        return false;
    StoredContact known;
    if (contact.displayName.empty() && store_.GetContact(contact.userId, known)) contact.displayName = known.displayName;
    return true;
}

void DirectProvider::RefreshContacts() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return;
    if (!relayKnowsRequests_) {
        RefreshContactList();
        return;
    }
    // Whom the relay keeps away on the owner's word (said on another device),
    // and whom it does not know to be blocked yet; then the contacts.
    relay->Request("GET", "/v1/blocks", nullptr, [this](const RelayResponse& r) {
        if (r.Ok()) {
            std::set<std::string> there;
            for (const auto& u : r.body["blocked"].GetElements()) {
                StoredContact contact;
                if (!ReadContact(u, contact)) continue;
                there.insert(contact.userId);
                const ContactState state = store_.GetContactState(contact.userId);
                if (state == ContactState::Accepted || state == ContactState::Blocked) continue;
                store_.UpsertContact(contact);
                store_.SetContactState(contact.userId, ContactState::Blocked);
                if (store_.RemoveConversation(contact.userId)) EmitRemoved(contact.userId);
            }
            std::shared_ptr<RelayClient> back = Relay();
            for (const StoredContact& c : store_.ListContacts(ContactState::Blocked)) {
                if (back && there.count(c.userId) == 0)
                    back->Request("PUT", "/v1/blocks/" + c.userId, nullptr, [](const RelayResponse&) {});
            }
        }
        RefreshContactList();
    });
}

void DirectProvider::RefreshContactList() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return;
    const uint64_t asked = LetInNews(), presenceAsked = PresenceNews();
    relay->Request("GET", "/v1/contacts", nullptr, [this, asked, presenceAsked](const RelayResponse& r) {
        if (!r.Ok()) return;
        // The first time on this device - a new ID, a recovered one, a
        // ChatCube from before there were requests - the relay's list is the
        // contacts. After that, whoever is new on it asks.
        const bool first = store_.GetSetting("contacts_read") != "1";
        std::set<std::string> accepted;     // here and there
        for (const auto& c : r.body["contacts"].GetElements()) {
            StoredContact contact;
            if (!ReadContact(c, contact)) continue;
            const bool there = c["accepted"].GetBoolean(true);      // a relay before 1.8 does not say
            ContactState state = store_.GetContactState(contact.userId);
            if (state == ContactState::Blocked) continue;
            store_.UpsertContact(contact);
            TakeLetIn(contact.userId, c["accepted_you"].GetBoolean(true), asked);
            ForgetNames();
            if (state != ContactState::Accepted && first && there) {
                AcceptLocally(contact.userId);
                state = ContactState::Accepted;
            }
            if (state != ContactState::Accepted) {
                MakeRequest(contact.userId);
                if (!IsAccepted(contact.userId)) continue;      // (let in meanwhile: a contact like the others)
            }
            if (there) accepted.insert(contact.userId);
            const bool changed = TakePresence(contact.userId, c["presence"].GetString(), c, presenceAsked);
            EnsureDirectConversation(contact.userId);
            // Who came or went while the socket was closed: no frame said so.
            if (changed) EmitPresence(contact.userId);
        }
        store_.SetSetting("contacts_read", "1");
        // Accepted here - while the relay was away, or before it kept such a
        // list - and not there: told.
        std::shared_ptr<RelayClient> back = Relay();
        if (relayKnowsRequests_ && back) {
            for (const StoredContact& c : store_.ListContacts(ContactState::Accepted)) {
                if (accepted.count(c.userId) == 0) TellRelayAccepted(c.userId);
            }
        }
        // Contacts from before a picture was set, or before pictures were sent.
        SharePicture();
        Wake();
    });
}

void DirectProvider::TellRelayAccepted(const std::string& userId) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return;
    const uint64_t asked = LetInNews(), presenceAsked = PresenceNews();
    relay->Request("PUT", "/v1/contacts/" + userId, nullptr, [this, userId, asked, presenceAsked](const RelayResponse& r) {
        if (!r.Ok()) return;                // told at the next sign-in (RefreshContactList)
        TakeLetIn(userId, r.body["accepted_you"].GetBoolean(true), asked);
        TakePresence(userId, r.body["presence"].GetString(), r.body, presenceAsked);
        EmitPresence(userId);
        SharePictureWith(userId);
    });
}

// Someone added us: a request now, not at their first message - or, when we
// had added them, the answer to ours.
void DirectProvider::OnContactAdded(const JSONValue& json) {
    StoredContact contact;
    if (!ReadContact(json, contact)) return;
    const ContactState state = store_.GetContactState(contact.userId);
    if (state == ContactState::Blocked) return;
    store_.UpsertContact(contact);
    NoteLetIn(contact.userId);
    ForgetNames();
    if (state != ContactState::Accepted) {
        MakeRequest(contact.userId);
        if (!IsAccepted(contact.userId)) return;                // (let in meanwhile: the answer to ours)
    }
    NotePresence(contact.userId, json["presence"].GetString(), json);
    if (lanOn_) lan_.AddWanted(contact.userId);
    EnsureDirectConversation(contact.userId);
    EmitPresence(contact.userId);
}

// Someone we added has let us in.
void DirectProvider::OnContactAccepted(const JSONValue& json) {
    if (!IsAccepted(json["user_id"].GetString())) {
        // The owner is just adding them, and the relay's answer to that is
        // not dealt with yet: it asks for this (AddContact).
        NoteLetIn(json["user_id"].GetString());
        return;
    }
    OnContactAdded(json);
    // Let in: their list of devices can be read whole now, where it was the
    // main device alone before - from here on, a copy for each.
    RefreshDevices(json["user_id"].GetString(), nullptr, true);
}

// ============================================================================
// WHAT A REQUEST MAY DO
// ============================================================================

bool DirectProvider::IsRequest(const Envelope& envelope) {
    if (!IsGroupId(envelope.conversation)) return !IsAccepted(envelope.from);
    UltraIMConversation conversation;
    return store_.GetConversation(envelope.conversation, conversation) && conversation.isRequest;
}

void DirectProvider::HandleRequestBody(const Envelope& envelope, const JSONValue& body) {
    const std::string type = body["type"].GetString();
    const bool group = IsGroupId(envelope.conversation);
    const std::string conversationId = group ? envelope.conversation : envelope.from;
    if (type == "delete") {
        for (const auto& id : body["ids"].GetElements()) {
            UltraIMMessage message;
            if (store_.FindMessage(conversationId, id.GetString(), message) && !message.isOwn &&
                message.senderId == envelope.from)
                RemoveLocally(conversationId, message.clientMessageId);
        }
        return;
    }
    if ((type != "text" && type != "file") || IsDeletedBeforeArrival(envelope)) return;
    if (!group) {
        if (MakeRequest(envelope.from).conversationId.empty()) return;
        // Let in since this was found to be a stranger's: a contact's message, whole.
        if (IsAccepted(envelope.from)) return HandleBody(envelope, body);
    }
    if (store_.CountIncoming(conversationId) >= kMaxRequestMessages) return;

    UltraIMMessage message;
    message.providerId = providerId_;
    message.conversationId = conversationId;
    message.clientMessageId = envelope.id;
    message.messageId = envelope.id;
    message.senderId = envelope.from;
    message.senderName = NameFor(envelope.from, body["sender_name"].GetString());
    message.timestampMs = envelope.timestampMs;
    message.type = UltraIMMessageType::Text;
    message.text = body["text"].GetString();
    // A file of a stranger's is not taken: its name says there was one.
    if (type == "file") {
        const std::string name = body["name"].GetString();
        message.text = message.text.empty() ? "[" + name + "]" : "[" + name + "]\n" + message.text;
    }
    CutText(message.text, kMaxRequestText);
    message.deliveryStatus = UltraIMDeliveryStatus::Delivered;
    if (!store_.AddMessage(message)) return;
    // Somebody who is not let in is shown the main device alone, so their
    // few words reach only this one: passed on to the owner's other devices,
    // where the request is to be seen - and answered - as well.
    if (!group && type == "text" && GetOwnDevices().mainDevice == GetDeviceId()) {
        JSONValue passed = JSONValue::MakeObject();
        passed.Set("type", JSONValue("own"));
        passed.Set("peer", JSONValue(envelope.from));
        passed.Set("via", JSONValue("main"));
        passed.Set("body", body);
        QueueForOwnDevices(kDirectConversation, envelope.id, UltraCanvas::JSON::Serialize(passed),
                           envelope.timestampMs);
    }

    UltraIMEvent received;
    received.type = UltraIMEventType::MessageReceive;
    received.providerId = providerId_;
    received.conversationId = conversationId;
    received.contactId = envelope.from;
    received.message = message;
    Emit(received);
    EmitConversation(conversationId);
}

UltraIMResult DirectProvider::MayWrite(const UltraIMConversation& conversation, bool file) {
    if (const UltraIMResult chats = MayChat(); !chats) return chats;
    if (conversation.isRequest)
        return UltraIMResult::Error(UltraIMResultCode::PermissionDenied, "Accept the request before you write");
    if (conversation.isGroup || !file) return UltraIMResult::Ok();
    StoredContact contact;
    if (store_.GetContact(conversation.conversationId, contact) && !contact.theyAccepted)
        return UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                    conversation.title + " has not accepted your request yet - until then you can "
                                                         "send text only");
    return UltraIMResult::Ok();
}

void DirectProvider::EmitConversation(const std::string& conversationId) {
    UltraIMEvent event;
    event.type = UltraIMEventType::ConversationUpdate;
    event.providerId = providerId_;
    event.conversationId = conversationId;
    if (!store_.GetConversation(conversationId, event.conversation)) return;
    if (event.conversation.isGroup) FillGroupDetails(event.conversation);
    else if (!event.conversation.isRequest) {
        event.conversation.presence = EffectivePresence(conversationId);
        event.conversation.lastSeenMs = EffectiveLastSeen(conversationId);
    }
    Emit(event);
}

// ============================================================================
// WHAT THE OWNER SAYS
// ============================================================================

void DirectProvider::AcceptRequest(const std::string& conversationId, UltraIMResultCallback onResult) {
    UltraIMConversation conversation;
    if (!store_.GetConversation(conversationId, conversation))
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "No such conversation"));
    if (!conversation.isRequest) return onResult(UltraIMResult::Ok());
    if (const UltraIMResult chats = MayChat(); !chats) return onResult(chats);
    if (conversation.isGroup) {
        store_.SetRequest(conversationId, false);
        EmitConversation(conversationId);
        return onResult(UltraIMResult::Ok());
    }
    AcceptLocally(conversationId);
    TellOwnDevicesAccepted(conversationId);
    bool nearby = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        nearby = lanKeys_.count(conversationId) > 0;
    }
    if (lanOn_) lan_.AddWanted(conversationId);
    if (nearby) TellLanContactAdded(conversationId);
    TellRelayAccepted(conversationId);
    SharePictureWith(conversationId);
    EmitConversation(conversationId);
    onResult(UltraIMResult::Ok());
}

void DirectProvider::BlockContact(const std::string& contactId, UltraIMResultCallback onResult) {
    if (!identity_.IsKnown())
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"));
    if (contactId == identity_.userId)
        return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "You cannot block yourself"));
    FetchUser(contactId, [this, contactId, onResult](bool known) {
        if (!known || !EnsureContactRow(contactId))
            return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "Nobody has this ChatCube ID"));
        BlockLocally(contactId);
        // Told to the relay now, or at the next sign-in (RefreshContacts) -
        // and to the owner's other devices, sealed.
        std::shared_ptr<RelayClient> relay = Relay();
        if (relay && relayKnowsRequests_)
            relay->Request("PUT", "/v1/blocks/" + contactId, nullptr, [](const RelayResponse&) {});
        TellOwnDevicesBlocked(contactId, true);
        onResult(UltraIMResult::Ok());
    });
}

void DirectProvider::BlockLocally(const std::string& contactId) {
    if (!EnsureContactRow(contactId)) return;
    store_.SetContactState(contactId, ContactState::Blocked);
    ForgetNames();
    CloseLinksOf(contactId);
    std::set<std::string> wanted;
    for (const auto& c : store_.ListContacts(ContactState::Accepted)) wanted.insert(c.userId);
    lan_.SetWanted(wanted);
    // What still waits to go to them alone is not sent any more.
    store_.DropDirectOutbox(contactId);
    if (store_.RemoveConversation(contactId)) EmitRemoved(contactId);
}

void DirectProvider::UnblockContact(const std::string& contactId, UltraIMResultCallback onResult) {
    if (store_.GetContactState(contactId) != ContactState::Blocked) return onResult(UltraIMResult::Ok());
    const auto unblock = [this, contactId, onResult]() {
        store_.SetContactState(contactId, ContactState::Known);
        TellOwnDevicesBlocked(contactId, false);
        onResult(UltraIMResult::Ok());
    };
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay || !relayKnowsRequests_) return unblock();
    // The relay first: blocked there and not here, they would be blocked here
    // again at the next sign-in.
    relay->Request("DELETE", "/v1/blocks/" + contactId, nullptr, [unblock, onResult](const RelayResponse& r) {
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown));
        unblock();
    });
}

void DirectProvider::FetchBlockedContacts(UltraIMContactsCallback onResult) {
    std::vector<UltraIMContact> list;
    for (const StoredContact& c : store_.ListContacts(ContactState::Blocked)) {
        UltraIMContact contact;
        contact.contactId = c.userId;
        contact.providerId = providerId_;
        contact.displayName = c.displayName.empty() ? c.userId.substr(0, 8) : c.displayName;
        list.push_back(contact);
    }
    onResult(UltraIMResult::Ok(), list);
}

void DirectProvider::FetchSecurityCode(const std::string& contactId, UltraIMSecurityCodeCallback onResult) {
    if (!identity_.IsKnown())
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"), {});
    UltraIMSecurityCode code;
    if (contactId != identity_.userId) code.groups = SecurityCode(identity_.signPublic, KeyOf(contactId));
    if (code.groups.empty())
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "The key of this person is not known yet"), {});
    code.verifiedMs = store_.VerifiedMs(contactId);
    code.isVerified = code.verifiedMs > 0;
    // Every message is sealed in a session between two devices: once any
    // device of theirs is known, there is no other way to write to them.
    code.hasForwardSecrecy = !AddressesOf(contactId).empty();
    onResult(UltraIMResult::Ok(), code);
}

void DirectProvider::SetContactVerified(const std::string& contactId, bool verified, UltraIMResultCallback onResult) {
    if (!identity_.IsKnown())
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"));
    if (contactId == identity_.userId || KeyOf(contactId).empty() || !EnsureContactRow(contactId))
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "The key of this person is not known yet"));
    store_.SetVerified(contactId, verified ? NowMs() : 0);
    EmitConversation(contactId);
    onResult(UltraIMResult::Ok());
}

} // namespace UltraIMDirect
