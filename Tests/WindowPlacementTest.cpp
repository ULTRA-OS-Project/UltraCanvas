// Tests/WindowPlacementTest.cpp
// A window opened from another opens over it, on its monitor.
//
// A window made with no position opens where the platform puts it: the
// primary monitor on Windows (CW_USEDEFAULT) and the main screen on macOS,
// wherever the window it came from is. The MediaViewer's Curves window opened
// on the primary monitor while the viewer was on the second. These cases hold
// the placement the framework now gives (AGENTS.md, "Windows open over the
// window they come from"):
//   - a Standard or Dialog window made with a parentWindow and no position is
//     centred on that parent by Create() itself, clamped to its monitor;
//   - a position given in the config is kept;
//   - CenterOnActiveWindow() centres over the active window, and leaves the
//     application's first window where it is.
//
// Opens real windows, so it runs under Xvfb (xvfb-run -a) and skips itself
// without a DISPLAY. Xvfb has no window manager, so a position asked for is
// the position the window gets.
// Version: 1.0.0
// Last Modified: 2026-12-17
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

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

namespace {

WindowConfig Config(const std::string& title, int width, int height) {
    WindowConfig config;
    config.title = title;
    config.width = width;
    config.height = height;
    config.minWidth = 50;
    config.minHeight = 50;
    return config;
}

std::string PosText(int x, int y) {
    return "(" + std::to_string(x) + ", " + std::to_string(y) + ")";
}

// Within a pixel: the outer frame and the configured size can differ by a
// rounding step on a scaled display.
bool Near(int a, int b) { return a - b <= 1 && b - a <= 1; }

} // namespace

int main() {
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("WindowPlacementTest")) SKIP_ALL("application would not initialise");

    // ----- the application's first window: nothing to open over -----
    auto first = CreateWindow(Config("First", 120, 80));
    if (!first || !first->IsCreated()) SKIP_ALL("no window could be created");
    TEST("FindActiveWindow: none but the window itself",
         UltraCanvasWindowBase::FindActiveWindow(first.get()) == nullptr);
    int fx0 = 0, fy0 = 0, fx1 = 0, fy1 = 0;
    first->GetWindowPosition(fx0, fy0);
    first->CenterOnActiveWindow();
    first->GetWindowPosition(fx1, fy1);
    TEST("CenterOnActiveWindow leaves the first window where it is " + PosText(fx0, fy0) + " -> " + PosText(fx1, fy1),
         fx0 == fx1 && fy0 == fy1);
    first->Close();
    first.reset();

    // ----- the window everything below is opened from -----
    int sx = 0, sy = 0, sw = 0, sh = 0;
    WindowConfig originConfig = Config("Origin", 300, 200);
    originConfig.x = 150;
    originConfig.y = 120;
    auto origin = CreateWindow(originConfig);
    if (!origin || !origin->IsCreated()) SKIP_ALL("the origin window could not be created");
    origin->Show();
    DisplayTest::ActivateWindow(app, origin);
    origin->GetScreenBounds(sx, sy, sw, sh);
    int ox = 0, oy = 0, ow = 0, oh = 0;
    origin->GetWindowPosition(ox, oy);
    origin->GetNativeWindowSize(ow, oh);
    TEST("the origin window is where it was asked to be " + PosText(ox, oy), Near(ox, 150) && Near(oy, 120));

    // ----- a dialog made with a parent and no position -----
    WindowConfig dialogConfig = Config("Dialog", 100, 60);
    dialogConfig.type = WindowType::Dialog;
    dialogConfig.parentWindow = origin.get();
    auto dialog = CreateWindow(dialogConfig);
    TEST("the dialog was created", dialog && dialog->IsCreated());
    if (dialog) {
        int dx = 0, dy = 0, dw = 0, dh = 0;
        dialog->GetWindowPosition(dx, dy);
        dialog->GetNativeWindowSize(dw, dh);
        const int wantX = ox + (ow - dw) / 2, wantY = oy + (oh - dh) / 2;
        TEST("Create centres a parented dialog on its parent: " + PosText(dx, dy) + ", wanted " + PosText(wantX, wantY),
             Near(dx, wantX) && Near(dy, wantY));
        dialog->Close();
    }

    // ----- a parented window with a position of its own keeps it -----
    WindowConfig placedConfig = Config("Placed", 100, 60);
    placedConfig.parentWindow = origin.get();
    placedConfig.x = 10;
    placedConfig.y = 20;
    auto placed = CreateWindow(placedConfig);
    if (placed) {
        int px = 0, py = 0;
        placed->GetWindowPosition(px, py);
        TEST("a position given in the config is kept " + PosText(px, py), Near(px, 10) && Near(py, 20));
        placed->Close();
    }

    // ----- an independent window opened from the origin -----
    auto viewer = CreateWindow(Config("Viewer", 160, 100));
    TEST("the viewer was created", viewer && viewer->IsCreated());
    if (viewer) {
        TEST("FindActiveWindow: the origin, which has the focus",
             UltraCanvasWindowBase::FindActiveWindow(viewer.get()) == origin.get());
        viewer->CenterOnActiveWindow();
        int vx = 0, vy = 0, vw = 0, vh = 0;
        viewer->GetWindowPosition(vx, vy);
        viewer->GetNativeWindowSize(vw, vh);
        const int wantX = ox + (ow - vw) / 2, wantY = oy + (oh - vh) / 2;
        TEST("CenterOnActiveWindow centres over the active window: " + PosText(vx, vy) + ", wanted " + PosText(wantX, wantY),
             Near(vx, wantX) && Near(vy, wantY));
        TEST("CenterOnActiveWindow sets no transient parent", viewer->GetConfig().parentWindow == nullptr);
        viewer->Close();
    }

    // ----- a parent at the monitor's edge: the dialog stays on the monitor -----
    if (sw > 0 && sh > 0) {
        origin->SetWindowPosition(sx + sw - 120, oy);   // most of it past the right edge
        WindowConfig edgeConfig = Config("Edge", 200, 60);
        edgeConfig.type = WindowType::Dialog;
        edgeConfig.parentWindow = origin.get();
        auto edge = CreateWindow(edgeConfig);
        if (edge) {
            int ex = 0, ey = 0, ew = 0, eh = 0;
            edge->GetWindowPosition(ex, ey);
            edge->GetNativeWindowSize(ew, eh);
            TEST("a dialog of a window at the edge stays on its monitor: right edge " +
                 std::to_string(ex + ew) + ", monitor's " + std::to_string(sx + sw),
                 ex >= sx && ex + ew <= sx + sw + 1);
            edge->Close();
        }
    }

    origin->Close();
    std::cerr << (failCount == 0 ? "All " : "") << testCount - failCount << " of " << testCount
              << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
