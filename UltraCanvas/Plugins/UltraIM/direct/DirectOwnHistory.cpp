// Plugins/UltraIM/direct/DirectOwnHistory.cpp
// ChatCube Direct - the history from one of the owner's devices to another
//
// A device that was linked has what was written since. What was written
// before is on the devices that were there, and one of them gives it to the
// new one:
//
//   new device                         a device that has the chats
//   history-request {what: "chats", from}       ->
//                                 <-   history {chats: [...], next}
//   history-request {what: "messages", chat,
//                    before, since, limit}      ->
//                                 <-   history {chat, messages: [...], next}
//   ... the next page, the next chat ...
//
// The device that wants it asks, a page at a time, and the other answers: so
// nothing is sent faster than it is taken, and what stops - a device turned
// off, a link gone - goes on with the next question. Where it stands is in
// the record (the settings "history/..."), so it survives a restart.
//
// Both go as sealed bodies, as everything between two devices does, but over
// the direct link between them and never through the relay's queue
// (SendOverLinkOnly): the relay never held the history, and this keeps it so.
// A device the owner had logged out is given nothing, and asked for nothing.
//
// What it does not prove is who wrote a message: the answers are the word of
// one of the owner's own devices (DirectHistory.h).
//
// The same questions bring a device that was away for longer than the relay
// keeps a message what it missed (CATCHING UP, below): a round of its own,
// begun by the device itself.
// Version: 0.2.0 - a large file's message says where the file is stored
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "DirectProvider.h"

#include "DirectHistory.h"
#include "DirectShared.h"

#include "UltraIM/UltraIMCore.h"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

constexpr int kChatsPerAnswer = 100;

// There are two rounds: the one the owner asked for - everything, or the
// last 30 days - and the one a device begins by itself for what it missed
// while it was away for longer than the relay keeps a message (catching
// up). Where each stands is in the record's settings, "<round>/<what>":
const char* const kAsked = "history";
const char* const kCatchUp = "catchup";
const char* const kScope = "scope";         // "recent", "all", "since" (catching up); "": nothing is wanted
const char* const kSince = "since";         // nothing of a place before this is wanted (0: everything)
const char* const kChats = "chats";         // the chats the other device has, in the order they are brought
const char* const kListed = "listed";       // "done": that list is whole; else where its next page begins
const char* const kNext = "next";           // how many chats of the list are done
const char* const kCount = "count";         // messages brought so far
const char* const kFrom = "from";           // the device it comes from
const char* const kFinished = "finished";   // "1": all that was asked for is here

std::string K(const std::string& round, const char* what) { return round + "/" + what; }

// A chat's next page begins before this place ("": at its newest message).
std::string AtKey(const std::string& round, const std::string& conversationId) {
    return round + "/at/" + conversationId;
}

// When this device was last connected to its relay (milliseconds).
const char* const kLastOnline = "last_online";
constexpr int64_t kRelayKeepsMs = 30LL * 24 * 60 * 60 * 1000;      // what a relay keeps that does not say
constexpr int64_t kDayMs = 24LL * 60 * 60 * 1000;

int64_t Number(const std::string& text) {
    return text.empty() ? 0 : std::strtoll(text.c_str(), nullptr, 10);
}

// The chats on the list: their ids, in order.
std::vector<std::string> ChatsOf(const std::string& text) {
    std::vector<std::string> out;
    UltraCanvas::JSONParseResult parsed;
    const JSONValue list = UltraCanvas::JSON::Parse(text, &parsed);
    if (!parsed.success || !list.IsArray()) return out;
    for (const auto& id : list.GetElements()) out.push_back(id.GetString());
    return out;
}

std::string ChatsText(const std::vector<std::string>& chats) {
    JSONValue list = JSONValue::MakeArray();
    for (const std::string& id : chats) list.Append(JSONValue(id));
    return UltraCanvas::JSON::Serialize(list);
}

} // namespace

// ============================================================================
// ASKED FOR, AND WHERE IT STANDS
// ============================================================================

void DirectProvider::RequestHistory(UltraIMHistoryScope scope, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!identity_.IsKnown() || !store_.IsOpen())
        return finish(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"));
    const std::string round = kAsked;
    if (scope == UltraIMHistoryScope::Nothing) {
        // Called off: nothing more is asked for, and what is here stays.
        store_.SetSetting(K(round, kScope), std::string());
        {
            std::lock_guard<std::mutex> lock(historyMutex_);
            if (historyAsk_.round == round) historyAsk_ = HistoryAsk();
        }
        historyWanted_ = -1;        // (what it missed while it was away is still wanted, if it was)
        SetHistoryWaiting(false);
        TellHistory();
        return finish(UltraIMResult::Ok());
    }
    if (GetOwnDevices().devices.size() < 2)
        return finish(UltraIMResult::Error(UltraIMResultCode::InvalidState,
                                           "This ChatCube ID is on no other device that could give its chats"));
    const int64_t since =
        scope == UltraIMHistoryScope::Recent ? std::max<int64_t>(1, NowMs() - timings_.historyRecentMs) : 0;
    const bool begun = !store_.GetSetting(K(round, kScope)).empty();
    const int64_t was = Number(store_.GetSetting(K(round, kSince)));
    if (!begun) {
        // From the start: whatever an earlier round left is forgotten.
        for (const std::string& chat : ChatsOf(store_.GetSetting(K(round, kChats)))) store_.SetSetting(AtKey(round, chat), std::string());
        store_.SetSetting(K(round, kChats), std::string());
        store_.SetSetting(K(round, kListed), std::string());
        store_.SetSetting(K(round, kNext), "0");
        store_.SetSetting(K(round, kCount), "0");
        store_.SetSetting(K(round, kSince), std::to_string(since));
    } else if (since < was) {
        // More than before - everything, after the last 30 days: the chats
        // that were done go on before where they stopped.
        const std::vector<std::string> chats = ChatsOf(store_.GetSetting(K(round, kChats)));
        const size_t done = static_cast<size_t>(std::max<int64_t>(0, Number(store_.GetSetting(K(round, kNext)))));
        for (size_t i = 0; i < chats.size() && i < done; ++i) store_.SetSetting(AtKey(round, chats[i]), std::to_string(was));
        store_.SetSetting(K(round, kNext), "0");
        store_.SetSetting(K(round, kSince), std::to_string(since));
    } else if (begun && store_.GetSetting(K(round, kFinished)) == "1") {
        return finish(UltraIMResult::Ok());         // it is all here
    }
    // (What is on its way is not made less: asked for the last days while
    // everything is coming, everything goes on coming.)
    store_.SetSetting(K(round, kScope), Number(store_.GetSetting(K(round, kSince))) == 0 ? "all" : "recent");
    store_.SetSetting(K(round, kFinished), std::string());
    historyWanted_ = 1;
    // (Asked for now, by the owner - who may just have turned the other
    // device on: a link is tried at once, not when the last try is forgotten.)
    TryOwnLinksAfresh();
    TellHistory();
    Wake();
    finish(UltraIMResult::Ok());
}

UltraIMHistoryState DirectProvider::GetHistoryState() const {
    UltraIMHistoryState state;
    if (!identity_.IsKnown() || !store_.IsOpen()) return state;
    state.supported = GetOwnDevices().devices.size() > 1;
    const std::string round = kAsked;
    const std::string scope = store_.GetSetting(K(round, kScope));
    state.catchingUp = !store_.GetSetting(K(kCatchUp, kScope)).empty();
    state.finished = !scope.empty() && store_.GetSetting(K(round, kFinished)) == "1";
    state.waiting = ((!scope.empty() && !state.finished) || state.catchingUp) && historyWaiting_;
    if (scope.empty()) return state;
    state.scope = scope == "all" ? UltraIMHistoryScope::Everything : UltraIMHistoryScope::Recent;
    state.deviceId = store_.GetSetting(K(round, kFrom));
    if (store_.GetSetting(K(round, kListed)) == "done")
        state.chatsTotal = static_cast<int>(ChatsOf(store_.GetSetting(K(round, kChats))).size());
    state.chatsDone = static_cast<int>(Number(store_.GetSetting(K(round, kNext))));
    state.messages = static_cast<int>(Number(store_.GetSetting(K(round, kCount))));
    return state;
}

void DirectProvider::SetHistoryWaiting(bool waiting) {
    if (historyWaiting_.exchange(waiting) != waiting) TellHistory();
}

void DirectProvider::TellHistory(const std::string& conversationId) {
    UltraIMEvent event;
    event.type = UltraIMEventType::HistoryChange;
    event.providerId = providerId_;
    event.conversationId = conversationId;
    Emit(event);
}

// ============================================================================
// CATCHING UP
// A message waits at the relay for a device that is away - for 30 days, as a
// rule (the relay says how long). A device that was away for longer has
// lost what was sent to it meanwhile: its owner's other devices have it, and
// are asked for it, by itself, as soon as one of them is there.
// ============================================================================

void DirectProvider::BeginCatchUp(int64_t since) {
    if (!identity_.IsKnown() || !store_.IsOpen() || GetOwnDevices().devices.size() < 2) return;
    const std::string round = kCatchUp;
    // (Away again before the last time was made up for: from the earlier of the two.)
    const int64_t was = Number(store_.GetSetting(K(round, kSince)));
    if (!store_.GetSetting(K(round, kScope)).empty() && was > 0) since = std::min(since, was);
    // Every chat, from its newest message down to then.
    for (const std::string& chat : ChatsOf(store_.GetSetting(K(round, kChats)))) store_.SetSetting(AtKey(round, chat), std::string());
    store_.SetSetting(K(round, kChats), std::string());
    store_.SetSetting(K(round, kListed), std::string());
    store_.SetSetting(K(round, kNext), "0");
    store_.SetSetting(K(round, kCount), "0");
    store_.SetSetting(K(round, kSince), std::to_string(std::max<int64_t>(1, since)));
    store_.SetSetting(K(round, kScope), "since");
    historyWanted_ = 1;
    TellHistory();
    Wake();
}

void DirectProvider::NoteOnline(int64_t nowMs, bool signedIn) {
    if (!store_.IsOpen()) return;
    if (signedIn) {
        // Away for longer than a message waits (less a day, to be on the safe side)?
        const int64_t last = Number(store_.GetSetting(kLastOnline));
        const int64_t keeps = relayKeepsMs_ > 0 ? relayKeepsMs_.load() : kRelayKeepsMs;
        const int64_t after = timings_.catchUpAfterMs > 0 ? timings_.catchUpAfterMs : std::max<int64_t>(kDayMs, keeps - kDayMs);
        if (last > 0 && nowMs - last > after) BeginCatchUp(last - timings_.catchUpMarginMs);
    } else if (nowMs - lastOnlineNotedMs_ < 5 * 60 * 1000) {
        return;             // (while it is connected: written down now and then)
    }
    lastOnlineNotedMs_ = nowMs;
    store_.SetSetting(kLastOnline, std::to_string(nowMs));
}

// ============================================================================
// THE DEVICE THAT WANTS IT
// ============================================================================

void DirectProvider::TendHistory(int64_t nowMs) {
    if (historyWanted_ == 0 || !identity_.IsKnown() || !store_.IsOpen()) return;
    // What the owner asked for first, then what this device missed.
    std::string round;
    if (!store_.GetSetting(K(kAsked, kScope)).empty() && store_.GetSetting(K(kAsked, kFinished)) != "1") round = kAsked;
    else if (!store_.GetSetting(K(kCatchUp, kScope)).empty()) round = kCatchUp;
    if (round.empty()) {
        historyWanted_ = 0;
        SetHistoryWaiting(false);
        return;
    }
    historyWanted_ = 1;
    // From which device: any other of the owner's, in the order they came -
    // the main one first, as a rule - and never one the owner had logged
    // out: what that would give is not the owner's word any more.
    std::vector<std::string> candidates;
    for (const ListedDevice& device : GetOwnDevices().devices) {
        if (!IsSkipped(identity_.userId, device.id)) candidates.push_back(device.id);
    }
    std::string source;
    for (const std::string& id : candidates) {
        if (links_.IsOpen(DeviceAddress(identity_.userId, id))) {
            source = id;
            break;
        }
    }
    if (source.empty()) {
        // No link with any of them: one is begun with the first there is
        // a way to - the next when that one did not answer. With none - they
        // are off, or out of reach - it waits, and says so.
        bool begun = false;
        for (const std::string& id : candidates) {
            if ((begun = LinkWithOwnDevice(DeviceAddress(identity_.userId, id), nowMs))) break;
        }
        SetHistoryWaiting(!begun);
        return;
    }
    SetHistoryWaiting(false);
    if (timings_.historyPauseMs > 0 && nowMs - historyAnsweredMs_ < timings_.historyPauseMs) return;
    const std::string address = DeviceAddress(identity_.userId, source);
    const std::string from = store_.GetSetting(K(round, kFrom));
    if (from != source) {
        // Another device than before. It lists its chats in its own order,
        // and need not have given a message the same place: the list is
        // asked for again, and the chat that was on its way from its newest
        // message. What is here already is not taken twice.
        if (!from.empty()) {
            if (store_.GetSetting(K(round, kListed)) != "done") {
                store_.SetSetting(K(round, kListed), std::string());
            } else {
                const std::vector<std::string> chats = ChatsOf(store_.GetSetting(K(round, kChats)));
                const size_t next = static_cast<size_t>(std::max<int64_t>(0, Number(store_.GetSetting(K(round, kNext)))));
                if (next < chats.size()) store_.SetSetting(AtKey(round, chats[next]), std::string());
            }
        }
        store_.SetSetting(K(round, kFrom), source);
        TellHistory();
    }
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (!historyAsk_.id.empty()) {
            // Its answer is on its way - or was lost, and it is asked again.
            if (historyAsk_.address == address && historyAsk_.round == round &&
                nowMs - historyAsk_.sentMs < timings_.historyAskMs)
                return;
            historyAsk_ = HistoryAsk();
        }
    }
    // What to ask for next: the list of chats first, then each chat on it.
    HistoryAsk ask;
    ask.id = UltraIM_NewClientMessageId();
    ask.round = round;
    ask.address = address;
    ask.sentMs = nowMs;
    JSONValue request = JSONValue::MakeObject();
    request.Set("type", JSONValue("history-request"));
    request.Set("id", JSONValue(ask.id));
    const std::string listed = store_.GetSetting(K(round, kListed));
    if (listed != "done") {
        ask.what = "chats";
        request.Set("from", JSONValue(std::max<int64_t>(0, Number(listed))));
    } else {
        const std::vector<std::string> chats = ChatsOf(store_.GetSetting(K(round, kChats)));
        const size_t next = static_cast<size_t>(std::max<int64_t>(0, Number(store_.GetSetting(K(round, kNext)))));
        if (next >= chats.size()) {
            // Every chat is done: all that was asked for is here - said of
            // what the owner asked for; what was missed is simply there.
            if (round == kAsked) {
                store_.SetSetting(K(round, kFinished), "1");
            } else {
                for (const std::string& chat : chats) store_.SetSetting(AtKey(round, chat), std::string());
                store_.SetSetting(K(round, kChats), std::string());
                store_.SetSetting(K(round, kScope), std::string());
            }
            historyWanted_ = -1;        // (the other round, if there is one)
            TellHistory();
            Wake();
            return;
        }
        ask.what = "messages";
        ask.chat = chats[next];
        request.Set("chat", JSONValue(ask.chat));
        request.Set("before", JSONValue(Number(store_.GetSetting(AtKey(round, ask.chat)))));
        request.Set("since", JSONValue(Number(store_.GetSetting(K(round, kSince)))));
        request.Set("limit", JSONValue(static_cast<int64_t>(timings_.historyPage)));
    }
    request.Set("what", JSONValue(ask.what));
    if (!SendOverLinkOnly(address, "h-" + ask.id, UltraCanvas::JSON::Serialize(request))) return;
    std::lock_guard<std::mutex> lock(historyMutex_);
    historyAsk_ = ask;
}

bool DirectProvider::SendOverLinkOnly(const std::string& address, const std::string& id, const std::string& body) {
    if (!links_.IsOpen(address)) return false;
    // Sealed for that device, in the session with it - as a copy is (Pump).
    std::set<std::string> ask;
    const Sealing how = SealingFor(address, NowMs(), ask);
    AskForPrekeys(ask);
    if (how != Sealing::Now) return false;
    OutboxEntry copy;
    copy.clientId = id;
    copy.conversation = kDirectConversation;
    copy.recipient = address;
    copy.body = body;
    copy.timestampMs = NowMs();
    Envelope envelope;
    if (!SealCopy(copy, envelope)) return false;
    UltraCanvas::JSONParseResult parsed;
    JSONValue frame = JSONValue::MakeObject();
    frame.Set("t", JSONValue("env"));
    frame.Set("env", UltraCanvas::JSON::Parse(envelope.ToJson(), &parsed));
    return links_.Send(address, UltraCanvas::JSON::Serialize(frame));
}

void DirectProvider::HandleHistoryAnswer(const Envelope& envelope, const JSONValue& body) {
    // The answer to what this device asked that device - and to nothing else.
    const std::string address = DeviceAddress(envelope.from, envelope.fromDevice);
    HistoryAsk asked;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (historyAsk_.id.empty() || historyAsk_.id != body["id"].GetString() || historyAsk_.address != address ||
            historyAsk_.what != body["what"].GetString())
            return;
        asked = historyAsk_;
        historyAsk_ = HistoryAsk();
    }
    const std::string& round = asked.round;
    const int64_t next = body["next"].GetInteger(0);
    if (asked.what == "chats") {
        std::vector<std::string> chats = ChatsOf(store_.GetSetting(K(round, kChats)));
        for (const auto& item : body["chats"].GetElements()) {
            UltraIMConversation chat;
            int messages = 0;
            if (!HistoryChatFromJson(item, chat, messages)) continue;
            if (std::find(chats.begin(), chats.end(), chat.conversationId) != chats.end()) continue;
            // A chat this device does not have yet: as that device has it.
            UltraIMConversation here;
            if (!store_.GetConversation(chat.conversationId, here)) {
                chat.providerId = providerId_;
                chat.lastMessageTimeMs = 0;         // (its messages bring their own)
                store_.UpsertConversation(chat);
                if (store_.GetConversation(chat.conversationId, here)) {
                    UltraIMEvent added;
                    added.type = UltraIMEventType::ConversationUpdate;
                    added.providerId = providerId_;
                    added.conversation = here;
                    Emit(added);
                }
            }
            chats.push_back(chat.conversationId);
        }
        store_.SetSetting(K(round, kChats), ChatsText(chats));
        // The list goes on after what was asked for, or it is whole.
        const int64_t on = HistoryListGoesOn(Number(store_.GetSetting(K(round, kListed))), next);
        store_.SetSetting(K(round, kListed), on > 0 ? std::to_string(on) : std::string("done"));
    } else {
        if (body["chat"].GetString() != asked.chat) return;
        std::vector<HistoryRecord> records;
        for (const auto& item : body["messages"].GetElements()) {
            HistoryRecord record;
            std::string preview;
            if (!HistoryRecordFromJson(item, asked.chat, identity_.userId, record, preview)) continue;
            record.message.providerId = providerId_;
            record.cloud.createdMs = NowMs();
            record.message.attachment.thumbnailPath =
                KeepHistoryPreview(record.message.senderId, record.message.attachment.remoteUrl, preview);
            records.push_back(std::move(record));
        }
        const int added = store_.ImportHistory(asked.chat, records);
        // The chat goes on before where this page ended - or it is done.
        const int64_t on = HistoryGoesOn(Number(store_.GetSetting(AtKey(round, asked.chat))), next);
        if (on > 0) {
            store_.SetSetting(AtKey(round, asked.chat), std::to_string(on));
        } else {
            const std::vector<std::string> chats = ChatsOf(store_.GetSetting(K(round, kChats)));
            const size_t done = static_cast<size_t>(std::max<int64_t>(0, Number(store_.GetSetting(K(round, kNext)))));
            if (done < chats.size() && chats[done] == asked.chat) store_.SetSetting(K(round, kNext), std::to_string(done + 1));
        }
        if (added > 0) {
            store_.SetSetting(K(round, kCount), std::to_string(Number(store_.GetSetting(K(round, kCount))) + added));
            UltraIMConversation now;
            if (store_.GetConversation(asked.chat, now)) {
                UltraIMEvent updated;
                updated.type = UltraIMEventType::ConversationUpdate;
                updated.providerId = providerId_;
                updated.conversation = now;
                Emit(updated);
            }
            TellHistory(asked.chat);
        }
    }
    historyAnsweredMs_ = NowMs();
    TellHistory();
    Wake();                 // the next question at once
}

// ============================================================================
// THE DEVICE THAT HAS IT
// ============================================================================

void DirectProvider::HandleHistoryRequest(const Envelope& envelope, const JSONValue& body) {
    // A device the owner had logged out is given nothing (one that was
    // taken off the list is not heard at all). The answer goes over the
    // direct link with the device that asked, or not at all.
    if (IsSkipped(identity_.userId, envelope.fromDevice)) return;
    const std::string id = body["id"].GetString();
    const std::string what = body["what"].GetString();
    if (id.empty() || id.size() > 64) return;
    JSONValue answer = JSONValue::MakeObject();
    answer.Set("type", JSONValue("history"));
    answer.Set("id", JSONValue(id));
    answer.Set("what", JSONValue(what));
    if (what == "chats") {
        // The newest chats first: they are the ones wanted first. Somebody
        // the owner has not let in is no chat yet (the main device passes
        // their words on, DirectPeople.cpp).
        const std::vector<UltraIMConversation> chats = store_.ListConversations();
        size_t at = static_cast<size_t>(std::max<int64_t>(0, body["from"].GetInteger(0)));
        JSONValue list = JSONValue::MakeArray();
        int count = 0;
        for (; at < chats.size() && count < kChatsPerAnswer; ++at) {
            if (chats[at].isRequest) continue;
            list.Append(HistoryChatToJson(chats[at], store_.CountMessages(chats[at].conversationId)));
            ++count;
        }
        answer.Set("chats", list);
        answer.Set("next", JSONValue(static_cast<int64_t>(at < chats.size() ? at : 0)));
    } else if (what == "messages") {
        const std::string chat = body["chat"].GetString();
        const int64_t before = body["before"].GetInteger(0);
        const int64_t since = std::max<int64_t>(0, body["since"].GetInteger(0));
        int64_t next = 0;
        std::vector<HistoryRecord> page = store_.HistoryPage(chat, before > 0 ? before : INT64_MAX, since,
                                                                   HistoryLimit(body["limit"].GetInteger(0)), next);
        // As many as one answer holds - it is one envelope on the link.
        std::vector<JSONValue> items;
        std::vector<int64_t> places;
        std::vector<size_t> sizes;
        for (HistoryRecord& record : page) {
            // (A large file's address goes along: it is fetched from its storage, not from here.)
            const UltraIMAttachment& file = record.message.attachment;
            if (file.remoteUrl.empty() || !cloudFiles_.WhereIs(record.message.senderId, file.remoteUrl, record.cloud))
                record.cloud = StoredCloudFile();
            items.push_back(HistoryRecordToJson(record, ReadHistoryPreview(record.message.attachment.thumbnailPath)));
            places.push_back(record.place);
            sizes.push_back(UltraCanvas::JSON::Serialize(items.back()).size());
        }
        const size_t taken = HistoryCut(places, sizes, kHistoryPageBytes);
        if (taken < page.size()) next = places[taken - 1];
        JSONValue list = JSONValue::MakeArray();
        for (size_t i = 0; i < taken; ++i) list.Append(items[i]);
        answer.Set("chat", JSONValue(chat));
        answer.Set("messages", list);
        answer.Set("next", JSONValue(next));
    } else {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (historyAnswerFilter_) historyAnswerFilter_(answer);
    }
    SendOverLinkOnly(DeviceAddress(envelope.from, envelope.fromDevice), "h-" + UltraIM_NewClientMessageId(),
                     UltraCanvas::JSON::Serialize(answer));
}

} // namespace UltraIMDirect
