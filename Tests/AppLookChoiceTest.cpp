// Tests/AppLookChoiceTest.cpp
// An application's own look: SetAppLook over the host, and the controls for it.
//
// The theme followed the desktop and nothing let one application differ.
// UltraCanvasApplication::SetAppLook keeps "light" or "dark" for this
// application alone (Appearance.<App>.conf) and applies it over the host, so
// the theme policy and the host appearance handlers follow at once; the
// controls of UltraCanvasAppLookChoice.h - the dropdown, the segmented
// control, the menu's radio items - show the look in force, make the choice
// and follow one made elsewhere.
//
// The settings folder is the test's own (XDG_CONFIG_HOME in a temporary
// folder), so nothing of the person running it is read or written.
// Runs headless under Xvfb; skips when there is no display.
// Version: 1.0.0
// Last Modified: 2026-12-11
// Author: UltraCanvas Framework

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasAppearanceSettings.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraCanvasTheme.h"
#include "DisplayRequired.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <system_error>

using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

int main() {
#if defined(_WIN32)
    std::cerr << "SKIP: whole suite (the settings folder is redirected through XDG_CONFIG_HOME)" << std::endl;
    return 0;
#else
    const char* display = std::getenv("DISPLAY");
    if (!display || !*display) SKIP_ALL("there is no DISPLAY");

    // A settings folder of the test's own, and no override for the run.
    std::error_code ec;
    const std::filesystem::path root = std::filesystem::temp_directory_path(ec) / "ultracanvas-applookchoice-test";
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    setenv("XDG_CONFIG_HOME", root.c_str(), 1);
    unsetenv("ULTRACANVAS_HOST_APPEARANCE");

    const std::string appName = "AppLookChoiceTest";
    UltraCanvasApplication app;
    if (!app.Initialize(appName)) SKIP_ALL("the application did not start");
    const std::filesystem::path file = AppearanceSettings::FilePathFor(appName);
    const bool hostDark = app.GetHostAppearance().dark;   // what the desktop says, before any choice

    std::cerr << "\n-- the setting --" << std::endl;
    TEST("a new application follows the system", app.GetAppLook() == "system" && CurrentAppLook() == "system");
    TEST("and has no file", !file.empty() && !std::filesystem::exists(file, ec));

    auto dropdown = CreateAppLookDropdown("look-dropdown");
    auto segments = CreateAppLookSegments("look-segments");
    TEST("the dropdown offers System, Light and Dark, System selected",
         dropdown->GetItemCount() == 3 && dropdown->GetSelectedIndex() == 0);
    TEST("the segmented control shows System", segments->GetSelectedIndex() == 0);

    int heard = 0;
    app.AddHostAppearanceHandler([&heard](const HostAppearance&) { ++heard; });

    // The look opposite to the desktop's, so the choice is what changes it.
    const std::string other = hostDark ? "light" : "dark";
    const int otherIndex = hostDark ? 1 : 2;
    std::string why;
    TEST("SetAppLook saves", app.SetAppLook(other, &why) && why.empty());
    TEST("the file is written", std::filesystem::exists(file, ec) && AppearanceSettings::LoadFor(appName).look == other);
    TEST("GetAppLook answers the choice", app.GetAppLook() == other);
    TEST("the host carries it, marked +app",
         app.GetHostAppearance().dark == !hostDark && app.GetHostAppearance().source.find("+app") != std::string::npos);
    TEST("the theme followed at once", UltraCanvasTheme::Current().dark == !hostDark);
    TEST("the host appearance handlers heard it", heard == 1);
    TEST("the dropdown and the segmented control show the choice",
         dropdown->GetSelectedIndex() == otherIndex && segments->GetSelectedIndex() == otherIndex);
    TEST("the desktop's own file knows nothing of it", AppearanceSettings::Load().IsSystem());

    std::cerr << "\n-- a choice made in a control --" << std::endl;
    const std::string same = hostDark ? "dark" : "light";
    const int sameIndex = hostDark ? 2 : 1;
    dropdown->SetSelectedIndex(sameIndex, /*runNotifications=*/true);
    TEST("the dropdown's selection is the application's look", app.GetAppLook() == same);
    TEST("the theme is the desktop's look again, by choice", UltraCanvasTheme::Current().dark == hostDark);
    TEST("the segmented control followed the dropdown", segments->GetSelectedIndex() == sameIndex);

    std::vector<MenuItemData> items = AppLookMenuItems();
    TEST("the menu has three radio items, the look in force checked",
         items.size() == 3 && !items[0].checked && items[static_cast<size_t>(sameIndex)].checked
         && !items[static_cast<size_t>(otherIndex)].checked);
    if (items.size() == 3 && items[0].onClick) items[0].onClick();   // System
    TEST("System from the menu: the look is the system's", app.GetAppLook() == "system");
    TEST("and the file is gone", !std::filesystem::exists(file, ec));
    TEST("the host is unmarked again", app.GetHostAppearance().source.find("+app") == std::string::npos);
    TEST("both controls are back on System", dropdown->GetSelectedIndex() == 0 && segments->GetSelectedIndex() == 0);

    std::cerr << "\n-- a choice made elsewhere, and what is refused --" << std::endl;
    // A second instance of the application writes the file; this one reads
    // the host again (the settings watcher does that on a change).
    AppearanceSettings elsewhere;
    elsewhere.look = other;
    TEST("another instance saves its choice", elsewhere.SaveFor(appName));
    app.RefreshHostAppearance();
    TEST("this one takes it", app.GetAppLook() == other && UltraCanvasTheme::Current().dark == !hostDark
         && dropdown->GetSelectedIndex() == otherIndex);
    TEST("a look that is none of the three is refused, with a reason",
         !app.SetAppLook("blue", &why) && !why.empty() && app.GetAppLook() == other);
    TEST("back to System", app.SetAppLook("system") && app.GetAppLook() == "system");

    std::cerr << "\n-- the other forms --" << std::endl;
    TEST("the settings page and the row are built", MakeAppLookPage("look-page") != nullptr && MakeAppLookRow("look-row") != nullptr);
    TEST("the words are there", !AppLookCaption().empty() && !AppLookLabel("dark").empty() && !AppLookNote().empty()
         && AppLookNames().size() == 3);

    dropdown.reset();
    segments.reset();
    std::filesystem::remove_all(root, ec);
    std::cerr << "\n" << (testCount - failCount) << " of " << testCount << " checks passed" << std::endl;
    return failCount ? 1 : 0;
#endif
}
