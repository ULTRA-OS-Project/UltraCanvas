// Tests/PixelFXOwnedPixelsTest.cpp
// A picture made from pixels somebody else holds must have pixels of its own:
// libvips computes lazily, so they are read long after the function that made
// the picture has returned.
//
//   - a page of a password-protected PDF (PixelFX::FileIO::LoadPdf). With a
//     libvips older than 8.13 it is drawn by poppler-glib into a buffer of the
//     function's own (Ubuntu 22.04, which CI builds on); a newer libvips does it
//     by itself, and the test holds all the same
//   - a raster layer (UCRasterLayer::ToPixelFX), which may be painted on, or be
//     gone, before the picture is read
//   - PFXImage::FromMemoryCopy beside FromMemory, which only refers
// Author: UltraCanvas Framework

#include "PixelFX/PixelFX.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasRasterLayer.h"
#include "UltraCanvasVectorRaster.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    if (!condition) ++g_failures;
}

// Takes what was freed a moment ago and writes over it, as any program does
// that goes on working.
void WriteOverFreedMemory(size_t bytes) {
    std::vector<std::vector<uint8_t>> blocks;
    for (int i = 0; i < 16; ++i) blocks.emplace_back(bytes, static_cast<uint8_t>(0x55));
    volatile uint8_t last = blocks.back().back();
    (void)last;
}

void TestProtectedPdf() {
    std::cout << "\nA page of a protected PDF\n";
    const std::string file = std::string(UC_FIXTURE_DIR) + "/pdf-aes256-locked.pdf";
    if (!IsVectorGraphicsPath(file)) {
        std::cout << "  [SKIP] this build has no PDF rasterizer\n";
        return;
    }
    for (const double dpi : {72.0, 300.0}) {
        // Read at once, and read after the memory was used for something else.
        const std::vector<uint8_t> atOnce =
            PixelFX::Conversion::ToMemory(PixelFX::FileIO::LoadPdf(file, 0, dpi, "tulip"));
        const PixelFX::PFXImage page = PixelFX::FileIO::LoadPdf(file, 0, dpi, "tulip");
        WriteOverFreedMemory(static_cast<size_t>(page.width()) * page.height() * 4);
        const std::vector<uint8_t> later = PixelFX::Conversion::ToMemory(page);

        const std::string at = " at " + std::to_string(static_cast<int>(dpi)) + " dpi";
        Check(page.width() == static_cast<int>(200 * dpi / 72.0 + 0.5) && page.bands() >= 3,
              "is drawn" + at);
        // The corner of the page is paper.
        Check(later.size() >= 4 && std::all_of(later.begin(), later.begin() + 4,
                                               [](uint8_t value) { return value == 255; }),
              "its corner is white" + at);
        Check(!later.empty() && later == atOnce, "and is the same whenever it is read" + at);
    }
}

void TestLayer() {
    std::cout << "\nA raster layer\n";
    const int width = 320, height = 200;
    auto layer = std::make_unique<UCRasterLayer>(width, height, RasterPixel(10, 200, 30, 255), "Green");
    const PixelFX::PFXImage picture = layer->ToPixelFX();
    const auto isGreen = [](const PixelFX::PFXImage& image) {
        const std::vector<uint8_t> pixels = PixelFX::Conversion::ToMemory(image);
        for (size_t i = 0; i + 3 < pixels.size(); i += 4) {
            if (pixels[i] != 10 || pixels[i + 1] != 200 || pixels[i + 2] != 30 || pixels[i + 3] != 255) {
                return false;
            }
        }
        return pixels.size() == static_cast<size_t>(width) * height * 4;
    };
    Check(isGreen(picture), "gives its pixels");

    for (int y = 0; y < height; ++y) std::fill_n(layer->Row(y), static_cast<size_t>(width) * 4, uint8_t{77});
    Check(isGreen(picture), "painting on the layer does not change the picture");

    layer.reset();
    WriteOverFreedMemory(static_cast<size_t>(width) * height * 4);
    Check(isGreen(picture), "nor does the layer's end");
}

void TestFromMemory() {
    std::cout << "\nFrom memory\n";
    std::vector<uint8_t> pixels(64 * 48 * 3, 9);
    const PixelFX::PFXImage refers =
        PixelFX::PFXImage::FromMemory(pixels.data(), 64, 48, 3, PixelFX::BandFormat::FmtUChar);
    const PixelFX::PFXImage owns =
        PixelFX::PFXImage::FromMemoryCopy(pixels.data(), 64, 48, 3, PixelFX::BandFormat::FmtUChar);
    std::fill(pixels.begin(), pixels.end(), static_cast<uint8_t>(5));
    const auto all = [&](const PixelFX::PFXImage& image, uint8_t value) {
        const std::vector<uint8_t> now = PixelFX::Conversion::ToMemory(image);
        return now.size() == pixels.size() &&
               std::all_of(now.begin(), now.end(), [value](uint8_t sample) { return sample == value; });
    };
    Check(all(refers, 5), "FromMemory refers to the caller's pixels");
    Check(all(owns, 9), "FromMemoryCopy has its own");
}

}  // namespace

int main() {
    std::cout << "PixelFX owned pixels tests\n==========================\n";
    if (!UCImageRaster::InitializeImageSubsysterm("PixelFXOwnedPixelsTest")) return 1;
    try {
        TestFromMemory();
        TestLayer();
        TestProtectedPdf();
    } catch (const std::exception& e) {
        std::cout << "  [FAIL] " << e.what() << std::endl;
        ++g_failures;
    }
    std::cout << "\n" << (g_failures ? std::to_string(g_failures) + " test(s) FAILED\n"
                                     : std::string("All owned pixels tests passed.\n"));
    return g_failures ? 1 : 0;
}
