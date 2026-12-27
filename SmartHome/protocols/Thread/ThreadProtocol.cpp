// ThreadProtocol.cpp
// Thread, through the border routers already in the home
// Version: 2.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework
//
// 2.0.0: OpenThread's host (a Thread radio driven by this program) is gone.
// The backend finds the border routers that run the home's Thread network
// over mDNS and shows them; Thread devices are Matter devices and are paired
// through the Matter backend.

#include "ThreadProtocol.h"
#include "SmartHomeMdns.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>

namespace UltraCanvas {
namespace SmartHome {

namespace {

constexpr const char* kMeshcopService = "_meshcop._udp.local";
constexpr int kStartBrowseMs = 1500;      // at start: a border router answers in well under a second
constexpr int kRefreshBrowseMs = 2500;
constexpr int kRefreshSeconds = 60;
constexpr int kFreshSeconds = 10;         // IsHardwareAvailable's browse serves Initialize for this long

uint64_t ReadBigEndian(const std::string& bytes) {
    uint64_t value = 0;
    for (unsigned char c : bytes) value = (value << 8) | c;
    return value;
}

// A value that some border routers send as hex text rather than as bytes.
uint64_t ReadBinaryOrHex(const std::string& value, size_t binaryLength) {
    if (value.size() == binaryLength) return ReadBigEndian(value);
    if (value.size() == binaryLength * 2) {
        uint64_t out = 0;
        for (char c : value) {
            int digit = -1;
            if (c >= '0' && c <= '9') digit = c - '0';
            else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
            if (digit < 0) return 0;
            out = (out << 4) | static_cast<uint64_t>(digit);
        }
        return out;
    }
    return 0;
}

std::string Hex64(uint64_t value) {
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(value));
    return text;
}

}  // namespace

// ===== CONSTRUCTION =====

ThreadProtocol::ThreadProtocol() : SmartHomeProtocolBase(SmartHomeProtocolType::Thread, "Thread") {
    protocolVersion = "1.3.0";
    SetCapability(ProtocolCapability::Discovery);
    SetCapability(ProtocolCapability::Mesh);
}

ThreadProtocol::~ThreadProtocol() {
    Shutdown();
}

// ===== BORDER ROUTERS =====

ThreadProtocol::BorderRouter ThreadProtocol::ParseMeshcop(const std::map<std::string, std::string>& txt) {
    BorderRouter router;
    auto get = [&](const char* key) -> std::string {
        auto it = txt.find(key);
        return it == txt.end() ? std::string() : it->second;
    };
    router.NetworkName = get("nn");
    router.ExtendedPanId = ReadBinaryOrHex(get("xp"), 8);
    router.ThreadVersion = get("tv");
    router.VendorName = get("vn");
    router.ModelName = get("mn");
    router.ExtendedAddress = ReadBinaryOrHex(get("xa"), 8);
    router.PartitionId = static_cast<uint32_t>(ReadBinaryOrHex(get("pt"), 4));
    router.StateBitmap = static_cast<uint32_t>(ReadBinaryOrHex(get("sb"), 4));
    // State bitmap (Thread 1.3 table 8-5): bits 3-4 the Thread interface
    // (0 not initialised, 1 initialised but not active, 2 active), bit 8 the
    // primary backbone router, bits 9-10 the role.
    const uint32_t sb = router.StateBitmap;
    router.InterfaceActive = ((sb >> 3) & 0x3) == 2;
    router.IsPrimaryBackboneRouter = ((sb >> 8) & 0x1) != 0;
    switch ((sb >> 9) & 0x3) {
        case 1: router.Role = ThreadDeviceRole::Child; break;
        case 2: router.Role = ThreadDeviceRole::Router; break;
        case 3: router.Role = ThreadDeviceRole::Leader; break;
        default: router.Role = router.InterfaceActive ? ThreadDeviceRole::Detached : ThreadDeviceRole::Disabled; break;
    }
    return router;
}

std::vector<ThreadProtocol::BorderRouter> ThreadProtocol::GetBorderRouters() const {
    std::lock_guard<std::mutex> lock(routersMutex);
    return borderRouters;
}

void ThreadProtocol::Refresh(int timeoutMs) {
    std::vector<BorderRouter> found;
    for (const Mdns::ServiceInstance& instance : Mdns::Querier::Browse(kMeshcopService, timeoutMs)) {
        if (instance.Txt.empty()) continue;
        BorderRouter router = ParseMeshcop(instance.Txt);
        router.InstanceName = instance.Instance;
        router.Host = instance.Host;
        router.Port = instance.Port;
        router.Addresses = instance.Addresses;
        if (router.Addresses.empty() && !instance.SourceAddress.empty()) router.Addresses.push_back(instance.SourceAddress);
        found.push_back(std::move(router));
    }
    std::sort(found.begin(), found.end(), [](const BorderRouter& a, const BorderRouter& b) {
        return a.InstanceName < b.InstanceName;
    });

    std::vector<BorderRouter> before;
    {
        std::lock_guard<std::mutex> lock(routersMutex);
        before = borderRouters;
        borderRouters = found;
        lastBrowse = std::chrono::steady_clock::now();
        browsed = true;
    }
    if (!IsInitialized()) return;   // the first browse, from IsHardwareAvailable

    // Tell the home which came, which went and which changed.
    auto sameRouter = [this](const BorderRouter& a, const BorderRouter& b) { return DeviceIdFor(a) == DeviceIdFor(b); };
    for (const BorderRouter& router : found) {
        auto old = std::find_if(before.begin(), before.end(), [&](const BorderRouter& b) { return sameRouter(router, b); });
        if (old == before.end()) AddPairedDevice(ToDeviceInfo(router));
        else if (old->StateBitmap != router.StateBitmap || old->NetworkName != router.NetworkName ||
                 old->Addresses != router.Addresses) {
            UpdatePairedDevice(ToDeviceInfo(router));
        }
    }
    for (const BorderRouter& router : before) {
        auto now = std::find_if(found.begin(), found.end(), [&](const BorderRouter& b) { return sameRouter(router, b); });
        if (now == found.end()) {
            // Gone from the network for now: shown offline, not forgotten.
            SmartHomeDeviceInfo info = ToDeviceInfo(router);
            info.Reachable = false;
            info.State = SmartHomeDeviceState::Offline;
            UpdatePairedDevice(info);
        }
    }
    if (!found.empty()) {
        SmartHomeNetworkInfo info = GetNetworkInfo();
        const BorderRouter& first = found.front();
        info.NetworkId = Hex64(first.ExtendedPanId);
        info.NetworkName = first.NetworkName;
        info.Protocol = SmartHomeProtocolType::Thread;
        info.ExtendedPanId = Hex64(first.ExtendedPanId);
        info.DeviceCount = static_cast<int>(found.size());
        info.Active = first.InterfaceActive;
        SetNetworkInfo(info);
    }
}

void ThreadProtocol::RefreshLoop() {
    while (running) {
        {
            std::unique_lock<std::mutex> lock(refreshMutex);
            refreshWake.wait_for(lock, std::chrono::seconds(kRefreshSeconds), [this] { return !running.load(); });
        }
        if (!running) break;
        Refresh(kRefreshBrowseMs);
    }
}

std::string ThreadProtocol::DeviceIdFor(const BorderRouter& router) const {
    // The extended address names the border router's radio; without one, its
    // mDNS instance name does.
    if (router.ExtendedAddress) return "thread-br-" + Hex64(router.ExtendedAddress);
    std::string id = "thread-br-";
    for (char c : router.InstanceName) {
        id += std::isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : '-';
    }
    return id;
}

SmartHomeDeviceInfo ThreadProtocol::ToDeviceInfo(const BorderRouter& router) const {
    SmartHomeDeviceInfo info;
    info.DeviceId = DeviceIdFor(router);
    info.Name = router.InstanceName.empty() ? "Thread border router" : router.InstanceName;
    info.Manufacturer = router.VendorName;
    info.Model = router.ModelName.empty() ? "Thread border router" : router.ModelName;
    info.FirmwareVersion = router.ThreadVersion.empty() ? "" : "Thread " + router.ThreadVersion;
    info.SerialNumber = router.ExtendedAddress ? Eui64ToString(router.ExtendedAddress) : "";
    info.Category = SmartHomeDeviceCategory::Gateway;
    info.Protocol = SmartHomeProtocolType::Thread;
    info.State = SmartHomeDeviceState::Online;
    info.Security = SmartHomeSecurityLevel::Encrypted;
    info.Reachable = true;
    info.LastSeen = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
    info.Capabilities = {"borderRouter"};
    return info;
}

// ===== LIFECYCLE =====

bool ThreadProtocol::Initialize() {
    if (IsInitialized()) return true;
    SetState(ProtocolState::Initializing);
    bool fresh = false;
    {
        std::lock_guard<std::mutex> lock(routersMutex);
        fresh = browsed && std::chrono::steady_clock::now() - lastBrowse < std::chrono::seconds(kFreshSeconds);
    }
    if (!fresh) Refresh(kStartBrowseMs);
    const auto routers = GetBorderRouters();
    if (routers.empty()) {
        ReportError(-100, "No Thread border router answered on the network");
        SetState(ProtocolState::Uninitialized);
        return false;
    }
    SetState(ProtocolState::Ready);
    for (const BorderRouter& router : routers) AddPairedDevice(ToDeviceInfo(router));
    SmartHomeNetworkInfo info;
    info.NetworkId = Hex64(routers.front().ExtendedPanId);
    info.NetworkName = routers.front().NetworkName;
    info.Protocol = SmartHomeProtocolType::Thread;
    info.ExtendedPanId = info.NetworkId;
    info.DeviceCount = static_cast<int>(routers.size());
    info.Active = routers.front().InterfaceActive;
    SetNetworkInfo(info);

    running = true;
    refreshThread = std::thread(&ThreadProtocol::RefreshLoop, this);
    return true;
}

void ThreadProtocol::Shutdown() {
    if (running.exchange(false)) {
        refreshWake.notify_all();
        if (refreshThread.joinable()) refreshThread.join();
    }
    if (IsInitialized()) SetState(ProtocolState::Uninitialized);
}

// ===== HARDWARE =====

bool ThreadProtocol::IsHardwareAvailable() const {
    // A border router on the network is this backend's "adapter". The browse
    // is kept, so Initialize() straight after does not ask again.
    {
        std::lock_guard<std::mutex> lock(routersMutex);
        if (browsed && std::chrono::steady_clock::now() - lastBrowse < std::chrono::seconds(kFreshSeconds)) {
            return !borderRouters.empty();
        }
    }
    const_cast<ThreadProtocol*>(this)->Refresh(kStartBrowseMs);
    std::lock_guard<std::mutex> lock(routersMutex);
    return !borderRouters.empty();
}

std::string ThreadProtocol::GetHardwareInfo() const {
    const auto routers = GetBorderRouters();
    if (routers.empty()) return "No Thread border router found";
    std::ostringstream out;
    out << routers.size() << (routers.size() == 1 ? " border router" : " border routers");
    out << " on Thread network \"" << routers.front().NetworkName << "\"";
    return out.str();
}

std::vector<std::string> ThreadProtocol::GetAvailableAdapters() const {
    std::vector<std::string> out;
    for (const BorderRouter& router : GetBorderRouters()) out.push_back(router.InstanceName);
    return out;
}

bool ThreadProtocol::SelectAdapter(const std::string& adapterId) {
    // Selects the network by one of its border routers.
    for (const BorderRouter& router : GetBorderRouters()) {
        if (router.InstanceName == adapterId) {
            selectedNetwork = Hex64(router.ExtendedPanId);
            return true;
        }
    }
    return false;
}

// ===== NETWORK =====

bool ThreadProtocol::FormNetwork(const std::string&) {
    ReportError(-101, "A Thread network is formed by a border router, not by this program");
    return false;
}

bool ThreadProtocol::JoinNetwork(const std::string& networkId) {
    for (const BorderRouter& router : GetBorderRouters()) {
        if (Hex64(router.ExtendedPanId) == networkId || router.NetworkName == networkId) {
            selectedNetwork = Hex64(router.ExtendedPanId);
            return true;
        }
    }
    return false;
}

bool ThreadProtocol::LeaveNetwork() {
    selectedNetwork.clear();
    return true;
}

NetworkTopology ThreadProtocol::GetTopology() const {
    NetworkTopology topology;
    const auto routers = GetBorderRouters();
    if (!routers.empty()) topology.NetworkId = Hex64(routers.front().ExtendedPanId);
    for (const BorderRouter& router : routers) {
        NetworkNode node;
        node.NodeId = router.ExtendedAddress ? Hex64(router.ExtendedAddress) : router.InstanceName;
        node.DeviceId = DeviceIdFor(router);
        node.IsBorderRouter = true;
        node.IsRouter = router.Role == ThreadDeviceRole::Router || router.Role == ThreadDeviceRole::Leader;
        node.IsCoordinator = router.Role == ThreadDeviceRole::Leader;
        node.LinkQuality = router.InterfaceActive ? 255 : 0;
        topology.Nodes.push_back(node);
        if (node.IsRouter) ++topology.RouterCount;
        else ++topology.EndDeviceCount;
    }
    return topology;
}

// ===== DISCOVERY AND PAIRING =====

bool ThreadProtocol::StartDiscovery(int timeoutSeconds) {
    if (!IsInitialized()) return false;
    discovering = true;
    Refresh(std::clamp(timeoutSeconds, 1, 10) * 1000);
    for (const BorderRouter& router : GetBorderRouters()) AddDiscoveredDevice(ToDeviceInfo(router));
    discovering = false;
    return true;
}

void ThreadProtocol::StopDiscovery() {
    discovering = false;
}

// Thread devices join through Matter commissioning, which hands them the
// network's credentials from the border router.
bool ThreadProtocol::StartPairing(int) {
    ReportError(-102, "Thread devices are added through Matter");
    return false;
}
void ThreadProtocol::StopPairing() { pairing = false; }
bool ThreadProtocol::PermitJoin(int) { return false; }

// ===== DEVICES =====

bool ThreadProtocol::RemoveDevice(const std::string& deviceId) {
    // Forgets a border router that is gone; one still answering comes back
    // with the next browse.
    RemovePairedDevice(deviceId);
    return true;
}

bool ThreadProtocol::InterviewDevice(const std::string&) {
    Refresh(kRefreshBrowseMs);
    return true;
}

std::vector<std::shared_ptr<ISmartHomeDevice>> ThreadProtocol::GetDevices() const { return {}; }
std::shared_ptr<ISmartHomeDevice> ThreadProtocol::GetDevice(const std::string&) const { return nullptr; }

std::vector<SmartHomeDeviceInfo> ThreadProtocol::GetPairedDevices() {
    std::vector<SmartHomeDeviceInfo> out;
    for (const BorderRouter& router : GetBorderRouters()) out.push_back(ToDeviceInfo(router));
    return out;
}

bool ThreadProtocol::PairDevice(const std::string&, const std::map<std::string, std::string>&) { return false; }
bool ThreadProtocol::UnpairDevice(const std::string& deviceId) { return RemoveDevice(deviceId); }

bool ThreadProtocol::GetDeviceState(const std::string& deviceId, std::map<std::string, std::string>& state) {
    for (const BorderRouter& router : GetBorderRouters()) {
        if (DeviceIdFor(router) != deviceId) continue;
        state["network"] = router.NetworkName;
        state["extendedPanId"] = Hex64(router.ExtendedPanId);
        state["role"] = RoleToString(router.Role);
        state["threadVersion"] = router.ThreadVersion;
        state["interface"] = router.InterfaceActive ? "active" : "inactive";
        if (!router.Addresses.empty()) state["address"] = router.Addresses.front();
        return true;
    }
    return false;
}

// ===== COMMANDS, GROUPS, BINDING, OTA =====
// A border router takes no commands from here; groups are kept for the
// application layer as before.

bool ThreadProtocol::SendCommand(const std::string& deviceId, const std::string& command,
                                 const std::map<std::string, std::string>&) {
    if (command == "refresh") return InterviewDevice(deviceId);
    return false;
}

bool ThreadProtocol::SendGroupCommand(uint16_t, const std::string&, const std::map<std::string, std::string>&) {
    return false;
}

bool ThreadProtocol::CreateGroup(uint16_t groupId, const std::string& name) {
    groups[groupId] = name;
    return true;
}
bool ThreadProtocol::DeleteGroup(uint16_t groupId) {
    groupMembers.erase(groupId);
    return groups.erase(groupId) > 0;
}
bool ThreadProtocol::AddToGroup(const std::string& deviceId, uint16_t groupId) {
    if (!groups.count(groupId)) return false;
    auto& members = groupMembers[groupId];
    if (std::find(members.begin(), members.end(), deviceId) == members.end()) members.push_back(deviceId);
    return true;
}
bool ThreadProtocol::RemoveFromGroup(const std::string& deviceId, uint16_t groupId) {
    auto& members = groupMembers[groupId];
    const auto before = members.size();
    members.erase(std::remove(members.begin(), members.end(), deviceId), members.end());
    return members.size() != before;
}
std::vector<uint16_t> ThreadProtocol::GetGroups() const {
    std::vector<uint16_t> out;
    for (const auto& [id, name] : groups) out.push_back(id);
    return out;
}
std::vector<std::string> ThreadProtocol::GetGroupMembers(uint16_t groupId) const {
    auto it = groupMembers.find(groupId);
    return it == groupMembers.end() ? std::vector<std::string>{} : it->second;
}

bool ThreadProtocol::BindDevices(const std::string&, const std::string&) { return false; }
bool ThreadProtocol::UnbindDevices(const std::string&, const std::string&) { return false; }
std::vector<std::string> ThreadProtocol::GetBindings(const std::string&) const { return {}; }

bool ThreadProtocol::StartOTAUpdate(const std::string&, const std::string&) { return false; }
int ThreadProtocol::GetOTAProgress(const std::string&) const { return -1; }
bool ThreadProtocol::CancelOTAUpdate(const std::string&) { return false; }

// ===== SECURITY AND CONFIGURATION =====

SmartHomeSecurityLevel ThreadProtocol::GetSecurityLevel() const { return SmartHomeSecurityLevel::Encrypted; }
bool ThreadProtocol::SetNetworkKey(const std::vector<uint8_t>&) { return false; }

// Nothing to keep: the border routers are found again at every start.
bool ThreadProtocol::LoadConfig(const std::string&) { return true; }
bool ThreadProtocol::SaveConfig(const std::string&) { return true; }

std::vector<SmartHomeDeviceCategory> ThreadProtocol::GetSupportedDeviceCategories() const {
    return {SmartHomeDeviceCategory::Gateway};
}

// ===== IThreadProtocol =====

bool ThreadProtocol::IsBorderRouter() const { return false; }
bool ThreadProtocol::EnableBorderRouter(bool) { return false; }

uint64_t ThreadProtocol::GetExtendedPanId() const {
    const auto routers = GetBorderRouters();
    return routers.empty() ? 0 : routers.front().ExtendedPanId;
}
// Announced only inside the network's dataset, which a border router gives
// to a commissioner it has authenticated.
uint16_t ThreadProtocol::GetPanId() const { return 0; }
uint16_t ThreadProtocol::GetChannel() const { return 0; }

std::vector<uint8_t> ThreadProtocol::GetActiveDataset() const { return {}; }
bool ThreadProtocol::SetActiveDataset(const std::vector<uint8_t>&) { return false; }
std::vector<uint8_t> ThreadProtocol::GetPendingDataset() const { return {}; }
bool ThreadProtocol::SetPendingDataset(const std::vector<uint8_t>&) { return false; }

bool ThreadProtocol::StartCommissioner() { return false; }
void ThreadProtocol::StopCommissioner() {}
bool ThreadProtocol::IsCommissionerActive() const { return false; }
bool ThreadProtocol::AddJoiner(const std::string&, const std::string&, uint32_t) { return false; }
bool ThreadProtocol::RemoveJoiner(const std::string&) { return false; }

std::string ThreadProtocol::GetMeshLocalAddress() const { return ""; }

std::vector<std::string> ThreadProtocol::GetIPv6Addresses() const {
    std::vector<std::string> out;
    for (const BorderRouter& router : GetBorderRouters()) {
        for (const std::string& address : router.Addresses) {
            if (address.find(':') != std::string::npos) out.push_back(address);
        }
    }
    return out;
}

// ===== ADDITIONAL =====

ThreadDataset ThreadProtocol::GetDataset() const {
    ThreadDataset dataset;
    dataset.NetworkKey.fill(0);
    dataset.MeshLocalPrefix.fill(0);
    dataset.PSKc.fill(0);
    const auto routers = GetBorderRouters();
    if (!routers.empty()) {
        dataset.NetworkName = routers.front().NetworkName;
        dataset.ExtendedPanId = routers.front().ExtendedPanId;
    }
    return dataset;
}

bool ThreadProtocol::SetDataset(const ThreadDataset&) { return false; }
bool ThreadProtocol::GenerateDataset(const std::string&, uint16_t) { return false; }

ThreadDeviceRole ThreadProtocol::GetDeviceRole() const {
    // This program is no Thread node.
    return ThreadDeviceRole::Disabled;
}
bool ThreadProtocol::IsAttached() const { return false; }
bool ThreadProtocol::IsLeader() const { return false; }
bool ThreadProtocol::IsRouter() const { return false; }

ThreadDiagnostics ThreadProtocol::GetThreadDiagnostics() const {
    ThreadDiagnostics diagnostics;
    const auto routers = GetBorderRouters();
    for (const BorderRouter& router : routers) {
        if (!diagnostics.PartitionId) diagnostics.PartitionId = router.PartitionId;
        if (router.Role == ThreadDeviceRole::Router || router.Role == ThreadDeviceRole::Leader) ++diagnostics.RouterCount;
    }
    return diagnostics;
}

std::vector<ThreadRouter> ThreadProtocol::GetRouterTable() const {
    std::vector<ThreadRouter> out;
    for (const BorderRouter& router : GetBorderRouters()) {
        if (router.Role != ThreadDeviceRole::Router && router.Role != ThreadDeviceRole::Leader) continue;
        ThreadRouter entry;
        entry.ExtAddress = router.ExtendedAddress;
        entry.IsLeader = router.Role == ThreadDeviceRole::Leader;
        entry.IsLinkEstablished = router.InterfaceActive;
        out.push_back(entry);
    }
    return out;
}

std::vector<ThreadChild> ThreadProtocol::GetChildTable() const { return {}; }
std::vector<ThreadRouter> ThreadProtocol::GetNeighborTable() const { return GetRouterTable(); }

bool ThreadProtocol::PingDevice(const std::string&, uint32_t) { return false; }
bool ThreadProtocol::SendMulticast(const std::string&, const std::vector<uint8_t>&) { return false; }
bool ThreadProtocol::JoinMulticastGroup(const std::string&) { return false; }
bool ThreadProtocol::LeaveMulticastGroup(const std::string&) { return false; }

bool ThreadProtocol::RegisterService(const std::string&, uint16_t,
                                     const std::vector<std::pair<std::string, std::string>>&) {
    return false;
}
bool ThreadProtocol::UnregisterService(const std::string&) { return false; }

std::vector<std::string> ThreadProtocol::DiscoverServices(const std::string& serviceType) {
    std::string service = serviceType;
    if (service.size() < 6 || service.compare(service.size() - 6, 6, ".local") != 0) service += ".local";
    std::vector<std::string> out;
    for (const auto& instance : Mdns::Querier::Browse(service, kRefreshBrowseMs)) out.push_back(instance.FullName);
    return out;
}

bool ThreadProtocol::SetPSKc(const std::string&) { return false; }
std::string ThreadProtocol::GetPSKc() const { return ""; }

// ===== HELPERS =====

std::string ThreadProtocol::Eui64ToString(uint64_t eui64) const {
    std::string out;
    char part[4];
    for (int i = 7; i >= 0; --i) {
        std::snprintf(part, sizeof part, "%02X", static_cast<unsigned>((eui64 >> (i * 8)) & 0xFF));
        if (!out.empty()) out += ':';
        out += part;
    }
    return out;
}

uint64_t ThreadProtocol::StringToEui64(const std::string& str) const {
    std::string hex;
    for (char c : str) {
        if (std::isxdigit(static_cast<unsigned char>(c))) hex += c;
    }
    return hex.size() == 16 ? ReadBinaryOrHex(hex, 8) : 0;
}

std::string ThreadProtocol::RoleToString(ThreadDeviceRole role) const {
    switch (role) {
        case ThreadDeviceRole::Disabled: return "disabled";
        case ThreadDeviceRole::Detached: return "detached";
        case ThreadDeviceRole::Child: return "child";
        case ThreadDeviceRole::Router: return "router";
        case ThreadDeviceRole::Leader: return "leader";
    }
    return "unknown";
}

std::shared_ptr<ISmartHomeProtocol> CreateThreadProtocol() {
    return std::make_shared<ThreadProtocol>();
}

}  // namespace SmartHome
}  // namespace UltraCanvas
