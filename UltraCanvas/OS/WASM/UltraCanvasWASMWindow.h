// OS/WASM/UltraCanvasWASMWindow.h
// WebAssembly (Emscripten) platform window implementation
// Version: 2.3.0 - a window opened over the page's own (the first Standard window) is framed
//                  like a dialog, with a close button on its title bar, and fitted into the
//                  browser window: a maximized framed window keeps its title bar
// Version: 2.2.0 - FollowViewport: a maximized window fills the browser viewport again when it
//                  changes size or zoom
// Version: 2.1.0 - a dialog's frame: a title bar above its canvas, dragged to move it
// Version: 2.0.0
// Last Modified: 2026-12-17
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_WASM_WINDOW_H
#define ULTRACANVAS_WASM_WINDOW_H

// ===== CORE INCLUDES =====
// Like the other platform window headers, this file is included from
// include/UltraCanvasWindow.h after UltraCanvasWindowBase is defined.
#include "../../include/UltraCanvasRenderContext.h"

// ===== EMSCRIPTEN / CAIRO INCLUDES =====
#include <emscripten.h>
#include <emscripten/html5.h>
#include <cairo/cairo.h>

#include <string>
#include <vector>
#include <cstdint>

namespace UltraCanvas {

    class UltraCanvasWASMApplication;

// ===== WASM WINDOW CLASS =====
// Each window is an absolutely-positioned HTML <canvas> element. The window
// renders into an offscreen cairo image surface (nativeSurface, like the
// Windows backend); InvalidateWindowNative() presents it by converting the
// surface pixels to RGBA and putImageData()ing them onto the canvas.
//
// The first Standard window opened on the page is the page's own: it has no
// frame, its title is the page's (document.title), and an application
// maximizes it to fill the browser window. A browser draws no window
// frames, so every other Standard window and every dialog gets one of the
// backend's own: a title bar - an HTML element just above the canvas,
// showing the window's title and a close button - that moves the window
// when dragged and reports the new place as a WindowMove; the close button
// asks the window to close as a window manager's does (WindowCloseRequest),
// and a double click maximizes or restores it. A framed Standard window is
// fitted into the browser window when it opens, and one opened with no
// position is centred in it. The window's position stays its canvas's (the
// client area), as on the desktop backends.
    class UltraCanvasWASMWindow : public UltraCanvasWindowBase {
    protected:
        bool CreateNative() override;
        void DestroyNative() override;
        void DoResizeNative() override;
        // devicePixelRatio: the canvas backing store is scaled by it while all
        // CSS/event coordinates stay logical.
        float QueryNativeDeviceScale() const override;
        // Rebuild the offscreen cairo image surface at physical px + device
        // scale, and keep the canvas element's geometry in sync.
        bool RecreateNativeSurface() override;

    public:
        UltraCanvasWASMWindow();
        ~UltraCanvasWASMWindow() override;

        // ===== INHERITED FROM BASE WINDOW =====
        void Show() override;
        void Hide() override;
        void RaiseAndFocus() override;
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
        void GetScreenSize(int& width, int& height) const override;
        // Window geometry lives in CSS pixels (= logical units), like macOS —
        // not in physical device pixels as on X11/Windows.
        void GetNativeWindowSize(int& w, int& h) const override;

        // ===== WASM-SPECIFIC METHODS =====
        const std::string& GetCanvasId() const { return canvasId; }

        // The height of a framed window's title bar, in CSS px.
        static constexpr int kTitleBarHeight = 30;
        // The page's title bar of window `id` was dragged to put its canvas at x, y.
        static void FrameMoved(unsigned long id, int x, int y);
        // The close button on window `id`'s title bar was clicked.
        static void FrameCloseClicked(unsigned long id);
        // Window `id`'s title bar was double-clicked: maximized, it is
        // restored, otherwise maximized.
        static void FrameDoubleClicked(unsigned long id);
        // The browser viewport changed size or zoom: every window picks up
        // the new pixel ratio, and a maximized one fills the viewport again
        // (the way a desktop keeps a maximized window on its work area).
        static void FollowViewport();

    private:
        std::string canvasId;
        std::string canvasSelector;   // "#" + canvasId, kept alive for emscripten callbacks
        unsigned long windowId = 0;
        static unsigned long lastWindowId;

        bool canvasCreated = false;
        // The page's own window (the first Standard window opened on it),
        // 0 until there is one.
        static unsigned long pageWindowId;
        // A title bar of the backend's own: a dialog, or a Standard window
        // other than the page's. Decided once, in CreateNative().
        bool framed = false;
        bool HasFrame() const { return framed; }
        // Where a framed window was before it was maximized, for Restore().
        bool hasRestoreBounds = false;
        int restoreX = 0, restoreY = 0, restoreWidth = 0, restoreHeight = 0;
        // A framed Standard window larger than the browser window is made
        // to fit it (its title bar included), and one without a position is
        // centred in it.
        void FitIntoViewport();
        // After the browser window shrank: a framed window's title bar is
        // brought back where it can be reached.
        void KeepFrameReachable();

        // Wheel notch accumulators (trackpads deliver many sub-notch deltas)
        double wheelAccumX = 0.0;
        double wheelAccumY = 0.0;

        // BGRX -> RGBA staging buffer reused across presents
        std::vector<uint8_t> presentBuffer;

        void CreateCanvasElement();
        void CreateTitleBar();
        void DestroyCanvasElement();
        void UpdateCanvasElementGeometry();
        void RegisterEventCallbacks();
        void UnregisterEventCallbacks();
        void PresentToCanvas();

        UCEvent MakeInputEvent(UCEventType type);
        void PushToApplication(const UCEvent& event);

        static EM_BOOL OnMouseCallback(int eventType, const EmscriptenMouseEvent* mouseEvent, void* userData);
        static EM_BOOL OnWheelCallback(int eventType, const EmscriptenWheelEvent* wheelEvent, void* userData);
        static EM_BOOL OnTouchCallback(int eventType, const EmscriptenTouchEvent* touchEvent, void* userData);
        static EM_BOOL OnFocusCallback(int eventType, const EmscriptenFocusEvent* focusEvent, void* userData);
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_WASM_WINDOW_H
