// MatterMessage.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "MatterMessage.h"

namespace UltraCanvas {
namespace SmartHome {
namespace MatterMessage {

namespace {

void Put(Bytes& out, uint64_t value, int size) {
    for (int i = 0; i < size; ++i) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

uint64_t Get(const uint8_t* p, int size) {
    uint64_t v = 0;
    for (int i = size - 1; i >= 0; --i) v = (v << 8) | p[i];
    return v;
}

}  // namespace

void EncodeHeader(const Header& h, Bytes& out) {
    uint8_t flags = 0;   // version 0
    if (h.HasSource) flags |= 0x04;
    flags |= h.DestinationKind & 0x03;
    out.push_back(flags);
    Put(out, h.SessionId, 2);
    out.push_back(static_cast<uint8_t>(h.SecurityFlags & ~0x20));   // no extensions are sent
    Put(out, h.Counter, 4);
    if (h.HasSource) Put(out, h.SourceNodeId, 8);
    if (h.DestinationKind == 1) Put(out, h.DestinationNodeId, 8);
    else if (h.DestinationKind == 2) Put(out, h.DestinationGroupId, 2);
}

bool DecodeHeader(const uint8_t* data, size_t size, Header& h, size_t& length) {
    if (size < 8) return false;
    const uint8_t flags = data[0];
    if ((flags >> 4) != 0) return false;   // only version 0 exists
    h = Header();
    h.SessionId = static_cast<uint16_t>(Get(data + 1, 2));
    h.SecurityFlags = data[3];
    h.Counter = static_cast<uint32_t>(Get(data + 4, 4));
    size_t pos = 8;
    if (flags & 0x04) {
        if (size - pos < 8) return false;
        h.HasSource = true;
        h.SourceNodeId = Get(data + pos, 8);
        pos += 8;
    }
    h.DestinationKind = flags & 0x03;
    if (h.DestinationKind == 1) {
        if (size - pos < 8) return false;
        h.DestinationNodeId = Get(data + pos, 8);
        pos += 8;
    } else if (h.DestinationKind == 2) {
        if (size - pos < 2) return false;
        h.DestinationGroupId = static_cast<uint16_t>(Get(data + pos, 2));
        pos += 2;
    } else if (h.DestinationKind == 3) {
        return false;
    }
    if (h.SecurityFlags & 0x20) {   // message extensions: a length, then skipped
        if (size - pos < 2) return false;
        const size_t extension = static_cast<size_t>(Get(data + pos, 2));
        pos += 2;
        if (size - pos < extension) return false;
        pos += extension;
    }
    length = pos;
    return true;
}

void EncodePayloadHeader(const PayloadHeader& h, Bytes& out) {
    out.push_back(static_cast<uint8_t>(h.Flags & ~ExchangeFlags::SecuredExtensions));
    out.push_back(h.Opcode);
    Put(out, h.ExchangeId, 2);
    if (h.Flags & ExchangeFlags::Vendor) Put(out, h.VendorId, 2);
    Put(out, h.ProtocolId, 2);
    if (h.Flags & ExchangeFlags::Ack) Put(out, h.AckCounter, 4);
}

bool DecodePayloadHeader(const uint8_t* data, size_t size, PayloadHeader& h, size_t& length) {
    if (size < 6) return false;
    h = PayloadHeader();
    h.Flags = data[0];
    h.Opcode = data[1];
    h.ExchangeId = static_cast<uint16_t>(Get(data + 2, 2));
    size_t pos = 4;
    if (h.Flags & ExchangeFlags::Vendor) {
        if (size - pos < 2) return false;
        h.VendorId = static_cast<uint16_t>(Get(data + pos, 2));
        pos += 2;
    }
    if (size - pos < 2) return false;
    h.ProtocolId = static_cast<uint16_t>(Get(data + pos, 2));
    pos += 2;
    if (h.Flags & ExchangeFlags::Ack) {
        if (size - pos < 4) return false;
        h.AckCounter = static_cast<uint32_t>(Get(data + pos, 4));
        pos += 4;
    }
    if (h.Flags & ExchangeFlags::SecuredExtensions) {
        if (size - pos < 2) return false;
        const size_t extension = static_cast<size_t>(Get(data + pos, 2));
        pos += 2;
        if (size - pos < extension) return false;
        pos += extension;
    }
    length = pos;
    return true;
}

Bytes Nonce(uint8_t securityFlags, uint32_t counter, uint64_t sourceNodeId) {
    Bytes nonce;
    nonce.push_back(securityFlags);
    Put(nonce, counter, 4);
    Put(nonce, sourceNodeId, 8);
    return nonce;
}

Bytes EncodeStatusReport(const StatusReport& r) {
    Bytes out;
    Put(out, r.GeneralCode, 2);
    Put(out, r.ProtocolId, 4);
    Put(out, r.ProtocolCode, 2);
    out.insert(out.end(), r.Data.begin(), r.Data.end());
    return out;
}

bool DecodeStatusReport(const Bytes& payload, StatusReport& r) {
    if (payload.size() < 8) return false;
    r.GeneralCode = static_cast<uint16_t>(Get(payload.data(), 2));
    r.ProtocolId = static_cast<uint32_t>(Get(payload.data() + 2, 4));
    r.ProtocolCode = static_cast<uint16_t>(Get(payload.data() + 6, 2));
    r.Data.assign(payload.begin() + 8, payload.end());
    return true;
}

std::string DescribeStatusReport(const StatusReport& r) {
    if ((r.ProtocolId & 0xFFFF) == Protocol::SecureChannel) {
        switch (r.ProtocolCode) {
            case 0: if (r.GeneralCode == 0) return "success"; break;
            case 1: return "the device does not trust this controller's fabric";
            case 2: return "the device refused a parameter (a wrong setup code gives this)";
            case 3: return "the device closed the session";
            case 4: return "the device is busy - try again in a moment";
            default: break;
        }
    }
    static const char* general[] = {"success", "failure", "bad precondition", "out of range", "bad request",
                                    "unsupported", "unexpected", "resource exhausted", "busy", "timeout",
                                    "continue", "aborted", "invalid argument", "not found", "already exists",
                                    "permission denied", "data loss"};
    if (r.GeneralCode < sizeof general / sizeof general[0]) return general[r.GeneralCode];
    return "status " + std::to_string(r.GeneralCode);
}

}  // namespace MatterMessage
}  // namespace SmartHome
}  // namespace UltraCanvas
