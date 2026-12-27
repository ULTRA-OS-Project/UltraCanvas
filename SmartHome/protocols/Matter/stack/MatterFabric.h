// MatterFabric.h
// The controller's fabric: its root certificate authority, its own node
// certificate, and the identity protection key (IPK) every node on the
// fabric shares. Commissioning a device issues it a node certificate signed
// by the root; CASE then proves both sides belong to the fabric.
// (Matter Core Specification, sections 2.5, 4.13.2 and 6.)
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include "MatterCertificate.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {

struct MatterFabricKeys {
    uint64_t FabricId = 0;
    uint64_t RootId = 0;
    uint16_t VendorId = 0xFFF1;      // the test vendor id: this controller is not certified
    CertBytes RootPrivateKey;
    CertBytes RootPublicKey;
    CertBytes RootCert;              // TLV
    uint64_t NodeId = 0;             // this controller's operational node id
    CertBytes NodePrivateKey;
    CertBytes NodePublicKey;
    CertBytes NodeCert;              // TLV
    CertBytes EpochKey;              // the IPK, 16 bytes

    bool IsValid() const { return FabricId != 0 && RootCert.size() > 0 && NodeCert.size() > 0 && EpochKey.size() == 16; }

    // A new fabric with fresh keys, a self-signed root and this controller's
    // node certificate.
    static bool Create(uint64_t fabricId, uint64_t controllerNodeId, MatterFabricKeys& out);

    // A node certificate for a device's key.
    bool IssueNoc(const CertBytes& publicKey, uint64_t nodeId, CertBytes& nocTlv) const;
    // Checks a device's node certificate (and intermediate, if any) chains
    // to this fabric's root and names `expectedNodeId` on this fabric.
    bool VerifyNoc(const CertBytes& nocTlv, const CertBytes& icacTlv, uint64_t expectedNodeId,
                   MatterCertificate& noc, std::string& error) const;

    // 8 bytes, from the root's public key and the fabric id.
    CertBytes CompressedFabricId() const;
    // The IPK as CASE uses it (the operational group key of the epoch key).
    CertBytes OperationalIpk() const;

    CertBytes Serialize() const;
    static bool Deserialize(const CertBytes& data, MatterFabricKeys& out);
};

}  // namespace SmartHome
}  // namespace UltraCanvas
