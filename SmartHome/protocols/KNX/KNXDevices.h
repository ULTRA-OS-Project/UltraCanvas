// KNXDevices.h
// The device objects the home reads KNX state through: a light, a switch or
// plug, a blind, a thermostat or a sensor, each a view of one device a
// KNXProtocol made of group addresses. They keep no state of their own -
// every answer is what the bus last said on the device's addresses - and
// every action goes through KNXProtocol::SendCommand.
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

class KNXProtocol;

// Null for a category the home has no device kind for. The protocol must
// outlive the device; it does, as it owns the device list.
std::shared_ptr<ISmartHomeDevice> MakeKNXDevice(KNXProtocol& protocol, const std::string& deviceId,
                                                SmartHomeDeviceCategory category);

}  // namespace SmartHome
}  // namespace UltraCanvas
