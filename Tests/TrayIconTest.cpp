// Tests/TrayIconTest.cpp
// UltraCanvasTrayIcon against the framework's own notification area
// (UltraCanvasTrayHost), both in this process, on a session bus of the
// test's own (ctest runs it under dbus-run-session; without a bus it says
// so and passes):
//   - with no notification area, Show fails and says why, IsAvailable too;
//   - shown, the host lists the icon with its program's name, its tooltip,
//     its picture as a PNG and its menu as data - an underscore in a label
//     kept as a character, a check mark, a disabled entry, a separator;
//   - a click reaches onActivate and a chosen entry its onSelect (no
//     application: on the icon's own thread), a disabled entry nothing;
//   - a new tooltip and a new menu reach the host;
//   - Hide takes the icon away, Show brings it back, and a notification area
//     that starts again (a desktop restarting) gets the icon by itself.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasTrayIcon.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtilsUtf8.h"

#include <cairo/cairo.h>

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_checks = 0;
int g_failures = 0;

void Check(bool ok, const std::string& what) {
    ++g_checks;
    if (!ok) ++g_failures;
    std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", what.c_str());
}

template <typename Done>
bool WaitUntil(Done done, int ms) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    for (;;) {
        if (done()) return true;
        if (std::chrono::steady_clock::now() >= until) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

bool FindIcon(const UltraCanvasTrayHost& host, DesktopTrayIcon& found) {
    for (const DesktopTrayIcon& icon : host.ListIcons()) {
        if (icon.appClass == "TrayIconTest") {
            found = icon;
            return true;
        }
    }
    return false;
}

// A 32x32 picture, half transparent blue, as a PNG file.
std::string WritePicture(const std::filesystem::path& folder) {
    std::filesystem::create_directories(folder);
    const std::filesystem::path file = folder / "tray-icon.png";
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 32, 32);
    cairo_t* cr = cairo_create(surface);
    cairo_set_source_rgba(cr, 0.0, 0.2, 0.8, 0.5);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, PathToUtf8(file).c_str());
    cairo_surface_destroy(surface);
    return PathToUtf8(file);
}

} // namespace

int main() {
    std::printf("UltraCanvasTrayIcon against UltraCanvasTrayHost\n");
    if (GetEnvUtf8("DBUS_SESSION_BUS_ADDRESS").empty()) {
        std::printf("  (no DBUS_SESSION_BUS_ADDRESS: run under dbus-run-session; skipped)\n");
        return 0;
    }
    const std::filesystem::path folder = std::filesystem::temp_directory_path() /
                                         ("TrayIconTest-" + std::to_string(std::chrono::steady_clock::now()
                                                                               .time_since_epoch()
                                                                               .count()));
    const std::string picture = WritePicture(folder);

    std::printf("\n--- No notification area ---\n");
    std::string why;
    Check(!UltraCanvasTrayIcon::IsAvailable(&why) && why.find("StatusNotifierWatcher") != std::string::npos,
          "IsAvailable says no, and why: " + why);
    {
        UltraCanvasTrayIcon early;
        why.clear();
        Check(!early.Show("TrayIconTest", picture, "Tray test", &why) &&
              why.find("No notification area") != std::string::npos,
          "Show fails and says why: " + why);
        Check(!early.IsShown(), "and the icon is not shown");
    }

    std::printf("\n--- Shown ---\n");
    auto host = std::make_unique<UltraCanvasTrayHost>();
    why.clear();
    Check(host->Start([]() {}, &why), "the notification area starts " + why);
    Check(UltraCanvasTrayIcon::IsAvailable(&why), "IsAvailable says yes " + why);

    std::atomic<int> activated{0};
    std::atomic<int> opened{0};
    std::atomic<int> recording{0};
    std::atomic<int> disabled{0};
    UltraCanvasTrayIcon tray;
    tray.onActivate = [&activated]() { ++activated; };
    tray.SetMenu({TrayMenuEntry::Item("Open_now", [&opened]() { ++opened; }), TrayMenuEntry::Separator(),
                  TrayMenuEntry::Check("Recording", true, [&recording]() { ++recording; }),
                  TrayMenuEntry::Item("Not now", [&disabled]() { ++disabled; }, false)});
    why.clear();
    Check(tray.Show("TrayIconTest", picture, "Tray test", &why), "Show succeeds " + why);
    Check(tray.IsShown(), "IsShown");

    DesktopTrayIcon icon;
    Check(WaitUntil([&]() { return FindIcon(*host, icon); }, 5000), "the host lists it");
    Check(icon.tooltip == "Tray test", "with its tooltip: " + icon.tooltip);
    Check(!icon.iconFile.empty() && std::filesystem::exists(PathFromUtf8(icon.iconFile)),
          "its picture became a PNG file: " + icon.iconFile);
    {
        // Half transparent blue, unpremultiplied on the way and premultiplied
        // again by cairo: alpha about 128, blue about 204 once divided out.
        cairo_surface_t* png = cairo_image_surface_create_from_png(icon.iconFile.c_str());
        bool colourKept = false;
        std::string seen = "unreadable";
        if (cairo_surface_status(png) == CAIRO_STATUS_SUCCESS && cairo_image_surface_get_width(png) > 4) {
            cairo_surface_flush(png);
            const unsigned char* row = cairo_image_surface_get_data(png) + 4 * cairo_image_surface_get_stride(png);
            uint32_t pixel = 0;
            std::memcpy(&pixel, row + 4 * 4, sizeof(pixel));
            const int alpha = static_cast<int>(pixel >> 24);
            const int blue = alpha ? static_cast<int>(pixel & 0xff) * 255 / alpha : 0;
            colourKept = std::abs(alpha - 128) <= 3 && std::abs(blue - 204) <= 8;
            seen = "alpha " + std::to_string(alpha) + ", blue " + std::to_string(blue);
        }
        cairo_surface_destroy(png);
        Check(colourKept, "in its colours (" + seen + ")");
    }
    Check(WaitUntil([&]() { return FindIcon(*host, icon) && icon.menu.size() == 4; }, 5000),
          "its menu is handed over (" + std::to_string(icon.menu.size()) + " entries)");
    if (icon.menu.size() == 4) {
        Check(icon.menu[0].label == "Open_now" && icon.menu[0].enabled && !icon.menu[0].checkable,
              "entry 1 keeps its underscore: \"" + icon.menu[0].label + "\"");
        Check(icon.menu[1].separator, "entry 2 is a separator");
        Check(icon.menu[2].label == "Recording" && icon.menu[2].checkable && icon.menu[2].checked,
              "entry 3 is a check mark, on");
        Check(icon.menu[3].label == "Not now" && !icon.menu[3].enabled, "entry 4 is disabled");
    }

    std::printf("\n--- Clicks and choices ---\n");
    Check(host->Click(icon.id, TrayClick::Left), "a left click is handed over");
    Check(WaitUntil([&]() { return activated.load() == 1; }, 3000), "and reaches onActivate");
    if (icon.menu.size() == 4) {
        Check(host->ActivateMenuItem(icon.id, icon.menu[0].id), "entry 1 is chosen");
        Check(WaitUntil([&]() { return opened.load() == 1; }, 3000), "and its onSelect runs");
        Check(host->ActivateMenuItem(icon.id, icon.menu[2].id), "entry 3 is chosen");
        Check(WaitUntil([&]() { return recording.load() == 1; }, 3000), "and its onSelect runs");
        host->ActivateMenuItem(icon.id, icon.menu[3].id);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        Check(disabled.load() == 0, "a disabled entry runs nothing");
    }

    std::printf("\n--- Changes ---\n");
    tray.SetTooltip("Tray test: paused");
    Check(WaitUntil([&]() { return FindIcon(*host, icon) && icon.tooltip == "Tray test: paused"; }, 5000),
          "a new tooltip reaches the host: " + icon.tooltip);
    tray.SetMenu({TrayMenuEntry::Check("Recording", false, [&recording]() { recording += 10; }),
                  TrayMenuEntry::Item("Quit", []() {})});
    Check(WaitUntil([&]() {
              return FindIcon(*host, icon) && icon.menu.size() == 2 && icon.menu[0].checkable && !icon.menu[0].checked;
          }, 5000),
          "a new menu reaches the host (" + std::to_string(icon.menu.size()) + " entries)");
    if (icon.menu.size() == 2) {
        host->ActivateMenuItem(icon.id, icon.menu[0].id);
        Check(WaitUntil([&]() { return recording.load() == 11; }, 3000), "and its entries run their new callbacks");
    }

    std::printf("\n--- Hidden, shown again ---\n");
    tray.Hide();
    Check(!tray.IsShown(), "Hide: IsShown is false");
    Check(WaitUntil([&]() { return !FindIcon(*host, icon); }, 5000), "and the host drops the icon");
    Check(tray.Show("TrayIconTest", picture, "Tray test", &why), "Show again " + why);
    Check(WaitUntil([&]() { return FindIcon(*host, icon); }, 5000), "and the host lists it again");

    std::printf("\n--- The notification area starts again ---\n");
    host->Stop();
    host = std::make_unique<UltraCanvasTrayHost>();
    why.clear();
    Check(host->Start([]() {}, &why), "a new notification area starts " + why);
    Check(WaitUntil([&]() { return FindIcon(*host, icon); }, 5000), "and lists the icon without being asked");
    Check(icon.tooltip == "Tray test", "with its tooltip: " + icon.tooltip);

    std::printf("\n--- Destroyed ---\n");
    {
        UltraCanvasTrayIcon shortLived;
        shortLived.Show("TrayIconTest2", picture, "Short", &why);
        Check(WaitUntil([&]() {
                  for (const DesktopTrayIcon& any : host->ListIcons()) {
                      if (any.appClass == "TrayIconTest2") return true;
                  }
                  return false;
              }, 5000),
              "a second icon is listed beside the first");
    }
    Check(WaitUntil([&]() {
              for (const DesktopTrayIcon& any : host->ListIcons()) {
                  if (any.appClass == "TrayIconTest2") return false;
              }
              return true;
          }, 5000),
          "its destructor takes it away");
    Check(FindIcon(*host, icon), "the first stays");

    tray.Hide();
    host->Stop();
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    std::printf("\nResults: %d/%d passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
