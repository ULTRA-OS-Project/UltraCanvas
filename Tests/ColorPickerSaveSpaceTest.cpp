// Tests/ColorPickerSaveSpaceTest.cpp
// SetSaveSpace on the colour circle (Ring) design: the block under the
// circle - the swatches and eyedropper at the left, the hex field on its
// bottom line and (Dropdown mode) the HSV/HSL/RGB dropdown above it at the
// right - rises into the circle's free bottom corners, each part a margin
// clear of the ring.
//
// Checks: the flag changes the preferred height of a Ring picker and of no
// other design and saves height in both modes; the swatches really sit in
// the circle's bottom-left corner (the transparent tile is found there); and,
// read back from the rendered window, no ring pixel comes within the margin
// of any part of the block.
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
    TEST("save-space saves height with the tab bar", ringTabsSaved < ringTabs);
    TEST("save-space saves height in Dropdown mode", ringDropSaved < ringDrop);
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

    // ----- Find each picker's swatches: the transparent tile (bottom-left of
    // the swatch square, which ends on the block's bottom line) is where a
    // left click makes the foreground transparent. -----
    const float pad = 10.0f, margin = 6.0f, rh = 22.0f, gap = 6.0f;
    const float innerW = PickerW - 2.0f * pad;
    const float wheelBottom = pad + innerW;          // the circle takes the inner width
    const float tileSide = 36.0f * 0.38f, pairSpan = 36.0f * 1.45f;

    auto findBlockBottom = [&](const std::shared_ptr<UltraCanvasColorPicker>& p, float px) {
        for (float y = pad; y < p->GetHeight(); y += 1.0f) {
            for (float x = 2.0f; x < 30.0f; x += 2.0f) {
                p->SetColor(Fg, false);
                p->SetBackgroundColor(Bg, false);
                const Color held = p->GetForegroundColor();
                Send(app, window, UCEventType::MouseDown, px + x, PickerY + y, UCMouseButton::Left);
                Send(app, window, UCEventType::MouseUp, px + x, PickerY + y, UCMouseButton::Left);
                const Color fg = p->GetForegroundColor();
                if (fg.a == 0 && fg.r == held.r && fg.g == held.g && fg.b == held.b) {
                    p->SetColor(Fg, false);
                    return y + tileSide;     // the tile's first row + its side
                }
            }
        }
        p->SetColor(Fg, false);
        return -1.0f;
    };
    const float tabsBottom = findBlockBottom(tabs, LeftX);
    const float dropBottom = findBlockBottom(drop, RightX);
    for (int frame = 0; frame < 2; ++frame) DisplayTest::Frame(window, {tabs, drop});
    std::cerr << "   block bottom: tab bar " << tabsBottom << ", dropdown " << dropBottom
              << "; circle bottom " << wheelBottom << std::endl;

    TEST("tab bar: the swatches sit under the circle's centre, rising into its corner",
         tabsBottom > 0.0f && tabsBottom - pairSpan > pad + innerW * 0.5f &&
         tabsBottom - pairSpan < wheelBottom);
    TEST("dropdown: the swatches sit under the circle's centre, rising into its corner",
         dropBottom > 0.0f && dropBottom - pairSpan > pad + innerW * 0.5f &&
         dropBottom - pairSpan < wheelBottom);

    // No ring pixel within the margin of any box of the block: the swatch
    // square, the eyedropper, the hex label + field and (dropdown) the
    // HSV/HSL/RGB dropdown above the field. Only the band around each box is
    // read - the swatches and the eyedropper's bulb are saturated themselves.
    struct Box { float left, right, top, bottom; };
    auto boxesFor = [&](float bottom, bool dropdown) {
        std::vector<Box> boxes = {
            {0.0f, pairSpan, bottom - pairSpan, bottom},
            {pairSpan + 6.0f, pairSpan + 6.0f + rh, bottom - rh, bottom},
            {innerW - 120.0f - 40.0f, innerW, bottom - rh, bottom},
        };
        if (dropdown) boxes.push_back({innerW - 64.0f, innerW, bottom - 2.0f * rh - gap, bottom - rh - gap});
        return boxes;
    };
    auto intrusions = [&](float pickerX, const std::vector<Box>& boxes) {
        int count = 0;
        for (const Box& b : boxes) {
            const int l = static_cast<int>(pickerX + pad + b.left - margin + 1);
            const int r = static_cast<int>(pickerX + pad + b.right + margin - 1);
            const int t = static_cast<int>(PickerY + b.top - margin + 1);
            const int btm = static_cast<int>(PickerY + b.bottom);
            for (int y = t; y < btm; ++y) {
                for (int x = l; x < r; ++x) {
                    const bool inside = x > pickerX + pad + b.left && x < pickerX + pad + b.right &&
                                        y > PickerY + b.top;
                    if (inside) continue;
                    Color px;
                    if (window->GetPixelColor(x, y, px) && IsRingPixel(px)) ++count;
                }
            }
        }
        return count;
    };
    TEST("tab bar: the ring keeps a margin from every part of the block",
         tabsBottom > 0.0f && intrusions(LeftX, boxesFor(tabsBottom, false)) == 0);
    TEST("dropdown: the ring keeps a margin from every part of the block",
         dropBottom > 0.0f && intrusions(RightX, boxesFor(dropBottom, true)) == 0);
    int ringPixelsAbove = 0;
    for (int x = static_cast<int>(LeftX + pad); x < static_cast<int>(LeftX + pad + pairSpan); ++x) {
        Color px;
        if (window->GetPixelColor(x, static_cast<int>(PickerY + tabsBottom - pairSpan - 30), px) && IsRingPixel(px))
            ++ringPixelsAbove;
    }
    TEST("the ring is drawn just above the swatches", ringPixelsAbove > 0);

    std::cerr << "========================================" << std::endl;
    std::cerr << "Tests: " << testCount << ", failed: " << failCount << std::endl;
    return failCount == 0 ? 0 : 1;
}
