// protocols/ZWave/serialapi/ZWaveCommandClasses.h
// The application layer of Z-Wave: the command-class messages a controller
// sends to a node inside SEND_DATA, and the reports a node sends back inside
// APPLICATION_COMMAND_HANDLER (Silicon Labs SDS13781, "Z-Wave Application
// Command Class Specification").
//
// Pure functions from values to bytes and back, so they are tested without a
// network. Only the command classes SmartHome Center can show are here:
// switches, dimmers, covers, colour, sensors, meters, notifications, battery,
// thermostats, door locks, and the housekeeping a node needs (association,
// wake-up, configuration, manufacturer, supervision).
//
// Not here: Security S0 and S2, which security/ encrypts and decrypts.
// Unwrap() passes an encrypted frame through and ParseReport() ignores it;
// the protocol decrypts it first.
//
// Version: 1.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveCC {

// Command class numbers (the same values as ZWaveCommandClass in ZWaveProtocol.h).
enum : uint8_t {
    NoOperation = 0x00,
    Basic = 0x20,
    SwitchBinary = 0x25,
    SwitchMultilevel = 0x26,
    SensorBinary = 0x30,
    SensorMultilevel = 0x31,
    Meter = 0x32,
    SwitchColor = 0x33,
    ThermostatMode = 0x40,
    ThermostatOperatingState = 0x42,
    ThermostatSetpoint = 0x43,
    ThermostatFanMode = 0x44,
    ThermostatFanState = 0x45,
    CRC16Encapsulation = 0x56,
    CentralScene = 0x5B,
    ZWavePlusInfo = 0x5E,
    MultiChannel = 0x60,
    DoorLock = 0x62,
    Supervision = 0x6C,
    Configuration = 0x70,
    Notification = 0x71,
    ManufacturerSpecific = 0x72,
    Battery = 0x80,
    WakeUp = 0x84,
    Association = 0x85,
    Version = 0x86,
    MultiCmd = 0x8F,
    Security = 0x98,
    Security2 = 0x9F,
};

// ===== Commands to a node =====

std::vector<uint8_t> BasicSet(uint8_t value);
std::vector<uint8_t> BasicGet();
std::vector<uint8_t> SwitchBinarySet(bool on);
std::vector<uint8_t> SwitchBinaryGet();
// 0 is off, 1-99 a level, 0xFF "back to the last level".
std::vector<uint8_t> SwitchMultilevelSet(uint8_t level);
std::vector<uint8_t> SwitchMultilevelGet();
std::vector<uint8_t> SwitchMultilevelStopChange();
// Components 0 warm white, 1 cold white, 2 red, 3 green, 4 blue.
std::vector<uint8_t> SwitchColorSet(uint8_t red, uint8_t green, uint8_t blue, uint8_t warmWhite);
std::vector<uint8_t> SensorBinaryGet();
std::vector<uint8_t> SensorMultilevelGet();
// Version 2 and later take the scale; version 1 ignores the extra byte.
std::vector<uint8_t> MeterGet(uint8_t scale);
std::vector<uint8_t> BatteryGet();
std::vector<uint8_t> DoorLockSet(bool locked);
std::vector<uint8_t> DoorLockGet();
// Celsius, sent with one decimal; type 1 is heating, 2 cooling.
std::vector<uint8_t> ThermostatSetpointSet(uint8_t type, float celsius);
std::vector<uint8_t> ThermostatSetpointGet(uint8_t type);
std::vector<uint8_t> ThermostatModeSet(uint8_t mode);
std::vector<uint8_t> ThermostatModeGet();
// Which modes this thermostat has (a bitmask report).
std::vector<uint8_t> ThermostatModeSupportedGet();
// Mode 0-11 as ThermostatFanModeName lists them; `off` stops the fan whatever
// the mode (version 2 and later).
std::vector<uint8_t> ThermostatFanModeSet(uint8_t mode, bool off);
std::vector<uint8_t> ThermostatFanModeGet();
std::vector<uint8_t> ThermostatFanModeSupportedGet();
std::vector<uint8_t> ThermostatFanStateGet();
// size is 1, 2 or 4 bytes, as the device documents the parameter.
std::vector<uint8_t> ConfigurationSet(uint8_t parameter, int32_t value, uint8_t size);
std::vector<uint8_t> ConfigurationGet(uint8_t parameter);
// Configuration version 3 and later: what a parameter is (size, range,
// default) and which parameter comes next; 0 asks which comes first. Its name
// and its help text, in UTF-8.
std::vector<uint8_t> ConfigurationPropertiesGet(uint16_t parameter);
std::vector<uint8_t> ConfigurationNameGet(uint16_t parameter);
std::vector<uint8_t> ConfigurationInfoGet(uint16_t parameter);
std::vector<uint8_t> AssociationSet(uint8_t group, uint8_t nodeId);
std::vector<uint8_t> AssociationRemove(uint8_t group, uint8_t nodeId);
std::vector<uint8_t> AssociationGet(uint8_t group);
std::vector<uint8_t> AssociationGroupingsGet();
std::vector<uint8_t> WakeUpIntervalSet(uint32_t seconds, uint8_t nodeId);
std::vector<uint8_t> WakeUpIntervalGet();
std::vector<uint8_t> WakeUpNoMoreInformation();
std::vector<uint8_t> ManufacturerSpecificGet();
std::vector<uint8_t> NoOperationFrame();
// The answer a node waits for after it sent something under Supervision.
std::vector<uint8_t> SupervisionReport(uint8_t sessionId);

// ===== Thermostat modes by name =====

// "off", "heat", "cool", "auto" and the rest of the specification's list,
// in any case; -1 for a name it does not have.
int ThermostatModeFromName(const std::string& name);
std::string ThermostatModeName(uint8_t mode);

// Fan modes: "auto" (auto low), "low", "autoHigh", "high", "autoMedium",
// "medium", "circulation", "humidityCirculation", "leftRight", "upDown",
// "quiet", "externalCirculation"; "autoLow" and "on" (low) are read too, in
// any case.
// -1 for a name it does not have, "off" included: that is a flag, not a mode.
int ThermostatFanModeFromName(const std::string& name);
std::string ThermostatFanModeName(uint8_t mode);
// "idle", "running", "runningHigh", "runningMedium", "circulation", ...
std::string ThermostatFanStateName(uint8_t state);

// ===== Reports from a node =====

// What an encapsulated frame held once the wrappers are off. A frame that is
// not wrapped comes back as itself with endpoint 0.
struct Unwrapped {
    uint8_t Endpoint = 0;          // multi-channel source endpoint, 0 = the node itself
    std::vector<uint8_t> Command;  // command class, command, parameters
    bool Supervised = false;       // the node wants a SupervisionReport
    uint8_t SessionId = 0;
};

// Removes Supervision, Multi Channel, CRC-16 and Multi Command wrappers (in any
// nesting). A CRC-16 frame whose checksum is wrong is dropped.
std::vector<Unwrapped> Unwrap(const std::vector<uint8_t>& command);

// CRC-16/AUG-CCITT (poly 0x1021, init 0x1D0F), as the CRC-16 command class uses.
uint16_t Crc16(const uint8_t* bytes, size_t count);

struct Report {
    enum class Kind {
        Nothing,
        Switch,            // On (binary switch, or Basic)
        Level,             // Level 0-99 (multilevel switch, or Basic)
        SensorBinary,      // Triggered, SensorType (binary sensor type, 0 = unspecified)
        Sensor,            // SensorType, Scale, Value (already in °C for temperature)
        Meter,             // MeterType, Scale, Value
        Battery,           // Battery 0-100, LowBattery
        Lock,              // Locked
        Setpoint,          // SensorType = setpoint type, Value in °C
        ThermostatMode,    // Mode
        ThermostatRunning, // On = heating or cooling now
        Notification,      // NotificationType, NotificationEvent, Triggered
        Manufacturer,      // Manufacturer, ProductType, ProductId
        WakeUpNotification,
        WakeUpInterval,    // Interval, TargetNode
        Configuration,     // Parameter, ConfigValue, Size
        CentralScene,      // SceneNumber, KeyAttributes
        Association,       // Group, MaxNodes, Nodes
        Groupings,         // Group = number of groups
        ModesSupported,    // Modes (thermostat or fan modes, by the command class)
        FanMode,           // Mode, Off
        FanState,          // Mode = the fan state
        ConfigProperties,  // ParameterNumber, Size (0 = no such parameter), Format,
                           // MinValue, MaxValue, DefaultValue, NextParameter, ReadOnly, Advanced
        ConfigName,        // ParameterNumber, Text, ReportsToFollow
        ConfigInfo,        // ParameterNumber, Text, ReportsToFollow
    };
    Kind What = Kind::Nothing;
    bool On = false;
    int Level = 0;
    bool Triggered = false;
    int SensorType = 0;
    int Scale = 0;
    double Value = 0.0;
    int MeterType = 0;
    int Battery = -1;
    bool LowBattery = false;
    bool Locked = false;
    int Mode = 0;
    uint8_t NotificationType = 0;
    uint8_t NotificationEvent = 0;
    uint16_t Manufacturer = 0;
    uint16_t ProductType = 0;
    uint16_t ProductId = 0;
    uint32_t Interval = 0;
    uint8_t TargetNode = 0;
    uint8_t Parameter = 0;
    int32_t ConfigValue = 0;
    uint8_t Size = 0;
    uint8_t SceneNumber = 0;
    uint8_t KeyAttributes = 0;
    uint8_t Group = 0;
    uint8_t MaxNodes = 0;
    std::vector<uint8_t> Nodes;
    bool Off = false;
    std::vector<uint8_t> Modes;
    uint16_t ParameterNumber = 0;
    uint16_t NextParameter = 0;
    uint8_t Format = 0;            // 0 signed, 1 unsigned, 2 a list of values, 3 bit field
    int64_t MinValue = 0;
    int64_t MaxValue = 0;
    int64_t DefaultValue = 0;
    bool ReadOnly = false;
    bool Advanced = false;
    std::string Text;
    uint8_t ReportsToFollow = 0;
};

// Reads one unwrapped command. False for anything this backend does not use,
// including every command that is not a report.
bool ParseReport(const std::vector<uint8_t>& command, Report& out);

// A sensor value field: precision (3 bits), scale (2) and size (3) in the
// first byte, then `size` bytes of big-endian two's complement.
bool ReadValue(const uint8_t* bytes, size_t count, double& value, int& scale, size_t& used);

// Names and units for what a report measured, as the values are labelled.
std::string SensorName(int sensorType);
std::string SensorUnit(int sensorType, int scale);
std::string MeterName(int meterType, int scale);
std::string MeterUnit(int meterType, int scale);

}  // namespace ZWaveCC
}  // namespace SmartHome
}  // namespace UltraCanvas
