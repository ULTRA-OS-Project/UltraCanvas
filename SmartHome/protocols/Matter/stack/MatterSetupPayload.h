// MatterSetupPayload.h
// A Matter device's setup code, as printed on its box or shown by the app
// that shares it: the 11- or 21-digit manual pairing code, or the QR code's
// "MT:" text. Both carry the passcode that PASE proves knowledge of and the
// discriminator that tells this device's commissioning announcement apart
// from its neighbours'. (Matter Core Specification, section 5.1.)
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include <cstdint>
#include <string>

namespace UltraCanvas {
namespace SmartHome {

struct MatterSetupPayload {
    uint32_t Passcode = 0;
    uint16_t Discriminator = 0;       // 12 bits; only the top 4 when ShortDiscriminator
    bool ShortDiscriminator = false;  // a manual code carries just the top 4 bits
    uint16_t VendorId = 0;
    uint16_t ProductId = 0;
    uint8_t CommissioningFlow = 0;    // 0 standard, 1 user action, 2 custom
    uint8_t DiscoveryCapabilities = 0;  // bit 0 SoftAP, 1 BLE, 2 on the IP network

    // True when `discriminator` (the full 12 bits a device announces) is
    // the one this code names.
    bool MatchesDiscriminator(uint16_t discriminator) const {
        return ShortDiscriminator ? (discriminator >> 8) == (Discriminator & 0x0F)
                                  : discriminator == Discriminator;
    }
};

// Reads a manual code (digits; spaces and dashes are ignored) or a QR
// payload ("MT:..."). On failure `error` says what was wrong with it.
bool ParseMatterSetupCode(const std::string& text, MatterSetupPayload& out, std::string& error);
bool ParseMatterManualCode(const std::string& text, MatterSetupPayload& out, std::string& error);
bool ParseMatterQrCode(const std::string& text, MatterSetupPayload& out, std::string& error);

// The 11-digit code, or the 21-digit one when the payload has a vendor id.
std::string MakeMatterManualCode(const MatterSetupPayload& payload);
std::string MakeMatterQrCode(const MatterSetupPayload& payload);

// Passcodes the specification forbids: 0, 11111111 .. 99999999, 12345678,
// 87654321 and anything over 99999998.
bool IsValidMatterPasscode(uint32_t passcode);

}  // namespace SmartHome
}  // namespace UltraCanvas
