# UltraCanvasDesktopShell

<!-- doc-check: std::shared_ptr<UltraCanvasToolbar> taskbar; void TogglePanel(); std::shared_ptr<UltraCanvasSlider> slider; -->

The running desktop as a shell sees it: the windows other applications have
open and which one is active, the virtual desktops, the installed applications
a launcher lists, a screenshot of the screen, the live state of the devices an
info panel shows, and the counts an application publishes for the desktop to
show beside its icon. For a desktop that is the session's shell it also hosts
the programs' tray icons, locks the screen, ends the session and sets the
loudspeaker's volume.

```cpp
#include "UltraCanvasDesktopShell.h"

for (const DesktopWindowInfo& w : UltraCanvasDesktopShell::ListWindows()) {
    if (w.skipTaskbar) continue;
    const uint64_t id = w.id;
    taskbar->AddToggleButton("win-" + std::to_string(id), "", w.iconFile, [id](bool on) {
        if (on) UltraCanvasDesktopShell::ActivateWindow(id);
        else UltraCanvasDesktopShell::MinimizeWindow(id);
    });
}

UltraCanvasDesktopShell::SetCurrentVirtualDesktop(2);
UltraCanvasDesktopShell::CaptureScreen(UltraCanvasDesktopShell::DefaultScreenshotPath());
DesktopDeviceActivity now = UltraCanvasDesktopShell::ReadDeviceActivity();

UltraCanvasDesktopShellMonitor monitor;
monitor.Start([this]() { windowsDirty.store(true); });   // background thread!
```

This is the module the ULTRA OS desktop ([UltraDesktop](../UltraDesktop/README.md))
is built on, and the reason it is a module rather than desktop code: any
application that wants a window list, a virtual-desktop switch or a screenshot
gets the same one, and a second implementation of the window-manager protocol
cannot disagree with the first about which windows exist.

Headers: `UltraCanvasDesktopShell.h` (the data and the API);
`UltraCanvasDesktopShellBackend.h` is the internal contract with the platform
backends and is not for applications.

## Why this is neither UltraCanvasHardwareInfo nor IODeviceManager

[UltraCanvasHardwareInfo](UltraCanvasHardwareInfo.md) *describes the machine*:
which interfaces, adapters and devices it has. [IODeviceManager](../Modules/IODeviceManager/Architecture.md)
*operates peripherals*: opens a camera, scans a page. This module reports what is
*happening on the desktop right now* — a window opened, the microphone in use,
bytes flowing — and acts on **windows**, never on devices. Where the answer is
already in the hardware inventory (the Wi-Fi association, the USB device list,
the Bluetooth adapters) it reads it from there, so a desktop and the hardware
panel never disagree about an interface.

## API

### Windows

| Call | Meaning |
|---|---|
| `ListWindows()` | Every managed window in stacking order, bottom first, as `DesktopWindowInfo { id, title, appClass, appName, iconFile, appUserModelId, virtualDesktop, processId, active, minimized, maximized, skipTaskbar }`. Docks, panels, the desktop and tooltips are included with `skipTaskbar` true so a caller can tell them apart; a taskbar lists the rest. `iconFile` is the application's own icon, resolved from `appClass` through the icon themes ([UltraCanvasDesktopEntry](UltraCanvasDesktopEntry.md)) — for the applications this repository ships, `StartupWMClass` and `Icon=` carry the same name. On Windows `id` is the `HWND`, `appClass` the program's name (`firefox`, `UltraFiler` — for a Microsoft Store application the program inside its frame), `appName` the same in lower case, and `iconFile` the executable's icon as a PNG. `appUserModelId` is Windows' identity of the application the window belongs to - the window's own `AppUserModelID` (`Microsoft.Windows.Explorer` for every Explorer window), else its process's (`Microsoft.WindowsCalculator_8wekyb3d8bbwe!App` for a Store application) - and empty elsewhere: a taskbar groups an application's windows by it. A Store application's window and a frame whose program is not yet known (Settings, Calculator, WhatsApp: their executables carry no icon of their own) take the icon and the name the shell's *Applications* folder gives that identity, so they show their tile icon rather than a letter. |
| `GetActiveWindow()` | The focused window's id, 0 if none. |
| `ActivateWindow(id)` | Raise, un-minimize and focus; switches to the window's desktop first. |
| `MinimizeWindow(id)` | Iconify. |
| `CloseWindow(id)` | Ask the window to close through the window manager (`WM_DELETE_WINDOW`; on Windows `WM_SYSCOMMAND SC_CLOSE`, what the taskbar's *Close window* sends), never kill. The window is brought to the front - and onto a screen - first: a program that asks before closing ("Save the changes?") would otherwise ask behind other windows or unseen, and the close look as if it did nothing. |
| `GetWindowBounds(id, x, y, width, height)` | The window's rectangle in screen pixels, those of `ListScreens` (X11: the client area in root coordinates; Windows: `GetWindowRect`, and a minimized window's restored place). |
| `MoveWindow(id, x, y)` | Its top-left corner there, its size kept (X11: `_NET_MOVERESIZE_WINDOW` through the manager; Windows: `SetWindowPos`, the restored place of a minimized window, a maximized one left alone). |
| `BringWindowOnScreen(id)` | A window whose title bar is on no screen - so it cannot be taken and moved back - is centred on the screen it is mostly over, else the primary one; a window on a screen is left where it is. |
| `KillWindowProcess(id, &error)` | End the window's program at once, as a task manager's "End task" - unsaved work is lost (Linux: `SIGTERM`, then `SIGKILL` after two seconds; Windows: `TerminateProcess`). Refused for a window that names no process, the desktop's own process, and a program of another user or run as administrator, with the reason. |
| `KillProcess(processId, &error)` | The same for a program known by its process id instead of a window - one running in the background with no window open. Refused for this process itself; macOS ends no programs from here yet. |

### Virtual desktops

`GetVirtualDesktopCount()`, `GetCurrentVirtualDesktop()` (0-based, −1 when
unknown), `SetCurrentVirtualDesktop(i)`, `SetVirtualDesktopCount(n)` (1..32)
and `MoveWindowToVirtualDesktop(id, i)` (−1 = on every desktop).

Windows documents none of this. The count, the order and the current desktop
are read where Explorer keeps them (`VirtualDesktopIDs` and
`CurrentVirtualDesktop` in the registry, as PowerToys reads them), a window's
desktop through `IVirtualDesktopManager`. Switching sends Explorer's own
Ctrl+Win+Left/Right, so it needs Explorer running; `SetVirtualDesktopCount`
only adds desktops - Explorer's Ctrl+Win+D, once per missing desktop, then
back to the desktop that was current - and answers false for a smaller count
(removing one is the user's, in Task View), and
`MoveWindowToVirtualDesktop` moves only the calling program's own windows and
never to "every desktop".

### The screen

| Call | Meaning |
|---|---|
| `GetScreenSize(w, h)` | The default screen's size in pixels; on Windows the primary monitor's, the one at 0,0 that a desktop window covers; on macOS the main display's - the one with the menu bar - in points (see `ListScreens`). |
| `ListScreens()` | Every monitor as a `DesktopScreenInfo` — `x`, `y`, `width`, `height` in physical pixels, `primary`, `number` - the system's own number for the monitor where it gives one (Windows: n of `\\.\DISPLAYn`, as its display settings number them; 0 on X11), `name` - what the system calls it (X11: the RandR monitor, `HDMI-1`; Windows: `DISPLAY2`; Wayland: the output's; empty where it gives none), to keep a setting per monitor by; two infos that differ only in it compare equal -, `model` - what the monitor calls itself (`DELL U2720Q`), the name to show a person who has to tell two apart: from the EDID on X11 (the RandR output's property) and Windows (`QueryDisplayConfig`), the compositor's model on Wayland, the display's name in System Settings on macOS; empty where the monitor does not say (a laptop's panel seldom does, a virtual machine's or a remote session's screen never), the same for two monitors of one model, and not compared either -, `builtIn` - whether it is the computer's own panel, which `UltraCanvasHardwareInfo::GetComputerModelName` names - and `scale`, the capture's pixels per unit of the rectangle (1 where it is in pixels already; a display's backing scale on macOS, 2 on a Retina display: the rectangle times `scale` is the monitor as `CaptureScreenImage` and `CaptureScreenArea` count it), `pixelWidth` and `pixelHeight` - the resolution in the monitor's own pixels, also where the rectangle is smaller because the system enlarges everything (macOS' points, a Wayland output with a scale) - and `widthMillimetres` and `heightMillimetres`, how large the monitor is (see [How large a monitor is](#how-large-a-monitor-is)) — the primary first, the rest left to right. On Windows `EnumDisplayMonitors`, the primary at 0,0 and a monitor left of or above it at negative coordinates; on X11 RandR's monitors in root-window coordinates, and while nobody chose a primary the one at the origin. On macOS the active displays (Quartz Display Services; of displays that mirror one another one is listed), in **points** - what a window is placed and sized in there, so a rectangle from here goes to `SetWindowPosition` as it is on every platform: the main display (the one with the menu bar) is the primary at 0,0, y runs down, a display left of or above it lies at negative coordinates, and `number` is 0. A capture there counts a display's own pixels, `scale` times as many. Where the platform tells no monitors apart, the one screen `GetScreenSize` reports; a monitor that spans others (a server's automatic whole-screen monitor listed beside ones set with `xrandr --setmonitor`) is left out. A desktop puts its own window on the primary monitor through `WindowConfig::desktopArea` and covers the others with windows of `WindowType::Desktop` placed the same way — UltraDesktop puts its wallpaper there, so a monitor is not left black. |
| `GetPointerPosition(x, y)` | Where the mouse pointer is, in the units of `ListScreens` - to open a window on the monitor the person is working on (UltraSnip's bar). X11: `XQueryPointer` on the root window; Windows: `GetCursorPos`; macOS: the location of an event made for the purpose (`CGEventCreate`), in points, without a permission. False with 0,0 on Wayland, which tells a client the pointer only over its own surfaces, and where the window system cannot answer (Windows' secure desktop). |
| `ReserveScreenEdges(windowId, left, right, top, bottom)` | Reserve strips along the screen's edges for a window — a desktop's bars, a dock — so maximised and tiled windows stop short of them (`_NET_WM_STRUT_PARTIAL` and `_NET_WM_STRUT` on X11; the work area shrinks accordingly). Physical pixels, 0 for an edge that reserves nothing, each strip the full length of its edge; call again to change, four zeros to release. `windowId` is the window's native handle. On X11 a strut is measured from the root window's edge whatever monitor the window is on, so a window that covers one monitor of several reserves an edge only where its monitor lies on that edge of the root (a strip from the root's edge across another monitor would push that monitor's windows aside) and its strips run the window's own extent, not the root's: a desktop on the right monitor reserves its right bar along its own height and nothing on the left. On Windows the edges are those of the monitor the window is on, so a bar on every monitor can reserve its own; each edge is an appbar of its own while Explorer's taskbar runs (placed beside Explorer's bars, and released when the window closes), and the work area itself (`SPI_SETWORKAREA`) when nothing else keeps it — UltraDesktop as the shell; call it from the window's own thread. Asking again for the same strips changes nothing. |
| `KeepMinimizedWindowsHidden()` | For a desktop that is the session's shell: on Windows without Explorer's taskbar, minimized windows kept out of sight as Explorer keeps them, instead of parked as small title bars along the bottom of the screen (Windows' behaviour when no shell says otherwise). Switches `ARW_HIDE` on for the session whenever something turned it off - an Explorer started and ended during the session puts it back as it ends - and moves a minimized window parked meanwhile off the screen, still minimized. Cheap enough every few seconds; UltraDesktop calls it every two. False beside Explorer's taskbar and on other systems. |
| `CanCaptureScreen()` | Whether this build can capture the screen at all: Linux (X11, and Wayland through the desktop portal), the BSDs, Windows and macOS; false on Android and WebAssembly, where a screenshot button is better not shown (ChatCube hides its). True does not promise a capture - it can still fail, with its reason (macOS before the person allows it). To let the person choose an area of the capture, see [UltraCanvasScreenAreaPicker](UltraCanvasScreenAreaPicker.md). |
| `CaptureScreen(pngPath, &error)` | The whole screen as PNG. The directory is created; false with the reason. On macOS, here and in `CaptureScreenImage`, the screen is the display the mouse pointer is on (the main one where that cannot be told): each display has pixels of its own there, and a window cannot span two. |
| `CaptureScreenImage(image, &error)` | The whole screen as pixels in memory, in a `DesktopScreenImage`: `width`, `height`, `stride` and `pixels`, four bytes a pixel in memory order B, G, R, unused — cairo's RGB24, the QR scanner's `BGRA32` — so a row goes to either without a copy; `x`, `y` where its top-left corner lies on the screen, and `scale`, its pixels per unit of `ListScreens` (1 except on macOS, the captured display's backing scale there) - `x / scale`, `y / scale`, `width / scale`, `height / scale` is the picture's place in the units a window is placed in. Nothing is written anywhere; for a caller that must not leave a file behind (UltraAuthenticator reads an enrolment QR code off the screen this way, and a PNG of it would be the seed in the clear). False with the reason, and `image` empty. |
| `CaptureWindowImage(id, maxWidth, maxHeight, image, &error)` | A small picture of one window of `ListWindows`, for a taskbar's previews: no larger than `maxWidth` x `maxHeight` (the window's proportions kept, never enlarged, shrunk by averaging so text thins out rather than breaking up), in the same `DesktopScreenImage` layout. On Windows the window draws itself into the picture (`PrintWindow` with `PW_RENDERFULLCONTENT`), so a window that others cover shows its own content; on Wayland the compositor copies the window (`ext-image-copy-capture-v1` of the window's `ext-foreign-toplevel-image-capture-source`, the window found on `ext-foreign-toplevel-list-v1` by its app id and title; wlroots 0.19 and later - sway 1.11, labwc, river - niri and others offer it, and elsewhere the answer is false with the reason), with the same result; on X11 it is the window's rectangle of the screen, which shows whatever lies on top of it; macOS has none yet. A minimized window has no picture. False with the reason, and `image` empty. Any thread: UltraDesktop takes its previews on a worker. |
| `ShowWindowThumbnail(destination, source, x, y, width, height)` / `HideWindowThumbnail(handle)` | A live picture of window `source`, drawn by the compositor into `destination` (a window of this program's) inside that rectangle of its client area, in physical pixels, the source's proportions kept and centred, and kept up to date. Unlike `CaptureWindowImage` it shows a minimized window as it last looked - also one minimized before the program started. Windows only (DWM's `DwmRegisterThumbnail`, what Explorer's taskbar thumbnails are); 0 elsewhere or on failure, and the caller captures instead. The handle ends with `HideWindowThumbnail` or with the destination window. UI thread. |
| `CaptureScreenArea(x, y, width, height, image, &error, withPointer = false)` | One rectangle of the screen - `x`, `y`, `width`, `height` in the pixels of `ListScreens` (macOS: in a display's own pixels, as `CaptureScreenImage` counts them - a monitor of `ListScreens` times its `scale`, not its points; where displays of different scales make a rectangle fit two of them, the display captured whole last is taken) - as pixels in memory, in the same `DesktopScreenImage` layout; the rectangle is clipped to the screen, and `image.x` / `image.y` say where the pixels came from (`CaptureScreenImage` sets them too: 0,0 on X11, the virtual screen's origin on Windows, which is negative when a monitor lies left of or above the primary). Cheaper than the whole screen and a crop - `XGetImage` of that much, a `BitBlt` of that much, on macOS a stream of that much once the same rectangle is asked for again within a second - which is what a screen recorder taking twenty frames a second of one window needs. False with the reason (a rectangle wholly off the screen among them), and `image` empty. `withPointer` draws the mouse pointer into the picture where it is, in the shape it has, as a recording shows it; where `CanCapturePointer()` is false the picture comes without it. |
| `CanCapturePointer()` | Whether `CaptureScreenArea` can draw the mouse pointer: Windows, macOS, X11 with the XFixes extension, and a Wayland compositor with `wlr-screencopy` (labwc, Sway, Hyprland) whose monitors it can copy - not GNOME or KDE on Wayland. It asks the window system: once for a settings page or the start of a recording, not for every frame. |
| `DefaultScreenshotPath()` | `<Pictures>/Screenshots/Screenshot 2026-09-29 14.05.31.png` — the user's Pictures folder from `GetWellKnownUserFolders`, the home directory when there is none. Dots in the time, since a colon is not a file-name character on Windows. |
| `DefaultRecordingPath()` | `<Videos>/Screen Recordings/Screen recording 2026-09-29 14.05.31.mp4` — the user's Videos folder, the home directory when there is none. Only names the file; the recorder (UltraSnip) creates the directory. |

On Windows a desktop window covers the primary monitor; the others get a
window each, kept while it is open:

```cpp
std::vector<std::shared_ptr<UltraCanvasWindow>> screenWindows;
for (const DesktopScreenInfo& screen : UltraCanvasDesktopShell::ListScreens()) {
    if (screen.primary) continue;
    WindowConfig config;
    config.type = WindowType::Desktop;
    config.desktopArea = Rect2Di(screen.x, screen.y, screen.width, screen.height);
    if (auto window = CreateWindow(config)) {
        window->Show();
        screenWindows.push_back(window);
    }
}
```

#### How large a monitor is

A monitor does not report a DPI but its size in millimetres, and
`DesktopScreenInfo` calculates from it: `DiagonalInches()` is the size it is
sold by, `Dpi()` its real pixels per inch.

```cpp
for (const DesktopScreenInfo& screen : UltraCanvasDesktopShell::ListScreens()) {
    if (screen.widthMillimetres <= 0) continue;   // the monitor does not say
    // DELL U2720Q: 597 x 336 mm, 27.0 inches, 163 DPI
    std::printf("%s: %d x %d mm, %.1f inches, %.0f DPI\n", screen.model.c_str(), screen.widthMillimetres,
                screen.heightMillimetres, screen.DiagonalInches(), screen.Dpi());
}
```

| Platform | Where the millimetres come from |
|---|---|
| Windows | the monitor's EDID, which Windows keeps in the device's registry key |
| X11 | the EDID (the RandR output's property), else RandR's own millimetres (Xwayland's are the compositor's) |
| Wayland | the compositor (`wl_output`) |
| macOS | Quartz Display Services (`CGDisplayScreenSize`) |

- **Unknown is 0**, for the millimetres and for both functions: a projector has
  no size, a remote session's screen none either, and a size that cannot be
  the monitor's is not passed on - an aspect ratio sent in its place (160 x 90,
  1600 x 900 mm: televisions do that), or one the platform made up from 72
  (macOS) or 96 DPI (an X server without a monitor's data).
- The size is turned with the picture: a monitor that stands upright is higher
  than wide.
- `Dpi()` is that of the resolution shown. It is **not** the DPI windows are
  scaled by (96, 120 or 144 on Windows, for 100, 125 or 150 %), which is the
  person's choice: to size a control use logical pixels, as everywhere; the real
  one is for a ruler, a preview in print size, or to tell two monitors apart.

### Devices

`ReadDeviceActivity()` returns a `DesktopDeviceActivity`, every field
best-effort and `warnings` saying in words what could not be read:

| Field | Source (Linux) | Source (Windows) |
|---|---|---|
| `webcamInUse` | a process of the user's holds a `/dev/video*` descriptor (`/proc/<pid>/fd`) | the camera consent store Windows' privacy indicator reads: a program's `LastUsedTimeStart` with no `LastUsedTimeStop` (Windows 10 1903 and later) |
| `microphoneInUse`, `speakerPlaying` | `/proc/asound/card*/pcm*c/sub*/status` (capture) and `pcm*p` (playback) say `state: RUNNING` — no sound-server dependency | an active Core Audio session on any capture or render endpoint |
| `bluetoothPresent`, `bluetoothPowered`, `bluetoothConnectedDevices` | `UltraCanvasHardwareInfo::ListBluetoothAdapters` | the same |
| `wifiPresent`, `wifiConnected`, `wifiSsid`, `lanConnected`, `vpnConnected`, `internetInterfaceUp` | `UltraCanvasHardwareInfo::ListNetworkInterfaces`; a tunnel is the `Tunnel` link type or a `tun`/`tap`/`wg`/`ppp`/`vpn`/`tailscale`… name | the same |
| `bytesReceived`, `bytesSent` | running totals over the network, each byte once: `UltraCanvasHardwareInfo::TotalNetworkTraffic` over the hardware adapters, so a VPN's bytes are not in them twice — keep the previous reading and show the difference over the time between the two (a reading takes a while of its own) | the same |
| `usbDeviceCount` | `UltraCanvasHardwareInfo::ListUSBDevices`, hubs not counted | the same |
| `batteryPresent`, `batteryPercent`, `batteryCharging` | `/sys/class/power_supply/*` of type `Battery` (a wireless mouse's or keyboard's, scope `Device`, is not the computer's) | `GetSystemPowerStatus`; on the mains and full counts as charging, as Linux's `Full` does |
| `batterySecondsToEmpty`, `batterySecondsToFull` | how long the battery lasts at the rate it is drained right now, and how long until it is full at the rate it is charged: `energy_now` over `power_now` (or `charge_now` over `current_now`), and what is missing to `energy_full` over the same rate; `-1` while the battery reports no rate | `SYSTEM_POWER_STATUS::BatteryLifeTime` for the time to empty (`-1` while Windows has no estimate); no time to full |
| `keyboardLayout` | the XKB layout list the server was configured with, indexed by the group in effect | the input locale of the window being typed into, as its lower-case country (`us`, `de`) |

It costs one procfs/sysfs walk and one hardware listing; polling it every
second or two is fine.

### Applications

| Call | Meaning |
|---|---|
| `ListApplications(iconSize)` | Every menu-visible desktop entry in the standard `applications` directories (`XDG_DATA_HOME`, then `XDG_DATA_DIRS`), one per desktop-file id — a user's entry shadows the system's, and a hidden user entry hides it — sorted by name, `iconFile` resolved at `iconSize`. Entries whose `TryExec` is not installed are left out. On Windows the Start menu's shortcuts instead (`%APPDATA%` and `%ProgramData%` `\Microsoft\Windows\Start Menu\Programs`), the user's shadowing the machine's of the same name: named as the folder's `desktop.ini` names them, programs only (no uninstallers, help files or web links), `program` the shortcut's target, `startupWMClass` its name (so `MatchApplication` finds its windows), `shortcutPath` the `.lnk`, `iconFile` a PNG of its icon. Then the Microsoft Store (packaged) applications, which have no shortcut there: the shell's *Applications* folder (`FOLDERID_AppsFolder`, what the Start menu's list is made of), each entry with its `appUserModelId` (`Microsoft.WindowsCalculator_8wekyb3d8bbwe!App`), its display name and a PNG of the tile icon the shell gives it, `program` empty. On macOS the application bundles in `~/Applications`, `/Applications`, `/Applications/Utilities`, `/System/Applications` and `/System/Applications/Utilities`, and one level of subfolders below them (`/Applications/Adobe Photoshop 2025/…`); agents and background-only bundles (`LSUIElement`, `LSBackgroundOnly`) left out, a bundle identifier listed once (the user's copy first): named as Finder names it (localized), `genericName` the bundle's `CFBundleName`, `program`, `exec` and `shortcutPath` the bundle, `startupWMClass` its bundle identifier, `categories` its `LSApplicationCategoryType` (`public.app-category.productivity`) when it declares one, `iconFile` a PNG of the icon Finder shows, at twice `iconSize`. |
| `LaunchApplication(entry, files, &error)` | Start it detached through `DesktopEntryCommand`; a `Terminal=true` entry is wrapped in the terminal the machine has. An entry with a `shortcutPath` is opened the way Explorer opens the shortcut — files, if any, go to its `program`. While no Explorer taskbar runs (the desktop is the shell), a shortcut to a bare `explorer.exe` — the Start menu's *File Explorer* — opens *This PC*: started with nothing to open, Explorer would take over as the session's desktop. An entry with an `appUserModelId` is started through `IApplicationActivationManager`, as the Start menu starts it (`shell:AppsFolder\<id>` when that is not there); it takes no files and refuses them with a reason. On macOS an application bundle is started through `NSWorkspace openApplicationAtURL` and brought to the front, as Finder starts it; a failure macOS reports later is logged. |
| `LaunchApplication(entry, files, options, &error)` | The same, started as `DesktopLaunchOptions` ask: `asAdministrator` - on Windows through the shell's `runas` verb (the UAC prompt; cancelling it is a failure), on Linux and the BSDs through `pkexec` with the display's variables passed on; and `compatibilityMode`, one of `CompatibilityModes()`' ids, handed to the program as the `__COMPAT_LAYER` variable - what Explorer's *Compatibility* tab sets, here for this start alone, the registry untouched. A shortcut is opened by the shell with them (Explorer's *Run as administrator* on a shortcut); any other entry runs its `DesktopEntryCommand`. With no option set it is the call above. A Microsoft Store application takes neither and is refused with the reason. Built on `ShellLaunchProcess` ([UltraCanvasUtils.h](../../UltraCanvas/include/UltraCanvasUtils.h)). |
| `CanLaunchAsAdministrator()` | Whether `asAdministrator` can work: Windows; Linux and the BSDs where `pkexec` is installed; never on macOS, Android or the web. |
| `CompatibilityModes()` | The compatibility modes a launcher offers, oldest Windows first: `{"WIN95", "Windows 95"}` … `{"WIN7RTM", "Windows 7"}`, `{"WIN8RTM", "Windows 8"}`. Empty everywhere but Windows. |
| `ApplicationEntryFromFile(path, out, iconSize)` | An entry for a file a person dropped on a launcher, as `ListApplications` would list it: a desktop entry (`.desktop`, read with `ReadDesktopEntry`), a Windows shortcut (`.lnk`: named after the file, `program` its target, `shortcutPath` the shortcut), a macOS application bundle (`.app`, opened by the shell), or a program file - an `.exe`, `.bat`, `.cmd`, an AppImage or anything executable (named after the file, `exec` the file quoted, `workingDirectory` its folder). The icon comes from the entry's icon name, or from the file itself (a program's or a shortcut's own icon, saved as a PNG in the disk cache's `launcher-icons`). False for anything else - a document, a folder - and for a file that is not there. UltraDesktop's Apps window adds what is dropped on it with it. |
| `LaunchProgram(name, args, &error)` / `FindProgram(name)` | A program by name — `"UltraFiler"` — looked for next to this executable first (a build tree, a bundle), then on `PATH`. On macOS, where each application is a bundle of its own, `<name>.app` beside this application's bundle and in `~/Applications` and `/Applications` comes before `PATH`. An application hosted in this program that stands in for the name ([UltraCanvasHostedApps](UltraCanvasHostedApps.md#standing-in-for-a-program), MobilePC's UltraFiler) is started instead, with the arguments; `FindProgram` does not report it. |
| `MatchApplication(window, applications)` | The desktop entry a window (`DesktopWindowInfo`) belongs to, among `ListApplications()`: on Windows first the entry whose `appUserModelId` is the window's (a Store application: Calculator's window is Calculator's entry), then the entry whose `StartupWMClass` is the window's `WM_CLASS`, else whose program, icon name or name the class or instance spells, case aside (`Gimp-2.10` is `gimp-2.10`'s). A class or instance that is a reverse-DNS id with no entry of its own (`org.ultraos.ultramail`, an UltraCanvas application's bus id) is then read by its parts after the domain (`ultramail`), the last first, as `FindApplicationIcon` reads an id. `nullptr` when none matches. UltraDesktop's clipboard panel uses it to know what the window being pasted into takes. |
| `FindApplicationIcon(appId, size)` | The icon file of an application known only by its id - the `appId` a notification or a message names: on Windows the AppUserModelID's icon through `shell:AppsFolder`, as the Start menu shows it (also for a Store application with no desktop entry); elsewhere, or when Windows has none, `FindDesktopIconFile(appId, size)` (an icon-theme name or the desktop entry's); failing that, the icon of the `ListApplications` entry whose AppUserModelID, `StartupWMClass` (the window class), program, icon name or name is the id - or, for a reverse-DNS id such as an UltraCanvas application's bus id (`org.ultraos.ultramail`), one of its parts after the domain (`ultramail`), the last first. The list is read at most once a minute. Empty when none is found. |
| `OpenApplication(appId, &error)` | Brings an application known only by its id in front - what a notification's *Open* does when it offers nothing itself: a window whose AppUserModelID, WM_CLASS or name is the id is activated; else the application is started - on Windows through `shell:AppsFolder` by its AppUserModelID (Store and desktop applications alike), elsewhere the `ListApplications` entry whose AppUserModelID, `StartupWMClass`, program, icon name or name is the id. A reverse-DNS id such as an UltraCanvas application's bus id (`org.ultraos.ultramail`) also names a window or an entry by one of its parts after the domain (`ultramail`), the last first, as `FindApplicationIcon` does. False with the reason. |

### In place of the system's desktop

<!-- doc-check: std::string program; -->

A desktop takes the place of the system's in one of two ways, a
`DesktopReplacement`:

- **`Beside`** — started at sign-in, while the system's desktop keeps running.
  On Windows: a value *UltraCanvas Desktop* under the user's `Run` key (so it
  is listed among Task Manager's startup apps) and Explorer's taskbar set to
  auto-hide, its state before the first switch recorded. Explorer's tray, its
  notifications, its Start menu and the programs that need it go on working.
  It takes effect at once.
- **`Instead`** — the session's shell: the system's desktop does not start at
  all. On Windows the account's own shell setting (Winlogon's `Shell` under
  `HKEY_CURRENT_USER`, which sign-in reads before the machine's) names
  **UltraCanvasShellGuard**, which must sit beside `program`, followed by
  `program` and its arguments. It takes effect at the next sign-in.
- `Off` — the system's own desktop.

```cpp
std::string error;
if (UltraCanvasDesktopShell::CanReplaceSystemDesktop(DesktopReplacement::Instead) &&
    !UltraCanvasDesktopShell::ReplaceSystemDesktop(program, {"--shell"}, &error,
                                                   DesktopReplacement::Instead)) {
    debugOutput << "Not the shell: " << error << std::endl;
}
```

| Call | Meaning |
|---|---|
| `CanReplaceSystemDesktop(how = Beside)` | Whether this platform has that switch for which desktop a session starts: true on Windows for `Beside`, and for `Instead` where Windows has a host for its Microsoft Store applications without Explorer (`%SystemRoot%\System32\ShellAppRuntime.exe`, Windows 11) - on Windows 10 Settings and the other Store applications would not open instead of Explorer, so only `Beside` is offered there; false where the session itself decides (ULTRA OS, Linux) and elsewhere - and on Windows from a copy running out of its MSIX package (the Microsoft Store), whose `HKEY_CURRENT_USER` writes stay in the package's own registry, which sign-in never reads. |
| `GetSystemDesktopSwitchUnavailableReason(how = Beside)` | Why `CanReplaceSystemDesktop(how)` is false where the platform has the switch, as a sentence to show the user (the MSIX package, with the installer as the way, for both; for `Instead` also a Windows without the Store applications' host - Windows 10); `""` when the switch can be made and where there is none. An account that already runs `Instead` on such a Windows is not touched: `GetSystemDesktopReplacement()` says `Instead`, and `Beside` and `RestoreSystemDesktop` are its ways out. UltraDesktop's settings menu and UOS-Settings show it where the switch would be. `ReplaceSystemDesktop` fails with the same sentence, and `RestoreSystemDesktop` from a package fails unless nothing was replaced. |
| `ReplaceSystemDesktop(program, arguments, &error, how = Beside)` | From now on this account's sign-in starts `program` (an absolute path) with `arguments`, beside the system's desktop or instead of it. One at a time: switching to one removes the other. `Instead` is refused, writing nothing, when UltraCanvasShellGuard is not beside `program`, and on a Windows where `CanReplaceSystemDesktop(Instead)` is false, with that reason. No administrator rights; no other account changes. |
| `RestoreSystemDesktop(&error)` | The way back from either: the start at sign-in removed, the account's shell setting removed when it names the guard (never another program's), and the taskbar given the recorded state — as it was, not a default. True, changing nothing, when nothing was replaced (and on every platform without the switch). |
| `GetSystemDesktopReplacement()` | `Off`, `Beside` or `Instead`, as the account is set now. |
| `IsSystemDesktopReplaced()` | Whether it is anything but `Off`. |
| `IsSystemDesktopRunning()` | Whether the system's own desktop runs in this session — Explorer's taskbar on Windows (a notification area this process hosts does not count). False in a session where a desktop runs `Instead`. |

UltraDesktop switches over with `--use-as-desktop` (beside) or
`--use-instead-of-explorer`, and back with `--restore-desktop`; it passes
itself `--session` or `--shell` for the sign-in, and closes within a second
when a session desktop finds the switch gone — so turning it off in
UOS-Settings brings the Windows desktop back at once. See
[UltraDesktop on Windows](../UltraDesktop/README.md#on-windows).

#### UltraCanvasShellGuard

What the sign-in starts when a desktop runs instead of Explorer
(`OS/MSWindows/ShellGuard/`, built beside the applications). Its one job is
that the screen is never left empty:

- it starts the desktop, and starts it again when it crashes;
- it starts Explorer for the session when the desktop fails three times
  within a minute or cannot start at all — and tells the user why;
- it starts Explorer when the desktop exits by itself (switched back, or
  closed — not when the session is ending, which closes it too), and, should
  the desktop hang, when the account's shell setting
  stops naming the guard — `UltraDesktop --restore-desktop` from Task
  Manager's *Run new task* — after five seconds' grace;
- it does for the session what Explorer would have: tells the sign-in screen
  the desktop is up, hides minimized windows instead of parking them at the
  screen's corner, and starts the programs that start with Windows (the `Run`
  and `RunOnce` keys, the policy `Run` lists, the Startup folders — except
  those switched off in Task Manager);
- before the desktop, every time it starts it, it starts the host Windows 11
  has for a session without Explorer,
  `%SystemRoot%\System32\ShellAppRuntime.exe`, unless someone holds the
  session's shell window (`GetShellWindow`) already, and waits up to five
  seconds for the host to hold it. The host is what lets a Microsoft Store
  application (Settings, Calculator) show its window: with no host,
  `IApplicationActivationManager::ActivateApplication` and an `ms-settings:`
  link end in `0x80040900` or at a splash screen, and a host started after
  the desktop leaves them at the splash screen too. A Windows without the
  file (Windows 10) goes without, and the log says so. The host starts the
  programs that start with Windows itself, as Explorer does, so where it
  holds the shell window the guard leaves them to it; and the guard ends it
  before it starts Explorer, which takes the desktop only while no one holds
  the shell window.

It is a program of its own, linking nothing of the framework and its C++
runtime statically, so a desktop that cannot even load — a DLL missing after
a half-finished update — still gets its fallback. Started any other way (by
hand, by a test, while Explorer runs) it only starts and restarts the program.
What it did is logged to `%LOCALAPPDATA%\UltraCanvas\ShellGuard.log`. Exit
codes: 0 the desktop exited normally or Explorer took over, 1 it could not be
started, 2 no program named, 3 three failures within a minute.

Two `DWORD` values under `HKEY_CURRENT_USER\Software\UltraCanvas\DesktopShell`,
read when the guard starts as the session's shell, are for a Windows on which
the host misbehaves: `StartShellAppRuntime` = 0 does not start it, and
`StartupProgramsByGuard` = 1 has the guard start the programs that start with
Windows also beside it.

Without Explorer, Windows has nobody for the parts of its interface Explorer
hosts: the Start menu, the quick settings and the notification centre,
Explorer's own keyboard shortcuts (Win+E, Win+R, Win+X …), and programs that
measure the taskbar (`SHAppBarMessage`) are told there is none. Microsoft
Store applications open where the guard's host runs — Windows 11 — with a
plain backdrop in place of Mica and acrylic, whose wallpaper surface Explorer
supplies. On Windows 10 nobody holds the shell window while the desktop runs
instead of Explorer, and the calls that would open Settings say so:
`CanOpenDisplaySettings()` and `UltraCanvasWireless::HasSystemSettings()` are
false, and `OpenDisplaySettings` / `OpenSystemSettings` fail with the reason.
So does `LaunchApplication` (and `OpenApplication`) for a Store application
proper - one whose installed manifest gives it a class of its own as entry
point or a start page (Settings, Calculator), which sits in a frame the shell's
host draws. A packaged desktop program (`EntryPoint="Windows.FullTrustApplication"`,
or a `uap10:RuntimeBehavior` such as `packagedClassicApp`: Windows Terminal, a
Windows App SDK application) has a window of its own and starts as ever, and
so does a desktop program's AppUserModelID. An application whose manifest
cannot be read is tried, and refused with the same reason when the activation
fails.

### The notification area

<!-- doc-check: std::atomic<bool> trayDirty; -->

`UltraCanvasTrayHost` is the system tray for a desktop that is the session's
shell: on Windows the window every program's `Shell_NotifyIcon` talks to
(`Shell_TrayWnd`); on Linux the StatusNotifierWatcher and StatusNotifierHost
on the D-Bus session bus that every program's StatusNotifierItem registers
with (Telegram, Nextcloud, Steam, the network and volume applets — anything
built on KStatusNotifierItem, libappindicator or Qt's `QSystemTrayIcon`).
Each runs on a thread of its own, so a busy desktop never stalls a program
adding its icon.

```cpp
UltraCanvasTrayHost tray;   // a member: Stop() runs in its destructor
std::string error;
if (!tray.Start([this]() { trayDirty.store(true); }, &error)) {   // the host's thread!
    debugOutput << "No tray icons: " << error << std::endl;
}
// On the UI thread, when trayDirty was set:
for (const DesktopTrayIcon& icon : tray.ListIcons()) {
    const std::string id = icon.id;
    taskbar->AddButton("tray-" + id, "", icon.iconFile, [&tray, id]() {
        tray.Click(id, TrayClick::Left);
    });
}
```

| Call | Meaning |
|---|---|
| `Start(onChanged, &error)` | Hosts the notification area and asks the programs already running to add their icons again (`TaskbarCreated`). False, saying why, while another notification area runs — Explorer's taskbar, when the desktop runs beside it; another `org.kde.StatusNotifierWatcher` on Linux (KDE's or GNOME's), named in the reason; only one can — without a D-Bus session bus (the host never autolaunches one), and on a platform with none to host. `onChanged` runs on the host's thread and must only hand the news over. |
| `Stop()` | Takes the window down; joins, so no callback runs after it returns. `IsRunning()`. |
| `ListIcons()` | The icons, in the order the programs added them, hidden ones left out: `DesktopTrayIcon { id, tooltip, iconFile, appClass, processId, balloonTitle, balloonText, balloonSerial }`. `iconFile` is a PNG of the icon in the disk cache, named after its pixels (an animated icon's frames are each written once); `appClass` the program's name, as `DesktopWindowInfo`'s. A new balloon gets a new `balloonSerial`: a desktop shows each serial once, as a toast. On Linux `iconFile` is the item's `IconPixmap` (the frame nearest 22 px) written once as a PNG, or its `IconName` resolved through the item's own `IconThemePath` and then the installed icon themes (an SVG where the theme has one); `tooltip` is the ToolTip's title and description (`title: description`), else the `Title`; `appClass` the item's `Id`, else the program's name from `/proc`; a `Passive` item is left out and `NeedsAttention` shows the attention icon; the balloon fields stay empty (the protocol has none). `menu` is the item's dbusmenu as data (see `ActivateMenuItem`). Any thread. |
| `Click(id, button)` | A click at the mouse pointer, handed to the program as the notification area would — on Windows in the form the program asked for with `NIM_SETVERSION` (the button message alone; plus `NIN_SELECT` and `WM_CONTEXTMENU`; or the anchor point and the icon's id packed in) — with the foreground handed on, so the program's menu or window can come forward. Two left clicks within the double-click time are a double click. On Linux the item's `Activate`, `SecondaryActivate` (middle) or `ContextMenu` (right, and left for an icon that is only a menu). False when the icon is gone. Any thread. |
| `ActivateMenuItem(id, itemId)` | The choice from an icon's `menu` (`DesktopTrayIcon::menu`, a tree of `DesktopTrayMenuItem { id, label, iconFile, enabled, separator, checkable, checked, children }`), handed to the program - on Linux the dbusmenu's "clicked" event for that entry. The list is filled where the program hands its menu over as data rather than drawing it itself (the StatusNotifierItem's dbusmenu, `com.canonical.dbusmenu`): read after one `AboutToShow` (some programs fill it only then) and again on its `LayoutUpdated` / `ItemsPropertiesUpdated`, the entries with their label (the `_` mnemonic stripped), `enabled`, `separator`, `checkable` / `checked` for check marks and radio items, an icon (`icon-name` or `icon-data`) and `children` for a submenu, hidden entries left out. A desktop draws it as a menu of its own and reports the choice here. Empty on Windows, where `Click(id, TrayClick::Right)` opens the program's own. False when the icon or the entry is gone. Any thread. |

On Windows the host answers `Shell_NotifyIconGetRect` with a square around
the point the icon was last clicked at, so a program's popup opens beside it,
and drops the icon of a program that ended without removing it. It does not
answer `SHAppBarMessage`.

On Linux the host owns `org.kde.StatusNotifierWatcher` and
`org.kde.StatusNotifierHost-<pid>` on a private connection and exports
`/StatusNotifierWatcher` with `RegisterStatusNotifierItem` /
`RegisterStatusNotifierHost`, the `RegisteredStatusNotifierItems`,
`IsStatusNotifierHostRegistered` and `ProtocolVersion` properties and the
registered / unregistered signals. An item is a bus name, a bus name and
path, or a path alone (the sender's name, `/StatusNotifierItem` by default);
its id is `<busname><path>`. Its properties are read over
`org.freedesktop.DBus.Properties` (`org.kde.StatusNotifierItem`, else
`org.freedesktop.StatusNotifierItem`), re-read on its `New*` signals, and
the item is dropped when its connection leaves the bus. Every call to a
program has a short timeout and clicks expect no reply, so a hung program
holds up nothing but its own icon. `Stop()` closes the connection, which
releases the names at once.

### The numbers programs put on their icons

<!-- doc-check: std::atomic<bool> countsDirty; DesktopWindowInfo window; -->

`UltraCanvasLauncherCounts` hears the number a program asks a panel or dock
to show on its icon - unread messages, a download's count - so a taskbar can
draw it on the program's button. On Linux the programs send it as
`com.canonical.Unity.LauncherEntry.Update(app_uri, {count, count-visible})`
on the session bus (the Unity launcher API, which KDE Plasma, the GNOME Dash
to Dock / Ubuntu Dock, Plank and Latte show, and which
`UltraCanvasWindowBase::SetBadgeCount` sends for an UltraCanvas
application). Listening takes nothing from another panel: every listener
hears the same signal.

```cpp
UltraCanvasLauncherCounts counts;   // a member: Stop() runs in its destructor
std::string error;
if (!counts.Start([this]() { countsDirty.store(true); }, &error)) {   // the listener's thread!
    debugOutput << "No numbers on the icons: " << error << std::endl;
}
// On the UI thread, when countsDirty was set:
const int unread = counts.CountFor(window);   // 0: none shown
```

| Call | Meaning |
|---|---|
| `Start(onChanged, &error)` | Listens on a thread of its own (a `GMainContext` of its own). False, saying why, without a D-Bus session bus (it never autolaunches one) and where programs publish no such number (Windows and macOS draw it themselves). `onChanged` runs on the listener's thread and must only hand the news over. |
| `Stop()` | Joins, so no callback runs after it returns; the numbers go. `IsRunning()`. |
| `Counts()` | The numbers shown now, by desktop entry (`"ChatCube.desktop"`), hidden (`count-visible` false) and zero ones left out. Any thread. |
| `CountFor(window)` | A `DesktopWindowInfo`'s program's number, 0 for none: the entry named after its class or instance (any case, also as the last part of a reverse-DNS name, `org.gnome.Nautilus`), or the entry whose `StartupWMClass=` is its class, read from the applications folders the first time. Any thread. |

A program's number goes when its connection leaves the bus (`NameOwnerChanged`),
so a program that crashed leaves no number behind. An `Update` that names
only one of `count` and `count-visible` changes only that one.

### The end of the session, and the lock

| Call | Meaning |
|---|---|
| `CanEndSession()` | Whether this backend can sign out, restart and shut down: true on Windows, and on Linux while logind answers on the system bus (decided once). |
| `EndSession(how, &error)` | `SessionEnd::SignOut`, `Restart` or `ShutDown`: the system asks every program to close, and a program may still refuse. On Windows `ExitWindowsEx`, with the shutdown privilege every account that may shut down holds switched on first. On Linux logind: its manager's `Reboot` and `PowerOff` (with the "interactive" flag, so polkit is asked as the desktops' own menus ask it, and an active local session needs no password), and `Terminate` on this process's own session to sign out, after which the display manager shows the sign-in again. What a desktop's menu offers when it is the shell and no Start menu runs. |
| `CanLockSession()` | Whether `LockSession` has anyone to ask: true on Windows; on Linux with logind or a session bus. |
| `CanOpenDisplaySettings()` | Whether `OpenDisplaySettings` has something to open: true on macOS; on Windows while someone holds the session's shell window (`GetShellWindow`: Explorer, or the host UltraCanvasShellGuard starts on Windows 11) - Settings is a Microsoft Store application, which shows no window without one, so a desktop instead of Explorer on Windows 10 has nothing to open; on Linux when one of the display tools below is installed. |
| `OpenDisplaySettings(&error)` | Open the system's own display settings - resolution, arrangement, the primary monitor - and not wait for them: `ms-settings:display` on Windows, System Settings > Displays on macOS, on Linux the first installed of `gnome-control-center display`, `systemsettings` / `kcmshell6` / `kcmshell5 kcm_kscreen`, `xfce4-display-settings`, `cinnamon-settings display`, `mate-display-properties`, `lxqt-config-monitor`, `budgie-control-center display`, `wdisplays`, `nwg-displays`, `arandr`, `lxrandr` (the session's own desktop's first, `XDG_CURRENT_DESKTOP`; the xrandr front ends not under Wayland). False with the reason. |
| `LockSession(&error)` | Lock the screen - a desktop's *Lock screen* and Super+L. Windows `LockWorkStation`; on Linux `Lock` on this process's logind session, which sends the `Lock` signal the screen locker waits for ([UltraCanvasSessionLock](UltraCanvasSessionLock.md) reports it like any other lock), and without logind `org.freedesktop.ScreenSaver.Lock` on the session bus, which every screensaver implements. False with the reason. |

### The loudspeaker

The default output's volume and mute, as a desktop's speaker icon shows and
sets them:

```cpp
DesktopAudioOutput speaker = UltraCanvasDesktopShell::ReadAudioOutput();
if (speaker.available) {
    slider->SetValue(static_cast<float>(speaker.volumePercent));   // "Speakers (Realtek)": speaker.device
    UltraCanvasDesktopShell::SetAudioOutputVolume(speaker.volumePercent + 5);
    UltraCanvasDesktopShell::SetAudioOutputMuted(true);
}
```

| Call | Meaning |
|---|---|
| `ReadAudioOutput()` | A `DesktopAudioOutput { available, volumePercent, muted, device, headphones, bluetooth, error }`: the sound server's default output - its name as the server gives it, its volume as a percentage (PulseAudio allows more than 100, which is reported as it is) and whether it is muted; whether it is headphones, a headset or earphones rather than a loudspeaker, and whether it is connected by Bluetooth. `available` is false with `error` saying why when no sound server answers. A few milliseconds: fine when a panel opens or every few seconds, not every frame. |
| `SetAudioOutputVolume(percent, &error)` | Every channel to that level; 0 to 100 on Windows, up to 150 where PulseAudio allows it. |
| `SetAudioOutputMuted(muted, &error)` | Mute or unmute. |

On Linux the backend talks to PulseAudio, or to PipeWire through its
PulseAudio service, with `libpulse.so.0` loaded at run time - the framework
does not depend on a sound server, and a machine without one still runs the
desktop, whose panel then says so - connecting, asking and disconnecting for
each call with a two-second deadline, and never starting a server (no
autospawn). On Windows it is the default render endpoint's
`IAudioEndpointVolume`; the device name is its friendly name.

`headphones` comes from the active port on Linux (a laptop's jack is another
port of the same sound card: `analog-output-headphones`), then from the
device's form factor (`device.form_factor`; on Windows the endpoint's
`PKEY_AudioEndpoint_FormFactor`), and where neither says headphones, from the
name - "Speakers (G733 Gaming Headset)" is a headset. `bluetooth` is the sound
server's `device.bus` / `device.api`, on Windows the Bluetooth enumerator of
the sound card behind the endpoint. Both stay false where the system does not
say and the name does not give it away: a Windows driver that plays the jack
under the loudspeaker's own endpoint cannot be told from the loudspeaker.

### The microphones and the cameras

Every microphone together, and every camera together, switched off and on for
all programs - a desktop's privacy switch, not one program's own mute button:

```cpp
DesktopAudioInput microphones = UltraCanvasDesktopShell::ReadAudioInput();
std::string error;
if (microphones.available && !microphones.muted)
    UltraCanvasDesktopShell::SetAudioInputsMuted(true, &error);

DesktopCameras cameras = UltraCanvasDesktopShell::ReadCameras();
if (cameras.switchable && !cameras.off) {
    // May wait while the system asks for a password: not on the UI thread.
    std::thread([] {
        std::string reason;
        UltraCanvasDesktopShell::SetCamerasOff(true, &reason);
    }).detach();
}
```

| Call | Meaning |
|---|---|
| `ReadAudioInput()` | A `DesktopAudioInput { available, muted, count, device, error }`: whether there is a microphone, whether every one of them is switched off, how many there are (-1 where nothing could say) and the default one's name. What a loudspeaker plays (PulseAudio's monitor sources) is no microphone and is not counted. `available` is false with `error` saying why when there is none or no sound server answers. |
| `SetAudioInputsMuted(muted, &error)` | Mute or unmute every microphone in the sound server: a program that is listening goes on, and hears silence. |
| `ReadCameras()` | A `DesktopCameras { count, off, switchable, asksForPassword, device, error }`: how many cameras there are, the switched-off ones included, whether every one of them is off, whether `SetCamerasOff` can switch them and whether the system will ask for an administrator's password first. `error` says why they cannot be switched, or that there is none. |
| `SetCamerasOff(off, &error)` | Switch every camera off or on. Takes as long as a person needs for the password. |

| Platform | Microphones | Cameras |
|---|---|---|
| Linux (X11 and Wayland) | every source of PulseAudio, or of PipeWire's PulseAudio service, that is no monitor | the USB device's `authorized` switch in sysfs: the camera is gone for every program, one that is filming included, until it is switched on, plugged in again or the computer restarts, and its built-in microphone with it. Written directly where the file is writable (a distribution's udev rule), else through `pkexec`, which asks for the password (`asksForPassword`). A camera that is not connected by USB cannot be switched |
| Windows | the mute of every active capture endpoint | the account's own privacy setting (Settings > Privacy & security > Camera) in the consent store. A program that is already filming may keep its picture. Not where an administrator has switched the cameras off for the whole computer, and not in a copy from the Microsoft Store, whose registry writes stay its own |
| macOS, Android, WebAssembly | none: `available` false with the reason | none: `switchable` false with the reason |

### Notices

A count an application publishes for the desktop to show: UltraMail publishes
its unread total under `"UltraMail"`, the desktop shows it as the badge on the
mail icon. The transport is one small JSON file per application in
`NoticesDirectory()` (`$XDG_RUNTIME_DIR/ultraos/notices`, else
`$XDG_CACHE_HOME`, else `~/.cache`), written atomically, so a publisher needs
no link to the desktop and the desktop none to the publisher.

`PublishNotice(app, count, text, kind)`, `RemoveNotice(app)`, `ReadNotices()`,
`ReadNotice(app)` (a `DesktopNotice { application, count, text,
updatedUnixSeconds, kind }`; `updatedUnixSeconds` 0 means nobody published).

`kind` says what the count is. `DesktopNoticeKind::OwnCount`, the default, is
the publisher's own number: its unread mail or messages, which the desktop
also puts on the publisher's taskbar button. `DesktopNoticeKind::TotalOfOthers`
is a total of other programs' counts, such as UltraNotifications' unread
notifications from every program; the desktop shows it where it has a place
for it (the bell) but never on the publisher's button, because each of those
programs already shows its own number. A file written before the kind
existed reads as `OwnCount`.

```cpp
UltraCanvasDesktopShell::PublishNotice("UltraMail", 14, "14 unread, 3 today");
UltraCanvasDesktopShell::PublishNotice("UltraNotifications", 9, "", DesktopNoticeKind::TotalOfOthers);
```

### The monitor

`UltraCanvasDesktopShellMonitor::Start(onChanged)` reports when the window
list, the active window, the current desktop or the number of desktops
changes; `Stop()` joins, so no callback runs after it returns. The callback
runs on the monitor's thread and must only hand the news over — set an
atomic, post to the UI thread. One change can produce several callbacks; the
receiver coalesces. Where the platform cannot notify, `Start()` succeeds and
nothing is ever reported: `IsNative()` says which. On Windows the monitor's
thread sets WinEvent hooks (a window shown or hidden, the foreground,
minimizing, the cloaking a desktop switch does) and watches Explorer's
virtual-desktop registry key; the hooks go in a moment after `Start()`
returns, on that thread.

### Global shortcuts

<!-- doc-check: void TogglePanel(); -->

`UltraCanvasGlobalShortcut` is a key combination that reaches the program
whichever window has the focus — UltraDesktop's `Super+V` for its clipboard
panel:

```cpp
UltraCanvasGlobalShortcut shortcut;   // a member: Stop() runs in its destructor
std::string error;
if (!shortcut.Start("Super+V", [this]() {
        // The shortcut's own thread: hand the press to the UI thread.
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([this]() { TogglePanel(); });
        }
    }, &error)) {
    debugOutput << "Super+V is not available: " << error << std::endl;
}
```

`Start(accelerator, onPressed, &error)` reads `Super`, `Ctrl`, `Alt` and
`Shift` and one key (`"Ctrl+Alt+H"`, `"Super+V"`); it fails, saying why, when
the combination cannot be read, when another program already holds it, and on
a platform without global shortcuts. The key is a letter, a digit, a sign or
a name — `Space`, `Return`, `PageUp`, `Print`, `F11` — as
[KeyShortcut](UltraCanvasShortcutInput.md) writes it, and
`UltraCanvasShortcutInput` is the field that lets a person choose one.
`"Super"` alone is a **tap** of the
Super (Win) key — down and up with no other key between, so `Super+E` is not
one (on X11 no mouse button either, so `Super`+drag is not one). Neither platform grabs the key for it, which would take it from every
other combination: on Windows a low-level keyboard hook on the shortcut's
thread sees the key without taking it from anyone, and on X11 the shortcut
watches XInput2's raw key events on the root window, which every client may
without a grab (`XI_RawKeyPress` / `XI_RawKeyRelease` of either Super key
and of whatever is pressed while it is held). It asks for XInput **2.2**: a
client of 2.0 gets no raw events while another client has the keyboard
grabbed, and the window managers that open an overview on Super (GNOME's,
Cinnamon's, Xfce's) hold that key, so such a client took `Super+Space` for a
tap and missed the tap itself. Explorer opens its Start menu
on that tap, so a desktop asks for it only where Explorer does not run:
UltraDesktop as the shell, and on Linux, opens its *Applications* window
with it. Another modifier alone is refused. `Stop()` joins the thread, so no
callback runs after it returns; `IsRunning()`. `IsSessionManaged()` says
whether the session gives the shortcuts out instead of the first program that
asks — on Wayland, where the compositor may ask the person first and may bind
other keys than the ones suggested.

`StartExclusive(accelerator, onPressed, &error)` is the same with the key
**taken from everyone else**, even from the system: Print Screen then opens
UltraSnip and not Windows' Snipping Tool, whatever *Use the Print screen key
to open screen capture* says. On Windows no hot key is registered (the
system may hold this one); a `WH_KEYBOARD_LL` hook on the shortcut's thread
swallows the press made with exactly the given modifiers, and the release
that ends it, so `Alt+Print` stays the system's when `"Print"` is taken. On
X11 the passive grab `Start` makes is exclusive already, and on Wayland the
compositor decides.

<!-- doc-check: void StartSnip(); -->

```cpp
UltraCanvasGlobalShortcut printKey;   // a member
std::string error;
if (!printKey.StartExclusive("Print", [this]() {
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([this]() { StartSnip(); });
        }
    }, &error)) {
    debugOutput << "Print Screen stays the system's: " << error << std::endl;
}
```

The callback runs when the combination's key is **let go**, once however long
it is held. While the key is down the shortcut's grab holds the keyboard, and a
window opened and focused in that time could lose the focus again when the
grab ended; a window opened on release keeps it.

On Windows a shortcut is a `RegisterHotKey` on the shortcut's own thread, and
the callback runs when the combination is pressed, once however long it is
held (there is no grab to lose the focus to). Explorer keeps most Win-key
combinations for itself while it runs — `Super+V` is its clipboard history —
so `Start` reports those as taken by another program; with UltraDesktop as
the shell they are free.

## Backends

| Platform | Backend |
|---|---|
| Linux, BSD | `x11`: the EWMH root-window properties every window manager on ULTRA OS and the Linux desktops maintains (`_NET_CLIENT_LIST_STACKING`, `_NET_ACTIVE_WINDOW`, `_NET_WM_DESKTOP`, `_NET_CURRENT_DESKTOP`, …); actions as the client messages the specification prescribes, so the manager decides how a window is raised or closed; the screenshot through `XGetImage` on the root window into a BGRx buffer, which `CaptureScreenImage` hands over as is and `CaptureScreen` writes with cairo's PNG writer; the pointer in a `CaptureScreenArea` through XFixes (`XFixesGetCursorImage`, drawn over the picture); the monitors from RandR (`XRRGetMonitors`); the monitor on its own connection with `PropertyChangeMask` on the root, sleeping in `poll()` on it and a wake pipe; a global shortcut as a passive `XGrabKey` on the root window (with the Caps Lock and Num Lock variants), on a connection and thread of its own the same way, and `BadAccess` reported as "another program holds it"; the Super tap through XInput2's raw key events on that connection. The queries open a connection of their own, so they run from any thread and without an UltraCanvas window (the headless `UltraDesktop --windows`). The end of the session and the lock through logind on the system bus (`OS/Linux/UltraCanvasLinuxDesktopShellSession.cpp`), the loudspeaker through libpulse loaded at run time (`UltraCanvasLinuxDesktopShellAudio.cpp`), the notification area (`UltraCanvasLinuxTrayHost.cpp`) as a StatusNotifierWatcher and host on the D-Bus session bus through GDBus, on a private connection and a `GMainContext` of its own: items' properties over `org.freedesktop.DBus.Properties`, pixmaps written through cairo as PNG files in the disk cache's `desktop-icons` folder (`$XDG_CACHE_HOME/UltraCanvas`, named after their pixels and swept by its rule), theme names through the item's `IconThemePath` and `FindDesktopIconFile`, dbusmenu menus (`com.canonical.dbusmenu`) as data, clicks as `Activate` / `SecondaryActivate` / `ContextMenu` at the pointer read from the query connection; refused while another watcher owns the name. No switch at sign-in: the session owns that. |
| Linux on Wayland (`-DULTRACANVAS_WAYLAND=ON`) | `wayland` (`OS/Linux/Wayland/UltraCanvasWaylandDesktopShell.cpp`), phases 1 and 2 of `WaylandDesktopShellProposal.md`: the monitors from the compositor's `wl_output`s (position, mode and scale; the first announced is the primary, Wayland naming none), the devices from the same procfs and sysfs probes as X11, the keyboard layout from the seat's xkb keymap; the session's end and lock, the loudspeaker and the notification area are the shared Linux files above, a tray click reported at the last pointer position in the shell's own window (a Wayland client knows no screen position). The window list and its monitor are `wlr-foreign-toplevel-management`, the virtual desktops `ext-workspace-v1` (labwc 0.8.3 or later; it ties no window to a desktop, so a window's desktop is unknown and `MoveWindowToVirtualDesktop` answers false), `ReserveScreenEdges` the layer-shell zones of the program's own desktop window; checked on Debian 13 in the ULTRA OS session. The screenshot and the global shortcuts go through the desktop portals; `xdg-desktop-portal-wlr` has no GlobalShortcuts, so there the shortcuts answer false with the reason and the compositor's key bindings run `UltraDesktop --command` instead. `GetWindowBounds`, `MoveWindowTo` and `GetPointerPosition` answer false: no protocol tells a client those. `CaptureWindowImage` is the compositor's copy of the window through `ext-image-copy-capture-v1` (with `ext-image-capture-source-v1` and `ext-foreign-toplevel-list-v1`, the three XML files carried under `OS/Linux/Wayland/protocols/`), into a `wl_shm` buffer, each step given a second and a half. `CaptureScreenArea` is the compositor's copy of the monitor through `wlr-screencopy-unstable-v1` where it offers that, with the pointer where asked, and the screenshot portal elsewhere, which has no pointer. |
| Windows | `win32` (`OS/MSWindows/UltraCanvasWindowsDesktopShell.cpp` and `UltraCanvasWindowsTrayHost.cpp`), with Explorer running beside UltraDesktop or with UltraDesktop as the shell: the window list from `EnumWindows`, filtered as Explorer's taskbar filters (visible; `WS_EX_APPWINDOW`, or unowned and no tool window), cloaked windows on the current desktop left out, the shell's own windows listed with `skipTaskbar`; titles through `InternalGetWindowText`, which sends nothing, so a hung program cannot block the list; actions asynchronous (`ShowWindowAsync`, a posted `SC_CLOSE`), and activation through `SetForegroundWindow`; virtual desktops as described above; the screenshot through `BitBlt` of the whole virtual screen into a 32-bit DIB, already the BGRx layout; the pointer in a `CaptureScreenArea` drawn into it with `GetCursorInfo` and `DrawIconEx`; the edges as appbars or the work area; the devices from the consent store, Core Audio, the power status and the keyboard layout; the monitor through WinEvent hooks and a registry notification, pumping its own thread's messages in `MsgWaitForMultipleObjectsEx`; a global shortcut through `RegisterHotKey`, an exclusive one (`StartExclusive`) and the Win key's tap through a `WH_KEYBOARD_LL` hook; the monitors from `EnumDisplayMonitors`; the application list from the Start menu and the shell's *Applications* folder, Store applications started through `IApplicationActivationManager`; the switch at sign-in through the `Run` key or the account's shell setting and UltraCanvasShellGuard; the notification area as a `Shell_TrayWnd` of its own, reading the `WM_COPYDATA` `Shell_NotifyIcon` sends — `NOTIFYICONDATAW` in its 32-bit layout behind a two-word header, the layout every replacement shell reads; the end of the session through `ExitWindowsEx`. Executable, shortcut and tray icons are extracted into PNG files in the disk cache's `desktop-icons` folder (`%LOCALAPPDATA%\UltraCanvas`) and swept by its rule. |
| macOS, Android, WebAssembly | `null` (on Android in desktop mode the embedded host below answers the windows, the screen and the applications): `IsAvailable()` false, every window and desktop query empty (the screens and the pointer too, except on macOS, below), `CaptureScreen`, `CaptureScreenImage` (except on macOS, below), `UltraCanvasGlobalShortcut::Start`, `UltraCanvasTrayHost::Start`, `EndSession`, `LockSession` and the loudspeaker's, the microphones' and the cameras' calls fail with a reason (`ReadAudioOutput` answers `available` false); the application list, launcher and notices still work. |
| macOS: the applications | `OS/MacOS/UltraCanvasMacOSApplications.mm` (`ULTRACANVAS_DESKTOPSHELL_NATIVE_APPLICATIONS`): the application list from the bundles and their `Info.plist`, icons drawn from `NSWorkspace iconForFile:` into PNG files in the disk cache's `desktop-icons` folder (`~/Library/Caches/UltraCanvas`, swept by its rule), launch through `NSWorkspace`; on any thread. The rest of the backend is the `null` one above. |
| macOS: the screen capture | `OS/MacOS/UltraCanvasMacOSScreenCapture.mm` (`ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE`): `CaptureScreen`, `CaptureScreenImage` and `CaptureScreenArea` through ScreenCaptureKit's `SCScreenshotManager` (macOS 14; `CGDisplayCreateImage` is obsolete from the macOS 15 SDK on). One display, whole, at its own pixels (a Retina display at twice its points), without the pointer unless `CaptureScreenArea` is asked for it (ScreenCaptureKit's `showsCursor`): for `CaptureScreen` and `CaptureScreenImage` the display the mouse pointer is on (`CGGetDisplaysWithPoint`; the main one, with the menu bar, where that cannot be told), for `CaptureScreenArea` the display the rectangle lies on. The picture's `x`, `y` are the display's place in points times its backing scale (0,0 for the main display) and `scale` is that scale. A display at a time, as the system's own selection takes it: every display has pixels of its own, and with *Displays have separate Spaces* a window - the picker's - cannot span two. macOS asks the person once for *Screen & System Audio Recording* (Privacy & Security): until it is allowed the capture fails with that reason, the first try opens the system's request, and the program needs starting again once it is granted. The call waits for ScreenCaptureKit (ten seconds at most), so it may be made from the UI thread. A recording asks `CaptureScreenArea` for one rectangle many times a second: the second such call within a second opens an `SCStream` of that rectangle alone (the display with a source rectangle, B G R A in sRGB, at most thirty frames a second, with the pointer where `withPointer` asks for it), and the calls after it return the stream's newest frame without waiting - a copy of the area's rows instead of a screenshot of the whole display converted and cropped. While the screen does not change the stream sends no new picture and the newest one stays the answer. A single call, the calls until the stream's first frame, and every call after a stream that could not be opened or delivered another size than asked for (not tried again for thirty seconds) take the screenshot as before. The stream closes itself two seconds after the last call, and when another rectangle is asked for. Its frames are CoreMedia sample buffers of CoreVideo pixel buffers, so the library links both frameworks beside ScreenCaptureKit. |
| macOS: the displays and the pointer | `OS/MacOS/UltraCanvasMacOSScreens.cpp` (`ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS`): `GetScreenSize`, `ListScreens` and `GetPointerPosition` through Quartz Display Services (`CGGetActiveDisplayList`, `CGDisplayBounds`, `CGMainDisplayID`) and `CGEventGetLocation`, in points of the global display space, y down from the main display's top-left corner - the units `UltraCanvasMacOSWindow` places a window in; each display's `scale` is its backing scale, the current mode's pixels across over its points across. On any thread; no permission is asked. |

The split is `ULTRACANVAS_DESKTOPSHELL_NATIVE`, decided in
`UltraCanvasDesktopShellBackend.h` by platform macro; the core file emits the
fallback when it is absent.

### Inside one program

Where there is no native backend, the fallback can still answer: a window
manager running inside the program installs itself as the
`DesktopShellBackend::EmbeddedHost` (`SetEmbeddedHost`, in the internal
`UltraCanvasDesktopShellBackend.h`), and the fallback forwards the window
list, `GetActiveWindow`, `ActivateWindow`, `MinimizeWindow`, `CloseWindow`,
`GetWindowBounds`, `MoveWindow`, `GetScreenSize`, `ListScreens`,
`ReserveScreenEdges`, the application list and `LaunchApplication` of a
`hosted:` entry to it. Its `NotifyEmbeddedChange()` wakes the shell monitor,
so a taskbar follows windows opening, closing and taking the focus as it does
on X11. `BackendName()` is the host's name then, and `IsAvailable()` true.

The Android backend's desktop mode is that host (`UltraCanvasAndroidDesktop`,
on [UltraCanvasEmbeddedWindowManager](UltraCanvasEmbeddedWindowManager.md)):
its windows are the window manager's, the one screen is the desktop's output
(an external display, else the phone's), and the applications are the ones
the program carries ([UltraCanvasHostedApps](UltraCanvasHostedApps.md)) - so
UltraDesktop runs there unchanged, as MobilePC shows it on a TV. The screen
capture, the virtual desktops, the devices, the session's end and the
loudspeaker stay the `null` backend's.

## See also

- [UltraDesktop](../UltraDesktop/README.md) — the desktop built on this.
- [UltraCanvasClipboardHistory](UltraCanvasClipboardHistory.md) — the
  clipboard history the desktop's `Super+V` panel shows.
- [UltraCanvasWaveSeparator](UltraCanvasWaveSeparator.md) and the
  [toolbar's item badges and reordering](UltraCanvasToolbarExamples.md) — the
  elements the desktop's bars are made of.
- `WindowType::Desktop` in `UltraCanvasWindow.h` — the screen-sized window at
  the bottom of the stack a desktop draws into (on Windows an undecorated tool
  window the size of the primary monitor, held at the bottom, on every
  virtual desktop and out of the taskbar and Alt+Tab); `WindowType::Notification`
  the toast above everything that never takes the focus, which
  [UltraCanvasNotificationToast](UltraCanvasNotificationToast.md) draws
  notifications in; `WindowType::Tooltip` the window
  [UltraCanvasTooltipManager](UltraCanvasTooltipManager.md#its-own-window)
  shows every tooltip in, so the tooltips of the bars in the desktop window
  are not covered by the windows above it; and `WindowType::Popup` the window
  every popup - the bars' menus among them - is shown in, for the same reason
  (`UltraCanvasWindowBase::SetPopupsInOwnWindows`). A part of the desktop that
  has to be above the programs' windows for good - a dock - is such a popup
  with `PopupElementSettings::standing`: nothing closes it but its owner, menus
  open above it, and the window manager is told it is a dock. What of its window
  takes the pointer is set with `SetPopupInputRegion`; the rest lets a click
  through to the window behind.

  ```cpp
  PopupElementSettings settings;
  settings.standing = true;
  desktopWindow->OpenPopup(Point2Di(0, height - dockHeight), *dock, settings);
  desktopWindow->SetPopupInputRegion(*dock, {Rect2Di(left, 30, width, 44)});   // the element's own coordinates
  ```
