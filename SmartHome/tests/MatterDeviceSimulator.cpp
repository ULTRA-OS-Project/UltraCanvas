// MatterDeviceSimulator.cpp
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "MatterDeviceSimulator.h"

#include "MatterAttestation.h"
#include "MatterCertificate.h"
#include "MatterCrypto.h"
#include "MatterSpake2p.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace UltraCanvas {
namespace SmartHome {

namespace T = MatterTlv;
using namespace MatterMessage;

namespace {

constexpr uint32_t kRevisionTag = 0xFF;
constexpr uint16_t kRoot = 0;
constexpr uint16_t kLight = 1;
constexpr int kStepMs = 10000;
constexpr size_t kChunkBudget = 900;   // TLV bytes of attribute reports per message

namespace Cluster {
constexpr uint32_t Identify = 0x0003;
constexpr uint32_t OnOff = 0x0006;
constexpr uint32_t Descriptor = 0x001D;
constexpr uint32_t Binding = 0x001E;
constexpr uint32_t AccessControl = 0x001F;
constexpr uint32_t BasicInformation = 0x0028;
constexpr uint32_t GeneralCommissioning = 0x0030;
constexpr uint32_t AdministratorCommissioning = 0x003C;
constexpr uint32_t OperationalCredentials = 0x003E;
}  // namespace Cluster

namespace ImStatus {
constexpr uint8_t Ok = 0x00;
constexpr uint8_t Failure = 0x01;
constexpr uint8_t InvalidAction = 0x80;
constexpr uint8_t UnsupportedCommand = 0x81;
constexpr uint8_t InvalidCommand = 0x85;
constexpr uint8_t UnsupportedAttribute = 0x86;
constexpr uint8_t ConstraintError = 0x87;
constexpr uint8_t UnsupportedWrite = 0x88;
constexpr uint8_t ResourceExhausted = 0x89;
constexpr uint8_t InvalidDataType = 0x8D;
constexpr uint8_t UnsupportedAccess = 0x7E;
constexpr uint8_t UnsupportedEndpoint = 0x7F;
constexpr uint8_t UnsupportedCluster = 0xC3;
constexpr uint8_t NeedsTimedInteraction = 0xC6;
constexpr uint8_t FailsafeRequired = 0xCA;
}  // namespace ImStatus

T::Element Revision() { return T::UInt(kRevisionTag, 11); }

MatterBytes Concat(std::initializer_list<const MatterBytes*> parts) {
    MatterBytes out;
    for (const MatterBytes* p : parts) out.insert(out.end(), p->begin(), p->end());
    return out;
}

MatterBytes Text(const char* s) { return MatterBytes(s, s + std::char_traits<char>::length(s)); }

void Put64(MatterBytes& out, uint64_t v) {
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

void SendStatus(MatterExchange& exchange, uint16_t general, uint16_t protocolCode) {
    StatusReport report;
    report.GeneralCode = general;
    report.ProtocolId = Protocol::SecureChannel;
    report.ProtocolCode = protocolCode;
    exchange.Send(Protocol::SecureChannel, SecureChannel::StatusReport, EncodeStatusReport(report));
}

bool SendImStatus(MatterExchange& exchange, uint8_t status) {
    return exchange.Send(Protocol::InteractionModel, InteractionModel::StatusResponse,
                         T::Encode(T::Struct(T::Anonymous, {T::UInt(0, status), Revision()})));
}

bool ExpectImStatus(MatterExchange& exchange) {
    MatterReceived reply;
    std::string error;
    if (!exchange.Receive(reply, kStepMs, error)) return false;
    T::Element status;
    uint64_t code = 1;
    return reply.Header.ProtocolId == Protocol::InteractionModel &&
           reply.Header.Opcode == InteractionModel::StatusResponse && T::Decode(reply.Payload, status) &&
           status.GetUInt(0, code) && code == 0;
}

T::Element Path(uint32_t tag, uint16_t endpoint, uint32_t cluster, uint32_t attribute) {
    return T::List(tag, {T::UInt(2, endpoint), T::UInt(3, cluster), T::UInt(4, attribute)});
}

T::Element CommandPath(uint32_t tag, uint16_t endpoint, uint32_t cluster, uint32_t command) {
    return T::List(tag, {T::UInt(0, endpoint), T::UInt(1, cluster), T::UInt(2, command)});
}

namespace Privilege {
constexpr uint8_t View = 1;
constexpr uint8_t Operate = 3;
constexpr uint8_t Manage = 4;
constexpr uint8_t Administer = 5;
}  // namespace Privilege

// Lists whose entries belong to one fabric each (their 0xFE field).
bool FabricScoped(uint32_t cluster, uint32_t attribute) {
    return (cluster == Cluster::AccessControl && attribute == 0) || (cluster == Cluster::Binding && attribute == 0) ||
           (cluster == Cluster::OperationalCredentials && (attribute == 0 || attribute == 1));
}

// What acting on a cluster takes: the commissioning and access clusters
// administer the device, the rest operate it.
uint8_t RequiredPrivilege(uint32_t cluster) {
    switch (cluster) {
        case Cluster::GeneralCommissioning:
        case Cluster::OperationalCredentials:
        case Cluster::AdministratorCommissioning:
        case Cluster::AccessControl: return Privilege::Administer;
        default: return Privilege::Operate;
    }
}

std::tuple<uint16_t, uint32_t, uint32_t> ReadPath(const T::Element& path) {
    uint64_t e = 0xFFFF, c = 0xFFFFFFFF, a = 0xFFFFFFFF;
    path.GetUInt(2, e);
    path.GetUInt(3, c);
    path.GetUInt(4, a);
    return {static_cast<uint16_t>(e), static_cast<uint32_t>(c), static_cast<uint32_t>(a)};
}

// ---- a PKCS#10 request, the way a device makes one for its operational key ----

MatterBytes Der(uint8_t tag, const MatterBytes& content) {
    MatterBytes out{tag};
    const size_t n = content.size();
    if (n < 0x80) out.push_back(static_cast<uint8_t>(n));
    else if (n <= 0xFF) { out.push_back(0x81); out.push_back(static_cast<uint8_t>(n)); }
    else { out.push_back(0x82); out.push_back(static_cast<uint8_t>(n >> 8)); out.push_back(static_cast<uint8_t>(n)); }
    out.insert(out.end(), content.begin(), content.end());
    return out;
}

MatterBytes Seq(std::initializer_list<MatterBytes> parts) {
    MatterBytes content;
    for (const auto& p : parts) content.insert(content.end(), p.begin(), p.end());
    return Der(0x30, content);
}

MatterBytes MakeCsr(const MatterBytes& privateKey, const MatterBytes& publicKey) {
    const MatterBytes ecPublicKey = Der(0x06, {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01});
    const MatterBytes prime256v1 = Der(0x06, {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07});
    MatterBytes bits{0x00};
    bits.insert(bits.end(), publicKey.begin(), publicKey.end());
    const MatterBytes organisation = Der(0x0c, Text("CSR"));
    const MatterBytes subject = Seq({Der(0x31, Seq({Der(0x06, {0x55, 0x04, 0x0a}), organisation}))});
    const MatterBytes info = Seq({Der(0x02, {0x00}), subject, Seq({Seq({ecPublicKey, prime256v1}), Der(0x03, bits)}),
                                  Der(0xA0, {})});
    MatterBytes raw;
    MatterCrypto::P256::Sign(privateKey, info, raw);
    MatterBytes signature{0x00};
    const MatterBytes der = MatterCrypto::P256::SignatureToDer(raw);
    signature.insert(signature.end(), der.begin(), der.end());
    return Seq({info, Seq({Der(0x06, {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x04, 0x03, 0x02})}), Der(0x03, signature)});
}

}  // namespace

// ===== LIFE =====

MatterDeviceSimulator::MatterDeviceSimulator(Options o) : options(std::move(o)) {
    if (options.CdVendorId == 0) options.CdVendorId = options.VendorId;
    if (options.CdProductIds.empty()) options.CdProductIds.push_back(options.ProductId);
}

MatterDeviceSimulator::~MatterDeviceSimulator() { Stop(); }

bool MatterDeviceSimulator::Start(std::string& error) {
    auto certs = MatterCert::FromPem(options.DacPem);
    if (!certs.empty()) dac = certs.front();
    certs = MatterCert::FromPem(options.PaiPem);
    if (!certs.empty()) pai = certs.front();
    salt = MatterCrypto::RandomBytes(32);
    if (!MatterSpake2p::ComputeVerifier(options.Passcode, salt, iterations, w0, L)) {
        error = "no verifier";
        return false;
    }

    // Endpoint 0, the root node.
    auto set = [&](uint16_t e, uint32_t c, uint32_t a, T::Element v) {
        attributes[{e, c, a}] = T::Tagged(T::Anonymous, std::move(v));
        dataVersions[{e, c}] = 1;
    };
    auto list = [](std::initializer_list<uint64_t> values) {
        T::Element a = T::Array(T::Anonymous);
        for (uint64_t v : values) a.Add(T::UInt(T::Anonymous, v));
        return a;
    };
    set(kRoot, Cluster::Descriptor, 0, T::Array(T::Anonymous, {T::Struct(T::Anonymous, {T::UInt(0, 0x0016), T::UInt(1, 1)})}));
    set(kRoot, Cluster::Descriptor, 1,
        list({Cluster::Descriptor, Cluster::AccessControl, Cluster::BasicInformation, Cluster::GeneralCommissioning,
              Cluster::AdministratorCommissioning, Cluster::OperationalCredentials}));
    set(kRoot, Cluster::Descriptor, 2, list({}));
    set(kRoot, Cluster::Descriptor, 3, list({kLight}));
    set(kRoot, Cluster::BasicInformation, 0x00, T::UInt(0, 17));
    set(kRoot, Cluster::BasicInformation, 0x01, T::Str(0, options.VendorName));
    set(kRoot, Cluster::BasicInformation, 0x02, T::UInt(0, options.VendorId));
    set(kRoot, Cluster::BasicInformation, 0x03, T::Str(0, options.ProductName));
    set(kRoot, Cluster::BasicInformation, 0x04, T::UInt(0, options.ProductId));
    set(kRoot, Cluster::BasicInformation, 0x05, T::Str(0, ""));
    set(kRoot, Cluster::BasicInformation, 0x06, T::Str(0, "XX"));
    set(kRoot, Cluster::BasicInformation, 0x09, T::UInt(0, 1));
    set(kRoot, Cluster::BasicInformation, 0x0A, T::Str(0, "1.0.0"));
    set(kRoot, Cluster::BasicInformation, 0x0F, T::Str(0, options.SerialNumber));
    set(kRoot, Cluster::GeneralCommissioning, 0, T::UInt(0, 0));
    set(kRoot, Cluster::GeneralCommissioning, 1, T::Struct(T::Anonymous, {T::UInt(0, 60), T::UInt(1, 900)}));
    set(kRoot, Cluster::GeneralCommissioning, 2, T::UInt(0, 0));
    set(kRoot, Cluster::GeneralCommissioning, 3, T::UInt(0, 2));
    set(kRoot, Cluster::GeneralCommissioning, 4, T::Boolean(0, true));
    set(kRoot, Cluster::AdministratorCommissioning, 0, T::UInt(0, 0));
    set(kRoot, Cluster::OperationalCredentials, 2, T::UInt(0, 5));
    set(kRoot, Cluster::AccessControl, 0, T::Array(T::Anonymous));
    set(kRoot, Cluster::AccessControl, 2, T::UInt(0, 4));   // SubjectsPerAccessControlEntry
    set(kRoot, Cluster::AccessControl, 3, T::UInt(0, 3));   // TargetsPerAccessControlEntry
    set(kRoot, Cluster::AccessControl, 4, T::UInt(0, 4));   // AccessControlEntriesPerFabric
    RefreshFabricAttributes();
    // Endpoint 1, the light.
    set(kLight, Cluster::Descriptor, 0, T::Array(T::Anonymous, {T::Struct(T::Anonymous, {T::UInt(0, 0x0100), T::UInt(1, 3)})}));
    if (options.OnOffClient) {
        set(kLight, Cluster::Descriptor, 1, list({Cluster::Identify, Cluster::OnOff, Cluster::Descriptor, Cluster::Binding}));
        set(kLight, Cluster::Descriptor, 2, list({Cluster::OnOff}));
        set(kLight, Cluster::Binding, 0, T::Array(T::Anonymous));
    } else {
        set(kLight, Cluster::Descriptor, 1, list({Cluster::Identify, Cluster::OnOff, Cluster::Descriptor}));
        set(kLight, Cluster::Descriptor, 2, list({}));
    }
    set(kLight, Cluster::Descriptor, 3, list({}));
    set(kLight, Cluster::Identify, 0, T::UInt(0, 0));
    set(kLight, Cluster::Identify, 1, T::UInt(0, 0));
    set(kLight, Cluster::OnOff, 0, T::Boolean(0, false));
    // Every cluster's revision.
    std::vector<std::pair<uint16_t, uint32_t>> clusters;
    for (const auto& [key, value] : dataVersions) clusters.push_back(key);
    for (const auto& [e, c] : clusters) set(e, c, 0xFFFD, T::UInt(0, 1));

    transport.SetAcceptsSessions(true);
    transport.SetUnsolicitedHandler([this](std::shared_ptr<MatterExchange> exchange, MatterReceived message) {
        OnUnsolicited(std::move(exchange), std::move(message));
    });
    return transport.Open(error);
}

void MatterDeviceSimulator::Stop() {
    transport.Close();
    std::lock_guard<std::mutex> lock(mutex);
    subscriptions.clear();
    handshakeSessions.clear();
}

void MatterDeviceSimulator::Log(const std::string& text) const {
    static const bool enabled = std::getenv("MATTER_SIM_LOG") != nullptr;
    if (enabled) std::fprintf(stderr, "[device] %s\n", text.c_str());
}

bool MatterDeviceSimulator::IsOn() const {
    std::lock_guard<std::mutex> lock(mutex);
    auto it = attributes.find({kLight, Cluster::OnOff, 0});
    return it != attributes.end() && it->second.Boolean;
}

void MatterDeviceSimulator::SetOn(bool on) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        SetAttribute(kLight, Cluster::OnOff, 0, T::Boolean(0, on));
    }
    ReportChange(kLight, Cluster::OnOff, 0);
}

std::string MatterDeviceSimulator::NodeLabel() const {
    std::lock_guard<std::mutex> lock(mutex);
    auto it = attributes.find({kRoot, Cluster::BasicInformation, 5});
    return it != attributes.end() ? it->second.Text() : std::string();
}

size_t MatterDeviceSimulator::FabricCount() const {
    std::lock_guard<std::mutex> lock(mutex);
    return fabrics.size();
}

bool MatterDeviceSimulator::CommissioningWindowOpen() const {
    std::lock_guard<std::mutex> lock(mutex);
    return windowOpen;
}

std::vector<std::string> MatterDeviceSimulator::Commands() const {
    std::lock_guard<std::mutex> lock(mutex);
    return commands;
}

// ===== MESSAGES =====

void MatterDeviceSimulator::OnUnsolicited(std::shared_ptr<MatterExchange> exchange, MatterReceived message) {
    const auto session = exchange->Session();
    if (!session->Secure) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            handshakeSessions.push_back(session);
        }
        if (message.Header.ProtocolId != Protocol::SecureChannel) return;
        if (message.Header.Opcode == SecureChannel::PbkdfParamRequest) AnswerPase(*exchange, message.Payload);
        else if (message.Header.Opcode == SecureChannel::Sigma1) AnswerCase(*exchange, message.Payload);
        return;
    }
    if (message.Header.ProtocolId == Protocol::InteractionModel) AnswerInteraction(*exchange, message);
}

// ===== PASE =====

void MatterDeviceSimulator::AnswerPase(MatterExchange& exchange, const MatterBytes& request) {
    T::Element r;
    MatterBytes initiatorRandom;
    uint64_t initiatorSession = 0;
    bool hasParameters = false;
    CertBytes verifierW0, verifierL, saltNow;
    uint32_t iterationsNow;
    bool open;
    {
        std::lock_guard<std::mutex> lock(mutex);
        verifierW0 = w0;
        verifierL = L;
        saltNow = salt;
        iterationsNow = iterations;
        open = windowOpen;
    }
    if (!T::Decode(request, r) || !r.GetOctets(1, initiatorRandom) || !r.GetUInt(2, initiatorSession)) {
        SendStatus(exchange, 1, 2);
        return;
    }
    r.GetBool(4, hasParameters);
    if (!open) {
        Log("PASE refused: the commissioning window is closed");
        SendStatus(exchange, 1, 2);
        return;
    }
    const uint16_t localSession = transport.AllocateSessionId();
    T::Element response = T::Struct(T::Anonymous, {T::Octets(1, initiatorRandom), T::Octets(2, MatterCrypto::RandomBytes(32)),
                                                   T::UInt(3, localSession)});
    if (!hasParameters)
        response.Add(T::Struct(4, {T::UInt(1, iterationsNow), T::Octets(2, saltNow)}));
    const MatterBytes responseBytes = T::Encode(response);
    std::string error;
    MatterBytes pake1, pake3;
    if (!exchange.Send(Protocol::SecureChannel, SecureChannel::PbkdfParamResponse, responseBytes) ||
        !exchange.Expect(Protocol::SecureChannel, SecureChannel::Pake1, pake1, kStepMs, error)) {
        Log("PASE: " + error);
        return;
    }
    T::Element p1;
    MatterBytes X, Y;
    MatterSpake2p::Result result;
    MatterSpake2p::Verifier verifier(MatterSpake2p::Context(request, responseBytes), verifierW0, verifierL);
    if (!T::Decode(pake1, p1) || !p1.GetOctets(1, X) || !verifier.Respond(X, Y, result)) {
        SendStatus(exchange, 1, 2);
        return;
    }
    if (!exchange.Send(Protocol::SecureChannel, SecureChannel::Pake2,
                       T::Encode(T::Struct(T::Anonymous, {T::Octets(1, Y), T::Octets(2, result.ConfirmB)}))) ||
        !exchange.Expect(Protocol::SecureChannel, SecureChannel::Pake3, pake3, kStepMs, error)) {
        Log("PASE: " + error);
        return;
    }
    T::Element p3;
    MatterBytes confirmA;
    if (!T::Decode(pake3, p3) || !p3.GetOctets(1, confirmA) || confirmA != result.ConfirmA) {
        Log("PASE: the controller's confirmation does not match");
        SendStatus(exchange, 1, 2);
        return;
    }
    auto session = std::make_shared<MatterSession>();
    session->LocalSessionId = localSession;
    session->PeerSessionId = static_cast<uint16_t>(initiatorSession);
    session->Peer = exchange.Session()->Peer;
    MatterBytes i2r, r2i;
    MatterSpake2p::SessionKeys(result.Ke, i2r, r2i, session->AttestationChallenge);
    session->EncryptKey = r2i;
    session->DecryptKey = i2r;
    transport.AddSecureSession(session);   // before the answer: the controller talks at once
    SendStatus(exchange, 0, 0);
    Log("PASE established");
}

// ===== CASE =====

void MatterDeviceSimulator::AnswerCase(MatterExchange& exchange, const MatterBytes& sigma1) {
    T::Element s1;
    MatterBytes initiatorRandom, destinationId, initiatorEphemeral;
    uint64_t initiatorSession = 0;
    if (!T::Decode(sigma1, s1) || !s1.GetOctets(1, initiatorRandom) || !s1.GetUInt(2, initiatorSession) ||
        !s1.GetOctets(3, destinationId) || !s1.GetOctets(4, initiatorEphemeral)) {
        SendStatus(exchange, 1, 2);
        return;
    }
    Fabric fabric;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& f : fabrics) {
            MatterBytes message = Concat({&initiatorRandom, &f.Keys.RootPublicKey});
            Put64(message, f.Keys.FabricId);
            Put64(message, f.NodeId);
            if (MatterCrypto::HmacSha256(f.Keys.OperationalIpk(), message) == destinationId) {
                fabric = f;
                found = true;
                break;
            }
        }
    }
    if (!found) {
        Log("CASE refused: no fabric of this device is the one asked for");
        SendStatus(exchange, 1, 1);   // NO_SHARED_TRUST_ROOTS
        return;
    }
    const MatterBytes ipk = fabric.Keys.OperationalIpk();
    MatterBytes ephemeralPrivate, ephemeralPublic, shared;
    if (!MatterCrypto::P256::GenerateKey(ephemeralPrivate, ephemeralPublic) ||
        !MatterCrypto::P256::Ecdh(ephemeralPrivate, initiatorEphemeral, shared)) {
        SendStatus(exchange, 1, 2);
        return;
    }
    const MatterBytes responderRandom = MatterCrypto::RandomBytes(32);
    const uint16_t localSession = transport.AllocateSessionId();
    MatterBytes signature2;
    MatterCrypto::P256::Sign(fabric.OperationalPrivateKey,
                             T::Encode(T::Struct(T::Anonymous, {T::Octets(1, fabric.Noc), T::Octets(3, ephemeralPublic),
                                                                T::Octets(4, initiatorEphemeral)})),
                             signature2);
    const MatterBytes tbe2 = T::Encode(T::Struct(T::Anonymous, {T::Octets(1, fabric.Noc), T::Octets(3, signature2),
                                                                T::Octets(4, MatterCrypto::RandomBytes(16))}));
    const MatterBytes sigma1Hash = MatterCrypto::Sha256Of(sigma1);
    const MatterBytes s2k = MatterCrypto::Hkdf(shared, Concat({&ipk, &responderRandom, &ephemeralPublic, &sigma1Hash}),
                                               Text("Sigma2"), 16);
    const MatterBytes sigma2 = T::Encode(T::Struct(
        T::Anonymous, {T::Octets(1, responderRandom), T::UInt(2, localSession), T::Octets(3, ephemeralPublic),
                       T::Octets(4, MatterCrypto::AesCcmEncrypt(s2k, Text("NCASE_Sigma2N"), {}, tbe2))}));
    std::string error;
    MatterBytes sigma3;
    if (!exchange.Send(Protocol::SecureChannel, SecureChannel::Sigma2, sigma2) ||
        !exchange.Expect(Protocol::SecureChannel, SecureChannel::Sigma3, sigma3, kStepMs, error)) {
        Log("CASE: " + error);
        return;
    }
    MatterCrypto::Sha256 transcript12;
    transcript12.Update(sigma1);
    transcript12.Update(sigma2);
    const MatterBytes hash12 = transcript12.Final();
    const MatterBytes s3k = MatterCrypto::Hkdf(shared, Concat({&ipk, &hash12}), Text("Sigma3"), 16);
    T::Element s3, tbe3;
    MatterBytes encrypted3, plain3, initiatorNoc, initiatorIcac, signature3;
    MatterCertificate noc;
    if (!T::Decode(sigma3, s3) || !s3.GetOctets(1, encrypted3) ||
        !MatterCrypto::AesCcmDecrypt(s3k, Text("NCASE_Sigma3N"), {}, encrypted3, plain3) || !T::Decode(plain3, tbe3) ||
        !tbe3.GetOctets(1, initiatorNoc) || !tbe3.GetOctets(3, signature3)) {
        Log("CASE: Sigma3 cannot be read");
        SendStatus(exchange, 1, 2);
        return;
    }
    tbe3.GetOctets(2, initiatorIcac);
    T::Element tbs3 = T::Struct(T::Anonymous, {T::Octets(1, initiatorNoc)});
    if (!initiatorIcac.empty()) tbs3.Add(T::Octets(2, initiatorIcac));
    tbs3.Add(T::Octets(3, initiatorEphemeral));
    tbs3.Add(T::Octets(4, ephemeralPublic));
    if (!fabric.Keys.VerifyNoc(initiatorNoc, initiatorIcac, fabric.AdminNodeId, noc, error) ||
        !MatterCrypto::P256::Verify(noc.PublicKey, T::Encode(tbs3), signature3)) {
        Log("CASE: the controller is not who it says (" + error + ")");
        SendStatus(exchange, 1, 2);
        return;
    }
    MatterCrypto::Sha256 transcript123;
    transcript123.Update(sigma1);
    transcript123.Update(sigma2);
    transcript123.Update(sigma3);
    const MatterBytes hash123 = transcript123.Final();
    const MatterBytes keys = MatterCrypto::Hkdf(shared, Concat({&ipk, &hash123}), Text("SessionKeys"), 48);
    auto session = std::make_shared<MatterSession>();
    session->LocalSessionId = localSession;
    session->PeerSessionId = static_cast<uint16_t>(initiatorSession);
    session->LocalNodeId = fabric.NodeId;
    session->PeerNodeId = fabric.AdminNodeId;
    session->Peer = exchange.Session()->Peer;
    session->DecryptKey.assign(keys.begin(), keys.begin() + 16);
    session->EncryptKey.assign(keys.begin() + 16, keys.begin() + 32);
    session->AttestationChallenge.assign(keys.begin() + 32, keys.end());
    {
        std::lock_guard<std::mutex> lock(mutex);
        sessionFabric.emplace_back(session, fabric.Index);
    }
    transport.AddSecureSession(session);
    SendStatus(exchange, 0, 0);
    Log("CASE established on fabric " + std::to_string(fabric.Index));
}

MatterDeviceSimulator::Fabric* MatterDeviceSimulator::FabricOf(const std::shared_ptr<MatterSession>& session) {
    // The mutex is held.
    for (const auto& [weak, index] : sessionFabric) {
        if (weak.lock() != session) continue;
        for (auto& f : fabrics) if (f.Index == index) return &f;
    }
    return nullptr;
}

// ===== INTERACTION MODEL =====

void MatterDeviceSimulator::AnswerInteraction(MatterExchange& exchange, const MatterReceived& first) {
    Log("IM opcode " + std::to_string(first.Header.Opcode) + " on session " +
        std::to_string(exchange.Session()->LocalSessionId));
    T::Element request;
    if (!T::Decode(first.Payload, request)) {
        SendImStatus(exchange, ImStatus::InvalidAction);
        return;
    }
    switch (first.Header.Opcode) {
        case InteractionModel::ReadRequest: Read(exchange, request, false); break;
        case InteractionModel::SubscribeRequest: Read(exchange, request, true); break;
        case InteractionModel::InvokeRequest: Invoke(exchange, request, false); break;
        case InteractionModel::WriteRequest: Write(exchange, request, false); break;
        case InteractionModel::TimedRequest: {
            // Granted; the action it announces follows on this exchange.
            if (!SendImStatus(exchange, ImStatus::Ok)) return;
            MatterReceived next;
            std::string error;
            T::Element action;
            if (!exchange.Receive(next, kStepMs, error) || !T::Decode(next.Payload, action)) return;
            if (next.Header.Opcode == InteractionModel::InvokeRequest) Invoke(exchange, action, true);
            else if (next.Header.Opcode == InteractionModel::WriteRequest) Write(exchange, action, true);
            else SendImStatus(exchange, ImStatus::InvalidAction);
            break;
        }
        default: break;
    }
}

std::vector<T::Element> MatterDeviceSimulator::Reports(const std::vector<Key>& paths,
                                                       const std::shared_ptr<MatterSession>& session,
                                                       bool fabricFiltered) const {
    // The mutex is held.
    std::vector<T::Element> reports;
    uint8_t currentFabric = 0;
    for (const auto& [weak, index] : sessionFabric)
        if (weak.lock() == session) currentFabric = index;
    for (const auto& [endpoint, cluster, attribute] : paths) {
        const bool concrete = endpoint != 0xFFFF && cluster != 0xFFFFFFFF && attribute != 0xFFFFFFFF;
        bool any = false;
        for (const auto& [key, value] : attributes) {
            const auto& [e, c, a] = key;
            if ((endpoint != 0xFFFF && e != endpoint) || (cluster != 0xFFFFFFFF && c != cluster) ||
                (attribute != 0xFFFFFFFF && a != attribute))
                continue;
            any = true;
            T::Element data = value;
            if (c == Cluster::OperationalCredentials && a == 5) data = T::UInt(T::Anonymous, currentFabric);
            if (fabricFiltered && FabricScoped(c, a)) {
                T::Element mine = T::Array(T::Anonymous);
                for (const auto& item : data.Items) {
                    uint64_t index = 0;
                    if (item.GetUInt(0xFE, index) && index == currentFabric) mine.Add(item);
                }
                data = mine;
            }
            const uint32_t version = dataVersions.at({e, c});
            auto report = [&](T::Element path, const T::Element& v) {
                return T::Struct(T::Anonymous, {T::Struct(1, {T::UInt(0, version), std::move(path), T::Tagged(2, v)})});
            };
            if (data.ElementType == T::Type::Array && T::Encode(data).size() > kChunkBudget / 2) {
                // Too long for one message: an empty list, then its items
                // one by one (ListIndex null: append), as devices send them.
                reports.push_back(report(Path(1, e, c, a), T::Array(T::Anonymous)));
                for (const auto& item : data.Items) {
                    T::Element path = Path(1, e, c, a);
                    path.Add(T::Null(5));
                    reports.push_back(report(std::move(path), item));
                }
            } else {
                reports.push_back(report(Path(1, e, c, a), data));
            }
        }
        if (!any && concrete) {
            bool endpointExists = false, clusterExists = false;
            for (const auto& [key, value] : attributes) {
                endpointExists = endpointExists || std::get<0>(key) == endpoint;
                clusterExists = clusterExists || (std::get<0>(key) == endpoint && std::get<1>(key) == cluster);
            }
            const uint8_t status = !endpointExists  ? ImStatus::UnsupportedEndpoint
                                   : !clusterExists ? ImStatus::UnsupportedCluster
                                                    : ImStatus::UnsupportedAttribute;
            reports.push_back(T::Struct(T::Anonymous, {T::Struct(0, {Path(0, endpoint, cluster, attribute),
                                                                     T::Struct(1, {T::UInt(0, status)})})}));
        }
    }
    return reports;
}

bool MatterDeviceSimulator::SendReports(MatterExchange& exchange, const uint32_t* subscriptionId,
                                        const std::vector<T::Element>& reports, bool suppressResponse) {
    // Messages stay under the size a UDP datagram may have (1280 bytes, the
    // IPv6 minimum): the rest follows in further chunks, each answered.
    size_t next = 0;
    do {
        T::Element message = T::Struct(T::Anonymous);
        if (subscriptionId) message.Add(T::UInt(0, *subscriptionId));
        T::Element list = T::Array(1);
        size_t size = 0;
        while (next < reports.size()) {
            const size_t itemSize = T::Encode(reports[next]).size();
            if (!list.Items.empty() && size + itemSize > kChunkBudget) break;
            list.Add(reports[next++]);
            size += itemSize;
        }
        message.Add(list);
        const bool more = next < reports.size();
        if (more) message.Add(T::Boolean(3, true));
        if (!more && suppressResponse) message.Add(T::Boolean(4, true));
        message.Add(Revision());
        if (!exchange.Send(Protocol::InteractionModel, InteractionModel::ReportData, T::Encode(message))) return false;
        if ((more || !suppressResponse) && !ExpectImStatus(exchange)) return false;
    } while (next < reports.size());
    return true;
}

void MatterDeviceSimulator::Read(MatterExchange& exchange, const T::Element& request, bool subscribe) {
    std::vector<Key> paths;
    if (const T::Element* list = request.Find(subscribe ? 3 : 0))
        for (const auto& p : list->Items) paths.push_back(ReadPath(p));
    std::vector<T::Element> reports;
    uint32_t id = 0;
    uint64_t maxInterval = 60;
    bool filtered = true;
    request.GetBool(subscribe ? 7 : 3, filtered);
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (subscribe) {
            id = nextSubscriptionId++;
            request.GetUInt(2, maxInterval);
        }
        reports = Reports(paths, exchange.Session(), filtered);
    }
    if (!SendReports(exchange, subscribe ? &id : nullptr, reports, !subscribe) || !subscribe) return;
    if (!exchange.Send(Protocol::InteractionModel, InteractionModel::SubscribeResponse,
                       T::Encode(T::Struct(T::Anonymous, {T::UInt(0, id), T::UInt(2, maxInterval), Revision()}))))
        return;
    bool keep = false;
    request.GetBool(0, keep);
    std::lock_guard<std::mutex> lock(mutex);
    const auto session = exchange.Session();
    if (!keep) {
        // KeepSubscriptions false: this one replaces the subscriber's others
        // (the same node on the same fabric).
        const Fabric* fabric = FabricOf(session);
        subscriptions.erase(std::remove_if(subscriptions.begin(), subscriptions.end(),
                                           [&](const Subscription& s) {
                                               return s.Session->PeerNodeId == session->PeerNodeId &&
                                                      FabricOf(s.Session) == fabric;
                                           }),
                            subscriptions.end());
    }
    subscriptions.push_back({id, session, paths, filtered});
    Log("subscription " + std::to_string(id));
}

void MatterDeviceSimulator::Invoke(MatterExchange& exchange, const T::Element& request, bool timed) {
    T::Element responses = T::Array(1);
    std::vector<Key> changed;
    const T::Element* list = request.Find(2);
    if (!list) {
        SendImStatus(exchange, ImStatus::InvalidAction);
        return;
    }
    bool onOffBefore = IsOn();
    for (const auto& command : list->Items) {
        const T::Element* path = command.Find(0);
        uint64_t endpoint = 0, cluster = 0, id = 0;
        if (!path || !path->GetUInt(0, endpoint) || !path->GetUInt(1, cluster) || !path->GetUInt(2, id)) continue;
        const T::Element* fields = command.Find(1);
        const T::Element empty = T::Struct(T::Anonymous);
        uint32_t responseId = 0;
        T::Element response;
        uint8_t status = ImStatus::Ok;
        const bool hasResponse =
            Execute(exchange.Session(), static_cast<uint16_t>(endpoint), static_cast<uint32_t>(cluster),
                    static_cast<uint32_t>(id), fields ? *fields : empty, timed, responseId, response, status);
        char name[32];
        std::snprintf(name, sizeof name, "%04X/%02X", static_cast<unsigned>(cluster), static_cast<unsigned>(id));
        {
            std::lock_guard<std::mutex> lock(mutex);
            commands.push_back(name);
        }
        Log(std::string("command ") + name + " -> " + (hasResponse ? "response" : "status " + std::to_string(status)));
        if (hasResponse) {
            responses.Add(T::Struct(T::Anonymous,
                                    {T::Struct(0, {CommandPath(0, static_cast<uint16_t>(endpoint),
                                                               static_cast<uint32_t>(cluster), responseId),
                                                   T::Tagged(1, response)})}));
        } else {
            responses.Add(T::Struct(T::Anonymous,
                                    {T::Struct(1, {CommandPath(0, static_cast<uint16_t>(endpoint),
                                                               static_cast<uint32_t>(cluster), static_cast<uint32_t>(id)),
                                                   T::Struct(1, {T::UInt(0, status)})})}));
        }
    }
    exchange.Send(Protocol::InteractionModel, InteractionModel::InvokeResponse,
                  T::Encode(T::Struct(T::Anonymous, {T::Boolean(0, false), responses, Revision()})));
    // Reports go out once the command is answered, as a device does.
    if (IsOn() != onOffBefore) ReportChange(kLight, Cluster::OnOff, 0);
}

void MatterDeviceSimulator::Write(MatterExchange& exchange, const T::Element& request, bool timed) {
    (void)timed;
    T::Element statuses = T::Array(0);
    std::vector<Key> written;
    if (const T::Element* list = request.Find(2)) {
        for (const auto& item : list->Items) {
            const T::Element* path = item.Find(1);
            const T::Element* data = item.Find(2);
            if (!path || !data) continue;
            const auto [e, c, a] = ReadPath(*path);
            uint8_t status = ImStatus::Ok;
            {
                std::lock_guard<std::mutex> lock(mutex);
                const auto session = exchange.Session();
                if (!attributes.count({e, c, a})) {
                    status = ImStatus::UnsupportedAttribute;
                } else if ((e == kRoot && c == Cluster::AccessControl && a == 0) || (c == Cluster::Binding && a == 0)) {
                    // A list item path (ListIndex null) appends; a plain one replaces.
                    status = WriteFabricList(session, e, c, *data, path->Find(5) != nullptr);
                } else if (!Allowed(session, e, c, Privilege::Manage)) {
                    status = ImStatus::UnsupportedAccess;
                } else if (e == kRoot && c == Cluster::BasicInformation && (a == 5 || a == 6)) {
                    if (data->ElementType != T::Type::Utf8 || data->Data.size() > 32) status = ImStatus::ConstraintError;
                    else SetAttribute(e, c, a, T::Str(0, data->Text()));
                } else {
                    status = ImStatus::UnsupportedWrite;
                }
            }
            if (status == ImStatus::Ok) written.push_back({e, c, a});
            statuses.Add(T::Struct(T::Anonymous, {Path(0, e, c, a), T::Struct(1, {T::UInt(0, status)})}));
        }
    }
    exchange.Send(Protocol::InteractionModel, InteractionModel::WriteResponse,
                  T::Encode(T::Struct(T::Anonymous, {statuses, Revision()})));
    for (const auto& [e, c, a] : written) ReportChange(e, c, a);
}

bool MatterDeviceSimulator::Execute(const std::shared_ptr<MatterSession>& session, uint16_t endpoint,
                                    uint32_t cluster, uint32_t command, const T::Element& fields, bool timed,
                                    uint32_t& responseId, T::Element& response, uint8_t& status) {
    std::lock_guard<std::mutex> lock(mutex);
    status = ImStatus::Ok;
    const bool pase = FabricOf(session) == nullptr;
    if (!Allowed(session, endpoint, cluster, RequiredPrivilege(cluster))) {
        status = ImStatus::UnsupportedAccess;
        return false;
    }
    auto errorResponse = [&](uint32_t id, uint64_t code) {
        responseId = id;
        response = T::Struct(T::Anonymous, {T::UInt(0, code), T::Str(1, "")});
        return true;
    };
    auto nocResponse = [&](uint64_t code, uint8_t index) {
        responseId = 0x08;
        response = T::Struct(T::Anonymous, {T::UInt(0, code), T::UInt(1, index)});
        return true;
    };

    if (endpoint == kRoot && cluster == Cluster::GeneralCommissioning) {
        switch (command) {
            case 0x00: {   // ArmFailSafe
                uint64_t expiry = 0;
                fields.GetUInt(0, expiry);
                failSafeArmed = expiry > 0;
                if (!failSafeArmed) {
                    // The fail-safe ran out: what this commissioning added goes.
                    fabrics.erase(std::remove_if(fabrics.begin(), fabrics.end(),
                                                 [](const Fabric& f) { return !f.Committed; }),
                                  fabrics.end());
                    pendingRoot.clear();
                    RefreshFabricAttributes();
                }
                return errorResponse(0x01, 0);
            }
            case 0x02: return errorResponse(0x03, failSafeArmed ? 0 : 3);   // SetRegulatoryConfig
            case 0x04: {   // CommissioningComplete
                Fabric* fabric = FabricOf(session);
                if (!fabric) return errorResponse(0x05, 2);   // over PASE: InvalidAuthentication
                if (!failSafeArmed) return errorResponse(0x05, 3);
                fabric->Committed = true;
                failSafeArmed = false;
                windowOpen = false;
                return errorResponse(0x05, 0);
            }
            default: status = ImStatus::UnsupportedCommand; return false;
        }
    }
    if (endpoint == kRoot && cluster == Cluster::OperationalCredentials) {
        switch (command) {
            case 0x00: {   // AttestationRequest
                MatterBytes nonce;
                if (!fields.GetOctets(0, nonce) || nonce.size() != 32) {
                    status = ImStatus::InvalidCommand;
                    return false;
                }
                const MatterBytes content = MatterAttestation::EncodeCertificationDeclaration(
                    options.CdVendorId, options.CdProductIds, 0x0100, "SIM0000000000000001", options.CertificationType);
                const MatterBytes cd = MatterCert::MakeCmsSignedData(content, options.CdSignerKeyId, options.CdSigningKey);
                const MatterBytes elements =
                    T::Encode(T::Struct(T::Anonymous, {T::Octets(1, cd), T::Octets(2, nonce), T::UInt(3, 0)}));
                MatterBytes signedData = elements, signature;
                signedData.insert(signedData.end(), session->AttestationChallenge.begin(),
                                  session->AttestationChallenge.end());
                MatterCrypto::P256::Sign(options.DacPrivateKey, signedData, signature);
                responseId = 0x01;
                response = T::Struct(T::Anonymous, {T::Octets(0, elements), T::Octets(1, signature)});
                return true;
            }
            case 0x02: {   // CertificateChainRequest
                uint64_t type = 0;
                fields.GetUInt(0, type);
                if (type != 1 && type != 2) {
                    status = ImStatus::InvalidCommand;
                    return false;
                }
                responseId = 0x03;
                response = T::Struct(T::Anonymous, {T::Octets(0, type == 1 ? dac : pai)});
                return true;
            }
            case 0x04: {   // CSRRequest
                MatterBytes nonce;
                if (!failSafeArmed) { status = ImStatus::FailsafeRequired; return false; }
                if (!fields.GetOctets(0, nonce) || nonce.size() != 32) { status = ImStatus::InvalidCommand; return false; }
                MatterCrypto::P256::GenerateKey(operationalPrivateKey, operationalPublicKey);
                const MatterBytes csr = MakeCsr(operationalPrivateKey, operationalPublicKey);
                const MatterBytes elements = T::Encode(T::Struct(T::Anonymous, {T::Octets(1, csr), T::Octets(2, nonce)}));
                MatterBytes signedData = elements, signature;
                signedData.insert(signedData.end(), session->AttestationChallenge.begin(),
                                  session->AttestationChallenge.end());
                MatterCrypto::P256::Sign(options.DacPrivateKey, signedData, signature);
                responseId = 0x05;
                response = T::Struct(T::Anonymous, {T::Octets(0, elements), T::Octets(1, signature)});
                return true;
            }
            case 0x06: {   // AddNOC
                if (!failSafeArmed) { status = ImStatus::FailsafeRequired; return false; }
                MatterBytes nocTlv, ipk;
                uint64_t admin = 0, vendor = 0;
                if (!fields.GetOctets(0, nocTlv) || !fields.GetOctets(2, ipk) || ipk.size() != 16 ||
                    !fields.GetUInt(3, admin) || !fields.GetUInt(4, vendor)) {
                    status = ImStatus::InvalidCommand;
                    return false;
                }
                MatterCertificate noc, root;
                if (pendingRoot.empty() || !MatterCert::Decode(pendingRoot, root)) return nocResponse(1, 0);   // missing root
                if (!MatterCert::Decode(nocTlv, noc) || noc.PublicKey != operationalPublicKey) return nocResponse(2, 0);
                if (!MatterCert::VerifySignature(noc, root.PublicKey)) return nocResponse(4, 0);   // invalid NOC
                Fabric fabric;
                fabric.Index = nextFabricIndex++;
                fabric.Keys.RootCert = pendingRoot;
                fabric.Keys.RootPublicKey = root.PublicKey;
                fabric.Keys.FabricId = noc.SubjectNumber(MatterDn::FabricId);
                fabric.Keys.EpochKey = ipk;
                fabric.Noc = nocTlv;
                fabric.OperationalPrivateKey = operationalPrivateKey;
                fabric.NodeId = noc.SubjectNumber(MatterDn::NodeId);
                fabric.AdminNodeId = admin;
                fabric.AdminVendorId = static_cast<uint16_t>(vendor);
                fabrics.push_back(fabric);
                pendingRoot.clear();
                RefreshFabricAttributes();
                // CaseAdminSubject: the administrator's entry in the access list.
                T::Element acl = attributes[{kRoot, Cluster::AccessControl, 0}];
                acl.Add(T::Struct(T::Anonymous, {T::UInt(1, Privilege::Administer), T::UInt(2, 2),
                                                 T::Array(3, {T::UInt(T::Anonymous, admin)}), T::Null(4),
                                                 T::UInt(0xFE, fabric.Index)}));
                SetAttribute(kRoot, Cluster::AccessControl, 0, acl);
                return nocResponse(0, fabric.Index);
            }
            case 0x09: {   // UpdateFabricLabel
                Fabric* fabric = FabricOf(session);
                std::string label;
                if (!fabric) { status = ImStatus::FailsafeRequired; return false; }
                fields.GetString(0, label);
                fabric->Label = label;
                RefreshFabricAttributes();
                return nocResponse(0, fabric->Index);
            }
            case 0x0A: {   // RemoveFabric
                uint64_t index = 0;
                fields.GetUInt(0, index);
                auto it = std::find_if(fabrics.begin(), fabrics.end(), [&](const Fabric& f) { return f.Index == index; });
                if (it == fabrics.end()) return nocResponse(0x0B, static_cast<uint8_t>(index));
                fabrics.erase(it);
                subscriptions.erase(std::remove_if(subscriptions.begin(), subscriptions.end(),
                                                   [&](const Subscription& s) { return s.Session == session; }),
                                    subscriptions.end());
                RefreshFabricAttributes();
                return nocResponse(0, static_cast<uint8_t>(index));
            }
            case 0x0B: {   // AddTrustedRootCertificate
                if (!failSafeArmed) { status = ImStatus::FailsafeRequired; return false; }
                MatterBytes root;
                if (!fields.GetOctets(0, root)) { status = ImStatus::InvalidCommand; return false; }
                pendingRoot = root;
                return false;
            }
            default: status = ImStatus::UnsupportedCommand; return false;
        }
    }
    if (endpoint == kRoot && cluster == Cluster::AdministratorCommissioning) {
        if (!timed) { status = ImStatus::NeedsTimedInteraction; return false; }
        if (pase) { status = ImStatus::Failure; return false; }
        if (command == 0x00) {   // OpenCommissioningWindow
            MatterBytes verifier, newSalt;
            uint64_t newIterations = 0;
            if (!fields.GetOctets(1, verifier) || verifier.size() != 97 || !fields.GetUInt(3, newIterations) ||
                !fields.GetOctets(4, newSalt)) {
                status = ImStatus::InvalidCommand;
                return false;
            }
            w0.assign(verifier.begin(), verifier.begin() + 32);
            L.assign(verifier.begin() + 32, verifier.end());
            salt = newSalt;
            iterations = static_cast<uint32_t>(newIterations);
            windowOpen = true;
            SetAttribute(kRoot, Cluster::AdministratorCommissioning, 0, T::UInt(0, 1));
            return false;
        }
        if (command == 0x02) {   // RevokeCommissioning
            windowOpen = false;
            SetAttribute(kRoot, Cluster::AdministratorCommissioning, 0, T::UInt(0, 0));
            return false;
        }
        status = ImStatus::UnsupportedCommand;
        return false;
    }
    if (endpoint == kLight && cluster == Cluster::OnOff && !pase) {
        auto it = attributes.find({kLight, Cluster::OnOff, 0});
        const bool on = it->second.Boolean;
        if (command > 2) { status = ImStatus::UnsupportedCommand; return false; }
        SetAttribute(kLight, Cluster::OnOff, 0, T::Boolean(0, command == 2 ? !on : command == 1));
        return false;
    }
    if (endpoint == kLight && cluster == Cluster::Identify && command == 0x00 && !pase) return false;
    status = attributes.count({endpoint, Cluster::Descriptor, 0}) ? ImStatus::UnsupportedCluster : ImStatus::UnsupportedEndpoint;
    if (status == ImStatus::UnsupportedCluster && pase) status = ImStatus::Failure;
    return false;
}

// ===== ATTRIBUTES =====

void MatterDeviceSimulator::SetAttribute(uint16_t endpoint, uint32_t cluster, uint32_t attribute, T::Element value) {
    // The mutex is held.
    attributes[{endpoint, cluster, attribute}] = T::Tagged(T::Anonymous, std::move(value));
    ++dataVersions[{endpoint, cluster}];
}

void MatterDeviceSimulator::RefreshFabricAttributes() {
    // The mutex is held.
    T::Element nocs = T::Array(T::Anonymous), list = T::Array(T::Anonymous), roots = T::Array(T::Anonymous);
    size_t committed = 0;
    for (const auto& f : fabrics) {
        nocs.Add(T::Struct(T::Anonymous, {T::Octets(1, f.Noc), T::Null(2), T::UInt(0xFE, f.Index)}));
        list.Add(T::Struct(T::Anonymous, {T::Octets(1, f.Keys.RootPublicKey), T::UInt(2, f.AdminVendorId),
                                          T::UInt(3, f.Keys.FabricId), T::UInt(4, f.NodeId), T::Str(5, f.Label),
                                          T::UInt(0xFE, f.Index)}));
        roots.Add(T::Octets(T::Anonymous, f.Keys.RootCert));
        committed += f.Committed ? 1 : 0;
    }
    SetAttribute(kRoot, Cluster::OperationalCredentials, 0, nocs);
    SetAttribute(kRoot, Cluster::OperationalCredentials, 1, list);
    SetAttribute(kRoot, Cluster::OperationalCredentials, 3, T::UInt(0, committed));
    SetAttribute(kRoot, Cluster::OperationalCredentials, 4, roots);
    SetAttribute(kRoot, Cluster::OperationalCredentials, 5, T::UInt(0, 0));
    // A fabric that went takes its access entries and bindings with it.
    for (auto& [key, value] : attributes) {
        const auto& [e, c, a] = key;
        if (!(c == Cluster::AccessControl && a == 0) && !(c == Cluster::Binding && a == 0)) continue;
        T::Element kept = T::Array(T::Anonymous);
        for (const auto& item : value.Items) {
            uint64_t index = 0;
            item.GetUInt(0xFE, index);
            if (std::any_of(fabrics.begin(), fabrics.end(), [&](const Fabric& f) { return f.Index == index; }))
                kept.Add(item);
        }
        if (kept.Items.size() != value.Items.size()) {
            value = kept;
            ++dataVersions[{e, c}];
        }
    }
}

bool MatterDeviceSimulator::GrantsLocked(uint8_t fabricIndex, uint64_t subject, uint8_t privilege,
                                         uint16_t endpoint, uint32_t cluster) const {
    auto it = attributes.find({kRoot, Cluster::AccessControl, 0});
    if (it == attributes.end()) return false;
    const auto level = [](uint64_t p) { return p == 2 ? 1 : p; };   // ProxyView is a view
    for (const auto& entry : it->second.Items) {
        uint64_t index = 0, granted = 0, mode = 0;
        if (!entry.GetUInt(0xFE, index) || index != fabricIndex) continue;
        if (!entry.GetUInt(1, granted) || !entry.GetUInt(2, mode) || mode != 2) continue;
        if (level(granted) < level(privilege)) continue;
        const T::Element* subjects = entry.Find(3);
        if (subjects && subjects->IsContainer() && !subjects->Items.empty() &&
            std::none_of(subjects->Items.begin(), subjects->Items.end(),
                         [&](const T::Element& s) { return s.UInt == subject; }))
            continue;
        const T::Element* targets = entry.Find(4);
        if (targets && targets->IsContainer() && !targets->Items.empty() &&
            std::none_of(targets->Items.begin(), targets->Items.end(), [&](const T::Element& t) {
                uint64_t c = 0, e = 0;
                const bool clusterOk = !t.GetUInt(0, c) || c == cluster;
                const bool endpointOk = !t.GetUInt(1, e) || e == endpoint;
                return clusterOk && endpointOk;
            }))
            continue;
        return true;
    }
    return false;
}

bool MatterDeviceSimulator::Allowed(const std::shared_ptr<MatterSession>& session, uint16_t endpoint,
                                    uint32_t cluster, uint8_t privilege) {
    // A CASE session whose fabric was removed since has no entries left,
    // so it may do nothing; only PASE - commissioning - goes unchecked.
    for (const auto& [weak, index] : sessionFabric)
        if (weak.lock() == session) return GrantsLocked(index, session->PeerNodeId, privilege, endpoint, cluster);
    return true;
}

uint8_t MatterDeviceSimulator::WriteFabricList(const std::shared_ptr<MatterSession>& session, uint16_t endpoint,
                                               uint32_t cluster, const T::Element& data, bool append) {
    const Fabric* fabric = FabricOf(session);
    if (!fabric) return ImStatus::UnsupportedAccess;
    const bool acl = cluster == Cluster::AccessControl;
    if (!Allowed(session, endpoint, cluster, acl ? Privilege::Administer : Privilege::Manage))
        return ImStatus::UnsupportedAccess;
    std::vector<T::Element> written;
    if (append) written.push_back(data);
    else if (data.IsContainer()) written = data.Items;
    else return ImStatus::InvalidDataType;
    for (const auto& item : written) {
        if (item.ElementType != T::Type::Structure) return ImStatus::InvalidDataType;
        uint64_t v = 0;
        if (acl) {
            uint64_t mode = 0;
            if (!item.GetUInt(1, v) || v < 1 || v > 5 || !item.GetUInt(2, mode) || mode < 2 || mode > 3)
                return ImStatus::ConstraintError;
        } else {
            const bool node = item.GetUInt(1, v), group = item.GetUInt(2, v), ep = item.GetUInt(3, v);
            if (!((node && ep && !group) || (group && !node && !ep))) return ImStatus::ConstraintError;
        }
    }
    T::Element& list = attributes[{endpoint, cluster, 0}];
    T::Element result = T::Array(T::Anonymous);
    size_t mine = 0;
    for (const auto& item : list.Items) {
        uint64_t index = 0;
        item.GetUInt(0xFE, index);
        if (index != fabric->Index) result.Add(item);
        else if (append) { result.Add(item); ++mine; }
    }
    for (const auto& item : written) {
        T::Element entry = item;
        if (T::Element* index = entry.Find(0xFE)) *index = T::UInt(0xFE, fabric->Index);
        else entry.Add(T::UInt(0xFE, fabric->Index));
        entry.Kind = T::TagKind::Anonymous;
        result.Add(entry);
        ++mine;
    }
    if (acl && mine > 4) return ImStatus::ResourceExhausted;   // AccessControlEntriesPerFabric
    SetAttribute(endpoint, cluster, 0, result);
    return ImStatus::Ok;
}

bool MatterDeviceSimulator::Grants(uint8_t fabricIndex, uint64_t subject, uint8_t privilege, uint16_t endpoint,
                                   uint32_t cluster) const {
    std::lock_guard<std::mutex> lock(mutex);
    return GrantsLocked(fabricIndex, subject, privilege, endpoint, cluster);
}

size_t MatterDeviceSimulator::AccessEntries(uint8_t fabricIndex) const {
    std::lock_guard<std::mutex> lock(mutex);
    auto it = attributes.find({kRoot, Cluster::AccessControl, 0});
    if (it == attributes.end()) return 0;
    return static_cast<size_t>(std::count_if(it->second.Items.begin(), it->second.Items.end(), [&](const T::Element& e) {
        uint64_t index = 0;
        return e.GetUInt(0xFE, index) && index == fabricIndex;
    }));
}

std::vector<std::tuple<uint64_t, uint16_t, uint32_t>> MatterDeviceSimulator::BindingTargets() const {
    std::lock_guard<std::mutex> lock(mutex);
    std::vector<std::tuple<uint64_t, uint16_t, uint32_t>> out;
    auto it = attributes.find({kLight, Cluster::Binding, 0});
    if (it == attributes.end()) return out;
    for (const auto& entry : it->second.Items) {
        uint64_t node = 0, endpoint = 0, cluster = 0;
        entry.GetUInt(1, node);
        entry.GetUInt(3, endpoint);
        entry.GetUInt(4, cluster);
        out.emplace_back(node, static_cast<uint16_t>(endpoint), static_cast<uint32_t>(cluster));
    }
    return out;
}

void MatterDeviceSimulator::ReportChange(uint16_t endpoint, uint32_t cluster, uint32_t attribute) {
    struct Outgoing {
        uint32_t Id;
        std::shared_ptr<MatterSession> Session;
        std::vector<T::Element> Reports;
    };
    std::vector<Outgoing> outgoing;
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& s : subscriptions) {
            if (s.Session->Closed) continue;
            bool wanted = false;
            for (const auto& [e, c, a] : s.Paths)
                wanted = wanted || ((e == 0xFFFF || e == endpoint) && (c == 0xFFFFFFFF || c == cluster) &&
                                    (a == 0xFFFFFFFF || a == attribute));
            if (wanted)
                outgoing.push_back({s.Id, s.Session, Reports({{endpoint, cluster, attribute}}, s.Session, s.FabricFiltered)});
        }
    }
    for (const auto& o : outgoing) {
        auto exchange = transport.NewExchange(o.Session);
        const bool ok = SendReports(*exchange, &o.Id, o.Reports, false);
        exchange->Close();
        if (!ok) {
            // The subscriber is gone, or no longer knows the subscription.
            std::lock_guard<std::mutex> lock(mutex);
            subscriptions.erase(std::remove_if(subscriptions.begin(), subscriptions.end(),
                                               [&](const Subscription& s) { return s.Id == o.Id; }),
                                subscriptions.end());
            Log("subscription " + std::to_string(o.Id) + " dropped");
        }
    }
}

}  // namespace SmartHome
}  // namespace UltraCanvas
