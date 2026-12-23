// Apps/UltraDesktop/ui/UltraDesktopAppOrder.h
// What the taskbars show of the running applications: their order when it is
// automatic (DesktopSettings::appOrder) - by last use, the application used
// last at one end of the bar - and which screen's taskbar a window is on when
// each shows its own screen's (DesktopSettings::appsShown). No UI in here,
// which is what lets the test run it.
// Version: 0.2.0 - TaskbarOfWindow, MergeShownOrder: each screen's own applications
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

// `order` with the keys in `shown` in the order `shown` has them, each in one
// of the places they had; the others stay where they are. What a drag on a
// bar that shows only some of the applications makes of the order of all.
inline std::vector<std::string> MergeShownOrder(std::vector<std::string> order, const std::vector<std::string>& shown) {
    std::vector<std::string> known;   // of the shown ones, those the order has
    for (const std::string& key : shown) {
        if (std::find(order.begin(), order.end(), key) != order.end()) known.push_back(key);
    }
    size_t next = 0;
    for (std::string& key : order) {
        if (next < known.size() && std::find(known.begin(), known.end(), key) != known.end()) key = known[next++];
    }
    return order;
}

// A screen, as far as a window's place on it matters: where it is, and
// whether it has a taskbar. In ListScreens' pixels.
struct TaskbarScreen {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    bool taskbar = true;
};

// Which of `screens` - the main one first - has the window at this rectangle
// on its taskbar: the one with the most of it. A window on a screen without
// a taskbar, or on none of them, is on the first taskbar there is, so no
// window is without a button. 0 when no screen has a taskbar.
inline size_t TaskbarOfWindow(int x, int y, int width, int height, const std::vector<TaskbarScreen>& screens) {
    size_t best = screens.size();
    int64_t most = 0;
    for (size_t i = 0; i < screens.size(); ++i) {
        const TaskbarScreen& s = screens[i];
        const int64_t across = std::min(x + width, s.x + s.width) - std::max(x, s.x);
        const int64_t down = std::min(y + height, s.y + s.height) - std::max(y, s.y);
        if (across <= 0 || down <= 0 || across * down <= most) continue;
        most = across * down;
        best = i;
    }
    if (best < screens.size() && screens[best].taskbar) return best;
    for (size_t i = 0; i < screens.size(); ++i) {
        if (screens[i].taskbar) return i;
    }
    return 0;
}

} // namespace UltraDesktop
