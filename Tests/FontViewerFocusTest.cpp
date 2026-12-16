// Tests/FontViewerFocusTest.cpp
// A click on UltraCanvasFontViewer's glyph grid takes the keyboard focus.
//
// The press selected the glyph but left the focus where it was - on a button
// beside the viewer, say - so the arrows went to that button and the grid
// could not be driven from the keyboard until Tab reached it. UltraCharMap
// worked around it in its own subclass. Now a press anywhere in the grid
// takes the focus, as a list view's does; a press on the info bar does not.
//
// Every event goes through the application's own dispatch. Opens a real
// window, so it runs under Xvfb (xvfb-run -a) and skips itself without a
// DISPLAY - unless ULTRACANVAS_TEST_DISPLAY_REQUIRED=1, where that fails.
// Version: 1.0.0
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasFontViewer.h"
#include "UltraCanvasWindow.h"

#include <cstdlib>
#include <filesystem>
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

// ULTRACANVAS_TEST_DISPLAY_REQUIRED=1 (CI's virtual-display step) makes a
// skip a failure: there it would pass for a run.
#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                   \
            std::cerr << "FAIL: a display was required, and " << reason << std::endl; \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

void Mouse(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindow>& window,
           UCEventType type, int x, int y) {
    UCEvent e;
    e.type = type;
    e.button = UCMouseButton::Left;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    e.pointerWindow = Point2Di(x, y);
    e.pointer = e.pointerWindow;
    app.DispatchEvent(e);
}

void Click(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindow>& window,
           int x, int y) {
    Mouse(app, window, UCEventType::MouseDown, x, y);
    Mouse(app, window, UCEventType::MouseUp, x, y);
}

void Key(UltraCanvasApplication& app, const std::shared_ptr<UltraCanvasWindow>& window,
         UCKeys key) {
    UCEvent e;
    e.type = UCEventType::KeyDown;
    e.virtualKey = key;
    e.targetWindow = window;
    e.nativeWindowHandle = window->GetNativeHandle();
    app.DispatchEvent(e);
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Font Viewer Focus Suite"               << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    const std::filesystem::path font = std::filesystem::path(UC_MEDIA_DIR) / "fonts" / "Ubuntu-R.ttf";
    if (!std::filesystem::exists(font)) {
        std::cerr << "FAIL: the bundled font is missing: " << font.string() << std::endl;
        return 1;
    }

    UltraCanvasApplication app;
    if (!app.Initialize("FontViewerFocusTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "FontViewerFocusTest";
    cfg.width = 640;
    cfg.height = 420;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();
    DisplayTest::ActivateWindow(app, window);

    // The viewer at the window's origin, so a window point is a viewer point.
    auto viewer = CreateFontViewer("viewer", 0, 0, 500, 400);
    auto button = CreateButton("other", 520, 20, 100, 24, "Other");
    window->AddChild(viewer);
    window->AddChild(button);
    TEST("the font loads", viewer->LoadFont(font.string()));
    DisplayTest::Frame(window, {viewer, button});

    // ----- A click on a glyph -----
    TEST("the button can hold the focus", DisplayTest::FocusElement(app, window, button));
    const int cell = viewer->GetCellSize();
    const Rect2Di second = viewer->GetCellRect(1);
    Click(app, window, second.x + cell / 2, second.y + cell / 2);
    TEST("a click on a glyph selects it", viewer->GetSelectedEntry() == 1);
    TEST("and gives the viewer the keyboard focus", viewer->IsFocused());
    TEST("taking it from the button", !button->IsFocused());

    // ----- The keys now reach the grid -----
    Key(app, window, UCKeys::Right);
    TEST("Right after the click moves the selection", viewer->GetSelectedEntry() == 2);
    Key(app, window, UCKeys::Home);
    TEST("Home goes to the first glyph", viewer->GetSelectedEntry() == 0);

    // ----- A double click: focus and activation -----
    button->SetFocus(true);
    TEST("the button has the focus back", button->IsFocused() && !viewer->IsFocused());
    size_t activated = UltraCanvasFontViewer::NoEntry;
    viewer->onGlyphActivated = [&activated](size_t entry) { activated = entry; };
    const Rect2Di third = viewer->GetCellRect(2);
    Mouse(app, window, UCEventType::MouseDoubleClick, third.x + cell / 2, third.y + cell / 2);
    TEST("a double click activates the glyph", activated == 2);
    TEST("and takes the focus", viewer->IsFocused());

    // ----- Between two cells: no glyph, still the grid -----
    button->SetFocus(true);
    const Rect2Di first = viewer->GetCellRect(0);
    const int gapX = first.x + cell;   // the first pixel past the first cell
    const size_t before = viewer->GetSelectedEntry();
    if (second.x > gapX) {
        Click(app, window, gapX, first.y + cell / 2);
        TEST("a click between two cells selects nothing new", viewer->GetSelectedEntry() == before);
        TEST("but the grid takes the focus", viewer->IsFocused());
    }

    // ----- The info bar under the grid is not the grid -----
    button->SetFocus(true);
    Click(app, window, 250, 400 - 4);
    TEST("a click on the info bar leaves the focus alone", button->IsFocused() && !viewer->IsFocused());

    std::cerr << "========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
}
