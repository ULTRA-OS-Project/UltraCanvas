// Tests/WindowPositionX11Test.cpp
// Where an X11 window says it is, and what it says when it moves.
//
// Windows and macOS answer GetWindowPosition with the corner of the window's
// outer frame, tell onWindowMove a move, and bring GetConfig()'s x and y
// along. X11 did none of it: GetWindowPosition was the content's corner
// (inside the window manager's frame), so a position read and set again -
// a settings window built again "where it was", a saved position restored -
// put the window lower by its title bar each time; a move reached nobody,
// because X11 reports it with the event of a resize; and GetConfig() kept the
// place the window was made at.
//
// The test opens a window, reads the frame the window manager gave it
// (_NET_FRAME_EXTENTS; none on a display without a manager, where the frame's
// corner is the content's) and checks: the position is the frame's corner and
// GetContentScreenOrigin the content's; a position set comes back the same
// and setting it again moves nothing; a move by the program and one from
// outside both reach onWindowMove with that position and GetConfig() holds
// it; a resize alone is no move.
//
// Then, with Xvfb's screen split into a monitor of 192 DPI and one of 96: a
// window placed on either before it is shown, and a desktop window over
// either, have their size in the pixels of that monitor. They had it in those
// of the monitor the window was made on.
//
// X11 only; runs headless under Xvfb, with or without a window manager.
// Skips - rather than fails - without a display.
// Version: 1.1.0 - two monitors of different scales
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "DisplayRequired.h"

#include <chrono>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>

#if defined(__linux__) && !defined(__ANDROID__) && !defined(ULTRACANVAS_DISPLAY_WAYLAND)
#define POSITION_TEST_X11 1
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>
#endif

using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

#ifdef POSITION_TEST_X11
namespace {

// Marked running as Run() would mark it: ProcessEvents() discards the queue
// of an application that is not, and the X server's events are queued.
class TestApplication : public UltraCanvasApplication {
public:
    void MarkRunning() { running = true; }
};

// The application's loop for up to `milliseconds`, or until `done` says so:
// a window manager answers a request in its own time. One turn of the loop
// waits for an event or a timer, so main() keeps a short timer running.
void Pump(UltraCanvasApplication& app, int milliseconds, const std::function<bool()>& done = {}) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (std::chrono::steady_clock::now() < end) {
        XSync(app.GetDisplay(), False);
        app.RunOnce();
        if (done && done()) return;
    }
}

// The left and top of the frame the window manager put round `window`; zero
// without one.
Point2Di FrameInsets(Display* display, Window window) {
    Point2Di insets(0, 0);
    const Atom extents = XInternAtom(display, "_NET_FRAME_EXTENTS", False);
    Atom type = None;
    int format = 0;
    unsigned long items = 0, remaining = 0;
    unsigned char* data = nullptr;
    if (XGetWindowProperty(display, window, extents, 0, 4, False, XA_CARDINAL, &type, &format, &items, &remaining,
                           &data) == Success && data) {
        if (type == XA_CARDINAL && format == 32 && items >= 4) {
            const long* values = reinterpret_cast<const long*>(data);
            insets = Point2Di(static_cast<int>(values[0]), static_cast<int>(values[2]));
        }
        XFree(data);
    }
    return insets;
}

// Where the X server has the window's own top left corner on the screen.
Point2Di ContentOnScreen(Display* display, Window window) {
    Point2Di at(0, 0);
    Window child = 0;
    XTranslateCoordinates(display, window, DefaultRootWindow(display), 0, 0, &at.x, &at.y, &child);
    return at;
}

Point2Di Position(UltraCanvasWindowBase& window) {
    Point2Di at(0, 0);
    window.GetWindowPosition(at.x, at.y);
    return at;
}

Point2Di ContentOrigin(UltraCanvasWindowBase& window) {
    Point2Di at(0, 0);
    window.GetContentScreenOrigin(at.x, at.y);
    return at;
}

// The size the X server has for the window, in its pixels.
Size2Di SizeOnScreen(Display* display, UltraCanvasWindowBase& window) {
    XWindowAttributes attributes{};
    XGetWindowAttributes(display, static_cast<Window>(window.GetNativeHandle()), &attributes);
    return Size2Di(attributes.width, attributes.height);
}

// Xvfb's one screen as two monitors side by side, the left one of 192 DPI and
// the right one of 96, until it goes. Not on any other server: a person's
// monitors stay as they are.
class TwoMonitors {
public:
    explicit TwoMonitors(Display* display) : display_(display) {
        int event = 0, error = 0, major = 0, minor = 0;
        if (!XRRQueryExtension(display, &event, &error) || !XRRQueryVersion(display, &major, &minor) ||
            major * 100 + minor < 105) {
            return;
        }
        const Window root = DefaultRootWindow(display);
        XRRScreenResources* resources = XRRGetScreenResources(display, root);
        if (!resources) return;
        if (resources->noutput == 1) {
            RROutput output = resources->outputs[0];
            XRROutputInfo* info = XRRGetOutputInfo(display, resources, output);
            if (info && std::string(info->name) == "screen") {   // Xvfb's
                half_ = DisplayWidth(display, DefaultScreen(display)) / 2;
                Set("UC-LEFT", 0, 192, nullptr);
                Set("UC-RIGHT", half_, 96, &output);
            }
            if (info) XRRFreeOutputInfo(info);
        }
        XRRFreeScreenResources(resources);
        XSync(display, False);
    }
    ~TwoMonitors() {
        if (half_ == 0) return;
        XRRDeleteMonitor(display_, DefaultRootWindow(display_), XInternAtom(display_, "UC-LEFT", False));
        XRRDeleteMonitor(display_, DefaultRootWindow(display_), XInternAtom(display_, "UC-RIGHT", False));
        XSync(display_, False);
    }
    TwoMonitors(const TwoMonitors&) = delete;
    TwoMonitors& operator=(const TwoMonitors&) = delete;
    // The width of each; 0 when there are none.
    int Half() const { return half_; }

private:
    void Set(const char* name, int x, int dpi, RROutput* output) {
        XRRMonitorInfo monitor{};
        monitor.name = XInternAtom(display_, name, False);
        monitor.x = x;
        monitor.width = half_;
        monitor.height = DisplayHeight(display_, DefaultScreen(display_));
        monitor.mwidth = static_cast<int>(half_ * 25.4 / dpi);
        monitor.mheight = static_cast<int>(monitor.height * 25.4 / dpi);
        monitor.noutput = output ? 1 : 0;
        monitor.outputs = output;
        XRRSetMonitor(display_, DefaultRootWindow(display_), &monitor);
    }

    Display* display_;
    int half_ = 0;
};

std::ostream& operator<<(std::ostream& out, const Size2Di& size) {
    return out << size.width << "x" << size.height;
}

std::ostream& operator<<(std::ostream& out, const Point2Di& point) {
    return out << point.x << "," << point.y;
}

} // namespace
#endif

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Window Position (X11) Suite"          << std::endl;
    std::cerr << "========================================" << std::endl;

#ifndef POSITION_TEST_X11
    SKIP_ALL("the checks read the X server's own account of the window");
#else
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("WindowPositionX11Test")) SKIP_ALL("application would not initialise");
    app.MarkRunning();
    Display* display = app.GetDisplay();
    // What ends each wait of the loop when no event comes (see Pump)
    app.StartTimer(10, true, [](TimerId) {});

    WindowConfig config;
    config.title = "WindowPositionX11Test";
    config.x = 200;
    config.y = 150;
    config.width = 320;
    config.height = 200;
    auto window = CreateWindow(config);
    if (!window || !window->IsCreated()) SKIP_ALL("window could not be created");

    int moves = 0;
    Point2Di told(-1, -1);
    window->onWindowMove = [&](int x, int y) {
        ++moves;
        told = Point2Di(x, y);
    };
    window->Show();
    // A window manager frames the window after it is mapped
    Pump(app, 800);
    const auto xWindow = static_cast<Window>(window->GetNativeHandle());
    const Point2Di insets = FrameInsets(display, xWindow);
    std::cerr << "  the frame: " << insets << " left and above the content; the window at " << Position(*window)
              << ", its content at " << ContentOrigin(*window) << std::endl;

    std::cerr << "\n--- Where the window is ---" << std::endl;
    TEST("GetContentScreenOrigin is where the X server has the window's own corner",
         ContentOrigin(*window) == ContentOnScreen(display, xWindow));
    TEST("GetWindowPosition is the corner of the frame round it",
         Position(*window) == Point2Di(ContentOnScreen(display, xWindow).x - insets.x,
                                       ContentOnScreen(display, xWindow).y - insets.y));
    TEST("the window is where its config put it", Position(*window) == Point2Di(200, 150));
    TEST("GetConfig() holds that position",
         window->GetConfig().x == Position(*window).x && window->GetConfig().y == Position(*window).y);

    std::cerr << "\n--- A move by the program ---" << std::endl;
    moves = 0;
    window->SetWindowPosition(300, 220);
    Pump(app, 2000, [&]() { return moves > 0; });
    Pump(app, 200);
    std::cerr << "  now at " << Position(*window) << ", told " << told << " in " << moves << " call(s)" << std::endl;
    TEST("the position set is the position read", Position(*window) == Point2Di(300, 220));
    TEST("onWindowMove was told", moves > 0);
    TEST("and told that position", told == Position(*window));
    TEST("GetConfig() holds it", window->GetConfig().x == 300 && window->GetConfig().y == 220);

    std::cerr << "\n--- A position read and set again ---" << std::endl;
    const Point2Di before = Position(*window);
    const Point2Di contentBefore = ContentOnScreen(display, xWindow);
    for (int round = 0; round < 3; ++round) {
        const Point2Di at = Position(*window);
        window->SetWindowPosition(at.x, at.y);
        Pump(app, 300);
    }
    std::cerr << "  after three rounds at " << Position(*window) << std::endl;
    TEST("leaves the window where it was", Position(*window) == before);
    TEST("and its content too", ContentOnScreen(display, xWindow) == contentBefore);

    std::cerr << "\n--- A move from outside ---" << std::endl;
    // Not through SetWindowPosition, which writes the config itself: the
    // window has to learn this one from the X server, as it learns a drag
    // by the title bar
    moves = 0;
    told = Point2Di(-1, -1);
    XMoveWindow(display, xWindow, 420, 310);
    Pump(app, 2000, [&]() { return moves > 0; });
    Pump(app, 200);
    std::cerr << "  now at " << Position(*window) << ", told " << told << " in " << moves << " call(s)" << std::endl;
    TEST("the window is where it was moved to", Position(*window) == Point2Di(420, 310));
    TEST("onWindowMove was told", moves > 0);
    TEST("and told that position", told == Position(*window));
    TEST("GetConfig() follows", window->GetConfig().x == 420 && window->GetConfig().y == 310);

    std::cerr << "\n--- A resize alone ---" << std::endl;
    moves = 0;
    const Point2Di unmoved = Position(*window);
    window->SetWindowSize(380, 260);
    Pump(app, 600);
    TEST("is no move", moves == 0);
    TEST("and leaves the window where it was", Position(*window) == unmoved);

    window->Close();
    Pump(app, 100);

    std::cerr << "\n--- Two monitors of different scales ---" << std::endl;
    if (std::getenv("GDK_SCALE") || std::getenv("QT_SCALE_FACTOR") || XGetDefault(display, "Xft", "dpi")) {
        std::cerr << "SKIP: one scale is set for every monitor" << std::endl;
    } else if (const TwoMonitors monitors(display); monitors.Half() == 0) {
        std::cerr << "SKIP: not Xvfb's screen" << std::endl;
    } else {
        const int half = monitors.Half();
        struct Case { const char* monitor; int x; float scale; };
        // The left one is the monitor a window is made on, which has no place yet
        for (const Case& on : {Case{"the 96 DPI monitor", half, 1.0f}, Case{"the 192 DPI monitor", 0, 2.0f}}) {
            WindowConfig board;
            board.title = "WindowPositionX11Test board";
            board.type = WindowType::Borderless;
            board.width = 300;
            board.height = 180;
            auto placed = CreateWindow(board);
            placed->SetWindowSize(310, 190);
            placed->SetWindowPosition(on.x + 20, 30);
            placed->Show();
            Pump(app, 400);
            const Size2Di wanted(static_cast<int>(310 * on.scale), static_cast<int>(190 * on.scale));
            std::cerr << "  a window on " << on.monitor << ": " << SizeOnScreen(display, *placed) << " at "
                      << Position(*placed) << ", scale " << placed->GetDeviceScale() << std::endl;
            TEST("a window placed on " << on.monitor << " has its size in that one's pixels",
                 SizeOnScreen(display, *placed) == wanted);
            TEST("and is 310 x 190 of its own units", placed->GetWidth() == 310 && placed->GetHeight() == 190);
            placed->Close();
            Pump(app, 100);

            WindowConfig desktop;
            desktop.title = "WindowPositionX11Test desktop";
            desktop.type = WindowType::Desktop;
            desktop.desktopArea = Rect2Di(on.x, 0, half, 400);
            auto cover = CreateWindow(desktop);
            cover->Show();
            Pump(app, 400);
            std::cerr << "  a desktop over " << on.monitor << ": " << SizeOnScreen(display, *cover) << std::endl;
            TEST("a desktop window covers " << on.monitor, SizeOnScreen(display, *cover) == Size2Di(half, 400));
            cover->Close();
            Pump(app, 100);
        }
    }

    std::cerr << "========================================" << std::endl;
    std::cerr << "Results: " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
#endif
}
