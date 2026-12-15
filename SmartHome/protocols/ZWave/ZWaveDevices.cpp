// ZWaveDevices.cpp
// Version: 1.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "ZWaveDevices.h"
#include "ZWaveProtocol.h"

#include <algorithm>
#include <cmath>

namespace UltraCanvas {
namespace SmartHome {

namespace {

using CC = ZWaveCommandClass;
using Params = std::map<std::string, std::string>;

// The first set value of a command class at an index, on any endpoint.
// A value of `node`: it must outlive the pointer, so not a temporary.
const ZWaveValue* Find(const ZWaveNode&& node, CC cc, int index = -1) = delete;
const ZWaveValue* Find(const ZWaveNode& node, CC cc, int index = -1) {
    for (const auto& [id, value] : node.Values) {
        if (value.CommandClass == cc && value.IsSet && (index < 0 || value.Index == index)) return &value;
    }
    return nullptr;
}

DeviceCapability CapabilitiesFrom(const SmartHomeDeviceInfo& info) {
    DeviceCapability caps = DeviceCapability::NoCapabilities;
    auto has = [&](const char* tag) {
        return std::find(info.Capabilities.begin(), info.Capabilities.end(), tag) != info.Capabilities.end();
    };
    if (has("switch")) caps = caps | DeviceCapability::OnOff;
    if (has("dimmer")) caps = caps | DeviceCapability::Brightness;
    if (has("colour")) caps = caps | DeviceCapability::ColorRGB;
    if (has("temperature") || has("thermostat")) caps = caps | DeviceCapability::Temperature;
    if (has("humidity")) caps = caps | DeviceCapability::Humidity;
    if (has("motion")) caps = caps | DeviceCapability::Motion;
    if (has("contact")) caps = caps | DeviceCapability::Contact;
    if (has("lock")) caps = caps | DeviceCapability::Lock;
    if (has("battery")) caps = caps | DeviceCapability::Battery;
    if (has("power")) caps = caps | DeviceCapability::Power;
    if (has("energy")) caps = caps | DeviceCapability::Energy;
    if (has("position")) caps = caps | DeviceCapability::Position;
    if (has("thermostat")) caps = caps | DeviceCapability::Mode;
    return caps;
}

// Everything ISmartHomeDevice asks of every device, answered from the node.
template <typename Interface>
class ZWaveDevice : public Interface {
public:
    ZWaveDevice(ZWaveProtocol& owner, uint8_t id) : protocol(owner), nodeId(id) {}

    std::string GetDeviceId() const override { return Info().DeviceId; }
    std::string GetName() const override { return Info().Name; }
    void SetName(const std::string& name) override { protocol.SetNodeName(nodeId, name); }
    SmartHomeDeviceCategory GetCategory() const override { return Info().Category; }
    SmartHomeProtocolType GetProtocol() const override { return SmartHomeProtocolType::ZWave; }
    std::string GetManufacturer() const override { return Info().Manufacturer; }
    std::string GetModel() const override { return Info().Model; }
    std::string GetFirmwareVersion() const override { return Info().FirmwareVersion; }
    std::string GetSerialNumber() const override { return Info().SerialNumber; }
    SmartHomeDeviceInfo GetDeviceInfo() const override { return Info(); }
    SmartHomeDeviceState GetState() const override { return Info().State; }
    bool IsReachable() const override { return Info().Reachable; }
    uint64_t GetLastSeen() const override { return Info().LastSeen; }
    void UpdateLastSeen() override {}

    DeviceCapability GetCapabilities() const override { return CapabilitiesFrom(Info()); }
    bool HasCapability(DeviceCapability capability) const override {
        return ::UltraCanvas::SmartHome::HasCapability(GetCapabilities(), capability);
    }
    std::vector<std::string> GetSupportedCommands() const override {
        std::vector<std::string> all = Commands();
        all.push_back("refresh");
        return all;
    }
    std::vector<DeviceEndpoint> GetEndpoints() const override { return {GetEndpoint(1)}; }
    DeviceEndpoint GetEndpoint(int endpointId) const override {
        const SmartHomeDeviceInfo info = Info();
        DeviceEndpoint endpoint;
        endpoint.EndpointId = endpointId;
        endpoint.Name = info.Name;
        endpoint.Category = info.Category;
        endpoint.Capabilities = CapabilitiesFrom(info);
        return endpoint;
    }

    // Z-Wave values are reached through the protocol's value API
    // (ZWaveProtocol::GetValue and SetValue*); the device keeps no table.
    std::map<std::string, DeviceAttribute> GetAttributes() const override { return {}; }
    DeviceAttribute GetAttribute(const std::string&) const override { return {}; }
    bool SetAttribute(const std::string&, const std::any&) override { return false; }
    bool HasAttribute(const std::string&) const override { return false; }

    bool ExecuteCommand(const std::string& command, const Params& params) override {
        return protocol.SendCommand(GetDeviceId(), command, params);
    }
    bool SupportsCommand(const std::string& command) const override {
        const auto all = GetSupportedCommands();
        return std::find(all.begin(), all.end(), command) != all.end();
    }
    bool Poll() override { return protocol.RefreshNodeInfo(nodeId); }
    int GetPollInterval() const override { return 0; }   // nodes report to the lifeline
    SmartHomeSecurityLevel GetSecurityLevel() const override { return Info().Security; }

    bool IsBatteryPowered() const override {
        const ZWaveNode node = Node();
        return node.CommandClasses.count(CC::Battery) > 0 || Find(node, CC::Battery) != nullptr;
    }
    int GetBatteryLevel() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::Battery, 0);
        if (v) return v->ByteValue;
        return IsBatteryPowered() ? 100 : -1;   // not reported yet: no warning
    }
    bool IsLowBattery() const override {
        const int level = GetBatteryLevel();
        return level >= 0 && level < 15;
    }

protected:
    virtual std::vector<std::string> Commands() const = 0;

    SmartHomeDeviceInfo Info() const { return protocol.GetNodeDeviceInfo(nodeId); }
    ZWaveNode Node() const {
        ZWaveNode node;
        protocol.CopyNode(nodeId, node);
        return node;
    }
    bool Send(const std::string& command, const Params& params = {}) {
        return protocol.SendCommand(GetDeviceId(), command, params);
    }
    static int Level(const ZWaveNode& node) {
        const ZWaveValue* v = Find(node, CC::SwitchMultilevel, 0);
        return v ? v->ByteValue : -1;
    }

    ZWaveProtocol& protocol;
    const uint8_t nodeId;
};

// ===== LIGHT =====

class ZWaveLight : public ZWaveDevice<ISmartLight> {
public:
    using ZWaveDevice::ZWaveDevice;

    bool TurnOn() override { return Send("turnOn"); }
    bool TurnOff() override { return Send("turnOff"); }
    bool Toggle() override { return Send("toggle"); }
    bool IsOn() const override {
        const ZWaveNode node = Node();
        const int level = Level(node);
        if (level >= 0) return level > 0;
        const ZWaveValue* sw = Find(node, CC::SwitchBinary, 0);
        return sw && sw->BoolValue;
    }
    bool SetBrightness(uint8_t level) override { return Send("setBrightness", {{"level", std::to_string(level)}}); }
    uint8_t GetBrightness() const override {
        const int level = Level(Node());
        if (level < 0) return IsOn() ? 255 : 0;
        return static_cast<uint8_t>(level >= 99 ? 255 : std::lround(level * 255.0 / 99.0));
    }
    bool SetColorTemperature(uint16_t) override { return false; }
    uint16_t GetColorTemperature() const override { return 0; }
    bool SetColorRGB(uint8_t r, uint8_t g, uint8_t b) override {
        return Send("setColor", {{"r", std::to_string(r)}, {"g", std::to_string(g)}, {"b", std::to_string(b)}});
    }
    void GetColorRGB(uint8_t& r, uint8_t& g, uint8_t& b) const override {
        const ZWaveNode node = Node();
        const ZWaveValue* red = Find(node, CC::SwitchColor, 2);
        const ZWaveValue* green = Find(node, CC::SwitchColor, 3);
        const ZWaveValue* blue = Find(node, CC::SwitchColor, 4);
        r = red ? red->ByteValue : 255;
        g = green ? green->ByteValue : 255;
        b = blue ? blue->ByteValue : 255;
    }
    bool SetColorHSV(uint16_t, uint8_t, uint8_t) override { return false; }
    void GetColorHSV(uint16_t& hue, uint8_t& saturation, uint8_t& value) const override {
        hue = 0;
        saturation = 0;
        value = GetBrightness();
    }
    SmartHomeLightState GetLightState() const override {
        SmartHomeLightState state;
        state.On = IsOn();
        state.Brightness = GetBrightness();
        state.Capabilities = static_cast<uint32_t>(SmartHomeLightCapability::OnOff);
        if (SupportsDimming()) state.Capabilities |= static_cast<uint32_t>(SmartHomeLightCapability::Brightness);
        if (SupportsColor()) {
            state.Capabilities |= static_cast<uint32_t>(SmartHomeLightCapability::ColorRGB);
            GetColorRGB(state.Red, state.Green, state.Blue);
        }
        return state;
    }
    bool SetLightState(const SmartHomeLightState& state) override {
        return Send("setLight", {{"on", state.On ? "true" : "false"},
                                 {"brightness", std::to_string(state.Brightness)},
                                 {"r", std::to_string(state.Red)},
                                 {"g", std::to_string(state.Green)},
                                 {"b", std::to_string(state.Blue)}});
    }
    bool SupportsColorTemperature() const override { return false; }
    bool SupportsColor() const override { return Node().CommandClasses.count(CC::SwitchColor) > 0; }
    bool SupportsDimming() const override { return Node().CommandClasses.count(CC::SwitchMultilevel) > 0; }

protected:
    std::vector<std::string> Commands() const override {
        std::vector<std::string> c = {"turnOn", "turnOff", "toggle", "setLight"};
        if (SupportsDimming()) c.push_back("setBrightness");
        if (SupportsColor()) c.push_back("setColor");
        return c;
    }
};

// ===== SWITCH / PLUG =====

class ZWaveSwitch : public ZWaveDevice<ISmartSwitch> {
public:
    using ZWaveDevice::ZWaveDevice;

    // A plug when it meters, a switch when it does not: the node information
    // frame decides, so the category is asked each time.
    SmartHomeDeviceCategory GetCategory() const override { return Info().Category; }

    bool TurnOn() override { return Send("turnOn"); }
    bool TurnOff() override { return Send("turnOff"); }
    bool Toggle() override { return Send("toggle"); }
    bool IsOn() const override {
        const ZWaveNode node = Node();
        if (const ZWaveValue* sw = Find(node, CC::SwitchBinary, 0)) return sw->BoolValue;
        const int level = Level(node);
        if (level >= 0) return level > 0;
        const ZWaveValue* basic = Find(node, CC::Basic, 0);
        return basic && basic->ByteValue > 0;
    }
    bool SupportsPowerMonitoring() const override {
        const ZWaveNode node = Node();
        return node.CommandClasses.count(CC::Meter) > 0 || Find(node, CC::Meter) != nullptr ||
               Find(node, CC::SensorMultilevel, 0x04) != nullptr;
    }
    float GetPower() const override {
        const ZWaveNode node = Node();
        if (const ZWaveValue* v = Find(node, CC::Meter, 2)) return v->DecimalValue;
        if (const ZWaveValue* v = Find(node, CC::SensorMultilevel, 0x04)) return v->DecimalValue;
        return 0.0f;
    }
    float GetVoltage() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::Meter, 4);
        return v ? v->DecimalValue : 0.0f;
    }
    float GetCurrent() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::Meter, 5);
        return v ? v->DecimalValue : 0.0f;
    }
    float GetEnergyUsage() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::Meter, 0);
        return v ? v->DecimalValue : 0.0f;
    }

protected:
    std::vector<std::string> Commands() const override { return {"turnOn", "turnOff", "toggle"}; }
};

// ===== COVER =====

class ZWaveBlind : public ZWaveDevice<ISmartBlind> {
public:
    using ZWaveDevice::ZWaveDevice;

    bool Open() override { return Send("open"); }
    bool Close() override { return Send("close"); }
    bool Stop() override { return Send("stop"); }
    bool SetPosition(uint8_t position) override { return Send("setPosition", {{"position", std::to_string(position)}}); }
    uint8_t GetPosition() const override {
        // Level 99 is fully open; 0 is closed.
        const int level = Level(Node());
        if (level < 0) return 0;
        return static_cast<uint8_t>(level >= 99 ? 100 : std::lround(level * 100.0 / 99.0));
    }
    bool IsMoving() const override { return false; }
    bool HasReading(const std::string& attribute) const override {
        if (attribute == "position") return Level(Node()) >= 0;
        return true;
    }

protected:
    std::vector<std::string> Commands() const override { return {"open", "close", "stop", "setPosition"}; }
};

// ===== THERMOSTAT =====

class ZWaveThermostat : public ZWaveDevice<ISmartThermostat> {
public:
    using ZWaveDevice::ZWaveDevice;

    float GetCurrentTemperature() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::SensorMultilevel, 0x01);
        return v ? v->DecimalValue : 0.0f;
    }
    float GetTargetTemperature() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::ThermostatSetpoint, Mode(node) == "cool" ? 2 : 1);
        if (!v) v = Find(node, CC::ThermostatSetpoint);
        return v ? v->DecimalValue : 0.0f;
    }
    bool SetTargetTemperature(float temperature) override {
        char text[32];
        std::snprintf(text, sizeof text, "%.1f", static_cast<double>(temperature));
        std::string value = text;
        std::replace(value.begin(), value.end(), ',', '.');   // whatever the C locale says
        return Send("setTargetTemp", {{"temperature", value}});
    }
    float GetHumidity() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::SensorMultilevel, 0x05);
        return v ? v->DecimalValue : 0.0f;
    }
    std::string GetMode() const override { return Mode(Node()); }
    bool SetMode(const std::string& mode) override { return Send("setMode", {{"mode", mode}}); }
    std::vector<std::string> GetSupportedModes() const override {
        const ZWaveNode node = Node();
        if (!node.CommandClasses.count(CC::ThermostatMode)) return {"heat"};   // a radiator valve with a setpoint only
        // The thermostat's own list once it has given it.
        const ZWaveValue* v = Find(node, CC::ThermostatMode, 0);
        if (v && v->ListItems.size() > 1) return v->ListItems;
        return {"heat", "cool", "auto", "off"};
    }
    // Fan modes as ZWaveCC::ThermostatFanModeName names them ("auto",
    // "low", "high", ...), "off" while the fan is stopped.
    std::string GetFanMode() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::ThermostatFanMode, 0);
        if (v && v->IsSet && v->ListSelection >= 0 && v->ListSelection < static_cast<int>(v->ListItems.size())) {
            return v->ListItems[v->ListSelection];
        }
        return "auto";
    }
    bool SetFanMode(const std::string& mode) override {
        if (!Node().CommandClasses.count(CC::ThermostatFanMode)) return false;
        return Send("setFanMode", {{"mode", mode}});
    }
    bool IsRunning() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::ThermostatOperatingState, 0);
        return v && v->ListSelection >= 0 && v->ListSelection < static_cast<int>(v->ListItems.size()) &&
               v->ListItems[v->ListSelection] == "running";
    }
    SmartHomeThermostatState GetThermostatState() const override {
        SmartHomeThermostatState state;
        state.CurrentTemperature = GetCurrentTemperature();
        state.TargetTemperature = GetTargetTemperature();
        state.Humidity = GetHumidity();
        state.HasCurrentTemperature = HasReading("temperature");
        state.HasTargetTemperature = HasReading("target");
        state.HasHumidity = HasReading("humidity");
        state.Mode = GetMode();
        state.FanMode = GetFanMode();
        state.Running = IsRunning();
        return state;
    }
    // A value the node has not reported since it joined (or since this
    // computer started) is not set.
    bool HasReading(const std::string& attribute) const override {
        const ZWaveNode node = Node();
        if (attribute == "temperature") return Find(node, CC::SensorMultilevel, 0x01) != nullptr;
        if (attribute == "target") return Find(node, CC::ThermostatSetpoint) != nullptr;
        if (attribute == "humidity") return Find(node, CC::SensorMultilevel, 0x05) != nullptr;
        return true;
    }

protected:
    std::vector<std::string> Commands() const override {
        if (Node().CommandClasses.count(CC::ThermostatFanMode)) return {"setTargetTemp", "setMode", "setFanMode"};
        return {"setTargetTemp", "setMode"};
    }

private:
    static std::string Mode(const ZWaveNode& node) {
        const ZWaveValue* v = Find(node, CC::ThermostatMode, 0);
        if (v && v->ListSelection >= 0 && v->ListSelection < static_cast<int>(v->ListItems.size())) {
            return v->ListItems[v->ListSelection];
        }
        return "heat";
    }
};

// ===== LOCK =====

class ZWaveLock : public ZWaveDevice<ISmartLock> {
public:
    using ZWaveDevice::ZWaveDevice;

    bool Lock() override { return Send("lock"); }
    bool Unlock() override { return Send("unlock"); }
    bool IsLocked() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::DoorLock, 0);
        return v && v->BoolValue;
    }
    bool IsJammed() const override {
        const ZWaveNode node = Node();
        const ZWaveValue* v = Find(node, CC::Alarm, (0x06 << 8) | 0x0B);
        return v && v->BoolValue;
    }
    SmartHomeLockState GetLockState() const override {
        SmartHomeLockState state;
        state.Locked = IsLocked();
        state.Jammed = IsJammed();
        const int battery = GetBatteryLevel();
        state.BatteryLevel = static_cast<uint8_t>(battery < 0 ? 0 : battery);
        state.LastActivity = GetLastActivity();
        return state;
    }
    std::string GetLastUser() const override { return ""; }
    uint64_t GetLastActivity() const override { return Info().LastSeen; }

protected:
    std::vector<std::string> Commands() const override { return {"lock", "unlock"}; }
};

// ===== SENSOR =====

class ZWaveSensor : public ZWaveDevice<ISmartSensor> {
public:
    using ZWaveDevice::ZWaveDevice;

    SmartHomeSensorType GetSensorType() const override { return Primary(Node()).type; }
    SmartHomeSensorReading GetReading() const override {
        const ZWaveNode node = Node();
        const Choice choice = Primary(node);
        SmartHomeSensorReading reading;
        reading.Type = choice.type;
        reading.Unit = choice.unit;
        reading.Timestamp = Info().LastSeen;
        if (choice.value) {
            if (choice.binary) {
                reading.Triggered = choice.value->BoolValue;
                reading.Value = reading.Triggered ? 1.0f : 0.0f;
            } else {
                reading.Value = choice.value->DecimalValue;
            }
        }
        return reading;
    }
    float GetValue() const override { return GetReading().Value; }
    std::string GetUnit() const override { return Primary(Node()).unit; }
    bool IsTriggered() const override { return GetReading().Triggered; }
    // A measurement the node has not reported; an event sensor rests until
    // it fires.
    bool HasReading(const std::string& attribute) const override {
        if (attribute != "value" && attribute != "temperature" && attribute != "humidity") return true;
        const Choice choice = Primary(Node());
        return choice.binary || choice.value != nullptr;
    }

protected:
    std::vector<std::string> Commands() const override { return {}; }

private:
    struct Choice {
        SmartHomeSensorType type = SmartHomeSensorType::Unknown;
        bool binary = false;
        const ZWaveValue* value = nullptr;
        std::string unit;
    };

    // What the home shows for a sensor that may measure several things: an
    // event (motion, a door, a leak) before a measurement, as a multisensor
    // is bought for its motion detector.
    static Choice Primary(const ZWaveNode& node) {
        static const struct { int index; SmartHomeSensorType type; } binaries[] = {
            {0x0C, SmartHomeSensorType::Motion}, {0x0A, SmartHomeSensorType::Contact},
            {0x06, SmartHomeSensorType::Water},  {0x02, SmartHomeSensorType::Smoke},
            {0x03, SmartHomeSensorType::CarbonMonoxide},
        };
        for (const auto& b : binaries) {
            if (const ZWaveValue* v = Find(node, CC::SensorBinary, b.index)) return {b.type, true, v, ""};
        }
        if (const ZWaveValue* v = Find(node, CC::SensorBinary)) return {SmartHomeSensorType::Unknown, true, v, ""};
        const bool eventSensor = node.GenericType == 0x20 || node.GenericType == 0x07 || node.GenericType == 0xA1;
        if (eventSensor) return {SmartHomeSensorType::Unknown, true, nullptr, ""};

        static const struct { int index; SmartHomeSensorType type; } levels[] = {
            {0x01, SmartHomeSensorType::Temperature}, {0x05, SmartHomeSensorType::Humidity},
            {0x03, SmartHomeSensorType::Light},       {0x08, SmartHomeSensorType::Pressure},
            {0x09, SmartHomeSensorType::Pressure},    {0x11, SmartHomeSensorType::AirQuality},
            {0x04, SmartHomeSensorType::Power},
        };
        for (const auto& l : levels) {
            if (const ZWaveValue* v = Find(node, CC::SensorMultilevel, l.index)) return {l.type, false, v, v->Units};
        }
        if (const ZWaveValue* v = Find(node, CC::Meter, 2)) return {SmartHomeSensorType::Power, false, v, "W"};
        if (node.GenericType == 0x31) return {SmartHomeSensorType::Power, false, nullptr, "W"};
        if (node.GenericType == 0x21) return {SmartHomeSensorType::Temperature, false, nullptr, "°C"};
        return {};
    }
};

}  // namespace

std::shared_ptr<ISmartHomeDevice> MakeZWaveDevice(ZWaveProtocol& protocol, uint8_t nodeId,
                                                  SmartHomeDeviceCategory category) {
    switch (category) {
        case SmartHomeDeviceCategory::Light: return std::make_shared<ZWaveLight>(protocol, nodeId);
        case SmartHomeDeviceCategory::Switch:
        case SmartHomeDeviceCategory::Plug: return std::make_shared<ZWaveSwitch>(protocol, nodeId);
        case SmartHomeDeviceCategory::Blind: return std::make_shared<ZWaveBlind>(protocol, nodeId);
        case SmartHomeDeviceCategory::Thermostat: return std::make_shared<ZWaveThermostat>(protocol, nodeId);
        case SmartHomeDeviceCategory::Lock: return std::make_shared<ZWaveLock>(protocol, nodeId);
        case SmartHomeDeviceCategory::Sensor: return std::make_shared<ZWaveSensor>(protocol, nodeId);
        default: return nullptr;
    }
}

}  // namespace SmartHome
}  // namespace UltraCanvas
