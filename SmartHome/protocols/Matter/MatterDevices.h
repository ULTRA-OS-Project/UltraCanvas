// MatterDevices.h
// The device objects the home reads Matter state through: a light, a switch
// or plug, a cover, a thermostat, a lock or a sensor, each a view of one
// device of a MatterProtocol (a node, or one device behind a bridge). They
// keep no state of their own - every question is answered from what the
// device last reported on its subscription - and every action goes through
// MatterProtocol::SendCommand.
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework
#pragma once

#include "ISmartHomeDevice.h"
#include <memory>
#include <string>

namespace UltraCanvas {
namespace SmartHome {

class MatterProtocol;

// Null for a category the home has no device kind for. The protocol must
// outlive the device; it does, as it owns the device list.
std::shared_ptr<ISmartHomeDevice> MakeMatterDevice(MatterProtocol& protocol, const std::string& deviceId,
                                                   SmartHomeDeviceCategory category);

}  // namespace SmartHome
}  // namespace UltraCanvas
