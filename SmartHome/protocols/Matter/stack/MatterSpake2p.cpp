// MatterSpake2p.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "MatterSpake2p.h"

#include <cstring>

namespace UltraCanvas {
namespace SmartHome {
namespace MatterSpake2p {

using namespace MatterCrypto;

namespace {

// The specification's fixed points M and N (section 3.10), uncompressed.
const uint8_t kM[65] = {
    0x04, 0x88, 0x6e, 0x2f, 0x97, 0xac, 0xe4, 0x6e, 0x55, 0xba, 0x9d,
    0xd7, 0x24, 0x25, 0x79, 0xf2, 0x99, 0x3b, 0x64, 0xe1, 0x6e, 0xf3,
    0xdc, 0xab, 0x95, 0xaf, 0xd4, 0x97, 0x33, 0x3d, 0x8f, 0xa1, 0x2f,
    0x5f, 0xf3, 0x55, 0x16, 0x3e, 0x43, 0xce, 0x22, 0x4e, 0x0b, 0x0e,
    0x65, 0xff, 0x02, 0xac, 0x8e, 0x5c, 0x7b, 0xe0, 0x94, 0x19, 0xc7,
    0x85, 0xe0, 0xca, 0x54, 0x7d, 0x55, 0xa1, 0x2e, 0x2d, 0x20};
const uint8_t kN[65] = {
    0x04, 0xd8, 0xbb, 0xd6, 0xc6, 0x39, 0xc6, 0x29, 0x37, 0xb0, 0x4d,
    0x99, 0x7f, 0x38, 0xc3, 0x77, 0x07, 0x19, 0xc6, 0x29, 0xd7, 0x01,
    0x4d, 0x49, 0xa2, 0x4b, 0x4f, 0x98, 0xba, 0xa1, 0x29, 0x2b, 0x49,
    0x07, 0xd6, 0x0a, 0xa6, 0xbf, 0xad, 0xe4, 0x50, 0x08, 0xa6, 0x36,
    0x33, 0x7f, 0x51, 0x68, 0xc6, 0x4d, 0x9b, 0xd3, 0x60, 0x34, 0x80,
    0x8c, 0xd5, 0x64, 0x49, 0x0b, 0x1e, 0x65, 0x6e, 0xdb, 0xe7};

const Bytes& PointM() {
    static const Bytes m(kM, kM + 65);
    return m;
}

const Bytes& PointN() {
    static const Bytes n(kN, kN + 65);
    return n;
}

void AddToTranscript(Sha256& hash, const Bytes& data) {
    uint8_t length[8];
    uint64_t n = data.size();
    for (int i = 0; i < 8; ++i) length[i] = static_cast<uint8_t>(n >> (8 * i));
    hash.Update(length, 8);
    hash.Update(data);
}

bool Confirmations(const Bytes& context, const Bytes& X, const Bytes& Y, const Bytes& Z, const Bytes& V,
                   const Bytes& w0, Result& out) {
    Sha256 tt;
    AddToTranscript(tt, context);
    AddToTranscript(tt, {});   // prover identity: empty
    AddToTranscript(tt, {});   // verifier identity: empty
    AddToTranscript(tt, PointM());
    AddToTranscript(tt, PointN());
    AddToTranscript(tt, X);
    AddToTranscript(tt, Y);
    AddToTranscript(tt, Z);
    AddToTranscript(tt, V);
    AddToTranscript(tt, w0);
    const Bytes hash = tt.Final();
    const Bytes ka(hash.begin(), hash.begin() + 16);
    out.Ke.assign(hash.begin() + 16, hash.end());
    static const char kConfirm[] = "ConfirmationKeys";
    const Bytes kc = Hkdf(ka, {}, Bytes(kConfirm, kConfirm + sizeof kConfirm - 1), 32);
    out.ConfirmA = HmacSha256(Bytes(kc.begin(), kc.begin() + 16), Y);
    out.ConfirmB = HmacSha256(Bytes(kc.begin() + 16, kc.end()), X);
    return true;
}

// point - w0·base, the blinding each side takes off the other's share.
bool Unblind(const Bytes& point, const Bytes& w0, const Bytes& base, Bytes& out) {
    Bytes blind, negated;
    return P256::Multiply(w0, base, blind) && P256::Negate(blind, negated) && P256::Add(point, negated, out);
}

}  // namespace

bool ComputeW0W1(uint32_t passcode, const Bytes& salt, uint32_t iterations, Bytes& w0, Bytes& w1) {
    const Bytes pin = {static_cast<uint8_t>(passcode), static_cast<uint8_t>(passcode >> 8),
                       static_cast<uint8_t>(passcode >> 16), static_cast<uint8_t>(passcode >> 24)};
    const Bytes ws = Pbkdf2Sha256(pin, salt, iterations, 80);
    w0 = P256::ReduceScalar(Bytes(ws.begin(), ws.begin() + 40));
    w1 = P256::ReduceScalar(Bytes(ws.begin() + 40, ws.end()));
    return true;
}

bool ComputeVerifier(uint32_t passcode, const Bytes& salt, uint32_t iterations, Bytes& w0, Bytes& L) {
    Bytes w1;
    return ComputeW0W1(passcode, salt, iterations, w0, w1) && P256::MultiplyBase(w1, L);
}

Bytes Context(const Bytes& pbkdfParamRequest, const Bytes& pbkdfParamResponse) {
    static const char kPrefix[] = "CHIP PAKE V1 Commissioning";
    Sha256 hash;
    hash.Update(reinterpret_cast<const uint8_t*>(kPrefix), sizeof kPrefix - 1);
    hash.Update(pbkdfParamRequest);
    hash.Update(pbkdfParamResponse);
    return hash.Final();
}

bool Prover::Start(Bytes& outX, const Bytes& fixedX) {
    x = fixedX.empty() ? P256::RandomScalar() : fixedX;
    Bytes xG, w0M;
    if (!P256::MultiplyBase(x, xG) || !P256::Multiply(w0, PointM(), w0M) || !P256::Add(xG, w0M, X)) return false;
    outX = X;
    return true;
}

bool Prover::Finish(const Bytes& Y, Result& out) {
    if (X.empty() || !P256::IsValidPoint(Y)) return false;
    Bytes unblinded, Z, V;
    if (!Unblind(Y, w0, PointN(), unblinded)) return false;
    if (!P256::Multiply(x, unblinded, Z) || !P256::Multiply(w1, unblinded, V)) return false;
    return Confirmations(context, X, Y, Z, V, w0, out);
}

bool Verifier::Respond(const Bytes& X, Bytes& Y, Result& out, const Bytes& fixedY) {
    if (!P256::IsValidPoint(X) || !P256::IsValidPoint(L)) return false;
    const Bytes y = fixedY.empty() ? P256::RandomScalar() : fixedY;
    Bytes yG, w0N;
    if (!P256::MultiplyBase(y, yG) || !P256::Multiply(w0, PointN(), w0N) || !P256::Add(yG, w0N, Y)) return false;
    Bytes unblinded, Z, V;
    if (!Unblind(X, w0, PointM(), unblinded)) return false;
    if (!P256::Multiply(y, unblinded, Z) || !P256::Multiply(y, L, V)) return false;
    return Confirmations(context, X, Y, Z, V, w0, out);
}

void SessionKeys(const Bytes& Ke, Bytes& i2r, Bytes& r2i, Bytes& attestationChallenge) {
    static const char kInfo[] = "SessionKeys";
    const Bytes keys = Hkdf(Ke, {}, Bytes(kInfo, kInfo + sizeof kInfo - 1), 48);
    i2r.assign(keys.begin(), keys.begin() + 16);
    r2i.assign(keys.begin() + 16, keys.begin() + 32);
    attestationChallenge.assign(keys.begin() + 32, keys.end());
}

}  // namespace MatterSpake2p
}  // namespace SmartHome
}  // namespace UltraCanvas
