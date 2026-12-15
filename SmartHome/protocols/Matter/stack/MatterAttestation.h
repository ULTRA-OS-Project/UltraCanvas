// MatterAttestation.h
// Device attestation (Matter Core Specification, 6.2): who made a device,
// checked during commissioning.
//
// A device holds an attestation certificate (DAC) issued by its product's
// authority (PAI), which a Product Attestation Authority (PAA) issued. The
// Connectivity Standards Alliance (CSA) lists the PAAs it trusts, and signs a
// Certification Declaration (CD) for each product that passes certification;
// the device presents both, and signs them together with the controller's
// nonce and the PASE session's challenge with its DAC key.
//
// MatterTrustStore holds the PAAs and CD signing keys; Official() is the
// CSA's production list and the Matter SDK's test roots, built in from
// MatterTrustStoreData.cpp (made by scripts/generate_matter_trust_store.py).
// Verify checks the whole chain and the declaration and says how far the
// device's maker could be confirmed.
//
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#pragma once

#include "MatterCertificate.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {

// How far a device's maker was confirmed. The order matters: higher is better.
enum class MatterAttestationLevel : uint8_t {
    NotChecked = 0,     // commissioned by a version that did not check
    UnknownMaker = 1,   // genuine to its own certificates, but its root or declaration is not on the CSA's lists
    Development = 2,    // a developer's test device: a test root or a test declaration
    Certified = 3       // a CSA-listed root and a declaration the CSA signed
};

struct MatterAttestationResult {
    MatterAttestationLevel Level = MatterAttestationLevel::NotChecked;
    std::string Authority;    // the root's name (its common name or organisation), when it is known
    std::string Note;         // why it is not Certified
    uint16_t VendorId = 0;    // from the attestation certificate
    uint16_t ProductId = 0;
    CertBytes DacPublicKey;   // checks what the device signs later (its CSR)
};

struct MatterAttestationInput {
    CertBytes Dac;
    CertBytes Pai;
    CertBytes Elements;        // the AttestationResponse's attestation elements
    CertBytes Signature;       // and their signature
    CertBytes Challenge;       // the PASE session's attestation challenge
    CertBytes Nonce;           // the nonce the AttestationRequest carried
    uint16_t VendorId = 0;     // what the device's Basic Information cluster says
    uint16_t ProductId = 0;
};

// One certificate of the built-in lists.
struct MatterTrustStoreEntry {
    const char* FileName;
    const char* Pem;
};

struct MatterTrustAnchor {
    CertBytes KeyId;
    CertBytes PublicKey;
    CertBytes Subject;   // DER Name
    std::string Name;
    int VendorId = -1;
    int64_t NotBefore = 0;
    int64_t NotAfter = 0;
    bool Production = false;
};

class MatterTrustStore {
public:
    MatterTrustStore() = default;

    // The CSA's production PAAs and CD signing keys and the Matter SDK's test
    // ones, read once from the built-in lists.
    static const MatterTrustStore& Official();

    // False when `der` is not a P-256 certificate this can use.
    bool AddPaa(const CertBytes& der, bool production);
    bool AddCdSigner(const CertBytes& der, bool production);

    const MatterTrustAnchor* FindPaa(const CertBytes& keyId, const CertBytes& subject) const;
    const MatterTrustAnchor* FindCdSigner(const CertBytes& keyId) const;
    size_t PaaCount(bool production) const;
    size_t CdSignerCount(bool production) const;

private:
    static bool Anchor(const CertBytes& der, bool production, MatterTrustAnchor& out);
    std::vector<MatterTrustAnchor> paas;
    std::vector<MatterTrustAnchor> cdSigners;
};

namespace MatterAttestation {

const char* LevelName(MatterAttestationLevel level);

// Checks the device. False, with `error`, when something does not check out
// - a signature, or certificates that contradict each other or the device:
// the device is not what it claims and is not commissioned. True otherwise,
// with `out.Level` saying how far its maker was confirmed.
bool Verify(const MatterAttestationInput& input, const MatterTrustStore& store, MatterAttestationResult& out,
            std::string& error);

// The TLV content of a Certification Declaration (for test devices).
CertBytes EncodeCertificationDeclaration(uint16_t vendorId, const std::vector<uint16_t>& productIds,
                                         uint32_t deviceType, const std::string& certificateId,
                                         uint8_t certificationType);

}  // namespace MatterAttestation

namespace MatterTrustStoreData {
extern const MatterTrustStoreEntry ProductionPaa[];
extern const size_t ProductionPaaCount;
extern const MatterTrustStoreEntry ProductionCdSigners[];
extern const size_t ProductionCdSignersCount;
extern const MatterTrustStoreEntry DevelopmentPaa[];
extern const size_t DevelopmentPaaCount;
extern const MatterTrustStoreEntry DevelopmentCdSigners[];
extern const size_t DevelopmentCdSignersCount;
}  // namespace MatterTrustStoreData

}  // namespace SmartHome
}  // namespace UltraCanvas
