// Plugins/UltraIM/direct/DirectCrypto.h
// ChatCube Direct - identity keys, the end-to-end message envelope, signed signalling
// Version: 0.4.2 - IdDeletionMessage
// Version: 0.4.1 - RecoverMessage
// Version: 0.4.0 - SignalMessage names both devices: signalling is a device's, signed with its own key
// Version: 0.3.1 - Identity::IsKnown (a linked device has its ID's public key alone); Envelope::ownCopy, ownPeer
// Version: 0.3.0 - an envelope names the two devices it is between (fromDevice, toDevice: "fd", "td"), which
//                  are authenticated with the rest of it
// Version: 0.2.1 - SecurityCode
// Version: 0.2.0 - the envelope of a session with forward secrecy (v 2, DirectRatchet.h); SealWith, OpenWith
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "UltraCrypt/UltraCryptCore.h"

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace UltraIMDirect {

// One Ed25519 key pair is the whole identity: it signs (login, signalling)
// and, converted to X25519, agrees on message keys.
struct Identity {
    std::vector<uint8_t>   signPublic;     // 32 bytes, Ed25519
    UltraCryptSecureBuffer signSecret;     // 64 bytes, Ed25519
    std::vector<uint8_t>   exchangePublic; // 32 bytes, X25519
    UltraCryptSecureBuffer exchangeSecret; // 32 bytes, X25519
    std::string            userId;         // hex of SHA-256(signPublic)[0..16)

    bool IsValid() const { return signPublic.size() == 32 && signSecret.GetSize() == 64; }
    // Whose key it is, with or without the secret half: a linked device knows
    // its ID's public key and never holds the other (DirectDevices.h).
    bool IsKnown() const { return signPublic.size() == 32 && !userId.empty(); }
};

// lowercase hex of the first 16 bytes of SHA-256 of an Ed25519 public key.
std::string UserIdFor(const std::vector<uint8_t>& signPublic);

bool CreateIdentity(Identity& out, std::string& error);
// From the 64-byte secret key (what the vault keeps).
bool IdentityFromSecret(const UltraCryptSecureBuffer& signSecret, Identity& out, std::string& error);

std::string Base64(const std::vector<uint8_t>& bytes);
std::vector<uint8_t> FromBase64(const std::string& text);

// Detached Ed25519 signature of `message`, base64.
std::string Sign(const Identity& me, const std::string& message);
bool Verify(const std::vector<uint8_t>& signPublic, const std::string& message, const std::string& signatureBase64);

// What is signed for the relay (Server/ChatCubeRelay/README.md): by the ID's
// key to register the ID, by a device's own key to sign that device in.
std::string RegisterMessage(const std::string& publicKeyBase64, const std::string& displayName);
std::string LoginMessage(const std::string& nonceBase64, const std::string& deviceId);
// What a computer that has the ID's key, and is none of the ID's devices,
// signs with it to ask for the link that makes it the main device.
std::string RecoverMessage(const std::string& nonceBase64, const std::string& address);
// What the ID's key signs to have the ID deleted (relay 1.18); its other
// devices check the same before they forget the ID.
std::string IdDeletionMessage(const std::string& nonceBase64, const std::string& userId);
// What a signalling payload is signed over - by the key of the device that
// sends it: who and which device of theirs, to whom and which of theirs,
// which link or call, what.
std::string SignalMessage(const std::string& from, const std::string& fromDevice, const std::string& to,
                          const std::string& toDevice, const std::string& session, const std::string& kind,
                          const std::string& data);
// What each side of a local-network connection signs to prove its identity:
// the other side's fresh nonce, then who signs and for whom - each a
// device's address, signed with that device's key (DirectLan.h).
std::string LanAuthMessage(const std::string& nonceBase64, const std::string& signer, const std::string& verifier);

// What two people read to each other: sixty digits in twelve groups, thirty
// from each one's public key, the smaller id first - so both see the same.
// Somebody in between has another key, and so another number; to find a key
// whose thirty digits are the same takes 2^99 tries of 5200 hashes each.
std::vector<std::string> SecurityCode(const std::vector<uint8_t>& onePublic, const std::vector<uint8_t>& otherPublic);

// ============================================================================
// ENVELOPE
// The same on every path (data channel, local network, relay). Everything
// but `ct` is the header, authenticated as associated data; `ct` is the
// XChaCha20-Poly1305 encryption of the body JSON under a key only the two
// parties can derive: in version 2 one of the message's own, from the session
// `ratchet` names (DirectRatchet.h), in version 1 - ChatCubes from before
// there were sessions - the one key the two always have (KeyRing).
// ============================================================================

// Which key of which session a version 2 envelope is sealed with.
struct RatchetHeader {
    std::string session;        // both sides compute the same id
    std::string ratchetKey;     // the sending chain's X25519 key, base64: names the chain
    uint32_t    number = 0;     // the message's place in the chain
    uint32_t    previous = 0;   // how many the sender's chain before this one had
    std::string offer;          // an ML-KEM-768 key the answering chain is to use, base64 ("": none)
    std::string answer;         // the ciphertext for the key the other side offered, base64 ("": none)
    // How the session began, until the other side has answered: which of the
    // recipient's prekeys, the X25519 key made for it, the ML-KEM ciphertext.
    std::string prekeyId;
    std::string ephemeral;
    std::string ciphertext;
};

struct Envelope {
    int         version = 1;
    std::string id;             // client message id
    std::string from;
    std::string to;
    // Which device of `from` sealed it, and for which device of `to`
    // (DirectDevices.h): a session is between two devices. Empty in an
    // envelope from before there were devices.
    std::string fromDevice;
    std::string toDevice;
    std::string conversation;
    int64_t     timestampMs = 0;
    std::string nonce;          // base64
    std::string ciphertext;     // base64
    RatchetHeader ratchet;      // version 2
    // Never on the wire - what the provider notes once it has opened a copy
    // of something its owner wrote on another device: that it is one, and (in
    // a 1:1 chat) whom it was written to.
    bool        ownCopy = false;
    std::string ownPeer;

    std::string ToJson() const;
    static bool FromJson(const std::string& json, Envelope& out);
};

// The body into `envelope` (its nonce and ciphertext) and out of it, under a
// message key; the rest of the envelope is authenticated with it.
bool SealWith(const UltraCryptSecureBuffer& key, const std::string& body, Envelope& envelope);
bool OpenWith(const UltraCryptSecureBuffer& key, const Envelope& envelope, std::string& body);

// Version 1's message keys, cached per peer: HKDF-SHA256 of the X25519 secret, salted
// with both user ids in order, so the key is bound to the pair. No ChatCube
// writes or reads with them any more (sessions are between devices); they
// are here so that it can be shown that they open nothing that is written now.
class KeyRing {
public:
    // Seals `body` from `me` to the holder of `theirSignPublic`.
    bool Seal(const Identity& me, const std::vector<uint8_t>& theirSignPublic,
              const std::string& to, const std::string& conversation, const std::string& id,
              int64_t timestampMs, const std::string& body, Envelope& out, std::string& error);
    // Opens an envelope addressed to `me`, sent by the holder of `senderSignPublic`.
    bool Open(const Identity& me, const std::vector<uint8_t>& senderSignPublic,
              const Envelope& envelope, std::string& body, std::string& error);
    void Clear();

private:
    bool KeyFor(const Identity& me, const std::vector<uint8_t>& theirSignPublic,
                const std::string& theirUserId, UltraCryptSecureBuffer& outKey, std::string& error);

    std::mutex mutex_;
    std::map<std::string, UltraCryptSecureBuffer> keys_;   // their user id -> key
};

} // namespace UltraIMDirect
