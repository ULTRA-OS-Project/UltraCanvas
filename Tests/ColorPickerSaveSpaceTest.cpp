// Tests/ColorPickerSaveSpaceTest.cpp
// SetSaveSpace on the colour circle (Ring) design: the swatches stay under
// the circle but rise into its free bottom-left corner, a margin clear of the
// ring, and the hex field (with the HSV/HSL/RGB dropdown in Dropdown mode)
// takes one row under them.
//
// Checks: the flag changes the preferred height of a Ring picker and of no
// other design; the swatches really sit in the circle's bottom-left corner
// (the transparent tile is found there); and, read back from the rendered
// window, no ring pixel comes within the margin of the swatches.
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

    // ----- Find the swatches: the transparent tile (bottom-left of the
    // swatch square) is where a left click makes the foreground transparent.
    // Scanned bottom-up over the left edge, so the alpha bar's left end (which
    // also gives alpha 0) is skipped by the colour check below it. -----
    const float pad = 10.0f, margin = 6.0f;
    const float wheelBottom = pad + (PickerW - 2.0f * pad);       // the circle takes the inner width
    float tileX = -1.0f, tileY = -1.0f;
    for (float y = pad; y < ringTabsSaved && tileX < 0.0f; y += 2.0f) {
        for (float x = 2.0f; x < 30.0f; x += 2.0f) {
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
    tabs->SetColor(Fg, false);
    for (int frame = 0; frame < 2; ++frame) DisplayTest::Frame(window, {tabs, drop});

    // The cluster: the swatch square (1.45 swatches of 36 px) with the
    // eyedropper (22 px) 6 px right of it; the tile ends at its bottom.
    const float tileSide = 36.0f * 0.38f;
    const float clusterW = 36.0f * 1.45f + 6.0f + 22.0f, clusterH = 36.0f * 1.45f;
    const float clusterBottom = tileY + tileSide;
    const float clusterTop = clusterBottom - clusterH;
    std::cerr << "   swatch cluster " << clusterTop << ".." << clusterBottom
              << ", circle bottom " << wheelBottom << std::endl;
    TEST("the swatches are found under the circle's centre, at the left",
         tileX >= 0.0f && clusterTop > pad + (PickerW - 2.0f * pad) * 0.5f);
    TEST("the swatches rise into the circle's bottom-left corner",
         tileX >= 0.0f && clusterTop < wheelBottom);

    // No ring pixel within the margin of the cluster: only the band around
    // it (the swatches and the eyedropper's bulb are saturated themselves).
    const int cx0 = static_cast<int>(LeftX + pad), cx1 = static_cast<int>(LeftX + pad + clusterW);
    const int cy0 = static_cast<int>(PickerY + clusterTop), cy1 = static_cast<int>(PickerY + clusterBottom);
    int intrusions = 0;
    for (int y = cy0 - static_cast<int>(margin) + 1; y < cy1; ++y) {
        for (int x = cx0; x < cx1 + static_cast<int>(margin) - 1; ++x) {
            if (x < cx1 + 1 && y > cy0 - 1) continue;   // the cluster itself (and its edge)
            Color px;
            if (window->GetPixelColor(x, y, px) && IsRingPixel(px)) ++intrusions;
        }
    }
    TEST("the ring keeps a margin from the swatches", tileX >= 0.0f && intrusions == 0);
    int ringPixelsAbove = 0;
    for (int x = cx0; x < cx1; ++x) {
        Color px;
        if (window->GetPixelColor(x, cy0 - 40, px) && IsRingPixel(px)) ++ringPixelsAbove;
    }
    TEST("the ring is drawn just above the swatches", ringPixelsAbove > 0);

    std::cerr << "========================================" << std::endl;
    std::cerr << "Tests: " << testCount << ", failed: " << failCount << std::endl;
    return failCount == 0 ? 0 : 1;
}
