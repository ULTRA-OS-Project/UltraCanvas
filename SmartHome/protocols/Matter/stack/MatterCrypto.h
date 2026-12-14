// MatterCrypto.h
// The cryptography a Matter controller needs, in-tree: SHA-256, HMAC, HKDF,
// PBKDF2, AES-128-CCM and NIST P-256 (keys, ECDH, ECDSA, and the point
// arithmetic SPAKE2+ is built from).
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework
//
// Every primitive is checked in tests/MatterCryptoTest.cpp against published
// vectors (FIPS 180, RFC 4231, RFC 5869, RFC 7914, RFC 6979) and against
// values made by two independent implementations (Python's cryptography and
// Node's crypto). ECDSA uses deterministic nonces (RFC 6979), so a weak random
// source cannot leak a signing key. P-256 scalar multiplication is a
// Montgomery ladder over a fixed 256 bits, but the field code is not written
// to be constant-time throughout: fine for a controller on the home network,
// not for a server holding keys for others.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace MatterCrypto {

using Bytes = std::vector<uint8_t>;

// ===== HASHES AND KEY DERIVATION =====

class Sha256 {
public:
    Sha256();
    void Update(const uint8_t* data, size_t size);
    void Update(const Bytes& data) { Update(data.data(), data.size()); }
    Bytes Final();   // 32 bytes; the object is reset afterwards

private:
    void Block(const uint8_t* block);
    uint32_t h[8];
    uint8_t buffer[64];
    size_t used = 0;
    uint64_t total = 0;
};

Bytes Sha256Of(const Bytes& data);
Bytes HmacSha256(const Bytes& key, const Bytes& data);
Bytes Hkdf(const Bytes& ikm, const Bytes& salt, const Bytes& info, size_t length);
Bytes Pbkdf2Sha256(const Bytes& password, const Bytes& salt, uint32_t iterations, size_t length);

// ===== AES-128-CCM =====

// Matter's message encryption: a 13-byte nonce, a 16-byte tag appended.
Bytes AesCcmEncrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& plaintext,
                    size_t tagLength = 16);
bool AesCcmDecrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& ciphertextAndTag,
                   Bytes& plaintext, size_t tagLength = 16);

// One AES-128 block (exposed for the tests).
void Aes128EncryptBlock(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);

// ===== RANDOM =====

// From the operating system (getrandom / arc4random / BCryptGenRandom).
bool RandomBytes(uint8_t* out, size_t size);
Bytes RandomBytes(size_t size);

// ===== P-256 =====
// Scalars are 32 bytes big-endian; points are 65 bytes, 0x04 || X || Y.

namespace P256 {

bool IsValidPoint(const Bytes& point);
bool IsValidScalar(const Bytes& scalar);   // 1 .. n-1

bool GenerateKey(Bytes& privateKey, Bytes& publicKey);
bool PublicKeyOf(const Bytes& privateKey, Bytes& publicKey);
bool Ecdh(const Bytes& privateKey, const Bytes& peerPublicKey, Bytes& sharedX);

// ECDSA with SHA-256 over the message; the signature is r || s (64 bytes).
bool Sign(const Bytes& privateKey, const Bytes& message, Bytes& signature);
bool Verify(const Bytes& publicKey, const Bytes& message, const Bytes& signature);

// The pieces SPAKE2+ is made of.
bool Multiply(const Bytes& scalar, const Bytes& point, Bytes& out);
bool MultiplyBase(const Bytes& scalar, Bytes& out);
bool Add(const Bytes& a, const Bytes& b, Bytes& out);
bool Negate(const Bytes& point, Bytes& out);
Bytes ReduceScalar(const Bytes& bigEndian);   // any length up to 64 bytes, mod n
Bytes RandomScalar();

// DER for X.509: an ECDSA signature as SEQUENCE { INTEGER r, INTEGER s }.
Bytes SignatureToDer(const Bytes& raw64);
bool SignatureFromDer(const Bytes& der, Bytes& raw64);

}  // namespace P256

}  // namespace MatterCrypto
}  // namespace SmartHome
}  // namespace UltraCanvas
