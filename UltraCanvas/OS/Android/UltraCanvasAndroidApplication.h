// OS/Android/UltraCanvasAndroidApplication.h
// Android platform implementation for UltraCanvas Framework.
// Runs inside android_native_app_glue's android_main thread: the framework's
// blocking Run() loop is hosted there and CollectAndProcessNativeEvents pumps
// the glue's ALooper (activity commands + input queue).
// Version: 1.2.0 - WindowDecoratedBy: a title bar of desktop mode belongs to its window
// Version: 1.3.0 - DetectHostAppearanceNative
// Version: 1.2.2 - a tap on the field that has the caret asks for the soft keyboard again (tapToCheck)
// Version: 1.2.1 - fingerDown: a pending keyboard hide waits until the finger lifts
// Version: 1.2.0 - the soft keyboard's height (SetKeyboardHeightFromJava): the phone's windows are
//                 laid out above it
// Version: 1.1.0 - the phone's windows are a stack (UltraCanvasScreenWindowStack): the top one has the
//                 screen, the finger and the keys
// Version: 1.0.1 - firstTapLogged
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#pragma once

#ifndef ULTRACANVAS_ANDROID_APPLICATION_H
#define ULTRACANVAS_ANDROID_APPLICATION_H

// ===== CORE INCLUDES =====
#include "../../include/UltraCanvasWindow.h"
#include "../../include/UltraCanvasEvent.h"
#include "../../include/UltraCanvasCommonTypes.h"
#include "../../include/UltraCanvasScreenWindowStack.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

// NDK types are kept out of this header where an opaque forward declaration
// suffices, so including UltraCanvasApplication.h stays cheap.
struct android_app;            // android_native_app_glue
struct AInputEvent;            // <android/input.h>
struct ANativeWindow;          // <android/native_window.h>

namespace UltraCanvas {

    class UltraCanvasAndroidWindow;

    // ===== ANDROID APPLICATION CLASS =====
    class UltraCanvasAndroidApplication : public UltraCanvasApplicationBase {
    private:
        static UltraCanvasAndroidApplication* instance;

        // The android_native_app_glue state. Stored by the android_main glue
        // (SetAndroidApp) BEFORE the application object is constructed; the
        // pointer is owned by the glue and stays valid for the activity's
        // whole native lifetime.
        static android_app* androidApp;

        // Tap → double-click synthesis (same approach as the Linux backend's
        // MouseClickInfo, keyed on event time + distance).
        int64_t lastTapTimeNs = 0;
        int lastTapX = 0;
        int lastTapY = 0;
        int64_t doubleClickTimeMs = 300;
        int doubleClickDistance = 30;   // physical px; generous for fingers
        // The first tap is logged once (tag UltraCanvas) with the element it
        // landed on, so a test injecting a tap can tell what it hit.
        bool firstTapLogged = false;

    public:
        UltraCanvasAndroidApplication();
        ~UltraCanvasAndroidApplication() override;

        static UltraCanvasAndroidApplication* GetInstance() {
            return UltraCanvasAndroidApplication::instance;
        }

        // Called by the android_main glue before the app's main() runs.
        static void SetAndroidApp(android_app* app) { androidApp = app; }
        static android_app* GetAndroidApp() { return androidApp; }

        // The activity's current surface, or null between APP_CMD_TERM_WINDOW
        // and the next APP_CMD_INIT_WINDOW.
        ANativeWindow* GetNativeWindow() const;

        void SetDoubleClickTime(unsigned int milliseconds) { doubleClickTimeMs = milliseconds; }
        void SetDoubleClickDistance(int pixels) { doubleClickDistance = pixels; }

        // ===== THE PHONE'S WINDOWS (called by UltraCanvasAndroidWindow) =====
        // The activity has one surface, and every window that is not one of
        // the desktop's covers it whole. They are kept in a stack, bottom
        // first, and the topmost visible one has the screen: it alone
        // presents its frames, and the finger, the keys, the IME's text and
        // the back button are its. Showing a window or RaiseAndFocus() puts
        // it on top; hiding or closing it gives the screen to the window
        // beneath, which is drawn again. Before this every one of them
        // presented onto the surface while all input went to the first
        // window made - a dialog opened over the main window could be seen
        // and not pressed (the demo's About window and its OK button).
        void PhoneWindowCreated(UltraCanvasAndroidWindow* window);
        void PhoneWindowDestroyed(UltraCanvasAndroidWindow* window);
        void PhoneWindowRaised(UltraCanvasAndroidWindow* window);
        void PhoneWindowHidden(UltraCanvasAndroidWindow* window);
        // Whether this window is the one that presents onto the surface.
        bool HasPhoneScreen(const UltraCanvasAndroidWindow* window) const;

        // Desktop mode: the window a title bar belongs to, so that a modal
        // window's own title bar takes presses (UltraCanvasApplicationBase).
        UltraCanvasWindowBase* WindowDecoratedBy(UltraCanvasWindowBase* window) override;

        // Run a nested pump until `isResolved()` returns true, for a modal
        // Java dialog whose answer arrives on the Java UI thread. Returns
        // false if the activity is being destroyed instead (no answer will
        // come). See the .cpp for why only activity commands are processed.
        bool PumpWhileModal(const std::function<bool()>& isResolved);

        // ===== SOFT KEYBOARD =====
        // Driven automatically by UltraCanvasCaret::onTextEditingChanged (a
        // widget claiming the caret shows the keyboard, releasing it hides
        // the keyboard on the next event-loop turn), but also public so apps
        // can force either state. JNI InputMethodManager underneath - the
        // NDK's ANativeActivity_showSoftInput is unreliable by long-standing
        // platform bug.
        void ShowSoftKeyboard();
        void HideSoftKeyboard();

        // How much of the screen's bottom the soft keyboard covers, in
        // physical px (0 while it is down). The activity is immersive, so the
        // system does not shrink it: UltraCanvasActivity measures the
        // keyboard and reports it (Java UI thread, any time); the glue thread
        // takes it up at its next turn and lays the phone's windows out in
        // the part above it (UltraCanvasAndroidWindow::HandleKeyboardHeightChanged),
        // so a field at the bottom stays in sight while it is typed in.
        void SetKeyboardHeightFromJava(int px);
        int GetKeyboardHeightPx() const { return keyboardHeightPx; }

        // ===== IME DELIVERY (called from the Java InputConnection) =====
        // The InputConnection runs on the Java UI thread, so its calls are
        // queued in arrival order and applied on the glue thread, where the
        // focused element can be asked whether it draws compositions. One
        // queue for all of them: a composition overtaking the commit that
        // ends it would leave a stale pre-edit on screen.
        void QueueImeCommit(const std::string& utf8);
        // The text being composed and its caret (byte offset into `utf8`);
        // "" ends the composition without committing anything.
        void QueueImeComposition(const std::string& utf8, int caretBytes);
        // Keep the composition as typed text.
        void QueueImeFinishComposition();
        void QueueImeKeyEvent(bool down, int32_t keyCode, int32_t metaState,
                              int32_t codePoint);
        void QueueImeDeleteBefore(int count);

        // Text the IME committed - an autocorrected or gesture-typed word, a
        // CJK candidate - which belongs to no single key.
        void PushCommittedText(const std::string& utf8);
        // A key press routed through the Java input view. `codePoint` is
        // KeyEvent.getUnicodeChar (0 for non-printing); pass down=false for
        // the release. Shared with the native input path.
        bool PushKeyEvent(bool down, int32_t keyCode, int32_t metaState,
                          int32_t codePoint);

        // Android has no persistent pointer cursor; both are accepted no-ops.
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
        void WakeUpEventLoop() override;
        void InitializeWakeUp() override;
        void ShutdownWakeUp() override;
        HostAppearance DetectHostAppearanceNative() override;
        FontStyle DetectSystemFontStyleNative() override;
        FontStyle DetectMonospacedFontStyleNative() override;
        void LoadBundledFontsNative() override;
        bool RegisterFontFileNative(const std::string& fontFilePath) override;

    private:
        // The window the activity's surface shows and its input goes to:
        // the top of the phone's stack (in desktop mode the phone's own
        // window, or none). A window's popups render in-process on top of it.
        UltraCanvasAndroidWindow* GetPrimaryWindow();

        // Every window on the phone's surface (the stack iOS keeps too:
        // include/UltraCanvasScreenWindowStack.h).
        UltraCanvasScreenWindowStack<UltraCanvasAndroidWindow> phoneWindows;
        // The window that newly has the screen is drawn again and, while the
        // activity has the input focus, becomes the focused window.
        void OnPhoneScreenChanged(UltraCanvasAndroidWindow* top);
        // APP_CMD_GAINED_FOCUS / LOST_FOCUS.
        bool activityHasFocus = false;

        // The window a finger went down in keeps that gesture - its moves and
        // its release - though another window takes the screen meanwhile (a
        // press that opens a dialog); a gesture whose window closed is
        // dropped, so the window beneath never sees a release without a press.
        UltraCanvasAndroidWindow* gestureWindow = nullptr;
        UltraCanvasAndroidWindow* WindowForMotion(int32_t maskedAction);
        // Where keys and the IME's text go: the desktop's focused window in
        // desktop mode, else the primary window.
        UltraCanvasAndroidWindow* GetKeyboardWindow();

        // android_native_app_glue callbacks (userData carries `this`).
        static void HandleAppCmdThunk(android_app* app, int32_t cmd);
        static int32_t HandleInputEventThunk(android_app* app, AInputEvent* event);

        void HandleAppCmd(int32_t cmd);
        int32_t HandleInputEvent(AInputEvent* event);
        int32_t HandleMotionEvent(AInputEvent* event);
        int32_t HandleKeyEvent(AInputEvent* event);

        // Emit one finger's position as a touch event (stable pointer id).
        void PushTouchEvent(UltraCanvasAndroidWindow* win, AInputEvent* motionEvent,
                            size_t pointerIndex, UCEventType type);

        // Latched for the rest of the gesture as soon as a second finger
        // touches down: from then on the gesture is delivered as touch events
        // only, so a pinch cannot also drag whatever the first finger hit.
        // Cleared when the last finger lifts.
        bool multiTouchGesture = false;

        // A window event (focus, blur, a close request) for the window that
        // has the screen, or for a given one.
        void PushWindowEvent(UCEventType type);
        void PushWindowEventTo(UltraCanvasAndroidWindow* win, UCEventType type);

        UCKeys ConvertAndroidKeyToUCKey(int32_t keyCode);
        // US-layout printable-ASCII fallback, used only when the JNI
        // KeyCharacterMap translation is unavailable.
        char DeriveAsciiCharacter(UCKeys key, bool shift);

        // Layout-aware key -> Unicode code point via KeyCharacterMap (JNI).
        // Returns 0 for non-printing keys, dead keys, and when JNI is down.
        int32_t GetUnicodeCharacter(int32_t deviceId, int32_t keyCode,
                                    int32_t metaState);

        // Caret-driven soft keyboard: hides are deferred one event-loop turn
        // so focus moving between two text widgets doesn't flicker the IME,
        // and for as long as a finger is down: a tap on a button that puts
        // the focus in another field (Next) takes the focus at the press and
        // gives it to the field at the release, a turn or more later.
        void OnTextEditingChanged(bool active);
        bool pendingImeHide = false;
        bool fingerDown = false;

        // A tap on the field that already has the caret asks for the keyboard
        // again, as an EditText does: put away with the back button, it came
        // back only when editing stopped and started anew. Checked at the
        // next turn, once the framework has handled the tap (it may have
        // moved the caret, or closed the window). tapWindow is only compared
        // with the caret's window, never followed unless it is that one.
        void ShowKeyboardForTapOnCaret();
        bool tapToCheck = false;
        bool keyboardAskedSinceTap = false;
        UltraCanvasAndroidWindow* tapWindow = nullptr;
        Point2Df tapPoint;
        int tapStartX = 0;
        int tapStartY = 0;

        // ===== IME QUEUE (filled on the Java UI thread) =====
        struct ImeOp {
            enum class Kind { Commit, Compose, Finish, Key, DeleteBefore };
            Kind kind = Kind::Commit;
            std::string text;
            int value = 0;              // Compose: caret bytes; DeleteBefore: count
            bool down = false;          // Key
            int32_t keyCode = 0, metaState = 0, codePoint = 0;
        };
        std::mutex imeQueueMutex;
        std::vector<ImeOp> imeQueue;
        void QueueImeOp(ImeOp op);

        // The keyboard's height as last reported (-1: nothing new), and as
        // the windows were last laid out for (glue thread).
        std::atomic<int> reportedKeyboardHeight{-1};
        int keyboardHeightPx = 0;
        void ApplyKeyboardHeight();     // glue thread
        void DrainImeQueue();           // glue thread
        void ApplyImeOp(const ImeOp& op);

        // ===== COMPOSITION STATE (glue thread only) =====
        // The IME's current composing text. It reaches the widget only as
        // TextComposition events, and only when the focused element draws
        // compositions; any other element sees nothing until the commit.
        std::string imeComposing;
        // Whether the focused element currently shows a pre-edit that must be
        // ended with an empty TextComposition.
        bool imeCompositionShown = false;
        bool FocusedDrawsComposition();
        void PushComposition(const std::string& utf8, int caretBytes);
        void EndShownComposition();
        void CommitComposition(const std::string& utf8);
        void EraseBefore(int count);
        // A tap while composing: the composing text is kept as typed in the
        // element that has it, before the tap can move focus or the caret,
        // and the IME is restarted so it composes afresh from there.
        void FinishCompositionForTap();
    };

} // namespace UltraCanvas

#endif // ULTRACANVAS_ANDROID_APPLICATION_H
