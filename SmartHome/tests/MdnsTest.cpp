// SmartHome/tests/MdnsTest.cpp
// The SmartHome module's mDNS querier: the DNS codec on hand-made packets, the
// collector, and - where this computer has a multicast-capable interface - a
// browse against a responder running in this process.
//
// Author: UltraCanvas Framework

#include "SmartHomeMdns.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#ifndef _WIN32
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

using namespace UltraCanvas::SmartHome::Mdns;
using Bytes = std::vector<uint8_t>;

static int failures = 0;

static void Check(bool condition, const char* what) {
    if (condition) { std::printf("ok  %s\n", what); }
    else           { std::printf("FAIL %s\n", what); ++failures; }
    std::fflush(stdout);
}

static std::vector<Record> MeshcopRecords() {
    Record ptr;
    ptr.Name = "_meshcop._udp.local";
    ptr.Type = TypePtr;
    ptr.Ttl = 4500;
    ptr.Target = "OpenThread BR 4A2F._meshcop._udp.local";
    Record srv;
    srv.Name = ptr.Target;
    srv.Type = TypeSrv;
    srv.Ttl = 120;
    srv.Port = 49154;
    srv.Target = "otbr-4a2f.local";
    Record txt;
    txt.Name = ptr.Target;
    txt.Type = TypeTxt;
    txt.Ttl = 4500;
    txt.Txt = {"rv=1", "nn=MyHome", "vn=OpenThread", "mn=BorderRouter", "tv=1.3.0", "xp=" + std::string("\xDE\xAD\x00\xEF\x01\x02\x03\x04", 8)};
    Record a;
    a.Name = "otbr-4a2f.local";
    a.Type = TypeA;
    a.Ttl = 120;
    a.Address = "192.168.1.40";
    Record aaaa = a;
    aaaa.Type = TypeAaaa;
    aaaa.Address = "fd11:22::1";
    return {ptr, srv, txt, a, aaaa};
}

static void CodecTests() {
    {
        const Bytes query = BuildQuery({{"_matter._tcp.local", TypePtr, false}});
        const Bytes expected = {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0,
                                7, '_', 'm', 'a', 't', 't', 'e', 'r', 4, '_', 't', 'c', 'p', 5, 'l', 'o', 'c', 'a', 'l', 0,
                                0, 12, 0, 1};
        Check(query == expected, "a PTR query for _matter._tcp.local, byte for byte");
    }
    {
        Message m;
        const Bytes response = BuildResponse(MeshcopRecords());
        Check(Parse(response.data(), response.size(), m) && m.Answers.size() == 5, "a response round-trips: five records");
        if (m.Answers.size() == 5) {
            Check(m.Answers[0].Target == "OpenThread BR 4A2F._meshcop._udp.local", "PTR target");
            Check(m.Answers[1].Port == 49154 && m.Answers[1].Target == "otbr-4a2f.local", "SRV port and host");
            Check(m.Answers[2].Txt.size() == 6 && m.Answers[2].Txt[5].size() == 11, "TXT keeps a binary value, zero byte and all");
            Check(m.Answers[3].Address == "192.168.1.40" && m.Answers[4].Address == "fd11:22::1", "A and AAAA as text");
        }
        Collector c("_meshcop._udp.local");
        c.Add(m, "192.168.1.40");
        const auto found = c.Instances();
        Check(found.size() == 1, "the collector finds one instance");
        if (found.size() == 1) {
            Check(found[0].Instance == "OpenThread BR 4A2F" && found[0].Host == "otbr-4a2f.local" && found[0].Port == 49154,
                  "instance name, host and port");
            Check(found[0].Addresses.size() == 2 && found[0].Addresses[0] == "fd11:22::1", "IPv6 address listed first");
            Check(found[0].Txt.at("nn") == "MyHome" && found[0].Txt.at("xp").size() == 8, "TXT keys, binary extended PAN ID intact");
        }
        Check(c.FollowUps().empty(), "nothing left to ask for");
    }
    {
        // A compressed response as a responder writes it: the SRV's name points
        // back into the PTR's rdata, the host into the SRV.
        Bytes b = {0x00, 0x00, 0x84, 0x00, 0, 0, 0, 2, 0, 0, 0, 0};
        // offset 12: "_hap._tcp.local"
        const Bytes service = {4, '_', 'h', 'a', 'p', 4, '_', 't', 'c', 'p', 5, 'l', 'o', 'c', 'a', 'l', 0};
        b.insert(b.end(), service.begin(), service.end());
        b.insert(b.end(), {0, 12, 0, 1, 0, 0, 0x11, 0x94, 0, 7});
        // rdata at offset 39: "Lamp" + pointer to 12
        b.insert(b.end(), {4, 'L', 'a', 'm', 'p', 0xC0, 12});
        // SRV record named by a pointer to 39
        b.insert(b.end(), {0xC0, 39, 0, 33, 0x80, 1, 0, 0, 0, 120, 0, 13, 0, 0, 0, 0, 0x1F, 0x90});
        b.insert(b.end(), {4, 'l', 'a', 'm', 'p', 0xC0, 22});   // "lamp" + ".local" (offset of "\x05local")
        Message m;
        Check(Parse(b.data(), b.size(), m) && m.Answers.size() == 2, "a compressed response parses");
        if (m.Answers.size() == 2) {
            Check(m.Answers[1].Name == "Lamp._hap._tcp.local" && m.Answers[1].CacheFlush, "SRV name through a pointer, cache-flush bit");
            Check(m.Answers[1].Port == 8080 && m.Answers[1].Target == "lamp.local", "SRV target through a pointer");
        }
    }
    {
        Bytes loop = {0, 0, 0x84, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 1, 0, 4, 1, 2, 3, 4};
        Message m;
        Check(!Parse(loop.data(), loop.size(), m), "a name that points at itself is refused");
        Bytes cut = BuildResponse(MeshcopRecords());
        cut.resize(cut.size() - 3);
        Check(!Parse(cut.data(), cut.size(), m), "a truncated response is refused");
    }
    {
        Record dotted;
        dotted.Name = "_meshcop._udp.local";
        dotted.Type = TypePtr;
        dotted.Target = "Home\\.Router._meshcop._udp.local";
        const Bytes b = BuildResponse({dotted});
        Message m;
        Check(Parse(b.data(), b.size(), m) && m.Answers.size() == 1 && m.Answers[0].Target == dotted.Target,
              "an instance label containing a dot survives");
        Collector c("_meshcop._udp.local");
        c.Add(m, "");
        const auto found = c.Instances();
        Check(found.size() == 1 && found[0].Instance == "Home.Router", "and reads back unescaped");
    }
}

#ifndef _WIN32

// Answers queries for _uctest._udp.local the way a real responder does:
// by unicast to a querier that asked from a port other than 5353.
static void LiveTest() {
    const int s = socket(AF_INET, SOCK_DGRAM, 0);
    int on = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(5353);
    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
        std::printf("skip the live browse: port 5353 is not ours to share here\n");
        close(s);
        return;
    }
    bool joined = false;
    ifaddrs* list = nullptr;
    getifaddrs(&list);
    for (ifaddrs* it = list; it; it = it->ifa_next) {
        if (!it->ifa_addr || it->ifa_addr->sa_family != AF_INET || !(it->ifa_flags & IFF_UP)) continue;
        ip_mreq group{};
        inet_pton(AF_INET, "224.0.0.251", &group.imr_multiaddr);
        group.imr_interface = reinterpret_cast<sockaddr_in*>(it->ifa_addr)->sin_addr;
        if (setsockopt(s, IPPROTO_IP, IP_ADD_MEMBERSHIP, &group, sizeof group) == 0) joined = true;
    }
    if (list) freeifaddrs(list);
    if (!joined) {
        std::printf("skip the live browse: no interface takes multicast\n");
        close(s);
        return;
    }
    std::atomic<bool> stop{false};
    std::thread responder([&] {
        Bytes buffer(2000);
        while (!stop) {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(s, &set);
            timeval tv{0, 50000};
            if (select(s + 1, &set, nullptr, nullptr, &tv) <= 0) continue;
            sockaddr_in from{};
            socklen_t length = sizeof from;
            const auto n = recvfrom(s, buffer.data(), buffer.size(), 0, reinterpret_cast<sockaddr*>(&from), &length);
            Message q;
            if (n <= 0 || !Parse(buffer.data(), static_cast<size_t>(n), q) || (q.Flags & 0x8000) || q.Questions.empty()) continue;
            if (q.Questions[0].Name != "_uctest._udp.local" && q.Questions[0].Name.find("_uctest") == std::string::npos) continue;
            Record ptr;
            ptr.Name = "_uctest._udp.local";
            ptr.Type = TypePtr;
            ptr.Target = "Test device._uctest._udp.local";
            Record srv;
            srv.Name = ptr.Target;
            srv.Type = TypeSrv;
            srv.Port = 5540;
            srv.Target = "uctest.local";
            Record txt;
            txt.Name = ptr.Target;
            txt.Type = TypeTxt;
            txt.Txt = {"D=3840", "CM=1"};
            Record a;
            a.Name = "uctest.local";
            a.Type = TypeA;
            a.Address = "127.0.0.1";
            const Bytes reply = BuildResponse({ptr, srv, txt, a});
            sockaddr_in to = from;
            if (ntohs(from.sin_port) == 5353) inet_pton(AF_INET, "224.0.0.251", &to.sin_addr);
            sendto(s, reply.data(), reply.size(), 0, reinterpret_cast<sockaddr*>(&to), sizeof to);
        }
    });
    const auto found = Querier::Browse("_uctest._udp.local", 1500);
    stop = true;
    responder.join();
    close(s);
    Check(found.size() == 1, "a live browse finds the responder");
    if (found.size() == 1) {
        Check(found[0].Port == 5540 && found[0].Txt.count("D") && found[0].Txt.at("D") == "3840" &&
                  !found[0].Addresses.empty(),
              "with its port, TXT and address");
    }
}

#endif

int main() {
    CodecTests();
#ifndef _WIN32
    LiveTest();
#endif
    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
