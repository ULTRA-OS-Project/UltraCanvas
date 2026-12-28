// ThreadProtocol.h
// Thread, through the border routers already in the home
// Version: 2.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework
//
// A Thread network in a home is run by its border routers - an Apple TV or
// HomePod, a Google Nest hub, an Amazon Echo, a Home Assistant Connect stick
// or any OpenThread Border Router. Each one announces the network it serves
// over mDNS (_meshcop._udp, Thread 1.3 §8.4.8): its name, extended PAN ID,
// Thread version and state. This backend finds them; the devices on a Thread
// network speak Matter, so they are paired and controlled by the Matter
// backend, which reaches them through these border routers. Running a Thread
// radio of our own (OpenThread's RCP host) is not part of it.

#pragma once

#include "SmartHomeProtocolBase.h"
#include "ISmartHomeProtocol.h"
#include <memory>
#include <vector>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>

namespace UltraCanvas {
namespace SmartHome {

/**
 * @brief Thread network operational dataset
 */
struct ThreadDataset {
    std::string NetworkName;                    ///< Network name (max 16 chars)
    uint16_t PanId = 0;                         ///< PAN ID
    uint64_t ExtendedPanId = 0;                 ///< Extended PAN ID
    uint16_t Channel = 0;                       ///< Thread channel (11-26)
    std::array<uint8_t, 16> NetworkKey;         ///< 128-bit network key
    std::array<uint8_t, 16> MeshLocalPrefix;    ///< Mesh-local prefix
    std::array<uint8_t, 32> PSKc;               ///< Pre-Shared Key for Commissioner
    uint32_t ActiveTimestamp = 0;               ///< Dataset timestamp
    uint32_t SecurityPolicy = 0;                ///< Security policy flags
    uint8_t ChannelMask[4] = {0};               ///< Channel mask
};

/**
 * @brief Thread device role
 */
enum class ThreadDeviceRole {
    Disabled,           ///< Thread stack disabled
    Detached,           ///< Not attached to network
    Child,              ///< End device (sleepy or not)
    Router,             ///< Router
    Leader              ///< Network leader
};

/**
 * @brief Thread router information
 */
struct ThreadRouter {
    uint16_t Rloc16 = 0;                        ///< Router RLOC16
    uint8_t RouterId = 0;                       ///< Router ID
    uint64_t ExtAddress = 0;                    ///< Extended address
    bool IsLeader = false;                      ///< Is network leader
    int8_t LinkQualityIn = 0;                   ///< Incoming link quality
    int8_t LinkQualityOut = 0;                  ///< Outgoing link quality
    uint8_t Age = 0;                            ///< Entry age
    bool IsLinkEstablished = false;             ///< Link established
};

/**
 * @brief Thread child information
 */
struct ThreadChild {
    uint16_t Rloc16 = 0;                        ///< Child RLOC16
    uint64_t ExtAddress = 0;                    ///< Extended address
    std::string DeviceId;                       ///< UltraCanvas device ID
    bool IsRxOnWhenIdle = false;                ///< Receiver always on
    bool IsFullThreadDevice = false;            ///< Full Thread device (FTD)
    bool IsFullNetworkData = false;             ///< Has full network data
    uint32_t Timeout = 0;                       ///< Child timeout (seconds)
    uint32_t Age = 0;                           ///< Entry age
    uint32_t LastHeard = 0;                     ///< Last heard timestamp
};

/**
 * @brief Thread network diagnostics
 */
struct ThreadDiagnostics {
    uint32_t PartitionId = 0;                   ///< Network partition ID
    uint8_t LeaderWeight = 0;                   ///< Leader weight
    uint8_t LeaderRouterId = 0;                 ///< Leader router ID
    uint16_t LeaderRloc16 = 0;                  ///< Leader RLOC16
    uint8_t NetworkDataVersion = 0;             ///< Network data version
    uint8_t StableDataVersion = 0;              ///< Stable network data version
    uint16_t RouterCount = 0;                   ///< Number of routers
    uint16_t ChildCount = 0;                    ///< Number of children
    uint32_t Uptime = 0;                        ///< Network uptime (seconds)
};

/**
 * @brief Thread through the home's border routers
 *
 * Initialize() succeeds once at least one border router answers on mDNS; the
 * border routers are the backend's devices (category Gateway) and its
 * topology. A re-browse every minute notices one going or coming. The
 * dataset, commissioner and joiner calls need a Thread interface of our own
 * and return false; GetDataset() fills the network name and extended PAN ID
 * from what the border router announces.
 */
class ThreadProtocol : public SmartHomeProtocolBase, public IThreadProtocol {
public:
    ThreadProtocol();
    virtual ~ThreadProtocol();
    
    // ===== LIFECYCLE =====
    
    // Both SmartHomeProtocolBase and IThreadProtocol override GetType();
    // under virtual inheritance neither dominates, so the concrete class has
    // to name the winner itself.
    SmartHomeProtocolType GetType() const override {
        return SmartHomeProtocolType::Thread;
    }

    bool Initialize() override;
    void Shutdown() override;
    
    // ===== HARDWARE =====
    
    bool IsHardwareAvailable() const override;
    
    std::string GetHardwareInfo() const override;
    std::vector<std::string> GetAvailableAdapters() const override;
    bool SelectAdapter(const std::string& adapterId) override;
    
    // ===== NETWORK =====
    
    bool FormNetwork(const std::string& networkName) override;
    bool JoinNetwork(const std::string& networkId) override;
    bool LeaveNetwork() override;
    NetworkTopology GetTopology() const override;
    
    // ===== DISCOVERY =====
    
    bool StartDiscovery(int timeoutSeconds = 30) override;
    void StopDiscovery() override;
    
    // ===== PAIRING =====
    
    bool StartPairing(int timeoutSeconds = 120) override;
    void StopPairing() override;
    bool PermitJoin(int timeoutSeconds) override;
    
    // ===== DEVICE OPERATIONS =====
    
    bool RemoveDevice(const std::string& deviceId) override;
    bool InterviewDevice(const std::string& deviceId) override;
    std::vector<std::shared_ptr<ISmartHomeDevice>> GetDevices() const override;
    std::shared_ptr<ISmartHomeDevice> GetDevice(const std::string& deviceId) const override;
    std::vector<SmartHomeDeviceInfo> GetPairedDevices() override;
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
    
    // ===== GROUPS =====
    
    bool CreateGroup(uint16_t groupId, const std::string& name) override;
    bool DeleteGroup(uint16_t groupId) override;
    bool AddToGroup(const std::string& deviceId, uint16_t groupId) override;
    bool RemoveFromGroup(const std::string& deviceId, uint16_t groupId) override;
    std::vector<uint16_t> GetGroups() const override;
    std::vector<std::string> GetGroupMembers(uint16_t groupId) const override;
    
    // ===== BINDING =====
    
    bool BindDevices(const std::string& sourceId, const std::string& targetId) override;
    bool UnbindDevices(const std::string& sourceId, const std::string& targetId) override;
    std::vector<std::string> GetBindings(const std::string& deviceId) const override;
    
    // ===== OTA =====
    
    bool StartOTAUpdate(const std::string& deviceId, const std::string& firmwarePath) override;
    int GetOTAProgress(const std::string& deviceId) const override;
    bool CancelOTAUpdate(const std::string& deviceId) override;
    
    // ===== SECURITY =====
    
    SmartHomeSecurityLevel GetSecurityLevel() const override;
    bool SetNetworkKey(const std::vector<uint8_t>& key) override;
    
    // ===== CONFIGURATION =====
    
    bool LoadConfig(const std::string& path) override;
    bool SaveConfig(const std::string& path) override;
    
    std::vector<SmartHomeDeviceCategory> GetSupportedDeviceCategories() const override;
    
    // ===== THREAD-SPECIFIC (IThreadProtocol) =====
    
    bool IsBorderRouter() const override;
    bool EnableBorderRouter(bool enable) override;
    
    uint64_t GetExtendedPanId() const override;
    uint16_t GetPanId() const override;
    uint16_t GetChannel() const override;
    
    std::vector<uint8_t> GetActiveDataset() const override;
    bool SetActiveDataset(const std::vector<uint8_t>& dataset) override;
    
    std::vector<uint8_t> GetPendingDataset() const override;
    bool SetPendingDataset(const std::vector<uint8_t>& dataset) override;
    
    bool StartCommissioner() override;
    void StopCommissioner() override;
    bool IsCommissionerActive() const override;
    
    bool AddJoiner(const std::string& eui64, const std::string& pskd, uint32_t timeout) override;
    bool RemoveJoiner(const std::string& eui64) override;
    
    std::string GetMeshLocalAddress() const override;
    std::vector<std::string> GetIPv6Addresses() const override;
    
    // ===== ADDITIONAL THREAD METHODS =====
    
    // Dataset management
    ThreadDataset GetDataset() const;
    bool SetDataset(const ThreadDataset& dataset);
    bool GenerateDataset(const std::string& networkName, uint16_t channel = 0);
    
    // Role and state
    ThreadDeviceRole GetDeviceRole() const;
    bool IsAttached() const;
    bool IsLeader() const;
    bool IsRouter() const;
    
    // Network state
    ThreadDiagnostics GetThreadDiagnostics() const;
    std::vector<ThreadRouter> GetRouterTable() const;
    std::vector<ThreadChild> GetChildTable() const;
    
    // Neighbor discovery
    std::vector<ThreadRouter> GetNeighborTable() const;
    bool PingDevice(const std::string& address, uint32_t timeoutMs = 2000);
    
    // Multicast
    bool SendMulticast(const std::string& address, const std::vector<uint8_t>& data);
    bool JoinMulticastGroup(const std::string& address);
    bool LeaveMulticastGroup(const std::string& address);
    
    // Service discovery
    bool RegisterService(const std::string& serviceName, uint16_t port,
                         const std::vector<std::pair<std::string, std::string>>& txtRecords);
    bool UnregisterService(const std::string& serviceName);
    std::vector<std::string> DiscoverServices(const std::string& serviceType);
    
    // External commissioning
    bool SetPSKc(const std::string& pskc);
    std::string GetPSKc() const;
    
    // ===== BORDER ROUTERS =====

    // One border router as its _meshcop._udp announcement describes it.
    struct BorderRouter {
        std::string InstanceName;       // "OpenThread BR 4A2F"
        std::string Host;
        uint16_t Port = 0;              // MeshCoP (commissioner) port
        std::vector<std::string> Addresses;
        std::string NetworkName;        // nn
        uint64_t ExtendedPanId = 0;     // xp
        std::string ThreadVersion;      // tv
        std::string VendorName;         // vn
        std::string ModelName;          // mn
        uint64_t ExtendedAddress = 0;   // xa
        uint32_t PartitionId = 0;       // pt
        uint32_t StateBitmap = 0;       // sb
        bool InterfaceActive = false;   // sb bits 3-4 == 2: the Thread interface is up
        ThreadDeviceRole Role = ThreadDeviceRole::Disabled;   // sb bits 9-10
        bool IsPrimaryBackboneRouter = false;   // sb bit 8
    };

    std::vector<BorderRouter> GetBorderRouters() const;

    // Reads one _meshcop._udp TXT record set; public for the tests.
    static BorderRouter ParseMeshcop(const std::map<std::string, std::string>& txt);

private:
    void Refresh(int timeoutMs);        // browse, then merge into borderRouters
    void RefreshLoop();
    SmartHomeDeviceInfo ToDeviceInfo(const BorderRouter& router) const;
    std::string DeviceIdFor(const BorderRouter& router) const;
    std::string Eui64ToString(uint64_t eui64) const;
    uint64_t StringToEui64(const std::string& str) const;
    std::string RoleToString(ThreadDeviceRole role) const;

    mutable std::mutex routersMutex;
    std::vector<BorderRouter> borderRouters;
    std::chrono::steady_clock::time_point lastBrowse{};
    bool browsed = false;
    std::string selectedNetwork;        // extended PAN ID as hex; empty = the first one found

    std::map<uint16_t, std::string> groups;
    std::map<uint16_t, std::vector<std::string>> groupMembers;

    std::thread refreshThread;
    std::mutex refreshMutex;
    std::condition_variable refreshWake;
    std::atomic<bool> running{false};
};

std::shared_ptr<ISmartHomeProtocol> CreateThreadProtocol();

} // namespace SmartHome
} // namespace UltraCanvas
