// MatterProtocol.h
// The Matter backend: a controller on the in-tree Matter stack
// (protocols/Matter/stack - no third-party SDK). It commissions devices that
// are already on the home's IP network - including ones shared from another
// Matter app, which opens a pairing window for exactly this - and controls
// them over CASE, with a subscription per device so the home sees changes as
// they happen. Devices that still need Wi-Fi or Thread credentials over
// Bluetooth are not reached.
//
// Version: 2.1.0 - bindings (access list + Binding cluster), a device's other apps
// Version: 2.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#pragma once

#include "SmartHomeProtocolBase.h"
#include "ISmartHomeProtocol.h"
#include "MatterController.h"
#include <memory>
#include <vector>
#include <map>
#include <thread>
#include <atomic>
#include <chrono>
#include <functional>
#include <mutex>
#include <tuple>

namespace UltraCanvas {
namespace SmartHome {

// Reported when a subscribed attribute changes. Mirrors the arguments of the
// internal OnAttributeChanged handler, but addresses the device by its
// UltraCanvas id rather than the Matter node id.
using OnAttributeChange = std::function<void(const std::string& deviceId,
                                             uint16_t endpoint,
                                             uint32_t clusterId,
                                             uint32_t attributeId,
                                             const std::string& value)>;

/**
 * @brief Matter fabric information
 */
struct MatterFabric {
    uint64_t FabricId = 0;              ///< Fabric identifier
    uint16_t VendorId = 0;              ///< Vendor ID
    std::string FabricLabel;            ///< User-friendly label
    std::string RootCertificate;        ///< Root CA certificate (PEM)
    bool IsActive = false;              ///< Active fabric flag
    uint64_t CreatedAt = 0;             ///< Creation timestamp
};

/**
 * @brief Matter node information
 */
struct MatterNode {
    uint64_t NodeId = 0;                ///< Node ID within fabric
    uint64_t FabricId = 0;              ///< Fabric this node belongs to
    std::string DeviceId;               ///< UltraCanvas device ID
    uint16_t VendorId = 0;              ///< Device vendor ID
    uint16_t ProductId = 0;             ///< Device product ID
    std::string VendorName;             ///< Vendor name
    std::string ProductName;            ///< Product name
    std::string SerialNumber;           ///< Serial number
    std::string SoftwareVersion;        ///< Software version
    std::vector<uint32_t> Endpoints;    ///< Available endpoints
    std::vector<uint32_t> DeviceTypes;  ///< Device type IDs
    bool SupportsOTA = false;           ///< OTA update support
    bool IsOnline = false;              ///< Online status
};

/**
 * @brief Matter commissioning parameters
 */
struct MatterCommissioningParams {
    std::string SetupCode;              ///< Manual pairing code (11 or 21 digits)
    std::string QRCode;                 ///< QR code payload
    uint16_t Discriminator = 0;         ///< Discriminator for discovery
    uint32_t SetupPinCode = 0;          ///< Setup PIN code
    uint16_t VendorId = 0;              ///< Expected vendor ID (optional)
    uint16_t ProductId = 0;             ///< Expected product ID (optional)
    bool UseThreadNetwork = false;      ///< Commission over Thread
    bool UseBLETransport = true;        ///< Use BLE for commissioning
    bool UseWiFiTransport = true;       ///< Use WiFi for commissioning
    int TimeoutSeconds = 120;           ///< Commissioning timeout
};

/**
 * @brief Matter cluster attribute
 */
struct MatterAttribute {
    uint32_t ClusterId = 0;             ///< Cluster ID
    uint32_t AttributeId = 0;           ///< Attribute ID
    std::string Value;                  ///< Attribute value (serialized)
    std::string DataType;               ///< Data type name
    bool Writable = false;              ///< Can be written
    bool Reportable = false;            ///< Supports reporting
};

/**
 * @brief Matter controller backend on the in-tree stack.
 *
 * One device per Matter node, except a bridge: each device behind it (each
 * bridged endpoint) is a device of its own, "matter-<node>-<endpoint>".
 * The fabric - its keys and the devices on it - is kept in one file
 * (SetStoragePath, or LoadConfig with a path; by default matter-fabric.bin
 * in the SmartHome data directory). Losing it loses control of the devices,
 * so it is written atomically and readable only by its owner.
 */
class MatterProtocol : public SmartHomeProtocolBase, public IMatterProtocol {
public:
    MatterProtocol();
    virtual ~MatterProtocol();

    // Both SmartHomeProtocolBase and IMatterProtocol override GetType();
    // under virtual inheritance neither dominates, so the concrete class has
    // to name the winner itself.
    SmartHomeProtocolType GetType() const override {
        return SmartHomeProtocolType::Matter;
    }

    bool Initialize() override;
    void Shutdown() override;

    // ===== HARDWARE =====
    // Matter needs no radio of its own: it rides on the IP network.
    bool IsHardwareAvailable() const override;
    std::vector<std::string> GetAvailableAdapters() const override;
    bool SelectAdapter(const std::string& adapterId) override;

    // ===== NETWORK =====
    bool FormNetwork(const std::string& networkName) override;
    bool JoinNetwork(const std::string& networkId) override;
    bool LeaveNetwork() override;
    NetworkTopology GetTopology() const override;

    // ===== DISCOVERY =====
    // Lists devices announcing an open pairing window (as discovered
    // devices); pairing one still needs its setup code.
    bool StartDiscovery(int timeoutSeconds = 30) override;
    void StopDiscovery() override;

    // ===== PAIRING =====
    // Matter has no "join mode": a device is added with its setup code
    // (CommissionWithCode, or PairDevice with "code"). StartPairing only
    // marks the window in which the manager forwards a code here.
    bool StartPairing(int timeoutSeconds = 120) override;
    void StopPairing() override;
    bool PermitJoin(int timeoutSeconds) override;

    // ===== DEVICE OPERATIONS =====
    bool RemoveDevice(const std::string& deviceId) override;
    bool InterviewDevice(const std::string& deviceId) override;
    std::vector<std::shared_ptr<ISmartHomeDevice>> GetDevices() const override;
    std::shared_ptr<ISmartHomeDevice> GetDevice(const std::string& deviceId) const override;
    std::vector<SmartHomeDeviceInfo> GetPairedDevices() override;
    std::string GetHardwareInfo() const override;
    bool PairDevice(const std::string& deviceId,
                    const std::map<std::string, std::string>& params) override;
    bool UnpairDevice(const std::string& deviceId) override;
    bool GetDeviceState(const std::string& deviceId,
                        std::map<std::string, std::string>& state) override;

    // ===== COMMANDS =====
    bool SendCommand(const std::string& deviceId,
                     const std::string& command,
                     const std::map<std::string, std::string>& params) override;
    bool SendGroupCommand(uint16_t groupId,
                          const std::string& command,
                          const std::map<std::string, std::string>& params) override;

    // ===== GROUPS (kept by this controller; commands go to each member) =====
    bool CreateGroup(uint16_t groupId, const std::string& name) override;
    bool DeleteGroup(uint16_t groupId) override;
    bool AddToGroup(const std::string& deviceId, uint16_t groupId) override;
    bool RemoveFromGroup(const std::string& deviceId, uint16_t groupId) override;
    std::vector<uint16_t> GetGroups() const override;
    std::vector<std::string> GetGroupMembers(uint16_t groupId) const override;

    // ===== BINDING =====
    // The source (a switch) gets the target (a light) in its Binding list,
    // for the clusters it sends that the target has, and the target's
    // access list lets the source operate them (MatterController::Bind).
    // GetBindings reads the source's list as its subscription last reported.
    bool BindDevices(const std::string& sourceId, const std::string& targetId) override;
    bool UnbindDevices(const std::string& sourceId, const std::string& targetId) override;
    std::vector<std::string> GetBindings(const std::string& deviceId) const override;

    // ===== OTHER APPS ON A DEVICE (its fabrics) =====
    std::vector<SmartHomeDeviceController> GetDeviceControllers(const std::string& deviceId) override;
    bool RemoveDeviceController(const std::string& deviceId, int index) override;

    // ===== OTA (a device updates itself from its maker; not driven here) =====
    bool StartOTAUpdate(const std::string& deviceId, const std::string& firmwarePath) override;
    int GetOTAProgress(const std::string& deviceId) const override;
    bool CancelOTAUpdate(const std::string& deviceId) override;

    // ===== SECURITY =====
    SmartHomeSecurityLevel GetSecurityLevel() const override;
    bool SetNetworkKey(const std::vector<uint8_t>& key) override;

    // ===== CONFIGURATION =====
    // `path` is the fabric file; Initialize reads it.
    bool LoadConfig(const std::string& path) override;
    bool SaveConfig(const std::string& path) override;
    void SetStoragePath(const std::string& path);

    std::vector<SmartHomeDeviceCategory> GetSupportedDeviceCategories() const override;

    // ===== MATTER-SPECIFIC (IMatterProtocol) =====
    // This controller has one fabric of its own; these report it.
    bool AddFabric(const MatterFabric& fabric);
    bool RemoveFabric(uint64_t fabricId);
    std::vector<MatterFabric> GetFabrics() const;

    // Opens a pairing window on a device so another Matter app can add it
    // too; GenerateSetupCode / GenerateQRCode then give the code to enter
    // there, until the window closes.
    bool OpenCommissioningWindow(const std::string& deviceId, int timeoutSeconds) override;
    bool CloseCommissioningWindow(const std::string& deviceId) override;
    std::string GenerateSetupCode(const std::string& deviceId) const override;
    std::string GenerateQRCode(const std::string& deviceId) const override;

    bool CommissionWithCode(const std::string& setupCode) override;
    bool CommissionWithQR(const std::string& qrPayload) override;
    bool CommissionWithParams(const MatterCommissioningParams& params);
    // Commissions at a known address ("host:port" or "[v6]:port"), skipping
    // discovery: for a device the network's mDNS does not reach.
    bool CommissionAt(const std::string& setupCode, const std::string& address);
    std::string GetLastError() const;

    bool ReadAttribute(const std::string& deviceId, uint16_t endpoint,
                       uint32_t clusterId, uint32_t attributeId,
                       std::string& outValue) override;
    bool WriteAttribute(const std::string& deviceId, uint16_t endpoint,
                        uint32_t clusterId, uint32_t attributeId,
                        const std::string& value) override;
    bool SubscribeAttribute(const std::string& deviceId, uint16_t endpoint,
                            uint32_t clusterId, uint32_t attributeId,
                            OnAttributeChange callback);
    bool InvokeCommand(const std::string& deviceId, uint16_t endpoint,
                       uint32_t clusterId, uint32_t commandId,
                       const std::map<std::string, std::string>& fields) override;

    // ===== MATTER NODE ACCESS =====
    MatterNode GetMatterNode(const std::string& deviceId) const;
    std::vector<MatterNode> GetAllMatterNodes() const;

    // ===== THREAD INTEGRATION =====
    // Thread devices are reached through the home's border router over IP;
    // this controller does not hand out Thread credentials.
    bool SetThreadDataset(const std::vector<uint8_t>& dataset);
    std::vector<uint8_t> GetThreadDataset() const;
    bool IsThreadBorderRouter() const;

    // ===== FOR THE DEVICE OBJECTS =====
    SmartHomeDeviceInfo GetUnitInfo(const std::string& deviceId) const;
    // The device's last reported value of an attribute on its endpoint.
    bool GetValue(const std::string& deviceId, uint32_t clusterId, uint32_t attributeId,
                  MatterTlv::Element& out) const;
    bool HasCluster(const std::string& deviceId, uint32_t clusterId) const;
    // 0-100, or -1 when the device reports no battery.
    int BatteryPercent(const std::string& deviceId) const;
    // Writes the device's own label, so other Matter apps show the name too.
    bool SetUnitName(const std::string& deviceId, const std::string& name);
    bool Refresh(const std::string& deviceId);

private:
    // A device as the home sees it: a node, or one bridged endpoint of one.
    struct Unit {
        std::string DeviceId;
        uint64_t NodeId = 0;
        uint16_t Endpoint = 1;
        bool Bridged = false;
        std::vector<uint32_t> DeviceTypes;
        std::vector<uint32_t> Clusters;
    };

    std::string DefaultStoragePath() const;
    bool LoadState(std::vector<uint8_t>& state, std::string& error) const;
    void SaveState(const std::vector<uint8_t>& state);
    void RebuildUnits();
    bool Commission(const MatterSetupPayload& payload, const MatterAddress* address);
    bool FindUnit(const std::string& deviceId, Unit& out) const;
    SmartHomeDeviceInfo UnitInfo(const Unit& unit, const MatterNodeRecord& node) const;
    SmartHomeDeviceCategory DetermineDeviceCategory(const std::vector<uint32_t>& deviceTypes) const;
    void OnAttribute(uint64_t nodeId, const MatterAttributeReport& report);
    void OnNodeOnline(uint64_t nodeId, bool online);
    MatterTlv::Element ValueFromText(const std::string& text) const;

    std::unique_ptr<MatterController> controller;
    std::string storagePath;
    std::string selectedAdapter;
    std::string lastError;

    mutable std::mutex matterMutex;
    std::map<std::string, Unit> units;   // deviceId -> unit
    std::map<std::string, std::shared_ptr<ISmartHomeDevice>> deviceObjects;
    std::map<uint64_t, uint64_t> lastSeen;   // nodeId -> when it last reported (ms since 1970)
    struct OpenWindow {
        MatterSetupPayload Code;
        std::chrono::steady_clock::time_point Expires;
    };
    std::map<std::string, OpenWindow> openWindows;   // deviceId -> the code it can be shared with
    std::map<std::string, MatterAddress> discoveredAddresses;   // discovered deviceId -> where it answers
    std::vector<std::pair<std::tuple<std::string, uint16_t, uint32_t, uint32_t>, OnAttributeChange>> attributeSubscriptions;

    std::map<uint16_t, std::string> groups;
    std::map<uint16_t, std::vector<std::string>> groupMembers;
    std::vector<uint8_t> threadDataset;
    std::thread discoveryThread;
    std::atomic<bool> running{false};
};

/**
 * @brief Factory function for Matter protocol
 */
std::shared_ptr<ISmartHomeProtocol> CreateMatterProtocol();

} // namespace SmartHome
} // namespace UltraCanvas
