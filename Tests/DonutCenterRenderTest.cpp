// Tests/DonutCenterRenderTest.cpp
// The number and the caption in the hole of a donut chart
// (UltraCanvasPieChartElement::SetCenterKPI), drawn offscreen. A caption that
// is too wide for the hole - a word another language writes longer - is left
// out; it used to take the number with it, and the ring was empty. A number a
// little too wide - "77%" in DejaVu Sans, where a system has no Arial - is
// drawn smaller.
// Version: 1.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "Plugins/Charts/UltraCanvasPieChart.h"
#include "UltraCanvasRenderContext.h"

#include <cairo/cairo.h>

#include <cstdint>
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

constexpr int kSize = 128;

// How many dark pixels the hole's middle shows with this number and caption:
// the ring is light, so only the text is dark.
int TextPixels(const std::string& number, const std::string& caption, float size = 15.0f) {
    auto ctx = CreateRenderContext(Size2Di(kSize, kSize), nullptr);
    if (!ctx) return -1;
    auto* cr = static_cast<cairo_t*>(ctx->GetNativeContext());
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_paint(cr);

    UltraCanvasPieChartElement pie("pie", 0, 0, kSize, kSize);
    pie.SetDonutMode(true);
    pie.SetInnerRadius(0.52f);
    pie.SetLabelPosition(LabelPosition::NoLabels);
    pie.SetCenterFont("Arial", size, FontWeight::Bold);
    pie.SetCenterTextColor(Color(0, 0, 0, 255));
    auto data = std::make_shared<ChartDataVector>();
    data->LoadFromArray({ChartDataPoint(1, 1.0, 0, "All", 1.0, Color(220, 220, 220, 255))});
    pie.SetDataSource(data);
    pie.SetCenterKPI(number, caption);
    pie.Render(ctx.get(), Rect2Di(0, 0, kSize, kSize));

    cairo_surface_t* surface = cairo_get_target(cr);
    cairo_surface_flush(surface);
    const unsigned char* bytes = cairo_image_surface_get_data(surface);
    const int stride = cairo_image_surface_get_stride(surface);
    int dark = 0;
    for (int y = kSize / 4; y < kSize * 3 / 4; ++y) {
        const auto* row = reinterpret_cast<const uint32_t*>(bytes + y * stride);
        for (int x = kSize / 4; x < kSize * 3 / 4; ++x)
            if (((row[x] >> 16) & 0xFF) < 100 && ((row[x] >> 8) & 0xFF) < 100) ++dark;
    }
    return dark;
}

} // namespace

int main() {
    std::cout << "Donut centre\n";
    const int nothing = TextPixels("", "");
    const int number = TextPixels("77%", "");
    const int both = TextPixels("77%", "used");
    const int tooWide = TextPixels("77%", "a caption far too wide for the hole");
    const int numberTooWide = TextPixels("a number far too wide for the hole", "used");
    // Too wide by a few pixels in any of the fonts that stand in for Arial, by
    // half in the second.
    const int slightly = TextPixels("77%", "", 18.0f);
    const int twice = TextPixels("77%", "", 36.0f);
    std::cout << "  dark pixels: " << nothing << ", " << number << ", " << both << ", "
              << tooWide << ", " << numberTooWide << ", " << slightly << ", " << twice << "\n";
    Check(nothing == 0, "an empty centre shows no text");
    Check(number > 0, "a number alone is drawn");
    Check(both > number, "a caption that fits is drawn with it");
    Check(tooWide == number, "a caption too wide is left out, and the number is drawn as if alone");
    Check(numberTooWide == 0, "a number too wide is not drawn over the ring");
    Check(slightly > 0, "a number a little too wide is drawn smaller");
    Check(twice == 0, "one that would become too small to read is not drawn");
    std::cout << "\n" << (g_failures == 0 ? "All checks passed." : "Some checks FAILED.") << "\n";
    return g_failures == 0 ? 0 : 1;
}
