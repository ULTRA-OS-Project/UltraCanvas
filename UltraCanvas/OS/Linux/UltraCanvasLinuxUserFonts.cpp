// OS/Linux/UltraCanvasLinuxUserFonts.cpp
// UltraCanvasUserFonts on Linux and the BSDs: the user's font folder,
// $XDG_DATA_HOME/fonts (~/.local/share/fonts), which fontconfig's standard
// configuration (conf.d/50-user.conf) reads for every program the user runs.
// Nothing needs registering: a font is installed by being in the folder.
// What is done here is to rebuild the folder's fontconfig cache, so a
// program started next finds the font from the cache rather than rescanning
// the folder itself, and one already running finds it at its next
// up-to-date check.
// Version: 1.0.1 - the fontconfig configuration passed explicitly (fontconfig 2.13 crashed on null)
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework
#include "UltraCanvasUserFonts.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasPathUtf8.h"

#include <filesystem>
#include <system_error>

#include <fontconfig/fontconfig.h>

namespace fs = std::filesystem;

namespace UltraCanvas {

namespace {

// A Flatpak's or a Snap's XDG_DATA_HOME is a folder of its own, which the
// user's other programs never read.
bool Sandboxed() {
    if (!GetEnvUtf8("FLATPAK_ID").empty() || !GetEnvUtf8("SNAP_NAME").empty()) return true;
    std::error_code ec;
    return fs::exists("/.flatpak-info", ec);
}

fs::path UserDataDir() {
    const std::string dir = GetEnvUtf8("XDG_DATA_HOME");
    if (!dir.empty() && dir.front() == '/') return PathFromUtf8(dir);
    const std::string home = GetEnvUtf8("HOME");
    if (home.empty() || home.front() != '/') return {};
    return PathFromUtf8(home) / ".local" / "share";
}

// The cache of the folder the file is in, built again from what the folder
// holds now: FcDirCacheRead with `force` scans the folder and writes its
// cache whether or not there was one (FcDirCacheRescan only refreshes a
// cache that exists, and a new font folder has none). A failure costs only
// speed: fontconfig scans a folder whose cache is missing or stale itself.
void RescanFolderOf(const std::string& fontPath) {
    const std::string folder = PathToUtf8(PathFromUtf8(fontPath).parent_path());
    if (folder.empty()) return;
    // The configuration named, never null: fontconfig before 2.14 reads the
    // cache folders straight off the pointer when it writes the cache
    // (FcConfigGetCacheDirs), and a null one crashed on Ubuntu 22.04's 2.13.
    FcConfig* config = FcConfigGetCurrent();
    if (!config) return;
    FcCache* cache = FcDirCacheRead(reinterpret_cast<const FcChar8*>(folder.c_str()), FcTrue, config);
    if (cache) {
        FcDirCacheUnload(cache);
    } else {
        debugOutput << "UltraCanvas: the fontconfig cache of " << folder
                    << " could not be rebuilt" << std::endl;
    }
}

} // namespace

namespace UserFontBackend {

    bool Available() {
        return !Sandboxed() && !UserDataDir().empty();
    }

    std::string Directory() {
        const fs::path data = UserDataDir();
        if (data.empty()) return {};
        return PathToUtf8(data / "fonts");
    }

    bool Activate(const std::string& installedPath, const FontFileInfo& info, std::string& error) {
        (void)info;
        error.clear();
        RescanFolderOf(installedPath);
        return true;
    }

    bool Deactivate(const std::string& installedPath, std::string& error) {
        // Nothing holds the file: a font is installed by being in the folder.
        (void)installedPath;
        error.clear();
        return true;
    }

    void AfterRemoval(const std::string& installedPath) {
        RescanFolderOf(installedPath);
    }

} // namespace UserFontBackend

} // namespace UltraCanvas
