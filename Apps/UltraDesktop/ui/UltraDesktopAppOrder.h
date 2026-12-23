// Apps/UltraDesktop/ui/UltraDesktopAppOrder.h
// The order of the running applications on the taskbar when it is automatic
// (DesktopSettings::appOrder): by last use, the application used last at one
// end of the bar. No UI in here, which is what lets the test run it.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraDesktop {

// One application on the bar: what its button is kept by, and its windows.
struct RunningApp {
    std::string key;
    std::vector<uint64_t> windows;
};

// The keys of `apps` - given in the order the bar has them now - by last
// use. `recentWindows` are the windows that have had the focus, the latest
// first; an application was last used when the latest of its windows was.
// `lastUsedFirst`: the application used last comes first (the top or the
// left end of the bar), the others after it, the one used longest ago last;
// false is that order turned around. Applications whose windows never had
// the focus lie beyond the one used longest ago, in the order they have.
inline std::vector<std::string> OrderByLastUse(const std::vector<RunningApp>& apps,
                                               const std::vector<uint64_t>& recentWindows, bool lastUsedFirst) {
    struct Ranked {
        std::string key;
        size_t rank;
    };
    std::vector<Ranked> ranked;
    ranked.reserve(apps.size());
    for (const RunningApp& app : apps) {
        size_t rank = recentWindows.size();   // never used
        for (const uint64_t id : app.windows) {
            const auto it = std::find(recentWindows.begin(), recentWindows.end(), id);
            rank = std::min(rank, static_cast<size_t>(it - recentWindows.begin()));
        }
        ranked.push_back({app.key, rank});
    }
    const size_t never = recentWindows.size();
    std::stable_sort(ranked.begin(), ranked.end(), [lastUsedFirst, never](const Ranked& a, const Ranked& b) {
        if (a.rank == b.rank) return false;   // both never used: as they are
        if (lastUsedFirst) return a.rank < b.rank;
        if (a.rank == never || b.rank == never) return a.rank == never;
        return a.rank > b.rank;
    });
    std::vector<std::string> keys;
    keys.reserve(ranked.size());
    for (Ranked& app : ranked) keys.push_back(std::move(app.key));
    return keys;
}

} // namespace UltraDesktop
