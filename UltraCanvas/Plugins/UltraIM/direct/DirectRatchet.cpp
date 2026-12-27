// Plugins/UltraIM/direct/DirectRatchet.cpp
// ChatCube Direct - a session in which every message has a key of its own
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "DirectRatchet.h"

#include <utility>

namespace UltraIMDirect {

namespace {

constexpr auto kKem = UltraCryptKemAlgorithm::MLKEM768;
constexpr auto kSha256 = UltraCryptHashAlgorithm::SHA256;
constexpr size_t kKeyBytes = 32;

std::vector<uint8_t> BytesOf(const std::string& text) {
    return std::vector<uint8_t>(text.begin(), text.end());
}

// Fields one after the other, each with its length: no two lists read the same.
std::vector<uint8_t> Joined(const std::vector<std::string>& fields) {
    std::string out;
    for (const std::string& field : fields) out += std::to_string(field.size()) + ":" + field + "\n";
    return BytesOf(out);
}

UltraCryptSecureBuffer Concat(const std::vector<const UltraCryptSecureBuffer*>& parts) {
    size_t size = 0;
    for (const auto* part : parts) size += part->GetSize();
    UltraCryptSecureBuffer out(size);
    size_t at = 0;
    for (const auto* part : parts) {
        for (size_t i = 0; i < part->GetSize(); ++i) out.Data()[at + i] = part->Data()[i];
        at += part->GetSize();
    }
    return out;
}

UltraCryptSecureBuffer Slice(const UltraCryptSecureBuffer& from, size_t at, size_t size) {
    return UltraCryptSecureBuffer(from.Data() + at, size);
}

// A chain's step: the message's key and the chain after it.
bool Step(UltraCryptSecureBuffer& chain, UltraCryptSecureBuffer& key) {
    const uint8_t keyLabel = 1, chainLabel = 2;
    std::vector<uint8_t> mine, next;
    const bool ok = UltraCrypt_Hmac(kSha256, chain, &keyLabel, 1, mine) &&
                    UltraCrypt_Hmac(kSha256, chain, &chainLabel, 1, next);
    if (ok) {
        key = UltraCryptSecureBuffer(mine.data(), mine.size());
        chain = UltraCryptSecureBuffer(next.data(), next.size());
    }
    UltraCrypt_SecureZero(mine.data(), mine.size());
    UltraCrypt_SecureZero(next.data(), next.size());
    return ok;
}

// The names a session's first key is bound to: who, with whom, by which keys.
std::vector<uint8_t> Transcript(const std::string& from, const std::vector<uint8_t>& fromKey, const std::string& to,
                                const std::vector<uint8_t>& toKey, const PrekeyBundle& bundle,
                                const std::string& ephemeral, const std::string& ciphertext) {
    const std::vector<uint8_t> text =
        Joined({"chatcube-start-v2", from, Base64(fromKey), to, Base64(toKey), bundle.id,
                std::to_string(bundle.createdMs), bundle.exchangeKey, bundle.kemKey, ephemeral, ciphertext});
    std::vector<uint8_t> digest;
    UltraCrypt_Hash(kSha256, text.data(), text.size(), digest);
    return digest;
}

bool StartKeys(const UltraCryptSecureBuffer& secrets, const std::vector<uint8_t>& transcript, std::string& id,
               UltraCryptSecureBuffer& root) {
    if (transcript.size() != 32) return false;
    std::vector<uint8_t> named = BytesOf("chatcube-session-v2\n");
    named.insert(named.end(), transcript.begin(), transcript.end());
    std::vector<uint8_t> digest;
    if (!UltraCrypt_Hash(kSha256, named.data(), named.size(), digest)) return false;
    digest.resize(16);
    id = UltraCrypt_ToHex(digest);
    return static_cast<bool>(
        UltraCrypt_DeriveKeyHkdf(kSha256, secrets, transcript, BytesOf("chatcube-root-v2"), kKeyBytes, root));
}

// ---- packing -------------------------------------------------------------------

class Packer {
public:
    // Room for a whole session at once: growing would leave copies behind.
    Packer() { bytes.reserve(12 * 1024); }

    void Number(uint64_t value) {
        for (int i = 0; i < 8; ++i) bytes.push_back(static_cast<uint8_t>(value >> (8 * i)));
    }
    void Bytes(const uint8_t* data, size_t size) {
        Number(size);
        bytes.insert(bytes.end(), data, data + size);
    }
    void Text(const std::string& text) { Bytes(reinterpret_cast<const uint8_t*>(text.data()), text.size()); }
    void Secret(const UltraCryptSecureBuffer& secret) { Bytes(secret.Data(), secret.GetSize()); }

    std::vector<uint8_t> bytes;
};

class Unpacker {
public:
    explicit Unpacker(const std::vector<uint8_t>& from) : bytes(from) {}

    uint64_t Number() {
        uint64_t value = 0;
        if (bytes.size() - at < 8) return Fail();
        for (int i = 0; i < 8; ++i) value |= static_cast<uint64_t>(bytes[at + static_cast<size_t>(i)]) << (8 * i);
        at += 8;
        return value;
    }
    std::string Text() {
        const size_t size = Size();
        std::string text(bytes.begin() + static_cast<std::ptrdiff_t>(at),
                         bytes.begin() + static_cast<std::ptrdiff_t>(at + size));
        at += size;
        return text;
    }
    UltraCryptSecureBuffer Secret() {
        const size_t size = Size();
        if (size == 0) return UltraCryptSecureBuffer();
        UltraCryptSecureBuffer secret(bytes.data() + at, size);
        at += size;
        return secret;
    }
    bool Done() const { return ok && at == bytes.size(); }

private:
    size_t Size() {
        const uint64_t size = Number();
        if (!ok || size > bytes.size() - at) return static_cast<size_t>(Fail());
        return static_cast<size_t>(size);
    }
    uint64_t Fail() {
        ok = false;
        return 0;
    }

    const std::vector<uint8_t>& bytes;
    size_t at = 0;
    bool ok = true;
};

constexpr uint64_t kPackedVersion = 1;

} // namespace

// ============================================================================
// PREKEYS
// ============================================================================

UltraCanvas::JSONValue PrekeyBundle::ToJson() const {
    UltraCanvas::JSONValue o = UltraCanvas::JSONValue::MakeObject();
    o.Set("id", UltraCanvas::JSONValue(id));
    o.Set("created", UltraCanvas::JSONValue(createdMs));
    o.Set("x", UltraCanvas::JSONValue(exchangeKey));
    o.Set("k", UltraCanvas::JSONValue(kemKey));
    o.Set("sig", UltraCanvas::JSONValue(signature));
    return o;
}

bool PrekeyBundle::FromJson(const UltraCanvas::JSONValue& json, PrekeyBundle& out) {
    if (!json.IsObject()) return false;
    PrekeyBundle b;
    b.id = json["id"].GetString();
    b.createdMs = json["created"].GetInteger(0);
    b.exchangeKey = json["x"].GetString();
    b.kemKey = json["k"].GetString();
    b.signature = json["sig"].GetString();
    if (b.id.empty() || b.exchangeKey.empty() || b.kemKey.empty() || b.signature.empty()) return false;
    out = std::move(b);
    return true;
}

std::string PrekeyMessage(const std::string& userId, const PrekeyBundle& b) {
    return "chatcube-prekey-v1\n" + userId + "\n" + b.id + "\n" + std::to_string(b.createdMs) + "\n" + b.exchangeKey +
           "\n" + b.kemKey;
}

bool PrekeyBundle::IsFrom(const std::vector<uint8_t>& signPublic) const {
    return id.size() == 16 && FromBase64(exchangeKey).size() == kKeyBytes &&
           FromBase64(kemKey).size() == UltraCrypt_GetKemPublicKeySize(kKem) &&
           Verify(signPublic, PrekeyMessage(UserIdFor(signPublic), *this), signature);
}

std::vector<uint8_t> PrekeySecret::Pack() const {
    Packer p;
    p.Number(kPackedVersion);
    p.Secret(exchange);
    p.Secret(kemSeed);
    return p.bytes;
}

bool PrekeySecret::Unpack(const std::vector<uint8_t>& bytes, PrekeySecret& out) {
    Unpacker u(bytes);
    if (u.Number() != kPackedVersion) return false;
    PrekeySecret s;
    s.exchange = u.Secret();
    s.kemSeed = u.Secret();
    if (!u.Done()) return false;
    out = std::move(s);
    return true;
}

bool CreatePrekeys(const Identity& me, int64_t nowMs, PrekeyBundle& bundle, PrekeySecret& secret, std::string& error) {
    PrekeyBundle b;
    PrekeySecret s;
    std::vector<uint8_t> id, exchange, kem;
    UltraCryptSecureBuffer kemSecret;
    if (!UltraCrypt_RandomBytes(id, 8) || !UltraCrypt_GenerateKeyExchangeKeyPair(exchange, s.exchange) ||
        !UltraCrypt_RandomSecureBuffer(UltraCrypt_GetKemSeedSize(kKem), s.kemSeed) ||
        !UltraCrypt_KemKeyPairFromSeed(kKem, s.kemSeed, kem, kemSecret)) {
        error = "Could not make the keys for new sessions";
        return false;
    }
    b.id = UltraCrypt_ToHex(id);
    b.createdMs = nowMs;
    b.exchangeKey = Base64(exchange);
    b.kemKey = Base64(kem);
    b.signature = Sign(me, PrekeyMessage(me.userId, b));
    if (b.signature.empty()) {
        error = "Could not sign the keys for new sessions";
        return false;
    }
    bundle = std::move(b);
    secret = std::move(s);
    return true;
}

// ============================================================================
// THE START
// ============================================================================

bool RatchetSession::Start(const Identity& me, const std::vector<uint8_t>& theirSignPublic, const PrekeyBundle& theirs,
                           RatchetSession& out, std::string& error) {
    error = "Could not begin a session with the contact";
    const std::vector<uint8_t> theirPrekey = FromBase64(theirs.exchangeKey);
    std::vector<uint8_t> theirIdentity, ephemeral, ciphertext;
    UltraCryptSecureBuffer ephemeralSecret, first, second, third, kem;
    if (!UltraCrypt_SignaturePublicKeyToKeyExchange(UltraCryptSignatureAlgorithm::Ed25519, theirSignPublic,
                                                    theirIdentity) ||
        !UltraCrypt_GenerateKeyExchangeKeyPair(ephemeral, ephemeralSecret) ||
        !UltraCrypt_KeyExchange(me.exchangeSecret, theirPrekey, first) ||
        !UltraCrypt_KeyExchange(ephemeralSecret, theirIdentity, second) ||
        !UltraCrypt_KeyExchange(ephemeralSecret, theirPrekey, third) ||
        !UltraCrypt_KemEncapsulate(kKem, FromBase64(theirs.kemKey), ciphertext, kem))
        return false;
    RatchetSession s;
    s.initiator_ = true;
    s.prekeyId_ = theirs.id;
    s.ephemeral_ = Base64(ephemeral);
    s.ciphertext_ = Base64(ciphertext);
    if (!StartKeys(Concat({&first, &second, &third, &kem}),
                   Transcript(me.userId, me.signPublic, UserIdFor(theirSignPublic), theirSignPublic, theirs,
                              s.ephemeral_, s.ciphertext_),
                   s.id_, s.root_))
        return false;
    // Their prekey stands for their first turn: ours answers it.
    s.theirRatchetKey_ = theirs.exchangeKey;
    out = std::move(s);
    error.clear();
    return true;
}

bool RatchetSession::Accept(const Identity& me, const std::vector<uint8_t>& theirSignPublic,
                            const RatchetHeader& header, const PrekeyBundle& bundle, const PrekeySecret& secret,
                            RatchetSession& out, std::string& error) {
    error = "The contact's session could not be taken up";
    const std::vector<uint8_t> ephemeral = FromBase64(header.ephemeral);
    std::vector<uint8_t> theirIdentity, kemPublic;
    UltraCryptSecureBuffer first, second, third, kem, kemSecret;
    if (!UltraCrypt_SignaturePublicKeyToKeyExchange(UltraCryptSignatureAlgorithm::Ed25519, theirSignPublic,
                                                    theirIdentity) ||
        !UltraCrypt_KeyExchange(secret.exchange, theirIdentity, first) ||
        !UltraCrypt_KeyExchange(me.exchangeSecret, ephemeral, second) ||
        !UltraCrypt_KeyExchange(secret.exchange, ephemeral, third) ||
        !UltraCrypt_KemKeyPairFromSeed(kKem, secret.kemSeed, kemPublic, kemSecret) ||
        !UltraCrypt_KemDecapsulate(kKem, kemSecret, FromBase64(header.ciphertext), kem))
        return false;
    RatchetSession s;
    if (!StartKeys(Concat({&first, &second, &third, &kem}),
                   Transcript(UserIdFor(theirSignPublic), theirSignPublic, me.userId, me.signPublic, bundle,
                              header.ephemeral, header.ciphertext),
                   s.id_, s.root_) ||
        s.id_ != header.session)
        return false;
    s.ownRatchetKey_ = bundle.exchangeKey;
    s.ownRatchetSecret_ = secret.exchange.Clone();
    out = std::move(s);
    error.clear();
    return true;
}

// ============================================================================
// THE TURNS
// ============================================================================

bool RatchetSession::MixIn(const UltraCryptSecureBuffer& agreed, UltraCryptSecureBuffer& chain) {
    std::vector<uint8_t> salt(root_.Data(), root_.Data() + root_.GetSize());
    UltraCryptSecureBuffer both;
    const bool ok = static_cast<bool>(
        UltraCrypt_DeriveKeyHkdf(kSha256, agreed, salt, BytesOf("chatcube-turn-v2\n" + id_), 2 * kKeyBytes, both));
    UltraCrypt_SecureZero(salt.data(), salt.size());
    if (!ok) return false;
    root_ = Slice(both, 0, kKeyBytes);
    chain = Slice(both, kKeyBytes, kKeyBytes);
    return true;
}

bool RatchetSession::BeginSendingChain(int64_t nowMs) {
    std::vector<uint8_t> ratchetPublic;
    UltraCryptSecureBuffer ratchetSecret, agreed, kem;
    if (!UltraCrypt_GenerateKeyExchangeKeyPair(ratchetPublic, ratchetSecret) ||
        !UltraCrypt_KeyExchange(ratchetSecret, FromBase64(theirRatchetKey_), agreed))
        return false;
    std::string answer, offer;
    UltraCryptSecureBuffer offerSeed;
    int64_t kemMs = kemMs_;
    if (!theirOffer_.empty()) {
        std::vector<uint8_t> ciphertext;
        if (!UltraCrypt_KemEncapsulate(kKem, FromBase64(theirOffer_), ciphertext, kem)) return false;
        answer = Base64(ciphertext);
        agreed = Concat({&agreed, &kem});
        kemMs = nowMs;
    } else if (nowMs - kemMs_ >= kKemIntervalMs || nowMs < kemMs_) {
        std::vector<uint8_t> kemPublic;
        UltraCryptSecureBuffer kemSecret;
        if (!UltraCrypt_RandomSecureBuffer(UltraCrypt_GetKemSeedSize(kKem), offerSeed) ||
            !UltraCrypt_KemKeyPairFromSeed(kKem, offerSeed, kemPublic, kemSecret))
            return false;
        offer = Base64(kemPublic);
    }
    UltraCryptSecureBuffer chain;
    if (!MixIn(agreed, chain)) return false;
    ownRatchetKey_ = Base64(ratchetPublic);
    ownRatchetSecret_ = std::move(ratchetSecret);
    sendChain_ = std::move(chain);
    sent_ = 0;
    theirOffer_.clear();
    answer_ = std::move(answer);
    offer_ = std::move(offer);
    offerSeed_ = std::move(offerSeed);
    kemMs_ = kemMs;
    return true;
}

bool RatchetSession::NextKey(int64_t nowMs, RatchetHeader& header, UltraCryptSecureBuffer& key) {
    if (sendChain_.IsEmpty() && !BeginSendingChain(nowMs)) return false;
    if (!Step(sendChain_, key)) return false;
    header = RatchetHeader();
    header.session = id_;
    header.ratchetKey = ownRatchetKey_;
    header.number = sent_++;
    header.previous = sentBefore_;
    header.offer = offer_;
    header.answer = answer_;
    header.prekeyId = prekeyId_;
    header.ephemeral = ephemeral_;
    header.ciphertext = ciphertext_;
    return true;
}

// Their turn after ours: it answers the key of our last one, which has done
// its work with that and goes, as does the chain it began.
bool RatchetSession::BeginReceivingChain(const RatchetHeader& header, int64_t nowMs) {
    // They cannot have begun a new turn before we had ours; and the ML-KEM
    // key our turn offered is answered by theirs, or it is not theirs.
    if (ownRatchetSecret_.IsEmpty() || header.answer.empty() != offerSeed_.IsEmpty()) return false;
    UltraCryptSecureBuffer agreed;
    if (!UltraCrypt_KeyExchange(ownRatchetSecret_, FromBase64(header.ratchetKey), agreed)) return false;
    if (!offerSeed_.IsEmpty()) {
        std::vector<uint8_t> kemPublic;
        UltraCryptSecureBuffer kemSecret, kem;
        if (!UltraCrypt_KemKeyPairFromSeed(kKem, offerSeed_, kemPublic, kemSecret) ||
            !UltraCrypt_KemDecapsulate(kKem, kemSecret, FromBase64(header.answer), kem))
            return false;
        agreed = Concat({&agreed, &kem});
        kemMs_ = nowMs;
    }
    if (!MixIn(agreed, receiveChain_)) return false;
    theirRatchetKey_ = header.ratchetKey;
    theirOffer_ = header.offer;
    received_ = 0;
    sentBefore_ = sent_;
    sent_ = 0;
    ownRatchetSecret_.Clear();
    ownRatchetKey_.clear();
    sendChain_.Clear();
    offerSeed_.Clear();
    offer_.clear();
    answer_.clear();
    prekeyId_.clear();
    ephemeral_.clear();
    ciphertext_.clear();
    answered_ = true;
    return true;
}

bool RatchetSession::KeyFor(const RatchetHeader& header, int64_t nowMs, UltraCryptSecureBuffer& key,
                            std::vector<SkippedKey>& skipped) {
    skipped.clear();
    // The keys of `chain` from the next one up to `end`, which are not here yet.
    const auto skipTo = [&](uint32_t end) {
        if (end < received_ || end - received_ > kMaxSkip) return false;
        while (received_ < end) {
            SkippedKey passed;
            passed.ratchetKey = theirRatchetKey_;
            passed.number = received_;
            if (!Step(receiveChain_, passed.key)) return false;
            skipped.push_back(std::move(passed));
            ++received_;
        }
        return true;
    };
    if (receiveChain_.IsEmpty() || header.ratchetKey != theirRatchetKey_) {
        // What was still to come of the turn before.
        if (!receiveChain_.IsEmpty() && !skipTo(header.previous)) return false;
        if (!BeginReceivingChain(header, nowMs)) return false;
    }
    if (!skipTo(header.number)) return false;
    ++received_;
    return Step(receiveChain_, key);
}

// ============================================================================
// KEEPING IT
// ============================================================================

std::vector<uint8_t> RatchetSession::Pack() const {
    Packer p;
    p.Number(kPackedVersion);
    p.Text(id_);
    p.Number((initiator_ ? 1u : 0u) | (answered_ ? 2u : 0u));
    p.Secret(root_);
    p.Text(ownRatchetKey_);
    p.Secret(ownRatchetSecret_);
    p.Secret(sendChain_);
    p.Number(sent_);
    p.Number(sentBefore_);
    p.Text(theirRatchetKey_);
    p.Secret(receiveChain_);
    p.Number(received_);
    p.Secret(offerSeed_);
    p.Text(offer_);
    p.Text(theirOffer_);
    p.Text(answer_);
    p.Number(static_cast<uint64_t>(kemMs_));
    p.Text(prekeyId_);
    p.Text(ephemeral_);
    p.Text(ciphertext_);
    return p.bytes;
}

bool RatchetSession::Unpack(const std::vector<uint8_t>& bytes, RatchetSession& out) {
    Unpacker u(bytes);
    if (u.Number() != kPackedVersion) return false;
    RatchetSession s;
    s.id_ = u.Text();
    const uint64_t flags = u.Number();
    s.initiator_ = (flags & 1u) != 0;
    s.answered_ = (flags & 2u) != 0;
    s.root_ = u.Secret();
    s.ownRatchetKey_ = u.Text();
    s.ownRatchetSecret_ = u.Secret();
    s.sendChain_ = u.Secret();
    s.sent_ = static_cast<uint32_t>(u.Number());
    s.sentBefore_ = static_cast<uint32_t>(u.Number());
    s.theirRatchetKey_ = u.Text();
    s.receiveChain_ = u.Secret();
    s.received_ = static_cast<uint32_t>(u.Number());
    s.offerSeed_ = u.Secret();
    s.offer_ = u.Text();
    s.theirOffer_ = u.Text();
    s.answer_ = u.Text();
    s.kemMs_ = static_cast<int64_t>(u.Number());
    s.prekeyId_ = u.Text();
    s.ephemeral_ = u.Text();
    s.ciphertext_ = u.Text();
    if (!u.Done() || s.id_.empty() || s.root_.GetSize() != kKeyBytes) return false;
    out = std::move(s);
    return true;
}

} // namespace UltraIMDirect
