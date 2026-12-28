// MatterController.h
// A Matter controller on the in-tree stack: it keeps a fabric, commissions
// devices already on the IP network into it (from their setup code), talks
// to them over CASE, and keeps a subscription to each so their state stays
// current. Devices that still need Wi-Fi or Thread credentials - the ones
// set up over Bluetooth - are not reached; a device another app has opened a
// commissioning window on is, which is how Matter's multi-admin sharing
// works.
//
// It knows nothing of the home or of files: the backend gives it the saved
// state as bytes and stores the bytes it hands back.
//
// Version: 1.2.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#pragma once

#include "MatterAttestation.h"
#include "MatterExchange.h"
#include "MatterFabric.h"
#include "MatterInteraction.h"
#include "MatterSetupPayload.h"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {

namespace MatterCluster {
constexpr uint32_t OnOff = 0x0006;
constexpr uint32_t LevelControl = 0x0008;
constexpr uint32_t Descriptor = 0x001D;
constexpr uint32_t Binding = 0x001E;
constexpr uint32_t AccessControl = 0x001F;
constexpr uint32_t BasicInformation = 0x0028;
constexpr uint32_t GeneralCommissioning = 0x0030;
constexpr uint32_t AdministratorCommissioning = 0x003C;
constexpr uint32_t OperationalCredentials = 0x003E;
constexpr uint32_t BooleanState = 0x0045;
constexpr uint32_t DoorLock = 0x0101;
constexpr uint32_t WindowCovering = 0x0102;
constexpr uint32_t Thermostat = 0x0201;
constexpr uint32_t ColorControl = 0x0300;
constexpr uint32_t IlluminanceMeasurement = 0x0400;
constexpr uint32_t TemperatureMeasurement = 0x0402;
constexpr uint32_t RelativeHumidityMeasurement = 0x0405;
constexpr uint32_t OccupancySensing = 0x0406;
}  // namespace MatterCluster

struct MatterEndpointInfo {
    uint16_t Endpoint = 0;
    std::vector<uint32_t> DeviceTypes;
    std::vector<uint32_t> Clusters;   // server clusters
};

struct MatterNodeRecord {
    uint64_t NodeId = 0;
    MatterAddress Address;            // where it last answered
    uint16_t VendorId = 0;
    uint16_t ProductId = 0;
    std::string VendorName;
    std::string ProductName;
    std::string NodeLabel;
    std::string SerialNumber;
    std::string SoftwareVersion;
    std::vector<MatterEndpointInfo> Endpoints;
    uint8_t FabricIndex = 0;          // this fabric's index on the device
    // How far its maker was confirmed when it was commissioned, and the root
    // its attestation certificate chains to.
    MatterAttestationLevel Attestation = MatterAttestationLevel::NotChecked;
    std::string AttestationAuthority;
    bool Online = false;
};

// One entry of a device's Binding list (the Binding cluster's TargetStruct):
// a node's endpoint, or a group, and the cluster it is for.
struct MatterBindingTarget {
    bool HasNode = false;
    uint64_t Node = 0;
    bool HasGroup = false;
    uint16_t Group = 0;
    bool HasEndpoint = false;
    uint16_t Endpoint = 0;
    bool HasCluster = false;
    uint32_t Cluster = 0;
};

// One fabric a device is on (Operational Credentials' Fabrics list): one
// app or hub that controls it.
struct MatterFabricDescriptor {
    uint8_t FabricIndex = 0;    // the device's number for it
    uint16_t VendorId = 0;      // the maker of the app that added it
    uint64_t FabricId = 0;
    uint64_t NodeId = 0;        // the device's node id there
    std::string Label;
    MatterBytes RootPublicKey;
};

class MatterController {
public:
    using ProgressCallback = std::function<void(const std::string& step)>;
    using AttributeCallback = std::function<void(uint64_t nodeId, const MatterAttributeReport& report)>;
    using NodeCallback = std::function<void(uint64_t nodeId, bool online)>;
    using StateCallback = std::function<void(const MatterBytes& state)>;

    MatterController();
    ~MatterController();

    // Opens the transport and takes the saved state, or makes a new fabric
    // when `state` is empty. `stateChanged` gets the bytes to save each time
    // they change (a new fabric, a device commissioned or removed).
    bool Start(const MatterBytes& state, StateCallback stateChanged, std::string& error);
    void Stop();
    bool IsRunning() const { return running; }

    void SetAttributeCallback(AttributeCallback callback);
    void SetNodeCallback(NodeCallback callback);
    void SetFabricLabel(const std::string& label) { fabricLabel = label; }
    // The roots and declaration signers devices are checked against
    // (MatterTrustStore::Official() unless set; it must outlive the
    // controller), and the least a device must reach to be commissioned:
    // UnknownMaker, the default, takes every device whose certificates are
    // consistent and whose signatures check out.
    void SetTrustStore(const MatterTrustStore* store) { trustStore = store; }
    void SetMinimumAttestation(MatterAttestationLevel level) { minimumAttestation = level; }

    // Finds the device by its discriminator on the network (or uses
    // `knownAddress`), commissions it and subscribes to it.
    bool Commission(const MatterSetupPayload& payload, const MatterAddress* knownAddress, int timeoutSeconds,
                    MatterNodeRecord& out, std::string& error, ProgressCallback progress = nullptr);
    // Devices announcing an open commissioning window, as "host:port" with
    // their TXT name, discriminator, vendor and product.
    std::vector<std::map<std::string, std::string>> BrowseCommissionable(int timeoutMs);

    // A fabric-filtered read also updates the cached values; an unfiltered
    // one (every fabric's entries of a fabric-scoped list) does not.
    bool Read(uint64_t nodeId, const std::vector<MatterPath>& paths, std::vector<MatterAttributeReport>& out,
              std::string& error, bool fabricFiltered = true);
    bool Invoke(uint64_t nodeId, uint16_t endpoint, uint32_t cluster, uint32_t command,
                const MatterTlv::Element& fields, MatterTlv::Element* response, std::string& error,
                uint16_t timedMs = 0);
    bool Write(uint64_t nodeId, uint16_t endpoint, uint32_t cluster, uint32_t attribute,
               const MatterTlv::Element& value, std::string& error, uint16_t timedMs = 0);

    // Removes this fabric from the device, then forgets the device. With
    // `forgetAnyway` it is forgotten even when the device cannot be reached.
    bool RemoveNode(uint64_t nodeId, bool forgetAnyway, std::string& error);
    // Opens an enhanced commissioning window, so another app can add the
    // device to its own fabric with the code returned.
    bool OpenCommissioningWindow(uint64_t nodeId, uint16_t seconds, MatterSetupPayload& code, std::string& error);
    bool CloseCommissioningWindow(uint64_t nodeId, std::string& error);

    // Bindings: lets one device (`source`, on its endpoint) send commands of
    // `clusters` straight to another (`target`), with no controller between
    // them. First the target's access list gets an entry letting the source
    // operate those clusters on that endpoint - this fabric's entries are
    // read and written back whole, and nothing is written unless they show
    // this controller as administrator - then the source's Binding list gets
    // the target. A refused second step takes the first back. Binding the
    // same pair again replaces what was bound.
    bool Bind(uint64_t source, uint16_t sourceEndpoint, uint64_t target, uint16_t targetEndpoint,
              const std::vector<uint32_t>& clusters, std::string& error);
    // Takes the binding and the access entry away again.
    bool Unbind(uint64_t source, uint16_t sourceEndpoint, uint64_t target, uint16_t targetEndpoint,
                std::string& error);
    // A Binding list's entries, from its value.
    static std::vector<MatterBindingTarget> ParseBindings(const MatterTlv::Element& list);

    // Every fabric on a device - each app it is shared with, this one
    // included (the node record's FabricIndex) - read unfiltered.
    bool ReadFabrics(uint64_t nodeId, std::vector<MatterFabricDescriptor>& out, std::string& error);
    // Takes another app's fabric off a device: that app loses it. This
    // controller's own fabric is refused here; that is RemoveNode.
    bool RemoveFabricFromNode(uint64_t nodeId, uint8_t fabricIndex, std::string& error);

    std::vector<MatterNodeRecord> Nodes() const;
    bool GetNode(uint64_t nodeId, MatterNodeRecord& out) const;
    // The last value the device reported, from its subscription.
    bool GetAttribute(uint64_t nodeId, uint16_t endpoint, uint32_t cluster, uint32_t attribute,
                      MatterTlv::Element& out) const;
    // Every cached value of one node (endpoint, cluster, attribute).
    std::vector<MatterAttributeReport> GetAttributes(uint64_t nodeId) const;

    const MatterFabricKeys& Fabric() const { return fabric; }
    uint16_t LocalPort() const { return transport.LocalPort(); }

    MatterBytes SerializeState() const;

private:
    struct NodeState {
        MatterNodeRecord Record;
        std::shared_ptr<MatterSession> Session;
        uint32_t SubscriptionId = 0;
        uint16_t MaxInterval = 0;
        std::chrono::steady_clock::time_point LastReport;
        std::chrono::steady_clock::time_point NextAttempt;
        int Failures = 0;
        std::map<std::tuple<uint16_t, uint32_t, uint32_t>, MatterTlv::Element> Attributes;
    };

    // One list attribute, this fabric's entries; false with a reason when
    // the device does not have it.
    bool ReadList(uint64_t nodeId, uint16_t endpoint, uint32_t cluster, uint32_t attribute,
                  MatterTlv::Element& list, std::string& error);
    bool LoadState(const MatterBytes& state);
    void SaveState();
    bool Connect(uint64_t nodeId, std::shared_ptr<MatterSession>& session, std::string& error);
    bool Discover(uint64_t nodeId, MatterAddress& address, uint32_t& activeMs);
    template <typename Operation>
    bool WithSession(uint64_t nodeId, std::string& error, Operation operation);
    bool SubscribeNode(uint64_t nodeId, std::string& error);
    void Store(uint64_t nodeId, const std::vector<MatterAttributeReport>& reports, bool notify);
    void OnUnsolicited(std::shared_ptr<MatterExchange> exchange, MatterReceived message);
    void Maintain();
    void SetOnline(uint64_t nodeId, bool online);
    uint64_t NewNodeId();

    MatterTransport transport;
    MatterFabricKeys fabric;
    uint64_t nextNodeId = 0;
    std::string fabricLabel = "UltraCanvas";
    const MatterTrustStore* trustStore = nullptr;
    MatterAttestationLevel minimumAttestation = MatterAttestationLevel::UnknownMaker;

    mutable std::mutex mutex;
    std::map<uint64_t, NodeState> nodes;
    std::mutex connectMutex;   // one CASE handshake at a time

    AttributeCallback attributeCallback;
    NodeCallback nodeCallback;
    StateCallback stateCallback;

    std::atomic<bool> running{false};
    std::thread maintainer;
    std::condition_variable wake;
};

// Device type ids (Matter Device Library) this program sorts devices by.
namespace MatterDeviceType {
constexpr uint32_t OnOffLight = 0x0100;
constexpr uint32_t DimmableLight = 0x0101;
constexpr uint32_t ColorTemperatureLight = 0x010C;
constexpr uint32_t ExtendedColorLight = 0x010D;
constexpr uint32_t OnOffPlug = 0x010A;
constexpr uint32_t DimmablePlug = 0x010B;
constexpr uint32_t OnOffLightSwitch = 0x0103;
constexpr uint32_t DimmerSwitch = 0x0104;
constexpr uint32_t ColorDimmerSwitch = 0x0105;
constexpr uint32_t GenericSwitch = 0x000F;
constexpr uint32_t DoorLock = 0x000A;
constexpr uint32_t WindowCovering = 0x0202;
constexpr uint32_t Thermostat = 0x0301;
constexpr uint32_t Fan = 0x002B;
constexpr uint32_t TemperatureSensor = 0x0302;
constexpr uint32_t HumiditySensor = 0x0307;
constexpr uint32_t OccupancySensor = 0x0107;
constexpr uint32_t LightSensor = 0x0106;
constexpr uint32_t ContactSensor = 0x0015;
constexpr uint32_t WaterLeakDetector = 0x0043;
constexpr uint32_t SmokeCoAlarm = 0x0076;
constexpr uint32_t Speaker = 0x0022;
constexpr uint32_t Aggregator = 0x000E;
constexpr uint32_t RootNode = 0x0016;
constexpr uint32_t PowerSource = 0x0011;
constexpr uint32_t BridgedNode = 0x0013;
}  // namespace MatterDeviceType

}  // namespace SmartHome
}  // namespace UltraCanvas
