// ZigbeeProtocol.cpp
// Zigbee Protocol Implementation
// Version: 1.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
//
// 1.1.0: attribute values are kept (OnAttributeReport, read answers, IAS
// zone notifications); commands take the vocabulary the other backends take
// (setLight, setColorTemp, setTargetTemp, setMode, setFanMode, identify) and
// parse their numbers without throwing; a blind's position is percent open,
// as everywhere else, where ZCL counts lift percent closed; colour hue is
// sent on ZCL's 0-254 scale; writes and reporting carry the attribute's data
// type; interviews and answers to devices run on a worker thread joined at
// Shutdown rather than on detached threads. The state half is in
// ZigbeeProtocolState.cpp.

#include "ZigbeeProtocol.h"
#include "ZigbeeInstallCode.h"
#include "UltraCanvasTextUtils.h"   // TryParseFloat - dot-decimal, non-throwing
#include <charconv>
#include <cmath>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <random>
#include <cstring>
#include <queue>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <atomic>
#include <optional>
#include "../../../UltraCanvas/include/UltraCanvasPathUtf8.h"

// Conditional Zigbee stack includes
#ifdef ULTRACANVAS_WITH_EZSP
// The ASH framing and EZSP frame layers are implemented in this repository
// rather than taken from a vendor library: what was here before was
// #include "ezsp/ezsp.h" and "ezsp/ash-host.h", Silicon Labs' own host headers,
// against functions that were all "return false; // Not implemented". Those
// includes named a library this project does not ship and never called it.
#include "ezsp/AshTransport.h"
#include "ezsp/EzspFrame.h"
#endif

#ifdef ULTRACANVAS_WITH_ZSTACK
// Texas Instruments Z-Stack
#include "znp/znp.h"
#endif

namespace UltraCanvas {
namespace SmartHome {

// ===== ZCL FRAME TYPES =====
namespace ZCL {
    // Frame control field
    constexpr uint8_t FrameTypeGlobal = 0x00;
    constexpr uint8_t FrameTypeClusterSpecific = 0x01;
    constexpr uint8_t DirectionClientToServer = 0x00;
    constexpr uint8_t DirectionServerToClient = 0x08;
    constexpr uint8_t DisableDefaultResponse = 0x10;
    
    // Global commands
    constexpr uint8_t CmdReadAttributes = 0x00;
    constexpr uint8_t CmdReadAttributesResponse = 0x01;
    constexpr uint8_t CmdWriteAttributes = 0x02;
    constexpr uint8_t CmdWriteAttributesResponse = 0x04;
    constexpr uint8_t CmdConfigureReporting = 0x06;
    constexpr uint8_t CmdConfigureReportingResponse = 0x07;
    constexpr uint8_t CmdReadReportingConfiguration = 0x08;
    constexpr uint8_t CmdReportAttributes = 0x0A;
    constexpr uint8_t CmdDefaultResponse = 0x0B;
    constexpr uint8_t CmdDiscoverAttributes = 0x0C;
    constexpr uint8_t CmdDiscoverAttributesResponse = 0x0D;
    
    // On/Off cluster commands
    constexpr uint8_t OnOffCmdOff = 0x00;
    constexpr uint8_t OnOffCmdOn = 0x01;
    constexpr uint8_t OnOffCmdToggle = 0x02;
    constexpr uint8_t OnOffCmdOffWithEffect = 0x40;
    constexpr uint8_t OnOffCmdOnWithRecallGlobalScene = 0x41;
    constexpr uint8_t OnOffCmdOnWithTimedOff = 0x42;
    
    // Level control cluster commands
    constexpr uint8_t LevelCmdMoveToLevel = 0x00;
    constexpr uint8_t LevelCmdMove = 0x01;
    constexpr uint8_t LevelCmdStep = 0x02;
    constexpr uint8_t LevelCmdStop = 0x03;
    constexpr uint8_t LevelCmdMoveToLevelWithOnOff = 0x04;
    
    // Color control cluster commands
    constexpr uint8_t ColorCmdMoveToHue = 0x00;
    constexpr uint8_t ColorCmdMoveHue = 0x01;
    constexpr uint8_t ColorCmdStepHue = 0x02;
    constexpr uint8_t ColorCmdMoveToSaturation = 0x03;
    constexpr uint8_t ColorCmdMoveToHueAndSaturation = 0x06;
    constexpr uint8_t ColorCmdMoveToColor = 0x07;
    constexpr uint8_t ColorCmdMoveToColorTemperature = 0x0A;
    constexpr uint8_t ColorCmdEnhancedMoveToHue = 0x40;
    constexpr uint8_t ColorCmdEnhancedMoveToHueAndSaturation = 0x43;
    constexpr uint8_t ColorCmdColorLoopSet = 0x44;
    
    // Groups cluster commands
    constexpr uint8_t GroupsCmdAddGroup = 0x00;
    constexpr uint8_t GroupsCmdViewGroup = 0x01;
    constexpr uint8_t GroupsCmdGetGroupMembership = 0x02;
    constexpr uint8_t GroupsCmdRemoveGroup = 0x03;
    constexpr uint8_t GroupsCmdRemoveAllGroups = 0x04;
    constexpr uint8_t GroupsCmdAddGroupIfIdentifying = 0x05;
    
    // Scenes cluster commands
    constexpr uint8_t ScenesCmdAddScene = 0x00;
    constexpr uint8_t ScenesCmdViewScene = 0x01;
    constexpr uint8_t ScenesCmdRemoveScene = 0x02;
    constexpr uint8_t ScenesCmdRemoveAllScenes = 0x03;
    constexpr uint8_t ScenesCmdStoreScene = 0x04;
    constexpr uint8_t ScenesCmdRecallScene = 0x05;
    constexpr uint8_t ScenesCmdGetSceneMembership = 0x06;
    
    // Door lock cluster commands
    constexpr uint8_t DoorLockCmdLock = 0x00;
    constexpr uint8_t DoorLockCmdUnlock = 0x01;
    constexpr uint8_t DoorLockCmdToggle = 0x02;
    
    // Window covering cluster commands
    constexpr uint8_t WindowCmdUpOpen = 0x00;
    constexpr uint8_t WindowCmdDownClose = 0x01;
    constexpr uint8_t WindowCmdStop = 0x02;
    constexpr uint8_t WindowCmdGoToLiftPercentage = 0x05;
    constexpr uint8_t WindowCmdGoToTiltPercentage = 0x08;
    
    // Data types
    constexpr uint8_t TypeNoData = 0x00;
    constexpr uint8_t TypeData8 = 0x08;
    constexpr uint8_t TypeData16 = 0x09;
    constexpr uint8_t TypeData24 = 0x0A;
    constexpr uint8_t TypeData32 = 0x0B;
    constexpr uint8_t TypeBoolean = 0x10;
    constexpr uint8_t TypeBitmap8 = 0x18;
    constexpr uint8_t TypeBitmap16 = 0x19;
    constexpr uint8_t TypeUint8 = 0x20;
    constexpr uint8_t TypeUint16 = 0x21;
    constexpr uint8_t TypeUint24 = 0x22;
    constexpr uint8_t TypeUint32 = 0x23;
    constexpr uint8_t TypeUint48 = 0x25;
    constexpr uint8_t TypeInt8 = 0x28;
    constexpr uint8_t TypeInt16 = 0x29;
    constexpr uint8_t TypeEnum8 = 0x30;
    constexpr uint8_t TypeEnum16 = 0x31;
    constexpr uint8_t TypeSingle = 0x39;
    constexpr uint8_t TypeOctetString = 0x41;
    constexpr uint8_t TypeCharString = 0x42;
    constexpr uint8_t TypeLongOctetString = 0x43;
    constexpr uint8_t TypeLongCharString = 0x44;
    constexpr uint8_t TypeArray = 0x48;
    constexpr uint8_t TypeStruct = 0x4C;
    constexpr uint8_t TypeIeeeAddress = 0xF0;
    constexpr uint8_t TypeSecurityKey = 0xF1;
}

// ===== BASIC CLUSTER ATTRIBUTES =====
namespace BasicAttributes {
    constexpr uint16_t ZCLVersion = 0x0000;
    constexpr uint16_t ApplicationVersion = 0x0001;
    constexpr uint16_t StackVersion = 0x0002;
    constexpr uint16_t HWVersion = 0x0003;
    constexpr uint16_t ManufacturerName = 0x0004;
    constexpr uint16_t ModelIdentifier = 0x0005;
    constexpr uint16_t DateCode = 0x0006;
    constexpr uint16_t PowerSource = 0x0007;
    constexpr uint16_t SWBuildId = 0x4000;
}

// ===== ZIGBEE STACK WRAPPER =====

class ZigbeeProtocol::ZigbeeStack {
public:
    ZigbeeProtocol* protocol = nullptr;
    
    // Serial port for USB dongle communication
    std::string serialPort;
    int serialFd = -1;
    int baudRate = 115200;
    
    // Sequence numbers. Requests go out from the worker, the interview and
    // the callers' own threads at once, so these are atomic.
    std::atomic<uint8_t> apsSequence{0};
    std::atomic<uint8_t> zclSequence{0};
    
    // Pending requests
    struct PendingRequest {
        uint8_t Sequence;
        uint16_t ClusterId;
        std::function<void(bool success, const std::vector<uint8_t>& data)> Callback;
        uint64_t Timestamp;
    };
    std::map<uint8_t, PendingRequest> pendingRequests;
    std::mutex requestMutex;

    // ZDO transactions in flight, keyed by their transaction sequence number.
    // Kept apart from the ZCL map above: both sequence spaces are eight bits
    // wide and run independently, so one map would let a ZCL read and a ZDO
    // query with the same number claim each other's answer.
    struct PendingZdo {
        uint16_t ResponseCluster;
        std::function<void(bool success, const std::vector<uint8_t>& zdoFrame)> Callback;
        uint64_t Timestamp;
    };
    std::map<uint8_t, PendingZdo> pendingZdo;
    std::atomic<uint8_t> zdoSequence{0};
    
    // Receive buffer
    std::vector<uint8_t> receiveBuffer;
    std::mutex bufferMutex;
    
    // Coordinator info
    uint64_t coordinatorIeee = 0;
    uint16_t coordinatorNwk = 0x0000;
    
    bool Initialize(const std::string& port) {
        serialPort = port;
        
#ifdef ULTRACANVAS_WITH_EZSP
        // Initialize EZSP over ASH
        if (!InitializeEZSP()) {
            return false;
        }
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        // Initialize Z-Stack ZNP
        if (!InitializeZStack()) {
            return false;
        }
#else
        // Stub mode
        Log(2, "Zigbee stack initialized in stub mode");
#endif
        
        return true;
    }
    
    void Shutdown() {
#ifdef ULTRACANVAS_WITH_EZSP
        ShutdownEZSP();
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        ShutdownZStack();
#endif
        
        if (serialFd >= 0) {
            close(serialFd);
            serialFd = -1;
        }
    }
    
    bool IsInitialized() const {
        return serialFd >= 0 || true;  // True in stub mode
    }
    
    void Process() {
        // Process incoming data from serial port
#if defined(ULTRACANVAS_WITH_EZSP) || defined(ULTRACANVAS_WITH_ZSTACK)
        ProcessSerial();
#endif
        
        // Check for timed out requests
        CheckTimeouts();
    }
    
    // ===== NETWORK OPERATIONS =====
    
    bool FormNetwork(uint16_t panId, uint8_t channel, uint64_t extendedPanId,
                     const std::array<uint8_t, 16>& networkKey) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_FormNetwork(panId, channel, extendedPanId, networkKey);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_FormNetwork(panId, channel, extendedPanId, networkKey);
#else
        // Stub mode - simulate network formation
        (void)extendedPanId;
        (void)networkKey;
        coordinatorNwk = 0x0000;
        coordinatorIeee = 0x00124B0001234567ULL;  // Simulated IEEE
        return true;
#endif
    }
    
    bool PermitJoining(uint8_t duration) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_PermitJoining(duration);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_PermitJoining(duration);
#else
        return true;
#endif
    }

    // A link key one device joins with (an install code's), until it joins
    // or the stick's transient-key timeout passes.
    bool AddTransientKey(uint64_t ieee, const std::array<uint8_t, 16>& key) {
#ifdef ULTRACANVAS_WITH_EZSP
        return SendEzspExpectingStatus("addTransientLinkKey", Ezsp::kAddTransientLinkKey,
                                       Ezsp::EncodeAddTransientLinkKeyParams(ieee, key));
#else
        (void)ieee;
        (void)key;
        return false;
#endif
    }

    // The coordinator's own tables, from the stick. False when it would not say.
    bool ReadCoordinatorTables(std::vector<ZigbeeNeighbor>& neighbors, std::vector<ZigbeeRoute>& routes) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_ReadNcpTables(neighbors, routes);
#else
        (void)neighbors;
        (void)routes;
        return false;
#endif
    }

    // A router's tables, over ZDO; nullopt when it does not answer.
    std::optional<std::vector<ZigbeeNeighbor>> ReadNeighborTable(uint16_t nwk) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_MgmtLqi(nwk);
#else
        (void)nwk;
        return std::nullopt;
#endif
    }
    std::optional<std::vector<ZigbeeRoute>> ReadRouteTable(uint16_t nwk) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_MgmtRtg(nwk);
#else
        (void)nwk;
        return std::nullopt;
#endif
    }
    
    bool LeaveNetwork() {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_LeaveNetwork();
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_LeaveNetwork();
#else
        return true;
#endif
    }
    
    // Moves the whole network to `channel`, as network manager. Blocks
    // until the coordinator's own radio has moved (or the attempt is known
    // to have failed).
    bool ChangeChannel(uint8_t channel, uint8_t nwkUpdateId) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_ChangeChannel(channel, nwkUpdateId);
#else
        (void)channel; (void)nwkUpdateId;
        return true;
#endif
    }
    
    // Network key rotation is two steps with a pause between them: the new
    // key goes out encrypted with the old one, and once every device has had
    // a chance to hear it (sleepy ones included) the switch is broadcast.
    bool BroadcastNextNetworkKey(const std::array<uint8_t, 16>& key) {
#ifdef ULTRACANVAS_WITH_EZSP
        return SendEzspExpectingStatus("broadcastNextNetworkKey", Ezsp::kBroadcastNextNetworkKey,
                                       std::vector<uint8_t>(key.begin(), key.end()));
#else
        (void)key;
        return true;
#endif
    }
    
    bool BroadcastNetworkKeySwitch() {
#ifdef ULTRACANVAS_WITH_EZSP
        return SendEzspExpectingStatus("broadcastNetworkKeySwitch",
                                       Ezsp::kBroadcastNetworkKeySwitch, {});
#else
        return true;
#endif
    }
    
    // ===== ZCL OPERATIONS =====
    
    bool SendZCLFrame(uint16_t nwkAddress, uint8_t endpoint, uint16_t clusterId,
                      uint8_t frameControl, uint8_t commandId,
                      const std::vector<uint8_t>& payload,
                      std::function<void(bool, const std::vector<uint8_t>&)> callback = nullptr) {
        
        // Build ZCL frame
        std::vector<uint8_t> zclFrame;
        zclFrame.push_back(frameControl);
        zclFrame.push_back(zclSequence++);
        zclFrame.push_back(commandId);
        zclFrame.insert(zclFrame.end(), payload.begin(), payload.end());
        
        // Track pending request
        if (callback) {
            std::lock_guard<std::mutex> lock(requestMutex);
            PendingRequest req;
            req.Sequence = zclFrame[1];
            req.ClusterId = clusterId;
            req.Callback = callback;
            req.Timestamp = GetTimestamp();
            pendingRequests[req.Sequence] = req;
        }
        
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_SendUnicast(nwkAddress, endpoint, clusterId, zclFrame);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_SendAF(nwkAddress, endpoint, clusterId, zclFrame);
#else
        // Stub mode - simulate response
        if (callback) {
            std::thread([callback]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                callback(true, {});
            }).detach();
        }
        return true;
#endif
    }
    
    bool SendZCLGroupFrame(uint16_t groupId, uint8_t endpoint, uint16_t clusterId,
                           uint8_t frameControl, uint8_t commandId,
                           const std::vector<uint8_t>& payload) {
        
        std::vector<uint8_t> zclFrame;
        zclFrame.push_back(frameControl);
        zclFrame.push_back(zclSequence++);
        zclFrame.push_back(commandId);
        zclFrame.insert(zclFrame.end(), payload.begin(), payload.end());
        
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_SendMulticast(groupId, endpoint, clusterId, zclFrame);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_SendAFGroup(groupId, endpoint, clusterId, zclFrame);
#else
        return true;
#endif
    }
    
    // ===== ZDO OPERATIONS =====
    
    bool RequestActiveEndpoints(uint16_t nwkAddress,
                                std::function<void(bool, const std::vector<uint8_t>&)> callback) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_ActiveEndpoints(nwkAddress, callback);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_ActiveEndpoints(nwkAddress, callback);
#else
        // Stub - return endpoint 1
        if (callback) {
            std::thread([callback]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                callback(true, {1});  // Endpoint 1
            }).detach();
        }
        return true;
#endif
    }
    
    bool RequestSimpleDescriptor(uint16_t nwkAddress, uint8_t endpoint,
                                 std::function<void(bool, const ZigbeeEndpoint&)> callback) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_SimpleDescriptor(nwkAddress, endpoint, callback);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_SimpleDescriptor(nwkAddress, endpoint, callback);
#else
        // Stub - return basic endpoint
        if (callback) {
            std::thread([callback, endpoint]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                ZigbeeEndpoint ep;
                ep.EndpointId = endpoint;
                ep.ProfileId = ZigbeeProfiles::HomeAutomation;
                ep.DeviceId = ZigbeeDeviceIds::OnOffLight;
                
                ZigbeeCluster onOff;
                onOff.ClusterId = ZigbeeClusters::OnOff;
                onOff.IsServer = true;
                ep.InputClusters.push_back(onOff);
                
                ZigbeeCluster basic;
                basic.ClusterId = ZigbeeClusters::Basic;
                basic.IsServer = true;
                ep.InputClusters.push_back(basic);
                
                callback(true, ep);
            }).detach();
        }
        return true;
#endif
    }
    
    bool RequestNodeDescriptor(uint16_t nwkAddress,
                               std::function<void(bool, ZigbeeDeviceType)> callback) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_NodeDescriptor(nwkAddress, callback);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_NodeDescriptor(nwkAddress, callback);
#else
        if (callback) {
            std::thread([callback]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                callback(true, ZigbeeDeviceType::EndDevice);
            }).detach();
        }
        return true;
#endif
    }
    
    bool RequestIeeeAddress(uint16_t nwkAddress,
                            std::function<void(bool, uint64_t)> callback) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_IeeeAddress(nwkAddress, callback);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_IeeeAddress(nwkAddress, callback);
#else
        if (callback) {
            std::thread([callback, nwkAddress]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                // Generate fake IEEE from nwk address
                callback(true, 0x00124B0000000000ULL | nwkAddress);
            }).detach();
        }
        return true;
#endif
    }
    
    bool BindRequest(uint64_t srcIeee, uint8_t srcEndpoint, uint16_t clusterId,
                     uint64_t dstIeee, uint8_t dstEndpoint) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_Bind(srcIeee, srcEndpoint, clusterId, dstIeee, dstEndpoint);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_Bind(srcIeee, srcEndpoint, clusterId, dstIeee, dstEndpoint);
#else
        return true;
#endif
    }
    
    bool UnbindRequest(uint64_t srcIeee, uint8_t srcEndpoint, uint16_t clusterId,
                       uint64_t dstIeee, uint8_t dstEndpoint) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_Unbind(srcIeee, srcEndpoint, clusterId, dstIeee, dstEndpoint);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_Unbind(srcIeee, srcEndpoint, clusterId, dstIeee, dstEndpoint);
#else
        return true;
#endif
    }
    
    bool RemoveNode(uint64_t ieeeAddress) {
#ifdef ULTRACANVAS_WITH_EZSP
        return EZSP_RemoveDevice(ieeeAddress);
#elif defined(ULTRACANVAS_WITH_ZSTACK)
        return ZStack_RemoveDevice(ieeeAddress);
#else
        return true;
#endif
    }

    // Everyone still waiting on a device hears "no answer" now, rather than
    // at their timeout: the protocol is shutting down and nothing will
    // check the timeouts any more.
    void FailAllPending() {
        std::vector<std::function<void()>> failed;
        {
            std::lock_guard<std::mutex> lock(requestMutex);
            for (auto& [tsn, request] : pendingRequests) {
                if (request.Callback) failed.push_back([cb = request.Callback]() { cb(false, {}); });
            }
            for (auto& [tsn, request] : pendingZdo) {
                if (request.Callback) failed.push_back([cb = request.Callback]() { cb(false, {}); });
            }
            pendingRequests.clear();
            pendingZdo.clear();
        }
        for (auto& fn : failed) fn();
    }

private:
    void ProcessSerial() {
        // Nothing to pump: the ASH transport reads the port on a thread of
        // its own and delivers frames to OnEzspFrameReceived as they arrive.
    }
    
    void CheckTimeouts() {
        uint64_t now = GetTimestamp();

        // Collect the expired callbacks under the lock and run them outside
        // it: a callback may well send another request, which takes the lock.
        std::vector<std::function<void()>> expired;
        {
            std::lock_guard<std::mutex> lock(requestMutex);
            for (auto it = pendingRequests.begin(); it != pendingRequests.end();) {
                if (now - it->second.Timestamp > kRequestTimeoutMs) {
                    if (it->second.Callback) {
                        expired.push_back([cb = it->second.Callback]() { cb(false, {}); });
                    }
                    it = pendingRequests.erase(it);
                } else {
                    ++it;
                }
            }
            for (auto it = pendingZdo.begin(); it != pendingZdo.end();) {
                if (now - it->second.Timestamp > kRequestTimeoutMs) {
                    if (it->second.Callback) {
                        expired.push_back([cb = it->second.Callback]() { cb(false, {}); });
                    }
                    it = pendingZdo.erase(it);
                } else {
                    ++it;
                }
            }
        }
        for (auto& fn : expired) fn();
    }

    static constexpr uint64_t kRequestTimeoutMs = 10000;
    
    uint64_t GetTimestamp() const {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    }
    
    void Log(int level, const std::string& message) {
        if (protocol) {
            protocol->Log(level, "[stack] " + message);
        }
    }

#ifdef ULTRACANVAS_WITH_EZSP
    // ===== EZSP over ASH =====
    //
    // The transport does the framing, sequence numbers and retries; what is
    // left here is the EZSP conversation on top of it.

    Ash::Transport ashTransport;
    std::atomic<uint8_t> ezspVersion{0};    // negotiated with the NCP at start-up
    std::atomic<uint8_t> ezspSequence{0};

    uint8_t NextSequence() { return ezspSequence++; }

    // ----- command responses -----
    //
    // Every EZSP command is answered by a frame with the same sequence number
    // and frame id, and the host may not send the next command before that
    // answer: the NCP takes one at a time. So every command waits for its
    // answer, one sender at a time (ezspCommandMutex), from whatever thread -
    // never the receive thread, which brings the answer. For the data path
    // (sendUnicast and friends) the answer only says the NCP took the frame;
    // whether the device did is judged by what it says back.

    struct PendingCommand {
        uint16_t FrameId = 0;
        std::vector<uint8_t> Response;
        bool Done = false;
    };
    std::map<uint8_t, PendingCommand> pendingCommands;
    std::mutex commandMutex;
    std::condition_variable commandCv;
    std::mutex ezspCommandMutex;   // one command in flight

    static constexpr uint32_t kCommandTimeoutMs = 3000;
    static constexpr uint32_t kNetworkTimeoutMs = 15000;

    // Must not be called from the receive thread: the answer arrives there.
    std::optional<std::vector<uint8_t>> SendEzspAndWait(uint16_t frameId,
                                                        const std::vector<uint8_t>& params,
                                                        uint32_t timeoutMs = kCommandTimeoutMs) {
        if (ezspVersion == 0) return std::nullopt;
        std::lock_guard<std::mutex> oneAtATime(ezspCommandMutex);
        const uint8_t seq = NextSequence();
        {
            std::lock_guard<std::mutex> lock(commandMutex);
            PendingCommand pending;
            pending.FrameId = frameId;
            pendingCommands[seq] = pending;
        }
        if (!ashTransport.Send(Ezsp::EncodeCommand(ezspVersion, seq, frameId, params))) {
            std::lock_guard<std::mutex> lock(commandMutex);
            pendingCommands.erase(seq);
            return std::nullopt;
        }

        std::unique_lock<std::mutex> lock(commandMutex);
        commandCv.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] {
            auto it = pendingCommands.find(seq);
            return it == pendingCommands.end() || it->second.Done;
        });
        std::optional<std::vector<uint8_t>> result;
        auto it = pendingCommands.find(seq);
        if (it != pendingCommands.end()) {
            if (it->second.Done) result = std::move(it->second.Response);
            pendingCommands.erase(it);
        }
        return result;
    }

    // For the commands whose whole answer is a status byte. `success` is 0x00
    // for both EmberStatus and EzspStatus.
    bool SendEzspExpectingStatus(const char* what, uint16_t frameId,
                                 const std::vector<uint8_t>& params) {
        auto rsp = SendEzspAndWait(frameId, params);
        if (!rsp) {
            Log(0, std::string(what) + ": no response from the NCP");
            return false;
        }
        if (rsp->empty() || (*rsp)[0] != Ezsp::kEmberSuccess) {
            Log(0, std::string(what) + ": NCP returned status 0x" +
                   Hex8(rsp->empty() ? 0xFF : (*rsp)[0]));
            return false;
        }
        return true;
    }

    static std::string Hex8(uint8_t v) {
        char buf[4];
        std::snprintf(buf, sizeof buf, "%02X", v);
        return buf;
    }

    // ----- stack status -----
    //
    // The NCP reports the network coming up or going down through
    // stackStatusHandler, asynchronously. Callers that need to know wait on
    // the state rather than the event, so an answer that arrives before they
    // start waiting is not missed.

    std::mutex stackStatusMutex;
    std::condition_variable stackStatusCv;
    bool networkUp = false;
    int networkWaiters = 0;

    bool WaitForNetwork(bool up, uint32_t timeoutMs) {
        std::unique_lock<std::mutex> lock(stackStatusMutex);
        ++networkWaiters;
        const bool ok = stackStatusCv.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                                               [&] { return networkUp == up; });
        --networkWaiters;
        return ok;
    }

    void HandleStackStatus(const std::vector<uint8_t>& params) {
        if (params.empty()) return;
        const uint8_t status = params[0];
        Log(2, "stack status 0x" + Hex8(status));

        bool unattendedUp = false;
        {
            std::lock_guard<std::mutex> lock(stackStatusMutex);
            if (status == Ezsp::kEmberNetworkUp) {
                networkUp = true;
                unattendedUp = networkWaiters == 0;
            } else if (status == Ezsp::kEmberNetworkDown) {
                networkUp = false;
            }
            stackStatusCv.notify_all();
        }

        if (status == Ezsp::kEmberNetworkDown) {
            if (protocol) protocol->OnNetworkDown();
        } else if (status == Ezsp::kEmberNetworkUp && unattendedUp) {
            // Nobody asked for this (an NCP rejoining on its own, say). The
            // parameters have to be fetched, and that cannot happen on this
            // thread because the answer would arrive on it: the protocol's
            // worker does it, and Shutdown waits for it.
            if (protocol) protocol->Post([this] { ReportNetworkUp(); });
        }
    }

    // Reads back what the NCP is running and tells the protocol. Called by
    // whoever waited for NETWORK_UP, never from the receive thread.
    bool ReportNetworkUp() {
        auto rsp = SendEzspAndWait(Ezsp::kGetNetworkParams, {});
        auto np = rsp ? Ezsp::DecodeNetworkParametersResponse(*rsp) : std::nullopt;
        if (!np || np->StatusCode != Ezsp::kEmberSuccess) {
            Log(1, "network is up but getNetworkParameters failed");
            return false;
        }
        if (auto eui = SendEzspAndWait(Ezsp::kGetEui64, {}); eui && eui->size() >= 8) {
            coordinatorIeee = Ezsp::ReadU64(*eui, 0);
        }
        if (auto nid = SendEzspAndWait(Ezsp::kGetNodeId, {}); nid && nid->size() >= 2) {
            coordinatorNwk = Ezsp::ReadU16(*nid, 0);
        }

        ZigbeeNetworkParams params;
        params.ExtendedPanId = np->Parameters.ExtendedPanId;
        params.PanId = np->Parameters.PanId;
        params.Channel = np->Parameters.RadioChannel;
        params.ChannelMask = np->Parameters.Channels;
        params.NetworkUpdateId = np->Parameters.NwkUpdateId;
        params.TrustCenterAddress = coordinatorNwk;
        params.SecurityLevel = 5;
        if (protocol) protocol->OnNetworkUp(params, coordinatorIeee);
        return true;
    }

    // ----- start-up -----

    bool InitializeEZSP() {
        Ash::TransportConfig config;
        config.SerialPort = serialPort.empty() ? std::string("/dev/ttyUSB0") : serialPort;

        ashTransport.SetOnEzspFrame([this](const std::vector<uint8_t>& raw) {
            OnEzspFrameReceived(raw);
        });
        ashTransport.SetOnLinkDown([this](const std::string& reason) {
            Log(0, "EZSP link down: " + reason);
        });

        if (!ashTransport.Open(config)) {
            Log(0, "ASH transport did not come up: " + ashTransport.LastError());
            return false;
        }

        // The version command is the one exchange whose encoding is fixed, and
        // it has to happen before anything else: its answer decides how every
        // later frame is framed.
        const std::vector<uint8_t> command =
            Ezsp::EncodeVersionCommand(NextSequence(), 8);
        if (!ashTransport.Send(command)) {
            Log(0, "the NCP did not answer the version command");
            ashTransport.Close();
            return false;
        }

        // OnEzspFrameReceived fills ezspVersion in when the answer arrives.
        for (int waited = 0; waited < 50 && ezspVersion == 0; ++waited) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        if (ezspVersion == 0) {
            Log(0, "no version response from the NCP");
            ashTransport.Close();
            return false;
        }
        Log(2, "EZSP v" + std::to_string(static_cast<int>(ezspVersion)) + " negotiated");

        if (!ConfigureNcp()) {
            ashTransport.Close();
            ezspVersion = 0;
            return false;
        }

        // networkInit brings up whatever network the NCP kept in its tokens
        // from last time. NOT_JOINED is the normal answer on a fresh dongle.
        auto rsp = SendEzspAndWait(Ezsp::kNetworkInit, Ezsp::EncodeNetworkInitParams(ezspVersion));
        if (!rsp || rsp->empty()) {
            Log(0, "networkInit: no response from the NCP");
            ashTransport.Close();
            ezspVersion = 0;
            return false;
        }
        const uint8_t status = (*rsp)[0];
        if (status == Ezsp::kEmberSuccess) {
            if (WaitForNetwork(true, kNetworkTimeoutMs)) {
                Log(2, "NCP resumed its saved network");
                ReportNetworkUp();
            } else {
                Log(1, "networkInit succeeded but the network never came up");
            }
        } else if (status == Ezsp::kEmberNotJoined) {
            Log(2, "NCP holds no network; FormNetwork() will create one");
        } else {
            Log(1, "networkInit returned status 0x" + Hex8(status));
        }
        return true;
    }

    // Everything that must be in place before networkInit: the stack
    // configuration, the host endpoint, and the trust-centre policies.
    bool ConfigureNcp() {
        struct { uint8_t id; uint16_t value; const char* name; } configs[] = {
            {Ezsp::kConfigStackProfile, 2, "stack profile"},
            {Ezsp::kConfigSecurityLevel, 5, "security level"},
            {Ezsp::kConfigApplicationZdoFlags,
             Ezsp::kZdoFlagsAppReceivesSupportedRequests | Ezsp::kZdoFlagsAppHandlesUnsupportedRequests,
             "application ZDO flags"},
            {Ezsp::kConfigTrustCenterAddressCacheSize, 2, "trust centre address cache size"},
        };
        for (const auto& c : configs) {
            auto rsp = SendEzspAndWait(Ezsp::kSetConfigValue,
                                       Ezsp::EncodeSetConfigValueParams(c.id, c.value));
            if (!rsp) {
                Log(0, std::string("setConfigurationValue(") + c.name + "): no response");
                return false;
            }
            if (rsp->empty() || (*rsp)[0] != 0x00) {
                // Some values cannot be changed on some firmware; that is a
                // warning, not a reason to give up on the NCP.
                Log(1, std::string("NCP refused ") + c.name + " (status 0x" +
                       Hex8(rsp->empty() ? 0xFF : (*rsp)[0]) + ")");
            }
        }

        // The host endpoint. Its clusters are what this coordinator speaks to
        // devices: it serves Basic and Identify, and is a client of the rest.
        const std::vector<uint16_t> inputClusters{0x0000, 0x0003};
        const std::vector<uint16_t> outputClusters{
            0x0000, 0x0003, 0x0004, 0x0005, 0x0006, 0x0008, 0x0300,
            0x0400, 0x0402, 0x0405, 0x0406, 0x0500, 0x0702};
        if (!SendEzspExpectingStatus("addEndpoint", Ezsp::kAddEndpoint,
                Ezsp::EncodeAddEndpointParams(kHostEndpoint, ZigbeeProfiles::HomeAutomation,
                                              0x0005 /* configuration tool */, 0,
                                              inputClusters, outputClusters))) {
            return false;
        }

        // Trust-centre policies: joins allowed, devices may ask for the
        // current link key, application keys are not handed out.
        const uint8_t joinDecision = ezspVersion >= 8
            ? static_cast<uint8_t>(Ezsp::kDecisionAllowJoins | Ezsp::kDecisionAllowUnsecuredRejoins)
            : Ezsp::kDecisionAllowJoinsLegacy;
        struct { uint8_t policy; uint8_t decision; const char* name; } policies[] = {
            {Ezsp::kPolicyTrustCenter, joinDecision, "trust centre policy"},
            {Ezsp::kPolicyTcKeyRequest, Ezsp::kDecisionAllowTcKeyRequestsSendCurrent, "TC key request policy"},
            {Ezsp::kPolicyAppKeyRequest, Ezsp::kDecisionDenyAppKeyRequests, "app key request policy"},
            // Delivery reports carry the message, so a failed unicast can be
            // matched back to the request that is waiting on its answer.
            {Ezsp::kPolicyMessageContentsInCallback, Ezsp::kDecisionMessageTagAndContentsInCallback,
             "message contents in callback policy"},
        };
        for (const auto& p : policies) {
            if (!SendEzspExpectingStatus(p.name, Ezsp::kSetPolicy,
                                         Ezsp::EncodeSetPolicyParams(p.policy, p.decision))) {
                return false;
            }
        }
        return true;
    }

    void OnEzspFrameReceived(const std::vector<uint8_t>& raw) {
        // Before the version is known, the only frame that can arrive is the
        // version response, and it is in the legacy format.
        if (ezspVersion == 0) {
            if (auto version = Ezsp::DecodeVersionResponse(raw)) {
                ezspVersion = version->ProtocolVersion;
            }
            return;
        }
        auto frame = Ezsp::DecodeFrame(ezspVersion, raw);
        if (!frame) return;

        if (frame->Overflow) {
            // The NCP ran out of buffers and dropped callbacks. Devices may have
            // reported things nobody will ever hear about, so say so rather than
            // letting the node table quietly drift out of date.
            Log(1, "NCP callback overflow — some device reports were lost");
        }

        // A command someone is waiting on? Callbacks carry their own frame
        // ids, so they cannot be mistaken for one even if the sequence
        // numbers happen to line up.
        if (frame->IsResponse) {
            std::lock_guard<std::mutex> lock(commandMutex);
            auto it = pendingCommands.find(frame->Sequence);
            if (it != pendingCommands.end() && it->second.FrameId == frame->Id &&
                !it->second.Done) {
                it->second.Response = frame->Parameters;
                it->second.Done = true;
                commandCv.notify_all();
                return;
            }
        }

        switch (frame->Id) {
            case Ezsp::kIncomingMessage:
                HandleIncomingMessage(frame->Parameters);
                break;
            case Ezsp::kStackStatus:
                HandleStackStatus(frame->Parameters);
                break;
            case Ezsp::kTrustCenterJoin:
                HandleTrustCenterJoin(frame->Parameters);
                break;
            case Ezsp::kMessageSent:
                HandleMessageSent(frame->Parameters);
                break;
            default:
                break;   // an unsolicited response nobody waits for any more
        }
    }

    // A delivery report. Success needs no action: the device's answer is
    // what the request waits on. Failure means that answer will never come,
    // so the request waiting on it is failed now instead of at its timeout.
    void HandleMessageSent(const std::vector<uint8_t>& params) {
        auto sent = Ezsp::DecodeMessageSent(params);
        if (!sent || sent->StatusCode == Ezsp::kEmberSuccess) return;
        if (sent->Type == Ezsp::kOutgoingBroadcast || sent->Type == Ezsp::kOutgoingMulticast) {
            return;   // nothing waits on those
        }
        Log(1, "delivery to 0x" + Hex16(sent->IndexOrDestination) + " failed, status 0x" +
               Hex8(sent->StatusCode));
        if (sent->Contents.empty()) return;   // tag-only policy: nothing to match on

        std::function<void(bool, const std::vector<uint8_t>&)> callback;
        {
            std::lock_guard<std::mutex> lock(requestMutex);
            if (sent->Aps.ProfileId == Ezsp::Zdo::kProfile) {
                auto it = pendingZdo.find(sent->Contents[0]);
                if (it != pendingZdo.end() &&
                    it->second.ResponseCluster == (sent->Aps.ClusterId | 0x8000)) {
                    callback = std::move(it->second.Callback);
                    pendingZdo.erase(it);
                }
            } else if (auto header = Ezsp::Zcl::DecodeHeader(sent->Contents)) {
                auto it = pendingRequests.find(header->Tsn);
                if (it != pendingRequests.end() && it->second.ClusterId == sent->Aps.ClusterId) {
                    callback = std::move(it->second.Callback);
                    pendingRequests.erase(it);
                }
            }
        }
        if (callback) callback(false, {});
    }

    void HandleTrustCenterJoin(const std::vector<uint8_t>& params) {
        auto join = Ezsp::DecodeTrustCenterJoin(params);
        if (!join || !protocol) return;
        if (join->StatusCode == Ezsp::kDeviceUpdateLeft) {
            // The device is gone; forget it. No leave request goes back out
            // — this runs on the receive thread and could not wait for the
            // answer anyway.
            protocol->OnDeviceLeft(join->Eui64);
        }
        // Joins are learnt from the device's own Device_annce, which carries
        // the same addresses and arrives on every join and rejoin.
    }

    // ----- incoming messages -----
    //
    // Everything a device says arrives through incomingMessageHandler: ZDO
    // responses and announcements on profile 0x0000, ZCL on everything else.
    // The APS frame decides which, and then the first bytes of the payload
    // say which conversation it belongs to.

    void HandleIncomingMessage(const std::vector<uint8_t>& params) {
        auto msg = Ezsp::DecodeIncomingMessage(params);
        if (!msg) {
            Log(1, "incomingMessageHandler too short to unpack; dropped");
            return;
        }
        if (msg->Aps.ProfileId == Ezsp::Zdo::kProfile) {
            HandleZdoMessage(*msg);
        } else {
            HandleZclMessage(*msg);
        }
    }

    void HandleZdoMessage(const Ezsp::IncomingMessage& msg) {
        const uint16_t cluster = msg.Aps.ClusterId;

        if (cluster == Ezsp::Zdo::kDeviceAnnce) {
            // Broadcast by every device when it joins or rejoins. It is the
            // one ZDO frame nobody asked for, and the way the coordinator
            // learns a network address.
            if (auto annce = Ezsp::Zdo::DecodeDeviceAnnce(msg.Contents)) {
                if (protocol) protocol->OnDeviceAnnounce(annce->Ieee, annce->Nwk);
            }
            return;
        }

        // Every other ZDO frame of interest is a response, and the TSN in its
        // first byte names the request it answers.
        if (!(cluster & 0x8000) || msg.Contents.empty()) return;

        std::function<void(bool, const std::vector<uint8_t>&)> callback;
        {
            std::lock_guard<std::mutex> lock(requestMutex);
            auto it = pendingZdo.find(msg.Contents[0]);
            if (it == pendingZdo.end() || it->second.ResponseCluster != cluster) {
                return;   // late, duplicate, or somebody else's transaction
            }
            callback = std::move(it->second.Callback);
            pendingZdo.erase(it);
        }
        if (callback) callback(true, msg.Contents);
    }

    void HandleZclMessage(const Ezsp::IncomingMessage& msg) {
        auto header = Ezsp::Zcl::DecodeHeader(msg.Contents);
        if (!header) return;

        const uint16_t cluster = msg.Aps.ClusterId;
        const uint8_t endpoint = msg.Aps.SourceEndpoint;
        const std::vector<uint8_t> payload(msg.Contents.begin() + header->PayloadOffset,
                                           msg.Contents.end());

        // Whoever this is, they were just heard from.
        const uint64_t ieee = protocol
            ? protocol->NoteHeardFrom(msg.Sender, msg.LastHopLqi, msg.LastHopRssi)
            : 0;

        // A reply to one of our own ZCL requests comes back with our TSN.
        if (!header->ClusterSpecific) {
            std::function<void(bool, const std::vector<uint8_t>&)> callback;
            {
                std::lock_guard<std::mutex> lock(requestMutex);
                auto it = pendingRequests.find(header->Tsn);
                if (it != pendingRequests.end() && it->second.ClusterId == cluster) {
                    callback = std::move(it->second.Callback);
                    pendingRequests.erase(it);
                }
            }
            if (callback) {
                callback(true, payload);
                return;
            }
        }

        if (ieee == 0) {
            // A device this coordinator has never seen announce itself. Its
            // report cannot be filed anywhere yet.
            Log(3, "ZCL message from unknown node 0x" + Hex16(msg.Sender));
            return;
        }

        if (!header->ClusterSpecific &&
            (header->CommandId == Ezsp::Zcl::kReportAttributes ||
             header->CommandId == Ezsp::Zcl::kReadAttributesResponse)) {
            // Unsolicited reports, and read responses nobody is waiting for,
            // are both attribute values and go the same way.
            const bool withStatus = header->CommandId == Ezsp::Zcl::kReadAttributesResponse;
            for (const auto& attr : Ezsp::Zcl::DecodeAttributes(
                     msg.Contents, header->PayloadOffset, withStatus)) {
                if (withStatus && attr.StatusCode != 0) continue;
                ZigbeeAttributeValue value;
                value.ClusterId = cluster;
                value.AttributeId = attr.Id;
                value.DataType = attr.DataType;
                value.Value = attr.Value;
                value.StatusCode = attr.StatusCode;
                if (protocol) protocol->OnAttributeReport(ieee, endpoint, cluster, value);
            }
            return;
        }

        if (protocol) {
            protocol->OnZCLResponse(ieee, endpoint, cluster, header->CommandId, payload,
                                    header->ClusterSpecific);
        }
    }

    static std::string Hex16(uint16_t v) {
        char buf[8];
        std::snprintf(buf, sizeof buf, "%04X", v);
        return buf;
    }

    // ----- sending -----

    // A command whose answer starts with a status: sendUnicast,
    // sendMulticast and sendBroadcast. False when the NCP did not take it
    // (no route, no buffer) or did not answer.
    bool SendEzsp(uint16_t frameId, const std::vector<uint8_t>& params) {
        auto rsp = SendEzspAndWait(frameId, params);
        if (!rsp) return false;
        if (rsp->empty() || (*rsp)[0] != Ezsp::kEmberSuccess) {
            Log(2, "EZSP command 0x" + Hex16(frameId) + " refused: status 0x" +
                       Hex8(rsp->empty() ? 0xFF : (*rsp)[0]));
            return false;
        }
        return true;
    }

    void ShutdownEZSP() {
        ashTransport.Close();
        ezspVersion = 0;
        // Anyone waiting on an answer gets "none" now rather than at their
        // timeout.
        {
            std::lock_guard<std::mutex> lock(commandMutex);
            pendingCommands.clear();
            commandCv.notify_all();
        }
        {
            std::lock_guard<std::mutex> lock(stackStatusMutex);
            networkUp = false;
            stackStatusCv.notify_all();
        }
    }

    // ----- network formation -----
    //
    // Security first, then the network parameters, then wait for the stack
    // to say NETWORK_UP and read back what it is actually running.
    bool EZSP_FormNetwork(uint16_t panId, uint8_t channel, uint64_t extendedPanId,
                          const std::array<uint8_t, 16>& networkKey) {
        Ezsp::InitialSecurityState security;
        security.Bitmask = Ezsp::kSecurityHavePreconfiguredKey |
                           Ezsp::kSecurityHaveNetworkKey |
                           Ezsp::kSecurityTrustCenterGlobalLinkKey |
                           Ezsp::kSecurityRequireEncryptedKey;
        security.PreconfiguredKey = Ezsp::kZigbeeAllianceKey;
        security.NetworkKey = networkKey;
        security.NetworkKeySequenceNumber = 0;
        security.TrustCenterEui64 = 0;
        if (!SendEzspExpectingStatus("setInitialSecurityState", Ezsp::kSetInitialSecurityState,
                                     Ezsp::EncodeInitialSecurityStateParams(security))) {
            return false;
        }

        Ezsp::NetworkParameters params;
        params.ExtendedPanId = extendedPanId;
        params.PanId = panId;
        params.RadioTxPower = 8;
        params.RadioChannel = channel;
        params.JoinMethod = 0;               // MAC association
        params.NwkManagerId = 0;
        params.NwkUpdateId = 0;
        params.Channels = 1u << channel;
        std::vector<uint8_t> encoded;
        Ezsp::AppendNetworkParameters(encoded, params);
        if (!SendEzspExpectingStatus("formNetwork", Ezsp::kFormNetwork, encoded)) {
            return false;
        }

        if (!WaitForNetwork(true, kNetworkTimeoutMs)) {
            Log(0, "formNetwork was accepted but the stack never reported NETWORK_UP");
            return false;
        }
        return ReportNetworkUp();
    }

    bool EZSP_PermitJoining(uint8_t duration) {
        if (duration > 0) {
            // Zigbee 3.0 devices join using the well-known key as a transient
            // link key. Firmware old enough to lack the command still admits
            // Home Automation devices through the preconfigured key, so a
            // refusal here is worth a note, not a failure.
            if (!SendEzspExpectingStatus("addTransientLinkKey", Ezsp::kAddTransientLinkKey,
                    Ezsp::EncodeAddTransientLinkKeyParams(0xFFFFFFFFFFFFFFFFULL,
                                                          Ezsp::kZigbeeAllianceKey))) {
                Log(1, "transient link key not installed; Zigbee 3.0 devices may not join");
            }
        }
        if (!SendEzspExpectingStatus("permitJoining", Ezsp::kPermitJoining, {duration})) {
            return false;
        }

        // Tell the routers too, or only the coordinator's own radio range
        // would be open. Broadcast, so no answer is expected.
        if (!SendZdoBroadcast(Ezsp::kBroadcastRouters, Ezsp::Zdo::kMgmtPermitJoiningReq,
                              Ezsp::Zdo::EncodeMgmtPermitJoiningReq(NextZdoSequence(), duration))) {
            Log(1, "Mgmt_Permit_Joining broadcast not sent; only direct joins are open");
        }
        return true;
    }

    // A ZDO request to everyone at once. Broadcasts are not answered and
    // nothing is registered for them.
    bool SendZdoBroadcast(uint16_t destination, uint16_t cluster,
                          const std::vector<uint8_t>& zdoFrame) {
        Ezsp::ApsFrame aps;
        aps.ProfileId = Ezsp::Zdo::kProfile;
        aps.ClusterId = cluster;
        aps.SourceEndpoint = Ezsp::Zdo::kEndpoint;
        aps.DestinationEndpoint = Ezsp::Zdo::kEndpoint;
        aps.Sequence = apsSequence++;
        return SendEzsp(Ezsp::kSendBroadcast,
                        Ezsp::EncodeSendBroadcastParams(destination, aps, /*radius*/ 0,
                                                        aps.Sequence, zdoFrame));
    }

    // Channel change, the network-manager way: Mgmt_NWK_Update_req to every
    // awake device names the new channel and a new update id. The NCP is a
    // member of the network too and moves itself on hearing the broadcast;
    // if it has not done so after a grace period, setRadioChannel moves it
    // by hand — the devices have been told, so the network follows.
    bool EZSP_ChangeChannel(uint8_t channel, uint8_t nwkUpdateId) {
        if (!SendZdoBroadcast(Ezsp::kBroadcastRxOnWhenIdle, Ezsp::Zdo::kMgmtNwkUpdateReq,
                              Ezsp::Zdo::EncodeMgmtNwkUpdateChannelChange(
                                  NextZdoSequence(), 1u << channel, nwkUpdateId))) {
            Log(0, "Mgmt_NWK_Update_req broadcast not sent; channel unchanged");
            return false;
        }

        // The spec gives devices about a beacon-order's worth of time to
        // switch; a few seconds covers it and the broadcast's own propagation.
        for (int waited = 0; waited < 10; ++waited) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            auto rsp = SendEzspAndWait(Ezsp::kGetNetworkParams, {});
            auto np = rsp ? Ezsp::DecodeNetworkParametersResponse(*rsp) : std::nullopt;
            if (np && np->StatusCode == Ezsp::kEmberSuccess &&
                np->Parameters.RadioChannel == channel) {
                return true;
            }
        }

        Log(1, "NCP did not move on the broadcast; setting its radio channel directly");
        return SendEzspExpectingStatus("setRadioChannel", Ezsp::kSetRadioChannel, {channel});
    }

    bool EZSP_LeaveNetwork() {
        if (!SendEzspExpectingStatus("leaveNetwork", Ezsp::kLeaveNetwork, {})) {
            return false;
        }
        if (!WaitForNetwork(false, kNetworkTimeoutMs)) {
            Log(1, "leaveNetwork was accepted but the stack never reported NETWORK_DOWN");
        }
        return true;
    }

    // The endpoint this host speaks from. Endpoint 1, Home Automation profile,
    // is what every Zigbee coordinator exposes.
    static constexpr uint8_t kHostEndpoint = 1;

    // Unicast APS options: ask for an APS acknowledgement and let the stack
    // find a route if it has none.
    static constexpr uint16_t kUnicastOptions =
        Ezsp::kApsRetry | Ezsp::kApsEnableRouteDiscovery;

    // A ZCL frame to one device. The message tag is the APS sequence, which
    // is enough to tell messageSentHandler callbacks apart if they are ever
    // listened to.
    bool EZSP_SendUnicast(uint16_t nwk, uint8_t ep, uint16_t cluster,
                          const std::vector<uint8_t>& data) {
        Ezsp::ApsFrame aps;
        aps.ProfileId = ZigbeeProfiles::HomeAutomation;
        aps.ClusterId = cluster;
        aps.SourceEndpoint = kHostEndpoint;
        aps.DestinationEndpoint = ep;
        aps.Options = kUnicastOptions;
        aps.Sequence = apsSequence++;
        return SendEzsp(Ezsp::kSendUnicast,
                        Ezsp::EncodeSendUnicastParams(nwk, aps, aps.Sequence, data));
    }

    // A ZCL frame to a group. Groupcasts are not acknowledged; the radius
    // is the default non-member radius from the Zigbee spec.
    bool EZSP_SendMulticast(uint16_t group, uint8_t ep, uint16_t cluster,
                            const std::vector<uint8_t>& data) {
        Ezsp::ApsFrame aps;
        aps.ProfileId = ZigbeeProfiles::HomeAutomation;
        aps.ClusterId = cluster;
        aps.SourceEndpoint = kHostEndpoint;
        aps.DestinationEndpoint = ep;
        aps.GroupId = group;
        aps.Sequence = apsSequence++;
        return SendEzsp(Ezsp::kSendMulticast,
                        Ezsp::EncodeSendMulticastParams(aps, /*hops*/ 0,
                                                        /*nonMemberRadius*/ 7,
                                                        aps.Sequence, data));
    }

    // ----- ZDO -----
    //
    // ZDO requests are ordinary unicasts on profile 0, endpoint 0. The frame's
    // first byte is the transaction sequence number and the answer echoes it,
    // so a request registers itself under that number and the incoming-message
    // path looks it up. The callback always fires: with the response frame on
    // success, or with `false` from CheckTimeouts.

    uint8_t NextZdoSequence() { return zdoSequence++; }

    bool SendZdo(uint16_t nwk, uint16_t requestCluster, uint16_t responseCluster,
                 const std::vector<uint8_t>& zdoFrame,
                 std::function<void(bool, const std::vector<uint8_t>&)> callback) {
        if (zdoFrame.empty()) return false;
        const uint8_t tsn = zdoFrame[0];

        {
            std::lock_guard<std::mutex> lock(requestMutex);
            PendingZdo pending;
            pending.ResponseCluster = responseCluster;
            pending.Callback = std::move(callback);
            pending.Timestamp = GetTimestamp();
            pendingZdo[tsn] = std::move(pending);
        }

        Ezsp::ApsFrame aps;
        aps.ProfileId = Ezsp::Zdo::kProfile;
        aps.ClusterId = requestCluster;
        aps.SourceEndpoint = Ezsp::Zdo::kEndpoint;
        aps.DestinationEndpoint = Ezsp::Zdo::kEndpoint;
        aps.Options = kUnicastOptions;
        aps.Sequence = apsSequence++;

        if (!SendEzsp(Ezsp::kSendUnicast,
                      Ezsp::EncodeSendUnicastParams(nwk, aps, aps.Sequence, zdoFrame))) {
            std::lock_guard<std::mutex> lock(requestMutex);
            pendingZdo.erase(tsn);
            return false;
        }
        return true;
    }

    bool EZSP_ActiveEndpoints(uint16_t nwk,
                              std::function<void(bool, const std::vector<uint8_t>&)> cb) {
        const uint8_t tsn = NextZdoSequence();
        return SendZdo(nwk, Ezsp::Zdo::kActiveEpReq, Ezsp::Zdo::kActiveEpRsp,
                       Ezsp::Zdo::EncodeActiveEpReq(tsn, nwk),
                       [cb](bool ok, const std::vector<uint8_t>& frame) {
                           if (!cb) return;
                           auto rsp = ok ? Ezsp::Zdo::DecodeActiveEpRsp(frame) : std::nullopt;
                           if (!rsp || rsp->StatusCode != Ezsp::Zdo::kStatusSuccess) {
                               cb(false, {});
                               return;
                           }
                           cb(true, rsp->Endpoints);
                       });
    }

    bool EZSP_SimpleDescriptor(uint16_t nwk, uint8_t endpoint,
                               std::function<void(bool, const ZigbeeEndpoint&)> cb) {
        const uint8_t tsn = NextZdoSequence();
        return SendZdo(nwk, Ezsp::Zdo::kSimpleDescReq, Ezsp::Zdo::kSimpleDescRsp,
                       Ezsp::Zdo::EncodeSimpleDescReq(tsn, nwk, endpoint),
                       [cb](bool ok, const std::vector<uint8_t>& frame) {
                           if (!cb) return;
                           auto rsp = ok ? Ezsp::Zdo::DecodeSimpleDescRsp(frame) : std::nullopt;
                           if (!rsp || rsp->StatusCode != Ezsp::Zdo::kStatusSuccess) {
                               cb(false, ZigbeeEndpoint{});
                               return;
                           }
                           ZigbeeEndpoint ep;
                           ep.EndpointId = rsp->Endpoint;
                           ep.ProfileId = rsp->ProfileId;
                           ep.DeviceId = rsp->DeviceId;
                           ep.DeviceVersion = rsp->DeviceVersion;
                           for (uint16_t id : rsp->InputClusters) {
                               ZigbeeCluster c;
                               c.ClusterId = id;
                               c.IsServer = true;
                               ep.InputClusters.push_back(c);
                           }
                           for (uint16_t id : rsp->OutputClusters) {
                               ZigbeeCluster c;
                               c.ClusterId = id;
                               c.IsServer = false;
                               ep.OutputClusters.push_back(c);
                           }
                           cb(true, ep);
                       });
    }

    bool EZSP_NodeDescriptor(uint16_t nwk,
                             std::function<void(bool, ZigbeeDeviceType)> cb) {
        const uint8_t tsn = NextZdoSequence();
        return SendZdo(nwk, Ezsp::Zdo::kNodeDescReq, Ezsp::Zdo::kNodeDescRsp,
                       Ezsp::Zdo::EncodeNodeDescReq(tsn, nwk),
                       [cb](bool ok, const std::vector<uint8_t>& frame) {
                           if (!cb) return;
                           auto rsp = ok ? Ezsp::Zdo::DecodeNodeDescRsp(frame) : std::nullopt;
                           if (!rsp || rsp->StatusCode != Ezsp::Zdo::kStatusSuccess) {
                               cb(false, ZigbeeDeviceType::Unknown);
                               return;
                           }
                           ZigbeeDeviceType type = ZigbeeDeviceType::Unknown;
                           switch (rsp->LogicalType) {
                               case 0: type = ZigbeeDeviceType::Coordinator; break;
                               case 1: type = ZigbeeDeviceType::Router; break;
                               case 2: type = ZigbeeDeviceType::EndDevice; break;
                               default: break;
                           }
                           cb(true, type);
                       });
    }

    bool EZSP_IeeeAddress(uint16_t nwk, std::function<void(bool, uint64_t)> cb) {
        const uint8_t tsn = NextZdoSequence();
        return SendZdo(nwk, Ezsp::Zdo::kIeeeAddrReq, Ezsp::Zdo::kIeeeAddrRsp,
                       Ezsp::Zdo::EncodeIeeeAddrReq(tsn, nwk),
                       [cb](bool ok, const std::vector<uint8_t>& frame) {
                           if (!cb) return;
                           auto rsp = ok ? Ezsp::Zdo::DecodeIeeeAddrRsp(frame) : std::nullopt;
                           if (!rsp || rsp->StatusCode != Ezsp::Zdo::kStatusSuccess) {
                               cb(false, 0);
                               return;
                           }
                           cb(true, rsp->Ieee);
                       });
    }

    // Bind, unbind and leave are answered by a bare status, and their callers
    // expect a yes or no. So these block until the device answers or the
    // request times out; `true` means the device said so, not that the bytes
    // left the serial port. Not to be called from the receive thread.
    bool SendZdoAndWaitForStatus(uint16_t nwk, uint16_t requestCluster,
                                 uint16_t responseCluster,
                                 const std::vector<uint8_t>& zdoFrame) {
        const auto frame = SendZdoAndWait(nwk, requestCluster, responseCluster, zdoFrame);
        const auto rsp = frame ? Ezsp::Zdo::DecodeStatusRsp(*frame) : std::nullopt;
        return rsp && rsp->StatusCode == Ezsp::Zdo::kStatusSuccess;
    }

    // The answer itself, for the requests whose answer is more than a status.
    std::optional<std::vector<uint8_t>> SendZdoAndWait(uint16_t nwk, uint16_t requestCluster,
                                                       uint16_t responseCluster,
                                                       const std::vector<uint8_t>& zdoFrame) {
        struct Wait {
            std::mutex m;
            std::condition_variable cv;
            bool done = false;
            bool ok = false;
            std::vector<uint8_t> frame;
        };
        auto wait = std::make_shared<Wait>();

        const bool sent = SendZdo(nwk, requestCluster, responseCluster, zdoFrame,
            [wait](bool ok, const std::vector<uint8_t>& frame) {
                std::lock_guard<std::mutex> lock(wait->m);
                wait->ok = ok;
                wait->frame = frame;
                wait->done = true;
                wait->cv.notify_all();
            });
        if (!sent) return std::nullopt;

        std::unique_lock<std::mutex> lock(wait->m);
        wait->cv.wait_for(lock, std::chrono::milliseconds(kRequestTimeoutMs + 500),
                          [&] { return wait->done; });
        if (!wait->done || !wait->ok) return std::nullopt;
        return wait->frame;
    }

    // Mgmt_Lqi_req, a page at a time until the router has listed them all.
    std::optional<std::vector<ZigbeeNeighbor>> EZSP_MgmtLqi(uint16_t nwk) {
        std::vector<ZigbeeNeighbor> all;
        uint8_t start = 0;
        for (int page = 0; page < 32; ++page) {
            const auto frame = SendZdoAndWait(nwk, Ezsp::Zdo::kMgmtLqiReq, Ezsp::Zdo::kMgmtLqiRsp,
                                              Ezsp::Zdo::EncodeMgmtLqiReq(NextZdoSequence(), start));
            const auto rsp = frame ? Ezsp::Zdo::DecodeMgmtLqiRsp(*frame) : std::nullopt;
            if (!rsp || rsp->StatusCode != Ezsp::Zdo::kStatusSuccess) {
                if (page == 0) return std::nullopt;
                break;   // what came so far stands
            }
            for (const auto& e : rsp->Entries) {
                ZigbeeNeighbor n;
                n.NwkAddress = e.Nwk;
                n.IeeeAddress = e.Ieee;
                n.Type = e.DeviceType == 0 ? ZigbeeDeviceType::Coordinator
                       : e.DeviceType == 1 ? ZigbeeDeviceType::Router
                       : e.DeviceType == 2 ? ZigbeeDeviceType::EndDevice
                                           : ZigbeeDeviceType::Unknown;
                n.Relationship = e.Relationship;
                n.Depth = e.Depth;
                n.Lqi = e.Lqi;
                all.push_back(n);
            }
            start = static_cast<uint8_t>(start + rsp->Entries.size());
            if (rsp->Entries.empty() || start >= rsp->Total) break;
        }
        return all;
    }

    std::optional<std::vector<ZigbeeRoute>> EZSP_MgmtRtg(uint16_t nwk) {
        std::vector<ZigbeeRoute> all;
        uint8_t start = 0;
        for (int page = 0; page < 32; ++page) {
            const auto frame = SendZdoAndWait(nwk, Ezsp::Zdo::kMgmtRtgReq, Ezsp::Zdo::kMgmtRtgRsp,
                                              Ezsp::Zdo::EncodeMgmtRtgReq(NextZdoSequence(), start));
            const auto rsp = frame ? Ezsp::Zdo::DecodeMgmtRtgRsp(*frame) : std::nullopt;
            if (!rsp || rsp->StatusCode != Ezsp::Zdo::kStatusSuccess) {
                if (page == 0) return std::nullopt;
                break;
            }
            for (const auto& e : rsp->Entries) {
                ZigbeeRoute r;
                r.DestinationNwk = e.Destination;
                r.NextHopNwk = e.NextHop;
                r.RouteStatus = e.RouteStatus;
                all.push_back(r);
            }
            start = static_cast<uint8_t>(start + rsp->Entries.size());
            if (rsp->Entries.empty() || start >= rsp->Total) break;
        }
        return all;
    }

    // The stick's neighbour table (routers it hears) and its route table,
    // whose unused slots it reports too.
    bool EZSP_ReadNcpTables(std::vector<ZigbeeNeighbor>& neighbors, std::vector<ZigbeeRoute>& routes) {
        const auto count = SendEzspAndWait(Ezsp::kNeighborCount, {});
        if (!count || count->empty()) return false;
        for (uint8_t i = 0; i < (*count)[0]; ++i) {
            const auto rsp = SendEzspAndWait(Ezsp::kGetNeighbor, {i});
            const auto entry = rsp ? Ezsp::DecodeGetNeighborResponse(*rsp) : std::nullopt;
            if (!entry) continue;
            ZigbeeNeighbor n;
            n.NwkAddress = entry->Nwk;
            n.IeeeAddress = entry->Ieee;
            n.Type = ZigbeeDeviceType::Router;   // the neighbour table holds routers only
            n.Relationship = 2;
            n.Depth = 0xFF;
            n.Lqi = entry->AverageLqi;
            neighbors.push_back(n);
        }
        for (int i = 0; i < 255; ++i) {
            const auto rsp = SendEzspAndWait(Ezsp::kGetRouteTableEntry, {static_cast<uint8_t>(i)});
            if (!rsp) break;
            const auto entry = Ezsp::DecodeGetRouteTableEntryResponse(*rsp);
            if (!entry) break;               // past the end of the table
            if (entry->RouteStatus == 3) continue;   // an unused slot
            ZigbeeRoute r;
            r.DestinationNwk = entry->Destination;
            r.NextHopNwk = entry->NextHop;
            r.RouteStatus = entry->RouteStatus == 0 ? 0 : 1;   // active, or still being discovered
            routes.push_back(r);
        }
        return true;
    }

    // A binding lives in the source device's table, so the request goes to
    // the source. The IEEE address has to be turned into a network address
    // first, which the protocol keeps.
    bool EZSP_Bind(uint64_t srcIeee, uint8_t srcEp, uint16_t cluster,
                   uint64_t dstIeee, uint8_t dstEp) {
        uint16_t nwk;
        if (!protocol || !protocol->NwkForIeee(srcIeee, nwk)) return false;
        const uint8_t tsn = NextZdoSequence();
        return SendZdoAndWaitForStatus(nwk, Ezsp::Zdo::kBindReq, Ezsp::Zdo::kBindRsp,
            Ezsp::Zdo::EncodeBindReq(tsn, srcIeee, srcEp, cluster, dstIeee, dstEp));
    }

    bool EZSP_Unbind(uint64_t srcIeee, uint8_t srcEp, uint16_t cluster,
                     uint64_t dstIeee, uint8_t dstEp) {
        uint16_t nwk;
        if (!protocol || !protocol->NwkForIeee(srcIeee, nwk)) return false;
        const uint8_t tsn = NextZdoSequence();
        return SendZdoAndWaitForStatus(nwk, Ezsp::Zdo::kUnbindReq, Ezsp::Zdo::kUnbindRsp,
            Ezsp::Zdo::EncodeUnbindReq(tsn, srcIeee, srcEp, cluster, dstIeee, dstEp));
    }

    // Mgmt_Leave to the device itself, no rejoin, children left alone.
    bool EZSP_RemoveDevice(uint64_t ieee) {
        uint16_t nwk;
        if (!protocol || !protocol->NwkForIeee(ieee, nwk)) return false;
        const uint8_t tsn = NextZdoSequence();
        return SendZdoAndWaitForStatus(nwk, Ezsp::Zdo::kMgmtLeaveReq, Ezsp::Zdo::kMgmtLeaveRsp,
            Ezsp::Zdo::EncodeMgmtLeaveReq(tsn, ieee, /*rejoin*/ false,
                                          /*removeChildren*/ false));
    }
#endif

#ifdef ULTRACANVAS_WITH_ZSTACK
    bool InitializeZStack() {
        // Initialize Z-Stack ZNP protocol
        return false;  // Not implemented
    }
    
    void ShutdownZStack() {}
    
    bool ZStack_FormNetwork(uint16_t panId, uint8_t channel, uint64_t extendedPanId,
                            const std::array<uint8_t, 16>& networkKey) { return false; }
    bool ZStack_PermitJoining(uint8_t duration) { return false; }
    bool ZStack_LeaveNetwork() { return false; }
    bool ZStack_SendAF(uint16_t nwk, uint8_t ep, uint16_t cluster,
                       const std::vector<uint8_t>& data) { return false; }
    bool ZStack_SendAFGroup(uint16_t group, uint8_t ep, uint16_t cluster,
                            const std::vector<uint8_t>& data) { return false; }
    bool ZStack_ActiveEndpoints(uint16_t nwk,
                                std::function<void(bool, const std::vector<uint8_t>&)> cb) { return false; }
    bool ZStack_SimpleDescriptor(uint16_t nwk, uint8_t ep,
                                 std::function<void(bool, const ZigbeeEndpoint&)> cb) { return false; }
    bool ZStack_NodeDescriptor(uint16_t nwk,
                               std::function<void(bool, ZigbeeDeviceType)> cb) { return false; }
    bool ZStack_IeeeAddress(uint16_t nwk,
                            std::function<void(bool, uint64_t)> cb) { return false; }
    bool ZStack_Bind(uint64_t src, uint8_t srcEp, uint16_t cluster,
                     uint64_t dst, uint8_t dstEp) { return false; }
    bool ZStack_Unbind(uint64_t src, uint8_t srcEp, uint16_t cluster,
                       uint64_t dst, uint8_t dstEp) { return false; }
    bool ZStack_RemoveDevice(uint64_t ieee) { return false; }
#endif
};

// ===== CONSTRUCTOR/DESTRUCTOR =====

ZigbeeProtocol::ZigbeeProtocol()
    : SmartHomeProtocolBase(SmartHomeProtocolType::Zigbee, "Zigbee")
    , stack(std::make_unique<ZigbeeStack>()) {
    
    protocolVersion = "3.0";  // Zigbee 3.0 specification
    
    // Set Zigbee capabilities
    SetCapability(ProtocolCapability::Discovery);
    SetCapability(ProtocolCapability::Pairing);
    SetCapability(ProtocolCapability::Mesh);
    SetCapability(ProtocolCapability::Binding);
    SetCapability(ProtocolCapability::Groups);
    SetCapability(ProtocolCapability::OTA);
    SetCapability(ProtocolCapability::Security);
    
    // Initialize network key
    networkParams.NetworkKey.fill(0);
}

ZigbeeProtocol::~ZigbeeProtocol() {
    if (IsInitialized()) {
        Shutdown();
    }
}

// ===== LIFECYCLE =====

bool ZigbeeProtocol::Initialize() {
    if (IsInitialized()) {
        return true;
    }
    
    SetState(ProtocolState::Initializing);
    Log(2, "Initializing Zigbee protocol...");

    // The worker and the notification thread first: a stick that resumes
    // its saved network reports it up during InitializeStack, and the saved
    // nodes are loaded and announced then.
    running = true;
    {
        std::lock_guard<std::mutex> lock(notifyMutex);
        notifyStop = false;
        notifyQueue.clear();
        pendingChanges.clear();
    }
    notifyThread = std::thread(&ZigbeeProtocol::NotifyLoop, this);
    {
        std::lock_guard<std::mutex> lock(workMutex);
        workerStop = false;
        workQueue.clear();
    }
    workerThread = std::thread(&ZigbeeProtocol::WorkerLoop, this);

    // Initialize Zigbee stack
    if (!InitializeStack()) {
        running = false;
        {
            std::lock_guard<std::mutex> lock(workMutex);
            workerStop = true;
        }
        workCv.notify_all();
        if (workerThread.joinable()) workerThread.join();
        {
            std::lock_guard<std::mutex> lock(notifyMutex);
            notifyStop = true;
        }
        notifyCv.notify_all();
        if (notifyThread.joinable()) notifyThread.join();
        ReportError(-100, "Failed to initialize Zigbee stack");
        SetState(ProtocolState::Error);
        return false;
    }
    
    // Start processing threads
    processThread = std::thread(&ZigbeeProtocol::ProcessZigbee, this);
    networkThread = std::thread(&ZigbeeProtocol::NetworkThread, this);
    
    SetState(ProtocolState::Ready);
    Log(2, "Zigbee protocol initialized successfully");
    
    return true;
}

void ZigbeeProtocol::Shutdown() {
    if (!IsInitialized()) {
        return;
    }
    
    Log(2, "Shutting down Zigbee protocol...");
    
    // Stop threads
    running = false;
    permitJoinActive = false;
    
    if (processThread.joinable()) {
        processThread.join();
    }
    if (networkThread.joinable()) {
        networkThread.join();
    }
    if (keySwitchThread.joinable()) {
        keySwitchThread.join();   // returns promptly: it watches `running`
    }

    // Whatever the worker waits on will not be answered now; it hears so at
    // once, then stops after the task in hand.
    stack->FailAllPending();
    {
        std::lock_guard<std::mutex> lock(workMutex);
        workerStop = true;
        workQueue.clear();
    }
    workCv.notify_all();
    if (workerThread.joinable()) workerThread.join();
    // Notices not yet sent are dropped: the devices are going away.
    {
        std::lock_guard<std::mutex> lock(notifyMutex);
        notifyStop = true;
        notifyQueue.clear();
        pendingChanges.clear();
    }
    notifyCv.notify_all();
    if (notifyThread.joinable()) notifyThread.join();

    SaveNodes();

    // Clear state
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        zigbeeNodes.clear();
        ieeeToDeviceId.clear();
        nwkToDeviceId.clear();
        attributeCache.clear();
        deviceObjects.clear();
        loadedNetwork = 0;
    }
    
    groups.clear();
    groupMembers.clear();
    scenes.clear();
    deviceBindings.clear();
    greenPowerDevices.clear();
    
    // Shutdown stack
    ShutdownStack();
    
    SetState(ProtocolState::Uninitialized);
    Log(2, "Zigbee protocol shutdown complete");
}

// ===== THE WORKER =====

void ZigbeeProtocol::Post(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(workMutex);
        if (workerStop) return;
        workQueue.push_back(std::move(task));
    }
    workCv.notify_all();
}

void ZigbeeProtocol::WorkerLoop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(workMutex);
            workCv.wait(lock, [this] { return workerStop || !workQueue.empty(); });
            if (workerStop) return;
            task = std::move(workQueue.front());
            workQueue.pop_front();
        }
        task();
    }
}

bool ZigbeeProtocol::Pause(int ms) {
    std::unique_lock<std::mutex> lock(workMutex);
    workCv.wait_for(lock, std::chrono::milliseconds(ms), [this] { return workerStop; });
    return !workerStop && running;
}

void ZigbeeProtocol::Notify(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(notifyMutex);
        if (notifyStop) return;
        notifyQueue.push_back(std::move(task));
    }
    notifyCv.notify_all();
}

void ZigbeeProtocol::NotifyLoop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(notifyMutex);
            notifyCv.wait(lock, [this] { return notifyStop || !notifyQueue.empty(); });
            if (notifyStop) return;
            task = std::move(notifyQueue.front());
            notifyQueue.pop_front();
        }
        task();
    }
}

bool ZigbeeProtocol::InitializeStack() {
    stack->protocol = this;
    
    std::string port = selectedAdapter.empty() ? "/dev/ttyUSB0" : selectedAdapter;
    
    if (!stack->Initialize(port)) {
        return false;
    }
    
    Log(3, "Zigbee stack initialized");
    return true;
}

void ZigbeeProtocol::ShutdownStack() {
    stack->Shutdown();
    Log(3, "Zigbee stack shutdown");
}

// ===== HARDWARE =====

bool ZigbeeProtocol::IsHardwareAvailable() const {
    auto adapters = GetAvailableAdapters();
    return !adapters.empty();
}

std::vector<std::string> ZigbeeProtocol::GetAvailableAdapters() const {
    std::vector<std::string> adapters;
    
#ifdef __linux__
    // Check for common Zigbee adapter paths
    const char* patterns[] = {
        "/dev/ttyUSB0", "/dev/ttyUSB1",
        "/dev/ttyACM0", "/dev/ttyACM1",
        "/dev/serial/by-id/*conbee*",
        "/dev/serial/by-id/*cc2531*",
        "/dev/serial/by-id/*cc2652*",
        "/dev/serial/by-id/*sonoff*"
    };
    
    for (const char* pattern : patterns) {
        if (strstr(pattern, "*") == nullptr) {
            FILE* f = UltraCanvas::OpenFileUtf8(pattern, "r");
            if (f) {
                fclose(f);
                adapters.push_back(pattern);
            }
        }
    }
#elif defined(__APPLE__)
    adapters.push_back("/dev/cu.usbserial-0001");
    adapters.push_back("/dev/cu.usbmodem0001");
#elif defined(_WIN32)
    // Check COM ports
    for (int i = 1; i <= 20; i++) {
        std::string port = "COM" + std::to_string(i);
        // Would check if port exists
    }
#endif
    
    // Simulation adapter for testing
    adapters.push_back("simulation://zigbee");
    
    return adapters;
}

bool ZigbeeProtocol::SelectAdapter(const std::string& adapterId) {
    if (IsInitialized()) {
        ReportError(-101, "Cannot change adapter while initialized");
        return false;
    }
    
    selectedAdapter = adapterId;
    Log(2, "Selected Zigbee adapter: " + adapterId);
    return true;
}

// ===== NETWORK =====

bool ZigbeeProtocol::FormNetwork(const std::string& networkName) {
    if (!IsInitialized()) {
        return false;
    }
    
    Log(2, "Forming Zigbee network...");
    
    // Generate network parameters if not set
    if (networkParams.PanId == 0) {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<uint16_t> dist16;
        std::uniform_int_distribution<uint8_t> dist8;
        
        // Random PAN ID (not 0xFFFF)
        do {
            networkParams.PanId = dist16(gen);
        } while (networkParams.PanId == 0xFFFF);
        
        // Random Extended PAN ID
        networkParams.ExtendedPanId = ((uint64_t)dist16(gen) << 48) |
                                       ((uint64_t)dist16(gen) << 32) |
                                       ((uint64_t)dist16(gen) << 16) |
                                       dist16(gen);
        
        // Channel - prefer 15, 20, 25 to avoid WiFi
        const uint8_t goodChannels[] = {15, 20, 25, 11, 16, 21, 26};
        networkParams.Channel = goodChannels[dist8(gen) % 7];
        
        // Random network key
        for (int i = 0; i < 16; i++) {
            networkParams.NetworkKey[i] = dist8(gen);
        }
    }
    
    if (!stack->FormNetwork(networkParams.PanId, networkParams.Channel,
                            networkParams.ExtendedPanId, networkParams.NetworkKey)) {
        ReportError(-200, "Failed to form network");
        return false;
    }
    
    // A real stack has already reported the network up (with the parameters
    // it is actually running) through OnNetworkUp; the stub has not.
    networkName_ = networkName;
    if (!hasNetwork) {
        hasNetwork = true;
        SetNetworkInfo(MakeNetworkInfo());
    }
    
    Log(2, "Zigbee network formed: PAN " + HexString(networkParams.PanId, 4) +
        ", Channel " + std::to_string(networkParams.Channel));
    
    return true;
}

SmartHomeNetworkInfo ZigbeeProtocol::MakeNetworkInfo() const {
    SmartHomeNetworkInfo info = GetNetworkInfo();
    info.Protocol = SmartHomeProtocolType::Zigbee;
    info.NetworkId = HexString(networkParams.ExtendedPanId, 16);
    if (!networkName_.empty()) info.NetworkName = networkName_;
    info.PanId = HexString(networkParams.PanId, 4);
    info.Channel = std::to_string(networkParams.Channel);
    info.ExtendedPanId = HexString(networkParams.ExtendedPanId, 16);
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        info.DeviceCount = static_cast<int>(zigbeeNodes.size());
    }
    return info;
}

std::string ZigbeeProtocol::HexString(uint64_t value, int digits) {
    std::ostringstream out;
    out << "0x" << std::hex << std::uppercase << std::setfill('0') << std::setw(digits) << value;
    return out.str();
}

void ZigbeeProtocol::OnNetworkUp(const ZigbeeNetworkParams& params, uint64_t coordinatorIeee) {
    // What the NCP is running wins over what was asked for; the network key
    // is the one thing it does not report, so that stays as set.
    networkParams.ExtendedPanId = params.ExtendedPanId;
    networkParams.PanId = params.PanId;
    networkParams.Channel = params.Channel;
    networkParams.ChannelMask = params.ChannelMask;
    networkParams.NetworkUpdateId = params.NetworkUpdateId;
    networkParams.TrustCenterAddress = params.TrustCenterAddress;
    networkParams.SecurityLevel = params.SecurityLevel;
    coordinatorIeee_ = coordinatorIeee;
    hasNetwork = true;
    // The devices this network had last time, before anyone is told it is
    // up: the home adopts them from GetPairedDevices.
    LoadNodes();
    SetNetworkInfo(MakeNetworkInfo());
    Log(2, "Zigbee network up: PAN " + HexString(params.PanId, 4) +
        ", channel " + std::to_string(params.Channel) +
        ", coordinator " + IeeeAddressToString(coordinatorIeee));
}

void ZigbeeProtocol::OnNetworkDown() {
    Log(2, "Zigbee network down");
    hasNetwork = false;
    permitJoinActive = false;
    pairing = false;
    ClearNetwork();
}

bool ZigbeeProtocol::JoinNetwork(const std::string& networkId) {
    // As coordinator, we form networks, not join them
    // This would be used for router/end device mode
    Log(2, "JoinNetwork not supported in coordinator mode");
    return false;
}

bool ZigbeeProtocol::LeaveNetwork() {
    if (!IsInitialized()) {
        return false;
    }
    
    Log(2, "Leaving Zigbee network");
    
    if (!stack->LeaveNetwork()) {
        return false;
    }
    
    hasNetwork = false;
    ClearNetwork();
    
    return true;
}

NetworkTopology ZigbeeProtocol::GetTopology() const {
    NetworkTopology topology;
    topology.NetworkId = GetNetworkInfo().NetworkId;

    // Every node, the coordinator first; depth -1 until something says.
    std::vector<std::string> order{"coordinator"};
    std::map<std::string, NetworkNode> nodes;
    std::set<std::string> endDevices;
    {
        NetworkNode& coordinator = nodes["coordinator"];
        coordinator.NodeId = coordinator.DeviceId = "coordinator";
        coordinator.IsCoordinator = coordinator.IsRouter = true;
        coordinator.Depth = 0;
        coordinator.LinkQuality = 255;
    }
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        for (const auto& [deviceId, node] : zigbeeNodes) {
            NetworkNode& n = nodes[deviceId];
            n.NodeId = n.DeviceId = deviceId;
            n.IsRouter = node.Type == ZigbeeDeviceType::Router;
            n.Depth = -1;
            n.LinkQuality = node.Lqi;
            if (node.Type == ZigbeeDeviceType::EndDevice) endDevices.insert(deviceId);
            order.push_back(deviceId);
        }
    }

    // What the tables say: who hears whom, who is whose child, how deep.
    std::map<std::string, int> bestLqi;
    {
        std::lock_guard<std::mutex> lock(topologyMutex);
        for (const auto& [owner, table] : neighborTables) {
            auto self = nodes.find(owner);
            if (self == nodes.end()) continue;
            for (const ZigbeeNeighbor& e : table) {
                auto other = nodes.find(e.DeviceId);
                if (other == nodes.end()) continue;
                auto link = [](NetworkNode& a, const std::string& b) {
                    if (std::find(a.Neighbors.begin(), a.Neighbors.end(), b) == a.Neighbors.end()) a.Neighbors.push_back(b);
                };
                link(self->second, e.DeviceId);
                link(other->second, owner);
                if (e.Relationship == 1 || e.Relationship == 4) other->second.ParentId = owner;
                if (e.Relationship == 0) self->second.ParentId = e.DeviceId;
                if (e.Depth != 0xFF && !other->second.IsCoordinator) other->second.Depth = e.Depth;
                bestLqi[e.DeviceId] = std::max(bestLqi[e.DeviceId], static_cast<int>(e.Lqi));
            }
        }
    }
    for (const auto& [deviceId, lqi] : bestLqi) {
        auto it = nodes.find(deviceId);
        if (it != nodes.end() && !it->second.IsCoordinator) it->second.LinkQuality = lqi;
    }

    // A node no table placed hangs off the coordinator; depth follows parents.
    for (auto& [deviceId, n] : nodes) {
        if (!n.IsCoordinator && n.ParentId.empty()) n.ParentId = "coordinator";
    }
    for (int pass = 0; pass < 16; ++pass) {
        bool settled = true;
        for (auto& [deviceId, n] : nodes) {
            if (n.Depth >= 0) continue;
            auto parent = nodes.find(n.ParentId);
            if (parent != nodes.end() && parent->second.Depth >= 0) n.Depth = parent->second.Depth + 1;
            else settled = false;
        }
        if (settled) break;
    }

    for (const std::string& deviceId : order) {
        NetworkNode& n = nodes[deviceId];
        if (n.Depth < 0) n.Depth = 1;
        if (!n.IsCoordinator) {
            if (n.IsRouter) ++topology.RouterCount;
            else if (endDevices.count(deviceId)) ++topology.EndDeviceCount;
        }
        topology.MaxDepth = std::max(topology.MaxDepth, n.Depth);
        topology.Nodes.push_back(n);
    }
    return topology;
}

// ===== DISCOVERY =====

bool ZigbeeProtocol::StartDiscovery(int timeoutSeconds) {
    if (!IsInitialized() || discovering) {
        return false;
    }
    
    Log(2, "Starting Zigbee device discovery...");
    discovering = true;
    ClearDiscoveredDevices();

    // A Zigbee device is found when it announces itself: on joining (while
    // the network is open - PermitJoin) and on rejoining. Discovery listens
    // for the time given; the network thread ends it. Devices already in the
    // network are in GetPairedDevices from the start.
    discoveryUntilMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now().time_since_epoch()).count() +
                       std::max(1, timeoutSeconds) * 1000LL;
    return true;
}

void ZigbeeProtocol::StopDiscovery() {
    if (!discovering) {
        return;
    }
    
    Log(2, "Stopping Zigbee discovery");
    discovering = false;
    discoveryUntilMs = 0;
}

// ===== PAIRING =====

bool ZigbeeProtocol::StartPairing(int timeoutSeconds) {
    return PermitJoin(timeoutSeconds);
}

void ZigbeeProtocol::StopPairing() {
    PermitJoin(0);
}

bool ZigbeeProtocol::PermitJoin(int timeoutSeconds) {
    if (!IsInitialized() || !hasNetwork) {
        return false;
    }
    
    uint8_t duration = (timeoutSeconds > 254) ? 254 : static_cast<uint8_t>(timeoutSeconds);
    
    if (duration > 0) {
        Log(2, "Enabling permit join for " + std::to_string(duration) + " seconds");
        permitJoinActive = true;
        permitJoinTimeout = duration;
        pairing = true;
    } else {
        Log(2, "Disabling permit join");
        permitJoinActive = false;
        permitJoinTimeout = 0;
        pairing = false;
    }
    
    if (!stack->PermitJoining(duration)) {
        return false;
    }
    // Devices joining with an install code: their keys go in with the opening.
    if (duration > 0) InstallPendingLinkKeys();
    
    // Update network info
    SmartHomeNetworkInfo info = GetNetworkInfo();
    info.Active = (duration > 0);
    SetNetworkInfo(info);
    
    // The network thread closes it again when the time is up.
    permitJoinUntilMs = duration > 0
        ? std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::steady_clock::now().time_since_epoch()).count() + duration * 1000LL
        : 0;
    
    return true;
}

// ===== DEVICE OPERATIONS =====

bool ZigbeeProtocol::RemoveDevice(const std::string& deviceId) {
    uint64_t ieeeAddress;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) {
            return false;
        }
        ieeeAddress = it->second.IeeeAddress;
    }

    // Ask the device to leave. This waits for its answer and needs the node
    // table to find its address, so it runs with the lock released. Whether
    // or not the device confirms, it is forgotten here: a device that never
    // answered is gone from this side's point of view either way.
    if (!stack->RemoveNode(ieeeAddress)) {
        Log(1, "Device " + deviceId + " did not confirm the leave request");
    }

    ForgetDevice(deviceId);
    return true;
}

bool ZigbeeProtocol::InterviewDevice(const std::string& deviceId) {
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        if (zigbeeNodes.find(deviceId) == zigbeeNodes.end()) {
            return false;
        }
    }
    
    Log(2, "Interviewing device: " + deviceId);
    InterviewNode(deviceId);
    
    return true;
}

// The interview asks the device about itself one ZDO query at a time. Each
// answer arrives on the stack's receive thread, so every step hands the
// receive thread a device id rather than a reference into the node table,
// finds the node again under the lock, and waits for the step to finish
// before starting the next. A node that is removed mid-interview is simply
// not found and the step becomes a no-op.

namespace {
struct InterviewStep {
    std::mutex m;
    std::condition_variable cv;
    bool done = false;

    void Finish() {
        std::lock_guard<std::mutex> lock(m);
        done = true;
        cv.notify_all();
    }
    // The stack guarantees every callback fires, by response or by timeout,
    // so the ceiling here is only a guard against a stack that is shut down
    // underneath the interview.
    void Wait() {
        std::unique_lock<std::mutex> lock(m);
        cv.wait_for(lock, std::chrono::seconds(12), [&] { return done; });
    }
};
}  // namespace

void ZigbeeProtocol::InterviewNode(const std::string& deviceId) {
    uint16_t nwkAddress;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return;
        nwkAddress = it->second.NwkAddress;
    }
    
    // Step 1: Node descriptor — what kind of device this is
    {
        auto step = std::make_shared<InterviewStep>();
        stack->RequestNodeDescriptor(nwkAddress,
            [this, deviceId, step](bool success, ZigbeeDeviceType type) {
                if (success) {
                    std::lock_guard<std::mutex> lock(nodeMutex);
                    auto it = zigbeeNodes.find(deviceId);
                    if (it != zigbeeNodes.end()) it->second.Type = type;
                    Log(3, "Node type: " + std::to_string(static_cast<int>(type)));
                }
                step->Finish();
            });
        step->Wait();
    }
    
    if (!running) return;

    // Step 2: Active endpoints
    DiscoverEndpoints(deviceId);
    if (!running) return;
    
    // Step 3: Simple descriptor for each endpoint
    std::vector<uint8_t> endpoints;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return;
        for (const auto& ep : it->second.Endpoints) endpoints.push_back(ep.EndpointId);
    }
    for (uint8_t ep : endpoints) {
        if (!running) return;
        DiscoverClusters(deviceId, ep);
    }
    if (!running) return;
    
    // Step 4: Basic cluster attributes, read from the first endpoint
    if (!endpoints.empty()) {
        const uint8_t ep = endpoints.front();
        std::string manufacturerName, modelIdentifier;
        int powerSource = -1;
        
        ZigbeeAttributeValue mfgName;
        if (ReadAttribute(deviceId, ep, ZigbeeClusters::Basic, 
                          BasicAttributes::ManufacturerName, mfgName)) {
            manufacturerName = ZclStringToStd(mfgName);
        }
        
        ZigbeeAttributeValue modelId;
        if (ReadAttribute(deviceId, ep, ZigbeeClusters::Basic,
                          BasicAttributes::ModelIdentifier, modelId)) {
            modelIdentifier = ZclStringToStd(modelId);
        }
        
        ZigbeeAttributeValue powerSrc;
        if (ReadAttribute(deviceId, ep, ZigbeeClusters::Basic,
                          BasicAttributes::PowerSource, powerSrc)) {
            if (!powerSrc.Value.empty()) {
                powerSource = powerSrc.Value[0];
            }
        }
        
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return;
        if (!manufacturerName.empty()) it->second.ManufacturerName = manufacturerName;
        if (!modelIdentifier.empty()) it->second.ModelIdentifier = modelIdentifier;
        if (powerSource >= 0) it->second.PowerSource = static_cast<uint8_t>(powerSource);
    }
    
    if (!running) return;

    // Step 5: what the coordinator should hear about, and the state as it
    // stands. Without this a device's reports go nowhere and its state is
    // never known.
    ConfigureNode(deviceId);

    ZigbeeNode snapshot;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return;
        it->second.IsOnline = true;
        it->second.Interviewed = !it->second.Endpoints.empty();
        it->second.LastSeen = static_cast<uint32_t>(
            std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::system_clock::now().time_since_epoch()).count());
        snapshot = it->second;
    }
    MarkNodesDirty();
    // Now that its kind is known, the device gets its object.
    ReportDeviceChanged(deviceId);

    Log(2, "Interview complete: " + snapshot.ManufacturerName + " " + snapshot.ModelIdentifier);
}

// ZCL character strings carry a length byte before the text; a device that
// answers with an octet string (0x41) or a long string (0x43/0x44) is treated
// the same way, because the Basic cluster's names are all human-readable.
std::string ZigbeeProtocol::ZclStringToStd(const ZigbeeAttributeValue& value) {
    const auto& v = value.Value;
    if (v.empty()) return {};
    size_t lengthBytes = 1;
    if (value.DataType == 0x43 || value.DataType == 0x44) lengthBytes = 2;
    if (v.size() < lengthBytes) return {};
    size_t len = v[0];
    if (lengthBytes == 2) len |= static_cast<size_t>(v[1]) << 8;
    if (len == 0xFF || len == 0xFFFF) return {};       // "invalid" string marker
    len = std::min(len, v.size() - lengthBytes);
    return std::string(v.begin() + lengthBytes, v.begin() + lengthBytes + len);
}

void ZigbeeProtocol::DiscoverEndpoints(const std::string& deviceId) {
    uint16_t nwkAddress;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return;
        nwkAddress = it->second.NwkAddress;
    }
    
    auto step = std::make_shared<InterviewStep>();
    stack->RequestActiveEndpoints(nwkAddress,
        [this, deviceId, step](bool success, const std::vector<uint8_t>& endpoints) {
            if (success) {
                std::lock_guard<std::mutex> lock(nodeMutex);
                auto it = zigbeeNodes.find(deviceId);
                if (it != zigbeeNodes.end()) {
                    it->second.Endpoints.clear();
                    for (uint8_t ep : endpoints) {
                        ZigbeeEndpoint endpoint;
                        endpoint.EndpointId = ep;
                        it->second.Endpoints.push_back(endpoint);
                    }
                }
                Log(3, "Found " + std::to_string(endpoints.size()) + " endpoints");
            }
            step->Finish();
        });
    step->Wait();
}

void ZigbeeProtocol::DiscoverClusters(const std::string& deviceId, uint8_t endpointId) {
    uint16_t nwkAddress;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return;
        nwkAddress = it->second.NwkAddress;
    }
    
    auto step = std::make_shared<InterviewStep>();
    stack->RequestSimpleDescriptor(nwkAddress, endpointId,
        [this, deviceId, endpointId, step](bool success, const ZigbeeEndpoint& descriptor) {
            if (success) {
                std::lock_guard<std::mutex> lock(nodeMutex);
                auto it = zigbeeNodes.find(deviceId);
                if (it != zigbeeNodes.end()) {
                    for (auto& ep : it->second.Endpoints) {
                        if (ep.EndpointId == endpointId) {
                            ep = descriptor;
                            break;
                        }
                    }
                }
                Log(3, "Endpoint " + std::to_string(endpointId) + 
                    ": " + std::to_string(descriptor.InputClusters.size()) + " clusters");
            }
            step->Finish();
        });
    step->Wait();
}

// ===== COMMANDS =====

namespace {

using Params = std::map<std::string, std::string>;

// Whole numbers only; neither throws nor reads the locale. A missing
// parameter leaves `out` as it was.
bool ReadIntParam(const Params& params, const std::string& name, long minimum, long maximum, long& out,
                  std::string& error) {
    const auto it = params.find(name);
    if (it == params.end()) return true;
    const std::string& text = it->second;
    long value = 0;
    const char* const end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        error = "parameter \"" + name + "\" is not a whole number: \"" + text + "\"";
        return false;
    }
    if (value < minimum || value > maximum) {
        error = "parameter \"" + name + "\" is out of range [" + std::to_string(minimum) + ", " +
                std::to_string(maximum) + "]: " + text;
        return false;
    }
    out = value;
    return true;
}

void AppendLE(std::vector<uint8_t>& out, uint32_t value, size_t bytes) {
    for (size_t i = 0; i < bytes; ++i) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

// Hue in degrees and saturation 0-1 from a colour.
void RgbToHueSaturation(uint8_t r, uint8_t g, uint8_t b, double& hue, double& saturation) {
    const double rf = r / 255.0, gf = g / 255.0, bf = b / 255.0;
    const double maxc = std::max({rf, gf, bf}), minc = std::min({rf, gf, bf});
    const double delta = maxc - minc;
    hue = 0;
    if (delta > 0) {
        if (maxc == rf) hue = 60 * std::fmod((gf - bf) / delta, 6.0);
        else if (maxc == gf) hue = 60 * ((bf - rf) / delta + 2);
        else hue = 60 * ((rf - gf) / delta + 4);
    }
    if (hue < 0) hue += 360;
    saturation = maxc <= 0 ? 0 : delta / maxc;
}

// Thermostat SystemMode (0x001C) and Fan Control FanMode (0x0000).
const std::map<std::string, uint8_t>& SystemModes() {
    static const std::map<std::string, uint8_t> modes = {
        {"off", 0}, {"auto", 1}, {"cool", 3}, {"heat", 4}, {"emergencyHeat", 5}, {"fan", 7}, {"dry", 8}};
    return modes;
}
const std::map<std::string, uint8_t>& FanModes() {
    static const std::map<std::string, uint8_t> modes = {
        {"off", 0}, {"low", 1}, {"medium", 2}, {"high", 3}, {"on", 4}, {"auto", 5}, {"smart", 6}};
    return modes;
}

}  // namespace

// The same words the other backends take, so the home drives every device
// alike: on / off / toggle, setBrightness (level 0-254, or brightness
// 0-100), setColor (hue 0-360 and saturation 0-254, or r g b), setColorTemp
// (kelvin, or mireds), setLight (as SmartHomeAPI::SetLightState sends it),
// lock / unlock (optional pin), open / close / stop, setPosition (percent
// open), setTilt, setTargetTemp (degrees Celsius), setMode, setFanMode,
// identify, refresh. "endpoint" picks an endpoint other than the one that
// serves the cluster.
bool ZigbeeProtocol::SendCommand(const std::string& deviceId,
                                  const std::string& command,
                                  const std::map<std::string, std::string>& params) {
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        if (zigbeeNodes.find(deviceId) == zigbeeNodes.end()) {
            ReportError(-500, "Device not found: " + deviceId);
            return false;
        }
    }
    std::string error;
    auto fail = [&](const std::string& message) {
        ReportError(-502, command + ": " + message);
        return false;
    };

    long endpointParam = -1, transition = 10;   // tenths of a second
    if (!ReadIntParam(params, "endpoint", 1, 240, endpointParam, error) ||
        !ReadIntParam(params, "transition", 0, 0xFFFE, transition, error))
        return fail(error);
    auto endpointFor = [&](uint16_t cluster) -> uint8_t {
        if (endpointParam > 0) return static_cast<uint8_t>(endpointParam);
        const uint8_t ep = EndpointFor(deviceId, cluster);
        return ep ? ep : 1;
    };
    const uint16_t tt = static_cast<uint16_t>(transition);

    auto onOff = [&](uint8_t cmd) { return SendOnOff(deviceId, endpointFor(ZigbeeClusters::OnOff), cmd); };
    auto setLevel = [&](long level) {
        return SendLevelControl(deviceId, endpointFor(ZigbeeClusters::LevelControl),
                                static_cast<uint8_t>(std::clamp(level, 0L, 254L)), tt);
    };
    auto setHueSaturation = [&](double hueDegrees, long saturation) {
        const long hue = std::lround(std::fmod(hueDegrees, 360.0) * 254.0 / 360.0);
        return SendColorControl(deviceId, endpointFor(ZigbeeClusters::ColorControl), static_cast<uint16_t>(hue),
                                static_cast<uint8_t>(std::clamp(saturation, 0L, 254L)), tt);
    };
    auto writeEnum8 = [&](uint16_t cluster, uint16_t attribute, uint8_t value) {
        return WriteAttribute(deviceId, endpointFor(cluster), cluster, attribute, ZCL::TypeEnum8, {value});
    };

    if (command == "on" || command == "turnOn") return onOff(ZCL::OnOffCmdOn);
    if (command == "off" || command == "turnOff") return onOff(ZCL::OnOffCmdOff);
    if (command == "toggle") return onOff(ZCL::OnOffCmdToggle);

    if (command == "setLevel" || command == "setBrightness") {
        long level = -1, brightness = -1;
        if (!ReadIntParam(params, "level", 0, 255, level, error) ||
            !ReadIntParam(params, "brightness", 0, 100, brightness, error))
            return fail(error);
        if (level < 0 && brightness >= 0) level = std::lround(brightness * 254.0 / 100.0);
        if (level < 0) return fail("needs \"level\" (0-254) or \"brightness\" (0-100)");
        return setLevel(level);
    }
    if (command == "setColor") {
        long hue = -1, saturation = -1, r = -1, g = -1, b = -1;
        if (!ReadIntParam(params, "hue", 0, 360, hue, error) ||
            !ReadIntParam(params, "saturation", 0, 254, saturation, error) ||
            !ReadIntParam(params, "r", 0, 255, r, error) || !ReadIntParam(params, "g", 0, 255, g, error) ||
            !ReadIntParam(params, "b", 0, 255, b, error))
            return fail(error);
        if (r >= 0 && g >= 0 && b >= 0) {
            double h = 0, sat = 0;
            RgbToHueSaturation(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), h, sat);
            return setHueSaturation(h, std::lround(sat * 254));
        }
        if (hue >= 0) return setHueSaturation(static_cast<double>(hue), saturation < 0 ? 254 : saturation);
        return fail("needs \"hue\" and \"saturation\", or \"r\", \"g\" and \"b\"");
    }
    if (command == "setColorTemp") {
        long kelvin = -1, mireds = -1;
        if (!ReadIntParam(params, "colorTemp", 1000, 20000, kelvin, error) ||
            !ReadIntParam(params, "mireds", 1, 0xFEFF, mireds, error))
            return fail(error);
        if (mireds < 0 && kelvin > 0) mireds = std::lround(1000000.0 / kelvin);
        if (mireds < 0) return fail("needs \"colorTemp\" (kelvin) or \"mireds\"");
        std::vector<uint8_t> payload;
        AppendLE(payload, static_cast<uint32_t>(mireds), 2);
        AppendLE(payload, tt, 2);
        return SendZCLCommand(deviceId, endpointFor(ZigbeeClusters::ColorControl), ZigbeeClusters::ColorControl,
                              ZCL::ColorCmdMoveToColorTemperature, payload, true);
    }
    if (command == "setLight") {
        auto on = params.find("on");
        if (on != params.end() && on->second == "false") return onOff(ZCL::OnOffCmdOff);
        long brightness = -1, kelvin = 0, r = -1, g = -1, b = -1;
        if (!ReadIntParam(params, "brightness", 0, 255, brightness, error) ||
            !ReadIntParam(params, "colorTemp", 0, 20000, kelvin, error) ||
            !ReadIntParam(params, "r", 0, 255, r, error) || !ReadIntParam(params, "g", 0, 255, g, error) ||
            !ReadIntParam(params, "b", 0, 255, b, error))
            return fail(error);
        bool ok;
        if (brightness >= 0 && HasServerCluster(deviceId, ZigbeeClusters::LevelControl))
            ok = setLevel(std::max(1L, std::lround(brightness * 254.0 / 255.0)));
        else
            ok = onOff(ZCL::OnOffCmdOn);
        if (!ok || !HasServerCluster(deviceId, ZigbeeClusters::ColorControl)) return ok;
        if (r >= 0 && g >= 0 && b >= 0 && (r || g || b)) {
            double h = 0, sat = 0;
            RgbToHueSaturation(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), h, sat);
            return setHueSaturation(h, std::lround(sat * 254));
        }
        if (kelvin >= 1000) {
            std::vector<uint8_t> payload;
            AppendLE(payload, static_cast<uint32_t>(std::lround(1000000.0 / kelvin)), 2);
            AppendLE(payload, tt, 2);
            return SendZCLCommand(deviceId, endpointFor(ZigbeeClusters::ColorControl),
                                  ZigbeeClusters::ColorControl, ZCL::ColorCmdMoveToColorTemperature, payload, true);
        }
        return ok;
    }
    if (command == "lock" || command == "unlock") {
        // Lock Door / Unlock Door carry an optional PIN as an octet string.
        std::vector<uint8_t> payload;
        auto pin = params.find("pin");
        const std::string code = pin == params.end() ? std::string() : pin->second;
        if (code.size() > 254) return fail("the PIN is too long");
        payload.push_back(static_cast<uint8_t>(code.size()));
        payload.insert(payload.end(), code.begin(), code.end());
        return SendZCLCommand(deviceId, endpointFor(ZigbeeClusters::DoorLock), ZigbeeClusters::DoorLock,
                              command == "lock" ? ZCL::DoorLockCmdLock : ZCL::DoorLockCmdUnlock, payload, true);
    }
    if (command == "open" || command == "close" || command == "stop") {
        const uint8_t cmd = command == "open" ? ZCL::WindowCmdUpOpen
                          : command == "close" ? ZCL::WindowCmdDownClose : ZCL::WindowCmdStop;
        return SendZCLCommand(deviceId, endpointFor(ZigbeeClusters::WindowCovering), ZigbeeClusters::WindowCovering,
                              cmd, {}, true);
    }
    if (command == "setPosition" || command == "setTilt") {
        long position = -1;   // percent open
        if (!ReadIntParam(params, command == "setPosition" ? "position" : "tilt", 0, 100, position, error))
            return fail(error);
        if (position < 0) return fail(command == "setPosition" ? "needs \"position\" (0-100, percent open)"
                                                               : "needs \"tilt\" (0-100, percent open)");
        // ZCL counts lift and tilt percent closed.
        return SendZCLCommand(deviceId, endpointFor(ZigbeeClusters::WindowCovering), ZigbeeClusters::WindowCovering,
                              command == "setPosition" ? ZCL::WindowCmdGoToLiftPercentage
                                                       : ZCL::WindowCmdGoToTiltPercentage,
                              {static_cast<uint8_t>(100 - position)}, true);
    }
    if (command == "setTargetTemp") {
        auto it = params.find("temperature");
        double celsius = 0;
        if (it == params.end() || !UltraCanvas::TryParseFloat(it->second, celsius) || celsius < -27 || celsius > 327)
            return fail("needs \"temperature\" in degrees Celsius");
        double mode = 4;
        GetAttributeNumber(deviceId, ZigbeeClusters::Thermostat, 0x001C, mode);
        const uint16_t setpoint = mode == 3 ? 0x0011 : 0x0012;   // occupied cooling / heating
        std::vector<uint8_t> value;
        AppendLE(value, static_cast<uint32_t>(static_cast<int16_t>(std::lround(celsius * 100))), 2);
        return WriteAttribute(deviceId, endpointFor(ZigbeeClusters::Thermostat), ZigbeeClusters::Thermostat, setpoint,
                              ZCL::TypeInt16, value);
    }
    if (command == "setMode") {
        auto it = params.find("mode");
        if (it == params.end() || !SystemModes().count(it->second))
            return fail("needs \"mode\": off, auto, cool, heat, emergencyHeat, fan or dry");
        return writeEnum8(ZigbeeClusters::Thermostat, 0x001C, SystemModes().at(it->second));
    }
    if (command == "setFanMode") {
        auto it = params.find("mode");
        if (it == params.end() || !FanModes().count(it->second))
            return fail("needs \"mode\": off, low, medium, high, on, auto or smart");
        return writeEnum8(ZigbeeClusters::FanControl, 0x0000, FanModes().at(it->second));
    }
    if (command == "identify") {
        long seconds = 10;
        if (!ReadIntParam(params, "seconds", 0, 0xFFFF, seconds, error)) return fail(error);
        std::vector<uint8_t> payload;
        AppendLE(payload, static_cast<uint32_t>(seconds), 2);
        return SendZCLCommand(deviceId, endpointFor(ZigbeeClusters::Identify), ZigbeeClusters::Identify, 0x00, payload,
                              true);
    }
    if (command == "refresh") return RefreshDevice(deviceId);

    return fail("the Zigbee backend has no command \"" + command + "\"");
}

bool ZigbeeProtocol::SendGroupCommand(uint16_t groupId,
                                       const std::string& command,
                                       const std::map<std::string, std::string>& params) {
    if (groups.find(groupId) == groups.end()) {
        ReportError(-501, "Group not found");
        return false;
    }
    
    // A groupcast reaches the group's members on every endpoint they put
    // in the group; the APS destination endpoint is not used.
    const uint8_t endpoint = 0xFF;
    const uint8_t frameControl = ZCL::FrameTypeClusterSpecific | ZCL::DisableDefaultResponse;
    std::string error;
    long level = -1, brightness = -1, kelvin = -1, transition = 10;
    if (!ReadIntParam(params, "level", 0, 254, level, error) ||
        !ReadIntParam(params, "brightness", 0, 100, brightness, error) ||
        !ReadIntParam(params, "colorTemp", 1000, 20000, kelvin, error) ||
        !ReadIntParam(params, "transition", 0, 0xFFFE, transition, error)) {
        ReportError(-502, command + ": " + error);
        return false;
    }

    if (command == "on" || command == "turnOn" || command == "off" || command == "turnOff" || command == "toggle") {
        const uint8_t cmd = (command == "on" || command == "turnOn") ? ZCL::OnOffCmdOn
                          : command == "toggle" ? ZCL::OnOffCmdToggle : ZCL::OnOffCmdOff;
        return stack->SendZCLGroupFrame(groupId, endpoint, ZigbeeClusters::OnOff, frameControl, cmd, {});
    }
    if (command == "setLevel" || command == "setBrightness") {
        if (level < 0 && brightness >= 0) level = std::lround(brightness * 254.0 / 100.0);
        if (level < 0) return false;
        std::vector<uint8_t> payload{static_cast<uint8_t>(level)};
        AppendLE(payload, static_cast<uint32_t>(transition), 2);
        return stack->SendZCLGroupFrame(groupId, endpoint, ZigbeeClusters::LevelControl, frameControl,
                                        ZCL::LevelCmdMoveToLevelWithOnOff, payload);
    }
    if (command == "setColorTemp" && kelvin > 0) {
        std::vector<uint8_t> payload;
        AppendLE(payload, static_cast<uint32_t>(std::lround(1000000.0 / kelvin)), 2);
        AppendLE(payload, static_cast<uint32_t>(transition), 2);
        return stack->SendZCLGroupFrame(groupId, endpoint, ZigbeeClusters::ColorControl, frameControl,
                                        ZCL::ColorCmdMoveToColorTemperature, payload);
    }
    return false;
}

// ===== ZCL HELPERS =====

bool ZigbeeProtocol::SendOnOff(const std::string& deviceId, uint8_t endpoint, uint8_t command) {
    return SendZCLCommand(deviceId, endpoint, ZigbeeClusters::OnOff, command, {}, true);
}

bool ZigbeeProtocol::SendLevelControl(const std::string& deviceId, uint8_t endpoint,
                                       uint8_t level, uint16_t transitionTime) {
    std::vector<uint8_t> payload;
    payload.push_back(level);
    payload.push_back(transitionTime & 0xFF);
    payload.push_back((transitionTime >> 8) & 0xFF);
    
    return SendZCLCommand(deviceId, endpoint, ZigbeeClusters::LevelControl,
                          ZCL::LevelCmdMoveToLevelWithOnOff, payload, true);
}

bool ZigbeeProtocol::SendColorControl(const std::string& deviceId, uint8_t endpoint,
                                       uint16_t hue, uint8_t saturation, uint16_t transitionTime) {
    // Move to Hue and Saturation: hue and saturation on ZCL's 0-254 scale.
    // (The enhanced form wants a sixteen-bit hue, which the 0-254 value it
    // used to be sent did not fill.)
    std::vector<uint8_t> payload;
    payload.push_back(static_cast<uint8_t>(std::min<uint16_t>(hue, 254)));
    payload.push_back(saturation);
    payload.push_back(transitionTime & 0xFF);
    payload.push_back((transitionTime >> 8) & 0xFF);
    
    return SendZCLCommand(deviceId, endpoint, ZigbeeClusters::ColorControl,
                          ZCL::ColorCmdMoveToHueAndSaturation, payload, true);
}

bool ZigbeeProtocol::SendZCLCommand(const std::string& deviceId, uint8_t endpoint,
                                     uint16_t clusterId, uint8_t commandId,
                                     const std::vector<uint8_t>& payload,
                                     bool clusterSpecific) {
    uint16_t nwkAddress;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) {
            return false;
        }
        nwkAddress = it->second.NwkAddress;
    }
    
    uint8_t frameControl = clusterSpecific ? ZCL::FrameTypeClusterSpecific : ZCL::FrameTypeGlobal;
    frameControl |= ZCL::DisableDefaultResponse;
    
    return stack->SendZCLFrame(nwkAddress, endpoint, clusterId, frameControl, commandId, payload);
}

// ===== GROUPS =====

bool ZigbeeProtocol::CreateGroup(uint16_t groupId, const std::string& name) {
    groups[groupId] = name;
    groupMembers[groupId] = {};
    return true;
}

bool ZigbeeProtocol::DeleteGroup(uint16_t groupId) {
    groups.erase(groupId);
    groupMembers.erase(groupId);
    return true;
}

bool ZigbeeProtocol::AddToGroup(const std::string& deviceId, uint16_t groupId) {
    if (groups.find(groupId) == groups.end()) {
        return false;
    }
    
    // Send Add Group command (SendZCLCommand checks the device exists)
    std::vector<uint8_t> payload;
    payload.push_back(groupId & 0xFF);
    payload.push_back((groupId >> 8) & 0xFF);
    payload.push_back(0);  // Empty group name
    
    bool success = SendZCLCommand(deviceId, 1, ZigbeeClusters::Groups,
                                   ZCL::GroupsCmdAddGroup, payload, true);
    
    if (success) {
        auto& members = groupMembers[groupId];
        if (std::find(members.begin(), members.end(), deviceId) == members.end()) {
            members.push_back(deviceId);
        }
    }
    
    return success;
}

bool ZigbeeProtocol::RemoveFromGroup(const std::string& deviceId, uint16_t groupId) {
    auto it = groupMembers.find(groupId);
    if (it == groupMembers.end()) {
        return false;
    }
    
    // Send Remove Group command
    std::vector<uint8_t> payload;
    payload.push_back(groupId & 0xFF);
    payload.push_back((groupId >> 8) & 0xFF);
    
    bool success = SendZCLCommand(deviceId, 1, ZigbeeClusters::Groups,
                                   ZCL::GroupsCmdRemoveGroup, payload, true);
    
    if (success) {
        auto& members = it->second;
        members.erase(std::remove(members.begin(), members.end(), deviceId), members.end());
    }
    
    return success;
}

std::vector<uint16_t> ZigbeeProtocol::GetGroups() const {
    std::vector<uint16_t> result;
    for (const auto& [id, name] : groups) {
        result.push_back(id);
    }
    return result;
}

std::vector<std::string> ZigbeeProtocol::GetGroupMembers(uint16_t groupId) const {
    auto it = groupMembers.find(groupId);
    if (it != groupMembers.end()) {
        return it->second;
    }
    return {};
}

// ===== BINDING =====

namespace {
// The endpoint a device controls others from: the first whose client
// (output) list has the cluster.
uint8_t ClientEndpoint(const ZigbeeNode& node, uint16_t cluster) {
    for (const auto& ep : node.Endpoints)
        for (const auto& c : ep.OutputClusters)
            if (c.ClusterId == cluster) return ep.EndpointId;
    return node.Endpoints.empty() ? 1 : node.Endpoints.front().EndpointId;
}
}  // namespace

// A switch or remote bound to a light switches it directly, without the
// coordinator: the binding goes in the source's table, for On/Off.
bool ZigbeeProtocol::BindDevices(const std::string& sourceId, const std::string& targetId) {
    ZigbeeBinding binding;
    binding.ClusterId = ZigbeeClusters::OnOff;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto srcIt = zigbeeNodes.find(sourceId);
        auto dstIt = zigbeeNodes.find(targetId);
        if (srcIt == zigbeeNodes.end() || dstIt == zigbeeNodes.end()) {
            return false;
        }
        binding.SourceAddress = srcIt->second.IeeeAddress;
        binding.SourceEndpoint = ClientEndpoint(srcIt->second, binding.ClusterId);
        binding.DestAddress = dstIt->second.IeeeAddress;
        const uint8_t ep = EndpointForLocked(dstIt->second, binding.ClusterId);
        binding.DestEndpoint = ep ? ep : 1;
    }
    return CreateBinding(binding);
}

bool ZigbeeProtocol::UnbindDevices(const std::string& sourceId, const std::string& targetId) {
    ZigbeeBinding binding;
    binding.ClusterId = ZigbeeClusters::OnOff;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto srcIt = zigbeeNodes.find(sourceId);
        auto dstIt = zigbeeNodes.find(targetId);
        if (srcIt == zigbeeNodes.end() || dstIt == zigbeeNodes.end()) {
            return false;
        }
        binding.SourceAddress = srcIt->second.IeeeAddress;
        binding.SourceEndpoint = ClientEndpoint(srcIt->second, binding.ClusterId);
        binding.DestAddress = dstIt->second.IeeeAddress;
        const uint8_t ep = EndpointForLocked(dstIt->second, binding.ClusterId);
        binding.DestEndpoint = ep ? ep : 1;
    }
    return RemoveBinding(binding);
}

std::vector<std::string> ZigbeeProtocol::GetBindings(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    std::vector<std::string> result;
    auto it = deviceBindings.find(deviceId);
    if (it == deviceBindings.end()) return result;
    for (const auto& binding : it->second) {
        auto dstIt = ieeeToDeviceId.find(binding.DestAddress);
        if (dstIt != ieeeToDeviceId.end() &&
            std::find(result.begin(), result.end(), dstIt->second) == result.end()) {
            result.push_back(dstIt->second);
        }
    }
    return result;
}

// The device's own table is the truth; this keeps what was confirmed here,
// so GetBindings can answer without asking the device.
bool ZigbeeProtocol::CreateBinding(const ZigbeeBinding& binding) {
    if (!stack->BindRequest(binding.SourceAddress, binding.SourceEndpoint,
                            binding.ClusterId, binding.DestAddress, binding.DestEndpoint)) {
        return false;
    }
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto src = ieeeToDeviceId.find(binding.SourceAddress);
    if (src == ieeeToDeviceId.end()) return true;
    auto& list = deviceBindings[src->second];
    auto same = [&](const ZigbeeBinding& b) {
        return b.SourceEndpoint == binding.SourceEndpoint && b.ClusterId == binding.ClusterId &&
               b.DestAddress == binding.DestAddress && b.DestEndpoint == binding.DestEndpoint &&
               b.GroupAddress == binding.GroupAddress;
    };
    if (std::find_if(list.begin(), list.end(), same) == list.end()) list.push_back(binding);
    nodesDirty = true;
    return true;
}

bool ZigbeeProtocol::RemoveBinding(const ZigbeeBinding& binding) {
    if (!stack->UnbindRequest(binding.SourceAddress, binding.SourceEndpoint,
                              binding.ClusterId, binding.DestAddress, binding.DestEndpoint)) {
        return false;
    }
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto src = ieeeToDeviceId.find(binding.SourceAddress);
    if (src == ieeeToDeviceId.end()) return true;
    auto& list = deviceBindings[src->second];
    list.erase(std::remove_if(list.begin(), list.end(),
                              [&](const ZigbeeBinding& b) {
                                  return b.SourceEndpoint == binding.SourceEndpoint &&
                                         b.ClusterId == binding.ClusterId &&
                                         b.DestAddress == binding.DestAddress &&
                                         b.DestEndpoint == binding.DestEndpoint;
                              }),
               list.end());
    nodesDirty = true;
    return true;
}

std::vector<ZigbeeBinding> ZigbeeProtocol::GetBindingTable(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = deviceBindings.find(deviceId);
    if (it != deviceBindings.end()) {
        return it->second;
    }
    return {};
}

// ===== OTA =====

bool ZigbeeProtocol::StartOTAUpdate(const std::string& deviceId, const std::string& firmwarePath) {
    Log(2, "OTA update requested for " + deviceId);
    otaProgress[deviceId] = 0;
    
    // TODO: Implement OTA using ZigbeeClusters::OTAUpgrade
    // This involves:
    // 1. Parse OTA file header
    // 2. Send Image Notify to device
    // 3. Handle Query Next Image Request
    // 4. Send Image Block Response(s)
    // 5. Handle Upgrade End Request
    
    return false;  // Not implemented
}

int ZigbeeProtocol::GetOTAProgress(const std::string& deviceId) const {
    auto it = otaProgress.find(deviceId);
    if (it != otaProgress.end()) {
        return it->second;
    }
    return -1;
}

bool ZigbeeProtocol::CancelOTAUpdate(const std::string& deviceId) {
    otaProgress.erase(deviceId);
    return true;
}

// ===== SECURITY =====

SmartHomeSecurityLevel ZigbeeProtocol::GetSecurityLevel() const {
    return SmartHomeSecurityLevel::Encrypted;  // Zigbee uses AES-128-CCM
}

bool ZigbeeProtocol::SetNetworkKey(const std::vector<uint8_t>& key) {
    if (key.size() != 16) {
        return false;
    }
    
    std::copy(key.begin(), key.end(), networkParams.NetworkKey.begin());
    return true;
}

// ===== CONFIGURATION =====

std::vector<SmartHomeDeviceCategory> ZigbeeProtocol::GetSupportedDeviceCategories() const {
    return {
        SmartHomeDeviceCategory::Light,
        SmartHomeDeviceCategory::Switch,
        SmartHomeDeviceCategory::Plug,
        SmartHomeDeviceCategory::Sensor,
        SmartHomeDeviceCategory::Lock,
        SmartHomeDeviceCategory::Thermostat,
        SmartHomeDeviceCategory::Blind,
        SmartHomeDeviceCategory::Fan
    };
}

// ===== ZIGBEE-SPECIFIC =====

uint16_t ZigbeeProtocol::GetPanId() const {
    return networkParams.PanId;
}

uint64_t ZigbeeProtocol::GetExtendedPanId() const {
    return networkParams.ExtendedPanId;
}

uint8_t ZigbeeProtocol::GetChannel() const {
    return networkParams.Channel;
}

bool ZigbeeProtocol::TouchLink(int timeoutSeconds) {
    Log(2, "Starting TouchLink commissioning...");
    
    // TouchLink (ZLL) commissioning
    // Requires sending Inter-PAN frames to scan for TouchLink targets
    
    // TODO: Implement TouchLink
    return false;
}

bool ZigbeeProtocol::FactoryReset(const std::string& deviceId) {
    Log(2, "Factory resetting device: " + deviceId);
    
    // Send ZCL Basic cluster reset command
    return SendZCLCommand(deviceId, 1, ZigbeeClusters::Basic, 0x00, {}, true);
}

// The one way a global ZCL request is asked and answered: the answer comes
// back on the stack's receive thread with this request's sequence number,
// or the stack's housekeeping says there was none - either way exactly once.
// The state is shared so a late answer after this call has given up has
// somewhere harmless to go.
bool ZigbeeProtocol::ZclTransaction(const std::string& deviceId, uint8_t endpoint, uint16_t clusterId,
                                     uint8_t commandId, const std::vector<uint8_t>& payload,
                                     std::vector<uint8_t>& response, int timeoutMs) {
    if (!running) return false;
    uint16_t nwkAddress;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return false;
        nwkAddress = it->second.NwkAddress;
    }
    struct Reply {
        std::mutex m;
        std::condition_variable cv;
        bool done = false;
        bool ok = false;
        std::vector<uint8_t> data;
    };
    auto reply = std::make_shared<Reply>();
    const bool sent = stack->SendZCLFrame(nwkAddress, endpoint, clusterId, ZCL::FrameTypeGlobal, commandId, payload,
                                          [reply](bool ok, const std::vector<uint8_t>& data) {
                                              std::lock_guard<std::mutex> lock(reply->m);
                                              reply->ok = ok;
                                              reply->data = data;
                                              reply->done = true;
                                              reply->cv.notify_all();
                                          });
    if (!sent) return false;
    std::unique_lock<std::mutex> lock(reply->m);
    reply->cv.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] { return reply->done; });
    if (!reply->done || !reply->ok) return false;
    response = std::move(reply->data);
    return true;
}

bool ZigbeeProtocol::ReadAttribute(const std::string& deviceId, uint8_t endpoint,
                                    uint16_t clusterId, uint16_t attributeId,
                                    ZigbeeAttributeValue& outValue) {
    std::vector<uint8_t> payload;
    payload.push_back(attributeId & 0xFF);
    payload.push_back((attributeId >> 8) & 0xFF);
    std::vector<uint8_t> data;
    if (!ZclTransaction(deviceId, endpoint, clusterId, ZCL::CmdReadAttributes, payload, data)) return false;
    // Read Attributes Response records: id, status, then type and value
    // only when the status is success.
    for (const auto& attr : Ezsp::Zcl::DecodeAttributes(data, 0, true)) {
        if (attr.Id != attributeId) continue;
        if (attr.StatusCode != 0) return false;
        outValue.ClusterId = clusterId;
        outValue.AttributeId = attr.Id;
        outValue.DataType = attr.DataType;
        outValue.Value = attr.Value;
        outValue.StatusCode = 0;
        StoreAttribute(deviceId, endpoint, clusterId, outValue);
        return true;
    }
    return false;
}

bool ZigbeeProtocol::ReadAttributes(const std::string& deviceId, uint8_t endpoint, uint16_t clusterId,
                                     const std::vector<uint16_t>& attributes) {
    if (attributes.empty()) return true;
    std::vector<uint8_t> payload;
    for (uint16_t id : attributes) AppendLE(payload, id, 2);
    std::vector<uint8_t> data;
    if (!ZclTransaction(deviceId, endpoint, clusterId, ZCL::CmdReadAttributes, payload, data)) return false;
    bool any = false;
    for (const auto& attr : Ezsp::Zcl::DecodeAttributes(data, 0, true)) {
        if (attr.StatusCode != 0) continue;   // unsupported: the device does not have it
        ZigbeeAttributeValue value;
        value.ClusterId = clusterId;
        value.AttributeId = attr.Id;
        value.DataType = attr.DataType;
        value.Value = attr.Value;
        StoreAttribute(deviceId, endpoint, clusterId, value);
        any = true;
    }
    return any;
}

bool ZigbeeProtocol::WriteAttribute(const std::string& deviceId, uint8_t endpoint,
                                     uint16_t clusterId, uint16_t attributeId,
                                     const std::vector<uint8_t>& value) {
    // A write names the value's data type, which this form does not carry:
    // it is the type the device reported the attribute with.
    ZigbeeAttributeValue known;
    if (!GetCachedAttribute(deviceId, clusterId, attributeId, known) || known.DataType == 0) {
        ReportError(-503, "WriteAttribute: the data type of attribute " + std::to_string(attributeId) +
                              " is not known yet; read it first, or give the type");
        return false;
    }
    return WriteAttribute(deviceId, endpoint, clusterId, attributeId, known.DataType, value);
}

bool ZigbeeProtocol::WriteAttribute(const std::string& deviceId, uint8_t endpoint, uint16_t clusterId,
                                     uint16_t attributeId, uint8_t dataType, const std::vector<uint8_t>& value) {
    std::vector<uint8_t> payload;
    AppendLE(payload, attributeId, 2);
    payload.push_back(dataType);
    payload.insert(payload.end(), value.begin(), value.end());
    std::vector<uint8_t> data;
    if (!ZclTransaction(deviceId, endpoint, clusterId, ZCL::CmdWriteAttributes, payload, data)) return false;
    // Write Attributes Response: a single success status, or a status per
    // attribute that failed.
    if (data.empty() || data[0] != 0x00) return false;
    // The device will report the new value; until it does, the cache holds
    // what was written, so the next read of the state is not stale.
    ZigbeeAttributeValue written;
    written.ClusterId = clusterId;
    written.AttributeId = attributeId;
    written.DataType = dataType;
    written.Value = value;
    StoreAttribute(deviceId, endpoint, clusterId, written);
    ReportDeviceChanged(deviceId);
    return true;
}

namespace {
// Analog types take a reportable change, as wide as the type; discrete ones
// (booleans, bitmaps, enums) report every change and carry none.
size_t ReportableChangeWidth(uint8_t type) {
    if (type >= 0x20 && type <= 0x2F) return static_cast<size_t>((type & 0x07) + 1);   // uint8..64, int8..64
    if (type == 0x38) return 2;   // half float
    if (type == 0x39) return 4;
    if (type == 0x3A) return 8;
    if (type >= 0xE0 && type <= 0xE2) return 4;   // time of day, date, UTC
    return 0;
}
}  // namespace

bool ZigbeeProtocol::ConfigureReporting(const std::string& deviceId, uint8_t endpoint,
                                         uint16_t clusterId, uint16_t attributeId,
                                         uint16_t minInterval, uint16_t maxInterval,
                                         uint16_t reportableChange) {
    // As WriteAttribute: the type is the one the device reported.
    ZigbeeAttributeValue known;
    if (!GetCachedAttribute(deviceId, clusterId, attributeId, known) || known.DataType == 0) {
        ReportError(-503, "ConfigureReporting: the data type of attribute " + std::to_string(attributeId) +
                              " is not known yet; read it first, or give the type");
        return false;
    }
    return ConfigureReporting(deviceId, endpoint, clusterId, attributeId, known.DataType, minInterval, maxInterval,
                              reportableChange);
}

bool ZigbeeProtocol::ConfigureReporting(const std::string& deviceId, uint8_t endpoint, uint16_t clusterId,
                                         uint16_t attributeId, uint8_t dataType, uint16_t minInterval,
                                         uint16_t maxInterval, uint32_t reportableChange) {
    std::vector<uint8_t> payload;
    payload.push_back(0x00);   // direction: the device reports
    AppendLE(payload, attributeId, 2);
    payload.push_back(dataType);
    AppendLE(payload, minInterval, 2);
    AppendLE(payload, maxInterval, 2);
    const size_t width = ReportableChangeWidth(dataType);
    for (size_t i = 0; i < width; ++i)
        payload.push_back(i < 4 ? static_cast<uint8_t>(reportableChange >> (8 * i)) : 0);
    std::vector<uint8_t> data;
    if (!ZclTransaction(deviceId, endpoint, clusterId, ZCL::CmdConfigureReporting, payload, data)) return false;
    // Configure Reporting Response: one success status, or a record per
    // attribute that failed.
    return !data.empty() && data[0] == 0x00;
}

// ===== NODE MANAGEMENT =====

ZigbeeNetworkParams ZigbeeProtocol::GetNetworkParams() const {
    return networkParams;
}

bool ZigbeeProtocol::SetNetworkParams(const ZigbeeNetworkParams& params) {
    if (hasNetwork) {
        return false;  // Can't change while network is active
    }
    networkParams = params;
    return true;
}

bool ZigbeeProtocol::ChangeChannel(uint8_t newChannel) {
    if (newChannel < 11 || newChannel > 26) {
        return false;
    }
    if (!hasNetwork) {
        return false;
    }
    if (newChannel == networkParams.Channel) {
        return true;
    }
    
    // Each change carries a fresh network update id so a device that missed
    // the broadcast and later hears an older one does not follow it.
    const uint8_t nwkUpdateId = static_cast<uint8_t>(networkParams.NetworkUpdateId + 1);
    Log(2, "Moving network to channel " + std::to_string(newChannel));
    if (!stack->ChangeChannel(newChannel, nwkUpdateId)) {
        ReportError(-210, "Channel change failed");
        return false;
    }
    networkParams.Channel = newChannel;
    networkParams.ChannelMask = 1u << newChannel;
    networkParams.NetworkUpdateId = nwkUpdateId;
    SetNetworkInfo(MakeNetworkInfo());
    return true;
}

bool ZigbeeProtocol::UpdateNetworkKey(const std::array<uint8_t, 16>& newKey) {
    if (!hasNetwork) {
        return false;
    }
    if (keySwitchThread.joinable()) {
        Log(1, "A network key rotation is already in progress");
        return false;
    }
    
    // Step one goes out now; step two, the switch, after every device has had
    // time to hear the new key — sleepy end devices only poll every so often.
    // The key on record changes when the network actually switches.
    if (!stack->BroadcastNextNetworkKey(newKey)) {
        ReportError(-211, "Network key broadcast failed");
        return false;
    }
    Log(2, "New network key broadcast; switching in " +
        std::to_string(kKeySwitchDelaySeconds) + " s");
    
    keySwitchThread = std::thread([this, newKey]() {
        for (int waited = 0; waited < kKeySwitchDelaySeconds && running; ++waited) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        if (!running) return;
        if (stack->BroadcastNetworkKeySwitch()) {
            networkParams.NetworkKey = newKey;
            Log(2, "Network switched to the new key");
        } else {
            ReportError(-212, "Network key switch failed; the old key stays in use");
        }
    });
    return true;
}

ZigbeeNode ZigbeeProtocol::GetZigbeeNode(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    if (it != zigbeeNodes.end()) {
        return it->second;
    }
    return ZigbeeNode{};
}

std::vector<ZigbeeNode> ZigbeeProtocol::GetAllZigbeeNodes() const {
    std::vector<ZigbeeNode> result;
    std::lock_guard<std::mutex> lock(nodeMutex);
    for (const auto& [id, node] : zigbeeNodes) {
        result.push_back(node);
    }
    return result;
}

uint16_t ZigbeeProtocol::GetNodeNetworkAddress(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    if (it != zigbeeNodes.end()) {
        return it->second.NwkAddress;
    }
    return 0xFFFF;
}

uint64_t ZigbeeProtocol::GetNodeIeeeAddress(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    if (it != zigbeeNodes.end()) {
        return it->second.IeeeAddress;
    }
    return 0;
}

std::vector<ZigbeeEndpoint> ZigbeeProtocol::GetEndpoints(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    if (it != zigbeeNodes.end()) {
        return it->second.Endpoints;
    }
    return {};
}

std::vector<ZigbeeCluster> ZigbeeProtocol::GetClusters(const std::string& deviceId, 
                                                        uint8_t endpoint) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    if (it != zigbeeNodes.end()) {
        for (const auto& ep : it->second.Endpoints) {
            if (ep.EndpointId == endpoint) {
                return ep.InputClusters;
            }
        }
    }
    return {};
}

// ===== SCENES =====

bool ZigbeeProtocol::AddScene(uint16_t groupId, uint8_t sceneId, const std::string& name,
                               const std::vector<ZigbeeAttributeValue>& extensionFields) {
    if (!IsInitialized() || !hasNetwork || !stack) return false;
    // Add Scene to every device in the group: group, scene, transition time
    // (0 s), the name (at most 16 bytes, cut at a whole UTF-8 character), and
    // per cluster the values the scene sets, in the order that cluster's
    // scene table lists its attributes. Group-addressed, so not answered.
    std::vector<uint8_t> payload{static_cast<uint8_t>(groupId & 0xFF), static_cast<uint8_t>(groupId >> 8), sceneId,
                                 0x00, 0x00};
    size_t nameBytes = std::min<size_t>(name.size(), 16);
    while (nameBytes > 0 && nameBytes < name.size() && (static_cast<unsigned char>(name[nameBytes]) & 0xC0) == 0x80) {
        --nameBytes;
    }
    payload.push_back(static_cast<uint8_t>(nameBytes));
    payload.insert(payload.end(), name.begin(), name.begin() + static_cast<std::ptrdiff_t>(nameBytes));
    std::vector<uint16_t> order;
    std::map<uint16_t, std::vector<uint8_t>> sets;
    for (const ZigbeeAttributeValue& field : extensionFields) {
        if (!sets.count(field.ClusterId)) order.push_back(field.ClusterId);
        auto& bytes = sets[field.ClusterId];
        bytes.insert(bytes.end(), field.Value.begin(), field.Value.end());
    }
    for (uint16_t cluster : order) {
        const auto& bytes = sets[cluster];
        if (bytes.size() > 255) return false;
        payload.push_back(static_cast<uint8_t>(cluster & 0xFF));
        payload.push_back(static_cast<uint8_t>(cluster >> 8));
        payload.push_back(static_cast<uint8_t>(bytes.size()));
        payload.insert(payload.end(), bytes.begin(), bytes.end());
    }
    const uint8_t frameControl = ZCL::FrameTypeClusterSpecific | ZCL::DisableDefaultResponse;
    if (!stack->SendZCLGroupFrame(groupId, 1, ZigbeeClusters::Scenes, frameControl, ZCL::ScenesCmdAddScene, payload)) {
        return false;
    }
    SceneEntry entry;
    entry.GroupId = groupId;
    entry.SceneId = sceneId;
    entry.Name = name.substr(0, nameBytes);
    entry.ExtensionFields = extensionFields;
    scenes[(static_cast<uint32_t>(groupId) << 8) | sceneId] = entry;
    return true;
}

bool ZigbeeProtocol::RemoveScene(uint16_t groupId, uint8_t sceneId) {
    if (!IsInitialized() || !hasNetwork || !stack) return false;
    const std::vector<uint8_t> payload{static_cast<uint8_t>(groupId & 0xFF), static_cast<uint8_t>(groupId >> 8), sceneId};
    const uint8_t frameControl = ZCL::FrameTypeClusterSpecific | ZCL::DisableDefaultResponse;
    if (!stack->SendZCLGroupFrame(groupId, 1, ZigbeeClusters::Scenes, frameControl, ZCL::ScenesCmdRemoveScene, payload)) {
        return false;
    }
    scenes.erase((static_cast<uint32_t>(groupId) << 8) | sceneId);
    return true;
}

bool ZigbeeProtocol::RecallScene(uint16_t groupId, uint8_t sceneId) {
    std::vector<uint8_t> payload;
    payload.push_back(groupId & 0xFF);
    payload.push_back((groupId >> 8) & 0xFF);
    payload.push_back(sceneId);
    
    uint8_t frameControl = ZCL::FrameTypeClusterSpecific | ZCL::DisableDefaultResponse;
    return stack->SendZCLGroupFrame(groupId, 1, ZigbeeClusters::Scenes,
                                    frameControl, ZCL::ScenesCmdRecallScene, payload);
}

bool ZigbeeProtocol::StoreScene(const std::string& deviceId, uint16_t groupId, uint8_t sceneId) {
    std::vector<uint8_t> payload;
    payload.push_back(groupId & 0xFF);
    payload.push_back((groupId >> 8) & 0xFF);
    payload.push_back(sceneId);
    
    return SendZCLCommand(deviceId, 1, ZigbeeClusters::Scenes,
                          ZCL::ScenesCmdStoreScene, payload, true);
}

// ===== COORDINATOR =====

bool ZigbeeProtocol::IsCoordinator() const {
    return true;  // This implementation is always coordinator
}

bool ZigbeeProtocol::SetInstallCode(const std::string& ieeeAddress,
                                     const std::vector<uint8_t>& installCode) {
    const auto eui = ZigbeeInstallCode::ParseHex(ieeeAddress);
    if (eui.size() != 8) {
        Log(1, "install code: \"" + ieeeAddress + "\" is not an EUI-64");
        return false;
    }
    if (!ZigbeeInstallCode::IsValid(installCode)) {
        Log(1, "install code for " + ieeeAddress + " refused: its length or its CRC is wrong");
        return false;
    }
    uint64_t ieee = 0;
    for (uint8_t b : eui) ieee = (ieee << 8) | b;
    {
        std::lock_guard<std::mutex> lock(installCodeMutex);
        installCodeKeys[ieee] = ZigbeeInstallCode::LinkKey(installCode);
    }
    Log(2, "install code set for " + IeeeAddressToString(ieee));
    // Open already: the key goes in now; otherwise when the network opens.
    if (permitJoinActive) InstallPendingLinkKeys();
    return true;
}

void ZigbeeProtocol::InstallPendingLinkKeys() {
    std::map<uint64_t, std::array<uint8_t, 16>> keys;
    {
        std::lock_guard<std::mutex> lock(installCodeMutex);
        keys = installCodeKeys;
    }
    if (!stack) return;
    for (const auto& [ieee, key] : keys) {
        if (!stack->AddTransientKey(ieee, key)) {
            Log(1, "the stick did not take the install-code key for " + IeeeAddressToString(ieee));
        }
    }
}

bool ZigbeeProtocol::CommissionWithCode(const std::string& setupCode) {
    ZigbeeInstallCode::Commissioning parsed;
    if (!ZigbeeInstallCode::ParseCommissioning(setupCode, parsed)) {
        Log(1, "not a Zigbee install code: expected the EUI-64 and the code, or Z:...$I:...");
        return false;
    }
    char eui[17];
    std::snprintf(eui, sizeof eui, "%016llX", static_cast<unsigned long long>(parsed.Eui64));
    if (!SetInstallCode(eui, parsed.Code)) return false;
    return permitJoinActive || PermitJoin(180);
}

bool ZigbeeProtocol::CommissionWithQR(const std::string& qrPayload) {
    return CommissionWithCode(qrPayload);
}

// ===== GREEN POWER =====

// Green Power is not implemented: a proxy needs the NCP's GP proxy table
// configured (EZSP_CONFIG_GP_PROXY_TABLE_SIZE, gpProxyTableProcessGpPairing)
// and a sink needs the GP cluster (0x0021) commissioning exchange. Neither
// exists here, so these say so instead of recording a wish as a fact.
bool ZigbeeProtocol::EnableGreenPowerProxy(bool enable) {
    if (!enable) {
        greenPowerEnabled = false;
        return true;
    }
    Log(1, "Green Power proxy is not implemented");
    return false;
}

bool ZigbeeProtocol::AddGreenPowerDevice(uint32_t srcId, const std::vector<uint8_t>& key) {
    (void)key;
    Log(1, "Green Power device " + std::to_string(srcId) +
        " not added: Green Power commissioning is not implemented");
    return false;
}

bool ZigbeeProtocol::RemoveGreenPowerDevice(uint32_t srcId) {
    greenPowerDevices.erase(srcId);
    return true;
}

// ===== DIAGNOSTICS =====

uint8_t ZigbeeProtocol::GetLqi(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    if (it != zigbeeNodes.end()) {
        return it->second.Lqi;
    }
    return 0;
}

int8_t ZigbeeProtocol::GetRssi(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    if (it != zigbeeNodes.end()) {
        return it->second.Rssi;
    }
    return -128;
}

std::string ZigbeeProtocol::DeviceIdForNwk(uint16_t nwk) const {
    if (nwk == 0x0000) return "coordinator";
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        for (const auto& [deviceId, node] : zigbeeNodes) {
            if (node.NwkAddress == nwk) return deviceId;
        }
    }
    char text[8];
    std::snprintf(text, sizeof text, "0x%04X", nwk);
    return text;
}

bool ZigbeeProtocol::RefreshTopology() {
    if (!IsInitialized() || !hasNetwork || !stack) return false;
    std::map<std::string, std::vector<ZigbeeNeighbor>> neighbors;
    std::map<std::string, std::vector<ZigbeeRoute>> routes;
    bool any = false;

    std::vector<std::pair<std::string, uint16_t>> routers;
    uint64_t coordinatorIeee = 0;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        for (const auto& [deviceId, node] : zigbeeNodes) {
            if (node.Type == ZigbeeDeviceType::Router && node.IsOnline) routers.emplace_back(deviceId, node.NwkAddress);
        }
    }
    coordinatorIeee = stack->coordinatorIeee;
    auto name = [&](ZigbeeNeighbor& n) {
        if (n.NwkAddress == 0x0000 || (coordinatorIeee != 0 && n.IeeeAddress == coordinatorIeee)) {
            n.DeviceId = "coordinator";
            n.Type = ZigbeeDeviceType::Coordinator;
            n.Depth = 0;
        } else if (n.IeeeAddress != 0 && n.IeeeAddress != 0xFFFFFFFFFFFFFFFFULL) {
            n.DeviceId = "zigbee_" + IeeeAddressToString(n.IeeeAddress);
        } else {
            n.DeviceId = DeviceIdForNwk(n.NwkAddress);
        }
    };
    auto nameRoutes = [&](std::vector<ZigbeeRoute>& list) {
        for (ZigbeeRoute& r : list) {
            r.Destination = DeviceIdForNwk(r.DestinationNwk);
            r.NextHop = DeviceIdForNwk(r.NextHopNwk);
        }
    };

    {
        std::vector<ZigbeeNeighbor> ownNeighbors;
        std::vector<ZigbeeRoute> ownRoutes;
        if (stack->ReadCoordinatorTables(ownNeighbors, ownRoutes)) {
            for (ZigbeeNeighbor& n : ownNeighbors) name(n);
            nameRoutes(ownRoutes);
            neighbors["coordinator"] = std::move(ownNeighbors);
            routes["coordinator"] = std::move(ownRoutes);
            any = true;
        }
    }
    for (const auto& [deviceId, nwk] : routers) {
        if (auto table = stack->ReadNeighborTable(nwk)) {
            for (ZigbeeNeighbor& n : *table) name(n);
            neighbors[deviceId] = std::move(*table);
            any = true;
        }
        if (auto table = stack->ReadRouteTable(nwk)) {
            nameRoutes(*table);
            routes[deviceId] = std::move(*table);
            any = true;
        }
    }
    if (!any) return false;
    std::lock_guard<std::mutex> lock(topologyMutex);
    neighborTables = std::move(neighbors);
    routeTables = std::move(routes);
    return true;
}

std::vector<ZigbeeNeighbor> ZigbeeProtocol::GetNeighbors(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(topologyMutex);
    auto it = neighborTables.find(deviceId);
    return it != neighborTables.end() ? it->second : std::vector<ZigbeeNeighbor>{};
}

std::vector<ZigbeeRoute> ZigbeeProtocol::GetRoutes(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(topologyMutex);
    auto it = routeTables.find(deviceId);
    return it != routeTables.end() ? it->second : std::vector<ZigbeeRoute>{};
}

std::vector<std::pair<std::string, std::string>> ZigbeeProtocol::GetNeighborTable() const {
    std::vector<std::pair<std::string, std::string>> result;
    std::lock_guard<std::mutex> lock(topologyMutex);
    for (const auto& [owner, table] : neighborTables) {
        for (const ZigbeeNeighbor& n : table) result.emplace_back(owner, n.DeviceId);
    }
    return result;
}

std::vector<SmartHomeRadioLink> ZigbeeProtocol::GetRadioLinks() const {
    // The coordinator is this computer's stick, no device of the home: "".
    auto id = [](const std::string& deviceId) { return deviceId == "coordinator" ? std::string() : deviceId; };
    std::vector<SmartHomeRadioLink> links;
    std::lock_guard<std::mutex> lock(topologyMutex);
    for (const auto& [owner, table] : neighborTables) {
        for (const ZigbeeNeighbor& n : table) {
            if (n.DeviceId.empty() || n.DeviceId.rfind("0x", 0) == 0) continue;   // an address it could not name
            SmartHomeRadioLink link;
            link.Protocol = SmartHomeProtocolType::Zigbee;
            link.FromDeviceId = id(owner);
            link.ToDeviceId = id(n.DeviceId);
            link.LinkQuality = n.Lqi;
            // 0: the neighbour is the owner's parent; 1 (and 4, a previous
            // child) its child; 2 a sibling, 3 none.
            link.Relation = n.Relationship == 0 ? SmartHomeLinkRelation::Parent
                          : n.Relationship == 1 || n.Relationship == 4 ? SmartHomeLinkRelation::Child
                          : SmartHomeLinkRelation::Neighbour;
            links.push_back(std::move(link));
        }
    }
    return links;
}

std::vector<std::pair<std::string, std::string>> ZigbeeProtocol::GetRoutingTable() const {
    std::vector<std::pair<std::string, std::string>> result;
    std::lock_guard<std::mutex> lock(topologyMutex);
    auto it = routeTables.find("coordinator");
    if (it != routeTables.end()) {
        for (const ZigbeeRoute& r : it->second) result.emplace_back(r.Destination, r.NextHop);
    }
    return result;
}

// ===== EVENT HANDLERS =====

void ZigbeeProtocol::OnDeviceJoined(uint64_t ieeeAddress, uint16_t nwkAddress) {
    Log(2, "Device joined: " + IeeeAddressToString(ieeeAddress) + 
        " @ 0x" + std::to_string(nwkAddress));
    {
        // Its install-code key has done its work.
        std::lock_guard<std::mutex> lock(installCodeMutex);
        installCodeKeys.erase(ieeeAddress);
    }
    
    // Create new node entry
    ZigbeeNode node;
    node.IeeeAddress = ieeeAddress;
    node.NwkAddress = nwkAddress;
    node.DeviceId = "zigbee_" + IeeeAddressToString(ieeeAddress);
    node.IsOnline = true;
    node.LastSeen = static_cast<uint32_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
    
    SmartHomeDeviceInfo info;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        zigbeeNodes[node.DeviceId] = node;
        ieeeToDeviceId[ieeeAddress] = node.DeviceId;
        nwkToDeviceId[nwkAddress] = node.DeviceId;
        info = NodeToDeviceInfoLocked(node);
    }
    MarkNodesDirty();

    // The home hears of it on the notification thread (this may be the
    // receive thread). The interview runs on the worker: it waits for
    // answers, which arrive on the receive thread. A device that has just
    // joined is still finishing its key exchange, so it gets a moment first.
    Notify([this, info]() { AddPairedDevice(info); });
    Post([this, deviceId = node.DeviceId]() {
        if (!Pause(2000)) return;
        InterviewDevice(deviceId);
    });
}

void ZigbeeProtocol::OnDeviceLeft(uint64_t ieeeAddress) {
    Log(2, "Device left: " + IeeeAddressToString(ieeeAddress));
    
    std::string deviceId;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = ieeeToDeviceId.find(ieeeAddress);
        if (it != ieeeToDeviceId.end()) {
            deviceId = it->second;
        }
    }
    
    if (!deviceId.empty()) {
        // It has already gone; there is nobody to send a leave request to,
        // and this may be running on the stack's receive thread, which
        // could not wait for the answer anyway.
        ForgetDevice(deviceId);
    }
}

void ZigbeeProtocol::ForgetDevice(const std::string& deviceId) {
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it != zigbeeNodes.end()) {
            ieeeToDeviceId.erase(it->second.IeeeAddress);
            nwkToDeviceId.erase(it->second.NwkAddress);
            zigbeeNodes.erase(it);
        }
        attributeCache.erase(deviceId);
        deviceObjects.erase(deviceId);
    }
    MarkNodesDirty();
    // In order with the notices already queued for it; and the home is told
    // even if the protocol is not running.
    bool queued = false;
    {
        std::lock_guard<std::mutex> lock(notifyMutex);
        if (!notifyStop && notifyThread.joinable()) {
            notifyQueue.push_back([this, deviceId]() { RemovePairedDevice(deviceId); });
            queued = true;
        }
    }
    if (queued) notifyCv.notify_all();
    else RemovePairedDevice(deviceId);
    Log(2, "Removed Zigbee device: " + deviceId);
}

void ZigbeeProtocol::OnDeviceAnnounce(uint64_t ieeeAddress, uint16_t nwkAddress) {
    Log(3, "Device announce: " + IeeeAddressToString(ieeeAddress));
    
    // A known device announcing is back online, possibly at a new network
    // address. An unknown one has just joined: Device_annce is the first
    // thing a device broadcasts after joining, and how the coordinator hears
    // of it.
    std::string known;
    bool interviewed = false;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = ieeeToDeviceId.find(ieeeAddress);
        if (it != ieeeToDeviceId.end()) {
            known = it->second;
            auto& node = zigbeeNodes[known];
            if (node.NwkAddress != nwkAddress) {
                nwkToDeviceId.erase(node.NwkAddress);
                node.NwkAddress = nwkAddress;
                nwkToDeviceId[nwkAddress] = known;
            }
            node.IsOnline = true;
            node.LastSeen = static_cast<uint32_t>(
                std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count());
            interviewed = node.Interviewed;
        }
    }
    if (known.empty()) {
        OnDeviceJoined(ieeeAddress, nwkAddress);
        return;
    }
    MarkNodesDirty();
    ReportDeviceChanged(known);
    // One whose interview never finished (it went to sleep in the middle,
    // or the program stopped) gets it now, while it is awake.
    if (!interviewed) {
        Post([this, known]() { InterviewDevice(known); });
    }
}

uint64_t ZigbeeProtocol::NoteHeardFrom(uint16_t nwkAddress, uint8_t lqi, int8_t rssi) {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto idIt = nwkToDeviceId.find(nwkAddress);
    if (idIt == nwkToDeviceId.end()) return 0;
    auto it = zigbeeNodes.find(idIt->second);
    if (it == zigbeeNodes.end()) return 0;
    
    ZigbeeNode& node = it->second;
    node.Lqi = lqi;
    node.Rssi = rssi;
    node.IsOnline = true;
    node.LastSeen = static_cast<uint32_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
    return node.IeeeAddress;
}

bool ZigbeeProtocol::NwkForIeee(uint64_t ieeeAddress, uint16_t& nwkAddress) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto idIt = ieeeToDeviceId.find(ieeeAddress);
    if (idIt == ieeeToDeviceId.end()) return false;
    auto it = zigbeeNodes.find(idIt->second);
    if (it == zigbeeNodes.end()) return false;
    nwkAddress = it->second.NwkAddress;
    return true;
}

void ZigbeeProtocol::OnAttributeReport(uint64_t srcAddress, uint8_t endpoint,
                                        uint16_t clusterId, const ZigbeeAttributeValue& value) {
    std::string deviceId;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = ieeeToDeviceId.find(srcAddress);
        if (it != ieeeToDeviceId.end()) {
            deviceId = it->second;
        }
    }
    
    if (deviceId.empty()) {
        return;
    }
    
    Log(3, "Attribute report from " + deviceId + 
        ": cluster=" + std::to_string(clusterId) +
        ", attr=" + std::to_string(value.AttributeId));
    StoreAttribute(deviceId, endpoint, clusterId, value);
    ReportDeviceChanged(deviceId);
}

namespace {
// IAS Zone (0x0500): the zone's commands to its client, and the CIE's answer.
constexpr uint8_t kZoneStatusChangeNotification = 0x00;
constexpr uint8_t kZoneEnrollRequest = 0x01;
constexpr uint8_t kZoneEnrollResponse = 0x00;
constexpr uint16_t kZoneTypeAttribute = 0x0001;
constexpr uint16_t kZoneStatusAttribute = 0x0002;
constexpr uint8_t kZoneId = 0x01;   // this coordinator enrols every zone as zone 1 of its own
}  // namespace

void ZigbeeProtocol::OnZCLResponse(uint64_t srcAddress, uint8_t endpoint,
                                    uint16_t clusterId, uint8_t commandId,
                                    const std::vector<uint8_t>& payload, bool clusterSpecific) {
    if (!clusterSpecific || clusterId != ZigbeeClusters::IASZone) return;
    std::string deviceId;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = ieeeToDeviceId.find(srcAddress);
        if (it == ieeeToDeviceId.end()) return;
        deviceId = it->second;
    }

    if (commandId == kZoneStatusChangeNotification && payload.size() >= 2) {
        // Zone status (bitmap16), extended status, zone id, delay. Kept as
        // the ZoneStatus attribute it is a copy of.
        ZigbeeAttributeValue status;
        status.ClusterId = clusterId;
        status.AttributeId = kZoneStatusAttribute;
        status.DataType = ZCL::TypeBitmap16;
        status.Value.assign(payload.begin(), payload.begin() + 2);
        StoreAttribute(deviceId, endpoint, clusterId, status);
        ReportDeviceChanged(deviceId);
    } else if (commandId == kZoneEnrollRequest && payload.size() >= 2) {
        // The zone asks to be enrolled and says what kind it is. The answer
        // has to wait for the receive thread to be free.
        ZigbeeAttributeValue type;
        type.ClusterId = clusterId;
        type.AttributeId = kZoneTypeAttribute;
        type.DataType = ZCL::TypeEnum16;
        type.Value.assign(payload.begin(), payload.begin() + 2);
        StoreAttribute(deviceId, endpoint, clusterId, type);
        Post([this, deviceId, endpoint]() {
            SendZCLCommand(deviceId, endpoint, ZigbeeClusters::IASZone, kZoneEnrollResponse,
                           {0x00 /* success */, kZoneId}, true);
        });
        ReportDeviceChanged(deviceId);
    }
}

// ===== PROCESSING THREADS =====

void ZigbeeProtocol::ProcessZigbee() {
    Log(3, "Process thread started");
    
    while (running) {
        stack->Process();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    Log(3, "Process thread stopped");
}

void ZigbeeProtocol::NetworkThread() {
    Log(3, "Network thread started");

    int tick = 0;
    int valueSaveTicks = 0;
    while (running) {
        // Short slices, so Shutdown is not kept waiting.
        std::this_thread::sleep_for(std::chrono::milliseconds(200));

        if (const int64_t until = permitJoinUntilMs; until != 0 &&
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count() >= until) {
            permitJoinUntilMs = 0;
            permitJoinActive = false;
            pairing = false;
            SmartHomeNetworkInfo info = GetNetworkInfo();
            info.Active = false;
            SetNetworkInfo(info);
        }
        if (const int64_t until = discoveryUntilMs; until != 0 &&
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count() >= until) {
            discoveryUntilMs = 0;
            discovering = false;
        }

        if (++tick < 150) continue;   // every 30 s
        tick = 0;

        // A device that has been silent longer than it would be if it were
        // there goes offline. Mains-powered ones report at least every ten
        // minutes once reporting is set up; a sleepy sensor may say nothing
        // for hours when nothing changes, and its battery report is six-hourly.
        std::vector<std::string> wentOffline;
        {
            std::lock_guard<std::mutex> lock(nodeMutex);
            const uint32_t now = static_cast<uint32_t>(
                std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count());
            for (auto& [deviceId, node] : zigbeeNodes) {
                const uint32_t allowed = node.Type == ZigbeeDeviceType::EndDevice ? 25 * 3600 : 3600;
                if (node.IsOnline && node.LastSeen != 0 && now - node.LastSeen > allowed) {
                    node.IsOnline = false;
                    wentOffline.push_back(deviceId);
                }
            }
        }
        for (const std::string& id : wentOffline) ReportDeviceChanged(id);

        if (++valueSaveTicks >= 20 && valuesDirty) nodesDirty = true;   // every ten minutes
        if (nodesDirty && SaveNodes()) valueSaveTicks = 0;
    }
    
    Log(3, "Network thread stopped");
}

// ===== HELPERS =====

std::string ZigbeeProtocol::IeeeAddressToString(uint64_t addr) const {
    std::stringstream ss;
    for (int i = 7; i >= 0; i--) {
        ss << std::hex << std::setw(2) << std::setfill('0')
           << ((addr >> (i * 8)) & 0xFF);
        if (i > 0) ss << ":";
    }
    return ss.str();
}

uint64_t ZigbeeProtocol::StringToIeeeAddress(const std::string& str) const {
    uint64_t result = 0;
    std::string clean = str;
    
    clean.erase(std::remove(clean.begin(), clean.end(), ':'), clean.end());
    
    if (clean.length() == 16) {
        for (int i = 0; i < 16; i += 2) {
            result = (result << 8) | std::stoul(clean.substr(i, 2), nullptr, 16);
        }
    }
    
    return result;
}

// ===== FACTORY FUNCTION =====

bool ZigbeeProtocol::SetChannel(int newChannel) {
    // 802.15.4 channels 11-26 in the 2.4 GHz band; anything else is not a
    // Zigbee channel and would be silently ignored by the NCP.
    if (newChannel < 11 || newChannel > 26) return false;
    // Changing channel means moving the whole network, which the coordinator
    // announces to its children; without a formed network there is nothing to
    // move.
    if (!HasNetwork()) return false;
    return ChangeChannel(static_cast<uint8_t>(newChannel));
}

std::string ZigbeeProtocol::GetHardwareInfo() const {
    std::string info = "Zigbee NCP on " +
        (selectedAdapter.empty() ? std::string("(no adapter selected)") : selectedAdapter);
    if (HasNetwork()) {
        char buf[64];
        std::snprintf(buf, sizeof buf, ", PAN 0x%04X channel %u",
                      static_cast<unsigned>(GetPanId()),
                      static_cast<unsigned>(GetChannel()));
        info += buf;
    }
    return info;
}

std::vector<SmartHomeDeviceInfo> ZigbeeProtocol::GetPairedDevices() {
    std::vector<SmartHomeDeviceInfo> devices;
    std::lock_guard<std::mutex> lock(nodeMutex);
    devices.reserve(zigbeeNodes.size());
    for (const auto& [id, node] : zigbeeNodes) {
        devices.push_back(NodeToDeviceInfoLocked(node));
    }
    return devices;
}

bool ZigbeeProtocol::PairDevice(const std::string&,
                                const std::map<std::string, std::string>& params) {
    // Zigbee devices are not paired individually: the coordinator opens the
    // network and whatever is in pairing mode joins. Anything else would be
    // reporting a per-device handshake that does not exist.
    int duration = 60;
    if (auto it = params.find("duration"); it != params.end()) {
        duration = std::atoi(it->second.c_str());
    }
    return PermitJoin(duration);
}

bool ZigbeeProtocol::UnpairDevice(const std::string& deviceId) {
    return RemoveDevice(deviceId);
}

std::shared_ptr<ISmartHomeProtocol> CreateZigbeeProtocol() {
    return std::make_shared<ZigbeeProtocol>();
}

} // namespace SmartHome
} // namespace UltraCanvas
