// Plugins/UltraIM/direct/DirectRatchet.h
// ChatCube Direct - a session between two people in which every message has a
// key of its own, thrown away when it is used
// Version: 0.1.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

// What it is for: whoever records the sealed messages and later gets hold of a
// device or an identity key cannot open the old ones - the keys that opened
// them are gone (forward secrecy) - and neither can whoever has a quantum
// computer then: every secret below that comes from X25519 comes from
// ML-KEM-768 as well, and both would have to fall.
//
//  - The start (as Signal's PQXDH): everyone publishes a prekey bundle, an
//    X25519 and an ML-KEM key signed with their identity, renewed every week.
//    Whoever writes first makes the session's first key from three X25519
//    agreements - identity with prekey, a key made for it with the identity,
//    and with the prekey - and an ML-KEM secret. The recipient need not be
//    there. Both identities are in it, so nobody else can have made it.
//  - The turns (the Double Ratchet): each time the direction changes, the
//    sender makes a new X25519 key and mixes what it agrees on into the
//    session's root key; about once a day, and at the start, an ML-KEM
//    secret too (one side offers a key, the other answers in its next turn).
//    So a session someone looked into closes again behind them.
//  - The messages: within a turn each message's key comes from a chain that
//    only runs forward.
//
// This file is the arithmetic and knows no database; which session is used,
// and what is kept, is DirectSessions.h.

#include "DirectCrypto.h"

#include "DataFormats/UltraCanvasJSON.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraIMDirect {

// What someone publishes for others to begin a session with.
struct PrekeyBundle {
    std::string id;             // 16 hex digits, random
    int64_t     createdMs = 0;
    std::string exchangeKey;    // X25519, base64
    std::string kemKey;         // ML-KEM-768, base64
    std::string signature;      // their identity's, over PrekeyMessage()

    UltraCanvas::JSONValue ToJson() const;
    static bool FromJson(const UltraCanvas::JSONValue& json, PrekeyBundle& out);
    // Whether the identity `signPublic` made it, and its keys are keys.
    bool IsFrom(const std::vector<uint8_t>& signPublic) const;
};

// What a bundle is signed over (Server/ChatCubeRelay checks it too).
std::string PrekeyMessage(const std::string& userId, const PrekeyBundle& bundle);

// The private halves of a bundle.
struct PrekeySecret {
    UltraCryptSecureBuffer exchange;    // X25519, 32 bytes
    UltraCryptSecureBuffer kemSeed;     // ML-KEM-768, the 64 bytes its key pair stands on

    std::vector<uint8_t> Pack() const;
    static bool Unpack(const std::vector<uint8_t>& bytes, PrekeySecret& out);
};

bool CreatePrekeys(const Identity& me, int64_t nowMs, PrekeyBundle& bundle, PrekeySecret& secret, std::string& error);

// The key of a message that was passed over: a later one came first.
struct SkippedKey {
    std::string            ratchetKey;
    uint32_t               number = 0;
    UltraCryptSecureBuffer key;
};

class RatchetSession {
public:
    // How far ahead in a chain a message may be of the last one read: a whole
    // file on its way in the relay's queue, passed by a word over a direct link.
    static constexpr uint32_t kMaxSkip = 25000;
    // How often an ML-KEM key is offered.
    static constexpr int64_t kKemIntervalMs = 24ll * 3600 * 1000;

    // Begins a session with the owner of `theirs` (verified: IsFrom).
    static bool Start(const Identity& me, const std::vector<uint8_t>& theirSignPublic, const PrekeyBundle& theirs,
                      RatchetSession& out, std::string& error);
    // The other side of it: `header` is a first message's, `bundle` and
    // `secret` are the prekeys of ours it names.
    static bool Accept(const Identity& me, const std::vector<uint8_t>& theirSignPublic, const RatchetHeader& header,
                       const PrekeyBundle& bundle, const PrekeySecret& secret, RatchetSession& out, std::string& error);

    const std::string& Id() const { return id_; }
    // Begun here, and nothing of theirs has come in it yet.
    bool IsUnanswered() const { return initiator_ && !answered_; }

    // The next message's key, and what its envelope says of it.
    bool NextKey(int64_t nowMs, RatchetHeader& header, UltraCryptSecureBuffer& key);
    // The key of a message of theirs. The keys of those before it that are
    // still missing come out in `skipped`; those of messages read before, or
    // passed over then, are the caller's to have kept: false for them, and
    // for a header that does not fit. The session moves on with it, message or
    // not: keep it (Pack) only when the message really opens.
    bool KeyFor(const RatchetHeader& header, int64_t nowMs, UltraCryptSecureBuffer& key,
                std::vector<SkippedKey>& skipped);

    std::vector<uint8_t> Pack() const;
    static bool Unpack(const std::vector<uint8_t>& bytes, RatchetSession& out);

private:
    bool MixIn(const UltraCryptSecureBuffer& agreed, UltraCryptSecureBuffer& chain);
    bool BeginSendingChain(int64_t nowMs);
    bool BeginReceivingChain(const RatchetHeader& header, int64_t nowMs);

    std::string            id_;
    bool                   initiator_ = false;
    bool                   answered_ = false;
    UltraCryptSecureBuffer root_;

    // Our turn: its key pair, its chain (empty: it is not our turn, the next
    // message begins one), how many messages it and the one before had.
    std::string            ownRatchetKey_;
    UltraCryptSecureBuffer ownRatchetSecret_;
    UltraCryptSecureBuffer sendChain_;
    uint32_t               sent_ = 0;
    uint32_t               sentBefore_ = 0;
    // Their turn.
    std::string            theirRatchetKey_;
    UltraCryptSecureBuffer receiveChain_;
    uint32_t               received_ = 0;

    // ML-KEM: the seed of the key our turn offers, the key theirs offered,
    // the ciphertext our turn answers with, and when that was last done.
    UltraCryptSecureBuffer offerSeed_;
    std::string            offer_;
    std::string            theirOffer_;
    std::string            answer_;
    int64_t                kemMs_ = 0;

    // Said with every message until they answer.
    std::string            prekeyId_;
    std::string            ephemeral_;
    std::string            ciphertext_;
};

} // namespace UltraIMDirect
