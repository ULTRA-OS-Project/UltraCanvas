// SmartHomeMdns.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "SmartHomeMdns.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <set>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX   // keep std::min / std::max usable
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace UltraCanvas {
namespace SmartHome {
namespace Mdns {

namespace {

constexpr uint16_t kPort = 5353;
constexpr int kMaxPointerJumps = 64;

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// ---- names ----
// A label may itself hold a dot (a DNS-SD instance name often does); in the
// dotted form it is written "\." and a backslash "\\".

std::vector<std::string> SplitName(const std::string& name) {
    std::vector<std::string> labels;
    std::string label;
    for (size_t i = 0; i < name.size(); ++i) {
        const char c = name[i];
        if (c == '\\' && i + 1 < name.size()) { label += name[++i]; continue; }
        if (c == '.') { labels.push_back(label); label.clear(); continue; }
        label += c;
    }
    if (!label.empty()) labels.push_back(label);
    return labels;
}

std::string EscapeLabel(const std::string& label) {
    std::string out;
    for (char c : label) {
        if (c == '.' || c == '\\') out += '\\';
        out += c;
    }
    return out;
}

std::string UnescapeLabel(const std::string& label) {
    std::string out;
    for (size_t i = 0; i < label.size(); ++i) {
        if (label[i] == '\\' && i + 1 < label.size()) ++i;
        out += label[i];
    }
    return out;
}

void WriteName(std::vector<uint8_t>& out, const std::string& name) {
    for (const std::string& label : SplitName(name)) {
        const size_t n = std::min<size_t>(label.size(), 63);
        out.push_back(static_cast<uint8_t>(n));
        out.insert(out.end(), label.begin(), label.begin() + static_cast<std::ptrdiff_t>(n));
    }
    out.push_back(0);
}

bool ReadName(const uint8_t* b, size_t size, size_t& offset, std::string& out) {
    out.clear();
    size_t pos = offset;
    bool jumped = false;
    int jumps = 0;
    size_t total = 0;
    while (true) {
        if (pos >= size) return false;
        const uint8_t len = b[pos];
        if ((len & 0xC0) == 0xC0) {
            if (pos + 1 >= size || ++jumps > kMaxPointerJumps) return false;
            const size_t target = (static_cast<size_t>(len & 0x3F) << 8) | b[pos + 1];
            if (!jumped) offset = pos + 2;
            jumped = true;
            pos = target;
            continue;
        }
        if ((len & 0xC0) != 0) return false;    // the reserved label types
        if (len == 0) {
            if (!jumped) offset = pos + 1;
            return true;
        }
        if (pos + 1 + len > size) return false;
        total += len + 1u;
        if (total > 255) return false;
        if (!out.empty()) out += '.';
        out += EscapeLabel(std::string(reinterpret_cast<const char*>(b + pos + 1), len));
        pos += 1u + len;
    }
}

uint16_t Get16(const uint8_t* p) { return static_cast<uint16_t>((p[0] << 8) | p[1]); }
uint32_t Get32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | p[3];
}
void Put16(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v >> 8));
    out.push_back(static_cast<uint8_t>(v));
}
void Put32(std::vector<uint8_t>& out, uint32_t v) {
    Put16(out, static_cast<uint16_t>(v >> 16));
    Put16(out, static_cast<uint16_t>(v));
}

// The labels of name after the first one, joined: the service of an instance.
std::string AfterFirstLabel(const std::string& name) {
    for (size_t i = 0; i < name.size(); ++i) {
        if (name[i] == '\\') { ++i; continue; }
        if (name[i] == '.') return name.substr(i + 1);
    }
    return "";
}

std::string FirstLabel(const std::string& name) {
    for (size_t i = 0; i < name.size(); ++i) {
        if (name[i] == '\\') { ++i; continue; }
        if (name[i] == '.') return UnescapeLabel(name.substr(0, i));
    }
    return UnescapeLabel(name);
}

// ---- sockets ----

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

struct Interfaces {
    std::vector<in_addr> v4;
    std::vector<unsigned> v6;   // interface indexes that have IPv6
};

Interfaces ListInterfaces() {
    Interfaces result;
#ifdef _WIN32
    // The default interface only; Windows' routing picks it per group.
    in_addr any{};
    any.s_addr = htonl(INADDR_ANY);
    result.v4.push_back(any);
    result.v6.push_back(0);
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return result;
    std::set<unsigned> seen6;
    for (ifaddrs* it = list; it; it = it->ifa_next) {
        if (!it->ifa_addr || !(it->ifa_flags & IFF_UP)) continue;
        // Loopback stays in: a device simulated on this computer answers there.
        if (!(it->ifa_flags & IFF_MULTICAST) && !(it->ifa_flags & IFF_LOOPBACK)) continue;
        if (it->ifa_addr->sa_family == AF_INET) {
            result.v4.push_back(reinterpret_cast<sockaddr_in*>(it->ifa_addr)->sin_addr);
        } else if (it->ifa_addr->sa_family == AF_INET6) {
            const unsigned index = if_nametoindex(it->ifa_name);
            if (index && seen6.insert(index).second) result.v6.push_back(index);
        }
    }
    freeifaddrs(list);
#endif
    return result;
}

void Reuse(SocketHandle s) {
    int on = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&on), sizeof on);
#if defined(SO_REUSEPORT) && !defined(__linux__)
    // BSD and macOS share a port between listeners only with this; on Linux
    // it would refuse Avahi's socket (owned by another user) outright.
    setsockopt(s, SOL_SOCKET, SO_REUSEPORT, reinterpret_cast<const char*>(&on), sizeof on);
#endif
}

struct Endpoint {
    SocketHandle socket = kNoSocket;
    int family = AF_INET;
};

// Port 5353 shared with the system's responder when allowed, so multicast
// answers reach us; otherwise an ephemeral port, from which a query is a
// "one-shot" query that responders answer by unicast (RFC 6762 §5.1).
Endpoint OpenV4(const Interfaces& interfaces) {
    Endpoint e;
    e.family = AF_INET;
    e.socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (e.socket == kNoSocket) return e;
    Reuse(e.socket);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(kPort);
    if (bind(e.socket, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
        addr.sin_port = 0;
        if (bind(e.socket, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
            CloseSocket(e.socket);
            e.socket = kNoSocket;
            return e;
        }
    }
    for (const in_addr& local : interfaces.v4) {
        ip_mreq group{};
        inet_pton(AF_INET, "224.0.0.251", &group.imr_multiaddr);
        group.imr_interface = local;
        setsockopt(e.socket, IPPROTO_IP, IP_ADD_MEMBERSHIP, reinterpret_cast<const char*>(&group), sizeof group);
    }
    const unsigned char ttl = 255, loop = 1;
    setsockopt(e.socket, IPPROTO_IP, IP_MULTICAST_TTL, reinterpret_cast<const char*>(&ttl), sizeof ttl);
    setsockopt(e.socket, IPPROTO_IP, IP_MULTICAST_LOOP, reinterpret_cast<const char*>(&loop), sizeof loop);
    return e;
}

Endpoint OpenV6(const Interfaces& interfaces) {
    Endpoint e;
    e.family = AF_INET6;
    if (interfaces.v6.empty()) return e;
    e.socket = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    if (e.socket == kNoSocket) return e;   // a host without IPv6
    int on = 1;
    setsockopt(e.socket, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&on), sizeof on);
    Reuse(e.socket);
    sockaddr_in6 addr{};
    addr.sin6_family = AF_INET6;
    addr.sin6_addr = in6addr_any;
    addr.sin6_port = htons(kPort);
    if (bind(e.socket, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
        addr.sin6_port = 0;
        if (bind(e.socket, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
            CloseSocket(e.socket);
            e.socket = kNoSocket;
            return e;
        }
    }
    for (unsigned index : interfaces.v6) {
        ipv6_mreq group{};
        inet_pton(AF_INET6, "ff02::fb", &group.ipv6mr_multiaddr);
        group.ipv6mr_interface = index;
        setsockopt(e.socket, IPPROTO_IPV6, IPV6_JOIN_GROUP, reinterpret_cast<const char*>(&group), sizeof group);
    }
    const int hops = 255, loop = 1;
    setsockopt(e.socket, IPPROTO_IPV6, IPV6_MULTICAST_HOPS, reinterpret_cast<const char*>(&hops), sizeof hops);
    setsockopt(e.socket, IPPROTO_IPV6, IPV6_MULTICAST_LOOP, reinterpret_cast<const char*>(&loop), sizeof loop);
    return e;
}

void SendQuery(const Endpoint& e, const Interfaces& interfaces, const std::vector<uint8_t>& query) {
    if (e.socket == kNoSocket) return;
    const char* data = reinterpret_cast<const char*>(query.data());
    const auto size = static_cast<int>(query.size());
    if (e.family == AF_INET) {
        sockaddr_in to{};
        to.sin_family = AF_INET;
        to.sin_port = htons(kPort);
        inet_pton(AF_INET, "224.0.0.251", &to.sin_addr);
        for (const in_addr& local : interfaces.v4) {
            setsockopt(e.socket, IPPROTO_IP, IP_MULTICAST_IF, reinterpret_cast<const char*>(&local), sizeof local);
            sendto(e.socket, data, size, 0, reinterpret_cast<const sockaddr*>(&to), sizeof to);
        }
    } else {
        sockaddr_in6 to{};
        to.sin6_family = AF_INET6;
        to.sin6_port = htons(kPort);
        inet_pton(AF_INET6, "ff02::fb", &to.sin6_addr);
        for (unsigned index : interfaces.v6) {
            setsockopt(e.socket, IPPROTO_IPV6, IPV6_MULTICAST_IF, reinterpret_cast<const char*>(&index), sizeof index);
            to.sin6_scope_id = index;
            sendto(e.socket, data, size, 0, reinterpret_cast<const sockaddr*>(&to), sizeof to);
        }
    }
}

std::string AddressText(const sockaddr_storage& from) {
    char text[INET6_ADDRSTRLEN] = {};
    if (from.ss_family == AF_INET) {
        inet_ntop(AF_INET, &reinterpret_cast<const sockaddr_in*>(&from)->sin_addr, text, sizeof text);
        return text;
    }
    const auto* v6 = reinterpret_cast<const sockaddr_in6*>(&from);
    inet_ntop(AF_INET6, &v6->sin6_addr, text, sizeof text);
    std::string s = text;
    if (v6->sin6_scope_id) s += "%" + std::to_string(v6->sin6_scope_id);
    return s;
}

// Runs a query until the deadline, re-asking at 1 s and 3 s (RFC 6762 §5.2)
// and asking for what the answers still lack every 250 ms.
void Run(const std::vector<Question>& initial, int timeoutMs, Collector& collector,
         bool (*done)(const Collector&)) {
#ifdef _WIN32
    static WinsockUser winsock;
#endif
    const Interfaces interfaces = ListInterfaces();
    Endpoint sockets[2] = {OpenV4(interfaces), OpenV6(interfaces)};
    const std::vector<uint8_t> query = BuildQuery(initial);
    for (const Endpoint& e : sockets) SendQuery(e, interfaces, query);

    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const auto deadline = start + std::chrono::milliseconds(timeoutMs);
    auto nextRepeat = start + std::chrono::milliseconds(1000);
    int repeats = 0;
    auto nextFollowUp = start + std::chrono::milliseconds(250);
    std::vector<uint8_t> buffer(9000);

    while (Clock::now() < deadline) {
        if (done && done(collector)) break;
        const auto now = Clock::now();
        if (now >= nextRepeat && repeats < 2) {
            for (const Endpoint& e : sockets) SendQuery(e, interfaces, query);
            nextRepeat = now + std::chrono::milliseconds(2000);
            ++repeats;
        }
        if (now >= nextFollowUp) {
            const auto followUps = collector.FollowUps();
            if (!followUps.empty()) {
                const auto ask = BuildQuery(followUps);
                for (const Endpoint& e : sockets) SendQuery(e, interfaces, ask);
            }
            nextFollowUp = now + std::chrono::milliseconds(250);
        }

        fd_set readable;
        FD_ZERO(&readable);
        SocketHandle highest = 0;
        bool any = false;
        for (const Endpoint& e : sockets) {
            if (e.socket == kNoSocket) continue;
            FD_SET(e.socket, &readable);
            highest = std::max(highest, e.socket);
            any = true;
        }
        if (!any) break;
        timeval wait{0, 50000};
        if (select(static_cast<int>(highest + 1), &readable, nullptr, nullptr, &wait) <= 0) continue;
        for (const Endpoint& e : sockets) {
            if (e.socket == kNoSocket || !FD_ISSET(e.socket, &readable)) continue;
            sockaddr_storage from{};
            socklen_t fromLength = sizeof from;
            const auto n = recvfrom(e.socket, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0,
                                    reinterpret_cast<sockaddr*>(&from), &fromLength);
            if (n <= 0) continue;
            Message message;
            if (!Parse(buffer.data(), static_cast<size_t>(n), message)) continue;
            if (!(message.Flags & 0x8000)) continue;   // a query, perhaps our own
            collector.Add(message, AddressText(from));
        }
    }
    for (const Endpoint& e : sockets) {
        if (e.socket != kNoSocket) CloseSocket(e.socket);
    }
}

}  // namespace

// ===== CODEC =====

std::vector<uint8_t> BuildQuery(const std::vector<Question>& questions, uint16_t id) {
    std::vector<uint8_t> out;
    Put16(out, id);
    Put16(out, 0);
    Put16(out, static_cast<uint16_t>(questions.size()));
    Put16(out, 0);
    Put16(out, 0);
    Put16(out, 0);
    for (const Question& q : questions) {
        WriteName(out, q.Name);
        Put16(out, q.Type);
        Put16(out, static_cast<uint16_t>(ClassIn | (q.UnicastResponse ? 0x8000 : 0)));
    }
    return out;
}

std::vector<uint8_t> BuildResponse(const std::vector<Record>& records, uint16_t id) {
    std::vector<uint8_t> out;
    Put16(out, id);
    Put16(out, 0x8400);
    Put16(out, 0);
    Put16(out, static_cast<uint16_t>(records.size()));
    Put16(out, 0);
    Put16(out, 0);
    for (const Record& r : records) {
        WriteName(out, r.Name);
        Put16(out, r.Type);
        Put16(out, static_cast<uint16_t>(r.Class | (r.CacheFlush ? 0x8000 : 0)));
        Put32(out, r.Ttl);
        std::vector<uint8_t> data;
        switch (r.Type) {
            case TypePtr: WriteName(data, r.Target); break;
            case TypeSrv:
                Put16(data, r.Priority);
                Put16(data, r.Weight);
                Put16(data, r.Port);
                WriteName(data, r.Target);
                break;
            case TypeTxt:
                for (const std::string& s : r.Txt) {
                    const size_t n = std::min<size_t>(s.size(), 255);
                    data.push_back(static_cast<uint8_t>(n));
                    data.insert(data.end(), s.begin(), s.begin() + static_cast<std::ptrdiff_t>(n));
                }
                if (r.Txt.empty()) data.push_back(0);
                break;
            case TypeA: {
                in_addr a{};
                inet_pton(AF_INET, r.Address.c_str(), &a);
                const auto* p = reinterpret_cast<const uint8_t*>(&a);
                data.assign(p, p + 4);
                break;
            }
            case TypeAaaa: {
                in6_addr a{};
                inet_pton(AF_INET6, r.Address.c_str(), &a);
                const auto* p = reinterpret_cast<const uint8_t*>(&a);
                data.assign(p, p + 16);
                break;
            }
            default: break;
        }
        Put16(out, static_cast<uint16_t>(data.size()));
        out.insert(out.end(), data.begin(), data.end());
    }
    return out;
}

bool Parse(const uint8_t* b, size_t size, Message& out) {
    out = Message{};
    if (size < 12) return false;
    out.Id = Get16(b);
    out.Flags = Get16(b + 2);
    const uint16_t qd = Get16(b + 4);
    const uint32_t records = static_cast<uint32_t>(Get16(b + 6)) + Get16(b + 8) + Get16(b + 10);
    size_t offset = 12;
    for (uint16_t i = 0; i < qd; ++i) {
        Question q;
        if (!ReadName(b, size, offset, q.Name) || offset + 4 > size) return false;
        q.Type = Get16(b + offset);
        q.UnicastResponse = (Get16(b + offset + 2) & 0x8000) != 0;
        offset += 4;
        out.Questions.push_back(std::move(q));
    }
    for (uint32_t i = 0; i < records; ++i) {
        Record r;
        if (!ReadName(b, size, offset, r.Name) || offset + 10 > size) return false;
        r.Type = Get16(b + offset);
        const uint16_t cls = Get16(b + offset + 2);
        r.Class = cls & 0x7FFF;
        r.CacheFlush = (cls & 0x8000) != 0;
        r.Ttl = Get32(b + offset + 4);
        const uint16_t length = Get16(b + offset + 8);
        offset += 10;
        if (offset + length > size) return false;
        const size_t end = offset + length;
        switch (r.Type) {
            case TypePtr: {
                size_t at = offset;
                if (!ReadName(b, size, at, r.Target)) return false;
                break;
            }
            case TypeSrv: {
                if (length < 7) return false;
                r.Priority = Get16(b + offset);
                r.Weight = Get16(b + offset + 2);
                r.Port = Get16(b + offset + 4);
                size_t at = offset + 6;
                if (!ReadName(b, size, at, r.Target)) return false;
                break;
            }
            case TypeTxt: {
                size_t at = offset;
                while (at < end) {
                    const uint8_t n = b[at++];
                    if (at + n > end) return false;
                    if (n) r.Txt.emplace_back(reinterpret_cast<const char*>(b + at), n);
                    at += n;
                }
                break;
            }
            case TypeA: {
                if (length != 4) return false;
                char text[INET_ADDRSTRLEN] = {};
                inet_ntop(AF_INET, b + offset, text, sizeof text);
                r.Address = text;
                break;
            }
            case TypeAaaa: {
                if (length != 16) return false;
                char text[INET6_ADDRSTRLEN] = {};
                inet_ntop(AF_INET6, b + offset, text, sizeof text);
                r.Address = text;
                break;
            }
            default: break;
        }
        offset = end;
        out.Answers.push_back(std::move(r));
    }
    return true;
}

std::map<std::string, std::string> TxtToMap(const std::vector<std::string>& txt) {
    std::map<std::string, std::string> out;
    for (const std::string& entry : txt) {
        const size_t eq = entry.find('=');
        const std::string key = entry.substr(0, eq);
        if (key.empty() || out.count(key)) continue;   // the first of a repeated key wins (RFC 6763 §6.4)
        out[key] = eq == std::string::npos ? "" : entry.substr(eq + 1);
    }
    return out;
}

// ===== COLLECTOR =====

Collector::Collector(std::string serviceName) : service(Lower(std::move(serviceName))) {}

void Collector::Add(const Message& message, const std::string& sourceAddress) {
    // A subtype's PTR ("_L840._sub._matterc._udp.local") names instances of
    // the base service.
    std::string base = service;
    const size_t sub = base.find("._sub.");
    if (sub != std::string::npos) base = base.substr(sub + 6);
    for (const Record& r : message.Answers) {
        const std::string name = Lower(r.Name);
        if (r.Type == TypePtr && (name == service || name == base)) {
            const std::string target = Lower(r.Target);
            if (Lower(AfterFirstLabel(r.Target)) != base) continue;
            if (std::find(instances.begin(), instances.end(), target) == instances.end()) {
                instances.push_back(target);
            }
            if (!spelling.count(target)) spelling[target] = r.Target;
            source[target] = sourceAddress;
        }
    }
    for (const Record& r : message.Answers) {
        const std::string name = Lower(r.Name);
        if (r.Type == TypeSrv) {
            srv[name] = r;
            if (!source.count(name)) source[name] = sourceAddress;
        } else if (r.Type == TypeTxt) {
            txt[name] = r.Txt;
        } else if (r.Type == TypeA || r.Type == TypeAaaa) {
            std::string address = r.Address;
            // A link-local IPv6 address means nothing without its interface:
            // take the interface the answer came in on.
            const size_t percent = sourceAddress.find('%');
            if (r.Type == TypeAaaa && Lower(address).rfind("fe80:", 0) == 0 && percent != std::string::npos) {
                address += sourceAddress.substr(percent);
            }
            auto& list = addresses[name];
            if (std::find(list.begin(), list.end(), address) == list.end()) list.push_back(address);
        }
    }
}

std::vector<ServiceInstance> Collector::Instances() const {
    std::vector<ServiceInstance> out;
    std::string base = service;
    const size_t sub = base.find("._sub.");
    if (sub != std::string::npos) base = base.substr(sub + 6);
    std::vector<std::string> names = instances;
    // A Resolve() collects one named instance without a PTR record.
    for (const auto& [name, record] : srv) {
        if (std::find(names.begin(), names.end(), name) == names.end() && name == service) names.push_back(name);
    }
    for (const std::string& name : names) {
        ServiceInstance instance;
        auto s = srv.find(name);
        auto spelled = spelling.find(name);
        instance.FullName = s != srv.end() ? s->second.Name : spelled != spelling.end() ? spelled->second : name;
        instance.Instance = FirstLabel(instance.FullName);
        instance.Service = AfterFirstLabel(instance.FullName);
        if (s != srv.end()) {
            instance.Host = s->second.Target;
            instance.Port = s->second.Port;
            auto a = addresses.find(Lower(s->second.Target));
            if (a != addresses.end()) {
                for (const std::string& address : a->second) {
                    if (address.find(':') != std::string::npos) instance.Addresses.push_back(address);
                }
                for (const std::string& address : a->second) {
                    if (address.find(':') == std::string::npos) instance.Addresses.push_back(address);
                }
            }
        }
        auto t = txt.find(name);
        if (t != txt.end()) instance.Txt = TxtToMap(t->second);
        auto from = source.find(name);
        if (from != source.end()) instance.SourceAddress = from->second;
        out.push_back(std::move(instance));
    }
    return out;
}

std::vector<Question> Collector::FollowUps() const {
    std::vector<Question> out;
    std::vector<std::string> names = instances;
    if (names.empty() && service.find("._sub.") == std::string::npos && !AfterFirstLabel(service).empty() &&
        service.rfind("_", 0) != 0) {
        names.push_back(service);   // Resolve(): the instance itself
    }
    for (const std::string& name : names) {
        auto s = srv.find(name);
        if (s == srv.end()) out.push_back({name, TypeSrv, false});
        if (!txt.count(name)) out.push_back({name, TypeTxt, false});
        if (s != srv.end() && !addresses.count(Lower(s->second.Target))) {
            out.push_back({s->second.Target, TypeAaaa, false});
            out.push_back({s->second.Target, TypeA, false});
        }
    }
    return out;
}

// ===== QUERIER =====

std::vector<ServiceInstance> Querier::Browse(const std::string& service, int timeoutMs) {
    Collector collector(service);
    Run({{service, TypePtr, false}}, timeoutMs, collector, nullptr);
    return collector.Instances();
}

bool Querier::Resolve(const std::string& fullName, int timeoutMs, ServiceInstance& out) {
    Collector collector(fullName);
    Run({{fullName, TypeSrv, false}, {fullName, TypeTxt, false}}, timeoutMs, collector,
        [](const Collector& c) {
            const auto found = c.Instances();
            return !found.empty() && found.front().Complete() && !found.front().Txt.empty();
        });
    const auto found = collector.Instances();
    if (found.empty() || found.front().Port == 0) return false;
    out = found.front();
    if (out.Addresses.empty() && !out.SourceAddress.empty()) out.Addresses.push_back(out.SourceAddress);
    return true;
}

}  // namespace Mdns
}  // namespace SmartHome
}  // namespace UltraCanvas
