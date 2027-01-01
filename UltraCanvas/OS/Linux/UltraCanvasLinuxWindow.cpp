// OS/Linux/UltraCanvasLinuxWindow.cpp
// Complete Linux window implementation with all methods
// Version: 1.17.0 - a standing popup: _NET_WM_WINDOW_TYPE_DOCK, a visual with transparency, the input shape
// Version: 1.16.0 - the window's picture is a pixmap of its own: frames are put together in it and copied to
//                   the window (InvalidateWindowNative), and what comes to light is copied from it (Expose).
//                   No backing store is asked for any more: the X server's own copy did not reach the
//                   screen while a screen saver window was up, any program's, and the window froze
// Version: 1.15.2 - a window placed on a monitor of another scale before it is shown has its size in that
//                   monitor's pixels, WindowType::Desktop (config.desktopArea) too; both were sized with
//                   the scale of the monitor the window was made on
// Version: 1.15.1 - Hide withdraws the window (XWithdrawWindow): one hidden on another virtual desktop,
//                   where the window manager had unmapped it already, came back with that desktop
// Version: 1.15.0 - SetBadgeCount: the number on the application's icon in the panel or dock
//                   (com.canonical.Unity.LauncherEntry, UltraCanvasLinuxLauncherEntry.cpp)
// Version: 1.14.0 - RequestAttention: the ICCCM urgency hint, and _NET_WM_STATE_DEMANDS_ATTENTION
//                   asked of the window manager while the window is mapped
// Version: 1.13.0 - GetWindowPosition is the corner of the window manager's frame (_NET_FRAME_EXTENTS
//                   taken off the content's corner), as on Windows and macOS and as SetWindowPosition
//                   takes it - a position read and set again no longer moves the window down by its
//                   title bar; GetContentScreenOrigin answers the content's corner; a move brings
//                   config_.x / config_.y along (they stayed where the window was made)
// Version: 1.12.1 - a move is told to onWindowMove (TellMoveWithResize): X11 reports it with
//                   ConfigureNotify, which was taken as a resize alone, so the callback never ran
// Version: 1.12.0 - SetAlwaysOnTop: _NET_WM_STATE_ABOVE added or removed while the window lives - asked
//                   of the window manager when the window is mapped, written to the property it reads
//                   at the next map when it is not
// Version: 1.11.0 - RaiseAndFocus brings a window on another virtual desktop to the one in view
//                   first (MoveToCurrentDesktop, IsOnCurrentDesktop): asked only to activate it,
//                   a window manager marked it "wants attention" where it lay, or changed the desktop
// Version: 1.10.0 - the destructor releases the native half, so a window never closed
//                   does not leave its X window and surfaces behind
// Version: 1.9.2 - Hide() with no application left does not reach for the display
// Version: 1.9.1 - a popup's own window takes the keys pressed over it too (no window manager: the focus
//                  follows the pointer), which the application hands to the window the popup belongs to
// Version: 1.9.0 - WindowType::Popup: override-redirect, _NET_WM_WINDOW_TYPE_POPUP_MENU, takes
//                  the pointer, mapped raised; SetNativeWindowShape (the shape extension)
// Version: 1.8.0 - WindowType::Tooltip: override-redirect, _NET_WM_WINDOW_TYPE_TOOLTIP, an
//                  empty input shape (the pointer passes through), raised as it is mapped
// Version: 1.7.0 - RaiseAndFocus raises the window itself as well (XRaiseWindow): with
//                  no window manager the _NET_ACTIVE_WINDOW request alone raised nothing
// Version: 1.6.0 - WindowType::SessionLock: fullscreen, above, undecorated (not enforced)
// Version: 1.5.0 - WindowConfig::alwaysOnTop: _NET_WM_STATE_ABOVE on any window type
// Version: 1.4.0 - WindowType::Desktop covers config.desktopArea when given
// Version: 1.3.0 - WindowType::Notification: EWMH notification type, above,
//                  sticky, out of taskbars, input hint off
// Version: 1.2.0 - per-monitor HiDPI: physical surface/window, hybrid DPI detect
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasTextUtils.h"   // TryParseFloat / ParseFloatClassic - dot-decimal, non-throwing
#include "UltraCanvasLinuxWindow.h"
#include "UltraCanvasLinuxLauncherEntry.h"
#include "UltraCanvasFileDragIcon.h"   // kDragMimeType of a save drag
#include "UltraCanvasImage.h"
#include "../libspecific/Cairo/RenderContextCairo.h"
#include <iostream>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <X11/Xresource.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/shape.h>
#include "UltraCanvasDebug.h"

namespace UltraCanvas {

    // Snap a noisy XRandR-derived scale to the nearest common step so tiny
    // EDID/mm errors don't produce jittery fractional factors. Env/Xft.dpi
    // values are precise and honored as-is (not snapped).
    static float SnapDeviceScale(float s) {
        static const float steps[] = {1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 2.5f, 3.0f};
        float best = 1.0f, bestErr = 1e9f;
        for (float st : steps) {
            float e = std::fabs(st - s);
            if (e < bestErr) { bestErr = e; best = st; }
        }
        return best;
    }

// ===== CONSTRUCTOR & DESTRUCTOR =====
    UltraCanvasLinuxWindow::UltraCanvasLinuxWindow()
            : xWindow(0) {

        debugOutput << "UltraCanvas Linux: Window constructor completed successfully" << std::endl;
    }

    UltraCanvasLinuxWindow::~UltraCanvasLinuxWindow() {
        // The native half, released however the window dies. Without this,
        // a window destroyed without Close() first - the application's
        // DestroyWindows() at shutdown, the last shared_ptr going away -
        // left its X window, its xlib surface, its input context and its
        // drag-drop cursors behind, because ~UltraCanvasWindowBase cannot
        // reach a virtual override.
        if (!_created) return;
        // Every one of those resources is freed through the display, so they
        // can only go while the application still holds it open - which is
        // why the application destroys its windows before itself
        // (UltraCanvasApplicationBase::DestroyWindows).
        auto application = UltraCanvasApplication::GetInstance();
        if (application && application->GetDisplay()) DestroyNative();
    }

// ===== WINDOW CREATION =====
    bool UltraCanvasLinuxWindow::CreateNative() {
        if (_created) {
            debugOutput << "UltraCanvas Linux: Window already created" << std::endl;
            return true;
        }
        auto application = UltraCanvasApplication::GetInstance();
        if (!application || !application->IsInitialized()) {
            debugOutput << "UltraCanvas Linux: Cannot create window - application not ready" << std::endl;
            return false;
        }

        debugOutput << "UltraCanvas Linux: Creating X11 window..." << std::endl;

        if (!CreateXWindow()) {
            debugOutput << "UltraCanvas Linux: Failed to create X11 window" << std::endl;
            return false;
        }
        // A desktop window took the screen's size in CreateXWindow, after the
        // base had already sized this container from the config it was given:
        // follow, or the bars and wallpaper are laid out for the smaller box
        // and the rest of the screen stays unpainted.
        if (config_.type == WindowType::Desktop) {
            SetBounds(Rect2Di(0, 0, config_.width, config_.height));
        }

        // Apply window icon
        std::string iconToUse = config_.iconPath;
        if (iconToUse.empty()) {
            iconToUse = application->GetDefaultWindowIcon();
        }
        if (!iconToUse.empty()) {
            SetWindowIcon(iconToUse);
        }

        CreateXIC();

        if (!CreateNativeCairoSurface()) {
            debugOutput << "UltraCanvas Linux: Failed to create Cairo surface" << std::endl;
            XDestroyWindow(application->GetDisplay(), xWindow);
            xWindow = 0;
            return false;
        }

//        try {
//            renderContext = std::make_unique<RenderContextCairo>(cairoSurface, config_.width, config_.height, true);
//            debugOutput << "UltraCanvas Linux: Render context created successfully" << std::endl;
//        } catch (const std::exception& e) {
//            debugOutput << "UltraCanvas Linux: Failed to create render context: " << e.what() << std::endl;
//            DestroyNativeCairoSurface();
//            XDestroyWindow(UltraCanvasApplication::GetInstance()->GetDisplay(), xWindow);
//            xWindow = 0;
//            return false;
//        }

        debugOutput << "UltraCanvas Linux: Window created successfully!" << std::endl;
        return true;
    }

    bool UltraCanvasLinuxWindow::CreateXWindow() {
        auto application = UltraCanvasApplication::GetInstance();
        if (!application || !application->GetDisplay()) {
            debugOutput << "UltraCanvas Linux: Invalid application or display" << std::endl;
            return false;
        }

        Display* display = application->GetDisplay();
        int screen = application->GetScreen();
        Window rootWindow = application->GetRootWindow();
        Visual* visual = application->GetVisual();
        Colormap colormap = application->GetColormap();

        // Validate resources
        if (!display || rootWindow == 0 || !visual) {
            debugOutput << "UltraCanvas Linux: Invalid X11 resources" << std::endl;
            return false;
        }

        // The desktop window is the screen: whatever size was asked for, it
        // covers the whole of it, from the top-left corner - or the area
        // asked for (config.desktopArea), one monitor of it.
        if (config_.type == WindowType::Desktop) {
            const bool area = config_.desktopArea.width > 0 && config_.desktopArea.height > 0;
            const Rect2Di covered = area ? config_.desktopArea
                                         : Rect2Di(0, 0, DisplayWidth(display, screen), DisplayHeight(display, screen));
            const auto cover = [this, &covered]() {
                config_.x = covered.x;
                config_.y = covered.y;
                config_.width  = std::max(1, PhysicalToLogical(covered.width));
                config_.height = std::max(1, PhysicalToLogical(covered.height));
            };
            // There first: the scale is that of the monitor under the
            // window's middle, and the size in its units follows from it.
            cover();
            RefreshDeviceScale();
            cover();
            config_.resizable = false;
        }

        // Validate dimensions
        if (config_.width <= 0 || config_.height <= 0 || config_.width > 16384 || config_.height > 16384) {
            debugOutput << "UltraCanvas Linux: Invalid window dimensions: "
                      << config_.width << "x" << config_.height << std::endl;
            return false;
        }

        // Set window attributes
        XSetWindowAttributes attrs;
        memset(&attrs, 0, sizeof(attrs));

//        attrs.background_pixel = BlackPixel(display, screen);
//        attrs.border_pixel = BlackPixel(display, screen);
        attrs.colormap = colormap;
        attrs.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask |
                           ButtonPressMask | ButtonReleaseMask | PointerMotionMask |
                           StructureNotifyMask | FocusChangeMask | PropertyChangeMask |
                           EnterWindowMask | LeaveWindowMask;

//        unsigned long valueMask = CWBackPixel | CWBorderPixel | CWColormap | CWEventMask;
        // No backing store is asked for (CWBackingStore): the window's picture
        // is a pixmap of ours (CreateNativeCairoSurface), and what comes to
        // light is copied from it. The server's own copy did not reach the
        // screen while a screen saver window was up, any program's - a
        // locker's, too - and the window stood still until the next input.
        unsigned long valueMask = CWColormap | CWEventMask;

        // The tooltip's own window: override-redirect, so no window manager
        // frames, places or focuses it - it is put exactly where asked, and
        // mapped raised it is above every managed window, the desktop's
        // windows included. It needs no keys, focus or pointer events: only
        // exposure and its size.
        if (config_.type == WindowType::Tooltip) {
            attrs.override_redirect = True;
            attrs.save_under = True;
            attrs.event_mask = ExposureMask | StructureNotifyMask;
            valueMask |= CWOverrideRedirect | CWSaveUnder;
        }
        // A popup's own window: the same, but it takes the pointer, which the
        // application hands to the window the popup belongs to. The keys stay
        // with that window, which keeps the focus - except where the focus
        // follows the pointer (no window manager: X's PointerRoot), where a
        // key pressed over the popup goes to this window. Unselected, X passed
        // it on to the root and nobody had it: Escape did not close a menu.
        // Selected, the application hands it on like the pointer.
        // A popup that stays open, a dock, is the window manager's instead: it
        // keeps a dock over the other windows but under a fullscreen one.
        if (config_.type == WindowType::Popup) {
            attrs.override_redirect = IsDock() ? False : True;
            attrs.save_under = IsDock() ? False : True;
            attrs.event_mask = ExposureMask | StructureNotifyMask | ButtonPressMask | ButtonReleaseMask |
                               PointerMotionMask | EnterWindowMask | LeaveWindowMask | KeyPressMask |
                               KeyReleaseMask;
            valueMask |= CWOverrideRedirect | CWSaveUnder;
        }

        if (IsDock()) FindAlphaVisual(display, screen);
        if (alphaVisual) {
            visual = alphaVisual;
            attrs.colormap = alphaColormap;
            // Of another depth than the root window: without a border pixel
            // of its own the server refuses the window.
            attrs.border_pixel = 0;
            attrs.background_pixel = 0;
            valueMask |= CWBorderPixel | CWBackPixel;
        }

        // Seed the device scale for the monitor this window opens on. X11 window
        // sizes/positions are in PHYSICAL px, so the client area must be created
        // at logical × deviceScale to appear the correct size on a HiDPI display.
        RefreshDeviceScale();
        const int physW = LogicalToPhysical(config_.width);
        const int physH = LogicalToPhysical(config_.height);

        debugOutput << "UltraCanvas Linux: Creating X11 window with dimensions: "
                  << config_.width << "x" << config_.height << " (logical) -> "
                  << physW << "x" << physH << " px @ " << deviceScale << "x"
                  << " at position: " << config_.x << "," << config_.y << std::endl;

        xWindow = XCreateWindow(
                display, rootWindow,
                config_.x, config_.y,
                physW, physH,
                0, // border width
                alphaVisual ? 32 : application->GetDepth(),
                InputOutput,
                visual,
                valueMask,
                &attrs
        );

        XSync(display, False);

        if (xWindow == 0) {
            debugOutput << "UltraCanvas Linux: XCreateWindow failed" << std::endl;
            return false;
        }

        debugOutput << "UltraCanvas Linux: X11 window created with ID: " << xWindow << std::endl;

        // An explicit initial position from the config counts as programmatic
        // placement and must be honored by the WM (USPosition in SetWindowHints).
        if (config_.x >= 0 && config_.y >= 0) {
            hasExplicitPosition = true;
        }

        SetWindowTitle(config_.title);
        SetWindowHints();

        // WM_CLASS: the application's name, which is what a taskbar (ours,
        // or any other desktop's) matches against StartupWMClass= to find the
        // application's desktop entry and icon. The instance is the lower-case
        // form, as the convention has it; the class the name as given.
        {
            std::string className = application->GetAppName();
            if (className.empty()) className = "UltraCanvas";
            std::string instanceName = className;
            std::transform(instanceName.begin(), instanceName.end(), instanceName.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            XClassHint* classHint = XAllocClassHint();
            if (classHint) {
                classHint->res_name = const_cast<char*>(instanceName.c_str());
                classHint->res_class = const_cast<char*>(className.c_str());
                XSetClassHint(display, xWindow, classHint);
                XFree(classHint);
            }
        }

        // Tell the WM this is a dialog so it stacks and places it like one.
        if (config_.type == WindowType::Dialog) {
            Atom windowTypeAtom = XInternAtom(display, "_NET_WM_WINDOW_TYPE", False);
            Atom dialogTypeAtom = XInternAtom(display, "_NET_WM_WINDOW_TYPE_DIALOG", False);
            XChangeProperty(display, xWindow, windowTypeAtom, XA_ATOM, 32,
                            PropModeReplace,
                            reinterpret_cast<unsigned char*>(&dialogTypeAtom), 1);
        }
        if (config_.parentWindow) {
            SetTransientParent(config_.parentWindow);
        }

        // The desktop window: typed so the manager keeps it at the bottom of
        // the stack, on every desktop and out of the taskbar, and undecorated
        // like a borderless window below.
        if (config_.type == WindowType::Desktop) {
            Atom windowTypeAtom = XInternAtom(display, "_NET_WM_WINDOW_TYPE", False);
            Atom desktopTypeAtom = XInternAtom(display, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
            XChangeProperty(display, xWindow, windowTypeAtom, XA_ATOM, 32,
                            PropModeReplace,
                            reinterpret_cast<unsigned char*>(&desktopTypeAtom), 1);
            Atom stateAtom = XInternAtom(display, "_NET_WM_STATE", False);
            Atom states[4] = {
                XInternAtom(display, "_NET_WM_STATE_SKIP_TASKBAR", False),
                XInternAtom(display, "_NET_WM_STATE_SKIP_PAGER", False),
                XInternAtom(display, "_NET_WM_STATE_STICKY", False),
                XInternAtom(display, "_NET_WM_STATE_BELOW", False),
            };
            XChangeProperty(display, xWindow, stateAtom, XA_ATOM, 32,
                            PropModeReplace,
                            reinterpret_cast<unsigned char*>(states), 4);
        }

        // A notification (a toast): typed so the manager stacks it above the
        // other windows and leaves it out of taskbars and pagers, on every
        // desktop, and with the input hint off so it never takes the focus
        // from what the user is typing into. Undecorated, like a borderless
        // window below. Where no manager runs, a freshly mapped window is on
        // top anyway.
        if (config_.type == WindowType::Notification) {
            Atom windowTypeAtom = XInternAtom(display, "_NET_WM_WINDOW_TYPE", False);
            Atom notificationTypeAtom = XInternAtom(display, "_NET_WM_WINDOW_TYPE_NOTIFICATION", False);
            XChangeProperty(display, xWindow, windowTypeAtom, XA_ATOM, 32,
                            PropModeReplace,
                            reinterpret_cast<unsigned char*>(&notificationTypeAtom), 1);
            Atom stateAtom = XInternAtom(display, "_NET_WM_STATE", False);
            Atom states[4] = {
                XInternAtom(display, "_NET_WM_STATE_ABOVE", False),
                XInternAtom(display, "_NET_WM_STATE_STICKY", False),
                XInternAtom(display, "_NET_WM_STATE_SKIP_TASKBAR", False),
                XInternAtom(display, "_NET_WM_STATE_SKIP_PAGER", False),
            };
            XChangeProperty(display, xWindow, stateAtom, XA_ATOM, 32,
                            PropModeReplace,
                            reinterpret_cast<unsigned char*>(states), 4);
            XWMHints* wmHints = XAllocWMHints();
            if (wmHints) {
                wmHints->flags = InputHint;
                wmHints->input = False;
                XSetWMHints(display, xWindow, wmHints);
                XFree(wmHints);
            }
        }

        // The tooltip's own window: typed for a compositing manager (which
        // may give it a shadow), and with an empty input shape, so the pointer
        // goes through it to the window beneath - a tooltip that came under
        // the pointer would otherwise take it from the element it describes.
        if (config_.type == WindowType::Tooltip) {
            Atom windowTypeAtom = XInternAtom(display, "_NET_WM_WINDOW_TYPE", False);
            Atom tooltipTypeAtom = XInternAtom(display, "_NET_WM_WINDOW_TYPE_TOOLTIP", False);
            XChangeProperty(display, xWindow, windowTypeAtom, XA_ATOM, 32,
                            PropModeReplace,
                            reinterpret_cast<unsigned char*>(&tooltipTypeAtom), 1);
            int shapeEvent = 0, shapeError = 0;
            if (XShapeQueryExtension(display, &shapeEvent, &shapeError)) {
                XShapeCombineRectangles(display, xWindow, ShapeInput, 0, 0, nullptr, 0, ShapeSet, Unsorted);
            }
            XWMHints* wmHints = XAllocWMHints();
            if (wmHints) {
                wmHints->flags = InputHint;
                wmHints->input = False;
                XSetWMHints(display, xWindow, wmHints);
                XFree(wmHints);
            }
        }

        // A popup's own window: typed for a compositing manager.
        // A dock's: typed so the manager keeps it over the windows, on every
        // desktop and out of the taskbars.
        if (config_.type == WindowType::Popup) {
            Atom windowTypeAtom = XInternAtom(display, "_NET_WM_WINDOW_TYPE", False);
            Atom popupTypeAtom = XInternAtom(display, IsDock() ? "_NET_WM_WINDOW_TYPE_DOCK"
                                                               : "_NET_WM_WINDOW_TYPE_POPUP_MENU", False);
            XChangeProperty(display, xWindow, windowTypeAtom, XA_ATOM, 32,
                            PropModeReplace,
                            reinterpret_cast<unsigned char*>(&popupTypeAtom), 1);
            if (IsDock()) {
                Atom stateAtom = XInternAtom(display, "_NET_WM_STATE", False);
                Atom states[3] = {
                    XInternAtom(display, "_NET_WM_STATE_STICKY", False),
                    XInternAtom(display, "_NET_WM_STATE_SKIP_TASKBAR", False),
                    XInternAtom(display, "_NET_WM_STATE_SKIP_PAGER", False),
                };
                XChangeProperty(display, xWindow, stateAtom, XA_ATOM, 32,
                                PropModeReplace,
                                reinterpret_cast<unsigned char*>(states), 3);
            }
            XWMHints* wmHints = XAllocWMHints();
            if (wmHints) {
                wmHints->flags = InputHint;
                wmHints->input = False;
                XSetWMHints(display, xWindow, wmHints);
                XFree(wmHints);
            }
        }

        // Kept above the other windows (_NET_WM_STATE_ABOVE, set before the
        // map so the manager applies it as the window appears): a recording
        // bar, a floating palette. A notification has it already, with its
        // other states; a desktop window is kept below by its type.
        if ((config_.alwaysOnTop || config_.type == WindowType::SessionLock) &&
            config_.type != WindowType::Notification && config_.type != WindowType::Desktop) {
            Atom stateAtom = XInternAtom(display, "_NET_WM_STATE", False);
            Atom above = XInternAtom(display, "_NET_WM_STATE_ABOVE", False);
            XChangeProperty(display, xWindow, stateAtom, XA_ATOM, 32, PropModeAppend,
                            reinterpret_cast<unsigned char*>(&above), 1);
        }

        // Apply borderless style if requested (remove window decorations)
        if (config_.type == WindowType::Borderless || config_.type == WindowType::Desktop || IsDock() ||
            config_.type == WindowType::Notification || config_.type == WindowType::SessionLock) {
            struct {
                unsigned long flags;
                unsigned long functions;
                unsigned long decorations;
                long inputMode;
                unsigned long status;
            } motifHints = {2, 0, 0, 0, 0};  // flags=MWM_HINTS_DECORATIONS, decorations=0

            Atom motifWmHints = XInternAtom(display, "_MOTIF_WM_HINTS", False);
            XChangeProperty(display, xWindow, motifWmHints, motifWmHints, 32,
                            PropModeReplace,
                            reinterpret_cast<unsigned char*>(&motifHints), 5);
        }

        // Set WM protocols
        Atom wmDeleteWindow = XInternAtom(display, "WM_DELETE_WINDOW", False);
        if (wmDeleteWindow != None) {
            XSetWMProtocols(display, xWindow, &wmDeleteWindow, 1);
        }

        // Initialize XDnD drag-and-drop support
        dragDropHandler.Initialize(display, xWindow);

        // Wire XDnD callbacks to dispatch UCEvents
        dragDropHandler.onFileDrop = [this](const std::vector<std::string>& paths, int x, int y) {
            UCEvent event;
            event.type = UCEventType::Drop;
            event.targetWindow = GetWindowWeakPtr();
            event.nativeWindowHandle = xWindow;
            // XDnD coords arrive in PHYSICAL px; convert to LOGICAL.
            event.pointerWindow = PhysicalToLogical(Point2Di{ x, y });
            event.pointer = event.pointerWindow;
            event.droppedFiles = paths;
            event.dragMimeType = "text/uri-list";
            // Join paths for legacy dragData compatibility
            std::string joined;
            for (const auto& p : paths) {
                if (!joined.empty()) joined += "\n";
                joined += p;
            }
            event.dragData = joined;
            UltraCanvasApplication::GetInstance()->PushEvent(event);
        };

        // A Save dialog's file icon dropped here: the element under the
        // pointer names the folder, before the source is answered.
        dragDropHandler.onSaveDrop = [this](const std::string& name, int x, int y) {
            return DeliverSaveDrop(name, PhysicalToLogical(Point2Di{ x, y }));
        };

        dragDropHandler.onDragEnter = [this](int x, int y) {
            UCEvent event;
            event.type = UCEventType::DragEnter;
            event.targetWindow = GetWindowWeakPtr();
            event.nativeWindowHandle = xWindow;
            // XDnD coords arrive in PHYSICAL px; convert to LOGICAL.
            event.pointerWindow = PhysicalToLogical(Point2Di{ x, y });
            event.pointer = event.pointerWindow;
            if (dragDropHandler.IsSaveDrag()) {
                // A Save dialog's file icon: no files, its name.
                event.dragMimeType = UltraCanvasFileDragIcon::kDragMimeType;
                event.dragData = dragDropHandler.GetSaveDragName();
            }
            UltraCanvasApplication::GetInstance()->PushEvent(event);
        };

        dragDropHandler.onDragLeave = [this](int x, int y) {
            UCEvent event;
            event.type = UCEventType::DragLeave;
            event.targetWindow = GetWindowWeakPtr();
            event.nativeWindowHandle = xWindow;
            // XDnD coords arrive in PHYSICAL px; convert to LOGICAL.
            event.pointerWindow = PhysicalToLogical(Point2Di{ x, y });
            event.pointer = event.pointerWindow;
            UltraCanvasApplication::GetInstance()->PushEvent(event);
        };

        dragDropHandler.onDragOver = [this](int x, int y) {
            UCEvent event;
            event.type = UCEventType::DragOver;
            event.targetWindow = GetWindowWeakPtr();
            event.nativeWindowHandle = xWindow;
            // XDnD coords arrive in PHYSICAL px; convert to LOGICAL.
            event.pointerWindow = PhysicalToLogical(Point2Di{ x, y });
            event.pointer = event.pointerWindow;
            if (dragDropHandler.IsSaveDrag()) {
                // A Save dialog's file icon: no files, its name.
                event.dragMimeType = UltraCanvasFileDragIcon::kDragMimeType;
                event.dragData = dragDropHandler.GetSaveDragName();
            }
            UltraCanvasApplication::GetInstance()->PushEvent(event);
        };        
        XSync(display, False);
        return true;
    }

    bool UltraCanvasLinuxWindow::CreateNativeCairoSurface() {
        auto application = UltraCanvasApplication::GetInstance();
        if (!application || !application->GetDisplay() || xWindow == 0) {
            debugOutput << "UltraCanvas Linux: Cannot create Cairo surface - invalid state" << std::endl;
            return false;
        }

        Display* display = application->GetDisplay();
        Visual* visual = alphaVisual ? alphaVisual : application->GetVisual();

        // The X window is sized in PHYSICAL px (logical × deviceScale); the
        // picture and its xlib surface must match it.
        const int physW = std::max(1, LogicalToPhysical(config_.width));
        const int physH = std::max(1, LogicalToPhysical(config_.height));

        // The window's picture: a pixmap on the X server the frames are put
        // together in, as the other platforms do in memory. The window itself
        // would show a frame half done, and could not be read back where
        // another window covers it (GetPixelColor). Black until something is
        // drawn: the server hands out a pixmap with whatever was in it.
        picture = XCreatePixmap(display, xWindow, static_cast<unsigned>(physW), static_cast<unsigned>(physH),
                                static_cast<unsigned>(alphaVisual ? 32 : application->GetDepth()));
        pictureWidth = physW;
        pictureHeight = physH;
        pictureDrawn = false;
        if (!pictureGC) {
            // Without graphics exposures: every copy would send an event back
            XGCValues values;
            memset(&values, 0, sizeof(values));
            values.graphics_exposures = False;
            values.foreground = alphaVisual ? 0 : BlackPixel(display, application->GetScreen());
            pictureGC = XCreateGC(display, picture, GCGraphicsExposures | GCForeground, &values);
        }
        XFillRectangle(display, picture, pictureGC, 0, 0, static_cast<unsigned>(physW), static_cast<unsigned>(physH));

        nativeSurface = cairo_xlib_surface_create(
                display, picture, visual,
                physW, physH
        );

        if (!nativeSurface) {
            debugOutput << "UltraCanvas Linux: cairo_xlib_surface_create failed" << std::endl;
            FreePicture(picture);
            return false;
        }

        // Tell Cairo 1 user unit = deviceScale device px; UI keeps drawing in
        // logical coordinates while Cairo rasterizes onto the larger pixel grid.
        cairo_surface_set_device_scale(static_cast<cairo_surface_t *>(nativeSurface),
                                       deviceScale, deviceScale);

        // Pin the surface fallback DPI to 96 so Pango's draw-time
        // pango_cairo_update_layout() doesn't pull in the X server's reported
        // DPI (often != 96 from xdpyinfo's physical-mm calculation) and
        // resync our text layout to a different scale than Windows.
        cairo_surface_set_fallback_resolution(static_cast<cairo_surface_t *>(nativeSurface), 96.0, 96.0);

        cairo_status_t status = cairo_surface_status(static_cast<cairo_surface_t *>(nativeSurface));
        if (status != CAIRO_STATUS_SUCCESS) {
            debugOutput << "UltraCanvas Linux: Cairo surface creation failed: "
                      << cairo_status_to_string(status) << std::endl;
            cairo_surface_destroy(static_cast<cairo_surface_t *>(nativeSurface));
            nativeSurface = nullptr;
            FreePicture(picture);
            return false;
        }

        debugOutput << "UltraCanvas Linux: Cairo surface and context created successfully" << std::endl;
        return true;
    }

    void UltraCanvasLinuxWindow::FreePicture(Pixmap& pixmap) {
        auto application = UltraCanvasApplication::GetInstance();
        if (pixmap && application && application->GetDisplay()) XFreePixmap(application->GetDisplay(), pixmap);
        pixmap = 0;
    }

    void UltraCanvasLinuxWindow::CopyPictureToWindow(int x, int y, int width, int height) {
        auto application = UltraCanvasApplication::GetInstance();
        Display* display = application ? application->GetDisplay() : nullptr;
        if (!display || !xWindow || !picture || !pictureGC || width <= 0 || height <= 0) return;
        XCopyArea(display, picture, xWindow, pictureGC, x, y, static_cast<unsigned>(width),
                  static_cast<unsigned>(height), x, y);
    }

    void UltraCanvasLinuxWindow::GetWindowCenterInRootCoords(Display* display, int& cx, int& cy) const {
        // Determine the window's current position/size in PHYSICAL root coords.
        // Prefer live geometry (robust when the window has moved between monitors);
        // fall back to config when the window doesn't exist yet, and while it
        // is hidden after SetWindowPosition: the window manager is asked for a
        // move, and answers when it likes.
        int wx = config_.x, wy = config_.y;
        int pw = LogicalToPhysical(config_.width);
        int ph = LogicalToPhysical(config_.height);
        if (xWindow != 0 && (_windowVisible || !hasExplicitPosition)) {
            Window child;
            XTranslateCoordinates(display, xWindow, DefaultRootWindow(display),
                                  0, 0, &wx, &wy, &child);
            XWindowAttributes attrs;
            if (XGetWindowAttributes(display, xWindow, &attrs)) {
                pw = attrs.width;
                ph = attrs.height;
            }
        }
        cx = wx + pw / 2;
        cy = wy + ph / 2;
    }

    float UltraCanvasLinuxWindow::QueryXRandRScaleForWindow(Display* display) const {
        if (!display) return 0.0f;
        Window root = DefaultRootWindow(display);

        int cx = 0, cy = 0;
        GetWindowCenterInRootCoords(display, cx, cy);

        int nmon = 0;
        XRRMonitorInfo* mons = XRRGetMonitors(display, root, True, &nmon);
        if (!mons || nmon <= 0) {
            if (mons) XRRFreeMonitors(mons);
            return 0.0f;
        }
        float scale = 0.0f;
        for (int i = 0; i < nmon; ++i) {
            const XRRMonitorInfo& m = mons[i];
            if (cx >= m.x && cx < m.x + m.width && cy >= m.y && cy < m.y + m.height) {
                if (m.mwidth > 0) {
                    double dpi = static_cast<double>(m.width) * 25.4 / static_cast<double>(m.mwidth);
                    if (dpi > 0.0) scale = SnapDeviceScale(static_cast<float>(dpi / 96.0));
                }
                break;
            }
        }
        XRRFreeMonitors(mons);
        return scale;
    }

    float UltraCanvasLinuxWindow::QueryNativeDeviceScale() const {
        // 1. Explicit desktop/toolkit env overrides (honored as-is, fractional OK).
        if (const char* s = getenv("GDK_SCALE")) {
            float v = 0.0f;
            if (TryParseFloat(s, v) && v > 0.0f) return v;
        }
        if (const char* s = getenv("QT_SCALE_FACTOR")) {
            float v = 0.0f;
            if (TryParseFloat(s, v) && v > 0.0f) return v;
        }

        auto* app = UltraCanvasApplication::GetInstance();
        Display* display = app ? app->GetDisplay() : nullptr;
        if (!display) return 1.0f;

        // 2. Xft.dpi from the X resource DB (what most desktops set, precise).
        if (char* rms = XResourceManagerString(display)) {
            if (XrmDatabase db = XrmGetStringDatabase(rms)) {
                char* type = nullptr;
                XrmValue val;
                float scale = 0.0f;
                if (XrmGetResource(db, "Xft.dpi", "Xft.Dpi", &type, &val) && val.addr) {
                    double dpi = 0.0;
                    if (TryParseFloat(val.addr, dpi) && dpi > 0.0) {
                        scale = static_cast<float>(dpi / 96.0);
                    }
                }
                XrmDestroyDatabase(db);
                if (scale > 0.0f) return scale;
            }
        }

        // 3. XRandR per-monitor physical DPI for the monitor under the window.
        float randrScale = QueryXRandRScaleForWindow(display);
        if (randrScale > 0.0f) return randrScale;

        // 4. Default.
        return 1.0f;
    }

    bool UltraCanvasLinuxWindow::RecreateNativeSurface() {
        std::lock_guard<std::mutex> lock(cairoMutex);

        auto old = nativeSurface;
        Pixmap oldPicture = picture;
        if (!CreateNativeCairoSurface()) {
            // Failed after the new ones took their place: the old ones go too
            if (picture != oldPicture) {
                if (old) cairo_surface_destroy(static_cast<cairo_surface_t *>(old));
                FreePicture(oldPicture);
            }
            return false;
        }
        if (old) {
            cairo_surface_destroy(static_cast<cairo_surface_t *>(old));
        }
        FreePicture(oldPicture);   // after its surface
        debugOutput << "UltraCanvasLinuxWindow::RecreateNativeSurface: rebuilt @ "
                    << deviceScale << "x" << std::endl;
        return true;
    }

    bool UltraCanvasLinuxWindow::CreateXIC() {
        xic = nullptr;
        auto application = dynamic_cast<UltraCanvasLinuxApplication*>(UltraCanvasApplication::GetInstance());
        auto xim = application->GetXIM();
        if (!xim) {
            debugOutput << "UltraCanvas: Cannot create XIC - XIM not initialized" << std::endl;
            return false;
        }

        // Query supported input styles
        XIMStyles* styles = nullptr;
        if (XGetIMValues(xim, XNQueryInputStyle, &styles, nullptr) != nullptr || !styles) {
            debugOutput << "UltraCanvas: Failed to query XIM input styles" << std::endl;
            return false;
        }

        // Find a suitable input style
        // Prefer: XIMPreeditNothing | XIMStatusNothing (simple, no on-the-spot editing)
        XIMStyle bestStyle = 0;
        XIMStyle preferredStyles[] = {
            XIMPreeditNothing | XIMStatusNothing,
            XIMPreeditNone | XIMStatusNone,
            0
        };

        for (int p = 0; preferredStyles[p] != 0; p++) {
            for (unsigned short i = 0; i < styles->count_styles; i++) {
                if (styles->supported_styles[i] == preferredStyles[p]) {
                    bestStyle = preferredStyles[p];
                    break;
                }
            }
            if (bestStyle != 0) break;
        }

        // Fallback: use the first available style
        if (bestStyle == 0 && styles->count_styles > 0) {
            bestStyle = styles->supported_styles[0];
        }

        XFree(styles);

        if (bestStyle == 0) {
            debugOutput << "UltraCanvas: No suitable XIM input style found" << std::endl;
            return false;
        }

        // Create the Input Context
        xic = XCreateIC(xim,
                           XNInputStyle, bestStyle,
                           XNClientWindow, xWindow,
                           XNFocusWindow, xWindow,
                           nullptr);

        if (!xic) {
            debugOutput << "UltraCanvas: XCreateIC() failed" << std::endl;
            return false;
        }
        activeXic = xic;

        // A second, on-the-spot context, when the input method offers it.
        if (XGetIMValues(xim, XNQueryInputStyle, &styles, nullptr) == nullptr && styles) {
            XIMStyle inlineStyle = 0;
            for (unsigned short i = 0; i < styles->count_styles && !inlineStyle; i++) {
                const XIMStyle style = styles->supported_styles[i];
                if (style == (XIMPreeditCallbacks | XIMStatusNothing) || style == (XIMPreeditCallbacks | XIMStatusNone)) {
                    inlineStyle = style;
                }
            }
            XFree(styles);
            if (inlineStyle) {
                preeditStart = {reinterpret_cast<XPointer>(this), reinterpret_cast<XIMProc>(&UltraCanvasLinuxWindow::OnPreeditStart)};
                preeditDone = {reinterpret_cast<XPointer>(this), reinterpret_cast<XIMProc>(&UltraCanvasLinuxWindow::OnPreeditDone)};
                preeditDraw = {reinterpret_cast<XPointer>(this), reinterpret_cast<XIMProc>(&UltraCanvasLinuxWindow::OnPreeditDraw)};
                preeditCaret = {reinterpret_cast<XPointer>(this), reinterpret_cast<XIMProc>(&UltraCanvasLinuxWindow::OnPreeditCaret)};
                XVaNestedList callbacks = XVaCreateNestedList(0,
                                                              XNPreeditStartCallback, &preeditStart,
                                                              XNPreeditDoneCallback, &preeditDone,
                                                              XNPreeditDrawCallback, &preeditDraw,
                                                              XNPreeditCaretCallback, &preeditCaret,
                                                              nullptr);
                xicInline = XCreateIC(xim,
                                      XNInputStyle, inlineStyle,
                                      XNClientWindow, xWindow,
                                      XNFocusWindow, xWindow,
                                      XNPreeditAttributes, callbacks,
                                      nullptr);
                XFree(callbacks);
            }
        }

        debugOutput << "UltraCanvas: XIC created for window " << xWindow << std::endl;
        return true;
    }

    void UltraCanvasLinuxWindow::DestroyXIC() {
        if (xicInline) {
            XDestroyIC(xicInline);
            xicInline = nullptr;
        }
        if (xic) {
            XDestroyIC(xic);
            xic = nullptr;
        }
        activeXic = nullptr;
    }

    XIC UltraCanvasLinuxWindow::GetXIC() const {
        XIC want = xic;
        const UltraCanvasUIElement* focused = GetFocusedElement();
        if (xicInline && focused && focused->DrawsTextComposition()) want = xicInline;
        if (want != activeXic) {
            // The focused element changed kind: the other context gets the
            // input method's attention.
            if (activeXic) XUnsetICFocus(activeXic);
            if (want) XSetICFocus(want);
            activeXic = want;
        }
        return want;
    }

    void UltraCanvasLinuxWindow::UnfocusXICs() {
        if (xic) XUnsetICFocus(xic);
        if (xicInline) XUnsetICFocus(xicInline);
    }

    // ===== ON-THE-SPOT PRE-EDIT =====

    int UltraCanvasLinuxWindow::OnPreeditStart(XIC, XPointer client, XPointer) {
        auto* window = reinterpret_cast<UltraCanvasLinuxWindow*>(client);
        window->preedit.clear();
        return -1;                            // no length limit
    }

    void UltraCanvasLinuxWindow::OnPreeditDone(XIC, XPointer client, XPointer) {
        auto* window = reinterpret_cast<UltraCanvasLinuxWindow*>(client);
        window->preedit.clear();
        window->PushComposition(0);
    }

    void UltraCanvasLinuxWindow::OnPreeditDraw(XIC, XPointer client, XPointer callData) {
        auto* window = reinterpret_cast<UltraCanvasLinuxWindow*>(client);
        auto* draw = reinterpret_cast<XIMPreeditDrawCallbackStruct*>(callData);
        if (!draw) return;
        // The new text, as code points. Multibyte text is in the locale's
        // encoding, UTF-8 for any locale an input method is used in.
        std::u32string replacement;
        if (draw->text) {
            if (draw->text->encoding_is_wchar) {
                for (unsigned short i = 0; draw->text->string.wide_char && i < draw->text->length; i++) {
                    replacement += static_cast<char32_t>(draw->text->string.wide_char[i]);
                }
            } else if (const char* bytes = draw->text->string.multi_byte) {
                const std::string utf8(bytes);
                for (size_t i = 0; i < utf8.size();) {
                    const unsigned char c = static_cast<unsigned char>(utf8[i]);
                    const int length = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
                    char32_t cp = length == 1 ? c : length == 2 ? (c & 0x1F) : length == 3 ? (c & 0x0F) : (c & 0x07);
                    for (int k = 1; k < length && i + static_cast<size_t>(k) < utf8.size(); k++) {
                        cp = (cp << 6) | (static_cast<unsigned char>(utf8[i + static_cast<size_t>(k)]) & 0x3F);
                    }
                    replacement += cp;
                    i += static_cast<size_t>(length);
                }
            }
        }
        const size_t first = std::min(static_cast<size_t>(std::max(0, draw->chg_first)), window->preedit.size());
        const size_t count = std::min(static_cast<size_t>(std::max(0, draw->chg_length)), window->preedit.size() - first);
        window->preedit.replace(first, count, replacement);
        window->PushComposition(draw->caret);
    }

    void UltraCanvasLinuxWindow::OnPreeditCaret(XIC, XPointer client, XPointer callData) {
        auto* window = reinterpret_cast<UltraCanvasLinuxWindow*>(client);
        auto* caret = reinterpret_cast<XIMPreeditCaretCallbackStruct*>(callData);
        if (!caret) return;
        if (caret->direction == XIMAbsolutePosition) {
            caret->position = std::clamp(caret->position, 0, static_cast<int>(window->preedit.size()));
            window->PushComposition(caret->position);
        }
    }

    void UltraCanvasLinuxWindow::PushComposition(int caretCharacters) {
        UCEvent event;
        event.type = UCEventType::TextComposition;
        event.nativeWindowHandle = xWindow;
        caretCharacters = std::clamp(caretCharacters, 0, static_cast<int>(preedit.size()));
        for (size_t i = 0; i < preedit.size(); i++) {
            if (static_cast<int>(i) == caretCharacters) event.compositionCursor = static_cast<int>(event.text.size());
            const char32_t cp = preedit[i];
            if (cp < 0x80) event.text += static_cast<char>(cp);
            else if (cp < 0x800) {
                event.text += static_cast<char>(0xC0 | (cp >> 6));
                event.text += static_cast<char>(0x80 | (cp & 0x3F));
            } else if (cp < 0x10000) {
                event.text += static_cast<char>(0xE0 | (cp >> 12));
                event.text += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                event.text += static_cast<char>(0x80 | (cp & 0x3F));
            } else {
                event.text += static_cast<char>(0xF0 | (cp >> 18));
                event.text += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
                event.text += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                event.text += static_cast<char>(0x80 | (cp & 0x3F));
            }
        }
        if (event.compositionCursor < 0) event.compositionCursor = static_cast<int>(event.text.size());
        if (auto* application = UltraCanvasApplication::GetInstance()) application->PushEvent(event);
    }

    void UltraCanvasLinuxWindow::DestroyNativeCairoSurface() {
        if (nativeSurface) {
            debugOutput << "UltraCanvas Linux: Destroying Cairo surface..." << std::endl;
            cairo_surface_destroy(static_cast<cairo_surface_t *>(nativeSurface));
            nativeSurface = nullptr;
        }
        FreePicture(picture);
        pictureDrawn = false;
        auto application = UltraCanvasApplication::GetInstance();
        if (pictureGC && application && application->GetDisplay()) XFreeGC(application->GetDisplay(), pictureGC);
        pictureGC = nullptr;
    }

    void UltraCanvasLinuxWindow::DestroyNative() {
        debugOutput << "UltraCanvas Linux: Destroying window..." << std::endl;

        renderContext.reset();
        DestroyNativeCairoSurface();
        dragDropHandler.Shutdown();
        auto application = UltraCanvasApplication::GetInstance();
        if (xWindow && application && application->GetDisplay()) {        
            DestroyXIC();
            debugOutput << "UltraCanvas Linux: Destroying X11 window..." << std::endl;
            XDestroyWindow(application->GetDisplay(), xWindow);
            if (alphaColormap) XFreeColormap(application->GetDisplay(), alphaColormap);
            XSync(application->GetDisplay(), False);
            xWindow = 0;
            alphaColormap = 0;
            alphaVisual = nullptr;
        }
        debugOutput << "UltraCanvas Linux: Window destroyed successfully" << std::endl;
    }


    void UltraCanvasLinuxWindow::SetWindowTitle(const std::string& title) {
        config_.title = title;

        if (xWindow != 0) {
            auto application = UltraCanvasApplication::GetInstance();
            if (!application) {
                debugOutput << "UltraCanvas Linux: Application instance not available" << std::endl;
                return;
            }

            Display* display = application->GetDisplay();
            if (!display) {
                debugOutput << "UltraCanvas Linux: Display not available" << std::endl;
                return;
            }

            // Set the window title using XStoreName
            XStoreName(display, xWindow, title.c_str());

            // Also set the _NET_WM_NAME property for modern window managers
            Atom netWmName = XInternAtom(display, "_NET_WM_NAME", False);
            Atom utf8String = XInternAtom(display, "UTF8_STRING", False);

            if (netWmName != None && utf8String != None) {
                XChangeProperty(display, xWindow, netWmName, utf8String, 8,
                                PropModeReplace,
                                reinterpret_cast<const unsigned char*>(title.c_str()),
                                title.length());
            }

            // Also set WM_NAME for compatibility with older window managers
            XTextProperty textProp;
            char *title_str = const_cast<char *>(title.c_str());
            if (XStringListToTextProperty(&title_str, 1, &textProp) != 0) {
                XSetWMName(display, xWindow, &textProp);
                XFree(textProp.value);
            }

            // CRITICAL: Flush the X11 display to ensure changes are sent to the X server
            XFlush(display);

            debugOutput << "UltraCanvas Linux: Window title set to: \"" << title << "\"" << std::endl;
        }
    }

    void UltraCanvasLinuxWindow::SetWindowIcon(const std::string& iconPath) {
        if (xWindow == 0 || iconPath.empty()) {
            return;
        }

        auto application = UltraCanvasApplication::GetInstance();
        if (!application || !application->GetDisplay()) {
            return;
        }

        // Load the icon image
        auto img = UCImageRaster::Load(iconPath, false);
        if (!img || !img->IsValid()) {
            debugOutput << "UltraCanvas Linux: Failed to load icon: " << iconPath << std::endl;
            return;
        }

        // Get pixmap at original size
        auto pixmap = img->GetPixmap();
        if (!pixmap || !pixmap->IsValid()) {
            debugOutput << "UltraCanvas Linux: Failed to create pixmap for icon" << std::endl;
            return;
        }

        int w = pixmap->GetWidth();
        int h = pixmap->GetHeight();
        uint32_t* pixels = pixmap->GetPixelData();
        if (!pixels || w <= 0 || h <= 0) {
            return;
        }

        // Build _NET_WM_ICON data: [width, height, pixel0, pixel1, ...]
        // Each element must be unsigned long (8 bytes on 64-bit systems)
        size_t dataSize = 2 + (size_t)w * h;
        std::vector<unsigned long> iconData(dataSize);
        iconData[0] = (unsigned long)w;
        iconData[1] = (unsigned long)h;

        // Cairo uses premultiplied ARGB32, _NET_WM_ICON expects non-premultiplied ARGB.
        // For icon purposes, premultiplied is close enough and widely accepted by WMs.
        for (int i = 0; i < w * h; i++) {
            iconData[2 + i] = (unsigned long)pixels[i];
        }

        Display* display = application->GetDisplay();
        Atom netWmIcon = XInternAtom(display, "_NET_WM_ICON", False);

        XChangeProperty(display, xWindow, netWmIcon, XA_CARDINAL, 32,
                        PropModeReplace,
                        reinterpret_cast<const unsigned char*>(iconData.data()),
                        dataSize);

        XFlush(display);
        debugOutput << "UltraCanvas Linux: Window icon set (" << w << "x" << h << ") from: " << iconPath << std::endl;
    }

    void UltraCanvasLinuxWindow::SetWindowSize(int width, int height) {
        config_.width = width;
        config_.height = height;

        if (_created) {
            auto application = UltraCanvasApplication::GetInstance();
            // X11 window sizes are PHYSICAL px; config_ is LOGICAL.
            XResizeWindow(application->GetDisplay(), xWindow,
                          LogicalToPhysical(width), LogicalToPhysical(height));
            // A non-resizable window pins its WM min==max size hints to config_'s
            // size (SetWindowHints). config_ was just updated above, so refresh the
            // hints to the new size — otherwise the WM clamps the XResizeWindow
            // request straight back to the old size and programmatic resizes (e.g.
            // autoResizeToContent) never take effect.
            SetWindowHints();
            _needsResize = true;
//            UpdateCairoSurface(width, height);
        } else {
            UltraCanvasWindowBase::SetSize(width, height);
        }
    }

    void UltraCanvasLinuxWindow::SetWindowPosition(int x, int y) {
        config_.x = x;
        config_.y = y;
        hasExplicitPosition = true;

        if (_created) {
            auto application = UltraCanvasApplication::GetInstance();
            XMoveWindow(application->GetDisplay(), xWindow, x, y);
            // Refresh WM_NORMAL_HINTS while the window is still unmapped so the
            // WM honors this position at map time (dialogs are positioned
            // between creation and Show()).
            if (!_windowVisible) {
                // On a monitor of another scale the size in logical pixels
                // stays, so the physical one changes with the scale.
                if (RefreshDeviceScale()) {
                    XResizeWindow(application->GetDisplay(), xWindow,
                                  LogicalToPhysical(config_.width), LogicalToPhysical(config_.height));
                    HandleDeviceScaleChange();
                }
                SetWindowHints();
            }
        }
        //UltraCanvasWindowBase::SetPosition(x, y);
    }

    void UltraCanvasLinuxWindow::SetResizable(bool resizable) {
        config_.resizable = resizable;

        if (_created) {
            SetWindowHints();
        }
    }

    // ===== WINDOW STATE MANAGEMENT =====
    void UltraCanvasLinuxWindow::Show() {
        if (!_created || _windowVisible) {
            return;
        }

        debugOutput << "UltraCanvas Linux: Showing window..." << std::endl;
        FollowRequestedScreen(true);
        auto application = UltraCanvasApplication::GetInstance();

        // The tooltip's own window is unmanaged: mapped where it was in the
        // stack it could come up under a window raised since; raised, it is
        // above them all.
        if (config_.type == WindowType::Tooltip || config_.type == WindowType::Popup) {
            XMapRaised(application->GetDisplay(), xWindow);
        } else {
            XMapWindow(application->GetDisplay(), xWindow);
        }
        XFlush(application->GetDisplay());

        if (config_.type == WindowType::Fullscreen || config_.type == WindowType::SessionLock) {
            SetFullscreen(true);
        }

        _windowVisible = true;
        HandleWindowShown();

        if (onWindowShow) {
            onWindowShow();
        }
        RequestRedraw();
    }

    void UltraCanvasLinuxWindow::Hide() {
        if (!_created || ! _windowVisible) {
            return;
        }

        debugOutput << "UltraCanvas Linux: Hiding window..." << std::endl;
        auto application = UltraCanvasApplication::GetInstance();
        if (!application || !application->GetDisplay()) {
            // The application is already gone (a window destroyed too late).
            // There is no display to unmap through, and X has dropped the
            // window with the connection; just record the state.
            _windowVisible = false;
            return;
        }
        // Withdrawn, not only unmapped: the window manager has unmapped a
        // window on another virtual desktop (or a minimized one) itself, so
        // unmapping it again tells the manager nothing, and it keeps the
        // window and maps it again with its desktop. XWithdrawWindow also
        // sends the UnmapNotify the ICCCM asks for (section 4.1.4).
        XWithdrawWindow(application->GetDisplay(), xWindow, application->GetScreen());
        XFlush(application->GetDisplay());

        _windowVisible = false;
        HandleWindowHidden();

        if (onWindowHide) {
            onWindowHide();
        }
    }

    void UltraCanvasLinuxWindow::Minimize() {
        if (!_created) {
            return;
        }
        auto application = UltraCanvasApplication::GetInstance();

        Display* display = application->GetDisplay();
        XIconifyWindow(display, xWindow, application->GetScreen());
        _state = WindowState::Minimized;
        // The WM will also send FocusOut, but notify now so the focused
        // element reacts immediately (deduplicated in the base class).
        HandleWindowHidden();
    }

    void UltraCanvasLinuxWindow::Maximize() {
        if (!_created) {
            return;
        }
        auto application = UltraCanvasApplication::GetInstance();

        Display* display = application->GetDisplay();
        Atom wmState = XInternAtom(display, "_NET_WM_STATE", False);
        Atom wmStateMaxHorz = XInternAtom(display, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
        Atom wmStateMaxVert = XInternAtom(display, "_NET_WM_STATE_MAXIMIZED_VERT", False);

        XEvent event;
        memset(&event, 0, sizeof(event));
        event.type = ClientMessage;
        event.xclient.window = xWindow;
        event.xclient.message_type = wmState;
        event.xclient.format = 32;
        event.xclient.data.l[0] = 1; // _NET_WM_STATE_ADD
        event.xclient.data.l[1] = wmStateMaxHorz;
        event.xclient.data.l[2] = wmStateMaxVert;

        XSendEvent(display, application->GetRootWindow(), False,
                   SubstructureNotifyMask | SubstructureRedirectMask, &event);

        _state = WindowState::Maximized;
    }

    void UltraCanvasLinuxWindow::Restore() {
        if (!_created) {
            return;
        }
        auto application = UltraCanvasApplication::GetInstance();

        Display* display = application->GetDisplay();

        if (_state == WindowState::Maximized) {
            Atom wmState = XInternAtom(display, "_NET_WM_STATE", False);
            Atom wmStateMaxHorz = XInternAtom(display, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
            Atom wmStateMaxVert = XInternAtom(display, "_NET_WM_STATE_MAXIMIZED_VERT", False);

            XEvent event;
            memset(&event, 0, sizeof(event));
            event.type = ClientMessage;
            event.xclient.window = xWindow;
            event.xclient.message_type = wmState;
            event.xclient.format = 32;
            event.xclient.data.l[0] = 0; // _NET_WM_STATE_REMOVE
            event.xclient.data.l[1] = wmStateMaxHorz;
            event.xclient.data.l[2] = wmStateMaxVert;

            XSendEvent(display, application->GetRootWindow(), False,
                       SubstructureNotifyMask | SubstructureRedirectMask, &event);
        } else if (_state == WindowState::Minimized) {
            XMapWindow(display, xWindow);
        }

        _state = WindowState::Normal;
    }

    void UltraCanvasLinuxWindow::SetFullscreen(bool fullscreen) {
        if (xWindow == 0) {
            return;
        }
        auto application = UltraCanvasApplication::GetInstance();

        Display* display = application->GetDisplay();
        Atom wmState = XInternAtom(display, "_NET_WM_STATE", False);
        Atom wmStateFullscreen = XInternAtom(display, "_NET_WM_STATE_FULLSCREEN", False);

        XEvent event;
        memset(&event, 0, sizeof(event));
        event.type = ClientMessage;
        event.xclient.window = xWindow;
        event.xclient.message_type = wmState;
        event.xclient.format = 32;
        event.xclient.data.l[0] = fullscreen ? 1 : 0;
        event.xclient.data.l[1] = wmStateFullscreen;

        XSendEvent(display, application->GetRootWindow(), False,
                   SubstructureNotifyMask | SubstructureRedirectMask, &event);

        _state = fullscreen ? WindowState::Fullscreen : WindowState::Normal;
    }

    void UltraCanvasLinuxWindow::SetWindowHints() {
        if (xWindow == 0) {
            return;
        }
        auto application = UltraCanvasApplication::GetInstance();
        Display* display = application->GetDisplay();

        XSizeHints hints;
        memset(&hints, 0, sizeof(hints));

        hints.flags = PMinSize | PMaxSize;

        // A programmatically chosen position (e.g. a dialog centered on its
        // parent's monitor) must be exported via USPosition, otherwise the WM
        // is free to ignore it at map time and apply its own placement policy
        // (typically dropping the window on a different monitor).
        if (hasExplicitPosition) {
            hints.flags |= USPosition;
            hints.x = config_.x;
            hints.y = config_.y;
        }

        // WM size hints are enforced in PHYSICAL px; config limits are LOGICAL.
        if (config_.resizable) {
            hints.min_width  = LogicalToPhysical(config_.minWidth  > 0 ? config_.minWidth  : 100);
            hints.min_height = LogicalToPhysical(config_.minHeight > 0 ? config_.minHeight : 100);
            hints.max_width  = LogicalToPhysical(config_.maxWidth  > 0 ? config_.maxWidth  : 4096);
            hints.max_height = LogicalToPhysical(config_.maxHeight > 0 ? config_.maxHeight : 4096);
        } else {
            hints.min_width = hints.max_width = LogicalToPhysical(config_.width);
            hints.min_height = hints.max_height = LogicalToPhysical(config_.height);
        }

        XSetWMNormalHints(display, xWindow, &hints);
    }

    namespace {
        // One CARDINAL of a window's property (EWMH's desktop numbers), or
        // `fallback` where the property is not set - no window manager, or
        // a window the manager does not manage (not mapped, a popup).
        long ReadCardinal(Display* display, Window window, const char* name, long fallback) {
            Atom type = 0;
            int format = 0;
            unsigned long count = 0, left = 0;
            unsigned char* data = nullptr;
            long value = fallback;
            if (XGetWindowProperty(display, window, XInternAtom(display, name, False), 0, 1, False, XA_CARDINAL,
                                   &type, &format, &count, &left, &data) == 0 && data) {
                // Format 32 arrives as longs, whatever a long's size.
                if (type == XA_CARDINAL && format == 32 && count >= 1) value = *reinterpret_cast<long*>(data);
                XFree(data);
            }
            return value;
        }

        // _NET_WM_DESKTOP's "on every desktop".
        constexpr long kEveryDesktop = 0xFFFFFFFFL;

        // The desktop a managed window lies on and the one in view, where
        // the two differ; false when they are the same, the window is on
        // every desktop, or the manager names neither.
        bool OnAnotherDesktop(Display* display, Window window, long& current) {
            const long mine = ReadCardinal(display, window, "_NET_WM_DESKTOP", -1);
            if (mine < 0 || (mine & kEveryDesktop) == kEveryDesktop) return false;
            current = ReadCardinal(display, DefaultRootWindow(display), "_NET_CURRENT_DESKTOP", -1);
            return current >= 0 && current != mine;
        }
    }

    bool UltraCanvasLinuxWindow::IsOnCurrentDesktop() const {
        auto* application = UltraCanvasApplication::GetInstance();
        Display* display = application ? application->GetDisplay() : nullptr;
        if (xWindow == 0 || !display) return true;
        long current = -1;
        return !OnAnotherDesktop(display, xWindow, current);
    }

    bool UltraCanvasLinuxWindow::MoveToCurrentDesktop() {
        auto* application = UltraCanvasApplication::GetInstance();
        Display* display = application ? application->GetDisplay() : nullptr;
        if (xWindow == 0 || !display) return false;

        // The window this one belongs to first: a dialog brought over alone
        // would leave its parent behind on managers that move a window's
        // dialogs with it but not the other way round. A parent on every
        // desktop (the desktop window, of its panels) stays where it is.
        bool moved = false;
        if (UltraCanvasWindowBase* parent = GetParentWindow()) {
            if (parent != this) moved = parent->MoveToCurrentDesktop();
        }

        long current = -1;
        if (!OnAnotherDesktop(display, xWindow, current)) return moved;

        XEvent event;
        std::memset(&event, 0, sizeof(event));
        event.xclient.type = ClientMessage;
        event.xclient.message_type = XInternAtom(display, "_NET_WM_DESKTOP", False);
        event.xclient.display = display;
        event.xclient.window = xWindow;
        event.xclient.format = 32;
        event.xclient.data.l[0] = current;
        event.xclient.data.l[1] = 1; // source indication: application
        XSendEvent(display, DefaultRootWindow(display), False,
                   SubstructureRedirectMask | SubstructureNotifyMask, &event);
        XFlush(display);
        return true;
    }

    void UltraCanvasLinuxWindow::RaiseAndFocus() {
        auto application = UltraCanvasApplication::GetInstance();
        Display* display = application->GetDisplay();
        if (xWindow == 0 || !display) {
            return;
        }

        // On the desktop in view before it is activated: asked to activate
        // a window on another virtual desktop, a manager either only marks
        // it "wants attention" there (openbox, metacity - the click that
        // asked for the window then does nothing the person can see) or
        // changes the desktop (icewm). The manager handles this request
        // before the two below, in the order they are sent.
        MoveToCurrentDesktop();
        FollowRequestedScreen(false);

        // Raised by the window itself as well: with no window manager (a
        // kiosk, a test display) the request below goes nowhere, and a
        // window keeps the place in the stack it was created in - under
        // every window made after it, mapped or not. A manager receives
        // this as a restack request and honours it as it chooses.
        XRaiseWindow(display, xWindow);

        Atom net_active = XInternAtom(display, "_NET_ACTIVE_WINDOW", False);

        XEvent event;
        std::memset(&event, 0, sizeof(event));

        event.xclient.type = ClientMessage;
        event.xclient.message_type = net_active;
        event.xclient.display = display;
        event.xclient.window = xWindow;
        event.xclient.format = 32;
        event.xclient.data.l[0] = 1; // source indication: application
        event.xclient.data.l[1] = CurrentTime;

        Window root = DefaultRootWindow(display);

        XSendEvent(
                display,
                root,
                False,
                SubstructureRedirectMask | SubstructureNotifyMask,
                &event
        );

        XFlush(display);
//        XSetInputFocus(display, xWindow, RevertToParent, CurrentTime);
    }

    void UltraCanvasLinuxWindow::RequestAttention(bool on) {
        auto application = UltraCanvasApplication::GetInstance();
        Display* display = application ? application->GetDisplay() : nullptr;
        if (xWindow == 0 || !display) return;
        if (on && IsWindowFocused()) return;
        // The urgency hint (ICCCM): what most panels and docks light up for.
        XWMHints* hints = XGetWMHints(display, xWindow);
        XWMHints fresh;
        std::memset(&fresh, 0, sizeof(fresh));
        XWMHints* h = hints ? hints : &fresh;
        if (on) h->flags |= XUrgencyHint;
        else h->flags &= ~XUrgencyHint;
        XSetWMHints(display, xWindow, h);
        if (hints) XFree(hints);
        // And the EWMH state the rest read, asked of the window manager while
        // the window is mapped (1 adds, 0 removes).
        if (_windowVisible) {
            XEvent event;
            std::memset(&event, 0, sizeof(event));
            event.xclient.type = ClientMessage;
            event.xclient.message_type = XInternAtom(display, "_NET_WM_STATE", False);
            event.xclient.display = display;
            event.xclient.window = xWindow;
            event.xclient.format = 32;
            event.xclient.data.l[0] = on ? 1 : 0;
            event.xclient.data.l[1] = static_cast<long>(XInternAtom(display, "_NET_WM_STATE_DEMANDS_ATTENTION", False));
            event.xclient.data.l[2] = 0;
            event.xclient.data.l[3] = 1; // source indication: application
            XSendEvent(display, DefaultRootWindow(display), False,
                       SubstructureRedirectMask | SubstructureNotifyMask, &event);
        }
        XFlush(display);
    }

    void UltraCanvasLinuxWindow::SetBadgeCount(int count) {
        auto application = UltraCanvasApplication::GetInstance();
        LinuxLauncherEntry::SetCount(application ? application->GetAppName() : std::string(), count);
    }

    void UltraCanvasLinuxWindow::SetAlwaysOnTop(bool onTop) {
        config_.alwaysOnTop = onTop;
        auto application = UltraCanvasApplication::GetInstance();
        Display* display = application ? application->GetDisplay() : nullptr;
        if (xWindow == 0 || !display) {
            return;
        }
        // A window whose type decides its place keeps it: the desktop below
        // everything; a notification and a lock screen above it; a tooltip
        // and a popup are not the window manager's to stack at all.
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

        Atom stateAtom = XInternAtom(display, "_NET_WM_STATE", False);
        Atom aboveAtom = XInternAtom(display, "_NET_WM_STATE_ABOVE", False);
        if (_windowVisible) {
            // Mapped, the property is the window manager's: it is asked to
            // add or remove the state (EWMH: 1 adds, 0 removes).
            XEvent event;
            std::memset(&event, 0, sizeof(event));
            event.xclient.type = ClientMessage;
            event.xclient.message_type = stateAtom;
            event.xclient.display = display;
            event.xclient.window = xWindow;
            event.xclient.format = 32;
            event.xclient.data.l[0] = onTop ? 1 : 0;
            event.xclient.data.l[1] = static_cast<long>(aboveAtom);
            event.xclient.data.l[2] = 0;
            event.xclient.data.l[3] = 1; // source indication: application
            XSendEvent(display, DefaultRootWindow(display), False,
                       SubstructureRedirectMask | SubstructureNotifyMask, &event);
        } else {
            // Not mapped, the manager reads the property when the window is
            // mapped next: the state is put there, or taken out, beside
            // whatever else the property holds.
            std::vector<Atom> states;
            Atom actualType = 0;
            int actualFormat = 0;
            unsigned long count = 0, remaining = 0;
            unsigned char* data = nullptr;
            if (XGetWindowProperty(display, xWindow, stateAtom, 0, 64, False, XA_ATOM, &actualType, &actualFormat,
                                   &count, &remaining, &data) == 0 && data) {
                if (actualType == XA_ATOM && actualFormat == 32) {
                    const Atom* atoms = reinterpret_cast<const Atom*>(data);
                    for (unsigned long i = 0; i < count; ++i) {
                        if (atoms[i] != aboveAtom) states.push_back(atoms[i]);
                    }
                }
                XFree(data);
            }
            if (onTop) states.push_back(aboveAtom);
            if (states.empty()) {
                XDeleteProperty(display, xWindow, stateAtom);
            } else {
                XChangeProperty(display, xWindow, stateAtom, XA_ATOM, 32, PropModeReplace,
                                reinterpret_cast<unsigned char*>(states.data()), static_cast<int>(states.size()));
            }
        }
        XFlush(display);
    }

    void UltraCanvasLinuxWindow::DoResizeNative() {
        // Rebuild the xlib surface at the new physical size (logical × deviceScale)
        // with the device scale re-asserted. RecreateNativeSurface() takes
        // cairoMutex internally, so do not hold it here. The new picture has
        // nothing in it yet: the frame that follows a resize shows it.
        RecreateNativeSurface();

        XFlush(UltraCanvasApplication::GetInstance()->GetDisplay());

        debugOutput << "UltraCanvasLinuxWindow::DoResizeNative: Cairo surface updated successfully" << std::endl;
    }

    void UltraCanvasLinuxWindow::InvalidateWindowNative() {
        // A frame is put together in the picture: onto the window with it
        if (!nativeSurface) return;
        cairo_surface_flush(static_cast<cairo_surface_t *>(nativeSurface));
        pictureDrawn = true;
        CopyPictureToWindow(0, 0, pictureWidth, pictureHeight);
    }

    bool UltraCanvasLinuxWindow::HandleXEvent(const XEvent& event) {
        // A part of the window came to light: its picture is there to copy it
        // from, nothing has to be drawn again. Before the first frame, and
        // between a resize and its frame, there is none: the event goes on and
        // asks for one (WindowRepaint).
        if (event.type == Expose && pictureDrawn) {
            CopyPictureToWindow(event.xexpose.x, event.xexpose.y, event.xexpose.width, event.xexpose.height);
            return true;
        }
        // An active outgoing file drag (XDnD source) consumes pointer / key
        // events and the target's XdndStatus / XdndFinished replies.
        if (dragDropHandler.HandleSourceXEvent(event)) {
            return true;
        }
        // Let the XDnD target handler process drag-and-drop events first
        if (event.type == ClientMessage || event.type == SelectionNotify) {
            if (dragDropHandler.HandleXEvent(event)) {
                return true;
            }
        }
        return false;
    }

// ===== NATIVE FILE DRAG SOURCE =====
    bool UltraCanvasLinuxWindow::StartNativeFileDrag(
            const std::vector<std::string>& filePaths,
            std::function<void(bool accepted, bool moved)> onFinished) {
        return dragDropHandler.BeginSourceDrag(filePaths, std::move(onFinished));
    }

    bool UltraCanvasLinuxWindow::StartNativeSaveDrag(
            const std::string& fileName,
            std::function<void(const std::string& folder)> onFolder) {
        return dragDropHandler.BeginSaveDrag(fileName, std::move(onFolder));
    }

// ===== ACCESSORS =====
    NativeWindowHandle UltraCanvasLinuxWindow::GetNativeHandle() const {
        return xWindow;
    }

    void UltraCanvasLinuxWindow::GetWindowPosition(int& outX, int& outY) const {
        if (!_created) {
            outX = config_.x;
            outY = config_.y;
            return;
        }
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) {
            outX = config_.x;
            outY = config_.y;
            return;
        }
        // The corner of the frame the window manager put round the window:
        // what XMoveWindow places (SetWindowPosition), and what Windows and
        // macOS answer. Without a frame it is the content's own corner
        GetContentScreenOrigin(outX, outY);
        int left = 0, top = 0;
        GetFrameInsets(left, top);
        outX -= left;
        outY -= top;
    }

    void UltraCanvasLinuxWindow::GetContentScreenOrigin(int& x, int& y) const {
        auto* app = UltraCanvasApplication::GetInstance();
        if (!_created || !app) {
            x = config_.x;
            y = config_.y;
            return;
        }
        // The live place on the screen: inside a window manager's frame the
        // window's own x and y are its place within that frame
        Window child;
        XTranslateCoordinates(app->GetDisplay(), xWindow,
                              DefaultRootWindow(app->GetDisplay()),
                              0, 0, &x, &y, &child);
    }

    void UltraCanvasLinuxWindow::GetFrameInsets(int& left, int& top) const {
        left = 0;
        top = 0;
        auto* app = UltraCanvasApplication::GetInstance();
        if (!_created || !app || !app->GetDisplay()) return;
        Display* display = app->GetDisplay();
        // left, right, top, bottom - written by the window manager once it
        // has framed the window; absent without one, or for a window it
        // does not manage (a popup, a tooltip)
        static Atom extentsAtom = XInternAtom(display, "_NET_FRAME_EXTENTS", False);
        Atom actualType = None;
        int actualFormat = 0;
        unsigned long items = 0, remaining = 0;
        unsigned char* data = nullptr;
        if (XGetWindowProperty(display, xWindow, extentsAtom, 0, 4, False, XA_CARDINAL,
                               &actualType, &actualFormat, &items, &remaining, &data) == Success && data) {
            if (actualType == XA_CARDINAL && actualFormat == 32 && items >= 4) {
                const long* extents = reinterpret_cast<const long*>(data);
                left = static_cast<int>(extents[0]);
                top = static_cast<int>(extents[2]);
            }
            XFree(data);
        }
    }

    void UltraCanvasLinuxWindow::RefreshConfigPosition() {
        if (!_created) return;
        // What a move is measured against (TellMoveWithResize)
        GetContentScreenOrigin(positionSeen_.x, positionSeen_.y);
        positionKnown_ = true;
        // A popup's and a tooltip's own window are placed by
        // SetWindowPosition, which keeps their config itself
        if (config_.type == WindowType::Popup || config_.type == WindowType::Tooltip) return;
        GetWindowPosition(config_.x, config_.y);
    }

    void UltraCanvasLinuxWindow::TellMoveWithResize() {
        if (!_created) return;
        // A move is a change of the content's place on the screen: the
        // frame's corner changes too when the window manager frames the
        // window, which is no move
        Point2Di now;
        GetContentScreenOrigin(now.x, now.y);
        // Before the window has appeared (RefreshConfigPosition, at
        // MapNotify) it has no place to have moved from
        const bool moved = positionKnown_ && now != positionSeen_;
        RefreshConfigPosition();
        if (!moved || !onWindowMove) return;
        if (config_.type == WindowType::Popup || config_.type == WindowType::Tooltip) return;
        onWindowMove(config_.x, config_.y);
    }

    void UltraCanvasLinuxWindow::GetScreenSize(int& width, int& height) const {
        auto* app = UltraCanvasApplication::GetInstance();
        if (app && app->GetDisplay()) {
            Display* display = app->GetDisplay();
            int screen = app->GetScreen();
            width = XDisplayWidth(display, screen);
            height = XDisplayHeight(display, screen);
        } else {
            width = 0;
            height = 0;
        }
    }

    void UltraCanvasLinuxWindow::GetScreenBounds(int& x, int& y, int& width, int& height) const {
        // Fallback: the whole X screen. On multi-monitor X11 this spans ALL
        // monitors, so it's only used when XRandR gives us nothing better.
        x = 0;
        y = 0;
        GetScreenSize(width, height);

        auto* app = UltraCanvasApplication::GetInstance();
        if (!app || !app->GetDisplay()) return;
        Display* display = app->GetDisplay();
        Window root = DefaultRootWindow(display);

        int nmon = 0;
        XRRMonitorInfo* mons = XRRGetMonitors(display, root, True, &nmon);
        if (!mons || nmon <= 0) {
            if (mons) XRRFreeMonitors(mons);
            return;
        }

        int cx = 0, cy = 0;
        GetWindowCenterInRootCoords(display, cx, cy);

        // The monitor containing the window's center; the primary monitor when
        // the window isn't on any (not created yet or moved off-screen).
        int chosen = -1;
        int primary = 0;
        for (int i = 0; i < nmon; ++i) {
            const XRRMonitorInfo& m = mons[i];
            if (m.primary) primary = i;
            if (cx >= m.x && cx < m.x + m.width && cy >= m.y && cy < m.y + m.height) {
                chosen = i;
                break;
            }
        }
        if (chosen < 0) chosen = primary;

        x = mons[chosen].x;
        y = mons[chosen].y;
        width = mons[chosen].width;
        height = mons[chosen].height;
        XRRFreeMonitors(mons);
    }

    void UltraCanvasLinuxWindow::SetNativeWindowShape(const std::vector<Rect2Di>& physicalRects) {
        auto* app = UltraCanvasApplication::GetInstance();
        if (xWindow == 0 || !app || !app->GetDisplay()) return;
        Display* display = app->GetDisplay();
        int shapeEvent = 0, shapeError = 0;
        if (!XShapeQueryExtension(display, &shapeEvent, &shapeError)) return;
        if (physicalRects.empty()) {
            // The whole window again
            XShapeCombineMask(display, xWindow, ShapeBounding, 0, 0, None, ShapeSet);
        } else {
            std::vector<XRectangle> rects;
            rects.reserve(physicalRects.size());
            for (const auto& r : physicalRects) {
                XRectangle xr;
                xr.x = static_cast<short>(r.x);
                xr.y = static_cast<short>(r.y);
                xr.width = static_cast<unsigned short>(std::max(0, r.width));
                xr.height = static_cast<unsigned short>(std::max(0, r.height));
                rects.push_back(xr);
            }
            XShapeCombineRectangles(display, xWindow, ShapeBounding, 0, 0, rects.data(),
                                    static_cast<int>(rects.size()), ShapeSet, Unsorted);
        }
        XFlush(display);
    }

    void UltraCanvasLinuxWindow::FindAlphaVisual(Display* display, int screen) {
        XVisualInfo wanted;
        std::memset(&wanted, 0, sizeof(wanted));
        if (alphaVisual || !XMatchVisualInfo(display, screen, 32, TrueColor, &wanted)) return;
        alphaVisual = wanted.visual;
        alphaColormap = XCreateColormap(display, RootWindow(display, screen), alphaVisual, AllocNone);
    }

    bool UltraCanvasLinuxWindow::ShowsTransparency() const {
        if (!alphaVisual) return false;
        // Asked again now and then: a compositing manager can start, and
        // stop, while the window is there.
        const auto now = std::chrono::steady_clock::now();
        if (compositorAsked.time_since_epoch().count() != 0 && now - compositorAsked < std::chrono::seconds(2)) {
            return compositorRuns;
        }
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app || !app->GetDisplay()) return compositorRuns;
        compositorAsked = now;
        const std::string selection = "_NET_WM_CM_S" + std::to_string(app->GetScreen());
        compositorRuns = XGetSelectionOwner(app->GetDisplay(), XInternAtom(app->GetDisplay(), selection.c_str(), False)) != 0;
        return compositorRuns;
    }

    void UltraCanvasLinuxWindow::SetNativeInputRegion(const std::vector<Rect2Di>& physicalRects) {
        auto* app = UltraCanvasApplication::GetInstance();
        if (xWindow == 0 || !app || !app->GetDisplay()) return;
        Display* display = app->GetDisplay();
        int shapeEvent = 0, shapeError = 0;
        if (!XShapeQueryExtension(display, &shapeEvent, &shapeError)) return;
        if (physicalRects.empty()) {
            XShapeCombineMask(display, xWindow, ShapeInput, 0, 0, 0, ShapeSet);
        } else {
            std::vector<XRectangle> rects;
            rects.reserve(physicalRects.size());
            for (const auto& r : physicalRects) {
                XRectangle xr;
                xr.x = static_cast<short>(r.x);
                xr.y = static_cast<short>(r.y);
                xr.width = static_cast<unsigned short>(std::max(0, r.width));
                xr.height = static_cast<unsigned short>(std::max(0, r.height));
                rects.push_back(xr);
            }
            XShapeCombineRectangles(display, xWindow, ShapeInput, 0, 0, rects.data(),
                                    static_cast<int>(rects.size()), ShapeSet, Unsorted);
        }
        XFlush(display);
    }

    void UltraCanvasLinuxWindow::SetTransientParent(UltraCanvasWindowBase* parent) {
        if (!parent || parent == this) return;
        UltraCanvasWindowBase::SetTransientParent(parent);

        auto* app = UltraCanvasApplication::GetInstance();
        if (xWindow == 0 || !app || !app->GetDisplay()) return;
        Window parentXWindow = static_cast<Window>(parent->GetNativeHandle());
        if (parentXWindow != 0) {
            XSetTransientForHint(app->GetDisplay(), xWindow, parentXWindow);
        }
    }

// ===== MOUSE POINTER CONTROL =====
} // namespace UltraCanvas