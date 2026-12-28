// ZWaveDevices.h
// The device objects the home reads Z-Wave state through: a light, a switch
// or plug, a cover, a thermostat, a lock or a sensor, each a view of one node
// of a ZWaveProtocol. They keep no state of their own - every question is
// answered from the node as the backend last heard it - and every action goes
// through ZWaveProtocol::SendCommand.
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include "ISmartHomeDevice.h"

#include <cstdint>
#include <memory>

namespace UltraCanvas {
namespace SmartHome {

class ZWaveProtocol;

// Null for a category the home has no device kind for (a remote, a repeater).
// The protocol must outlive the device; it does, as it owns the device list.
std::shared_ptr<ISmartHomeDevice> MakeZWaveDevice(ZWaveProtocol& protocol, uint8_t nodeId,
                                                  SmartHomeDeviceCategory category);

}  // namespace SmartHome
}  // namespace UltraCanvas
