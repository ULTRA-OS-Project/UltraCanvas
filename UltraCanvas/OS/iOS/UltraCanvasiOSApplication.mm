// OS/iOS/UltraCanvasiOSApplication.mm
// iOS platform implementation for UltraCanvas Framework.
// Version: 1.10.0 - OpenAppSettingsiOS: the app's page in the Settings app
// Version: 1.9.0 - Apple's edit menu for a text field: ShowEditMenuNative, and the commands it runs on the
//                  focused element (RunEditCommand); the keyboard stays while text is selected in a field
// Version: 1.8.0 - the windows are a stack (UltraCanvasScreenWindowStack): the top one presents and takes
//                  the fingers, the pointer and the keys; a press stays with the window it began in; the
//                  view's size and the background reach every window; the destructor destroys the windows
// Version: 1.7.0 - the text input and text area have an IAccessibleText now: the 1.5.0 stand-ins
//                  for the keyboard's context are gone, and their caret rect is the caret's own
// Version: 1.6.0 - a finger's mouse events are marked fromTouch, so its drag over a scroll view scrolls it
// Version: 1.5.0 - the keyboard's context from a text input or text area too (neither has an IAccessibleText)
// Version: 1.4.0 - autocorrection: the focused text before the caret as the keyboard's document; field kinds
// Version: 1.3.0 - an iPad's trackpad or mouse: buttons, hover, scrolling, the pointer's shape
// Version: 1.2.0 - composition: marked text as TextComposition, the caret rect for the IME
// Version: 1.1.0 - the software and hardware keyboards, host appearance
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasEmojiSettings.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasiOSApplication.h"
#include "UltraCanvasiOSWindow.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasCaret.h"
#include "UltraCanvasHostAppearance.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasAccessibility.h"
#include "UltraCanvasEditMenu.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasUtilsUtf8.h"

#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>

#include <fontconfig/fontconfig.h>
#include <pango/pangocairo.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>

namespace UltraCanvas {

    UltraCanvasiOSApplication* UltraCanvasiOSApplication::instance = nullptr;

    UltraCanvasiOSApplication::UltraCanvasiOSApplication() {
        instance = this;
        screenWindows.onScreenChanged =
                [this](UltraCanvasiOSWindow* top) { OnScreenChanged(top); };
    }

    UltraCanvasiOSApplication::~UltraCanvasiOSApplication() {
        // The windows first, while this application is still whole: each one
        // takes itself out of the stack as it goes (ScreenWindowDestroyed),
        // which ~UltraCanvasApplicationBase would otherwise reach after the
        // stack itself was destroyed.
        DestroyWindows();
        if (instance == this) instance = nullptr;
    }

    UltraCanvasiOSWindow* UltraCanvasiOSApplication::GetPrimaryWindow() {
        // The window that has the screen. With none visible - the
        // application is in the background and they wait to come back, or
        // none was shown yet - the topmost of those that wait, else the last
        // made.
        return screenWindows.InputWindow(
                [](const UltraCanvasiOSWindow* win) { return win->WaitsForForeground(); });
    }

    // ===== THE WINDOWS ON THE VIEW =====

    void UltraCanvasiOSApplication::ScreenWindowCreated(UltraCanvasiOSWindow* window) {
        screenWindows.Add(window);   // takes the screen once it is shown
    }

    void UltraCanvasiOSApplication::ScreenWindowDestroyed(UltraCanvasiOSWindow* window) {
        // The rest of a press made in it is nobody's.
        if (gestureWindow == window) gestureWindow = nullptr;
        if (pointerWindow == window) pointerWindow = nullptr;
        screenWindows.Remove(window);
    }

    void UltraCanvasiOSApplication::ScreenWindowRaised(UltraCanvasiOSWindow* window) {
        screenWindows.Raise(window);
    }

    void UltraCanvasiOSApplication::ScreenWindowHidden(UltraCanvasiOSWindow* window) {
        (void)window;   // it stays where it is in the stack; the top visible one may be another now
        screenWindows.Refresh();
    }

    bool UltraCanvasiOSApplication::HasScreen(const UltraCanvasiOSWindow* window) const {
        return screenWindows.HasScreen(window);
    }

    bool UltraCanvasiOSApplication::AnyWindowOnScreen() const {
        return screenWindows.TopVisible() != nullptr;
    }

    void UltraCanvasiOSApplication::OnScreenChanged(UltraCanvasiOSWindow* top) {
        // What it drew while another window covered it never reached the
        // layer: the whole of it goes there again.
        top->AddDirtyRectangle(Rect2Di(0, 0, top->GetConfig().width, top->GetConfig().height));
        top->RequestWindowComposition();
        // And it is the focused window: keys go to its focused element, and
        // that element's caret shows again. Not while the application is
        // inactive: becoming active focuses the window that has the screen
        // then (HandleDidBecomeActive).
        if ([UIApplication sharedApplication].applicationState == UIApplicationStateActive) {
            PushWindowEventTo(top, UCEventType::WindowFocus);
        }
        // The keyboard's copy of the text is the other window's.
        textContextDirty = true;
    }

    void UltraCanvasiOSApplication::HandleViewResized(int widthPoints, int heightPoints) {
        screenWindows.ForEach([widthPoints, heightPoints](UltraCanvasiOSWindow* win) {
            win->HandleViewResized(widthPoints, heightPoints);
        });
        windowResized = true;
    }

    // ===== INITIALIZATION =====

    bool UltraCanvasiOSApplication::InitializeNative() {
        if (!GetiOSRootView()) {
            debugOutput << "UltraCanvas iOS: no root view - the process must start "
                           "through the backend's main (OS/iOS/UltraCanvasiOSMain.mm), "
                           "which calls the application's ultracanvas_app_main after "
                           "launch" << std::endl;
            return false;
        }
        InitializeWakeUp();
        // A widget claiming or releasing the caret is the framework's signal
        // that text editing started or stopped: the software keyboard
        // follows it.
        UltraCanvasCaret::GetInstance().onTextEditingChanged =
                [this](bool active) { OnTextEditingChanged(active); };
        // What Run() checks, as every other backend sets it here.
        initialized = true;
        running = false;
        return true;
    }

    void UltraCanvasiOSApplication::ShutdownNative() {
        UltraCanvasCaret::GetInstance().onTextEditingChanged = nullptr;
        SetiOSKeyboardWanted(false);
        ShutdownWakeUp();
        running = false;
    }

    // ===== MAIN LOOP =====

    void UltraCanvasiOSApplication::CollectAndProcessNativeEvents() {
        // Text editing stopped last turn and nothing claimed the caret since:
        // lower the keyboard now. Not while the focused element still is an
        // editable text: a field hides its caret while text is selected in
        // it (a text area, while the caret is scrolled out of sight), and
        // without the keyboard the view is no editor, so Apple's edit menu
        // could not open on the selection. It goes when the focus does.
        if (pendingKeyboardHide && !FocusedTextIsEditable()) {
            pendingKeyboardHide = false;
            SetiOSKeyboardWanted(false);
        }
        @autoreleasepool {
            // One turn of the main run loop: UIKit's touch, lifecycle and
            // layout sources fire inside it and queue UCEvents through the
            // view (OS/iOS/UltraCanvasiOSMain.mm). It returns after the first
            // source handled, at the next timer's time, or when
            // WakeUpEventLoop signals from another thread.
            auto timeout = GetTimeUntilNextTimer();
            CFTimeInterval waitSeconds;
            if (timeout == std::chrono::milliseconds::max()) {
                waitSeconds = 1e10;   // CFRunLoop treats this as indefinite
            } else {
                waitSeconds = timeout.count() / 1000.0;
                if (waitSeconds < 0) waitSeconds = 0;
            }
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, waitSeconds, true);
            // And whatever else is already waiting, without blocking again -
            // a bounded number of sources, so one that keeps firing cannot
            // hold the loop away from rendering.
            for (int i = 0; i < 64; ++i) {
                if (CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, true) !=
                    kCFRunLoopRunHandledSource) break;
            }
        }
    }

    // The tail of every main-loop iteration, after the windows rendered: the
    // layer contents they set land on screen only when the CoreAnimation
    // transaction commits, and the run-loop observer that would commit it
    // need not fire in a turn that returned after one source (the macOS
    // backend's RunInEventLoop, for the same reason).
    void UltraCanvasiOSApplication::RunInEventLoop() {
        // The turn's input has been processed: the focused element's text is
        // what the keyboard should now see (a tap moved the caret, a field
        // refused a character, focus moved to another field).
        if (textContextDirty) {
            textContextDirty = false;
            RefreshiOSTextContext();
        }
        if (windowResized) {
            windowResized = false;
            MoveiOSEditMenu();   // the frame laid out for the new size is drawn
        }
        if (editMenuWanted &&
            (PresentiOSEditMenu() || std::chrono::steady_clock::now() > editMenuDeadline)) {
            editMenuWanted = false;
        }
        @autoreleasepool {
            [CATransaction flush];
        }
    }

    // ===== WAKEUP =====

    static void WakeUpSourceCallback(void* /*info*/) {
        // Nothing to do: the source exists to end CFRunLoopRunInMode.
    }

    void UltraCanvasiOSApplication::InitializeWakeUp() {
        if (wakeupSource) return;
        CFRunLoopSourceContext ctx = {};
        ctx.perform = WakeUpSourceCallback;
        CFRunLoopSourceRef source = CFRunLoopSourceCreate(kCFAllocatorDefault, 0, &ctx);
        if (source) {
            CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
            wakeupSource = source;
        } else {
            debugOutput << "UltraCanvas iOS: failed to create the wakeup run-loop source"
                        << std::endl;
        }
    }

    void UltraCanvasiOSApplication::ShutdownWakeUp() {
        if (wakeupSource) {
            auto source = static_cast<CFRunLoopSourceRef>(wakeupSource);
            CFRunLoopRemoveSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
            CFRelease(source);
            wakeupSource = nullptr;
        }
    }

    void UltraCanvasiOSApplication::WakeUpEventLoop() {
        if (wakeupSource) {
            CFRunLoopSourceSignal(static_cast<CFRunLoopSourceRef>(wakeupSource));
            CFRunLoopWakeUp(CFRunLoopGetMain());
        }
    }

    // ===== MOUSE CAPTURE / CURSORS =====
    // A touch is implicitly grabbed for its whole gesture, and there is no
    // pointer cursor: all four are accepted no-ops.

    void UltraCanvasiOSApplication::CaptureMouseNative() {}
    void UltraCanvasiOSApplication::ReleaseMouseNative() {}

    bool UltraCanvasiOSApplication::SelectMouseCursorNative(UltraCanvasWindowBase*, UCMouseCursor cur) {
        SetiOSPointerCursor(static_cast<int>(cur));
        return true;
    }

    bool UltraCanvasiOSApplication::SelectMouseCursorNative(UltraCanvasWindowBase*, UCMouseCursor,
                                                            const char*, int, int) {
        // An image cursor iPadOS cannot show: the system pointer.
        SetiOSPointerCursor(static_cast<int>(UCMouseCursor::Default));
        return true;
    }

    // ===== LIFECYCLE =====

    void UltraCanvasiOSApplication::PushWindowEvent(UCEventType type) {
        PushWindowEventTo(GetPrimaryWindow(), type);
    }

    void UltraCanvasiOSApplication::PushWindowEventTo(UltraCanvasiOSWindow* win, UCEventType type) {
        if (!win) return;
        UCEvent event;
        event.type = type;
        event.targetWindow = win->GetWindowWeakPtr();
        event.nativeWindowHandle = win->GetNativeHandle();
        PushEvent(event);
    }

    void UltraCanvasiOSApplication::HandleDidEnterBackground() {
        // Every window, not only the one on screen: a covered one would go
        // on drawing, and iOS ends an app that does in the background.
        screenWindows.ForEach([](UltraCanvasiOSWindow* win) { win->HandleEnteredBackground(); });
        // A gesture the system took over can end without its last touch.
        multiTouchGesture = false;
        touchesDown = 0;
        gestureWindow = nullptr;
        pointerWindow = nullptr;
        pointerButton = UCMouseButton::NoneButton;
    }

    void UltraCanvasiOSApplication::HandleWillEnterForeground() {
        // Bottom first: each window that was hidden on the way out is shown
        // again, which puts it on top - so they keep their order.
        screenWindows.ForEach([](UltraCanvasiOSWindow* win) { win->HandleEnteredForeground(); });
    }

    void UltraCanvasiOSApplication::HandleDidBecomeActive() {
        PushWindowEvent(UCEventType::WindowFocus);
    }

    void UltraCanvasiOSApplication::HandleWillResignActive() {
        PushWindowEvent(UCEventType::WindowBlur);
    }

    // ===== TOUCH =====

    void UltraCanvasiOSApplication::PushPointerEvent(UltraCanvasiOSWindow* win, UCEventType type,
                                                     int x, int y, float pressure,
                                                     int fingerId, int fingersDown) {
        UCEvent event;
        event.type = type;
        event.targetWindow = win->GetWindowWeakPtr();
        event.nativeWindowHandle = win->GetNativeHandle();
        // Points are the framework's logical units: no conversion.
        event.pointerWindow = Point2Di{x, y};
        event.pointer = event.pointerWindow;
        event.pointerGlobal = event.pointerWindow;   // one full-screen surface
        event.pressure = pressure;
        event.pointerId = fingerId;
        event.touchPointCount = fingersDown;
        if (type == UCEventType::MouseDown || type == UCEventType::MouseUp ||
            type == UCEventType::MouseMove || type == UCEventType::MouseDoubleClick) {
            event.button = UCMouseButton::Left;
            // A finger's: its drag over a scroll view scrolls it (the core's
            // HandleTouchScroll). The pointer's (PushMouseEvent) are a mouse's.
            event.fromTouch = true;
        }
        PushEvent(event);
    }

    void UltraCanvasiOSApplication::HandleTouch(int phase, int fingerId, float x, float y,
                                                float pressure, int fingersDown, double timestamp) {
        textContextDirty = true;   // a tap can move the caret
        // A gesture begins with the first finger down, in the window that
        // has the screen then, and stays in it until the last finger lifts.
        if (phase == 0 && (touchesDown == 0 || fingersDown <= 1)) gestureWindow = GetPrimaryWindow();
        UltraCanvasiOSWindow* win = gestureWindow;
        touchesDown = fingersDown;
        if (!win) {
            // No window, or the gesture's own closed under the fingers: the
            // rest of it is nobody's.
            if ((phase == 2 || phase == 3) && fingersDown == 0) multiTouchGesture = false;
            return;
        }
        const int px = static_cast<int>(std::lround(x));
        const int py = static_cast<int>(std::lround(y));

        // ---- Every finger, as touch events ----
        const UCEventType touchType = phase == 0 ? UCEventType::TouchStart
                                    : phase == 1 ? UCEventType::TouchMove
                                                 : UCEventType::TouchEnd;
        PushPointerEvent(win, touchType, px, py, pressure, fingerId, fingersDown);

        // ---- The primary finger, as mouse events ----
        // Every existing widget is written against the mouse, so a one-finger
        // gesture drives the mouse path unchanged. When a second finger
        // joins, the gesture belongs to whoever handles touch: one MouseUp
        // ends the mouse interaction and synthesis stays off until every
        // finger has lifted (the Android backend's rule).
        if (phase == 0 && fingersDown >= 2) {
            if (!multiTouchGesture) {
                multiTouchGesture = true;
                PushPointerEvent(win, UCEventType::MouseUp, px, py, pressure, fingerId, fingersDown);
            }
            return;
        }
        if (multiTouchGesture) {
            if ((phase == 2 || phase == 3) && fingersDown == 0) multiTouchGesture = false;
            return;
        }

        switch (phase) {
            case 0: {
                // Double-tap synthesis, the Linux and Android rules.
                const bool doubleTap = lastTapTime > 0 &&
                        timestamp - lastTapTime <= doubleClickTime &&
                        std::abs(px - lastTapX) <= doubleClickDistance &&
                        std::abs(py - lastTapY) <= doubleClickDistance;
                if (doubleTap) {
                    lastTapTime = 0;   // no triple-click chaining
                    PushPointerEvent(win, UCEventType::MouseDoubleClick, px, py, pressure,
                                     fingerId, fingersDown);
                } else {
                    lastTapTime = timestamp;
                    lastTapX = px;
                    lastTapY = py;
                    PushPointerEvent(win, UCEventType::MouseDown, px, py, pressure,
                                     fingerId, fingersDown);
                }
                break;
            }
            case 1:
                PushPointerEvent(win, UCEventType::MouseMove, px, py, pressure, fingerId, fingersDown);
                break;
            default:
                PushPointerEvent(win, UCEventType::MouseUp, px, py, pressure, fingerId, fingersDown);
                break;
        }
    }

    // ===== A POINTER: AN iPAD'S TRACKPAD OR MOUSE =====

    void UltraCanvasiOSApplication::PushMouseEvent(UltraCanvasiOSWindow* win, UCEventType type,
                                                   int x, int y, UCMouseButton button,
                                                   int wheelDelta, bool shift, bool ctrl,
                                                   bool alt, bool meta) {
        UCEvent event;
        event.type = type;
        event.targetWindow = win->GetWindowWeakPtr();
        event.nativeWindowHandle = win->GetNativeHandle();
        event.pointerWindow = Point2Di{x, y};
        event.pointer = event.pointerWindow;
        event.pointerGlobal = event.pointerWindow;
        event.button = button;
        event.wheelDelta = wheelDelta;
        event.shift = shift;
        event.ctrl = ctrl;
        event.alt = alt;
        event.meta = meta;
        PushEvent(event);
    }

    void UltraCanvasiOSApplication::HandlePointerButton(int phase, float x, float y, int buttons,
                                                        int clicks, bool shift, bool ctrl,
                                                        bool alt, bool meta) {
        textContextDirty = true;   // a click can move the caret
        // A press belongs to the window that has the screen when it is made;
        // its drag and its release go there too.
        if (phase == 0) pointerWindow = GetPrimaryWindow();
        UltraCanvasiOSWindow* win = pointerWindow;
        if (!win) {
            // No window, or the press's own closed under it.
            if (phase >= 2) pointerButton = UCMouseButton::NoneButton;
            return;
        }
        pointerX = static_cast<int>(std::lround(x));
        pointerY = static_cast<int>(std::lround(y));
        switch (phase) {
            case 0: {
                pointerButton = (buttons & 2) ? UCMouseButton::Right
                              : (buttons & 4) ? UCMouseButton::Middle
                                              : UCMouseButton::Left;
                // iPadOS counts the clicks itself (tapCount): the second
                // press of a double click is the double click, as the touch
                // path and the desktop backends deliver it.
                const UCEventType type = (clicks == 2 && pointerButton == UCMouseButton::Left)
                                       ? UCEventType::MouseDoubleClick : UCEventType::MouseDown;
                PushMouseEvent(win, type, pointerX, pointerY, pointerButton, 0, shift, ctrl, alt, meta);
                break;
            }
            case 1:
                PushMouseEvent(win, UCEventType::MouseMove, pointerX, pointerY, pointerButton, 0,
                               shift, ctrl, alt, meta);
                break;
            default:
                PushMouseEvent(win, UCEventType::MouseUp, pointerX, pointerY, pointerButton, 0,
                               shift, ctrl, alt, meta);
                pointerButton = UCMouseButton::NoneButton;
                pointerWindow = nullptr;
                break;
        }
    }

    void UltraCanvasiOSApplication::HandlePointerHover(float x, float y, bool inside) {
        auto* win = GetPrimaryWindow();
        // A press in progress moves through HandlePointerButton.
        if (!win || pointerButton != UCMouseButton::NoneButton) return;
        if (!inside) {
            PushMouseEvent(win, UCEventType::MouseLeave, pointerX, pointerY,
                           UCMouseButton::NoneButton, 0, false, false, false, false);
            return;
        }
        pointerX = static_cast<int>(std::lround(x));
        pointerY = static_cast<int>(std::lround(y));
        PushMouseEvent(win, UCEventType::MouseMove, pointerX, pointerY,
                       UCMouseButton::NoneButton, 0, false, false, false, false);
    }

    void UltraCanvasiOSApplication::HandlePointerScroll(float x, float y, float dx, float dy,
                                                        bool ended) {
        auto* win = GetPrimaryWindow();
        if (!win) return;
        pointerX = static_cast<int>(std::lround(x));
        pointerY = static_cast<int>(std::lround(y));
        // The core's sense (the desktop backends'): a notch away from the
        // user is +1 on the wheel, a tilt to the right +1 sideways. Content
        // that moved down (dy > 0) reveals what is above: away from the
        // user. Content that moved left reveals what is to the right.
        // A notch is so many points of travel; what is left over waits for
        // the next call.
        constexpr float kPointsPerNotch = 10.0f;
        scrollRestY += dy;
        scrollRestX -= dx;
        auto deliver = [&](float& rest, UCEventType type) {
            const int notches = static_cast<int>(rest / kPointsPerNotch);
            if (notches == 0) return;
            rest -= static_cast<float>(notches) * kPointsPerNotch;
            scrollNotched = true;
            PushMouseEvent(win, type, pointerX, pointerY, UCMouseButton::NoneButton, notches,
                           false, false, false, false);
        };
        deliver(scrollRestY, UCEventType::MouseWheel);
        deliver(scrollRestX, UCEventType::MouseWheelHorizontal);
        if (!ended) return;
        // A gesture too small for a whole notch - one slow tick of a wheel -
        // still scrolls once, in its direction (the macOS backend's rule).
        if (!scrollNotched) {
            if (scrollRestY != 0.0f) {
                PushMouseEvent(win, UCEventType::MouseWheel, pointerX, pointerY,
                               UCMouseButton::NoneButton, scrollRestY > 0 ? 1 : -1,
                               false, false, false, false);
            } else if (scrollRestX != 0.0f) {
                PushMouseEvent(win, UCEventType::MouseWheelHorizontal, pointerX, pointerY,
                               UCMouseButton::NoneButton, scrollRestX > 0 ? 1 : -1,
                               false, false, false, false);
            }
        }
        scrollRestX = 0.0f;
        scrollRestY = 0.0f;
        scrollNotched = false;
    }

    // ===== KEYBOARD =====

    void UltraCanvasiOSApplication::OnTextEditingChanged(bool active) {
        textContextDirty = true;
        if (active) {
            pendingKeyboardHide = false;
            SetiOSKeyboardWanted(true);
        } else {
            pendingKeyboardHide = true;
        }
    }

    void UltraCanvasiOSApplication::HandleKey(bool down, UCKeys key, int nativeKeyCode, bool shift,
                                              bool ctrl, bool alt, bool meta,
                                              const std::string& text) {
        textContextDirty = true;
        auto* win = GetPrimaryWindow();
        if (!win) return;
        UCEvent event;
        event.type = down ? UCEventType::KeyDown : UCEventType::KeyUp;
        event.targetWindow = win->GetWindowWeakPtr();
        event.nativeWindowHandle = win->GetNativeHandle();
        event.nativeKeyCode = nativeKeyCode;
        event.virtualKey = key;
        event.shift = shift;
        event.ctrl = ctrl;
        event.alt = alt;
        event.meta = meta;
        // Text only on the press, and not for a shortcut (Ctrl or Command
        // held): as the desktop backends deliver it.
        if (down && !ctrl && !meta && !text.empty()) {
            event.text = text;
            if (text.size() == 1 && static_cast<unsigned char>(text[0]) < 0x80) {
                event.character = text[0];
            }
        }
        PushEvent(event);
    }

    void UltraCanvasiOSApplication::HandleInsertText(const std::string& utf8) {
        textContextDirty = true;
        // insertText: replaces whatever was being composed: the pre-edit
        // ends before the text arrives, so it never shows next to the same
        // text typed for real.
        EndShownComposition();
        imeComposing.clear();
        if (utf8.empty()) return;
        if (utf8 == "\n" || utf8 == "\r") {
            HandleKey(true, UCKeys::Return, 0, false, false, false, false, "");
            HandleKey(false, UCKeys::Return, 0, false, false, false, false, "");
            return;
        }
        PushCommittedText(utf8);
    }

    void UltraCanvasiOSApplication::PushCommittedText(const std::string& utf8) {
        auto* win = GetPrimaryWindow();
        if (!win || utf8.empty()) return;
        // What the keyboard settled on belongs to no single key, so
        // virtualKey stays Unknown and only `text` means anything - the shape
        // the Linux backend delivers for its input method, which every text
        // widget already handles.
        UCEvent event;
        event.type = UCEventType::KeyDown;
        event.targetWindow = win->GetWindowWeakPtr();
        event.nativeWindowHandle = win->GetNativeHandle();
        event.text = utf8;
        if (utf8.size() == 1 && static_cast<unsigned char>(utf8[0]) < 0x80) {
            event.character = utf8[0];
        }
        PushEvent(event);
    }

    // ===== COMPOSITION =====

    bool UltraCanvasiOSApplication::FocusedDrawsComposition() {
        UltraCanvasUIElement* focused = GetFocusedElement();
        return focused && focused->DrawsTextComposition();
    }

    void UltraCanvasiOSApplication::PushComposition(const std::string& utf8, int caretBytes) {
        auto* win = GetPrimaryWindow();
        if (!win) return;
        UCEvent event;
        event.type = UCEventType::TextComposition;
        event.targetWindow = win->GetWindowWeakPtr();
        event.nativeWindowHandle = win->GetNativeHandle();
        event.text = utf8;
        event.compositionCursor = std::clamp(caretBytes, 0, static_cast<int>(utf8.size()));
        PushEvent(event);
        imeCompositionShown = !utf8.empty();
    }

    void UltraCanvasiOSApplication::EndShownComposition() {
        if (imeCompositionShown) PushComposition(std::string(), 0);
    }

    void UltraCanvasiOSApplication::HandleSetMarkedText(const std::string& utf8, int caretBytes) {
        imeComposing = utf8;
        if (!utf8.empty() && FocusedDrawsComposition()) {
            PushComposition(utf8, caretBytes);
        } else {
            EndShownComposition();
        }
    }

    void UltraCanvasiOSApplication::HandleUnmarkText() {
        textContextDirty = true;
        const std::string text = imeComposing;
        EndShownComposition();
        imeComposing.clear();
        PushCommittedText(text);
    }

    Rect2Df UltraCanvasiOSApplication::CaretRectInWindow() {
        UltraCanvasUIElement* focused = GetFocusedElement();
        if (!focused) return Rect2Df(0, 0, 0, 0);
        if (IAccessibleText* text = focused->GetAccessibleTextInterface()) {
            const Rect2Df caret = text->GetCharacterBounds(text->GetCaretOffset());
            if (caret.height > 0.0f) return caret;
        }
        return focused->GetBoundsInWindow();
    }

    bool UltraCanvasiOSApplication::TextBeforeCaret(int maxChars, std::string& out, bool& truncated) {
        out.clear();
        truncated = false;
        UltraCanvasUIElement* focused = GetFocusedElement();
        if (!focused || focused->IsAccessiblePassword()) return false;
        // The caret's paragraph up to the caret, UTF-8: what a correction or
        // a capital looks at.
        std::string before;
        if (IAccessibleText* text = focused->GetAccessibleTextInterface()) {
            // Code points throughout (IAccessibleText's unit).
            const int caret = text->GetCaretOffset();
            if (caret <= 0) return true;   // at the start of the text
            // The paragraph of the character before the caret (the caret's
            // own offset is clamped to the last character at the end of the
            // text).
            int start = 0, end = 0;
            const std::string paragraph =
                    text->GetTextAtOffset(caret - 1, AccessibleTextBoundary::Paragraph, start, end);
            if (caret - start <= 0 || paragraph.empty()) return true;
            before = paragraph.substr(0, utf8_bytes_for_chars(paragraph, caret - start));
        } else {
            return false;
        }
        // Right after a line feed the caret starts a new paragraph, whose
        // text so far is nothing.
        const size_t newline = before.find_last_of('\n');
        if (newline != std::string::npos) before.erase(0, newline + 1);
        // Its last `maxChars` code points.
        const int count = utf8_length(before);
        if (count > maxChars) {
            before.erase(0, utf8_bytes_for_chars(before, count - maxChars));
            truncated = true;
        }
        out = std::move(before);
        return true;
    }

    iOSTextKind UltraCanvasiOSApplication::FocusedTextKind() {
        UltraCanvasUIElement* focused = GetFocusedElement();
        if (!focused) return iOSTextKind::Text;
        if (focused->IsAccessiblePassword()) return iOSTextKind::Password;
        if (auto* input = dynamic_cast<UltraCanvasTextInput*>(focused)) {
            switch (input->GetInputType()) {
                case TextInputType::Password: return iOSTextKind::Password;
                case TextInputType::Email:    return iOSTextKind::Email;
                case TextInputType::URL:      return iOSTextKind::Url;
                case TextInputType::Integer:
                case TextInputType::Number:   return iOSTextKind::Number;
                case TextInputType::Decimal:
                case TextInputType::Currency: return iOSTextKind::Decimal;
                case TextInputType::Phone:    return iOSTextKind::Phone;
                case TextInputType::Search:   return iOSTextKind::Search;
                default:                      break;
            }
        }
        return iOSTextKind::Text;
    }

    // ===== THE EDIT MENU =====

    bool UltraCanvasiOSApplication::ShowEditMenuNative(UltraCanvasUIElement& element,
                                                       const Point2Di& /*positionInWindow*/) {
        if (!GetEditCommands(element).paste || !GetiOSRootView()) return false;
        // The field may have been given the focus by this very press; the
        // view becomes the keyboard's editor when its caret is next drawn.
        editMenuWanted = true;
        editMenuDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
        return true;
    }

    bool UltraCanvasiOSApplication::FocusedTextIsEditable() {
        UltraCanvasUIElement* focused = GetFocusedElement();
        return focused && GetEditCommands(*focused).paste;
    }

    bool UltraCanvasiOSApplication::CanRunEditCommand(UCKeys key) {
        UltraCanvasUIElement* focused = GetFocusedElement();
        if (!focused) return false;
        const EditCommands commands = GetEditCommands(*focused);
        switch (key) {
            case UCKeys::X: return commands.cut;
            case UCKeys::C: return commands.copy;
            case UCKeys::V: {
                if (!commands.paste) return false;
                // Neither question reads the content, so iOS asks the user
                // nothing. A picture is for the elements that take one, not
                // for a line of text.
                UIPasteboard* board = [UIPasteboard generalPasteboard];
                return board.hasStrings ||
                       (board.hasImages && !dynamic_cast<UltraCanvasTextInput*>(focused));
            }
            case UCKeys::A: {
                if (!commands.selectAll) return false;
                IAccessibleText* text = focused->GetAccessibleTextInterface();
                int start = 0, end = 0;
                const bool allSelected = text && text->GetSelection(start, end) && start == 0 &&
                                         end >= text->GetCharacterCount();
                return !allSelected;
            }
            default: return false;
        }
    }

    void UltraCanvasiOSApplication::RunEditCommand(UCKeys key) {
        UltraCanvasUIElement* focused = GetFocusedElement();
        if (!focused) return;
        textContextDirty = true;
        SendEditCommand(*focused, key);
        // As in Apple's own fields: with everything selected, the menu comes
        // back with Cut and Copy.
        if (key == UCKeys::A) ShowEditMenuNative(*focused, Point2Di(0, 0));
    }

    Rect2Df UltraCanvasiOSApplication::EditMenuTargetInWindow() {
        UltraCanvasUIElement* focused = GetFocusedElement();
        if (!focused) return Rect2Df(0, 0, 0, 0);
        const Rect2Df box = focused->GetBoundsInWindow();
        Rect2Df target = CaretRectInWindow();
        IAccessibleText* text = focused->GetAccessibleTextInterface();
        int start = 0, end = 0;
        if (text && text->GetSelection(start, end) && start != end) {
            const Rect2Df first = text->GetCharacterBounds(start);
            const Rect2Df last = text->GetCharacterBounds(end);
            if (first.height > 0.0f && last.height > 0.0f) {
                // On one line from its start to its end, else whole lines.
                target = first.y == last.y
                        ? Rect2Df(std::min(first.x, last.x), first.y, std::abs(last.x - first.x), first.height)
                        : Rect2Df(box.x, first.y, box.width, last.y + last.height - first.y);
            }
        }
        // The part of it that shows: a long text is scrolled in its field.
        const float left = std::clamp(target.x, box.x, box.x + box.width);
        const float top = std::clamp(target.y, box.y, box.y + box.height);
        const float right = std::clamp(target.x + target.width, left, box.x + box.width);
        const float bottom = std::clamp(target.y + target.height, top, box.y + box.height);
        return Rect2Df(left, top, right - left, bottom - top);
    }

    void UltraCanvasiOSApplication::HandleDeleteBackward() {
        textContextDirty = true;
        // The framework has no "delete one character" event; text widgets
        // implement Backspace, so the deletion is a press of it.
        HandleKey(true, UCKeys::Backspace, 0, false, false, false, false, "");
        HandleKey(false, UCKeys::Backspace, 0, false, false, false, false, "");
    }

    // ===== HOST APPEARANCE =====
    //   dark          UITraitCollection userInterfaceStyle
    //   high contrast accessibilityContrast, or Darken Colors
    //   motion        Reduce Motion
    //   accent        the app's tint colour (iOS has no system-wide accent)
    //   text scale    Dynamic Type: the body font's size over its 17 pt default
    //   fonts         the bundled families (DetectSystemFontStyleNative)

    HostAppearance UltraCanvasiOSApplication::DetectHostAppearanceNative() {
        HostAppearance host = DefaultHostAppearance();
        host.source = "ios-uikit";
        @autoreleasepool {
            UIView* view = (__bridge UIView*)GetiOSRootView();
            UITraitCollection* traits = view ? view.traitCollection
                                             : [UITraitCollection currentTraitCollection];
            host.dark = traits.userInterfaceStyle == UIUserInterfaceStyleDark;
            host.highContrast = traits.accessibilityContrast == UIAccessibilityContrastHigh ||
                                UIAccessibilityDarkerSystemColorsEnabled();
            host.reduceMotion = UIAccessibilityIsReduceMotionEnabled();
            UIColor* tint = view.tintColor;
            CGFloat r = 0, g = 0, b = 0, a = 0;
            if (tint && [tint getRed:&r green:&g blue:&b alpha:&a]) {
                host.accent = Color(static_cast<uint8_t>(std::clamp(r, 0.0, 1.0) * 255.0 + 0.5),
                                    static_cast<uint8_t>(std::clamp(g, 0.0, 1.0) * 255.0 + 0.5),
                                    static_cast<uint8_t>(std::clamp(b, 0.0, 1.0) * 255.0 + 0.5), 255);
            }
            UIFont* body = [UIFont preferredFontForTextStyle:UIFontTextStyleBody
                                 compatibleWithTraitCollection:traits];
            if (body && body.pointSize > 0) host.textScale = body.pointSize / 17.0;
        }
        const FontStyle ui = DetectSystemFontStyleNative();
        const FontStyle mono = DetectMonospacedFontStyleNative();
        if (!ui.fontFamily.empty() && ui.fontSize > 0) host.uiFont = ui;
        if (!mono.fontFamily.empty() && mono.fontSize > 0) host.monoFont = mono;
        return host;
    }

    void UltraCanvasiOSApplication::HandleTraitsChanged() {
        ScheduleHostAppearanceRefresh();
    }

    // ===== FONTS =====
    // Pango is fontconfig and FreeType on iOS, as on Android: the bundled
    // fonts (the app bundle's share/media/fonts) are registered as
    // application fonts. iOS's own system fonts are reached through CoreText
    // only, which is a later decision (iOSPortInvestigation.md 3.6).

    FontStyle UltraCanvasiOSApplication::DetectSystemFontStyleNative() {
        FontStyle result;
        result.fontFamily = "Ubuntu";
        result.fontSize = 12.0;
        return result;
    }

    FontStyle UltraCanvasiOSApplication::DetectMonospacedFontStyleNative() {
        FontStyle result;
        result.fontFamily = "Ubuntu Mono";
        result.fontSize = 12.0;
        return result;
    }

    // The bundled fonts for Pango - the one registration an application's
    // start (LoadBundledFontsNative) and a tool without one
    // (RegisterBundledFontsWithoutApplication) both make.
    int RegisterPlatformBundledFonts(int systemFontsWaitMs) {
        (void)systemFontsWaitMs;   // no system font scan on iOS
        FcConfig* cfg = FcConfigGetCurrent();
        if (!cfg) {
            debugOutput << "UltraCanvas iOS: FcConfigGetCurrent() returned null; "
                           "bundled fonts not registered" << std::endl;
            return 0;
        }
        int registered = 0;
        const std::string dir = GetBundledFontsDir();
        for (size_t i = 0; i < kEmbeddedAllFontsCount; ++i) {
            const std::string path = dir + kEmbeddedAllFonts[i];
            std::error_code ec;
            if (!std::filesystem::exists(PathFromUtf8(path), ec)) {
                debugOutput << "UltraCanvas: bundled font missing: " << path << std::endl;
                continue;
            }
            if (!FcConfigAppFontAddFile(cfg, reinterpret_cast<const FcChar8*>(path.c_str()))) {
                debugOutput << "UltraCanvas: FcConfigAppFontAddFile failed for " << path << std::endl;
            } else {
                ++registered;
            }
        }
        ApplyEmojiSettings();
        FcConfigBuildFonts(cfg);

        PangoFontMap* fcFm = pango_cairo_font_map_new_for_font_type(CAIRO_FONT_TYPE_FT);
        if (fcFm) {
            pango_cairo_font_map_set_default(PANGO_CAIRO_FONT_MAP(fcFm));
            g_object_unref(fcFm);
        } else {
            debugOutput << "UltraCanvas: pango_cairo_font_map_new_for_font_type(FT) "
                           "returned null" << std::endl;
            pango_cairo_font_map_set_default(nullptr);
        }
        return registered;
    }

    void UltraCanvasiOSApplication::LoadBundledFontsNative() {
        RegisterPlatformBundledFonts(0);
    }

    bool UltraCanvasiOSApplication::RegisterFontFileNative(const std::string& fontFilePath) {
        // An application font: this process's FcConfig only.
        FcConfig* cfg = FcConfigGetCurrent();
        if (!cfg) return false;
        return FcConfigAppFontAddFile(cfg, reinterpret_cast<const FcChar8*>(fontFilePath.c_str())) != 0;
    }

    // ===== OpenURL's iOS half (core/UltraCanvasUtils.cpp) =====

    void OpenURLiOS(const std::string& url) {
        @autoreleasepool {
            NSString* text = [NSString stringWithUTF8String:url.c_str()];
            NSURL* target = text ? [NSURL URLWithString:text] : nil;
            if (!target) {
                debugOutput << "UltraCanvas iOS: OpenURL: not a URL: " << url << std::endl;
                return;
            }
            [[UIApplication sharedApplication] openURL:target options:@{} completionHandler:nil];
        }
    }

    // ===== OpenAppSettings' iOS half (core/UltraCanvasUtils.cpp) =====

    bool OpenAppSettingsiOS() {
        @autoreleasepool {
            NSURL* page = [NSURL URLWithString:UIApplicationOpenSettingsURLString];
            if (!page) return false;
            [[UIApplication sharedApplication] openURL:page options:@{} completionHandler:nil];
            return true;
        }
    }

} // namespace UltraCanvas
