// SmartHome/tests/ThreadBorderRouterTest.cpp
// The Thread backend: reading a border router's _meshcop._udp announcement,
// and - where this computer takes multicast - the whole backend finding a
// border router that a responder in this process pretends to be.
//
// Author: UltraCanvas Framework

#include "SmartHomeMdns.h"
#include "ThreadProtocol.h"

#include <atomic>
#include <cstdio>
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

using namespace UltraCanvas::SmartHome;

static int failures = 0;

static void Check(bool condition, const char* what) {
    if (condition) { std::printf("ok  %s\n", what); }
    else           { std::printf("FAIL %s\n", what); ++failures; }
    std::fflush(stdout);
}

// What an OpenThread border router sends (ot-br-posix, border_agent.cpp),
// leader of its partition with the interface up: sb = connection mode 1
// (bit 0), interface active (2 << 3), availability high (1 << 5), role
// leader (3 << 9) = 0x00000631.
static std::vector<std::string> MeshcopTxt() {
    return {"rv=1",
            "tv=1.3.0",
            "nn=MyHome",
            "vn=OpenThread",
            "mn=BorderRouter",
            std::string("xp=") + std::string("\xDE\xAD\x00\xEF\x12\x34\x56\x78", 8),
            std::string("xa=") + std::string("\x02\x11\x22\x33\x44\x55\x66\x77", 8),
            std::string("sb=") + std::string("\x00\x00\x06\x31", 4),
            std::string("pt=") + std::string("\x12\x34\x56\x78", 4)};
}

static void ParseTests() {
    const auto router = ThreadProtocol::ParseMeshcop(Mdns::TxtToMap(MeshcopTxt()));
    Check(router.NetworkName == "MyHome", "network name");
    Check(router.ExtendedPanId == 0xDEAD00EF12345678ULL, "extended PAN ID, zero byte and all");
    Check(router.ExtendedAddress == 0x0211223344556677ULL, "border router's extended address");
    Check(router.PartitionId == 0x12345678u, "partition id");
    Check(router.InterfaceActive, "state bitmap: the Thread interface is up");
    Check(router.Role == ThreadDeviceRole::Leader, "state bitmap: leader");
    Check(router.VendorName == "OpenThread" && router.ThreadVersion == "1.3.0", "vendor and Thread version");

    std::map<std::string, std::string> hex = {{"nn", "Lab"}, {"xp", "dead00ef12345678"}, {"sb", "00000431"}};
    const auto asHex = ThreadProtocol::ParseMeshcop(hex);
    Check(asHex.ExtendedPanId == 0xDEAD00EF12345678ULL && asHex.Role == ThreadDeviceRole::Router,
          "the same values sent as hex text");
}

#ifndef _WIN32

static void LiveTest() {
    const int s = socket(AF_INET, SOCK_DGRAM, 0);
    int on = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(5353);
    bool joined = false;
    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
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
    }
    if (!joined) {
        std::printf("skip the live border router: no multicast here\n");
        close(s);
        return;
    }
    std::atomic<bool> stop{false};
    std::thread responder([&] {
        std::vector<uint8_t> buffer(2000);
        while (!stop) {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(s, &set);
            timeval tv{0, 50000};
            if (select(s + 1, &set, nullptr, nullptr, &tv) <= 0) continue;
            sockaddr_in from{};
            socklen_t length = sizeof from;
            const auto n = recvfrom(s, buffer.data(), buffer.size(), 0, reinterpret_cast<sockaddr*>(&from), &length);
            Mdns::Message q;
            if (n <= 0 || !Mdns::Parse(buffer.data(), static_cast<size_t>(n), q) || (q.Flags & 0x8000)) continue;
            bool ours = false;
            for (const auto& question : q.Questions) ours |= question.Name.find("_meshcop") != std::string::npos;
            if (!ours) continue;
            Mdns::Record ptr;
            ptr.Name = "_meshcop._udp.local";
            ptr.Type = Mdns::TypePtr;
            ptr.Target = "Kitchen hub._meshcop._udp.local";
            Mdns::Record srv;
            srv.Name = ptr.Target;
            srv.Type = Mdns::TypeSrv;
            srv.Port = 49154;
            srv.Target = "kitchen-hub.local";
            Mdns::Record txt;
            txt.Name = ptr.Target;
            txt.Type = Mdns::TypeTxt;
            txt.Txt = MeshcopTxt();
            Mdns::Record a;
            a.Name = "kitchen-hub.local";
            a.Type = Mdns::TypeA;
            a.Address = "127.0.0.1";
            const auto reply = Mdns::BuildResponse({ptr, srv, txt, a});
            sockaddr_in to = from;
            if (ntohs(from.sin_port) == 5353) inet_pton(AF_INET, "224.0.0.251", &to.sin_addr);
            sendto(s, reply.data(), reply.size(), 0, reinterpret_cast<sockaddr*>(&to), sizeof to);
        }
    });

    {
        ThreadProtocol thread;
        Check(thread.IsHardwareAvailable(), "a border router on the network counts as the adapter");
        Check(thread.Initialize(), "Initialize finds it");
        const auto devices = thread.GetPairedDevices();
        Check(devices.size() == 1 && devices[0].Category == SmartHomeDeviceCategory::Gateway &&
                  devices[0].Name == "Kitchen hub" && devices[0].Manufacturer == "OpenThread",
              "it is a Gateway device named after its announcement");
        Check(thread.GetNetworkInfo().NetworkName == "MyHome", "the network is named");
        Check(thread.GetExtendedPanId() == 0xDEAD00EF12345678ULL, "and its extended PAN ID known");
        const auto topology = thread.GetTopology();
        Check(topology.Nodes.size() == 1 && topology.Nodes[0].IsBorderRouter && topology.Nodes[0].IsCoordinator,
              "the topology has the border router as leader");
        Check(!thread.FormNetwork("x") && !thread.StartPairing(10), "forming and pairing are refused, not faked");
        thread.Shutdown();
    }
    stop = true;
    responder.join();
    close(s);
}

#endif

int main() {
    ParseTests();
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
