// MatterInteraction.cpp
// Version: 1.1.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "MatterInteraction.h"

#include <cstdio>

namespace UltraCanvas {
namespace SmartHome {
namespace MatterInteraction {

namespace T = MatterTlv;
using namespace MatterMessage;

namespace {

constexpr uint32_t kRevisionTag = 0xFF;
constexpr uint8_t kRevision = 11;

T::Element Revision() { return T::UInt(kRevisionTag, kRevision); }

// AttributePathIB (8.9.2.2): a list whose members say what the path names.
T::Element AttributePath(uint32_t tag, const MatterPath& p) {
    T::Element path = T::List(tag);
    if (p.Endpoint != MatterPath::AnyEndpoint) path.Add(T::UInt(2, p.Endpoint));
    if (p.Cluster != MatterPath::Any) path.Add(T::UInt(3, p.Cluster));
    if (p.Attribute != MatterPath::Any) path.Add(T::UInt(4, p.Attribute));
    return path;
}

void ReadPath(const T::Element* path, MatterPath& p, bool& appendToList, const MatterPath* previous = nullptr) {
    appendToList = false;
    if (!path) return;
    uint64_t v = 0;
    // EnableTagCompression: what the path leaves out is the previous one's.
    bool compressed = false;
    if (previous && path->GetBool(0, compressed) && compressed) {
        p.Endpoint = previous->Endpoint;
        p.Cluster = previous->Cluster;
    }
    if (path->GetUInt(2, v)) p.Endpoint = static_cast<uint16_t>(v);
    if (path->GetUInt(3, v)) p.Cluster = static_cast<uint32_t>(v);
    if (path->GetUInt(4, v)) p.Attribute = static_cast<uint32_t>(v);
    // ListIndex null: this data is one more item of a list sent in chunks.
    if (const T::Element* index = path->Find(5)) appendToList = index->ElementType == T::Type::Null;
}

uint8_t ReadStatus(const T::Element* statusIb) {
    uint64_t status = 0;
    if (statusIb) statusIb->GetUInt(0, status);
    return static_cast<uint8_t>(status);
}

bool SameAttribute(const MatterPath& a, const MatterPath& b) {
    return a.Endpoint == b.Endpoint && a.Cluster == b.Cluster && a.Attribute == b.Attribute;
}

// The AttributeReportIBs of a ReportData message, folded into `out`.
bool ReadReports(const T::Element& message, std::vector<MatterAttributeReport>& out) {
    const T::Element* reports = message.Find(1);
    if (!reports) return true;
    MatterPath previous;
    for (const T::Element& report : reports->Items) {
        MatterAttributeReport r;
        bool append = false;
        if (const T::Element* status = report.Find(0)) {
            ReadPath(status->Find(0), r.Path, append);
            r.StatusCode = ReadStatus(status->Find(1));
            out.push_back(std::move(r));
            continue;
        }
        const T::Element* data = report.Find(1);
        if (!data) continue;
        uint64_t version = 0;
        if (data->GetUInt(0, version)) r.DataVersion = static_cast<uint32_t>(version);
        ReadPath(data->Find(1), r.Path, append, &previous);
        previous = r.Path;
        const T::Element* value = data->Find(2);
        if (!value) continue;
        if (append) {
            for (auto it = out.rbegin(); it != out.rend(); ++it) {
                if (SameAttribute(it->Path, r.Path) && it->Data.ElementType == T::Type::Array) {
                    it->Data.Add(T::Tagged(T::Anonymous, *value));
                    break;
                }
            }
            continue;
        }
        r.Data = T::Tagged(T::Anonymous, *value);
        out.push_back(std::move(r));
    }
    return true;
}

bool SendStatusResponse(MatterExchange& exchange, uint8_t status) {
    return exchange.Send(Protocol::InteractionModel, InteractionModel::StatusResponse,
                         T::Encode(T::Struct(T::Anonymous, {T::UInt(0, status), Revision()})));
}

// Receives one Interaction Model message; a StatusResponse in place of the
// one expected becomes the error.
bool ExpectIm(MatterExchange& exchange, uint8_t opcode, T::Element& out, std::string& error) {
    MatterReceived message;
    if (!exchange.Receive(message, kTimeoutMs, error)) return false;
    if (message.Header.ProtocolId != Protocol::InteractionModel || !T::Decode(message.Payload, out)) {
        error = "the device answered with a message this program cannot read";
        return false;
    }
    if (message.Header.Opcode == opcode) return true;
    if (message.Header.Opcode == InteractionModel::StatusResponse) {
        uint64_t status = 1;
        out.GetUInt(0, status);
        error = DescribeStatus(static_cast<uint8_t>(status));
        return false;
    }
    error = "the device answered with an unexpected message (opcode " + std::to_string(message.Header.Opcode) + ")";
    return false;
}

// Reads ReportData messages until the last chunk, acknowledging each one
// that asks for it.
bool ReceiveReports(MatterExchange& exchange, std::vector<MatterAttributeReport>& out, uint32_t* subscriptionId,
                    std::string& error, bool& answeredLast) {
    for (;;) {
        T::Element report;
        if (!ExpectIm(exchange, InteractionModel::ReportData, report, error)) return false;
        ReadReports(report, out);
        uint64_t id = 0;
        if (subscriptionId && report.GetUInt(0, id)) *subscriptionId = static_cast<uint32_t>(id);
        bool more = false, suppress = false;
        report.GetBool(3, more);
        report.GetBool(4, suppress);
        answeredLast = false;
        if (more || !suppress) {
            if (!SendStatusResponse(exchange, 0)) {
                error = "the device stopped answering";
                return false;
            }
            answeredLast = true;
        }
        if (!more) return true;
    }
}

bool SendTimedRequest(MatterExchange& exchange, uint16_t timedMs, std::string& error) {
    if (!exchange.Send(Protocol::InteractionModel, InteractionModel::TimedRequest,
                       T::Encode(T::Struct(T::Anonymous, {T::UInt(0, timedMs), Revision()})))) {
        error = "the device stopped answering";
        return false;
    }
    T::Element status;
    if (!ExpectIm(exchange, InteractionModel::StatusResponse, status, error)) return false;
    const uint8_t code = ReadStatus(&status);
    if (code != 0) {
        error = DescribeStatus(code);
        return false;
    }
    return true;
}

}  // namespace

std::string DescribeStatus(uint8_t status) {
    switch (status) {
        case 0x00: return "success";
        case 0x01: return "the device refused";
        case 0x7D: return "the subscription is no longer valid";
        case 0x7E: return "this controller is not allowed to do that";
        case 0x7F: return "the device has no such endpoint";
        case 0x80: return "the request is not valid";
        case 0x81: return "the device does not support that command";
        case 0x85: return "the command's fields are not valid";
        case 0x86: return "the device does not have that attribute";
        case 0x87: return "the value is outside what the device accepts";
        case 0x88: return "that attribute cannot be written";
        case 0x89: return "the device has no room for that";
        case 0x8B: return "not found";
        case 0x8D: return "the value is of the wrong type";
        case 0x8F: return "that attribute cannot be read";
        case 0x94: return "the device timed out";
        case 0x9C: return "the device is busy";
        case 0xC3: return "the device does not have that cluster";
        case 0xC6: return "the device needs a timed interaction for that";
        case 0xC9: return "the timed interaction did not match";
        case 0xCA: return "the device needs its fail-safe armed for that";
        default: return "status 0x" + [&] {
            char hex[4];
            std::snprintf(hex, sizeof hex, "%02X", status);
            return std::string(hex);
        }();
    }
}

bool Read(MatterTransport& transport, const std::shared_ptr<MatterSession>& session,
          const std::vector<MatterPath>& paths, std::vector<MatterAttributeReport>& out, std::string& error,
          bool fabricFiltered) {
    auto exchange = transport.NewExchange(session);
    T::Element request = T::Struct(T::Anonymous);
    T::Element list = T::Array(0);
    for (const auto& p : paths) list.Add(AttributePath(T::Anonymous, p));
    request.Add(list);
    request.Add(T::Boolean(3, fabricFiltered));
    request.Add(Revision());
    if (!exchange->Send(Protocol::InteractionModel, InteractionModel::ReadRequest, T::Encode(request))) {
        error = "the device cannot be reached";
        return false;
    }
    bool answered = false;
    return ReceiveReports(*exchange, out, nullptr, error, answered);
}

bool Invoke(MatterTransport& transport, const std::shared_ptr<MatterSession>& session, uint16_t endpoint,
            uint32_t cluster, uint32_t command, const T::Element& fields, T::Element* response, std::string& error,
            uint16_t timedMs) {
    auto exchange = transport.NewExchange(session);
    if (timedMs > 0 && !SendTimedRequest(*exchange, timedMs, error)) return false;
    T::Element data = T::Struct(T::Anonymous, {T::List(0, {T::UInt(0, endpoint), T::UInt(1, cluster), T::UInt(2, command)})});
    T::Element commandFields = T::Tagged(1, fields);
    if (commandFields.ElementType != T::Type::Structure) commandFields = T::Struct(1);
    data.Add(commandFields);
    const T::Element request = T::Struct(T::Anonymous, {T::Boolean(0, false), T::Boolean(1, timedMs > 0),
                                                        T::Array(2, {data}), Revision()});
    if (!exchange->Send(Protocol::InteractionModel, InteractionModel::InvokeRequest, T::Encode(request))) {
        error = "the device cannot be reached";
        return false;
    }
    T::Element reply;
    if (!ExpectIm(*exchange, InteractionModel::InvokeResponse, reply, error)) return false;
    const T::Element* responses = reply.Find(1);
    if (!responses || responses->Items.empty()) {
        error = "the device's answer to the command is empty";
        return false;
    }
    const T::Element& first = responses->Items.front();
    if (const T::Element* status = first.Find(1)) {
        const T::Element* statusIb = status->Find(1);
        const uint8_t code = ReadStatus(statusIb);
        if (code != 0) {
            uint64_t clusterStatus = 0;
            error = DescribeStatus(code);
            if (statusIb && statusIb->GetUInt(1, clusterStatus))
                error += " (cluster status " + std::to_string(clusterStatus) + ")";
            return false;
        }
        if (response) *response = T::Struct(T::Anonymous);
        return true;
    }
    if (const T::Element* commandData = first.Find(0)) {
        if (response) {
            const T::Element* f = commandData->Find(1);
            *response = f ? T::Tagged(T::Anonymous, *f) : T::Struct(T::Anonymous);
        }
        return true;
    }
    error = "the device's answer to the command cannot be read";
    return false;
}

bool Write(MatterTransport& transport, const std::shared_ptr<MatterSession>& session, uint16_t endpoint,
           uint32_t cluster, uint32_t attribute, const T::Element& value, std::string& error, uint16_t timedMs) {
    auto exchange = transport.NewExchange(session);
    if (timedMs > 0 && !SendTimedRequest(*exchange, timedMs, error)) return false;
    MatterPath path;
    path.Endpoint = endpoint;
    path.Cluster = cluster;
    path.Attribute = attribute;
    const T::Element data = T::Struct(T::Anonymous, {AttributePath(1, path), T::Tagged(2, value)});
    const T::Element request = T::Struct(T::Anonymous, {T::Boolean(0, false), T::Boolean(1, timedMs > 0),
                                                        T::Array(2, {data}), Revision()});
    if (!exchange->Send(Protocol::InteractionModel, InteractionModel::WriteRequest, T::Encode(request))) {
        error = "the device cannot be reached";
        return false;
    }
    T::Element reply;
    if (!ExpectIm(*exchange, InteractionModel::WriteResponse, reply, error)) return false;
    if (const T::Element* statuses = reply.Find(0)) {
        for (const T::Element& status : statuses->Items) {
            const uint8_t code = ReadStatus(status.Find(1));
            if (code != 0) {
                error = DescribeStatus(code);
                return false;
            }
        }
    }
    return true;
}

bool Subscribe(MatterTransport& transport, const std::shared_ptr<MatterSession>& session,
               const std::vector<MatterPath>& paths, uint16_t minIntervalSeconds, uint16_t maxIntervalSeconds,
               uint32_t& subscriptionId, uint16_t& maxInterval, std::vector<MatterAttributeReport>& priming,
               std::string& error) {
    auto exchange = transport.NewExchange(session);
    T::Element list = T::Array(3);
    for (const auto& p : paths) list.Add(AttributePath(T::Anonymous, p));
    // KeepSubscriptions false: this one replaces any this controller held.
    const T::Element request = T::Struct(T::Anonymous, {T::Boolean(0, false), T::UInt(1, minIntervalSeconds),
                                                        T::UInt(2, maxIntervalSeconds), list, T::Boolean(7, true),
                                                        Revision()});
    if (!exchange->Send(Protocol::InteractionModel, InteractionModel::SubscribeRequest, T::Encode(request))) {
        error = "the device cannot be reached";
        return false;
    }
    bool answered = false;
    if (!ReceiveReports(*exchange, priming, &subscriptionId, error, answered)) return false;
    T::Element response;
    if (!ExpectIm(*exchange, InteractionModel::SubscribeResponse, response, error)) return false;
    uint64_t id = 0, interval = 0;
    if (!response.GetUInt(0, id) || !response.GetUInt(2, interval)) {
        error = "the device's answer to the subscription cannot be read";
        return false;
    }
    subscriptionId = static_cast<uint32_t>(id);
    maxInterval = static_cast<uint16_t>(interval);
    return true;
}

bool HandleReport(MatterExchange& exchange, const MatterBytes& payload,
                  const std::function<bool(uint32_t subscriptionId)>& accept,
                  std::vector<MatterAttributeReport>& out) {
    T::Element report;
    if (!T::Decode(payload, report)) return false;
    uint64_t id = 0;
    if (!report.GetUInt(0, id) || !accept(static_cast<uint32_t>(id))) {
        SendStatusResponse(exchange, 0x7D);   // INVALID_SUBSCRIPTION
        return false;
    }
    ReadReports(report, out);
    bool more = false, suppress = false;
    report.GetBool(3, more);
    report.GetBool(4, suppress);
    if (more || !suppress) SendStatusResponse(exchange, 0);
    // Further chunks come on the same exchange.
    while (more) {
        std::string error;
        T::Element next;
        if (!ExpectIm(exchange, InteractionModel::ReportData, next, error)) return false;
        ReadReports(next, out);
        more = false;
        suppress = false;
        next.GetBool(3, more);
        next.GetBool(4, suppress);
        if (more || !suppress) SendStatusResponse(exchange, 0);
    }
    return true;
}

}  // namespace MatterInteraction
}  // namespace SmartHome
}  // namespace UltraCanvas
