// Tests/WindowExposeTest.cpp
// What the screen shows of a window after something else was in front of it.
//
// On X11 the framework keeps each window's picture itself and copies it to the
// window again when the X server says a part of it came to light (Expose). It
// used to ask the server for a backing store as well - a second copy, kept by
// the server - and while a screen saver window was up, anybody's, the server
// no longer brought that copy to the screen: every window stood still until
// the next input. So the framework does without it, and these tests hold it
// to its own repainting: another program's window over the window (taken away
// at once, moved across it step by step, moved across it while the program
// was busy), two of them gone together, the window unmapped and mapped again,
// half off the screen and back, resized, a menu and a tooltip closed over it,
// a window over a menu and a tooltip, and the last pixel row and column of a
// window on a screen scaled to 200 %. The screen itself is read, so what
// counts is what a person would see. A covered window's own pixels must still
// be there to read (GetPixelColor, the eyedropper). The last test puts a
// screen saver window up and changes the window's content: the screen has to
// follow.
//
// X11 only; runs headless under Xvfb. Skips - rather than fails - without a
// display, and fails there with ULTRACANVAS_TEST_DISPLAY_REQUIRED=1.
// Version: 1.0.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasWindow.h"
#include "DisplayRequired.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

#if defined(__linux__) && !defined(__ANDROID__) && !defined(ULTRACANVAS_DISPLAY_WAYLAND)
#define EXPOSE_TEST_X11 1
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <dlfcn.h>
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

#ifdef EXPOSE_TEST_X11
namespace {

// The application, with the step of its loop that runs what was posted to
// the UI thread in reach of the test, and marked as running: until then
// ProcessEvents drops what the X server sent.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplication::ProcessPostedTasks;
    void Start() { running = true; }
};

// A picture no two neighbouring places of which look alike, so a part left
// unpainted, or painted from elsewhere, shows.
class Pattern : public UltraCanvasUIElement {
public:
    Pattern(int width, int height) : UltraCanvasUIElement("pattern", 0, 0, width, height), w(width), h(height) {}

    int shift = 0;

    void Render(IRenderContext* ctx, const Rect2Df&) override {
        constexpr int cell = 10;
        for (int y = 0; y * cell < h; ++y) {
            for (int x = 0; x * cell < w; ++x) {
                ctx->SetFillPaint(Color(static_cast<uint8_t>(40 + (x * 37 + shift) % 200),
                                        static_cast<uint8_t>(40 + (y * 53 + shift) % 200),
                                        static_cast<uint8_t>(40 + (x * y * 11) % 200), 255));
                ctx->FillRectangle(Rect2Df(static_cast<float>(x * cell), static_cast<float>(y * cell), cell, cell));
            }
        }
    }

private:
    int w, h;
};

struct Area {
    int x = 0, y = 0, width = 0, height = 0;
    bool Contains(int px, int py) const { return px >= x && py >= y && px < x + width && py < y + height; }
};

// Another program: a connection of its own, with plain black windows no
// window manager touches.
class OtherProgram {
public:
    OtherProgram() : display(XOpenDisplay(nullptr)) {}
    ~OtherProgram() { if (display) XCloseDisplay(display); }
    explicit operator bool() const { return display != nullptr; }

    Window Cover(const Area& area) {
        XSetWindowAttributes attributes{};
        attributes.override_redirect = True;
        attributes.background_pixel = BlackPixel(display, DefaultScreen(display));
        const Window window = XCreateWindow(display, DefaultRootWindow(display), area.x, area.y,
                                            static_cast<unsigned>(area.width), static_cast<unsigned>(area.height), 0,
                                            CopyFromParent, InputOutput, nullptr, CWOverrideRedirect | CWBackPixel,
                                            &attributes);
        XMapRaised(display, window);
        XSync(display, False);
        return window;
    }
    void Move(Window window, int x, int y) { XMoveWindow(display, window, x, y); XSync(display, False); }
    void Resize(Window window, int width, int height) {
        XResizeWindow(display, window, static_cast<unsigned>(width), static_cast<unsigned>(height));
        XSync(display, False);
    }
    void Remove(Window window) { XDestroyWindow(display, window); XSync(display, False); }
    void RemoveTogether(Window first, Window second) {
        XGrabServer(display);
        XDestroyWindow(display, first);
        XDestroyWindow(display, second);
        XUngrabServer(display);
        XSync(display, False);
    }
    void Unmap(Window window) { XUnmapWindow(display, window); XSync(display, False); }
    void Map(Window window) { XMapWindow(display, window); XSync(display, False); }

    // The screen's pixels in `area` - whichever window is on top there.
    std::vector<uint32_t> Screen(const Area& area) const {
        std::vector<uint32_t> pixels;
        XImage* image = XGetImage(display, DefaultRootWindow(display), area.x, area.y,
                                  static_cast<unsigned>(area.width), static_cast<unsigned>(area.height), AllPlanes,
                                  ZPixmap);
        if (!image) return pixels;
        pixels.reserve(static_cast<size_t>(area.width) * static_cast<size_t>(area.height));
        for (int y = 0; y < area.height; ++y) {
            for (int x = 0; x < area.width; ++x) {
                pixels.push_back(static_cast<uint32_t>(XGetPixel(image, x, y) & 0xFFFFFFUL));
            }
        }
        XDestroyImage(image);
        return pixels;
    }

    Display* display;
};

// The loop's turns, as the program makes them: the X events, the tasks posted
// to the UI thread, a frame of every window. Nothing here asks for a redraw -
// that is what is tested.
void Turns(TestApplication& app, int count = 3) {
    Display* display = app.GetDisplay();
    for (int turn = 0; turn < count; ++turn) {
        XSync(display, False);
        while (XPending(display) > 0) {
            XEvent event;
            XNextEvent(display, &event);
            app.ProcessXEvent(event);
        }
        app.ProcessEvents();
        app.ProcessPostedTasks();
        const auto windows = app.GetWindows();
        for (const auto& window : windows) {
            if (window && window->IsCreated()) window->UpdateAndRender();
        }
        XSync(display, False);
    }
}

// How many pixels of `area` differ from `before`, those under `except` left out.
int Differing(const OtherProgram& other, const Area& area, const std::vector<uint32_t>& before,
              const Area& except = Area()) {
    const std::vector<uint32_t> now = other.Screen(area);
    if (now.size() != before.size() || now.empty()) return -1;
    int count = 0;
    for (size_t i = 0; i < now.size(); ++i) {
        const int x = area.x + static_cast<int>(i) % area.width;
        const int y = area.y + static_cast<int>(i) / area.width;
        if (!except.Contains(x, y) && now[i] != before[i]) ++count;
    }
    return count;
}

bool Same(const OtherProgram& other, const Area& area, const std::vector<uint32_t>& before,
          const Area& except = Area()) {
    const int differing = Differing(other, area, before, except);
    if (differing != 0) std::cerr << "  " << differing << " pixels differ" << std::endl;
    return differing == 0;
}

struct PatternWindow {
    std::shared_ptr<UltraCanvasWindow> window;
    std::shared_ptr<Pattern> pattern;
    Area area;   // on the screen, in the screen's pixels
    Window x11 = 0;
};

PatternWindow OpenPatternWindow(TestApplication& app, int x, int y, int width, int height) {
    PatternWindow out;
    WindowConfig config;
    config.title = "Expose";
    config.type = WindowType::Borderless;
    config.x = x;
    config.y = y;
    config.width = width;
    config.height = height;
    out.window = CreateWindow(config);
    if (!out.window || !out.window->IsCreated()) return PatternWindow();
    out.pattern = std::make_shared<Pattern>(width, height);
    out.window->AddChild(out.pattern);
    out.window->Show();
    out.x11 = static_cast<Window>(out.window->GetNativeHandle());
    Turns(app);
    XWindowAttributes attributes{};
    if (!XGetWindowAttributes(app.GetDisplay(), out.x11, &attributes)) return PatternWindow();
    out.area = {attributes.x, attributes.y, attributes.width, attributes.height};
    return out;
}

// MIT-SCREEN-SAVER: `other` becomes the X screen saver, with a window of one
// pixel outside the screen, as xss-lock and others do. False without the
// library or the extension.
bool TakeScreenSaver(OtherProgram& other) {
    void* library = dlopen("libXss.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!library) return false;
    using QueryExtension = Bool (*)(Display*, int*, int*);
    using SetAttributes = void (*)(Display*, Drawable, int, int, unsigned int, unsigned int, unsigned int, int,
                                   unsigned int, Visual*, unsigned long, XSetWindowAttributes*);
    auto query = reinterpret_cast<QueryExtension>(dlsym(library, "XScreenSaverQueryExtension"));
    auto set = reinterpret_cast<SetAttributes>(dlsym(library, "XScreenSaverSetAttributes"));
    int event = 0, error = 0;
    if (!query || !set || !query(other.display, &event, &error)) return false;
    set(other.display, DefaultRootWindow(other.display), -1, -1, 1, 1, 0, CopyFromParent, CopyFromParent, nullptr, 0,
        nullptr);
    XSync(other.display, False);
    return true;
}

} // namespace
#endif

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Window Expose Suite"                   << std::endl;
    std::cerr << "========================================" << std::endl;

#ifndef EXPOSE_TEST_X11
    SKIP_ALL("the checks cover windows on an X server and read its screen");
#else
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");
    TestApplication app;
    if (!app.Initialize("WindowExposeTest")) SKIP_ALL("application would not initialise");
    app.Start();
    OtherProgram other;
    if (!other) SKIP_ALL("no second connection to the X server");

    PatternWindow target = OpenPatternWindow(app, 100, 100, 400, 300);
    if (!target.window) SKIP_ALL("window could not be created");
    const Area area = target.area;
    const std::vector<uint32_t> whole = other.Screen(area);
    TEST("the window's picture is on the screen",
         area.width == 400 && area.height == 300 &&
         std::set<uint32_t>(whole.begin(), whole.end()).size() > 200);

    // The server keeps no second copy of the window
    XWindowAttributes attributes{};
    TEST("no backing store is asked for",
         XGetWindowAttributes(other.display, target.x11, &attributes) && attributes.backing_store == NotUseful);

    // ----- Another program's window, there and gone -----
    Window cover = other.Cover({area.x - 20, area.y - 20, area.width + 40, area.height + 40});
    Turns(app);
    const std::vector<uint32_t> covered = other.Screen(area);
    TEST("covered, nothing of it shows",
         std::all_of(covered.begin(), covered.end(), [](uint32_t pixel) { return pixel == 0; }));
    // The eyedropper's question: the window's own pixel, not what lies over it
    bool ownPixels = true;
    for (const int at : {5, 105, 205, 295}) {
        Color pixel;
        const uint32_t shown = whole[static_cast<size_t>(at) * static_cast<size_t>(area.width) + at];
        ownPixels = target.window->GetPixelColor(at, at, pixel) &&
                    ((static_cast<uint32_t>(pixel.r) << 16) | (static_cast<uint32_t>(pixel.g) << 8) | pixel.b) ==
                        shown && ownPixels;
    }
    TEST("covered, its own pixels can still be read (GetPixelColor)", ownPixels);
    other.Remove(cover);
    Turns(app);
    TEST("the cover gone, the window is whole again", Same(other, area, whole));

    // ----- Moved across it, corner to corner: what it leaves is an L of two
    // rectangles at each step -----
    Area over{area.x - 60, area.y - 60, 150, 120};
    cover = other.Cover(over);
    Turns(app);
    bool wholeAtEachStep = true;
    for (int step = 0; step < 30; ++step) {
        over.x += 17;
        over.y += 13;
        other.Move(cover, over.x, over.y);
        Turns(app, 1);
        wholeAtEachStep = Same(other, area, whole, over) && wholeAtEachStep;
    }
    TEST("a window moved across it leaves it whole at every step", wholeAtEachStep);
    // The same way back, the program busy all the while
    for (int step = 0; step < 30; ++step) {
        over.x -= 17;
        over.y -= 13;
        other.Move(cover, over.x, over.y);
    }
    Turns(app);
    TEST("moved across it while the program was busy: whole at its next turn", Same(other, area, whole, over));
    other.Remove(cover);
    Turns(app);

    // ----- Two at once: places far apart come to light together -----
    const Window first = other.Cover({area.x + 10, area.y + 10, 60, 40});
    const Window second = other.Cover({area.x + 300, area.y + 220, 80, 60});
    Turns(app);
    other.RemoveTogether(first, second);
    Turns(app);
    TEST("two covers gone together: whole again", Same(other, area, whole));

    // ----- Off the screen and back, unmapped and mapped -----
    other.Move(target.x11, area.x - 300, area.y - 250);
    Turns(app);
    other.Move(target.x11, area.x, area.y);
    Turns(app);
    TEST("half off the screen and back: whole again", Same(other, area, whole));
    other.Unmap(target.x11);
    Turns(app);
    TEST("unmapped, it is off the screen", Differing(other, area, whole) > 0);
    other.Map(target.x11);
    Turns(app);
    TEST("mapped again: whole again", Same(other, area, whole));

    other.Resize(target.x11, area.width - 120, area.height - 90);
    Turns(app);
    other.Resize(target.x11, area.width, area.height);
    Turns(app);
    TEST("made smaller and large again: whole again", Same(other, area, whole));

    // ----- The framework's own windows over it -----
    auto menu = std::make_shared<UltraCanvasMenu>("TestMenu", 0, 0, 180, 0);
    menu->SetMenuType(MenuType::PopupMenu);
    MenuStyle style = menu->GetStyle();
    style.enableAnimations = false;
    menu->SetStyle(style);
    menu->AddItem(MenuItemData::Action("First", []() {}));
    menu->AddItem(MenuItemData::Action("Second", []() {}));
    PopupElementSettings settings;
    menu->OpenMenu(Point2Di(60, 40), *target.window, settings);
    Turns(app);
    TEST("a menu opened over it is in a window of its own", target.window->GetPopupWindow(*menu) != nullptr);
    const std::vector<uint32_t> withMenu = other.Screen(area);
    TEST("and on the screen", withMenu != whole);
    cover = other.Cover({area.x + 30, area.y + 20, 120, 60});
    Turns(app);
    other.Remove(cover);
    Turns(app);
    TEST("a window was over the menu and is gone: the menu is whole again", Same(other, area, withMenu));
    menu->CloseMenu();
    Turns(app);
    TEST("the menu closed: the window is whole again", Same(other, area, whole));

    UltraCanvasTooltipManager::UpdateAndShowTooltipImmediately(target.window.get(), "A tooltip over the window",
                                                               Point2Di(80, 80));
    Turns(app);
    const std::vector<uint32_t> withTooltip = other.Screen(area);
    TEST("a tooltip is on the screen",
         UltraCanvasTooltipManager::GetTooltipWindow() != nullptr && withTooltip != whole);
    cover = other.Cover({area.x + 60, area.y + 60, 80, 80});
    Turns(app);
    other.Remove(cover);
    Turns(app);
    TEST("a window was over the tooltip and is gone: the tooltip is whole again", Same(other, area, withTooltip));
    UltraCanvasTooltipManager::HideTooltipImmediately();
    Turns(app);
    TEST("the tooltip hidden: the window is whole again", Same(other, area, whole));

    // ----- A scaled screen: the last column and the last row alone. An
    // exposed place is told in the screen's pixels and halved here: 599 of
    // 600 is not to become 300 of 300, which is outside the window. -----
    {
        const char* set = std::getenv("GDK_SCALE");
        const std::string previous = set ? set : "";
        setenv("GDK_SCALE", "2", 1);
        PatternWindow scaled = OpenPatternWindow(app, 300, 240, 300, 200);
        TEST("a window on a screen scaled to 200 %",
             scaled.window && scaled.area.width == 600 && scaled.area.height == 400);
        if (scaled.window) {
            // On the screen whole: the screen is at least 1280x800 in CI
            other.Move(scaled.x11, 20, 20);
            Turns(app);
            const Area at{20, 20, scaled.area.width, scaled.area.height};
            const std::vector<uint32_t> scaledWhole = other.Screen(at);
            cover = other.Cover({at.x + at.width - 1, at.y, 40, at.height});
            Turns(app);
            other.Remove(cover);
            Turns(app);
            TEST("its last column alone covered and shown again", Same(other, at, scaledWhole));
            cover = other.Cover({at.x, at.y + at.height - 1, at.width, 40});
            Turns(app);
            other.Remove(cover);
            Turns(app);
            TEST("its last row alone covered and shown again", Same(other, at, scaledWhole));
            scaled.window->Close();
            Turns(app);
        }
        if (set) setenv("GDK_SCALE", previous.c_str(), 1);
        else unsetenv("GDK_SCALE");
    }
    TEST("the scaled window closed: the one under it is whole again", Same(other, area, whole));

    // ----- A screen saver window is up, another program's -----
    if (TakeScreenSaver(other)) {
        XForceScreenSaver(other.display, ScreenSaverActive);
        XSync(other.display, False);
        target.pattern->shift = 90;
        target.pattern->RequestRedraw();
        Turns(app);
        const int changed = Differing(other, area, whole);
        std::cerr << "  " << changed << " of " << whole.size() << " pixels changed on the screen" << std::endl;
        TEST("with a screen saver window up, what the window draws still reaches the screen",
             changed > static_cast<int>(whole.size()) / 2);
        XForceScreenSaver(other.display, ScreenSaverReset);
        XSync(other.display, False);
    } else {
        std::cerr << "SKIP: the screen saver window (no libXss.so.1, or no MIT-SCREEN-SAVER here)" << std::endl;
    }

    std::cerr << "Results: " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
#endif
}
