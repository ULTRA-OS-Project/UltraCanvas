// OS/MSWindows/UltraCanvasWindowsApplication.h
// Windows platform implementation for UltraCanvas Framework
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_WINDOWS_APPLICATION_H
#define ULTRACANVAS_WINDOWS_APPLICATION_H

// ===== CORE INCLUDES =====
#include "../../include/UltraCanvasApplication.h"
#include "../../include/UltraCanvasCommonTypes.h"
#include "../../include/UltraCanvasEvent.h"
#include "../../include/UltraCanvasWindow.h"
#include "../../include/UltraCanvasImageCursorCache.h"

// ===== WINDOWS PLATFORM INCLUDES =====
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>  // GET_X_LPARAM, GET_Y_LPARAM macros
#include <imm.h>       // Input Method Editor support

// Undefine Windows macros that conflict with our method names
#ifdef DrawText
#undef DrawText
#endif
#ifdef CreateWindow
#undef CreateWindow
#endif
#ifdef CreateDialog
#undef CreateDialog
#endif
#ifdef RGB
#undef RGB
#endif
#ifdef CopyMemory
#undef CopyMemory
#endif
#ifdef Rect
#undef Rect
#endif

// winuser.h maps these onto IsZoomed/IsIconic; they collide with the
// UltraCanvasWindowBase state queries of the same names.
#ifdef IsMaximized
#undef IsMaximized
#endif
#ifdef IsMinimized
#undef IsMinimized
#endif

// ===== STANDARD INCLUDES =====
#include <memory>
#include <vector>
#include <unordered_map>
#include <functional>
#include <chrono>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <string>

namespace UltraCanvas {

    // Forward declarations
    class UltraCanvasWindowsWindow;
    class UCPixmapCairo;

    struct MouseClickInfo {
        HWND window = nullptr;
        DWORD lastClickTime = 0;
        int lastClickX = 0;
        int lastClickY = 0;
        UINT lastButton = 0;
        DWORD doubleClickTime = 250;  // milliseconds
        int doubleClickDistance = 5;   // pixels
    };

// ===== WINDOWS APPLICATION CLASS =====
    class UltraCanvasWindowsApplication : public UltraCanvasApplicationBase {
    private:
        static UltraCanvasWindowsApplication* instance;

        // ===== WIN32 RESOURCES =====
        HINSTANCE hInstance;
        ATOM windowClassAtom;

        // ===== CURSOR CACHE =====
        // System cursors (they follow the screen's scaling by themselves).
        std::unordered_map<UCMouseCursor, HCURSOR> cursors;
        // Cursors drawn from a picture: one per screen scaling, so a window
        // moved to a screen with other scaling gets one of its own size.
        UCImageCursorCache<HCURSOR> imageCursors{
                [this](const std::string& file, int hotspotX, int hotspotY, float scale) {
                    return LoadCursorFromImageFile(file.c_str(), hotspotX, hotspotY, scale);
                },
                [](HCURSOR cursor) { DestroyCursor(cursor); }};

        // Wakeup mechanism for cross-thread signaling
        HANDLE wakeupEvent = nullptr;

        // ===== END OF THE SESSION =====
        // Every window is told of it; the application answers once.
        bool sessionEndAnswered = false;

        // ===== DOUBLE-CLICK TRACKING =====
        MouseClickInfo mouseClickInfo;

        // ===== UTF-16 SURROGATE STATE (for WM_CHAR) =====
        wchar_t highSurrogate = 0;

        // ===== WINDOW CLASS NAME =====
        std::wstring mainWindowClassName;
        std::unordered_map<std::string, std::wstring> customWindowClasses;

        // ===== EMBEDDED ICON =====
        HICON embeddedIconBig = nullptr;
        HICON embeddedIconSmall = nullptr;

    public:
        // ===== CONSTRUCTOR & DESTRUCTOR =====
        UltraCanvasWindowsApplication();
        ~UltraCanvasWindowsApplication() override;

        static UltraCanvasWindowsApplication* GetInstance() {
            return instance;
        }

        // ===== WINDOWS-SPECIFIC METHODS =====
        HINSTANCE GetHInstance() const { return hInstance; }
        ATOM GetWindowClassAtom() const { return windowClassAtom; }
        const wchar_t* GetWindowClassName() const { return mainWindowClassName.c_str(); }
        const wchar_t* GetWindowClassName(const std::string& suffix) const;

        /// Register a custom window class with suffix (e.g., "Dialog" -> "UltraCanvas_<app>_Dialog")
        std::wstring RegisterCustomWindowClass(const std::string& suffix);

        void ProcessWindowMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        /**
         * Set the maximum time interval (in milliseconds) between clicks
         * to be considered a double-click
         */
        void SetDoubleClickTime(unsigned int milliseconds) {
            mouseClickInfo.doubleClickTime = milliseconds;
        }

        /**
         * Set the maximum distance (in pixels) the mouse can move between
         * clicks to be considered a double-click
         */
        void SetDoubleClickDistance(int pixels) {
            mouseClickInfo.doubleClickDistance = pixels;
        }

        bool SelectMouseCursorNative(UltraCanvasWindowBase* win, UCMouseCursor cur) override;
        bool SelectMouseCursorNative(UltraCanvasWindowBase* win, UCMouseCursor cur,
                                     const char* filename, int hotspotX, int hotspotY) override;

        // ===== UTF-8 CONVERSION UTILITIES =====
        static std::wstring Utf8ToUtf16(const std::string& utf8);
        static std::string Utf16ToUtf8(const std::wstring& utf16);

        // ===== ICONS AND CURSORS FROM PIXELS =====
        // An icon (cursor = false) or a cursor with its hotspot in pixels,
        // from a cairo pixmap: 32-bit colour with straight alpha, which is
        // what Windows expects (cairo's is premultiplied). The window icon and
        // the image cursors both come from here. nullptr on failure; the
        // caller owns the handle (DestroyIcon / DestroyCursor).
        static HICON IconFromPixmap(UCPixmapCairo& pixmap, bool cursor,
                                    int hotspotX, int hotspotY);

    protected:
        // ===== INHERITED FROM BASE APPLICATION =====
        bool InitializeNative() override;
        void ShutdownNative() override;
        // Arms the exit watchdog (UltraCanvasWindowsDiagnostics.h).
        void RunAfterMainLoop() override;
        void CaptureMouseNative() override;
        void ReleaseMouseNative() override;
        void CollectAndProcessNativeEvents() override;
        void WakeUpEventLoop() override;
        void InitializeWakeUp() override;
        void ShutdownWakeUp() override;
        FontStyle DetectSystemFontStyleNative() override;
        FontStyle DetectMonospacedFontStyleNative() override;
        // The registry, the metrics and DWM (UltraCanvasWindowsHostAppearance.cpp).
        HostAppearance DetectHostAppearanceNative() override;
        void LoadBundledFontsNative() override;
        bool RegisterFontFileNative(const std::string& fontFilePath) override;

    private:
        // ===== INTERNAL INITIALIZATION =====
        bool RegisterWindowClass();
        void UnregisterWindowClass();

        // ===== WNDPROC =====
        static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        // WM_ENDSESSION: runs onApplicationExitRequest before Windows ends the
        // process. `closeOnly`: an installer wants the program closed, the
        // session goes on (ENDSESSION_CLOSEAPP).
        void AnswerSessionEnd(bool closeOnly);

        // ===== EVENT CONVERSION =====
        UCKeys ConvertVKToUCKey(WPARAM vk);
        UCMouseButton ConvertWin32ButtonToUCButton(UINT msg, WPARAM wParam);

        // ===== CURSOR LOADING =====
        // .cur / .ani / .ico through Win32; any other image the framework can
        // read (PNG, SVG, ...) is decoded with UCImage and drawn at `scale`
        // (the window's DPI scale), hotspot scaled with it.
        HCURSOR LoadCursorFromImageFile(const char* filename, int hotspotX, int hotspotY,
                                        float scale = 1.0f);

        // ===== HOST FD-WATCHES =====
        // Non-blocking Winsock select() over the fds registered via AddFdWatch(), firing the
        // ready ones. Lets a host embedding UltraCanvas (e.g. Ladybird's IPC to WebContent)
        // have its sockets serviced by this loop. Returns true if any watches are registered.
        bool PollAndServiceFdWatches();
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_WINDOWS_APPLICATION_H
