// protocols/Zigbee/ezsp/EzspFrame.cpp
// Author: UltraCanvas Framework

#include "EzspFrame.h"

#include <array>

namespace UltraCanvas {
namespace SmartHome {
namespace Ezsp {

namespace {
// Frame control bits that matter here.
constexpr uint8_t kResponseBit = 0x80;
constexpr uint8_t kOverflowBit = 0x01;
constexpr uint8_t kTruncatedBit = 0x02;
}  // namespace

void AppendU16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>(value & 0xFF));
    out.push_back(static_cast<uint8_t>(value >> 8));
}

void AppendU32(std::vector<uint8_t>& out, uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) {
        out.push_back(static_cast<uint8_t>((value >> shift) & 0xFF));
    }
}

uint16_t ReadU16(const std::vector<uint8_t>& data, size_t offset) {
    if (offset + 1 >= data.size()) return 0;
    return static_cast<uint16_t>(data[offset] |
                                 (static_cast<uint16_t>(data[offset + 1]) << 8));
}

uint32_t ReadU32(const std::vector<uint8_t>& data, size_t offset) {
    if (offset + 3 >= data.size()) return 0;
    uint32_t value = 0;
    for (int i = 3; i >= 0; --i) {
        value = (value << 8) | data[offset + static_cast<size_t>(i)];
    }
    return value;
}

std::vector<uint8_t> EncodeVersionCommand(uint8_t sequence, uint8_t desiredVersion) {
    // Legacy header: sequence, frame control, frame id (one byte), then the
    // desired version as the only parameter.
    return {sequence, 0x00, static_cast<uint8_t>(kVersion), desiredVersion};
}

std::optional<VersionResponse> DecodeVersionResponse(const std::vector<uint8_t>& frame) {
    // A legacy-format response: three header bytes then four parameter bytes.
    if (frame.size() < 7) return std::nullopt;
    VersionResponse response;
    response.ProtocolVersion = frame[3];
    response.StackType = frame[4];
    response.StackVersion = static_cast<uint16_t>(
        frame[5] | (static_cast<uint16_t>(frame[6]) << 8));
    return response;
}

std::vector<uint8_t> EncodeCommand(uint8_t protocolVersion, uint8_t sequence,
                                   uint16_t frameId,
                                   const std::vector<uint8_t>& parameters) {
    std::vector<uint8_t> frame;
    if (protocolVersion >= 8) {
        frame.reserve(parameters.size() + 5);
        frame.push_back(sequence);
        frame.push_back(0x00);      // frame control low
        frame.push_back(0x01);      // frame control high: EZSP v8 frame format
        AppendU16(frame, frameId);
    } else {
        frame.reserve(parameters.size() + 3);
        frame.push_back(sequence);
        frame.push_back(0x00);
        frame.push_back(static_cast<uint8_t>(frameId & 0xFF));
    }
    frame.insert(frame.end(), parameters.begin(), parameters.end());
    return frame;
}

std::optional<Frame> DecodeFrame(uint8_t protocolVersion,
                                 const std::vector<uint8_t>& raw) {
    const size_t headerSize = protocolVersion >= 8 ? 5u : 3u;
    if (raw.size() < headerSize) return std::nullopt;

    Frame frame;
    frame.Sequence = raw[0];
    const uint8_t control = raw[1];
    frame.IsResponse = (control & kResponseBit) != 0;
    frame.Overflow = (control & kOverflowBit) != 0;
    frame.Truncated = (control & kTruncatedBit) != 0;

    if (protocolVersion >= 8) {
        frame.Id = static_cast<uint16_t>(raw[3] | (static_cast<uint16_t>(raw[4]) << 8));
    } else {
        frame.Id = raw[2];
    }
    frame.Parameters.assign(raw.begin() + static_cast<long>(headerSize), raw.end());
    return frame;
}

}  // namespace Ezsp
}  // namespace SmartHome
}  // namespace UltraCanvas

// ============================================================================
// Network configuration and formation
// ============================================================================

namespace UltraCanvas {
namespace SmartHome {
namespace Ezsp {

const std::array<uint8_t, 16> kZigbeeAllianceKey{
    'Z', 'i', 'g', 'B', 'e', 'e', 'A', 'l', 'l', 'i', 'a', 'n', 'c', 'e', '0', '9'};

void AppendU64(std::vector<uint8_t>& out, uint64_t v) {
    for (int shift = 0; shift < 64; shift += 8) out.push_back(static_cast<uint8_t>(v >> shift));
}

uint64_t ReadU64(const std::vector<uint8_t>& d, size_t o) {
    if (o + 8 > d.size()) return 0;
    uint64_t v = 0;
    for (int i = 7; i >= 0; --i) v = (v << 8) | d[o + static_cast<size_t>(i)];
    return v;
}

std::vector<uint8_t> EncodeSetConfigValueParams(uint8_t configId, uint16_t value) {
    std::vector<uint8_t> p{configId};
    AppendU16(p, value);
    return p;
}

std::vector<uint8_t> EncodeSetPolicyParams(uint8_t policyId, uint8_t decision) {
    return {policyId, decision};
}

std::vector<uint8_t> EncodeAddEndpointParams(uint8_t endpoint, uint16_t profileId,
                                             uint16_t deviceId, uint8_t deviceVersion,
                                             const std::vector<uint16_t>& inputClusters,
                                             const std::vector<uint16_t>& outputClusters) {
    std::vector<uint8_t> p{endpoint};
    AppendU16(p, profileId);
    AppendU16(p, deviceId);
    p.push_back(deviceVersion);
    p.push_back(static_cast<uint8_t>(inputClusters.size()));
    p.push_back(static_cast<uint8_t>(outputClusters.size()));
    for (uint16_t c : inputClusters) AppendU16(p, c);
    for (uint16_t c : outputClusters) AppendU16(p, c);
    return p;
}

std::vector<uint8_t> EncodeNetworkInitParams(uint8_t protocolVersion) {
    if (protocolVersion < 6) return {};
    std::vector<uint8_t> p;
    AppendU16(p, 0x0000);   // EMBER_NETWORK_INIT_NO_OPTIONS
    return p;
}

std::vector<uint8_t> EncodeAddTransientLinkKeyParams(uint64_t partner,
                                                     const std::array<uint8_t, 16>& key) {
    std::vector<uint8_t> p;
    AppendU64(p, partner);
    p.insert(p.end(), key.begin(), key.end());
    return p;
}

void AppendNetworkParameters(std::vector<uint8_t>& out, const NetworkParameters& n) {
    AppendU64(out, n.ExtendedPanId);
    AppendU16(out, n.PanId);
    out.push_back(n.RadioTxPower);
    out.push_back(n.RadioChannel);
    out.push_back(n.JoinMethod);
    AppendU16(out, n.NwkManagerId);
    out.push_back(n.NwkUpdateId);
    AppendU32(out, n.Channels);
}

std::optional<NetworkParameters> ReadNetworkParameters(const std::vector<uint8_t>& d, size_t o) {
    if (o + kNetworkParametersSize > d.size()) return std::nullopt;
    NetworkParameters n;
    n.ExtendedPanId = ReadU64(d, o);
    n.PanId = ReadU16(d, o + 8);
    n.RadioTxPower = d[o + 10];
    n.RadioChannel = d[o + 11];
    n.JoinMethod = d[o + 12];
    n.NwkManagerId = ReadU16(d, o + 13);
    n.NwkUpdateId = d[o + 15];
    n.Channels = ReadU32(d, o + 16);
    return n;
}

std::optional<NetworkParametersResponse> DecodeNetworkParametersResponse(const std::vector<uint8_t>& p) {
    if (p.size() < 2) return std::nullopt;
    NetworkParametersResponse r;
    r.StatusCode = p[0];
    r.NodeType = p[1];
    if (r.StatusCode != kEmberSuccess) return r;
    auto n = ReadNetworkParameters(p, 2);
    if (!n) return std::nullopt;
    r.Parameters = *n;
    return r;
}

std::vector<uint8_t> EncodeInitialSecurityStateParams(const InitialSecurityState& s) {
    std::vector<uint8_t> p;
    AppendU16(p, s.Bitmask);
    p.insert(p.end(), s.PreconfiguredKey.begin(), s.PreconfiguredKey.end());
    p.insert(p.end(), s.NetworkKey.begin(), s.NetworkKey.end());
    p.push_back(s.NetworkKeySequenceNumber);
    AppendU64(p, s.TrustCenterEui64);
    return p;
}

std::optional<TrustCenterJoin> DecodeTrustCenterJoin(const std::vector<uint8_t>& p) {
    // nodeId(2) eui64(8) status(1) decision(1) parent(2)
    if (p.size() < 14) return std::nullopt;
    TrustCenterJoin j;
    j.NodeId = ReadU16(p, 0);
    j.Eui64 = ReadU64(p, 2);
    j.StatusCode = p[10];
    j.Decision = p[11];
    j.ParentNodeId = ReadU16(p, 12);
    return j;
}

}  // namespace Ezsp
}  // namespace SmartHome
}  // namespace UltraCanvas

// ============================================================================
// APS
// ============================================================================

namespace UltraCanvas {
namespace SmartHome {
namespace Ezsp {

void AppendApsFrame(std::vector<uint8_t>& out, const ApsFrame& aps) {
    AppendU16(out, aps.ProfileId);
    AppendU16(out, aps.ClusterId);
    out.push_back(aps.SourceEndpoint);
    out.push_back(aps.DestinationEndpoint);
    AppendU16(out, aps.Options);
    AppendU16(out, aps.GroupId);
    out.push_back(aps.Sequence);
}

std::optional<ApsFrame> ReadApsFrame(const std::vector<uint8_t>& d, size_t o) {
    if (o + kApsFrameSize > d.size()) return std::nullopt;
    ApsFrame aps;
    aps.ProfileId = ReadU16(d, o);
    aps.ClusterId = ReadU16(d, o + 2);
    aps.SourceEndpoint = d[o + 4];
    aps.DestinationEndpoint = d[o + 5];
    aps.Options = ReadU16(d, o + 6);
    aps.GroupId = ReadU16(d, o + 8);
    aps.Sequence = d[o + 10];
    return aps;
}

std::vector<uint8_t> EncodeSendUnicastParams(uint16_t destination, const ApsFrame& aps,
                                             uint8_t messageTag,
                                             const std::vector<uint8_t>& contents) {
    std::vector<uint8_t> p;
    p.reserve(contents.size() + kApsFrameSize + 5);
    p.push_back(kOutgoingDirect);
    AppendU16(p, destination);
    AppendApsFrame(p, aps);
    p.push_back(messageTag);
    p.push_back(static_cast<uint8_t>(contents.size()));
    p.insert(p.end(), contents.begin(), contents.end());
    return p;
}

std::vector<uint8_t> EncodeSendBroadcastParams(uint16_t destination, const ApsFrame& aps,
                                               uint8_t radius, uint8_t messageTag,
                                               const std::vector<uint8_t>& contents) {
    std::vector<uint8_t> p;
    p.reserve(contents.size() + kApsFrameSize + 5);
    AppendU16(p, destination);
    AppendApsFrame(p, aps);
    p.push_back(radius);
    p.push_back(messageTag);
    p.push_back(static_cast<uint8_t>(contents.size()));
    p.insert(p.end(), contents.begin(), contents.end());
    return p;
}

std::vector<uint8_t> EncodeSendMulticastParams(const ApsFrame& aps, uint8_t hops,
                                               uint8_t nonMemberRadius, uint8_t messageTag,
                                               const std::vector<uint8_t>& contents) {
    std::vector<uint8_t> p;
    p.reserve(contents.size() + kApsFrameSize + 4);
    AppendApsFrame(p, aps);
    p.push_back(hops);
    p.push_back(nonMemberRadius);
    p.push_back(messageTag);
    p.push_back(static_cast<uint8_t>(contents.size()));
    p.insert(p.end(), contents.begin(), contents.end());
    return p;
}

std::optional<IncomingMessage> DecodeIncomingMessage(const std::vector<uint8_t>& p) {
    // type(1) aps(11) lqi(1) rssi(1) sender(2) bindingIndex(1) addressIndex(1)
    // length(1) = 19 bytes before the contents.
    constexpr size_t kHeader = 1 + kApsFrameSize + 1 + 1 + 2 + 1 + 1 + 1;
    if (p.size() < kHeader) return std::nullopt;

    IncomingMessage m;
    m.Type = p[0];
    auto aps = ReadApsFrame(p, 1);
    if (!aps) return std::nullopt;
    m.Aps = *aps;
    size_t o = 1 + kApsFrameSize;
    m.LastHopLqi = p[o++];
    m.LastHopRssi = static_cast<int8_t>(p[o++]);
    m.Sender = ReadU16(p, o); o += 2;
    m.BindingIndex = p[o++];
    m.AddressIndex = p[o++];
    const size_t length = p[o++];
    // A length that overruns the frame is corruption, not a long message.
    if (o + length > p.size()) return std::nullopt;
    m.Contents.assign(p.begin() + static_cast<long>(o),
                      p.begin() + static_cast<long>(o + length));
    return m;
}

std::optional<MessageSent> DecodeMessageSent(const std::vector<uint8_t>& p) {
    // type(1) indexOrDestination(2) aps(11) tag(1) status(1) length(1) contents
    constexpr size_t kHeader = 1 + 2 + kApsFrameSize + 1 + 1 + 1;
    if (p.size() < kHeader) return std::nullopt;
    MessageSent m;
    m.Type = p[0];
    m.IndexOrDestination = ReadU16(p, 1);
    auto aps = ReadApsFrame(p, 3);
    if (!aps) return std::nullopt;
    m.Aps = *aps;
    size_t o = 3 + kApsFrameSize;
    m.MessageTag = p[o++];
    m.StatusCode = p[o++];
    const size_t length = p[o++];
    if (o + length > p.size()) return std::nullopt;
    m.Contents.assign(p.begin() + static_cast<long>(o),
                      p.begin() + static_cast<long>(o + length));
    return m;
}

// ============================================================================
// ZDO
// ============================================================================

namespace Zdo {

std::vector<uint8_t> EncodeActiveEpReq(uint8_t tsn, uint16_t nwk) {
    std::vector<uint8_t> f{tsn};
    AppendU16(f, nwk);
    return f;
}

std::vector<uint8_t> EncodeSimpleDescReq(uint8_t tsn, uint16_t nwk, uint8_t endpoint) {
    std::vector<uint8_t> f{tsn};
    AppendU16(f, nwk);
    f.push_back(endpoint);
    return f;
}

std::vector<uint8_t> EncodeNodeDescReq(uint8_t tsn, uint16_t nwk) {
    return EncodeActiveEpReq(tsn, nwk);   // identical layout
}

std::vector<uint8_t> EncodeIeeeAddrReq(uint8_t tsn, uint16_t nwk) {
    std::vector<uint8_t> f{tsn};
    AppendU16(f, nwk);
    f.push_back(0x00);   // request type: single device response
    f.push_back(0x00);   // start index
    return f;
}

std::vector<uint8_t> EncodeBindReq(uint8_t tsn, uint64_t srcIeee, uint8_t srcEp,
                                   uint16_t cluster, uint64_t dstIeee, uint8_t dstEp) {
    std::vector<uint8_t> f{tsn};
    AppendU64(f, srcIeee);
    f.push_back(srcEp);
    AppendU16(f, cluster);
    f.push_back(0x03);   // destination address mode: 64-bit address + endpoint
    AppendU64(f, dstIeee);
    f.push_back(dstEp);
    return f;
}

std::vector<uint8_t> EncodeUnbindReq(uint8_t tsn, uint64_t srcIeee, uint8_t srcEp,
                                     uint16_t cluster, uint64_t dstIeee, uint8_t dstEp) {
    return EncodeBindReq(tsn, srcIeee, srcEp, cluster, dstIeee, dstEp);   // same layout
}

std::vector<uint8_t> EncodeMgmtLeaveReq(uint8_t tsn, uint64_t ieee, bool rejoin,
                                        bool removeChildren) {
    std::vector<uint8_t> f{tsn};
    AppendU64(f, ieee);
    f.push_back(static_cast<uint8_t>((removeChildren ? 0x40 : 0) | (rejoin ? 0x80 : 0)));
    return f;
}

std::vector<uint8_t> EncodeMgmtPermitJoiningReq(uint8_t tsn, uint8_t duration) {
    return {tsn, duration, 0x01};
}

std::vector<uint8_t> EncodeMgmtNwkUpdateChannelChange(uint8_t tsn, uint32_t channelMask,
                                                      uint8_t nwkUpdateId) {
    std::vector<uint8_t> f{tsn};
    AppendU32(f, channelMask);
    f.push_back(0xFE);           // ScanDuration: channel change
    f.push_back(nwkUpdateId);
    return f;
}

std::optional<ActiveEpRsp> DecodeActiveEpRsp(const std::vector<uint8_t>& f) {
    if (f.size() < 5) return std::nullopt;
    ActiveEpRsp r;
    r.Tsn = f[0]; r.StatusCode = f[1]; r.Nwk = ReadU16(f, 2);
    const size_t count = f[4];
    if (5 + count > f.size()) return std::nullopt;
    r.Endpoints.assign(f.begin() + 5, f.begin() + 5 + static_cast<long>(count));
    return r;
}

std::optional<SimpleDescRsp> DecodeSimpleDescRsp(const std::vector<uint8_t>& f) {
    if (f.size() < 5) return std::nullopt;
    SimpleDescRsp r;
    r.Tsn = f[0]; r.StatusCode = f[1]; r.Nwk = ReadU16(f, 2);
    const size_t length = f[4];
    if (r.StatusCode != kStatusSuccess) {
        // A failure carries no descriptor; return the status and nothing else.
        r.Endpoint = 0; r.ProfileId = 0; r.DeviceId = 0; r.DeviceVersion = 0;
        return r;
    }
    // Descriptor: endpoint(1) profile(2) device(2) version(1) inCount(1) in[] outCount(1) out[]
    size_t o = 5;
    if (length < 7 || o + 7 > f.size()) return std::nullopt;
    r.Endpoint = f[o++];
    r.ProfileId = ReadU16(f, o); o += 2;
    r.DeviceId = ReadU16(f, o); o += 2;
    r.DeviceVersion = static_cast<uint8_t>(f[o++] & 0x0F);
    size_t inCount = f[o++];
    if (o + inCount * 2 + 1 > f.size()) return std::nullopt;
    for (size_t i = 0; i < inCount; ++i) { r.InputClusters.push_back(ReadU16(f, o)); o += 2; }
    size_t outCount = f[o++];
    if (o + outCount * 2 > f.size()) return std::nullopt;
    for (size_t i = 0; i < outCount; ++i) { r.OutputClusters.push_back(ReadU16(f, o)); o += 2; }
    return r;
}

std::optional<NodeDescRsp> DecodeNodeDescRsp(const std::vector<uint8_t>& f) {
    if (f.size() < 4) return std::nullopt;
    NodeDescRsp r;
    r.Tsn = f[0]; r.StatusCode = f[1]; r.Nwk = ReadU16(f, 2);
    r.LogicalType = 0xFF; r.ManufacturerCode = 0;
    if (r.StatusCode != kStatusSuccess) return r;
    // Node descriptor is 13 bytes: byte 0 low three bits are the logical type,
    // manufacturer code is at bytes 3-4.
    if (f.size() < 4 + 13) return std::nullopt;
    r.LogicalType = static_cast<uint8_t>(f[4] & 0x07);
    r.ManufacturerCode = ReadU16(f, 4 + 3);
    return r;
}

std::optional<IeeeAddrRsp> DecodeIeeeAddrRsp(const std::vector<uint8_t>& f) {
    if (f.size() < 2) return std::nullopt;
    IeeeAddrRsp r;
    r.Tsn = f[0]; r.StatusCode = f[1]; r.Ieee = 0; r.Nwk = 0;
    if (r.StatusCode != kStatusSuccess) return r;
    if (f.size() < 12) return std::nullopt;
    r.Ieee = ReadU64(f, 2);
    r.Nwk = ReadU16(f, 10);
    return r;
}

std::vector<uint8_t> EncodeMgmtLqiReq(uint8_t tsn, uint8_t startIndex) { return {tsn, startIndex}; }
std::vector<uint8_t> EncodeMgmtRtgReq(uint8_t tsn, uint8_t startIndex) { return {tsn, startIndex}; }

std::optional<MgmtLqiRsp> DecodeMgmtLqiRsp(const std::vector<uint8_t>& f) {
    // tsn status total start count, then count x 22 bytes. A failed request
    // ends after the status.
    if (f.size() < 2) return std::nullopt;
    MgmtLqiRsp r{f[0], f[1], 0, 0, {}};
    if (r.StatusCode != 0) return r;
    if (f.size() < 5) return std::nullopt;
    r.Total = f[2];
    r.Start = f[3];
    const size_t count = f[4];
    if (f.size() < 5 + count * 22) return std::nullopt;
    for (size_t i = 0; i < count; ++i) {
        const size_t at = 5 + i * 22;
        NeighborEntry e;
        e.ExtendedPanId = ReadU64(f, at);
        e.Ieee = ReadU64(f, at + 8);
        e.Nwk = ReadU16(f, at + 16);
        e.DeviceType = f[at + 18] & 0x03;
        e.RxOnWhenIdle = (f[at + 18] >> 2) & 0x03;
        e.Relationship = (f[at + 18] >> 4) & 0x07;
        e.PermitJoining = f[at + 19] & 0x03;
        e.Depth = f[at + 20];
        e.Lqi = f[at + 21];
        r.Entries.push_back(e);
    }
    return r;
}

std::optional<MgmtRtgRsp> DecodeMgmtRtgRsp(const std::vector<uint8_t>& f) {
    // tsn status total start count, then count x 5 bytes.
    if (f.size() < 2) return std::nullopt;
    MgmtRtgRsp r{f[0], f[1], 0, 0, {}};
    if (r.StatusCode != 0) return r;
    if (f.size() < 5) return std::nullopt;
    r.Total = f[2];
    r.Start = f[3];
    const size_t count = f[4];
    if (f.size() < 5 + count * 5) return std::nullopt;
    for (size_t i = 0; i < count; ++i) {
        const size_t at = 5 + i * 5;
        RouteEntry e;
        e.Destination = ReadU16(f, at);
        e.RouteStatus = f[at + 2] & 0x07;
        e.NextHop = ReadU16(f, at + 3);
        r.Entries.push_back(e);
    }
    return r;
}

std::optional<StatusRsp> DecodeStatusRsp(const std::vector<uint8_t>& f) {
    if (f.size() < 2) return std::nullopt;
    return StatusRsp{f[0], f[1]};
}

std::optional<DeviceAnnce> DecodeDeviceAnnce(const std::vector<uint8_t>& f) {
    // tsn(1) nwk(2) ieee(8) capability(1)
    if (f.size() < 12) return std::nullopt;
    DeviceAnnce a;
    a.Tsn = f[0];
    a.Nwk = ReadU16(f, 1);
    a.Ieee = ReadU64(f, 3);
    a.Capability = f[11];
    return a;
}

}  // namespace Zdo

std::optional<NcpNeighbor> DecodeGetNeighborResponse(const std::vector<uint8_t>& p) {
    // status, shortId(2) averageLqi inCost outCost age longId(8)
    if (p.size() < 15 || p[0] != kEmberSuccess) return std::nullopt;
    NcpNeighbor n;
    n.Nwk = ReadU16(p, 1);
    n.AverageLqi = p[3];
    n.InCost = p[4];
    n.OutCost = p[5];
    n.Age = p[6];
    n.Ieee = ReadU64(p, 7);
    return n;
}

std::optional<NcpRoute> DecodeGetRouteTableEntryResponse(const std::vector<uint8_t>& p) {
    // status, destination(2) nextHop(2) status age concentratorType routeRecordState
    if (p.size() < 9 || p[0] != kEmberSuccess) return std::nullopt;
    NcpRoute r;
    r.Destination = ReadU16(p, 1);
    r.NextHop = ReadU16(p, 3);
    r.RouteStatus = p[5];
    r.Age = p[6];
    return r;
}

// ============================================================================
// ZCL
// ============================================================================

namespace Zcl {

std::optional<Header> DecodeHeader(const std::vector<uint8_t>& frame) {
    if (frame.size() < 3) return std::nullopt;
    Header h;
    h.FrameControl = frame[0];
    h.ClusterSpecific = (h.FrameControl & 0x03) == 0x01;
    h.ManufacturerSpecific = (h.FrameControl & 0x04) != 0;
    h.FromServer = (h.FrameControl & 0x08) != 0;
    size_t o = 1;
    if (h.ManufacturerSpecific) {
        if (frame.size() < 5) return std::nullopt;
        h.ManufacturerCode = ReadU16(frame, o);
        o += 2;
    }
    h.Tsn = frame[o++];
    h.CommandId = frame[o++];
    h.PayloadOffset = o;
    return h;
}

std::optional<size_t> FixedWidth(uint8_t t) {
    // ZCL specification, table 2-10. Ranges first, then the singles.
    if (t >= 0x08 && t <= 0x0F) return t - 0x07;    // 8..64-bit data
    if (t >= 0x18 && t <= 0x1F) return t - 0x17;    // bitmap8..64
    if (t >= 0x20 && t <= 0x27) return t - 0x1F;    // uint8..64
    if (t >= 0x28 && t <= 0x2F) return t - 0x27;    // int8..64
    switch (t) {
        case 0x10: return 1;                        // bool
        case 0x30: return 1;                        // enum8
        case 0x31: return 2;                        // enum16
        case 0x38: return 2;                        // semi-precision float
        case 0x39: return 4;                        // single
        case 0x3A: return 8;                        // double
        case 0xE0: case 0xE1: case 0xE2: return 4;  // time of day, date, UTC
        case 0xE8: case 0xE9: return 2;             // cluster id, attribute id
        case 0xEA: return 4;                        // BACnet OID
        case 0xF0: return 8;                        // EUI64
        case 0xF1: return 16;                       // 128-bit key
        case 0x00: case 0xFF: return 0;             // no data / unknown
        default: return std::nullopt;               // strings, arrays, structs…
    }
}

std::vector<Attribute> DecodeAttributes(const std::vector<uint8_t>& f, size_t o, bool withStatus) {
    std::vector<Attribute> out;
    while (o + 2 <= f.size()) {
        Attribute a;
        a.Id = ReadU16(f, o); o += 2;
        if (withStatus) {
            if (o >= f.size()) break;
            a.StatusCode = f[o++];
            // An unsuccessful record carries no type or value.
            if (a.StatusCode != 0x00) { out.push_back(a); continue; }
        }
        if (o >= f.size()) break;
        a.DataType = f[o++];

        size_t width = 0;
        if (auto fixed = FixedWidth(a.DataType)) {
            width = *fixed;
        } else if (a.DataType == 0x41 || a.DataType == 0x42) {
            // octet / character string: one-byte length prefix; 0xFF is "invalid"
            if (o >= f.size()) break;
            const uint8_t len = f[o];
            width = (len == 0xFF) ? 1 : 1 + static_cast<size_t>(len);
        } else if (a.DataType == 0x43 || a.DataType == 0x44) {
            // long octet / character string: two-byte length prefix
            if (o + 2 > f.size()) break;
            const uint16_t len = ReadU16(f, o);
            width = (len == 0xFFFF) ? 2 : 2 + static_cast<size_t>(len);
        } else {
            // Arrays, structures, sets: not sized here. Stop rather than
            // misread everything that follows.
            break;
        }
        if (o + width > f.size()) break;
        a.Value.assign(f.begin() + static_cast<long>(o), f.begin() + static_cast<long>(o + width));
        o += width;
        out.push_back(a);
    }
    return out;
}

}  // namespace Zcl
}  // namespace Ezsp
}  // namespace SmartHome
}  // namespace UltraCanvas
