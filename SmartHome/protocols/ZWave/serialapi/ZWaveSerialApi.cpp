// protocols/ZWave/serialapi/ZWaveSerialApi.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "ZWaveSerialApi.h"

namespace UltraCanvas {
namespace SmartHome {
namespace ZWaveSerial {

namespace {
constexpr int kBaudRate = 115200;
constexpr int kProbeTimeoutMs = 500;
constexpr int kFrameStallMs = 1500;   // the guide's byte timeout inside a frame
}  // namespace

Controller::~Controller() {
    Close();
}

std::string Controller::LastError() const {
    std::lock_guard<std::mutex> lock(errorMutex);
    return lastError;
}

void Controller::SetError(const std::string& message) {
    std::lock_guard<std::mutex> lock(errorMutex);
    lastError = message;
}

Controller::Stats Controller::GetStats() const {
    std::lock_guard<std::mutex> lock(statsMutex);
    return stats;
}

bool Controller::Open(const std::string& path, std::string& error) {
    Close();
    if (!port.Open(path, kBaudRate, error)) return false;
    portName = path;
    reader.Reset();
    running = true;
    open = true;
    receiveThread = std::thread(&Controller::ReceiveLoop, this);

    // A NAK first: a controller half way through a frame from an earlier host
    // drops it and starts clean.
    {
        const uint8_t nak = kNak;
        std::lock_guard<std::mutex> lock(writeMutex);
        port.Write(&nak, 1);
    }

    // Short timeouts and a single attempt while asking: most ports on a
    // computer have no controller behind them, and each one costs this long.
    ackTimeoutMs = kProbeTimeoutMs;
    attempts = 1;
    std::vector<uint8_t> version;
    const bool answered = Request(Function::GetVersion, {}, &version, kProbeTimeoutMs);
    ackTimeoutMs = 1600;
    attempts = 3;
    if (!answered) {
        error = "no Z-Wave controller answered on " + path;
        Close();
        return false;
    }
    return true;
}

void Controller::Close() {
    running = false;
    if (receiveThread.joinable() && receiveThread.get_id() != std::this_thread::get_id()) {
        receiveThread.join();
    }
    port.Close();
    open = false;
    std::lock_guard<std::mutex> lock(stateMutex);
    stateChanged.notify_all();
}

uint8_t Controller::NextCallbackId() {
    // 0 means "no callback" to the controller, so the ids run 1-255.
    std::lock_guard<std::mutex> lock(stateMutex);
    callbackId = static_cast<uint8_t>(callbackId == 255 ? 1 : callbackId + 1);
    return callbackId;
}

bool Controller::Transmit(const std::vector<uint8_t>& frame) {
    for (int attempt = 0; attempt < attempts; ++attempt) {
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            lineReply = LineReply::Pending;
        }
        bool written = false;
        {
            std::lock_guard<std::mutex> lock(writeMutex);
            written = port.Write(frame.data(), frame.size());
        }
        if (!written) {
            SetError("could not write to " + portName);
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(statsMutex);
            ++stats.FramesSent;
            if (attempt > 0) ++stats.Retransmissions;
        }
        LineReply reply = LineReply::Pending;
        {
            std::unique_lock<std::mutex> lock(stateMutex);
            stateChanged.wait_for(lock, std::chrono::milliseconds(ackTimeoutMs),
                                  [this] { return lineReply != LineReply::Pending || !open; });
            reply = lineReply;
        }
        if (!open) return false;
        if (reply == LineReply::Ack) return true;
        if (reply == LineReply::Can) {
            std::lock_guard<std::mutex> lock(statsMutex);
            ++stats.Cancelled;
        }
        // NAK, CAN or silence: wait as the guide says, then send it again.
        if (attempt + 1 < attempts) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100 + 1000 * attempt));
        }
    }
    SetError("the controller on " + portName + " did not acknowledge a frame");
    return false;
}

bool Controller::WaitFor(uint8_t, FrameType, int, std::vector<uint8_t>* payload, int timeoutMs) {
    std::unique_lock<std::mutex> lock(stateMutex);
    const bool done = stateChanged.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                                            [this] { return waitDone || waitFailed || !open; });
    waiting = false;
    waitFailed = false;
    if (!done || !waitDone) return false;
    if (payload) *payload = std::move(waitPayload);
    waitPayload.clear();
    return true;
}

bool Controller::Request(uint8_t function, const std::vector<uint8_t>& payload, std::vector<uint8_t>* response,
                         int responseTimeoutMs) {
    if (!open) { SetError("the controller is not open"); return false; }
    std::lock_guard<std::mutex> exchange(requestMutex);
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        waiting = true;
        waitFunction = function;
        waitType = FrameType::Response;
        waitCallbackId = -1;
        waitDone = false;
        waitFailed = false;
        waitPayload.clear();
    }
    if (!Transmit(Encode(FrameType::Request, function, payload))) {
        std::lock_guard<std::mutex> lock(stateMutex);
        waiting = false;
        return false;
    }
    if (!WaitFor(function, FrameType::Response, -1, response, responseTimeoutMs)) {
        SetError("no response from the controller to function 0x" + std::to_string(function));
        return false;
    }
    return true;
}

bool Controller::RequestWithCallback(uint8_t function, std::vector<uint8_t> payload, bool expectResponse,
                                     std::vector<uint8_t>* callback, int callbackTimeoutMs) {
    if (!open) { SetError("the controller is not open"); return false; }
    std::lock_guard<std::mutex> exchange(requestMutex);
    const uint8_t id = NextCallbackId();
    payload.push_back(id);
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        waiting = true;
        waitFunction = function;
        // With a Response expected, Handle() takes it first and then moves the
        // wait on to the callback itself, so a callback that follows hard on
        // the Response's heels is not mistaken for unsolicited traffic.
        waitType = expectResponse ? FrameType::Response : FrameType::Request;
        waitCallbackId = id;
        waitDone = false;
        waitFailed = false;
        waitPayload.clear();
    }
    if (!Transmit(Encode(FrameType::Request, function, payload))) {
        std::lock_guard<std::mutex> lock(stateMutex);
        waiting = false;
        return false;
    }
    if (!WaitFor(function, FrameType::Request, id, callback, callbackTimeoutMs)) {
        SetError("no callback from the controller to function 0x" + std::to_string(function));
        return false;
    }
    return true;
}

uint8_t Controller::Send(uint8_t function, std::vector<uint8_t> payload, bool withCallbackId) {
    if (!open) { SetError("the controller is not open"); return 0; }
    std::lock_guard<std::mutex> exchange(requestMutex);
    uint8_t id = 0xFF;   // non-zero "sent" when there is no callback id
    if (withCallbackId) {
        id = NextCallbackId();
        payload.push_back(id);
    }
    return Transmit(Encode(FrameType::Request, function, payload)) ? id : 0;
}

bool Controller::ReadInfo(ControllerInfo& info) {
    info = ControllerInfo{};
    std::vector<uint8_t> r;
    if (Request(Function::GetVersion, {}, &r) && r.size() >= 13) {
        // Twelve bytes of zero-terminated text, then the library type.
        size_t end = 0;
        while (end < 12 && r[end] != 0) ++end;
        info.Library.assign(r.begin(), r.begin() + static_cast<std::ptrdiff_t>(end));
        info.LibraryType = r[12];
    }
    if (!Request(Function::MemoryGetId, {}, &r) || r.size() < 5) {
        SetError("the controller on " + portName + " did not give its home id");
        return false;
    }
    info.HomeId = (static_cast<uint32_t>(r[0]) << 24) | (static_cast<uint32_t>(r[1]) << 16) |
                  (static_cast<uint32_t>(r[2]) << 8) | r[3];
    info.NodeId = r[4];
    if (Request(Function::GetCapabilities, {}, &r) && r.size() >= 8) {
        info.ApiVersion = r[0];
        info.ApiRevision = r[1];
        info.Manufacturer = static_cast<uint16_t>((r[2] << 8) | r[3]);
        info.ProductType = static_cast<uint16_t>((r[4] << 8) | r[5]);
        info.ProductId = static_cast<uint16_t>((r[6] << 8) | r[7]);
    }
    if (Request(Function::GetControllerCapabilities, {}, &r) && !r.empty()) info.Capabilities = r[0];
    if (!Request(Function::GetInitData, {}, &r) || r.size() < 3) {
        SetError("the controller on " + portName + " did not list its nodes");
        return false;
    }
    // Version, capabilities, the node mask's length, the mask (bit 0 of the
    // first byte is node 1), then the chip.
    const size_t maskLength = r[2];
    for (size_t i = 0; i < maskLength && 3 + i < r.size(); ++i) {
        for (int bit = 0; bit < 8; ++bit) {
            if (r[3 + i] & (1 << bit)) info.Nodes.push_back(static_cast<uint8_t>(i * 8 + bit + 1));
        }
    }
    return true;
}

void Controller::Handle(const Event& event) {
    switch (event.Kind) {
        case EventKind::Ack:
        case EventKind::Nak:
        case EventKind::Can: {
            std::lock_guard<std::mutex> lock(stateMutex);
            lineReply = event.Kind == EventKind::Ack ? LineReply::Ack
                      : event.Kind == EventKind::Nak ? LineReply::Nak
                                                     : LineReply::Can;
            stateChanged.notify_all();
            return;
        }
        case EventKind::BadChecksum: {
            {
                std::lock_guard<std::mutex> lock(statsMutex);
                ++stats.BadChecksums;
            }
            const uint8_t nak = kNak;
            std::lock_guard<std::mutex> lock(writeMutex);
            port.Write(&nak, 1);
            return;
        }
        case EventKind::Frame:
            break;
    }

    // Acknowledge first: the controller waits for it before anything else.
    {
        const uint8_t ack = kAck;
        std::lock_guard<std::mutex> lock(writeMutex);
        port.Write(&ack, 1);
    }
    {
        std::lock_guard<std::mutex> lock(statsMutex);
        ++stats.FramesReceived;
    }

    const Frame& frame = event.Data;
    {
        std::lock_guard<std::mutex> lock(stateMutex);
        if (waiting && !waitDone && frame.Function == waitFunction && frame.Type == waitType) {
            if (frame.Type == FrameType::Response) {
                if (waitCallbackId < 0) {
                    waitPayload = frame.Payload;
                    waitDone = true;
                } else if (frame.Payload.empty() || frame.Payload[0] == 0) {
                    // The controller refused the request: no callback will come.
                    waitPayload.clear();
                    waitFailed = true;
                } else {
                    waitType = FrameType::Request;   // now the callback
                }
                stateChanged.notify_all();
                return;
            }
            if (!frame.Payload.empty() && frame.Payload[0] == waitCallbackId) {
                waitPayload.assign(frame.Payload.begin() + 1, frame.Payload.end());
                waitDone = true;
                stateChanged.notify_all();
                return;
            }
        }
        if (waiting && !waitDone && frame.Function == waitFunction && frame.Type == FrameType::Response &&
            waitType == FrameType::Request) {
            // A stray second Response while waiting for the callback.
            return;
        }
    }
    if (onUnsolicited) onUnsolicited(frame);
}

void Controller::ReceiveLoop() {
    uint8_t buffer[256];
    auto lastByte = std::chrono::steady_clock::now();
    while (running) {
        const int n = port.Read(buffer, sizeof buffer, 50);
        if (n < 0) {
            open = false;
            running = false;
            SetError("the controller on " + portName + " went away");
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                stateChanged.notify_all();
            }
            if (onPortLost) onPortLost(LastError());
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (n == 0) {
            if (reader.InFrame() &&
                now - lastByte > std::chrono::milliseconds(kFrameStallMs)) {
                reader.Reset();
            }
            continue;
        }
        lastByte = now;
        for (const Event& event : reader.Feed(buffer, static_cast<size_t>(n))) Handle(event);
    }
}

}  // namespace ZWaveSerial
}  // namespace SmartHome
}  // namespace UltraCanvas
