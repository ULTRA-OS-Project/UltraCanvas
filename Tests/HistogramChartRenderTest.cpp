// Tests/HistogramChartRenderTest.cpp
// The histogram chart drawn offscreen: Combined overlays red, green and blue
// in their own colours and a single channel shows alone; the logarithmic
// scale; the hover read-out; the legend switching a channel off; SetImage
// counting a real decoded picture; All (the luminosity behind the three
// colours); the compact plot without axes; and the end peaks cut off.
//
// With ULTRACANVAS_SCREENSHOT_DIR set, each case is also written there as a
// PNG for a person to look at.
//
// Version: 1.1.0 - All (four channels), SetCompact (the plot alone), SetClipEndPeaks
// Version: 1.0.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework

#include "Plugins/Charts/Engine/Charts/UltraCanvasHistogramChart.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasRenderContext.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cairo/cairo.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

const int W = 640, H = 360;

struct Canvas {
    std::unique_ptr<IRenderContext> ctx;
    cairo_t* cr = nullptr;
    Canvas() {
        ctx = CreateRenderContext(Size2Di(W, H), nullptr);
        if (ctx) cr = static_cast<cairo_t*>(ctx->GetNativeContext());
    }
    Color PixelAt(const Point2Dd& at) const {
        cairo_surface_t* s = cairo_get_target(cr);
        cairo_surface_flush(s);
        const int x = static_cast<int>(std::lround(at.x)), y = static_cast<int>(std::lround(at.y));
        const unsigned char* data = cairo_image_surface_get_data(s);
        const uint32_t p = reinterpret_cast<const uint32_t*>(data + y * cairo_image_surface_get_stride(s))[x];
        return Color((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF, 255);
    }
    void Save(const std::string& name) const {
        const char* dir = std::getenv("ULTRACANVAS_SCREENSHOT_DIR");
        if (!dir || !cr) return;
        const std::string path = std::string(dir) + "/" + name + ".png";
        cairo_surface_write_to_png(cairo_get_target(cr), path.c_str());   // path-string-ok: test output under an ASCII directory the caller chose
        std::cout << "  wrote " << path << "\n";
    }
};

// 1,000 pixels of (200, 60, 30) and 500 of (40, 180, 120): each channel's
// counts sit at known, separate levels.
ImageHistogram TwoColours() {
    std::vector<uint8_t> px;
    for (int i = 0; i < 1000; ++i) px.insert(px.end(), {200, 60, 30});
    for (int i = 0; i < 500; ++i) px.insert(px.end(), {40, 180, 120});
    return ComputeImageHistogram(px.data(), 1500, 1, 4500, HistogramPixelFormat::RGB8);
}

std::shared_ptr<UltraCanvasHistogramChart> Make(Canvas& canvas, HistogramDisplay display) {
    auto chart = CreateHistogramChart("histogram", 0, 0, W, H);
    chart->SetEnableTooltips(false);
    chart->SetAnimateOnDataChange(false);
    chart->SetHistogram(TwoColours());
    chart->SetDisplay(display);
    chart->Render(canvas.ctx.get(), Rect2Df(0, 0, W, H));
    return chart;
}

// The screen point a little above the base of a level's column.
Point2Dd Column(const UltraCanvasHistogramChart& chart, int level, double up = 0.05) {
    const ChartAxis& counts = chart.Axes().At(0);
    const ChartAxis& levels = chart.Axes().At(1);
    return chart.Frame().projection->ToScreen(
        ChartNormalizedPoint(levels.Normalize(level), counts.Normalize(0.0) + up));
}

bool Reddish(const Color& c) { return c.r > c.g + 40 && c.r > c.b + 40; }
bool Greenish(const Color& c) { return c.g > c.r + 30 && c.g > c.b + 20; }
bool Bluish(const Color& c) { return c.b > c.r + 40 && c.b > c.g + 20; }

void TestCombined() {
    std::cout << "\nCombined\n";
    Canvas canvas;
    if (!canvas.ctx) return;
    auto chart = Make(canvas, HistogramDisplay::Combined);
    Check(chart->ShownChannels().size() == 3, "red, green and blue are drawn");
    Check(chart->GetLegend().GetEntryCount() == 3, "with a legend entry each");
    Check(Reddish(canvas.PixelAt(Column(*chart, 200))), "the red column at level 200 is red");
    Check(Greenish(canvas.PixelAt(Column(*chart, 180))), "the green column at level 180 is green");
    Check(Bluish(canvas.PixelAt(Column(*chart, 30))), "the blue column at level 30 is blue");
    const Color empty = canvas.PixelAt(Column(*chart, 100));
    Check(!Reddish(empty) && !Greenish(empty) && !Bluish(empty), "an empty level is left blank");

    std::string tip;
    Check(chart->HitRegionAt(Column(*chart, 200, 0.5), &tip) == 200, "every level is a hit region, the plot's height");
    Check(tip.find("Level 200") == 0 && tip.find("Red: 1,000 pixels") != std::string::npos &&
              tip.find("Green: 0 pixels") != std::string::npos,
          "the read-out names the level and each channel's count");
    Check(chart->DescribeLevel(60).find("(66.67%)") != std::string::npos, "with its share of the pixels");

    chart->OnLegendEntryToggled(1, false);
    Check(chart->ShownChannels().size() == 2, "switching green off in the legend hides it");
    canvas.Save("histogram_combined");
}

void TestSingleChannels() {
    std::cout << "\nOne channel at a time\n";
    Canvas red;
    if (!red.ctx) return;
    auto chart = Make(red, HistogramDisplay::Red);
    Check(chart->ShownChannels().size() == 1 && chart->GetLegend().GetEntryCount() == 0,
          "Red: one channel, no legend");
    Check(Reddish(red.PixelAt(Column(*chart, 200))) && !Greenish(red.PixelAt(Column(*chart, 180))),
          "only the red levels are drawn");
    Check(chart->DescribeLevel(200).find("Green") == std::string::npos, "and the read-out names red alone");
    red.Save("histogram_red");

    Canvas blue;
    auto b = Make(blue, HistogramDisplay::Blue);
    Check(Bluish(blue.PixelAt(Column(*b, 120))) && !Reddish(blue.PixelAt(Column(*b, 200))), "Blue: the blue levels");

    Canvas luma;
    auto l = Make(luma, HistogramDisplay::Luminosity);
    const int l1 = HistogramLuminosity(200, 60, 30), l2 = HistogramLuminosity(40, 180, 120);
    Check(l->GetHistogram().CountAt(HistogramChannel::Luminosity, l1) == 1000 &&
              l->DescribeLevel(l2).find("Luminosity: 500 pixels") != std::string::npos,
          "Luminosity: the pixels' brightness");
    const Color c = luma.PixelAt(Column(*l, l1));
    Check(std::abs(c.r - c.g) < 25 && std::abs(c.g - c.b) < 25 && c.r < 230, "drawn in grey");
    luma.Save("histogram_luminosity");
}

void TestScale() {
    std::cout << "\nScale\n";
    Canvas canvas;
    if (!canvas.ctx) return;
    auto chart = Make(canvas, HistogramDisplay::Combined);
    const double linearTop = chart->Axes().At(0).Normalize(500.0);
    chart->SetScale(HistogramScale::Logarithmic);
    Canvas logCanvas;
    chart->Render(logCanvas.ctx.get(), Rect2Df(0, 0, W, H));
    Check(chart->Axes().At(0).scale == ChartScale::SymLog, "Logarithmic uses the symmetric log scale");
    Check(chart->Axes().At(0).Normalize(500.0) > linearTop + 0.2, "the smaller peak stands much taller");
    Check(std::abs(chart->Axes().At(0).Normalize(0.0) - 0.0) < 1e-9, "and an empty level stays at zero");
    const std::vector<double>& ticks = chart->Axes().At(0).tickValues;
    Check(ticks.size() == 5 && ticks[0] == 0.0 && ticks[1] == 1.0 && ticks[4] == 1000.0,
          "the axis reads in decades: 0, 1, 10, 100, 1K");
    logCanvas.Save("histogram_log");
}

void TestImage() {
    std::cout << "\nSetImage\n";
    // A 4 x 2 picture, encoded as a PNG and decoded the way a file would be.
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 4, 2);
    cairo_t* cr = cairo_create(surface);
    cairo_set_source_rgb(cr, 1.0, 0.0, 0.0);
    cairo_rectangle(cr, 0, 0, 2, 2);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.0, 0.0, 1.0);
    cairo_rectangle(cr, 2, 0, 1, 2);
    cairo_fill(cr);                               // the last column stays transparent
    cairo_destroy(cr);
    std::vector<uint8_t> png;
    cairo_surface_write_to_png_stream(
        surface,
        [](void* closure, const unsigned char* data, unsigned int length) {
            auto* out = static_cast<std::vector<uint8_t>*>(closure);
            out->insert(out->end(), data, data + length);
            return CAIRO_STATUS_SUCCESS;
        },
        &png);
    cairo_surface_destroy(surface);
    auto image = UCImageRaster::LoadFromMemory(png);
    auto chart = CreateHistogramChart("image", 0, 0, W, H);
    const bool counted = chart->SetImage(image);
    const ImageHistogram& h = chart->GetHistogram();
    Check(counted && h.pixelCount == 6, "the decoded picture's six visible pixels are counted (two transparent left out)");
    Check(h.CountAt(HistogramChannel::Red, 255) == 4 && h.CountAt(HistogramChannel::Blue, 255) == 2,
          "four red and two blue");
    Check(!chart->SetImage(nullptr) && chart->GetHistogram().Empty(), "no image: an empty histogram");
}

// All: the luminosity behind red, green and blue - every channel and the
// overall one at once.
void TestAll() {
    std::cout << "\nAll\n";
    Canvas canvas;
    if (!canvas.ctx) return;
    auto chart = Make(canvas, HistogramDisplay::All);
    const std::vector<HistogramChannel> shown = chart->ShownChannels();
    Check(shown.size() == 4 && shown.front() == HistogramChannel::Luminosity,
          "four channels are drawn, the luminosity first: behind the three colours");
    Check(chart->GetLegend().GetEntryCount() == 4, "with a legend entry each");
    Check(Reddish(canvas.PixelAt(Column(*chart, 200))), "the red column at level 200 is red");
    const int luma = HistogramLuminosity(200, 60, 30);
    const Color grey = canvas.PixelAt(Column(*chart, luma));
    Check(std::abs(grey.r - grey.g) < 25 && std::abs(grey.g - grey.b) < 25 && grey.r < 230,
          "and the luminosity's column at its own level is grey");
    Check(chart->DescribeLevel(luma).find("Luminosity: 1,000 pixels") != std::string::npos &&
              chart->DescribeLevel(200).find("Red: 1,000 pixels") != std::string::npos,
          "the read-out names all four");
    chart->OnLegendEntryToggled(3, false);
    Check(chart->ShownChannels().size() == 3, "the legend's fourth entry switches the luminosity off");
    canvas.Save("histogram_all");
}

// Compact: the plot alone - no axes, labels or legend - for a tool panel.
void TestCompact() {
    std::cout << "\nCompact\n";
    Canvas wide;
    if (!wide.ctx) return;
    auto full = Make(wide, HistogramDisplay::All);
    const double fullLeft = Column(*full, 0).x, fullBase = Column(*full, 0, 0.0).y;

    Canvas canvas;
    auto chart = CreateHistogramChart("compact", 0, 0, W, H);
    chart->SetEnableTooltips(false);
    chart->SetAnimateOnDataChange(false);
    chart->SetCompact(true);
    chart->SetHistogram(TwoColours());
    chart->SetDisplay(HistogramDisplay::All);
    chart->Render(canvas.ctx.get(), Rect2Df(0, 0, W, H));
    Check(chart->IsCompact() && !chart->Axes().At(0).visible && !chart->Axes().At(1).visible, "the two axes are not drawn");
    Check(!chart->Axes().At(0).showTickLabels && chart->Axes().At(1).title.empty(), "nor their labels and titles");
    Check(chart->GetLegend().GetEntryCount() == 4 && chart->ShownChannels().size() == 4,
          "the four channels are still drawn");
    const double left = Column(*chart, 0).x, base = Column(*chart, 0, 0.0).y;
    Check(left < fullLeft - 10 && base > fullBase + 10,
          "the plot takes the room the axes had (from " + std::to_string(static_cast<int>(fullLeft)) + " to " +
              std::to_string(static_cast<int>(left)) + " px at the left)");
    std::string tip;
    Check(chart->HitRegionAt(Column(*chart, 200, 0.5), &tip) == 200, "the level under the pointer still reads out");
    canvas.Save("histogram_compact");
}

// SetClipEndPeaks: the pile-ups at level 0 and 255 no longer set the scale.
void TestClipEndPeaks() {
    std::cout << "\nClipped end peaks\n";
    // 100 mid-grey pixels and 10,000 pure white ones: blown highlights.
    std::vector<uint8_t> px;
    for (int i = 0; i < 100; ++i) px.insert(px.end(), {128, 128, 128});
    for (int i = 0; i < 10000; ++i) px.insert(px.end(), {255, 255, 255});
    const ImageHistogram blown = ComputeImageHistogram(px.data(), 10100, 1, 30300, HistogramPixelFormat::RGB8);

    Canvas canvas;
    if (!canvas.ctx) return;
    auto chart = CreateHistogramChart("clipped", 0, 0, W, H);
    chart->SetEnableTooltips(false);
    chart->SetAnimateOnDataChange(false);
    chart->SetHistogram(blown);
    chart->SetDisplay(HistogramDisplay::Luminosity);
    chart->Render(canvas.ctx.get(), Rect2Df(0, 0, W, H));
    const double flat = chart->Axes().At(0).Normalize(100.0);
    Check(!chart->GetClipEndPeaks() && flat < 0.05, "off (the default): the white pile-up flattens the mid-grey to a line");

    chart->SetClipEndPeaks(true);
    chart->Render(canvas.ctx.get(), Rect2Df(0, 0, W, H));
    const double tall = chart->Axes().At(0).Normalize(100.0);
    Check(tall > 0.6, "on: the scale ends at the tallest level between the ends, and the mid-grey stands tall");
    Check(chart->Axes().At(0).Normalize(10000.0) > 1.0, "the white pile-up is past the top of the axis");
    const Color top = canvas.PixelAt(Column(*chart, 255, 0.9));
    Check(std::abs(top.r - top.g) < 25 && top.r < 230, "and drawn up to the plot's top, cut off there");
    // A pile-up beside the last level - a saturated channel after a
    // conversion's rounding - is an end peak too.
    std::vector<uint8_t> beside;
    for (int i = 0; i < 100; ++i) beside.insert(beside.end(), {128, 128, 128});
    for (int i = 0; i < 9000; ++i) beside.insert(beside.end(), {2, 2, 2});
    chart->SetHistogram(ComputeImageHistogram(beside.data(), 9100, 1, 27300, HistogramPixelFormat::RGB8));
    chart->Render(canvas.ctx.get(), Rect2Df(0, 0, W, H));
    Check(chart->Axes().At(0).Normalize(100.0) > 0.6, "a pile-up two levels from the end is cut off as well");
    chart->SetHistogram(blown);
    chart->Render(canvas.ctx.get(), Rect2Df(0, 0, W, H));
    Check(chart->DescribeLevel(255).find("10,000 pixels") != std::string::npos,
          "its read-out still gives the true count (" + chart->DescribeLevel(255) + ")");

    // Nothing between the ends: the full scale stays.
    std::vector<uint8_t> two;
    for (int i = 0; i < 50; ++i) two.insert(two.end(), {0, 0, 0});
    for (int i = 0; i < 80; ++i) two.insert(two.end(), {255, 255, 255});
    chart->SetHistogram(ComputeImageHistogram(two.data(), 130, 1, 390, HistogramPixelFormat::RGB8));
    chart->Render(canvas.ctx.get(), Rect2Df(0, 0, W, H));
    Check(chart->Axes().At(0).Normalize(80.0) <= 1.0, "a picture of nothing but black and white keeps the full scale");

    // Counts of every length are grouped in threes from the right.
    for (const auto& [count, text] : std::vector<std::pair<int, std::string>>{
             {7, "7 pixels"}, {42, "42 pixels"}, {999, "999 pixels"}, {1000, "1,000 pixels"}, {12345, "12,345 pixels"},
             {123456, "123,456 pixels"}, {1234567, "1,234,567 pixels"}}) {
        std::vector<uint8_t> grey(static_cast<size_t>(count) * 3, 90);
        chart->SetHistogram(ComputeImageHistogram(grey.data(), count, 1, count * 3, HistogramPixelFormat::RGB8));
        Check(chart->DescribeLevel(90).find(": " + text) != std::string::npos, "a count reads \"" + text + "\"");
    }
    canvas.Save("histogram_clipped");
}

} // namespace

int main(int, char** argv) {
    // English numbers, whatever machine the test runs on.
    UltraCanvas::UltraLocalisation::OverrideSystemFormats(UltraCanvas::UltraLocalisation::LanguageFormats("en"));
    std::cout << "UltraCanvas histogram chart\n";
    UCImage::InitializeImageSubsysterm(argv[0]);   // the decoder SetImage's picture goes through
    TestCombined();
    TestSingleChannels();
    TestScale();
    TestImage();
    TestAll();
    TestCompact();
    TestClipEndPeaks();
    std::cout << "\n" << (g_failures == 0 ? "All checks passed." : "Some checks FAILED.") << "\n";
    return g_failures == 0 ? 0 : 1;
}
