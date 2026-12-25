// OS/Linux/UltraCanvasLinuxLauncherEntry.cpp
// The number on the application's icon in a Linux panel or dock (the Unity
// launcher API): sent for this application (SetCount, see the header), and
// heard from every program for a taskbar to draw (UltraCanvasLauncherCounts,
// UltraCanvasDesktopShell.h). The listener runs a GMainContext of its own on
// a thread of its own; the counts it keeps are read under a mutex.
// Version: 1.1.1 - SessionBusAvailable for the other Linux backends
// Version: 1.1.0 - UltraCanvasLauncherCounts: the Update signals of every program, kept by
//                  desktop entry; a program's number goes with its connection to the bus
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework
#include "UltraCanvasLinuxLauncherEntry.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasDesktopShellBackend.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasPathUtf8.h"

#include <gio/gio.h>

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstring>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <unistd.h>
#include <vector>

namespace UltraCanvas {
namespace LinuxLauncherEntry {

    namespace {

        constexpr const char* kInterface = "com.canonical.Unity.LauncherEntry";
        constexpr const char* kPathPrefix = "/com/canonical/unity/launcherentry/";

        // Without a session bus GIO would try to autolaunch one.
        bool HaveSessionBus() {
            if (!GetEnvUtf8("DBUS_SESSION_BUS_ADDRESS").empty()) return true;
            // systemd's per-user bus, which GIO finds without the variable.
            const std::string runtime = GetEnvUtf8("XDG_RUNTIME_DIR");
            return !runtime.empty() && access((runtime + "/bus").c_str(), F_OK) == 0;
        }

        // The applications folders, the person's own first: $XDG_DATA_HOME
        // (~/.local/share) and then $XDG_DATA_DIRS (/usr/local/share:/usr/share).
        std::vector<std::filesystem::path> ApplicationFolders() {
            std::vector<std::filesystem::path> folders;
            std::string home = GetEnvUtf8("XDG_DATA_HOME");
            if (home.empty()) {
                const std::string user = GetEnvUtf8("HOME");
                if (!user.empty()) home = user + "/.local/share";
            }
            if (!home.empty()) folders.push_back(PathFromUtf8(home) / "applications");
            std::string dirs = GetEnvUtf8("XDG_DATA_DIRS");
            if (dirs.empty()) dirs = "/usr/local/share:/usr/share";
            std::stringstream list(dirs);
            std::string dir;
            while (std::getline(list, dir, ':')) {
                if (!dir.empty()) folders.push_back(PathFromUtf8(dir) / "applications");
            }
            return folders;
        }

        bool IsFile(const std::filesystem::path& p) {
            std::error_code ec;
            return std::filesystem::is_regular_file(p, ec);
        }

        // StartupWMClass= of a desktop entry's [Desktop Entry] group, or "".
        std::string StartupWMClass(const std::filesystem::path& file) {
            std::ifstream in(file);
            if (!in) return "";
            std::string line;
            bool inEntry = false;
            while (std::getline(in, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (!line.empty() && line.front() == '[') {
                    inEntry = line == "[Desktop Entry]";
                    continue;
                }
                if (!inEntry) continue;
                static const std::string key = "StartupWMClass=";
                if (line.compare(0, key.size(), key) == 0) return line.substr(key.size());
            }
            return "";
        }

        std::string Lower(std::string text) {
            std::transform(text.begin(), text.end(), text.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return text;
        }

        std::string FindDesktopFileId(const std::string& appName) {
            // Inside a Flatpak the entry is named after the application id.
            const std::string flatpak = GetEnvUtf8("FLATPAK_ID");
            if (!flatpak.empty()) return flatpak + ".desktop";

            const std::string name = appName.empty() ? std::string("UltraCanvas") : appName;
            const std::vector<std::filesystem::path> folders = ApplicationFolders();
            const std::string candidates[] = {name + ".desktop", Lower(name) + ".desktop"};
            for (const std::string& candidate : candidates) {
                for (const auto& folder : folders) {
                    if (IsFile(folder / PathFromUtf8(candidate))) return candidate;
                }
            }
            // An entry named otherwise that claims the application's windows.
            for (const auto& folder : folders) {
                std::error_code ec;
                std::filesystem::directory_iterator it(folder, ec), end;
                for (; !ec && it != end; it.increment(ec)) {
                    const std::filesystem::path& file = it->path();
                    if (file.extension() != ".desktop" || !IsFile(file)) continue;
                    if (StartupWMClass(file) == name) return PathToUtf8(file.filename());
                }
            }
            return name + ".desktop";
        }

        // The session bus, kept for the process's life; reopened when it closed.
        GDBusConnection* SessionBus() {
            static GDBusConnection* bus = nullptr;
            if (bus && !g_dbus_connection_is_closed(bus)) return bus;
            if (bus) {
                g_object_unref(bus);
                bus = nullptr;
            }
            if (!HaveSessionBus()) return nullptr;
            GError* error = nullptr;
            bus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &error);
            if (!bus) {
                debugOutput << "UltraCanvas: launcher entry: no session bus: "
                            << (error && error->message ? error->message : "?") << std::endl;
                if (error) g_error_free(error);
            }
            return bus;
        }

    } // namespace

    std::string DesktopFileId(const std::string& appName) {
        static std::map<std::string, std::string> found;
        auto it = found.find(appName);
        if (it != found.end()) return it->second;
        const std::string id = FindDesktopFileId(appName);
        found.emplace(appName, id);
        return id;
    }

    void SetCount(const std::string& appName, int count) {
        if (count < 0) count = 0;
        static int shown = 0;
        if (count == shown) return;

        GDBusConnection* bus = SessionBus();
        if (!bus) return;

        const std::string appUri = "application://" + DesktopFileId(appName);
        // One object per application, as libunity names it.
        const std::string path = kPathPrefix + std::to_string(g_str_hash(appUri.c_str()));

        GVariantBuilder properties;
        g_variant_builder_init(&properties, G_VARIANT_TYPE("a{sv}"));
        g_variant_builder_add(&properties, "{sv}", "count", g_variant_new_int64(static_cast<int64_t>(count)));
        g_variant_builder_add(&properties, "{sv}", "count-visible", g_variant_new_boolean(count > 0));

        GError* error = nullptr;
        if (!g_dbus_connection_emit_signal(bus, nullptr, path.c_str(), kInterface, "Update",
                                           g_variant_new("(sa{sv})", appUri.c_str(), &properties), &error)) {
            debugOutput << "UltraCanvas: launcher entry: Update not sent: "
                        << (error && error->message ? error->message : "?") << std::endl;
            if (error) g_error_free(error);
            return;
        }
        shown = count;
    }

    // For UltraCanvasLauncherCounts below.
    namespace {

    // The desktop entry with this id in the applications folders, or "".
    std::string FindEntryFile(const std::string& desktopId) {
        for (const auto& folder : ApplicationFolders()) {
            const std::filesystem::path file = folder / PathFromUtf8(desktopId);
            if (IsFile(file)) return PathToUtf8(file);
        }
        return "";
    }

    std::string StartupWMClassOf(const std::string& desktopId) {
        const std::string file = FindEntryFile(desktopId);
        return file.empty() ? std::string() : StartupWMClass(PathFromUtf8(file));
    }

    std::string LowerText(const std::string& text) { return Lower(text); }

    } // namespace

    bool SessionBusAvailable() { return HaveSessionBus(); }

} // namespace LinuxLauncherEntry

#ifdef ULTRACANVAS_LAUNCHER_COUNTS_NATIVE

// ===== THE NUMBERS OTHER PROGRAMS PUT ON THEIR ICONS =====

namespace {
    constexpr const char* kUriPrefix = "application://";
}

struct UltraCanvasLauncherCounts::Impl {
    struct Entry {
        std::string sender;      // the program's unique name on the bus
        int64_t count = 0;
        bool visible = false;
    };

    mutable std::mutex mutex;
    std::map<std::string, Entry> entries;               // by desktop entry id
    mutable std::map<std::string, std::string> wmClass;  // desktop entry id -> StartupWMClass=, lower case

    ChangedCallback callback;
    std::thread worker;
    GMainContext* context = nullptr;
    GMainLoop* loop = nullptr;

    void Changed() {
        if (callback) callback();
    }

    static int64_t Number(GVariant* v) {
        if (g_variant_is_of_type(v, G_VARIANT_TYPE_INT64)) return g_variant_get_int64(v);
        if (g_variant_is_of_type(v, G_VARIANT_TYPE_UINT64)) return static_cast<int64_t>(g_variant_get_uint64(v));
        if (g_variant_is_of_type(v, G_VARIANT_TYPE_INT32)) return g_variant_get_int32(v);
        if (g_variant_is_of_type(v, G_VARIANT_TYPE_UINT32)) return g_variant_get_uint32(v);
        return -1;
    }

    // Update(s app_uri, a{sv} properties): only what is named changes.
    static void OnUpdate(GDBusConnection*, const gchar* sender, const gchar*, const gchar*, const gchar*,
                         GVariant* parameters, gpointer data) {
        auto* self = static_cast<Impl*>(data);
        if (!g_variant_is_of_type(parameters, G_VARIANT_TYPE("(sa{sv})"))) return;
        const gchar* uri = nullptr;
        GVariantIter* properties = nullptr;
        g_variant_get(parameters, "(&sa{sv})", &uri, &properties);
        std::string id = uri ? uri : "";
        if (id.compare(0, std::strlen(kUriPrefix), kUriPrefix) == 0) id = id.substr(std::strlen(kUriPrefix));
        bool changed = false;
        if (!id.empty()) {
            std::lock_guard<std::mutex> lock(self->mutex);
            Entry& entry = self->entries[id];
            const Entry before = entry;
            entry.sender = sender ? sender : "";
            const gchar* key = nullptr;
            GVariant* value = nullptr;
            while (g_variant_iter_next(properties, "{&sv}", &key, &value)) {
                if (std::strcmp(key, "count") == 0) {
                    const int64_t n = Number(value);
                    if (n >= 0) entry.count = n;
                } else if (std::strcmp(key, "count-visible") == 0 &&
                           g_variant_is_of_type(value, G_VARIANT_TYPE_BOOLEAN)) {
                    entry.visible = g_variant_get_boolean(value);
                }
                g_variant_unref(value);
            }
            changed = entry.count != before.count || entry.visible != before.visible;
        }
        g_variant_iter_free(properties);
        if (changed) self->Changed();
    }

    // A program that left the bus - closed, or crashed without a goodbye -
    // takes its numbers with it.
    static void OnNameOwnerChanged(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar*,
                                   GVariant* parameters, gpointer data) {
        auto* self = static_cast<Impl*>(data);
        if (!g_variant_is_of_type(parameters, G_VARIANT_TYPE("(sss)"))) return;
        const gchar* name = nullptr;
        const gchar* oldOwner = nullptr;
        const gchar* newOwner = nullptr;
        g_variant_get(parameters, "(&s&s&s)", &name, &oldOwner, &newOwner);
        if (!name || name[0] != ':' || (newOwner && *newOwner)) return;
        bool removed = false;
        {
            std::lock_guard<std::mutex> lock(self->mutex);
            for (auto it = self->entries.begin(); it != self->entries.end();) {
                if (it->second.sender == name) {
                    removed = removed || (it->second.visible && it->second.count > 0);
                    it = self->entries.erase(it);
                } else {
                    ++it;
                }
            }
        }
        if (removed) self->Changed();
    }

    static gboolean Quit(gpointer data) {
        g_main_loop_quit(static_cast<GMainLoop*>(data));
        return G_SOURCE_REMOVE;
    }
};

UltraCanvasLauncherCounts::UltraCanvasLauncherCounts() : impl(std::make_unique<Impl>()) {}

UltraCanvasLauncherCounts::~UltraCanvasLauncherCounts() {
    Stop();
}

bool UltraCanvasLauncherCounts::Start(ChangedCallback onChanged, std::string* error) {
    if (running.load()) return true;
    if (!onChanged) {
        if (error) *error = "No action was given for the icons' numbers.";
        return false;
    }
    // Without a session bus GIO would try to start one.
    if (!LinuxLauncherEntry::SessionBusAvailable()) {
        if (error) *error = "There is no session bus to hear the programs on.";
        return false;
    }
    impl->callback = std::move(onChanged);
    impl->context = g_main_context_new();
    impl->loop = g_main_loop_new(impl->context, FALSE);
    running.store(true);

    // The subscriptions are answered on the context that is the thread's
    // default when they are made, so they are made on the listener's thread;
    // Start waits to hear whether they could be.
    std::promise<std::string> subscribed;
    std::future<std::string> result = subscribed.get_future();
    impl->worker = std::thread([this, subscribed = std::move(subscribed)]() mutable {
        Impl* d = impl.get();
        g_main_context_push_thread_default(d->context);
        GError* gerror = nullptr;
        GDBusConnection* bus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &gerror);
        if (!bus) {
            subscribed.set_value(std::string("The session bus is not reachable: ") +
                                 (gerror && gerror->message ? gerror->message : "no answer"));
            if (gerror) g_error_free(gerror);
            g_main_context_pop_thread_default(d->context);
            return;
        }
        const guint update = g_dbus_connection_signal_subscribe(
                bus, nullptr, LinuxLauncherEntry::kInterface, "Update", nullptr, nullptr,
                G_DBUS_SIGNAL_FLAGS_NONE, &Impl::OnUpdate, d, nullptr);
        const guint owners = g_dbus_connection_signal_subscribe(
                bus, "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged", "/org/freedesktop/DBus",
                nullptr, G_DBUS_SIGNAL_FLAGS_NONE, &Impl::OnNameOwnerChanged, d, nullptr);
        subscribed.set_value(std::string());
        g_main_loop_run(d->loop);
        g_dbus_connection_signal_unsubscribe(bus, update);
        g_dbus_connection_signal_unsubscribe(bus, owners);
        // What the unsubscribed handlers still had queued is let go here.
        while (g_main_context_iteration(d->context, FALSE)) {
        }
        g_object_unref(bus);
        g_main_context_pop_thread_default(d->context);
    });
    const std::string why = result.get();
    if (!why.empty()) {
        Stop();
        if (error) *error = why;
        return false;
    }
    return true;
}

void UltraCanvasLauncherCounts::Stop() {
    if (!impl->context) {
        running.store(false);
        return;
    }
    running.store(false);
    // Quit from inside the loop, so a Stop that comes before the loop runs
    // is not lost.
    g_main_context_invoke(impl->context, &Impl::Quit, impl->loop);
    if (impl->worker.joinable()) impl->worker.join();
    g_main_loop_unref(impl->loop);
    g_main_context_unref(impl->context);
    impl->loop = nullptr;
    impl->context = nullptr;
    impl->callback = nullptr;
    std::lock_guard<std::mutex> lock(impl->mutex);
    impl->entries.clear();
}

std::map<std::string, int> UltraCanvasLauncherCounts::Counts() const {
    std::map<std::string, int> counts;
    std::lock_guard<std::mutex> lock(impl->mutex);
    for (const auto& [id, entry] : impl->entries) {
        if (entry.visible && entry.count > 0) {
            counts[id] = static_cast<int>(std::min<int64_t>(entry.count, INT32_MAX));
        }
    }
    return counts;
}

int UltraCanvasLauncherCounts::CountFor(const DesktopWindowInfo& window) const {
    const std::string cls = LinuxLauncherEntry::LowerText(window.appClass);
    const std::string instance = LinuxLauncherEntry::LowerText(window.appName);
    if (cls.empty() && instance.empty()) return 0;
    const std::map<std::string, int> counts = Counts();
    for (const auto& [id, count] : counts) {
        std::string stem = LinuxLauncherEntry::LowerText(id);
        if (stem.size() > 8 && stem.compare(stem.size() - 8, 8, ".desktop") == 0) stem.resize(stem.size() - 8);
        const size_t dot = stem.rfind('.');
        const std::string last = dot == std::string::npos ? std::string() : stem.substr(dot + 1);
        if ((!cls.empty() && (stem == cls || last == cls)) || (!instance.empty() && (stem == instance || last == instance))) {
            return count;
        }
        // An entry named otherwise that claims the program's windows.
        std::string claims;
        {
            std::lock_guard<std::mutex> lock(impl->mutex);
            auto it = impl->wmClass.find(id);
            if (it != impl->wmClass.end()) claims = it->second;
        }
        if (claims.empty()) {
            claims = LinuxLauncherEntry::LowerText(LinuxLauncherEntry::StartupWMClassOf(id));
            if (claims.empty()) claims = "\n";   // read once: there is none
            std::lock_guard<std::mutex> lock(impl->mutex);
            impl->wmClass[id] = claims;
        }
        if (!cls.empty() && claims == cls) return count;
    }
    return 0;
}

#endif // ULTRACANVAS_LAUNCHER_COUNTS_NATIVE

} // namespace UltraCanvas
