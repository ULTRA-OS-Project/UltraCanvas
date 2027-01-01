// OS/MSWindows/UltraCanvasWindowsWindow.cpp
// Complete Windows window implementation with Cairo rendering
// Version: 1.19.0 - a standing popup is shown with its pixels' own transparency (ShowLayeredSurface) instead
//                   of being cut to an outline
// Version: 1.18.0 - SetBadgeCount: the number up to 99, above it a plus; the digits as large as the
//                   badge allows, two of them on a rounded square
// Version: 1.17.0 - RequestAttention: the taskbar button flashes and stays lit until the window is
//                   activated (FlashWindowEx); SetBadgeCount: a red disc with the number as the
//                   taskbar button's overlay icon (ITaskbarList3::SetOverlayIcon)
// Version: 1.16.0 - SetAlwaysOnTop (HWND_TOPMOST / HWND_NOTOPMOST while the window lives); RaiseAndFocus
//                   keeps a topmost window at the top of the topmost ones, takes the foreground with
//                   an empty input of its own when Windows still refuses it, and lifts a window that
//                   was refused over the foreground window all the same
// Version: 1.15.0 - RaiseAndFocus restores a minimised window and puts it on top of the others
//                   even where Windows refuses this program the foreground, then asks for the
//                   foreground through the foreground window's thread
// Version: 1.14.0 - hiding or destroying a window takes down the system's tooltip of its caption
//                   buttons ("Maximise", "Close"), which Windows otherwise leaves on the screen
// Version: 1.13.0 - a popup's own window with a parent is owned by it and not topmost: a window put
//                   over its window covers the menu too
// Version: 1.12.0 - a press on the frame (title bar, border) or a move / size loop closes the menus and
//                   other popups that close on a click outside; WM_MOVE: the popups' own windows follow
//                   the window (they stayed where it had been), GetConfig / onWindowMove learn the move
// Version: 1.11.0 - the destructor releases the native half, so a window never closed
//                   does not leave its HWND, DC and icons behind
// Version: 1.10.0 - SetTransientParent makes the parent the window's owner, so a dialog
//                   stays above its own window without WS_EX_TOPMOST
// Version: 1.9.0 - WindowType::Popup: a popup's own window - topmost, out of the taskbar, never
//                  activated, shown without activation; SetNativeWindowShape (a window region)
// Version: 1.8.0 - WindowType::Tooltip: topmost, out of the taskbar, never activated, and
//                  layered and transparent to the mouse, which passes through it
// Version: 1.7.0 - WindowType::SessionLock: a topmost borderless window (not enforced)
// Version: 1.6.0 - WM_SETTINGCHANGE, WM_THEMECHANGED and the DWM colour change
//                  schedule a read of the host appearance
// Version: 1.5.0 - WindowType::Desktop on any monitor (config.desktopArea)
// Version: 1.4.0 - WindowType::Desktop: undecorated, the primary monitor's
//                  size, out of the taskbar and Alt+Tab, on every virtual
//                  desktop, kept below every other window
// Version: 1.3.0 - never shown black: the first frame is drawn before the
//                  window appears, and a new surface starts in the window's
//                  background colour instead of black
// Version: 1.2.0 - WindowType::Notification: topmost, out of the taskbar, never activated
// Version: 1.1.1 - window icon pixels converted to straight alpha
// Version: 1.1.0 - Per-Monitor HiDPI: physical surface/window, WM_DPICHANGED
// Last Modified: 2026-12-17
// Author: UltraCanvas Framework

#include "../../include/UltraCanvasWindow.h"
#include "../../include/UltraCanvasImage.h"
#include "../../include/UltraCanvasFileDragIcon.h"   // kDragMimeType of a save drag
#include "UltraCanvasWindowsApplication.h"
#include "UltraCanvasWindowsAccessibility.h"
#include "../../libspecific/Cairo/ImageCairo.h"
#include <shobjidl.h>   // ITaskbarList3
#include <cairo.h>
#include <algorithm>
#include <string>
#include <iostream>
#include "UltraCanvasDebug.h"

// Per-Monitor-V2 DPI message; may be absent from older SDK headers under
// WIN32_LEAN_AND_MEAN. All DPI entry points are resolved dynamically via
// GetProcAddress so no shcore/user32 import lib is required.
#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif
#ifndef WM_DWMCOLORIZATIONCOLORCHANGED
#define WM_DWMCOLORIZATIONCOLORCHANGED 0x0320
#endif
#ifndef MDT_EFFECTIVE_DPI
#define MDT_EFFECTIVE_DPI 0
#endif

#ifndef TTM_POP
#define TTM_POP (WM_USER + 28)
#endif

namespace UltraCanvas {

namespace {
    // The tooltip Windows shows over a window's caption buttons ("Maximise",
    // "Minimise", "Close") is a tooltips_class32 window the system makes on
    // the window's thread. Hidden or destroyed while that tooltip is up - a
    // click on Close that only hides the window (a program that keeps running
    // in the background), or a window closed while the program goes on - the
    // window leaves it standing on the screen until the pointer passes over
    // it. The framework makes no tooltips_class32 of its own (its tooltips
    // are its own windows), so every visible one on this thread is the
    // system's, and is taken down.
    BOOL CALLBACK PopCaptionTooltip(HWND window, LPARAM) {
        wchar_t className[32] = {};
        if (IsWindowVisible(window) && GetClassNameW(window, className, 32) > 0 &&
            lstrcmpiW(className, L"tooltips_class32") == 0) {
            SendMessageW(window, TTM_POP, 0, 0);
            ShowWindow(window, SW_HIDE);
        }
        return TRUE;
    }

    void PopCaptionTooltips() {
        EnumThreadWindows(GetCurrentThreadId(), PopCaptionTooltip, 0);
    }
} // namespace

// ===== CONSTRUCTOR =====
    UltraCanvasWindowsWindow::UltraCanvasWindowsWindow()
            : hwnd(nullptr)
            , hdc(nullptr)
            , dropTarget(nullptr)
            , trackingMouseLeave(false)
            , savedStyle(0)
            , savedExStyle(0) {
        std::memset(&savedPlacement, 0, sizeof(savedPlacement));
        savedPlacement.length = sizeof(WINDOWPLACEMENT);
    }

    UltraCanvasWindowsWindow::~UltraCanvasWindowsWindow() {
        // The native half, released however the window dies. Without this,
        // a window destroyed without Close() first - the application's
        // DestroyWindows() at shutdown, the last shared_ptr going away -
        // left its OS window and surfaces behind, because
        // ~UltraCanvasWindowBase cannot reach a virtual override.
        if (_created) DestroyNative();
    }

// ===== WINDOW CREATION =====

    bool UltraCanvasWindowsWindow::CreateNative() {
        if (_created) return true;

        auto* app = UltraCanvasWindowsApplication::GetInstance();
        if (!app || !app->IsInitialized()) {
            debugOutput << "UltraCanvas Windows: Application not initialized" << std::endl;
            return false;
        }

        debugOutput << "UltraCanvas Windows: Creating window..." << std::endl;

        // STEP 1: Create HWND
        if (!CreateHWND()) {
            debugOutput << "UltraCanvas Windows: Failed to create HWND" << std::endl;
            return false;
        }

        // STEP 2: Create Cairo surface from HWND's DC
        if (!CreateNativeCairoSurface()) {
            debugOutput << "UltraCanvas Windows: Failed to create Cairo surface" << std::endl;
            DestroyWindow(hwnd);
            hwnd = nullptr;
            return false;
        }

        // A desktop window took the screen's size in CreateHWND, after the
        // base had already sized this container from the config it was given:
        // follow, or the bars and wallpaper are laid out for the smaller box
        // and the rest of the screen stays unpainted.
        if (config_.type == WindowType::Desktop) {
            SetBounds(Rect2Di(0, 0, config_.width, config_.height));
        }

        // STEP 4: Initialize OLE drag-drop
        dropTarget = new UltraCanvasWindowsDropTarget(this);

        // Wire drag-drop callbacks to push UCEvents
        dropTarget->onFileDrop = [this](const std::vector<std::string>& paths, int x, int y) {
            UCEvent event;
            event.type = UCEventType::Drop;
            event.targetWindow = GetWindowWeakPtr();
            event.nativeWindowHandle = hwnd;
            // Drop coords arrive in PHYSICAL px; convert to LOGICAL.
            event.pointerWindow = PhysicalToLogical(Point2Di{ x, y });
            event.pointer = event.pointerWindow;
            event.droppedFiles = paths;
            event.dragMimeType = "text/uri-list";
            std::string joined;
            for (const auto& p : paths) {
                if (!joined.empty()) joined += "\n";
                joined += p;
            }
            event.dragData = joined;
            UltraCanvasWindowsApplication::GetInstance()->PushEvent(event);
        };

        // A Save dialog's file icon dropped here: the element under the
        // pointer names the folder, before the drop returns to the source.
        dropTarget->onSaveDrop = [this](const std::string& name, int x, int y) {
            return DeliverSaveDrop(name, PhysicalToLogical(Point2Di{ x, y }));
        };

        dropTarget->onDragEnter = [this](int x, int y) {
            UCEvent event;
            event.type = UCEventType::DragEnter;
            event.targetWindow = GetWindowWeakPtr();
            event.nativeWindowHandle = hwnd;
            // Drop coords arrive in PHYSICAL px; convert to LOGICAL.
            event.pointerWindow = PhysicalToLogical(Point2Di{ x, y });
            event.pointer = event.pointerWindow;
            if (dropTarget && dropTarget->IsSaveDrag()) {
                // A Save dialog's file icon: no files, its name.
                event.dragMimeType = UltraCanvasFileDragIcon::kDragMimeType;
                event.dragData = dropTarget->GetSaveDragName();
            }
            UltraCanvasWindowsApplication::GetInstance()->PushEvent(event);
        };

        dropTarget->onDragLeave = [this](int x, int y) {
            UCEvent event;
            event.type = UCEventType::DragLeave;
            event.targetWindow = GetWindowWeakPtr();
            event.nativeWindowHandle = hwnd;
            // Drop coords arrive in PHYSICAL px; convert to LOGICAL.
            event.pointerWindow = PhysicalToLogical(Point2Di{ x, y });
            event.pointer = event.pointerWindow;
            UltraCanvasWindowsApplication::GetInstance()->PushEvent(event);
        };

        dropTarget->onDragOver = [this](int x, int y) {
            UCEvent event;
            event.type = UCEventType::DragOver;
            event.targetWindow = GetWindowWeakPtr();
            event.nativeWindowHandle = hwnd;
            // Drop coords arrive in PHYSICAL px; convert to LOGICAL.
            event.pointerWindow = PhysicalToLogical(Point2Di{ x, y });
            event.pointer = event.pointerWindow;
            if (dropTarget && dropTarget->IsSaveDrag()) {
                // A Save dialog's file icon: no files, its name.
                event.dragMimeType = UltraCanvasFileDragIcon::kDragMimeType;
                event.dragData = dropTarget->GetSaveDragName();
            }
            UltraCanvasWindowsApplication::GetInstance()->PushEvent(event);
        };

        RegisterDragDrop(hwnd, dropTarget);

        // Apply window icon
        std::string iconToUse = config_.iconPath;
        if (iconToUse.empty()) {
            iconToUse = app->GetDefaultWindowIcon();
        }
        if (!iconToUse.empty()) {
            SetWindowIcon(iconToUse);
        }

        _created = true;
        debugOutput << "UltraCanvas Windows: Window created successfully (HWND="
                  << hwnd << ")" << std::endl;
        return true;
    }

    bool UltraCanvasWindowsWindow::CreateHWND() {
        auto* app = UltraCanvasWindowsApplication::GetInstance();

        DWORD style = WS_OVERLAPPEDWINDOW;
        DWORD exStyle = WS_EX_APPWINDOW;

        // Adjust style based on WindowType
        switch (config_.type) {
            case WindowType::Dialog:
                style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
                exStyle |= WS_EX_DLGMODALFRAME;
                // A fixed frame unless the dialog is resizable: then a
                // sizing border, and the minimize / maximize boxes it asks
                // for (the file dialog). A fixed-size dialog never gets them,
                // whatever its config - a plain WindowConfig has both on by
                // default, and an about box with a maximize button is wrong.
                if (config_.resizable) {
                    style |= WS_THICKFRAME;
                    if (config_.minimizable) style |= WS_MINIMIZEBOX;
                    if (config_.maximizable) style |= WS_MAXIMIZEBOX;
                }
                break;
            case WindowType::Popup:
                // A popup's own window: out of the taskbar and Alt+Tab, and
                // never activated - the window the popup belongs to keeps the
                // keys. The popup draws its own border. With a parent, owned
                // by it (hWndParent below), which Windows keeps it just above:
                // a window put over the parent covers the menu too, which
                // topmost floated over it. Without one (a desktop's menus),
                // above every window.
                style = WS_POPUP;
                exStyle = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
                if (!config_.parentWindow) exStyle |= WS_EX_TOPMOST;
                break;
            case WindowType::Tool:
                style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME;
                exStyle |= WS_EX_TOOLWINDOW;
                break;
            case WindowType::Borderless:
                style = WS_POPUP;
                break;
            case WindowType::Fullscreen:
                style = WS_POPUP;
                break;
            case WindowType::SessionLock:
                // A lock screen this program draws: undecorated and above
                // everything; Windows does not keep the rest unreachable.
                style = WS_POPUP;
                exStyle = WS_EX_TOPMOST;
                break;
            case WindowType::Notification:
                // A toast: above everything, out of the taskbar and Alt+Tab,
                // never activated (shown with SW_SHOWNOACTIVATE below).
                style = WS_POPUP;
                exStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
                break;
            case WindowType::Tooltip:
                // The tooltip's own window: a toast's styles, and layered and
                // transparent, so the mouse goes through it to the window
                // beneath (made opaque with SetLayeredWindowAttributes below).
                style = WS_POPUP;
                exStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT;
                break;
            case WindowType::Desktop:
                // The desktop itself: undecorated; a tool window, which keeps
                // it out of the taskbar and Alt+Tab and shows it on every
                // virtual desktop; held below every other window by
                // WM_WINDOWPOSCHANGING. Sized to the screen below.
                style = WS_POPUP;
                exStyle = WS_EX_TOOLWINDOW;
                break;
            default: // Standard
                break;
        }

        // Apply config flags
        if (!config_.resizable)   style &= ~WS_THICKFRAME;
        if (!config_.minimizable) style &= ~WS_MINIMIZEBOX;
        if (!config_.maximizable) style &= ~WS_MAXIMIZEBOX;
        if (config_.alwaysOnTop)  exStyle |= WS_EX_TOPMOST;

        // The desktop window is the screen: whatever size was asked for, it
        // covers the primary monitor, which is the one at 0,0 - or the area
        // asked for, another monitor (which may lie left of or above it).
        const bool desktopArea = config_.type == WindowType::Desktop && config_.desktopArea.width > 0 &&
                                 config_.desktopArea.height > 0;
        if (config_.type == WindowType::Desktop) {
            config_.x = desktopArea ? config_.desktopArea.x : 0;
            config_.y = desktopArea ? config_.desktopArea.y : 0;
        }

        // Seed the device scale from the monitor the window will open on. hwnd
        // doesn't exist yet, so QueryNativeDeviceScale() uses the monitor under
        // the configured position (GetDpiForMonitor / GetDpiForSystem). The
        // process is Per-Monitor-V2 aware, so CreateWindowExW client sizes are in
        // PHYSICAL px = logical × deviceScale.
        RefreshDeviceScale();

        if (config_.type == WindowType::Desktop) {
            const int physicalWidth = desktopArea ? config_.desktopArea.width : GetSystemMetrics(SM_CXSCREEN);
            const int physicalHeight = desktopArea ? config_.desktopArea.height : GetSystemMetrics(SM_CYSCREEN);
            config_.width  = std::max(1, PhysicalToLogical(physicalWidth));
            config_.height = std::max(1, PhysicalToLogical(physicalHeight));
            config_.resizable = false;
            style &= ~WS_THICKFRAME;
        }

        // A dock has soft edges over whatever is behind it: its surface goes
        // to Windows with its alpha channel (ShowLayeredSurface).
        layered = config_.type == WindowType::Popup && config_.standing;
        if (layered) exStyle |= WS_EX_LAYERED;

        // Calculate window rect to get correct client area size (physical px)
        RECT rect = {0, 0, LogicalToPhysical(config_.width), LogicalToPhysical(config_.height)};
        AdjustWindowRectForDpi(&rect, style, exStyle);

        int winWidth = rect.right - rect.left;
        int winHeight = rect.bottom - rect.top;
        // A desktop window's position is its monitor's, negative or not.
        int winX = (config_.x >= 0 || config_.type == WindowType::Desktop) ? config_.x : CW_USEDEFAULT;
        int winY = (config_.y >= 0 || config_.type == WindowType::Desktop) ? config_.y : CW_USEDEFAULT;

        std::wstring wTitle = UltraCanvasWindowsApplication::Utf8ToUtf16(config_.title);

        HWND parentHwnd = nullptr;
        if (config_.parentWindow) {
            parentHwnd = reinterpret_cast<HWND>(config_.parentWindow->GetNativeHandle());
        }

        // Determine window class to use
        const wchar_t* windowClass;
        if (!config_.windowClassSuffix.empty()) {
            windowClass = app->GetWindowClassName(config_.windowClassSuffix);
        } else {
            windowClass = app->GetWindowClassName();
        }

        hwnd = CreateWindowExW(
            exStyle,
            windowClass,
            wTitle.c_str(),
            style,
            winX, winY, winWidth, winHeight,
            parentHwnd,
            nullptr,               // No menu
            app->GetHInstance(),
            this                   // Pass 'this' to WM_NCCREATE via CREATESTRUCT::lpCreateParams
        );

        if (!hwnd) {
            debugOutput << "UltraCanvas Windows: CreateWindowExW failed: "
                      << GetLastError() << std::endl;
            return false;
        }

        hdc = GetDC(hwnd);
        if (!hdc) {
            debugOutput << "UltraCanvas Windows: GetDC failed" << std::endl;
            DestroyWindow(hwnd);
            hwnd = nullptr;
            return false;
        }

        // A layered window is not drawn until it is given its alpha: the
        // tooltip's is opaque; WS_EX_LAYERED is there for WS_EX_TRANSPARENT.
        if (config_.type == WindowType::Tooltip) {
            SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
        }

        trackingMouseLeave = false;
        return true;
    }

    bool UltraCanvasWindowsWindow::CreateNativeCairoSurface() {
        if (!hwnd) return false;

        // Now that the window exists, GetDpiForWindow() is authoritative — pull
        // the live scale so the surface is built at the correct physical size.
        RefreshDeviceScale();

        const int pixW = LogicalToPhysical(config_.width);
        const int pixH = LogicalToPhysical(config_.height);

        // Use a Cairo image surface instead of cairo_win32_surface.
        // This avoids DWM composition issues where rendering to a persistent
        // window DC outside of BeginPaint/EndPaint is not reliably displayed.
        // The image surface data is blitted to the window DC in WM_PAINT.
        // Allocate at PHYSICAL px so fonts/vectors rasterize at full DPI detail.
        nativeSurface = cairo_image_surface_create(layered ? CAIRO_FORMAT_ARGB32 : CAIRO_FORMAT_RGB24, pixW, pixH);
        if (!nativeSurface) {
            debugOutput << "UltraCanvas Windows: cairo_image_surface_create failed" << std::endl;
            return false;
        }

        // Tell Cairo 1 user unit = deviceScale device px; UI keeps drawing in
        // logical coordinates while Cairo rasterizes onto the larger pixel grid.
        cairo_surface_set_device_scale(static_cast<cairo_surface_t *>(nativeSurface),
                                       deviceScale, deviceScale);

        // Pin the surface fallback DPI to 96. Cairo image surfaces default to
        // 72 DPI, which would let Pango's draw-time pango_cairo_update_layout()
        // resync to a different scale than the cairo-xlib surface on Linux.
        cairo_surface_set_fallback_resolution(static_cast<cairo_surface_t *>(nativeSurface), 96.0, 96.0);

        // A new image surface is all zeros - black - and WM_PAINT blits it as
        // it is. Start it in the window's background colour, so whatever is
        // shown before a frame has been drawn into it is never a black window.
        // (A layered window's zeros are transparent.)
        if (!layered && cairo_surface_status(static_cast<cairo_surface_t *>(nativeSurface)) == CAIRO_STATUS_SUCCESS) {
            cairo_t* fill = cairo_create(static_cast<cairo_surface_t *>(nativeSurface));
            const Color& bg = config_.backgroundColor;
            cairo_set_source_rgb(fill, bg.r / 255.0, bg.g / 255.0, bg.b / 255.0);
            cairo_paint(fill);
            cairo_destroy(fill);
        }

        cairo_status_t status = cairo_surface_status(static_cast<cairo_surface_t *>(nativeSurface));
        if (status != CAIRO_STATUS_SUCCESS) {
            debugOutput << "UltraCanvas Windows: Cairo surface error: "
                      << cairo_status_to_string(status) << std::endl;
            cairo_surface_destroy(static_cast<cairo_surface_t *>(nativeSurface));
            nativeSurface = nullptr;
            return false;
        }

        debugOutput << "UltraCanvas Windows: Cairo image surface created ("
                  << pixW << "x" << pixH << " px @ " << deviceScale << "x)" << std::endl;
        return true;
    }

    float UltraCanvasWindowsWindow::QueryNativeDeviceScale() const {
        UINT dpi = 96;
        HMODULE user32 = GetModuleHandleW(L"user32.dll");

        if (hwnd) {
            using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
            static auto pGetDpiForWindow = user32
                ? reinterpret_cast<GetDpiForWindowFn>(GetProcAddress(user32, "GetDpiForWindow"))
                : nullptr;
            if (pGetDpiForWindow) {
                dpi = pGetDpiForWindow(hwnd);
            } else {
                HDC dc = GetDC(hwnd);
                if (dc) {
                    int d = GetDeviceCaps(dc, LOGPIXELSX);
                    if (d > 0) dpi = static_cast<UINT>(d);
                    ReleaseDC(hwnd, dc);
                }
            }
        } else {
            // No window yet: use the monitor under the configured position
            // (a desktop window's is its monitor's, left of or above the
            // primary at negative coordinates).
            const bool placed = config_.type == WindowType::Desktop;
            POINT pt = { config_.x >= 0 || placed ? config_.x : 0, config_.y >= 0 || placed ? config_.y : 0 };
            HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
            bool got = false;
            if (HMODULE shcore = LoadLibraryW(L"shcore.dll")) {
                using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
                if (auto p = reinterpret_cast<GetDpiForMonitorFn>(GetProcAddress(shcore, "GetDpiForMonitor"))) {
                    UINT dx = 96, dy = 96;
                    if (SUCCEEDED(p(mon, MDT_EFFECTIVE_DPI, &dx, &dy)) && dx > 0) { dpi = dx; got = true; }
                }
                FreeLibrary(shcore);
            }
            if (!got && user32) {
                using GetDpiForSystemFn = UINT(WINAPI*)();
                if (auto p = reinterpret_cast<GetDpiForSystemFn>(GetProcAddress(user32, "GetDpiForSystem"))) {
                    UINT d = p();
                    if (d > 0) dpi = d;
                }
            }
        }
        return dpi > 0 ? dpi / 96.0f : 1.0f;
    }

    void UltraCanvasWindowsWindow::AdjustWindowRectForDpi(RECT* rect, DWORD style, DWORD exStyle) const {
        UINT dpi = static_cast<UINT>(std::lround(deviceScale * 96.0f));
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        using AdjustForDpiFn = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
        static auto pAdjust = user32
            ? reinterpret_cast<AdjustForDpiFn>(GetProcAddress(user32, "AdjustWindowRectExForDpi"))
            : nullptr;
        if (pAdjust) {
            pAdjust(rect, style, FALSE, exStyle, dpi);
        } else {
            AdjustWindowRectEx(rect, style, FALSE, exStyle);
        }
    }

    bool UltraCanvasWindowsWindow::RecreateNativeSurface() {
        std::lock_guard<std::mutex> lock(cairoMutex);

        if (nativeSurface) {
            cairo_surface_destroy(static_cast<cairo_surface_t *>(nativeSurface));
            nativeSurface = nullptr;
        }
        if (!CreateNativeCairoSurface()) {
            debugOutput << "UltraCanvas Windows: Failed to recreate Cairo surface" << std::endl;
            return false;
        }
        debugOutput << "UltraCanvasWindowsWindow::RecreateNativeSurface: nativeh=" << GetNativeHandle()
                    << " surface=" << nativeSurface << " @ " << deviceScale << "x" << std::endl;
        return true;
    }

    void UltraCanvasWindowsWindow::DestroyNativeCairoSurface() {
        if (nativeSurface) {
            cairo_surface_destroy(static_cast<cairo_surface_t *>(nativeSurface));
            nativeSurface = nullptr;
        }
    }

    void UltraCanvasWindowsWindow::HandleResizeEventWindows(int w, int h) {
        HandleResizeEvent(w, h);
        DoResize();
        RequestWindowComposition();
        UpdateAndRender();

        debugOutput << "UltraCanvasWindowsWindow::HandleResizeEventWindows: nativeh=" << GetNativeHandle() << " updated successfully" << std::endl;
    }

    void UltraCanvasWindowsWindow::DoResizeNative() {
        // Rebuild the image surface at the current logical size × deviceScale.
        RecreateNativeSurface();
    }

    void UltraCanvasWindowsWindow::DestroyNative() {
        if (!_created) return;

        // Revoke drag-drop registration
        if (hwnd) {
            RevokeDragDrop(hwnd);
        }

        // Release drop target
        if (dropTarget) {
            dropTarget->Release();
            dropTarget = nullptr;
        }

        // Destroy render context first (uses cairo surface)
        renderContext.reset();

        // Destroy Cairo surface
        DestroyNativeCairoSurface();

        // Release DC
        if (hdc && hwnd) {
            ReleaseDC(hwnd, hdc);
            hdc = nullptr;
        }

        // Destroy icons
        if (hIconBig) { DestroyIcon(hIconBig); hIconBig = nullptr; }
        if (hIconSmall) { DestroyIcon(hIconSmall); hIconSmall = nullptr; }

        // Destroy window
        if (hwnd) {
            DestroyWindow(hwnd);
            hwnd = nullptr;
            PopCaptionTooltips();
        }

        _created = false;
        debugOutput << "UltraCanvas Windows: Window destroyed" << std::endl;
    }

// ===== WNDPROC MESSAGE HANDLER =====

    LRESULT UltraCanvasWindowsWindow::HandleMessage(
            HWND h, UINT msg, WPARAM wParam, LPARAM lParam) {

        switch (msg) {
            case WM_PAINT: {
                PAINTSTRUCT ps;
                HDC paintDC = BeginPaint(h, &ps);
                // Blit the Cairo image surface to the window; Windows has a
                // layered one's picture already.
                if (!layered) BlitSurfaceToHDC(paintDC);
                EndPaint(h, &ps);
                return 0;
            }

            case WM_NCHITTEST:
                // Seen, and not for the pointer: the name over a dock's icon
                if (layered) {
                    POINT at = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                    ScreenToClient(h, &at);
                    return layeredPixels.TakesPointerAt(at.x, at.y) ? HTCLIENT : HTTRANSPARENT;
                }
                break;

            case WM_SIZE: {
                // LOWORD/HIWORD are PHYSICAL client px (Per-Monitor-V2 aware).
                // Convert to LOGICAL before feeding the framework.
                int w_new = PhysicalToLogical(LOWORD(lParam));
                int h_new = PhysicalToLogical(HIWORD(lParam));
                // Track window state from SIZE message
                if (wParam == SIZE_MINIMIZED)
                    _state = WindowState::Minimized;
                else if (wParam == SIZE_MAXIMIZED)
                    _state = WindowState::Maximized;
                else if (wParam == SIZE_RESTORED)
                    _state = WindowState::Normal;

                if (w_new > 0 && h_new > 0) {
                    HandleResizeEventWindows(w_new, h_new);
                }
                return 0;
            }

            case WM_MOVE: {
                // The window moved (dragged by its title bar, snapped, placed
                // by the program). A popup in its own window - a menu, a
                // dropdown's list - is a separate top-level window, which
                // Windows leaves where it was: put it back beside this one.
                // At once, not at the next frame: while the user drags,
                // Windows runs its own loop and no frame is drawn until the
                // button is released. The popups' own windows are placed by
                // SetWindowPosition, which keeps their config itself.
                if (config_.type != WindowType::Popup && config_.type != WindowType::Tooltip && !IsIconic(h)) {
                    RECT r;
                    if (GetWindowRect(h, &r)) {
                        config_.x = r.left;
                        config_.y = r.top;
                    }
                    MovePopupHostsWithWindow();
                    if (onWindowMove) onWindowMove(config_.x, config_.y);
                }
                break;
            }

            // A press on the frame - the title bar, a border, the system menu
            // button - never reaches the elements, so it was not a click
            // outside the open menu, which stayed open while the window was
            // dragged away from under it. It is one: the popups that close on
            // a click outside close now, before Windows starts the move.
            // WM_ENTERSIZEMOVE covers a move or size begun from the keyboard
            // (Alt+Space, Move).
            case WM_NCLBUTTONDOWN:
            case WM_NCRBUTTONDOWN:
            case WM_NCMBUTTONDOWN:
            case WM_NCXBUTTONDOWN:
            case WM_ENTERSIZEMOVE: {
                if (config_.type != WindowType::Popup && config_.type != WindowType::Tooltip) {
                    ClosePopupsOnFramePress();
                }
                break;
            }

            case WM_DPICHANGED: {
                // The window was moved to a display with a different DPI (or the
                // display scale changed). wParam LOWORD = new DPI; lParam = the
                // OS-suggested window RECT (physical px, in the new DPI).
                deviceScale = LOWORD(wParam) / 96.0f;
                if (deviceScale <= 0.0f) deviceScale = 1.0f;

                const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
                if (suggested) {
                    // Reposition/resize to the suggested rect (required by the
                    // WM_DPICHANGED contract). This fires a nested WM_SIZE, now
                    // computed against the already-updated deviceScale.
                    SetWindowPos(h, nullptr,
                                 suggested->left, suggested->top,
                                 suggested->right - suggested->left,
                                 suggested->bottom - suggested->top,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
                }
                // Rebuild nativeSurface + renderContext at the new scale, relayout
                // and repaint (authoritative final state after the nested WM_SIZE).
                HandleDeviceScaleChange();
                return 0;
            }

            // The host's look changed - a switch to dark, a new accent, a new
            // text size or font (WM_SETTINGCHANGE, lParam "ImmersiveColorSet"
            // or wParam SPI_SETNONCLIENTMETRICS among others), the theme
            // (WM_THEMECHANGED), the DWM colour. Every top-level window gets
            // the broadcast; the application reads the host once per burst.
            case WM_SETTINGCHANGE:
            case WM_THEMECHANGED:
            case WM_DWMCOLORIZATIONCOLORCHANGED: {
                if (auto* app = UltraCanvasWindowsApplication::GetInstance()) app->ScheduleHostAppearanceRefresh();
                break;
            }

            case WM_CLOSE: {
                // Don't call DestroyWindow here - let the framework handle it
                // via WindowCloseRequest event (pushed by ProcessWindowMessage)
                return 0;
            }

            case WM_DESTROY: {
                WindowsAccessibility::WindowDestroyed(h);
                return 0;
            }

            case WM_GETOBJECT: {
                // UI Automation asking for the window's accessibility tree.
                bool handled = false;
                const LRESULT result = WindowsAccessibility::HandleGetObject(this, h, wParam, lParam, handled);
                if (handled) return result;
                break;
            }

            case WM_ERASEBKGND: {
                // Return 1 to prevent GDI from erasing the background
                // We paint everything ourselves via Cairo
                return 1;
            }

            case WM_MOUSEMOVE: {
                // Track mouse for WM_MOUSELEAVE notifications
                if (!trackingMouseLeave) {
                    TRACKMOUSEEVENT tme = {};
                    tme.cbSize = sizeof(tme);
                    tme.dwFlags = TME_LEAVE;
                    tme.hwndTrack = h;
                    TrackMouseEvent(&tme);
                    trackingMouseLeave = true;
                }
                break;  // Let ProcessWindowMessage handle the event
            }

            case WM_MOUSELEAVE: {
                trackingMouseLeave = false;
                break;  // Let ProcessWindowMessage handle the event
            }

            case WM_WINDOWPOSCHANGING: {
                // The desktop window stays below every other window however it
                // was activated: a click on the wallpaper or on a bar must not
                // lift it over the applications.
                if (config_.type == WindowType::Desktop) {
                    auto* pos = reinterpret_cast<WINDOWPOS*>(lParam);
                    if (!(pos->flags & SWP_NOZORDER)) pos->hwndInsertAfter = HWND_BOTTOM;
                }
                break;
            }

            case WM_GETMINMAXINFO: {
                auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
                DWORD style = static_cast<DWORD>(GetWindowLongW(h, GWL_STYLE));
                DWORD exStyle = static_cast<DWORD>(GetWindowLongW(h, GWL_EXSTYLE));

                if (config_.minWidth > 0 && config_.minHeight > 0) {
                    // Track sizes are PHYSICAL px; config limits are LOGICAL.
                    RECT r = {0, 0, LogicalToPhysical(config_.minWidth), LogicalToPhysical(config_.minHeight)};
                    AdjustWindowRectForDpi(&r, style, exStyle);
                    mmi->ptMinTrackSize.x = r.right - r.left;
                    mmi->ptMinTrackSize.y = r.bottom - r.top;
                }
                if (config_.maxWidth > 0 && config_.maxHeight > 0) {
                    RECT r = {0, 0, LogicalToPhysical(config_.maxWidth), LogicalToPhysical(config_.maxHeight)};
                    AdjustWindowRectForDpi(&r, style, exStyle);
                    mmi->ptMaxTrackSize.x = r.right - r.left;
                    mmi->ptMaxTrackSize.y = r.bottom - r.top;
                }
                return 0;
            }

            case WM_MOUSEACTIVATE:
                // A click in a popup's own window (an item of a menu) leaves
                // the window the popup belongs to active, with the keys.
                if (config_.type == WindowType::Popup || config_.type == WindowType::Tooltip) {
                    return MA_NOACTIVATE;
                }
                break;

            case WM_SETCURSOR: {
                // Handle cursor in client area - prevent Windows from resetting it
                if (LOWORD(lParam) == HTCLIENT) {
                    auto* app = UltraCanvasWindowsApplication::GetInstance();
                    if (app) {
                        app->SelectMouseCursorNative(this, currentMouseCursor);
                        return TRUE;
                    }
                }
                break;
            }

            case WM_IME_STARTCOMPOSITION: {
                // An element that draws the composition itself: no input
                // method composition window over it.
                UltraCanvasUIElement* focused = GetFocusedElement();
                if (focused && focused->DrawsTextComposition()) return 0;
                break;
            }
        }

        return DefWindowProcW(h, msg, wParam, lParam);
    }

// ===== WINDOW OPERATIONS =====

    void UltraCanvasWindowsWindow::Show() {
        if (!_created || _windowVisible) return;
        FollowRequestedScreen(true);
        // The first frame before the window appears: UpdateWindow below then
        // puts the window on screen with its content. Shown first, it showed
        // its empty surface - black - until the event loop drew the frame,
        // for as long as anything kept the loop from getting there.
        RenderBeforeShow();
        const bool noActivate = config_.type == WindowType::Notification || config_.type == WindowType::Tooltip ||
                                config_.type == WindowType::Popup;
        ShowWindow(hwnd, noActivate ? SW_SHOWNOACTIVATE : SW_SHOW);
        // A tooltip or a popup above the topmost windows shown since it last
        // was - not an owned popup, which is shown above its owner and must
        // not be lifted over a window that has come over its owner since
        if (config_.type == WindowType::Tooltip ||
            (config_.type == WindowType::Popup && !config_.parentWindow)) {
            SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        UpdateWindow(hwnd);

        _windowVisible = true;
        HandleWindowShown();

        if (onWindowShow) onWindowShow();
    }

    void UltraCanvasWindowsWindow::Hide() {
        if (!_created || !_windowVisible) return;
        ShowWindow(hwnd, SW_HIDE);
        PopCaptionTooltips();

        _windowVisible = false;
        HandleWindowHidden();

        if (onWindowHide) onWindowHide();
    }

    void UltraCanvasWindowsWindow::SetNativeWindowShape(const std::vector<Rect2Di>& physicalRects) {
        if (!hwnd) return;
        if (physicalRects.empty()) {
            SetWindowRgn(hwnd, nullptr, TRUE);   // the whole window again
            return;
        }
        HRGN region = CreateRectRgn(0, 0, 0, 0);
        if (!region) return;
        for (const auto& r : physicalRects) {
            HRGN part = CreateRectRgn(r.x, r.y, r.x + r.width, r.y + r.height);
            if (!part) continue;
            CombineRgn(region, region, part, RGN_OR);
            DeleteObject(part);
        }
        // The window owns the region from here on
        if (!SetWindowRgn(hwnd, region, TRUE)) DeleteObject(region);
    }

    void UltraCanvasWindowsWindow::SetNativeInputRegion(const std::vector<Rect2Di>& physicalRects) {
        if (!layered) return;
        std::vector<RECT> parts;
        parts.reserve(physicalRects.size());
        for (const auto& r : physicalRects) {
            parts.push_back({r.x, r.y, r.x + r.width, r.y + r.height});
        }
        layeredPixels.SetPointerParts(std::move(parts));
        // A part that takes the pointer unseen is in the picture's pixels.
        if (_windowVisible) ShowLayeredSurface();
    }

    void UltraCanvasWindowsWindow::ShowLayeredSurface() {
        auto* surface = static_cast<cairo_surface_t*>(nativeSurface);
        if (!layered || !hwnd || !surface) return;
        cairo_surface_flush(surface);
        if (layeredPixels.Show(hwnd, cairo_image_surface_get_data(surface), cairo_image_surface_get_stride(surface),
                               cairo_image_surface_get_width(surface), cairo_image_surface_get_height(surface))) {
            return;
        }
        // Refused: an ordinary popup's window, cut to its outline, as it is
        // without an alpha channel (ShowsTransparency).
        debugOutput << "UltraCanvas Windows: UpdateLayeredWindow failed: " << GetLastError() << std::endl;
        layered = false;
        layeredPixels.Release();
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & ~static_cast<LONG_PTR>(WS_EX_LAYERED));
        RequestWindowComposition();
        ::InvalidateRect(hwnd, nullptr, FALSE);
    }

    void UltraCanvasWindowsWindow::RaiseAndFocus() {
        if (!_created || !hwnd) return;

        // A minimised window comes back first: SetForegroundWindow activates
        // it where it is - on the taskbar - and the window stays out of sight.
        if (IsIconic(hwnd)) Restore();
        FollowRequestedScreen(false);

        // On top of the other windows whether or not Windows lets this
        // program take the foreground. It refuses a program that has not had
        // the last input (a key caught by a low-level hook, a start handed on
        // by another instance, a window that was closed and took the
        // activation elsewhere), and a window shown then stays where it was
        // put - under the window in the foreground, under the desktop's own
        // window too. Not the desktop window, which is held at the bottom.
        // A topmost window goes to the top of the topmost ones (HWND_TOP
        // would do the same; HWND_TOPMOST says it without relying on it).
        const bool topmost = (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
        if (config_.type != WindowType::Desktop) {
            SetWindowPos(hwnd, topmost ? HWND_TOPMOST : HWND_TOP, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }

        if (!SetForegroundWindow(hwnd)) {
            // Refused: asked again with this thread's input attached to the
            // foreground window's thread, whose foreground it then is to give.
            HWND foreground = GetForegroundWindow();
            const DWORD foregroundThread = foreground ? GetWindowThreadProcessId(foreground, nullptr) : 0;
            const DWORD ownThread = GetCurrentThreadId();
            if (foregroundThread != 0 && foregroundThread != ownThread &&
                AttachThreadInput(ownThread, foregroundThread, TRUE)) {
                SetForegroundWindow(hwnd);
                AttachThreadInput(ownThread, foregroundThread, FALSE);
            }
        }
        if (GetForegroundWindow() != hwnd) {
            // Still refused (SetForegroundWindow can report success and only
            // flash the taskbar button): Windows gives the foreground to the
            // program the last input came from, so an input of this
            // program's own - a mouse event that moves nothing and presses
            // nothing - makes it that program. What the screen-area picker
            // needs after the Print Screen key, which a low-level hook took
            // before any window had it: without the foreground the picker
            // has no keyboard, and Escape went to the window behind it.
            INPUT nothing = {};
            nothing.type = INPUT_MOUSE;
            SendInput(1, &nothing, sizeof(INPUT));
            SetForegroundWindow(hwnd);
        }
        if (GetForegroundWindow() != hwnd && !topmost && config_.type != WindowType::Desktop) {
            // No foreground after all (a program running elevated has it):
            // the window is at least seen. Windows keeps the window of a
            // program without the foreground under the foreground window
            // even when asked for HWND_TOP; into the topmost windows and out
            // again leaves it above every window that is not topmost.
            SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        SetFocus(hwnd);
    }

    void UltraCanvasWindowsWindow::RequestAttention(bool on) {
        if (!_created || !hwnd) return;
        if (on && GetForegroundWindow() == hwnd) return;
        FLASHWINFO flash;
        ZeroMemory(&flash, sizeof(flash));
        flash.cbSize = sizeof(flash);
        flash.hwnd = hwnd;
        // A few flashes, then the button stays lit until the window comes to
        // the front.
        flash.dwFlags = on ? (FLASHW_TRAY | FLASHW_TIMERNOFG) : FLASHW_STOP;
        flash.uCount = on ? 3 : 0;
        FlashWindowEx(&flash);
    }

    namespace {
        // The badge, the size of a small icon (Windows draws an overlay at
        // that size over the button's corner): the number in white on red, a
        // disc for one digit, a rounded square for two, and above 99 a plus.
        HICON MakeBadgeIcon(int count) {
            const int side = std::max(16, GetSystemMetrics(SM_CXSMICON));
            UCPixmapCairo pixmap(side, side);
            if (!pixmap.IsValid()) return nullptr;
            cairo_t* cr = cairo_create(pixmap.GetSurface());
            cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
            cairo_paint(cr);
            cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
            const std::string text = count > 99 ? "+" : std::to_string(count);
            const bool twoDigits = text.size() > 1;
            const double pi = 3.14159265358979;
            const double r = side / 2.0;
            double boxW = side * 0.66, boxH = side * 0.66;  // the room the number's ink may fill
            if (twoDigits) {
                const double e = 0.25, w = side - 2 * e, c = side * 0.34;
                cairo_new_sub_path(cr);
                cairo_arc(cr, e + w - c, e + c, c, -pi / 2, 0);
                cairo_arc(cr, e + w - c, e + w - c, c, 0, pi / 2);
                cairo_arc(cr, e + c, e + w - c, c, pi / 2, pi);
                cairo_arc(cr, e + c, e + c, c, pi, 3 * pi / 2);
                cairo_close_path(cr);
                boxW = side * 0.86;
                boxH = side * 0.64;
            } else {
                cairo_arc(cr, r, r, r - 0.25, 0, 2 * pi);
            }
            cairo_set_source_rgb(cr, 0.86, 0.15, 0.15);
            cairo_fill(cr);
            // The number as large as the shape allows: measured at the icon's
            // size, then scaled until its ink fills the room.
            cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, side);
            cairo_text_extents_t ext;
            cairo_text_extents(cr, text.c_str(), &ext);
            if (ext.width > 0 && ext.height > 0)
                cairo_set_font_size(cr, side * std::min(boxW / ext.width, boxH / ext.height));
            cairo_text_extents(cr, text.c_str(), &ext);
            cairo_move_to(cr, r - ext.width / 2.0 - ext.x_bearing, r - ext.height / 2.0 - ext.y_bearing);
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_show_text(cr, text.c_str());
            cairo_destroy(cr);
            return UltraCanvasWindowsApplication::IconFromPixmap(pixmap, false, 0, 0);
        }
    }

    void UltraCanvasWindowsWindow::SetBadgeCount(int count) {
        count = std::max(0, count);
        if (!_created || !hwnd || count == badgeCount_) return;
        // COM on this thread for the call, unless it has it already.
        const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        ITaskbarList3* taskbar = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskbarList3,
                                       reinterpret_cast<void**>(&taskbar))) && taskbar) {
            if (SUCCEEDED(taskbar->HrInit())) {
                HICON icon = count > 0 ? MakeBadgeIcon(count) : nullptr;
                const std::wstring words = count > 0 ? std::to_wstring(count) : std::wstring();
                // The taskbar keeps a copy of the icon.
                if (SUCCEEDED(taskbar->SetOverlayIcon(hwnd, icon, words.empty() ? nullptr : words.c_str())))
                    badgeCount_ = count;
                if (icon) DestroyIcon(icon);
            }
            taskbar->Release();
        }
        if (com == S_OK || com == S_FALSE) CoUninitialize();
    }

    void UltraCanvasWindowsWindow::SetAlwaysOnTop(bool onTop) {
        config_.alwaysOnTop = onTop;
        if (!_created || !hwnd) return;
        // A window whose type decides its place keeps it: the desktop at the
        // bottom, a toast, a tooltip, a lock screen and a popup without a
        // parent above everything, a popup with one above its owner only.
        switch (config_.type) {
            case WindowType::Desktop:
            case WindowType::Notification:
            case WindowType::Tooltip:
            case WindowType::SessionLock:
            case WindowType::Popup:
                return;
            default:
                break;
        }
        // Not topmost any more, the window stays above the windows that
        // never were (HWND_NOTOPMOST puts it at their top).
        SetWindowPos(hwnd, onTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

    void UltraCanvasWindowsWindow::SetTransientParent(UltraCanvasWindowBase* parent) {
        if (!parent || parent == this) return;
        UltraCanvasWindowBase::SetTransientParent(parent);

        // A window created with config.parentWindow is owned from the start
        // (CreateWindowExW's hWndParent); a dialog created first and shown
        // with ShowModal(parent) is given its owner here. GWLP_HWNDPARENT
        // sets the owner of a top-level window. Not a desktop window: that
        // is held at the bottom of the z-order, and owned windows move with
        // their owner.
        if (!hwnd || parent->GetConfig().type == WindowType::Desktop) return;
        HWND owner = reinterpret_cast<HWND>(parent->GetNativeHandle());
        if (owner && owner != hwnd) {
            SetWindowLongPtrW(hwnd, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(owner));
        }
    }

    void UltraCanvasWindowsWindow::SetWindowTitle(const std::string& title) {
        config_.title = title;
        if (hwnd) {
            std::wstring wTitle = UltraCanvasWindowsApplication::Utf8ToUtf16(title);
            SetWindowTextW(hwnd, wTitle.c_str());
        }
    }

    void UltraCanvasWindowsWindow::SetWindowIcon(const std::string& iconPath) {
        if (!hwnd || iconPath.empty()) return;

        // Load the icon image
        auto img = UCImageRaster::Load(iconPath, false);
        if (!img || !img->IsValid()) {
            debugOutput << "UltraCanvas Windows: Failed to load icon: " << iconPath << std::endl;
            return;
        }

        auto pixmap = img->GetPixmap();
        if (!pixmap || !pixmap->IsValid()) {
            debugOutput << "UltraCanvas Windows: Failed to create pixmap for icon" << std::endl;
            return;
        }

        int w = pixmap->GetWidth();
        int h = pixmap->GetHeight();
        uint32_t* pixels = pixmap->GetPixelData();
        if (!pixels || w <= 0 || h <= 0) return;

        // An icon at a given size. IconFromPixmap converts cairo's
        // premultiplied pixels to the straight alpha an icon carries; copied
        // as they were, the soft edges came out too dark.
        auto createIcon = [&](int targetW, int targetH) -> HICON {
            auto sizedPixmap = img->GetPixmap(targetW, targetH);
            if (!sizedPixmap || !sizedPixmap->IsValid()) return nullptr;
            return UltraCanvasWindowsApplication::IconFromPixmap(*sizedPixmap, false, 0, 0);
        };

        // Clean up previous icons
        if (hIconBig) { DestroyIcon(hIconBig); hIconBig = nullptr; }
        if (hIconSmall) { DestroyIcon(hIconSmall); hIconSmall = nullptr; }

        // Create icons at standard sizes
        hIconBig = createIcon(48, 48);    // Taskbar / Alt-Tab
        hIconSmall = createIcon(16, 16);  // Title bar

        if (hIconBig) {
            SendMessage(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hIconBig));
        }
        if (hIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hIconSmall));
        }

        debugOutput << "UltraCanvas Windows: Window icon set from: " << iconPath << std::endl;
    }

    void UltraCanvasWindowsWindow::SetWindowSize(int width, int height) {
        config_.width = width;
        config_.height = height;

        if (hwnd) {
            // Calculate window size from desired client area. width/height are
            // LOGICAL; the native client area is PHYSICAL = logical × deviceScale.
            DWORD style = static_cast<DWORD>(GetWindowLongW(hwnd, GWL_STYLE));
            DWORD exStyle = static_cast<DWORD>(GetWindowLongW(hwnd, GWL_EXSTYLE));
            RECT rect = {0, 0, LogicalToPhysical(width), LogicalToPhysical(height)};
            AdjustWindowRectForDpi(&rect, style, exStyle);

            SetWindowPos(hwnd, nullptr, 0, 0,
                         rect.right - rect.left, rect.bottom - rect.top,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            debugOutput << "UltraCanvasWindowsWindow::SetWindowSize nativeh=" << GetNativeHandle() << " (" << width << "x" << height << ")" << std::endl;
        }
    }

    void UltraCanvasWindowsWindow::SetWindowPosition(int x, int y) {
        config_.x = x;
        config_.y = y;

        if (hwnd) {
            SetWindowPos(hwnd, nullptr, x, y, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    void UltraCanvasWindowsWindow::SetResizable(bool resizable) {
        config_.resizable = resizable;

        if (hwnd) {
            LONG style = GetWindowLongW(hwnd, GWL_STYLE);
            if (resizable) {
                style |= WS_THICKFRAME;
            } else {
                style &= ~WS_THICKFRAME;
            }
            SetWindowLongW(hwnd, GWL_STYLE, style);
            // Apply style change
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        }
    }

    void UltraCanvasWindowsWindow::Minimize() {
        if (!_created) return;
        ShowWindow(hwnd, SW_MINIMIZE);
        _state = WindowState::Minimized;
        // WM_KILLFOCUS will also arrive, but notify now so the focused
        // element reacts immediately (deduplicated in the base class).
        HandleWindowHidden();
        if (onWindowMinimize) onWindowMinimize();
        debugOutput << "UltraCanvasWindowsWindow::Minimize nativeh=" << GetNativeHandle() << std::endl;
    }

    void UltraCanvasWindowsWindow::Maximize() {
        if (!_created) return;
        ShowWindow(hwnd, SW_MAXIMIZE);
        _state = WindowState::Maximized;
        if (onWindowMaximize) onWindowMaximize();
        debugOutput << "UltraCanvasWindowsWindow::Maximize nativeh=" << GetNativeHandle() << std::endl;
    }

    void UltraCanvasWindowsWindow::Restore() {
        if (!_created) return;
        ShowWindow(hwnd, SW_RESTORE);
        _state = WindowState::Normal;
        if (onWindowRestore) onWindowRestore();
        debugOutput << "UltraCanvasWindowsWindow::Restore nativeh=" << GetNativeHandle() << std::endl;
    }

    void UltraCanvasWindowsWindow::SetFullscreen(bool fullscreen) {
        if (!_created) return;

        if (fullscreen) {
            // Save current window state
            GetWindowPlacement(hwnd, &savedPlacement);
            savedStyle = GetWindowLongW(hwnd, GWL_STYLE);
            savedExStyle = GetWindowLongW(hwnd, GWL_EXSTYLE);

            // Remove window borders and title bar
            SetWindowLongW(hwnd, GWL_STYLE,
                           savedStyle & ~(WS_CAPTION | WS_THICKFRAME));
            SetWindowLongW(hwnd, GWL_EXSTYLE,
                           savedExStyle & ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE |
                                            WS_EX_CLIENTEDGE | WS_EX_STATICEDGE));

            // Get the monitor that contains the window
            MONITORINFO mi = {sizeof(mi)};
            GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);

            // Resize to fill the entire monitor
            SetWindowPos(hwnd, HWND_TOP,
                         mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

            _state = WindowState::Fullscreen;
            debugOutput << "UltraCanvasWindowsWindow::SetFullscreen(true) nativeh=" << GetNativeHandle() << std::endl;
        } else {
            // Restore saved window state
            SetWindowLongW(hwnd, GWL_STYLE, savedStyle);
            SetWindowLongW(hwnd, GWL_EXSTYLE, savedExStyle);
            SetWindowPlacement(hwnd, &savedPlacement);
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            debugOutput << "UltraCanvasWindowsWindow::SetFullscreen(false) nativeh=" << GetNativeHandle() << std::endl;
            _state = WindowState::Normal;
        }
    }

    void UltraCanvasWindowsWindow::InvalidateWindowNative() {
        if (!renderContext || !nativeSurface || !hwnd) return;
        if (layered) {
            ShowLayeredSurface();
            return;
        }
        // Trigger a synchronous WM_PAINT to blit the image surface to the window
        ::InvalidateRect(hwnd, NULL, FALSE);
        UpdateWindow(hwnd);
    }

    void UltraCanvasWindowsWindow::BlitSurfaceToHDC(HDC targetDC) {
        if (!nativeSurface || !targetDC) return;

        cairo_surface_flush(static_cast<cairo_surface_t*>(nativeSurface));

        int width = cairo_image_surface_get_width(static_cast<cairo_surface_t*>(nativeSurface));
        int height = cairo_image_surface_get_height(static_cast<cairo_surface_t*>(nativeSurface));
        unsigned char* data = cairo_image_surface_get_data(static_cast<cairo_surface_t*>(nativeSurface));
        if (!data) return;

        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = width;
        bmi.bmiHeader.biHeight = -height;  // Negative = top-down DIB
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        SetDIBitsToDevice(targetDC, 0, 0, width, height,
                          0, 0, 0, height,
                          data, &bmi, DIB_RGB_COLORS);
        //debugOutput << "UltraCanvasWindowsWindow::BlitSurfaceToHDC hativeh=" << GetNativeHandle() << " surface=" << cairoSurface << std::endl;
    }

    NativeWindowHandle UltraCanvasWindowsWindow::GetNativeHandle() const {
        return reinterpret_cast<NativeWindowHandle>(hwnd);
    }

// ===== NATIVE FILE DRAG SOURCE =====
    bool UltraCanvasWindowsWindow::StartNativeFileDrag(
            const std::vector<std::string>& filePaths,
            std::function<void(bool accepted, bool moved)> onFinished) {
        if (filePaths.empty() || !hwnd) return false;

        // The gesture must not still hold the mouse: DoDragDrop runs its own
        // modal loop and needs the shell to track the pointer.
        if (GetCapture() == hwnd) ReleaseCapture();

        auto* data = new UltraCanvasWindowsFileDataObject(filePaths);
        auto* source = new UltraCanvasWindowsDragSource();

        DWORD effect = DROPEFFECT_NONE;
        HRESULT hr = DoDragDrop(data, source,
                                DROPEFFECT_COPY | DROPEFFECT_MOVE, &effect);
        data->Release();
        source->Release();

        bool accepted = (hr == DRAGDROP_S_DROP) && (effect != DROPEFFECT_NONE);
        bool moved = accepted && (effect & DROPEFFECT_MOVE) != 0;
        debugOutput << "UltraCanvas Windows: file drag finished hr=0x" << std::hex
                    << hr << std::dec << " effect=" << effect << std::endl;
        if (onFinished) onFinished(accepted, moved);
        return true;
    }

    bool UltraCanvasWindowsWindow::StartNativeSaveDrag(
            const std::string& fileName,
            std::function<void(const std::string& folder)> onFolder) {
        if (fileName.empty() || !hwnd) return false;
        if (GetCapture() == hwnd) ReleaseCapture();

        auto* data = new UltraCanvasWindowsSaveDataObject(fileName);
        auto* source = new UltraCanvasWindowsDragSource();

        DWORD effect = DROPEFFECT_NONE;
        HRESULT hr = DoDragDrop(data, source, DROPEFFECT_COPY, &effect);
        // The target wrote the folder in while its Drop ran.
        const std::string folder = data->GetDroppedFolder();
        data->Release();
        source->Release();
        debugOutput << "UltraCanvas Windows: save drag finished hr=0x" << std::hex
                    << hr << std::dec << " folder=" << folder << std::endl;
        if (hr == DRAGDROP_S_DROP && !folder.empty() && onFolder) onFolder(folder);
        return true;
    }

    void UltraCanvasWindowsWindow::GetWindowPosition(int& x, int& y) const {
        if (hwnd) {
            RECT r;
            GetWindowRect(hwnd, &r);
            x = r.left;
            y = r.top;
        } else {
            x = config_.x;
            y = config_.y;
        }
    }

    void UltraCanvasWindowsWindow::GetContentScreenOrigin(int& x, int& y) const {
        // GetWindowPosition() is the outer frame; content starts below the
        // title bar and inside the borders.
        POINT origin = {0, 0};
        if (hwnd && ClientToScreen(hwnd, &origin)) {
            x = origin.x;
            y = origin.y;
        } else {
            GetWindowPosition(x, y);
        }
    }

    void UltraCanvasWindowsWindow::GetScreenSize(int& width, int& height) const {
        if (hwnd) {
            MONITORINFO mi = {sizeof(mi)};
            GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
            width = mi.rcMonitor.right - mi.rcMonitor.left;
            height = mi.rcMonitor.bottom - mi.rcMonitor.top;
        } else {
            width = GetSystemMetrics(SM_CXSCREEN);
            height = GetSystemMetrics(SM_CYSCREEN);
        }
    }

    void UltraCanvasWindowsWindow::GetScreenBounds(int& x, int& y, int& width, int& height) const {
        MONITORINFO mi = {sizeof(mi)};
        HMONITOR monitor = hwnd
            ? MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST)
            : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
        if (GetMonitorInfoW(monitor, &mi)) {
            x = mi.rcMonitor.left;
            y = mi.rcMonitor.top;
            width = mi.rcMonitor.right - mi.rcMonitor.left;
            height = mi.rcMonitor.bottom - mi.rcMonitor.top;
        } else {
            x = 0;
            y = 0;
            width = GetSystemMetrics(SM_CXSCREEN);
            height = GetSystemMetrics(SM_CYSCREEN);
        }
    }
} // namespace UltraCanvas
