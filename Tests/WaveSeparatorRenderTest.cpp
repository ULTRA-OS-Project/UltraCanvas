// Tests/WaveSeparatorRenderTest.cpp
// UltraCanvasWaveSeparator drawn into an offscreen surface: its two colours
// on their sides of the curve, and the strip a negative margin lays over the
// group before it, which the separator must leave as that group painted it -
// a bar button's hover highlight reaches into that strip.
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "UltraCanvasWaveSeparator.h"
#include "UltraCanvasRenderContext.h"

#include <cairo/cairo.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

const Color kBefore(0, 0, 255);      // the group before the separator
const Color kAfter(255, 0, 0);       // the group after it
const Color kHighlight(0, 255, 0);   // what the group before painted in the strip

// A surface painted in the highlight colour, standing for the group that was
// drawn before the separator.
struct Canvas {
    std::unique_ptr<IRenderContext> ctx;
    cairo_t* cr = nullptr;

    Canvas(int w, int h) {
        ctx = CreateRenderContext(Size2Di(w, h), nullptr);
        if (!ctx) return;
        cr = static_cast<cairo_t*>(ctx->GetNativeContext());
        if (!cr) return;
        cairo_save(cr);
        cairo_set_source_rgb(cr, 0.0, 1.0, 0.0);
        cairo_paint(cr);
        cairo_restore(cr);
    }

    Color At(double x, double y) const {
        cairo_surface_t* s = cairo_get_target(cr);
        cairo_surface_flush(s);
        const unsigned char* data = cairo_image_surface_get_data(s);
        const int stride = cairo_image_surface_get_stride(s);
        const auto px = *reinterpret_cast<const uint32_t*>(
                data + static_cast<int>(std::lround(y)) * stride + static_cast<int>(std::lround(x)) * 4);
        return Color((px >> 16) & 0xFF, (px >> 8) & 0xFF, px & 0xFF, 255);
    }
};

bool Near(const Color& a, const Color& b, int tolerance = 12) {
    return std::abs(a.r - b.r) <= tolerance && std::abs(a.g - b.g) <= tolerance &&
           std::abs(a.b - b.b) <= tolerance;
}

std::shared_ptr<UltraCanvasWaveSeparator> MakeWave(bool vertical, float crossSize, float length) {
    auto wave = CreateWaveSeparator("wave", vertical, kBefore, kAfter, length);
    // No container lays it out here: give it the size a bar would.
    if (vertical) wave->SetElementSize(Size2Df(crossSize, length));
    else          wave->SetElementSize(Size2Df(length, crossSize));
    return wave;
}

void TestVerticalPlain() {
    std::cout << "\nA vertical bar's separator, no overlap\n";
    Canvas canvas(52, 36);
    if (!canvas.cr) { Check(false, "no context"); return; }
    auto wave = MakeWave(true, 52, 36);
    wave->Render(canvas.ctx.get(), Rect2Df(0, 0, 52, 36));

    // Unflipped: the curve runs from the left edge at the top to the right
    // edge at the bottom, the group above owning the top right.
    Check(Near(canvas.At(46, 3), kBefore), "the top right is the colour of the group before");
    Check(Near(canvas.At(5, 32), kAfter), "the bottom left is the colour of the group after");
    Check(Near(canvas.At(26, 1), kBefore), "the first rows are painted, in the colour of the group before");
}

void TestVerticalOverlap() {
    std::cout << "\nA vertical bar's separator, 4 px over the group above\n";
    Canvas canvas(52, 36);
    if (!canvas.cr) { Check(false, "no context"); return; }
    auto wave = MakeWave(true, 52, 36);
    wave->SetMargin(-4, 0, 0, 0);
    wave->Render(canvas.ctx.get(), Rect2Df(0, 0, 52, 36));

    // The bar button's box is centred in the bar: its highlight spans x 6..46
    // of 52 and reaches into the first four rows.
    Check(Near(canvas.At(8, 1), kHighlight), "the strip keeps what the group painted, at the highlight's left");
    Check(Near(canvas.At(26, 2), kHighlight), "and in its middle");
    Check(Near(canvas.At(44, 3), kHighlight), "and at its right, down to the strip's last row");
    Check(Near(canvas.At(46, 6), kBefore), "below the strip the group before's colour is painted");
    Check(Near(canvas.At(5, 32), kAfter), "and the group after's past the curve");
}

void TestVerticalFlippedOverlap() {
    std::cout << "\nThe same, flipped\n";
    Canvas canvas(52, 36);
    if (!canvas.cr) { Check(false, "no context"); return; }
    auto wave = MakeWave(true, 52, 36);
    wave->SetFlipped(true);
    wave->SetMargin(-4, 0, 0, 0);
    wave->Render(canvas.ctx.get(), Rect2Df(0, 0, 52, 36));

    Check(Near(canvas.At(8, 3), kHighlight), "the strip keeps what the group painted, at the left");
    Check(Near(canvas.At(44, 1), kHighlight), "and at the right");
    Check(Near(canvas.At(5, 6), kBefore), "below the strip the group before's colour is painted");
    Check(Near(canvas.At(46, 32), kAfter), "and the group after's past the curve");
}

void TestHorizontalOverlap() {
    std::cout << "\nA horizontal bar's separator, 4 px over the group to its left\n";
    Canvas canvas(36, 52);
    if (!canvas.cr) { Check(false, "no context"); return; }
    auto wave = MakeWave(false, 52, 36);
    wave->SetMargin(0, 0, 0, -4);
    wave->Render(canvas.ctx.get(), Rect2Df(0, 0, 36, 52));

    Check(Near(canvas.At(1, 8), kHighlight), "the strip keeps what the group painted, at the top");
    Check(Near(canvas.At(2, 26), kHighlight), "and in its middle");
    Check(Near(canvas.At(3, 44), kHighlight), "and at the bottom, out to the strip's last column");
    Check(Near(canvas.At(6, 46), kBefore), "past the strip the group before's colour is painted");
    Check(Near(canvas.At(32, 5), kAfter), "and the group after's past the curve");
}

void TestOtherMarginsDoNotOpenAStrip() {
    std::cout << "\nA margin on the side of the group after it\n";
    Canvas canvas(52, 36);
    if (!canvas.cr) { Check(false, "no context"); return; }
    auto wave = MakeWave(true, 52, 36);
    // That group is painted after the separator and covers the overlap
    // itself, so the separator paints all of its own box.
    wave->SetMargin(0, 0, -4, 0);
    wave->Render(canvas.ctx.get(), Rect2Df(0, 0, 52, 36));

    Check(Near(canvas.At(26, 1), kBefore), "the first rows are painted");
    Check(Near(canvas.At(5, 34), kAfter), "and the last");
}

} // namespace

int main() {
    std::cout << "UltraCanvasWaveSeparator render test\n";
    TestVerticalPlain();
    TestVerticalOverlap();
    TestVerticalFlippedOverlap();
    TestHorizontalOverlap();
    TestOtherMarginsDoNotOpenAStrip();
    std::cout << "\n" << (g_failures == 0 ? "All checks passed" : std::to_string(g_failures) + " check(s) failed")
              << "\n";
    return g_failures == 0 ? 0 : 1;
}
