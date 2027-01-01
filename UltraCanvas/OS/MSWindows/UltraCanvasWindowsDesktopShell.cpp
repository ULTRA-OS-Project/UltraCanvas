// OS/MSWindows/UltraCanvasWindowsDesktopShell.cpp
// The Win32 backend of UltraCanvasDesktopShell - what the desktop shell
// module answers on Windows, whether Explorer runs beside UltraDesktop or
// UltraDesktop is the shell:
//
//   - Windows: EnumWindows, filtered the way Explorer's taskbar filters
//     (visible, unowned or WS_EX_APPWINDOW, not a tool window). appClass is
//     the executable's name ("firefox", "UltraFiler"), the closest Windows
//     has to WM_CLASS; for a Microsoft Store application it is the program
//     behind the ApplicationFrameHost frame. The icon is the executable's,
//     extracted once into a PNG cache; a Store or packaged application's
//     (its AppUserModelID, from the window or its process) is the one the
//     Start menu shows, from the shell's Applications folder.
//   - Virtual desktops: their order and the current one as Explorer records
//     them in the registry (VirtualDesktopIDs, CurrentVirtualDesktop - read
//     by tools such as PowerToys, since Windows has no documented call for
//     either), a window's desktop through IVirtualDesktopManager. Windows
//     moves the user between desktops only on its own shortcut, so switching
//     sends Ctrl+Win+Left/Right; adding or removing desktops, and moving
//     another program's window, have no call at all and answer false.
//   - Screen edges: an appbar per reserved edge (SHAppBarMessage) while
//     Explorer's taskbar runs, and the work area itself (SPI_SETWORKAREA)
//     when UltraDesktop is the shell and nobody else keeps it.
//   - Screenshot: BitBlt of the whole virtual screen into a 32-bit DIB, whose
//     rows are already the B, G, R, unused layout DesktopScreenImage holds.
//   - Devices: the camera from the consent store Windows' own privacy
//     indicator reads, microphone and speaker from the Core Audio sessions
//     that are running, the battery from GetSystemPowerStatus, the keyboard
//     layout from the foreground window's thread.
//   - Monitor: WinEvent hooks (shown, hidden, foreground, minimized, cloaked)
//     and a registry notification for the desktop count, on the monitor's
//     own thread, which pumps its messages in MsgWaitForMultipleObjectsEx.
//   - Global shortcut: RegisterHotKey on the shortcut's thread. Explorer
//     keeps most Win-key combinations for itself (Win+V among them), so
//     those are reported as taken while it runs. "Super" alone is a tap of
//     the Win key, seen through a low-level keyboard hook on that thread.
//     An exclusive shortcut (StartExclusive) registers no hot key: the same
//     kind of hook swallows the key, so even one the system keeps (Print
//     Screen for the Snipping Tool) reaches only this program.
//   - Applications: the Start menu's shortcuts, the user's and the
//     machine's, named as the Start menu names them (desktop.ini) and
//     launched by opening the shortcut, as Explorer does; and the Microsoft
//     Store applications from the shell's Applications folder, launched
//     through IApplicationActivationManager.
//   - In place of the system's desktop, beside Explorer: a value under the
//     user's Run key starts the desktop at sign-in, and Explorer's taskbar
//     is set to hide itself; the taskbar's state before is kept and given
//     back on the way back. Explorer keeps running beside it.
//   - Instead of Explorer: the account's own shell setting (Winlogon's
//     Shell under HKEY_CURRENT_USER, which sign-in reads before the
//     machine's) names UltraCanvasShellGuard with the desktop after it; the
//     guard is what keeps a failing desktop from leaving the screen empty
//     (OS/MSWindows/ShellGuard/).
//   - The notification area, when the desktop is the shell: Shell_TrayWnd,
//     the window every program's Shell_NotifyIcon talks to
//     (UltraCanvasWindowsTrayHost.cpp).
//   - The end of the session: ExitWindowsEx; the lock: LockWorkStation.
//   - The loudspeaker: the default render endpoint's IAudioEndpointVolume.
// Version: 1.20.0 - CaptureScreenArea with the mouse pointer (DrawIconEx); ReadAudioInput and
//                  SetAudioInputsMuted: every microphone off and on; ReadCameras and SetCamerasOff:
//                  the person's privacy setting for cameras
// Version: 1.19.0 - ReadAudioOutput says whether it is a headset (the endpoint's form factor) and whether
//                  it is connected by Bluetooth (the sound card behind it)
// Version: 1.18.0 - ListScreens says how large a monitor is: its EDID, which Windows keeps in the registry
// Version: 1.17.0 - ListScreens says what a monitor is called ("DELL U2720Q") and whether it is the
//                  computer's own panel: the display configuration (QueryDisplayConfig)
// Version: 1.16.0 - ReserveScreenEdges reserves on the monitor the window is on, not always on the
//                  primary; ListScreens gives each monitor its device's name ("DISPLAY2")
// Version: 1.15.2 - every reason a call fails with goes through Tr / TrF
// Version: 1.15.1 - the reason an MSIX copy cannot switch desktops goes through Tr
// Version: 1.15.0 - DesktopReplacement::Instead only where Windows has a host
//                  for its Store applications without Explorer
//                  (ShellAppRuntime.exe, Windows 11): refused with the reason
//                  elsewhere, which SystemDesktopSwitchUnavailableReason(how)
//                  gives; an account that already runs instead keeps doing so
// Version: 1.14.0 - LaunchPackagedApplication fails with the reason for a
//                  Store application whose frame nobody would draw (no one
//                  at the shell window, and its manifest makes it no desktop
//                  program), instead of reporting a start that shows nothing
// Version: 1.13.0 - LaunchPackageProgram: from an MSIX package a program of the
//                  package starts as the application the manifest declares for it
// Version: 1.13.0 - CanOpenDisplaySettings is false, and OpenDisplaySettings
//                  fails with the reason, while no one holds the session's
//                  shell window: Settings is a Store application, which
//                  then never shows (Win32::StoreApplicationsCanShow)
// Version: 1.12.0 - the battery's time to empty (SYSTEM_POWER_STATUS::BatteryLifeTime)
// Version: 1.11.1 - the loudspeaker's messages go through Tr
// Version: 1.11.0 - GetPointerPosition (GetCursorPos)
// Version: 1.10.0 - ShowWindowThumbnail / HideWindowThumbnail: DWM live thumbnails (DwmRegisterThumbnail)
// Version: 1.9.0 - the exclusive global shortcut: a low-level hook that swallows the key (StartExclusive)
// Version: 1.8.0 - OpenDisplaySettings: Settings > Display (ms-settings:display)
// Version: 1.7.0 - CaptureWindowImage (PrintWindow with the full content);
//                  DesktopWindowInfo::appUserModelId from the window or its
//                  process, and the icon and name of a Store application or a
//                  frame (Calculator, Settings, WhatsApp) from the shell's
//                  Applications folder
// Version: 1.6.0 - CaptureScreenArea: one rectangle of the virtual screen (a BitBlt of
//                  that much); DesktopScreenImage::x / y carry the virtual screen's origin
// Version: 1.5.0 - LockSession; the loudspeaker's volume (ReadAudioOutput,
//                  SetAudioOutputVolume, SetAudioOutputMuted)
// Version: 1.4.0 - no desktop switch from an MSIX package: its registry
//                  writes are the package's own (UltraCanvasWindowsPackage.h)
// Version: 1.3.0 - Microsoft Store applications (ListPackagedApplications,
//                  LaunchPackagedApplication); "Super" alone, a tap of the
//                  Win key
// Version: 1.2.0 - DesktopReplacement::Instead, EndSession, LaunchShortcut;
//                  our own Shell_TrayWnd is not Explorer's taskbar
// Version: 1.1.0 - ReplaceSystemDesktop / RestoreSystemDesktop
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

// IVirtualDesktopManager, DWMWA_CLOAKED and the cloaking events are declared
// for Windows 10 headers. Raise the floor before any Windows header is pulled
// in, keeping NTDDI_VERSION consistent with it as the SDK derives it; nothing
// below is linked that an older Windows lacks - the calls answer "no" there.
#if !defined(_WIN32_WINNT) || _WIN32_WINNT < 0x0A00
#  undef _WIN32_WINNT
#  define _WIN32_WINNT 0x0A00
#endif
#if !defined(NTDDI_VERSION) || (NTDDI_VERSION >> 16) < _WIN32_WINNT
#  undef NTDDI_VERSION
#  define NTDDI_VERSION (_WIN32_WINNT << 16)
#endif

#include "UltraCanvasDesktopShellBackend.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCanvasDiskCache.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasNativeFileIcons.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasShellLink.h"
#include "UltraCanvasLaunchScreen.h"    // LeaveLaunchScreenForNextStart
#include "UltraCanvasUtils.h"           // LaunchDetachedProcess
#include "UltraCanvasWindowsDesktopShellInternal.h"
#include "UltraCanvasWindowsPackage.h"
#include "UltraCanvasWindowsIcons.h"

#include <windows.h>
#include <audiopolicy.h>
#include <cfgmgr32.h>   // the cameras
#include <dwmapi.h>
#include <devicetopology.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <propsys.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>     // SHGetKnownFolderItem
#include <shlwapi.h>    // SHLoadIndirectString
#include <shobjidl.h>   // IVirtualDesktopManager, IApplicationActivationManager

#include <cairo/cairo.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <new>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace UltraCanvas {
namespace DesktopShellBackend {

namespace {

    // ===== STRINGS, HANDLES, COM =====

    std::wstring Widen(const std::string& utf8) {
        return PathUtf8Detail::Utf8ToUtf16<std::wstring>(utf8);
    }

    std::string Narrow(const std::wstring& wide) {
        return PathUtf8Detail::Utf16ToUtf8(wide);
    }

    HWND ToHwnd(uint64_t id) {
        return reinterpret_cast<HWND>(static_cast<uintptr_t>(id));
    }

    uint64_t ToId(HWND hwnd) {
        return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(hwnd));
    }

    std::wstring LowerCase(std::wstring text) {
        for (wchar_t& c : text) c = static_cast<wchar_t>(std::towlower(c));
        return text;
    }

    std::string LowerAscii(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    }

    // "C:\Program Files\App\App.exe" -> "App.exe" / "App", on the wide
    // string itself: no path object, no code page.
    std::wstring FileNameOf(const std::wstring& path) {
        const size_t slash = path.find_last_of(L"\\/");
        return slash == std::wstring::npos ? path : path.substr(slash + 1);
    }

    std::wstring StemOf(const std::wstring& path) {
        const std::wstring name = FileNameOf(path);
        const size_t dot = name.find_last_of(L'.');
        return dot == std::wstring::npos || dot == 0 ? name : name.substr(0, dot);
    }

    std::wstring ExtensionOf(const std::wstring& path) {
        const std::wstring name = FileNameOf(path);
        const size_t dot = name.find_last_of(L'.');
        return dot == std::wstring::npos ? std::wstring() : LowerCase(name.substr(dot));
    }

    // COM for the length of one call. The UI thread is already in an
    // apartment (RPC_E_CHANGED_MODE, or S_FALSE): fine for everything here,
    // and only a join this scope made is balanced.
    struct ComScope {
        bool joined = false;
        ComScope() {
            const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            joined = (hr == S_OK || hr == S_FALSE);
        }
        ~ComScope() {
            if (joined) CoUninitialize();
        }
        ComScope(const ComScope&) = delete;
        ComScope& operator=(const ComScope&) = delete;
    };

    template <typename T>
    void Release(T*& object) {
        if (object) object->Release();
        object = nullptr;
    }

    // Not every SDK carries the class ids below in its uuid library; they are
    // the documented values.
    const CLSID kClsidVirtualDesktopManager =
        {0xAA509086, 0x5CA9, 0x4C25, {0x8F, 0x95, 0x58, 0x9D, 0x3C, 0x07, 0xB4, 0x8A}};
    const CLSID kClsidMMDeviceEnumerator =
        {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
    const CLSID kClsidApplicationActivationManager =
        {0x45BA127D, 0x10A8, 0x46EA, {0x8A, 0xB7, 0x56, 0xEA, 0x90, 0x78, 0x94, 0x3C}};
    const GUID kFolderIdAppsFolder =
        {0x1E87508D, 0x89C2, 0x42F0, {0x8A, 0x7E, 0x64, 0x5A, 0x0F, 0x50, 0xCA, 0x58}};
    const GUID kBhidEnumItems =
        {0x94F60519, 0x2850, 0x4924, {0xAA, 0x5A, 0xD1, 0x5E, 0x84, 0x86, 0x80, 0x39}};
    // PKEY_Device_FriendlyName, whose header defines it only under INITGUID.
    const PROPERTYKEY kKeyDeviceFriendlyName =
        {{0xA45C254E, 0xDF1C, 0x4EFD, {0x80, 0x20, 0x67, 0xD1, 0x46, 0xA8, 0x50, 0xE0}}, 14};
    // PKEY_AudioEndpoint_FormFactor and PKEY_Device_InstanceId, for the same reason.
    const PROPERTYKEY kKeyEndpointFormFactor =
        {{0x1DA5D803, 0xD492, 0x4EDD, {0x8C, 0x23, 0xE0, 0xC0, 0xFF, 0xEE, 0x7F, 0x0E}}, 0};
    const PROPERTYKEY kKeyDeviceInstanceId =
        {{0x78C34FC8, 0x104A, 0x4ACA, {0x9E, 0xA4, 0x52, 0x4D, 0x52, 0x99, 0x6E, 0x57}}, 256};

    // ===== THE PNG CACHE FOR ICONS =====
    // The taskbar and the app starter draw image files. An executable's or a
    // shortcut's icon is extracted once into the "desktop-icons" folder of
    // the disk cache (%LOCALAPPDATA%\UltraCanvas) and kept there, stamped on
    // every use and swept by the shared disk-cache rule, so an uninstalled
    // program's PNG goes in time.

    std::string HashKey(const std::string& text) {
        uint64_t hash = 1469598103934665603ull;          // FNV-1a, 64 bit
        for (unsigned char c : text) {
            hash ^= static_cast<uint64_t>(std::tolower(c));
            hash *= 1099511628211ull;
        }
        char buffer[17] = {};
        std::snprintf(buffer, sizeof buffer, "%016llx", static_cast<unsigned long long>(hash));
        return buffer;
    }

    std::string IconCacheDirectory() {
        const std::string dir = DiskCache::Directory("desktop-icons");
        if (dir.empty()) return dir;
        static std::once_flag sweepOnce;
        std::call_once(sweepOnce, [dir]() { DiskCache::Sweep(dir, {".png", ".tmp"}); });
        return dir;
    }

    // The PNG for `key`, made by `make` when it is not cached yet; "" when
    // there is no cache or nothing to draw.
    template <typename Make>
    std::string CachedIconFile(const std::string& key, Make make) {
        const std::string dir = IconCacheDirectory();
        if (dir.empty()) return {};
        const std::string path = PathToUtf8(PathFromUtf8(dir) / PathFromUtf8(HashKey(key) + ".png"));
        std::error_code ec;
        if (fs::exists(PathFromUtf8(path), ec)) {
            DiskCache::Touch(path);
            return path;
        }
        const std::shared_ptr<UCPixmap> pixmap = make();
        if (!pixmap || !pixmap->IsValid()) return {};
        return WindowsIcons::WriteSurfacePng(pixmap->GetSurface(), path) ? path : std::string();
    }

    // The icon of an executable, by its path. Remembered for the process as
    // well, since the window list asks for the same few programs on every
    // change.
    std::string ExecutableIconFile(const std::wstring& exePath) {
        if (exePath.empty()) return {};
        static std::mutex mutex;
        static std::map<std::wstring, std::string> known;
        const std::wstring key = LowerCase(exePath);
        {
            std::lock_guard<std::mutex> lock(mutex);
            auto it = known.find(key);
            if (it != known.end()) return it->second;
        }
        const std::string file = CachedIconFile("exe|" + Narrow(key) + "|48", [&exePath]() {
            return WindowsIcons::LoadIconResourcePixmap(exePath, 0, 48);
        });
        std::lock_guard<std::mutex> lock(mutex);
        known[key] = file;
        return file;
    }

    // ===== ONE WINDOW =====

    // The title as the window manager keeps it. InternalGetWindowText never
    // sends WM_GETTEXT, so a hung program - or this program's own UI thread,
    // when the list is read from another - cannot block the caller.
    std::string WindowTitle(HWND hwnd) {
        wchar_t buffer[512];
        const int n = InternalGetWindowText(hwnd, buffer, static_cast<int>(std::size(buffer)));
        return n > 0 ? Narrow(std::wstring(buffer, static_cast<size_t>(n))) : std::string();
    }

    std::wstring WindowClassName(HWND hwnd) {
        wchar_t buffer[256];
        const int n = GetClassNameW(hwnd, buffer, static_cast<int>(std::size(buffer)));
        return n > 0 ? std::wstring(buffer, static_cast<size_t>(n)) : std::wstring();
    }

    // The executable a process runs. PROCESS_QUERY_LIMITED_INFORMATION is
    // granted for elevated processes too; only protected ones refuse.
    std::wstring ProcessImagePath(DWORD pid) {
        if (pid == 0) return {};
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!process) return {};
        wchar_t buffer[MAX_PATH * 4];
        DWORD size = static_cast<DWORD>(std::size(buffer));
        std::wstring path;
        if (QueryFullProcessImageNameW(process, 0, buffer, &size)) path.assign(buffer, size);
        CloseHandle(process);
        return path;
    }

    struct HostedSearch {
        DWORD framePid = 0;
        DWORD found = 0;
    };

    BOOL CALLBACK FindHostedProcess(HWND child, LPARAM param) {
        auto* search = reinterpret_cast<HostedSearch*>(param);
        DWORD pid = 0;
        GetWindowThreadProcessId(child, &pid);
        if (pid != 0 && pid != search->framePid) {
            search->found = pid;
            return FALSE;
        }
        return TRUE;
    }

    // A Microsoft Store application's window is a frame ApplicationFrameHost
    // draws; the application is the process behind the core window inside.
    DWORD HostedApplicationProcess(HWND frame, DWORD framePid) {
        HostedSearch search;
        search.framePid = framePid;
        EnumChildWindows(frame, FindHostedProcess, reinterpret_cast<LPARAM>(&search));
        return search.found;
    }

    // What Explorer's taskbar shows: a window that asks to be there
    // (WS_EX_APPWINDOW), else one that is no tool window, takes activation
    // and has no owner.
    bool BelongsInTaskbar(HWND hwnd, LONG_PTR exStyle) {
        if (exStyle & WS_EX_APPWINDOW) return true;
        if (exStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false;
        return GetWindow(hwnd, GW_OWNER) == nullptr;
    }

    // The shell's own windows: the desktop, its wallpaper layer, the
    // taskbars. Listed, but never taskbar material.
    bool IsShellWindow(HWND hwnd, const std::wstring& className) {
        return hwnd == GetShellWindow() || className == L"Progman" || className == L"WorkerW" ||
               className == L"Shell_TrayWnd" || className == L"Shell_SecondaryTrayWnd";
    }

    DWORD CloakedState(HWND hwnd) {
        DWORD cloaked = 0;
        if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked)))) return 0;
        return cloaked;
    }

    // ===== VIRTUAL DESKTOPS =====
    // Windows documents no call for the list of desktops or for the current
    // one. Explorer persists both in the registry - the list in order as
    // VirtualDesktopIDs (16-byte GUIDs back to back), the current one as
    // CurrentVirtualDesktop beside it on Windows 11 and under the session's
    // own key on Windows 10 - and that is what is read here, as PowerToys
    // does. Neither value exists until a second desktop was ever made, which
    // is read as the one desktop there is.

    constexpr wchar_t kExplorerKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer";
    constexpr wchar_t kVirtualDesktopsKey[] =
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops";

    bool ReadBinaryValue(const std::wstring& subKey, const wchar_t* name, std::vector<BYTE>& out) {
        DWORD size = 0;
        if (RegGetValueW(HKEY_CURRENT_USER, subKey.c_str(), name, RRF_RT_REG_BINARY, nullptr, nullptr, &size) !=
                ERROR_SUCCESS || size == 0)
            return false;
        out.resize(size);
        if (RegGetValueW(HKEY_CURRENT_USER, subKey.c_str(), name, RRF_RT_REG_BINARY, nullptr, out.data(), &size) !=
                ERROR_SUCCESS)
            return false;
        out.resize(size);
        return true;
    }

    struct VirtualDesktopLayout {
        std::vector<GUID> ids;      // in Task View's order; empty = one desktop
        int current = 0;

        int Count() const { return ids.empty() ? 1 : static_cast<int>(ids.size()); }
        int IndexOf(const GUID& id) const {
            for (size_t i = 0; i < ids.size(); ++i) {
                if (IsEqualGUID(ids[i], id)) return static_cast<int>(i);
            }
            return -1;
        }
    };

    VirtualDesktopLayout ReadVirtualDesktops() {
        VirtualDesktopLayout layout;
        std::vector<BYTE> bytes;
        if (ReadBinaryValue(kVirtualDesktopsKey, L"VirtualDesktopIDs", bytes)) {
            for (size_t at = 0; at + sizeof(GUID) <= bytes.size(); at += sizeof(GUID)) {
                GUID id;
                std::memcpy(&id, bytes.data() + at, sizeof(GUID));
                layout.ids.push_back(id);
            }
        }
        if (layout.ids.empty()) return layout;

        bool found = ReadBinaryValue(kVirtualDesktopsKey, L"CurrentVirtualDesktop", bytes) &&
                     bytes.size() >= sizeof(GUID);
        if (!found) {
            DWORD session = 0;
            if (ProcessIdToSessionId(GetCurrentProcessId(), &session)) {
                const std::wstring sessionKey = std::wstring(kExplorerKey) + L"\\SessionInfo\\" +
                                                std::to_wstring(session) + L"\\VirtualDesktops";
                found = ReadBinaryValue(sessionKey, L"CurrentVirtualDesktop", bytes) &&
                        bytes.size() >= sizeof(GUID);
            }
        }
        if (found) {
            GUID current;
            std::memcpy(&current, bytes.data(), sizeof(GUID));
            layout.current = std::max(0, layout.IndexOf(current));
        }
        return layout;
    }

    IVirtualDesktopManager* CreateVirtualDesktopManager() {
        IVirtualDesktopManager* manager = nullptr;
        if (FAILED(CoCreateInstance(kClsidVirtualDesktopManager, nullptr, CLSCTX_ALL,
                                    __uuidof(IVirtualDesktopManager), reinterpret_cast<void**>(&manager))))
            return nullptr;
        return manager;
    }

    // Keys pressed and let go again as one injected sequence: Windows' own
    // desktop-switch shortcut is the only way it offers to switch.
    bool SendShortcut(std::initializer_list<WORD> modifiers, WORD key) {
        std::vector<INPUT> inputs;
        auto add = [&inputs](WORD vk, bool up) {
            INPUT input = {};
            input.type = INPUT_KEYBOARD;
            input.ki.wVk = vk;
            input.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
            if (vk == VK_LWIN || vk == VK_RWIN || vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP ||
                vk == VK_DOWN)
                input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
            inputs.push_back(input);
        };
        for (WORD modifier : modifiers) add(modifier, false);
        add(key, false);
        add(key, true);
        for (auto it = std::rbegin(modifiers); it != std::rend(modifiers); ++it) add(*it, true);
        return SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT)) == inputs.size();
    }

    // Explorer's taskbar - not the Shell_TrayWnd this process may host
    // itself as the shell's notification area.
    HWND ExplorerTaskbarWindow() {
        for (HWND tray = FindWindowExW(nullptr, nullptr, L"Shell_TrayWnd", nullptr); tray;
             tray = FindWindowExW(nullptr, tray, L"Shell_TrayWnd", nullptr)) {
            DWORD pid = 0;
            GetWindowThreadProcessId(tray, &pid);
            if (pid != GetCurrentProcessId()) return tray;
        }
        return nullptr;
    }

    bool ExplorerTaskbarRunning() {
        return ExplorerTaskbarWindow() != nullptr;
    }

    // ===== SCREEN EDGES =====
    // While Explorer's taskbar runs, the work area is Explorer's to compute:
    // every reserved edge becomes an appbar - one per edge, since an appbar
    // has one - on a window of its own, invisible and click-through, which
    // Explorer keeps informed and which keeps its strip when Explorer moves
    // its own bars. Without Explorer (UltraDesktop is the shell) nobody keeps
    // the work area, and it is set directly.

    constexpr wchar_t kEdgeWindowClass[] = L"UltraCanvasDesktopShellEdge";
    constexpr UINT kAppBarCallback = WM_APP + 0x5A;

    struct EdgeStrips {
        int left = 0, right = 0, top = 0, bottom = 0;
        bool explorer = false;       // appbars (true) or the work area itself
        std::vector<HWND> appBars;
    };

    std::mutex g_edgeMutex;
    std::map<uint64_t, EdgeStrips> g_edges;     // by the window that reserved them

    // The monitor a window that reserves edges is on, and that monitor's
    // rectangle: a desktop has a window of its own on every screen, and each
    // reserves its bars where it is. The primary monitor's for no window.
    HMONITOR MonitorOf(HWND window) {
        return MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY);
    }

    RECT MonitorRect(HMONITOR monitor) {
        MONITORINFO info = {};
        info.cbSize = sizeof(info);
        if (monitor && GetMonitorInfoW(monitor, &info)) return info.rcMonitor;
        RECT rc = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        return rc;
    }

    // Claim the appbar's strip: propose the whole edge, let Explorer move
    // the proposal inside the bars already there, then take the thickness.
    void PlaceAppBar(HWND bar) {
        const LONG_PTR packed = GetWindowLongPtrW(bar, GWLP_USERDATA);
        const UINT edge = static_cast<UINT>(packed & 3);
        const int thickness = static_cast<int>(packed >> 2);
        APPBARDATA data = {};
        data.cbSize = sizeof(data);
        data.hWnd = bar;
        data.uEdge = edge;
        // On the monitor of the window that reserved the edge (its owner);
        // the bar itself is not placed yet the first time.
        data.rc = MonitorRect(MonitorOf(GetWindow(bar, GW_OWNER)));
        SHAppBarMessage(ABM_QUERYPOS, &data);
        switch (edge) {
            case ABE_LEFT:   data.rc.right = data.rc.left + thickness; break;
            case ABE_RIGHT:  data.rc.left = data.rc.right - thickness; break;
            case ABE_TOP:    data.rc.bottom = data.rc.top + thickness; break;
            default:         data.rc.top = data.rc.bottom - thickness; break;
        }
        SHAppBarMessage(ABM_SETPOS, &data);
        SetWindowPos(bar, nullptr, data.rc.left, data.rc.top, data.rc.right - data.rc.left,
                     data.rc.bottom - data.rc.top, SWP_NOZORDER | SWP_NOACTIVATE);
    }

    LRESULT CALLBACK EdgeWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        switch (msg) {
            case kAppBarCallback:
                // Another bar, or Explorer's taskbar, moved: claim again.
                if (wParam == ABN_POSCHANGED) PlaceAppBar(hwnd);
                return 0;
            case WM_DESTROY: {
                APPBARDATA data = {};
                data.cbSize = sizeof(data);
                data.hWnd = hwnd;
                SHAppBarMessage(ABM_REMOVE, &data);
                return 0;
            }
            default:
                break;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    HINSTANCE ThisModule() {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&EdgeWindowProc), &module);
        return module;
    }

    bool RegisterEdgeWindowClass() {
        static const bool registered = []() {
            WNDCLASSEXW wc = {};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = EdgeWindowProc;
            wc.hInstance = ThisModule();
            wc.lpszClassName = kEdgeWindowClass;
            return RegisterClassExW(&wc) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
        }();
        return registered;
    }

    // Owned by the window that reserved the edge, so it goes - and its
    // reservation with it (WM_DESTROY) - when that window does.
    HWND CreateAppBar(HWND owner, UINT edge, int thickness) {
        if (!RegisterEdgeWindowClass()) return nullptr;
        // Shown, so that nothing about it reads as a hidden bar, yet fully
        // transparent and click-through: the strip is drawn by the owner.
        HWND bar = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT,
                                   kEdgeWindowClass, L"", WS_POPUP, 0, 0, 1, 1, owner, nullptr, ThisModule(),
                                   nullptr);
        if (!bar) return nullptr;
        SetLayeredWindowAttributes(bar, 0, 0, LWA_ALPHA);
        SetWindowLongPtrW(bar, GWLP_USERDATA, static_cast<LONG_PTR>(thickness) << 2 | static_cast<LONG_PTR>(edge));
        APPBARDATA data = {};
        data.cbSize = sizeof(data);
        data.hWnd = bar;
        data.uCallbackMessage = kAppBarCallback;
        if (!SHAppBarMessage(ABM_NEW, &data)) {
            DestroyWindow(bar);
            return nullptr;
        }
        PlaceAppBar(bar);
        ShowWindow(bar, SW_SHOWNOACTIVATE);
        return bar;
    }

    // Destroyed on the thread that made it; from any other, through its own
    // message loop (WM_CLOSE -> DestroyWindow -> WM_DESTROY -> ABM_REMOVE).
    void DestroyAppBar(HWND bar) {
        if (!IsWindow(bar)) return;
        if (GetWindowThreadProcessId(bar, nullptr) == GetCurrentThreadId()) DestroyWindow(bar);
        else PostMessageW(bar, WM_CLOSE, 0, 0);
    }

    // Without Explorer: `monitor` less the widest strip any window on it
    // reserved on each edge. Windows sets the work area of the monitor the
    // rectangle lies on. Caller holds g_edgeMutex.
    void ApplyWorkAreaLocked(HMONITOR monitor) {
        int left = 0, right = 0, top = 0, bottom = 0;
        for (auto it = g_edges.begin(); it != g_edges.end();) {
            const HWND owner = ToHwnd(it->first);
            if (!IsWindow(owner)) {   // gone without releasing its edges
                it = g_edges.erase(it);
                continue;
            }
            const EdgeStrips& strips = it->second;
            ++it;
            if (strips.explorer || MonitorOf(owner) != monitor) continue;
            left = std::max(left, strips.left);
            right = std::max(right, strips.right);
            top = std::max(top, strips.top);
            bottom = std::max(bottom, strips.bottom);
        }
        RECT area = MonitorRect(monitor);
        area.left += left;
        area.right -= right;
        area.top += top;
        area.bottom -= bottom;
        if (area.right <= area.left || area.bottom <= area.top) return;
        SystemParametersInfoW(SPI_SETWORKAREA, 0, &area, SPIF_SENDCHANGE);
    }

    // ===== DEVICES =====

    // Whether any program has `capability` ("webcam", "microphone") in use,
    // as Windows' privacy indicator knows it: each program that used the
    // device has a key under the capability's consent store with
    // LastUsedTimeStart and LastUsedTimeStop, and a start with no stop after
    // it is a use that has not ended. Desktop programs sit one level deeper,
    // under NonPackaged. Windows 10 1903 and later; `known` false before.
    bool KeyShowsUseInProgress(HKEY key) {
        ULONGLONG start = 0, stop = 0;
        DWORD size = sizeof(start);
        if (RegGetValueW(key, nullptr, L"LastUsedTimeStart", RRF_RT_REG_QWORD, nullptr, &start, &size) !=
            ERROR_SUCCESS)
            return false;
        size = sizeof(stop);
        if (RegGetValueW(key, nullptr, L"LastUsedTimeStop", RRF_RT_REG_QWORD, nullptr, &stop, &size) !=
            ERROR_SUCCESS)
            return false;
        return start != 0 && stop == 0;
    }

    bool AnySubkeyInUse(HKEY parent, bool descendIntoNonPackaged) {
        wchar_t name[512];
        for (DWORD index = 0;; ++index) {
            DWORD length = static_cast<DWORD>(std::size(name));
            const LSTATUS status = RegEnumKeyExW(parent, index, name, &length, nullptr, nullptr, nullptr, nullptr);
            if (status == ERROR_NO_MORE_ITEMS) return false;
            if (status != ERROR_SUCCESS) continue;
            HKEY child = nullptr;
            if (RegOpenKeyExW(parent, name, 0, KEY_READ, &child) != ERROR_SUCCESS) continue;
            const bool inUse = (descendIntoNonPackaged && _wcsicmp(name, L"NonPackaged") == 0)
                                   ? AnySubkeyInUse(child, false)
                                   : KeyShowsUseInProgress(child);
            RegCloseKey(child);
            if (inUse) return true;
        }
    }

    bool CapabilityInUse(const wchar_t* capability, bool& known) {
        const std::wstring path =
            std::wstring(L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\") +
            capability;
        bool inUse = false;
        for (HKEY root : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) {
            HKEY key = nullptr;
            if (RegOpenKeyExW(root, path.c_str(), 0, KEY_READ, &key) != ERROR_SUCCESS) continue;
            known = true;
            if (AnySubkeyInUse(key, true)) inUse = true;
            RegCloseKey(key);
            if (inUse) break;
        }
        return inUse;
    }

    // Whether a stream runs on any active endpoint of `flow`: the
    // counterpart of an ALSA substream in state RUNNING.
    bool AudioSessionRunning(IMMDeviceEnumerator* enumerator, EDataFlow flow) {
        IMMDeviceCollection* devices = nullptr;
        if (FAILED(enumerator->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &devices))) return false;
        bool running = false;
        UINT deviceCount = 0;
        devices->GetCount(&deviceCount);
        for (UINT d = 0; d < deviceCount && !running; ++d) {
            IMMDevice* device = nullptr;
            IAudioSessionManager2* manager = nullptr;
            IAudioSessionEnumerator* sessions = nullptr;
            if (SUCCEEDED(devices->Item(d, &device)) &&
                SUCCEEDED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                           reinterpret_cast<void**>(&manager))) &&
                SUCCEEDED(manager->GetSessionEnumerator(&sessions))) {
                int sessionCount = 0;
                sessions->GetCount(&sessionCount);
                for (int s = 0; s < sessionCount && !running; ++s) {
                    IAudioSessionControl* control = nullptr;
                    AudioSessionState state = AudioSessionStateInactive;
                    if (SUCCEEDED(sessions->GetSession(s, &control)) && SUCCEEDED(control->GetState(&state)) &&
                        state == AudioSessionStateActive)
                        running = true;
                    Release(control);
                }
            }
            Release(sessions);
            Release(manager);
            Release(device);
        }
        Release(devices);
        return running;
    }

    void ProbeAudio(DesktopDeviceActivity& activity) {
        IMMDeviceEnumerator* enumerator = nullptr;
        if (FAILED(CoCreateInstance(kClsidMMDeviceEnumerator, nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                    reinterpret_cast<void**>(&enumerator)))) {
            activity.warnings.push_back(Tr("Windows audio is not available, so the microphone and speaker "
                                           "state is unknown."));
            return;
        }
        activity.microphoneInUse = AudioSessionRunning(enumerator, eCapture);
        activity.speakerPlaying = AudioSessionRunning(enumerator, eRender);
        Release(enumerator);
    }

    void ProbeCamera(DesktopDeviceActivity& activity) {
        bool known = false;
        activity.webcamInUse = CapabilityInUse(L"webcam", known);
        if (!known) {
            activity.warnings.push_back(Tr("This Windows does not record camera use, so the webcam state is "
                                           "unknown."));
        }
    }

    void ProbeBattery(DesktopDeviceActivity& activity) {
        SYSTEM_POWER_STATUS power = {};
        if (!GetSystemPowerStatus(&power)) return;
        // 128: no system battery; 255: the status is unknown.
        if (power.BatteryFlag == 255 || (power.BatteryFlag & 128)) return;
        activity.batteryPresent = true;
        if (power.BatteryLifePercent <= 100) activity.batteryPercent = power.BatteryLifePercent;
        // Charging, or on the mains and full - the "Full" a Linux battery
        // reports, shown the same way.
        activity.batteryCharging = (power.BatteryFlag & 8) != 0 ||
                                   (power.ACLineStatus == 1 && activity.batteryPercent >= 100);
        // Seconds of battery left, as Windows estimates it; (DWORD)-1 while
        // it has no estimate (on the mains, or just after the plug was pulled).
        if (!activity.batteryCharging && power.BatteryLifeTime != static_cast<DWORD>(-1) &&
            power.BatteryLifeTime <= 100u * 3600u) {
            activity.batterySecondsToEmpty = static_cast<int>(power.BatteryLifeTime);
        }
    }

    // The layout of the window being typed into, named the way X11's layouts
    // are named: the lower-case country of its input locale ("us", "de").
    void ProbeKeyboardLayout(DesktopDeviceActivity& activity) {
        const HWND foreground = GetForegroundWindow();
        const DWORD thread = foreground ? GetWindowThreadProcessId(foreground, nullptr) : 0;
        const HKL layout = GetKeyboardLayout(thread);
        const LANGID language = LOWORD(reinterpret_cast<uintptr_t>(layout));
        if (language == 0) return;
        wchar_t locale[LOCALE_NAME_MAX_LENGTH] = {};
        if (LCIDToLocaleName(MAKELCID(language, SORT_DEFAULT), locale, LOCALE_NAME_MAX_LENGTH, 0) <= 0) return;
        wchar_t country[16] = {};
        if (GetLocaleInfoEx(locale, LOCALE_SISO3166CTRYNAME, country, static_cast<int>(std::size(country))) <= 0)
            return;
        activity.keyboardLayout = Narrow(LowerCase(country));
    }

    // ===== THE START MENU =====

    // A localized string a shortcut or desktop.ini names indirectly
    // ("@%SystemRoot%\system32\shell32.dll,-22563"); the text itself when it
    // is not one, "" when it cannot be resolved.
    std::wstring ResolveIndirectString(const std::wstring& text) {
        if (text.empty() || text[0] != L'@') return text;
        wchar_t expanded[1024] = {};
        const DWORD n = ExpandEnvironmentStringsW(text.c_str(), expanded, static_cast<DWORD>(std::size(expanded)));
        const std::wstring source = (n > 0 && n <= std::size(expanded)) ? std::wstring(expanded) : text;
        wchar_t buffer[512] = {};
        if (FAILED(SHLoadIndirectString(source.c_str(), buffer, static_cast<UINT>(std::size(buffer)), nullptr)))
            return {};
        return buffer;
    }

    // The name the Start menu shows for a shortcut: its folder's desktop.ini
    // may give it a localized one ("Editor" for Notepad.lnk in German),
    // otherwise it is the file's name.
    std::string ShortcutDisplayName(const fs::path& link) {
        const fs::path ini = link.parent_path() / L"desktop.ini";
        std::error_code ec;
        if (fs::is_regular_file(ini, ec)) {
            wchar_t value[512] = {};
            const std::wstring fileName = FileNameOf(link.native());
            GetPrivateProfileStringW(L"LocalizedFileNames", fileName.c_str(), L"", value,
                                     static_cast<DWORD>(std::size(value)), ini.c_str());
            const std::wstring localized = ResolveIndirectString(value);
            if (!localized.empty()) return Narrow(localized);
        }
        return PathToUtf8(link.stem());
    }

    // An application, as far as a launcher is concerned: a shortcut to a
    // program, or one that names no plain file at all (an installer's
    // advertised shortcut, which the shell resolves). A shortcut to a help
    // file, a web page or a folder is not, and neither is an uninstaller.
    bool IsApplicationShortcut(const UCShellLink& link) {
        if (link.targetIsDirectory) return false;
        if (link.targetPath.empty()) return true;
        const std::wstring target = Widen(link.targetPath);
        static const std::set<std::wstring> programs = {L".exe", L".com", L".bat", L".cmd", L".msc", L".cpl"};
        if (!programs.count(ExtensionOf(target))) return false;
        const std::wstring stem = LowerCase(StemOf(target));
        return stem.rfind(L"unins", 0) != 0 && stem.find(L"uninstall") == std::wstring::npos;
    }

    // ===== MICROSOFT STORE APPLICATIONS =====
    // A Store application has no shortcut on disk and no program file to
    // start; the shell's Applications folder (shell:AppsFolder) - the list
    // the Start menu itself is made from - names it by its AppUserModelID,
    // "PackageFamilyName!AppId", with the name and the icon the Start menu
    // shows. The desktop programs in the same folder come from the
    // shortcuts already read, and carry no "!".

    std::shared_ptr<UCPixmap> ShellItemIconPixmap(IShellItem* item, int size) {
        IShellItemImageFactory* factory = nullptr;
        if (FAILED(item->QueryInterface(__uuidof(IShellItemImageFactory), reinterpret_cast<void**>(&factory))))
            return nullptr;
        std::shared_ptr<UCPixmap> pixmap;
        HBITMAP bitmap = nullptr;
        if (SUCCEEDED(factory->GetImage(SIZE{size, size}, SIIGBF_ICONONLY, &bitmap)) && bitmap) {
            pixmap = WindowsIcons::PixmapFromBitmap(bitmap);
            DeleteObject(bitmap);
        }
        Release(factory);
        return pixmap;
    }

    void ListPackagedApplications(int size, std::vector<UCDesktopEntry>& out) {
        IShellItem* folder = nullptr;
        if (FAILED(SHGetKnownFolderItem(kFolderIdAppsFolder, KF_FLAG_DEFAULT, nullptr, __uuidof(IShellItem),
                                        reinterpret_cast<void**>(&folder))))
            return;
        IEnumShellItems* items = nullptr;
        if (SUCCEEDED(folder->BindToHandler(nullptr, kBhidEnumItems, __uuidof(IEnumShellItems),
                                            reinterpret_cast<void**>(&items)))) {
            IShellItem* item = nullptr;
            while (items->Next(1, &item, nullptr) == S_OK && item) {
                PWSTR id = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &id)) && id && std::wcschr(id, L'!')) {
                    UCDesktopEntry entry;
                    entry.kind = UCDesktopEntry::Kind::Application;
                    entry.appUserModelId = Narrow(id);
                    PWSTR name = nullptr;
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &name)) && name) entry.name = Narrow(name);
                    CoTaskMemFree(name);
                    if (entry.name.empty()) entry.name = entry.appUserModelId;
                    entry.iconFile = CachedIconFile("aumid|" + entry.appUserModelId + "|" + std::to_string(size),
                                                    [item, size]() { return ShellItemIconPixmap(item, size); });
                    out.push_back(std::move(entry));
                }
                CoTaskMemFree(id);
                Release(item);
            }
            Release(items);
        }
        Release(folder);
    }

    std::vector<fs::path> StartMenuDirectories() {
        std::vector<fs::path> dirs;
        // The user's first, so that a user's shortcut wins over the
        // machine's one of the same name, as the Start menu shows it.
        for (const char* root : {"APPDATA", "ProgramData"}) {
            const std::string base = GetEnvUtf8(root);
            if (base.empty()) continue;
            dirs.push_back(PathFromUtf8(base) / "Microsoft" / "Windows" / "Start Menu" / "Programs");
        }
        return dirs;
    }

    // ===== IN PLACE OF THE SYSTEM'S DESKTOP =====
    // The sign-in start is a value under the user's Run key - what every
    // program that starts with Windows uses, so it is listed (and can be
    // switched off) in Task Manager's startup apps like any other. The
    // taskbar's state before the switch is kept in the framework's own key,
    // so the way back restores exactly that.

    constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    constexpr wchar_t kRunValue[] = L"UltraCanvas Desktop";
    constexpr wchar_t kShellStateKey[] = L"Software\\UltraCanvas\\DesktopShell";
    constexpr wchar_t kTaskbarStateValue[] = L"TaskbarStateBeforeReplacing";
    // Instead of Explorer: the account's shell, which sign-in (userinit)
    // reads from the user's hive before the machine's. Only a value naming
    // the guard is ever ours to change; another program's shell is left be.
    constexpr wchar_t kWinlogonKey[] = L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon";
    constexpr wchar_t kShellValue[] = L"Shell";
    constexpr wchar_t kShellGuardProgram[] = L"UltraCanvasShellGuard.exe";

    // An argument as the C runtime splits a command line back into argv:
    // quoted when it holds a space, a tab or a quote, with the backslashes
    // before a quote doubled.
    std::wstring QuoteArgument(const std::wstring& argument) {
        if (!argument.empty() && argument.find_first_of(L" \t\"") == std::wstring::npos) return argument;
        std::wstring quoted = L"\"";
        size_t backslashes = 0;
        for (wchar_t c : argument) {
            if (c == L'\\') {
                ++backslashes;
                continue;
            }
            quoted.append(c == L'"' ? backslashes * 2 + 1 : backslashes, L'\\');
            backslashes = 0;
            quoted += c;
        }
        quoted.append(backslashes * 2, L'\\');
        quoted += L'"';
        return quoted;
    }

    bool ReadDword(const wchar_t* subKey, const wchar_t* name, DWORD& out) {
        DWORD size = sizeof(out);
        return RegGetValueW(HKEY_CURRENT_USER, subKey, name, RRF_RT_REG_DWORD, nullptr, &out, &size) ==
               ERROR_SUCCESS;
    }

    bool WriteValue(const wchar_t* subKey, const wchar_t* name, DWORD type, const void* data, DWORD size) {
        HKEY key = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, subKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) !=
            ERROR_SUCCESS)
            return false;
        const bool written = RegSetValueExW(key, name, 0, type, static_cast<const BYTE*>(data), size) == ERROR_SUCCESS;
        RegCloseKey(key);
        return written;
    }

    UINT TaskbarState() {
        APPBARDATA data = {};
        data.cbSize = sizeof(data);
        return static_cast<UINT>(SHAppBarMessage(ABM_GETSTATE, &data));
    }

    // Auto-hide on or off, as the taskbar's own settings switch it; Explorer
    // keeps the choice for the next sign-in.
    void SetTaskbarState(UINT state) {
        APPBARDATA data = {};
        data.cbSize = sizeof(data);
        data.hWnd = ExplorerTaskbarWindow();
        data.lParam = static_cast<LPARAM>(state);
        SHAppBarMessage(ABM_SETSTATE, &data);
    }

    // The taskbar as it was before the first switch, when Explorer is there
    // to take it; kept for a later call otherwise.
    void GiveTaskbarBack() {
        DWORD previous = 0;
        if (ReadDword(kShellStateKey, kTaskbarStateValue, previous) && ExplorerTaskbarRunning()) {
            SetTaskbarState(previous);
            RegDeleteKeyValueW(HKEY_CURRENT_USER, kShellStateKey, kTaskbarStateValue);
        }
    }

    bool ReadString(const wchar_t* subKey, const wchar_t* name, std::wstring& out) {
        DWORD size = 0;
        if (RegGetValueW(HKEY_CURRENT_USER, subKey, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND,
                         nullptr, nullptr, &size) != ERROR_SUCCESS || size == 0)
            return false;
        std::wstring buffer(size / sizeof(wchar_t) + 1, L'\0');
        if (RegGetValueW(HKEY_CURRENT_USER, subKey, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND,
                         nullptr, buffer.data(), &size) != ERROR_SUCCESS)
            return false;
        buffer.resize(wcsnlen(buffer.c_str(), buffer.size()));
        out = buffer;
        return true;
    }

    // The program a command line starts: its first word, quoted or not.
    std::wstring FirstWord(const std::wstring& command) {
        size_t at = command.find_first_not_of(L" \t");
        if (at == std::wstring::npos) return {};
        if (command[at] == L'"') {
            const size_t end = command.find(L'"', at + 1);
            return command.substr(at + 1, end == std::wstring::npos ? std::wstring::npos : end - at - 1);
        }
        const size_t end = command.find_first_of(L" \t", at);
        return command.substr(at, end == std::wstring::npos ? std::wstring::npos : end - at);
    }

    // Whether the account's shell is the guard - ours to change and remove.
    bool ShellIsOurGuard() {
        std::wstring shell;
        if (!ReadString(kWinlogonKey, kShellValue, shell)) return false;
        return _wcsicmp(FileNameOf(FirstWord(shell)).c_str(), kShellGuardProgram) == 0;
    }

    bool RemoveOurShell(std::string& error) {
        if (!ShellIsOurGuard()) return true;
        const LSTATUS removed = RegDeleteKeyValueW(HKEY_CURRENT_USER, kWinlogonKey, kShellValue);
        if (removed == ERROR_SUCCESS || removed == ERROR_FILE_NOT_FOUND) return true;
        error = TrF("The account's shell setting could not be put back to Explorer (Windows error {0}).", removed);
        return false;
    }

    bool RemoveRunValue(std::string& error) {
        const LSTATUS removed = RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, kRunValue);
        if (removed == ERROR_SUCCESS || removed == ERROR_FILE_NOT_FOUND) return true;
        error = TrF("The desktop's start at sign-in could not be removed (Windows error {0}).", removed);
        return false;
    }

    // A privilege the account holds but has not switched on - the right to
    // shut the computer down - switched on for this process.
    bool EnablePrivilege(const wchar_t* name) {
        HANDLE token = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) return false;
        TOKEN_PRIVILEGES privileges = {};
        privileges.PrivilegeCount = 1;
        privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        bool ok = LookupPrivilegeValueW(nullptr, name, &privileges.Privileges[0].Luid) &&
                  AdjustTokenPrivileges(token, FALSE, &privileges, 0, nullptr, nullptr) &&
                  GetLastError() == ERROR_SUCCESS;   // ERROR_NOT_ALL_ASSIGNED: the account lacks it
        CloseHandle(token);
        return ok;
    }

    // ===== THE MONITOR =====

    struct WindowsMonitorState {
        HANDLE wake = nullptr;              // auto-reset: MonitorWake
        HANDLE registryChanged = nullptr;   // auto-reset: the desktops' registry key
        HKEY watchedKey = nullptr;
        bool watchingParent = false;        // the VirtualDesktops key does not exist yet
        std::vector<HWINEVENTHOOK> hooks;
        bool started = false;
        bool changed = false;
    };

    // The hooks run on the thread that set them, inside its message pump, so
    // the state they report into is that thread's.
    thread_local WindowsMonitorState* t_monitor = nullptr;

    void CALLBACK OnWindowEvent(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObject, LONG idChild, DWORD, DWORD) {
        WindowsMonitorState* state = t_monitor;
        if (!state || !hwnd || idObject != OBJID_WINDOW || idChild != CHILDID_SELF) return;
        // Child controls appear and vanish all the time; only top-level
        // windows change the list.
        if (event != EVENT_SYSTEM_FOREGROUND && GetAncestor(hwnd, GA_PARENT) != GetDesktopWindow()) return;
        state->changed = true;
    }

    // (Re)arm the notification for the desktops' registry key. Before a
    // second desktop was ever made the key does not exist: watch its parent
    // for the key appearing, then move to the key itself.
    void ArmRegistryWatch(WindowsMonitorState* state) {
        if (!state->registryChanged) return;
        if (state->watchedKey && state->watchingParent) {
            RegCloseKey(state->watchedKey);
            state->watchedKey = nullptr;
        }
        if (!state->watchedKey) {
            if (RegOpenKeyExW(HKEY_CURRENT_USER, kVirtualDesktopsKey, 0, KEY_NOTIFY, &state->watchedKey) ==
                ERROR_SUCCESS) {
                state->watchingParent = false;
            } else if (RegOpenKeyExW(HKEY_CURRENT_USER, kExplorerKey, 0, KEY_NOTIFY, &state->watchedKey) ==
                       ERROR_SUCCESS) {
                state->watchingParent = true;
            } else {
                state->watchedKey = nullptr;
                return;
            }
        }
        RegNotifyChangeKeyValue(state->watchedKey, FALSE, REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_CHANGE_LAST_SET,
                                state->registryChanged, TRUE);
    }

    void StartWatching(WindowsMonitorState* state) {
        t_monitor = state;
        static const DWORD events[] = {
            EVENT_OBJECT_SHOW, EVENT_OBJECT_HIDE, EVENT_SYSTEM_FOREGROUND,
            EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND,
            // A switch of virtual desktop cloaks the windows of the one left
            // and uncloaks those of the one entered.
            EVENT_OBJECT_CLOAKED, EVENT_OBJECT_UNCLOAKED,
        };
        for (DWORD event : events) {
            HWINEVENTHOOK hook = SetWinEventHook(event, event, nullptr, OnWindowEvent, 0, 0, WINEVENT_OUTOFCONTEXT);
            if (hook) state->hooks.push_back(hook);
        }
        ArmRegistryWatch(state);
        state->started = true;
    }

    // On the thread that set the hooks: UnhookWinEvent must be called there.
    void StopWatching(WindowsMonitorState* state) {
        for (HWINEVENTHOOK hook : state->hooks) UnhookWinEvent(hook);
        state->hooks.clear();
        if (t_monitor == state) t_monitor = nullptr;
    }

    // ===== THE GLOBAL SHORTCUT =====

    std::atomic<int> g_nextHotKeyId{0x5C00};

    // A key name in the spelling accelerators use - "V", "F5", "Space",
    // "Return", "Left", "Print" - as a virtual-key code; 0 when unknown.
    UINT VirtualKeyFor(const std::string& key) {
        const std::string name = LowerAscii(key);
        if (name.size() == 1) {
            const unsigned char c = static_cast<unsigned char>(key[0]);
            if (std::isalpha(c)) return static_cast<UINT>(std::toupper(c));
            if (std::isdigit(c)) return c;
            // Punctuation lies wherever the keyboard layout puts it.
            const SHORT scan = VkKeyScanW(static_cast<wchar_t>(c));
            return scan == -1 ? 0 : static_cast<UINT>(LOBYTE(scan));
        }
        if (name.size() >= 2 && name[0] == 'f' &&
            std::all_of(name.begin() + 1, name.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
            const int number = std::atoi(name.c_str() + 1);
            if (number >= 1 && number <= 24) return static_cast<UINT>(VK_F1 + number - 1);
        }
        static const std::map<std::string, UINT> named = {
            {"space", VK_SPACE}, {"return", VK_RETURN}, {"enter", VK_RETURN}, {"tab", VK_TAB},
            {"escape", VK_ESCAPE}, {"esc", VK_ESCAPE}, {"backspace", VK_BACK}, {"delete", VK_DELETE},
            {"del", VK_DELETE}, {"insert", VK_INSERT}, {"home", VK_HOME}, {"end", VK_END},
            {"prior", VK_PRIOR}, {"pageup", VK_PRIOR}, {"next", VK_NEXT}, {"pagedown", VK_NEXT},
            {"left", VK_LEFT}, {"right", VK_RIGHT}, {"up", VK_UP}, {"down", VK_DOWN},
            {"print", VK_SNAPSHOT}, {"printscreen", VK_SNAPSHOT}, {"pause", VK_PAUSE},
        };
        auto it = named.find(name);
        return it == named.end() ? 0 : it->second;
    }

    // A tap of the Win key alone - pressed and let go with no other key in
    // between - as a low-level keyboard hook sees it. RegisterHotKey takes
    // no combination without a key, and a hook is how Explorer itself tells
    // a tap that opens the Start menu from Win+E.
    struct WinKeyTap {
        bool winDown = false;
        bool other = false;      // another key went down while Win was held
        bool tapped = false;
    };

    thread_local WinKeyTap* t_tap = nullptr;

    LRESULT CALLBACK OnLowLevelKey(int code, WPARAM wParam, LPARAM lParam) {
        if (code == HC_ACTION && t_tap) {
            const auto* key = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
            const bool down = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
            const bool win = key->vkCode == VK_LWIN || key->vkCode == VK_RWIN;
            if (win) {
                if (down) {
                    if (!t_tap->winDown) {   // not the auto-repeat of a held key
                        t_tap->winDown = true;
                        t_tap->other = false;
                    }
                } else {
                    if (t_tap->winDown && !t_tap->other) t_tap->tapped = true;
                    t_tap->winDown = false;
                }
            } else if (down && t_tap->winDown) {
                t_tap->other = true;
            }
        }
        return CallNextHookEx(nullptr, code, wParam, lParam);
    }

} // namespace

// ===== SHARED WITH THE TRAY HOST =====

namespace Win32 {

std::string CachedIconPng(const std::string& key, const std::function<std::shared_ptr<UCPixmap>()>& make) {
    return CachedIconFile(key, make);
}

std::string ProgramNameOfProcess(DWORD pid) {
    const std::wstring exe = ProcessImagePath(pid);
    return exe.empty() ? std::string() : Narrow(StemOf(exe));
}

bool ForeignTrayWindowRunning() {
    return ExplorerTaskbarRunning();
}

bool StoreApplicationsCanShow() {
    return ::GetShellWindow() != nullptr;
}

std::string StoreApplicationsUnavailableReason() {
    return Tr("Microsoft Store applications, Windows' own Settings among them, need Explorer on this Windows: "
              "without it they cannot show a window.");
}

} // namespace Win32

// ===== BACKEND =====

std::string BackendName() { return "win32"; }

bool IsAvailable() {
    // An interactive window station: a service or a locked-down job has none.
    return GetDesktopWindow() != nullptr && GetSystemMetrics(SM_CXSCREEN) > 0;
}

// ===== WINDOWS =====

namespace {
    BOOL CALLBACK CollectTopLevelWindow(HWND hwnd, LPARAM param) {
        reinterpret_cast<std::vector<HWND>*>(param)->push_back(hwnd);
        return TRUE;
    }

    struct ProcessIdentity {
        std::string appClass;   // "firefox"
        std::string iconFile;
        std::string appUserModelId;
    };

    // PKEY_AppUserModel_ID, {9F4C2855-9F79-4B39-A8D0-E1D42DE1D5F3} 5: the ID
    // a window carries for the taskbar (a Store application's frame does).
    const PROPERTYKEY kKeyAppUserModelId = {
        {0x9F4C2855, 0x9F79, 0x4B39, {0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3}}, 5};

    std::string WindowAppUserModelId(HWND hwnd) {
        IPropertyStore* store = nullptr;
        std::string id;
        if (SUCCEEDED(SHGetPropertyStoreForWindow(hwnd, __uuidof(IPropertyStore), reinterpret_cast<void**>(&store))) &&
            store) {
            PROPVARIANT value;
            PropVariantInit(&value);
            if (SUCCEEDED(store->GetValue(kKeyAppUserModelId, &value)) && value.vt == VT_LPWSTR && value.pwszVal) {
                id = Narrow(value.pwszVal);
            }
            PropVariantClear(&value);
            Release(store);
        }
        return id;
    }

    // A packaged process's ID (WhatsApp, Calculator's own process), which a
    // window need not carry itself. GetApplicationUserModelId is Windows 8's,
    // looked up so the program still starts where it is missing.
    std::string ProcessAppUserModelId(DWORD pid) {
        using GetIdFn = LONG(WINAPI*)(HANDLE, UINT32*, PWSTR);
        static const GetIdFn getId = reinterpret_cast<GetIdFn>(
            reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetApplicationUserModelId")));
        if (!getId || pid == 0) return {};
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!process) return {};
        wchar_t buffer[256] = {};
        UINT32 length = static_cast<UINT32>(std::size(buffer));
        std::string id;
        if (getId(process, &length, buffer) == ERROR_SUCCESS) id = Narrow(buffer);
        CloseHandle(process);
        return id;
    }

    // The application the shell's Applications folder lists under an
    // AppUserModelID: the name and the icon the Start menu shows (a Store
    // application's tile icon). Remembered for the process, misses too.
    struct AppsFolderApp {
        std::string name;
        std::string iconFile;
    };

    AppsFolderApp AppsFolderApplication(const std::string& appUserModelId, int size) {
        static std::mutex mutex;
        static std::map<std::string, AppsFolderApp> known;
        {
            std::lock_guard<std::mutex> lock(mutex);
            auto found = known.find(appUserModelId);
            if (found != known.end()) return found->second;
        }
        AppsFolderApp app;
        IShellItem* item = nullptr;
        if (SUCCEEDED(SHCreateItemInKnownFolder(kFolderIdAppsFolder, KF_FLAG_DEFAULT, Widen(appUserModelId).c_str(),
                                                __uuidof(IShellItem), reinterpret_cast<void**>(&item))) &&
            item) {
            PWSTR name = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &name)) && name) app.name = Narrow(name);
            CoTaskMemFree(name);
            app.iconFile = CachedIconFile("aumid|" + appUserModelId + "|" + std::to_string(size),
                                          [item, size]() { return ShellItemIconPixmap(item, size); });
            Release(item);
        }
        std::lock_guard<std::mutex> lock(mutex);
        known[appUserModelId] = app;
        return app;
    }

    // The program behind a window: its executable's name and icon. For a
    // Store application's frame, the program inside it.
    ProcessIdentity IdentifyProcess(HWND hwnd, DWORD pid, bool frame) {
        ProcessIdentity identity;
        std::wstring exe = ProcessImagePath(pid);
        DWORD program = pid;
        if (frame) {
            const DWORD hosted = HostedApplicationProcess(hwnd, pid);
            if (hosted != 0) {
                exe = ProcessImagePath(hosted);
                program = hosted;
            } else {
                // Suspended or minimized, the application has no process in
                // its frame: the frame's own ID still names it below.
                exe.clear();
                program = 0;
            }
        }
        if (!exe.empty()) {
            identity.appClass = Narrow(StemOf(exe));
            identity.iconFile = ExecutableIconFile(exe);
        }
        identity.appUserModelId = ProcessAppUserModelId(program);
        return identity;
    }
} // namespace

std::vector<DesktopWindowInfo> ListWindows() {
    std::vector<HWND> handles;   // top of the stack first
    EnumWindows(CollectTopLevelWindow, reinterpret_cast<LPARAM>(&handles));

    ComScope com;
    IVirtualDesktopManager* desktops = CreateVirtualDesktopManager();
    const VirtualDesktopLayout layout = ReadVirtualDesktops();
    const HWND foreground = GetForegroundWindow();
    std::map<DWORD, ProcessIdentity> processes;   // asked once per process per call

    std::vector<DesktopWindowInfo> windows;
    windows.reserve(handles.size());
    for (auto it = handles.rbegin(); it != handles.rend(); ++it) {   // bottom first, as the contract says
        const HWND hwnd = *it;
        if (!IsWindowVisible(hwnd)) continue;

        DesktopWindowInfo info;
        info.id = ToId(hwnd);
        info.virtualDesktop = layout.ids.empty() ? 0 : -1;
        bool onCurrentDesktop = true;
        if (desktops && !layout.ids.empty()) {
            GUID desktopId = {};
            if (SUCCEEDED(desktops->GetWindowDesktopId(hwnd, &desktopId))) {
                // A window shown on every desktop carries an id that is none
                // of them, and reads as -1.
                info.virtualDesktop = layout.IndexOf(desktopId);
                onCurrentDesktop = info.virtualDesktop < 0 || info.virtualDesktop == layout.current;
            }
        }
        // Cloaked: on another virtual desktop - still listed, with its
        // desktop - or kept invisible by its program or the shell (a Store
        // application's frame that is not running), which is not a window
        // anybody sees.
        if (CloakedState(hwnd) != 0 && onCurrentDesktop) continue;

        const std::wstring className = WindowClassName(hwnd);
        const LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        info.title = WindowTitle(hwnd);
        info.skipTaskbar = IsShellWindow(hwnd, className) || !BelongsInTaskbar(hwnd, exStyle);
        info.minimized = IsIconic(hwnd) != FALSE;
        info.maximized = !info.minimized && IsZoomed(hwnd) != FALSE;
        info.active = hwnd == foreground;

        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        info.processId = static_cast<int>(pid);
        // One ApplicationFrameHost draws the frames of every Store
        // application, so a frame is identified on its own, never by process.
        ProcessIdentity identity;
        if (className == L"ApplicationFrameWindow") {
            identity = IdentifyProcess(hwnd, pid, true);
        } else {
            auto known = processes.find(pid);
            if (known == processes.end()) known = processes.emplace(pid, IdentifyProcess(hwnd, pid, false)).first;
            identity = known->second;
        }
        info.appClass = identity.appClass;
        info.iconFile = identity.iconFile;
        // The AppUserModelID - the window's own, else its process's - names a
        // Store or packaged application, whose program file has no icon of
        // its own (Calculator, Settings, WhatsApp): its name and icon are the
        // Start menu's then.
        info.appUserModelId = WindowAppUserModelId(hwnd);
        if (info.appUserModelId.empty()) info.appUserModelId = identity.appUserModelId;
        if (!info.appUserModelId.empty()) {
            const bool packaged = info.appUserModelId.find('!') != std::string::npos;
            const bool frame = className == L"ApplicationFrameWindow";
            if (packaged || frame || info.iconFile.empty()) {
                const AppsFolderApp app = AppsFolderApplication(info.appUserModelId, 48);
                if (!app.iconFile.empty()) info.iconFile = app.iconFile;
                if ((info.appClass.empty() || frame) && !app.name.empty() && identity.appClass.empty()) {
                    info.appClass = app.name;
                }
            }
        }
        // WM_CLASS carries an instance name beside the class; the program's
        // name in lower case is what X11 programs put there.
        info.appName = LowerAscii(info.appClass);
        windows.push_back(std::move(info));
    }
    Release(desktops);
    return windows;
}

uint64_t GetActiveWindow() {
    return ToId(GetForegroundWindow());
}

bool ActivateWindow(uint64_t id) {
    const HWND hwnd = ToHwnd(id);
    if (id == 0 || !IsWindow(hwnd)) return false;
    // Asynchronous, so a hung program cannot hang the taskbar. A window on
    // another virtual desktop takes Windows there when it comes forward.
    if (IsIconic(hwnd)) ShowWindowAsync(hwnd, SW_RESTORE);
    if (SetForegroundWindow(hwnd)) return true;
    // Windows hands the foreground only to the program the user last gave
    // input to - which a taskbar click is, a call from elsewhere may not be.
    // A key event is input: an Alt press and release lifts the lock without
    // typing anything.
    INPUT alt[2] = {};
    alt[0].type = INPUT_KEYBOARD;
    alt[0].ki.wVk = VK_MENU;
    alt[1].type = INPUT_KEYBOARD;
    alt[1].ki.wVk = VK_MENU;
    alt[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, alt, sizeof(INPUT));
    return SetForegroundWindow(hwnd) != FALSE;
}

bool MinimizeWindow(uint64_t id) {
    const HWND hwnd = ToHwnd(id);
    if (id == 0 || !IsWindow(hwnd)) return false;
    return ShowWindowAsync(hwnd, SW_MINIMIZE) != FALSE;
}

bool CloseWindow(uint64_t id) {
    const HWND hwnd = ToHwnd(id);
    if (id == 0 || !IsWindow(hwnd)) return false;
    // What the taskbar's "Close window" sends: the program may ask to save,
    // or refuse.
    return PostMessageW(hwnd, WM_SYSCOMMAND, SC_CLOSE, 0) != FALSE;
}

bool GetWindowBounds(uint64_t id, int& x, int& y, int& width, int& height) {
    const HWND hwnd = ToHwnd(id);
    if (id == 0 || !IsWindow(hwnd)) return false;
    RECT rect = {};
    if (IsIconic(hwnd)) {
        // Where it will be when restored: the placement, in workspace
        // coordinates - shifted by the work area's offset on its monitor.
        WINDOWPLACEMENT placement = {};
        placement.length = sizeof(placement);
        if (!GetWindowPlacement(hwnd, &placement)) return false;
        rect = placement.rcNormalPosition;
        MONITORINFO info = {};
        info.cbSize = sizeof(info);
        if (GetMonitorInfoW(MonitorFromRect(&rect, MONITOR_DEFAULTTONEAREST), &info)) {
            OffsetRect(&rect, info.rcWork.left - info.rcMonitor.left, info.rcWork.top - info.rcMonitor.top);
        }
    } else if (!GetWindowRect(hwnd, &rect)) {
        return false;
    }
    x = rect.left;
    y = rect.top;
    width = rect.right - rect.left;
    height = rect.bottom - rect.top;
    return true;
}

bool MoveWindowTo(uint64_t id, int x, int y) {
    const HWND hwnd = ToHwnd(id);
    if (id == 0 || !IsWindow(hwnd)) return false;
    // A maximized window is maximized on its monitor already; a minimized
    // one is moved where it will be restored.
    if (IsZoomed(hwnd)) return true;
    if (IsIconic(hwnd)) {
        WINDOWPLACEMENT placement = {};
        placement.length = sizeof(placement);
        if (!GetWindowPlacement(hwnd, &placement)) return false;
        const int w = placement.rcNormalPosition.right - placement.rcNormalPosition.left;
        const int h = placement.rcNormalPosition.bottom - placement.rcNormalPosition.top;
        RECT target = {x, y, x + w, y + h};
        MONITORINFO info = {};
        info.cbSize = sizeof(info);
        if (GetMonitorInfoW(MonitorFromRect(&target, MONITOR_DEFAULTTONEAREST), &info)) {
            OffsetRect(&target, info.rcMonitor.left - info.rcWork.left, info.rcMonitor.top - info.rcWork.top);
        }
        placement.rcNormalPosition = target;
        return SetWindowPlacement(hwnd, &placement) != FALSE;
    }
    // Asynchronous, as the rest: a hung program cannot hang the desktop.
    return SetWindowPos(hwnd, nullptr, x, y, 0, 0,
                        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS) != FALSE;
}

bool KillProcess(int processId, std::string& error) {
    if (processId <= 4) {
        error = processId <= 0 ? Tr("The window does not say which program it belongs to.")
                               : Tr("That is a part of Windows itself.");
        return false;
    }
    if (static_cast<DWORD>(processId) == GetCurrentProcessId()) {
        error = Tr("That is the desktop itself.");
        return false;
    }
    HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, static_cast<DWORD>(processId));
    if (!process) {
        const DWORD code = GetLastError();
        error = code == ERROR_ACCESS_DENIED
                    ? Tr("The program runs as administrator (or as another user); the desktop may not end it.")
                    : code == ERROR_INVALID_PARAMETER ? Tr("The program has already ended.")
                                                      : TrF("The program could not be ended (error {0}).", code);
        return false;
    }
    const BOOL ended = ::TerminateProcess(process, 1);
    const DWORD code = ended ? 0 : GetLastError();
    CloseHandle(process);
    if (!ended) {
        error = TrF("The program could not be ended (error {0}).", code);
        return false;
    }
    return true;
}

// ===== VIRTUAL DESKTOPS =====

int GetVirtualDesktopCount() {
    return ReadVirtualDesktops().Count();
}

int GetCurrentVirtualDesktop() {
    return ReadVirtualDesktops().current;
}

bool SetCurrentVirtualDesktop(int index) {
    const VirtualDesktopLayout layout = ReadVirtualDesktops();
    if (index < 0 || index >= layout.Count()) return false;
    if (index == layout.current) return true;
    // The shortcut is Explorer's: without it nobody switches.
    if (!ExplorerTaskbarRunning()) return false;
    const WORD arrow = index > layout.current ? VK_RIGHT : VK_LEFT;
    for (int step = std::abs(index - layout.current); step > 0; --step) {
        if (!SendShortcut({VK_LCONTROL, VK_LWIN}, arrow)) return false;
    }
    return true;
}

bool SetVirtualDesktopCount(int count) {
    // Windows offers no call that adds or removes a desktop, only Explorer's
    // shortcuts: Win+Ctrl+D adds one at the end and switches to it. So the
    // count only grows - removing one would move its windows, which is the
    // user's to do in Task View - and the desktop that was current is
    // switched back to once Explorer has written the new layout.
    count = std::clamp(count, 1, 32);
    const VirtualDesktopLayout before = ReadVirtualDesktops();
    if (count <= before.Count()) return count == before.Count();
    if (!ExplorerTaskbarRunning()) return false;
    for (int added = before.Count(); added < count; ++added) {
        if (!SendShortcut({VK_LCONTROL, VK_LWIN}, 'D')) return false;
    }
    VirtualDesktopLayout after = ReadVirtualDesktops();
    for (int wait = 0; wait < 40 && (after.Count() < count || after.current != after.Count() - 1); ++wait) {
        Sleep(50);
        after = ReadVirtualDesktops();
    }
    if (after.Count() < count) return false;
    for (int step = after.current - before.current; step > 0; --step) {
        if (!SendShortcut({VK_LCONTROL, VK_LWIN}, VK_LEFT)) return false;
    }
    return true;
}

bool MoveWindowToVirtualDesktop(uint64_t id, int index) {
    const HWND hwnd = ToHwnd(id);
    if (id == 0 || !IsWindow(hwnd)) return false;
    // "Every desktop" (pinning) has no public call.
    if (index < 0) return false;
    const VirtualDesktopLayout layout = ReadVirtualDesktops();
    if (index >= static_cast<int>(layout.ids.size())) return false;
    ComScope com;
    IVirtualDesktopManager* desktops = CreateVirtualDesktopManager();
    if (!desktops) return false;
    // Windows moves only the caller's own windows this way; another
    // program's window answers E_ACCESSDENIED.
    const bool moved = SUCCEEDED(desktops->MoveWindowToDesktop(hwnd, layout.ids[static_cast<size_t>(index)]));
    Release(desktops);
    return moved;
}

// ===== THE SCREEN =====

// The primary monitor, which is the one at 0,0: where a desktop window and
// its bars go. Physical pixels for a DPI-aware program, as every UltraCanvas
// program is.
bool GetScreenSize(int& width, int& height) {
    width = GetSystemMetrics(SM_CXSCREEN);
    height = GetSystemMetrics(SM_CYSCREEN);
    return width > 0 && height > 0;
}

namespace {
    struct MonitorIdentity {
        std::string model;
        bool builtIn = false;
        int widthMillimetres = 0;    // 0: the monitor gives none
        int heightMillimetres = 0;
    };

    // The EDID Windows read from the monitor when it was plugged in, from the
    // device's own registry key. `devicePath` is its interface's
    // ("\\?\DISPLAY#DEL41A8#5&1a2b&0&UID4352#{e6f07b5f-...}"): the device's
    // instance id with # between its parts, then the interface's class.
    std::vector<unsigned char> MonitorEdid(const std::wstring& devicePath) {
        std::vector<unsigned char> edid;
        const std::wstring prefix = L"\\\\?\\";
        const size_t classAt = devicePath.rfind(L"#{");
        if (devicePath.rfind(prefix, 0) != 0 || classAt == std::wstring::npos || classAt <= prefix.size()) return edid;
        std::wstring instance = devicePath.substr(prefix.size(), classAt - prefix.size());
        std::replace(instance.begin(), instance.end(), L'#', L'\\');
        const std::wstring key = L"SYSTEM\\CurrentControlSet\\Enum\\" + instance + L"\\Device Parameters";
        DWORD size = 0;
        if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"EDID", RRF_RT_REG_BINARY, nullptr, nullptr, &size) !=
                    ERROR_SUCCESS || size == 0) {
            return edid;
        }
        edid.resize(size);
        if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"EDID", RRF_RT_REG_BINARY, nullptr, edid.data(), &size) !=
            ERROR_SUCCESS) {
            edid.clear();
        }
        return edid;
    }

    // What hangs on each display device ("\\.\DISPLAY2"): the name the
    // monitor gives in its EDID, as the display settings show it. Empty where
    // the session has no display configuration (Remote Desktop); a laptop's
    // panel is listed, mostly without a name.
    std::map<std::wstring, MonitorIdentity> MonitorIdentities() {
        std::map<std::wstring, MonitorIdentity> identities;
        std::vector<DISPLAYCONFIG_PATH_INFO> paths;
        std::vector<DISPLAYCONFIG_MODE_INFO> modes;
        UINT32 pathCount = 0, modeCount = 0;
        LONG result = ERROR_INSUFFICIENT_BUFFER;
        // A monitor plugged in between the two calls needs a larger buffer.
        for (int attempt = 0; attempt < 3 && result == ERROR_INSUFFICIENT_BUFFER; ++attempt) {
            if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS) return identities;
            paths.resize(pathCount);
            modes.resize(modeCount);
            result = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr);
        }
        if (result != ERROR_SUCCESS) return identities;
        paths.resize(pathCount);
        for (const DISPLAYCONFIG_PATH_INFO& path : paths) {
            DISPLAYCONFIG_SOURCE_DEVICE_NAME source = {};
            source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
            source.header.size = sizeof(source);
            source.header.adapterId = path.sourceInfo.adapterId;
            source.header.id = path.sourceInfo.id;
            DISPLAYCONFIG_TARGET_DEVICE_NAME target = {};
            target.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
            target.header.size = sizeof(target);
            target.header.adapterId = path.targetInfo.adapterId;
            target.header.id = path.targetInfo.id;
            if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS ||
                DisplayConfigGetDeviceInfo(&target.header) != ERROR_SUCCESS) {
                continue;
            }
            MonitorIdentity identity;
            identity.model = Narrow(target.monitorFriendlyDeviceName);
            const std::vector<unsigned char> edid = MonitorEdid(target.monitorDevicePath);
            MonitorSizeFromEdid(edid.data(), edid.size(), identity.widthMillimetres, identity.heightMillimetres);
            switch (target.outputTechnology) {
                case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL:
                case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_LVDS:
                case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED:
                case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_UDI_EMBEDDED:
                    identity.builtIn = true;
                    break;
                default:
                    break;
            }
            // Two monitors that show the same picture share a device: the
            // first one names it.
            identities.emplace(source.viewGdiDeviceName, identity);
        }
        return identities;
    }

    BOOL CALLBACK CollectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM param) {
        MONITORINFOEXW info = {};
        info.cbSize = sizeof(info);
        if (!GetMonitorInfoW(monitor, reinterpret_cast<MONITORINFO*>(&info))) return TRUE;
        DesktopScreenInfo screen;
        screen.x = info.rcMonitor.left;
        screen.y = info.rcMonitor.top;
        screen.width = info.rcMonitor.right - info.rcMonitor.left;
        screen.height = info.rcMonitor.bottom - info.rcMonitor.top;
        screen.primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
        // "\\.\DISPLAY2" -> 2: the number Windows' display settings show.
        const std::wstring device = info.szDevice;
        size_t digits = device.size();
        while (digits > 0 && iswdigit(device[digits - 1])) --digits;
        if (digits < device.size()) screen.number = std::stoi(device.substr(digits));
        // The same without the "\\.\": the name what is kept per monitor goes by.
        const size_t slash = device.find_last_of(L'\\');
        screen.name = Narrow(slash == std::wstring::npos ? device : device.substr(slash + 1));
        reinterpret_cast<std::vector<DesktopScreenInfo>*>(param)->push_back(screen);
        return TRUE;
    }
} // namespace

// Virtual-screen pixels, those of EnumDisplayMonitors (the process is
// per-monitor DPI aware). Fails on a desktop without the input (a locked
// session's secure desktop).
bool GetPointerPosition(int& x, int& y) {
    POINT at{};
    if (!GetCursorPos(&at)) {
        x = y = 0;
        return false;
    }
    x = at.x;
    y = at.y;
    return true;
}

std::vector<DesktopScreenInfo> ListScreens() {
    std::vector<DesktopScreenInfo> screens;
    EnumDisplayMonitors(nullptr, nullptr, CollectMonitor, reinterpret_cast<LPARAM>(&screens));
    const std::map<std::wstring, MonitorIdentity> identities = MonitorIdentities();
    for (DesktopScreenInfo& screen : screens) {
        const auto identity = identities.find(L"\\\\.\\" + Widen(screen.name));
        if (identity == identities.end()) continue;
        screen.model = identity->second.model;
        screen.builtIn = identity->second.builtIn;
        SetMonitorSize(screen, identity->second.widthMillimetres, identity->second.heightMillimetres);
    }
    return screens;
}

// Call it from the thread the window belongs to (the UI thread): the appbar
// windows are made there.
// ===== MINIMIZED WINDOWS WITHOUT EXPLORER =====

namespace {
    // A minimized window shown as a title bar on the screen (Windows parks
    // them along the bottom edge when ARW_HIDE is off): moved off the
    // screen, where Explorer keeps minimized windows, still minimized.
    BOOL CALLBACK UnparkMinimizedWindow(HWND hwnd, LPARAM) {
        if (!IsWindowVisible(hwnd) || !IsIconic(hwnd)) return TRUE;
        RECT rect = {};
        if (!GetWindowRect(hwnd, &rect) || (rect.left <= -30000 && rect.top <= -30000)) return TRUE;
        WINDOWPLACEMENT placement = {};
        placement.length = sizeof(placement);
        if (!GetWindowPlacement(hwnd, &placement)) return TRUE;
        placement.flags |= WPF_SETMINPOSITION;
        placement.ptMinPosition.x = -32000;
        placement.ptMinPosition.y = -32000;
        placement.showCmd = SW_SHOWMINNOACTIVE;
        SetWindowPlacement(hwnd, &placement);
        // The placement only says where the next minimize goes; a window
        // minimized already is moved there now.
        SetWindowPos(hwnd, nullptr, -32000, -32000, 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        return TRUE;
    }
}

bool KeepMinimizedWindowsHidden() {
    // Explorer's taskbar looks after them while it runs.
    if (ExplorerTaskbarRunning()) return false;
    MINIMIZEDMETRICS metrics = {};
    metrics.cbSize = sizeof(metrics);
    // The shell guard sets it at sign-in; an Explorer started and ended
    // later in the session puts it back as it ends.
    if (SystemParametersInfoW(SPI_GETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0) &&
        (metrics.iArrange & ARW_HIDE) == 0) {
        metrics.iArrange |= ARW_HIDE;
        SystemParametersInfoW(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    }
    EnumWindows(UnparkMinimizedWindow, 0);
    return true;
}

bool ReserveScreenEdges(uint64_t id, int left, int right, int top, int bottom) {
    const HWND owner = ToHwnd(id);
    if (id == 0 || !IsWindow(owner)) return false;
    std::lock_guard<std::mutex> lock(g_edgeMutex);
    const bool explorer = ExplorerTaskbarRunning();

    auto previous = g_edges.find(id);
    if (previous != g_edges.end()) {
        const EdgeStrips& held = previous->second;
        // Asked again for what it already holds - a relayout: nothing moves,
        // so maximized windows are not resized for nothing.
        if (held.left == left && held.right == right && held.top == top && held.bottom == bottom &&
            held.explorer == explorer)
            return true;
        for (HWND bar : held.appBars) DestroyAppBar(bar);
        g_edges.erase(previous);
    }

    EdgeStrips strips;
    strips.left = left;
    strips.right = right;
    strips.top = top;
    strips.bottom = bottom;
    strips.explorer = explorer;
    const bool releasing = left == 0 && right == 0 && top == 0 && bottom == 0;

    if (!explorer) {
        if (!releasing) g_edges.emplace(id, std::move(strips));
        ApplyWorkAreaLocked(MonitorOf(owner));
        return true;
    }
    if (releasing) return true;

    const std::pair<UINT, int> edges[] = {{ABE_LEFT, left}, {ABE_RIGHT, right}, {ABE_TOP, top}, {ABE_BOTTOM, bottom}};
    bool all = true;
    for (const auto& [edge, thickness] : edges) {
        if (thickness <= 0) continue;
        HWND bar = CreateAppBar(owner, edge, thickness);
        if (bar) strips.appBars.push_back(bar);
        else all = false;
    }
    g_edges.emplace(id, std::move(strips));
    return all;
}

// The mouse pointer where it is, drawn into a picture of the screen whose
// top-left corner is at `left`, `top`. Nothing while it is hidden (a game, a
// film, a touch screen).
void DrawPointer(HDC picture, int left, int top) {
    CURSORINFO pointer = {};
    pointer.cbSize = sizeof(pointer);
    if (!GetCursorInfo(&pointer) || !(pointer.flags & CURSOR_SHOWING) || !pointer.hCursor) return;
    ICONINFO shape = {};
    if (!GetIconInfo(pointer.hCursor, &shape)) return;      // where its tip is
    if (shape.hbmMask) DeleteObject(shape.hbmMask);
    if (shape.hbmColor) DeleteObject(shape.hbmColor);
    // At its own size: a text cursor inverts what it lies on, as on the screen
    DrawIconEx(picture, pointer.ptScreenPos.x - static_cast<int>(shape.xHotspot) - left,
               pointer.ptScreenPos.y - static_cast<int>(shape.yHotspot) - top, pointer.hCursor, 0, 0, 0, nullptr,
               DI_NORMAL);
}

// `area` nullptr: the whole virtual screen, every monitor, as X11's root
// window is; else that rectangle of it (screen coordinates, as ListScreens
// gives them), clipped to the virtual screen.
bool CaptureScreenPixels(DesktopScreenImage& out, std::string& error, const int* area, bool withPointer = false) {
    out = DesktopScreenImage();
    const int screenLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int screenTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int screenWidth = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int screenHeight = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (screenWidth <= 0 || screenHeight <= 0) {
        error = Tr("Windows reports an empty screen.");
        return false;
    }
    int left = screenLeft, top = screenTop, width = screenWidth, height = screenHeight;
    if (area) {
        const int l = std::max(screenLeft, area[0]);
        const int t = std::max(screenTop, area[1]);
        const int r = std::min(screenLeft + screenWidth, area[0] + area[2]);
        const int b = std::min(screenTop + screenHeight, area[1] + area[3]);
        if (r <= l || b <= t) {
            error = Tr("The area to capture lies off the screen.");
            return false;
        }
        left = l;
        top = t;
        width = r - l;
        height = b - t;
    }
    HDC screen = GetDC(nullptr);
    if (!screen) {
        error = Tr("No screen to capture: this program runs without a desktop.");
        return false;
    }
    BITMAPINFO bitmap = {};
    bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmap.bmiHeader.biWidth = width;
    bitmap.bmiHeader.biHeight = -height;   // rows top to bottom
    bitmap.bmiHeader.biPlanes = 1;
    bitmap.bmiHeader.biBitCount = 32;
    bitmap.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(screen, &bitmap, DIB_RGB_COLORS, &bits, nullptr, 0);
    HDC memory = dib ? CreateCompatibleDC(screen) : nullptr;
    bool ok = false;
    if (!dib || !memory || !bits) {
        error = TrF("Not enough memory for a {0}x{1} image.", width, height);
    } else {
        HGDIOBJ previous = SelectObject(memory, dib);
        // No CAPTUREBLT: with the compositor (Windows 8 and later, always)
        // layered windows are in the copy anyway, and the flag makes the
        // mouse pointer flicker while it runs.
        if (!BitBlt(memory, 0, 0, width, height, screen, left, top, SRCCOPY)) {
            error = Tr("Windows refused to hand over the screen contents (the screen is locked, or a secure "
                       "desktop is showing).");
        } else {
            if (withPointer) DrawPointer(memory, left, top);
            GdiFlush();
            const int stride = width * 4;   // 32-bit DIB rows have no padding
            try {
                out.pixels.assign(static_cast<const uint8_t*>(bits),
                                  static_cast<const uint8_t*>(bits) + static_cast<size_t>(stride) * height);
                out.x = left;
                out.y = top;
                out.width = width;
                out.height = height;
                out.stride = stride;
                ok = true;
            } catch (const std::bad_alloc&) {
                out = DesktopScreenImage();
                error = TrF("Not enough memory for a {0}x{1} image.", width, height);
            }
        }
        SelectObject(memory, previous);
    }
    if (memory) DeleteDC(memory);
    if (dib) DeleteObject(dib);
    ReleaseDC(nullptr, screen);
    return ok;
}

bool CaptureScreenImage(DesktopScreenImage& out, std::string& error) {
    return CaptureScreenPixels(out, error, nullptr);
}

bool CaptureScreenArea(int x, int y, int width, int height, DesktopScreenImage& out, std::string& error,
                       bool withPointer) {
    const int area[4] = {x, y, width, height};
    return CaptureScreenPixels(out, error, area, withPointer);
}

bool CanCapturePointer() { return true; }

// DWM draws the source into the destination itself, live: what Explorer's
// taskbar thumbnails are. A minimized window shows as it last looked, which
// PrintWindow cannot give - it draws nothing for a minimized window.
uint64_t ShowWindowThumbnail(uint64_t destinationId, uint64_t sourceId, int x, int y, int width, int height) {
    const HWND destination = ToHwnd(destinationId);
    const HWND source = ToHwnd(sourceId);
    if (!IsWindow(destination) || !IsWindow(source) || destination == source) return 0;
    HTHUMBNAIL thumbnail = nullptr;
    if (FAILED(DwmRegisterThumbnail(destination, source, &thumbnail)) || !thumbnail) return 0;
    // The source's proportions, centred in the rectangle.
    RECT target = {x, y, x + width, y + height};
    SIZE size = {};
    if (SUCCEEDED(DwmQueryThumbnailSourceSize(thumbnail, &size)) && size.cx > 0 && size.cy > 0) {
        const double scale = std::min({1.0, static_cast<double>(width) / size.cx,
                                       static_cast<double>(height) / size.cy});
        const int w = std::max(1, static_cast<int>(size.cx * scale + 0.5));
        const int h = std::max(1, static_cast<int>(size.cy * scale + 0.5));
        target.left = x + (width - w) / 2;
        target.top = y + (height - h) / 2;
        target.right = target.left + w;
        target.bottom = target.top + h;
    }
    DWM_THUMBNAIL_PROPERTIES properties = {};
    properties.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY | DWM_TNP_SOURCECLIENTAREAONLY;
    properties.rcDestination = target;
    properties.fVisible = TRUE;
    properties.opacity = 255;
    properties.fSourceClientAreaOnly = FALSE;
    if (FAILED(DwmUpdateThumbnailProperties(thumbnail, &properties))) {
        DwmUnregisterThumbnail(thumbnail);
        return 0;
    }
    return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(thumbnail));
}

void HideWindowThumbnail(uint64_t thumbnail) {
    DwmUnregisterThumbnail(reinterpret_cast<HTHUMBNAIL>(static_cast<uintptr_t>(thumbnail)));
}

bool CaptureWindowImage(uint64_t id, DesktopScreenImage& out, std::string& error) {
    const HWND hwnd = ToHwnd(id);
    if (id == 0 || !IsWindow(hwnd)) {
        error = Tr("The window is gone.");
        return false;
    }
    if (IsIconic(hwnd)) {
        error = Tr("The window is minimized.");
        return false;
    }
    RECT rect = {};
    if (!GetWindowRect(hwnd, &rect) || rect.right <= rect.left || rect.bottom <= rect.top) {
        error = Tr("The window has no size.");
        return false;
    }
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    HDC screen = GetDC(nullptr);
    if (!screen) {
        error = Tr("No screen: this program runs without a desktop.");
        return false;
    }
    BITMAPINFO bitmap = {};
    bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmap.bmiHeader.biWidth = width;
    bitmap.bmiHeader.biHeight = -height;   // rows top to bottom
    bitmap.bmiHeader.biPlanes = 1;
    bitmap.bmiHeader.biBitCount = 32;
    bitmap.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(screen, &bitmap, DIB_RGB_COLORS, &bits, nullptr, 0);
    HDC memory = dib ? CreateCompatibleDC(screen) : nullptr;
    bool ok = false;
    if (!dib || !memory || !bits) {
        error = TrF("Not enough memory for a {0}x{1} image.", width, height);
    } else {
        HGDIOBJ previous = SelectObject(memory, dib);
        // PW_RENDERFULLCONTENT (Windows 8.1): the window draws itself into
        // the bitmap, DirectX and the browsers' content included, even where
        // other windows cover it on the screen.
        constexpr UINT kRenderFullContent = 0x00000002;
        if (!PrintWindow(hwnd, memory, kRenderFullContent)) {
            error = Tr("The window did not draw itself.");
        } else {
            GdiFlush();
            const int stride = width * 4;
            try {
                out.pixels.assign(static_cast<const uint8_t*>(bits),
                                  static_cast<const uint8_t*>(bits) + static_cast<size_t>(stride) * height);
                out.x = rect.left;
                out.y = rect.top;
                out.width = width;
                out.height = height;
                out.stride = stride;
                ok = true;
            } catch (const std::bad_alloc&) {
                out = DesktopScreenImage();
                error = TrF("Not enough memory for a {0}x{1} image.", width, height);
            }
        }
        SelectObject(memory, previous);
    }
    if (memory) DeleteDC(memory);
    if (dib) DeleteObject(dib);
    ReleaseDC(nullptr, screen);
    return ok;
}

bool CaptureScreen(const std::string& pngPath, std::string& error) {
    DesktopScreenImage shot;
    if (!CaptureScreenImage(shot, error)) return false;
    // The rows are already cairo's RGB24 layout, so the surface sits on them.
    cairo_surface_t* surface = cairo_image_surface_create_for_data(shot.pixels.data(), CAIRO_FORMAT_RGB24,
                                                                   shot.width, shot.height, shot.stride);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        error = TrF("Could not wrap the screen image: {0}", cairo_status_to_string(cairo_surface_status(surface)));
        cairo_surface_destroy(surface);
        return false;
    }
    const bool written = WindowsIcons::WriteSurfacePng(surface, pngPath);
    cairo_surface_destroy(surface);
    if (!written) {
        error = TrF("Could not write \"{0}\".", pngPath);
        return false;
    }
    return true;
}

// ===== APPLICATIONS =====

bool ListNativeApplications(int iconSize, std::vector<UCDesktopEntry>& out) {
    ComScope com;   // the shell's icon extraction is COM
    const int size = std::max(16, iconSize);
    std::set<std::wstring> seen;   // relative paths: the user's shortcut shadows the machine's
    for (const fs::path& root : StartMenuDirectories()) {
        std::error_code ec;
        if (!fs::is_directory(root, ec)) continue;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
             !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            const fs::path file = it->path();
            const std::string path = PathToUtf8(file);
            if (!IsShellLinkPath(path)) continue;
            std::error_code relativeError;
            const std::wstring relative = LowerCase(fs::relative(file, root, relativeError).native());
            if (relativeError || !seen.insert(relative).second) continue;

            UCShellLink link;
            if (!ReadShellLink(path, link) || !IsApplicationShortcut(link)) continue;

            UCDesktopEntry entry;
            entry.kind = UCDesktopEntry::Kind::Application;
            entry.name = ShortcutDisplayName(file);
            entry.comment = Narrow(ResolveIndirectString(Widen(link.description)));
            entry.program = link.hostTargetPath;
            entry.workingDirectory = link.workingDirectory;
            entry.shortcutPath = path;
            // A window's appClass is its program's name: the same name here
            // lets MatchApplication tie the two together.
            if (!entry.program.empty()) entry.startupWMClass = Narrow(StemOf(Widen(entry.program)));
            const std::string key = "lnk|" + path + "|" + link.iconLocation + "|" + std::to_string(link.iconIndex) +
                                    "|" + link.targetPath + "|" + std::to_string(size);
            entry.iconFile = CachedIconFile(key, [&path, size]() { return LoadNativeFileIconPixmap(path, size); });
            out.push_back(std::move(entry));
        }
    }
    ListPackagedApplications(size, out);
    return true;
}

std::string AppUserModelIdIconFile(const std::string& appUserModelId, int size) {
    if (appUserModelId.empty()) return std::string();
    ComScope com;
    return AppsFolderApplication(appUserModelId, size).iconFile;
}

bool LaunchPackagedApplication(const std::string& appUserModelId, std::string& error) {
    ComScope com;
    const std::wstring id = Widen(appUserModelId);
    // With no one at the shell window a Store application proper is started
    // into a frame nobody draws: the activation, or the Applications folder
    // after it, reports a start and nothing shows. A packaged desktop program
    // (Windows Terminal) has a window of its own and starts as ever, and so
    // does a desktop program's id, which names no package. The manifest says
    // which it is; one it does not say it for is tried.
    const bool noHost = !Win32::StoreApplicationsCanShow();
    const WindowsPackage::ApplicationKind kind =
        noHost ? WindowsPackage::KindOfApplication(id) : WindowsPackage::ApplicationKind::Unknown;
    if (kind == WindowsPackage::ApplicationKind::Hosted) {
        error = Win32::StoreApplicationsUnavailableReason();
        return false;
    }
    IApplicationActivationManager* manager = nullptr;
    HRESULT hr = CoCreateInstance(kClsidApplicationActivationManager, nullptr, CLSCTX_LOCAL_SERVER,
                                  __uuidof(IApplicationActivationManager), reinterpret_cast<void**>(&manager));
    if (SUCCEEDED(hr)) {
        DWORD processId = 0;
        hr = manager->ActivateApplication(id.c_str(), nullptr, AO_NONE, &processId);
        Release(manager);
        if (SUCCEEDED(hr)) return true;
    }
    // A package's application of a kind its manifest did not tell, refused
    // while no one could draw it: the Applications folder below would run
    // the same activation and call it started.
    if (noHost && kind == WindowsPackage::ApplicationKind::Unknown && id.find(L'!') != std::wstring::npos) {
        char code[16] = {};
        std::snprintf(code, sizeof code, "0x%08lX", static_cast<unsigned long>(hr));
        debugOutput << "UltraCanvas: " << appUserModelId << " was not activated (" << code
                    << ") and no one holds the shell window" << std::endl;
        error = Win32::StoreApplicationsUnavailableReason();
        return false;
    }
    // The shell's own way in: the Applications folder's item, opened.
    const std::wstring item = L"shell:AppsFolder\\" + id;
    SHELLEXECUTEINFOW info = {};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_FLAG_NO_UI;
    info.lpFile = item.c_str();
    info.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&info)) return true;
    char code[16] = {};
    std::snprintf(code, sizeof code, "0x%08lX", static_cast<unsigned long>(hr));
    error = TrF("\"{0}\" could not be started (error {1}).", appUserModelId, std::string(code));
    return false;
}

bool LaunchPackageProgram(const std::string& program, const std::vector<std::string>& arguments) {
    if (!WindowsPackage::IsRunningFromPackage()) return false;
    const std::string appId = WindowsPackage::ApplicationIdOfProgram(PathFromUtf8(program));
    if (appId.empty()) return false;
    const std::wstring appUserModelId = WindowsPackage::CurrentPackageFamilyName() + L"!" + Widen(appId);
    // The arguments as one command line, quoted to the rule CommandLineToArgvW
    // and the C runtime read it by (as LaunchDetachedProcess joins them).
    std::wstring commandLine;
    for (const std::string& argument : arguments) {
        if (!commandLine.empty()) commandLine += L' ';
        const std::wstring wide = Widen(argument);
        if (!wide.empty() && wide.find_first_of(L" \t\"") == std::wstring::npos) {
            commandLine += wide;
            continue;
        }
        commandLine += L'"';
        size_t backslashes = 0;
        for (wchar_t c : wide) {
            if (c == L'\\') { ++backslashes; continue; }
            if (c == L'"') commandLine.append(backslashes * 2 + 1, L'\\');
            else commandLine.append(backslashes, L'\\');
            backslashes = 0;
            commandLine += c;
        }
        commandLine.append(backslashes * 2, L'\\');
        commandLine += L'"';
    }
    ComScope com;
    IApplicationActivationManager* manager = nullptr;
    HRESULT hr = CoCreateInstance(kClsidApplicationActivationManager, nullptr, CLSCTX_LOCAL_SERVER,
                                  __uuidof(IApplicationActivationManager), reinterpret_cast<void**>(&manager));
    if (SUCCEEDED(hr)) {
        DWORD processId = 0;
        LeaveLaunchScreenForNextStart();   // the system starts it: no environment of ours
        hr = manager->ActivateApplication(appUserModelId.c_str(), commandLine.empty() ? nullptr : commandLine.c_str(),
                                          AO_NONE, &processId);
        Release(manager);
    }
    if (FAILED(hr)) {
        char code[16] = {};
        std::snprintf(code, sizeof code, "0x%08lX", static_cast<unsigned long>(hr));
        debugOutput << "UltraCanvas: " << Narrow(appUserModelId) << " could not be started as the package's application ("
                    << code << "); starting " << program << " as a process" << std::endl;
        return false;
    }
    return true;
}

bool LaunchShortcut(const std::string& shortcutPath, std::string& error) {
    // While this desktop is the shell, a shortcut to a bare explorer.exe
    // (the Start menu's "File Explorer") would start a second desktop:
    // Explorer takes over as the shell when it starts with nothing to open
    // and no taskbar of its own around. Given a folder, it is a window.
    if (!ExplorerTaskbarRunning()) {
        UCShellLink link;
        if (ReadShellLink(shortcutPath, link) && link.arguments.empty()) {
            const std::string target = link.hostTargetPath.empty() ? link.targetPath : link.hostTargetPath;
            if (!target.empty() && _wcsicmp(FileNameOf(Widen(target)).c_str(), L"explorer.exe") == 0) {
                // This PC, the folder Explorer itself opens on a click.
                return LaunchDetachedProcess({target, "::{20D04FE0-3AEA-1069-A2D8-08002B30309D}"},
                                             link.workingDirectory, error);
            }
        }
    }
    return FileAssociations::OpenWithDefaultApplication({shortcutPath}, error);
}

// ===== IN PLACE OF THE SYSTEM'S DESKTOP =====

// Both switches below are values under HKEY_CURRENT_USER, and a packaged
// program's writes there land in the package's own registry, which sign-in
// never reads: from an MSIX package the switch would report success and change
// nothing (UltraCanvasWindowsPackage.h).
//
// Instead of Explorer there is one more condition. The Microsoft Store
// applications - Windows' own Settings, Windows Security, the Store - sit in
// frames the session's shell host draws, and without Explorer Windows has
// such a host only where it ships ShellAppRuntime.exe (Windows 11), which
// UltraCanvasShellGuard starts. Where it does not (Windows 10) a desktop
// instead of Explorer would leave the user without them, so that switch is
// not made there: beside Explorer is the way. An account that already runs
// instead is not touched - it reads back as Instead, and goes beside or back.
namespace {
    bool HasStoreApplicationHost() {
        wchar_t system[MAX_PATH] = {};
        const UINT n = GetSystemDirectoryW(system, MAX_PATH);
        if (n == 0 || n >= MAX_PATH) return false;
        const std::wstring host = std::wstring(system, n) + L"\\ShellAppRuntime.exe";
        const DWORD attributes = GetFileAttributesW(host.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
    }
} // namespace

std::string SystemDesktopSwitchUnavailableReason(DesktopReplacement how) {
    if (WindowsPackage::IsRunningFromPackage()) {
        return Tr("This UltraDesktop runs from an MSIX package (the Microsoft Store version), and Windows keeps a "
                  "packaged program's settings inside the package, where sign-in never sees them - so it cannot "
                  "become the Windows desktop. To use UltraDesktop as your desktop, install it with the UltraCanvas "
                  "installer.");
    }
    if (how == DesktopReplacement::Instead && !HasStoreApplicationHost()) {
        return Tr("A desktop instead of Explorer needs Windows 11: on this Windows only Explorer can show Microsoft "
                  "Store applications, Windows' own Settings among them. Beside Explorer, everything keeps working.");
    }
    return {};
}

bool CanReplaceSystemDesktop(DesktopReplacement how) {
    if (WindowsPackage::IsRunningFromPackage()) return false;
    if (how == DesktopReplacement::Instead) return HasStoreApplicationHost();
    return how == DesktopReplacement::Beside;
}

DesktopReplacement GetSystemDesktopReplacement() {
    if (ShellIsOurGuard()) return DesktopReplacement::Instead;
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ, nullptr, nullptr, &size) == ERROR_SUCCESS)
        return DesktopReplacement::Beside;
    return DesktopReplacement::Off;
}

bool ReplaceSystemDesktop(const std::string& program, const std::vector<std::string>& arguments,
                          DesktopReplacement how, std::string& error) {
    if (const std::string why = SystemDesktopSwitchUnavailableReason(how); !why.empty()) {
        error = why;
        return false;
    }
    const std::wstring wideProgram = Widen(program);
    // The program always in quotes: "C:\Program Files\..." has a space.
    std::wstring command = L"\"" + wideProgram + L"\"";
    for (const std::string& argument : arguments) command += L" " + QuoteArgument(Widen(argument));

    if (how == DesktopReplacement::Instead) {
        // The guard, never the desktop itself: a desktop that crashes, or
        // was half removed, must still leave the user a screen to work on.
        const size_t slash = wideProgram.find_last_of(L"\\/");
        const std::wstring guard =
            (slash == std::wstring::npos ? std::wstring() : wideProgram.substr(0, slash + 1)) + kShellGuardProgram;
        const DWORD attributes = GetFileAttributesW(guard.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
            error = TrF("{0} is not installed beside {1}. It is what brings Explorer back if the desktop fails, so "
                        "without it the switch is not made.",
                        Narrow(kShellGuardProgram), program);
            return false;
        }
        const std::wstring shell = L"\"" + guard + L"\" " + command;
        const DWORD bytes = static_cast<DWORD>((shell.size() + 1) * sizeof(wchar_t));
        if (!WriteValue(kWinlogonKey, kShellValue, REG_SZ, shell.c_str(), bytes)) {
            error = Tr("Windows did not let this account change its shell: the Winlogon key could not be written.");
            return false;
        }
        // Not also beside: one desktop at sign-in. Explorer's taskbar goes
        // back to how it was - the next session has no Explorer to hide,
        // and the way back must find it as the user left it.
        std::string ignored;
        RemoveRunValue(ignored);
        GiveTaskbarBack();
        return true;
    }

    // The taskbar as it is now, recorded once: switching again must not
    // record the hidden taskbar as the one to come back to.
    const bool explorer = ExplorerTaskbarRunning();
    DWORD recorded = 0;
    if (explorer && !ReadDword(kShellStateKey, kTaskbarStateValue, recorded)) {
        const DWORD state = TaskbarState();
        WriteValue(kShellStateKey, kTaskbarStateValue, REG_DWORD, &state, sizeof(state));
    }
    const DWORD bytes = static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t));
    if (!WriteValue(kRunKey, kRunValue, REG_SZ, command.c_str(), bytes)) {
        error = Tr("Windows did not let this account start a program at sign-in: the Run key could not be written.");
        return false;
    }
    // Beside Explorer from now on, not instead of it.
    if (!RemoveOurShell(error)) return false;
    if (explorer) SetTaskbarState(ABS_AUTOHIDE | ABS_ALWAYSONTOP);
    return true;
}

bool RestoreSystemDesktop(std::string& error) {
    // From the package a removal would be the package's alone as well. With
    // nothing replaced there is nothing to undo; otherwise the installed copy
    // that made the switch is the one that can take it back.
    if (WindowsPackage::IsRunningFromPackage()) {
        if (GetSystemDesktopReplacement() == DesktopReplacement::Off) return true;
        error = Tr("UltraDesktop was made the Windows desktop by the copy the UltraCanvas installer installed. "
                   "Switch back from that copy (UltraDesktop or UOS-Settings from the installer's Start menu "
                   "folder): this one runs from an MSIX package (the Microsoft Store version), whose registry "
                   "changes sign-in never sees.");
        return false;
    }
    if (!RemoveRunValue(error)) return false;
    if (!RemoveOurShell(error)) return false;
    // The taskbar as it was. Kept for later when Explorer is not running to
    // be given it.
    GiveTaskbarBack();
    return true;
}

bool IsSystemDesktopRunning() {
    return ExplorerTaskbarRunning();
}

// ===== THE END OF THE SESSION =====

bool CanEndSession() { return true; }

bool EndSession(SessionEnd how, std::string& error) {
    // A planned end, as the Start menu's: the reason Windows records.
    const DWORD reason = SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED;
    UINT flags = EWX_LOGOFF;
    if (how != SessionEnd::SignOut) {
        // Every account that may shut the computer down holds the privilege
        // switched off; a program switches it on for itself first.
        if (!EnablePrivilege(SE_SHUTDOWN_NAME)) {
            error = Tr("This account is not allowed to shut the computer down.");
            return false;
        }
        flags = how == SessionEnd::Restart ? EWX_REBOOT : EWX_POWEROFF;
    }
    if (!ExitWindowsEx(flags, reason)) {
        error = TrF("Windows refused (error {0}).", GetLastError());
        return false;
    }
    return true;
}

bool CanLockSession() { return true; }

bool LockSession(std::string& error) {
    // What Win+L does: the secure desktop shows, and the session reports
    // WTS_SESSION_LOCK to UltraCanvasSessionLock's listeners.
    if (!LockWorkStation()) {
        error = TrF("Windows did not lock the screen (error {0}).", GetLastError());
        return false;
    }
    return true;
}

// ===== THE DISPLAYS =====

// Settings is a Microsoft Store application: there is nothing to open while
// none of them can show a window (a desktop instead of Explorer where
// Windows has no host for them, Windows 10).
bool CanOpenDisplaySettings() { return Win32::StoreApplicationsCanShow(); }

bool OpenDisplaySettings(std::string& error) {
    if (!Win32::StoreApplicationsCanShow()) {
        error = Win32::StoreApplicationsUnavailableReason();
        return false;
    }
    // Settings > System > Display, where the monitors are arranged and the
    // main display is chosen.
    const auto result = reinterpret_cast<INT_PTR>(
            ::ShellExecuteW(nullptr, L"open", L"ms-settings:display", nullptr, nullptr, SW_SHOWNORMAL));
    if (result <= 32) {
        error = Tr("Windows' display settings did not open.");
        return false;
    }
    return true;
}

// ===== THE LOUDSPEAKER =====

namespace {
    // What the endpoint is connected to: the sound card's place in Windows'
    // device tree ("HDAUDIO\\...", "USB\\...", "BTHENUM\\..."). The endpoint's
    // own place says only that it is one ("SWD\\MMDEVAPI\\..."), so the way goes
    // through its topology. Empty where that is refused.
    std::string EndpointHardware(IMMDeviceEnumerator* enumerator, IMMDevice* endpoint) {
        std::string place;
        IDeviceTopology* topology = nullptr;
        if (FAILED(endpoint->Activate(__uuidof(IDeviceTopology), CLSCTX_ALL, nullptr,
                                      reinterpret_cast<void**>(&topology))) || !topology) {
            return place;
        }
        IConnector* connector = nullptr;
        LPWSTR adapterId = nullptr;
        if (SUCCEEDED(topology->GetConnector(0, &connector)) && connector &&
            SUCCEEDED(connector->GetDeviceIdConnectedTo(&adapterId)) && adapterId) {
            IMMDevice* adapter = nullptr;
            IPropertyStore* properties = nullptr;
            if (SUCCEEDED(enumerator->GetDevice(adapterId, &adapter)) && adapter &&
                SUCCEEDED(adapter->OpenPropertyStore(STGM_READ, &properties)) && properties) {
                PROPVARIANT value;
                PropVariantInit(&value);
                if (SUCCEEDED(properties->GetValue(kKeyDeviceInstanceId, &value)) && value.vt == VT_LPWSTR && value.pwszVal) {
                    place = Narrow(value.pwszVal);
                }
                PropVariantClear(&value);
            }
            Release(properties);
            Release(adapter);
        }
        if (adapterId) CoTaskMemFree(adapterId);
        Release(connector);
        Release(topology);
        return place;
    }

    // The default playback endpoint's volume control, with the endpoint's
    // name and, asked for, what it is; nullptr with the reason in `error`.
    // The caller releases it.
    IAudioEndpointVolume* DefaultOutputVolume(std::string& name, std::string& error, AudioOutputHints* hints = nullptr) {
        IMMDeviceEnumerator* enumerator = nullptr;
        if (FAILED(CoCreateInstance(kClsidMMDeviceEnumerator, nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                    reinterpret_cast<void**>(&enumerator)))) {
            error = Tr("Windows audio is not available.");
            return nullptr;
        }
        IMMDevice* device = nullptr;
        const HRESULT found = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
        if (SUCCEEDED(found) && device && hints) {
            // Bluetooth's enumerators are BTHENUM (music), BTHHFENUM (calls)
            // and the ones for Bluetooth LE, which begin the same way.
            if (EndpointHardware(enumerator, device).rfind("BTH", 0) == 0) hints->bus = "bluetooth";
        }
        Release(enumerator);
        if (FAILED(found) || !device) {
            error = Tr("No loudspeaker is set as the default output.");
            return nullptr;
        }
        IPropertyStore* properties = nullptr;
        if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &properties)) && properties) {
            PROPVARIANT value;
            PropVariantInit(&value);
            if (SUCCEEDED(properties->GetValue(kKeyDeviceFriendlyName, &value)) && value.vt == VT_LPWSTR && value.pwszVal) {
                name = Narrow(value.pwszVal);
            }
            PropVariantClear(&value);
            PropVariantInit(&value);
            if (hints && SUCCEEDED(properties->GetValue(kKeyEndpointFormFactor, &value)) && value.vt == VT_UI4) {
                if (value.ulVal == Headphones) hints->formFactor = "headphone";
                else if (value.ulVal == Headset) hints->formFactor = "headset";
                else if (value.ulVal == Speakers) hints->formFactor = "speaker";
            }
            PropVariantClear(&value);
            Release(properties);
        }
        IAudioEndpointVolume* volume = nullptr;
        const HRESULT opened = device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
                                                reinterpret_cast<void**>(&volume));
        Release(device);
        if (FAILED(opened) || !volume) {
            error = Tr("The output's volume control could not be opened.");
            return nullptr;
        }
        return volume;
    }
} // namespace

DesktopAudioOutput ReadAudioOutput() {
    ComScope com;
    DesktopAudioOutput out;
    AudioOutputHints hints;
    IAudioEndpointVolume* volume = DefaultOutputVolume(out.device, out.error, &hints);
    if (!volume) return out;
    float level = 0.0f;
    BOOL muted = FALSE;
    if (SUCCEEDED(volume->GetMasterVolumeLevelScalar(&level)) && SUCCEEDED(volume->GetMute(&muted))) {
        out.available = true;
        out.volumePercent = static_cast<int>(level * 100.0f + 0.5f);
        out.muted = muted != FALSE;
        DescribeAudioOutput(out, hints);
    } else {
        out.error = Tr("The output's volume could not be read.");
    }
    Release(volume);
    return out;
}

bool SetAudioOutputVolume(int percent, std::string& error) {
    ComScope com;
    std::string name;
    IAudioEndpointVolume* volume = DefaultOutputVolume(name, error);
    if (!volume) return false;
    const float level = static_cast<float>(std::clamp(percent, 0, 100)) / 100.0f;
    const bool ok = SUCCEEDED(volume->SetMasterVolumeLevelScalar(level, nullptr));
    if (!ok) error = Tr("The output's volume could not be set.");
    Release(volume);
    return ok;
}

bool SetAudioOutputMuted(bool muted, std::string& error) {
    ComScope com;
    std::string name;
    IAudioEndpointVolume* volume = DefaultOutputVolume(name, error);
    if (!volume) return false;
    const bool ok = SUCCEEDED(volume->SetMute(muted ? TRUE : FALSE, nullptr));
    if (!ok) error = Tr("The output could not be muted.");
    Release(volume);
    return ok;
}

// ===== THE MICROPHONES =====

namespace {
    // `visit` with the volume control of every microphone that is connected,
    // the default one first. False with the reason when there is none.
    bool ForEachMicrophone(std::string& error,
                           const std::function<void(IMMDevice* device, IAudioEndpointVolume* volume)>& visit) {
        IMMDeviceEnumerator* enumerator = nullptr;
        if (FAILED(CoCreateInstance(kClsidMMDeviceEnumerator, nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                    reinterpret_cast<void**>(&enumerator)))) {
            error = Tr("Windows audio is not available.");
            return false;
        }
        const auto idOf = [](IMMDevice* device) {
            std::wstring id;
            LPWSTR text = nullptr;
            if (SUCCEEDED(device->GetId(&text)) && text) id = text;
            if (text) CoTaskMemFree(text);
            return id;
        };
        std::vector<IMMDevice*> devices;
        std::wstring defaultId;
        IMMDevice* first = nullptr;
        if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eCapture, eConsole, &first)) && first) {
            defaultId = idOf(first);
            devices.push_back(first);
        }
        IMMDeviceCollection* all = nullptr;
        if (SUCCEEDED(enumerator->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, &all)) && all) {
            UINT count = 0;
            all->GetCount(&count);
            for (UINT i = 0; i < count; ++i) {
                IMMDevice* device = nullptr;
                if (FAILED(all->Item(i, &device)) || !device) continue;
                if (!defaultId.empty() && idOf(device) == defaultId) Release(device);
                else devices.push_back(device);
            }
        }
        Release(all);
        Release(enumerator);
        bool any = false;
        for (IMMDevice* device : devices) {
            IAudioEndpointVolume* volume = nullptr;
            if (SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
                                           reinterpret_cast<void**>(&volume))) && volume) {
                any = true;
                visit(device, volume);
            }
            Release(volume);
            Release(device);
        }
        if (!any) error = Tr("No microphone is connected.");
        return any;
    }

    std::string EndpointName(IMMDevice* device) {
        std::string name;
        IPropertyStore* properties = nullptr;
        if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &properties)) && properties) {
            PROPVARIANT value;
            PropVariantInit(&value);
            if (SUCCEEDED(properties->GetValue(kKeyDeviceFriendlyName, &value)) && value.vt == VT_LPWSTR && value.pwszVal) {
                name = Narrow(value.pwszVal);
            }
            PropVariantClear(&value);
        }
        Release(properties);
        return name;
    }
} // namespace

DesktopAudioInput ReadAudioInput() {
    ComScope com;
    DesktopAudioInput out;
    bool allMuted = true;
    int count = 0;
    out.available = ForEachMicrophone(out.error, [&](IMMDevice* device, IAudioEndpointVolume* volume) {
        if (count++ == 0) out.device = EndpointName(device);
        BOOL muted = FALSE;
        if (FAILED(volume->GetMute(&muted)) || !muted) allMuted = false;
    });
    out.count = count;
    out.muted = out.available && allMuted;
    return out;
}

bool SetAudioInputsMuted(bool muted, std::string& error) {
    ComScope com;
    // Every one is tried, also after one that refused: switching off, as few
    // as possible stay on
    bool all = true;
    if (!ForEachMicrophone(error, [&](IMMDevice*, IAudioEndpointVolume* volume) {
            if (FAILED(volume->SetMute(muted ? TRUE : FALSE, nullptr))) all = false;
        })) {
        return false;
    }
    if (!all) error = Tr("Windows refused to switch a microphone.");
    return all;
}

// ===== THE CAMERAS =====
// Settings > Privacy & security > Camera: "Let apps access your camera" and
// the desktop applications' switch under it, which are this person's own;
// "Camera access" above them is the administrator's, for the whole computer.

namespace {
    constexpr wchar_t kCameraConsentKey[] =
        L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\webcam";
    constexpr wchar_t kCameraDesktopAppsKey[] =
        L"Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\webcam\\NonPackaged";
    // Kept while the cameras are off: desktop applications were not allowed
    // to use them before either, and are not when they are on again
    constexpr wchar_t kCameraDesktopAppsWereDenied[] = L"CameraDesktopAppsWereDenied";

    bool ConsentDenied(HKEY root, const wchar_t* subKey) {
        wchar_t value[32] = {};
        DWORD size = sizeof(value);
        return RegGetValueW(root, subKey, L"Value", RRF_RT_REG_SZ, nullptr, value, &size) == ERROR_SUCCESS &&
               _wcsicmp(value, L"Deny") == 0;
    }

    bool WriteConsent(const wchar_t* subKey, bool allow) {
        const std::wstring value = allow ? L"Allow" : L"Deny";
        return WriteValue(subKey, L"Value", REG_SZ, value.c_str(),
                          static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    }

    // The cameras that are connected (KSCATEGORY_VIDEO_CAMERA)
    int CountCameras() {
        GUID category = {0xE5323777, 0xF976, 0x4F5B, {0x9B, 0x55, 0xB9, 0x46, 0x99, 0xC4, 0x6E, 0x44}};
        ULONG length = 0;
        if (CM_Get_Device_Interface_List_SizeW(&length, &category, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) !=
                CR_SUCCESS || length < 2) {
            return 0;
        }
        std::vector<wchar_t> names(length, L'\0');
        if (CM_Get_Device_Interface_ListW(&category, nullptr, names.data(), length,
                                          CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS) {
            return 0;
        }
        // One name after the other, each ended by a zero, an empty one last
        int count = 0;
        for (size_t at = 0; at < names.size() && names[at] != L'\0'; at += std::wcslen(&names[at]) + 1) ++count;
        return count;
    }
} // namespace

DesktopCameras ReadCameras() {
    DesktopCameras out;
    out.count = CountCameras();
    if (out.count == 0) {
        out.error = Tr("No camera is connected.");
        return out;
    }
    if (ConsentDenied(HKEY_LOCAL_MACHINE, kCameraConsentKey)) {
        out.off = true;
        out.error = Tr("The cameras are switched off for the whole computer, which an administrator changes in "
                       "Windows' privacy settings.");
        return out;
    }
    out.off = ConsentDenied(HKEY_CURRENT_USER, kCameraConsentKey);
    if (WindowsPackage::IsRunningFromPackage()) {
        // An MSIX package's registry changes are its own; Windows never sees them
        out.error = Tr("This copy runs from the Microsoft Store and can't switch the cameras. Windows' privacy "
                       "settings can.");
        return out;
    }
    out.switchable = true;
    return out;
}

bool SetCamerasOff(bool off, std::string& error) {
    const DesktopCameras state = ReadCameras();
    if (!state.switchable) {
        error = state.error;
        return false;
    }
    if (state.off == off) return true;
    if (off) {
        const DWORD wereDenied = ConsentDenied(HKEY_CURRENT_USER, kCameraDesktopAppsKey) ? 1 : 0;
        WriteValue(kShellStateKey, kCameraDesktopAppsWereDenied, REG_DWORD, &wereDenied, sizeof(wereDenied));
    }
    DWORD wereDenied = 0;
    const bool keepDenied = !off && ReadDword(kShellStateKey, kCameraDesktopAppsWereDenied, wereDenied) && wereDenied != 0;
    bool written = WriteConsent(kCameraConsentKey, !off);
    if (!keepDenied) written = WriteConsent(kCameraDesktopAppsKey, !off) && written;
    if (!off) RegDeleteKeyValueW(HKEY_CURRENT_USER, kShellStateKey, kCameraDesktopAppsWereDenied);
    if (!written) error = Tr("The system refused to switch the camera.");
    return written;
}

// ===== DEVICES =====

void ReadDeviceActivity(DesktopDeviceActivity& activity) {
    ComScope com;
    ProbeAudio(activity);
    ProbeCamera(activity);
    ProbeBattery(activity);
    ProbeKeyboardLayout(activity);
}

// ===== THE MONITOR =====

struct MonitorState : WindowsMonitorState {};

MonitorState* MonitorOpen() {
    auto* state = new MonitorState();
    state->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    state->registryChanged = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!state->wake) {
        if (state->registryChanged) CloseHandle(state->registryChanged);
        delete state;
        return nullptr;
    }
    return state;
}

// The hooks are set on the first call, which is on the monitor's thread:
// their events are delivered to that thread and run inside PeekMessage,
// pumped here. The wait also wakes every 200 ms to pump: the wake bit a
// queued WinEvent sets is not one of the documented QS_ALLINPUT bits, and a
// late taskbar is better than a stale one.
bool MonitorWait(MonitorState* state) {
    if (!state || !state->wake) return false;
    if (!state->started) StartWatching(state);
    for (;;) {
        HANDLE handles[2] = {state->wake, state->registryChanged};
        const DWORD count = (state->registryChanged && state->watchedKey) ? 2 : 1;
        const DWORD result = MsgWaitForMultipleObjectsEx(count, handles, 200, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (result == WAIT_OBJECT_0) {   // woken to stop
            StopWatching(state);
            return false;
        }
        if (count == 2 && result == WAIT_OBJECT_0 + 1) {
            ArmRegistryWatch(state);
            return true;
        }
        if (result == WAIT_OBJECT_0 + count || result == WAIT_TIMEOUT) {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
            if (state->changed) {
                state->changed = false;
                return true;
            }
            continue;
        }
        StopWatching(state);
        return false;
    }
}

void MonitorWake(MonitorState* state) {
    if (state && state->wake) SetEvent(state->wake);
}

void MonitorClose(MonitorState* state) {
    if (!state) return;
    // The hooks went with the thread that set them (StopWatching); a monitor
    // that never waited set none.
    if (state->watchedKey) RegCloseKey(state->watchedKey);
    if (state->registryChanged) CloseHandle(state->registryChanged);
    if (state->wake) CloseHandle(state->wake);
    delete state;
}

// ===== A SHORTCUT FOR THE WHOLE DESKTOP =====

struct ShortcutState {
    int id = 0;
    UINT modifiers = 0;
    UINT key = 0;
    HANDLE wake = nullptr;
    bool registered = false;
    // "Super" alone: a tap of the Win key, through a low-level hook.
    bool winTap = false;
    HHOOK hook = nullptr;
    WinKeyTap tap;
    // Taken from the system (StartExclusive): a low-level hook that swallows
    // the key with exactly `modifiers` held, press and release, so neither
    // the foreground program nor the system's own use of it (Print Screen
    // for the Snipping Tool) sees it. `held` keeps the release with the
    // press it follows; `pressed` is the news for ShortcutWait.
    bool exclusive = false;
    bool held = false;
    bool pressed = false;
};

ShortcutState* ShortcutOpen(const std::string& accelerator, std::string& error, bool exclusive) {
    // "Super+V" -> MOD_WIN and 'V'.
    UINT modifiers = 0;
    std::string key;
    size_t start = 0;
    while (start <= accelerator.size()) {
        size_t plus = accelerator.find('+', start);
        if (plus == start && plus + 1 == accelerator.size()) plus = std::string::npos;   // "Ctrl++"
        const std::string part =
            accelerator.substr(start, plus == std::string::npos ? std::string::npos : plus - start);
        const std::string lower = LowerAscii(part);
        if (lower == "super" || lower == "win" || lower == "meta") modifiers |= MOD_WIN;
        else if (lower == "ctrl" || lower == "control") modifiers |= MOD_CONTROL;
        else if (lower == "alt") modifiers |= MOD_ALT;
        else if (lower == "shift") modifiers |= MOD_SHIFT;
        else key = part;
        if (plus == std::string::npos) break;
        start = plus + 1;
    }
    if (key.empty()) {
        // The Win key alone is a tap of it; any other modifier alone is not
        // a shortcut.
        if (modifiers != MOD_WIN) {
            error = TrF("\"{0}\" names no key.", accelerator);
            return nullptr;
        }
        auto* state = new ShortcutState();
        state->winTap = true;
        state->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!state->wake) {
            delete state;
            error = Tr("No event for the shortcut's thread.");
            return nullptr;
        }
        return state;
    }
    const UINT vk = VirtualKeyFor(key);
    if (vk == 0) {
        error = TrF("\"{0}\" is not a key name.", key);
        return nullptr;
    }

    // Taken from the system: no hot key to register (the system may hold
    // this one - Print Screen, for the Snipping Tool), only the hook its
    // thread sets (ShortcutWait).
    if (exclusive) {
        auto* state = new ShortcutState();
        state->exclusive = true;
        state->modifiers = modifiers;
        state->key = vk;
        state->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!state->wake) {
            delete state;
            error = Tr("No event for the shortcut's thread.");
            return nullptr;
        }
        return state;
    }

    // A hot key belongs to the thread that registers it, and the shortcut's
    // own thread registers it for real (ShortcutWait). Trying it here first
    // is what lets Start report a combination another program holds.
    const int id = g_nextHotKeyId.fetch_add(1);
    if (!RegisterHotKey(nullptr, id, modifiers | MOD_NOREPEAT, vk)) {
        const DWORD reason = GetLastError();
        error = reason == ERROR_HOTKEY_ALREADY_REGISTERED
                    ? accelerator + " is taken by another program" +
                          ((modifiers & MOD_WIN) ? " (Windows keeps most Win-key shortcuts for itself)." : ".")
                    : accelerator + " cannot be registered (error " + std::to_string(reason) + ").";
        return nullptr;
    }
    UnregisterHotKey(nullptr, id);

    auto* state = new ShortcutState();
    state->id = id;
    state->modifiers = modifiers | MOD_NOREPEAT;
    state->key = vk;
    state->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!state->wake) {
        delete state;
        error = Tr("No event for the shortcut's thread.");
        return nullptr;
    }
    return state;
}

// WM_HOTKEY arrives once per press (MOD_NOREPEAT: holding the keys repeats
// nothing).
// The Win key's tap: the hook is set on the shortcut's own thread, whose
// pump (MsgWaitForMultipleObjectsEx) is where Windows calls it - promptly,
// or Windows drops a hook that keeps the keyboard waiting.
static bool WaitForWinKeyTap(ShortcutState* state) {
    if (!state->hook) {
        t_tap = &state->tap;
        state->hook = SetWindowsHookExW(WH_KEYBOARD_LL, OnLowLevelKey, ThisModule(), 0);
        if (!state->hook) {
            t_tap = nullptr;
            return false;
        }
    }
    auto finish = [state]() {
        if (state->hook) UnhookWindowsHookEx(state->hook);
        state->hook = nullptr;
        if (t_tap == &state->tap) t_tap = nullptr;
        return false;
    };
    for (;;) {
        const DWORD result = MsgWaitForMultipleObjectsEx(1, &state->wake, 200, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (result == WAIT_OBJECT_0 || result == WAIT_FAILED) return finish();   // woken to stop
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        if (state->tap.tapped) {
            state->tap.tapped = false;
            return true;
        }
    }
}

// The modifiers held as a low-level hook sees a key: their state before it.
static UINT HeldModifiers() {
    UINT held = 0;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) held |= MOD_CONTROL;
    if (GetAsyncKeyState(VK_MENU) & 0x8000) held |= MOD_ALT;
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000) held |= MOD_SHIFT;
    if ((GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000) held |= MOD_WIN;
    return held;
}

thread_local ShortcutState* t_exclusive = nullptr;

// Swallows the shortcut's key: the press with exactly its modifiers held
// (counted once, however long it is held), and the release that ends it.
// Anything else passes on.
static LRESULT CALLBACK OnExclusiveKey(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && t_exclusive) {
        const auto* key = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
        if (key->vkCode == t_exclusive->key) {
            const bool down = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
            if (down && (t_exclusive->held || HeldModifiers() == t_exclusive->modifiers)) {
                if (!t_exclusive->held) {   // not the auto-repeat of a held key
                    t_exclusive->held = true;
                    t_exclusive->pressed = true;
                }
                return 1;
            }
            if (!down && t_exclusive->held) {
                t_exclusive->held = false;
                return 1;
            }
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

// As the Win key's tap: the hook is set on the shortcut's own thread, whose
// pump is where Windows calls it - promptly, or Windows drops a hook that
// keeps the keyboard waiting.
static bool WaitForExclusiveKey(ShortcutState* state) {
    if (!state->hook) {
        t_exclusive = state;
        state->hook = SetWindowsHookExW(WH_KEYBOARD_LL, OnExclusiveKey, ThisModule(), 0);
        if (!state->hook) {
            t_exclusive = nullptr;
            return false;
        }
    }
    auto finish = [state]() {
        if (state->hook) UnhookWindowsHookEx(state->hook);
        state->hook = nullptr;
        if (t_exclusive == state) t_exclusive = nullptr;
        return false;
    };
    for (;;) {
        const DWORD result = MsgWaitForMultipleObjectsEx(1, &state->wake, 200, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (result == WAIT_OBJECT_0 || result == WAIT_FAILED) return finish();   // woken to stop
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        if (state->pressed) {
            state->pressed = false;
            return true;
        }
    }
}

bool ShortcutWait(ShortcutState* state) {
    if (!state || !state->wake) return false;
    if (state->winTap) return WaitForWinKeyTap(state);
    if (state->exclusive) return WaitForExclusiveKey(state);
    if (!state->registered) {
        if (!RegisterHotKey(nullptr, state->id, state->modifiers, state->key)) return false;
        state->registered = true;
    }
    auto finish = [state]() {
        if (state->registered) UnregisterHotKey(nullptr, state->id);
        state->registered = false;
        return false;
    };
    for (;;) {
        const DWORD result = MsgWaitForMultipleObjectsEx(1, &state->wake, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (result != WAIT_OBJECT_0 + 1) return finish();   // woken to stop, or the wait failed
        bool pressed = false;
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_HOTKEY && static_cast<int>(msg.wParam) == state->id) pressed = true;
            else DispatchMessageW(&msg);
        }
        if (pressed) return true;
    }
}

void ShortcutWake(ShortcutState* state) {
    if (state && state->wake) SetEvent(state->wake);
}

void ShortcutClose(ShortcutState* state) {
    if (!state) return;
    // Unregistered on its own thread when the wait ended.
    if (state->wake) CloseHandle(state->wake);
    delete state;
}

} // namespace DesktopShellBackend
} // namespace UltraCanvas
