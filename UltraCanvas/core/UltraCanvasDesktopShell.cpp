// core/UltraCanvasDesktopShell.cpp
// The platform-neutral half of UltraCanvasDesktopShell: the application list
// from desktop entries (or from the platform, where it keeps its own - the
// Start menu on Windows), the launcher, the notices, the screenshot path, the
// network / USB / Bluetooth part of the device activity (read from
// UltraCanvasHardwareInfo), the monitor's thread - and the fallback backend
// for platforms that have none. The window system itself is in
// OS/<Platform>/UltraCanvas*DesktopShell.cpp.
// Version: 1.23.0 - CaptureScreenArea with the mouse pointer (DrawPointerImage, CanCapturePointer);
//                  the microphones' and the cameras' switches
// Version: 1.22.0 - DescribeAudioOutput: a headset or a loudspeaker, by Bluetooth or not
// Version: 1.21.1 - the applications: names are in the order of the interface's language, accents with their letter
// Version: 1.21.0 - MonitorSizeFromEdid, SetMonitorSize, DesktopScreenInfo::DiagonalInches and Dpi: how
//                  large a monitor is
// Version: 1.20.0 - MonitorModelFromEdid, MonitorModelFromMakeAndModel, IsBuiltInConnection: what
//                  the backends name a monitor by
// Version: 1.19.1 - the network's totals count each byte once (a VPN's went through its network card)
// Version: 1.19.0 - a notice's kind ("kind": "own" / "total-of-others" in its file)
// Version: 1.18.0 - UltraCanvasLauncherCounts: the fallback where programs publish no numbers
// Version: 1.17.1 - a file's change time as a long long in the icon cache key: std::to_string
//                   was ambiguous with Windows' file clock
// Version: 1.17.0 - LaunchApplication with DesktopLaunchOptions (as administrator, a Windows
//                  compatibility mode); ApplicationEntryFromFile
// Version: 1.16.0 - macOS takes its displays and the mouse pointer from
//                  OS/MacOS/UltraCanvasMacOSScreens.cpp (ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS)
// Version: 1.15.0 - KillProcess by process id; FindApplicationIcon
// Version: 1.14.0 - GetPointerPosition
// Version: 1.14.0 - GetSystemDesktopSwitchUnavailableReason(how)
// Version: 1.13.0 - CanCaptureScreen; macOS takes its screen capture from
//                  OS/MacOS/UltraCanvasMacOSScreenCapture.mm (ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE)
// Version: 1.12.0 - OpenDisplaySettings, CanOpenDisplaySettings
// Version: 1.11.0 - CaptureWindowImage (scaled down here); MatchApplication
//                  matches Windows' AppUserModelID first
// Version: 1.10.0 - CaptureScreenArea, DefaultRecordingPath
// Version: 1.9.0 - GetWindowBounds, MoveWindow, BringWindowOnScreen,
//                  KillWindowProcess; CloseWindow brings the window to the
//                  front (and onto a screen) before asking it to close
// Version: 1.8.0 - CloseWindow shows a minimized window first, so a question
//                  it asks before closing is seen
// Version: 1.7.0 - FindProgram finds a sibling application's bundle on macOS
// Version: 1.6.0 - LockSession, the loudspeaker's volume, ActivateMenuItem
// Version: 1.5.0 - GetSystemDesktopSwitchUnavailableReason
// Version: 1.4.0 - Microsoft Store applications launch (appUserModelId), ListScreens
// Version: 1.3.0 - DesktopReplacement::Instead, the tray host's thread, EndSession
// Version: 1.2.0 - the platform's own application list; shortcut entries launch
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasDesktopShellBackend.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDesktopEntry.h"   // FindDesktopIconFile
#include "UltraCanvasDiskCache.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasNativeFileIcons.h"
#include "UltraCanvasShellLink.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasHardwareInfo.h"
#include "UltraCanvasHostedApps.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cairo.h>

#include <cstdio>
#include <functional>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <future>
#include <map>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace UltraCanvas {

namespace {

    // UTF-8, like every path here - on Windows from the wide environment,
    // where getenv would answer in the ANSI code page.
    std::string EnvString(const char* name) {
        return GetEnvUtf8(name);
    }

    std::vector<std::string> SplitPathList(const std::string& list, char separator) {
        std::vector<std::string> parts;
        std::string current;
        for (char c : list) {
            if (c == separator) {
                if (!current.empty()) parts.push_back(current);
                current.clear();
            } else {
                current += c;
            }
        }
        if (!current.empty()) parts.push_back(current);
        return parts;
    }

    std::string HomeDirectory() {
        std::string home = EnvString("HOME");
        if (home.empty()) home = EnvString("USERPROFILE");
        return home;
    }

    // The applications directories, the user's first so that a user's own
    // entry with the same file name overrides the system's.
    std::vector<fs::path> ApplicationDirectories() {
        std::vector<fs::path> dirs;
        std::string dataHome = EnvString("XDG_DATA_HOME");
        const std::string home = HomeDirectory();
        if (dataHome.empty() && !home.empty()) dataHome = home + "/.local/share";
        if (!dataHome.empty()) dirs.push_back(PathFromUtf8(dataHome) / "applications");
        std::string dataDirs = EnvString("XDG_DATA_DIRS");
        if (dataDirs.empty()) dataDirs = "/usr/local/share:/usr/share";
        for (const std::string& dir : SplitPathList(dataDirs, ':'))
            dirs.push_back(PathFromUtf8(dir) / "applications");
        return dirs;
    }

    // The desktop-file id of an entry under `root`: "org.example.App.desktop",
    // subfolders joined with '-' as the specification says.
    std::string DesktopFileId(const fs::path& root, const fs::path& file) {
        std::error_code ec;
        const fs::path relative = fs::relative(file, root, ec);
        if (ec) return PathToUtf8(file.filename());
        std::string id;
        for (const auto& part : relative) {
            if (!id.empty()) id += '-';
            id += PathToUtf8(part);
        }
        return id;
    }

    bool IsExecutableFile(const fs::path& p) {
        std::error_code ec;
        if (!fs::is_regular_file(p, ec)) return false;
        const auto perms = fs::status(p, ec).permissions();
        if (ec) return false;
        return (perms & (fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec))
               != fs::perms::none;
    }

    std::string TimestampForFileName() {
        const std::time_t now = std::time(nullptr);
        std::tm local{};
#if defined(_WIN32)
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        char buffer[64];
        // Dots rather than colons: a colon is not a file-name character on
        // Windows, and this name is what the user sees in a file manager.
        std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H.%M.%S", &local);
        return buffer;
    }

    std::string NoticeFileName(const std::string& application) {
        // The application's name as a file name: letters, digits, '-', '_'
        // and '.'; anything else becomes '_' so that a name can never leave
        // the directory or collide with the JSON suffix.
        std::string name;
        for (unsigned char c : application) {
            const bool keep = std::isalnum(c) || c == '-' || c == '_' || c == '.';
            name += keep ? static_cast<char>(c) : '_';
        }
        if (name.empty() || name == "." || name == "..") name = "_";
        return name + ".json";
    }

    bool ReadNoticeFile(const fs::path& file, DesktopNotice& out) {
        JSONParseResult result;
        JSONValue root = JSON::ParseFile(PathToUtf8(file), &result);
        if (!result.success || !root.IsObject()) return false;
        out.application = root.Get("application").GetString();
        out.count = static_cast<int>(root.Get("count").GetInteger(0));
        out.text = root.Get("text").GetString();
        out.updatedUnixSeconds = root.Get("updated").GetInteger(0);
        out.kind = root.Get("kind").GetString() == "total-of-others" ? DesktopNoticeKind::TotalOfOthers
                                                                     : DesktopNoticeKind::OwnCount;
        if (out.application.empty()) out.application = PathToUtf8(file.stem());
        return true;
    }

    void SortByName(std::vector<UCDesktopEntry>& apps) {
        // The language is read once: the list may be made on a worker, and one
        // chosen meanwhile must not change the order under the sort.
        const std::string language = UltraLocalisation::CurrentLanguage();
        std::sort(apps.begin(), apps.end(), [&language](const UCDesktopEntry& a, const UCDesktopEntry& b) {
            return UltraLocalisation::CompareText(a.name, b.name, language) < 0;
        });
    }

    bool IsTunnelInterface(const NetworkInterfaceInfo& adapter) {
        if (adapter.type == NetworkLinkType::Tunnel) return true;
        static const char* const prefixes[] = {"tun", "tap", "wg", "ppp", "vpn", "tailscale",
                                               "nordlynx", "proton", "ipsec", "utun", "zt"};
        for (const char* prefix : prefixes) {
            if (adapter.name.rfind(prefix, 0) == 0) return true;
        }
        return false;
    }

} // namespace

// ===== BACKEND =====

std::string UltraCanvasDesktopShell::GetBackendName() { return DesktopShellBackend::BackendName(); }
bool UltraCanvasDesktopShell::IsAvailable() { return DesktopShellBackend::IsAvailable(); }

// ===== WINDOWS AND DESKTOPS =====

std::vector<DesktopWindowInfo> UltraCanvasDesktopShell::ListWindows() {
    auto windows = DesktopShellBackend::ListWindows();
    // The icon: the application's own, as the desktop entry system knows it.
    // WM_CLASS is the name a desktop entry's StartupWMClass and Icon carry
    // for the applications this repository ships, and the usual convention
    // elsewhere; a lower-cased class catches "Firefox" -> "firefox".
    std::map<std::string, std::string> resolved;
    for (auto& w : windows) {
        if (!w.iconFile.empty() || w.appClass.empty()) continue;
        auto it = resolved.find(w.appClass);
        if (it == resolved.end()) {
            std::string icon = FindDesktopIconFile(w.appClass, 48);
            if (icon.empty()) {
                std::string lower = w.appClass;
                std::transform(lower.begin(), lower.end(), lower.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (lower != w.appClass) icon = FindDesktopIconFile(lower, 48);
            }
            if (icon.empty() && !w.appName.empty() && w.appName != w.appClass) {
                icon = FindDesktopIconFile(w.appName, 48);
            }
            it = resolved.emplace(w.appClass, icon).first;
        }
        w.iconFile = it->second;
    }
    return windows;
}

uint64_t UltraCanvasDesktopShell::GetActiveWindow() { return DesktopShellBackend::GetActiveWindow(); }
bool UltraCanvasDesktopShell::ActivateWindow(uint64_t id) { return DesktopShellBackend::ActivateWindow(id); }
bool UltraCanvasDesktopShell::MinimizeWindow(uint64_t id) { return DesktopShellBackend::MinimizeWindow(id); }
bool UltraCanvasDesktopShell::CloseWindow(uint64_t id) {
    // A program may ask before it closes ("Save the changes?"), in a window
    // of its own beside the one closed. Behind other windows, minimized or
    // off the screen it asks unseen, and the close looks as if it did
    // nothing: the window comes to the front, onto a screen, first.
    DesktopShellBackend::ActivateWindow(id);
    BringWindowOnScreen(id);
    return DesktopShellBackend::CloseWindow(id);
}

bool UltraCanvasDesktopShell::GetWindowBounds(uint64_t id, int& x, int& y, int& width, int& height) {
    return DesktopShellBackend::GetWindowBounds(id, x, y, width, height);
}

bool UltraCanvasDesktopShell::MoveWindow(uint64_t id, int x, int y) {
    return DesktopShellBackend::MoveWindowTo(id, x, y);
}

bool UltraCanvasDesktopShell::BringWindowOnScreen(uint64_t id) {
    int x = 0, y = 0, width = 0, height = 0;
    if (!DesktopShellBackend::GetWindowBounds(id, x, y, width, height) || width <= 0 || height <= 0) return false;
    std::vector<DesktopScreenInfo> screens = DesktopShellBackend::ListScreens();
    if (screens.empty()) {
        DesktopScreenInfo whole;
        if (!DesktopShellBackend::GetScreenSize(whole.width, whole.height)) return false;
        whole.primary = true;
        screens.push_back(whole);
    }
    auto overlap = [](int a0, int a1, int b0, int b1) { return std::max(0, std::min(a1, b1) - std::max(a0, b0)); };
    // On a screen enough to be taken and moved: the top strip - where the
    // title bar is - shows at least 100 px across (or all of a narrower
    // window) and 20 px down.
    const int strip = std::min(height, 40);
    const DesktopScreenInfo* best = nullptr;
    long bestArea = -1;
    for (const DesktopScreenInfo& screen : screens) {
        const int across = overlap(x, x + width, screen.x, screen.x + screen.width);
        const int down = overlap(y, y + strip, screen.y, screen.y + screen.height);
        if (across >= std::min(width, 100) && down >= std::min(strip, 20)) return true;
        // The screen the window is mostly over, else the primary one.
        const long area = static_cast<long>(across) * overlap(y, y + height, screen.y, screen.y + screen.height);
        if (area > bestArea || (area == bestArea && screen.primary)) {
            best = &screen;
            bestArea = area;
        }
    }
    if (bestArea <= 0) {
        for (const DesktopScreenInfo& screen : screens) {
            if (screen.primary) best = &screen;
        }
        if (!best) best = &screens.front();
    }
    // Centred on it; a window larger than the screen at its top-left.
    const int nx = best->x + std::max(0, (best->width - width) / 2);
    const int ny = best->y + std::max(0, (best->height - height) / 2);
    return DesktopShellBackend::MoveWindowTo(id, nx, ny);
}

bool UltraCanvasDesktopShell::KillWindowProcess(uint64_t id, std::string* error) {
    int processId = 0;
    bool found = false;
    for (const DesktopWindowInfo& window : DesktopShellBackend::ListWindows()) {
        if (window.id != id) continue;
        processId = window.processId;
        found = true;
        break;
    }
    std::string reason;
    if (!found) reason = "The window is already gone.";
    else if (DesktopShellBackend::KillProcess(processId, reason)) return true;
    if (error) *error = reason;
    return false;
}
namespace {

std::string LowerAscii(std::string text) {
    for (char& ch : text) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return text;
}

// The names an application id may stand for in the applications list: the
// id itself, then - for a reverse-DNS id ("org.ultraos.ultramail",
// "org.ultraos.ultradesktop.battery") - its parts after the domain, the last
// first ("ultramail"; "battery", "ultradesktop"). Lower-cased.
std::vector<std::string> ApplicationIdNames(const std::string& appId) {
    std::vector<std::string> names{LowerAscii(appId)};
    std::vector<std::string> parts;
    size_t start = 0;
    while (start <= appId.size()) {
        const size_t dot = appId.find('.', start);
        parts.push_back(LowerAscii(appId.substr(start, dot == std::string::npos ? std::string::npos : dot - start)));
        if (dot == std::string::npos) break;
        start = dot + 1;
    }
    for (size_t i = parts.size(); parts.size() >= 3 && i-- > 2;)
        if (!parts[i].empty()) names.push_back(parts[i]);
    return names;
}

// Whether `entry` is the application `name` (lower-cased) names: its
// AppUserModelID, StartupWMClass (the window class its windows carry),
// program, icon name or name, in any case.
bool EntryIsNamed(const UCDesktopEntry& entry, const std::string& name) {
    auto is = [&](const std::string& value) { return !value.empty() && LowerAscii(value) == name; };
    const std::string program = entry.program.empty() ? std::string()
                                : PathToUtf8(PathFromUtf8(entry.program).stem());
    return is(entry.appUserModelId) || is(entry.startupWMClass) || is(program) || is(entry.iconName) ||
           is(entry.name);
}

// The entry of `apps` that `appId` names, by ApplicationIdNames - the id's
// own match before its parts'; null when none. `withIconOnly` passes over
// the entries that have no icon file.
const UCDesktopEntry* FindApplicationEntry(const std::string& appId, const std::vector<UCDesktopEntry>& apps,
                                           bool withIconOnly) {
    for (const std::string& name : ApplicationIdNames(appId))
        for (const UCDesktopEntry& entry : apps)
            if ((!withIconOnly || !entry.iconFile.empty()) && EntryIsNamed(entry, name)) return &entry;
    return nullptr;
}

// The icon file of the entry in the applications list that `appId` names:
// its AppUserModelID, StartupWMClass (the window class its windows carry),
// program, icon name or name is one of ApplicationIdNames, the id's own
// matches before its parts'. The list is read at most once a minute; the
// answers are kept with the list they came from.
std::string ApplicationListIconFile(const std::string& appId, int size) {
    static std::mutex mutex;
    static std::vector<UCDesktopEntry> apps;
    static int listSize = 0;
    static std::chrono::steady_clock::time_point listedAt;
    static std::map<std::string, std::string> answers;   // lower-cased id -> file ("" = none)
    constexpr auto kRelist = std::chrono::minutes(1);

    std::lock_guard<std::mutex> lock(mutex);
    const auto now = std::chrono::steady_clock::now();
    const std::string key = LowerAscii(appId);
    const bool fresh = listSize == size && now - listedAt < kRelist;
    if (fresh) {
        auto known = answers.find(key);
        if (known != answers.end()) return known->second;
    } else {
        apps = UltraCanvasDesktopShell::ListApplications(size);
        listSize = size;
        listedAt = now;
        answers.clear();
    }
    const UCDesktopEntry* entry = FindApplicationEntry(appId, apps, /*withIconOnly*/ true);
    const std::string file = entry ? entry->iconFile : std::string();
    answers[key] = file;
    return file;
}

} // namespace

std::string UltraCanvasDesktopShell::FindApplicationIcon(const std::string& appId, int size) {
    if (appId.empty()) return std::string();
#ifdef _WIN32
    std::string file = DesktopShellBackend::AppUserModelIdIconFile(appId, size);
    if (!file.empty()) return file;
#endif
    std::string themed = FindDesktopIconFile(appId, size);
    if (!themed.empty()) return themed;
    // An UltraCanvas application on the bus ("org.ultraos.ultramail"), or
    // one whose id is not an icon name: its entry in the applications list,
    // by the window class or program its id names.
    return ApplicationListIconFile(appId, size);
}

bool UltraCanvasDesktopShell::OpenApplication(const std::string& appId, std::string* error) {
    auto fail = [error](const std::string& why) {
        if (error) *error = why;
        return false;
    };
    if (appId.empty()) return fail("No application is named.");
    // The id, then - for a reverse-DNS id such as an UltraCanvas
    // application's bus id ("org.ultraos.ultramail") - its parts after the
    // domain ("ultramail"), the last first: what its windows' class and its
    // entry's StartupWMClass say.
    const std::vector<std::string> names = ApplicationIdNames(appId);
    // Open already: in front, as its taskbar button would bring it.
    const std::vector<DesktopWindowInfo> windows = ListWindows();
    for (const std::string& name : names) {
        auto is = [&](const std::string& value) { return !value.empty() && LowerAscii(value) == name; };
        for (const DesktopWindowInfo& window : windows) {
            if (is(window.appUserModelId) || is(window.appClass) || is(window.appName))
                if (ActivateWindow(window.id)) return true;
        }
    }
#ifdef _WIN32
    // The Applications folder starts Store and desktop applications alike
    // by the AppUserModelID their notifications carry.
    std::string reason;
    if (DesktopShellBackend::LaunchPackagedApplication(appId, reason)) return true;
#endif
    const std::vector<UCDesktopEntry> apps = ListApplications(32);
    if (const UCDesktopEntry* entry = FindApplicationEntry(appId, apps, /*withIconOnly*/ false))
        return LaunchApplication(*entry, {}, error);
    return fail("\"" + appId + "\" is not an application this desktop can start.");
}

bool UltraCanvasDesktopShell::KillProcess(int processId, std::string* error) {
    std::string reason;
    if (DesktopShellBackend::KillProcess(processId, reason)) return true;
    if (error) *error = reason;
    return false;
}
int  UltraCanvasDesktopShell::GetVirtualDesktopCount() { return DesktopShellBackend::GetVirtualDesktopCount(); }
int  UltraCanvasDesktopShell::GetCurrentVirtualDesktop() { return DesktopShellBackend::GetCurrentVirtualDesktop(); }
bool UltraCanvasDesktopShell::SetCurrentVirtualDesktop(int index) {
    if (index < 0) return false;
    return DesktopShellBackend::SetCurrentVirtualDesktop(index);
}
bool UltraCanvasDesktopShell::SetVirtualDesktopCount(int count) {
    if (count < 1 || count > 32) return false;
    return DesktopShellBackend::SetVirtualDesktopCount(count);
}
bool UltraCanvasDesktopShell::MoveWindowToVirtualDesktop(uint64_t id, int index) {
    return DesktopShellBackend::MoveWindowToVirtualDesktop(id, index);
}

// ===== THE SCREEN =====

bool UltraCanvasDesktopShell::GetScreenSize(int& width, int& height) {
    return DesktopShellBackend::GetScreenSize(width, height);
}

double DesktopScreenInfo::DiagonalInches() const {
    constexpr double kMillimetresPerInch = 25.4;
    if (widthMillimetres <= 0 || heightMillimetres <= 0) return 0.0;
    return std::hypot(widthMillimetres, heightMillimetres) / kMillimetresPerInch;
}

double DesktopScreenInfo::Dpi() const {
    const double inches = DiagonalInches();
    // Along the diagonal: a size in whole centimetres is off by less there
    // than along either edge.
    return inches > 0.0 ? std::hypot(pixelWidth, pixelHeight) / inches : 0.0;
}

std::vector<DesktopScreenInfo> UltraCanvasDesktopShell::ListScreens() {
    std::vector<DesktopScreenInfo> screens = DesktopShellBackend::ListScreens();
    if (screens.empty()) {
        DesktopScreenInfo only;
        only.primary = true;
        if (DesktopShellBackend::GetScreenSize(only.width, only.height)) {
            only.pixelWidth = only.width;
            only.pixelHeight = only.height;
            screens.push_back(only);
        }
        return screens;
    }
    // A backend that names no resolution of its own lists its screens in
    // pixels, or in units of `scale` of them.
    for (DesktopScreenInfo& screen : screens) {
        if (screen.pixelWidth > 0 && screen.pixelHeight > 0) continue;
        screen.pixelWidth = static_cast<int>(std::lround(static_cast<double>(screen.width) * screen.scale));
        screen.pixelHeight = static_cast<int>(std::lround(static_cast<double>(screen.height) * screen.scale));
    }
    // The primary first, the rest left to right, top to bottom.
    std::stable_sort(screens.begin(), screens.end(), [](const DesktopScreenInfo& a, const DesktopScreenInfo& b) {
        if (a.primary != b.primary) return a.primary;
        return a.x != b.x ? a.x < b.x : a.y < b.y;
    });
    // An X server names a primary monitor only once someone chose one; until
    // then it is the one at the origin, else the leftmost.
    if (!screens[0].primary) {
        auto origin = std::find_if(screens.begin(), screens.end(), [](const DesktopScreenInfo& s) {
            return s.x <= 0 && s.y <= 0 && s.x + s.width > 0 && s.y + s.height > 0;
        });
        if (origin == screens.end()) origin = screens.begin();
        origin->primary = true;
        std::rotate(screens.begin(), origin, origin + 1);
    }
    return screens;
}

bool UltraCanvasDesktopShell::GetPointerPosition(int& x, int& y) {
    return DesktopShellBackend::GetPointerPosition(x, y);
}

bool UltraCanvasDesktopShell::ReserveScreenEdges(uint64_t windowId, int left, int right, int top, int bottom) {
    if (windowId == 0 || left < 0 || right < 0 || top < 0 || bottom < 0) return false;
    return DesktopShellBackend::ReserveScreenEdges(windowId, left, right, top, bottom);
}

bool UltraCanvasDesktopShell::CanCaptureScreen() {
#if defined(ULTRACANVAS_DESKTOPSHELL_NATIVE) || defined(ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE)
    return true;
#else
    return false;
#endif
}

bool UltraCanvasDesktopShell::CaptureScreen(const std::string& pngPath, std::string* error) {
    std::string reason;
    if (pngPath.empty()) {
        reason = "No file name for the screenshot.";
    } else {
        std::error_code ec;
        const fs::path target = PathFromUtf8(pngPath);
        if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
        if (ec) {
            reason = "Could not create \"" + PathToUtf8(target.parent_path()) + "\": " + ec.message();
        } else if (DesktopShellBackend::CaptureScreen(pngPath, reason)) {
            return true;
        }
    }
    if (error) *error = reason;
    return false;
}

bool UltraCanvasDesktopShell::CaptureScreenImage(DesktopScreenImage& out, std::string* error) {
    std::string reason;
    if (DesktopShellBackend::CaptureScreenImage(out, reason)) return true;
    out = DesktopScreenImage();
    if (error) *error = reason;
    return false;
}

bool UltraCanvasDesktopShell::CaptureScreenArea(int x, int y, int width, int height, DesktopScreenImage& out,
                                                std::string* error, bool withPointer) {
    std::string reason;
    if (width <= 0 || height <= 0) {
        reason = "The area to capture is empty.";
    } else if (DesktopShellBackend::CaptureScreenArea(x, y, width, height, out, reason, withPointer)) {
        return true;
    }
    out = DesktopScreenImage();
    if (error) *error = reason;
    return false;
}

bool UltraCanvasDesktopShell::CanCapturePointer() { return DesktopShellBackend::CanCapturePointer(); }

void DesktopShellBackend::DrawPointerImage(DesktopScreenImage& image, int x, int y, int width, int height,
                                           const uint32_t* pixels, int stride) {
    if (!image.IsValid() || !pixels || width <= 0 || height <= 0) return;
    const int left = std::max(0, x - image.x);
    const int top = std::max(0, y - image.y);
    const int right = std::min(image.width, x - image.x + width);
    const int bottom = std::min(image.height, y - image.y + height);
    for (int row = top; row < bottom; ++row) {
        const uint32_t* from = pixels + static_cast<size_t>(row + image.y - y) * static_cast<size_t>(stride) +
                               (left + image.x - x);
        uint8_t* to = image.pixels.data() + static_cast<size_t>(row) * static_cast<size_t>(image.stride) +
                      static_cast<size_t>(left) * 4;
        for (int column = left; column < right; ++column, ++from, to += 4) {
            const uint32_t pixel = *from;
            const uint32_t through = 255 - (pixel >> 24);
            if (through == 255 && (pixel & 0xFFFFFF) == 0) continue;
            const auto blend = [through](uint32_t own, uint8_t below) {
                return static_cast<uint8_t>(std::min<uint32_t>(255, own + (below * through + 127) / 255));
            };
            to[0] = blend(pixel & 0xFF, to[0]);
            to[1] = blend((pixel >> 8) & 0xFF, to[1]);
            to[2] = blend((pixel >> 16) & 0xFF, to[2]);
        }
    }
}

namespace {

// `source` shrunk by an integer-free box filter: each target pixel is the
// average of the source pixels its area covers, so text and edges thin out
// instead of breaking up as they would with every n-th pixel.
DesktopScreenImage ShrinkImage(const DesktopScreenImage& source, int width, int height) {
    DesktopScreenImage out;
    out.x = source.x;
    out.y = source.y;
    out.width = width;
    out.height = height;
    out.stride = width * 4;
    out.pixels.assign(static_cast<size_t>(out.stride) * height, 0);
    for (int ty = 0; ty < height; ++ty) {
        const int y0 = static_cast<int>(static_cast<int64_t>(ty) * source.height / height);
        const int y1 = std::max(y0 + 1, static_cast<int>(static_cast<int64_t>(ty + 1) * source.height / height));
        uint8_t* target = out.pixels.data() + static_cast<size_t>(ty) * out.stride;
        for (int tx = 0; tx < width; ++tx) {
            const int x0 = static_cast<int>(static_cast<int64_t>(tx) * source.width / width);
            const int x1 = std::max(x0 + 1, static_cast<int>(static_cast<int64_t>(tx + 1) * source.width / width));
            uint32_t sum[3] = {0, 0, 0};
            for (int sy = y0; sy < y1; ++sy) {
                const uint8_t* row = source.pixels.data() + static_cast<size_t>(sy) * source.stride;
                for (int sx = x0; sx < x1; ++sx) {
                    sum[0] += row[sx * 4];
                    sum[1] += row[sx * 4 + 1];
                    sum[2] += row[sx * 4 + 2];
                }
            }
            const uint32_t count = static_cast<uint32_t>((y1 - y0) * (x1 - x0));
            target[tx * 4] = static_cast<uint8_t>(sum[0] / count);
            target[tx * 4 + 1] = static_cast<uint8_t>(sum[1] / count);
            target[tx * 4 + 2] = static_cast<uint8_t>(sum[2] / count);
            target[tx * 4 + 3] = 255;
        }
    }
    return out;
}

} // namespace

uint64_t UltraCanvasDesktopShell::ShowWindowThumbnail(uint64_t destinationId, uint64_t sourceId, int x, int y,
                                                      int width, int height) {
    if (destinationId == 0 || sourceId == 0 || width <= 0 || height <= 0) return 0;
    return DesktopShellBackend::ShowWindowThumbnail(destinationId, sourceId, x, y, width, height);
}

void UltraCanvasDesktopShell::HideWindowThumbnail(uint64_t thumbnail) {
    if (thumbnail != 0) DesktopShellBackend::HideWindowThumbnail(thumbnail);
}

bool UltraCanvasDesktopShell::KeepMinimizedWindowsHidden() {
    return DesktopShellBackend::KeepMinimizedWindowsHidden();
}

bool UltraCanvasDesktopShell::CaptureWindowImage(uint64_t id, int maxWidth, int maxHeight, DesktopScreenImage& out,
                                                 std::string* error) {
    std::string reason;
    DesktopScreenImage full;
    if (id == 0) {
        reason = "No window to capture.";
    } else if (maxWidth <= 0 || maxHeight <= 0) {
        reason = "The picture's size is empty.";
    } else if (DesktopShellBackend::CaptureWindowImage(id, full, reason) && full.IsValid()) {
        const double scale = std::min({1.0, static_cast<double>(maxWidth) / full.width,
                                       static_cast<double>(maxHeight) / full.height});
        if (scale >= 1.0) {
            out = std::move(full);
            return true;
        }
        const int width = std::max(1, static_cast<int>(full.width * scale + 0.5));
        const int height = std::max(1, static_cast<int>(full.height * scale + 0.5));
        try {
            out = ShrinkImage(full, width, height);
            return true;
        } catch (const std::bad_alloc&) {
            reason = "Not enough memory for the window's picture.";
        }
    } else if (reason.empty()) {
        reason = "The window could not be captured.";
    }
    out = DesktopScreenImage();
    if (error) *error = reason;
    return false;
}

std::string UltraCanvasDesktopShell::DefaultScreenshotPath() {
    std::string base;
    for (const UserFolderInfo& folder : GetWellKnownUserFolders()) {
        if (folder.kind == UserFolderKind::Pictures) { base = folder.path; break; }
    }
    if (base.empty()) base = HomeDirectory();
    if (base.empty()) base = ".";
    const fs::path file = PathFromUtf8(base) / "Screenshots" /
                          PathFromUtf8("Screenshot " + TimestampForFileName() + ".png");
    return PathToUtf8(file);
}

std::string UltraCanvasDesktopShell::DefaultRecordingPath() {
    std::string base;
    for (const UserFolderInfo& folder : GetWellKnownUserFolders()) {
        if (folder.kind == UserFolderKind::Videos) { base = folder.path; break; }
    }
    if (base.empty()) base = HomeDirectory();
    if (base.empty()) base = ".";
    const fs::path file = PathFromUtf8(base) / "Screen Recordings" /
                          PathFromUtf8("Screen recording " + TimestampForFileName() + ".mp4");
    return PathToUtf8(file);
}

// ===== DEVICES =====

DesktopDeviceActivity UltraCanvasDesktopShell::ReadDeviceActivity() {
    DesktopDeviceActivity activity;

    const NetworkTraffic traffic =
        UltraCanvasHardwareInfo::TotalNetworkTraffic(UltraCanvasHardwareInfo::ListNetworkTraffic());
    activity.bytesReceived = traffic.bytesReceived;
    activity.bytesSent = traffic.bytesSent;

    // Network: what UltraCanvasHardwareInfo already knows how to read, so the
    // desktop and the hardware panel never disagree about an interface.
    for (const NetworkInterfaceInfo& adapter : UltraCanvasHardwareInfo::ListNetworkInterfaces()) {
        if (adapter.type == NetworkLinkType::Loopback || adapter.name == "lo") continue;
        const bool carrier = adapter.up && adapter.connected;
        if (carrier) activity.internetInterfaceUp = true;
        if (adapter.wifi || adapter.type == NetworkLinkType::WiFi) {
            activity.wifiPresent = true;
            const bool joined = adapter.wifi ? adapter.wifi->connected : carrier;
            if (joined) {
                activity.wifiConnected = true;
                if (adapter.wifi && activity.wifiSsid.empty()) activity.wifiSsid = adapter.wifi->ssid;
            }
        } else if (IsTunnelInterface(adapter)) {
            if (adapter.up) activity.vpnConnected = true;
        } else if (adapter.type == NetworkLinkType::Ethernet ||
                   adapter.type == NetworkLinkType::Unknown) {
            if (carrier) activity.lanConnected = true;
        }
    }

    for (const USBDeviceInfo& device : UltraCanvasHardwareInfo::ListUSBDevices()) {
        if (!device.isHub) ++activity.usbDeviceCount;
    }

    for (const BluetoothAdapterInfo& adapter : UltraCanvasHardwareInfo::ListBluetoothAdapters()) {
        activity.bluetoothPresent = true;
        if (adapter.powered) activity.bluetoothPowered = true;
        for (const BluetoothDeviceInfo& device : adapter.devices) {
            if (device.connected) ++activity.bluetoothConnectedDevices;
        }
    }

    DesktopShellBackend::ReadDeviceActivity(activity);
    return activity;
}

// ===== APPLICATIONS =====

std::vector<UCDesktopEntry> UltraCanvasDesktopShell::ListApplications(int iconSize) {
    // A platform that keeps its applications elsewhere answers itself.
    std::vector<UCDesktopEntry> native;
    if (DesktopShellBackend::ListNativeApplications(iconSize, native)) {
        SortByName(native);
        return native;
    }

    std::map<std::string, UCDesktopEntry> byId;   // desktop-file id -> the entry that won
    std::error_code ec;
    for (const fs::path& root : ApplicationDirectories()) {
        if (!fs::is_directory(root, ec)) continue;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
             !ec && it != end; it.increment(ec)) {
            const fs::path file = it->path();
            if (!it->is_regular_file(ec)) continue;
            const std::string path = PathToUtf8(file);
            if (!IsDesktopEntryPath(path)) continue;
            const std::string id = DesktopFileId(root, file);
            if (byId.count(id)) continue;          // an earlier (user) directory won
            UCDesktopEntry entry;
            if (!ReadDesktopEntry(path, entry)) continue;
            // A hidden entry still claims its id: the user hid the system's
            // entry by shadowing it, and the system's must not come back.
            byId.emplace(id, std::move(entry));
        }
    }

    std::vector<UCDesktopEntry> apps;
    for (auto& [id, entry] : byId) {
        if (entry.kind != UCDesktopEntry::Kind::Application) continue;
        if (entry.hidden || entry.noDisplay || entry.exec.empty()) continue;
        if (!entry.tryExec.empty() && FindProgram(entry.tryExec).empty()) continue;
        if (entry.iconFile.empty() && !entry.iconName.empty()) {
            entry.iconFile = FindDesktopIconFile(entry.iconName, iconSize);
        }
        apps.push_back(std::move(entry));
    }
    SortByName(apps);
    return apps;
}

namespace {

// MatchApplication's passes for a window whose class and instance are
// `appClass` and `appName`, lower-cased.
const UCDesktopEntry* MatchWindowSpelling(const std::string& appClass, const std::string& appName,
                                          const std::vector<UCDesktopEntry>& applications) {
    if (appClass.empty() && appName.empty()) return nullptr;
    auto spells = [&](const std::string& value) {
        if (value.empty()) return false;
        const std::string candidate = LowerAscii(value);
        return candidate == appClass || candidate == appName;
    };
    // The entry that says which windows are its own decides; the rest is
    // what docks have always guessed with.
    for (const UCDesktopEntry& entry : applications) {
        if (spells(entry.startupWMClass)) return &entry;
    }
    for (const UCDesktopEntry& entry : applications) {
        // The file name, not the stem: "gimp-2.10" has no extension to lose.
        std::string program = entry.program.empty() ? std::string() : PathToUtf8(PathFromUtf8(entry.program).filename());
        if (program.size() > 4 && LowerAscii(program.substr(program.size() - 4)) == ".exe") program.resize(program.size() - 4);
        if (spells(program)) return &entry;
    }
    for (const UCDesktopEntry& entry : applications) {
        if (entry.iconName.find('/') == std::string::npos && spells(entry.iconName)) return &entry;
    }
    for (const UCDesktopEntry& entry : applications) {
        if (spells(entry.name)) return &entry;
    }
    return nullptr;
}

} // namespace

const UCDesktopEntry* UltraCanvasDesktopShell::MatchApplication(const DesktopWindowInfo& window,
                                                                const std::vector<UCDesktopEntry>& applications) {
    // Windows: the AppUserModelID names the application outright - a Store
    // application has no program file to match.
    if (!window.appUserModelId.empty()) {
        const std::string id = LowerAscii(window.appUserModelId);
        for (const UCDesktopEntry& entry : applications) {
            if (!entry.appUserModelId.empty() && LowerAscii(entry.appUserModelId) == id) return &entry;
        }
    }
    const std::string appClass = LowerAscii(window.appClass);
    const std::string appName = LowerAscii(window.appName);
    if (const UCDesktopEntry* entry = MatchWindowSpelling(appClass, appName, applications)) return entry;
    // A window whose class is a reverse-DNS id - an UltraCanvas
    // application's bus id ("org.ultraos.ultramail"), a Flatpak's
    // ("org.gnome.Nautilus") - and no entry under it: one of the id's parts
    // after the domain ("ultramail"), the last first, as FindApplicationIcon
    // and OpenApplication read an id. The class's parts before the
    // instance's.
    for (const std::string& id : {appClass, appName}) {
        const std::vector<std::string> names = ApplicationIdNames(id);
        for (size_t i = 1; i < names.size(); ++i)   // [0] is the id itself, tried above
            if (const UCDesktopEntry* entry = MatchWindowSpelling(names[i], names[i], applications)) return entry;
    }
    return nullptr;
}

bool UltraCanvasDesktopShell::LaunchApplication(const UCDesktopEntry& entry,
                                                const std::vector<std::string>& files,
                                                std::string* error) {
    if (!entry.appUserModelId.empty()) {
        // A Microsoft Store application: no program file to hand files to -
        // it opens them from its own dialog.
        std::string reason;
        if (!files.empty()) {
            reason = "\"" + entry.name + "\" is a Microsoft Store application: open the files from inside it.";
        } else if (DesktopShellBackend::LaunchPackagedApplication(entry.appUserModelId, reason)) {
            return true;
        }
        if (error) *error = reason;
        return false;
    }
    if (!entry.shortcutPath.empty()) {
        // A Start-menu shortcut: opened the way Explorer opens it, so its
        // arguments, its working folder and the shortcuts that name no plain
        // program behave as they do there. Files go to the program it names.
        std::string reason;
        bool ok = false;
        if (files.empty()) {
            ok = DesktopShellBackend::LaunchShortcut(entry.shortcutPath, reason);
        } else if (!entry.program.empty()) {
            ok = FileAssociations::OpenWithApplicationPath(entry.program, files, reason);
        } else {
            reason = "\"" + entry.name + "\" names no program to open files with.";
        }
        if (!ok && error) *error = reason;
        return ok;
    }
    std::vector<std::string> argv = DesktopEntryCommand(entry, files);
    if (argv.empty()) {
        if (error) *error = "\"" + entry.name + "\" has no command to run.";
        return false;
    }
    if (entry.terminal) {
        // A terminal application: run it inside whichever terminal the
        // machine has, or at least the one the freedesktop alternatives name.
        static const char* const terminals[] = {"x-terminal-emulator", "gnome-terminal", "konsole",
                                                "xfce4-terminal", "alacritty", "kitty", "xterm"};
        for (const char* terminal : terminals) {
            if (FindProgram(terminal).empty()) continue;
            std::vector<std::string> wrapped{terminal, "-e"};
            wrapped.insert(wrapped.end(), argv.begin(), argv.end());
            argv = std::move(wrapped);
            break;
        }
    }
    std::string reason;
    const bool ok = LaunchDetachedProcess(argv, entry.workingDirectory, reason);
    if (!ok && error) *error = reason;
    return ok;
}

bool UltraCanvasDesktopShell::LaunchApplication(const UCDesktopEntry& entry,
                                                const std::vector<std::string>& files,
                                                const DesktopLaunchOptions& options,
                                                std::string* error) {
    if (!options.Any()) return LaunchApplication(entry, files, error);
    if (!entry.appUserModelId.empty()) {
        if (error) {
            *error = "\"" + entry.name + "\" is a Microsoft Store application: it starts neither as "
                     "administrator nor in a compatibility mode.";
        }
        return false;
    }
    std::vector<std::pair<std::string, std::string>> environment;
    if (!options.compatibilityMode.empty()) environment.emplace_back("__COMPAT_LAYER", options.compatibilityMode);
    std::string reason;
    bool ok = false;
    if (!entry.shortcutPath.empty() && files.empty()) {
        // A shortcut - or a macOS bundle - is opened by the shell, with its
        // own arguments and folder, the way Explorer's "Run as
        // administrator" opens it.
        ok = ShellLaunchProcess(entry.shortcutPath, {}, "", environment, options.asAdministrator, reason);
    } else {
        std::vector<std::string> argv;
        if (!entry.shortcutPath.empty()) {
            if (!entry.program.empty()) {
                argv.push_back(entry.program);
                argv.insert(argv.end(), files.begin(), files.end());
            }
        } else {
            argv = DesktopEntryCommand(entry, files);
        }
        if (argv.empty()) {
            if (error) *error = "\"" + entry.name + "\" has no command to run.";
            return false;
        }
        const std::string program = argv.front();
        argv.erase(argv.begin());
        ok = ShellLaunchProcess(program, argv, entry.workingDirectory, environment, options.asAdministrator, reason);
    }
    if (!ok && error) *error = reason;
    return ok;
}

bool UltraCanvasDesktopShell::CanLaunchAsAdministrator() {
    return CanLaunchElevated();
}

std::vector<DesktopCompatibilityMode> UltraCanvasDesktopShell::CompatibilityModes() {
#if defined(_WIN32)
    // The layers Explorer's Compatibility tab offers, by the ids Windows
    // knows them by.
    return {
        {"WIN95", "Windows 95"},
        {"WIN98", "Windows 98 / Me"},
        {"WINXPSP2", "Windows XP (Service Pack 2)"},
        {"WINXPSP3", "Windows XP (Service Pack 3)"},
        {"VISTARTM", "Windows Vista"},
        {"VISTASP1", "Windows Vista (Service Pack 1)"},
        {"VISTASP2", "Windows Vista (Service Pack 2)"},
        {"WIN7RTM", "Windows 7"},
        {"WIN8RTM", "Windows 8"},
    };
#else
    return {};
#endif
}

namespace {

// A program's or shortcut's own icon as a PNG in the disk cache, made once
// per file and change; "" when the file carries none this build reads.
std::string FileIconPng(const std::string& path, int size) {
    if (!NativeFileIconAvailable(path)) return {};
    std::error_code ec;
    const auto changed = fs::last_write_time(PathFromUtf8(path), ec);
    const long long stamp = ec ? 0LL : static_cast<long long>(changed.time_since_epoch().count());
    const std::string key = path + "|" + std::to_string(stamp) + "|" + std::to_string(size);
    const std::string dir = DiskCache::Directory("launcher-icons");
    if (dir.empty()) return {};
    char name[32];
    std::snprintf(name, sizeof name, "%016llx.png",
                  static_cast<unsigned long long>(std::hash<std::string>{}(key)));
    const std::string png = PathToUtf8(PathFromUtf8(dir) / PathFromUtf8(name));
    if (fs::exists(PathFromUtf8(png), ec)) return png;
    NativeFileIconThreadScope scope;
    auto pixmap = LoadNativeFileIconPixmap(path, size);
    if (!pixmap || !pixmap->GetSurface()) return {};
    return cairo_surface_write_to_png(pixmap->GetSurface(), png.c_str()) == CAIRO_STATUS_SUCCESS ? png : std::string();
}

// `path` as one quoted argument of an Exec= line: inside the quotes a
// backslash, a quote, a backtick and a dollar are escaped (DesktopEntryCommand
// reads them back), and a percent is doubled - a Windows path keeps its
// backslashes.
std::string QuotedExecArgument(const std::string& path) {
    std::string quoted = "\"";
    for (char c : path) {
        if (c == '\\' || c == '"' || c == '`' || c == '$') quoted += '\\';
        if (c == '%') quoted += '%';
        quoted += c;
    }
    return quoted + "\"";
}

std::string LowerExtension(const fs::path& p) {
    std::string ext = PathToUtf8(p.extension());
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
    return ext;
}

}  // namespace

bool UltraCanvasDesktopShell::ApplicationEntryFromFile(const std::string& path, UCDesktopEntry& out, int iconSize) {
    const fs::path file = PathFromUtf8(path);
    std::error_code ec;
    if (!fs::exists(file, ec)) return false;
    const std::string ext = LowerExtension(file);
    const std::string stem = PathToUtf8(file.stem());
    UCDesktopEntry entry;
    entry.kind = UCDesktopEntry::Kind::Application;
    if (IsDesktopEntryPath(path)) {
        if (!ReadDesktopEntry(path, entry) || entry.kind != UCDesktopEntry::Kind::Application) return false;
        if (entry.iconFile.empty() && !entry.iconName.empty()) entry.iconFile = FindDesktopIconFile(entry.iconName, iconSize);
    } else if (IsShellLinkPath(path)) {
        UCShellLink link;
        if (!ReadShellLink(path, link) || link.targetIsDirectory) return false;
        entry.name = stem;
        entry.comment = link.description;
        entry.program = link.hostTargetPath.empty() ? link.targetPath : link.hostTargetPath;
        entry.workingDirectory = link.workingDirectory;
        entry.shortcutPath = path;
        entry.iconFile = FileIconPng(path, iconSize);
    } else if (ext == ".app" && fs::is_directory(file, ec)) {
        entry.name = stem;
        entry.program = path;
        entry.exec = "open -a " + QuotedExecArgument(path);
        entry.shortcutPath = path;   // opened by the shell, as ListApplications does on macOS
    } else if (fs::is_regular_file(file, ec) &&
               (IsExecutableFile(file) || ext == ".exe" || ext == ".bat" || ext == ".cmd" || ext == ".appimage")) {
        entry.name = stem;
        entry.program = path;
        entry.exec = QuotedExecArgument(path);
        entry.workingDirectory = PathToUtf8(file.parent_path());
        entry.iconFile = FileIconPng(path, iconSize);
    } else {
        return false;
    }
    if (entry.name.empty()) entry.name = stem;
    if (entry.startupWMClass.empty() && !entry.program.empty()) entry.startupWMClass = PathToUtf8(PathFromUtf8(entry.program).stem());
    out = std::move(entry);
    return true;
}

namespace {

// The program `program` in `folder`, or "" - on Windows its .exe too.
std::string ProgramInFolder(const fs::path& folder, const std::string& program) {
    const fs::path candidate = folder / PathFromUtf8(program);
    if (IsExecutableFile(candidate)) return PathToUtf8(candidate);
#if defined(_WIN32)
    const fs::path candidateExe = folder / PathFromUtf8(program + ".exe");
    if (IsExecutableFile(candidateExe)) return PathToUtf8(candidateExe);
#endif
    return "";
}

// The other folders a CMake build tree puts programs in, when `here` - this
// executable's folder - is one of them; empty anywhere else. A build tree
// does not keep its programs in one folder: most land at its top
// (CMAKE_RUNTIME_OUTPUT_DIRECTORY), some in bin/ (UltraTexter, UltraFeedback),
// and a multi-config generator (Visual Studio, Xcode) adds Debug/, Release/
// ... under each. So UltraPaint, debugged from build/, did not find the
// UltraFeedback beside it in build/bin/, and "Report a problem" answered
// that UltraFeedback could not be started. The tree is recognised by its
// CMakeCache.txt, so an installed program never looks in its parent folder.
std::vector<fs::path> BuildTreeFolders(const fs::path& here) {
    std::error_code ec;
    fs::path root;
    fs::path dir = here;
    for (int up = 0; up < 3 && !dir.empty(); ++up) {
        if (fs::is_regular_file(dir / "CMakeCache.txt", ec)) {
            root = dir;
            break;
        }
        const fs::path parent = dir.parent_path();
        if (parent == dir) break;
        dir = parent;
    }
    if (root.empty()) return {};
    std::string config;
    const std::string leaf = PathToUtf8(here.filename());
    for (const char* name : {"Debug", "Release", "RelWithDebInfo", "MinSizeRel"}) {
        if (leaf == name) config = leaf;
    }
    std::vector<fs::path> folders{root, root / "bin"};
    if (!config.empty()) {
        folders.push_back(root / PathFromUtf8(config));
        folders.push_back(root / "bin" / PathFromUtf8(config));
    }
    std::vector<fs::path> others;
    for (const fs::path& folder : folders) {
        if (!fs::equivalent(folder, here, ec)) others.push_back(folder);
    }
    return others;
}

} // namespace

std::string UltraCanvasDesktopShell::FindProgram(const std::string& program) {
    if (program.empty()) return "";
    std::error_code ec;
    const fs::path given = PathFromUtf8(program);
    if (given.is_absolute() || program.find('/') != std::string::npos) {
        return IsExecutableFile(given) ? PathToUtf8(given) : "";
    }
    // Next to this executable first: a package or a bundle where the family
    // of applications is installed together, or where a store package
    // carries the program its application starts (UltraFeedback, behind
    // "Report a problem" - scripts/companion_programs.txt).
    const std::string here = GetExecutableDir();
    if (!here.empty()) {
        const std::string sibling = ProgramInFolder(PathFromUtf8(here), program);
        if (!sibling.empty()) return sibling;
        // Then the build tree's other output folders, when this runs from one.
        for (const fs::path& folder : BuildTreeFolders(PathFromUtf8(here))) {
            const std::string built = ProgramInFolder(folder, program);
            if (!built.empty()) return built;
        }
    }
#if defined(__APPLE__)
    {
        // A macOS application is a bundle of its own - UltraFiler.app beside
        // UltraViewer.app - so "next to this executable" never finds a
        // sibling application: it is inside the next bundle over. Looked for
        // beside this bundle first (an installed family, a build's packaged
        // apps), then in the user's and the system's Applications folders.
        std::vector<fs::path> folders;
        if (!here.empty()) {
            fs::path macosDir = PathFromUtf8(here);   // <folder>/<App>.app/Contents/MacOS
            if (!macosDir.has_filename()) macosDir = macosDir.parent_path();
            const fs::path bundle = macosDir.parent_path().parent_path();
            if (bundle.extension() == ".app") folders.push_back(bundle.parent_path());
        }
        const std::string home = EnvString("HOME");
        if (!home.empty()) folders.push_back(PathFromUtf8(home) / "Applications");
        folders.push_back(PathFromUtf8("/Applications"));
        for (const fs::path& folder : folders) {
            const fs::path inBundle = folder / PathFromUtf8(program + ".app") /
                                      "Contents" / "MacOS" / given;
            if (IsExecutableFile(inBundle)) return PathToUtf8(inBundle);
        }
    }
#endif
#if defined(_WIN32)
    const char separator = ';';
#else
    const char separator = ':';
#endif
    for (const std::string& dir : SplitPathList(EnvString("PATH"), separator)) {
        const fs::path candidate = PathFromUtf8(dir) / given;
        if (IsExecutableFile(candidate)) return PathToUtf8(candidate);
#if defined(_WIN32)
        const fs::path candidateExe = PathFromUtf8(dir) / PathFromUtf8(program + ".exe");
        if (IsExecutableFile(candidateExe)) return PathToUtf8(candidateExe);
#endif
    }
    return "";
}

bool UltraCanvasDesktopShell::LaunchProgram(const std::string& program,
                                            const std::vector<std::string>& arguments,
                                            std::string* error) {
    // An application this program carries (MobilePC's UltraFiler) is started
    // here, with the program's arguments: there is no executable to find.
    const std::string hosted = UltraCanvasHostedApps::IdForProgram(program);
    if (!hosted.empty()) return UltraCanvasHostedApps::Launch(hosted, arguments, error);
    const std::string path = FindProgram(program);
    if (path.empty()) {
        if (error) *error = "\"" + program + "\" is not installed next to this application or on the PATH.";
        return false;
    }
#if defined(_WIN32)
    // A program of this MSIX package that the manifest makes an application
    // of (UltraFeedback beside UltraTexter) starts as that application, under
    // its own AppUserModelID: started as a plain process it ran under its
    // parent's, so its toasts were headed with the parent's name and a click
    // on one after it quit reached no activator of its own.
    if (DesktopShellBackend::LaunchPackageProgram(path, arguments)) return true;
#endif
    std::vector<std::string> argv{path};
    argv.insert(argv.end(), arguments.begin(), arguments.end());
    std::vector<std::pair<std::string, std::string>> environment;
#if defined(_WIN32)
    // A build tree keeps the DLLs (libUltraCanvas.dll ...) at its top, beside
    // most programs, not in bin/: a program found in another of its folders
    // than this one is given this executable's folder on its PATH, as
    // Windows searches no other program's folder for its DLLs.
    const std::string here = GetExecutableDir();
    if (!here.empty() && !BuildTreeFolders(PathFromUtf8(here)).empty()) {
        const std::string inherited = EnvString("PATH");
        environment.emplace_back("PATH", inherited.empty() ? here : here + ";" + inherited);
    }
#endif
    std::string reason;
    const bool ok = LaunchDetachedProcess(argv, "", environment, reason);
    if (!ok && error) *error = reason;
    return ok;
}

// ===== IN PLACE OF THE SYSTEM'S DESKTOP =====

bool UltraCanvasDesktopShell::CanReplaceSystemDesktop(DesktopReplacement how) {
    return how != DesktopReplacement::Off && DesktopShellBackend::CanReplaceSystemDesktop(how);
}

std::string UltraCanvasDesktopShell::GetSystemDesktopSwitchUnavailableReason(DesktopReplacement how) {
    if (how == DesktopReplacement::Off) return {};
    return DesktopShellBackend::SystemDesktopSwitchUnavailableReason(how);
}

DesktopReplacement UltraCanvasDesktopShell::GetSystemDesktopReplacement() {
    return DesktopShellBackend::GetSystemDesktopReplacement();
}

bool UltraCanvasDesktopShell::IsSystemDesktopReplaced() {
    return GetSystemDesktopReplacement() != DesktopReplacement::Off;
}

bool UltraCanvasDesktopShell::ReplaceSystemDesktop(const std::string& desktopProgram,
                                                   const std::vector<std::string>& arguments,
                                                   std::string* error, DesktopReplacement how) {
    std::string reason;
    std::error_code ec;
    const fs::path program = PathFromUtf8(desktopProgram);
    if (how == DesktopReplacement::Off) {
        reason = "Replacing the desktop with nothing is restoring it: call RestoreSystemDesktop.";
    } else if (desktopProgram.empty() || !program.is_absolute() || !fs::is_regular_file(program, ec)) {
        reason = "\"" + desktopProgram + "\" is not a program this account can start at sign-in.";
    } else if (DesktopShellBackend::ReplaceSystemDesktop(desktopProgram, arguments, how, reason)) {
        return true;
    }
    if (error) *error = reason;
    return false;
}

bool UltraCanvasDesktopShell::RestoreSystemDesktop(std::string* error) {
    std::string reason;
    if (DesktopShellBackend::RestoreSystemDesktop(reason)) return true;
    if (error) *error = reason;
    return false;
}

bool UltraCanvasDesktopShell::IsSystemDesktopRunning() { return DesktopShellBackend::IsSystemDesktopRunning(); }

// ===== THE END OF THE SESSION =====

bool UltraCanvasDesktopShell::CanEndSession() { return DesktopShellBackend::CanEndSession(); }

bool UltraCanvasDesktopShell::EndSession(SessionEnd how, std::string* error) {
    std::string reason;
    if (DesktopShellBackend::EndSession(how, reason)) return true;
    if (error) *error = reason;
    return false;
}

bool UltraCanvasDesktopShell::CanLockSession() { return DesktopShellBackend::CanLockSession(); }

bool UltraCanvasDesktopShell::LockSession(std::string* error) {
    std::string reason;
    if (DesktopShellBackend::LockSession(reason)) return true;
    if (error) *error = reason;
    return false;
}

// ===== THE DISPLAYS =====

bool UltraCanvasDesktopShell::CanOpenDisplaySettings() { return DesktopShellBackend::CanOpenDisplaySettings(); }

bool UltraCanvasDesktopShell::OpenDisplaySettings(std::string* error) {
    std::string reason;
    if (DesktopShellBackend::OpenDisplaySettings(reason)) return true;
    if (error) *error = reason;
    return false;
}

// ===== THE LOUDSPEAKER =====

namespace DesktopShellBackend {

namespace {
    std::string LowerAscii(std::string text) {
        for (char& c : text) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return text;
    }

    bool HasAny(const std::string& text, std::initializer_list<const char*> words) {
        for (const char* word : words) {
            if (text.find(word) != std::string::npos) return true;
        }
        return false;
    }

    // The word on its own: "Galaxy Buds2 Pro" has "buds", "Budster" has not.
    bool HasWord(const std::string& text, const std::string& word) {
        const auto letter = [](char c) { return c >= 'a' && c <= 'z'; };
        for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + 1)) {
            const size_t end = at + word.size();
            if ((at == 0 || !letter(text[at - 1])) && (end >= text.size() || !letter(text[end]))) return true;
        }
        return false;
    }

    // A name that says so itself, in the languages systems and makers write
    // it in ("Kopfhörer (Realtek Audio)" on a German Windows).
    bool NameIsHeadphones(const std::string& name) {
        const std::string n = LowerAscii(name);
        // "Speakers / Headphones": one output for the loudspeaker and the
        // jack, which does not say which of them is heard.
        if (HasAny(n, {"speaker/h", "speakers/h", "speaker / h", "speakers / h", "speaker + h", "speakers + h",
                       "phone/s", "phones/s", "phone / s", "phones / s"})) {
            return false;
        }
        return HasAny(n, {"headphone", "headset", "earphone", "earbud", "earplug", "ear plug", "airpod", "earpod",
                          "kopfh", "ohrh", "casque", "couteur", "auricular", "cuffie", "koptelefoon",
                          "hoofdtelefoon", "h\xC3\xB6rlur", "hovedtelefon", "hodetelefon", "kuulokke", "s\xC5\x82uchawk",
                          "sluch\xC3\xA1t", "fejhallgat", "fones de ouvido", "auscultador", "kulakl",
                          "\xD0\xBD\xD0\xB0\xD1\x83\xD1\x88\xD0\xBD\xD0\xB8\xD0\xBA",          // Russian "naushnik"
                          "\xE3\x83\x98\xE3\x83\x83\xE3\x83\x89",                              // Japanese "heddo"
                          "\xE8\x80\xB3\xE6\x9C\xBA", "\xE8\x80\xB3\xE6\xA9\x9F"})              // Chinese "erji", both scripts
               || HasWord(n, "buds");
    }
} // namespace

void DescribeAudioOutput(DesktopAudioOutput& out, const AudioOutputHints& hints) {
    const std::string port = LowerAscii(hints.port);
    const std::string form = LowerAscii(hints.formFactor);
    const std::string id = LowerAscii(hints.id);
    if (HasAny(port, {"headphone", "headset", "earpiece"})) {
        out.headphones = true;
    } else if (HasAny(port, {"speaker", "hdmi", "displayport", "iec958", "lineout"})) {
        out.headphones = false;
    } else if (form == "headphone" || form == "headset") {
        out.headphones = true;
    } else if (form == "tv" || form == "car" || form == "hifi") {
        out.headphones = false;
    } else {
        // "internal", "hands-free", nothing - and "speaker", which is what
        // the radio stick of many a headset calls itself: "Speakers (G733
        // Gaming Headset)". The name knows better.
        out.headphones = NameIsHeadphones(out.device);
    }
    out.bluetooth = LowerAscii(hints.bus) == "bluetooth" || LowerAscii(hints.api).rfind("bluez", 0) == 0 ||
                    id.rfind("bluez", 0) == 0;
}

} // namespace DesktopShellBackend

DesktopAudioOutput UltraCanvasDesktopShell::ReadAudioOutput() {
    return DesktopShellBackend::ReadAudioOutput();
}

bool UltraCanvasDesktopShell::SetAudioOutputVolume(int percent, std::string* error) {
    std::string reason;
    if (DesktopShellBackend::SetAudioOutputVolume(std::max(0, percent), reason)) return true;
    if (error) *error = reason;
    return false;
}

bool UltraCanvasDesktopShell::SetAudioOutputMuted(bool muted, std::string* error) {
    std::string reason;
    if (DesktopShellBackend::SetAudioOutputMuted(muted, reason)) return true;
    if (error) *error = reason;
    return false;
}

DesktopAudioInput UltraCanvasDesktopShell::ReadAudioInput() { return DesktopShellBackend::ReadAudioInput(); }

bool UltraCanvasDesktopShell::SetAudioInputsMuted(bool muted, std::string* error) {
    std::string reason;
    if (DesktopShellBackend::SetAudioInputsMuted(muted, reason)) return true;
    if (error) *error = reason;
    return false;
}

DesktopCameras UltraCanvasDesktopShell::ReadCameras() { return DesktopShellBackend::ReadCameras(); }

bool UltraCanvasDesktopShell::SetCamerasOff(bool off, std::string* error) {
    std::string reason;
    if (DesktopShellBackend::SetCamerasOff(off, reason)) return true;
    if (error) *error = reason;
    return false;
}

// ===== NOTICES =====

std::string UltraCanvasDesktopShell::NoticesDirectory() {
    std::string base = EnvString("XDG_RUNTIME_DIR");
    if (base.empty()) base = EnvString("XDG_CACHE_HOME");
    if (base.empty()) {
        const std::string home = HomeDirectory();
        if (!home.empty()) base = home + "/.cache";
    }
    if (base.empty()) base = ".";
    return PathToUtf8(PathFromUtf8(base) / "ultraos" / "notices");
}

bool UltraCanvasDesktopShell::PublishNotice(const std::string& application, int count,
                                            const std::string& text, DesktopNoticeKind kind) {
    if (application.empty()) return false;
    std::error_code ec;
    const fs::path dir = PathFromUtf8(NoticesDirectory());
    fs::create_directories(dir, ec);
    if (ec) return false;

    JSONValue root = JSONValue::MakeObject();
    root.Set("application", application);
    root.Set("count", count);
    root.Set("text", text);
    root.Set("updated", static_cast<int64_t>(std::time(nullptr)));
    root.Set("kind", kind == DesktopNoticeKind::TotalOfOthers ? "total-of-others" : "own");
    JSONSerializeOptions options;
    options.pretty = true;

    // Written beside the target and renamed over it, so a reader never sees
    // half a file.
    const fs::path target = dir / PathFromUtf8(NoticeFileName(application));
    const fs::path temp = dir / PathFromUtf8(NoticeFileName(application) + ".tmp");
    if (!JSON::SerializeToFile(PathToUtf8(temp), root, options)) return false;
    fs::rename(temp, target, ec);
    if (ec) {
        fs::remove(temp, ec);
        return false;
    }
    return true;
}

bool UltraCanvasDesktopShell::RemoveNotice(const std::string& application) {
    if (application.empty()) return false;
    std::error_code ec;
    const fs::path target = PathFromUtf8(NoticesDirectory()) / PathFromUtf8(NoticeFileName(application));
    return fs::remove(target, ec) && !ec;
}

std::vector<DesktopNotice> UltraCanvasDesktopShell::ReadNotices() {
    std::vector<DesktopNotice> notices;
    std::error_code ec;
    const fs::path dir = PathFromUtf8(NoticesDirectory());
    if (!fs::is_directory(dir, ec)) return notices;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        if (PathToUtf8(it->path().extension()) != ".json") continue;
        DesktopNotice notice;
        if (ReadNoticeFile(it->path(), notice)) notices.push_back(std::move(notice));
    }
    std::sort(notices.begin(), notices.end(), [](const DesktopNotice& a, const DesktopNotice& b) {
        return a.application < b.application;
    });
    return notices;
}

DesktopNotice UltraCanvasDesktopShell::ReadNotice(const std::string& application) {
    DesktopNotice notice;
    notice.application = application;
    const fs::path file = PathFromUtf8(NoticesDirectory()) / PathFromUtf8(NoticeFileName(application));
    std::error_code ec;
    if (fs::is_regular_file(file, ec)) ReadNoticeFile(file, notice);
    return notice;
}

// ===== THE MONITOR =====

struct UltraCanvasDesktopShellMonitor::Impl {
    DesktopShellBackend::MonitorState* state = nullptr;
};

UltraCanvasDesktopShellMonitor::UltraCanvasDesktopShellMonitor() : impl(std::make_unique<Impl>()) {}

UltraCanvasDesktopShellMonitor::~UltraCanvasDesktopShellMonitor() {
    Stop();
}

bool UltraCanvasDesktopShellMonitor::Start(ChangedCallback onChanged) {
    if (!onChanged) return false;
    if (running.load()) return true;
    callback = std::move(onChanged);
    impl->state = DesktopShellBackend::MonitorOpen();
    native = impl->state != nullptr;
    running.store(true);
    if (!native) return true;   // nothing to watch here; Start() still succeeds

    worker = std::thread([this]() {
        while (running.load()) {
            if (!DesktopShellBackend::MonitorWait(impl->state)) break;
            if (!running.load()) break;
            if (callback) callback();
        }
    });
    return true;
}

void UltraCanvasDesktopShellMonitor::Stop() {
    if (!running.exchange(false)) return;
    if (impl->state) DesktopShellBackend::MonitorWake(impl->state);
    if (worker.joinable()) worker.join();
    if (impl->state) {
        DesktopShellBackend::MonitorClose(impl->state);
        impl->state = nullptr;
    }
    callback = nullptr;
    native = false;
}

// ===== A SHORTCUT FOR THE WHOLE DESKTOP =====

struct UltraCanvasGlobalShortcut::Impl {
    DesktopShellBackend::ShortcutState* state = nullptr;
};

UltraCanvasGlobalShortcut::UltraCanvasGlobalShortcut() : impl(std::make_unique<Impl>()) {}

UltraCanvasGlobalShortcut::~UltraCanvasGlobalShortcut() {
    Stop();
}

bool UltraCanvasGlobalShortcut::IsSessionManaged() {
#ifdef ULTRACANVAS_DISPLAY_WAYLAND
    return true;
#else
    return false;
#endif
}

bool UltraCanvasGlobalShortcut::Start(const std::string& accelerator, PressedCallback onPressed, std::string* error) {
    return StartWith(accelerator, std::move(onPressed), error, false);
}

bool UltraCanvasGlobalShortcut::StartExclusive(const std::string& accelerator, PressedCallback onPressed,
                                               std::string* error) {
    return StartWith(accelerator, std::move(onPressed), error, true);
}

bool UltraCanvasGlobalShortcut::StartWith(const std::string& accelerator, PressedCallback onPressed,
                                          std::string* error, bool exclusive) {
    Stop();
    std::string why;
    if (!onPressed) why = "No action was given for " + accelerator + ".";
    if (why.empty()) impl->state = DesktopShellBackend::ShortcutOpen(accelerator, why, exclusive);
    if (!impl->state) {
        if (error) *error = why;
        return false;
    }
    callback = std::move(onPressed);
    running.store(true);
    worker = std::thread([this]() {
        while (running.load()) {
            if (!DesktopShellBackend::ShortcutWait(impl->state)) break;
            if (!running.load()) break;
            if (callback) callback();
        }
    });
    return true;
}

void UltraCanvasGlobalShortcut::Stop() {
    if (impl->state) DesktopShellBackend::ShortcutWake(impl->state);
    running.store(false);
    if (worker.joinable()) worker.join();
    if (impl->state) {
        DesktopShellBackend::ShortcutClose(impl->state);
        impl->state = nullptr;
    }
    callback = nullptr;
}

// ===== THE NOTIFICATION AREA =====

struct UltraCanvasTrayHost::Impl {
    DesktopShellBackend::TrayHostState* state = nullptr;
};

UltraCanvasTrayHost::UltraCanvasTrayHost() : impl(std::make_unique<Impl>()) {}

UltraCanvasTrayHost::~UltraCanvasTrayHost() {
    Stop();
}

bool UltraCanvasTrayHost::Start(ChangedCallback onChanged, std::string* error) {
    if (running.load()) return true;
    std::string why;
    if (!onChanged) why = "No action was given for the notification area's changes.";
    if (why.empty()) impl->state = DesktopShellBackend::TrayHostOpen(why);
    if (!impl->state) {
        if (error) *error = why;
        return false;
    }
    callback = std::move(onChanged);
    running.store(true);
    // The window the programs talk to belongs to the thread that makes it,
    // so it is made there; Start waits to hear whether it could be. The
    // promise lives with the thread, which may still be inside set_value
    // when Start has its answer and returns.
    std::promise<std::string> attached;
    std::future<std::string> attachResult = attached.get_future();
    worker = std::thread([this, attached = std::move(attached)]() mutable {
        std::string attachError;
        const bool ok = DesktopShellBackend::TrayHostAttach(impl->state, attachError);
        attached.set_value(ok ? std::string() : (attachError.empty() ? std::string("failed") : attachError));
        if (!ok) return;
        while (running.load()) {
            if (!DesktopShellBackend::TrayHostWait(impl->state)) break;
            if (!running.load()) break;
            if (callback) callback();
        }
    });
    const std::string attachError = attachResult.get();
    if (!attachError.empty()) {
        running.store(false);
        worker.join();
        DesktopShellBackend::TrayHostClose(impl->state);
        impl->state = nullptr;
        callback = nullptr;
        if (error) *error = attachError;
        return false;
    }
    return true;
}

void UltraCanvasTrayHost::Stop() {
    if (!running.exchange(false)) return;
    if (impl->state) DesktopShellBackend::TrayHostWake(impl->state);
    if (worker.joinable()) worker.join();
    if (impl->state) {
        DesktopShellBackend::TrayHostClose(impl->state);
        impl->state = nullptr;
    }
    callback = nullptr;
}

std::vector<DesktopTrayIcon> UltraCanvasTrayHost::ListIcons() const {
    if (!running.load() || !impl->state) return {};
    return DesktopShellBackend::TrayHostIcons(impl->state);
}

bool UltraCanvasTrayHost::Click(const std::string& id, TrayClick button) {
    if (!running.load() || !impl->state) return false;
    return DesktopShellBackend::TrayHostClick(impl->state, id, button);
}

bool UltraCanvasTrayHost::ActivateMenuItem(const std::string& id, int32_t itemId) {
    if (!running.load() || !impl->state) return false;
    return DesktopShellBackend::TrayHostMenuActivate(impl->state, id, itemId);
}

// ===== THE NUMBERS PROGRAMS PUT ON THEIR ICONS =====
// The listener is OS/Linux/UltraCanvasLinuxLauncherEntry.cpp; elsewhere
// there is nothing to hear.

#ifndef ULTRACANVAS_LAUNCHER_COUNTS_NATIVE
struct UltraCanvasLauncherCounts::Impl {};

UltraCanvasLauncherCounts::UltraCanvasLauncherCounts() : impl(std::make_unique<Impl>()) {}
UltraCanvasLauncherCounts::~UltraCanvasLauncherCounts() { Stop(); }

bool UltraCanvasLauncherCounts::Start(ChangedCallback, std::string* error) {
    if (error) *error = "Programs do not publish numbers for their icons on this system.";
    return false;
}

void UltraCanvasLauncherCounts::Stop() { running.store(false); }
std::map<std::string, int> UltraCanvasLauncherCounts::Counts() const { return {}; }
int UltraCanvasLauncherCounts::CountFor(const DesktopWindowInfo&) const { return 0; }
#endif // !ULTRACANVAS_LAUNCHER_COUNTS_NATIVE

// ===== FALLBACK BACKEND =====

// ===== EMBEDDED HOST =====
// An in-program window manager answering for the fallback (see the header).

namespace DesktopShellBackend {

    namespace {
        std::atomic<EmbeddedHost*> g_embeddedHost{nullptr};

        // What a shell monitor waits on: a count of changes.
        std::mutex g_embeddedChangeMutex;
        std::condition_variable g_embeddedChanged;
        uint64_t g_embeddedChanges = 0;
    }

    void SetEmbeddedHost(EmbeddedHost* host) {
        g_embeddedHost.store(host);
        NotifyEmbeddedChange();
    }

    EmbeddedHost* GetEmbeddedHost() { return g_embeddedHost.load(); }

    void NotifyEmbeddedChange() {
        {
            std::lock_guard<std::mutex> lock(g_embeddedChangeMutex);
            ++g_embeddedChanges;
        }
        g_embeddedChanged.notify_all();
    }

    // ===== WHAT A MONITOR IS CALLED, AND HOW LARGE IT IS =====

    namespace {
        // An EDID's base block: 128 bytes behind a fixed header, whose last
        // part is four descriptors of 18 bytes at 54.
        constexpr size_t kFirstDescriptor = 54, kDescriptor = 18;

        bool IsEdid(const unsigned char* edid, size_t size) {
            constexpr size_t kBlock = 128;
            constexpr unsigned char kHeader[8] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};
            return edid && size >= kBlock && std::memcmp(edid, kHeader, sizeof(kHeader)) == 0;
        }
    }

    std::string MonitorModelFromEdid(const unsigned char* edid, size_t size) {
        // A descriptor that starts with three zeros is no video mode but says
        // in its fourth byte what it is.
        constexpr size_t kText = 5;
        constexpr unsigned char kMonitorName = 0xFC;
        if (!IsEdid(edid, size)) return "";
        for (int i = 0; i < 4; ++i) {
            const unsigned char* descriptor = edid + kFirstDescriptor + static_cast<size_t>(i) * kDescriptor;
            if (descriptor[0] != 0 || descriptor[1] != 0 || descriptor[2] != 0 || descriptor[3] != kMonitorName) continue;
            // Up to 13 characters, a line feed after a shorter one, then spaces.
            std::string name;
            for (size_t at = kText; at < kDescriptor && descriptor[at] != '\n' && descriptor[at] != 0; ++at) {
                if (descriptor[at] >= 0x20 && descriptor[at] < 0x7F) name += static_cast<char>(descriptor[at]);
            }
            const size_t first = name.find_first_not_of(' ');
            if (first == std::string::npos) continue;
            return name.substr(first, name.find_last_not_of(' ') - first + 1);
        }
        return "";
    }

    bool MonitorSizeFromEdid(const unsigned char* edid, size_t size, int& widthMillimetres, int& heightMillimetres) {
        widthMillimetres = heightMillimetres = 0;
        if (!IsEdid(edid, size)) return false;
        // Twice: in whole centimetres at 21 and 22 - where a single 0 makes
        // the other an aspect ratio, and two say "none" - and in millimetres
        // in the first video mode, the monitor's own resolution: 12 bits
        // each, the upper four of both in one byte.
        const bool measured = edid[21] != 0 && edid[22] != 0;
        const int coarseWidth = measured ? edid[21] * 10 : 0;
        const int coarseHeight = measured ? edid[22] * 10 : 0;
        const unsigned char* mode = edid + kFirstDescriptor;
        const bool isMode = mode[0] != 0 || mode[1] != 0;   // its pixel clock
        const int fineWidth = isMode ? mode[12] | (mode[14] & 0xF0) << 4 : 0;
        const int fineHeight = isMode ? mode[13] | (mode[14] & 0x0F) << 8 : 0;
        // Some write centimetres, or another model's size, into the mode:
        // the millimetres count where they are the centimetres' size.
        constexpr int kRounding = 10;
        const bool agree = std::abs(fineWidth - coarseWidth) <= kRounding && std::abs(fineHeight - coarseHeight) <= kRounding;
        const bool fine = fineWidth > 0 && fineHeight > 0 && (agree || !measured);
        widthMillimetres = fine ? fineWidth : coarseWidth;
        heightMillimetres = fine ? fineHeight : coarseHeight;
        return widthMillimetres > 0 && heightMillimetres > 0;
    }

    void SetMonitorSize(DesktopScreenInfo& screen, int widthMillimetres, int heightMillimetres, double inventedDpi) {
        screen.widthMillimetres = screen.heightMillimetres = 0;
        if (widthMillimetres <= 0 || heightMillimetres <= 0) return;
        // The monitor tells the size it was built with; a picture turned by
        // 90 degrees has it turned.
        if ((widthMillimetres > heightMillimetres) != (screen.width > screen.height)) {
            std::swap(widthMillimetres, heightMillimetres);
        }
        const int longer = std::max(widthMillimetres, heightMillimetres);
        const int shorter = std::min(widthMillimetres, heightMillimetres);
        // 16:9 and 16:10 written as a size, in centimetres or millimetres:
        // what televisions send, and no monitor measures.
        for (const int unit : {1, 10, 100}) {
            if (longer == 16 * unit && (shorter == 9 * unit || shorter == 10 * unit)) return;
        }
        if (inventedDpi > 0) {
            // To the millimetre the picture at that resolution, in the
            // units of the list or in pixels.
            const auto invented = [&](double scale) {
                constexpr double kMillimetresPerInch = 25.4, kRounding = 1.0;
                const auto size = [&](int units) { return units * scale * kMillimetresPerInch / inventedDpi; };
                return std::abs(size(screen.width) - widthMillimetres) <= kRounding &&
                       std::abs(size(screen.height) - heightMillimetres) <= kRounding;
            };
            if (invented(1.0) || invented(screen.scale)) return;
        }
        screen.widthMillimetres = widthMillimetres;
        screen.heightMillimetres = heightMillimetres;
    }

    std::string MonitorModelFromMakeAndModel(const std::string& make, const std::string& model) {
        const auto known = [](const std::string& text) {
            std::string lower;
            for (const char c : text) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return !lower.empty() && lower != "unknown" && lower != "(null)";
        };
        // "0x40F5": the product code, where the monitor gave no name.
        if (known(model) && model.rfind("0x", 0) != 0) return model;
        return known(make) ? make : std::string();
    }

    bool IsBuiltInConnection(const std::string& connection) {
        for (const std::string kind : {"edp", "lvds", "dsi"}) {
            if (connection.size() < kind.size()) continue;
            bool same = true;
            for (size_t i = 0; i < kind.size() && same; ++i) {
                same = std::tolower(static_cast<unsigned char>(connection[i])) == kind[i];
            }
            // "eDP-1", "eDP1", "LVDS" - not a word that only begins like one.
            if (same && (connection.size() == kind.size() ||
                         !std::isalpha(static_cast<unsigned char>(connection[kind.size()])))) {
                return true;
            }
        }
        return false;
    }

} // namespace DesktopShellBackend

#ifndef ULTRACANVAS_DESKTOPSHELL_NATIVE
namespace DesktopShellBackend {

    std::string BackendName() {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->Name();
        return "null";
    }
    bool IsAvailable() { return GetEmbeddedHost() != nullptr; }

    std::vector<DesktopWindowInfo> ListWindows() {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->ListWindows();
        return {};
    }
    uint64_t GetActiveWindow() {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->GetActiveWindow();
        return 0;
    }
    bool ActivateWindow(uint64_t id) {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->ActivateWindow(id);
        return false;
    }
    bool MinimizeWindow(uint64_t id) {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->MinimizeWindow(id);
        return false;
    }
    bool CloseWindow(uint64_t id) {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->CloseWindow(id);
        return false;
    }
    bool GetWindowBounds(uint64_t id, int& x, int& y, int& width, int& height) {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->GetWindowBounds(id, x, y, width, height);
        return false;
    }
    bool MoveWindowTo(uint64_t id, int x, int y) {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->MoveWindowTo(id, x, y);
        return false;
    }
    bool KillProcess(int, std::string& error) {
        error = "Programs are not ended from here on this platform yet.";
        return false;
    }
    int  GetVirtualDesktopCount() { return 0; }
    int  GetCurrentVirtualDesktop() { return -1; }
    bool SetCurrentVirtualDesktop(int) { return false; }
    bool SetVirtualDesktopCount(int) { return false; }
    bool MoveWindowToVirtualDesktop(uint64_t, int) { return false; }

#ifndef ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS
    bool GetScreenSize(int& width, int& height) {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->GetScreenSize(width, height);
        return false;
    }
    std::vector<DesktopScreenInfo> ListScreens() {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->ListScreens();
        return {};
    }
    bool GetPointerPosition(int& x, int& y) {
        x = y = 0;
        return false;
    }
#endif // !ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS
    bool ReserveScreenEdges(uint64_t id, int left, int right, int top, int bottom) {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->ReserveScreenEdges(id, left, right, top, bottom);
        return false;
    }
#ifndef ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE
    bool CaptureScreen(const std::string&, std::string& error) {
        error = "Screenshots are not available on this platform yet.";
        return false;
    }
    bool CaptureScreenImage(DesktopScreenImage& out, std::string& error) {
        out = DesktopScreenImage();
        error = "Screenshots are not available on this platform yet.";
        return false;
    }
    bool CaptureScreenArea(int, int, int, int, DesktopScreenImage& out, std::string& error, bool) {
        out = DesktopScreenImage();
        error = "Screenshots are not available on this platform yet.";
        return false;
    }
    bool CanCapturePointer() { return false; }
#endif // !ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE
    bool CaptureWindowImage(uint64_t, DesktopScreenImage& out, std::string& error) {
        out = DesktopScreenImage();
        error = "Window pictures are not available on this platform yet.";
        return false;
    }
    uint64_t ShowWindowThumbnail(uint64_t, uint64_t, int, int, int, int) { return 0; }
    void HideWindowThumbnail(uint64_t) {}
    bool KeepMinimizedWindowsHidden() { return false; }

#ifndef ULTRACANVAS_DESKTOPSHELL_NATIVE_APPLICATIONS
    bool ListNativeApplications(int iconSize, std::vector<UCDesktopEntry>& out) {
        if (EmbeddedHost* host = GetEmbeddedHost()) return host->ListApplications(iconSize, out);
        return false;
    }
    bool LaunchShortcut(const std::string& shortcutPath, std::string& error) {
        if (EmbeddedHost* host = GetEmbeddedHost()) {
            if (host->LaunchShortcut(shortcutPath, error)) return true;
            if (!error.empty()) return false;
        }
        return FileAssociations::OpenWithDefaultApplication({shortcutPath}, error);
    }
#endif
    bool LaunchPackagedApplication(const std::string&, std::string& error) {
        error = "Microsoft Store applications run on Windows only.";
        return false;
    }

    bool CanReplaceSystemDesktop(DesktopReplacement) { return false; }
    DesktopReplacement GetSystemDesktopReplacement() { return DesktopReplacement::Off; }
    bool ReplaceSystemDesktop(const std::string&, const std::vector<std::string>&, DesktopReplacement,
                              std::string& error) {
        error = "This platform has no switch for which desktop a session starts.";
        return false;
    }
    bool RestoreSystemDesktop(std::string&) { return true; }   // nothing was ever replaced
    bool IsSystemDesktopRunning() { return true; }              // whatever runs is the system's
    std::string SystemDesktopSwitchUnavailableReason(DesktopReplacement) { return {}; }   // there is no switch

    bool CanEndSession() { return false; }
    bool EndSession(SessionEnd, std::string& error) {
        error = "Signing out, restarting and shutting down are not available on this platform yet.";
        return false;
    }
    bool CanLockSession() { return false; }
    bool LockSession(std::string& error) {
        error = "Locking the screen is not available on this platform yet.";
        return false;
    }

    // macOS has no window-list backend, but its System Settings opens on the
    // Displays pane through `open` and the pane's URL.
#if defined(__APPLE__)
    bool CanOpenDisplaySettings() { return !UltraCanvasDesktopShell::FindProgram("/usr/bin/open").empty(); }
    bool OpenDisplaySettings(std::string& error) {
        if (UltraCanvasDesktopShell::LaunchProgram(
                    "/usr/bin/open", {"x-apple.systempreferences:com.apple.Displays-Settings.extension"}, &error)) {
            return true;
        }
        if (error.empty()) error = "System Settings did not open.";
        return false;
    }
#else
    bool CanOpenDisplaySettings() { return false; }
    bool OpenDisplaySettings(std::string& error) {
        error = "Display settings are not available on this platform yet.";
        return false;
    }
#endif

    DesktopAudioOutput ReadAudioOutput() {
        DesktopAudioOutput out;
        out.error = "The loudspeaker's volume is not read on this platform yet.";
        return out;
    }
    bool SetAudioOutputVolume(int, std::string& error) {
        error = "The loudspeaker's volume is not set on this platform yet.";
        return false;
    }
    bool SetAudioOutputMuted(bool, std::string& error) {
        error = "The loudspeaker's volume is not set on this platform yet.";
        return false;
    }
    DesktopAudioInput ReadAudioInput() {
        DesktopAudioInput out;
        out.error = "The microphones are not switched on this platform yet.";
        return out;
    }
    bool SetAudioInputsMuted(bool, std::string& error) {
        error = "The microphones are not switched on this platform yet.";
        return false;
    }
    DesktopCameras ReadCameras() {
        DesktopCameras out;
        out.error = "The cameras are not switched on this platform yet.";
        return out;
    }
    bool SetCamerasOff(bool, std::string& error) {
        error = "The cameras are not switched on this platform yet.";
        return false;
    }

    void ReadDeviceActivity(DesktopDeviceActivity& activity) {
        activity.warnings.push_back(
            "Camera, microphone, speaker, battery and keyboard state are not read on this platform yet.");
    }

    // With an embedded host a monitor wakes on each change it reports;
    // without one there is nothing to watch.
    struct MonitorState {
        uint64_t seen = 0;
        bool stop = false;
    };
    MonitorState* MonitorOpen() {
        if (!GetEmbeddedHost()) return nullptr;
        auto* state = new MonitorState();
        std::lock_guard<std::mutex> lock(g_embeddedChangeMutex);
        state->seen = g_embeddedChanges;
        return state;
    }
    bool MonitorWait(MonitorState* state) {
        if (!state) return false;
        std::unique_lock<std::mutex> lock(g_embeddedChangeMutex);
        g_embeddedChanged.wait(lock, [state]() { return state->stop || g_embeddedChanges != state->seen; });
        if (state->stop) return false;
        state->seen = g_embeddedChanges;
        return true;
    }
    void MonitorWake(MonitorState* state) {
        if (!state) return;
        {
            std::lock_guard<std::mutex> lock(g_embeddedChangeMutex);
            state->stop = true;
        }
        g_embeddedChanged.notify_all();
    }
    void MonitorClose(MonitorState* state) { delete state; }

    struct ShortcutState {};
    ShortcutState* ShortcutOpen(const std::string& accelerator, std::string& error, bool /*exclusive*/) {
        error = "Shortcuts for the whole desktop (" + accelerator + ") are not available on this platform yet.";
        return nullptr;
    }
    bool ShortcutWait(ShortcutState*) { return false; }
    void ShortcutWake(ShortcutState*) {}
    void ShortcutClose(ShortcutState*) {}

    struct TrayHostState {};
    TrayHostState* TrayHostOpen(std::string& error) {
        error = "This platform has no notification area to host.";
        return nullptr;
    }
    bool TrayHostAttach(TrayHostState*, std::string&) { return false; }
    bool TrayHostWait(TrayHostState*) { return false; }
    void TrayHostWake(TrayHostState*) {}
    void TrayHostClose(TrayHostState*) {}
    std::vector<DesktopTrayIcon> TrayHostIcons(TrayHostState*) { return {}; }
    bool TrayHostClick(TrayHostState*, const std::string&, TrayClick) { return false; }
    bool TrayHostMenuActivate(TrayHostState*, const std::string&, int32_t) { return false; }

} // namespace DesktopShellBackend
#endif // !ULTRACANVAS_DESKTOPSHELL_NATIVE

} // namespace UltraCanvas
