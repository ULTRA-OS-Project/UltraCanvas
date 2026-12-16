// ZWaveProtocol.cpp
// Z-Wave Protocol Implementation for UltraCanvas SmartHome
// Version: 2.2.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
//
// 2.1.0: S0 and S2 security; the security half is ZWaveProtocolSecurity.cpp.
// Every command to a node goes through Transmit, which encrypts it when the
// node holds keys and the class is one of its secure ones.
// 2.0.0: the Serial API in-tree (serialapi/) replaces OpenZWave. The stick
// keeps the network (home id, which nodes exist, their routes); this backend
// keeps what the nodes said last, the device objects the home reads, and the
// commands waiting for a sleeping node to wake.
//
// Threads: the controller's receive thread parses what arrives and updates
// the nodes under nodesMutex, and never talks to the controller itself;
// everything that does (interviews, replies, wake-up handling) runs on this
// backend's worker. Commands from the home arrive on the manager's command
// thread and talk to the controller directly; the controller serialises them.
// Nothing calls the controller while holding nodesMutex, because the receive
// thread needs that lock to deliver the answer being waited for.

#include "ZWaveProtocol.h"
#include "ZWaveDevices.h"
#include "serialapi/ZWaveCommandClasses.h"
#include "security/ZWaveSecurity.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8
#include "UltraCanvasTextUtils.h"  // TryParseFloat - dot-decimal, non-throwing

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <sstream>

namespace UltraCanvas {
namespace SmartHome {

namespace {

using Clock = std::chrono::steady_clock;
namespace F = ZWaveSerial::Function;
using CC = ZWaveCommandClass;

constexpr uint8_t kTransmitOptions = 0x25;    // ACK | AUTO_ROUTE | EXPLORE
constexpr int kSendDataTimeoutMs = 15000;     // the transmit report; routed frames take a while
constexpr int kNodeInfoTimeoutMs = 6000;
// A node answering a Configuration Get of one kind or another; and at most
// this many parameters, so a node naming its parameters in a ring stops.
constexpr int kConfigAnswerMs = 3000;
constexpr int kMaxConfigParams = 256;
// REPLACE_FAILED_NODE: the controller checks the old node is gone first.
constexpr int kReplaceStartMs = 20000;
constexpr int kDefaultPairingSeconds = 60;
constexpr uint32_t kWakeUpIntervalSeconds = 3600;
constexpr size_t kMaxCommandBytes = 46;       // what SEND_DATA carries without security

bool ParamNumber(const std::map<std::string, std::string>& params, const char* key, double& out) {
    auto it = params.find(key);
    if (it == params.end()) return false;
    float value = 0.0f;
    if (!UltraCanvas::TryParseFloat(it->second, value)) return false;
    out = value;
    return true;
}

std::string Hex4(uint16_t value) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "%04X", value);
    return buf;
}

// The manufacturers whose sticks and devices are common enough to name.
std::string ManufacturerName(uint16_t id) {
    switch (id) {
        case 0x0000: return "Silicon Labs";
        case 0x000C: return "HomeSeer";
        case 0x0039: return "Honeywell";
        case 0x003B: return "Allegion";
        case 0x0060: return "Everspring";
        case 0x0063: return "Jasco";
        case 0x0086: return "Aeotec";
        case 0x0090: return "Kwikset";
        case 0x010F: return "Fibaro";
        case 0x0115: return "Z-Wave.Me";
        case 0x0129: return "Yale";
        case 0x013C: return "Philio";
        case 0x0154: return "Popp";
        case 0x0159: return "Qubino";
        case 0x027A: return "Zooz";
        case 0x0371: return "Aeotec";
        default: return "Manufacturer " + Hex4(id);
    }
}

bool IsCoverSpecific(uint8_t specific) {
    // Multiposition motor, and motor control classes A, B and C.
    return specific == 0x03 || specific == 0x05 || specific == 0x06 || specific == 0x07;
}

bool IsSensorGeneric(uint8_t generic) {
    return generic == 0x07 || generic == 0x20 || generic == 0x21 || generic == 0xA1;
}

// What a node of a device class must support, by the device class
// specification; used until its node information frame says exactly.
std::set<ZWaveCommandClass> ExpectedClasses(uint8_t generic, bool sleeping) {
    std::set<ZWaveCommandClass> classes{CC::Basic};
    switch (generic) {
        case 0x10: classes.insert(CC::SwitchBinary); break;
        case 0x11: classes.insert(CC::SwitchMultilevel); break;
        case 0x08: classes.insert(CC::ThermostatSetpoint); break;
        case 0x09: classes.insert(CC::SwitchMultilevel); break;
        case 0x20: classes.insert(CC::SensorBinary); break;
        case 0x21: classes.insert(CC::SensorMultilevel); break;
        case 0x07: case 0xA1: classes.insert(CC::Alarm); break;
        case 0x31: classes.insert(CC::Meter); break;
        case 0x40: classes.insert(CC::DoorLock); break;
        default: break;
    }
    if (sleeping) {
        classes.insert(CC::Battery);
        classes.insert(CC::WakeUp);
    }
    return classes;
}

std::string BinarySensorLabel(int type) {
    switch (type) {
        case 0x01: return "General";
        case 0x02: return "Smoke";
        case 0x03: return "CO";
        case 0x04: return "CO2";
        case 0x05: return "Heat";
        case 0x06: return "Water";
        case 0x07: return "Freeze";
        case 0x08: return "Tamper";
        case 0x09: return "Aux";
        case 0x0A: return "Door/Window";
        case 0x0B: return "Tilt";
        case 0x0C: return "Motion";
        case 0x0D: return "Glass Break";
        default: return "Sensor";
    }
}

std::string SetpointLabel(int type) {
    switch (type) {
        case 1: return "Heating";
        case 2: return "Cooling";
        case 11: return "Energy Save Heating";
        case 12: return "Energy Save Cooling";
        default: return "Setpoint " + std::to_string(type);
    }
}

uint64_t MillisSinceEpoch(std::chrono::system_clock::time_point t) {
    if (t.time_since_epoch().count() == 0) return 0;
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count());
}

// A value of a node by where it lives, made the first time it is reported.
ZWaveValue& Slot(ZWaveNode& node, CC cc, uint8_t instance, uint16_t index, ZWaveValueType type,
                 const std::string& label, const std::string& units,
                 ZWaveValueGenre genre = ZWaveValueGenre::User) {
    ZWaveValue key;
    key.HomeId = node.HomeId;
    key.NodeId = node.NodeId;
    key.CommandClass = cc;
    key.Instance = instance;
    key.Index = index;
    auto [it, inserted] = node.Values.try_emplace(key.GetId(), key);
    if (inserted) {
        it->second.Type = type;
        it->second.Label = label;
        it->second.Units = units;
        it->second.Genre = genre;
    }
    return it->second;
}

}  // namespace

// ============================================================================
// CONSTRUCTOR / DESTRUCTOR
// ============================================================================

ZWaveProtocol::ZWaveProtocol()
    : SmartHomeProtocolBase(SmartHomeProtocolType::ZWave, "Z-Wave"),
      security(std::make_unique<ZWaveSecurity::SecurityManager>()) {
}

ZWaveProtocol::~ZWaveProtocol() {
    Shutdown();
}

// ============================================================================
// INITIALIZATION
// ============================================================================

bool ZWaveProtocol::OpenController() {
    std::vector<std::string> ports;
    if (controllerPathChosen && !controllerPath.empty()) ports.push_back(controllerPath);
    else ports = ZWaveSerial::SerialPort::ListCandidates();
    if (ports.empty()) return false;

    if (!controller) {
        controller = std::make_unique<ZWaveSerial::Controller>();
        controller->SetOnUnsolicited([this](const ZWaveSerial::Frame& frame) { OnControllerFrame(frame); });
        controller->SetOnPortLost([this](const std::string& reason) { OnPortLost(reason); });
    }
    std::string error;
    std::string opened;
    for (const std::string& port : ports) {
        if (controller->Open(port, error)) {
            opened = port;
            break;
        }
    }
    if (opened.empty()) return false;

    ZWaveSerial::ControllerInfo info;
    if (!controller->ReadInfo(info)) {
        controller->Close();
        return false;
    }
    const bool sameNetwork = homeId == info.HomeId;
    controllerPath = opened;
    controllerInfo = info;
    homeId = info.HomeId;
    controllerNodeId = info.NodeId;
    security->SetIdentity(info.NodeId, info.HomeId);

    // The nodes the stick holds, with what the stick knows of each.
    std::map<uint8_t, ZWaveNode> found;
    for (uint8_t id : info.Nodes) {
        ZWaveNode node;
        node.HomeId = info.HomeId;
        node.NodeId = id;
        if (id == info.NodeId) {
            node.NodeType = ZWaveNodeType::Controller;
            node.IsListening = true;
            node.IsReady = true;
            node.ManufacturerId = info.Manufacturer;
            node.ManufacturerName = ManufacturerName(info.Manufacturer);
            node.ProductName = info.Library;
        } else {
            ReadProtocolInfo(node);
        }
        found[id] = std::move(node);
    }
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        if (sameNetwork) {
            // A reconnect: keep what the nodes told us before the stick went.
            for (auto& [id, node] : found) {
                auto old = nodes.find(id);
                if (old == nodes.end()) continue;
                node.Name = old->second.Name;
                node.Location = old->second.Location;
                node.Values = old->second.Values;
                node.CommandClasses = old->second.CommandClasses;
                node.ManufacturerId = old->second.ManufacturerId;
                node.ManufacturerName = old->second.ManufacturerName;
                node.ProductTypeId = old->second.ProductTypeId;
                node.ProductIdNum = old->second.ProductIdNum;
                node.ProductType = old->second.ProductType;
                node.ProductId = old->second.ProductId;
                node.IsReady = old->second.IsReady;
            }
        }
        nodes = found;
    }
    // The network's keys, and which of them each node holds.
    if (securityHome != info.HomeId) {
        LoadSecurityState();
        securityHome = info.HomeId;
    }
    ApplySecurityState();
    for (const auto& [id, node] : found) {
        if (id != info.NodeId) EnsureDeviceObject(node);
    }
    portLost = false;
    return true;
}

void ZWaveProtocol::ReadProtocolInfo(ZWaveNode& node) {
    // Called without nodesMutex, on a node the caller holds a copy of.
    if (!controller) return;
    std::vector<uint8_t> r;
    if (controller->Request(F::GetNodeProtocolInfo, {node.NodeId}, &r) && r.size() >= 6) {
        node.IsListening = (r[0] & 0x80) != 0;
        node.IsRouting = (r[0] & 0x40) != 0;
        node.IsFrequentListening = (r[1] & 0x60) != 0;   // 250 ms or 1000 ms wake-up beam
        node.IsBeaming = (r[1] & 0x10) != 0;
        node.BasicType = r[3];
        node.GenericType = r[4];
        node.SpecificType = r[5];
        switch (r[3]) {
            case 0x01: node.NodeType = ZWaveNodeType::Controller; break;
            case 0x02: node.NodeType = ZWaveNodeType::StaticController; break;
            case 0x03: node.NodeType = ZWaveNodeType::Slave; break;
            case 0x04: node.NodeType = ZWaveNodeType::RoutingSlave; break;
            default: break;
        }
        if (node.CommandClasses.empty()) {
            node.CommandClasses = ExpectedClasses(node.GenericType, !node.IsListening && !node.IsFrequentListening);
        }
    }
    if (controller->Request(F::IsFailedNode, {node.NodeId}, &r) && !r.empty()) node.IsFailed = r[0] != 0;
    // Neighbours: 29 bytes, one bit per node id.
    if (controller->Request(F::GetRoutingInfo, {node.NodeId, 0, 0, 0x03}, &r) && r.size() >= 29) {
        node.Neighbors.clear();
        for (size_t i = 0; i < 29; ++i) {
            for (int bit = 0; bit < 8; ++bit) {
                if (r[i] & (1 << bit)) node.Neighbors.push_back(static_cast<uint8_t>(i * 8 + bit + 1));
            }
        }
    }
}

bool ZWaveProtocol::Initialize() {
    if (initialized) return true;
    if (!OpenController()) return false;

    stopWorker = false;
    lastPoll = Clock::now();
    responder = std::thread(&ZWaveProtocol::ResponderLoop, this);
    worker = std::thread(&ZWaveProtocol::WorkerLoop, this);
    initialized = true;
    networkReady = true;

    // Mains-powered and frequently listening nodes answer now; a sleeping
    // node is read when it next wakes up.
    std::vector<uint8_t> awake;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        for (const auto& [id, node] : nodes) {
            if (id != controllerNodeId && (node.IsListening || node.IsFrequentListening) && !node.IsFailed) {
                awake.push_back(id);
            }
        }
    }
    for (uint8_t id : awake) Post([this, id] { InterviewNode(id, false); });
    return true;
}

void ZWaveProtocol::Shutdown() {
    if (!initialized && !controller) return;
    if (including && controller) controller->Send(F::AddNodeToNetwork, {0x05, 0x00}, false);
    if (excluding && controller) controller->Send(F::RemoveNodeFromNetwork, {0x05, 0x00}, false);
    including = false;
    excluding = false;

    stopWorker = true;
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        pinAnswered = true;   // a PIN still asked for is not coming
        pinValue.clear();
    }
    securityEvent.notify_all();
    responderReady.notify_all();
    workReady.notify_all();
    if (bootstrapThread.joinable()) bootstrapThread.join();
    if (responder.joinable()) responder.join();
    if (worker.joinable()) worker.join();
    {
        std::lock_guard<std::mutex> lock(workMutex);
        work.clear();
    }
    if (controller) controller->Close();
    controller.reset();
    {
        std::lock_guard<std::mutex> lock(responderMutex);
        responderWork.clear();
    }
    // Nothing is sent any more: the S2 sequence numbers each secure node last
    // had from us go into the keys file, so the next start carries on past them.
    bool anySecure = false;
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        for (const auto& [id, entry] : storedSecurity)
            if (entry.Granted != 0) { anySecure = true; break; }
    }
    if (anySecure) SaveSecurityState();
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        securityInbox.clear();
        s0PeerNonces.clear();
        s0NonceWaiting.clear();
        s2NonceArrived.clear();
        s2NonceWaiting.clear();
        lastSecureSend.clear();
        storedSecurity.clear();
        bootstrapNode = 0;
        bootstrapClasses.clear();
        pinWaiting = false;
        pinAnswered = false;
        presetPin.clear();
    }
    security = std::make_unique<ZWaveSecurity::SecurityManager>();
    securityHome = 0;
    bootstrapping = false;

    {
        std::lock_guard<std::mutex> lock(devicesMutex);
        deviceObjects.clear();
    }
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        nodes.clear();
        wakeUpQueue.clear();
        missedReplies.clear();
        configSizes.clear();
        associations.clear();
        polledValues.clear();
        nodeInfoAnswer.clear();
        touchedValues.clear();
    }
    homeId = 0;
    controllerNodeId = 0;
    initialized = false;
    networkReady = false;
}

std::string ZWaveProtocol::GetVersion() const {
    if (!controllerInfo.Library.empty()) return "2.1.0 (" + controllerInfo.Library + ")";
    return "2.1.0";
}

// ============================================================================
// DISCOVERY AND PAIRING
// ============================================================================

bool ZWaveProtocol::StartDiscovery(int timeoutSeconds) {
    if (!initialized) return false;
    {
        std::lock_guard<std::mutex> lock(discoveredMutex);
        discoveredDevices.clear();
    }
    // Finding a Z-Wave device is including it: there is nothing to see of a
    // device until it has joined the controller's network.
    if (!StartPairing(timeoutSeconds)) return false;
    discovering = true;
    return true;
}

void ZWaveProtocol::StopDiscovery() {
    if (!discovering) return;
    StopPairing();
    discovering = false;
}

std::vector<SmartHomeDeviceInfo> ZWaveProtocol::GetDiscoveredDevices() const {
    std::lock_guard<std::mutex> lock(discoveredMutex);
    return discoveredDevices;
}

bool ZWaveProtocol::PairDevice(const std::string&, const std::map<std::string, std::string>& params) {
    if (!initialized) return false;
    ZWaveInclusionMode mode = ZWaveInclusionMode::Normal;
    auto it = params.find("mode");
    if (it != params.end() && it->second == "nwi") mode = ZWaveInclusionMode::NetworkWide;
    // The S2 PIN of the device about to join, when the person has it at hand:
    // "pin" (five digits) or "dsk" (the whole key; its first group is the PIN).
    std::string pin;
    for (const char* key : {"pin", "dsk"}) {
        auto p = params.find(key);
        if (p == params.end()) continue;
        for (char ch : p->second) {
            if (ch >= '0' && ch <= '9') pin += ch;
            else if (ch == '-') break;
        }
        if (!pin.empty()) break;
    }
    if (pin.size() == 5) {
        std::lock_guard<std::mutex> lock(securityMutex);
        presetPin = pin;
    }
    return StartInclusion(mode, true);
}

bool ZWaveProtocol::UnpairDevice(const std::string& deviceId) {
    if (!initialized) return false;
    const uint8_t nodeId = ParseNodeId(deviceId);
    // A node that no longer answers can be removed without it; one that
    // answers has to be excluded, which takes a press of its own button.
    if (nodeId != 0 && IsNodeFailed(nodeId)) return RemoveFailedNode(nodeId);
    return StartExclusion();
}

bool ZWaveProtocol::StartPairing(int timeoutSeconds) {
    if (!StartInclusion(ZWaveInclusionMode::NetworkWide, false)) return false;
    pairingDeadline = Clock::now() + std::chrono::seconds(timeoutSeconds > 0 ? timeoutSeconds : kDefaultPairingSeconds);
    return true;
}

void ZWaveProtocol::StopPairing() {
    if (including) StopInclusion();
    if (excluding) StopExclusion();
    // A PIN still being asked for: the person gave up.
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        if (pinWaiting) {
            pinValue.clear();
            pinAnswered = true;
        }
    }
    securityEvent.notify_all();
}

// ============================================================================
// COMMANDS
// ============================================================================

bool ZWaveProtocol::SendCommand(const std::string& deviceId, const std::string& command,
                                const std::map<std::string, std::string>& params) {
    if (!initialized) return false;
    const uint8_t nodeId = ParseNodeId(deviceId);
    ZWaveNode node;
    if (nodeId == 0 || !CopyNode(nodeId, node)) return false;
    auto has = [&](CC cc) { return node.CommandClasses.count(cc) > 0; };
    double number = 0.0;
    uint8_t instance = 1;
    if (ParamNumber(params, "instance", number) && number >= 1 && number <= 127) {
        instance = static_cast<uint8_t>(number);
    }

    auto switchTo = [&](bool on) {
        if (has(CC::SwitchMultilevel)) {
            return SetValueOnNode(nodeId, CC::SwitchMultilevel, instance, 0, on ? 0xFF : 0, "");
        }
        if (has(CC::SwitchBinary)) return SetValueOnNode(nodeId, CC::SwitchBinary, instance, 0, on ? 1 : 0, "");
        return SetValueOnNode(nodeId, CC::Basic, instance, 0, on ? 0xFF : 0, "");
    };
    auto isOn = [&]() {
        for (const auto& [id, value] : node.Values) {
            if (value.CommandClass == CC::SwitchMultilevel && value.Index == 0) return value.ByteValue > 0;
            if (value.CommandClass == CC::SwitchBinary && value.Index == 0) return value.BoolValue;
        }
        return false;
    };
    // Brightness on the home's 0-255 scale to a Z-Wave level of 1-99.
    auto levelFrom255 = [](double v) {
        const double clamped = std::clamp(v, 0.0, 255.0);
        int level = static_cast<int>(std::lround(clamped * 99.0 / 255.0));
        if (clamped > 0 && level == 0) level = 1;
        return level;
    };

    if (command == "turnOn" || command == "on") return switchTo(true);
    if (command == "turnOff" || command == "off") return switchTo(false);
    if (command == "toggle") return switchTo(!isOn());

    if (command == "setBrightness") {
        if (!ParamNumber(params, "level", number) && !ParamNumber(params, "brightness", number)) return false;
        if (!has(CC::SwitchMultilevel)) return switchTo(number > 0);
        return SetValueOnNode(nodeId, CC::SwitchMultilevel, instance, 0, levelFrom255(number), "");
    }
    if (command == "setLevel") {
        if (!ParamNumber(params, "level", number)) return false;
        return SetLevel(nodeId, static_cast<uint8_t>(std::clamp(number, 0.0, 255.0)), instance);
    }
    if (command == "setLight") {
        auto on = params.find("on");
        if (on != params.end() && on->second == "false") return switchTo(false);
        bool ok = true;
        if (ParamNumber(params, "brightness", number) && number > 0 && has(CC::SwitchMultilevel)) {
            ok = SetValueOnNode(nodeId, CC::SwitchMultilevel, instance, 0, levelFrom255(number), "");
        } else {
            ok = switchTo(true);
        }
        double r = 0, g = 0, b = 0;
        if (has(CC::SwitchColor) && ParamNumber(params, "r", r) && ParamNumber(params, "g", g) &&
            ParamNumber(params, "b", b) && r + g + b > 0) {
            ok = SetColor(nodeId, static_cast<uint8_t>(std::clamp(r, 0.0, 255.0)),
                          static_cast<uint8_t>(std::clamp(g, 0.0, 255.0)),
                          static_cast<uint8_t>(std::clamp(b, 0.0, 255.0)), 0) && ok;
        }
        return ok;
    }
    if (command == "setColor") {
        double r = 255, g = 255, b = 255, w = 0;
        if (!ParamNumber(params, "r", r)) ParamNumber(params, "red", r);
        if (!ParamNumber(params, "g", g)) ParamNumber(params, "green", g);
        if (!ParamNumber(params, "b", b)) ParamNumber(params, "blue", b);
        ParamNumber(params, "white", w);
        auto byte = [](double v) { return static_cast<uint8_t>(std::clamp(v, 0.0, 255.0)); };
        return SetColor(nodeId, byte(r), byte(g), byte(b), byte(w));
    }
    if (command == "lock") return LockDoor(nodeId);
    if (command == "unlock") return UnlockDoor(nodeId);
    if (command == "setMode" || command == "setThermostatMode") {
        auto mode = params.find("mode");
        if (mode == params.end()) return false;
        return SetThermostatMode(nodeId, mode->second);
    }
    if (command == "setFanMode") {
        auto mode = params.find("mode");
        if (mode == params.end()) return false;
        return SetThermostatFanMode(nodeId, mode->second);
    }
    if (command == "setTargetTemp" || command == "setSetpoint") {
        if (!ParamNumber(params, "temperature", number)) return false;
        double type = 1;
        if (!ParamNumber(params, "type", type)) {
            // The setpoint the thermostat is working to: cooling in cool mode.
            for (const auto& [id, value] : node.Values) {
                if (value.CommandClass == CC::ThermostatMode && value.ListSelection >= 0 &&
                    value.ListSelection < static_cast<int>(value.ListItems.size()) &&
                    value.ListItems[value.ListSelection] == "cool") {
                    type = 2;
                }
            }
        }
        return SetThermostatSetpoint(nodeId, static_cast<float>(number), static_cast<uint8_t>(type));
    }
    if (command == "open") return SetValueOnNode(nodeId, CC::SwitchMultilevel, instance, 0, 99, "");
    if (command == "close") return SetValueOnNode(nodeId, CC::SwitchMultilevel, instance, 0, 0, "");
    if (command == "stop") {
        if (!SendToNode(nodeId, ZWaveCC::SwitchMultilevelStopChange(), instance > 1 ? instance : 0)) return false;
        ConfirmLater(nodeId, ZWaveCC::SwitchMultilevelGet(), 500);
        return true;
    }
    if (command == "setPosition") {
        if (!ParamNumber(params, "position", number)) return false;
        const int level = static_cast<int>(std::lround(std::clamp(number, 0.0, 100.0) * 99.0 / 100.0));
        return SetValueOnNode(nodeId, CC::SwitchMultilevel, instance, 0, level, "");
    }
    if (command == "refresh") return RefreshNodeInfo(nodeId);
    if (command == "heal") return HealNode(nodeId, true);
    if (command == "readConfig") return RequestAllConfigParams(nodeId);
    if (command == "replaceFailed") return ReplaceFailedNode(nodeId);
    if (command == "setConfig") {
        double param = 0, size = 4;
        if (!ParamNumber(params, "param", param) || !ParamNumber(params, "value", number)) return false;
        ParamNumber(params, "size", size);
        return SetConfigParam(nodeId, static_cast<uint8_t>(param), static_cast<int32_t>(number),
                              static_cast<uint8_t>(size));
    }
    if (command == "wakeup" || command == "ping") {
        return IsAsleep(nodeId) || Deliver(nodeId, ZWaveCC::NoOperationFrame());
    }
    return false;
}

bool ZWaveProtocol::GetDeviceState(const std::string& deviceId,
                                   std::map<std::string, std::string>& state) {
    if (!initialized) return false;
    const uint8_t nodeId = ParseNodeId(deviceId);
    if (nodeId == 0) return false;

    std::lock_guard<std::mutex> lock(nodesMutex);
    auto it = nodes.find(nodeId);
    if (it == nodes.end()) return false;
    const ZWaveNode& node = it->second;

    state["nodeId"] = std::to_string(nodeId);
    state["online"] = !node.IsFailed && !portLost ? "true" : "false";
    state["failed"] = node.IsFailed ? "true" : "false";
    state["awake"] = node.IsAwake ? "true" : "false";
    state["listening"] = node.IsListening ? "true" : "false";

    for (const auto& [valueId, value] : node.Values) {
        if (!value.IsSet) continue;
        switch (value.CommandClass) {
            case CC::SwitchBinary:
                if (value.Index == 0) state["on"] = value.BoolValue ? "true" : "false";
                break;
            case CC::SwitchMultilevel:
                if (value.Index == 0) {
                    state["level"] = std::to_string(value.ByteValue);
                    state["brightness"] = std::to_string(value.ByteValue);
                }
                break;
            case CC::SwitchColor:
                if (value.Label == "Red") state["red"] = std::to_string(value.ByteValue);
                else if (value.Label == "Green") state["green"] = std::to_string(value.ByteValue);
                else if (value.Label == "Blue") state["blue"] = std::to_string(value.ByteValue);
                else if (value.Label == "White") state["white"] = std::to_string(value.ByteValue);
                break;
            case CC::DoorLock:
                if (value.Index == 0) state["locked"] = value.BoolValue ? "true" : "false";
                break;
            case CC::ThermostatMode:
                if (value.ListSelection >= 0 && value.ListSelection < static_cast<int>(value.ListItems.size())) {
                    state["thermostatMode"] = value.ListItems[value.ListSelection];
                }
                break;
            case CC::ThermostatSetpoint:
                state["setpoint_" + std::to_string(value.Index)] = std::to_string(value.DecimalValue);
                if (value.Index == 1) state["targetTemp"] = std::to_string(value.DecimalValue);
                break;
            case CC::ThermostatOperatingState:
                if (value.ListSelection >= 0 && value.ListSelection < static_cast<int>(value.ListItems.size())) {
                    state["operatingState"] = value.ListItems[value.ListSelection];
                }
                break;
            case CC::SensorMultilevel:
                state["sensor_" + value.Label] = std::to_string(value.DecimalValue);
                if (value.Label == "Temperature") state["currentTemp"] = std::to_string(value.DecimalValue);
                else if (value.Label == "Relative Humidity") state["humidity"] = std::to_string(static_cast<int>(value.DecimalValue));
                else if (value.Label == "Luminance") state["luminance"] = std::to_string(value.DecimalValue);
                else if (value.Label == "Power") state["power"] = std::to_string(value.DecimalValue);
                break;
            case CC::SensorBinary:
                state["sensor_" + value.Label] = value.BoolValue ? "detected" : "clear";
                if (value.Label == "Motion") state["motion"] = value.BoolValue ? "detected" : "clear";
                else if (value.Label == "Door/Window") state["contact"] = value.BoolValue ? "open" : "closed";
                break;
            case CC::Battery:
                if (value.Index == 0) state["battery"] = std::to_string(value.ByteValue);
                break;
            case CC::Meter:
                state["meter_" + value.Label] = std::to_string(value.DecimalValue);
                if (value.Label == "Energy") state["energy"] = std::to_string(value.DecimalValue);
                else if (value.Label == "Power") state["power"] = std::to_string(value.DecimalValue);
                break;
            case CC::Alarm:
                state["alarm_" + std::to_string(value.Index)] = value.BoolValue ? "active" : "clear";
                break;
            default:
                break;
        }
    }
    return true;
}

std::vector<SmartHomeDeviceInfo> ZWaveProtocol::GetPairedDevices() {
    std::vector<SmartHomeDeviceInfo> devices;
    std::lock_guard<std::mutex> lock(nodesMutex);
    for (const auto& [nodeId, node] : nodes) {
        if (nodeId == controllerNodeId) continue;
        devices.push_back(ConvertToDeviceInfo(node));
    }
    return devices;
}

// ============================================================================
// CONTROLLER MANAGEMENT
// ============================================================================

void ZWaveProtocol::SetControllerPath(const std::string& path) {
    if (initialized) return;
    controllerPath = path;
    controllerPathChosen = !path.empty();
}

void ZWaveProtocol::SetConfigPath(const std::string& path) {
    if (!initialized) configPath = path;
}

void ZWaveProtocol::SetUserPath(const std::string& path) {
    if (initialized) return;
    userPath = path;
    SetSecurityStoragePath(path);
}

std::string ZWaveProtocol::GetOpenPort() const {
    return controller && controller->IsOpen() ? controller->Port() : std::string();
}

bool ZWaveProtocol::IsPrimaryController() const {
    // Bit 0 of the capabilities: this controller is a secondary one.
    return initialized && (controllerInfo.Capabilities & 0x01) == 0;
}

bool ZWaveProtocol::IsStaticUpdateController() const {
    return initialized && (controllerInfo.Capabilities & 0x10) != 0;
}

bool ZWaveProtocol::SoftResetController() {
    if (!initialized || !controller) return false;
    // The stick restarts and keeps its network; it does not answer this.
    return controller->Send(F::SoftReset, {}, false) != 0;
}

bool ZWaveProtocol::HardResetController() {
    if (!initialized || !controller) return false;
    // SET_DEFAULT wipes the stick: a new home id and no nodes. Every device
    // included before has to be reset and included again.
    std::vector<uint8_t> callback;
    if (!controller->RequestWithCallback(F::SetDefault, {}, false, &callback, 10000)) return false;
    std::vector<uint8_t> gone;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        for (const auto& [id, node] : nodes) {
            if (id != controllerNodeId) gone.push_back(id);
        }
    }
    for (uint8_t id : gone) ForgetNode(id);
    ZWaveSerial::ControllerInfo info;
    if (controller->ReadInfo(info)) {
        controllerInfo = info;
        homeId = info.HomeId;
        controllerNodeId = info.NodeId;
    }
    return true;
}

// ============================================================================
// NODE MANAGEMENT
// ============================================================================

bool ZWaveProtocol::StartInclusion(ZWaveInclusionMode mode, bool) {
    if (!initialized || !controller) return false;
    // One device at a time: the last one may still be getting its keys (or
    // waiting for its PIN).
    if (bootstrapping) return false;
    if (excluding) StopExclusion();
    // Any node, at high power; network-wide inclusion reaches nodes that are
    // out of the stick's direct range. A node that asks for S0 or S2 is
    // handed its keys once it has joined.
    uint8_t modeByte = 0x01 | 0x80;
    if (mode == ZWaveInclusionMode::NetworkWide) modeByte |= 0x40;
    // Cleared before the request: the stick's answers may come at once.
    pairingNode = 0;
    if (controller->Send(F::AddNodeToNetwork, {modeByte}, true) == 0) return false;
    including = true;
    pairingDeadline = Clock::now() + std::chrono::seconds(kDefaultPairingSeconds);
    controllerState = ZWaveControllerState::Starting;
    return true;
}

bool ZWaveProtocol::StopInclusion() {
    if (!initialized || !controller) return false;
    const bool sent = controller->Send(F::AddNodeToNetwork, {0x05, 0x00}, false) != 0;
    including = false;
    replacingNode = 0;   // a replacement waiting for its device stops the same way
    controllerState = ZWaveControllerState::Normal;
    return sent;
}

bool ZWaveProtocol::StartExclusion() {
    if (!initialized || !controller) return false;
    if (including) StopInclusion();
    pairingNode = 0;
    if (controller->Send(F::RemoveNodeFromNetwork, {0x01 | 0x80 | 0x40}, true) == 0) return false;
    excluding = true;
    pairingDeadline = Clock::now() + std::chrono::seconds(kDefaultPairingSeconds);
    controllerState = ZWaveControllerState::Starting;
    return true;
}

bool ZWaveProtocol::StopExclusion() {
    if (!initialized || !controller) return false;
    const bool sent = controller->Send(F::RemoveNodeFromNetwork, {0x05, 0x00}, false) != 0;
    excluding = false;
    controllerState = ZWaveControllerState::Normal;
    return sent;
}

bool ZWaveProtocol::IsNodeFailed(uint8_t nodeId) const {
    std::lock_guard<std::mutex> lock(nodesMutex);
    auto it = nodes.find(nodeId);
    return it != nodes.end() && it->second.IsFailed;
}

bool ZWaveProtocol::RemoveFailedNode(uint8_t nodeId) {
    if (!initialized || !controller) return false;
    // The controller checks the node really is gone before it lets go of it;
    // the callback says whether it did (1 = removed).
    std::vector<uint8_t> callback;
    if (!controller->RequestWithCallback(F::RemoveFailedNode, {nodeId}, false, &callback, 20000)) return false;
    if (callback.empty() || callback[0] != 0x01) return false;
    ForgetNode(nodeId);
    return true;
}

bool ZWaveProtocol::ReplaceFailedNode(uint8_t nodeId) {
    if (!initialized || !controller || nodeId == 0 || nodeId == controllerNodeId) return false;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        if (!nodes.count(nodeId)) return false;
    }
    if (replacingNode != 0) return false;   // one at a time
    if (including) StopInclusion();
    uint8_t idle = 0;
    if (!replacingNode.compare_exchange_strong(idle, nodeId)) return false;
    // The controller makes sure the node is gone before it gives its id away.
    // Its first callback: 3 waiting for the new device's inclusion button,
    // 0 the node answered after all (it is not failed), 5 it would not start.
    // The Response carries no news the callback does not (0 is "started"),
    // so only the callback is read.
    std::vector<uint8_t> callback;
    const bool asked = controller->RequestWithCallback(F::ReplaceFailedNode, {nodeId}, false, &callback, kReplaceStartMs);
    if (!asked || callback.empty() || callback[0] != 0x03) {
        replacingNode = 0;
        if (asked && !callback.empty() && callback[0] == 0x00) {
            bool changed = false;
            {
                std::lock_guard<std::mutex> lock(nodesMutex);
                auto it = nodes.find(nodeId);
                if (it != nodes.end() && it->second.IsFailed) { it->second.IsFailed = false; changed = true; }
                missedReplies[nodeId] = 0;
            }
            if (changed) NotifyUpdate(nodeId);
        }
        return false;
    }
    controllerState = ZWaveControllerState::Waiting;
    Post([this, nodeId] {
        if (replacingNode == nodeId && onControllerState) {
            onControllerState(ZWaveControllerState::Waiting, "Press the new device's inclusion button");
        }
    });
    return true;
}

void ZWaveProtocol::HandleReplaceFailedNode(const std::vector<uint8_t>& payload) {
    // Callback id, status: 4 the new device has the id, 5 it did not join.
    if (payload.size() < 2) return;
    const uint8_t nodeId = replacingNode.load();
    if (nodeId == 0) return;
    if (payload[1] == 0x04) {
        Post([this, nodeId] { FinishReplacement(nodeId); });
    } else if (payload[1] == 0x05) {
        replacingNode = 0;
        Post([this] {
            controllerState = ZWaveControllerState::Failed;
            if (onControllerState) onControllerState(ZWaveControllerState::Failed, "Replacing the device failed");
            if (onInclusionResult) onInclusionResult(false, 0, "Replacing the device failed");
        });
    }
}

void ZWaveProtocol::FinishReplacement(uint8_t nodeId) {
    // The same node id on a new device: nothing the old one said holds, its
    // keys least of all. The person's name for it stays.
    ZWaveNode fresh;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it != nodes.end()) {
            fresh.Name = it->second.Name;
            fresh.Location = it->second.Location;
        }
        wakeUpQueue.erase(nodeId);
        missedReplies.erase(nodeId);
        associations.erase(nodeId);
        nodeInfoAnswer.erase(nodeId);
        configWalkOnWake.erase(nodeId);
        configWalking.erase(nodeId);
        for (auto c = configSizes.begin(); c != configSizes.end();) c = c->first.first == nodeId ? configSizes.erase(c) : std::next(c);
        for (auto c = configParams.begin(); c != configParams.end();) c = c->first.first == nodeId ? configParams.erase(c) : std::next(c);
    }
    security->ForgetPeer(nodeId);
    bool hadKeys = false;
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        hadKeys = storedSecurity.erase(nodeId) > 0;
        lastSecureSend.erase(nodeId);
    }
    if (hadKeys) SaveSecurityState();
    {
        // A dimmer in place of a switch is another kind of device object.
        std::lock_guard<std::mutex> lock(devicesMutex);
        deviceObjects.erase(nodeId);
    }
    fresh.HomeId = homeId;
    fresh.NodeId = nodeId;
    ReadProtocolInfo(fresh);
    // Freshly included, a battery device stays awake for a while.
    fresh.IsAwake = !fresh.IsListening && !fresh.IsFrequentListening;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        nodes[nodeId] = fresh;
    }
    // Its command classes, before anything else: whether it asks for keys.
    std::vector<uint8_t> r;
    if (controller && controller->Request(F::RequestNodeInfo, {nodeId}, &r) && !r.empty() && r[0] != 0) {
        std::unique_lock<std::mutex> lock(nodesMutex);
        nodeInfoArrived.wait_for(lock, std::chrono::milliseconds(kNodeInfoTimeoutMs),
                                 [&] { return nodeInfoAnswer.count(nodeId) > 0 || stopWorker.load(); });
    }
    replacingNode = 0;
    controllerState = ZWaveControllerState::Completed;
    if (onControllerState) onControllerState(ZWaveControllerState::Completed, "Device replaced");
    FinishInclusion(nodeId, true);
}

bool ZWaveProtocol::RequestNodeNeighborUpdate(uint8_t nodeId) {
    if (!initialized || !controller) return false;
    return controller->Send(F::RequestNodeNeighborUpdate, {nodeId}, true) != 0;
}

bool ZWaveProtocol::RefreshNodeInfo(uint8_t nodeId) {
    if (!initialized) return false;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        if (!nodes.count(nodeId)) return false;
    }
    Post([this, nodeId] {
        if (IsAsleep(nodeId)) return;   // read at its next wake-up instead
        InterviewNode(nodeId, false);
    });
    return true;
}

bool ZWaveProtocol::RequestAllConfigParams(uint8_t nodeId) {
    if (!initialized) return false;
    ZWaveNode node;
    if (!CopyNode(nodeId, node) || !node.CommandClasses.count(CC::Configuration)) return false;
    if (IsAsleep(nodeId)) {
        // One question per wake-up would take days: the walk runs while it is awake.
        std::lock_guard<std::mutex> lock(nodesMutex);
        configWalkOnWake.insert(nodeId);
        return true;
    }
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        configWalking.insert(nodeId);
    }
    Post([this, nodeId] { WalkConfigParams(nodeId); });
    return true;
}

void ZWaveProtocol::WalkConfigParams(uint8_t nodeId) {
    // Version 3 and later list their own parameters: Properties Get 0 names
    // the first, and each answer names the one after it. A node that does not
    // answer has an older version, whose parameters only its manual lists.
    const auto key = [nodeId](uint16_t parameter) { return std::make_pair(nodeId, parameter); };
    // Sends `get`, then waits (nodesMutex held while it looks) for `answered`.
    auto askAndWait = [&](const std::vector<uint8_t>& get, const std::function<bool()>& answered) {
        if (!SendToNode(nodeId, get)) return false;
        std::unique_lock<std::mutex> lock(nodesMutex);
        configEvent.wait_for(lock, std::chrono::milliseconds(kConfigAnswerMs),
                             [&] { return answered() || stopWorker.load(); });
        return answered() && !stopWorker;
    };
    std::set<uint16_t> asked;
    uint16_t parameter = 0;
    for (int step = 0; step < kMaxConfigParams; ++step) {
        {
            std::lock_guard<std::mutex> lock(nodesMutex);
            ConfigParam& entry = configParams[key(parameter)];
            entry.Described = false;
            entry.Name.clear();
            entry.Info.clear();
            entry.NameDone = false;
            entry.InfoDone = false;
            entry.ValueRead = false;
        }
        if (!askAndWait(ZWaveCC::ConfigurationPropertiesGet(parameter),
                        [&] { return configParams[key(parameter)].Described; })) {
            break;
        }
        ConfigParam described;
        {
            std::lock_guard<std::mutex> lock(nodesMutex);
            described = configParams[key(parameter)];
        }
        if (parameter != 0 && described.Size != 0) {
            askAndWait(ZWaveCC::ConfigurationNameGet(parameter), [&] { return configParams[key(parameter)].NameDone; });
            askAndWait(ZWaveCC::ConfigurationInfoGet(parameter), [&] { return configParams[key(parameter)].InfoDone; });
            // Configuration Get takes a one-byte parameter number; the rare
            // parameter above 255 is described but not read.
            if (parameter <= 0xFF) {
                askAndWait(ZWaveCC::ConfigurationGet(static_cast<uint8_t>(parameter)),
                           [&] { return configParams[key(parameter)].ValueRead; });
            }
        }
        asked.insert(parameter);
        if (described.Next == 0 || asked.count(described.Next)) break;
        parameter = described.Next;
    }
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        configWalking.erase(nodeId);
    }
    NotifyUpdate(nodeId);
}

// ===== DEVICE SETTINGS AND FAILED DEVICES (the facade's names) =====

std::vector<SmartHomeDeviceParameter> ZWaveProtocol::GetDeviceParameters(const std::string& deviceId) const {
    std::vector<SmartHomeDeviceParameter> out;
    const uint8_t nodeId = ParseNodeId(deviceId);
    if (nodeId == 0) return out;
    std::lock_guard<std::mutex> lock(nodesMutex);
    auto node = nodes.find(nodeId);
    if (node == nodes.end()) return out;
    for (const auto& [id, v] : node->second.Values) {
        if (v.CommandClass != CC::Configuration || v.Index == 0) continue;
        SmartHomeDeviceParameter p;
        p.Number = v.Index;
        auto described = configParams.find({nodeId, v.Index});
        if (described != configParams.end()) {
            if (described->second.NameDone) p.Name = described->second.Name;
            if (described->second.InfoDone) p.Info = described->second.Info;
            if (described->second.Described && described->second.Size == 0) continue;   // it has no such parameter
        }
        p.HasValue = v.IsSet;
        p.Value = v.IntValue;
        p.HasRange = v.HasRange;
        p.Min = v.MinValue;
        p.Max = v.MaxValue;
        p.Default = v.DefaultValue;
        p.ReadOnly = v.ReadOnly;
        out.push_back(std::move(p));
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.Number < b.Number; });
    return out;
}

bool ZWaveProtocol::RefreshDeviceParameters(const std::string& deviceId, int number) {
    const uint8_t nodeId = ParseNodeId(deviceId);
    if (nodeId == 0 || number < 0 || number > 0xFF) return false;
    if (number == 0) return RequestAllConfigParams(nodeId);
    ZWaveNode node;
    if (!CopyNode(nodeId, node) || !node.CommandClasses.count(CC::Configuration)) return false;
    // A sleeping node's question waits for its wake-up in the queue.
    return RequestConfigParam(nodeId, static_cast<uint8_t>(number));
}

bool ZWaveProtocol::SetDeviceParameter(const std::string& deviceId, int number, int64_t value) {
    const uint8_t nodeId = ParseNodeId(deviceId);
    if (nodeId == 0 || number < 1 || number > 0xFF) return false;
    uint8_t size = 0;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto node = nodes.find(nodeId);
        if (node == nodes.end() || !node->second.CommandClasses.count(CC::Configuration)) return false;
        auto described = configParams.find({nodeId, static_cast<uint16_t>(number)});
        if (described != configParams.end() && described->second.Described) {
            const ConfigParam& p = described->second;
            if (p.Size == 0 || p.ReadOnly || value < p.Min || value > p.Max) return false;
            size = p.Size;
        }
    }
    // Four bytes at most; an unsigned one above 2^31 travels as the same bytes.
    if (value < INT32_MIN || value > UINT32_MAX) return false;
    return SetConfigParam(nodeId, static_cast<uint8_t>(number), static_cast<int32_t>(static_cast<uint32_t>(value)), size);
}

bool ZWaveProtocol::IsReadingDeviceParameters(const std::string& deviceId) const {
    const uint8_t nodeId = ParseNodeId(deviceId);
    std::lock_guard<std::mutex> lock(nodesMutex);
    return nodeId != 0 && (configWalking.count(nodeId) > 0 || configWalkOnWake.count(nodeId) > 0);
}

bool ZWaveProtocol::IsDeviceFailed(const std::string& deviceId) const {
    const uint8_t nodeId = ParseNodeId(deviceId);
    return nodeId != 0 && IsNodeFailed(nodeId);
}

bool ZWaveProtocol::ReplaceFailedDevice(const std::string& deviceId) {
    const uint8_t nodeId = ParseNodeId(deviceId);
    return nodeId != 0 && ReplaceFailedNode(nodeId);
}

const ZWaveNode* ZWaveProtocol::GetNode(uint8_t nodeId) const {
    std::lock_guard<std::mutex> lock(nodesMutex);
    auto it = nodes.find(nodeId);
    return it != nodes.end() ? &it->second : nullptr;
}

std::map<uint8_t, ZWaveNode> ZWaveProtocol::GetAllNodes() const {
    std::lock_guard<std::mutex> lock(nodesMutex);
    return nodes;
}

bool ZWaveProtocol::CopyNode(uint8_t nodeId, ZWaveNode& out) const {
    std::lock_guard<std::mutex> lock(nodesMutex);
    auto it = nodes.find(nodeId);
    if (it == nodes.end()) return false;
    out = it->second;
    return true;
}

SmartHomeDeviceInfo ZWaveProtocol::GetNodeDeviceInfo(uint8_t nodeId) const {
    std::lock_guard<std::mutex> lock(nodesMutex);
    auto it = nodes.find(nodeId);
    if (it == nodes.end()) {
        SmartHomeDeviceInfo info;
        info.DeviceId = MakeDeviceId(nodeId);
        info.Protocol = SmartHomeProtocolType::ZWave;
        return info;
    }
    return ConvertToDeviceInfo(it->second);
}

bool ZWaveProtocol::SetNodeName(uint8_t nodeId, const std::string& name) {
    // Kept here; the home's store keeps the name the person gave.
    std::lock_guard<std::mutex> lock(nodesMutex);
    auto it = nodes.find(nodeId);
    if (it == nodes.end()) return false;
    it->second.Name = name;
    return true;
}

bool ZWaveProtocol::SetNodeLocation(uint8_t nodeId, const std::string& location) {
    std::lock_guard<std::mutex> lock(nodesMutex);
    auto it = nodes.find(nodeId);
    if (it == nodes.end()) return false;
    it->second.Location = location;
    return true;
}

// ============================================================================
// VALUE OPERATIONS
// ============================================================================

const ZWaveValue* ZWaveProtocol::GetValue(uint8_t nodeId, ZWaveCommandClass commandClass,
                                          uint8_t instance, uint16_t index) const {
    std::lock_guard<std::mutex> lock(nodesMutex);
    auto nodeIt = nodes.find(nodeId);
    if (nodeIt == nodes.end()) return nullptr;
    for (const auto& [valueId, value] : nodeIt->second.Values) {
        if (value.CommandClass == commandClass && value.Instance == instance && value.Index == index) {
            return &value;
        }
    }
    return nullptr;
}

bool ZWaveProtocol::SetValueOnNode(uint8_t nodeId, ZWaveCommandClass cc, uint8_t instance, uint16_t index,
                                   double number, const std::string& text) {
    std::vector<uint8_t> command;
    std::vector<uint8_t> confirm;
    ZWaveCC::Report expected;   // what the node will say once it has done it
    using K = ZWaveCC::Report::Kind;
    const auto byteValue = static_cast<uint8_t>(std::clamp(number, 0.0, 255.0));

    switch (cc) {
        case CC::SwitchBinary:
            command = ZWaveCC::SwitchBinarySet(number != 0);
            confirm = ZWaveCC::SwitchBinaryGet();
            expected.What = K::Switch;
            expected.On = number != 0;
            break;
        case CC::SwitchMultilevel:
            command = ZWaveCC::SwitchMultilevelSet(byteValue);
            confirm = ZWaveCC::SwitchMultilevelGet();
            // 0xFF is "the last level", which only the node knows.
            if (byteValue != 0xFF) {
                expected.What = K::Level;
                expected.Level = std::min<int>(byteValue, 99);
            }
            break;
        case CC::Basic:
            command = ZWaveCC::BasicSet(byteValue);
            confirm = ZWaveCC::BasicGet();
            break;
        case CC::DoorLock:
            command = ZWaveCC::DoorLockSet(number != 0);
            confirm = ZWaveCC::DoorLockGet();
            expected.What = K::Lock;
            expected.Locked = number != 0;
            break;
        case CC::ThermostatSetpoint:
            command = ZWaveCC::ThermostatSetpointSet(static_cast<uint8_t>(index), static_cast<float>(number));
            confirm = ZWaveCC::ThermostatSetpointGet(static_cast<uint8_t>(index));
            expected.What = K::Setpoint;
            expected.SensorType = index;
            expected.Value = std::round(number * 10.0) / 10.0;
            break;
        case CC::ThermostatMode: {
            std::string name = text;
            std::transform(name.begin(), name.end(), name.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            const int mode = name.empty() ? static_cast<int>(number) : ZWaveCC::ThermostatModeFromName(name);
            if (mode < 0) return false;
            command = ZWaveCC::ThermostatModeSet(static_cast<uint8_t>(mode));
            confirm = ZWaveCC::ThermostatModeGet();
            expected.What = K::ThermostatMode;
            expected.Mode = mode;
            break;
        }
        case CC::ThermostatFanMode: {
            // "off" stops the fan and keeps its mode for when it is on again.
            // (Thermostat mode 0 is also "off", in any case.)
            const bool off = !text.empty() && ZWaveCC::ThermostatModeFromName(text) == 0;
            int mode = text.empty() ? static_cast<int>(number) : ZWaveCC::ThermostatFanModeFromName(text);
            if (off) {
                mode = 0;
                std::lock_guard<std::mutex> lock(nodesMutex);
                auto it = nodes.find(nodeId);
                if (it != nodes.end()) {
                    for (const auto& [id, value] : it->second.Values) {
                        if (value.CommandClass == CC::ThermostatFanMode && value.IsSet) mode = value.IntValue;
                    }
                }
            }
            if (mode < 0 || mode > 0x0F) return false;
            command = ZWaveCC::ThermostatFanModeSet(static_cast<uint8_t>(mode), off);
            confirm = ZWaveCC::ThermostatFanModeGet();
            expected.What = K::FanMode;
            expected.Mode = mode;
            expected.Off = off;
            break;
        }
        case CC::Configuration: {
            uint8_t size = 0;
            {
                std::lock_guard<std::mutex> lock(nodesMutex);
                auto it = configSizes.find({nodeId, static_cast<uint8_t>(index)});
                if (it != configSizes.end()) size = it->second;
            }
            if (size == 0) size = (number >= -128 && number <= 127) ? 1 : (number >= -32768 && number <= 32767) ? 2 : 4;
            command = ZWaveCC::ConfigurationSet(static_cast<uint8_t>(index), static_cast<int32_t>(number), size);
            confirm = ZWaveCC::ConfigurationGet(static_cast<uint8_t>(index));
            break;
        }
        case CC::WakeUp:
            command = ZWaveCC::WakeUpIntervalSet(static_cast<uint32_t>(std::max(0.0, number)), controllerNodeId);
            confirm = ZWaveCC::WakeUpIntervalGet();
            break;
        default:
            return false;
    }

    if (!SendToNode(nodeId, command, instance > 1 ? instance : 0)) return false;

    // Show it at once; the Get below (or the node's own report) corrects it.
    if (expected.What != K::Nothing) {
        bool changed = false;
        {
            std::lock_guard<std::mutex> lock(nodesMutex);
            auto it = nodes.find(nodeId);
            if (it != nodes.end()) changed = ApplyReport(it->second, static_cast<uint8_t>(cc), instance > 1 ? instance : 0, expected);
        }
        if (changed) NotifyUpdate(nodeId);
    }
    if (!confirm.empty() && !IsAsleep(nodeId)) {
        // A dimmer or a cover takes a moment to get where it was sent.
        const bool moves = cc == CC::SwitchMultilevel;
        ConfirmLater(nodeId, confirm, moves ? 3000 : 800);
    }
    return true;
}

bool ZWaveProtocol::SetValueBool(uint8_t nodeId, ZWaveCommandClass commandClass,
                                 uint8_t instance, uint16_t index, bool value) {
    return SetValueOnNode(nodeId, commandClass, instance, index, value ? 1 : 0, "");
}

bool ZWaveProtocol::SetValueByte(uint8_t nodeId, ZWaveCommandClass commandClass,
                                 uint8_t instance, uint16_t index, uint8_t value) {
    return SetValueOnNode(nodeId, commandClass, instance, index, value, "");
}

bool ZWaveProtocol::SetValueInt(uint8_t nodeId, ZWaveCommandClass commandClass,
                                uint8_t instance, uint16_t index, int32_t value) {
    return SetValueOnNode(nodeId, commandClass, instance, index, value, "");
}

bool ZWaveProtocol::SetValueDecimal(uint8_t nodeId, ZWaveCommandClass commandClass,
                                    uint8_t instance, uint16_t index, float value) {
    return SetValueOnNode(nodeId, commandClass, instance, index, value, "");
}

bool ZWaveProtocol::SetValueList(uint8_t nodeId, ZWaveCommandClass commandClass,
                                 uint8_t instance, uint16_t index, const std::string& selection) {
    return SetValueOnNode(nodeId, commandClass, instance, index, 0, selection);
}

bool ZWaveProtocol::PressButton(uint8_t, ZWaveCommandClass, uint8_t, uint16_t) {
    // Buttons were OpenZWave's own value type; the Serial API has none.
    return false;
}

bool ZWaveProtocol::ReleaseButton(uint8_t, ZWaveCommandClass, uint8_t, uint16_t) {
    return false;
}

bool ZWaveProtocol::RefreshValue(uint8_t nodeId, ZWaveCommandClass commandClass,
                                 uint8_t instance, uint16_t index) {
    if (!initialized) return false;
    std::vector<uint8_t> get;
    switch (commandClass) {
        case CC::Basic: get = ZWaveCC::BasicGet(); break;
        case CC::SwitchBinary: get = ZWaveCC::SwitchBinaryGet(); break;
        case CC::SwitchMultilevel: get = ZWaveCC::SwitchMultilevelGet(); break;
        case CC::SensorBinary: get = ZWaveCC::SensorBinaryGet(); break;
        case CC::SensorMultilevel: get = ZWaveCC::SensorMultilevelGet(); break;
        case CC::Meter: get = ZWaveCC::MeterGet(static_cast<uint8_t>(index & 0x07)); break;
        case CC::Battery: get = ZWaveCC::BatteryGet(); break;
        case CC::DoorLock: get = ZWaveCC::DoorLockGet(); break;
        case CC::ThermostatSetpoint: get = ZWaveCC::ThermostatSetpointGet(static_cast<uint8_t>(index)); break;
        case CC::ThermostatMode: get = ZWaveCC::ThermostatModeGet(); break;
        case CC::ThermostatFanMode: get = ZWaveCC::ThermostatFanModeGet(); break;
        case CC::ThermostatFanState: get = ZWaveCC::ThermostatFanStateGet(); break;
        case CC::Configuration: get = ZWaveCC::ConfigurationGet(static_cast<uint8_t>(index)); break;
        case CC::WakeUp: get = ZWaveCC::WakeUpIntervalGet(); break;
        default: return false;
    }
    return SendToNode(nodeId, get, instance > 1 ? instance : 0);
}

// ============================================================================
// DEVICE COMMANDS
// ============================================================================

bool ZWaveProtocol::SwitchOn(uint8_t nodeId, uint8_t instance) {
    return SetValueOnNode(nodeId, CC::SwitchBinary, instance, 0, 1, "");
}

bool ZWaveProtocol::SwitchOff(uint8_t nodeId, uint8_t instance) {
    return SetValueOnNode(nodeId, CC::SwitchBinary, instance, 0, 0, "");
}

bool ZWaveProtocol::SetLevel(uint8_t nodeId, uint8_t level, uint8_t instance) {
    // 0-99, with 255 meaning "restore the last level".
    if (level > 99 && level != 255) level = 99;
    return SetValueOnNode(nodeId, CC::SwitchMultilevel, instance, 0, level, "");
}

bool ZWaveProtocol::SetThermostatSetpoint(uint8_t nodeId, float temperature, uint8_t setpointType) {
    return SetValueOnNode(nodeId, CC::ThermostatSetpoint, 1, setpointType, temperature, "");
}

bool ZWaveProtocol::SetThermostatMode(uint8_t nodeId, const std::string& mode) {
    return SetValueOnNode(nodeId, CC::ThermostatMode, 1, 0, 0, mode);
}

bool ZWaveProtocol::SetThermostatFanMode(uint8_t nodeId, const std::string& mode) {
    return SetValueOnNode(nodeId, CC::ThermostatFanMode, 1, 0, 0, mode);
}

bool ZWaveProtocol::LockDoor(uint8_t nodeId) {
    return SetValueOnNode(nodeId, CC::DoorLock, 1, 0, 1, "");
}

bool ZWaveProtocol::UnlockDoor(uint8_t nodeId) {
    return SetValueOnNode(nodeId, CC::DoorLock, 1, 0, 0, "");
}

bool ZWaveProtocol::SetColor(uint8_t nodeId, uint8_t red, uint8_t green, uint8_t blue, uint8_t white) {
    if (!initialized) return false;
    if (!SendToNode(nodeId, ZWaveCC::SwitchColorSet(red, green, blue, white))) return false;
    // Colour reports are per component and rarely sent; keep what was set.
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it != nodes.end()) {
            const struct { uint16_t index; const char* label; uint8_t value; } parts[] = {
                {0, "White", white}, {2, "Red", red}, {3, "Green", green}, {4, "Blue", blue}};
            for (const auto& part : parts) {
                ZWaveValue& v = Slot(it->second, CC::SwitchColor, 1, part.index, ZWaveValueType::Byte, part.label, "");
                v.ByteValue = part.value;
                v.IsSet = true;
            }
        }
    }
    NotifyUpdate(nodeId);
    return true;
}

// ============================================================================
// ASSOCIATION GROUPS
// ============================================================================

std::vector<ZWaveAssociationGroup> ZWaveProtocol::GetAssociationGroups(uint8_t nodeId) const {
    std::vector<ZWaveAssociationGroup> groups;
    std::lock_guard<std::mutex> lock(nodesMutex);
    auto it = associations.find(nodeId);
    if (it != associations.end()) {
        for (const auto& [index, group] : it->second) groups.push_back(group);
    }
    return groups;
}

bool ZWaveProtocol::AddAssociation(uint8_t nodeId, uint8_t groupIndex, uint8_t targetNodeId) {
    if (!initialized || !SendToNode(nodeId, ZWaveCC::AssociationSet(groupIndex, targetNodeId))) return false;
    ConfirmLater(nodeId, ZWaveCC::AssociationGet(groupIndex), 500);
    return true;
}

bool ZWaveProtocol::RemoveAssociation(uint8_t nodeId, uint8_t groupIndex, uint8_t targetNodeId) {
    if (!initialized || !SendToNode(nodeId, ZWaveCC::AssociationRemove(groupIndex, targetNodeId))) return false;
    ConfirmLater(nodeId, ZWaveCC::AssociationGet(groupIndex), 500);
    return true;
}

// ============================================================================
// CONFIGURATION
// ============================================================================

bool ZWaveProtocol::SetConfigParam(uint8_t nodeId, uint8_t paramId, int32_t value, uint8_t size) {
    if (!initialized) return false;
    if (size == 1 || size == 2 || size == 4) {
        std::lock_guard<std::mutex> lock(nodesMutex);
        configSizes[{nodeId, paramId}] = size;
    }
    return SetValueOnNode(nodeId, CC::Configuration, 1, paramId, value, "");
}

bool ZWaveProtocol::RequestConfigParam(uint8_t nodeId, uint8_t paramId) {
    return initialized && SendToNode(nodeId, ZWaveCC::ConfigurationGet(paramId));
}

// ============================================================================
// NETWORK OPERATIONS
// ============================================================================

bool ZWaveProtocol::HealNetwork(bool) {
    if (!initialized) return false;
    // One node at a time, a few seconds apart: each update floods the mesh.
    std::vector<uint8_t> listening;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        for (const auto& [id, node] : nodes) {
            if (id != controllerNodeId && node.IsListening && !node.IsFailed) listening.push_back(id);
        }
    }
    int delay = 0;
    for (uint8_t id : listening) {
        Post([this, id] { RequestNodeNeighborUpdate(id); }, delay);
        delay += 5000;
    }
    return true;
}

bool ZWaveProtocol::HealNode(uint8_t nodeId, bool) {
    return RequestNodeNeighborUpdate(nodeId);
}

ZWaveNetworkStats ZWaveProtocol::GetNetworkStats() const {
    ZWaveNetworkStats stats;
    stats.HomeId = homeId;
    stats.ControllerNodeId = controllerNodeId;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        stats.TotalNodes = static_cast<int>(nodes.size());
        for (const auto& [nodeId, node] : nodes) {
            if (node.IsFailed) stats.FailedNodes++;
            else if (!node.IsListening && !node.IsFrequentListening && !node.IsAwake) stats.SleepingNodes++;
            else stats.ActiveNodes++;
            if (node.LastSeen > stats.LastActivity) stats.LastActivity = node.LastSeen;
        }
    }
    if (controller) {
        const auto link = controller->GetStats();
        stats.MessagesSent = link.FramesSent;
        stats.MessagesReceived = link.FramesReceived;
        stats.MessagesFailed = link.Retransmissions + link.BadChecksums;
    }
    return stats;
}

bool ZWaveProtocol::TestNetwork(uint8_t nodeId, uint8_t count) {
    if (!initialized) return false;
    std::vector<uint8_t> targets;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        for (const auto& [id, node] : nodes) {
            if (id == controllerNodeId) continue;
            if ((nodeId == 0 || id == nodeId) && (node.IsListening || node.IsFrequentListening)) targets.push_back(id);
        }
    }
    Post([this, targets, count] {
        for (uint8_t id : targets) {
            for (uint8_t i = 0; i < count; ++i) Deliver(id, ZWaveCC::NoOperationFrame());
        }
    });
    return true;
}

// ============================================================================
// SCENES
// ============================================================================

// Controller-side scenes were OpenZWave's own feature. The home's scenes are
// kept by SmartHome Center and sent as ordinary commands.
uint8_t ZWaveProtocol::CreateScene(const std::string&) { return 0; }
bool ZWaveProtocol::DeleteScene(uint8_t) { return false; }
bool ZWaveProtocol::ActivateScene(uint8_t) { return false; }
std::vector<ZWaveScene> ZWaveProtocol::GetScenes() const { return {}; }
bool ZWaveProtocol::AddValueToScene(uint8_t, const ZWaveValue&) { return false; }
bool ZWaveProtocol::RemoveValueFromScene(uint8_t, uint64_t) { return false; }

// ============================================================================
// POLLING
// ============================================================================

bool ZWaveProtocol::EnablePoll(uint8_t nodeId, ZWaveCommandClass commandClass,
                               uint8_t instance, uint16_t index, uint8_t) {
    ZWaveValue key;
    key.HomeId = homeId;
    key.NodeId = nodeId;
    key.CommandClass = commandClass;
    key.Instance = instance;
    key.Index = index;
    std::lock_guard<std::mutex> lock(nodesMutex);
    if (!nodes.count(nodeId)) return false;
    polledValues.insert(key.GetId());
    return true;
}

bool ZWaveProtocol::DisablePoll(uint8_t nodeId, ZWaveCommandClass commandClass,
                                uint8_t instance, uint16_t index) {
    ZWaveValue key;
    key.HomeId = homeId;
    key.NodeId = nodeId;
    key.CommandClass = commandClass;
    key.Instance = instance;
    key.Index = index;
    std::lock_guard<std::mutex> lock(nodesMutex);
    return polledValues.erase(key.GetId()) > 0;
}

void ZWaveProtocol::SetPollInterval(int milliseconds) {
    // Every poll is radio traffic for the whole mesh; a few seconds is the
    // floor.
    pollIntervalMs = std::max(5000, milliseconds);
}

int ZWaveProtocol::GetPollInterval() const {
    return pollIntervalMs;
}

// ============================================================================
// WAKE-UP
// ============================================================================

bool ZWaveProtocol::SetWakeUpInterval(uint8_t nodeId, uint32_t seconds) {
    return SetValueOnNode(nodeId, CC::WakeUp, 1, 0, seconds, "");
}

uint32_t ZWaveProtocol::GetWakeUpInterval(uint8_t nodeId) const {
    const ZWaveValue* value = GetValue(nodeId, CC::WakeUp, 1, 0);
    return value ? static_cast<uint32_t>(value->IntValue) : 0;
}

// ============================================================================
// TALKING TO NODES
// ============================================================================

bool ZWaveProtocol::IsAsleep(uint8_t nodeId) const {
    std::lock_guard<std::mutex> lock(nodesMutex);
    auto it = nodes.find(nodeId);
    if (it == nodes.end()) return false;
    const ZWaveNode& node = it->second;
    return !node.IsListening && !node.IsFrequentListening && !node.IsAwake;
}

bool ZWaveProtocol::SendToNode(uint8_t nodeId, const std::vector<uint8_t>& command, uint8_t endpoint) {
    std::vector<uint8_t> frame;
    if (endpoint > 1) {
        // Multi Channel: from the controller's root to the node's endpoint.
        frame = {static_cast<uint8_t>(CC::MultiChannel), 0x0D, 0x00, endpoint};
    }
    frame.insert(frame.end(), command.begin(), command.end());
    if (IsAsleep(nodeId)) {
        // It cannot hear anything now; it gets this when it next wakes up.
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto& queue = wakeUpQueue[nodeId];
        if (queue.size() < 32) queue.push_back(std::move(frame));
        return true;
    }
    return Transmit(nodeId, frame);
}

bool ZWaveProtocol::Deliver(uint8_t nodeId, const std::vector<uint8_t>& command) {
    if (!controller || !controller->IsOpen() || command.empty() || command.size() > kMaxCommandBytes) return false;
    std::vector<uint8_t> payload{nodeId, static_cast<uint8_t>(command.size())};
    payload.insert(payload.end(), command.begin(), command.end());
    payload.push_back(kTransmitOptions);
    std::vector<uint8_t> report;
    const bool sent = controller->RequestWithCallback(F::SendData, payload, true, &report, kSendDataTimeoutMs);
    // The transmit report's first byte: 0 means the node acknowledged it.
    const bool acknowledged = sent && !report.empty() && report[0] == 0x00;

    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it != nodes.end()) {
            ZWaveNode& node = it->second;
            if (acknowledged) {
                missedReplies[nodeId] = 0;
                node.LastSeen = std::chrono::system_clock::now();
                if (node.IsFailed) { node.IsFailed = false; changed = true; }
            } else if (++missedReplies[nodeId] >= 2 && !node.IsFailed &&
                       (node.IsListening || node.IsFrequentListening)) {
                // Two misses in a row: one is a busy mesh, two is a node
                // that is off or out of reach.
                node.IsFailed = true;
                changed = true;
            }
        }
    }
    if (changed) NotifyUpdate(nodeId);
    return acknowledged;
}

void ZWaveProtocol::ConfirmLater(uint8_t nodeId, std::vector<uint8_t> get, int delayMs) {
    Post([this, nodeId, get] { SendToNode(nodeId, get); }, delayMs);
}

void ZWaveProtocol::InterviewNode(uint8_t nodeId, bool configure) {
    if (!controller) return;
    // Its node information frame first: which command classes it supports.
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        nodeInfoAnswer.erase(nodeId);
    }
    std::vector<uint8_t> r;
    if (controller->Request(F::RequestNodeInfo, {nodeId}, &r) && !r.empty() && r[0] != 0) {
        std::unique_lock<std::mutex> lock(nodesMutex);
        nodeInfoArrived.wait_for(lock, std::chrono::milliseconds(kNodeInfoTimeoutMs),
                                 [&] { return nodeInfoAnswer.count(nodeId) > 0 || stopWorker.load(); });
    }
    if (stopWorker) return;

    ZWaveNode node;
    if (!CopyNode(nodeId, node)) return;
    // A secure node whose secure classes are not known yet (its entry was
    // saved before it answered): ask, or a lock looks like it has no lock.
    if (node.GrantedKeys != 0 && node.SecureCommandClasses.empty()) {
        QuerySecureClasses(nodeId);
        if (!CopyNode(nodeId, node)) return;
    }
    auto has = [&](CC cc) { return node.CommandClasses.count(cc) > 0; };

    if (has(CC::ManufacturerSpecific)) SendToNode(nodeId, ZWaveCC::ManufacturerSpecificGet());
    if (configure) {
        // Group 1 is the lifeline: where the node sends its reports. Without
        // the controller in it, a node changes and nobody hears.
        if (has(CC::Association)) {
            SendToNode(nodeId, ZWaveCC::AssociationSet(1, controllerNodeId));
            SendToNode(nodeId, ZWaveCC::AssociationGroupingsGet());
        }
        // A sleeping node wakes to tell somebody; make that somebody us.
        if (has(CC::WakeUp)) SendToNode(nodeId, ZWaveCC::WakeUpIntervalSet(kWakeUpIntervalSeconds, controllerNodeId));
    }
    // The modes it has, which are the choices the home offers.
    if (has(CC::ThermostatMode)) SendToNode(nodeId, ZWaveCC::ThermostatModeSupportedGet());
    if (has(CC::ThermostatFanMode)) SendToNode(nodeId, ZWaveCC::ThermostatFanModeSupportedGet());
    ReadValues(nodeId);

    ZWaveNode ready;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it == nodes.end()) return;
        it->second.IsReady = true;
        ready = it->second;
    }
    // The device object was made from the device class; the node
    // information frame may have shown a closer category (a metered plug).
    EnsureDeviceObject(ready);
    if (onNodeReady) onNodeReady(ready);
    NotifyUpdate(nodeId);
}

void ZWaveProtocol::ReadValues(uint8_t nodeId) {
    ZWaveNode node;
    if (!CopyNode(nodeId, node)) return;
    auto has = [&](CC cc) { return node.CommandClasses.count(cc) > 0; };
    if (has(CC::SwitchBinary)) SendToNode(nodeId, ZWaveCC::SwitchBinaryGet());
    if (has(CC::SwitchMultilevel)) SendToNode(nodeId, ZWaveCC::SwitchMultilevelGet());
    if (has(CC::SensorBinary)) SendToNode(nodeId, ZWaveCC::SensorBinaryGet());
    if (has(CC::SensorMultilevel)) SendToNode(nodeId, ZWaveCC::SensorMultilevelGet());
    if (has(CC::Meter)) {
        SendToNode(nodeId, ZWaveCC::MeterGet(0));   // kWh
        SendToNode(nodeId, ZWaveCC::MeterGet(2));   // W
    }
    if (has(CC::Battery)) SendToNode(nodeId, ZWaveCC::BatteryGet());
    if (has(CC::DoorLock)) SendToNode(nodeId, ZWaveCC::DoorLockGet());
    if (has(CC::ThermostatSetpoint)) SendToNode(nodeId, ZWaveCC::ThermostatSetpointGet(1));
    if (has(CC::ThermostatMode)) SendToNode(nodeId, ZWaveCC::ThermostatModeGet());
    if (has(CC::ThermostatFanMode)) SendToNode(nodeId, ZWaveCC::ThermostatFanModeGet());
    if (has(CC::ThermostatFanState)) SendToNode(nodeId, ZWaveCC::ThermostatFanStateGet());
    if (has(CC::ThermostatOperatingState)) SendToNode(nodeId, {static_cast<uint8_t>(CC::ThermostatOperatingState), 0x02});
}

void ZWaveProtocol::NodeWokeUp(uint8_t nodeId) {
    bool interviewed = false;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it == nodes.end()) return;
        it->second.IsAwake = true;
        interviewed = it->second.IsReady;
    }
    if (interviewed) ReadValues(nodeId);
    else InterviewNode(nodeId, true);

    // Whatever was asked of it while it slept.
    std::vector<std::vector<uint8_t>> waiting;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = wakeUpQueue.find(nodeId);
        if (it != wakeUpQueue.end()) {
            waiting = std::move(it->second);
            wakeUpQueue.erase(it);
        }
    }
    for (const auto& command : waiting) Transmit(nodeId, command);
    bool walk = false;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        walk = configWalkOnWake.erase(nodeId) > 0;
        if (walk) configWalking.insert(nodeId);
    }
    if (walk) WalkConfigParams(nodeId);

    // Let it go back to sleep: a battery lasts years only if it does.
    Transmit(nodeId, ZWaveCC::WakeUpNoMoreInformation());
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it != nodes.end()) it->second.IsAwake = false;
    }
    NotifyUpdate(nodeId);
}

// ============================================================================
// WHAT THE CONTROLLER SAYS
// ============================================================================

void ZWaveProtocol::OnControllerFrame(const ZWaveSerial::Frame& frame) {
    if (frame.Type != ZWaveSerial::FrameType::Request) return;
    switch (frame.Function) {
        case F::ApplicationCommandHandler: HandleApplicationCommand(frame.Payload); break;
        case F::ApplicationUpdate: HandleApplicationUpdate(frame.Payload); break;
        case F::AddNodeToNetwork: HandleAddNode(frame.Payload); break;
        case F::RemoveNodeFromNetwork: HandleRemoveNode(frame.Payload); break;
        case F::ReplaceFailedNode: HandleReplaceFailedNode(frame.Payload); break;
        default: break;   // neighbour updates and the like: nothing to keep
    }
}

void ZWaveProtocol::OnPortLost(const std::string& reason) {
    portLost = true;
    lastReconnect = Clock::now();
    Post([this, reason] {
        if (onError) onError(-4, "Z-Wave: " + reason);
        std::vector<uint8_t> ids;
        {
            std::lock_guard<std::mutex> lock(nodesMutex);
            for (const auto& [id, node] : nodes) {
                if (id != controllerNodeId) ids.push_back(id);
            }
        }
        for (uint8_t id : ids) NotifyUpdate(id);
    });
}

void ZWaveProtocol::HandleApplicationCommand(const std::vector<uint8_t>& payload) {
    // Receive status, source node, length, the command.
    if (payload.size() < 4) return;
    const uint8_t nodeId = payload[1];
    size_t length = payload[2];
    if (3 + length > payload.size()) length = payload.size() - 3;
    const std::vector<uint8_t> command(payload.begin() + 3, payload.begin() + 3 + static_cast<std::ptrdiff_t>(length));
    if (command.empty()) return;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        if (nodes.find(nodeId) == nodes.end()) return;   // not a node of this network
    }
    if (command[0] == ZWaveCC::Security || command[0] == ZWaveCC::Security2) {
        HandleSecurityFrame(nodeId, command);
        return;
    }
    HandleNodeCommand(nodeId, command, ZWaveSecurity::SecurityClass::NoClass);
}

void ZWaveProtocol::HandleNodeCommand(uint8_t nodeId, const std::vector<uint8_t>& command, SecClass receivedWith) {
    const bool encrypted = receivedWith != ZWaveSecurity::SecurityClass::NoClass;
    struct Supervised { uint8_t endpoint; uint8_t session; };
    std::vector<Supervised> replies;
    std::vector<ZWaveValue> changedValues;
    bool changed = false;
    bool wokeUp = false;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it == nodes.end()) return;   // not a node of this network
        ZWaveNode& node = it->second;
        // A class the node only uses encrypted, arriving in the clear, did
        // not come from the node: anyone in radio range can send that.
        if (!encrypted && node.GrantedKeys != 0 &&
            node.SecureCommandClasses.count(static_cast<CC>(command[0])) > 0) {
            return;
        }
        node.LastSeen = std::chrono::system_clock::now();
        missedReplies[nodeId] = 0;
        if (node.IsFailed) { node.IsFailed = false; changed = true; }
        touchedValues.clear();
        for (const ZWaveCC::Unwrapped& part : ZWaveCC::Unwrap(command)) {
            if (part.Supervised) replies.push_back({part.Endpoint, part.SessionId});
            ZWaveCC::Report report;
            if (!ZWaveCC::ParseReport(part.Command, report)) continue;
            if (report.What == ZWaveCC::Report::Kind::WakeUpNotification) {
                wokeUp = true;
                node.IsAwake = true;
                node.LastWakeUp = node.LastSeen;
                continue;
            }
            if (ApplyReport(node, part.Command[0], part.Endpoint, report)) changed = true;
        }
        changedValues.swap(touchedValues);
    }

    if (replies.empty() && !changed && !wokeUp) return;
    Post([this, nodeId, replies, changedValues, changed, wokeUp] {
        for (const Supervised& reply : replies) {
            std::vector<uint8_t> frame;
            if (reply.endpoint > 0) frame = {static_cast<uint8_t>(CC::MultiChannel), 0x0D, 0x00, reply.endpoint};
            const auto report = ZWaveCC::SupervisionReport(reply.session);
            frame.insert(frame.end(), report.begin(), report.end());
            Transmit(nodeId, frame);
        }
        for (const ZWaveValue& value : changedValues) NotifyValueChanged(value);
        if (changed) NotifyUpdate(nodeId);
        if (wokeUp) NodeWokeUp(nodeId);
    });
}

void ZWaveProtocol::HandleApplicationUpdate(const std::vector<uint8_t>& payload) {
    // Status, node, length, then (for node information) the device classes
    // and the command classes.
    if (payload.size() < 2) return;
    const uint8_t status = payload[0];
    const uint8_t nodeId = payload[1];
    switch (status) {
        case 0x84: {   // node information received
            bool sleeping = false;
            {
                std::lock_guard<std::mutex> lock(nodesMutex);
                auto it = nodes.find(nodeId);
                if (it != nodes.end() && payload.size() >= 6) {
                    const size_t length = payload[2];
                    const size_t available = payload.size() - 6;
                    const size_t classes = length >= 3 ? std::min(length - 3, available) : 0;
                    ApplyNodeInformation(it->second, payload[3], payload[4], payload[5], payload.data() + 6, classes);
                    it->second.LastSeen = std::chrono::system_clock::now();
                    sleeping = !it->second.IsListening && !it->second.IsFrequentListening && !it->second.IsAwake;
                }
                nodeInfoAnswer[nodeId] = true;
            }
            nodeInfoArrived.notify_all();
            // A sleeping node only sends this when its button is pressed: it
            // is awake for a moment, so treat it as a wake-up.
            if (sleeping) Post([this, nodeId] { NodeWokeUp(nodeId); });
            else Post([this, nodeId] { NotifyUpdate(nodeId); });
            break;
        }
        case 0x81: {   // the node did not answer a node information request
            {
                std::lock_guard<std::mutex> lock(nodesMutex);
                nodeInfoAnswer[nodeId] = false;
            }
            nodeInfoArrived.notify_all();
            break;
        }
        case 0x40:   // another controller included a node into this network (and gave it its keys)
            Post([this, nodeId] { FinishInclusion(nodeId); });
            break;
        case 0x20:   // another controller removed one
            Post([this, nodeId] { ForgetNode(nodeId); });
            break;
        default:
            break;
    }
}

void ZWaveProtocol::HandleAddNode(const std::vector<uint8_t>& payload) {
    // Callback id, status, node id, length, basic, generic, specific, classes.
    if (payload.size() < 2) return;
    const uint8_t status = payload[1];
    const uint8_t nodeId = payload.size() > 2 ? payload[2] : 0;
    switch (status) {
        case 0x01:   // ready: waiting for a device's button
            controllerState = ZWaveControllerState::Waiting;
            Post([this] { if (onControllerState) onControllerState(ZWaveControllerState::Waiting, "Press the device's inclusion button"); });
            break;
        case 0x02:   // a device answered
            controllerState = ZWaveControllerState::InProgress;
            Post([this] { if (onControllerState) onControllerState(ZWaveControllerState::InProgress, "Device found"); });
            break;
        case 0x03:   // adding a slave
        case 0x04:   // adding a controller
            if (nodeId != 0) {
                pairingNode = nodeId;
                std::lock_guard<std::mutex> lock(nodesMutex);
                ZWaveNode& node = nodes[nodeId];
                node.HomeId = homeId;
                node.NodeId = nodeId;
                if (payload.size() >= 7) {
                    const size_t length = payload[3];
                    const size_t classes = length >= 3 ? std::min(length - 3, payload.size() - 7) : 0;
                    ApplyNodeInformation(node, payload[4], payload[5], payload[6], payload.data() + 7, classes);
                }
            }
            break;
        case 0x05:   // the protocol part is done: tell the stick to finish
            Post([this] { if (controller) controller->Send(F::AddNodeToNetwork, {0x05}, true); });
            break;
        case 0x06: {  // done
            const uint8_t added = nodeId != 0 ? nodeId : pairingNode.load();
            Post([this, added] {
                if (controller) controller->Send(F::AddNodeToNetwork, {0x05, 0x00}, false);
                including = false;
                controllerState = ZWaveControllerState::Completed;
                if (onControllerState) onControllerState(ZWaveControllerState::Completed, "Device added");
                if (added != 0 && added != controllerNodeId) FinishInclusion(added, true);
            });
            break;
        }
        case 0x07:   // failed
            Post([this] {
                if (controller) controller->Send(F::AddNodeToNetwork, {0x05, 0x00}, false);
                including = false;
                controllerState = ZWaveControllerState::Failed;
                if (onControllerState) onControllerState(ZWaveControllerState::Failed, "Inclusion failed");
                if (onInclusionResult) onInclusionResult(false, 0, "Inclusion failed");
            });
            break;
        default:
            break;
    }
}

void ZWaveProtocol::HandleRemoveNode(const std::vector<uint8_t>& payload) {
    if (payload.size() < 2) return;
    const uint8_t status = payload[1];
    const uint8_t nodeId = payload.size() > 2 ? payload[2] : 0;
    switch (status) {
        case 0x01:
            controllerState = ZWaveControllerState::Waiting;
            break;
        case 0x02:
            controllerState = ZWaveControllerState::InProgress;
            break;
        case 0x03:   // removing a slave
        case 0x04:   // removing a controller
            if (nodeId != 0) pairingNode = nodeId;
            break;
        case 0x06: {  // done
            const uint8_t removed = nodeId != 0 ? nodeId : pairingNode.load();
            Post([this, removed] {
                if (controller) controller->Send(F::RemoveNodeFromNetwork, {0x05, 0x00}, false);
                excluding = false;
                controllerState = ZWaveControllerState::Completed;
                // A device reset out of some other network excludes as node 0:
                // nothing of ours went.
                if (removed != 0) ForgetNode(removed);
            });
            break;
        }
        case 0x07:
            Post([this] {
                if (controller) controller->Send(F::RemoveNodeFromNetwork, {0x05, 0x00}, false);
                excluding = false;
                controllerState = ZWaveControllerState::Failed;
            });
            break;
        default:
            break;
    }
}

void ZWaveProtocol::FinishInclusion(uint8_t nodeId, bool includedHere) {
    ZWaveNode node;
    if (!CopyNode(nodeId, node)) {
        node.HomeId = homeId;
        node.NodeId = nodeId;
    }
    ReadProtocolInfo(node);   // listening, routing, device class, neighbours
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        ZWaveNode& stored = nodes[nodeId];
        const auto classes = stored.CommandClasses;
        stored = node;
        if (!classes.empty()) stored.CommandClasses = classes;
        stored.LastSeen = std::chrono::system_clock::now();
        // Freshly included, a sleeping node stays awake for a while: use it.
        stored.IsAwake = !stored.IsListening && !stored.IsFrequentListening;
        node = stored;
    }
    // A node that asks for security gets its keys first, on a thread of its
    // own (the person may be typing its PIN); then it joins the home.
    const bool wantsKeys = node.CommandClasses.count(CC::Security2) > 0 || node.CommandClasses.count(CC::Security) > 0;
    if (includedHere && wantsKeys && !bootstrapping.exchange(true)) {
        if (bootstrapThread.joinable()) bootstrapThread.join();   // the last one, finished
        if (onControllerState) onControllerState(ZWaveControllerState::InProgress, "Exchanging security keys");
        bootstrapThread = std::thread([this, nodeId] {
            RunSecureBootstrap(nodeId);
            Post([this, nodeId] { CompleteInclusion(nodeId); });
            bootstrapping = false;
        });
        return;
    }
    CompleteInclusion(nodeId);
}

void ZWaveProtocol::CompleteInclusion(uint8_t nodeId) {
    ZWaveNode node;
    if (!CopyNode(nodeId, node)) return;
    EnsureDeviceObject(node);
    const SmartHomeDeviceInfo info = ConvertToDeviceInfo(node);
    {
        std::lock_guard<std::mutex> lock(discoveredMutex);
        discoveredDevices.push_back(info);
    }
    NotifyNodeAdded(node);
    if (onDeviceJoin) onDeviceJoin(info);
    if (onInclusionResult) onInclusionResult(true, nodeId, "Device included");

    InterviewNode(nodeId, true);
    if (!IsAsleep(nodeId)) {
        bool sleeper = false;
        {
            std::lock_guard<std::mutex> lock(nodesMutex);
            auto it = nodes.find(nodeId);
            if (it != nodes.end()) {
                sleeper = !it->second.IsListening && !it->second.IsFrequentListening;
                if (sleeper) it->second.IsAwake = false;
            }
        }
        if (sleeper) Transmit(nodeId, ZWaveCC::WakeUpNoMoreInformation());
    }
}

void ZWaveProtocol::ForgetNode(uint8_t nodeId) {
    ZWaveNode removed;
    bool known = false;
    {
        std::lock_guard<std::mutex> lock(nodesMutex);
        auto it = nodes.find(nodeId);
        if (it != nodes.end()) {
            removed = it->second;
            nodes.erase(it);
            known = true;
        }
        wakeUpQueue.erase(nodeId);
        missedReplies.erase(nodeId);
        associations.erase(nodeId);
        configWalkOnWake.erase(nodeId);
        configWalking.erase(nodeId);
        for (auto c = configSizes.begin(); c != configSizes.end();) c = c->first.first == nodeId ? configSizes.erase(c) : std::next(c);
        for (auto c = configParams.begin(); c != configParams.end();) c = c->first.first == nodeId ? configParams.erase(c) : std::next(c);
    }
    // Its keys go with it.
    security->ForgetPeer(nodeId);
    bool hadKeys = false;
    {
        std::lock_guard<std::mutex> lock(securityMutex);
        hadKeys = storedSecurity.erase(nodeId) > 0;
        lastSecureSend.erase(nodeId);
    }
    if (hadKeys) SaveSecurityState();
    {
        std::lock_guard<std::mutex> lock(devicesMutex);
        deviceObjects.erase(nodeId);
    }
    if (!known) return;
    NotifyNodeRemoved(removed);
    if (onDeviceLeave) onDeviceLeave(MakeDeviceId(nodeId));
}

void ZWaveProtocol::ApplyNodeInformation(ZWaveNode& node, uint8_t basic, uint8_t generic, uint8_t specific,
                                         const uint8_t* classes, size_t count) {
    node.BasicType = basic;
    node.GenericType = generic;
    node.SpecificType = specific;
    std::set<ZWaveCommandClass> supported{CC::Basic};
    for (size_t i = 0; i < count; ++i) {
        const uint8_t cc = classes[i];
        if (cc == 0xEF) break;   // the mark: what follows it the node controls, not supports
        if (cc >= 0xF1) { ++i; continue; }   // an extended (two-byte) class
        supported.insert(static_cast<ZWaveCommandClass>(cc));
        if (cc == ZWaveCC::Security || cc == ZWaveCC::Security2) node.IsSecurityDevice = true;
        if (cc == ZWaveCC::ZWavePlusInfo) node.IsZWavePlus = true;
    }
    // What it supports only encrypted is not in this list; keep it.
    supported.insert(node.SecureCommandClasses.begin(), node.SecureCommandClasses.end());
    node.CommandClasses = supported;
}

bool ZWaveProtocol::ApplyReport(ZWaveNode& node, uint8_t commandClass, uint8_t endpoint,
                                const ZWaveCC::Report& r) {
    using K = ZWaveCC::Report::Kind;
    using T = ZWaveValueType;
    const uint8_t instance = endpoint == 0 ? 1 : endpoint;

    auto touched = [&](ZWaveValue& v, bool changed) {
        v.IsSet = true;
        if (changed) touchedValues.push_back(v);
        return changed;
    };
    auto setBool = [&](ZWaveValue& v, bool b) {
        const bool changed = !v.IsSet || v.BoolValue != b;
        v.BoolValue = b;
        return touched(v, changed);
    };
    auto setByte = [&](ZWaveValue& v, int b) {
        const auto value = static_cast<uint8_t>(std::clamp(b, 0, 255));
        const bool changed = !v.IsSet || v.ByteValue != value;
        v.ByteValue = value;
        return touched(v, changed);
    };
    auto setDecimal = [&](ZWaveValue& v, double d) {
        const bool changed = !v.IsSet || std::fabs(v.DecimalValue - static_cast<float>(d)) > 1e-4f;
        v.DecimalValue = static_cast<float>(d);
        return touched(v, changed);
    };
    auto setInt = [&](ZWaveValue& v, int32_t i) {
        const bool changed = !v.IsSet || v.IntValue != i;
        v.IntValue = i;
        return touched(v, changed);
    };
    auto setList = [&](ZWaveValue& v, const std::string& item) {
        auto it = std::find(v.ListItems.begin(), v.ListItems.end(), item);
        if (it == v.ListItems.end()) it = v.ListItems.insert(v.ListItems.end(), item);
        const int selection = static_cast<int>(it - v.ListItems.begin());
        const bool changed = !v.IsSet || v.ListSelection != selection;
        v.ListSelection = selection;
        return touched(v, changed);
    };
    auto binary = [&](int type, bool on) {
        return setBool(Slot(node, CC::SensorBinary, instance, static_cast<uint16_t>(type), T::Boolean,
                            BinarySensorLabel(type), ""), on);
    };
    auto has = [&](CC cc) { return node.CommandClasses.count(cc) > 0; };
    // A parameter's name, once the node has said it.
    auto configLabel = [&](uint16_t parameter) {
        auto it = configParams.find({node.NodeId, parameter});
        if (it != configParams.end() && it->second.NameDone && !it->second.Name.empty()) return it->second.Name;
        return "Parameter " + std::to_string(parameter);
    };

    switch (r.What) {
        case K::Switch:
            return setBool(Slot(node, CC::SwitchBinary, instance, 0, T::Boolean, "Switch", ""), r.On);

        case K::Level:
            if (commandClass == ZWaveCC::Basic) {
                // Basic means whatever the device is: a dimmer's level, a
                // switch's state, or a sensor's "something happened".
                if (has(CC::SwitchMultilevel))
                    return setByte(Slot(node, CC::SwitchMultilevel, instance, 0, T::Byte, "Level", "%"), r.Level);
                if (has(CC::SwitchBinary))
                    return setBool(Slot(node, CC::SwitchBinary, instance, 0, T::Boolean, "Switch", ""), r.On);
                if (IsSensorGeneric(node.GenericType) || (!node.IsListening && !node.IsFrequentListening))
                    return binary(0, r.On);
                return setByte(Slot(node, CC::Basic, instance, 0, T::Byte, "Basic", ""), r.Level);
            }
            return setByte(Slot(node, CC::SwitchMultilevel, instance, 0, T::Byte, "Level", "%"), r.Level);

        case K::SensorBinary:
            return binary(r.SensorType, r.Triggered);

        case K::Sensor:
            return setDecimal(Slot(node, CC::SensorMultilevel, instance, static_cast<uint16_t>(r.SensorType), T::Decimal,
                                   ZWaveCC::SensorName(r.SensorType), ZWaveCC::SensorUnit(r.SensorType, r.Scale)),
                              r.Value);

        case K::Meter: {
            const auto index = static_cast<uint16_t>(r.MeterType == 1 ? r.Scale : (r.MeterType << 8) | r.Scale);
            return setDecimal(Slot(node, CC::Meter, instance, index, T::Decimal, ZWaveCC::MeterName(r.MeterType, r.Scale),
                                   ZWaveCC::MeterUnit(r.MeterType, r.Scale)),
                              r.Value);
        }

        case K::Battery:
            return setByte(Slot(node, CC::Battery, 1, 0, T::Byte, "Battery Level", "%"), r.Battery);

        case K::Lock:
            return setBool(Slot(node, CC::DoorLock, instance, 0, T::Boolean, "Locked", ""), r.Locked);

        case K::Setpoint:
            return setDecimal(Slot(node, CC::ThermostatSetpoint, instance, static_cast<uint16_t>(r.SensorType), T::Decimal,
                                   SetpointLabel(r.SensorType), "°C"),
                              r.Value);

        case K::ThermostatMode: {
            ZWaveValue& v = Slot(node, CC::ThermostatMode, instance, 0, T::List, "Mode", "");
            if (v.ListItems.empty()) v.ListItems = {"off", "heat", "cool", "auto"};
            return setList(v, ZWaveCC::ThermostatModeName(static_cast<uint8_t>(r.Mode)));
        }

        case K::ModesSupported: {
            const bool fan = commandClass == ZWaveCC::ThermostatFanMode;
            ZWaveValue& v = fan ? Slot(node, CC::ThermostatFanMode, instance, 0, T::List, "Fan Mode", "")
                                : Slot(node, CC::ThermostatMode, instance, 0, T::List, "Mode", "");
            std::vector<std::string> items;
            for (uint8_t mode : r.Modes) {
                items.push_back(fan ? ZWaveCC::ThermostatFanModeName(mode) : ZWaveCC::ThermostatModeName(mode));
            }
            if (items.empty() || items == v.ListItems) return false;
            // The one it is in now stays selected (and listed, should the
            // node leave it out).
            const bool selected = v.ListSelection >= 0 && v.ListSelection < static_cast<int>(v.ListItems.size());
            const std::string current = selected ? v.ListItems[v.ListSelection] : std::string();
            v.ListItems = items;
            v.ListSelection = 0;
            if (v.IsSet && !current.empty()) {
                auto at = std::find(v.ListItems.begin(), v.ListItems.end(), current);
                if (at == v.ListItems.end()) at = v.ListItems.insert(v.ListItems.end(), current);
                v.ListSelection = static_cast<int>(at - v.ListItems.begin());
            }
            return true;
        }

        case K::FanMode: {
            ZWaveValue& v = Slot(node, CC::ThermostatFanMode, instance, 0, T::List, "Fan Mode", "");
            v.IntValue = r.Mode;   // the mode it goes back to when "off" ends
            return setList(v, r.Off ? std::string("off") : ZWaveCC::ThermostatFanModeName(static_cast<uint8_t>(r.Mode)));
        }

        case K::FanState:
            return setList(Slot(node, CC::ThermostatFanState, instance, 0, T::List, "Fan State", ""),
                           ZWaveCC::ThermostatFanStateName(static_cast<uint8_t>(r.Mode)));

        case K::ThermostatRunning: {
            ZWaveValue& v = Slot(node, CC::ThermostatOperatingState, instance, 0, T::List, "Operating State", "");
            if (v.ListItems.empty()) v.ListItems = {"idle", "running"};
            return setList(v, r.On ? "running" : "idle");
        }

        case K::Notification: {
            const uint8_t type = r.NotificationType;
            const uint8_t event = r.NotificationEvent;
            if (type == 0x07 && (event == 0x07 || event == 0x08)) return binary(0x0C, r.Triggered);   // motion
            if (type == 0x06 && (event == 0x16 || event == 0x17)) return binary(0x0A, r.Triggered);   // door/window
            if (type == 0x06 && (event == 0x01 || event == 0x03 || event == 0x05 || event == 0x09))
                return setBool(Slot(node, CC::DoorLock, instance, 0, T::Boolean, "Locked", ""), true);
            if (type == 0x06 && (event == 0x02 || event == 0x04 || event == 0x06))
                return setBool(Slot(node, CC::DoorLock, instance, 0, T::Boolean, "Locked", ""), false);
            if (type == 0x05 && (event == 0x01 || event == 0x02 || event == 0x00)) return binary(0x06, r.Triggered);
            if (type == 0x01 && (event == 0x01 || event == 0x02 || event == 0x00)) return binary(0x02, r.Triggered);
            if (type == 0x02 && (event == 0x01 || event == 0x02 || event == 0x00)) return binary(0x03, r.Triggered);
            if (type == 0x00) {
                return setBool(Slot(node, CC::Alarm, instance, static_cast<uint16_t>(0x100 | r.Parameter), T::Boolean,
                                    "Alarm " + std::to_string(r.Parameter), ""), r.Triggered);
            }
            const auto index = static_cast<uint16_t>((type << 8) | event);
            return setBool(Slot(node, CC::Alarm, instance, index, T::Boolean,
                                "Notification " + std::to_string(type) + "." + std::to_string(event), ""),
                           r.Triggered);
        }

        case K::Manufacturer: {
            const bool changed = node.ManufacturerId != r.Manufacturer || node.ProductTypeId != r.ProductType ||
                                 node.ProductIdNum != r.ProductId || node.ManufacturerName.empty();
            node.ManufacturerId = r.Manufacturer;
            node.ProductTypeId = r.ProductType;
            node.ProductIdNum = r.ProductId;
            node.ManufacturerName = ManufacturerName(r.Manufacturer);
            node.ProductType = Hex4(r.ProductType);
            node.ProductId = Hex4(r.ProductId);
            return changed;
        }

        case K::WakeUpInterval:
            return setInt(Slot(node, CC::WakeUp, 1, 0, T::Int, "Wake-up Interval", "s", ZWaveValueGenre::Config),
                          static_cast<int32_t>(r.Interval));

        case K::Configuration: {
            configSizes[{node.NodeId, r.Parameter}] = r.Size;
            configEvent.notify_all();
            // Version 3 says whether the bytes are signed; older ones mean signed.
            int32_t value = r.ConfigValue;
            auto described = configParams.find({node.NodeId, r.Parameter});
            if (described != configParams.end()) {
                described->second.ValueRead = true;
                if (described->second.Format != 0 && value < 0 && r.Size < 4) {
                    value += static_cast<int32_t>(int64_t{1} << (8 * r.Size));
                }
            }
            return setInt(Slot(node, CC::Configuration, 1, r.Parameter, T::Int, configLabel(r.Parameter), "",
                               ZWaveValueGenre::Config),
                          value);
        }

        case K::ConfigProperties: {
            ConfigParam& p = configParams[{node.NodeId, r.ParameterNumber}];
            p.Described = true;
            p.Size = r.Size;
            p.Format = r.Format;
            p.Min = r.MinValue;
            p.Max = r.MaxValue;
            p.Default = r.DefaultValue;
            p.ReadOnly = r.ReadOnly;
            p.Advanced = r.Advanced;
            p.Next = r.NextParameter;
            configEvent.notify_all();
            if (r.ParameterNumber == 0 || r.Size == 0) return false;
            if (r.ParameterNumber <= 0xFF) configSizes[{node.NodeId, static_cast<uint8_t>(r.ParameterNumber)}] = r.Size;
            ZWaveValue& v = Slot(node, CC::Configuration, 1, r.ParameterNumber, T::Int, configLabel(r.ParameterNumber), "",
                                 ZWaveValueGenre::Config);
            v.ReadOnly = r.ReadOnly;
            v.HasRange = true;
            v.MinValue = r.MinValue;
            v.MaxValue = r.MaxValue;
            v.DefaultValue = r.DefaultValue;
            return false;   // what it is set to comes with its own report
        }

        case K::ConfigName:
        case K::ConfigInfo: {
            ConfigParam& p = configParams[{node.NodeId, r.ParameterNumber}];
            const bool isName = r.What == K::ConfigName;
            std::string& text = isName ? p.Name : p.Info;
            bool& done = isName ? p.NameDone : p.InfoDone;
            if (done) { text.clear(); done = false; }   // a new answer, not more of the last
            text += r.Text;
            if (r.ReportsToFollow != 0) return false;
            done = true;
            configEvent.notify_all();
            if (r.ParameterNumber == 0) return false;
            ZWaveValue& v = Slot(node, CC::Configuration, 1, r.ParameterNumber, T::Int, configLabel(r.ParameterNumber), "",
                                 ZWaveValueGenre::Config);
            if (isName && !text.empty()) v.Label = text;
            if (!isName) v.Help = text;
            return false;
        }

        case K::CentralScene: {
            ZWaveValue& v = Slot(node, CC::CentralScene, 1, r.SceneNumber, T::Byte,
                                 "Scene " + std::to_string(r.SceneNumber), "");
            v.ByteValue = r.KeyAttributes;
            // A press is news even when it is the same press as last time.
            return touched(v, true);
        }

        case K::Association: {
            ZWaveAssociationGroup& group = associations[node.NodeId][r.Group];
            group.GroupIndex = r.Group;
            group.MaxAssociations = r.MaxNodes;
            group.Members = r.Nodes;
            if (group.Label.empty()) group.Label = r.Group == 1 ? "Lifeline" : "Group " + std::to_string(r.Group);
            return false;
        }

        case K::Groupings:
            for (uint8_t g = 1; g <= r.Group && g != 0; ++g) {
                ZWaveAssociationGroup& group = associations[node.NodeId][g];
                group.GroupIndex = g;
                if (group.Label.empty()) group.Label = g == 1 ? "Lifeline" : "Group " + std::to_string(g);
            }
            return false;

        default:
            return false;
    }
}

// ============================================================================
// THE WORKER
// ============================================================================

void ZWaveProtocol::Post(std::function<void()> task, int delayMs) {
    std::lock_guard<std::mutex> lock(workMutex);
    Task item{Clock::now() + std::chrono::milliseconds(delayMs), std::move(task)};
    auto at = std::upper_bound(work.begin(), work.end(), item.due,
                               [](const Clock::time_point& due, const Task& t) { return due < t.due; });
    work.insert(at, std::move(item));
    workReady.notify_all();
}

void ZWaveProtocol::WorkerLoop() {
    auto nextTick = Clock::now() + std::chrono::seconds(1);
    while (!stopWorker) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(workMutex);
            const auto wakeAt = work.empty() ? nextTick : std::min(nextTick, work.front().due);
            workReady.wait_until(lock, wakeAt, [&] {
                return stopWorker.load() || (!work.empty() && work.front().due <= Clock::now());
            });
            if (stopWorker) break;
            if (!work.empty() && work.front().due <= Clock::now()) {
                task = std::move(work.front().run);
                work.pop_front();
            }
        }
        if (task) task();
        if (Clock::now() >= nextTick) {
            Tick();
            nextTick = Clock::now() + std::chrono::seconds(1);
        }
    }
}

void ZWaveProtocol::Tick() {
    const auto now = Clock::now();
    if ((including || excluding) && now >= pairingDeadline) {
        const bool wasIncluding = including;
        if (including) StopInclusion();
        if (excluding) StopExclusion();
        if (wasIncluding && onInclusionResult) onInclusionResult(false, 0, "No device joined in time");
    }

    if (portLost) {
        // The stick was pulled out or reset; try it again every ten seconds.
        if (now - lastReconnect >= std::chrono::seconds(10)) {
            lastReconnect = now;
            if (OpenController()) {
                std::vector<uint8_t> ids;
                {
                    std::lock_guard<std::mutex> lock(nodesMutex);
                    for (const auto& [id, node] : nodes) {
                        if (id != controllerNodeId) ids.push_back(id);
                    }
                }
                for (uint8_t id : ids) {
                    NotifyUpdate(id);
                    if (!IsAsleep(id)) Post([this, id] { ReadValues(id); });
                }
            }
        }
        return;
    }

    if (!polledValues.empty() && now - lastPoll >= std::chrono::milliseconds(pollIntervalMs)) {
        lastPoll = now;
        std::vector<ZWaveValue> due;
        {
            std::lock_guard<std::mutex> lock(nodesMutex);
            for (const auto& [id, node] : nodes) {
                for (const auto& [valueId, value] : node.Values) {
                    if (polledValues.count(valueId)) due.push_back(value);
                }
            }
        }
        for (const ZWaveValue& value : due) {
            RefreshValue(value.NodeId, value.CommandClass, value.Instance, value.Index);
        }
    }
}

// ============================================================================
// HELPER METHODS
// ============================================================================

SmartHomeDeviceInfo ZWaveProtocol::ConvertToDeviceInfo(const ZWaveNode& node) const {
    SmartHomeDeviceInfo info;
    info.DeviceId = MakeDeviceId(node.NodeId);
    info.Protocol = SmartHomeProtocolType::ZWave;
    info.Category = DetermineCategory(node);

    if (!node.Name.empty()) {
        info.Name = node.Name;
    } else {
        const char* kind = "device";
        switch (info.Category) {
            case SmartHomeDeviceCategory::Light: kind = "dimmer"; break;
            case SmartHomeDeviceCategory::Switch: kind = "switch"; break;
            case SmartHomeDeviceCategory::Plug: kind = "plug"; break;
            case SmartHomeDeviceCategory::Blind: kind = "cover"; break;
            case SmartHomeDeviceCategory::Thermostat: kind = "thermostat"; break;
            case SmartHomeDeviceCategory::Lock: kind = "lock"; break;
            case SmartHomeDeviceCategory::Sensor: kind = "sensor"; break;
            default: break;
        }
        info.Name = std::string("Z-Wave ") + kind + " " + std::to_string(node.NodeId);
    }
    info.Manufacturer = node.ManufacturerName.empty() ? "Z-Wave" : node.ManufacturerName;
    info.Model = node.ProductName;
    if (info.Model.empty() && node.ManufacturerId != 0) info.Model = node.ProductType + ":" + node.ProductId;
    info.Room = node.Location;

    const bool reachable = !node.IsFailed && !portLost;
    info.Reachable = reachable;
    info.State = reachable ? SmartHomeDeviceState::Online : SmartHomeDeviceState::Offline;
    info.LastSeen = MillisSinceEpoch(node.LastSeen);
    // S2 encrypts and authenticates; S0 encrypts with a key that crossed the
    // air under a known one, so it counts for less.
    if (node.GrantedKeys & 0x07) info.Security = SmartHomeSecurityLevel::Encrypted;
    else if (node.GrantedKeys & 0x80) info.Security = SmartHomeSecurityLevel::Basic;
    else info.Security = SmartHomeSecurityLevel::NoSecurity;

    auto tag = [&](const char* t) {
        if (std::find(info.Capabilities.begin(), info.Capabilities.end(), t) == info.Capabilities.end())
            info.Capabilities.push_back(t);
    };
    auto has = [&](CC cc) { return node.CommandClasses.count(cc) > 0; };
    if (has(CC::SwitchBinary)) tag("switch");
    if (has(CC::SwitchMultilevel)) {
        if (info.Category == SmartHomeDeviceCategory::Blind) tag("position");
        else { tag("switch"); tag("dimmer"); }
    }
    if (has(CC::SwitchColor)) tag("colour");
    if (has(CC::Meter)) { tag("power"); tag("energy"); }
    if (has(CC::ThermostatSetpoint) || has(CC::ThermostatMode)) tag("thermostat");
    if (has(CC::DoorLock)) tag("lock");
    if (has(CC::Battery)) tag("battery");
    if (has(CC::SensorBinary) || has(CC::Alarm)) tag("binarySensor");
    if (has(CC::Configuration)) tag("settings");   // parameters of its own
    for (const auto& [id, value] : node.Values) {
        if (value.CommandClass == CC::SensorBinary && value.Label == "Motion") tag("motion");
        if (value.CommandClass == CC::SensorBinary && value.Label == "Door/Window") tag("contact");
        if (value.CommandClass == CC::SensorMultilevel && value.Index == 0x01) tag("temperature");
        if (value.CommandClass == CC::SensorMultilevel && value.Index == 0x05) tag("humidity");
        if (value.CommandClass == CC::SensorMultilevel && value.Index == 0x04) tag("power");
    }
    return info;
}

SmartHomeDeviceCategory ZWaveProtocol::DetermineCategory(const ZWaveNode& node) const {
    // The device class first: it is known before the node has said anything
    // else, and it does not change, so the device object made from it stays
    // the right kind.
    switch (node.GenericType) {
        case 0x10:   // binary switch: a plug when it meters
            return node.CommandClasses.count(CC::Meter) ? SmartHomeDeviceCategory::Plug : SmartHomeDeviceCategory::Switch;
        case 0x11:
            return IsCoverSpecific(node.SpecificType) ? SmartHomeDeviceCategory::Blind : SmartHomeDeviceCategory::Light;
        case 0x09: return SmartHomeDeviceCategory::Blind;
        case 0x08: return SmartHomeDeviceCategory::Thermostat;
        case 0x40: return SmartHomeDeviceCategory::Lock;
        case 0x07: case 0x20: case 0x21: case 0xA1: case 0x31:
            return SmartHomeDeviceCategory::Sensor;
        case 0x01: case 0x02: case 0x0F: case 0x12: case 0x18:
            // Controllers, remotes, wall controllers and repeaters: nothing to
            // show a state of.
            return SmartHomeDeviceCategory::Unknown;
        default:
            break;
    }
    const auto& classes = node.CommandClasses;
    if (classes.count(CC::DoorLock)) return SmartHomeDeviceCategory::Lock;
    if (classes.count(CC::ThermostatMode) || classes.count(CC::ThermostatSetpoint)) return SmartHomeDeviceCategory::Thermostat;
    if (classes.count(CC::SwitchColor) || classes.count(CC::SwitchMultilevel)) return SmartHomeDeviceCategory::Light;
    if (classes.count(CC::SwitchBinary)) return SmartHomeDeviceCategory::Switch;
    if (classes.count(CC::SensorBinary) || classes.count(CC::SensorMultilevel) || classes.count(CC::Alarm)) {
        return SmartHomeDeviceCategory::Sensor;
    }
    return SmartHomeDeviceCategory::Unknown;
}

std::string ZWaveProtocol::MakeDeviceId(uint8_t nodeId) const {
    std::stringstream ss;
    ss << "zwave-" << std::hex << homeId.load() << "-" << std::dec << static_cast<int>(nodeId);
    return ss.str();
}

uint8_t ZWaveProtocol::ParseNodeId(const std::string& deviceId) const {
    // zwave-<home id>-<node id>
    const size_t lastDash = deviceId.rfind('-');
    if (lastDash == std::string::npos || deviceId.rfind("zwave-", 0) != 0) return 0;
    int node = 0;
    for (size_t i = lastDash + 1; i < deviceId.size(); ++i) {
        if (deviceId[i] < '0' || deviceId[i] > '9') return 0;
        node = node * 10 + (deviceId[i] - '0');
        if (node > 255) return 0;
    }
    return static_cast<uint8_t>(node);
}

void ZWaveProtocol::EnsureDeviceObject(const ZWaveNode& node) {
    const SmartHomeDeviceCategory category = DetermineCategory(node);
    std::lock_guard<std::mutex> lock(devicesMutex);
    auto it = deviceObjects.find(node.NodeId);
    // A switch that turned out to meter is still a switch object; anything
    // else keeps the object the home already holds.
    if (it != deviceObjects.end() && it->second) return;
    auto device = MakeZWaveDevice(*this, node.NodeId, category);
    if (device) deviceObjects[node.NodeId] = device;
}

void ZWaveProtocol::NotifyNodeAdded(const ZWaveNode& node) {
    if (onNodeAdded) onNodeAdded(node);
    if (onDeviceDiscover) onDeviceDiscover(ConvertToDeviceInfo(node));
}

void ZWaveProtocol::NotifyNodeRemoved(const ZWaveNode& node) {
    if (onNodeRemoved) onNodeRemoved(node);
}

void ZWaveProtocol::NotifyValueChanged(const ZWaveValue& value) {
    if (onValueChanged) onValueChanged(value);
}

void ZWaveProtocol::NotifyUpdate(uint8_t nodeId) {
    if (onDeviceUpdate) onDeviceUpdate(MakeDeviceId(nodeId));
}

// ============================================================================
// INTERFACE METHODS
// ============================================================================

std::shared_ptr<ISmartHomeDevice> ZWaveProtocol::GetDevice(const std::string& deviceId) const {
    const uint8_t nodeId = ParseNodeId(deviceId);
    std::lock_guard<std::mutex> lock(devicesMutex);
    auto it = deviceObjects.find(nodeId);
    return it != deviceObjects.end() ? it->second : nullptr;
}

std::vector<std::shared_ptr<ISmartHomeDevice>> ZWaveProtocol::GetDevices() const {
    std::vector<std::shared_ptr<ISmartHomeDevice>> devices;
    std::lock_guard<std::mutex> lock(devicesMutex);
    for (const auto& [id, device] : deviceObjects) devices.push_back(device);
    return devices;
}

bool ZWaveProtocol::RemoveDevice(const std::string& deviceId) {
    return UnpairDevice(deviceId);
}

bool ZWaveProtocol::InterviewDevice(const std::string& deviceId) {
    return RefreshNodeInfo(ParseNodeId(deviceId));
}

SmartHomeSecurityLevel ZWaveProtocol::GetSecurityLevel() const {
    // As strong as its weakest node: one without keys means the network
    // carries unencrypted frames.
    std::lock_guard<std::mutex> lock(nodesMutex);
    SmartHomeSecurityLevel level = SmartHomeSecurityLevel::Encrypted;
    for (const auto& [id, node] : nodes) {
        if (id == controllerNodeId) continue;
        if (node.GrantedKeys == 0) return SmartHomeSecurityLevel::NoSecurity;
        if (!(node.GrantedKeys & 0x07)) level = SmartHomeSecurityLevel::Basic;
    }
    return level;
}

bool ZWaveProtocol::LoadConfig(const std::string& path) {
    // The network lives in the stick; there is no file to load it from.
    if (path.empty() || IsInitialized()) return false;
    configPath = path;
    return true;
}

bool ZWaveProtocol::SaveConfig(const std::string&) {
    // Likewise nothing to save: the stick keeps the network, and the home's
    // store keeps names and rooms.
    return false;
}

bool ZWaveProtocol::JoinNetwork(const std::string&) {
    // A controller cannot join someone else's Z-Wave network from software; it
    // is included into one by that network's primary controller, physically.
    return false;
}

bool ZWaveProtocol::LeaveNetwork() {
    // Leaving means being excluded by the primary controller, or a factory
    // reset of the stick. Neither belongs behind an API call that a caller
    // might make by accident.
    return false;
}

NetworkTopology ZWaveProtocol::GetTopology() const {
    NetworkTopology topology;
    char buf[16];
    std::snprintf(buf, sizeof buf, "%08X", homeId.load());
    topology.NetworkId = buf;

    std::lock_guard<std::mutex> lock(nodesMutex);
    for (const auto& [id, node] : nodes) {
        NetworkNode entry;
        entry.NodeId = std::to_string(static_cast<int>(node.NodeId));
        entry.DeviceId = MakeDeviceId(node.NodeId);
        // Mains-powered listening nodes route for the battery ones; that is the
        // distinction that actually shapes a Z-Wave mesh.
        entry.IsRouter = node.IsRouting && node.IsListening;
        entry.IsCoordinator = (node.NodeId == controllerNodeId);
        entry.LinkQuality = 0;
        entry.Depth = entry.IsCoordinator ? 0 : 1;
        for (uint8_t neighbour : node.Neighbors) entry.Neighbors.push_back(std::to_string(neighbour));
        topology.Nodes.push_back(entry);
        if (entry.IsRouter) ++topology.RouterCount;
        else ++topology.EndDeviceCount;
    }
    topology.MaxDepth = topology.Nodes.empty() ? 0 : 1;
    return topology;
}

std::vector<SmartHomeDeviceCategory> ZWaveProtocol::GetSupportedDeviceCategories() const {
    return {
        SmartHomeDeviceCategory::Light,
        SmartHomeDeviceCategory::Switch,
        SmartHomeDeviceCategory::Plug,
        SmartHomeDeviceCategory::Lock,
        SmartHomeDeviceCategory::Sensor,
        SmartHomeDeviceCategory::Thermostat,
        SmartHomeDeviceCategory::Blind,
    };
}

bool ZWaveProtocol::IsHardwareAvailable() const {
    // A serial port to ask. Whether a Z-Wave controller is behind it is only
    // known by asking, which Initialize() does: a port with a Zigbee stick or
    // a modem on it fails there in about half a second.
    if (controller && controller->IsOpen()) return true;
    if (controllerPathChosen) {
        const auto candidates = ZWaveSerial::SerialPort::ListCandidates();
        if (std::find(candidates.begin(), candidates.end(), controllerPath) != candidates.end()) return true;
        std::error_code ec;
        return std::filesystem::exists(UltraCanvas::PathFromUtf8(controllerPath), ec);
    }
    return !ZWaveSerial::SerialPort::ListCandidates().empty();
}

std::string ZWaveProtocol::GetHardwareInfo() const {
    const std::string port = GetOpenPort();
    if (port.empty()) return "Z-Wave controller (not connected)";
    std::string info = "Z-Wave controller on " + port;
    if (!controllerInfo.Library.empty()) info += ", " + controllerInfo.Library;
    char buf[24];
    std::snprintf(buf, sizeof buf, ", home id 0x%08X", homeId.load());
    return info + buf;
}

std::vector<std::string> ZWaveProtocol::GetAvailableAdapters() const {
    std::vector<std::string> adapters = ZWaveSerial::SerialPort::ListCandidates();
    if (!controllerPath.empty() &&
        std::find(adapters.begin(), adapters.end(), controllerPath) == adapters.end()) {
        adapters.push_back(controllerPath);
    }
    return adapters;
}

bool ZWaveProtocol::SelectAdapter(const std::string& adapterId) {
    if (adapterId.empty()) return false;
    // Changing the controller under a running driver would leave the node list
    // describing a network this stick is not on.
    if (IsInitialized()) return false;
    controllerPath = adapterId;
    controllerPathChosen = true;
    return true;
}

bool ZWaveProtocol::FormNetwork(const std::string&) {
    // A Z-Wave controller carries its own home id; the network exists as soon as
    // the stick does, and there is nothing to create.
    return IsInitialized() && homeId != 0;
}

// ============================================================================
// FACTORY FUNCTION
// ============================================================================

std::shared_ptr<ISmartHomeProtocol> CreateZWaveProtocol() {
    return std::make_shared<ZWaveProtocol>();
}

} // namespace SmartHome
} // namespace UltraCanvas
