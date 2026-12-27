// Apps/UltraFiler/UltraFilerPrompt.cpp
// Launches the operating system's command line program for
// "Extras > Open prompt". The started process is detached from UltraFiler
// (its own session on POSIX, ShellExecuteEx on Windows) so closing the file
// manager never takes the terminal down with it, and it starts in the folder
// the active tab is showing.
// On iOS an app cannot start another program: there is no prompt to
// find, and Launch says so.
// Version: 1.1.1 - the messages go through Tr (UltraLocalisation)
// Version: 1.1.0 - iOS: no prompt; Launch reports that an iOS app starts no
//                  other program (the macOS branches are macOS only)
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraFilerPrompt.h"

#include "UltraCanvasUtils.h"   // Utf8ToWide, LaunchDetachedProcess
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>
#include "UltraCanvasPathUtf8.h"

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#include <shellapi.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace UltraCanvas {
namespace UltraFilerPrompt {

namespace {

#if !defined(_WIN32) && !defined(_WIN64)

    // Is `command` runnable? A path (anything containing a separator) is
    // checked directly, a bare command name is looked up along $PATH the way
    // execvp would.
    bool IsExecutable(const std::string& command) {
        if (command.empty()) return false;
        if (command.find('/') != std::string::npos)
            return ::access(command.c_str(), X_OK) == 0;

        const char* pathEnv = std::getenv("PATH");
        if (!pathEnv) return false;
        const std::string path(pathEnv);
        size_t start = 0;
        while (start <= path.size()) {
            const size_t colon = path.find(':', start);
            const std::string dir = path.substr(
                    start, colon == std::string::npos ? std::string::npos : colon - start);
            if (!dir.empty() && ::access((dir + "/" + command).c_str(), X_OK) == 0)
                return true;
            if (colon == std::string::npos) break;
            start = colon + 1;
        }
        return false;
    }

#endif  // !_WIN32

#if defined(__APPLE__) && !defined(ULTRACANVAS_IOS)
    bool IsAppBundle(const std::string& path) {
        return path.size() >= 4 &&
               path.compare(path.size() - 4, 4, ".app") == 0;
    }
#endif

    bool DirectoryExists(const std::string& path) {
        std::error_code ec;
        return !path.empty() && fs::is_directory(UltraCanvas::PathFromUtf8(path), ec) && !ec;
    }

#ifndef ULTRACANVAS_IOS
    // Where the program is chosen, by the names the settings window shows:
    // "Settings > Extras > Open prompt".
    std::string SettingsPagePath() {
        return Tr("Settings") + " > " + Tr("Extras") + " > " + Tr("Open prompt");
    }

    std::string CheckPathHint() {
        return TrF("Check the path in {0}.", SettingsPagePath());
    }
#endif

} // namespace

// ===== PLATFORM DEFAULT =====

std::string DetectSystemPrompt() {
#if defined(_WIN32) || defined(_WIN64)
    // The Windows command processor; %COMSPEC% points at it on every install.
    const char* comspec = std::getenv("COMSPEC");
    return comspec ? std::string(comspec) : std::string("cmd.exe");
#elif defined(ULTRACANVAS_IOS)
    // No terminal, and no way to start one.
    return {};
#elif defined(__APPLE__)
    static const char* const kTerminals[] = {
            "/System/Applications/Utilities/Terminal.app",
            "/Applications/Utilities/Terminal.app",
    };
    for (const char* t : kTerminals)
        if (DirectoryExists(t)) return t;
    return {};
#else
    // Honour the user's preference first, then the Debian alternative, then
    // the terminals shipped by the common desktops.
    if (const char* preferred = std::getenv("TERMINAL"))
        if (IsExecutable(preferred)) return preferred;

    static const char* const kTerminals[] = {
            "x-terminal-emulator", "gnome-terminal", "konsole", "xfce4-terminal",
            "mate-terminal", "lxterminal", "tilix", "terminator", "kitty",
            "alacritty", "wezterm", "foot", "urxvt", "xterm",
    };
    for (const char* t : kTerminals)
        if (IsExecutable(t)) return t;
    return {};
#endif
}

// ===== LAUNCH =====

bool Launch(const std::string& application, const std::string& workingDirectory,
            std::string& outError) {
    outError.clear();
#ifdef ULTRACANVAS_IOS
    // iOS starts no program on an app's behalf (no fork/exec in the sandbox,
    // no Terminal), whatever the settings name.
    (void)application;
    (void)workingDirectory;
    outError = Tr("An iOS app cannot start a command line program.");
    return false;
#else

    std::string app = application;
    const bool configured = !app.empty();
    if (app.empty()) app = DetectSystemPrompt();
    if (app.empty()) {
        outError = Tr("No command line program was found on this system.") + "\n" +
                   TrF("Set one in {0}.", SettingsPagePath());
        return false;
    }

    const std::string dir = DirectoryExists(workingDirectory) ? workingDirectory
                                                              : std::string();

#if defined(_WIN32) || defined(_WIN64)
    const std::wstring fileW = Utf8ToWide(app);
    const std::wstring dirW  = Utf8ToWide(dir);

    SHELLEXECUTEINFOW info = {};
    info.cbSize      = sizeof(info);
    info.fMask       = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    info.lpVerb      = L"open";
    info.lpFile      = fileW.c_str();
    info.lpDirectory = dirW.empty() ? nullptr : dirW.c_str();
    info.nShow       = SW_SHOWNORMAL;
    if (ShellExecuteExW(&info)) return true;

    outError = TrF("Could not start \"{0}\".", app);
    if (configured) outError += "\n" + CheckPathHint();
    return false;
#else
    std::vector<std::string> argv;
#if defined(__APPLE__) && !defined(ULTRACANVAS_IOS)
    if (IsAppBundle(app)) {
        // `open -a <bundle> <folder>` hands the folder to the application,
        // which is how Terminal.app is told where to start.
        if (!DirectoryExists(app)) {
            outError = TrF("The application \"{0}\" was not found.", app);
            if (configured) outError += "\n" + CheckPathHint();
            return false;
        }
        argv = {"open", "-a", app};
        if (!dir.empty()) argv.push_back(dir);
        return LaunchDetachedProcess(argv, dir, outError);
    }
#endif
    if (!IsExecutable(app)) {
        outError = TrF("The application \"{0}\" was not found or is not executable.", app);
        if (configured) outError += "\n" + CheckPathHint();
        return false;
    }
    argv = {app};
    return LaunchDetachedProcess(argv, dir, outError);
#endif
#endif  // !ULTRACANVAS_IOS
}

// ===== FILE DIALOG HELPERS =====

ApplicationFilter GetApplicationFilter() {
#if defined(_WIN32) || defined(_WIN64)
    return {Tr("Applications"), {"exe", "com", "bat", "cmd"}};
#elif defined(__APPLE__) && !defined(ULTRACANVAS_IOS)
    return {Tr("Applications"), {"app"}};
#else
    // Linux executables carry no extension - everything has to stay visible.
    return {Tr("Applications"), {"*"}};
#endif
}

std::string GetApplicationsDirectory() {
#if defined(_WIN32) || defined(_WIN64)
    // UTF-8, like the dialog's other folders (GetEnvUtf8 asks Windows for
    // the UTF-16 value; getenv would answer in the ANSI code page).
    const std::string systemRoot = GetEnvUtf8("SystemRoot");
    const std::string system32 =
            systemRoot.empty() ? std::string() : systemRoot + "\\System32";
    return DirectoryExists(system32) ? system32 : std::string();
#elif defined(ULTRACANVAS_IOS)
    // An app sees only its own container.
    return {};
#elif defined(__APPLE__)
    if (DirectoryExists("/Applications/Utilities")) return "/Applications/Utilities";
    return DirectoryExists("/Applications") ? "/Applications" : std::string();
#else
    return DirectoryExists("/usr/bin") ? "/usr/bin" : std::string();
#endif
}

} // namespace UltraFilerPrompt
} // namespace UltraCanvas
