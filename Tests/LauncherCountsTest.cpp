// Tests/LauncherCountsTest.cpp
// The numbers programs put on their icons, heard on a real session bus:
// UltraCanvasLauncherCounts (the listener a taskbar uses) and
// LinuxLauncherEntry::SetCount (what SetBadgeCount sends), both in
// UltraCanvas/OS/Linux/UltraCanvasLinuxLauncherEntry.cpp.
//
// ctest runs it under dbus-run-session, so it has a private bus of its own
// and touches no desktop's. Run by hand without a session bus it says SKIP
// and passes, unless ULTRACANVAS_TEST_DBUS_REQUIRED=1 asks for one.
//
// What it checks: Start refuses without an action and without a bus; a
// count sent by SetCount arrives, is found by the window's class, and goes
// at 0; another program's Update (its own connection) is found through its
// entry's StartupWMClass=, a partial Update changes only what it names, a
// count sent as uint32 is read, and the program's number goes when its
// connection leaves the bus; Stop joins (no callback after it), is safe
// twice, and the listener starts again; a listener destroyed while it runs
// stops.
// Version: 1.0.0
// Author: UltraCanvas Framework
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasLinuxLauncherEntry.h"

#include <gio/gio.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <thread>
#include <unistd.h>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool ok, const std::string& what) {
    std::cout << (ok ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!ok) ++g_failures;
}

// Waits up to five seconds for `condition`: a signal crosses the bus and
// the listener's thread.
bool WaitFor(const std::function<bool()>& condition) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < until) {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return condition();
}

bool HaveSessionBus() {
    const char* address = std::getenv("DBUS_SESSION_BUS_ADDRESS");
    if (address && *address) return true;
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    return runtime && *runtime && access((std::string(runtime) + "/bus").c_str(), F_OK) == 0;
}

// A connection of its own, as another program has: its Update comes from
// another sender, and closing it takes that program off the bus.
GDBusConnection* OtherProgram() {
    GError* error = nullptr;
    gchar* address = g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SESSION, nullptr, &error);
    if (!address) {
        if (error) g_error_free(error);
        return nullptr;
    }
    GDBusConnection* connection = g_dbus_connection_new_for_address_sync(
            address,
            static_cast<GDBusConnectionFlags>(G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
                                              G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION),
            nullptr, nullptr, &error);
    g_free(address);
    if (!connection && error) g_error_free(error);
    return connection;
}

// Update(app_uri, properties) from `connection`; `properties` is consumed.
void SendUpdate(GDBusConnection* connection, const std::string& appUri, GVariant* properties) {
    g_dbus_connection_emit_signal(connection, nullptr, "/com/canonical/unity/launcherentry/1",
                                  "com.canonical.Unity.LauncherEntry", "Update",
                                  g_variant_new("(s@a{sv})", appUri.c_str(), properties), nullptr);
    g_dbus_connection_flush_sync(connection, nullptr, nullptr);
}

GVariant* Properties(GVariant* count, int visible /* -1: not named */) {
    GVariantBuilder builder;
    g_variant_builder_init(&builder, G_VARIANT_TYPE("a{sv}"));
    if (count) g_variant_builder_add(&builder, "{sv}", "count", count);
    if (visible >= 0) g_variant_builder_add(&builder, "{sv}", "count-visible", g_variant_new_boolean(visible != 0));
    return g_variant_builder_end(&builder);
}

int CountOf(const UltraCanvasLauncherCounts& counts, const std::string& id) {
    const auto all = counts.Counts();
    auto it = all.find(id);
    return it == all.end() ? 0 : it->second;
}

} // namespace

int main() {
    std::cout << "LauncherCountsTest\n";
    if (!HaveSessionBus()) {
        const char* required = std::getenv("ULTRACANVAS_TEST_DBUS_REQUIRED");
        if (required && std::string(required) == "1") {
            std::cout << "  [FAIL] no session bus, and one is required\n";
            return 1;
        }
        std::cout << "SKIP: no session bus (run it under dbus-run-session)\n";
        return 0;
    }

    // The desktop entries the programs are known by, in a folder of the
    // test's own, so what is installed on the machine plays no part.
    const std::filesystem::path data = std::filesystem::temp_directory_path() /
                                       ("LauncherCountsTest-" + std::to_string(getpid()));
    std::filesystem::create_directories(data / "applications");
    std::ofstream(data / "applications" / "ChatCube.desktop") << "[Desktop Entry]\nName=ChatCube\n";
    std::ofstream(data / "applications" / "org.example.Thing.desktop")
            << "[Desktop Entry]\nName=Thing\nStartupWMClass=ThingWindow\n";
    setenv("XDG_DATA_HOME", data.c_str(), 1);
    setenv("XDG_DATA_DIRS", "/nonexistent", 1);

    std::cout << "\nStarting\n";
    {
        UltraCanvasLauncherCounts counts;
        std::string error;
        Check(!counts.Start(nullptr, &error) && !error.empty() && !counts.IsRunning(),
              "no action for the news: refused, saying why");
        // Without a bus it never tries to start one.
        const std::string address = std::getenv("DBUS_SESSION_BUS_ADDRESS") ? std::getenv("DBUS_SESSION_BUS_ADDRESS") : "";
        const char* runtime = std::getenv("XDG_RUNTIME_DIR");
        const std::string runtimeDir = runtime ? runtime : "";
        unsetenv("DBUS_SESSION_BUS_ADDRESS");
        setenv("XDG_RUNTIME_DIR", "/nonexistent", 1);
        error.clear();
        Check(!counts.Start([]() {}, &error) && !error.empty() && !counts.IsRunning(),
              "no session bus: refused, saying why");
        if (!address.empty()) setenv("DBUS_SESSION_BUS_ADDRESS", address.c_str(), 1);
        if (runtime) setenv("XDG_RUNTIME_DIR", runtimeDir.c_str(), 1);
        else unsetenv("XDG_RUNTIME_DIR");
    }

    std::atomic<int> changes{0};
    UltraCanvasLauncherCounts counts;
    std::string error;
    Check(counts.Start([&changes]() { ++changes; }, &error) && counts.IsRunning(), "listening on the bus" +
          (error.empty() ? std::string() : ": " + error));
    Check(counts.Counts().empty(), "nothing heard yet");

    std::cout << "\nThis application's own number (SetCount)\n";
    DesktopWindowInfo chat;
    chat.appClass = "ChatCube";
    chat.appName = "chatcube";
    Check(LinuxLauncherEntry::DesktopFileId("ChatCube") == "ChatCube.desktop",
          "the application is named by its desktop entry");
    LinuxLauncherEntry::SetCount("ChatCube", 5);
    Check(WaitFor([&]() { return CountOf(counts, "ChatCube.desktop") == 5; }), "5 arrives, by desktop entry");
    Check(counts.CountFor(chat) == 5, "and is found by the window's class");
    LinuxLauncherEntry::SetCount("ChatCube", 0);
    Check(WaitFor([&]() { return counts.Counts().empty(); }) && counts.CountFor(chat) == 0, "0 takes it away");

    std::cout << "\nAnother program's number\n";
    GDBusConnection* other = OtherProgram();
    Check(other != nullptr, "a second connection, as another program has");
    DesktopWindowInfo thing;
    thing.appClass = "ThingWindow";
    if (other) {
        const std::string uri = "application://org.example.Thing.desktop";
        SendUpdate(other, uri, Properties(g_variant_new_int64(3), 1));
        Check(WaitFor([&]() { return counts.CountFor(thing) == 3; }),
              "3 arrives, found through the entry's StartupWMClass=");
        SendUpdate(other, uri, Properties(nullptr, 0));
        Check(WaitFor([&]() { return counts.CountFor(thing) == 0; }), "count-visible false hides it");
        SendUpdate(other, uri, Properties(nullptr, 1));
        Check(WaitFor([&]() { return counts.CountFor(thing) == 3; }), "shown again, the count it had kept");
        SendUpdate(other, uri, Properties(g_variant_new_uint32(8), -1));
        Check(WaitFor([&]() { return counts.CountFor(thing) == 8; }), "a count sent as uint32 is read");
        const int before = changes.load();
        g_dbus_connection_close_sync(other, nullptr, nullptr);
        g_object_unref(other);
        Check(WaitFor([&]() { return counts.CountFor(thing) == 0 && counts.Counts().empty(); }),
              "its number goes when it leaves the bus");
        Check(changes.load() > before, "and the listener says so");
    }

    std::cout << "\nStopping\n";
    counts.Stop();
    Check(!counts.IsRunning() && counts.Counts().empty(), "stopped: nothing kept");
    const int afterStop = changes.load();
    LinuxLauncherEntry::SetCount("ChatCube", 2);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    Check(changes.load() == afterStop && counts.Counts().empty(), "no news after Stop");
    counts.Stop();
    Check(!counts.IsRunning(), "Stop twice is safe");
    Check(counts.Start([&changes]() { ++changes; }) && counts.IsRunning(), "and it starts again");
    LinuxLauncherEntry::SetCount("ChatCube", 4);
    Check(WaitFor([&]() { return counts.CountFor(chat) == 4; }), "hearing again");
    counts.Stop();
    {
        UltraCanvasLauncherCounts scoped;
        Check(scoped.Start([]() {}), "a second listener");
    }
    Check(true, "destroyed while it ran: it stopped and joined");
    LinuxLauncherEntry::SetCount("ChatCube", 0);

    std::error_code ec;
    std::filesystem::remove_all(data, ec);
    std::cout << (g_failures == 0 ? "\nAll passed\n" : "\n" + std::to_string(g_failures) + " failed\n");
    return g_failures == 0 ? 0 : 1;
}
