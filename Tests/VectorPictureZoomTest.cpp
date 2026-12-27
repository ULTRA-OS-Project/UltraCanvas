// Tests/VectorPictureZoomTest.cpp
// A picture in a drawing (VectorStorage::VectorImage) keeps its own pixels
// when the drawing is shown larger than a pixel a unit. The renderer used to
// take a copy of the picture the size of its box in the drawing's units and
// stretch that: a picture placed smaller than its pixel size - as a paste
// fits a large one to the page - or simply zoomed in was soft where the
// original is sharp.
//
// The picture is 64 x 64 pixels of one-pixel stripes, black and white: the
// detail a small copy loses first (it averages to grey).
//   - placed 16 units wide and drawn at four pixels a unit, every pixel of
//     the picture is a pixel of the result;
//   - the same when the picture's own Transform, not the view, enlarges it;
//   - drawn larger than its pixels, the stripes are still stripes;
//   - turned a quarter, they run the other way and are still stripes;
//   - drawn smaller than its pixels, it is the even grey a filtered
//     reduction gives, not the black or white of skipped columns;
//   - a picture named by its file path draws as sharp, and keeps its
//     proportions inside its box.
//
// Usage: VectorPictureZoomTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "UltraCanvasVectorRaster.h"
#include "UltraCanvasRasterLayer.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#include "DataFormats/UltraCanvasVectorStorage.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvas::VectorStorage;

namespace {

int failures = 0;

void Check(bool ok, const std::string& what) {
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok) ++failures;
}

// `width` x `height` pixels of one-pixel columns: black where x is even,
// white where it is odd.
std::vector<uint8_t> StripesPng(int width, int height) {
    ClipboardDib::RgbaImage image;
    image.width = width;
    image.height = height;
    image.pixels.resize(static_cast<size_t>(width) * height * 4);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t* p = image.pixels.data() + (static_cast<size_t>(y) * width + x) * 4;
            p[0] = p[1] = p[2] = (x % 2) ? 255 : 0;
            p[3] = 255;
        }
    }
    std::vector<uint8_t> png;
    ClipboardDib::EncodePng(image, png);
    return png;
}

// A 64 x 64 unit page holding the picture in `box`.
std::shared_ptr<VectorDocument> Page(const std::string& source, const Rect2Dd& box,
                                     std::shared_ptr<VectorImage>* out = nullptr) {
    auto doc = std::make_shared<VectorDocument>();
    doc->Size = Size2Dd{64, 64};
    doc->ViewBox = Rect2Dd(0, 0, 64, 64);
    auto layer = doc->AddLayer("Layer 1");
    auto image = std::make_shared<VectorImage>();
    image->Bounds = box;
    image->MimeType = "image/png";
    image->Source = source;
    layer->AddChild(image);
    if (out) *out = image;
    return doc;
}

// The page at `size` x `size` pixels, on mid-blue: a colour the picture has
// none of, so what is not picture is told from it.
std::shared_ptr<UCRasterLayer> Draw(const VectorDocument& doc, int size) {
    VectorRasterOptions o;
    o.width = size;
    o.height = size;
    o.background = RasterPixel(0, 0, 255, 255);
    std::string error;
    auto layer = RasterizeVectorDocument(doc, o, error);
    if (!layer) std::printf("  could not draw: %s\n", error.c_str());
    return layer;
}

bool IsBlack(const RasterPixel& p) { return p.r < 40 && p.g < 40 && p.b < 40; }
bool IsWhite(const RasterPixel& p) { return p.r > 215 && p.g > 215 && p.b > 215; }
bool IsBackground(const RasterPixel& p) { return p.r < 40 && p.g < 40 && p.b > 215; }

// How many of the `count` pixels from (x, y), going right (or down), are the
// stripe a one-pixel-a-column picture has there: black, white, black, ...
int StripesAlong(const UCRasterLayer& layer, int x, int y, int count, bool down = false) {
    int right = 0;
    for (int i = 0; i < count; ++i) {
        const RasterPixel p = down ? layer.GetPixel(x, y + i) : layer.GetPixel(x + i, y);
        if ((i % 2) ? IsWhite(p) : IsBlack(p)) ++right;
    }
    return right;
}

// The darkest and the lightest red of the `count` pixels going right from (x, y).
void Range(const UCRasterLayer& layer, int x, int y, int count, int& darkest, int& lightest) {
    darkest = 255;
    lightest = 0;
    for (int i = 0; i < count; ++i) {
        const int v = layer.GetPixel(x + i, y).r;
        darkest = std::min(darkest, v);
        lightest = std::max(lightest, v);
    }
}

}  // namespace

int main() {
    UCImage::InitializeImageSubsysterm("VectorPictureZoomTest");
    const std::vector<uint8_t> png = StripesPng(64, 64);
    const std::string source = "data:image/png;base64," + Base64Encode(png, false);

    std::printf("--- placed 16 units wide, drawn at four pixels a unit ---\n");
    {
        auto layer = Draw(*Page(source, Rect2Dd(0, 0, 16, 16)), 256);
        Check(layer != nullptr, "the page is drawn");
        if (layer) {
            const int top = StripesAlong(*layer, 0, 1, 64);
            const int bottom = StripesAlong(*layer, 0, 62, 64);
            Check(top == 64, "every pixel of the picture's second row is its own (" + std::to_string(top) + " of 64)");
            Check(bottom == 64, "and of its last but one (" + std::to_string(bottom) + " of 64)");
            Check(IsBackground(layer->GetPixel(70, 30)), "nothing is drawn right of the picture");
            Check(IsBackground(layer->GetPixel(30, 70)), "nor below it");
        }
    }

    std::printf("--- enlarged by its own transform ---\n");
    {
        std::shared_ptr<VectorImage> image;
        auto doc = Page(source, Rect2Dd(0, 0, 16, 16), &image);
        image->Transform = Matrix3x3::Scale(4, 4);
        auto layer = Draw(*doc, 64);
        Check(layer != nullptr, "the page is drawn");
        if (layer) {
            const int row = StripesAlong(*layer, 0, 32, 64);
            Check(row == 64, "every pixel of a row is the picture's own (" + std::to_string(row) + " of 64)");
        }
    }

    std::printf("--- drawn at twice its pixels ---\n");
    {
        auto layer = Draw(*Page(source, Rect2Dd(0, 0, 16, 16)), 512);
        Check(layer != nullptr, "the page is drawn");
        if (layer) {
            int darkest = 0, lightest = 0;
            Range(*layer, 20, 64, 88, darkest, lightest);
            Check(darkest < 80 && lightest > 175,
                  "the stripes are still dark and light (" + std::to_string(darkest) + " to " + std::to_string(lightest) + ")");
        }
    }

    std::printf("--- turned a quarter ---\n");
    {
        // About the box's centre (8, 8): the columns become rows.
        std::shared_ptr<VectorImage> image;
        auto doc = Page(source, Rect2Dd(0, 0, 16, 16), &image);
        image->Transform = Matrix3x3::Translate(8, 8) * Matrix3x3::RotateDegrees(90) * Matrix3x3::Translate(-8, -8);
        auto layer = Draw(*doc, 256);
        Check(layer != nullptr, "the page is drawn");
        if (layer) {
            const int column = StripesAlong(*layer, 32, 0, 64, true);
            Check(column == 64, "every pixel down a column is the picture's own (" + std::to_string(column) + " of 64)");
            int darkest = 0, lightest = 0;
            Range(*layer, 4, 20, 56, darkest, lightest);
            Check(lightest - darkest < 40, "and a row is one stripe (" + std::to_string(darkest) + " to " + std::to_string(lightest) + ")");
        }
    }

    std::printf("--- drawn at a quarter of its pixels ---\n");
    {
        auto layer = Draw(*Page(source, Rect2Dd(0, 0, 64, 64)), 16);
        Check(layer != nullptr, "the page is drawn");
        if (layer) {
            int darkest = 0, lightest = 0;
            Range(*layer, 2, 8, 12, darkest, lightest);
            Check(darkest > 90 && lightest < 165,
                  "the stripes are an even grey (" + std::to_string(darkest) + " to " + std::to_string(lightest) + ")");
        }
    }

    std::printf("--- a picture named by its file ---\n");
    {
        // 64 x 32 pixels in a 16 x 16 box: 16 x 8 units, centred.
        std::error_code ec;
        const std::filesystem::path path = std::filesystem::temp_directory_path(ec) / "VectorPictureZoomTest-stripes.png";
        {
            const std::vector<uint8_t> wide = StripesPng(64, 32);
            std::ofstream out(path, std::ios::binary);
            out.write(reinterpret_cast<const char*>(wide.data()), static_cast<std::streamsize>(wide.size()));
        }
        auto layer = Draw(*Page(PathToUtf8(path), Rect2Dd(0, 0, 16, 16)), 256);
        Check(layer != nullptr, "the page is drawn");
        if (layer) {
            const int row = StripesAlong(*layer, 0, 32, 64);
            Check(row == 64, "every pixel of a row is the picture's own (" + std::to_string(row) + " of 64)");
            Check(IsBackground(layer->GetPixel(32, 8)), "the box above the picture is left empty");
            Check(IsBackground(layer->GetPixel(32, 56)), "and the box below it");
            Check(!IsBackground(layer->GetPixel(32, 18)) && !IsBackground(layer->GetPixel(32, 46)),
                  "the picture fills the middle half");
        }
        std::filesystem::remove(path, ec);
    }

    std::printf("\n%d check(s) failed\n", failures);
    return failures;
}
