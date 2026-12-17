// ZigbeeDevices.h
// The device objects the home reads Zigbee state through: a light, a switch
// or plug, a blind, a thermostat, a lock or a sensor, each a view of one
// node of a ZigbeeProtocol. They keep no state of their own - every question
// is answered from what the device last reported (or answered when read) -
// and every action goes through ZigbeeProtocol::SendCommand.
//
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
#pragma once

#include "ISmartHomeDevice.h"
#include <memory>
#include <string>

namespace UltraCanvas {
namespace SmartHome {

class ZigbeeProtocol;

// Null for a category the home has no device kind for. The protocol must
// outlive the device; it does, as it owns the device list.
std::shared_ptr<ISmartHomeDevice> MakeZigbeeDevice(ZigbeeProtocol& protocol, const std::string& deviceId,
                                                   SmartHomeDeviceCategory category);

}  // namespace SmartHome
}  // namespace UltraCanvas
