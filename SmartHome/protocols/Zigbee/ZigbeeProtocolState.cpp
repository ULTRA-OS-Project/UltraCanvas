// ZigbeeProtocolState.cpp
// What each Zigbee device last reported, how a device is set up to report
// it, the device objects that read it, and the node table kept between runs.
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "ZigbeeProtocol.h"
#include "ZigbeeDevices.h"
#include "DataFormats/UltraCanvasJSON.h"
#include "../../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace UltraCanvas {
namespace SmartHome {

namespace {

namespace Clusters = ZigbeeClusters;

// ZCL data types this file names.
constexpr uint8_t kBool = 0x10;
constexpr uint8_t kBitmap8 = 0x18;
constexpr uint8_t kBitmap16 = 0x19;
constexpr uint8_t kUint8 = 0x20;
constexpr uint8_t kUint16 = 0x21;
constexpr uint8_t kUint24 = 0x22;
constexpr uint8_t kUint48 = 0x25;
constexpr uint8_t kInt16 = 0x29;
constexpr uint8_t kInt24 = 0x2A;
constexpr uint8_t kEnum8 = 0x30;
constexpr uint8_t kEnum16 = 0x31;
constexpr uint8_t kIeeeAddress = 0xF0;

// The attributes that make up a device's state, by cluster. Those with a
// reporting interval are set up to be reported (when they change, and at
// least every `Max` seconds); the others are read once, at the interview
// and on a refresh. Reportable changes are in the attribute's own units:
// 0.1 °C, 1 % humidity, a step of brightness.
struct StateAttribute {
    uint16_t Cluster;
    uint16_t Attribute;
    uint8_t Type;
    uint16_t Min;
    uint16_t Max;   // 0: read, not reported
    uint32_t Change;
};

constexpr StateAttribute kStateAttributes[] = {
    {Clusters::OnOff, 0x0000, kBool, 0, 600, 0},
    {Clusters::LevelControl, 0x0000, kUint8, 1, 600, 1},
    {Clusters::ColorControl, 0x0000, kUint8, 1, 600, 1},        // current hue
    {Clusters::ColorControl, 0x0001, kUint8, 1, 600, 1},        // current saturation
    {Clusters::ColorControl, 0x0007, kUint16, 1, 600, 1},       // colour temperature, mireds
    {Clusters::ColorControl, 0x0008, kEnum8, 1, 600, 0},        // colour mode
    {Clusters::ColorControl, 0x400A, kBitmap16, 0, 0, 0},       // colour capabilities
    {Clusters::TemperatureMeasurement, 0x0000, kInt16, 10, 3600, 10},
    {Clusters::RelativeHumidity, 0x0000, kUint16, 10, 3600, 100},
    {Clusters::PressureMeasurement, 0x0000, kInt16, 10, 3600, 1},
    {Clusters::IlluminanceMeasurement, 0x0000, kUint16, 10, 3600, 500},
    {Clusters::OccupancySensing, 0x0000, kBitmap8, 0, 3600, 0},
    {Clusters::DoorLock, 0x0000, kEnum8, 0, 3600, 0},           // lock state
    {Clusters::WindowCovering, 0x0008, kUint8, 1, 3600, 1},     // lift, % closed
    {Clusters::WindowCovering, 0x0009, kUint8, 1, 3600, 1},     // tilt, % closed
    {Clusters::Thermostat, 0x0000, kInt16, 10, 3600, 10},       // local temperature
    {Clusters::Thermostat, 0x0011, kInt16, 1, 3600, 1},         // cooling setpoint
    {Clusters::Thermostat, 0x0012, kInt16, 1, 3600, 1},         // heating setpoint
    {Clusters::Thermostat, 0x001C, kEnum8, 1, 3600, 0},         // system mode
    {Clusters::Thermostat, 0x0029, kBitmap16, 1, 3600, 0},      // running state
    {Clusters::Thermostat, 0x001B, kEnum8, 0, 0, 0},            // control sequence
    {Clusters::FanControl, 0x0000, kEnum8, 1, 3600, 0},         // fan mode
    {Clusters::PowerConfiguration, 0x0021, kUint8, 3600, 21600, 2},   // battery, half-percent
    {Clusters::Metering, 0x0000, kUint48, 60, 3600, 10},        // energy delivered
    {Clusters::Metering, 0x0400, kInt24, 10, 600, 10},          // demand
    {Clusters::Metering, 0x0301, kUint24, 0, 0, 0},             // multiplier
    {Clusters::Metering, 0x0302, kUint24, 0, 0, 0},             // divisor
    {Clusters::ElectricalMeasurement, 0x050B, kInt16, 10, 600, 10},   // active power
    {Clusters::ElectricalMeasurement, 0x0505, kUint16, 10, 600, 10},  // RMS voltage
    {Clusters::ElectricalMeasurement, 0x0508, kUint16, 10, 600, 10},  // RMS current
    {Clusters::ElectricalMeasurement, 0x0600, kUint16, 0, 0, 0},      // voltage multiplier
    {Clusters::ElectricalMeasurement, 0x0601, kUint16, 0, 0, 0},      // voltage divisor
    {Clusters::ElectricalMeasurement, 0x0602, kUint16, 0, 0, 0},      // current multiplier
    {Clusters::ElectricalMeasurement, 0x0603, kUint16, 0, 0, 0},      // current divisor
    {Clusters::ElectricalMeasurement, 0x0604, kUint16, 0, 0, 0},      // power multiplier
    {Clusters::ElectricalMeasurement, 0x0605, kUint16, 0, 0, 0},      // power divisor
    {Clusters::IASZone, 0x0000, kEnum8, 0, 0, 0},               // zone state
    {Clusters::IASZone, 0x0001, kEnum16, 0, 0, 0},              // zone type
    {Clusters::IASZone, 0x0002, kBitmap16, 0, 0, 0},            // zone status
};

// IAS Zone: the CIE address a zone sends its notifications to, and the
// enrol response that makes it start (the "auto-enroll-response" way, which
// every zone accepts whether or not it asked first).
constexpr uint16_t kIasCieAddress = 0x0010;
constexpr uint8_t kZoneEnrollResponse = 0x00;
constexpr uint8_t kZoneId = 0x01;

uint64_t CacheKey(uint8_t endpoint, uint16_t cluster, uint16_t attribute) {
    return (static_cast<uint64_t>(endpoint) << 32) | (static_cast<uint64_t>(cluster) << 16) | attribute;
}

uint32_t NowSeconds() {
    return static_cast<uint32_t>(
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
            .count());
}

bool HasCluster(const std::vector<ZigbeeCluster>& clusters, uint16_t id) {
    return std::any_of(clusters.begin(), clusters.end(), [id](const ZigbeeCluster& c) { return c.ClusterId == id; });
}

bool NodeHasServer(const ZigbeeNode& node, uint16_t cluster) {
    return std::any_of(node.Endpoints.begin(), node.Endpoints.end(),
                       [cluster](const ZigbeeEndpoint& ep) { return HasCluster(ep.InputClusters, cluster); });
}

std::string Hex(const std::vector<uint8_t>& bytes) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (uint8_t b : bytes) {
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 0x0F]);
    }
    return out;
}

bool FromHex(const std::string& text, std::vector<uint8_t>& out) {
    if (text.size() % 2) return false;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    out.clear();
    for (size_t i = 0; i < text.size(); i += 2) {
        const int hi = nibble(text[i]), lo = nibble(text[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.push_back(static_cast<uint8_t>(hi << 4 | lo));
    }
    return true;
}

std::string Hex64(uint64_t value) {
    char text[20];
    std::snprintf(text, sizeof text, "%016llX", static_cast<unsigned long long>(value));
    return text;
}

bool ParseHex64(const std::string& text, uint64_t& out) {
    if (text.empty() || text.size() > 16) return false;
    uint64_t v = 0;
    for (char c : text) {
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else return false;
        v = v << 4 | static_cast<uint64_t>(d);
    }
    out = v;
    return true;
}

const char* TypeName(ZigbeeDeviceType type) {
    switch (type) {
        case ZigbeeDeviceType::Coordinator: return "coordinator";
        case ZigbeeDeviceType::Router: return "router";
        case ZigbeeDeviceType::EndDevice: return "endDevice";
        default: return "unknown";
    }
}

ZigbeeDeviceType TypeFromName(const std::string& name) {
    if (name == "coordinator") return ZigbeeDeviceType::Coordinator;
    if (name == "router") return ZigbeeDeviceType::Router;
    if (name == "endDevice") return ZigbeeDeviceType::EndDevice;
    return ZigbeeDeviceType::Unknown;
}

// The default folder, as the Z-Wave keys': ULTRA/SmartHome under the
// user's data folder.
std::string DefaultDataDirectory() {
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
    return PathToUtf8(root / "ULTRA" / "SmartHome");
}

}  // namespace

// ===== VALUES =====

bool ZigbeeProtocol::ZclNumber(const ZigbeeAttributeValue& value, double& out) {
    const uint8_t type = value.DataType;
    const auto& v = value.Value;
    auto little = [&](size_t width, uint64_t& raw) {
        if (v.size() < width) return false;
        raw = 0;
        for (size_t i = 0; i < width; ++i) raw |= static_cast<uint64_t>(v[i]) << (8 * i);
        return true;
    };
    uint64_t raw = 0;
    if (type == kBool) {
        if (v.empty() || v[0] == 0xFF) return false;   // 0xFF: no value
        out = v[0] ? 1 : 0;
        return true;
    }
    if ((type >= 0x08 && type <= 0x0F) || (type >= 0x18 && type <= 0x1F)) {   // data, bitmaps
        if (!little(static_cast<size_t>(type & 0x07) + 1, raw)) return false;
        out = static_cast<double>(raw);
        return true;
    }
    if ((type >= 0x20 && type <= 0x27) || type == kEnum8 || type == kEnum16) {   // unsigned, enums
        const size_t width = type == kEnum8 ? 1 : type == kEnum16 ? 2 : static_cast<size_t>(type - 0x1F);
        if (!little(width, raw)) return false;
        // All ones is the "no value" of an unsigned or enumeration.
        const uint64_t invalid = width >= 8 ? ~0ull : (1ull << (8 * width)) - 1;
        if (raw == invalid) return false;
        out = static_cast<double>(raw);
        return true;
    }
    if (type >= 0x28 && type <= 0x2F) {   // signed
        const size_t width = static_cast<size_t>(type - 0x27);
        if (!little(width, raw)) return false;
        const uint64_t sign = 1ull << (8 * width - 1);
        if (raw == sign) return false;   // the most negative value is "no value"
        int64_t signedValue = static_cast<int64_t>(raw);
        if (width < 8 && (raw & sign)) signedValue -= static_cast<int64_t>(sign << 1);
        out = static_cast<double>(signedValue);
        return true;
    }
    if (type == 0x38) {   // half precision
        if (!little(2, raw)) return false;
        const int exponent = static_cast<int>((raw >> 10) & 0x1F);
        const double mantissa = static_cast<double>(raw & 0x3FF);
        if (exponent == 0x1F) return false;
        double magnitude = exponent == 0 ? std::ldexp(mantissa, -24) : std::ldexp(1024 + mantissa, exponent - 25);
        out = (raw & 0x8000) ? -magnitude : magnitude;
        return true;
    }
    if (type == 0x39) {
        if (!little(4, raw)) return false;
        const uint32_t bits = static_cast<uint32_t>(raw);
        float f;
        std::memcpy(&f, &bits, sizeof f);
        if (!std::isfinite(f)) return false;
        out = f;
        return true;
    }
    if (type == 0x3A) {
        if (!little(8, raw)) return false;
        double d;
        std::memcpy(&d, &raw, sizeof d);
        if (!std::isfinite(d)) return false;
        out = d;
        return true;
    }
    if (type >= 0xE0 && type <= 0xE2) {   // time of day, date, UTC time
        if (!little(4, raw) || raw == 0xFFFFFFFFull) return false;
        out = static_cast<double>(raw);
        return true;
    }
    return false;
}

void ZigbeeProtocol::StoreAttribute(const std::string& deviceId, uint8_t endpoint, uint16_t clusterId,
                                    const ZigbeeAttributeValue& value) {
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        if (zigbeeNodes.find(deviceId) == zigbeeNodes.end()) return;   // forgotten meanwhile
        ZigbeeAttributeValue& slot = attributeCache[deviceId][CacheKey(endpoint, clusterId, value.AttributeId)];
        slot = value;
        slot.ClusterId = clusterId;
        slot.StatusCode = 0;
    }
    valuesDirty = true;
}

bool ZigbeeProtocol::CachedLocked(const std::string& deviceId, uint16_t clusterId, uint16_t attributeId,
                                  ZigbeeAttributeValue& out) const {
    auto cache = attributeCache.find(deviceId);
    if (cache == attributeCache.end()) return false;
    // The endpoint that serves the cluster first; a device that reports it
    // from another endpoint is taken at the lowest one it reports from.
    auto node = zigbeeNodes.find(deviceId);
    if (node != zigbeeNodes.end()) {
        if (const uint8_t ep = EndpointForLocked(node->second, clusterId)) {
            auto it = cache->second.find(CacheKey(ep, clusterId, attributeId));
            if (it != cache->second.end()) {
                out = it->second;
                return true;
            }
        }
    }
    for (const auto& [key, value] : cache->second) {
        if (static_cast<uint16_t>(key >> 16) == clusterId && static_cast<uint16_t>(key) == attributeId) {
            out = value;
            return true;
        }
    }
    return false;
}

bool ZigbeeProtocol::NumberLocked(const std::string& deviceId, uint16_t clusterId, uint16_t attributeId,
                                  double& out) const {
    ZigbeeAttributeValue value;
    return CachedLocked(deviceId, clusterId, attributeId, value) && ZclNumber(value, out);
}

bool ZigbeeProtocol::GetCachedAttribute(const std::string& deviceId, uint16_t clusterId, uint16_t attributeId,
                                        ZigbeeAttributeValue& out) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    return CachedLocked(deviceId, clusterId, attributeId, out);
}

bool ZigbeeProtocol::GetAttributeNumber(const std::string& deviceId, uint16_t clusterId, uint16_t attributeId,
                                        double& out) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    return NumberLocked(deviceId, clusterId, attributeId, out);
}

bool ZigbeeProtocol::HasServerCluster(const std::string& deviceId, uint16_t clusterId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    return it != zigbeeNodes.end() && NodeHasServer(it->second, clusterId);
}

uint8_t ZigbeeProtocol::EndpointForLocked(const ZigbeeNode& node, uint16_t clusterId) const {
    for (const auto& ep : node.Endpoints)
        if (HasCluster(ep.InputClusters, clusterId)) return ep.EndpointId;
    return 0;
}

uint8_t ZigbeeProtocol::EndpointFor(const std::string& deviceId, uint16_t clusterId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    return it == zigbeeNodes.end() ? 0 : EndpointForLocked(it->second, clusterId);
}

SmartHomeDeviceInfo ZigbeeProtocol::GetNodeInfo(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    if (it == zigbeeNodes.end()) {
        SmartHomeDeviceInfo info;
        info.DeviceId = deviceId;
        info.Protocol = SmartHomeProtocolType::Zigbee;
        info.State = SmartHomeDeviceState::Offline;
        return info;
    }
    return NodeToDeviceInfoLocked(it->second);
}

void ZigbeeProtocol::SetNodeName(const std::string& deviceId, const std::string& name) {
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return;
        it->second.Label = name;
    }
    MarkNodesDirty();
}

int ZigbeeProtocol::BatteryPercent(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    double halfPercent = 0;
    if (!NumberLocked(deviceId, Clusters::PowerConfiguration, 0x0021, halfPercent)) return -1;
    return static_cast<int>(std::lround(std::clamp(halfPercent / 2.0, 0.0, 100.0)));
}

// ===== READING AND REPORTING =====

bool ZigbeeProtocol::RefreshDevice(const std::string& deviceId) {
    // What to read, per endpoint and cluster, worked out under the lock;
    // read outside it, as the answers are stored under it.
    std::vector<std::pair<std::pair<uint8_t, uint16_t>, std::vector<uint16_t>>> reads;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return false;
        for (const StateAttribute& a : kStateAttributes) {
            const uint8_t ep = EndpointForLocked(it->second, a.Cluster);
            if (!ep) continue;
            auto group = std::find_if(reads.begin(), reads.end(), [&](const auto& r) {
                return r.first.first == ep && r.first.second == a.Cluster;
            });
            if (group == reads.end()) reads.push_back({{ep, a.Cluster}, {a.Attribute}});
            else group->second.push_back(a.Attribute);
        }
    }
    bool any = false;
    for (const auto& [where, attributes] : reads) {
        if (!running) break;
        if (ReadAttributes(deviceId, where.first, where.second, attributes)) any = true;
    }
    if (any) ReportDeviceChanged(deviceId);
    return any;
}

void ZigbeeProtocol::ConfigureNode(const std::string& deviceId) {
    uint64_t ieee = 0;
    std::vector<std::pair<uint8_t, uint16_t>> served;   // endpoint, cluster
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return;
        ieee = it->second.IeeeAddress;
        for (const StateAttribute& a : kStateAttributes) {
            const uint8_t ep = EndpointForLocked(it->second, a.Cluster);
            if (ep && std::find(served.begin(), served.end(), std::make_pair(ep, a.Cluster)) == served.end())
                served.emplace_back(ep, a.Cluster);
        }
    }

    for (const auto& [ep, cluster] : served) {
        if (!running) return;
        const bool reported = std::any_of(std::begin(kStateAttributes), std::end(kStateAttributes),
                                          [&](const StateAttribute& a) { return a.Cluster == cluster && a.Max; });
        // Reports go where the device's binding table says: to this
        // coordinator, endpoint 1. IAS zones send theirs to the CIE address
        // instead, written below.
        if (reported && coordinatorIeee_ != 0) {
            ZigbeeBinding binding;
            binding.SourceAddress = ieee;
            binding.SourceEndpoint = ep;
            binding.ClusterId = cluster;
            binding.DestAddress = coordinatorIeee_;
            binding.DestEndpoint = 1;
            if (!CreateBinding(binding))
                Log(2, "Zigbee: " + deviceId + " did not take a binding for cluster " + std::to_string(cluster));
        }
        for (const StateAttribute& a : kStateAttributes) {
            if (a.Cluster != cluster || !a.Max) continue;
            if (!running) return;
            // A device that does not support reporting one attribute (or at
            // all) says so; its state is then read on a refresh.
            ConfigureReporting(deviceId, ep, cluster, a.Attribute, a.Type, a.Min, a.Max, a.Change);
        }
        if (cluster == Clusters::IASZone && coordinatorIeee_ != 0) {
            std::vector<uint8_t> address;
            for (int i = 0; i < 8; ++i) address.push_back(static_cast<uint8_t>(coordinatorIeee_ >> (8 * i)));
            WriteAttribute(deviceId, ep, cluster, kIasCieAddress, kIeeeAddress, address);
            SendZCLCommand(deviceId, ep, cluster, kZoneEnrollResponse, {0x00 /* success */, kZoneId}, true);
        }
    }
    RefreshDevice(deviceId);
}

// ===== WHAT THE HOME SEES =====

SmartHomeDeviceInfo ZigbeeProtocol::NodeToDeviceInfo(const ZigbeeNode& node) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    return NodeToDeviceInfoLocked(node);
}

SmartHomeDeviceInfo ZigbeeProtocol::NodeToDeviceInfoLocked(const ZigbeeNode& node) const {
    SmartHomeDeviceInfo info;
    info.DeviceId = node.DeviceId;
    if (!node.Label.empty()) info.Name = node.Label;
    else if (!node.ModelIdentifier.empty()) info.Name = node.ModelIdentifier;
    else info.Name = "Zigbee " + Hex64(node.IeeeAddress).substr(8);
    info.Manufacturer = node.ManufacturerName.empty() ? std::string("Zigbee") : node.ManufacturerName;
    info.Model = node.ModelIdentifier;
    info.SerialNumber = IeeeAddressToString(node.IeeeAddress);
    info.Protocol = SmartHomeProtocolType::Zigbee;
    info.Category = DetermineDeviceCategory(node);
    info.State = node.IsOnline ? SmartHomeDeviceState::Online : SmartHomeDeviceState::Offline;
    info.Reachable = node.IsOnline;
    info.LastSeen = static_cast<uint64_t>(node.LastSeen) * 1000;
    // Every Zigbee 3.0 frame is encrypted with the network key.
    info.Security = SmartHomeSecurityLevel::Encrypted;

    auto tag = [&](const char* name) { info.Capabilities.push_back(name); };
    auto has = [&](uint16_t cluster) { return NodeHasServer(node, cluster); };
    if (has(Clusters::OnOff)) tag("switch");
    if (has(Clusters::LevelControl) && info.Category != SmartHomeDeviceCategory::Blind) tag("dimmer");
    if (has(Clusters::ColorControl)) {
        double caps = 0;
        const bool known = NumberLocked(node.DeviceId, Clusters::ColorControl, 0x400A, caps);
        if (!known || (static_cast<uint32_t>(caps) & 0x01)) tag("colour");
        if (!known || (static_cast<uint32_t>(caps) & 0x10)) tag("colourTemperature");
    }
    if (has(Clusters::Thermostat)) tag("thermostat");
    if (has(Clusters::FanControl)) tag("fan");
    if (has(Clusters::DoorLock)) tag("lock");
    if (has(Clusters::WindowCovering)) tag("position");
    if (has(Clusters::TemperatureMeasurement)) tag("temperature");
    if (has(Clusters::RelativeHumidity)) tag("humidity");
    if (has(Clusters::PressureMeasurement)) tag("pressure");
    if (has(Clusters::OccupancySensing)) tag("motion");
    if (has(Clusters::IlluminanceMeasurement)) tag("illuminance");
    if (has(Clusters::IASZone)) {
        double zoneType = -1;
        NumberLocked(node.DeviceId, Clusters::IASZone, 0x0001, zoneType);
        switch (static_cast<int>(zoneType)) {
            case 0x000D: tag("motion"); break;
            case 0x0015: tag("contact"); break;
            case 0x002A: tag("water"); break;
            case 0x0028: tag("smoke"); break;
            case 0x002B: tag("carbonMonoxide"); break;
            case 0x002D: tag("vibration"); break;
            default: tag("alarm"); break;
        }
    }
    if (has(Clusters::ElectricalMeasurement) || has(Clusters::Metering)) tag("power");
    if (has(Clusters::Metering)) tag("energy");
    double battery = 0;
    if (NumberLocked(node.DeviceId, Clusters::PowerConfiguration, 0x0021, battery)) tag("battery");
    // It sends On/Off itself (a wall switch, a remote, a motion sensor): it
    // can be bound to a light or a plug and switch it directly.
    for (const auto& ep : node.Endpoints) {
        bool sends = false;
        for (const auto& c : ep.OutputClusters) sends = sends || c.ClusterId == Clusters::OnOff;
        if (sends) { tag("binding"); break; }
    }
    return info;
}

SmartHomeDeviceCategory ZigbeeProtocol::DetermineDeviceCategory(const ZigbeeNode& node) const {
    // The device id of an endpoint first, as the maker described it ...
    for (const auto& ep : node.Endpoints) {
        if (ep.ProfileId == ZigbeeProfiles::LightLink) {
            switch (ep.DeviceId) {
                case 0x0000: case 0x0100: case 0x0200: case 0x0210: case 0x0220:
                    return SmartHomeDeviceCategory::Light;
                case 0x0010: case 0x0110:
                    return SmartHomeDeviceCategory::Plug;
                default: break;
            }
            continue;
        }
        switch (ep.DeviceId) {
            case ZigbeeDeviceIds::OnOffLight:
            case ZigbeeDeviceIds::DimmableLight:
            case ZigbeeDeviceIds::ColorDimmableLight:
            case 0x010C:   // colour temperature light
            case 0x010D:   // extended colour light
                return SmartHomeDeviceCategory::Light;
            case ZigbeeDeviceIds::SmartPlug:
            case ZigbeeDeviceIds::MainsPowerOutlet:
            case 0x010A:   // on/off plug-in unit
            case 0x010B:   // dimmable plug-in unit
                return SmartHomeDeviceCategory::Plug;
            case 0x0002:   // on/off output
            case ZigbeeDeviceIds::OnOffLightSwitch:
            case ZigbeeDeviceIds::DimmerSwitch:
            case ZigbeeDeviceIds::ColorDimmerSwitch:
                return SmartHomeDeviceCategory::Switch;
            case ZigbeeDeviceIds::DoorLock:
                return SmartHomeDeviceCategory::Lock;
            case ZigbeeDeviceIds::Thermostat:
                return SmartHomeDeviceCategory::Thermostat;
            case ZigbeeDeviceIds::WindowCovering:
                return SmartHomeDeviceCategory::Blind;
            case ZigbeeDeviceIds::TemperatureSensor:
            case ZigbeeDeviceIds::OccupancySensor:
            case ZigbeeDeviceIds::LightSensor:
            case ZigbeeDeviceIds::IASZone:
            case 0x0305:   // pressure sensor
                return SmartHomeDeviceCategory::Sensor;
            default: break;
        }
    }
    // ... then what it serves, the most specific first.
    if (NodeHasServer(node, Clusters::Thermostat)) return SmartHomeDeviceCategory::Thermostat;
    if (NodeHasServer(node, Clusters::DoorLock)) return SmartHomeDeviceCategory::Lock;
    if (NodeHasServer(node, Clusters::WindowCovering)) return SmartHomeDeviceCategory::Blind;
    if (NodeHasServer(node, Clusters::ColorControl)) return SmartHomeDeviceCategory::Light;
    if (NodeHasServer(node, Clusters::FanControl)) return SmartHomeDeviceCategory::Fan;
    if (NodeHasServer(node, Clusters::OnOff)) {
        if (NodeHasServer(node, Clusters::ElectricalMeasurement) || NodeHasServer(node, Clusters::Metering))
            return SmartHomeDeviceCategory::Plug;
        if (NodeHasServer(node, Clusters::LevelControl)) return SmartHomeDeviceCategory::Light;
        return SmartHomeDeviceCategory::Switch;
    }
    for (uint16_t sensor : {Clusters::IASZone, Clusters::OccupancySensing, Clusters::TemperatureMeasurement,
                            Clusters::RelativeHumidity, Clusters::IlluminanceMeasurement,
                            Clusters::PressureMeasurement})
        if (NodeHasServer(node, sensor)) return SmartHomeDeviceCategory::Sensor;
    return SmartHomeDeviceCategory::Unknown;
}

void ZigbeeProtocol::ReportDeviceChanged(const std::string& deviceId) {
    {
        std::lock_guard<std::mutex> lock(notifyMutex);
        if (notifyStop || !pendingChanges.insert(deviceId).second) return;
        notifyQueue.push_back([this, deviceId]() {
            {
                std::lock_guard<std::mutex> lock(notifyMutex);
                pendingChanges.erase(deviceId);
            }
            DispatchDeviceChanged(deviceId);
        });
    }
    notifyCv.notify_all();
}

void ZigbeeProtocol::DispatchDeviceChanged(const std::string& deviceId) {
    SmartHomeDeviceInfo info;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        auto it = zigbeeNodes.find(deviceId);
        if (it == zigbeeNodes.end()) return;
        info = NodeToDeviceInfoLocked(it->second);
        SyncDeviceObjectLocked(deviceId, info.Category);
    }
    UpdatePairedDevice(info);
}

void ZigbeeProtocol::SyncDeviceObjectLocked(const std::string& deviceId, SmartHomeDeviceCategory category) {
    auto it = deviceObjects.find(deviceId);
    if (it != deviceObjects.end() && it->second.first == category) return;
    std::shared_ptr<ISmartHomeDevice> device = MakeZigbeeDevice(*this, deviceId, category);
    if (!device) {
        if (it != deviceObjects.end()) deviceObjects.erase(it);
        return;
    }
    deviceObjects[deviceId] = {category, std::move(device)};
}

std::vector<std::shared_ptr<ISmartHomeDevice>> ZigbeeProtocol::GetDevices() const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    std::vector<std::shared_ptr<ISmartHomeDevice>> out;
    out.reserve(deviceObjects.size());
    for (const auto& [id, entry] : deviceObjects) out.push_back(entry.second);
    return out;
}

std::shared_ptr<ISmartHomeDevice> ZigbeeProtocol::GetDevice(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = deviceObjects.find(deviceId);
    return it == deviceObjects.end() ? nullptr : it->second.second;
}

bool ZigbeeProtocol::GetDeviceState(const std::string& deviceId, std::map<std::string, std::string>& state) {
    std::lock_guard<std::mutex> lock(nodeMutex);
    auto it = zigbeeNodes.find(deviceId);
    if (it == zigbeeNodes.end()) return false;
    const ZigbeeNode& node = it->second;
    state["online"] = node.IsOnline ? "true" : "false";
    state["nwk"] = std::to_string(node.NwkAddress);
    state["ieee"] = IeeeAddressToString(node.IeeeAddress);
    state["lqi"] = std::to_string(static_cast<int>(node.Lqi));
    state["rssi"] = std::to_string(static_cast<int>(node.Rssi));
    state["endpoints"] = std::to_string(node.Endpoints.size());
    state["interviewed"] = node.Interviewed ? "true" : "false";
    // The state values, in the units the protocol reports them in, by the
    // same names the other backends use.
    struct Named {
        const char* Name;
        uint16_t Cluster;
        uint16_t Attribute;
        double Scale;
    };
    static const Named kNamed[] = {
        {"on", Clusters::OnOff, 0x0000, 1},
        {"level", Clusters::LevelControl, 0x0000, 1},
        {"hue", Clusters::ColorControl, 0x0000, 1},
        {"saturation", Clusters::ColorControl, 0x0001, 1},
        {"colorTempMireds", Clusters::ColorControl, 0x0007, 1},
        {"temperature", Clusters::TemperatureMeasurement, 0x0000, 0.01},
        {"humidity", Clusters::RelativeHumidity, 0x0000, 0.01},
        {"pressure", Clusters::PressureMeasurement, 0x0000, 1},
        {"occupancy", Clusters::OccupancySensing, 0x0000, 1},
        {"lockState", Clusters::DoorLock, 0x0000, 1},
        {"liftPercentClosed", Clusters::WindowCovering, 0x0008, 1},
        {"localTemperature", Clusters::Thermostat, 0x0000, 0.01},
        {"heatingSetpoint", Clusters::Thermostat, 0x0012, 0.01},
        {"coolingSetpoint", Clusters::Thermostat, 0x0011, 0.01},
        {"systemMode", Clusters::Thermostat, 0x001C, 1},
        {"fanMode", Clusters::FanControl, 0x0000, 1},
        {"battery", Clusters::PowerConfiguration, 0x0021, 0.5},
        {"zoneStatus", Clusters::IASZone, 0x0002, 1},
    };
    for (const Named& n : kNamed) {
        double v = 0;
        if (!NumberLocked(deviceId, n.Cluster, n.Attribute, v)) continue;
        std::ostringstream text;
        text.imbue(std::locale::classic());
        text << v * n.Scale;
        state[n.Name] = text.str();
    }
    return true;
}

// ===== THE NODE TABLE BETWEEN RUNS =====

void ZigbeeProtocol::SetUserPath(const std::string& directory) {
    std::lock_guard<std::mutex> lock(nodeMutex);
    userPath = directory;
}

std::string ZigbeeProtocol::GetNodeFilePath() const {
    std::string directory;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        directory = userPath;
    }
    if (directory.empty()) directory = DefaultDataDirectory();
    const uint64_t network = networkParams.ExtendedPanId;
    if (directory.empty() || network == 0) return std::string();
    return PathToUtf8(PathFromUtf8(directory) / PathFromUtf8("zigbee-" + Hex64(network) + ".json"));
}

void ZigbeeProtocol::LoadNodes() {
    const uint64_t network = networkParams.ExtendedPanId;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        if (network == 0 || loadedNetwork == network) return;
    }
    const std::string path = GetNodeFilePath();
    if (path.empty()) return;

    std::string text;
    {
        std::ifstream in(PathFromUtf8(path), std::ios::binary);
        if (!in) {
            std::lock_guard<std::mutex> lock(nodeMutex);
            loadedNetwork = network;   // a network with no file yet: nothing to load
            return;
        }
        std::ostringstream body;
        body << in.rdbuf();
        text = body.str();
    }
    JSONParseResult result;
    const JSONValue root = JSON::Parse(text, &result);
    if (!root.IsObject()) {
        ReportError(-504, "Zigbee: the device list in " + path + " cannot be read; devices are added again as they announce themselves");
        std::lock_guard<std::mutex> lock(nodeMutex);
        loadedNetwork = network;
        return;
    }

    std::vector<SmartHomeDeviceInfo> loaded;
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        loadedNetwork = network;
        for (const JSONValue& n : root.Get("nodes").GetElements()) {
            ZigbeeNode node;
            if (!ParseHex64(n.Get("ieee").GetString(), node.IeeeAddress) || node.IeeeAddress == 0) continue;
            node.NwkAddress = static_cast<uint16_t>(n.Get("nwk").GetInteger());
            node.DeviceId = "zigbee_" + IeeeAddressToString(node.IeeeAddress);
            // A device that announced itself before the list was read (it
            // rejoined while the stick started) keeps what it said.
            if (zigbeeNodes.count(node.DeviceId)) continue;
            node.Type = TypeFromName(n.Get("type").GetString());
            node.ManufacturerCode = static_cast<uint16_t>(n.Get("manufacturerCode").GetInteger());
            node.ManufacturerName = n.Get("manufacturer").GetString();
            node.ModelIdentifier = n.Get("model").GetString();
            node.DateCode = n.Get("dateCode").GetString();
            node.PowerSource = static_cast<uint8_t>(n.Get("powerSource").GetInteger());
            node.Label = n.Get("label").GetString();
            node.LastSeen = static_cast<uint32_t>(n.Get("lastSeen").GetInteger());
            node.Interviewed = n.Get("interviewed").GetBoolean();
            // Online until it has been silent too long, as if it had just
            // been heard: the network thread takes it offline then.
            node.IsOnline = true;
            if (node.LastSeen == 0) node.LastSeen = NowSeconds();
            for (const JSONValue& e : n.Get("endpoints").GetElements()) {
                ZigbeeEndpoint ep;
                ep.EndpointId = static_cast<uint8_t>(e.Get("id").GetInteger());
                ep.ProfileId = static_cast<uint16_t>(e.Get("profile").GetInteger());
                ep.DeviceId = static_cast<uint16_t>(e.Get("device").GetInteger());
                ep.DeviceVersion = static_cast<uint8_t>(e.Get("version").GetInteger());
                for (const JSONValue& c : e.Get("in").GetElements()) {
                    ZigbeeCluster cluster;
                    cluster.ClusterId = static_cast<uint16_t>(c.GetInteger());
                    cluster.IsServer = true;
                    ep.InputClusters.push_back(cluster);
                }
                for (const JSONValue& c : e.Get("out").GetElements()) {
                    ZigbeeCluster cluster;
                    cluster.ClusterId = static_cast<uint16_t>(c.GetInteger());
                    cluster.IsServer = false;
                    ep.OutputClusters.push_back(cluster);
                }
                node.Endpoints.push_back(std::move(ep));
            }
            auto& cache = attributeCache[node.DeviceId];
            for (const JSONValue& v : n.Get("values").GetElements()) {
                ZigbeeAttributeValue value;
                const uint8_t endpoint = static_cast<uint8_t>(v.Get("ep").GetInteger());
                value.ClusterId = static_cast<uint16_t>(v.Get("cluster").GetInteger());
                value.AttributeId = static_cast<uint16_t>(v.Get("attr").GetInteger());
                value.DataType = static_cast<uint8_t>(v.Get("type").GetInteger());
                if (!FromHex(v.Get("value").GetString(), value.Value)) continue;
                cache[CacheKey(endpoint, value.ClusterId, value.AttributeId)] = std::move(value);
            }
            auto& bindings = deviceBindings[node.DeviceId];
            for (const JSONValue& b : n.Get("bindings").GetElements()) {
                ZigbeeBinding binding;
                binding.SourceAddress = node.IeeeAddress;
                binding.SourceEndpoint = static_cast<uint8_t>(b.Get("srcEp").GetInteger());
                binding.ClusterId = static_cast<uint16_t>(b.Get("cluster").GetInteger());
                ParseHex64(b.Get("dst").GetString(), binding.DestAddress);
                binding.DestEndpoint = static_cast<uint8_t>(b.Get("dstEp").GetInteger());
                binding.GroupAddress = static_cast<uint16_t>(b.Get("group").GetInteger());
                bindings.push_back(binding);
            }
            ieeeToDeviceId[node.IeeeAddress] = node.DeviceId;
            nwkToDeviceId[node.NwkAddress] = node.DeviceId;
            const auto inserted = zigbeeNodes.emplace(node.DeviceId, std::move(node)).first;
            SmartHomeDeviceInfo info = NodeToDeviceInfoLocked(inserted->second);
            SyncDeviceObjectLocked(info.DeviceId, info.Category);
            loaded.push_back(std::move(info));
        }
    }
    // They are not joining: they were here before. Put in the paired list,
    // then the home hears of them as an update, which adopts a device it
    // does not have yet without calling it new.
    for (const SmartHomeDeviceInfo& info : loaded) {
        {
            std::lock_guard<std::mutex> lock(deviceMutex);
            pairedDevices[info.DeviceId] = info;
        }
        Notify([this, info]() { UpdatePairedDevice(info); });
    }
    Log(2, "Zigbee: " + std::to_string(loaded.size()) + " devices from " + path);
}

bool ZigbeeProtocol::SaveNodes() {
    const std::string path = GetNodeFilePath();
    JSONValue root = JSONValue::MakeObject();
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        // Only the network whose nodes these are: a stick that came up with
        // another network has a list of its own.
        if (path.empty() || loadedNetwork != networkParams.ExtendedPanId) return false;
        nodesDirty = false;
        valuesDirty = false;
        root.Set("version", 1);
        root.Set("extendedPanId", Hex64(networkParams.ExtendedPanId));
        JSONValue nodes = JSONValue::MakeArray();
        for (const auto& [id, node] : zigbeeNodes) {
            JSONValue n = JSONValue::MakeObject();
            n.Set("ieee", Hex64(node.IeeeAddress));
            n.Set("nwk", static_cast<int>(node.NwkAddress));
            n.Set("type", TypeName(node.Type));
            n.Set("manufacturerCode", static_cast<int>(node.ManufacturerCode));
            n.Set("manufacturer", node.ManufacturerName);
            n.Set("model", node.ModelIdentifier);
            n.Set("dateCode", node.DateCode);
            n.Set("powerSource", static_cast<int>(node.PowerSource));
            n.Set("label", node.Label);
            n.Set("lastSeen", static_cast<int64_t>(node.LastSeen));
            n.Set("interviewed", node.Interviewed);
            JSONValue endpoints = JSONValue::MakeArray();
            for (const ZigbeeEndpoint& ep : node.Endpoints) {
                JSONValue e = JSONValue::MakeObject();
                e.Set("id", static_cast<int>(ep.EndpointId));
                e.Set("profile", static_cast<int>(ep.ProfileId));
                e.Set("device", static_cast<int>(ep.DeviceId));
                e.Set("version", static_cast<int>(ep.DeviceVersion));
                JSONValue in = JSONValue::MakeArray();
                for (const ZigbeeCluster& c : ep.InputClusters) in.Append(static_cast<int>(c.ClusterId));
                JSONValue out = JSONValue::MakeArray();
                for (const ZigbeeCluster& c : ep.OutputClusters) out.Append(static_cast<int>(c.ClusterId));
                e.Set("in", std::move(in));
                e.Set("out", std::move(out));
                endpoints.Append(std::move(e));
            }
            n.Set("endpoints", std::move(endpoints));
            JSONValue values = JSONValue::MakeArray();
            if (auto cache = attributeCache.find(id); cache != attributeCache.end()) {
                for (const auto& [key, value] : cache->second) {
                    JSONValue v = JSONValue::MakeObject();
                    v.Set("ep", static_cast<int>(static_cast<uint8_t>(key >> 32)));
                    v.Set("cluster", static_cast<int>(value.ClusterId));
                    v.Set("attr", static_cast<int>(value.AttributeId));
                    v.Set("type", static_cast<int>(value.DataType));
                    v.Set("value", Hex(value.Value));
                    values.Append(std::move(v));
                }
            }
            n.Set("values", std::move(values));
            JSONValue bindings = JSONValue::MakeArray();
            if (auto list = deviceBindings.find(id); list != deviceBindings.end()) {
                for (const ZigbeeBinding& binding : list->second) {
                    JSONValue b = JSONValue::MakeObject();
                    b.Set("srcEp", static_cast<int>(binding.SourceEndpoint));
                    b.Set("cluster", static_cast<int>(binding.ClusterId));
                    b.Set("dst", Hex64(binding.DestAddress));
                    b.Set("dstEp", static_cast<int>(binding.DestEndpoint));
                    b.Set("group", static_cast<int>(binding.GroupAddress));
                    bindings.Append(std::move(b));
                }
            }
            n.Set("bindings", std::move(bindings));
            nodes.Append(std::move(n));
        }
        root.Set("nodes", std::move(nodes));
    }

    namespace fs = std::filesystem;
    const fs::path file = PathFromUtf8(path);
    std::error_code ec;
    if (file.has_parent_path()) fs::create_directories(file.parent_path(), ec);
    // Whole or not at all.
    fs::path temporary = file;
    temporary += ".new";
    const std::string body = JSON::Serialize(root, JSONSerializeOptions{true, 2});
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (out) {
            out.write(body.data(), static_cast<std::streamsize>(body.size()));
            out.flush();
        }
        if (!out) {
            nodesDirty = true;
            ReportError(-505, "Zigbee: the device list cannot be saved to " + path);
            return false;
        }
    }
    fs::rename(temporary, file, ec);
    if (ec) {
        nodesDirty = true;
        ReportError(-505, "Zigbee: the device list cannot be saved to " + path + ": " + ec.message());
        return false;
    }
    return true;
}

bool ZigbeeProtocol::LoadConfig(const std::string& path) {
    // The network lives in the stick; what is kept here is the device list,
    // in this folder from now on.
    if (path.empty()) return false;
    SetUserPath(path);
    {
        std::lock_guard<std::mutex> lock(nodeMutex);
        loadedNetwork = 0;
    }
    if (HasNetwork()) LoadNodes();
    return true;
}

bool ZigbeeProtocol::SaveConfig(const std::string& path) {
    if (!path.empty()) SetUserPath(path);
    return SaveNodes();
}

}  // namespace SmartHome
}  // namespace UltraCanvas
