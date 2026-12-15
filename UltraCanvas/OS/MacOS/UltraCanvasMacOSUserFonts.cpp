// OS/MacOS/UltraCanvasMacOSUserFonts.cpp
// UltraCanvasUserFonts on macOS: the user's font folder, ~/Library/Fonts,
// which the system's font service (fontd) watches - a file put there is a
// font of every program the user runs, and one taken away is gone from them,
// as with a font dragged in or out in the Finder. Nothing needs registering,
// so Activate and Deactivate have nothing to do.
// Not available in an App Sandbox, whose home folder is the container's.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework
#include "UltraCanvasUserFonts.h"
#include "UltraCanvasPathUtf8.h"

#include <filesystem>

namespace UltraCanvas {

namespace UserFontBackend {

    bool Available() {
        if (!GetEnvUtf8("APP_SANDBOX_CONTAINER_ID").empty()) return false;
        const std::string home = GetEnvUtf8("HOME");
        return !home.empty() && home.front() == '/';
    }

    std::string Directory() {
        const std::string home = GetEnvUtf8("HOME");
        if (home.empty() || home.front() != '/') return {};
        return PathToUtf8(PathFromUtf8(home) / "Library" / "Fonts");
    }

    bool Activate(const std::string& installedPath, const FontFileInfo& info, std::string& error) {
        (void)installedPath;
        (void)info;
        error.clear();
        return true;
    }

    bool Deactivate(const std::string& installedPath, std::string& error) {
        (void)installedPath;
        error.clear();
        return true;
    }

    void AfterRemoval(const std::string& installedPath) {
        (void)installedPath;
    }

} // namespace UserFontBackend

} // namespace UltraCanvas
