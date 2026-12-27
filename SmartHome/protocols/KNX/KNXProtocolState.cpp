// KNXProtocolState.cpp
// The devices a KNX installation's group addresses make: their models and
// objects, the values the bus last gave them, the commands that reach them,
// and the imported table kept between runs.
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "KNXProtocol.h"
#include "KNXDevices.h"
#include "KNXImport.h"
#include "UltraCanvasTextUtils.h"   // TryParseFloat
#include "DataFormats/UltraCanvasJSON.h"
#include "../../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <system_error>

namespace UltraCanvas {
namespace SmartHome {

namespace {

using Params = std::map<std::string, std::string>;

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

// The status an actuator sends back for a command role; the role itself
// for one that has none.
KNXRole StatusRoleFor(KNXRole role) {
    switch (role) {
        case KNXRole::Switch: return KNXRole::SwitchState;
        case KNXRole::Brightness: return KNXRole::BrightnessState;
        case KNXRole::Colour: return KNXRole::ColourState;
        case KNXRole::ColourTemp: return KNXRole::ColourTempState;
        case KNXRole::Position: return KNXRole::PositionState;
        case KNXRole::Slat: return KNXRole::SlatState;
        case KNXRole::Setpoint: return KNXRole::SetpointState;
        case KNXRole::HvacMode: return KNXRole::HvacModeState;
        default: return role;
    }
}

bool IntParam(const Params& params, const char* key, long low, long high, long& out) {
    auto it = params.find(key);
    if (it == params.end() || it->second.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long value = std::strtol(it->second.c_str(), &end, 10);
    if (errno != 0 || end == it->second.c_str() || *end != '\0' || value < low || value > high) return false;
    out = value;
    return true;
}

// DPT 20.102: 0 auto, 1 comfort, 2 standby, 3 economy, 4 building protection.
int HvacModeFromName(const std::string& mode) {
    if (mode == "auto") return 0;
    if (mode == "heat" || mode == "comfort" || mode == "on" || mode == "cool") return 1;
    if (mode == "standby") return 2;
    if (mode == "eco" || mode == "economy" || mode == "night" || mode == "away") return 3;
    if (mode == "off" || mode == "frost" || mode == "protection") return 4;
    return -1;
}

}  // namespace

// ===== VALUES =====

bool KNXProtocol::DecodeValue(uint16_t raw, double& value, std::chrono::system_clock::time_point* when) const {
    std::vector<uint8_t> bytes;
    {
        std::lock_guard<std::mutex> lock(valueCacheMutex);
        auto it = valueCache.find(raw);
        if (it == valueCache.end() || it->second.empty()) return false;
        bytes = it->second;
        if (when) {
            auto t = valueCacheTime.find(raw);
            *when = t != valueCacheTime.end() ? t->second : std::chrono::system_clock::time_point{};
        }
    }
    int main = 0, sub = -1;
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        auto it = groupObjects.find(raw);
        if (it != groupObjects.end()) {
            main = it->second.DptMain;
            sub = it->second.DptSub;
        }
    }
    auto u = [&](size_t i) { return static_cast<uint32_t>(bytes[i]); };
    switch (main) {
        case 1: value = bytes[0] & 0x01; return true;
        case 2: value = bytes[0] & 0x03; return true;
        case 3: value = bytes[0] & 0x0F; return true;
        case 5:
            if (sub == 1) value = bytes[0] * 100.0 / 255.0;
            else if (sub == 3) value = bytes[0] * 360.0 / 255.0;
            else value = bytes[0];
            return true;
        case 6: value = static_cast<int8_t>(bytes[0]); return true;
        case 7:
            if (bytes.size() < 2) return false;
            value = (u(0) << 8) | u(1);
            return true;
        case 8:
            if (bytes.size() < 2) return false;
            value = static_cast<int16_t>((u(0) << 8) | u(1));
            return true;
        case 9:
            // 0x7FFF is "invalid data".
            if (bytes.size() < 2 || (bytes[0] == 0x7F && bytes[1] == 0xFF)) return false;
            value = DecodeFloat16(bytes[0], bytes[1]);
            return true;
        case 12:
            if (bytes.size() < 4) return false;
            value = (u(0) << 24) | (u(1) << 16) | (u(2) << 8) | u(3);
            return true;
        case 13:
            if (bytes.size() < 4) return false;
            value = static_cast<int32_t>((u(0) << 24) | (u(1) << 16) | (u(2) << 8) | u(3));
            return true;
        case 14: {
            if (bytes.size() < 4) return false;
            const float f = DecodeFloat32(bytes.data());
            if (!std::isfinite(f)) return false;
            value = f;
            return true;
        }
        case 17:
        case 18: value = bytes[0] & 0x3F; return true;
        case 20: value = bytes[0]; return true;
        case 232:
            if (bytes.size() < 3) return false;
            value = (u(0) << 16) | (u(1) << 8) | u(2);
            return true;
        default:
            // An address of no known type: read by its size.
            if (bytes.size() == 1) value = bytes[0];
            else if (bytes.size() == 2) value = DecodeFloat16(bytes[0], bytes[1]);
            else if (bytes.size() == 3) value = (u(0) << 16) | (u(1) << 8) | u(2);
            else value = DecodeFloat32(bytes.data());
            return std::isfinite(value);
    }
}

bool KNXProtocol::RoleValueLocked(const KNXDeviceModel& model, KNXRole role, double& value) const {
    // The status the actuator sent and the last command on the bus: the
    // newer one is what it is now.
    const KNXRole status = StatusRoleFor(role);
    double fromStatus = 0, fromCommand = 0;
    std::chrono::system_clock::time_point statusTime, commandTime;
    bool haveStatus = false, haveCommand = false;
    if (status != role) {
        auto it = model.Roles.find(status);
        haveStatus = it != model.Roles.end() && DecodeValue(it->second.Raw, fromStatus, &statusTime);
    }
    auto it = model.Roles.find(role);
    haveCommand = it != model.Roles.end() && DecodeValue(it->second.Raw, fromCommand, &commandTime);
    if (haveStatus && (!haveCommand || statusTime >= commandTime)) {
        value = fromStatus;
        return true;
    }
    if (haveCommand) {
        value = fromCommand;
        return true;
    }
    return false;
}

// ===== DEVICES =====

SmartHomeDeviceInfo KNXProtocol::ModelToDeviceInfoLocked(const KNXDeviceModel& model) const {
    SmartHomeDeviceInfo info;
    info.DeviceId = model.DeviceId;
    auto named = deviceNames.find(model.DeviceId);
    info.Name = named != deviceNames.end() ? named->second : model.Name;
    info.Manufacturer = "KNX";
    info.Model = "KNX group addresses";
    info.SerialNumber = model.DeviceId.substr(4);   // its main group address
    info.Category = model.Category;
    info.Protocol = SmartHomeProtocolType::KNX;
    info.Security = SmartHomeSecurityLevel::Basic;
    info.Reachable = connected || routingEnabled;
    info.State = info.Reachable ? SmartHomeDeviceState::Online : SmartHomeDeviceState::Offline;
    info.Room = model.Room;
    {
        std::lock_guard<std::mutex> lock(valueCacheMutex);
        std::chrono::system_clock::time_point newest{};
        for (const auto& [role, address] : model.Roles) {
            auto t = valueCacheTime.find(address.Raw);
            if (t != valueCacheTime.end() && t->second > newest) newest = t->second;
        }
        if (newest.time_since_epoch().count() != 0)
            info.LastSeen = static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(newest.time_since_epoch()).count());
    }
    auto has = [&](KNXRole r) { return model.Roles.count(r) != 0; };
    auto tag = [&](const char* t) { info.Capabilities.push_back(t); };
    if (has(KNXRole::Switch) || has(KNXRole::SwitchState)) tag("switch");
    if (has(KNXRole::Brightness) || has(KNXRole::BrightnessState) || has(KNXRole::Dimming)) tag("dimmer");
    if (has(KNXRole::Colour) || has(KNXRole::ColourState)) tag("colour");
    if (has(KNXRole::ColourTemp) || has(KNXRole::ColourTempState)) tag("colourTemperature");
    if (has(KNXRole::UpDown) || has(KNXRole::Position) || has(KNXRole::PositionState)) tag("position");
    if (has(KNXRole::Slat) || has(KNXRole::SlatState)) tag("tilt");
    if (has(KNXRole::Setpoint) || has(KNXRole::SetpointState) || has(KNXRole::HvacMode)) tag("thermostat");
    if (has(KNXRole::Temperature)) tag("temperature");
    if (has(KNXRole::Humidity)) tag("humidity");
    if (has(KNXRole::Illuminance)) tag("illuminance");
    if (has(KNXRole::Pressure)) tag("pressure");
    if (has(KNXRole::AirQuality)) tag("airQuality");
    if (has(KNXRole::Presence)) tag("motion");
    if (has(KNXRole::Contact)) tag("contact");
    if (has(KNXRole::Alarm)) tag("alarm");
    if (has(KNXRole::Power)) tag("power");
    if (has(KNXRole::Energy)) tag("energy");
    return info;
}

void KNXProtocol::RebuildDevices(bool announce) {
    std::vector<KNXGroupObject> objects;
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        objects.reserve(groupObjects.size());
        for (const auto& [raw, object] : groupObjects) objects.push_back(object);
    }
    const std::vector<KNXDeviceModel> models = BuildKNXDeviceModels(objects);

    // An address the export gave no type for is read and written as what it
    // does usually is.
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        for (const KNXDeviceModel& model : models) {
            for (const auto& [role, address] : model.Roles) {
                auto it = groupObjects.find(address.Raw);
                if (it == groupObjects.end() || (it->second.DptMain != 0 && !it->second.DptAssumed)) continue;
                int main = 0, sub = -1;
                KNXRoleDatapointType(role, main, sub);
                it->second.DptMain = main;
                it->second.DptSub = sub;
                it->second.DptAssumed = true;
                it->second.DPT = KNXDatapointTypeFrom(main, sub);
            }
        }
    }

    std::vector<std::string> gone, changed;
    std::map<std::string, SmartHomeDeviceInfo> infos;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        std::map<std::string, KNXDeviceModel> next;
        for (const KNXDeviceModel& model : models) next[model.DeviceId] = model;
        for (const auto& [id, model] : deviceModels)
            if (!next.count(id)) gone.push_back(id);
        for (const auto& [id, model] : next) {
            auto old = deviceModels.find(id);
            const bool same = old != deviceModels.end() && old->second.Name == model.Name &&
                              old->second.Category == model.Category && old->second.Room == model.Room &&
                              old->second.SensorType == model.SensorType &&
                              old->second.Roles.size() == model.Roles.size() &&
                              std::equal(old->second.Roles.begin(), old->second.Roles.end(), model.Roles.begin(),
                                         [](const auto& a, const auto& b) {
                                             return a.first == b.first && a.second.Raw == b.second.Raw;
                                         });
            if (!same) changed.push_back(id);
        }
        deviceModels = std::move(next);
        addressDevices.clear();
        for (const auto& [id, model] : deviceModels)
            for (const auto& [role, address] : model.Roles) {
                auto& list = addressDevices[address.Raw];
                if (std::find(list.begin(), list.end(), id) == list.end()) list.push_back(id);
            }
        for (const std::string& id : gone) {
            deviceObjects.erase(id);
            objectCategories.erase(id);
            deviceNames.erase(id);
        }
        // An object per device, made again when it became another kind.
        for (const auto& [id, model] : deviceModels) {
            auto kind = objectCategories.find(id);
            if (kind == objectCategories.end() || kind->second != model.Category || !deviceObjects.count(id)) {
                if (auto object = MakeKNXDevice(*this, id, model.Category)) {
                    deviceObjects[id] = object;
                    objectCategories[id] = model.Category;
                } else {
                    deviceObjects.erase(id);
                    objectCategories.erase(id);
                }
            }
            infos[id] = ModelToDeviceInfoLocked(model);
        }
    }
    {
        std::lock_guard<std::mutex> lock(deviceMutex);
        pairedDevices = infos;
    }
    if (!announce) return;
    for (const std::string& id : gone) {
        Notify([this, id]() {
            if (onDeviceLeave) onDeviceLeave(id);
        });
    }
    for (const std::string& id : changed) ReportDeviceChanged(id);
}

std::vector<SmartHomeDeviceInfo> KNXProtocol::GetPairedDevices() {
    std::vector<SmartHomeDeviceInfo> devices;
    std::lock_guard<std::mutex> lock(modelMutex);
    for (const auto& [id, model] : deviceModels) devices.push_back(ModelToDeviceInfoLocked(model));
    return devices;
}

std::vector<std::shared_ptr<ISmartHomeDevice>> KNXProtocol::GetDevices() const {
    std::vector<std::shared_ptr<ISmartHomeDevice>> devices;
    std::lock_guard<std::mutex> lock(modelMutex);
    for (const auto& [id, object] : deviceObjects) devices.push_back(object);
    return devices;
}

std::shared_ptr<ISmartHomeDevice> KNXProtocol::GetDevice(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(modelMutex);
    auto it = deviceObjects.find(deviceId);
    return it != deviceObjects.end() ? it->second : nullptr;
}

bool KNXProtocol::RemoveDevice(const std::string& deviceId) {
    return UnpairDevice(deviceId);
}

bool KNXProtocol::InterviewDevice(const std::string& deviceId) {
    return RefreshDevice(deviceId);
}

SmartHomeDeviceInfo KNXProtocol::GetKNXDeviceInfo(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(modelMutex);
    auto it = deviceModels.find(deviceId);
    return it != deviceModels.end() ? ModelToDeviceInfoLocked(it->second) : SmartHomeDeviceInfo{};
}

bool KNXProtocol::HasRole(const std::string& deviceId, KNXRole role) const {
    std::lock_guard<std::mutex> lock(modelMutex);
    auto it = deviceModels.find(deviceId);
    return it != deviceModels.end() && it->second.Roles.count(role) != 0;
}

bool KNXProtocol::GetRoleValue(const std::string& deviceId, KNXRole role, double& value) const {
    std::lock_guard<std::mutex> lock(modelMutex);
    auto it = deviceModels.find(deviceId);
    return it != deviceModels.end() && RoleValueLocked(it->second, role, value);
}

bool KNXProtocol::GetRoleDatapointType(const std::string& deviceId, KNXRole role, int& main, int& sub) const {
    KNXGroupAddress address;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        auto it = deviceModels.find(deviceId);
        if (it == deviceModels.end()) return false;
        auto r = it->second.Roles.find(role);
        if (r == it->second.Roles.end()) return false;
        address = r->second;
    }
    KNXGroupObject object;
    if (!GetGroupObject(address, object)) return false;
    main = object.DptMain;
    sub = object.DptSub;
    return true;
}

SmartHomeSensorType KNXProtocol::GetSensorType(const std::string& deviceId) const {
    std::lock_guard<std::mutex> lock(modelMutex);
    auto it = deviceModels.find(deviceId);
    return it != deviceModels.end() ? it->second.SensorType : SmartHomeSensorType::Unknown;
}

bool KNXProtocol::SetDeviceName(const std::string& deviceId, const std::string& name) {
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        if (!deviceModels.count(deviceId)) return false;
        if (name.empty()) deviceNames.erase(deviceId);
        else deviceNames[deviceId] = name;
    }
    SaveGroups();
    ReportDeviceChanged(deviceId);
    return true;
}

bool KNXProtocol::RefreshDevice(const std::string& deviceId) {
    std::vector<uint16_t> addresses;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        auto it = deviceModels.find(deviceId);
        if (it == deviceModels.end()) return false;
        const KNXDeviceModel& model = it->second;
        for (const auto& [role, address] : model.Roles) {
            // A command is read through its status where there is one; the
            // ones that only move something have nothing to read.
            const KNXRole status = StatusRoleFor(role);
            if (status != role && model.Roles.count(status)) continue;
            if (role == KNXRole::UpDown || role == KNXRole::StepStop || role == KNXRole::Dimming ||
                role == KNXRole::Scene)
                continue;
            addresses.push_back(address.Raw);
        }
    }
    QueueReads(addresses);
    return connected || routingEnabled;
}

// ===== COMMANDS =====

bool KNXProtocol::DeviceCommand(const KNXDeviceModel& model, const std::string& command, const Params& params) {
    auto address = [&](KNXRole role) -> KNXGroupAddress {
        auto it = model.Roles.find(role);
        return it != model.Roles.end() ? it->second : KNXGroupAddress();
    };
    auto has = [&](KNXRole role) { return model.Roles.count(role) != 0; };
    auto value = [&](KNXRole role, double& out) {
        std::lock_guard<std::mutex> lock(modelMutex);
        return RoleValueLocked(model, role, out);
    };
    // 0-255, the scale the home uses, is DPT 5.001's own byte.
    auto writeByte = [&](KNXRole role, long byte) {
        return GroupWrite(address(role), {static_cast<uint8_t>(std::clamp(byte, 0L, 255L))});
    };
    auto power = [&](bool on) {
        if (has(KNXRole::Switch)) return GroupWriteBool(address(KNXRole::Switch), on);
        if (has(KNXRole::Brightness)) return writeByte(KNXRole::Brightness, on ? 255 : 0);
        return false;
    };

    if (command == "turnOn" || command == "on") return power(true);
    if (command == "turnOff" || command == "off") return power(false);
    if (command == "toggle") {
        double now = 0;
        bool on = false;
        if (value(KNXRole::Switch, now)) on = now != 0;
        else if (value(KNXRole::Brightness, now)) on = now > 0;
        return power(!on);
    }
    if (command == "setBrightness" || command == "setLevel") {
        long level = 0;
        if (!IntParam(params, "level", 0, 255, level) && !IntParam(params, "brightness", 0, 255, level)) return false;
        if (!has(KNXRole::Brightness)) return power(level > 0);
        if (level == 0 && has(KNXRole::Switch)) return power(false);
        return writeByte(KNXRole::Brightness, level);
    }
    if (command == "setLight") {
        auto on = params.find("on");
        if (on != params.end() && on->second == "false") return power(false);
        long brightness = -1, kelvin = 0, r = -1, g = -1, b = -1;
        IntParam(params, "brightness", 0, 255, brightness);
        IntParam(params, "colorTemp", 0, 20000, kelvin);
        IntParam(params, "r", 0, 255, r);
        IntParam(params, "g", 0, 255, g);
        IntParam(params, "b", 0, 255, b);
        bool ok = (brightness > 0 && has(KNXRole::Brightness)) ? writeByte(KNXRole::Brightness, brightness)
                                                               : power(true);
        if (ok && has(KNXRole::Colour) && r >= 0 && g >= 0 && b >= 0 && (r || g || b))
            ok = GroupWriteRGB(address(KNXRole::Colour), static_cast<uint8_t>(r), static_cast<uint8_t>(g),
                               static_cast<uint8_t>(b));
        else if (ok && has(KNXRole::ColourTemp) && kelvin >= 1000)
            ok = GroupWriteUInt16(address(KNXRole::ColourTemp), static_cast<uint16_t>(kelvin));
        return ok;
    }
    if (command == "setColor" || command == "setColour") {
        if (!has(KNXRole::Colour)) return false;
        long r = 0, g = 0, b = 0;
        const bool shortNames = IntParam(params, "r", 0, 255, r) && IntParam(params, "g", 0, 255, g) &&
                                IntParam(params, "b", 0, 255, b);
        if (!shortNames && !(IntParam(params, "red", 0, 255, r) && IntParam(params, "green", 0, 255, g) &&
                             IntParam(params, "blue", 0, 255, b)))
            return false;
        return GroupWriteRGB(address(KNXRole::Colour), static_cast<uint8_t>(r), static_cast<uint8_t>(g),
                             static_cast<uint8_t>(b));
    }
    if (command == "setColorTemp" || command == "setColorTemperature" || command == "setColourTemperature") {
        long kelvin = 0;
        if (!has(KNXRole::ColourTemp) ||
            (!IntParam(params, "kelvin", 1000, 20000, kelvin) && !IntParam(params, "colorTemp", 1000, 20000, kelvin)))
            return false;
        return GroupWriteUInt16(address(KNXRole::ColourTemp), static_cast<uint16_t>(kelvin));
    }
    if (command == "dim") {
        // Relative dimming: brighter or darker by a step (1 the largest, 7
        // the smallest), or "stop".
        if (!has(KNXRole::Dimming)) return false;
        auto direction = params.find("direction");
        if (direction == params.end()) return false;
        if (direction->second == "stop") return StopDimming(address(KNXRole::Dimming));
        long step = 1;
        IntParam(params, "step", 1, 7, step);
        return StartDimming(address(KNXRole::Dimming), direction->second == "up", static_cast<uint8_t>(step));
    }

    // Blinds: the home counts 100 open, KNX 0 open.
    if (command == "open" || command == "up") {
        if (has(KNXRole::UpDown)) return MoveBlind(address(KNXRole::UpDown), false);
        return has(KNXRole::Position) && writeByte(KNXRole::Position, 0);
    }
    if (command == "close" || command == "down") {
        if (has(KNXRole::UpDown)) return MoveBlind(address(KNXRole::UpDown), true);
        return has(KNXRole::Position) && writeByte(KNXRole::Position, 255);
    }
    if (command == "stop") {
        if (has(KNXRole::StepStop)) return StopBlind(address(KNXRole::StepStop));
        if (has(KNXRole::Dimming)) return StopDimming(address(KNXRole::Dimming));
        return false;
    }
    if (command == "setPosition") {
        long position = 0;
        if (!IntParam(params, "position", 0, 100, position)) return false;
        if (has(KNXRole::Position))
            return writeByte(KNXRole::Position, std::lround((100 - position) * 255.0 / 100.0));
        // Only up and down: all the way, or nothing.
        if (has(KNXRole::UpDown) && (position == 0 || position == 100))
            return MoveBlind(address(KNXRole::UpDown), position == 0);
        return false;
    }
    if (command == "setTilt") {
        long tilt = 0;
        if (!has(KNXRole::Slat) || !IntParam(params, "tilt", 0, 100, tilt)) return false;
        return writeByte(KNXRole::Slat, std::lround((100 - tilt) * 255.0 / 100.0));
    }

    // Heating.
    if (command == "setTargetTemp" || command == "setTemperature") {
        auto it = params.find("temperature");
        float temperature = 0;
        if (!has(KNXRole::Setpoint) || it == params.end() || !UltraCanvas::TryParseFloat(it->second, temperature) ||
            !std::isfinite(temperature) || temperature < -50 || temperature > 100)
            return false;
        return SetTemperature(address(KNXRole::Setpoint), temperature);
    }
    if (command == "setMode" || command == "setHVACMode") {
        if (!has(KNXRole::HvacMode)) return false;
        long numeric = 0;
        int mode = -1;
        if (IntParam(params, "mode", 0, 4, numeric)) mode = static_cast<int>(numeric);
        else if (auto it = params.find("mode"); it != params.end()) mode = HvacModeFromName(it->second);
        if (mode < 0) return false;
        return SetHVACMode(address(KNXRole::HvacMode), static_cast<uint8_t>(mode));
    }

    if (command == "refresh" || command == "read") return RefreshDevice(model.DeviceId);
    return false;
}

// ===== THE IMPORTED TABLE =====

void KNXProtocol::SetUserPath(const std::string& folder) {
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        userPath = folder;
    }
    LoadGroups();
    RebuildDevices(initialized);
}

std::string KNXProtocol::GetGroupFilePath() const {
    std::string directory;
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        directory = userPath;
    }
    if (directory.empty()) directory = DefaultDataDirectory();
    if (directory.empty()) return std::string();
    return PathToUtf8(PathFromUtf8(directory) / PathFromUtf8("knx-groups.json"));
}

bool KNXProtocol::LoadGroups() {
    const std::string path = GetGroupFilePath();
    if (path.empty()) return false;
    std::string text;
    {
        std::ifstream in(PathFromUtf8(path), std::ios::binary);
        if (!in) return false;   // nothing imported yet
        std::ostringstream body;
        body << in.rdbuf();
        text = body.str();
    }
    JSONParseResult result;
    const JSONValue root = JSON::Parse(text, &result);
    if (!root.IsObject()) {
        ReportError(-602, "KNX: the group addresses in " + path + " cannot be read; import them again");
        return false;
    }
    std::map<uint16_t, KNXGroupObject> loaded;
    for (const JSONValue& a : root.Get("addresses").GetElements()) {
        KNXGroupObject object;
        object.Address = KNXGroupAddress::FromString(a.Get("address").GetString());
        if (object.Address.Raw == 0) continue;
        object.Name = a.Get("name").GetString();
        object.Description = a.Get("description").GetString();
        int main = 0, sub = -1;
        if (ParseKNXDatapointType(a.Get("dpt").GetString(), main, sub)) {
            object.DptMain = main;
            object.DptSub = sub;
            object.DPT = KNXDatapointTypeFrom(main, sub);
        }
        object.MainGroup = a.Get("mainGroup").GetString();
        object.MiddleGroup = a.Get("middleGroup").GetString();
        object.FunctionId = a.Get("functionId").GetString();
        object.FunctionName = a.Get("function").GetString();
        object.Room = a.Get("room").GetString();
        object.Floor = a.Get("floor").GetString();
        loaded[object.Address.Raw] = std::move(object);
    }
    std::map<std::string, std::string> names;
    for (const auto& [id, name] : root.Get("names").GetMembers())
        if (name.IsString() && !name.GetString().empty()) names[id] = name.GetString();
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        groupObjects = std::move(loaded);
    }
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        deviceNames = std::move(names);
        importFormat = root.Get("format").GetString();
    }
    if (const std::string gateway = root.Get("gateway").GetString(); !gateway.empty()) {
        const size_t colon = gateway.rfind(':');
        long port = KNX_PORT;
        const std::string host = colon == std::string::npos ? gateway : gateway.substr(0, colon);
        if (colon != std::string::npos) {
            char* end = nullptr;
            port = std::strtol(gateway.c_str() + colon + 1, &end, 10);
            if (!end || *end != '\0' || port <= 0 || port > 65535) port = KNX_PORT;
        }
        if (!host.empty()) SetGateway(host, static_cast<uint16_t>(port));
    }
    return true;
}

bool KNXProtocol::SaveGroups() {
    const std::string path = GetGroupFilePath();
    return !path.empty() && SaveGroupsTo(path);
}

bool KNXProtocol::SaveGroupsTo(const std::string& path) {
    JSONValue root = JSONValue::MakeObject();
    root.Set("version", 1);
    {
        // A gateway named by hand (one a search does not find) is kept.
        std::lock_guard<std::mutex> lock(gatewayMutex);
        if (gatewaySetByHand && !gatewayIP.empty()) root.Set("gateway", gatewayIP + ":" + std::to_string(gatewayPort));
    }
    {
        std::lock_guard<std::mutex> lock(modelMutex);
        root.Set("format", importFormat);
        JSONValue names = JSONValue::MakeObject();
        for (const auto& [id, name] : deviceNames) names.Set(id, name);
        root.Set("names", std::move(names));
    }
    JSONValue addresses = JSONValue::MakeArray();
    {
        std::lock_guard<std::mutex> lock(groupObjectsMutex);
        for (const auto& [raw, o] : groupObjects) {
            JSONValue a = JSONValue::MakeObject();
            a.Set("address", o.Address.ToString());
            a.Set("name", o.Name);
            if (!o.Description.empty()) a.Set("description", o.Description);
            if (!o.DptAssumed && o.DptMain > 0) a.Set("dpt", KNXDatapointTypeText(o.DptMain, o.DptSub));
            if (!o.MainGroup.empty()) a.Set("mainGroup", o.MainGroup);
            if (!o.MiddleGroup.empty()) a.Set("middleGroup", o.MiddleGroup);
            if (!o.FunctionId.empty()) a.Set("functionId", o.FunctionId);
            if (!o.FunctionName.empty()) a.Set("function", o.FunctionName);
            if (!o.Room.empty()) a.Set("room", o.Room);
            if (!o.Floor.empty()) a.Set("floor", o.Floor);
            addresses.Append(std::move(a));
        }
    }
    root.Set("addresses", std::move(addresses));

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
            ReportError(-603, "KNX: the group addresses cannot be saved to " + path);
            return false;
        }
    }
    fs::rename(temporary, file, ec);
    if (ec) {
        ReportError(-603, "KNX: the group addresses cannot be saved to " + path + ": " + ec.message());
        return false;
    }
    return true;
}

}  // namespace SmartHome
}  // namespace UltraCanvas
