// include/UltraCanvasBaseApplication.h
// Main UltraCanvas Framework Entry Point - Unified System
// Version: 1.28.0 - onDisplayLost: the last call before a program ends because its display server is gone
// Version: 1.27.0 - RequestExitFromSignal wakes a loop that waits, and a second signal ends a program that
//                  no longer reacts
// Version: 1.26.0 - WindowDecoratedBy: whose title bar a window is, so a modal window's is not blocked
// Version: 1.25.0 - the views the pointer enters and leaves are drawn again (RedrawPointedViews); another
//                  shape of the theme lays the windows out again
// Version: 1.24.0 - SetOpenFilesHandler / DeliverOpenFiles: the files another app opens with this one or
//                  shares with it (Android, iOS)
// Version: 1.23.0 - DispatchMeasuredWheel: a wheel event that measured its travel goes to the
//                  elements that take travel as it is, to the others as whole steps
// Version: 1.22.1 - EndTouchPressForGesture: a second finger ends the first one's press, no click;
//                  IsTouchHeld: a finger's hold that an element took is still down
// Version: 1.22.0 - ShowEditMenuNative: the platform's own Cut / Copy / Paste menu for a text element
//                  (iOS); TouchDragSlop: how far a finger moves before its press is a drag
// Version: 1.21.0 - press and hold: a finger resting on one spot gets what a right click gets there
//                  (a context menu), and the press it ended clicks nothing (TouchHoldFired)
// Version: 1.20.0 - finger-drag scrolling: a press a finger made that drags over a scroll view
//                  scrolls it, and flings on when let go (HandleTouchScroll)
// Version: 1.19.2 - GetInstalledFontFamilies on the installed fonts' catalogue's enumeration
//                  (UltraCanvasInstalledFonts.h)
// Version: 1.19.1 - iOS: the UIKit backend in OS/iOS; fontconfig paths compiled for iOS too
// Version: 1.20.0 - the application's own look (GetAppLook / SetAppLook): light or dark for this
//                  application alone, kept in Appearance.<App>.conf and applied over the host
// Version: 1.19.0 - Appearance.conf over the host, the settings watcher (a change reaches a running application)
// Version: 1.18.0 - under FollowHost, Light and Dark the elements follow the theme by default
// Version: 1.17.0 - the theme policy (SetThemePolicy / SetThemeProvider): the theme built
//                  from the host at start and on every host change, a window's ground from it
// Version: 1.16.0 - GetHostAppearance: the desktop's look (dark, contrast, accent, fonts,
//                  text scale) from the platform, refreshed on its change event, the
//                  ULTRACANVAS_HOST_APPEARANCE override; the system fonts served from it
// Version: 1.15.0 - SetSystemFontStyle / SetDefaultMonospacedFontStyle pin the system fonts
// Version: 1.14.0 - UltraCanvasApplication is the Wayland backend under ULTRACANVAS_DISPLAY_WAYLAND
// Version: 1.13.0 - RunAfterMainLoop(): the platform's step once the main loop has ended
// Version: 1.12.0 - GenerateBitmapScalingConfig: fontconfig's bitmap-font scaling rules
// Version: 1.12.0 - DestroyWindows(), so a window is destroyed while its application lives
// Version: 1.11.0 - CloseAllWindows(), and ULTRACANVAS_CLOSE_AFTER_MS for a test that must end
// Version: 1.10.0 - GenerateFontAliasConfig: the generic family aliases as a fontconfig document
// Version: 1.9.0 - ClosingEndsApplication: whether a window's close ends Run()
// Version: 1.8.1 - IsKeyPressed checks the key code against the table (KeyStateCount)
// Version: 1.8.0 - keys aimed at a blocked window go to the modal
// Version: 1.7.0 - a theme change reaches every window
// Version: 1.6.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_BASE_APPLICATION_H
#define ULTRACANVAS_BASE_APPLICATION_H

#include "UltraCanvasNativeHandle.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasTimer.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasFocusHistory.h"
#include "UltraCanvasHostAppearance.h"
#include <atomic>
#include <vector>
#include <algorithm>
#include <functional>
#include <iostream>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <queue>
#include <optional>
#include <mutex>
#include <condition_variable>
#include <cstdint>

namespace UltraCanvas {
    class UltraCanvasWindowBase;
    class UltraCanvasSettingsWatcher;

    // The bundled fonts' file names (the Ubuntu and Ubuntu Mono families), in
    // GetBundledFontsDir(). Defined in UltraCanvasApplication.cpp.
    extern const char* const kEmbeddedAllFonts[];
    extern const size_t kEmbeddedAllFontsCount;
    extern const char* const kEmbeddedMonoFonts[];
    extern const size_t kEmbeddedMonoFontsCount;

    // The folder of the fonts the framework ships: media/fonts/ in the
    // resources dir (GetResourcesDir), absolute and ending in a separator, so
    // a name from kEmbeddedAllFonts appends to it as it is.
    std::string GetBundledFontsDir();

#if !defined(__APPLE__) || defined(ULTRACANVAS_IOS)
    // The platform's generic family aliases - "sans-serif", "sans", "serif",
    // "monospace" and Pango's "emoji" onto real families - as a <fontconfig>
    // document of <alias> elements alone. The fonts.conf the framework writes
    // where the system has none carries the same aliases; a configuration
    // made another way loads this into it (FcConfigParseAndLoadFromMemory).
    std::string GenerateFontAliasConfig();
    // fontconfig's bitmap-font scaling (its 10-scale-bitmap-fonts.conf) as a
    // <fontconfig> document: a bitmap font - the colour emoji fonts among
    // them - is scaled to the size asked for instead of drawn at its
    // bitmaps' size. The generated fonts.conf carries it on Windows and
    // Android; a config made another way without a conf.d loads this.
    std::string GenerateBitmapScalingConfig();
#endif

#if defined(_WIN32) || defined(_WIN64)
    // The Windows font folders - the system's (%SystemRoot%\Fonts) and the
    // user's (%LOCALAPPDATA%\Microsoft\Windows\Fonts) - and fontconfig's
    // cache folder as a <fontconfig> document of <dir> and <cachedir>
    // elements, by path. fontconfig's own keywords for them (WINDOWSFONTDIR,
    // WINDOWSUSERFONTDIR, LOCAL_APPDATA_FONTCONFIG_CACHE) depend on how the
    // fontconfig at hand resolves them in a config read from memory, and one
    // it cannot resolve fails the whole document - the system fonts were
    // then never loaded. A keyword stands in only where the path is unknown.
    std::string GenerateWindowsFontFoldersConfig();
    // The system font folder's path with forward slashes ("C:/WINDOWS/fonts"),
    // "" when %SystemRoot% is not set.
    std::string GetWindowsFontsFolder();
#endif

    // Every font family this process can set text in: the fonts installed on
    // the system (TrueType, OpenType, Type 1, ...) with the bundled ones and
    // any added with RegisterFontFile, as the text engine sees them (Pango:
    // fontconfig on Linux and Windows, CoreText on macOS). Scalable families
    // only - a family that has bitmaps alone cannot be drawn at any size -
    // sorted regardless of case, each name once, with the engine's generic
    // names ("Sans", "Serif", "Monospace") and without the families font
    // lists hide (IsHiddenFontFamilyName: Windows' '@' vertical families,
    // macOS' '.' private ones). Asked afresh on every call, so a font
    // installed meanwhile is in it. The names of the same enumeration as
    // GetInstalledFontCatalogue (UltraCanvasInstalledFonts.h), which has each
    // family's styles and formats too - what a font list wants.
    std::vector<std::string> GetInstalledFontFamilies();

    // Pins hinting / antialias / autohint / lcdfilter defaults for the bundled
    // DejaVu families so system fontconfig (which differs between MSYS2 and
    // Linux distros) cannot change how the framework's text looks. Pass the
    // current FcConfig* as void* to keep this header free of fontconfig.h;
    // implemented on Linux + Windows, no-op elsewhere. Returns true on success.
//    bool LoadDejaVuFcRules(void* fcConfig);

    // Makes sure fontconfig has a config file to load before it is first used.
    // Packaged builds ship no fonts.conf (notably the MSYS2-produced Windows
    // ZIP), and fontconfig then prints
    //     Fontconfig error: Cannot load default config file: No such file: (null)
    // on stderr and initialises with no font directory at all. If no config is
    // reachable (FONTCONFIG_FILE, FONTCONFIG_PATH, or the platform's built-in
    // location), this writes a minimal one — bundled fonts directory, system
    // font directories, a cache directory and the generic family aliases — into
    // the user's cache/appdata directory and points FONTCONFIG_FILE at it. It
    // carries no rendering rules, so text looks the same as on a system that
    // has its own fonts.conf. No-op on macOS (CoreText) and whenever a usable
    // config already exists, so a normal Linux desktop is unaffected. Called
    // first thing by UltraCanvasApplicationBase::Initialize().
    //
    // On Windows that config names C:\Windows\Fonts and the user's font
    // folder, and with a cold font cache - the first start on a computer, or
    // after Windows changed its fonts - fontconfig opens every font file in
    // them before the first text can be laid out: many seconds in which no
    // window could appear. So there, when the bundled fonts are present,
    // fontconfig starts with them alone (fonts-startup.conf) and the system
    // fonts are scanned on a thread of their own (fonts.conf, the full set);
    // see AdoptSystemFontsWithin.
    void SetupBundledFontconfig();

    // The system fonts' scan that SetupBundledFontconfig started, called by
    // the platform's LoadBundledFontsNative: waits up to `waitMs` for it and,
    // when it has ended, makes the full set the current one and returns true
    // - with a warm font cache the scan ends well within the wait and the
    // application starts exactly as it did with one config. False while the
    // scan still runs: the application starts with the bundled fonts, and
    // when the scan ends every window is switched to the full set on the UI
    // thread (fonts, Pango's font map, the text caches, a new layout).
    // True wherever no scan was started (every other platform, a system
    // fonts.conf, no bundled fonts).
    bool AdoptSystemFontsWithin(int waitMs);

    // How the system fonts' background scan went, for a start-up report.
    struct SystemFontScanStatus {
        bool   started = false;         // a scan was started (Windows, generated config)
        bool   finished = false;        // it has ended
        bool   succeeded = false;       // ... with a usable font set
        bool   adoptedAtStart = false;  // its set was current before the first window
        double ms = 0;                  // how long it took, once finished
    };
    SystemFontScanStatus GetSystemFontScanStatus();

    // Called on the UI thread after the windows were switched to the system
    // fonts that a scan still running at the start brought later (not when
    // they were adopted at the start). For a start-up trace.
    void SetSystemFontsSwitchedHandler(std::function<void(const SystemFontScanStatus&)> handler);

    // Tells the text stack that the set of available fonts just changed.
    // A font file added after start-up is invisible to Pango until this is
    // called: on the fontconfig platforms the FontSet has to be rebuilt and
    // the default font map told its configuration moved, and on macOS the
    // CoreText-backed map enumerates the installed families once when it is
    // created, so the default is dropped and rebuilt on next use. Called for
    // you by UltraCanvasApplicationBase::RegisterFontFile(); call it directly
    // only after registering a font behind the framework's back.
    void RefreshFontConfiguration();

    // Goes up each time the fonts the text engine knows change: a font file
    // was registered (RefreshFontConfiguration), or the system fonts that a
    // scan still running at the start brought later were switched to
    // (Windows). A list of the installed families (GetInstalledFontFamilies)
    // made at another count is out of date - a font list made with the
    // window held the bundled fonts alone after a start with a cold font
    // cache. The windows are laid out again after such a change, so an
    // element holding a list compares the count in InvalidateLayout().
    unsigned long GetFontSetGeneration();

    // The bundled fonts (kEmbeddedAllFonts in GetBundledFontsDir) made
    // available to the text engine, the platform's one way - defined once
    // per platform in OS/<Platform>: fontconfig on Linux, the BSDs, Android
    // and in the browser; CoreText, for this process only, on macOS; on
    // Windows fontconfig and GDI, with the Windows font folders, the generic
    // aliases and a fontconfig-backed Pango font map. An application's start
    // calls it (LoadBundledFontsNative), and so does
    // RegisterBundledFontsWithoutApplication. `systemFontsWaitMs` is how long
    // Windows waits for its system fonts' scan (AdoptSystemFontsWithin);
    // elsewhere it is not read. Returns how many font files were registered.
    int RegisterPlatformBundledFonts(int systemFontsWaitMs);

    // What an application's start does for text, in a program that has no
    // UltraCanvasApplication - a command-line tool that draws text, as the
    // `videofx` tool draws titles - so it sets text in the fonts, and with the
    // system fonts, the applications do: the generated fonts.conf where the
    // system has none (SetupBundledFontconfig), then the platform's
    // registration (RegisterPlatformBundledFonts) on every platform, macOS
    // included. A tool has no windows to switch to the system fonts later, so
    // on Windows it waits for their scan to end. Call it once, first thing,
    // and only without an application. Returns how many bundled font files
    // were registered.
    int RegisterBundledFontsWithoutApplication();

    // Watches a file descriptor from within the UltraCanvas event loop. Added so a
    // host integration (e.g. Ladybird's IPC to its WebContent process) can have its
    // sockets serviced by the same wait the toolkit already runs, instead of needing
    // a second event loop. Registered via UltraCanvasApplicationBase::AddFdWatch().
    enum class FdWatchType { Read, Write };
    using FdWatchId = std::uint64_t;

    // One step of UltraCanvasApplicationBase::Initialize() and how long it
    // took (see GetStartupTimings).
    struct StartupStageTiming {
        std::string stage;
        double ms = 0;
    };

    class UltraCanvasApplicationBase {
    friend UltraCanvasWindowBase;
    protected:
        bool volatile running = false;
        bool displayLost = false;      // NotifyDisplayLost has run
        bool volatile initialized = false;
        std::string appName;
        std::string defaultWindowIconPath;
        std::vector<StartupStageTiming> startupTimings;

        std::deque<UCEvent> eventQueue;
        std::mutex eventQueueMutex;
        std::condition_variable eventCondition;

        // Timer system
        std::vector<UltraCanvasTimer> timers_;
        mutable std::mutex timersMutex_;
        TimerId nextTimerId_ = 1;

        // PostToUIThread queue. Background threads push functions here and
        // call WakeUpEventLoop(); the main loop drains them via
        // ProcessPostedTasks() each iteration.
        std::vector<std::function<void()>> postedTasks_;
        std::mutex                         postedTasksMutex_;

        std::function<void(const std::vector<std::string>&)> openFilesHandler_;
        void HandOverOpenFiles();

        // File-descriptor watches (see FdWatchType). Registered via AddFdWatch();
        // the platform event loop folds these fds into its native wait primitive
        // (Linux: the select() in CollectAndProcessNativeEvents) and calls
        // FireFdWatch() for each fd that became ready.
        struct FdWatch { FdWatchId id; int fd; FdWatchType type; std::function<void()> callback; };
        std::vector<FdWatch> fdWatches_;
        mutable std::mutex   fdWatchesMutex_;
        FdWatchId            nextFdWatchId_ = 1;
        // (fd,type,id) view used by platform loops to build the wait set without
        // copying callbacks; FireFdWatch() runs the callback for a ready watch.
        struct FdWatchKey { FdWatchId id; int fd; FdWatchType type; };
        std::vector<FdWatchKey> SnapshotFdWatchKeys() const;
        void FireFdWatch(FdWatchId id);

        std::vector<std::shared_ptr<UltraCanvasWindowBase>> windows;
        int themeHandler = 0;   // UltraCanvasTheme change handler, installed by Initialize
        ThemeShape laidOutShape_;   // the theme's shape the windows are laid out with
        // Scrollbars that show only while their view is pointed at
        // (ThemeScrollbar::alwaysShown false): draws the views again that the
        // pointer went out of or into. Nothing where bars always show.
        void RedrawPointedViews(UltraCanvasUIElement* left, UltraCanvasUIElement* entered);
        std::vector<std::weak_ptr<UltraCanvasWindowBase>> activeModalWindows;

        // Non-owning references to transient UI state. Stored as weak_ptr so a
        // destroyed window/element simply lock()s to nullptr instead of dangling.
        std::weak_ptr<UltraCanvasWindowBase> focusedWindow;

        // Window focus history in most-recently-used order (front = current).
        // Maintained by SetFocusedWindowInternal(); drives JumpToLastWindow().
        UCWeakMRUList<UltraCanvasWindowBase> windowFocusHistory;

        // "Jump to last window" trigger bindings. Disabled until an app calls
        // SetJumpToLastWindowKey() / SetJumpToLastWindowMouseButton().
        bool jumpLastWindowKeyEnabled = false;
        UCKeys jumpLastWindowKey = UCKeys::Unknown;
        bool jumpLastWindowKeyCtrl = false;
        bool jumpLastWindowKeyShift = false;
        bool jumpLastWindowKeyAlt = false;
        bool jumpLastWindowKeyMeta = false;
        UCMouseButton jumpLastWindowMouseButton = UCMouseButton::NoneButton;

        // raw pointers used instead weak_ptr because when element created without using make_shared()
        // (make_unique() or raw new()) then weak_ptr is null
        UltraCanvasUIElement* hoveredElement = nullptr;
        UltraCanvasUIElement* capturedElement = nullptr;

        std::vector<std::function<bool(const UCEvent&)>> globalEventHandlers;
        std::function<void()> eventLoopCallback;

        // ===== TOUCH GESTURE RECOGNITION =====
        // Backends deliver raw per-finger touches; turning two of them into a
        // pinch/rotate is pure geometry, so it lives here rather than in each
        // backend - every touch platform gets it from one implementation.
        struct TouchPoint {
            int pointerId = 0;
            Point2Di position;
        };
        std::vector<TouchPoint> activeTouches;
        bool gestureActive = false;          // two fingers down and moving
        double gestureBaseDistance = 0.0;    // finger separation when it began
        double gestureBaseAngle = 0.0;       // finger angle when it began
        std::weak_ptr<UltraCanvasWindowBase> gestureWindow;

        // Fold a raw touch event into the recogniser and, once two fingers are
        // moving, dispatch the resulting PinchZoom. Called for TouchStart /
        // TouchMove / TouchEnd only; PinchZoom itself never re-enters.
        void UpdateTouchGesture(const UCEvent& touchEvent);
        void ResetTouchGesture();

        // ===== FINGER-DRAG SCROLLING =====
        // A press a finger made (UCEvent::fromTouch) that drags past a few
        // points over a scroll view scrolls it, and a release while moving
        // flings it on (UltraCanvasUIElement::ScrollByTouch has the rules).
        // Raw pointers, as hoveredElement: CleanupElementReferences and
        // CleanupWindowReferences clear them.
        struct TouchScrollState {
            bool tracking = false;    // a finger's press is down, and may turn into a scroll
            bool scrolling = false;   // it did: its moves go to `scroller`
            bool swallow = false;     // the press stopped a fling, which is all it does
            UltraCanvasWindowBase* window = nullptr;
            UltraCanvasUIElement* pressed = nullptr;    // what the press landed on
            Point2Df pressedAt;                         // ... and where it was in the window then
            UltraCanvasUIElement* scroller = nullptr;
            Point2Di start;
            Point2Di last;
            // The finger's latest positions, for its speed when it lets go.
            std::deque<std::pair<std::chrono::steady_clock::time_point, Point2Di>> samples;
        };
        TouchScrollState touchScroll;
        // The whole steps in the measured wheel travel, one count per axis
        UltraCanvasWheelSteps wheelStepsVertical;
        UltraCanvasWheelSteps wheelStepsHorizontal;
        struct TouchFlingState {
            TimerId timer = InvalidTimerId;
            UltraCanvasUIElement* scroller = nullptr;
            float vx = 0.0f, vy = 0.0f;         // the finger's direction, points per second
            float restX = 0.0f, restY = 0.0f;   // movement under a point, not delivered yet
            std::chrono::steady_clock::time_point lastTick;
        };
        TouchFlingState touchFling;
        bool endingTouchPress = false;   // EndTouchPress's own release is going out

        // ===== PRESS AND HOLD =====
        // A finger that rests on one spot for a moment asks for what a right
        // click gives there - a context menu, as on every touch platform. The
        // element under it gets a right press; when one takes it, the finger's
        // own press is ended where nothing can be clicked, and the rest of the
        // gesture (its moves, its release) goes nowhere, so lifting the finger
        // neither clicks what was held nor picks from the menu that opened.
        // When nothing takes it, the press goes on and its release clicks. The
        // hold is the pressed element's wherever it is by then: a field at the
        // bottom of a phone's screen moves up as its press raises the keyboard.
        TimerId touchHoldTimer = InvalidTimerId;
        bool touchHeld = false;              // a hold was taken: the gesture is spent
        bool touchHoldDispatching = false;   // the hold's own right press is going out
        void StartTouchHold();
        void CancelTouchHold();
        void TouchHoldFired();

        // Called by DispatchEvent for every mouse event: true when the
        // gesture took it (a move of a scroll, its release, a press that
        // stopped a fling), which then goes nowhere else.
        bool HandleTouchScroll(const UCEvent& event, UltraCanvasWindowBase* window);
        // The press a drag turned into a scroll, ended where nothing can be
        // clicked: a release far outside, to the element holding the mouse
        // or the one pressed; the hover is left.
        void EndTouchPress(UltraCanvasWindowBase* window);
        // The same, released at `at` with `fingers` down (UCEvent::touchPointCount).
        void EndTouchPress(UltraCanvasWindowBase* window, const Point2Di& at, int fingers);
        // A second finger landed: the first one's press ends where nothing
        // can be clicked - but what a finger drags (ClaimsTouchDrag, or an
        // element holding the mouse in a drag) is let go where that finger is.
        void EndTouchPressForGesture(UltraCanvasWindowBase* window, int fingers);
        // The innermost element under `start` that scrolls with a drag of
        // (dx, dy), or none - also when an element on the way claims it.
        UltraCanvasUIElement* FindTouchScroller(UltraCanvasWindowBase* window, const Point2Di& start,
                                                int dx, int dy);
        void StartTouchFling(UltraCanvasUIElement* scroller, float vx, float vy);
        bool StopTouchFling();   // whether one was running
        void TouchFlingTick();

        UCMouseButton capturedMouseButtonDown = UCMouseButton::NoneButton;
        UCEvent currentEvent;
        std::chrono::steady_clock::time_point lastClickTime;
        const float DOUBLE_CLICK_TIME = 0;
        const int DOUBLE_CLICK_DISTANCE = 0;

        // The system fonts pinned by SetSystemFontStyle / SetDefaultMonospacedFontStyle;
        // unpinned, they are the host appearance's.
        std::optional<FontStyle> cachedSystemFontStyle_;
        std::optional<FontStyle> cachedMonospacedFontStyle_;

        // The host's look, read on the first GetHostAppearance and again by
        // RefreshHostAppearance; the handlers hear a change.
        std::optional<HostAppearance> hostAppearance_;
        // The theme policy (UltraCanvasTheme.h): what ApplyThemePolicy builds,
        // the provider an Own application gave, and the name of the theme
        // the policy set last - a current theme of another name means the
        // application set its own, which the policy then leaves alone.
        ThemePolicy themePolicy_ = ThemePolicy::FollowHost;
        std::function<UltraCanvasTheme(const HostAppearance&)> themeProvider_;
        std::string policyThemeName_;
        bool themePolicyApplied_ = false;
        std::atomic<bool> hostAppearanceRefreshPending_{false};
        std::vector<std::pair<int, std::function<void(const HostAppearance&)>>> hostAppearanceHandlers_;
        // The shared settings files as live settings (UltraCanvasSettingsWatcher.h):
        // Appearance.conf re-reads the host appearance. Started by Initialize
        // after the theme; a timer polls it where the build has no native watch.
        std::shared_ptr<UltraCanvasSettingsWatcher> settingsWatcher_;
        TimerId settingsPollTimer_ = InvalidTimerId;
        void StartSettingsWatcher();
        void StopSettingsWatcher();
        int nextHostAppearanceHandlerId_ = 1;
        // The look SetAppLook chose when its file could not be written
        // ("light" or "dark"): applied over the host for this run. Empty
        // when the file holds the choice.
        std::string unsavedAppLook_;
        HostAppearance ReadHostAppearanceWithSettings();

        // Font files handed to RegisterFontFile(), by resolved path, so a
        // second call for the same file does not register it twice.
        mutable std::mutex registeredFontsMutex_;
        std::vector<std::string> registeredFontFiles_;

        // Keyboard state: one entry per key code below KeyStateCount. The
        // platforms make a UCKeys out of any key code they are given, so every
        // index into it is checked against the bound, not trusted.
        static constexpr int KeyStateCount = 256;
        bool keyStates[KeyStateCount];
        bool shiftHeld = false;
        bool ctrlHeld = false;
        bool altHeld = false;
        bool metaHeld = false;

    public:
        UltraCanvasApplicationBase();
        virtual ~UltraCanvasApplicationBase();

        // Returns the currently-running application instance (the one most
        // recently constructed). UltraCanvas assumes a single-application
        // process; this accessor lets callbacks running off the main thread
        // (e.g. libcurl workers, std::thread, plug-in pumps) reach
        // PostToUIThread without threading the pointer through every layer.
        static UltraCanvasApplicationBase* GetCurrent();

        // Schedules `task` to run on the main / UI thread the next time the
        // event loop iterates. Safe to call from any thread, including a
        // libcurl async worker (UltraNet_HttpRequestAsync callback) or any
        // std::thread the app spawns. The call is non-blocking; the task
        // runs after the loop wakes (WakeUpEventLoop is signalled here too).
        // A null `task` is silently ignored.
        void PostToUIThread(std::function<void()> task);

        // ===== FILES FROM ANOTHER APP =====
        // A phone starts an application with no command line: a file reaches
        // it when another app opens it with this one or shares it with it
        // (Android's ACTION_VIEW and ACTION_SEND, iOS's "Open in"), at the
        // start as well as while it runs. The handler is given the files on
        // the UI thread: UTF-8 paths of copies in the application's own
        // storage, which it may read at any time. Files that arrive before
        // there is a handler wait for it. Which kinds of file an application
        // is offered for is in its package - the intent filters of its
        // AndroidManifest.xml, CFBundleDocumentTypes in its Info.plist. On a
        // desktop the files are on the command line, and nothing calls this.
        using OpenFilesHandler = std::function<void(const std::vector<std::string>& paths)>;
        void SetOpenFilesHandler(OpenFilesHandler handler);
        // For the platform's half: the files that have arrived. Any thread,
        // also before the application is there.
        static void DeliverOpenFiles(std::vector<std::string> paths);

        void RegisterWindow(const std::shared_ptr<UltraCanvasWindowBase>& window);
        bool IsWindowRegistered(UltraCanvasWindowBase* window);
        void UnregisterWindow(UltraCanvasWindowBase* window);

        // Modal window management
        // True when the event is swallowed; a key aimed at a blocked window is
        // redirected to the modal (targetWindow changed) and not swallowed
        bool HandleModalWindowEvents(const UCEvent& event, UltraCanvasWindow*& targetWindow);
        // The window `window` is the title bar of, where title bars are
        // windows of their own (an embedded window manager's:
        // UltraCanvasEmbeddedWindowFrame); nullptr for any other window. A
        // modal window's title bar is part of it: presses on it are not
        // blocked. The backend that makes the title bars answers.
        virtual UltraCanvasWindowBase* WindowDecoratedBy(UltraCanvasWindowBase* window) {
            (void)window;
            return nullptr;
        }
        bool HasActiveModalWindow();
        UltraCanvasWindowBase* GetCurrentModalWindow();
        void RegisterModalWindow(const std::shared_ptr<UltraCanvasWindowBase>& window);
        void UnregisterModalWindow(UltraCanvasWindowBase* window);

        // Close every window whose config parentWindow is `parent` (recursively,
        // via each child's own PerformClose). Called when a window closes so its
        // transient children (dialogs, modal popups) cannot outlive it — an
        // orphaned modal child would keep swallowing the whole application's
        // input while its parent is already gone.
        void CloseChildWindows(UltraCanvasWindowBase* parent);

        // Whether closing `window` leaves the application without a window, so
        // that Run() returns and the process ends: every other window is
        // already closing, or is a child of `window` (its config parentWindow,
        // at any depth), which CloseChildWindows takes down with it. An
        // application that has something to lose by quitting - an upload still
        // running - asks in that window's onWindowClosing when this is true,
        // and lets any other window close as it always did.
        bool ClosingEndsApplication(UltraCanvasWindowBase* window);

        void ProcessEvents();
        bool PopEvent(UCEvent& event);
        void PushEvent(const UCEvent& event);
        void WaitForEvents(int timeoutMs);

        void DispatchEvent(const UCEvent& event);
        bool DispatchEventToElement(UltraCanvasUIElement* elem, UCEvent event);

        bool HandleEventWithBubbling(UltraCanvasUIElement* elem, const UCEvent &event);
        // A wheel event that measured its travel (UCEvent::wheelNotches), for
        // the element under the pointer and the ones around it: each is
        // offered the travel (OnWheelTravel) and, when `steps` - the whole
        // steps the travel has completed - is not 0, a MouseWheel event with
        // those steps. See UltraCanvasUIElement::OnWheelTravel.
        bool DispatchMeasuredWheel(UltraCanvasUIElement* elem, const UCEvent& event, int steps);
        bool DispatchWheelTravelToElement(UltraCanvasUIElement* elem, UCEvent event);
        void RegisterEventLoopRunCallback(std::function<void()> callback);

        // Timer API - timers fire on the main thread
        TimerId StartTimer(unsigned int milliseconds_interval, bool periodic,
                           std::function<void(TimerId)> callback = nullptr);
        void StopTimer(TimerId id);

        // Watch `fd` for readability/writability from within the event loop. The
        // callback runs on the UI thread on each iteration the fd is ready. Returns
        // an id for RemoveFdWatch(). Used by host integrations that must service
        // their own sockets (e.g. IPC) on the toolkit's loop. Thread-safe.
        FdWatchId AddFdWatch(int fd, FdWatchType type, std::function<void()> callback);
        void RemoveFdWatch(FdWatchId id);

        static void InstallWindowEventFilter(UltraCanvasUIElement* elem, const std::vector<UCEventType>& interestedEvents);
        static void UnInstallWindowEventFilter(UltraCanvasUIElement* elem);
        static void MoveWindowEventFilters(UltraCanvasWindowBase* winFrom, UltraCanvasUIElement* elem);

        // False for a key code outside the table rather than a read past its end.
        bool IsKeyPressed(UCKeys keyCode) const {
            const int key = static_cast<int>(keyCode);
            return key >= 0 && key < KeyStateCount && keyStates[key];
        }
        // Keys the application currently believes are held down. Modal dialogs
        // snapshot this on open so a key that was already down when they
        // appeared cannot act as input to them.
        std::vector<UCKeys> GetPressedKeys() const;
        // Forget every held key and modifier. Called when a modal dialog closes
        // so the key that dismissed it is not still considered down by whatever
        // regains the focus.
        void ClearKeyboardState();

        bool IsShiftHeld() { return shiftHeld; }
        bool IsCtrlHeld() { return ctrlHeld; }
        bool IsAltHeld() { return altHeld; }
        bool IsMetaHeld() { return metaHeld; }

        UltraCanvasWindow* GetFocusedWindow();  // downcast from weak_ptr, defined in .cpp
        // All windows registered with the application (main windows and dialogs).
        const std::vector<std::shared_ptr<UltraCanvasWindowBase>>& GetWindows() const { return windows; }
        // Asks every window to close, as the window manager's close button
        // would (UltraCanvasWindow::Close: a window's onWindowClosing may
        // refuse, and one that refuses stays); the application ends when
        // none is left. Run() calls it itself after the milliseconds the
        // environment variable ULTRACANVAS_CLOSE_AFTER_MS names, so a
        // start-up and shut-down test under Xvfb needs no client to send
        // the close: `ULTRACANVAS_CLOSE_AFTER_MS=2000 xvfb-run ./ultrapress`
        // opens, runs two seconds, closes through the application's own
        // onWindowClosed and ends. Unset, or 0, it does nothing.
        void CloseAllWindows();
        // Destroys the application's windows at once, without asking them.
        // A platform application MUST call this at the top of its own
        // destructor: `windows` is a member of this base class, so without it
        // the windows are destroyed by ~UltraCanvasApplicationBase, which runs
        // *after* the platform part of the application has already gone. A
        // window's destructor closes its popups and releases OS resources
        // (X11 unmaps through the display reached from the platform
        // application), so running it then is a use-after-free. Stops the
        // watch on the settings folder with them, for the same reason.
        void DestroyWindows();
        UltraCanvasUIElement* GetFocusedElement();
        UltraCanvasUIElement* GetHoveredElement() { return hoveredElement; }
        UltraCanvasUIElement* GetCapturedElement() { return capturedElement; }

        UltraCanvasWindow* FindWindow(NativeWindowHandle nativeHandle);

        const UCEvent& GetCurrentEvent() { return currentEvent; }

        virtual void FocusNextElement();
        virtual void FocusPreviousElement();

        // ===== JUMP TO LAST WINDOW =====
        // Raises + focuses the window that was used before the currently
        // focused one (repeated calls toggle between the two most recent
        // windows). The target window's focused element is preserved across
        // the switch, so keyboard input resumes in the same input field.
        // Returns false when there is no other eligible window or a modal
        // window is active (modality must not be bypassed by the shortcut).
        bool JumpToLastWindow();

        // Binds a keyboard shortcut that triggers JumpToLastWindow() on
        // KeyDown, before the event reaches any window. Example:
        //   app->SetJumpToLastWindowKey(UCKeys::F6);
        //   app->SetJumpToLastWindowKey(UCKeys::Grave, /*ctrl=*/true);
        void SetJumpToLastWindowKey(UCKeys key, bool ctrl = false, bool shift = false,
                                    bool alt = false, bool meta = false);
        void ClearJumpToLastWindowKey();

        // Binds a mouse button (typically UCMouseButton::Back or ::Forward,
        // the side/thumb buttons) that triggers JumpToLastWindow() on
        // MouseDown. Pass UCMouseButton::NoneButton to disable.
        void SetJumpToLastWindowMouseButton(UCMouseButton button);

        // ===== MOUSE CAPTURE =====
        void CaptureMouse(UltraCanvasUIElement* element);
        // Whether a finger that rested on an element, which took the hold, is
        // still down. Its mouse moves go nowhere; an element that goes on
        // with it (the album's hold-and-drag selection) follows the touches.
        bool IsTouchHeld() const { return touchHeld; }
        void ReleaseMouse();

        // ===== THE HOST'S LOOK =====
        // What the desktop says now - dark or light, high contrast, reduced
        // motion, its accent, its interface and monospace fonts, its text
        // scale (UltraCanvasHostAppearance.h) - read on the first call and
        // kept; the platform's change event (WM_SETTINGCHANGE, AppKit's
        // effectiveAppearance) reads it again. ULTRACANVAS_HOST_APPEARANCE
        // ("dark,font=Noto Sans 14", see the header) is applied over it. UI
        // thread.
        const HostAppearance& GetHostAppearance();
        // Reads the host again now; the handlers run when it changed. UI
        // thread - a platform's event calls ScheduleHostAppearanceRefresh,
        // which posts it here once per burst of events.
        void RefreshHostAppearance();
        void ScheduleHostAppearanceRefresh();
        // Called on the UI thread after a change, with the new value.
        // Appearance.conf (UltraCanvasAppearanceSettings.h) is applied over
        // the host on every read, and a change to the file - UOS-Settings'
        // Look page - reaches a running application through the settings
        // watcher as a change of the desktop does.
        using HostAppearanceHandler = std::function<void(const HostAppearance&)>;
        int AddHostAppearanceHandler(HostAppearanceHandler handler);
        void RemoveHostAppearanceHandler(int id);

        // ===== THE APPLICATION'S OWN LOOK =====
        // Light or dark for this application alone, whatever the desktop
        // and Appearance.conf say: "system" (the default: what they say),
        // "light" or "dark". It is the look line of the application's own
        // appearance file, Appearance.<App>.conf in the settings folder
        // (UltraCanvasAppearanceSettings.h), applied over the host after
        // Appearance.conf on every read - so the theme policy, an Own
        // provider and every host appearance handler see the chosen look as
        // they see a dark desktop, and nothing else in the application has
        // to know. SetAppLook writes the file and reads the host again: the
        // windows re-style at once, and the next start begins with it. When
        // the file cannot be written it returns false with the reason in
        // `error` and the choice still holds until the application ends. A
        // look that is not one of the three words is refused. The choice
        // elements an application's settings show for it are in
        // UltraCanvasAppLookChoice.h. An application fixed at
        // ThemePolicy::Light or Dark, or with a look setting of its own,
        // decides for itself and does not need it. UI thread.
        std::string GetAppLook() const;
        bool SetAppLook(const std::string& look, std::string* error = nullptr);

        // ===== THE THEME POLICY =====
        // What the theme follows: FollowHost (the default) builds
        // UltraCanvasTheme::FromHost(GetHostAppearance()) at start and again
        // on every host change; Light and Dark take the framework's preset
        // with the host's fonts; Own leaves the theme to the application,
        // with the provider - a function from the host to the application's
        // theme, UltraVideo's ThemeFor is one - called at start and on every
        // change when it gave one. Under FollowHost, Light and Dark the
        // elements follow the theme by default
        // (UltraCanvasUIElement::SetFollowThemeByDefault); an Own
        // application sets that itself. An application that calls
        // UltraCanvasTheme::SetCurrent itself under another policy has taken
        // over: the policy does not put its theme back over it.
        void SetThemePolicy(ThemePolicy policy);
        ThemePolicy GetThemePolicy() const { return themePolicy_; }
        void SetThemeProvider(std::function<UltraCanvasTheme(const HostAppearance&)> provider);
        // Builds the policy's theme from the host and makes it current (the
        // change handlers run); Initialize and a host change call it.
        void ApplyThemePolicy();
        // The current theme is the one the policy set: a window built with
        // the default background takes the theme's ground then.
        bool ThemeIsFromPolicy() const;

        // System font detection: the desktop's interface and monospace fonts,
        // the host appearance's uiFont and monoFont. SetSystemFontStyle /
        // SetDefaultMonospacedFontStyle pin them instead - for a program that
        // brings its own, or a test that measures text and must not depend on
        // whatever font the machine has (the demo's layout audit pins the
        // bundled Ubuntu 12). An empty family or a size of 0 is ignored; a
        // pin outlives a host change.
        FontStyle GetSystemFontStyle();
        FontStyle GetDefaultMonospacedFontStyle();
        void SetSystemFontStyle(const FontStyle& style);
        void SetDefaultMonospacedFontStyle(const FontStyle& style);

        // ===== RUNTIME FONT REGISTRATION =====
        // Makes the faces in a font file usable by name for the rest of this
        // process - after this returns true, a FontStyle naming one of the
        // file's families renders with it. The registration is private to the
        // process: nothing is installed for the user or for other
        // applications, and it lasts until the process exits.
        //
        // Use it for fonts an application ships or downloads rather than
        // requires to be installed - a document that embeds its fonts, a
        // theme that comes with one, a font manager previewing a candidate
        // before it is installed. Read the family names to ask for out of the
        // file itself with ReadFontFileInfo() (UltraCanvasFontFile.h), which
        // needs no registration and answers before this is called.
        //
        // Registering the same file twice is a no-op that returns true.
        // There is no unregister: neither fontconfig nor the framework can
        // withdraw one file's faces from a running text stack without
        // discarding every application font, so a registration is for the
        // life of the process. Call from the UI thread - it changes global
        // font state that layout reads.
        //
        // Returns false when the file does not exist or the platform's font
        // system rejects it (a corrupt file, or a format it does not accept).
        bool RegisterFontFile(const std::string& fontFilePath);

        // True when this path was registered by RegisterFontFile() already.
        bool IsFontFileRegistered(const std::string& fontFilePath) const;

        // Every font file registered so far, in registration order.
        std::vector<std::string> GetRegisteredFontFiles() const;

        // Application icon
        void SetDefaultWindowIcon(const std::string& iconPath) { defaultWindowIconPath = iconPath; }
        // The name Initialize() was given ("UltraFiler"). On X11 it becomes
        // every window's WM_CLASS, which is how a taskbar matches a window to
        // the application's desktop entry (StartupWMClass) and icon.
        const std::string& GetAppName() const { return appName; }
        std::string GetDefaultWindowIcon() const { return defaultWindowIconPath; }

        void Run();
        // One iteration of the main loop (native events + fd watches, queued UI
        // events, timers, posted tasks, then render). Exposed so a host embedding
        // UltraCanvas under its own event loop can pump a single iteration without
        // calling Run(). Assumes Initialize() succeeded and the app is running.
        void RunOnce();
        bool Initialize(const std::string& app);
        // How long each step of Initialize() took, in the order they ran:
        // fontconfig, the image subsystem, the native backend, the bundled
        // fonts, the clipboard and the default icon. For an application that
        // starts slowly, to tell the framework's share of the wait from its
        // own; the same numbers go to debugOutput.
        const std::vector<StartupStageTiming>& GetStartupTimings() const { return startupTimings; }
        bool RequestExit();
        virtual void Exit();
        // The one call a signal handler may make. RequestExit() logs and runs
        // the exit-request callback, neither of which is async-signal-safe;
        // this only sets a lock-free flag that the next loop iteration
        // (RunOnce) turns into a RequestExit() on the main thread, so main
        // returns and the application's own destructors run in order. It wakes
        // a loop that waits (Linux), whichever thread the signal arrived on.
        // A second signal SignalPatience or more after one that is still not
        // answered - the main thread is stuck, or its clean-up is - ends the
        // process at once, with EXIT_FAILURE and no clean-up. Signals closer
        // together count as one: a shell and `timeout` send two in a row.
        // Static: a handler has no instance to reach safely.
        static void RequestExitFromSignal();
        // That a signal asked and the main loop has not seen it yet: for a
        // loop of someone else's that holds the main thread meanwhile, a
        // native dialog's, which ends itself then.
        static bool IsExitSignalled();
        static constexpr std::chrono::milliseconds SignalPatience{3000};

        bool IsInitialized() const { return initialized; }
        bool IsRunning() const { return running; }

        void CleanupElementReferences(UltraCanvasUIElement* elem);


        //        bool HandleFocusedWindowChange(UltraCanvasWindow* window);
        virtual bool SelectMouseCursorNative(UltraCanvasWindowBase *win, UCMouseCursor ptr) = 0;
        virtual bool SelectMouseCursorNative(UltraCanvasWindowBase *win, UCMouseCursor ptr, const char* filename, int hotspotX, int hotspotY) = 0;

        // Opens the platform's own edit menu (Cut, Copy, Paste, Select All)
        // for a text element, at a point in its window. False where the
        // platform has none for it: the framework's menu opens then
        // (ShowEditMenu, UltraCanvasEditMenu.h).
        virtual bool ShowEditMenuNative(UltraCanvasUIElement& element, const Point2Di& positionInWindow) {
            (void)element; (void)positionInWindow;
            return false;
        }

        // How far a finger moves before its press is taken for a drag, in
        // logical pixels: Android's touch slop is 8 dp, iOS's about 10 points.
        static constexpr int TouchDragSlop = 10;
        
        std::function<bool()> onApplicationExitRequest;
        std::function<void()> onApplicationExit;
        // The display server closed the connection, and the application ends
        // right after this call: the end of a session often takes the display
        // away before the programs are told to quit, and then there is no
        // onApplicationExitRequest. Nothing can be shown or asked any more; it
        // is the moment to write down what must not be lost. Called once, on
        // the main thread. X11 and Wayland - elsewhere a program has no such
        // connection.
        std::function<void()> onDisplayLost;
    protected:
        virtual bool InitializeNative() = 0;
        virtual void ShutdownNative() = 0;
        virtual void RunInEventLoop() {};
        virtual void RunBeforeMainLoop() {};
        // At the end of Run(), once the main loop has ended and the windows
        // are gone.
        virtual void RunAfterMainLoop() {};
        // For the backend that finds its connection closed: calls onDisplayLost,
        // the first time only.
        void NotifyDisplayLost();
        virtual void CaptureMouseNative() = 0;
        virtual void ReleaseMouseNative() = 0;


        void CleanupWindowReferences(UltraCanvasWindowBase* window);
        virtual void CollectAndProcessNativeEvents() = 0;

        // Applies a window focus change synchronously: sends WindowBlur to the
        // previously focused window, WindowFocus to `window`, then updates
        // focusedWindow and the MRU focus history. Passing nullptr only blurs.
        void SetFocusedWindowInternal(UltraCanvasWindowBase* window);

        // True when `event` matches the configured jump-to-last-window
        // keyboard or mouse trigger.
        bool MatchesJumpToLastWindowTrigger(const UCEvent& event) const;

        // Timer processing - called from Run() each iteration
        void ProcessTimers();
        std::chrono::milliseconds GetTimeUntilNextTimer() const;

        // Drains and runs anything PostToUIThread enqueued. Called from
        // Run() right after ProcessTimers().
        void ProcessPostedTasks();

        // Platform-specific system font detection
        virtual FontStyle DetectSystemFontStyleNative() = 0;
        virtual FontStyle DetectMonospacedFontStyleNative() = 0;
        // The host's look. The base answers the default - light, no accent -
        // with the two font detectors' fonts; Windows (the registry and the
        // metrics) and macOS (AppKit) override it.
        virtual HostAppearance DetectHostAppearanceNative();

        // Register the bundled DejaVu fonts (process-private) so they are
        // available as the framework defaults on every platform. Implemented
        // per-platform via FontConfig + GDI (Windows) / FontConfig (Linux) /
        // CoreText (macOS, monospace only).
        virtual void LoadBundledFontsNative() = 0;

        // Hand one font file to the platform's font system, process-privately
        // (FontConfig on Linux/Android/WASM, GDI + FontConfig on Windows,
        // CoreText on macOS). Called by RegisterFontFile(), which does the
        // existence check, the duplicate check and the cache refresh around
        // it. Returns false when the platform rejects the file.
        virtual bool RegisterFontFileNative(const std::string& fontFilePath) = 0;

        // Platform-specific wakeup mechanism for cross-thread signaling
        virtual void WakeUpEventLoop() = 0;
        virtual void InitializeWakeUp() = 0;
        virtual void ShutdownWakeUp() = 0;

        // The eventfd WakeUpEventLoop() writes to, for RequestExitFromSignal(),
        // which may call write() and no virtual of ours. Set once it is open,
        // -1 before it is closed.
        static void SetSignalWakeDescriptor(int fd);
    };
}

// __ANDROID__ must be tested before __linux__: bionic defines __linux__, so the
// Linux/X11 branch would otherwise shadow the Android one on every NDK build.
#if defined(__ANDROID__)
#include "../OS/Android/UltraCanvasAndroidApplication.h"
namespace UltraCanvas { using UltraCanvasApplication = UltraCanvasAndroidApplication; }
#elif defined(__EMSCRIPTEN__)
// Web/WASM (checked before __unix__, which Emscripten also defines)
#include "../OS/WASM/UltraCanvasWASMApplication.h"
namespace UltraCanvas { using UltraCanvasApplication = UltraCanvasWASMApplication; }
#elif defined(ULTRACANVAS_DISPLAY_WAYLAND)
// Linux on Wayland (the ULTRACANVAS_WAYLAND build option): before the X11
// branch, which the same compilers would otherwise take.
#include "../OS/Linux/Wayland/UltraCanvasWaylandApplication.h"
namespace UltraCanvas { using UltraCanvasApplication = UltraCanvasWaylandApplication; }
#elif defined(__linux__) || defined(__unix__) || defined(__unix)
#include "../OS/Linux/UltraCanvasLinuxApplication.h"
namespace UltraCanvas { using UltraCanvasApplication = UltraCanvasLinuxApplication; }
#elif defined(_WIN32) || defined(_WIN64)
#include "../OS/MSWindows/UltraCanvasWindowsApplication.h"
namespace UltraCanvas { using UltraCanvasApplication = UltraCanvasWindowsApplication; }
#elif defined(__APPLE__)
    #include <TargetConditionals.h>
    #if TARGET_OS_MAC && !TARGET_OS_IPHONE
        // macOS
        #include "../OS/MacOS/UltraCanvasMacOSApplication.h"
        namespace UltraCanvas { using UltraCanvasApplication = UltraCanvasMacOSApplication; }
    #elif TARGET_OS_IPHONE
        // iOS: the UIKit backend (Docs/UltraCanvas/iOSPortInvestigation.md).
        #if !TARGET_OS_IOS
            #error "No backend for this Apple platform: OS/iOS covers iOS only"
        #endif
        #include "../OS/iOS/UltraCanvasiOSApplication.h"
        namespace UltraCanvas { using UltraCanvasApplication = UltraCanvasiOSApplication; }
    #else
        #error "Unsupported Apple platform"
    #endif
#else
    #error "No supported platform defined. Supported platforms: Linux, Windows, macOS, iOS, Android, Web/WASM, Unix"
#endif

#endif