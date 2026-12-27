// Apps/UltraDesktop/ui/UltraDesktopTraffic.h
// The network traffic the desktop has read last: the bytes a second received
// and sent between the last two device polls. The widget board's system
// monitor shows it. No UI.
// Version: 0.5.0 - TrafficBetween: the rates from two readings and the time between them
// Version: 0.4.0 - the newest rates only: the traffic panel and its graph are gone with the
//                  info panel's upload and download icons
// Version: 0.3.0 - the two directions' colours
// Version: 0.2.0 - a sample's bytes, SumTraffic: the totals of a span
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <algorithm>
#include <cstdint>

namespace UltraDesktop {

struct TrafficSample {
    double down = 0;   // bytes a second received
    double up = 0;     // bytes a second sent
};

// The rates between two readings of the running totals, `seconds` apart. A
// total that went back (an adapter was unplugged) is no traffic.
inline TrafficSample TrafficBetween(uint64_t receivedBefore, uint64_t received, uint64_t sentBefore, uint64_t sent,
                                    double seconds) {
    if (!(seconds > 0)) return {};
    return {static_cast<double>(received - std::min(received, receivedBefore)) / seconds,
            static_cast<double>(sent - std::min(sent, sentBefore)) / seconds};
}

} // namespace UltraDesktop
