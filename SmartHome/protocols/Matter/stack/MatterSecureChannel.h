// MatterSecureChannel.h
// Making a secure session with a device (Matter Core Specification, 4.13
// and 4.14): PASE from its setup passcode, for commissioning, and CASE from
// the fabric's certificates, for everything after. Both run on the
// transport's unsecured session and, on success, add the secure session they
// agreed to the transport.
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include "MatterExchange.h"
#include "MatterFabric.h"

#include <memory>
#include <string>

namespace UltraCanvas {
namespace SmartHome {
namespace MatterSecureChannel {

constexpr int kStepTimeoutMs = 15000;

bool EstablishPase(MatterTransport& transport, const MatterAddress& peer, uint32_t passcode,
                   std::shared_ptr<MatterSession>& session, std::string& error);

bool EstablishCase(MatterTransport& transport, const MatterAddress& peer, const MatterFabricKeys& fabric,
                   uint64_t peerNodeId, std::shared_ptr<MatterSession>& session, std::string& error);

// SII and SAI from a session-parameter structure or DNS-SD TXT record, as
// the retry interval this side should use with the peer.
uint32_t ActiveIntervalFrom(uint64_t activeMs);

}  // namespace MatterSecureChannel
}  // namespace SmartHome
}  // namespace UltraCanvas
