// include/UltraCanvasDesktopShellBackend.h
// Internal contract between UltraCanvasDesktopShell and its per-platform
// backend. Applications include UltraCanvasDesktopShell.h instead; this
// header exists so OS/<Platform>/UltraCanvas*DesktopShell.cpp and the shared
// core agree on one set of entry points.
// Version: 1.19.0 - CaptureScreenArea's withPointer, CanCapturePointer, DrawPointerImage; the
//                  microphones' and the cameras' switches
// Version: 1.18.0 - AudioOutputHints, DescribeAudioOutput: a headset or a loudspeaker, by Bluetooth or not
// Version: 1.17.0 - MonitorSizeFromEdid, SetMonitorSize
// Version: 1.16.0 - MonitorModelFromEdid, MonitorModelFromMakeAndModel, IsBuiltInConnection
// Version: 1.15.0 - ULTRACANVAS_LAUNCHER_COUNTS_NATIVE (UltraCanvasLauncherCounts on Linux/BSD)
// Version: 1.14.0 - macOS: GetScreenSize, ListScreens and GetPointerPosition native
//                  (ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS)
// Version: 1.14.0 - SystemDesktopSwitchUnavailableReason(how)
// Version: 1.13.0 - GetPointerPosition
// Version: 1.12.0 - EmbeddedHost: an in-program window manager answers where
//                  no native backend does (Android's desktop mode)
// Version: 1.11.0 - macOS: the screen's capture native
//                  (ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE)
// Version: 1.10.0 - CanOpenDisplaySettings, OpenDisplaySettings
// Version: 1.9.0 - CaptureWindowImage
// Version: 1.8.0 - macOS: ListNativeApplications and LaunchShortcut native
//                  (ULTRACANVAS_DESKTOPSHELL_NATIVE_APPLICATIONS)
// Version: 1.7.0 - GetWindowBounds, MoveWindowTo, KillProcess
// Version: 1.6.0 - LockSession; the loudspeaker's volume; TrayHostMenuActivate
// Version: 1.5.0 - LaunchPackagedApplication (Microsoft Store applications),
//                  ListScreens
// Version: 1.4.0 - DesktopReplacement::Instead, the tray host, EndSession
// Version: 1.3.0 - the Windows backend; ListNativeApplications;
//                  in place of the system's desktop
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASDESKTOPSHELLBACKEND_H
#define ULTRACANVASDESKTOPSHELLBACKEND_H

#include "UltraCanvasDesktopShell.h"

// A platform has a native backend when one of the OS/<Platform> files is
// compiled into the build. Everything else links the fallback in
// core/UltraCanvasDesktopShell.cpp, which answers empty and says so.
#if (defined(__linux__) && !defined(__ANDROID__)) || defined(__FreeBSD__) || \
    defined(__OpenBSD__) || defined(__NetBSD__) || defined(_WIN32)
    #define ULTRACANVAS_DESKTOPSHELL_NATIVE 1
#endif
// The numbers programs put on their icons (UltraCanvasLauncherCounts):
// heard on the session bus in OS/Linux/UltraCanvasLinuxLauncherEntry.cpp,
// the fallback in core/UltraCanvasDesktopShell.cpp elsewhere.
#if (defined(__linux__) && !defined(__ANDROID__)) || defined(__FreeBSD__) || \
    defined(__OpenBSD__) || defined(__NetBSD__)
    #define ULTRACANVAS_LAUNCHER_COUNTS_NATIVE 1
#endif
// macOS has no window-list backend, but its applications are listed and
// started natively (OS/MacOS/UltraCanvasMacOSApplications.mm):
// ListNativeApplications and LaunchShortcut come from there, every other
// entry point from the fallback.
#if defined(__APPLE__) && !defined(ULTRACANVAS_DESKTOPSHELL_NATIVE)
    #include <TargetConditionals.h>
    #if TARGET_OS_OSX
        #define ULTRACANVAS_DESKTOPSHELL_NATIVE_APPLICATIONS 1
        // ...and its screen is captured natively (ScreenCaptureKit, macOS
        // 14+): CaptureScreen, CaptureScreenImage and CaptureScreenArea come
        // from
        // OS/MacOS/UltraCanvasMacOSScreenCapture.mm
        #define ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE 1
        // ...and its displays and the mouse pointer are asked natively
        // (Quartz Display Services): GetScreenSize, ListScreens and
        // GetPointerPosition come from
        // OS/MacOS/UltraCanvasMacOSScreens.cpp
        #define ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS 1
    #endif
#endif

namespace UltraCanvas {
namespace DesktopShellBackend {

    // Where there is no native backend, a window manager running inside the
    // program (UltraCanvasEmbeddedWindowManager, through the Android desktop
    // mode) can answer the window, screen and application calls instead:
    // the fallback forwards them to the host installed here. Every call
    // comes on the UI thread, except none - the shell monitor's thread only
    // waits for NotifyEmbeddedChange.
    class EmbeddedHost {
    public:
        virtual ~EmbeddedHost() = default;
        virtual std::string Name() = 0;
        virtual std::vector<DesktopWindowInfo> ListWindows() = 0;
        virtual uint64_t GetActiveWindow() = 0;
        virtual bool ActivateWindow(uint64_t id) = 0;
        virtual bool MinimizeWindow(uint64_t id) = 0;
        virtual bool CloseWindow(uint64_t id) = 0;
        virtual bool GetWindowBounds(uint64_t id, int& x, int& y, int& width, int& height) = 0;
        virtual bool MoveWindowTo(uint64_t id, int x, int y) = 0;
        virtual bool GetScreenSize(int& width, int& height) = 0;
        virtual std::vector<DesktopScreenInfo> ListScreens() = 0;
        virtual bool ReserveScreenEdges(uint64_t id, int left, int right, int top, int bottom) = 0;
        virtual bool ListApplications(int iconSize, std::vector<UCDesktopEntry>& out) = 0;
        virtual bool LaunchShortcut(const std::string& shortcutPath, std::string& error) = 0;
    };
    // Null removes it. The host outlives every call that may reach it.
    void SetEmbeddedHost(EmbeddedHost* host);
    EmbeddedHost* GetEmbeddedHost();
    // The windows changed: a window opened or closed, the active one or a
    // title changed. Wakes the shell monitors (UltraCanvasDesktopShellMonitor).
    void NotifyEmbeddedChange();

    std::string BackendName();
    bool        IsAvailable();

    // Windows and virtual desktops. Every call is best-effort and returns
    // false, empty or -1 when the window system cannot answer.
    std::vector<DesktopWindowInfo> ListWindows();
    uint64_t GetActiveWindow();
    bool ActivateWindow(uint64_t id);
    bool MinimizeWindow(uint64_t id);
    bool CloseWindow(uint64_t id);
    // The window's outer rectangle in screen pixels (the same pixels as
    // ListScreens); a minimized window's place when restored where the
    // platform keeps it. False when the window is gone.
    bool GetWindowBounds(uint64_t id, int& x, int& y, int& width, int& height);
    // Move the window's top-left corner there, its size kept.
    bool MoveWindowTo(uint64_t id, int x, int y);
    // End the process at once (Linux: SIGTERM, then SIGKILL after two
    // seconds; Windows: TerminateProcess). Refuses this process itself.
    bool KillProcess(int processId, std::string& error);
    int  GetVirtualDesktopCount();
    int  GetCurrentVirtualDesktop();
    bool SetCurrentVirtualDesktop(int index);
    bool SetVirtualDesktopCount(int count);
    bool MoveWindowToVirtualDesktop(uint64_t id, int index);

    // The screen.
    bool GetScreenSize(int& width, int& height);
    // Every monitor, any order; empty when the platform tells none apart.
    std::vector<DesktopScreenInfo> ListScreens();
    // For ListScreens' DesktopScreenInfo::model and builtIn, the parts no
    // platform has to itself (core/UltraCanvasDesktopShell.cpp).
    // The name in a monitor's EDID - the display descriptor 0xFC of its base
    // block, "DELL U2720Q"; empty when there is none, or `edid` is none.
    std::string MonitorModelFromEdid(const unsigned char* edid, size_t size);
    // How large the picture is, in millimetres, by the same block; false when
    // the monitor gives no size (a projector), or `edid` is none.
    bool MonitorSizeFromEdid(const unsigned char* edid, size_t size, int& widthMillimetres, int& heightMillimetres);
    // Give `screen` that size - every backend's one way to: turned as the
    // screen's rectangle is, and left at 0 where it is no size a monitor has
    // (nothing, or an aspect ratio sent in its place). `inventedDpi` is the
    // resolution the platform makes a size up from when the monitor gave
    // none - 72 on macOS, 96 on an X server; a size that is exactly that is
    // not taken either. 0 where the size is the monitor's own for certain.
    void SetMonitorSize(DesktopScreenInfo& screen, int widthMillimetres, int heightMillimetres, double inventedDpi = 0);
    // The model from the two texts a Wayland compositor gives: the model, or
    // the make where the model is only a number ("0x40F5"); empty when it
    // knows neither ("Unknown").
    std::string MonitorModelFromMakeAndModel(const std::string& make, const std::string& model);
    // Whether a connection's name ("eDP-1", "LVDS1", "DSI-1") is that of a
    // panel inside the computer. X11 and Wayland name them alike.
    bool IsBuiltInConnection(const std::string& connection);
    // Where the mouse pointer is, in the units of ListScreens; false (with
    // 0,0) where the platform does not say.
    bool GetPointerPosition(int& x, int& y);
    bool ReserveScreenEdges(uint64_t id, int left, int right, int top, int bottom);
    // UltraCanvasDesktopShell::KeepMinimizedWindowsHidden; false where there is nothing to do.
    bool KeepMinimizedWindowsHidden();
    bool CaptureScreen(const std::string& pngPath, std::string& error);
    bool CaptureScreenImage(DesktopScreenImage& out, std::string& error);
    // One rectangle of the screen, in the pixels of ListScreens, clipped to
    // the screen by the backend; false (with the reason) when nothing of it
    // is on the screen. `out.x` / `out.y` say what was captured. With
    // `withPointer` the mouse pointer is in the picture where
    // CanCapturePointer() says it can be.
    bool CaptureScreenArea(int x, int y, int width, int height, DesktopScreenImage& out, std::string& error,
                           bool withPointer);
    bool CanCapturePointer();
    // The pointer's own picture over a captured one: `width` x `height`
    // pixels of premultiplied 0xAARRGGBB, `stride` pixels from row to row,
    // its top-left corner at `x`, `y` on the screen (the units of
    // DesktopScreenImage::x). Clipped to the image.
    void DrawPointerImage(DesktopScreenImage& image, int x, int y, int width, int height, const uint32_t* pixels,
                          int stride);
    // One window at its own size (the core scales it down); false (with the
    // reason) for a minimized or vanished window.
    bool CaptureWindowImage(uint64_t id, DesktopScreenImage& out, std::string& error);
    // A compositor-drawn live picture of `sourceId` in `destinationId`
    // (UltraCanvasDesktopShell::ShowWindowThumbnail); 0 where there is none.
    uint64_t ShowWindowThumbnail(uint64_t destinationId, uint64_t sourceId, int x, int y, int width, int height);
    void HideWindowThumbnail(uint64_t thumbnail);

    // The installed applications, where the platform keeps them somewhere
    // other than freedesktop desktop entries: the Start menu's shortcuts on
    // Windows, the application bundles on macOS. False where desktop entries are the answer, and the core then
    // reads them itself; true with `out` filled (unsorted) otherwise.
    bool ListNativeApplications(int iconSize, std::vector<UCDesktopEntry>& out);
    // Open one of those applications' shortcuts the way the platform's own
    // desktop would (Windows: the .lnk through the shell; macOS: the bundle
    // through NSWorkspace). Only called for an entry with shortcutPath set.
    bool LaunchShortcut(const std::string& shortcutPath, std::string& error);
    // Start a Microsoft Store application by its AppUserModelID (an entry
    // with appUserModelId set). False with the reason where there are none.
    bool LaunchPackagedApplication(const std::string& appUserModelId, std::string& error);
#ifdef _WIN32
    // The icon the Start menu shows for an AppUserModelID - a Store
    // application's tile, a desktop program's shortcut icon - as a cached
    // PNG file; "" when the shell lists no application under it.
    std::string AppUserModelIdIconFile(const std::string& appUserModelId, int size);
    // From an MSIX package: start `program` (a full path), with `arguments`,
    // as the application the package manifest declares for it, so it runs
    // under its own AppUserModelID - its toasts headed with its own name and
    // a click on one reaching its own activator. False, having started
    // nothing, outside a package, for a program the manifest makes no
    // application of, or when Windows refuses: the caller starts it as a
    // plain process then.
    bool LaunchPackageProgram(const std::string& program, const std::vector<std::string>& arguments);
#endif

    // In place of the system's desktop (UltraCanvasDesktopShell.h). The core
    // has checked that `program` is an existing absolute path, and that `how`
    // is not Off.
    bool CanReplaceSystemDesktop(DesktopReplacement how);
    DesktopReplacement GetSystemDesktopReplacement();
    bool ReplaceSystemDesktop(const std::string& program, const std::vector<std::string>& arguments,
                              DesktopReplacement how, std::string& error);
    bool RestoreSystemDesktop(std::string& error);
    bool IsSystemDesktopRunning();
    // Why a platform that has the switch cannot make it this way (`how`,
    // Beside or Instead) - from this copy of the program, or on this version
    // of the system - in a sentence for the user; "" when it can, or when
    // the platform has no such switch at all.
    std::string SystemDesktopSwitchUnavailableReason(DesktopReplacement how);

    // The end of the session, and the lock.
    bool CanEndSession();
    bool EndSession(SessionEnd how, std::string& error);
    bool CanLockSession();
    bool LockSession(std::string& error);

    // The system's own display settings, started and not waited for.
    bool CanOpenDisplaySettings();
    bool OpenDisplaySettings(std::string& error);

    // The default output's volume: `available` false with `error` set when
    // no sound server answers.
    DesktopAudioOutput ReadAudioOutput();
    // What a system says about an output besides its name, in the words of
    // the freedesktop sound servers; the Windows backend puts its own answers
    // into the same ones. Empty where it says nothing.
    struct AudioOutputHints {
        std::string formFactor;   // "headset", "headphone", "speaker", "internal" ...
        std::string port;         // the active port: "analog-output-headphones", "headset-output"
        std::string bus;          // "bluetooth", "usb", "pci"
        std::string api;          // "bluez", "bluez5", "alsa"
        std::string id;           // the server's own name: "bluez_output.AA_BB..."
    };
    // Sets `headphones` and `bluetooth` from them and from the output's name
    // (`out.device`). The port is asked first - a laptop's jack is the same
    // output as its loudspeaker, on another port - then the form factor, and
    // the name where neither says headphones.
    void DescribeAudioOutput(DesktopAudioOutput& out, const AudioOutputHints& hints);
    bool SetAudioOutputVolume(int percent, std::string& error);
    bool SetAudioOutputMuted(bool muted, std::string& error);

    // Every microphone together, and every camera (DesktopAudioInput,
    // DesktopCameras).
    DesktopAudioInput ReadAudioInput();
    bool SetAudioInputsMuted(bool muted, std::string& error);
    DesktopCameras ReadCameras();
    bool SetCamerasOff(bool off, std::string& error);

    // The parts of the device activity only the platform can read: audio
    // and video capture in use, playback running, the battery, the keyboard
    // layout. The core fills the network, USB and Bluetooth fields from
    // UltraCanvasHardwareInfo before calling this.
    void ReadDeviceActivity(DesktopDeviceActivity& activity);

    // The monitor: `Wait` blocks until something changed or `Wake` was
    // called, returning true for a change; the core runs it on its thread.
    struct MonitorState;
    MonitorState* MonitorOpen();               // nullptr when the platform cannot notify
    bool MonitorWait(MonitorState* state);     // false = woken to stop, or the connection is gone
    void MonitorWake(MonitorState* state);
    void MonitorClose(MonitorState* state);

    // A global shortcut: `ShortcutWait` blocks until the combination is
    // pressed (true) or `ShortcutWake` was called (false). `exclusive`: the
    // key reaches nothing else, even a combination the system keeps for
    // itself (Windows: a low-level keyboard hook that swallows it; an X11
    // grab is exclusive already).
    struct ShortcutState;
    ShortcutState* ShortcutOpen(const std::string& accelerator, std::string& error,
                                bool exclusive = false);   // nullptr + error
    bool ShortcutWait(ShortcutState* state);
    void ShortcutWake(ShortcutState* state);
    void ShortcutClose(ShortcutState* state);

    // The notification area. `TrayHostOpen` checks there is one to host
    // (nullptr + error otherwise); the core's thread then calls
    // `TrayHostAttach` once - the window the programs talk to is that
    // thread's - and `TrayHostWait` until it returns false. Wait answers
    // true when the icons changed, false when `TrayHostWake` was called (it
    // has taken the window down by then). Icons and clicks from any thread.
    struct TrayHostState;
    TrayHostState* TrayHostOpen(std::string& error);
    bool TrayHostAttach(TrayHostState* state, std::string& error);
    bool TrayHostWait(TrayHostState* state);
    void TrayHostWake(TrayHostState* state);
    void TrayHostClose(TrayHostState* state);
    std::vector<DesktopTrayIcon> TrayHostIcons(TrayHostState* state);
    bool TrayHostClick(TrayHostState* state, const std::string& id, TrayClick button);
    // The choice from DesktopTrayIcon::menu; false where the icons carry no
    // menu (Windows) or the entry is gone.
    bool TrayHostMenuActivate(TrayHostState* state, const std::string& id, int32_t itemId);

} // namespace DesktopShellBackend
} // namespace UltraCanvas

#endif // ULTRACANVASDESKTOPSHELLBACKEND_H
