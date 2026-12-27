// MatterFabric.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "MatterFabric.h"

#include "MatterCrypto.h"
#include "MatterTlv.h"

namespace UltraCanvas {
namespace SmartHome {

namespace T = MatterTlv;

namespace {

CertBytes Serial() {
    CertBytes serial = MatterCrypto::RandomBytes(8);
    serial[0] = static_cast<uint8_t>((serial[0] & 0x7F) | 0x40);   // positive, minimal INTEGER
    return serial;
}

MatterDnAttribute Number(uint8_t tag, uint64_t value) {
    MatterDnAttribute a;
    a.Tag = tag;
    a.Number = value;
    return a;
}

CertBytes Info(const char* text) { return CertBytes(text, text + std::char_traits<char>::length(text)); }

}  // namespace

bool MatterFabricKeys::Create(uint64_t fabricId, uint64_t controllerNodeId, MatterFabricKeys& out) {
    MatterFabricKeys f;
    f.FabricId = fabricId;
    f.NodeId = controllerNodeId;
    const CertBytes id = MatterCrypto::RandomBytes(8);
    for (uint8_t b : id) f.RootId = (f.RootId << 8) | b;
    f.RootId = (f.RootId & 0x7FFFFFFFFFFFFFFFull) | 1;
    f.EpochKey = MatterCrypto::RandomBytes(16);
    if (!MatterCrypto::P256::GenerateKey(f.RootPrivateKey, f.RootPublicKey)) return false;
    if (!MatterCrypto::P256::GenerateKey(f.NodePrivateKey, f.NodePublicKey)) return false;

    MatterCertificate root;
    root.Serial = Serial();
    root.Issuer = {Number(MatterDn::RcacId, f.RootId)};
    root.Subject = root.Issuer;
    // An hour back, for clocks a little behind this one; no expiry, so a
    // home does not stop working on a date.
    const uint32_t now = MatterCert::MatterEpochNow();
    root.NotBefore = now > 3600 ? now - 3600 : 0;
    root.NotAfter = 0;
    root.PublicKey = f.RootPublicKey;
    root.HasBasicConstraints = true;
    root.IsCa = true;
    root.KeyUsage = MatterCert::KeyUsageKeyCertSign | MatterCert::KeyUsageCrlSign;
    root.SubjectKeyId = MatterCert::KeyId(f.RootPublicKey);
    root.AuthorityKeyId = root.SubjectKeyId;
    if (!MatterCert::Sign(root, f.RootPrivateKey)) return false;
    f.RootCert = MatterCert::Encode(root);
    if (!f.IssueNoc(f.NodePublicKey, f.NodeId, f.NodeCert)) return false;
    out = std::move(f);
    return true;
}

bool MatterFabricKeys::IssueNoc(const CertBytes& publicKey, uint64_t nodeId, CertBytes& nocTlv) const {
    if (!MatterCrypto::P256::IsValidPoint(publicKey)) return false;
    MatterCertificate noc;
    noc.Serial = Serial();
    noc.Issuer = {Number(MatterDn::RcacId, RootId)};
    noc.Subject = {Number(MatterDn::NodeId, nodeId), Number(MatterDn::FabricId, FabricId)};
    const uint32_t now = MatterCert::MatterEpochNow();
    noc.NotBefore = now > 3600 ? now - 3600 : 0;
    noc.NotAfter = 0;
    noc.PublicKey = publicKey;
    noc.HasBasicConstraints = true;
    noc.IsCa = false;
    noc.KeyUsage = MatterCert::KeyUsageDigitalSignature;
    noc.ExtendedKeyUsage = {MatterCert::ExtKeyUsageClientAuth, MatterCert::ExtKeyUsageServerAuth};
    noc.SubjectKeyId = MatterCert::KeyId(publicKey);
    noc.AuthorityKeyId = MatterCert::KeyId(RootPublicKey);
    if (!MatterCert::Sign(noc, RootPrivateKey)) return false;
    nocTlv = MatterCert::Encode(noc);
    return true;
}

bool MatterFabricKeys::VerifyNoc(const CertBytes& nocTlv, const CertBytes& icacTlv, uint64_t expectedNodeId,
                                 MatterCertificate& noc, std::string& error) const {
    if (!MatterCert::Decode(nocTlv, noc)) {
        error = "the device's certificate cannot be read";
        return false;
    }
    CertBytes issuerKey = RootPublicKey;
    if (!icacTlv.empty()) {
        MatterCertificate icac;
        if (!MatterCert::Decode(icacTlv, icac) || !icac.IsCa || !MatterCert::VerifySignature(icac, RootPublicKey)) {
            error = "the device's intermediate certificate is not from this fabric's root";
            return false;
        }
        issuerKey = icac.PublicKey;
    }
    if (!MatterCert::VerifySignature(noc, issuerKey)) {
        error = "the device's certificate is not signed by this fabric";
        return false;
    }
    if (noc.IsCa || noc.SubjectNumber(MatterDn::FabricId) != FabricId) {
        error = "the device's certificate is for another fabric";
        return false;
    }
    if (noc.SubjectNumber(MatterDn::NodeId) != expectedNodeId) {
        error = "the device answered with another node's certificate";
        return false;
    }
    return true;
}

CertBytes MatterFabricKeys::CompressedFabricId() const {
    CertBytes salt(8);
    for (int i = 0; i < 8; ++i) salt[i] = static_cast<uint8_t>(FabricId >> (56 - 8 * i));
    const CertBytes key(RootPublicKey.begin() + 1, RootPublicKey.end());
    return MatterCrypto::Hkdf(key, salt, Info("CompressedFabric"), 8);
}

CertBytes MatterFabricKeys::OperationalIpk() const {
    return MatterCrypto::Hkdf(EpochKey, CompressedFabricId(), Info("GroupKey v1.0"), 16);
}

CertBytes MatterFabricKeys::Serialize() const {
    T::Element s = T::Struct(T::Anonymous);
    s.Add(T::UInt(0, 1));   // format version
    s.Add(T::UInt(1, FabricId));
    s.Add(T::UInt(2, RootId));
    s.Add(T::UInt(3, VendorId));
    s.Add(T::Octets(4, RootPrivateKey));
    s.Add(T::Octets(5, RootPublicKey));
    s.Add(T::Octets(6, RootCert));
    s.Add(T::UInt(7, NodeId));
    s.Add(T::Octets(8, NodePrivateKey));
    s.Add(T::Octets(9, NodePublicKey));
    s.Add(T::Octets(10, NodeCert));
    s.Add(T::Octets(11, EpochKey));
    return T::Encode(s);
}

bool MatterFabricKeys::Deserialize(const CertBytes& data, MatterFabricKeys& out) {
    T::Element s;
    if (!T::Decode(data, s) || s.ElementType != T::Type::Structure) return false;
    uint64_t version = 0, vendor = 0;
    MatterFabricKeys f;
    if (!s.GetUInt(0, version) || version != 1) return false;
    const bool ok = s.GetUInt(1, f.FabricId) && s.GetUInt(2, f.RootId) && s.GetUInt(3, vendor) &&
                    s.GetOctets(4, f.RootPrivateKey) && s.GetOctets(5, f.RootPublicKey) && s.GetOctets(6, f.RootCert) &&
                    s.GetUInt(7, f.NodeId) && s.GetOctets(8, f.NodePrivateKey) && s.GetOctets(9, f.NodePublicKey) &&
                    s.GetOctets(10, f.NodeCert) && s.GetOctets(11, f.EpochKey);
    if (!ok || !f.IsValid()) return false;
    f.VendorId = static_cast<uint16_t>(vendor);
    out = std::move(f);
    return true;
}

}  // namespace SmartHome
}  // namespace UltraCanvas
