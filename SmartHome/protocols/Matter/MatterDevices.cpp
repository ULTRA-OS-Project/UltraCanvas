// MatterDevices.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "MatterDevices.h"
#include "MatterProtocol.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace UltraCanvas {
namespace SmartHome {

namespace {

namespace T = MatterTlv;
namespace C = MatterCluster;
using Params = std::map<std::string, std::string>;

constexpr uint32_t kSmokeCoAlarm = 0x005C;
constexpr uint32_t kPressure = 0x0403;
constexpr uint32_t kPowerMeasurement = 0x0090;
constexpr uint32_t kEnergyMeasurement = 0x0091;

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

// A number from a reported value; false for null or another type.
bool Number(const T::Element& e, double& out) {
    switch (e.ElementType) {
        case T::Type::Signed: out = static_cast<double>(e.Int); return true;
        case T::Type::Unsigned: out = static_cast<double>(e.UInt); return true;
        case T::Type::Float:
        case T::Type::Double: out = e.Real; return true;
        case T::Type::Boolean: out = e.Boolean ? 1 : 0; return true;
        default: return false;
    }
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

// Everything ISmartHomeDevice asks of every device, answered from the
// device's last reports.
template <typename Interface>
class MatterDevice : public Interface {
public:
    MatterDevice(MatterProtocol& owner, std::string id) : protocol(owner), deviceId(std::move(id)) {}

    std::string GetDeviceId() const override { return deviceId; }
    std::string GetName() const override { return Info().Name; }
    void SetName(const std::string& name) override { protocol.SetUnitName(deviceId, name); }
    SmartHomeDeviceCategory GetCategory() const override { return Info().Category; }
    SmartHomeProtocolType GetProtocol() const override { return SmartHomeProtocolType::Matter; }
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

    // Attributes are reached through MatterProtocol::ReadAttribute and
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
    bool Poll() override { return protocol.Refresh(deviceId); }
    int GetPollInterval() const override { return 0; }   // the subscription reports changes
    SmartHomeSecurityLevel GetSecurityLevel() const override { return Info().Security; }

    bool IsBatteryPowered() const override { return protocol.BatteryPercent(deviceId) >= 0; }
    int GetBatteryLevel() const override { return protocol.BatteryPercent(deviceId); }
    bool IsLowBattery() const override {
        const int level = GetBatteryLevel();
        return level >= 0 && level < 15;
    }

protected:
    virtual std::vector<std::string> Commands() const = 0;

    SmartHomeDeviceInfo Info() const { return protocol.GetUnitInfo(deviceId); }
    bool Value(uint32_t cluster, uint32_t attribute, double& out) const {
        T::Element e;
        return protocol.GetValue(deviceId, cluster, attribute, e) && Number(e, out);
    }
    bool Has(uint32_t cluster) const { return protocol.HasCluster(deviceId, cluster); }
    bool Send(const std::string& command, const Params& params = {}) {
        return protocol.SendCommand(deviceId, command, params);
    }
    bool OnOffState() const {
        double v = 0;
        return Value(C::OnOff, 0, v) && v != 0;
    }

    MatterProtocol& protocol;
    const std::string deviceId;
};

// ===== LIGHT =====

class MatterLight : public MatterDevice<ISmartLight> {
public:
    using MatterDevice::MatterDevice;

    bool TurnOn() override { return Send("turnOn"); }
    bool TurnOff() override { return Send("turnOff"); }
    bool Toggle() override { return Send("toggle"); }
    bool IsOn() const override { return OnOffState(); }
    bool SetBrightness(uint8_t level) override {
        if (!SupportsDimming()) return level > 0 ? TurnOn() : TurnOff();
        return Send("setBrightness", {{"level", std::to_string(std::min<int>(level, 254))}});
    }
    uint8_t GetBrightness() const override {
        double level = 0;
        if (!Value(C::LevelControl, 0, level)) return IsOn() ? 255 : 0;
        return static_cast<uint8_t>(std::lround(std::min(level, 254.0) * 255.0 / 254.0));
    }
    bool SetColorTemperature(uint16_t kelvin) override {
        if (kelvin == 0) return false;
        return Send("setColorTemp", {{"colorTemp", std::to_string(kelvin)}});
    }
    uint16_t GetColorTemperature() const override {
        double mireds = 0;
        if (!Value(C::ColorControl, 7, mireds) || mireds <= 0) return 0;
        return static_cast<uint16_t>(std::lround(1000000.0 / mireds));
    }
    bool SetColorRGB(uint8_t r, uint8_t g, uint8_t b) override {
        return Send("setColor", {{"r", std::to_string(r)}, {"g", std::to_string(g)}, {"b", std::to_string(b)}});
    }
    void GetColorRGB(uint8_t& r, uint8_t& g, uint8_t& b) const override {
        double hue = 0, saturation = 0, mode = 0;
        if (Value(C::ColorControl, 8, mode) && mode == 2) {   // colour temperature: white
            r = g = b = 255;
            return;
        }
        Value(C::ColorControl, 0, hue);
        Value(C::ColorControl, 1, saturation);
        HsvToRgb(std::min(hue, 254.0) * 360.0 / 255.0, std::min(saturation, 254.0) / 254.0, 1.0, r, g, b);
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
        Value(C::ColorControl, 0, h);
        Value(C::ColorControl, 1, s);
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
        }
        bool ok = Send("setLight", params);
        if (ok && state.ColorTemp && SupportsColorTemperature() && !params.count("r"))
            ok = SetColorTemperature(state.ColorTemp);
        return ok;
    }
    // ColorCapabilities (0x400A): bit 0 hue and saturation, bit 4 colour
    // temperature. A device that has not reported it is taken at its cluster.
    bool SupportsColorTemperature() const override {
        if (!Has(C::ColorControl)) return false;
        double caps = 0;
        return !Value(C::ColorControl, 0x400A, caps) || (static_cast<uint32_t>(caps) & 0x10);
    }
    bool SupportsColor() const override {
        if (!Has(C::ColorControl)) return false;
        double caps = 0;
        return !Value(C::ColorControl, 0x400A, caps) || (static_cast<uint32_t>(caps) & 0x01);
    }
    bool SupportsDimming() const override { return Has(C::LevelControl); }

protected:
    std::vector<std::string> Commands() const override {
        std::vector<std::string> c = {"turnOn", "turnOff", "toggle", "setLight"};
        if (SupportsDimming()) c.push_back("setBrightness");
        if (SupportsColor()) c.push_back("setColor");
        if (SupportsColorTemperature()) c.push_back("setColorTemp");
        return c;
    }
};

// ===== SWITCH / PLUG =====

class MatterSwitch : public MatterDevice<ISmartSwitch> {
public:
    using MatterDevice::MatterDevice;

    bool TurnOn() override { return Send("turnOn"); }
    bool TurnOff() override { return Send("turnOff"); }
    bool Toggle() override { return Send("toggle"); }
    bool IsOn() const override { return OnOffState(); }
    bool SupportsPowerMonitoring() const override { return Has(kPowerMeasurement); }
    // Electrical Power Measurement reports milliwatts, millivolts and
    // milliamperes; Electrical Energy Measurement milliwatt-hours.
    float GetPower() const override { return Milli(0x0008); }
    float GetVoltage() const override { return Milli(0x0004); }
    float GetCurrent() const override { return Milli(0x0005); }
    float GetEnergyUsage() const override {
        T::Element e;
        if (!protocol.GetValue(deviceId, kEnergyMeasurement, 0x0001, e)) return 0.0f;
        const T::Element* energy = e.Find(0);
        double mWh = 0;
        if (!energy || !Number(*energy, mWh)) return 0.0f;
        return static_cast<float>(mWh / 1e6);   // kWh
    }

protected:
    std::vector<std::string> Commands() const override { return {"turnOn", "turnOff", "toggle"}; }

private:
    float Milli(uint32_t attribute) const {
        double v = 0;
        return Value(kPowerMeasurement, attribute, v) ? static_cast<float>(v / 1000.0) : 0.0f;
    }
};

// ===== COVER =====

class MatterBlind : public MatterDevice<ISmartBlind> {
public:
    using MatterDevice::MatterDevice;

    bool Open() override { return Send("open"); }
    bool Close() override { return Send("close"); }
    bool Stop() override { return Send("stop"); }
    bool SetPosition(uint8_t position) override {
        return Send("setPosition", {{"position", std::to_string(std::min<int>(position, 100))}});
    }
    uint8_t GetPosition() const override {
        // CurrentPositionLiftPercent100ths counts how far it is closed.
        double closed = 0;
        if (!Value(C::WindowCovering, 0x0E, closed)) return 0;
        return static_cast<uint8_t>(100 - std::lround(std::min(closed, 10000.0) / 100.0));
    }
    bool IsMoving() const override {
        double status = 0;
        return Value(C::WindowCovering, 0x0A, status) && status != 0;
    }
    bool HasReading(const std::string& attribute) const override {
        double v = 0;
        if (attribute == "position") return Value(C::WindowCovering, 0x0E, v);
        if (attribute == "tilt") return false;   // GetTilt is not read on Matter
        return true;
    }

protected:
    std::vector<std::string> Commands() const override { return {"open", "close", "stop", "setPosition"}; }
};

// ===== THERMOSTAT =====

class MatterThermostat : public MatterDevice<ISmartThermostat> {
public:
    using MatterDevice::MatterDevice;

    float GetCurrentTemperature() const override { return Centi(C::Thermostat, 0x00); }
    float GetTargetTemperature() const override {
        return Centi(C::Thermostat, GetMode() == "cool" ? 0x11 : 0x12);
    }
    bool SetTargetTemperature(float temperature) override {
        char text[32];
        std::snprintf(text, sizeof text, "%.2f", static_cast<double>(temperature));
        std::string value = text;
        std::replace(value.begin(), value.end(), ',', '.');
        return Send("setTargetTemp", {{"temperature", value}});
    }
    float GetHumidity() const override { return Centi(C::RelativeHumidityMeasurement, 0); }
    std::string GetMode() const override {
        double mode = 4;
        Value(C::Thermostat, 0x1C, mode);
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
        Value(C::Thermostat, 0x1B, sequence);
        if (sequence <= 1) return {"cool", "off"};
        if (sequence <= 3) return {"heat", "off"};
        return {"heat", "cool", "auto", "off"};
    }
    std::string GetFanMode() const override { return "auto"; }
    bool SetFanMode(const std::string&) override { return false; }
    bool IsRunning() const override {
        double running = 0;
        return Value(C::Thermostat, 0x29, running) && running != 0;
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
    // An attribute not read and not reported by the subscription yet (or
    // null: LocalTemperature is null while the sensor has no reading).
    bool HasReading(const std::string& attribute) const override {
        double v = 0;
        if (attribute == "temperature") return Value(C::Thermostat, 0x00, v);
        if (attribute == "target") return Value(C::Thermostat, GetMode() == "cool" ? 0x11 : 0x12, v);
        if (attribute == "humidity") return Value(C::RelativeHumidityMeasurement, 0, v);
        return true;
    }

protected:
    std::vector<std::string> Commands() const override { return {"setTargetTemp", "setMode"}; }

private:
    float Centi(uint32_t cluster, uint32_t attribute) const {
        double v = 0;
        return Value(cluster, attribute, v) ? static_cast<float>(v / 100.0) : 0.0f;
    }
};

// ===== LOCK =====

class MatterLock : public MatterDevice<ISmartLock> {
public:
    using MatterDevice::MatterDevice;

    bool Lock() override { return Send("lock"); }
    bool Unlock() override { return Send("unlock"); }
    // LockState: 0 not fully locked, 1 locked, 2 unlocked, 3 unlatched.
    bool IsLocked() const override {
        double state = 0;
        return Value(C::DoorLock, 0, state) && state == 1;
    }
    bool IsJammed() const override {
        double state = 1;
        return Value(C::DoorLock, 0, state) && state == 0;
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

class MatterSensor : public MatterDevice<ISmartSensor> {
public:
    using MatterDevice::MatterDevice;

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
            case SmartHomeSensorType::Temperature: return Value(C::TemperatureMeasurement, 0, v);
            case SmartHomeSensorType::Humidity: return Value(C::RelativeHumidityMeasurement, 0, v);
            case SmartHomeSensorType::Light: return Value(C::IlluminanceMeasurement, 0, v);
            case SmartHomeSensorType::Pressure: return Value(kPressure, 0, v);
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
        if (Has(C::OccupancySensing)) {
            Value(C::OccupancySensing, 0, v);
            return {SmartHomeSensorType::Motion, true, (static_cast<uint32_t>(v) & 1) ? 1.0 : 0.0, ""};
        }
        if (Has(kSmokeCoAlarm)) {
            double smoke = 0, co = 0;
            Value(kSmokeCoAlarm, 0x01, smoke);
            Value(kSmokeCoAlarm, 0x02, co);
            if (co != 0 && smoke == 0) return {SmartHomeSensorType::CarbonMonoxide, true, 1.0, ""};
            return {SmartHomeSensorType::Smoke, true, smoke != 0 ? 1.0 : 0.0, ""};
        }
        if (Has(C::BooleanState)) {
            Value(C::BooleanState, 0, v);
            // A contact sensor reports true while closed; a leak detector
            // true while wet.
            if (IsLeakDetector()) return {SmartHomeSensorType::Water, true, v, ""};
            return {SmartHomeSensorType::Contact, true, v != 0 ? 0.0 : 1.0, ""};
        }
        if (Has(C::TemperatureMeasurement)) {
            Value(C::TemperatureMeasurement, 0, v);
            return {SmartHomeSensorType::Temperature, false, v / 100.0, "°C"};
        }
        if (Has(C::RelativeHumidityMeasurement)) {
            Value(C::RelativeHumidityMeasurement, 0, v);
            return {SmartHomeSensorType::Humidity, false, v / 100.0, "%"};
        }
        if (Has(C::IlluminanceMeasurement)) {
            Value(C::IlluminanceMeasurement, 0, v);
            return {SmartHomeSensorType::Light, false, v <= 0 ? 0.0 : std::pow(10.0, (v - 1) / 10000.0), "lx"};
        }
        if (Has(kPressure)) {
            Value(kPressure, 0, v);   // tenths of a kilopascal: hectopascals
            return {SmartHomeSensorType::Pressure, false, v, "hPa"};
        }
        return {};
    }

    bool IsLeakDetector() const {
        const MatterNode node = protocol.GetMatterNode(deviceId);
        return std::find(node.DeviceTypes.begin(), node.DeviceTypes.end(), MatterDeviceType::WaterLeakDetector) !=
               node.DeviceTypes.end();
    }
};

}  // namespace

std::shared_ptr<ISmartHomeDevice> MakeMatterDevice(MatterProtocol& protocol, const std::string& deviceId,
                                                   SmartHomeDeviceCategory category) {
    switch (category) {
        case SmartHomeDeviceCategory::Light: return std::make_shared<MatterLight>(protocol, deviceId);
        case SmartHomeDeviceCategory::Switch:
        case SmartHomeDeviceCategory::Plug:
        case SmartHomeDeviceCategory::Fan: return std::make_shared<MatterSwitch>(protocol, deviceId);
        case SmartHomeDeviceCategory::Blind: return std::make_shared<MatterBlind>(protocol, deviceId);
        case SmartHomeDeviceCategory::Thermostat: return std::make_shared<MatterThermostat>(protocol, deviceId);
        case SmartHomeDeviceCategory::Lock: return std::make_shared<MatterLock>(protocol, deviceId);
        case SmartHomeDeviceCategory::Sensor: return std::make_shared<MatterSensor>(protocol, deviceId);
        default: return nullptr;
    }
}

}  // namespace SmartHome
}  // namespace UltraCanvas
