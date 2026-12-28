// Tests/GaugeClockDesignsTest.cpp
// The clock designs of UltraCanvasGaugeDiagramElement
// (UltraCanvasGaugeClockDesigns.h): their ids and names, the time in figures
// with 12 and with 24 hours, and every design drawn offscreen at a time that
// stands still - something is there, the seconds only when they are wanted,
// and nothing outside the box. The element's own setters are drawn too.
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "Plugins/Diagrams/UltraCanvasGaugeClockDesigns.h"
#include "Plugins/Diagrams/UltraCanvasGaugeDiagramElement.h"
#include "UltraCanvasRenderContext.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cairo/cairo.h>

#include <cstdint>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

std::tm At(int hour, int minute, int second) {
    std::tm t = {};
    t.tm_year = 126;
    t.tm_mon = 11;
    t.tm_mday = 28;
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_sec = second;
    return t;
}

constexpr int kSide = 220;

// A design in a box of `side` in the middle of a white picture: its pixels.
std::vector<uint32_t> Draw(GaugeClockDesign design, double side, const std::tm& time, bool seconds,
                           GaugeClockHours hours = GaugeClockHours::TwentyFour) {
    auto ctx = CreateRenderContext(Size2Di(kSide, kSide), nullptr);
    auto* cr = static_cast<cairo_t*>(ctx->GetNativeContext());
    cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_paint(cr);
    GaugeClockLook look;
    look.seconds = seconds;
    look.hours = hours;
    const double at = (kSide - side) / 2;
    DrawGaugeClock(ctx.get(), design, Rect2Dd(at, at, side, side), time, look);
    cairo_surface_t* surface = cairo_get_target(cr);
    cairo_surface_flush(surface);
    const unsigned char* data = cairo_image_surface_get_data(surface);
    const int stride = cairo_image_surface_get_stride(surface);
    std::vector<uint32_t> pixels;
    for (int y = 0; y < kSide; ++y) {
        const auto* row = reinterpret_cast<const uint32_t*>(data + y * stride);
        pixels.insert(pixels.end(), row, row + kSide);
    }
    return pixels;
}

// How many pixels are not white, inside the box or (outside = true) past its
// edge by more than `slack`.
int Inked(const std::vector<uint32_t>& pixels, double side, bool outside, double slack = 1.5) {
    const double low = (kSide - side) / 2, high = low + side;
    int count = 0;
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) {
            const bool in = x >= low - slack && x <= high + slack && y >= low - slack && y <= high + slack;
            if (in == outside) continue;
            if ((pixels[static_cast<size_t>(y * kSide + x)] & 0xFFFFFF) != 0xFFFFFF) ++count;
        }
    }
    return count;
}

void TestList() {
    std::cout << "The list of designs\n";
    std::set<std::string> ids, names;
    bool back = true;
    for (const GaugeClockDesign design : GetGaugeClockDesigns()) {
        const std::string id = GetGaugeClockDesignId(design);
        ids.insert(id);
        names.insert(GetGaugeClockDesignName(design));
        GaugeClockDesign read = design == GaugeClockDesign::Classic ? GaugeClockDesign::Rings : GaugeClockDesign::Classic;
        back = back && GetGaugeClockDesignById(id, read) && read == design;
    }
    Check(ids.size() == 11 && names.size() == 11 && !ids.count("") && !names.count(""),
          "eleven designs, each with an id and a name of its own");
    Check(back, "an id gives its design back");
    GaugeClockDesign untouched = GaugeClockDesign::Pilot;
    Check(!GetGaugeClockDesignById("sundial", untouched) && untouched == GaugeClockDesign::Pilot,
          "an unknown id changes nothing");
    // Settings files of UltraDesktop hold these since its clock card had designs.
    bool old = true;
    for (const char* id : {"classic", "station", "minimal", "roman", "digital", "rings"}) old = old && ids.count(id) == 1;
    Check(old, "the ids the desktop's clock card saves");
}

void TestFigures() {
    std::cout << "The time in figures\n";
    const auto twelve = GaugeClockHours::Twelve, full = GaugeClockHours::TwentyFour;
    UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats("en"));
    Check(FormatGaugeClockTime(At(0, 5, 9), full) == "00:05" && FormatGaugeClockTime(At(14, 5, 9), full, true) == "14:05:09",
          "24 hours, with and without the seconds");
    Check(FormatGaugeClockTime(At(0, 5, 9), twelve) == "12:05 AM" && FormatGaugeClockTime(At(12, 5, 9), twelve) == "12:05 PM" &&
                  FormatGaugeClockTime(At(14, 5, 9), twelve, true) == "2:05:09 PM",
          "12 hours: midnight and noon are twelve");
    Check(FormatGaugeClockTime(At(14, 5, 9)) == "2:05 PM", "as the region: American English counts 12");
    UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats("de"));
    Check(FormatGaugeClockTime(At(14, 5, 9)) == "14:05", "German counts 24");
    const GaugeClockFigures parts = GetGaugeClockFigures(At(9, 5, 7), full);
    Check(parts.hours == "09" && parts.minutes == "05" && parts.seconds == "07" && parts.half.empty(), "the parts");
}

void TestDrawing() {
    std::cout << "The designs drawn\n";
    for (const GaugeClockDesign design : GetGaugeClockDesigns()) {
        if (design == GaugeClockDesign::Classic) continue;   // the element's own
        const std::string id = GetGaugeClockDesignId(design);
        for (const double side : {200.0, 44.0}) {
            const std::string at = id + " at " + std::to_string(static_cast<int>(side));
            const auto early = Draw(design, side, At(22, 50, 12), true);
            const auto late = Draw(design, side, At(22, 50, 40), true);
            Check(Inked(early, side, false) > side && Inked(early, side, true) == 0, at + ": drawn, inside its box");
            Check((early != late) == HasGaugeClockSeconds(design), at + ": the seconds show if it has them");
            Check(Draw(design, side, At(22, 50, 12), false) == Draw(design, side, At(22, 50, 40), false),
                  at + ": without the seconds it stands still for the minute");
            Check(Draw(design, side, At(22, 50, 12), false) != Draw(design, side, At(22, 51, 12), false),
                  at + ": and moves with it");
        }
        const bool counts = Draw(design, 200, At(22, 50, 12), false) !=
                            Draw(design, 200, At(22, 50, 12), false, GaugeClockHours::Twelve);
        Check(counts == HasGaugeClockFigures(design), id + ": 12 or 24 hours make a difference only to figures");
    }
}

void TestElement() {
    std::cout << "The gauge element's clock\n";
    const auto shown = [](GaugeClockDesign design, bool compact) {
        auto ctx = CreateRenderContext(Size2Di(80, 80), nullptr);
        auto* cr = static_cast<cairo_t*>(ctx->GetNativeContext());
        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        cairo_paint(cr);
        auto gauge = CreateGaugeDiagramElement("clock", 0, 0, 80, 80);
        gauge->SetMode(GaugeMode::AnalogClock);
        gauge->SetShowLabels(false);
        gauge->SetClockDesign(design);
        gauge->SetClockSeconds(false);
        gauge->SetClockCompact(compact);
        gauge->Render(ctx.get(), Rect2Df(0, 0, 80, 80));
        cairo_surface_t* surface = cairo_get_target(cr);
        cairo_surface_flush(surface);
        const unsigned char* data = cairo_image_surface_get_data(surface);
        const int stride = cairo_image_surface_get_stride(surface);
        int top = 80, bottom = -1;
        for (int y = 0; y < 80; ++y) {
            const auto* row = reinterpret_cast<const uint32_t*>(data + y * stride);
            for (int x = 0; x < 80; ++x) {
                if ((row[x] & 0xFFFFFF) == 0xFFFFFF) continue;
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
        return bottom - top + 1;
    };
    Check(shown(GaugeClockDesign::Classic, true) >= 72, "a compact Classic fills the element");
    Check(shown(GaugeClockDesign::Classic, true) > shown(GaugeClockDesign::Classic, false),
          "and is larger than one laid out as a card");
    Check(shown(GaugeClockDesign::Station, false) >= 72, "another design fills it anyway");
    Check(shown(GaugeClockDesign::Figures, false) > 5 && shown(GaugeClockDesign::Figures, false) < 40,
          "figures are a line in its middle");
    Check(GetGaugeClockHeight(GaugeClockDesign::Station, 48) == 48.0f &&
                  GetGaugeClockHeight(GaugeClockDesign::Figures, 48) < 30.0f,
          "a dial is as high as it is wide, figures are not");
}

} // namespace

int main() {
    UltraLocalisation::SetLanguage("en");
    TestList();
    TestFigures();
    TestDrawing();
    TestElement();
    std::cout << (g_failures ? "FAILED: " + std::to_string(g_failures) : std::string("All tests passed")) << "\n";
    return g_failures ? 1 : 0;
}
