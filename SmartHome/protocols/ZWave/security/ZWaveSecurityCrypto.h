// ZWaveSecurityCrypto.h
// The cryptography of Z-Wave's two security layers, in-tree: S0 (AES-OFB
// with a CBC-MAC) and S2 (AES-CMAC key derivation, X25519, CTR_DRBG nonces,
// AES-CCM with an 8-byte tag).
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
//
// AES-128, AES-CCM and the operating system's random numbers come from the
// Matter stack's MatterCrypto, which is compiled into SmartHome with the
// Z-Wave backend. Everything here is checked in tests/ZWaveSecurityTest.cpp
// against RFC 4493 (CMAC), RFC 7748 (X25519) and values made with zwave-js.
// X25519 is the TweetNaCl formulation: a Montgomery ladder over every bit
// with branch-free swaps.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveSecurity {

using Bytes = std::vector<uint8_t>;

// ===== AES =====

Bytes AesEncryptBlock(const Bytes& key, const Bytes& block);   // one 16-byte block
// OFB with a 16-byte IV; encrypting and decrypting are the same operation.
Bytes AesOfb(const Bytes& key, const Bytes& iv, const Bytes& data);
// RFC 4493.
Bytes AesCmac(const Bytes& key, const Bytes& message);
// CCM with the 13-byte nonce and 8-byte tag S2 uses; the tag follows the text.
Bytes AesCcmEncrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& plaintext);
bool AesCcmDecrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& ciphertextAndTag,
                   Bytes& plaintext);

bool RandomBytes(uint8_t* out, size_t size);
Bytes RandomBytes(size_t size);

// ===== S0 =====

struct S0Keys {
    Bytes Encryption;       // AES(network key, 0xAA x 16)
    Bytes Authentication;   // AES(network key, 0x55 x 16)
};
S0Keys DeriveS0Keys(const Bytes& networkKey);
// The message authentication code: AES-CBC with a zero IV over the data,
// zero-padded to whole blocks; the first 8 bytes of the last block.
Bytes S0Mac(const Bytes& authKey, const Bytes& data);

// ===== X25519 (RFC 7748) =====

// The 32-byte shared secret, or false for a peer key that makes it all zero
// (a point of small order).
bool X25519(const Bytes& privateKey, const Bytes& peerPublicKey, Bytes& shared);
Bytes X25519PublicKey(const Bytes& privateKey);
void X25519KeyPair(Bytes& privateKey, Bytes& publicKey);

// ===== S2 key derivation (SDS13783) =====

struct S2Keys {
    Bytes KeyCcm;                  // 16
    Bytes PersonalizationString;   // 32
    Bytes KeyMpan;                 // 16 (network keys only)
};
// PRK = CMAC(0x33 x 16, shared || including node's key || joining node's key)
Bytes ComputePrk(const Bytes& sharedSecret, const Bytes& publicKeyA, const Bytes& publicKeyB);
S2Keys DeriveTempKeys(const Bytes& prk);
S2Keys DeriveNetworkKeys(const Bytes& networkKey);
// The mixed entropy input the nonce generator of one SPAN starts from.
Bytes ComputeNoncePrk(const Bytes& senderEntropy, const Bytes& receiverEntropy);
Bytes DeriveMei(const Bytes& noncePrk);

// NIST SP 800-90A CTR_DRBG over AES-128, without derivation function or
// reseeding, as S2 runs it: one per peer, both ends stepping in step.
class CtrDrbg {
public:
    void Init(const Bytes& entropy32, const Bytes& personalization32);
    Bytes Generate(size_t length);

private:
    void Update(const uint8_t* provided);   // nullptr: no provided data
    uint8_t key[16] = {};
    uint8_t v[16] = {};
};

// The device-specific key as printed on a device: eight groups of five
// digits, each a big-endian 16-bit number. The first group is the PIN.
std::string DskToString(const Bytes& dsk16);

}  // namespace ZWaveSecurity
}  // namespace SmartHome
}  // namespace UltraCanvas
