// Tests/TextAreaMarkerTest.cpp
// Error and warning markers in a real UltraCanvasTextArea, read back from the
// window:
//   - AddErrorMarker / AddWarningMarker draw a line under the text and a bar
//     beside the line number (they were only kept, never drawn);
//   - an error covers a warning on the same line, both messages are told;
//   - an empty line shows its marker, one out of view or past the end nothing;
//   - the message is found at the line and in the gutter, and shown as a
//     tooltip while the pointer is there;
//   - ClearMarkers takes all of it away.
//
// The two are painted in pure, opaque colours so a pixel says which it is.
// Runs headless under Xvfb; skips when there is no display.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasWindow.h"
#include "DisplayRequired.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>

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

const Color kError(255, 0, 0);
const Color kWarning(0, 0, 255);
const int kWidth = 580;
const int kHeight = 300;

// The pixels of each colour: at the very left (the bar) and in the text, and
// how far down and right those in the text reach.
struct Counts {
    int errorBar = 0, warningBar = 0, errorText = 0, warningText = 0;
    int errorTop = kHeight, errorBottom = -1, errorLeft = kWidth;
    bool Nothing() const { return errorBar + warningBar + errorText + warningText == 0; }
};

bool Near(const Color& px, const Color& c) {
    auto close = [](uint8_t a, uint8_t b) { return std::abs(int(a) - int(b)) <= 90; };
    return close(px.r, c.r) && close(px.g, c.g) && close(px.b, c.b);
}

Counts CountPixels(const std::shared_ptr<UltraCanvasWindow>& window,
                   const std::shared_ptr<UltraCanvasTextArea>& area) {
    area->RequestRedraw();
    window->UpdateAndRender();
    Counts n;
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            Color px;
            if (!window->GetPixelColor(x, y, px)) continue;
            const bool bar = x < 6;
            if (Near(px, kWarning)) (bar ? n.warningBar : n.warningText)++;
            if (!Near(px, kError)) continue;
            (bar ? n.errorBar : n.errorText)++;
            if (bar) continue;
            n.errorTop = std::min(n.errorTop, y);
            n.errorBottom = std::max(n.errorBottom, y);
            n.errorLeft = std::min(n.errorLeft, x);
        }
    }
    std::cerr << "   error: bar " << n.errorBar << ", text " << n.errorText
              << " (y " << n.errorTop << " to " << n.errorBottom << ", from x " << n.errorLeft
              << ") | warning: bar " << n.warningBar << ", text " << n.warningText << std::endl;
    return n;
}

} // namespace

int main() {
    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("TextAreaMarkerTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "TextAreaMarkerTest";
    cfg.width = 600;
    cfg.height = 320;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();

    auto area = std::make_shared<UltraCanvasTextArea>("Text", 0, 0, kWidth, kHeight);
    window->AddChild(area);
    area->SetShowLineNumbers(true);
    area->SetHighlightCurrentLine(false);
    area->SetHighlightSyntax(false);
    area->SetFontSize(20);
    TextAreaStyle& style = area->GetStyle();
    style.errorMarkerColor = kError;
    style.warningMarkerColor = kWarning;
    style.fontColor = Color(0, 0, 0);

    area->SetText("first\nsecond line\n\n        indented\nlast");
    TEST("Nothing is marked to begin with", CountPixels(window, area).Nothing());

    std::cerr << "\n--- An error ---" << std::endl;
    area->AddErrorMarker(1, "is not defined");
    const Counts error = CountPixels(window, area);
    TEST("It has a line under its text", error.errorText > 60);
    TEST("and a bar beside its number", error.errorBar > 30);
    TEST("and is no warning", error.warningBar + error.warningText == 0);
    TEST("The line is one line high at most", error.errorBottom - error.errorTop < 8);

    // Where the marked line is: the wave is at its foot.
    const int second = error.errorBottom - 8;
    std::cerr << "\n--- Its message ---" << std::endl;
    TEST("is found at the text", area->GetMarkerMessageAt(error.errorLeft + 5, second) == "is not defined");
    TEST("and beside the number", area->GetMarkerMessageAt(2, second) == "is not defined");
    TEST("not on the line above", area->GetMarkerMessageAt(error.errorLeft + 5, 6).empty());
    TEST("nor outside the element", area->GetMarkerMessageAt(-3, second).empty()
         && area->GetMarkerMessageAt(kWidth - 3, second).empty() && area->GetMarkerMessageAt(20, kHeight + 40).empty());

    UltraCanvasTooltipManager::HideTooltipImmediately();
    UCEvent move;
    move.type = UCEventType::MouseMove;
    move.pointer = Point2Di(error.errorLeft + 5, second);
    move.pointerWindow = move.pointer;
    area->OnEvent(move);
    TEST("It is the tooltip under the pointer",
         (UltraCanvasTooltipManager::IsVisible() || UltraCanvasTooltipManager::IsPending())
         && UltraCanvasTooltipManager::GetCurrentText() == "is not defined");
    move.pointer = Point2Di(error.errorLeft + 5, 6);
    move.pointerWindow = move.pointer;
    area->OnEvent(move);
    TEST("which goes when the pointer leaves the line", !UltraCanvasTooltipManager::IsPending());

    std::cerr << "\n--- A warning, and one on the line of the error ---" << std::endl;
    area->AddWarningMarker(4, "never used");
    const Counts both = CountPixels(window, area);
    TEST("A warning has its own colour", both.warningText > 20 && both.warningBar > 30);
    TEST("and leaves the error as it was", both.errorText == error.errorText && both.errorBar == error.errorBar);
    area->AddWarningMarker(1, "a second thing");
    const Counts covered = CountPixels(window, area);
    TEST("On one line the error is what shows", covered.errorText == error.errorText && covered.warningText == both.warningText);
    TEST("and both are told", area->GetMarkerMessageAt(2, second) == "is not defined\na second thing");

    std::cerr << "\n--- Cleared ---" << std::endl;
    area->ClearMarkers();
    TEST("Nothing is left of them", CountPixels(window, area).Nothing());
    TEST("nor a message", area->GetMarkerMessageAt(2, second).empty());

    std::cerr << "\n--- An indented line, an empty one, none ---" << std::endl;
    area->AddErrorMarker(3, "");
    const Counts indented = CountPixels(window, area);
    TEST("The indentation is not underlined", indented.errorText > 40 && indented.errorLeft > error.errorLeft + 20);
    area->ClearMarkers();
    area->AddErrorMarker(2, "ends too early");
    const Counts empty = CountPixels(window, area);
    TEST("An empty line shows its error", empty.errorText > 5 && empty.errorBar > 30);
    area->ClearMarkers();
    area->AddErrorMarker(99, "past the end");
    area->AddErrorMarker(-1, "before the start");
    TEST("A line there is not shows nothing", CountPixels(window, area).Nothing());

    std::cerr << "\n--- Out of view ---" << std::endl;
    std::string longText;
    for (int i = 0; i < 200; ++i) longText += "filler line\n";
    area->ClearMarkers();
    area->SetText(longText);
    area->AddErrorMarker(150, "far below");
    TEST("A line below the view shows nothing", CountPixels(window, area).Nothing());
    area->GoToLine(150);
    TEST("until it is scrolled to", CountPixels(window, area).errorText > 40);

    std::cerr << "\n" << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
