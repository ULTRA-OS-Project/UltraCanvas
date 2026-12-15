// SmartHome/tests/ZigbeeNcpTest.cpp
// Runs the whole Zigbee backend against a fake EZSP stick on a pseudo
// terminal: ASH framing and acknowledgements, the EZSP start-up, a network
// the stick resumes, two devices that join by announcing themselves (a
// colour light and a battery door sensor), their interviews, the bindings,
// reporting and IAS enrolment the coordinator sets up, state read through
// the device objects, commands and the reports they cause, a report a
// device sends on its own, install-code keys, scenes stored on a group, the
// mesh's neighbour and routing tables, and a restart that brings the devices
// back from the saved list without an interview. The first part checks how
// ZCL values are read as numbers, the install-code hash against its published
// vector, and the table decoders. A pseudo terminal is POSIX, so on Windows
// only that first part runs.
//
// Author: UltraCanvas Framework

#include "UltraCanvasPathUtf8.h"
#include "ZigbeeProtocol.h"
#include "ZigbeeInstallCode.h"
#include "AshCodec.h"
#include "EzspFrame.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <set>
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
#define ZIGBEE_TEST_HAS_PTY 1
#endif

using namespace UltraCanvas::SmartHome;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
using Bytes = std::vector<uint8_t>;

static int failures = 0;

static void Check(bool condition, const std::string& what) {
    if (condition) std::printf("ok  %s\n", what.c_str());
    else {
        std::printf("FAIL %s\n", what.c_str());
        ++failures;
    }
    std::fflush(stdout);
}

static bool WaitFor(const std::function<bool()>& condition, int ms = 10000) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < until) {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return condition();
}

// ===== ZCL VALUES =====

static ZigbeeAttributeValue Value(uint8_t type, Bytes bytes) {
    ZigbeeAttributeValue v;
    v.DataType = type;
    v.Value = std::move(bytes);
    return v;
}

static void ValueTests() {
    double n = 0;
    Check(ZigbeeProtocol::ZclNumber(Value(0x10, {0x01}), n) && n == 1, "bool true reads as 1");
    Check(!ZigbeeProtocol::ZclNumber(Value(0x10, {0xFF}), n), "bool 0xFF is no value");
    Check(ZigbeeProtocol::ZclNumber(Value(0x29, {0x66, 0x08}), n) && n == 2150, "int16 2150 (21.50 °C)");
    Check(ZigbeeProtocol::ZclNumber(Value(0x29, {0x0C, 0xFE}), n) && n == -500, "int16 -500 (-5.00 °C)");
    Check(!ZigbeeProtocol::ZclNumber(Value(0x29, {0x00, 0x80}), n), "int16 0x8000 is no value");
    Check(ZigbeeProtocol::ZclNumber(Value(0x2A, {0xFF, 0xFF, 0xFF}), n) && n == -1, "int24 -1");
    Check(ZigbeeProtocol::ZclNumber(Value(0x20, {0xFE}), n) && n == 254, "uint8 254");
    Check(!ZigbeeProtocol::ZclNumber(Value(0x20, {0xFF}), n), "uint8 0xFF is no value");
    Check(ZigbeeProtocol::ZclNumber(Value(0x25, {0x10, 0x27, 0, 0, 0, 0}), n) && n == 10000, "uint48 10000");
    Check(ZigbeeProtocol::ZclNumber(Value(0x31, {0x15, 0x00}), n) && n == 0x15, "enum16 contact zone type");
    Check(ZigbeeProtocol::ZclNumber(Value(0x19, {0xFF, 0xFF}), n) && n == 0xFFFF, "bitmap16 all ones is a value");
    Check(ZigbeeProtocol::ZclNumber(Value(0x38, {0x00, 0x3C}), n) && n == 1.0, "half float 1.0");
    Check(ZigbeeProtocol::ZclNumber(Value(0x39, {0x00, 0x00, 0xC0, 0x3F}), n) && n == 1.5, "single 1.5");
    Check(!ZigbeeProtocol::ZclNumber(Value(0x42, {0x02, 'h', 'i'}), n), "a string is not a number");
    Check(!ZigbeeProtocol::ZclNumber(Value(0x21, {0x01}), n), "a short uint16 is not read");

    // ----- install codes (the vector Silicon Labs publishes in AN1089) -----
    {
        namespace IC = ZigbeeInstallCode;
        const char* check = "123456789";
        Check(IC::Crc(reinterpret_cast<const uint8_t*>(check), 9) == 0x906E, "CRC-16/X-25 check value 906E");
        const Bytes code = IC::ParseHex("83FED340-7A939723-A5C639B2-6916D505 C3B5");
        Check(IC::IsValid(code), "the published 16-byte code and its CRC C3B5 check out");
        const auto key = IC::LinkKey(code);
        const Bytes expected = IC::ParseHex("66B6900981E1EE3CA4206B6B861C02BB");
        Check(Bytes(key.begin(), key.end()) == expected, "its link key is 66B69009 81E1EE3C A4206B6B 861C02BB");
        Bytes broken = code;
        broken.back() ^= 0x01;
        Check(!IC::IsValid(broken) && !IC::IsValid(Bytes(code.begin(), code.end() - 1)),
              "a wrong CRC or a wrong length is refused");
        IC::Commissioning parsed;
        Check(IC::ParseCommissioning("Z:00158D0000000003$I:83FED3407A939723A5C639B26916D505C3B5%G$M:1234", parsed) &&
                  parsed.Eui64 == 0x00158D0000000003ull && parsed.Code == code,
              "a Zigbee QR text: Z: the EUI-64, $I: the code");
        Check(IC::ParseCommissioning("00158D0000000003 83FED3407A939723A5C639B26916D505C3B5", parsed) &&
                  parsed.Eui64 == 0x00158D0000000003ull,
              "the EUI-64 and the code written out");
        Check(!IC::ParseCommissioning("Z:00158D00$I:1234", parsed), "a short QR text is refused");
    }

    // ----- Mgmt_Lqi_rsp and Mgmt_Rtg_rsp -----
    {
        Bytes lqi{0x07, 0x00, 0x05, 0x02, 0x01};
        Ezsp::AppendU64(lqi, 0x1122334455667788ull);
        Ezsp::AppendU64(lqi, 0x00158D0000000002ull);
        lqi.insert(lqi.end(), {0x78, 0x56});
        lqi.push_back(0x16);   // end device (2), receiver on when idle (1 << 2), its child (1 << 4)
        lqi.push_back(0x02);
        lqi.push_back(0x02);   // depth
        lqi.push_back(0xB4);   // LQI 180
        const auto r = Ezsp::Zdo::DecodeMgmtLqiRsp(lqi);
        Check(r && r->Total == 5 && r->Start == 2 && r->Entries.size() == 1 && r->Entries[0].Nwk == 0x5678 &&
                  r->Entries[0].DeviceType == 2 && r->Entries[0].Relationship == 1 && r->Entries[0].RxOnWhenIdle == 1 &&
                  r->Entries[0].Depth == 2 && r->Entries[0].Lqi == 180,
              "Mgmt_Lqi_rsp: entry 3 of 5, a child end device at depth 2, LQI 180");
        lqi.pop_back();
        Check(!Ezsp::Zdo::DecodeMgmtLqiRsp(lqi), "Mgmt_Lqi_rsp cut short is refused");
        const auto rtg = Ezsp::Zdo::DecodeMgmtRtgRsp({0x08, 0x00, 0x01, 0x00, 0x01, 0x78, 0x56, 0x00, 0x34, 0x12});
        Check(rtg && rtg->Entries.size() == 1 && rtg->Entries[0].Destination == 0x5678 &&
                  rtg->Entries[0].NextHop == 0x1234 && rtg->Entries[0].RouteStatus == 0,
              "Mgmt_Rtg_rsp: 0x5678 through 0x1234, active");
        const auto refused = Ezsp::Zdo::DecodeMgmtLqiRsp({0x09, 0x84});
        Check(refused && refused->StatusCode == 0x84 && refused->Entries.empty(), "a router that does not support it says so");
    }
}

#if ZIGBEE_TEST_HAS_PTY

// ===== THE FAKE STICK =====

constexpr uint64_t kExtendedPanId = 0xDDDDDDDDDDDD1234ull;
constexpr uint64_t kCoordinatorIeee = 0x00124B00C0FFEE01ull;

static void Put16(Bytes& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v));
    out.push_back(static_cast<uint8_t>(v >> 8));
}

static Bytes Str(const std::string& s) {
    Bytes b{static_cast<uint8_t>(s.size())};
    b.insert(b.end(), s.begin(), s.end());
    return b;
}

struct FakeEndpoint {
    uint8_t Id = 1;
    uint16_t Profile = 0x0104;
    uint16_t Device = 0;
    std::vector<uint16_t> In, Out;
};

struct FakeAttr {
    uint8_t Type = 0;
    Bytes Value;
};

struct FakeDevice {
    uint64_t Ieee = 0;
    uint16_t Nwk = 0;
    uint8_t LogicalType = 1;   // 1 router, 2 end device
    std::vector<FakeEndpoint> Endpoints;
    std::map<uint64_t, FakeAttr> Attrs;   // ep << 32 | cluster << 16 | attribute
    std::vector<std::pair<uint16_t, uint8_t>> Commands;   // cluster-specific, received
    std::set<std::pair<uint16_t, uint64_t>> Bindings;     // cluster, destination
    std::set<uint32_t> Reporting;                         // cluster << 16 | attribute
    bool Enrolled = false;
    uint8_t Tsn = 0;

    static uint64_t Key(uint8_t ep, uint16_t cluster, uint16_t attr) {
        return (static_cast<uint64_t>(ep) << 32) | (static_cast<uint64_t>(cluster) << 16) | attr;
    }
    void Set(uint16_t cluster, uint16_t attr, uint8_t type, Bytes value, uint8_t ep = 1) {
        Attrs[Key(ep, cluster, attr)] = {type, std::move(value)};
    }
    const FakeAttr* Get(uint16_t cluster, uint16_t attr, uint8_t ep = 1) const {
        auto it = Attrs.find(Key(ep, cluster, attr));
        return it == Attrs.end() ? nullptr : &it->second;
    }
};

class FakeNcp {
public:
    bool Start(std::string& slaveName) {
        int slave = -1;
        char name[256] = {};
        if (openpty(&master, &slave, name, nullptr, nullptr) != 0) return false;
        slaveName = name;
        keepSlave = slave;   // keeps the master readable between two hosts
        thread = std::thread([this] { Loop(); });
        return true;
    }
    void Stop() {
        stop = true;
        if (thread.joinable()) thread.join();
        if (keepSlave >= 0) close(keepSlave);
        if (master >= 0) close(master);
    }

    void AddDevice(const FakeDevice& device) {
        std::lock_guard<std::mutex> lock(mutex);
        devices[device.Nwk] = device;
    }
    FakeDevice Device(uint16_t nwk) {
        std::lock_guard<std::mutex> lock(mutex);
        return devices[nwk];
    }
    void SetAttr(uint16_t nwk, uint16_t cluster, uint16_t attr, uint8_t type, Bytes value) {
        std::lock_guard<std::mutex> lock(mutex);
        devices[nwk].Set(cluster, attr, type, std::move(value));
    }

    // Device_annce, as a device broadcasts it when it joins or rejoins.
    void Announce(uint16_t nwk) {
        uint64_t ieee;
        {
            std::lock_guard<std::mutex> lock(mutex);
            ieee = devices[nwk].Ieee;
        }
        Bytes annce{0x55};
        Put16(annce, nwk);
        Ezsp::AppendU64(annce, ieee);
        annce.push_back(0x80);
        FromDevice(nwk, 0x0000, Ezsp::Zdo::kDeviceAnnce, 0, 0, annce);
    }
    // A device reporting an attribute on its own.
    void Report(uint16_t nwk, uint16_t cluster, uint16_t attr) {
        Bytes frame;
        {
            std::lock_guard<std::mutex> lock(mutex);
            frame = ReportFrameLocked(devices[nwk], cluster, {attr});
        }
        FromDevice(nwk, 0x0104, cluster, 1, 1, frame);
    }
    // IAS Zone Status Change Notification.
    void ZoneNotify(uint16_t nwk, uint16_t status) {
        Bytes frame{0x19, 0x20, 0x00};
        Put16(frame, status);
        frame.insert(frame.end(), {0x00, 0x01, 0x00, 0x00});
        {
            std::lock_guard<std::mutex> lock(mutex);
            devices[nwk].Set(0x0500, 0x0002, 0x19, {static_cast<uint8_t>(status), static_cast<uint8_t>(status >> 8)});
        }
        FromDevice(nwk, 0x0104, 0x0500, 1, 1, frame);
    }

    int Resets() const { return resets; }

    // What the host asked the stick to do besides talking to devices.
    struct Multicast { uint16_t Group; uint16_t Cluster; Bytes Contents; };
    std::vector<Multicast> Multicasts() {
        std::lock_guard<std::mutex> lock(mutex);
        return multicasts;
    }
    std::vector<std::pair<uint64_t, Bytes>> TransientKeys() {
        std::lock_guard<std::mutex> lock(mutex);
        return transientKeys;
    }

private:
    // ----- ASH -----

    void WriteBytes(const Bytes& bytes) {
        (void)!write(master, bytes.data(), bytes.size());
    }
    void SendData(const Bytes& ezsp) {
        std::lock_guard<std::mutex> lock(writeMutex);
        WriteBytes(Ash::EncodeData(ezsp, ourFrame, hostNext));
        ourFrame = static_cast<uint8_t>((ourFrame + 1) & 0x07);
    }
    void SendRstAck() {
        Bytes body{0xC1, 0x02, 0x0B};   // RSTACK, version 2, reset by software
        const uint16_t crc = Ash::Crc16(body.data(), body.size());
        body.push_back(static_cast<uint8_t>(crc >> 8));
        body.push_back(static_cast<uint8_t>(crc));
        Bytes wire = Ash::Stuff(body);
        wire.push_back(Ash::kFlag);
        std::lock_guard<std::mutex> lock(writeMutex);
        WriteBytes(wire);
    }

    void Loop() {
        Ash::Reader reader;
        uint8_t buffer[512];
        while (!stop) {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(master, &set);
            timeval tv{0, 50000};
            if (select(master + 1, &set, nullptr, nullptr, &tv) <= 0) continue;
            const ssize_t n = read(master, buffer, sizeof buffer);
            if (n <= 0) continue;
            for (const Ash::Frame& frame : reader.Feed(buffer, static_cast<size_t>(n))) {
                if (frame.Type == Ash::FrameType::Rst) {
                    {
                        std::lock_guard<std::mutex> lock(writeMutex);
                        ourFrame = 0;
                        hostNext = 0;
                        lastHostFrame = -1;
                    }
                    versioned = false;
                    ++resets;
                    SendRstAck();
                    continue;
                }
                if (frame.Type != Ash::FrameType::Data) continue;
                bool repeat;
                {
                    std::lock_guard<std::mutex> lock(writeMutex);
                    repeat = frame.Retransmitted && frame.FrameNumber == lastHostFrame;
                    lastHostFrame = frame.FrameNumber;
                    hostNext = static_cast<uint8_t>((frame.FrameNumber + 1) & 0x07);
                    WriteBytes(Ash::EncodeAck(hostNext));
                }
                if (!repeat) HandleEzsp(frame.Payload);
            }
        }
    }

    // ----- EZSP -----

    void Respond(uint8_t seq, uint16_t id, const Bytes& params) {
        Bytes f{seq, 0x80, 0x01, static_cast<uint8_t>(id), static_cast<uint8_t>(id >> 8)};
        f.insert(f.end(), params.begin(), params.end());
        SendData(f);
    }
    void Callback(uint16_t id, const Bytes& params) {
        Bytes f{0x00, 0x90, 0x01, static_cast<uint8_t>(id), static_cast<uint8_t>(id >> 8)};
        f.insert(f.end(), params.begin(), params.end());
        SendData(f);
    }
    // incomingMessageHandler: what a device sent, as the stick hands it up.
    void FromDevice(uint16_t nwk, uint16_t profile, uint16_t cluster, uint8_t srcEp, uint8_t dstEp,
                    const Bytes& contents) {
        Ezsp::ApsFrame aps;
        aps.ProfileId = profile;
        aps.ClusterId = cluster;
        aps.SourceEndpoint = srcEp;
        aps.DestinationEndpoint = dstEp;
        aps.Sequence = apsSequence++;
        Bytes p{0x00};
        Ezsp::AppendApsFrame(p, aps);
        p.push_back(200);                         // LQI
        p.push_back(static_cast<uint8_t>(-45));   // RSSI
        Put16(p, nwk);
        p.push_back(0xFF);
        p.push_back(0xFF);
        p.push_back(static_cast<uint8_t>(contents.size()));
        p.insert(p.end(), contents.begin(), contents.end());
        Callback(Ezsp::kIncomingMessage, p);
    }

    void HandleEzsp(const Bytes& f) {
        if (!versioned) {
            // Legacy version command: seq, 0x00, 0x00, desired.
            if (f.size() >= 4 && f[2] == 0x00) {
                versioned = true;
                SendData({f[0], 0x80, 0x00, 8, 2, 0x00, 0x07});
            }
            return;
        }
        if (f.size() < 5) return;
        const uint8_t seq = f[0];
        const uint16_t id = static_cast<uint16_t>(f[3] | (f[4] << 8));
        const Bytes params(f.begin() + 5, f.end());
        switch (id) {
            case Ezsp::kNetworkInit:
                Respond(seq, id, {0x00});
                Callback(Ezsp::kStackStatus, {Ezsp::kEmberNetworkUp});
                return;
            case Ezsp::kGetNetworkParams: {
                Bytes p{0x00, 0x01};
                Ezsp::NetworkParameters n;
                n.ExtendedPanId = kExtendedPanId;
                n.PanId = 0x1A2B;
                n.RadioChannel = 15;
                n.Channels = 1u << 15;
                Ezsp::AppendNetworkParameters(p, n);
                Respond(seq, id, p);
                return;
            }
            case Ezsp::kGetEui64: {
                Bytes p;
                Ezsp::AppendU64(p, kCoordinatorIeee);
                Respond(seq, id, p);
                return;
            }
            case Ezsp::kGetNodeId:
                Respond(seq, id, {0x00, 0x00});
                return;
            case Ezsp::kNetworkState:
                Respond(seq, id, {Ezsp::kJoinedNetwork});
                return;
            case Ezsp::kSendUnicast:
                HandleUnicast(seq, params);
                return;
            case Ezsp::kSendMulticast:
                // aps(11) hops radius tag length contents
                if (auto aps = Ezsp::ReadApsFrame(params, 0); aps && params.size() >= 15) {
                    std::lock_guard<std::mutex> lock(mutex);
                    multicasts.push_back({aps->GroupId, aps->ClusterId, Bytes(params.begin() + 15, params.end())});
                }
                Respond(seq, id, {0x00, 0x00});
                return;
            case Ezsp::kSendBroadcast:
                Respond(seq, id, {0x00, 0x00});
                return;
            case Ezsp::kAddTransientLinkKey:
                if (params.size() >= 24) {
                    std::lock_guard<std::mutex> lock(mutex);
                    transientKeys.emplace_back(Ezsp::ReadU64(params, 0), Bytes(params.begin() + 8, params.begin() + 24));
                }
                Respond(seq, id, {0x00});
                return;
            case Ezsp::kNeighborCount:
                Respond(seq, id, {0x01});
                return;
            case Ezsp::kGetNeighbor: {
                // The light, heard well (LQI 220).
                Bytes p{0x00};
                Put16(p, 0x1234);
                p.insert(p.end(), {220, 1, 1, 3});
                Ezsp::AppendU64(p, 0x00158D0000000001ull);
                Respond(seq, id, params.empty() || params[0] != 0 ? Bytes{0x01} : p);
                return;
            }
            case Ezsp::kGetRouteTableEntry: {
                const uint8_t index = params.empty() ? 0xFF : params[0];
                if (index == 0) Respond(seq, id, {0x00, 0x78, 0x56, 0x34, 0x12, 0x00, 0x01, 0x00, 0x00});   // the sensor via the light
                else if (index == 1) Respond(seq, id, {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x00, 0x00, 0x00});   // unused
                else Respond(seq, id, {0x01});   // past the end
                return;
            }
            default:
                Respond(seq, id, {0x00});   // configuration, policies, endpoint, keys
                return;
        }
    }

    // type(1) destination(2) aps(11) tag(1) length(1) contents
    void HandleUnicast(uint8_t seq, const Bytes& p) {
        if (p.size() < 16) {
            Respond(seq, Ezsp::kSendUnicast, {0x66, 0x00});
            return;
        }
        const uint16_t nwk = Ezsp::ReadU16(p, 1);
        auto aps = Ezsp::ReadApsFrame(p, 3);
        const size_t length = p[15];
        if (!aps || 16 + length > p.size()) {
            Respond(seq, Ezsp::kSendUnicast, {0x66, 0x00});
            return;
        }
        const Bytes contents(p.begin() + 16, p.begin() + 16 + static_cast<long>(length));
        bool known;
        {
            std::lock_guard<std::mutex> lock(mutex);
            known = devices.count(nwk) != 0;
        }
        Respond(seq, Ezsp::kSendUnicast, {static_cast<uint8_t>(known ? 0x00 : 0x70), aps->Sequence});
        if (!known) return;
        if (aps->ProfileId == 0x0000) HandleZdo(nwk, aps->ClusterId, contents);
        else HandleZcl(nwk, aps->DestinationEndpoint, aps->ClusterId, contents);
    }

    // ----- ZDO -----

    void HandleZdo(uint16_t nwk, uint16_t cluster, const Bytes& req) {
        if (req.empty()) return;
        const uint8_t tsn = req[0];
        Bytes rsp{tsn, 0x00};
        {
            std::lock_guard<std::mutex> lock(mutex);
            FakeDevice& d = devices[nwk];
            switch (cluster) {
                case Ezsp::Zdo::kNodeDescReq: {
                    Put16(rsp, nwk);
                    Bytes desc(13, 0);
                    desc[0] = d.LogicalType;
                    desc[1] = 0x40;
                    desc[2] = d.LogicalType == 2 ? 0x80 : 0x8E;
                    desc[3] = 0x37;   // manufacturer 0x1037
                    desc[4] = 0x10;
                    rsp.insert(rsp.end(), desc.begin(), desc.end());
                    break;
                }
                case Ezsp::Zdo::kActiveEpReq:
                    Put16(rsp, nwk);
                    rsp.push_back(static_cast<uint8_t>(d.Endpoints.size()));
                    for (const auto& ep : d.Endpoints) rsp.push_back(ep.Id);
                    break;
                case Ezsp::Zdo::kSimpleDescReq: {
                    const uint8_t wanted = req.size() >= 4 ? req[3] : 0;
                    const FakeEndpoint* ep = nullptr;
                    for (const auto& e : d.Endpoints)
                        if (e.Id == wanted) ep = &e;
                    Put16(rsp, nwk);
                    if (!ep) {
                        rsp[1] = 0x82;   // invalid endpoint
                        rsp.push_back(0);
                        break;
                    }
                    Bytes desc{ep->Id};
                    Put16(desc, ep->Profile);
                    Put16(desc, ep->Device);
                    desc.push_back(1);
                    desc.push_back(static_cast<uint8_t>(ep->In.size()));
                    for (uint16_t c : ep->In) Put16(desc, c);
                    desc.push_back(static_cast<uint8_t>(ep->Out.size()));
                    for (uint16_t c : ep->Out) Put16(desc, c);
                    rsp.push_back(static_cast<uint8_t>(desc.size()));
                    rsp.insert(rsp.end(), desc.begin(), desc.end());
                    break;
                }
                case Ezsp::Zdo::kMgmtLqiReq: {
                    // The light's neighbours, one per page: the coordinator
                    // (its parent) and the door sensor (its child).
                    const uint8_t start = req.size() >= 2 ? req[1] : 0;
                    rsp.insert(rsp.end(), {0x02, start, static_cast<uint8_t>(start < 2 ? 1 : 0)});
                    if (start == 0) {
                        Ezsp::AppendU64(rsp, kExtendedPanId);
                        Ezsp::AppendU64(rsp, kCoordinatorIeee);
                        Put16(rsp, 0x0000);
                        rsp.insert(rsp.end(), {0x04, 0x02, 0x00, 230});
                    } else if (start == 1) {
                        Ezsp::AppendU64(rsp, kExtendedPanId);
                        Ezsp::AppendU64(rsp, 0x00158D0000000002ull);
                        Put16(rsp, 0x5678);
                        rsp.insert(rsp.end(), {0x12, 0x02, 0x02, 180});
                    }
                    break;
                }
                case Ezsp::Zdo::kMgmtRtgReq:
                    rsp.insert(rsp.end(), {0x01, 0x00, 0x01, 0x78, 0x56, 0x00, 0x78, 0x56});
                    break;
                case Ezsp::Zdo::kBindReq:
                case Ezsp::Zdo::kUnbindReq:
                    // tsn srcIeee(8) srcEp cluster(2) mode dstIeee(8) dstEp
                    if (req.size() >= 22) {
                        const uint16_t c = Ezsp::ReadU16(req, 10);
                        const uint64_t dst = Ezsp::ReadU64(req, 13);
                        if (cluster == Ezsp::Zdo::kBindReq) d.Bindings.insert({c, dst});
                        else d.Bindings.erase({c, dst});
                    }
                    break;
                default:
                    break;   // leave and the rest: a bare success
            }
        }
        FromDevice(nwk, 0x0000, static_cast<uint16_t>(cluster | 0x8000), 0, 0, rsp);
    }

    // ----- ZCL -----

    static size_t WidthOf(uint8_t type, const Bytes& data, size_t at) {
        if (auto fixed = Ezsp::Zcl::FixedWidth(type)) return *fixed;
        if ((type == 0x41 || type == 0x42) && at < data.size()) return 1u + data[at];
        return 0;
    }

    Bytes ReportFrameLocked(FakeDevice& d, uint16_t cluster, const std::vector<uint16_t>& attrs) {
        Bytes frame{0x18, d.Tsn++, 0x0A};
        for (uint16_t a : attrs) {
            const FakeAttr* attr = d.Get(cluster, a);
            if (!attr) continue;
            Put16(frame, a);
            frame.push_back(attr->Type);
            frame.insert(frame.end(), attr->Value.begin(), attr->Value.end());
        }
        return frame;
    }

    void HandleZcl(uint16_t nwk, uint8_t ep, uint16_t cluster, const Bytes& frame) {
        auto header = Ezsp::Zcl::DecodeHeader(frame);
        if (!header) return;
        const Bytes payload(frame.begin() + static_cast<long>(header->PayloadOffset), frame.end());
        std::vector<std::pair<uint16_t, Bytes>> replies;   // cluster, ZCL frame
        std::vector<uint16_t> changed;
        {
            std::lock_guard<std::mutex> lock(mutex);
            FakeDevice& d = devices[nwk];
            if (!header->ClusterSpecific) {
                Bytes rsp{0x18, header->Tsn};
                switch (header->CommandId) {
                    case 0x00: {   // read attributes
                        rsp.push_back(0x01);
                        for (size_t o = 0; o + 1 < payload.size(); o += 2) {
                            const uint16_t id = Ezsp::ReadU16(payload, o);
                            Put16(rsp, id);
                            const FakeAttr* attr = d.Get(cluster, id, ep);
                            if (!attr) {
                                rsp.push_back(0x86);   // unsupported attribute
                                continue;
                            }
                            rsp.push_back(0x00);
                            rsp.push_back(attr->Type);
                            rsp.insert(rsp.end(), attr->Value.begin(), attr->Value.end());
                        }
                        break;
                    }
                    case 0x02: {   // write attributes
                        size_t o = 0;
                        while (o + 3 <= payload.size()) {
                            const uint16_t id = Ezsp::ReadU16(payload, o);
                            const uint8_t type = payload[o + 2];
                            const size_t width = WidthOf(type, payload, o + 3);
                            if (o + 3 + width > payload.size()) break;
                            d.Set(cluster, id, type, Bytes(payload.begin() + static_cast<long>(o + 3),
                                                           payload.begin() + static_cast<long>(o + 3 + width)), ep);
                            changed.push_back(id);
                            o += 3 + width;
                        }
                        rsp.push_back(0x04);
                        rsp.push_back(0x00);
                        break;
                    }
                    case 0x06:   // configure reporting: direction, id, ...
                        if (payload.size() >= 3) d.Reporting.insert((static_cast<uint32_t>(cluster) << 16) |
                                                                    Ezsp::ReadU16(payload, 1));
                        rsp.push_back(0x07);
                        rsp.push_back(0x00);
                        break;
                    default:
                        return;
                }
                replies.push_back({cluster, rsp});
            } else {
                d.Commands.push_back({cluster, header->CommandId});
                const uint8_t cmd = header->CommandId;
                auto u8 = [](uint8_t v) { return Bytes{v}; };
                if (cluster == 0x0006 && cmd <= 2) {
                    const FakeAttr* on = d.Get(0x0006, 0);
                    const bool now = cmd == 2 ? !(on && on->Value[0]) : cmd == 1;
                    d.Set(0x0006, 0, 0x10, u8(now ? 1 : 0));
                    changed.push_back(0);
                } else if (cluster == 0x0008 && (cmd == 0x00 || cmd == 0x04) && !payload.empty()) {
                    d.Set(0x0008, 0, 0x20, u8(payload[0]));
                    changed.push_back(0);
                    if (cmd == 0x04) d.Set(0x0006, 0, 0x10, u8(payload[0] ? 1 : 0));
                } else if (cluster == 0x0300 && cmd == 0x0A && payload.size() >= 2) {
                    d.Set(0x0300, 0x0007, 0x21, Bytes(payload.begin(), payload.begin() + 2));
                    d.Set(0x0300, 0x0008, 0x30, u8(2));
                    changed = {0x0007, 0x0008};
                } else if (cluster == 0x0300 && cmd == 0x06 && payload.size() >= 2) {
                    d.Set(0x0300, 0x0000, 0x20, u8(payload[0]));
                    d.Set(0x0300, 0x0001, 0x20, u8(payload[1]));
                    d.Set(0x0300, 0x0008, 0x30, u8(0));
                    changed = {0x0000, 0x0001, 0x0008};
                } else if (cluster == 0x0500 && cmd == 0x00) {
                    d.Enrolled = true;
                }
            }
            // What changed is reported, as a device with reporting set up
            // does (On/Off as well, after Move to Level with On/Off).
            if (!changed.empty()) {
                replies.push_back({cluster, ReportFrameLocked(d, cluster, changed)});
                if (cluster == 0x0008) replies.push_back({0x0006, ReportFrameLocked(d, 0x0006, {0})});
            }
        }
        for (const auto& [replyCluster, r] : replies) FromDevice(nwk, 0x0104, replyCluster, ep, 1, r);
    }

    int master = -1;
    int keepSlave = -1;
    std::thread thread;
    std::atomic<bool> stop{false};
    std::atomic<bool> versioned{false};
    std::atomic<int> resets{0};
    std::mutex writeMutex;
    uint8_t ourFrame = 0;
    uint8_t hostNext = 0;
    int lastHostFrame = -1;
    std::atomic<uint8_t> apsSequence{0};
    std::mutex mutex;
    std::map<uint16_t, FakeDevice> devices;
    std::vector<Multicast> multicasts;
    std::vector<std::pair<uint64_t, Bytes>> transientKeys;
};

// ===== THE DEVICES =====

constexpr uint16_t kLightNwk = 0x1234;
constexpr uint16_t kSensorNwk = 0x5678;

static FakeDevice MakeLight() {
    FakeDevice d;
    d.Ieee = 0x00158D0000000001ull;
    d.Nwk = kLightNwk;
    d.LogicalType = 1;
    d.Endpoints.push_back({1, 0x0104, 0x010D, {0x0000, 0x0003, 0x0004, 0x0005, 0x0006, 0x0008, 0x0300}, {0x0019}});
    d.Set(0x0000, 0x0004, 0x42, Str("ACME"));
    d.Set(0x0000, 0x0005, 0x42, Str("Bulb E27"));
    d.Set(0x0000, 0x0007, 0x30, {0x01});
    d.Set(0x0006, 0x0000, 0x10, {0x00});
    d.Set(0x0008, 0x0000, 0x20, {128});
    d.Set(0x0300, 0x0000, 0x20, {10});
    d.Set(0x0300, 0x0001, 0x20, {200});
    d.Set(0x0300, 0x0007, 0x21, {0x72, 0x01});   // 370 mireds
    d.Set(0x0300, 0x0008, 0x30, {0x02});
    d.Set(0x0300, 0x400A, 0x19, {0x19, 0x00});   // hue/saturation, xy, colour temperature
    return d;
}

static FakeDevice MakeSensor() {
    FakeDevice d;
    d.Ieee = 0x00158D0000000002ull;
    d.Nwk = kSensorNwk;
    d.LogicalType = 2;
    d.Endpoints.push_back({1, 0x0104, 0x0402, {0x0000, 0x0001, 0x0003, 0x0402, 0x0500}, {0x0019}});
    d.Set(0x0000, 0x0004, 0x42, Str("ACME"));
    d.Set(0x0000, 0x0005, 0x42, Str("Door sensor"));
    d.Set(0x0000, 0x0007, 0x30, {0x03});
    d.Set(0x0001, 0x0021, 0x20, {180});          // 90 %
    d.Set(0x0402, 0x0000, 0x29, {0x66, 0x08});   // 21.50 °C
    d.Set(0x0500, 0x0000, 0x30, {0x00});
    d.Set(0x0500, 0x0001, 0x31, {0x15, 0x00});   // contact switch
    d.Set(0x0500, 0x0002, 0x19, {0x00, 0x00});
    return d;
}

static const std::string kLightId = "zigbee_00:15:8d:00:00:00:00:01";
static const std::string kSensorId = "zigbee_00:15:8d:00:00:00:00:02";

static void BackendTests() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / ("ultracanvas-zigbee-test-" + std::to_string(::getpid()));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);

    FakeNcp ncp;
    std::string port;
    if (!ncp.Start(port)) {
        Check(false, "a pseudo terminal for the fake stick");
        return;
    }
    ncp.AddDevice(MakeLight());
    ncp.AddDevice(MakeSensor());

    std::string nodeFile;
    // ----- first run: joins, interviews, state, commands -----
    {
        auto zb = std::make_shared<ZigbeeProtocol>();
        std::mutex m;
        std::vector<std::string> joined, errors;
        zb->SetOnDeviceJoin([&](const SmartHomeDeviceInfo& info) {
            std::lock_guard<std::mutex> lock(m);
            joined.push_back(info.DeviceId);
        });
        zb->SetOnError([&](int, const std::string& message) {
            std::lock_guard<std::mutex> lock(m);
            errors.push_back(message);
        });
        zb->SetUserPath(PathToUtf8(dir));
        zb->SelectAdapter(port);
        Check(zb->Initialize(), "the backend starts on the fake stick");
        Check(zb->HasNetwork() && zb->GetExtendedPanId() == kExtendedPanId, "the stick's saved network is resumed");
        nodeFile = zb->GetNodeFilePath();
        Check(nodeFile.find("zigbee-DDDDDDDDDDDD1234.json") != std::string::npos, "the device list is named after the network");

        ncp.Announce(kLightNwk);
        const bool lightReady = WaitFor([&] {
            auto light = std::dynamic_pointer_cast<ISmartLight>(zb->GetDevice(kLightId));
            return light && light->GetBrightness() != 0;
        }, 20000);
        Check(lightReady, "the light joins, is interviewed and becomes a light");
        {
            std::lock_guard<std::mutex> lock(m);
            Check(std::find(joined.begin(), joined.end(), kLightId) != joined.end(), "the home hears the light join");
        }
        auto light = std::dynamic_pointer_cast<ISmartLight>(zb->GetDevice(kLightId));
        if (!light) {
            ncp.Stop();
            return;
        }
        Check(light->GetName() == "Bulb E27" && light->GetManufacturer() == "ACME", "its name and maker come from the Basic cluster");
        Check(light->SupportsDimming() && light->SupportsColor() && light->SupportsColorTemperature(),
              "dimming, colour and colour temperature are known");
        Check(!light->IsOn(), "it is off, as it said");
        Check(light->GetBrightness() == 129, "brightness 128 of 254 reads as 129 of 255");
        Check(light->GetColorTemperature() == 2703, "370 mireds read as 2703 K");

        FakeDevice fake = ncp.Device(kLightNwk);
        for (uint16_t cluster : {0x0006, 0x0008, 0x0300})
            Check(fake.Bindings.count({cluster, kCoordinatorIeee}) == 1,
                  "cluster " + std::to_string(cluster) + " is bound to the coordinator");
        Check(fake.Reporting.count(0x00060000u) && fake.Reporting.count(0x00080000u) && fake.Reporting.count(0x03000007u),
              "on/off, level and colour temperature reporting are set up");

        Check(light->TurnOn(), "turnOn is sent");
        Check(WaitFor([&] { return light->IsOn(); }), "the light reports itself on");
        Check(light->SetBrightness(255), "setBrightness is sent");
        Check(WaitFor([&] { return light->GetBrightness() == 255; }), "the light reports full brightness");
        Check(light->SetColorTemperature(4000), "setColorTemp is sent");
        Check(WaitFor([&] { return light->GetColorTemperature() == 4000; }), "the light reports 4000 K (250 mireds)");

        // Switched off at the wall switch: the device says so by itself.
        ncp.SetAttr(kLightNwk, 0x0006, 0x0000, 0x10, {0x00});
        ncp.Report(kLightNwk, 0x0006, 0x0000);
        Check(WaitFor([&] { return !light->IsOn(); }), "a report the light sends on its own is taken");

        SmartHomeLightState red;
        red.On = true;
        red.Brightness = 200;
        red.Red = 255;
        Check(light->SetLightState(red), "setLight with a colour is sent");
        Check(WaitFor([&] {
            uint8_t r = 0, g = 0, b = 0;
            light->GetColorRGB(r, g, b);
            return light->IsOn() && r == 255 && g == 0 && b == 0;
        }), "the light turns red");

        // ----- the sensor -----
        ncp.Announce(kSensorNwk);
        const bool sensorReady = WaitFor([&] {
            auto sensor = std::dynamic_pointer_cast<ISmartSensor>(zb->GetDevice(kSensorId));
            return sensor && sensor->GetSensorType() == SmartHomeSensorType::Contact;
        }, 20000);
        Check(sensorReady, "the door sensor joins and is a contact sensor");
        auto sensor = std::dynamic_pointer_cast<ISmartSensor>(zb->GetDevice(kSensorId));
        if (sensor) {
            fake = ncp.Device(kSensorNwk);
            const FakeAttr* cie = fake.Get(0x0500, 0x0010);
            Check(cie && cie->Type == 0xF0 && Ezsp::ReadU64(cie->Value, 0) == kCoordinatorIeee,
                  "the coordinator wrote itself in as the zone's CIE");
            Check(fake.Enrolled, "the zone is enrolled");
            Check(sensor->IsBatteryPowered() && sensor->GetBatteryLevel() == 90, "battery 180 half-percent reads 90 %");
            Check(!sensor->IsTriggered(), "the door is closed");
            ncp.ZoneNotify(kSensorNwk, 0x0001);
            Check(WaitFor([&] { return sensor->IsTriggered(); }), "the zone's alarm opens the door");
            std::map<std::string, std::string> state;
            Check(zb->GetDeviceState(kSensorId, state) && state["temperature"] == "21.5",
                  "its temperature is in the device state: 21.5");
            const SmartHomeDeviceInfo info = sensor->GetDeviceInfo();
            auto has = [&](const char* tag) {
                return std::find(info.Capabilities.begin(), info.Capabilities.end(), tag) != info.Capabilities.end();
            };
            Check(has("contact") && has("battery") && has("temperature"), "its capabilities: contact, battery, temperature");
        }

        Check(!zb->SendCommand(kLightId, "fly", {}), "an unknown command is refused");
        {
            std::lock_guard<std::mutex> lock(m);
            Check(!errors.empty() && errors.back().find("fly") != std::string::npos, "and the refusal says which");
        }
        Check(zb->GetPairedDevices().size() == 2, "two paired devices");

        // ----- install codes -----
        {
            const Bytes code = ZigbeeInstallCode::ParseHex("83FED3407A939723A5C639B26916D505C3B5");
            const Bytes key = ZigbeeInstallCode::ParseHex("66B6900981E1EE3CA4206B6B861C02BB");
            Bytes wrong = code;
            wrong[0] ^= 0xFF;
            Check(!zb->SetInstallCode("00:15:8D:00:00:00:00:03", wrong), "an install code whose CRC is wrong is refused");
            Check(zb->SetInstallCode("00:15:8D:00:00:00:00:03", code), "an install code for a device yet to join");
            auto keyFor = [&](uint64_t ieee) {
                for (const auto& [who, k] : ncp.TransientKeys())
                    if (who == ieee && k == key) return true;
                return false;
            };
            Check(!keyFor(0x00158D0000000003ull), "nothing goes to the stick while the network is closed");
            Check(zb->PermitJoin(60) && keyFor(0x00158D0000000003ull),
                  "opening the network gives the stick the device's link key, hashed from the code");
            Check(zb->CommissionWithCode("Z:00158D0000000004$I:83FED3407A939723A5C639B26916D505C3B5") &&
                      keyFor(0x00158D0000000004ull),
                  "a QR text sets the key at once while the network is open");
            Check(!zb->CommissionWithCode("not a code"), "a text that holds no install code is refused");
            zb->PermitJoin(0);
        }

        // ----- scenes kept by the devices of a group -----
        {
            std::vector<ZigbeeAttributeValue> fields(2);
            fields[0].ClusterId = 0x0006;
            fields[0].DataType = 0x10;
            fields[0].Value = {0x01};
            fields[1].ClusterId = 0x0008;
            fields[1].DataType = 0x20;
            fields[1].Value = {0x80};
            Check(zb->AddScene(0x0010, 3, "Evening", fields), "Add Scene is sent to group 0x0010");
            auto last = [&]() { auto all = ncp.Multicasts(); return all.empty() ? FakeNcp::Multicast{} : all.back(); };
            FakeNcp::Multicast sent = last();
            const Bytes addScene{0x10, 0x00, 0x03, 0x00, 0x00, 7, 'E', 'v', 'e', 'n', 'i', 'n', 'g',
                                 0x06, 0x00, 0x01, 0x01, 0x08, 0x00, 0x01, 0x80};
            Check(sent.Group == 0x0010 && sent.Cluster == 0x0005 && sent.Contents.size() == 3 + addScene.size() &&
                      sent.Contents[2] == 0x00 && Bytes(sent.Contents.begin() + 3, sent.Contents.end()) == addScene,
                  "Add Scene carries the group, scene 3, the name and on/off then level as extension fields");
            Check(zb->RemoveScene(0x0010, 3), "Remove Scene is sent");
            sent = last();
            Check(sent.Cluster == 0x0005 && sent.Contents.size() == 6 && sent.Contents[2] == 0x02 &&
                      Bytes(sent.Contents.begin() + 3, sent.Contents.end()) == Bytes({0x10, 0x00, 0x03}),
                  "Remove Scene: group 0x0010, scene 3");
        }

        // ----- the mesh: neighbour and routing tables -----
        Check(zb->RefreshTopology(), "the coordinator's and the light's tables are read");
        {
            const auto own = zb->GetNeighbors("coordinator");
            Check(own.size() == 1 && own[0].DeviceId == kLightId && own[0].Lqi == 220,
                  "the coordinator hears the light at LQI 220");
            const auto lights = zb->GetNeighbors(kLightId);
            Check(lights.size() == 2 && lights[0].DeviceId == "coordinator" && lights[0].Relationship == 0 &&
                      lights[1].DeviceId == kSensorId && lights[1].Relationship == 1 && lights[1].Depth == 2,
                  "the light's table over two pages: the coordinator its parent, the sensor its child");
            const auto routing = zb->GetRoutingTable();
            Check(routing.size() == 1 && routing[0].first == kSensorId && routing[0].second == kLightId,
                  "the coordinator routes to the sensor through the light (the unused slot skipped)");
            const auto lightRoutes = zb->GetRoutes(kLightId);
            Check(lightRoutes.size() == 1 && lightRoutes[0].Destination == kSensorId, "the light's own route to the sensor");
            const NetworkTopology topology = zb->GetTopology();
            const NetworkNode* sensorNode = nullptr;
            const NetworkNode* lightNode = nullptr;
            for (const auto& n : topology.Nodes) {
                if (n.DeviceId == kSensorId) sensorNode = &n;
                if (n.DeviceId == kLightId) lightNode = &n;
            }
            Check(sensorNode && sensorNode->ParentId == kLightId && sensorNode->Depth == 2 && sensorNode->LinkQuality == 180,
                  "in the topology the sensor hangs off the light, two hops out");
            Check(lightNode && lightNode->ParentId == "coordinator" && lightNode->Depth == 1 &&
                      std::find(lightNode->Neighbors.begin(), lightNode->Neighbors.end(), kSensorId) != lightNode->Neighbors.end(),
                  "the light is one hop from the coordinator and hears the sensor");
            Check(topology.RouterCount == 1 && topology.EndDeviceCount == 1 && topology.MaxDepth == 2,
                  "one router, one end device, two hops deep");

            // The same tables as the radio links every radio gives the map:
            // this computer's adapter is the empty id.
            const auto radio = zb->GetRadioLinks();
            auto find = [&](const std::string& from, const std::string& to) -> const SmartHomeRadioLink* {
                for (const auto& l : radio) if (l.FromDeviceId == from && l.ToDeviceId == to) return &l;
                return nullptr;
            };
            const SmartHomeRadioLink* heard = find("", kLightId);
            const SmartHomeRadioLink* parent = find(kLightId, "");
            const SmartHomeRadioLink* child = find(kLightId, kSensorId);
            Check(radio.size() == 3 && heard && heard->Protocol == SmartHomeProtocolType::Zigbee && heard->LinkQuality == 220 &&
                      heard->Relation == SmartHomeLinkRelation::Neighbour,
                  "radio links: the adapter hears the light at 220");
            Check(parent && parent->LinkQuality == 230 && parent->Relation == SmartHomeLinkRelation::Parent,
                  "the light hears the adapter, its parent, at 230");
            Check(child && child->LinkQuality == 180 && child->Relation == SmartHomeLinkRelation::Child,
                  "the light hears the door sensor, its child, at 180");
        }
        zb->Shutdown();
    }
    Check(fs::exists(PathFromUtf8(nodeFile)), "the device list is saved at shutdown");

    // ----- second run: the devices come back without joining -----
    {
        auto zb = std::make_shared<ZigbeeProtocol>();
        std::mutex m;
        int joins = 0;
        std::set<std::string> updated;
        zb->SetOnDeviceJoin([&](const SmartHomeDeviceInfo&) {
            std::lock_guard<std::mutex> lock(m);
            ++joins;
        });
        zb->SetOnDeviceUpdate([&](const std::string& id) {
            std::lock_guard<std::mutex> lock(m);
            updated.insert(id);
        });
        zb->SetUserPath(PathToUtf8(dir));
        zb->SelectAdapter(port);
        Check(zb->Initialize(), "the backend starts again");
        Check(ncp.Resets() >= 2, "each start resets the stick");
        auto light = std::dynamic_pointer_cast<ISmartLight>(zb->GetDevice(kLightId));
        auto sensor = std::dynamic_pointer_cast<ISmartSensor>(zb->GetDevice(kSensorId));
        Check(light && sensor, "both devices are back from the saved list");
        Check(WaitFor([&] {
            std::lock_guard<std::mutex> lock(m);
            return updated.count(kLightId) && updated.count(kSensorId);
        }), "the home hears of them as updates");
        {
            std::lock_guard<std::mutex> lock(m);
            Check(joins == 0, "not as devices joining");
        }
        if (light && sensor) {
            Check(light->GetName() == "Bulb E27" && light->IsOn() && light->GetBrightness() == 200,
                  "the light's last state is kept: on, brightness 200");
            Check(sensor->GetBatteryLevel() == 90 && sensor->IsTriggered(), "the sensor's battery and open door are kept");
            Check(light->TurnOff(), "a command needs no new interview");
            Check(WaitFor([&] { return !light->IsOn(); }), "and the light reports itself off");
        }
        zb->Shutdown();
    }

    ncp.Stop();
    fs::remove_all(dir, ec);
}

#endif   // ZIGBEE_TEST_HAS_PTY

int main() {
    ValueTests();
#if ZIGBEE_TEST_HAS_PTY
    BackendTests();
#endif
    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("all checks passed\n");
    return 0;
}
