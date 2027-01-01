// UltraCanvasWindowBase.cpp
// Fixed implementation of cross-platform window management system
// Version: 1.18.0 - standing popups: under the menus, closed by their owner alone, cut anew as they change;
//                  a popup's window takes the pointer where its input region says
// Version: 1.17.1 - a window that follows its content (autoResizeToContent) goes on doing so on X11: the late report
//                  of the size before its own resize was taken for a person's drag, and its next, taller content
//                  was cut off; a size the window manager refuses is asked for a few times, not at every frame
// Version: 1.17.0 - the first window on the monitor the application was started from (OpenOnStartScreen);
//                  MoveToScreenArea, MoveToScreenOfWindow, FollowRequestedScreen
// Version: 1.16.0 - Create() centres a Standard or Dialog window that has a parentWindow and no
//                  position on that parent: unplaced, it opened at the platform's default (the
//                  primary monitor on Windows, the main screen on macOS), not on the parent's
//                  monitor; FindActiveWindow and CenterOnActiveWindow
// Version: 1.15.1 - a popup's own window at a negative place on the screen (its window on a monitor
//                  left of or above the primary one) is put there when made: Windows and macOS read a
//                  negative configured position as none given, and the menu opened elsewhere
// Version: 1.15.0 - IsAlive: the registry of live windows, asked by pointer; the destructor has
//                  its elements forget the window before it releases them (ForgetDestroyedWindow)
// Version: 1.14.1 - a resize event ends with TellMoveWithResize: on X11 a move comes as one, and
//                  onWindowMove never heard it
// Version: 1.14.0 - Tab skips the elements inside a hidden container (a closed tool panel's controls)
// Version: 1.13.0 - HandlePopupEscapeKey: one popup per Escape press; the release closes nothing
// Version: 1.12.0 - a popup's own window is kept above its window only (its parent), not above every
//                  window: another program's window put in front covers the menu too; above every
//                  window still for a desktop's, a notification's, an overlay's or an always-on-top one
// Version: 1.11.0 - a window that moved with a menu open closes it (ClosePopupsIfWindowMoved: X11, where
//                  the window manager keeps the title-bar press, and macOS); popups in their own windows
//                  close when the focus goes to another window of the application too (not only to
//                  another program), unless to a dialog of their window; and when their window is
//                  hidden or minimised
// Version: 1.10.0 - ClosePopupsOnFramePress (a press on the frame is a click outside the popups);
//                  MovePopupHostsWithWindow puts the popups' windows beside a moved window at once
// Version: 1.9.0 - a popup in its own window: its outline keeps pixels from a quarter opaque, and they are
//                  shown at full strength in their own colour (ShowPopupOpaque) - the border round a
//                  menu's corners no longer breaks off, washed white on Windows or dark on X11
// Version: 1.8.2 - a layout a frame invalidated while drawing is laid out and drawn at the next frame
// Version: 1.8.1 - on macOS too
// Version: 1.8.0 - every popup in a window of its own (WindowType::Popup), above every other
//                  window: made as it opens, placed, sized and cut to its outline as it is
//                  drawn, closed with it; the popup stays this window's in every other way
// Version: 1.7.1 - a change of scale goes to the tooltip manager, which draws the tooltip
//                  again in its own window rather than hiding it
// Version: 1.7.0 - Close() kept back by onWindowClosing restores a minimized
//                  window, so the question it asks is seen
// Version: 1.6.0 - RefreshAfterFontChange(): a new layout and a full repaint, popups too
// Version: 1.5.0 - popups are blended over the window with their alpha (rounded corners
//                  show what is beneath) and a popup's drop shadow is painted under it
// Version: 1.4.1 - IsWindowFocused() without an application is false, not a crash
// Version: 1.4.0 - popups composite at their opacity (SetPopupOpacity), mixed with
//                  the window content beneath, so a popup can fade as a whole
// Version: 1.3.3 - PerformClose() closes transient child windows so no orphaned modal survives its parent
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasWindow.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasCaret.h"
#include "UltraCanvasFileDragIcon.h"

#include <cairo/cairo.h>
#include <iostream>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include "UltraCanvasDebug.h"

namespace UltraCanvas {
    namespace {
        // What a popup paints on the window: its bounds and, around them,
        // the drop shadow the window draws under it.
        Rect2Df PopupPaintedBounds(const UltraCanvasUIElement& popup) {
            Rect2Df r = popup.GetBoundsInWindow();
            const PopupShadow shadow = popup.GetPopupShadow();
            if (!shadow.IsVisible()) return r;
            const float left = static_cast<float>(shadow.MarginLeft());
            const float top = static_cast<float>(shadow.MarginTop());
            return Rect2Df(r.x - left, r.y - top,
                           r.width + left + static_cast<float>(shadow.MarginRight()),
                           r.height + top + static_cast<float>(shadow.MarginBottom()));
        }

        // A soft shadow of `outline` into `ctx`, fading over `blur` pixels
        // centred on the outline (see PopupShadow). There is no blur
        // primitive in IRenderContext, so a Gaussian falloff is approximated
        // by stacking translucent rounded rectangles, from blur / 2 inside
        // the outline out to blur / 2 past it, one pixel apart, with the
        // per-layer alpha chosen so the fully overlapped core reaches the
        // shadow colour's alpha. At the outline half the layers overlap.
        void DrawSoftShadow(IRenderContext& ctx, const Rect2Dd& outline, const PopupShadow& shadow) {
            if (shadow.blur <= 0) {
                ctx.DrawFilledRectangle(outline, shadow.color, 0, Colors::Transparent, shadow.cornerRadius);
                return;
            }
            const int layers = shadow.blur;
            const double half = layers / 2;
            const float coreAlpha = shadow.color.a / 255.0f;
            const float layerAlpha = 1.0f - std::pow(1.0f - coreAlpha, 1.0f / static_cast<float>(layers));
            Color layerColor = shadow.color;
            layerColor.a = static_cast<uint8_t>(std::clamp(layerAlpha * 255.0f + 0.5f, 1.0f, 255.0f));
            for (int i = layers; i >= 1; --i) {
                const double grow = i - half;
                Rect2Dd layer(outline.x - grow, outline.y - grow, outline.width + 2 * grow, outline.height + 2 * grow);
                if (layer.width <= 0 || layer.height <= 0) continue;
                const double radius = std::max(0.0, static_cast<double>(shadow.cornerRadius) + grow);
                ctx.DrawFilledRectangle(layer, layerColor, 0, Colors::Transparent, static_cast<float>(radius));
            }
        }
    }

    namespace {
        // Every window alive in the process, whether or not it was registered
        // with the application. Windows are created and destroyed on the UI
        // thread, the only thread that reads this.
        std::vector<UltraCanvasWindowBase*>& LiveWindows() {
            static std::vector<UltraCanvasWindowBase*> live;
            return live;
        }

        // Popups in windows of their own (SetPopupsInOwnWindows): where the
        // platform can place such a window - not the browser or Android, one
        // surface per application, nor iOS.
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
        constexpr bool kPopupWindowsPlatform = false;
#else
        constexpr bool kPopupWindowsPlatform = true;
#endif
        bool g_popupsInOwnWindows = kPopupWindowsPlatform;

        // Windows being drawn right now (UpdateAndRender). The application
        // draws its windows walking its list of them, so no window may be
        // made meanwhile: a popup opened then gets its own on the next turn.
        int g_windowsRendering = 0;
        struct RenderingScope {
            RenderingScope() { ++g_windowsRendering; }
            ~RenderingScope() { --g_windowsRendering; }
        };

        // Where a popup's top-left corner is on the screen, in the native
        // coordinates SetWindowPosition takes (physical px on X11 and
        // Windows): the window's content origin plus the popup's place in it
        Point2Di PopupScreenPosition(UltraCanvasWindowBase& owner, const UltraCanvasUIElement& popup) {
            int nativeWidth = 0, nativeHeight = 0;
            owner.GetNativeWindowSize(nativeWidth, nativeHeight);
            const double scale = (owner.GetConfig().width > 0 && nativeWidth > 0)
                                     ? static_cast<double>(nativeWidth) / owner.GetConfig().width
                                     : 1.0;
            int originX = 0, originY = 0;
            owner.GetContentScreenOrigin(originX, originY);
            const Point2Df pos = popup.GetPositionInWindow();
            return Point2Di(originX + static_cast<int>(std::lround(pos.x * scale)),
                            originY + static_cast<int>(std::lround(pos.y * scale)));
        }

        // A pixel at least this opaque is inside a popup window's outline.
        // A quarter, not a half: the outer half of an antialiased 1 px border
        // on a rounded corner is fainter than half, and with a half the
        // border broke off where each corner began. ShowPopupOpaque draws
        // the pixels kept in their own colour at full strength.
        constexpr uint32_t kOutlineAlpha = 64;

        // The rectangles that cover the opaque pixels (alpha at least
        // kOutlineAlpha) of a width x height ARGB32 image: one per run of
        // such pixels in a row, rows with the same runs one above the other
        // joined into one.
        std::vector<Rect2Di> OpaqueRects(const unsigned char* data, int stride, int width, int height) {
            std::vector<Rect2Di> rects;
            std::vector<std::pair<int, int>> previousRuns;
            std::vector<size_t> previousRects;   // index in `rects` of each previous run
            for (int y = 0; y < height; ++y) {
                const uint32_t* row = reinterpret_cast<const uint32_t*>(data + static_cast<size_t>(y) * stride);
                std::vector<std::pair<int, int>> runs;
                for (int x = 0; x < width;) {
                    while (x < width && (row[x] >> 24) < kOutlineAlpha) ++x;
                    if (x >= width) break;
                    const int start = x;
                    while (x < width && (row[x] >> 24) >= kOutlineAlpha) ++x;
                    runs.emplace_back(start, x - start);
                }
                std::vector<size_t> currentRects;
                if (runs == previousRuns) {
                    for (size_t index : previousRects) rects[index].height += 1;
                    currentRects = previousRects;
                } else {
                    for (const auto& run : runs) {
                        currentRects.push_back(rects.size());
                        rects.emplace_back(run.first, y, run.second, 1);
                    }
                }
                previousRuns = std::move(runs);
                previousRects = std::move(currentRects);
            }
            return rects;
        }
    }

    namespace {
        // A popup onto its own window's surface, where the window's outline
        // (SetNativeWindowShape) is all the transparency there is: every
        // pixel at its own colour at full strength. Copied as it is, a half
        // transparent pixel at the edge - the antialiased border round a
        // corner - came out washed towards black or white, and the border
        // looked broken at each corner. Pixels outside the outline are not
        // shown, whatever they hold.
        void ShowPopupOpaque(IRenderContext& popup, NativeSurfacePtr target, int physicalWidth,
                             int physicalHeight, const Size2Di& logical) {
            cairo_surface_t* image = nullptr;
            if (physicalWidth > 0 && physicalHeight > 0 && logical.width > 0 && logical.height > 0)
                image = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, physicalWidth, physicalHeight);
            if (!image || cairo_surface_status(image) != CAIRO_STATUS_SUCCESS) {
                if (image) cairo_surface_destroy(image);
                popup.FlushToSurface(target, {0, 0});
                return;
            }
            const double scaleX = static_cast<double>(physicalWidth) / logical.width;
            const double scaleY = static_cast<double>(physicalHeight) / logical.height;
            cairo_surface_set_device_scale(image, scaleX, scaleY);
            popup.FlushToSurface(image, {0, 0});
            cairo_surface_flush(image);
            unsigned char* data = cairo_image_surface_get_data(image);
            const int stride = cairo_image_surface_get_stride(image);
            for (int y = 0; y < physicalHeight; ++y) {
                uint32_t* row = reinterpret_cast<uint32_t*>(data + static_cast<size_t>(y) * stride);
                for (int x = 0; x < physicalWidth; ++x) {
                    const uint32_t pixel = row[x];
                    const uint32_t alpha = pixel >> 24;
                    if (alpha == 0 || alpha == 255) continue;
                    // Premultiplied: the colour is channel * 255 / alpha
                    auto channel = [&](int shift) {
                        return std::min<uint32_t>(255, (((pixel >> shift) & 0xFF) * 255 + alpha / 2) / alpha);
                    };
                    row[x] = 0xFF000000u | (channel(16) << 16) | (channel(8) << 8) | channel(0);
                }
            }
            cairo_surface_mark_dirty(image);
            cairo_t* cr = cairo_create(static_cast<cairo_surface_t*>(target));
            cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
            cairo_set_source_surface(cr, image, 0, 0);
            cairo_paint(cr);
            cairo_destroy(cr);
            cairo_surface_flush(static_cast<cairo_surface_t*>(target));
            cairo_surface_destroy(image);
        }
    }

    void UltraCanvasWindowBase::SetPopupsInOwnWindows(bool inOwnWindows) {
        g_popupsInOwnWindows = kPopupWindowsPlatform && inOwnWindows;
    }

    bool UltraCanvasWindowBase::GetPopupsInOwnWindows() {
        return g_popupsInOwnWindows;
    }

    UltraCanvasWindowBase::UltraCanvasWindowBase()
            : UltraCanvasContainer("Window", 0, 0, 0, 0) {
        // Configure container for window behavior
        _windowVisible = false;
        window = this;
        nativeSurface = nullptr;
        LiveWindows().push_back(this);
    }

    bool UltraCanvasWindowBase::IsAlive(const UltraCanvasWindowBase* win) {
        if (!win) return false;
        const auto& live = LiveWindows();
        return std::find(live.begin(), live.end(), win) != live.end();
    }

    void UltraCanvasWindowBase::ForgetFocusedElement(UltraCanvasUIElement* element) {
        if (!element) return;
        UltraCanvasWindowBase* own = element->GetWindow();
        for (auto* win : LiveWindows()) {
            if (win->_focusedElement != element) continue;
            if (win != own) {
                debugOutput << "UltraCanvas: warning: element '" << element->GetIdentifier()
                            << "' was destroyed while focused in a window it does not belong to"
                            << " (window '" << win->GetIdentifier() << "', element names "
                            << (own ? "'" + own->GetIdentifier() + "'" : std::string("no window"))
                            << "); its focus was not cleared when it left that window" << std::endl;
            }
            win->_focusedElement = nullptr;
            win->_focusedElementNotifiedActive = false;
        }
    }

    UltraCanvasWindowBase::~UltraCanvasWindowBase() {
        busyPointerAlive->store(false);
        CancelBusyPointerTimers();
        UltraCanvasCaret::GetInstance().OnWindowClosed(this);
        CloseAllPopups();
        _state = WindowState::Closed;
        _focusedElement = nullptr;
        auto& live = LiveWindows();
        live.erase(std::remove(live.begin(), live.end(), this), live.end());
        // The elements forget the window before it releases them. Its
        // platform part has been destroyed already and its own members go
        // as this body ends, so an element that reached for it on its way
        // out - ending a file operation hid the busy pointer through it,
        // others take an event filter or an overlay off it - called into a
        // half-destroyed window; one kept alive elsewhere would have kept a
        // dangling pointer for good. The window's own pointer to itself
        // stays: what is left of its destruction is its own.
        for (const auto& child : Children()) {
            if (child) static_cast<UltraCanvasUIElement*>(child.get())->ForgetDestroyedWindow();
        }
        if (horizontalScrollbar) horizontalScrollbar->ForgetDestroyedWindow();
        if (verticalScrollbar) verticalScrollbar->ForgetDestroyedWindow();
        debugOutput << "UltraCanvas: Window deleted" << std::endl;
    }

    // ===== FOCUS MANAGEMENT IMPLEMENTATION =====

    bool UltraCanvasWindowBase::IsWindowFocused() const {
        // Without an application (a test, a tool) no window has the focus;
        // asking used to call through a null pointer from any IsFocused().
        auto* app = UltraCanvasApplication::GetInstance();
        return app && app->GetFocusedWindow() == this;
    }

    void UltraCanvasWindowBase::SetFocusedElement(UltraCanvasUIElement* element) {
        // Don't do anything if already focused
        if (_focusedElement == element) {
            return;
        }

        if (element && !element->IsInteractive()) {
            debugOutput << "Warning: Attempt to focus non-interactive element" << std::endl;
        }

        // Validate element belongs to this window
        if (element && element->GetWindow() != this) {
            debugOutput << "Warning: Trying to focus element from different window" << std::endl;
            return;
        }

        UltraCanvasUIElement* prev = _focusedElement;

        // A focus handler may destroy the very element it is notifying: an
        // inline editor that commits and tears itself down when it loses the
        // focus (the filer's rename field) does exactly that, and the element
        // is gone by the time the notification returns. Watch both elements
        // through weak references so the focus-ring repaints below cannot
        // touch freed memory. An element not owned by a shared_ptr cannot be
        // watched — nothing to expire — so it keeps the old behaviour.
        auto watch = [](UltraCanvasUIElement* e) {
            return e ? e->weak_from_this() : std::weak_ptr<UltraCanvasUIElement>();
        };
        std::weak_ptr<UltraCanvasUIElement> prevWatch = watch(prev);
        std::weak_ptr<UltraCanvasUIElement> nextWatch = watch(element);
        bool prevWatched = !prevWatch.expired();
        bool nextWatched = !nextWatch.expired();
        auto died = [](const std::weak_ptr<UltraCanvasUIElement>& w, bool watched) {
            return watched && w.expired();
        };

        // Drop the focus before notifying, so a handler that removes the
        // element from its parent (RemoveChild clears the focus of what it
        // detaches) does not deliver a second FocusLost to the same element.
        _focusedElement = nullptr;
        _focusedElementNotifiedActive = false;
        if (prev) {
            SendFocusLostEvent(prev);
            if (died(prevWatch, prevWatched)) prev = nullptr;
        }
        // The same handler may have taken the element we were about to focus
        // down with it (an editor tearing down the panel it lived in), or just
        // detached it — the window check above ran before the notification.
        if (died(nextWatch, nextWatched)) element = nullptr;
        if (element && element->GetWindow() != this) element = nullptr;

        // Set new focused element
        _focusedElement = element;
        _focusedElementNotifiedActive = (_focusedElement != nullptr);

        // Set focus on new element
        if (_focusedElement) {
            SendFocusGainedEvent(_focusedElement);
            if (died(nextWatch, nextWatched)) {
                _focusedElement = nullptr;
                _focusedElementNotifiedActive = false;
            }
        }

        // Repaint focus rings on both old and new focused elements.
        if (prev) prev->RequestRedraw();
        if (_focusedElement) _focusedElement->RequestRedraw();

        // Assistive technology follows the focus.
        if (_focusedElement && UltraCanvasAccessibility::HasListeners()) {
            AccessibilityEvent focusEvent;
            focusEvent.type = AccessibilityEventType::FocusChanged;
            focusEvent.element = _focusedElement;
            UltraCanvasAccessibility::Notify(focusEvent);
        }

        debugOutput << "Focus changed to: " << (element ? element->GetIdentifier() : "none") << std::endl;
    }

    void UltraCanvasWindowBase::ClearFocus() {
        SetFocusedElement(nullptr);
    }

    bool UltraCanvasWindowBase::RequestElementFocus(UltraCanvasUIElement* element) {
        // Validate element can receive focus
        if (!element || !element->CanReceiveFocus()) {
            return false;
        }

        // Set focus through window's focus management
        SetFocusedElement(element);
        return true;
    }

    void UltraCanvasWindowBase::FocusNextElement() {
        std::vector<UltraCanvasUIElement*> focusableElements = GetFocusableElements();

        if (focusableElements.empty()) {
            return;
        }

        // Find current focus index
        int currentIndex = -1;
        for (size_t i = 0; i < focusableElements.size(); ++i) {
            if (focusableElements[i] == _focusedElement) {
                currentIndex = static_cast<int>(i);
                break;
            }
        }

        // Calculate next index
        int nextIndex = (currentIndex + 1) % static_cast<int>(focusableElements.size());

        // Set focus to next element
        SetFocusedElement(focusableElements[nextIndex]);
    }

    void UltraCanvasWindowBase::FocusPreviousElement() {
        std::vector<UltraCanvasUIElement*> focusableElements = GetFocusableElements();

        if (focusableElements.empty()) {
            return;
        }

        // Find current focus index
        int currentIndex = -1;
        for (size_t i = 0; i < focusableElements.size(); ++i) {
            if (focusableElements[i] == _focusedElement) {
                currentIndex = static_cast<int>(i);
                break;
            }
        }

        // Calculate previous index
        int prevIndex = (currentIndex <= 0) ?
                        static_cast<int>(focusableElements.size()) - 1 :
                        currentIndex - 1;

        // Set focus to previous element
        SetFocusedElement(focusableElements[prevIndex]);
    }

    std::vector<UltraCanvasUIElement*> UltraCanvasWindowBase::GetFocusableElements() {
        std::vector<UltraCanvasUIElement*> focusableElements;

        // Start collecting from the window container itself
        CollectFocusableElements(this, focusableElements);

        return focusableElements;
    }

    void UltraCanvasWindowBase::CollectFocusableElements(UltraCanvasContainer* container,
                                                         std::vector<UltraCanvasUIElement*>& elements) {
        if (!container) return;

        // Get all child elements from the container
        const auto& children = container->GetChildren();

        for (const auto& child : children) {
            UltraCanvasUIElement* element = child.get();
            // What a hidden container holds is hidden with it: Tab went into
            // the controls of a closed tool panel, which nobody could see.
            if (!element || !element->IsVisible()) continue;

            // Check if element can be focused
            if (element->CanReceiveFocus()) {
                elements.push_back(element);
            }

            // If the element is also a container, recursively collect from it
            if (auto childContainer = dynamic_cast<UltraCanvasContainer*>(element)) {
                CollectFocusableElements(childContainer, elements);
            }
        }
    }

    void UltraCanvasWindowBase::SendFocusGainedEvent(UltraCanvasUIElement* element) {
        if (!element) return;

        UCEvent focusEvent;
        focusEvent.type = UCEventType::FocusGained;
        focusEvent.nativeWindowHandle = GetNativeHandle();
        element->OnEvent(focusEvent);
    }

    void UltraCanvasWindowBase::SendFocusLostEvent(UltraCanvasUIElement* element) {
        if (!element) return;

        UCEvent focusEvent;
        focusEvent.type = UCEventType::FocusLost;
        focusEvent.nativeWindowHandle = GetNativeHandle();
        element->OnEvent(focusEvent);
    }

    void UltraCanvasWindowBase::NotifyFocusedElementWindowActive(bool active) {
        if (!_focusedElement) return;
        if (active == _focusedElementNotifiedActive) return;
        _focusedElementNotifiedActive = active;
        if (active) {
            SendFocusGainedEvent(_focusedElement);
        } else {
            SendFocusLostEvent(_focusedElement);
        }
    }

    void UltraCanvasWindowBase::HandleWindowShown() {
        // Showing does not imply activation — only re-notify when the
        // application still considers this window focused (hide + show of the
        // active window); otherwise the native WindowFocus event that follows
        // actual activation delivers the FocusGained.
        if (IsWindowFocused()) {
            NotifyFocusedElementWindowActive(true);
        }
    }

    void UltraCanvasWindowBase::HandleWindowHidden() {
        NotifyFocusedElementWindowActive(false);
        // A popup in a window of its own is not hidden with this window: it
        // stayed on screen, above every window, with nothing beneath it it
        // belonged to. The popups that close on a click outside close (a
        // menu); the windows of the rest are hidden, and shown again when
        // this window is drawn again.
        if (popupElements.empty()) return;
        ClosePopupsClosedByClickOutside(false);
        for (auto& pe : popupElements) {
            if (pe.host && pe.host->IsWindowVisible()) pe.host->Hide();
        }
        _needsPopupHostSync = true;
    }

    bool UltraCanvasWindowBase::OnEvent(const UCEvent &event) {
        // Handle window-specific events first
        if (HandleWindowEvent(event)) {
            return true;
        }

        // Handle focus-related keyboard events
        if (event.IsKeyboardEvent()) {
            if (event.type == UCEventType::KeyDown && event.virtualKey == UCKeys::Tab && !event.ctrl && !event.alt && !event.meta) {
                if (event.shift) {
                    FocusPreviousElement();
                } else {
                    FocusNextElement();
                }
                return true;
            }
        }

        return UltraCanvasContainer::OnEvent(event);
    }

    void UltraCanvasWindowBase::InstallEventFilter(const std::string& uniqueFilterId, const std::function<bool(const UCEvent&)>& filterFunc, const std::vector<UCEventType>& interestedEvents) {
        for(auto et : interestedEvents) {
            if (eventFilters.find(et) == eventFilters.end()) {
                eventFilters[et] = {};
            }
            eventFilters[et].emplace_back(FilterFunction{.id=uniqueFilterId, .func=filterFunc});
        }
    }

    void UltraCanvasWindowBase::UnInstallWindowEventFilter(const std::string& uniqueFilterId) {
        for(auto &ef : eventFilters) {
            auto &funcs = ef.second;
            for(auto it = funcs.begin(); it != funcs.end(); ++it) {
                if (it->id == uniqueFilterId) {
                    funcs.erase(it);
                    break;
                }
            }
        }
    }


    bool UltraCanvasWindowBase::HandleEventFilters(const UCEvent &event) {
        auto found = eventFilters.find(event.type);
        if (found != eventFilters.end()) {
            for(auto const &filterFunc : found->second) {
                if (filterFunc.func(event)) {
                    return true;
                }
            }
        }
        return false;
    }

    bool UltraCanvasWindowBase::HandleWindowEvent(const UCEvent &event) {
        switch (event.type) {
            case UCEventType::WindowBlur:
                // Deactivation: the focused element is told it lost focus but
                // stays _focusedElement, so activation restores it below.
                NotifyFocusedElementWindowActive(false);
                // A popup in a window of its own floats above every window:
                // focus leaving the application is its click outside.
                ClosePopupsInOwnWindowsOnBlur();
                if (onWindowBlur) {
                    onWindowBlur();
                }
                RequestRedraw();
                return true;
            case UCEventType::WindowFocus:
                NotifyFocusedElementWindowActive(true);
                if (onWindowFocus) {
                    onWindowFocus();
                }
                RequestRedraw();
                return true;
            case UCEventType::WindowCloseRequest:
                Close();
                return true;

            // Sent by a platform backend when the window manager iconifies or
            // restores the window (Linux: WM_STATE PropertyNotify). Before
            // this, _state only tracked Minimize()/Restore() calls made by the
            // application itself, so IsMinimized() was false after the user
            // clicked the title-bar button — and an application that wanted to
            // react to that (lock, pause) had nothing to hook.
            case UCEventType::WindowMinimize:
                _state = WindowState::Minimized;
                if (onWindowMinimize) {
                    onWindowMinimize();
                }
                return true;
            case UCEventType::WindowRestore:
                _state = WindowState::Normal;
                if (onWindowRestore) {
                    onWindowRestore();
                }
                RequestRedraw();
                return true;

            case UCEventType::WindowResize:
                HandleResizeEvent(event.width, event.height);
                // Also a move on X11 (ConfigureNotify), where the window
                // manager keeps the press on the title bar to itself: a
                // menu closes once its window has moved, and the windows of
                // the popups that stay open follow
                ClosePopupsIfWindowMoved();
                _needsPopupHostSync = true;
                RequestRedraw();
                // Last: what onWindowMove calls may close this window
                TellMoveWithResize();
                return true;

            case UCEventType::WindowMove:
                HandleMoveEvent(event.pointer.x, event.pointer.y);
                ClosePopupsIfWindowMoved();
                _needsPopupHostSync = true;
                RequestRedraw();
                return true;

            case UCEventType::WindowRepaint:
            case UCEventType::Redraw: {
                // Honour the platform damage rect when present; otherwise repaint
                // the full window. Without this, an occluded-then-revealed window
                // would have an empty dirty list and paint nothing.
                Rect2Di damage(event.pointerWindow.x, event.pointerWindow.y,
                               event.width, event.height);
                if (damage.width <= 0 || damage.height <= 0) {
                    damage = Rect2Di(0, 0, config_.width, config_.height);
                }
                AddDirtyRectangle(damage);
                return true;
            }

            default:
                return false;
        }
    }

//    void UltraCanvasWindowBase::HandleCloseEvent() {
//        Close();
////        _state = WindowState::Closing;
////        if (onWindowClose) onWindowClose();
//    }

    void UltraCanvasWindowBase::HandleResizeEvent(int width, int height) {
        // A resize we did not initiate that changes the size is a user/WM drag;
        // remember it so continuous fit-to-content stops overriding their choice.
        // Nor is a late report of our own resize one: X11 tells the size before
        // once more after it, and only then the new size.
        const Size2Di told(width, height);
        const bool arrived = told == _fittedTo;
        const bool late = _fitTries > 0 && told == _fittedFrom;
        if (arrived) _fitTries = 0;
        if (!_expectProgrammaticResize && !arrived && !late && (width != config_.width || height != config_.height)) {
            _userResized = true;
        }
        config_.width = width;
        config_.height = height;
        _needsResize = true;
        debugOutput << "UltraCanvasWindowBase::HandleResizeEvent nativeh=" << GetNativeHandle() << " (" << config_.width << "x" << config_.height << ")" << std::endl;
    }

    bool UltraCanvasWindowBase::RefreshDeviceScale() {
        float s = QueryNativeDeviceScale();
        if (s <= 0.0f) s = 1.0f;
        bool changed = (s != deviceScale);
        deviceScale = s;
        return changed;
    }

    void UltraCanvasWindowBase::HandleDeviceScaleChange() {
        if (!_created) return;

        // deviceScale has already been updated by RefreshDeviceScale() before
        // this call. Rebuild the native surface at the new physical pixel size.
        if (!RecreateNativeSurface()) {
            return;
        }

        // Rebuild the window render context from the NEW nativeSurface so it
        // inherits the new device scale. We cannot use renderContext->ResizeSurface()
        // here: it recreates similar to the context's OWN (old-scale) surface.
        renderContext = CreateRenderContext(Size2Di(config_.width, config_.height), nativeSurface);

        // Drop popup contexts so the UpdateAndRender() popup loop lazily rebuilds
        // them against the new nativeSurface; re-seed their dirty rects. Their
        // shadows are drawn again at the new scale on the next composite.
        for (auto& pe : popupElements) {
            pe.shadowSurface.reset();
            pe.hostShapeFor = Size2Di(0, 0);   // cut again at the new scale
            _needsPopupHostSync = true;
            if (pe.element) {
                pe.element->renderContext.reset();
                Size2Di ps = pe.element->GetSize();
                if (ps.width > 0 && ps.height > 0) {
                    pe.dirtyRectManager.Add(Rect2Di(0, 0, ps.width, ps.height));
                }
            }
        }
        // Tooltip caches a static render context tied to the old nativeSurface:
        // a tooltip drawn in this window is hidden, to be rebuilt at the new
        // scale on its next show; the tooltip's own window draws it again.
        UltraCanvasTooltipManager::WindowScaleChanged(this);
        // The shared caret's context likewise; it is only rebuilt on a size
        // change by itself, and the caret's size in logical pixels is the same
        // on both monitors.
        UltraCanvasCaret::GetInstance().InvalidateContext();

        // Re-layout and repaint at the new resolution. config_.width/height are
        // unchanged (logical), so seed a full-window dirty rect directly rather
        // than routing through DoResize() (which early-outs on unchanged size).
        InvalidateLayout();
        AddDirtyRectangle(Rect2Di(0, 0, config_.width, config_.height));
        RequestWindowComposition();
        UpdateAndRender();
        InvalidateWindowNative();
    }

    bool UltraCanvasWindowBase::MaybeResizeToContent() {
        if (!config_.autoResizeToContent || !renderContext) return false;
        // Once the user has dragged the window to a size of their own, stop
        // fighting them with continuous fit-to-content.
        if (_userResized) return false;
        if (IsMaximized() || IsFullscreen()) return false;

        // Cap each axis at (most of) the monitor this window is on. The 0.92
        // fraction leaves room for the titlebar/borders so the outer window stays
        // on-screen. GetScreenBounds is used RAW here, in the same units as the
        // sibling helper UltraCanvasModalDialog::AutoSizeToContent(): logical on
        // macOS/WASM, physical on X11/Windows. Converting to logical would halve
        // the cap on Retina, so it is intentionally left as a soft, unconverted cap.
        int sx = 0, sy = 0, sw = 0, sh = 0;
        GetScreenBounds(sx, sy, sw, sh);
        auto screenCap = [](int screenDim, int cfgMax, int cfgMin) -> int {
            int cap = (screenDim > 0)
                          ? static_cast<int>(std::floor(screenDim * 0.92f))
                          : (cfgMax > 0 ? cfgMax : std::numeric_limits<int>::max());
            if (cfgMax > 0) cap = std::min(cap, cfgMax);
            return std::max(cap, cfgMin);
        };
        const int capW = screenCap(sw, config_.maxWidth,  config_.minWidth);
        const int capH = screenCap(sh, config_.maxHeight, config_.minHeight);

        int newW = 0, newH = 0;
        {
            // Neutralise the window's own explicit size. On every resize
            // DoResize()->SetElementSize() pins size.width/height to the current
            // viewport; measuring with that in place just echoes it back and
            // discovers nothing. With size Auto the root container derives its
            // size from its children — the natural content size we want. A scope
            // guard restores it on every exit path.
            const CSSLayout::Dimension savedW = size.width;
            const CSSLayout::Dimension savedH = size.height;
            struct SizeRestore {
                UltraCanvasWindowBase* w;
                CSSLayout::Dimension a, b;
                ~SizeRestore() { w->size.width = a; w->size.height = b; w->InvalidateLayout(); }
            } restore{this, savedW, savedH};

            size.width  = CSSLayout::Dimension::Auto();
            size.height = CSSLayout::Dimension::Auto();
            InvalidateLayout();

            CSSLayout::LayoutContext lctx;
            lctx.viewportWidth  = GetWidth();
            lctx.viewportHeight = GetHeight();

            // Stage 1: natural width with unbounded space on both axes. Unbounded
            // makes the measure viewport-independent, which is what guarantees the
            // resize loop converges in a single step.
            Measure(CSSLayout::MeasureConstraints{
                        { CSSLayout::ConstraintMode::Unbounded, INFINITY },
                        { CSSLayout::ConstraintMode::Unbounded, INFINITY } }, lctx);
            const int desiredW = static_cast<int>(std::ceil(measured.measuredWidth));
            newW = std::clamp(desiredW, config_.minWidth, capW);

            // Stage 2: wrap-correct height at the clamped width. Content that
            // reflows with width (wrapped text) needs a definite width before its
            // height is meaningful — mirrors AutoSizeToContent's height pass.
            Measure(CSSLayout::MeasureConstraints{
                        { CSSLayout::ConstraintMode::Exact, static_cast<float>(newW) },
                        { CSSLayout::ConstraintMode::Unbounded, INFINITY } }, lctx);
            const int desiredH = static_cast<int>(std::ceil(measured.measuredHeight));
            newH = std::clamp(desiredH, config_.minHeight, capH);
        }

        if (newW == static_cast<int>(GetWidth()) && newH == static_cast<int>(GetHeight()))
            return false;

        // Asked for again and again and never given: a window manager that
        // keeps a size of its own. It is the one to have the say, then.
        const Size2Di wanted(newW, newH);
        _fitTries = wanted == _fittedTo ? _fitTries + 1 : 1;
        _fittedTo = wanted;
        _fittedFrom = Size2Di(config_.width, config_.height);
        if (_fitTries > 4) {
            _userResized = true;
            return false;
        }

        // Our own resize: flag it so the native resize event it provokes is not
        // mistaken for a user drag (see HandleResizeEvent).
        _expectProgrammaticResize = true;
        SetWindowSize(newW, newH);
        _expectProgrammaticResize = false;
        InvalidateLayout();

        // Keep the freshly grown window on its monitor. Positions and native size
        // are in the same units (physical on X11) as GetScreenBounds, matching the
        // clamp idiom in CenterOnParent().
        int px = 0, py = 0, ww = 0, wh = 0;
        GetWindowPosition(px, py);
        GetNativeWindowSize(ww, wh);
        int nsx = 0, nsy = 0, nsw = 0, nsh = 0;
        GetScreenBounds(nsx, nsy, nsw, nsh);
        if (nsw > 0 && nsh > 0) {
            int cx = std::max(nsx, std::min(px, nsx + nsw - ww));
            int cy = std::max(nsy, std::min(py, nsy + nsh - wh));
            if (cx != px || cy != py) SetWindowPosition(cx, cy);
        }
        return true;
    }

    void UltraCanvasWindowBase::DoResize() {
        _needsResize = false;
        if (GetWidth() == config_.width && GetHeight() == config_.height) {
            debugOutput << "UltraCanvasWindowBase::DoResize windows already has same size, return. nativeh=" << GetNativeHandle() << " (" << config_.width << "x" << config_.height << ")" << std::endl;
            return;
        }
        debugOutput << "UltraCanvasWindowBase::DoResize nativeh=" << GetNativeHandle() << " (" << config_.width << "x" << config_.height << ")" << std::endl;

        if (renderContext) {
            renderContext->ResizeSurface({config_.width, config_.height});
        }
        DoResizeNative();
        SetElementSize({config_.width, config_.height});

        if (onWindowResize) onWindowResize(config_.width, config_.height);

        AddDirtyRectangle(Rect2Di(0, 0, config_.width, config_.height));
    }

    void UltraCanvasWindowBase::HandleMoveEvent(int x, int y) {
        config_.x = x;
        config_.y = y;
        // position must be always 0,0
        //UltraCanvasContainer::SetPosition(x, y);
        if (onWindowMove) onWindowMove(x, y);
    }


    void UltraCanvasWindowBase::RenderBeforeShow() {
        if (!_created || _windowVisible) return;
        _renderingBeforeShow = true;
        UpdateAndRender();
        _renderingBeforeShow = false;
    }

    void UltraCanvasWindowBase::UpdateAndRender() {
        if (!_created || (!_windowVisible && !_renderingBeforeShow)) return;
        RenderingScope rendering;
        // A backend can lose its presentation surface while the window is
        // still marked visible (Android between APP_CMD_TERM_WINDOW and the
        // next APP_CMD_INIT_WINDOW). Dirty rects keep accumulating; the
        // backend requests a full composite when the surface returns.
        if (!nativeSurface) return;
        auto ctx = GetRenderContext();
        if (IsNeedsResize()) {
            DoResize();
        }
        if (!ctx) return;

        // Timed only while someone listens (onFrameRendered).
        using FrameClock = std::chrono::steady_clock;
        const bool timed = static_cast<bool>(onFrameRendered);
        WindowFrameTiming timing;
        FrameClock::time_point stepStart;
        auto stepMs = [&stepStart]() {
            const auto now = FrameClock::now();
            const double ms = std::chrono::duration<double, std::milli>(now - stepStart).count();
            stepStart = now;
            return ms;
        };
        if (timed) stepStart = FrameClock::now();

        bool isLayoutValid = IsLayoutValid();
        if (!isLayoutValid) {
            // Fit-to-content, if enabled, must run BEFORE the authoritative Exact
            // pass so that pass arranges children into the freshly-sized viewport.
            // MaybeResizeToContent() is idempotent once fitted, so this does not
            // thrash across frames.
            if (config_.autoResizeToContent) {
                if (MaybeResizeToContent() && IsNeedsResize()) {
                    DoResize();
                }
            }
            CSSLayout::LayoutContext lctx;
            // TODO: thread em/rem/DPI from window. Viewport defaults
            // are acceptable for fixed-px callers; only vw/vh users
            // need this populated correctly.
            lctx.viewportWidth  = GetWidth();
            lctx.viewportHeight = GetHeight();

            CSSLayout::MeasureConstraints mc{
                    { CSSLayout::ConstraintMode::Exact, lctx.viewportWidth  },
                    { CSSLayout::ConstraintMode::Exact, lctx.viewportHeight }
            };
            this->Measure(mc, lctx);
            // Arrange() places children and, at its tail, calls Arranged()
            // (z-order sort + scrollbar metrics) and sets arrangeValid.
            this->Arrange(finalBounds, lctx);
            timing.laidOut = true;
        }
        if (timed) timing.layoutMs = stepMs();

        // ---- Window content pass: loop once per optimised dirty rect ----
        if (dirtyRectManager.HasDirtyRects()) {
            const auto& rects = dirtyRectManager.GetOptimizedRectangles();
            timing.dirtyRects = static_cast<int>(rects.size());
            for (const auto& rect : rects) {
                ctx->PushState();
                ctx->ClipRect(Rect2Dd(rect.x, rect.y, rect.width, rect.height));
                Render(ctx, rect);
                RenderCustomContent(ctx, rect);
                // Above every element: the drag overlay a widget handed over
                // because it has to be visible outside that widget's bounds.
                if (dragOverlayRenderer && dragOverlayRect.Intersects(rect)) {
                    dragOverlayRenderer(ctx, dragOverlayRect);
                }
                ctx->PopState();
            }
            dirtyRectManager.Clear();
            _needsWindowComposition = true;
            // An element that found while drawing that the layout has to run
            // again (a button grown to its text after its row read the width
            // it was given) invalidated it during this pass, and the redraw it
            // asked for went with the rects just cleared: the next frame lays
            // out again and draws all of it - and the loop, which would wait
            // for an event first, is woken for it.
            if (!IsLayoutValid()) {
                AddDirtyRectangle(Rect2Di(0, 0, config_.width, config_.height));
                if (auto* app = UltraCanvasApplication::GetInstance()) app->PostToUIThread([] {});
            }
        }

        // ---- Popup pass: each popup owns its own dirty queue, in popup-local coords ----
        for (auto& pe : popupElements) {
            auto* p = pe.element;
            // A popup hidden, or not laid out yet: nor is its own window
            if (!p || !p->IsVisible()) {
                if (pe.host && pe.host->IsWindowVisible()) pe.host->Hide();
                continue;
            }

            Size2Di want = p->GetSize();
            if (want.width <= 0 || want.height <= 0) {
                if (pe.host && pe.host->IsWindowVisible()) pe.host->Hide();
                continue;
            }

            if (!p->renderContext) {
                p->renderContext = CreateRenderContext(want, nativeSurface);
                pe.dirtyRectManager.Add(Rect2Di(0, 0, want.width, want.height));
            } else if (p->renderContext->GetSurfaceSize() != want) {
                p->renderContext->ResizeSurface(want);
                pe.dirtyRectManager.Add(Rect2Di(0, 0, want.width, want.height));
            }

            bool repainted = false;
            if (pe.dirtyRectManager.HasDirtyRects()) {
                const auto& popupRects = pe.dirtyRectManager.GetOptimizedRectangles();
                for (const auto& rect : popupRects) {
                    p->renderContext->PushState();
                    p->renderContext->ClipRect(Rect2Dd(rect.x, rect.y, rect.width, rect.height));
                    // A dock leaves most of itself transparent, and what it
                    // draws moves: where it was must be empty again.
                    if (pe.settings.standing) p->renderContext->Clear(Colors::Transparent);
                    p->Render(p->renderContext.get(), rect);
                    p->renderContext->PopState();
                }
                pe.dirtyRectManager.Clear();
                repainted = true;
            }

            // In a window of its own: that window follows the popup - its
            // place, size and outline - and shows what was drawn.
            if (pe.host && (repainted || _needsPopupHostSync || _needsPopupGeometry ||
                            !pe.host->IsWindowVisible() || pe.hostShapeFor != want)) {
                if (SyncPopupHost(pe)) {
                    // One that stays open changes its outline while it is
                    // open, as a dock's icons grow; a menu only its size.
                    if (pe.hostShapeFor != want || (repainted && pe.settings.standing)) UpdatePopupHostShape(pe);
                    pe.host->RequestWindowComposition();
                    continue;
                }
            }
            if (pe.host) continue;   // nothing of it is on this window
            if (repainted) _needsWindowComposition = true;
        }
        _needsPopupHostSync = false;

        if (timed) timing.paintMs = stepMs();
        const bool composites = _needsWindowComposition;

        auto& caret = UltraCanvasCaret::GetInstance();

        // The caret belongs to the layer of the widget that owns it: the
        // window content, or the popup the focused widget lives in. Anything
        // stacked above that layer must cover it — a menu opened over the text
        // cursor used to have the caret blinking through it.
        UltraCanvasUIElement* caretLayer =
                caret.IsOnWindow(this) ? caret.GetPopupLayer() : nullptr;

        // The caret's layer is a popup in a window of its own: that window
        // draws it, over the popup, and nothing of it is drawn here.
        UltraCanvasWindowBase* caretHost = caretLayer ? GetPopupWindow(*caretLayer) : nullptr;
        if (caretHost) {
            if (_needsCaretComposition || _needsWindowComposition) caretHost->RequestWindowComposition();
            _needsCaretComposition = false;
        }

        // A caret blink toggle only needs the few pixels under the caret
        // refreshed. That shortcut is valid only while no overlay stacked above
        // the caret's layer covers those pixels; otherwise fall back to a full
        // composite so the stacking order stays correct.
        if (_needsCaretComposition && !_needsWindowComposition && caret.IsOnWindow(this)) {
            // No surface to restore the caret's layer from => full composite.
            // Nor when that layer is a popup shown below full opacity: its
            // surface alone is not what is on screen there.
            // A tooltip in a window of its own covers nothing drawn here.
            bool caretCovered = (UltraCanvasTooltipManager::IsVisible() &&
                                 UltraCanvasTooltipManager::GetTooltipWindow() == nullptr) ||
                                (caretLayer && !caretLayer->renderContext) ||
                                (caretLayer && GetPopupOpacity(*caretLayer) < 1.0f);
            if (!caretCovered) {
                const Rect2Di& cr = caret.GetRect();
                Rect2Df caretRect((float)cr.x, (float)cr.y, (float)cr.width, (float)cr.height);
                // Popups are composited in list order, so only the ones after
                // the caret's own layer are above it.
                bool aboveCaretLayer = (caretLayer == nullptr);
                for (auto& pe : popupElements) {
                    auto* p = pe.element;
                    if (!p) continue;
                    if (!aboveCaretLayer) {
                        if (p == caretLayer) aboveCaretLayer = true;
                        continue;
                    }
                    if (!p->IsVisible() || pe.host) continue;   // one in its own window covers nothing here
                    if (PopupPaintedBounds(*p).Intersects(caretRect)) {
                        caretCovered = true;
                        break;
                    }
                }
            }
            if (caretCovered) {
                _needsWindowComposition = true;
            }
        }

        // A popup's own window shows the popup - its pixels as they are,
        // the transparent corners cut away by the window's outline - and
        // the caret of a field in it; nothing of its own.
        if (_needsWindowComposition && hostedPopup) {
            if (hostedPopup->renderContext) {
                if (ShowsTransparency()) {
                    hostedPopup->renderContext->FlushToSurface(nativeSurface, {0, 0});
                } else {
                    // Cut to an outline (UpdatePopupHostShape): the edge
                    // pixels kept are shown opaque, in their own colour.
                    int physicalWidth = 0, physicalHeight = 0;
                    GetNativeWindowSize(physicalWidth, physicalHeight);
                    ShowPopupOpaque(*hostedPopup->renderContext, nativeSurface, physicalWidth, physicalHeight,
                                    hostedPopup->GetSize());
                }
            }
            if (hostedPopupOwner && caret.IsOnWindow(hostedPopupOwner) &&
                caret.GetPopupLayer() == hostedPopup) {
                const Point2Df popupPos = hostedPopup->GetPositionInWindow();
                caret.Composite(hostedPopupOwner, nativeSurface,
                                Point2Di(-static_cast<int>(std::lround(popupPos.x)),
                                         -static_cast<int>(std::lround(popupPos.y))));
            }
            InvalidateWindowNative();
        }
        // Composite popups, the caret and tooltips onto the native surface
        else if (_needsWindowComposition) {
            renderContext->FlushToSurface(nativeSurface, {0, 0});

            // Caret above the window content when its owner lives there...
            bool caretPending = caret.IsOnWindow(this) && !caretHost;
            if (caretPending && !caretLayer) {
                caret.Composite(this, nativeSurface);
                caretPending = false;
            }

            if (!popupElements.empty()) {
                for (auto& pe : popupElements) {
                    auto* p = pe.element;
                    if (!p || !p->IsVisible() || !p->renderContext) continue;
                    if (pe.host) continue;   // shown in a window of its own
                    auto pos = p->GetPositionInWindow();
                    // The window content and the popups below are already on
                    // the surface. The popup is blended over them with its
                    // alpha, so the pixels it leaves transparent - rounded
                    // corners - show them, and below full opacity it is mixed
                    // with them, which is what lets one fade in as a whole.
                    // Its drop shadow goes down first, at the same opacity.
                    if (pe.opacity > 0.0f) {
                        CompositePopupShadow(pe, Point2Dd(pos.x, pos.y));
                        p->renderContext->CompositeToSurfaceWithOpacity(nativeSurface,
                                                                        {(float)pos.x, (float)pos.y},
                                                                        pe.opacity);
                    }
                    // ...or directly above the popup hosting it, so popups
                    // opened later still cover the caret.
                    if (caretPending && p == caretLayer) {
                        caret.Composite(this, nativeSurface);
                        caretPending = false;
                    }
                }
            }

            // Hosting popup gone or not drawn this frame: the caret is still
            // owned by someone, so draw it rather than dropping it.
            if (caretPending) {
                caret.Composite(this, nativeSurface);
            }

            auto tooltipCtx = UltraCanvasTooltipManager::Render(this);
            if (tooltipCtx) {
                // CompositeToSurface (not FlushToSurface): the tooltip surface
                // has transparent soft-shadow margins that must blend OVER the
                // window content instead of overwriting it.
                tooltipCtx->CompositeToSurface(nativeSurface, UltraCanvasTooltipManager::GetCompositePosition());
            }

            InvalidateWindowNative();
        } else if (_needsCaretComposition) {
            // Blink-phase-only frame: no widget rendered anything. Restore the
            // pixels under the caret from the surface its layer was drawn into
            // — the window content, or the popup hosting the focused widget —
            // then blend the caret back on top in its visible phase.
            if (caret.IsOnWindow(this) && !caretHost) {
                const Rect2Di& r = caret.GetRect();
                IRenderContext* layerCtx = renderContext.get();
                Rect2Dd region(r.x, r.y, r.width, r.height);
                if (caretLayer) {
                    // Popup surfaces are in popup-local coordinates.
                    Point2Df popupPos = caretLayer->GetPositionInWindow();
                    layerCtx = caretLayer->renderContext.get();
                    region = Rect2Dd(r.x - popupPos.x, r.y - popupPos.y, r.width, r.height);
                }
                if (layerCtx) {
                    layerCtx->FlushRegionToSurface(nativeSurface, region,
                                                   {(double)r.x, (double)r.y});
                    caret.Composite(this, nativeSurface);
                    InvalidateWindowNative();
                }
            }
        }

        _needsPopupGeometry = false;
        _needsWindowComposition = false;
        _needsCaretComposition = false;

        if (timed && (timing.laidOut || composites)) {
            timing.compositeMs = stepMs();
            onFrameRendered(timing);
        }
    }

    void UltraCanvasWindowBase::AddDirtyRectangle(const Rect2Di& windowRect) {
        // Clip to window bounds so off-window invalidations don't waste cycles.
        Rect2Di winBounds(0, 0, config_.width, config_.height);
        Rect2Di clipped = windowRect.Intersection(winBounds);
        if (clipped.width <= 0 || clipped.height <= 0) return;
        dirtyRectManager.Add(clipped);
    }

    namespace {
        // An overlay renderer may antialias a pixel or two past its rect (the
        // filer drag badge strokes a rounded border on its edge). Invalidating
        // exactly the rect leaves that fringe behind and it smears into a trail
        // as the overlay moves - so grow the repainted region a little.
        constexpr int kDragOverlayInvalidateMargin = 2;
        inline Rect2Di InflatedOverlayRect(const Rect2Di& r) {
            const int m = kDragOverlayInvalidateMargin;
            return Rect2Di(r.x - m, r.y - m, r.width + 2 * m, r.height + 2 * m);
        }
    }

    std::string UltraCanvasWindowBase::DeliverSaveDrop(const std::string& fileName,
                                                       const Point2Di& pointerWindow) {
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return std::string();
        // Answered while the event runs: the platform hands the folder back
        // to the source before its drop call returns.
        std::string folder;
        UCEvent event;
        event.type = UCEventType::Drop;
        event.targetWindow = GetWindowWeakPtr();
        event.nativeWindowHandle = GetNativeHandle();
        event.pointerWindow = pointerWindow;
        event.pointer = pointerWindow;
        event.dragMimeType = UltraCanvasFileDragIcon::kDragMimeType;
        event.dragData = fileName;
        event.dropFolderReply = [&folder](const std::string& f) {
            if (folder.empty()) folder = f;
        };
        app->DispatchEvent(event);
        return folder;
    }

    void UltraCanvasWindowBase::SetDragOverlay(UltraCanvasUIElement* owner,
                                               const Rect2Di& windowRect,
                                               WindowOverlayRenderer renderer) {
        if (!owner || !renderer) return;
        // The gesture that claimed the overlay keeps it until it clears it.
        if (dragOverlayOwner && dragOverlayOwner != owner) return;
        // Repaint what the overlay is leaving behind, then what it now covers.
        if (dragOverlayRenderer) AddDirtyRectangle(InflatedOverlayRect(dragOverlayRect));
        dragOverlayOwner = owner;
        dragOverlayRect = windowRect;
        dragOverlayRenderer = std::move(renderer);
        AddDirtyRectangle(InflatedOverlayRect(dragOverlayRect));
    }

    void UltraCanvasWindowBase::ClearDragOverlay(UltraCanvasUIElement* owner) {
        if (!dragOverlayRenderer || dragOverlayOwner != owner) return;
        AddDirtyRectangle(InflatedOverlayRect(dragOverlayRect));
        dragOverlayRenderer = nullptr;
        dragOverlayOwner = nullptr;
        dragOverlayRect = Rect2Di(0, 0, 0, 0);
    }

    void UltraCanvasWindowBase::CompositePopupShadow(PopupElement& pe, const Point2Dd& popupPos) {
        const PopupShadow shadow = pe.element->GetPopupShadow();
        if (!shadow.IsVisible()) {
            pe.shadowSurface.reset();
            return;
        }
        const Size2Di size = pe.element->GetSize();
        if (size.width <= 0 || size.height <= 0) return;

        const int left = shadow.MarginLeft();
        const int top = shadow.MarginTop();
        if (!pe.shadowSurface || pe.shadowDrawn != shadow || pe.shadowDrawnFor != size) {
            pe.shadowSurface = CreateRenderContext(
                    Size2Di(size.width + left + shadow.MarginRight(),
                            size.height + top + shadow.MarginBottom()),
                    nativeSurface);
            if (!pe.shadowSurface) return;
            pe.shadowSurface->Clear(Colors::Transparent);
            DrawSoftShadow(*pe.shadowSurface,
                           Rect2Dd(left + shadow.offset.x, top + shadow.offset.y, size.width, size.height),
                           shadow);
            pe.shadowDrawn = shadow;
            pe.shadowDrawnFor = size;
        }
        pe.shadowSurface->CompositeToSurfaceWithOpacity(nativeSurface,
                                                        {popupPos.x - left, popupPos.y - top},
                                                        pe.opacity);
    }

    namespace {
        // Every element of the tree: the next frame measures all text again.
        void InvalidateLayoutTree(UltraCanvasUIElement* element) {
            if (!element) return;
            element->InvalidateLayout();
            if (auto* container = dynamic_cast<UltraCanvasContainer*>(element)) {
                for (const auto& child : container->GetChildren()) InvalidateLayoutTree(child.get());
            }
        }
    }

    void UltraCanvasWindowBase::RefreshAfterFontChange() {
        InvalidateLayoutTree(this);
        AddDirtyRectangle(Rect2Di(0, 0, config_.width, config_.height));
        for (auto& pe : popupElements) {
            if (!pe.element) continue;
            InvalidateLayoutTree(pe.element);
            const Size2Di sz = pe.element->GetSize();
            pe.dirtyRectManager.Add(Rect2Di(0, 0, sz.width, sz.height));
        }
        RequestWindowComposition();
    }

    void UltraCanvasWindowBase::AddPopupDirtyRect(UltraCanvasUIElement* popup,
                                                  const Rect2Di& popupLocalRect) {
        if (!popup) return;
        for (auto& pe : popupElements) {
            if (pe.element == popup) {
                Size2Di sz = popup->GetSize();
                Rect2Di popupBounds(0, 0, sz.width, sz.height);
                Rect2Di clipped = popupLocalRect.Intersection(popupBounds);
                if (clipped.width > 0 && clipped.height > 0) {
                    pe.dirtyRectManager.Add(clipped);
                }
                return;
            }
        }
    }

    void UltraCanvasWindowBase::OpenPopup(const Point2Di& pos, UltraCanvasUIElement& elem, const PopupElementSettings& settings) {
        // Where the window was when its first popup opened (see
        // ClosePopupsIfWindowMoved); a submenu keeps its menu's
        if (popupElements.empty()) {
            _popupsOriginKnown = _created;
            if (_created) GetContentScreenOrigin(_popupsOrigin.x, _popupsOrigin.y);
        }
        for(auto it = popupElements.begin(); it != popupElements.end(); ++it) {
            if (it->element == &elem) {
                ReleasePopupHost(*it, false);
                popupElements.erase(it);
                break;
            }
        }
        PopupElementSettings opened = settings;
        if (opened.standing) {
            opened.closeByEscapeKey = false;
            opened.closeByClickOutside = false;
        }
        popupElements.push_back({&elem, opened, {}, 1.0f});   // opens opaque
        AddChild(elem.shared_from_this());
        elem.SetElementAbsolutePosition(pos);
        //elem.SetPosition(pos);
        elem.SetVisible(true);
        // One that stays open is below the ones that come and go
        elem.SetZIndex(settings.standing ? OverlayZOrder::Popups - 1 : OverlayZOrder::Popups);
        elem.isPopup = true;

        // Allocate the popup's own off-screen render context. Size guard handles the
        // case where the popup hasn't run a layout pass yet — it'll be resized in
        // UpdateAndRender once the real bounds are known.
        Size2Di sz = elem.GetSize();
        if (sz.width <= 0 || sz.height <= 0) sz = {1, 1};
        elem.renderContext = CreateRenderContext(sz, nativeSurface);

        // Seed the popup's dirty list so the first frame paints fully.
        popupElements.back().dirtyRectManager.Add(Rect2Di(0, 0, sz.width, sz.height));

        // Its own window, made now, shown once the popup is laid out and
        // drawn. No window may be made while the windows are being drawn: a
        // popup opened then gets its window on the next turn of the loop.
        if (g_windowsRendering == 0) {
            CreatePopupHost(popupElements.back());
        } else if (auto* app = UltraCanvasApplication::GetInstance()) {
            std::weak_ptr<UltraCanvasWindowBase> self = GetWindowWeakPtr();
            UltraCanvasUIElement* opened = &elem;
            app->PostToUIThread([self, opened]() {
                auto window = self.lock();
                if (!window) return;
                for (auto& pe : window->popupElements) {
                    if (pe.element == opened && !pe.host && !pe.hostFailed) {
                        window->CreatePopupHost(pe);
                        window->RequestRedraw();
                    }
                }
            });
        }

        elem.OnPopupOpened();
    }

    bool UltraCanvasWindowBase::CreatePopupHost(PopupElement& pe) {
        if (pe.host || pe.hostFailed) return pe.host != nullptr;
        // Not for a window that is itself a popup's or a tooltip's, nor one
        // not on screen: there the popup is composited as before.
        if (!g_popupsInOwnWindows || !_created || IsPopupHost() ||
            config_.type == WindowType::Tooltip || config_.type == WindowType::Popup || !pe.element) {
            pe.hostFailed = true;
            return false;
        }
        const Size2Di size = pe.element->GetSize();
        const Point2Di at = PopupScreenPosition(*this, *pe.element);
        WindowConfig config;
        config.title = "Popup";
        config.type = WindowType::Popup;
        config.standing = pe.settings.standing;
        if (config.standing) config.title = "Dock";
        config.width = std::max(1, size.width);
        config.height = std::max(1, size.height);
        config.minWidth = 1;
        config.minHeight = 1;
        config.resizable = false;
        config.minimizable = false;
        config.maximizable = false;
        config.closable = false;
        config.backgroundColor = Colors::Transparent;
        config.x = at.x;
        config.y = at.y;
#if defined(ULTRACANVAS_DISPLAY_WAYLAND)
        // Placed only by its parent on Wayland: a popup of this window, or
        // an overlay-layer surface beside a desktop on the layer shell
        config.parentWindow = this;
#else
        // Above this window only, as a native menu is: a window that comes
        // over this one - another program's, put in front without taking
        // the focus - covers its popup too, which otherwise floated above
        // it. Above every window (no parent) only where this window is not
        // in the ordinary stack: a desktop's, kept below every other, whose
        // bars' menus must still come over the applications' windows, and
        // one kept above the others.
        if (!PopupsAboveEveryWindow()) config.parentWindow = this;
#endif
        auto window = CreateWindow(config);
        if (!window || !window->IsCreated()) {
            debugOutput << "UltraCanvas: no window of its own for popup '" << pe.element->GetIdentifier()
                        << "'; it is composited onto its window" << std::endl;
            if (window) window->Close();
            pe.hostFailed = true;
            return false;
        }
        UltraCanvasWindowBase* host = window.get();
        // Left of or above the primary monitor's corner the place is
        // negative, which a window's configured position reads as "none
        // given" (Windows, macOS): the window was made at the system's
        // place - the menu of a program on such a monitor opened on another
        // one, or nowhere to be seen - and SyncPopupHost, comparing with
        // the configured position, never moved it. Put there now, as the
        // tooltip's window is.
        if (at.x < 0 || at.y < 0) host->SetWindowPosition(at.x, at.y);
        host->hostedPopupOwner = this;
        host->hostedPopup = pe.element;
        host->SelectMouseCursor(currentMouseCursor);
        pe.host = window;
        pe.hostShapeFor = Size2Di(0, 0);
        ApplyPopupInputRegion(pe);
        return true;
    }

    bool UltraCanvasWindowBase::PopupsAboveEveryWindow() const {
        switch (config_.type) {
            case WindowType::Desktop:
            case WindowType::Notification:
            case WindowType::Overlay:
            case WindowType::SessionLock:
                return true;
            default:
                return config_.alwaysOnTop;
        }
    }

    bool UltraCanvasWindowBase::SyncPopupHost(PopupElement& pe) {
        if (!pe.host) return false;
        UltraCanvasWindowBase* host = pe.host.get();
        if (!host->IsCreated()) {
            pe.host.reset();
            pe.hostFailed = true;
            return false;
        }
        UltraCanvasUIElement* p = pe.element;
        Size2Di size(0, 0);
        if (p) size = p->GetSize();
        // Shown while the popup is: visible, laid out, and not faded out to
        // nothing (a popup in its own window is shown in full above that).
        // Never while this window is minimised: it is not seen either.
        const bool shown = p && p->IsVisible() && pe.opacity > 0.0f && size.width > 0 && size.height > 0 &&
                           !IsMinimized();
        if (!shown) {
            if (host->IsWindowVisible()) host->Hide();
            return true;
        }
        int width = 0, height = 0;
        host->GetWindowSize(width, height);
        if (width != size.width || height != size.height) {
            host->SetWindowSize(size.width, size.height);
            pe.hostShapeFor = Size2Di(0, 0);
        }
        const Point2Di at = PopupScreenPosition(*this, *p);
        if (host->GetConfig().x != at.x || host->GetConfig().y != at.y) {
            host->SetWindowPosition(at.x, at.y);
        }
        if (!host->IsWindowVisible()) {
            host->Show();
        }
        return true;
    }

    void UltraCanvasWindowBase::UpdatePopupHostShape(PopupElement& pe) {
        UltraCanvasUIElement* p = pe.element;
        if (!pe.host || !p || !p->renderContext) return;
        const Size2Di size = p->GetSize();
        if (size.width <= 0 || size.height <= 0) return;
        if (pe.hostShapeFor != size) ApplyPopupInputRegion(pe);   // another scale, maybe
        pe.hostShapeFor = size;
        if (pe.host->ShowsTransparency()) {
            // The pixels' own transparency is the outline. One cut before,
            // while no compositing manager ran, goes.
            if (pe.hostCut) pe.host->SetNativeWindowShape({});
            pe.hostCut = false;
            return;
        }
#if !defined(ULTRACANVAS_DISPLAY_WAYLAND) && !defined(__APPLE__)
        // The popup's pixels at the window's physical size: its outline is
        // where they are opaque. (A Wayland surface and a macOS popup window
        // have an alpha channel: the transparent corners are transparent on
        // screen already.)
        UltraCanvasWindowBase* host = pe.host.get();
        int physicalWidth = 0, physicalHeight = 0;
        host->GetNativeWindowSize(physicalWidth, physicalHeight);
        if (physicalWidth <= 0 || physicalHeight <= 0) return;
        cairo_surface_t* image = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, physicalWidth, physicalHeight);
        if (cairo_surface_status(image) != CAIRO_STATUS_SUCCESS) {
            cairo_surface_destroy(image);
            return;
        }
        const double scale = static_cast<double>(physicalWidth) / size.width;
        cairo_surface_set_device_scale(image, scale, scale);
        p->renderContext->FlushToSurface(image, {0, 0});
        cairo_surface_flush(image);
        std::vector<Rect2Di> rects = OpaqueRects(cairo_image_surface_get_data(image),
                                                 cairo_image_surface_get_stride(image),
                                                 physicalWidth, physicalHeight);
        cairo_surface_destroy(image);
        // Nothing opaque (a popup not drawn yet): the whole window, rather
        // than none of it - but a dock that is out of sight for now is seen
        // by a pixel only, not as a black box.
        if (rects.empty() && pe.settings.standing) rects.emplace_back(0, 0, 1, 1);
        // Opaque all over: no outline of its own.
        if (rects.size() == 1 && rects[0] == Rect2Di(0, 0, physicalWidth, physicalHeight)) rects.clear();
        pe.hostCut = !rects.empty();
        host->SetNativeWindowShape(rects);
#endif
    }

    bool UltraCanvasWindowBase::SetPopupInputRegion(UltraCanvasUIElement& popup, const std::vector<Rect2Di>& rects) {
        for (auto& pe : popupElements) {
            if (pe.element != &popup) continue;
            if (pe.inputRegion != rects) {
                pe.inputRegion = rects;
                ApplyPopupInputRegion(pe);
            }
            return true;
        }
        return false;
    }

    void UltraCanvasWindowBase::ApplyPopupInputRegion(PopupElement& pe) {
        if (!pe.host || !pe.element || !pe.host->IsCreated()) return;
        int physicalWidth = 0, physicalHeight = 0;
        pe.host->GetNativeWindowSize(physicalWidth, physicalHeight);
        const int width = pe.host->GetConfig().width;
        const double scale = width > 0 && physicalWidth > 0 ? static_cast<double>(physicalWidth) / width : 1.0;
        std::vector<Rect2Di> rects;
        rects.reserve(pe.inputRegion.size());
        for (const Rect2Di& r : pe.inputRegion) {
            const int left = static_cast<int>(std::floor(r.x * scale));
            const int top = static_cast<int>(std::floor(r.y * scale));
            rects.emplace_back(left, top, static_cast<int>(std::ceil((r.x + r.width) * scale)) - left,
                               static_cast<int>(std::ceil((r.y + r.height) * scale)) - top);
        }
        pe.host->SetNativeInputRegion(rects);
    }

    void UltraCanvasWindowBase::ReleasePopupHost(PopupElement& pe, bool closeNow) {
        std::shared_ptr<UltraCanvasWindowBase> host = std::move(pe.host);
        pe.host.reset();
        if (!host) return;
        UltraCanvasWindowBase* window = host.get();
        window->hostedPopup = nullptr;
        window->hostedPopupOwner = nullptr;
        if (!window->IsCreated()) return;
        window->Hide();
        // Closed on the next turn of the loop: this may run inside a click
        // the window itself received (an item of a menu in it).
        auto* app = UltraCanvasApplication::GetInstance();
        if (!closeNow && app) {
            app->PostToUIThread([host]() { host->Close(); });
        } else {
            window->Close();
        }
    }

    void UltraCanvasWindowBase::ForgetPopupHost(UltraCanvasWindowBase* host) {
        for (auto& pe : popupElements) {
            if (pe.host.get() != host) continue;
            // Back onto this window; no new window for it
            pe.host.reset();
            pe.hostFailed = true;
            Size2Di sz(0, 0);
            if (pe.element) sz = pe.element->GetSize();
            if (sz.width > 0 && sz.height > 0) pe.dirtyRectManager.Add(Rect2Di(0, 0, sz.width, sz.height));
            RequestWindowComposition();
        }
    }

    void UltraCanvasWindowBase::ClosePopupsInOwnWindowsOnBlur() {
        bool any = false;
        for (const auto& pe : popupElements) {
            if (pe.host && pe.settings.closeByClickOutside) any = true;
        }
        auto* app = UltraCanvasApplication::GetInstance();
        if (!any || !app) return;
        // Once the focus has settled. Back on this window, or gone to a
        // dialog of it (one the popup opened, say), the popups stay. Gone to
        // another program, or to another window of this one - a second
        // document window brought to the front - they close: they are above
        // every window, and stayed floating over the window that came to
        // the front, belonging to one no longer seen.
        std::weak_ptr<UltraCanvasWindowBase> self = GetWindowWeakPtr();
        app->PostToUIThread([self]() {
            auto window = self.lock();
            auto* application = UltraCanvasApplication::GetInstance();
            if (!window || !application) return;
            if (window->IsSelfOrDialogOfSelf(application->GetFocusedWindow())) return;
            window->ClosePopupsClosedByClickOutside(true);
        });
    }

    bool UltraCanvasWindowBase::IsSelfOrDialogOfSelf(UltraCanvasWindowBase* other) {
        // Up the chain of transient parents (a dialog of a dialog of this
        // window), bounded in case a chain loops. A popup's own window counts
        // as the window it belongs to: where the focus follows the pointer
        // (X11 with no window manager) the menu's window takes it.
        for (int depth = 0; other && depth < 32; ++depth) {
            if (other == this) return true;
            other = other->IsPopupHost() ? other->GetPopupHostOwner() : other->GetParentWindow();
        }
        return false;
    }

    void UltraCanvasWindowBase::ClosePopupsClosedByClickOutside(bool ownWindowsOnly) {
        std::vector<UltraCanvasUIElement*> closing;
        for (const auto& pe : popupElements) {
            if ((pe.host || !ownWindowsOnly) && pe.settings.closeByClickOutside && pe.element) {
                closing.push_back(pe.element);
            }
        }
        // The newest first, as clicks outside them would close them; closing
        // one can close others (a menu its submenus)
        for (auto it = closing.rbegin(); it != closing.rend(); ++it) {
            bool stillOpen = false;
            for (const auto& pe : popupElements) stillOpen = stillOpen || pe.element == *it;
            if (stillOpen) ClosePopup(**it, ClosePopupReason::ClickOutside);
        }
    }

    void UltraCanvasWindowBase::ClosePopupsOnFramePress() {
        if (popupElements.empty()) return;
        ClosePopupsClosedByClickOutside(false);
    }

    void UltraCanvasWindowBase::ClosePopupsIfWindowMoved() {
        if (popupElements.empty() || !_created) return;
        Point2Di origin;
        GetContentScreenOrigin(origin.x, origin.y);
        const bool moved = _popupsOriginKnown && origin != _popupsOrigin;
        _popupsOrigin = origin;
        _popupsOriginKnown = true;
        if (moved) ClosePopupsClosedByClickOutside(false);
    }

    void UltraCanvasWindowBase::MovePopupHostsWithWindow() {
        bool any = false;
        // Only the windows on screen: one not shown yet is placed when its
        // popup has been drawn, not shown empty here
        for (auto& pe : popupElements) {
            if (pe.host && pe.host->IsWindowVisible()) {
                SyncPopupHost(pe);
                any = true;
            }
        }
        // And again at the next frame, should the window still be moving
        if (any) _needsPopupHostSync = true;
    }

    UltraCanvasWindowBase* UltraCanvasWindowBase::GetPopupWindow(const UltraCanvasUIElement& popup) const {
        for (const auto& pe : popupElements) {
            if (pe.element == &popup) return pe.host.get();
        }
        return nullptr;
    }

    UltraCanvasUIElement* UltraCanvasWindowBase::FindElementAtPoint(const Point2Df& pos, bool interactiveElementOnly) {
        // Past the window's edges only a popup in a window of its own can be
        // under the pointer: the newest first.
        if (!GetBounds().Contains(pos)) {
            for (auto it = popupElements.rbegin(); it != popupElements.rend(); ++it) {
                UltraCanvasUIElement* p = it->element;
                if (!p || !it->host || !p->IsVisible()) continue;
                if (!p->GetBounds().Contains(pos)) continue;
                if (auto* container = dynamic_cast<UltraCanvasContainer*>(p)) {
                    if (UltraCanvasUIElement* hit = container->FindElementAtPoint(pos, interactiveElementOnly)) return hit;
                }
                if (interactiveElementOnly && !p->IsInteractive()) return nullptr;
                return p;
            }
            return nullptr;
        }
        return UltraCanvasContainer::FindElementAtPoint(pos, interactiveElementOnly);
    }

    bool UltraCanvasWindowBase::ClosePopup(UltraCanvasUIElement& elem, ClosePopupReason reason) {
        if (elem.isPopup) {
            for(auto it = popupElements.begin(); it != popupElements.end(); ++it) {
                if (it->element == &elem) {
                    if (elem.OnPopupAboutToClose(reason)) {
                        ReleasePopupHost(*it, false);
                        popupElements.erase(it);
                        elem.isPopup = false;
                        elem.SetVisible(false);
                        elem.renderContext.reset();
                        elem.OnPopupClosed(reason);
                        try {
                            // catch in case elem is not shared (but it should never happens)
                            RemoveChild(elem.shared_from_this());
                        } catch (const std::exception& ex) {}
                        // Closing a popup uncovers window pixels, so we need a full
                        // window recomposite to refresh the area underneath.
                        RequestWindowComposition();
                        return true;
                    } else {
                        return false;
                    }
                }
            }
        }
        return true;
    }

    bool UltraCanvasWindowBase::SetPopupOpacity(UltraCanvasUIElement& elem, float opacity) {
        // NaN reads as opaque: a popup must never go missing by accident.
        if (!(opacity >= 0.0f)) opacity = (opacity < 0.0f) ? 0.0f : 1.0f;
        opacity = std::min(opacity, 1.0f);
        for (auto& pe : popupElements) {
            if (pe.element == &elem) {
                if (pe.opacity != opacity) {
                    pe.opacity = opacity;
                    // Only the composite changes: the popup's surface is as it was.
                    RequestWindowComposition();
                    // In a window of its own it is shown or hidden, in full
                    if (pe.host) _needsPopupHostSync = true;
                }
                return true;
            }
        }
        return false;
    }

    float UltraCanvasWindowBase::GetPopupOpacity(const UltraCanvasUIElement& elem) const {
        for (const auto& pe : popupElements) {
            if (pe.element == &elem) return pe.opacity;
        }
        return 1.0f;
    }

    bool UltraCanvasWindowBase::HandlePopupEscapeKey(const UCEvent& event) {
        if (event.virtualKey != UCKeys::Escape || !event.IsKeyboardEvent()) return false;
        // The release of a press that closed a popup: the press was the
        // popup's, and so is its release. It used to count as a second
        // Escape and close the popup under it - a submenu's menu, the list a
        // styles list stood beside - or, with none left, the window.
        if (event.type == UCEventType::KeyUp && escapePressClosedPopup) {
            escapePressClosedPopup = false;
            return true;
        }
        if (event.type == UCEventType::KeyDown) escapePressClosedPopup = false;
        PopupElement* top = GetActivePopupElement();
        if (!top || !top->element || !top->settings.closeByEscapeKey) return false;
        if (event.type == UCEventType::KeyDown) {
            ClosePopup(*top->element, ClosePopupReason::EscapeKey);
            escapePressClosedPopup = true;
        }
        // A release whose press went elsewhere, or a text event carrying
        // the key, closes nothing either: the popup's key all the same.
        return true;
    }

    PopupElement* UltraCanvasWindowBase::GetActivePopupElement() {
        // The newest. Not one that stays open (a dock): it is a part of the
        // window, which goes on taking its events beside it.
        for (auto it = popupElements.rbegin(); it != popupElements.rend(); ++it) {
            if (!it->settings.standing) return &*it;
        }
        return nullptr;
    }

    void UltraCanvasWindowBase::CloseAllPopups() {
        // Teardown-only path (window destruction / PerformClose): force every popup fully
        // closed regardless of any OnPopupAboutToClose veto — a dying window cannot keep a
        // popup open. Pop one entry at a time so we never iterate a container that ClosePopup-
        // style cleanup could mutate; this also guarantees each popup is visited exactly once.
        bool closedAny = !popupElements.empty();
        while (!popupElements.empty()) {
            UltraCanvasUIElement* elem = popupElements.back().element;
            ReleasePopupHost(popupElements.back(), true);
            popupElements.pop_back();
            if (!elem) continue;
            elem->isPopup = false;
            elem->SetVisible(false);
            elem->renderContext.reset();
            elem->OnPopupClosed(ClosePopupReason::Manual);
            try {
                // catch in case elem is not shared (but it should never happens)
                RemoveChild(elem->shared_from_this());
            } catch (const std::exception& ex) {}
        }
        if (closedAny) {
            // Closing popups uncovers window pixels, so request a recomposite (harmless
            // flag set if the window is already tearing down).
            RequestWindowComposition();
        }
    }

    bool UltraCanvasWindowBase::Create(const WindowConfig& config) {
        config_ = config;
        return Create();
    }

    bool UltraCanvasWindowBase::Create() {
        _state = WindowState::Normal;
        _created = false;

        ContainerStyle containerStyle;
        // enableWindowScrolling governs window scrolling as a whole. When off, the
        // window neither forces nor auto-shows scrollbars: its content is expected to
        // fill it (e.g. an app that lays out its own chrome). Previously only the
        // forced flags were tied to this, leaving autoShowScrollbars at its default of
        // true — so a non-scrolling window still popped a scrollbar the moment content
        // overflowed by a pixel, and once one bar stole track width the fixed-size
        // content overflowed the other axis and both bars stuck.
        containerStyle.forceShowVerticalScrollbar = config_.enableWindowScrolling;
        containerStyle.forceShowHorizontalScrollbar = config_.enableWindowScrolling;
        containerStyle.autoShowScrollbars = config_.enableWindowScrolling;
        SetContainerStyle(containerStyle);
        SetBackgroundColor(config_.backgroundColor);

        auto application = UltraCanvasApplication::GetInstance();
        SetBounds(Rect2Di(0, 0, config_.width, config_.height));

        if (CreateNative()) {
            renderContext = CreateRenderContext(Size2Di(config_.width, config_.height), nativeSurface);
            if (renderContext) {
                UltraCanvasApplication::GetInstance()->RegisterWindow(std::dynamic_pointer_cast<UltraCanvasWindowBase>(shared_from_this()));
                _created = true;
                // Seed full-window dirty rect so the first frame paints.
                AddDirtyRectangle(Rect2Di(0, 0, config_.width, config_.height));
                // A window that belongs to another and was given no place
                // opens over it, on its monitor. Unplaced, Windows and macOS
                // put it at their default on the primary monitor, wherever
                // the parent is; X11 window managers vary.
                if (config_.parentWindow && config_.parentWindow != this &&
                    config_.x < 0 && config_.y < 0 &&
                    (config_.type == WindowType::Standard || config_.type == WindowType::Dialog)) {
                    CenterOnParent(config_.parentWindow);
                } else if (!config_.parentWindow && config_.type == WindowType::Standard) {
                    // The application's first window: on the monitor it was
                    // started from (UltraCanvasLaunchScreen.h).
                    if (config_.x < 0 && config_.y < 0) OpenOnStartScreen();
                    ForgetStartScreen();
                }
            } else {
                debugOutput << "UltraCanvasWindowBase::Create CreateRenderContext failed" << std::endl;
            }
        }
        return _created;
    }

    bool UltraCanvasWindowBase::Close() {
        if (!_created || _state == WindowState::Closing 
            || _state == WindowState::Closed) {
            return false;
        }
        debugOutput << "UltraCanvas: Window close requested this=" << this << std::endl;
        if (!onWindowClosing || onWindowClosing()) {
            PerformClose();
            return true;
        }
        // The application kept the window open - most often to ask whether
        // to save. Asked from a minimized window (another program's "Close",
        // a taskbar menu) the question would sit unseen and the close look
        // as if it did nothing: the window comes back to ask it.
        if (_created && IsMinimized()) {
            Restore();
            RaiseAndFocus();
        }
        return false;
    }

    void UltraCanvasWindowBase::PerformClose() {
        if (!_created || _state == WindowState::Closing
            || _state == WindowState::Closed) {
            return;
        }
        debugOutput << "UltraCanvas: Window perform close this=" << this << std::endl;
        _state = WindowState::Closing;

        // A popup's own window closed by someone else (every window closed
        // at once): its popup goes back onto the window it belongs to.
        if (hostedPopupOwner) {
            UltraCanvasWindowBase* owner = hostedPopupOwner;
            hostedPopupOwner = nullptr;
            hostedPopup = nullptr;
            owner->ForgetPopupHost(this);
        }

        CloseAllPopups();

        // Transient children (dialogs, modal popups parented to this window)
        // must not outlive their parent: an orphaned modal child keeps
        // swallowing the whole application's input with its parent gone.
        UltraCanvasApplication::GetInstance()->CloseChildWindows(this);

        UltraCanvasApplication::GetInstance()->CleanupWindowReferences(this);

        DestroyNative();
        _created = false;
        _state = WindowState::Closed;

        if (onWindowClosed) {
            onWindowClosed();
        }
    }

    bool UltraCanvasWindowBase::GetPixelColor(int x, int y, Color& out) {
        if (!nativeSurface) return false;
        if (x < 0 || y < 0 || x >= config_.width || y >= config_.height) return false;

        // The native surface is a cairo surface on every backend (xlib/image/
        // quartz). It may not be an image surface, so copy the wanted pixel
        // through a 1x1 image surface; cairo handles the backend readback and
        // the device scale of HiDPI surfaces.
        cairo_surface_t* src = static_cast<cairo_surface_t*>(nativeSurface);
        cairo_surface_flush(src);
        cairo_surface_t* dst = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
        if (cairo_surface_status(dst) != CAIRO_STATUS_SUCCESS) {
            cairo_surface_destroy(dst);
            return false;
        }
        cairo_t* cr = cairo_create(dst);
        cairo_set_source_surface(cr, src, -x, -y);
        cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_NEAREST);
        cairo_paint(cr);
        cairo_destroy(cr);
        cairo_surface_flush(dst);

        const unsigned char* data = cairo_image_surface_get_data(dst);
        if (!data) {
            cairo_surface_destroy(dst);
            return false;
        }
        uint32_t px = *reinterpret_cast<const uint32_t*>(data);   // premultiplied ARGB
        uint8_t a = (px >> 24) & 0xFF;
        uint8_t r = (px >> 16) & 0xFF;
        uint8_t g = (px >> 8) & 0xFF;
        uint8_t b = px & 0xFF;
        if (a > 0 && a < 255) {   // un-premultiply
            r = (uint8_t)std::min(255, r * 255 / a);
            g = (uint8_t)std::min(255, g * 255 / a);
            b = (uint8_t)std::min(255, b * 255 / a);
        }
        out = Color(r, g, b, a ? a : 255);
        cairo_surface_destroy(dst);
        return true;
    }

    bool UltraCanvasWindowBase::SelectMouseCursor(UCMouseCursor ptr) {
        if (currentMouseCursor != ptr) {
            if (UltraCanvasApplication::GetInstance()->SelectMouseCursorNative(this, ptr)) {
                currentMouseCursor = ptr;
                // The pointer over a popup in its own window is over that
                // window: it shows the same pointer
                for (auto& pe : popupElements) {
                    if (pe.host) pe.host->SelectMouseCursor(ptr);
                }
                return true;
            }
        }
        return false;
    }

    bool UltraCanvasWindowBase::SelectMouseCursor(UCMouseCursor ptr, const char* filename, int hotspotX, int hotspotY) {
        if (currentMouseCursor != ptr) {
            if (UltraCanvasApplication::GetInstance()->SelectMouseCursorNative(this, ptr, filename, hotspotX, hotspotY)) {
                currentMouseCursor = ptr;
                return true;
            }
        }
        return false;
    }


    void UltraCanvasWindowBase::CancelBusyPointerTimers() {
        auto* app = UltraCanvasApplication::GetInstance();
        if (app) {
            if (busyPointerDelayTimer != InvalidTimerId) app->StopTimer(busyPointerDelayTimer);
            if (busyPointerHoldTimer != InvalidTimerId) app->StopTimer(busyPointerHoldTimer);
        }
        busyPointerDelayTimer = InvalidTimerId;
        busyPointerHoldTimer = InvalidTimerId;
    }

    void UltraCanvasWindowBase::ShowBusyPointer(int delayMs, int holdMs, UCMouseCursor shape) {
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return;
        // A second launch while the first is still counting down restarts the
        // wait: the newest one decides when the pointer changes and for how
        // long it stays changed.
        CancelBusyPointerTimers();
        busyPointerShape = shape;
        if (delayMs <= 0) {
            ShowBusyPointerNow(holdMs);
            return;
        }
        auto alive = busyPointerAlive;
        busyPointerDelayTimer = app->StartTimer(
                (unsigned int)delayMs, false, [this, alive, holdMs](TimerId) {
                    if (!alive->load()) return;
                    busyPointerDelayTimer = InvalidTimerId;
                    ShowBusyPointerNow(holdMs);
                });
    }

    void UltraCanvasWindowBase::ShowBusyPointerNow(int holdMs) {
        busyPointerVisible = true;
        SelectMouseCursor(busyPointerShape);
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app || holdMs <= 0) return;
        auto alive = busyPointerAlive;
        busyPointerHoldTimer = app->StartTimer(
                (unsigned int)holdMs, false, [this, alive](TimerId) {
                    if (!alive->load()) return;
                    busyPointerHoldTimer = InvalidTimerId;
                    HideBusyPointer();
                });
    }

    void UltraCanvasWindowBase::HideBusyPointer() {
        CancelBusyPointerTimers();
        if (!busyPointerVisible) return;
        busyPointerVisible = false;
        // Back to whatever the pointer is over. The hovered element is the
        // application's, so a pointer that has not moved since the launch gets
        // its own cursor back without waiting for the next move.
        UCMouseCursor restored = GetMouseCursor();
        auto* app = UltraCanvasApplication::GetInstance();
        if (app) {
            UltraCanvasUIElement* hovered = app->GetHoveredElement();
            if (hovered && hovered->GetWindow() == this) restored = hovered->GetMouseCursor();
        }
        SelectMouseCursor(restored);
    }

    UltraCanvasWindowBase* UltraCanvasWindowBase::GetParentWindow() {
        if (config_.parentWindow && !UltraCanvasApplication::GetInstance()->IsWindowRegistered(config_.parentWindow)) {
            config_.parentWindow = nullptr;
        }
        return config_.parentWindow;
    }

    void UltraCanvasWindowBase::GetScreenBounds(int& x, int& y, int& width, int& height) const {
        x = 0;
        y = 0;
        GetScreenSize(width, height);
    }

    void UltraCanvasWindowBase::CenterOnScreen() {
        // Screen bounds and window position are in native space (physical px on
        // X11/Windows); use the native window size so both terms match on HiDPI.
        int sx = 0, sy = 0, sw = 0, sh = 0;
        GetScreenBounds(sx, sy, sw, sh);
        int ww = 0, wh = 0;
        GetNativeWindowSize(ww, wh);
        if (sw > 0 && sh > 0) {
            int x = sx + (sw - ww) / 2;
            int y = sy + (sh - wh) / 2;
            SetWindowPosition(x, y);
        }
    }

    void UltraCanvasWindowBase::CenterOnParent(UltraCanvasWindowBase* parent) {
        if (!parent) {
            CenterOnScreen();
            return;
        }
        // Use the parent's live screen position: the cached config position can
        // be stale on platforms that don't report window moves (X11), which
        // would center the dialog where the parent was created rather than
        // where the user has since moved it.
        int parentX = 0, parentY = 0, parentW = 0, parentH = 0;
        parent->GetWindowPosition(parentX, parentY);
        parent->GetNativeWindowSize(parentW, parentH);
        int ww = 0, wh = 0;
        GetNativeWindowSize(ww, wh);
        int x = parentX + (parentW - ww) / 2;
        int y = parentY + (parentH - wh) / 2;

        // Keep the window entirely on the parent's monitor.
        int sx = 0, sy = 0, sw = 0, sh = 0;
        parent->GetScreenBounds(sx, sy, sw, sh);
        if (sw > 0 && sh > 0) {
            x = std::max(sx, std::min(x, sx + sw - ww));
            y = std::max(sy, std::min(y, sy + sh - wh));
        }
        SetWindowPosition(x, y);
    }

    UltraCanvasWindowBase* UltraCanvasWindowBase::FindActiveWindow(const UltraCanvasWindowBase* exclude) {
        auto* app = UltraCanvasApplication::GetInstance();
        if (!app) return nullptr;
        UltraCanvasWindowBase* focused = app->GetFocusedWindow();
        if (focused && focused != exclude) return focused;
        for (auto& win : app->GetWindows()) {
            if (win && win.get() != exclude && win->IsWindowVisible() &&
                win->GetConfig().type != WindowType::Dialog &&
                win->GetConfig().type != WindowType::Tooltip &&
                win->GetConfig().type != WindowType::Popup) {
                return win.get();
            }
        }
        return nullptr;
    }

    void UltraCanvasWindowBase::CenterOnActiveWindow() {
        if (UltraCanvasWindowBase* active = FindActiveWindow(this)) CenterOnParent(active);
    }

    namespace {
        // Read and written on the UI thread only.
        LaunchScreen g_requestedScreen;

        // Centred on `area`; a window larger than it keeps its title bar and
        // left edge on it.
        void PlaceOnArea(UltraCanvasWindowBase& window, const Rect2Di& area) {
            int width = 0, height = 0;
            window.GetNativeWindowSize(width, height);
            // Twice at most: on a monitor of another scale the window changes
            // its size in pixels as it arrives.
            for (int pass = 0; pass < 2; ++pass) {
                window.SetWindowPosition(area.x + std::max(0, (area.width - width) / 2),
                                         area.y + std::max(0, (area.height - height) / 2));
                int w = 0, h = 0;
                window.GetNativeWindowSize(w, h);
                if (w == width && h == height) break;
                width = w;
                height = h;
            }
        }
    }

    void UltraCanvasWindowBase::OpenOnStartScreen() {
        LaunchScreen start;
        if (!GetStartScreen(start)) return;
        // One monitor: the platform's own place for a new window is right.
        const std::vector<DesktopScreenInfo> screens = UltraCanvasDesktopShell::ListScreens();
        if (screens.size() < 2) return;
        const int cx = start.x + start.width / 2, cy = start.y + start.height / 2;
        const bool there = std::any_of(screens.begin(), screens.end(), [cx, cy](const DesktopScreenInfo& s) {
            return cx >= s.x && cx < s.x + s.width && cy >= s.y && cy < s.y + s.height;
        });
        if (there) PlaceOnArea(*this, Rect2Di(start.x, start.y, start.width, start.height));
    }

    bool UltraCanvasWindowBase::MoveToScreenArea(const Rect2Di& area) {
        if (!_created || area.width <= 0 || area.height <= 0 || _state == WindowState::Fullscreen) return false;
        int x = 0, y = 0, width = 0, height = 0;
        GetScreenBounds(x, y, width, height);
        const int cx = x + width / 2, cy = y + height / 2;
        if (cx >= area.x && cx < area.x + area.width && cy >= area.y && cy < area.y + area.height) return false;
        const bool maximized = _state == WindowState::Maximized;
        if (maximized) Restore();
        PlaceOnArea(*this, area);
        if (maximized) Maximize();
        return true;
    }

    bool UltraCanvasWindowBase::MoveToScreenOfWindow(UltraCanvasWindowBase* referenceWindow) {
        if (!referenceWindow || referenceWindow == this) return false;
        int x = 0, y = 0, width = 0, height = 0;
        referenceWindow->GetScreenBounds(x, y, width, height);
        return MoveToScreenArea(Rect2Di(x, y, width, height));
    }

    void UltraCanvasWindowBase::SetRequestedScreen(const LaunchScreen* screen) {
        g_requestedScreen = screen ? *screen : LaunchScreen();
    }

    void UltraCanvasWindowBase::FollowRequestedScreen(bool beingShown) {
        if (!g_requestedScreen.IsValid() || (!beingShown && !g_requestedScreen.moveOpenWindow)) return;
        if (config_.type != WindowType::Standard && config_.type != WindowType::Dialog) return;
        const Rect2Di area(g_requestedScreen.x, g_requestedScreen.y, g_requestedScreen.width,
                           g_requestedScreen.height);
        UltraCanvasWindowBase* parent = GetParentWindow();
        if (parent && parent != this) {
            // A dialog goes where its window goes, and over it.
            if (beingShown) return;
            parent->FollowRequestedScreen(false);
            int x = 0, y = 0, width = 0, height = 0;
            parent->GetScreenBounds(x, y, width, height);
            MoveToScreenArea(Rect2Di(x, y, width, height));
            return;
        }
        MoveToScreenArea(area);
    }

    void UltraCanvasWindowBase::CenterOnScreenOfWindow(UltraCanvasWindowBase* referenceWindow) {
        if (!referenceWindow) {
            CenterOnScreen();
            return;
        }
        int sx = 0, sy = 0, sw = 0, sh = 0;
        referenceWindow->GetScreenBounds(sx, sy, sw, sh);
        int ww = 0, wh = 0;
        GetNativeWindowSize(ww, wh);
        if (sw > 0 && sh > 0) {
            int x = sx + (sw - ww) / 2;
            int y = sy + (sh - wh) / 2;
            SetWindowPosition(x, y);
        }
    }

    void UltraCanvasWindowBase::SetTransientParent(UltraCanvasWindowBase* parent) {
        if (parent && parent != this) {
            config_.parentWindow = parent;
        }
    }

    std::shared_ptr<UltraCanvasWindow> CreateWindow() {
        auto win = std::make_shared<UltraCanvasWindow>();
        return win;
    }

    std::shared_ptr<UltraCanvasWindow> CreateWindow(const WindowConfig& config) {
        auto win = std::make_shared<UltraCanvasWindow>();
        win->Create(config);
        return win;
    }

} // namespace UltraCanvas