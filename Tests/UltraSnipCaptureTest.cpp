// Tests/UltraSnipCaptureTest.cpp
// UltraSnip's arithmetic and pixels without a display: the rectangle from a
// drag's two corners, a rectangle clipped to the screen, the crop of a BGRx
// screen capture (with an origin, as a Windows virtual screen has) into
// straight RGBA, the topmost window under a point, where the recording bar
// goes, the elapsed-time words, and a file written whole under its UTF-8 name.
// Version: 0.1.4 - ScreenIndexAt, KeepInRect, PlaceSizeLabel: a drag kept to one monitor, its
//                  size label on that monitor
// Version: 0.1.3 - ScreensInShot, ShrinkToFit
// Version: 0.1.2 - ToWindowUnits
// Version: 0.1.1 - SnipFilePath
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "../Apps/UltraSnip/ui/UltraSnipCapture.h"

#include "UltraCanvasPathUtf8.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraSnip;

namespace {
int g_failures = 0;

void Check(bool condition, const char* what) {
    std::printf("  %s  %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition) ++g_failures;
}
} // namespace

int main() {
    // ---- the rectangle from a drag ----
    {
        const Rect2Di r = RectBetween(Point2Di(10, 20), Point2Di(5, 30));
        Check(r.x == 5 && r.y == 20 && r.width == 6 && r.height == 11, "RectBetween: either way round, both corners inside");
        const Rect2Di one = RectBetween(Point2Di(7, 7), Point2Di(7, 7));
        Check(one.width == 1 && one.height == 1, "RectBetween: a click is one pixel");
    }
    // ---- clipping ----
    {
        const Rect2Di screen(0, 0, 100, 50);
        const Rect2Di in = ClipRect(Rect2Di(-10, 40, 30, 30), screen);
        Check(in.x == 0 && in.y == 40 && in.width == 20 && in.height == 10, "ClipRect: cut to the screen");
        const Rect2Di off = ClipRect(Rect2Di(200, 200, 10, 10), screen);
        Check(off.width == 0 && off.height == 0, "ClipRect: off the screen is empty");
    }
    // ---- the crop of a capture ----
    {
        DesktopScreenImage shot;
        shot.x = -100;              // a monitor left of the primary
        shot.y = 0;
        shot.width = 8;
        shot.height = 4;
        shot.stride = 8 * 4 + 16;   // padded rows
        shot.pixels.assign(static_cast<size_t>(shot.stride) * shot.height, 0);
        for (int y = 0; y < shot.height; ++y)
            for (int x = 0; x < shot.width; ++x) {
                uint8_t* p = shot.pixels.data() + y * shot.stride + x * 4;
                p[0] = static_cast<uint8_t>(10 + x);   // B
                p[1] = static_cast<uint8_t>(100 + y);  // G
                p[2] = 200;                            // R
                p[3] = 0;                              // unused
            }
        ClipboardDib::RgbaImage out;
        Rect2Di taken;
        Check(CropToRgba(shot, Rect2Di(-98, 1, 3, 2), out, &taken), "CropToRgba: inside the shot");
        Check(out.width == 3 && out.height == 2 && taken.x == -98 && taken.y == 1, "CropToRgba: the size and place asked");
        Check(out.pixels.size() == 3 * 2 * 4, "CropToRgba: RGBA bytes");
        // the first pixel is shot (2,1): B 12, G 101, R 200
        Check(out.pixels[0] == 200 && out.pixels[1] == 101 && out.pixels[2] == 12 && out.pixels[3] == 255,
              "CropToRgba: B G R x becomes R G B A, opaque");
        // the last pixel is shot (4,2)
        const size_t last = (2 * 3 - 1) * 4;
        Check(out.pixels[last] == 200 && out.pixels[last + 1] == 102 && out.pixels[last + 2] == 14,
              "CropToRgba: the last pixel is the right one");
        Check(CropToRgba(shot, Rect2Di(-104, -2, 6, 4), out, &taken) && taken.x == -100 && taken.y == 0 &&
                  out.width == 2 && out.height == 2,
              "CropToRgba: an area over the edge is clipped");
        Check(!CropToRgba(shot, Rect2Di(50, 50, 5, 5), out), "CropToRgba: an area outside is refused");
        DesktopScreenImage empty;
        Check(!CropToRgba(empty, Rect2Di(0, 0, 5, 5), out), "CropToRgba: no shot, no crop");
    }
    // ---- the window under a point ----
    {
        std::vector<SnipWindowBounds> windows(3);
        windows[0].bounds = Rect2Di(0, 0, 100, 100);       // the bottom one
        windows[1].bounds = Rect2Di(50, 50, 100, 100);
        windows[2].bounds = Rect2Di(300, 300, 0, 0);       // gone: no size
        Check(TopmostWindowAt(windows, Point2Di(60, 60)) == 1, "TopmostWindowAt: the one on top wins");
        Check(TopmostWindowAt(windows, Point2Di(10, 10)) == 0, "TopmostWindowAt: the bottom one where it shows alone");
        Check(TopmostWindowAt(windows, Point2Di(300, 300)) == -1, "TopmostWindowAt: a sizeless window is not under anything");
        Check(TopmostWindowAt(windows, Point2Di(149, 149)) == 1 && TopmostWindowAt(windows, Point2Di(150, 150)) == -1,
              "TopmostWindowAt: the far edge is outside");
    }
    // ---- the recording bar ----
    {
        const Rect2Di screen(0, 0, 1000, 800);
        Rect2Di bar = PlaceBarOutside(Rect2Di(200, 300, 400, 200), screen, 280, 44, 12);
        Check(bar.x == 260 && bar.y == 244 && bar.width == 280 && bar.height == 44, "PlaceBarOutside: centred above with the gap");
        bar = PlaceBarOutside(Rect2Di(200, 10, 400, 200), screen, 280, 44, 12);
        Check(bar.y == 222, "PlaceBarOutside: below when there is no room above");
        bar = PlaceBarOutside(Rect2Di(0, 0, 1000, 800), screen, 280, 44, 12);
        Check(bar.y == 12 && bar.x == 360, "PlaceBarOutside: at the top when the area is the whole screen");
        bar = PlaceBarOutside(Rect2Di(-500, 300, 100, 100), screen, 280, 44, 12);
        Check(bar.x == 0, "PlaceBarOutside: never left of the screen");
        bar = PlaceBarOutside(Rect2Di(900, 300, 400, 100), screen, 280, 44, 12);
        Check(bar.x == 720, "PlaceBarOutside: never right of the screen");
        // The capture's pixels in the units a window is placed in
        Rect2Di units = ToWindowUnits(Rect2Di(200, 300, 400, 200), 1.0f);
        Check(units.x == 200 && units.y == 300 && units.width == 400 && units.height == 200,
              "ToWindowUnits: pixels stay pixels at a scale of 1");
        units = ToWindowUnits(Rect2Di(3840, -200, 801, 600), 2.0f);
        Check(units.x == 1920 && units.y == -100 && units.width == 401 && units.height == 300,
              "ToWindowUnits: a Retina display's pixels are halved into points, a display beside or above the main one too");
        units = ToWindowUnits(Rect2Di(10, 20, 30, 40), 0.0f);
        Check(units.x == 10 && units.width == 30, "ToWindowUnits: no scale counts as 1");
        // A second display right of the main one, at twice its points: the bar beside an area on it
        bar = PlaceBarOutside(ToWindowUnits(Rect2Di(3200, 400, 800, 400), 2.0f),
                              ToWindowUnits(Rect2Di(2880, 0, 3840, 2160), 2.0f), 280, 44, 12);
        Check(bar.x == 1660 && bar.y == 144, "PlaceBarOutside: above an area on a second display, in points");
    }
    // ---- the file of a new snip ----
    {
        const std::string base = "/home/erika/Pictures/Screenshots/Screenshot 2026-11-01 18.11.22.png";
        Check(SnipFilePath(base, "", "jxl") == "/home/erika/Pictures/Screenshots/Screenshot 2026-11-01 18.11.22.jxl",
              "SnipFilePath: the type replaced, the folder kept");
        Check(SnipFilePath(base, "", ".webp").size() == base.size() + 1, "SnipFilePath: a dotted extension works too");
        Check(SnipFilePath(base, "/tmp/\xE0\xB8\xA0\xE0\xB8\xB2\xE0\xB8\x9E", "avif") ==
                  "/tmp/\xE0\xB8\xA0\xE0\xB8\xB2\xE0\xB8\x9E/Screenshot 2026-11-01 18.11.22.avif",
              "SnipFilePath: another folder, in any script");
        Check(SnipFilePath(base, "", "") == base, "SnipFilePath: no type given keeps the default's");
    }
    // ---- words ----
    Check(FormatElapsed(0.0) == "0:00" && FormatElapsed(65.9) == "1:05" && FormatElapsed(3600 + 61) == "1:01:01",
          "FormatElapsed: m:ss and h:mm:ss");
    // ---- files ----
    {
        namespace fs = std::filesystem;
        const fs::path dir = fs::temp_directory_path() /
                             PathFromUtf8("ultrasnip-test-" + std::to_string(std::chrono::steady_clock::now()
                                                                                 .time_since_epoch()
                                                                                 .count()));
        const std::string file = PathToUtf8(dir / PathFromUtf8("\xE0\xB8\xA0\xE0\xB8\xB2\xE0\xB8\x9E \xF0\x9F\x93\xB7.bin"));
        std::string error;
        const std::vector<uint8_t> bytes = {1, 2, 3, 4, 5};
        Check(WriteFileBytes(file, bytes, error), "WriteFileBytes: written, the folder made first");
        std::error_code ec;
        Check(fs::file_size(PathFromUtf8(file), ec) == 5, "WriteFileBytes: five bytes under a Thai-and-emoji name");
        const std::string copy = PathToUtf8(dir / "copy" / "again.bin");
        Check(CopyFileTo(file, copy, error) && fs::file_size(PathFromUtf8(copy), ec) == 5, "CopyFileTo: copied into a new folder");
        Check(CopyFileTo(file, file, error), "CopyFileTo: onto itself is nothing to do");
        Check(!CopyFileTo(PathToUtf8(dir / "missing.bin"), copy, error) && !error.empty(), "CopyFileTo: a missing source says why");
        fs::remove_all(dir, ec);
    }

    // ---- the monitors of a whole-screen capture ----
    {
        auto info = [](int x, int y, int w, int h, int number = 0, float scale = 1.0f) {
            DesktopScreenInfo s;
            s.x = x; s.y = y; s.width = w; s.height = h; s.number = number; s.scale = scale;
            return s;
        };
        // Listed right one first, a monitor left of the primary (Windows' negative x)
        std::vector<SnipScreen> found = ScreensInShot({info(0, 0, 1920, 1080), info(-1280, 56, 1280, 1024)},
                                                      Rect2Di(-1280, 0, 3200, 1080));
        Check(found.size() == 2, "ScreensInShot: two monitors in a capture of both");
        Check(found.size() == 2 && found[0].pixels.x == -1280 && found[0].number == 1 && found[1].pixels.x == 0 &&
                  found[1].number == 2,
              "ScreensInShot: numbered 1, 2 left to right where the system gives no numbers");
        found = ScreensInShot({info(0, 0, 1920, 1080, 1), info(1920, 0, 1920, 1080, 2), info(-1920, 0, 1920, 1080, 3)},
                              Rect2Di(-1920, 0, 5760, 1080));
        Check(found.size() == 3 && found[0].number == 3 && found[1].number == 1 && found[2].number == 2,
              "ScreensInShot: the system's own numbers kept (Windows' display settings), left to right");
        found = ScreensInShot({info(0, 0, 1920, 1080, 2), info(1920, 0, 1920, 1080, 2)}, Rect2Di(0, 0, 3840, 1080));
        Check(found.size() == 2 && found[0].number == 1 && found[1].number == 2,
              "ScreensInShot: numbers repeated are not the system's: 1, 2 instead");
        found = ScreensInShot({info(0, 0, 1920, 1080), info(0, 0, 1920, 1080)}, Rect2Di(0, 0, 1920, 1080));
        Check(found.size() == 1, "ScreensInShot: a mirrored monitor counts once");
        DesktopScreenInfo dell = info(0, 0, 1920, 1080), panel = info(1920, 0, 1920, 1200);
        dell.model = "DELL P2419H";
        panel.builtIn = true;
        found = ScreensInShot({panel, dell}, Rect2Di(0, 0, 3840, 1200));
        Check(found.size() == 2 && found[0].monitor.model == "DELL P2419H" && found[1].monitor.builtIn,
              "ScreensInShot: each keeps which monitor it is, for the chooser's picture and name");
        // A Mac: the capture is one display in its own pixels
        found = ScreensInShot({info(0, 0, 1440, 900, 0, 2.0f), info(1440, 0, 1920, 1080, 0, 1.0f)},
                              Rect2Di(0, 0, 2880, 1800), 2.0f);
        Check(found.size() == 1 && found[0].pixels.width == 2880, "ScreensInShot: a capture of one display shows one");
        found = ScreensInShot({info(0, 0, 1920, 1080), info(1920, 0, 1920, 1200)}, Rect2Di(0, 0, 3840, 1080));
        Check(found.size() == 2 && found[1].pixels.height == 1080, "ScreensInShot: cut to the capture");
        Check(ScreensInShot({}, Rect2Di(0, 0, 100, 100)).empty(), "ScreensInShot: no monitors listed, none");
    }
    // ---- a picture made small ----
    {
        ClipboardDib::RgbaImage image;
        image.width = 4;
        image.height = 2;
        image.pixels.assign(4 * 2 * 4, 0);
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 4; ++x) {
                uint8_t* p = image.pixels.data() + (y * 4 + x) * 4;
                p[0] = x < 2 ? 200 : 0;
                p[1] = x < 2 ? 0 : 100;
                p[2] = 50;
                p[3] = 255;
            }
        const ClipboardDib::RgbaImage shrunk = ShrinkToFit(image, 2, 2);
        Check(shrunk.width == 2 && shrunk.height == 1 && shrunk.IsValid(), "ShrinkToFit: fits, proportions kept");
        Check(shrunk.IsValid() && shrunk.pixels[0] == 200 && shrunk.pixels[1] == 0 && shrunk.pixels[4] == 0 &&
                  shrunk.pixels[5] == 100 && shrunk.pixels[2] == 50 && shrunk.pixels[3] == 255,
              "ShrinkToFit: each pixel the average of those it covers");
        const ClipboardDib::RgbaImage same = ShrinkToFit(image, 10, 10);
        Check(same.width == 4 && same.height == 2, "ShrinkToFit: a picture that fits stays as it is");
        const ClipboardDib::RgbaImage tiny = ShrinkToFit(image, 1, 1);
        Check(tiny.width == 1 && tiny.height == 1, "ShrinkToFit: never smaller than one pixel");
    }

    // ---- a drag kept to one monitor ----
    {
        // Two monitors side by side, the right one shorter: a gap under it
        const std::vector<Rect2Di> screens{Rect2Di(0, 0, 1920, 1200), Rect2Di(1920, 0, 1920, 1080)};
        Check(ScreenArea::ScreenIndexAt(screens, Point2Di(100, 100)) == 0, "ScreenIndexAt: the left monitor");
        Check(ScreenArea::ScreenIndexAt(screens, Point2Di(1920, 0)) == 1, "ScreenIndexAt: the right one from its first column");
        Check(ScreenArea::ScreenIndexAt(screens, Point2Di(3000, 1150)) == 1,
              "ScreenIndexAt: in the gap under the shorter monitor, the nearest");
        Check(ScreenArea::ScreenIndexAt({}, Point2Di(0, 0)) == -1, "ScreenIndexAt: no monitors, none");
        const Point2Di kept = ScreenArea::KeepInRect(Point2Di(2500, 1300), screens[0]);
        Check(kept.x == 1919 && kept.y == 1199, "KeepInRect: a drag past the monitor stops at its last pixel");
        const Point2Di inside = ScreenArea::KeepInRect(Point2Di(50, 60), screens[0]);
        Check(inside.x == 50 && inside.y == 60, "KeepInRect: a point inside stays");
        const Point2Di left = ScreenArea::KeepInRect(Point2Di(1800, -5), screens[1]);
        Check(left.x == 1920 && left.y == 0, "KeepInRect: from the right monitor, its first column");
        const Point2Di any = ScreenArea::KeepInRect(Point2Di(-7, 9), Rect2Di());
        Check(any.x == -7 && any.y == 9, "KeepInRect: no rectangle, the point as it is");
    }
    // ---- the size label ----
    {
        const Rect2Df screen(1920, 0, 1920, 1080);
        Rect2Df label = ScreenArea::PlaceSizeLabel(Rect2Df(2000, 100, 400, 300), 100, 24, screen, 6);
        Check(label.y == 406 && label.x == 2150, "PlaceSizeLabel: centred under the rectangle");
        label = ScreenArea::PlaceSizeLabel(Rect2Df(2000, 700, 400, 360), 100, 24, screen, 6);
        Check(label.y == 670, "PlaceSizeLabel: over the rectangle near the monitor's bottom");
        label = ScreenArea::PlaceSizeLabel(Rect2Df(2000, 10, 400, 1065), 100, 24, screen, 6);
        Check(label.y == 1075 - 6 - 24, "PlaceSizeLabel: inside its foot when it fills the monitor's height");
        label = ScreenArea::PlaceSizeLabel(Rect2Df(1925, 100, 20, 20), 100, 24, screen, 6);
        Check(label.x == 1926, "PlaceSizeLabel: kept on the monitor at its left edge");
        label = ScreenArea::PlaceSizeLabel(Rect2Df(3820, 100, 20, 20), 100, 24, screen, 6);
        Check(label.x + label.width == 3834, "PlaceSizeLabel: kept on the monitor at its right edge");
        // The left monitor is taller: the label of a rectangle at the foot
        // of the right one is no longer put under it, off that monitor
        label = ScreenArea::PlaceSizeLabel(Rect2Df(2000, 900, 400, 170), 100, 24, screen, 6);
        Check(label.y + label.height <= 1080, "PlaceSizeLabel: never below a shorter monitor's foot");
    }

    if (g_failures) {
        std::printf("%d check(s) FAILED\n", g_failures);
        return 1;
    }
    std::printf("All UltraSnip capture checks passed\n");
    return 0;
}
