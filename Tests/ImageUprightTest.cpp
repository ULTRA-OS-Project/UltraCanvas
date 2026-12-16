// Tests/ImageUprightTest.cpp
// Pictures read upright (UltraCanvasFileLoader::SetReadImagesUpright,
// OrientDecodedImage), without a display. A JPEG stored 400 x 200, red on the
// left and blue on the right, tagged with EXIF orientation 6 - as a phone
// stores a portrait - is the picture 200 x 400 with red on top:
//
//  - By default (upright): UCImage reports 200 x 400 and its pixmap has red on
//    top; a raster document opened from it is 200 x 400; OrientDecodedImage
//    turns it and drops the tag, turns a picture opened for sequential access
//    (decoded into memory first, where a turn alone fails "out of order"),
//    and leaves an untagged picture as it is. PixelFX's FromFile reads the
//    file as stored, its tag kept, for what the file says about itself.
//  - SetReadImagesUpright(false): the same file read again is 400 x 200 with
//    red on the left - UCImage, its pixmap (a pixmap of the same size made
//    while upright is not served from the cache), the raster document - and
//    OrientDecodedImage leaves it as stored.
//
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRasterDocument.h"

#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>

#ifdef HAS_LIBVIPS
#include "PixelFX/PixelFX.h"
#include <vips/vips8>
#endif

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;
int g_checks = 0;

void Check(bool condition, const std::string& what) {
    ++g_checks;
    std::printf("  %s  %s\n", condition ? "PASS" : "FAIL", what.c_str());
    if (!condition) ++g_failures;
}

#ifdef HAS_LIBVIPS
// A w x h JPEG, red left half, blue right half, tagged with `orientation`
// (0: no tag).
bool WriteJpeg(const std::string& path, int w, int h, int orientation) {
    try {
        vips::VImage image = vips::VImage::black(w, h, vips::VImage::option()->set("bands", 3))
                                 .linear({1, 1, 1}, {0, 0, 255})   // blue
                                 .cast(VIPS_FORMAT_UCHAR)
                                 .copy_memory();
        image.draw_rect({255, 0, 0}, 0, 0, w / 2, h, vips::VImage::option()->set("fill", true));
        if (orientation > 0) image.set(VIPS_META_ORIENTATION, orientation);
        image.jpegsave(path.c_str(), vips::VImage::option()->set("Q", 95));
        return true;
    } catch (const vips::VError& e) {
        std::printf("  (writing %s: %s)\n", path.c_str(), e.what());
        return false;
    }
}

bool IsRed(int r, int g, int b) { return r > 200 && g < 60 && b < 60; }
bool IsBlue(int r, int g, int b) { return b > 200 && r < 60 && g < 60; }

// The colour at (x, y) of a pixmap (premultiplied ARGB32, opaque here).
std::string PixmapColour(const std::shared_ptr<UCPixmap>& pm, int x, int y) {
    if (!pm || !pm->IsValid()) return "none";
    pm->Flush();
    if (x >= pm->GetRawWidth() || y >= pm->GetRawHeight()) return "outside";
    const uint32_t v = pm->GetPixelData()[static_cast<size_t>(y) * pm->GetRawWidth() + x];
    const int r = (v >> 16) & 0xFF, g = (v >> 8) & 0xFF, b = v & 0xFF;
    return IsRed(r, g, b) ? "red" : IsBlue(r, g, b) ? "blue" : "other";
}

std::string LayerColour(const UCRasterDocument& doc, int x, int y) {
    auto layer = doc.GetLayer(0);
    if (!layer) return "none";
    const RasterPixel p = layer->GetPixel(x, y);
    return IsRed(p.r, p.g, p.b) ? "red" : IsBlue(p.r, p.g, p.b) ? "blue" : "other";
}

std::string ImageColour(const vips::VImage& image, int x, int y) {
    const std::vector<double> p = image.getpoint(x, y);
    if (p.size() < 3) return "none";
    return IsRed(int(p[0]), int(p[1]), int(p[2])) ? "red" : IsBlue(int(p[0]), int(p[1]), int(p[2])) ? "blue" : "other";
}
#endif

} // namespace

int main() {
#ifndef HAS_LIBVIPS
    std::printf("ImageUprightTest: skipped (a build without libvips reads no EXIF orientation)\n");
    return 0;
#else
    UCImage::InitializeImageSubsysterm("ImageUprightTest");
    const fs::path dir = fs::temp_directory_path() / "uc-image-upright-test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    const std::string turned = PathToUtf8(dir / "portrait.jpg");
    const std::string plain = PathToUtf8(dir / "landscape.jpg");
    const std::string large = PathToUtf8(dir / "large.jpg");
    Check(WriteJpeg(turned, 400, 200, 6) && WriteJpeg(plain, 400, 200, 0) && WriteJpeg(large, 3000, 2000, 6),
          "pictures to read: 400 x 200 tagged 6, the same untagged, 3000 x 2000 tagged 6");

    std::printf("Upright (the default)\n");
    Check(UltraCanvasFileLoader::GetReadImagesUpright(), "on by default");
    {
        UCImagePtr image = UCImage::Get(turned);
        Check(image && image->GetWidth() == 200 && image->GetHeight() == 400, "UCImage: 200 x 400");
        auto pm = image ? image->GetPixmap(0, 0, ImageFitMode::Fill, 1.0f) : nullptr;
        Check(PixmapColour(pm, 100, 50) == "red" && PixmapColour(pm, 100, 350) == "blue",
              "its pixmap: red on top, blue below");
        vips::VImage pixels = image ? image->GetVImage() : vips::VImage();
        Check(pixels.get_image() && pixels.width() == 200 && ImageColour(pixels, 100, 50) == "red" &&
                  !pixels.get_typeof(VIPS_META_ORIENTATION),
              "its pixels (GetVImage): upright, the tag gone");

        UCImagePtr untagged = UCImage::Get(plain);
        Check(untagged && untagged->GetWidth() == 400 && untagged->GetHeight() == 200, "an untagged picture: 400 x 200");

        UCRasterDocument doc;
        std::string error;
        Check(doc.LoadFromFile(turned, error) && doc.GetWidth() == 200 && doc.GetHeight() == 400 &&
                  LayerColour(doc, 100, 50) == "red" && LayerColour(doc, 100, 350) == "blue",
              "a raster document: 200 x 400, red on top" + (error.empty() ? std::string() : " (" + error + ")"));

        PixelFX::PFXImage stored = PixelFX::PFXImage::FromFile(turned);
        Check(stored.width() == 400 && stored.get_typeof(VIPS_META_ORIENTATION) &&
                  stored.get_int(VIPS_META_ORIENTATION) == 6,
              "PixelFX's FromFile: as stored, 400 x 200, its tag kept");
        vips::VImage up = UltraCanvasFileLoader::OrientDecodedImage(stored);
        Check(up.width() == 200 && up.height() == 400 && ImageColour(up, 100, 50) == "red" &&
                  !up.get_typeof(VIPS_META_ORIENTATION),
              "OrientDecodedImage turns it and drops the tag");
        vips::VImage same = vips::VImage::new_from_file(plain.c_str());
        Check(UltraCanvasFileLoader::OrientDecodedImage(same).get_image() == same.get_image(),
              "and leaves an untagged picture as it is");

        bool sequentialRead = false;
        try {
            vips::VImage sequential = vips::VImage::new_from_file(
                    large.c_str(), vips::VImage::option()->set("access", VIPS_ACCESS_SEQUENTIAL));
            vips::VImage turnedLarge = UltraCanvasFileLoader::OrientDecodedImage(sequential, true);
            size_t bytes = 0;
            void* memory = turnedLarge.write_to_memory(&bytes);
            g_free(memory);
            sequentialRead = turnedLarge.width() == 2000 && turnedLarge.height() == 3000 && bytes > 0;
        } catch (const vips::VError& e) {
            std::printf("  (%s)\n", e.what());
        }
        Check(sequentialRead, "a 3000 x 2000 picture opened for sequential access, turned whole: 2000 x 3000");
    }

    std::printf("As stored (SetReadImagesUpright(false))\n");
    UltraCanvasFileLoader::SetReadImagesUpright(false);
    {
        Check(!UltraCanvasFileLoader::GetReadImagesUpright(), "off");
        // A pixmap of a size the upright picture was also drawn at: not the
        // cached upright one.
        UCImagePtr cached = UCImage::Get(turned);
        auto square = cached ? cached->GetPixmap(100, 100, ImageFitMode::Fill, 1.0f) : nullptr;
        Check(PixmapColour(square, 25, 50) == "red" && PixmapColour(square, 75, 50) == "blue",
              "a pixmap made now: red on the left, not the upright one from the cache");

        UCImage::RemoveFromCache(turned);
        UCImagePtr image = UCImage::Get(turned);
        Check(image && image->GetWidth() == 400 && image->GetHeight() == 200, "the file read again: 400 x 200");
        auto pm = image ? image->GetPixmap(0, 0, ImageFitMode::Fill, 1.0f) : nullptr;
        Check(PixmapColour(pm, 50, 100) == "red" && PixmapColour(pm, 350, 100) == "blue",
              "its pixmap: red on the left, blue on the right");
        vips::VImage pixels = image ? image->GetVImage() : vips::VImage();
        Check(pixels.get_image() && pixels.width() == 400 && pixels.get_typeof(VIPS_META_ORIENTATION) &&
                  pixels.get_int(VIPS_META_ORIENTATION) == 6,
              "its pixels: as stored, the tag kept");

        UCRasterDocument doc;
        std::string error;
        Check(doc.LoadFromFile(turned, error) && doc.GetWidth() == 400 && doc.GetHeight() == 200 &&
                  LayerColour(doc, 50, 100) == "red",
              "a raster document: 400 x 200, red on the left");

        vips::VImage stored = vips::VImage::new_from_file(turned.c_str());
        Check(UltraCanvasFileLoader::OrientDecodedImage(stored).width() == 400,
              "OrientDecodedImage leaves it as stored");
    }
    UltraCanvasFileLoader::SetReadImagesUpright(true);
    UCImage::RemoveFromCache(turned);

    fs::remove_all(dir, ec);
    std::printf("%d checks, %d failed\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
#endif
}
