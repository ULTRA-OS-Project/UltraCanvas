// protocols/ZWave/serialapi/ZWaveSerialFrame.h
// Z-Wave Serial API framing: the bytes between a host and a Z-Wave controller
// stick (Silicon Labs INS12350, "Serial API Host Appl. Prg. Guide").
//
// A data frame is SOF, length, type, function, payload, checksum; the other
// three things on the line are single bytes: ACK, NAK and CAN. This header is
// the pure half - encoding, the checksum and a byte-at-a-time reader - with no
// port and no clock, so every rule can be tested without a stick attached.
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveSerial {

enum : uint8_t {
    kSof = 0x01,   // start of a data frame
    kAck = 0x06,   // the last frame arrived intact
    kNak = 0x15,   // the last frame arrived damaged: send it again
    kCan = 0x18,   // both sides sent at once: the receiver dropped ours
};

enum class FrameType : uint8_t {
    Request = 0x00,    // host to controller, or controller with something to tell
    Response = 0x01,   // the controller's immediate answer to a request
};

// The Serial API functions this backend uses, by their numbers in the guide.
namespace Function {
enum : uint8_t {
    GetInitData = 0x02,
    ApplicationCommandHandler = 0x04,
    GetControllerCapabilities = 0x05,
    GetCapabilities = 0x07,
    SoftReset = 0x08,
    SendData = 0x13,
    GetVersion = 0x15,
    MemoryGetId = 0x20,
    GetNodeProtocolInfo = 0x41,
    SetDefault = 0x42,
    RequestNodeNeighborUpdate = 0x48,
    ApplicationUpdate = 0x49,
    AddNodeToNetwork = 0x4A,
    RemoveNodeFromNetwork = 0x4B,
    GetSucNodeId = 0x56,
    RequestNodeInfo = 0x60,
    RemoveFailedNode = 0x61,
    IsFailedNode = 0x62,
    ReplaceFailedNode = 0x63,
    GetRoutingInfo = 0x80,
};
}  // namespace Function

struct Frame {
    FrameType Type = FrameType::Request;
    uint8_t Function = 0;
    std::vector<uint8_t> Payload;
};

// XOR of 0xFF with every byte from the length through the last payload byte.
uint8_t Checksum(const uint8_t* bytes, size_t count);

// A whole data frame, SOF to checksum. The payload is at most 252 bytes, which
// is what fits in the one length byte; a longer one encodes as empty.
std::vector<uint8_t> Encode(FrameType type, uint8_t function, const std::vector<uint8_t>& payload);

enum class EventKind {
    Ack,
    Nak,
    Can,
    Frame,          // a data frame with a good checksum: answer it with ACK
    BadChecksum,    // a data frame that arrived damaged: answer it with NAK
};

struct Event {
    EventKind Kind = EventKind::Ack;
    Frame Data;     // Frame only
};

// Turns the byte stream into events. Bytes outside a frame that are none of
// SOF, ACK, NAK or CAN are line noise and are dropped (and counted).
class Reader {
public:
    std::vector<Event> Feed(const uint8_t* bytes, size_t count);
    // Drops a frame that was started and never finished; the transport calls
    // this when a frame has stalled for longer than the guide's 1.5 s.
    void Reset();
    bool InFrame() const { return state != State::Idle; }
    size_t DiscardedBytes() const { return discarded; }

private:
    enum class State { Idle, Length, Body };
    State state = State::Idle;
    uint8_t length = 0;
    std::vector<uint8_t> body;   // length byte onwards, checksum last
    size_t discarded = 0;
};

}  // namespace ZWaveSerial
}  // namespace SmartHome
}  // namespace UltraCanvas
