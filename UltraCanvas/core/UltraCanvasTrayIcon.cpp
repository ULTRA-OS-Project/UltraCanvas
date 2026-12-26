// core/UltraCanvasTrayIcon.cpp
// The shared half of UltraCanvasTrayIcon: the menu's callbacks, taking the
// backend's events to the UI thread, and the fallback for a platform with no
// backend. See include/UltraCanvasTrayIcon.h.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasTrayIcon.h"
#include "UltraCanvasTrayIconBackend.h"
#include "UltraCanvasApplication.h"

#include <mutex>
#include <utility>

namespace UltraCanvas {

TrayMenuEntry TrayMenuEntry::Item(const std::string& label, std::function<void()> onSelect, bool enabled) {
    TrayMenuEntry entry;
    entry.label = label;
    entry.onSelect = std::move(onSelect);
    entry.enabled = enabled;
    return entry;
}

TrayMenuEntry TrayMenuEntry::Check(const std::string& label, bool checked, std::function<void()> onSelect) {
    TrayMenuEntry entry;
    entry.label = label;
    entry.onSelect = std::move(onSelect);
    entry.checkable = true;
    entry.checked = checked;
    return entry;
}

TrayMenuEntry TrayMenuEntry::Separator() {
    TrayMenuEntry entry;
    entry.separator = true;
    return entry;
}

struct TrayIconState {
    // The backend's events arrive on its own thread (Linux) while the UI
    // thread changes the menu: both under the mutex.
    std::mutex mutex;
    TrayIconBackend::Description description;
    std::vector<TrayMenuEntry> menu;
    std::function<void()> onActivate;
    TrayIconBackend::Native* native = nullptr;
};

namespace {

    std::vector<TrayIconBackend::MenuLine> LinesOf(const std::vector<TrayMenuEntry>& menu) {
        std::vector<TrayIconBackend::MenuLine> lines;
        lines.reserve(menu.size());
        for (const TrayMenuEntry& entry : menu) {
            TrayIconBackend::MenuLine line;
            line.separator = entry.separator;
            if (!entry.separator) {
                line.label = entry.label;
                line.enabled = entry.enabled;
                line.checkable = entry.checkable;
                line.checked = entry.checked;
            }
            lines.push_back(std::move(line));
        }
        return lines;
    }

    // What the backend reports, run where the callbacks belong. The
    // callback is taken when the event arrives - the menu it was chosen
    // from - and runs only while the icon still exists.
    void OnBackendEvent(const std::weak_ptr<TrayIconState>& weak, int menuIndex) {
        auto state = weak.lock();
        if (!state) return;
        std::function<void()> callback;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (menuIndex < 0) {
                callback = state->onActivate;
            } else if (static_cast<size_t>(menuIndex) < state->menu.size() &&
                       !state->menu[static_cast<size_t>(menuIndex)].separator &&
                       state->menu[static_cast<size_t>(menuIndex)].enabled) {
                callback = state->menu[static_cast<size_t>(menuIndex)].onSelect;
            }
        }
        if (!callback) return;
        auto run = [weak, callback]() {
            auto alive = weak.lock();
            if (!alive) return;
            {
                std::lock_guard<std::mutex> lock(alive->mutex);
                if (!alive->native) return;   // hidden since
            }
            callback();
        };
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread(std::move(run));
        } else {
            run();
        }
    }

} // namespace

UltraCanvasTrayIcon::UltraCanvasTrayIcon() : state(std::make_shared<TrayIconState>()) {}

UltraCanvasTrayIcon::~UltraCanvasTrayIcon() {
    Hide();
}

bool UltraCanvasTrayIcon::Show(const std::string& id, const std::string& iconFile, const std::string& tooltip,
                               std::string* error) {
    TrayIconBackend::Description description;
    TrayIconBackend::Native* native = nullptr;
    bool iconChanged = false;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->onActivate = onActivate;
        iconChanged = state->description.iconFile != iconFile;
        state->description.id = id;
        state->description.iconFile = iconFile;
        state->description.tooltip = tooltip;
        state->description.menu = LinesOf(state->menu);
        description = state->description;
        native = state->native;
    }
    if (native) {
        TrayIconBackend::Update(native, description, iconChanged);
        return true;
    }
    std::string why;
    std::weak_ptr<TrayIconState> weak = state;
    native = TrayIconBackend::Create(description, [weak](int menuIndex) { OnBackendEvent(weak, menuIndex); }, why);
    if (!native) {
        if (error) *error = why;
        return false;
    }
    std::lock_guard<std::mutex> lock(state->mutex);
    state->native = native;
    return true;
}

void UltraCanvasTrayIcon::Hide() {
    TrayIconBackend::Native* native = nullptr;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        std::swap(native, state->native);
    }
    // Outside the lock: an event the backend is delivering meanwhile takes
    // it, and Destroy waits for that.
    if (native) TrayIconBackend::Destroy(native);
}

bool UltraCanvasTrayIcon::IsShown() const {
    std::lock_guard<std::mutex> lock(state->mutex);
    return state->native != nullptr;
}

void UltraCanvasTrayIcon::SetTooltip(const std::string& tooltip) {
    TrayIconBackend::Description description;
    TrayIconBackend::Native* native = nullptr;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->description.tooltip == tooltip) return;
        state->description.tooltip = tooltip;
        description = state->description;
        native = state->native;
    }
    if (native) TrayIconBackend::Update(native, description, false);
}

void UltraCanvasTrayIcon::SetMenu(std::vector<TrayMenuEntry> menu) {
    TrayIconBackend::Description description;
    TrayIconBackend::Native* native = nullptr;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->menu = std::move(menu);
        state->onActivate = onActivate;
        state->description.menu = LinesOf(state->menu);
        description = state->description;
        native = state->native;
    }
    if (native) TrayIconBackend::Update(native, description, false);
}

bool UltraCanvasTrayIcon::IsAvailable(std::string* reason) {
    std::string why;
    const bool available = TrayIconBackend::Available(why);
    if (reason) *reason = why;
    return available;
}

// ===== FALLBACK =====
#ifndef ULTRACANVAS_TRAYICON_NATIVE
namespace TrayIconBackend {

    struct Native {};

    Native* Create(const Description&, EventCallback, std::string& error) {
        Available(error);
        return nullptr;
    }
    void Update(Native*, const Description&, bool) {}
    void Destroy(Native*) {}
    bool Available(std::string& reason) {
        reason = "This system has no notification area for a program's icon.";
        return false;
    }

} // namespace TrayIconBackend
#endif

} // namespace UltraCanvas
