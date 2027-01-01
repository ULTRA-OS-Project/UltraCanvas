// Plugins/UltraIM/direct/DirectGroups.cpp
// ChatCube Direct - groups: made, managed, and who is in them
//
// The relay hands out a group's record: its title, its members, how far its
// log is. Who is in the group is what the log says (DirectRoster.h), which
// only the members can write: UpsertGroup follows it, and the conversation's
// members - the people our messages are sealed for, and heard from - are
// those the log names and the relay lists. Someone the relay lists and no
// member signed for is told to the owner and sent nothing. A group from
// before there were logs gets one from the first ChatCube that can write it;
// until then every change the relay makes is said in the chat.
//
// Version: 0.2.0 - a linked device makes a group and changes who is in it: it signs the entry with its own
//                  key, and shows the ID's certificate for it (SignRosterEntry); with a relay before 1.14
//                  it says that this is the main device's there
// Version: 0.1.2 - a chat with one person that is deleted is deleted on the owner's other devices too
//                  (LeaveConversation, TellOwnDevicesGone)
// Version: 0.1.1 - a linked device signs no entry of a group's list: it says so (MainDeviceOnly); the notices
//                  about a contact's devices
// Version: 0.1.0 (the code was DirectProvider.cpp's until its 0.2.0)
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectRoster.h"
#include "DirectShared.h"

#include "UltraNet/UltraNetUrl.h"

#include <algorithm>
#include <atomic>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

bool Contains(const std::vector<std::string>& ids, const std::string& id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

std::string Joined(const std::vector<std::string>& ids) {
    std::string out;
    for (const std::string& id : ids) out += (out.empty() ? "" : ",") + id;
    return out;
}

RosterState StateOf(const StoredRoster& roster) {
    RosterState state;
    state.seq = roster.seq;
    state.head = roster.head;
    state.owner = roster.owner;
    state.isPublic = roster.isPublic;
    state.members = roster.members;
    return state;
}

} // namespace

// ============================================================================
// THE RELAY'S RECORD OF A GROUP
// ============================================================================

void DirectProvider::ForgetGroup(const std::string& conversationId) {
    std::lock_guard<std::mutex> lock(mutex_);
    groupOwners_.erase(conversationId);
    publicGroups_.erase(conversationId);
    groupDescriptions_.erase(conversationId);
}

bool DirectProvider::HasSignedList(const std::string& conversationId) {
    StoredRoster roster;
    return store_.GetRoster(conversationId, roster) && roster.seq > 0;
}

bool DirectProvider::IsMemberOf(const std::string& conversationId, const std::string& userId) {
    UltraIMConversation conversation;
    return store_.GetConversation(conversationId, conversation) && Contains(conversation.memberIds, userId);
}

void DirectProvider::AnswerGroup(const RelayResponse& r, UltraIMConversationCallback onResult) {
    if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
    UpsertGroup(r.body, [onResult](const UltraIMConversation& conversation, bool) {
        onResult(UltraIMResult::Ok(), conversation);
    });
}

void DirectProvider::UpsertGroup(const JSONValue& group, GroupCallback onDone, bool trusted, bool wholeLog) {
    const auto done = [onDone](const UltraIMConversation& c, bool settled = true) { if (onDone) onDone(c, settled); };
    const std::string id = group["conversation"].GetString();
    if (!IsGroupId(id)) return done({});
    const std::string groupId = RelayGroupId(id);
    const bool removed = group["removed"].GetBoolean(false);
    const auto asHeld = [this, id, done](bool settled) {
        UltraIMConversation current;
        if (!store_.GetConversation(id, current)) return done({}, settled);
        FillGroupDetails(current);
        done(current, settled);
    };
    // The relay's pushes (the socket's thread) and its replies to our own
    // requests (UltraNet's request thread) arrive in no set order. From
    // relay 1.6 each record carries the group's revision, one more with
    // every change: one older than the newest we applied is dropped, and so
    // is a record at the revision of our removal from the group, which the
    // others' record of that same change would otherwise undo. A relay
    // before 1.6 sends none (0), and every record is applied as it comes.
    // The check and the write are one step under groupOrderMutex_, or two
    // records could both pass the check and the older be written last.
    std::unique_lock<std::mutex> order(groupOrderMutex_);
    const int64_t revision = group["revision"].GetInteger(0);
    if (revision > 0) {
        const auto newest = groupRevisions_.find(id);
        if (newest != groupRevisions_.end() &&
            (revision < newest->second.revision ||
             (revision == newest->second.revision && newest->second.removed && !removed))) {
            order.unlock();
            return asHeld(true);        // what we hold is newer: the caller is told that
        }
    }
    const auto noteRevision = [&]() {
        if (revision > 0) groupRevisions_[id] = {revision, removed};
    };
    if (removed) {
        noteRevision();
        store_.RemoveConversation(id);
        ForgetGroup(id);
        order.unlock();
        EmitRemoved(id);
        return done({});
    }

    std::vector<std::string> listed;            // by the relay
    for (const auto& m : group["members"].GetElements()) listed.push_back(m.GetString());
    UltraIMConversation before;
    const bool known = store_.GetConversation(id, before);
    StoredRoster roster;
    store_.GetRoster(id, roster);
    roster.conversationId = id;

    // ---- the signed log, from where we were -------------------------------------
    RosterState state = StateOf(roster);
    const int64_t logSeq = group["log_seq"].GetInteger(0);
    std::vector<RosterEntry> fresh;
    bool contradicted = false;
    for (const auto& json : group["log"].GetElements()) {
        const RosterEntry entry = RosterEntry::FromJson(json);
        if (entry.seq == roster.seq && roster.seq > 0 && entry.Hash(groupId) != roster.head) contradicted = true;
        if (entry.seq != state.seq + 1 || contradicted) continue;
        // The first list of an older group is written by someone we know to
        // be in it.
        if (entry.action == "adopt" && known && entry.actor != identity_.userId &&
            !Contains(before.memberIds, entry.actor))
            contradicted = true;
        std::string error;
        if (contradicted || !ApplyRosterEntry(groupId, entry, state, error)) {
            contradicted = true;
            continue;
        }
        fresh.push_back(entry);
    }
    if (!contradicted && state.seq < logSeq) {
        if (!wholeLog) {
            // More has happened than the record tells: the rest of the log,
            // and this again with it.
            order.unlock();
            ReadLog(id, roster.seq, [this, onDone, trusted, asHeld](bool ok, const JSONValue& whole) {
                if (ok) UpsertGroup(whole, onDone, trusted, true);
                else asHeld(false);
            });
            return;
        }
        contradicted = true;                    // the relay keeps part of it back
    }
    const bool isSigned = state.seq > 0;
    // The id of a group made with a list says so: without one, or with one
    // that never named us, it is no group of ours.
    if ((IsSignedGroupId(groupId) && !isSigned) || (isSigned && !known && !state.Has(identity_.userId))) {
        order.unlock();
        return done({});
    }

    // ---- who is in it -------------------------------------------------------------
    std::vector<std::string> members, unconfirmed;
    for (const std::string& m : listed) (!isSigned || state.Has(m) ? members : unconfirmed).push_back(m);
    const auto broughtBy = [&](const std::string& who) {
        std::string actor;
        for (const RosterEntry& e : fresh) {
            const bool brings = e.action == "add" || e.action == "join" || e.action == "create" || e.action == "adopt";
            if (brings && Contains(e.Subjects(), who)) actor = e.actor;
        }
        return actor;
    };
    const std::string owner = isSigned ? state.owner : group["owner"].GetString();
    const bool isPublic = isSigned ? state.isPublic : group["public"].GetBoolean(false);
    std::string inviter = broughtBy(identity_.userId);
    if (inviter.empty()) inviter = owner;

    std::vector<Notice> notices;
    const std::string at = (isSigned ? "s" + std::to_string(state.seq) : "r" + std::to_string(revision)) + "-";
    const auto say = [&](UltraIMNotice what, std::vector<std::string> people, const std::string& about) {
        notices.push_back({what, std::move(people), "n-" + at + std::to_string(static_cast<int>(what)) + "-" + about});
    };
    if (known && !before.memberIds.empty() && !isPublic) {
        for (const std::string& m : members) {
            if (Contains(before.memberIds, m)) continue;
            const std::string actor = broughtBy(m);
            if (actor.empty()) say(UltraIMNotice::MemberAppeared, {m}, m);
            else if (actor == m) say(UltraIMNotice::MemberJoined, {m}, m);
            else say(UltraIMNotice::MemberAdded, {actor, m}, m);
        }
        for (const std::string& m : before.memberIds) {
            if (Contains(members, m) || m == identity_.userId) continue;
            std::string actor = m;
            for (const RosterEntry& e : fresh)
                if (e.action == "remove" && e.subject == m) actor = e.actor;
            if (actor == m) say(UltraIMNotice::MemberLeft, {m}, m);
            else say(UltraIMNotice::MemberRemoved, {actor, m}, m);
        }
    } else if (!known && !isPublic && inviter != identity_.userId) {
        say(UltraIMNotice::MemberAdded, {inviter, identity_.userId}, identity_.userId);
    }
    for (const std::string& m : unconfirmed) {
        if (!Contains(roster.unconfirmed, m)) say(UltraIMNotice::MemberUnconfirmed, {m}, m);
    }
    if (contradicted) say(UltraIMNotice::MemberListConflict, {}, "list");

    // ---- written ---------------------------------------------------------------------
    noteRevision();
    if (isSigned) {
        roster.seq = state.seq;
        roster.head = state.head;
        roster.owner = state.owner;
        roster.isPublic = state.isPublic;
        roster.members = state.members;
        roster.unconfirmed = unconfirmed;
        store_.PutRoster(roster);
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        groupOwners_[id] = owner;
        if (isPublic) publicGroups_.insert(id);
        else publicGroups_.erase(id);
        groupDescriptions_[id] = group["description"].GetString();
    }
    UltraIMConversation conversation = before;
    conversation.conversationId = id;
    conversation.providerId = providerId_;
    conversation.title = group["title"].GetString();
    conversation.isGroup = true;
    conversation.memberIds = members;
    // Put into it by someone the owner has not let in: asked first.
    if (!known) conversation.isRequest = !trusted && inviter != identity_.userId && !IsAccepted(inviter);
    store_.UpsertConversation(conversation);
    store_.GetConversation(id, conversation);
    order.unlock();
    // What this record says wins over the re-read: with a relay before 1.6
    // nothing orders the records, and an older one applied after our write
    // would otherwise be read back - a rename's caller then told the old
    // title. (The store ends right either way: the relay pushes the new
    // state too, in order on the socket.)
    conversation.title = group["title"].GetString();
    conversation.isGroup = true;
    conversation.memberIds = members;
    FillGroupDetails(conversation);
    conversation.ownerId = owner;
    conversation.isPublic = isPublic;
    conversation.description = group["description"].GetString();
    // A member we have no key for yet: fetched, and the group told again
    // with their name once it is here.
    for (const auto& member : conversation.memberIds) {
        if (member == identity_.userId || !KeyOf(member).empty()) continue;
        FetchUser(member, [this, id](bool found) {
            if (found) EmitGroup(id);
        });
    }
    UltraIMEvent event;
    event.type = UltraIMEventType::ConversationUpdate;
    event.providerId = providerId_;
    event.conversationId = id;
    event.conversation = conversation;
    Emit(event);
    AddNotices(id, notices);
    // A group from before there were lists, which we know: written down.
    if (!isSigned && relaySignsGroups_ && (known || owner == identity_.userId) && !conversation.isRequest &&
        Contains(listed, identity_.userId))
        AdoptGroup(id, listed, owner, isPublic);
    done(conversation);
}

void DirectProvider::RefreshGroups() {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return;
    relay->Request("GET", "/v1/groups", nullptr, [this](const RelayResponse& r) {
        if (!r.Ok()) return;
        // The first time on this device they are the owner's groups (see
        // RefreshContactList); after that, one from a stranger asks.
        const bool first = store_.GetSetting("groups_read") != "1";
        for (const auto& g : r.body["groups"].GetElements()) UpsertGroup(g, nullptr, first);
        store_.SetSetting("groups_read", "1");
        Wake();
    });
}

void DirectProvider::RefreshGroup(const std::string& conversationId, std::function<void(bool answered)> onDone) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return onDone(false);
    relay->Request("GET", "/v1/groups/" + RelayGroupId(conversationId), nullptr,
                   [this, onDone](const RelayResponse& r) {
        if (r.status == 404) return onDone(true);       // no such group, or we are not in it
        if (!r.Ok()) return onDone(false);
        UpsertGroup(r.body, [onDone](const UltraIMConversation&, bool settled) { onDone(settled); });
    });
}

// ============================================================================
// THE SIGNED LIST
// ============================================================================

// The group's record with its whole log after entry `since`, page by page.
void DirectProvider::ReadLog(const std::string& conversationId, int64_t since,
                             std::function<void(bool ok, const JSONValue& group)> onDone,
                             std::shared_ptr<JSONValue> soFar) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return onDone(false, JSONValue());
    if (!soFar) soFar = std::make_shared<JSONValue>(JSONValue::MakeArray());
    relay->Request("GET", "/v1/groups/" + RelayGroupId(conversationId) + "/log?since=" + std::to_string(since), nullptr,
                   [this, conversationId, since, onDone, soFar](const RelayResponse& r) {
        if (!r.Ok()) return onDone(false, r.body);
        int64_t last = since;
        for (const auto& entry : r.body["entries"].GetElements()) {
            last = std::max(last, entry["seq"].GetInteger(0));
            soFar->Append(entry);
        }
        if (last > since && last < r.body["group"]["log_seq"].GetInteger(0))
            return ReadLog(conversationId, last, onDone, soFar);
        JSONValue group = r.body["group"];
        group.Set("log", *soFar);
        onDone(true, group);
    });
}

UltraIMResult DirectProvider::SignRosterEntry(const std::string& groupId, const RosterState& state,
                                              const std::string& action, const std::string& subject,
                                              const std::string& note, RosterEntry& out) {
    const UltraIMResult unsigned_ = UltraIMResult::Error(UltraIMResultCode::PluginError, "The change could not be signed");
    // The main device holds the ID's key and signs with it, as ever.
    if (!IsLinkedDevice())
        return MakeRosterEntry(identity_, groupId, state, action, subject, note, NowMs(), out) ? UltraIMResult::Ok()
                                                                                                : unsigned_;
    // A linked device signs with its own, and shows that it is the ID's.
    if (!relayTakesDeviceEntries_) return OlderRelayForGroups();
    return MakeRosterEntry(identity_.userId, identity_.signPublic, device_, OwnCert(), groupId, state, action, subject,
                           note, NowMs(), out)
               ? UltraIMResult::Ok()
               : unsigned_;
}

void DirectProvider::PostRosterEntry(const std::string& conversationId, const std::string& action,
                                     const std::string& subject, UltraIMConversationCallback onResult, int triesLeft) {
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay) return onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in"), {});
    const std::string groupId = RelayGroupId(conversationId);
    StoredRoster roster;
    store_.GetRoster(conversationId, roster);
    RosterEntry entry;
    const UltraIMResult signedEntry = SignRosterEntry(groupId, StateOf(roster), action, subject, std::string(), entry);
    if (!signedEntry) return onResult(signedEntry, {});
    JSONValue body = JSONValue::MakeObject();
    body.Set("entry", entry.ToJson());
    relay->Request("POST", "/v1/groups/" + groupId + "/log", &body,
                   [this, conversationId, action, subject, onResult, triesLeft](const RelayResponse& r) {
        // Somebody else's change came first: read, and signed again after it.
        if (r.status == 409 && triesLeft > 0) {
            RefreshGroup(conversationId, [this, conversationId, action, subject, onResult, triesLeft](bool) {
                PostRosterEntry(conversationId, action, subject, onResult, triesLeft - 1);
            });
            return;
        }
        AnswerGroup(r, onResult);
    });
}

void DirectProvider::AdoptGroup(const std::string& conversationId, const std::vector<std::string>& members,
                                const std::string& owner, bool isPublic) {
    std::shared_ptr<RelayClient> relay = Relay();
    // (A group from before the lists is written down by a main device: one
    // of its members has one, and the lists are older than linked devices.)
    if (IsLinkedDevice()) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!relay || !adopting_.insert(conversationId).second) return;
    }
    const std::string groupId = RelayGroupId(conversationId);
    RosterEntry entry;
    if (!MakeRosterEntry(identity_, groupId, RosterState(), "adopt", Joined(members),
                         owner + (isPublic ? ":public" : ":private"), NowMs(), entry))
        return;
    JSONValue body = JSONValue::MakeObject();
    body.Set("entry", entry.ToJson());
    relay->Request("POST", "/v1/groups/" + groupId + "/log", &body, [this, conversationId](const RelayResponse& r) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            adopting_.erase(conversationId);
        }
        // Refused: another member was faster, and the group comes to us with
        // their entry.
        if (r.Ok()) UpsertGroup(r.body);
    });
}

void DirectProvider::JoinSigned(const std::string& conversationId, UltraIMConversationCallback onResult, int triesLeft) {
    StoredRoster roster;
    store_.GetRoster(conversationId, roster);
    ReadLog(conversationId, roster.seq, [this, conversationId, roster, onResult, triesLeft](bool ok,
                                                                                            const JSONValue& group) {
        if (!ok) {
            // The relay's own "unknown_group" is an answer; an address it does
            // not have, a relay from before.
            if (group["error"].GetString() == "unknown_group")
                return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "The group is not public any more"), {});
            return JoinUnsigned(conversationId, onResult);
        }
        const std::string groupId = RelayGroupId(conversationId);
        RosterState state = StateOf(roster);
        bool holds = true;
        for (const auto& json : group["log"].GetElements()) {
            std::string error;
            holds = holds && ApplyRosterEntry(groupId, RosterEntry::FromJson(json), state, error);
        }
        if (!holds || state.seq < group["log_seq"].GetInteger(0))
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 "The group's member list was not signed by its members"), {});
        if (state.seq == 0) return JoinUnsigned(conversationId, onResult);
        StoredRoster now;
        now.conversationId = conversationId;
        now.seq = state.seq;
        now.head = state.head;
        now.owner = state.owner;
        now.isPublic = state.isPublic;
        now.members = state.members;
        store_.PutRoster(now);
        PostRosterEntry(conversationId, "join", identity_.userId,
                        [this, conversationId, onResult, triesLeft](const UltraIMResult& r,
                                                                    const UltraIMConversation& conversation) {
            if (!r && triesLeft > 0 && r.code == UltraIMResultCode::Unknown)
                return JoinSigned(conversationId, onResult, triesLeft - 1);
            if (r.code == UltraIMResultCode::PermissionDenied)
                return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                     "The group's owner took you out of this group"), {});
            onResult(r, conversation);
        }, 0);
    });
}

// Which list our messages are written to, sealed in them.
void DirectProvider::SetRosterOf(const std::string& conversationId, JSONValue& body) {
    StoredRoster roster;
    if (!store_.GetRoster(conversationId, roster) || roster.seq == 0) return;
    body.Set("rs", JSONValue(static_cast<int64_t>(roster.seq)));
    body.Set("rh", JSONValue(roster.head));
}

// A member who knows a later list than we do: read. One whose list is
// another at the same place, or later than any the relay has for us: said -
// the relay tells different members different things.
void DirectProvider::CheckRosterOf(const Envelope& envelope, const JSONValue& body) {
    const int64_t seq = body["rs"].GetInteger(0);
    const std::string head = body["rh"].GetString();
    const std::string conversationId = envelope.conversation;
    if (seq <= 0) return;
    const auto compare = [this, conversationId, seq, head]() {
        StoredRoster roster;
        store_.GetRoster(conversationId, roster);
        if (roster.seq > seq || (roster.seq == seq && roster.head == head)) return;
        AddNotices(conversationId, {{UltraIMNotice::MemberListConflict, {},
                                     "n-s" + std::to_string(std::max(seq, roster.seq)) + "-conflict"}});
    };
    StoredRoster roster;
    store_.GetRoster(conversationId, roster);
    if (roster.seq >= seq) return compare();
    RefreshGroup(conversationId, [compare](bool answered) { if (answered) compare(); });
}

// ============================================================================
// WHAT IS SAID IN THE CHAT
// ============================================================================

void DirectProvider::AddNotices(const std::string& conversationId, const std::vector<Notice>& notices) {
    if (notices.empty()) return;
    // Named by name: the ones we do not know yet are fetched first.
    std::set<std::string> unknown;
    for (const Notice& n : notices)
        for (const std::string& person : n.people)
            if (person != identity_.userId && KeyOf(person).empty()) unknown.insert(person);
    const auto write = [this, conversationId, notices]() {
        UltraIMConversation conversation;
        if (!store_.GetConversation(conversationId, conversation)) return;
        for (const Notice& n : notices) {
            UltraIMMessage m;
            m.providerId = providerId_;
            m.conversationId = conversationId;
            m.clientMessageId = n.id;
            m.messageId = n.id;
            m.senderId = n.people.empty() ? std::string() : n.people.front();
            m.type = UltraIMMessageType::SystemEvent;
            m.timestampMs = NowMs();
            m.deliveryStatus = UltraIMDeliveryStatus::Delivered;
            m.notice = n.what;
            for (const std::string& person : n.people) m.noticeNames.push_back(NameFor(person));
            const std::string first = m.noticeNames.empty() ? std::string() : m.noticeNames.front();
            const std::string second = m.noticeNames.size() < 2 ? std::string() : m.noticeNames[1];
            switch (n.what) {
                case UltraIMNotice::MemberAdded: m.text = first + " added " + second; break;
                case UltraIMNotice::MemberJoined: m.text = first + " joined the group"; break;
                case UltraIMNotice::MemberAppeared:
                    m.text = first + " is in the group now - the server does not say who added them";
                    break;
                case UltraIMNotice::MemberLeft: m.text = first + " left the group"; break;
                case UltraIMNotice::MemberRemoved: m.text = first + " removed " + second; break;
                case UltraIMNotice::MemberUnconfirmed:
                    m.text = "The server lists " + first + " in this group, but no member added them. They are not "
                             "sent your messages.";
                    break;
                case UltraIMNotice::MemberListConflict:
                    m.text = "The server's member list of this group is not the one its members signed. Your messages "
                             "go only to the members shown here.";
                    break;
                case UltraIMNotice::DeviceLinked: m.text = first + " linked a new device"; break;
                case UltraIMNotice::DeviceRemoved: m.text = first + " removed a device"; break;
                case UltraIMNotice::MainDeviceChanged: m.text = first + "'s main device changed"; break;
                case UltraIMNotice::DeviceListConflict:
                    m.text = "The list of " + first + "'s devices was rewritten, which only somebody with their "
                             "ChatCube ID's key can do. This ChatCube keeps to the list it knew.";
                    break;
                case UltraIMNotice::Other: break;
            }
            if (!store_.AddMessage(m)) continue;        // said before
            UltraIMEvent received;
            received.type = UltraIMEventType::MessageReceive;
            received.providerId = providerId_;
            received.conversationId = conversationId;
            received.message = m;
            Emit(received);
        }
    };
    if (unknown.empty()) return write();
    auto waiting = std::make_shared<std::atomic<int>>(static_cast<int>(unknown.size()));
    for (const std::string& person : unknown)
        FetchUser(person, [waiting, write](bool) { if (--*waiting == 0) write(); });
}

// ============================================================================
// MADE AND MANAGED
// ============================================================================

void DirectProvider::CreateGroup(const std::string& title, const std::vector<std::string>& memberIds,
                                 UltraIMConversationCallback onResult) {
    if (const UltraIMResult chats = MayChat(); !chats) return onResult(chats, {});
    std::shared_ptr<RelayClient> relay = Relay();
    if (state_ != UltraIMConnectionState::Connected) {
        onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in"), {});
        return;
    }
    if (!relay) {
        onResult(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                      "Groups need a relay server - this ChatCube uses the local network only"), {});
        return;
    }
    JSONValue body = JSONValue::MakeObject();
    body.Set("title", JSONValue(title));
    JSONValue members = JSONValue::MakeArray();
    for (const auto& m : memberIds) members.Append(JSONValue(m));
    body.Set("members", members);
    if (relaySignsGroups_) {
        // The first entry of its log: who is in it, signed by us, whose the
        // group's id proves it to be.
        std::vector<std::string> everyone = {identity_.userId};
        for (const auto& m : memberIds) {
            if (std::find(everyone.begin(), everyone.end(), m) == everyone.end()) everyone.push_back(m);
        }
        const std::string nonce = NewRosterNonce();
        const std::string groupId = SignedGroupId(identity_.userId, nonce);
        RosterEntry entry;
        const UltraIMResult signedEntry = nonce.empty()
            ? UltraIMResult::Error(UltraIMResultCode::PluginError, "The group could not be signed")
            : SignRosterEntry(groupId, RosterState(), "create", Joined(everyone), nonce, entry);
        if (!signedEntry) {
            onResult(signedEntry, {});
            return;
        }
        body.Set("group_id", JSONValue(groupId));
        body.Set("entry", entry.ToJson());
    }
    relay->Request("POST", "/v1/groups", &body, [this, onResult](const RelayResponse& r) {
        AnswerGroup(r, onResult);
    });
}

void DirectProvider::FillGroupDetails(UltraIMConversation& conversation) {
    if (!conversation.isGroup) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto found = groupOwners_.find(conversation.conversationId);
        if (found != groupOwners_.end()) conversation.ownerId = found->second;
        conversation.isPublic = publicGroups_.count(conversation.conversationId) > 0;
        const auto described = groupDescriptions_.find(conversation.conversationId);
        if (described != groupDescriptions_.end()) conversation.description = described->second;
    }
    for (const std::string& member : conversation.memberIds) {
        StoredContact contact;
        if (member == identity_.userId) {
            const std::string name = displayName_;
            if (!name.empty()) conversation.memberNames[member] = name;
        } else if (store_.GetContact(member, contact) && !contact.displayName.empty()) {
            conversation.memberNames[member] = contact.displayName;
        }
    }
}

void DirectProvider::EmitGroup(const std::string& conversationId) {
    UltraIMEvent event;
    event.type = UltraIMEventType::ConversationUpdate;
    event.providerId = providerId_;
    event.conversationId = conversationId;
    if (!store_.GetConversation(conversationId, event.conversation)) return;
    FillGroupDetails(event.conversation);
    Emit(event);
}

void DirectProvider::EmitRemoved(const std::string& conversationId) {
    UltraIMEvent event;
    event.type = UltraIMEventType::ConversationRemove;
    event.providerId = providerId_;
    event.conversationId = conversationId;
    Emit(event);
}

UltraIMResult DirectProvider::GroupRequestTarget(const std::string& conversationId,
                                                 std::shared_ptr<RelayClient>& relay, std::string& groupId) const {
    if (!IsGroupId(conversationId))
        return UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a group");
    if (state_ != UltraIMConnectionState::Connected)
        return UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in");
    relay = Relay();
    if (!relay)
        return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                    "Groups need a relay server - this ChatCube uses the local network only");
    groupId = RelayGroupId(conversationId);
    return UltraIMResult::Ok();
}

void DirectProvider::RenameGroup(const std::string& conversationId, const std::string& title,
                                 UltraIMConversationCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    JSONValue body = JSONValue::MakeObject();
    body.Set("title", JSONValue(title));
    relay->Request("PATCH", "/v1/groups/" + groupId, &body, [this, onResult](const RelayResponse& r) {
        // A relay before 1.3.0 has the group's address for GET alone.
        if (r.status == 405)
            return onResult(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                                 "This relay cannot rename groups yet - it needs ChatCube relay 1.3.0 "
                                                 "or later (its operator updates it)"), {});
        AnswerGroup(r, onResult);
    });
}

void DirectProvider::AddGroupMembers(const std::string& conversationId, const std::vector<std::string>& memberIds,
                                     UltraIMConversationCallback onResult) {
    if (const UltraIMResult chats = MayChat(); !chats) return onResult(chats, {});
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    std::vector<std::string> ids;
    for (const std::string& address : memberIds) {
        const std::string id = NormalizeUserId(address);
        if (id.empty())
            return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                                 address + " is not a ChatCube ID (32 hexadecimal characters)"), {});
        ids.push_back(id);
    }
    AddMembersFrom(relay, groupId, conversationId, ids, 0, onResult);
}

void DirectProvider::AddMembersFrom(std::shared_ptr<RelayClient> relay, std::string groupId,
                                    std::string conversationId, std::vector<std::string> ids, size_t index,
                                    UltraIMConversationCallback onResult) {
    if (index >= ids.size()) {
        UltraIMConversation conversation;
        store_.GetConversation(conversationId, conversation);
        FillGroupDetails(conversation);
        onResult(UltraIMResult::Ok(), conversation);
        return;
    }
    // The last member's reply is the group as it now is: reported as the
    // relay gave it, not read back from the store (see UpsertGroup).
    const auto next = [this, relay, groupId, conversationId, ids, index,
                       onResult](const UltraIMResult& r, const UltraIMConversation& conversation) {
        if (!r || index + 1 >= ids.size()) return onResult(r, conversation);
        AddMembersFrom(relay, groupId, conversationId, ids, index + 1, onResult);
    };
    if (HasSignedList(conversationId)) return PostRosterEntry(conversationId, "add", ids[index], next);
    JSONValue body = JSONValue::MakeObject();
    body.Set("user_id", JSONValue(ids[index]));
    relay->Request("POST", "/v1/groups/" + groupId + "/members", &body,
                   [this, next](const RelayResponse& r) { AnswerGroup(r, next); });
}

void DirectProvider::RemoveGroupMember(const std::string& conversationId, const std::string& memberId,
                                       UltraIMResultCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target);
    const std::string id = NormalizeUserId(memberId);
    if (id.empty())
        return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a ChatCube ID"));
    if (id == identity_.userId) return LeaveConversation(conversationId, onResult);
    if (HasSignedList(conversationId))
        return PostRosterEntry(conversationId, "remove", id,
                               [onResult](const UltraIMResult& r, const UltraIMConversation&) { onResult(r); });
    // The relay tells every member, this device too (group.update).
    relay->Request("DELETE", "/v1/groups/" + groupId + "/members/" + id, nullptr, [onResult](const RelayResponse& r) {
        onResult(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::Unknown));
    });
}

void DirectProvider::LeaveConversation(const std::string& conversationId, UltraIMResultCallback onResult) {
    if (!IsGroupId(conversationId)) {
        // A 1:1 conversation is its owner's alone: deleted here and on
        // their other devices, the contact kept (a new message from them
        // starts it again). A request is turned down with it: they may ask
        // again.
        UltraIMConversation was;
        store_.GetConversation(conversationId, was);
        if (!store_.RemoveConversation(conversationId))
            return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "No such conversation"));
        TellOwnDevicesGone(conversationId, was.lastMessageTimeMs);
        if (!IsAccepted(conversationId)) {
            store_.SetContactState(conversationId, ContactState::Known);
            if (std::shared_ptr<RelayClient> relay = Relay())
                relay->Request("DELETE", "/v1/contacts/" + conversationId, nullptr, [](const RelayResponse&) {});
        }
        EmitRemoved(conversationId);
        return onResult(UltraIMResult::Ok());
    }
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target);
    const auto left = [this, conversationId, onResult]() {
        store_.RemoveConversation(conversationId);
        ForgetGroup(conversationId);
        EmitRemoved(conversationId);
        onResult(UltraIMResult::Ok());
    };
    const auto leave = [this, relay, groupId, left, onResult]() {
        relay->Request("DELETE", "/v1/groups/" + groupId + "/members/" + identity_.userId, nullptr,
                       [left, onResult](const RelayResponse& r) {
            // Gone already (the last member left, or we were taken out) is gone.
            if (!r.Ok() && r.status != 404) return onResult(RelayError(r, UltraIMResultCode::Unknown));
            left();
        });
    };
    // Signed when the group's changes are, so that nobody can list us in it
    // again; leaving is ours in any case.
    if (!HasSignedList(conversationId)) return leave();
    PostRosterEntry(conversationId, "leave", identity_.userId,
                    [left, leave](const UltraIMResult& r, const UltraIMConversation&) { r ? left() : leave(); });
}

// ---- public groups -------------------------------------------------------------

namespace {
// A relay before 1.5 has no public groups: it does not know the address.
UltraIMResult NoPublicGroupsYet() {
    return UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                "This relay has no public groups yet - it needs ChatCube relay 1.5 or later "
                                "(its operator updates it)");
}
} // namespace

void DirectProvider::FetchPublicGroups(const std::string& query, UltraIMPublicGroupsCallback onResult) {
    if (state_ != UltraIMConnectionState::Connected)
        return onResult(UltraIMResult::Error(UltraIMResultCode::NotConnected, "Not signed in"), {});
    std::shared_ptr<RelayClient> relay = Relay();
    if (!relay)
        return onResult(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                             "Groups need a relay server - this ChatCube uses the local network only"),
                        {});
    relay->Request("GET", "/v1/public-groups?q=" + UltraNet_UrlEncode(query), nullptr,
                   [onResult](const RelayResponse& r) {
        if (r.status == 404 || r.status == 405) return onResult(NoPublicGroupsYet(), {});
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        std::vector<UltraIMPublicGroup> groups;
        for (const auto& g : r.body["groups"].GetElements()) {
            UltraIMPublicGroup group;
            group.conversationId = g["conversation"].GetString();
            if (!IsGroupId(group.conversationId)) continue;
            group.title = g["title"].GetString();
            group.description = g["description"].GetString();
            group.ownerId = g["owner"].GetString();
            group.memberCount = static_cast<int>(g["member_count"].GetInteger(0));
            group.joined = g["joined"].GetBoolean(false);
            groups.push_back(group);
        }
        onResult(UltraIMResult::Ok(), groups);
    });
}

void DirectProvider::JoinGroup(const std::string& conversationId, UltraIMConversationCallback onResult) {
    if (const UltraIMResult chats = MayChat(); !chats) return onResult(chats, {});
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    JoinSigned(conversationId, onResult, 3);
}

// Joins without a signature: a group from before there were logs, or a relay
// from before.
void DirectProvider::JoinUnsigned(const std::string& conversationId, UltraIMConversationCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    relay->Request("POST", "/v1/groups/" + groupId + "/join", nullptr,
                   [this, onResult](const RelayResponse& r) {
        if (r.status == 405) return onResult(NoPublicGroupsYet(), {});
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 "The group's owner took you out of this group"), {});
        if (r.status == 404)
            return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "The group is not public any more"), {});
        // The members' keys come with UpsertGroup (fetched when missing):
        // what we send there is sealed for each of them.
        AnswerGroup(r, onResult);
    });
}

void DirectProvider::SetGroupDescription(const std::string& conversationId, const std::string& description,
                                         UltraIMConversationCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    if (description.size() > 500)
        return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument,
                                             "A description holds at most 500 characters"), {});
    JSONValue body = JSONValue::MakeObject();
    body.Set("description", JSONValue(description));
    relay->Request("PATCH", "/v1/groups/" + groupId, &body, [this, onResult](const RelayResponse& r) {
        if (r.status == 405 || r.status == 422)
            return onResult(UltraIMResult::Error(UltraIMResultCode::CapabilityMissing,
                                                 "This relay keeps no group descriptions yet - it needs ChatCube "
                                                 "relay 1.5 or later (its operator updates it)"), {});
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 "Only the owner changes a public group's description"), {});
        AnswerGroup(r, onResult);
    });
}

void DirectProvider::BlockGroupMember(const std::string& conversationId, const std::string& memberId,
                                      UltraIMResultCallback onResult) {
    BlockMemberNow(conversationId, memberId, std::move(onResult), 3);
}

void DirectProvider::BlockMemberNow(const std::string& conversationId, const std::string& memberId,
                                    UltraIMResultCallback onResult, int triesLeft) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target);
    const std::string id = NormalizeUserId(memberId);
    if (id.empty()) return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a ChatCube ID"));
    // The relay takes them out and tells every member (group.update); the
    // members believe it by our signature.
    StoredRoster roster;
    JSONValue body = JSONValue::MakeObject();
    const bool isSigned = store_.GetRoster(conversationId, roster) && roster.seq > 0;
    UltraIMConversation conversation;
    store_.GetConversation(conversationId, conversation);
    const auto in = [&id](const std::vector<std::string>& ids) {
        return std::find(ids.begin(), ids.end(), id) != ids.end();
    };
    if (isSigned && (in(conversation.memberIds) || in(roster.unconfirmed))) {
        RosterEntry entry;
        const UltraIMResult signedEntry = SignRosterEntry(groupId, StateOf(roster), "remove", id, std::string(), entry);
        if (!signedEntry) return onResult(signedEntry);
        body.Set("entry", entry.ToJson());
    }
    relay->Request("PUT", "/v1/groups/" + groupId + "/blocked/" + id, isSigned ? &body : nullptr,
                   [this, conversationId, memberId, onResult, triesLeft](const RelayResponse& r) {
        if (RelayLacksIt(r)) return onResult(NoPublicGroupsYet());
        // The group changed meanwhile: signed again on what it is now.
        if (r.status == 409 && triesLeft > 0) {
            RefreshGroup(conversationId, [this, conversationId, memberId, onResult, triesLeft](bool) {
                BlockMemberNow(conversationId, memberId, onResult, triesLeft - 1);
            });
            return;
        }
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied, "Only the group's owner blocks"));
        onResult(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::Unknown));
    });
}

void DirectProvider::UnblockGroupMember(const std::string& conversationId, const std::string& memberId,
                                        UltraIMResultCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target);
    const std::string id = NormalizeUserId(memberId);
    if (id.empty()) return onResult(UltraIMResult::Error(UltraIMResultCode::InvalidArgument, "Not a ChatCube ID"));
    relay->Request("DELETE", "/v1/groups/" + groupId + "/blocked/" + id, nullptr, [onResult](const RelayResponse& r) {
        if (RelayLacksIt(r)) return onResult(NoPublicGroupsYet());
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied, "Only the group's owner unblocks"));
        onResult(r.Ok() ? UltraIMResult::Ok() : RelayError(r, UltraIMResultCode::Unknown));
    });
}

void DirectProvider::FetchBlockedMembers(const std::string& conversationId, UltraIMContactsCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    relay->Request("GET", "/v1/groups/" + groupId + "/blocked", nullptr, [this, onResult](const RelayResponse& r) {
        if (RelayLacksIt(r)) return onResult(NoPublicGroupsYet(), {});
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 "Only the group's owner sees whom it blocked"), {});
        if (!r.Ok()) return onResult(RelayError(r, UltraIMResultCode::Unknown), {});
        std::vector<UltraIMContact> list;
        for (const auto& u : r.body["blocked"].GetElements()) {
            UltraIMContact c;
            c.contactId = u["user_id"].GetString();
            c.providerId = providerId_;
            c.displayName = u["display_name"].GetString();
            list.push_back(c);
        }
        onResult(UltraIMResult::Ok(), list);
    });
}

void DirectProvider::SetGroupPublic(const std::string& conversationId, bool isPublic,
                                    UltraIMConversationCallback onResult) {
    std::shared_ptr<RelayClient> relay;
    std::string groupId;
    const UltraIMResult target = GroupRequestTarget(conversationId, relay, groupId);
    if (!target) return onResult(target, {});
    if (HasSignedList(conversationId))
        return PostRosterEntry(conversationId, isPublic ? "public" : "private", identity_.userId, onResult);
    JSONValue body = JSONValue::MakeObject();
    body.Set("public", JSONValue(isPublic));
    relay->Request("PUT", "/v1/groups/" + groupId + "/public", &body,
                   [this, onResult](const RelayResponse& r) {
        if (r.status == 405) return onResult(NoPublicGroupsYet(), {});
        if (r.status == 403)
            return onResult(UltraIMResult::Error(UltraIMResultCode::PermissionDenied,
                                                 "Only the group's owner makes it public or private"), {});
        AnswerGroup(r, onResult);
    });
}

} // namespace UltraIMDirect
