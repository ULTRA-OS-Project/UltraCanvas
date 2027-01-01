// OS/MSWindows/UltraCanvasWindowsWindow.h
// Windows platform window implementation for UltraCanvas Framework
// Version: 1.7.0 - a standing popup (a dock) is a layered window: soft edges (ShowsTransparency) and a
//                  pointer region of its own (SetNativeInputRegion)
// Version: 1.6.0 - RequestAttention (FlashWindowEx) and SetBadgeCount (the taskbar's overlay icon)
// Version: 1.5.0 - SetAlwaysOnTop: topmost or not, while the window lives
// Version: 1.4.0 - a destructor, which releases the native half
// Version: 1.3.0 - SetTransientParent: the parent becomes the owner window
// Version: 1.2.0 - SetNativeWindowShape
// Version: 1.1.0 - Per-Monitor HiDPI (deviceScale) support
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_WINDOWS_WINDOW_H
#define ULTRACANVAS_WINDOWS_WINDOW_H

// ===== CORE INCLUDES =====
// NOTE: Do NOT include UltraCanvasWindow.h here - it creates a circular dependency.
// UltraCanvasWindow.h includes this header after defining UltraCanvasWindowBase.
#include "../../libspecific/Cairo/RenderContextCairo.h"
#include "UltraCanvasWindowsDragDrop.h"

// ===== WINDOWS PLATFORM INCLUDES =====
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "UltraCanvasWindowsLayeredPixels.h"
#include <cairo/cairo.h>
#include <cairo/cairo-win32.h>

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

// ===== STANDARD INCLUDES =====
#include <memory>
#include <mutex>

namespace UltraCanvas {

    // Forward declarations
    class UltraCanvasWindowsApplication;

// ===== WINDOWS WINDOW CLASS =====
    class UltraCanvasWindowsWindow : public UltraCanvasWindowBase {
    protected:
        HWND hwnd;
        HDC hdc;
        HICON hIconBig = nullptr;
        int badgeCount_ = 0;            // the number on the taskbar button (SetBadgeCount)
        HICON hIconSmall = nullptr;

        UltraCanvasWindowsDropTarget* dropTarget;

        bool trackingMouseLeave;

        bool CreateNative() override;
        void DestroyNative() override;
        std::mutex cairoMutex;

        // Saved state for fullscreen toggle
        WINDOWPLACEMENT savedPlacement;
        LONG savedStyle;
        LONG savedExStyle;

    public:
        UltraCanvasWindowsWindow();
        // A window destroyed without Close() first - the application's
        // DestroyWindows() at shutdown, or simply the last shared_ptr going
        // away - used to skip the native teardown entirely:
        // ~UltraCanvasWindowBase cannot call a virtual override, so nothing
        // released the OS window, its drawing surface or its input context.
        // Idempotent; a window already closed has nothing left to free.
        ~UltraCanvasWindowsWindow() override;

        // ===== INHERITED FROM BASE WINDOW =====
        void Show() override;
        void Hide() override;
        void RaiseAndFocus() override;
        void SetAlwaysOnTop(bool onTop) override;
        void RequestAttention(bool on) override;
        void SetBadgeCount(int count) override;
        // The parent becomes the window's owner: Windows keeps an owned
        // window above its owner (and only above it), and hides it with
        // the owner when that is minimised.
        void SetTransientParent(UltraCanvasWindowBase* parent) override;
        void SetWindowTitle(const std::string& title) override;
        void SetWindowIcon(const std::string& iconPath) override;
        void SetWindowSize(int width, int height) override;
        void SetWindowPosition(int x, int y) override;
        void SetResizable(bool resizable) override;
        void Minimize() override;
        void Maximize() override;
        void Restore() override;
        void SetFullscreen(bool fullscreen) override;
        void InvalidateWindowNative() override;
        NativeWindowHandle GetNativeHandle() const override;
        void GetWindowPosition(int& x, int& y) const override;
        void GetContentScreenOrigin(int& x, int& y) const override;
        void SetNativeWindowShape(const std::vector<Rect2Di>& physicalRects) override;
        // A standing popup's window - a dock's, the hiding taskbar's - has an
        // alpha channel (WS_EX_LAYERED, UltraCanvasWindowsLayeredPixels.h);
        // every other popup is cut to an outline.
        bool ShowsTransparency() const override { return layered; }
        bool TakesInputRegion() const override { return layered; }
        void SetNativeInputRegion(const std::vector<Rect2Di>& physicalRects) override;

        void GetScreenSize(int& width, int& height) const override;
        void GetScreenBounds(int& x, int& y, int& width, int& height) const override;

        // ===== NATIVE FILE DRAG SOURCE =====
        // Hands `filePaths` to the shell (CF_HDROP) and runs the OLE drag until
        // the drop or Escape; `onFinished` reports what the target did.
        bool StartNativeFileDrag(const std::vector<std::string>& filePaths,
                                 std::function<void(bool accepted, bool moved)> onFinished = nullptr) override;
        // The Save dialog's file icon out of the window: runs the OLE drag
        // until the drop or Escape, then hands onFolder the folder the target
        // named (UltraCanvasWindowsSaveDataObject).
        bool StartNativeSaveDrag(const std::string& fileName,
                                 std::function<void(const std::string& folder)> onFolder) override;

        // ===== WINDOWS-SPECIFIC METHODS =====
        HWND GetHWND() const { return hwnd; }

        /// WndProc message handler called from StaticWndProc
        LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    private:
        // ===== INTERNAL SETUP =====
        bool CreateHWND();
        bool CreateNativeCairoSurface();
        void DestroyNativeCairoSurface();
        void BlitSurfaceToHDC(HDC targetDC);
        // Gives the surface to Windows with its transparency (`layered`).
        void ShowLayeredSurface();
        void SetWindowStyle();

        void HandleResizeEventWindows(int w, int h);

    protected:
        void DoResizeNative() override;
        // Query the monitor DPI as a scale (GetDpiForWindow()/96, with fallbacks).
        float QueryNativeDeviceScale() const override;
        // Rebuild the Cairo image surface at physical px + device scale.
        bool RecreateNativeSurface() override;

    private:
        // Adjust a client RECT to a full window RECT honoring per-monitor DPI
        // (AdjustWindowRectExForDpi when available, else AdjustWindowRectEx).
        void AdjustWindowRectForDpi(RECT* rect, DWORD style, DWORD exStyle) const;

        bool layered = false;
        WindowsLayeredPixels layeredPixels;
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_WINDOWS_WINDOW_H
