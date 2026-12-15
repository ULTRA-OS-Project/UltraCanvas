// MatterExchange.h
// Matter's message layer over UDP (Matter Core Specification, chapter 4):
// sessions (the unsecured one PASE and CASE start on, and the secure ones
// they make), exchanges (one request and its answers), and the Message
// Reliability Protocol that acknowledges every message and resends the ones
// that were not.
//
// One MatterTransport owns one UDP socket and a thread that reads it, resends
// what is due and acknowledges what was received. Callers work in exchanges:
// Send a message, Receive the answer, Close. A device that starts an exchange
// itself - a subscription report - reaches the unsolicited handler, which runs
// on a thread of its own. The transport must outlive its exchanges.
//
// A transport can also stand on a device's side (SetAcceptsSessions): then a
// PASE or CASE handshake another node starts reaches the unsolicited handler
// too, on an unsecured session made for it. The tests' simulated device works
// that way.
//
// Version: 1.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#pragma once

#include "MatterMessage.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {

using MatterBytes = std::vector<uint8_t>;

// A peer's UDP address: an IPv6 or IPv4 literal (a link-local IPv6 one may
// carry "%scope") and a port.
struct MatterAddress {
    std::string Host;
    uint16_t Port = 0;
    std::string ToString() const;
};

struct MatterReceived {
    MatterMessage::PayloadHeader Header;
    MatterBytes Payload;
};

class MatterTransport;

class MatterSession {
public:
    bool Secure = false;
    uint16_t LocalSessionId = 0;
    uint16_t PeerSessionId = 0;
    uint64_t LocalNodeId = 0;     // the nonce's source node id when sending (0 for PASE)
    uint64_t PeerNodeId = 0;      // the nonce's source node id when receiving
    MatterBytes EncryptKey;
    MatterBytes DecryptKey;
    MatterBytes AttestationChallenge;
    uint64_t EphemeralNodeId = 0; // unsecured sessions: the node id this side names itself by
    uint64_t PeerEphemeralNodeId = 0;   // an unsecured session another node started: the id it named itself by
    MatterAddress Peer;
    uint32_t ActiveIntervalMs = 300;   // the peer's MRP retry interval
    std::atomic<bool> Closed{false};

private:
    friend class MatterTransport;
    uint32_t sendCounter = 0;
    bool haveReceived = false;
    uint32_t maxReceived = 0;
    uint32_t receivedBitmap = 0;   // the 32 counters below maxReceived
};

class MatterExchange : public std::enable_shared_from_this<MatterExchange> {
public:
    ~MatterExchange();

    // Sends reliably: the message is resent until the peer acknowledges it.
    bool Send(uint16_t protocol, uint8_t opcode, const MatterBytes& payload);
    // The next message on this exchange. False on timeout, or when a message
    // sent on it was never acknowledged (`error` says which).
    bool Receive(MatterReceived& out, int timeoutMs, std::string& error);
    // Receives one message and checks it is `opcode` of `protocol`. A
    // StatusReport in its place is turned into a readable error.
    bool Expect(uint16_t protocol, uint8_t opcode, MatterBytes& payload, int timeoutMs, std::string& error);
    // Acknowledges what is still unacknowledged and forgets the exchange.
    void Close();

    uint16_t Id() const { return id; }
    std::shared_ptr<MatterSession> Session() const { return session; }

private:
    friend class MatterTransport;
    MatterExchange(MatterTransport& transport, std::shared_ptr<MatterSession> session, uint16_t id, bool initiator)
        : transport(transport), session(std::move(session)), id(id), initiator(initiator) {}
    MatterTransport& transport;
    std::shared_ptr<MatterSession> session;
    uint16_t id;
    bool initiator;
    bool closed = false;
    std::deque<MatterReceived> inbox;
    bool hasPendingAck = false;
    uint32_t pendingAck = 0;
    std::chrono::steady_clock::time_point pendingAckSince;
    std::string failure;
};

class MatterTransport {
public:
    MatterTransport();
    ~MatterTransport();

    // Binds an ephemeral UDP port (IPv6 with IPv4 mapped where the system
    // has IPv6, IPv4 otherwise) and starts the thread.
    bool Open(std::string& error);
    void Close();
    bool IsOpen() const { return running; }
    uint16_t LocalPort() const { return localPort; }
    // False when the system has no IPv6: only IPv4 peers can be reached.
    bool SupportsIpv6() const { return socketIsV6; }

    std::shared_ptr<MatterSession> NewUnsecuredSession(const MatterAddress& peer);
    // A secure session from PASE or CASE; `session` has its keys, ids and peer.
    void AddSecureSession(const std::shared_ptr<MatterSession>& session);
    void RemoveSession(const std::shared_ptr<MatterSession>& session);
    // Tells the peer the session is over (a CloseSession status report, so
    // it drops what it holds for it - subscriptions included) and removes it.
    void CloseSecureSession(const std::shared_ptr<MatterSession>& session);
    uint16_t AllocateSessionId();

    std::shared_ptr<MatterExchange> NewExchange(const std::shared_ptr<MatterSession>& session);

    using UnsolicitedHandler = std::function<void(std::shared_ptr<MatterExchange>, MatterReceived)>;
    void SetUnsolicitedHandler(UnsolicitedHandler handler);
    // A device's side: exchanges other nodes start on new unsecured sessions
    // (PASE, CASE) reach the unsolicited handler as well. Off by default.
    void SetAcceptsSessions(bool accept) { acceptsSessions = accept; }

private:
    friend class MatterExchange;
    struct Pending {
        std::shared_ptr<MatterSession> session;
        std::weak_ptr<MatterExchange> exchange;
        uint32_t counter = 0;
        MatterBytes datagram;
        int transmissions = 1;
        std::chrono::steady_clock::time_point due;
    };

    bool SendOnExchange(MatterExchange& exchange, uint16_t protocol, uint8_t opcode, const MatterBytes& payload,
                        bool reliable);
    bool SendStandaloneAck(const std::shared_ptr<MatterSession>& session, uint16_t exchangeId, bool initiator,
                           uint32_t ackCounter);
    // Builds, seals and sends one message; `counter` gets its message counter.
    bool Transmit(const std::shared_ptr<MatterSession>& session, const MatterMessage::PayloadHeader& header,
                  const MatterBytes& payload, uint32_t& counter, MatterBytes& datagram);
    bool SendDatagram(const MatterAddress& peer, const MatterBytes& datagram);
    void Run();
    void HandleDatagram(const uint8_t* data, size_t size, const MatterAddress& from);
    void Tick();
    void RunUnsolicited();
    void Forget(MatterExchange& exchange);

    std::mutex mutex;
    std::condition_variable changed;
    std::atomic<bool> running{false};
    std::thread thread;
    std::thread unsolicitedThread;
    intptr_t socketHandle = -1;
    bool socketIsV6 = false;
    std::atomic<bool> acceptsSessions{false};
    uint16_t localPort = 0;
    uint32_t unsecuredCounter = 0;
    uint16_t nextExchangeId = 0;
    uint16_t nextSessionId = 0;

    std::vector<std::shared_ptr<MatterSession>> sessions;
    std::map<std::tuple<MatterSession*, uint16_t, bool>, std::weak_ptr<MatterExchange>> exchanges;
    std::vector<Pending> pending;
    UnsolicitedHandler unsolicitedHandler;
    std::deque<std::pair<std::shared_ptr<MatterExchange>, MatterReceived>> unsolicited;
    std::condition_variable unsolicitedReady;
};

}  // namespace SmartHome
}  // namespace UltraCanvas
