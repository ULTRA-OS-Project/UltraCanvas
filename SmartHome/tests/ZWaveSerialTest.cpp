// SmartHome/tests/ZWaveSerialTest.cpp
// Exercises the in-tree Z-Wave Serial API without a stick.
//
// Two halves. The first is byte layouts: frame checksums, the frame reader,
// command class encoders and report parsing, each against values worked out
// from the Z-Wave specifications rather than against the code's own output.
// The second runs the whole backend against a fake controller on a pseudo
// terminal: start-up, the node list, an interview, a switch command, a report
// a node sends on its own, a sleeping node's wake-up, a thermostat's fan mode,
// reading every configuration parameter a node lists, and a failed node
// replaced by a new device. A pseudo terminal is POSIX, so on Windows only
// the first half runs.
//
// Author: UltraCanvas Framework

#include "UltraCanvasPathUtf8.h"
#include "ZWaveCommandClasses.h"
#include "ZWaveProtocol.h"
#include "ZWaveSerialFrame.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
#include <fcntl.h>
#include <sys/select.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <util.h>
#else
#include <pty.h>
#endif
#define ZWAVE_TEST_HAS_PTY 1
#endif

using namespace UltraCanvas::SmartHome;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
using Bytes = std::vector<uint8_t>;

static int failures = 0;

static void Check(bool condition, const char* what) {
    if (condition) { std::printf("ok  %s\n", what); }
    else           { std::printf("FAIL %s\n", what); ++failures; }
    std::fflush(stdout);
}

static bool Near(double a, double b) { return std::fabs(a - b) < 0.01; }

static void CodecTests() {
    using namespace ZWaveSerial;

    // ---- frames ----
    {
        // The GetVersion request every Z-Wave host sends first:
        // 01 03 00 15 E9 (0xFF ^ 0x03 ^ 0x00 ^ 0x15 = 0xE9).
        const Bytes frame = Encode(FrameType::Request, Function::GetVersion, {});
        Check(frame == Bytes({0x01, 0x03, 0x00, 0x15, 0xE9}), "GetVersion request encodes as 01 03 00 15 E9");
    }
    {
        Reader reader;
        Bytes stream = {kAck, 0x42};   // an ACK, then a stray byte
        const Bytes frame = Encode(FrameType::Response, Function::MemoryGetId, {0xC0, 0xFF, 0xEE, 0x01, 0x01});
        stream.insert(stream.end(), frame.begin(), frame.end());
        stream.push_back(kNak);
        // Fed a byte at a time, as a serial port delivers it.
        std::vector<Event> events;
        for (uint8_t b : stream) {
            for (auto& e : reader.Feed(&b, 1)) events.push_back(e);
        }
        Check(events.size() == 3, "reader: ACK, frame, NAK from a byte stream");
        if (events.size() == 3) {
            Check(events[0].Kind == EventKind::Ack, "reader: the ACK first");
            Check(events[1].Kind == EventKind::Frame && events[1].Data.Type == FrameType::Response &&
                      events[1].Data.Function == Function::MemoryGetId &&
                      events[1].Data.Payload == Bytes({0xC0, 0xFF, 0xEE, 0x01, 0x01}),
                  "reader: the frame's type, function and payload");
            Check(events[2].Kind == EventKind::Nak, "reader: the NAK last");
        }
        Check(reader.DiscardedBytes() == 1, "reader: the stray byte is counted, not parsed");
    }
    {
        Reader reader;
        Bytes frame = Encode(FrameType::Request, Function::ApplicationCommandHandler, {0x00, 0x02, 0x03, 0x25, 0x03, 0xFF});
        frame.back() ^= 0x01;
        const auto events = reader.Feed(frame.data(), frame.size());
        Check(events.size() == 1 && events[0].Kind == EventKind::BadChecksum, "reader: a damaged frame is reported for a NAK");
    }

    // ---- command classes, out ----
    Check(ZWaveCC::SwitchBinarySet(true) == Bytes({0x25, 0x01, 0xFF}), "SwitchBinarySet(on) is 25 01 FF");
    Check(ZWaveCC::SwitchMultilevelSet(42) == Bytes({0x26, 0x01, 0x2A}), "SwitchMultilevelSet(42) is 26 01 2A");
    Check(ZWaveCC::DoorLockSet(true) == Bytes({0x62, 0x01, 0xFF}), "DoorLockSet(locked) is 62 01 FF");
    {
        // 21.5 °C with one decimal, two bytes: precision 1, scale 0, size 2 = 0x22; 215 = 00 D7.
        const Bytes set = ZWaveCC::ThermostatSetpointSet(1, 21.5f);
        Check(set == Bytes({0x43, 0x01, 0x01, 0x22, 0x00, 0xD7}), "ThermostatSetpointSet(heating, 21.5) is 43 01 01 22 00 D7");
    }

    // ---- CRC-16 ----
    {
        // CRC-16/AUG-CCITT of "123456789" is 0xE5CC (the published check value).
        const char* check = "123456789";
        Check(ZWaveCC::Crc16(reinterpret_cast<const uint8_t*>(check), 9) == 0xE5CC, "CRC-16/AUG-CCITT check value");
    }

    // ---- reports, in ----
    {
        ZWaveCC::Report r;
        Check(ZWaveCC::ParseReport({0x31, 0x05, 0x01, 0x22, 0x00, 0xD7}, r) &&
                  r.What == ZWaveCC::Report::Kind::Sensor && r.SensorType == 0x01 && Near(r.Value, 21.5),
              "multilevel sensor: 21.5 °C");
    }
    {
        // 70.0 °F (scale 1, precision 1, size 2: 0x2A; 700 = 02 BC) is 21.11 °C.
        ZWaveCC::Report r;
        Check(ZWaveCC::ParseReport({0x31, 0x05, 0x01, 0x2A, 0x02, 0xBC}, r) && Near(r.Value, 21.111),
              "multilevel sensor: 70 °F arrives as 21.1 °C");
    }
    {
        // Electric meter, W (scale 2), precision 1, four bytes: 0x34; 1234 = 123.4 W.
        ZWaveCC::Report r;
        Check(ZWaveCC::ParseReport({0x32, 0x02, 0x01, 0x34, 0x00, 0x00, 0x04, 0xD2}, r) &&
                  r.What == ZWaveCC::Report::Kind::Meter && r.MeterType == 0x01 && r.Scale == 2 && Near(r.Value, 123.4),
              "meter: 123.4 W");
    }
    {
        ZWaveCC::Report r;
        Check(ZWaveCC::ParseReport({0x80, 0x03, 0xFF}, r) && r.What == ZWaveCC::Report::Kind::Battery && r.LowBattery,
              "battery: FF is the low-battery warning");
    }
    {
        // Notification v8: home security (7), motion detected (8).
        ZWaveCC::Report r;
        Check(ZWaveCC::ParseReport({0x71, 0x05, 0x00, 0x00, 0x00, 0xFF, 0x07, 0x08, 0x00}, r) &&
                  r.What == ZWaveCC::Report::Kind::Notification && r.NotificationType == 0x07 &&
                  r.NotificationEvent == 0x08 && r.Triggered,
              "notification: motion detected");
    }

    // ---- encapsulation ----
    {
        // Multi Channel from endpoint 2 to the root, carrying a binary switch report.
        const auto parts = ZWaveCC::Unwrap({0x60, 0x0D, 0x02, 0x00, 0x25, 0x03, 0xFF});
        Check(parts.size() == 1 && parts[0].Endpoint == 2 && parts[0].Command == Bytes({0x25, 0x03, 0xFF}),
              "unwrap: multi channel endpoint 2");
    }
    {
        // Supervision Get, session 5, around a binary sensor report.
        const auto parts = ZWaveCC::Unwrap({0x6C, 0x01, 0x05, 0x03, 0x30, 0x03, 0xFF});
        Check(parts.size() == 1 && parts[0].Supervised && parts[0].SessionId == 5 &&
                  parts[0].Command == Bytes({0x30, 0x03, 0xFF}),
              "unwrap: supervision asks for a report on session 5");
    }
    {
        Bytes framed = {0x56, 0x01, 0x80, 0x03, 0x55};
        const uint16_t crc = ZWaveCC::Crc16(framed.data(), framed.size());
        framed.push_back(static_cast<uint8_t>(crc >> 8));
        framed.push_back(static_cast<uint8_t>(crc & 0xFF));
        const auto good = ZWaveCC::Unwrap(framed);
        Check(good.size() == 1 && good[0].Command == Bytes({0x80, 0x03, 0x55}), "unwrap: CRC-16 with a good checksum");
        framed.back() ^= 0xFF;
        Check(ZWaveCC::Unwrap(framed).empty(), "unwrap: CRC-16 with a bad checksum is dropped");
    }

    // ---- thermostat fan mode and the supported lists ----
    Check(ZWaveCC::ThermostatFanModeSet(3, false) == Bytes({0x44, 0x01, 0x03}), "fan mode set: high is 44 01 03");
    Check(ZWaveCC::ThermostatFanModeSet(5, true) == Bytes({0x44, 0x01, 0x85}), "fan mode set: off keeps the mode in the low bits");
    Check(ZWaveCC::ThermostatFanModeFromName("ON") == 1 && ZWaveCC::ThermostatFanModeFromName("autoHigh") == 2 &&
              ZWaveCC::ThermostatFanModeFromName("off") == -1,
          "fan mode names: on is low, any case; off is a flag, not a mode");
    Check(ZWaveCC::ThermostatModeFromName("AutoChangeover") == 10, "thermostat mode names in any case");
    {
        ZWaveCC::Report r;
        Check(ZWaveCC::ParseReport({0x44, 0x03, 0x83}, r) && r.What == ZWaveCC::Report::Kind::FanMode &&
                  r.Mode == 3 && r.Off,
              "fan mode report: high, switched off");
        Check(ZWaveCC::ParseReport({0x44, 0x05, 0x2B}, r) && r.What == ZWaveCC::Report::Kind::ModesSupported &&
                  r.Modes == Bytes({0, 1, 3, 5}),
              "fan modes supported: auto, low, high, medium");
        Check(ZWaveCC::ParseReport({0x40, 0x05, 0x0F, 0x08}, r) && r.What == ZWaveCC::Report::Kind::ModesSupported &&
                  r.Modes == Bytes({0, 1, 2, 3, 11}),
              "thermostat modes supported across two bitmask bytes");
        Check(ZWaveCC::ParseReport({0x45, 0x03, 0x02}, r) && r.What == ZWaveCC::Report::Kind::FanState &&
                  ZWaveCC::ThermostatFanStateName(static_cast<uint8_t>(r.Mode)) == "runningHigh",
              "fan state report: running high");
    }

    // ---- configuration properties (version 3 and 4) ----
    Check(ZWaveCC::ConfigurationPropertiesGet(0x0102) == Bytes({0x70, 0x0E, 0x01, 0x02}), "properties get: 70 0E MSB LSB");
    {
        ZWaveCC::Report r;
        Check(ZWaveCC::ParseReport({0x70, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x03}, r) &&
                  r.What == ZWaveCC::Report::Kind::ConfigProperties && r.Size == 0 && r.NextParameter == 3,
              "properties of parameter 0: no such parameter, the first is 3");
        Check(ZWaveCC::ParseReport({0x70, 0x0F, 0x00, 0x03, 0x01, 0x80, 0x7F, 0x32, 0x00, 0x07, 0x01}, r) &&
                  r.ParameterNumber == 3 && r.Size == 1 && r.Format == 0 && r.MinValue == -128 && r.MaxValue == 127 &&
                  r.DefaultValue == 50 && r.NextParameter == 7 && r.Advanced && !r.ReadOnly,
              "properties: signed byte -128..127, default 50, advanced, next 7");
        Check(ZWaveCC::ParseReport({0x70, 0x0F, 0x00, 0x07, 0x0A, 0x00, 0x00, 0xFF, 0xFF, 0x01, 0x2C, 0x00, 0x0C}, r) &&
                  r.Format == 1 && r.Size == 2 && r.MinValue == 0 && r.MaxValue == 65535 && r.DefaultValue == 300 &&
                  r.NextParameter == 12 && !r.Advanced,
              "properties: unsigned 16 bits read as 0..65535 (version 3, no last byte)");
        Check(ZWaveCC::ParseReport({0x70, 0x0F, 0x00, 0x0C, 0x51, 0x00, 0x02, 0x01, 0x00, 0x00}, r) && r.ReadOnly &&
                  r.Format == 2 && r.NextParameter == 0,
              "properties: a read-only list, the last parameter");
        Check(!ZWaveCC::ParseReport({0x70, 0x0F, 0x00, 0x07, 0x0A, 0x00, 0x00}, r), "properties: a short report is refused");
        Check(ZWaveCC::ParseReport({0x70, 0x0B, 0x00, 0x03, 0x01, 'L', 'E', 'D', ' '}, r) &&
                  r.What == ZWaveCC::Report::Kind::ConfigName && r.ParameterNumber == 3 && r.Text == "LED " &&
                  r.ReportsToFollow == 1,
              "name report: the first of two parts");
    }
}

#ifdef ZWAVE_TEST_HAS_PTY

// A controller with five nodes: itself (1), a mains-powered binary switch
// (2), a battery temperature sensor (3) that sleeps, a thermostat with a fan
// and configuration parameters it can list (4), and a switch that has failed
// (5), which a dimmer replaces when ReplaceFailedNode is asked.
class FakeStick {
public:
    bool Start(std::string& slaveName) {
        int slave = -1;
        char name[256] = {};
        if (openpty(&master, &slave, name, nullptr, nullptr) != 0) return false;
        // The backend opens the slave by name; this end only keeps it alive
        // until then.
        slaveName = name;
        keepSlave = slave;
        thread = std::thread([this] { Loop(); });
        return true;
    }
    void Stop() {
        stop = true;
        if (thread.joinable()) thread.join();
        if (keepSlave >= 0) close(keepSlave);
        if (master >= 0) close(master);
    }

    // Something a node sends on its own, as the stick hands it to the host.
    void FromNode(uint8_t node, const Bytes& command) {
        Bytes payload{0x00, node, static_cast<uint8_t>(command.size())};
        payload.insert(payload.end(), command.begin(), command.end());
        Send(ZWaveSerial::FrameType::Request, ZWaveSerial::Function::ApplicationCommandHandler, payload);
    }

    bool SwitchOn() {
        std::lock_guard<std::mutex> lock(mutex);
        return switchOn;
    }
    bool Replaced() {
        std::lock_guard<std::mutex> lock(mutex);
        return replaced;
    }
    bool Received(uint8_t node, const Bytes& command) {
        std::lock_guard<std::mutex> lock(mutex);
        for (const auto& [to, sent] : delivered) {
            if (to == node && sent == command) return true;
        }
        return false;
    }
    size_t DeliveredTo(uint8_t node) {
        std::lock_guard<std::mutex> lock(mutex);
        size_t count = 0;
        for (const auto& entry : delivered) count += entry.first == node;
        return count;
    }

private:
    void Send(ZWaveSerial::FrameType type, uint8_t function, const Bytes& payload) {
        const Bytes frame = ZWaveSerial::Encode(type, function, payload);
        std::lock_guard<std::mutex> lock(writeMutex);
        (void)!write(master, frame.data(), frame.size());
    }
    void Respond(uint8_t function, const Bytes& payload) { Send(ZWaveSerial::FrameType::Response, function, payload); }

    // Something to do a moment from now, on this thread (a person pressing
    // the new device's button).
    void Later(int ms, std::function<void()> what) {
        later.emplace_back(std::chrono::steady_clock::now() + std::chrono::milliseconds(ms), std::move(what));
    }
    void RunDue() {
        const auto now = std::chrono::steady_clock::now();
        for (size_t i = 0; i < later.size();) {
            if (later[i].first <= now) {
                auto what = std::move(later[i].second);
                later.erase(later.begin() + static_cast<std::ptrdiff_t>(i));
                what();
            } else {
                ++i;
            }
        }
    }

    // What the thermostat (node 4) answers.
    void Thermostat(const Bytes& c) {
        if (c.size() < 2) return;
        if (c == Bytes({0x40, 0x02})) FromNode(4, {0x40, 0x03, thermostatMode});
        if (c == Bytes({0x40, 0x04})) FromNode(4, {0x40, 0x05, 0x4F});   // off, heat, cool, auto, fan
        if (c[0] == 0x40 && c[1] == 0x01 && c.size() >= 3) thermostatMode = c[2] & 0x1F;
        if (c == Bytes({0x44, 0x02})) FromNode(4, {0x44, 0x03, static_cast<uint8_t>((fanOff ? 0x80 : 0x00) | fanMode)});
        if (c == Bytes({0x44, 0x04})) FromNode(4, {0x44, 0x05, 0x2B});   // auto, low, high, medium
        if (c[0] == 0x44 && c[1] == 0x01 && c.size() >= 3) {
            fanMode = c[2] & 0x0F;
            fanOff = (c[2] & 0x80) != 0;
        }
        if (c == Bytes({0x45, 0x02})) FromNode(4, {0x45, 0x03, 0x01});
        if (c[0] != 0x70) return;
        const uint16_t parameter = c.size() >= 4 ? static_cast<uint16_t>((c[2] << 8) | c[3]) : 0;
        if (c[1] == 0x0E) {   // properties: 0 points at 3, then 3, 7, 12
            if (parameter == 0) FromNode(4, {0x70, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x03});
            if (parameter == 3) FromNode(4, {0x70, 0x0F, 0x00, 0x03, 0x01, 0x00, 0x63, 0x32, 0x00, 0x07, 0x00});
            if (parameter == 7) FromNode(4, {0x70, 0x0F, 0x00, 0x07, 0x0A, 0x00, 0x00, 0xFF, 0xFF, 0x01, 0x2C, 0x00, 0x0C, 0x00});
            if (parameter == 12) FromNode(4, {0x70, 0x0F, 0x00, 0x0C, 0x51, 0x00, 0x02, 0x01, 0x00, 0x00, 0x01});
        }
        auto text = [&](uint8_t command, uint8_t follow, const std::string& part) {
            Bytes r = {0x70, command, 0x00, static_cast<uint8_t>(parameter), follow};
            r.insert(r.end(), part.begin(), part.end());
            FromNode(4, r);
        };
        if (c[1] == 0x0A) {   // names, the first in two parts
            if (parameter == 3) { text(0x0B, 1, "LED "); text(0x0B, 0, "brightness"); }
            if (parameter == 7) text(0x0B, 0, "Auto-off delay");
            if (parameter == 12) text(0x0B, 0, "Operating mode");
        }
        if (c[1] == 0x0C) {   // help texts
            if (parameter == 3) text(0x0D, 0, "0 is off, 99 is full");
            if (parameter == 7) text(0x0D, 0, "Seconds");
            if (parameter == 12) text(0x0D, 0, "Set at the factory");
        }
        if (c[1] == 0x04 && c.size() >= 5 && c[2] == 3) ledBrightness = c[4];   // Set, one byte
        if (c[1] == 0x05 && c.size() >= 3) {   // values; 60000 needs the unsigned reading
            if (c[2] == 3) FromNode(4, {0x70, 0x06, 0x03, 0x01, ledBrightness});
            if (c[2] == 7) FromNode(4, {0x70, 0x06, 0x07, 0x02, 0xEA, 0x60});
            if (c[2] == 12) FromNode(4, {0x70, 0x06, 0x0C, 0x01, 0x02});
        }
    }

    void Loop() {
        ZWaveSerial::Reader reader;
        uint8_t buffer[256];
        while (!stop) {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(master, &set);
            timeval tv{0, 50000};
            RunDue();
            if (select(master + 1, &set, nullptr, nullptr, &tv) <= 0) continue;
            const ssize_t n = read(master, buffer, sizeof buffer);
            if (n <= 0) continue;
            for (const auto& event : reader.Feed(buffer, static_cast<size_t>(n))) {
                if (event.Kind == ZWaveSerial::EventKind::BadChecksum) {
                    const uint8_t nak = ZWaveSerial::kNak;
                    std::lock_guard<std::mutex> lock(writeMutex);
                    (void)!write(master, &nak, 1);
                }
                if (event.Kind != ZWaveSerial::EventKind::Frame) continue;
                {
                    const uint8_t ack = ZWaveSerial::kAck;
                    std::lock_guard<std::mutex> lock(writeMutex);
                    (void)!write(master, &ack, 1);
                }
                Handle(event.Data);
            }
        }
    }

    void Handle(const ZWaveSerial::Frame& frame) {
        namespace F = ZWaveSerial::Function;
        const Bytes& p = frame.Payload;
        switch (frame.Function) {
            case F::GetVersion: {
                Bytes r = {'Z', '-', 'W', 'a', 'v', 'e', ' ', '6', '.', '0', '7', 0x00, 0x01};
                Respond(F::GetVersion, r);
                return;
            }
            case F::MemoryGetId: Respond(F::MemoryGetId, {0xC0, 0xFF, 0xEE, 0x01, 0x01}); return;
            case F::GetCapabilities: {
                Bytes r = {0x01, 0x02, 0x00, 0x86, 0x00, 0x01, 0x00, 0x5A};
                r.resize(8 + 32, 0xFF);
                Respond(F::GetCapabilities, r);
                return;
            }
            case F::GetControllerCapabilities: Respond(F::GetControllerCapabilities, {0x08}); return;
            case F::GetInitData: {
                Bytes r = {0x05, 0x08, 29};
                Bytes mask(29, 0x00);
                mask[0] = 0x1F;   // nodes 1 to 5
                r.insert(r.end(), mask.begin(), mask.end());
                r.push_back(0x05);
                r.push_back(0x00);
                Respond(F::GetInitData, r);
                return;
            }
            case F::GetNodeProtocolInfo: {
                const uint8_t node = p.empty() ? 0 : p[0];
                // Capability (bit 7 listening, bit 6 routing), security, reserved, basic, generic, specific.
                if (node == 2) Respond(F::GetNodeProtocolInfo, {0xD3, 0x16, 0x00, 0x04, 0x10, 0x01});
                else if (node == 3) Respond(F::GetNodeProtocolInfo, {0x53, 0x1C, 0x00, 0x04, 0x21, 0x01});
                else if (node == 4) Respond(F::GetNodeProtocolInfo, {0xD3, 0x16, 0x00, 0x04, 0x08, 0x06});
                else if (node == 5 && !Replaced()) Respond(F::GetNodeProtocolInfo, {0xD3, 0x16, 0x00, 0x04, 0x10, 0x01});
                else if (node == 5) Respond(F::GetNodeProtocolInfo, {0xD3, 0x16, 0x00, 0x04, 0x11, 0x01});
                else Respond(F::GetNodeProtocolInfo, {0xD3, 0x16, 0x00, 0x02, 0x02, 0x07});
                return;
            }
            case F::IsFailedNode: {
                const uint8_t node = p.empty() ? 0 : p[0];
                Respond(F::IsFailedNode, {static_cast<uint8_t>(node == 5 && !Replaced() ? 0x01 : 0x00)});
                return;
            }
            case F::ReplaceFailedNode: {
                // Started (0); ready for the new device (3); a moment later
                // somebody presses its button and it has the id (4).
                if (p.size() < 2) return;
                const uint8_t callbackId = p[1];
                if (p[0] != 5) {   // it answers: not failed, nothing to replace (0)
                    Respond(F::ReplaceFailedNode, {0x00});
                    Send(ZWaveSerial::FrameType::Request, F::ReplaceFailedNode, {callbackId, 0x00});
                    return;
                }
                Respond(F::ReplaceFailedNode, {0x00});
                Send(ZWaveSerial::FrameType::Request, F::ReplaceFailedNode, {callbackId, 0x03});
                Later(300, [this, callbackId] {
                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        replaced = true;
                    }
                    Send(ZWaveSerial::FrameType::Request, ZWaveSerial::Function::ReplaceFailedNode, {callbackId, 0x04});
                });
                return;
            }
            case F::GetRoutingInfo: {
                Bytes r(29, 0x00);
                r[0] = 0x07;
                Respond(F::GetRoutingInfo, r);
                return;
            }
            case F::RequestNodeInfo: {
                const uint8_t node = p.empty() ? 0 : p[0];
                Respond(F::RequestNodeInfo, {0x01});
                if (node == 5 && !Replaced()) {   // gone: the request fails
                    Send(ZWaveSerial::FrameType::Request, F::ApplicationUpdate, {0x81, node, 0x00});
                    return;
                }
                Bytes classes;
                uint8_t generic = 0x21, specific = 0x01;
                if (node == 2) { classes = {0x5E, 0x25, 0x72, 0x86, 0x85}; generic = 0x10; }
                else if (node == 3) classes = {0x5E, 0x31, 0x80, 0x84, 0x85, 0x72};
                else if (node == 4) { classes = {0x5E, 0x40, 0x43, 0x44, 0x45, 0x31, 0x70, 0x72, 0x86}; generic = 0x08; specific = 0x06; }
                else if (node == 5) { classes = {0x5E, 0x26, 0x72, 0x86}; generic = 0x11; }
                Bytes update = {0x84, node, static_cast<uint8_t>(3 + classes.size()), 0x04, generic, specific};
                update.insert(update.end(), classes.begin(), classes.end());
                Send(ZWaveSerial::FrameType::Request, F::ApplicationUpdate, update);
                return;
            }
            case F::SendData: {
                if (p.size() < 4) return;
                const uint8_t node = p[0];
                const size_t length = p[1];
                if (p.size() < 2 + length + 2) return;
                const Bytes command(p.begin() + 2, p.begin() + 2 + static_cast<std::ptrdiff_t>(length));
                const uint8_t callbackId = p[2 + length + 1];
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    delivered.emplace_back(node, command);
                    if (node == 2 && command.size() >= 3 && command[0] == 0x25 && command[1] == 0x01) {
                        switchOn = command[2] != 0;
                    }
                }
                Respond(F::SendData, {0x01});
                // A failed node does not acknowledge (transmit status 1).
                const uint8_t status = node == 5 && !Replaced() ? 0x01 : 0x00;
                Send(ZWaveSerial::FrameType::Request, F::SendData, {callbackId, status, 0x00, 0x02});
                if (status != 0) return;
                if (node == 4) Thermostat(command);
                // What the node answers to a Get.
                if (node == 2 && command == Bytes({0x25, 0x02})) FromNode(2, {0x25, 0x03, static_cast<uint8_t>(SwitchOn() ? 0xFF : 0x00)});
                if (command == Bytes({0x72, 0x04})) FromNode(node, {0x72, 0x05, 0x00, 0x86, 0x00, 0x03, 0x00, 0x06});
                if (node == 3 && command == Bytes({0x80, 0x02})) FromNode(3, {0x80, 0x03, 0x5A});
                return;
            }
            default:
                Respond(frame.Function, {0x00});
                return;
        }
    }

    int master = -1;
    int keepSlave = -1;
    std::thread thread;
    std::atomic<bool> stop{false};
    std::mutex writeMutex;
    std::mutex mutex;
    bool switchOn = false;
    bool replaced = false;
    std::vector<std::pair<uint8_t, Bytes>> delivered;
    // The thermostat's state; only the stick's own thread touches these.
    uint8_t thermostatMode = 0x01;
    uint8_t fanMode = 0x00;
    uint8_t ledBrightness = 0x32;   // node 4's parameter 3
    bool fanOff = false;
    std::vector<std::pair<std::chrono::steady_clock::time_point, std::function<void()>>> later;
};

static const ZWaveValue* FindValue(const ZWaveNode& node, ZWaveCommandClass cc, uint16_t index) {
    for (const auto& [id, value] : node.Values) {
        if (value.CommandClass == cc && value.Index == index) return &value;
    }
    return nullptr;
}

static bool WaitFor(const std::function<bool()>& condition, int ms = 5000) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end) {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return condition();
}

static void EndToEndTests() {
    FakeStick stick;
    std::string port;
    if (!stick.Start(port)) {
        Check(false, "a pseudo terminal for the fake controller");
        return;
    }
    // Security keys, should any be made, go to a directory of the test's own.
    namespace fs = std::filesystem;
    const fs::path keys = fs::temp_directory_path() / ("ultracanvas-zwave-serial-test-" + std::to_string(::getpid()));
    // What the controller state callback said; outlives the backend.
    std::mutex stateMutex;
    std::vector<std::string> states;
    {
        ZWaveProtocol zwave;
        zwave.SetUserPath(PathToUtf8(keys));
        zwave.SetControllerPath(port);
        Check(zwave.IsHardwareAvailable(), "the chosen port counts as hardware");
        Check(zwave.Initialize(), "Initialize talks to the controller");
        Check(zwave.GetOpenPort() == port, "the controller is open on the chosen port");

        const auto devices = zwave.GetPairedDevices();
        Check(devices.size() == 4, "four devices: the controller itself is not one");
        const std::string switchId = "zwave-c0ffee01-2";
        const std::string sensorId = "zwave-c0ffee01-3";

        Check(WaitFor([&] {
                  ZWaveNode node;
                  return zwave.CopyNode(2, node) && node.IsReady && node.ManufacturerId == 0x0086;
              }),
              "node 2 is interviewed: node information and manufacturer");

        auto device = std::dynamic_pointer_cast<ISmartSwitch>(zwave.GetDevice(switchId));
        Check(device != nullptr, "node 2 is a switch device");
        if (device) {
            Check(device->GetCategory() == SmartHomeDeviceCategory::Switch, "a binary switch without a meter is a Switch");
            Check(device->TurnOn(), "TurnOn is acknowledged");
            Check(stick.Received(2, {0x25, 0x01, 0xFF}) && stick.SwitchOn(), "the stick sent 25 01 FF to node 2");
            Check(device->IsOn(), "the switch reads on");

            // Somebody switches it off at the wall; the node reports to its lifeline.
            stick.FromNode(2, {0x25, 0x03, 0x00});
            Check(WaitFor([&] { return !device->IsOn(); }), "a report from the node turns it off in the home");
        }

        auto sensor = std::dynamic_pointer_cast<ISmartSensor>(zwave.GetDevice(sensorId));
        Check(sensor != nullptr, "node 3 is a sensor device");
        if (sensor) {
            stick.FromNode(3, {0x31, 0x05, 0x01, 0x22, 0x00, 0xD7});
            Check(WaitFor([&] {
                      return sensor->GetSensorType() == SmartHomeSensorType::Temperature && Near(sensor->GetValue(), 21.5);
                  }),
                  "the sleeping sensor's report reads 21.5 °C");
            Check(stick.DeliveredTo(3) == 0, "nothing is sent to a sleeping node");

            // It wakes: it is read, then told to go back to sleep.
            stick.FromNode(3, {0x84, 0x07});
            Check(WaitFor([&] { return stick.Received(3, {0x84, 0x08}); }, 10000),
                  "after its wake-up the node is sent No More Information");
            Check(WaitFor([&] { return sensor->GetBatteryLevel() == 90; }), "its battery was read while awake (90 %)");
        }

        // ---- a thermostat with a fan ----
        Check(WaitFor([&] {
                  ZWaveNode node;
                  return zwave.CopyNode(4, node) && node.IsReady;
              }),
              "node 4, the thermostat, is interviewed");
        auto thermostat = std::dynamic_pointer_cast<ISmartThermostat>(zwave.GetDevice("zwave-c0ffee01-4"));
        Check(thermostat != nullptr, "node 4 is a thermostat device");
        if (thermostat) {
            Check(WaitFor([&] {
                      return thermostat->GetSupportedModes() == std::vector<std::string>({"off", "heat", "cool", "auto", "fan"});
                  }),
                  "its modes are the ones it listed: off, heat, cool, auto, fan");
            Check(WaitFor([&] { return thermostat->GetMode() == "heat" && thermostat->GetFanMode() == "auto"; }),
                  "it reads heat, fan on auto");
            // It has sent no temperature yet: that is no reading, not 0 °C.
            Check(!thermostat->HasReading("temperature") && !thermostat->GetThermostatState().HasCurrentTemperature &&
                      !thermostat->HasReading("target"),
                  "before it reports, the thermostat has no temperature and no target");
            stick.FromNode(4, {0x31, 0x05, 0x01, 0x22, 0x00, 0xD7});
            Check(WaitFor([&] { return thermostat->HasReading("temperature"); }) &&
                      std::fabs(thermostat->GetCurrentTemperature() - 21.5f) < 0.01f &&
                      thermostat->GetThermostatState().HasCurrentTemperature,
                  "once it reports 21.5 °C, it has a temperature");
            ZWaveNode node;
            const ZWaveValue* fan = zwave.CopyNode(4, node) ? FindValue(node, ZWaveCommandClass::ThermostatFanMode, 0) : nullptr;
            Check(fan && fan->ListItems == std::vector<std::string>({"auto", "low", "high", "medium"}),
                  "its fan modes are the ones it listed: auto, low, high, medium");
            Check(thermostat->SupportsCommand("setFanMode"), "a thermostat with a fan takes setFanMode");

            Check(thermostat->SetFanMode("high"), "SetFanMode(high) is sent");
            Check(stick.Received(4, {0x44, 0x01, 0x03}), "the stick sent 44 01 03 to node 4");
            Check(WaitFor([&] { return thermostat->GetFanMode() == "high"; }), "the fan reads high");
            Check(thermostat->SetFanMode("Off"), "SetFanMode(Off) is sent");
            Check(stick.Received(4, {0x44, 0x01, 0x83}), "off keeps high underneath: 44 01 83");
            Check(WaitFor([&] { return thermostat->GetFanMode() == "off"; }), "the fan reads off");
            Check(!thermostat->SetFanMode("sideways"), "a fan mode name that does not exist is refused");
            Check(zwave.SendCommand("zwave-c0ffee01-4", "setFanMode", {{"mode", "medium"}}) &&
                      stick.Received(4, {0x44, 0x01, 0x05}),
                  "setFanMode medium through SendCommand: 44 01 05");
            Check(WaitFor([&] { return zwave.CopyNode(4, node) && FindValue(node, ZWaveCommandClass::ThermostatFanState, 0) &&
                                       FindValue(node, ZWaveCommandClass::ThermostatFanState, 0)->ListItems.size() == 1 &&
                                       FindValue(node, ZWaveCommandClass::ThermostatFanState, 0)->ListItems[0] == "running"; }),
                  "the fan state reads running");
        }

        // ---- every configuration parameter the thermostat lists ----
        Check(!zwave.RequestAllConfigParams(2), "a node without Configuration has no parameters to list");
        Check(zwave.RequestAllConfigParams(4), "the walk over node 4's parameters starts");
        auto parameter = [&](uint16_t index) -> ZWaveValue {
            ZWaveNode node;
            if (!zwave.CopyNode(4, node)) return {};
            const ZWaveValue* v = FindValue(node, ZWaveCommandClass::Configuration, index);
            return v ? *v : ZWaveValue{};
        };
        Check(WaitFor([&] { return parameter(12).IsSet && parameter(12).Help == "Set at the factory"; }, 15000),
              "the walk reaches the last parameter, 12");
        Check(stick.Received(4, {0x70, 0x0E, 0x00, 0x00}), "it began with Properties Get 0");
        {
            const ZWaveValue p3 = parameter(3);
            Check(p3.Label == "LED brightness" && p3.IntValue == 50 && p3.HasRange && p3.MinValue == 0 &&
                      p3.MaxValue == 99 && p3.DefaultValue == 50 && p3.Help == "0 is off, 99 is full" &&
                      p3.Genre == ZWaveValueGenre::Config,
                  "parameter 3: its name in two parts, 50 of 0..99, its help text");
            const ZWaveValue p7 = parameter(7);
            Check(p7.Label == "Auto-off delay" && p7.IntValue == 60000 && p7.MaxValue == 65535,
                  "parameter 7: unsigned, so EA 60 reads 60000");
            const ZWaveValue p12 = parameter(12);
            Check(p12.Label == "Operating mode" && p12.ReadOnly && p12.IntValue == 2, "parameter 12: read-only, 2");
            Check(!stick.Received(4, {0x70, 0x0E, 0x00, 0x0D}), "the walk stops where the node said it ends");
        }

        // ---- the same through the facade's names ----
        {
            const std::string id = "zwave-c0ffee01-4";
            Check(WaitFor([&] { return !zwave.IsReadingDeviceParameters(id); }), "the walk is over");
            auto params = zwave.GetDeviceParameters(id);
            Check(params.size() == 3 && params[0].Number == 3 && params[1].Number == 7 && params[2].Number == 12,
                  "GetDeviceParameters: 3, 7 and 12, in order");
            if (params.size() == 3) {
                Check(params[0].Name == "LED brightness" && params[0].Info == "0 is off, 99 is full" &&
                          params[0].HasValue && params[0].Value == 50 && params[0].HasRange && params[0].Min == 0 &&
                          params[0].Max == 99 && params[0].Default == 50 && !params[0].ReadOnly,
                      "parameter 3 as the facade gives it");
                Check(params[1].Value == 60000 && params[2].ReadOnly, "60000, unsigned; 12 read-only");
            }
            {
                auto device = zwave.GetDevice(id);
                const auto caps = device ? device->GetDeviceInfo().Capabilities : std::vector<std::string>{};
                Check(std::find(caps.begin(), caps.end(), "settings") != caps.end(), "the thermostat is tagged \"settings\"");
            }
            Check(!zwave.SetDeviceParameter(id, 3, 100), "a value past the parameter's range is refused");
            Check(!zwave.SetDeviceParameter(id, 12, 1), "a read-only parameter is refused");
            Check(!zwave.SetDeviceParameter("zwave-c0ffee01-2", 3, 1), "a node without Configuration is refused");
            Check(zwave.SetDeviceParameter(id, 3, 20), "LED brightness 20");
            Check(WaitFor([&] { return stick.Received(4, {0x70, 0x04, 0x03, 0x01, 0x14}); }),
                  "Configuration Set 3, one byte, 20");
            Check(WaitFor([&] { auto p = zwave.GetDeviceParameters(id); return !p.empty() && p[0].Value == 20; }),
                  "read back: 20");
            Check(zwave.RefreshDeviceParameters(id, 7) && WaitFor([&] { return stick.Received(4, {0x70, 0x05, 0x07}); }),
                  "one parameter read by its number");
            Check(!zwave.RefreshDeviceParameters(id, 256), "a number past 255 is refused");
            Check(!zwave.IsDeviceFailed(id) && zwave.IsDeviceFailed("zwave-c0ffee01-5"), "node 5 failed, node 4 not");
        }

        // ---- a failed node replaced by a new device ----
        {
            ZWaveNode old;
            Check(zwave.CopyNode(5, old) && old.IsFailed, "node 5 is failed");
            zwave.SetOnControllerState([&](ZWaveControllerState, const std::string& message) {
                std::lock_guard<std::mutex> lock(stateMutex);
                states.push_back(message);
            });
            Check(!zwave.ReplaceFailedNode(2), "a node the controller will not replace is refused");
            Check(zwave.ReplaceFailedDevice("zwave-c0ffee01-5"), "the controller waits for the new device");
            Check(WaitFor([&] {
                      ZWaveNode node;
                      return zwave.CopyNode(5, node) && node.IsReady && !node.IsFailed && node.GenericType == 0x11 &&
                             node.CommandClasses.count(ZWaveCommandClass::SwitchMultilevel) > 0;
                  }, 10000),
                  "node 5 is now the dimmer, interviewed under the same id");
            auto light = zwave.GetDevice("zwave-c0ffee01-5");
            Check(light && light->GetCategory() == SmartHomeDeviceCategory::Light, "its device object is a light now");
            Check(WaitFor([&] {
                      std::lock_guard<std::mutex> lock(stateMutex);
                      return std::find(states.begin(), states.end(), "Device replaced") != states.end();
                  }),
                  "the controller state says the device was replaced");
        }
        zwave.Shutdown();
    }
    stick.Stop();
    std::error_code ec;
    fs::remove_all(keys, ec);
}

#endif

int main() {
    CodecTests();
#ifdef ZWAVE_TEST_HAS_PTY
    EndToEndTests();
#else
    std::printf("skip the fake controller: no pseudo terminal on this platform\n");
#endif
    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
