// ZWaveSecurityCrypto.cpp
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "ZWaveSecurityCrypto.h"
#include "MatterCrypto.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveSecurity {

// ===== AES =====

Bytes AesEncryptBlock(const Bytes& key, const Bytes& block) {
    Bytes out(16, 0);
    if (key.size() != 16 || block.size() != 16) return {};
    MatterCrypto::Aes128EncryptBlock(key.data(), block.data(), out.data());
    return out;
}

Bytes AesOfb(const Bytes& key, const Bytes& iv, const Bytes& data) {
    if (key.size() != 16 || iv.size() != 16) return {};
    Bytes out(data.size());
    uint8_t stream[16];
    std::memcpy(stream, iv.data(), 16);
    for (size_t i = 0; i < data.size(); ++i) {
        if (i % 16 == 0) MatterCrypto::Aes128EncryptBlock(key.data(), stream, stream);
        out[i] = static_cast<uint8_t>(data[i] ^ stream[i % 16]);
    }
    return out;
}

namespace {

void ShiftLeft(const uint8_t in[16], uint8_t out[16]) {
    uint8_t carry = 0;
    for (int i = 15; i >= 0; --i) {
        const uint8_t b = in[i];
        out[i] = static_cast<uint8_t>((b << 1) | carry);
        carry = static_cast<uint8_t>(b >> 7);
    }
}

}  // namespace

Bytes AesCmac(const Bytes& key, const Bytes& message) {
    if (key.size() != 16) return {};
    // Subkeys (RFC 4493 2.3).
    uint8_t l[16] = {}, k1[16], k2[16];
    const uint8_t zero[16] = {};
    MatterCrypto::Aes128EncryptBlock(key.data(), zero, l);
    ShiftLeft(l, k1);
    if (l[0] & 0x80) k1[15] ^= 0x87;
    ShiftLeft(k1, k2);
    if (k1[0] & 0x80) k2[15] ^= 0x87;

    const size_t n = message.empty() ? 1 : (message.size() + 15) / 16;
    const bool complete = !message.empty() && message.size() % 16 == 0;
    uint8_t x[16] = {};
    for (size_t block = 0; block < n; ++block) {
        uint8_t m[16] = {};
        const size_t offset = block * 16;
        const size_t take = std::min<size_t>(16, message.size() - std::min(offset, message.size()));
        if (take > 0) std::memcpy(m, message.data() + offset, take);
        if (block == n - 1) {
            if (complete) {
                for (int i = 0; i < 16; ++i) m[i] ^= k1[i];
            } else {
                m[take] = 0x80;
                for (int i = 0; i < 16; ++i) m[i] ^= k2[i];
            }
        }
        for (int i = 0; i < 16; ++i) x[i] ^= m[i];
        MatterCrypto::Aes128EncryptBlock(key.data(), x, x);
    }
    return Bytes(x, x + 16);
}

Bytes AesCcmEncrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& plaintext) {
    return MatterCrypto::AesCcmEncrypt(key, nonce, aad, plaintext, 8);
}

bool AesCcmDecrypt(const Bytes& key, const Bytes& nonce, const Bytes& aad, const Bytes& ciphertextAndTag,
                   Bytes& plaintext) {
    return MatterCrypto::AesCcmDecrypt(key, nonce, aad, ciphertextAndTag, plaintext, 8);
}

bool RandomBytes(uint8_t* out, size_t size) { return MatterCrypto::RandomBytes(out, size); }
Bytes RandomBytes(size_t size) { return MatterCrypto::RandomBytes(size); }

// ===== S0 =====

S0Keys DeriveS0Keys(const Bytes& networkKey) {
    S0Keys keys;
    keys.Encryption = AesEncryptBlock(networkKey, Bytes(16, 0xAA));
    keys.Authentication = AesEncryptBlock(networkKey, Bytes(16, 0x55));
    return keys;
}

Bytes S0Mac(const Bytes& authKey, const Bytes& data) {
    if (authKey.size() != 16) return {};
    uint8_t x[16] = {};
    const size_t blocks = std::max<size_t>(1, (data.size() + 15) / 16);
    for (size_t block = 0; block < blocks; ++block) {
        for (size_t i = 0; i < 16; ++i) {
            const size_t at = block * 16 + i;
            if (at < data.size()) x[i] ^= data[at];
        }
        MatterCrypto::Aes128EncryptBlock(authKey.data(), x, x);
    }
    return Bytes(x, x + 8);
}

// ===== X25519 =====
// Field elements mod 2^255 - 19 as sixteen signed 16-bit limbs in int64_t,
// adapted from TweetNaCl's crypto_scalarmult (public domain; see
// THIRD_PARTY_LICENSES.md).

namespace {

using Fe = int64_t[16];

void Carry(Fe o) {
    for (int i = 0; i < 16; ++i) {
        o[i] += (int64_t{1} << 16);
        const int64_t c = o[i] >> 16;   // arithmetic shift
        if (i < 15) o[i + 1] += c - 1;
        else o[0] += 38 * (c - 1);
        o[i] -= c * 65536;
    }
}

void Select(Fe p, Fe q, int64_t bit) {
    const int64_t mask = ~(bit - 1);
    for (int i = 0; i < 16; ++i) {
        const int64_t t = mask & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}

void Pack(uint8_t out[32], const Fe n) {
    Fe t, m;
    for (int i = 0; i < 16; ++i) t[i] = n[i];
    Carry(t);
    Carry(t);
    Carry(t);
    for (int j = 0; j < 2; ++j) {
        m[0] = t[0] - 0xffed;
        for (int i = 1; i < 15; ++i) {
            m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
            m[i - 1] &= 0xffff;
        }
        m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
        const int64_t borrow = (m[15] >> 16) & 1;
        m[14] &= 0xffff;
        Select(t, m, 1 - borrow);
    }
    for (int i = 0; i < 16; ++i) {
        out[2 * i] = static_cast<uint8_t>(t[i] & 0xff);
        out[2 * i + 1] = static_cast<uint8_t>((t[i] >> 8) & 0xff);
    }
}

void Unpack(Fe o, const uint8_t n[32]) {
    for (int i = 0; i < 16; ++i) o[i] = n[2 * i] + (static_cast<int64_t>(n[2 * i + 1]) << 8);
    o[15] &= 0x7fff;
}

void Add(Fe o, const Fe a, const Fe b) {
    for (int i = 0; i < 16; ++i) o[i] = a[i] + b[i];
}

void Sub(Fe o, const Fe a, const Fe b) {
    for (int i = 0; i < 16; ++i) o[i] = a[i] - b[i];
}

void Mul(Fe o, const Fe a, const Fe b) {
    int64_t t[31] = {};
    for (int i = 0; i < 16; ++i)
        for (int j = 0; j < 16; ++j) t[i + j] += a[i] * b[j];
    for (int i = 0; i < 15; ++i) t[i] += 38 * t[i + 16];
    for (int i = 0; i < 16; ++i) o[i] = t[i];
    Carry(o);
    Carry(o);
}

void Square(Fe o, const Fe a) { Mul(o, a, a); }

void Invert(Fe o, const Fe in) {
    Fe c;
    for (int i = 0; i < 16; ++i) c[i] = in[i];
    for (int a = 253; a >= 0; --a) {
        Square(c, c);
        if (a != 2 && a != 4) Mul(c, c, in);
    }
    for (int i = 0; i < 16; ++i) o[i] = c[i];
}

void ScalarMult(uint8_t q[32], const uint8_t n[32], const uint8_t p[32]) {
    static const Fe k121665 = {0xDB41, 1};
    uint8_t z[32];
    std::memcpy(z, n, 32);
    z[31] = static_cast<uint8_t>((n[31] & 127) | 64);
    z[0] &= 248;
    Fe x, a = {}, b, c = {}, d = {}, e, f;
    Unpack(x, p);
    for (int i = 0; i < 16; ++i) b[i] = x[i];
    a[0] = d[0] = 1;
    for (int i = 254; i >= 0; --i) {
        const int64_t r = (z[i >> 3] >> (i & 7)) & 1;
        Select(a, b, r);
        Select(c, d, r);
        Add(e, a, c);
        Sub(a, a, c);
        Add(c, b, d);
        Sub(b, b, d);
        Square(d, e);
        Square(f, a);
        Mul(a, c, a);
        Mul(c, b, e);
        Add(e, a, c);
        Sub(a, a, c);
        Square(b, a);
        Sub(c, d, f);
        Mul(a, c, k121665);
        Add(a, a, d);
        Mul(c, c, a);   // z2 = E * (AA + a24 * E)
        Mul(a, d, f);   // x2 = AA * BB
        Mul(d, b, x);   // z3 = x1 * (DA - CB)^2
        Square(b, e);   // x3 = (DA + CB)^2
        Select(a, b, r);
        Select(c, d, r);
    }
    Invert(c, c);
    Mul(a, a, c);
    Pack(q, a);
}

}  // namespace

bool X25519(const Bytes& privateKey, const Bytes& peerPublicKey, Bytes& shared) {
    shared.clear();
    if (privateKey.size() != 32 || peerPublicKey.size() != 32) return false;
    uint8_t out[32];
    ScalarMult(out, privateKey.data(), peerPublicKey.data());
    uint8_t any = 0;
    for (uint8_t b : out) any |= b;
    if (any == 0) return false;
    shared.assign(out, out + 32);
    return true;
}

Bytes X25519PublicKey(const Bytes& privateKey) {
    if (privateKey.size() != 32) return {};
    uint8_t base[32] = {9};
    uint8_t out[32];
    ScalarMult(out, privateKey.data(), base);
    return Bytes(out, out + 32);
}

void X25519KeyPair(Bytes& privateKey, Bytes& publicKey) {
    privateKey = RandomBytes(32);
    publicKey = X25519PublicKey(privateKey);
}

// ===== S2 key derivation =====

namespace {

Bytes Concat(std::initializer_list<const Bytes*> parts) {
    Bytes out;
    for (const Bytes* p : parts) out.insert(out.end(), p->begin(), p->end());
    return out;
}

// T1 = CMAC(key, c x 15 || 01), Tn = CMAC(key, Tn-1 || c x 15 || n)
std::vector<Bytes> Expand(const Bytes& key, uint8_t constant, int count) {
    std::vector<Bytes> out;
    Bytes previous;
    for (int n = 1; n <= count; ++n) {
        Bytes input = previous;
        input.insert(input.end(), 15, constant);
        input.push_back(static_cast<uint8_t>(n));
        previous = AesCmac(key, input);
        out.push_back(previous);
    }
    return out;
}

}  // namespace

Bytes ComputePrk(const Bytes& sharedSecret, const Bytes& publicKeyA, const Bytes& publicKeyB) {
    return AesCmac(Bytes(16, 0x33), Concat({&sharedSecret, &publicKeyA, &publicKeyB}));
}

S2Keys DeriveTempKeys(const Bytes& prk) {
    const auto t = Expand(prk, 0x88, 3);
    S2Keys keys;
    keys.KeyCcm = t[0];
    keys.PersonalizationString = Concat({&t[1], &t[2]});
    return keys;
}

S2Keys DeriveNetworkKeys(const Bytes& networkKey) {
    const auto t = Expand(networkKey, 0x55, 4);
    S2Keys keys;
    keys.KeyCcm = t[0];
    keys.PersonalizationString = Concat({&t[1], &t[2]});
    keys.KeyMpan = t[3];
    return keys;
}

Bytes ComputeNoncePrk(const Bytes& senderEntropy, const Bytes& receiverEntropy) {
    return AesCmac(Bytes(16, 0x26), Concat({&senderEntropy, &receiverEntropy}));
}

Bytes DeriveMei(const Bytes& noncePrk) {
    Bytes first(15, 0x88);
    first.push_back(0x00);
    first.insert(first.end(), 15, 0x88);
    first.push_back(0x01);
    const Bytes t1 = AesCmac(noncePrk, first);
    Bytes second = t1;
    second.insert(second.end(), 15, 0x88);
    second.push_back(0x02);
    const Bytes t2 = AesCmac(noncePrk, second);
    return Concat({&t1, &t2});
}

// ===== CTR_DRBG =====

namespace {

void Increment(uint8_t v[16]) {
    for (int i = 15; i >= 0; --i) {
        if (++v[i] != 0) break;
    }
}

}  // namespace

void CtrDrbg::Update(const uint8_t* provided) {
    uint8_t temp[32];
    for (int block = 0; block < 2; ++block) {
        Increment(v);
        MatterCrypto::Aes128EncryptBlock(key, v, temp + 16 * block);
    }
    if (provided) {
        for (int i = 0; i < 32; ++i) temp[i] ^= provided[i];
    }
    std::memcpy(key, temp, 16);
    std::memcpy(v, temp + 16, 16);
}

void CtrDrbg::Init(const Bytes& entropy32, const Bytes& personalization32) {
    std::memset(key, 0, sizeof key);
    std::memset(v, 0, sizeof v);
    uint8_t seed[32] = {};
    for (size_t i = 0; i < 32 && i < entropy32.size(); ++i) seed[i] = entropy32[i];
    for (size_t i = 0; i < 32 && i < personalization32.size(); ++i) seed[i] ^= personalization32[i];
    Update(seed);
}

Bytes CtrDrbg::Generate(size_t length) {
    Bytes out;
    out.reserve((length + 15) / 16 * 16);
    while (out.size() < length) {
        Increment(v);
        uint8_t block[16];
        MatterCrypto::Aes128EncryptBlock(key, v, block);
        out.insert(out.end(), block, block + 16);
    }
    Update(nullptr);
    out.resize(length);
    return out;
}

std::string DskToString(const Bytes& dsk16) {
    std::string out;
    for (size_t i = 0; i + 1 < dsk16.size() && i < 16; i += 2) {
        const unsigned value = (static_cast<unsigned>(dsk16[i]) << 8) | dsk16[i + 1];
        char group[8];
        std::snprintf(group, sizeof group, "%05u", value);
        if (!out.empty()) out += '-';
        out += group;
    }
    return out;
}

}  // namespace ZWaveSecurity
}  // namespace SmartHome
}  // namespace UltraCanvas
