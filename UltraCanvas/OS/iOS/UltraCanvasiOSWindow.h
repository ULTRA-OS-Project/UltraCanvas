// OS/iOS/UltraCanvasiOSWindow.h
// iOS window: a Cairo image surface presented as the contents of the root
// view's CALayer - the Windows / Android model (an image surface plus an
// explicit present), not the macOS one: cairo's Quartz surface needs
// ApplicationServices, which iOS lacks
// (Docs/UltraCanvas/iOSPortInvestigation.md 3.3). The window always covers
// the whole view, so of an application's windows one is seen: the topmost
// visible one of the application's stack (UltraCanvasiOSApplication,
// include/UltraCanvasScreenWindowStack.h), which alone presents. The other
// desktop window-management calls are accepted no-ops.
// Version: 1.6.0 - PresentiOSEditMenu / MoveiOSEditMenu: Apple's edit menu at the focused text
// Version: 1.5.0 - NoteiOSPickedFolder: the folder the picker answered, for FolderAccess
// Version: 1.4.0 - one of the application's stack of windows: presents only while it has the screen
// Version: 1.3.0 - the content layer inside the safe area, the margin colour
// Version: 1.2.0 - SetiOSPointerCursor
// Version: 1.1.0 - SetiOSKeyboardWanted
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#pragma once

#ifndef ULTRACANVAS_IOS_WINDOW_H
#define ULTRACANVAS_IOS_WINDOW_H

// ===== CORE INCLUDES =====
#include "UltraCanvasRenderContext.h"

#include <cairo/cairo.h>
#include <pango/pangocairo.h>

#include <cstdint>

namespace UltraCanvas {

    class UltraCanvasiOSApplication;

    // The root view the backend's main (OS/iOS/UltraCanvasiOSMain.mm) puts in
    // the key window before the application's main body runs; a UIView*, kept
    // opaque so this header compiles as plain C++. Null before launch.
    void* GetiOSRootView();
    void SetiOSRootView(void* view);
    // Raise (true) or lower (false) the software keyboard: the root view
    // becomes or stops being the first responder (OS/iOS/UltraCanvasiOSMain.mm).
    void SetiOSKeyboardWanted(bool wanted);
    // Compare the software keyboard's copy of the focused text (the text
    // before the caret, its document) with the element's, and take the
    // element's when they differ; the keyboard's traits follow the field.
    void RefreshiOSTextContext();
    // Apple's edit menu (Cut, Copy, Paste, Select All) at the focused text.
    // False while the root view is not the keyboard's editor yet - the field
    // was given the focus this very turn - and no menu can be shown.
    bool PresentiOSEditMenu();
    // The text moved (the keyboard came up): a menu on screen follows it.
    void MoveiOSEditMenu();
    // The layer the window's frames go into (a CALayer*, opaque here): the
    // root view less the safe area and the keyboard. Null before launch.
    void* GetiOSContentLayer();
    // That area's size in points, the window's size; false before launch.
    bool GetiOSContentSize(int& width, int& height);
    // The colour around it (under the status bar, beside the notch, below
    // the home indicator), which also picks the status bar's text colour.
    void SetiOSMarginColor(uint8_t red, uint8_t green, uint8_t blue);
    // The pointer's shape over the view, an UCMouseCursor (iPad with a
    // trackpad or mouse: UIPointerInteraction, OS/iOS/UltraCanvasiOSMain.mm).
    void SetiOSPointerCursor(int cursor);
    // The URL (an NSURL*, opaque here) the document picker answered
    // SelectFolder with, its access started: what FolderAccess::Remember
    // makes the folder's bookmark from (OS/iOS/UltraCanvasiOSFolderAccess.mm).
    void NoteiOSPickedFolder(void* url);

    // ===== iOS WINDOW CLASS =====
    class UltraCanvasiOSWindow : public UltraCanvasWindowBase {
    protected:
        void* rootView = nullptr;   // UIView*, borrowed: owned by the view controller

        bool CreateNative() override;
        void DestroyNative() override;
        void DoResizeNative() override;
        bool RecreateNativeSurface() override;
        float QueryNativeDeviceScale() const override;

    public:
        UltraCanvasiOSWindow();
        // Releases the native half however the window dies (as the Android
        // window does): ~UltraCanvasWindowBase cannot reach an override.
        ~UltraCanvasiOSWindow() override;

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

        // ===== FROM THE VIEW (main thread) =====
        // The view's bounds changed (rotation, split view, Stage Manager):
        // the size in points.
        void HandleViewResized(int widthPoints, int heightPoints);
        // Backgrounded / back: no rendering while the app cannot be seen.
        void HandleEnteredBackground();
        void HandleEnteredForeground();
        // Hidden on the way to the background, to be shown again on the way
        // back: still the window input is meant for.
        bool WaitsForForeground() const { return autoHiddenInBackground; }

    private:
        bool autoHiddenInBackground = false;
        bool CreateNativeCairoSurface();
        void DestroyNativeCairoSurface();
        // Hand the image surface's pixels to the view's layer.
        void PresentSurface();
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_IOS_WINDOW_H
