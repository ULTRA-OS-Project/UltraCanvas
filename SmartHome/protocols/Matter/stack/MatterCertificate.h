// MatterCertificate.h
// Matter operational certificates (Matter Core Specification, chapter 6):
// the compact TLV form devices store and exchange, and the X.509 DER form
// each one is signed over. A controller makes a root (RCAC) for its fabric,
// issues itself and every device it commissions a node certificate (NOC),
// and checks the NOC a device presents in CASE against that root.
//
// Also here: the X.509 and PKCS#10 reading commissioning needs - what a
// device attestation certificate and its issuers say (keys, key ids, vendor
// and product, validity), and the key a device's certificate signing request
// asks to have certified.
//
// Version: 1.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {

using CertBytes = std::vector<uint8_t>;

// Distinguished-name attribute tags of the TLV form.
namespace MatterDn {
constexpr uint8_t CommonName = 1;
constexpr uint8_t NodeId = 17;
constexpr uint8_t FirmwareSigningId = 18;
constexpr uint8_t IcacId = 19;
constexpr uint8_t RcacId = 20;
constexpr uint8_t FabricId = 21;
constexpr uint8_t NocCat = 22;
}  // namespace MatterDn

struct MatterDnAttribute {
    uint8_t Tag = 0;           // 1..22; +0x80 for PrintableString forms of 1..16
    uint64_t Number = 0;       // tags 17..22
    std::string Text;          // tags 1..16
};

struct MatterCertificate {
    CertBytes Serial;                     // the DER INTEGER's content
    std::vector<MatterDnAttribute> Issuer;
    std::vector<MatterDnAttribute> Subject;
    uint32_t NotBefore = 0;               // seconds since 2000-01-01 UTC
    uint32_t NotAfter = 0;                // 0: no expiry
    CertBytes PublicKey;                  // 65 bytes, uncompressed P-256
    bool HasBasicConstraints = false;
    bool IsCa = false;
    int PathLength = -1;                  // -1: none
    uint16_t KeyUsage = 0;                // bit 0 digitalSignature .. 5 keyCertSign, 6 cRLSign
    std::vector<uint8_t> ExtendedKeyUsage;   // 1 serverAuth, 2 clientAuth, ...
    CertBytes SubjectKeyId;
    CertBytes AuthorityKeyId;
    std::vector<CertBytes> FutureExtensions;   // DER extensions passed through as they are
    // The extensions' TLV tags (1..6) in the order they were read, which is
    // the order the DER form lists them in. Empty: the order of the fields
    // above.
    std::vector<uint8_t> ExtensionOrder;
    CertBytes Signature;                  // 64 bytes, r || s

    // The value of a numeric subject attribute, or 0.
    uint64_t SubjectNumber(uint8_t tag) const;
    uint64_t IssuerNumber(uint8_t tag) const;
};

// What an X.509 certificate in DER says, as far as device attestation needs.
struct MatterX509Info {
    CertBytes Tbs;                // the signed TBSCertificate, whole
    CertBytes PublicKey;          // 65 bytes, uncompressed P-256 (empty for other key types)
    CertBytes Signature;          // 64 bytes, r || s
    CertBytes Issuer;             // the issuer and subject Names, as DER
    CertBytes Subject;
    CertBytes SubjectKeyId;
    CertBytes AuthorityKeyId;
    std::string CommonName;       // the subject's
    std::string Organization;
    int VendorId = -1;            // Matter's vendor and product id attributes, or -1
    int ProductId = -1;
    int64_t NotBefore = 0;        // Unix seconds
    int64_t NotAfter = 0;
    bool HasBasicConstraints = false;
    bool IsCa = false;
    int PathLength = -1;
};

namespace MatterCert {

constexpr uint16_t KeyUsageDigitalSignature = 0x0001;
constexpr uint16_t KeyUsageKeyCertSign = 0x0020;
constexpr uint16_t KeyUsageCrlSign = 0x0040;
constexpr uint8_t ExtKeyUsageServerAuth = 1;
constexpr uint8_t ExtKeyUsageClientAuth = 2;

bool Decode(const CertBytes& tlv, MatterCertificate& out);
CertBytes Encode(const MatterCertificate& cert);

// The X.509 TBSCertificate the signature covers, and the whole certificate.
CertBytes TbsDer(const MatterCertificate& cert);
CertBytes ToX509(const MatterCertificate& cert);

// Signs `cert` (fills Signature) with the issuer's private key.
bool Sign(MatterCertificate& cert, const CertBytes& issuerPrivateKey);
bool VerifySignature(const MatterCertificate& cert, const CertBytes& issuerPublicKey);

// 20 bytes identifying a public key: the first 20 of its SHA-256.
CertBytes KeyId(const CertBytes& publicKey);

// Now, in seconds since 2000-01-01 UTC.
uint32_t MatterEpochNow();

// From an X.509 certificate in DER: what was signed, the subject's key and
// the signature (converted to r || s).
bool ParseX509(const CertBytes& der, CertBytes& tbs, CertBytes& publicKey, CertBytes& signature);
// Everything MatterX509Info holds. False when the DER is not a certificate
// signed with ECDSA and SHA-256.
bool ParseX509Info(const CertBytes& der, MatterX509Info& out);
// The DER of each certificate in PEM text, in order.
std::vector<CertBytes> FromPem(const std::string& pem);

// A CMS SignedData of the kind a Matter Certification Declaration is (RFC
// 5652, no signed attributes): the content, the signer's subject key id and
// the ECDSA signature over the content (as r || s).
bool ParseCmsSignedData(const CertBytes& der, CertBytes& content, CertBytes& signerKeyId, CertBytes& signature);
// Makes one, signed with `privateKey`. For test devices.
CertBytes MakeCmsSignedData(const CertBytes& content, const CertBytes& signerKeyId, const CertBytes& privateKey);
// From a PKCS#10 request: the key it asks to have certified. False unless
// the request's own signature checks out with that key.
bool ParseCsr(const CertBytes& der, CertBytes& publicKey);

}  // namespace MatterCert
}  // namespace SmartHome
}  // namespace UltraCanvas
