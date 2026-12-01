// Tests/VectorFractalTest.cpp
// Fractal clouds (UltraCanvasVectorFractal.h) and Picture transparencies:
//   - a cloud is the same for the same seed and different for another, it
//     uses the whole grey range, and it tiles (its last column runs on into
//     its first as smoothly as any two neighbouring columns);
//   - a fractal fill draws in colours between its start and end colour;
//   - a Picture transparency takes the picture's brightness as the level:
//     under its black half the shape stays, under its white half it is gone;
//   - XAR keeps a fractal fill's parameters (TAG_FRACTALFILL), a fractal
//     transparency's (TAG_FRACTALTRANSPARENTFILL) and a bitmap transparency
//     (TAG_BITMAPTRANSPARENTFILL), which draws the same after the round trip.
//
// Usage: VectorFractalTest
// Exit code is the number of failed checks.
// Version: 1.0.0
// Last Modified: 2026-11-29
// Author: UltraCanvas Framework

#include "UltraCanvasVectorFormatsPlugin.h"
#include "UltraCanvasVectorRaster.h"
#include "UltraCanvasRasterLayer.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasClipboardDib.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextUtils.h"
#include "DataFormats/UltraCanvasVectorStorage.h"
#include "DataFormats/UltraCanvasVectorFractal.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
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

std::shared_ptr<UCRasterLayer> Draw(const VectorDocument& doc) {
    VectorRasterOptions o;
    o.width = 100;
    o.height = 100;
    o.background = RasterPixel(255, 255, 255, 255);
    std::string error;
    return RasterizeVectorDocument(doc, o, error);
}

std::shared_ptr<VectorDocument> Square(std::shared_ptr<VectorRect>* out = nullptr) {
    auto doc = std::make_shared<VectorDocument>();
    doc->Size = Size2Dd{100, 100};
    doc->ViewBox = Rect2Dd(0, 0, 100, 100);
    auto layer = doc->AddLayer("Layer 1");
    auto rect = std::make_shared<VectorRect>();
    rect->Bounds = Rect2Dd(0, 0, 100, 100);
    layer->AddChild(rect);
    if (out) *out = rect;
    return doc;
}

const VectorElement* FirstShape(const VectorDocument& doc) {
    for (const auto& l : doc.Layers)
        if (l && !l->Children.empty()) return l->Children.front().get();
    return nullptr;
}

// A 2 x 1 picture: black on the left, white on the right.
std::string BlackWhite() {
    ClipboardDib::RgbaImage image;
    image.width = 2;
    image.height = 1;
    image.pixels = {0, 0, 0, 255, 255, 255, 255, 255};
    std::vector<uint8_t> png;
    ClipboardDib::EncodePng(image, png);
    return "data:image/png;base64," + Base64Encode(png, false);
}

double ColumnStep(const std::vector<uint8_t>& v, int n, int a, int b) {
    double sum = 0;
    for (int y = 0; y < n; ++y) sum += std::abs(int(v[y * n + a]) - int(v[y * n + b]));
    return sum / n;
}

}  // namespace

int main() {
    UCImage::InitializeImageSubsysterm("VectorFractalTest");
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "uc-fractal-test";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);

    std::printf("--- the cloud ---\n");
    FractalParameters fp;
    fp.Seed = 1234;
    fp.Resolution = 128;
    int n = 0, n2 = 0, n3 = 0;
    const auto a = FractalCloudValues(fp, n);
    const auto b = FractalCloudValues(fp, n2);
    FractalParameters other = fp;
    other.Seed = 99;
    const auto c = FractalCloudValues(other, n3);
    Check(n == 128 && a.size() == 128u * 128u, "128 x 128 values");
    Check(a == b, "the same seed gives the same cloud");
    Check(a != c, "another seed gives another");
    uint8_t lo = 255, hi = 0;
    for (uint8_t v : a) { lo = std::min(lo, v); hi = std::max(hi, v); }
    Check(lo == 0 && hi == 255, "it spans the whole grey range");
    double inside = 0;
    for (int x = 0; x + 1 < n; ++x) inside += ColumnStep(a, n, x, x + 1);
    inside /= n - 1;
    const double wrap = ColumnStep(a, n, n - 1, 0);
    Check(wrap < inside * 3.0, "it tiles: the last column runs on into the first (" + std::to_string(wrap) +
                                   " against " + std::to_string(inside) + " between neighbours)");

    std::printf("--- a fractal fill ---\n");
    {
        std::shared_ptr<VectorRect> rect;
        auto doc = Square(&rect);
        fp.StartColour = Color(255, 0, 0, 255);
        fp.EndColour = Color(0, 0, 255, 255);
        rect->Style.Fill = MakeFractalFill(fp, Point2Dd(0, 0), Point2Dd(100, 0), Point2Dd(0, 100));
        auto layer = Draw(*doc);
        bool between = layer != nullptr;
        for (int i = 0; between && i < 100; i += 9) {
            const RasterPixel p = layer->GetPixel(i, (i * 7) % 100);
            between = p.g < 30 && p.r + p.b > 200;
        }
        Check(between, "it draws in colours between red and blue");
        const PatternData* pattern = PatternOf(rect->Style.Fill);
        Check(pattern && pattern->Fractal && pattern->Fractal->Seed == 1234, "it keeps its parameters");
    }

    std::printf("--- a picture transparency ---\n");
    {
        std::shared_ptr<VectorRect> rect;
        auto doc = Square(&rect);
        rect->Style.Fill = Color(255, 0, 0, 255);
        TransparencyData t;
        t.Shape = TransparencyShape::Picture;
        t.Picture = MakeBitmapFill(BlackWhite(), "image/png", 2, 1, Rect2Dd(0, 0, 100, 100));
        t.Stops = {{0.0, 0.0f}, {1.0, 1.0f}};
        rect->Style.Transparency = t;
        auto layer = Draw(*doc);
        const RasterPixel left = layer ? layer->GetPixel(20, 50) : RasterPixel();
        const RasterPixel right = layer ? layer->GetPixel(80, 50) : RasterPixel();
        Check(left.r > 200 && left.g < 60, "under the black half the shape stays");
        Check(right.r > 200 && right.g > 200 && right.b > 200, "under the white half it is gone");

        auto xar = UltraCanvasVectorFormatsPlugin::CreateConverterForExtension("xar");
        if (xar && xar->CanExport() && xar->CanImport()) {
            const std::string path = PathToUtf8(dir / "picture-transparency.xar");
            Check(UltraCanvasVectorFormatsPlugin::SaveVectorDocument(*doc, path), "XAR: written");
            auto back = UltraCanvasVectorFormatsPlugin::LoadVectorDocument(path);
            const VectorElement* e = back ? FirstShape(*back) : nullptr;
            Check(e && e->Style.Transparency && e->Style.Transparency->IsPicture(), "XAR: still a picture transparency");
            auto layer2 = back ? Draw(*back) : nullptr;
            const RasterPixel l2 = layer2 ? layer2->GetPixel(20, 50) : RasterPixel();
            const RasterPixel r2 = layer2 ? layer2->GetPixel(80, 50) : RasterPixel();
            Check(l2.r > 200 && l2.g < 60 && r2.g > 200, "XAR: it draws the same");
        } else {
            std::printf("  [SKIP] no XAR converter in this build\n");
        }
    }

    std::printf("--- XAR fractals ---\n");
    auto xar = UltraCanvasVectorFormatsPlugin::CreateConverterForExtension("xar");
    if (!xar || !xar->CanExport() || !xar->CanImport()) {
        std::printf("  [SKIP] no XAR converter in this build\n");
    } else {
        std::shared_ptr<VectorRect> rect;
        auto doc = Square(&rect);
        FractalParameters f;
        f.Seed = 4242;
        f.Graininess = 3.5f;
        f.Gravity = 0.5f;
        f.StartColour = Color(0, 128, 0, 255);
        f.EndColour = Color(255, 255, 0, 255);
        rect->Style.Fill = MakeFractalFill(f, Point2Dd(10, 10), Point2Dd(60, 10), Point2Dd(10, 60));
        rect->Style.Transparency = MakeFractalTransparency(f, 0.0f, 0.5f, Point2Dd(0, 0), Point2Dd(50, 0), Point2Dd(0, 50));
        const std::string path = PathToUtf8(dir / "fractal.xar");
        Check(UltraCanvasVectorFormatsPlugin::SaveVectorDocument(*doc, path), "written");
        auto back = UltraCanvasVectorFormatsPlugin::LoadVectorDocument(path);
        const VectorElement* e = back ? FirstShape(*back) : nullptr;
        const PatternData* p = e ? PatternOf(e->Style.Fill) : nullptr;
        Check(p && p->Fractal, "the fill comes back a fractal fill");
        if (p && p->Fractal) {
            Check(p->Fractal->Seed == 4242 && std::abs(p->Fractal->Graininess - 3.5f) < 1e-3f &&
                  std::abs(p->Fractal->Gravity - 0.5f) < 1e-3f, "with its seed, graininess and gravity");
            Check(p->Fractal->StartColour == f.StartColour && p->Fractal->EndColour == f.EndColour, "and its colours");
            Point2Dd tl, tr, bl;
            Check(PatternTileCorners(*p, Rect2Dd(0, 0, 100, 100), tl, tr, bl) && std::abs(tl.x - 10) < 0.01 &&
                  std::abs(tr.x - 60) < 0.01 && std::abs(bl.y - 60) < 0.01, "on its tile");
        }
        const TransparencyData* t = e && e->Style.Transparency ? &*e->Style.Transparency : nullptr;
        Check(t && t->IsPicture() && t->Picture->Fractal && t->Picture->Fractal->Seed == 4242,
              "the transparency comes back a fractal transparency");
        Check(t && t->Stops.size() == 2 && std::abs(t->Stops.back().Level - 0.5f) < 0.01f, "with its levels");
    }

    std::printf("%d failure(s)\n", failures);
    return failures;
}
