// protocols/ZWave/serialapi/ZWaveCommandClasses.cpp
// Version: 1.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "ZWaveCommandClasses.h"

#include <cctype>
#include <cmath>

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveCC {

// ===== Commands to a node =====

std::vector<uint8_t> BasicSet(uint8_t value) { return {Basic, 0x01, value}; }
std::vector<uint8_t> BasicGet() { return {Basic, 0x02}; }
std::vector<uint8_t> SwitchBinarySet(bool on) { return {SwitchBinary, 0x01, static_cast<uint8_t>(on ? 0xFF : 0x00)}; }
std::vector<uint8_t> SwitchBinaryGet() { return {SwitchBinary, 0x02}; }

std::vector<uint8_t> SwitchMultilevelSet(uint8_t level) {
    if (level > 99 && level != 0xFF) level = 99;
    return {SwitchMultilevel, 0x01, level};
}
std::vector<uint8_t> SwitchMultilevelGet() { return {SwitchMultilevel, 0x02}; }
std::vector<uint8_t> SwitchMultilevelStopChange() { return {SwitchMultilevel, 0x05}; }

std::vector<uint8_t> SwitchColorSet(uint8_t red, uint8_t green, uint8_t blue, uint8_t warmWhite) {
    return {SwitchColor, 0x05, 4, 0x00, warmWhite, 0x02, red, 0x03, green, 0x04, blue};
}

std::vector<uint8_t> SensorBinaryGet() { return {SensorBinary, 0x02}; }
std::vector<uint8_t> SensorMultilevelGet() { return {SensorMultilevel, 0x04}; }
std::vector<uint8_t> MeterGet(uint8_t scale) { return {Meter, 0x01, static_cast<uint8_t>((scale & 0x07) << 3)}; }
std::vector<uint8_t> BatteryGet() { return {Battery, 0x02}; }
std::vector<uint8_t> DoorLockSet(bool locked) { return {DoorLock, 0x01, static_cast<uint8_t>(locked ? 0xFF : 0x00)}; }
std::vector<uint8_t> DoorLockGet() { return {DoorLock, 0x02}; }

std::vector<uint8_t> ThermostatSetpointSet(uint8_t type, float celsius) {
    // One decimal (precision 1), Celsius (scale 0), two bytes.
    const long tenths = std::lround(static_cast<double>(celsius) * 10.0);
    const auto raw = static_cast<uint16_t>(static_cast<int16_t>(tenths));
    return {ThermostatSetpoint, 0x01, static_cast<uint8_t>(type & 0x0F),
            static_cast<uint8_t>((1 << 5) | (0 << 3) | 2),
            static_cast<uint8_t>(raw >> 8), static_cast<uint8_t>(raw & 0xFF)};
}
std::vector<uint8_t> ThermostatSetpointGet(uint8_t type) {
    return {ThermostatSetpoint, 0x02, static_cast<uint8_t>(type & 0x0F)};
}
std::vector<uint8_t> ThermostatModeSet(uint8_t mode) { return {ThermostatMode, 0x01, static_cast<uint8_t>(mode & 0x1F)}; }
std::vector<uint8_t> ThermostatModeGet() { return {ThermostatMode, 0x02}; }
std::vector<uint8_t> ThermostatModeSupportedGet() { return {ThermostatMode, 0x04}; }
std::vector<uint8_t> ThermostatFanModeSet(uint8_t mode, bool off) {
    return {ThermostatFanMode, 0x01, static_cast<uint8_t>((off ? 0x80 : 0x00) | (mode & 0x0F))};
}
std::vector<uint8_t> ThermostatFanModeGet() { return {ThermostatFanMode, 0x02}; }
std::vector<uint8_t> ThermostatFanModeSupportedGet() { return {ThermostatFanMode, 0x04}; }
std::vector<uint8_t> ThermostatFanStateGet() { return {ThermostatFanState, 0x02}; }

std::vector<uint8_t> ConfigurationSet(uint8_t parameter, int32_t value, uint8_t size) {
    if (size != 1 && size != 2 && size != 4) size = 4;
    std::vector<uint8_t> cmd{Configuration, 0x04, parameter, size};
    const auto raw = static_cast<uint32_t>(value);
    for (int i = size - 1; i >= 0; --i) cmd.push_back(static_cast<uint8_t>(raw >> (8 * i)));
    return cmd;
}
std::vector<uint8_t> ConfigurationGet(uint8_t parameter) { return {Configuration, 0x05, parameter}; }
std::vector<uint8_t> ConfigurationPropertiesGet(uint16_t parameter) {
    return {Configuration, 0x0E, static_cast<uint8_t>(parameter >> 8), static_cast<uint8_t>(parameter)};
}
std::vector<uint8_t> ConfigurationNameGet(uint16_t parameter) {
    return {Configuration, 0x0A, static_cast<uint8_t>(parameter >> 8), static_cast<uint8_t>(parameter)};
}
std::vector<uint8_t> ConfigurationInfoGet(uint16_t parameter) {
    return {Configuration, 0x0C, static_cast<uint8_t>(parameter >> 8), static_cast<uint8_t>(parameter)};
}
std::vector<uint8_t> AssociationSet(uint8_t group, uint8_t nodeId) { return {Association, 0x01, group, nodeId}; }
std::vector<uint8_t> AssociationRemove(uint8_t group, uint8_t nodeId) { return {Association, 0x04, group, nodeId}; }
std::vector<uint8_t> AssociationGet(uint8_t group) { return {Association, 0x02, group}; }
std::vector<uint8_t> AssociationGroupingsGet() { return {Association, 0x05}; }

std::vector<uint8_t> WakeUpIntervalSet(uint32_t seconds, uint8_t nodeId) {
    if (seconds > 0xFFFFFF) seconds = 0xFFFFFF;
    return {WakeUp, 0x04, static_cast<uint8_t>(seconds >> 16), static_cast<uint8_t>(seconds >> 8),
            static_cast<uint8_t>(seconds), nodeId};
}
std::vector<uint8_t> WakeUpIntervalGet() { return {WakeUp, 0x05}; }
std::vector<uint8_t> WakeUpNoMoreInformation() { return {WakeUp, 0x08}; }
std::vector<uint8_t> ManufacturerSpecificGet() { return {ManufacturerSpecific, 0x04}; }
std::vector<uint8_t> NoOperationFrame() { return {NoOperation}; }
std::vector<uint8_t> SupervisionReport(uint8_t sessionId) {
    // No more reports to follow, status SUCCESS, no duration.
    return {Supervision, 0x02, static_cast<uint8_t>(sessionId & 0x3F), 0xFF, 0x00};
}

// ===== Thermostat modes =====

namespace {
// Names are matched whatever their case: "autoChangeover", "AutoChangeover".
bool SameName(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
    }
    return i == a.size() && b[i] == '\0';
}

const char* const kModeNames[] = {
    "off", "heat", "cool", "auto", "auxiliary", "resume", "fan", "furnace",
    "dry", "moist", "autoChangeover", "energyHeat", "energyCool", "away", "", "fullPower",
};
}  // namespace

int ThermostatModeFromName(const std::string& name) {
    if (name.empty()) return -1;
    for (int i = 0; i < 16; ++i) {
        if (kModeNames[i][0] != '\0' && SameName(name, kModeNames[i])) return i;
    }
    return -1;
}

std::string ThermostatModeName(uint8_t mode) {
    if (mode < 16 && kModeNames[mode][0] != '\0') return kModeNames[mode];
    return "mode" + std::to_string(mode);
}

// ===== Fan modes and states =====

namespace {
const char* const kFanModeNames[] = {
    "auto", "low", "autoHigh", "high", "autoMedium", "medium", "circulation",
    "humidityCirculation", "leftRight", "upDown", "quiet", "externalCirculation",
};
const char* const kFanStateNames[] = {
    "idle", "running", "runningHigh", "runningMedium", "circulation",
    "humidityCirculation", "rightLeftCirculation", "upDownCirculation", "quietCirculation",
};
}  // namespace

int ThermostatFanModeFromName(const std::string& name) {
    if (SameName(name, "autoLow")) return 0;
    if (SameName(name, "on")) return 1;
    for (int i = 0; i < 12; ++i) {
        if (SameName(name, kFanModeNames[i])) return i;
    }
    return -1;
}

std::string ThermostatFanModeName(uint8_t mode) {
    if (mode < 12) return kFanModeNames[mode];
    return "fanMode" + std::to_string(mode);
}

std::string ThermostatFanStateName(uint8_t state) {
    if (state < 9) return kFanStateNames[state];
    return "fanState" + std::to_string(state);
}

// ===== Unwrapping =====

uint16_t Crc16(const uint8_t* bytes, size_t count) {
    uint16_t crc = 0x1D0F;
    for (size_t i = 0; i < count; ++i) {
        crc ^= static_cast<uint16_t>(bytes[i]) << 8;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000) ? static_cast<uint16_t>((crc << 1) ^ 0x1021) : static_cast<uint16_t>(crc << 1);
        }
    }
    return crc;
}

namespace {

void UnwrapInto(const std::vector<uint8_t>& cmd, Unwrapped context, std::vector<Unwrapped>& out, int depth) {
    // Nesting deeper than any real device sends is a malformed frame.
    if (cmd.empty() || depth > 4) return;
    const size_t n = cmd.size();
    if (cmd[0] == Supervision && n >= 4 && cmd[1] == 0x01) {
        const size_t length = cmd[3];
        if (4 + length > n) return;
        context.Supervised = true;
        context.SessionId = cmd[2] & 0x3F;
        UnwrapInto(std::vector<uint8_t>(cmd.begin() + 4, cmd.begin() + 4 + length), context, out, depth + 1);
        return;
    }
    if (cmd[0] == MultiChannel && n >= 5 && cmd[1] == 0x0D) {
        context.Endpoint = cmd[2] & 0x7F;
        UnwrapInto(std::vector<uint8_t>(cmd.begin() + 4, cmd.end()), context, out, depth + 1);
        return;
    }
    if (cmd[0] == CRC16Encapsulation && n >= 5 && cmd[1] == 0x01) {
        const uint16_t expected = static_cast<uint16_t>((cmd[n - 2] << 8) | cmd[n - 1]);
        if (Crc16(cmd.data(), n - 2) != expected) return;
        UnwrapInto(std::vector<uint8_t>(cmd.begin() + 2, cmd.end() - 2), context, out, depth + 1);
        return;
    }
    if (cmd[0] == MultiCmd && n >= 3 && cmd[1] == 0x01) {
        size_t at = 3;
        for (int i = 0; i < cmd[2] && at < n; ++i) {
            const size_t length = cmd[at];
            if (at + 1 + length > n) return;
            UnwrapInto(std::vector<uint8_t>(cmd.begin() + at + 1, cmd.begin() + at + 1 + length), context, out,
                       depth + 1);
            at += 1 + length;
        }
        return;
    }
    context.Command = cmd;
    out.push_back(std::move(context));
}

double CelsiusFrom(double value, int scale) {
    // Scale 1 is Fahrenheit for both temperature sensors and setpoints.
    return scale == 1 ? (value - 32.0) * 5.0 / 9.0 : value;
}

// A supported-modes bitmask from byte `from` on: bit 0 of the first byte is
// mode 0. Modes above `highest` are not ones the command class can set.
std::vector<uint8_t> Bitmask(const std::vector<uint8_t>& c, size_t from, int highest) {
    std::vector<uint8_t> modes;
    for (size_t i = from; i < c.size(); ++i) {
        for (int bit = 0; bit < 8; ++bit) {
            const int mode = static_cast<int>(i - from) * 8 + bit;
            if (mode <= highest && (c[i] & (1 << bit))) modes.push_back(static_cast<uint8_t>(mode));
        }
    }
    return modes;
}

// `size` big-endian bytes, signed (format 0) or not (the other formats).
int64_t ReadNumber(const uint8_t* bytes, size_t size, bool isSigned) {
    int64_t raw = 0;
    for (size_t i = 0; i < size; ++i) raw = (raw << 8) | bytes[i];
    const int64_t signBit = int64_t{1} << (size * 8 - 1);
    if (isSigned && (raw & signBit)) raw -= signBit << 1;
    return raw;
}

// CONFIGURATION_PROPERTIES_REPORT: the parameter (2 bytes); a byte with the
// format (bits 5-3) and the size (bits 2-0), version 4 adding read-only
// (bit 6); min, max and default at that size (none when the size is 0, "no
// such parameter"); the next parameter (2 bytes); version 4 a byte whose
// bit 0 marks an advanced parameter.
bool ParseConfigProperties(const std::vector<uint8_t>& c, Report& r) {
    const size_t n = c.size();
    if (n < 5) return false;
    const uint8_t size = c[4] & 0x07;
    if (size != 0 && size != 1 && size != 2 && size != 4) return false;
    if (n < 5u + 3u * size + 2u) return false;
    r.What = Report::Kind::ConfigProperties;
    r.ParameterNumber = static_cast<uint16_t>((c[2] << 8) | c[3]);
    r.Size = size;
    r.Format = (c[4] >> 3) & 0x07;
    r.ReadOnly = (c[4] & 0x40) != 0;
    const bool isSigned = r.Format == 0;
    if (size > 0) {
        r.MinValue = ReadNumber(c.data() + 5, size, isSigned);
        r.MaxValue = ReadNumber(c.data() + 5 + size, size, isSigned);
        r.DefaultValue = ReadNumber(c.data() + 5 + 2 * size, size, isSigned);
    }
    const size_t next = 5u + 3u * size;
    r.NextParameter = static_cast<uint16_t>((c[next] << 8) | c[next + 1]);
    if (n > next + 2) r.Advanced = (c[next + 2] & 0x01) != 0;
    return true;
}

}  // namespace

std::vector<Unwrapped> Unwrap(const std::vector<uint8_t>& command) {
    std::vector<Unwrapped> out;
    UnwrapInto(command, Unwrapped{}, out, 0);
    return out;
}

// ===== Reports =====

bool ReadValue(const uint8_t* bytes, size_t count, double& value, int& scale, size_t& used) {
    if (count < 1) return false;
    const int precision = bytes[0] >> 5;
    scale = (bytes[0] >> 3) & 0x03;
    const size_t size = bytes[0] & 0x07;
    if ((size != 1 && size != 2 && size != 4) || count < 1 + size) return false;
    int64_t raw = 0;
    for (size_t i = 0; i < size; ++i) raw = (raw << 8) | bytes[1 + i];
    // Two's complement at the field's own width.
    const int64_t signBit = int64_t{1} << (size * 8 - 1);
    if (raw & signBit) raw -= signBit << 1;
    value = static_cast<double>(raw) / std::pow(10.0, precision);
    used = 1 + size;
    return true;
}

bool ParseReport(const std::vector<uint8_t>& c, Report& r) {
    r = Report{};
    const size_t n = c.size();
    if (n < 2) return false;
    const uint8_t cc = c[0];
    const uint8_t cmd = c[1];

    switch (cc) {
        case Basic:
            // Set as well as Report: plenty of sensors announce themselves by
            // sending Basic Set to their lifeline.
            if ((cmd == 0x03 || cmd == 0x01) && n >= 3) {
                if (c[2] == 0xFE) return false;
                r.What = Report::Kind::Level;
                r.Level = c[2] == 0xFF ? 99 : c[2];
                r.On = c[2] != 0;
                return true;
            }
            return false;

        case SwitchBinary:
            if (cmd == 0x03 && n >= 3 && c[2] != 0xFE) {
                r.What = Report::Kind::Switch;
                r.On = c[2] != 0;
                return true;
            }
            return false;

        case SwitchMultilevel:
            if (cmd == 0x03 && n >= 3 && c[2] != 0xFE) {
                r.What = Report::Kind::Level;
                r.Level = c[2] == 0xFF ? 99 : (c[2] > 99 ? 99 : c[2]);
                r.On = r.Level > 0;
                return true;
            }
            return false;

        case SensorBinary:
            if (cmd == 0x03 && n >= 3) {
                r.What = Report::Kind::SensorBinary;
                r.Triggered = c[2] != 0;
                r.SensorType = n >= 4 ? c[3] : 0;
                return true;
            }
            return false;

        case SensorMultilevel: {
            if (cmd != 0x05 || n < 4) return false;
            size_t used = 0;
            if (!ReadValue(c.data() + 3, n - 3, r.Value, r.Scale, used)) return false;
            r.What = Report::Kind::Sensor;
            r.SensorType = c[2];
            if (r.SensorType == 0x01) { r.Value = CelsiusFrom(r.Value, r.Scale); r.Scale = 0; }
            return true;
        }

        case Meter: {
            if (cmd != 0x02 || n < 5) return false;
            int scale = 0;
            size_t used = 0;
            if (!ReadValue(c.data() + 3, n - 3, r.Value, scale, used)) return false;
            r.What = Report::Kind::Meter;
            r.MeterType = c[2] & 0x1F;
            // Version 3 keeps the scale's third bit at the top of the first byte.
            r.Scale = scale | (((c[2] >> 7) & 0x01) << 2);
            return true;
        }

        case Battery:
            if (cmd == 0x03 && n >= 3) {
                r.What = Report::Kind::Battery;
                r.LowBattery = c[2] == 0xFF;
                r.Battery = r.LowBattery ? 0 : (c[2] > 100 ? 100 : c[2]);
                return true;
            }
            return false;

        case DoorLock:
            if (cmd == 0x03 && n >= 3 && c[2] != 0xFE) {
                r.What = Report::Kind::Lock;
                r.Locked = c[2] == 0xFF;
                return true;
            }
            return false;

        case ThermostatSetpoint: {
            if (cmd != 0x03 || n < 4) return false;
            size_t used = 0;
            if (!ReadValue(c.data() + 3, n - 3, r.Value, r.Scale, used)) return false;
            r.What = Report::Kind::Setpoint;
            r.SensorType = c[2] & 0x0F;
            r.Value = CelsiusFrom(r.Value, r.Scale);
            r.Scale = 0;
            return true;
        }

        case ThermostatMode:
            if (cmd == 0x03 && n >= 3) {
                r.What = Report::Kind::ThermostatMode;
                r.Mode = c[2] & 0x1F;
                return true;
            }
            if (cmd == 0x05) {
                r.What = Report::Kind::ModesSupported;
                r.Modes = Bitmask(c, 2, 0x1F);
                return true;
            }
            return false;

        case ThermostatFanMode:
            if (cmd == 0x03 && n >= 3) {
                r.What = Report::Kind::FanMode;
                r.Mode = c[2] & 0x0F;
                r.Off = (c[2] & 0x80) != 0;   // version 2 and later
                return true;
            }
            if (cmd == 0x05) {
                r.What = Report::Kind::ModesSupported;
                r.Modes = Bitmask(c, 2, 0x0F);
                return true;
            }
            return false;

        case ThermostatFanState:
            if (cmd == 0x03 && n >= 3) {
                r.What = Report::Kind::FanState;
                r.Mode = c[2] & 0x0F;
                return true;
            }
            return false;

        case ThermostatOperatingState:
            if (cmd == 0x03 && n >= 3) {
                r.What = Report::Kind::ThermostatRunning;
                r.On = (c[2] & 0x0F) != 0;
                return true;
            }
            return false;

        case Notification:
            if (cmd != 0x05 || n < 4) return false;
            r.What = Report::Kind::Notification;
            if (n >= 8) {
                // Version 2 and later: status, type and event.
                r.NotificationType = c[6];
                r.NotificationEvent = c[7];
                r.Triggered = c[7] != 0x00;
                // Idle carries the event it ends as its parameter.
                if (c[7] == 0x00 && n >= 10 && (c[8] & 0x1F) >= 1) r.NotificationEvent = c[9];
                // Access control: a door or window closing is the all-clear.
                if (r.NotificationType == 0x06 && c[7] == 0x17) r.Triggered = false;
            } else {
                // Version 1: a manufacturer's own alarm type and level.
                r.Parameter = c[2];
                r.Triggered = c[3] != 0x00;
            }
            return true;

        case ManufacturerSpecific:
            if (cmd == 0x05 && n >= 8) {
                r.What = Report::Kind::Manufacturer;
                r.Manufacturer = static_cast<uint16_t>((c[2] << 8) | c[3]);
                r.ProductType = static_cast<uint16_t>((c[4] << 8) | c[5]);
                r.ProductId = static_cast<uint16_t>((c[6] << 8) | c[7]);
                return true;
            }
            return false;

        case WakeUp:
            if (cmd == 0x07) {
                r.What = Report::Kind::WakeUpNotification;
                return true;
            }
            if (cmd == 0x06 && n >= 6) {
                r.What = Report::Kind::WakeUpInterval;
                r.Interval = (static_cast<uint32_t>(c[2]) << 16) | (static_cast<uint32_t>(c[3]) << 8) | c[4];
                r.TargetNode = c[5];
                return true;
            }
            return false;

        case Configuration: {
            if (cmd == 0x0F) return ParseConfigProperties(c, r);
            if ((cmd == 0x0B || cmd == 0x0D) && n >= 5) {
                r.What = cmd == 0x0B ? Report::Kind::ConfigName : Report::Kind::ConfigInfo;
                r.ParameterNumber = static_cast<uint16_t>((c[2] << 8) | c[3]);
                r.ReportsToFollow = c[4];
                r.Text.assign(c.begin() + 5, c.end());
                return true;
            }
            if (cmd != 0x06 || n < 5) return false;
            const uint8_t size = c[3] & 0x07;
            if ((size != 1 && size != 2 && size != 4) || n < 4u + size) return false;
            int64_t raw = 0;
            for (size_t i = 0; i < size; ++i) raw = (raw << 8) | c[4 + i];
            const int64_t signBit = int64_t{1} << (size * 8 - 1);
            if (raw & signBit) raw -= signBit << 1;
            r.What = Report::Kind::Configuration;
            r.Parameter = c[2];
            r.Size = size;
            r.ConfigValue = static_cast<int32_t>(raw);
            return true;
        }

        case CentralScene:
            if (cmd == 0x03 && n >= 5) {
                r.What = Report::Kind::CentralScene;
                r.KeyAttributes = c[3] & 0x07;
                r.SceneNumber = c[4];
                return true;
            }
            return false;

        case Association:
            if (cmd == 0x03 && n >= 5) {
                r.What = Report::Kind::Association;
                r.Group = c[2];
                r.MaxNodes = c[3];
                r.Nodes.assign(c.begin() + 5, c.end());
                return true;
            }
            if (cmd == 0x06 && n >= 3) {
                r.What = Report::Kind::Groupings;
                r.Group = c[2];
                return true;
            }
            return false;

        default:
            return false;
    }
}

// ===== Names and units =====

std::string SensorName(int type) {
    switch (type) {
        case 0x01: return "Temperature";
        case 0x02: return "General";
        case 0x03: return "Luminance";
        case 0x04: return "Power";
        case 0x05: return "Relative Humidity";
        case 0x08: return "Atmospheric Pressure";
        case 0x09: return "Barometric Pressure";
        case 0x0B: return "Dew Point";
        case 0x0F: return "Voltage";
        case 0x10: return "Current";
        case 0x11: return "CO2";
        case 0x1B: return "Ultraviolet";
        default: return "Sensor " + std::to_string(type);
    }
}

std::string SensorUnit(int type, int scale) {
    switch (type) {
        case 0x01: case 0x0B: return scale == 1 ? "°F" : "°C";
        case 0x03: return scale == 1 ? "lx" : "%";
        case 0x04: return scale == 1 ? "BTU/h" : "W";
        case 0x05: return scale == 1 ? "g/m³" : "%";
        case 0x08: case 0x09: return scale == 1 ? "inHg" : "kPa";
        case 0x0F: return scale == 1 ? "mV" : "V";
        case 0x10: return scale == 1 ? "mA" : "A";
        case 0x11: return "ppm";
        default: return "";
    }
}

std::string MeterName(int type, int scale) {
    if (type == 0x01) {
        switch (scale) {
            case 0: return "Energy";
            case 1: return "Apparent Energy";
            case 2: return "Power";
            case 3: return "Pulses";
            case 4: return "Voltage";
            case 5: return "Current";
            case 6: return "Power Factor";
            default: break;
        }
    }
    if (type == 0x02) return "Gas";
    if (type == 0x03) return "Water";
    return "Meter " + std::to_string(type) + "." + std::to_string(scale);
}

std::string MeterUnit(int type, int scale) {
    if (type == 0x01) {
        switch (scale) {
            case 0: return "kWh";
            case 1: return "kVAh";
            case 2: return "W";
            case 4: return "V";
            case 5: return "A";
            default: return "";
        }
    }
    if (type == 0x02 || type == 0x03) return scale == 1 ? "ft³" : "m³";
    return "";
}

}  // namespace ZWaveCC
}  // namespace SmartHome
}  // namespace UltraCanvas
