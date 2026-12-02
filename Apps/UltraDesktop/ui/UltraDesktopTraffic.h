// Apps/UltraDesktop/ui/UltraDesktopTraffic.h
// The network traffic the desktop has seen: one sample per device poll (the
// bytes a second received and sent), kept for the longest time the traffic
// panel can show, and laid out as the columns of its graph. No UI.
// Version: 0.3.0 - the two directions' colours
// Version: 0.2.0 - a sample's bytes, SumTraffic: the totals of a span
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <deque>
#include <vector>

namespace UltraDesktop {

struct TrafficSample {
    std::chrono::steady_clock::time_point at;
    double down = 0;   // bytes a second received
    double up = 0;     // bytes a second sent
    // The bytes received and sent since the sample before this one.
    unsigned long long downBytes = 0;
    unsigned long long upBytes = 0;
};

// The two directions' colours, on the traffic panel's graph and on the bars'
// icons while data moves (DesktopSettings::trafficIconColors): download
// blue, upload orange. {r, g, b}.
inline constexpr unsigned char kTrafficDownRgb[3] = {64, 156, 255};
inline constexpr unsigned char kTrafficUpRgb[3] = {255, 159, 67};

// The spans the traffic panel offers, in minutes; the first is the default.
inline constexpr int kTrafficSpans[] = {15, 30, 60, 120};

inline bool IsTrafficSpan(int minutes) {
    return std::find(std::begin(kTrafficSpans), std::end(kTrafficSpans), minutes) != std::end(kTrafficSpans);
}

class TrafficHistory {
public:
    void Add(const TrafficSample& sample) {
        samples_.push_back(sample);
        const auto oldest = sample.at - std::chrono::minutes(kTrafficSpans[std::size(kTrafficSpans) - 1]) -
                            std::chrono::seconds(30);
        while (!samples_.empty() && samples_.front().at < oldest) samples_.pop_front();
    }
    const std::deque<TrafficSample>& Samples() const { return samples_; }
    // The newest reading; zero before the first.
    TrafficSample Latest() const { return samples_.empty() ? TrafficSample{} : samples_.back(); }

private:
    std::deque<TrafficSample> samples_;
};

// The graph of the last `minutes` before `now` in `columns` columns, oldest
// first: each column the highest rate of the samples that fall in it, or -1
// where the desktop has no sample (before it started). `peak`: the highest
// rate shown, of both directions.
struct TrafficColumns {
    std::vector<double> down;
    std::vector<double> up;
    double peak = 0;
};

inline TrafficColumns LayOutTraffic(const std::deque<TrafficSample>& samples,
                                    std::chrono::steady_clock::time_point now, int minutes, int columns) {
    TrafficColumns out;
    if (columns <= 0 || minutes <= 0) return out;
    out.down.assign(static_cast<size_t>(columns), -1.0);
    out.up.assign(static_cast<size_t>(columns), -1.0);
    const double span = minutes * 60.0;
    for (const TrafficSample& sample : samples) {
        const double age = std::chrono::duration<double>(now - sample.at).count();
        if (age < 0 || age >= span) continue;
        const int column = std::clamp(static_cast<int>((span - age) / span * columns), 0, columns - 1);
        out.down[static_cast<size_t>(column)] = std::max(out.down[static_cast<size_t>(column)], sample.down);
        out.up[static_cast<size_t>(column)] = std::max(out.up[static_cast<size_t>(column)], sample.up);
        out.peak = std::max({out.peak, sample.down, sample.up});
    }
    return out;
}

// What came in and went out in the last `minutes` before `now`: the bytes of
// the samples inside them. For a span that reaches back before the desktop
// started, what the desktop saw.
struct TrafficTotals {
    unsigned long long down = 0;
    unsigned long long up = 0;
};

inline TrafficTotals SumTraffic(const std::deque<TrafficSample>& samples,
                                std::chrono::steady_clock::time_point now, int minutes) {
    TrafficTotals totals;
    const double span = minutes * 60.0;
    for (const TrafficSample& sample : samples) {
        const double age = std::chrono::duration<double>(now - sample.at).count();
        if (age < 0 || age >= span) continue;
        totals.down += sample.downBytes;
        totals.up += sample.upBytes;
    }
    return totals;
}

} // namespace UltraDesktop
