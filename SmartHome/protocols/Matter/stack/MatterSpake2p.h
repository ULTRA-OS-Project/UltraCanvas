// MatterSpake2p.h
// SPAKE2+ on P-256 as Matter's PASE uses it (Matter Core Specification,
// section 3.10): the commissioner (prover) and the device (verifier) agree a
// session key from the setup passcode without either sending it. The
// verifier side is here too - it is what a device holds, and what this
// program hands a device when it opens a commissioning window for another
// controller.
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include "MatterCrypto.h"

namespace UltraCanvas {
namespace SmartHome {
namespace MatterSpake2p {

using MatterCrypto::Bytes;

// w0 and w1 (32 bytes each) from the passcode, its PBKDF2 salt and count.
bool ComputeW0W1(uint32_t passcode, const Bytes& salt, uint32_t iterations, Bytes& w0, Bytes& w1);
// w0 and L = w1·G, the pair a device keeps instead of the passcode.
bool ComputeVerifier(uint32_t passcode, const Bytes& salt, uint32_t iterations, Bytes& w0, Bytes& L);

// SHA-256 of "CHIP PAKE V1 Commissioning" and the two PBKDF parameter
// messages, the context both sides fold into the transcript.
Bytes Context(const Bytes& pbkdfParamRequest, const Bytes& pbkdfParamResponse);

struct Result {
    Bytes Ke;          // 16 bytes: the shared secret the session keys come from
    Bytes ConfirmA;    // cA = HMAC(KcA, Y), the prover's confirmation
    Bytes ConfirmB;    // cB = HMAC(KcB, X), the verifier's confirmation
};

class Prover {
public:
    Prover(const Bytes& context, const Bytes& w0, const Bytes& w1) : context(context), w0(w0), w1(w1) {}
    // X = x·G + w0·M with a random x; `fixedX` is for tests only.
    bool Start(Bytes& X, const Bytes& fixedX = {});
    // From the verifier's Y; the caller checks ConfirmB against what the
    // verifier sent and then sends ConfirmA.
    bool Finish(const Bytes& Y, Result& out);

private:
    Bytes context, w0, w1, x, X;
};

class Verifier {
public:
    Verifier(const Bytes& context, const Bytes& w0, const Bytes& L) : context(context), w0(w0), L(L) {}
    // Y = y·G + w0·N from the prover's X, and the confirmations.
    bool Respond(const Bytes& X, Bytes& Y, Result& out, const Bytes& fixedY = {});

private:
    Bytes context, w0, L;
};

// Ke into I2R key, R2I key and the attestation challenge (16 bytes each).
void SessionKeys(const Bytes& Ke, Bytes& i2r, Bytes& r2i, Bytes& attestationChallenge);

}  // namespace MatterSpake2p
}  // namespace SmartHome
}  // namespace UltraCanvas
