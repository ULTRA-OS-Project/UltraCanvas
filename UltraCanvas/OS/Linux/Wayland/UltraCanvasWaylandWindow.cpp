// OS/Linux/Wayland/UltraCanvasWaylandWindow.cpp
// A window on Wayland. See the header.
// Version: 0.8.0 - a standing popup is a layer surface over the windows; the input region; the panels, menus and
//                  tooltips of a desktop with reserved edges are where they belong, not moved aside by those; a
//                  hidden one has no role, so a compositor that configures it once more does not end the program;
//                  one that grows says its size, and a menu is not cut to the pixel it was made with
// Version: 0.7.1 - a window shown again after Hide() has its application id, title and limits again
// Version: 0.7.0 - SetBadgeCount: the number on the application's icon (com.canonical.Unity.LauncherEntry)
// Version: 0.6.0 - WindowType::Popup beside a layer-shell desktop: the overlay layer, no keys
// Version: 0.5.0 - WindowType::Tooltip: placed by its parent like a popup or a panel, with
//                  no input region and never the keys
// Version: 0.4.0 - panels of a layer-shell desktop as layer surfaces, popups of
//                  a toplevel as xdg_popup; the session lock surface; file drags
// Version: 0.3.0 - RaiseAndFocus through xdg-activation
// Version: 0.2.0 - Desktop windows on the layer shell; the reserved edges
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasWaylandWindow.h"
#include "UltraCanvasWaylandApplication.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasDebug.h"

#include "xdg-shell-client-protocol.h"
#include "xdg-decoration-unstable-v1-client-protocol.h"
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include "xdg-activation-v1-client-protocol.h"
#include "ext-session-lock-v1-client-protocol.h"
#include "UltraCanvasWaylandClipboard.h"
#include "../UltraCanvasLinuxLauncherEntry.h"

#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>

namespace UltraCanvas {

    // ===== THE LISTENERS =====
    struct WaylandWindowListeners {
        static UltraCanvasWaylandWindow* Win(void* data) { return static_cast<UltraCanvasWaylandWindow*>(data); }

        static void SurfaceEnter(void* data, wl_surface*, wl_output* output) { Win(data)->HandleOutputEnter(output); }
        static void SurfaceLeave(void* data, wl_surface*, wl_output* output) { Win(data)->HandleOutputLeave(output); }

        static void XdgSurfaceConfigure(void* data, xdg_surface*, uint32_t serial) {
            Win(data)->HandleSurfaceConfigure(serial);
        }
        static void ToplevelConfigure(void* data, xdg_toplevel*, int32_t width, int32_t height, wl_array* states) {
            std::vector<uint32_t> list;
            if (states && states->size) {
                const auto* begin = static_cast<const uint32_t*>(states->data);
                list.assign(begin, begin + states->size / sizeof(uint32_t));
            }
            Win(data)->HandleToplevelConfigure(width, height, list);
        }
        static void ToplevelClose(void* data, xdg_toplevel*) { Win(data)->HandleToplevelClose(); }
        static void ToplevelConfigureBounds(void*, xdg_toplevel*, int32_t, int32_t) {}
        static void ToplevelWmCapabilities(void*, xdg_toplevel*, wl_array*) {}
        static void DecorationConfigure(void*, zxdg_toplevel_decoration_v1*, uint32_t) {}

        // ----- the layer shell -----
        static void LayerConfigure(void* data, zwlr_layer_surface_v1*, uint32_t serial, uint32_t width, uint32_t height) {
            Win(data)->HandleLayerConfigure(serial, width, height);
        }
        static void LayerClosed(void* data, zwlr_layer_surface_v1*) { Win(data)->HandleToplevelClose(); }
        static void StrutConfigure(void* data, zwlr_layer_surface_v1*, uint32_t serial, uint32_t width, uint32_t height) {
            auto* strut = static_cast<UltraCanvasWaylandWindow::EdgeStrut*>(data);
            strut->window->HandleStrutConfigure(*strut, serial, width, height);
        }
        static void ActivationTokenDone(void* data, xdg_activation_token_v1*, const char* token) {
            Win(data)->HandleActivationToken(token);
        }
        static void PopupConfigure(void* data, xdg_popup*, int32_t x, int32_t y, int32_t width, int32_t height) {
            Win(data)->HandlePopupConfigure(x, y, width, height);
        }
        static void PopupDone(void* data, xdg_popup*) { Win(data)->HandlePopupDone(); }
        static void PopupRepositioned(void*, xdg_popup*, uint32_t) {}
        static void LockConfigure(void* data, ext_session_lock_surface_v1*, uint32_t serial, uint32_t width, uint32_t height) {
            Win(data)->HandleLockConfigure(serial, width, height);
        }
        static void StrutClosed(void* data, zwlr_layer_surface_v1*) {
            // The output went away: the strut with it; a new desktop window
            // on the new output reserves its edges anew.
            auto* strut = static_cast<UltraCanvasWaylandWindow::EdgeStrut*>(data);
            strut->window->DestroyStrut(*strut);
        }
    };

    namespace {
        const wl_surface_listener kSurfaceListener = {
                WaylandWindowListeners::SurfaceEnter,
                WaylandWindowListeners::SurfaceLeave,
        };
        const xdg_surface_listener kXdgSurfaceListener = {
                WaylandWindowListeners::XdgSurfaceConfigure,
        };
        const xdg_toplevel_listener kToplevelListener = {
                WaylandWindowListeners::ToplevelConfigure,
                WaylandWindowListeners::ToplevelClose,
                WaylandWindowListeners::ToplevelConfigureBounds,
                WaylandWindowListeners::ToplevelWmCapabilities,
        };
        const zxdg_toplevel_decoration_v1_listener kDecorationListener = {
                WaylandWindowListeners::DecorationConfigure,
        };
        const wl_buffer_listener kBufferListener = {
                UltraCanvasWaylandWindow::OnBufferRelease,
        };
        const zwlr_layer_surface_v1_listener kLayerListener = {
                WaylandWindowListeners::LayerConfigure,
                WaylandWindowListeners::LayerClosed,
        };
        const zwlr_layer_surface_v1_listener kStrutListener = {
                WaylandWindowListeners::StrutConfigure,
                WaylandWindowListeners::StrutClosed,
        };
        const xdg_activation_token_v1_listener kActivationTokenListener = {
                WaylandWindowListeners::ActivationTokenDone,
        };
        const xdg_popup_listener kPopupListener = {
                WaylandWindowListeners::PopupConfigure,
                WaylandWindowListeners::PopupDone,
                WaylandWindowListeners::PopupRepositioned,
        };
        const ext_session_lock_surface_v1_listener kLockListener = {
                WaylandWindowListeners::LockConfigure,
        };

        UltraCanvasWaylandApplication* App() { return UltraCanvasWaylandApplication::GetInstance(); }

        // The app id xdg-shell shows the compositor: the program's name, as
        // a desktop entry would be called.
        std::string AppId() {
            auto* app = App();
            std::string name = app ? app->GetAppName() : "";
            if (name.empty()) name = "ultracanvas";
            for (char& c : name) {
                if (c == ' ') c = '-';
            }
            return name;
        }
    } // namespace

    // ===== CONSTRUCTION =====
    UltraCanvasWaylandWindow::UltraCanvasWaylandWindow() = default;

    UltraCanvasWaylandWindow::~UltraCanvasWaylandWindow() {
        if (surface) DestroyNative();
    }

    bool UltraCanvasWaylandWindow::WantsServerDecoration() const {
        switch (config_.type) {
            case WindowType::Borderless:
            case WindowType::Desktop:
            case WindowType::Notification:
            case WindowType::Overlay:
            case WindowType::Popup:
            case WindowType::Fullscreen:
            case WindowType::SessionLock:
            case WindowType::Tooltip:
                return false;
            default:
                return true;
        }
    }

    bool UltraCanvasWaylandWindow::CreateNative() {
        if (_created) return true;
        auto* app = App();
        if (!app || !app->IsInitialized() || !app->GetCompositor() || !app->GetXdgWmBase()) {
            debugOutput << "UltraCanvas Wayland: cannot create a window - the application is not ready" << std::endl;
            return false;
        }
        surface = wl_compositor_create_surface(app->GetCompositor());
        if (!surface) return false;
        wl_surface_add_listener(surface, &kSurfaceListener, this);
        // The tooltip's own window takes no input: the pointer goes through
        // it to the window beneath, the element the tooltip describes.
        if (config_.type == WindowType::Tooltip) {
            wl_region* none = wl_compositor_create_region(app->GetCompositor());
            wl_surface_set_input_region(surface, none);
            wl_region_destroy(none);
        }

        UltraCanvasWaylandWindow* parent = PlacingParent();
        if (config_.type == WindowType::Desktop && app->GetLayerShell()) {
            // The desktop on the layer shell (see the header).
            if (!CreateLayerSurface(app)) {
                DestroyNative();
                return false;
            }
        } else if (config_.type == WindowType::SessionLock && app->GetSessionLockManager()) {
            if (!CreateLockSurface(app)) {
                DestroyNative();
                return false;
            }
        } else if (parent && parent->IsLayerSurface() && app->GetLayerShell()) {
            // A panel of the desktop: a layer surface beside its bars.
            if (!CreatePanelLayer(app, parent)) {
                DestroyNative();
                return false;
            }
        } else if (parent && parent->GetXdgSurface()) {
            // A popup of a toplevel: the xdg_surface now, the popup role at
            // Show, when the position is known.
            xdgSurface = xdg_wm_base_get_xdg_surface(app->GetXdgWmBase(), surface);
            xdg_surface_add_listener(xdgSurface, &kXdgSurfaceListener, this);
            popupWanted = true;
        } else {
            xdgSurface = xdg_wm_base_get_xdg_surface(app->GetXdgWmBase(), surface);
            xdg_surface_add_listener(xdgSurface, &kXdgSurfaceListener, this);
            toplevel = xdg_surface_get_toplevel(xdgSurface);
            xdg_toplevel_add_listener(toplevel, &kToplevelListener, this);
            DescribeToplevel();
            if (config_.parentWindow) SetTransientParent(config_.parentWindow);

            // A desktop window without the layer shell takes the screen (the
            // largest output) as its size.
            if (config_.type == WindowType::Desktop) {
                int w = 0, h = 0;
                app->GetScreenSize(w, h);
                if (w > 0 && h > 0) {
                    config_.width = w;
                    config_.height = h;
                    SetBounds(Rect2Di(0, 0, w, h));
                }
            }
        }

        RefreshDeviceScale();
        if (!CreateNativeCairoSurface()) {
            DestroyNative();
            return false;
        }
        debugOutput << "UltraCanvas Wayland: window created (" << config_.width << "x" << config_.height << ")" << std::endl;
        return true;
    }

    // ===== THE LAYER SHELL =====
    bool UltraCanvasWaylandWindow::CreateLayerSurface(UltraCanvasWaylandApplication* app) {
        // The output: the one desktopArea names (UltraDesktop's choice of
        // monitor), else the compositor's.
        const WaylandOutput* info = nullptr;
        if (config_.desktopArea.width > 0 && config_.desktopArea.height > 0) {
            info = app->FindOutputAt(config_.desktopArea.x, config_.desktopArea.y);
        }
        if (!info && !app->GetOutputs().empty()) info = &app->GetOutputs().front();
        layerOutput = info ? info->output : nullptr;
        layerSurface = zwlr_layer_shell_v1_get_layer_surface(app->GetLayerShell(), surface, layerOutput,
                                                             ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND,
                                                             "ultracanvas-desktop");
        if (!layerSurface) return false;
        zwlr_layer_surface_v1_add_listener(layerSurface, &kLayerListener, this);
        zwlr_layer_surface_v1_set_anchor(layerSurface, ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
                                                       ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM |
                                                       ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
                                                       ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
        // Anchored to every edge, the size is the output's; -1 keeps the
        // desktop under the bars rather than pushed aside by their zones.
        zwlr_layer_surface_v1_set_size(layerSurface, 0, 0);
        zwlr_layer_surface_v1_set_exclusive_zone(layerSurface, -1);
        // Keys when the user clicks the desktop (the launcher's search
        // field): on-demand focus from version 4; earlier versions have only
        // none or exclusive, and a desktop must never take the keys for good.
        zwlr_layer_surface_v1_set_keyboard_interactivity(
                layerSurface, app->GetLayerShellVersion() >= 4 ? ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND
                                                               : ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);
        // The size the compositor will configure, so the first frame is
        // drawn at it and no resize follows.
        if (info && info->Width() > 0 && info->Height() > 0) {
            config_.width = info->Width();
            config_.height = info->Height();
            config_.x = info->x;
            config_.y = info->y;
            SetBounds(Rect2Di(0, 0, config_.width, config_.height));
        }
        return true;
    }

    void UltraCanvasWaylandWindow::HandleLayerConfigure(uint32_t serial, uint32_t width, uint32_t height) {
        if (!layerSurface) return;
        zwlr_layer_surface_v1_ack_configure(layerSurface, serial);
        lastConfigureSerial = serial;
        const bool first = !configured;
        configured = true;
        // A panel says its size itself (SetWindowSize), and a configure only
        // repeats the one the compositor had last: a menu that had grown
        // since, its items measured, was one pixel high again.
        if (width > 0 && height > 0 && !panelLayer) {
            pendingResize = true;
            pendingWidth = static_cast<int>(width);
            pendingHeight = static_cast<int>(height);
        }
        FinishConfigure(first);
    }

    bool UltraCanvasWaylandWindow::SetReservedEdges(int left, int right, int top, int bottom) {
        if (!layerSurface) return false;
        const int thickness[4] = { std::max(0, left), std::max(0, right), std::max(0, top), std::max(0, bottom) };
        bool ok = true;
        for (int edge = 0; edge < 4; ++edge) {
            EdgeStrut& strut = struts[edge];
            if (thickness[edge] == 0) {
                DestroyStrut(strut);
            } else if (!strut.layer) {
                strut.window = this;
                strut.edge = edge;
                ok = CreateStrut(strut, thickness[edge]) && ok;
            } else if (strut.thickness != thickness[edge]) {
                ApplyStrut(strut, thickness[edge]);
                wl_surface_commit(strut.surface);
            }
        }
        if (auto* app = App()) app->Flush();
        return ok;
    }

    bool UltraCanvasWaylandWindow::CreateStrut(EdgeStrut& strut, int thickness) {
        auto* app = App();
        if (!app || !app->GetLayerShell() || !app->GetCompositor()) return false;
        strut.surface = wl_compositor_create_surface(app->GetCompositor());
        if (!strut.surface) return false;
        // No input region: a click on the bar goes through to the desktop
        // window that draws it, under this surface on the background layer.
        wl_region* none = wl_compositor_create_region(app->GetCompositor());
        wl_surface_set_input_region(strut.surface, none);
        wl_region_destroy(none);
        strut.layer = zwlr_layer_shell_v1_get_layer_surface(app->GetLayerShell(), strut.surface, layerOutput,
                                                            ZWLR_LAYER_SHELL_V1_LAYER_TOP, "ultracanvas-desktop-edge");
        if (!strut.layer) {
            wl_surface_destroy(strut.surface);
            strut.surface = nullptr;
            return false;
        }
        zwlr_layer_surface_v1_add_listener(strut.layer, &kStrutListener, &strut);
        zwlr_layer_surface_v1_set_keyboard_interactivity(strut.layer, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);
        ApplyStrut(strut, thickness);
        // The first commit, without a buffer, asks for the configure; the
        // transparent buffer follows it (HandleStrutConfigure).
        wl_surface_commit(strut.surface);
        return true;
    }

    void UltraCanvasWaylandWindow::ApplyStrut(EdgeStrut& strut, int thickness) {
        strut.thickness = thickness;
        uint32_t anchor = 0;
        uint32_t width = 0, height = 0;   // 0 = the whole length of the edge
        switch (strut.edge) {
            case 0: anchor = ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT | ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM; width = thickness; break;
            case 1: anchor = ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT | ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM; width = thickness; break;
            case 2: anchor = ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT; height = thickness; break;
            default: anchor = ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT; height = thickness; break;
        }
        zwlr_layer_surface_v1_set_anchor(strut.layer, anchor);
        zwlr_layer_surface_v1_set_size(strut.layer, width, height);
        zwlr_layer_surface_v1_set_exclusive_zone(strut.layer, thickness);
    }

    void UltraCanvasWaylandWindow::HandleStrutConfigure(EdgeStrut& strut, uint32_t serial, uint32_t width, uint32_t height) {
        if (!strut.layer) return;
        zwlr_layer_surface_v1_ack_configure(strut.layer, serial);
        const int w = static_cast<int>(width), h = static_cast<int>(height);
        if (w <= 0 || h <= 0) return;
        if (strut.buffer.width != w || strut.buffer.height != h) {
            DestroyShmBuffer(strut.buffer);
            // A fresh memfd reads as zeros: a fully transparent ARGB buffer.
            if (!CreateShmBuffer(strut.buffer, w, h)) return;
        }
        wl_surface_attach(strut.surface, strut.buffer.buffer, 0, 0);
        wl_surface_damage_buffer(strut.surface, 0, 0, w, h);
        wl_surface_commit(strut.surface);
        if (auto* app = App()) app->Flush();
    }

    void UltraCanvasWaylandWindow::DestroyStrut(EdgeStrut& strut) {
        if (strut.layer) { zwlr_layer_surface_v1_destroy(strut.layer); strut.layer = nullptr; }
        if (strut.surface) { wl_surface_destroy(strut.surface); strut.surface = nullptr; }
        DestroyShmBuffer(strut.buffer);
        strut.thickness = 0;
    }

    // ===== A CHILD PLACED BY ITS PARENT =====
    UltraCanvasWaylandWindow* UltraCanvasWaylandWindow::PlacingParent() const {
        switch (config_.type) {
            case WindowType::Popup:
            case WindowType::Borderless:
            case WindowType::Tool:
            case WindowType::Notification:
            case WindowType::Tooltip:
                break;
            default:
                return nullptr;
        }
        auto* parent = dynamic_cast<UltraCanvasWaylandWindow*>(config_.parentWindow);
        return parent && parent->GetSurface() ? parent : nullptr;
    }

    void UltraCanvasWaylandWindow::SetNativeInputRegion(const std::vector<Rect2Di>& physicalRects) {
        auto* app = App();
        if (!surface || !app || !app->GetCompositor()) return;
        if (physicalRects.empty()) {
            wl_surface_set_input_region(surface, nullptr);   // all of it
        } else {
            // In the surface's own units
            const double scale = std::max(1.0f, GetDeviceScale());
            wl_region* region = wl_compositor_create_region(app->GetCompositor());
            for (const Rect2Di& r : physicalRects) {
                const int left = static_cast<int>(std::floor(r.x / scale));
                const int top = static_cast<int>(std::floor(r.y / scale));
                wl_region_add(region, left, top, static_cast<int>(std::ceil((r.x + r.width) / scale)) - left,
                              static_cast<int>(std::ceil((r.y + r.height) / scale)) - top);
            }
            wl_surface_set_input_region(surface, region);
            wl_region_destroy(region);
        }
        // Part of the next commit: a frame, which a change of the region
        // goes with.
        RequestWindowComposition();
    }

    bool UltraCanvasWaylandWindow::CreatePanelLayer(UltraCanvasWaylandApplication* app, UltraCanvasWaylandWindow* parent) {
        layerOutput = parent->GetLayerOutput();
        // A tooltip or a popup's own window (a menu) goes on the overlay
        // layer, above the panels of the top one
        const bool tooltip = config_.type == WindowType::Tooltip;
        // One that stays open, a dock, is a panel: under the menus and under
        // a fullscreen window.
        const bool dock = config_.type == WindowType::Popup && config_.standing;
        const bool overlay = tooltip || (config_.type == WindowType::Popup && !dock);
        layerSurface = zwlr_layer_shell_v1_get_layer_surface(app->GetLayerShell(), surface, layerOutput,
                                                             overlay ? ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY
                                                                     : ZWLR_LAYER_SHELL_V1_LAYER_TOP,
                                                             tooltip ? "ultracanvas-tooltip"
                                                             : overlay ? "ultracanvas-popup"
                                                             : dock ? "ultracanvas-dock" : "ultracanvas-panel");
        if (!layerSurface) return false;
        panelLayer = true;
        zwlr_layer_surface_v1_add_listener(layerSurface, &kLayerListener, this);
        zwlr_layer_surface_v1_set_anchor(layerSurface, ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT);
        zwlr_layer_surface_v1_set_size(layerSurface, static_cast<uint32_t>(std::max(1, config_.width)),
                                       static_cast<uint32_t>(std::max(1, config_.height)));
        // -1: the margins (ApplyPanelPosition) count from the output's own
        // edges, as the position they come from does. With 0 they count from
        // what the reserved edges leave (SetReservedEdges), and every menu
        // and panel was moved aside by the room of the desktop's own bars.
        zwlr_layer_surface_v1_set_exclusive_zone(layerSurface, -1);
        // The keys when clicked, back to the desktop when that is clicked
        // (a blur, which closes a panel): on-demand focus from version 4;
        // before it a panel gets no keys, since exclusive would keep them.
        // A tooltip never takes them, nor a popup: they stay with the
        // desktop, which hands them to the popup.
        zwlr_layer_surface_v1_set_keyboard_interactivity(
                layerSurface, app->GetLayerShellVersion() >= 4 && !overlay
                                  ? ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND
                                  : ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);
        ApplyPanelPosition();
        return true;
    }

    void UltraCanvasWaylandWindow::ApplyPanelPosition() {
        if (!layerSurface || !panelLayer) return;
        auto* parent = PlacingParent();
        // The position is in screen pixels (the parent's own are the
        // output's origin); the margins in the output's logical ones.
        int px = 0, py = 0;
        if (parent) parent->GetWindowPosition(px, py);
        const float scale = std::max(1.0f, parent ? parent->GetDeviceScale() : 1.0f);
        const int left = std::max(0, static_cast<int>(std::lround(static_cast<float>(config_.x - px) / scale)));
        const int top = std::max(0, static_cast<int>(std::lround(static_cast<float>(config_.y - py) / scale)));
        zwlr_layer_surface_v1_set_margin(layerSurface, top, 0, 0, left);
    }

    xdg_positioner* UltraCanvasWaylandWindow::MakePositioner(UltraCanvasWaylandApplication* app,
                                                            UltraCanvasWaylandWindow* parent) const {
        xdg_positioner* positioner = xdg_wm_base_create_positioner(app->GetXdgWmBase());
        if (!positioner) return nullptr;
        int px = 0, py = 0;
        parent->GetWindowPosition(px, py);
        const float scale = std::max(1.0f, parent->GetDeviceScale());
        const int parentWidth = std::max(1, parent->GetConfig().width);
        const int parentHeight = std::max(1, parent->GetConfig().height);
        // The anchor: the asked-for corner, as a point inside the parent
        // (a point outside it is a protocol error); the popup hangs off it
        // to the bottom right and is slid onto the screen where it would
        // leave it.
        const int ax = std::clamp(static_cast<int>(std::lround(static_cast<float>(config_.x - px) / scale)), 0, parentWidth - 1);
        const int ay = std::clamp(static_cast<int>(std::lround(static_cast<float>(config_.y - py) / scale)), 0, parentHeight - 1);
        xdg_positioner_set_size(positioner, std::max(1, config_.width), std::max(1, config_.height));
        xdg_positioner_set_anchor_rect(positioner, ax, ay, 1, 1);
        xdg_positioner_set_anchor(positioner, XDG_POSITIONER_ANCHOR_TOP_LEFT);
        xdg_positioner_set_gravity(positioner, XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT);
        xdg_positioner_set_constraint_adjustment(positioner, XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_X |
                                                             XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_Y);
        return positioner;
    }

    bool UltraCanvasWaylandWindow::CreatePopupRole(UltraCanvasWaylandApplication* app) {
        auto* parent = PlacingParent();
        if (!parent || !parent->GetXdgSurface() || !app->GetXdgWmBase()) return false;
        if (!xdgSurface) {
            xdgSurface = xdg_wm_base_get_xdg_surface(app->GetXdgWmBase(), surface);
            if (!xdgSurface) return false;
            xdg_surface_add_listener(xdgSurface, &kXdgSurfaceListener, this);
        }
        xdg_positioner* positioner = MakePositioner(app, parent);
        if (!positioner) return false;
        popup = xdg_surface_get_popup(xdgSurface, parent->GetXdgSurface(), positioner);
        xdg_positioner_destroy(positioner);
        if (!popup) return false;
        xdg_popup_add_listener(popup, &kPopupListener, this);
        // No grab: the compositor validates one against a button still
        // held, and a panel opens on the click's release.
        return true;
    }

    void UltraCanvasWaylandWindow::DestroyPopupRole() {
        if (popup) { xdg_popup_destroy(popup); popup = nullptr; }
        if (xdgSurface && popupWanted) { xdg_surface_destroy(xdgSurface); xdgSurface = nullptr; }
        configured = false;
    }

    void UltraCanvasWaylandWindow::HandlePopupConfigure(int32_t x, int32_t y, int32_t width, int32_t height) {
        if (width > 0 && height > 0) {
            pendingResize = true;
            pendingWidth = width;
            pendingHeight = height;
        }
        // Where it landed, in screen pixels, for GetWindowPosition.
        if (auto* parent = PlacingParent()) {
            int px = 0, py = 0;
            parent->GetWindowPosition(px, py);
            const float scale = std::max(1.0f, parent->GetDeviceScale());
            config_.x = px + static_cast<int>(std::lround(static_cast<float>(x) * scale));
            config_.y = py + static_cast<int>(std::lround(static_cast<float>(y) * scale));
        }
    }

    void UltraCanvasWaylandWindow::HandlePopupDone() {
        // Dismissed by the compositor: the window closes, as a panel does
        // when something else is chosen.
        HandleToplevelClose();
    }

    // ===== THE SESSION LOCK =====
    bool UltraCanvasWaylandWindow::CreateLockSurface(UltraCanvasWaylandApplication* app) {
        const WaylandOutput* info = nullptr;
        if (config_.desktopArea.width > 0 && config_.desktopArea.height > 0) {
            info = app->FindOutputAt(config_.desktopArea.x, config_.desktopArea.y);
        }
        if (!info && !app->GetOutputs().empty()) info = &app->GetOutputs().front();
        if (!info || !info->output) return false;   // a lock surface needs its output
        ext_session_lock_v1* lock = app->AcquireSessionLock();
        if (!lock) return false;
        layerOutput = info->output;
        lockSurface = ext_session_lock_v1_get_lock_surface(lock, surface, info->output);
        if (!lockSurface) {
            app->ReleaseSessionLock();
            return false;
        }
        ext_session_lock_surface_v1_add_listener(lockSurface, &kLockListener, this);
        if (info->Width() > 0 && info->Height() > 0) {
            config_.width = info->Width();
            config_.height = info->Height();
            config_.x = info->x;
            config_.y = info->y;
            SetBounds(Rect2Di(0, 0, config_.width, config_.height));
        }
        return true;
    }

    void UltraCanvasWaylandWindow::HandleLockConfigure(uint32_t serial, uint32_t width, uint32_t height) {
        if (!lockSurface) return;
        ext_session_lock_surface_v1_ack_configure(lockSurface, serial);
        lastConfigureSerial = serial;
        const bool first = !configured;
        configured = true;
        if (width > 0 && height > 0) {
            pendingResize = true;
            pendingWidth = static_cast<int>(width);
            pendingHeight = static_cast<int>(height);
        }
        FinishConfigure(first);
    }

    void UltraCanvasWaylandWindow::DescribeToplevel() {
        if (!toplevel) return;
        xdg_toplevel_set_title(toplevel, config_.title.c_str());
        xdg_toplevel_set_app_id(toplevel, AppId().c_str());
        ApplySizeLimits();
        ApplyDecoration();
        ApplyType();
    }

    void UltraCanvasWaylandWindow::ApplyDecoration() {
        auto* app = App();
        if (!app || !toplevel) return;
        if (app->GetDecorationManager() && !decoration) {
            decoration = zxdg_decoration_manager_v1_get_toplevel_decoration(app->GetDecorationManager(), toplevel);
            zxdg_toplevel_decoration_v1_add_listener(decoration, &kDecorationListener, this);
        }
        if (decoration) {
            // Without the manager the compositor decides; with it, the
            // compositor draws the frame of an ordinary window and none for
            // a borderless one (this backend draws no frames of its own).
            zxdg_toplevel_decoration_v1_set_mode(decoration, WantsServerDecoration()
                    ? ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE
                    : ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE);
        }
    }

    void UltraCanvasWaylandWindow::ApplySizeLimits() {
        if (!toplevel) return;
        if (!config_.resizable) {
            xdg_toplevel_set_min_size(toplevel, config_.width, config_.height);
            xdg_toplevel_set_max_size(toplevel, config_.width, config_.height);
            return;
        }
        xdg_toplevel_set_min_size(toplevel, std::max(0, config_.minWidth), std::max(0, config_.minHeight));
        xdg_toplevel_set_max_size(toplevel, std::max(0, config_.maxWidth), std::max(0, config_.maxHeight));
    }

    void UltraCanvasWaylandWindow::ApplyType() {
        if (!toplevel) return;
        if (config_.type == WindowType::Fullscreen || config_.type == WindowType::SessionLock) {
            // A lock screen on a compositor without ext-session-lock: all
            // the client can ask for is the whole screen.
            xdg_toplevel_set_fullscreen(toplevel, nullptr);
        } else if (config_.type == WindowType::Desktop) {
            // Until the desktop shell backend puts it on the layer shell, a
            // desktop window is a maximized toplevel.
            xdg_toplevel_set_maximized(toplevel);
        }
    }

    // ===== THE BUFFERS =====
    bool UltraCanvasWaylandWindow::CreateShmBuffer(ShmBuffer& out, int width, int height) {
        auto* app = App();
        if (!app || !app->GetShm() || width <= 0 || height <= 0) return false;
        const int stride = width * 4;
        const size_t size = static_cast<size_t>(stride) * height;
        int fd = memfd_create("ultracanvas-window", MFD_CLOEXEC);
        if (fd < 0) return false;
        if (ftruncate(fd, static_cast<off_t>(size)) != 0) {
            close(fd);
            return false;
        }
        void* map = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (map == MAP_FAILED) {
            close(fd);
            return false;
        }
        wl_shm_pool* pool = wl_shm_create_pool(app->GetShm(), fd, static_cast<int32_t>(size));
        out.buffer = wl_shm_pool_create_buffer(pool, 0, width, height, stride, WL_SHM_FORMAT_ARGB8888);
        wl_shm_pool_destroy(pool);
        close(fd);
        if (!out.buffer) {
            munmap(map, size);
            return false;
        }
        wl_buffer_add_listener(out.buffer, &kBufferListener, &out);
        out.map = map;
        out.size = size;
        out.width = width;
        out.height = height;
        out.stride = stride;
        out.busy = false;
        return true;
    }

    void UltraCanvasWaylandWindow::DestroyShmBuffer(ShmBuffer& buffer) {
        if (buffer.buffer) wl_buffer_destroy(buffer.buffer);
        if (buffer.map) munmap(buffer.map, buffer.size);
        buffer = ShmBuffer{};
    }

    void UltraCanvasWaylandWindow::DestroyAllBuffers() {
        for (auto& buffer : buffers) DestroyShmBuffer(*buffer);
        buffers.clear();
    }

    void UltraCanvasWaylandWindow::OnBufferRelease(void* data, wl_buffer*) {
        auto* buffer = static_cast<ShmBuffer*>(data);
        buffer->busy = false;
    }

    UltraCanvasWaylandWindow::ShmBuffer* UltraCanvasWaylandWindow::FreeBuffer(int width, int height) {
        // Buffers of another size are stale: let them go when released.
        for (auto it = buffers.begin(); it != buffers.end();) {
            if (!(*it)->busy && ((*it)->width != width || (*it)->height != height)) {
                DestroyShmBuffer(**it);
                it = buffers.erase(it);
            } else {
                ++it;
            }
        }
        for (auto& buffer : buffers) {
            if (!buffer->busy) return buffer.get();
        }
        if (buffers.size() >= 3) return nullptr;   // the compositor holds them all; next release
        auto fresh = std::make_unique<ShmBuffer>();
        if (!CreateShmBuffer(*fresh, width, height)) return nullptr;
        buffers.push_back(std::move(fresh));
        return buffers.back().get();
    }

    // ===== THE DRAWING SURFACE =====
    bool UltraCanvasWaylandWindow::CreateNativeCairoSurface() {
        const int physW = std::max(1, LogicalToPhysical(config_.width));
        const int physH = std::max(1, LogicalToPhysical(config_.height));
        cairo_surface_t* created = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, physW, physH);
        if (!created || cairo_surface_status(created) != CAIRO_STATUS_SUCCESS) {
            debugOutput << "UltraCanvas Wayland: cairo_image_surface_create failed" << std::endl;
            if (created) cairo_surface_destroy(created);
            return false;
        }
        // 1 user unit = deviceScale device pixels: the UI keeps drawing in
        // logical units, as on every other backend.
        cairo_surface_set_device_scale(created, deviceScale, deviceScale);
        cairo_surface_set_fallback_resolution(created, 96, 96);
        nativeSurface = created;
        return true;
    }

    void UltraCanvasWaylandWindow::DestroyNativeCairoSurface() {
        if (nativeSurface) {
            cairo_surface_destroy(static_cast<cairo_surface_t*>(nativeSurface));
            nativeSurface = nullptr;
        }
    }

    bool UltraCanvasWaylandWindow::RecreateNativeSurface() {
        std::lock_guard<std::mutex> lock(surfaceMutex);
        auto* old = static_cast<cairo_surface_t*>(nativeSurface);
        if (!CreateNativeCairoSurface()) return false;
        if (old) cairo_surface_destroy(old);
        if (surface) wl_surface_set_buffer_scale(surface, std::max(1, static_cast<int>(deviceScale)));
        return true;
    }

    void UltraCanvasWaylandWindow::DoResizeNative() {
        RecreateNativeSurface();
        InvalidateWindowNative();
    }

    void UltraCanvasWaylandWindow::Present() {
        auto* app = App();
        if (!surface || !nativeSurface || !configured || !_windowVisible || !app) {
            presentWanted = presentWanted || (surface && !configured);
            return;
        }
        auto* image = static_cast<cairo_surface_t*>(nativeSurface);
        cairo_surface_flush(image);
        const int width = cairo_image_surface_get_width(image);
        const int height = cairo_image_surface_get_height(image);
        ShmBuffer* buffer = FreeBuffer(width, height);
        if (!buffer) {
            presentWanted = true;   // every buffer is with the compositor; OnBufferRelease frees one
            return;
        }
        presentWanted = false;
        const unsigned char* source = cairo_image_surface_get_data(image);
        const int sourceStride = cairo_image_surface_get_stride(image);
        if (sourceStride == buffer->stride) {
            std::memcpy(buffer->map, source, buffer->size);
        } else {
            for (int y = 0; y < height; ++y) {
                std::memcpy(static_cast<unsigned char*>(buffer->map) + y * buffer->stride,
                            source + y * sourceStride, static_cast<size_t>(width) * 4);
            }
        }
        buffer->busy = true;
        wl_surface_set_buffer_scale(surface, std::max(1, static_cast<int>(deviceScale)));
        wl_surface_attach(surface, buffer->buffer, 0, 0);
        wl_surface_damage_buffer(surface, 0, 0, width, height);
        wl_surface_commit(surface);
        app->Flush();
    }

    void UltraCanvasWaylandWindow::InvalidateWindowNative() {
        Present();
    }

    // ===== LIFETIME =====
    void UltraCanvasWaylandWindow::DestroyNative() {
        auto* app = App();
        if (app) app->ForgetWindow(this);
        renderContext.reset();
        DestroyNativeCairoSurface();
        DestroyAllBuffers();
        for (EdgeStrut& strut : struts) DestroyStrut(strut);
        if (activationToken) { xdg_activation_token_v1_destroy(activationToken); activationToken = nullptr; }
        if (popup) { xdg_popup_destroy(popup); popup = nullptr; }
        popupWanted = false;
        if (lockSurface) {
            ext_session_lock_surface_v1_destroy(lockSurface);
            lockSurface = nullptr;
            if (app) app->ReleaseSessionLock();   // the last lock window unlocks
        }
        if (layerSurface) { zwlr_layer_surface_v1_destroy(layerSurface); layerSurface = nullptr; }
        panelLayer = false;
        layerOutput = nullptr;
        if (decoration) { zxdg_toplevel_decoration_v1_destroy(decoration); decoration = nullptr; }
        if (toplevel) { xdg_toplevel_destroy(toplevel); toplevel = nullptr; }
        if (xdgSurface) { xdg_surface_destroy(xdgSurface); xdgSurface = nullptr; }
        if (surface) { wl_surface_destroy(surface); surface = nullptr; }
        enteredOutputs.clear();
        configured = false;
        if (app) app->Flush();
    }

    void UltraCanvasWaylandWindow::Show() {
        if (!_created || _windowVisible || !surface) return;
        auto* app = App();
        // A popup gets its role now, at the position set since creation;
        // one that could not be placed stays hidden.
        if (popupWanted && !popup && (!app || !CreatePopupRole(app))) return;
        // So does a panel that was hidden (Hide).
        if (panelLayer && !layerSurface) {
            auto* parent = PlacingParent();
            if (!app || !parent || !CreatePanelLayer(app, parent)) return;
        } else if (panelLayer) {
            ApplyPanelPosition();
        }
        // Unmapping discarded what the compositor knew about the window
        // (xdg_toplevel): without its application id a taskbar has a window
        // of nobody's. The parent is not named again: it may be gone.
        if (toplevelForgotten) {
            toplevelForgotten = false;
            DescribeToplevel();
        }
        // The first commit without a buffer asks for the initial configure;
        // the first frame goes up once it is acked (HandleSurfaceConfigure).
        // A lock surface is configured on creation and must not be
        // committed before its first frame.
        if (!configured && !lockSurface) {
            wl_surface_commit(surface);
            if (app) app->Flush();
        }
        _windowVisible = true;
        presentWanted = true;
        HandleWindowShown();
        if (onWindowShow) onWindowShow();
        RequestRedraw();
    }

    void UltraCanvasWaylandWindow::Hide() {
        if (!_created || !_windowVisible || !surface) return;
        // A lock surface may not go without a buffer: a lock screen is
        // closed, not hidden.
        if (lockSurface) return;
        if (popup) {
            // A popup is dismissed for good; the next Show makes a new one.
            DestroyPopupRole();
        } else {
            // A surface with no buffer is unmapped; the next Show commits anew
            // and the compositor configures it again.
            wl_surface_attach(surface, nullptr, 0, 0);
            wl_surface_commit(surface);
            // A panel's role goes with it; the next Show gives it anew. A
            // compositor may configure a layer surface once more as it is
            // unmapped (labwc does, arranging the others), and to answer
            // that is an error that ends the program: "wrong configure
            // serial". What is destroyed gets no more events.
            if (panelLayer && layerSurface) {
                zwlr_layer_surface_v1_destroy(layerSurface);
                layerSurface = nullptr;
            }
            configured = false;
            toplevelForgotten = toplevel != nullptr;
        }
        if (auto* app = App()) app->Flush();
        _windowVisible = false;
        HandleWindowHidden();
        if (onWindowHide) onWindowHide();
    }

    void UltraCanvasWaylandWindow::SetBadgeCount(int count) {
        auto* app = App();
        LinuxLauncherEntry::SetCount(app ? app->GetAppName() : std::string(), count);
    }

    void UltraCanvasWaylandWindow::RaiseAndFocus() {
        // A client asks for the focus through xdg-activation: a token the
        // compositor issues against the last input this program had (its
        // serial, the seat, the surface that has the focus), then the
        // activation of this surface with it. The compositor decides: one
        // that found no recent input behind the token marks the window
        // urgent instead (sway's default), as a manager would on X11. A
        // compositor without the protocol: nothing, as before.
        auto* app = App();
        if (!app || !app->GetActivation() || !toplevel || !surface) return;
        if (activationToken) xdg_activation_token_v1_destroy(activationToken);
        activationToken = xdg_activation_v1_get_activation_token(app->GetActivation());
        xdg_activation_token_v1_add_listener(activationToken, &kActivationTokenListener, this);
        xdg_activation_token_v1_set_app_id(activationToken, AppId().c_str());
        if (app->GetSeat() && app->GetLastInputSerial() != 0) {
            xdg_activation_token_v1_set_serial(activationToken, app->GetLastInputSerial(), app->GetSeat());
        }
        if (UltraCanvasWaylandWindow* focused = app->GetKeyboardWindow()) {
            if (focused->GetSurface()) xdg_activation_token_v1_set_surface(activationToken, focused->GetSurface());
        }
        xdg_activation_token_v1_commit(activationToken);
        app->Flush();
    }

    void UltraCanvasWaylandWindow::HandleActivationToken(const char* token) {
        auto* app = App();
        if (activationToken) {
            xdg_activation_token_v1_destroy(activationToken);
            activationToken = nullptr;
        }
        if (!app || !app->GetActivation() || !surface || !token) return;
        xdg_activation_v1_activate(app->GetActivation(), token, surface);
        app->Flush();
    }

    // ----- what the compositor says -----
    void UltraCanvasWaylandWindow::HandleSurfaceConfigure(uint32_t serial) {
        if (!xdgSurface) return;
        xdg_surface_ack_configure(xdgSurface, serial);
        lastConfigureSerial = serial;
        const bool first = !configured;
        configured = true;
        FinishConfigure(first);
    }

    void UltraCanvasWaylandWindow::FinishConfigure(bool first) {
        if (pendingResize) {
            pendingResize = false;
            if (pendingWidth != config_.width || pendingHeight != config_.height) {
                UCEvent event;
                event.type = UCEventType::WindowResize;
                event.timestamp = std::chrono::steady_clock::now();
                event.nativeWindowHandle = reinterpret_cast<NativeWindowHandle>(surface);
                event.targetWindow = GetWindowWeakPtr();
                event.width = pendingWidth;
                event.height = pendingHeight;
                if (auto* app = App()) app->PushEvent(event);
                return;   // the frame follows the resize
            }
        }
        if (first || presentWanted) {
            RequestRedraw();
            if (renderContext) Present();
        }
    }

    void UltraCanvasWaylandWindow::HandleToplevelConfigure(int32_t width, int32_t height, const std::vector<uint32_t>& states) {
        bool maximized = false, fullscreen = false;
        for (uint32_t state : states) {
            if (state == XDG_TOPLEVEL_STATE_MAXIMIZED) maximized = true;
            if (state == XDG_TOPLEVEL_STATE_FULLSCREEN) fullscreen = true;
        }
        if (fullscreen) _state = WindowState::Fullscreen;
        else if (maximized) _state = WindowState::Maximized;
        else if (_state == WindowState::Maximized || _state == WindowState::Fullscreen) _state = WindowState::Normal;
        // 0x0 leaves the size to the client; otherwise the compositor's size
        // is the window's (a non-resizable window has pinned min == max).
        if (width > 0 && height > 0) {
            pendingResize = true;
            pendingWidth = width;
            pendingHeight = height;
        }
    }

    void UltraCanvasWaylandWindow::HandleToplevelClose() {
        UCEvent event;
        event.type = UCEventType::WindowCloseRequest;
        event.timestamp = std::chrono::steady_clock::now();
        event.nativeWindowHandle = reinterpret_cast<NativeWindowHandle>(surface);
        event.targetWindow = GetWindowWeakPtr();
        if (auto* app = App()) app->PushEvent(event);
    }

    void UltraCanvasWaylandWindow::HandleOutputEnter(wl_output* output) {
        if (std::find(enteredOutputs.begin(), enteredOutputs.end(), output) == enteredOutputs.end()) {
            enteredOutputs.push_back(output);
        }
        HandleOutputsChanged();
    }

    void UltraCanvasWaylandWindow::HandleOutputLeave(wl_output* output) {
        enteredOutputs.erase(std::remove(enteredOutputs.begin(), enteredOutputs.end(), output), enteredOutputs.end());
        HandleOutputsChanged();
    }

    void UltraCanvasWaylandWindow::HandleOutputsChanged() {
        if (!_created) return;
        if (RefreshDeviceScale()) {
            HandleDeviceScaleChange();
            if (auto* app = App()) app->SelectMouseCursorNative(this, GetCurrentMouseCursor());
        }
    }

    int UltraCanvasWaylandWindow::GetOutputScale() const {
        auto* app = App();
        int scale = 1;
        if (!app) return scale;
        for (wl_output* output : enteredOutputs) {
            if (const WaylandOutput* info = app->FindOutput(output)) scale = std::max(scale, info->scale);
        }
        return scale;
    }

    float UltraCanvasWaylandWindow::QueryNativeDeviceScale() const {
        return static_cast<float>(GetOutputScale());
    }

    // ===== PROPERTIES =====
    void UltraCanvasWaylandWindow::SetWindowTitle(const std::string& title) {
        config_.title = title;
        if (toplevel) {
            xdg_toplevel_set_title(toplevel, title.c_str());
            if (auto* app = App()) app->Flush();
        }
    }

    void UltraCanvasWaylandWindow::SetWindowIcon(const std::string& iconPath) {
        // xdg-shell has no window icon; the compositor takes it from the
        // desktop entry the app id names (xdg-toplevel-icon may come later).
        (void)iconPath;
    }

    void UltraCanvasWaylandWindow::SetWindowSize(int width, int height) {
        config_.width = width;
        config_.height = height;
        if (_created) {
            ApplySizeLimits();
            // With the next commit: the frame of that size
            if (panelLayer && layerSurface) {
                zwlr_layer_surface_v1_set_size(layerSurface, static_cast<uint32_t>(std::max(1, width)),
                                               static_cast<uint32_t>(std::max(1, height)));
            }
            _needsResize = true;
        } else {
            UltraCanvasWindowBase::SetSize(width, height);
        }
    }

    void UltraCanvasWaylandWindow::SetWindowPosition(int x, int y) {
        // A client does not place its own toplevels on Wayland; the
        // compositor does, and the wish is kept for GetWindowPosition. A
        // child placed by its parent moves: a panel through its margins,
        // a popup through a new positioner (xdg_wm_base 3).
        config_.x = x;
        config_.y = y;
        auto* app = App();
        if (!app) return;
        if (panelLayer && layerSurface && configured) {
            ApplyPanelPosition();
            wl_surface_commit(surface);
            app->Flush();
        } else if (popup && app->GetXdgWmBaseVersion() >= 3) {
            if (auto* parent = PlacingParent()) {
                if (xdg_positioner* positioner = MakePositioner(app, parent)) {
                    xdg_popup_reposition(popup, positioner, ++repositionToken);
                    xdg_positioner_destroy(positioner);
                    app->Flush();
                }
            }
        }
    }

    void UltraCanvasWaylandWindow::GetWindowPosition(int& x, int& y) const {
        x = std::max(0, config_.x);
        y = std::max(0, config_.y);
    }

    void UltraCanvasWaylandWindow::SetResizable(bool resizable) {
        config_.resizable = resizable;
        ApplySizeLimits();
    }

    void UltraCanvasWaylandWindow::Minimize() {
        if (!toplevel) return;
        xdg_toplevel_set_minimized(toplevel);
        // xdg-shell does not report a minimized state back; take it as done.
        _state = WindowState::Minimized;
        HandleWindowHidden();
        if (auto* app = App()) app->Flush();
    }

    void UltraCanvasWaylandWindow::Maximize() {
        if (!toplevel) return;
        xdg_toplevel_set_maximized(toplevel);
        if (auto* app = App()) app->Flush();
    }

    void UltraCanvasWaylandWindow::Restore() {
        if (!toplevel) return;
        if (_state == WindowState::Fullscreen) xdg_toplevel_unset_fullscreen(toplevel);
        xdg_toplevel_unset_maximized(toplevel);
        if (_state == WindowState::Minimized) {
            // Nothing in xdg-shell un-minimizes; a fresh commit puts the
            // window back where compositors let a client do that.
            _state = WindowState::Normal;
            HandleWindowShown();
            Present();
        }
        if (auto* app = App()) app->Flush();
    }

    void UltraCanvasWaylandWindow::SetFullscreen(bool fullscreen) {
        if (!toplevel) return;
        if (fullscreen) xdg_toplevel_set_fullscreen(toplevel, nullptr);
        else xdg_toplevel_unset_fullscreen(toplevel);
        if (auto* app = App()) app->Flush();
    }

    NativeWindowHandle UltraCanvasWaylandWindow::GetNativeHandle() const {
        return reinterpret_cast<NativeWindowHandle>(surface);
    }

    void UltraCanvasWaylandWindow::GetScreenSize(int& width, int& height) const {
        int x, y;
        GetScreenBounds(x, y, width, height);
    }

    void UltraCanvasWaylandWindow::GetScreenBounds(int& x, int& y, int& width, int& height) const {
        x = y = width = height = 0;
        auto* app = App();
        if (!app) return;
        // The output the window is on (a desktop: the one it was asked
        // for); the first output before it is on any.
        const WaylandOutput* info = nullptr;
        if (!enteredOutputs.empty()) info = app->FindOutput(enteredOutputs.front());
        if (!info && layerOutput) info = app->FindOutput(layerOutput);
        if (!info && !app->GetOutputs().empty()) info = &app->GetOutputs().front();
        if (!info) return;
        x = info->x;
        y = info->y;
        width = info->Width();
        height = info->Height();
    }

    void UltraCanvasWaylandWindow::SetTransientParent(UltraCanvasWindowBase* parent) {
        if (!toplevel) return;
        auto* other = dynamic_cast<UltraCanvasWaylandWindow*>(parent);
        xdg_toplevel_set_parent(toplevel, other ? other->GetToplevel() : nullptr);
    }

    bool UltraCanvasWaylandWindow::StartNativeFileDrag(const std::vector<std::string>& filePaths,
                                                       std::function<void(bool, bool)> onFinished) {
        // The seat's data device, which the clipboard backend holds.
        auto* clipboard = UltraCanvasWaylandClipboard::Current();
        return clipboard && clipboard->StartFileDrag(this, filePaths, std::move(onFinished));
    }

    bool UltraCanvasWaylandWindow::StartNativeSaveDrag(const std::string&,
                                                       std::function<void(const std::string&)>) {
        // XDS (a file dragged out of a Save dialog, the target naming the
        // folder) is an X11 convention with no Wayland counterpart.
        debugOutput << "UltraCanvas Wayland: a save drag (XDS) has no Wayland form" << std::endl;
        return false;
    }

} // namespace UltraCanvas
