// OS/Android/UltraCanvasAndroidWindow.cpp
// Android window implementation for UltraCanvas Framework.
// Version: 1.7.0 - the soft keyboard: the window is laid out in the part of the screen above it,
//                 and the buffer stays at the window's own size (no stretching)
// Version: 1.6.0 - one of the phone's stack of windows: presents only while it has the screen
// Version: 1.5.0 - desktop mode: a window of the embedded window manager
// Version: 1.4.0 - the destructor releases the native half (the drawing surface)
// Version: 1.3.0 - in-place rotation: re-read the window's own size, log each new frame size,
//                 and no blank frame on resize
// Version: 1.2.0 - surface at the window's real pixel size, not logical x scale
// Version: 1.1.0 - logs the first frame it presents, for the emulator smoke test
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

// The public headers first: they define the base classes and then pull in the
// OS headers through their platform alias chain (same pattern as Linux).
#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasAndroidWindow.h"
#include "UltraCanvasAndroidApplication.h"
#include "UltraCanvasAndroidDesktop.h"
#include "UltraCanvasEmbeddedWindowFrame.h"
#include "UltraCanvasDebug.h"

#include <android/configuration.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace UltraCanvas {

    UltraCanvasAndroidWindow::UltraCanvasAndroidWindow() = default;

    UltraCanvasAndroidWindow::~UltraCanvasAndroidWindow() {
        // The native half, released however the window dies. Without this,
        // a window destroyed without Close() first - the application's
        // DestroyWindows() at shutdown, the last shared_ptr going away -
        // left its OS window and surfaces behind, because
        // ~UltraCanvasWindowBase cannot reach a virtual override.
        if (_created) DestroyNative();
    }

    // ===== THE SOFT KEYBOARD =====
    //
    // The activity's window keeps the whole screen while the keyboard is up
    // (it is immersive, so the system does not resize it): the keyboard is
    // drawn over its bottom. The window is laid out in the part above it
    // instead - its logical height is that part's - so a field at the bottom
    // (a messenger's composer) moves up and stays in sight. The buffer handed
    // to the compositor keeps the window's own size, or the compositor would
    // stretch the shorter frame over the whole screen; PresentSurface fills
    // the rows under the keyboard.

    int UltraCanvasAndroidWindow::KeyboardHeightPx() const {
        if (desktopClient || systemPhysH <= 0) return 0;
        auto* application = UltraCanvasAndroidApplication::GetInstance();
        const int keyboard = application ? application->GetKeyboardHeightPx() : 0;
        // A keyboard that leaves less than a fifth of the window (a phone
        // turned sideways, with a tall keyboard) would leave nothing to lay
        // out in: then the window keeps its size, as before.
        return keyboard > 0 && keyboard < systemPhysH * 4 / 5 ? keyboard : 0;
    }

    int UltraCanvasAndroidWindow::VisiblePhysicalHeight() const {
        return std::max(1, systemPhysH - KeyboardHeightPx());
    }

    void UltraCanvasAndroidWindow::SetBufferGeometryFor(int surfW, int surfH) {
        if (!nativeWindow) return;
        // Over the keyboard the frame is shorter than the window: the buffer
        // stays the window's height, so nothing is scaled.
        const int bufferH = KeyboardHeightPx() > 0 ? std::max(surfH, systemPhysH) : surfH;
        ANativeWindow_setBuffersGeometry(nativeWindow, surfW, bufferH, WINDOW_FORMAT_RGBX_8888);
    }

    void UltraCanvasAndroidWindow::HandleKeyboardHeightChanged() {
        if (desktopClient || !nativeWindow || !_created) return;
        if (UltraCanvasAndroidDesktop::Get().DesktopOnPhone()) return;
        const int logW = PhysicalToLogical(systemPhysW);
        const int logH = PhysicalToLogical(VisiblePhysicalHeight());
        if (logW <= 0 || logH <= 0) return;
        if (logW != config_.width || logH != config_.height) {
            HandleResizeEvent(logW, logH);   // rebuilds the surface, lays out again
        }
    }

    // ===== CREATION / DESTRUCTION =====

    bool UltraCanvasAndroidWindow::CreateNative() {
        auto* application = UltraCanvasAndroidApplication::GetInstance();
        if (!application) {
            debugOutput << "UltraCanvas Android: no application instance" << std::endl;
            return false;
        }

        UltraCanvasAndroidDesktop& desktop = UltraCanvasAndroidDesktop::Get();
        if (desktop.TakesNewWindow()) {
            // One of the desktop's windows: placed by the window manager, its
            // surface at its own size, composited onto the desktop's output.
            desktopClient = true;
            desktopFrame = UltraCanvasEmbeddedWindowFrame::IsCreatingFrame();
            RefreshDeviceScale();
            const Rect2Di placed = desktop.WindowCreated(this);
            config_.x = LogicalToPhysical(placed.x);
            config_.y = LogicalToPhysical(placed.y);
            config_.width = placed.width;
            config_.height = placed.height;
            SetBounds(Rect2Di(0, 0, config_.width, config_.height));
            if (!CreateDesktopSurface()) {
                desktop.WindowDestroyed(this);
                desktopClient = false;
                return false;
            }
            return true;
        }
        if (desktop.IsEnabled()) desktop.SetPhoneWindow(this);

        nativeWindow = application->GetNativeWindow();
        if (!nativeWindow) {
            debugOutput << "UltraCanvas Android: no ANativeWindow yet - windows must "
                           "be created after the android_main glue has delivered "
                           "APP_CMD_INIT_WINDOW" << std::endl;
            return false;
        }

        // The window always covers the whole surface: replace the requested
        // config size with the real one (logical units) before building the
        // surface, and re-anchor the container bounds that Create() already
        // set from the requested size.
        RefreshDeviceScale();
        const int physW = ANativeWindow_getWidth(nativeWindow);
        const int physH = ANativeWindow_getHeight(nativeWindow);
        systemPhysW = physW;
        systemPhysH = physH;
        if (physW > 0 && physH > 0) {
            config_.x = 0;
            config_.y = 0;
            config_.width = PhysicalToLogical(physW);
            config_.height = PhysicalToLogical(VisiblePhysicalHeight());
            SetBounds(Rect2Di(0, 0, config_.width, config_.height));
        }

        if (!CreateNativeCairoSurface()) {
            nativeWindow = nullptr;
            return false;
        }
        // One of the windows on the phone's surface: the screen is its once
        // it is shown (UltraCanvasAndroidApplication::PhoneWindowRaised).
        application->PhoneWindowCreated(this);
        return true;
    }

    void UltraCanvasAndroidWindow::DestroyNative() {
        UltraCanvasAndroidDesktop& desktop = UltraCanvasAndroidDesktop::Get();
        if (desktopClient || desktop.IsPhoneWindow(this)) desktop.WindowDestroyed(this);
        // Out of the phone's stack: the window beneath has the screen again.
        if (!desktopClient) {
            if (auto* application = UltraCanvasAndroidApplication::GetInstance()) {
                application->PhoneWindowDestroyed(this);
            }
        }
        DestroyNativeCairoSurface();
        nativeWindow = nullptr;   // borrowed from the activity, never released here
    }

    bool UltraCanvasAndroidWindow::CreateDesktopSurface() {
        const int pixW = std::max(1, LogicalToPhysical(config_.width));
        const int pixH = std::max(1, LogicalToPhysical(config_.height));
        nativeSurface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, pixW, pixH);
        if (!nativeSurface ||
            cairo_surface_status(static_cast<cairo_surface_t*>(nativeSurface)) != CAIRO_STATUS_SUCCESS) {
            debugOutput << "UltraCanvas Android: desktop window surface failed (" << pixW << "x"
                        << pixH << ")" << std::endl;
            if (nativeSurface) cairo_surface_destroy(static_cast<cairo_surface_t*>(nativeSurface));
            nativeSurface = nullptr;
            return false;
        }
        cairo_surface_set_device_scale(static_cast<cairo_surface_t*>(nativeSurface), deviceScale, deviceScale);
        cairo_surface_set_fallback_resolution(static_cast<cairo_surface_t*>(nativeSurface),
                                              96.0 * deviceScale, 96.0 * deviceScale);
        return true;
    }

    // ===== SURFACE MANAGEMENT =====

    bool UltraCanvasAndroidWindow::CreateNativeCairoSurface() {
        if (!nativeWindow) return false;

        // The window's own pixel size when it is the logical size up to
        // rounding (see systemPhysW); anything further off - a size the
        // framework chose itself - goes by the logical size.
        const int slack = static_cast<int>(std::ceil(deviceScale));
        int pixW = LogicalToPhysical(config_.width);
        int pixH = LogicalToPhysical(config_.height);
        const int visibleH = systemPhysH > 0 ? VisiblePhysicalHeight() : 0;
        if (systemPhysW > 0 && std::abs(systemPhysW - pixW) <= slack) pixW = systemPhysW;
        if (visibleH > 0 && std::abs(visibleH - pixH) <= slack) pixH = visibleH;

        // Fix the producer buffer geometry so PresentSurface's row copy and
        // the lock buffer agree on size and format (the window's full height
        // while the keyboard is up: SetBufferGeometryFor).
        SetBufferGeometryFor(pixW, pixH);

        // Image surface at PHYSICAL px, presented by PresentSurface() - the
        // same model as the Windows backend (which blits via SetDIBitsToDevice).
        nativeSurface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, pixW, pixH);
        if (!nativeSurface ||
            cairo_surface_status(static_cast<cairo_surface_t*>(nativeSurface)) != CAIRO_STATUS_SUCCESS) {
            debugOutput << "UltraCanvas Android: cairo_image_surface_create failed ("
                        << pixW << "x" << pixH << ")" << std::endl;
            nativeSurface = nullptr;
            return false;
        }

        // 1 user unit = deviceScale device px; UI keeps drawing in logical
        // coordinates while Cairo rasterizes onto the larger pixel grid.
        cairo_surface_set_device_scale(static_cast<cairo_surface_t*>(nativeSurface),
                                       deviceScale, deviceScale);
        // Pin the fallback DPI like the Windows backend so vector fallbacks
        // don't rasterize at a different density than text.
        cairo_surface_set_fallback_resolution(static_cast<cairo_surface_t*>(nativeSurface),
                                              96.0 * deviceScale, 96.0 * deviceScale);
        return true;
    }

    void UltraCanvasAndroidWindow::DestroyNativeCairoSurface() {
        if (nativeSurface) {
            cairo_surface_destroy(static_cast<cairo_surface_t*>(nativeSurface));
            nativeSurface = nullptr;
        }
    }

    bool UltraCanvasAndroidWindow::RecreateNativeSurface() {
        DestroyNativeCairoSurface();
        if (desktopClient) return CreateDesktopSurface();
        if (!CreateNativeCairoSurface()) {
            debugOutput << "UltraCanvas Android: failed to recreate Cairo surface"
                        << std::endl;
            return false;
        }
        return true;
    }

    void UltraCanvasAndroidWindow::DoResizeNative() {
        // Rebuild only. Presenting here put the new surface on screen while it
        // was still empty - the core lays out and repaints after this call
        // (UltraCanvasWindowBase::DoResize marks the whole window dirty) - so
        // every rotation flashed a blank frame, which the emulator smoke test
        // caught. The composition the dirty window gets presents the frame.
        RecreateNativeSurface();
        RequestWindowComposition();
    }

    float UltraCanvasAndroidWindow::QueryNativeDeviceScale() const {
        if (desktopClient) return UltraCanvasAndroidDesktop::Get().GetOutputScale();
        android_app* app = UltraCanvasAndroidApplication::GetAndroidApp();
        if (app && app->config) {
            const int32_t density = AConfiguration_getDensity(app->config);
            // DENSITY_ANY / DENSITY_NONE are sentinel values, not dpi.
            if (density >= 60 && density <= 1000) {
                return static_cast<float>(density) / 160.0f;   // mdpi baseline
            }
        }
        return 1.0f;
    }

    // ===== PRESENTATION =====

    void UltraCanvasAndroidWindow::InvalidateWindowNative() {
        if (desktopClient) {
            UltraCanvasAndroidDesktop::Get().WindowPresented(this);
            return;
        }
        PresentSurface();
    }

    void UltraCanvasAndroidWindow::PresentSurface() {
        if (!nativeSurface || !nativeWindow) return;
        // The desktop is drawn on the phone's screen: the phone's own window
        // waits until it moves to an external display.
        if (UltraCanvasAndroidDesktop::Get().DesktopOnPhone()) return;
        // Another window covers this one: what it draws meanwhile stays in
        // its own surface, and is presented whole when the screen is its
        // again. Presented now, it would show through the window on top.
        auto* application = UltraCanvasAndroidApplication::GetInstance();
        if (application && !application->HasPhoneScreen(this)) return;

        auto* surface = static_cast<cairo_surface_t*>(nativeSurface);
        cairo_surface_flush(surface);

        const unsigned char* srcData = cairo_image_surface_get_data(surface);
        if (!srcData) return;
        const int srcW = cairo_image_surface_get_width(surface);
        const int srcH = cairo_image_surface_get_height(surface);
        const int srcStride = cairo_image_surface_get_stride(surface);

        ANativeWindow_Buffer buffer;
        if (ANativeWindow_lock(nativeWindow, &buffer, nullptr) != 0) {
            debugOutput << "UltraCanvas Android: ANativeWindow_lock failed" << std::endl;
            return;
        }

        const int copyW = std::min(srcW, buffer.width);
        const int copyH = std::min(srcH, buffer.height);
        auto* dstBase = static_cast<uint32_t*>(buffer.bits);

        // The first frame, and the first at each new size (a rotation), is
        // also checked for content: a frame of one colour everywhere means
        // nothing was drawn into it.
        const bool firstFrame = loggedFrameW == 0 && loggedFrameH == 0;
        const bool logFrame = srcW != loggedFrameW || srcH != loggedFrameH;
        const uint32_t firstPixel = copyW > 0 && copyH > 0
                ? reinterpret_cast<const uint32_t*>(srcData)[0] & 0x00FFFFFFu : 0;
        bool uniform = true;
        if (logFrame) {
            for (int y = 0; y < copyH && uniform; ++y) {
                const auto* srcRow = reinterpret_cast<const uint32_t*>(srcData + y * srcStride);
                for (int x = 0; x < copyW && uniform; ++x) uniform = (srcRow[x] & 0x00FFFFFFu) == firstPixel;
            }
        }

        // Every frame of a scroll goes through here: nothing else in the
        // inner loop, so that it is compiled to vector instructions.
        for (int y = 0; y < copyH; ++y) {
            const auto* srcRow = reinterpret_cast<const uint32_t*>(srcData + y * srcStride);
            uint32_t* __restrict dstRow = dstBase + y * buffer.stride;   // stride is in pixels
            for (int x = 0; x < copyW; ++x) {
                // Cairo xRGB words (B,G,R,X bytes on little-endian) -> the
                // buffer's RGBX byte order: swap the R and B channels.
                const uint32_t px = srcRow[x];
                dstRow[x] = (px & 0xFF00FF00u)
                          | ((px & 0x00FF0000u) >> 16)
                          | ((px & 0x000000FFu) << 16);
            }
        }
        // Under the keyboard the buffer is taller than the frame: the last
        // row goes on down, so the strip the keyboard slides over (and
        // uncovers as it goes) is the window's bottom edge, not stale pixels.
        if (copyH > 0 && copyH < buffer.height) {
            const uint32_t* lastRow = dstBase + (copyH - 1) * buffer.stride;
            for (int y = copyH; y < buffer.height; ++y) {
                std::memcpy(dstBase + y * buffer.stride, lastRow,
                            static_cast<size_t>(copyW) * sizeof(uint32_t));
            }
        }

        ANativeWindow_unlockAndPost(nativeWindow);

        if (logFrame) {
            loggedFrameW = srcW;
            loggedFrameH = srcH;
            // Straight to logcat, like the JNI bridge check: the emulator
            // smoke test in android-build.yml waits for this line, and
            // debugOutput can be switched off (debug.ultracanvas.log).
            // The frame handed to the compositor (the buffer) against the
            // window's own size (systemPhysW/H) and the scale: the smoke test
            // checks they agree, and that the scale is the display density /
            // 160. While the keyboard is up the window is laid out above it,
            // in a shorter surface, and the line says so: the emulator test
            // of ChatCube checks that its composer is in that part.
            char scale[16];
            std::snprintf(scale, sizeof(scale), "%.3f", deviceScale);   // locale-ok: log text only
            const int keyboard = KeyboardHeightPx();
            const std::string line = std::string(firstFrame ? "first" : "resized") +
                    " frame presented: " + std::to_string(buffer.width) +
                    "x" + std::to_string(buffer.height) + ", window " + std::to_string(systemPhysW) +
                    "x" + std::to_string(systemPhysH) + ", scale " + scale +
                    (keyboard > 0 ? ", keyboard " + std::to_string(keyboard) + " px, laid out in " +
                                    std::to_string(srcW) + "x" + std::to_string(srcH) : std::string()) +
                    (uniform ? ", one colour everywhere (nothing drawn)" : ", with content");
            __android_log_write(uniform ? ANDROID_LOG_WARN : ANDROID_LOG_INFO,
                                "UltraCanvas", line.c_str());
        }
    }

    // ===== SURFACE LIFECYCLE (activity commands) =====

    void UltraCanvasAndroidWindow::HandleNativeSurfaceCreated(ANativeWindow* window) {
        if (desktopClient) return;
        nativeWindow = window;
        if (!_created) return;   // CreateNative will pick it up

        RefreshDeviceScale();
        const int physW = ANativeWindow_getWidth(nativeWindow);
        const int physH = ANativeWindow_getHeight(nativeWindow);
        systemPhysW = physW;   // a new window: no buffer geometry set on it yet
        systemPhysH = physH;
        const int logW = PhysicalToLogical(physW);
        const int logH = PhysicalToLogical(VisiblePhysicalHeight());

        if (logW > 0 && logH > 0 && (logW != config_.width || logH != config_.height)) {
            // Rotation while the surface was gone: run the normal resize path
            // (rebuilds surface + render contexts + layout).
            HandleResizeEvent(logW, logH);
        } else {
            RecreateNativeSurface();
            AddDirtyRectangle(Rect2Di(0, 0, config_.width, config_.height));
            RequestWindowComposition();
        }

        if (autoHiddenBySurfaceLoss) {
            autoHiddenBySurfaceLoss = false;
            Show();   // full-window dirty + composition + focus re-notify
        }
    }

    void UltraCanvasAndroidWindow::HandleNativeSurfaceDestroyed() {
        if (desktopClient) return;
        // The buffer queue dies with the surface; every reference must be gone
        // before the command handler returns. The offscreen render context
        // survives, so the next INIT_WINDOW only recomposites.
        DestroyNativeCairoSurface();
        nativeWindow = nullptr;

        // Backgrounded: mark the window hidden so UpdateAndRender stops doing
        // per-frame work (and never composites to the missing surface). Only
        // windows hidden HERE are re-shown on INIT_WINDOW - an app that called
        // Hide() itself keeps its state.
        if (_windowVisible) {
            autoHiddenBySurfaceLoss = true;
            Hide();
        }
    }

    void UltraCanvasAndroidWindow::HandleNativeSurfaceResized() {
        if (desktopClient || !nativeWindow) return;
        if (UltraCanvasAndroidDesktop::Get().DesktopOnPhone()) return;   // the desktop's geometry
        RefreshDeviceScale();

        // Once ANativeWindow_setBuffersGeometry has set a size, the window
        // reports that size, not its own - so read here, it never changed,
        // and an in-place rotation left a portrait buffer for the compositor
        // to squeeze into the landscape window. A 0x0 geometry restores the
        // window's own size; the surface rebuilt below sets ours again.
        ANativeWindow_setBuffersGeometry(nativeWindow, 0, 0, WINDOW_FORMAT_RGBX_8888);
        const int physW = ANativeWindow_getWidth(nativeWindow);
        const int physH = ANativeWindow_getHeight(nativeWindow);
        if (physW <= 0 || physH <= 0) return;
        systemPhysW = physW;
        systemPhysH = physH;

        auto* surface = static_cast<cairo_surface_t*>(nativeSurface);
        const int surfW = surface ? cairo_image_surface_get_width(surface) : 0;
        const int surfH = surface ? cairo_image_surface_get_height(surface) : 0;
        // Laid out above the keyboard, when it is up (KeyboardHeightPx).
        const int visibleH = VisiblePhysicalHeight();
        const int logW = PhysicalToLogical(physW);
        const int logH = PhysicalToLogical(visibleH);
        if (logW != config_.width || logH != config_.height) {
            HandleResizeEvent(logW, logH);   // rebuilds the surface at the new size
        } else if (physW != surfW || visibleH != surfH) {
            // Same logical size, other pixels (rounding at this density).
            RecreateNativeSurface();
            AddDirtyRectangle(Rect2Di(0, 0, config_.width, config_.height));
            RequestWindowComposition();
        } else {
            // Nothing changed: put the buffer back at the surface's size.
            SetBufferGeometryFor(surfW, surfH);
        }
    }

    // ===== VISIBILITY / WINDOW MANAGEMENT =====
    // The activity manages actual visibility; these keep the framework's
    // bookkeeping (and focus notifications) consistent.

    void UltraCanvasAndroidWindow::Show() {
        if (!_created || _windowVisible) return;
        _windowVisible = true;
        HandleWindowShown();
        if (onWindowShow) onWindowShow();
        AddDirtyRectangle(Rect2Di(0, 0, config_.width, config_.height));
        RequestWindowComposition();
        if (desktopClient) {
            UltraCanvasAndroidDesktop::Get().WindowShown(this);
        } else if (auto* application = UltraCanvasAndroidApplication::GetInstance()) {
            // On the phone a window shown is the one seen: on top of the rest.
            application->PhoneWindowRaised(this);
        }
    }

    void UltraCanvasAndroidWindow::Hide() {
        if (!_created || !_windowVisible) return;
        _windowVisible = false;
        if (desktopClient) {
            UltraCanvasAndroidDesktop::Get().WindowHidden(this);
        } else if (auto* application = UltraCanvasAndroidApplication::GetInstance()) {
            application->PhoneWindowHidden(this);   // the one beneath has the screen
        }
        HandleWindowHidden();
        if (onWindowHide) onWindowHide();
    }

    void UltraCanvasAndroidWindow::RaiseAndFocus() {
        if (desktopClient) {
            UltraCanvasAndroidDesktop::Get().GetWindowManager().Activate(UltraCanvasAndroidDesktop::IdOf(this));
        } else if (auto* application = UltraCanvasAndroidApplication::GetInstance()) {
            // To the top of the phone's stack: a modal dialog the application
            // raises over a window that was shown after it.
            application->PhoneWindowRaised(this);
        }
    }

    void UltraCanvasAndroidWindow::SetWindowTitle(const std::string& title) {
        config_.title = title;   // phone: no title bar; kept for GetWindowTitle()
        if (desktopClient) UltraCanvasAndroidDesktop::Get().WindowTitleChanged(this);
    }

    void UltraCanvasAndroidWindow::SetWindowIcon(const std::string&) {}

    void UltraCanvasAndroidWindow::SetWindowPosition(int x, int y) {
        if (!desktopClient) return;
        config_.x = x;
        config_.y = y;
        if (!_created) return;
        auto& wm = UltraCanvasAndroidDesktop::Get().GetWindowManager();
        const uint64_t id = UltraCanvasAndroidDesktop::IdOf(this);
        wm.SetRect(id, Rect2Di(PhysicalToLogical(x), PhysicalToLogical(y), config_.width, config_.height));
        EmbeddedWindowInfo info;
        if (wm.GetInfo(id, info)) {
            config_.x = LogicalToPhysical(info.rect.x);
            config_.y = LogicalToPhysical(info.rect.y);
        }
    }

    void UltraCanvasAndroidWindow::SetWindowSize(int width, int height) {
        if (!desktopClient) return;
        if (!_created) {
            config_.width = width;
            config_.height = height;
            return;
        }
        auto& wm = UltraCanvasAndroidDesktop::Get().GetWindowManager();
        const uint64_t id = UltraCanvasAndroidDesktop::IdOf(this);
        EmbeddedWindowInfo info;
        if (!wm.GetInfo(id, info)) return;
        wm.SetRect(id, Rect2Di(info.rect.x, info.rect.y, width, height));
        wm.GetInfo(id, info);
        if (info.rect.width != config_.width || info.rect.height != config_.height) {
            _expectProgrammaticResize = true;
            HandleResizeEvent(info.rect.width, info.rect.height);
            _expectProgrammaticResize = false;
        }
    }

    void UltraCanvasAndroidWindow::Minimize() {
        if (desktopClient) UltraCanvasAndroidDesktop::Get().GetWindowManager().Minimize(UltraCanvasAndroidDesktop::IdOf(this));
    }

    void UltraCanvasAndroidWindow::Maximize() {
        if (desktopClient) UltraCanvasAndroidDesktop::Get().GetWindowManager().Maximize(UltraCanvasAndroidDesktop::IdOf(this));
    }

    void UltraCanvasAndroidWindow::Restore() {
        if (desktopClient) UltraCanvasAndroidDesktop::Get().GetWindowManager().Restore(UltraCanvasAndroidDesktop::IdOf(this));
    }

    void UltraCanvasAndroidWindow::SetFullscreen(bool fullscreen) {
        // The desktop has no full screen of its own: the work area.
        if (!desktopClient) return;
        if (fullscreen) Maximize();
        else Restore();
    }

    void UltraCanvasAndroidWindow::SetResizable(bool resizable) {
        config_.resizable = resizable;
    }

    // ===== DESKTOP MODE =====

    void UltraCanvasAndroidWindow::DesktopGeometryChanged(const Rect2Di& rect) {
        config_.x = LogicalToPhysical(rect.x);
        config_.y = LogicalToPhysical(rect.y);
        if (rect.width != config_.width || rect.height != config_.height) {
            HandleResizeEvent(rect.width, rect.height);
        }
    }

    void UltraCanvasAndroidWindow::DesktopScaleChanged() {
        if (!desktopClient || !_created) return;
        if (RefreshDeviceScale()) HandleDeviceScaleChange();
    }

    void UltraCanvasAndroidWindow::SetDesktopState(WindowState state) {
        if (_state == state) return;
        const WindowState was = _state;
        _state = state;
        if (state == WindowState::Minimized) {
            if (onWindowMinimize) onWindowMinimize();
        } else if (state == WindowState::Maximized) {
            if (onWindowMaximize) onWindowMaximize();
        } else if (was == WindowState::Minimized || was == WindowState::Maximized) {
            if (onWindowRestore) onWindowRestore();
        }
    }

    void UltraCanvasAndroidWindow::GetWindowPosition(int& x, int& y) const {
        x = desktopClient ? config_.x : 0;
        y = desktopClient ? config_.y : 0;
    }

    void UltraCanvasAndroidWindow::GetScreenSize(int& width, int& height) const {
        // Physical px, matching the desktop backends' convention.
        if (desktopClient) {
            const Size2Di size = UltraCanvasAndroidDesktop::Get().GetOutputPhysicalSize();
            width = size.width;
            height = size.height;
            return;
        }
        if (nativeWindow) {
            width = ANativeWindow_getWidth(nativeWindow);
            height = ANativeWindow_getHeight(nativeWindow);
        } else {
            width = LogicalToPhysical(config_.width);
            height = LogicalToPhysical(config_.height);
        }
    }

    NativeWindowHandle UltraCanvasAndroidWindow::GetNativeHandle() const {
        // A desktop window has no ANativeWindow of its own: the window itself
        // is its handle, unique and never 0.
        if (desktopClient) return const_cast<UltraCanvasAndroidWindow*>(this);
        return static_cast<NativeWindowHandle>(nativeWindow);
    }

} // namespace UltraCanvas
