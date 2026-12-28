// Apps/UltraPress/ui/UltraPressSettings.h
// The program's own settings, in one file: <settings folder>/UltraPress/
// settings.json - the look (light or dark), the site folders opened last
// (the last first, eight at most) and the editor window's size. The place
// for the next preference too. The file is the framework's
// UltraCanvasAppSettings (every application keeps its preferences there,
// the same way); this struct is UltraPress's typed view of it. UltraPress
// 0.8.0 to 0.8.2 kept the look in a file beside it (`look`); a folder that
// has that and no settings.json is read from it once, and it goes when the
// settings are first written.
// Version: 0.9.0 - the look is system, light or dark; system follows the desktop
// Version: 0.8.7 - NormalPath, the list's spelling of a folder, public for the tests
// Version: 0.8.5 - over the framework's UltraCanvasAppSettings
// Version: 0.8.4
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>
#include <vector>

namespace UltraPress {

struct UltraPressSettings {
    // The look as 0.9 kept it here: "light" or "dark" once chosen in the
    // editor. Since 0.10 the look is the application's own (SetAppLook,
    // Appearance.UltraPress.conf); ui/main.cpp takes a value found here over
    // once and leaves "system".
    std::string look = "system";
    bool DarkFor(bool hostDark) const { return look == "dark" || (look == "system" && hostDark); }
    std::vector<std::string> recentSites;   // last opened first
    int windowWidth = 0;                    // 0: the program's default
    int windowHeight = 0;

    // <settings folder>/UltraPress; empty without a home.
    static std::string Directory();
    // The settings in `dir`, the defaults where the file says nothing or
    // there is none (the 0.8 files adopted then).
    static UltraPressSettings Load(const std::string& dir);
    // Writes settings.json in `dir` (made first); false when it cannot be.
    bool Save(const std::string& dir) const;

    // Puts `siteDir` first in the recent list (once, its spelling
    // normalised), keeps the eight newest; drops it.
    void RememberSite(const std::string& siteDir);
    void ForgetSite(const std::string& siteDir);
    // One spelling per folder, the one the list keeps: lexically normal,
    // with the platform's separators and no trailing one ("./site" and
    // "site/" are the same entry; "\sites\one" on Windows).
    static std::string NormalPath(const std::string& dir);
};

} // namespace UltraPress
