// MatterSetupPayload.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "MatterSetupPayload.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {

namespace {

// Verhoeff's check digit, which the manual code ends with.
const uint8_t kVerhoeffD[10][10] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}, {1, 2, 3, 4, 0, 6, 7, 8, 9, 5}, {2, 3, 4, 0, 1, 7, 8, 9, 5, 6},
    {3, 4, 0, 1, 2, 8, 9, 5, 6, 7}, {4, 0, 1, 2, 3, 9, 5, 6, 7, 8}, {5, 9, 8, 7, 6, 0, 4, 3, 2, 1},
    {6, 5, 9, 8, 7, 1, 0, 4, 3, 2}, {7, 6, 5, 9, 8, 2, 1, 0, 4, 3}, {8, 7, 6, 5, 9, 3, 2, 1, 0, 4},
    {9, 8, 7, 6, 5, 4, 3, 2, 1, 0}};
const uint8_t kVerhoeffP[8][10] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}, {1, 5, 7, 6, 2, 8, 3, 0, 9, 4}, {5, 8, 0, 3, 7, 9, 6, 1, 4, 2},
    {8, 9, 1, 6, 0, 4, 3, 5, 2, 7}, {9, 4, 5, 3, 1, 2, 6, 8, 7, 0}, {4, 2, 8, 6, 5, 7, 3, 9, 0, 1},
    {2, 7, 9, 3, 8, 0, 6, 4, 1, 5}, {7, 0, 4, 6, 9, 1, 3, 2, 5, 8}};
const uint8_t kVerhoeffInv[10] = {0, 4, 3, 2, 1, 5, 6, 7, 8, 9};

char VerhoeffDigit(const std::string& digits) {
    uint8_t c = 0;
    for (size_t i = 0; i < digits.size(); ++i) {
        const uint8_t d = static_cast<uint8_t>(digits[digits.size() - 1 - i] - '0');
        c = kVerhoeffD[c][kVerhoeffP[(i + 1) % 8][d]];
    }
    return static_cast<char>('0' + kVerhoeffInv[c]);
}

const char kBase38[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-.";

int Base38Value(char c) {
    for (int i = 0; i < 38; ++i) {
        if (kBase38[i] == c) return i;
    }
    return -1;
}

uint32_t DigitsValue(const std::string& s, size_t from, size_t count) {
    uint32_t v = 0;
    for (size_t i = 0; i < count; ++i) v = v * 10 + static_cast<uint32_t>(s[from + i] - '0');
    return v;
}

std::string Padded(uint32_t value, int width) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%0*u", width, value);
    return buf;
}

// The QR payload's fields, packed from the least significant bit up.
struct BitReader {
    const std::vector<uint8_t>& bytes;
    size_t bit = 0;
    uint32_t Take(int count) {
        uint32_t v = 0;
        for (int i = 0; i < count; ++i, ++bit) {
            if ((bytes[bit / 8] >> (bit % 8)) & 1) v |= 1u << i;
        }
        return v;
    }
};

void PutBits(std::vector<uint8_t>& bytes, size_t& bit, uint32_t value, int count) {
    for (int i = 0; i < count; ++i, ++bit) {
        if ((value >> i) & 1) bytes[bit / 8] |= static_cast<uint8_t>(1u << (bit % 8));
    }
}

}  // namespace

bool IsValidMatterPasscode(uint32_t passcode) {
    if (passcode == 0 || passcode > 99999998) return false;
    if (passcode == 12345678 || passcode == 87654321) return false;
    for (uint32_t d = 1; d <= 9; ++d) {
        if (passcode == d * 11111111u) return false;
    }
    return true;
}

bool ParseMatterManualCode(const std::string& text, MatterSetupPayload& out, std::string& error) {
    std::string digits;
    for (char c : text) {
        if (c >= '0' && c <= '9') digits += c;
        else if (c != ' ' && c != '-') {
            error = "a manual pairing code has only digits";
            return false;
        }
    }
    if (digits.size() != 11 && digits.size() != 21) {
        error = "a manual pairing code has 11 or 21 digits";
        return false;
    }
    if (VerhoeffDigit(digits.substr(0, digits.size() - 1)) != digits.back()) {
        error = "the pairing code's check digit does not match - a digit is wrong";
        return false;
    }
    const uint32_t first = static_cast<uint32_t>(digits[0] - '0');
    if (first > 7) {
        error = "this pairing code is of a version this program does not read";
        return false;
    }
    const bool hasVendor = (first & 4) != 0;
    if (hasVendor != (digits.size() == 21)) {
        error = "the pairing code's length does not match its first digit";
        return false;
    }
    const uint32_t chunk2 = DigitsValue(digits, 1, 5);
    const uint32_t chunk3 = DigitsValue(digits, 6, 4);
    if (chunk2 > 0xFFFF || chunk3 > 0x1FFF) {
        error = "this is not a Matter pairing code";
        return false;
    }
    MatterSetupPayload p;
    p.ShortDiscriminator = true;
    p.Discriminator = static_cast<uint16_t>(((first & 3) << 2) | (chunk2 >> 14));
    p.Passcode = (chunk2 & 0x3FFF) | (chunk3 << 14);
    if (hasVendor) {
        const uint32_t vendor = DigitsValue(digits, 10, 5);
        const uint32_t product = DigitsValue(digits, 15, 5);
        if (vendor > 0xFFFF || product > 0xFFFF) {
            error = "this is not a Matter pairing code";
            return false;
        }
        p.VendorId = static_cast<uint16_t>(vendor);
        p.ProductId = static_cast<uint16_t>(product);
        p.CommissioningFlow = 2;
    }
    if (!IsValidMatterPasscode(p.Passcode)) {
        error = "the pairing code holds a passcode Matter does not allow";
        return false;
    }
    out = p;
    return true;
}

bool ParseMatterQrCode(const std::string& text, MatterSetupPayload& out, std::string& error) {
    if (text.size() < 3 || text.compare(0, 3, "MT:") != 0) {
        error = "a Matter QR code starts with \"MT:\"";
        return false;
    }
    // Several devices' payloads can be joined with '*'; the first is read.
    std::string body = text.substr(3);
    body = body.substr(0, body.find('*'));

    std::vector<uint8_t> bytes;
    for (size_t i = 0; i < body.size();) {
        const size_t chars = std::min<size_t>(5, body.size() - i);
        if (chars != 5 && chars != 4 && chars != 2) {
            error = "the QR code's text is cut short";
            return false;
        }
        uint32_t value = 0;
        for (size_t k = chars; k-- > 0;) {
            const int v = Base38Value(body[i + k]);
            if (v < 0) {
                error = "the QR code's text has a character Matter does not use";
                return false;
            }
            value = value * 38 + static_cast<uint32_t>(v);
        }
        const int count = chars == 5 ? 3 : chars == 4 ? 2 : 1;
        if (value >> (8 * count)) {
            error = "the QR code's text is not valid";
            return false;
        }
        for (int k = 0; k < count; ++k) bytes.push_back(static_cast<uint8_t>(value >> (8 * k)));
        i += chars;
    }
    if (bytes.size() < 11) {
        error = "the QR code's text is too short";
        return false;
    }
    BitReader r{bytes};
    const uint32_t version = r.Take(3);
    if (version != 0) {
        error = "this QR code is of a version this program does not read";
        return false;
    }
    MatterSetupPayload p;
    p.VendorId = static_cast<uint16_t>(r.Take(16));
    p.ProductId = static_cast<uint16_t>(r.Take(16));
    p.CommissioningFlow = static_cast<uint8_t>(r.Take(2));
    p.DiscoveryCapabilities = static_cast<uint8_t>(r.Take(8));
    p.Discriminator = static_cast<uint16_t>(r.Take(12));
    p.Passcode = r.Take(27);
    if (!IsValidMatterPasscode(p.Passcode)) {
        error = "the QR code holds a passcode Matter does not allow";
        return false;
    }
    out = p;
    return true;
}

bool ParseMatterSetupCode(const std::string& text, MatterSetupPayload& out, std::string& error) {
    size_t start = text.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        error = "the setup code is empty";
        return false;
    }
    const size_t end = text.find_last_not_of(" \t\r\n");
    const std::string trimmed = text.substr(start, end - start + 1);
    if (trimmed.size() >= 3 && (trimmed.compare(0, 3, "MT:") == 0)) return ParseMatterQrCode(trimmed, out, error);
    return ParseMatterManualCode(trimmed, out, error);
}

std::string MakeMatterManualCode(const MatterSetupPayload& payload) {
    const uint32_t shortDisc = payload.ShortDiscriminator ? (payload.Discriminator & 0x0F)
                                                          : ((payload.Discriminator >> 8) & 0x0F);
    const bool hasVendor = payload.VendorId != 0 && payload.CommissioningFlow != 0;
    const uint32_t first = (hasVendor ? 4u : 0u) | (shortDisc >> 2);
    const uint32_t chunk2 = ((shortDisc & 3) << 14) | (payload.Passcode & 0x3FFF);
    const uint32_t chunk3 = payload.Passcode >> 14;
    std::string digits = std::to_string(first) + Padded(chunk2, 5) + Padded(chunk3, 4);
    if (hasVendor) digits += Padded(payload.VendorId, 5) + Padded(payload.ProductId, 5);
    return digits + VerhoeffDigit(digits);
}

std::string MakeMatterQrCode(const MatterSetupPayload& payload) {
    std::vector<uint8_t> bytes(11, 0);
    size_t bit = 0;
    PutBits(bytes, bit, 0, 3);
    PutBits(bytes, bit, payload.VendorId, 16);
    PutBits(bytes, bit, payload.ProductId, 16);
    PutBits(bytes, bit, payload.CommissioningFlow, 2);
    PutBits(bytes, bit, payload.DiscoveryCapabilities, 8);
    PutBits(bytes, bit, payload.Discriminator & 0x0FFF, 12);
    PutBits(bytes, bit, payload.Passcode, 27);
    std::string text = "MT:";
    for (size_t i = 0; i < bytes.size(); i += 3) {
        const size_t count = std::min<size_t>(3, bytes.size() - i);
        uint32_t value = 0;
        for (size_t k = 0; k < count; ++k) value |= static_cast<uint32_t>(bytes[i + k]) << (8 * k);
        const int chars = count == 3 ? 5 : count == 2 ? 4 : 2;
        for (int k = 0; k < chars; ++k) {
            text += kBase38[value % 38];
            value /= 38;
        }
    }
    return text;
}

}  // namespace SmartHome
}  // namespace UltraCanvas
