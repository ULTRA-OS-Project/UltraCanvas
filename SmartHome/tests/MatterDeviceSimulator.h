// MatterDeviceSimulator.h
// A Matter device in the test process, for the handshake test: an on/off
// light on UDP at 127.0.0.1 that a MatterController commissions and controls
// exactly as it would a real one, with no matter.js and no mDNS.
//
// It answers PASE with its setup code's verifier and CASE with the
// certificate the controller issued it; serves the commissioning clusters
// (General Commissioning, Operational Credentials with device attestation,
// Administrator Commissioning), Access Control, Basic Information,
// Descriptor, Identify and On/Off - with Binding too when it is a switch as
// well; and keeps subscriptions, reporting each change. Fabric-scoped lists
// (the access list, bindings, NOCs, fabrics) are filtered to the reader's
// fabric when it asks, and every command and write over CASE is checked
// against the access list, as on a real device. It stands on the
// stack's own transport (SetAcceptsSessions), so messages, encryption and
// acknowledgements are the real ones; the handshakes and the Interaction
// Model are written here from the device's side.
//
// Version: 1.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#pragma once

#include "MatterExchange.h"
#include "MatterFabric.h"
#include "MatterTlv.h"

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <tuple>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {

class MatterDeviceSimulator {
public:
    struct Options {
        uint32_t Passcode = 20202021;
        uint16_t Discriminator = 3840;
        uint16_t VendorId = 0xFFF1;
        uint16_t ProductId = 0x8000;
        std::string VendorName = "UltraCanvas Test Vendor";
        std::string ProductName = "Simulated light";
        std::string SerialNumber = "SIM-0001";
        // Device attestation: its certificates, the DAC's key, and the key
        // its Certification Declaration is signed with.
        std::string DacPem;
        std::string PaiPem;
        CertBytes DacPrivateKey;
        CertBytes CdSigningKey;
        CertBytes CdSignerKeyId;
        uint16_t CdVendorId = 0;                // 0: VendorId
        std::vector<uint16_t> CdProductIds;     // empty: ProductId
        uint8_t CertificationType = 0;          // 0 development and test, 2 official
        // A light switch as well: endpoint 1 has the Binding cluster and
        // names On/Off as a client cluster, so it can be bound to a light.
        bool OnOffClient = false;
    };

    explicit MatterDeviceSimulator(Options options);
    ~MatterDeviceSimulator();

    bool Start(std::string& error);
    void Stop();
    uint16_t Port() const { return transport.LocalPort(); }

    bool IsOn() const;
    // As if it were switched by hand: every subscriber gets a report.
    void SetOn(bool on);
    std::string NodeLabel() const;
    size_t FabricCount() const;
    bool CommissioningWindowOpen() const;
    // The commands it carried out, as "cluster/command" in hex.
    std::vector<std::string> Commands() const;
    // Whether its access list lets `subject`, over CASE on fabric
    // `fabricIndex`, use `cluster` on `endpoint` with `privilege` (1 view,
    // 3 operate, 4 manage, 5 administer).
    bool Grants(uint8_t fabricIndex, uint64_t subject, uint8_t privilege, uint16_t endpoint, uint32_t cluster) const;
    size_t AccessEntries(uint8_t fabricIndex) const;
    // Endpoint 1's Binding list, every fabric's: (node, endpoint, cluster).
    std::vector<std::tuple<uint64_t, uint16_t, uint32_t>> BindingTargets() const;

private:
    struct Fabric {
        uint8_t Index = 0;
        MatterFabricKeys Keys;          // root key, fabric id, epoch key: what CASE checks against
        CertBytes Noc;                  // this device's certificate on it (TLV)
        CertBytes OperationalPrivateKey;
        uint64_t NodeId = 0;
        uint64_t AdminNodeId = 0;
        uint16_t AdminVendorId = 0;
        std::string Label;
        bool Committed = false;         // CommissioningComplete came
    };
    struct Subscription {
        uint32_t Id = 0;
        std::shared_ptr<MatterSession> Session;
        std::vector<std::tuple<uint16_t, uint32_t, uint32_t>> Paths;   // 0xFFFF / 0xFFFFFFFF wildcards
        bool FabricFiltered = true;
    };
    using Key = std::tuple<uint16_t, uint32_t, uint32_t>;

    void OnUnsolicited(std::shared_ptr<MatterExchange> exchange, MatterReceived message);
    void AnswerPase(MatterExchange& exchange, const MatterBytes& request);
    void AnswerCase(MatterExchange& exchange, const MatterBytes& sigma1);
    void AnswerInteraction(MatterExchange& exchange, const MatterReceived& first);

    void Read(MatterExchange& exchange, const MatterTlv::Element& request, bool subscribe);
    void Invoke(MatterExchange& exchange, const MatterTlv::Element& request, bool timed);
    void Write(MatterExchange& exchange, const MatterTlv::Element& request, bool timed);
    // A command's response: true with `fields` for a response command (its id
    // in `responseId`), or false with an Interaction Model status.
    bool Execute(const std::shared_ptr<MatterSession>& session, uint16_t endpoint, uint32_t cluster,
                 uint32_t command, const MatterTlv::Element& fields, bool timed, uint32_t& responseId,
                 MatterTlv::Element& response, uint8_t& status);

    // AttributeReportIBs for paths (wildcards expanded, long lists split).
    std::vector<MatterTlv::Element> Reports(const std::vector<Key>& paths,
                                            const std::shared_ptr<MatterSession>& session,
                                            bool fabricFiltered = true) const;
    // ReportData messages, in chunks that fit a datagram.
    bool SendReports(MatterExchange& exchange, const uint32_t* subscriptionId,
                     const std::vector<MatterTlv::Element>& reports, bool suppressResponse);
    void SetAttribute(uint16_t endpoint, uint32_t cluster, uint32_t attribute, MatterTlv::Element value);
    void ReportChange(uint16_t endpoint, uint32_t cluster, uint32_t attribute);
    void RefreshFabricAttributes();
    // Access control (the mutex is held): whether the session may act on
    // the cluster with this privilege. PASE - commissioning - may.
    bool Allowed(const std::shared_ptr<MatterSession>& session, uint16_t endpoint, uint32_t cluster,
                 uint8_t privilege);
    bool GrantsLocked(uint8_t fabricIndex, uint64_t subject, uint8_t privilege, uint16_t endpoint,
                      uint32_t cluster) const;
    // Writes one fabric's part of a fabric-scoped list (the access list or
    // a binding); an Interaction Model status.
    uint8_t WriteFabricList(const std::shared_ptr<MatterSession>& session, uint16_t endpoint, uint32_t cluster,
                            const MatterTlv::Element& data, bool append);
    Fabric* FabricOf(const std::shared_ptr<MatterSession>& session);
    void Log(const std::string& text) const;

    Options options;
    MatterTransport transport;
    mutable std::mutex mutex;

    // Commissioning.
    CertBytes salt;
    uint32_t iterations = 1000;
    CertBytes w0, L;
    bool windowOpen = true;            // the device's own window, open from the start
    bool failSafeArmed = false;
    CertBytes pendingRoot;             // from AddTrustedRootCertificate, until AddNOC
    CertBytes operationalPrivateKey;   // from the last CSRRequest, until AddNOC
    CertBytes operationalPublicKey;
    CertBytes dac, pai;
    std::vector<Fabric> fabrics;
    uint8_t nextFabricIndex = 1;
    std::vector<std::pair<std::weak_ptr<MatterSession>, uint8_t>> sessionFabric;   // CASE sessions and their fabric
    std::vector<std::shared_ptr<MatterSession>> handshakeSessions;   // unsecured ones, removed at Stop

    // Attributes and their clusters' data versions.
    std::map<Key, MatterTlv::Element> attributes;
    std::map<std::pair<uint16_t, uint32_t>, uint32_t> dataVersions;
    std::vector<Subscription> subscriptions;
    uint32_t nextSubscriptionId = 1;
    std::vector<std::string> commands;
};

}  // namespace SmartHome
}  // namespace UltraCanvas
