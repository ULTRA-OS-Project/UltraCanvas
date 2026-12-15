// protocols/ZWave/serialapi/ZWaveSerialApi.h
// The host side of the Z-Wave Serial API: one conversation with a controller
// stick over a serial port.
//
// What the guide asks of a host, and this class does:
//   * every data frame is answered at once with ACK (or NAK when damaged);
//   * a frame sent is repeated when no ACK comes within 1.6 s, or a NAK or a
//     CAN comes back, at most three times, 100 ms and then 1.1 s apart;
//   * a request waits for the controller's Response of the same function;
//   * a request that carries a callback id waits for the controller's later
//     Request with that id (SEND_DATA's transmit report, for example);
//   * everything else the controller says (a node's report, a node's
//     information frame, inclusion progress) goes to the unsolicited handler.
//
// Host requests are one at a time: Request() holds a lock for the whole
// exchange, which is what a Serial API controller expects.
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include "ZWaveSerialFrame.h"
#include "ZWaveSerialPort.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveSerial {

// Called on the receive thread. It must not block or call back into the
// controller: queue the frame and handle it elsewhere.
using OnUnsolicited = std::function<void(const Frame&)>;
// Called on the receive thread when the port goes away.
using OnPortLost = std::function<void(const std::string& reason)>;

struct ControllerInfo {
    std::string Library;            // "Z-Wave 7.18"
    uint8_t LibraryType = 0;        // 1 static controller, 7 bridge controller...
    uint32_t HomeId = 0;
    uint8_t NodeId = 0;
    uint8_t ApiVersion = 0, ApiRevision = 0;
    uint16_t Manufacturer = 0, ProductType = 0, ProductId = 0;
    uint8_t Capabilities = 0;       // GET_CONTROLLER_CAPABILITIES
    std::vector<uint8_t> Nodes;     // node ids the controller knows, its own included
};

class Controller {
public:
    Controller() = default;
    ~Controller();
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;

    void SetOnUnsolicited(OnUnsolicited callback) { onUnsolicited = std::move(callback); }
    void SetOnPortLost(OnPortLost callback) { onPortLost = std::move(callback); }

    // Opens the port and asks for the controller's version with short
    // timeouts: a port with something else on it (a Zigbee stick, a modem)
    // fails in about half a second.
    bool Open(const std::string& port, std::string& error);
    void Close();
    bool IsOpen() const { return open; }
    std::string Port() const { return portName; }

    // A request and its Response. The response payload goes to `response`.
    bool Request(uint8_t function, const std::vector<uint8_t>& payload, std::vector<uint8_t>* response,
                 int responseTimeoutMs = 1600);

    // A request whose last payload byte is a callback id, which this fills
    // in. With `expectResponse` the Response is read first (and its first byte
    // must be non-zero, the controller's "accepted"); then the controller's
    // Request carrying the id is awaited and its payload goes to `callback`.
    bool RequestWithCallback(uint8_t function, std::vector<uint8_t> payload, bool expectResponse,
                             std::vector<uint8_t>* callback, int callbackTimeoutMs);

    // A request that gets no Response and whose callbacks, if any, arrive
    // through the unsolicited handler (inclusion and exclusion work so).
    // Returns the callback id it used, 0 when the frame was not acknowledged.
    uint8_t Send(uint8_t function, std::vector<uint8_t> payload, bool withCallbackId);

    // The startup questions: version, home id, node list, capabilities.
    bool ReadInfo(ControllerInfo& info);

    std::string LastError() const;

    struct Stats {
        uint64_t FramesSent = 0;
        uint64_t FramesReceived = 0;
        uint64_t Retransmissions = 0;
        uint64_t BadChecksums = 0;
        uint64_t Cancelled = 0;
    };
    Stats GetStats() const;

private:
    bool Transmit(const std::vector<uint8_t>& frame);   // until ACK, with retries
    bool WaitFor(uint8_t function, FrameType type, int callbackId, std::vector<uint8_t>* payload,
                 int timeoutMs);
    uint8_t NextCallbackId();
    void ReceiveLoop();
    void Handle(const Event& event);
    void SetError(const std::string& message);

    SerialPort port;
    std::string portName;
    std::atomic<bool> open{false};
    std::atomic<bool> running{false};
    std::thread receiveThread;
    Reader reader;

    std::mutex requestMutex;   // one host exchange at a time
    std::mutex writeMutex;     // ACKs from the receive thread interleave with frames

    // What the exchange in progress is waiting for, and what arrived.
    std::mutex stateMutex;
    std::condition_variable stateChanged;
    enum class LineReply { Pending, Ack, Nak, Can };
    LineReply lineReply = LineReply::Pending;
    bool waiting = false;
    uint8_t waitFunction = 0;
    FrameType waitType = FrameType::Response;
    int waitCallbackId = -1;
    bool waitDone = false;
    bool waitFailed = false;   // the controller refused: no callback will come
    std::vector<uint8_t> waitPayload;

    uint8_t callbackId = 0;
    int ackTimeoutMs = 1600;
    int attempts = 3;

    mutable std::mutex errorMutex;
    std::string lastError;
    mutable std::mutex statsMutex;
    Stats stats;

    OnUnsolicited onUnsolicited;
    OnPortLost onPortLost;
};

}  // namespace ZWaveSerial
}  // namespace SmartHome
}  // namespace UltraCanvas
