// protocols/ZWave/serialapi/ZWaveSerialFrame.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "ZWaveSerialFrame.h"

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveSerial {

uint8_t Checksum(const uint8_t* bytes, size_t count) {
    uint8_t sum = 0xFF;
    for (size_t i = 0; i < count; ++i) sum ^= bytes[i];
    return sum;
}

std::vector<uint8_t> Encode(FrameType type, uint8_t function, const std::vector<uint8_t>& payload) {
    if (payload.size() > 252) return {};
    std::vector<uint8_t> frame;
    frame.reserve(payload.size() + 5);
    frame.push_back(kSof);
    // The length counts type, function, payload and the checksum itself.
    frame.push_back(static_cast<uint8_t>(payload.size() + 3));
    frame.push_back(static_cast<uint8_t>(type));
    frame.push_back(function);
    frame.insert(frame.end(), payload.begin(), payload.end());
    frame.push_back(Checksum(frame.data() + 1, frame.size() - 1));
    return frame;
}

void Reader::Reset() {
    state = State::Idle;
    length = 0;
    body.clear();
}

std::vector<Event> Reader::Feed(const uint8_t* bytes, size_t count) {
    std::vector<Event> events;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t b = bytes[i];
        switch (state) {
            case State::Idle:
                if (b == kSof) {
                    state = State::Length;
                } else if (b == kAck) {
                    events.push_back({EventKind::Ack, {}});
                } else if (b == kNak) {
                    events.push_back({EventKind::Nak, {}});
                } else if (b == kCan) {
                    events.push_back({EventKind::Can, {}});
                } else {
                    ++discarded;
                }
                break;

            case State::Length:
                // Type, function and checksum are the least a frame can hold.
                if (b < 3) {
                    ++discarded;
                    Reset();
                    break;
                }
                length = b;
                body.assign(1, b);
                state = State::Body;
                break;

            case State::Body:
                body.push_back(b);
                if (body.size() == static_cast<size_t>(length) + 1) {
                    const uint8_t expected = Checksum(body.data(), body.size() - 1);
                    Event event;
                    if (expected != body.back() || (body[1] != 0x00 && body[1] != 0x01)) {
                        event.Kind = EventKind::BadChecksum;
                    } else {
                        event.Kind = EventKind::Frame;
                        event.Data.Type = static_cast<FrameType>(body[1]);
                        event.Data.Function = body[2];
                        event.Data.Payload.assign(body.begin() + 3, body.end() - 1);
                    }
                    events.push_back(std::move(event));
                    Reset();
                }
                break;
        }
    }
    return events;
}

}  // namespace ZWaveSerial
}  // namespace SmartHome
}  // namespace UltraCanvas
