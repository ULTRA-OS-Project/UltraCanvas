// ZigbeeDevices.cpp
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "ZigbeeDevices.h"
#include "ZigbeeProtocol.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace UltraCanvas {
namespace SmartHome {

namespace {

namespace Clusters = ZigbeeClusters;
using Params = std::map<std::string, std::string>;

DeviceCapability CapabilitiesFrom(const SmartHomeDeviceInfo& info) {
    DeviceCapability caps = DeviceCapability::NoCapabilities;
    auto has = [&](const char* tag) {
        return std::find(info.Capabilities.begin(), info.Capabilities.end(), tag) != info.Capabilities.end();
    };
    if (has("switch")) caps = caps | DeviceCapability::OnOff;
    if (has("dimmer")) caps = caps | DeviceCapability::Brightness;
    if (has("colour")) caps = caps | DeviceCapability::ColorRGB;
    if (has("colourTemperature")) caps = caps | DeviceCapability::ColorTemp;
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
    if (has("fan")) caps = caps | DeviceCapability::Speed;
    return caps;
}

void HsvToRgb(double hueDegrees, double saturation, double value, uint8_t& r, uint8_t& g, uint8_t& b) {
    const double c = value * saturation;
    const double x = c * (1 - std::fabs(std::fmod(hueDegrees / 60.0, 2.0) - 1));
    const double m = value - c;
    double rf = 0, gf = 0, bf = 0;
    if (hueDegrees < 60) rf = c, gf = x;
    else if (hueDegrees < 120) rf = x, gf = c;
    else if (hueDegrees < 180) gf = c, bf = x;
    else if (hueDegrees < 240) gf = x, bf = c;
    else if (hueDegrees < 300) rf = x, bf = c;
    else rf = c, bf = x;
    r = static_cast<uint8_t>(std::lround((rf + m) * 255));
    g = static_cast<uint8_t>(std::lround((gf + m) * 255));
    b = static_cast<uint8_t>(std::lround((bf + m) * 255));
}

// Fan Control FanMode (0x0000).
std::string FanModeName(int mode) {
    switch (mode) {
        case 0: return "off";
        case 1: return "low";
        case 2: return "medium";
        case 3: return "high";
        case 4: return "on";
        case 6: return "smart";
        default: return "auto";
    }
}

// Everything ISmartHomeDevice asks of every device, answered from what the
// device last reported.
template <typename Interface>
class ZigbeeDevice : public Interface {
public:
    ZigbeeDevice(ZigbeeProtocol& owner, std::string id) : protocol(owner), deviceId(std::move(id)) {}

    std::string GetDeviceId() const override { return deviceId; }
    std::string GetName() const override { return Info().Name; }
    void SetName(const std::string& name) override { protocol.SetNodeName(deviceId, name); }
    SmartHomeDeviceCategory GetCategory() const override { return Info().Category; }
    SmartHomeProtocolType GetProtocol() const override { return SmartHomeProtocolType::Zigbee; }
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
        all.push_back("identify");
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

    // Attributes are reached through ZigbeeProtocol::ReadAttribute and
    // WriteAttribute, by cluster and attribute id; the device keeps no table.
    std::map<std::string, DeviceAttribute> GetAttributes() const override { return {}; }
    DeviceAttribute GetAttribute(const std::string&) const override { return {}; }
    bool SetAttribute(const std::string&, const std::any&) override { return false; }
    bool HasAttribute(const std::string&) const override { return false; }

    bool ExecuteCommand(const std::string& command, const Params& params) override {
        return protocol.SendCommand(deviceId, command, params);
    }
    bool SupportsCommand(const std::string& command) const override {
        const auto all = GetSupportedCommands();
        return std::find(all.begin(), all.end(), command) != all.end();
    }
    bool Poll() override { return protocol.RefreshDevice(deviceId); }
    int GetPollInterval() const override { return 0; }   // the device reports changes
    SmartHomeSecurityLevel GetSecurityLevel() const override { return Info().Security; }

    bool SupportsBind() const override { return true; }
    bool Bind(const std::string& targetDeviceId) override { return protocol.BindDevices(deviceId, targetDeviceId); }
    bool Unbind(const std::string& targetDeviceId) override {
        return protocol.UnbindDevices(deviceId, targetDeviceId);
    }
    std::vector<std::string> GetBoundDevices() const override { return protocol.GetBindings(deviceId); }

    bool IsBatteryPowered() const override { return protocol.BatteryPercent(deviceId) >= 0; }
    int GetBatteryLevel() const override { return protocol.BatteryPercent(deviceId); }
    bool IsLowBattery() const override {
        const int level = GetBatteryLevel();
        return level >= 0 && level < 15;
    }

protected:
    virtual std::vector<std::string> Commands() const = 0;

    SmartHomeDeviceInfo Info() const { return protocol.GetNodeInfo(deviceId); }
    bool Value(uint16_t cluster, uint16_t attribute, double& out) const {
        return protocol.GetAttributeNumber(deviceId, cluster, attribute, out);
    }
    bool Has(uint16_t cluster) const { return protocol.HasServerCluster(deviceId, cluster); }
    bool Send(const std::string& command, const Params& params = {}) {
        return protocol.SendCommand(deviceId, command, params);
    }
    bool OnOffState() const {
        double v = 0;
        return Value(Clusters::OnOff, 0, v) && v != 0;
    }
    // A measurement scaled by the multiplier and divisor attributes the
    // device gives for it (1 when it gives none).
    bool Scaled(uint16_t cluster, uint16_t attribute, uint16_t multiplier, uint16_t divisor, double& out) const {
        double raw = 0;
        if (!Value(cluster, attribute, raw)) return false;
        double mul = 1, div = 1;
        if (!Value(cluster, multiplier, mul) || mul == 0) mul = 1;
        if (!Value(cluster, divisor, div) || div == 0) div = 1;
        out = raw * mul / div;
        return true;
    }

    ZigbeeProtocol& protocol;
    const std::string deviceId;
};

// ===== LIGHT =====

class ZigbeeLight : public ZigbeeDevice<ISmartLight> {
public:
    using ZigbeeDevice::ZigbeeDevice;

    bool TurnOn() override { return Send("turnOn"); }
    bool TurnOff() override { return Send("turnOff"); }
    bool Toggle() override { return Send("toggle"); }
    bool IsOn() const override { return OnOffState(); }
    bool SetBrightness(uint8_t level) override {
        if (!SupportsDimming()) return level > 0 ? TurnOn() : TurnOff();
        // 0-255 here, 0-254 on the air.
        return Send("setBrightness", {{"level", std::to_string(std::lround(level * 254.0 / 255.0))}});
    }
    uint8_t GetBrightness() const override {
        double level = 0;
        if (!Value(Clusters::LevelControl, 0, level)) return IsOn() ? 255 : 0;
        return static_cast<uint8_t>(std::lround(std::min(level, 254.0) * 255.0 / 254.0));
    }
    bool SetColorTemperature(uint16_t kelvin) override {
        if (kelvin < 1000) return false;
        return Send("setColorTemp", {{"colorTemp", std::to_string(kelvin)}});
    }
    uint16_t GetColorTemperature() const override {
        double mireds = 0;
        if (!Value(Clusters::ColorControl, 0x0007, mireds) || mireds <= 0) return 0;
        return static_cast<uint16_t>(std::lround(1000000.0 / mireds));
    }
    bool SetColorRGB(uint8_t r, uint8_t g, uint8_t b) override {
        return Send("setColor", {{"r", std::to_string(r)}, {"g", std::to_string(g)}, {"b", std::to_string(b)}});
    }
    void GetColorRGB(uint8_t& r, uint8_t& g, uint8_t& b) const override {
        double hue = 0, saturation = 0, mode = 0;
        if (Value(Clusters::ColorControl, 0x0008, mode) && mode == 2) {   // colour temperature: white
            r = g = b = 255;
            return;
        }
        Value(Clusters::ColorControl, 0x0000, hue);
        Value(Clusters::ColorControl, 0x0001, saturation);
        HsvToRgb(std::min(hue, 254.0) * 360.0 / 254.0, std::min(saturation, 254.0) / 254.0, 1.0, r, g, b);
    }
    bool SetColorHSV(uint16_t hue, uint8_t saturation, uint8_t value) override {
        // Saturation 0-100, as in SmartHomeLightState.
        const long sat = std::lround(std::min<int>(saturation, 100) * 254.0 / 100.0);
        bool ok = Send("setColor", {{"hue", std::to_string(hue % 361)}, {"saturation", std::to_string(sat)}});
        if (ok && SupportsDimming()) ok = SetBrightness(value);
        return ok;
    }
    void GetColorHSV(uint16_t& hue, uint8_t& saturation, uint8_t& value) const override {
        double h = 0, s = 0;
        Value(Clusters::ColorControl, 0x0000, h);
        Value(Clusters::ColorControl, 0x0001, s);
        hue = static_cast<uint16_t>(std::lround(std::min(h, 254.0) * 360.0 / 254.0));
        saturation = static_cast<uint8_t>(std::lround(std::min(s, 254.0) * 100.0 / 254.0));
        value = GetBrightness();
    }
    SmartHomeLightState GetLightState() const override {
        SmartHomeLightState state;
        state.On = IsOn();
        state.Brightness = GetBrightness();
        state.Capabilities = static_cast<uint32_t>(SmartHomeLightCapability::OnOff);
        if (SupportsDimming()) state.Capabilities |= static_cast<uint32_t>(SmartHomeLightCapability::Brightness);
        if (SupportsColorTemperature()) {
            state.Capabilities |= static_cast<uint32_t>(SmartHomeLightCapability::ColorTemp);
            state.ColorTemp = GetColorTemperature();
        }
        if (SupportsColor()) {
            state.Capabilities |= static_cast<uint32_t>(SmartHomeLightCapability::ColorRGB) |
                                  static_cast<uint32_t>(SmartHomeLightCapability::ColorHSV);
            GetColorRGB(state.Red, state.Green, state.Blue);
            uint8_t value = 0;
            GetColorHSV(state.Hue, state.Saturation, value);
        }
        return state;
    }
    bool SetLightState(const SmartHomeLightState& state) override {
        if (!state.On) return TurnOff();
        Params params = {{"on", "true"}, {"brightness", std::to_string(state.Brightness)}};
        if (SupportsColor() && (state.Red || state.Green || state.Blue)) {
            params["r"] = std::to_string(state.Red);
            params["g"] = std::to_string(state.Green);
            params["b"] = std::to_string(state.Blue);
        } else if (state.ColorTemp && SupportsColorTemperature()) {
            params["colorTemp"] = std::to_string(state.ColorTemp);
        }
        return Send("setLight", params);
    }
    // ColorCapabilities (0x400A): bit 0 hue and saturation, bit 4 colour
    // temperature. A device that has not said is taken at its cluster.
    bool SupportsColorTemperature() const override {
        if (!Has(Clusters::ColorControl)) return false;
        double caps = 0;
        return !Value(Clusters::ColorControl, 0x400A, caps) || (static_cast<uint32_t>(caps) & 0x10);
    }
    bool SupportsColor() const override {
        if (!Has(Clusters::ColorControl)) return false;
        double caps = 0;
        return !Value(Clusters::ColorControl, 0x400A, caps) || (static_cast<uint32_t>(caps) & 0x01);
    }
    bool SupportsDimming() const override { return Has(Clusters::LevelControl); }

protected:
    std::vector<std::string> Commands() const override {
        std::vector<std::string> c = {"turnOn", "turnOff", "toggle", "setLight"};
        if (SupportsDimming()) c.push_back("setBrightness");
        if (SupportsColor()) c.push_back("setColor");
        if (SupportsColorTemperature()) c.push_back("setColorTemp");
        return c;
    }
};

// ===== SWITCH / PLUG / FAN =====

class ZigbeeSwitch : public ZigbeeDevice<ISmartSwitch> {
public:
    using ZigbeeDevice::ZigbeeDevice;

    bool TurnOn() override { return Send("turnOn"); }
    bool TurnOff() override { return Send("turnOff"); }
    bool Toggle() override { return Send("toggle"); }
    bool IsOn() const override {
        if (Has(Clusters::OnOff)) return OnOffState();
        double fan = 0;   // a fan without On/Off is on in any mode but off
        return Value(Clusters::FanControl, 0, fan) && fan != 0;
    }
    bool SupportsPowerMonitoring() const override {
        return Has(Clusters::ElectricalMeasurement) || Has(Clusters::Metering);
    }
    // Electrical Measurement: active power in watts, RMS voltage and
    // current, each with its multiplier and divisor. A plug with only a
    // meter gives its demand instead (kilowatts once scaled).
    float GetPower() const override {
        double watts = 0;
        if (Scaled(Clusters::ElectricalMeasurement, 0x050B, 0x0604, 0x0605, watts)) return static_cast<float>(watts);
        double kilowatts = 0;
        if (Scaled(Clusters::Metering, 0x0400, 0x0301, 0x0302, kilowatts)) return static_cast<float>(kilowatts * 1000);
        return 0.0f;
    }
    float GetVoltage() const override {
        double volts = 0;
        return Scaled(Clusters::ElectricalMeasurement, 0x0505, 0x0600, 0x0601, volts) ? static_cast<float>(volts) : 0.0f;
    }
    float GetCurrent() const override {
        double amps = 0;
        return Scaled(Clusters::ElectricalMeasurement, 0x0508, 0x0602, 0x0603, amps) ? static_cast<float>(amps) : 0.0f;
    }
    float GetEnergyUsage() const override {
        double kWh = 0;   // the summation, in kilowatt-hours once scaled
        return Scaled(Clusters::Metering, 0x0000, 0x0301, 0x0302, kWh) ? static_cast<float>(kWh) : 0.0f;
    }

protected:
    std::vector<std::string> Commands() const override {
        std::vector<std::string> c = {"turnOn", "turnOff", "toggle"};
        if (Has(Clusters::FanControl)) c.push_back("setFanMode");
        return c;
    }
};

// ===== COVER =====

class ZigbeeBlind : public ZigbeeDevice<ISmartBlind> {
public:
    using ZigbeeDevice::ZigbeeDevice;

    bool Open() override { return Send("open"); }
    bool Close() override { return Send("close"); }
    bool Stop() override { return Send("stop"); }
    bool SetPosition(uint8_t position) override {
        return Send("setPosition", {{"position", std::to_string(std::min<int>(position, 100))}});
    }
    // CurrentPositionLiftPercentage counts how far it is closed.
    uint8_t GetPosition() const override {
        double closed = 0;
        if (!Value(Clusters::WindowCovering, 0x0008, closed)) return 0;
        return static_cast<uint8_t>(100 - std::lround(std::min(closed, 100.0)));
    }
    bool SupportsTilt() const override {
        double tilt = 0;
        return Value(Clusters::WindowCovering, 0x0009, tilt);
    }
    bool SetTilt(uint8_t angle) override {
        return Send("setTilt", {{"tilt", std::to_string(std::min<int>(angle, 100))}});
    }
    uint8_t GetTilt() const override {
        double closed = 0;
        if (!Value(Clusters::WindowCovering, 0x0009, closed)) return 0;
        return static_cast<uint8_t>(100 - std::lround(std::min(closed, 100.0)));
    }
    // The cluster does not report motion in its mandatory attributes.
    bool IsMoving() const override { return false; }
    bool HasReading(const std::string& attribute) const override {
        double v = 0;
        if (attribute == "position") return Value(Clusters::WindowCovering, 0x0008, v);
        if (attribute == "tilt") return Value(Clusters::WindowCovering, 0x0009, v);
        return true;
    }

protected:
    std::vector<std::string> Commands() const override {
        std::vector<std::string> c = {"open", "close", "stop", "setPosition"};
        if (SupportsTilt()) c.push_back("setTilt");
        return c;
    }
};

// ===== THERMOSTAT =====

class ZigbeeThermostat : public ZigbeeDevice<ISmartThermostat> {
public:
    using ZigbeeDevice::ZigbeeDevice;

    float GetCurrentTemperature() const override { return Centi(Clusters::Thermostat, 0x0000); }
    float GetTargetTemperature() const override {
        return Centi(Clusters::Thermostat, GetMode() == "cool" ? 0x0011 : 0x0012);
    }
    bool SetTargetTemperature(float temperature) override {
        char text[32];
        std::snprintf(text, sizeof text, "%.2f", static_cast<double>(temperature));
        std::string value = text;
        std::replace(value.begin(), value.end(), ',', '.');
        return Send("setTargetTemp", {{"temperature", value}});
    }
    float GetHumidity() const override { return Centi(Clusters::RelativeHumidity, 0x0000); }
    std::string GetMode() const override {
        double mode = 4;
        Value(Clusters::Thermostat, 0x001C, mode);
        switch (static_cast<int>(mode)) {
            case 0: return "off";
            case 1: return "auto";
            case 3:
            case 6: return "cool";
            case 7: return "fan";
            case 8: return "dry";
            default: return "heat";
        }
    }
    bool SetMode(const std::string& mode) override { return Send("setMode", {{"mode", mode}}); }
    std::vector<std::string> GetSupportedModes() const override {
        // ControlSequenceOfOperation: 0-1 cooling only, 2-3 heating only,
        // 4-5 both.
        double sequence = 4;
        Value(Clusters::Thermostat, 0x001B, sequence);
        if (sequence <= 1) return {"cool", "off"};
        if (sequence <= 3) return {"heat", "off"};
        return {"heat", "cool", "auto", "off"};
    }
    std::string GetFanMode() const override {
        double mode = 5;
        if (!Value(Clusters::FanControl, 0x0000, mode)) return "auto";
        return FanModeName(static_cast<int>(mode));
    }
    bool SetFanMode(const std::string& mode) override {
        if (!Has(Clusters::FanControl)) return false;
        return Send("setFanMode", {{"mode", mode}});
    }
    bool IsRunning() const override {
        double running = 0;
        return Value(Clusters::Thermostat, 0x0029, running) && running != 0;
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
    // An attribute neither read in the interview nor reported since has no
    // value in the cache.
    bool HasReading(const std::string& attribute) const override {
        double v = 0;
        if (attribute == "temperature") return Value(Clusters::Thermostat, 0x0000, v);
        if (attribute == "target") return Value(Clusters::Thermostat, GetMode() == "cool" ? 0x0011 : 0x0012, v);
        if (attribute == "humidity") return Value(Clusters::RelativeHumidity, 0x0000, v);
        return true;
    }

protected:
    std::vector<std::string> Commands() const override {
        std::vector<std::string> c = {"setTargetTemp", "setMode"};
        if (Has(Clusters::FanControl)) c.push_back("setFanMode");
        return c;
    }

private:
    float Centi(uint16_t cluster, uint16_t attribute) const {
        double v = 0;
        return Value(cluster, attribute, v) ? static_cast<float>(v / 100.0) : 0.0f;
    }
};

// ===== LOCK =====

class ZigbeeLock : public ZigbeeDevice<ISmartLock> {
public:
    using ZigbeeDevice::ZigbeeDevice;

    bool Lock() override { return Send("lock"); }
    bool Unlock() override { return Send("unlock"); }
    // LockState: 0 not fully locked, 1 locked, 2 unlocked.
    bool IsLocked() const override {
        double state = 0;
        return Value(Clusters::DoorLock, 0, state) && state == 1;
    }
    bool IsJammed() const override {
        double state = 1;
        return Value(Clusters::DoorLock, 0, state) && state == 0;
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

class ZigbeeSensor : public ZigbeeDevice<ISmartSensor> {
public:
    using ZigbeeDevice::ZigbeeDevice;

    SmartHomeSensorType GetSensorType() const override { return Primary().Type; }
    SmartHomeSensorReading GetReading() const override {
        const Choice choice = Primary();
        SmartHomeSensorReading reading;
        reading.Type = choice.Type;
        reading.Unit = choice.Unit;
        reading.Timestamp = Info().LastSeen;
        reading.Value = static_cast<float>(choice.Value);
        reading.Triggered = choice.Binary && choice.Value != 0;
        return reading;
    }
    float GetValue() const override { return GetReading().Value; }
    std::string GetUnit() const override { return Primary().Unit; }
    bool IsTriggered() const override { return GetReading().Triggered; }
    // A measurement the sensor has not reported; an event sensor rests until
    // it fires.
    bool HasReading(const std::string& attribute) const override {
        if (attribute != "value" && attribute != "temperature" && attribute != "humidity") return true;
        double v = 0;
        switch (Primary().Type) {
            case SmartHomeSensorType::Temperature: return Value(Clusters::TemperatureMeasurement, 0, v);
            case SmartHomeSensorType::Humidity: return Value(Clusters::RelativeHumidity, 0, v);
            case SmartHomeSensorType::Light: return Value(Clusters::IlluminanceMeasurement, 0, v);
            case SmartHomeSensorType::Pressure: return Value(Clusters::PressureMeasurement, 0, v);
            default: return true;
        }
    }

protected:
    std::vector<std::string> Commands() const override { return {}; }

private:
    struct Choice {
        SmartHomeSensorType Type = SmartHomeSensorType::Unknown;
        bool Binary = false;
        double Value = 0;
        std::string Unit;
    };

    // An event (motion, a door, a leak, smoke) before a measurement, as a
    // multisensor is bought for its detector.
    Choice Primary() const {
        double v = 0;
        if (Has(Clusters::IASZone)) {
            double zoneType = -1, status = 0;
            Value(Clusters::IASZone, 0x0001, zoneType);
            Value(Clusters::IASZone, 0x0002, status);
            // ZoneStatus bit 0 (alarm 1) is the zone's own event; bit 1
            // (alarm 2) a second one some sensors have.
            const double alarm = (static_cast<uint32_t>(status) & 0x03) ? 1.0 : 0.0;
            switch (static_cast<int>(zoneType)) {
                case 0x000D: return {SmartHomeSensorType::Motion, true, alarm, ""};
                case 0x0015: return {SmartHomeSensorType::Contact, true, alarm, ""};
                case 0x002A: return {SmartHomeSensorType::Water, true, alarm, ""};
                case 0x0028: return {SmartHomeSensorType::Smoke, true, alarm, ""};
                case 0x002B: return {SmartHomeSensorType::CarbonMonoxide, true, alarm, ""};
                case 0x002D: return {SmartHomeSensorType::Vibration, true, alarm, ""};
                default: break;
            }
            if (!Has(Clusters::OccupancySensing) && !Has(Clusters::TemperatureMeasurement))
                return {SmartHomeSensorType::Unknown, true, alarm, ""};
        }
        if (Has(Clusters::OccupancySensing)) {
            Value(Clusters::OccupancySensing, 0, v);
            return {SmartHomeSensorType::Motion, true, (static_cast<uint32_t>(v) & 1) ? 1.0 : 0.0, ""};
        }
        if (Has(Clusters::TemperatureMeasurement)) {
            Value(Clusters::TemperatureMeasurement, 0, v);
            return {SmartHomeSensorType::Temperature, false, v / 100.0, "°C"};
        }
        if (Has(Clusters::RelativeHumidity)) {
            Value(Clusters::RelativeHumidity, 0, v);
            return {SmartHomeSensorType::Humidity, false, v / 100.0, "%"};
        }
        if (Has(Clusters::IlluminanceMeasurement)) {
            Value(Clusters::IlluminanceMeasurement, 0, v);
            return {SmartHomeSensorType::Light, false, v <= 0 ? 0.0 : std::pow(10.0, (v - 1) / 10000.0), "lx"};
        }
        if (Has(Clusters::PressureMeasurement)) {
            Value(Clusters::PressureMeasurement, 0, v);   // kilopascals × 10: hectopascals
            return {SmartHomeSensorType::Pressure, false, v, "hPa"};
        }
        return {};
    }
};

}  // namespace

std::shared_ptr<ISmartHomeDevice> MakeZigbeeDevice(ZigbeeProtocol& protocol, const std::string& deviceId,
                                                   SmartHomeDeviceCategory category) {
    switch (category) {
        case SmartHomeDeviceCategory::Light: return std::make_shared<ZigbeeLight>(protocol, deviceId);
        case SmartHomeDeviceCategory::Switch:
        case SmartHomeDeviceCategory::Plug:
        case SmartHomeDeviceCategory::Fan: return std::make_shared<ZigbeeSwitch>(protocol, deviceId);
        case SmartHomeDeviceCategory::Blind: return std::make_shared<ZigbeeBlind>(protocol, deviceId);
        case SmartHomeDeviceCategory::Thermostat: return std::make_shared<ZigbeeThermostat>(protocol, deviceId);
        case SmartHomeDeviceCategory::Lock: return std::make_shared<ZigbeeLock>(protocol, deviceId);
        case SmartHomeDeviceCategory::Sensor: return std::make_shared<ZigbeeSensor>(protocol, deviceId);
        default: return nullptr;
    }
}

}  // namespace SmartHome
}  // namespace UltraCanvas
