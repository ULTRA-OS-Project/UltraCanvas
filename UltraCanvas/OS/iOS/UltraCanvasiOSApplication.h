// OS/iOS/UltraCanvasiOSApplication.h
// iOS platform implementation for UltraCanvas Framework.
// UIKit owns the main thread through UIApplicationMain; the framework's
// blocking Run() loop is started on that thread once the application has
// finished launching (OS/iOS/UltraCanvasiOSMain.mm), and
// CollectAndProcessNativeEvents runs the main run loop one turn at a time, so
// UIKit's touch and lifecycle callbacks arrive inside it
// (Docs/UltraCanvas/iOSPortInvestigation.md 3.2, option A).
// Version: 1.6.0 - Apple's edit menu for a text field (ShowEditMenuNative), its commands
// Version: 1.5.0 - the windows are a stack (UltraCanvasScreenWindowStack): the top one has the screen, the
//                 finger, the pointer and the keys; a press stays with the window it began in
// Version: 1.4.0 - autocorrection: the focused text before the caret as the keyboard's document; field kinds
// Version: 1.3.0 - an iPad's trackpad or mouse: buttons, hover, scrolling, the pointer's shape
// Version: 1.2.0 - composition: marked text as TextComposition, the caret rect for the IME
// Version: 1.1.0 - the software and hardware keyboards, host appearance
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#pragma once

#ifndef ULTRACANVAS_IOS_APPLICATION_H
#define ULTRACANVAS_IOS_APPLICATION_H

// ===== CORE INCLUDES =====
#include "../../include/UltraCanvasWindow.h"
#include "../../include/UltraCanvasEvent.h"
#include "../../include/UltraCanvasCommonTypes.h"
#include "../../include/UltraCanvasScreenWindowStack.h"

#include <chrono>
#include <cstdint>
#include <string>

namespace UltraCanvas {

    class UltraCanvasiOSWindow;

    // The kind of field that has the focus, for the software keyboard's
    // layout and whether it corrects (OS/iOS/UltraCanvasiOSMain.mm).
    enum class iOSTextKind { Text, Password, Email, Url, Number, Decimal, Phone, Search };

    // ===== iOS APPLICATION CLASS =====
    class UltraCanvasiOSApplication : public UltraCanvasApplicationBase {
    private:
        static UltraCanvasiOSApplication* instance;

        // CFRunLoopSourceRef: signalled by WakeUpEventLoop (any thread) so the
        // run-loop turn in CollectAndProcessNativeEvents returns at once.
        void* wakeupSource = nullptr;

        // Tap -> double-click synthesis (as the Android backend does it).
        double lastTapTime = 0.0;
        int lastTapX = 0;
        int lastTapY = 0;
        double doubleClickTime = 0.3;     // seconds
        int doubleClickDistance = 20;     // points; generous for fingers

        // Latched once a second finger lands: the rest of the gesture is
        // delivered as touch events only (the Android rule), so a pinch
        // cannot also drag whatever the first finger hit.
        bool multiTouchGesture = false;
        int touchesDown = 0;

        // The trackpad's or mouse's button held since its press, none when
        // nothing is; the last point it was seen at; the scrolling not yet
        // delivered as a whole notch, and whether this gesture delivered one.
        UCMouseButton pointerButton = UCMouseButton::NoneButton;
        int pointerX = 0;
        int pointerY = 0;
        float scrollRestX = 0.0f;
        float scrollRestY = 0.0f;
        bool scrollNotched = false;

    public:
        UltraCanvasiOSApplication();
        ~UltraCanvasiOSApplication() override;

        static UltraCanvasiOSApplication* GetInstance() {
            return UltraCanvasiOSApplication::instance;
        }

        // The window the view shows and its input goes to: the top of the
        // stack below. A window's popups render in-process on top of it.
        UltraCanvasiOSWindow* GetPrimaryWindow();

        // ===== THE WINDOWS ON THE VIEW (called by UltraCanvasiOSWindow) =====
        // The root view has one content layer, and every window covers it
        // whole. They are kept in a stack and the topmost visible one has
        // the screen (include/UltraCanvasScreenWindowStack.h, which the
        // Android backend keeps too): it alone puts its frames into the
        // layer, and the fingers, the pointer, the keys and the keyboard's
        // text are its. Showing a window or RaiseAndFocus() puts it on top;
        // hiding or closing it gives the screen to the window beneath, which
        // is drawn again. Before this every window presented into the layer
        // while all input went to the first window made: a dialog opened
        // over the main window could be seen and not pressed.
        void ScreenWindowCreated(UltraCanvasiOSWindow* window);
        void ScreenWindowDestroyed(UltraCanvasiOSWindow* window);
        void ScreenWindowRaised(UltraCanvasiOSWindow* window);
        void ScreenWindowHidden(UltraCanvasiOSWindow* window);
        // Whether this window is the one whose frames go into the layer.
        bool HasScreen(const UltraCanvasiOSWindow* window) const;
        // Whether any window is: with none, the layer shows nothing.
        bool AnyWindowOnScreen() const;
        // The view's content area changed size (rotation, split view, the
        // keyboard, the safe area), in points: every window is that size,
        // the covered ones too - the one beneath is the next to be seen.
        void HandleViewResized(int widthPoints, int heightPoints);

        // ===== INPUT FROM THE VIEW (main thread) =====
        // One finger, in the view's coordinates (points = logical units).
        // `phase`: 0 began, 1 moved, 2 ended, 3 cancelled. `fingerId` is
        // stable for the finger's whole touch; `fingersDown` counts every
        // finger on the screen after this change.
        void HandleTouch(int phase, int fingerId, float x, float y, float pressure,
                         int fingersDown, double timestamp);
        // ===== A POINTER: AN iPAD'S TRACKPAD OR MOUSE (main thread) =====
        // Its presses arrive as indirect-pointer touches (Info.plist's
        // UIApplicationSupportsIndirectInputEvents) and become mouse events
        // only - not touch events, it is no finger. `phase` as HandleTouch's;
        // `buttons` the UIEventButtonMask bits of the press (1 primary,
        // 2 secondary, 4 middle); `clicks` the touch's tapCount, 2 a double
        // click.
        void HandlePointerButton(int phase, float x, float y, int buttons, int clicks,
                                 bool shift, bool ctrl, bool alt, bool meta);
        // The pointer - or a Pencil above the screen - moved with nothing
        // pressed (UIHoverGestureRecognizer); `inside` false when it left.
        void HandlePointerHover(float x, float y, bool inside);
        // Two-finger scrolling on the trackpad or a mouse wheel
        // (UIPanGestureRecognizer for scroll events only): how far the
        // content moved since the last call, in points, as the system's
        // scrolling direction has it. `ended` closes the gesture.
        void HandlePointerScroll(float x, float y, float dx, float dy, bool ended);
        // The view queued events: end the run-loop turn now. (A UIKit
        // callback is a handled source, so the turn returns anyway; this
        // also covers one delivered outside it.)
        void WakeUpEventLoopFromView() { WakeUpEventLoop(); }
        // ===== KEYBOARD (main thread) =====
        // A key of a hardware keyboard (UIPress): `text` is what it types,
        // "" for a key that types nothing (an arrow) or a shortcut.
        void HandleKey(bool down, UCKeys key, int nativeKeyCode, bool shift, bool ctrl,
                       bool alt, bool meta, const std::string& text);
        // The software keyboard typed text (UIKeyInput insertText:), which
        // belongs to no single key: a letter, an autocompleted word, an
        // emoji. "\n" is the Return key.
        void HandleInsertText(const std::string& utf8);
        // The software keyboard's backspace (UIKeyInput deleteBackward).
        void HandleDeleteBackward();
        // Composition (UITextInput marked text): the text being composed and
        // its caret as a byte offset into it; "" ends it with nothing typed.
        // It reaches the focused element as TextComposition events when the
        // element draws compositions, and not at all otherwise until the
        // commit (the Android rule).
        void HandleSetMarkedText(const std::string& utf8, int caretBytes);
        // The input method keeps what was composed: it is typed.
        void HandleUnmarkText();
        // Where the focused element's caret is, in the window (= view)
        // coordinates: for the input method's candidate window. The whole
        // element when it has no caret to tell, nothing without a focus.
        Rect2Df CaretRectInWindow();
        // The trait collection changed (dark mode, contrast, Dynamic Type).
        void HandleTraitsChanged();

        // ===== THE KEYBOARD'S VIEW OF THE TEXT (main thread) =====
        // What the focused element holds before its caret, in the caret's
        // paragraph and at most `maxChars` code points of it; `truncated`
        // when the paragraph went on further back. False when the element
        // shows no text (no IAccessibleText), or hides it (a password). The
        // software keyboard reads it to correct, complete and capitalise.
        bool TextBeforeCaret(int maxChars, std::string& out, bool& truncated);
        iOSTextKind FocusedTextKind();

        // ===== THE EDIT MENU (main thread) =====
        // A right press on a field being edited - a finger resting on it, a
        // trackpad's secondary click - shows Apple's menu, which carries out
        // the commands through the view (cut:, copy:, paste:, selectAll:). A
        // text that cannot be edited raises no keyboard, so the view is not
        // its editor: false, and the framework's own menu opens.
        bool ShowEditMenuNative(UltraCanvasUIElement& element, const Point2Di& positionInWindow) override;
        // Whether the focused element can do the command of UCKeys::X, C, V
        // or A now (Paste: with something on the pasteboard it takes).
        bool CanRunEditCommand(UCKeys key);
        // Does it, before returning: iOS lets paste: read the pasteboard
        // without asking the user, and only while paste: runs.
        void RunEditCommand(UCKeys key);
        // What the menu points at, in the window: the selection, else the caret.
        Rect2Df EditMenuTargetInWindow();

        // Application lifecycle (UIApplicationDelegate).
        void HandleDidEnterBackground();
        void HandleWillEnterForeground();
        void HandleDidBecomeActive();
        void HandleWillResignActive();

        // The pointer's shape on an iPad with a trackpad or mouse: the
        // I-beam over text, hidden for NoCursor, the system's round pointer
        // for every other shape (iPadOS has no arrows or resize cursors). A
        // cursor from an image file is the system pointer too.
        bool SelectMouseCursorNative(UltraCanvasWindowBase* win, UCMouseCursor cur) override;
        bool SelectMouseCursorNative(UltraCanvasWindowBase* win, UCMouseCursor cur,
                                     const char* filename, int hotspotX, int hotspotY) override;

    protected:
        // ===== INHERITED FROM BASE APPLICATION =====
        bool InitializeNative() override;
        void ShutdownNative() override;
        void CaptureMouseNative() override;
        void ReleaseMouseNative() override;
        void CollectAndProcessNativeEvents() override;
        void RunInEventLoop() override;
        void WakeUpEventLoop() override;
        void InitializeWakeUp() override;
        void ShutdownWakeUp() override;
        FontStyle DetectSystemFontStyleNative() override;
        FontStyle DetectMonospacedFontStyleNative() override;
        HostAppearance DetectHostAppearanceNative() override;
        void LoadBundledFontsNative() override;
        bool RegisterFontFileNative(const std::string& fontFilePath) override;

    private:
        // Caret-driven software keyboard: a widget claiming the caret shows
        // it; a release hides it on the next loop turn, so focus moving
        // between two text fields does not flicker it (the Android rule). It
        // stays up while the focused element is an editable text all the same:
        // a field hides its caret while text is selected in it.
        void OnTextEditingChanged(bool active);
        bool FocusedTextIsEditable();
        bool pendingKeyboardHide = false;
        // Input reached the focused element this turn: once the turn has
        // processed it, the keyboard's copy of the text is compared with the
        // element's (RunInEventLoop).
        bool textContextDirty = false;
        // An edit menu asked for, shown as soon as the view is the keyboard's
        // editor; given up at the deadline.
        bool editMenuWanted = false;
        std::chrono::steady_clock::time_point editMenuDeadline;
        bool windowResized = false;   // the text moved: the menu follows

        // ===== COMPOSITION STATE =====
        std::string imeComposing;           // the marked text, as composed so far
        bool imeCompositionShown = false;   // the focused element shows a pre-edit
        bool FocusedDrawsComposition();
        void PushComposition(const std::string& utf8, int caretBytes);
        void EndShownComposition();
        void PushCommittedText(const std::string& utf8);

        // Every window on the view.
        UltraCanvasScreenWindowStack<UltraCanvasiOSWindow> screenWindows;
        // The window that newly has the screen is drawn again and, while the
        // application is active, becomes the focused window.
        void OnScreenChanged(UltraCanvasiOSWindow* top);
        // The window the fingers on the screen belong to: the one that had
        // the screen when the first of them landed, until the last lifts -
        // whichever window has it by then (a press that closes its window,
        // or opens another, is released where it was made). None when that
        // window closed under them.
        UltraCanvasiOSWindow* gestureWindow = nullptr;
        // The same for the trackpad's or mouse's press.
        UltraCanvasiOSWindow* pointerWindow = nullptr;

        // A window event (focus, blur) for the window that has the screen,
        // or for a given one.
        void PushWindowEvent(UCEventType type);
        void PushWindowEventTo(UltraCanvasiOSWindow* win, UCEventType type);
        void PushPointerEvent(UltraCanvasiOSWindow* win, UCEventType type, int x, int y,
                              float pressure, int fingerId, int fingersDown);
        // A mouse event of the trackpad or mouse: no finger, no pressure.
        void PushMouseEvent(UltraCanvasiOSWindow* win, UCEventType type, int x, int y,
                            UCMouseButton button, int wheelDelta,
                            bool shift, bool ctrl, bool alt, bool meta);
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_IOS_APPLICATION_H
