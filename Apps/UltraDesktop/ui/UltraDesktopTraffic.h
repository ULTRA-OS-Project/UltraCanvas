// Apps/UltraDesktop/ui/UltraDesktopTraffic.h
// The network traffic the desktop has read last: the bytes a second received
// and sent between the last two device polls. The widget board's system
// monitor shows it. No UI.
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
