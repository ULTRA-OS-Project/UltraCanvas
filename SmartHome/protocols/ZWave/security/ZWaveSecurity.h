// ZWaveSecurity.h
// Z-Wave's two security layers between this controller and its nodes:
// S0 (Security, command class 0x98) and S2 (Security 2, 0x9F). This is the
// per-peer state - S0's single-use nonces, S2's sequence numbers and
// synchronised nonce generators (SPAN) - and the encapsulation of a command
// in either; the bootstrap that hands a node its keys is in ZWaveProtocol.
// Version: 1.1.0 - S2LastSequence / S2ContinueSequence: S2 sequence numbers carry
//                  on across a restart instead of starting at a random one
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework
//
// Byte layouts follow SDS10865 (S0) and SDS13783 (S2) as zwave-js implements
// them; tests/ZWaveSecurityTest.cpp decrypts frames zwave-js made. Multicast
// (MPAN) is not sent; a multicast frame from a node is not decrypted.
// Thread-safe: one mutex inside.

#pragma once

#include "ZWaveSecurityCrypto.h"

#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveSecurity {

// The keys a node can be granted; the numbers are bit positions in KEX
// messages. Temporary is the key of one bootstrap only.
enum class SecurityClass : uint8_t {
    S2Unauthenticated = 0,
    S2Authenticated = 1,
    S2AccessControl = 2,
    S0Legacy = 7,
    Temporary = 0x40,
    NoClass = 0xFF,
};

inline uint8_t KeyBit(SecurityClass c) {
    const uint8_t n = static_cast<uint8_t>(c);
    return n < 8 ? static_cast<uint8_t>(1u << n) : 0;
}
// The granted classes, highest first.
extern const SecurityClass kClassOrder[4];
const char* ClassName(SecurityClass c);

// ===== COMMAND NUMBERS =====

namespace S0 {
constexpr uint8_t CommandClass = 0x98;
constexpr uint8_t CommandsSupportedGet = 0x02;
constexpr uint8_t CommandsSupportedReport = 0x03;
constexpr uint8_t SchemeGet = 0x04;
constexpr uint8_t SchemeReport = 0x05;
constexpr uint8_t NetworkKeySet = 0x06;
constexpr uint8_t NetworkKeyVerify = 0x07;
constexpr uint8_t SchemeInherit = 0x08;
constexpr uint8_t NonceGet = 0x40;
constexpr uint8_t NonceReport = 0x80;
constexpr uint8_t Encapsulation = 0x81;
constexpr uint8_t EncapsulationNonceGet = 0xC1;
constexpr size_t MaxPayload = 26;   // the command, inside a 46-byte frame
}  // namespace S0

namespace S2 {
constexpr uint8_t CommandClass = 0x9F;
constexpr uint8_t NonceGet = 0x01;
constexpr uint8_t NonceReport = 0x02;
constexpr uint8_t Encapsulation = 0x03;
constexpr uint8_t KexGet = 0x04;
constexpr uint8_t KexReport = 0x05;
constexpr uint8_t KexSet = 0x06;
constexpr uint8_t KexFail = 0x07;
constexpr uint8_t PublicKeyReport = 0x08;
constexpr uint8_t NetworkKeyGet = 0x09;
constexpr uint8_t NetworkKeyReport = 0x0A;
constexpr uint8_t NetworkKeyVerify = 0x0B;
constexpr uint8_t TransferEnd = 0x0C;
constexpr uint8_t CommandsSupportedGet = 0x0D;
constexpr uint8_t CommandsSupportedReport = 0x0E;
// KEX Fail types
constexpr uint8_t FailKey = 0x01;
constexpr uint8_t FailScheme = 0x02;
constexpr uint8_t FailCurves = 0x03;
constexpr uint8_t FailDecrypt = 0x05;
constexpr uint8_t FailCancel = 0x06;
constexpr uint8_t FailAuth = 0x07;
constexpr uint8_t FailKeyGet = 0x08;
constexpr uint8_t FailKeyVerify = 0x09;
constexpr uint8_t FailKeyReport = 0x0A;
constexpr size_t MaxPayload = 34;   // the command in a 46-byte frame; 16 with a SPAN extension
}  // namespace S2

// ===== THE PEERS =====

enum class Result {
    Ok,          // `command` holds the decrypted command
    Partial,     // the first half of a two-frame S0 message; the second completes it
    Duplicate,   // a repeat of a frame already taken (S2 sequence number)
    NoNonce,     // no nonce to decrypt with: answer with a fresh one
    Failed,      // did not authenticate: answer with a fresh nonce (S2) or drop (S0)
    Invalid,     // not a frame of this layer
};

class SecurityManager {
public:
    void SetIdentity(uint8_t ownNodeId, uint32_t homeId);
    uint8_t OwnNodeId() const;
    uint32_t HomeId() const;

    bool SetNetworkKey(SecurityClass c, const Bytes& key16);
    Bytes NetworkKey(SecurityClass c) const;   // empty when there is none
    bool HasNetworkKey(SecurityClass c) const;

    // ---- S0 ----

    // 98 80 and a fresh nonce for `peer`, good for one message within 10 s.
    // `nonce` is for tests: 8 bytes to use instead of random ones.
    Bytes S0NonceReport(uint8_t peer, const Bytes* nonce = nullptr);
    // The command for `peer`, encrypted with the nonce it reported; with
    // `key`, under that network key rather than the S0 key (the all-zero key
    // Network Key Set travels under). Empty for a command over 26 bytes.
    Bytes S0Encapsulate(uint8_t peer, const Bytes& receiverNonce, const Bytes& command,
                        const Bytes* key = nullptr);
    // A 98 81 / 98 C1 frame from `peer`. `nonceRequested` is set for C1.
    Result S0Decapsulate(uint8_t peer, const Bytes& frame, Bytes& command, bool& nonceRequested,
                         const Bytes* key = nullptr);

    // ---- S2 ----

    void S2SetTemporaryKeys(uint8_t peer, const S2Keys& keys);
    void S2ClearTemporaryKeys(uint8_t peer);
    // 9F 01 with the next sequence number.
    Bytes S2NonceGet(uint8_t peer);
    // 9F 02 with a fresh receiver entropy input; the next frame from `peer`
    // starts a new SPAN from it. `entropy` is for tests: 16 bytes to use
    // instead of random ones.
    Bytes S2NonceReport(uint8_t peer, const Bytes* entropy = nullptr);
    // A 9F 02 from `peer`: true when it carries its entropy input (SOS), which
    // the next frame to it starts a SPAN from.
    bool S2HandleNonceReport(uint8_t peer, const Bytes& frame);
    // Whether S2Encapsulate can encrypt to `peer` under `c` without asking
    // for a nonce first.
    bool S2CanEncrypt(uint8_t peer, SecurityClass c) const;
    // 9F 03 around the command; empty when a nonce is needed first. An
    // empty command is sent only to start a SPAN: the frame then carries the
    // extension alone.
    Bytes S2Encapsulate(uint8_t peer, const Bytes& command, SecurityClass c);
    // A 9F 03 from `peer`. A frame that starts a new SPAN is tried with each
    // of `candidates` in turn; `used` is the class that decrypted it.
    Result S2Decapsulate(uint8_t peer, const Bytes& frame, const std::vector<SecurityClass>& candidates,
                         Bytes& command, SecurityClass& used);
    // The class of the SPAN with `peer`, NoClass when there is none.
    SecurityClass S2SpanClass(uint8_t peer) const;
    void S2ResetSpan(uint8_t peer);

    // S2 sequence numbers across a restart. A receiver drops a frame whose
    // number it has just taken - the last one in S2, the last ten here -
    // without answering, so a controller that started again on a random
    // number now and then sent one it still remembered, and the frame (often
    // the first, the one that opens the SPAN) was lost. The number last sent
    // to `peer` (false when nothing was sent yet) is kept with the keys, and
    // S2ContinueSequence starts the next run well past it.
    bool S2LastSequence(uint8_t peer, uint8_t& sequence) const;
    void S2ContinueSequence(uint8_t peer, uint8_t lastSent);

    void ForgetPeer(uint8_t peer);

private:
    using Clock = std::chrono::steady_clock;

    struct OwnNonce {
        uint8_t Peer = 0;
        Bytes Nonce;
        Clock::time_point Expires;
    };
    struct S0Partial {
        uint8_t Counter = 0;
        Bytes Data;
        Clock::time_point Expires;
    };
    enum class SpanState { Empty, LocalEI, RemoteEI, Span };
    struct Span {
        SpanState State = SpanState::Empty;
        Bytes ReceiverEI;   // LocalEI: ours; RemoteEI: the peer's
        SecurityClass Class = SecurityClass::NoClass;
        CtrDrbg Generator;
    };

    const S2Keys* KeysFor(uint8_t peer, SecurityClass c) const;   // under mutex
    uint8_t NextSequence(uint8_t peer);                            // under mutex
    Bytes AuthData(uint8_t sender, uint8_t receiver, size_t messageLength, const Bytes& unencrypted) const;
    void ExpireNonces();                                           // under mutex

    mutable std::mutex mutex;
    uint8_t ownNodeId = 1;
    uint32_t homeId = 0;
    std::map<SecurityClass, Bytes> networkKeys;
    std::map<SecurityClass, S2Keys> s2Keys;   // derived from networkKeys
    S0Keys s0Keys;
    std::map<uint8_t, OwnNonce> ownNonces;    // by nonce id (its first byte)
    std::map<uint8_t, S0Partial> s0Partials;  // by peer
    std::map<uint8_t, Span> spans;
    std::map<uint8_t, S2Keys> temporaryKeys;
    std::map<uint8_t, uint8_t> ownSequence;
    std::map<uint8_t, std::deque<uint8_t>> peerSequences;
};

}  // namespace ZWaveSecurity
}  // namespace SmartHome
}  // namespace UltraCanvas
