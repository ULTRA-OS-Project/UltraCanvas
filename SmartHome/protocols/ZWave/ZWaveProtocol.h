// ZWaveProtocol.h
// Z-Wave Protocol Implementation for UltraCanvas SmartHome
// Version: 2.3.1 - the S2 sequence number last sent to each secure node is saved
//                 with the keys at shutdown, and the next start carries on past it
// Version: 2.3.0 - GetDeviceParameters / SetDeviceParameter / RefreshDeviceParameters,
//                 IsDeviceFailed / ReplaceFailedDevice for the facade; "settings" capability tag
// Version: 2.2.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework
//
// 2.1.0: S0 and S2 security (security/). A node that asks for it is handed
// its keys as it joins - S2 Access Control and Authenticated ask the person
// for the device's PIN through SetOnPairingInput / ProvidePairingInput - and
// its secure command classes travel encrypted from then on, so door locks
// can be controlled. The network keys, and which a node holds, are kept in
// an owner-only file per network (SetSecurityStoragePath).
// 2.0.0: talks the Z-Wave Serial API itself (serialapi/) instead of going
// through OpenZWave, so the backend needs no third-party library and builds
// on Linux, macOS and Windows.

#pragma once

#include "ISmartHomeProtocol.h"
#include "SmartHomeProtocolBase.h"
#include <string>
#include <vector>
#include <map>
#include <set>
#include <memory>
#include <functional>
#include <mutex>
#include <thread>
#include <atomic>
#include <queue>
#include <chrono>
#include <condition_variable>
#include <deque>

#include "serialapi/ZWaveSerialApi.h"

namespace UltraCanvas {
namespace SmartHome {

namespace ZWaveSecurity {
class SecurityManager;
enum class SecurityClass : uint8_t;
}  // namespace ZWaveSecurity

// ============================================================================
// Z-WAVE TYPES AND ENUMERATIONS
// ============================================================================

/**
 * @brief Z-Wave node types
 */
enum class ZWaveNodeType {
    Unknown,
    Controller,           ///< Primary/secondary controller
    StaticController,     ///< Static controller
    Slave,               ///< Routing slave
    RoutingSlave,        ///< Routing slave with routing capabilities
    EnhancedSlave        ///< Enhanced slave (Z-Wave Plus)
};

/**
 * @brief Z-Wave device roles
 */
enum class ZWaveDeviceRole {
    Unknown,
    CentralController,
    SubController,
    PortableController,
    ReportingController,
    PortableSlave,
    AlwaysOnSlave,
    SleepingReportingSlave,
    SleepingListeningSlave
};

/**
 * @brief Z-Wave security levels
 */
enum class ZWaveSecurityLevel {
    NoSecurity,
    S0,                  ///< S0 security (legacy)
    S2Unauthenticated,   ///< S2 unauthenticated
    S2Authenticated,     ///< S2 authenticated
    S2AccessControl      ///< S2 access control (highest)
};

/**
 * @brief Z-Wave command classes
 */
enum class ZWaveCommandClass : uint8_t {
    NoOperation = 0x00,
    Basic = 0x20,
    ControllerReplication = 0x21,
    ApplicationStatus = 0x22,
    ZIPServices = 0x23,
    ZIPServer = 0x24,
    SwitchBinary = 0x25,
    SwitchMultilevel = 0x26,
    SwitchAll = 0x27,
    SwitchToggleBinary = 0x28,
    SwitchToggleMultilevel = 0x29,
    ChimneyFan = 0x2A,
    SceneActivation = 0x2B,
    SceneActuatorConf = 0x2C,
    SceneControllerConf = 0x2D,
    ZIPClient = 0x2E,
    ZIPAdvServices = 0x2F,
    SensorBinary = 0x30,
    SensorMultilevel = 0x31,
    Meter = 0x32,
    SwitchColor = 0x33,
    NetworkManagementInclusion = 0x34,
    MeterPulse = 0x35,
    BasicTariff = 0x36,
    HrvStatus = 0x37,
    HrvControl = 0x39,
    DCP = 0x3A,
    DCPConfig = 0x3B,
    MeterTableConfig = 0x3C,
    MeterTableMonitor = 0x3D,
    MeterTablePush = 0x3E,
    Prepayment = 0x3F,
    ThermostatMode = 0x40,
    PrepaymentEncapsulation = 0x41,
    ThermostatOperatingState = 0x42,
    ThermostatSetpoint = 0x43,
    ThermostatFanMode = 0x44,
    ThermostatFanState = 0x45,
    ClimateControlSchedule = 0x46,
    ThermostatSetback = 0x47,
    RateTblConfig = 0x48,
    RateTblMonitor = 0x49,
    TariffConfig = 0x4A,
    TariffTableMonitor = 0x4B,
    DoorLockLogging = 0x4C,
    NetworkManagementBasic = 0x4D,
    ScheduleEntryLock = 0x4E,
    ZIP6LoWPAN = 0x4F,
    BasicWindowCovering = 0x50,
    MtpWindowCovering = 0x51,
    NetworkManagementProxy = 0x52,
    Schedule = 0x53,
    NetworkManagementPrimary = 0x54,
    TransportService = 0x55,
    CRC16Encapsulation = 0x56,
    ApplicationCapability = 0x57,
    ZIPNaming = 0x58,
    Association = 0x85,
    AssociationGrpInfo = 0x59,
    Version = 0x86,
    Indicator = 0x87,
    Proprietary = 0x88,
    Language = 0x89,
    Time = 0x8A,
    TimeParameters = 0x8B,
    GeographicLocation = 0x8C,
    Configuration = 0x70,
    Alarm = 0x71,
    ManufacturerSpecific = 0x72,
    Powerlevel = 0x73,
    InclusionController = 0x74,
    Protection = 0x75,
    Lock = 0x76,
    NodeNaming = 0x77,
    FirmwareUpdate = 0x7A,
    GroupingName = 0x7B,
    RemoteAssociationActivate = 0x7C,
    RemoteAssociation = 0x7D,
    Battery = 0x80,
    Clock = 0x81,
    Hail = 0x82,
    WakeUp = 0x84,
    MultiChannel = 0x60,
    MultiChannelAssociation = 0x8E,
    DoorLock = 0x62,
    UserCode = 0x63,
    HumidityControlSetpoint = 0x64,
    DMX = 0x65,
    BarrierOperator = 0x66,
    NetworkManagementInstallationMaintenance = 0x67,
    ZIPGateway = 0x5F,
    ZIPPortal = 0x61,
    Mailbox = 0x69,
    WindowCovering = 0x6A,
    Irrigation = 0x6B,
    Supervision = 0x6C,
    HumidityControlMode = 0x6D,
    HumidityControlOperatingState = 0x6E,
    EntryControl = 0x6F,
    Security = 0x98,
    Security2 = 0x9F,
    SensorConfiguration = 0x9E,
    SimpleAvControl = 0x94,
    AvContentDirectoryMd = 0x95,
    AvRendererStatus = 0x96,
    AvContentSearchMd = 0x97,
    SilenceAlarm = 0x9D,
    SensorAlarm = 0x9C,
    MarkAntitheft = 0x5D,
    AntitheftUnlock = 0x7E,
    Antitheft = 0x5E,
    SoundSwitch = 0x79,
    CentralScene = 0x5B,
    IPAssociation = 0x5C,
    DeviceResetLocally = 0x5A,
    AntiTheft = 0x5D,
    ZWavePlusInfo = 0x5E,
    MultiCmd = 0x8F,
    MultiInstance = 0x60,
    EnergyProduction = 0x90,
    ManufacturerProprietary = 0x91,
    ScreenMd = 0x92,
    ScreenAttributes = 0x93,
    AuthenticationMediaWrite = 0xA1,
    Authentication = 0xA2,
    NonInteroperable = 0xF0
};

/**
 * @brief Z-Wave notification types
 */
enum class ZWaveNotificationType {
    ValueAdded,
    ValueRemoved,
    ValueChanged,
    ValueRefreshed,
    Group,
    NodeNew,
    NodeAdded,
    NodeRemoved,
    NodeProtocolInfo,
    NodeNaming,
    NodeEvent,
    PollingDisabled,
    PollingEnabled,
    SceneEvent,
    CreateButton,
    DeleteButton,
    ButtonOn,
    ButtonOff,
    DriverReady,
    DriverFailed,
    DriverReset,
    EssentialNodeQueriesComplete,
    NodeQueriesComplete,
    AwakeNodesQueried,
    AllNodesQueriedSomeDead,
    AllNodesQueried,
    Notification,
    DriverRemoved,
    ControllerCommand,
    NodeReset,
    UserAlerts,
    ManufacturerSpecificDBReady
};

/**
 * @brief Z-Wave value type
 */
enum class ZWaveValueType {
    Boolean,
    Byte,
    Decimal,
    Int,
    List,
    Schedule,
    Short,
    String,
    Button,
    Raw,
    BitSet
};

/**
 * @brief Z-Wave value genre
 */
enum class ZWaveValueGenre {
    Basic,
    User,
    Config,
    System,
    Count
};

/**
 * @brief Z-Wave inclusion mode
 */
enum class ZWaveInclusionMode {
    Normal,
    NetworkWide,       ///< Network-wide inclusion (NWI)
    LowPower          ///< Low power inclusion
};

/**
 * @brief Z-Wave controller state
 */
enum class ZWaveControllerState {
    Normal,
    Starting,
    Cancel,
    Error,
    Waiting,
    Sleeping,
    InProgress,
    Completed,
    Failed,
    NodeOK,
    NodeFailed
};

// ============================================================================
// Z-WAVE VALUE REPRESENTATION
// ============================================================================

/**
 * @brief Represents a Z-Wave value
 */
struct ZWaveValue {
    uint32_t HomeId = 0;
    uint8_t NodeId = 0;
    ZWaveValueGenre Genre = ZWaveValueGenre::User;
    ZWaveCommandClass CommandClass = ZWaveCommandClass::NoOperation;
    uint8_t Instance = 0;
    uint16_t Index = 0;
    ZWaveValueType Type = ZWaveValueType::Boolean;
    
    std::string Label;
    std::string Units;
    std::string Help;
    
    bool ReadOnly = false;
    bool WriteOnly = false;
    bool IsSet = false;
    bool IsPolled = false;
    
    // Value storage (use appropriate field based on Type)
    bool BoolValue = false;
    uint8_t ByteValue = 0;
    int32_t IntValue = 0;
    int16_t ShortValue = 0;
    float DecimalValue = 0.0f;
    std::string StringValue;
    std::vector<uint8_t> RawValue;
    std::vector<std::string> ListItems;
    int ListSelection = 0;

    // A configuration parameter's range and default, when the node said
    // (Configuration version 3 and later).
    bool HasRange = false;
    int64_t MinValue = 0;
    int64_t MaxValue = 0;
    int64_t DefaultValue = 0;
    
    // Unique identifier
    uint64_t GetId() const {
        return (static_cast<uint64_t>(HomeId) << 32) |
               (static_cast<uint64_t>(NodeId) << 24) |
               (static_cast<uint64_t>(CommandClass) << 16) |
               (static_cast<uint64_t>(Instance) << 8) |
               Index;
    }
};

/**
 * @brief Z-Wave node information
 */
struct ZWaveNode {
    uint32_t HomeId = 0;
    uint8_t NodeId = 0;
    
    ZWaveNodeType NodeType = ZWaveNodeType::Unknown;
    ZWaveDeviceRole Role = ZWaveDeviceRole::Unknown;
    ZWaveSecurityLevel Security = ZWaveSecurityLevel::NoSecurity;
    
    std::string Name;
    std::string Location;
    std::string ManufacturerName;
    std::string ProductName;
    std::string ProductType;
    std::string ProductId;
    
    uint16_t ManufacturerId = 0;
    uint16_t ProductTypeId = 0;
    uint16_t ProductIdNum = 0;
    
    bool IsListening = false;      ///< Always on (not battery)
    bool IsFrequentListening = false;  ///< FLiRS device
    bool IsBeaming = false;        ///< Supports beaming
    bool IsRouting = false;        ///< Acts as router
    bool IsSecurityDevice = false;
    bool IsZWavePlus = false;
    
    bool IsAwake = false;
    bool IsFailed = false;
    bool IsReady = false;
    
    uint8_t BasicType = 0;
    uint8_t GenericType = 0;
    uint8_t SpecificType = 0;
    
    std::set<ZWaveCommandClass> CommandClasses;
    std::map<uint64_t, ZWaveValue> Values;

    // Security: the keys the node holds, as bits of a KEX message (0 S2
    // Unauthenticated, 1 S2 Authenticated, 2 S2 Access Control, 7 S0); the
    // command classes it takes only encrypted; its S2 device-specific key as
    // printed on it.
    uint8_t GrantedKeys = 0;
    std::set<ZWaveCommandClass> SecureCommandClasses;
    std::string Dsk;
    
    // Neighbors
    std::vector<uint8_t> Neighbors;
    
    // Last communication
    std::chrono::system_clock::time_point LastSeen;
    std::chrono::system_clock::time_point LastWakeUp;
};

/**
 * @brief Z-Wave network statistics
 */
struct ZWaveNetworkStats {
    uint32_t HomeId = 0;
    uint8_t ControllerNodeId = 0;
    
    int TotalNodes = 0;
    int ActiveNodes = 0;
    int FailedNodes = 0;
    int SleepingNodes = 0;
    
    uint64_t MessagesSent = 0;
    uint64_t MessagesReceived = 0;
    uint64_t MessagesFailed = 0;
    
    std::chrono::system_clock::time_point LastActivity;
};

/**
 * @brief Z-Wave association group
 */
struct ZWaveAssociationGroup {
    uint8_t GroupIndex = 0;
    std::string Label;
    uint8_t MaxAssociations = 0;
    std::vector<uint8_t> Members;
    bool IsMultiChannel = false;
};

/**
 * @brief Z-Wave scene
 */
struct ZWaveScene {
    uint8_t SceneId = 0;
    std::string Label;
    std::vector<ZWaveValue> Values;
};

// ============================================================================
// CALLBACKS
// ============================================================================

using ZWaveNodeCallback = std::function<void(const ZWaveNode&)>;
using ZWaveValueCallback = std::function<void(const ZWaveValue&)>;
using ZWaveNotificationCallback = std::function<void(ZWaveNotificationType, const ZWaveNode*, const ZWaveValue*)>;
using ZWaveControllerCallback = std::function<void(ZWaveControllerState, const std::string&)>;
using ZWaveInclusionCallback = std::function<void(bool success, uint8_t nodeId, const std::string& message)>;

// ============================================================================
// Z-WAVE PROTOCOL CLASS
// ============================================================================

namespace ZWaveCC { struct Report; }

/**
 * @brief Z-Wave protocol implementation over the Serial API
 *
 * Talks to a Z-Wave controller stick (any Serial API controller: Aeotec
 * Z-Stick, Zooz ZST10/ZST39, UZB, RaZberry...) on a serial port:
 * - finds the stick by asking each serial port for a Serial API version
 * - reads the network the stick already holds (home id, node list)
 * - includes and excludes nodes (without S0/S2 security)
 * - switches, dimmers, covers, colour, sensors, meters, notifications,
 *   battery, thermostats, door locks; association, wake-up, configuration
 * - keeps commands for sleeping nodes until they wake up
 */
class ZWaveProtocol : public SmartHomeProtocolBase {
public:
    ZWaveProtocol();
    virtual ~ZWaveProtocol();
    
    // ===== ISmartHomeProtocol Implementation =====
    
    bool Initialize() override;
    void Shutdown() override;
    bool IsInitialized() const override { return initialized; }
    
    SmartHomeProtocolType GetType() const override { return SmartHomeProtocolType::ZWave; }
    std::string GetName() const override { return "Z-Wave"; }
    std::string GetVersion() const override;
    
    bool StartDiscovery(int timeoutSeconds) override;
    void StopDiscovery() override;
    bool IsDiscovering() const override { return discovering; }
    std::vector<SmartHomeDeviceInfo> GetDiscoveredDevices() const override;
    
    bool PairDevice(const std::string& deviceId, 
                   const std::map<std::string, std::string>& params) override;
    bool UnpairDevice(const std::string& deviceId) override;
    
    bool SendCommand(const std::string& deviceId, const std::string& command,
                    const std::map<std::string, std::string>& params) override;
    
    bool GetDeviceState(const std::string& deviceId,
                       std::map<std::string, std::string>& state) override;
    
    std::vector<SmartHomeDeviceInfo> GetPairedDevices() override;
    
    // ===== Z-Wave Specific: Controller Management =====
    
    /**
     * @brief Set the controller device path
     * @param path Device path (e.g., "/dev/ttyUSB0", "/dev/ttyACM0")
     */
    void SetControllerPath(const std::string& path);
    
    /**
     * @brief Get the controller device path
     * @return Current controller path
     */
    std::string GetControllerPath() const { return controllerPath; }

    // ISmartHomeProtocol methods the backend had no declaration for.
    std::vector<SmartHomeDeviceCategory> GetSupportedDeviceCategories() const override;
    bool IsHardwareAvailable() const override;
    std::string GetHardwareInfo() const override;
    std::vector<std::string> GetAvailableAdapters() const override;
    bool SelectAdapter(const std::string& adapterId) override;
    bool FormNetwork(const std::string& networkName = "") override;
    bool JoinNetwork(const std::string& networkId) override;
    bool LeaveNetwork() override;
    NetworkTopology GetTopology() const override;

    // Pairing on Z-Wave is inclusion, and unpairing is exclusion.
    bool StartPairing(int timeoutSeconds = 60) override;
    void StopPairing() override;

    std::vector<std::shared_ptr<ISmartHomeDevice>> GetDevices() const override;
    std::shared_ptr<ISmartHomeDevice> GetDevice(const std::string& deviceId) const override;
    bool RemoveDevice(const std::string& deviceId) override;
    bool InterviewDevice(const std::string& deviceId) override;
    SmartHomeSecurityLevel GetSecurityLevel() const override;
    bool LoadConfig(const std::string& path) override;
    bool SaveConfig(const std::string& path) override;
    
    /**
     * @brief Kept for callers written against the OpenZWave backend; the
     * Serial API backend reads no device database and ignores it.
     */
    void SetConfigPath(const std::string& path);
    
    /**
     * @brief The directory the network's security keys are kept in (the
     * same as SetSecurityStoragePath with that directory). The network itself
     * lives in the controller stick, and names and rooms in the home's store.
     */
    void SetUserPath(const std::string& path);

    /**
     * @brief Where the S0/S2 network keys, and the keys each node holds, are
     * kept: a directory (one file per network inside it) or empty for the
     * default (ULTRA/SmartHome in the user's data directory). Set it before
     * Initialize(). Anyone with the file can read and control the secure
     * devices of that network, so it is written readable by its owner only.
     */
    void SetSecurityStoragePath(const std::string& directory);
    std::string GetSecurityFilePath() const;

    // An S2 device that wants Authenticated or Access Control keys is added
    // only with its PIN: asked for through this callback while it joins.
    void SetOnPairingInput(OnProtocolPairingInput callback) override;
    bool ProvidePairingInput(const std::string& value) override;

    // The facade's device settings (configuration parameters) and failed
    // devices: RequestAllConfigParams / RequestConfigParam / SetConfigParam
    // and IsNodeFailed / ReplaceFailedNode by device id.
    std::vector<SmartHomeDeviceParameter> GetDeviceParameters(const std::string& deviceId) const override;
    bool RefreshDeviceParameters(const std::string& deviceId, int number) override;
    bool SetDeviceParameter(const std::string& deviceId, int number, int64_t value) override;
    bool IsReadingDeviceParameters(const std::string& deviceId) const override;
    bool IsDeviceFailed(const std::string& deviceId) const override;
    bool ReplaceFailedDevice(const std::string& deviceId) override;
    
    /**
     * @brief Get home ID of the Z-Wave network
     * @return Home ID (0 if not initialized)
     */
    uint32_t GetHomeId() const { return homeId; }
    
    /**
     * @brief Get controller node ID
     * @return Node ID of the controller
     */
    uint8_t GetControllerNodeId() const { return controllerNodeId; }
    
    /**
     * @brief Check if controller is a primary controller
     * @return true if primary
     */
    bool IsPrimaryController() const;
    
    /**
     * @brief Check if controller is a static update controller (SUC)
     * @return true if SUC
     */
    bool IsStaticUpdateController() const;
    
    /**
     * @brief Soft reset the controller
     * @return true if successful
     */
    bool SoftResetController();
    
    /**
     * @brief Hard reset the controller (factory reset)
     * @return true if successful
     */
    bool HardResetController();
    
    // ===== Z-Wave Specific: Node Management =====
    
    /**
     * @brief Start inclusion mode to add new nodes
     * @param mode Inclusion mode
     * @param secure Use secure inclusion
     * @return true if inclusion started
     */
    bool StartInclusion(ZWaveInclusionMode mode = ZWaveInclusionMode::Normal,
                       bool secure = true);
    
    /**
     * @brief Stop inclusion mode
     * @return true if stopped
     */
    bool StopInclusion();
    
    /**
     * @brief Start exclusion mode to remove nodes
     * @return true if exclusion started
     */
    bool StartExclusion();
    
    /**
     * @brief Stop exclusion mode
     * @return true if stopped
     */
    bool StopExclusion();
    
    /**
     * @brief Check if a node has failed
     * @param nodeId Node ID
     * @return true if node is marked as failed
     */
    bool IsNodeFailed(uint8_t nodeId) const;
    
    /**
     * @brief Remove a failed node from the network
     * @param nodeId Node ID
     * @return true if removal started
     */
    bool RemoveFailedNode(uint8_t nodeId);
    
    /**
     * @brief Replace a failed node: the new device takes its node id, so
     *        the home and other nodes' associations keep pointing at it.
     * @param nodeId Node ID to replace
     * @return true once the controller waits for the new device's inclusion
     *         button; the outcome comes through onControllerState (Completed
     *         "Device replaced", or Failed) and a fresh interview
     */
    bool ReplaceFailedNode(uint8_t nodeId);
    
    /**
     * @brief Request node neighbor update
     * @param nodeId Node ID
     * @return true if request sent
     */
    bool RequestNodeNeighborUpdate(uint8_t nodeId);
    
    /**
     * @brief Refresh node information
     * @param nodeId Node ID
     * @return true if refresh started
     */
    bool RefreshNodeInfo(uint8_t nodeId);
    
    /**
     * @brief Request all configuration parameters. A node with Configuration
     *        version 3 or later lists them itself, with names, help text,
     *        range and default; each becomes a Config value. Older nodes
     *        cannot say which they have: ask one at a time with
     *        RequestConfigParam. A sleeping node is asked at its next wake-up.
     * @param nodeId Node ID
     * @return true if the node has Configuration and the walk started
     */
    bool RequestAllConfigParams(uint8_t nodeId);
    
    /**
     * @brief Get node information
     * @param nodeId Node ID
     * @return Node info (nullptr if not found)
     */
    const ZWaveNode* GetNode(uint8_t nodeId) const;
    
    /**
     * @brief Get all nodes
     * @return Map of node ID to node info
     */
    std::map<uint8_t, ZWaveNode> GetAllNodes() const;
    
    /**
     * @brief Set node name
     * @param nodeId Node ID
     * @param name New name
     * @return true if successful
     */
    bool SetNodeName(uint8_t nodeId, const std::string& name);
    
    /**
     * @brief Set node location
     * @param nodeId Node ID
     * @param location Location string
     * @return true if successful
     */
    bool SetNodeLocation(uint8_t nodeId, const std::string& location);
    
    // ===== Z-Wave Specific: Value Operations =====
    
    /**
     * @brief Get a value from a node
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance number
     * @param index Value index
     * @return Value (nullptr if not found)
     */
    const ZWaveValue* GetValue(uint8_t nodeId, ZWaveCommandClass commandClass,
                               uint8_t instance = 1, uint16_t index = 0) const;
    
    /**
     * @brief Set a boolean value
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance
     * @param index Index
     * @param value Value to set
     * @return true if successful
     */
    bool SetValueBool(uint8_t nodeId, ZWaveCommandClass commandClass,
                     uint8_t instance, uint16_t index, bool value);
    
    /**
     * @brief Set a byte value
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance
     * @param index Index
     * @param value Value to set
     * @return true if successful
     */
    bool SetValueByte(uint8_t nodeId, ZWaveCommandClass commandClass,
                     uint8_t instance, uint16_t index, uint8_t value);
    
    /**
     * @brief Set an integer value
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance
     * @param index Index
     * @param value Value to set
     * @return true if successful
     */
    bool SetValueInt(uint8_t nodeId, ZWaveCommandClass commandClass,
                    uint8_t instance, uint16_t index, int32_t value);
    
    /**
     * @brief Set a decimal (float) value
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance
     * @param index Index
     * @param value Value to set
     * @return true if successful
     */
    bool SetValueDecimal(uint8_t nodeId, ZWaveCommandClass commandClass,
                        uint8_t instance, uint16_t index, float value);
    
    /**
     * @brief Set a list selection value
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance
     * @param index Index
     * @param selection Selection string
     * @return true if successful
     */
    bool SetValueList(uint8_t nodeId, ZWaveCommandClass commandClass,
                     uint8_t instance, uint16_t index, const std::string& selection);
    
    /**
     * @brief Press a button value
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance
     * @param index Index
     * @return true if successful
     */
    bool PressButton(uint8_t nodeId, ZWaveCommandClass commandClass,
                    uint8_t instance, uint16_t index);
    
    /**
     * @brief Release a button value
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance
     * @param index Index
     * @return true if successful
     */
    bool ReleaseButton(uint8_t nodeId, ZWaveCommandClass commandClass,
                      uint8_t instance, uint16_t index);
    
    /**
     * @brief Refresh a value from the device
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance
     * @param index Index
     * @return true if refresh requested
     */
    bool RefreshValue(uint8_t nodeId, ZWaveCommandClass commandClass,
                     uint8_t instance, uint16_t index);
    
    // ===== Z-Wave Specific: Device Commands =====
    
    /**
     * @brief Turn switch on
     * @param nodeId Node ID
     * @param instance Instance (default 1)
     * @return true if command sent
     */
    bool SwitchOn(uint8_t nodeId, uint8_t instance = 1);
    
    /**
     * @brief Turn switch off
     * @param nodeId Node ID
     * @param instance Instance (default 1)
     * @return true if command sent
     */
    bool SwitchOff(uint8_t nodeId, uint8_t instance = 1);
    
    /**
     * @brief Set dimmer level
     * @param nodeId Node ID
     * @param level Level 0-99 (0=off, 99=full, 255=last non-zero)
     * @param instance Instance (default 1)
     * @return true if command sent
     */
    bool SetLevel(uint8_t nodeId, uint8_t level, uint8_t instance = 1);
    
    /**
     * @brief Set thermostat setpoint
     * @param nodeId Node ID
     * @param temperature Temperature in device units
     * @param setpointType Setpoint type index
     * @return true if command sent
     */
    bool SetThermostatSetpoint(uint8_t nodeId, float temperature, uint8_t setpointType = 1);
    
    /**
     * @brief Set thermostat mode
     * @param nodeId Node ID
     * @param mode Mode string (Off, Heat, Cool, Auto, etc.)
     * @return true if command sent
     */
    bool SetThermostatMode(uint8_t nodeId, const std::string& mode);
    
    /**
     * @brief Set thermostat fan mode
     * @param nodeId Node ID
     * @param mode "auto", "low", "medium", "high", "circulation", the other
     *        names ZWaveCC::ThermostatFanModeName gives, "on" (low) or "off"
     * @return true if command sent
     */
    bool SetThermostatFanMode(uint8_t nodeId, const std::string& mode);
    
    /**
     * @brief Lock door lock
     * @param nodeId Node ID
     * @return true if command sent
     */
    bool LockDoor(uint8_t nodeId);
    
    /**
     * @brief Unlock door lock
     * @param nodeId Node ID
     * @return true if command sent
     */
    bool UnlockDoor(uint8_t nodeId);
    
    /**
     * @brief Set color (RGBW)
     * @param nodeId Node ID
     * @param red Red component (0-255)
     * @param green Green component (0-255)
     * @param blue Blue component (0-255)
     * @param white White component (0-255, optional)
     * @return true if command sent
     */
    bool SetColor(uint8_t nodeId, uint8_t red, uint8_t green, 
                 uint8_t blue, uint8_t white = 0);
    
    // ===== Z-Wave Specific: Association Groups =====
    
    /**
     * @brief Get association groups for a node
     * @param nodeId Node ID
     * @return List of association groups
     */
    std::vector<ZWaveAssociationGroup> GetAssociationGroups(uint8_t nodeId) const;
    
    /**
     * @brief Add node to association group
     * @param nodeId Source node ID
     * @param groupIndex Group index
     * @param targetNodeId Target node ID
     * @return true if successful
     */
    bool AddAssociation(uint8_t nodeId, uint8_t groupIndex, uint8_t targetNodeId);
    
    /**
     * @brief Remove node from association group
     * @param nodeId Source node ID
     * @param groupIndex Group index
     * @param targetNodeId Target node ID
     * @return true if successful
     */
    bool RemoveAssociation(uint8_t nodeId, uint8_t groupIndex, uint8_t targetNodeId);
    
    // ===== Z-Wave Specific: Configuration =====
    
    /**
     * @brief Set configuration parameter
     * @param nodeId Node ID
     * @param paramId Parameter ID
     * @param value Value to set
     * @param size Value size in bytes (1, 2, or 4)
     * @return true if command sent
     */
    bool SetConfigParam(uint8_t nodeId, uint8_t paramId, int32_t value, uint8_t size = 4);
    
    /**
     * @brief Request configuration parameter value
     * @param nodeId Node ID
     * @param paramId Parameter ID
     * @return true if request sent
     */
    bool RequestConfigParam(uint8_t nodeId, uint8_t paramId);
    
    // ===== Z-Wave Specific: Network Operations =====
    
    /**
     * @brief Heal the network
     * @param doReturnRoutes Update return routes
     * @return true if healing started
     */
    bool HealNetwork(bool doReturnRoutes = true);
    
    /**
     * @brief Heal a specific node
     * @param nodeId Node ID
     * @param doReturnRoutes Update return routes
     * @return true if healing started
     */
    bool HealNode(uint8_t nodeId, bool doReturnRoutes = true);
    
    /**
     * @brief Get network statistics
     * @return Network stats
     */
    ZWaveNetworkStats GetNetworkStats() const;
    
    /**
     * @brief Test network connectivity
     * @param nodeId Node ID (0 for all nodes)
     * @param count Number of test frames
     * @return true if test started
     */
    bool TestNetwork(uint8_t nodeId, uint8_t count = 3);
    
    // ===== Z-Wave Specific: Scenes =====
    
    /**
     * @brief Create a new scene
     * @param label Scene label
     * @return Scene ID (0 on failure)
     */
    uint8_t CreateScene(const std::string& label);
    
    /**
     * @brief Delete a scene
     * @param sceneId Scene ID
     * @return true if successful
     */
    bool DeleteScene(uint8_t sceneId);
    
    /**
     * @brief Activate a scene
     * @param sceneId Scene ID
     * @return true if successful
     */
    bool ActivateScene(uint8_t sceneId);
    
    /**
     * @brief Get all scenes
     * @return List of scenes
     */
    std::vector<ZWaveScene> GetScenes() const;
    
    /**
     * @brief Add value to scene
     * @param sceneId Scene ID
     * @param value Value to add
     * @return true if successful
     */
    bool AddValueToScene(uint8_t sceneId, const ZWaveValue& value);
    
    /**
     * @brief Remove value from scene
     * @param sceneId Scene ID
     * @param valueId Value ID
     * @return true if successful
     */
    bool RemoveValueFromScene(uint8_t sceneId, uint64_t valueId);
    
    // ===== Z-Wave Specific: Polling =====
    
    /**
     * @brief Enable polling for a value
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance
     * @param index Index
     * @param intensity Poll intensity (1=least frequent)
     * @return true if successful
     */
    bool EnablePoll(uint8_t nodeId, ZWaveCommandClass commandClass,
                   uint8_t instance, uint16_t index, uint8_t intensity = 1);
    
    /**
     * @brief Disable polling for a value
     * @param nodeId Node ID
     * @param commandClass Command class
     * @param instance Instance
     * @param index Index
     * @return true if successful
     */
    bool DisablePoll(uint8_t nodeId, ZWaveCommandClass commandClass,
                    uint8_t instance, uint16_t index);
    
    /**
     * @brief Set poll interval
     * @param milliseconds Poll interval in ms
     */
    void SetPollInterval(int milliseconds);
    
    /**
     * @brief Get poll interval
     * @return Poll interval in ms
     */
    int GetPollInterval() const;
    
    // ===== Z-Wave Specific: Wake-Up =====
    
    /**
     * @brief Set wake-up interval for sleeping device
     * @param nodeId Node ID
     * @param seconds Interval in seconds
     * @return true if command queued
     */
    bool SetWakeUpInterval(uint8_t nodeId, uint32_t seconds);
    
    /**
     * @brief Get wake-up interval
     * @param nodeId Node ID
     * @return Interval in seconds (0 if not available)
     */
    uint32_t GetWakeUpInterval(uint8_t nodeId) const;
    
    // ===== Callbacks =====
    
    void SetOnNodeAdded(ZWaveNodeCallback callback) { onNodeAdded = callback; }
    void SetOnNodeRemoved(ZWaveNodeCallback callback) { onNodeRemoved = callback; }
    void SetOnNodeReady(ZWaveNodeCallback callback) { onNodeReady = callback; }
    void SetOnValueChanged(ZWaveValueCallback callback) { onValueChanged = callback; }
    void SetOnNotification(ZWaveNotificationCallback callback) { onNotification = callback; }
    void SetOnControllerState(ZWaveControllerCallback callback) { onControllerState = callback; }
    void SetOnInclusionResult(ZWaveInclusionCallback callback) { onInclusionResult = callback; }

    // ===== For the device objects (ZWaveDevices.cpp) =====

    /// A copy of a node, taken under the lock; false when there is no such node.
    bool CopyNode(uint8_t nodeId, ZWaveNode& out) const;
    /// What the home shows for a node.
    SmartHomeDeviceInfo GetNodeDeviceInfo(uint8_t nodeId) const;
    /// The serial port the controller answered on, empty before Initialize().
    std::string GetOpenPort() const;

private:
    // ===== The Serial API conversation =====

    void OnControllerFrame(const ZWaveSerial::Frame& frame);   // receive thread
    void OnPortLost(const std::string& reason);                // receive thread
    void HandleApplicationCommand(const std::vector<uint8_t>& payload);
    void HandleApplicationUpdate(const std::vector<uint8_t>& payload);
    void HandleAddNode(const std::vector<uint8_t>& payload);
    void HandleRemoveNode(const std::vector<uint8_t>& payload);
    void HandleReplaceFailedNode(const std::vector<uint8_t>& payload);
    // The controller gave a failed node's id to a new device: forget what the
    // old one was and include the new one as if it had just joined.
    void FinishReplacement(uint8_t nodeId);
    // Configuration Properties Get from the first parameter to the last;
    // blocks the worker while the node answers.
    void WalkConfigParams(uint8_t nodeId);
    // Applies one report to the node's values (nodesMutex held); true when
    // anything the home shows changed.
    bool ApplyReport(ZWaveNode& node, uint8_t commandClass, uint8_t endpoint, const ZWaveCC::Report& report);
    void ApplyNodeInformation(ZWaveNode& node, uint8_t basic, uint8_t generic, uint8_t specific,
                              const uint8_t* classes, size_t count);

    bool OpenController();
    void ReadProtocolInfo(ZWaveNode& node);
    void InterviewNode(uint8_t nodeId, bool configure);
    void ReadValues(uint8_t nodeId);
    void NodeWokeUp(uint8_t nodeId);
    // SEND_DATA and the transmit report; endpoint > 1 wraps the command in
    // Multi Channel. Sleeping nodes get it queued for their next wake-up.
    bool SendToNode(uint8_t nodeId, const std::vector<uint8_t>& command, uint8_t endpoint = 0);
    bool Deliver(uint8_t nodeId, const std::vector<uint8_t>& command);
    bool IsAsleep(uint8_t nodeId) const;
    bool SetValueOnNode(uint8_t nodeId, ZWaveCommandClass commandClass, uint8_t instance, uint16_t index,
                        double number, const std::string& text);
    void ConfirmLater(uint8_t nodeId, std::vector<uint8_t> get, int delayMs);

    // ===== Work off the receive thread =====

    void Post(std::function<void()> task, int delayMs = 0);
    void WorkerLoop();
    void Tick();   // once a second on the worker: deadlines, polling, reconnecting

    // ===== Helper Methods =====

    SmartHomeDeviceInfo ConvertToDeviceInfo(const ZWaveNode& node) const;
    SmartHomeDeviceCategory DetermineCategory(const ZWaveNode& node) const;
    std::string MakeDeviceId(uint8_t nodeId) const;
    uint8_t ParseNodeId(const std::string& deviceId) const;
    void EnsureDeviceObject(const ZWaveNode& node);

    void NotifyNodeAdded(const ZWaveNode& node);
    void NotifyNodeRemoved(const ZWaveNode& node);
    void NotifyValueChanged(const ZWaveValue& value);
    void NotifyUpdate(uint8_t nodeId);

    // ===== State =====

    std::atomic<bool> initialized{false};
    std::atomic<bool> discovering{false};
    std::atomic<bool> networkReady{false};

    std::string controllerPath;
    bool controllerPathChosen = false;   // SetControllerPath/SelectAdapter: ask only that port
    std::string configPath;
    std::string userPath;

    std::unique_ptr<ZWaveSerial::Controller> controller;
    ZWaveSerial::ControllerInfo controllerInfo;
    std::atomic<bool> portLost{false};
    std::chrono::steady_clock::time_point lastReconnect;

    std::atomic<uint32_t> homeId{0};
    std::atomic<uint8_t> controllerNodeId{0};

    mutable std::mutex nodesMutex;
    std::map<uint8_t, ZWaveNode> nodes;
    std::condition_variable nodeInfoArrived;
    std::map<uint8_t, bool> nodeInfoAnswer;          // REQUEST_NODE_INFO: answered (true) or failed
    std::vector<ZWaveValue> touchedValues;            // ApplyReport's changes, for onValueChanged
    std::map<uint8_t, std::vector<std::vector<uint8_t>>> wakeUpQueue;   // commands for sleeping nodes
    std::map<uint8_t, int> missedReplies;
    std::map<std::pair<uint8_t, uint8_t>, uint8_t> configSizes;   // (node, parameter) -> bytes
    // What a node said of a parameter (Configuration version 3 and later).
    struct ConfigParam {
        bool Described = false;          // a Properties Report came
        uint8_t Size = 0;                // 0: the node has no such parameter
        uint8_t Format = 0;              // 0 signed, 1 unsigned, 2 list, 3 bit field
        int64_t Min = 0, Max = 0, Default = 0;
        bool ReadOnly = false, Advanced = false;
        uint16_t Next = 0;
        std::string Name, Info;          // as far as their reports have come
        bool NameDone = false, InfoDone = false;
        bool ValueRead = false;          // its Configuration Report came
    };
    std::map<std::pair<uint8_t, uint16_t>, ConfigParam> configParams;   // (node, parameter)
    std::condition_variable configEvent;
    std::set<uint8_t> configWalkOnWake;   // asked while asleep
    std::set<uint8_t> configWalking;      // a walk asked for or under way
    std::atomic<uint8_t> replacingNode{0};   // REPLACE_FAILED_NODE under way for this node
    std::map<uint8_t, std::map<uint8_t, ZWaveAssociationGroup>> associations;
    std::set<uint64_t> polledValues;
    int pollIntervalMs = 60000;
    std::chrono::steady_clock::time_point lastPoll;

    mutable std::mutex devicesMutex;
    std::map<uint8_t, std::shared_ptr<ISmartHomeDevice>> deviceObjects;

    mutable std::mutex discoveredMutex;
    std::vector<SmartHomeDeviceInfo> discoveredDevices;

    // Inclusion and exclusion run until stopped, or until their deadline.
    std::atomic<bool> including{false};
    std::atomic<bool> excluding{false};
    std::chrono::steady_clock::time_point pairingDeadline;
    std::atomic<uint8_t> pairingNode{0};   // the node being included or excluded (receive thread)
    void FinishInclusion(uint8_t nodeId, bool includedHere = false);
    void CompleteInclusion(uint8_t nodeId);
    void ForgetNode(uint8_t nodeId);

    // ===== Security (ZWaveProtocolSecurity.cpp) =====

    using SecClass = ZWaveSecurity::SecurityClass;
    // The command, as the node must get it: encrypted when it holds keys and
    // the command class is one of its secure ones.
    bool Transmit(uint8_t nodeId, const std::vector<uint8_t>& command);
    bool SendS0(uint8_t nodeId, const std::vector<uint8_t>& command, const std::vector<uint8_t>* key = nullptr);
    bool SendS2(uint8_t nodeId, const std::vector<uint8_t>& command, SecClass securityClass);
    bool RequestS0Nonce(uint8_t nodeId, std::vector<uint8_t>& nonce);
    bool RequestS2Nonce(uint8_t nodeId);
    SecClass SendClassFor(uint8_t nodeId, const std::vector<uint8_t>& command) const;
    // Receive thread: a 0x98 / 0x9F frame from a node.
    void HandleSecurityFrame(uint8_t nodeId, const std::vector<uint8_t>& command);
    // Receive thread: a command from a node, decrypted or plain.
    void HandleNodeCommand(uint8_t nodeId, const std::vector<uint8_t>& command, SecClass receivedWith);
    void ToSecurityInbox(uint8_t nodeId, const std::vector<uint8_t>& command, SecClass receivedWith);
    // Nonce replies, on a thread of their own: they cannot wait behind the
    // worker, which may itself be waiting for that node.
    void Respond(std::function<void()> task);
    void ResponderLoop();
    // The bootstrap: keys for a node that just joined, then its secure classes.
    void RunSecureBootstrap(uint8_t nodeId);
    bool BootstrapS2(uint8_t nodeId, uint8_t& granted, std::string& error);
    bool BootstrapS0(uint8_t nodeId, std::string& error);
    void QuerySecureClasses(uint8_t nodeId);
    // The next security message from the node that `match` accepts, within
    // `ms`; false on time-out or shutdown.
    bool WaitSecurityMessage(uint8_t nodeId, const std::function<bool(const std::vector<uint8_t>&, SecClass)>& match,
                             int ms, std::vector<uint8_t>& command, SecClass* receivedWith = nullptr,
                             const std::function<bool()>& giveUp = nullptr);
    std::string AskForPin(uint8_t nodeId, const std::string& dskRest, int seconds);
    void LoadSecurityState();
    void SaveSecurityState();
    void ApplySecurityState();   // the loaded node entries onto `nodes`

    // Controller state
    std::atomic<ZWaveControllerState> controllerState{ZWaveControllerState::Normal};

    // Security. Lock order: nodesMutex before securityMutex, never the
    // other way round; secureSendMutex is taken before either.
    std::unique_ptr<ZWaveSecurity::SecurityManager> security;
    std::string securityDirectory;
    uint32_t securityHome = 0;                           // the network whose keys are loaded
    struct StoredSecurity {
        uint8_t Granted = 0;
        std::vector<uint8_t> Secure;
        std::string Dsk;
        int Sequence = -1;   // the S2 sequence number last sent to it, -1 when none was saved
    };
    std::map<uint8_t, StoredSecurity> storedSecurity;   // from the file, under securityMutex
    std::mutex secureSendMutex;                          // one encrypted exchange at a time
    mutable std::mutex securityMutex;
    std::condition_variable securityEvent;
    std::map<uint8_t, std::vector<uint8_t>> s0PeerNonces;
    std::set<uint8_t> s0NonceWaiting;
    std::set<uint8_t> s2NonceArrived;
    std::set<uint8_t> s2NonceWaiting;
    struct InboxEntry { uint8_t Node; std::vector<uint8_t> Command; SecClass ReceivedWith; };
    std::deque<InboxEntry> securityInbox;
    struct LastSecure { std::vector<uint8_t> Command; SecClass Class; std::chrono::steady_clock::time_point When; bool Retried; };
    std::map<uint8_t, LastSecure> lastSecureSend;
    uint8_t bootstrapNode = 0;                           // under securityMutex
    std::vector<SecClass> bootstrapClasses;              // keys the bootstrapping node may use
    int bootstrapDecryptFailures = 0;
    bool pinWaiting = false;
    bool pinAnswered = false;
    std::string pinValue;
    std::string presetPin;                               // PairDevice's "pin", for the next S2 inclusion
    OnProtocolPairingInput onPairingInput;
    std::thread responder;
    std::mutex responderMutex;
    std::deque<std::function<void()>> responderWork;
    std::condition_variable responderReady;
    std::thread bootstrapThread;
    std::atomic<bool> bootstrapping{false};

    // Callbacks
    ZWaveNodeCallback onNodeAdded;
    ZWaveNodeCallback onNodeRemoved;
    ZWaveNodeCallback onNodeReady;
    ZWaveValueCallback onValueChanged;
    ZWaveNotificationCallback onNotification;
    ZWaveControllerCallback onControllerState;
    ZWaveInclusionCallback onInclusionResult;

    // The worker: tasks in due order, run one at a time.
    struct Task {
        std::chrono::steady_clock::time_point due;
        std::function<void()> run;
    };
    std::mutex workMutex;
    std::condition_variable workReady;
    std::deque<Task> work;
    std::thread worker;
    std::atomic<bool> stopWorker{false};
};

// ============================================================================
// FACTORY FUNCTION
// ============================================================================

/**
 * @brief Create Z-Wave protocol instance
 * @return Protocol instance
 */
std::shared_ptr<ISmartHomeProtocol> CreateZWaveProtocol();

} // namespace SmartHome
} // namespace UltraCanvas
