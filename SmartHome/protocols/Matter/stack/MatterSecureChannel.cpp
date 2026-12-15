// MatterSecureChannel.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "MatterSecureChannel.h"

#include "MatterCrypto.h"
#include "MatterSpake2p.h"
#include "MatterTlv.h"

#include <algorithm>

namespace UltraCanvas {
namespace SmartHome {
namespace MatterSecureChannel {

namespace T = MatterTlv;
using namespace MatterMessage;
using MatterCrypto::Bytes;

namespace {

Bytes Text(const char* s) { return Bytes(s, s + std::char_traits<char>::length(s)); }

Bytes Concat(std::initializer_list<const Bytes*> parts) {
    Bytes out;
    for (const Bytes* p : parts) out.insert(out.end(), p->begin(), p->end());
    return out;
}

void Put64(Bytes& out, uint64_t v) {
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

// Expects the closing StatusReport of a handshake to say success.
bool ExpectSuccess(MatterExchange& exchange, std::string& error) {
    MatterReceived message;
    if (!exchange.Receive(message, kStepTimeoutMs, error)) return false;
    StatusReport report;
    if (message.Header.ProtocolId != Protocol::SecureChannel || message.Header.Opcode != SecureChannel::StatusReport ||
        !DecodeStatusReport(message.Payload, report)) {
        error = "the device ended the handshake with an unexpected message";
        return false;
    }
    if (!report.IsSuccess()) {
        error = DescribeStatusReport(report);
        return false;
    }
    return true;
}

// Ends a failed handshake on the device's side too.
void SendFailure(MatterExchange& exchange, uint16_t protocolCode) {
    StatusReport report;
    report.GeneralCode = 1;
    report.ProtocolId = Protocol::SecureChannel;
    report.ProtocolCode = protocolCode;
    exchange.Send(Protocol::SecureChannel, SecureChannel::StatusReport, EncodeStatusReport(report));
}

void ApplySessionParameters(const T::Element* parameters, MatterSession& session) {
    if (!parameters) return;
    uint64_t active = 0;
    if (parameters->GetUInt(2, active)) session.ActiveIntervalMs = ActiveIntervalFrom(active);
}

}  // namespace

uint32_t ActiveIntervalFrom(uint64_t activeMs) {
    // The specification caps both intervals at an hour; a device asking for
    // more than a few seconds is a sleepy one, and is waited for that long.
    if (activeMs == 0) return 300;
    return static_cast<uint32_t>(std::min<uint64_t>(activeMs, 3600000));
}

bool EstablishPase(MatterTransport& transport, const MatterAddress& peer, uint32_t passcode,
                   std::shared_ptr<MatterSession>& out, std::string& error) {
    auto unsecured = transport.NewUnsecuredSession(peer);
    struct Cleanup {
        MatterTransport& t;
        std::shared_ptr<MatterSession> s;
        ~Cleanup() { t.RemoveSession(s); }
    } cleanup{transport, unsecured};
    auto exchange = transport.NewExchange(unsecured);

    const uint16_t localSessionId = transport.AllocateSessionId();
    const Bytes initiatorRandom = MatterCrypto::RandomBytes(32);
    const Bytes request = T::Encode(T::Struct(T::Anonymous, {T::Octets(1, initiatorRandom), T::UInt(2, localSessionId),
                                                             T::UInt(3, 0), T::Boolean(4, false)}));
    if (!exchange->Send(Protocol::SecureChannel, SecureChannel::PbkdfParamRequest, request)) {
        error = "the device's address cannot be reached";
        return false;
    }
    Bytes response;
    if (!exchange->Expect(Protocol::SecureChannel, SecureChannel::PbkdfParamResponse, response, kStepTimeoutMs, error))
        return false;
    T::Element r;
    Bytes echoed, salt;
    uint64_t peerSessionId = 0, iterations = 0;
    if (!T::Decode(response, r) || !r.GetOctets(1, echoed) || echoed != initiatorRandom || !r.GetUInt(3, peerSessionId)) {
        error = "the device's answer to PASE cannot be read";
        return false;
    }
    const T::Element* pbkdf = r.Find(4);
    if (!pbkdf || !pbkdf->GetUInt(1, iterations) || !pbkdf->GetOctets(2, salt) || iterations < 1000 ||
        iterations > 100000 || salt.size() < 16 || salt.size() > 32) {
        error = "the device sent PASE parameters outside what Matter allows";
        return false;
    }
    ApplySessionParameters(r.Find(5), *unsecured);

    Bytes w0, w1;
    MatterSpake2p::ComputeW0W1(passcode, salt, static_cast<uint32_t>(iterations), w0, w1);
    MatterSpake2p::Prover prover(MatterSpake2p::Context(request, response), w0, w1);
    Bytes X;
    if (!prover.Start(X)) {
        error = "PASE could not start";
        return false;
    }
    if (!exchange->Send(Protocol::SecureChannel, SecureChannel::Pake1,
                        T::Encode(T::Struct(T::Anonymous, {T::Octets(1, X)})))) {
        error = "the device stopped answering";
        return false;
    }
    Bytes pake2;
    if (!exchange->Expect(Protocol::SecureChannel, SecureChannel::Pake2, pake2, kStepTimeoutMs, error)) return false;
    T::Element p2;
    Bytes Y, cB;
    MatterSpake2p::Result result;
    if (!T::Decode(pake2, p2) || !p2.GetOctets(1, Y) || !p2.GetOctets(2, cB) || !prover.Finish(Y, result)) {
        error = "the device's PASE answer cannot be read";
        SendFailure(*exchange, 2);
        return false;
    }
    if (cB != result.ConfirmB) {
        error = "the setup code is not this device's";
        SendFailure(*exchange, 2);
        return false;
    }
    if (!exchange->Send(Protocol::SecureChannel, SecureChannel::Pake3,
                        T::Encode(T::Struct(T::Anonymous, {T::Octets(1, result.ConfirmA)})))) {
        error = "the device stopped answering";
        return false;
    }
    if (!ExpectSuccess(*exchange, error)) {
        if (error.find("parameter") != std::string::npos) error = "the setup code is not this device's";
        return false;
    }
    exchange->Close();

    auto session = std::make_shared<MatterSession>();
    session->LocalSessionId = localSessionId;
    session->PeerSessionId = static_cast<uint16_t>(peerSessionId);
    session->Peer = peer;
    session->ActiveIntervalMs = unsecured->ActiveIntervalMs;
    MatterSpake2p::SessionKeys(result.Ke, session->EncryptKey, session->DecryptKey, session->AttestationChallenge);
    transport.AddSecureSession(session);
    out = session;
    return true;
}

bool EstablishCase(MatterTransport& transport, const MatterAddress& peer, const MatterFabricKeys& fabric,
                   uint64_t peerNodeId, std::shared_ptr<MatterSession>& out, std::string& error) {
    auto unsecured = transport.NewUnsecuredSession(peer);
    struct Cleanup {
        MatterTransport& t;
        std::shared_ptr<MatterSession> s;
        ~Cleanup() { t.RemoveSession(s); }
    } cleanup{transport, unsecured};
    auto exchange = transport.NewExchange(unsecured);

    const Bytes ipk = fabric.OperationalIpk();
    const uint16_t localSessionId = transport.AllocateSessionId();
    const Bytes initiatorRandom = MatterCrypto::RandomBytes(32);
    Bytes ephemeralPrivate, ephemeralPublic;
    if (!MatterCrypto::P256::GenerateKey(ephemeralPrivate, ephemeralPublic)) {
        error = "no key could be made for CASE";
        return false;
    }
    Bytes destinationMessage = Concat({&initiatorRandom, &fabric.RootPublicKey});
    Put64(destinationMessage, fabric.FabricId);
    Put64(destinationMessage, peerNodeId);
    const Bytes destinationId = MatterCrypto::HmacSha256(ipk, destinationMessage);

    const Bytes sigma1 = T::Encode(T::Struct(T::Anonymous, {T::Octets(1, initiatorRandom), T::UInt(2, localSessionId),
                                                            T::Octets(3, destinationId), T::Octets(4, ephemeralPublic)}));
    if (!exchange->Send(Protocol::SecureChannel, SecureChannel::Sigma1, sigma1)) {
        error = "the device's address cannot be reached";
        return false;
    }
    Bytes sigma2;
    if (!exchange->Expect(Protocol::SecureChannel, SecureChannel::Sigma2, sigma2, kStepTimeoutMs, error)) return false;

    T::Element s2;
    Bytes responderRandom, responderPublic, encrypted2;
    uint64_t peerSessionId = 0;
    if (!T::Decode(sigma2, s2) || !s2.GetOctets(1, responderRandom) || !s2.GetUInt(2, peerSessionId) ||
        !s2.GetOctets(3, responderPublic) || !s2.GetOctets(4, encrypted2) || responderRandom.size() != 32) {
        error = "the device's CASE answer cannot be read";
        SendFailure(*exchange, 2);
        return false;
    }
    ApplySessionParameters(s2.Find(5), *unsecured);
    Bytes shared;
    if (!MatterCrypto::P256::Ecdh(ephemeralPrivate, responderPublic, shared)) {
        error = "the device's CASE key is not valid";
        SendFailure(*exchange, 2);
        return false;
    }

    const Bytes sigma1Hash = MatterCrypto::Sha256Of(sigma1);
    const Bytes s2kSalt = Concat({&ipk, &responderRandom, &responderPublic, &sigma1Hash});
    const Bytes s2k = MatterCrypto::Hkdf(shared, s2kSalt, Text("Sigma2"), 16);
    Bytes tbe2;
    if (!MatterCrypto::AesCcmDecrypt(s2k, Text("NCASE_Sigma2N"), {}, encrypted2, tbe2)) {
        error = "the device is not on this controller's fabric";
        SendFailure(*exchange, 2);
        return false;
    }
    T::Element tbe2Data;
    Bytes responderNoc, responderIcac, signature2;
    if (!T::Decode(tbe2, tbe2Data) || !tbe2Data.GetOctets(1, responderNoc) || !tbe2Data.GetOctets(3, signature2)) {
        error = "the device's CASE answer cannot be read";
        SendFailure(*exchange, 2);
        return false;
    }
    tbe2Data.GetOctets(2, responderIcac);
    MatterCertificate noc;
    if (!fabric.VerifyNoc(responderNoc, responderIcac, peerNodeId, noc, error)) {
        SendFailure(*exchange, 2);
        return false;
    }
    T::Element tbs2 = T::Struct(T::Anonymous, {T::Octets(1, responderNoc)});
    if (!responderIcac.empty()) tbs2.Add(T::Octets(2, responderIcac));
    tbs2.Add(T::Octets(3, responderPublic));
    tbs2.Add(T::Octets(4, ephemeralPublic));
    if (!MatterCrypto::P256::Verify(noc.PublicKey, T::Encode(tbs2), signature2)) {
        error = "the device's CASE signature does not check out";
        SendFailure(*exchange, 2);
        return false;
    }

    // Sigma3: this controller's certificate and signature.
    Bytes signature3;
    const Bytes tbs3 = T::Encode(T::Struct(T::Anonymous, {T::Octets(1, fabric.NodeCert), T::Octets(3, ephemeralPublic),
                                                          T::Octets(4, responderPublic)}));
    if (!MatterCrypto::P256::Sign(fabric.NodePrivateKey, tbs3, signature3)) {
        error = "CASE could not be signed";
        return false;
    }
    const Bytes tbe3 = T::Encode(T::Struct(T::Anonymous, {T::Octets(1, fabric.NodeCert), T::Octets(3, signature3)}));
    MatterCrypto::Sha256 transcript12;
    transcript12.Update(sigma1);
    transcript12.Update(sigma2);
    const Bytes hash12 = transcript12.Final();
    const Bytes s3k = MatterCrypto::Hkdf(shared, Concat({&ipk, &hash12}), Text("Sigma3"), 16);
    const Bytes encrypted3 = MatterCrypto::AesCcmEncrypt(s3k, Text("NCASE_Sigma3N"), {}, tbe3);
    const Bytes sigma3 = T::Encode(T::Struct(T::Anonymous, {T::Octets(1, encrypted3)}));
    if (!exchange->Send(Protocol::SecureChannel, SecureChannel::Sigma3, sigma3)) {
        error = "the device stopped answering";
        return false;
    }
    if (!ExpectSuccess(*exchange, error)) return false;
    exchange->Close();

    MatterCrypto::Sha256 transcript123;
    transcript123.Update(sigma1);
    transcript123.Update(sigma2);
    transcript123.Update(sigma3);
    const Bytes hash123 = transcript123.Final();
    const Bytes keys = MatterCrypto::Hkdf(shared, Concat({&ipk, &hash123}), Text("SessionKeys"), 48);

    auto session = std::make_shared<MatterSession>();
    session->LocalSessionId = localSessionId;
    session->PeerSessionId = static_cast<uint16_t>(peerSessionId);
    session->LocalNodeId = fabric.NodeId;
    session->PeerNodeId = peerNodeId;
    session->Peer = peer;
    session->ActiveIntervalMs = unsecured->ActiveIntervalMs;
    session->EncryptKey.assign(keys.begin(), keys.begin() + 16);
    session->DecryptKey.assign(keys.begin() + 16, keys.begin() + 32);
    session->AttestationChallenge.assign(keys.begin() + 32, keys.end());
    transport.AddSecureSession(session);
    out = session;
    return true;
}

}  // namespace MatterSecureChannel
}  // namespace SmartHome
}  // namespace UltraCanvas
