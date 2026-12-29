// Tests/ColorPickerTransparentTileTest.cpp
// The colour picker's transparent tile: the small tile in the bottom-left
// corner between the foreground and background swatches. A left (Select)
// click makes the foreground transparent, a right (Adjust) click the
// background; only the alpha goes to 0, the colour is kept. A
// foreground-only picker (SetShowBackgroundColor(false)) has the tile too,
// and both buttons make its one colour transparent. A picker without the
// alpha channel (SetShowAlpha(false)) has no tile: nothing is drawn there and
// a click there changes nothing. Its hex field shows and takes no alpha either.
//
// The tile's geometry is not public, so the test finds it: it probes the
// left edge of the picker for the point a left click turns the foreground
// transparent, restoring both colours after every probe.
//
// It doubles as a screenshot fixture: set ULTRACANVAS_SCREENSHOT_DIR to a
// directory and it writes the window there as color-picker-transparent-tile.ppm
// (the picker with both colours opaque) for a human to look at.
//
// Every event goes through the application's own dispatch, as the backend
// delivers it. Opens a real window, so it runs under Xvfb (xvfb-run -a) and
// skips itself without a DISPLAY.
// Version: 1.1.0 - no tile and no alpha digits in the hex field while the alpha channel is hidden
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasColorPicker.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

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

constexpr float PickerX = 20.0f, PickerY = 20.0f, PickerW = 290.0f;

const Color Fg(0x20, 0x80, 0xC0, 0xFF);
const Color Bg(0xE0, 0x40, 0x10, 0xFF);

void Send(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindow>& window,
          UCEventType type, float localX, float localY, UCMouseButton button) {
    UCEvent e;
    e.type = type;
    e.button = button;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    const Point2Di p(static_cast<int>(std::lround(PickerX + localX)),
                     static_cast<int>(std::lround(PickerY + localY)));
    e.pointerWindow = p;
    e.pointer = p;
    app.DispatchEvent(e);
}

// The window as a binary PPM: no library needed to write it.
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

bool SameRgb(const Color& a, const Color& b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Colour Picker Transparent Tile Suite"  << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("ColorPickerTransparentTileTest"))
        SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "ColorPickerTransparentTileTest";
    cfg.width = 340;
    cfg.height = 560;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    const float pickerH = CreateColorPicker("probe", 0, 0, PickerW, 470)
                              ->PreferredHeightForWidth(PickerW);
    auto picker = CreateColorPicker("picker", Fg, PickerX, PickerY, PickerW, pickerH);
    picker->SetBackgroundColor(Bg);
    window->AddChild(picker);
    DisplayTest::Frame(window, {picker});

    if (const char* shotDir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR")) {
        for (int frame = 0; frame < 3; ++frame) DisplayTest::Frame(window, {picker});
        std::string path = std::string(shotDir) + "/color-picker-transparent-tile.ppm";
        std::cerr << (WritePpm(window, cfg.width, cfg.height, path) ? "   wrote " : "   could not write ")
                  << path << std::endl;
    }

    Color reportedFg, reportedBg;
    int fgReports = 0, bgReports = 0;
    picker->onColorChanged = [&](const Color& c) { reportedFg = c; ++fgReports; };
    picker->onBackgroundChanged = [&](const Color& c) { reportedBg = c; ++bgReports; };

    auto click = [&](float x, float y, UCMouseButton b) {
        Send(app, window, UCEventType::MouseDown, x, y, b);
        Send(app, window, UCEventType::MouseUp, x, y, b);
    };
    // The picker keeps the foreground as HSV, so it reads back a step off
    // the RGB it was given: compare against what it holds after the reset.
    Color heldFg, heldBg;
    auto reset = [&]() {
        picker->SetColor(Fg, false);
        picker->SetBackgroundColor(Bg, false);
        heldFg = picker->GetForegroundColor();
        heldBg = picker->GetBackgroundColor();
        fgReports = bgReports = 0;
    };

    // ----- Find the tile: a left click there leaves the foreground's colour
    // with alpha 0 and the background alone -----
    float tileX = -1.0f, tileY = -1.0f;
    for (float y = 2.0f; y < pickerH && tileX < 0.0f; y += 2.0f) {
        for (float x = 2.0f; x < 40.0f; x += 2.0f) {
            reset();
            click(x, y, UCMouseButton::Left);
            const Color fg = picker->GetForegroundColor();
            if (fg.a == 0 && SameRgb(fg, heldFg) && picker->GetBackgroundColor() == heldBg) {
                tileX = x; tileY = y;
                break;
            }
        }
    }
    TEST("a tile on the picker's left edge makes the foreground transparent", tileX >= 0.0f);
    if (tileX < 0.0f) {
        std::cerr << "Tests: " << testCount << ", failed: " << failCount << std::endl;
        return 1;
    }
    // Probe its middle, not the first edge pixel found.
    tileX += 3.0f; tileY += 3.0f;

    reset();
    click(tileX, tileY, UCMouseButton::Left);
    TEST("left click: foreground alpha 0, colour kept",
         picker->GetForegroundColor().a == 0 && SameRgb(picker->GetForegroundColor(), heldFg));
    TEST("left click: background untouched", picker->GetBackgroundColor() == heldBg);
    TEST("left click: onColorChanged reports the transparent foreground",
         fgReports > 0 && reportedFg.a == 0 && SameRgb(reportedFg, heldFg));

    reset();
    click(tileX, tileY, UCMouseButton::Right);
    TEST("right click: background alpha 0, colour kept",
         picker->GetBackgroundColor().a == 0 && SameRgb(picker->GetBackgroundColor(), heldBg));
    TEST("right click: foreground untouched", picker->GetForegroundColor() == heldFg);
    TEST("right click: onBackgroundChanged reports the transparent background",
         bgReports > 0 && reportedBg.a == 0 && SameRgb(reportedBg, heldBg));

    // ----- Foreground-only picker: both buttons edit the one colour -----
    picker->SetShowBackgroundColor(false);
    DisplayTest::Frame(window, {picker});
    reset();
    click(tileX, tileY, UCMouseButton::Right);
    TEST("foreground-only: right click makes the foreground transparent",
         picker->GetForegroundColor().a == 0 && SameRgb(picker->GetForegroundColor(), heldFg));
    TEST("foreground-only: background untouched", picker->GetBackgroundColor() == heldBg);

    // ----- No alpha channel: no tile, drawn or clicked -----
    // Whether the tile's place shows more than the one surface colour.
    auto tileDrawn = [&]() {
        DisplayTest::Frame(window, {picker});
        const int cx = static_cast<int>(std::lround(PickerX + tileX));
        const int cy = static_cast<int>(std::lround(PickerY + tileY));
        Color first = Colors::Black;
        window->GetPixelColor(cx - 3, cy - 3, first);
        for (int dy = -3; dy <= 3; ++dy) {
            for (int dx = -3; dx <= 3; ++dx) {
                Color px = Colors::Black;
                window->GetPixelColor(cx + dx, cy + dy, px);
                if (!SameRgb(px, first)) return true;
            }
        }
        return false;
    };
    for (const bool pair : {false, true}) {
        const std::string which = pair ? "swatch pair" : "foreground-only";
        picker->SetShowBackgroundColor(pair);
        picker->SetShowAlpha(true);
        reset();
        TEST(which + ", alpha shown: the tile is drawn", tileDrawn());
        picker->SetShowAlpha(false);
        reset();
        TEST(which + ", alpha hidden: no tile is drawn", !tileDrawn());
        click(tileX, tileY, UCMouseButton::Left);
        click(tileX, tileY, UCMouseButton::Right);
        TEST(which + ", alpha hidden: a click where it was changes neither colour",
             picker->GetForegroundColor() == heldFg && picker->GetBackgroundColor() == heldBg);
        TEST(which + ", alpha hidden: ... and reports none", fgReports == 0 && bgReports == 0);
    }
    picker->SetShowAlpha(true);
    DisplayTest::Frame(window, {picker});
    reset();
    click(tileX, tileY, UCMouseButton::Left);
    TEST("alpha shown again: the tile is back", picker->GetForegroundColor().a == 0);

    // ----- The hex field: its editor is a child of the picker while it is open -----
    auto hexEditor = [&]() {
        return dynamic_cast<UltraCanvasTextInput*>(picker->FindChildById("picker-edit"));
    };
    auto pressKey = [&](UCKeys key) {
        UCEvent e;
        e.type = UCEventType::KeyDown;
        e.virtualKey = key;
        e.targetWindow = window;
        e.nativeWindowHandle = window->GetNativeHandle();
        app.DispatchEvent(e);
    };
    reset();
    float hexX = -1.0f, hexY = -1.0f;
    for (float y = tileY - 60.0f; y < pickerH && hexX < 0.0f; y += 6.0f) {
        click(PickerW - 40.0f, y, UCMouseButton::Left);
        if (hexEditor() && hexEditor()->GetText().rfind('#', 0) == 0) { hexX = PickerW - 40.0f; hexY = y; }
        if (hexEditor()) pressKey(UCKeys::Escape);
    }
    TEST("the hex field opens its editor on a click", hexX >= 0.0f && !hexEditor());
    // What the field shows for the colour, and the colour after typing a code.
    auto shownCode = [&](const Color& c) {
        picker->SetColor(c, false);
        click(hexX, hexY, UCMouseButton::Left);
        const std::string text = hexEditor() ? hexEditor()->GetText() : std::string("(no editor)");
        pressKey(UCKeys::Escape);
        return text;
    };
    auto typeCode = [&](const Color& before, const std::string& code) {
        picker->SetColor(before, false);
        click(hexX, hexY, UCMouseButton::Left);
        if (hexEditor()) hexEditor()->SetText(code);
        pressKey(UCKeys::Return);
        return picker->GetForegroundColor();
    };
    const Color red(255, 0, 0, 255), halfRed(255, 0, 0, 128);
    picker->SetShowAlpha(true);
    TEST("alpha shown: the hex field has eight digits", shownCode(halfRed) == "#FF000080");
    TEST("alpha shown: an eight-digit code sets the alpha", typeCode(red, "#0000FF40") == Color(0, 0, 255, 64));
    TEST("alpha shown: a six-digit code keeps the alpha", typeCode(halfRed, "#0000FF") == Color(0, 0, 255, 128));
    picker->SetShowAlpha(false);
    TEST("alpha hidden: the hex field has six digits", shownCode(red) == "#FF0000");
    TEST("alpha hidden: a six-digit code sets the colour", typeCode(red, "#0000FF") == Color(0, 0, 255, 255));
    TEST("alpha hidden: a three-digit code sets the colour", typeCode(red, "#0F0") == Color(0, 255, 0, 255));
    TEST("alpha hidden: an eight-digit code gives its colour alone", typeCode(red, "#0000FF00") == Color(0, 0, 255, 255));

    std::cerr << "========================================" << std::endl;
    std::cerr << "Tests: " << testCount << ", failed: " << failCount << std::endl;
    return failCount == 0 ? 0 : 1;
}
