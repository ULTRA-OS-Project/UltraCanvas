// SmartHomeMdns.h
// Multicast DNS and DNS-SD (RFC 6762, RFC 6763), as a querier only: finding
// Thread border routers (_meshcop._udp) and Matter nodes (_matterc._udp,
// _matter._tcp) on the local network, over IPv4 and IPv6.
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework
//
// The framework's own mDNS plug-in sits on Avahi, Bonjour or Win32 and
// resolves IPv4 only; Matter needs AAAA records and the SmartHome module
// builds without the plug-ins, so the module carries this small querier.

#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace Mdns {

enum : uint16_t {
    TypeA = 1,
    TypePtr = 12,
    TypeTxt = 16,
    TypeAaaa = 28,
    TypeSrv = 33,
    TypeAny = 255,
    ClassIn = 1,
};

struct Question {
    std::string Name;          // dotted, without the final dot: "_matter._tcp.local"
    uint16_t Type = TypePtr;
    bool UnicastResponse = false;
};

struct Record {
    std::string Name;
    uint16_t Type = 0;
    uint16_t Class = ClassIn;
    bool CacheFlush = false;
    uint32_t Ttl = 0;
    // What the record says, by type.
    std::string Target;                   // PTR: the instance; SRV: the host
    uint16_t Priority = 0, Weight = 0, Port = 0;   // SRV
    std::vector<std::string> Txt;         // TXT: "key=value" strings, as sent
    std::string Address;                  // A / AAAA, as text ("192.168.1.5", "fe80::1")
};

struct Message {
    uint16_t Id = 0;
    uint16_t Flags = 0;                   // 0x8400 for an authoritative response
    std::vector<Question> Questions;
    std::vector<Record> Answers;          // answers, authority and additional, in order
};

// Encodes a query. Names are written without compression.
std::vector<uint8_t> BuildQuery(const std::vector<Question>& questions, uint16_t id = 0);

// Encodes a response carrying these records (for tests and fake responders).
std::vector<uint8_t> BuildResponse(const std::vector<Record>& records, uint16_t id = 0);

// Decodes a message, following compression pointers. False when the message
// is malformed - a pointer loop, a name or record past the end, a label over
// 63 bytes - rather than returning part of it.
bool Parse(const uint8_t* bytes, size_t size, Message& out);

// One DNS-SD service instance as far as it has been resolved.
struct ServiceInstance {
    std::string FullName;                 // "Living room._meshcop._udp.local"
    std::string Instance;                 // "Living room"
    std::string Service;                  // "_meshcop._udp.local"
    std::string Host;                     // "otbr-1234.local"
    uint16_t Port = 0;
    std::map<std::string, std::string> Txt;         // keys as sent; values may be binary
    std::vector<std::string> Addresses;   // IPv6 first, then IPv4
    std::string SourceAddress;            // who answered; a fallback when no A/AAAA came
    bool Complete() const { return Port != 0 && !Addresses.empty(); }
};

// Splits "key=value" TXT strings into a map; a key without '=' maps to "".
std::map<std::string, std::string> TxtToMap(const std::vector<std::string>& txt);

// Folds the records of one or more responses into instances of a service.
class Collector {
public:
    explicit Collector(std::string service);
    void Add(const Message& message, const std::string& sourceAddress);
    std::vector<ServiceInstance> Instances() const;
    // Names still missing their SRV, TXT or address records, to ask for.
    std::vector<Question> FollowUps() const;

private:
    std::string service;
    std::vector<std::string> instances;                 // PTR targets, in order seen
    std::map<std::string, Record> srv;
    std::map<std::string, std::vector<std::string>> txt;
    std::map<std::string, std::vector<std::string>> addresses;   // host -> addresses
    std::map<std::string, std::string> source;          // instance -> who answered
    std::map<std::string, std::string> spelling;        // instance -> its name as sent
};

// Asks the local network. Each call opens its own sockets and closes them,
// so it can be used from any thread. Interfaces without IPv6 (or a host
// without it altogether) are skipped without error.
class Querier {
public:
    // Every instance of the service that answers within the time.
    // service: "_meshcop._udp.local". A subtype goes before it:
    // "_L3840._sub._matterc._udp.local".
    static std::vector<ServiceInstance> Browse(const std::string& service, int timeoutMs);

    // One instance by its full name, resolved to its SRV, TXT and addresses.
    static bool Resolve(const std::string& fullName, int timeoutMs, ServiceInstance& out);
};

}  // namespace Mdns
}  // namespace SmartHome
}  // namespace UltraCanvas
