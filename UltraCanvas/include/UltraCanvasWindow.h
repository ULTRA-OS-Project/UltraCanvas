// include/UltraCanvasWindowBase.h
// Enhanced abstract base window interface inheriting from UltraCanvasContainer
// Version: 2.23.0 - WindowConfig::standing: a popup's window that stands above the other programs' windows;
//                  SetPopupInputRegion, ShowsTransparency, TakesInputRegion
// Version: 2.22.1 - the size a window gave itself is told from one a person gave it (_fittedFrom, _fittedTo)
// Version: 2.22.0 - MoveToScreenArea / MoveToScreenOfWindow; the first window opens on the monitor the
//                   application was started from (UltraCanvasLaunchScreen.h), SetRequestedScreen
// Version: 2.21.0 - a Standard or Dialog window made with a parentWindow and no position is centred
//                   on its parent (it opened at the platform's default, often on another monitor);
//                   CenterOnActiveWindow / FindActiveWindow for a window opened from another
// Version: 2.20.0 - RequestAttention (the taskbar button flashes, the panel marks the window, the
//                   Dock icon bounces) and SetBadgeCount (a number on the taskbar button or the Dock
//                   icon): a window that wants the person without taking the focus
// Version: 2.19.0 - IsAlive: whether a window's destruction has begun, told by the pointer alone,
//                   for an element going down with its window
// Version: 2.18.2 - GetWindowPosition and onWindowMove give the outer frame's corner on X11 as on
//                   Windows and macOS (the content's corner is GetContentScreenOrigin), and a
//                   move brings GetConfig()'s x and y along there too
// Version: 2.18.1 - onWindowMove is told a move on X11 too (TellMoveWithResize: the backend's hook,
//                   called once a resize event has been taken)
// Version: 2.18.0 - SetAlwaysOnTop: WindowConfig::alwaysOnTop changed while the window lives (a bar
//                   over the screen-area picker, which is itself kept above every window)
// Version: 2.17.0 - HandlePopupEscapeKey: Escape closes one popup per press, and its release
//                   closes nothing (it closed the next popup, a submenu's parent menu, too)
// Version: 2.16.0 - WindowType::Popup with a parentWindow is kept above that window only;
//                   PopupsAboveEveryWindow says which windows' popups have none
// Version: 2.15.0 - a popup in its own window closes when another window of the application comes to the
//                   front, and when its window is hidden or minimised (HandleWindowHidden); a menu closes
//                   when its window is moved on X11 and macOS too (ClosePopupsIfWindowMoved)
// Version: 2.14.0 - ClosePopupsOnFramePress: a press on the window's frame closes the popups that
//                   close on a click outside; MovePopupHostsWithWindow for a platform's move loop
// Version: 2.13.0 - IsOnCurrentDesktop / MoveToCurrentDesktop: a window on another virtual desktop
//                   comes to the one in view; RaiseAndFocus does that first (X11)
// Version: 2.12.4 - iOS: the UIKit backend in OS/iOS; tvOS, visionOS and watchOS stop with an #error
// Version: 2.12.3 - WindowType::Overlay documented: the screen-area picker's window, keyable above the
//                   menu bar on macOS
// Version: 2.12.2 - alwaysOnTop and SetTransientParent say what each is for: a dialog is
//                  kept above its parent, not above every application (on macOS too, as
//                  the parent's child window)
// Version: 2.12.1 - popups and the tooltip in windows of their own on macOS too; screen
//                  coordinates are top-left there as everywhere
// Version: 2.12.0 - every popup in a window of its own (WindowType::Popup) above every other
//                  window: SetPopupsInOwnWindows, GetPopupWindow, IsPopupHost,
//                  SetNativeWindowShape; FindElementAtPoint reaches a popup outside the window
// Version: 2.11.0 - WindowType::Tooltip: the tooltip manager's own window, above every other,
//                  never focused, the pointer passing through it
// Version: 2.10.0 - WindowType::SessionLock: the lock screen a program draws
// Version: 2.9.0 - UltraCanvasWindow is the Wayland backend under ULTRACANVAS_DISPLAY_WAYLAND
// Version: 2.8.0 - WindowConfig::alwaysOnTop honoured on X11 and macOS (it was Windows only)
// Version: 2.7.0 - WindowConfig::desktopArea: a Desktop window on any monitor
// Version: 2.6.0 - RefreshAfterFontChange(): lays out and draws everything again
// Version: 2.5.0 - popups composite with their alpha over the window, and a popup's
//                  drop shadow (GetPopupShadow) is painted beneath it
// Version: 2.4.1 - default bodies mark unused parameters (void): no -Wunused-parameter
// Version: 2.4.0 - popup opacity (SetPopupOpacity): a popup composited over what lies
//                  beneath it, so one can fade in or out as a whole
// Version: 2.3.0 - WindowType::Notification (a toast: above everything, never focused)
// Version: 2.2.0 - window drag overlay (content drawn above all elements)
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#pragma once

#include "UltraCanvasLaunchScreen.h"
#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasNativeHandle.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDirtyRectManager.h"
#include "UltraCanvasTimer.h"
#include <atomic>
#include <string>
#include <functional>
#include <memory>
#include <vector>
#include <unordered_set>
#include <cmath>

namespace UltraCanvas {
    class UltraCanvasWindowBase;

    // Draws window-level content above all elements (see SetDragOverlay).
    // The rectangle is the one the overlay was registered with, in window
    // coordinates; the context is the window's, untranslated.
    using WindowOverlayRenderer = std::function<void(IRenderContext* ctx,
                                                     const Rect2Di& overlayRect)>;

    // Where the time of one frame went (see onFrameRendered), in milliseconds.
    struct WindowFrameTiming {
        double layoutMs    = 0;   // measure and arrange; 0 when the layout was valid
        double paintMs     = 0;   // the elements in the dirty rectangles, and popups
        double compositeMs = 0;   // popups, caret and tooltip onto the native surface
        int    dirtyRects  = 0;   // rectangles painted in the window's content
        bool   laidOut     = false;
    };

// ===== WINDOW CONFIGURATION =====
    enum class WindowType {
        Standard, Dialog,
        // A popup's own window: the window a popup element (a menu, a
        // dropdown's list - anything opened with OpenPopup) is shown in, so
        // no other window covers it (see SetPopupsInOwnWindows). Undecorated,
        // never given the focus, and above config.parentWindow only - a
        // window put over that one covers it too (an owned window on
        // Windows, a child window on macOS) - or, with no parent, above
        // every other window (a desktop's menus, see
        // PopupsAboveEveryWindow); it takes
        // the pointer, which the window the popup belongs to receives as its
        // own. Placed where config.x / config.y say, in screen coordinates
        // (override-redirect with _NET_WM_WINDOW_TYPE_POPUP_MENU on X11;
        // WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE on Windows; on
        // Wayland a popup of config.parentWindow, or an overlay-layer surface
        // beside a desktop on the layer shell; on macOS a borderless window
        // that never becomes key, at the pop-up menu level, transparent where
        // nothing is drawn, with the system's shadow). Not an application
        // window.
        Popup,
        Tool,
        Fullscreen, Borderless,
        // Over everything, the screen-area picker's window: on macOS
        // borderless above the menu bar and the Dock, on every Space, and
        // given the keyboard, which a borderless NSWindow otherwise never is;
        // on Wayland undecorated. UltraCanvasScreenAreaPicker uses it on
        // macOS only (Borderless elsewhere).
        Overlay,
        // The desktop itself: undecorated, the size of the screen, kept below
        // every other window, on every virtual desktop and out of taskbars
        // (_NET_WM_WINDOW_TYPE_DESKTOP on X11). The window a desktop shell
        // draws its wallpaper and bars in. Where the platform has no such
        // notion it is a borderless window the size of the screen.
        Desktop,
        // A notification on screen (a toast): undecorated, kept above other
        // windows, on every virtual desktop, out of taskbars and pagers, and
        // never given the keyboard focus, so it does not interrupt typing
        // (_NET_WM_WINDOW_TYPE_NOTIFICATION with input hint off on X11;
        // WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE on Windows).
        // Placed where config.x / config.y say. Where the platform has no
        // such notion it is a borderless window.
        Notification,
        // The session's lock screen, drawn by this program: covers its
        // monitor (config.desktopArea names which, else the first), takes
        // every key, and nothing else is shown or reachable until the last
        // such window closes, which unlocks. On Wayland the compositor
        // enforces it (ext-session-lock-v1: the lock is asked for with the
        // first such window and released with the last; a compositor that
        // refuses closes them). Elsewhere a fullscreen borderless window
        // kept above every other, which the platform does not enforce.
        SessionLock,
        // A tooltip (UltraCanvasTooltipManager's own window): undecorated,
        // above every other window, never given the focus, and the pointer
        // passes through it to whatever is beneath. Placed where config.x /
        // config.y say, in screen coordinates (override-redirect with
        // _NET_WM_WINDOW_TYPE_TOOLTIP on X11; WS_EX_TOPMOST | WS_EX_NOACTIVATE
        // | WS_EX_TRANSPARENT on Windows; on Wayland a popup of
        // config.parentWindow, or a top-layer surface beside a desktop on the
        // layer shell; on macOS a borderless window that never becomes key,
        // at the pop-up menu level, ignoring the pointer, with the system's
        // shadow). Not an application window: it never keeps the
        // application running, is no jump target and is not an accessible
        // window. Where the platform cannot place one, the tooltip manager
        // draws the tooltip inside the window it belongs to instead.
        Tooltip
    };

    enum class WindowState {
        Normal, Minimized, Maximized, Fullscreen, Hidden, Closing, Closed
    };

    struct WindowConfig {
        std::string title = "UltraCanvas Window";
        int width = 800;
        int height = 600;
        int x = -1; // -1 = use system positioning
        int y = -1;

        WindowType type = WindowType::Standard;
        bool resizable = true;
        bool minimizable = true;
        bool maximizable = true;
        bool closable = true;
        // Kept above every other window, of every application:
        // _NET_WM_STATE_ABOVE on X11, WS_EX_TOPMOST on Windows, the
        // floating level on macOS. For a recording bar or a floating
        // palette; a Notification window has it anyway. Not for a dialog,
        // which belongs above its own window only: give it parentWindow
        // (or SetTransientParent) instead.
        bool alwaysOnTop = false;

        Color backgroundColor = Colors::WindowBackground;
        int minWidth = 200;
        int minHeight = 150;
        int maxWidth = -1; // -1 = no limit
        int maxHeight = -1;
        float opacity = 1.0f;

        UltraCanvasWindowBase* parentWindow = nullptr;
        bool modal = false;
        bool deleteOnClose = true;

        // Container-specific window settings
        bool enableWindowScrolling = false;
        bool autoResizeToContent = false;

        // Window icon (empty = use application default)
        std::string iconPath;

        // Window class suffix (Windows only; empty = use "Main" default class)
        // Examples: "Dialog", "Tool", "Popup"
        std::string windowClassSuffix;

        // WindowType::Popup only: the window of a popup that stays open
        // (PopupElementSettings::standing), a dock. Above the applications'
        // windows like any popup of a desktop, but as a panel is: a window
        // shown fullscreen covers it, and it is on every virtual desktop. On
        // X11 the window manager manages it (_NET_WM_WINDOW_TYPE_DOCK); on
        // Wayland it is on the layer of the panels, below the menus.
        bool standing = false;

        // WindowType::Desktop only: the part of the screen it covers, in
        // physical pixels of the whole virtual screen - one monitor of
        // UltraCanvasDesktopShell::ListScreens(), say. Empty (the default):
        // the primary monitor on Windows, the whole screen on X11. macOS has
        // no desktop window: the type is an ordinary window there and the
        // area is not used.
        Rect2Di desktopArea;
    };

    struct PopupElement {
        UltraCanvasUIElement* element;
        PopupElementSettings settings;
        UltraCanvasDirtyRectManager dirtyRectManager;
        // How opaque the popup is composited onto the window, 0..1 (see
        // UltraCanvasWindowBase::SetPopupOpacity). 1, the default, puts the
        // popup's surface over the window as it is; its transparent pixels
        // (rounded corners) show the window beneath at any opacity.
        float opacity = 1.0f;
        // The popup's drop shadow, drawn once into its own surface and
        // composited under the popup until its size or the shadow changes.
        std::shared_ptr<IRenderContext> shadowSurface;
        PopupShadow shadowDrawn;
        Size2Di shadowDrawnFor;
        // The popup's own window (WindowType::Popup) when it is shown in one
        // (see UltraCanvasWindowBase::SetPopupsInOwnWindows); null while it
        // is composited onto the window it belongs to. `hostFailed`: none
        // could be made, so it stays in the window. `hostShapeFor`: the
        // size the window's outline was last cut to the popup's for.
        std::shared_ptr<UltraCanvasWindowBase> host;
        bool hostFailed = false;
        Size2Di hostShapeFor;
        bool hostCut = false;   // the window has an outline (SetNativeWindowShape)
        // Where the popup takes the pointer (SetPopupInputRegion), in its
        // own coordinates; empty, all of it.
        std::vector<Rect2Di> inputRegion;
    };

    struct FilterFunction {
        std::string id;
        std::function<bool(const UCEvent&)> func;
    };

// ===== ENHANCED BASE WINDOW (INHERITS FROM CONTAINER) =====
    class UltraCanvasWindowBase : public UltraCanvasContainer {
    friend UltraCanvasApplicationBase;
    protected:
//        std::unique_ptr<UltraCanvasSelectiveRenderer> selectiveRenderer = nullptr;
//        bool useSelectiveRendering = false;
        WindowConfig config_;
        WindowState _state = WindowState::Normal;
        bool _created = false;
        bool _windowVisible = false;
        // RenderBeforeShow is drawing the first frame of a window not yet
        // shown (UpdateAndRender otherwise skips a hidden window).
        bool _renderingBeforeShow = false;
        bool _needsResize = false;
        bool _needsPopupGeometry = false;
        bool _needsWindowComposition = true;
        // Caret blink phase changed but no content did: restore the pixels
        // under the caret from the content surface and re-blend the caret,
        // without re-rendering any widget (see UpdateAndRender).
        bool _needsCaretComposition = false;

        // ===== AUTO-RESIZE-TO-CONTENT (config_.autoResizeToContent) =====
        // Set once the user/WM has dragged this window to a size of their own,
        // so continuous fit-to-content stops fighting the manual size.
        bool _userResized = false;
        // Set around our own SetWindowSize() call so the native resize event it
        // provokes is not mistaken for a user drag (see HandleResizeEvent).
        bool _expectProgrammaticResize = false;
        // Our last resize to the content, from and to (logical), and how often
        // it was asked for without that size having come: its reports arrive
        // late, and are no user drag either.
        Size2Di _fittedFrom{0, 0};
        Size2Di _fittedTo{0, 0};
        int _fitTries = 0;

        // Measure the window's content with unbounded space and, when
        // config_.autoResizeToContent is set, resize the window to fit it,
        // clamped to [min,max] and the current monitor. Returns true when it
        // changed the window size. See UltraCanvasWindow.cpp.
        bool MaybeResizeToContent();

        UltraCanvasDirtyRectManager dirtyRectManager;

        std::unordered_map<UCEventType, std::vector<FilterFunction>> eventFilters = {};
        bool HandleEventFilters(const UCEvent& ev);

        virtual bool CreateNative() = 0;
        virtual void DestroyNative() = 0;
        virtual void DoResizeNative() = 0;


        std::list<PopupElement> popupElements = {};
        // An Escape press closed a popup: its release is taken too (HandlePopupEscapeKey).
        bool escapePressClosedPopup = false;

        // Drag overlay (see SetDragOverlay): drawn after the element tree of
        // every dirty rectangle it touches. The owner pointer is only ever
        // compared, never dereferenced.
        UltraCanvasUIElement* dragOverlayOwner = nullptr;
        Rect2Di dragOverlayRect;
        WindowOverlayRenderer dragOverlayRenderer;

        UltraCanvasUIElement* _focusedElement = nullptr;  // Current focused element in this window

        // True while _focusedElement has been sent FocusGained more recently
        // than FocusLost. Lets window activate/deactivate and hide/show paths
        // notify the focused element exactly once, whichever fires first
        // (native focus events, synthetic focus switches, programmatic
        // Show/Hide/Minimize).
        bool _focusedElementNotifiedActive = false;

        // Send FocusGained/FocusLost to the focused element when this window's
        // activation state changes, WITHOUT clearing _focusedElement — so
        // keyboard focus returns to the same element (and its caret comes
        // back) when the window is activated again.
        void NotifyFocusedElementWindowActive(bool active);

        // Called by platform Show()/Hide()/Minimize() implementations so the
        // focused element learns about visibility-driven focus changes even
        // when the native focus notification is late or absent.
        void HandleWindowShown();
        void HandleWindowHidden();

        UCMouseCursor currentMouseCursor = UCMouseCursor::Default;

        // ===== BUSY POINTER STATE =====
        UCMouseCursor busyPointerShape = UCMouseCursor::AppStarting;
        TimerId busyPointerDelayTimer = InvalidTimerId;
        TimerId busyPointerHoldTimer = InvalidTimerId;
        bool busyPointerVisible = false;
        // Timers outlive the window they were armed from when it closes while
        // a launch is still pending: the callbacks check this flag before they
        // touch the window, exactly as the filer's background probes do.
        std::shared_ptr<std::atomic<bool>> busyPointerAlive =
                std::make_shared<std::atomic<bool>>(true);
        void CancelBusyPointerTimers();
        void ShowBusyPointerNow(int holdMs);

        NativeSurfacePtr nativeSurface = nullptr;

        // ===== HIDPI / DPI-AWARE SCALING =====
        // Logical→physical multiplier for the display this window is on.
        // 1.0 = standard, 2.0 = Retina/200%, 1.5 = 150%, etc. config_.width/height
        // stay LOGICAL on every platform; nativeSurface + all renderContexts are
        // built at PHYSICAL px (logical × deviceScale) via cairo device scale.
        float deviceScale = 1.0f;

        // OS override: query the live native backing scale for this window
        // (macOS: [nsWindow backingScaleFactor]; Windows: GetDpiForWindow()/96;
        // Linux: env / Xft.dpi / XRandR per-monitor DPI). Default 1.0 keeps
        // non-HiDPI back-ends correct.
        virtual float QueryNativeDeviceScale() const { return 1.0f; }

        // OS override: (re)build nativeSurface at the current deviceScale (physical
        // pixel dimensions + cairo_surface_set_device_scale). Returns false on
        // failure. Called by DoResizeNative() and HandleDeviceScaleChange().
        virtual bool RecreateNativeSurface() = 0;

    public:
        // Window-specific callbacks
        std::function<bool()> onWindowClosing;
        std::function<void()> onWindowClosed;
        std::function<void(int, int)> onWindowResize;
        // The window was moved, by the person or by the program: its new
        // position as GetWindowPosition gives it - the outer frame's corner,
        // which GetConfig()'s x and y hold by then. Not on Wayland, where a
        // window is not told where it is
        std::function<void(int, int)> onWindowMove;
        std::function<void()> onWindowFocus;
        std::function<void()> onWindowBlur;
        std::function<void()> onWindowMinimize;
        std::function<void()> onWindowMaximize;
        std::function<void()> onWindowRestore;
        std::function<void()> onWindowShow;
        std::function<void()> onWindowHide;
        // After every frame that laid out or painted anything: how long its
        // layout, painting and compositing took. For finding a slow frame - a
        // window that stays blank at start, or a view that is slow to appear;
        // nothing is timed while it is unset.
        std::function<void(const WindowFrameTiming&)> onFrameRendered;

        // ===== CONSTRUCTOR & DESTRUCTOR =====
        UltraCanvasWindowBase();
        virtual ~UltraCanvasWindowBase();

        NativeSurfacePtr GetNativeSurface() { return nativeSurface; };

        // ===== HIDPI / DPI-AWARE SCALING (shared) =====
        // Current logical→physical multiplier for this window's display.
        float GetDeviceScale() const { return deviceScale; }

        // Re-read the native scale via QueryNativeDeviceScale(); store it when
        // valid (>0); returns true when it changed from the previous value.
        bool RefreshDeviceScale();

        // Shared DPI-change orchestration: rebuilds nativeSurface, renderContext,
        // and popup/tooltip contexts at the new deviceScale, then re-lays-out and
        // repaints. Call after RefreshDeviceScale() reports a change.
        void HandleDeviceScaleChange();

        // Logical <-> physical pixel conversions using deviceScale. Round (not
        // truncate) so fractional scales map back cleanly.
        int LogicalToPhysical(int v) const { return static_cast<int>(std::lround(v * deviceScale)); }
        int PhysicalToLogical(int v) const {
            return static_cast<int>(std::lround(v / (deviceScale > 0.0f ? deviceScale : 1.0f)));
        }
        Size2Di  LogicalToPhysical(const Size2Di& s)  const { return { LogicalToPhysical(s.width),  LogicalToPhysical(s.height) }; }
        Size2Di  PhysicalToLogical(const Size2Di& s)  const { return { PhysicalToLogical(s.width),  PhysicalToLogical(s.height) }; }
        Point2Di PhysicalToLogical(const Point2Di& p) const { return { PhysicalToLogical(p.x),      PhysicalToLogical(p.y) }; }
        Point2Di LogicalToPhysical(const Point2Di& p) const { return { LogicalToPhysical(p.x),      LogicalToPhysical(p.y) }; }

        // Weak reference to this window as UltraCanvasWindowBase. Returns an empty
        // weak_ptr when the window is not (yet) owned by a shared_ptr. Used to store
        // non-owning references (event.targetWindow, application focusedWindow) that
        // must not dangle when the window is destroyed.
        std::weak_ptr<UltraCanvasWindowBase> GetWindowWeakPtr() {
            return std::static_pointer_cast<UltraCanvasWindowBase>(weak_from_this().lock());
        }

        // Window lifecycle
        bool Create(const WindowConfig& config);
        virtual bool Create();
        virtual bool Close();
        virtual void PerformClose();

        UCMouseCursor GetCurrentMouseCursor() { return currentMouseCursor; };
        bool SelectMouseCursor(UCMouseCursor ptr);
        bool SelectMouseCursor(UCMouseCursor ptr, const char* filename, int hotspotX, int hotspotY);

        // ===== BUSY POINTER =====
        // Pointer feedback for work that was started here but finishes
        // elsewhere - launching a program, handing a document to another
        // application. The shape only changes once `delayMs` has passed, so a
        // launch that is over in a blink never flickers the pointer, and it
        // goes back to normal after `holdMs` at the latest. A caller that does
        // learn when its work finished calls HideBusyPointer() instead of
        // waiting for the hold to run out. While it is up the busy shape wins
        // over the cursor of whatever element the pointer is over; the window
        // stays usable throughout.
        void ShowBusyPointer(int delayMs = kBusyPointerDelayMs,
                             int holdMs = kBusyPointerHoldMs,
                             UCMouseCursor shape = UCMouseCursor::AppStarting);
        void HideBusyPointer();
        bool IsBusyPointerVisible() const { return busyPointerVisible; }

        // Long enough that a program which opens at once is never announced,
        // short enough to answer "did my double-click arrive?".
        static constexpr int kBusyPointerDelayMs = 1000;
        // Nothing tells us when a program another process starts is on screen,
        // so the busy pointer gives up by itself.
        static constexpr int kBusyPointerHoldMs = 8000;

        // Sample the colour of the window pixel at (x, y) in LOGICAL window
        // coordinates from the window's rendered surface (the last presented
        // frame). Used by colour-picking tools (eyedropper). Returns false when
        // no surface exists or the position cannot be read.
        virtual bool GetPixelColor(int x, int y, Color& out);

        bool IsWindowVisible() { return _windowVisible; }
        virtual void Show() = 0;
        virtual void Hide() = 0;
        // Window state
        // In front of every other window, with the keyboard. A window that
        // is on another virtual desktop (workspace) than the one in view is
        // brought to this one first, with the window it belongs to: the
        // person asked for it here, and a window manager asked only to
        // activate it marks it "wants attention" where it lies, or changes
        // the desktop under them. On X11; elsewhere the system decides.
        virtual void RaiseAndFocus() = 0;
        // Kept above every other window from now on, or no longer: what
        // WindowConfig::alwaysOnTop asks for when the window is made,
        // changed while it lives - a bar that belongs over a window itself
        // kept above everything (UltraSnip's, over the screen-area picker)
        // and is an ordinary window the rest of the time. A window whose
        // type decides its place (a notification, a tooltip, a popup, a lock
        // screen, the desktop) keeps it. Windows, X11 and macOS; elsewhere
        // only GetConfig().alwaysOnTop changes. On macOS the floating level,
        // and one level above the application's WindowType::Overlay window
        // while that is on screen - read when this is called, so a bar for
        // the picker is put on top once the picker is open.
        virtual void SetAlwaysOnTop(bool onTop) { config_.alwaysOnTop = onTop; }
        // False while the window lies on another virtual desktop than the
        // one in view - shown, yet not where the person can see it. True
        // for a window on every desktop, one not shown, and wherever the
        // platform does not say (anything but X11 so far).
        virtual bool IsOnCurrentDesktop() const { return true; }
        // Brings the window to the virtual desktop in view, and the window
        // it belongs to (its parent) with it; nothing else changes - it is
        // neither raised nor focused. True when a move was asked for, false
        // when the window was there already or the platform cannot move it.
        virtual bool MoveToCurrentDesktop() { return false; }
        // Draws the person's eye to the window without taking the focus -
        // something in it wants them (a message came in): its taskbar button
        // flashes and stays lit (Windows), the panel marks it as wanting
        // attention (X11: _NET_WM_STATE_DEMANDS_ATTENTION and the urgency
        // hint), the Dock icon bounces (macOS). false ends it; activating the
        // window ends it too. Nothing while the window is the active one, and
        // nothing where the platform has no such mark.
        virtual void RequestAttention(bool on) { (void)on; }
        // A number on the window's taskbar button (Windows: an overlay badge)
        // or on the application's Dock icon (macOS) or panel / dock icon
        // (Linux: the Unity launcher API, which KDE Plasma, the GNOME Dash
        // to Dock / Ubuntu Dock, Plank and Latte show) - unread messages,
        // say; 0 takes it away. A Linux panel without that API shows
        // nothing: put the number in the title too (the title is what every
        // panel shows). Nothing elsewhere.
        virtual void SetBadgeCount(int count) { (void)count; }
        virtual void SetWindowTitle(const std::string& title) = 0;
        virtual void SetWindowIcon(const std::string& iconPath) = 0;
        virtual void SetWindowPosition(int x, int y) = 0;
        virtual void SetWindowSize(int width, int height) = 0;

        // Window operations
        virtual void Minimize() = 0;
        virtual void Maximize() = 0;
        virtual void Restore() = 0;
        virtual void SetFullscreen(bool fullscreen) = 0;
        virtual void SetResizable(bool resizable) = 0;
        virtual void GetScreenSize(int& width, int& height) const = 0;

        // Full bounds of the screen/monitor most relevant to this window (origin x/y
        // plus width/height, in the same coordinate space that SetWindowPosition uses).
        // When the native window exists, returns the monitor it currently resides on;
        // otherwise returns the primary monitor. Default implementation delegates to
        // GetScreenSize with a (0,0) origin, which is correct on single-monitor setups
        // but ignores secondary-monitor offsets — backends should override this when
        // they can query per-monitor bounds.
        virtual void GetScreenBounds(int& x, int& y, int& width, int& height) const;

// ===== FOCUS MANAGEMENT PUBLIC INTERFACE =====
        bool IsWindowFocused() const;
        // Set focus to a specific element in this window
        virtual void SetFocusedElement(UltraCanvasUIElement* element);
        // Get the currently focused element in this window
        UltraCanvasUIElement* GetFocusedElement() const { return _focusedElement; }

        // Called as an element is destroyed: every window still alive -
        // registered with the application or not (popups, tool windows) -
        // forgets it as its focused element. A window it was focused in that
        // is not the window the element names is a bookkeeping bug that would
        // have left a dangling focus pointer; it is reported on debugOutput.
        static void ForgetFocusedElement(UltraCanvasUIElement* element);

        // Whether `win` is a window whose destruction has not begun. A window
        // leaves the registry this reads as UltraCanvasWindowBase's own
        // destructor runs - after the platform window's, before the window
        // releases its elements - so an element going down with its window
        // can tell, by the pointer alone and without calling it, that what
        // GetWindow() names is half destroyed and must not be used. False for
        // null.
        static bool IsAlive(const UltraCanvasWindowBase* win);

        // Clear focus from current element
        virtual void ClearFocus();

        // Focus navigation within window
        virtual void FocusNextElement();
        virtual void FocusPreviousElement();

        // Check if this window has focus (any element focused)
        bool HasFocus() const { return _focusedElement != nullptr; }
        // Internal method for elements to request focus (called by element's SetFocus)
        virtual bool RequestElementFocus(UltraCanvasUIElement* element);

        void CleanupElementReferences(UltraCanvasUIElement* element);

        // Platform-specific
        virtual NativeWindowHandle GetNativeHandle() const = 0;
        virtual void InvalidateWindowNative() = 0;

        // ===== NATIVE FILE DRAG SOURCE =====
        // Start a native OS drag-and-drop of the given files out of this
        // window (into file managers, editors, other windows of this app,
        // ...). Must be called while a mouse button is held down — the usual
        // "pressed on an item and moved" gesture. Returns immediately; the
        // drag then runs inside the normal event loop and onFinished (when
        // given) reports the outcome: accepted = a target took the drop,
        // moved = the target chose the "move" action (it performs the file
        // operation itself; the source only needs to refresh its view).
        // Platforms without an implementation return false.
        virtual bool StartNativeFileDrag(const std::vector<std::string>& filePaths,
                                         std::function<void(bool accepted, bool moved)> onFinished = nullptr) {
            (void)filePaths; (void)onFinished;
            return false;
        }

        // ===== NATIVE SAVE DRAG =====
        // The Save dialog's file icon (UltraCanvasFileDragIcon) dragged out of
        // this window: a native drag that carries no file, only its name, and
        // asks the window it is dropped on which folder the file goes in -
        // the folder of a file display (UltraFiler's listing, the folder
        // tree) under the pointer. Same rules as StartNativeFileDrag: called
        // while the button is held, returns false where the platform has no
        // implementation. onFolder runs only when a target named a local
        // folder; a drop on anything else (or Escape) ends with no call.
        // Windows: a private clipboard format the target answers through
        // IDataObject::SetData. X11: the XDS protocol (XdndDirectSave0), so
        // other file managers that speak it name their folder too.
        virtual bool StartNativeSaveDrag(const std::string& fileName,
                                         std::function<void(const std::string& folder)> onFolder) {
            (void)fileName; (void)onFolder;
            return false;
        }

        // The target side of that drag, for the platform layer: delivers the
        // Drop to the element under `pointerWindow` (logical window
        // coordinates) at once, not through the queue, and returns the folder
        // it named (UCEvent::dropFolderReply), or "" when it named none.
        std::string DeliverSaveDrop(const std::string& fileName, const Point2Di& pointerWindow);

        // ===== DRAG OVERLAY =====
        // A small piece of content painted on top of every element of the
        // window. An element cannot paint outside its own bounds, so a widget
        // that drags something across the whole window (the filer's drag badge)
        // hands the drawing to the window instead. `windowRect` is in window
        // coordinates: it is what gets repainted when the overlay moves away
        // and what the renderer draws into. The first owner keeps the overlay
        // until it clears it, so two simultaneous gestures cannot fight over it.
        void SetDragOverlay(UltraCanvasUIElement* owner, const Rect2Di& windowRect,
                            WindowOverlayRenderer renderer);
        void ClearDragOverlay(UltraCanvasUIElement* owner);
        bool HasDragOverlay() const { return dragOverlayRenderer != nullptr; }

        // Overlay elements
        void OpenPopup(const Point2Di& pos, UltraCanvasUIElement& element, const PopupElementSettings& settings);
        bool ClosePopup(UltraCanvasUIElement& element, ClosePopupReason reason=ClosePopupReason::Manual);
        PopupElement* GetActivePopupElement();
        void CloseAllPopups();
        // The Escape key for the popups; UltraCanvasApplication hands it
        // every key of this window before any element sees it. A press
        // closes the topmost popup, if that one closes on Escape
        // (PopupElementSettings::closeByEscapeKey): one popup per press, so
        // an open submenu goes and its menu stays. Its release closes
        // nothing - not the popup under it, and not the window under the
        // last one (a window that closes on an Escape's release, as the
        // settings pages do): it is taken here too. True when the key was
        // taken.
        bool HandlePopupEscapeKey(const UCEvent& event);

        // How opaque an open popup is on screen, 0 (not seen) to 1 (the
        // default). Below 1 the popup - background, border, shadow, content,
        // all of it - is mixed with the window content and the popups beneath
        // it, so a popup can fade in or out as a whole by stepping this. Only
        // the window is composited again; the popup is not repainted, so
        // animating it is cheap. A popup takes input at any opacity. Opening
        // a popup starts it at 1. Returns false when `element` is not an open
        // popup of this window.
        bool SetPopupOpacity(UltraCanvasUIElement& element, float opacity);
        // The popup's opacity; 1 for an element that is not an open popup here.
        float GetPopupOpacity(const UltraCanvasUIElement& element) const;

        // ===== POPUPS IN WINDOWS OF THEIR OWN =====
        // Every popup is shown in a window of its own (WindowType::Popup),
        // above every other window, so no other window covers it: a menu
        // opened from the bars of a desktop, whose window is kept below all
        // others, used to go under the applications' windows. The popup
        // stays this window's in every other way - laid out, drawn, focused
        // and given the pointer here, with the pointer's position in this
        // window's coordinates - only its pixels are put on the screen in
        // its own window, cut to its outline. On by default where the
        // platform can place such a window (X11, Wayland, Windows, macOS);
        // off, and in the browser and on Android, a popup is composited onto
        // this window as before. A popup in its own window has no drop shadow
        // of its own (the system's, where it gives one: a compositing window
        // manager, macOS) and does not fade (SetPopupOpacity above 0 shows it
        // in full); it closes, if it closes on a click outside it, when focus
        // leaves the application.
        static void SetPopupsInOwnWindows(bool inOwnWindows);
        static bool GetPopupsInOwnWindows();
        // The pointer was pressed on the window's frame - its title bar or a
        // border, which the system keeps for itself - to move or size the
        // window: a click outside every popup, so the popups that close on
        // one (a menu, a dropdown's list) close now, before the window
        // moves away from under them. For the platform layer, which alone
        // sees such a press (Windows: WM_NCLBUTTONDOWN, WM_ENTERSIZEMOVE).
        void ClosePopupsOnFramePress();
        // The window `popup` is shown in: its own, or null while it is
        // composited onto this window (or is not an open popup here)
        UltraCanvasWindowBase* GetPopupWindow(const UltraCanvasUIElement& popup) const;
        // This window is a popup's own window: the window the popup belongs
        // to, and the popup it shows (null for any other window)
        bool IsPopupHost() const { return hostedPopupOwner != nullptr; }
        UltraCanvasWindowBase* GetPopupHostOwner() const { return hostedPopupOwner; }
        UltraCanvasUIElement* GetHostedPopup() const { return hostedPopup; }
        // The element at `pos` (window coordinates), as UltraCanvasContainer
        // finds it - and a popup in its own window, and what is in it, also
        // where it reaches past this window's edges
        UltraCanvasUIElement* FindElementAtPoint(const Point2Df& pos, bool interactiveElementOnly = false);

        // The window's outline on screen: only these rectangles (physical
        // pixels, relative to the window's top-left corner) are shown and
        // take the pointer; empty, the whole window. A popup's own window is
        // cut to the popup's opaque pixels, so its rounded corners show what
        // is beneath. The X11 shape extension; a window region on Windows; a
        // backend whose surface has an alpha channel (Wayland) needs none.
        virtual void SetNativeWindowShape(const std::vector<Rect2Di>& physicalRects) { (void)physicalRects; }
        // Whether the window is shown with its pixels' own transparency: a
        // Wayland surface and a macOS popup always, a dock's window on Windows
        // (a layered one), and on X11 while a compositing manager runs. A
        // popup's window without it is cut to an outline
        // (SetNativeWindowShape) instead.
        virtual bool ShowsTransparency() const {
#if defined(ULTRACANVAS_DISPLAY_WAYLAND) || defined(__APPLE__)
            return true;
#else
            return false;
#endif
        }
        // The part of the window that takes the pointer (physical pixels,
        // relative to its top-left corner); elsewhere the pointer goes to
        // what is beneath. Empty: all of it. X11's input shape, Wayland's
        // input region, a dock's layered window on Windows; on macOS the
        // transparent part of a popup's window lets the pointer through by
        // itself.
        virtual void SetNativeInputRegion(const std::vector<Rect2Di>& physicalRects) { (void)physicalRects; }
        // Whether it does: a transparent part of the window can have the
        // pointer, as SetNativeInputRegion says.
        virtual bool TakesInputRegion() const { return false; }
        // Where an open popup takes the pointer, in the popup's own
        // coordinates: a dock is made larger than it looks, for its items to
        // grow into, and the rest of it must not stop a click. For a popup
        // in a window of its own; the popup's Contains() decides for one
        // composited onto this window. Empty: all of it, as at first. False
        // when `popup` is not open here.
        bool SetPopupInputRegion(UltraCanvasUIElement& popup, const std::vector<Rect2Di>& rects);

        // event filters
        void InstallEventFilter(const std::string& uniqueFilterId, const std::function<bool(const UCEvent&)>& filterFunc, const std::vector<UCEventType>& interestedEvents);
        void UnInstallWindowEventFilter(const std::string& uniqueFilterId);

        // ===== ENHANCED WINDOW PROPERTIES =====
        std::string GetWindowTitle() const { return config_.title; }

        /// Get the actual screen position of the window in native screen
        /// coordinates: the corner of its outer frame (the title bar's), the
        /// position SetWindowPosition takes - one read here and set again
        /// leaves the window where it is. Platform backends override this to
        /// query the live geometry; the default returns the last configured
        /// position.
        virtual void GetWindowPosition(int& x, int& y) const {
            x = config_.x;
            y = config_.y;
        }

        /// Screen position, in native screen pixels, of the top-left corner of
        /// the window's CONTENT - where window coordinate (0, 0) is drawn.
        /// Differs from GetWindowPosition(), which reports the outer frame
        /// (the title bar and borders), by that frame. Screen readers and other
        /// assistive technology are told where elements are through this.
        virtual void GetContentScreenOrigin(int& x, int& y) const {
            GetWindowPosition(x, y);
        }

        void GetWindowSize(int& w, int& h) const {
            w = config_.width;
            h = config_.height;
        }

        // Window outer size in the platform's NATIVE window-geometry space —
        // the space SetWindowPosition() and GetScreenBounds() operate in. On
        // X11/Windows that is PHYSICAL px (logical × deviceScale); on macOS the
        // window geometry is in logical points, so it equals the logical size
        // (macOS overrides this). Used by the CenterOn* helpers so the size and
        // screen-origin terms are in the same units on HiDPI displays.
        virtual void GetNativeWindowSize(int& w, int& h) const {
            w = LogicalToPhysical(config_.width);
            h = LogicalToPhysical(config_.height);
        }

        void DoResize();

        bool IsCreated() const { return _created; }
        bool IsMinimized() const { return _state == WindowState::Minimized; }
        bool IsMaximized() const { return _state == WindowState::Maximized; }
        bool IsFullscreen() const { return _state == WindowState::Fullscreen; }

        UltraCanvasWindowBase* GetParentWindow();

        WindowState GetState() const { return _state; }

        const WindowConfig& GetConfig() const { return config_; }

        virtual bool OnEvent(const UCEvent& event) override;

        // derived classes may override it to render something within the dirty area
        virtual void RenderCustomContent(IRenderContext* ctx, const Rect2Di& dirtyRect) { (void)ctx; (void)dirtyRect; }

        // Adds a dirty rectangle (in window coords) to the window's render queue.
        void AddDirtyRectangle(const Rect2Di& windowRect);
        // Adds a dirty rectangle (in popup-local coords) to the named popup's queue.
        void AddPopupDirtyRect(UltraCanvasUIElement* popup, const Rect2Di& popupLocalRect);
        // The fonts available changed (the system fonts arrived after the
        // start, a font was registered): every element measures its text
        // again, and the whole window and each open popup is drawn again.
        // A new layout alone repaints nothing - only dirty rectangles are
        // drawn - so text shaped with the old fonts, a box where a character
        // had no font, stayed on screen.
        void RefreshAfterFontChange();

        void RequestPopupGeometry() { _needsPopupGeometry = true; }
        void RequestWindowComposition() { _needsWindowComposition = true; }
        void RequestCaretComposition() { _needsCaretComposition = true; }
        void UpdateAndRender();
        // Lays out and draws the window's first frame into its surface while
        // it is still hidden, so a backend's Show() puts the window on screen
        // with its content - not a surface nothing was drawn into yet (black
        // on Windows) that the event loop's first frame replaces later.
        void RenderBeforeShow();

        bool IsNeedsResize() const { return _needsResize; }

        // ===== UTILITY METHODS =====
        // Placing a window. A window that is not the application's first
        // window opens where it was asked for - over the window it came from,
        // on that window's monitor - never where the platform puts an
        // unplaced window (the primary monitor on Windows and macOS). Call
        // these after Create() and before Show(). Create() itself centres a
        // Standard or Dialog window that has a config.parentWindow and no
        // config.x / config.y on that parent; see "Windows open over the
        // window they come from" in AGENTS.md.
        void CenterOnScreen();
        void CenterOnParent(UltraCanvasWindowBase* parent);
        // The window the person is working in: the application's focused
        // window, else its first visible window that is not a dialog, tooltip
        // or popup - never `exclude`. Null when there is none.
        static UltraCanvasWindowBase* FindActiveWindow(const UltraCanvasWindowBase* exclude = nullptr);
        // Centred over FindActiveWindow() (CenterOnParent), for a window
        // opened from another whose origin the code does not hold. Sets no
        // transient parent; leaves the position alone when there is no such
        // window (the application's first window).
        void CenterOnActiveWindow();
        // Center this window on the screen/monitor that the given reference window
        // currently resides on (not centered on the reference window itself).
        // Falls back to CenterOnScreen() when referenceWindow is null.
        void CenterOnScreenOfWindow(UltraCanvasWindowBase* referenceWindow);

        // Onto another monitor, centred there: a window that is open already
        // and is asked for again from that monitor. `area` is the monitor, in
        // the units of UltraCanvasDesktopShell::ListScreens. A maximised
        // window is maximised there. False, and nothing changes, when the
        // window is on it already or is in full screen.
        bool MoveToScreenArea(const Rect2Di& area);
        // The same, onto the monitor `referenceWindow` is on.
        bool MoveToScreenOfWindow(UltraCanvasWindowBase* referenceWindow);

        // The monitor another start of this application was made from, while
        // that start's request is carried out (UltraCanvasSingleInstance sets
        // it, null ends it): a Standard window shown meanwhile opens there,
        // and with LaunchScreen::moveOpenWindow one raised moves there. The
        // backends call FollowRequestedScreen from Show and RaiseAndFocus.
        static void SetRequestedScreen(const LaunchScreen* screen);
        void FollowRequestedScreen(bool beingShown);

        // Declare this window a transient child of `parent` (dialogs, alerts).
        // Records the parent in the config; platform backends additionally tell
        // the window manager (X11 WM_TRANSIENT_FOR, the owner window on
        // Windows; on macOS a dialog becomes a child window of the parent's
        // NSWindow while both are shown, and moves with it) so the window is
        // kept above its parent - and only above it - and treated as
        // belonging to the parent's monitor.
        virtual void SetTransientParent(UltraCanvasWindowBase* parent);

        // Method chaining for fluent interface
        UltraCanvasWindowBase& Title(const std::string& title) {
            SetWindowTitle(title);
            return *this;
        }

        UltraCanvasWindowBase& Size(int w, int h) {
            SetWindowSize(w, h);
            return *this;
        }

        UltraCanvasWindowBase& Position(int x, int y) {
            SetWindowPosition(x, y);
            return *this;
        }

        // ===== DEBUG METHODS =====
        void DebugPrintElements();
        std::string GetElementTypeName(UltraCanvasUIElement* element);

    protected:
        // Centred on the monitor the application was started from, where it
        // was told one that is still there (UltraCanvasLaunchScreen.h).
        void OpenOnStartScreen();
        bool HandleWindowEvent(const UCEvent &event);
//        virtual void HandleCloseEvent();
        void HandleResizeEvent(int width, int height);
        void HandleMoveEvent(int x, int y);
        // For a backend that learns a move with the resize event (X11's
        // ConfigureNotify, a move and a resize alike): called once that
        // event has been taken, it tells onWindowMove when the window is
        // somewhere else than at the event before
        virtual void TellMoveWithResize() {}

        // ===== PROTECTED HELPER METHODS =====
        // Puts the drop shadow `pe`'s popup asks for (GetPopupShadow) on the
        // native surface under the popup at `popupPos`, at its opacity.
        void CompositePopupShadow(PopupElement& pe, const Point2Dd& popupPos);

        // ===== A POPUP'S OWN WINDOW =====
        // Set on a popup's own window: the window the popup belongs to and
        // the popup it shows
        UltraCanvasWindowBase* hostedPopupOwner = nullptr;
        UltraCanvasUIElement* hostedPopup = nullptr;
        // The window moved or changed size: its popups' windows follow
        bool _needsPopupHostSync = false;
        // Makes `pe`'s own window, where popups have one; false: it stays
        // composited onto this window
        bool CreatePopupHost(PopupElement& pe);
        // Whether `pe` is shown in a window of its own; places, sizes, shows
        // and hides that window to match the popup
        bool SyncPopupHost(PopupElement& pe);
        // Cuts the popup's window to the popup's opaque pixels
        void UpdatePopupHostShape(PopupElement& pe);
        // `pe`'s input region given to its window
        void ApplyPopupInputRegion(PopupElement& pe);
        // Lets go of `pe`'s window: hidden now, closed now or on the next
        // turn of the loop (a popup closed from a click in its own window)
        void ReleasePopupHost(PopupElement& pe, bool closeNow);
        // A popup's own window closed by someone else: the popup goes back
        // to being composited onto this window
        void ForgetPopupHost(UltraCanvasWindowBase* host);
        // Focus left the window: popups in their own windows that close on a
        // click outside them close once the focus has settled anywhere but
        // on this window or a dialog of it - another program, or another
        // window of this application
        void ClosePopupsInOwnWindowsOnBlur();
        // `other` is this window, or a dialog of it (its transient parent,
        // or its parent's, is this window)
        bool IsSelfOrDialogOfSelf(UltraCanvasWindowBase* other);
        // Whether this window's popups, in windows of their own, are kept
        // above every window (made without a parent) rather than above this
        // one only: a desktop window, kept below every other, a
        // notification, an overlay, a lock screen, or one alwaysOnTop
        bool PopupsAboveEveryWindow() const;
        // Closes the popups that close on a click outside them, the newest
        // first (only those in windows of their own with `ownWindowsOnly`)
        void ClosePopupsClosedByClickOutside(bool ownWindowsOnly);
        // The window has moved since its first open popup opened - dragged
        // by a title bar the window manager keeps to itself (X11, macOS):
        // the popups that close on a click outside close, as a press on the
        // frame closes them where the program sees it (Windows)
        void ClosePopupsIfWindowMoved();
        Point2Di _popupsOrigin;
        bool _popupsOriginKnown = false;
        // The window moved: its popups' windows are put back beside it now,
        // not at the next frame - for a platform that moves a window in a
        // loop of its own, where no frame is drawn until the move ends
        // (Windows' move and size loop)
        void MovePopupHostsWithWindow();

        virtual void RenderWindowBackground(IRenderContext* ctx) {
            (void)ctx;
            // Default implementation - clear to background color
            // OS-specific implementations can override
        }

        // ===== FOCUS UTILITY METHODS =====

        // Get all focusable elements in this window (recursive search)
        std::vector<UltraCanvasUIElement*> GetFocusableElements();

        // Collect focusable elements from a container recursively
        void CollectFocusableElements(UltraCanvasContainer* container,
                                      std::vector<UltraCanvasUIElement*>& elements);

        // Find next/previous focusable element in tab order
        UltraCanvasUIElement* FindNextFocusableElement(UltraCanvasUIElement* current);
        UltraCanvasUIElement* FindPreviousFocusableElement(UltraCanvasUIElement* current);

        // Send focus events to elements
        void SendFocusGainedEvent(UltraCanvasUIElement* element);
        void SendFocusLostEvent(UltraCanvasUIElement* element);
    };
} // namespace UltraCanvas

// __ANDROID__ must be tested before __linux__: bionic defines __linux__, so the
// Linux/X11 branch would otherwise shadow the Android one on every NDK build.
// (__EMSCRIPTEN__ likewise precedes the __unix__ test, which Emscripten defines.)
#if defined(__ANDROID__)
#include "../OS/Android/UltraCanvasAndroidWindow.h"
namespace UltraCanvas {
    using UltraCanvasWindow = UltraCanvasAndroidWindow;
}
#elif defined(__EMSCRIPTEN__)
// Web/WASM
#include "../OS/WASM/UltraCanvasWASMWindow.h"
namespace UltraCanvas {
    using UltraCanvasWindow = UltraCanvasWASMWindow;
}
#elif defined(ULTRACANVAS_DISPLAY_WAYLAND)
// Linux on Wayland (the ULTRACANVAS_WAYLAND build option)
#include "../OS/Linux/Wayland/UltraCanvasWaylandWindow.h"
namespace UltraCanvas {
    using UltraCanvasWindow = UltraCanvasWaylandWindow;
}
#elif defined(__linux__) || defined(__unix__) || defined(__unix)
#include "../OS/Linux/UltraCanvasLinuxWindow.h"
namespace UltraCanvas {
    using UltraCanvasWindow = UltraCanvasLinuxWindow;
}
#elif defined(_WIN32) || defined(_WIN64)
#include "../OS/MSWindows/UltraCanvasWindowsWindow.h"
    namespace UltraCanvas {
        using UltraCanvasWindow = UltraCanvasWindowsWindow;
    }
#elif defined(__APPLE__)
    #include <TargetConditionals.h>
    #if TARGET_OS_MAC && !TARGET_OS_IPHONE
        // macOS
        #include "../OS/MacOS/UltraCanvasMacOSWindow.h"
        namespace UltraCanvas {
            using UltraCanvasWindow = UltraCanvasMacOSWindow;
        }
    #elif TARGET_OS_IPHONE
        // iOS: the UIKit backend (Docs/UltraCanvas/iOSPortInvestigation.md).
        // TARGET_OS_IPHONE is set for tvOS, visionOS and watchOS as well,
        // which the backend does not cover: they stop here.
        #if !TARGET_OS_IOS
            #error "No backend for this Apple platform: OS/iOS covers iOS only"
        #endif
        #include "../OS/iOS/UltraCanvasiOSWindow.h"
        namespace UltraCanvas {
            using UltraCanvasWindow = UltraCanvasiOSWindow;
        }
    #else
        #error "Unsupported Apple platform"
    #endif
#else
#error "No supported platform defined. Supported platforms: Linux, Windows, macOS, iOS, Android, Web/WASM, Unix"
#endif

namespace UltraCanvas {
    std::shared_ptr<UltraCanvasWindow> CreateWindow(const WindowConfig& config);
    std::shared_ptr<UltraCanvasWindow> CreateWindow();
}
