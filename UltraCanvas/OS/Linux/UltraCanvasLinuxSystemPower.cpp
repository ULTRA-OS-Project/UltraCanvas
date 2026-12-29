// OS/Linux/UltraCanvasLinuxSystemPower.cpp
// UltraCanvasSystemPower on Linux.
//
//   - Who dims and suspends: a desktop environment's power manager owns a
//     well-known name on the session bus (GNOME's settings daemon, Plasma's
//     PowerDevil, Xfce's and MATE's power managers, or anybody serving the
//     old org.freedesktop.PowerManagement). One of them there, and this
//     program keeps its hands off.
//   - Idle time: the X server's IDLETIME system counter (the SYNC
//     extension, in libXext) - milliseconds since the last input event from
//     any device, the same clock every X11 screensaver reads. Read on a
//     connection of this file's own, so a program with no window asks too.
//     A player that calls XResetScreenSaver to keep the screen on (mpv's
//     heartbeat, `xdg-screensaver reset`) sets this counter back to 0, so
//     it needs no detecting.
//     A Wayland build asks the compositor: ext-idle-notify-v1, one
//     notification of kWaylandIdleSeconds on a connection of this file's
//     own. The protocol says "idle" and "back", not a number, so the time
//     reads 0 until the notification comes and counts from there; the
//     compositor holds the notification back while a window inhibits idle
//     (zwp_idle_inhibit: a film), so that reads as 0 too. A compositor
//     without the protocol (GNOME's, which has its own power manager): -1.
//   - Inhibitors: logind's ListInhibitors, any "idle" lock in "block" mode;
//     and org.freedesktop.ScreenSaver's Inhibit / UnInhibit, served here on
//     the session bus by a small thread with its own GLib main context, for
//     the programs that ask there (Firefox, Chromium, VLC). An inhibition
//     goes with the program that asked: when its bus name loses its owner
//     the cookie is forgotten.
//     X11, a program that suspends the X screen saver instead
//     (XScreenSaverSuspend: SDL games, older players): the server tells
//     nobody, but it shows - the saver's timeout passes and the saver is
//     still off. So while inhibitions are served this file runs the X
//     screen saver (MIT-SCREEN-SAVER, through libXss where it is installed;
//     loaded at run time, the build does not need it) with a timeout of
//     kSaverProbeSeconds and told neither to blank nor to repaint: it only
//     changes its state. It has no window of its own, not even one off the
//     screen: while any saver window is up the server does not bring the
//     windows it keeps a copy of itself (32-bit ones, and those with a
//     backing store) to the screen, and they stand still until the next
//     input. The user's own settings are kept in a property on the root
//     window and put back at the end - by the next run if this one dies; a
//     timeout longer than a request can carry is the server's default, and
//     asked for as that. Another program being the saver (a locker) is
//     left alone, and gets the user's timeout back when it comes later; its
//     timeout is read the same way.
//   - Backlight: the first device under /sys/class/backlight that belongs
//     to the firmware or the platform (else the first of any type), its
//     `brightness` out of `max_brightness`. Written directly where the file
//     is writable (the `video` group's udev rule), else through logind's
//     Session.SetBrightness, which an active local session may call.
//   - On battery: a power supply of type "Battery" - not a mouse's or a
//     keyboard's (scope "Device") - whose status is "Discharging".
//   - Suspend: logind's Manager.CanSuspend ("yes") and Suspend(false) - no
//     password prompt; a session that may not suspend is told so.
//
// Version: 1.1.1
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework

#include "UltraCanvasSystemPowerBackend.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <gio/gio.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <dirent.h>
#include <dlfcn.h>
#include <poll.h>
#include <unistd.h>

// Xlib last: its macros (None, Bool, Status, ...) are not for the headers above.
#ifndef ULTRACANVAS_DISPLAY_WAYLAND
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/extensions/sync.h>
#else
#include <wayland-client.h>
#include "ext-idle-notify-v1-client-protocol.h"
#endif

namespace UltraCanvas {
namespace SystemPowerBackend {

namespace {

    constexpr int kCallTimeoutMs = 3000;
    constexpr const char* kLogind = "org.freedesktop.login1";
    constexpr const char* kLogindPath = "/org/freedesktop/login1";
    constexpr const char* kLogindManager = "org.freedesktop.login1.Manager";

    std::string ReadLine(const std::string& path) {
        std::ifstream file(path);
        std::string line;
        if (file) std::getline(file, line);
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' ')) line.pop_back();
        return line;
    }

    long ReadNumber(const std::string& path, long fallback = -1) {
        const std::string text = ReadLine(path);
        if (text.empty()) return fallback;
        char* end = nullptr;
        const long value = std::strtol(text.c_str(), &end, 10);
        return end == text.c_str() ? fallback : value;
    }

    std::vector<std::string> Entries(const std::string& path) {
        std::vector<std::string> names;
        if (DIR* dir = ::opendir(path.c_str())) {
            while (dirent* entry = ::readdir(dir)) {
                if (entry->d_name[0] != '.') names.emplace_back(entry->d_name);
            }
            ::closedir(dir);
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    // A session bus without the variable is systemd's per-user one; GIO
    // would autolaunch one otherwise, which nothing here should wait for.
    bool HaveSessionBus() {
        const char* address = std::getenv("DBUS_SESSION_BUS_ADDRESS");
        if (address && *address) return true;
        const char* runtime = std::getenv("XDG_RUNTIME_DIR");
        return runtime && *runtime && access((std::string(runtime) + "/bus").c_str(), F_OK) == 0;
    }

    std::string Words(GError* gerror) {
        if (!gerror) return "no answer";
        g_dbus_error_strip_remote_error(gerror);
        std::string text = gerror->message ? gerror->message : "no answer";
        g_error_free(gerror);
        return text;
    }

    // A reply, or null with the system's own words in `error`.
    GVariant* Ask(GBusType which, const char* name, const char* path, const char* iface, const char* method,
                  GVariant* parameters, const char* replyType, std::string& error) {
        GError* gerror = nullptr;
        GDBusConnection* bus = g_bus_get_sync(which, nullptr, &gerror);
        if (!bus) {
            if (parameters) g_variant_unref(g_variant_ref_sink(parameters));
            error = Words(gerror);
            return nullptr;
        }
        GVariant* reply = g_dbus_connection_call_sync(bus, name, path, iface, method, parameters,
                                                      replyType ? G_VARIANT_TYPE(replyType) : nullptr,
                                                      G_DBUS_CALL_FLAGS_NONE, kCallTimeoutMs, nullptr, &gerror);
        g_object_unref(bus);
        if (!reply) error = Words(gerror);
        return reply;
    }

    bool NameHasOwner(GBusType which, const char* name) {
        std::string ignored;
        GVariant* reply = Ask(which, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
                              "NameHasOwner", g_variant_new("(s)", name), "(b)", ignored);
        if (!reply) return false;
        gboolean owned = FALSE;
        g_variant_get(reply, "(b)", &owned);
        g_variant_unref(reply);
        return owned != FALSE;
    }

    // The object path of this process's logind session; "" with the reason.
    std::string OwnSession(std::string& error) {
        GVariant* reply = Ask(G_BUS_TYPE_SYSTEM, kLogind, kLogindPath, kLogindManager, "GetSession",
                              g_variant_new("(s)", "auto"), "(o)", error);
        if (!reply) {
            reply = Ask(G_BUS_TYPE_SYSTEM, kLogind, kLogindPath, kLogindManager, "GetSessionByPID",
                        g_variant_new("(u)", static_cast<guint32>(getpid())), "(o)", error);
        }
        if (!reply) return {};
        const gchar* path = nullptr;
        g_variant_get(reply, "(&o)", &path);
        std::string result = path ? path : "";
        g_variant_unref(reply);
        return result;
    }

    // ===== THE BACKLIGHT =====

    const char* const kBacklightRoot = "/sys/class/backlight";

    // The panel's own backlight: the firmware's or the platform's interface
    // where there is one (it is the one the keyboard's brightness keys move),
    // else whatever the graphics driver offers.
    std::string BacklightDevice() {
        std::string first;
        for (const std::string& name : Entries(kBacklightRoot)) {
            const std::string dir = std::string(kBacklightRoot) + "/" + name;
            if (ReadNumber(dir + "/max_brightness") <= 0) continue;
            const std::string type = ReadLine(dir + "/type");
            if (type == "firmware" || type == "platform") return name;
            if (first.empty()) first = name;
        }
        return first;
    }

    // ===== THE IDLE COUNTER =====

#ifndef ULTRACANVAS_DISPLAY_WAYLAND
    // MIT-SCREEN-SAVER as libXss speaks it. The library is loaded when it is
    // installed (libXss.so.1 - every desktop has it, a browser needs it);
    // the build needs neither it nor its header, so the reply's layout and
    // the values used of its state and kind are written out here.
    struct XssInfo {
        Window window;
        int state;
        int kind;
        unsigned long tilOrSince;
        unsigned long idle;
        unsigned long eventMask;
    };
    constexpr int kXssSaverOff = 0;
    constexpr int kXssSaverExternal = 2;   // a program's window is the saver

    struct Xss {
        Bool (*queryExtension)(Display*, int*, int*) = nullptr;
        Status (*queryInfo)(Display*, Drawable, XssInfo*) = nullptr;
        void (*setAttributes)(Display*, Drawable, int, int, unsigned int, unsigned int, unsigned int, int,
                              unsigned int, Visual*, unsigned long, XSetWindowAttributes*) = nullptr;
        void (*unsetAttributes)(Display*, Drawable) = nullptr;
        bool usable = false;
    };

    // The timeout while this program is the X screen saver, and how long
    // past a timeout the saver may still be off before that means
    // "suspended" (the server's timer is not exact to the second).
    constexpr int kSaverProbeSeconds = 20;
    constexpr int kSaverSlackSeconds = 3;
    constexpr const char* kSaverBeforeProperty = "_ULTRACANVAS_SCREEN_SAVER_BEFORE";

    // XSetScreenSaver carries its times in 16 bits with a sign: 10 hours
    // arrive as a negative number, and the server's BadValue ends the
    // program. A time that long is always the server's own default (Xorg -s
    // and -p, BlankTime in xorg.conf), since no request can set one, and -1
    // asks for that default.
    constexpr int kLongestSaverSeconds = 32767;
    constexpr int kSaverDefault = -1;

    struct IdleCounter {
        std::mutex mutex;
        bool tried = false;
        Display* display = nullptr;
        XSyncCounter counter = 0;
        bool found = false;
        Xss xss;
        bool saverTaken = false;
        int savedTimeout = 0, savedInterval = 0, savedBlanking = 0, savedExposures = 0;
    };

    IdleCounter& Idle() {
        static IdleCounter counter;
        return counter;
    }

    void LoadXss(IdleCounter& idle) {
        void* library = dlopen("libXss.so.1", RTLD_NOW | RTLD_LOCAL);
        if (!library) return;
        Xss& xss = idle.xss;
        xss.queryExtension = reinterpret_cast<decltype(xss.queryExtension)>(dlsym(library, "XScreenSaverQueryExtension"));
        xss.queryInfo = reinterpret_cast<decltype(xss.queryInfo)>(dlsym(library, "XScreenSaverQueryInfo"));
        xss.setAttributes = reinterpret_cast<decltype(xss.setAttributes)>(dlsym(library, "XScreenSaverSetAttributes"));
        xss.unsetAttributes = reinterpret_cast<decltype(xss.unsetAttributes)>(dlsym(library, "XScreenSaverUnsetAttributes"));
        int eventBase = 0, errorBase = 0;
        xss.usable = xss.queryExtension && xss.queryInfo && xss.setAttributes && xss.unsetAttributes &&
                     xss.queryExtension(idle.display, &eventBase, &errorBase);
    }

    // Under the lock. The connection stays open for the life of the program.
    void OpenIdleCounter(IdleCounter& idle) {
        idle.tried = true;
        idle.display = XOpenDisplay(nullptr);
        if (!idle.display) return;
        LoadXss(idle);
        int eventBase = 0, errorBase = 0, major = 0, minor = 0;
        if (!XSyncQueryExtension(idle.display, &eventBase, &errorBase) ||
            !XSyncInitialize(idle.display, &major, &minor)) {
            return;
        }
        int count = 0;
        XSyncSystemCounter* counters = XSyncListSystemCounters(idle.display, &count);
        for (int i = 0; counters && i < count; ++i) {
            if (counters[i].name && std::strcmp(counters[i].name, "IDLETIME") == 0) {
                idle.counter = counters[i].counter;
                idle.found = true;
                break;
            }
        }
        if (counters) XSyncFreeSystemCounterList(counters);
    }

    // A time read from the server, as it can be set again.
    int SettableSaverSeconds(int seconds) {
        return seconds < 0 || seconds > kLongestSaverSeconds ? kSaverDefault : seconds;
    }

    // The timeout now, as it can be set again. XGetScreenSaver answers in 16
    // bits too, so 20 hours read as an hour and 48 minutes; the extension
    // tells the time left in milliseconds, and while the saver is off that
    // and the idle time make the whole of it.
    int SettableSaverTimeout(IdleCounter& idle, int timeout) {
        XssInfo info{};
        if (idle.xss.queryInfo(idle.display, DefaultRootWindow(idle.display), &info) &&
            info.state == kXssSaverOff && info.tilOrSince > 0) {
            const uint64_t whole = static_cast<uint64_t>(info.tilOrSince) + info.idle;
            if (whole / 1000 > static_cast<uint64_t>(kLongestSaverSeconds)) return kSaverDefault;
        }
        return SettableSaverSeconds(timeout);
    }

    std::atomic<bool> g_saverRequestRefused{false};
    int NoteSaverRefusal(Display*, XErrorEvent*) {
        g_saverRequestRefused.store(true);
        return 0;
    }

    // Under the lock. A screen saver that shows nothing, with a short
    // timeout, so that "the timeout has passed and the saver is off" can be
    // seen before the screen would dim.
    void TakeScreenSaver(IdleCounter& idle) {
        if (!idle.tried) OpenIdleCounter(idle);
        if (idle.saverTaken || !idle.display || !idle.xss.usable) return;
        const Window root = DefaultRootWindow(idle.display);

        // BadAccess when another program is the saver already: noted, not
        // fatal. Only asked: a saver window of ours would stop the drawing of
        // every 32-bit window for as long as the saver is on.
        XSync(idle.display, False);
        g_saverRequestRefused.store(false);
        XErrorHandler previous = XSetErrorHandler(NoteSaverRefusal);
        idle.xss.setAttributes(idle.display, root, -1, -1, 1, 1, 0, CopyFromParent, CopyFromParent,
                               nullptr, 0, nullptr);
        XSync(idle.display, False);
        XSetErrorHandler(previous);
        if (g_saverRequestRefused.load()) return;
        idle.xss.unsetAttributes(idle.display, root);

        // The user's own timeout: what an earlier run that died left on the
        // root window, else what the server has now.
        const Atom before = XInternAtom(idle.display, kSaverBeforeProperty, False);
        Atom type = 0;
        int format = 0;
        unsigned long items = 0, left = 0;
        unsigned char* data = nullptr;
        bool kept = false;
        if (XGetWindowProperty(idle.display, root, before, 0, 4, False, XA_INTEGER, &type, &format, &items, &left,
                               &data) == Success && data) {
            if (type == XA_INTEGER && format == 32 && items == 4) {
                const long* values = reinterpret_cast<const long*>(data);
                // Settable: a run before 1.1.1 kept a long time as it read it
                idle.savedTimeout = SettableSaverSeconds(static_cast<int>(values[0]));
                idle.savedInterval = SettableSaverSeconds(static_cast<int>(values[1]));
                idle.savedBlanking = static_cast<int>(values[2]);
                idle.savedExposures = static_cast<int>(values[3]);
                kept = true;
            }
            XFree(data);
        }
        if (!kept) {
            XGetScreenSaver(idle.display, &idle.savedTimeout, &idle.savedInterval, &idle.savedBlanking,
                            &idle.savedExposures);
            idle.savedTimeout = SettableSaverTimeout(idle, idle.savedTimeout);
            idle.savedInterval = SettableSaverSeconds(idle.savedInterval);
            const long values[4] = {idle.savedTimeout, idle.savedInterval, idle.savedBlanking, idle.savedExposures};
            XChangeProperty(idle.display, root, before, XA_INTEGER, 32, PropModeReplace,
                            reinterpret_cast<const unsigned char*>(values), 4);
        }
        XSetScreenSaver(idle.display, kSaverProbeSeconds, idle.savedInterval, DontPreferBlanking,
                        DontAllowExposures);
        XSync(idle.display, False);
        idle.saverTaken = true;
    }

    // Under the lock. The user's timeout and blanking back.
    void ReleaseScreenSaver(IdleCounter& idle) {
        if (!idle.saverTaken || !idle.display) return;
        const Window root = DefaultRootWindow(idle.display);
        XSetScreenSaver(idle.display, idle.savedTimeout, idle.savedInterval, idle.savedBlanking,
                        idle.savedExposures);
        XDeleteProperty(idle.display, root, XInternAtom(idle.display, kSaverBeforeProperty, False));
        XSync(idle.display, False);
        idle.saverTaken = false;
    }

    // Under the lock. A locker that became the screen saver after this
    // program would come up after the short timeout: it gets the user's.
    void YieldScreenSaver(IdleCounter& idle) {
        if (!idle.saverTaken || !idle.display) return;
        XssInfo info{};
        if (idle.xss.queryInfo(idle.display, DefaultRootWindow(idle.display), &info) &&
            info.kind == kXssSaverExternal) {
            ReleaseScreenSaver(idle);
        }
    }

    // Under the lock. A program suspended the X screen saver: its timeout
    // has passed, and it is off all the same. No answer (false) where the
    // saver has no timeout or libXss is not installed.
    bool ScreenSaverSuspended(IdleCounter& idle) {
        if (!idle.tried) OpenIdleCounter(idle);
        if (!idle.display || !idle.xss.usable) return false;
        int timeout = 0, interval = 0, blanking = 0, exposures = 0;
        XGetScreenSaver(idle.display, &timeout, &interval, &blanking, &exposures);
        if (timeout <= 0) return false;
        XssInfo info{};
        if (!idle.xss.queryInfo(idle.display, DefaultRootWindow(idle.display), &info)) return false;
        return info.state == kXssSaverOff &&
               info.idle > static_cast<unsigned long>(timeout + kSaverSlackSeconds) * 1000UL;
    }
#else
    // The compositor's idle notification: one of this length, and the time
    // counts from when it came.
    constexpr int kWaylandIdleSeconds = 5;

    struct WaylandIdle {
        std::mutex mutex;
        bool tried = false;
        wl_display* display = nullptr;
        wl_registry* registry = nullptr;
        wl_seat* seat = nullptr;
        ext_idle_notifier_v1* notifier = nullptr;
        ext_idle_notification_v1* notification = nullptr;
        bool idled = false;
        std::chrono::steady_clock::time_point idledAt;
    };

    WaylandIdle& Idle() {
        static WaylandIdle idle;
        return idle;
    }

    void IdleRegistryGlobal(void* data, wl_registry* registry, uint32_t name, const char* protocolName, uint32_t) {
        WaylandIdle& idle = *static_cast<WaylandIdle*>(data);
        const std::string what = protocolName ? protocolName : "";
        if (what == wl_seat_interface.name) {
            if (!idle.seat) idle.seat = static_cast<wl_seat*>(wl_registry_bind(registry, name, &wl_seat_interface, 1));
        } else if (what == ext_idle_notifier_v1_interface.name) {
            if (!idle.notifier) {
                idle.notifier = static_cast<ext_idle_notifier_v1*>(
                    wl_registry_bind(registry, name, &ext_idle_notifier_v1_interface, 1));
            }
        }
    }
    void IdleRegistryGlobalRemove(void*, wl_registry*, uint32_t) {}
    const wl_registry_listener kIdleRegistryListener = {IdleRegistryGlobal, IdleRegistryGlobalRemove};

    void IdleIdled(void* data, ext_idle_notification_v1*) {
        WaylandIdle& idle = *static_cast<WaylandIdle*>(data);
        idle.idled = true;
        idle.idledAt = std::chrono::steady_clock::now();
    }
    void IdleResumed(void* data, ext_idle_notification_v1*) {
        static_cast<WaylandIdle*>(data)->idled = false;
    }
    const ext_idle_notification_v1_listener kIdleNotificationListener = {IdleIdled, IdleResumed};

    // Under the lock.
    void CloseWaylandIdle(WaylandIdle& idle) {
        if (idle.notification) { ext_idle_notification_v1_destroy(idle.notification); idle.notification = nullptr; }
        if (idle.notifier) { ext_idle_notifier_v1_destroy(idle.notifier); idle.notifier = nullptr; }
        if (idle.seat) { wl_seat_destroy(idle.seat); idle.seat = nullptr; }
        if (idle.registry) { wl_registry_destroy(idle.registry); idle.registry = nullptr; }
        if (idle.display) { wl_display_disconnect(idle.display); idle.display = nullptr; }
        idle.idled = false;
    }

    // Under the lock. The connection stays open for the life of the program.
    void OpenWaylandIdle(WaylandIdle& idle) {
        idle.tried = true;
        idle.display = wl_display_connect(nullptr);
        if (!idle.display) return;
        idle.registry = wl_display_get_registry(idle.display);
        wl_registry_add_listener(idle.registry, &kIdleRegistryListener, &idle);
        if (wl_display_roundtrip(idle.display) < 0 || !idle.seat || !idle.notifier) {
            CloseWaylandIdle(idle);
            return;
        }
        idle.notification = ext_idle_notifier_v1_get_idle_notification(
            idle.notifier, static_cast<uint32_t>(kWaylandIdleSeconds) * 1000u, idle.seat);
        ext_idle_notification_v1_add_listener(idle.notification, &kIdleNotificationListener, &idle);
        if (wl_display_roundtrip(idle.display) < 0) CloseWaylandIdle(idle);
    }

    // Under the lock. What the compositor has sent since the last call,
    // without waiting for more. False when the connection is lost.
    bool PumpWaylandIdle(WaylandIdle& idle) {
        while (wl_display_prepare_read(idle.display) != 0) {
            if (wl_display_dispatch_pending(idle.display) < 0) return false;
        }
        wl_display_flush(idle.display);
        pollfd descriptor{wl_display_get_fd(idle.display), POLLIN, 0};
        if (poll(&descriptor, 1, 0) > 0 && (descriptor.revents & POLLIN)) {
            if (wl_display_read_events(idle.display) < 0) return false;
        } else {
            wl_display_cancel_read(idle.display);
            if (descriptor.revents & (POLLERR | POLLHUP)) return false;
        }
        return wl_display_dispatch_pending(idle.display) >= 0;
    }
#endif

    // ===== org.freedesktop.ScreenSaver =====

    const char* const kScreenSaverName = "org.freedesktop.ScreenSaver";
    const char* const kScreenSaverXml =
        "<node>"
        "  <interface name='org.freedesktop.ScreenSaver'>"
        "    <method name='Inhibit'>"
        "      <arg type='s' name='application_name' direction='in'/>"
        "      <arg type='s' name='reason_for_inhibit' direction='in'/>"
        "      <arg type='u' name='cookie' direction='out'/>"
        "    </method>"
        "    <method name='UnInhibit'>"
        "      <arg type='u' name='cookie' direction='in'/>"
        "    </method>"
        "  </interface>"
        "</node>";

    // The service, alive from ServeIdleInhibition to StopServingIdleInhibition
    // (or the program's end). Its thread owns every GLib object; the rest of
    // the program reads `inhibitions` under the mutex.
    class ScreenSaverService {
    public:
        struct Inhibition {
            std::string sender;        // the caller's unique bus name
            std::string application;
            guint watch = 0;           // on `sender`, to forget it when it goes
        };

        bool Start(std::string& error) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (running_) return true;
            }
            Stop();   // a run that ended by itself is joined before the next
            std::unique_lock<std::mutex> lock(mutex_);
            answered_ = false;
            failure_.clear();
            thread_ = std::thread([this] { Run(); });
            answered_cv_.wait_for(lock, std::chrono::seconds(5), [this] { return answered_; });
            if (!running_) {
                error = failure_.empty() ? std::string("the session bus does not answer") : failure_;
                lock.unlock();
                Stop();
                return false;
            }
            return true;
        }

        void Stop() {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (loop_) g_main_loop_quit(loop_);
            }
            if (thread_.joinable()) thread_.join();
        }

        bool Inhibited(std::string& who) {
            std::lock_guard<std::mutex> lock(mutex_);
            if (inhibitions_.empty()) return false;
            who = inhibitions_.begin()->second.application;
            return true;
        }

        ~ScreenSaverService() { Stop(); }

    private:
        void Answer(bool running, const std::string& failure) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                running_ = running;
                failure_ = failure;
                answered_ = true;
            }
            answered_cv_.notify_all();
        }

        void Run() {
            GMainContext* context = g_main_context_new();
            g_main_context_push_thread_default(context);
            GMainLoop* loop = g_main_loop_new(context, FALSE);
            {
                std::lock_guard<std::mutex> lock(mutex_);
                loop_ = loop;
            }

            GError* gerror = nullptr;
            GDBusConnection* bus = HaveSessionBus() ? g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &gerror) : nullptr;
            guint objects[2] = {0, 0};
            guint owner = 0;
            if (!bus) {
                Answer(false, gerror ? Words(gerror) : std::string("there is no session bus"));
            } else {
                GDBusNodeInfo* node = g_dbus_node_info_new_for_xml(kScreenSaverXml, nullptr);
                static const GDBusInterfaceVTable vtable = {&OnCall, nullptr, nullptr, {nullptr}};
                // Both paths are in use: the specification's and KDE's older one.
                const char* const paths[2] = {"/org/freedesktop/ScreenSaver", "/ScreenSaver"};
                for (int i = 0; node && i < 2; ++i) {
                    objects[i] = g_dbus_connection_register_object(bus, paths[i], node->interfaces[0], &vtable,
                                                                   this, nullptr, nullptr);
                }
                if (node) g_dbus_node_info_unref(node);
                bus_ = bus;
                owner = g_bus_own_name_on_connection(bus, kScreenSaverName, G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE,
                                                     &OnAcquired, &OnLost, this, nullptr);
                g_main_loop_run(loop);
            }

            // The end: forget what was asked, give the name back.
            std::map<guint32, Inhibition> gone;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                gone.swap(inhibitions_);
                running_ = false;
                loop_ = nullptr;
            }
            for (auto& entry : gone) {
                if (entry.second.watch) g_bus_unwatch_name(entry.second.watch);
            }
            if (owner) g_bus_unown_name(owner);
            if (bus) {
                for (guint id : objects) {
                    if (id) g_dbus_connection_unregister_object(bus, id);
                }
                g_object_unref(bus);
            }
            bus_ = nullptr;
            // What the unregistering queued runs before the context goes.
            while (g_main_context_iteration(context, FALSE)) {}
            g_main_loop_unref(loop);
            g_main_context_pop_thread_default(context);
            g_main_context_unref(context);
            Answer(false, failure_);
        }

        static void OnAcquired(GDBusConnection*, const gchar*, gpointer self) {
            static_cast<ScreenSaverService*>(self)->Answer(true, "");
        }

        // Not acquired (somebody serves it already), or taken away later.
        static void OnLost(GDBusConnection*, const gchar*, gpointer userData) {
            auto* self = static_cast<ScreenSaverService*>(userData);
            self->Answer(false, "org.freedesktop.ScreenSaver is served by another program");
            g_main_loop_quit(self->loop_);
        }

        static void OnCall(GDBusConnection*, const gchar* sender, const gchar*, const gchar*, const gchar* method,
                           GVariant* parameters, GDBusMethodInvocation* invocation, gpointer userData) {
            auto* self = static_cast<ScreenSaverService*>(userData);
            if (g_strcmp0(method, "Inhibit") == 0) {
                const gchar* application = nullptr;
                const gchar* reason = nullptr;
                g_variant_get(parameters, "(&s&s)", &application, &reason);
                const guint32 cookie = self->Add(sender ? sender : "", application ? application : "");
                g_dbus_method_invocation_return_value(invocation, g_variant_new("(u)", cookie));
                return;
            }
            if (g_strcmp0(method, "UnInhibit") == 0) {
                guint32 cookie = 0;
                g_variant_get(parameters, "(u)", &cookie);
                self->Remove(cookie, sender ? sender : "");
                g_dbus_method_invocation_return_value(invocation, nullptr);
                return;
            }
            g_dbus_method_invocation_return_error(invocation, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD,
                                                  "No such method: %s", method);
        }

        guint32 Add(const std::string& sender, const std::string& application) {
            Inhibition inhibition;
            inhibition.sender = sender;
            inhibition.application = application;
            if (bus_ && !sender.empty()) {
                inhibition.watch = g_bus_watch_name_on_connection(bus_, sender.c_str(), G_BUS_NAME_WATCHER_FLAGS_NONE,
                                                                  nullptr, &OnCallerGone, this, nullptr);
            }
            std::lock_guard<std::mutex> lock(mutex_);
            guint32 cookie = ++lastCookie_;
            if (cookie == 0) cookie = ++lastCookie_;
            inhibitions_[cookie] = inhibition;
            return cookie;
        }

        // Only the program that asked may take its inhibition back.
        void Remove(guint32 cookie, const std::string& sender) {
            guint watch = 0;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = inhibitions_.find(cookie);
                if (it == inhibitions_.end() || it->second.sender != sender) return;
                watch = it->second.watch;
                inhibitions_.erase(it);
            }
            if (watch) g_bus_unwatch_name(watch);
        }

        static void OnCallerGone(GDBusConnection*, const gchar* name, gpointer userData) {
            auto* self = static_cast<ScreenSaverService*>(userData);
            std::vector<guint> watches;
            {
                std::lock_guard<std::mutex> lock(self->mutex_);
                for (auto it = self->inhibitions_.begin(); it != self->inhibitions_.end();) {
                    if (it->second.sender == (name ? name : "")) {
                        if (it->second.watch) watches.push_back(it->second.watch);
                        it = self->inhibitions_.erase(it);
                    } else {
                        ++it;
                    }
                }
            }
            for (guint watch : watches) g_bus_unwatch_name(watch);
        }

        std::mutex mutex_;
        std::condition_variable answered_cv_;
        bool answered_ = false;
        bool running_ = false;
        std::string failure_;
        std::thread thread_;
        GMainLoop* loop_ = nullptr;          // under mutex_ outside the thread
        GDBusConnection* bus_ = nullptr;     // the thread's own
        std::map<guint32, Inhibition> inhibitions_;
        guint32 lastCookie_ = 0;
    };

    ScreenSaverService& Service() {
        static ScreenSaverService service;
        return service;
    }

    std::atomic<bool> g_serving{false};

} // namespace

std::string BackendName() {
#ifdef ULTRACANVAS_DISPLAY_WAYLAND
    return "logind+wayland";
#else
    return "logind+x11";
#endif
}

bool HasSystemPowerManager(std::string& name) {
    name.clear();
    if (!HaveSessionBus()) return false;
    static const struct { const char* busName; const char* who; } kManagers[] = {
        {"org.gnome.SettingsDaemon.Power", "GNOME"},
        {"org.kde.Solid.PowerManagement", "Plasma"},
        {"org.xfce.PowerManager", "Xfce"},
        {"org.mate.PowerManager", "MATE"},
        {"org.cinnamon.SettingsDaemon.Power", "Cinnamon"},
        {"org.freedesktop.PowerManagement", "org.freedesktop.PowerManagement"},
    };
    for (const auto& manager : kManagers) {
        if (NameHasOwner(G_BUS_TYPE_SESSION, manager.busName)) {
            name = manager.who;
            return true;
        }
    }
    return false;
}

int IdleSeconds() {
#ifdef ULTRACANVAS_DISPLAY_WAYLAND
    WaylandIdle& idle = Idle();
    std::lock_guard<std::mutex> lock(idle.mutex);
    if (!idle.tried) OpenWaylandIdle(idle);
    if (!idle.notification) return -1;
    if (!PumpWaylandIdle(idle)) {
        CloseWaylandIdle(idle);
        return -1;
    }
    if (!idle.idled) return 0;
    const auto since = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now() - idle.idledAt).count();
    const int64_t seconds = static_cast<int64_t>(kWaylandIdleSeconds) + since;
    return seconds > INT32_MAX ? INT32_MAX : static_cast<int>(seconds);
#else
    IdleCounter& idle = Idle();
    std::lock_guard<std::mutex> lock(idle.mutex);
    if (!idle.tried) OpenIdleCounter(idle);
    if (!idle.display || !idle.found) return -1;
    YieldScreenSaver(idle);
    XSyncValue value;
    if (!XSyncQueryCounter(idle.display, idle.counter, &value)) return -1;
    const int64_t milliseconds = (static_cast<int64_t>(XSyncValueHigh32(value)) << 32) |
                                 static_cast<int64_t>(XSyncValueLow32(value));
    if (milliseconds < 0) return -1;
    const int64_t seconds = milliseconds / 1000;
    return seconds > INT32_MAX ? INT32_MAX : static_cast<int>(seconds);
#endif
}

bool IsIdleInhibited(std::string& who) {
    who.clear();
    if (g_serving.load() && Service().Inhibited(who)) return true;
#ifndef ULTRACANVAS_DISPLAY_WAYLAND
    {
        IdleCounter& idle = Idle();
        std::lock_guard<std::mutex> lock(idle.mutex);
        if (ScreenSaverSuspended(idle)) {
            who = "X screen saver";
            return true;
        }
    }
#endif

    std::string ignored;
    GVariant* reply = Ask(G_BUS_TYPE_SYSTEM, kLogind, kLogindPath, kLogindManager, "ListInhibitors", nullptr,
                          "(a(ssssuu))", ignored);
    if (!reply) return false;
    bool inhibited = false;
    GVariantIter* iter = nullptr;
    g_variant_get(reply, "(a(ssssuu))", &iter);
    const gchar* what = nullptr;
    const gchar* program = nullptr;
    const gchar* why = nullptr;
    const gchar* mode = nullptr;
    guint32 uid = 0, pid = 0;
    while (!inhibited && g_variant_iter_next(iter, "(&s&s&s&suu)", &what, &program, &why, &mode, &uid, &pid)) {
        if (g_strcmp0(mode, "block") != 0) continue;
        // "idle", or one of several: "sleep:idle".
        const std::string list = std::string(":") + (what ? what : "") + ":";
        if (list.find(":idle:") == std::string::npos) continue;
        inhibited = true;
        who = program ? program : "";
    }
    g_variant_iter_free(iter);
    g_variant_unref(reply);
    return inhibited;
}

bool ServeIdleInhibition(std::string& error) {
#ifndef ULTRACANVAS_DISPLAY_WAYLAND
    // The X screen saver first: it needs no bus, and a session without one
    // still has programs that suspend it.
    {
        IdleCounter& idle = Idle();
        std::lock_guard<std::mutex> lock(idle.mutex);
        TakeScreenSaver(idle);
    }
#endif
    if (!HaveSessionBus()) {
        error = "there is no session bus";
        return false;
    }
    if (!Service().Start(error)) {
        g_serving.store(false);
        return false;
    }
    g_serving.store(true);
    return true;
}

void StopServingIdleInhibition() {
    g_serving.store(false);
    Service().Stop();
#ifndef ULTRACANVAS_DISPLAY_WAYLAND
    IdleCounter& idle = Idle();
    std::lock_guard<std::mutex> lock(idle.mutex);
    ReleaseScreenSaver(idle);
#endif
}

int ScreenBrightness() {
    const std::string device = BacklightDevice();
    if (device.empty()) return -1;
    const std::string dir = std::string(kBacklightRoot) + "/" + device;
    const long highest = ReadNumber(dir + "/max_brightness");
    const long now = ReadNumber(dir + "/brightness");
    if (highest <= 0 || now < 0) return -1;
    return static_cast<int>(std::lround(100.0 * static_cast<double>(std::min(now, highest)) /
                                        static_cast<double>(highest)));
}

bool SetScreenBrightness(int percent, std::string& error) {
    const std::string device = BacklightDevice();
    if (device.empty()) {
        error = Tr("This screen has no backlight to set.");
        return false;
    }
    const std::string dir = std::string(kBacklightRoot) + "/" + device;
    const long highest = ReadNumber(dir + "/max_brightness");
    // Never 0: on many panels that is the light switched off.
    const long raw = std::clamp(std::lround(static_cast<double>(percent) * static_cast<double>(highest) / 100.0),
                                1L, highest);
    const std::string file = dir + "/brightness";
    if (access(file.c_str(), W_OK) == 0) {
        std::ofstream out(file);
        out << raw << std::endl;
        if (out.good()) return true;
    }
    // Not this user's file: logind writes it for an active local session.
    std::string reason;
    const std::string session = OwnSession(reason);
    if (!session.empty()) {
        GVariant* reply = Ask(G_BUS_TYPE_SYSTEM, kLogind, session.c_str(), "org.freedesktop.login1.Session",
                              "SetBrightness",
                              g_variant_new("(ssu)", "backlight", device.c_str(), static_cast<guint32>(raw)),
                              nullptr, reason);
        if (reply) {
            g_variant_unref(reply);
            return true;
        }
    }
    error = TrF("The system refused ({0}).", reason);
    return false;
}

bool IsOnBattery() {
    const std::string root = "/sys/class/power_supply";
    for (const std::string& name : Entries(root)) {
        const std::string dir = root + "/" + name;
        if (ReadLine(dir + "/type") != "Battery") continue;
        if (ReadLine(dir + "/scope") == "Device") continue;   // a mouse's, a keyboard's
        if (ReadLine(dir + "/present") == "0") continue;
        return ReadLine(dir + "/status") == "Discharging";
    }
    return false;
}

bool CanSuspend() {
    std::string ignored;
    GVariant* reply = Ask(G_BUS_TYPE_SYSTEM, kLogind, kLogindPath, kLogindManager, "CanSuspend", nullptr, "(s)",
                          ignored);
    if (!reply) return false;
    const gchar* answer = nullptr;
    g_variant_get(reply, "(&s)", &answer);
    const bool can = g_strcmp0(answer, "yes") == 0;
    g_variant_unref(reply);
    return can;
}

bool Suspend(std::string& error) {
    std::string reason;
    GVariant* reply = Ask(G_BUS_TYPE_SYSTEM, kLogind, kLogindPath, kLogindManager, "Suspend",
                          g_variant_new("(b)", FALSE), nullptr, reason);
    if (!reply) {
        error = TrF("The system refused ({0}).", reason);
        return false;
    }
    g_variant_unref(reply);
    return true;
}

} // namespace SystemPowerBackend
} // namespace UltraCanvas
