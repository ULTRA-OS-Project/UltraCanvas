// Plugins/UltraIM/direct/DirectSessions.cpp
// ChatCube Direct - which session a message goes out in, and what is kept
// Version: 0.2.1 - ForgetPeer
// Version: 0.2.0 - sessions between devices, by the other device's address
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework

#include "DirectSessions.h"

#include <algorithm>
#include <utility>

namespace UltraIMDirect {

namespace {

constexpr int64_t kDayMs = 24ll * 3600 * 1000;
// A session begun a moment ago is given time to be answered before the next.
constexpr int64_t kAnewGapMs = 60 * 1000;
constexpr int64_t kAnewUnansweredMs = 10 * 60 * 1000;

bool BundleFrom(const std::string& json, PrekeyBundle& out) {
    if (json.empty()) return false;
    UltraCanvas::JSONParseResult parsed;
    const UltraCanvas::JSONValue o = UltraCanvas::JSON::Parse(json, &parsed);
    return parsed.success && PrekeyBundle::FromJson(o, out);
}

void Wipe(std::vector<uint8_t>& bytes) {
    UltraCrypt_SecureZero(bytes.data(), bytes.size());
    bytes.clear();
}

std::vector<uint8_t> KeyBytes(const UltraCryptSecureBuffer& key) {
    return std::vector<uint8_t>(key.Data(), key.Data() + key.GetSize());
}

} // namespace

StoredPeer& Sessions::Peer(const std::string& address) {
    const auto it = peers_.find(address);
    if (it != peers_.end()) return it->second;
    return peers_[address] = store_.GetPeer(address);
}

bool Sessions::Load(const std::string& peer, const std::string& id, RatchetSession& out) {
    std::vector<uint8_t> state;
    if (id.empty() || !store_.GetSession(peer, id, state) || state.empty()) return false;
    const bool ok = RatchetSession::Unpack(state, out);
    Wipe(state);
    return ok;
}

// ============================================================================
// PREKEYS
// ============================================================================

bool Sessions::OwnPrekeys(const Identity& me, int64_t nowMs, PrekeyBundle& out, std::string& error) {
    std::lock_guard<std::mutex> lock(mutex_);
    StoredPrekeys current;
    // (Made in the future: the clock was wrong then.)
    if (store_.CurrentPrekeys(current) && nowMs - current.createdMs < kRenewMs &&
        current.createdMs - nowMs < kDayMs && BundleFrom(current.bundle, out) && out.IsFrom(me.signPublic))
        return true;
    PrekeySecret secret;
    PrekeyBundle bundle;
    if (!CreatePrekeys(me, nowMs, bundle, secret, error)) return false;
    StoredPrekeys made;
    made.id = bundle.id;
    made.createdMs = bundle.createdMs;
    made.bundle = UltraCanvas::JSON::Serialize(bundle.ToJson());
    made.secret = secret.Pack();
    store_.PutPrekeys(made, nowMs);
    // Published only when they are really kept.
    const bool kept = store_.GetPrekeys(made.id, current);
    Wipe(made.secret);
    Wipe(current.secret);
    if (!kept) {
        error = "The keys for new sessions could not be stored";
        return false;
    }
    out = std::move(bundle);
    return true;
}

bool Sessions::TakePrekeys(const std::string& peer, const std::vector<uint8_t>& signPublic,
                           const UltraCanvas::JSONValue& json) {
    PrekeyBundle bundle;
    if (signPublic.empty() || DeviceOfAddress(peer).empty() || DeviceIdFor(signPublic) != DeviceOfAddress(peer) ||
        !PrekeyBundle::FromJson(json, bundle) || !bundle.IsFrom(signPublic))
        return false;
    std::lock_guard<std::mutex> lock(mutex_);
    StoredPeer& p = Peer(peer);
    const std::string text = UltraCanvas::JSON::Serialize(bundle.ToJson());
    if (p.bundle == text && p.secrecy) return true;
    p.bundle = text;
    p.secrecy = true;
    store_.PutPeer(p);
    return true;
}

bool Sessions::HasSession(const std::string& peer) {
    std::lock_guard<std::mutex> lock(mutex_);
    return !Peer(peer).session.empty();
}

bool Sessions::HasPrekeys(const std::string& peer) {
    std::lock_guard<std::mutex> lock(mutex_);
    return !Peer(peer).bundle.empty();
}

bool Sessions::KnowsSessions(const std::string& peer) {
    std::lock_guard<std::mutex> lock(mutex_);
    return Peer(peer).secrecy;
}

// ============================================================================
// MESSAGES
// ============================================================================

bool Sessions::Seal(const Identity& me, const std::string& fromUser, const std::vector<uint8_t>& theirSignPublic,
                    const std::string& to, const std::string& conversation, const std::string& id,
                    int64_t timestampMs, int64_t nowMs, const std::string& body, Envelope& out, std::string& error) {
    if (DeviceOfAddress(to).empty() || DeviceIdFor(theirSignPublic) != DeviceOfAddress(to)) {
        error = "The key does not belong to the recipient's device";
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    StoredPeer peer = Peer(to);
    RatchetSession session;
    bool begun = false;
    if (!Load(to, peer.session, session)) {
        PrekeyBundle theirs;
        if (!BundleFrom(peer.bundle, theirs) || !theirs.IsFrom(theirSignPublic)) {
            error = "The contact's keys for a new session are not known";
            return false;
        }
        if (!RatchetSession::Start(me, theirSignPublic, theirs, session, error)) return false;
        peer.session = session.Id();
        peer.startedMs = nowMs;
        begun = true;
    }
    Envelope e;
    e.version = 2;
    e.id = id;
    e.from = fromUser;
    e.fromDevice = DeviceIdFor(me.signPublic);
    e.to = UserOfAddress(to);
    e.toDevice = DeviceOfAddress(to);
    e.conversation = conversation;
    e.timestampMs = timestampMs;
    UltraCryptSecureBuffer key;
    if (!session.NextKey(nowMs, e.ratchet, key) || !SealWith(key, body, e)) {
        error = "Encryption failed";
        return false;
    }
    // Written before the message leaves: a key is used once.
    std::vector<uint8_t> state = session.Pack();
    const bool kept = store_.PutSession(to, session.Id(), state, nowMs, {}, begun ? &peer : nullptr);
    Wipe(state);
    if (!kept) {
        error = "The session could not be stored";
        return false;
    }
    if (begun) Peer(to) = peer;
    out = std::move(e);
    return true;
}

Sessions::Opened Sessions::Open(const Identity& me, const std::string& myUser,
                                const std::vector<uint8_t>& senderSignPublic, const Envelope& e, int64_t nowMs,
                                std::string& body) {
    // For this device of this person, from the device the key is of.
    if (e.version != 2 || e.to != myUser || e.toDevice.empty() || e.toDevice != DeviceIdFor(me.signPublic) ||
        e.fromDevice.empty() || DeviceIdFor(senderSignPublic) != e.fromDevice)
        return Opened::No;
    const RatchetHeader& h = e.ratchet;
    const std::string from = DeviceAddress(e.from, e.fromDevice);
    std::lock_guard<std::mutex> lock(mutex_);

    // Passed over before, or read before.
    StoredMessageKey known;
    if (store_.GetMessageKey(from, h.session, h.ratchetKey, h.number, known)) {
        if (known.key.empty()) return known.nonce == e.nonce ? Opened::Before : Opened::No;
        const bool opens = OpenWith(UltraCryptSecureBuffer(known.key.data(), known.key.size()), e, body);
        Wipe(known.key);
        return opens ? Opened::Yes : Opened::No;
    }

    std::vector<uint8_t> state;
    RatchetSession session;
    bool begun = false;
    if (store_.GetSession(from, h.session, state)) {
        // Over, its keys gone (Purge): not begun once more by an old copy of
        // its first message - and if they still write in it, they are asked.
        if (state.empty()) return Opened::No;
        const bool ok = RatchetSession::Unpack(state, session);
        Wipe(state);
        if (!ok) return Opened::No;
    } else {
        // A new session, begun with prekeys of ours.
        StoredPrekeys mine;
        PrekeyBundle bundle;
        PrekeySecret secret;
        std::string error;
        if (h.prekeyId.empty() || !store_.GetPrekeys(h.prekeyId, mine)) return Opened::No;
        const bool ok = BundleFrom(mine.bundle, bundle) && PrekeySecret::Unpack(mine.secret, secret) &&
                        RatchetSession::Accept(me, senderSignPublic, h, bundle, secret, session, error);
        Wipe(mine.secret);
        if (!ok) return Opened::No;
        begun = true;
    }
    UltraCryptSecureBuffer key;
    std::vector<SkippedKey> skipped;
    if (!session.KeyFor(h, nowMs, key, skipped) || !OpenWith(key, e, body)) return Opened::No;

    std::vector<StoredMessageKey> keys;
    keys.reserve(skipped.size() + 1);
    for (const SkippedKey& s : skipped) keys.push_back({s.ratchetKey, s.number, KeyBytes(s.key), std::string()});
    keys.push_back({h.ratchetKey, h.number, KeyBytes(key), e.nonce});

    // Which session goes on. One they begin: they have none of ours - unless
    // both began at the same time; then the one with the smaller id, which
    // both sides see alike. Otherwise the one in use stays.
    StoredPeer peer = Peer(from);
    peer.secrecy = true;
    if (peer.session.empty()) {
        peer.session = session.Id();
        peer.startedMs = nowMs;
    } else if (begun) {
        RatchetSession current;
        const bool both = Load(from, peer.session, current) && current.IsUnanswered();
        if (!both || session.Id() < peer.session) {
            peer.session = session.Id();
            peer.startedMs = nowMs;
        }
    }
    state = session.Pack();
    const bool kept = store_.PutSession(from, session.Id(), state, nowMs, keys, &peer);
    Wipe(state);
    for (StoredMessageKey& k : keys) Wipe(k.key);
    // Not kept: read all the same - the relay's next copy finds the session
    // as it was.
    if (kept) Peer(from) = peer;
    return Opened::Yes;
}

void Sessions::Done(const Envelope& e) {
    // A key passed over got no nonce; the message that used it leaves its own.
    store_.EraseMessageKey(DeviceAddress(e.from, e.fromDevice), e.ratchet.session, e.ratchet.ratchetKey,
                           e.ratchet.number, e.nonce);
}

bool Sessions::BeginAnew(const std::string& peer, int64_t nowMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    StoredPeer& p = Peer(peer);
    if (p.session.empty()) return true;
    RatchetSession current;
    if (Load(peer, p.session, current)) {
        const int64_t age = std::max<int64_t>(0, nowMs - p.startedMs);
        if (age < (current.IsUnanswered() ? kAnewUnansweredMs : kAnewGapMs)) return false;
    }
    p.session.clear();
    store_.PutPeer(p);
    return true;
}

void Sessions::Use(const std::string& peer, const std::string& session, int64_t nowMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    StoredPeer& p = Peer(peer);
    RatchetSession there;
    if (p.session == session || !Load(peer, session, there)) return;
    p.session = session;
    p.startedMs = nowMs;
    store_.PutPeer(p);
}

void Sessions::Purge(int64_t nowMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    store_.PurgeSessions(nowMs - kKeepMs, nowMs - kKeepGroupCopyMs);
}

void Sessions::Forget() {
    std::lock_guard<std::mutex> lock(mutex_);
    peers_.clear();
}

void Sessions::ForgetPeer(const std::string& address) {
    std::lock_guard<std::mutex> lock(mutex_);
    peers_.erase(address);
    store_.DropDevice(address);
}

} // namespace UltraIMDirect
