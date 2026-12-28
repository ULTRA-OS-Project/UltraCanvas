// MatterProtocol.cpp
// The Matter backend on the in-tree stack (protocols/Matter/stack).
// Version: 2.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "MatterProtocol.h"
#include "MatterDevices.h"
#include "MatterCertificate.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8 / GetEnvUtf8

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <system_error>

#if !defined(_WIN32)
#include <sys/stat.h>
#endif

namespace UltraCanvas {
namespace SmartHome {

namespace T = MatterTlv;

namespace {

constexpr uint32_t kIdentifyCluster = 0x0003;
constexpr uint32_t kPowerSourceCluster = 0x002F;
constexpr uint32_t kBridgedBasicCluster = 0x0039;
constexpr uint32_t kSmokeCoAlarmCluster = 0x005C;
constexpr uint32_t kPowerMeasurementCluster = 0x0090;
constexpr uint32_t kEnergyMeasurementCluster = 0x0091;
constexpr uint32_t kNodeLabelAttribute = 0x0005;
constexpr uint16_t kLockTimedMs = 10000;
constexpr const char* kStateFileName = "matter-fabric.bin";

uint64_t NowMillis() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::system_clock::now().time_since_epoch())
                                     .count());
}

std::string Hex(uint64_t value) {
    char text[24];
    std::snprintf(text, sizeof text, "%llX", static_cast<unsigned long long>(value));
    return text;
}

std::string UnitId(uint64_t nodeId) { return "matter-" + Hex(nodeId); }
std::string UnitId(uint64_t nodeId, uint16_t endpoint) {
    return "matter-" + Hex(nodeId) + "-" + std::to_string(endpoint);
}

bool Contains(const std::vector<uint32_t>& list, uint32_t value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}

// A device type that says what an endpoint is part of, not what it does.
bool IsUtilityType(uint32_t type) {
    return type == MatterDeviceType::RootNode || type == MatterDeviceType::PowerSource ||
           type == MatterDeviceType::Aggregator || type == MatterDeviceType::BridgedNode ||
           type == 0x0012 /* OTA requestor */ || type == 0x0014 /* OTA provider */ ||
           type == 0x0510 /* electrical sensor */ || type == 0x0011;
}

// Whole numbers only; neither throws nor reads the locale. A missing
// parameter leaves `out` as it was.
bool ReadIntParam(const std::map<std::string, std::string>& params, const std::string& name, long minimum,
                  long maximum, long& out, std::string& error) {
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

// A decimal with a point or a comma, whatever the C locale says.
bool ReadDecimal(const std::string& source, double& out) {
    std::string text = source;
    std::replace(text.begin(), text.end(), ',', '.');
    if (text.empty()) return false;
    bool negative = false;
    size_t i = 0;
    if (text[0] == '-' || text[0] == '+') negative = text[0] == '-', i = 1;
    double value = 0, scale = 0;
    bool digits = false;
    for (; i < text.size(); ++i) {
        const char c = text[i];
        if (c >= '0' && c <= '9') {
            digits = true;
            if (scale == 0) value = value * 10 + (c - '0');
            else value += (c - '0') * scale, scale /= 10;
        } else if (c == '.' && scale == 0) {
            scale = 0.1;
        } else {
            return false;
        }
    }
    if (!digits) return false;
    out = negative ? -value : value;
    return true;
}

std::string Base64(const std::vector<uint8_t>& data) {
    static const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < data.size(); i += 3) {
        uint32_t chunk = static_cast<uint32_t>(data[i]) << 16;
        if (i + 1 < data.size()) chunk |= static_cast<uint32_t>(data[i + 1]) << 8;
        if (i + 2 < data.size()) chunk |= data[i + 2];
        out += alphabet[(chunk >> 18) & 63];
        out += alphabet[(chunk >> 12) & 63];
        out += i + 1 < data.size() ? alphabet[(chunk >> 6) & 63] : '=';
        out += i + 2 < data.size() ? alphabet[chunk & 63] : '=';
    }
    return out;
}

// "host:port", "[v6]:port", or a bare host on Matter's port.
bool ParseAddress(const std::string& text, MatterAddress& out) {
    out = MatterAddress();
    out.Port = 5540;
    std::string port;
    if (!text.empty() && text[0] == '[') {
        const size_t close = text.find(']');
        if (close == std::string::npos) return false;
        out.Host = text.substr(1, close - 1);
        if (close + 1 < text.size()) {
            if (text[close + 1] != ':') return false;
            port = text.substr(close + 2);
        }
    } else if (std::count(text.begin(), text.end(), ':') == 1) {
        const size_t colon = text.find(':');
        out.Host = text.substr(0, colon);
        port = text.substr(colon + 1);
    } else {
        out.Host = text;   // an IPv4 address, or IPv6 without a port
    }
    if (!port.empty()) {
        long value = 0;
        std::string ignored;
        if (!ReadIntParam({{"port", port}}, "port", 1, 65535, value, ignored)) return false;
        out.Port = static_cast<uint16_t>(value);
    }
    return !out.Host.empty();
}

void RgbToHueSaturation(uint8_t r, uint8_t g, uint8_t b, double& hueDegrees, double& saturation) {
    const double rf = r / 255.0, gf = g / 255.0, bf = b / 255.0;
    const double maxV = std::max({rf, gf, bf}), minV = std::min({rf, gf, bf});
    const double delta = maxV - minV;
    hueDegrees = 0;
    if (delta > 0) {
        if (maxV == rf) hueDegrees = 60 * std::fmod((gf - bf) / delta, 6.0);
        else if (maxV == gf) hueDegrees = 60 * ((bf - rf) / delta + 2);
        else hueDegrees = 60 * ((rf - gf) / delta + 4);
        if (hueDegrees < 0) hueDegrees += 360;
    }
    saturation = maxV > 0 ? delta / maxV : 0;   // 0..1
}

}  // namespace

// ============================================================================
// LIFECYCLE
// ============================================================================

MatterProtocol::MatterProtocol() : SmartHomeProtocolBase(SmartHomeProtocolType::Matter, "Matter") {
    protocolVersion = "2.0.0";
    SetCapability(ProtocolCapability::Discovery);
    SetCapability(ProtocolCapability::Pairing);
    SetCapability(ProtocolCapability::Commissioning);
    SetCapability(ProtocolCapability::Groups);
    SetCapability(ProtocolCapability::Binding);
    SetCapability(ProtocolCapability::Security);
    SetCapability(ProtocolCapability::Encryption);
    SetCapability(ProtocolCapability::MultiFabric);
    SetCapability(ProtocolCapability::LocalControl);
}

MatterProtocol::~MatterProtocol() { Shutdown(); }

std::string MatterProtocol::DefaultStoragePath() const {
    namespace fs = std::filesystem;
    fs::path root;
    const std::string home = GetEnvUtf8("HOME");
#if defined(_WIN32)
    if (const std::string local = GetEnvUtf8("LOCALAPPDATA"); !local.empty()) root = PathFromUtf8(local);
#elif defined(__APPLE__)
    if (!home.empty()) root = PathFromUtf8(home) / "Library" / "Application Support";
#else
    if (const std::string xdg = GetEnvUtf8("XDG_DATA_HOME"); !xdg.empty()) root = PathFromUtf8(xdg);
    else if (!home.empty()) root = PathFromUtf8(home) / ".local" / "share";
#endif
    if (root.empty()) return std::string();
    return PathToUtf8(root / "ULTRA" / "SmartHome" / kStateFileName);
}

void MatterProtocol::SetStoragePath(const std::string& path) {
    std::lock_guard<std::mutex> lock(matterMutex);
    storagePath = path;
}

bool MatterProtocol::LoadState(std::vector<uint8_t>& state, std::string& error) const {
    namespace fs = std::filesystem;
    state.clear();
    std::string path;
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        path = storagePath;
    }
    if (path.empty()) return true;   // nowhere to keep it: a fabric for this run only
    const fs::path file = PathFromUtf8(path);
    std::error_code ec;
    if (!fs::exists(file, ec)) return true;
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        error = "the saved Matter fabric cannot be opened: " + path;
        return false;
    }
    state.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

void MatterProtocol::SaveState(const std::vector<uint8_t>& state) {
    namespace fs = std::filesystem;
    std::string path;
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        path = storagePath;
    }
    if (path.empty()) return;
    const fs::path file = PathFromUtf8(path);
    std::error_code ec;
    if (file.has_parent_path()) {
        fs::create_directories(file.parent_path(), ec);
#if !defined(_WIN32)
        ::chmod(file.parent_path().c_str(), S_IRWXU);
#endif
    }
    // The fabric's private keys are in it: written whole or not at all, and
    // readable by its owner only.
    fs::path temporary = file;
    temporary += ".new";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) {
            ReportError(-301, "the Matter fabric cannot be saved to " + path);
            return;
        }
#if !defined(_WIN32)
        ::chmod(temporary.c_str(), S_IRUSR | S_IWUSR);
#endif
        out.write(reinterpret_cast<const char*>(state.data()), static_cast<std::streamsize>(state.size()));
        out.flush();
        if (!out) {
            ReportError(-301, "the Matter fabric cannot be saved to " + path);
            return;
        }
    }
    fs::rename(temporary, file, ec);
    if (ec) ReportError(-301, "the Matter fabric cannot be saved to " + path + ": " + ec.message());
}

bool MatterProtocol::Initialize() {
    if (controller && controller->IsRunning()) return true;
    SetState(ProtocolState::Initializing);
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        if (storagePath.empty()) storagePath = DefaultStoragePath();
    }
    std::vector<uint8_t> state;
    std::string error;
    if (!LoadState(state, error)) {
        lastError = error;
        SetState(ProtocolState::Error);
        ReportError(-302, error);
        return false;
    }
    controller = std::make_unique<MatterController>();
    controller->SetAttributeCallback(
        [this](uint64_t nodeId, const MatterAttributeReport& report) { OnAttribute(nodeId, report); });
    controller->SetNodeCallback([this](uint64_t nodeId, bool online) { OnNodeOnline(nodeId, online); });
    if (!controller->Start(state, [this](const MatterBytes& bytes) { SaveState(bytes); }, error)) {
        controller.reset();
        lastError = error;
        SetState(ProtocolState::Error);
        ReportError(-302, error);
        return false;
    }
    running = true;

    SmartHomeNetworkInfo network;
    network.NetworkId = Hex(controller->Fabric().FabricId);
    network.NetworkName = "Matter fabric " + network.NetworkId;
    network.Protocol = SmartHomeProtocolType::Matter;
    network.Active = true;
    SetNetworkInfo(network);

    RebuildUnits();
    SetState(ProtocolState::Ready);
    return true;
}

void MatterProtocol::Shutdown() {
    StopDiscovery();
    running = false;
    pairing = false;
    if (controller) {
        controller->Stop();
        controller.reset();
    }
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        units.clear();
        deviceObjects.clear();
    }
    {
        std::lock_guard<std::mutex> lock(deviceMutex);
        pairedDevices.clear();
    }
    ClearNetwork();
    if (state != ProtocolState::Uninitialized) SetState(ProtocolState::Uninitialized);
}

// ============================================================================
// UNITS: the devices the home sees
// ============================================================================

void MatterProtocol::RebuildUnits() {
    if (!controller) return;
    std::map<std::string, Unit> fresh;
    for (const MatterNodeRecord& node : controller->Nodes()) {
        bool bridge = false;
        for (const auto& ep : node.Endpoints) {
            if (!Contains(ep.DeviceTypes, MatterDeviceType::BridgedNode)) continue;
            bridge = true;
            Unit unit;
            unit.DeviceId = UnitId(node.NodeId, ep.Endpoint);
            unit.NodeId = node.NodeId;
            unit.Endpoint = ep.Endpoint;
            unit.Bridged = true;
            for (uint32_t type : ep.DeviceTypes)
                if (type != MatterDeviceType::BridgedNode) unit.DeviceTypes.push_back(type);
            unit.Clusters = ep.Clusters;
            fresh[unit.DeviceId] = unit;
        }
        if (bridge) continue;
        Unit unit;
        unit.DeviceId = UnitId(node.NodeId);
        unit.NodeId = node.NodeId;
        unit.Endpoint = 1;
        const MatterEndpointInfo* chosen = nullptr;
        for (const auto& ep : node.Endpoints) {
            if (ep.Endpoint == 0) continue;
            const bool useful = std::any_of(ep.DeviceTypes.begin(), ep.DeviceTypes.end(),
                                            [](uint32_t type) { return !IsUtilityType(type); });
            if (useful) {
                chosen = &ep;
                break;
            }
        }
        if (chosen) {
            unit.Endpoint = chosen->Endpoint;
            unit.DeviceTypes = chosen->DeviceTypes;
            unit.Clusters = chosen->Clusters;
        }
        fresh[unit.DeviceId] = unit;
    }

    std::vector<std::string> gone;
    std::vector<std::string> added;
    std::vector<std::string> changed;
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        for (const auto& [id, unit] : units)
            if (!fresh.count(id)) gone.push_back(id);
        for (const auto& [id, unit] : fresh) {
            auto it = units.find(id);
            if (it == units.end()) added.push_back(id);
            else if (it->second.DeviceTypes != unit.DeviceTypes || it->second.Clusters != unit.Clusters)
                changed.push_back(id);
        }
        units = fresh;
        for (const std::string& id : gone) deviceObjects.erase(id);
        for (const std::string& id : changed) deviceObjects.erase(id);
    }
    for (const std::string& id : gone) RemovePairedDevice(id);
    for (const std::string& id : added) {
        const SmartHomeDeviceInfo info = GetUnitInfo(id);
        {
            std::lock_guard<std::mutex> lock(matterMutex);
            if (auto device = MakeMatterDevice(*this, id, info.Category)) deviceObjects[id] = device;
        }
        AddPairedDevice(info);
    }
    for (const std::string& id : changed) {
        const SmartHomeDeviceInfo info = GetUnitInfo(id);
        {
            std::lock_guard<std::mutex> lock(matterMutex);
            if (auto device = MakeMatterDevice(*this, id, info.Category)) deviceObjects[id] = device;
        }
        UpdatePairedDevice(info);
    }
}

bool MatterProtocol::FindUnit(const std::string& deviceId, Unit& out) const {
    std::lock_guard<std::mutex> lock(matterMutex);
    auto it = units.find(deviceId);
    if (it == units.end()) return false;
    out = it->second;
    return true;
}

SmartHomeDeviceCategory MatterProtocol::DetermineDeviceCategory(const std::vector<uint32_t>& deviceTypes) const {
    namespace D = MatterDeviceType;
    for (uint32_t type : deviceTypes) {
        switch (type) {
            case D::OnOffLight:
            case D::DimmableLight:
            case D::ColorTemperatureLight:
            case D::ExtendedColorLight: return SmartHomeDeviceCategory::Light;
            case D::OnOffPlug:
            case D::DimmablePlug: return SmartHomeDeviceCategory::Plug;
            case D::OnOffLightSwitch:
            case D::DimmerSwitch:
            case D::ColorDimmerSwitch:
            case D::GenericSwitch: return SmartHomeDeviceCategory::Switch;
            case D::DoorLock: return SmartHomeDeviceCategory::Lock;
            case D::WindowCovering: return SmartHomeDeviceCategory::Blind;
            case D::Thermostat: return SmartHomeDeviceCategory::Thermostat;
            case D::Fan: return SmartHomeDeviceCategory::Fan;
            case D::TemperatureSensor:
            case D::HumiditySensor:
            case D::OccupancySensor:
            case D::LightSensor:
            case D::ContactSensor:
            case D::WaterLeakDetector:
            case D::SmokeCoAlarm:
            case 0x0305:   // pressure sensor
            case 0x002C:   // air quality sensor
                return SmartHomeDeviceCategory::Sensor;
            case D::Speaker: return SmartHomeDeviceCategory::Speaker;
            default: break;
        }
    }
    return SmartHomeDeviceCategory::Unknown;
}

SmartHomeDeviceInfo MatterProtocol::UnitInfo(const Unit& unit, const MatterNodeRecord& node) const {
    SmartHomeDeviceInfo info;
    info.DeviceId = unit.DeviceId;
    info.Protocol = SmartHomeProtocolType::Matter;
    info.Category = DetermineDeviceCategory(unit.DeviceTypes);
    if (info.Category == SmartHomeDeviceCategory::Unknown && Contains(unit.Clusters, MatterCluster::OnOff))
        info.Category = SmartHomeDeviceCategory::Switch;

    T::Element value;
    std::string label;
    if (unit.Bridged) {
        if (controller && controller->GetAttribute(unit.NodeId, unit.Endpoint, kBridgedBasicCluster,
                                                   kNodeLabelAttribute, value) &&
            value.ElementType == T::Type::Utf8)
            label = value.Text();
        if (label.empty() && controller &&
            controller->GetAttribute(unit.NodeId, unit.Endpoint, kBridgedBasicCluster, 0x0003, value) &&
            value.ElementType == T::Type::Utf8)
            label = value.Text();
        if (label.empty()) label = (node.ProductName.empty() ? "Matter bridge" : node.ProductName) + " " +
                                   std::to_string(unit.Endpoint);
        info.Manufacturer = node.VendorName;
        if (controller && controller->GetAttribute(unit.NodeId, unit.Endpoint, kBridgedBasicCluster, 0x0001, value) &&
            value.ElementType == T::Type::Utf8 && !value.Data.empty())
            info.Manufacturer = value.Text();
        if (controller && controller->GetAttribute(unit.NodeId, unit.Endpoint, kBridgedBasicCluster, 0x0003, value) &&
            value.ElementType == T::Type::Utf8)
            info.Model = value.Text();
    } else {
        if (controller && controller->GetAttribute(unit.NodeId, 0, MatterCluster::BasicInformation,
                                                   kNodeLabelAttribute, value) &&
            value.ElementType == T::Type::Utf8)
            label = value.Text();
        if (label.empty()) label = node.NodeLabel;
        if (label.empty()) label = node.ProductName;
        if (label.empty()) label = "Matter device " + Hex(node.NodeId);
        info.Manufacturer = node.VendorName;
        info.Model = node.ProductName;
        info.FirmwareVersion = node.SoftwareVersion;
        info.SerialNumber = node.SerialNumber;
    }
    if (info.Manufacturer.empty()) info.Manufacturer = "Matter";
    info.Name = label;
    info.Reachable = node.Online;
    info.State = node.Online ? SmartHomeDeviceState::Online : SmartHomeDeviceState::Offline;
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        auto it = lastSeen.find(unit.NodeId);
        info.LastSeen = it != lastSeen.end() ? it->second : 0;
    }
    // Certified only for a product the CSA certified; a test device or one
    // whose maker is not on the CSA's lists is encrypted all the same.
    info.Security = node.Attestation == MatterAttestationLevel::Certified ? SmartHomeSecurityLevel::Certified
                                                                          : SmartHomeSecurityLevel::Encrypted;

    auto tag = [&](const char* name) { info.Capabilities.push_back(name); };
    if (Contains(unit.Clusters, MatterCluster::OnOff)) tag("switch");
    if (Contains(unit.Clusters, MatterCluster::LevelControl) && info.Category != SmartHomeDeviceCategory::Blind)
        tag("dimmer");
    if (Contains(unit.Clusters, MatterCluster::ColorControl)) tag("colour");
    if (Contains(unit.Clusters, MatterCluster::Thermostat)) tag("thermostat");
    if (Contains(unit.Clusters, MatterCluster::DoorLock)) tag("lock");
    if (Contains(unit.Clusters, MatterCluster::WindowCovering)) tag("position");
    if (Contains(unit.Clusters, MatterCluster::TemperatureMeasurement)) tag("temperature");
    if (Contains(unit.Clusters, MatterCluster::RelativeHumidityMeasurement)) tag("humidity");
    if (Contains(unit.Clusters, MatterCluster::OccupancySensing)) tag("motion");
    if (Contains(unit.Clusters, MatterCluster::BooleanState)) tag("contact");
    if (Contains(unit.Clusters, MatterCluster::IlluminanceMeasurement)) tag("illuminance");
    if (Contains(unit.Clusters, kPowerMeasurementCluster)) tag("power");
    if (Contains(unit.Clusters, kEnergyMeasurementCluster)) tag("energy");
    if (BatteryPercent(unit.DeviceId) >= 0) tag("battery");
    // It has a Binding list: it can switch another device directly.
    if (Contains(unit.Clusters, MatterCluster::Binding)) tag("binding");
    // On other apps' fabrics too (Apple Home, Google Home, Alexa...).
    tag("controllers");
    return info;
}

SmartHomeDeviceInfo MatterProtocol::GetUnitInfo(const std::string& deviceId) const {
    Unit unit;
    MatterNodeRecord node;
    if (!FindUnit(deviceId, unit) || !controller || !controller->GetNode(unit.NodeId, node)) {
        SmartHomeDeviceInfo info;
        info.DeviceId = deviceId;
        info.Protocol = SmartHomeProtocolType::Matter;
        info.State = SmartHomeDeviceState::Offline;
        return info;
    }
    return UnitInfo(unit, node);
}

bool MatterProtocol::GetValue(const std::string& deviceId, uint32_t clusterId, uint32_t attributeId,
                              T::Element& out) const {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) return false;
    return controller->GetAttribute(unit.NodeId, unit.Endpoint, clusterId, attributeId, out) &&
           out.ElementType != T::Type::Null;
}

bool MatterProtocol::HasCluster(const std::string& deviceId, uint32_t clusterId) const {
    Unit unit;
    return FindUnit(deviceId, unit) && Contains(unit.Clusters, clusterId);
}

int MatterProtocol::BatteryPercent(const std::string& deviceId) const {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) return -1;
    // The device's own endpoint first; a node that is one device often
    // describes its battery on another (the root, or an endpoint of its own).
    std::vector<uint16_t> endpoints = {unit.Endpoint};
    if (!unit.Bridged) {
        MatterNodeRecord node;
        if (controller->GetNode(unit.NodeId, node))
            for (const auto& ep : node.Endpoints)
                if (ep.Endpoint != unit.Endpoint && Contains(ep.Clusters, kPowerSourceCluster))
                    endpoints.push_back(ep.Endpoint);
    }
    for (uint16_t ep : endpoints) {
        T::Element value;
        if (controller->GetAttribute(unit.NodeId, ep, kPowerSourceCluster, 0x000C, value) &&
            value.ElementType == T::Type::Unsigned)
            return static_cast<int>(std::min<uint64_t>(value.UInt, 200) / 2);   // half-percent steps
    }
    return -1;
}

bool MatterProtocol::SetUnitName(const std::string& deviceId, const std::string& name) {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) return false;
    std::string error;
    const std::string label = name.substr(0, 32);   // the attribute holds 32 bytes at most
    const bool ok = unit.Bridged ? controller->Write(unit.NodeId, unit.Endpoint, kBridgedBasicCluster,
                                                     kNodeLabelAttribute, T::Str(T::Anonymous, label), error)
                                 : controller->Write(unit.NodeId, 0, MatterCluster::BasicInformation,
                                                     kNodeLabelAttribute, T::Str(T::Anonymous, label), error);
    if (!ok) lastError = error;
    return ok;
}

bool MatterProtocol::Refresh(const std::string& deviceId) {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) return false;
    MatterPath path;
    path.Endpoint = unit.Endpoint;
    std::vector<MatterAttributeReport> reports;
    std::string error;
    if (!controller->Read(unit.NodeId, {path}, reports, error)) {
        lastError = error;
        return false;
    }
    return true;
}

// ============================================================================
// CONTROLLER EVENTS (its threads; no lock of ours is held when they come)
// ============================================================================

void MatterProtocol::OnAttribute(uint64_t nodeId, const MatterAttributeReport& report) {
    std::vector<std::string> affected;
    std::vector<std::pair<std::string, OnAttributeChange>> subscribers;
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        lastSeen[nodeId] = NowMillis();
        for (const auto& [id, unit] : units) {
            if (unit.NodeId != nodeId) continue;
            if (unit.Endpoint == report.Path.Endpoint || report.Path.Endpoint == 0) affected.push_back(id);
        }
        for (const auto& [key, callback] : attributeSubscriptions) {
            const auto& [deviceId, endpoint, cluster, attribute] = key;
            auto it = units.find(deviceId);
            if (it == units.end() || it->second.NodeId != nodeId) continue;
            if (endpoint == report.Path.Endpoint && cluster == report.Path.Cluster &&
                attribute == report.Path.Attribute)
                subscribers.emplace_back(deviceId, callback);
        }
    }
    if (report.Path.Cluster == MatterCluster::Descriptor) RebuildUnits();   // a bridge gained or lost a device
    for (const std::string& id : affected) UpdatePairedDevice(GetUnitInfo(id));
    if (subscribers.empty()) return;
    const std::string text = report.Data.ElementType == T::Type::Utf8 ? report.Data.Text() : report.Data.ToString();
    for (const auto& [deviceId, callback] : subscribers)
        callback(deviceId, report.Path.Endpoint, report.Path.Cluster, report.Path.Attribute, text);
}

void MatterProtocol::OnNodeOnline(uint64_t nodeId, bool online) {
    std::vector<std::string> affected;
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        if (online) lastSeen[nodeId] = NowMillis();
        for (const auto& [id, unit] : units)
            if (unit.NodeId == nodeId) affected.push_back(id);
    }
    for (const std::string& id : affected) UpdatePairedDevice(GetUnitInfo(id));
}

// ============================================================================
// HARDWARE / NETWORK
// ============================================================================

bool MatterProtocol::IsHardwareAvailable() const {
    // Matter rides on the home's IP network: a socket is all it needs.
    return controller ? controller->IsRunning() : true;
}

std::vector<std::string> MatterProtocol::GetAvailableAdapters() const { return {"ip"}; }

bool MatterProtocol::SelectAdapter(const std::string& adapterId) {
    if (adapterId != "ip" && !adapterId.empty()) return false;
    selectedAdapter = "ip";
    return true;
}

std::string MatterProtocol::GetHardwareInfo() const {
    if (!controller || !controller->IsRunning()) return "Matter controller (not started)";
    return "Matter controller on UDP port " + std::to_string(controller->LocalPort()) + ", fabric " +
           Hex(controller->Fabric().FabricId);
}

bool MatterProtocol::FormNetwork(const std::string&) {
    // The controller's fabric is made the first time it starts.
    return Initialize();
}

bool MatterProtocol::JoinNetwork(const std::string&) {
    // Joining another controller's fabric means being commissioned by it as
    // a device; this program is a controller, not a device.
    return false;
}

bool MatterProtocol::LeaveNetwork() {
    // Leaving would mean throwing away the fabric and losing every device
    // on it: not something behind a call made by accident. Remove the
    // devices one by one instead.
    return false;
}

NetworkTopology MatterProtocol::GetTopology() const {
    NetworkTopology topology;
    if (!controller) return topology;
    topology.NetworkId = Hex(controller->Fabric().FabricId);
    NetworkNode self;
    self.NodeId = Hex(controller->Fabric().NodeId);
    self.IsCoordinator = true;
    topology.Nodes.push_back(self);
    std::lock_guard<std::mutex> lock(matterMutex);
    for (const auto& [id, unit] : units) {
        NetworkNode node;
        node.NodeId = Hex(unit.NodeId);
        node.DeviceId = id;
        node.ParentId = self.NodeId;
        node.Depth = 1;
        topology.Nodes.push_back(node);
        ++topology.EndDeviceCount;
    }
    topology.MaxDepth = topology.Nodes.size() > 1 ? 1 : 0;
    return topology;
}

// ============================================================================
// DISCOVERY AND PAIRING
// ============================================================================

bool MatterProtocol::StartDiscovery(int timeoutSeconds) {
    if (!controller || discovering) return false;
    if (discoveryThread.joinable()) discoveryThread.join();
    ClearDiscoveredDevices();
    discovering = true;
    const int seconds = std::max(1, std::min(timeoutSeconds, 30));
    discoveryThread = std::thread([this, seconds] {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
        while (discovering && running && std::chrono::steady_clock::now() < deadline) {
            for (const auto& entry : controller->BrowseCommissionable(2000)) {
                auto value = [&](const char* key) {
                    auto it = entry.find(key);
                    return it == entry.end() ? std::string() : it->second;
                };
                SmartHomeDeviceInfo info;
                info.DeviceId = "matterc-" + value("instance");
                info.Protocol = SmartHomeProtocolType::Matter;
                info.State = SmartHomeDeviceState::Pairing;
                info.Reachable = true;
                info.Name = value("DN").empty() ? "Matter device (pairing code " + value("D") + ")" : value("DN");
                info.Model = value("VP");
                info.Manufacturer = "Matter";
                info.LastSeen = NowMillis();
                MatterAddress address;
                address.Host = value("address");
                long port = 5540;
                std::string ignored;
                ReadIntParam(entry, "port", 1, 65535, port, ignored);
                address.Port = static_cast<uint16_t>(port);
                {
                    std::lock_guard<std::mutex> lock(matterMutex);
                    discoveredAddresses[info.DeviceId] = address;
                }
                AddDiscoveredDevice(info);
            }
        }
        discovering = false;
    });
    return true;
}

void MatterProtocol::StopDiscovery() {
    discovering = false;
    if (discoveryThread.joinable()) discoveryThread.join();
}

bool MatterProtocol::StartPairing(int) {
    // Matter has no join mode: a device is added with its code. This marks
    // the window in which the home forwards codes here.
    if (!controller) return false;
    pairing = true;
    return true;
}

void MatterProtocol::StopPairing() { pairing = false; }

bool MatterProtocol::PermitJoin(int timeoutSeconds) { return StartPairing(timeoutSeconds); }

bool MatterProtocol::Commission(const MatterSetupPayload& payload, const MatterAddress* address) {
    if (!controller) {
        lastError = "the Matter backend is not started";
        ReportError(-303, lastError);
        return false;
    }
    MatterNodeRecord record;
    std::string error;
    const bool wasPairing = pairing;
    SetState(ProtocolState::Pairing);
    const bool ok = controller->Commission(payload, address, 120, record, error,
                                           [this](const std::string& step) { Log(2, "Matter: " + step); });
    SetState(ProtocolState::Ready);
    pairing = wasPairing;
    if (!ok) {
        lastError = error;
        ReportError(-304, "Matter commissioning failed: " + error);
        return false;
    }
    if (record.Attestation != MatterAttestationLevel::Certified)
        Log(1, std::string("Matter: device ") + Hex(record.NodeId) + " added, but it is not a certified product (" +
                   MatterAttestation::LevelName(record.Attestation) + ")");
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        lastSeen[record.NodeId] = NowMillis();
    }
    RebuildUnits();
    return true;
}

bool MatterProtocol::CommissionWithCode(const std::string& setupCode) {
    MatterSetupPayload payload;
    std::string error;
    if (!ParseMatterSetupCode(setupCode, payload, error)) {
        lastError = error;
        ReportError(-305, error);
        return false;
    }
    return Commission(payload, nullptr);
}

bool MatterProtocol::CommissionWithQR(const std::string& qrPayload) { return CommissionWithCode(qrPayload); }

bool MatterProtocol::CommissionWithParams(const MatterCommissioningParams& params) {
    if (!params.QRCode.empty()) return CommissionWithCode(params.QRCode);
    if (!params.SetupCode.empty()) return CommissionWithCode(params.SetupCode);
    MatterSetupPayload payload;
    payload.Passcode = params.SetupPinCode;
    payload.Discriminator = params.Discriminator & 0x0FFF;
    payload.VendorId = params.VendorId;
    payload.ProductId = params.ProductId;
    if (!IsValidMatterPasscode(payload.Passcode)) {
        lastError = "that setup PIN is not a valid Matter passcode";
        ReportError(-305, lastError);
        return false;
    }
    return Commission(payload, nullptr);
}

bool MatterProtocol::CommissionAt(const std::string& setupCode, const std::string& addressText) {
    MatterSetupPayload payload;
    std::string error;
    if (!ParseMatterSetupCode(setupCode, payload, error)) {
        lastError = error;
        ReportError(-305, error);
        return false;
    }
    MatterAddress address;
    if (!ParseAddress(addressText, address)) {
        lastError = "not an address: " + addressText;
        ReportError(-305, lastError);
        return false;
    }
    return Commission(payload, &address);
}

bool MatterProtocol::PairDevice(const std::string& deviceId, const std::map<std::string, std::string>& params) {
    std::string code;
    for (const char* key : {"code", "setupCode", "qr", "qrCode"}) {
        auto it = params.find(key);
        if (it != params.end() && !it->second.empty()) code = it->second;
    }
    if (code.empty()) {
        lastError = "a Matter device is added with its setup code (\"code\")";
        ReportError(-305, lastError);
        return false;
    }
    auto address = params.find("address");
    if (address != params.end() && !address->second.empty()) return CommissionAt(code, address->second);
    MatterAddress known;
    bool haveKnown = false;
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        auto it = discoveredAddresses.find(deviceId);
        if (it != discoveredAddresses.end() && !it->second.Host.empty()) known = it->second, haveKnown = true;
    }
    MatterSetupPayload payload;
    std::string error;
    if (!ParseMatterSetupCode(code, payload, error)) {
        lastError = error;
        ReportError(-305, error);
        return false;
    }
    return Commission(payload, haveKnown ? &known : nullptr);
}

std::string MatterProtocol::GetLastError() const { return lastError; }

// ============================================================================
// DEVICES
// ============================================================================

bool MatterProtocol::RemoveDevice(const std::string& deviceId) {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) return false;
    // A device behind a bridge is the bridge's to remove; taking this
    // fabric off the bridge removes every device on it, so only the bridge
    // as a whole goes.
    std::string error;
    const bool removed = controller->RemoveNode(unit.NodeId, true, error);
    if (!removed) {
        lastError = error;
        ReportError(-306, "the Matter device could not be told it was removed (" + error +
                              "); it is forgotten here, and may need a factory reset before it can be added again");
    }
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        lastSeen.erase(unit.NodeId);
        for (auto it = openWindows.begin(); it != openWindows.end();) {
            auto found = units.find(it->first);
            if (found != units.end() && found->second.NodeId == unit.NodeId) it = openWindows.erase(it);
            else ++it;
        }
    }
    RebuildUnits();
    return true;
}

bool MatterProtocol::UnpairDevice(const std::string& deviceId) { return RemoveDevice(deviceId); }

bool MatterProtocol::InterviewDevice(const std::string& deviceId) {
    if (!Refresh(deviceId)) return false;
    RebuildUnits();
    return true;
}

std::vector<std::shared_ptr<ISmartHomeDevice>> MatterProtocol::GetDevices() const {
    std::lock_guard<std::mutex> lock(matterMutex);
    std::vector<std::shared_ptr<ISmartHomeDevice>> out;
    for (const auto& [id, device] : deviceObjects) out.push_back(device);
    return out;
}

std::shared_ptr<ISmartHomeDevice> MatterProtocol::GetDevice(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(matterMutex);
    auto it = deviceObjects.find(deviceId);
    return it == deviceObjects.end() ? nullptr : it->second;
}

std::vector<SmartHomeDeviceInfo> MatterProtocol::GetPairedDevices() {
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        for (const auto& [id, unit] : units) ids.push_back(id);
    }
    std::vector<SmartHomeDeviceInfo> out;
    for (const std::string& id : ids) out.push_back(GetUnitInfo(id));
    return out;
}

bool MatterProtocol::GetDeviceState(const std::string& deviceId, std::map<std::string, std::string>& out) {
    Unit unit;
    if (!FindUnit(deviceId, unit)) return false;
    const SmartHomeDeviceInfo info = GetUnitInfo(deviceId);
    out["online"] = info.Reachable ? "true" : "false";
    T::Element v;
    if (GetValue(deviceId, MatterCluster::OnOff, 0, v) && v.ElementType == T::Type::Boolean)
        out["on"] = v.Boolean ? "true" : "false";
    if (GetValue(deviceId, MatterCluster::LevelControl, 0, v) && v.ElementType == T::Type::Unsigned) {
        out["level"] = std::to_string(v.UInt);
        out["brightness"] = std::to_string(std::lround(v.UInt * 100.0 / 254.0));
    }
    if (GetValue(deviceId, MatterCluster::ColorControl, 0, v) && v.ElementType == T::Type::Unsigned)
        out["hue"] = std::to_string(std::lround(v.UInt * 360.0 / 254.0));
    if (GetValue(deviceId, MatterCluster::ColorControl, 1, v) && v.ElementType == T::Type::Unsigned)
        out["saturation"] = std::to_string(v.UInt);
    if (GetValue(deviceId, MatterCluster::ColorControl, 7, v) && v.ElementType == T::Type::Unsigned && v.UInt > 0) {
        out["mireds"] = std::to_string(v.UInt);
        out["colorTemp"] = std::to_string(1000000 / v.UInt);
    }
    if (GetValue(deviceId, MatterCluster::DoorLock, 0, v) && v.ElementType == T::Type::Unsigned)
        out["locked"] = v.UInt == 1 ? "true" : "false";
    if (GetValue(deviceId, MatterCluster::WindowCovering, 0x0E, v) && v.ElementType == T::Type::Unsigned)
        out["position"] = std::to_string(100 - std::min<uint64_t>(v.UInt, 10000) / 100);
    auto centi = [&](uint32_t cluster, uint32_t attribute, const char* name) {
        if (!GetValue(deviceId, cluster, attribute, v)) return;
        double number = 0;
        if (v.ElementType == T::Type::Signed) number = static_cast<double>(v.Int);
        else if (v.ElementType == T::Type::Unsigned) number = static_cast<double>(v.UInt);
        else return;
        char text[32];
        std::snprintf(text, sizeof text, "%.2f", number / 100.0);
        std::string s = text;
        std::replace(s.begin(), s.end(), ',', '.');
        out[name] = s;
    };
    centi(MatterCluster::Thermostat, 0x00, "temperature");
    centi(MatterCluster::Thermostat, 0x12, "heatSetpoint");
    centi(MatterCluster::Thermostat, 0x11, "coolSetpoint");
    if (!out.count("temperature")) centi(MatterCluster::TemperatureMeasurement, 0, "temperature");
    centi(MatterCluster::RelativeHumidityMeasurement, 0, "humidity");
    if (GetValue(deviceId, MatterCluster::Thermostat, 0x1C, v) && v.ElementType == T::Type::Unsigned) {
        static const char* modes[] = {"off", "auto", "", "cool", "heat", "heat", "", "fan", "dry", "sleep"};
        if (v.UInt < 10 && *modes[v.UInt]) out["mode"] = modes[v.UInt];
    }
    if (GetValue(deviceId, MatterCluster::OccupancySensing, 0, v) && v.ElementType == T::Type::Unsigned)
        out["motion"] = (v.UInt & 1) ? "true" : "false";
    if (GetValue(deviceId, MatterCluster::BooleanState, 0, v) && v.ElementType == T::Type::Boolean)
        out["state"] = v.Boolean ? "true" : "false";
    if (GetValue(deviceId, MatterCluster::IlluminanceMeasurement, 0, v) && v.ElementType == T::Type::Unsigned)
        out["illuminance"] = std::to_string(v.UInt == 0 ? 0 : std::lround(std::pow(10.0, (v.UInt - 1) / 10000.0)));
    const int battery = BatteryPercent(deviceId);
    if (battery >= 0) out["battery"] = std::to_string(battery);
    return true;
}

// ============================================================================
// COMMANDS
// ============================================================================

bool MatterProtocol::SendCommand(const std::string& deviceId, const std::string& command,
                                 const std::map<std::string, std::string>& params) {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) {
        lastError = "no such Matter device: " + deviceId;
        ReportError(-300, lastError);
        return false;
    }
    std::string error;
    long endpointValue = unit.Endpoint;
    if (!ReadIntParam(params, "endpoint", 0, 0xFFFE, endpointValue, error)) {
        lastError = error;
        ReportError(-307, error);
        return false;
    }
    const uint16_t ep = static_cast<uint16_t>(endpointValue);
    const uint64_t node = unit.NodeId;
    auto invoke = [&](uint32_t cluster, uint32_t cmd, std::vector<T::Element> fields, uint16_t timedMs = 0) {
        return controller->Invoke(node, ep, cluster, cmd, T::Struct(T::Anonymous, std::move(fields)), nullptr,
                                  error, timedMs);
    };
    auto fail = [&](const std::string& message) {
        lastError = message;
        ReportError(-308, message);
        return false;
    };
    long transition = -1;
    if (!ReadIntParam(params, "transition", 0, 0xFFFE, transition, error)) return fail(error);
    auto transitionField = [&](uint32_t tag, bool nullable) {
        if (transition >= 0) return T::UInt(tag, static_cast<uint64_t>(transition));
        return nullable ? T::Null(tag) : T::UInt(tag, 0);
    };
    auto setLevel = [&](long level) {
        return invoke(MatterCluster::LevelControl, 0x04,
                      {T::UInt(0, static_cast<uint64_t>(level)), transitionField(1, true), T::UInt(2, 0),
                       T::UInt(3, 0)});
    };
    auto setHueSaturation = [&](double hueDegrees, long saturation) {
        const long hue = std::lround(std::fmod(hueDegrees, 360.0) * 254.0 / 360.0);
        return invoke(MatterCluster::ColorControl, 0x06,
                      {T::UInt(0, static_cast<uint64_t>(hue)), T::UInt(1, static_cast<uint64_t>(saturation)),
                       transitionField(2, false), T::UInt(3, 0), T::UInt(4, 0)});
    };

    bool ok = false;
    if (command == "on" || command == "turnOn") {
        ok = invoke(MatterCluster::OnOff, 0x01, {});
    } else if (command == "off" || command == "turnOff") {
        ok = invoke(MatterCluster::OnOff, 0x00, {});
    } else if (command == "toggle") {
        ok = invoke(MatterCluster::OnOff, 0x02, {});
    } else if (command == "setLevel" || command == "setBrightness") {
        long level = -1, brightness = -1;
        if (!ReadIntParam(params, "level", 0, 255, level, error) ||
            !ReadIntParam(params, "brightness", 0, 100, brightness, error))
            return fail(error);
        if (level < 0 && brightness >= 0) level = std::lround(brightness * 254.0 / 100.0);
        if (level < 0) return fail("setBrightness needs \"level\" (0-254) or \"brightness\" (0-100)");
        ok = setLevel(std::min(level, 254L));
    } else if (command == "setColor") {
        long hue = -1, saturation = -1, r = -1, g = -1, b = -1;
        if (!ReadIntParam(params, "hue", 0, 360, hue, error) ||
            !ReadIntParam(params, "saturation", 0, 254, saturation, error) ||
            !ReadIntParam(params, "r", 0, 255, r, error) || !ReadIntParam(params, "g", 0, 255, g, error) ||
            !ReadIntParam(params, "b", 0, 255, b, error))
            return fail(error);
        if (r >= 0 && g >= 0 && b >= 0) {
            double h = 0, s = 0;
            RgbToHueSaturation(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), h, s);
            ok = setHueSaturation(h, std::lround(s * 254));
        } else if (hue >= 0) {
            ok = setHueSaturation(static_cast<double>(hue), saturation < 0 ? 254 : saturation);
        } else {
            return fail("setColor needs \"hue\" and \"saturation\", or \"r\", \"g\" and \"b\"");
        }
    } else if (command == "setColorTemp") {
        long kelvin = -1, mireds = -1;
        if (!ReadIntParam(params, "colorTemp", 1000, 20000, kelvin, error) ||
            !ReadIntParam(params, "mireds", 1, 0xFEFF, mireds, error))
            return fail(error);
        if (mireds < 0 && kelvin > 0) mireds = std::lround(1000000.0 / kelvin);
        if (mireds < 0) return fail("setColorTemp needs \"colorTemp\" (kelvin) or \"mireds\"");
        ok = invoke(MatterCluster::ColorControl, 0x0A,
                    {T::UInt(0, static_cast<uint64_t>(mireds)), transitionField(1, false), T::UInt(2, 0),
                     T::UInt(3, 0)});
    } else if (command == "setLight") {
        auto on = params.find("on");
        if (on != params.end() && on->second == "false") {
            ok = invoke(MatterCluster::OnOff, 0x00, {});
        } else {
            long brightness = -1, r = -1, g = -1, b = -1;
            if (!ReadIntParam(params, "brightness", 0, 255, brightness, error) ||
                !ReadIntParam(params, "r", 0, 255, r, error) || !ReadIntParam(params, "g", 0, 255, g, error) ||
                !ReadIntParam(params, "b", 0, 255, b, error))
                return fail(error);
            if (brightness >= 0 && Contains(unit.Clusters, MatterCluster::LevelControl))
                ok = setLevel(std::max(1L, std::lround(brightness * 254.0 / 255.0)));
            else
                ok = invoke(MatterCluster::OnOff, 0x01, {});
            if (ok && r >= 0 && g >= 0 && b >= 0 && Contains(unit.Clusters, MatterCluster::ColorControl)) {
                double h = 0, s = 0;
                RgbToHueSaturation(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b), h,
                                   s);
                ok = setHueSaturation(h, std::lround(s * 254));
            }
        }
    } else if (command == "lock" || command == "unlock") {
        std::vector<T::Element> fields;
        auto pin = params.find("pin");
        if (pin != params.end() && !pin->second.empty())
            fields.push_back(T::Octets(0, T::Bytes(pin->second.begin(), pin->second.end())));
        // Door locks take these only as a timed interaction.
        ok = invoke(MatterCluster::DoorLock, command == "lock" ? 0x00 : 0x01, std::move(fields), kLockTimedMs);
    } else if (command == "open") {
        ok = invoke(MatterCluster::WindowCovering, 0x00, {});
    } else if (command == "close") {
        ok = invoke(MatterCluster::WindowCovering, 0x01, {});
    } else if (command == "stop") {
        ok = invoke(MatterCluster::WindowCovering, 0x02, {});
    } else if (command == "setPosition") {
        long position = -1;   // percent open
        if (!ReadIntParam(params, "position", 0, 100, position, error)) return fail(error);
        if (position < 0) return fail("setPosition needs \"position\" (0-100, percent open)");
        ok = invoke(MatterCluster::WindowCovering, 0x05, {T::UInt(0, static_cast<uint64_t>((100 - position) * 100))});
    } else if (command == "setTargetTemp") {
        auto it = params.find("temperature");
        double celsius = 0;
        if (it == params.end() || !ReadDecimal(it->second, celsius) || celsius < -27 || celsius > 327)
            return fail("setTargetTemp needs \"temperature\" in degrees Celsius");
        T::Element mode;
        const bool cooling = GetValue(deviceId, MatterCluster::Thermostat, 0x1C, mode) &&
                             mode.ElementType == T::Type::Unsigned && mode.UInt == 3;
        ok = controller->Write(node, ep, MatterCluster::Thermostat, cooling ? 0x11 : 0x12,
                               T::Int(T::Anonymous, std::lround(celsius * 100)), error);
    } else if (command == "setMode") {
        auto it = params.find("mode");
        static const std::map<std::string, uint64_t> modes = {
            {"off", 0}, {"auto", 1}, {"cool", 3}, {"heat", 4}, {"fan", 7}, {"dry", 8}};
        if (it == params.end() || !modes.count(it->second))
            return fail("setMode needs \"mode\": off, auto, cool, heat, fan or dry");
        ok = controller->Write(node, ep, MatterCluster::Thermostat, 0x1C, T::UInt(T::Anonymous, modes.at(it->second)),
                               error);
    } else if (command == "identify") {
        long seconds = 10;
        if (!ReadIntParam(params, "seconds", 0, 0xFFFF, seconds, error)) return fail(error);
        ok = invoke(kIdentifyCluster, 0x00, {T::UInt(0, static_cast<uint64_t>(seconds))});
    } else if (command == "refresh") {
        ok = Refresh(deviceId);
        if (!ok) error = lastError;
    } else {
        return fail("the Matter backend has no command \"" + command + "\"");
    }
    if (!ok) return fail(command + ": " + error);
    return true;
}

bool MatterProtocol::SendGroupCommand(uint16_t groupId, const std::string& command,
                                      const std::map<std::string, std::string>& params) {
    std::vector<std::string> members;
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        auto it = groupMembers.find(groupId);
        if (it == groupMembers.end()) return false;
        members = it->second;
    }
    bool all = !members.empty();
    for (const std::string& id : members) all = SendCommand(id, command, params) && all;
    return all;
}

// ============================================================================
// GROUPS: kept by this controller, sent to each member in turn
// ============================================================================

bool MatterProtocol::CreateGroup(uint16_t groupId, const std::string& name) {
    std::lock_guard<std::mutex> lock(matterMutex);
    if (groups.count(groupId)) return false;
    groups[groupId] = name;
    groupMembers[groupId];
    return true;
}

bool MatterProtocol::DeleteGroup(uint16_t groupId) {
    std::lock_guard<std::mutex> lock(matterMutex);
    groupMembers.erase(groupId);
    return groups.erase(groupId) > 0;
}

bool MatterProtocol::AddToGroup(const std::string& deviceId, uint16_t groupId) {
    std::lock_guard<std::mutex> lock(matterMutex);
    if (!groups.count(groupId) || !units.count(deviceId)) return false;
    auto& members = groupMembers[groupId];
    if (std::find(members.begin(), members.end(), deviceId) == members.end()) members.push_back(deviceId);
    return true;
}

bool MatterProtocol::RemoveFromGroup(const std::string& deviceId, uint16_t groupId) {
    std::lock_guard<std::mutex> lock(matterMutex);
    auto it = groupMembers.find(groupId);
    if (it == groupMembers.end()) return false;
    auto& members = it->second;
    const auto before = members.size();
    members.erase(std::remove(members.begin(), members.end(), deviceId), members.end());
    return members.size() != before;
}

std::vector<uint16_t> MatterProtocol::GetGroups() const {
    std::lock_guard<std::mutex> lock(matterMutex);
    std::vector<uint16_t> out;
    for (const auto& [id, name] : groups) out.push_back(id);
    return out;
}

std::vector<std::string> MatterProtocol::GetGroupMembers(uint16_t groupId) const {
    std::lock_guard<std::mutex> lock(matterMutex);
    auto it = groupMembers.find(groupId);
    return it == groupMembers.end() ? std::vector<std::string>() : it->second;
}

// ===== BINDING / OTA: not offered =====

// ===== BINDING =====

bool MatterProtocol::BindDevices(const std::string& sourceId, const std::string& targetId) {
    Unit source, target;
    if (!controller || !FindUnit(sourceId, source) || !FindUnit(targetId, target)) {
        lastError = "both devices must be Matter devices of this home";
        return false;
    }
    if (!Contains(source.Clusters, MatterCluster::Binding)) {
        lastError = "that device cannot control others directly (it has no Binding cluster)";
        return false;
    }
    // What the source sends (its client clusters) that the target serves.
    static const uint32_t kBindable[] = {MatterCluster::OnOff,        MatterCluster::LevelControl,
                                         MatterCluster::ColorControl, MatterCluster::WindowCovering,
                                         MatterCluster::DoorLock,     MatterCluster::Thermostat,
                                         0x0202 /* Fan Control */,    0x0062 /* Scenes Management */,
                                         0x0005 /* Scenes */};
    std::vector<uint32_t> sends;
    T::Element clients;
    if (controller->GetAttribute(source.NodeId, source.Endpoint, MatterCluster::Descriptor, 2, clients))
        for (const auto& c : clients.Items)
            if (c.ElementType == T::Type::Unsigned) sends.push_back(static_cast<uint32_t>(c.UInt));
    if (sends.empty()) sends.push_back(MatterCluster::OnOff);   // not reported yet: a switch at least switches
    std::vector<uint32_t> clusters;
    for (uint32_t c : kBindable)
        if (Contains(sends, c) && Contains(target.Clusters, c)) clusters.push_back(c);
    if (clusters.empty()) {
        lastError = "the target has nothing the source can control";
        return false;
    }
    std::string error;
    if (!controller->Bind(source.NodeId, source.Endpoint, target.NodeId, target.Endpoint, clusters, error)) {
        lastError = error;
        return false;
    }
    return true;
}

bool MatterProtocol::UnbindDevices(const std::string& sourceId, const std::string& targetId) {
    Unit source, target;
    if (!controller || !FindUnit(sourceId, source) || !FindUnit(targetId, target)) {
        lastError = "both devices must be Matter devices of this home";
        return false;
    }
    std::string error;
    if (!controller->Unbind(source.NodeId, source.Endpoint, target.NodeId, target.Endpoint, error)) {
        lastError = error;
        return false;
    }
    return true;
}

std::vector<std::string> MatterProtocol::GetBindings(const std::string& deviceId) const {
    Unit unit;
    T::Element list;
    if (!controller || !FindUnit(deviceId, unit) ||
        !controller->GetAttribute(unit.NodeId, unit.Endpoint, MatterCluster::Binding, 0, list))
        return {};
    std::vector<std::string> out;
    std::lock_guard<std::mutex> lock(matterMutex);
    for (const MatterBindingTarget& b : MatterController::ParseBindings(list)) {
        if (!b.HasNode) continue;   // a group binding names no device
        std::string id;
        for (const auto& [uid, u] : units)
            if (u.NodeId == b.Node && (!b.HasEndpoint || !u.Bridged || u.Endpoint == b.Endpoint)) {
                id = uid;
                break;
            }
        if (!id.empty() && std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
    }
    return out;
}

// ===== OTHER APPS ON A DEVICE =====

std::vector<SmartHomeDeviceController> MatterProtocol::GetDeviceControllers(const std::string& deviceId) {
    Unit unit;
    MatterNodeRecord node;
    if (!controller || !FindUnit(deviceId, unit) || !controller->GetNode(unit.NodeId, node)) return {};
    std::vector<MatterFabricDescriptor> fabrics;
    std::string error;
    if (!controller->ReadFabrics(unit.NodeId, fabrics, error)) {
        lastError = error;
        return {};
    }
    std::vector<SmartHomeDeviceController> out;
    for (const auto& f : fabrics) {
        SmartHomeDeviceController c;
        c.Index = f.FabricIndex;
        c.Name = f.Label;
        c.VendorId = f.VendorId;
        c.FabricId = f.FabricId;
        c.IsThisApp = f.FabricIndex == node.FabricIndex;
        out.push_back(std::move(c));
    }
    return out;
}

bool MatterProtocol::RemoveDeviceController(const std::string& deviceId, int index) {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) {
        lastError = "not a Matter device of this home";
        return false;
    }
    if (index < 1 || index > 254) {
        lastError = "no such fabric index";
        return false;
    }
    std::string error;
    if (!controller->RemoveFabricFromNode(unit.NodeId, static_cast<uint8_t>(index), error)) {
        lastError = error;
        return false;
    }
    return true;
}

bool MatterProtocol::StartOTAUpdate(const std::string&, const std::string&) { return false; }
int MatterProtocol::GetOTAProgress(const std::string&) const { return -1; }
bool MatterProtocol::CancelOTAUpdate(const std::string&) { return false; }

// ===== SECURITY =====

SmartHomeSecurityLevel MatterProtocol::GetSecurityLevel() const { return SmartHomeSecurityLevel::Certified; }

bool MatterProtocol::SetNetworkKey(const std::vector<uint8_t>&) {
    // Sessions are keyed per device by PASE and CASE; there is no network key.
    return false;
}

// ===== CONFIGURATION =====

bool MatterProtocol::LoadConfig(const std::string& path) {
    if (controller) return false;   // the fabric in use stays the one in use
    namespace fs = std::filesystem;
    std::error_code ec;
    std::string file = path;
    if (!path.empty() && fs::is_directory(PathFromUtf8(path), ec))
        file = PathToUtf8(PathFromUtf8(path) / kStateFileName);
    SetStoragePath(file);
    return true;
}

bool MatterProtocol::SaveConfig(const std::string& path) {
    // A copy of the fabric - keep it as safe as the original.
    if (!controller || path.empty()) return false;
    const MatterBytes state = controller->SerializeState();
    const std::filesystem::path file = PathFromUtf8(path);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out) return false;
#if !defined(_WIN32)
    ::chmod(file.c_str(), S_IRUSR | S_IWUSR);
#endif
    out.write(reinterpret_cast<const char*>(state.data()), static_cast<std::streamsize>(state.size()));
    return static_cast<bool>(out);
}

std::vector<SmartHomeDeviceCategory> MatterProtocol::GetSupportedDeviceCategories() const {
    return {SmartHomeDeviceCategory::Light,      SmartHomeDeviceCategory::Switch, SmartHomeDeviceCategory::Plug,
            SmartHomeDeviceCategory::Thermostat, SmartHomeDeviceCategory::Lock,   SmartHomeDeviceCategory::Blind,
            SmartHomeDeviceCategory::Sensor,     SmartHomeDeviceCategory::Fan};
}

// ============================================================================
// MATTER-SPECIFIC
// ============================================================================

bool MatterProtocol::AddFabric(const MatterFabric&) {
    // The controller keeps one fabric of its own; to join a device to
    // another one, open a commissioning window on it.
    return false;
}

bool MatterProtocol::RemoveFabric(uint64_t) { return false; }

std::vector<MatterFabric> MatterProtocol::GetFabrics() const {
    if (!controller) return {};
    const MatterFabricKeys& keys = controller->Fabric();
    MatterFabric fabric;
    fabric.FabricId = keys.FabricId;
    fabric.VendorId = keys.VendorId;
    fabric.FabricLabel = "UltraCanvas";
    fabric.IsActive = controller->IsRunning();
    MatterCertificate root;
    if (MatterCert::Decode(keys.RootCert, root)) {
        fabric.CreatedAt = static_cast<uint64_t>(root.NotBefore) + 946684800ull;   // Matter epoch is 2000
        const std::string body = Base64(MatterCert::ToX509(root));
        std::string pem = "-----BEGIN CERTIFICATE-----\n";
        for (size_t i = 0; i < body.size(); i += 64) pem += body.substr(i, 64) + "\n";
        pem += "-----END CERTIFICATE-----\n";
        fabric.RootCertificate = pem;
    }
    return {fabric};
}

bool MatterProtocol::OpenCommissioningWindow(const std::string& deviceId, int timeoutSeconds) {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) return false;
    // The specification allows 3 to 15 minutes.
    const uint16_t seconds = static_cast<uint16_t>(std::max(180, std::min(timeoutSeconds, 900)));
    MatterSetupPayload code;
    std::string error;
    if (!controller->OpenCommissioningWindow(unit.NodeId, seconds, code, error)) {
        lastError = error;
        ReportError(-309, "the pairing window could not be opened: " + error);
        return false;
    }
    std::lock_guard<std::mutex> lock(matterMutex);
    openWindows[deviceId] = {code, std::chrono::steady_clock::now() + std::chrono::seconds(seconds)};
    return true;
}

bool MatterProtocol::CloseCommissioningWindow(const std::string& deviceId) {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) return false;
    std::string error;
    const bool ok = controller->CloseCommissioningWindow(unit.NodeId, error);
    if (!ok) lastError = error;
    std::lock_guard<std::mutex> lock(matterMutex);
    openWindows.erase(deviceId);
    return ok;
}

std::string MatterProtocol::GenerateSetupCode(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(matterMutex);
    auto it = openWindows.find(deviceId);
    if (it == openWindows.end() || std::chrono::steady_clock::now() >= it->second.Expires) return std::string();
    return MakeMatterManualCode(it->second.Code);
}

std::string MatterProtocol::GenerateQRCode(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(matterMutex);
    auto it = openWindows.find(deviceId);
    if (it == openWindows.end() || std::chrono::steady_clock::now() >= it->second.Expires) return std::string();
    return MakeMatterQrCode(it->second.Code);
}

T::Element MatterProtocol::ValueFromText(const std::string& text) const {
    if (text == "true" || text == "false") return T::Boolean(T::Anonymous, text == "true");
    if (text == "null") return T::Null(T::Anonymous);
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
        return T::Str(T::Anonymous, text.substr(1, text.size() - 2));
    if (!text.empty()) {
        const char* end = text.data() + text.size();
        if (text[0] == '-') {
            int64_t value = 0;
            const auto parsed = std::from_chars(text.data(), end, value);
            if (parsed.ec == std::errc{} && parsed.ptr == end) return T::Int(T::Anonymous, value);
        } else {
            uint64_t value = 0;
            const auto parsed = std::from_chars(text.data(), end, value);
            if (parsed.ec == std::errc{} && parsed.ptr == end) return T::UInt(T::Anonymous, value);
        }
        double real = 0;
        if (text.find('.') != std::string::npos && ReadDecimal(text, real)) return T::Float(T::Anonymous, static_cast<float>(real));
    }
    return T::Str(T::Anonymous, text);
}

bool MatterProtocol::ReadAttribute(const std::string& deviceId, uint16_t endpoint, uint32_t clusterId,
                                   uint32_t attributeId, std::string& outValue) {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) return false;
    MatterPath path;
    path.Endpoint = endpoint;
    path.Cluster = clusterId;
    path.Attribute = attributeId;
    std::vector<MatterAttributeReport> reports;
    std::string error;
    if (!controller->Read(unit.NodeId, {path}, reports, error)) {
        lastError = error;
        return false;
    }
    for (const auto& r : reports) {
        if (r.Path.Endpoint != endpoint || r.Path.Cluster != clusterId || r.Path.Attribute != attributeId) continue;
        if (r.StatusCode != 0) {
            lastError = MatterInteraction::DescribeStatus(r.StatusCode);
            return false;
        }
        outValue = r.Data.ElementType == T::Type::Utf8 ? r.Data.Text() : r.Data.ToString();
        return true;
    }
    lastError = "the device did not report that attribute";
    return false;
}

bool MatterProtocol::WriteAttribute(const std::string& deviceId, uint16_t endpoint, uint32_t clusterId,
                                    uint32_t attributeId, const std::string& value) {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) return false;
    std::string error;
    if (!controller->Write(unit.NodeId, endpoint, clusterId, attributeId, ValueFromText(value), error)) {
        lastError = error;
        return false;
    }
    return true;
}

bool MatterProtocol::SubscribeAttribute(const std::string& deviceId, uint16_t endpoint, uint32_t clusterId,
                                        uint32_t attributeId, OnAttributeChange callback) {
    // The controller already holds a subscription to everything on each
    // device; this only asks to hear about one attribute of it.
    std::lock_guard<std::mutex> lock(matterMutex);
    if (!units.count(deviceId) || !callback) return false;
    attributeSubscriptions.emplace_back(std::make_tuple(deviceId, endpoint, clusterId, attributeId), callback);
    return true;
}

bool MatterProtocol::InvokeCommand(const std::string& deviceId, uint16_t endpoint, uint32_t clusterId,
                                   uint32_t commandId, const std::map<std::string, std::string>& fields) {
    Unit unit;
    if (!controller || !FindUnit(deviceId, unit)) return false;
    // Field names are the command's context tags ("0", "1", ...), as in the
    // specification's tables.
    std::vector<T::Element> items;
    for (const auto& [name, text] : fields) {
        long tag = -1;
        std::string error;
        if (!ReadIntParam({{"tag", name}}, "tag", 0, 255, tag, error) || tag < 0) {
            lastError = "command fields are named by their tag number (0, 1, ...): " + name;
            return false;
        }
        items.push_back(T::Tagged(static_cast<uint32_t>(tag), ValueFromText(text)));
    }
    std::string error;
    if (!controller->Invoke(unit.NodeId, endpoint, clusterId, commandId, T::Struct(T::Anonymous, items), nullptr,
                            error)) {
        lastError = error;
        return false;
    }
    return true;
}

MatterNode MatterProtocol::GetMatterNode(const std::string& deviceId) const {
    MatterNode out;
    Unit unit;
    MatterNodeRecord node;
    if (!controller || !FindUnit(deviceId, unit) || !controller->GetNode(unit.NodeId, node)) return out;
    out.NodeId = node.NodeId;
    out.FabricId = controller->Fabric().FabricId;
    out.DeviceId = deviceId;
    out.VendorId = node.VendorId;
    out.ProductId = node.ProductId;
    out.VendorName = node.VendorName;
    out.ProductName = node.ProductName;
    out.SerialNumber = node.SerialNumber;
    out.SoftwareVersion = node.SoftwareVersion;
    for (const auto& ep : node.Endpoints) out.Endpoints.push_back(ep.Endpoint);
    out.DeviceTypes = unit.DeviceTypes;
    out.SupportsOTA = false;
    out.IsOnline = node.Online;
    return out;
}

std::vector<MatterNode> MatterProtocol::GetAllMatterNodes() const {
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(matterMutex);
        for (const auto& [id, unit] : units) ids.push_back(id);
    }
    std::vector<MatterNode> out;
    for (const std::string& id : ids) out.push_back(GetMatterNode(id));
    return out;
}

bool MatterProtocol::SetThreadDataset(const std::vector<uint8_t>& dataset) {
    // Kept for a later Thread commissioning step; devices already on the
    // home's Thread network are reached through its border router.
    std::lock_guard<std::mutex> lock(matterMutex);
    threadDataset = dataset;
    return true;
}

std::vector<uint8_t> MatterProtocol::GetThreadDataset() const {
    std::lock_guard<std::mutex> lock(matterMutex);
    return threadDataset;
}

bool MatterProtocol::IsThreadBorderRouter() const { return false; }

std::shared_ptr<ISmartHomeProtocol> CreateMatterProtocol() { return std::make_shared<MatterProtocol>(); }

}  // namespace SmartHome
}  // namespace UltraCanvas
