// SmartHome/tests/ZWaveSerialTest.cpp
// Exercises the in-tree Z-Wave Serial API without a stick.
//
// Two halves. The first is byte layouts: frame checksums, the frame reader,
// command class encoders and report parsing, each against values worked out
// from the Z-Wave specifications rather than against the code's own output.
// The second runs the whole backend against a fake controller on a pseudo
// terminal: start-up, the node list, an interview, a switch command, a report
// a node sends on its own, and a sleeping node's wake-up. A pseudo terminal
// is POSIX, so on Windows only the first half runs.
//
// Author: UltraCanvas Framework

#include "UltraCanvasPathUtf8.h"
#include "ZWaveCommandClasses.h"
#include "ZWaveProtocol.h"
#include "ZWaveSerialFrame.h"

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
}

#ifdef ZWAVE_TEST_HAS_PTY

// A controller with three nodes: itself (1), a mains-powered binary switch
// (2) and a battery temperature sensor (3) that sleeps.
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

    void Loop() {
        ZWaveSerial::Reader reader;
        uint8_t buffer[256];
        while (!stop) {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(master, &set);
            timeval tv{0, 50000};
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
                mask[0] = 0x07;   // nodes 1, 2 and 3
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
                else Respond(F::GetNodeProtocolInfo, {0xD3, 0x16, 0x00, 0x02, 0x02, 0x07});
                return;
            }
            case F::IsFailedNode: Respond(F::IsFailedNode, {0x00}); return;
            case F::GetRoutingInfo: {
                Bytes r(29, 0x00);
                r[0] = 0x07;
                Respond(F::GetRoutingInfo, r);
                return;
            }
            case F::RequestNodeInfo: {
                const uint8_t node = p.empty() ? 0 : p[0];
                Respond(F::RequestNodeInfo, {0x01});
                Bytes classes;
                if (node == 2) classes = {0x5E, 0x25, 0x72, 0x86, 0x85};
                else if (node == 3) classes = {0x5E, 0x31, 0x80, 0x84, 0x85, 0x72};
                Bytes update = {0x84, node, static_cast<uint8_t>(3 + classes.size()), 0x04,
                                static_cast<uint8_t>(node == 2 ? 0x10 : 0x21), 0x01};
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
                Send(ZWaveSerial::FrameType::Request, F::SendData, {callbackId, 0x00, 0x00, 0x02});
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
    std::vector<std::pair<uint8_t, Bytes>> delivered;
};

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
    {
        ZWaveProtocol zwave;
        zwave.SetUserPath(PathToUtf8(keys));
        zwave.SetControllerPath(port);
        Check(zwave.IsHardwareAvailable(), "the chosen port counts as hardware");
        Check(zwave.Initialize(), "Initialize talks to the controller");
        Check(zwave.GetOpenPort() == port, "the controller is open on the chosen port");

        const auto devices = zwave.GetPairedDevices();
        Check(devices.size() == 2, "two devices: the controller itself is not one");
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
