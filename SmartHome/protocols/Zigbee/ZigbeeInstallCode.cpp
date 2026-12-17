// protocols/Zigbee/ZigbeeInstallCode.cpp
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "ZigbeeInstallCode.h"
#include "MatterCrypto.h"   // AES-128, built with every backend that needs it

#include <cctype>
#include <cstring>

namespace UltraCanvas {
namespace SmartHome {
namespace ZigbeeInstallCode {

uint16_t Crc(const uint8_t* bytes, size_t count) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < count; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc & 1) ? static_cast<uint16_t>((crc >> 1) ^ 0x8408) : static_cast<uint16_t>(crc >> 1);
    }
    return static_cast<uint16_t>(crc ^ 0xFFFF);
}

bool IsValid(const std::vector<uint8_t>& codeWithCrc) {
    const size_t n = codeWithCrc.size();
    if (n != 8 && n != 10 && n != 14 && n != 18) return false;
    const uint16_t crc = Crc(codeWithCrc.data(), n - 2);
    return codeWithCrc[n - 2] == static_cast<uint8_t>(crc) && codeWithCrc[n - 1] == static_cast<uint8_t>(crc >> 8);
}

Key MmoHash(const std::vector<uint8_t>& message) {
    // Padded: 0x80, zeros up to 14 bytes into a block, the length in bits.
    std::vector<uint8_t> padded = message;
    padded.push_back(0x80);
    while (padded.size() % 16 != 14) padded.push_back(0x00);
    const auto bits = static_cast<uint16_t>(message.size() * 8);
    padded.push_back(static_cast<uint8_t>(bits >> 8));
    padded.push_back(static_cast<uint8_t>(bits));

    Key hash{};
    for (size_t at = 0; at < padded.size(); at += 16) {
        uint8_t out[16];
        MatterCrypto::Aes128EncryptBlock(hash.data(), padded.data() + at, out);
        for (size_t i = 0; i < 16; ++i) hash[i] = static_cast<uint8_t>(out[i] ^ padded[at + i]);
    }
    return hash;
}

Key LinkKey(const std::vector<uint8_t>& codeWithCrc) {
    return MmoHash(codeWithCrc);
}

std::vector<uint8_t> ParseHex(const std::string& text) {
    std::vector<uint8_t> bytes;
    int high = -1;
    for (unsigned char c : text) {
        if (c == ' ' || c == '-' || c == ':' || c == '\t') continue;
        if (!std::isxdigit(c)) return {};
        const int digit = std::isdigit(c) ? c - '0' : std::tolower(c) - 'a' + 10;
        if (high < 0) {
            high = digit;
        } else {
            bytes.push_back(static_cast<uint8_t>((high << 4) | digit));
            high = -1;
        }
    }
    if (high >= 0) return {};
    return bytes;
}

namespace {

uint64_t Eui64From(const std::vector<uint8_t>& bytes) {
    uint64_t value = 0;
    for (uint8_t b : bytes) value = (value << 8) | b;   // written most significant first
    return value;
}

// The hex digits of `text` from `at` up to the next '$', '%' or the end.
std::string Field(const std::string& text, size_t at) {
    const size_t end = text.find_first_of("$%", at);
    return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

}  // namespace

bool ParseCommissioning(const std::string& text, Commissioning& out) {
    out = Commissioning{};
    const size_t z = text.find("Z:");
    const size_t i = text.find("$I:");
    if (z != std::string::npos && i != std::string::npos) {
        const auto eui = ParseHex(Field(text, z + 2));
        const auto code = ParseHex(Field(text, i + 3));
        if (eui.size() != 8 || !IsValid(code)) return false;
        out.Eui64 = Eui64From(eui);
        out.Code = code;
        return true;
    }
    // The EUI-64 and the code, one after the other: the first 8 bytes and the rest.
    const auto all = ParseHex(text);
    if (all.size() < 8 + 8) return false;
    std::vector<uint8_t> code(all.begin() + 8, all.end());
    if (!IsValid(code)) return false;
    out.Eui64 = Eui64From(std::vector<uint8_t>(all.begin(), all.begin() + 8));
    out.Code = std::move(code);
    return true;
}

}  // namespace ZigbeeInstallCode
}  // namespace SmartHome
}  // namespace UltraCanvas
