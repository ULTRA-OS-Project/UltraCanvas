// ZWaveSecurity.cpp
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "ZWaveSecurity.h"

#include <algorithm>

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveSecurity {

namespace {

constexpr auto kS0NonceLifetime = std::chrono::seconds(10);
constexpr auto kS0PartialLifetime = std::chrono::seconds(10);
constexpr size_t kMaxOwnNonces = 128;
constexpr size_t kPeerSequencesKept = 10;
// How far past the number last saved a restart carries on: beyond what any
// receiver remembers (kPeerSequencesKept here, one in S2), with room for
// frames sent after the keys file was last written.
constexpr uint8_t kSequenceRestartGap = 32;
constexpr size_t kTagLength = 8;
constexpr uint8_t kSpanExtension = 0x01;
constexpr uint8_t kExtensionCritical = 0x40;
constexpr uint8_t kExtensionMore = 0x80;

}  // namespace

const SecurityClass kClassOrder[4] = {SecurityClass::S2AccessControl, SecurityClass::S2Authenticated,
                                      SecurityClass::S2Unauthenticated, SecurityClass::S0Legacy};

const char* ClassName(SecurityClass c) {
    switch (c) {
        case SecurityClass::S2Unauthenticated: return "S2 Unauthenticated";
        case SecurityClass::S2Authenticated: return "S2 Authenticated";
        case SecurityClass::S2AccessControl: return "S2 Access Control";
        case SecurityClass::S0Legacy: return "S0";
        case SecurityClass::Temporary: return "temporary key";
        case SecurityClass::NoClass: break;
    }
    return "none";
}

// ===== IDENTITY AND KEYS =====

void SecurityManager::SetIdentity(uint8_t node, uint32_t home) {
    std::lock_guard<std::mutex> lock(mutex);
    ownNodeId = node;
    homeId = home;
}

uint8_t SecurityManager::OwnNodeId() const {
    std::lock_guard<std::mutex> lock(mutex);
    return ownNodeId;
}

uint32_t SecurityManager::HomeId() const {
    std::lock_guard<std::mutex> lock(mutex);
    return homeId;
}

bool SecurityManager::SetNetworkKey(SecurityClass c, const Bytes& key16) {
    if (key16.size() != 16 || KeyBit(c) == 0) return false;
    std::lock_guard<std::mutex> lock(mutex);
    networkKeys[c] = key16;
    // S0's key is also an S2 key: a node that joins with S2 and is granted S0
    // verifies it over S2.
    s2Keys[c] = DeriveNetworkKeys(key16);
    if (c == SecurityClass::S0Legacy) s0Keys = DeriveS0Keys(key16);
    return true;
}

Bytes SecurityManager::NetworkKey(SecurityClass c) const {
    std::lock_guard<std::mutex> lock(mutex);
    auto it = networkKeys.find(c);
    return it == networkKeys.end() ? Bytes() : it->second;
}

bool SecurityManager::HasNetworkKey(SecurityClass c) const {
    std::lock_guard<std::mutex> lock(mutex);
    return networkKeys.count(c) > 0;
}

// ===== S0 =====

void SecurityManager::ExpireNonces() {
    const auto now = Clock::now();
    for (auto it = ownNonces.begin(); it != ownNonces.end();) {
        if (it->second.Expires <= now) it = ownNonces.erase(it);
        else ++it;
    }
    for (auto it = s0Partials.begin(); it != s0Partials.end();) {
        if (it->second.Expires <= now) it = s0Partials.erase(it);
        else ++it;
    }
}

Bytes SecurityManager::S0NonceReport(uint8_t peer, const Bytes* chosen) {
    std::lock_guard<std::mutex> lock(mutex);
    ExpireNonces();
    if (ownNonces.size() >= kMaxOwnNonces) ownNonces.erase(ownNonces.begin());
    // The first byte names the nonce, so no two live ones share it.
    Bytes nonce;
    for (int attempt = 0; attempt < 64; ++attempt) {
        nonce = chosen ? *chosen : RandomBytes(8);
        if (nonce.size() == 8 && ownNonces.count(nonce[0]) == 0) break;
        nonce.clear();
        if (chosen) break;
    }
    if (nonce.empty()) return {};
    ownNonces[nonce[0]] = OwnNonce{peer, nonce, Clock::now() + kS0NonceLifetime};
    Bytes frame{S0::CommandClass, S0::NonceReport};
    frame.insert(frame.end(), nonce.begin(), nonce.end());
    return frame;
}

Bytes SecurityManager::S0Encapsulate(uint8_t peer, const Bytes& receiverNonce, const Bytes& command,
                                     const Bytes* key) {
    if (receiverNonce.size() != 8 || command.empty() || command.size() > S0::MaxPayload) return {};
    S0Keys keys;
    uint8_t own = 0;
    {
        std::lock_guard<std::mutex> lock(mutex);
        own = ownNodeId;
        if (key) keys = DeriveS0Keys(*key);
        else if (networkKeys.count(SecurityClass::S0Legacy)) keys = s0Keys;
        else return {};
    }
    const Bytes senderNonce = RandomBytes(8);
    if (senderNonce.size() != 8) return {};
    Bytes iv = senderNonce;
    iv.insert(iv.end(), receiverNonce.begin(), receiverNonce.end());
    Bytes plaintext{0x00};   // not sequenced: one frame
    plaintext.insert(plaintext.end(), command.begin(), command.end());
    const Bytes ciphertext = AesOfb(keys.Encryption, iv, plaintext);

    Bytes authData = iv;
    authData.push_back(S0::Encapsulation);
    authData.push_back(own);
    authData.push_back(peer);
    authData.push_back(static_cast<uint8_t>(ciphertext.size()));
    authData.insert(authData.end(), ciphertext.begin(), ciphertext.end());
    const Bytes mac = S0Mac(keys.Authentication, authData);

    Bytes frame{S0::CommandClass, S0::Encapsulation};
    frame.insert(frame.end(), senderNonce.begin(), senderNonce.end());
    frame.insert(frame.end(), ciphertext.begin(), ciphertext.end());
    frame.push_back(receiverNonce[0]);
    frame.insert(frame.end(), mac.begin(), mac.end());
    return frame;
}

Result SecurityManager::S0Decapsulate(uint8_t peer, const Bytes& frame, Bytes& command, bool& nonceRequested,
                                      const Bytes* key) {
    command.clear();
    nonceRequested = false;
    // 98 81, sender nonce (8), at least the sequence byte and one more, the
    // receiver nonce's id, the MAC (8).
    if (frame.size() < 2 + 8 + 2 + 1 + 8 || frame[0] != S0::CommandClass ||
        (frame[1] != S0::Encapsulation && frame[1] != S0::EncapsulationNonceGet)) {
        return Result::Invalid;
    }
    nonceRequested = frame[1] == S0::EncapsulationNonceGet;
    const Bytes senderNonce(frame.begin() + 2, frame.begin() + 10);
    const Bytes ciphertext(frame.begin() + 10, frame.end() - 9);
    const uint8_t nonceId = frame[frame.size() - 9];
    const Bytes mac(frame.end() - 8, frame.end());

    std::lock_guard<std::mutex> lock(mutex);
    ExpireNonces();
    S0Keys keys;
    if (key) keys = DeriveS0Keys(*key);
    else if (networkKeys.count(SecurityClass::S0Legacy)) keys = s0Keys;
    else return Result::Failed;
    auto it = ownNonces.find(nonceId);
    if (it == ownNonces.end() || it->second.Peer != peer) return Result::NoNonce;
    const Bytes receiverNonce = it->second.Nonce;
    ownNonces.erase(it);   // each nonce decrypts one message

    Bytes iv = senderNonce;
    iv.insert(iv.end(), receiverNonce.begin(), receiverNonce.end());
    // The MAC covers the command byte as sent; some stacks put 0x81 there
    // for a C1 frame too, so that is tried as well.
    bool authentic = false;
    for (uint8_t header : {frame[1], S0::Encapsulation}) {
        Bytes authData = iv;
        authData.push_back(header);
        authData.push_back(peer);
        authData.push_back(ownNodeId);
        authData.push_back(static_cast<uint8_t>(ciphertext.size()));
        authData.insert(authData.end(), ciphertext.begin(), ciphertext.end());
        if (S0Mac(keys.Authentication, authData) == mac) {
            authentic = true;
            break;
        }
        if (header == S0::Encapsulation) break;
    }
    if (!authentic) return Result::Failed;

    const Bytes plaintext = AesOfb(keys.Encryption, iv, ciphertext);
    if (plaintext.size() < 2) return Result::Failed;
    const uint8_t sequenceInfo = plaintext[0];
    const bool sequenced = (sequenceInfo & 0x10) != 0;
    const bool second = (sequenceInfo & 0x20) != 0;
    const uint8_t counter = sequenceInfo & 0x0F;
    Bytes part(plaintext.begin() + 1, plaintext.end());
    if (!sequenced) {
        command = std::move(part);
        return Result::Ok;
    }
    if (!second) {
        s0Partials[peer] = S0Partial{counter, std::move(part), Clock::now() + kS0PartialLifetime};
        return Result::Partial;
    }
    auto partial = s0Partials.find(peer);
    if (partial == s0Partials.end() || partial->second.Counter != counter) return Result::Failed;
    command = std::move(partial->second.Data);
    command.insert(command.end(), part.begin(), part.end());
    s0Partials.erase(partial);
    return Result::Ok;
}

// ===== S2 =====

const S2Keys* SecurityManager::KeysFor(uint8_t peer, SecurityClass c) const {
    if (c == SecurityClass::Temporary) {
        auto it = temporaryKeys.find(peer);
        return it == temporaryKeys.end() ? nullptr : &it->second;
    }
    auto it = s2Keys.find(c);
    return it == s2Keys.end() ? nullptr : &it->second;
}

uint8_t SecurityManager::NextSequence(uint8_t peer) {
    auto it = ownSequence.find(peer);
    if (it == ownSequence.end()) {
        const Bytes start = RandomBytes(1);
        it = ownSequence.emplace(peer, start.empty() ? 0 : start[0]).first;
    } else {
        it->second = static_cast<uint8_t>(it->second + 1);
    }
    return it->second;
}

Bytes SecurityManager::AuthData(uint8_t sender, uint8_t receiver, size_t messageLength,
                                const Bytes& unencrypted) const {
    Bytes aad{sender, receiver,
              static_cast<uint8_t>(homeId >> 24), static_cast<uint8_t>(homeId >> 16),
              static_cast<uint8_t>(homeId >> 8), static_cast<uint8_t>(homeId),
              static_cast<uint8_t>(messageLength >> 8), static_cast<uint8_t>(messageLength)};
    aad.insert(aad.end(), unencrypted.begin(), unencrypted.end());
    return aad;
}

void SecurityManager::S2SetTemporaryKeys(uint8_t peer, const S2Keys& keys) {
    std::lock_guard<std::mutex> lock(mutex);
    temporaryKeys[peer] = keys;
}

void SecurityManager::S2ClearTemporaryKeys(uint8_t peer) {
    std::lock_guard<std::mutex> lock(mutex);
    temporaryKeys.erase(peer);
    auto it = spans.find(peer);
    if (it != spans.end() && it->second.State == SpanState::Span && it->second.Class == SecurityClass::Temporary)
        spans.erase(it);
}

Bytes SecurityManager::S2NonceGet(uint8_t peer) {
    std::lock_guard<std::mutex> lock(mutex);
    return {S2::CommandClass, S2::NonceGet, NextSequence(peer)};
}

Bytes SecurityManager::S2NonceReport(uint8_t peer, const Bytes* chosen) {
    const Bytes entropy = chosen ? *chosen : RandomBytes(16);
    if (entropy.size() != 16) return {};
    std::lock_guard<std::mutex> lock(mutex);
    Span& span = spans[peer];
    span = Span{};
    span.State = SpanState::LocalEI;
    span.ReceiverEI = entropy;
    Bytes frame{S2::CommandClass, S2::NonceReport, NextSequence(peer), 0x01};   // SOS
    frame.insert(frame.end(), entropy.begin(), entropy.end());
    return frame;
}

bool SecurityManager::S2HandleNonceReport(uint8_t peer, const Bytes& frame) {
    if (frame.size() < 4 || frame[0] != S2::CommandClass || frame[1] != S2::NonceReport) return false;
    const bool sos = (frame[3] & 0x01) != 0;
    if (!sos || frame.size() < 4 + 16) return false;
    std::lock_guard<std::mutex> lock(mutex);
    Span& span = spans[peer];
    span = Span{};
    span.State = SpanState::RemoteEI;
    span.ReceiverEI.assign(frame.begin() + 4, frame.begin() + 20);
    return true;
}

bool SecurityManager::S2CanEncrypt(uint8_t peer, SecurityClass c) const {
    std::lock_guard<std::mutex> lock(mutex);
    if (!KeysFor(peer, c)) return false;
    auto it = spans.find(peer);
    if (it == spans.end()) return false;
    return it->second.State == SpanState::RemoteEI ||
           (it->second.State == SpanState::Span && it->second.Class == c);
}

Bytes SecurityManager::S2Encapsulate(uint8_t peer, const Bytes& command, SecurityClass c) {
    if (command.size() > S2::MaxPayload) return {};
    std::lock_guard<std::mutex> lock(mutex);
    const S2Keys* keys = KeysFor(peer, c);
    if (!keys) return {};
    auto it = spans.find(peer);
    if (it == spans.end()) return {};
    Span& span = it->second;
    Bytes extensions;
    if (span.State == SpanState::RemoteEI) {
        // Our half of the entropy goes with this frame; with the peer's half,
        // both ends start the same generator.
        const Bytes senderEI = RandomBytes(16);
        if (senderEI.size() != 16) return {};
        const Bytes mei = DeriveMei(ComputeNoncePrk(senderEI, span.ReceiverEI));
        span.Generator.Init(mei, keys->PersonalizationString);
        span.State = SpanState::Span;
        span.Class = c;
        span.ReceiverEI.clear();
        extensions = {18, static_cast<uint8_t>(kExtensionCritical | kSpanExtension)};
        extensions.insert(extensions.end(), senderEI.begin(), senderEI.end());
    } else if (span.State != SpanState::Span || span.Class != c || command.empty()) {
        return {};
    }

    Bytes unencrypted{NextSequence(peer), static_cast<uint8_t>(extensions.empty() ? 0x00 : 0x01)};
    unencrypted.insert(unencrypted.end(), extensions.begin(), extensions.end());
    const size_t messageLength = 2 + unencrypted.size() + command.size() + kTagLength;
    const Bytes aad = AuthData(ownNodeId, peer, messageLength, unencrypted);
    Bytes nonce = span.Generator.Generate(16);
    nonce.resize(13);
    const Bytes sealed = AesCcmEncrypt(keys->KeyCcm, nonce, aad, command);
    if (sealed.size() != command.size() + kTagLength) return {};

    Bytes frame{S2::CommandClass, S2::Encapsulation};
    frame.insert(frame.end(), unencrypted.begin(), unencrypted.end());
    frame.insert(frame.end(), sealed.begin(), sealed.end());
    return frame;
}

Result SecurityManager::S2Decapsulate(uint8_t peer, const Bytes& frame, const std::vector<SecurityClass>& candidates,
                                      Bytes& command, SecurityClass& used) {
    command.clear();
    used = SecurityClass::NoClass;
    if (frame.size() < 4 || frame[0] != S2::CommandClass || frame[1] != S2::Encapsulation) return Result::Invalid;
    const uint8_t sequence = frame[2];
    const uint8_t flags = frame[3];
    size_t offset = 4;
    Bytes senderEI;
    bool multicast = false;
    if (flags & 0x01) {
        for (;;) {
            if (frame.size() < offset + 2) return Result::Invalid;
            const size_t length = frame[offset];
            const uint8_t type = frame[offset + 1];
            if (length < 2 || offset + length + kTagLength > frame.size()) return Result::Invalid;
            const uint8_t kind = type & 0x3F;
            if (kind == kSpanExtension && length == 18) {
                senderEI.assign(frame.begin() + static_cast<std::ptrdiff_t>(offset + 2),
                                frame.begin() + static_cast<std::ptrdiff_t>(offset + 18));
            } else if (kind == 0x03) {
                multicast = true;   // MGRP: the follow-up of a multicast
            } else if (kind != 0x04 && (type & kExtensionCritical)) {
                return Result::Invalid;   // a critical extension this end does not know
            }
            offset += length;
            if (!(type & kExtensionMore)) break;
        }
    }
    if (frame.size() < offset + kTagLength) return Result::Invalid;
    (void)multicast;   // the follow-up itself is singlecast and decrypts as one

    std::lock_guard<std::mutex> lock(mutex);
    // A repeat of a frame already taken. A number counts as taken only once
    // its frame decrypted, so the peer may send a frame again that did not.
    auto& seen = peerSequences[peer];
    if (std::find(seen.begin(), seen.end(), sequence) != seen.end()) return Result::Duplicate;

    const Bytes unencrypted(frame.begin() + 2, frame.begin() + static_cast<std::ptrdiff_t>(offset));
    const Bytes sealed(frame.begin() + static_cast<std::ptrdiff_t>(offset), frame.end());
    const Bytes aad = AuthData(peer, ownNodeId, frame.size(), unencrypted);

    Span& span = spans[peer];
    Bytes plaintext;
    bool opened = false;
    if (span.State == SpanState::Span) {
        const S2Keys* keys = KeysFor(peer, span.Class);
        if (keys) {
            Bytes nonce = span.Generator.Generate(16);
            nonce.resize(13);
            opened = AesCcmDecrypt(keys->KeyCcm, nonce, aad, sealed, plaintext);
        }
        if (opened) used = span.Class;
        else span = Span{};   // out of step: the answer is a fresh nonce
    } else if (span.State == SpanState::LocalEI && senderEI.size() == 16) {
        const Bytes mei = DeriveMei(ComputeNoncePrk(senderEI, span.ReceiverEI));
        for (SecurityClass c : candidates) {
            const S2Keys* keys = KeysFor(peer, c);
            if (!keys) continue;
            CtrDrbg generator;
            generator.Init(mei, keys->PersonalizationString);
            Bytes nonce = generator.Generate(16);
            nonce.resize(13);
            if (AesCcmDecrypt(keys->KeyCcm, nonce, aad, sealed, plaintext)) {
                span.State = SpanState::Span;
                span.Class = c;
                span.Generator = generator;
                span.ReceiverEI.clear();
                used = c;
                opened = true;
                break;
            }
        }
        if (!opened) return Result::Failed;
    } else {
        return Result::NoNonce;
    }
    if (!opened) return Result::Failed;
    seen.push_back(sequence);
    if (seen.size() > kPeerSequencesKept) seen.pop_front();

    // Encrypted extensions (an MPAN) come first in the plaintext.
    size_t start = 0;
    if (flags & 0x02) {
        for (;;) {
            if (plaintext.size() < start + 2) return Result::Invalid;
            const size_t length = plaintext[start];
            const uint8_t type = plaintext[start + 1];
            if (length < 2 || start + length > plaintext.size()) return Result::Invalid;
            start += length;
            if (!(type & kExtensionMore)) break;
        }
    }
    // Empty when the frame only carried extensions (it started a SPAN).
    command.assign(plaintext.begin() + static_cast<std::ptrdiff_t>(start), plaintext.end());
    return Result::Ok;
}

SecurityClass SecurityManager::S2SpanClass(uint8_t peer) const {
    std::lock_guard<std::mutex> lock(mutex);
    auto it = spans.find(peer);
    if (it == spans.end() || it->second.State != SpanState::Span) return SecurityClass::NoClass;
    return it->second.Class;
}

void SecurityManager::S2ResetSpan(uint8_t peer) {
    std::lock_guard<std::mutex> lock(mutex);
    spans.erase(peer);
}

bool SecurityManager::S2LastSequence(uint8_t peer, uint8_t& sequence) const {
    std::lock_guard<std::mutex> lock(mutex);
    auto it = ownSequence.find(peer);
    if (it == ownSequence.end()) return false;
    sequence = it->second;
    return true;
}

void SecurityManager::S2ContinueSequence(uint8_t peer, uint8_t lastSent) {
    std::lock_guard<std::mutex> lock(mutex);
    // NextSequence adds one before it sends.
    ownSequence[peer] = static_cast<uint8_t>(lastSent + kSequenceRestartGap);
}

void SecurityManager::ForgetPeer(uint8_t peer) {
    std::lock_guard<std::mutex> lock(mutex);
    spans.erase(peer);
    temporaryKeys.erase(peer);
    ownSequence.erase(peer);
    peerSequences.erase(peer);
    s0Partials.erase(peer);
    for (auto it = ownNonces.begin(); it != ownNonces.end();) {
        if (it->second.Peer == peer) it = ownNonces.erase(it);
        else ++it;
    }
}

}  // namespace ZWaveSecurity
}  // namespace SmartHome
}  // namespace UltraCanvas
