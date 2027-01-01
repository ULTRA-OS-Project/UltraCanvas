// include/UltraCanvasDesktopShell.h
// The running desktop as a shell sees it: the windows other applications
// have open and which one is active, the virtual desktops, the installed
// applications a launcher lists, a screenshot of the screen, the live state
// of the devices an info panel shows (webcam on, microphone on, speaker
// playing, Bluetooth powered, Wi-Fi joined, VPN up, traffic flowing, USB
// devices attached, battery level, keyboard layout), and the counts an
// application publishes for the desktop to show beside its icon.
//
// doc-check: std::shared_ptr<UltraCanvasToolbar> taskbar; std::atomic<bool> windowsDirty;
// doc-check: example
//   for (const DesktopWindowInfo& w : UltraCanvasDesktopShell::ListWindows()) {
//       if (w.skipTaskbar) continue;
//       const uint64_t id = w.id;
//       taskbar->AddToggleButton("win-" + std::to_string(id), "", w.iconFile, [id](bool on) {
//           if (on) UltraCanvasDesktopShell::ActivateWindow(id);
//           else UltraCanvasDesktopShell::MinimizeWindow(id);
//       });
//   }
//   UltraCanvasDesktopShell::SetCurrentVirtualDesktop(2);
//   UltraCanvasDesktopShell::CaptureScreen(UltraCanvasDesktopShell::DefaultScreenshotPath());
//   DesktopDeviceActivity now = UltraCanvasDesktopShell::ReadDeviceActivity();
//
//   UltraCanvasDesktopShellMonitor monitor;
//   monitor.Start([this]() { windowsDirty.store(true); });   // background thread!
//
// This is the module the ULTRA OS desktop (Apps/UltraDesktop) is built on,
// and the reason it is a module rather than desktop code: any application
// that wants a window list, a virtual-desktop switch or a screenshot gets
// the same one, and a second implementation of EWMH cannot disagree with
// the first about which windows exist.
//
// Distinct from UltraCanvasHardwareInfo, which describes the machine (and
// which this module reads for the network, USB and Bluetooth state), and
// from IODeviceManager, which operates peripherals: this module reports
// what is *happening* on the desktop right now and acts on windows, never
// on devices.
//
// Backends: Linux/BSD (EWMH over X11 for windows and desktops, XGetImage
// for the screenshot, procfs and sysfs for the device activity) and Windows
// (EnumWindows filtered as Explorer's taskbar filters, appbars for the screen
// edges, BitBlt for the screenshot, WinEvent hooks for the monitor,
// RegisterHotKey for shortcuts, the Start menu for the applications, the
// notification area's Shell_TrayWnd for the tray icons). Where
// none exists every query answers empty with IsAvailable() false, the
// monitor polls nothing, and the platform-neutral parts - the application
// list from desktop entries, the notices, the launcher - still work.
// Version: 1.31.0 - CaptureScreenArea draws the mouse pointer where asked (CanCapturePointer);
//                  ReadAudioInput / SetAudioInputsMuted: all microphones off and on;
//                  ReadCameras / SetCamerasOff: the cameras off and on
// Version: 1.30.0 - DesktopAudioOutput::headphones and bluetooth: what the sound is played through
// Version: 1.29.0 - UltraCanvasGlobalShortcut::IsSessionManaged; the keys' names as KeyShortcut
//                  (UltraCanvasKeyShortcut.h) writes them, on every backend
// Version: 1.28.0 - DesktopScreenInfo::widthMillimetres and heightMillimetres, DiagonalInches and Dpi:
//                  how large the monitor is; pixelWidth and pixelHeight, its resolution
// Version: 1.27.0 - DesktopScreenInfo::model and builtIn: what the monitor is called on its case
//                  ("DELL U2720Q"), and whether it is the computer's own panel
// Version: 1.26.0 - DesktopScreenInfo::name: the monitor's name where the system gives one, for what
//                  is kept per monitor
// Version: 1.25.0 - DesktopNoticeKind: a notice says whether its count is the publisher's own or a
//                  total of other programs' (UltraNotifications'), which no taskbar button shows
// Version: 1.24.0 - UltraCanvasLauncherCounts: the numbers other programs put on their icons
//                  (com.canonical.Unity.LauncherEntry on Linux), for a taskbar to show
// Version: 1.23.0 - CanReplaceSystemDesktop(Instead) is false on a Windows without a host for
//                  its Store applications (Windows 10), and
//                  GetSystemDesktopSwitchUnavailableReason(how) says so
// Version: 1.22.1 - CanOpenDisplaySettings is false on Windows while no Microsoft Store
//                  application can show its window (a desktop instead of Explorer on Windows 10)
// Version: 1.22.0 - DesktopLaunchOptions: LaunchApplication as administrator and, on Windows,
//                  in a compatibility mode (CanLaunchAsAdministrator, CompatibilityModes);
//                  ApplicationEntryFromFile - a program, shortcut or desktop entry a person
//                  dropped on a launcher
// Version: 1.21.0 - DesktopDeviceActivity::batterySecondsToEmpty and batterySecondsToFull: the
//                  time the battery lasts or takes to fill, where the system says (-1 else)
// Version: 1.20.0 - DesktopScreenInfo::scale and DesktopScreenImage::scale: capture pixels per
//                  unit of ListScreens (1 except on macOS, a display's backing scale there);
//                  macOS captures the display the mouse pointer is on, not always the main one
// Version: 1.19.0 - macOS answers GetScreenSize, ListScreens and GetPointerPosition: its
//                  displays and the pointer in points, the units its windows are placed in
// Version: 1.18.0 - KillProcess: end a program by its process id (a newer copy of an
//                  application ending an older one, UltraCanvasSingleInstance);
//                  FindApplicationIcon: an application's icon from its id
// Version: 1.17.0 - GetPointerPosition: where the mouse pointer is on the screen
// Version: 1.16.0 - CanCaptureScreen; macOS captures the screen (ScreenCaptureKit, the main
//                   display, in its pixels with 0,0 at its top-left corner)
// Version: 1.15.0 - UltraCanvasGlobalShortcut::StartExclusive: the key reaches nothing else
//                  (Windows: a low-level hook that swallows it - Print Screen past the Snipping Tool)
// Version: 1.14.0 - CaptureWindowImage (a taskbar's window previews);
//                   DesktopWindowInfo::appUserModelId (Windows' application
//                   identity: Store applications' icons and names, grouping)
// Version: 1.13.0 - CaptureScreenArea (one rectangle of the screen, for a
//                   screenshot tool and a screen recorder), DesktopScreenImage::x / y,
//                   DefaultRecordingPath
// Version: 1.12.0 - DesktopScreenInfo::number (Windows' own display numbers)
// Version: 1.11.0 - DesktopWindowInfo::maximized
// Version: 1.10.0 - GetWindowBounds, MoveWindow, BringWindowOnScreen,
//                   KillWindowProcess; CloseWindow brings the window to the front
// Version: 1.9.0 - CloseWindow shows a minimized window before asking it to close
// Version: 1.8.0 - FindProgram / LaunchProgram find a sibling application's
//                  bundle on macOS
// Version: 1.8.0 - OpenDisplaySettings, CanOpenDisplaySettings
// Version: 1.7.0 - LockSession; the loudspeaker's volume (ReadAudioOutput,
//                  SetAudioOutputVolume, SetAudioOutputMuted); a tray icon's
//                  menu as data (DesktopTrayMenuItem, ActivateMenuItem);
//                  EndSession and the tray on Linux too
// Version: 1.6.0 - GetSystemDesktopSwitchUnavailableReason (no switch from an
//                  MSIX package)
// Version: 1.5.0 - ListScreens; Microsoft Store applications on Windows;
//                  "Super" alone, a tap of the Win key
// Version: 1.4.0 - instead of the system's desktop (DesktopReplacement::Instead),
//                  the notification area (UltraCanvasTrayHost), EndSession
// Version: 1.3.0 - in place of the system's desktop (ReplaceSystemDesktop)
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasDesktopEntry.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace UltraCanvas {

    // ===== A WINDOW ANOTHER APPLICATION HAS OPEN =====
    struct DesktopWindowInfo {
        uint64_t    id = 0;             // the window system's id (an X11 Window, a HWND)
        std::string title;              // _NET_WM_NAME, else WM_NAME
        std::string appClass;           // WM_CLASS class, e.g. "UltraFiler"; on
                                        // Windows the program's name
        std::string appName;            // WM_CLASS instance, e.g. "ultrafiler"
        std::string iconFile;           // the app's icon, resolved from appClass through the
                                        // icon themes; "" when none is installed
        // Windows: the AppUserModelID the window or its process carries -
        // what Explorer's taskbar groups and draws a window by. A Store
        // application's "PackageFamilyName!App" (Calculator, Settings,
        // WhatsApp), or the ID a desktop program set for itself; "" where
        // there is none and on other systems. UCDesktopEntry::appUserModelId
        // names the same application in ListApplications.
        std::string appUserModelId;
        int  virtualDesktop = -1;       // 0-based; -1 = on every desktop
        int  processId = 0;             // _NET_WM_PID, 0 when the window does not say
        bool active = false;            // the focused window
        bool minimized = false;
        bool maximized = false;         // both ways (_NET_WM_STATE_MAXIMIZED_VERT and _HORZ; IsZoomed)
        bool skipTaskbar = false;       // asked to stay out of taskbars: panels, docks,
                                        // the desktop itself, tooltips
    };

    // ===== ONE SCREEN (A MONITOR) =====
    // Physical pixels of the whole virtual screen. On Windows the primary
    // monitor's top-left corner is 0,0, and a monitor left of or above it
    // lies at negative coordinates; on X11 they are the root window's.
    // On macOS they are points - what a window is placed and sized in there
    // (SetWindowPosition), so a rectangle from here goes to a window as it
    // is on every platform: the main display's top-left corner (the one
    // with the menu bar) is 0,0, y runs down, and a display left of or
    // above it lies at negative coordinates. A capture there counts a
    // display's own pixels, `scale` times as many (CaptureScreenImage).
    struct DesktopScreenInfo {
        int  x = 0;
        int  y = 0;
        int  width = 0;
        int  height = 0;
        bool primary = false;
        // The system's own number for the monitor where it gives one -
        // Windows: n of its \\.\DISPLAYn device, which its display settings
        // show in the same way - else 0 (X11 numbers none).
        int number = 0;
        // The system's name for the monitor's connection, which stays the
        // same while the monitor is moved or changes its resolution: RandR's
        // ("HDMI-1") on X11, the output's ("DP-1") on Wayland, "DISPLAY2" on
        // Windows; empty where the platform names none. Not compared by ==,
        // which asks whether two entries are the same place on the screen.
        std::string name;
        // What the monitor calls itself ("DELL U2720Q", "LG HDR 4K") - the
        // name on its case and in its own menu, for a person who has to tell
        // two apart; `name` is the socket it hangs on. From its EDID on X11
        // and Windows, the compositor's word on Wayland, the display's name
        // in System Settings on macOS. Empty where the monitor does not say:
        // a laptop's panel seldom does (`builtIn`, and
        // UltraCanvasHardwareInfo::GetComputerModelName, name that one), nor
        // does a virtual machine's or a remote session's screen. Two of the
        // same model carry the same one. Not compared by ==.
        std::string model;
        // The computer's own panel - a laptop's, a tablet's, an all-in-one's -
        // where the platform tells; false for a monitor on a cable. Not
        // compared by ==.
        bool builtIn = false;
        // Capture pixels per unit of this rectangle: 1 where it is in
        // pixels already (X11, Wayland, Windows), the display's backing
        // scale on macOS - 2 on a Retina display. x * scale, y * scale,
        // width * scale and height * scale are the monitor in the pixels
        // CaptureScreenImage and CaptureScreenArea count.
        float scale = 1.0f;
        // The resolution the monitor shows, in its own pixels: 3840 x 2160
        // also where the rectangle above is smaller because the system
        // enlarges everything (macOS' points, a Wayland output with a
        // scale). Not compared by ==.
        int pixelWidth = 0;
        int pixelHeight = 0;
        // How large the picture is on the desk, as the monitor reports it in
        // its EDID, turned with the picture where the monitor stands
        // upright. 0 where the size is not known: a projector has none, a
        // remote session's or a virtual machine's screen seldom one, and a
        // television that sends its aspect ratio in place of a size (160 x
        // 90) is not believed. Not compared by ==.
        int widthMillimetres = 0;
        int heightMillimetres = 0;
        // The size monitors are sold by - 27.0 for 597 x 336 mm - and the
        // real pixels per inch: 163 for 3840 x 2160 on it. 0 where the size
        // is not known. Not the DPI the system scales its windows by (96,
        // 120, 144 on Windows), which is a person's choice and says nothing
        // about the monitor.
        double DiagonalInches() const;
        double Dpi() const;
        bool operator==(const DesktopScreenInfo& other) const {
            return x == other.x && y == other.y && width == other.width && height == other.height &&
                   primary == other.primary && scale == other.scale;
        }
    };

    // ===== A CAPTURE OF THE SCREEN, IN MEMORY =====
    // Rows top to bottom, `stride` bytes apart; four bytes per pixel in
    // memory order B, G, R, unused - the layout cairo calls RGB24 and the QR
    // scanner calls BGRA32 - so a row can be handed to either without a copy.
    struct DesktopScreenImage {
        int x = 0;                      // where the image's top-left corner lies on the
        int y = 0;                      // screen, in the pixels of ListScreens (0,0 for the whole screen on X11;
                                        // on macOS in the captured display's own pixels: its place in points
                                        // times `scale`)
        int width  = 0;
        int height = 0;
        int stride = 0;                 // bytes between row starts, >= width * 4
        // Pixels of this image per unit of ListScreens - the unit a window
        // is placed in: x / scale, y / scale, width / scale and height /
        // scale are where the image lies as ListScreens counts. 1 except on
        // macOS, where it is the backing scale of the display captured
        // (DesktopScreenInfo::scale).
        float scale = 1.0f;
        std::vector<uint8_t> pixels;    // height * stride bytes
        bool IsValid() const { return width > 0 && height > 0 && !pixels.empty(); }
    };

    // ===== WHAT THE DEVICES ARE DOING RIGHT NOW =====
    // Every field is best-effort: `warnings` says in words what could not be
    // read, and a value that could not be read is left at its default rather
    // than made up. Traffic is reported as running totals - the caller keeps
    // the previous reading and shows the difference.
    struct DesktopDeviceActivity {
        bool webcamInUse = false;       // a process holds a video capture device open
        bool microphoneInUse = false;   // an audio capture stream is running
        bool speakerPlaying = false;    // an audio playback stream is running

        bool bluetoothPresent = false;
        bool bluetoothPowered = false;
        int  bluetoothConnectedDevices = 0;

        bool wifiPresent = false;
        bool wifiConnected = false;
        std::string wifiSsid;
        bool lanConnected = false;      // a wired interface with carrier
        bool vpnConnected = false;      // a tunnel interface that is up
        bool internetInterfaceUp = false;  // any non-loopback interface with carrier

        uint64_t bytesReceived = 0;     // over the network, each byte once (TotalNetworkTraffic)
        uint64_t bytesSent = 0;

        int usbDeviceCount = 0;         // attached devices, hubs not counted

        bool batteryPresent = false;
        int  batteryPercent = -1;
        bool batteryCharging = false;
        // How long the battery lasts at the rate it is drained right now,
        // and how long until it is full at the rate it is charged, in
        // seconds; -1 when the system does not say (no rate yet just after
        // the plug was pulled; no time to full on Windows).
        int  batterySecondsToEmpty = -1;
        int  batterySecondsToFull = -1;

        std::string keyboardLayout;     // "us", "de", ... the layout in use; "" if unknown

        std::vector<std::string> warnings;
    };

    // ===== HOW A DESKTOP TAKES THE PLACE OF THE SYSTEM'S =====
    enum class DesktopReplacement {
        Off,        // the system's own desktop
        Beside,     // started at sign-in; the system's desktop keeps running
                    // beside it (Windows: Explorer, with its taskbar hidden)
        Instead     // the session's shell: the system's desktop does not
                    // start at all (Windows: the account's own shell setting)
    };

    // ===== AN ENTRY OF A TRAY ICON'S MENU =====
    // What a program's icon offers on a right click where the program hands
    // its menu over as data rather than drawing it itself - the
    // StatusNotifierItem's dbusmenu on Linux. A desktop shows the entries as
    // a menu of its own and reports the choice with
    // UltraCanvasTrayHost::ActivateMenuItem. Where the program draws its own
    // menu (Windows: Click(TrayClick::Right) opens it) the list stays empty.
    struct DesktopTrayMenuItem {
        int32_t id = 0;                 // what ActivateMenuItem takes
        std::string label;              // with the program's "_" mnemonics removed
        std::string iconFile;           // a PNG; "" when the entry has none
        bool enabled = true;
        bool separator = false;         // a line, no label
        bool checkable = false;         // a check mark or a radio item ...
        bool checked = false;           // ... and whether it is on
        std::vector<DesktopTrayMenuItem> children;   // a submenu; empty otherwise
    };

    // ===== AN ICON IN THE NOTIFICATION AREA =====
    // What a program puts in the system tray (Shell_NotifyIcon on Windows, a
    // StatusNotifierItem on Linux), as the desktop hosting the tray sees it.
    struct DesktopTrayIcon {
        std::string id;                 // stable while the icon exists
        std::string tooltip;            // UTF-8; "" when the program gave none
        std::string iconFile;           // the icon as a PNG; "" when it has no image
        std::string appClass;           // the program's name, as DesktopWindowInfo's
        int processId = 0;
        // The last balloon the program showed ("Backup finished"). A new one
        // gets a new serial: a desktop shows each serial once.
        std::string balloonTitle;
        std::string balloonText;
        uint64_t    balloonSerial = 0;
        // The icon's menu as data, where the program hands it over (Linux);
        // empty where a right click opens the program's own.
        std::vector<DesktopTrayMenuItem> menu;
    };

    enum class TrayClick { Left, Right, Middle };

    // ===== THE END OF THE SESSION =====
    enum class SessionEnd { SignOut, Restart, ShutDown };

    // ===== THE LOUDSPEAKER =====
    // The volume of the output the sound server plays through by default,
    // as a desktop's speaker icon shows and sets it. `available` is false
    // with `error` saying why when no sound server answers; the rest is then
    // left at its default.
    struct DesktopAudioOutput {
        bool available = false;
        int  volumePercent = 0;         // 0..100 (PulseAudio allows more; shown as it is)
        bool muted = false;
        std::string device;             // the output's name, as the sound server gives it
        // Worn on the head or in the ears - headphones, a headset, earphones -
        // rather than a loudspeaker in the room; and connected by Bluetooth.
        // Both false where the system does not say and the name does not
        // give it away.
        bool headphones = false;
        bool bluetooth = false;
        std::string error;
    };

    // ===== THE MICROPHONES =====
    // Every microphone of the computer together, as a desktop's microphone
    // switch means it: switched off, no program hears anything, whichever
    // microphone it listens to. What a loudspeaker plays (a monitor source)
    // is not a microphone and is not counted. `available` is false with
    // `error` saying why when there is no microphone or no sound server.
    struct DesktopAudioInput {
        bool available = false;
        bool muted = false;             // every one of them is switched off
        int  count = -1;                // how many there are; -1 where nothing could say
        std::string device;             // the default one's name, as the sound server gives it
        std::string error;
    };

    // ===== THE CAMERAS =====
    // Every camera of the computer together. `count` is how many there are,
    // the switched-off ones included.
    struct DesktopCameras {
        int  count = 0;
        bool off = false;               // every one of them is switched off
        bool switchable = false;        // SetCamerasOff can switch them
        bool asksForPassword = false;   // ... after the system has asked for an administrator's password
        std::string device;             // the first one's name
        std::string error;              // why they cannot be switched, or that there is none
    };

    // ===== A COUNT AN APPLICATION PUBLISHES FOR THE DESKTOP =====
    // UltraMail publishes its unread count under "UltraMail"; the desktop
    // shows it as the badge on the mail icon. The transport is a small JSON
    // file per application in NoticesDirectory(), so a publisher needs no
    // link to the desktop and the desktop needs no link to the publisher.
    // How LaunchApplication starts an application beyond its entry: as
    // administrator (Windows: the UAC prompt; Linux: pkexec) and, on Windows,
    // in a compatibility mode - one of CompatibilityModes()' ids, handed to
    // the program as the __COMPAT_LAYER variable, which is what Explorer's
    // Compatibility tab sets, here for this start alone and without touching
    // the registry. Empty: neither.
    struct DesktopLaunchOptions {
        bool asAdministrator = false;
        std::string compatibilityMode;   // "WIN7RTM", "WINXPSP3" ... or ""
        bool Any() const { return asAdministrator || !compatibilityMode.empty(); }
    };

    // A compatibility mode a launcher offers: the id that goes into
    // DesktopLaunchOptions and the name a person reads ("Windows 7").
    struct DesktopCompatibilityMode {
        std::string id;
        std::string name;
    };

    // What a notice's count is. A program's own (UltraMail's unread mail,
    // ChatCube's unread messages) belongs on its taskbar button; a total of
    // other programs' counts (UltraNotifications' unread notifications) does
    // not - those programs show their own - only on an icon of its own.
    enum class DesktopNoticeKind {
        OwnCount,
        TotalOfOthers
    };

    struct DesktopNotice {
        std::string application;        // the publisher's name, as it was given
        int         count = 0;
        std::string text;               // optional: "14 unread, 3 today"
        int64_t     updatedUnixSeconds = 0;
        DesktopNoticeKind kind = DesktopNoticeKind::OwnCount;   // a notice without one is OwnCount
    };

    class UltraCanvasDesktopShell {
    public:
        // The platform backend: "x11" on Linux/BSD, "win32" on Windows, "null"
        // where there is none.
        static std::string GetBackendName();
        static bool        IsAvailable();

        // ===== WINDOWS =====
        // Every managed window in stacking order (bottom first), the desktop's
        // own and other skip-taskbar windows included so a caller can tell
        // them apart; a taskbar lists the ones with skipTaskbar false.
        static std::vector<DesktopWindowInfo> ListWindows();
        static uint64_t GetActiveWindow();
        // Raise, un-minimize and focus. Switches to the window's desktop.
        static bool ActivateWindow(uint64_t id);
        static bool MinimizeWindow(uint64_t id);
        // Ask the window to close (WM_DELETE_WINDOW through the manager), never kill.
        // The window is brought to the front - and onto a screen - first: a
        // program that asks before closing ("Save the changes?") would
        // otherwise ask behind other windows, or unseen.
        static bool CloseWindow(uint64_t id);
        // The window's outer rectangle in screen pixels - those of
        // ListScreens. False when the window is gone.
        static bool GetWindowBounds(uint64_t id, int& x, int& y, int& width, int& height);
        // Move the window's top-left corner to (x, y) in screen pixels, its
        // size kept (through the window manager on X11).
        static bool MoveWindow(uint64_t id, int x, int y);
        // A window that is off every screen - its title bar not on one, so
        // it cannot be taken and moved back - is centred on the screen it
        // is mostly over, else the primary one. Nothing happens to a window
        // that is on a screen. True when the window is (now) on one.
        static bool BringWindowOnScreen(uint64_t id);
        // End the program the window belongs to, at once - unsaved work in
        // it is lost - as a task manager's "End task": on Linux SIGTERM,
        // then SIGKILL after two seconds; on Windows TerminateProcess.
        // False with the reason (a program of another user or run as
        // administrator, a window that names no process, the desktop
        // itself).
        static bool KillWindowProcess(uint64_t id, std::string* error = nullptr);
        // The same for a program known by its process id rather than by a
        // window - one with no window open, as a copy running in the
        // background. False with the reason; refused for this process
        // itself, and where the platform ends no programs (macOS, for now).
        static bool KillProcess(int processId, std::string* error = nullptr);

        // The icon file of an application known only by its id - what a
        // notification names its sender with: on Windows an AppUserModelID
        // ("5319275a.WhatsAppDesktop_cv1g1gvanyjgm!App",
        // "Telegram.TelegramDesktop"), whose icon is the one the Start menu
        // shows; elsewhere, and when Windows lists nothing under it, an
        // icon-theme name or desktop-entry id ("telegram"); failing that,
        // the entry of ListApplications whose AppUserModelID, StartupWMClass
        // (the window class), program, icon name or name is the id - or, for
        // a reverse-DNS id such as an UltraCanvas application's bus id
        // ("org.ultraos.ultramail"), one of its parts after the domain
        // ("ultramail"), the last first. "" when none is found. Cached for
        // the process (the applications list for a minute); the first look
        // for an id can take a moment (the shell is asked, the list is read).
        static std::string FindApplicationIcon(const std::string& appId, int size = 48);
        // Brings the application known only by `appId` - what a notification
        // names its sender with - in front: a window of it that is open is
        // activated (its AppUserModelID, WM_CLASS or name is the id), else the
        // application is started - on Windows through the Applications
        // folder by its AppUserModelID, as the Start menu starts it;
        // elsewhere the entry of ListApplications whose AppUserModelID,
        // StartupWMClass, program, icon name or name is the id. A
        // reverse-DNS id ("org.ultraos.ultramail", an UltraCanvas
        // application's bus id) also names a window or entry by one of its
        // parts after the domain ("ultramail"), the last first, as
        // FindApplicationIcon does. False with the reason when there is
        // nothing to bring forward or start.
        static bool OpenApplication(const std::string& appId, std::string* error = nullptr);

        // ===== VIRTUAL DESKTOPS =====
        static int  GetVirtualDesktopCount();
        static int  GetCurrentVirtualDesktop();          // 0-based, -1 when unknown
        static bool SetCurrentVirtualDesktop(int index);
        static bool SetVirtualDesktopCount(int count);   // 1..32
        static bool MoveWindowToVirtualDesktop(uint64_t id, int index);   // -1 = every desktop

        // ===== THE SCREEN =====
        static bool GetScreenSize(int& width, int& height);
        // Every monitor, the primary first (Windows: EnumDisplayMonitors;
        // X11: RandR's monitors, where no primary chosen means the one at the
        // origin; macOS: the active displays, the one with the menu bar the
        // primary). Where the platform tells none apart, the one screen
        // GetScreenSize reports; empty where it reports none either.
        // A desktop covers the ones its own window does not with windows of
        // WindowType::Desktop and WindowConfig::desktopArea.
        static std::vector<DesktopScreenInfo> ListScreens();
        // Where the mouse pointer is, in the units of ListScreens - to open
        // a window on the monitor the person is working on. X11, Windows and
        // macOS say; false (with 0,0) on Wayland, which tells a client the
        // pointer only over its own windows.
        static bool GetPointerPosition(int& x, int& y);
        // Reserve strips along the screen's edges for `windowId` - a desktop's
        // bars, a dock - so that maximised and tiled windows stop short of
        // them (EWMH _NET_WM_STRUT_PARTIAL on X11, an appbar per edge on
        // Windows - call it there from the window's own thread). Widths in physical
        // pixels, 0 for an edge that reserves nothing; the strip runs the
        // whole length of its edge. Call it again to change or, with four
        // zeros, to release. `windowId` is the window's native handle.
        static bool ReserveScreenEdges(uint64_t windowId, int left, int right, int top, int bottom);
        // For a desktop that is the session's shell, on Windows without
        // Explorer's taskbar: minimized windows kept out of sight, as
        // Explorer has them, not parked as small title bars along the
        // screen's bottom edge - Windows' own behaviour when no shell says
        // otherwise. Switches that on for the session (ARW_HIDE) whenever
        // something turned it off, and moves a window parked meanwhile off
        // the screen, still minimized. Cheap enough to call every few
        // seconds. False where Explorer's taskbar runs and on other systems.
        static bool KeepMinimizedWindowsHidden();
        // Whether this build can capture the screen at all: Linux (X11, and
        // Wayland through the desktop portal), the BSDs, Windows and macOS
        // 14 and later (the main display; the first capture asks for the
        // Screen Recording permission). False on Android and in a browser,
        // where a screenshot button is better not shown. True does not
        // promise a capture: it can still fail, with its reason.
        static bool CanCaptureScreen();
        // The whole screen, written as PNG to `pngPath`. The directory is
        // created. False with the reason in `error`. On macOS, here and in
        // CaptureScreenImage, "the screen" is the display the mouse pointer
        // is on (the main one where that cannot be told): every display has
        // pixels of its own there, and a window cannot span two.
        static bool CaptureScreen(const std::string& pngPath, std::string* error = nullptr);
        // The whole screen as pixels in memory, for a caller that must not
        // leave a file behind: UltraAuthenticator reads an enrolment QR code
        // off the screen this way, and a screenshot of that QR on disk would
        // be the account's seed in the clear. Nothing is written anywhere.
        // False with the reason in `error`; `out` is then empty.
        static bool CaptureScreenImage(DesktopScreenImage& out, std::string* error = nullptr);
        // One rectangle of the screen - `x`, `y`, `width`, `height` in the
        // pixels of ListScreens (macOS: in a display's own pixels, as
        // CaptureScreenImage counts them - a monitor of ListScreens times its
        // `scale`; where displays of different scales make that fit two, the
        // display captured last) - as pixels in memory, the same layout as
        // CaptureScreenImage. The rectangle is clipped to the screen; `out.x`
        // and `out.y` say where the pixels came from. Cheaper than the whole
        // screen and a crop, which is what a screen recorder taking twenty
        // frames a second of one window needs. False with the reason (a
        // rectangle wholly off the screen among them); `out` is then empty.
        // `withPointer`: with the mouse pointer drawn where it is, in the
        // shape it has, as a recording shows it; where CanCapturePointer()
        // is false the picture comes without it.
        static bool CaptureScreenArea(int x, int y, int width, int height, DesktopScreenImage& out,
                                      std::string* error = nullptr, bool withPointer = false);
        // Whether CaptureScreenArea can draw the mouse pointer: Windows,
        // macOS, X11 with the XFixes extension, and a Wayland compositor
        // with wlr-screencopy (labwc, Sway, Hyprland, ...) whose monitors it
        // can copy. Asks the window system, so not for every frame.
        static bool CanCapturePointer();
        // A small picture of one window of ListWindows, for a taskbar's
        // preview: no larger than `maxWidth` x `maxHeight` (the window's own
        // proportions kept; never enlarged), the same pixel layout as
        // CaptureScreenImage. Windows draws the window itself
        // (PrintWindow), and a Wayland compositor copies it
        // (ext-image-copy-capture-v1, where it offers that), so a covered
        // window shows its own content; X11 copies the window's rectangle of
        // the screen, which shows whatever lies on top of it; macOS has none
        // yet. A minimized window has no picture.
        // False with the reason; `out` is then empty.
        static bool CaptureWindowImage(uint64_t id, int maxWidth, int maxHeight, DesktopScreenImage& out,
                                       std::string* error = nullptr);
        // A live picture of window `sourceId` drawn by the compositor into
        // window `destinationId` - one of this program's own - inside the
        // rectangle x, y, width, height of its client area (physical
        // pixels), the source's proportions kept and centred, kept up to
        // date as the source changes. Unlike CaptureWindowImage it shows a
        // minimized window too, as it last looked: a window minimized
        // before this program started has a picture all the same. Windows
        // only (DWM, as Explorer's taskbar thumbnails); 0 elsewhere and on
        // failure, and the caller captures instead. The handle ends with
        // HideWindowThumbnail, or with the destination window.
        static uint64_t ShowWindowThumbnail(uint64_t destinationId, uint64_t sourceId, int x, int y, int width,
                                            int height);
        static void HideWindowThumbnail(uint64_t thumbnail);
        // "<Pictures>/Screenshots/Screenshot 2026-09-29 14.05.31.png" - the
        // user's Pictures folder through GetWellKnownUserFolders, the home
        // directory when there is none. Only names the file; CaptureScreen
        // creates the directory.
        static std::string DefaultScreenshotPath();
        // "<Videos>/Screen Recordings/Screen recording 2026-09-29 14.05.31.mp4"
        // - the user's Videos folder, the home directory when there is none.
        // Only names the file; the recorder creates the directory.
        static std::string DefaultRecordingPath();

        // ===== DEVICES =====
        // Cheap enough to poll once a second: procfs and sysfs reads, and one
        // UltraCanvasHardwareInfo network / USB / Bluetooth listing.
        static DesktopDeviceActivity ReadDeviceActivity();

        // ===== APPLICATIONS =====
        // The installed applications a launcher lists: every menu-visible
        // desktop entry in the standard directories (XDG_DATA_HOME and
        // XDG_DATA_DIRS' applications folders), one per desktop-file id (a
        // user's override wins over the system's), sorted by name, with
        // iconFile resolved at `iconSize` px. On Windows the Start menu's
        // program shortcuts, the user's shadowing the machine's (shortcutPath
        // set). Empty on a platform with neither.
        static std::vector<UCDesktopEntry> ListApplications(int iconSize = 48);
        // The application a window belongs to, among `applications`
        // (ListApplications): the entry whose StartupWMClass is the window's
        // WM_CLASS, else whose program, icon name or name the window's class
        // or instance spells (case aside: "Gimp-2.10" is gimp-2.10's). A
        // class or instance that is a reverse-DNS id with no entry of its
        // own ("org.ultraos.ultramail", an UltraCanvas application's bus id)
        // is then read by its parts after the domain ("ultramail"), the last
        // first, as FindApplicationIcon reads an id. nullptr when none matches.
        static const UCDesktopEntry* MatchApplication(const DesktopWindowInfo& window,
                                                      const std::vector<UCDesktopEntry>& applications);
        // Start an application from its entry, detached: the launcher is never
        // its parent and never waits for it. An entry from a Windows shortcut
        // opens the shortcut, as Explorer does. False with the reason in `error`.
        static bool LaunchApplication(const UCDesktopEntry& entry,
                                      const std::vector<std::string>& files = {},
                                      std::string* error = nullptr);
        // The same, as `options` ask (as administrator, a compatibility
        // mode); with none it is the call above. A Microsoft Store
        // application takes neither and fails with the reason.
        static bool LaunchApplication(const UCDesktopEntry& entry,
                                      const std::vector<std::string>& files,
                                      const DesktopLaunchOptions& options,
                                      std::string* error = nullptr);
        // Whether DesktopLaunchOptions::asAdministrator can work here
        // (ShellLaunchProcess, UltraCanvasUtils.h): Windows; Linux and the
        // BSDs with pkexec installed.
        static bool CanLaunchAsAdministrator();
        // The compatibility modes a launcher offers, oldest Windows first;
        // empty where there are none (everywhere but Windows).
        static std::vector<DesktopCompatibilityMode> CompatibilityModes();
        // An entry for a file a person dropped on a launcher, as
        // ListApplications would list it: a desktop entry (.desktop), a
        // Windows shortcut (.lnk, shortcutPath set), a macOS application
        // bundle (.app), or a program file (an .exe, an AppImage, anything
        // executable). The icon comes from the entry's icon name, or from the
        // file itself (a program's or shortcut's own icon, saved as a PNG in
        // the disk cache), at `iconSize` px. False for anything else - a
        // document, a folder - and for a file that is not there.
        static bool ApplicationEntryFromFile(const std::string& path, UCDesktopEntry& out, int iconSize = 48);
        // Start a program by name - "UltraFiler" - looked up next to this
        // executable first (a package, a bundle), then - when this runs from
        // a CMake build tree - in the tree's other output folders (build/,
        // build/bin/, their Debug/ ...), then on PATH. On macOS,
        // where every application is a bundle of its own, the <name>.app
        // beside this application's bundle and in ~/Applications and
        // /Applications are tried before PATH. An application hosted in this
        // program that stands in for `program` (UltraCanvasHostedApps,
        // HostedAppInfo::programs) is started instead, with the arguments.
        static bool LaunchProgram(const std::string& program,
                                  const std::vector<std::string>& arguments = {},
                                  std::string* error = nullptr);
        // Where LaunchProgram would find `program`; "" when it would not.
        static std::string FindProgram(const std::string& program);

        // ===== IN PLACE OF THE SYSTEM'S DESKTOP =====
        // Whether this user's sign-in starts `desktopProgram` (UltraDesktop)
        // as the desktop, and the way back. Per user: no other account
        // changes and no administrator rights are needed. Where the session
        // itself decides which desktop runs (ULTRA OS, Linux) or the platform
        // has no such switch, CanReplaceSystemDesktop() is false and the
        // calls fail saying so.
        //
        // Beside (Windows): the program starts with the session, given
        // `arguments`, and Explorer's taskbar hides itself; Explorer keeps
        // running, so its tray, its notifications and the programs that need
        // it go on working. It takes effect at once.
        //
        // Instead (Windows): the account's shell setting (Winlogon's Shell
        // under HKEY_CURRENT_USER) names UltraCanvasShellGuard, which must
        // sit beside `desktopProgram`; Explorer does not start at sign-in.
        // The guard starts the program with `arguments`, restarts it when it
        // crashes, and starts Explorer for the session when it crashes three
        // times in a minute, cannot start at all, or exits - so a broken
        // desktop never leaves the screen empty. It also starts the programs
        // Explorer would have started (the Run keys, the Startup folders).
        // It takes effect at the next sign-in.
        //
        // Restoring removes either, and gives the taskbar back the state it
        // had before the first switch - that state, not a default.
        static bool CanReplaceSystemDesktop(DesktopReplacement how = DesktopReplacement::Beside);
        // Why CanReplaceSystemDesktop(how) is false on a platform that has
        // the switch, in a sentence to show the user. On Windows: a copy
        // running from its MSIX package (the Microsoft Store), whose registry
        // changes sign-in never sees - either way; and, for Instead, a
        // Windows without a host for its Store applications when Explorer
        // does not run (Windows 10: Settings and the other Store applications
        // would not open, so only Beside is offered there). "" when the
        // switch can be made, and where the platform has none - there is
        // nothing to explain there. An account that already runs Instead on
        // such a Windows keeps doing so: GetSystemDesktopReplacement() says
        // Instead, and Beside and RestoreSystemDesktop are its ways out.
        static std::string GetSystemDesktopSwitchUnavailableReason(
                DesktopReplacement how = DesktopReplacement::Beside);
        static DesktopReplacement GetSystemDesktopReplacement();
        // Any replacement, Beside or Instead (not Off).
        static bool IsSystemDesktopReplaced();
        // `desktopProgram` is an absolute path to the executable.
        static bool ReplaceSystemDesktop(const std::string& desktopProgram,
                                         const std::vector<std::string>& arguments = {},
                                         std::string* error = nullptr,
                                         DesktopReplacement how = DesktopReplacement::Beside);
        // Safe to call when nothing was replaced: true, nothing changes.
        static bool RestoreSystemDesktop(std::string* error = nullptr);
        // Whether the system's own desktop runs in this session right now
        // (Windows: Explorer's taskbar). False under a desktop that replaced
        // it Instead - the session a tray host is for.
        static bool IsSystemDesktopRunning();

        // ===== THE END OF THE SESSION =====
        // What a desktop's "Sign out", "Restart" and "Shut down" do: the
        // system asks every program to close, and a program may still
        // refuse. False with the reason in `error`; CanEndSession() is false
        // where this backend has no such call.
        static bool CanEndSession();
        static bool EndSession(SessionEnd how, std::string* error = nullptr);
        // Lock the screen - what a desktop's "Lock screen" and Super+L do.
        // The session's own locker shows (logind's Lock signal on Linux,
        // LockWorkStation on Windows); UltraCanvasSessionLock reports it
        // like any other lock. False with the reason in `error`;
        // CanLockSession() is false where this backend has no such call.
        static bool CanLockSession();
        static bool LockSession(std::string* error = nullptr);

        // ===== THE DISPLAYS =====
        // Open the system's own display settings - resolution, arrangement,
        // which monitor is the primary - what a desktop's "Display
        // settings" does: Windows' Settings > Display, macOS's System
        // Settings > Displays, on Linux the desktop's display tool that is
        // installed (GNOME's or Plasma's settings, xfce4-display-settings,
        // wdisplays on Wayland, arandr on X11, ...). Does not wait for it.
        // False with the reason in `error`; CanOpenDisplaySettings() is
        // false where there is nothing to open - on Windows also while a
        // desktop runs instead of Explorer and Windows has no host for its
        // Store applications (Windows 10): Settings is one, and would be
        // started into a window that never shows.
        static bool CanOpenDisplaySettings();
        static bool OpenDisplaySettings(std::string* error = nullptr);

        // ===== THE LOUDSPEAKER =====
        // The default output's volume and mute, through the sound server
        // (PulseAudio or PipeWire's PulseAudio service on Linux, Core Audio's
        // endpoint volume on Windows). Cheap enough to read when a panel
        // opens, not meant to be polled every frame. The setters answer
        // false with the reason in `error`.
        static DesktopAudioOutput ReadAudioOutput();
        static bool SetAudioOutputVolume(int percent, std::string* error = nullptr);
        static bool SetAudioOutputMuted(bool muted, std::string* error = nullptr);

        // ===== THE MICROPHONES =====
        // Switch every microphone off or on again, in the sound server
        // (PulseAudio or PipeWire's PulseAudio service on Linux, every
        // active capture endpoint on Windows): a program that is listening
        // goes on, and hears silence. False with the reason in `error`.
        static DesktopAudioInput ReadAudioInput();
        static bool SetAudioInputsMuted(bool muted, std::string* error = nullptr);

        // ===== THE CAMERAS =====
        // Switch every camera off or on again. On Linux a USB camera is
        // taken from the system (the device's `authorized` switch): it is
        // gone for every program, one that is using it included, until it
        // is switched on, plugged in again or the computer restarts; that
        // switch is the administrator's, so the system may ask for a
        // password (`asksForPassword`), and a camera's built-in microphone
        // goes with it. On Windows the person's own privacy setting for
        // cameras is switched (Settings > Privacy & security > Camera),
        // which a program already filming may outlast. False with the
        // reason in `error`; may take as long as a person needs for the
        // password, so not on the UI thread.
        static DesktopCameras ReadCameras();
        static bool SetCamerasOff(bool off, std::string* error = nullptr);

        // ===== NOTICES =====
        // Publish `count` (and an optional line of text) under `application`.
        // Zero keeps the notice with a zero count, so a desktop can tell "no
        // mail" from "no mail client"; RemoveNotice withdraws it. Safe from
        // any thread; the file is replaced atomically. `kind` says whether
        // the count is the publisher's own or a total of other programs'
        // (DesktopNoticeKind).
        static bool PublishNotice(const std::string& application, int count,
                                  const std::string& text = "",
                                  DesktopNoticeKind kind = DesktopNoticeKind::OwnCount);
        static bool RemoveNotice(const std::string& application);
        static std::vector<DesktopNotice> ReadNotices();
        static DesktopNotice ReadNotice(const std::string& application);
        // "$XDG_RUNTIME_DIR/ultraos/notices", else "$XDG_CACHE_HOME/ultraos/notices",
        // else "~/.cache/ultraos/notices". Created on the first publish.
        static std::string NoticesDirectory();
    };

    // ===== THE MONITOR =====
    // Reports when the window list, the active window, the current virtual
    // desktop or the number of desktops changes. The callback runs on the
    // monitor's own thread and must do nothing but hand the news over (set an
    // atomic, post to the UI thread). One change can produce several
    // callbacks; the receiver coalesces. Where the platform cannot notify,
    // Start() succeeds and nothing is ever reported: IsNative() says which.
    class UltraCanvasDesktopShellMonitor {
    public:
        using ChangedCallback = std::function<void()>;

        UltraCanvasDesktopShellMonitor();
        ~UltraCanvasDesktopShellMonitor();

        UltraCanvasDesktopShellMonitor(const UltraCanvasDesktopShellMonitor&) = delete;
        UltraCanvasDesktopShellMonitor& operator=(const UltraCanvasDesktopShellMonitor&) = delete;

        bool Start(ChangedCallback onChanged);
        // Joins the thread, so no callback runs after this returns. Safe twice.
        void Stop();

        bool IsRunning() const { return running.load(); }
        bool IsNative() const { return native; }

    private:
        std::atomic<bool> running{false};
        bool native = false;
        std::thread worker;
        ChangedCallback callback;
        // The backend's own state (its connection, its wake pipe).
        struct Impl;
        std::unique_ptr<Impl> impl;
    };

    // ===== A SHORTCUT FOR THE WHOLE DESKTOP =====
    // A key combination that reaches this program whichever window has the
    // focus - the desktop's Super+V for its clipboard panel. On X11 a passive
    // grab on the root window, on a connection and a thread of its own; on
    // Windows a RegisterHotKey on a thread of its own (Explorer keeps most
    // Win-key combinations for itself while it runs). The
    // callback runs on that thread: hand it to the UI thread
    // (UltraCanvasApplicationBase::PostToUIThread). Elsewhere Start fails and
    // says why.
    class UltraCanvasGlobalShortcut {
    public:
        using PressedCallback = std::function<void()>;

        UltraCanvasGlobalShortcut();
        ~UltraCanvasGlobalShortcut();

        UltraCanvasGlobalShortcut(const UltraCanvasGlobalShortcut&) = delete;
        UltraCanvasGlobalShortcut& operator=(const UltraCanvasGlobalShortcut&) = delete;

        // "Super+V", "Ctrl+Alt+H": Super, Ctrl, Alt and Shift, then one key,
        // spelled as KeyShortcut::ToString does; "Super" alone is a tap of
        // the Super key with no other key or button between.
        // False when the combination cannot be read, the platform has no
        // global shortcuts, or another program holds it; `error` says which.
        bool Start(const std::string& accelerator, PressedCallback onPressed, std::string* error = nullptr);
        // The same, and the key reaches nothing else - not even a key the
        // system keeps for itself: Print Screen opens this program, not
        // Windows' Snipping Tool, whatever "Use the Print screen key to open
        // screen capture" says. On Windows a low-level keyboard hook on the
        // shortcut's thread swallows the press and its release (the exact
        // modifiers only: Alt+Print stays the system's when "Print" is
        // taken); on X11 the grab Start makes is exclusive already.
        bool StartExclusive(const std::string& accelerator, PressedCallback onPressed,
                            std::string* error = nullptr);
        // Joins the thread, so no callback runs after this returns. Safe twice.
        void Stop();
        bool IsRunning() const { return running.load(); }

        // Whether the session decides about shortcuts, not this program: on
        // Wayland a Start is a request to the compositor's portal, which may
        // ask the person, and may give the action another combination than
        // the one asked for. Do not start and stop one lightly there.
        static bool IsSessionManaged();

    private:
        bool StartWith(const std::string& accelerator, PressedCallback onPressed, std::string* error,
                       bool exclusive);

        std::atomic<bool> running{false};
        std::thread worker;
        PressedCallback callback;
        struct Impl;
        std::unique_ptr<Impl> impl;
    };

    // ===== THE NUMBERS PROGRAMS PUT ON THEIR ICONS =====
    // What a program asks a panel or dock to show on its icon - the unread
    // messages of ChatCube or Telegram, a download's count - for
    // a taskbar that draws it. On Linux the programs send it as the signal
    // com.canonical.Unity.LauncherEntry.Update on the session bus (the Unity
    // launcher API, which UltraCanvasWindowBase::SetBadgeCount sends there
    // too), naming themselves by their desktop entry; listening takes nothing
    // from KDE's or GNOME's own panel, which hear the same signal. A
    // program's number goes when the program leaves the bus.
    //
    //   UltraCanvasLauncherCounts counts;
    //   counts.Start([this]() { countsDirty.store(true); });   // background thread!
    //   ...
    //   const int unread = counts.CountFor(window);   // DesktopWindowInfo, on the UI thread
    //
    // Start answers false, with the reason, without a session bus and where
    // the platform has no such thing (Windows and macOS draw a program's
    // number themselves). The callback runs on the listener's thread and
    // must only hand the news over.
    class UltraCanvasLauncherCounts {
    public:
        using ChangedCallback = std::function<void()>;

        UltraCanvasLauncherCounts();
        ~UltraCanvasLauncherCounts();

        UltraCanvasLauncherCounts(const UltraCanvasLauncherCounts&) = delete;
        UltraCanvasLauncherCounts& operator=(const UltraCanvasLauncherCounts&) = delete;

        bool Start(ChangedCallback onChanged, std::string* error = nullptr);
        // Joins the thread, so no callback runs after this returns. Safe twice.
        void Stop();
        bool IsRunning() const { return running.load(); }

        // The numbers shown now, by desktop entry ("ChatCube.desktop",
        // "org.telegram.desktop.desktop"); a hidden or zero count is left
        // out. Any thread.
        std::map<std::string, int> Counts() const;
        // The number for a window's program, 0 for none: the entry named
        // after its class or instance (WM_CLASS, any case, also as the last
        // part of a reverse-DNS name), or the entry whose StartupWMClass= is
        // its class. Reads desktop entries the first time a program is seen.
        int CountFor(const DesktopWindowInfo& window) const;

    private:
        std::atomic<bool> running{false};
        struct Impl;
        std::unique_ptr<Impl> impl;
    };

    // ===== THE NOTIFICATION AREA =====
    // The system tray, for a desktop that is the session's shell: on Windows
    // the window every program's Shell_NotifyIcon talks to (Shell_TrayWnd),
    // on Linux the StatusNotifierWatcher and host on the session bus that
    // every program's StatusNotifierItem registers with - each on a thread
    // of its own, so a busy desktop never stalls a program adding its icon.
    // Starting it asks the programs already running to add their icons again
    // (TaskbarCreated; the watcher's name appearing on the bus).
    //
    //   UltraCanvasTrayHost tray;
    //   if (tray.Start([this]() { trayDirty.store(true); })) {   // background thread!
    //       for (const DesktopTrayIcon& icon : tray.ListIcons()) { ... }
    //       tray.Click(icon.id, TrayClick::Right);   // the program opens its menu
    //       // ... or, when icon.menu is not empty, the desktop draws that
    //       // menu and reports the choice:
    //       tray.ActivateMenuItem(icon.id, icon.menu[0].id);
    //   }
    //
    // Only one notification area works at a time, so Start refuses while
    // another runs - Explorer's taskbar, when the desktop runs beside it;
    // another StatusNotifierWatcher on Linux - and wherever the platform has
    // none to host. The callback runs on the host's thread and must only
    // hand the news over.
    class UltraCanvasTrayHost {
    public:
        using ChangedCallback = std::function<void()>;

        UltraCanvasTrayHost();
        ~UltraCanvasTrayHost();

        UltraCanvasTrayHost(const UltraCanvasTrayHost&) = delete;
        UltraCanvasTrayHost& operator=(const UltraCanvasTrayHost&) = delete;

        // False with the reason in `error`: another notification area runs,
        // or this platform has none to host.
        bool Start(ChangedCallback onChanged, std::string* error = nullptr);
        // Joins the thread, so no callback runs after this returns. Safe twice.
        void Stop();
        bool IsRunning() const { return running.load(); }

        // The icons the programs show, in the order they were added; hidden
        // ones (a program may keep an icon and hide it) left out. Any thread.
        std::vector<DesktopTrayIcon> ListIcons() const;
        // A click on an icon, at the mouse pointer, handed to its program as
        // the notification area would: the left button usually opens the
        // program, the right one its menu; two left clicks within the
        // system's double-click time are a double click. False when the icon
        // is gone. Any thread.
        bool Click(const std::string& id, TrayClick button);
        // The choice from an icon's menu (DesktopTrayIcon::menu), handed to
        // the program. False when the icon or the entry is gone, and where
        // programs draw their own menus. Any thread.
        bool ActivateMenuItem(const std::string& id, int32_t itemId);

    private:
        std::atomic<bool> running{false};
        std::thread worker;
        ChangedCallback callback;
        struct Impl;
        std::unique_ptr<Impl> impl;
    };

} // namespace UltraCanvas
