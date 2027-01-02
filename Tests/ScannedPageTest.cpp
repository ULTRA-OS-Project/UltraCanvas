// Tests/ScannedPageTest.cpp
// What happens to a page after the scanner has handed it over: it becomes a
// picture (ScannedImageToPixmap, ScannedImageToPixelFX), and PixelFX finds out
// how it lies - askew (Page::FindSkew, Straighten, Resample::Deskew) and where
// (Page::FindBounds, CropToBounds). UCRasterDocument::Straighten, which
// UltraPaint's Image > Straighten is, does it to an image with layers.
//
// The pages are drawn here, out of letters made up as they go, so there is no
// font and no file to depend on and the right answer is known to the pixel.
// Half of the cases are about keeping quiet: a photo has no skew, and a white
// page with a picture on it must not be cut down to the picture.
// Author: UltraCanvas Framework

#include "IODeviceManager/UltraCanvasIODeviceScannerImage.h"
#include "PixelFX/PixelFX.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasRasterDocument.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace UltraCanvas;
namespace Page = PixelFX::Page;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    if (!condition) ++g_failures;
}

std::string Number(double value) {
    std::ostringstream out;
    out.precision(2);
    out << std::fixed << value;
    return out.str();
}

// The same "random" numbers everywhere.
struct Dice {
    uint32_t state = 2463534242u;
    uint32_t Next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    int UpTo(int limit) { return static_cast<int>(Next() % static_cast<uint32_t>(limit)); }
};

// A grey page to draw on.
struct Canvas {
    int width, height;
    std::vector<uint8_t> pixels;

    Canvas(int w, int h, uint8_t paper)
        : width(w), height(h), pixels(static_cast<size_t>(w) * h, paper) {}

    void Fill(int left, int top, int w, int h, uint8_t shade) {
        for (int y = std::max(0, top); y < std::min(height, top + h); ++y) {
            for (int x = std::max(0, left); x < std::min(width, left + w); ++x) {
                pixels[static_cast<size_t>(y) * width + x] = shade;
            }
        }
    }

    // Lines of words: letters of five by seven squares, sunk by `slope` pixels
    // for every pixel to the right.
    void Write(int left, int top, int w, int h, Dice& dice, double slope = 0.0) {
        constexpr int kDot = 2;
        for (int y = top; y + 7 * kDot < top + h; y += 15 * kDot) {
            int x = left;
            while (x + 6 * kDot < left + w) {
                for (int letter = 2 + dice.UpTo(7); letter > 0 && x + 6 * kDot < left + w; --letter) {
                    const bool tall = dice.UpTo(4) == 0;
                    for (int row = tall ? 0 : 2; row < 7; ++row) {
                        for (int column = 0; column < 5; ++column) {
                            // The foot is mostly there, as it is in letters.
                            if (dice.UpTo(10) < (row == 6 ? 7 : 4)) {
                                const int sunk = static_cast<int>(std::lround((x - left) * slope));
                                Fill(x + column * kDot, y + row * kDot + sunk, kDot, kDot, 30);
                            }
                        }
                    }
                    x += 6 * kDot;
                }
                x += 5 * kDot;
            }
        }
    }

    PixelFX::PFXImage Picture(double dpi = 150.0) const {
        vips::VImage image(vips_image_new_from_memory_copy(pixels.data(), pixels.size(), width,
                                                           height, 1, VIPS_FORMAT_UCHAR));
        return PixelFX::PFXImage(image.copy(vips::VImage::option()
                                                ->set("interpretation", VIPS_INTERPRETATION_B_W)
                                                ->set("xres", dpi / 25.4)
                                                ->set("yres", dpi / 25.4)));
    }
};

// A sheet of A4 at 150 dpi with a page of text on it.
Canvas Letter(Dice& dice, double slope = 0.0) {
    Canvas page(1240, 1754, 245);
    page.Write(140, 180, 960, 1300, dice, slope);
    return page;
}

// A photo of nothing in particular: soft shapes and grain.
void Photo(Canvas& canvas, int left, int top, int w, int h, Dice& dice) {
    for (int y = top; y < top + h; ++y) {
        for (int x = left; x < left + w; ++x) {
            const double shade = 110 + 50 * std::sin(x * 0.021 + std::cos(y * 0.013) * 2) +
                                 40 * std::cos(y * 0.017 + x * 0.004) + dice.UpTo(17) - 8;
            canvas.pixels[static_cast<size_t>(y) * canvas.width + x] =
                static_cast<uint8_t>(std::clamp(shade, 5.0, 215.0));
        }
    }
}

double ShadeAt(const PixelFX::PFXImage& image, int x, int y) {
    return vips::VImage(image).getpoint(x, y)[0];
}

// ===== THE TESTS =====

void TestSkew() {
    std::cout << "\nHow far a page is turned\n";
    Dice dice;

    // Drawn sinking to the right, which is turned clockwise - so the sign is
    // right by itself, not only the other way round from Straighten's.
    const double slope = std::tan(2.0 * 3.14159265358979 / 180.0);
    const Page::Skew drawn = Page::FindSkew(Letter(dice, slope).Picture());
    Check(drawn.found && std::abs(drawn.angle - 2.0) < 0.1,
          "lines sinking to the right by 2 degrees: " + Number(drawn.angle));

    const PixelFX::PFXImage straight = Letter(dice).Picture();
    for (double angle : {-14.0, -6.5, -1.2, -0.4, 0.0, 0.3, 0.8, 3.3, 10.0, 14.0}) {
        const Page::Skew skew = Page::FindSkew(Page::Straighten(straight, -angle));
        Check(skew.found && std::abs(skew.angle - angle) < 0.1,
              "turned by " + Number(angle) + ": " + Number(skew.angle) + ", confidence " +
                  Number(skew.confidence));
    }

    Canvas few(1240, 1754, 245);
    few.Write(140, 180, 900, 130, dice);
    const Page::Skew line = Page::FindSkew(Page::Straighten(few.Picture(), -4.0));
    Check(line.found && std::abs(line.angle - 4.0) < 0.15,
          "a page with a few lines on it: " + Number(line.angle));

    const PixelFX::PFXImage sideways(vips::VImage(Page::Straighten(straight, -2.5)).rot90());
    const Page::Skew upright = Page::FindSkew(sideways);
    Check(upright.found && std::abs(upright.angle - 2.5) < 0.1,
          "a page lying on its side: " + Number(upright.angle));
}

void TestNoSkewToFind() {
    std::cout << "\nNothing to go by\n";
    Dice dice;
    Check(!Page::FindSkew(Canvas(1240, 1754, 245).Picture()).found, "an empty page");

    Canvas photo(1200, 900, 0);
    Photo(photo, 0, 0, 1200, 900, dice);
    const Page::Skew none = Page::FindSkew(photo.Picture());
    Check(!none.found && none.angle == 0.0, "a photo (confidence " + Number(none.confidence) + ")");

    Canvas grain(900, 900, 200);
    for (int i = 0; i < 20000; ++i) grain.Fill(dice.UpTo(900), dice.UpTo(900), 2, 2, 20);
    Check(!Page::FindSkew(grain.Picture()).found, "dust all over");

    const PixelFX::PFXImage beyond = Page::Straighten(Letter(dice).Picture(), -25.0);
    Check(!Page::FindSkew(beyond, 15.0).found, "a page turned further than was asked about");
    const Page::Skew steep = Page::FindSkew(beyond, 30.0);
    Check(steep.found && std::abs(steep.angle - 25.0) < 0.2, "and found when it is: " + Number(steep.angle));
}

void TestStraightening() {
    std::cout << "\nTurning it back\n";
    Dice dice;
    const PixelFX::PFXImage askew = Page::Straighten(Letter(dice).Picture(300.0), -3.0);
    Check(std::abs(PixelFX::Resample::FindAngle(askew) - 3.0) < 0.1, "FindAngle gives the angle");

    const PixelFX::PFXImage back = PixelFX::Resample::Deskew(askew);
    Check(std::abs(PixelFX::Resample::FindAngle(back)) < 0.1, "and Deskew leaves none of it");
    Check(back.width() == askew.width() && back.height() == askew.height() &&
              std::abs(back.xres() * 25.4 - 300.0) < 0.1,
          "at the same size and resolution");
    Check(std::abs(ShadeAt(back, 2, 2) - 245) < 4 &&
              std::abs(ShadeAt(back, back.width() - 3, back.height() - 3) - 245) < 4,
          "with paper in the corners, not black");
    Check(vips::VImage(PixelFX::Resample::Deskew(askew, 5.0)).get_image() ==
              vips::VImage(askew).get_image(),
          "one turned by less than the threshold is left alone");

    // In colour, with transparency, and sixteen bits deep.
    const vips::VImage colour = vips::VImage(askew)
                                    .colourspace(VIPS_INTERPRETATION_sRGB)
                                    .bandjoin(255);
    const PixelFX::PFXImage clear = PixelFX::Resample::Deskew(PixelFX::PFXImage(colour));
    Check(clear.bands() == 4 && vips::VImage(clear).getpoint(1, 1)[3] == 255,
          "a picture with transparency stays one, with opaque corners");
    const vips::VImage deep = vips::VImage(askew).colourspace(VIPS_INTERPRETATION_GREY16);
    const PixelFX::PFXImage deepBack = PixelFX::Resample::Deskew(PixelFX::PFXImage(deep));
    Check(deepBack.format() == VIPS_FORMAT_USHORT && ShadeAt(deepBack, 2, 2) > 60000,
          "sixteen bits stay sixteen");
}

// A sheet laid on a background, turned by `angle`.
PixelFX::PFXImage LaidOn(const Canvas& sheet, int width, int height, uint8_t background,
                         double angle) {
    vips::VImage laid = vips::VImage(sheet.Picture())
                            .embed((width - sheet.width) / 2, (height - sheet.height) / 2, width,
                                   height,
                                   vips::VImage::option()
                                       ->set("extend", VIPS_EXTEND_BACKGROUND)
                                       ->set("background", static_cast<double>(background)));
    if (angle == 0.0) return PixelFX::PFXImage(laid);
    return PixelFX::PFXImage(laid.similarity(vips::VImage::option()
                                                 ->set("angle", angle)
                                                 ->set("background", static_cast<double>(background))));
}

void TestBounds() {
    std::cout << "\nWhere a sheet lies\n";
    Dice dice;

    Canvas sheet(700, 1000, 240);
    sheet.Write(80, 90, 540, 800, dice);
    for (double angle : {0.0, 5.0, -12.0, 38.0}) {
        const PixelFX::PFXImage scan = LaidOn(sheet, 1300, 1500, 40, angle);
        const Page::Bounds bounds = Page::FindBounds(scan);
        Check(bounds.found && std::abs(bounds.width - 700) < 5 && std::abs(bounds.height - 1000) < 5 &&
                  std::abs(bounds.angle - angle) < 0.3 &&
                  std::abs(bounds.centreX - scan.width() / 2.0) < 4 &&
                  std::abs(bounds.centreY - scan.height() / 2.0) < 4,
              "on a dark lid, turned by " + Number(angle) + ": " + Number(bounds.width) + " x " +
                  Number(bounds.height) + " at " + Number(bounds.angle));
        const PixelFX::PFXImage cut = Page::CropToBounds(scan, bounds);
        const int w = cut.width(), h = cut.height();
        Check(std::abs(w - 700) < 5 && std::abs(h - 1000) < 5 && ShadeAt(cut, 2, 2) > 200 &&
                  ShadeAt(cut, w - 3, h - 3) > 200 && ShadeAt(cut, 2, h - 3) > 200 &&
                  std::abs(PixelFX::Resample::FindAngle(cut)) < 0.3,
              "  cut out it is upright, with paper up to its corners");
    }

    // Laid into the corner of the glass, as people do.
    Canvas corner(1240, 1754, 30);
    corner.Fill(0, 0, 800, 1100, 235);
    Page::Bounds bounds = Page::FindBounds(corner.Picture());
    Check(bounds.found && std::abs(bounds.width - 800) < 5 && std::abs(bounds.height - 1100) < 5,
          "in the corner of the glass");

    // A letter on a longer glass: background on one side only.
    Canvas shorter(1240, 1754, 30);
    shorter.Fill(0, 0, 1240, 1600, 235);
    shorter.Write(120, 150, 1000, 1300, dice);
    bounds = Page::FindBounds(shorter.Picture());
    Check(bounds.found && std::abs(bounds.height - 1600) < 6, "shorter than the glass");

    Canvas alone(1240, 1754, 246);
    Photo(alone, 300, 400, 600, 400, dice);
    bounds = Page::FindBounds(alone.Picture());
    Check(bounds.found && std::abs(bounds.width - 600) < 8 && std::abs(bounds.height - 400) < 8,
          "a photo on a white lid");
}

void TestNothingToCutOff() {
    std::cout << "\nNothing to cut off\n";
    Dice dice;
    Check(!Page::FindBounds(Letter(dice).Picture()).found, "a page of text on white");

    Canvas illustrated = Letter(dice);
    illustrated.Fill(140, 500, 960, 560, 245);
    Photo(illustrated, 200, 520, 840, 500, dice);
    Check(!Page::FindBounds(illustrated.Picture()).found, "a page with a picture in its text");

    Canvas caption(1240, 1754, 245);
    Photo(caption, 200, 300, 840, 700, dice);
    caption.Write(200, 1030, 840, 40, dice);
    Check(!Page::FindBounds(caption.Picture()).found, "a picture with its caption");

    Canvas full(1200, 900, 0);
    Photo(full, 0, 0, 1200, 900, dice);
    Check(!Page::FindBounds(full.Picture()).found, "a photo that fills the picture");
    const PixelFX::PFXImage same = full.Picture();
    Check(vips::VImage(Page::CropToBounds(same, Page::Bounds())).get_image() ==
              vips::VImage(same).get_image(),
          "and cutting then changes nothing");
}

void TestFromTheScanner() {
    std::cout << "\nFrom the scanner's pixels to a picture\n";

    ScannedImage page;
    page.width = 2;
    page.height = 2;
    page.channels = 3;
    page.bitsPerSample = 8;
    page.bytesPerLine = 8;      // two bytes of padding
    page.colorMode = ScanColorMode::Color;
    page.resolutionDpi = 600;
    page.data = {255, 0, 0, 0, 255, 0, 9, 9, 0, 0, 255, 255, 255, 255, 9, 9};

    auto pixmap = ScannedImageToPixmap(page);
    Check(pixmap && pixmap->GetWidth() == 2 && pixmap->GetPixel(0, 0) == 0xFFFF0000u &&
              pixmap->GetPixel(1, 0) == 0xFF00FF00u && pixmap->GetPixel(0, 1) == 0xFF0000FFu &&
              pixmap->GetPixel(1, 1) == 0xFFFFFFFFu,
          "a pixmap to draw, in the right colours");

    PixelFX::PFXImage image = ScannedImageToPixelFX(page);
    page.data.clear();      // the picture has its own
    Check(image.IsValid() && image.bands() == 3 && image.interpretation() == VIPS_INTERPRETATION_sRGB &&
              vips::VImage(image).getpoint(1, 0) == std::vector<double>({0, 255, 0}),
          "a picture to work on");
    Check(std::abs(image.xres() * 25.4 - 600) < 0.01, "that knows its resolution");
    Check(!ScannedImageToPixmap(page) && !ScannedImageToPixelFX(page).IsValid(),
          "no pixels, no picture");

    ScannedImage deep;
    deep.width = 2;
    deep.height = 1;
    deep.channels = 1;
    deep.bitsPerSample = 16;
    deep.bytesPerLine = 4;
    const uint16_t samples[] = {1000, 65000};
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(samples);
    deep.data.assign(bytes, bytes + sizeof(samples));
    image = ScannedImageToPixelFX(deep);
    Check(image.format() == VIPS_FORMAT_USHORT && image.interpretation() == VIPS_INTERPRETATION_GREY16 &&
              ShadeAt(image, 1, 0) == 65000,
          "sixteen bits stay sixteen");

    ScannedImage bits;
    bits.width = 8;
    bits.height = 1;
    bits.channels = 1;
    bits.bitsPerSample = 1;
    bits.bytesPerLine = 1;
    bits.data = {0x80};
    image = ScannedImageToPixelFX(bits);
    Check(ShadeAt(image, 0, 0) == 0 && ShadeAt(image, 1, 0) == 255, "one bit: a set one is black");
}

}  // namespace

void TestStraighteningAnImage() {
    std::cout << "\nAn image with layers\n";
    Dice dice;
    auto page = std::make_shared<UCRasterLayer>();
    page->FromPixelFX(Page::Straighten(Letter(dice).Picture(), -4.0));
    const int width = page->GetWidth(), height = page->GetHeight();
    UCRasterDocument document(width, height);
    document.ReplaceLayer(0, page, "Scan");
    // A stamp on a layer of its own, half see-through, with black hidden in
    // what is transparent around it; and an empty layer.
    auto stamp = std::make_shared<UCRasterLayer>(width, height, RasterPixel(0, 0, 0, 0), "Stamp");
    const int stampX = width - 220, stampY = height / 2 - 60;
    for (int y = stampY; y < stampY + 120; ++y) {
        for (int x = stampX; x < stampX + 120; ++x) stamp->SetPixel(x, y, RasterPixel(220, 40, 40, 128));
    }
    document.AddLayer(stamp);
    document.AddLayer();
    document.SetDpi(150);
    document.GetSelection().SelectAll();
    document.CommitSelectionChange();

    const std::optional<double> skew = document.FindSkew();
    Check(skew && std::abs(*skew - 4.0) < 0.1, "its angle is found: " + (skew ? Number(*skew) : "none"));
    Check(skew && document.Straighten(*skew), "it is straightened");
    const std::optional<double> left = document.FindSkew();
    Check(left && std::abs(*left) < 0.05, "and straight then: " + (left ? Number(*left) : "none"));
    Check(document.GetWidth() == width && document.GetHeight() == height && document.GetDpiX() == 150.0,
          "at the same size and resolution");
    Check(!document.GetSelection().IsActive(), "the selection, which was for the old pixels, is gone");

    const auto turnedPage = document.GetLayer(0), turnedStamp = document.GetLayer(1), empty = document.GetLayer(2);
    const RasterPixel corner = turnedPage->GetPixel(2, 2);
    Check(turnedPage->IsFullyOpaque() && std::abs(corner.r - 245) <= 3, "the page's corners are paper");
    Check(turnedStamp->GetPixel(2, 2).a == 0 && empty->GetOpaqueBounds().width == 0,
          "what was transparent stays transparent");
    // The stamp's middle, turned 4 degrees anticlockwise about the image's.
    const double dx = stampX + 60 - width / 2.0, dy = stampY + 60 - height / 2.0, turn = 4.0 * 3.14159265358979 / 180.0;
    const int atX = static_cast<int>(std::lround(width / 2.0 + dx * std::cos(turn) + dy * std::sin(turn)));
    const int atY = static_cast<int>(std::lround(height / 2.0 - dx * std::sin(turn) + dy * std::cos(turn)));
    const RasterPixel middle = turnedStamp->GetPixel(atX, atY), before = turnedStamp->GetPixel(atX - 68, atY);
    Check(middle.a == 128 && middle.r == 220 && middle.g == 40, "the stamp moved with the page");
    Check(before.a == 0, "and ends where it should");
    bool clean = true;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const RasterPixel p = turnedStamp->GetPixel(x, y);
            if (p.a > 24 && (std::abs(p.r - 220) > 12 || std::abs(p.g - 40) > 12)) clean = false;
        }
    }
    Check(clean, "with no dark edge from what was hidden around it");

    document.Undo();
    Check(document.GetLayer(0) == page && document.GetLayer(1) == stamp && document.GetSelection().IsActive(),
          "one undo brings back the layers and the selection");
    document.Redo();
    Check(document.GetLayer(0) == turnedPage && !document.GetSelection().IsActive(), "and redo turns it again");

    Canvas scene(900, 700, 128);
    Photo(scene, 0, 0, 900, 700, dice);
    auto photo = std::make_shared<UCRasterLayer>();
    photo->FromPixelFX(scene.Picture());
    UCRasterDocument picture(900, 700);
    picture.ReplaceLayer(0, photo, "Photo");
    Check(!picture.FindSkew(), "a photo gives no angle");
    const std::string undo = picture.GetUndoLabel();
    Check(!picture.Straighten(0.0) && !picture.Straighten(std::nan("")) && picture.GetLayer(0) == photo &&
              picture.GetUndoLabel() == undo,
          "and no angle changes nothing");
}

int main() {
    std::cout << "Scanned page tests\n==================\n";
    if (!UCImageRaster::InitializeImageSubsysterm("ScannedPageTest")) {
        std::cout << "[FAIL] the image library did not start\n";
        return 1;
    }
    try {
        TestSkew();
        TestNoSkewToFind();
        TestStraightening();
        TestStraighteningAnImage();
        TestBounds();
        TestNothingToCutOff();
        TestFromTheScanner();
    } catch (const std::exception& e) {
        std::cout << "[FAIL] " << e.what() << "\n";
        ++g_failures;
    }
    std::cout << "\n" << (g_failures ? std::to_string(g_failures) + " test(s) FAILED\n"
                                     : std::string("All scanned page tests passed.\n"));
    return g_failures ? 1 : 0;
}
