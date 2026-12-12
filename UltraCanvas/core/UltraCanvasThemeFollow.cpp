// core/UltraCanvasThemeFollow.cpp
// The functions that put an application's own colours on its elements, kept
// to be called again when the look changes. See UltraCanvasThemeFollow.h.
//
// One registry for the process, keyed by element and slot. The first entry
// installs a theme change handler; it is added after the application's own
// (installed at Initialize), so it runs after the windows were walked and a
// colour set here stands over the themed style.
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework

#include "UltraCanvasThemeFollow.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace UltraCanvas {

namespace {

struct Entry {
    std::weak_ptr<const void> owner;
    std::function<void()> apply;
    uint64_t order = 0;
};

using Key = std::pair<const void*, std::string>;

std::map<Key, Entry>& Registry() {
    static std::map<Key, Entry> registry;
    return registry;
}

uint64_t NextOrder() {
    static uint64_t order = 0;
    return ++order;
}

// Entries whose element is gone are dropped.
void Prune() {
    auto& registry = Registry();
    for (auto it = registry.begin(); it != registry.end();) {
        if (it->second.owner.expired()) it = registry.erase(it);
        else ++it;
    }
}

void InstallHandlerOnce() {
    static bool installed = false;
    if (installed) return;
    installed = true;
    UltraCanvasTheme::AddChangeHandler([](const UltraCanvasTheme&) { UltraCanvasThemeFollow::Reapply(); });
}

} // namespace

void UltraCanvasThemeFollow::Keep(const void* element, std::weak_ptr<const void> owner, const std::string& slot,
                                  std::function<void()> apply) {
    if (!element || !apply) return;
    InstallHandlerOnce();
    auto& registry = Registry();
    // An address is reused once its element is gone: the dead are dropped
    // before the registry doubles, so it stays near the living.
    static std::size_t pruneAt = 512;
    if (registry.size() >= pruneAt) {
        Prune();
        pruneAt = std::max<std::size_t>(512, registry.size() * 2);
    }
    Entry entry;
    entry.owner = std::move(owner);
    entry.apply = std::move(apply);
    entry.order = NextOrder();
    registry[{element, slot}] = std::move(entry);
}

void UltraCanvasThemeFollow::Forget(const void* element, const std::string& slot) {
    Registry().erase({element, slot});
}

void UltraCanvasThemeFollow::Reapply() {
    Prune();
    // A copy, sorted: a function may style another element through here.
    std::vector<std::pair<uint64_t, std::function<void()>>> todo;
    todo.reserve(Registry().size());
    for (const auto& [key, entry] : Registry()) todo.emplace_back(entry.order, entry.apply);
    std::sort(todo.begin(), todo.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (auto& [order, apply] : todo) apply();
}

std::size_t UltraCanvasThemeFollow::Count() {
    Prune();
    return Registry().size();
}

} // namespace UltraCanvas
