// Tests/ScreenPictureTest.cpp
// A screen as every chooser shows it (UltraCanvasScreenPicture): which shape
// it is drawn as, what it is called - two monitors of one model told apart by
// their connection - its size, resolution and DPI in words, and the picture:
// the height it promises, what the screen shows given its room, a caption's
// text safe in the SVG. No display.
// Version: 0.1.0
// Author: UltraCanvas Framework
#include "UltraCanvasScreenPicture.h"

#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  ok   " : "  FAIL ") << what << "\n";
    if (!condition) ++g_failures;
}

DesktopScreenInfo Monitor(const std::string& model, const std::string& connection, int width, int height,
                          int widthMillimetres = 0, int heightMillimetres = 0) {
    DesktopScreenInfo screen;
    screen.width = screen.pixelWidth = width;
    screen.height = screen.pixelHeight = height;
    screen.model = model;
    screen.name = connection;
    screen.widthMillimetres = widthMillimetres;
    screen.heightMillimetres = heightMillimetres;
    return screen;
}

bool Has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

void TestShapes() {
    DesktopScreenInfo screen = Monitor("DELL U2720Q", "HDMI-1", 3840, 2160);
    Check(ScreenPicture::ShapeOf(screen, ComputerForm::Laptop) == ScreenShape::Monitor,
          "a monitor on a cable is a monitor, also on a laptop");
    screen.builtIn = true;
    Check(ScreenPicture::ShapeOf(screen, ComputerForm::Laptop) == ScreenShape::Laptop, "a laptop's own screen");
    Check(ScreenPicture::ShapeOf(screen, ComputerForm::Tablet) == ScreenShape::Tablet, "a tablet's own screen");
    Check(ScreenPicture::ShapeOf(screen, ComputerForm::AllInOne) == ScreenShape::Monitor,
          "an all-in-one's screen stands as a monitor does");
    Check(ScreenPicture::ShapeOf(screen, ComputerForm::Unknown) == ScreenShape::Laptop,
          "a built-in screen of a computer that does not say what it is: a laptop's");
}

void TestNames() {
    const DesktopScreenInfo dell = Monitor("DELL U2720Q", "HDMI-1", 3840, 2160, 597, 336);
    DesktopScreenInfo twin = dell;
    twin.name = "DP-2";
    Check(ScreenPicture::TitleOf(dell).full == "DELL U2720Q", "a monitor by its own name");
    Check(ScreenPicture::TitleOf(Monitor("", "DP-3", 1920, 1080)).full == "DP-3",
          "a monitor that does not say: its connection");
    Check(ScreenPicture::TitleOf({dell, twin}, 0).full == "DELL U2720Q (HDMI-1)" &&
              ScreenPicture::TitleOf({dell, twin}, 1).shown == "DELL U2720Q (DP-2)",
          "two of one model carry their connection");
    Check(ScreenPicture::TitleOf({dell, Monitor("LG HDR 4K", "DP-2", 3840, 2160)}, 0).full == "DELL U2720Q",
          "two different ones do not");
    Check(ScreenPicture::TitleOf({dell}, 4).full.empty(), "no such screen: no name");
}

void TestMeasures() {
    DesktopScreenInfo dell = Monitor("DELL U2720Q", "HDMI-1", 3840, 2160, 597, 336);
    Check(ScreenPicture::MeasuresOf(dell) == "27″, 3840 × 2160, 163 DPI",
          "size, resolution, DPI: " + ScreenPicture::MeasuresOf(dell));
    Check(ScreenPicture::MeasuresOf(dell, false) == "27″, 3840 × 2160", "without the DPI");
    Check(ScreenPicture::MeasuresOf(Monitor("", "", 1920, 1200, 288, 180)) == "13.4″, 1920 × 1200, 169 DPI",
          "a laptop's panel with its decimal: " + ScreenPicture::MeasuresOf(Monitor("", "", 1920, 1200, 288, 180)));
    Check(ScreenPicture::MeasuresOf(Monitor("", "", 1280, 800)) == "1280 × 800",
          "a screen that does not say how large it is: the resolution alone");
    const DesktopScreenInfo other = Monitor("", "", 1280, 800);
    dell.primary = true;
    Check(ScreenPicture::LineOf({dell, other}, 0, 1) ==
              "Screen 1 (main screen) - DELL U2720Q, 27″, 3840 × 2160, 163 DPI",
          "in a line: " + ScreenPicture::LineOf({dell, other}, 0, 1));
    Check(ScreenPicture::LineOf({dell, other}, 0, 1, true) == "Screen 1 (main screen) - DELL U2720Q, 27″, 3840 × 2160",
          "in a menu's line: " + ScreenPicture::LineOf({dell, other}, 0, 1, true));
    Check(ScreenPicture::LineOf({dell, other}, 1, 2) == "Screen 2 - 1280 × 800",
          "a screen without a name: " + ScreenPicture::LineOf({dell, other}, 1, 2));
}

void TestPicture() {
    for (const ScreenShape shape : {ScreenShape::Monitor, ScreenShape::Laptop, ScreenShape::Tablet}) {
        for (const int height : {22, 90, 400}) {
            const int stand = ScreenPicture::StandHeight(shape, height);
            Size2Di shown;
            const std::string svg = ScreenPicture::Svg(shape, height * 16 / 9, height, [&shown](const Size2Di& screen) {
                shown = screen;
                return std::string("<g id=\"shown\"/>");
            });
            const std::string what = " (shape " + std::to_string(static_cast<int>(shape)) + ", " +
                                     std::to_string(height) + " high)";
            Check(stand >= 0 && stand <= ScreenPicture::kTallestStand, "a stand within its limit" + what);
            Check((stand == 0) == (shape == ScreenShape::Tablet), "only a tablet has nothing under it" + what);
            Check(Has(svg, "height=\"" + std::to_string(height + stand) + "\""), "as high as it says" + what);
            Check(shown.width > 0 && shown.height > 0 && shown.width < height * 16 / 9 && shown.height < height,
                  "the screen lies inside its case" + what);
            Check(Has(svg, "<g id=\"shown\"/>"), "it shows what it was given" + what);
        }
    }
    Check(Has(ScreenPicture::Svg(ScreenShape::Monitor, 160, 90), "url(#w)"), "nothing given: the wallpaper");

    const std::string caption = ScreenPicture::Caption(Rect2Di(0, 0, 300, 160), "2", "A & B <4K>");
    Check(Has(caption, ">2</text>"), "the number");
    Check(Has(caption, "A &amp; B &lt;4K&gt;"), "a name is text, not markup");
    Check(!Has(ScreenPicture::Caption(Rect2Di(0, 0, 40, 22), "2", "DELL"), "DELL"),
          "no name where it could not be read");

    ClipboardDib::RgbaImage image;
    Check(ScreenPicture::Capture(Size2Di(100, 60), image).empty(), "no capture: nothing");
    image.width = 2;
    image.height = 2;
    image.pixels.assign(2 * 2 * 4, 255);
    Check(Has(ScreenPicture::Capture(Size2Di(100, 60), image), "data:image/png;base64,"), "a capture inside the picture");
}

} // namespace

int main() {
    std::cout << "ScreenPictureTest\n";
    TestShapes();
    TestNames();
    TestMeasures();
    TestPicture();
    std::cout << (g_failures == 0 ? "All passed\n" : std::to_string(g_failures) + " failed\n");
    return g_failures == 0 ? 0 : 1;
}
