// MatterController.cpp
// Version: 1.2.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "MatterController.h"

#include "MatterCrypto.h"
#include "MatterSecureChannel.h"
#include "MatterSpake2p.h"
#include "SmartHomeMdns.h"

#include <algorithm>
#include <cstdio>

namespace UltraCanvas {
namespace SmartHome {

namespace T = MatterTlv;
using Clock = std::chrono::steady_clock;

namespace {

constexpr uint16_t kRootEndpoint = 0;
constexpr int kFailSafeSeconds = 60;

// Operational Credentials commands (11.18.6).
namespace OpCreds {
constexpr uint32_t AttestationRequest = 0x00;
constexpr uint32_t CertificateChainRequest = 0x02;
constexpr uint32_t CsrRequest = 0x04;
constexpr uint32_t AddNoc = 0x06;
constexpr uint32_t UpdateFabricLabel = 0x09;
constexpr uint32_t RemoveFabric = 0x0A;
constexpr uint32_t AddTrustedRootCertificate = 0x0B;
}  // namespace OpCreds

// General Commissioning commands (11.10.6).
namespace GenComm {
constexpr uint32_t ArmFailSafe = 0x00;
constexpr uint32_t SetRegulatoryConfig = 0x02;
constexpr uint32_t CommissioningComplete = 0x04;
}  // namespace GenComm

std::string Hex16(uint64_t v) {
    char text[17];
    std::snprintf(text, sizeof text, "%016llX", static_cast<unsigned long long>(v));
    return text;
}

uint64_t Random64() {
    uint64_t v = 0;
    for (uint8_t b : MatterCrypto::RandomBytes(8)) v = (v << 8) | b;
    return v;
}

bool IsTransportError(const std::string& error) {
    return error == "the device stopped answering" || error == "the device did not answer in time" ||
           error == "the device closed the session" || error == "the device cannot be reached";
}

// A cluster's response with an ErrorCode in field 0 (ArmFailSafeResponse
// and its kind): true when it is 0.
bool ResponseOk(const T::Element& response, const char* step, std::string& error) {
    uint64_t code = 0;
    response.GetUInt(0, code);
    if (code == 0) return true;
    std::string debug;
    response.GetString(1, debug);
    error = std::string(step) + " was refused (code " + std::to_string(code) + (debug.empty() ? "" : ": " + debug) + ")";
    return false;
}

std::string Text(const T::Element& e) { return e.ElementType == T::Type::Utf8 ? e.Text() : std::string(); }

T::Element EncodeNode(const MatterNodeRecord& n) {
    T::Element endpoints = T::Array(11);
    for (const auto& ep : n.Endpoints) {
        T::Element types = T::Array(1), clusters = T::Array(2);
        for (uint32_t t : ep.DeviceTypes) types.Add(T::UInt(T::Anonymous, t));
        for (uint32_t c : ep.Clusters) clusters.Add(T::UInt(T::Anonymous, c));
        endpoints.Add(T::Struct(T::Anonymous, {T::UInt(0, ep.Endpoint), types, clusters}));
    }
    return T::Struct(T::Anonymous,
                     {T::UInt(1, n.NodeId), T::Str(2, n.Address.Host), T::UInt(3, n.Address.Port), T::UInt(4, n.VendorId),
                      T::UInt(5, n.ProductId), T::Str(6, n.VendorName), T::Str(7, n.ProductName), T::Str(8, n.NodeLabel),
                      T::Str(9, n.SerialNumber), T::Str(10, n.SoftwareVersion), endpoints, T::UInt(12, n.FabricIndex),
                      T::UInt(14, static_cast<uint8_t>(n.Attestation)), T::Str(15, n.AttestationAuthority)});
}

bool DecodeNode(const T::Element& e, MatterNodeRecord& n) {
    uint64_t v = 0;
    if (!e.GetUInt(1, n.NodeId)) return false;
    e.GetString(2, n.Address.Host);
    if (e.GetUInt(3, v)) n.Address.Port = static_cast<uint16_t>(v);
    if (e.GetUInt(4, v)) n.VendorId = static_cast<uint16_t>(v);
    if (e.GetUInt(5, v)) n.ProductId = static_cast<uint16_t>(v);
    e.GetString(6, n.VendorName);
    e.GetString(7, n.ProductName);
    e.GetString(8, n.NodeLabel);
    e.GetString(9, n.SerialNumber);
    e.GetString(10, n.SoftwareVersion);
    if (const T::Element* endpoints = e.Find(11)) {
        for (const auto& item : endpoints->Items) {
            MatterEndpointInfo ep;
            if (item.GetUInt(0, v)) ep.Endpoint = static_cast<uint16_t>(v);
            if (const T::Element* types = item.Find(1))
                for (const auto& t : types->Items) ep.DeviceTypes.push_back(static_cast<uint32_t>(t.UInt));
            if (const T::Element* clusters = item.Find(2))
                for (const auto& c : clusters->Items) ep.Clusters.push_back(static_cast<uint32_t>(c.UInt));
            n.Endpoints.push_back(std::move(ep));
        }
    }
    if (e.GetUInt(12, v)) n.FabricIndex = static_cast<uint8_t>(v);
    // Tag 13, a yes/no of the first version, said less than tag 14 does: such
    // a device counts as not checked.
    if (e.GetUInt(14, v) && v <= static_cast<uint64_t>(MatterAttestationLevel::Certified))
        n.Attestation = static_cast<MatterAttestationLevel>(v);
    e.GetString(15, n.AttestationAuthority);
    return true;
}

// The endpoints, their device types and server clusters, from Descriptor
// reports.
std::vector<MatterEndpointInfo> EndpointsFrom(const std::vector<MatterAttributeReport>& reports) {
    std::map<uint16_t, MatterEndpointInfo> byEndpoint;
    for (const auto& r : reports) {
        if (r.StatusCode != 0 || r.Path.Cluster != MatterCluster::Descriptor) continue;
        MatterEndpointInfo& ep = byEndpoint[r.Path.Endpoint];
        ep.Endpoint = r.Path.Endpoint;
        if (r.Path.Attribute == 0) {
            ep.DeviceTypes.clear();
            for (const auto& entry : r.Data.Items) {
                uint64_t type = 0;
                if (entry.GetUInt(0, type)) ep.DeviceTypes.push_back(static_cast<uint32_t>(type));
            }
        } else if (r.Path.Attribute == 1) {
            ep.Clusters.clear();
            for (const auto& c : r.Data.Items) ep.Clusters.push_back(static_cast<uint32_t>(c.UInt));
        }
    }
    std::vector<MatterEndpointInfo> out;
    for (auto& [id, ep] : byEndpoint) out.push_back(std::move(ep));
    return out;
}

void ApplyBasicInformation(const std::vector<MatterAttributeReport>& reports, MatterNodeRecord& n) {
    for (const auto& r : reports) {
        if (r.StatusCode != 0 || r.Path.Cluster != MatterCluster::BasicInformation) continue;
        switch (r.Path.Attribute) {
            case 0x01: n.VendorName = Text(r.Data); break;
            case 0x02: n.VendorId = static_cast<uint16_t>(r.Data.UInt); break;
            case 0x03: n.ProductName = Text(r.Data); break;
            case 0x04: n.ProductId = static_cast<uint16_t>(r.Data.UInt); break;
            case 0x05: n.NodeLabel = Text(r.Data); break;
            case 0x0A: n.SoftwareVersion = Text(r.Data); break;
            case 0x0F: n.SerialNumber = Text(r.Data); break;
            default: break;
        }
    }
}

std::vector<MatterPath> BasicInformationPaths() {
    std::vector<MatterPath> paths;
    for (uint32_t attribute : {0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x0Au, 0x0Fu}) {
        MatterPath p;
        p.Endpoint = kRootEndpoint;
        p.Cluster = MatterCluster::BasicInformation;
        p.Attribute = attribute;
        paths.push_back(p);
    }
    return paths;
}

std::vector<MatterPath> DescriptorPaths() {
    MatterPath types, servers;
    types.Cluster = servers.Cluster = MatterCluster::Descriptor;
    types.Attribute = 0;
    servers.Attribute = 1;
    return {types, servers};
}

}  // namespace

MatterController::MatterController() = default;

MatterController::~MatterController() { Stop(); }

bool MatterController::Start(const MatterBytes& state, StateCallback stateChanged, std::string& error) {
    if (running) return true;
    stateCallback = std::move(stateChanged);
    if (!state.empty()) {
        if (!LoadState(state)) {
            // Not replaced: a new fabric would cut this controller off from
            // every device on the old one.
            error = "the saved Matter fabric cannot be read";
            return false;
        }
    } else {
        uint64_t fabricId = 0, controllerId = 0;
        while (fabricId == 0) fabricId = Random64();
        // An operational node id: 1 .. 0xFFFFFFEFFFFFFFFF.
        while (controllerId == 0 || controllerId > 0xFFFFFFEFFFFFFFFFull) controllerId = Random64() >> 1;
        if (!MatterFabricKeys::Create(fabricId, controllerId, fabric)) {
            error = "no Matter fabric could be made";
            return false;
        }
        nextNodeId = 0x10;
        SaveState();
    }
    transport.SetUnsolicitedHandler([this](std::shared_ptr<MatterExchange> exchange, MatterReceived message) {
        OnUnsolicited(std::move(exchange), std::move(message));
    });
    if (!transport.Open(error)) return false;
    running = true;
    maintainer = std::thread(&MatterController::Maintain, this);
    return true;
}

void MatterController::Stop() {
    if (!running.exchange(false)) return;
    {
        std::lock_guard<std::mutex> lock(mutex);
        wake.notify_all();
    }
    if (maintainer.joinable()) maintainer.join();
    // Devices drop their sessions and subscriptions now, rather than
    // resending reports to a port nobody reads any more.
    std::vector<std::shared_ptr<MatterSession>> open;
    {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto& [id, node] : nodes) if (node.Session) open.push_back(node.Session);
    }
    for (const auto& session : open) transport.CloseSecureSession(session);
    transport.Close();
    std::lock_guard<std::mutex> lock(mutex);
    for (auto& [id, node] : nodes) {
        node.Session.reset();
        node.SubscriptionId = 0;
        node.Record.Online = false;
    }
}

void MatterController::SetAttributeCallback(AttributeCallback callback) {
    std::lock_guard<std::mutex> lock(mutex);
    attributeCallback = std::move(callback);
}

void MatterController::SetNodeCallback(NodeCallback callback) {
    std::lock_guard<std::mutex> lock(mutex);
    nodeCallback = std::move(callback);
}

// ===== STATE =====

MatterBytes MatterController::SerializeState() const {
    std::lock_guard<std::mutex> lock(mutex);
    T::Element list = T::Array(3);
    for (const auto& [id, node] : nodes) list.Add(EncodeNode(node.Record));
    return T::Encode(T::Struct(T::Anonymous, {T::UInt(0, 1), T::Octets(1, fabric.Serialize()), T::UInt(2, nextNodeId), list}));
}

bool MatterController::LoadState(const MatterBytes& state) {
    T::Element s;
    MatterBytes fabricBytes;
    uint64_t version = 0;
    if (!T::Decode(state, s) || !s.GetUInt(0, version) || version != 1 || !s.GetOctets(1, fabricBytes)) return false;
    if (!MatterFabricKeys::Deserialize(fabricBytes, fabric)) return false;
    s.GetUInt(2, nextNodeId);
    std::lock_guard<std::mutex> lock(mutex);
    nodes.clear();
    if (const T::Element* list = s.Find(3)) {
        for (const auto& item : list->Items) {
            MatterNodeRecord record;
            if (DecodeNode(item, record)) nodes[record.NodeId].Record = std::move(record);
        }
    }
    return true;
}

void MatterController::SaveState() {
    StateCallback callback;
    {
        std::lock_guard<std::mutex> lock(mutex);
        callback = stateCallback;
    }
    if (callback) callback(SerializeState());
}

uint64_t MatterController::NewNodeId() {
    std::lock_guard<std::mutex> lock(mutex);
    uint64_t id = nextNodeId < 0x10 ? 0x10 : nextNodeId;
    while (nodes.count(id) || id == fabric.NodeId) ++id;
    nextNodeId = id + 1;
    return id;
}

// ===== DISCOVERY =====

std::vector<std::map<std::string, std::string>> MatterController::BrowseCommissionable(int timeoutMs) {
    std::vector<std::map<std::string, std::string>> out;
    for (const auto& instance : Mdns::Querier::Browse("_matterc._udp.local", timeoutMs)) {
        std::map<std::string, std::string> entry = instance.Txt;
        entry["instance"] = instance.Instance;
        if (!instance.Addresses.empty()) entry["address"] = instance.Addresses.front();
        entry["port"] = std::to_string(instance.Port);
        out.push_back(std::move(entry));
    }
    return out;
}

bool MatterController::Discover(uint64_t nodeId, MatterAddress& address, uint32_t& activeMs) {
    const MatterBytes cfid = fabric.CompressedFabricId();
    uint64_t compressed = 0;
    for (uint8_t b : cfid) compressed = (compressed << 8) | b;
    Mdns::ServiceInstance instance;
    if (!Mdns::Querier::Resolve(Hex16(compressed) + "-" + Hex16(nodeId) + "._matter._tcp.local", 3000, instance))
        return false;
    for (const auto& host : instance.Addresses) {
        if (host.find(':') != std::string::npos && !transport.SupportsIpv6()) continue;
        address.Host = host;
        address.Port = instance.Port;
        auto sai = instance.Txt.find("SAI");
        activeMs = sai != instance.Txt.end() ? static_cast<uint32_t>(std::atoi(sai->second.c_str())) : 0;
        return true;
    }
    return false;
}

// ===== SESSIONS =====

bool MatterController::Connect(uint64_t nodeId, std::shared_ptr<MatterSession>& session, std::string& error) {
    std::lock_guard<std::mutex> connecting(connectMutex);
    MatterAddress address;
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = nodes.find(nodeId);
        if (it == nodes.end()) {
            error = "this Matter device is not on this controller's fabric";
            return false;
        }
        if (it->second.Session && !it->second.Session->Closed) {
            session = it->second.Session;
            return true;
        }
        address = it->second.Record.Address;
    }
    std::shared_ptr<MatterSession> made;
    bool ok = !address.Host.empty() &&
              MatterSecureChannel::EstablishCase(transport, address, fabric, nodeId, made, error);
    if (!ok) {
        // Its address may have changed: ask the network where it is now.
        MatterAddress found;
        uint32_t activeMs = 0;
        if (Discover(nodeId, found, activeMs) && (found.Host != address.Host || found.Port != address.Port)) {
            ok = MatterSecureChannel::EstablishCase(transport, found, fabric, nodeId, made, error);
            if (ok) {
                std::lock_guard<std::mutex> lock(mutex);
                auto it = nodes.find(nodeId);
                if (it != nodes.end()) it->second.Record.Address = found;
            }
            if (ok) SaveState();
        }
    }
    if (!ok) return false;
    std::lock_guard<std::mutex> lock(mutex);
    auto it = nodes.find(nodeId);
    if (it == nodes.end()) {
        transport.RemoveSession(made);
        error = "this Matter device was removed";
        return false;
    }
    it->second.Session = made;
    session = made;
    return true;
}

template <typename Operation>
bool MatterController::WithSession(uint64_t nodeId, std::string& error, Operation operation) {
    for (int attempt = 0; attempt < 2; ++attempt) {
        std::shared_ptr<MatterSession> session;
        if (!Connect(nodeId, session, error)) {
            SetOnline(nodeId, false);
            return false;
        }
        error.clear();
        if (operation(session, error)) return true;
        if (!session->Closed && !IsTransportError(error)) return false;
        // The session went stale (the device restarted, or dropped it):
        // make a new one and try once more.
        transport.RemoveSession(session);
        std::lock_guard<std::mutex> lock(mutex);
        auto it = nodes.find(nodeId);
        if (it != nodes.end() && it->second.Session == session) {
            it->second.Session.reset();
            it->second.SubscriptionId = 0;
        }
    }
    SetOnline(nodeId, false);
    return false;
}

bool MatterController::Read(uint64_t nodeId, const std::vector<MatterPath>& paths,
                            std::vector<MatterAttributeReport>& out, std::string& error, bool fabricFiltered) {
    return WithSession(nodeId, error, [&](const std::shared_ptr<MatterSession>& s, std::string& e) {
        out.clear();
        if (!MatterInteraction::Read(transport, s, paths, out, e, fabricFiltered)) return false;
        // The cache holds what the (filtered) subscription reports.
        if (fabricFiltered) Store(nodeId, out, true);
        return true;
    });
}

bool MatterController::Invoke(uint64_t nodeId, uint16_t endpoint, uint32_t cluster, uint32_t command,
                              const T::Element& fields, T::Element* response, std::string& error, uint16_t timedMs) {
    return WithSession(nodeId, error, [&](const std::shared_ptr<MatterSession>& s, std::string& e) {
        return MatterInteraction::Invoke(transport, s, endpoint, cluster, command, fields, response, e, timedMs);
    });
}

bool MatterController::Write(uint64_t nodeId, uint16_t endpoint, uint32_t cluster, uint32_t attribute,
                             const T::Element& value, std::string& error, uint16_t timedMs) {
    return WithSession(nodeId, error, [&](const std::shared_ptr<MatterSession>& s, std::string& e) {
        return MatterInteraction::Write(transport, s, endpoint, cluster, attribute, value, e, timedMs);
    });
}

// ===== SUBSCRIPTIONS =====

bool MatterController::SubscribeNode(uint64_t nodeId, std::string& error) {
    // Every attribute of every endpoint, as one path: the device then sends
    // whatever changes, and a bridge's new endpoints come with it. No
    // minimum interval: a switch flipped in the app shows at once.
    const std::vector<MatterPath> paths = {MatterPath()};
    return WithSession(nodeId, error, [&](const std::shared_ptr<MatterSession>& s, std::string& e) {
        uint32_t id = 0;
        uint16_t maxInterval = 0;
        std::vector<MatterAttributeReport> priming;
        if (!MatterInteraction::Subscribe(transport, s, paths, 0, 60, id, maxInterval, priming, e)) return false;
        {
            std::lock_guard<std::mutex> lock(mutex);
            auto it = nodes.find(nodeId);
            if (it == nodes.end()) return false;
            it->second.SubscriptionId = id;
            it->second.MaxInterval = maxInterval;
            it->second.LastReport = Clock::now();
            it->second.Failures = 0;
        }
        Store(nodeId, priming, true);
        SetOnline(nodeId, true);
        return true;
    });
}

void MatterController::Store(uint64_t nodeId, const std::vector<MatterAttributeReport>& reports, bool notify) {
    AttributeCallback callback;
    bool endpointsChanged = false;
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = nodes.find(nodeId);
        if (it == nodes.end()) return;
        for (const auto& r : reports) {
            if (r.StatusCode != 0 || r.Path.Endpoint == MatterPath::AnyEndpoint) continue;
            it->second.Attributes[{r.Path.Endpoint, r.Path.Cluster, r.Path.Attribute}] = r.Data;
        }
        // A bridge that gained or lost a device reports a new parts list.
        std::vector<MatterAttributeReport> descriptor;
        for (const auto& r : reports)
            if (r.StatusCode == 0 && r.Path.Cluster == MatterCluster::Descriptor && r.Path.Attribute <= 1) descriptor.push_back(r);
        if (!descriptor.empty()) {
            std::vector<MatterAttributeReport> all;
            for (const auto& [key, value] : it->second.Attributes) {
                if (std::get<1>(key) == MatterCluster::Descriptor && std::get<2>(key) <= 1) {
                    MatterAttributeReport r;
                    r.Path.Endpoint = std::get<0>(key);
                    r.Path.Cluster = std::get<1>(key);
                    r.Path.Attribute = std::get<2>(key);
                    r.Data = value;
                    all.push_back(r);
                }
            }
            auto endpoints = EndpointsFrom(all);
            bool same = endpoints.size() == it->second.Record.Endpoints.size();
            for (size_t i = 0; same && i < endpoints.size(); ++i) {
                same = endpoints[i].Endpoint == it->second.Record.Endpoints[i].Endpoint &&
                       endpoints[i].DeviceTypes == it->second.Record.Endpoints[i].DeviceTypes &&
                       endpoints[i].Clusters == it->second.Record.Endpoints[i].Clusters;
            }
            if (!same) {
                it->second.Record.Endpoints = std::move(endpoints);
                endpointsChanged = true;
            }
        }
        callback = notify ? attributeCallback : nullptr;
    }
    if (endpointsChanged) SaveState();
    if (callback) {
        for (const auto& r : reports) {
            if (r.StatusCode == 0) callback(nodeId, r);
        }
    }
}

void MatterController::OnUnsolicited(std::shared_ptr<MatterExchange> exchange, MatterReceived message) {
    if (message.Header.ProtocolId != MatterMessage::Protocol::InteractionModel ||
        message.Header.Opcode != MatterMessage::InteractionModel::ReportData) {
        return;
    }
    const uint64_t nodeId = exchange->Session()->PeerNodeId;
    std::vector<MatterAttributeReport> reports;
    const auto known = [&](uint32_t subscriptionId) {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = nodes.find(nodeId);
        return it != nodes.end() && it->second.SubscriptionId == subscriptionId;
    };
    if (!MatterInteraction::HandleReport(*exchange, message.Payload, known, reports)) return;
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = nodes.find(nodeId);
        if (it == nodes.end()) return;
        it->second.LastReport = Clock::now();
    }
    Store(nodeId, reports, true);
    SetOnline(nodeId, true);
}

void MatterController::SetOnline(uint64_t nodeId, bool online) {
    NodeCallback callback;
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = nodes.find(nodeId);
        if (it == nodes.end() || it->second.Record.Online == online) return;
        it->second.Record.Online = online;
        callback = nodeCallback;
    }
    if (callback) callback(nodeId, online);
}

void MatterController::Maintain() {
    std::unique_lock<std::mutex> lock(mutex);
    while (running) {
        wake.wait_for(lock, std::chrono::seconds(1));
        if (!running) break;
        const auto now = Clock::now();
        std::vector<uint64_t> due;
        for (auto& [id, node] : nodes) {
            const bool sessionGone = !node.Session || node.Session->Closed;
            // A subscription the device has been silent on for longer than
            // it promised is taken as lost.
            const bool silent = node.SubscriptionId != 0 && node.MaxInterval > 0 &&
                                now - node.LastReport > std::chrono::seconds(node.MaxInterval * 3 / 2 + 10);
            if ((node.SubscriptionId == 0 || sessionGone || silent) && now >= node.NextAttempt) {
                if (silent || sessionGone) node.SubscriptionId = 0;
                due.push_back(id);
            }
        }
        lock.unlock();
        for (uint64_t id : due) {
            if (!running) break;
            std::string error;
            if (!SubscribeNode(id, error)) { if (getenv("MATTER_DEBUG")) fprintf(stderr, "subscribe %llx failed: %s\n", (unsigned long long)id, error.c_str());
                SetOnline(id, false);
                std::lock_guard<std::mutex> relock(mutex);
                auto it = nodes.find(id);
                if (it != nodes.end()) {
                    const int failures = std::min(it->second.Failures + 1, 6);
                    it->second.Failures = failures;
                    it->second.NextAttempt = Clock::now() + std::chrono::seconds(5 << failures);
                }
            }
        }
        lock.lock();
    }
}

// ===== COMMISSIONING =====

bool MatterController::Commission(const MatterSetupPayload& payload, const MatterAddress* knownAddress,
                                  int timeoutSeconds, MatterNodeRecord& out, std::string& error,
                                  ProgressCallback progress) {
    if (!running) {
        error = "the Matter controller is not running";
        return false;
    }
    auto step = [&](const std::string& text) { if (progress) progress(text); };
    const auto deadline = Clock::now() + std::chrono::seconds(std::max(timeoutSeconds, 10));

    // 1. Where the device is.
    std::vector<MatterAddress> candidates;
    uint32_t activeMs = 0;
    if (knownAddress) {
        candidates.push_back(*knownAddress);
    } else {
        step("Looking for the device on the network");
        const std::string subtype = payload.ShortDiscriminator
                                        ? "_S" + std::to_string(payload.Discriminator & 0x0F)
                                        : "_L" + std::to_string(payload.Discriminator);
        while (candidates.empty() && Clock::now() < deadline && running) {
            auto found = Mdns::Querier::Browse(subtype + "._sub._matterc._udp.local", 2000);
            if (found.empty()) found = Mdns::Querier::Browse("_matterc._udp.local", 2000);
            for (const auto& instance : found) {
                auto d = instance.Txt.find("D");
                if (d == instance.Txt.end() ||
                    !payload.MatchesDiscriminator(static_cast<uint16_t>(std::atoi(d->second.c_str()))))
                    continue;
                auto sai = instance.Txt.find("SAI");
                if (sai != instance.Txt.end()) activeMs = static_cast<uint32_t>(std::atoi(sai->second.c_str()));
                std::vector<std::string> hosts = instance.Addresses;
                if (hosts.empty() && !instance.SourceAddress.empty()) hosts.push_back(instance.SourceAddress);
                for (const auto& host : hosts) {
                    if (host.find(':') != std::string::npos && !transport.SupportsIpv6()) continue;
                    candidates.push_back({host, instance.Port});
                }
            }
        }
        if (candidates.empty()) {
            error = "no Matter device with this setup code is open for pairing on the network";
            return false;
        }
    }

    // 2. PASE.
    step("Checking the setup code");
    std::shared_ptr<MatterSession> pase;
    MatterAddress address;
    for (const auto& candidate : candidates) {
        if (MatterSecureChannel::EstablishPase(transport, candidate, payload.Passcode, pase, error)) {
            address = candidate;
            break;
        }
        if (error == "the setup code is not this device's") return false;
    }
    if (!pase) return false;
    if (activeMs) pase->ActiveIntervalMs = MatterSecureChannel::ActiveIntervalFrom(activeMs);
    struct PaseCleanup {
        MatterTransport& t;
        std::shared_ptr<MatterSession> s;
        ~PaseCleanup() { t.RemoveSession(s); }
    } paseCleanup{transport, pase};

    auto invoke = [&](uint32_t cluster, uint32_t command, const T::Element& fields, T::Element* response,
                      uint16_t timed = 0) {
        return MatterInteraction::Invoke(transport, pase, kRootEndpoint, cluster, command, fields, response, error,
                                         timed);
    };
    bool armed = false;
    auto fail = [&]() {
        // The device rolls back on its own when the fail-safe runs out; this
        // makes it do so now, so it can be tried again at once.
        if (armed) {
            std::string ignored;
            T::Element r;
            MatterInteraction::Invoke(transport, pase, kRootEndpoint, MatterCluster::GeneralCommissioning,
                                      GenComm::ArmFailSafe, T::Struct(T::Anonymous, {T::UInt(0, 0), T::UInt(1, 0)}),
                                      &r, ignored);
        }
        return false;
    };

    MatterNodeRecord record;
    record.Address = address;
    step("Reading what the device is");
    {
        std::vector<MatterAttributeReport> info;
        if (!MatterInteraction::Read(transport, pase, BasicInformationPaths(), info, error)) return false;
        ApplyBasicInformation(info, record);
    }

    // 3. Fail-safe and regulatory configuration.
    T::Element response;
    if (!invoke(MatterCluster::GeneralCommissioning, GenComm::ArmFailSafe,
                T::Struct(T::Anonymous, {T::UInt(0, kFailSafeSeconds), T::UInt(1, 1)}), &response) ||
        !ResponseOk(response, "Arming the fail-safe", error))
        return false;
    armed = true;
    {
        MatterPath location;
        location.Endpoint = kRootEndpoint;
        location.Cluster = MatterCluster::GeneralCommissioning;
        location.Attribute = 3;   // LocationCapability
        std::vector<MatterAttributeReport> r;
        uint64_t capability = 2;   // indoor and outdoor
        std::string ignored;
        if (MatterInteraction::Read(transport, pase, {location}, r, ignored) && !r.empty() && r[0].StatusCode == 0)
            capability = r[0].Data.UInt;
        if (!invoke(MatterCluster::GeneralCommissioning, GenComm::SetRegulatoryConfig,
                    T::Struct(T::Anonymous, {T::UInt(0, capability), T::Str(1, "XX"), T::UInt(2, 2)}), &response) ||
            !ResponseOk(response, "Setting the regulatory location", error))
            return fail();
    }

    // 4. Device attestation: who made the device. It proves it holds the
    // key of an attestation certificate its product's authority issued, and
    // presents the declaration the CSA signed when the product was certified.
    step("Checking the device is genuine");
    MatterBytes dacKey;
    {
        MatterAttestationInput attestation;
        attestation.Challenge = pase->AttestationChallenge;
        attestation.Nonce = MatterCrypto::RandomBytes(32);
        attestation.VendorId = record.VendorId;
        attestation.ProductId = record.ProductId;
        T::Element r;
        if (!invoke(MatterCluster::OperationalCredentials, OpCreds::CertificateChainRequest,
                    T::Struct(T::Anonymous, {T::UInt(0, 1)}), &r) || !r.GetOctets(0, attestation.Dac))
            return fail();
        if (!invoke(MatterCluster::OperationalCredentials, OpCreds::CertificateChainRequest,
                    T::Struct(T::Anonymous, {T::UInt(0, 2)}), &r) || !r.GetOctets(0, attestation.Pai))
            return fail();
        if (!invoke(MatterCluster::OperationalCredentials, OpCreds::AttestationRequest,
                    T::Struct(T::Anonymous, {T::Octets(0, attestation.Nonce)}), &r) ||
            !r.GetOctets(0, attestation.Elements) || !r.GetOctets(1, attestation.Signature))
            return fail();
        MatterAttestationResult result;
        if (!MatterAttestation::Verify(attestation, trustStore ? *trustStore : MatterTrustStore::Official(), result,
                                       error))
            return fail();
        if (result.Level < minimumAttestation) {
            error = std::string("the device's maker could not be confirmed (") + result.Note + ")";
            return fail();
        }
        dacKey = result.DacPublicKey;
        record.Attestation = result.Level;
        record.AttestationAuthority = result.Authority;
        if (result.Level != MatterAttestationLevel::Certified)
            step(std::string("Not a certified product: ") + result.Note);
    }

    // 5. The device's operational key, and its certificate from this fabric.
    step("Adding the device to this home's fabric");
    MatterBytes devicePublicKey;
    {
        T::Element r;
        const MatterBytes nonce = MatterCrypto::RandomBytes(32);
        MatterBytes elements, signature, csr, echoedNonce;
        if (!invoke(MatterCluster::OperationalCredentials, OpCreds::CsrRequest,
                    T::Struct(T::Anonymous, {T::Octets(0, nonce)}), &r) ||
            !r.GetOctets(0, elements) || !r.GetOctets(1, signature))
            return fail();
        MatterBytes signedData = elements;
        signedData.insert(signedData.end(), pase->AttestationChallenge.begin(), pase->AttestationChallenge.end());
        T::Element parsed;
        if (!MatterCrypto::P256::Verify(dacKey, signedData, signature) || !T::Decode(elements, parsed) ||
            !parsed.GetOctets(1, csr) || !parsed.GetOctets(2, echoedNonce) || echoedNonce != nonce ||
            !MatterCert::ParseCsr(csr, devicePublicKey)) {
            error = "the device's key request does not check out";
            return fail();
        }
    }
    const uint64_t nodeId = NewNodeId();
    MatterBytes noc;
    if (!fabric.IssueNoc(devicePublicKey, nodeId, noc)) {
        error = "no certificate could be made for the device";
        return fail();
    }
    if (!invoke(MatterCluster::OperationalCredentials, OpCreds::AddTrustedRootCertificate,
                T::Struct(T::Anonymous, {T::Octets(0, fabric.RootCert)}), nullptr))
        return fail();
    {
        T::Element r;
        if (!invoke(MatterCluster::OperationalCredentials, OpCreds::AddNoc,
                    T::Struct(T::Anonymous, {T::Octets(0, noc), T::Octets(2, fabric.EpochKey),
                                             T::UInt(3, fabric.NodeId), T::UInt(4, fabric.VendorId)}),
                    &r))
            return fail();
        uint64_t status = 0, index = 0;
        r.GetUInt(0, status);
        r.GetUInt(1, index);
        if (status != 0) {
            error = "the device refused its certificate (code " + std::to_string(status) + ")";
            return fail();
        }
        record.FabricIndex = static_cast<uint8_t>(index);
    }
    record.NodeId = nodeId;
    {
        // Known from here on, so CASE can find it; the maintainer leaves it
        // alone until commissioning is over.
        std::lock_guard<std::mutex> lock(mutex);
        nodes[nodeId].Record = record;
        nodes[nodeId].NextAttempt = Clock::now() + std::chrono::minutes(10);
    }

    // 6. CASE with the device's new identity, and the end of commissioning.
    step("Connecting to the device securely");
    std::shared_ptr<MatterSession> caseSession;
    if (!Connect(nodeId, caseSession, error)) {
        std::lock_guard<std::mutex> lock(mutex);
        nodes.erase(nodeId);
        return fail();
    }
    {
        T::Element r;
        if (!MatterInteraction::Invoke(transport, caseSession, kRootEndpoint, MatterCluster::GeneralCommissioning,
                                       GenComm::CommissioningComplete, T::Struct(T::Anonymous), &r, error) ||
            !ResponseOk(r, "Finishing commissioning", error)) {
            std::lock_guard<std::mutex> lock(mutex);
            nodes.erase(nodeId);
            return fail();
        }
    }
    armed = false;

    // 7. What it has, a name for this fabric on it, and its subscription.
    step("Reading the device's parts");
    {
        std::string ignored;
        T::Element r;
        MatterInteraction::Invoke(transport, caseSession, kRootEndpoint, MatterCluster::OperationalCredentials,
                                  OpCreds::UpdateFabricLabel, T::Struct(T::Anonymous, {T::Str(0, fabricLabel.substr(0, 32))}),
                                  &r, ignored);
        std::vector<MatterAttributeReport> descriptor;
        if (MatterInteraction::Read(transport, caseSession, DescriptorPaths(), descriptor, ignored))
            record.Endpoints = EndpointsFrom(descriptor);
    }
    {
        std::lock_guard<std::mutex> lock(mutex);
        nodes[nodeId].Record.Endpoints = record.Endpoints;
    }
    SaveState();
    std::string subscribeError;
    SubscribeNode(nodeId, subscribeError);
    {
        // Now the maintainer's: it subscribes again if this one failed.
        std::lock_guard<std::mutex> lock(mutex);
        nodes[nodeId].NextAttempt = Clock::now();
    }
    GetNode(nodeId, out);
    return true;
}

// ===== ADMINISTRATION =====

bool MatterController::RemoveNode(uint64_t nodeId, bool forgetAnyway, std::string& error) {
    uint8_t index = 0;
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = nodes.find(nodeId);
        if (it == nodes.end()) {
            error = "this Matter device is not on this controller's fabric";
            return false;
        }
        index = it->second.Record.FabricIndex;
    }
    T::Element response;
    bool removed = Invoke(nodeId, kRootEndpoint, MatterCluster::OperationalCredentials, OpCreds::RemoveFabric,
                          T::Struct(T::Anonymous, {T::UInt(0, index)}), &response, error);
    // Removing its own fabric ends the session before an answer can come.
    if (!removed && IsTransportError(error)) removed = true, error.clear();
    if (!removed && !forgetAnyway) return false;
    std::shared_ptr<MatterSession> session;
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = nodes.find(nodeId);
        if (it != nodes.end()) {
            session = it->second.Session;
            nodes.erase(it);
        }
    }
    if (session) transport.RemoveSession(session);
    SaveState();
    return removed;
}

bool MatterController::OpenCommissioningWindow(uint64_t nodeId, uint16_t seconds, MatterSetupPayload& code,
                                               std::string& error) {
    MatterSetupPayload p;
    do {
        uint32_t r = 0;
        for (uint8_t b : MatterCrypto::RandomBytes(4)) r = (r << 8) | b;
        p.Passcode = r % 99999998 + 1;
    } while (!IsValidMatterPasscode(p.Passcode));
    uint8_t d[2];
    MatterCrypto::RandomBytes(d, 2);
    p.Discriminator = static_cast<uint16_t>(((d[0] << 8) | d[1]) & 0x0FFF);
    const MatterBytes salt = MatterCrypto::RandomBytes(32);
    const uint32_t iterations = 1000;
    MatterBytes w0, L;
    MatterSpake2p::ComputeVerifier(p.Passcode, salt, iterations, w0, L);
    MatterBytes verifier = w0;
    verifier.insert(verifier.end(), L.begin(), L.end());
    const T::Element fields = T::Struct(T::Anonymous, {T::UInt(0, std::clamp<uint16_t>(seconds, 180, 900)),
                                                       T::Octets(1, verifier), T::UInt(2, p.Discriminator),
                                                       T::UInt(3, iterations), T::Octets(4, salt)});
    if (!Invoke(nodeId, kRootEndpoint, MatterCluster::AdministratorCommissioning, 0x00, fields, nullptr, error, 10000))
        return false;
    MatterNodeRecord record;
    if (GetNode(nodeId, record)) {
        p.VendorId = record.VendorId;
        p.ProductId = record.ProductId;
    }
    p.DiscoveryCapabilities = 0x04;   // on the IP network
    code = p;
    return true;
}

bool MatterController::CloseCommissioningWindow(uint64_t nodeId, std::string& error) {
    return Invoke(nodeId, kRootEndpoint, MatterCluster::AdministratorCommissioning, 0x02, T::Struct(T::Anonymous),
                  nullptr, error, 10000);
}

// ===== BINDINGS AND FABRICS =====

namespace {
// Access Control (9.10): privileges and authentication modes.
constexpr uint64_t kOperate = 3;
constexpr uint64_t kAdminister = 5;
constexpr uint64_t kAuthCase = 2;

bool UIntOf(const T::Element& e, uint64_t& out) {
    if (e.ElementType == T::Type::Unsigned) { out = e.UInt; return true; }
    if (e.ElementType == T::Type::Signed && e.Int >= 0) { out = static_cast<uint64_t>(e.Int); return true; }
    return false;
}

// This controller's own entry: Administer over CASE.
bool HasAdministrator(const T::Element& acl) {
    for (const auto& entry : acl.Items) {
        uint64_t privilege = 0, mode = 0;
        if (entry.GetUInt(1, privilege) && entry.GetUInt(2, mode) && privilege == kAdminister && mode == kAuthCase)
            return true;
    }
    return false;
}

// The entry a binding of `subject` to `endpoint` put there: Operate over
// CASE, that one subject, every target on that endpoint.
bool IsBindingGrant(const T::Element& entry, uint64_t subject, uint16_t endpoint) {
    uint64_t privilege = 0, mode = 0, who = 0;
    if (!entry.GetUInt(1, privilege) || !entry.GetUInt(2, mode) || privilege != kOperate || mode != kAuthCase)
        return false;
    const T::Element* subjects = entry.Find(3);
    if (!subjects || subjects->Items.size() != 1 || !UIntOf(subjects->Items[0], who) || who != subject) return false;
    const T::Element* targets = entry.Find(4);
    if (!targets || !targets->IsContainer() || targets->Items.empty()) return false;
    for (const auto& target : targets->Items) {
        uint64_t ep = 0;
        if (!target.GetUInt(1, ep) || ep != endpoint) return false;
    }
    return true;
}

T::Element AnonymousList(const T::Element& from) {
    T::Element list = T::Array(T::Anonymous);
    for (const auto& item : from.Items) list.Add(item);
    return list;
}
}  // namespace

bool MatterController::ReadList(uint64_t nodeId, uint16_t endpoint, uint32_t cluster, uint32_t attribute,
                                T::Element& list, std::string& error) {
    MatterPath path;
    path.Endpoint = endpoint;
    path.Cluster = cluster;
    path.Attribute = attribute;
    std::vector<MatterAttributeReport> reports;
    if (!Read(nodeId, {path}, reports, error)) return false;
    for (const auto& report : reports) {
        if (report.Path.Endpoint != endpoint || report.Path.Cluster != cluster || report.Path.Attribute != attribute)
            continue;
        if (report.StatusCode != 0) {
            error = MatterInteraction::DescribeStatus(report.StatusCode);
            return false;
        }
        if (!report.Data.IsContainer()) break;
        list = AnonymousList(report.Data);
        return true;
    }
    error = "the device did not send the list";
    return false;
}

std::vector<MatterBindingTarget> MatterController::ParseBindings(const T::Element& list) {
    std::vector<MatterBindingTarget> out;
    for (const auto& entry : list.Items) {
        MatterBindingTarget b;
        uint64_t v = 0;
        if ((b.HasNode = entry.GetUInt(1, v))) b.Node = v;
        if ((b.HasGroup = entry.GetUInt(2, v))) b.Group = static_cast<uint16_t>(v);
        if ((b.HasEndpoint = entry.GetUInt(3, v))) b.Endpoint = static_cast<uint16_t>(v);
        if ((b.HasCluster = entry.GetUInt(4, v))) b.Cluster = static_cast<uint32_t>(v);
        out.push_back(b);
    }
    return out;
}

bool MatterController::Bind(uint64_t source, uint16_t sourceEndpoint, uint64_t target, uint16_t targetEndpoint,
                            const std::vector<uint32_t>& clusters, std::string& error) {
    MatterNodeRecord sourceRecord, targetRecord;
    if (!GetNode(source, sourceRecord) || !GetNode(target, targetRecord)) {
        error = "both devices must be on this controller's fabric";
        return false;
    }
    if (clusters.empty()) {
        error = "nothing to bind: no cluster given";
        return false;
    }
    if (source == target && sourceEndpoint == targetEndpoint) {
        error = "a device is not bound to itself";
        return false;
    }

    // 1. The target lets the source operate those clusters on its endpoint.
    T::Element acl;
    std::string why;
    if (!ReadList(target, kRootEndpoint, MatterCluster::AccessControl, 0, acl, why)) {
        error = "the target's access list could not be read: " + why;
        return false;
    }
    if (!HasAdministrator(acl)) {
        // Writing a list that does not keep this controller's administrator
        // entry would lock it out of the device for good.
        error = "the target's access list does not show this controller as its administrator, so it is left alone";
        return false;
    }
    T::Element granted = T::Array(T::Anonymous);
    for (const auto& entry : acl.Items)
        if (!IsBindingGrant(entry, source, targetEndpoint)) granted.Add(entry);
    T::Element targets = T::Array(4);
    for (uint32_t cluster : clusters)
        targets.Add(T::Struct(T::Anonymous, {T::UInt(0, cluster), T::UInt(1, targetEndpoint), T::Null(2)}));
    granted.Add(T::Struct(T::Anonymous, {T::UInt(1, kOperate), T::UInt(2, kAuthCase),
                                         T::Array(3, {T::UInt(T::Anonymous, source)}), targets,
                                         T::UInt(0xFE, targetRecord.FabricIndex)}));
    if (!Write(target, kRootEndpoint, MatterCluster::AccessControl, 0, granted, why)) {
        error = "the target refused the access entry: " + why;
        return false;
    }

    // 2. The source sends to the target.
    T::Element binding;
    bool bound = ReadList(source, sourceEndpoint, MatterCluster::Binding, 0, binding, why);
    if (bound) {
        T::Element list = T::Array(T::Anonymous);
        for (const auto& entry : binding.Items) {
            const auto parsed = ParseBindings(T::Array(T::Anonymous, {entry}));
            const MatterBindingTarget& b = parsed.front();
            if (!(b.HasNode && b.Node == target && b.HasEndpoint && b.Endpoint == targetEndpoint)) list.Add(entry);
        }
        for (uint32_t cluster : clusters)
            list.Add(T::Struct(T::Anonymous, {T::UInt(1, target), T::UInt(3, targetEndpoint), T::UInt(4, cluster),
                                              T::UInt(0xFE, sourceRecord.FabricIndex)}));
        bound = Write(source, sourceEndpoint, MatterCluster::Binding, 0, list, why);
    }
    if (!bound) {
        std::string ignored;
        Write(target, kRootEndpoint, MatterCluster::AccessControl, 0, acl, ignored);   // as it was
        error = "the source cannot be bound (" + why + ")";
        return false;
    }
    return true;
}

bool MatterController::Unbind(uint64_t source, uint16_t sourceEndpoint, uint64_t target, uint16_t targetEndpoint,
                              std::string& error) {
    MatterNodeRecord record;
    if (!GetNode(source, record) || !GetNode(target, record)) {
        error = "both devices must be on this controller's fabric";
        return false;
    }
    bool changed = false;
    std::string why;
    T::Element binding;
    if (ReadList(source, sourceEndpoint, MatterCluster::Binding, 0, binding, why)) {
        T::Element list = T::Array(T::Anonymous);
        for (const auto& entry : binding.Items) {
            const MatterBindingTarget b = ParseBindings(T::Array(T::Anonymous, {entry})).front();
            if (b.HasNode && b.Node == target && b.HasEndpoint && b.Endpoint == targetEndpoint) continue;
            list.Add(entry);
        }
        if (list.Items.size() != binding.Items.size()) {
            if (!Write(source, sourceEndpoint, MatterCluster::Binding, 0, list, why)) {
                error = "the source refused: " + why;
                return false;
            }
            changed = true;
        }
    }
    T::Element acl;
    if (ReadList(target, kRootEndpoint, MatterCluster::AccessControl, 0, acl, why) && HasAdministrator(acl)) {
        T::Element list = T::Array(T::Anonymous);
        for (const auto& entry : acl.Items)
            if (!IsBindingGrant(entry, source, targetEndpoint)) list.Add(entry);
        if (list.Items.size() != acl.Items.size()) {
            if (!Write(target, kRootEndpoint, MatterCluster::AccessControl, 0, list, why)) {
                error = "unbound, but the target still lets the source control it: " + why;
                return false;
            }
            changed = true;
        }
    }
    if (!changed) error = "they are not bound";
    return changed;
}

bool MatterController::ReadFabrics(uint64_t nodeId, std::vector<MatterFabricDescriptor>& out, std::string& error) {
    out.clear();
    MatterPath path;
    path.Endpoint = kRootEndpoint;
    path.Cluster = MatterCluster::OperationalCredentials;
    path.Attribute = 1;   // Fabrics
    std::vector<MatterAttributeReport> reports;
    if (!Read(nodeId, {path}, reports, error, false)) return false;
    for (const auto& report : reports) {
        if (report.Path.Attribute != 1) continue;
        if (report.StatusCode != 0) {
            error = MatterInteraction::DescribeStatus(report.StatusCode);
            return false;
        }
        for (const auto& entry : report.Data.Items) {
            MatterFabricDescriptor f;
            uint64_t v = 0;
            if (entry.GetUInt(0xFE, v)) f.FabricIndex = static_cast<uint8_t>(v);
            if (entry.GetUInt(2, v)) f.VendorId = static_cast<uint16_t>(v);
            entry.GetUInt(3, f.FabricId);
            entry.GetUInt(4, f.NodeId);
            entry.GetString(5, f.Label);
            entry.GetOctets(1, f.RootPublicKey);
            out.push_back(std::move(f));
        }
        return true;
    }
    error = "the device did not send its fabrics";
    return false;
}

bool MatterController::RemoveFabricFromNode(uint64_t nodeId, uint8_t fabricIndex, std::string& error) {
    MatterNodeRecord record;
    if (!GetNode(nodeId, record)) {
        error = "this Matter device is not on this controller's fabric";
        return false;
    }
    if (fabricIndex == record.FabricIndex) {
        error = "that is this controller's own fabric: remove the device instead";
        return false;
    }
    T::Element response;
    if (!Invoke(nodeId, kRootEndpoint, MatterCluster::OperationalCredentials, OpCreds::RemoveFabric,
                T::Struct(T::Anonymous, {T::UInt(0, fabricIndex)}), &response, error))
        return false;
    uint64_t status = 1;
    response.GetUInt(0, status);
    if (status == 0) return true;
    error = status == 0x0B ? "the device has no fabric with that index"
                           : "the device refused (NOC status " + std::to_string(status) + ")";
    return false;
}

// ===== QUERIES =====

std::vector<MatterNodeRecord> MatterController::Nodes() const {
    std::lock_guard<std::mutex> lock(mutex);
    std::vector<MatterNodeRecord> out;
    for (const auto& [id, node] : nodes) out.push_back(node.Record);
    return out;
}

bool MatterController::GetNode(uint64_t nodeId, MatterNodeRecord& out) const {
    std::lock_guard<std::mutex> lock(mutex);
    auto it = nodes.find(nodeId);
    if (it == nodes.end()) return false;
    out = it->second.Record;
    return true;
}

bool MatterController::GetAttribute(uint64_t nodeId, uint16_t endpoint, uint32_t cluster, uint32_t attribute,
                                    T::Element& out) const {
    std::lock_guard<std::mutex> lock(mutex);
    auto it = nodes.find(nodeId);
    if (it == nodes.end()) return false;
    auto value = it->second.Attributes.find({endpoint, cluster, attribute});
    if (value == it->second.Attributes.end()) return false;
    out = value->second;
    return true;
}

std::vector<MatterAttributeReport> MatterController::GetAttributes(uint64_t nodeId) const {
    std::lock_guard<std::mutex> lock(mutex);
    std::vector<MatterAttributeReport> out;
    auto it = nodes.find(nodeId);
    if (it == nodes.end()) return out;
    for (const auto& [key, value] : it->second.Attributes) {
        MatterAttributeReport r;
        r.Path.Endpoint = std::get<0>(key);
        r.Path.Cluster = std::get<1>(key);
        r.Path.Attribute = std::get<2>(key);
        r.Data = value;
        out.push_back(std::move(r));
    }
    return out;
}

}  // namespace SmartHome
}  // namespace UltraCanvas
