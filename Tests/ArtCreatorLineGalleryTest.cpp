// Tests/ArtCreatorLineGalleryTest.cpp
// ArtCreator's line gallery (Apps/ArtCreator/ArtCreatorLineGallery.h): a
// line's style - an arrowhead at either end, a width profile, a brush, a
// style of dashes - put into a stroke by Apply reads back from the stroke
// alone as the same style, which is what shows a line's style in the option
// bar's lists after it was drawn, saved and opened again.
//
//   - every profile, brush and dash style comes back as itself, at any
//     line width;
//   - the dashes are measured in line widths: twice the width, twice the
//     dashes, and SetWidth keeps a pattern's proportions (and is known
//     again afterwards);
//   - dotted is dots: dashes of no length under round caps, which every
//     dashed style has; a solid line keeps the caps it had;
//   - a pattern that is none of the gallery's reads as the line's own, and
//     applying a style that says so leaves it alone;
//   - a stroke without arrowheads leaves the arrow scale as it was;
//   - a brush's stamps take the line's colour.
// Headless.
// Version: 1.0.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "ArtCreatorLineGallery.h"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvas::VectorStorage;
using namespace UltraCanvas::ArtLineGallery;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

namespace {

bool Near(double a, double b, double tolerance = 1e-6) { return std::fabs(a - b) <= tolerance; }

StrokeData Stroke(float width, StrokeLineCap cap = StrokeLineCap::Butt) {
    StrokeData s;
    s.Fill = Color(200, 30, 40, 255);
    s.Width = width;
    s.LineCap = cap;
    return s;
}

// The style a stroke reads as, starting from one that says nothing.
LineStyle StyleRead(const StrokeData& stroke, float scaleBefore = 1.0f) {
    LineStyle style;
    style.arrowScale = scaleBefore;
    Read(stroke, style);
    return style;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   ArtCreator Line Gallery Suite"         << std::endl;
    std::cerr << "========================================" << std::endl;

    // ----- a plain line -----
    {
        StrokeData s = Stroke(2.0f);
        const LineStyle plain = StyleRead(s);
        TEST("a plain stroke reads as no arrowheads, a constant width, no brush, solid",
             plain.startArrow == 0 && plain.endArrow == 0 && plain.profile == 0 && plain.brush == 0 && plain.dash == 0);
        Apply(s, LineStyle());
        TEST("the plain style leaves a stroke plain",
             !s.HasArrowheads() && !s.HasWidthProfile() && !s.HasBrush() && s.DashArray.empty());
        TEST("and its caps as they were", s.LineCap == StrokeLineCap::Butt);
    }

    // ----- width profiles -----
    {
        TEST("a constant width has no profile", Profile(0).empty() && Profile(99).empty() && Profile(-1).empty());
        bool allBack = true;
        for (int i = 0; i < kProfileCount; ++i) {
            StrokeData s = Stroke(3.0f);
            LineStyle style;
            style.profile = i;
            Apply(s, style);
            if (StyleRead(s).profile != i) allBack = false;
            if ((i > 0) != s.HasWidthProfile()) allBack = false;
        }
        TEST("every width profile reads back as itself", allBack);
        const auto toEnd = Profile(1);
        TEST("taper to end starts at the full width and ends at none",
             toEnd.size() == 2 && Near(toEnd.front().T, 0) && Near(toEnd.front().Factor, 1) &&
             Near(toEnd.back().T, 1) && Near(toEnd.back().Factor, 0));
        const auto fromStart = Profile(2);
        TEST("taper from start is its mirror",
             fromStart.size() == 2 && Near(fromStart.front().Factor, 0) && Near(fromStart.back().Factor, 1));
        const auto both = Profile(3);
        TEST("taper both ends is widest in the middle, nothing at the ends",
             both.size() == 3 && Near(both[0].Factor, 0) && Near(both[1].T, 0.5) && Near(both[1].Factor, 1) && Near(both[2].Factor, 0));
        const auto bulge = Profile(4);
        TEST("a bulge is widest in the middle and still a line at the ends",
             bulge.size() == 3 && bulge[0].Factor > 0 && bulge[0].Factor < 1 && Near(bulge[1].Factor, 1) && Near(bulge[0].Factor, bulge[2].Factor));
        // a profile that is none of them
        StrokeData odd = Stroke(3.0f);
        odd.WidthProfile = {{0.0f, 0.2f}, {1.0f, 0.9f}};
        TEST("a profile that is none of the gallery's reads as constant", StyleRead(odd).profile == 0);
    }

    // ----- brushes -----
    {
        TEST("no brush is none", !Brush(0).has_value() && !Brush(-3).has_value());
        bool allBack = true, coloured = true;
        for (int i = 0; i < kBrushCount; ++i) {
            StrokeData s = Stroke(4.0f);
            LineStyle style;
            style.brush = i;
            Apply(s, style);
            if (StyleRead(s).brush != i) allBack = false;
            if ((i > 0) != s.HasBrush()) allBack = false;
            if (i > 0) {
                for (const auto& child : s.Brush->Stamp->Children) {
                    const auto* c = child && child->Style.Fill ? std::get_if<Color>(&*child->Style.Fill) : nullptr;
                    if (!c || c->r != 200 || c->g != 30 || c->b != 40) coloured = false;
                }
            }
        }
        TEST("every brush reads back as itself", allBack);
        TEST("a brush's stamps take the line's colour", coloured);
        const auto fresh = Brush(1);
        const auto* black = fresh && !fresh->Stamp->Children.empty() && fresh->Stamp->Children.front()->Style.Fill
                ? std::get_if<Color>(&*fresh->Stamp->Children.front()->Style.Fill) : nullptr;
        TEST("on its own a brush is black", black && black->r == 0 && black->g == 0 && black->b == 0);
    }

    // ----- dashes -----
    {
        TEST("solid has no dashes", Dashes(0, 2.0f).empty() && Dashes(kDashCount, 2.0f).empty() && Dashes(-1, 2.0f).empty());
        bool allBack = true, capsRound = true;
        for (float width : {0.25f, 1.0f, 2.5f, 12.0f}) {
            for (int i = 0; i < kDashCount; ++i) {
                StrokeData s = Stroke(width);
                LineStyle style;
                style.dash = i;
                Apply(s, style);
                if (StyleRead(s).dash != i) allBack = false;
                if ((i > 0) != !s.DashArray.empty()) allBack = false;
                if (i > 0 && s.LineCap != StrokeLineCap::Round) capsRound = false;
            }
        }
        TEST("every dash style reads back as itself, at a hairline and at 12 pt", allBack);
        TEST("a dashed line has round caps", capsRound);

        const auto dotted = Dashes(1, 2.0f);
        TEST("dotted is dashes of no length, a line width between two dots",
             dotted.size() == 2 && Near(dotted[0], 0) && Near(dotted[1], 4.0));
        const auto thin = Dashes(2, 1.0f), thick = Dashes(2, 2.0f);
        TEST("the dashes are in line widths: twice the width, twice the dashes",
             thin.size() == 2 && thick.size() == 2 && Near(thick[0], 2 * thin[0]) && Near(thick[1], 2 * thin[1]));
        const auto dashDot = Dashes(3, 1.0f);
        TEST("dash-dot is a dash, a gap, a dot, a gap", dashDot.size() == 4 && dashDot[0] > 0 && Near(dashDot[2], 0));
        TEST("long dashes are longer than dashes", Dashes(4, 1.0f)[0] > Dashes(2, 1.0f)[0]);

        // the width changed afterwards
        StrokeData s = Stroke(2.0f);
        LineStyle dashed;
        dashed.dash = 2;
        Apply(s, dashed);
        const std::vector<double> before = s.DashArray;
        s.DashOffset = 1.5;
        SetWidth(s, 6.0f);
        TEST("SetWidth sets the width", Near(s.Width, 6.0));
        TEST("and keeps the dashes' proportions",
             s.DashArray.size() == before.size() && Near(s.DashArray[0], 3 * before[0]) && Near(s.DashArray[1], 3 * before[1]));
        TEST("the offset along the pattern with them", Near(s.DashOffset, 4.5));
        TEST("so the line still reads as dashed", StyleRead(s).dash == 2);
        StrokeData solid = Stroke(2.0f);
        SetWidth(solid, 5.0f);
        TEST("a solid line's width is just its width", Near(solid.Width, 5.0) && solid.DashArray.empty());

        // no line, and a line again: typing "0.5" passes through "0"
        StrokeData gone = Stroke(4.0f);
        Apply(gone, dashed);
        const std::vector<double> full = gone.DashArray;
        SetWidth(gone, 0.0f);
        TEST("a width of 0 is taken", Near(gone.Width, 0.0));
        TEST("and the line still reads as dashed", StyleRead(gone).dash == 2);
        SetWidth(gone, 4.0f);
        TEST("a width again brings its dashes back as they were",
             gone.DashArray.size() == full.size() && Near(gone.DashArray[0], full[0]) && Near(gone.DashArray[1], full[1]));
        StrokeData chosen = Stroke(0.0f);
        Apply(chosen, dashed);
        SetWidth(chosen, 4.0f);
        TEST("a style chosen while there is no line fits the width it gets",
             chosen.DashArray.size() == full.size() && Near(chosen.DashArray[0], full[0]));

        // a width set past the gallery (the model's own field): the pattern no longer fits
        StrokeData stale = Stroke(2.0f);
        Apply(stale, dashed);
        stale.Width = 6.0f;
        TEST("dashes left behind by a width set directly are the line's own", StyleRead(stale).dash == kOwnDashes);

        // a pattern from elsewhere
        StrokeData imported = Stroke(1.0f);
        imported.DashArray = {5.0, 1.0, 1.0, 1.0, 1.0, 1.0};
        imported.DashOffset = 2.0;
        TEST("a pattern that is none of the gallery's reads as the line's own", StyleRead(imported).dash == kOwnDashes);
        LineStyle keep = StyleRead(imported);
        keep.endArrow = 1;
        Apply(imported, keep);
        TEST("and a style that says so leaves it, and its offset, alone",
             imported.DashArray.size() == 6 && Near(imported.DashArray[0], 5.0) && Near(imported.DashOffset, 2.0));
        TEST("while the rest of the style is applied", imported.EndArrow.IsSet());
        LineStyle makeSolid = keep;
        makeSolid.dash = 0;
        Apply(imported, makeSolid);
        TEST("solid chosen takes the pattern away", imported.DashArray.empty() && Near(imported.DashOffset, 0));

        StrokeData noWidth = Stroke(0.0f);
        noWidth.DashArray = {1.0, 1.0};
        TEST("a pattern on a line of no width is its own too", DashStyleOf(noWidth) == kOwnDashes);
    }

    // ----- arrowheads -----
    {
        StrokeData s = Stroke(2.0f);
        LineStyle style;
        style.startArrow = 3;
        style.endArrow = 7;
        style.arrowScale = 2.5f;
        Apply(s, style);
        TEST("an arrowhead at either end, at the style's scale",
             static_cast<int>(s.StartArrow.Kind) == 3 && static_cast<int>(s.EndArrow.Kind) == 7 &&
             Near(s.StartArrow.Scale, 2.5) && Near(s.EndArrow.Scale, 2.5));
        const LineStyle back = StyleRead(s);
        TEST("read back with their scale", back.startArrow == 3 && back.endArrow == 7 && Near(back.arrowScale, 2.5));

        StrokeData endOnly = Stroke(2.0f);
        LineStyle one;
        one.endArrow = 2;
        one.arrowScale = 1.75f;
        Apply(endOnly, one);
        TEST("the scale of an end arrowhead alone is read from it", Near(StyleRead(endOnly, 9.0f).arrowScale, 1.75));
        TEST("a stroke without arrowheads leaves the scale as it was", Near(StyleRead(Stroke(2.0f), 3.25f).arrowScale, 3.25));

        StrokeData clamped = Stroke(2.0f);
        LineStyle wild;
        wild.startArrow = 9999;
        wild.endArrow = -5;
        Apply(clamped, wild);
        TEST("an arrowhead that is none of the kinds is the last kind, or none",
             static_cast<int>(clamped.StartArrow.Kind) == ArrowheadKindCount - 1 && static_cast<int>(clamped.EndArrow.Kind) == 0);
    }

    // ----- everything at once -----
    {
        StrokeData s = Stroke(3.0f);
        LineStyle style;
        style.startArrow = 1;
        style.endArrow = 4;
        style.arrowScale = 1.5f;
        style.profile = 3;
        style.brush = 2;
        style.dash = 4;
        Apply(s, style);
        const LineStyle back = StyleRead(s);
        TEST("a whole style reads back whole",
             back.startArrow == 1 && back.endArrow == 4 && Near(back.arrowScale, 1.5) && back.profile == 3 &&
             back.brush == 2 && back.dash == 4);
        // applied over another style, nothing of the first is left
        Apply(s, LineStyle());
        TEST("the plain style over it takes all of it away again",
             !s.HasArrowheads() && !s.HasWidthProfile() && !s.HasBrush() && s.DashArray.empty());
    }

    std::cerr << "========================================" << std::endl;
    std::cerr << testCount - failCount << "/" << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
