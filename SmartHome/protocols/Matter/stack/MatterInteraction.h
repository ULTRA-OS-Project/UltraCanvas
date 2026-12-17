// MatterInteraction.h
// The Interaction Model client (Matter Core Specification, chapter 8): read
// and write attributes, invoke commands and subscribe to changes, over a
// secure session. Paths may leave out the endpoint, cluster or attribute,
// which the device then reads as "every one".
//
// Version: 1.1.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include "MatterExchange.h"
#include "MatterTlv.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {

struct MatterPath {
    static constexpr uint16_t AnyEndpoint = 0xFFFF;
    static constexpr uint32_t Any = 0xFFFFFFFFu;
    uint16_t Endpoint = AnyEndpoint;
    uint32_t Cluster = Any;
    uint32_t Attribute = Any;   // or a command
};

struct MatterAttributeReport {
    MatterPath Path;
    MatterTlv::Element Data;
    uint32_t DataVersion = 0;
    uint8_t StatusCode = 0;      // an Interaction Model status; 0 is success
};

namespace MatterInteraction {

constexpr int kTimeoutMs = 15000;

// "unsupported attribute", "needs a timed interaction" and the like.
std::string DescribeStatus(uint8_t status);

// `fabricFiltered` false reads a fabric-scoped list whole - every fabric's
// entries, as far as they are not fabric-sensitive - instead of only this
// fabric's.
bool Read(MatterTransport& transport, const std::shared_ptr<MatterSession>& session,
          const std::vector<MatterPath>& paths, std::vector<MatterAttributeReport>& out, std::string& error,
          bool fabricFiltered = true);

// Invokes a command. `fields` is the command's structure (its tag does not
// matter); `response`, when given, gets the response command's fields.
// `timedMs` > 0 sends it as a timed interaction, which locks and the
// administrator commands need.
bool Invoke(MatterTransport& transport, const std::shared_ptr<MatterSession>& session, uint16_t endpoint,
            uint32_t cluster, uint32_t command, const MatterTlv::Element& fields, MatterTlv::Element* response,
            std::string& error, uint16_t timedMs = 0);

bool Write(MatterTransport& transport, const std::shared_ptr<MatterSession>& session, uint16_t endpoint,
           uint32_t cluster, uint32_t attribute, const MatterTlv::Element& value, std::string& error,
           uint16_t timedMs = 0);

// Subscribes; `priming` gets the first report. Later reports arrive as
// unsolicited ReportData messages for HandleReport.
bool Subscribe(MatterTransport& transport, const std::shared_ptr<MatterSession>& session,
               const std::vector<MatterPath>& paths, uint16_t minIntervalSeconds, uint16_t maxIntervalSeconds,
               uint32_t& subscriptionId, uint16_t& maxInterval, std::vector<MatterAttributeReport>& priming,
               std::string& error);

// Reads an unsolicited ReportData (a subscription's report), answers it on
// its exchange, and returns what it carried. A report for a subscription
// `accept` does not know is answered "invalid subscription", which makes the
// device drop it, and returns false.
bool HandleReport(MatterExchange& exchange, const MatterBytes& payload,
                  const std::function<bool(uint32_t subscriptionId)>& accept,
                  std::vector<MatterAttributeReport>& out);

}  // namespace MatterInteraction
}  // namespace SmartHome
}  // namespace UltraCanvas
