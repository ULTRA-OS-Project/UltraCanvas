// OS/Android/UltraCanvasAndroidWindow.h
// Android window: a Cairo image surface presented onto the activity's
// ANativeWindow (lock → row copy → unlockAndPost), following the Windows
// backend's image-surface + blit model. The "window" always covers the whole
// surface; desktop window-management calls are accepted no-ops. An
// application with more than one window has a stack of them on that surface
// (UltraCanvasAndroidApplication::PhoneWindowRaised): the topmost visible one
// presents and takes the input, Show() and RaiseAndFocus() bring a window to
// the top, and closing or hiding it uncovers the one beneath.
// In desktop mode (UltraCanvasAndroidDesktop) a window is instead one of the
// embedded window manager's: an image surface of its own size, composited
// onto the desktop's output, which it moves, resizes, stacks and decorates.
// Version: 1.7.0 - the soft keyboard: laid out above it (HandleKeyboardHeightChanged)
// Version: 1.6.0 - phone mode: every window covers the surface, the top one of the stack presents
// Version: 1.5.0 - desktop mode: a window of the embedded window manager
// Version: 1.3.0 - a destructor, which releases the native half
// Version: 1.2.0 - an in-place rotation resizes: the window's own size is re-read
// Version: 1.1.0 - the surface is the window's real pixel size at any density
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#pragma once

#ifndef ULTRACANVAS_ANDROID_WINDOW_H
#define ULTRACANVAS_ANDROID_WINDOW_H

// ===== CORE INCLUDES =====
#include "UltraCanvasRenderContext.h"

#include <cairo/cairo.h>
#include <pango/pangocairo.h>

struct ANativeWindow;   // <android/native_window.h>

namespace UltraCanvas {

    class UltraCanvasAndroidApplication;

    // ===== ANDROID WINDOW CLASS =====
    class UltraCanvasAndroidWindow : public UltraCanvasWindowBase {
    protected:
        // Borrowed from android_app; owned by the activity. Null between
        // APP_CMD_TERM_WINDOW and the next APP_CMD_INIT_WINDOW.
        ANativeWindow* nativeWindow = nullptr;
        // The window's size in pixels as the system gave it, read before
        // ANativeWindow_setBuffersGeometry (after which the window reports
        // the buffer's size instead). The surface is built at this size,
        // not at the logical size scaled back up: at a density such as
        // 420 dpi (scale 2.625) that round trip loses a pixel - 1080 -> 411
        // -> 1079 - and the compositor then stretches every frame by it.
        int systemPhysW = 0;
        int systemPhysH = 0;
        // The surface size of the last frame logged to logcat: the first
        // frame, and then each frame at a new size (a rotation), for the
        // emulator smoke test (scripts/android-emulator-smoke.sh).
        int loggedFrameW = 0;
        int loggedFrameH = 0;

        bool CreateNative() override;
        void DestroyNative() override;
        void DoResizeNative() override;
        bool RecreateNativeSurface() override;
        float QueryNativeDeviceScale() const override;

    public:
        UltraCanvasAndroidWindow();
        // A window destroyed without Close() first - the application's
        // DestroyWindows() at shutdown, or simply the last shared_ptr going
        // away - used to skip the native teardown entirely:
        // ~UltraCanvasWindowBase cannot call a virtual override, so nothing
        // released the OS window, its drawing surface or its input context.
        // Idempotent; a window already closed has nothing left to free.
        ~UltraCanvasAndroidWindow() override;

        // ===== INHERITED FROM BASE WINDOW =====
        void Show() override;
        void Hide() override;
        void RaiseAndFocus() override;
        void SetWindowTitle(const std::string& title) override;
        void SetWindowIcon(const std::string& iconPath) override;
        void SetWindowPosition(int x, int y) override;
        void SetWindowSize(int width, int height) override;
        void Minimize() override;
        void Maximize() override;
        void Restore() override;
        void SetFullscreen(bool fullscreen) override;
        void SetResizable(bool resizable) override;
        void GetScreenSize(int& width, int& height) const override;
        NativeWindowHandle GetNativeHandle() const override;
        void InvalidateWindowNative() override;

        // ===== SURFACE LIFECYCLE (driven by activity commands) =====
        // APP_CMD_INIT_WINDOW: adopt the (re)created ANativeWindow.
        void HandleNativeSurfaceCreated(ANativeWindow* window);
        // APP_CMD_TERM_WINDOW: the surface is going away; drop every
        // reference before returning to the system.
        void HandleNativeSurfaceDestroyed();
        // APP_CMD_WINDOW_RESIZED / APP_CMD_CONFIG_CHANGED.
        void HandleNativeSurfaceResized();
        // The soft keyboard came up, went down or changed its height
        // (UltraCanvasAndroidApplication::GetKeyboardHeightPx): the window is
        // laid out again in the part of the screen above it.
        void HandleKeyboardHeightChanged();
        // Hidden only because the surface went (backgrounded): shown again
        // when it comes back, and still the window the activity's focus is for.
        bool WaitsForSurface() const { return autoHiddenBySurfaceLoss; }

        // ===== DESKTOP MODE (UltraCanvasAndroidDesktop) =====
        // One of the desktop's windows rather than the phone's surface.
        bool IsDesktopClient() const { return desktopClient; }
        // The title bar of another of them (UltraCanvasEmbeddedWindowFrame).
        bool IsDesktopFrame() const { return desktopFrame; }
        // The window manager moved or resized it (logical px of the output).
        void DesktopGeometryChanged(const Rect2Di& rect);
        // The output's scale changed: its surface is rebuilt at the new one.
        void DesktopScaleChanged();
        // The window manager minimized, maximized or restored it.
        void SetDesktopState(WindowState state);
        // Physical px of the output, as SetWindowPosition takes them.
        void GetWindowPosition(int& x, int& y) const override;

    private:
        bool desktopClient = false;
        bool desktopFrame = false;
        bool CreateDesktopSurface();

        // Set when TERM_WINDOW hides the window (backgrounding), so the next
        // INIT_WINDOW knows to Show() it again. Stays false when the app hid
        // the window itself.
        bool autoHiddenBySurfaceLoss = false;

        bool CreateNativeCairoSurface();
        // The keyboard's height over this window in physical px (0 while it
        // is down, on the desktop, or when it would leave too little), the
        // height left above it, and the buffer geometry for a surface that
        // is shorter than the window while the keyboard is up.
        int KeyboardHeightPx() const;
        int VisiblePhysicalHeight() const;
        void SetBufferGeometryFor(int surfW, int surfH);
        void DestroyNativeCairoSurface();
        // Copy the image surface into the ANativeWindow buffer, converting
        // Cairo's native-endian xRGB words to the buffer's RGBX byte order.
        void PresentSurface();
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_ANDROID_WINDOW_H
