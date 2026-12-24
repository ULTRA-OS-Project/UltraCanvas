// Apps/UltraDesktop/ui/UltraDesktopTraffic.h
// The network traffic the desktop has read last: the bytes a second received
// and sent between the last two device polls. The widget board's system
// monitor shows it. No UI.
// Version: 0.4.0 - the newest rates only: the traffic panel and its graph are gone with the
//                  info panel's upload and download icons
// Version: 0.3.0 - the two directions' colours
// Version: 0.2.0 - a sample's bytes, SumTraffic: the totals of a span
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

namespace UltraDesktop {

struct TrafficSample {
    double down = 0;   // bytes a second received
    double up = 0;     // bytes a second sent
};

} // namespace UltraDesktop
