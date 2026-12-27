// MatterExchange.cpp
// Version: 1.1.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "MatterExchange.h"

#include "MatterCrypto.h"

#include <cmath>
#include <cstring>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX   // keep std::min / std::max usable
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace UltraCanvas {
namespace SmartHome {

using namespace MatterMessage;
using Clock = std::chrono::steady_clock;

namespace {

#ifdef _WIN32
using SocketHandle = SOCKET;
const SocketHandle kNoSocket = INVALID_SOCKET;
void CloseSocket(SocketHandle s) { closesocket(s); }
struct WinsockUser {
    WinsockUser() { WSADATA data; WSAStartup(MAKEWORD(2, 2), &data); }
    ~WinsockUser() { WSACleanup(); }
};
#else
using SocketHandle = int;
const SocketHandle kNoSocket = -1;
void CloseSocket(SocketHandle s) { close(s); }
#endif

// MRP (section 4.12.8): five transmissions in all, and an acknowledgement
// owed for 200 ms at most before it goes out on its own.
constexpr int kMaxTransmissions = 5;
constexpr auto kAckTimeout = std::chrono::milliseconds(200);

SocketHandle ToSocket(intptr_t handle) { return static_cast<SocketHandle>(handle); }

uint32_t RandomCounter() {
    uint8_t r[4];
    MatterCrypto::RandomBytes(r, 4);
    const uint32_t value = (static_cast<uint32_t>(r[0]) | (r[1] << 8) | (r[2] << 16) | (static_cast<uint32_t>(r[3]) << 24));
    return (value & 0x0FFFFFFF) + 1;
}

uint64_t Random64() {
    uint8_t r[8];
    MatterCrypto::RandomBytes(r, 8);
    uint64_t v = 0;
    for (uint8_t b : r) v = (v << 8) | b;
    return v;
}

// A literal address and port to a socket address for a socket of `family`.
bool ToSockaddr(const MatterAddress& peer, bool socketIsV6, sockaddr_storage& out, socklen_t& length) {
    addrinfo hints{};
    hints.ai_flags = AI_NUMERICHOST;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* result = nullptr;
    if (getaddrinfo(peer.Host.c_str(), std::to_string(peer.Port).c_str(), &hints, &result) != 0 || !result) return false;
    std::memset(&out, 0, sizeof out);
    bool ok = false;
    if (result->ai_family == AF_INET6 && socketIsV6) {
        std::memcpy(&out, result->ai_addr, result->ai_addrlen);
        length = static_cast<socklen_t>(result->ai_addrlen);
        ok = true;
    } else if (result->ai_family == AF_INET && !socketIsV6) {
        std::memcpy(&out, result->ai_addr, result->ai_addrlen);
        length = static_cast<socklen_t>(result->ai_addrlen);
        ok = true;
    } else if (result->ai_family == AF_INET && socketIsV6) {
        // An IPv4 peer from a dual-stack socket: as ::ffff:a.b.c.d.
        const sockaddr_in* v4 = reinterpret_cast<const sockaddr_in*>(result->ai_addr);
        sockaddr_in6 v6{};
        v6.sin6_family = AF_INET6;
        v6.sin6_port = v4->sin_port;
        v6.sin6_addr.s6_addr[10] = 0xFF;
        v6.sin6_addr.s6_addr[11] = 0xFF;
        std::memcpy(&v6.sin6_addr.s6_addr[12], &v4->sin_addr, 4);
        std::memcpy(&out, &v6, sizeof v6);
        length = sizeof v6;
        ok = true;
    }
    freeaddrinfo(result);
    return ok;
}

MatterAddress FromSockaddr(const sockaddr_storage& from, socklen_t length) {
    MatterAddress address;
    char host[NI_MAXHOST] = {0};
    char port[NI_MAXSERV] = {0};
    if (from.ss_family == AF_INET6) {
        const sockaddr_in6* v6 = reinterpret_cast<const sockaddr_in6*>(&from);
        static const uint8_t mapped[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF};
        if (std::memcmp(v6->sin6_addr.s6_addr, mapped, 12) == 0) {
            in_addr v4;
            std::memcpy(&v4, &v6->sin6_addr.s6_addr[12], 4);
            inet_ntop(AF_INET, &v4, host, sizeof host);
            address.Host = host;
            address.Port = ntohs(v6->sin6_port);
            return address;
        }
    }
    if (getnameinfo(reinterpret_cast<const sockaddr*>(&from), length, host, sizeof host, port, sizeof port,
                    NI_NUMERICHOST | NI_NUMERICSERV) == 0) {
        address.Host = host;
        address.Port = static_cast<uint16_t>(std::atoi(port));
    }
    return address;
}

}  // namespace

std::string MatterAddress::ToString() const {
    if (Host.find(':') != std::string::npos) return "[" + Host + "]:" + std::to_string(Port);
    return Host + ":" + std::to_string(Port);
}

// ===== EXCHANGE =====

MatterExchange::~MatterExchange() { Close(); }

bool MatterExchange::Send(uint16_t protocol, uint8_t opcode, const MatterBytes& payload) {
    return transport.SendOnExchange(*this, protocol, opcode, payload, true);
}

bool MatterExchange::Receive(MatterReceived& out, int timeoutMs, std::string& error) {
    std::unique_lock<std::mutex> lock(transport.mutex);
    const auto deadline = Clock::now() + std::chrono::milliseconds(timeoutMs);
    transport.changed.wait_until(lock, deadline, [&] {
        return !inbox.empty() || !failure.empty() || !transport.running || session->Closed;
    });
    if (!inbox.empty()) {
        out = std::move(inbox.front());
        inbox.pop_front();
        return true;
    }
    if (!failure.empty()) error = failure;
    else if (!transport.running) error = "the Matter transport was closed";
    else if (session->Closed) error = "the device closed the session";
    else error = "the device did not answer in time";
    return false;
}

bool MatterExchange::Expect(uint16_t protocol, uint8_t opcode, MatterBytes& payload, int timeoutMs, std::string& error) {
    MatterReceived message;
    if (!Receive(message, timeoutMs, error)) return false;
    if (message.Header.ProtocolId == protocol && message.Header.Opcode == opcode) {
        payload = std::move(message.Payload);
        return true;
    }
    if (message.Header.ProtocolId == Protocol::SecureChannel && message.Header.Opcode == SecureChannel::StatusReport) {
        StatusReport report;
        error = DecodeStatusReport(message.Payload, report) ? DescribeStatusReport(report)
                                                             : "the device sent a status report this program cannot read";
        return false;
    }
    error = "the device answered with an unexpected message (protocol " + std::to_string(message.Header.ProtocolId) +
            ", opcode " + std::to_string(message.Header.Opcode) + ")";
    return false;
}

void MatterExchange::Close() {
    std::lock_guard<std::mutex> lock(transport.mutex);
    if (closed) return;
    transport.Forget(*this);
}

// ===== TRANSPORT =====

MatterTransport::MatterTransport() {
    nextExchangeId = static_cast<uint16_t>(RandomCounter());
    nextSessionId = static_cast<uint16_t>(RandomCounter() % 0xFFFE + 1);
    unsecuredCounter = RandomCounter();
}

MatterTransport::~MatterTransport() { Close(); }

bool MatterTransport::Open(std::string& error) {
    if (running) return true;
#ifdef _WIN32
    static WinsockUser winsock;
#endif
    SocketHandle s = socket(AF_INET6, SOCK_DGRAM, 0);
    socketIsV6 = s != kNoSocket;
    if (socketIsV6) {
        int off = 0;
        setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&off), sizeof off);
        sockaddr_in6 any{};
        any.sin6_family = AF_INET6;
        any.sin6_addr = in6addr_any;
        if (bind(s, reinterpret_cast<sockaddr*>(&any), sizeof any) != 0) {
            CloseSocket(s);
            s = kNoSocket;
            socketIsV6 = false;
        }
    }
    if (s == kNoSocket) {
        s = socket(AF_INET, SOCK_DGRAM, 0);
        if (s == kNoSocket) {
            error = "no UDP socket could be opened";
            return false;
        }
        sockaddr_in any{};
        any.sin_family = AF_INET;
        any.sin_addr.s_addr = htonl(INADDR_ANY);
        if (bind(s, reinterpret_cast<sockaddr*>(&any), sizeof any) != 0) {
            CloseSocket(s);
            error = "no UDP port could be bound";
            return false;
        }
    }
    sockaddr_storage local{};
    socklen_t length = sizeof local;
    getsockname(s, reinterpret_cast<sockaddr*>(&local), &length);
    localPort = ntohs(local.ss_family == AF_INET6 ? reinterpret_cast<sockaddr_in6*>(&local)->sin6_port
                                                  : reinterpret_cast<sockaddr_in*>(&local)->sin_port);
    socketHandle = static_cast<intptr_t>(s);
    running = true;
    thread = std::thread(&MatterTransport::Run, this);
    unsolicitedThread = std::thread(&MatterTransport::RunUnsolicited, this);
    return true;
}

void MatterTransport::Close() {
    if (!running.exchange(false)) return;
    {
        std::lock_guard<std::mutex> lock(mutex);
        changed.notify_all();
        unsolicitedReady.notify_all();
    }
    if (thread.joinable()) thread.join();
    if (unsolicitedThread.joinable()) unsolicitedThread.join();
    CloseSocket(ToSocket(socketHandle));
    socketHandle = -1;
    // Exchanges still queued are dropped after the lock (closing one takes it).
    std::deque<std::pair<std::shared_ptr<MatterExchange>, MatterReceived>> dropped;
    std::lock_guard<std::mutex> lock(mutex);
    pending.clear();
    dropped.swap(unsolicited);
    sessions.clear();
}

std::shared_ptr<MatterSession> MatterTransport::NewUnsecuredSession(const MatterAddress& peer) {
    auto session = std::make_shared<MatterSession>();
    session->Peer = peer;
    // An initiator names itself with a random node id on an unsecured
    // session; the answer comes addressed to it.
    do {
        session->EphemeralNodeId = Random64();
    } while (session->EphemeralNodeId == 0);
    std::lock_guard<std::mutex> lock(mutex);
    sessions.push_back(session);
    return session;
}

void MatterTransport::AddSecureSession(const std::shared_ptr<MatterSession>& session) {
    session->Secure = true;
    session->sendCounter = RandomCounter();
    std::lock_guard<std::mutex> lock(mutex);
    sessions.push_back(session);
}

void MatterTransport::RemoveSession(const std::shared_ptr<MatterSession>& session) {
    std::lock_guard<std::mutex> lock(mutex);
    session->Closed = true;
    for (auto it = sessions.begin(); it != sessions.end(); ++it) {
        if (*it == session) {
            sessions.erase(it);
            break;
        }
    }
    for (auto it = pending.begin(); it != pending.end();) {
        it = it->session == session ? pending.erase(it) : it + 1;
    }
    changed.notify_all();
}

void MatterTransport::CloseSecureSession(const std::shared_ptr<MatterSession>& session) {
    if (session && session->Secure && !session->Closed && running) {
        std::lock_guard<std::mutex> lock(mutex);
        StatusReport report;
        report.ProtocolId = Protocol::SecureChannel;
        report.ProtocolCode = 3;   // CLOSE_SESSION
        PayloadHeader header;
        header.Flags = ExchangeFlags::Initiator;   // not reliable: nothing waits for it
        header.Opcode = SecureChannel::StatusReport;
        header.ExchangeId = nextExchangeId++;
        header.ProtocolId = Protocol::SecureChannel;
        uint32_t counter = 0;
        MatterBytes datagram;
        Transmit(session, header, EncodeStatusReport(report), counter, datagram);
    }
    RemoveSession(session);
}

uint16_t MatterTransport::AllocateSessionId() {
    std::lock_guard<std::mutex> lock(mutex);
    for (;;) {
        const uint16_t id = nextSessionId++;
        if (id == 0) continue;
        bool used = false;
        for (const auto& s : sessions) used = used || (s->Secure && s->LocalSessionId == id);
        if (!used) return id;
    }
}

std::shared_ptr<MatterExchange> MatterTransport::NewExchange(const std::shared_ptr<MatterSession>& session) {
    std::lock_guard<std::mutex> lock(mutex);
    const uint16_t id = nextExchangeId++;
    std::shared_ptr<MatterExchange> exchange(new MatterExchange(*this, session, id, true));
    exchanges[{session.get(), id, true}] = exchange;
    return exchange;
}

void MatterTransport::SetUnsolicitedHandler(UnsolicitedHandler handler) {
    std::lock_guard<std::mutex> lock(mutex);
    unsolicitedHandler = std::move(handler);
}

void MatterTransport::Forget(MatterExchange& exchange) {
    // The mutex is held.
    if (exchange.hasPendingAck) {
        SendStandaloneAck(exchange.session, exchange.id, exchange.initiator, exchange.pendingAck);
        exchange.hasPendingAck = false;
    }
    exchange.closed = true;
    exchanges.erase({exchange.session.get(), exchange.id, exchange.initiator});
}

bool MatterTransport::SendDatagram(const MatterAddress& peer, const MatterBytes& datagram) {
    sockaddr_storage to;
    socklen_t length = 0;
    if (!ToSockaddr(peer, socketIsV6, to, length)) return false;
    auto sent = sendto(ToSocket(socketHandle), reinterpret_cast<const char*>(datagram.data()),
                             static_cast<int>(datagram.size()), 0, reinterpret_cast<sockaddr*>(&to), length);
    return sent == static_cast<decltype(sent)>(datagram.size());
}

bool MatterTransport::Transmit(const std::shared_ptr<MatterSession>& session, const PayloadHeader& payloadHeader,
                               const MatterBytes& payload, uint32_t& counter, MatterBytes& datagram) {
    Header header;
    if (session->Secure) {
        counter = ++session->sendCounter;
        header.SessionId = session->PeerSessionId;
    } else if (session->PeerEphemeralNodeId != 0) {
        // The answering side of an unsecured session: to the name the
        // initiator gave itself.
        counter = ++unsecuredCounter;
        header.DestinationKind = 1;
        header.DestinationNodeId = session->PeerEphemeralNodeId;
    } else {
        counter = ++unsecuredCounter;
        header.HasSource = true;
        header.SourceNodeId = session->EphemeralNodeId;
    }
    header.Counter = counter;
    datagram.clear();
    EncodeHeader(header, datagram);
    MatterBytes body;
    EncodePayloadHeader(payloadHeader, body);
    body.insert(body.end(), payload.begin(), payload.end());
    if (session->Secure) {
        const MatterBytes sealed = MatterCrypto::AesCcmEncrypt(
            session->EncryptKey, Nonce(header.SecurityFlags, counter, session->LocalNodeId), datagram, body);
        datagram.insert(datagram.end(), sealed.begin(), sealed.end());
    } else {
        datagram.insert(datagram.end(), body.begin(), body.end());
    }
    return SendDatagram(session->Peer, datagram);
}

bool MatterTransport::SendOnExchange(MatterExchange& exchange, uint16_t protocol, uint8_t opcode,
                                     const MatterBytes& payload, bool reliable) {
    std::lock_guard<std::mutex> lock(mutex);
    if (exchange.closed || !running || exchange.session->Closed) return false;
    PayloadHeader header;
    header.Flags = (exchange.initiator ? ExchangeFlags::Initiator : 0) | (reliable ? ExchangeFlags::Reliable : 0);
    if (exchange.hasPendingAck) {
        header.Flags |= ExchangeFlags::Ack;
        header.AckCounter = exchange.pendingAck;
        exchange.hasPendingAck = false;
    }
    header.Opcode = opcode;
    header.ExchangeId = exchange.id;
    header.ProtocolId = protocol;
    uint32_t counter = 0;
    MatterBytes datagram;
    // A send the system refused is retried like a lost one.
    Transmit(exchange.session, header, payload, counter, datagram);
    if (reliable) {
        Pending entry;
        entry.session = exchange.session;
        entry.exchange = exchange.weak_from_this();
        entry.counter = counter;
        entry.datagram = std::move(datagram);
        entry.due = Clock::now() + std::chrono::milliseconds(exchange.session->ActiveIntervalMs * 11 / 10);
        pending.push_back(std::move(entry));
    }
    return true;
}

bool MatterTransport::SendStandaloneAck(const std::shared_ptr<MatterSession>& session, uint16_t exchangeId,
                                        bool initiator, uint32_t ackCounter) {
    PayloadHeader header;
    header.Flags = ExchangeFlags::Ack | (initiator ? ExchangeFlags::Initiator : 0);
    header.Opcode = SecureChannel::StandaloneAck;
    header.ExchangeId = exchangeId;
    header.ProtocolId = Protocol::SecureChannel;
    header.AckCounter = ackCounter;
    uint32_t counter = 0;
    MatterBytes datagram;
    return Transmit(session, header, {}, counter, datagram);
}

void MatterTransport::Run() {
    std::vector<uint8_t> buffer(2048);
    while (running) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(ToSocket(socketHandle), &readable);
        timeval wait{0, 50 * 1000};
        const int ready = select(static_cast<int>(ToSocket(socketHandle)) + 1, &readable, nullptr, nullptr, &wait);
        if (ready > 0 && FD_ISSET(ToSocket(socketHandle), &readable)) {
            sockaddr_storage from{};
            socklen_t length = sizeof from;
            const auto received = recvfrom(ToSocket(socketHandle), reinterpret_cast<char*>(buffer.data()),
                                           static_cast<int>(buffer.size()), 0, reinterpret_cast<sockaddr*>(&from),
                                           &length);
            if (received > 0) HandleDatagram(buffer.data(), static_cast<size_t>(received), FromSockaddr(from, length));
        }
        Tick();
    }
}

void MatterTransport::HandleDatagram(const uint8_t* data, size_t size, const MatterAddress& from) {
    Header header;
    size_t headerLength = 0;
    if (!DecodeHeader(data, size, header, headerLength)) return;
    if (header.SecurityFlags & 0x80) return;   // privacy-obfuscated headers are not used here
    if ((header.SecurityFlags & 0x03) != 0) return;   // group sessions are not used here

    // Exchanges this function holds are let go only after the lock: the last
    // reference closes one, and closing takes the lock.
    std::vector<std::shared_ptr<MatterExchange>> hold;
    std::lock_guard<std::mutex> lock(mutex);
    std::shared_ptr<MatterSession> session;
    MatterBytes body;
    if (header.SessionId == 0) {
        for (const auto& s : sessions) {
            if (s->Secure) continue;
            bool match;
            if (header.DestinationKind == 1) match = s->EphemeralNodeId == header.DestinationNodeId;
            else if (s->PeerEphemeralNodeId != 0) match = header.HasSource && header.SourceNodeId == s->PeerEphemeralNodeId;
            else match = s->Peer.Host == from.Host && s->Peer.Port == from.Port;
            if (match) {
                session = s;
                break;
            }
        }
        body.assign(data + headerLength, data + size);
        if (!session) {
            // A device's side: another node starts a handshake (it names
            // itself, and the answers go to that name).
            PayloadHeader first;
            size_t firstLength = 0;
            if (!acceptsSessions || !header.HasSource || header.SourceNodeId == 0 || header.DestinationKind != 0 ||
                !DecodePayloadHeader(body.data(), body.size(), first, firstLength) || !first.IsInitiator() ||
                first.ProtocolId != Protocol::SecureChannel ||
                (first.Opcode != SecureChannel::PbkdfParamRequest && first.Opcode != SecureChannel::Sigma1))
                return;
            session = std::make_shared<MatterSession>();
            session->Peer = from;
            session->PeerEphemeralNodeId = header.SourceNodeId;
            sessions.push_back(session);
        }
    } else {
        for (const auto& s : sessions) {
            if (s->Secure && s->LocalSessionId == header.SessionId) {
                session = s;
                break;
            }
        }
        if (!session || size - headerLength < 16) return;
        const MatterBytes aad(data, data + headerLength);
        const MatterBytes sealed(data + headerLength, data + size);
        if (!MatterCrypto::AesCcmDecrypt(session->DecryptKey,
                                         Nonce(header.SecurityFlags, header.Counter, session->PeerNodeId), aad,
                                         sealed, body)) {
            return;
        }
        // A device whose address changed is answered at its new one.
        if (!from.Host.empty()) session->Peer = from;
    }

    // Duplicates (section 4.6.5): the newest counter and a window of 32
    // below it. A duplicate is acknowledged again and otherwise dropped.
    bool duplicate = false;
    if (!session->haveReceived) {
        session->haveReceived = true;
        session->maxReceived = header.Counter;
        session->receivedBitmap = 0;
    } else if (header.Counter == session->maxReceived) {
        duplicate = true;
    } else if (static_cast<int32_t>(header.Counter - session->maxReceived) > 0) {
        const uint32_t shift = header.Counter - session->maxReceived;
        session->receivedBitmap = shift >= 32 ? 0 : (session->receivedBitmap << shift);
        if (shift <= 32) session->receivedBitmap |= 1u << (shift - 1);
        session->maxReceived = header.Counter;
    } else {
        const uint32_t behind = session->maxReceived - header.Counter;
        if (behind > 32 || (session->receivedBitmap >> (behind - 1)) & 1) duplicate = true;
        else session->receivedBitmap |= 1u << (behind - 1);
    }
    // Unsecured messages carry no reliable counter from a restarted peer;
    // only secure sessions drop on it.
    if (!session->Secure && duplicate) duplicate = false;

    PayloadHeader payloadHeader;
    size_t payloadHeaderLength = 0;
    if (!DecodePayloadHeader(body.data(), body.size(), payloadHeader, payloadHeaderLength)) return;

    if (payloadHeader.HasAck()) {
        for (auto it = pending.begin(); it != pending.end();) {
            it = (it->session == session && it->counter == payloadHeader.AckCounter) ? pending.erase(it) : it + 1;
        }
    }
    if (payloadHeader.ProtocolId == Protocol::SecureChannel && payloadHeader.Opcode == SecureChannel::StandaloneAck) {
        changed.notify_all();
        return;
    }

    const bool ourRoleIsInitiator = !payloadHeader.IsInitiator();
    if (duplicate) {
        if (payloadHeader.NeedsAck()) SendStandaloneAck(session, payloadHeader.ExchangeId, ourRoleIsInitiator, header.Counter);
        return;
    }

    MatterReceived message;
    message.Header = payloadHeader;
    message.Payload.assign(body.begin() + payloadHeaderLength, body.end());

    std::shared_ptr<MatterExchange> exchange;
    auto found = exchanges.find({session.get(), payloadHeader.ExchangeId, ourRoleIsInitiator});
    if (found != exchanges.end()) exchange = found->second.lock();
    hold.push_back(exchange);

    if (!exchange && payloadHeader.IsInitiator() && (session->Secure || acceptsSessions)) {
        if (session->Secure && payloadHeader.ProtocolId == Protocol::SecureChannel &&
            payloadHeader.Opcode == SecureChannel::StatusReport) {
            // CloseSession (section 4.11.1.4): the device is done with it.
            StatusReport report;
            if (DecodeStatusReport(message.Payload, report) && report.ProtocolCode == 3) session->Closed = true;
            if (payloadHeader.NeedsAck()) SendStandaloneAck(session, payloadHeader.ExchangeId, false, header.Counter);
            changed.notify_all();
            return;
        }
        if (unsolicitedHandler) {
            exchange.reset(new MatterExchange(*this, session, payloadHeader.ExchangeId, false));
            hold.push_back(exchange);
            exchanges[{session.get(), payloadHeader.ExchangeId, false}] = exchange;
            unsolicited.emplace_back(exchange, MatterReceived{});
            // The message goes into the exchange's inbox below; the handler
            // gets its own copy.
            unsolicited.back().second = message;
            unsolicitedReady.notify_all();
        }
    }

    if (!exchange || exchange->closed) {
        if (payloadHeader.NeedsAck()) SendStandaloneAck(session, payloadHeader.ExchangeId, ourRoleIsInitiator, header.Counter);
        return;
    }
    if (payloadHeader.NeedsAck()) {
        if (exchange->hasPendingAck && exchange->pendingAck != header.Counter) {
            SendStandaloneAck(session, exchange->id, exchange->initiator, exchange->pendingAck);
        }
        exchange->hasPendingAck = true;
        exchange->pendingAck = header.Counter;
        exchange->pendingAckSince = Clock::now();
    }
    if (exchange->initiator || found != exchanges.end()) exchange->inbox.push_back(std::move(message));
    changed.notify_all();
}

void MatterTransport::Tick() {
    std::vector<std::shared_ptr<MatterExchange>> hold;   // see HandleDatagram
    std::lock_guard<std::mutex> lock(mutex);
    const auto now = Clock::now();
    for (auto it = pending.begin(); it != pending.end();) {
        if (it->due > now) {
            ++it;
            continue;
        }
        auto exchange = it->exchange.lock();
        hold.push_back(exchange);
        if (it->transmissions >= kMaxTransmissions || it->session->Closed) {
            if (exchange && exchange->failure.empty()) exchange->failure = "the device stopped answering";
            it = pending.erase(it);
            changed.notify_all();
            continue;
        }
        SendDatagram(it->session->Peer, it->datagram);
        uint8_t jitter = 0;
        MatterCrypto::RandomBytes(&jitter, 1);
        const double backoff = it->session->ActiveIntervalMs * 1.1 * std::pow(1.6, it->transmissions) *
                               (1.0 + 0.25 * jitter / 255.0);
        ++it->transmissions;
        it->due = now + std::chrono::milliseconds(static_cast<int64_t>(backoff));
        ++it;
    }
    for (auto it = exchanges.begin(); it != exchanges.end();) {
        auto exchange = it->second.lock();
        if (!exchange) {
            it = exchanges.erase(it);
            continue;
        }
        hold.push_back(exchange);
        if (exchange->hasPendingAck && now - exchange->pendingAckSince >= kAckTimeout) {
            SendStandaloneAck(exchange->session, exchange->id, exchange->initiator, exchange->pendingAck);
            exchange->hasPendingAck = false;
        }
        ++it;
    }
}

void MatterTransport::RunUnsolicited() {
    std::unique_lock<std::mutex> lock(mutex);
    while (running) {
        unsolicitedReady.wait(lock, [&] { return !running || !unsolicited.empty(); });
        if (!running) break;
        auto item = std::move(unsolicited.front());
        unsolicited.pop_front();
        UnsolicitedHandler handler = unsolicitedHandler;
        lock.unlock();
        if (handler) handler(item.first, std::move(item.second));
        // Dropped before the lock is taken again: the last reference closes
        // the exchange, which takes the lock itself.
        item.first.reset();
        lock.lock();
    }
}

}  // namespace SmartHome
}  // namespace UltraCanvas
