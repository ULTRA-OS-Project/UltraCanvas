// OS/Linux/UltraCanvasX11Window.h
// Linux platform implementation for UltraCanvas Framework
// Version: 1.10.0 - a standing popup is a dock to the window manager, transparent where a compositing
//                  manager runs; SetNativeInputRegion
// Version: 1.9.0 - the window's picture is a pixmap of its own, copied to the window (picture,
//                  CopyPictureToWindow), instead of the X server's backing store
// Version: 1.8.0 - SetBadgeCount: the number on the application's icon in the panel or dock
//                  (the Unity launcher API, UltraCanvasLinuxLauncherEntry.h)
// Version: 1.7.0 - RequestAttention (the urgency hint and _NET_WM_STATE_DEMANDS_ATTENTION)
// Version: 1.6.0 - GetWindowPosition is the frame's corner, GetContentScreenOrigin the content's;
//                  RefreshConfigPosition keeps config_.x / config_.y with the window
// Version: 1.5.1 - TellMoveWithResize: onWindowMove hears a move (ConfigureNotify)
// Version: 1.5.0 - SetAlwaysOnTop (_NET_WM_STATE_ABOVE while the window lives)
// Version: 1.4.0 - IsOnCurrentDesktop / MoveToCurrentDesktop (_NET_WM_DESKTOP)
// Version: 1.3.0 - a destructor, which releases the native half
// Version: 1.2.0 - SetNativeWindowShape
// Version: 1.1.0 - per-monitor HiDPI (deviceScale) support
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_X11_WINDOW_H
#define ULTRACANVAS_X11_WINDOW_H

// ===== CORE INCLUDES =====
#include "UltraCanvasRenderContext.h"

// ===== LINUX PLATFORM INCLUDES =====
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/Xatom.h>
#include <X11/Xlocale.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <pango/pangocairo.h>

#include "UltraCanvasLinuxDragDrop.h"

// ===== STANDARD INCLUDES =====
#include <memory>
#include <vector>
#include <unordered_map>
#include <functional>
#include <thread>
#include <chrono>
#include <queue>
#include <mutex>
#include <condition_variable>

namespace UltraCanvas {

// Forward declarations
    class UltraCanvasLinuxApplication;
// ===== LINUX WINDOW CLASS =====
    class UltraCanvasLinuxWindow : public UltraCanvasWindowBase {
    protected:
        Window xWindow;
        XIC xic;                    // X Input Context for this window
        // On-the-spot input context: the pre-edit text goes to the focused
        // element (TextComposition) instead of the input method's window.
        // Used while an element that draws it has focus.
        XIC xicInline = nullptr;
        mutable XIC activeXic = nullptr;
        std::u32string preedit;
        XIMCallback preeditStart{}, preeditDone{}, preeditDraw{}, preeditCaret{};
        static int OnPreeditStart(XIC, XPointer client, XPointer);
        static void OnPreeditDone(XIC, XPointer client, XPointer);
        static void OnPreeditDraw(XIC, XPointer client, XPointer callData);
        static void OnPreeditCaret(XIC, XPointer client, XPointer callData);
        void PushComposition(int caretCharacters);

        UltraCanvasLinuxDragDrop dragDropHandler;

        // The window's picture, a pixmap on the X server that nativeSurface
        // draws on. Frames are put together in it; InvalidateWindowNative
        // copies it to the window, and an Expose the part that came to light.
        Pixmap picture = 0;
        int pictureWidth = 0, pictureHeight = 0;   // physical px
        bool pictureDrawn = false;   // a frame was put in it since it was made
        GC pictureGC = nullptr;
        // A dock's window (IsDock) has a visual with an alpha channel where
        // the screen has one, its pixels' transparency shown while a
        // compositing manager runs; null: the application's visual.
        Visual* alphaVisual = nullptr;
        Colormap alphaColormap = 0;
        mutable bool compositorRuns = false;
        mutable std::chrono::steady_clock::time_point compositorAsked;
        bool IsDock() const { return config_.type == WindowType::Popup && config_.standing; }
        void FindAlphaVisual(Display* display, int screen);
        void FreePicture(Pixmap& pixmap);
        void CopyPictureToWindow(int x, int y, int width, int height);

        bool CreateNative() override;
        void DestroyNative() override;
        std::mutex cairoMutex;  // Add this

    public:
        UltraCanvasLinuxWindow();
        // A window destroyed without Close() first - the application's
        // DestroyWindows() at shutdown, or simply the last shared_ptr going
        // away - used to skip the native teardown entirely:
        // ~UltraCanvasWindowBase cannot call a virtual override, so nothing
        // released the OS window, its drawing surface or its input context.
        // Idempotent; a window already closed has nothing left to free.
        ~UltraCanvasLinuxWindow() override;

        // ===== INHERITED FROM BASE WINDOW =====
        virtual void Show() override;
        virtual void Hide() override;
        virtual void RaiseAndFocus() override;
        void SetAlwaysOnTop(bool onTop) override;
        void RequestAttention(bool on) override;
        void SetBadgeCount(int count) override;
        bool IsOnCurrentDesktop() const override;
        bool MoveToCurrentDesktop() override;
        virtual void SetWindowTitle(const std::string& title) override;
        virtual void SetWindowIcon(const std::string& iconPath) override;
        virtual void SetWindowSize(int width, int height) override;
        virtual void SetWindowPosition(int x, int y) override;
        virtual void SetResizable(bool resizable) override;
        virtual void Minimize() override;
        virtual void Maximize() override;
        virtual void Restore() override;
        virtual void SetFullscreen(bool fullscreen) override;
        virtual void InvalidateWindowNative() override;
        virtual NativeWindowHandle GetNativeHandle() const override;
        // The corner of the window manager's frame (the title bar's), as
        // SetWindowPosition takes it; the content's corner is
        // GetContentScreenOrigin
        virtual void GetWindowPosition(int& x, int& y) const override;
        void GetContentScreenOrigin(int& x, int& y) const override;
        // config_.x / config_.y from where the window is now, which is also
        // the place its next move is measured from. The application calls
        // it when the window has appeared (MapNotify) and when the window
        // manager has framed it (_NET_FRAME_EXTENTS): neither is a move
        void RefreshConfigPosition();
        void SetNativeWindowShape(const std::vector<Rect2Di>& physicalRects) override;
        bool ShowsTransparency() const override;
        void SetNativeInputRegion(const std::vector<Rect2Di>& physicalRects) override;
        bool TakesInputRegion() const override { return true; }
        void GetScreenSize(int& width, int& height) const override;
        // Bounds of the XRandR monitor this window is on (physical px, root
        // coords); primary monitor when the window isn't on any, whole X screen
        // when XRandR is unavailable.
        void GetScreenBounds(int& x, int& y, int& width, int& height) const override;
        // Record the parent and set WM_TRANSIENT_FOR so the WM keeps this
        // window above its parent and places it on the parent's monitor.
        void SetTransientParent(UltraCanvasWindowBase* parent) override;
        UltraCanvasLinuxDragDrop& GetDragDropHandler() { return dragDropHandler; }

        // Native XDnD source: drag files out of this window into other
        // applications. Called with a mouse button held down.
        bool StartNativeFileDrag(const std::vector<std::string>& filePaths,
                                 std::function<void(bool accepted, bool moved)> onFinished = nullptr) override;
        // Native XDS source: the Save dialog's file icon dragged onto a
        // folder of another window or program.
        bool StartNativeSaveDrag(const std::string& fileName,
                                 std::function<void(const std::string& folder)> onFolder) override;
//        virtual void ProcessEvents() override;
//        virtual bool OnEvent(const UCEvent&) override;

        // ===== LINUX-SPECIFIC METHODS =====
        Window GetXWindow() const { return xWindow; }
        // The input context for the focused element (and the one given the
        // X input focus when that changes); UnfocusXICs on focus loss.
        XIC GetXIC() const;
        void UnfocusXICs();


        bool HandleXEvent(const XEvent& event);

    private:

        // Event handling
//        void OnResize(int width, int height);
//        void OnMove(int x, int y);
//        void OnFocusChanged(bool focused);
//        void OnMapStateChanged(bool mapped);

        // ===== INTERNAL SETUP =====
        bool CreateXWindow();
        bool CreateXIC();
        void DestroyXIC();
        bool CreateNativeCairoSurface();
        void DestroyNativeCairoSurface();
        void SetWindowHints();

        // Per-monitor physical DPI (mm-based) for the monitor the window is on;
        // returns 0 when XRandR has no usable data. Helper for QueryNativeDeviceScale.
        float QueryXRandRScaleForWindow(Display* display) const;

        // Window center in root coordinates (physical px): live X geometry when
        // the window exists, config geometry otherwise. Used to pick the
        // XRandR monitor the window is on.
        void GetWindowCenterInRootCoords(Display* display, int& cx, int& cy) const;

        // True once a position has been chosen programmatically (dialog
        // centering, explicit config x/y). Exported to the WM via the
        // USPosition size hint so it honors the position instead of applying
        // its own placement policy.
        bool hasExplicitPosition = false;
        // Where the window's content was when it appeared or at the last
        // ConfigureNotify since: a move is a change of it (TellMoveWithResize)
        Point2Di positionSeen_;
        bool positionKnown_ = false;
        void TellMoveWithResize() override;
        // The left and top of the frame the window manager put round the
        // window (_NET_FRAME_EXTENTS); zero without one
        void GetFrameInsets(int& left, int& top) const;
//        void SetWindowDecorations();

        // ===== STATE MANAGEMENT =====
//        void UpdateWindowState();
//        void ApplyWindowState();
//        void SaveWindowGeometry();
//        void RestoreWindowGeometry();
    protected:
        void DoResizeNative() override;
        // Hybrid DPI detection: GDK_SCALE / QT_SCALE_FACTOR env -> Xft.dpi ->
        // XRandR per-monitor physical DPI -> 1.0.
        float QueryNativeDeviceScale() const override;
        // Rebuild the xlib surface at physical px + device scale.
        bool RecreateNativeSurface() override;
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_LINUX_APPLICATION_H