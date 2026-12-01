// core/DataFormats/UltraCanvasVectorFractal.cpp
// Fractal clouds: see include/DataFormats/UltraCanvasVectorFractal.h.
// Version: 1.0.0
// Last Modified: 2026-11-29
// Author: UltraCanvas Framework

#include "DataFormats/UltraCanvasVectorFractal.h"
#include "UltraCanvasClipboardDib.h"   // EncodePng
#include "UltraCanvasTextUtils.h"      // Base64Encode

#include <algorithm>
#include <cmath>

namespace UltraCanvas {
namespace VectorStorage {

namespace {
    // xorshift32: small, fast and the same on every platform (the cloud of a
    // seed must not change with the standard library).
    struct Random {
        uint32_t state;
        explicit Random(uint32_t seed) : state(seed ? seed : 0x9E3779B9u) {}
        uint32_t Next() {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            return state;
        }
        // -1 .. 1
        double Signed() { return (Next() & 0xFFFFFF) / static_cast<double>(0x7FFFFF) - 1.0; }
    };

    int PowerOfTwoSide(int wanted) {
        int n = 16;
        while (n < wanted && n < 1024) n *= 2;
        return n;
    }
}

std::vector<uint8_t> FractalCloudValues(const FractalParameters& params, int& size) {
    const int n = PowerOfTwoSide(params.Resolution);
    size = n;
    std::vector<double> v(static_cast<size_t>(n) * n, 0.0);
    auto at = [&](int x, int y) -> double& {
        x = ((x % n) + n) % n;
        y = ((y % n) + n) % n;
        return v[static_cast<size_t>(y) * n + x];
    };
    Random rnd(params.Seed);
    // How much each finer level adds: a soft cloud at Xara's graininess 1,
    // nearly noise at 10.
    const double roughness = std::clamp(0.38 + 0.057 * params.Graininess, 0.3, 0.95);
    double amplitude = 0.5;
    at(0, 0) = 0.0;
    for (int step = n; step > 1; step /= 2) {
        const int half = step / 2;
        // diamond: the middle of each square from its corners
        for (int y = 0; y < n; y += step)
            for (int x = 0; x < n; x += step) {
                const double avg = (at(x, y) + at(x + step, y) + at(x, y + step) + at(x + step, y + step)) / 4.0;
                at(x + half, y + half) = avg + rnd.Signed() * amplitude;
            }
        // square: the middle of each edge from its four neighbours
        for (int y = 0; y < n; y += half)
            for (int x = (y / half % 2 == 0) ? half : 0; x < n; x += step) {
                const double avg = (at(x - half, y) + at(x + half, y) + at(x, y - half) + at(x, y + half)) / 4.0;
                at(x, y) = avg + rnd.Signed() * amplitude;
            }
        amplitude *= roughness;
    }
    double lo = v[0], hi = v[0];
    for (double d : v) { lo = std::min(lo, d); hi = std::max(hi, d); }
    const double span = hi - lo > 1e-12 ? hi - lo : 1.0;
    // Gravity bends the values toward the light (> 0) or the dark (< 0) end.
    const double exponent = std::pow(2.0, -std::clamp(static_cast<double>(params.Gravity), -4.0, 4.0));
    // Squash stretches the cloud across or down by a whole number of
    // repeats, so the tile still tiles.
    const int sx = params.Squash > 0 ? std::max(1, static_cast<int>(std::lround(std::pow(2.0, params.Squash)))) : 1;
    const int sy = params.Squash < 0 ? std::max(1, static_cast<int>(std::lround(std::pow(2.0, -params.Squash)))) : 1;
    std::vector<uint8_t> out(static_cast<size_t>(n) * n);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const double t = std::pow((at((x * sx) % n, (y * sy) % n) - lo) / span, exponent);
            out[static_cast<size_t>(y) * n + x] = static_cast<uint8_t>(std::clamp(std::lround(t * 255.0), 0L, 255L));
        }
    return out;
}

std::string FractalCloudPicture(const FractalParameters& params, int& size) {
    const std::vector<uint8_t> grey = FractalCloudValues(params, size);
    ClipboardDib::RgbaImage image;
    image.width = image.height = size;
    image.pixels.resize(grey.size() * 4);
    const Color& a = params.StartColour;
    const Color& b = params.EndColour;
    for (size_t i = 0; i < grey.size(); ++i) {
        const int t = grey[i];
        uint8_t* p = &image.pixels[i * 4];
        p[0] = static_cast<uint8_t>(a.r + (b.r - a.r) * t / 255);
        p[1] = static_cast<uint8_t>(a.g + (b.g - a.g) * t / 255);
        p[2] = static_cast<uint8_t>(a.b + (b.b - a.b) * t / 255);
        p[3] = static_cast<uint8_t>(a.a + (b.a - a.a) * t / 255);
    }
    std::vector<uint8_t> png;
    if (!ClipboardDib::EncodePng(image, png)) return std::string();
    return "data:image/png;base64," + Base64Encode(png, false);
}

PatternData MakeFractalFill(const FractalParameters& params, const Point2Dd& topLeft,
                            const Point2Dd& topRight, const Point2Dd& bottomLeft) {
    int size = 0;
    const std::string source = FractalCloudPicture(params, size);
    PatternData p = MakeBitmapFill(source, "image/png", size, size, topLeft, topRight, bottomLeft);
    p.Fractal = params;
    return p;
}

bool RemakeFractalFill(PatternData& pattern, const FractalParameters& params, const Rect2Dd& bounds) {
    Point2Dd tl, tr, bl;
    if (!PatternTileCorners(pattern, bounds, tl, tr, bl)) return false;
    pattern = MakeFractalFill(params, tl, tr, bl);
    return true;
}

TransparencyData MakeFractalTransparency(const FractalParameters& params, float darkLevel, float lightLevel,
                                         const Point2Dd& topLeft, const Point2Dd& topRight,
                                         const Point2Dd& bottomLeft) {
    FractalParameters grey = params;
    grey.StartColour = Color(0, 0, 0, 255);
    grey.EndColour = Color(255, 255, 255, 255);
    TransparencyData t;
    t.Shape = TransparencyShape::Picture;
    t.Picture = MakeFractalFill(grey, topLeft, topRight, bottomLeft);
    t.Stops = {{0.0, darkLevel}, {1.0, lightLevel}};
    return t;
}

} // namespace VectorStorage
} // namespace UltraCanvas
