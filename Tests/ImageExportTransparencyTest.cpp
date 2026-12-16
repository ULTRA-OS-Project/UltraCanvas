// Tests/ImageExportTransparencyTest.cpp
// A picture exported without its transparency is white where it was
// see-through.
//
// UCImage::Save with ImageExportOptions::preserveTransparency off dropped the
// alpha band and nothing else, so the colour stored under the transparency
// showed - black, in nearly every picture with a transparent ground (a logo,
// a sticker, a screenshot with a shadow). A JPEG, which has no transparency,
// came out black there too (libvips' own flattening). ChatCube's pictures for
// Telegram, the profile picture and every "save without transparency" went
// through this.
//
// What this guards:
//   - a JPEG of a picture with a transparent half is white in that half, with
//     preserveTransparency off and with the default (a JPEG has none);
//   - a PNG with preserveTransparency off is white there and has no alpha;
//   - a PNG with it on keeps the transparency;
//   - the opaque half keeps its colour in all of them.
// No display needed.
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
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

#ifdef HAS_LIBVIPS
namespace {
    // 40 x 20, straight RGBA: the left half black and fully transparent, the
    // right half opaque red.
    bool WriteHalfTransparent(const std::filesystem::path& file) {
        try {
            const int w = 40, h = 20;
            std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 4, 0);
            for (int y = 0; y < h; ++y) {
                for (int x = w / 2; x < w; ++x) {
                    uint8_t* p = &pixels[(static_cast<size_t>(y) * w + x) * 4];
                    p[0] = 220;
                    p[3] = 255;
                }
            }
            vips::VImage image = vips::VImage::new_from_memory(pixels.data(), pixels.size(), w, h, 4, VIPS_FORMAT_UCHAR)
                                         .copy(vips::VImage::option()->set("interpretation", VIPS_INTERPRETATION_sRGB));
            image.write_to_file(PathToUtf8(file).c_str());
        } catch (vips::VError& err) {
            std::cerr << "   could not write " << PathToUtf8(file) << ": " << err.what() << std::endl;
            return false;
        }
        return true;
    }

    // One pixel of a picture file as straight 8-bit R, G, B, A (-1s when it
    // cannot be read).
    struct Rgba {
        int r = -1, g = -1, b = -1, a = -1;
    };
    Rgba PixelOf(const std::filesystem::path& file, int x, int y) {
        Rgba out;
        try {
            vips::VImage image = vips::VImage::new_from_file(PathToUtf8(file).c_str());
            const std::vector<double> v = image.getpoint(x, y);
            if (v.size() >= 3) {
                out.r = static_cast<int>(v[0]);
                out.g = static_cast<int>(v[1]);
                out.b = static_cast<int>(v[2]);
                out.a = v.size() >= 4 ? static_cast<int>(v[3]) : 255;
            }
        } catch (vips::VError&) {
        }
        return out;
    }

    bool White(const Rgba& p) { return p.r >= 245 && p.g >= 245 && p.b >= 245; }
    bool Red(const Rgba& p) { return p.r >= 190 && p.g <= 40 && p.b <= 40; }
} // namespace
#endif

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   Image export: transparency" << std::endl;
    std::cerr << "========================================" << std::endl;
#ifndef HAS_LIBVIPS
    std::cerr << "SKIP: built without libvips" << std::endl;
    return 0;
#else
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path dir = fs::temp_directory_path() / ("uc-export-transparency-" + std::to_string(std::rand()));
    fs::create_directories(dir, ec);
    const fs::path source = dir / "half.png";
    TEST("The picture with a transparent half is written", WriteHalfTransparent(source));
    const Rgba hidden = PixelOf(source, 5, 10);
    TEST("Under its transparency the picture is black", hidden.r == 0 && hidden.g == 0 && hidden.b == 0 && hidden.a == 0);

    UCImagePtr image = UCImage::GetFresh(PathToUtf8(source));
    TEST("It is read", image && image->IsValid());
    if (image && image->IsValid()) {
        auto save = [&](const char* name, UCImageSaveFormat format, bool keep) {
            UCImageSave::ImageExportOptions options;
            options.format = format;
            options.preserveTransparency = keep;
            options.preserveMetadata = false;
            options.jpeg.quality = 95;
            const fs::path out = dir / name;
            const std::string error = image->Save(PathToUtf8(out), options);
            if (!error.empty()) std::cerr << "   " << name << ": " << error << std::endl;
            return error.empty() ? out : fs::path();
        };

        std::cerr << "\n--- JPEG ---" << std::endl;
        fs::path out = save("flat.jpg", UCImageSaveFormat::JPEG, false);
        TEST("A JPEG without transparency is written", !out.empty());
        TEST("and is white where the picture was see-through", White(PixelOf(out, 5, 10)));
        TEST("and red where it was red", Red(PixelOf(out, 35, 10)));
        out = save("default.jpg", UCImageSaveFormat::JPEG, true);
        TEST("A JPEG with the default options is white there too (it has no transparency)",
             !out.empty() && White(PixelOf(out, 5, 10)) && Red(PixelOf(out, 35, 10)));

        std::cerr << "\n--- PNG ---" << std::endl;
        out = save("flat.png", UCImageSaveFormat::PNG, false);
        const Rgba flat = PixelOf(out, 5, 10);
        TEST("A PNG without transparency is white and opaque there", !out.empty() && White(flat) && flat.a == 255);
        TEST("and red where it was red", Red(PixelOf(out, 35, 10)));
        out = save("kept.png", UCImageSaveFormat::PNG, true);
        TEST("A PNG with its transparency keeps it", !out.empty() && PixelOf(out, 5, 10).a == 0 &&
                                                          Red(PixelOf(out, 35, 10)) && PixelOf(out, 35, 10).a == 255);
    }
    fs::remove_all(dir, ec);

    std::cerr << "\n========================================" << std::endl;
    std::cerr << "   " << (testCount - failCount) << "/" << testCount << " passed" << std::endl;
    std::cerr << "========================================" << std::endl;
    return failCount == 0 ? 0 : 1;
#endif
}
