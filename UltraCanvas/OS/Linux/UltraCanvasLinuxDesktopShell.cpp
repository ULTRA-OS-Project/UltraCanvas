// OS/Linux/UltraCanvasLinuxDesktopShell.cpp
// The X11 backend of UltraCanvasDesktopShell: the window list and the virtual
// desktops through the EWMH properties every window manager on ULTRA OS and
// the Linux desktops maintains (_NET_CLIENT_LIST_STACKING, _NET_ACTIVE_WINDOW,
// _NET_WM_DESKTOP, _NET_CURRENT_DESKTOP, ...), window actions as the client
// messages the specification prescribes (so the window manager, not this
// module, decides how a window is raised or closed), the screenshot through
// XGetImage on the root window written by cairo's PNG writer, and the device
// activity from procfs and sysfs:
//
//   - /proc/asound/card*/pcm*{c,p}/sub*/status says "state: RUNNING" while a
//     capture (c) or playback (p) stream is open and running - the microphone
//     and speaker markers, without a sound-server dependency.
//   - /proc/<pid>/fd/* linking to /dev/video* is a process holding a camera;
//     only the user's own processes are readable, which is exactly the set
//     that can use the user's camera.
//   - /sys/class/power_supply/*/{type,capacity,status} is the battery.
//   - The keyboard layout comes from XKB: the layouts the server was
//     configured with (_XKB_RULES_NAMES) indexed by the group in effect.
//
// The queries open a connection of their own rather than borrowing the
// application's: they run from any thread the caller likes, and a shell that
// has no UltraCanvas window yet (a headless --list) still gets an answer.
// The monitor keeps a second connection with PropertyChangeMask on the root
// window and sleeps in poll() on it and on a wake pipe, so Stop() returns
// promptly and nothing spins.
// Version: 1.11.0 - CaptureScreenArea with the mouse pointer (XFixesGetCursorImage), where the
//                  build and the server have XFixes
// Version: 1.10.0 - a tap of the Super key under a window manager that holds the Super key itself
//                  (GNOME, Cinnamon, Xfce): XInput 2.2 is asked for, whose raw events come during
//                  another client's grab. With 2.0 Super+Space counted as the tap and the tap did
//                  not; Super+click is no tap either. Keys by the names KeyShortcut writes
//                  ("Space", "PageUp", ";")
// Version: 1.9.0 - ListScreens says how large a monitor is: its EDID, else RandR's millimetres
// Version: 1.8.0 - ListScreens says what a monitor is called (its EDID, a property of the RandR
//                  output) and whether it is the computer's own panel
// Version: 1.7.1 - ListScreens gives each monitor its RandR name
// Version: 1.7.0 - GetPointerPosition (XQueryPointer on the root window)
// Version: 1.6.3 - CaptureWindowImage: the window's rectangle of the screen
// Version: 1.6.2 - KillProcess moved to UltraCanvasLinuxDesktopShellSession.cpp,
//                  shared with the Wayland backend
// Version: 1.6.1 - the procfs and sysfs probes moved to
//                  UltraCanvasLinuxDeviceProbes.cpp, shared with the Wayland backend
// Version: 1.6.0 - CaptureScreenArea: one rectangle of the root window (XGetImage of
//                  that much, not the whole screen and a crop)
// Version: 1.2.1 - ReserveScreenEdges reserves only the root's edges the window
//                  lies on, its strips the window's own extent: a desktop on
//                  one monitor of several claims nothing on the others
// Version: 1.2.0 - "Super" alone, a tap of the Super key, watched through
//                  XInput2's raw key events (no grab, so every Super+X
//                  combination still reaches its owner); the end of the
//                  session, the lock and the loudspeaker moved to files of
//                  their own (UltraCanvasLinuxDesktopShellSession.cpp,
//                  UltraCanvasLinuxDesktopShellAudio.cpp); the notification
//                  area to UltraCanvasLinuxTrayHost.cpp (StatusNotifierWatcher
//                  and host over D-Bus), with the pointer's position shared
//                  through UltraCanvasLinuxDesktopShellInternal.h
// Version: 1.1.5 - a held shortcut counts once on a server without detectable
//                  auto-repeat: the release before each repeat is dropped
// Version: 1.1.4 - ListScreens (RandR monitors); the wake pipes no longer
//                  block: draining one after the wake hung Stop() for good
// Version: 1.1.3 - DesktopReplacement, EndSession and the tray host (none of
//                  them here: the session owns the desktop, the sign-out and
//                  the tray, which on X11 is a protocol of its own)
// Version: 1.1.2 - ListNativeApplications (none: desktop entries are the list);
//                  ReplaceSystemDesktop (none: the session starts the desktop)
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasDesktopShellBackend.h"
#include "UltraCanvasFileAssociations.h"
#include "UltraCanvasLinuxDeviceProbes.h"
#include "UltraCanvasLinuxDesktopShellInternal.h"
#include "UltraCanvasLinuxKeys.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <chrono>
#include <thread>
#include <csignal>
#include <new>
#include <sstream>

#include <dirent.h>
#include <fcntl.h>
#include <atomic>
#include <poll.h>
#include <sys/stat.h>
#include <unistd.h>

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/XInput2.h>
#ifdef ULTRACANVAS_HAS_XFIXES
#include <X11/extensions/Xfixes.h>
#endif
#include <X11/keysym.h>
#include <X11/XKBlib.h>
#include <cairo/cairo.h>

namespace fs = std::filesystem;

namespace UltraCanvas {
namespace DesktopShellBackend {

namespace {

    // ===== ONE CONNECTION FOR THE QUERIES =====
    // Opened on first use and kept; Xlib is not thread-safe per connection,
    // so every query holds the mutex for its duration.
    std::mutex g_queryMutex;
    Display* g_queryDisplay = nullptr;
    bool g_queryTried = false;

    // Xlib reports a bad window (one that closed between the list and the
    // query) through the error handler, which by default exits the process.
    // The queries install a handler that only notes the error.
    int IgnoreXError(Display*, XErrorEvent*) { return 0; }

    Display* QueryDisplay() {
        if (!g_queryDisplay && !g_queryTried) {
            g_queryTried = true;
            g_queryDisplay = XOpenDisplay(nullptr);
        }
        return g_queryDisplay;
    }

    struct ScopedErrorHandler {
        XErrorHandler previous;
        ScopedErrorHandler() : previous(XSetErrorHandler(IgnoreXError)) {}
        ~ScopedErrorHandler() { XSetErrorHandler(previous); }
    };

    Atom InternAtom(Display* d, const char* name) { return XInternAtom(d, name, False); }

    // A property as raw bytes plus its type and format; empty when absent.
    struct PropertyData {
        Atom type = None;
        int format = 0;
        std::vector<unsigned char> bytes;
        unsigned long items = 0;
    };

    bool GetProperty(Display* d, Window w, Atom property, Atom requestedType, PropertyData& out) {
        Atom actualType = None;
        int actualFormat = 0;
        unsigned long items = 0, bytesAfter = 0;
        unsigned char* data = nullptr;
        const int status = XGetWindowProperty(d, w, property, 0, 1L << 20, False, requestedType,
                                              &actualType, &actualFormat, &items, &bytesAfter, &data);
        if (status != Success || !data) {
            if (data) XFree(data);
            return false;
        }
        if (actualType == None || items == 0) {
            XFree(data);
            return false;
        }
        out.type = actualType;
        out.format = actualFormat;
        out.items = items;
        // Format 32 items are longs in memory whatever the platform's long is.
        const size_t itemBytes = actualFormat == 32 ? sizeof(long) : static_cast<size_t>(actualFormat / 8);
        out.bytes.assign(data, data + items * itemBytes);
        XFree(data);
        return true;
    }

    std::vector<long> GetLongs(Display* d, Window w, Atom property, Atom type) {
        PropertyData data;
        std::vector<long> values;
        if (!GetProperty(d, w, property, type, data) || data.format != 32) return values;
        values.resize(data.items);
        std::memcpy(values.data(), data.bytes.data(), data.items * sizeof(long));
        return values;
    }

    long GetLong(Display* d, Window w, Atom property, Atom type, long fallback) {
        const std::vector<long> values = GetLongs(d, w, property, type);
        return values.empty() ? fallback : values[0];
    }

    std::string GetUtf8String(Display* d, Window w, Atom property, Atom utf8) {
        PropertyData data;
        if (GetProperty(d, w, property, utf8, data) && data.format == 8) {
            return std::string(data.bytes.begin(), data.bytes.end());
        }
        return "";
    }

    std::string GetLatin1String(Display* d, Window w, Atom property) {
        PropertyData data;
        if (GetProperty(d, w, property, XA_STRING, data) && data.format == 8) {
            std::string text(data.bytes.begin(), data.bytes.end());
            // WM_NAME is Latin-1 by definition; the bytes above 127 need to
            // become UTF-8 to be a std::string the framework can draw.
            std::string utf8;
            for (unsigned char c : text) {
                if (c < 0x80) utf8 += static_cast<char>(c);
                else { utf8 += static_cast<char>(0xC0 | (c >> 6)); utf8 += static_cast<char>(0x80 | (c & 0x3F)); }
            }
            return utf8;
        }
        return "";
    }

    Window RootOf(Display* d) { return DefaultRootWindow(d); }

    // The EWMH client message to the root window; the manager acts on it.
    bool SendRootMessage(Display* d, Window target, const char* messageType,
                         long l0 = 0, long l1 = 0, long l2 = 0, long l3 = 0, long l4 = 0) {
        XEvent event;
        std::memset(&event, 0, sizeof(event));
        event.xclient.type = ClientMessage;
        event.xclient.window = target;
        event.xclient.message_type = InternAtom(d, messageType);
        event.xclient.format = 32;
        event.xclient.data.l[0] = l0;
        event.xclient.data.l[1] = l1;
        event.xclient.data.l[2] = l2;
        event.xclient.data.l[3] = l3;
        event.xclient.data.l[4] = l4;
        const Status ok = XSendEvent(d, RootOf(d), False,
                                     SubstructureRedirectMask | SubstructureNotifyMask, &event);
        XFlush(d);
        return ok != 0;
    }

    // ===== PROCFS / SYSFS READS =====
    // Shared with the Wayland backend (UltraCanvasLinuxDeviceProbes.cpp).
    using LinuxProbes::ReadTextFile;
    using LinuxProbes::ListDirectory;
    using LinuxProbes::ProbeAudio;
    using LinuxProbes::ProbeCamera;
    using LinuxProbes::ProbeBattery;

    // The layouts the server was configured with ("us,de") and the group in
    // effect. Held under the query mutex because it uses the query display.
    void ProbeKeyboardLayout(DesktopDeviceActivity& activity) {
        Display* d = QueryDisplay();
        if (!d) return;
        ScopedErrorHandler guard;
        PropertyData names;
        const Atom rulesAtom = InternAtom(d, "_XKB_RULES_NAMES");
        if (!GetProperty(d, RootOf(d), rulesAtom, XA_STRING, names) || names.format != 8) return;
        // Five NUL-separated strings: rules, model, layout, variant, options.
        std::vector<std::string> parts;
        std::string current;
        for (unsigned char c : names.bytes) {
            if (c == '\0') { parts.push_back(current); current.clear(); }
            else current += static_cast<char>(c);
        }
        if (!current.empty()) parts.push_back(current);
        if (parts.size() < 3 || parts[2].empty()) return;
        std::vector<std::string> layouts;
        std::stringstream list(parts[2]);
        std::string item;
        while (std::getline(list, item, ',')) layouts.push_back(item);
        if (layouts.empty()) return;

        XkbStateRec state;
        int group = 0;
        if (XkbGetState(d, XkbUseCoreKbd, &state) == Success) group = state.group;
        if (group < 0 || group >= static_cast<int>(layouts.size())) group = 0;
        activity.keyboardLayout = layouts[static_cast<size_t>(group)];
    }

    // ===== ONE WINDOW =====

    struct Atoms {
        Atom utf8, netWmName, wmClass, netWmDesktop, netWmPid, netWmState, stateHidden,
             stateSkipTaskbar, stateMaximizedVert, stateMaximizedHorz, netWmWindowType, typeNormal, typeDialog, typeUtility,
             clientListStacking, clientList, activeWindow, currentDesktop, numberOfDesktops;
        explicit Atoms(Display* d)
            : utf8(InternAtom(d, "UTF8_STRING")),
              netWmName(InternAtom(d, "_NET_WM_NAME")),
              wmClass(XA_WM_CLASS),
              netWmDesktop(InternAtom(d, "_NET_WM_DESKTOP")),
              netWmPid(InternAtom(d, "_NET_WM_PID")),
              netWmState(InternAtom(d, "_NET_WM_STATE")),
              stateHidden(InternAtom(d, "_NET_WM_STATE_HIDDEN")),
              stateSkipTaskbar(InternAtom(d, "_NET_WM_STATE_SKIP_TASKBAR")),
              stateMaximizedVert(InternAtom(d, "_NET_WM_STATE_MAXIMIZED_VERT")),
              stateMaximizedHorz(InternAtom(d, "_NET_WM_STATE_MAXIMIZED_HORZ")),
              netWmWindowType(InternAtom(d, "_NET_WM_WINDOW_TYPE")),
              typeNormal(InternAtom(d, "_NET_WM_WINDOW_TYPE_NORMAL")),
              typeDialog(InternAtom(d, "_NET_WM_WINDOW_TYPE_DIALOG")),
              typeUtility(InternAtom(d, "_NET_WM_WINDOW_TYPE_UTILITY")),
              clientListStacking(InternAtom(d, "_NET_CLIENT_LIST_STACKING")),
              clientList(InternAtom(d, "_NET_CLIENT_LIST")),
              activeWindow(InternAtom(d, "_NET_ACTIVE_WINDOW")),
              currentDesktop(InternAtom(d, "_NET_CURRENT_DESKTOP")),
              numberOfDesktops(InternAtom(d, "_NET_NUMBER_OF_DESKTOPS")) {}
    };

    DesktopWindowInfo DescribeWindow(Display* d, const Atoms& a, Window w, Window active) {
        DesktopWindowInfo info;
        info.id = static_cast<uint64_t>(w);
        info.title = GetUtf8String(d, w, a.netWmName, a.utf8);
        if (info.title.empty()) info.title = GetLatin1String(d, w, XA_WM_NAME);

        PropertyData cls;
        if (GetProperty(d, w, a.wmClass, XA_STRING, cls) && cls.format == 8) {
            // Two NUL-terminated strings: instance, then class.
            const std::string text(cls.bytes.begin(), cls.bytes.end());
            const size_t nul = text.find('\0');
            info.appName = text.substr(0, nul);
            if (nul != std::string::npos) {
                const std::string rest = text.substr(nul + 1);
                info.appClass = rest.substr(0, rest.find('\0'));
            }
        }

        const long desktop = GetLong(d, w, a.netWmDesktop, XA_CARDINAL, -2);
        if (desktop == -2) info.virtualDesktop = -1;
        else info.virtualDesktop = (desktop == 0xFFFFFFFFL || desktop == -1) ? -1 : static_cast<int>(desktop);
        info.processId = static_cast<int>(GetLong(d, w, a.netWmPid, XA_CARDINAL, 0));
        info.active = (w == active);

        bool vertical = false, horizontal = false;
        for (long state : GetLongs(d, w, a.netWmState, XA_ATOM)) {
            if (static_cast<Atom>(state) == a.stateHidden) info.minimized = true;
            if (static_cast<Atom>(state) == a.stateSkipTaskbar) info.skipTaskbar = true;
            if (static_cast<Atom>(state) == a.stateMaximizedVert) vertical = true;
            if (static_cast<Atom>(state) == a.stateMaximizedHorz) horizontal = true;
        }
        info.maximized = vertical && horizontal;
        // Docks, panels, the desktop, menus, tooltips: not taskbar material,
        // whether or not they set the state.
        const std::vector<long> types = GetLongs(d, w, a.netWmWindowType, XA_ATOM);
        if (!types.empty()) {
            const Atom type = static_cast<Atom>(types[0]);
            if (type != a.typeNormal && type != a.typeDialog && type != a.typeUtility) {
                info.skipTaskbar = true;
            }
        }
        return info;
    }

    // ===== THE MONITOR'S CONNECTION =====

    struct LinuxMonitorState {
        Display* display = nullptr;
        int wakePipe[2] = {-1, -1};
        Atom interesting[5] = {None, None, None, None, None};
    };

    // The pipe a Wake writes to and a Wait drains. Both ends do not block:
    // the drain reads until the pipe is empty, which on a blocking pipe
    // waits for a byte that never comes, and a full pipe already wakes.
    bool OpenWakePipe(int fds[2]) {
        if (::pipe(fds) != 0) return false;
        for (int i = 0; i < 2; ++i) {
            const int flags = ::fcntl(fds[i], F_GETFL);
            if (flags < 0 || ::fcntl(fds[i], F_SETFL, flags | O_NONBLOCK) != 0 ||
                ::fcntl(fds[i], F_SETFD, FD_CLOEXEC) != 0) {
                ::close(fds[0]);
                ::close(fds[1]);
                fds[0] = fds[1] = -1;
                return false;
            }
        }
        return true;
    }

} // namespace

// ===== BACKEND =====

std::string BackendName() { return "x11"; }

bool IsAvailable() {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    return QueryDisplay() != nullptr;
}

std::vector<DesktopWindowInfo> ListWindows() {
    std::vector<DesktopWindowInfo> windows;
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d) return windows;
    ScopedErrorHandler guard;
    const Atoms a(d);
    std::vector<long> ids = GetLongs(d, RootOf(d), a.clientListStacking, XA_WINDOW);
    if (ids.empty()) ids = GetLongs(d, RootOf(d), a.clientList, XA_WINDOW);
    const Window active = static_cast<Window>(GetLong(d, RootOf(d), a.activeWindow, XA_WINDOW, 0));
    windows.reserve(ids.size());
    for (long id : ids) {
        if (id == 0) continue;
        windows.push_back(DescribeWindow(d, a, static_cast<Window>(id), active));
    }
    return windows;
}

uint64_t GetActiveWindow() {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d) return 0;
    ScopedErrorHandler guard;
    return static_cast<uint64_t>(GetLong(d, RootOf(d), InternAtom(d, "_NET_ACTIVE_WINDOW"), XA_WINDOW, 0));
}

bool ActivateWindow(uint64_t id) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d || id == 0) return false;
    ScopedErrorHandler guard;
    const Window w = static_cast<Window>(id);
    // Follow the window to its desktop first, or the activation raises a
    // window the user cannot see.
    const long desktop = GetLong(d, w, InternAtom(d, "_NET_WM_DESKTOP"), XA_CARDINAL, -1);
    if (desktop >= 0 && desktop != 0xFFFFFFFFL) {
        const long current = GetLong(d, RootOf(d), InternAtom(d, "_NET_CURRENT_DESKTOP"), XA_CARDINAL, -1);
        if (current != desktop) SendRootMessage(d, RootOf(d), "_NET_CURRENT_DESKTOP", desktop, CurrentTime);
    }
    // Source indication 2 = a pager or taskbar, which the manager honours
    // without focus-stealing prevention.
    XMapRaised(d, w);
    return SendRootMessage(d, w, "_NET_ACTIVE_WINDOW", 2, CurrentTime, 0);
}

bool MinimizeWindow(uint64_t id) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d || id == 0) return false;
    ScopedErrorHandler guard;
    const Status ok = XIconifyWindow(d, static_cast<Window>(id), DefaultScreen(d));
    XFlush(d);
    return ok != 0;
}

bool CloseWindow(uint64_t id) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d || id == 0) return false;
    ScopedErrorHandler guard;
    return SendRootMessage(d, static_cast<Window>(id), "_NET_CLOSE_WINDOW", CurrentTime, 2);
}

bool GetWindowBounds(uint64_t id, int& x, int& y, int& width, int& height) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d || id == 0) return false;
    ScopedErrorHandler guard;
    const Window w = static_cast<Window>(id);
    XWindowAttributes attributes;
    if (!XGetWindowAttributes(d, w, &attributes)) return false;
    Window child = 0;
    int rootX = 0, rootY = 0;
    if (!XTranslateCoordinates(d, w, RootOf(d), 0, 0, &rootX, &rootY, &child)) return false;
    x = rootX;
    y = rootY;
    width = attributes.width;
    height = attributes.height;
    return true;
}

bool MoveWindowTo(uint64_t id, int x, int y) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d || id == 0) return false;
    ScopedErrorHandler guard;
    // _NET_MOVERESIZE_WINDOW through the manager, which places the frame:
    // NorthWest gravity (1), x and y given (bits 8 and 9), from a pager or
    // taskbar (source 2, bits 12-15).
    const long flags = 1L | (1L << 8) | (1L << 9) | (2L << 12);
    return SendRootMessage(d, static_cast<Window>(id), "_NET_MOVERESIZE_WINDOW", flags, x, y, 0, 0);
}

int GetVirtualDesktopCount() {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d) return 0;
    ScopedErrorHandler guard;
    return static_cast<int>(GetLong(d, RootOf(d), InternAtom(d, "_NET_NUMBER_OF_DESKTOPS"), XA_CARDINAL, 0));
}

int GetCurrentVirtualDesktop() {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d) return -1;
    ScopedErrorHandler guard;
    return static_cast<int>(GetLong(d, RootOf(d), InternAtom(d, "_NET_CURRENT_DESKTOP"), XA_CARDINAL, -1));
}

bool SetCurrentVirtualDesktop(int index) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d) return false;
    ScopedErrorHandler guard;
    return SendRootMessage(d, RootOf(d), "_NET_CURRENT_DESKTOP", index, CurrentTime);
}

bool SetVirtualDesktopCount(int count) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d) return false;
    ScopedErrorHandler guard;
    return SendRootMessage(d, RootOf(d), "_NET_NUMBER_OF_DESKTOPS", count);
}

bool MoveWindowToVirtualDesktop(uint64_t id, int index) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d || id == 0) return false;
    ScopedErrorHandler guard;
    const long desktop = index < 0 ? 0xFFFFFFFFL : index;
    return SendRootMessage(d, static_cast<Window>(id), "_NET_WM_DESKTOP", desktop, 2);
}

bool GetScreenSize(int& width, int& height) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d) return false;
    const int screen = DefaultScreen(d);
    width = DisplayWidth(d, screen);
    height = DisplayHeight(d, screen);
    return width > 0 && height > 0;
}

// Root-window pixels, the same as RandR's monitors.
bool GetPointerPosition(int& x, int& y) {
    return X11::QueryPointerPosition(x, y);
}

namespace {
    // The EDID the monitor on `output` sent, its base block; empty where the
    // driver hands none on (a virtual machine, Xwayland). Caller holds
    // g_queryMutex.
    std::vector<unsigned char> MonitorEdidOf(Display* d, RROutput output) {
        std::vector<unsigned char> edid;
        const Atom property = XInternAtom(d, RR_PROPERTY_RANDR_EDID, True);
        if (property == 0) return edid;   // nobody has made the name yet: no output has one
        Atom type = 0;
        int format = 0;
        unsigned long items = 0, after = 0;
        unsigned char* data = nullptr;
        // The base block holds the name and the size: 128 bytes, 32 of the
        // request's units.
        if (XRRGetOutputProperty(d, output, property, 0, 32, False, False, AnyPropertyType, &type, &format, &items,
                                 &after, &data) == Success &&
            data && format == 8) {
            edid.assign(data, data + items);
        }
        if (data) XFree(data);
        return edid;
    }
}

// RandR's monitors - what the window code reads for each monitor's DPI.
std::vector<DesktopScreenInfo> ListScreens() {
    std::vector<DesktopScreenInfo> screens;
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d) return screens;
    ScopedErrorHandler quiet;
    int count = 0;
    XRRMonitorInfo* monitors = XRRGetMonitors(d, DefaultRootWindow(d), True, &count);
    for (int i = 0; monitors && i < count; ++i) {
        DesktopScreenInfo screen;
        screen.x = monitors[i].x;
        screen.y = monitors[i].y;
        screen.width = monitors[i].width;
        screen.height = monitors[i].height;
        screen.primary = monitors[i].primary != 0;
        if (monitors[i].name != 0) {
            if (char* name = XGetAtomName(d, monitors[i].name)) {
                screen.name = name;   // "HDMI-1"
                XFree(name);
            }
        }
        screen.builtIn = IsBuiltInConnection(screen.name);
        // The server's own millimetres where no EDID says it: Xwayland's are
        // the compositor's, but a server without a monitor makes them up.
        constexpr double kInventedDpi = 96.0;
        SetMonitorSize(screen, monitors[i].mwidth, monitors[i].mheight, kInventedDpi);
        for (int output = 0; output < monitors[i].noutput && screen.model.empty(); ++output) {
            const std::vector<unsigned char> edid = MonitorEdidOf(d, monitors[i].outputs[output]);
            if (edid.empty()) continue;
            screen.model = MonitorModelFromEdid(edid.data(), edid.size());
            // An EDID that gives no size (a projector's) is an answer too.
            int widthMillimetres = 0, heightMillimetres = 0;
            MonitorSizeFromEdid(edid.data(), edid.size(), widthMillimetres, heightMillimetres);
            SetMonitorSize(screen, widthMillimetres, heightMillimetres);
        }
        if (screen.width > 0 && screen.height > 0) screens.push_back(screen);
    }
    if (monitors) XRRFreeMonitors(monitors);
    // A server that lists a monitor spanning others beside them - Xvfb's
    // automatic whole-screen monitor next to ones set with xrandr
    // --setmonitor - is telling two stories; the monitors are the ones that
    // contain no other.
    std::vector<DesktopScreenInfo> distinct;
    for (const DesktopScreenInfo& screen : screens) {
        bool containsAnother = false;
        for (const DesktopScreenInfo& other : screens) {
            if (other == screen) continue;
            if (other.x >= screen.x && other.y >= screen.y && other.x + other.width <= screen.x + screen.width &&
                other.y + other.height <= screen.y + screen.height)
                containsAnother = true;
        }
        if (!containsAnother) distinct.push_back(screen);
    }
    return distinct;
}

// A minimized window is the window manager's to show or not.
bool KeepMinimizedWindowsHidden() { return false; }

bool ReserveScreenEdges(uint64_t id, int left, int right, int top, int bottom) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d || id == 0) return false;
    ScopedErrorHandler guard;
    const int screen = DefaultScreen(d);
    const long width = DisplayWidth(d, screen);
    const long height = DisplayHeight(d, screen);
    const Window w = static_cast<Window>(id);
    // A strut is measured from the root window's edge, whatever monitor the
    // window is on: a desktop that covers one monitor of several reserves
    // an edge only where its monitor lies on that edge of the root - a strip
    // from the root's edge across another monitor would push that monitor's
    // windows aside - and its strips run the window's own extent, not the
    // whole root, so a bar on the primary monitor claims nothing on the
    // monitor beside it.
    long wx = 0, wy = 0, ww = width, wh = height;
    {
        Window root = 0, child = 0;
        int x = 0, y = 0;
        unsigned int uw = 0, uh = 0, border = 0, depth = 0;
        if (XGetGeometry(d, w, &root, &x, &y, &uw, &uh, &border, &depth) && uw > 0 && uh > 0) {
            int rx = 0, ry = 0;
            if (XTranslateCoordinates(d, w, root, 0, 0, &rx, &ry, &child)) {
                wx = rx;
                wy = ry;
            }
            ww = uw;
            wh = uh;
        }
    }
    if (wx > 0) left = 0;
    if (wy > 0) top = 0;
    if (wx + ww < width) right = 0;
    if (wy + wh < height) bottom = 0;
    // _NET_WM_STRUT_PARTIAL: left, right, top, bottom, then the start and end
    // coordinate of each strip along its edge. A strip that reserves nothing
    // has 0..0. _NET_WM_STRUT (the four widths alone) is set as well, for a
    // manager that reads only the older property.
    long partial[12] = {
        left, right, top, bottom,
        left > 0 ? wy : 0,   left > 0 ? wy + wh - 1 : 0,
        right > 0 ? wy : 0,  right > 0 ? wy + wh - 1 : 0,
        top > 0 ? wx : 0,    top > 0 ? wx + ww - 1 : 0,
        bottom > 0 ? wx : 0, bottom > 0 ? wx + ww - 1 : 0,
    };
    XChangeProperty(d, w, InternAtom(d, "_NET_WM_STRUT_PARTIAL"), XA_CARDINAL, 32, PropModeReplace,
                    reinterpret_cast<unsigned char*>(partial), 12);
    XChangeProperty(d, w, InternAtom(d, "_NET_WM_STRUT"), XA_CARDINAL, 32, PropModeReplace,
                    reinterpret_cast<unsigned char*>(partial), 4);
    XFlush(d);
    return true;
}

// The server answers XFixes requests on the query connection, asked once a
// connection. Caller holds g_queryMutex.
bool PointerImageAvailableLocked(Display* d) {
#ifdef ULTRACANVAS_HAS_XFIXES
    static Display* asked = nullptr;
    static bool available = false;
    if (d && asked != d) {
        int event = 0, errorBase = 0, major = 4, minor = 0;
        available = XFixesQueryExtension(d, &event, &errorBase) && XFixesQueryVersion(d, &major, &minor);
        asked = d;
    }
    return d && available;
#else
    (void)d;
    return false;
#endif
}

// The mouse pointer over a captured picture: its picture as the server draws
// it, at its place. Caller holds g_queryMutex.
void DrawPointerLocked(Display* d, DesktopScreenImage& image) {
#ifdef ULTRACANVAS_HAS_XFIXES
    if (!PointerImageAvailableLocked(d)) return;
    XFixesCursorImage* cursor = XFixesGetCursorImage(d);
    if (!cursor) return;
    // One pixel in an unsigned long each, 64 bits wide on a 64-bit build
    const size_t count = static_cast<size_t>(cursor->width) * cursor->height;
    std::vector<uint32_t> pixels(count);
    for (size_t i = 0; i < count; ++i) pixels[i] = static_cast<uint32_t>(cursor->pixels[i]);
    DrawPointerImage(image, cursor->x - cursor->xhot, cursor->y - cursor->yhot, cursor->width, cursor->height,
                     pixels.data(), cursor->width);
    XFree(cursor);
#else
    (void)d;
    (void)image;
#endif
}

// XGetImage on the root window into a BGRx buffer: the layout cairo's RGB24
// surfaces use, and the one the QR scanner reads as BGRA32, so the same rows
// serve the PNG writer and an in-memory consumer alike. Caller holds
// g_queryMutex.
// `area` nullptr: the whole root window; else that rectangle of it, clipped
// to the root (false when nothing of it lies on the screen).
bool CaptureScreenLocked(DesktopScreenImage& out, std::string& error, const int* area = nullptr) {
    out = DesktopScreenImage();
    Display* d = QueryDisplay();
    if (!d) {
        error = "No X display: the screen cannot be captured.";
        return false;
    }
    ScopedErrorHandler guard;
    const int screen = DefaultScreen(d);
    const int screenWidth = DisplayWidth(d, screen);
    const int screenHeight = DisplayHeight(d, screen);
    if (screenWidth <= 0 || screenHeight <= 0) {
        error = "The X server reports an empty screen.";
        return false;
    }
    int originX = 0, originY = 0, width = screenWidth, height = screenHeight;
    if (area) {
        const int left = std::max(0, area[0]);
        const int top = std::max(0, area[1]);
        const int right = std::min(screenWidth, area[0] + area[2]);
        const int bottom = std::min(screenHeight, area[1] + area[3]);
        if (right <= left || bottom <= top) {
            error = "The area to capture lies off the screen.";
            return false;
        }
        originX = left;
        originY = top;
        width = right - left;
        height = bottom - top;
    }
    XImage* image = XGetImage(d, RootOf(d), originX, originY, static_cast<unsigned>(width),
                              static_cast<unsigned>(height), AllPlanes, ZPixmap);
    if (!image) {
        error = "The X server refused to hand over the screen contents.";
        return false;
    }

    const int stride = width * 4;
    try {
        out.pixels.resize(static_cast<size_t>(height) * static_cast<size_t>(stride));
    } catch (const std::bad_alloc&) {
        XDestroyImage(image);
        out = DesktopScreenImage();
        error = "Not enough memory for a " + std::to_string(width) + "x" + std::to_string(height) + " image.";
        return false;
    }
    unsigned char* dst = out.pixels.data();
    const bool nativeLayout = image->bits_per_pixel == 32 && image->red_mask == 0xFF0000 &&
                              image->green_mask == 0x00FF00 && image->blue_mask == 0x0000FF &&
                              image->byte_order == LSBFirst;
    for (int y = 0; y < height; ++y) {
        uint32_t* row = reinterpret_cast<uint32_t*>(dst + static_cast<size_t>(y) * stride);
        if (nativeLayout) {
            std::memcpy(row, image->data + static_cast<size_t>(y) * image->bytes_per_line,
                        static_cast<size_t>(width) * 4);
        } else {
            for (int x = 0; x < width; ++x) {
                const unsigned long pixel = XGetPixel(image, x, y);
                const auto channel = [pixel](unsigned long mask) -> uint32_t {
                    if (mask == 0) return 0;
                    int shift = 0;
                    unsigned long m = mask;
                    while (!(m & 1)) { m >>= 1; ++shift; }
                    uint32_t value = static_cast<uint32_t>((pixel & mask) >> shift);
                    // Scale a narrow channel (5/6 bits) up to 8.
                    int bits = 0;
                    while (m) { m >>= 1; ++bits; }
                    if (bits < 8 && bits > 0) value = (value * 255) / ((1u << bits) - 1);
                    return value & 0xFF;
                };
                row[x] = (channel(image->red_mask) << 16) | (channel(image->green_mask) << 8) |
                         channel(image->blue_mask);
            }
        }
    }
    XDestroyImage(image);
    out.x = originX;
    out.y = originY;
    out.width = width;
    out.height = height;
    out.stride = stride;
    return true;
}

bool CaptureScreenImage(DesktopScreenImage& out, std::string& error) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    return CaptureScreenLocked(out, error);
}

bool CaptureScreenArea(int x, int y, int width, int height, DesktopScreenImage& out, std::string& error,
                       bool withPointer) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    const int area[4] = {x, y, width, height};
    if (!CaptureScreenLocked(out, error, area)) return false;
    if (withPointer) {
        ScopedErrorHandler guard;
        DrawPointerLocked(QueryDisplay(), out);
    }
    return true;
}

bool CanCapturePointer() {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    ScopedErrorHandler guard;
    return PointerImageAvailableLocked(QueryDisplay());
}

// No compositor thumbnails here: the caller captures the window instead.
uint64_t ShowWindowThumbnail(uint64_t, uint64_t, int, int, int, int) { return 0; }
void HideWindowThumbnail(uint64_t) {}

bool CaptureWindowImage(uint64_t id, DesktopScreenImage& out, std::string& error) {
    // X11 keeps no picture of a covered window without a compositor, so the
    // window's rectangle of the screen it is: what lies on top shows too.
    // GetWindowBounds' rectangle is the client area, without the frame.
    {
        std::lock_guard<std::mutex> lock(g_queryMutex);
        Display* d = QueryDisplay();
        if (!d || id == 0) {
            error = "No window to capture.";
            return false;
        }
        ScopedErrorHandler guard;
        XWindowAttributes attributes;
        if (!XGetWindowAttributes(d, static_cast<Window>(id), &attributes)) {
            error = "The window is gone.";
            return false;
        }
        if (attributes.map_state != IsViewable) {
            error = "The window is minimized or hidden.";
            return false;
        }
    }
    int x = 0, y = 0, width = 0, height = 0;
    if (!GetWindowBounds(id, x, y, width, height) || width <= 0 || height <= 0) {
        error = "The window is gone.";
        return false;
    }
    return CaptureScreenArea(x, y, width, height, out, error, false);
}

bool CaptureScreen(const std::string& pngPath, std::string& error) {
    std::lock_guard<std::mutex> lock(g_queryMutex);
    DesktopScreenImage shot;
    if (!CaptureScreenLocked(shot, error)) return false;

    // The buffer is already in cairo's RGB24 layout, so the surface can sit
    // on it directly; nothing is copied.
    cairo_surface_t* surface = cairo_image_surface_create_for_data(
        shot.pixels.data(), CAIRO_FORMAT_RGB24, shot.width, shot.height, shot.stride);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        error = std::string("Could not wrap the screen image: ") +
                cairo_status_to_string(cairo_surface_status(surface));
        cairo_surface_destroy(surface);
        return false;
    }
    const cairo_status_t status = cairo_surface_write_to_png(surface, pngPath.c_str());
    cairo_surface_destroy(surface);
    if (status != CAIRO_STATUS_SUCCESS) {
        error = std::string("Could not write \"") + pngPath + "\": " + cairo_status_to_string(status);
        return false;
    }
    return true;
}

// Desktop entries are this platform's application list; the core reads them.
bool ListNativeApplications(int, std::vector<UCDesktopEntry>&) { return false; }
// No entry here has a shortcut; opened like any file should one ever come.
bool LaunchShortcut(const std::string& shortcutPath, std::string& error) {
    return FileAssociations::OpenWithDefaultApplication({shortcutPath}, error);
}
bool LaunchPackagedApplication(const std::string&, std::string& error) {
    error = "Microsoft Store applications run on Windows only.";
    return false;
}

// The session decides which desktop runs - on ULTRA OS, UltraDesktop's own
// session file - so there is nothing for a program to switch.
bool CanReplaceSystemDesktop(DesktopReplacement) { return false; }
DesktopReplacement GetSystemDesktopReplacement() { return DesktopReplacement::Off; }
bool ReplaceSystemDesktop(const std::string&, const std::vector<std::string>&, DesktopReplacement,
                          std::string& error) {
    error = "On this system the session starts the desktop; choose UltraDesktop's session at sign-in.";
    return false;
}
bool RestoreSystemDesktop(std::string&) { return true; }   // nothing was ever replaced
bool IsSystemDesktopRunning() { return true; }              // whatever the session started is the system's
std::string SystemDesktopSwitchUnavailableReason(DesktopReplacement) { return {}; }   // there is no switch

// The end of the session and the lock go through logind
// (UltraCanvasLinuxDesktopShellSession.cpp); the loudspeaker through the
// sound server (UltraCanvasLinuxDesktopShellAudio.cpp).

void ReadDeviceActivity(DesktopDeviceActivity& activity) {
    ProbeAudio(activity);
    ProbeCamera(activity);
    ProbeBattery(activity);
    std::lock_guard<std::mutex> lock(g_queryMutex);
    ProbeKeyboardLayout(activity);
}

// ===== THE MONITOR =====

struct MonitorState : LinuxMonitorState {};

MonitorState* MonitorOpen() {
    Display* d = XOpenDisplay(nullptr);
    if (!d) return nullptr;
    auto* state = new MonitorState();
    state->display = d;
    if (!OpenWakePipe(state->wakePipe)) {
        XCloseDisplay(d);
        delete state;
        return nullptr;
    }
    state->interesting[0] = InternAtom(d, "_NET_CLIENT_LIST_STACKING");
    state->interesting[1] = InternAtom(d, "_NET_CLIENT_LIST");
    state->interesting[2] = InternAtom(d, "_NET_ACTIVE_WINDOW");
    state->interesting[3] = InternAtom(d, "_NET_CURRENT_DESKTOP");
    state->interesting[4] = InternAtom(d, "_NET_NUMBER_OF_DESKTOPS");
    XSelectInput(d, RootOf(d), PropertyChangeMask);
    XFlush(d);
    return state;
}

bool MonitorWait(MonitorState* state) {
    if (!state || !state->display) return false;
    Display* d = state->display;
    for (;;) {
        // Drain what is already queued before sleeping on the socket.
        bool changed = false;
        while (XPending(d) > 0) {
            XEvent event;
            XNextEvent(d, &event);
            if (event.type != PropertyNotify) continue;
            for (Atom atom : state->interesting) {
                if (event.xproperty.atom == atom) { changed = true; break; }
            }
        }
        if (changed) return true;

        pollfd fds[2];
        fds[0].fd = ConnectionNumber(d);
        fds[0].events = POLLIN;
        fds[0].revents = 0;
        fds[1].fd = state->wakePipe[0];
        fds[1].events = POLLIN;
        fds[1].revents = 0;
        const int n = ::poll(fds, 2, -1);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (fds[1].revents & POLLIN) {
            char byte;
            while (::read(state->wakePipe[0], &byte, 1) > 0) {}
            return false;
        }
        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) return false;
        // POLLIN on the connection: loop to drain the events that arrived.
    }
}

void MonitorWake(MonitorState* state) {
    if (!state || state->wakePipe[1] < 0) return;
    const char byte = 1;
    if (::write(state->wakePipe[1], &byte, 1) < 0) {
        // Nothing to do: the reader is gone, or the pipe is full of wakes.
    }
}

void MonitorClose(MonitorState* state) {
    if (!state) return;
    if (state->display) XCloseDisplay(state->display);
    if (state->wakePipe[0] >= 0) ::close(state->wakePipe[0]);
    if (state->wakePipe[1] >= 0) ::close(state->wakePipe[1]);
    delete state;
}

// ===== A SHORTCUT FOR THE WHOLE DESKTOP =====

namespace {
    // A grab another client already holds fails with BadAccess, reported
    // through the error handler after the request reached the server.
    std::atomic<int> g_grabError{0};
    int NoteGrabError(Display*, XErrorEvent* error) {
        g_grabError.store(error ? error->error_code : 1);
        return 0;
    }
} // namespace

struct ShortcutState {
    Display* display = nullptr;
    int wakePipe[2] = {-1, -1};
    KeyCode keycode = 0;
    unsigned int modifiers = 0;
    bool down = false;   // the combination was pressed and its key is not let go yet
    // "Super" alone: a tap of either Super key - down and up with no other
    // key or button between - seen through XInput2's raw events, which every client
    // may watch without taking the key from anyone. A grab of the bare key
    // would hold the keyboard while it is down and so swallow every Super+X
    // combination the window manager and the other programs own.
    bool tap = false;
    int xiOpcode = 0;
    KeyCode superKeys[2] = {0, 0};
    bool other = false;  // another key or button went down while Super was held
    // The server sends a held key's repeats as presses alone. Without it
    // each repeat is a release and a press, and ShortcutWait drops the
    // release, or a held shortcut would count once per repeat.
    bool detectableAutoRepeat = false;
};

// The Super key alone, watched rather than grabbed (see ShortcutState::tap).
static ShortcutState* OpenSuperTap(const std::string& accelerator, std::string& error) {
    Display* d = XOpenDisplay(nullptr);
    if (!d) {
        error = "No X display for " + accelerator + ".";
        return nullptr;
    }
    int opcode = 0, firstEvent = 0, firstError = 0;
    // 2.2 rather than 2.0, and not for its touches: a client of 2.0 gets no
    // raw events while another client has the keyboard grabbed. A window
    // manager that opens its own overview on Super holds that key, so such a
    // client saw nothing of the tap - and of Super+Space, whose Space the
    // window manager lets go, it saw a Super key and no other: a tap.
    int major = 2, minor = 2;
    if (!XQueryExtension(d, "XInputExtension", &opcode, &firstEvent, &firstError) ||
        XIQueryVersion(d, &major, &minor) != Success) {
        XCloseDisplay(d);
        error = "This X server has no XInput 2, so a tap of the Super key cannot be watched.";
        return nullptr;
    }
    const KeyCode left = XKeysymToKeycode(d, XK_Super_L);
    const KeyCode right = XKeysymToKeycode(d, XK_Super_R);
    if (left == 0 && right == 0) {
        XCloseDisplay(d);
        error = "This keyboard has no Super key.";
        return nullptr;
    }
    unsigned char maskBits[XIMaskLen(XI_LASTEVENT)] = {};
    XIEventMask mask;
    mask.deviceid = XIAllMasterDevices;
    mask.mask_len = sizeof maskBits;
    mask.mask = maskBits;
    XISetMask(maskBits, XI_RawKeyPress);
    XISetMask(maskBits, XI_RawKeyRelease);
    XISetMask(maskBits, XI_RawButtonPress);   // Super+click, Super+wheel: no tap
    XISelectEvents(d, DefaultRootWindow(d), &mask, 1);
    XFlush(d);

    auto* state = new ShortcutState();
    state->display = d;
    state->tap = true;
    state->xiOpcode = opcode;
    state->superKeys[0] = left;
    state->superKeys[1] = right;
    if (!OpenWakePipe(state->wakePipe)) {
        XCloseDisplay(d);
        delete state;
        error = "No pipe for the shortcut's thread.";
        return nullptr;
    }
    return state;
}

// `exclusive` asks nothing more: the passive grab already keeps the key from
// every other client.
ShortcutState* ShortcutOpen(const std::string& accelerator, std::string& error, bool /*exclusive*/) {
    // "Super+V" -> Mod4Mask and the keysym "v".
    unsigned int modifiers = 0;
    std::string key;
    size_t start = 0;
    while (start <= accelerator.size()) {
        size_t plus = accelerator.find('+', start);
        if (plus == start && plus + 1 == accelerator.size()) plus = std::string::npos;   // "Ctrl++"
        std::string part = accelerator.substr(start, plus == std::string::npos ? std::string::npos : plus - start);
        std::string lower = part;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lower == "super" || lower == "win" || lower == "meta") modifiers |= Mod4Mask;
        else if (lower == "ctrl" || lower == "control") modifiers |= ControlMask;
        else if (lower == "alt") modifiers |= Mod1Mask;
        else if (lower == "shift") modifiers |= ShiftMask;
        else key = part;
        if (plus == std::string::npos) break;
        start = plus + 1;
    }
    const bool tap = key.empty() && modifiers == Mod4Mask;
    if (key.empty() && !tap) {
        error = "\"" + accelerator + "\" names no key.";
        return nullptr;
    }
    if (tap) return OpenSuperTap(accelerator, error);
    const KeySym keysym = XStringToKeysym(KeysymNameFor(key).c_str());
    if (keysym == NoSymbol) {
        error = "\"" + key + "\" is not a key name.";
        return nullptr;
    }

    Display* d = XOpenDisplay(nullptr);
    if (!d) {
        error = "No X display for " + accelerator + ".";
        return nullptr;
    }
    const KeyCode keycode = XKeysymToKeycode(d, keysym);
    if (keycode == 0) {
        XCloseDisplay(d);
        error = "This keyboard has no \"" + key + "\" key.";
        return nullptr;
    }

    // The same combination with Caps Lock and Num Lock on, or it works only
    // while both are off.
    const unsigned int locks[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
    g_grabError.store(0);
    XErrorHandler previous = XSetErrorHandler(NoteGrabError);
    for (unsigned int lock : locks) {
        XGrabKey(d, keycode, modifiers | lock, DefaultRootWindow(d), True, GrabModeAsync, GrabModeAsync);
    }
    XSync(d, False);
    XSetErrorHandler(previous);
    if (g_grabError.load() != 0) {
        XCloseDisplay(d);
        error = accelerator + " is taken by another program.";
        return nullptr;
    }
    XSelectInput(d, DefaultRootWindow(d), KeyPressMask | KeyReleaseMask);
    // A key held down repeats as presses alone, not press-release pairs, so a
    // held combination is one press and one release.
    Bool autoRepeatSupported = False;
    XkbSetDetectableAutoRepeat(d, True, &autoRepeatSupported);

    auto* state = new ShortcutState();
    state->display = d;
    state->detectableAutoRepeat = autoRepeatSupported == True;
    state->keycode = keycode;
    state->modifiers = modifiers;
    if (!OpenWakePipe(state->wakePipe)) {
        XCloseDisplay(d);
        delete state;
        error = "No pipe for the shortcut's thread.";
        return nullptr;
    }
    return state;
}

// The first half of an auto-repeat on a server without detectable
// auto-repeat: the next queued event presses the same key at the same time.
static bool IsRepeatRelease(ShortcutState* state, const XEvent& release) {
    if (state->detectableAutoRepeat) return false;
    Display* d = state->display;
    if (XEventsQueued(d, QueuedAfterReading) == 0) return false;
    XEvent next;
    XPeekEvent(d, &next);
    return next.type == KeyPress && next.xkey.keycode == release.xkey.keycode &&
           next.xkey.time == release.xkey.time;
}

// The shortcut counts when its key is let go, not when it goes down. While
// the key is down the passive grab holds the keyboard, and a window the
// shortcut opens and focuses in that time is handed focus events by the grab
// and its end (NotifyWhileGrabbed, NotifyUngrab) that the window manager may
// follow by giving the focus back: the clipboard panel opened on Super+V shut
// again at once, one press in two.
bool ShortcutWait(ShortcutState* state) {
    if (!state || !state->display) return false;
    Display* d = state->display;
    for (;;) {
        bool released = false;
        while (XPending(d) > 0) {
            XEvent event;
            XNextEvent(d, &event);
            if (state->tap) {
                // Raw events carry the keycode in `detail`, whichever window
                // has the focus and whatever grabs are in place.
                if (event.type != GenericEvent || event.xcookie.extension != state->xiOpcode) continue;
                if (!XGetEventData(d, &event.xcookie)) continue;
                const auto* raw = static_cast<const XIRawEvent*>(event.xcookie.data);
                const KeyCode code = static_cast<KeyCode>(raw->detail);
                const bool super = code != 0 && (code == state->superKeys[0] || code == state->superKeys[1]);
                if (event.xcookie.evtype == XI_RawButtonPress) {
                    state->other = true;   // `detail` is a button here, no keycode
                } else if (event.xcookie.evtype == XI_RawKeyPress) {
                    if (super) {
                        if (!state->down) {   // not the auto-repeat of the held key
                            state->down = true;
                            state->other = false;
                        }
                    } else if (state->down) {
                        state->other = true;
                    }
                } else if (event.xcookie.evtype == XI_RawKeyRelease && super) {
                    if (state->down && !state->other) released = true;
                    state->down = false;
                }
                XFreeEventData(d, &event.xcookie);
                continue;
            }
            if (event.xkey.keycode != state->keycode) continue;
            if (event.type == KeyPress) state->down = true;
            else if (event.type == KeyRelease && state->down && !IsRepeatRelease(state, event)) {
                state->down = false;
                released = true;
            }
        }
        if (released) return true;

        pollfd fds[2];
        fds[0].fd = ConnectionNumber(d);
        fds[0].events = POLLIN;
        fds[0].revents = 0;
        fds[1].fd = state->wakePipe[0];
        fds[1].events = POLLIN;
        fds[1].revents = 0;
        const int n = ::poll(fds, 2, -1);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (fds[1].revents & POLLIN) {
            char byte;
            while (::read(state->wakePipe[0], &byte, 1) > 0) {}
            return false;
        }
        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) return false;
    }
}

void ShortcutWake(ShortcutState* state) {
    if (!state || state->wakePipe[1] < 0) return;
    const char byte = 1;
    if (::write(state->wakePipe[1], &byte, 1) < 0) {
        // The reader is gone, or the pipe is full of wakes.
    }
}

void ShortcutClose(ShortcutState* state) {
    if (!state) return;
    if (state->display) {
        if (!state->tap) {
            const unsigned int locks[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
            for (unsigned int lock : locks) {
                XUngrabKey(state->display, state->keycode, state->modifiers | lock, DefaultRootWindow(state->display));
            }
        }
        // A tap's raw-event selection goes with the connection.
        XCloseDisplay(state->display);
    }
    if (state->wakePipe[0] >= 0) ::close(state->wakePipe[0]);
    if (state->wakePipe[1] >= 0) ::close(state->wakePipe[1]);
    delete state;
}

// ===== THE NOTIFICATION AREA =====
// Hosted in UltraCanvasLinuxTrayHost.cpp: a StatusNotifierWatcher and host
// on the session bus. What it borrows from this file is the pointer's
// position, for the clicks it hands to the programs.

namespace X11 {

bool QueryPointerPosition(int& x, int& y) {
    x = 0;
    y = 0;
    std::lock_guard<std::mutex> lock(g_queryMutex);
    Display* d = QueryDisplay();
    if (!d) return false;
    ScopedErrorHandler guard;
    Window root = 0, child = 0;
    int rootX = 0, rootY = 0, winX = 0, winY = 0;
    unsigned int mask = 0;
    if (!XQueryPointer(d, RootOf(d), &root, &child, &rootX, &rootY, &winX, &winY, &mask)) return false;
    x = rootX;
    y = rootY;
    return true;
}

} // namespace X11

} // namespace DesktopShellBackend
} // namespace UltraCanvas
