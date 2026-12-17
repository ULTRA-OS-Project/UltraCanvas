// KNXDevices.cpp
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "KNXDevices.h"
#include "KNXProtocol.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace UltraCanvas {
namespace SmartHome {

namespace {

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
    if (has("power")) caps = caps | DeviceCapability::Power;
    if (has("energy")) caps = caps | DeviceCapability::Energy;
    if (has("position")) caps = caps | DeviceCapability::Position;
    if (has("thermostat")) caps = caps | DeviceCapability::Mode;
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

void RgbToHsv(uint8_t r, uint8_t g, uint8_t b, double& hue, double& saturation, double& value) {
    const double rf = r / 255.0, gf = g / 255.0, bf = b / 255.0;
    const double high = std::max({rf, gf, bf}), low = std::min({rf, gf, bf}), d = high - low;
    value = high;
    saturation = high > 0 ? d / high : 0;
    if (d <= 0) hue = 0;
    else if (high == rf) hue = 60 * std::fmod((gf - bf) / d, 6.0);
    else if (high == gf) hue = 60 * ((bf - rf) / d + 2);
    else hue = 60 * ((rf - gf) / d + 4);
    if (hue < 0) hue += 360;
}

// Everything ISmartHomeDevice asks of every device, answered from what the
// bus last said on the device's addresses.
template <typename Interface>
class KNXDeviceBase : public Interface {
public:
    KNXDeviceBase(KNXProtocol& owner, std::string id) : protocol(owner), deviceId(std::move(id)) {}

    std::string GetDeviceId() const override { return deviceId; }
    std::string GetName() const override { return Info().Name; }
    void SetName(const std::string& name) override { protocol.SetDeviceName(deviceId, name); }
    SmartHomeDeviceCategory GetCategory() const override { return Info().Category; }
    SmartHomeProtocolType GetProtocol() const override { return SmartHomeProtocolType::KNX; }
    std::string GetManufacturer() const override { return Info().Manufacturer; }
    std::string GetModel() const override { return Info().Model; }
    std::string GetFirmwareVersion() const override { return std::string(); }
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

    // Group addresses are reached through KNXProtocol (GroupWrite and the
    // rest); the device keeps no attribute table.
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
    int GetPollInterval() const override { return 0;   /* the bus tells of every change */ }
    SmartHomeSecurityLevel GetSecurityLevel() const override { return SmartHomeSecurityLevel::Basic; }

protected:
    virtual std::vector<std::string> Commands() const = 0;

    SmartHomeDeviceInfo Info() const { return protocol.GetKNXDeviceInfo(deviceId); }
    bool Has(KNXRole role) const { return protocol.HasRole(deviceId, role); }
    bool Value(KNXRole role, double& out) const { return protocol.GetRoleValue(deviceId, role, out); }
    bool Send(const std::string& command, const Params& params = {}) {
        return protocol.SendCommand(deviceId, command, params);
    }
    bool SwitchedOn() const {
        double v = 0;
        if (Value(KNXRole::Switch, v)) return v != 0;
        if (Value(KNXRole::Brightness, v)) return v > 0;
        return false;
    }

    KNXProtocol& protocol;
    const std::string deviceId;
};

// ===== LIGHT =====

class KNXLight : public KNXDeviceBase<ISmartLight> {
public:
    using KNXDeviceBase::KNXDeviceBase;

    bool TurnOn() override { return Send("turnOn"); }
    bool TurnOff() override { return Send("turnOff"); }
    bool Toggle() override { return Send("toggle"); }
    bool IsOn() const override { return SwitchedOn(); }
    bool SetBrightness(uint8_t level) override {
        return Send("setBrightness", {{"level", std::to_string(static_cast<int>(level))}});
    }
    uint8_t GetBrightness() const override {
        double percent = 0;
        if (!Value(KNXRole::Brightness, percent)) return IsOn() ? 255 : 0;
        return static_cast<uint8_t>(std::lround(std::clamp(percent, 0.0, 100.0) * 255.0 / 100.0));
    }
    bool SetColorTemperature(uint16_t kelvin) override {
        return Send("setColorTemp", {{"kelvin", std::to_string(kelvin)}});
    }
    uint16_t GetColorTemperature() const override {
        double kelvin = 0;
        return Value(KNXRole::ColourTemp, kelvin) ? static_cast<uint16_t>(kelvin) : 0;
    }
    bool SetColorRGB(uint8_t r, uint8_t g, uint8_t b) override {
        return Send("setColor", {{"r", std::to_string(r)}, {"g", std::to_string(g)}, {"b", std::to_string(b)}});
    }
    void GetColorRGB(uint8_t& r, uint8_t& g, uint8_t& b) const override {
        double packed = 0;
        r = g = b = 0;
        if (!Value(KNXRole::Colour, packed)) return;
        const auto v = static_cast<uint32_t>(packed);
        r = static_cast<uint8_t>(v >> 16);
        g = static_cast<uint8_t>(v >> 8);
        b = static_cast<uint8_t>(v);
    }
    bool SetColorHSV(uint16_t hue, uint8_t saturation, uint8_t value) override {
        uint8_t r, g, b;
        HsvToRgb(std::fmod(hue, 360.0), std::min<int>(saturation, 100) / 100.0, std::min<int>(value, 100) / 100.0,
                 r, g, b);
        return SetColorRGB(r, g, b);
    }
    void GetColorHSV(uint16_t& hue, uint8_t& saturation, uint8_t& value) const override {
        uint8_t r, g, b;
        GetColorRGB(r, g, b);
        double h = 0, s = 0, v = 0;
        RgbToHsv(r, g, b, h, s, v);
        hue = static_cast<uint16_t>(std::lround(h)) % 360;
        saturation = static_cast<uint8_t>(std::lround(s * 100));
        value = static_cast<uint8_t>(std::lround(v * 100));
    }
    SmartHomeLightState GetLightState() const override {
        SmartHomeLightState state;
        state.On = IsOn();
        state.Brightness = GetBrightness();
        if (!state.On) state.Brightness = 0;
        state.ColorTemp = GetColorTemperature();
        GetColorRGB(state.Red, state.Green, state.Blue);
        uint8_t value = 0;
        GetColorHSV(state.Hue, state.Saturation, value);
        uint32_t caps = static_cast<uint32_t>(SmartHomeLightCapability::OnOff);
        if (SupportsDimming()) caps |= static_cast<uint32_t>(SmartHomeLightCapability::Brightness);
        if (SupportsColorTemperature()) caps |= static_cast<uint32_t>(SmartHomeLightCapability::ColorTemp);
        if (SupportsColor()) caps |= static_cast<uint32_t>(SmartHomeLightCapability::ColorRGB);
        state.Capabilities = caps;
        return state;
    }
    bool SetLightState(const SmartHomeLightState& state) override {
        return Send("setLight", {{"on", state.On ? "true" : "false"},
                                 {"brightness", std::to_string(state.Brightness)},
                                 {"colorTemp", std::to_string(state.ColorTemp)},
                                 {"r", std::to_string(state.Red)},
                                 {"g", std::to_string(state.Green)},
                                 {"b", std::to_string(state.Blue)}});
    }
    bool SupportsColorTemperature() const override { return Has(KNXRole::ColourTemp); }
    bool SupportsColor() const override { return Has(KNXRole::Colour); }
    bool SupportsDimming() const override { return Has(KNXRole::Brightness); }

protected:
    std::vector<std::string> Commands() const override {
        std::vector<std::string> c = {"turnOn", "turnOff", "toggle", "setLight"};
        if (SupportsDimming()) c.push_back("setBrightness");
        if (Has(KNXRole::Dimming)) c.push_back("dim");
        if (SupportsColor()) c.push_back("setColor");
        if (SupportsColorTemperature()) c.push_back("setColorTemp");
        return c;
    }
};

// ===== SWITCH, PLUG, FAN =====

class KNXSwitch : public KNXDeviceBase<ISmartSwitch> {
public:
    using KNXDeviceBase::KNXDeviceBase;

    bool TurnOn() override { return Send("turnOn"); }
    bool TurnOff() override { return Send("turnOff"); }
    bool Toggle() override { return Send("toggle"); }
    bool IsOn() const override { return SwitchedOn(); }
    bool SupportsPowerMonitoring() const override { return Has(KNXRole::Power) || Has(KNXRole::Energy); }
    float GetPower() const override {
        double v = 0;
        if (!Value(KNXRole::Power, v)) return 0.0f;
        int main = 0, sub = -1;
        // 9.024 is kilowatts, 14.056 watts.
        if (protocol.GetRoleDatapointType(deviceId, KNXRole::Power, main, sub) && main == 9) v *= 1000.0;
        return static_cast<float>(v);
    }
    float GetEnergyUsage() const override {
        double v = 0;
        if (!Value(KNXRole::Energy, v)) return 0.0f;
        int main = 0, sub = -1;
        // 13.010 is watt-hours, 13.013 kilowatt-hours.
        if (protocol.GetRoleDatapointType(deviceId, KNXRole::Energy, main, sub) && main == 13 && sub == 10) v /= 1000.0;
        return static_cast<float>(v);
    }

protected:
    std::vector<std::string> Commands() const override { return {"turnOn", "turnOff", "toggle"}; }
};

// ===== BLIND =====

class KNXBlind : public KNXDeviceBase<ISmartBlind> {
public:
    using KNXDeviceBase::KNXDeviceBase;

    bool Open() override { return Send("open"); }
    bool Close() override { return Send("close"); }
    bool Stop() override { return Send("stop"); }
    bool SetPosition(uint8_t position) override {
        return Send("setPosition", {{"position", std::to_string(std::min<int>(position, 100))}});
    }
    // KNX counts how far it is closed (0 open, 100 closed); the home how far
    // it is open. Without a position, the last direction it was sent.
    uint8_t GetPosition() const override {
        double closed = 0;
        if (Value(KNXRole::Position, closed))
            return static_cast<uint8_t>(100 - std::lround(std::clamp(closed, 0.0, 100.0)));
        double down = 0;
        if (Value(KNXRole::UpDown, down)) return down != 0 ? 0 : 100;
        return 0;
    }
    bool SupportsTilt() const override { return Has(KNXRole::Slat); }
    bool SetTilt(uint8_t angle) override {
        return Send("setTilt", {{"tilt", std::to_string(std::min<int>(angle, 100))}});
    }
    uint8_t GetTilt() const override {
        double closed = 0;
        if (!Value(KNXRole::Slat, closed)) return 0;
        return static_cast<uint8_t>(100 - std::lround(std::clamp(closed, 0.0, 100.0)));
    }
    // The bus says where it is, not whether it is on its way.
    bool IsMoving() const override { return false; }
    bool HasReading(const std::string& attribute) const override {
        double v = 0;
        if (attribute == "position") return Value(KNXRole::Position, v) || Value(KNXRole::UpDown, v);
        if (attribute == "tilt") return Value(KNXRole::Slat, v);
        return true;
    }

protected:
    std::vector<std::string> Commands() const override {
        std::vector<std::string> c = {"open", "close"};
        if (Has(KNXRole::StepStop)) c.push_back("stop");
        if (Has(KNXRole::Position)) c.push_back("setPosition");
        if (SupportsTilt()) c.push_back("setTilt");
        return c;
    }
};

// ===== THERMOSTAT =====

class KNXThermostat : public KNXDeviceBase<ISmartThermostat> {
public:
    using KNXDeviceBase::KNXDeviceBase;

    float GetCurrentTemperature() const override { return Number(KNXRole::Temperature); }
    float GetTargetTemperature() const override { return Number(KNXRole::Setpoint); }
    bool SetTargetTemperature(float temperature) override {
        char text[32];
        std::snprintf(text, sizeof text, "%.2f", static_cast<double>(temperature));
        std::string value = text;
        std::replace(value.begin(), value.end(), ',', '.');
        return Send("setTargetTemp", {{"temperature", value}});
    }
    float GetHumidity() const override { return Number(KNXRole::Humidity); }
    // DPT 20.102: 0 auto, 1 comfort, 2 standby, 3 economy, 4 building protection.
    std::string GetMode() const override {
        double mode = 1;
        if (!Value(KNXRole::HvacMode, mode)) return "heat";
        switch (static_cast<int>(mode)) {
            case 0: return "auto";
            case 2:
            case 3: return "eco";
            case 4: return "off";
            default: return "heat";
        }
    }
    bool SetMode(const std::string& mode) override { return Send("setMode", {{"mode", mode}}); }
    std::vector<std::string> GetSupportedModes() const override {
        if (!Has(KNXRole::HvacMode)) return {"heat"};
        return {"heat", "eco", "auto", "off"};
    }
    std::string GetFanMode() const override { return "auto"; }
    bool SetFanMode(const std::string&) override { return false; }
    bool IsRunning() const override {
        double output = 0;
        return Value(KNXRole::Heating, output) && output > 0;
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
    // A group object that has not been read or written since the gateway
    // came up has no value yet.
    bool HasReading(const std::string& attribute) const override {
        double v = 0;
        if (attribute == "temperature") return Value(KNXRole::Temperature, v);
        if (attribute == "target") return Value(KNXRole::Setpoint, v);
        if (attribute == "humidity") return Value(KNXRole::Humidity, v);
        return true;
    }

protected:
    std::vector<std::string> Commands() const override {
        std::vector<std::string> c;
        if (Has(KNXRole::Setpoint)) c.push_back("setTargetTemp");
        if (Has(KNXRole::HvacMode)) c.push_back("setMode");
        return c;
    }

private:
    float Number(KNXRole role) const {
        double v = 0;
        return Value(role, v) ? static_cast<float>(v) : 0.0f;
    }
};

// ===== SENSOR =====

class KNXSensor : public KNXDeviceBase<ISmartSensor> {
public:
    using KNXDeviceBase::KNXDeviceBase;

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
    // A measurement the sensor has not sent; an event sensor rests until it
    // fires.
    bool HasReading(const std::string& attribute) const override {
        if (attribute != "value" && attribute != "temperature" && attribute != "humidity") return true;
        const Choice choice = Primary();
        return choice.Binary || choice.Known;
    }

protected:
    std::vector<std::string> Commands() const override { return {}; }

private:
    struct Choice {
        SmartHomeSensorType Type = SmartHomeSensorType::Unknown;
        bool Binary = false;
        double Value = 0;
        std::string Unit;
        bool Known = false;   // the group object has a value
    };

    Choice Primary() const {
        double v = 0;
        int main = 0, sub = -1;
        if (Has(KNXRole::Presence)) {
            const bool known = Value(KNXRole::Presence, v);
            return {SmartHomeSensorType::Motion, true, v != 0 ? 1.0 : 0.0, "", known};
        }
        if (Has(KNXRole::Contact)) {
            // 1.019 says 1 for open; 1.009 says 0 for open.
            const bool known = Value(KNXRole::Contact, v);
            bool open = v != 0;
            if (known && protocol.GetRoleDatapointType(deviceId, KNXRole::Contact, main, sub) && main == 1 && sub == 9)
                open = v == 0;
            return {SmartHomeSensorType::Contact, true, (known && open) ? 1.0 : 0.0, "", known};
        }
        if (Has(KNXRole::Alarm)) {
            const bool known = Value(KNXRole::Alarm, v);
            const SmartHomeSensorType type = protocol.GetSensorType(deviceId);
            return {type == SmartHomeSensorType::Smoke || type == SmartHomeSensorType::Water ? type
                                                                                             : SmartHomeSensorType::Unknown,
                    true, v != 0 ? 1.0 : 0.0, "", known};
        }
        if (Has(KNXRole::Temperature)) {
            const bool known = Value(KNXRole::Temperature, v);
            return {SmartHomeSensorType::Temperature, false, v, "°C", known};
        }
        if (Has(KNXRole::Humidity)) {
            const bool known = Value(KNXRole::Humidity, v);
            return {SmartHomeSensorType::Humidity, false, v, "%", known};
        }
        if (Has(KNXRole::Illuminance)) {
            const bool known = Value(KNXRole::Illuminance, v);
            return {SmartHomeSensorType::Light, false, v, "lx", known};
        }
        if (Has(KNXRole::Pressure)) {
            const bool known = Value(KNXRole::Pressure, v);   // pascals: hectopascals, as weather is told
            return {SmartHomeSensorType::Pressure, false, v / 100.0, "hPa", known};
        }
        if (Has(KNXRole::AirQuality)) {
            const bool known = Value(KNXRole::AirQuality, v);
            return {SmartHomeSensorType::AirQuality, false, v, "ppm", known};
        }
        if (Has(KNXRole::Power)) {
            const bool known = Value(KNXRole::Power, v);
            if (protocol.GetRoleDatapointType(deviceId, KNXRole::Power, main, sub) && main == 9) v *= 1000.0;
            return {SmartHomeSensorType::Power, false, v, "W", known};
        }
        if (Has(KNXRole::Energy)) {
            const bool known = Value(KNXRole::Energy, v);
            if (protocol.GetRoleDatapointType(deviceId, KNXRole::Energy, main, sub) && main == 13 && sub == 10)
                v /= 1000.0;
            return {SmartHomeSensorType::Power, false, v, "kWh", known};
        }
        return {};
    }
};

}  // namespace

std::shared_ptr<ISmartHomeDevice> MakeKNXDevice(KNXProtocol& protocol, const std::string& deviceId,
                                                SmartHomeDeviceCategory category) {
    switch (category) {
        case SmartHomeDeviceCategory::Light: return std::make_shared<KNXLight>(protocol, deviceId);
        case SmartHomeDeviceCategory::Switch:
        case SmartHomeDeviceCategory::Plug:
        case SmartHomeDeviceCategory::Fan: return std::make_shared<KNXSwitch>(protocol, deviceId);
        case SmartHomeDeviceCategory::Blind: return std::make_shared<KNXBlind>(protocol, deviceId);
        case SmartHomeDeviceCategory::Thermostat: return std::make_shared<KNXThermostat>(protocol, deviceId);
        case SmartHomeDeviceCategory::Sensor: return std::make_shared<KNXSensor>(protocol, deviceId);
        default: return nullptr;
    }
}

}  // namespace SmartHome
}  // namespace UltraCanvas
