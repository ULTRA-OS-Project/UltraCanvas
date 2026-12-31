// Tests/UltraPaintAdjustStackTest.cpp
// The stack of adjustments behind UltraPaint's Adjust panel
// (Apps/UltraPaint/UltraPaintAdjustments.h): every adjustment of the filter
// catalogue, the curves, Tint and Colour to Alpha, held at the panel's values and
// applied in one fixed order as one operation.
//
//  1. The order: what mends the picture first, tone, colour, effects,
//     conversions, Tint, Colour to Alpha last - and every "Adjust" filter of the
//     catalogue in it exactly once, so one added there is not left out.
//  2. Neutral until something moves: a slider step by its values, an effect
//     and a toggle by their switch, the curves by their points, Tint by its
//     strength, Colour to Alpha by its switch and its transparency.
//  3. Reset, of one step and of all.
//  4. Compose (with libvips): nothing for a neutral stack; the steps in the
//     stack's order whatever order they were set in; copies, so the stack
//     may change while the operation is in use.
//  5. Tint (with libvips): on a picture that is greyed or inverted too.
//  6. The colour Tint starts with.
//
// Usage: UltraPaintAdjustStackTest
// Exit code is the number of failed checks.
// Version: 1.1.0 - Tint
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraPaintAdjustments.h"
#include "UltraCanvasRasterLayer.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int checks = 0, failures = 0;

void Check(bool ok, const std::string& what) {
    ++checks;
    if (!ok) ++failures;
    std::printf("%s: %s\n", ok ? "  ok" : "FAIL", what.c_str());
}

int IndexOf(const std::vector<std::string>& order, const std::string& id) {
    const auto it = std::find(order.begin(), order.end(), id);
    return it == order.end() ? -1 : static_cast<int>(it - order.begin());
}

} // namespace

int main() {
    std::printf("1. the order of the steps\n");
    {
        PaintAdjustStack stack;
        const std::vector<std::string>& order = stack.Order();
        Check(!order.empty() && order.front() == "auto-contrast", "Auto Contrast is first: it mends the picture the rest works on");
        Check(order.back() == PaintAdjustStack::ColourToAlphaId(), "Colour to Alpha is last, on the result");
        Check(IndexOf(order, "levels") < IndexOf(order, "brightness-contrast") &&
              IndexOf(order, "brightness-contrast") < IndexOf(order, "curves") &&
              IndexOf(order, "curves") < IndexOf(order, "hue-saturation"), "tone before colour, the curves between them");
        Check(IndexOf(order, "hue-saturation") < IndexOf(order, "posterize") &&
              IndexOf(order, "solarize") < IndexOf(order, "invert"), "effects after colour, the conversions after them");
        Check(order.size() >= 2 && order[order.size() - 2] == PaintAdjustStack::TintId(),
              "Tint after every adjustment of the catalogue, before Colour to Alpha");
        int adjustFilters = 0;
        bool allOnce = true;
        for (const PaintFilter& f : PaintFilterCatalogue()) {
            if (f.category != "Adjust") continue;
            ++adjustFilters;
            allOnce = allOnce && std::count(order.begin(), order.end(), f.id) == 1 && stack.FilterOf(f.id) == &f;
        }
        Check(adjustFilters >= 12 && allOnce, "every Adjust filter of the catalogue is in the stack exactly once (" +
                                              std::to_string(adjustFilters) + ")");
        Check(static_cast<int>(order.size()) == adjustFilters + 3, "and nothing else but the curves, Tint and Colour to Alpha");
        Check(stack.FilterOf("curves") == nullptr && stack.FilterOf("gaussian-blur") == nullptr,
              "the curves and a filter of another category are no catalogue step");
    }

    std::printf("2. neutral until something moves\n");
    {
        PaintAdjustStack stack;
        Check(stack.IsNeutral() && stack.ChangedSteps().empty(), "a new stack changes nothing");
        const PaintFilter* brightness = stack.FilterOf("brightness-contrast");
        const PaintFilter* posterize = stack.FilterOf("posterize");
        const PaintFilter* invert = stack.FilterOf("invert");
        Check(brightness && PaintAdjustStack::KindOf(*brightness) == PaintAdjustKind::Sliders, "Brightness / Contrast: sliders");
        Check(posterize && PaintAdjustStack::KindOf(*posterize) == PaintAdjustKind::Effect, "Posterize: an effect with a switch");
        Check(invert && PaintAdjustStack::KindOf(*invert) == PaintAdjustKind::Toggle, "Invert: a toggle");

        stack.SetValue("brightness-contrast", 0, 20.0f);
        Check(!stack.IsNeutral("brightness-contrast") && !stack.IsNeutral(), "a moved slider is a change");
        stack.SetValue("brightness-contrast", 0, 0.0f);
        Check(stack.IsNeutral(), "back at its default it is none");
        stack.SetValue("brightness-contrast", 0, 5000.0f);
        Check(stack.Value("brightness-contrast", 0) == 100.0f, "a value is kept inside its parameter's range");
        stack.Reset();

        stack.SetValue("posterize", 0, 8.0f);
        Check(stack.IsNeutral("posterize"), "an effect's value alone changes nothing: it is switched off");
        stack.SetOn("posterize", true);
        Check(!stack.IsNeutral("posterize") && stack.IsOn("posterize"), "switched on it does");
        stack.SetOn("invert", true);
        Check(!stack.IsNeutral("invert"), "a toggle switched on is a change");
        Check(stack.IsOn("brightness-contrast"), "a slider step is always on");
        stack.SetValue("gamma", 0, 2.0f);
        const std::vector<std::string> changed = stack.ChangedSteps();
        Check(changed.size() == 3 && changed[0] == "gamma" && changed[1] == "posterize" && changed[2] == "invert",
              "the changed steps come in the stack's order, not the order they were set in");

        PaintAdjustStack curves;
        curves.curves.rgb.AddPoint(0.5f, 0.7f);
        Check(!curves.IsNeutral(PaintAdjustStack::CurvesId()) && curves.ChangedSteps().size() == 1, "a point on a curve is a change");

        PaintAdjustStack alpha;
        alpha.colourToAlpha.tolerance = 40;
        Check(alpha.IsNeutral(), "Colour to Alpha's values alone change nothing");
        alpha.colourToAlpha.on = true;
        Check(!alpha.IsNeutral(PaintAdjustStack::ColourToAlphaId()), "switched on it does");
        alpha.colourToAlpha.transparency = 0;
        Check(alpha.IsNeutral(), "at no transparency it is neutral again");

        PaintAdjustStack tint;
        tint.tint.colour = Color(0, 90, 200, 255);
        Check(tint.IsNeutral(), "Tint's colour alone changes nothing");
        tint.tint.strength = 1;
        Check(!tint.IsNeutral(PaintAdjustStack::TintId()) && tint.ChangedSteps() == std::vector<std::string>{ "tint" },
              "with a strength it does");
    }

    std::printf("3. reset\n");
    {
        PaintAdjustStack stack;
        stack.SetValue("gamma", 0, 2.0f);
        stack.SetOn("sepia", true);
        stack.curves.red.AddPoint(0.3f, 0.6f);
        stack.colourToAlpha.on = true;
        stack.colourToAlpha.colour = Color(10, 20, 30, 255);
        stack.Reset("gamma");
        Check(stack.IsNeutral("gamma") && !stack.IsNeutral("sepia"), "one step back, the others as they were");
        stack.Reset();
        Check(stack.IsNeutral(), "all back");
        Check(stack.colourToAlpha.colour == Color(10, 20, 30, 255) && !stack.colourToAlpha.on,
              "Colour to Alpha is off again and keeps the colour that was picked");
        stack.tint.colour = Color(0, 90, 200, 255);
        stack.tint.strength = 70;
        stack.Reset();
        Check(stack.tint.strength == 0 && stack.tint.colour == Color(0, 90, 200, 255),
              "Tint is at no strength again and keeps the colour that was picked");
    }

#ifdef HAS_LIBVIPS
    std::printf("4. composed into one operation\n");
    {
        PaintAdjustStack stack;
        Check(!stack.Compose(), "a neutral stack composes nothing");

        // Invert set first, brightness second: applied brightness first.
        // 100 + full brightness is white, inverted black; the other way
        // round it would be 155, then white.
        stack.SetOn("invert", true);
        stack.SetValue("brightness-contrast", 0, 100.0f);
        const PaintAdjustStack::Op op = stack.Compose();
        Check(static_cast<bool>(op), "two changed steps compose an operation");

        UCRasterLayer layer(2, 1, RasterPixel(100, 100, 100, 255));
        layer.SetPixel(1, 0, RasterPixel(100, 100, 100, 128));
        UCRasterLayer result;
        const bool ran = op && result.FromPixelFX(op(layer.ToPixelFX()));
        Check(ran && result.GetWidth() == 2 && result.GetHeight() == 1, "it returns an image of the same size");
        if (ran) {
            const RasterPixel p = result.GetPixel(0, 0);
            Check(p.r == 0 && p.g == 0 && p.b == 0, "brightness before invert: 100 becomes black (" +
                                                    std::to_string(p.r) + ")");
            Check(p.a == 255 && result.GetPixel(1, 0).a == 128, "the alpha is as it was");
        }

        // The operation holds copies of the values.
        stack.Reset();
        UCRasterLayer again;
        const bool reran = op && again.FromPixelFX(op(layer.ToPixelFX()));
        Check(reran && again.GetPixel(0, 0).r == 0, "the operation still does what it was composed for after the stack is reset");

        PaintAdjustStack sepia;
        sepia.SetOn("sepia", true);
        UCRasterLayer toned;
        const PaintAdjustStack::Op tone = sepia.Compose();
        const bool tonedOk = tone && toned.FromPixelFX(tone(layer.ToPixelFX()));
        Check(tonedOk && toned.GetPixel(0, 0).r > toned.GetPixel(0, 0).b, "Sepia alone: a grey becomes warm");
    }

    std::printf("5. tint\n");
    {
        // What a grey picture of level 100 becomes; with `also`, another step beside the tint.
        const auto tinted = [](const Color& colour, int strength, const std::string& also) {
            PaintAdjustStack stack;
            stack.tint.colour = colour;
            stack.tint.strength = strength;
            if (!also.empty()) stack.SetOn(also, true);
            UCRasterLayer layer(1, 1, RasterPixel(100, 100, 100, 200)), result;
            const PaintAdjustStack::Op op = stack.Compose();
            if (!op || !result.FromPixelFX(op(layer.ToPixelFX()))) return RasterPixel(0, 0, 0, 0);
            return result.GetPixel(0, 0);
        };
        const Color blue(40, 80, 220, 255);
        const auto isBlue = [](const RasterPixel& p) { return p.b > p.g + 20 && p.g > p.r; };
        const RasterPixel plain = tinted(blue, 100, "");
        Check(isBlue(plain) && plain.a == 200, "a grey takes the colour, its alpha stays");
        const RasterPixel half = tinted(blue, 50, "");
        Check(isBlue(half) && half.b < plain.b, "at half the strength, less of it");
        Check(isBlue(tinted(blue, 50, "desaturate")), "a picture greyed too still takes the colour");
        Check(isBlue(tinted(blue, 100, "sepia")), "and one in sepia");
        Check(isBlue(tinted(blue, 100, "invert")), "an inverted one takes the colour picked, not its opposite");
    }
#else
    std::printf("4. composed into one operation: skipped, this build has no libvips\n");
#endif

    std::printf("6. the colour Tint starts with\n");
    {
        Check(PaintAdjustTint::ColourFor(Color(0, 90, 200, 255)) == Color(0, 90, 200, 255), "the foreground colour");
        Check(PaintAdjustTint::ColourFor(Color(0, 90, 200, 40)) == Color(0, 90, 200, 255), "opaque, however transparent that is");
        const Color start = PaintAdjustTint::StartColour();
        Check(PaintAdjustTint::ColourFor(Colors::Black) == start && PaintAdjustTint::ColourFor(Colors::White) == start &&
              PaintAdjustTint::ColourFor(Color(120, 124, 118, 255)) == start,
              "black, white and a grey have no hue to give: a warm orange instead");
        Check(PaintAdjustTint().colour == start && PaintAdjustTint().strength == 0, "which is what a new stack holds, at no strength");
    }

    std::printf("UltraPaintAdjustStackTest: %d checks, %d failed\n", checks, failures);
    return failures;
}
