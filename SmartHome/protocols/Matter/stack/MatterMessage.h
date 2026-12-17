// MatterMessage.h
// The Matter message format (Matter Core Specification, section 4.4): the
// message header every UDP datagram starts with, the protocol header inside
// it (encrypted once a session is secure), the nonce a secure message is
// sealed with, and the StatusReport the secure-channel protocol answers in.
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace MatterMessage {

using Bytes = std::vector<uint8_t>;

// Protocol ids and the opcodes this program sends or reads.
namespace Protocol {
constexpr uint16_t SecureChannel = 0x0000;
constexpr uint16_t InteractionModel = 0x0001;
}  // namespace Protocol

namespace SecureChannel {
constexpr uint8_t StandaloneAck = 0x10;
constexpr uint8_t PbkdfParamRequest = 0x20;
constexpr uint8_t PbkdfParamResponse = 0x21;
constexpr uint8_t Pake1 = 0x22;
constexpr uint8_t Pake2 = 0x23;
constexpr uint8_t Pake3 = 0x24;
constexpr uint8_t Sigma1 = 0x30;
constexpr uint8_t Sigma2 = 0x31;
constexpr uint8_t Sigma3 = 0x32;
constexpr uint8_t Sigma2Resume = 0x33;
constexpr uint8_t StatusReport = 0x40;
}  // namespace SecureChannel

namespace InteractionModel {
constexpr uint8_t StatusResponse = 0x01;
constexpr uint8_t ReadRequest = 0x02;
constexpr uint8_t SubscribeRequest = 0x03;
constexpr uint8_t SubscribeResponse = 0x04;
constexpr uint8_t ReportData = 0x05;
constexpr uint8_t WriteRequest = 0x06;
constexpr uint8_t WriteResponse = 0x07;
constexpr uint8_t InvokeRequest = 0x08;
constexpr uint8_t InvokeResponse = 0x09;
constexpr uint8_t TimedRequest = 0x0A;
}  // namespace InteractionModel

struct Header {
    uint16_t SessionId = 0;
    uint8_t SecurityFlags = 0;     // bit 7 privacy, 6 control, 5 extensions, 0-1 session type
    uint32_t Counter = 0;
    bool HasSource = false;
    uint64_t SourceNodeId = 0;
    uint8_t DestinationKind = 0;   // 0 none, 1 a node, 2 a group
    uint64_t DestinationNodeId = 0;
    uint16_t DestinationGroupId = 0;
};

namespace ExchangeFlags {
constexpr uint8_t Initiator = 0x01;
constexpr uint8_t Ack = 0x02;
constexpr uint8_t Reliable = 0x04;
constexpr uint8_t SecuredExtensions = 0x08;
constexpr uint8_t Vendor = 0x10;
}  // namespace ExchangeFlags

struct PayloadHeader {
    uint8_t Flags = 0;
    uint8_t Opcode = 0;
    uint16_t ExchangeId = 0;
    uint16_t VendorId = 0;
    uint16_t ProtocolId = 0;
    uint32_t AckCounter = 0;   // when Flags has Ack

    bool IsInitiator() const { return (Flags & ExchangeFlags::Initiator) != 0; }
    bool HasAck() const { return (Flags & ExchangeFlags::Ack) != 0; }
    bool NeedsAck() const { return (Flags & ExchangeFlags::Reliable) != 0; }
};

void EncodeHeader(const Header& header, Bytes& out);
// `length` gets the header's size, message extensions included.
bool DecodeHeader(const uint8_t* data, size_t size, Header& header, size_t& length);

void EncodePayloadHeader(const PayloadHeader& header, Bytes& out);
bool DecodePayloadHeader(const uint8_t* data, size_t size, PayloadHeader& header, size_t& length);

// The 13-byte AES-CCM nonce: security flags, counter, source node id.
Bytes Nonce(uint8_t securityFlags, uint32_t counter, uint64_t sourceNodeId);

struct StatusReport {
    uint16_t GeneralCode = 0;     // 0 success, 1 failure, 2 bad precondition, ...
    uint32_t ProtocolId = 0;      // vendor << 16 | protocol
    uint16_t ProtocolCode = 0;
    Bytes Data;
    bool IsSuccess() const { return GeneralCode == 0; }
};

Bytes EncodeStatusReport(const StatusReport& report);
bool DecodeStatusReport(const Bytes& payload, StatusReport& report);
// "busy", "invalid parameter" and the like, for messages to the user.
std::string DescribeStatusReport(const StatusReport& report);

}  // namespace MatterMessage
}  // namespace SmartHome
}  // namespace UltraCanvas
