// Tests/ColorPickerSaveSpaceTest.cpp
// SetSaveSpace on the colour circle (Ring) design: the swatches move to the
// top-left corner beside the circle, the circle moves down just enough to
// keep a margin from them, and the hex field (with the HSV/HSL/RGB dropdown
// in Dropdown mode) takes one row under the circle.
//
// Checks: the flag changes the preferred height of a Ring picker and of no
// other design; the swatches really are at
// the top (the transparent tile is found there); and, read back from the
// rendered window, no ring pixel comes within the margin of the swatches.
//
// It doubles as a screenshot fixture: with ULTRACANVAS_SCREENSHOT_DIR set it
// writes color-picker-save-space.ppm (tab bar and dropdown pickers side by
// side). Opens a real window, so it runs under Xvfb (xvfb-run -a) and skips
// itself without a DISPLAY.
// Version: 1.0.0
// Last Modified: 2026-12-03
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasColorPicker.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasWindow.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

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

constexpr int WinW = 640, WinH = 600;
constexpr float PickerW = 290.0f;
constexpr float LeftX = 20.0f, RightX = 330.0f, PickerY = 20.0f;

const Color Fg(0x20, 0x80, 0xC0, 0xFF);
const Color Bg(0xE0, 0x40, 0x10, 0xFF);

void Send(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindow>& window,
          UCEventType type, float x, float y, UCMouseButton button) {
    UCEvent e;
    e.type = type;
    e.button = button;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    const Point2Di p(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)));
    e.pointerWindow = p;
    e.pointer = p;
    app.DispatchEvent(e);
}

bool WritePpm(const std::shared_ptr<UltraCanvasWindow>& window, int width, int height,
              const std::string& path) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << "P6\n" << width << " " << height << "\n255\n";
    std::vector<unsigned char> row(static_cast<size_t>(width) * 3);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Color px = Colors::Black;
            window->GetPixelColor(x, y, px);
            row[static_cast<size_t>(x) * 3 + 0] = px.r;
            row[static_cast<size_t>(x) * 3 + 1] = px.g;
            row[static_cast<size_t>(x) * 3 + 2] = px.b;
        }
        out.write(reinterpret_cast<const char*>(row.data()), static_cast<std::streamsize>(row.size()));
    }
    return static_cast<bool>(out);
}

// A fully saturated, bright pixel: the hue ring (the swatches here are
// neither, and the SV square's saturated corner is far from them).
bool IsRingPixel(const Color& c) {
    const int mx = std::max({c.r, c.g, c.b}), mn = std::min({c.r, c.g, c.b});
    return mx > 200 && (mx - mn) > 180;
}

float PreferredFor(ColorPickerWheelStyle wheel, ColorPickerModeSelector mode, bool saveSpace) {
    auto p = CreateColorPicker("probe", Fg, 0, 0, PickerW, 470);
    p->SetWheelStyle(wheel);
    p->SetModeSelector(mode);
    p->SetSaveSpace(saveSpace);
    return p->PreferredHeightForWidth(PickerW);
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Colour Picker Save-Space Suite"        << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("ColorPickerSaveSpaceTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "ColorPickerSaveSpaceTest";
    cfg.width = WinW;
    cfg.height = WinH;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    // ----- Preferred heights -----
    using WS = ColorPickerWheelStyle;
    using MS = ColorPickerModeSelector;
    const float ringTabs = PreferredFor(WS::Ring, MS::TabBar, false);
    const float ringTabsSaved = PreferredFor(WS::Ring, MS::TabBar, true);
    const float ringDrop = PreferredFor(WS::Ring, MS::Dropdown, false);
    const float ringDropSaved = PreferredFor(WS::Ring, MS::Dropdown, true);
    std::cerr << "   ring, tab bar: " << ringTabs << " -> " << ringTabsSaved
              << "; ring, dropdown: " << ringDrop << " -> " << ringDropSaved << std::endl;
    TEST("save-space changes a Ring picker's height", ringTabsSaved != ringTabs);
    TEST("save-space changes a Ring picker's height in Dropdown mode too", ringDropSaved != ringDrop);
    TEST("save-space leaves the Bar design alone",
         PreferredFor(WS::Bar, MS::TabBar, true) == PreferredFor(WS::Bar, MS::TabBar, false));
    TEST("save-space leaves the slider design alone",
         PreferredFor(WS::HueLightnessSliders, MS::Dropdown, true) ==
         PreferredFor(WS::HueLightnessSliders, MS::Dropdown, false));

    // ----- Two pickers: tab bar (left) and dropdown (right) -----
    auto tabs = CreateColorPicker("tabs", Fg, LeftX, PickerY, PickerW, ringTabsSaved);
    tabs->SetSaveSpace(true);
    tabs->SetBackgroundColor(Bg);
    auto drop = CreateColorPicker("drop", Fg, RightX, PickerY, PickerW, ringDropSaved);
    drop->SetModeSelector(MS::Dropdown);
    drop->SetSaveSpace(true);
    drop->SetBackgroundColor(Bg);
    TEST("GetSaveSpace reports the flag", tabs->GetSaveSpace() && drop->GetSaveSpace());
    window->AddChild(tabs);
    window->AddChild(drop);
    for (int frame = 0; frame < 3; ++frame) DisplayTest::Frame(window, {tabs, drop});

    if (const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR")) {
        std::string path = std::string(shotDir) + "/color-picker-save-space.ppm";
        std::cerr << (WritePpm(window, WinW, WinH, path) ? "   wrote " : "   could not write ")
                  << path << std::endl;
    }

    // ----- The swatches are at the top: the transparent tile is found in
    // the picker's top-left corner -----
    const float topBand = 80.0f;
    float tileX = -1.0f, tileY = -1.0f;
    for (float y = 2.0f; y < topBand && tileX < 0.0f; y += 2.0f) {
        for (float x = 2.0f; x < 40.0f; x += 2.0f) {
            tabs->SetColor(Fg, false);
            tabs->SetBackgroundColor(Bg, false);
            const Color held = tabs->GetForegroundColor();
            Send(app, window, UCEventType::MouseDown, LeftX + x, PickerY + y, UCMouseButton::Left);
            Send(app, window, UCEventType::MouseUp, LeftX + x, PickerY + y, UCMouseButton::Left);
            const Color fg = tabs->GetForegroundColor();
            if (fg.a == 0 && fg.r == held.r && fg.g == held.g && fg.b == held.b) {
                tileX = x; tileY = y;
                break;
            }
        }
    }
    TEST("the swatches sit in the top-left corner (the transparent tile is found there)",
         tileX >= 0.0f);
    tabs->SetColor(Fg, false);
    for (int frame = 0; frame < 2; ++frame) DisplayTest::Frame(window, {tabs, drop});

    // ----- No ring pixel within the margin of the swatch cluster. The
    // cluster: from the picker's padding to the eyedropper's right edge, the
    // swatch square's height (1.45 swatches of 36 px, eyedropper 22 px). -----
    const float pad = 10.0f, margin = 6.0f;
    const float clusterW = 36.0f * 1.45f + 6.0f + 22.0f, clusterH = 36.0f * 1.45f;
    // Only the margin band around the cluster: the swatches and the
    // eyedropper's bulb are saturated colours themselves.
    const int cx0 = static_cast<int>(LeftX + pad), cy0 = static_cast<int>(PickerY + pad);
    const int cx1 = static_cast<int>(LeftX + pad + clusterW), cy1 = static_cast<int>(PickerY + pad + clusterH);
    int intrusions = 0;
    for (int y = cy0; y < cy1 + static_cast<int>(margin) - 1; ++y) {
        for (int x = cx0; x < cx1 + static_cast<int>(margin) - 1; ++x) {
            if (x < cx1 + 1 && y < cy1 + 1) continue;   // the cluster itself (and its edge)
            Color px;
            if (window->GetPixelColor(x, y, px) && IsRingPixel(px)) ++intrusions;
        }
    }
    TEST("the ring keeps a margin from the swatches", intrusions == 0);
    int ringPixelsBelow = 0;
    for (int x = static_cast<int>(LeftX + pad); x < static_cast<int>(LeftX + PickerW / 2); ++x) {
        Color px;
        if (window->GetPixelColor(x, static_cast<int>(PickerY + pad + clusterH + 60), px) && IsRingPixel(px))
            ++ringPixelsBelow;
    }
    TEST("the ring is drawn beside the swatches (left half, below them)", ringPixelsBelow > 0);

    std::cerr << "========================================" << std::endl;
    std::cerr << "Tests: " << testCount << ", failed: " << failCount << std::endl;
    return failCount == 0 ? 0 : 1;
}
