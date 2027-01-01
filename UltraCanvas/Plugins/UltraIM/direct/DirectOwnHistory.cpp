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
// What was written since a device was linked is its own, and it is given it
// whenever it asks. What was written before is given unasked only by the main
// device to a device it linked a moment ago; otherwise the device that has
// the chats asks its owner first (WHO IS GIVEN HOW MUCH, below, and
// DirectHistory.h):
//
//   history-request {..., since, ask, waits}    ->
//                                 <-   history-wait {id, what, why: "approval"}
//   ... the owner answers there ...
//                                 <-   history-wait {why: "allowed" | "refused", ask}
//
// What it does not prove is who wrote a message: the answers are the word of
// one of the owner's own devices (DirectHistory.h).
//
// The same questions bring a device that was away for longer than the relay
// keeps a message what it missed (CATCHING UP, below): a round of its own,
// begun by the device itself.
// Version: 0.3.0 - who is given how much: what was written before a device was linked is given unasked only by
//                  the main device, to one it linked a moment ago - else the owner is asked first
//                  (MayGiveHistory, AnswerHistoryAsk, HandleHistoryWait; "history-wait")
// Version: 0.2.0 - a large file's message says where the file is stored
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "DirectProvider.h"

#include "DirectHistory.h"
#include "DirectShared.h"

#include "UltraIM/UltraIMCore.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <set>
#include <thread>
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
const char* const kWord = "ask";            // this device's word for what it began: a refusal holds for one such

std::string K(const std::string& round, const char* what) { return round + "/" + what; }

// On the device that has the chats: how far back the owner allowed that
// device to be given them (a place; "0": everything; "": not at all).
std::string GrantKey(const std::string& deviceId) { return "history-grant/" + deviceId; }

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
            if (historyApprovalRound_ == round) {
                historyWaitsOn_.clear();
                historyApprovalFrom_.clear();
            }
            historyRefusedBy_.clear();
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
    // (As one step: an answer that is just being taken in writes down where
    // the round it was asked for stands before this, or not at all.)
    std::unique_lock<std::mutex> place(historyPlaceMutex_);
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
        // (And the list of chats is asked for again: a device that was not
        // allowed everything was shown only the chats of what it asked for.)
        store_.SetSetting(K(round, kListed), std::string());
    } else if (begun && store_.GetSetting(K(round, kFinished)) == "1") {
        place.unlock();
        return finish(UltraIMResult::Ok());         // it is all here
    }
    // (What is on its way is not made less: asked for the last days while
    // everything is coming, everything goes on coming.)
    store_.SetSetting(K(round, kScope), Number(store_.GetSetting(K(round, kSince))) == 0 ? "all" : "recent");
    store_.SetSetting(K(round, kFinished), std::string());
    // Asked by the owner, now: under a new word - a no that was said to an
    // earlier one on another device does not hold for this, and an answer to
    // what was asked before does not say how far this has got.
    store_.SetSetting(K(round, kWord), UltraIM_NewClientMessageId());
    place.unlock();
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        historyRefusedBy_.clear();
        if (historyApprovalRound_ == round) {
            historyWaitsOn_.clear();
            historyApprovalFrom_.clear();
        }
    }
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
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        // The device that was asked waits for its owner's word - or had it: no.
        const bool wanted = (!scope.empty() && !state.finished) || state.catchingUp;
        state.awaitsApproval = wanted && !historyWaitsOn_.empty();
        state.refused = !historyRefusedBy_.empty();
        state.approvalDeviceId = state.refused ? historyRefusedBy_
                                 : !state.awaitsApproval ? std::string()
                                 : !historyApprovalFrom_.empty() ? historyApprovalFrom_ : historyWaitsOn_.begin()->first;
        // Who asks this device, and waits for the owner's word here.
        for (const HistoryPending& pending : historyPending_) {
            UltraIMHistoryAsk ask;
            ask.deviceId = pending.deviceId;
            ask.sinceMs = pending.since;
            ask.askedMs = pending.askedMs;
            state.asks.push_back(ask);
        }
    }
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
    std::unique_lock<std::mutex> place(historyPlaceMutex_);
    // (Away again before the last time was made up for: from the earlier of the two.)
    const int64_t was = Number(store_.GetSetting(K(round, kSince)));
    if (!store_.GetSetting(K(round, kScope)).empty() && was > 0) since = std::min(since, was);
    // Nothing of before this device was linked: that was never sent to it,
    // and is not what it missed (the other device would ask its owner first).
    since = std::max(since, OwnLinkedMs());
    store_.SetSetting(K(round, kWord), UltraIM_NewClientMessageId());
    // Every chat, from its newest message down to then.
    for (const std::string& chat : ChatsOf(store_.GetSetting(K(round, kChats)))) store_.SetSetting(AtKey(round, chat), std::string());
    store_.SetSetting(K(round, kChats), std::string());
    store_.SetSetting(K(round, kListed), std::string());
    store_.SetSetting(K(round, kNext), "0");
    store_.SetSetting(K(round, kCount), "0");
    store_.SetSetting(K(round, kSince), std::to_string(std::max<int64_t>(1, since)));
    store_.SetSetting(K(round, kScope), "since");
    place.unlock();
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
    if (historyWanted_ == 0 || !identitySettled_ || !store_.IsOpen()) return;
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
    // From which device: any other of the owner's - the main one first, then
    // in the order they came - and never one the owner had logged out: what
    // that would give is not the owner's word any more.
    std::vector<std::string> candidates;
    const DeviceListState own = GetOwnDevices();
    for (const ListedDevice& device : own.devices) {
        if (IsSkipped(identity_.userId, device.id)) continue;
        if (device.id == own.mainDevice) candidates.insert(candidates.begin(), device.id);
        else candidates.push_back(device.id);
    }
    // The main device is asked first, where there is a way to it: it gives a
    // device it linked a moment ago unasked what another would ask the owner
    // about. So what the owner asked for starts with a link to it - once,
    // and for as long as that takes to open or to fail.
    const std::string word = store_.GetSetting(K(round, kWord));
    if (round == kAsked && !own.mainDevice.empty() && own.mainDevice != GetDeviceId() &&
        !candidates.empty() && candidates.front() == own.mainDevice && store_.GetSetting(K(round, kFrom)).empty()) {
        bool first = false;
        {
            std::lock_guard<std::mutex> lock(historyMutex_);
            first = historyMainFirst_ != word;
        }
        if (first) {
            const std::string address = DeviceAddress(identity_.userId, own.mainDevice);
            if (!links_.IsOpen(address) && LinkWithOwnDevice(address, nowMs)) {
                SetHistoryWaiting(false);
                return;
            }
            std::lock_guard<std::mutex> lock(historyMutex_);
            historyMainFirst_ = word;
        }
    }
    // (A device that asks its owner first is asked again now and then, and
    // not meanwhile: the others are tried - the main device, which linked
    // this one, may give it unasked, and one the owner allowed it on does.)
    std::string source;
    bool asksItsOwner = false, waitsNoMore = false, waitsOnSome = false;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (historyApprovalRound_ != round && !historyWaitsOn_.empty()) {
            historyWaitsOn_.clear();
            historyApprovalFrom_.clear();
            waitsNoMore = true;
        }
        // (One there is no link with any more is not waited on.)
        for (auto it = historyWaitsOn_.begin(); it != historyWaitsOn_.end();) {
            if (links_.IsOpen(DeviceAddress(identity_.userId, it->first))) {
                ++it;
                continue;
            }
            if (historyApprovalFrom_ == it->first) historyApprovalFrom_.clear();
            it = historyWaitsOn_.erase(it);
            waitsNoMore = true;
        }
        for (const std::string& id : candidates) {
            if (!links_.IsOpen(DeviceAddress(identity_.userId, id))) continue;
            const auto waits = historyWaitsOn_.find(id);
            if (waits != historyWaitsOn_.end() && nowMs - waits->second < timings_.historyApprovalAskMs) {
                asksItsOwner = true;
                continue;
            }
            source = id;
            break;
        }
        if (historyApprovalFrom_.empty() && !historyWaitsOn_.empty()) historyApprovalFrom_ = historyWaitsOn_.begin()->first;
        waitsOnSome = !historyWaitsOn_.empty();
    }
    if (waitsNoMore) TellHistory();
    if (source.empty() || waitsOnSome) {
        // No link with any of them - or with such as ask their owner: one
        // is begun with the first of the others there is a way to - the next
        // when that one did not answer. With none - they are off, or out of
        // reach - it waits, and says so.
        bool begun = false;
        for (const std::string& id : candidates) {
            const std::string address = DeviceAddress(identity_.userId, id);
            if (links_.IsOpen(address)) continue;
            if ((begun = LinkWithOwnDevice(address, nowMs))) break;
        }
        if (source.empty()) {
            SetHistoryWaiting(!begun && !asksItsOwner);
            return;
        }
    }
    SetHistoryWaiting(false);
    if (timings_.historyPauseMs > 0 && nowMs - historyAnsweredMs_ < timings_.historyPauseMs) return;
    const std::string address = DeviceAddress(identity_.userId, source);
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        // An answer is just being taken in: where its chat goes on is not
        // written down yet. Asked now, the same page would come twice - and
        // the second, which does not get on, would end the chat there, with
        // everything before it missing. The answer wakes this again.
        if (historyTaking_) return;
        if (!historyAsk_.id.empty()) {
            // Its answer is on its way - or was lost, and it is asked again.
            if (historyAsk_.address == address && historyAsk_.round == round &&
                nowMs - historyAsk_.sentMs < timings_.historyAskMs)
                return;
            historyAsk_ = HistoryAsk();
        }
        // (Asked again, a device that asks its owner: when it does not
        // answer either, not before the next time.)
        const auto waits = historyWaitsOn_.find(source);
        if (waits != historyWaitsOn_.end()) waits->second = nowMs;
    }
    // (From here on no answer is taken in until the next question is out.)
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
    // What to ask for next: the list of chats first, then each chat on it.
    HistoryAsk ask;
    ask.id = UltraIM_NewClientMessageId();
    ask.round = round;
    ask.address = address;
    ask.word = word;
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
            std::unique_lock<std::mutex> place(historyPlaceMutex_);
            if (store_.GetSetting(K(round, kWord)) != word) return;     // (more is wanted, just now)
            if (round == kAsked) {
                store_.SetSetting(K(round, kFinished), "1");
            } else {
                for (const std::string& chat : chats) store_.SetSetting(AtKey(round, chat), std::string());
                store_.SetSetting(K(round, kChats), std::string());
                store_.SetSetting(K(round, kScope), std::string());
            }
            place.unlock();
            historyWanted_ = -1;        // (the other round, if there is one)
            TellHistory();
            Wake();
            return;
        }
        ask.what = "messages";
        ask.chat = chats[next];
        request.Set("chat", JSONValue(ask.chat));
        ask.before = Number(store_.GetSetting(AtKey(round, ask.chat)));
        request.Set("before", JSONValue(ask.before));
        request.Set("since", JSONValue(Number(store_.GetSetting(K(round, kSince)))));
        request.Set("limit", JSONValue(static_cast<int64_t>(timings_.historyPage)));
    }
    request.Set("what", JSONValue(ask.what));
    // How far back this round reaches, its word, and that an answer which
    // says "not now" is understood (HandleHistoryWait).
    request.Set("since", JSONValue(Number(store_.GetSetting(K(round, kSince)))));
    request.Set("ask", JSONValue(word));
    request.Set("waits", JSONValue(true));
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (historyRequestFilter_) historyRequestFilter_(request);
    }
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
        historyTaking_ = true;              // (no next question before this is written down: TendHistory)
        historyWaitsOn_.clear();            // (it gives: nobody's word is waited for)
        historyApprovalFrom_.clear();
    }
    struct Taken {
        DirectProvider& provider;
        bool next = false;
        ~Taken() {
            {
                std::lock_guard<std::mutex> lock(provider.historyMutex_);
                provider.historyTaking_ = false;
            }
            if (next) provider.Wake();      // the next question at once
        }
    } taken{*this};
    if (timings_.historyTakeMs > 0) {
        // (Tests: the disk is slow, and something else wakes the worker meanwhile.)
        Wake();
        std::this_thread::sleep_for(std::chrono::milliseconds(timings_.historyTakeMs));
    }
    const std::string& round = asked.round;
    const int64_t next = body["next"].GetInteger(0);
    // Where the round stands is written down for what was asked, and only
    // while that is what is wanted (historyPlaceMutex_). Everything may be
    // wanted since, and this be the answer to the last days: a chat that has
    // no more of those has more of everything. It is asked again, then.
    const auto stillAsked = [&]() { return store_.GetSetting(K(round, kWord)) == asked.word; };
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
        std::lock_guard<std::mutex> place(historyPlaceMutex_);
        if (stillAsked()) {
            store_.SetSetting(K(round, kChats), ChatsText(chats));
            // The list goes on after what was asked for, or it is whole.
            const int64_t on = HistoryListGoesOn(Number(store_.GetSetting(K(round, kListed))), next);
            store_.SetSetting(K(round, kListed), on > 0 ? std::to_string(on) : std::string("done"));
        }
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
        const int64_t on = HistoryGoesOn(asked.before, next);
        std::unique_lock<std::mutex> place(historyPlaceMutex_);
        if (!stillAsked()) {
            // (Its messages are kept - they are wanted either way.)
        } else if (on > 0) {
            store_.SetSetting(AtKey(round, asked.chat), std::to_string(on));
        } else {
            const std::vector<std::string> chats = ChatsOf(store_.GetSetting(K(round, kChats)));
            const size_t done = static_cast<size_t>(std::max<int64_t>(0, Number(store_.GetSetting(K(round, kNext)))));
            if (done < chats.size() && chats[done] == asked.chat) store_.SetSetting(K(round, kNext), std::to_string(done + 1));
        }
        place.unlock();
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
    taken.next = true;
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
    if (id.empty() || id.size() > 64 || (what != "chats" && what != "messages")) return;
    // How far back it asks (a device from before this said so of a chat's
    // messages only: of the list, everything) - and whether it is given
    // that: unasked, by the owner's word, or not now.
    const int64_t reach = std::max<int64_t>(0, body["since"].GetInteger(0));
    bool allowed = false;
    if (!MayGiveHistory(envelope, body, reach, allowed)) return;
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
            // A device that is given what was written since it was linked,
            // and no more, is shown the chats of that - not which others
            // there were before.
            if (!allowed) {
                int64_t more = 0;
                if (store_.HistoryPage(chats[at].conversationId, INT64_MAX, reach, 1, more).empty()) continue;
            }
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
    }
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (historyAnswerFilter_) historyAnswerFilter_(answer);
    }
    SendOverLinkOnly(DeviceAddress(envelope.from, envelope.fromDevice), "h-" + UltraIM_NewClientMessageId(),
                     UltraCanvas::JSON::Serialize(answer));
}

// ============================================================================
// WHO IS GIVEN HOW MUCH
// The rule is DirectHistory.h's (HistoryGivingFor). Here: what this device
// knows of the device that asks, the owner's word kept, and the question
// that waits for it.
// ============================================================================

HistoryAsker DirectProvider::HistoryAskerOf(const std::string& deviceId, int64_t since) const {
    HistoryAsker asker;
    asker.since = since;
    {
        // Since when it is on the list - from the entry it came with, not
        // from a later one that made it the main device.
        std::lock_guard<std::mutex> lock(devicesMutex_);
        bool there = false;
        for (const DeviceEntry& entry : ownEntries_) {
            if (entry.device != deviceId) continue;
            if (entry.action == "add" || entry.action == "main") {
                if (there) continue;
                there = true;
                asker.linkedMs = entry.atMs;
                asker.added = entry.action == "add";
            } else if (entry.action == "remove" || entry.action == "leave") {
                there = false;
                asker.linkedMs = 0;
                asker.added = false;
            }
        }
    }
    const std::string kept = store_.GetSetting(GrantKey(deviceId));
    if (!kept.empty()) asker.allowed = std::max<int64_t>(0, Number(kept));
    return asker;
}

int64_t DirectProvider::OwnLinkedMs() const { return HistoryAskerOf(GetDeviceId(), 0).linkedMs; }

bool DirectProvider::MayGiveHistory(const Envelope& envelope, const JSONValue& body, int64_t since, bool& allowed) {
    const std::string& device = envelope.fromDevice;
    const HistoryAsker asker = HistoryAskerOf(device, since);
    allowed = asker.allowed >= 0 && since >= asker.allowed;
    // (The main device: the one that holds the ID's key and links the others.)
    const bool main = !IsLinkedDevice() && GetOwnDevices().mainDevice == GetDeviceId();
    switch (HistoryGivingFor(asker, main, NowMs(), timings_.historyAllowMs)) {
        case HistoryGiving::Give:
            return true;
        case HistoryGiving::GiveAndAllow:
            store_.SetSetting(GrantKey(device), std::to_string(since));
            allowed = true;
            return true;
        case HistoryGiving::Ask:
            break;
    }
    // Not unasked. The owner said no to this already - or is asked, once
    // for what that device began (its word for it), and it waits.
    std::string word = body["ask"].GetString();
    if (word.size() > 64) word.clear();
    std::string why = "approval";
    bool news = false;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        const auto refusal = historyRefused_.find(device);
        if (refusal != historyRefused_.end()) {
            const bool holds = refusal->second.untilMs > 0 ? NowMs() < refusal->second.untilMs
                                                            : refusal->second.ask == word;
            if (holds) why = "refused";
            else historyRefused_.erase(refusal);
        }
        if (why != "refused") {
            const auto pending = std::find_if(historyPending_.begin(), historyPending_.end(),
                                              [&](const HistoryPending& p) { return p.deviceId == device; });
            if (pending == historyPending_.end()) {
                HistoryPending asks;
                asks.deviceId = device;
                asks.ask = word;
                asks.since = since;
                asks.askedMs = asks.seenMs = NowMs();
                historyPending_.push_back(asks);
                news = true;
            } else {
                news = pending->ask != word || pending->since != since;
                pending->ask = word;
                pending->since = since;
                pending->seenMs = NowMs();
            }
        }
    }
    if (news) TellHistory();
    // (A device from before this would take the answer for an empty page:
    // it is told nothing, and asks again.)
    if (body["waits"].GetBoolean(false))
        SendHistoryWait(DeviceAddress(envelope.from, device), body["id"].GetString(), body["what"].GetString(), why, word);
    return false;
}

void DirectProvider::SendHistoryWait(const std::string& address, const std::string& id, const std::string& what,
                                     const std::string& why, const std::string& ask) {
    JSONValue wait = JSONValue::MakeObject();
    wait.Set("type", JSONValue("history-wait"));
    wait.Set("id", JSONValue(id));
    wait.Set("what", JSONValue(what));
    wait.Set("why", JSONValue(why));
    wait.Set("ask", JSONValue(ask));
    SendOverLinkOnly(address, "h-" + UltraIM_NewClientMessageId(), UltraCanvas::JSON::Serialize(wait));
}

void DirectProvider::AnswerHistoryAsk(const std::string& deviceId, bool allow, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!identity_.IsKnown() || !store_.IsOpen())
        return finish(UltraIMResult::Error(UltraIMResultCode::NotAuthenticated, "Not signed in"));
    HistoryPending pending;
    bool asks = false;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        const auto it = std::find_if(historyPending_.begin(), historyPending_.end(),
                                     [&](const HistoryPending& p) { return p.deviceId == deviceId; });
        if (it != historyPending_.end()) {
            pending = *it;
            asks = true;
            historyPending_.erase(it);
            if (allow) {
                historyRefused_.erase(deviceId);
            } else {
                // No: for what that device began - or, for one that has no
                // word for it and cannot be told, for a while.
                HistoryRefusal refusal;
                refusal.ask = pending.ask;
                refusal.untilMs = pending.ask.empty() ? NowMs() + timings_.historyRefusedMs : 0;
                historyRefused_[deviceId] = refusal;
            }
        }
    }
    if (!asks || !GetOwnDevices().Has(deviceId) || IsSkipped(identity_.userId, deviceId))
        return finish(UltraIMResult::Error(UltraIMResultCode::NotFound, "That device does not ask for your chats"));
    if (allow) {
        // As far back as it asked - or further, when the owner had allowed that before.
        const std::string kept = store_.GetSetting(GrantKey(deviceId));
        const int64_t reach = kept.empty() ? pending.since : std::min(std::max<int64_t>(0, Number(kept)), pending.since);
        store_.SetSetting(GrantKey(deviceId), std::to_string(reach));
    }
    TellHistory();
    // Told at once, when the link with it stands: it asks again, or stops.
    SendHistoryWait(DeviceAddress(identity_.userId, deviceId), std::string(), std::string(),
                    allow ? "allowed" : "refused", pending.ask);
    finish(UltraIMResult::Ok());
}

void DirectProvider::TendHistoryAsks(int64_t nowMs) {
    // A device that waits asks again every historyApprovalAskMs (one from
    // before this, every historyAskMs): three times unasked, it is gone.
    const int64_t patience = 3 * std::max(timings_.historyApprovalAskMs, timings_.historyAskMs) + 5000;
    bool dropped = false;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (historyPending_.empty()) return;
        for (auto it = historyPending_.begin(); it != historyPending_.end();) {
            if (nowMs - it->seenMs > patience) {
                it = historyPending_.erase(it);
                dropped = true;
            } else {
                ++it;
            }
        }
    }
    if (dropped) TellHistory();
}

void DirectProvider::ForgetHistoryGrant(const std::string& deviceId) {
    if (!store_.IsOpen()) return;
    if (!store_.GetSetting(GrantKey(deviceId)).empty()) store_.SetSetting(GrantKey(deviceId), std::string());
    bool asked = false;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        const auto it = std::find_if(historyPending_.begin(), historyPending_.end(),
                                     [&](const HistoryPending& p) { return p.deviceId == deviceId; });
        if (it != historyPending_.end()) {
            historyPending_.erase(it);
            asked = true;
        }
        historyRefused_.erase(deviceId);
    }
    if (asked) TellHistory();
}

// ============================================================================
// THE DEVICE THAT WAITS FOR THE OWNER'S WORD ON ANOTHER
// ============================================================================

void DirectProvider::HandleHistoryWait(const Envelope& envelope, const JSONValue& body) {
    const std::string address = DeviceAddress(envelope.from, envelope.fromDevice);
    const std::string why = body["why"].GetString();
    std::string round;
    {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (!historyAsk_.id.empty() && historyAsk_.id == body["id"].GetString() && historyAsk_.address == address) {
            // The answer to what this device asked that device.
            round = historyAsk_.round;
            historyAsk_ = HistoryAsk();
        } else if (historyWaitsOn_.count(envelope.fromDevice) != 0 && !body["ask"].GetString().empty() &&
                   store_.GetSetting(K(historyApprovalRound_, kWord)) == body["ask"].GetString()) {
            // Its owner's word, as soon as it was given: from a device
            // this one waits on, for what this one began.
            round = historyApprovalRound_;
        }
    }
    if (round.empty() || store_.GetSetting(K(round, kScope)).empty()) return;
    if (why == "approval") {
        std::lock_guard<std::mutex> lock(historyMutex_);
        if (historyApprovalRound_ != round) historyWaitsOn_.clear();
        historyWaitsOn_[envelope.fromDevice] = NowMs();
        historyApprovalFrom_ = envelope.fromDevice;
        historyApprovalRound_ = round;
    } else if (why == "allowed") {
        // (Asked at once: it is not waited on any more.)
        std::lock_guard<std::mutex> lock(historyMutex_);
        historyWaitsOn_.erase(envelope.fromDevice);
        if (historyApprovalFrom_ == envelope.fromDevice) historyApprovalFrom_.clear();
    } else if (why == "refused") {
        // No: nothing more is asked for, and what is here stays.
        store_.SetSetting(K(round, kScope), std::string());
        if (round == kCatchUp) {
            for (const std::string& chat : ChatsOf(store_.GetSetting(K(round, kChats)))) store_.SetSetting(AtKey(round, chat), std::string());
            store_.SetSetting(K(round, kChats), std::string());
        }
        std::lock_guard<std::mutex> lock(historyMutex_);
        historyWaitsOn_.clear();
        historyApprovalFrom_.clear();
        if (round == kAsked) historyRefusedBy_ = envelope.fromDevice;
    } else {
        return;
    }
    historyWanted_ = -1;        // (looked at anew: asked again at once, or the other round)
    TellHistory();
    Wake();
}

} // namespace UltraIMDirect
