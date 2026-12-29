// OS/WASM/UltraCanvasWASMWindow.cpp
// WebAssembly (Emscripten) platform window implementation
// Version: 2.6.0 - a wheel event goes on as the travel it measured (UCEvent::wheelNotches) instead of
//                  being added up into whole notches here
// Version: 2.5.1 - SetWindowSize notes the size at once, as the other platforms do: a dialog fitted
//                  to its content was centred with the size it had before, too low on the page
// Version: 2.5.0 - a Standard window opened over the page's own is framed like a dialog;
//                  the title bar has a close button (WindowCloseRequest) and maximizes or
//                  restores the window on a double click; a framed Standard window is fitted
//                  into the browser window, and centred in it when it has no position
// Version: 2.4.0 - a maximized window follows the browser viewport (FollowViewport), and the
//                  page shows no scrollbars under it
// Version: 2.3.0 - a dialog's frame: a title bar above its canvas, dragged to move it
// Version: 2.2.0 - a click leaves the keyboard with the input method textarea
//   while the window types through it; that focus move is not a window blur
// Version: 2.1.0 - the first presented frame is logged with its time since navigation start
// Version: 2.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "../../include/UltraCanvasApplication.h"
#include "UltraCanvasWASMWindow.h"
#include "UltraCanvasWASMApplication.h"
#include "../../include/UltraCanvasDebug.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace UltraCanvas {
    namespace {
        // The windows by id, for the page's title bars to report a drag to.
        std::map<unsigned long, UltraCanvasWASMWindow*>& WindowsById() {
            static std::map<unsigned long, UltraCanvasWASMWindow*> windows;
            return windows;
        }
    }
}

// Called from a window's title bar in the page when a drag ends.
extern "C" EMSCRIPTEN_KEEPALIVE void UltraCanvasWASM_FrameMoved(int id, int x, int y) {
    UltraCanvas::UltraCanvasWASMWindow::FrameMoved(static_cast<unsigned long>(id), x, y);
}

// Called from a window's title bar when its close button is clicked.
extern "C" EMSCRIPTEN_KEEPALIVE void UltraCanvasWASM_FrameCloseClicked(int id) {
    UltraCanvas::UltraCanvasWASMWindow::FrameCloseClicked(static_cast<unsigned long>(id));
}

// Called from a window's title bar when it is double-clicked.
extern "C" EMSCRIPTEN_KEEPALIVE void UltraCanvasWASM_FrameDoubleClicked(int id) {
    UltraCanvas::UltraCanvasWASMWindow::FrameDoubleClicked(static_cast<unsigned long>(id));
}

namespace UltraCanvas {

    unsigned long UltraCanvasWASMWindow::lastWindowId = 0;
    unsigned long UltraCanvasWASMWindow::pageWindowId = 0;

    void UltraCanvasWASMWindow::FrameMoved(unsigned long id, int x, int y) {
        const auto it = WindowsById().find(id);
        if (it == WindowsById().end()) return;
        UltraCanvasWASMWindow* win = it->second;
        // As a window system reports a move: the base keeps config_.x / y
        // and tells onWindowMove.
        UCEvent event = win->MakeInputEvent(UCEventType::WindowMove);
        event.pointer = { x, y };
        win->PushToApplication(event);
    }

    void UltraCanvasWASMWindow::FrameCloseClicked(unsigned long id) {
        const auto it = WindowsById().find(id);
        if (it == WindowsById().end()) return;
        // As a window manager's close button asks: the window's
        // onWindowClosing can still keep it open (to ask about saving).
        it->second->PushToApplication(it->second->MakeInputEvent(UCEventType::WindowCloseRequest));
    }

    void UltraCanvasWASMWindow::FrameDoubleClicked(unsigned long id) {
        const auto it = WindowsById().find(id);
        if (it == WindowsById().end()) return;
        UltraCanvasWASMWindow* win = it->second;
        if (win->_state == WindowState::Maximized) win->Restore();
        else if (win->config_.resizable && win->config_.maximizable) win->Maximize();
    }

    void UltraCanvasWASMWindow::FollowViewport() {
        for (const auto& [id, win] : WindowsById()) {
            if (!win || !win->canvasCreated) continue;
            // Browser zoom changes the pixel ratio along with the size: the
            // backing store is rebuilt for it, as a desktop window moved to
            // a screen of another scale is.
            if (win->RefreshDeviceScale()) win->HandleDeviceScaleChange();
            if (win->_state == WindowState::Maximized) win->Maximize();
            else if (win->HasFrame()) win->KeepFrameReachable();
        }
    }

    void UltraCanvasWASMWindow::FitIntoViewport() {
        int viewW = 0, viewH = 0;
        GetScreenSize(viewW, viewH);
        if (viewW <= 0 || viewH <= 0) return;
        const int roomH = viewH - kTitleBarHeight;
        if (config_.type == WindowType::Standard &&
            (config_.width > viewW || config_.height > roomH)) {
            // Never below the window's own minimum: on a page that small the
            // window overhangs it, and its title bar still moves it.
            config_.width = std::max(std::min(config_.width, viewW), std::min(config_.minWidth, config_.width));
            config_.height = std::max(std::min(config_.height, roomH), std::min(config_.minHeight, config_.height));
            // The base sized the window's content before CreateNative().
            SetBounds(Rect2Di(0, 0, config_.width, config_.height));
        }
        if (config_.x < 0 && config_.y < 0) {
            config_.x = std::max(0, (viewW - config_.width) / 2);
            config_.y = kTitleBarHeight + std::max(0, (roomH - config_.height) / 2);
        }
    }

    void UltraCanvasWASMWindow::KeepFrameReachable() {
        int viewW = 0, viewH = 0;
        GetScreenSize(viewW, viewH);
        if (viewW <= 0 || viewH <= 0) return;
        // The bounds a drag keeps the title bar in (CreateTitleBar).
        const int x = std::min(std::max(config_.x, 80 - config_.width), viewW - 80);
        const int y = std::min(std::max(config_.y, kTitleBarHeight), viewH - 8);
        if (x != config_.x || y != config_.y) SetWindowPosition(x, y);
    }

// ===== CONSTRUCTOR / DESTRUCTOR =====

    UltraCanvasWASMWindow::UltraCanvasWASMWindow() = default;

    UltraCanvasWASMWindow::~UltraCanvasWASMWindow() {
        DestroyNative();
    }

// ===== WINDOW LIFECYCLE =====

    bool UltraCanvasWASMWindow::CreateNative() {
        if (canvasCreated) {
            return true;
        }

        windowId = ++lastWindowId;
        WindowsById()[windowId] = this;
        canvasId = "ultracanvas-window-" + std::to_string(windowId);
        canvasSelector = "#" + canvasId;

        RefreshDeviceScale();

        // The first Standard window is the page's own; every later one
        // opens over it, framed, as does every dialog.
        if (config_.type == WindowType::Standard) {
            const bool pageTaken = pageWindowId != 0 && WindowsById().count(pageWindowId) != 0;
            if (!pageTaken) pageWindowId = windowId;
            framed = pageTaken;
        } else {
            framed = config_.type == WindowType::Dialog;
        }
        if (framed) FitIntoViewport();

        if (config_.type == WindowType::Fullscreen) {
            GetScreenSize(config_.width, config_.height);
            config_.x = 0;
            config_.y = 0;
        }

        CreateCanvasElement();
        canvasCreated = true;

        if (!RecreateNativeSurface()) {
            DestroyCanvasElement();
            canvasCreated = false;
            return false;
        }

        RegisterEventCallbacks();
        return true;
    }

    void UltraCanvasWASMWindow::DestroyNative() {
        if (!canvasCreated) {
            return;
        }
        UnregisterEventCallbacks();
        if (nativeSurface) {
            cairo_surface_destroy(static_cast<cairo_surface_t*>(nativeSurface));
            nativeSurface = nullptr;
        }
        DestroyCanvasElement();
        canvasCreated = false;
        WindowsById().erase(windowId);
    }

// ===== CANVAS ELEMENT =====

    void UltraCanvasWASMWindow::CreateCanvasElement() {
        const int x = (config_.x >= 0) ? config_.x : 0;
        // A framed window's title bar stays on the page, above its canvas.
        const int y = std::max(config_.y >= 0 ? config_.y : 0, HasFrame() ? kTitleBarHeight : 0);
        config_.y = y;
        EM_ASM({
            var id = UTF8ToString($0);
            var canvas = document.getElementById(id);
            if (!canvas) {
                canvas = document.createElement('canvas');
                canvas.id = id;
                document.body.appendChild(canvas);
            }
            canvas.tabIndex = 0;                 // focusable, receives focus on click
            canvas.style.position = 'absolute';
            canvas.style.left = $1 + 'px';
            canvas.style.top = $2 + 'px';
            canvas.style.outline = 'none';
            canvas.style.touchAction = 'none';   // gestures go to the app, not the page
            canvas.style.display = 'none';       // shown by Show()
            window.__ultracanvasZ = (window.__ultracanvasZ || 1000) + 1;
            canvas.style.zIndex = window.__ultracanvasZ;
            canvas.oncontextmenu = function(e) { e.preventDefault(); };
        }, canvasId.c_str(), x, y);
        if (HasFrame()) CreateTitleBar();
        UpdateCanvasElementGeometry();
    }

    void UltraCanvasWASMWindow::CreateTitleBar() {
        EM_ASM({
            var id = UTF8ToString($0);
            var canvas = document.getElementById(id);
            if (!canvas) return;
            var height = $3;
            var bar = document.createElement('div');
            bar.id = id + '-titlebar';
            var s = bar.style;
            s.position = 'absolute';
            s.left = canvas.style.left;
            s.top = (parseFloat(canvas.style.top) - height) + 'px';
            s.height = height + 'px';
            s.boxSizing = 'border-box';
            s.padding = '0 0 0 12px';
            s.display = 'none';                     // shown with the canvas
            s.alignItems = 'center';
            s.background = '#e8ecf2';
            s.color = '#1f2933';
            s.font = '600 13px system-ui, -apple-system, "Segoe UI", Ubuntu, sans-serif';
            s.borderRadius = '6px 6px 0 0';
            s.boxShadow = '0 0 0 1px #c3cad4';
            s.cursor = 'move';
            s.userSelect = 'none';
            s.overflow = 'hidden';
            s.touchAction = 'none';
            s.zIndex = canvas.style.zIndex;
            var title = document.createElement('span');
            title.className = 'uc-titlebar-title';
            title.style.flex = '1 1 auto';
            title.style.minWidth = '0';
            title.style.whiteSpace = 'nowrap';
            title.style.overflow = 'hidden';
            title.style.textOverflow = 'ellipsis';
            title.textContent = UTF8ToString($2);
            bar.appendChild(title);
            var windowId = $1;
            // The backend's exports, looked up when used: by name in the
            // generated script, or on Module. (No commas outside parentheses
            // here: they would split the EM_ASM macro's arguments.)
            var movedExport = function() {
                return typeof _UltraCanvasWASM_FrameMoved === 'function'
                    ? _UltraCanvasWASM_FrameMoved : Module['_UltraCanvasWASM_FrameMoved'];
            };
            var closeExport = function() {
                return typeof _UltraCanvasWASM_FrameCloseClicked === 'function'
                    ? _UltraCanvasWASM_FrameCloseClicked : Module['_UltraCanvasWASM_FrameCloseClicked'];
            };
            var doubleClickExport = function() {
                return typeof _UltraCanvasWASM_FrameDoubleClicked === 'function'
                    ? _UltraCanvasWASM_FrameDoubleClicked : Module['_UltraCanvasWASM_FrameDoubleClicked'];
            };
            var close = null;
            if ($4) {
                close = document.createElement('button');
                close.className = 'uc-titlebar-close';
                close.type = 'button';
                close.textContent = String.fromCharCode(215);   // the multiplication sign
                close.title = UTF8ToString($5);
                close.setAttribute('aria-label', UTF8ToString($5));
                var c = close.style;
                c.flex = '0 0 auto';
                c.width = '44px';
                c.height = '100%';
                c.border = 'none';
                c.margin = '0';
                c.padding = '0';
                c.borderRadius = '0 6px 0 0';
                c.background = 'transparent';
                c.color = 'inherit';
                c.font = '400 20px/1 system-ui, -apple-system, "Segoe UI", Ubuntu, sans-serif';
                c.cursor = 'default';
                close.onpointerenter = function() { c.background = '#d93025'; c.color = '#ffffff'; };
                close.onpointerleave = function() { c.background = 'transparent'; c.color = 'inherit'; };
                close.onclick = function(e) {
                    e.stopPropagation();
                    var closed = closeExport();
                    if (closed) closed(windowId);
                };
                bar.appendChild(close);
            }
            canvas.style.boxShadow = '0 0 0 1px #c3cad4, 0 12px 32px rgba(0, 0, 0, 0.28)';
            document.body.appendChild(bar);
            // A framed window comes to the front when clicked, as on a desktop.
            var raise = function() {
                window.__ultracanvasZ = (window.__ultracanvasZ || 1000) + 1;
                canvas.style.zIndex = bar.style.zIndex = window.__ultracanvasZ;
            };
            canvas.addEventListener('pointerdown', raise, true);
            bar.ondblclick = function(e) {
                if (close && close.contains(e.target)) return;
                var toggle = doubleClickExport();
                if (toggle) toggle(windowId);
            };
            // Dragged: the bar and its canvas move together, kept where the
            // bar can still be reached; the window learns its place at the end.
            // A maximized window stays where it is.
            bar.onpointerdown = function(e) {
                if (e.button !== 0 || (close && close.contains(e.target))) return;
                e.preventDefault();
                raise();
                canvas.focus();
                if (bar.dataset.maximized === '1') return;
                bar.setPointerCapture(e.pointerId);
                var startX = e.clientX;
                var startY = e.clientY;
                var left = parseFloat(canvas.style.left);
                var top = parseFloat(canvas.style.top);
                var width = parseFloat(canvas.style.width) || 200;
                var place = function(m) {
                    var x = Math.round(left + m.clientX - startX);
                    var y = Math.round(top + m.clientY - startY);
                    x = Math.min(Math.max(x, 80 - width), window.innerWidth - 80);
                    y = Math.min(Math.max(y, height), window.innerHeight - 8);
                    canvas.style.left = bar.style.left = x + 'px';
                    canvas.style.top = y + 'px';
                    bar.style.top = (y - height) + 'px';
                    return { x: x };    // y is read back from the canvas
                };
                bar.onpointermove = function(m) { place(m); };
                bar.onpointerup = bar.onpointercancel = function(m) {
                    var at = place(m);
                    bar.onpointermove = bar.onpointerup = bar.onpointercancel = null;
                    if (bar.hasPointerCapture(m.pointerId)) bar.releasePointerCapture(m.pointerId);
                    var moved = movedExport();
                    if (moved) moved(windowId, at.x, parseFloat(canvas.style.top));
                };
            };
        }, canvasId.c_str(), static_cast<int>(windowId), config_.title.c_str(), kTitleBarHeight,
           config_.closable ? 1 : 0, Tr("Close").c_str());
    }

    void UltraCanvasWASMWindow::DestroyCanvasElement() {
        EM_ASM({
            var id = UTF8ToString($0);
            var remove = function(element) {
                if (element && element.parentNode) element.parentNode.removeChild(element);
            };
            remove(document.getElementById(id));
            remove(document.getElementById(id + '-titlebar'));
        }, canvasId.c_str());
    }

    void UltraCanvasWASMWindow::UpdateCanvasElementGeometry() {
        // Backing store in physical px, CSS box in logical px — the same
        // logical/physical split every backend uses for HiDPI.
        const int physW = LogicalToPhysical(config_.width);
        const int physH = LogicalToPhysical(config_.height);
        EM_ASM({
            var canvas = document.getElementById(UTF8ToString($0));
            if (!canvas) return;
            canvas.width = $1;
            canvas.height = $2;
            canvas.style.width = $3 + 'px';
            canvas.style.height = $4 + 'px';
            var bar = document.getElementById(UTF8ToString($0) + '-titlebar');
            if (bar) bar.style.width = $3 + 'px';
        }, canvasId.c_str(), physW, physH, config_.width, config_.height);
    }

// ===== NATIVE SURFACE =====

    float UltraCanvasWASMWindow::QueryNativeDeviceScale() const {
        double ratio = emscripten_get_device_pixel_ratio();
        return (ratio > 0.0) ? static_cast<float>(ratio) : 1.0f;
    }

    bool UltraCanvasWASMWindow::RecreateNativeSurface() {
        const int physW = LogicalToPhysical(config_.width);
        const int physH = LogicalToPhysical(config_.height);

        // Build the new surface before destroying the old one (Linux/Windows
        // do the same, so a failed resize keeps the last good surface).
        cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, physW, physH);
        if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
            debugOutput << "UltraCanvas WASM: failed to create " << physW << "x" << physH
                        << " image surface" << std::endl;
            cairo_surface_destroy(s);
            return false;
        }
        cairo_surface_set_device_scale(s, deviceScale, deviceScale);
        cairo_surface_set_fallback_resolution(s, 96.0, 96.0);

        auto* old = static_cast<cairo_surface_t*>(nativeSurface);
        nativeSurface = s;
        if (old) {
            cairo_surface_destroy(old);
        }

        UpdateCanvasElementGeometry();
        return true;
    }

    void UltraCanvasWASMWindow::DoResizeNative() {
        // The base resized the window render context already; presentation
        // follows in the same UpdateAndRender() pass once the full dirty
        // rectangle it seeds has been re-rendered and composited.
        RecreateNativeSurface();
    }

// ===== PRESENTATION =====

    void UltraCanvasWASMWindow::InvalidateWindowNative() {
        PresentToCanvas();
    }

    void UltraCanvasWASMWindow::PresentToCanvas() {
        if (!nativeSurface || !canvasCreated) {
            return;
        }
        auto* surface = static_cast<cairo_surface_t*>(nativeSurface);
        cairo_surface_flush(surface);

        const unsigned char* data = cairo_image_surface_get_data(surface);
        const int w = cairo_image_surface_get_width(surface);
        const int h = cairo_image_surface_get_height(surface);
        const int stride = cairo_image_surface_get_stride(surface);
        if (!data || w <= 0 || h <= 0) {
            return;
        }

        // cairo RGB24 stores each pixel as a native-endian 32-bit xRGB word;
        // wasm is little-endian, so the bytes are B,G,R,x. Canvas ImageData
        // wants R,G,B,A.
        presentBuffer.resize(static_cast<size_t>(w) * h * 4);
        for (int y = 0; y < h; y++) {
            const unsigned char* src = data + static_cast<size_t>(y) * stride;
            uint8_t* dst = presentBuffer.data() + static_cast<size_t>(y) * w * 4;
            for (int x = 0; x < w; x++) {
                dst[0] = src[2];
                dst[1] = src[1];
                dst[2] = src[0];
                dst[3] = 255;
                src += 4;
                dst += 4;
            }
        }

        EM_ASM({
            var canvas = document.getElementById(UTF8ToString($0));
            if (!canvas) return;
            var ctx = canvas.getContext('2d');
            if (!ctx) return;
            // With -pthread the heap is a SharedArrayBuffer, and ImageData
            // rejects views on shared buffers — copy into a fresh array.
            var pixels = new Uint8ClampedArray($2 * $3 * 4);
            pixels.set(new Uint8Array(HEAPU8.buffer, $1, $2 * $3 * 4));
            ctx.putImageData(new ImageData(pixels, $2, $3), 0, 0);
        }, canvasId.c_str(), reinterpret_cast<uintptr_t>(presentBuffer.data()), w, h);

        // Time to first paint, for anyone measuring the port in a browser:
        // one line in the console, once per page, from the browser's own
        // clock (performance.now() counts from navigation start, so the
        // download, compilation and start-up are all in it).
        static bool firstFramePresented = false;
        if (!firstFramePresented) {
            firstFramePresented = true;
            EM_ASM({
                console.log('UltraCanvas WASM: first frame presented ' + Math.round(performance.now()) +
                            ' ms after navigation start');
            });
        }
    }

// ===== WINDOW OPERATIONS =====

    void UltraCanvasWASMWindow::Show() {
        if (!_created || _windowVisible) {
            return;
        }
        EM_ASM({
            var canvas = document.getElementById(UTF8ToString($0));
            if (canvas) canvas.style.display = 'block';
            var bar = document.getElementById(UTF8ToString($0) + '-titlebar');
            if (bar) bar.style.display = 'flex';
        }, canvasId.c_str());

        if (config_.type == WindowType::Fullscreen) {
            SetFullscreen(true);
        }

        _windowVisible = true;
        HandleWindowShown();
        if (onWindowShow) {
            onWindowShow();
        }
        RequestRedraw();
    }

    void UltraCanvasWASMWindow::Hide() {
        if (!_created || !_windowVisible) {
            return;
        }
        EM_ASM({
            var canvas = document.getElementById(UTF8ToString($0));
            if (canvas) canvas.style.display = 'none';
            var bar = document.getElementById(UTF8ToString($0) + '-titlebar');
            if (bar) bar.style.display = 'none';
        }, canvasId.c_str());

        _windowVisible = false;
        HandleWindowHidden();
        if (onWindowHide) {
            onWindowHide();
        }
    }

    void UltraCanvasWASMWindow::RaiseAndFocus() {
        EM_ASM({
            var canvas = document.getElementById(UTF8ToString($0));
            if (!canvas) return;
            window.__ultracanvasZ = (window.__ultracanvasZ || 1000) + 1;
            canvas.style.zIndex = window.__ultracanvasZ;
            var bar = document.getElementById(UTF8ToString($0) + '-titlebar');
            if (bar) bar.style.zIndex = window.__ultracanvasZ;
            canvas.focus();
        }, canvasId.c_str());
    }

    void UltraCanvasWASMWindow::SetWindowTitle(const std::string& title) {
        config_.title = title;
        if (HasFrame()) {
            // A framed window's title is its title bar's; the page's stays
            // the application's (its own window's).
            EM_ASM({
                var bar = document.getElementById(UTF8ToString($0) + '-titlebar');
                var title = bar ? bar.querySelector('.uc-titlebar-title') : null;
                if (title) title.textContent = UTF8ToString($1);
            }, canvasId.c_str(), title.c_str());
            return;
        }
        EM_ASM({
            document.title = UTF8ToString($0);
        }, title.c_str());
    }

    void UltraCanvasWASMWindow::SetWindowIcon(const std::string& iconPath) {
        // Icon files live in the Emscripten virtual FS, which cannot back a
        // favicon <link>; only record the path so GetConfig() reports it.
        config_.iconPath = iconPath;
    }

    void UltraCanvasWASMWindow::SetWindowSize(int width, int height) {
        if (width == config_.width && height == config_.height) {
            return;
        }
        // Known from here on, as on the other platforms: whoever places the
        // window next (CenterOnParent, after a dialog was fitted to its
        // content) reads the size it is going to have.
        config_.width = width;
        config_.height = height;
        _needsResize = true;
        // Deliver the resize the same way a native window system would:
        // through the event queue, so HandleResizeEvent() runs and the base
        // performs DoResize() on the next UpdateAndRender().
        UCEvent event;
        event.type = UCEventType::WindowResize;
        event.width = width;
        event.height = height;
        event.targetWindow = GetWindowWeakPtr();
        event.nativeWindowHandle = windowId;
        PushToApplication(event);
    }

    void UltraCanvasWASMWindow::SetWindowPosition(int x, int y) {
        if (HasFrame()) y = std::max(y, kTitleBarHeight);
        config_.x = x;
        config_.y = y;
        EM_ASM({
            var canvas = document.getElementById(UTF8ToString($0));
            if (!canvas) return;
            canvas.style.left = $1 + 'px';
            canvas.style.top = $2 + 'px';
            var bar = document.getElementById(UTF8ToString($0) + '-titlebar');
            if (bar) {
                bar.style.left = $1 + 'px';
                bar.style.top = ($2 - $3) + 'px';
            }
        }, canvasId.c_str(), x, y, kTitleBarHeight);
    }

    void UltraCanvasWASMWindow::SetResizable(bool resizable) {
        // Canvas geometry is fully app-controlled in the browser; there is no
        // user-driven window frame to lock.
    }

    void UltraCanvasWASMWindow::Minimize() {
        // No browser equivalent of an iconified window; hide the canvas so
        // the app's minimize semantics (invisible, state preserved) hold.
        Hide();
        _state = WindowState::Minimized;
    }

    void UltraCanvasWASMWindow::Maximize() {
        // The page itself scrolls no more: a canvas the size of the viewport
        // would otherwise bring up a scrollbar while the browser window
        // shrinks, and the scrollbar narrows the viewport it is fitted to.
        EM_ASM({
            document.documentElement.style.overflow = 'hidden';
            if (document.body) document.body.style.overflow = 'hidden';
        });
        if (HasFrame() && _state != WindowState::Maximized) {
            hasRestoreBounds = true;
            restoreX = config_.x;
            restoreY = config_.y;
            restoreWidth = config_.width;
            restoreHeight = config_.height;
        }
        int screenW = 0, screenH = 0;
        GetScreenSize(screenW, screenH);
        // A framed window keeps its title bar, at the top of the page: it
        // closes the window, and restores it on a double click.
        const int top = HasFrame() ? kTitleBarHeight : 0;
        SetWindowPosition(0, top);
        SetWindowSize(screenW, std::max(1, screenH - top));
        _state = WindowState::Maximized;
        if (HasFrame()) {
            EM_ASM({
                var bar = document.getElementById(UTF8ToString($0) + '-titlebar');
                if (bar) { bar.dataset.maximized = '1'; bar.style.borderRadius = '0'; }
            }, canvasId.c_str());
        }
    }

    void UltraCanvasWASMWindow::Restore() {
        if (_state == WindowState::Minimized) {
            Show();
        } else if (_state == WindowState::Maximized && hasRestoreBounds) {
            // Back where the window was before it was maximized - inside the
            // browser window, which may have shrunk since.
            hasRestoreBounds = false;
            _state = WindowState::Normal;
            int viewW = 0, viewH = 0;
            GetScreenSize(viewW, viewH);
            int width = restoreWidth, height = restoreHeight, x = restoreX, y = restoreY;
            if (viewW > 0 && viewH > kTitleBarHeight) {
                width = std::max(std::min(width, viewW), std::min(config_.minWidth, width));
                height = std::max(std::min(height, viewH - kTitleBarHeight), std::min(config_.minHeight, height));
                x = std::max(0, std::min(x, viewW - width));
                y = std::max(kTitleBarHeight, std::min(y, viewH - height));
            }
            SetWindowPosition(x, y);
            SetWindowSize(width, height);
            EM_ASM({
                var bar = document.getElementById(UTF8ToString($0) + '-titlebar');
                if (bar) { delete bar.dataset.maximized; bar.style.borderRadius = '6px 6px 0 0'; }
            }, canvasId.c_str());
            KeepFrameReachable();
        }
        _state = WindowState::Normal;
    }

    void UltraCanvasWASMWindow::SetFullscreen(bool fullscreen) {
        if (fullscreen) {
            emscripten_request_fullscreen(canvasSelector.c_str(), EM_TRUE);
            _state = WindowState::Fullscreen;
        } else {
            emscripten_exit_fullscreen();
            _state = WindowState::Normal;
        }
    }

    NativeWindowHandle UltraCanvasWASMWindow::GetNativeHandle() const {
        return windowId;
    }

    void UltraCanvasWASMWindow::GetScreenSize(int& width, int& height) const {
        // The "screen" is the browser viewport, in CSS (= logical) pixels.
        // The unused $0 keeps the macro portable across compilers that treat
        // empty __VA_ARGS__ differently.
        width = EM_ASM_INT({ return window.innerWidth; }, 0);
        height = EM_ASM_INT({ return window.innerHeight; }, 0);
    }

    void UltraCanvasWASMWindow::GetNativeWindowSize(int& w, int& h) const {
        // Window geometry (SetWindowPosition, GetScreenSize/Bounds) operates
        // in CSS px, so the native size equals the logical size — like macOS,
        // unlike X11/Windows where it is physical px.
        w = config_.width;
        h = config_.height;
    }

// ===== EVENT CALLBACKS =====

    UCEvent UltraCanvasWASMWindow::MakeInputEvent(UCEventType type) {
        UCEvent event;
        event.type = type;
        event.targetWindow = GetWindowWeakPtr();
        event.nativeWindowHandle = windowId;
        return event;
    }

    void UltraCanvasWASMWindow::PushToApplication(const UCEvent& event) {
        if (auto* app = UltraCanvasWASMApplication::GetInstance()) {
            app->PushEvent(event);
        }
    }

    void UltraCanvasWASMWindow::RegisterEventCallbacks() {
        const char* target = canvasSelector.c_str();
        emscripten_set_mousedown_callback(target, this, EM_TRUE, OnMouseCallback);
        emscripten_set_mouseup_callback(target, this, EM_TRUE, OnMouseCallback);
        emscripten_set_mousemove_callback(target, this, EM_TRUE, OnMouseCallback);
        emscripten_set_dblclick_callback(target, this, EM_TRUE, OnMouseCallback);
        emscripten_set_mouseenter_callback(target, this, EM_TRUE, OnMouseCallback);
        emscripten_set_mouseleave_callback(target, this, EM_TRUE, OnMouseCallback);
        emscripten_set_wheel_callback(target, this, EM_TRUE, OnWheelCallback);
        emscripten_set_touchstart_callback(target, this, EM_TRUE, OnTouchCallback);
        emscripten_set_touchmove_callback(target, this, EM_TRUE, OnTouchCallback);
        emscripten_set_touchend_callback(target, this, EM_TRUE, OnTouchCallback);
        emscripten_set_touchcancel_callback(target, this, EM_TRUE, OnTouchCallback);
        emscripten_set_focus_callback(target, this, EM_TRUE, OnFocusCallback);
        emscripten_set_blur_callback(target, this, EM_TRUE, OnFocusCallback);
    }

    void UltraCanvasWASMWindow::UnregisterEventCallbacks() {
        const char* target = canvasSelector.c_str();
        emscripten_set_mousedown_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_mouseup_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_mousemove_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_dblclick_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_mouseenter_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_mouseleave_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_wheel_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_touchstart_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_touchmove_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_touchend_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_touchcancel_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_focus_callback(target, nullptr, EM_TRUE, nullptr);
        emscripten_set_blur_callback(target, nullptr, EM_TRUE, nullptr);
    }

    static UCMouseButton ConvertDomMouseButton(unsigned short button) {
        switch (button) {
            case 0: return UCMouseButton::Left;
            case 1: return UCMouseButton::Middle;
            case 2: return UCMouseButton::Right;
            case 3: return UCMouseButton::Back;
            case 4: return UCMouseButton::Forward;
            default: return UCMouseButton::Unknown;
        }
    }

    EM_BOOL UltraCanvasWASMWindow::OnMouseCallback(int eventType, const EmscriptenMouseEvent* mouseEvent,
                                                   void* userData) {
        auto* win = static_cast<UltraCanvasWASMWindow*>(userData);
        if (!win) return EM_FALSE;

        UCEventType type;
        switch (eventType) {
            case EMSCRIPTEN_EVENT_MOUSEDOWN:  type = UCEventType::MouseDown; break;
            case EMSCRIPTEN_EVENT_MOUSEUP:    type = UCEventType::MouseUp; break;
            case EMSCRIPTEN_EVENT_MOUSEMOVE:  type = UCEventType::MouseMove; break;
            case EMSCRIPTEN_EVENT_DBLCLICK:   type = UCEventType::MouseDoubleClick; break;
            case EMSCRIPTEN_EVENT_MOUSEENTER: type = UCEventType::MouseEnter; break;
            case EMSCRIPTEN_EVENT_MOUSELEAVE: type = UCEventType::MouseLeave; break;
            default: return EM_FALSE;
        }

        // A click ends an input method composition first (its text lands in
        // the element that had it), and leaves the keyboard with the input
        // method textarea when this window types through it.
        bool keyboardInImeInput = false;
        if (type == UCEventType::MouseDown) {
            if (auto* app = UltraCanvasWASMApplication::GetInstance()) {
                keyboardInImeInput = app->PrepareImeForClick(win);
            }
        }

        UCEvent event = win->MakeInputEvent(type);
        // targetX/Y are CSS px relative to the canvas — already logical units,
        // so no PhysicalToLogical conversion here (unlike X11).
        event.pointerWindow = { static_cast<int>(mouseEvent->targetX), static_cast<int>(mouseEvent->targetY) };
        event.pointer = event.pointerWindow;
        event.pointerGlobal = { static_cast<int>(mouseEvent->clientX), static_cast<int>(mouseEvent->clientY) };
        event.shift = mouseEvent->shiftKey;
        event.ctrl = mouseEvent->ctrlKey;
        event.alt = mouseEvent->altKey;
        event.meta = mouseEvent->metaKey;
        if (type != UCEventType::MouseMove && type != UCEventType::MouseEnter &&
            type != UCEventType::MouseLeave) {
            event.button = ConvertDomMouseButton(mouseEvent->button);
        }
        win->PushToApplication(event);

        if (type == UCEventType::MouseDown && !keyboardInImeInput) {
            // Keyboard focus follows the click (tabIndex makes the canvas
            // focusable, but not every browser focuses it automatically).
            EM_ASM({
                var canvas = document.getElementById(UTF8ToString($0));
                if (canvas) canvas.focus();
            }, win->canvasId.c_str());
        }
        return EM_TRUE;
    }

    EM_BOOL UltraCanvasWASMWindow::OnWheelCallback(int eventType, const EmscriptenWheelEvent* wheelEvent,
                                                   void* userData) {
        auto* win = static_cast<UltraCanvasWASMWindow*>(userData);
        if (!win) return EM_FALSE;

        // DOM deltas as wheel notches: ~100 px or 3 lines per notch. Each
        // event goes on as the travel it measured, a fraction of a notch for
        // a trackpad's small deltas (UCEvent::wheelNotches); the application
        // adds the fractions up into whole steps for the elements that count
        // steps and hands the travel to those that take it
        // (UltraCanvasApplicationBase::DispatchMeasuredWheel). Until 2.6.0
        // the adding up was done here, and every element got whole notches.
        double step;
        switch (wheelEvent->deltaMode) {
            case DOM_DELTA_LINE: step = 3.0; break;
            case DOM_DELTA_PAGE: step = 1.0; break;
            default:             step = 100.0; break; // DOM_DELTA_PIXEL
        }

        auto emit = [&](UCEventType type, double notches) {
            const float travel = static_cast<float>(notches);
            if (travel == 0.0f) return;
            UCEvent event = win->MakeInputEvent(type);
            event.pointerWindow = { static_cast<int>(wheelEvent->mouse.targetX),
                                    static_cast<int>(wheelEvent->mouse.targetY) };
            event.pointer = event.pointerWindow;
            event.pointerGlobal = { static_cast<int>(wheelEvent->mouse.clientX),
                                    static_cast<int>(wheelEvent->mouse.clientY) };
            event.shift = wheelEvent->mouse.shiftKey;
            event.ctrl = wheelEvent->mouse.ctrlKey;
            event.alt = wheelEvent->mouse.altKey;
            event.meta = wheelEvent->mouse.metaKey;
            // wheelDelta is never 0 on a wheel event: the travel's whole
            // notches, one at the least
            const int whole = static_cast<int>(std::trunc(notches));
            event.wheelDelta = whole != 0 ? whole : (notches > 0 ? 1 : -1);
            event.wheelNotches = travel;
            win->PushToApplication(event);
        };

        emit(UCEventType::MouseWheel, -wheelEvent->deltaY / step);          // DOM: positive = down; notches: positive = up
        emit(UCEventType::MouseWheelHorizontal, wheelEvent->deltaX / step); // positive = right, matches X11 button 7
        return EM_TRUE;
    }

    EM_BOOL UltraCanvasWASMWindow::OnTouchCallback(int eventType, const EmscriptenTouchEvent* touchEvent,
                                                   void* userData) {
        auto* win = static_cast<UltraCanvasWASMWindow*>(userData);
        if (!win || touchEvent->numTouches <= 0) return EM_FALSE;

        const EmscriptenTouchPoint& touch = touchEvent->touches[0];

        UCEventType touchType;
        UCEventType mouseType;
        switch (eventType) {
            case EMSCRIPTEN_EVENT_TOUCHSTART:
                touchType = UCEventType::TouchStart;
                mouseType = UCEventType::MouseDown;
                break;
            case EMSCRIPTEN_EVENT_TOUCHMOVE:
                touchType = UCEventType::TouchMove;
                mouseType = UCEventType::MouseMove;
                break;
            case EMSCRIPTEN_EVENT_TOUCHEND:
            case EMSCRIPTEN_EVENT_TOUCHCANCEL:
                touchType = UCEventType::TouchEnd;
                mouseType = UCEventType::MouseUp;
                break;
            default:
                return EM_FALSE;
        }

        auto fill = [&](UCEvent& event) {
            event.pointerWindow = { static_cast<int>(touch.targetX), static_cast<int>(touch.targetY) };
            event.pointer = event.pointerWindow;
            event.pointerGlobal = { static_cast<int>(touch.clientX), static_cast<int>(touch.clientY) };
            event.shift = touchEvent->shiftKey;
            event.ctrl = touchEvent->ctrlKey;
            event.alt = touchEvent->altKey;
            event.meta = touchEvent->metaKey;
        };

        UCEvent event = win->MakeInputEvent(touchType);
        fill(event);
        win->PushToApplication(event);

        // No widget consumes Touch* events yet, so also synthesize the
        // equivalent left-button mouse event to make touch usable.
        UCEvent mouse = win->MakeInputEvent(mouseType);
        fill(mouse);
        if (mouseType != UCEventType::MouseMove) {
            mouse.button = UCMouseButton::Left;
        }
        win->PushToApplication(mouse);
        return EM_TRUE;
    }

    EM_BOOL UltraCanvasWASMWindow::OnFocusCallback(int eventType, const EmscriptenFocusEvent* focusEvent,
                                                   void* userData) {
        auto* win = static_cast<UltraCanvasWASMWindow*>(userData);
        if (!win) return EM_FALSE;

        // The keyboard moving between this canvas and the input method
        // textarea (UltraCanvasWASMApplication::UpdateImeTarget) is not the
        // window activating or deactivating.
        auto* app = UltraCanvasWASMApplication::GetInstance();
        if (app && app->IsSwitchingImeFocus()) return EM_TRUE;

        UCEvent event = win->MakeInputEvent(
                (eventType == EMSCRIPTEN_EVENT_FOCUS) ? UCEventType::WindowFocus : UCEventType::WindowBlur);
        win->PushToApplication(event);
        return EM_TRUE;
    }

} // namespace UltraCanvas
