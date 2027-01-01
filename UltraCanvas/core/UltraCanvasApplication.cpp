// UltraCanvasApplication.cpp
// Main UltraCanvas App
// Version: 1.34.0 - NotifyDisplayLost: onDisplayLost once, for the backend whose connection is gone
// Version: 1.33.0 - RequestExitFromSignal wakes the waiting loop through the descriptor it waits on, and ends the
//                  process on a later second signal; IsExitSignalled for a loop that is not ours
// Version: 1.32.3 - a modal window's own title bar is not blocked (WindowDecoratedBy): where title bars are
//                  windows of their own, a modal dialog could not be closed by its close button or moved
// Version: 1.32.2 - the bundled fonts of the start count as a change of the fonts (GetFontSetGeneration)
// Version: 1.32.1 - an application that never ran its main loop stops watching the settings folder before its
//                  platform part goes: a change reported while it was destroyed ended the program with
//                  "pure virtual method called"
// Version: 1.32.0 - a theme with another shape lays the windows out again; the views the pointer enters and
//                  leaves are drawn again where scrollbars show only while pointed at
// Version: 1.31.0 - SetOpenFilesHandler / DeliverOpenFiles: files another app hands over wait for the
//                  application and its handler
// Version: 1.30.0 - a wheel event that measured its travel (UCEvent::wheelNotches) goes to the elements
//                  that take travel as it is (OnWheelTravel) and to every other one as whole steps,
//                  each time the travel adds up to one (DispatchMeasuredWheel); a sideways one goes
//                  on as whole steps
// Version: 1.29.0 - the end of a finger's scroll goes to the element first (EndScrollByTouch), then flings it
// Version: 1.28.4 - a second finger landing ends the first one's press without a click: a pinch that
//                  began on a button pressed it (EndTouchPressForGesture)
// Version: 1.28.3 - the export previews still being made are waited for before the image library shuts
//                  down (UltraCanvasExportPreview::FinishBackgroundWork)
// Version: 1.28.2 - a hold goes to the element that was pressed, moved with it: the keyboard its press
//                  raised moves a field at the bottom of a phone's screen away from the finger
// Version: 1.28.1 - a finger's press starts no hover tooltip: a tap left the element's tooltip up on a
//                  phone, with no mouse to move away
// Version: 1.28.0 - press and hold: a finger resting on one spot for half a second sends the element
//                  under it a right press (its context menu); when one takes it, the finger's press
//                  is ended unclicked and the rest of its gesture goes nowhere (TouchHoldFired)
// Version: 1.27.0 - finger-drag scrolling: HandleTouchScroll turns a finger's press that drags
//                  over a scroll view into scrolling (ScrollByTouch) and flings it on when let go
// Version: 1.26.3 - Escape closes one popup per press (UltraCanvasWindowBase::HandlePopupEscapeKey):
//                  the release no longer closes the popup under it (a submenu's parent menu)
// Version: 1.26.2 - GetInstalledFontFamilies moved to UltraCanvasInstalledFonts.cpp, on the catalogue's
//                  enumeration (the names alone; the hidden families left out)
// Version: 1.26.1 - the destructor waits for the ImageMagick warm-up (FinishImageMagickWarmUp):
//                  a program done before it was left it running into exit
// Version: 1.26.0 - the pointer leaving a window, or the window losing the focus, takes its
//                  tooltip away (one waiting is not shown) and leaves the element it hovered
// Version: 1.25.0 - the font aliases carry the families with stand-ins (GetFontFamilySubstitutes):
//                  Helvetica is drawn in Arial on Windows, as Windows maps it itself
// Version: 1.24.0 - the font aliases append "sans-serif" to a request without a generic family
//                  (fontconfig's 49-sansserif.conf), so an unknown family falls to the sans font
// Version: 1.23.0 - a key pressed with the focus on a popup's own window goes to the window the popup belongs
//                  to: Escape closes the menu, the arrow keys and Enter work in it
// Version: 1.23.0 - the application's own look: Appearance.<App>.conf over the host, GetAppLook /
//                  SetAppLook, the file watched as Appearance.conf is
// Version: 1.22.0 - ApplyThemePolicy logs a theme set after Initialize (a provider, a host change)
// Version: 1.21.0 - Appearance.conf over the host on every read; the settings watcher re-reads it on a change
// Version: 1.20.0 - under a policy the elements follow the theme by default (SetFollowThemeByDefault)
// Version: 1.19.0 - the pointer over a popup's own window is the pointer over the window the
//                  popup belongs to, at the popup's place in it; a popup's window is no
//                  application window either
// Version: 1.18.1 - a closing window takes its tooltip and the tooltip's own window with it;
//                  the tooltip's window (WindowType::Tooltip) is no application window
// Version: 1.18.0 - the theme policy: FromHost at start and on every host change, a provider for
//                  an Own application, a window's ground from the policy's theme
// Version: 1.17.0 - GetHostAppearance / RefreshHostAppearance / the handlers; the system fonts
//                  served from the host appearance; the start-up report names the host's look
// Version: 1.16.0 - SetSystemFontStyle / SetDefaultMonospacedFontStyle pin the system fonts
// Version: 1.15.0 - Initialize loads the translation catalogues (UltraLocalisation)
// Version: 1.14.0 - RunAfterMainLoop() at the end of Run()
// Version: 1.13.1 - the generated fonts.conf (Windows, Android) scales bitmap fonts to the
//                  size asked for, as fontconfig's 10-scale-bitmap-fonts.conf does: the
//                  bundled Noto Color Emoji (109 px bitmaps) was drawn eight times too big;
//                  GenerateBitmapScalingConfig hands the rules to a config made another way
// Version: 1.14.0 - DestroyWindows(), called by every platform application's destructor
// Version: 1.13.0 - CloseAllWindows(), and ULTRACANVAS_CLOSE_AFTER_MS closes every window after that long
// Version: 1.12.0 - GenerateFontAliasConfig: the generic family aliases alone, for a
//                  config the generated fonts.conf did not make (Windows' inline one)
// Version: 1.11.1 - the generated fonts.conf aliases "emoji" (Pango's family for an emoji
//                  run) to the platform's colour emoji fonts, so an emoji no longer
//                  goes to whichever font fontconfig happens to rank first
// Version: 1.11.0 - ClosingEndsApplication
// Version: 1.10.2 - ToFontconfigPath turns '\' into '/' only on Windows: elsewhere it is
//                   part of a folder's name
// Version: 1.10.1 - two -Wswitch / -Wtautological warnings in DispatchEvent fixed (the
//                   key-state bound is checked on the key code as an int, against
//                   KeyStateCount, as IsKeyPressed now does too)
// Version: 1.10.0 - a key delivered to a window a modal blocks goes to the modal, not dropped
// Version: 1.9.0 - Initialize installs the theme change handler: every window re-styles, the tooltips too
// Version: 1.8.0 - when the system fonts arrive after the start, or a font file is
//                  registered, every window is drawn again, not only laid out:
//                  boxes drawn for characters the start's fonts lacked stayed
//                  on screen. Windows: PANGOCAIRO_BACKEND=fc, so every thread's
//                  Pango font map reads fontconfig, not only the main thread's
// Version: 1.7.1 - an element is kept alive while it handles an event, so a
//                  handler that rebuilds the tree around it cannot free it mid-event
// Version: 1.7.0 - a mouse press the element under the pointer does not take
//                  climbs to the elements around it (DispatchPressToAncestors)
// Version: 1.6.0 - Windows: the system fonts are scanned on a thread; the start uses
//                  the bundled fonts when the scan takes long (AdoptSystemFontsWithin);
//                  Initialize() times each of its steps (GetStartupTimings)
// Version: 1.5.2 - modal fixes: close transient children with parent, ignore unmapped modals, raise modal on outside click
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasAppearanceSettings.h"
#include "UltraCanvasExportPreview.h"
#include "UltraCanvasSettingsWatcher.h"
#include "UltraCanvasSettingsFolder.h"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <atomic>
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <cstdint>
#include <cstdlib>
#include "UltraCanvasApplication.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasLaunchScreen.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasEmojiSettings.h"
#include "UltraCanvasFontCoverage.h"     // GetFontFamilySubstitutes
#include "UltraCanvasSettingsFolder.h"
#include "UltraCanvasSystemLanguage.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCanvasProxySettings.h"     // UseSharedProxySettings

#if !defined(__APPLE__) || defined(ULTRACANVAS_IOS)
#include <fontconfig/fontconfig.h>
#endif
#if defined(ULTRACANVAS_HAS_PANGOFT2)
#include <pango/pangofc-fontmap.h>
#endif
#include <pango/pangocairo.h>
#include "UltraCanvasPathUtf8.h"
#if !defined(__APPLE__) || defined(ULTRACANVAS_IOS)
#include "../libspecific/Cairo/RenderContextCairo.h"   // the text caches, after the font set changed
#endif
#include <condition_variable>
#include <iterator>
#include <mutex>
#include <thread>

#if defined(__linux__) || defined(__unix__)
#include <unistd.h>
#include <climits>   // PATH_MAX (<linux/limits.h> does not exist on musl/Emscripten)
#elif defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <climits>
#include "UltraCanvasDebug.h"
#endif


namespace UltraCanvas {
    namespace {
        // The element a mouse press landed on and the ones around it, below
        // the window, while that press is handed out. A stack, because a
        // handler can run a nested event loop (a modal dialog) that hands out
        // presses of its own. ~UltraCanvasUIElement nulls its entries
        // (CleanupElementReferences), so a press never reaches an element a
        // handler before it destroyed.
        std::vector<std::vector<UltraCanvasUIElement*>*>& PressChains() {
            static std::vector<std::vector<UltraCanvasUIElement*>*> chains;
            return chains;
        }

        // A press the element under the pointer did not take, handed to the
        // elements around it, innermost first, until one takes it. `chain`
        // is that element followed by its ancestors below the window.
        bool DispatchPressToAncestors(UltraCanvasApplicationBase& app,
                                      const std::vector<UltraCanvasUIElement*>& chain,
                                      const UCEvent& event) {
            for (size_t i = 1; i < chain.size(); ++i) {
                UltraCanvasUIElement* below = chain[i - 1];
                UltraCanvasUIElement* ancestor = chain[i];
                // Destroyed by a handler so far (CleanupElementReferences
                // nulled it), or no longer where the press found it - a click
                // that closed its row, say: the press has done what it was
                // for, and the elements it left must not act on it too.
                if (!below || !ancestor || below->GetParentContainer() != ancestor) return false;
                if (app.DispatchEventToElement(ancestor, event)) return true;
            }
            return false;
        }
    }


    // ===== Singleton accessor for cross-thread PostToUIThread =====
    namespace {
        std::atomic<UltraCanvasApplicationBase*> g_currentApplication{nullptr};
    }

    UltraCanvasApplicationBase::UltraCanvasApplicationBase() {
        // Latch the most-recently-constructed app as the "current" one;
        // UltraCanvas assumes one app per process.
        g_currentApplication.store(this, std::memory_order_release);
        memset(keyStates, 0, sizeof(keyStates));
    }

    UltraCanvasApplicationBase::~UltraCanvasApplicationBase() {
        // The ImageMagick warm-up started at launch ends before the program
        // does, also for one that never ran the main loop (whose end calls
        // ShutdownImageSubsysterm): left running into exit, it loaded
        // ImageMagick's coders after libgomp's finaliser and aborted the
        // exit in goacc_register (UCImageRaster::FinishImageMagickWarmUp).
        UltraCanvasExportPreview::FinishBackgroundWork();   // the same, for a preview
        UCImage::FinishImageMagickWarmUp();
        if (themeHandler != 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler);
        themeHandler = 0;
        UltraCanvasApplicationBase* expected = this;
        g_currentApplication.compare_exchange_strong(
            expected, nullptr, std::memory_order_release);
    }

    UltraCanvasApplicationBase* UltraCanvasApplicationBase::GetCurrent() {
        return g_currentApplication.load(std::memory_order_acquire);
    }

    void UltraCanvasApplicationBase::PostToUIThread(std::function<void()> task) {
        if (!task) return;
        {
            std::lock_guard<std::mutex> lk(postedTasksMutex_);
            postedTasks_.push_back(std::move(task));
        }
        // Wake the loop so the task runs promptly instead of waiting for
        // the next OS event.
        WakeUpEventLoop();
    }

    void UltraCanvasApplicationBase::ProcessPostedTasks() {
        // Swap under lock so concurrent posts can keep enqueueing while we
        // run tasks lock-free. Tasks running here might re-enter
        // PostToUIThread to chain follow-up work; that lands in the next
        // iteration, never the current vector.
        std::vector<std::function<void()>> local;
        {
            std::lock_guard<std::mutex> lk(postedTasksMutex_);
            local.swap(postedTasks_);
        }
        for (auto& fn : local) {
            try {
                fn();
            } catch (const std::exception& e) {
                std::cerr << "UltraCanvas PostToUIThread task threw: "
                          << e.what() << std::endl;
            } catch (...) {
                std::cerr << "UltraCanvas PostToUIThread task threw "
                             "non-std exception" << std::endl;
            }
        }
    }

    // ===== FILES FROM ANOTHER APP =====
    namespace {
        // Not a member: Android's activity has the first files before
        // android_main() has made the application.
        std::mutex g_openFilesMutex;
        std::vector<std::string> g_openFiles;
    }

    void UltraCanvasApplicationBase::SetOpenFilesHandler(OpenFilesHandler handler) {
        openFilesHandler_ = std::move(handler);
        if (openFilesHandler_) PostToUIThread([this]() { HandOverOpenFiles(); });
    }

    void UltraCanvasApplicationBase::DeliverOpenFiles(std::vector<std::string> paths) {
        if (paths.empty()) return;
        {
            std::lock_guard<std::mutex> lock(g_openFilesMutex);
            g_openFiles.insert(g_openFiles.end(), std::make_move_iterator(paths.begin()),
                               std::make_move_iterator(paths.end()));
        }
        if (auto* app = GetCurrent()) app->PostToUIThread([app]() { app->HandOverOpenFiles(); });
    }

    void UltraCanvasApplicationBase::HandOverOpenFiles() {
        if (!openFilesHandler_) return;
        std::vector<std::string> paths;
        {
            std::lock_guard<std::mutex> lock(g_openFilesMutex);
            paths.swap(g_openFiles);
        }
        if (!paths.empty()) openFilesHandler_(paths);
    }

    // ===== FILE-DESCRIPTOR WATCHES =====
    // These let a host integration (e.g. Ladybird's IPC to its WebContent process)
    // have its sockets serviced by the toolkit's own event loop. The platform loop
    // (Linux: CollectAndProcessNativeEvents) folds the watched fds into its select()
    // set and calls FireFdWatch() for each fd that became ready.

    FdWatchId UltraCanvasApplicationBase::AddFdWatch(int fd, FdWatchType type, std::function<void()> callback) {
        std::lock_guard<std::mutex> lk(fdWatchesMutex_);
        FdWatchId id = nextFdWatchId_++;
        fdWatches_.push_back(FdWatch { id, fd, type, std::move(callback) });
        // Wake the loop so the new fd is added to the wait set on the next iteration
        // rather than only after the current (possibly indefinite) select() returns.
        WakeUpEventLoop();
        return id;
    }

    void UltraCanvasApplicationBase::RemoveFdWatch(FdWatchId id) {
        std::lock_guard<std::mutex> lk(fdWatchesMutex_);
        std::erase_if(fdWatches_, [id](const FdWatch& w) { return w.id == id; });
    }

    std::vector<UltraCanvasApplicationBase::FdWatchKey>
    UltraCanvasApplicationBase::SnapshotFdWatchKeys() const {
        std::lock_guard<std::mutex> lk(fdWatchesMutex_);
        std::vector<FdWatchKey> keys;
        keys.reserve(fdWatches_.size());
        for (const auto& w : fdWatches_)
            keys.push_back(FdWatchKey { w.id, w.fd, w.type });
        return keys;
    }

    void UltraCanvasApplicationBase::FireFdWatch(FdWatchId id) {
        // Copy the callback out under the lock, then invoke it unlocked so it can
        // safely re-enter AddFdWatch/RemoveFdWatch (e.g. an IPC handler that closes
        // a connection removes its own watch).
        std::function<void()> callback;
        {
            std::lock_guard<std::mutex> lk(fdWatchesMutex_);
            for (const auto& w : fdWatches_) {
                if (w.id == id) {
                    callback = w.callback;
                    break;
                }
            }
        }
        if (!callback)
            return;
        try {
            callback();
        } catch (const std::exception& e) {
            std::cerr << "UltraCanvas FdWatch callback threw: " << e.what() << std::endl;
        } catch (...) {
            std::cerr << "UltraCanvas FdWatch callback threw non-std exception" << std::endl;
        }
    }

    const char* const kEmbeddedAllFonts[] = {
        // Manrope (display) and Inter (body), the UltraStore shop design's
        // type; variable fonts, one file each, SIL Open Font License.
        "Manrope-Variable.ttf", "Inter-Variable.ttf",
        "Ubuntu-R.ttf", "Ubuntu-B.ttf",
        "Ubuntu-RI.ttf", "Ubuntu-BI.ttf",
        "Ubuntu-C.ttf", "Ubuntu-L.ttf",
        "Ubuntu-M.ttf", "Ubuntu-LI.ttf",
        "Ubuntu-MI.ttf", "Ubuntu-Th.ttf",
        "UbuntuMono-R.ttf", "UbuntuMono-B.ttf",
        "UbuntuMono-RI.ttf", "UbuntuMono-BI.ttf",
        "OpenSans-Bold.ttf", "OpenSans-BoldItalic.ttf",
//        "OpenSans-Italic.ttf", "OpenSans-Regular.ttf",
//        "OpenSans-Bold.ttf", "OpenSans-BoldItalic.ttf",
//        "OpenSans-CondBold.ttf", "OpenSans-CondLight.ttf",
//        "OpenSans-CondLightItalic.ttf", "OpenSans-ExtraBold.ttf",
//        "OpenSans-Light.ttf", "OpenSans-LightItalic.ttf",
//        "OpenSans-Semibold.ttf", "OpenSans-SemiboldItalic.ttf",
    };
    const size_t kEmbeddedAllFontsCount = sizeof(kEmbeddedAllFonts) / sizeof(kEmbeddedAllFonts[0]);

    const char* const kEmbeddedMonoFonts[] = {
            "UbuntuMono-R.ttf", "UbuntuMono-B.ttf",
            "UbuntuMono-RI.ttf", "UbuntuMono-BI.ttf",
    };
    const size_t kEmbeddedMonoFontsCount = sizeof(kEmbeddedMonoFonts) / sizeof(kEmbeddedMonoFonts[0]);

    std::string GetBundledFontsDir() {
        std::string p = NormalizePath(GetResourcesDir() + "media/fonts/");
        return p;
    }

#if !defined(__APPLE__) || defined(ULTRACANVAS_IOS)
    // ===== RUNTIME FONTCONFIG BOOTSTRAP =====
    // Packaged builds ship no fonts.conf (the MSYS2 Windows ZIP most
    // visibly), so the very first fontconfig call made from inside
    // Pango/cairo/vips prints
    //     Fontconfig error: Cannot load default config file: No such file: (null)
    // on stderr and leaves the process with a config that knows no font
    // directory at all. The helpers below detect that before fontconfig is
    // first touched and write a minimal config for FONTCONFIG_FILE to point
    // at, so no error is printed and font matching has real directories to
    // work with.
    namespace {
        bool FontconfigFileExists(const std::string& path) {
            if (path.empty()) return false;
            std::error_code ec;
            return std::filesystem::exists(UltraCanvas::PathFromUtf8(path), ec);
        }

        std::vector<std::string> SplitSearchPath(const char* value) {
#if defined(_WIN32) || defined(_WIN64)
            const char separator = ';';
#else
            const char separator = ':';
#endif
            std::vector<std::string> parts;
            if (!value) return parts;
            std::string current;
            for (const char* c = value; *c; ++c) {
                if (*c == separator) {
                    if (!current.empty()) parts.push_back(current);
                    current.clear();
                } else {
                    current.push_back(*c);
                }
            }
            if (!current.empty()) parts.push_back(current);
            return parts;
        }

        // Mirrors fontconfig's own lookup closely enough to answer "would
        // FcInit() find a config file?" without calling into fontconfig (any
        // FcConfig* call would already trigger the failing init we want to
        // avoid). Order: FONTCONFIG_FILE, FONTCONFIG_PATH entries, then the
        // platform's built-in location. On Windows that location is derived
        // from the libfontconfig DLL directory (<dir>\etc\fonts, with a
        // trailing "bin"/"lib" component stripped), which for a packaged app
        // is the executable directory.
        bool SystemFontconfigConfigFound() {
            const char* explicitFile = std::getenv("FONTCONFIG_FILE");
            if (explicitFile && *explicitFile && FontconfigFileExists(explicitFile)) {
                return true;
            }

            std::vector<std::string> dirs = SplitSearchPath(std::getenv("FONTCONFIG_PATH"));
            const std::string exeDir = GetExecutableDir();
#if defined(_WIN32) || defined(_WIN64)
            dirs.push_back(exeDir + "/etc/fonts");
            dirs.push_back(exeDir + "/../etc/fonts");
#else
            dirs.push_back("/etc/fonts");
            dirs.push_back("/usr/local/etc/fonts");
            dirs.push_back(exeDir + "/../etc/fonts");
#endif
            for (const std::string& dir : dirs) {
                if (FontconfigFileExists(dir + "/fonts.conf")) return true;
            }
            return false;
        }

        // fontconfig understands forward slashes on every platform; keeping
        // backslashes out of the generated XML avoids any escaping question.
        // Only on Windows, where '\' separates folders: elsewhere it is a
        // character of a folder's name, and turned into '/' it would point
        // fontconfig somewhere else.
        std::string ToFontconfigPath(const std::string& in) {
            std::string out = in;
#if defined(_WIN32) || defined(_WIN64)
            std::replace(out.begin(), out.end(), '\\', '/');
#endif
            while (out.size() > 1 && out.back() == '/') out.pop_back();
            return out;
        }

        std::string XmlEscape(const std::string& in) {
            std::string out;
            out.reserve(in.size());
            for (char c : in) {
                switch (c) {
                    case '&':  out += "&amp;";  break;
                    case '<':  out += "&lt;";   break;
                    case '>':  out += "&gt;";   break;
                    case '"':  out += "&quot;"; break;
                    case '\'': out += "&apos;"; break;
                    default:   out += c;        break;
                }
            }
            return out;
        }

        // Writable directory for the generated config. The app directory is
        // deliberately not used - a packaged app may live under Program Files
        // or a read-only mount.
        std::string RuntimeFontconfigDir() {
#if defined(_WIN32) || defined(_WIN64)
            // UTF-8 from the wide environment: the directory is created and
            // the file written through PathFromUtf8. (fontconfig is then given
            // the file's name as described where FONTCONFIG_FILE is set.)
            for (const char* name : { "LOCALAPPDATA", "TEMP", "TMP" }) {
                const std::string root = GetEnvUtf8(name);
                if (!root.empty()) return root + "/UltraCanvas/fontconfig";
            }
            return {};
#else
            if (const char* xdg = std::getenv("XDG_CACHE_HOME")) {
                if (*xdg) return std::string(xdg) + "/UltraCanvas/fontconfig";
            }
            if (const char* home = std::getenv("HOME")) {
                if (*home) return std::string(home) + "/.cache/UltraCanvas/fontconfig";
            }
#if defined(__ANDROID__)
            // No /tmp in the app sandbox. HOME/TMPDIR are exported by the
            // android_main glue (files dir / cache dir); if neither is set
            // there is no writable location to offer.
            if (const char* tmp = std::getenv("TMPDIR")) {
                if (*tmp) return std::string(tmp) + "/UltraCanvas-fontconfig";
            }
            return {};
#else
            return "/tmp/UltraCanvas-fontconfig";
#endif
#endif
        }

        // The generic family aliases of the platform - without a system
        // config nothing maps "sans-serif"/"monospace" (what Pango asks for
        // by default) onto a real family, and every request falls back to the
        // first font fontconfig happens to list - as <alias> elements.
        void AppendFontAliases(std::ostringstream& conf) {
#if defined(_WIN32) || defined(_WIN64)
            const char* const kSans[] = { "Ubuntu", "Segoe UI", "Tahoma", "Arial" };
            const char* const kSerif[] = { "Times New Roman", "Georgia" };
            const char* const kMono[] = { "Ubuntu Mono", "Consolas", "Courier New" };
            const char* const kEmoji[] = { "Segoe UI Emoji", "Segoe UI Symbol", "Noto Color Emoji" };
#elif defined(__ANDROID__)
            const char* const kSans[] = { "Roboto", "Noto Sans", "Droid Sans" };
            const char* const kSerif[] = { "Noto Serif", "Droid Serif" };
            const char* const kMono[] = { "Droid Sans Mono", "Roboto Mono", "Cutive Mono" };
            const char* const kEmoji[] = { "Noto Color Emoji" };
#else
            const char* const kSans[] = { "Ubuntu", "DejaVu Sans", "Liberation Sans", "Noto Sans" };
            const char* const kSerif[] = { "DejaVu Serif", "Liberation Serif", "Noto Serif" };
            const char* const kMono[] = { "Ubuntu Mono", "DejaVu Sans Mono", "Liberation Mono" };
            const char* const kEmoji[] = { "Noto Color Emoji", "Twemoji", "JoyPixels", "Symbola" };
#endif
            struct GenericAlias {
                const char* generic;
                const char* const* preferred;
                size_t preferredCount;
            };
            const GenericAlias aliases[] = {
                { "sans-serif", kSans,  sizeof(kSans) / sizeof(kSans[0]) },
                { "sans",       kSans,  sizeof(kSans) / sizeof(kSans[0]) },
                { "serif",      kSerif, sizeof(kSerif) / sizeof(kSerif[0]) },
                { "monospace",  kMono,  sizeof(kMono) / sizeof(kMono[0]) },
                // Pango asks for the family "emoji" for a run of emoji. With
                // no alias for it every font matches it equally badly, and the
                // emoji went to whichever font covering it fontconfig ranked
                // first (Unifont before Noto Color Emoji on Linux).
                { "emoji",      kEmoji, sizeof(kEmoji) / sizeof(kEmoji[0]) },
            };
            // fontconfig's 49-sansserif.conf: a request that names no
            // generic family gets "sans-serif" last, so a family nobody has
            // installed (a mail's "-apple-system", "Helvetica Neue" on
            // Windows) falls to the interface sans font, not to whichever
            // font fontconfig lists first. Before the aliases, which turn
            // the "sans-serif" it adds into real families.
            conf << "  <match target=\"pattern\">\n"
                    "    <test qual=\"all\" name=\"family\" compare=\"not_eq\"><string>sans-serif</string></test>\n"
                    "    <test qual=\"all\" name=\"family\" compare=\"not_eq\"><string>serif</string></test>\n"
                    "    <test qual=\"all\" name=\"family\" compare=\"not_eq\"><string>monospace</string></test>\n"
                    "    <test qual=\"all\" name=\"family\" compare=\"not_eq\"><string>emoji</string></test>\n"
                    "    <edit name=\"family\" mode=\"append_last\"><string>sans-serif</string></edit>\n"
                    "  </match>\n";
            for (const GenericAlias& alias : aliases) {
                conf << "  <alias>\n"
                     << "    <family>" << alias.generic << "</family>\n"
                     << "    <prefer>\n";
                for (size_t i = 0; i < alias.preferredCount; ++i) {
                    conf << "      <family>" << alias.preferred[i] << "</family>\n";
                }
                conf << "    </prefer>\n"
                     << "  </alias>\n";
            }
            // A family with stand-ins of other names (GetFontFamilySubstitutes:
            // Helvetica in Arial, as Windows maps it for every program): a
            // document made on this very computer names them, and without
            // these they fell to the interface font. binding "same" keeps the
            // stand-in as strong as the name asked for, as fontconfig's own
            // 30-metric-aliases.conf does; a family that is installed still
            // wins, being first in the pattern.
            for (const FontFamilySubstitutes& known : GetFontFamilySubstitutes()) {
                conf << "  <alias binding=\"same\">\n"
                     << "    <family>" << known.family << "</family>\n"
                     << "    <accept>\n";
                for (const char* substitute : known.substitutes) {
                    conf << "      <family>" << substitute << "</family>\n";
                }
                conf << "    </accept>\n"
                     << "  </alias>\n";
            }
        }

        // fontconfig's 10-scale-bitmap-fonts.conf: a bitmap font (outline
        // false - a colour emoji font such as Noto Color Emoji, whose glyphs
        // are 109 px bitmaps, as well as a plain bitmap one) is scaled to the
        // pixel size asked for. A system fonts.conf includes it from conf.d;
        // without it cairo draws every emoji at its bitmap's 109 px.
        void AppendBitmapScaling(std::ostringstream& conf) {
            conf << "  <match target=\"font\">\n"
                    "    <test name=\"outline\" compare=\"eq\"><bool>false</bool></test>\n"
                    "    <edit name=\"pixelsizefixupfactor\" mode=\"assign\">\n"
                    "      <divide><name target=\"pattern\">pixelsize</name>"
                    "<name target=\"font\">pixelsize</name></divide>\n"
                    "    </edit>\n"
                    "  </match>\n"
                    // A plain (non-colour) bitmap font is left at its size when
                    // that is close and hinting is on.
                    "  <match target=\"font\">\n"
                    "    <test name=\"outline\" compare=\"eq\"><bool>false</bool></test>\n"
                    "    <test name=\"scalable\" compare=\"eq\"><bool>false</bool></test>\n"
                    "    <test name=\"hinting\" compare=\"eq\"><bool>true</bool></test>\n"
                    "    <edit name=\"scalingnotneeded\" mode=\"assign\">\n"
                    "      <and><less><name>pixelsizefixupfactor</name><double>1.2</double></less>"
                    "<more><name>pixelsizefixupfactor</name><double>0.8</double></more></and>\n"
                    "    </edit>\n"
                    "  </match>\n"
                    "  <match target=\"font\">\n"
                    "    <test name=\"scalingnotneeded\" compare=\"eq\"><bool>true</bool></test>\n"
                    "    <edit name=\"pixelsizefixupfactor\" mode=\"assign\"><double>1.0</double></edit>\n"
                    "  </match>\n"
                    "  <match target=\"font\">\n"
                    "    <test name=\"outline\" compare=\"eq\"><bool>false</bool></test>\n"
                    "    <test name=\"pixelsizefixupfactor\" compare=\"not_eq\"><double>1.0</double></test>\n"
                    "    <edit name=\"matrix\" mode=\"assign\">\n"
                    "      <times><name>matrix</name><matrix>"
                    "<name>pixelsizefixupfactor</name><double>0</double>"
                    "<double>0</double><name>pixelsizefixupfactor</name></matrix></times>\n"
                    "    </edit>\n"
                    "    <edit name=\"size\" mode=\"assign\">\n"
                    "      <divide><name>size</name><name>pixelsizefixupfactor</name></divide>\n"
                    "    </edit>\n"
                    "  </match>\n";
        }

        // Deliberately free of rendering rules (antialias/hinting/lcdfilter):
        // this config only replaces a *missing* one, so it must not change how
        // text looks compared to a system that has its own fonts.conf.
        // The bitmap scaling is the exception that proves it: every system
        // fonts.conf has it, so the config without it is the one that looks
        // different. Not on Linux, where /etc/fonts/conf.d brings it in (twice
        // would scale twice).
        // `withSystemFonts` false (Windows only): the bundled fonts alone, for
        // the start while the system fonts are scanned in the background.
#if defined(_WIN32) || defined(_WIN64)
        // The <dir> and <cachedir> elements of the Windows font folders, by
        // path (GenerateWindowsFontFoldersConfig).
        std::string WindowsFontFoldersXml(bool withFontFolders) {
            std::ostringstream xml;
            if (withFontFolders) {
                const std::string system = GetWindowsFontsFolder();
                xml << "  <dir>" << (system.empty() ? std::string("WINDOWSFONTDIR") : XmlEscape(system)) << "</dir>\n";
                const std::string local = GetEnvUtf8("LOCALAPPDATA");
                xml << "  <dir>" << (local.empty() ? std::string("WINDOWSUSERFONTDIR")
                                                   : XmlEscape(ToFontconfigPath(local + "/Microsoft/Windows/Fonts")))
                    << "</dir>\n";
            }
            // Where LOCAL_APPDATA_FONTCONFIG_CACHE points: the caches written
            // so far stay valid.
            const std::string local = GetEnvUtf8("LOCALAPPDATA");
            xml << "  <cachedir>" << (local.empty() ? std::string("LOCAL_APPDATA_FONTCONFIG_CACHE")
                                                    : XmlEscape(ToFontconfigPath(local + "/fontconfig/cache")))
                << "</cachedir>\n";
            return xml.str();
        }
#endif

        std::string GenerateFontsConf(bool withSystemFonts = true) {
            std::string bundledDir;
            {
                const std::string dir = GetBundledFontsDir();
                std::error_code ec;
                if (std::filesystem::is_directory(UltraCanvas::PathFromUtf8(dir), ec)) {
                    bundledDir = XmlEscape(ToFontconfigPath(dir));
                }
            }

            std::ostringstream conf;
            conf << "<?xml version=\"1.0\"?>\n"
                    "<!DOCTYPE fontconfig SYSTEM \"fonts.dtd\">\n"
                    "<!-- Generated by UltraCanvas: no system fonts.conf was found. -->\n"
                    "<fontconfig>\n";

            if (!bundledDir.empty()) {
                conf << "  <dir>" << bundledDir << "</dir>\n";
            }
#if defined(_WIN32) || defined(_WIN64)
            // The Windows font folders by path, not by fontconfig's keywords
            // (GenerateWindowsFontFoldersConfig).
            conf << WindowsFontFoldersXml(withSystemFonts);
#elif defined(__ANDROID__)
            // System fonts live in fixed directories (no /etc/fonts at all,
            // so this generated config is always the active one on Android).
            conf << "  <dir>/system/fonts</dir>\n"
                    "  <dir>/product/fonts</dir>\n"
                    "  <cachedir prefix=\"xdg\">fontconfig</cachedir>\n"
                    "  <cachedir>~/.fontconfig</cachedir>\n";
#else
            conf << "  <dir>/usr/share/fonts</dir>\n"
                    "  <dir>/usr/local/share/fonts</dir>\n"
                    "  <dir prefix=\"xdg\">fonts</dir>\n"
                    "  <dir>~/.fonts</dir>\n"
                    "  <cachedir prefix=\"xdg\">fontconfig</cachedir>\n"
                    "  <cachedir>~/.fontconfig</cachedir>\n"
                    "  <include ignore_missing=\"yes\">/etc/fonts/conf.d</include>\n";
#endif
#if defined(_WIN32) || defined(_WIN64) || defined(__ANDROID__)
            AppendBitmapScaling(conf);
#endif
            AppendFontAliases(conf);
            conf << "</fontconfig>\n";
            return conf.str();
        }
    } // namespace

#if defined(_WIN32) || defined(_WIN64)
    std::string GetWindowsFontsFolder() {
        std::string windows = GetEnvUtf8("SystemRoot");
        if (windows.empty()) windows = GetEnvUtf8("WINDIR");
        // "fonts" as fontconfig's WINDOWSFONTDIR spells it: the same folder,
        // and the same name for its cache.
        return windows.empty() ? std::string() : ToFontconfigPath(windows + "/fonts");
    }

    std::string GenerateWindowsFontFoldersConfig() {
        return "<?xml version=\"1.0\"?>\n"
               "<!DOCTYPE fontconfig SYSTEM \"fonts.dtd\">\n"
               "<fontconfig>\n" + WindowsFontFoldersXml(true) + "</fontconfig>\n";
    }
#endif

    std::string GenerateFontAliasConfig() {
        std::ostringstream conf;
        conf << "<?xml version=\"1.0\"?>\n"
                "<!DOCTYPE fontconfig SYSTEM \"fonts.dtd\">\n"
                "<fontconfig>\n";
        AppendFontAliases(conf);
        conf << "</fontconfig>\n";
        return conf.str();
    }

    std::string GenerateBitmapScalingConfig() {
        std::ostringstream conf;
        conf << "<?xml version=\"1.0\"?>\n"
                "<!DOCTYPE fontconfig SYSTEM \"fonts.dtd\">\n"
                "<fontconfig>\n";
        AppendBitmapScaling(conf);
        conf << "</fontconfig>\n";
        return conf.str();
    }
#endif // !__APPLE__ || ULTRACANVAS_IOS

    namespace {
        // GetFontSetGeneration's count; the fonts of the start are the second set.
        std::atomic<unsigned long> fontSetGeneration{1};
    }

    unsigned long GetFontSetGeneration() { return fontSetGeneration.load(); }

#if !defined(__APPLE__) || defined(ULTRACANVAS_IOS)
    namespace {
        // The system fonts' scan (SetupBundledFontconfig, Windows): one per process,
        // on a thread of its own. Leaked on purpose - the thread may still be
        // scanning when the process ends.
        struct SystemFontScan {
            std::mutex              mutex;
            std::condition_variable ended;
            SystemFontScanStatus    status;
            FcConfig*               config = nullptr;   // the full set, until it is made current
            bool                    switchWhenDone = false;   // the start went on without it
            std::string             fullConfFile;       // the full set's fonts.conf
            std::function<void(const SystemFontScanStatus&)> onSwitched;
        };

        SystemFontScan& FontScan() {
            static SystemFontScan* scan = new SystemFontScan();
            return *scan;
        }

#if defined(_WIN32) || defined(_WIN64)
        // A path as compared: forward slashes, lower case, no trailing slash.
        std::string FolderKey(std::string s) {
            for (char& c : s) {
                if (c == '\\') c = '/';
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            while (s.size() > 1 && s.back() == '/') s.pop_back();
            return s;
        }

        // How many of `config`'s fonts (system and application sets) are files
        // in `folder`.
        int FontsFromFolder(FcConfig* config, const std::string& folder) {
            if (!config || folder.empty()) return 0;
            const std::string prefix = FolderKey(folder) + "/";
            int count = 0;
            for (FcSetName set : { FcSetSystem, FcSetApplication }) {
                FcFontSet* fonts = FcConfigGetFonts(config, set);
                if (!fonts) continue;
                for (int i = 0; i < fonts->nfont; ++i) {
                    FcChar8* file = nullptr;
                    if (FcPatternGetString(fonts->fonts[i], FC_FILE, 0, &file) == FcResultMatch && file &&
                        FolderKey(reinterpret_cast<const char*>(file)).rfind(prefix, 0) == 0)
                        ++count;
                }
            }
            return count;
        }

        // The font files in a folder (.ttf, .ttc, .otf, .otc), as UTF-8 paths.
        std::vector<std::string> FontFilesIn(const std::string& folder) {
            std::vector<std::string> files;
            std::error_code ec;
            for (std::filesystem::directory_iterator it(PathFromUtf8(folder), ec), end; !ec && it != end;
                 it.increment(ec)) {
                std::string ext = PathToUtf8(it->path().extension());
                for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (ext == ".ttf" || ext == ".ttc" || ext == ".otf" || ext == ".otc")
                    files.push_back(PathToUtf8(it->path()));
            }
            return files;
        }

        // The scan's set has the Windows font folder's fonts, whatever
        // fontconfig's cache of the folder says. A cache is trusted as long
        // as the folder's time stamp is unchanged, and C:\\Windows\\Fonts
        // seldom changes: a cache that once came out empty (a scan that
        // failed, another program's fontconfig) left every later start with
        // the bundled fonts alone. Then the folder is read again past its
        // cache, and as a last resort file by file.
        void MakeSureWindowsFontsAreRead(FcConfig* config) {
            const std::string folder = GetWindowsFontsFolder();
            if (!config || folder.empty()) return;
            const std::vector<std::string> files = FontFilesIn(folder);
            int read = FontsFromFolder(config, folder);
            debugOutput << "UltraCanvas: the system font scan has " << read << " fonts from " << folder
                        << " (" << files.size() << " font files there)" << std::endl;
            if (read > 0 || files.empty()) return;
            FcDirCacheUnlink(reinterpret_cast<const FcChar8*>(folder.c_str()), config);
            FcConfigBuildFonts(config);
            read = FontsFromFolder(config, folder);
            debugOutput << "UltraCanvas: " << folder << " read again past its cache: " << read << " fonts" << std::endl;
            if (read > 0) return;
            for (const std::string& file : files)
                FcConfigAppFontAddFile(config, reinterpret_cast<const FcChar8*>(file.c_str()));
            read = FontsFromFolder(config, folder);
            debugOutput << "UltraCanvas: " << folder << " added file by file: " << read << " fonts" << std::endl;
        }
#endif

        // The full set is the one in use: fontconfig is pointed at its file,
        // so a reload of the configuration - FcInitReinitialize or
        // FcInitBringUptoDate, by whichever library calls it - reads the
        // full set again. FONTCONFIG_FILE named the start's file, the bundled
        // fonts alone, and a reload dropped every system font.
        void PointFontconfigAtFullSet() {
#if defined(_WIN32) || defined(_WIN64)
            std::string file;
            {
                SystemFontScan& scan = FontScan();
                std::lock_guard<std::mutex> lock(scan.mutex);
                file = scan.fullConfFile;
            }
            if (!file.empty()) _putenv_s("FONTCONFIG_FILE", file.c_str());
#endif
        }

        // UI thread: the full set becomes the current one and every window is
        // laid out and drawn again with it.
        void SwitchToSystemFonts() {
            SystemFontScan& scan = FontScan();
            FcConfig* config = nullptr;
            SystemFontScanStatus status;
            std::function<void(const SystemFontScanStatus&)> onSwitched;
            {
                std::lock_guard<std::mutex> lock(scan.mutex);
                config = scan.config;
                scan.config = nullptr;
                status = scan.status;
                onSwitched = scan.onSwitched;
            }
            if (!config) {
                debugOutput << "UltraCanvas: the system font scan failed; the bundled fonts stay"
                            << std::endl;
                return;
            }
            auto* app = UltraCanvasApplicationBase::GetCurrent();
            // Fonts registered at run time are application fonts of the set in
            // use; the new set gets them too (the bundled fonts are a <dir> of it).
            if (app) {
                for (const std::string& fontFile : app->GetRegisteredFontFiles())
                    FcConfigAppFontAddFile(config, reinterpret_cast<const FcChar8*>(fontFile.c_str()));
            }
            FcConfigSetCurrent(config);
            FcConfigDestroy(config);   // the current-config reference keeps it
            PointFontconfigAtFullSet();
            // The emoji font and its rule belong to the set in use: the new
            // one gets them too.
            ApplyEmojiSettings();
#if defined(ULTRACANVAS_HAS_PANGOFT2)
            PangoFontMap* fontMap = pango_cairo_font_map_get_default();
            if (fontMap && PANGO_IS_FC_FONT_MAP(fontMap)) {
                pango_fc_font_map_set_config(PANGO_FC_FONT_MAP(fontMap), FcConfigGetCurrent());
            } else {
                RefreshFontConfiguration();
            }
#else
            RefreshFontConfiguration();
#endif
            RenderContextCairo::InvalidateAllFontMetricsCaches();
            // A new set of fonts: before the windows are laid out again, so
            // a font list sees it then (GetFontSetGeneration).
            ++fontSetGeneration;
            // Laid out and drawn again: a new layout alone repaints nothing,
            // so the boxes drawn for characters the start's fonts lacked
            // stayed on screen until something else redrew them.
            if (app) {
                for (const auto& window : app->GetWindows()) {
                    if (window) window->RefreshAfterFontChange();
                }
            }
            debugOutput << "UltraCanvas: system fonts ready after "
                        << static_cast<long long>(status.ms + 0.5)
                        << " ms; the windows now use them" << std::endl;
#if defined(_WIN32) || defined(_WIN64)
            debugOutput << "UltraCanvas: the font set in use has "
                        << FontsFromFolder(FcConfigGetCurrent(), GetWindowsFontsFolder()) << " fonts from "
                        << GetWindowsFontsFolder() << std::endl;
#endif
            if (onSwitched) onSwitched(status);
        }

        // The scan itself, on its thread: the full config parsed from memory
        // (no path for a code page to get wrong) and its fonts read - from
        // fontconfig's cache when it is warm, from every font file when not.
        [[maybe_unused]] void StartSystemFontScan(const std::string& fullConf, const std::string& fullConfFile) {
            SystemFontScan& scan = FontScan();
            {
                std::lock_guard<std::mutex> lock(scan.mutex);
                if (scan.status.started) return;
                scan.status.started = true;
                scan.fullConfFile = fullConfFile;
            }
            std::thread([fullConf]() {
                const auto start = std::chrono::steady_clock::now();
                FcConfig* config = FcConfigCreate();
                // An error in one element of the configuration (a folder
                // fontconfig cannot resolve) no longer discards the rest:
                // what it holds is built all the same.
                if (config && !FcConfigParseAndLoadFromMemory(config, reinterpret_cast<const FcChar8*>(fullConf.c_str()),
                                                              FcTrue))
                    debugOutput << "UltraCanvas: the system fonts' configuration reported an error; "
                                   "building what it holds" << std::endl;
                const bool ok = config && FcConfigBuildFonts(config);
#if defined(_WIN32) || defined(_WIN64)
                if (ok) MakeSureWindowsFontsAreRead(config);
#endif
                if (!ok && config) {
                    FcConfigDestroy(config);
                    config = nullptr;
                }
                SystemFontScan& scan = FontScan();
                bool post = false;
                {
                    std::lock_guard<std::mutex> lock(scan.mutex);
                    scan.config = config;
                    scan.status.finished = true;
                    scan.status.succeeded = ok;
                    scan.status.ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - start).count();
                    post = scan.switchWhenDone;
                }
                scan.ended.notify_all();
                if (!post) return;   // the start waits for it, or has not asked yet
                if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                    app->PostToUIThread([]() { SwitchToSystemFonts(); });
                }
            }).detach();
        }
    } // namespace
#endif

    bool AdoptSystemFontsWithin(int waitMs) {
#if !defined(__APPLE__) || defined(ULTRACANVAS_IOS)
        SystemFontScan& scan = FontScan();
        FcConfig* config = nullptr;
        {
            std::unique_lock<std::mutex> lock(scan.mutex);
            if (!scan.status.started) return true;
            if (scan.status.adoptedAtStart || scan.switchWhenDone) return scan.status.adoptedAtStart;
            scan.ended.wait_for(lock, std::chrono::milliseconds(waitMs > 0 ? waitMs : 0),
                                [&scan]() { return scan.status.finished; });
            if (!scan.status.finished) {
                // The start goes on with the bundled fonts; the scan's end
                // switches the windows over.
                scan.switchWhenDone = true;
                debugOutput << "UltraCanvas: the system fonts are still being scanned; "
                               "starting with the bundled fonts" << std::endl;
                return false;
            }
            config = scan.config;
            scan.config = nullptr;
            scan.status.adoptedAtStart = config != nullptr;
        }
        if (!config) {
            debugOutput << "UltraCanvas: the system font scan failed; starting with the "
                           "bundled fonts" << std::endl;
            return false;
        }
        FcConfigSetCurrent(config);
        FcConfigDestroy(config);   // the current-config reference keeps it
        PointFontconfigAtFullSet();
        return true;
#else
        (void)waitMs;
        return true;
#endif
    }

    SystemFontScanStatus GetSystemFontScanStatus() {
#if !defined(__APPLE__) || defined(ULTRACANVAS_IOS)
        SystemFontScan& scan = FontScan();
        std::lock_guard<std::mutex> lock(scan.mutex);
        return scan.status;
#else
        return {};
#endif
    }

    void SetSystemFontsSwitchedHandler(std::function<void(const SystemFontScanStatus&)> handler) {
#if !defined(__APPLE__) || defined(ULTRACANVAS_IOS)
        SystemFontScan& scan = FontScan();
        std::lock_guard<std::mutex> lock(scan.mutex);
        scan.onSwitched = std::move(handler);
#else
        (void)handler;
#endif
    }

    void SetupBundledFontconfig() {
#if defined(__APPLE__) && !defined(ULTRACANVAS_IOS)
        // macOS renders text through CoreText - fontconfig is not in the stack.
        // (iOS does not: its Pango is fontconfig and FreeType, as on Android.)
#else
        if (SystemFontconfigConfigFound()) return;

        const std::string dir = RuntimeFontconfigDir();
        if (dir.empty()) {
            debugOutput << "UltraCanvas: no writable directory for a runtime "
                           "fonts.conf" << std::endl;
            return;
        }

        std::error_code ec;
        std::filesystem::create_directories(UltraCanvas::PathFromUtf8(dir), ec);
        if (ec) {
            debugOutput << "UltraCanvas: cannot create " << dir << ": "
                        << ec.message() << std::endl;
            return;
        }

        // Rewrite only when stale - the baked-in bundled-fonts path changes
        // whenever the application is moved, and rewriting invalidates
        // fontconfig's cache for that config.
        auto writeConf = [](const std::string& file, const std::string& contents) {
            bool needsWrite = true;
            {
                std::ifstream existing(UltraCanvas::PathFromUtf8(file), std::ios::binary);
                if (existing) {
                    std::ostringstream current;
                    current << existing.rdbuf();
                    needsWrite = (current.str() != contents);
                }
            }
            if (!needsWrite) return true;
            std::ofstream out(UltraCanvas::PathFromUtf8(file), std::ios::binary | std::ios::trunc);
            if (!out) {
                debugOutput << "UltraCanvas: cannot write runtime fonts.conf to "
                            << file << std::endl;
                return false;
            }
            out << contents;
            if (!out) {
                debugOutput << "UltraCanvas: failed writing runtime fonts.conf to "
                            << file << std::endl;
                return false;
            }
            return true;
        };

        std::string file = dir + "/fonts.conf";
        [[maybe_unused]] const std::string fullFile = file;
        const std::string contents = GenerateFontsConf();
        if (!writeConf(file, contents)) return;

#if defined(_WIN32) || defined(_WIN64)
        // The bundled fonts alone for the start, the system fonts scanned on
        // a thread (see AdoptSystemFontsWithin) - only with bundled fonts to
        // start with: without them the start would have no font at all.
        {
            std::error_code fontsEc;
            if (std::filesystem::is_directory(UltraCanvas::PathFromUtf8(GetBundledFontsDir()), fontsEc)) {
                const std::string startupFile = dir + "/fonts-startup.conf";
                if (writeConf(startupFile, GenerateFontsConf(/*withSystemFonts=*/false))) {
                    file = startupFile;
                    StartSystemFontScan(contents, fullFile);
                }
            }
        }
#endif

        // fontconfig reads FONTCONFIG_FILE through the narrow CRT getenv(), so
        // set it through the CRT (not SetEnvironmentVariable) and keep it UTF-8
        // - UltraCanvas executables embed a manifest selecting the UTF-8 active
        // code page, so a non-ASCII path survives the round trip.
#if defined(_WIN32) || defined(_WIN64)
        const bool environmentSet = (_putenv_s("FONTCONFIG_FILE", file.c_str()) == 0);
#else
        const bool environmentSet = (setenv("FONTCONFIG_FILE", file.c_str(), 1) == 0);
#endif
        if (!environmentSet) {
            debugOutput << "UltraCanvas: could not set FONTCONFIG_FILE=" << file << std::endl;
            return;
        }
        debugOutput << "UltraCanvas: no system fonts.conf found, using generated "
                    << file << std::endl;
#endif
    }


    // ===== RUNTIME FONT REGISTRATION =====

    int RegisterBundledFontsWithoutApplication() {
        // As an application's Initialize: the generated fonts.conf (where the
        // system has none) before fontconfig is first read, then the
        // platform's registration. No windows will switch to the system fonts
        // when their scan ends (Windows), so the tool waits for it - a cold
        // font cache takes many seconds, a warm one a moment.
        SetupBundledFontconfig();
        constexpr int kToolSystemFontsWaitMs = 10 * 60 * 1000;
        const int registered = RegisterPlatformBundledFonts(kToolSystemFontsWaitMs);
        // Pango's default font map sees the fonts registered now (a map made
        // before them would not)
        RefreshFontConfiguration();
        return registered;
    }

    void RefreshFontConfiguration() {
        ++fontSetGeneration;
#if !defined(__APPLE__) || defined(ULTRACANVAS_IOS)
        // FcConfigAppFontAddFile only records the file; the FontSet FcMatch
        // (and therefore Pango) searches is materialised by FcConfigBuildFonts.
        if (FcConfig* cfg = FcConfigGetCurrent()) FcConfigBuildFonts(cfg);
#endif
#if defined(ULTRACANVAS_HAS_PANGOFT2)
        // The font map caches what it has already matched, and every live
        // PangoContext holds a reference to it - so replacing the default map
        // would leave existing windows on the old one. config_changed clears
        // the caches of the map in place instead, which is what makes a
        // just-registered family resolvable in the very next layout.
        PangoFontMap* fontMap = pango_cairo_font_map_get_default();
        if (fontMap && PANGO_IS_FC_FONT_MAP(fontMap)) {
            pango_fc_font_map_config_changed(PANGO_FC_FONT_MAP(fontMap));
            return;
        }
#endif
        // No FontConfig-backed map to signal - macOS, where PangoCoreTextFontMap
        // enumerates the installed families once when it is constructed, and any
        // build without PangoFT2. The only way to see a newly registered family
        // is then a new map: dropping the default has the next
        // pango_cairo_font_map_get_default() build one. Contexts that already
        // exist keep the map they hold until their surface is recreated.
        pango_cairo_font_map_set_default(nullptr);
    }

    // GetInstalledFontFamilies: the names of the installed fonts' catalogue's
    // one enumeration, in UltraCanvasInstalledFonts.cpp.

    bool UltraCanvasApplicationBase::RegisterFontFile(const std::string& fontFilePath) {
        if (fontFilePath.empty()) return false;

        std::error_code ec;
        if (!std::filesystem::exists(UltraCanvas::PathFromUtf8(fontFilePath), ec) || ec) {
            debugOutput << "UltraCanvas: RegisterFontFile: no such file: "
                        << fontFilePath << std::endl;
            return false;
        }

        // Resolved so that two spellings of one file - a relative path and an
        // absolute one, a symlink and its target - are recognised as the same
        // registration rather than handed to the platform twice.
        std::string key = PathToUtf8(std::filesystem::weakly_canonical(UltraCanvas::PathFromUtf8(fontFilePath), ec));
        if (ec || key.empty()) key = fontFilePath;

        {
            std::lock_guard<std::mutex> lk(registeredFontsMutex_);
            if (std::find(registeredFontFiles_.begin(), registeredFontFiles_.end(),
                          key) != registeredFontFiles_.end()) {
                return true;
            }
        }

        if (!RegisterFontFileNative(fontFilePath)) {
            debugOutput << "UltraCanvas: RegisterFontFile: platform rejected "
                        << fontFilePath << std::endl;
            return false;
        }
        RefreshFontConfiguration();
        // Text already on screen in the new family, or in a fallback for a
        // character it covers, is shaped and drawn again.
        for (const auto& window : GetWindows()) {
            if (window) window->RefreshAfterFontChange();
        }

        std::lock_guard<std::mutex> lk(registeredFontsMutex_);
        registeredFontFiles_.push_back(std::move(key));
        return true;
    }

    bool UltraCanvasApplicationBase::IsFontFileRegistered(
            const std::string& fontFilePath) const {
        if (fontFilePath.empty()) return false;
        std::error_code ec;
        std::string key = PathToUtf8(std::filesystem::weakly_canonical(UltraCanvas::PathFromUtf8(fontFilePath), ec));
        if (ec || key.empty()) key = fontFilePath;
        std::lock_guard<std::mutex> lk(registeredFontsMutex_);
        return std::find(registeredFontFiles_.begin(), registeredFontFiles_.end(),
                         key) != registeredFontFiles_.end();
    }

    std::vector<std::string> UltraCanvasApplicationBase::GetRegisteredFontFiles() const {
        std::lock_guard<std::mutex> lk(registeredFontsMutex_);
        return registeredFontFiles_;
    }

    // ===== THE HOST'S LOOK =====

    HostAppearance UltraCanvasApplicationBase::DetectHostAppearanceNative() {
        HostAppearance host = DefaultHostAppearance();
        const FontStyle ui = DetectSystemFontStyleNative();
        const FontStyle mono = DetectMonospacedFontStyleNative();
        if (!ui.fontFamily.empty() && ui.fontSize > 0) host.uiFont = ui;
        if (!mono.fontFamily.empty() && mono.fontSize > 0) host.monoFont = mono;
        return host;
    }

    // The platform's answer with the settings and the override over it.
    HostAppearance UltraCanvasApplicationBase::ReadHostAppearanceWithSettings() {
        HostAppearance host = DetectHostAppearanceNative();
        if (host.uiFont.fontFamily.empty() || host.uiFont.fontSize <= 0) host.uiFont = DefaultHostAppearance().uiFont;
        if (host.monoFont.fontFamily.empty() || host.monoFont.fontSize <= 0) host.monoFont = DefaultHostAppearance().monoFont;
        // The person's choices for every application (Appearance.conf),
        // then their choices for this one (Appearance.<App>.conf, the look
        // SetAppLook wrote), then the one run's override, which wins.
        AppearanceSettings::Load().ApplyTo(host);
        AppearanceSettings own = AppearanceSettings::LoadFor(appName);
        if (!unsavedAppLook_.empty()) own.look = unsavedAppLook_;
        own.ApplyTo(host, "+app");
        ApplyHostAppearanceOverride(host, GetEnvUtf8("ULTRACANVAS_HOST_APPEARANCE"));
        return host;
    }

    namespace {
        // The host's word on light text, handed to the render context when
        // it changes - so a strength an application set itself holds until
        // the person changes the setting - and never over
        // ULTRACANVAS_LIGHT_TEXT_BOOST, which is one run's own choice.
        // True when the strength changed and the windows need a redraw.
        bool ApplyLightTextSetting(const HostAppearance& host) {
            static bool applied = true;   // the render context starts firm
            if (host.firmLightText == applied) return false;
            applied = host.firmLightText;
            if (!GetEnvUtf8("ULTRACANVAS_LIGHT_TEXT_BOOST").empty()) return false;
            RenderContextCairo::SetLightTextBoost(applied ? 1.0 : 0.0);
            return true;
        }
    }

    const HostAppearance& UltraCanvasApplicationBase::GetHostAppearance() {
        if (!hostAppearance_.has_value()) {
            hostAppearance_ = ReadHostAppearanceWithSettings();
            ApplyLightTextSetting(hostAppearance_.value());
        }
        return hostAppearance_.value();
    }

    void UltraCanvasApplicationBase::RefreshHostAppearance() {
        HostAppearance fresh = ReadHostAppearanceWithSettings();
        if (hostAppearance_.has_value() && fresh == hostAppearance_.value()) return;
        const bool first = !hostAppearance_.has_value();
        hostAppearance_ = std::move(fresh);
        if (ApplyLightTextSetting(hostAppearance_.value())) {
            // The theme may be the same one, and then nothing else redraws.
            for (auto& window : windows) if (window) window->RequestRedraw();
        }
        if (first) return;   // nothing changed from anyone's point of view: nobody had read it
        debugOutput << "UltraCanvas: host appearance changed: " << HostAppearanceReport(hostAppearance_.value()) << std::endl;
        // The theme first, so a handler sees the look the host asked for.
        ApplyThemePolicy();
        // A copy: a handler may add or remove handlers.
        const auto handlers = hostAppearanceHandlers_;
        for (const auto& [id, handler] : handlers) {
            if (handler) handler(hostAppearance_.value());
        }
    }

    void UltraCanvasApplicationBase::StartSettingsWatcher() {
        StopSettingsWatcher();
        const std::filesystem::path folder = UltraCanvasSettingsFolder();
        if (folder.empty()) return;
        settingsWatcher_ = std::make_shared<UltraCanvasSettingsWatcher>();
        settingsWatcher_->Watch("Appearance.conf", [this]() { RefreshHostAppearance(); });
        // The application's own file too: a second instance of it, or
        // another program writing it, changes the look here as well.
        if (const std::string own = AppearanceSettings::FileNameFor(appName); !own.empty()) {
            settingsWatcher_->Watch(own, [this]() { RefreshHostAppearance(); });
        }
        const bool native = settingsWatcher_->Start(folder, [this](std::function<void()> task) { PostToUIThread(std::move(task)); });
        if (!native) {
            // No native watch in this build: the stat of a file every five
            // seconds, which is nothing, and a change still arrives.
            std::weak_ptr<UltraCanvasSettingsWatcher> weak = settingsWatcher_;
            settingsPollTimer_ = StartTimer(5000, true, [weak](TimerId) {
                if (auto watcher = weak.lock()) watcher->Poll();
            });
        }
        debugOutput << "UltraCanvas: settings folder " << PathToUtf8(folder) << (native ? " watched" : " polled") << std::endl;
    }

    void UltraCanvasApplicationBase::StopSettingsWatcher() {
        if (settingsPollTimer_ != InvalidTimerId) {
            StopTimer(settingsPollTimer_);
            settingsPollTimer_ = InvalidTimerId;
        }
        if (settingsWatcher_) settingsWatcher_->Stop();
        settingsWatcher_.reset();
    }

    void UltraCanvasApplicationBase::ScheduleHostAppearanceRefresh() {
        // One refresh per burst: Windows sends several WM_SETTINGCHANGE for one
        // switch to dark, AppKit one notification per changed key.
        if (hostAppearanceRefreshPending_.exchange(true)) return;
        PostToUIThread([this]() {
            hostAppearanceRefreshPending_ = false;
            RefreshHostAppearance();
        });
    }

    // ===== THE APPLICATION'S OWN LOOK =====

    std::string UltraCanvasApplicationBase::GetAppLook() const {
        if (!unsavedAppLook_.empty()) return unsavedAppLook_;
        return AppearanceSettings::LoadFor(appName).look;
    }

    bool UltraCanvasApplicationBase::SetAppLook(const std::string& look, std::string* error) {
        if (error) error->clear();
        if (look != "system" && look != "light" && look != "dark") {
            if (error) *error = "the look is system, light or dark";
            return false;
        }
        // Only the look line changes: whatever else the file holds stays.
        AppearanceSettings own = AppearanceSettings::LoadFor(appName);
        own.look = look;
        const bool saved = own.SaveFor(appName, error);
        // Not written (no settings folder, a read-only one): the choice
        // holds for this run all the same.
        unsavedAppLook_ = saved || look == "system" ? std::string() : look;
        debugOutput << "UltraCanvas: the application's own look is " << look
                    << (saved ? "" : " (not saved)") << std::endl;
        // The host read again with the choice over it: the theme policy and
        // the handlers follow when the look changed.
        if (hostAppearance_.has_value()) RefreshHostAppearance();
        return saved;
    }

    // ===== THE THEME POLICY =====

    void UltraCanvasApplicationBase::SetThemePolicy(ThemePolicy policy) {
        themePolicy_ = policy;
        if (themePolicyApplied_) ApplyThemePolicy();
    }

    void UltraCanvasApplicationBase::SetThemeProvider(std::function<UltraCanvasTheme(const HostAppearance&)> provider) {
        themeProvider_ = std::move(provider);
        if (themePolicyApplied_ && themePolicy_ == ThemePolicy::Own) ApplyThemePolicy();
    }

    bool UltraCanvasApplicationBase::ThemeIsFromPolicy() const {
        return !policyThemeName_.empty() && UltraCanvasTheme::Current().name == policyThemeName_;
    }

    void UltraCanvasApplicationBase::ApplyThemePolicy() {
        // The application set a theme of its own since the policy last set
        // one: it has taken over, whatever the policy says.
        if (themePolicyApplied_ && !policyThemeName_.empty() && !ThemeIsFromPolicy()) {
            policyThemeName_.clear();
            return;
        }
        const HostAppearance& host = GetHostAppearance();
        UltraCanvasTheme theme;
        switch (themePolicy_) {
            case ThemePolicy::FollowHost:
                theme = UltraCanvasTheme::FromHost(host);
                break;
            case ThemePolicy::Light:
            case ThemePolicy::Dark: {
                HostAppearance fixed = host;
                fixed.dark = themePolicy_ == ThemePolicy::Dark;
                theme = UltraCanvasTheme::FromHost(fixed);
                break;
            }
            case ThemePolicy::Own:
                if (!themeProvider_) { themePolicyApplied_ = true; return; }
                theme = themeProvider_(host);
                break;
        }
        const bool again = themePolicyApplied_;
        themePolicyApplied_ = true;
        policyThemeName_ = theme.name;
        // Under a policy the elements follow the theme by default, so the
        // whole window takes the look; an Own application decides itself
        if (themePolicy_ != ThemePolicy::Own) UltraCanvasUIElement::SetFollowThemeByDefault(true);
        UltraCanvasTheme::SetCurrent(theme);
        // Initialize reports the first theme itself; a later one - a
        // policy or provider set after it, a change of the desktop - here.
        if (again) {
            debugOutput << "UltraCanvas: theme " << theme.name << " ("
                        << (themePolicy_ == ThemePolicy::FollowHost ? "follows the host"
                            : themePolicy_ == ThemePolicy::Light ? "light" : themePolicy_ == ThemePolicy::Dark ? "dark" : "the application's own")
                        << "), font " << theme.fonts.ui.fontFamily << " " << theme.fonts.ui.fontSize << std::endl;
        }
    }

    int UltraCanvasApplicationBase::AddHostAppearanceHandler(HostAppearanceHandler handler) {
        if (!handler) return 0;
        const int id = nextHostAppearanceHandlerId_++;
        hostAppearanceHandlers_.emplace_back(id, std::move(handler));
        return id;
    }

    void UltraCanvasApplicationBase::RemoveHostAppearanceHandler(int id) {
        hostAppearanceHandlers_.erase(
            std::remove_if(hostAppearanceHandlers_.begin(), hostAppearanceHandlers_.end(),
                           [id](const auto& entry) { return entry.first == id; }),
            hostAppearanceHandlers_.end());
    }

    FontStyle UltraCanvasApplicationBase::GetSystemFontStyle() {
        if (cachedSystemFontStyle_.has_value()) return cachedSystemFontStyle_.value();
        return GetHostAppearance().uiFont;
    }

    FontStyle UltraCanvasApplicationBase::GetDefaultMonospacedFontStyle() {
        if (cachedMonospacedFontStyle_.has_value()) return cachedMonospacedFontStyle_.value();
        return GetHostAppearance().monoFont;
    }

    void UltraCanvasApplicationBase::SetSystemFontStyle(const FontStyle& style) {
        if (style.fontFamily.empty() || style.fontSize <= 0) return;
        cachedSystemFontStyle_ = style;
    }

    void UltraCanvasApplicationBase::SetDefaultMonospacedFontStyle(const FontStyle& style) {
        if (style.fontFamily.empty() || style.fontSize <= 0) return;
        cachedMonospacedFontStyle_ = style;
    }

    namespace {
        // The window was configured with the framework's default background
        // (WindowConfig::backgroundColor untouched): the theme's ground is
        // its colour while the policy's theme is in force.
        bool UsesDefaultBackground(const UltraCanvasWindowBase& window) {
            const Color& c = window.GetConfig().backgroundColor;
            return c.r == Colors::WindowBackground.r && c.g == Colors::WindowBackground.g
                && c.b == Colors::WindowBackground.b && c.a == Colors::WindowBackground.a;
        }
    }

    bool UltraCanvasApplicationBase::Initialize(const std::string& app) {
        appName = app;

        // Read now, so no program started from here inherits it.
        LaunchScreen startedOn;
        if (GetStartScreen(startedOn)) {
            debugOutput << "UltraCanvas: started from the monitor " << LaunchScreenToText(startedOn) << std::endl;
        }
        // What this application starts opens on the monitor the person is
        // working on in it; a desktop sets a provider of its own.
        if (!HasLaunchScreenProvider()) {
            SetLaunchScreenProvider([](LaunchScreen& screen) {
                UltraCanvasWindowBase* active = UltraCanvasWindowBase::FindActiveWindow();
                if (!active || !active->IsCreated()) return false;
                active->GetScreenBounds(screen.x, screen.y, screen.width, screen.height);
                return screen.IsValid();
            });
        }

        // A theme change reaches every element of every window (the ones
        // that follow the theme re-style themselves) and the tooltips
        if (themeHandler == 0) {
            themeHandler = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme& theme) {
                UltraCanvasTooltipManager::SetStyle(TooltipStyle::FromTheme(theme, UltraCanvasTooltipManager::GetStyle()));
                for (auto& window : windows) {
                    if (!window) continue;
                    // A window built with the default background shows the
                    // theme's ground while the policy's theme is in force,
                    // so a dark theme is not a dark panel on a light window.
                    if (ThemeIsFromPolicy() && UsesDefaultBackground(*window)) window->SetBackgroundColor(theme.roles.ground);
                    window->OnThemeChanged(theme);
                    // Another width of the scrollbars is another width of
                    // everything beside them, whoever styled it.
                    if (!(theme.shape == laidOutShape_)) window->InvalidateSubtree();
                    window->RequestRedraw();
                }
                laidOutShape_ = theme.shape;
            });
            laidOutShape_ = UltraCanvasTheme::Current().shape;
        }

        // Each step's time, for GetStartupTimings(): a slow start is usually
        // one of these (a font cache rebuilt, a virus scanner reading every
        // library), and an application cannot see inside this call.
        startupTimings.clear();
        auto stepStart = std::chrono::steady_clock::now();
        auto endStep = [this, &stepStart](const char* stage) {
            const auto now = std::chrono::steady_clock::now();
            const double ms = std::chrono::duration<double, std::milli>(now - stepStart).count();
            startupTimings.push_back({stage, ms});
            debugOutput << "UltraCanvas: startup step " << stage << " took "
                        << static_cast<long long>(ms + 0.5) << " ms" << std::endl;
            stepStart = now;
        };

        // Must run before anything can touch fontconfig - the image subsystem
        // (vips -> pango) and every native backend below do.
        SetupBundledFontconfig();
        endStep("fontconfig setup");

        UCImage::InitializeImageSubsysterm(appName.c_str());
        // ImageMagick's start-up (seconds on Windows) on a thread of its own,
        // not on the first TGA / PCX / PSD the user opens.
        UCImage::WarmUpImageMagickInBackground();
        endStep("image subsystem");

        // Every connection follows the proxy settings shared by all
        // UltraCanvas applications (Proxy.conf; the system's proxy until one
        // is chosen) - read when the first connection is made, not here.
        UseSharedProxySettings();

        // The translation catalogues (UltraLocalisation): the shipped tree
        // under media/locale/, the person's overrides and Language.conf in
        // the UltraCanvas settings folder, the language from --lang /
        // ULTRACANVAS_LANG / Language.conf / the desktop's languages. Before
        // the native backend, so the first window is built translated.
        {
            const std::filesystem::path settings = UltraCanvasSettingsFolder();
            UltraLocalisation::SetFolders(NormalizePath(GetResourcesDir() + "media/locale/"),
                                          settings.empty() ? std::string() : PathToUtf8(settings));
            UltraLocalisation::Initialize(appName, SystemLanguageTags());
            debugOutput << "UltraCanvas: language " << UltraLocalisation::CurrentLanguage()
                        << " (" << UltraLocalisation::EntryCount(LocalisationOrigin::Application) << " application, "
                        << UltraLocalisation::EntryCount(LocalisationOrigin::Base) << " base, "
                        << UltraLocalisation::EntryCount(LocalisationOrigin::Standard) << " standard entries)" << std::endl;
        }
        endStep("translation catalogues");

        const bool nativeOk = InitializeNative();
        endStep("native backend");
        if (nativeOk) {
            // Register bundled DejaVu fonts before any text rendering / default
            // detection runs, so platform Detect*FontStyleNative() can return
            // the just-registered families.
            LoadBundledFontsNative();
            ++fontSetGeneration;   // what was measured before the start knew other fonts
            // The host's look, read once the bundled fonts are registered (a
            // platform's font detector may answer one of them), reported.
            debugOutput << "UltraCanvas: host appearance " << HostAppearanceReport(GetHostAppearance()) << std::endl;
            // The theme the policy asks for, before the first window.
            ApplyThemePolicy();
            debugOutput << "UltraCanvas: theme " << UltraCanvasTheme::Current().name << " ("
                        << (themePolicy_ == ThemePolicy::FollowHost ? "follows the host"
                            : themePolicy_ == ThemePolicy::Light ? "light" : themePolicy_ == ThemePolicy::Dark ? "dark" : "the application's own")
                        << "), font " << UltraCanvasTheme::Current().fonts.ui.fontFamily << " "
                        << UltraCanvasTheme::Current().FontSize(ThemeTextRole::Body) << std::endl;
            // Appearance.conf as a live setting: a change reaches this
            // application as a change of the desktop does.
            StartSettingsWatcher();
            endStep("bundled and system fonts");

            if (!InitializeClipboard()) {
                debugOutput << "UltraCanvas: Failed to initialize clipboard" << std::endl;
            }
            endStep("clipboard");

            // Auto-set default window icon if available
            std::string iconPath = GetDefaultIcon();
            if (std::filesystem::exists(UltraCanvas::PathFromUtf8(iconPath))) {
                SetDefaultWindowIcon(iconPath);
                debugOutput << "UltraCanvas: Default window icon set to: " << iconPath << std::endl;
            }
#ifdef UCAPP_ICON_PATH
            else {
                // Fallback to app-specific icon defined at build time
                std::string appIconPath = NormalizePath(GetResourcesDir() + UCAPP_ICON_PATH);
                if (std::filesystem::exists(UltraCanvas::PathFromUtf8(appIconPath))) {
                    SetDefaultWindowIcon(appIconPath);
                    debugOutput << "UltraCanvas: App icon set to: " << appIconPath << std::endl;
                } else {
                    debugOutput << "UltraCanvas: App icon not found at: " << appIconPath << std::endl;
                }
            }
#else
            else {
                debugOutput << "UltraCanvas: Default icon not found at: " << iconPath << std::endl;
            }
#endif
            endStep("default window icon");

            return true;
        } else {
            debugOutput << "UltraCanvas: Failed to initialize application" << std::endl;
            return false;
        }
    }

    namespace {
        // Set from a signal handler, read by the loop. The handler touches
        // lock-free atomics, the clock and write(), nothing else.
        std::atomic<bool> g_exitRequestedFromSignal{false};
        // When the signal not answered yet arrived (steady clock, ms); 0: none.
        std::atomic<long long> g_exitSignalledAt{0};
        std::atomic<int> g_signalWakeDescriptor{-1};
        static_assert(std::atomic<bool>::is_always_lock_free && std::atomic<int>::is_always_lock_free);
    }

    void UltraCanvasApplicationBase::RequestExitFromSignal() {
        const int interrupted = errno;   // belongs to the code the signal broke into
        const long long now = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
        long long first = 0;
        if (!g_exitSignalledAt.compare_exchange_strong(first, now) && now - first >= SignalPatience.count())
            std::_Exit(EXIT_FAILURE);
        g_exitRequestedFromSignal.store(true);
#ifdef __linux__
        // An idle loop waits without an end, and the signal interrupts that
        // wait only on the main thread and only once it has begun.
        const int fd = g_signalWakeDescriptor.load();
        if (fd >= 0) {
            const std::uint64_t one = 1;
            [[maybe_unused]] const ssize_t written = ::write(fd, &one, sizeof(one));
        }
#endif
        errno = interrupted;
    }

    bool UltraCanvasApplicationBase::IsExitSignalled() {
        return g_exitRequestedFromSignal.load();
    }

    void UltraCanvasApplicationBase::SetSignalWakeDescriptor(int fd) {
        g_signalWakeDescriptor.store(fd);
    }

    void UltraCanvasApplicationBase::RunOnce() {
        // Service native events (X11 + wakeup + registered fd watches), then drain
        // the UI event queue, fire timers, run PostToUIThread tasks, and render.
        // Factored out of Run() so a host embedding UltraCanvas under its own event
        // loop (e.g. Ladybird's Core::EventLoop bridge) can drive one iteration.
        // A signal's exit request is honoured here, on the main thread, where
        // logging and the exit-request callback are safe.
        if (g_exitRequestedFromSignal.exchange(false)) {
            // Refused is answered too: the next signal asks anew.
            if (!RequestExit()) g_exitSignalledAt.store(0);
            if (!running) return;
        }
        CollectAndProcessNativeEvents();
        ProcessEvents();
        ProcessTimers();
        ProcessPostedTasks();

        std::erase_if(windows, [](const auto& w) {
            return (w->GetState() == WindowState::Closed && w->GetConfig().deleteOnClose);
        });

        for (auto it = windows.begin(); it != windows.end(); it++) {
            auto window = it->get();
            if (window->IsVisible()) {
                window->UpdateAndRender();
            }
        }

        // Clean up stale modal windows (expired weak_ptrs)
        activeModalWindows.erase(
            std::remove_if(activeModalWindows.begin(), activeModalWindows.end(),
                [](const std::weak_ptr<UltraCanvasWindowBase>& w) {
                    return w.expired();
                }),
            activeModalWindows.end());

        if (auto clipbrd = GetClipboard())
            clipbrd->Update();
        if (eventLoopCallback)
            eventLoopCallback();

        RunInEventLoop();
    }

    void UltraCanvasApplicationBase::CloseAllWindows() {
        // A copy: a window that closes takes itself out of `windows`.
        const std::vector<std::shared_ptr<UltraCanvasWindowBase>> open = windows;
        for (const auto& window : open) {
            if (window) window->Close();
        }
    }

    void UltraCanvasApplicationBase::DestroyWindows() {
        // The settings folder's watch ends here too, for an application that
        // never ran its main loop (whose end stops it): a change reported on
        // the watch's thread wakes the event loop, which is the platform
        // part's and is gone when ~UltraCanvasApplicationBase runs.
        StopSettingsWatcher();
        // Take the list away first: a window's destructor unregisters itself,
        // and it must not touch a vector that is already being emptied.
        std::vector<std::shared_ptr<UltraCanvasWindowBase>> open;
        open.swap(windows);
        open.clear();
    }

    void UltraCanvasApplicationBase::Run() {
        debugOutput << "UltraCanvasBaseApplication::Run Starting app" << std::endl;
        if (!initialized) {
            debugOutput << "UltraCanvas: Cannot run - application not initialized" << std::endl;
            return;
        }

        running = true;

        // Start the event processing thread
        RunBeforeMainLoop();

        // A test that starts the program and must see it end: after this
        // many milliseconds every window is asked to close, the way the
        // window manager would ask, so the application's own close path
        // runs (the size saved, the settings written) and Run returns.
        if (const char* closeAfter = std::getenv("ULTRACANVAS_CLOSE_AFTER_MS")) {
            const long ms = std::strtol(closeAfter, nullptr, 10);   // locale-ok: digits only
            if (ms > 0) {
                debugOutput << "UltraCanvas: ULTRACANVAS_CLOSE_AFTER_MS=" << ms
                            << " - every window closes after that" << std::endl;
                StartTimer(static_cast<unsigned int>(ms), false, [this](TimerId) { CloseAllWindows(); });
            }
        }

        debugOutput << "UltraCanvas: Starting main loop..." << std::endl;
        try {
            while (running && !windows.empty()) {
                RunOnce();
            }
        } catch (const std::exception& e) {
            debugOutput << "UltraCanvas: Exception in main loop: " << e.what() << std::endl;
        }

        // Clean shutdown
        debugOutput << "UltraCanvas: Main loop ended, performing cleanup..." << std::endl;
        //StopEventThread();

        debugOutput << "UltraCanvas: Destroying all windows..." << std::endl;
        while (!windows.empty()) {
            try {
                auto window = windows.back();
                window->PerformClose();
                windows.pop_back();
            } catch (const std::exception& e) {
                debugOutput << "UltraCanvas: Exception destroying window: " << e.what() << std::endl;
            }
        }

        if (onApplicationExit) {
            onApplicationExit();
        }

        initialized = false;
        debugOutput << "UltraCanvas: main loop completed, shutting down.." << std::endl;
        
        ShutdownClipboard();
        StopSettingsWatcher();
        ShutdownNative();

        UltraCanvasExportPreview::FinishBackgroundWork();
        UCImage::ShutdownImageSubsysterm();
        RunAfterMainLoop();
    }

    bool UltraCanvasApplicationBase::RequestExit() {
        debugOutput << "UltraCanvas: application exit requested" << std::endl;
        if (onApplicationExitRequest) {
            if (onApplicationExitRequest()) {
                Exit();
                return true;
            } else {
                debugOutput << "UltraCanvas: application exit requested denied" << std::endl;
                return false;
            }
        } else {
            Exit();
            return true;
        }
    }

    void UltraCanvasApplicationBase::NotifyDisplayLost() {
        if (displayLost) return;
        displayLost = true;
        if (onDisplayLost) onDisplayLost();
    }

    void UltraCanvasApplicationBase::Exit() {
        debugOutput << "UltraCanvas: application exit (set running=false)" << std::endl;
        running = false;
    }

    void UltraCanvasApplicationBase::PushEvent(const UCEvent& event) {
        {
            std::lock_guard<std::mutex> lock(eventQueueMutex);
            eventQueue.push_back(event);
        }
        eventCondition.notify_one();
        WakeUpEventLoop();
    }

    bool UltraCanvasApplicationBase::PopEvent(UCEvent& event) {
        std::lock_guard<std::mutex> lock(eventQueueMutex);
        if (eventQueue.empty()) {
            return false;
        }

        event = eventQueue.front();
        eventQueue.pop_front();
        return true;
    }

    void UltraCanvasApplicationBase::ProcessEvents() {
        UCEvent event;
        int processedEvents = 0;

        while (PopEvent(event) && processedEvents < 100) {
            processedEvents++;
            if (!running) {
                break;
            }
            DispatchEvent(event);

            if (event.type == UCEventType::MouseUp && capturedMouseButtonDown == event.button) {
                ReleaseMouse();
            }
        }
    }

    void UltraCanvasApplicationBase::WaitForEvents(int timeoutMs) {
        std::unique_lock<std::mutex> lock(eventQueueMutex);
        if (timeoutMs < 0) {
            eventCondition.wait(lock, [this] { return !eventQueue.empty() || !running; });
        } else {
            eventCondition.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                                    [this] { return !eventQueue.empty() || !running; });
        }
    }

    // ===== WINDOW MANAGEMENT =====
    void UltraCanvasApplicationBase::RegisterWindow(const std::shared_ptr<UltraCanvasWindowBase>& window) {
        if (window && window->GetNativeHandle() != 0) {
            windows.push_back(window);
            if (ThemeIsFromPolicy() && UsesDefaultBackground(*window)) {
                window->SetBackgroundColor(UltraCanvasTheme::Current().roles.ground);
            }
            debugOutput << "UltraCanvas: Window registered with Native ID: " << window->GetNativeHandle() << std::endl;

            // Auto-register modal windows
            if (window->GetConfig().modal) {
                RegisterModalWindow(window);
            }
        }
    }

    void UltraCanvasApplicationBase::CleanupWindowReferences(UltraCanvasWindowBase* win) {
        if (touchScroll.window == win) {
            touchScroll = TouchScrollState{};
            CancelTouchHold();
        }
        if (touchFling.scroller && touchFling.scroller->GetWindow() == win) StopTouchFling();
        UnregisterModalWindow(win);
        // A tooltip of the window goes with it, and so does the tooltip's own
        // window, which would otherwise outlive it and keep Run() going.
        UltraCanvasTooltipManager::ForgetWindow(win);
        // Called from PerformClose() while the window is still alive, so the weak_ptrs
        // can still be locked and compared here.
        windowFocusHistory.Remove(win);
        if (focusedWindow.lock().get() == win) {
            focusedWindow.reset();

            // if (win->IsFocused()) {
            //     auto parentWin = win->GetParentWindow();
            //     if (parentWin && parentWin->IsVisible()) {
            //         auto parentWinState = parentWin->GetState();
            //         if ( parentWinState == WindowState::Normal || parentWinState == WindowState::Maximized || parentWinState == WindowState::Fullscreen) {
            //             parentWin->RaiseAndFocus();
            //             focusedWindow = parentWin->GetWindowWeakPtr();
            //         }
            //     }
            // }
        }
        if (capturedElement && capturedElement->GetWindow() == win) {
            ReleaseMouse();
        }
        if (hoveredElement && hoveredElement->GetWindow() == win) {
            hoveredElement = nullptr;
        }
        debugOutput << "UltraCanvas: window found and unregistered successfully" << std::endl;
    }

    void UltraCanvasApplicationBase::RedrawPointedViews(UltraCanvasUIElement* left, UltraCanvasUIElement* entered) {
        if (UltraCanvasTheme::Current().shape.scrollbar.alwaysShown) return;
        auto isIn = [](const CSSLayout::Element* element, const UltraCanvasUIElement* view) {
            while (element && element != view) element = element->Parent();
            return element != nullptr;
        };
        // What the pointer is over in both cases keeps its bars as they are.
        for (auto [from, other] : {std::pair{left, entered}, std::pair{entered, left}}) {
            for (UltraCanvasUIElement* view = from; view && !isIn(other, view);
                 view = dynamic_cast<UltraCanvasUIElement*>(view->Parent())) {
                view->RequestRedraw();
            }
        }
    }

    void UltraCanvasApplicationBase::CleanupElementReferences(UltraCanvasUIElement* elem) {
        // Called from ~UltraCanvasUIElement

        {
            std::lock_guard<std::mutex> lock(eventQueueMutex);
            for (auto &eventsIt: eventQueue) {
                if (eventsIt.targetElement == elem) {
                    eventsIt.targetElement = nullptr;
                }
            }
        }

        if (currentEvent.targetElement == elem) {
            currentEvent.targetElement = nullptr;
        }

        if (capturedElement == elem) {
            ReleaseMouse();
        }
        // The finger's scroll goes on moving nothing; a fling stops.
        if (touchScroll.pressed == elem) touchScroll.pressed = nullptr;
        if (touchScroll.scroller == elem) touchScroll.scroller = nullptr;
        if (touchFling.scroller == elem) StopTouchFling();
        if (hoveredElement == elem) {
            hoveredElement = nullptr;
        }
        for (auto* chain : PressChains()) {
            std::replace(chain->begin(), chain->end(), elem, static_cast<UltraCanvasUIElement*>(nullptr));
        }
        // Forget the element as any window's focus, not only the window it
        // names now: an element whose window pointer was already cleared or
        // moved could otherwise stay a window's focused element after it was
        // freed, and the next focus change walked its freed parent chain
        // (the Demo crashed in IsDescendantOf when leaving the Album page).
        UltraCanvasWindowBase::ForgetFocusedElement(elem);
    }

    // ===== MODAL WINDOW MANAGEMENT =====
    UltraCanvasWindowBase* UltraCanvasApplicationBase::GetCurrentModalWindow() {
        for (auto it = activeModalWindows.rbegin(); it != activeModalWindows.rend(); ++it) {
            auto locked = it->lock();
            if (!locked) continue;
            // Native visibility, not the CSS display flag: a window that is not
            // mapped on screen (never shown, hidden, or unmapped by the WM) must
            // never block the application's input as an invisible modal.
            if (!locked->IsWindowVisible()) continue;
            auto state = locked->GetState();
            if (state == WindowState::Closing || state == WindowState::Closed) continue;
            return locked.get();
        }
        return nullptr;
    }

    bool UltraCanvasApplicationBase::HasActiveModalWindow() {
        return GetCurrentModalWindow() != nullptr;
    }

    bool UltraCanvasApplicationBase::HandleModalWindowEvents(const UCEvent& event, UltraCanvasWindow*& targetWindow) {
        auto* modalWindow = GetCurrentModalWindow();
        if (!modalWindow) return false;
        // The modal window's own title bar, where that is a window of its
        // own (an embedded window manager's), is part of it: a press there
        // closes or moves the dialog. It was swallowed like a press on any
        // other window, so a modal dialog could be neither closed by its
        // close button nor moved.
        const bool toModal = targetWindow == modalWindow ||
                             (targetWindow && WindowDecoratedBy(targetWindow) == modalWindow);

        switch (event.type) {
            case UCEventType::MouseDown:
            case UCEventType::MouseDoubleClick:
                // A click on another window while a modal is active: bring the
                // modal back to the front so the user sees what is blocking the
                // application instead of the click being swallowed silently
                // (the modal can be buried when the WM restacks windows, e.g.
                // after its transient parent went away).
                if (!toModal) {
                    modalWindow->RaiseAndFocus();
                    return true;
                }
                break;
            case UCEventType::MouseUp:
            case UCEventType::MouseMove:
            case UCEventType::MouseWheel:
            case UCEventType::MouseEnter:
            case UCEventType::MouseLeave:
                if (!toModal) return true;
                break;
            case UCEventType::KeyDown:
            case UCEventType::KeyUp:
            case UCEventType::TextInput:
            case UCEventType::TextComposition:
                // A key the system delivered to a blocked window (focus follows
                // the pointer, or no window manager gave the dialog the focus)
                // goes to the modal: Escape and Return reach the dialog, typing
                // reaches its field, instead of being dropped.
                if (targetWindow != modalWindow) {
                    auto* modalAsWindow = dynamic_cast<UltraCanvasWindow*>(modalWindow);
                    if (!modalAsWindow) return true;
                    targetWindow = modalAsWindow;
                }
                break;
            case UCEventType::WindowFocus:
                if (targetWindow && !toModal) {
                    modalWindow->RaiseAndFocus();
                    return true;
                }
                break;
            default:
                return false;
        }
        return false;
    }

    void UltraCanvasApplicationBase::RegisterModalWindow(const std::shared_ptr<UltraCanvasWindowBase>& window) {
        if (window) {
            activeModalWindows.push_back(window);
        }
    }

    void UltraCanvasApplicationBase::UnregisterModalWindow(UltraCanvasWindowBase* window) {
        std::erase_if(activeModalWindows,
            [window](const std::weak_ptr<UltraCanvasWindowBase>& w) {
                auto locked = w.lock();
                return !locked || locked.get() == window;
            }
        );
    }

    void UltraCanvasApplicationBase::CloseChildWindows(UltraCanvasWindowBase* parent) {
        // Collect first: each child's PerformClose() recurses back here for its
        // own children and mutates the focus/modal bookkeeping while we iterate.
        // Holding shared_ptr copies keeps the children alive through the loop.
        std::vector<std::shared_ptr<UltraCanvasWindowBase>> children;
        for (auto& w : windows) {
            if (w && w.get() != parent && w->GetConfig().parentWindow == parent) {
                children.push_back(w);
            }
        }
        for (auto& child : children) {
            auto state = child->GetState();
            if (state == WindowState::Closing || state == WindowState::Closed) continue;
            debugOutput << "UltraCanvas: closing child window " << child.get()
                        << " of closing parent " << parent << std::endl;
            child->PerformClose();
        }
    }

    bool UltraCanvasApplicationBase::ClosingEndsApplication(UltraCanvasWindowBase* window) {
        for (const auto& other : windows) {
            if (!other || other.get() == window) continue;
            const WindowState state = other->GetState();
            if (state == WindowState::Closing || state == WindowState::Closed) continue;
            // A tooltip's or a popup's window is not one of the application's windows
            if (other->GetConfig().type == WindowType::Tooltip || other->GetConfig().type == WindowType::Popup) continue;
            // Up the parent chain, comparing pointers first: a parent that is
            // no longer registered is gone, and is not read.
            bool goesWithIt = false;
            UltraCanvasWindowBase* p = other->GetConfig().parentWindow;
            while (p) {
                if (p == window) { goesWithIt = true; break; }
                if (!IsWindowRegistered(p)) break;
                p = p->GetConfig().parentWindow;
            }
            if (!goesWithIt) return false;
        }
        return true;
    }

    void UltraCanvasApplicationBase::UnregisterWindow(UltraCanvasWindowBase* window) {
        std::erase_if(windows, 
            [window](const std::shared_ptr<UltraCanvasWindowBase>& w) {
                return w.get() == window;
            }
        );
    }
    
    bool UltraCanvasApplicationBase::IsWindowRegistered(UltraCanvasWindowBase* window) {
        return (std::find_if(windows.begin(), windows.end(), 
            [window](const std::shared_ptr<UltraCanvasWindowBase>& w) {
                return w.get() == window;
            }
        ) != windows.end());
    }

    UltraCanvasWindow* UltraCanvasApplicationBase::FindWindow(NativeWindowHandle nativeHandle) {
        auto it = std::find_if(windows.begin(), windows.end(),
                               [nativeHandle](const std::shared_ptr<UltraCanvasWindowBase>& ptr) {
                                   return ptr->GetNativeHandle() == nativeHandle;
                               });

        if (it != windows.end()) {
           return (UltraCanvasWindow*)(it->get());
        } else {
            return nullptr;
        }
    }

    UltraCanvasWindow* UltraCanvasApplicationBase::GetFocusedWindow() {
        return static_cast<UltraCanvasWindow*>(focusedWindow.lock().get());
    }

    UltraCanvasUIElement* UltraCanvasApplicationBase::GetFocusedElement() {
        if (auto fw = focusedWindow.lock()) {
            return fw->GetFocusedElement();
        }
        return nullptr;
    }

    std::vector<UCKeys> UltraCanvasApplicationBase::GetPressedKeys() const {
        std::vector<UCKeys> pressed;
        for (int key = 0; key < KeyStateCount; ++key) {
            if (keyStates[key]) {
                pressed.push_back(static_cast<UCKeys>(key));
            }
        }
        return pressed;
    }

    void UltraCanvasApplicationBase::ClearKeyboardState() {
        memset(keyStates, 0, sizeof(keyStates));
        shiftHeld = false;
        ctrlHeld = false;
        altHeld = false;
        metaHeld = false;
    }

    void UltraCanvasApplicationBase::SetFocusedWindowInternal(UltraCanvasWindowBase* window) {
        auto current = focusedWindow.lock();
        if (current.get() == window) {
            // No focus change, but make sure the window is at the front of the
            // history (covers the very first focus after window creation).
            if (current) windowFocusHistory.Touch(current);
            return;
        }
        if (current) {
            UCEvent blurEvent;
            blurEvent.type = UCEventType::WindowBlur;
            DispatchEventToElement(current.get(), blurEvent);
        }
        if (window) {
            UCEvent focusEvent;
            focusEvent.type = UCEventType::WindowFocus;
            DispatchEventToElement(window, focusEvent);
            focusedWindow = window->GetWindowWeakPtr();
            if (auto shared = focusedWindow.lock()) {
                windowFocusHistory.Touch(shared);
            }
        } else {
            focusedWindow.reset();
        }
    }

    // ===== JUMP TO LAST WINDOW =====
    bool UltraCanvasApplicationBase::JumpToLastWindow() {
        // A modal window owns the interaction; switching away would bypass it.
        if (HasActiveModalWindow()) {
            return false;
        }

        auto* current = focusedWindow.lock().get();
        auto eligible = [](const std::shared_ptr<UltraCanvasWindowBase>& w) {
            if (!w->IsCreated()) return false;
            auto state = w->GetState();
            if (state == WindowState::Closing || state == WindowState::Closed ||
                state == WindowState::Hidden) {
                return false;
            }
            // Popup windows (menus, dropdowns) and the tooltip's window are
            // transient — never jump targets.
            if (w->GetConfig().type == WindowType::Popup || w->GetConfig().type == WindowType::Tooltip) return false;
            return w->IsWindowVisible() || state == WindowState::Minimized;
        };

        auto target = windowFocusHistory.FindMostRecent(current, eligible);
        if (!target) {
            // No usable history yet (e.g. shortcut pressed right after startup):
            // fall back to the first other eligible registered window.
            for (const auto& w : windows) {
                if (w.get() != current && eligible(w)) {
                    target = w;
                    break;
                }
            }
        }
        if (!target) {
            return false;
        }

        if (target->GetState() == WindowState::Minimized) {
            target->Restore();
        }
        target->RaiseAndFocus();

        // Update focus bookkeeping immediately instead of waiting for the
        // asynchronous native focus notification, so repeated triggers toggle
        // between the two most recent windows predictably. The native
        // WindowFocus event that arrives later becomes a no-op. The target
        // window keeps its _focusedElement, so keyboard input resumes in the
        // element (input field) that was focused when the window was left.
        SetFocusedWindowInternal(target.get());
        return true;
    }

    void UltraCanvasApplicationBase::SetJumpToLastWindowKey(UCKeys key, bool ctrl, bool shift,
                                                            bool alt, bool meta) {
        jumpLastWindowKeyEnabled = (key != UCKeys::Unknown);
        jumpLastWindowKey = key;
        jumpLastWindowKeyCtrl = ctrl;
        jumpLastWindowKeyShift = shift;
        jumpLastWindowKeyAlt = alt;
        jumpLastWindowKeyMeta = meta;
    }

    void UltraCanvasApplicationBase::ClearJumpToLastWindowKey() {
        jumpLastWindowKeyEnabled = false;
        jumpLastWindowKey = UCKeys::Unknown;
    }

    void UltraCanvasApplicationBase::SetJumpToLastWindowMouseButton(UCMouseButton button) {
        jumpLastWindowMouseButton = button;
    }

    bool UltraCanvasApplicationBase::MatchesJumpToLastWindowTrigger(const UCEvent& event) const {
        if (jumpLastWindowKeyEnabled && event.type == UCEventType::KeyDown) {
            return event.virtualKey == jumpLastWindowKey &&
                   event.ctrl == jumpLastWindowKeyCtrl &&
                   event.shift == jumpLastWindowKeyShift &&
                   event.alt == jumpLastWindowKeyAlt &&
                   event.meta == jumpLastWindowKeyMeta;
        }
        if (jumpLastWindowMouseButton != UCMouseButton::NoneButton &&
            event.type == UCEventType::MouseDown) {
            return event.button == jumpLastWindowMouseButton;
        }
        return false;
    }

    void UltraCanvasApplicationBase::DispatchEvent(const UCEvent& event) {
        // A popup's own window (WindowType::Popup) only shows the popup: the
        // pointer over it is over the window the popup belongs to, at the
        // popup's place there, and everything below - the global handlers,
        // finding the element, hover, capture, a click outside, a modal
        // dialog - goes on as for a popup composited onto that window.
        if (event.IsMouseEvent() || event.IsDragEvent() || event.IsTouchEvent() ||
            event.type == UCEventType::MouseWheelHorizontal ||
            event.type == UCEventType::MouseEnter || event.type == UCEventType::MouseLeave) {
            UltraCanvasWindowBase* host = nullptr;
            if (auto tw = event.targetWindow.lock()) host = tw.get();
            else if (event.nativeWindowHandle != 0) host = FindWindow(event.nativeWindowHandle);
            if (host && host->IsPopupHost()) {
                UltraCanvasWindowBase* owner = host->GetPopupHostOwner();
                UltraCanvasUIElement* popup = host->GetHostedPopup();
                auto ownerPtr = owner ? owner->GetWindowWeakPtr().lock() : nullptr;
                if (!ownerPtr || !popup) return;
                UCEvent forwarded = event;
                const Point2Df at = popup->GetPositionInWindow();
                forwarded.pointerWindow.x += static_cast<int>(std::lround(at.x));
                forwarded.pointerWindow.y += static_cast<int>(std::lround(at.y));
                forwarded.pointer = forwarded.pointerWindow;
                forwarded.targetWindow = ownerPtr;
                forwarded.nativeWindowHandle = owner->GetNativeHandle();
                DispatchEvent(forwarded);
                return;
            }
        }
        // The keyboard too. Where the focus follows the pointer (X11 with no
        // window manager, or one set that way) a key pressed over a popup's
        // own window goes to that window, which holds nothing: Escape left
        // the menu open, the arrow keys and Enter did nothing, and the next
        // click was spent closing the menu. To the window it belongs to, as
        // the key would have gone there with the popup composited on it.
        if (event.IsKeyboardEvent()) {
            UltraCanvasWindowBase* host = nullptr;
            if (auto tw = event.targetWindow.lock()) host = tw.get();
            else if (event.nativeWindowHandle != 0) host = FindWindow(event.nativeWindowHandle);
            if (host && host->IsPopupHost()) {
                UltraCanvasWindowBase* owner = host->GetPopupHostOwner();
                auto ownerPtr = owner ? owner->GetWindowWeakPtr().lock() : nullptr;
                if (!ownerPtr) return;
                UCEvent forwarded = event;
                forwarded.targetWindow = ownerPtr;
                forwarded.nativeWindowHandle = owner->GetNativeHandle();
                DispatchEvent(forwarded);
                return;
            }
        }

        // A sideways wheel that measured its travel (UCEvent::wheelNotches):
        // every element counts it in steps, so it goes on as whole steps,
        // each time the travel adds up to one. Before this, each of a
        // touchpad's small moves counted as a full step.
        if (event.type == UCEventType::MouseWheelHorizontal && event.wheelNotches != 0.0f) {
            const int steps = wheelStepsHorizontal.Add(event);
            if (steps == 0) return;
            UCEvent stepped = event;
            stepped.wheelDelta = steps;
            stepped.wheelNotches = 0.0f;
            stepped.wheelTouchpad = false;
            DispatchEvent(stepped);
            return;
        }

        // Update modifier states and key pressed status
        if (event.type == UCEventType::KeyDown || event.type == UCEventType::KeyUp) {
            shiftHeld = event.shift;
            ctrlHeld = event.ctrl;
            altHeld = event.alt;
            metaHeld = event.meta;
            // As an int: the platforms make a UCKeys out of any key code
            // (static_cast<UCKeys>(vk)), so the value is not bounded by the
            // enum's own range, which is what the compiler reasons from.
            const int key = static_cast<int>(event.virtualKey);
            if (key >= 0 && key < KeyStateCount) {
                keyStates[key] = (event.type == UCEventType::KeyDown);
            }
        }

        // Call global handlers first
        for (auto& handler : globalEventHandlers) {
            if (handler(event)) {
                return; // Event consumed by global handler
            }
        }

        // Jump-to-last-window trigger is an application-level action; consume
        // the event before any window/element sees it so a bound key or mouse
        // button never leaks into the UI as input.
        if (MatchesJumpToLastWindowTrigger(event)) {
            JumpToLastWindow();
            return;
        }

        // ===== NEW: IMPROVED TARGET WINDOW DETECTION =====
        UltraCanvasWindow* targetWindow = nullptr;

        // First priority: Use the window information stored in the event. An expired
        // weak_ptr (window already destroyed) naturally falls through to the fallbacks.
        if (auto tw = event.targetWindow.lock()) {
            targetWindow = static_cast<UltraCanvasWindow*>(tw.get());
            if (std::find_if(windows.begin(), windows.end(), [&tw](auto const &item) {
                return item == tw;
            }) == windows.end()) {
                debugOutput << "UltraCanvasApplicationBase::DispatchEvent stale event for already deleted window ev=" << event.ToString() << " win="<<targetWindow << std::endl;
                return;
            }
        }
            // Fallback: Try to find window by native handle
        else if (event.nativeWindowHandle != 0) {
            targetWindow = FindWindow(event.nativeWindowHandle);
        }
            // Last resort: Use focused window for certain event types
        else {
            // Only use focused window for keyboard events when no target is found
            if (event.type == UCEventType::KeyDown ||
                event.type == UCEventType::KeyUp) {
                targetWindow = GetFocusedWindow();
            }
        }

        // The pointer out of a window, or the window no longer the active
        // one: its tooltip goes, and the element it hovered is left. The
        // tooltip has a window of its own above every other; left standing,
        // it stood over the window that came over this one (another
        // program's, say) until the pointer came back. The element is left
        // as for a move onto another element, so the pointer back on it asks
        // for its tooltip again - but not while an element holds the
        // pointer (a drag out of the window), which still owns the hover.
        if (targetWindow && (event.type == UCEventType::MouseLeave || event.type == UCEventType::WindowBlur)) {
            UltraCanvasTooltipManager::PointerLeftWindow(targetWindow);
            if (event.type == UCEventType::MouseLeave && !capturedElement &&
                hoveredElement && hoveredElement->GetWindow() == targetWindow) {
                UltraCanvasUIElement* left = hoveredElement;
                hoveredElement = nullptr;
                RedrawPointedViews(left, nullptr);
                if (left->IsVisible()) {
                    UCEvent leaveEvent = event;
                    leaveEvent.pointer = { -1, -1 };
                    DispatchEventToElement(left, leaveEvent);
                }
            }
        }

        // block some events if modal window active
        if (HandleModalWindowEvents(event, targetWindow)) {
            return;
        }

        // A finger's press that drags over a scroll view scrolls it: the
        // gesture takes the moves of a scroll and its release.
        if (event.IsMouseEvent() && HandleTouchScroll(event, targetWindow)) {
            return;
        }

       if (event.type == UCEventType::MouseDown) {
           if (targetWindow && GetFocusedWindow() != targetWindow) {
               debugOutput << "Window clicked but not focused, set focus. target=" << targetWindow << " focused=" << GetFocusedWindow() << std::endl;
               SetFocusedWindowInternal(targetWindow);
           }
       }

        // Handle different event types
        switch (event.type) {
            case UCEventType::MouseMove:
            case UCEventType::MouseUp:
                if (capturedElement) {
                    if (DispatchEventToElement(capturedElement, event)) {
                        return;
                    }
                }
                break;
            case UCEventType::WindowFocus:
                if (targetWindow && GetFocusedWindow() != targetWindow) {
                    // Update focused window + MRU focus history
                    SetFocusedWindowInternal(targetWindow);
                    //debugOutput << "UltraCanvasBaseApplication: Window " << targetWindow << " (native=" << targetWindow->GetNativeHandle() << ") gained focus" << std::endl;
                }
                return;
            case UCEventType::WindowBlur:
                if (targetWindow && targetWindow == GetFocusedWindow()) {
                    //debugOutput << "UltraCanvasBaseApplication: Window " << targetWindow << " (native=" << targetWindow->GetNativeHandle() << ") lost focus" << std::endl;
                    DispatchEventToElement(targetWindow, event);
                    focusedWindow.reset();
                }
                return;
            default:
                // Everything else goes on to the window below.
                break;
        }
        // Dispatch other events to focused element
        if (targetWindow) {
            UltraCanvasUIElement* elementUnderPointer = nullptr;
//            UltraCanvasUIElement* originalElementUnderPointer = nullptr;

            PopupElement* popupElement = targetWindow->GetActivePopupElement();
//            std::shared_ptr<UltraCanvasUIElement> popupOwner;
            bool isPointerOutsidePopupElement = false;

//            if (popupElement) {
//                popupOwner = popupElement->settings.popUpOwner.lock();
//            }

            // Check if an element is the popup owner or a child of it
//            auto isPopupOwnerOrChild = [&popupElement](UltraCanvasUIElement* elem) -> bool {
//                if (!popupElement || !elem) return false;
//                auto owner = popupElement->settings.popUpOwner.lock();
//                if (!owner) return false;
//                if (elem == owner.get()) return true;
//                auto* ownerContainer = dynamic_cast<UltraCanvasContainer*>(owner.get());
//                return ownerContainer && ownerContainer->HasChild(elem);
//            };

            if (event.IsMouseEvent() || event.IsDragEvent()) { // change mouse cursor first
                elementUnderPointer = targetWindow->FindElementAtPoint(event.pointerWindow, true);
  //              originalElementUnderPointer = elementUnderPointer;
                // set pointerElem to popup element if it points outside
                if (popupElement) {
                    if (elementUnderPointer) {
                        if (elementUnderPointer != popupElement->element) {
                            auto *popupContainer = dynamic_cast<UltraCanvasContainer *>(popupElement->element);
                            if (!popupContainer || !popupContainer->HasChild(elementUnderPointer)) {
                                auto popupOwner = popupElement->settings.popupOwner.lock();
                                if (!popupOwner) {
                                    isPointerOutsidePopupElement = true;
                                } else {
                                    if (popupOwner.get() != elementUnderPointer) {
                                        auto* ownerContainer = dynamic_cast<UltraCanvasContainer*>(popupOwner.get());
                                        if (!ownerContainer || !ownerContainer->HasChild(elementUnderPointer)) {
                                            isPointerOutsidePopupElement = true;
                                        }
                                    }
                                }
                            }
                        }
                    } else {
                        isPointerOutsidePopupElement = true;
                    }

                    if (isPointerOutsidePopupElement) {
                        elementUnderPointer = popupElement->element;
                    }
                }
                // change mouse cursor
                if (targetWindow->IsBusyPointerVisible()) {
                    // A launch this window is waiting on owns the pointer:
                    // element cursors take over again once it comes down.
                } else if (elementUnderPointer) {
                    if (targetWindow->GetCurrentMouseCursor() != elementUnderPointer->GetMouseCursor()) {
                        targetWindow->SelectMouseCursor(elementUnderPointer->GetMouseCursor());
                    }
                } else {
                    // if no element pointed then select window's cursor
                    if (targetWindow->GetCurrentMouseCursor() != targetWindow->GetMouseCursor()) {
                        targetWindow->SelectMouseCursor(targetWindow->GetMouseCursor());
                    }
                }
            }

            // Escape closes one popup per press; its release closes nothing
            // (HandlePopupEscapeKey). Before any element sees the key.
            if (targetWindow->HandlePopupEscapeKey(event)) goto finish;

            // close popup element handling first
            if (popupElement) {
                // THERE element->Contains() WHICH IS NOT THE SAME AS element->GetBounds().Contains(),
                // THE element->Contains() MAY CHECK CHILD ELEMENTS TOO (SUBMENUS OR PARENT MENUS FOR EXAMPLE)
                if (popupElement->settings.closeByClickOutside
                    && event.type == UCEventType::MouseDown
                    && event.button != UCMouseButton::NoneButton
                    && isPointerOutsidePopupElement
                    && !popupElement->element->ContainsInWindow(event.pointerWindow)) {
                    targetWindow->ClosePopup(*popupElement->element, ClosePopupReason::ClickOutside);
                    goto finish;
                }
            }

            if (event.IsKeyboardEvent()) {
                UltraCanvasUIElement* focused =  targetWindow->GetFocusedElement();
                // sent event to popup directly if real focused element outside popup
                if (popupElement && focused != popupElement->element) {
                    UltraCanvasContainer* popupContainer = dynamic_cast<UltraCanvasContainer*>(popupElement->element);
                    if (!popupContainer || !popupContainer->HasChild(focused)) {
                        auto popupOwner = popupElement->settings.popupOwner.lock();
                        if (!popupOwner) {
                            focused = popupElement->element;
                        } else if (popupOwner.get() != focused) {
                            auto* ownerContainer = dynamic_cast<UltraCanvasContainer*>(popupOwner.get());
                            if (!ownerContainer || !ownerContainer->HasChild(focused)) {
                                focused = popupElement->element;
                            }
                        }
                    }
                }
                if (focused) {
                    HandleEventWithBubbling(focused, event);
                    goto finish;
                }
            }

            // Touch events go straight to the element under that finger. No
            // hover, cursor or capture handling: those are pointer concepts a
            // finger has no equivalent for, and a second finger must not
            // disturb the state the first one established. Backends that
            // synthesise mouse events from single-finger touches (Android)
            // keep every existing widget working through the mouse path.
            if (event.IsTouchEvent()) {
                UltraCanvasUIElement* touched =
                        targetWindow->FindElementAtPoint(event.pointerWindow, true);
                if (touched) {
                    HandleEventWithBubbling(touched, event);
                } else {
                    DispatchEventToElement(targetWindow, event);
                }

                // Widgets see the raw fingers first, then any gesture they
                // add up to: a handler that tracks touches itself has already
                // had its say by the time PinchZoom arrives.
                if (event.type == UCEventType::TouchStart ||
                    event.type == UCEventType::TouchMove ||
                    event.type == UCEventType::TouchEnd) {
                    UpdateTouchGesture(event);
                }
                goto finish;
            }

            // The wheel measured its travel: the elements that take travel
            // get it as it is, the others whole steps (DispatchMeasuredWheel).
            if (event.type == UCEventType::MouseWheel && event.wheelNotches != 0.0f) {
                const int steps = wheelStepsVertical.Add(event);
                DispatchMeasuredWheel(elementUnderPointer ? elementUnderPointer
                                                          : static_cast<UltraCanvasUIElement*>(targetWindow),
                                      event, steps);
                goto finish;
            }
            if (event.type == UCEventType::MouseWheel && elementUnderPointer) {
                HandleEventWithBubbling(elementUnderPointer, event);
                goto finish;

            }
            if (event.IsDragEvent()) {
                if (elementUnderPointer) {
                    HandleEventWithBubbling(elementUnderPointer, event);
                } else {
                    DispatchEventToElement(targetWindow, event);
                }
                goto finish;
            }

            if (event.IsMouseEvent()) {
                // A press answers the tooltip's question: the element is
                // being used, not wondered about. Without this a click that
                // changes the layout underneath the pointer (a button that
                // docks a pane) left the tooltip floating over the new
                // content until the mouse moved.
                if (event.type == UCEventType::MouseDown) {
                    UltraCanvasTooltipManager::HideTooltipImmediately();
                }
                // Before the leave: what answers it may destroy the element.
                if (hoveredElement != elementUnderPointer) RedrawPointedViews(hoveredElement, elementUnderPointer);
                if (hoveredElement && hoveredElement != elementUnderPointer) {
                    if (hoveredElement->GetWindow() == targetWindow && hoveredElement->IsVisible()) {
                        UCEvent leaveEvent = event;
                        leaveEvent.type = UCEventType::MouseLeave;
                        leaveEvent.pointer = { -1, -1 };
                        DispatchEventToElement(hoveredElement, leaveEvent);
                    }
                    UltraCanvasTooltipManager::HideTooltip();
                    hoveredElement = nullptr;
                }
                if (!elementUnderPointer || elementUnderPointer == targetWindow) {
                    UltraCanvasTooltipManager::HideTooltip();
                }
                if (elementUnderPointer) {
                    if (hoveredElement != elementUnderPointer) {
                        auto enterEvent = event.Clone();
                        enterEvent.type = UCEventType::MouseEnter;
                        DispatchEventToElement(elementUnderPointer, enterEvent);

                        hoveredElement = elementUnderPointer;
                        // Show tooltip if element has one; a structured
                        // TooltipContent wins over the plain-text tooltip.
                        // Not for a finger: a tap is a press where it lands,
                        // and the element under it then counted as hovered,
                        // so its tooltip came up after the delay and stayed -
                        // there is no mouse to move away. On a phone a hold
                        // is what asks about an element, and it opens the
                        // element's menu.
                        auto& tooltipContent = elementUnderPointer->GetTooltipContent();
                        if (!event.fromTouch && tooltipContent && !tooltipContent->Empty()) {
                            UltraCanvasTooltipManager::UpdateAndShowTooltip(
                                    targetWindow, *tooltipContent,
                                    event.pointerWindow);
                        } else if (!event.fromTouch && !elementUnderPointer->GetTooltip().empty()) {
                            UltraCanvasTooltipManager::UpdateAndShowTooltip(
                                    targetWindow, elementUnderPointer->GetTooltip(),
                                    event.pointerWindow);
                        }
                    }
                    // Update tooltip position as mouse moves
                    if (!event.fromTouch && elementUnderPointer->HasTooltip() &&
                        (UltraCanvasTooltipManager::IsVisible() || UltraCanvasTooltipManager::IsPending())) {
                        UltraCanvasTooltipManager::UpdateTooltipPosition(
                            event.pointerWindow);
                    }

                    // A press the element does not take climbs to the
                    // elements around it, as wheel, drag, touch and keys do:
                    // a click on the label inside a clickable card is the
                    // card's. It used to go to the window and nowhere else,
                    // so such a card answered only on its padding. The chain
                    // is taken before the element runs, because a press can
                    // rebuild the tree under the pointer; it stops below the
                    // window, which still gets an untaken press once, below -
                    // and so never leaves a popup, a child of the window.
                    std::vector<UltraCanvasUIElement*> pressChain;
                    const bool climbs = event.IsMouseClickEvent();
                    if (climbs) {
                        pressChain.push_back(elementUnderPointer);
                        for (UltraCanvasUIElement* up = elementUnderPointer->GetParentContainer();
                             up && up != targetWindow; up = up->GetParentContainer()) {
                            pressChain.push_back(up);
                        }
                    }
                    struct PressChainScope {
                        std::vector<std::vector<UltraCanvasUIElement*>*>& chains;
                        std::vector<UltraCanvasUIElement*>* chain;
                        PressChainScope(std::vector<std::vector<UltraCanvasUIElement*>*>& cs,
                                        std::vector<UltraCanvasUIElement*>* c) : chains(cs), chain(c) {
                            chains.push_back(chain);
                        }
                        ~PressChainScope() {
                            chains.erase(std::find(chains.begin(), chains.end(), chain));
                        }
                    } pressChainScope(PressChains(), &pressChain);

                    if (DispatchEventToElement(elementUnderPointer, event)) {
                        goto finish;
                    }
                    if (climbs && DispatchPressToAncestors(*this, pressChain, event)) {
                        goto finish;
                    }
                }
            }

            if (event.isCommandEvent()) {
                HandleEventWithBubbling(event.targetElement, event);
                goto finish;
            }
            DispatchEventToElement(targetWindow, event);

    finish:
            return;
//            // Debug logging
//            if (event.type != UCEventType::MouseMove) {
//                debugOutput << "UltraCanvas: Event type " << static_cast<int>(event.type)
//                          << " dispatched to window " << targetWindow
//                          << " (X11 Window: " << std::hex << event.nativeWindowHandle << std::dec << ")"
//                          << " focused=" << (targetWindow == focusedWindow ? "yes" : "no") << std::endl;
        } else {
            // No target window found - this might be normal for some system events
            debugOutput << "UltraCanvas: Warning - Event " << event.ToString()
                      << " has no target window (Native Window: " << std::hex << event.nativeWindowHandle << std::dec << ")" << std::endl;
        }
    }

    bool UltraCanvasApplicationBase::HandleEventWithBubbling(UltraCanvasUIElement *elem, const UCEvent &event) {
        if (!elem) {
            return false;  // target element was destroyed before the event was processed
        }
        if (!event.isCommandEvent()) {
            if (DispatchEventToElement(elem, event)) {
                return true;
            }
        }
        auto parent = elem->GetParentContainer();
        while(parent) {
            if (DispatchEventToElement(parent, event)) {
                return true;
            }
            parent = parent->GetParentContainer();
        }
        return false;
    }


    // ===== MEASURED WHEEL TRAVEL =====
    // A wheel event with its travel measured can be a small fraction of a
    // notch, dozens a second from a touchpad. Two kinds of element are under
    // the pointer: those that move by an amount and want exactly that (a
    // scroll view, a zoom), and those that count steps - a spinner, a date
    // picker, a diagram that zooms by the notch, every element written
    // before the travel was measured. The first take the event through
    // OnWheelTravel. The second get a MouseWheel event through OnEvent only
    // when `steps`, the whole steps the travel has completed, is not 0, with
    // those steps in wheelDelta and no fraction.
    //
    // Both climb from the element under the pointer to the window, as a
    // wheel event always has, and stop at the first element that takes
    // either. One more rule keeps a step-counting element and the scroll
    // view around it from both answering the same swipe: once an element has
    // taken a step event, the elements around it are no longer offered the
    // travel in between - they get the steps it leaves, as before.
    bool UltraCanvasApplicationBase::DispatchMeasuredWheel(UltraCanvasUIElement* elem, const UCEvent& event,
                                                           int steps) {
        if (!elem) return false;
        // The chain is taken first: a handler can rebuild the tree under the
        // pointer, and an element removed by one is skipped, not called.
        struct Link {
            UltraCanvasUIElement* element;
            decltype(elem->weak_from_this()) alive;
            bool shared;      // held by a shared_ptr, so `alive` can say it is gone
            bool Gone() const { return shared && alive.expired(); }
        };
        std::vector<Link> chain;
        for (UltraCanvasUIElement* up = elem; up; up = up->GetParentContainer()) {
            auto alive = up->weak_from_this();
            const bool shared = !alive.expired();
            chain.push_back({up, std::move(alive), shared});
        }

        UCEvent stepped = event;
        stepped.wheelDelta = steps;
        stepped.wheelNotches = 0.0f;
        stepped.wheelTouchpad = false;

        bool offerTravel = true;
        for (const Link& link : chain) {
            if (link.Gone()) continue;
            if (offerTravel && DispatchWheelTravelToElement(link.element, event)) return true;
            if (link.Gone()) continue;
            if (steps != 0 && DispatchEventToElement(link.element, stepped)) {
                if (!link.Gone()) link.element->NoteWheelStepsTaken();
                return true;
            }
            if (link.Gone()) continue;
            if (link.element->HasTakenWheelSteps()) offerTravel = false;
        }
        return false;
    }

    bool UltraCanvasApplicationBase::DispatchWheelTravelToElement(UltraCanvasUIElement* elem, UCEvent event) {
        event.targetElement = elem;
        auto window = elem->GetWindow();
        if (!window) return false;
        event.pointer = elem->MapToLocal(event.pointerWindow, nullptr);
        currentEvent = event;
        // As in DispatchEventToElement: the element outlives its handler,
        // and the window's event filters see the event first - one that
        // notes the user's activity must not miss a scroll that an element
        // takes as travel, for which no step event follows.
        const auto keepAlive = elem->weak_from_this().lock();
        if (window->HandleEventFilters(event)) return true;
        return elem->OnWheelTravel(event);
    }

    void UltraCanvasApplicationBase::FocusNextElement() {
        if (auto fw = focusedWindow.lock()) {
            fw->FocusNextElement();
        }
    }

    void UltraCanvasApplicationBase::FocusPreviousElement() {
        if (auto fw = focusedWindow.lock()) {
            fw->FocusPreviousElement();
        }
    }

    void UltraCanvasApplicationBase::RegisterEventLoopRunCallback(std::function<void()> callback) {
        eventLoopCallback = callback;
    }

    bool UltraCanvasApplicationBase::DispatchEventToElement(UltraCanvasUIElement* elem, UCEvent event) {
        event.targetElement = elem;
        auto window = elem->GetWindow();
        if (!window) {
            debugOutput << "UltraCanvasApplicationBase::DispatchEventToElement window == null for elem=" << elem << std::ends;
            return false;
        }
//        if (event.type != UCEventType::MouseMove) {
//            debugOutput << "DispatchEventToElement ev=" << event.ToString() << " target elem=" << elem << " target win=" << elem->GetWindow() << " focused=" << focusedWindow << std::endl;
//        }
        if (event.IsMouseEvent() || event.IsDragEvent() || event.IsTouchEvent()
            || event.type == UCEventType::MouseEnter) {
            event.pointer = elem->MapToLocal(event.pointerWindow, nullptr);
        }

        currentEvent = event;

        // A handler can rebuild the part of the tree the element sits in -
        // a list row whose button rebuilds the list - and so drop the last
        // reference to the element while its OnEvent is still running; the
        // code after the handler then touched freed memory. The element
        // stays alive until OnEvent has returned, detached if it was removed.
        const auto keepAlive = elem->weak_from_this().lock();

        if (window->HandleEventFilters(event)) {
            return true;
        }

        return elem->OnEvent(event);
    }

    // ===== FINGER-DRAG SCROLLING =====

    namespace {
        // How far a finger moves before its press is taken for a drag.
        constexpr int kTouchScrollSlop = UltraCanvasApplicationBase::TouchDragSlop;
        // The finger's speed when it lets go is measured over its last
        // positions in this window; a finger that rested this long before
        // lifting has stopped, and the content stays where it is.
        constexpr auto kTouchVelocityWindow = std::chrono::milliseconds(100);
        constexpr auto kTouchRestBeforeLift = std::chrono::milliseconds(50);
        // A release slower than this does not fling; a fling below the
        // second speed stops. Points per second.
        constexpr float kTouchFlingMinSpeed = 150.0f;
        constexpr float kTouchFlingStopSpeed = 15.0f;
        // A fling's speed falls by this factor every millisecond (a
        // UIScrollView's normal deceleration), and it moves every frame.
        constexpr double kTouchFlingDecayPerMs = 0.998;
        constexpr unsigned kTouchFlingTickMs = 16;
        // Where the release that ends a press a scroll took lands: outside
        // every element, so nothing takes it for a click.
        constexpr int kFarOutside = -1000000;
        // How long a finger rests on one spot before its press is a hold:
        // Android's long-press timeout, and about what iOS waits before a
        // context menu.
        constexpr unsigned kTouchHoldMs = 500;
    }

    bool UltraCanvasApplicationBase::HandleTouchScroll(const UCEvent& event,
                                                       UltraCanvasWindowBase* window) {
        // EndTouchPress's own release, and the right press a hold sends.
        if (endingTouchPress || touchHoldDispatching) return false;
        TouchScrollState& ts = touchScroll;
        const auto now = std::chrono::steady_clock::now();
        auto addSample = [&](const Point2Di& at) {
            ts.samples.emplace_back(now, at);
            while (ts.samples.size() > 2 && now - ts.samples.front().first > kTouchVelocityWindow) {
                ts.samples.pop_front();
            }
        };

        switch (event.type) {
            case UCEventType::MouseDown:
            case UCEventType::MouseDoubleClick: {
                // Any press stops a fling. A finger's that did is spent on
                // it, as on every touch platform: no click, no drag.
                CancelTouchHold();
                touchHeld = false;
                const bool stoppedFling = StopTouchFling();
                // The release of the last drag never came: it ends here.
                if (ts.scrolling && ts.scroller) ts.scroller->EndScrollByTouch(0.0f, 0.0f);
                ts = TouchScrollState{};
                if (!event.fromTouch || event.button != UCMouseButton::Left || !window) return false;
                ts.tracking = true;
                ts.swallow = stoppedFling;
                ts.window = window;
                ts.start = ts.last = event.pointerWindow;
                if (!stoppedFling) {
                    ts.pressed = window->FindElementAtPoint(event.pointerWindow, true);
                    if (ts.pressed) ts.pressedAt = ts.pressed->GetPositionInWindow();
                    // Resting here a moment makes it a hold.
                    StartTouchHold();
                }
                addSample(event.pointerWindow);
                return stoppedFling;
            }

            case UCEventType::MouseMove: {
                // A hold's finger moving on: the gesture is spent.
                if (touchHeld && event.fromTouch) return true;
                // A drag that is the element's own: only where the finger is,
                // for a second finger ending it (MouseUp).
                if (!ts.tracking && event.fromTouch && window == ts.window) ts.last = event.pointerWindow;
                if (!ts.tracking || !event.fromTouch || window != ts.window) return false;
                const Point2Di at = event.pointerWindow;
                addSample(at);
                if (!ts.scrolling) {
                    const int dx = at.x - ts.start.x;
                    const int dy = at.y - ts.start.y;
                    if (dx * dx + dy * dy < kTouchScrollSlop * kTouchScrollSlop) return ts.swallow;
                    // The finger moved off the spot: a drag, not a hold.
                    CancelTouchHold();
                    UltraCanvasUIElement* scroller = FindTouchScroller(window, ts.start, dx, dy);
                    if (!scroller) {
                        // Nothing scrolls that way, or the element under the
                        // finger keeps its drag: the press goes on as it
                        // began (a swallowed one stays swallowed).
                        if (ts.swallow) return true;
                        TouchScrollState own;
                        own.window = ts.window;
                        own.pressed = ts.pressed;
                        own.start = ts.start;
                        own.last = at;
                        ts = own;
                        return false;
                    }
                    if (!ts.swallow) EndTouchPress(window);
                    ts.scrolling = true;
                    ts.scroller = scroller;
                    // The content follows the finger from here: the slop
                    // it crossed is not made up, so nothing jumps.
                    ts.last = at;
                    return true;
                }
                const int dx = at.x - ts.last.x;
                const int dy = at.y - ts.last.y;
                ts.last = at;
                if (ts.scroller && (dx != 0 || dy != 0)) ts.scroller->ScrollByTouch(dx, dy);
                return true;
            }

            case UCEventType::MouseUp: {
                CancelTouchHold();
                if (touchHeld) {
                    // The release of a hold: not a click on what was held,
                    // nor a pick from the menu that opened under the finger.
                    touchHeld = false;
                    ts = TouchScrollState{};
                    return true;
                }
                // A second finger landed, and the backend ends the first
                // one's press: two fingers are a gesture, not a click.
                if (event.fromTouch && event.touchPointCount >= 2 && window && window == ts.window &&
                    !ts.scrolling && !ts.swallow) {
                    EndTouchPressForGesture(window, event.touchPointCount);
                    ts = TouchScrollState{};
                    return true;
                }
                if (!ts.tracking) {
                    ts = TouchScrollState{};
                    return false;
                }
                const bool taken = ts.scrolling || ts.swallow;
                if (ts.scrolling && ts.scroller) {
                    float vx = 0.0f, vy = 0.0f;
                    // A second finger ending the mouse path (a pinch
                    // beginning) is no fling.
                    if (event.touchPointCount < 2) {
                        if (event.fromTouch && window == ts.window) addSample(event.pointerWindow);
                        const auto& newest = ts.samples.back();
                        const auto& oldest = ts.samples.front();
                        const double seconds = std::chrono::duration<double>(newest.first - oldest.first).count();
                        if (seconds > 0.0 && now - newest.first <= kTouchRestBeforeLift) {
                            vx = static_cast<float>((newest.second.x - oldest.second.x) / seconds);
                            vy = static_cast<float>((newest.second.y - oldest.second.y) / seconds);
                        }
                    }
                    // One that settles by itself is not flung (and may be
                    // gone once it has: ts.scroller is cleared then).
                    if (!ts.scroller->EndScrollByTouch(vx, vy) && ts.scroller &&
                        std::hypot(vx, vy) >= kTouchFlingMinSpeed)
                        StartTouchFling(ts.scroller, vx, vy);
                }
                ts = TouchScrollState{};
                return taken;
            }

            default:
                return false;
        }
    }

    UltraCanvasUIElement* UltraCanvasApplicationBase::FindTouchScroller(UltraCanvasWindowBase* window,
                                                                         const Point2Di& start,
                                                                         int dx, int dy) {
        UltraCanvasUIElement* under = window->FindElementAtPoint(start, true);
        for (UltraCanvasUIElement* element = under ? under : window; element;
             element = element->GetParentContainer()) {
            if (!element->IsVisible() || element->IsDisabled()) continue;
            if (element->ClaimsTouchDrag(start, dx, dy)) return nullptr;
            if (element->CanScrollByTouch(dx, dy)) return element;
        }
        return nullptr;
    }

    void UltraCanvasApplicationBase::EndTouchPressForGesture(UltraCanvasWindowBase* window, int fingers) {
        const TouchScrollState& ts = touchScroll;
        // What a finger drags - a slider's thumb, a drawing surface - is let
        // go where the finger was: a release far outside would end a line
        // being drawn there. In any direction, as a press that has not moved
        // yet has none.
        const UltraCanvasUIElement* pressed = ts.pressed;
        const bool dragged = (!ts.tracking && capturedElement) ||
                (pressed && (pressed->ClaimsTouchDrag(ts.start, kTouchScrollSlop, 0) ||
                             pressed->ClaimsTouchDrag(ts.start, -kTouchScrollSlop, 0) ||
                             pressed->ClaimsTouchDrag(ts.start, 0, kTouchScrollSlop) ||
                             pressed->ClaimsTouchDrag(ts.start, 0, -kTouchScrollSlop)));
        EndTouchPress(window, dragged ? ts.last : Point2Di(kFarOutside, kFarOutside), fingers);
    }

    void UltraCanvasApplicationBase::EndTouchPress(UltraCanvasWindowBase* window) {
        EndTouchPress(window, Point2Di(kFarOutside, kFarOutside), 0);
    }

    void UltraCanvasApplicationBase::EndTouchPress(UltraCanvasWindowBase* window, const Point2Di& at, int fingers) {
        UCEvent release;
        release.type = UCEventType::MouseUp;
        release.button = UCMouseButton::Left;
        release.fromTouch = true;
        release.touchPointCount = fingers;
        release.targetWindow = window->GetWindowWeakPtr();
        release.nativeWindowHandle = window->GetNativeHandle();
        release.pointerWindow = at;
        release.pointer = release.pointerWindow;
        release.pointerGlobal = release.pointerWindow;

        endingTouchPress = true;
        if (capturedElement) {
            DispatchEventToElement(capturedElement, release);
            ReleaseMouse();
        } else if (touchScroll.pressed) {
            HandleEventWithBubbling(touchScroll.pressed, release);
        }
        // A finger hovers over nothing: the element it pressed is left now,
        // not when the next press lands somewhere else.
        if (hoveredElement) {
            UltraCanvasUIElement* left = hoveredElement;
            hoveredElement = nullptr;
            RedrawPointedViews(left, nullptr);
            if (left->IsVisible()) {
                UCEvent leave = release;
                leave.type = UCEventType::MouseLeave;
                leave.button = UCMouseButton::NoneButton;
                DispatchEventToElement(left, leave);
            }
        }
        UltraCanvasTooltipManager::HideTooltip();
        endingTouchPress = false;
        touchScroll.pressed = nullptr;
    }

    void UltraCanvasApplicationBase::StartTouchHold() {
        CancelTouchHold();
        touchHoldTimer = StartTimer(kTouchHoldMs, false, [this](TimerId) { TouchHoldFired(); });
    }

    void UltraCanvasApplicationBase::CancelTouchHold() {
        if (touchHoldTimer != InvalidTimerId) StopTimer(touchHoldTimer);
        touchHoldTimer = InvalidTimerId;
    }

    void UltraCanvasApplicationBase::TouchHoldFired() {
        touchHoldTimer = InvalidTimerId;   // a one-shot: spent
        TouchScrollState& ts = touchScroll;
        // Still down, on the spot, and not spent on a fling it stopped.
        if (!ts.tracking || ts.scrolling || ts.swallow || !ts.window) return;
        UltraCanvasWindowBase* window = ts.window;
        // A hold inside an open popup (a menu, a drop-down's list) is a press
        // like any other: what it would open, it opens with a tap.
        if (window->GetActivePopupElement()) return;
        // What was pressed, which may have moved since: the point goes with it.
        UltraCanvasUIElement* under = ts.pressed;
        if (!under || !under->IsVisible() || under->GetWindow() != window) return;
        const Point2Df movedTo = under->GetPositionInWindow();
        const Point2Di at(ts.start.x + static_cast<int>(std::lround(movedTo.x - ts.pressedAt.x)),
                          ts.start.y + static_cast<int>(std::lround(movedTo.y - ts.pressedAt.y)));

        UCEvent press;
        press.type = UCEventType::MouseDown;
        press.button = UCMouseButton::Right;
        press.fromTouch = true;
        press.touchPointCount = 1;
        press.targetWindow = window->GetWindowWeakPtr();
        press.nativeWindowHandle = window->GetNativeHandle();
        press.pointerWindow = at;
        press.pointer = press.pointerWindow;
        press.pointerGlobal = press.pointerWindow;
        // No hover from a finger: the press is the element's first word.
        UltraCanvasTooltipManager::HideTooltipImmediately();
        touchHoldDispatching = true;
        const bool taken = HandleEventWithBubbling(under, press);
        touchHoldDispatching = false;
        // Nothing has a menu here: the press goes on, and its release clicks.
        if (!taken) return;

        // The finger's own press ends where nothing can be clicked, and the
        // rest of its gesture is spent. No right release follows: a menu that
        // opened under the finger would take it for a pick. (A handler that
        // closed the window has had its references cleared already.)
        if (touchScroll.window == window) EndTouchPress(window);
        touchHeld = true;
    }

    void UltraCanvasApplicationBase::StartTouchFling(UltraCanvasUIElement* scroller, float vx, float vy) {
        StopTouchFling();
        touchFling.scroller = scroller;
        touchFling.vx = vx;
        touchFling.vy = vy;
        touchFling.restX = 0.0f;
        touchFling.restY = 0.0f;
        touchFling.lastTick = std::chrono::steady_clock::now();
        touchFling.timer = StartTimer(kTouchFlingTickMs, true, [this](TimerId) { TouchFlingTick(); });
    }

    bool UltraCanvasApplicationBase::StopTouchFling() {
        const bool running = touchFling.timer != InvalidTimerId;
        if (running) StopTimer(touchFling.timer);
        touchFling = TouchFlingState{};
        return running;
    }

    void UltraCanvasApplicationBase::TouchFlingTick() {
        TouchFlingState& fling = touchFling;
        if (!fling.scroller) {
            StopTouchFling();
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(now - fling.lastTick).count();
        fling.lastTick = now;
        fling.restX += static_cast<float>(fling.vx * seconds);
        fling.restY += static_cast<float>(fling.vy * seconds);
        const int dx = static_cast<int>(fling.restX);   // toward zero: what is left waits
        const int dy = static_cast<int>(fling.restY);
        fling.restX -= static_cast<float>(dx);
        fling.restY -= static_cast<float>(dy);
        if ((dx != 0 || dy != 0) && !fling.scroller->ScrollByTouch(dx, dy)) {
            StopTouchFling();   // at the end of the content
            return;
        }
        const float decay = static_cast<float>(std::pow(kTouchFlingDecayPerMs, seconds * 1000.0));
        fling.vx *= decay;
        fling.vy *= decay;
        if (std::hypot(fling.vx, fling.vy) < kTouchFlingStopSpeed) StopTouchFling();
    }

    // ===== TOUCH GESTURE RECOGNITION =====

    void UltraCanvasApplicationBase::ResetTouchGesture() {
        activeTouches.clear();
        gestureActive = false;
        gestureBaseDistance = 0.0;
        gestureBaseAngle = 0.0;
        gestureWindow.reset();
    }

    void UltraCanvasApplicationBase::UpdateTouchGesture(const UCEvent& touchEvent) {
        auto window = touchEvent.targetWindow.lock();
        if (!window) return;

        // Fingers on a different window are a different gesture entirely.
        if (!gestureWindow.expired() && gestureWindow.lock() != window) {
            ResetTouchGesture();
        }
        gestureWindow = window;

        auto existing = std::find_if(activeTouches.begin(), activeTouches.end(),
                [&](const TouchPoint& p) { return p.pointerId == touchEvent.pointerId; });

        switch (touchEvent.type) {
            case UCEventType::TouchStart:
                if (existing == activeTouches.end()) {
                    // A pointer id is reused once its finger lifts, so a start
                    // for an id we already hold means we missed the end.
                    activeTouches.push_back({touchEvent.pointerId, touchEvent.pointerWindow});
                } else {
                    existing->position = touchEvent.pointerWindow;
                }
                // A finger landing or leaving changes the geometry the gesture
                // was measured against; re-baseline rather than report a jump.
                gestureActive = false;
                return;

            case UCEventType::TouchEnd:
                if (existing != activeTouches.end()) activeTouches.erase(existing);
                gestureActive = false;
                if (activeTouches.empty()) ResetTouchGesture();
                return;

            case UCEventType::TouchMove:
                if (existing == activeTouches.end()) {
                    activeTouches.push_back({touchEvent.pointerId, touchEvent.pointerWindow});
                } else {
                    existing->position = touchEvent.pointerWindow;
                }
                break;

            default:
                return;
        }

        // Exactly two fingers: more than that is a gesture this does not model
        // (and reporting a pinch from an arbitrary pair would be worse than
        // reporting nothing).
        if (activeTouches.size() != 2) {
            gestureActive = false;
            return;
        }

        const Point2Di& a = activeTouches[0].position;
        const Point2Di& b = activeTouches[1].position;
        const double dx = static_cast<double>(b.x) - a.x;
        const double dy = static_cast<double>(b.y) - a.y;
        const double distance = std::sqrt(dx * dx + dy * dy);
        const double angle = std::atan2(dy, dx);

        // Below this the fingers are close enough that the scale ratio becomes
        // wildly unstable (and at zero it is a division by zero).
        constexpr double kMinBaseDistance = 20.0;

        if (!gestureActive) {
            if (distance < kMinBaseDistance) return;
            gestureBaseDistance = distance;
            gestureBaseAngle = angle;
            gestureActive = true;
            return;   // nothing has changed yet: this frame IS the baseline
        }

        UCEvent gesture = touchEvent;
        gesture.type = UCEventType::PinchZoom;
        gesture.pointerWindow = Point2Di((a.x + b.x) / 2, (a.y + b.y) / 2);
        gesture.pointer = gesture.pointerWindow;
        gesture.pointerGlobal = gesture.pointerWindow;
        gesture.touchPointCount = static_cast<int>(activeTouches.size());
        gesture.scale = static_cast<float>(distance / gestureBaseDistance);

        // Wrap into (-pi, pi] so a gesture crossing the angle discontinuity
        // reports a small rotation rather than a full turn. Spelled out
        // rather than using M_PI, which MSVC only defines with
        // _USE_MATH_DEFINES set before <cmath>.
        constexpr double kPi = 3.14159265358979323846;
        double rotation = angle - gestureBaseAngle;
        while (rotation > kPi) rotation -= 2.0 * kPi;
        while (rotation <= -kPi) rotation += 2.0 * kPi;
        gesture.rotation = static_cast<float>(rotation);

        auto* target = static_cast<UltraCanvasWindow*>(window.get());
        if (UltraCanvasUIElement* under = target->FindElementAtPoint(gesture.pointerWindow, true)) {
            HandleEventWithBubbling(under, gesture);
        } else {
            DispatchEventToElement(target, gesture);
        }
    }

    void UltraCanvasApplicationBase::CaptureMouse(UltraCanvasUIElement *element) {
        capturedMouseButtonDown = currentEvent.button;
        capturedElement = element;
        CaptureMouseNative();
    }

    void UltraCanvasApplicationBase::ReleaseMouse() {
        if (capturedElement) {
            ReleaseMouseNative();
        }
        capturedElement = nullptr;
        capturedMouseButtonDown = UCMouseButton::NoneButton;
    }

    // ===== TIMER SYSTEM =====

    TimerId UltraCanvasApplicationBase::StartTimer(unsigned int ms_interval, bool periodic,
                                                    std::function<void(TimerId)> callback) {
        std::lock_guard<std::mutex> lock(timersMutex_);
        UltraCanvasTimer timer;
        timer.id = nextTimerId_++;
        timer.interval = std::chrono::milliseconds(ms_interval);
        timer.periodic = periodic;
        timer.active = true;
        timer.nextFire = std::chrono::steady_clock::now() + timer.interval;
        timer.callback = std::move(callback);
        timers_.push_back(std::move(timer));
        WakeUpEventLoop();
        return timers_.back().id;
    }

    void UltraCanvasApplicationBase::StopTimer(TimerId id) {
        std::lock_guard<std::mutex> lock(timersMutex_);
        for (auto& timer : timers_) {
            if (timer.id == id) {
                timer.active = false;
                return;
            }
        }
    }

    void UltraCanvasApplicationBase::ProcessTimers() {
        auto now = std::chrono::steady_clock::now();

        // Collect the work to run for timers that are due. We must NOT invoke
        // callbacks (or touch a timers_ element) while iterating: callbacks are
        // documented to call StartTimer()/StopTimer() from any thread, and
        // StartTimer() does timers_.push_back() which can reallocate the vector.
        // So we snapshot each due timer's id + callback under the lock, advance
        // or deactivate the timer in place (still under the lock), and only run
        // the callbacks after the lock is released. A null callback means push a
        // Timer UCEvent instead. Timers added during callbacks appear next round.
        std::vector<std::pair<TimerId, std::function<void(TimerId)>>> due;
        {
            std::lock_guard<std::mutex> lock(timersMutex_);
            for (auto& timer : timers_) {
                if (!timer.active) continue;
                if (timer.nextFire > now) continue;

                due.emplace_back(timer.id, timer.callback);

                // Advance (periodic) or deactivate (one-shot). If a collected
                // callback later calls StopTimer() on its own periodic timer, it
                // marks active=false and the timer is cleaned up next round, so a
                // self-stopped timer never fires again.
                if (timer.periodic) {
                    timer.nextFire += timer.interval;
                    // If we fell behind, skip to next future fire time
                    if (timer.nextFire <= now) {
                        auto elapsed = now - timer.nextFire;
                        auto periods = elapsed / timer.interval + 1;
                        timer.nextFire += timer.interval * periods;
                    }
                } else {
                    timer.active = false;
                }
            }

            // Clean up inactive timers (safe: everything needed is already in `due`)
            timers_.erase(
                std::remove_if(timers_.begin(), timers_.end(),
                               [](const UltraCanvasTimer& t) { return !t.active; }),
                timers_.end());
        }

        // Run callbacks / push events without holding timersMutex_, so a callback
        // is free to call StartTimer()/StopTimer() without deadlocking, and no
        // timers_ element is accessed across a callback.
        for (auto& [id, callback] : due) {
            if (callback) {
                callback(id);
            } else {
                UCEvent timerEvent;
                timerEvent.type = UCEventType::Timer;
                timerEvent.userDataInt = static_cast<int>(id);
                // Push directly to queue without calling WakeUpEventLoop (we're already on the main thread)
                std::lock_guard<std::mutex> lock(eventQueueMutex);
                eventQueue.push_back(timerEvent);
            }
        }
    }

    std::chrono::milliseconds UltraCanvasApplicationBase::GetTimeUntilNextTimer() const {
        std::lock_guard<std::mutex> lock(timersMutex_);
        auto earliest = std::chrono::steady_clock::time_point::max();
        for (const auto& timer : timers_) {
            if (timer.active && timer.nextFire < earliest) {
                earliest = timer.nextFire;
            }
        }
        if (earliest == std::chrono::steady_clock::time_point::max()) {
            return std::chrono::milliseconds::max(); // No active timers
        }
        auto now = std::chrono::steady_clock::now();
        if (earliest <= now) {
            return std::chrono::milliseconds(0);
        }
        return std::chrono::duration_cast<std::chrono::milliseconds>(earliest - now);
    }
}
