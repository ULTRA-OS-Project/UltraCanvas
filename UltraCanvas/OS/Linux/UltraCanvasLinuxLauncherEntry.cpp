// OS/Linux/UltraCanvasLinuxLauncherEntry.cpp
// The number on the application's icon in a Linux panel or dock (the Unity
// launcher API). See the header.
// Version: 1.0.0
// Last Modified: 2026-12-17
// Author: UltraCanvas Framework
#include "UltraCanvasLinuxLauncherEntry.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasPathUtf8.h"

#include <gio/gio.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <system_error>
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

} // namespace LinuxLauncherEntry
} // namespace UltraCanvas
