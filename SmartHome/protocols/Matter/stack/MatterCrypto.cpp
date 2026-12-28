// MatterCrypto.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "MatterCrypto.h"

#include <algorithm>
#include <cstring>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX   // keep std::min / std::max usable
#endif
#include <windows.h>
#include <bcrypt.h>
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__)
#include <stdlib.h>
#else
#include <sys/random.h>
#include <cerrno>
#endif

namespace UltraCanvas {
namespace SmartHome {
namespace MatterCrypto {

// ===== SHA-256 (FIPS 180-4) =====

namespace {

const uint32_t kSha256K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

inline uint32_t Rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

}  // namespace

Sha256::Sha256() {
    const uint32_t init[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                              0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::memcpy(h, init, sizeof h);
}

void Sha256::Block(const uint8_t* p) {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
        w[i] = (static_cast<uint32_t>(p[i * 4]) << 24) | (static_cast<uint32_t>(p[i * 4 + 1]) << 16) |
               (static_cast<uint32_t>(p[i * 4 + 2]) << 8) | p[i * 4 + 3];
    }
    for (int i = 16; i < 64; ++i) {
        const uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
    for (int i = 0; i < 64; ++i) {
        const uint32_t s1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
        const uint32_t ch = (e & f) ^ (~e & g);
        const uint32_t t1 = k + s1 + ch + kSha256K[i] + w[i];
        const uint32_t s0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
        const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        const uint32_t t2 = s0 + maj;
        k = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += k;
}

void Sha256::Update(const uint8_t* data, size_t size) {
    total += size;
    while (size > 0) {
        const size_t take = std::min(size, sizeof buffer - used);
        std::memcpy(buffer + used, data, take);
        used += take;
        data += take;
        size -= take;
        if (used == sizeof buffer) {
            Block(buffer);
            used = 0;
        }
    }
}

Bytes Sha256::Final() {
    const uint64_t bits = total * 8;
    const uint8_t one = 0x80, zero = 0;
    Update(&one, 1);
    while (used != 56) Update(&zero, 1);
    uint8_t length[8];
    for (int i = 0; i < 8; ++i) length[i] = static_cast<uint8_t>(bits >> (56 - i * 8));
    Update(length, 8);
    Bytes out(32);
    for (int i = 0; i < 8; ++i) {
        out[i * 4] = static_cast<uint8_t>(h[i] >> 24);
        out[i * 4 + 1] = static_cast<uint8_t>(h[i] >> 16);
        out[i * 4 + 2] = static_cast<uint8_t>(h[i] >> 8);
        out[i * 4 + 3] = static_cast<uint8_t>(h[i]);
    }
    *this = Sha256();
    return out;
}

Bytes Sha256Of(const Bytes& data) {
    Sha256 hash;
    hash.Update(data);
    return hash.Final();
}

Bytes HmacSha256(const Bytes& key, const Bytes& data) {
    Bytes k = key.size() > 64 ? Sha256Of(key) : key;
    k.resize(64, 0);
    Bytes inner(64), outer(64);
    for (int i = 0; i < 64; ++i) {
        inner[i] = k[i] ^ 0x36;
        outer[i] = k[i] ^ 0x5c;
    }
    Sha256 hash;
    hash.Update(inner);
    hash.Update(data);
    const Bytes innerHash = hash.Final();
    hash.Update(outer);
    hash.Update(innerHash);
    return hash.Final();
}

Bytes Hkdf(const Bytes& ikm, const Bytes& salt, const Bytes& info, size_t length) {
    const Bytes prk = HmacSha256(salt.empty() ? Bytes(32, 0) : salt, ikm);
    Bytes out, previous;
    for (uint8_t counter = 1; out.size() < length; ++counter) {
        Bytes block = previous;
        block.insert(block.end(), info.begin(), info.end());
        block.push_back(counter);
        previous = HmacSha256(prk, block);
        out.insert(out.end(), previous.begin(), previous.end());
    }
    out.resize(length);
    return out;
}

Bytes Pbkdf2Sha256(const Bytes& password, const Bytes& salt, uint32_t iterations, size_t length) {
    Bytes out;
    for (uint32_t block = 1; out.size() < length; ++block) {
        Bytes s = salt;
        s.push_back(static_cast<uint8_t>(block >> 24));
        s.push_back(static_cast<uint8_t>(block >> 16));
        s.push_back(static_cast<uint8_t>(block >> 8));
        s.push_back(static_cast<uint8_t>(block));
        Bytes u = HmacSha256(password, s);
        Bytes t = u;
        for (uint32_t i = 1; i < iterations; ++i) {
            u = HmacSha256(password, u);
            for (size_t j = 0; j < t.size(); ++j) t[j] ^= u[j];
        }
        out.insert(out.end(), t.begin(), t.end());
    }
    out.resize(length);
    return out;
}

// ===== AES-128 (FIPS 197), encryption only: CCM never decrypts a block =====

namespace {

const uint8_t kSbox[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16};

inline uint8_t Xtime(uint8_t x) { return static_cast<uint8_t>((x << 1) ^ ((x & 0x80) ? 0x1b : 0)); }

}  // namespace

void Aes128EncryptBlock(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]) {
    uint8_t roundKeys[176];
    std::memcpy(roundKeys, key, 16);
    uint8_t rcon = 1;
    for (int i = 16; i < 176; i += 4) {
        uint8_t t[4] = {roundKeys[i - 4], roundKeys[i - 3], roundKeys[i - 2], roundKeys[i - 1]};
        if (i % 16 == 0) {
            const uint8_t first = t[0];
            t[0] = static_cast<uint8_t>(kSbox[t[1]] ^ rcon);
            t[1] = kSbox[t[2]];
            t[2] = kSbox[t[3]];
            t[3] = kSbox[first];
            rcon = Xtime(rcon);
        }
        for (int j = 0; j < 4; ++j) roundKeys[i + j] = roundKeys[i - 16 + j] ^ t[j];
    }
    uint8_t s[16];
    for (int i = 0; i < 16; ++i) s[i] = in[i] ^ roundKeys[i];
    for (int round = 1; round <= 10; ++round) {
        uint8_t t[16];
        // SubBytes and ShiftRows together: state column-major, row r shifts by r.
        for (int c = 0; c < 4; ++c) {
            for (int r = 0; r < 4; ++r) t[c * 4 + r] = kSbox[s[((c + r) % 4) * 4 + r]];
        }
        if (round != 10) {
            for (int c = 0; c < 4; ++c) {
                uint8_t* col = t + c * 4;
                const uint8_t a0 = col[0], a1 = col[1], a2 = col[2], a3 = col[3];
                const uint8_t all = a0 ^ a1 ^ a2 ^ a3;
                col[0] = static_cast<uint8_t>(a0 ^ all ^ Xtime(a0 ^ a1));
                col[1] = static_cast<uint8_t>(a1 ^ all ^ Xtime(a1 ^ a2));
                col[2] = static_cast<uint8_t>(a2 ^ all ^ Xtime(a2 ^ a3));
                col[3] = static_cast<uint8_t>(a3 ^ all ^ Xtime(a3 ^ a0));
            }
        }
        for (int i = 0; i < 16; ++i) s[i] = t[i] ^ roundKeys[round * 16 + i];
    }
    std::memcpy(out, s, 16);
}

// ===== AES-CCM (RFC 3610 / NIST SP 800-38C) =====

namespace {

bool CcmCore(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& in, bool encrypt,
             size_t tagLength, Bytes& out, Bytes& tag, const Bytes* expectedTag) {
    if (key.size() != 16 || nonce.size() < 7 || nonce.size() > 13 || tagLength < 4 || tagLength > 16 ||
        (tagLength & 1)) {
        return false;
    }
    const size_t L = 15 - nonce.size();
    if (L < 8 && in.size() >= (static_cast<uint64_t>(1) << (8 * L))) return false;
    const uint8_t* k = key.data();

    // CTR keystream: A_i = (L-1) || nonce || i.
    auto counterBlock = [&](uint64_t i, uint8_t block[16]) {
        block[0] = static_cast<uint8_t>(L - 1);
        std::memcpy(block + 1, nonce.data(), nonce.size());
        for (size_t j = 0; j < L; ++j) block[15 - j] = static_cast<uint8_t>(i >> (8 * j));
    };
    out.assign(in.size(), 0);
    for (size_t offset = 0, i = 1; offset < in.size(); offset += 16, ++i) {
        uint8_t a[16], s[16];
        counterBlock(i, a);
        Aes128EncryptBlock(k, a, s);
        for (size_t j = 0; j < 16 && offset + j < in.size(); ++j) out[offset + j] = in[offset + j] ^ s[j];
    }
    const Bytes& plain = encrypt ? in : out;

    // CBC-MAC over B0, the associated data and the plaintext.
    uint8_t x[16] = {};
    auto absorb = [&](const uint8_t block[16]) {
        for (int j = 0; j < 16; ++j) x[j] ^= block[j];
        Aes128EncryptBlock(k, x, x);
    };
    uint8_t b0[16] = {};
    b0[0] = static_cast<uint8_t>((aad.empty() ? 0 : 0x40) | (((tagLength - 2) / 2) << 3) | (L - 1));
    std::memcpy(b0 + 1, nonce.data(), nonce.size());
    for (size_t j = 0; j < L; ++j) b0[15 - j] = static_cast<uint8_t>(static_cast<uint64_t>(plain.size()) >> (8 * j));
    absorb(b0);
    if (!aad.empty()) {
        Bytes a;
        if (aad.size() < 0xFF00) {
            a = {static_cast<uint8_t>(aad.size() >> 8), static_cast<uint8_t>(aad.size())};
        } else {
            a = {0xFF, 0xFE, static_cast<uint8_t>(aad.size() >> 24), static_cast<uint8_t>(aad.size() >> 16),
                 static_cast<uint8_t>(aad.size() >> 8), static_cast<uint8_t>(aad.size())};
        }
        a.insert(a.end(), aad.begin(), aad.end());
        a.resize((a.size() + 15) / 16 * 16, 0);
        for (size_t offset = 0; offset < a.size(); offset += 16) absorb(a.data() + offset);
    }
    for (size_t offset = 0; offset < plain.size(); offset += 16) {
        uint8_t block[16] = {};
        std::memcpy(block, plain.data() + offset, std::min<size_t>(16, plain.size() - offset));
        absorb(block);
    }
    uint8_t a0[16], s0[16];
    counterBlock(0, a0);
    Aes128EncryptBlock(k, a0, s0);
    tag.assign(tagLength, 0);
    for (size_t j = 0; j < tagLength; ++j) tag[j] = x[j] ^ s0[j];
    if (expectedTag) {
        uint8_t diff = 0;
        for (size_t j = 0; j < tagLength; ++j) diff |= static_cast<uint8_t>(tag[j] ^ (*expectedTag)[j]);
        if (diff != 0) {
            std::fill(out.begin(), out.end(), 0);
            return false;
        }
    }
    return true;
}

}  // namespace

Bytes AesCcmEncrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& plaintext, size_t tagLength) {
    Bytes out, tag;
    if (!CcmCore(key, nonce, aad, plaintext, true, tagLength, out, tag, nullptr)) return {};
    out.insert(out.end(), tag.begin(), tag.end());
    return out;
}

bool AesCcmDecrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& ciphertextAndTag,
                   Bytes& plaintext, size_t tagLength) {
    if (ciphertextAndTag.size() < tagLength) return false;
    const Bytes cipher(ciphertextAndTag.begin(), ciphertextAndTag.end() - static_cast<std::ptrdiff_t>(tagLength));
    const Bytes expected(ciphertextAndTag.end() - static_cast<std::ptrdiff_t>(tagLength), ciphertextAndTag.end());
    Bytes tag;
    return CcmCore(key, nonce, aad, cipher, false, tagLength, plaintext, tag, &expected);
}

// ===== RANDOM =====

bool RandomBytes(uint8_t* out, size_t size) {
#if defined(_WIN32)
    return BCryptGenRandom(nullptr, out, static_cast<ULONG>(size), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__)
    arc4random_buf(out, size);
    return true;
#else
    size_t done = 0;
    while (done < size) {
        const ssize_t n = getrandom(out + done, size - done, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        done += static_cast<size_t>(n);
    }
    return true;
#endif
}

Bytes RandomBytes(size_t size) {
    Bytes out(size);
    if (!RandomBytes(out.data(), size)) return {};
    return out;
}

// ===== P-256 =====

namespace P256 {
namespace {

// 256-bit numbers as eight 32-bit limbs, least significant first.
struct U256 {
    uint32_t v[8] = {};
};

U256 FromBytes(const uint8_t* b) {
    U256 x;
    for (int i = 0; i < 8; ++i) {
        const uint8_t* p = b + (7 - i) * 4;
        x.v[i] = (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
                 (static_cast<uint32_t>(p[2]) << 8) | p[3];
    }
    return x;
}

void ToBytes(const U256& x, uint8_t* b) {
    for (int i = 0; i < 8; ++i) {
        uint8_t* p = b + (7 - i) * 4;
        p[0] = static_cast<uint8_t>(x.v[i] >> 24);
        p[1] = static_cast<uint8_t>(x.v[i] >> 16);
        p[2] = static_cast<uint8_t>(x.v[i] >> 8);
        p[3] = static_cast<uint8_t>(x.v[i]);
    }
}

U256 Hex(const char* hex) {
    uint8_t b[32];
    for (int i = 0; i < 32; ++i) {
        auto nibble = [](char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
        b[i] = static_cast<uint8_t>((nibble(hex[i * 2]) << 4) | nibble(hex[i * 2 + 1]));
    }
    return FromBytes(b);
}

int Compare(const U256& a, const U256& b) {
    for (int i = 7; i >= 0; --i) {
        if (a.v[i] != b.v[i]) return a.v[i] < b.v[i] ? -1 : 1;
    }
    return 0;
}

bool IsZero(const U256& a) {
    uint32_t any = 0;
    for (uint32_t limb : a.v) any |= limb;
    return any == 0;
}

uint32_t AddRaw(U256& r, const U256& a, const U256& b) {
    uint64_t carry = 0;
    for (int i = 0; i < 8; ++i) {
        carry += static_cast<uint64_t>(a.v[i]) + b.v[i];
        r.v[i] = static_cast<uint32_t>(carry);
        carry >>= 32;
    }
    return static_cast<uint32_t>(carry);
}

uint32_t SubRaw(U256& r, const U256& a, const U256& b) {
    int64_t borrow = 0;
    for (int i = 0; i < 8; ++i) {
        borrow += static_cast<int64_t>(a.v[i]) - b.v[i];
        r.v[i] = static_cast<uint32_t>(borrow);
        borrow >>= 32;   // arithmetic: 0 or -1
    }
    return static_cast<uint32_t>(-borrow);
}

// Arithmetic modulo an odd m > 2^255, with numbers in Montgomery form (x·R
// mod m, R = 2^256) where a product is involved.
struct Modulus {
    U256 m;
    uint32_t inv = 0;   // -m^-1 mod 2^32
    U256 r1;            // R mod m
    U256 r2;            // R^2 mod m
};

U256 ModAdd(const U256& a, const U256& b, const Modulus& M) {
    U256 r, t;
    const uint32_t carry = AddRaw(r, a, b);
    const uint32_t borrow = SubRaw(t, r, M.m);
    return (carry || !borrow) ? t : r;
}

U256 ModSub(const U256& a, const U256& b, const Modulus& M) {
    U256 r, t;
    const uint32_t borrow = SubRaw(r, a, b);
    AddRaw(t, r, M.m);
    return borrow ? t : r;
}

U256 MontMul(const U256& a, const U256& b, const Modulus& M) {
    uint32_t t[10] = {};
    for (int i = 0; i < 8; ++i) {
        uint64_t c = 0;
        for (int j = 0; j < 8; ++j) {
            c += static_cast<uint64_t>(t[j]) + static_cast<uint64_t>(a.v[j]) * b.v[i];
            t[j] = static_cast<uint32_t>(c);
            c >>= 32;
        }
        c += t[8];
        t[8] = static_cast<uint32_t>(c);
        t[9] = static_cast<uint32_t>(c >> 32);
        const uint32_t q = t[0] * M.inv;
        c = static_cast<uint64_t>(t[0]) + static_cast<uint64_t>(q) * M.m.v[0];
        c >>= 32;
        for (int j = 1; j < 8; ++j) {
            c += static_cast<uint64_t>(t[j]) + static_cast<uint64_t>(q) * M.m.v[j];
            t[j - 1] = static_cast<uint32_t>(c);
            c >>= 32;
        }
        c += t[8];
        t[7] = static_cast<uint32_t>(c);
        t[8] = t[9] + static_cast<uint32_t>(c >> 32);
    }
    U256 r, s;
    std::memcpy(r.v, t, sizeof r.v);
    const uint32_t borrow = SubRaw(s, r, M.m);
    return (t[8] || !borrow) ? s : r;
}

Modulus MakeModulus(const char* hex) {
    Modulus M;
    M.m = Hex(hex);
    uint32_t x = 1;
    for (int i = 0; i < 5; ++i) x *= 2 - M.m.v[0] * x;   // Newton: x = m^-1 mod 2^32
    M.inv = static_cast<uint32_t>(0u - x);
    U256 zero;
    SubRaw(M.r1, zero, M.m);   // 2^256 - m = R mod m, as m > 2^255
    M.r2 = M.r1;
    for (int i = 0; i < 256; ++i) M.r2 = ModAdd(M.r2, M.r2, M);
    return M;
}

const Modulus& P() {
    static const Modulus m = MakeModulus("ffffffff00000001000000000000000000000000ffffffffffffffffffffffff");
    return m;
}
const Modulus& N() {
    static const Modulus m = MakeModulus("ffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551");
    return m;
}

U256 ToMont(const U256& a, const Modulus& M) { return MontMul(a, M.r2, M); }
U256 FromMont(const U256& a, const Modulus& M) {
    U256 one;
    one.v[0] = 1;
    return MontMul(a, one, M);
}

// a^(m-2) in Montgomery form: the inverse, by Fermat (m is prime and public).
U256 MontInverse(const U256& a, const Modulus& M) {
    U256 e, two;
    two.v[0] = 2;
    SubRaw(e, M.m, two);
    U256 result = M.r1;
    for (int i = 255; i >= 0; --i) {
        result = MontMul(result, result, M);
        if ((e.v[i / 32] >> (i % 32)) & 1) result = MontMul(result, a, M);
    }
    return result;
}

// a mod m for a < 2^256: at most one subtraction, as m > 2^255.
U256 Reduce(const U256& a, const Modulus& M) {
    U256 t;
    const uint32_t borrow = SubRaw(t, a, M.m);
    return borrow ? a : t;
}

// Plain (not Montgomery) multiplication and inverse modulo n.
U256 ScalarMul(const U256& a, const U256& b) {
    return MontMul(MontMul(a, b, N()), N().r2, N());
}
U256 ScalarInverse(const U256& a) {
    return FromMont(MontInverse(ToMont(a, N()), N()), N());
}

// ---- points, Jacobian, coordinates in Montgomery form ----

struct Point {
    U256 x, y, z;   // z = 0: the point at infinity
};

bool IsInfinity(const Point& p) { return IsZero(p.z); }

Point Double(const Point& p) {
    if (IsInfinity(p) || IsZero(p.y)) return Point{};
    const Modulus& M = P();
    // dbl-2001-b (a = -3)
    const U256 delta = MontMul(p.z, p.z, M);
    const U256 gamma = MontMul(p.y, p.y, M);
    const U256 beta = MontMul(p.x, gamma, M);
    U256 alpha = MontMul(ModSub(p.x, delta, M), ModAdd(p.x, delta, M), M);
    alpha = ModAdd(ModAdd(alpha, alpha, M), alpha, M);
    U256 beta4 = ModAdd(beta, beta, M);
    beta4 = ModAdd(beta4, beta4, M);
    U256 beta8 = ModAdd(beta4, beta4, M);
    Point r;
    r.x = ModSub(MontMul(alpha, alpha, M), beta8, M);
    const U256 yz = ModAdd(p.y, p.z, M);
    r.z = ModSub(ModSub(MontMul(yz, yz, M), gamma, M), delta, M);
    U256 gamma2 = MontMul(gamma, gamma, M);
    gamma2 = ModAdd(gamma2, gamma2, M);
    gamma2 = ModAdd(gamma2, gamma2, M);
    gamma2 = ModAdd(gamma2, gamma2, M);
    r.y = ModSub(MontMul(alpha, ModSub(beta4, r.x, M), M), gamma2, M);
    return r;
}

Point AddPoints(const Point& a, const Point& b) {
    if (IsInfinity(a)) return b;
    if (IsInfinity(b)) return a;
    const Modulus& M = P();
    // add-2007-bl
    const U256 z1z1 = MontMul(a.z, a.z, M);
    const U256 z2z2 = MontMul(b.z, b.z, M);
    const U256 u1 = MontMul(a.x, z2z2, M);
    const U256 u2 = MontMul(b.x, z1z1, M);
    const U256 s1 = MontMul(MontMul(a.y, b.z, M), z2z2, M);
    const U256 s2 = MontMul(MontMul(b.y, a.z, M), z1z1, M);
    const U256 h = ModSub(u2, u1, M);
    U256 r = ModSub(s2, s1, M);
    if (IsZero(h)) {
        if (IsZero(r)) return Double(a);
        return Point{};
    }
    r = ModAdd(r, r, M);
    const U256 h2 = ModAdd(h, h, M);
    const U256 i = MontMul(h2, h2, M);
    const U256 j = MontMul(h, i, M);
    const U256 v = MontMul(u1, i, M);
    Point out;
    out.x = ModSub(ModSub(MontMul(r, r, M), j, M), ModAdd(v, v, M), M);
    const U256 s1j = MontMul(s1, j, M);
    out.y = ModSub(MontMul(r, ModSub(v, out.x, M), M), ModAdd(s1j, s1j, M), M);
    const U256 zz = ModAdd(a.z, b.z, M);
    out.z = MontMul(ModSub(ModSub(MontMul(zz, zz, M), z1z1, M), z2z2, M), h, M);
    return out;
}

void ConditionalSwap(Point& a, Point& b, uint32_t swap) {
    const uint32_t mask = 0u - swap;
    for (int i = 0; i < 8; ++i) {
        uint32_t t = mask & (a.x.v[i] ^ b.x.v[i]); a.x.v[i] ^= t; b.x.v[i] ^= t;
        t = mask & (a.y.v[i] ^ b.y.v[i]); a.y.v[i] ^= t; b.y.v[i] ^= t;
        t = mask & (a.z.v[i] ^ b.z.v[i]); a.z.v[i] ^= t; b.z.v[i] ^= t;
    }
}

// Montgomery ladder over all 256 bits of k.
Point Multiply(const U256& k, const Point& p) {
    Point r0, r1 = p;
    for (int i = 255; i >= 0; --i) {
        const uint32_t bit = (k.v[i / 32] >> (i % 32)) & 1;
        ConditionalSwap(r0, r1, bit);
        r1 = AddPoints(r0, r1);
        r0 = Double(r0);
        ConditionalSwap(r0, r1, bit);
    }
    return r0;
}

const Point& Generator() {
    static const Point g = [] {
        Point p;
        p.x = ToMont(Hex("6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c296"), P());
        p.y = ToMont(Hex("4fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5"), P());
        p.z = P().r1;
        return p;
    }();
    return g;
}

bool Decode(const Bytes& bytes, Point& out) {
    if (bytes.size() != 65 || bytes[0] != 0x04) return false;
    const U256 x = FromBytes(bytes.data() + 1), y = FromBytes(bytes.data() + 33);
    const Modulus& M = P();
    if (Compare(x, M.m) >= 0 || Compare(y, M.m) >= 0) return false;
    // y^2 = x^3 - 3x + b
    const U256 xm = ToMont(x, M), ym = ToMont(y, M);
    const U256 b = ToMont(Hex("5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b"), M);
    U256 rhs = MontMul(MontMul(xm, xm, M), xm, M);
    rhs = ModSub(rhs, ModAdd(ModAdd(xm, xm, M), xm, M), M);
    rhs = ModAdd(rhs, b, M);
    if (Compare(MontMul(ym, ym, M), rhs) != 0) return false;
    out.x = xm;
    out.y = ym;
    out.z = M.r1;
    return true;
}

bool Encode(const Point& p, Bytes& out) {
    if (IsInfinity(p)) return false;
    const Modulus& M = P();
    const U256 zi = MontInverse(p.z, M);
    const U256 zi2 = MontMul(zi, zi, M);
    const U256 x = FromMont(MontMul(p.x, zi2, M), M);
    const U256 y = FromMont(MontMul(p.y, MontMul(zi2, zi, M), M), M);
    out.assign(65, 0);
    out[0] = 0x04;
    ToBytes(x, out.data() + 1);
    ToBytes(y, out.data() + 33);
    return true;
}

bool ScalarFrom(const Bytes& bytes, U256& out) {
    if (bytes.size() != 32) return false;
    out = FromBytes(bytes.data());
    return !IsZero(out) && Compare(out, N().m) < 0;
}

Bytes ScalarBytes(const U256& k) {
    Bytes out(32);
    ToBytes(k, out.data());
    return out;
}

// RFC 6979 §3.2 with HMAC-SHA256: the nonce for a signature, from the key and
// the message hash alone.
class NonceGenerator {
public:
    NonceGenerator(const Bytes& key, const Bytes& hash) : v(32, 0x01), k(32, 0x00) {
        const Bytes h = ScalarBytes(Reduce(FromBytes(hash.data()), N()));
        Bytes seed = v;
        seed.push_back(0x00);
        seed.insert(seed.end(), key.begin(), key.end());
        seed.insert(seed.end(), h.begin(), h.end());
        k = HmacSha256(k, seed);
        v = HmacSha256(k, v);
        seed = v;
        seed.push_back(0x01);
        seed.insert(seed.end(), key.begin(), key.end());
        seed.insert(seed.end(), h.begin(), h.end());
        k = HmacSha256(k, seed);
        v = HmacSha256(k, v);
    }
    U256 Next() {
        while (true) {
            if (started) {
                Bytes retry = v;
                retry.push_back(0x00);
                k = HmacSha256(k, retry);
                v = HmacSha256(k, v);
            }
            started = true;
            v = HmacSha256(k, v);
            const U256 candidate = FromBytes(v.data());
            if (!IsZero(candidate) && Compare(candidate, N().m) < 0) return candidate;
        }
    }

private:
    Bytes v, k;
    bool started = false;
};

}  // namespace

bool IsValidPoint(const Bytes& point) {
    Point p;
    return Decode(point, p);
}

bool IsValidScalar(const Bytes& scalar) {
    U256 k;
    return ScalarFrom(scalar, k);
}

bool PublicKeyOf(const Bytes& privateKey, Bytes& publicKey) {
    U256 k;
    if (!ScalarFrom(privateKey, k)) return false;
    return Encode(Multiply(k, Generator()), publicKey);
}

Bytes RandomScalar() {
    while (true) {
        Bytes candidate = RandomBytes(32);
        if (candidate.size() != 32) return {};
        if (IsValidScalar(candidate)) return candidate;
    }
}

bool GenerateKey(Bytes& privateKey, Bytes& publicKey) {
    privateKey = RandomScalar();
    return !privateKey.empty() && PublicKeyOf(privateKey, publicKey);
}

bool Ecdh(const Bytes& privateKey, const Bytes& peerPublicKey, Bytes& sharedX) {
    U256 k;
    Point peer;
    if (!ScalarFrom(privateKey, k) || !Decode(peerPublicKey, peer)) return false;
    Bytes encoded;
    if (!Encode(Multiply(k, peer), encoded)) return false;
    sharedX.assign(encoded.begin() + 1, encoded.begin() + 33);
    return true;
}

bool Sign(const Bytes& privateKey, const Bytes& message, Bytes& signature) {
    U256 d;
    if (!ScalarFrom(privateKey, d)) return false;
    const Bytes hash = Sha256Of(message);
    const U256 z = Reduce(FromBytes(hash.data()), N());
    NonceGenerator nonces(privateKey, hash);
    while (true) {
        const U256 k = nonces.Next();
        Bytes kG;
        if (!Encode(Multiply(k, Generator()), kG)) continue;
        const U256 r = Reduce(FromBytes(kG.data() + 1), N());
        if (IsZero(r)) continue;
        const U256 s = ScalarMul(ScalarInverse(k), ModAdd(z, ScalarMul(r, d), N()));
        if (IsZero(s)) continue;
        signature = ScalarBytes(r);
        const Bytes sb = ScalarBytes(s);
        signature.insert(signature.end(), sb.begin(), sb.end());
        return true;
    }
}

bool Verify(const Bytes& publicKey, const Bytes& message, const Bytes& signature) {
    Point q;
    if (signature.size() != 64 || !Decode(publicKey, q)) return false;
    const U256 r = FromBytes(signature.data()), s = FromBytes(signature.data() + 32);
    if (IsZero(r) || IsZero(s) || Compare(r, N().m) >= 0 || Compare(s, N().m) >= 0) return false;
    const Bytes hash = Sha256Of(message);
    const U256 z = Reduce(FromBytes(hash.data()), N());
    const U256 w = ScalarInverse(s);
    const Point sum = AddPoints(Multiply(ScalarMul(z, w), Generator()), Multiply(ScalarMul(r, w), q));
    Bytes encoded;
    if (!Encode(sum, encoded)) return false;
    return Compare(Reduce(FromBytes(encoded.data() + 1), N()), r) == 0;
}

bool Multiply(const Bytes& scalar, const Bytes& point, Bytes& out) {
    U256 k;
    Point p;
    if (!ScalarFrom(scalar, k) || !Decode(point, p)) return false;
    return Encode(Multiply(k, p), out);
}

bool MultiplyBase(const Bytes& scalar, Bytes& out) {
    return PublicKeyOf(scalar, out);
}

bool Add(const Bytes& a, const Bytes& b, Bytes& out) {
    Point pa, pb;
    if (!Decode(a, pa) || !Decode(b, pb)) return false;
    return Encode(AddPoints(pa, pb), out);
}

bool Negate(const Bytes& point, Bytes& out) {
    Point p;
    if (!Decode(point, p)) return false;
    out = point;
    U256 y = FromBytes(point.data() + 33), negY;
    SubRaw(negY, P().m, y);
    ToBytes(negY, out.data() + 33);
    return true;
}

Bytes ReduceScalar(const Bytes& bigEndian) {
    if (bigEndian.size() > 64) return {};
    Bytes padded(64 - bigEndian.size(), 0);
    padded.insert(padded.end(), bigEndian.begin(), bigEndian.end());
    // high·2^256 + low, with 2^256 ≡ R: high·R mod n = MontMul(high, R^2).
    const U256 high = Reduce(FromBytes(padded.data()), N());
    const U256 low = Reduce(FromBytes(padded.data() + 32), N());
    return ScalarBytes(ModAdd(MontMul(high, N().r2, N()), low, N()));
}

Bytes SignatureToDer(const Bytes& raw64) {
    if (raw64.size() != 64) return {};
    auto integer = [](const uint8_t* p) {
        size_t start = 0;
        while (start < 31 && p[start] == 0) ++start;
        Bytes v;
        if (p[start] & 0x80) v.push_back(0);
        v.insert(v.end(), p + start, p + 32);
        Bytes out = {0x02, static_cast<uint8_t>(v.size())};
        out.insert(out.end(), v.begin(), v.end());
        return out;
    };
    const Bytes r = integer(raw64.data()), s = integer(raw64.data() + 32);
    Bytes out = {0x30, static_cast<uint8_t>(r.size() + s.size())};
    out.insert(out.end(), r.begin(), r.end());
    out.insert(out.end(), s.begin(), s.end());
    return out;
}

bool SignatureFromDer(const Bytes& der, Bytes& raw64) {
    if (der.size() < 8 || der[0] != 0x30 || der[1] != der.size() - 2) return false;
    raw64.assign(64, 0);
    size_t at = 2;
    for (int part = 0; part < 2; ++part) {
        if (at + 2 > der.size() || der[at] != 0x02) return false;
        size_t length = der[at + 1];
        at += 2;
        if (at + length > der.size() || length == 0) return false;
        const uint8_t* p = der.data() + at;
        size_t n = length;
        while (n > 32 && *p == 0) { ++p; --n; }
        if (n > 32) return false;
        std::memcpy(raw64.data() + part * 32 + (32 - n), p, n);
        at += length;
    }
    return at == der.size();
}

}  // namespace P256

}  // namespace MatterCrypto
}  // namespace SmartHome
}  // namespace UltraCanvas
