// OS/Android/UltraCanvasAndroidApplication.cpp
// Android platform implementation for UltraCanvas Framework.
// Version: 1.6.0 - WindowDecoratedBy: a modal window's title bar in desktop mode takes presses
// Version: 1.9.0 - OpenAppSettingsAndroid; the files another app hands over (nativeOnOpenFiles)
// Version: 1.8.0 - the phone's dark mode and text size (DetectHostAppearanceNative), read again when
//                 they change
// Version: 1.7.1 - a tap on the field that has the caret asks for the soft keyboard again: one put
//                 away with the back button stayed away (ShowKeyboardForTapOnCaret)
// Version: 1.7.0 - OpenURLAndroid: an address opened by UltraCanvasActivity.openUrl (ACTION_VIEW)
// Version: 1.6.1 - a pending keyboard hide waits while a finger is down: a tap on Next that focused the
//                 next field closed the keyboard all the same
// Version: 1.6.0 - the soft keyboard's height, reported by the activity: the phone's windows are laid out
//                 above it (ApplyKeyboardHeight)
// Version: 1.5.0 - the phone's windows are a stack (UltraCanvasScreenWindowStack): the top one presents and
//                 takes the finger, the keys and the back button; a gesture stays with the window it began in
// Version: 1.4.0 - a finger's mouse events are marked fromTouch, so its drag over a scroll view scrolls it
// Version: 1.3.0 - desktop mode: input, the keyboard's window and the composite (UltraCanvasAndroidDesktop)
// Version: 1.2.0 - the first tap is logged with the element it landed on
// Version: 1.1.0 - RegisterPlatformBundledFonts: the bundled fonts' registration, shared with a tool
// Version: 1.0.1 - InitializeNative marks the application initialized, so Run() runs
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

// The public headers first: they define the base classes and then pull in the
// OS headers through their platform alias chain (same pattern as Linux).
#include "UltraCanvasApplication.h"
#include "UltraCanvasEmojiSettings.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasAndroidApplication.h"
#include "UltraCanvasAndroidWindow.h"
#include "UltraCanvasAndroidDesktop.h"
#include "UltraCanvasAndroidJni.h"
#include "UltraCanvasAndroidPermissions.h"
#include "UltraCanvasCaret.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasUtils.h"     // OpenURLAndroid

#include <android/configuration.h>
#include <android/log.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/looper.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>

#include <fontconfig/fontconfig.h>
#include <pango/pangocairo.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <limits>

namespace UltraCanvas {

    // ===== JNI CACHES (glue thread only; released in ShutdownNative) =====
    namespace {

        // Poll slice for the modal pump. The result is published by another
        // thread without waking this looper, so this doubles as the worst-case
        // latency between the user's tap and the dialog call returning.
        constexpr int kModalPollMs = 32;

        // InputMethodManager plumbing for the soft keyboard.
        struct ImeJniCache {
            bool triedInit = false;
            jobject imm = nullptr;                  // global ref
            jmethodID midShowSoftInput = nullptr;   // (Landroid/view/View;I)Z
            jmethodID midHideSoftInput = nullptr;   // (Landroid/os/IBinder;I)Z
            jmethodID midGetWindow = nullptr;       // Activity.getWindow()
            jmethodID midGetDecorView = nullptr;    // Window.getDecorView()
            jmethodID midGetWindowToken = nullptr;  // View.getWindowToken()
        };
        ImeJniCache imeJni;

        bool EnsureImeJni(JNIEnv* env, jobject activity) {
            if (imeJni.imm) return true;
            if (imeJni.triedInit) return false;   // failed once; don't re-log
            imeJni.triedInit = true;

            jclass activityClass = env->GetObjectClass(activity);
            jmethodID midGetSystemService = env->GetMethodID(
                    activityClass, "getSystemService",
                    "(Ljava/lang/String;)Ljava/lang/Object;");
            imeJni.midGetWindow = env->GetMethodID(activityClass, "getWindow",
                    "()Landroid/view/Window;");
            env->DeleteLocalRef(activityClass);

            jstring serviceName = env->NewStringUTF("input_method");   // Context.INPUT_METHOD_SERVICE
            jobject imm = env->CallObjectMethod(activity, midGetSystemService, serviceName);
            env->DeleteLocalRef(serviceName);
            if (AndroidJni::ClearException(env, "getSystemService(input_method)") || !imm) {
                return false;
            }
            imeJni.imm = env->NewGlobalRef(imm);
            env->DeleteLocalRef(imm);

            jclass immClass = env->GetObjectClass(imeJni.imm);
            imeJni.midShowSoftInput = env->GetMethodID(immClass, "showSoftInput",
                    "(Landroid/view/View;I)Z");
            imeJni.midHideSoftInput = env->GetMethodID(immClass, "hideSoftInputFromWindow",
                    "(Landroid/os/IBinder;I)Z");
            env->DeleteLocalRef(immClass);

            jclass windowClass = env->FindClass("android/view/Window");
            imeJni.midGetDecorView = env->GetMethodID(windowClass, "getDecorView",
                    "()Landroid/view/View;");
            env->DeleteLocalRef(windowClass);

            jclass viewClass = env->FindClass("android/view/View");
            imeJni.midGetWindowToken = env->GetMethodID(viewClass, "getWindowToken",
                    "()Landroid/os/IBinder;");
            env->DeleteLocalRef(viewClass);

            if (AndroidJni::ClearException(env, "IME method lookup")) {
                env->DeleteGlobalRef(imeJni.imm);
                imeJni.imm = nullptr;
                return false;
            }
            return true;
        }

        // Call a no-argument void method on the activity. Returns false when
        // this app runs a plain NativeActivity (method absent), which is the
        // caller's cue to take the NDK-only path.
        bool CallActivityVoid(JNIEnv* env, jobject activity, const char* name) {
            jclass activityClass = env->GetObjectClass(activity);
            jmethodID mid = env->GetMethodID(activityClass, name, "()V");
            env->DeleteLocalRef(activityClass);
            if (env->ExceptionCheck()) {
                env->ExceptionClear();   // NoSuchMethodError: expected
                return false;
            }
            env->CallVoidMethod(activity, mid);
            return !AndroidJni::ClearException(env, name);
        }

        // Not cached across calls: the decor view can be replaced on
        // configuration changes.
        jobject GetDecorView(JNIEnv* env, jobject activity) {
            jobject window = env->CallObjectMethod(activity, imeJni.midGetWindow);
            if (AndroidJni::ClearException(env, "Activity.getWindow") || !window) {
                return nullptr;
            }
            jobject decor = env->CallObjectMethod(window, imeJni.midGetDecorView);
            env->DeleteLocalRef(window);
            if (AndroidJni::ClearException(env, "Window.getDecorView")) return nullptr;
            return decor;
        }

        // KeyCharacterMap plumbing for layout-aware key translation.
        struct KcmJniCache {
            bool triedInit = false;
            jclass cls = nullptr;        // global ref android.view.KeyCharacterMap
            jmethodID midLoad = nullptr; // static (I)Landroid/view/KeyCharacterMap;
            jmethodID midGet = nullptr;  // (II)I
            jobject map = nullptr;       // global ref, for deviceId below
            int32_t deviceId = INT32_MIN;
        };
        KcmJniCache kcmJni;

        void ReleaseJniCaches() {
            JNIEnv* env = AndroidJni::GetEnv();
            if (env) {
                if (imeJni.imm) env->DeleteGlobalRef(imeJni.imm);
                if (kcmJni.map) env->DeleteGlobalRef(kcmJni.map);
                if (kcmJni.cls) env->DeleteGlobalRef(kcmJni.cls);
            }
            imeJni = ImeJniCache{};
            kcmJni = KcmJniCache{};
        }

    } // namespace

    UltraCanvasAndroidApplication* UltraCanvasAndroidApplication::instance = nullptr;
    android_app* UltraCanvasAndroidApplication::androidApp = nullptr;

    UltraCanvasAndroidApplication::UltraCanvasAndroidApplication() {
        instance = this;
        phoneWindows.onScreenChanged =
                [this](UltraCanvasAndroidWindow* top) { OnPhoneScreenChanged(top); };
    }

    UltraCanvasAndroidApplication::~UltraCanvasAndroidApplication() {
        // The windows first, while this application is still whole: each one
        // takes itself out of the phone's stack as it goes
        // (PhoneWindowDestroyed), which ~UltraCanvasApplicationBase would
        // otherwise reach after the stack itself was destroyed.
        DestroyWindows();
        if (instance == this) instance = nullptr;
    }

    ANativeWindow* UltraCanvasAndroidApplication::GetNativeWindow() const {
        return androidApp ? androidApp->window : nullptr;
    }

    UltraCanvasAndroidWindow* UltraCanvasAndroidApplication::GetPrimaryWindow() {
        // In desktop mode the phone's surface belongs to the phone's own
        // window, if the application made one; the rest are the desktop's.
        UltraCanvasAndroidDesktop& desktop = UltraCanvasAndroidDesktop::Get();
        if (desktop.IsEnabled()) return desktop.GetPhoneWindow();
        // The window that has the screen. With none visible - the surface is
        // gone and they wait for it, or none was shown yet - the topmost of
        // those that wait, else the last made.
        return phoneWindows.InputWindow(
                [](const UltraCanvasAndroidWindow* win) { return win->WaitsForSurface(); });
    }

    // ===== THE PHONE'S WINDOWS =====

    void UltraCanvasAndroidApplication::PhoneWindowCreated(UltraCanvasAndroidWindow* window) {
        phoneWindows.Add(window);   // takes the screen once it is shown
    }

    void UltraCanvasAndroidApplication::PhoneWindowDestroyed(UltraCanvasAndroidWindow* window) {
        if (gestureWindow == window) gestureWindow = nullptr;   // the rest of its gesture is nobody's
        phoneWindows.Remove(window);
    }

    void UltraCanvasAndroidApplication::PhoneWindowRaised(UltraCanvasAndroidWindow* window) {
        phoneWindows.Raise(window);
    }

    void UltraCanvasAndroidApplication::PhoneWindowHidden(UltraCanvasAndroidWindow* window) {
        (void)window;   // it stays where it is in the stack; the top visible one may be another now
        phoneWindows.Refresh();
    }

    bool UltraCanvasAndroidApplication::HasPhoneScreen(const UltraCanvasAndroidWindow* window) const {
        // In desktop mode the phone has one window of its own, which knows
        // when the desktop is on its screen instead (PresentSurface).
        if (UltraCanvasAndroidDesktop::Get().IsEnabled()) return true;
        return phoneWindows.HasScreen(window);
    }

    UltraCanvasWindowBase* UltraCanvasAndroidApplication::WindowDecoratedBy(UltraCanvasWindowBase* window) {
        return UltraCanvasAndroidDesktop::Get().ClientOfFrame(window);
    }

    void UltraCanvasAndroidApplication::OnPhoneScreenChanged(UltraCanvasAndroidWindow* top) {
        if (UltraCanvasAndroidDesktop::Get().IsEnabled()) return;

        // Straight to logcat, like the first-frame line: the emulator test
        // closes the demo's About window and waits for the main window here.
        const std::string line = "phone screen: window '" + top->GetConfig().title + "'";
        __android_log_write(ANDROID_LOG_INFO, "UltraCanvas", line.c_str());

        // What it drew while another window covered it was never presented:
        // the whole of it goes onto the surface again.
        top->AddDirtyRectangle(Rect2Di(0, 0, top->GetConfig().width, top->GetConfig().height));
        top->RequestWindowComposition();
        // And it is the focused window: keys go to its focused element, and
        // that element's caret shows again.
        if (activityHasFocus) PushWindowEventTo(top, UCEventType::WindowFocus);
    }

    UltraCanvasAndroidWindow* UltraCanvasAndroidApplication::GetKeyboardWindow() {
        // Keys and the IME's text go to the desktop's focused window; without
        // one, to the phone's.
        UltraCanvasAndroidDesktop& desktop = UltraCanvasAndroidDesktop::Get();
        if (desktop.IsEnabled()) {
            if (UltraCanvasAndroidWindow* win = desktop.GetKeyboardWindow()) return win;
        }
        return GetPrimaryWindow();
    }

    // ===== INITIALIZATION =====

    bool UltraCanvasAndroidApplication::InitializeNative() {
        if (!androidApp) {
            debugOutput << "UltraCanvas Android: no android_app - the process must "
                           "be started through the android_main glue "
                           "(UltraCanvasAndroidMain.cpp), which calls SetAndroidApp()"
                        << std::endl;
            return false;
        }
        androidApp->userData = this;
        androidApp->onAppCmd = HandleAppCmdThunk;
        androidApp->onInputEvent = HandleInputEventThunk;

        // A widget claiming/releasing the caret is the framework-wide signal
        // that text editing started/stopped - drive the soft keyboard off it.
        UltraCanvasCaret::GetInstance().onTextEditingChanged =
                [this](bool active) { OnTextEditingChanged(active); };

        // What Run() checks, as every other backend sets it here. Without it
        // the first emulator run initialised the whole demo and then stopped
        // at "Cannot run - application not initialized", before any frame.
        initialized = true;
        running = false;
        return true;
    }

    void UltraCanvasAndroidApplication::ShutdownNative() {
        UltraCanvasCaret::GetInstance().onTextEditingChanged = nullptr;
        ReleaseJniCaches();
        AndroidJni::DetachCurrentThread();
        if (androidApp && androidApp->userData == this) {
            androidApp->onAppCmd = nullptr;
            androidApp->onInputEvent = nullptr;
            androidApp->userData = nullptr;
        }
        if (instance == this) instance = nullptr;
    }

    // ===== SOFT KEYBOARD =====

    void UltraCanvasAndroidApplication::ShowSoftKeyboard() {
        JNIEnv* env = AndroidJni::GetEnv();
        jobject activity = AndroidJni::GetActivity();
        if (!env || !activity) return;

        // Preferred: UltraCanvasActivity focuses its input view first, so the
        // IME binds to our InputConnection and delivers composed words rather
        // than bare key events (see UltraCanvasAndroidTextInput.cpp).
        if (CallActivityVoid(env, activity, "showKeyboard")) return;

        // Plain NativeActivity: raise the keyboard against the decor view.
        // Committed keys still arrive through the native input queue; the
        // IME just has no editor to compose into.
        if (!EnsureImeJni(env, activity)) return;
        jobject decor = GetDecorView(env, activity);
        if (!decor) return;
        env->CallBooleanMethod(imeJni.imm, imeJni.midShowSoftInput, decor, 0);
        AndroidJni::ClearException(env, "showSoftInput");
        env->DeleteLocalRef(decor);
    }

    void UltraCanvasAndroidApplication::HideSoftKeyboard() {
        JNIEnv* env = AndroidJni::GetEnv();
        jobject activity = AndroidJni::GetActivity();
        if (!env || !activity) return;

        if (CallActivityVoid(env, activity, "hideKeyboard")) return;

        if (!EnsureImeJni(env, activity)) return;
        jobject decor = GetDecorView(env, activity);
        if (!decor) return;
        jobject token = env->CallObjectMethod(decor, imeJni.midGetWindowToken);
        if (!AndroidJni::ClearException(env, "getWindowToken") && token) {
            env->CallBooleanMethod(imeJni.imm, imeJni.midHideSoftInput, token, 0);
            AndroidJni::ClearException(env, "hideSoftInputFromWindow");
            env->DeleteLocalRef(token);
        }
        env->DeleteLocalRef(decor);
    }

    // ===== OPENING AN ADDRESS =====

    // OpenURL's Android half: UltraCanvasActivity.openUrl starts an
    // ACTION_VIEW intent for it on the UI thread - the browser for a web
    // page. A plain NativeActivity has no such method: nothing opens.
    void OpenURLAndroid(const std::string& url) {
        JNIEnv* env = AndroidJni::GetEnv();
        jobject activity = AndroidJni::GetActivity();
        if (!env || !activity) return;
        // NewStringUTF reads modified UTF-8, which has no 4-byte sequences
        // (an emoji in an address): every byte past ASCII goes percent-
        // encoded, which is the same address to the browser.
        static const char* const kHex = "0123456789ABCDEF";
        std::string ascii;
        ascii.reserve(url.size());
        for (unsigned char c : url) {
            if (c < 0x80) {
                ascii += static_cast<char>(c);
            } else {
                ascii += '%';
                ascii += kHex[c >> 4];
                ascii += kHex[c & 0x0F];
            }
        }
        jclass activityClass = env->GetObjectClass(activity);
        jmethodID mid = env->GetMethodID(activityClass, "openUrl", "(Ljava/lang/String;)V");
        env->DeleteLocalRef(activityClass);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();   // NoSuchMethodError: a plain NativeActivity
            debugOutput << "UltraCanvas: OpenURL needs UltraCanvasActivity: " << url << std::endl;
            return;
        }
        jstring jurl = env->NewStringUTF(ascii.c_str());
        if (AndroidJni::ClearException(env, "NewStringUTF") || !jurl) return;
        env->CallVoidMethod(activity, mid, jurl);
        AndroidJni::ClearException(env, "openUrl");
        env->DeleteLocalRef(jurl);
    }

    // OpenAppSettings' Android half: UltraCanvasActivity.openAppSettings.
    bool OpenAppSettingsAndroid() {
        JNIEnv* env = AndroidJni::GetEnv();
        jobject activity = AndroidJni::GetActivity();
        if (!env || !activity) return false;
        jclass activityClass = env->GetObjectClass(activity);
        jmethodID mid = env->GetMethodID(activityClass, "openAppSettings", "()Z");
        env->DeleteLocalRef(activityClass);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();   // NoSuchMethodError: a plain NativeActivity
            return false;
        }
        const jboolean opened = env->CallBooleanMethod(activity, mid);
        if (AndroidJni::ClearException(env, "openAppSettings")) return false;
        return opened == JNI_TRUE;
    }

    void UltraCanvasAndroidApplication::SetKeyboardHeightFromJava(int px) {
        reportedKeyboardHeight.store(std::max(0, px));
        WakeUpEventLoop();
    }

    void UltraCanvasAndroidApplication::ApplyKeyboardHeight() {
        const int reported = reportedKeyboardHeight.exchange(-1);
        if (reported < 0 || reported == keyboardHeightPx) return;
        keyboardHeightPx = reported;
        __android_log_print(ANDROID_LOG_INFO, "UltraCanvas", "keyboard: %d px", reported);
        // Every phone window, the covered ones too: the one beneath is the
        // next to be seen, at the height the keyboard leaves.
        phoneWindows.ForEach([](UltraCanvasAndroidWindow* win) { win->HandleKeyboardHeightChanged(); });
    }

    void UltraCanvasAndroidApplication::OnTextEditingChanged(bool active) {
        if (active) {
            pendingImeHide = false;
            keyboardAskedSinceTap = true;
            ShowSoftKeyboard();
        } else {
            // Deferred to the next CollectAndProcessNativeEvents turn: focus
            // moving from one text widget to another fires false-then-true
            // within the same event batch, and an immediate hide would
            // flicker the keyboard.
            pendingImeHide = true;
        }
    }

    void UltraCanvasAndroidApplication::ShowKeyboardForTapOnCaret() {
        // Editing that started with this tap has asked already; a keyboard
        // that is up (its height reported) needs nothing.
        if (keyboardAskedSinceTap || keyboardHeightPx > 0) return;
        UltraCanvasCaret& caret = UltraCanvasCaret::GetInstance();
        UltraCanvasUIElement* owner = caret.GetOwner();
        // The caret forgets a window that closes, so a window it is on is
        // still open.
        if (!owner || !tapWindow || !caret.IsOnWindow(tapWindow)) return;
        // On the field itself (or on a part of it): a tap anywhere else - a
        // message, a button that keeps the focus where it was - leaves the
        // keyboard down.
        UltraCanvasUIElement* hit = tapWindow->FindElementAtPoint(tapPoint, true);
        for (UltraCanvasUIElement* e = hit; e; e = e->GetParentContainer()) {
            if (e == owner) {
                ShowSoftKeyboard();
                return;
            }
        }
    }

    // ===== EVENT PUMP =====

    void UltraCanvasAndroidApplication::CollectAndProcessNativeEvents() {
        if (!androidApp) return;

        // A tap released last turn, now handled: on the field that has the
        // caret, with the keyboard down, it asks for the keyboard again.
        if (tapToCheck) {
            tapToCheck = false;
            ShowKeyboardForTapOnCaret();
        }

        // Text editing stopped last turn and nothing re-claimed the caret
        // since: retire the soft keyboard now - unless a finger is still
        // down. A button takes the focus when the finger lands on it and may
        // give it to another field when the finger lifts (sign-up's Next):
        // hidden in between, and asked for again a moment later, the
        // keyboard went and stayed gone - two calls so close together leave
        // the IME closed. The tap's release decides: a field focused by it
        // cancels the hide, anything else lets it happen on the next turn.
        if (pendingImeHide && !fingerDown) {
            pendingImeHide = false;
            HideSoftKeyboard();
        }

        // Desktop mode: what the windows drew last turn goes onto the output
        // before the loop waits.
        UltraCanvasAndroidDesktop& desktop = UltraCanvasAndroidDesktop::Get();
        desktop.Pump();

        // Block until an activity command, input event, or the next timer.
        auto timeout = GetTimeUntilNextTimer();
        int timeoutMs = -1;
        if (timeout != std::chrono::milliseconds::max()) {
            auto count = timeout.count();
            if (count < 0) count = 0;
            if (count > std::numeric_limits<int>::max()) count = std::numeric_limits<int>::max();
            timeoutMs = static_cast<int>(count);
        }

        int events = 0;
        android_poll_source* source = nullptr;
        int ident = ALooper_pollOnce(timeoutMs, nullptr, &events,
                                     reinterpret_cast<void**>(&source));
        if (ident >= 0 && source) {
            source->process(androidApp, source);
        }

        // Drain whatever else is already queued without blocking again.
        while (!androidApp->destroyRequested &&
               (ident = ALooper_pollOnce(0, nullptr, &events,
                                         reinterpret_cast<void**>(&source))) >= 0) {
            if (source) source->process(androidApp, source);
        }

        // What the Java InputConnection queued meanwhile (it woke the looper).
        DrainImeQueue();
        // The keyboard came up or went down meanwhile (it woke the looper too).
        ApplyKeyboardHeight();
        // And what the external display and a captured mouse sent.
        desktop.Pump();

        if (androidApp->destroyRequested) {
            // The activity is being destroyed underneath us; leave Run().
            Exit();
        }
    }

    bool UltraCanvasAndroidApplication::PumpWhileModal(
            const std::function<bool()>& isResolved) {
        if (!androidApp) return false;

        while (!isResolved()) {
            if (androidApp->destroyRequested) return false;

            int events = 0;
            android_poll_source* source = nullptr;
            const int ident = ALooper_pollOnce(kModalPollMs, nullptr, &events,
                                               reinterpret_cast<void**>(&source));

            // Activity commands ONLY, for two independent reasons:
            //
            // 1. The glue parks the Java main thread inside some commands
            //    (APP_CMD_TERM_WINDOW waits for this thread to acknowledge the
            //    surface is released). That is the same thread that owes us
            //    the dialog result, so ignoring commands here would deadlock
            //    both threads against each other.
            // 2. Input is deliberately left queued: no widget may re-enter
            //    while it is blocked inside its own modal dialog call.
            if (ident == LOOPER_ID_MAIN && source) {
                source->process(androidApp, source);
            }
        }
        return true;
    }

    // ===== WAKEUP MECHANISM =====
    // ALooper_wake() is thread-safe and targets the glue thread's looper
    // directly, so no eventfd bookkeeping is needed.

    void UltraCanvasAndroidApplication::InitializeWakeUp() {}
    void UltraCanvasAndroidApplication::ShutdownWakeUp() {}

    void UltraCanvasAndroidApplication::WakeUpEventLoop() {
        if (androidApp && androidApp->looper) {
            ALooper_wake(androidApp->looper);
        }
    }

    // ===== MOUSE CAPTURE / CURSORS =====
    // Touch input is implicitly grabbed for the whole gesture and there is no
    // persistent pointer cursor, so all four are accepted no-ops.

    void UltraCanvasAndroidApplication::CaptureMouseNative() {}
    void UltraCanvasAndroidApplication::ReleaseMouseNative() {}

    bool UltraCanvasAndroidApplication::SelectMouseCursorNative(
            UltraCanvasWindowBase* win, UCMouseCursor cur) {
        // The desktop draws its own pointer, in the shape the window chose.
        auto* androidWin = dynamic_cast<UltraCanvasAndroidWindow*>(win);
        if (androidWin && androidWin->IsDesktopClient()) {
            UltraCanvasAndroidDesktop::Get().WindowCursorChanged(androidWin, cur);
        }
        return true;
    }

    bool UltraCanvasAndroidApplication::SelectMouseCursorNative(
            UltraCanvasWindowBase* win, UCMouseCursor cur, const char*, int, int) {
        // A cursor image of the application's own: the desktop draws the
        // nearest shape it has.
        return SelectMouseCursorNative(win, cur);
    }

    // ===== ACTIVITY COMMANDS =====

    void UltraCanvasAndroidApplication::HandleAppCmdThunk(android_app* app, int32_t cmd) {
        auto* self = static_cast<UltraCanvasAndroidApplication*>(app->userData);
        if (self) self->HandleAppCmd(cmd);
    }

    void UltraCanvasAndroidApplication::PushWindowEvent(UCEventType type) {
        PushWindowEventTo(GetPrimaryWindow(), type);
    }

    void UltraCanvasAndroidApplication::PushWindowEventTo(UltraCanvasAndroidWindow* win,
                                                          UCEventType type) {
        if (!win) return;
        UCEvent event;
        event.type = type;
        event.targetWindow = win->GetWindowWeakPtr();
        event.nativeWindowHandle = win->GetNativeHandle();
        PushEvent(event);
    }

    void UltraCanvasAndroidApplication::HandleAppCmd(int32_t cmd) {
        switch (cmd) {
            case APP_CMD_INIT_WINDOW: {
                // The display may have turned while there was no surface.
                AndroidPermissions::DisplayRotationDegrees();
                // Every window of the phone's draws onto this surface, not
                // only the one on top: each adopts it, bottom first, so the
                // ones shown again keep their order in the stack.
                if (ANativeWindow* surface = androidApp->window) {
                    phoneWindows.ForEach([surface](UltraCanvasAndroidWindow* win) {
                        win->HandleNativeSurfaceCreated(surface);
                    });
                }
                UltraCanvasAndroidDesktop::Get().PhoneSurfaceChanged(androidApp->window);
                break;
            }
            case APP_CMD_TERM_WINDOW: {
                // Each of them holds the surface that is going: none may keep
                // it, covered or not.
                phoneWindows.ForEach([](UltraCanvasAndroidWindow* win) {
                    win->HandleNativeSurfaceDestroyed();
                });
                UltraCanvasAndroidDesktop::Get().PhoneSurfaceChanged(nullptr);
                // Backgrounding can swallow the gesture's final UP/CANCEL,
                // which would otherwise leave the latch set and mouse
                // synthesis dead for the rest of the process.
                multiTouchGesture = false;
                gestureWindow = nullptr;
                break;
            }
            case APP_CMD_WINDOW_RESIZED:
            case APP_CMD_CONFIG_CHANGED: {
                // A rotation: re-read it for the camera preview. (A 180-degree
                // flip raises neither command; UltraCanvasActivity's display
                // listener reports those.)
                AndroidPermissions::DisplayRotationDegrees();
                // The covered windows too: the one beneath is the next to be
                // seen, and at the surface's new size.
                phoneWindows.ForEach([](UltraCanvasAndroidWindow* win) {
                    win->HandleNativeSurfaceResized();
                });
                UltraCanvasAndroidDesktop::Get().PhoneSurfaceChanged(androidApp->window);
                // Dark mode or the text size, switched while the app runs.
                ScheduleHostAppearanceRefresh();
                break;
            }
            case APP_CMD_GAINED_FOCUS:
                activityHasFocus = true;
                if (UltraCanvasAndroidDesktop::Get().IsEnabled()) UltraCanvasAndroidDesktop::Get().ActivityFocusChanged(true);
                else PushWindowEvent(UCEventType::WindowFocus);
                break;
            case APP_CMD_LOST_FOCUS:
                activityHasFocus = false;
                if (UltraCanvasAndroidDesktop::Get().IsEnabled()) UltraCanvasAndroidDesktop::Get().ActivityFocusChanged(false);
                else PushWindowEvent(UCEventType::WindowBlur);
                break;
            // PAUSE/STOP/START/RESUME need no extra work: TERM_WINDOW /
            // INIT_WINDOW carry the surface lifecycle (the window auto-hides
            // while the surface is gone, so no rendering happens in the
            // background), and GAINED/LOST_FOCUS carry activation. DESTROY is
            // observed as destroyRequested in CollectAndProcessNativeEvents,
            // which exits Run().
            case APP_CMD_PAUSE:
            case APP_CMD_STOP:
            case APP_CMD_START:
            case APP_CMD_RESUME:
            default:
                break;
        }
    }

    // ===== INPUT =====

    int32_t UltraCanvasAndroidApplication::HandleInputEventThunk(android_app* app,
                                                                 AInputEvent* event) {
        auto* self = static_cast<UltraCanvasAndroidApplication*>(app->userData);
        return self ? self->HandleInputEvent(event) : 0;
    }

    int32_t UltraCanvasAndroidApplication::HandleInputEvent(AInputEvent* event) {
        switch (AInputEvent_getType(event)) {
            case AINPUT_EVENT_TYPE_MOTION: return HandleMotionEvent(event);
            case AINPUT_EVENT_TYPE_KEY:    return HandleKeyEvent(event);
            default:                       return 0;
        }
    }

    void UltraCanvasAndroidApplication::PushTouchEvent(UltraCanvasAndroidWindow* win,
                                                       AInputEvent* motionEvent,
                                                       size_t pointerIndex,
                                                       UCEventType type) {
        const int physX = static_cast<int>(
                std::lround(AMotionEvent_getX(motionEvent, pointerIndex)));
        const int physY = static_cast<int>(
                std::lround(AMotionEvent_getY(motionEvent, pointerIndex)));

        UCEvent event;
        event.type = type;
        event.targetWindow = win->GetWindowWeakPtr();
        event.nativeWindowHandle = win->GetNativeHandle();
        event.pointerWindow = win->PhysicalToLogical(Point2Di{physX, physY});
        event.pointer = event.pointerWindow;
        event.pointerGlobal = event.pointerWindow;   // single fullscreen surface
        event.pressure = AMotionEvent_getPressure(motionEvent, pointerIndex);
        // The stable per-finger id, NOT the index: indices shift when an
        // earlier finger lifts, ids stay put for the finger's whole life.
        event.pointerId = AMotionEvent_getPointerId(motionEvent, pointerIndex);
        event.touchPointCount =
                static_cast<int>(AMotionEvent_getPointerCount(motionEvent));
        PushEvent(event);
    }

    UltraCanvasAndroidWindow* UltraCanvasAndroidApplication::WindowForMotion(int32_t maskedAction) {
        switch (maskedAction) {
            case AMOTION_EVENT_ACTION_DOWN:
                // A gesture begins in the window that has the screen now.
                gestureWindow = GetPrimaryWindow();
                return gestureWindow;
            case AMOTION_EVENT_ACTION_MOVE:
            case AMOTION_EVENT_ACTION_UP:
            case AMOTION_EVENT_ACTION_CANCEL:
            case AMOTION_EVENT_ACTION_POINTER_DOWN:
            case AMOTION_EVENT_ACTION_POINTER_UP:
                // And stays in it, whichever window has the screen by now
                // (PhoneWindowDestroyed forgets one that closed).
                return gestureWindow;
            default:
                // A mouse's hover and wheel belong to no gesture.
                return GetPrimaryWindow();
        }
    }

    int32_t UltraCanvasAndroidApplication::HandleMotionEvent(AInputEvent* motionEvent) {
        // A keyboard hide waits for the finger (CollectAndProcessNativeEvents);
        // tracked before desktop mode takes any of it, so a lift it takes
        // still counts.
        const int32_t fingerAction = AMotionEvent_getAction(motionEvent) & AMOTION_EVENT_ACTION_MASK;
        if (fingerAction == AMOTION_EVENT_ACTION_DOWN) fingerDown = true;
        if (fingerAction == AMOTION_EVENT_ACTION_UP || fingerAction == AMOTION_EVENT_ACTION_CANCEL)
            fingerDown = false;

        // Desktop mode takes the phone's touches while the desktop is on the
        // phone's screen, and a mouse always.
        if (UltraCanvasAndroidDesktop::Get().HandleMotionEvent(motionEvent)) return 1;

        const int32_t action = AMotionEvent_getAction(motionEvent);
        const int32_t maskedAction = action & AMOTION_EVENT_ACTION_MASK;
        UltraCanvasAndroidWindow* win = WindowForMotion(maskedAction);
        if (!win) {
            // No window, or the gesture's own closed under the finger: the
            // rest of it is nobody's.
            if (maskedAction == AMOTION_EVENT_ACTION_UP ||
                maskedAction == AMOTION_EVENT_ACTION_CANCEL) {
                multiTouchGesture = false;
            }
            return 0;
        }
        const size_t pointerCount = AMotionEvent_getPointerCount(motionEvent);
        const size_t actionIndex =
                static_cast<size_t>((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)
                                    >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);

        // The first finger down may move focus or the caret: what is being
        // composed is kept as typed where it was, first - what an Android
        // EditText does - rather than following the caret somewhere else.
        if (maskedAction == AMOTION_EVENT_ACTION_DOWN) FinishCompositionForTap();

        // ---- Pass 1: every finger, as touch events ----
        switch (maskedAction) {
            case AMOTION_EVENT_ACTION_DOWN:
                PushTouchEvent(win, motionEvent, 0, UCEventType::TouchStart);
                break;
            case AMOTION_EVENT_ACTION_POINTER_DOWN:
                PushTouchEvent(win, motionEvent, actionIndex, UCEventType::TouchStart);
                break;
            case AMOTION_EVENT_ACTION_MOVE:
                // A MOVE batches new positions for ALL fingers at once.
                for (size_t i = 0; i < pointerCount; ++i) {
                    PushTouchEvent(win, motionEvent, i, UCEventType::TouchMove);
                }
                break;
            case AMOTION_EVENT_ACTION_POINTER_UP:
                PushTouchEvent(win, motionEvent, actionIndex, UCEventType::TouchEnd);
                break;
            case AMOTION_EVENT_ACTION_UP:
            case AMOTION_EVENT_ACTION_CANCEL:
                // Last finger of the gesture (CANCEL: the system took the
                // gesture over - a system-gesture swipe, say). End every
                // finger still down so no widget keeps a dangling touch.
                for (size_t i = 0; i < pointerCount; ++i) {
                    PushTouchEvent(win, motionEvent, i, UCEventType::TouchEnd);
                }
                break;
            default:
                break;   // SCROLL / HOVER_MOVE are pointer input, not touches
        }

        // ---- Pass 2: the primary finger, as mouse events ----
        // Every existing widget is written against the mouse, so a
        // single-finger gesture keeps driving the mouse path unchanged. Once a
        // second finger joins, the gesture belongs to whoever handles touch:
        // mouse synthesis stops (after one MouseUp, so nothing is left holding
        // a button) and stays off until every finger has lifted.
        if (maskedAction == AMOTION_EVENT_ACTION_POINTER_DOWN && !multiTouchGesture) {
            multiTouchGesture = true;
            UCEvent cancelMouse;
            cancelMouse.type = UCEventType::MouseUp;
            cancelMouse.targetWindow = win->GetWindowWeakPtr();
            cancelMouse.nativeWindowHandle = win->GetNativeHandle();
            cancelMouse.pointerWindow = win->PhysicalToLogical(Point2Di{
                    static_cast<int>(std::lround(AMotionEvent_getX(motionEvent, 0))),
                    static_cast<int>(std::lround(AMotionEvent_getY(motionEvent, 0)))});
            cancelMouse.pointer = cancelMouse.pointerWindow;
            cancelMouse.pointerGlobal = cancelMouse.pointerWindow;
            cancelMouse.button = UCMouseButton::Left;
            // A finger's, and the second one's arrival: a scroll it ends does
            // not fling (the core's HandleTouchScroll).
            cancelMouse.fromTouch = true;
            cancelMouse.touchPointCount = static_cast<int>(pointerCount);
            PushEvent(cancelMouse);
            return 1;
        }
        if (maskedAction == AMOTION_EVENT_ACTION_UP ||
            maskedAction == AMOTION_EVENT_ACTION_CANCEL) {
            const bool wasMultiTouch = multiTouchGesture;
            multiTouchGesture = false;      // gesture over: next DOWN starts fresh
            if (wasMultiTouch) return 1;    // mouse interaction already ended
        } else if (multiTouchGesture) {
            return 1;                       // touch-only for the rest of this gesture
        }

        const int physX = static_cast<int>(std::lround(AMotionEvent_getX(motionEvent, 0)));
        const int physY = static_cast<int>(std::lround(AMotionEvent_getY(motionEvent, 0)));

        UCEvent event;
        event.targetWindow = win->GetWindowWeakPtr();
        event.nativeWindowHandle = win->GetNativeHandle();
        event.pointerWindow = win->PhysicalToLogical(Point2Di{physX, physY});
        event.pointer = event.pointerWindow;
        event.pointerGlobal = event.pointerWindow;  // single fullscreen surface
        event.pressure = AMotionEvent_getPressure(motionEvent, 0);
        event.button = UCMouseButton::Left;
        // A finger's: its drag over a scroll view scrolls it (the core's
        // HandleTouchScroll).
        event.fromTouch = true;

        switch (maskedAction) {
            case AMOTION_EVENT_ACTION_DOWN: {
                tapStartX = physX;
                tapStartY = physY;
                tapToCheck = false;
                keyboardAskedSinceTap = false;
                // Double-tap synthesis, same rules as the Linux backend.
                const int64_t timeNs = AMotionEvent_getEventTime(motionEvent);
                const int64_t deltaMs = (timeNs - lastTapTimeNs) / 1'000'000;
                if (lastTapTimeNs != 0 &&
                    deltaMs <= doubleClickTimeMs &&
                    std::abs(physX - lastTapX) <= doubleClickDistance &&
                    std::abs(physY - lastTapY) <= doubleClickDistance) {
                    event.type = UCEventType::MouseDoubleClick;
                    lastTapTimeNs = 0;   // no triple-click chaining
                } else {
                    event.type = UCEventType::MouseDown;
                    lastTapTimeNs = timeNs;
                    lastTapX = physX;
                    lastTapY = physY;
                }
                if (!firstTapLogged) {
                    // Straight to logcat, like the window's first-frame line:
                    // the emulator test taps a field and checks it was hit.
                    firstTapLogged = true;
                    UltraCanvasUIElement* hit = win->FindElementAtPoint(
                        Point2Df(static_cast<float>(event.pointerWindow.x),
                                 static_cast<float>(event.pointerWindow.y)), true);
                    const std::string line = "first tap: " + std::to_string(physX) + "," +
                        std::to_string(physY) + " px -> " +
                        std::to_string(static_cast<int>(event.pointerWindow.x)) + "," +
                        std::to_string(static_cast<int>(event.pointerWindow.y)) +
                        ", element '" + (hit ? hit->GetIdentifier() : std::string()) + "'";
                    __android_log_write(ANDROID_LOG_INFO, "UltraCanvas", line.c_str());
                }
                break;
            }
            case AMOTION_EVENT_ACTION_UP:
                // A tap (a finger that lifted where it landed) is checked
                // for the keyboard at the next turn.
                if (std::abs(physX - tapStartX) <= doubleClickDistance &&
                    std::abs(physY - tapStartY) <= doubleClickDistance) {
                    tapToCheck = true;
                    tapWindow = win;
                    tapPoint = Point2Df(static_cast<float>(event.pointerWindow.x),
                                        static_cast<float>(event.pointerWindow.y));
                }
                event.type = UCEventType::MouseUp;
                break;
            case AMOTION_EVENT_ACTION_CANCEL:
                event.type = UCEventType::MouseUp;
                break;
            case AMOTION_EVENT_ACTION_MOVE:
            case AMOTION_EVENT_ACTION_HOVER_MOVE:
                event.type = UCEventType::MouseMove;
                break;
            case AMOTION_EVENT_ACTION_SCROLL: {
                // A real wheel (bluetooth mouse, rotary input).
                const float v = AMotionEvent_getAxisValue(motionEvent,
                                    AMOTION_EVENT_AXIS_VSCROLL, 0);
                const float h = AMotionEvent_getAxisValue(motionEvent,
                                    AMOTION_EVENT_AXIS_HSCROLL, 0);
                if (v != 0.0f) {
                    event.type = UCEventType::MouseWheel;
                    event.wheelDelta = (v > 0.0f) ? 1 : -1;
                } else if (h != 0.0f) {
                    event.type = UCEventType::MouseWheelHorizontal;
                    event.wheelDelta = (h > 0.0f) ? 1 : -1;
                } else {
                    return 0;
                }
                event.button = UCMouseButton::NoneButton;
                break;
            }
            default:
                // POINTER_UP (a non-primary finger lifting) and anything else
                // has no mouse equivalent; it was already delivered as a touch
                // event above.
                return 0;
        }

        PushEvent(event);
        return 1;
    }

    int32_t UltraCanvasAndroidApplication::HandleKeyEvent(AInputEvent* keyEvent) {
        auto* win = GetKeyboardWindow();
        if (!win) return 0;

        const int32_t action = AKeyEvent_getAction(keyEvent);
        const int32_t keyCode = AKeyEvent_getKeyCode(keyEvent);
        const int32_t metaState = AKeyEvent_getMetaState(keyEvent);

        // On the desktop the back button is Escape (it closes a menu or a
        // dialog), never the close of a window or of the whole program.
        if (keyCode == AKEYCODE_BACK && UltraCanvasAndroidDesktop::Get().IsEnabled()) {
            if (action == AKEY_EVENT_ACTION_DOWN || action == AKEY_EVENT_ACTION_UP) {
                PushKeyEvent(action == AKEY_EVENT_ACTION_DOWN, AKEYCODE_ESCAPE, 0, 0);
            }
            return 1;
        }

        // The system back button maps to a window close request (the
        // framework's onWindowClosing hook can veto it as usual).
        if (keyCode == AKEYCODE_BACK) {
            if (action == AKEY_EVENT_ACTION_UP) {
                PushWindowEvent(UCEventType::WindowCloseRequest);
            }
            return 1;
        }

        if (action != AKEY_EVENT_ACTION_DOWN && action != AKEY_EVENT_ACTION_UP) {
            return 0;
        }

        const int32_t codePoint =
                (action == AKEY_EVENT_ACTION_DOWN)
                        ? GetUnicodeCharacter(AInputEvent_getDeviceId(keyEvent),
                                              keyCode, metaState)
                        : 0;
        return PushKeyEvent(action == AKEY_EVENT_ACTION_DOWN, keyCode, metaState,
                            codePoint) ? 1 : 0;
    }

    bool UltraCanvasAndroidApplication::PushKeyEvent(bool down, int32_t keyCode,
                                                     int32_t metaState,
                                                     int32_t codePoint) {
        auto* win = GetKeyboardWindow();
        if (!win) return false;

        UCKeys ucKey = ConvertAndroidKeyToUCKey(keyCode);
        if (ucKey == UCKeys::Unknown) {
            return false;   // let the system handle volume, camera, ... keys
        }

        UCEvent event;
        event.type = down ? UCEventType::KeyDown : UCEventType::KeyUp;
        event.targetWindow = win->GetWindowWeakPtr();
        event.nativeWindowHandle = win->GetNativeHandle();
        event.nativeKeyCode = keyCode;
        event.virtualKey = ucKey;
        event.shift = (metaState & AMETA_SHIFT_ON) != 0;
        event.ctrl = (metaState & AMETA_CTRL_ON) != 0;
        event.alt = (metaState & AMETA_ALT_ON) != 0;
        event.meta = (metaState & AMETA_META_ON) != 0;

        if (event.type == UCEventType::KeyDown && !event.ctrl && !event.alt) {
            if (codePoint >= 32 && codePoint != 127) {
                // UTF-8 encode into event.text (the field text widgets
                // prefer); event.character keeps the ASCII subset.
                char utf8[5] = {};
                if (codePoint < 0x80) {
                    utf8[0] = static_cast<char>(codePoint);
                    event.character = utf8[0];
                } else if (codePoint < 0x800) {
                    utf8[0] = static_cast<char>(0xC0 | (codePoint >> 6));
                    utf8[1] = static_cast<char>(0x80 | (codePoint & 0x3F));
                } else if (codePoint < 0x10000) {
                    utf8[0] = static_cast<char>(0xE0 | (codePoint >> 12));
                    utf8[1] = static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
                    utf8[2] = static_cast<char>(0x80 | (codePoint & 0x3F));
                } else {
                    utf8[0] = static_cast<char>(0xF0 | (codePoint >> 18));
                    utf8[1] = static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
                    utf8[2] = static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
                    utf8[3] = static_cast<char>(0x80 | (codePoint & 0x3F));
                }
                event.text = utf8;
            } else if (codePoint == 0) {
                // JNI unavailable (or non-printing key): US-layout fallback.
                char c = DeriveAsciiCharacter(ucKey, event.shift);
                if (c) {
                    event.character = c;
                    event.text = std::string(1, c);
                }
            }
        }

        PushEvent(event);
        return true;
    }

    void UltraCanvasAndroidApplication::PushCommittedText(const std::string& utf8) {
        auto* win = GetKeyboardWindow();
        if (!win || utf8.empty()) return;

        // What the IME finally settled on - a word replaced by autocorrect, a
        // gesture-typed word, a CJK candidate. It corresponds to no key, so
        // virtualKey stays Unknown and only `text` carries meaning; that is
        // the same shape the Linux backend delivers for Xutf8LookupString
        // results, which is why text widgets already handle it.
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

    // ===== IME QUEUE =====
    // Everything the Java InputConnection produces arrives on the Java UI
    // thread. It is queued here in arrival order and applied on the glue
    // thread, for two reasons: only there may the focused element be asked
    // whether it draws compositions, and a composition must never overtake
    // the commit (or the backspaces) the IME sent after it.

    void UltraCanvasAndroidApplication::QueueImeOp(ImeOp op) {
        {
            std::lock_guard<std::mutex> lock(imeQueueMutex);
            imeQueue.push_back(std::move(op));
        }
        WakeUpEventLoop();
    }

    void UltraCanvasAndroidApplication::QueueImeCommit(const std::string& utf8) {
        ImeOp op;
        op.kind = ImeOp::Kind::Commit;
        op.text = utf8;
        QueueImeOp(std::move(op));
    }

    void UltraCanvasAndroidApplication::QueueImeComposition(const std::string& utf8,
                                                            int caretBytes) {
        ImeOp op;
        op.kind = ImeOp::Kind::Compose;
        op.text = utf8;
        op.value = caretBytes;
        QueueImeOp(std::move(op));
    }

    void UltraCanvasAndroidApplication::QueueImeFinishComposition() {
        ImeOp op;
        op.kind = ImeOp::Kind::Finish;
        QueueImeOp(std::move(op));
    }

    void UltraCanvasAndroidApplication::QueueImeKeyEvent(bool down, int32_t keyCode,
                                                         int32_t metaState,
                                                         int32_t codePoint) {
        ImeOp op;
        op.kind = ImeOp::Kind::Key;
        op.down = down;
        op.keyCode = keyCode;
        op.metaState = metaState;
        op.codePoint = codePoint;
        QueueImeOp(std::move(op));
    }

    void UltraCanvasAndroidApplication::QueueImeDeleteBefore(int count) {
        ImeOp op;
        op.kind = ImeOp::Kind::DeleteBefore;
        op.value = count;
        QueueImeOp(std::move(op));
    }

    void UltraCanvasAndroidApplication::DrainImeQueue() {
        std::vector<ImeOp> ops;
        {
            std::lock_guard<std::mutex> lock(imeQueueMutex);
            ops.swap(imeQueue);
        }
        for (const ImeOp& op : ops) ApplyImeOp(op);
    }

    void UltraCanvasAndroidApplication::ApplyImeOp(const ImeOp& op) {
        using Kind = ImeOp::Kind;
        switch (op.kind) {
            case Kind::Key:
                PushKeyEvent(op.down, op.keyCode, op.metaState, op.codePoint);
                break;

            case Kind::DeleteBefore:
                EraseBefore(op.value);
                break;

            case Kind::Commit:
                // commitText replaces whatever was being composed.
                CommitComposition(op.text);
                break;

            case Kind::Finish:
                // The composing text stays as typed - the IME's way of ending
                // a word without choosing a candidate (and what it does when
                // the keyboard closes mid-word).
                if (!imeComposing.empty()) {
                    CommitComposition(imeComposing);
                } else {
                    EndShownComposition();
                }
                break;

            case Kind::Compose:
                // "" ends the composition with nothing typed (the user
                // backspaced through it).
                imeComposing = op.text;
                if (FocusedDrawsComposition()) {
                    PushComposition(op.text, op.value);
                } else {
                    EndShownComposition();
                }
                break;
        }
    }

    bool UltraCanvasAndroidApplication::FocusedDrawsComposition() {
        UltraCanvasUIElement* focused = GetFocusedElement();
        return focused && focused->DrawsTextComposition();
    }

    void UltraCanvasAndroidApplication::PushComposition(const std::string& utf8,
                                                        int caretBytes) {
        auto* win = GetKeyboardWindow();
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

    void UltraCanvasAndroidApplication::EndShownComposition() {
        if (imeCompositionShown) PushComposition(std::string(), 0);
    }

    void UltraCanvasAndroidApplication::CommitComposition(const std::string& utf8) {
        // Ended before the text arrives, so the pre-edit never shows next to
        // the same text typed for real.
        EndShownComposition();
        imeComposing.clear();
        PushCommittedText(utf8);
    }

    void UltraCanvasAndroidApplication::FinishCompositionForTap() {
        DrainImeQueue();                 // whatever the IME sent before the tap
        if (imeComposing.empty()) return;
        CommitComposition(imeComposing);
        // The IME still holds the composition; restarting the input session
        // drops it (UltraCanvasActivity ignores the old session from then
        // on, so it cannot commit the same word a second time).
        JNIEnv* env = AndroidJni::GetEnv();
        jobject activity = AndroidJni::GetActivity();
        if (env && activity) CallActivityVoid(env, activity, "restartInput");
    }

    // The framework has no "delete N characters" event, and text widgets
    // already implement Backspace, so deletion is replayed as presses.
    void UltraCanvasAndroidApplication::EraseBefore(int count) {
        // A pathological count would flood the queue; a real backspace is 1.
        count = std::clamp(count, 0, 64);
        for (int i = 0; i < count; ++i) {
            PushKeyEvent(true, AKEYCODE_DEL, 0, 0);
            PushKeyEvent(false, AKEYCODE_DEL, 0, 0);
        }
    }

    int32_t UltraCanvasAndroidApplication::GetUnicodeCharacter(int32_t deviceId,
                                                               int32_t keyCode,
                                                               int32_t metaState) {
        JNIEnv* env = AndroidJni::GetEnv();
        if (!env) return 0;

        if (!kcmJni.cls) {
            if (kcmJni.triedInit) return 0;
            kcmJni.triedInit = true;
            jclass local = env->FindClass("android/view/KeyCharacterMap");
            if (AndroidJni::ClearException(env, "FindClass(KeyCharacterMap)") || !local) {
                return 0;
            }
            kcmJni.cls = static_cast<jclass>(env->NewGlobalRef(local));
            env->DeleteLocalRef(local);
            kcmJni.midLoad = env->GetStaticMethodID(kcmJni.cls, "load",
                    "(I)Landroid/view/KeyCharacterMap;");
            kcmJni.midGet = env->GetMethodID(kcmJni.cls, "get", "(II)I");
            if (AndroidJni::ClearException(env, "KeyCharacterMap method lookup")) {
                env->DeleteGlobalRef(kcmJni.cls);
                kcmJni.cls = nullptr;
                return 0;
            }
        }

        if (!kcmJni.map || kcmJni.deviceId != deviceId) {
            jobject map = env->CallStaticObjectMethod(kcmJni.cls, kcmJni.midLoad, deviceId);
            if (AndroidJni::ClearException(env, "KeyCharacterMap.load") || !map) {
                return 0;
            }
            if (kcmJni.map) env->DeleteGlobalRef(kcmJni.map);
            kcmJni.map = env->NewGlobalRef(map);
            env->DeleteLocalRef(map);
            kcmJni.deviceId = deviceId;
        }

        const jint unicode = env->CallIntMethod(kcmJni.map, kcmJni.midGet,
                                                keyCode, metaState);
        if (AndroidJni::ClearException(env, "KeyCharacterMap.get")) return 0;
        // COMBINING_ACCENT flag (bit 31): a dead key awaiting composition -
        // treat as non-printing (no composing-text support yet).
        if (unicode < 0) return 0;
        return unicode;
    }

    UCKeys UltraCanvasAndroidApplication::ConvertAndroidKeyToUCKey(int32_t keyCode) {
        // Letters / digits are contiguous ranges in both encodings.
        if (keyCode >= AKEYCODE_A && keyCode <= AKEYCODE_Z) {
            return static_cast<UCKeys>(UCKeys::A + (keyCode - AKEYCODE_A));
        }
        if (keyCode >= AKEYCODE_0 && keyCode <= AKEYCODE_9) {
            return static_cast<UCKeys>(UCKeys::Key0 + (keyCode - AKEYCODE_0));
        }
        if (keyCode >= AKEYCODE_F1 && keyCode <= AKEYCODE_F12) {
            return static_cast<UCKeys>(UCKeys::F1 + (keyCode - AKEYCODE_F1));
        }
        if (keyCode >= AKEYCODE_NUMPAD_0 && keyCode <= AKEYCODE_NUMPAD_9) {
            return static_cast<UCKeys>(UCKeys::NumPad0 + (keyCode - AKEYCODE_NUMPAD_0));
        }

        switch (keyCode) {
            case AKEYCODE_SPACE:          return UCKeys::Space;
            case AKEYCODE_ENTER:          return UCKeys::Return;
            case AKEYCODE_TAB:            return UCKeys::Tab;
            case AKEYCODE_DEL:            return UCKeys::Backspace;
            case AKEYCODE_FORWARD_DEL:    return UCKeys::Delete;
            case AKEYCODE_ESCAPE:         return UCKeys::Escape;

            case AKEYCODE_DPAD_UP:        return UCKeys::Up;
            case AKEYCODE_DPAD_DOWN:      return UCKeys::Down;
            case AKEYCODE_DPAD_LEFT:      return UCKeys::Left;
            case AKEYCODE_DPAD_RIGHT:     return UCKeys::Right;
            case AKEYCODE_PAGE_UP:        return UCKeys::PageUp;
            case AKEYCODE_PAGE_DOWN:      return UCKeys::PageDown;
            case AKEYCODE_MOVE_HOME:      return UCKeys::Home;
            case AKEYCODE_MOVE_END:       return UCKeys::End;
            case AKEYCODE_INSERT:         return UCKeys::Insert;

            case AKEYCODE_SHIFT_LEFT:     return UCKeys::LeftShift;
            case AKEYCODE_SHIFT_RIGHT:    return UCKeys::RightShift;
            case AKEYCODE_CTRL_LEFT:      return UCKeys::LeftCtrl;
            case AKEYCODE_CTRL_RIGHT:     return UCKeys::RightCtrl;
            case AKEYCODE_ALT_LEFT:       return UCKeys::LeftAlt;
            case AKEYCODE_ALT_RIGHT:      return UCKeys::RightAlt;
            case AKEYCODE_META_LEFT:      return UCKeys::LeftMeta;
            case AKEYCODE_META_RIGHT:     return UCKeys::RightMeta;

            case AKEYCODE_SEMICOLON:      return UCKeys::Semicolon;
            case AKEYCODE_EQUALS:         return UCKeys::Equal;
            case AKEYCODE_COMMA:          return UCKeys::Comma;
            case AKEYCODE_MINUS:          return UCKeys::Minus;
            case AKEYCODE_PERIOD:         return UCKeys::Period;
            case AKEYCODE_SLASH:          return UCKeys::Slash;
            case AKEYCODE_GRAVE:          return UCKeys::Grave;
            case AKEYCODE_LEFT_BRACKET:   return UCKeys::LeftBracket;
            case AKEYCODE_BACKSLASH:      return UCKeys::Backslash;
            case AKEYCODE_RIGHT_BRACKET:  return UCKeys::RightBracket;
            case AKEYCODE_APOSTROPHE:     return UCKeys::Quote;

            case AKEYCODE_NUM_LOCK:       return UCKeys::NumLock;
            case AKEYCODE_NUMPAD_DIVIDE:  return UCKeys::NumPadDivide;
            case AKEYCODE_NUMPAD_MULTIPLY:return UCKeys::NumPadMultiply;
            case AKEYCODE_NUMPAD_SUBTRACT:return UCKeys::NumPadMinus;
            case AKEYCODE_NUMPAD_ADD:     return UCKeys::NumPadPlus;
            case AKEYCODE_NUMPAD_DOT:     return UCKeys::NumPadDecimal;
            case AKEYCODE_NUMPAD_ENTER:   return UCKeys::NumPadEnter;

            case AKEYCODE_CAPS_LOCK:      return UCKeys::CapsLock;
            case AKEYCODE_SCROLL_LOCK:    return UCKeys::ScrollLock;
            case AKEYCODE_BREAK:          return UCKeys::Pause;
            case AKEYCODE_SYSRQ:          return UCKeys::PrintScreen;
            case AKEYCODE_MENU:           return UCKeys::Menu;

            case AKEYCODE_VOLUME_UP:      return UCKeys::VolumeUp;
            case AKEYCODE_VOLUME_DOWN:    return UCKeys::VolumeDown;
            case AKEYCODE_VOLUME_MUTE:    return UCKeys::VolumeMute;
            case AKEYCODE_MEDIA_PLAY_PAUSE: return UCKeys::MediaPlay;
            case AKEYCODE_MEDIA_STOP:     return UCKeys::MediaStop;
            case AKEYCODE_MEDIA_PREVIOUS: return UCKeys::MediaPrevious;
            case AKEYCODE_MEDIA_NEXT:     return UCKeys::MediaNext;

            default:                      return UCKeys::Unknown;
        }
    }

    char UltraCanvasAndroidApplication::DeriveAsciiCharacter(UCKeys key, bool shift) {
        if (key >= UCKeys::A && key <= UCKeys::Z) {
            return shift ? static_cast<char>(key)
                         : static_cast<char>(key - UCKeys::A + 'a');
        }
        if (key >= UCKeys::Key0 && key <= UCKeys::Key9) {
            if (!shift) return static_cast<char>(key);
            static const char shifted[] = ")!@#$%^&*(";
            return shifted[key - UCKeys::Key0];
        }
        if (key >= UCKeys::NumPad0 && key <= UCKeys::NumPad9) {
            return static_cast<char>('0' + (key - UCKeys::NumPad0));
        }
        switch (key) {
            case UCKeys::Space:          return ' ';
            case UCKeys::Return:         return '\r';
            case UCKeys::Tab:            return '\t';
            case UCKeys::Semicolon:      return shift ? ':' : ';';
            case UCKeys::Equal:          return shift ? '+' : '=';
            case UCKeys::Comma:          return shift ? '<' : ',';
            case UCKeys::Minus:          return shift ? '_' : '-';
            case UCKeys::Period:         return shift ? '>' : '.';
            case UCKeys::Slash:          return shift ? '?' : '/';
            case UCKeys::Grave:          return shift ? '~' : '`';
            case UCKeys::LeftBracket:    return shift ? '{' : '[';
            case UCKeys::Backslash:      return shift ? '|' : '\\';
            case UCKeys::RightBracket:   return shift ? '}' : ']';
            case UCKeys::Quote:          return shift ? '"' : '\'';
            case UCKeys::NumPadDivide:   return '/';
            case UCKeys::NumPadMultiply: return '*';
            case UCKeys::NumPadMinus:    return '-';
            case UCKeys::NumPadPlus:     return '+';
            case UCKeys::NumPadDecimal:  return '.';
            case UCKeys::NumPadEnter:    return '\r';
            default:                     return 0;
        }
    }

    // ===== HOST APPEARANCE =====
    //   dark          the configuration's night mode
    //   text scale    the configuration's fontScale: Settings, Display, Font size
    //   fonts         the bundled families (DetectSystemFontStyleNative); their
    //                 12 points are the 16 sp Android sets its own texts in
    // Both arrive again as APP_CMD_CONFIG_CHANGED where the manifest's
    // configChanges names them (uiMode, fontScale); otherwise Android starts
    // the activity anew.

    static double AndroidFontScale() {
        JNIEnv* env = AndroidJni::GetEnv();
        jobject activity = AndroidJni::GetActivity();
        if (!env || !activity || env->PushLocalFrame(8) != 0) return 1.0;
        double scale = 1.0;
        // Context.getResources().getConfiguration().fontScale
        jmethodID getResources = env->GetMethodID(env->GetObjectClass(activity), "getResources",
                                                  "()Landroid/content/res/Resources;");
        jobject resources = getResources ? env->CallObjectMethod(activity, getResources) : nullptr;
        if (resources && !env->ExceptionCheck()) {
            jmethodID getConfiguration = env->GetMethodID(env->GetObjectClass(resources), "getConfiguration",
                                                          "()Landroid/content/res/Configuration;");
            jobject configuration = getConfiguration ? env->CallObjectMethod(resources, getConfiguration) : nullptr;
            if (configuration && !env->ExceptionCheck()) {
                jfieldID fontScale = env->GetFieldID(env->GetObjectClass(configuration), "fontScale", "F");
                if (fontScale) scale = env->GetFloatField(configuration, fontScale);
            }
        }
        if (AndroidJni::ClearException(env, "fontScale")) scale = 1.0;
        env->PopLocalFrame(nullptr);
        // Android's own range is 0.85 to 2; a maker's may be wider.
        return scale >= 0.5 && scale <= 3.0 ? scale : 1.0;
    }

    HostAppearance UltraCanvasAndroidApplication::DetectHostAppearanceNative() {
        HostAppearance host = UltraCanvasApplicationBase::DetectHostAppearanceNative();
        host.source = "android-configuration";
        android_app* app = GetAndroidApp();
        if (app && app->config) host.dark = AConfiguration_getUiModeNight(app->config) == ACONFIGURATION_UI_MODE_NIGHT_YES;
        host.textScale = AndroidFontScale();
        return host;
    }

    // ===== FONTS =====

    FontStyle UltraCanvasAndroidApplication::DetectSystemFontStyleNative() {
        FontStyle result;
        result.fontFamily = "Roboto";
        result.fontSize = 12.0;
        return result;
    }

    FontStyle UltraCanvasAndroidApplication::DetectMonospacedFontStyleNative() {
        FontStyle result;
        result.fontFamily = "Droid Sans Mono";
        result.fontSize = 12.0;
        return result;
    }

    // The bundled fonts for Pango, the Android way - the one registration an
    // application's start (LoadBundledFontsNative) and a tool without one
    // (RegisterBundledFontsWithoutApplication) both make. The same FontConfig
    // registration as the Linux backend: the bundled fonts as app fonts and a
    // FreeType-backed Pango font map.
    int RegisterPlatformBundledFonts(int systemFontsWaitMs) {
        (void)systemFontsWaitMs;   // no system font scan on Android
        FcConfig* cfg = FcConfigGetCurrent();
        if (!cfg) {
            debugOutput << "UltraCanvas Android: FcConfigGetCurrent() returned null; "
                           "bundled fonts not registered" << std::endl;
            return 0;
        }
        int registered = 0;

        const std::string dir = GetBundledFontsDir();
        for (size_t i = 0; i < kEmbeddedAllFontsCount; ++i) {
            std::string path = dir + kEmbeddedAllFonts[i];
            if (!std::filesystem::exists(path)) {
                debugOutput << "UltraCanvas: bundled font missing: " << path << std::endl;
                continue;
            }
            if (!FcConfigAppFontAddFile(cfg,
                    reinterpret_cast<const FcChar8*>(path.c_str()))) {
                debugOutput << "UltraCanvas: FcConfigAppFontAddFile failed for " << path << std::endl;
            } else {
                ++registered;
            }
        }
        // The emoji font the emoji setting picks, and its rule.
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

    void UltraCanvasAndroidApplication::LoadBundledFontsNative() {
        RegisterPlatformBundledFonts(0);
    }

    bool UltraCanvasAndroidApplication::RegisterFontFileNative(const std::string& fontFilePath) {
        // An application font: added to this process's FcConfig only, so
        // nothing is installed for the user or for other applications.
        FcConfig* cfg = FcConfigGetCurrent();
        if (!cfg) {
            debugOutput << "UltraCanvas: RegisterFontFileNative: no current "
                           "fontconfig config" << std::endl;
            return false;
        }
        if (!FcConfigAppFontAddFile(
                cfg, reinterpret_cast<const FcChar8*>(fontFilePath.c_str()))) {
            debugOutput << "UltraCanvas: FcConfigAppFontAddFile failed for "
                        << fontFilePath << std::endl;
            return false;
        }
        return true;
    }

} // namespace UltraCanvas

// UltraCanvasActivity: the files another app opened with this one or shared
// with it, copied into the cache; their paths, one a line. Runs on a Java
// thread, at a start before android_main has made the application.
extern "C" JNIEXPORT void JNICALL
Java_org_ultraos_ultracanvas_UltraCanvasActivity_nativeOnOpenFiles(JNIEnv* env, jclass, jstring paths) {
    UltraCanvas::UltraCanvasApplicationBase::DeliverOpenFiles(
            UltraCanvas::AndroidJni::SplitLines(UltraCanvas::AndroidJni::ToStdString(env, paths)));
}
