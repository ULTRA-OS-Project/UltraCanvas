// protocols/Zigbee/ZigbeeInstallCode.h
// Zigbee install codes: the 6, 8, 12 or 16 random bytes (and their CRC)
// printed on a device, from which the trust centre derives the link key the
// device joins with instead of the well-known "ZigBeeAlliance09" key.
//
// The key is the Matyas-Meyer-Oseas hash of the code and its CRC (Zigbee
// specification 05-3474, annex B.6, with AES-128 as the block cipher); the
// CRC is CRC-16/X-25, sent least significant byte first. Pure functions, so
// they are tested against the published vectors without a stick.
//
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace ZigbeeInstallCode {

using Key = std::array<uint8_t, 16>;

// CRC-16/X-25 (reflected 0x1021, init and final XOR 0xFFFF).
uint16_t Crc(const uint8_t* bytes, size_t count);

// 6, 8, 12 or 16 bytes followed by their CRC, and the CRC matches.
bool IsValid(const std::vector<uint8_t>& codeWithCrc);

// Matyas-Meyer-Oseas over AES-128: the message padded with 0x80, zeros and
// its length in bits (16 bits, big-endian) to whole blocks; each block
// becomes AES(previous hash, block) XOR block.
Key MmoHash(const std::vector<uint8_t>& message);

// The link key for a valid code (with its CRC).
Key LinkKey(const std::vector<uint8_t>& codeWithCrc);

// Hex digits as printed on a label or a box: spaces, dashes and colons are
// ignored. Empty when anything else is in the way or a digit is left over.
std::vector<uint8_t> ParseHex(const std::string& text);

// What a device's commissioning text or QR code holds: its EUI-64 and its
// install code. Either the Zigbee QR layout ("Z:<EUI-64>$I:<code>", other
// fields after a '$' or '%' ignored) or the two written one after the other
// ("00124B0012345678 83FED340...").
struct Commissioning {
    uint64_t Eui64 = 0;
    std::vector<uint8_t> Code;   // with its CRC
};
bool ParseCommissioning(const std::string& text, Commissioning& out);

}  // namespace ZigbeeInstallCode
}  // namespace SmartHome
}  // namespace UltraCanvas
