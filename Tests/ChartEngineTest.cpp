// Tests/ChartEngineTest.cpp
// Unit tests for the chart engine model layer: axis ranges and scales, tick
// generation and formatting, the layout negotiation, the three 2-D projections
// and the label policy / plan.
//
// Exercises the real engine sources with no UI stack; links UltraLocalisation
// for the regional number formats.
//
// Version: 1.4.0 - the numbers in the person's regional format
// Version: 1.3.0 - axis distributions: histogram binning (Freedman-Diaconis, the
//   inclusive top edge), kernel density, the Tukey box summary, ChartAxis::Samples
// Version: 1.2.0 - the ternary projection: corners, equal sides, centroid, round trip,
//   height-limited fit, apex down
// Version: 1.1.0 - axis bands / symmetric / cyclic, line and area series,
//   stacking, marker polygons, the analysis helpers
// Version: 1.0.0
// Last Modified: 2026-11-16
// Author: UltraCanvas Framework

#include "Plugins/Charts/Engine/UltraCanvasChartAxis.h"
#include "Plugins/Charts/Engine/UltraCanvasChartAnalysis.h"
#include "Plugins/Charts/Engine/UltraCanvasChartDistribution.h"
#include "Plugins/Charts/Engine/UltraCanvasChartLabels.h"
#include "Plugins/Charts/Engine/UltraCanvasChartProjection.h"
#include "Plugins/Charts/Engine/UltraCanvasChartSeries.h"
#include "Plugins/Charts/Engine/UltraCanvasChartHighlights.h"
#include "Plugins/Charts/Engine/UltraCanvasChartTheme.h"
#include "Plugins/Charts/UltraCanvasChartNumber.h"
#include "Plugins/Charts/UltraCanvasParallelAxisModel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int g_failures = 0;

#define CHECK(cond, msg)                                             \
    do {                                                             \
        if (!(cond)) { std::printf("  FAIL: %s\n", msg); ++g_failures; } \
        else         { std::printf("  ok:   %s\n", msg); }           \
    } while (0)

static bool Near(double a, double b, double tol = 1e-9) { return std::abs(a - b) <= tol; }

// =============================================================================
// AXIS
// =============================================================================

static void TestLinearAxis() {
    std::printf("Linear axis (range, normalisation, inversion)\n");

    ChartAxis axis("value");
    axis.Observe({2.0, 8.0, 5.0, 3.0});
    axis.Finalize();

    CHECK(axis.Min() <= 2.0 && axis.Max() >= 8.0, "the auto range covers the data");
    CHECK(Near(axis.Normalize(axis.Min()), 0.0) && Near(axis.Normalize(axis.Max()), 1.0),
          "the range ends map to 0 and 1");

    const double mid = (axis.Min() + axis.Max()) * 0.5;
    CHECK(Near(axis.Normalize(mid), 0.5), "the midpoint maps to 0.5");
    CHECK(Near(axis.Denormalize(axis.Normalize(6.25)), 6.25, 1e-9),
          "normalise and denormalise round-trip");

    axis.inverted = true;
    CHECK(Near(axis.Normalize(axis.Min()), 1.0), "inversion flips the ends");
    CHECK(Near(axis.Denormalize(axis.Normalize(6.25)), 6.25, 1e-9),
          "the round trip survives inversion");
}

static void TestExplicitRangeAndOutOfRange() {
    std::printf("Explicit range (values outside are not clamped)\n");

    ChartAxis axis;
    axis.SetRange(0.0, 100.0);
    axis.Finalize();

    CHECK(Near(axis.Min(), 0.0) && Near(axis.Max(), 100.0), "an explicit range is used verbatim");
    CHECK(Near(axis.Normalize(25.0), 0.25), "a value maps by proportion");
    CHECK(axis.Normalize(150.0) > 1.0, "an out-of-range value maps outside 0..1");
    CHECK(axis.Normalize(-50.0) < 0.0, "so does one below the range");
}

static void TestDegenerateRange() {
    std::printf("Degenerate range (a constant column must not divide by zero)\n");

    ChartAxis axis;
    axis.Observe({7.0, 7.0, 7.0});
    axis.Finalize();

    CHECK(axis.IsDegenerate(), "a constant column is reported as degenerate");
    CHECK(axis.Max() > axis.Min(), "the range is padded rather than collapsed");
    const double t = axis.Normalize(7.0);
    CHECK(std::isfinite(t), "normalising the constant value yields a finite result");
    CHECK(Near(t, 0.5, 1e-6), "the constant value sits in the middle of the padded range");

    ChartAxis empty;
    empty.Finalize();
    CHECK(empty.Max() > empty.Min() && std::isfinite(empty.Normalize(0.5)),
          "an axis with no data at all still yields a usable range");
}

static void TestNaNIsIgnored() {
    std::printf("Missing values (NaN must not poison the range)\n");

    ChartAxis axis;
    axis.Observe(1.0);
    axis.Observe(std::nan(""));
    axis.Observe(std::numeric_limits<double>::infinity());
    axis.Observe(9.0);
    axis.Finalize();

    CHECK(std::isfinite(axis.Min()) && std::isfinite(axis.Max()),
          "the range stays finite with NaN and infinity in the data");
    CHECK(axis.SampleCount() == 2, "non-finite observations are dropped");
}

static void TestLogAxis() {
    std::printf("Log axis\n");

    ChartAxis axis;
    axis.scale = ChartScale::Log;
    axis.SetRange(1.0, 1000.0);
    axis.Finalize();

    CHECK(Near(axis.Normalize(1.0), 0.0) && Near(axis.Normalize(1000.0), 1.0),
          "the ends map to 0 and 1");
    CHECK(Near(axis.Normalize(10.0), 1.0 / 3.0, 1e-9), "a decade is a third of the way");
    CHECK(Near(axis.Denormalize(axis.Normalize(42.0)), 42.0, 1e-6), "log round-trips");
    CHECK(std::isfinite(axis.Normalize(0.0)) && std::isfinite(axis.Normalize(-5.0)),
          "non-positive values are floored rather than producing -inf");

    const std::vector<ChartTick> ticks = axis.GenerateTicks(4);
    CHECK(!ticks.empty(), "a log axis generates ticks");
    bool decades = true;
    for (const ChartTick& t : ticks) {
        const double e = std::log10(t.value);
        if (std::abs(e - std::round(e)) > 1e-9) decades = false;
    }
    CHECK(decades, "log ticks land on decades");
}

static void TestZScoreAndPercentile() {
    std::printf("Standardising scales (z-score, percentile)\n");

    ChartAxis z;
    z.scale = ChartScale::ZScore;
    z.Observe({10.0, 12.0, 14.0, 16.0, 18.0});
    z.Finalize();
    // Mean 14, so the mean must land in the middle of the standardised range.
    CHECK(Near(z.Normalize(14.0), 0.5, 1e-9), "the mean maps to the centre");
    CHECK(z.Normalize(18.0) > z.Normalize(10.0), "order is preserved");
    CHECK(Near(z.Denormalize(z.Normalize(12.0)), 12.0, 1e-6), "z-score round-trips");

    ChartAxis robust;
    robust.scale = ChartScale::RobustZScore;
    robust.Observe({10.0, 12.0, 14.0, 16.0, 1000.0});   // one wild outlier
    robust.Finalize();
    CHECK(Near(robust.Normalize(14.0), 0.5, 1e-6) || robust.Normalize(14.0) < 0.6,
          "the median stays near the centre despite an outlier");

    ChartAxis p;
    p.scale = ChartScale::Percentile;
    p.Observe({1.0, 2.0, 3.0, 4.0, 5.0});
    p.Finalize();
    CHECK(Near(p.Normalize(1.0), 0.0), "the smallest value is rank 0");
    CHECK(Near(p.Normalize(5.0), 1.0), "the largest value is rank 1");
    CHECK(Near(p.Normalize(3.0), 0.5), "the median value is rank 0.5");
}

static void TestCategoryAxis() {
    std::printf("Category axis\n");

    ChartAxis axis;
    axis.scale = ChartScale::Category;
    axis.categories = {"setosa", "versicolor", "virginica"};
    axis.Finalize();

    CHECK(Near(axis.Normalize(0.0), 0.0) && Near(axis.Normalize(2.0), 1.0),
          "the first and last categories sit at the ends");
    CHECK(Near(axis.Normalize(1.0), 0.5), "the middle category sits in the middle");
    CHECK(axis.FormatValue(1.0) == "versicolor", "values format as their category name");

    const std::vector<ChartTick> ticks = axis.GenerateTicks(10);
    CHECK(ticks.size() == 3, "one tick per category regardless of the target count");
    CHECK(ticks[2].label == "virginica", "tick labels are the category names");
}

static void TestCategoryPadding() {
    std::printf("Category axis slot padding\n");

    ChartAxis axis;
    axis.scale = ChartScale::Category;
    axis.categories = {"A", "B", "C", "D"};
    axis.categoryPadding = 0.5;
    axis.Finalize();

    // Range -0.5 .. 3.5: every slot is 1/4 of the domain and the outer slots
    // have the same width as the inner ones.
    CHECK(Near(axis.Min(), -0.5) && Near(axis.Max(), 3.5),
          "the padded range extends half a slot past the outer categories");
    CHECK(Near(axis.Normalize(0.0), 0.125), "the first slot centre sits half a slot in");
    CHECK(Near(axis.Normalize(3.0), 0.875), "the last slot centre sits half a slot short of the end");
    CHECK(Near(axis.Normalize(1.0) - axis.Normalize(0.0), 0.25),
          "neighbouring slot centres are one slot apart");

    ChartAxis single;
    single.scale = ChartScale::Category;
    single.categories = {"only"};
    single.categoryPadding = 0.5;
    single.Finalize();
    CHECK(Near(single.Normalize(0.0), 0.5), "a padded single category is centred");
    CHECK(!single.IsDegenerate(), "padding keeps a single category non-degenerate");
}

// =============================================================================
// BAR SERIES GEOMETRY
// =============================================================================

static ChartAxis MakeBarCategoryAxis(size_t count) {
    ChartAxis axis;
    axis.scale = ChartScale::Category;
    for (size_t i = 0; i < count; ++i) axis.categories.push_back("C" + std::to_string(i));
    axis.categoryPadding = 0.5;
    axis.Finalize();
    return axis;
}

static void TestGroupedBarSpans() {
    std::printf("Bar spans: grouped\n");

    const std::vector<std::vector<double>> series = {{10.0, 20.0}, {30.0, 40.0}};
    ChartBarLayoutOptions options;
    options.arrangement = ChartBarArrangement::Grouped;

    ChartAxis value;
    ObserveBarSeries(value, series, options);
    value.Finalize();
    CHECK(value.Min() <= 0.0 && value.Max() >= 40.0,
          "the observed range covers zero and the largest value");

    const ChartAxis category = MakeBarCategoryAxis(2);
    const auto spans = BuildBarSpans(value, category, 2, series, options);
    CHECK(spans.size() == 4, "two series x two categories = four bars");

    // Category 0 occupies u 0..0.5; 70% fill = 0.175 half-width around 0.25.
    CHECK(Near(spans[0].u0, 0.25 - 0.175) && Near(spans[1].u1, 0.25 + 0.175),
          "the group fills the slot fraction around the slot centre");
    CHECK(Near(spans[0].u1, spans[1].u0), "bars in a group touch with zero group gap");
    CHECK(spans[0].v1 > spans[0].v0, "a positive bar's value edge is above its base");
    CHECK(Near(spans[0].v0, value.Normalize(0.0)), "grouped bars grow from zero");
}

static void TestStackedBarSpans() {
    std::printf("Bar spans: stacked, negatives diverge\n");

    const std::vector<std::vector<double>> series = {{10.0}, {-4.0}, {20.0}};
    ChartBarLayoutOptions options;
    options.arrangement = ChartBarArrangement::Stacked;

    ChartAxis value;
    ObserveBarSeries(value, series, options);
    value.Finalize();
    CHECK(value.Min() <= -4.0 && value.Max() >= 30.0,
          "the range covers the positive stack total and the negative total");

    const ChartAxis category = MakeBarCategoryAxis(1);
    const auto spans = BuildBarSpans(value, category, 1, series, options);
    CHECK(spans.size() == 3, "one span per series");

    CHECK(Near(spans[0].v0, value.Normalize(0.0)) &&
          Near(spans[0].v1, value.Normalize(10.0)),
          "the first positive segment runs 0 to 10");
    CHECK(Near(spans[2].v0, value.Normalize(10.0)) &&
          Near(spans[2].v1, value.Normalize(30.0)),
          "the next positive segment stacks on the positive total, skipping the negative");
    CHECK(Near(spans[1].v0, value.Normalize(0.0)) &&
          Near(spans[1].v1, value.Normalize(-4.0)),
          "the negative segment diverges downward from zero");
    CHECK(Near(spans[0].u0, spans[2].u0) && Near(spans[0].u1, spans[2].u1),
          "stack segments share the same domain extent");
}

static void TestPercentStackedBarSpans() {
    std::printf("Bar spans: 100%% stacked\n");

    const std::vector<std::vector<double>> series = {{30.0, 10.0}, {70.0, 30.0}};
    ChartBarLayoutOptions options;
    options.arrangement = ChartBarArrangement::PercentStacked;

    ChartAxis value;
    ObserveBarSeries(value, series, options);
    value.Finalize();
    CHECK(value.Min() <= 0.0 && value.Max() >= 100.0,
          "the percent range covers 0 to 100");

    const ChartAxis category = MakeBarCategoryAxis(2);
    const auto spans = BuildBarSpans(value, category, 2, series, options);
    CHECK(spans.size() == 4, "one segment per series per category");

    CHECK(Near(spans[0].plotted, 30.0) && Near(spans[1].plotted, 70.0),
          "category 0 splits 30/70");
    CHECK(Near(spans[2].plotted, 25.0) && Near(spans[3].plotted, 75.0),
          "category 1 rescales 10/30 to 25/75");
    CHECK(Near(spans[3].v1, value.Normalize(100.0)),
          "every percent stack tops out at 100");
    CHECK(Near(spans[0].value, 30.0), "the span still carries the raw value");
}

static void TestBarSpansRaggedAndGapped() {
    std::printf("Bar spans: ragged series and group gaps\n");

    // The second series has no value in category 1.
    const std::vector<std::vector<double>> series = {{5.0, 7.0}, {3.0}};
    ChartBarLayoutOptions options;
    options.arrangement = ChartBarArrangement::Grouped;
    options.groupGap = 0.5;

    ChartAxis value;
    ObserveBarSeries(value, series, options);
    value.Finalize();

    const ChartAxis category = MakeBarCategoryAxis(2);
    const auto spans = BuildBarSpans(value, category, 2, series, options);
    CHECK(spans.size() == 3, "a missing value simply has no bar");
    CHECK(spans[1].u0 > spans[0].u1, "a group gap separates bars in a group");
}

static void TestBarOutlineRounding() {
    std::printf("Bar outline: corner rounding under projections\n");

    ChartVerticalProjection vertical;
    vertical.SetPlotArea(Rect2Dd(0.0, 0.0, 200.0, 100.0));

    // u 0.2..0.6, v 0..0.5 is a 80x50 screen rectangle.
    const auto plain = BuildBarOutline(vertical, 0.2, 0.0, 0.6, 0.5, 8, 0.0);
    CHECK(plain.size() == 4 * 8, "an unrounded outline is the subdivided quad");
    const Point2Dd corner = vertical.ToScreen(ChartNormalizedPoint(0.2, 0.0));
    bool hasCorner = false;
    for (const auto& p : plain) {
        if (Near(p.x, corner.x, 1e-6) && Near(p.y, corner.y, 1e-6)) hasCorner = true;
    }
    CHECK(hasCorner, "the unrounded outline passes through the corner");

    const double radius = 10.0;
    const auto rounded = BuildBarOutline(vertical, 0.2, 0.0, 0.6, 0.5, 8, radius);
    CHECK(rounded.size() > plain.size(), "rounding adds fillet points");

    // Every corner of the rectangle is cut back: no outline point comes
    // closer to a corner than the fillet allows, and none leaves the box.
    double minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
    for (const auto& p : plain) {
        minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
        minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
    }
    const Point2Dd corners[4] = {{minX, minY}, {maxX, minY}, {maxX, maxY}, {minX, maxY}};
    double closestCorner = 1e9;
    bool inBox = true;
    for (const auto& p : rounded) {
        for (const auto& c : corners) {
            closestCorner = std::min(closestCorner, std::hypot(p.x - c.x, p.y - c.y));
        }
        if (p.x < minX - 0.01 || p.x > maxX + 0.01 ||
            p.y < minY - 0.01 || p.y > maxY + 0.01) inBox = false;
    }
    // A quadratic fillet's nearest approach to the corner is radius/2 along
    // the diagonal; anything clearly away from zero proves the cut.
    CHECK(closestCorner > radius * 0.3, "rounded corners no longer touch the corner points");
    CHECK(inBox, "the fillets stay inside the bar's bounding box");

    // The trim points where the fillet meets the straight edges survive.
    bool hasTrim = false;
    for (const auto& p : rounded) {
        if (Near(p.x, minX + radius, 0.5) && Near(p.y, minY, 0.5)) hasTrim = true;
    }
    CHECK(hasTrim, "the fillet joins the edge at the trim distance");

    // A collapsed bar (animation start) degrades without blowing up.
    const auto collapsed = BuildBarOutline(vertical, 0.2, 0.0, 0.6, 0.0, 8, radius);
    CHECK(!collapsed.empty(), "a zero-height bar still yields an outline");

    // Under Polar the same call rounds a ring sector's corners.
    ChartPolarProjection polar;
    polar.SetPlotArea(Rect2Dd(0.0, 0.0, 200.0, 200.0));
    polar.SetInnerRadiusFraction(0.3);
    const auto sector = BuildBarOutline(polar, 0.1, 0.2, 0.3, 0.9, 8, 6.0);
    bool inPlot = !sector.empty();
    for (const auto& p : sector) {
        if (p.x < -0.5 || p.x > 200.5 || p.y < -0.5 || p.y > 200.5) inPlot = false;
    }
    CHECK(inPlot, "a rounded ring sector stays inside the plot");
}

static void TestBarConnections() {
    std::printf("Bar connections: straight, curved, gaps, edges\n");

    // The fruit chart: four series, four shops; series 1 dips then recovers.
    const std::vector<std::vector<double>> series = {
        {33.0, 38.0, 31.0, 44.0}, {30.0, 25.0, 20.0, 25.0},
        {21.0, 18.0, 18.0, 19.0}, {10.0, 10.0, 10.0, 10.0}};
    ChartBarLayoutOptions layout;
    ChartAxis value;
    ObserveBarSeries(value, series, layout);
    value.Finalize();
    const ChartAxis category = MakeBarCategoryAxis(4);
    const auto spans = BuildBarSpans(value, category, 4, series, layout);

    ChartVerticalProjection vertical;
    vertical.SetPlotArea(Rect2Dd(0.0, 0.0, 400.0, 200.0));

    ChartBarConnectionOptions straight;
    straight.samplesPerSegment = 4;
    const auto lines = BuildBarConnections(vertical, spans, straight);
    CHECK(lines.size() == 4, "one line per series");
    CHECK(lines[1].seriesIndex == 1 && lines[1].categories.size() == 4,
          "each line joins all four shops in order");
    CHECK(lines[1].points.size() == 1 + 3 * 4, "a line holds one start plus the samples per join");

    bool knotsOnBars = true;
    for (size_t c = 0; c < 4; ++c) {
        for (const ChartBarSpan& span : spans) {
            if (span.seriesIndex != 1 || span.categoryIndex != c) continue;
            const Point2Dd top = vertical.ToScreen(
                ChartNormalizedPoint((span.u0 + span.u1) * 0.5, span.v1));
            const Point2Dd& knot = lines[1].points[c * 4];
            if (!Near(knot.x, top.x, 1e-6) || !Near(knot.y, top.y, 1e-6)) knotsOnBars = false;
            if (!Near(lines[1].barPoints[c].x, top.x, 1e-6)) knotsOnBars = false;
        }
    }
    CHECK(knotsOnBars, "the line passes through the middle of every bar's value edge");

    // Curved: same knots, smooth, and monotone - never past either bar.
    ChartBarConnectionOptions curved = straight;
    curved.shape = ChartBarConnectionShape::Curved;
    curved.samplesPerSegment = 32;
    const auto smooth = BuildBarConnections(vertical, spans, curved);
    CHECK(smooth.size() == 4 && smooth[1].points.size() == 1 + 3 * 32,
          "a curved line is sampled per join");
    bool bounded = true;
    for (const auto& line : smooth) {
        for (size_t join = 0; join + 1 < line.barPoints.size(); ++join) {
            const double lo = std::min(line.barPoints[join].y, line.barPoints[join + 1].y);
            const double hi = std::max(line.barPoints[join].y, line.barPoints[join + 1].y);
            for (int k = 0; k <= 32; ++k) {
                const double y = line.points[join * 32 + k].y;
                if (y < lo - 1e-6 || y > hi + 1e-6) bounded = false;
            }
        }
    }
    CHECK(bounded, "a curved connection never overshoots the bars it joins");
    bool flat = true;
    for (const auto& p : smooth[3].points) {
        if (!Near(p.y, smooth[3].points.front().y, 1e-6)) flat = false;
    }
    CHECK(flat, "equal bars are joined by a flat curve");
    // Series 1 turns at shop 3: 30 -> 25 -> 20 -> 25; the curve levels off there.
    const double beforeTurn = smooth[1].points[2 * 32 - 1].y;
    const double atTurn = smooth[1].points[2 * 32].y;
    const double afterTurn = smooth[1].points[2 * 32 + 1].y;
    CHECK(atTurn >= beforeTurn - 1e-9 && atTurn >= afterTurn - 1e-9,
          "the curve bottoms out exactly at the lowest bar");

    // A missing value breaks the line unless gaps are bridged.
    const std::vector<std::vector<double>> gapped = {
        {5.0, std::nan(""), 7.0, 8.0, 9.0}};
    ChartAxis gappedValue;
    ObserveBarSeries(gappedValue, gapped, layout);
    gappedValue.Finalize();
    const ChartAxis fiveCategories = MakeBarCategoryAxis(5);
    const auto gappedSpans = BuildBarSpans(gappedValue, fiveCategories, 5, gapped, layout);
    const auto broken = BuildBarConnections(vertical, gappedSpans, straight);
    CHECK(broken.size() == 1 && broken[0].categories.size() == 3 &&
          broken[0].categories.front() == 2,
          "a gap breaks the line; a lone bar before it draws nothing");
    ChartBarConnectionOptions bridging = straight;
    bridging.bridgeGaps = true;
    const auto bridged = BuildBarConnections(vertical, gappedSpans, bridging);
    CHECK(bridged.size() == 1 && bridged[0].categories.size() == 4,
          "bridgeGaps joins across the missing bar");

    // Edges: stacked series lines run from a bar's trailing corner to the
    // next bar's leading corner, along the value edge of the bars between.
    ChartBarLayoutOptions stacked;
    stacked.arrangement = ChartBarArrangement::Stacked;
    ChartAxis stackedValue;
    ObserveBarSeries(stackedValue, series, stacked);
    stackedValue.Finalize();
    const auto stackedSpans = BuildBarSpans(stackedValue, category, 4, series, stacked);
    ChartBarConnectionOptions edges = straight;
    edges.anchor = ChartBarConnectionAnchor::BarEdges;
    const auto seriesLines = BuildBarConnections(vertical, stackedSpans, edges);
    CHECK(seriesLines.size() == 4, "a stacked chart gets one series line per series");
    const ChartBarSpan* first = nullptr;
    const ChartBarSpan* second = nullptr;
    for (const ChartBarSpan& span : stackedSpans) {
        if (span.seriesIndex == 0 && span.categoryIndex == 0) first = &span;
        if (span.seriesIndex == 0 && span.categoryIndex == 1) second = &span;
    }
    const Point2Dd trailing = vertical.ToScreen(ChartNormalizedPoint(first->u1, first->v1));
    const Point2Dd leading = vertical.ToScreen(ChartNormalizedPoint(second->u0, second->v1));
    CHECK(Near(seriesLines[0].points.front().x, trailing.x, 1e-6) &&
          Near(seriesLines[0].points[4].x, leading.x, 1e-6),
          "an edge-anchored line leaves the trailing corner and meets the leading one");
    // Four bars give six knots (two per interior bar) and five joins.
    CHECK(seriesLines[0].points.size() == 1 + (2 * 4 - 3) * 4,
          "interior bars add their value edge to the line");

    // Polar: the line follows the rings rather than cutting across them.
    ChartPolarProjection polar;
    polar.SetPlotArea(Rect2Dd(0.0, 0.0, 200.0, 200.0));
    const auto polarLines = BuildBarConnections(polar, spans, straight);
    bool inPlot = !polarLines.empty();
    for (const auto& line : polarLines) {
        for (const auto& p : line.points) {
            if (!std::isfinite(p.x) || p.x < -0.5 || p.x > 200.5 || p.y < -0.5 || p.y > 200.5)
                inPlot = false;
        }
    }
    CHECK(inPlot, "polar connections stay inside the plot");
    CHECK(BuildBarConnections(vertical, {}, straight).empty(), "no spans, no lines");
}

static void TestTicksAndFormatting() {
    std::printf("Ticks and formatting\n");

    ChartAxis axis;
    axis.SetRange(0.0, 1.0);
    axis.Finalize();
    const std::vector<ChartTick> ticks = axis.GenerateTicks(6);

    CHECK(ticks.size() >= 3 && ticks.size() <= 12, "roughly the requested number of ticks");
    bool ordered = true, inRange = true;
    for (size_t i = 0; i < ticks.size(); ++i) {
        if (i && ticks[i].value <= ticks[i - 1].value) ordered = false;
        if (ticks[i].normalized < -1e-9 || ticks[i].normalized > 1.0 + 1e-9) inRange = false;
    }
    CHECK(ordered, "ticks come back in ascending order");
    CHECK(inRange, "every tick normalises inside the plot");

    bool endsPrioritised = false;
    for (const ChartTick& t : ticks) if (t.priority >= 10) endsPrioritised = true;
    CHECK(endsPrioritised, "the range ends get a declutter priority");

    // Nice numbers: a scruffy range must produce round tick labels.
    ChartAxis scruffy;
    scruffy.Observe({0.0031, 0.1978});
    scruffy.Finalize();
    const std::vector<ChartTick> niceTicks = scruffy.GenerateTicks(5);
    bool round = true;
    for (const ChartTick& t : niceTicks) {
        const double scaled = t.value * 1000.0;
        if (std::abs(scaled - std::round(scaled)) > 1e-6) round = false;
    }
    CHECK(round, "auto ticks land on round values, not raw data extremes");

    ChartAxis money;
    money.SetRange(0.0, 5000000.0);
    money.unitPrefix = "$";
    money.compactNumbers = true;
    money.Finalize();
    CHECK(money.FormatValue(2500000.0) == "$2.5M", "compact formatting with a unit prefix");

    ChartAxis custom;
    custom.SetRange(0.0, 1.0);
    custom.formatter = [](double v) { return std::string("<") + std::to_string((int)(v * 100)) + ">"; };
    custom.Finalize();
    CHECK(custom.FormatValue(0.5) == "<50>", "a custom formatter overrides everything");

    // Explicit tick values override generation - what a bar chart's category
    // axis uses to put one tick under each bar.
    ChartAxis explicitTicks;
    explicitTicks.SetRange(-0.6, 3.4);
    explicitTicks.tickValues = {0.0, 1.0, 2.0, 3.0};
    explicitTicks.formatter = [](double v) {
        static const char* names[] = {"Q1", "Q2", "Q3", "Q4"};
        const int i = (int)std::lround(v);
        return std::string((i >= 0 && i < 4) ? names[i] : "?");
    };
    explicitTicks.Finalize();
    const std::vector<ChartTick> et = explicitTicks.GenerateTicks(6);
    CHECK(et.size() == 4, "explicit tickValues produce exactly those ticks");
    CHECK(et[1].label == "Q2", "explicit ticks format through the axis formatter");
    CHECK(et[0].normalized > 0.0 && et[3].normalized < 1.0,
          "explicit ticks sit inside a padded range");
}

static void TestAxisSet() {
    std::printf("Axis set\n");

    ChartAxisSet axes;
    ChartAxis a("price");
    a.Observe({10.0, 20.0});
    ChartAxis b("volume");
    b.Observe({100.0, 900.0});
    axes.Add(a);
    axes.Add(b);
    axes.FinalizeAll();

    CHECK(axes.Count() == 2, "axes accumulate");
    CHECK(axes.Find("volume") != nullptr, "axes are findable by name");
    CHECK(axes.Find("missing") == nullptr, "an unknown name yields null");
    CHECK(axes.At(0).Max() >= 20.0 && axes.At(1).Max() >= 900.0,
          "each axis keeps its own independent range");
}

// =============================================================================
// LAYOUT
// =============================================================================

static void TestLayoutNegotiation() {
    std::printf("Layout negotiation (measure then solve)\n");

    ChartLayoutRequest request;
    request.Reserve(ChartAxisEdge::Left, 60.0);     // y tick labels
    request.Reserve(ChartAxisEdge::Left, 40.0);     // a smaller claim must not shrink it
    request.Reserve(ChartAxisEdge::Bottom, 30.0);
    request.Reserve(ChartAxisEdge::Right, 120.0);   // legend
    request.Reserve(ChartAxisEdge::Top, 24.0);      // title

    const Rect2Dd chartArea(0, 0, 800, 600);
    const Rect2Dd plot = SolvePlotArea(chartArea, request.margins);

    CHECK(Near(request.margins.left, 60.0), "the largest reservation on an edge wins");
    CHECK(Near(plot.x, 60.0) && Near(plot.y, 24.0), "the plot area starts inside the margins");
    CHECK(Near(plot.width, 800.0 - 60.0 - 120.0), "width accounts for both side margins");
    CHECK(Near(plot.height, 600.0 - 24.0 - 30.0), "height accounts for top and bottom");

    // Greedy reservations must not invert the plot area.
    ChartLayoutRequest greedy;
    greedy.Reserve(ChartAxisEdge::Left, 5000.0);
    greedy.Reserve(ChartAxisEdge::Right, 5000.0);
    const Rect2Dd squeezed = SolvePlotArea(chartArea, greedy.margins);
    CHECK(squeezed.width > 0.0 && squeezed.height > 0.0,
          "impossible reservations still leave a usable plot area");
}

// =============================================================================
// PROJECTIONS
// =============================================================================

static void TestVerticalAndHorizontalProjections() {
    std::printf("Vertical and horizontal projections\n");

    const Rect2Dd plot(100, 50, 400, 300);

    ChartVerticalProjection vertical;
    vertical.SetPlotArea(plot);
    const Point2Dd origin = vertical.ToScreen(ChartNormalizedPoint(0.0, 0.0));
    const Point2Dd corner = vertical.ToScreen(ChartNormalizedPoint(1.0, 1.0));
    CHECK(Near(origin.x, 100.0) && Near(origin.y, 350.0),
          "vertical: value 0 is at the bottom left");
    CHECK(Near(corner.x, 500.0) && Near(corner.y, 50.0),
          "vertical: value 1 is at the top right");

    ChartHorizontalProjection horizontal;
    horizontal.SetPlotArea(plot);
    const Point2Dd hOrigin = horizontal.ToScreen(ChartNormalizedPoint(0.0, 0.0));
    const Point2Dd hCorner = horizontal.ToScreen(ChartNormalizedPoint(1.0, 1.0));
    CHECK(Near(hOrigin.x, 100.0) && Near(hOrigin.y, 50.0),
          "horizontal: the domain runs down, the value runs right");
    CHECK(Near(hCorner.x, 500.0) && Near(hCorner.y, 350.0),
          "horizontal: the far corner is bottom right");

    // Round trips.
    const ChartNormalizedPoint p(0.32, 0.71);
    const ChartNormalizedPoint v2 = vertical.ToNormalized(vertical.ToScreen(p));
    const ChartNormalizedPoint h2 = horizontal.ToNormalized(horizontal.ToScreen(p));
    CHECK(Near(v2.u, p.u, 1e-9) && Near(v2.v, p.v, 1e-9), "vertical round-trips");
    CHECK(Near(h2.u, p.u, 1e-9) && Near(h2.v, p.v, 1e-9), "horizontal round-trips");
}

static void TestPolarProjection() {
    std::printf("Polar projection\n");

    ChartPolarProjection polar;
    polar.SetPlotArea(Rect2Dd(0, 0, 400, 400));
    polar.SetAngles(-90.0, 360.0, true);

    const Point2Dd centre = polar.ToScreen(ChartNormalizedPoint(0.0, 0.0));
    CHECK(Near(centre.x, 200.0) && Near(centre.y, 200.0), "value 0 sits at the centre");

    const Point2Dd top = polar.ToScreen(ChartNormalizedPoint(0.0, 1.0));
    CHECK(Near(top.x, 200.0) && Near(top.y, 0.0),
          "the first axis points straight up with the radar default");

    const Point2Dd quarter = polar.ToScreen(ChartNormalizedPoint(0.25, 1.0));
    CHECK(Near(quarter.x, 400.0, 1e-9) && Near(quarter.y, 200.0, 1e-9),
          "a quarter turn clockwise points right");

    const ChartNormalizedPoint p(0.3, 0.8);
    const ChartNormalizedPoint back = polar.ToNormalized(polar.ToScreen(p));
    CHECK(Near(back.u, p.u, 1e-9) && Near(back.v, p.v, 1e-9), "polar round-trips");

    // Donut: the inner radius must displace value 0 outward.
    polar.SetInnerRadiusFraction(0.5);
    const Point2Dd inner = polar.ToScreen(ChartNormalizedPoint(0.0, 0.0));
    CHECK(Near(inner.y, 100.0), "an inner radius pushes value 0 off the centre");
    const ChartNormalizedPoint donutBack = polar.ToNormalized(polar.ToScreen(p));
    CHECK(Near(donutBack.u, p.u, 1e-9) && Near(donutBack.v, p.v, 1e-9),
          "polar round-trips with an inner radius");

    const std::unique_ptr<IChartProjection> made = CreateChartProjection(ChartProjectionKind::Polar);
    CHECK(made && made->Kind() == ChartProjectionKind::Polar, "the factory returns the right kind");
}

static void TestTernaryProjection() {
    std::printf("Ternary projection\n");

    ChartTernaryProjection ternary;
    ternary.SetPlotArea(Rect2Dd(0, 0, 400, 400));
    const double side = ternary.SideLength();
    CHECK(Near(side, 400.0), "a square plot fits a triangle as wide as it is");

    const Point2Dd a = ternary.ToScreen(ChartNormalizedPoint(0.0, 0.0));
    const Point2Dd b = ternary.ToScreen(ChartNormalizedPoint(1.0, 0.0));
    const Point2Dd c = ternary.ToScreen(ChartNormalizedPoint(0.0, 1.0));
    CHECK(Near(a.x, 200.0) && a.y < b.y && Near(b.y, c.y), "A is the apex, B and C the base");
    CHECK(b.x < c.x && Near(c.x - b.x, side), "B on the left, C on the right, a full side apart");
    CHECK(Near(std::hypot(a.x - b.x, a.y - b.y), side, 1e-9) &&
          Near(std::hypot(a.x - c.x, a.y - c.y), side, 1e-9), "the triangle is equilateral");

    // A third of each lands on the centroid.
    const Point2Dd centre = ternary.ToScreen(ChartNormalizedPoint(1.0 / 3.0, 1.0 / 3.0));
    CHECK(Near(centre.x, (a.x + b.x + c.x) / 3.0, 1e-9) && Near(centre.y, (a.y + b.y + c.y) / 3.0, 1e-9),
          "equal shares sit at the centroid");

    const ChartNormalizedPoint p(0.3, 0.5);
    const ChartNormalizedPoint back = ternary.ToNormalized(ternary.ToScreen(p));
    CHECK(Near(back.u, p.u, 1e-9) && Near(back.v, p.v, 1e-9), "ternary round-trips");

    // A wide plot: the height limits the triangle, centred across.
    ternary.SetPlotArea(Rect2Dd(0, 0, 800, 300));
    CHECK(Near(ternary.SideLength(), 300.0 * 2.0 / std::sqrt(3.0), 1e-9), "a wide plot is limited by its height");
    CHECK(Near(ternary.Corner(0).x, 400.0) && Near(ternary.Corner(0).y, 0.0, 1e-9), "and the apex is centred");

    ternary.SetApexDown(true);
    CHECK(ternary.Corner(0).y > ternary.Corner(1).y, "apex down puts A at the bottom");
    const ChartNormalizedPoint down = ternary.ToNormalized(ternary.ToScreen(p));
    CHECK(Near(down.u, p.u, 1e-9) && Near(down.v, p.v, 1e-9), "and still round-trips");

    const std::unique_ptr<IChartProjection> made = CreateChartProjection(ChartProjectionKind::Ternary);
    CHECK(made && made->Kind() == ChartProjectionKind::Ternary, "the factory returns a ternary projection");
}

// =============================================================================
// LABELS
// =============================================================================

static ChartLabelRequest MakeRequest(const std::string& text, ChartLabelClass klass,
                                     double x, double y) {
    ChartLabelRequest r;
    r.text = text;
    r.klass = klass;
    r.anchor = Point2Dd(x, y);
    r.textSize = Size2Dd(40.0, 12.0);
    return r;
}

static void TestLabelPolicyRoles() {
    std::printf("Label policy (solved / obstacle / excluded per chart type)\n");

    const ChartLabelPolicy def = ChartLabelPolicy::Default();
    CHECK(HasClass(def.excluded, ChartLabelClass::AxisTick),
          "axis ticks are excluded from the solver by default");
    CHECK(HasClass(def.excluded, ChartLabelClass::AxisTitle),
          "so are axis titles");
    CHECK(HasClass(def.solved, ChartLabelClass::ValueLabel),
          "value labels are solved");
    CHECK(HasClass(def.obstacles, ChartLabelClass::LegendEntry),
          "the legend blocks without moving");

    const ChartLabelPolicy pcp = ChartLabelPolicy::ParallelCoordinates();
    CHECK(HasClass(pcp.obstacles, ChartLabelClass::AxisTitle) &&
          !HasClass(pcp.excluded, ChartLabelClass::AxisTitle),
          "parallel coordinates promotes axis headers to obstacles");

    const ChartLabelPolicy heat = ChartLabelPolicy::Heatmap();
    CHECK(HasClass(heat.obstacles, ChartLabelClass::AxisTick),
          "the heatmap promotes row/column labels to obstacles");

    const ChartLabelPolicy radial = ChartLabelPolicy::Radial();
    CHECK(HasClass(radial.solved, ChartLabelClass::AxisTitle),
          "radial charts solve their spoke labels");

    // A role change must clear the other two.
    ChartLabelPolicy p = ChartLabelPolicy::Default();
    p.SetRole(ChartLabelClass::AxisTick, true, false);
    CHECK(HasClass(p.solved, ChartLabelClass::AxisTick) &&
          !HasClass(p.excluded, ChartLabelClass::AxisTick) &&
          !HasClass(p.obstacles, ChartLabelClass::AxisTick),
          "a class holds exactly one role at a time");
}

static void TestLabelBrokerRouting() {
    std::printf("Label broker (routing by class, one solve for the whole frame)\n");

    LabelPlacementOptions opts;
    opts.bounds = Rect2Dd(0, 0, 400, 300);

    ChartLabelBroker broker(ChartLabelPolicy::Default(), opts);

    // An excluded axis tick, an obstacle legend entry, and value labels that
    // must avoid the legend.
    ChartLabelRequest tick = MakeRequest("0.5", ChartLabelClass::AxisTick, 10.0, 290.0);
    tick.fixedBounds = Rect2Dd(0.0, 284.0, 30.0, 12.0);
    broker.Add(tick);

    ChartLabelRequest legend = MakeRequest("Series A", ChartLabelClass::LegendEntry, 0, 0);
    legend.fixedBounds = Rect2Dd(280.0, 20.0, 100.0, 60.0);
    broker.Add(legend);

    for (int i = 0; i < 6; ++i) {
        ChartLabelRequest v = MakeRequest("12.3", ChartLabelClass::ValueLabel,
                                          300.0, 30.0 + i * 9.0);
        v.allowSuppress = true;
        broker.Add(v);
    }

    const ChartLabelPlan plan = broker.Solve(7);

    CHECK(plan.generation == 7, "the plan carries its generation stamp");
    CHECK(plan.labels.size() == 8, "every request appears in the plan");

    // The excluded tick keeps exactly the position the caller gave it.
    const PlacedChartLabel* placedTick = nullptr;
    for (const PlacedChartLabel& l : plan.labels)
        if (l.klass == ChartLabelClass::AxisTick) placedTick = &l;
    CHECK(placedTick && Near(placedTick->bounds.x, 0.0) && Near(placedTick->bounds.y, 284.0),
          "an excluded label is passed through untouched");

    // No solved value label may sit under the legend.
    const Rect2Dd legendRect(280.0, 20.0, 100.0, 60.0);
    int overlapping = 0;
    for (const PlacedChartLabel& l : plan.labels) {
        if (l.klass != ChartLabelClass::ValueLabel || l.suppressed) continue;
        const double w = std::min(l.bounds.Right(), legendRect.Right()) -
                         std::max(l.bounds.Left(), legendRect.Left());
        const double h = std::min(l.bounds.Bottom(), legendRect.Bottom()) -
                         std::max(l.bounds.Top(), legendRect.Top());
        if (w > 0.01 && h > 0.01) ++overlapping;
    }
    CHECK(overlapping == 0, "solved labels steer around the obstacle legend");
    CHECK(plan.DrawableCount() <= plan.labels.size(), "suppressed labels are not drawable");
}

static void TestLabelBrokerUserData() {
    std::printf("Label broker (results map back to the caller's own indices)\n");

    LabelPlacementOptions opts;
    opts.bounds = Rect2Dd(0, 0, 300, 300);
    ChartLabelBroker broker(ChartLabelPolicy::Default(), opts);

    for (size_t i = 0; i < 5; ++i) {
        ChartLabelRequest r = MakeRequest("p" + std::to_string(i),
                                          ChartLabelClass::ValueLabel,
                                          40.0 + i * 50.0, 150.0);
        r.userData = 1000 + i;
        r.anchorRadius = 4.0;
        broker.Add(r);
    }

    const ChartLabelPlan plan = broker.Solve();
    std::vector<size_t> seen;
    for (const PlacedChartLabel& l : plan.labels) seen.push_back(l.userData);
    std::sort(seen.begin(), seen.end());

    CHECK(seen.size() == 5, "one result per request");
    CHECK(seen.front() == 1000 && seen.back() == 1004, "userData survives the solve");

    bool clearsMarks = true;
    for (const PlacedChartLabel& l : plan.labels) {
        if (l.suppressed) continue;
        // The label must not sit on top of the 4px mark it belongs to.
        const double cx = l.bounds.x + l.bounds.width * 0.5;
        if (std::abs(l.bounds.Bottom() - 150.0) < 1e-9 && std::abs(cx - 40.0) < 1e-9) {
            clearsMarks = false;
        }
    }
    CHECK(clearsMarks, "a label with an anchor radius clears its mark");
}

// =============================================================================
// PARALLEL AXIS MODEL
// =============================================================================

static ParallelAxisModel MakeIrisLikeModel() {
    ParallelAxisModel model;
    model.AddDimensionColumn("petal", {1.0, 2.0, 3.0, 4.0});
    model.AddDimensionColumn("sepal", {10.0, 20.0, 30.0, 40.0});
    model.AddDimensionColumn("width", {100.0, 300.0, 200.0, 400.0});
    model.SetRecordGroups({"a", "a", "b", "b"});
    return model;
}

static void TestPCPModelBasics() {
    std::printf("PCP model (columns, order, visibility, inversion)\n");

    ParallelAxisModel model = MakeIrisLikeModel();
    CHECK(model.DimensionCount() == 3 && model.RecordCount() == 4,
          "columns build dimensions and records");

    std::vector<size_t> order = model.DisplayOrder();
    CHECK(order.size() == 3 && order[0] == 0 && order[2] == 2,
          "the default display order is insertion order");

    model.MoveAxis(2, 0);            // drag "width" to the front
    order = model.DisplayOrder();
    CHECK(order[0] == 2 && order[1] == 0 && order[2] == 1,
          "MoveAxis reorders the display");

    model.SetAxisVisible(0, false);  // hide "petal"
    order = model.DisplayOrder();
    CHECK(order.size() == 2 && order[0] == 2 && order[1] == 1,
          "a hidden dimension leaves the display order");
    CHECK(Near(model.AxisU(0), 0.0) && Near(model.AxisU(1), 1.0),
          "axis positions respan after hiding");

    model.SetAxisVisible(0, true);
    ChartAxisSet axes;
    model.ConfigureAxes(axes);
    model.BuildCache(axes);
    CHECK(axes.Count() == 3, "one axis per visible dimension");
    CHECK(axes.At(0).inPlot && Near(axes.At(0).plotPosition, 0.0) &&
              Near(axes.At(2).plotPosition, 1.0),
          "axes are in-plot at their display positions");

    // Per-axis normalisation: each column's extremes hit 0 and 1.
    // Display order is now width, petal, sepal.
    CHECK(Near(model.NormalizedValue(0, 1), 0.0) &&
              Near(model.NormalizedValue(3, 1), 1.0),
          "per-axis: a column's extremes map to the axis ends");

    model.SetAxisInverted(0, true);  // invert petal (display slot 1)
    ChartAxisSet inverted;
    model.ConfigureAxes(inverted);
    model.BuildCache(inverted);
    CHECK(Near(model.NormalizedValue(0, 1), 1.0),
          "inversion flips a single axis");
}

static void TestPCPCommonScale() {
    std::printf("PCP model (common scale and standardisation)\n");

    ParallelAxisModel model;
    model.AddDimensionColumn("small", {0.0, 5.0, 10.0});
    model.AddDimensionColumn("large", {0.0, 50.0, 100.0});

    // Raw common scale: the same value lands at the same height on every axis.
    model.SetNormalization(PCPNormalization::CommonScale);
    ChartAxisSet axes;
    model.ConfigureAxes(axes);
    model.BuildCache(axes);
    CHECK(Near(model.NormalizedValue(1, 0), 0.05) &&
              Near(model.NormalizedValue(1, 1), 0.5),
          "raw common scale maps values onto one shared band");
    double lo = 0.0, hi = 0.0;
    model.SharedRange(lo, hi);
    CHECK(Near(lo, 0.0) && Near(hi, 100.0), "the shared range spans all columns");

    // Standardised: each column's mean sits at the same height even though the
    // units differ by 10x - the Iris look.
    model.SetStandardize(PCPStandardize::ZScore);
    ChartAxisSet zAxes;
    model.ConfigureAxes(zAxes);
    model.BuildCache(zAxes);
    CHECK(Near(model.NormalizedValue(1, 0), model.NormalizedValue(1, 1), 1e-9),
          "z-scored common scale aligns the column means");
    CHECK(Near(model.NormalizedValue(0, 0), model.NormalizedValue(0, 1), 1e-9),
          "and the standardised extremes");
}

static void TestPCPBrushes() {
    std::printf("PCP model (brush semantics: AND across axes, OR within)\n");

    ParallelAxisModel model = MakeIrisLikeModel();
    CHECK(model.RecordPasses(0) && model.PassingCount() == 4,
          "no brushes: everything passes");

    model.AddBrush(0, 1.5, 3.5);            // petal in [1.5, 3.5] -> records 1, 2
    CHECK(model.PassingCount() == 2 && !model.RecordPasses(0) && model.RecordPasses(1),
          "one brush filters its dimension");

    model.AddBrush(1, 25.0, 45.0);          // AND sepal in [25, 45] -> records 2, 3
    CHECK(model.PassingCount() == 1 && model.RecordPasses(2),
          "brushes on different axes intersect (AND)");

    model.AddBrush(0, 3.8, 4.2);            // OR petal in [3.8, 4.2] -> adds record 3
    CHECK(model.PassingCount() == 2 && model.RecordPasses(3),
          "brushes on the same axis union (OR)");

    model.ClearBrushes(0);
    CHECK(model.PassingCount() == 2, "clearing one axis keeps the other's filter");
    model.ClearBrushes();
    CHECK(model.PassingCount() == 4, "clearing all brushes restores everything");
}

static void TestPCPMissingAndHitTest() {
    std::printf("PCP model (missing values and nearest-line hit testing)\n");

    ParallelAxisModel model;
    model.AddDimensionColumn("a", {0.0, 1.0, std::nan("")});
    model.AddDimensionColumn("b", {0.0, 1.0, 0.5});
    ChartAxisSet axes;
    model.ConfigureAxes(axes);
    model.BuildCache(axes);

    CHECK(!model.HasValue(2, 0) && model.HasValue(2, 1),
          "a NaN cell is missing, its neighbours are not");

    // Record 0 runs along v=0, record 1 along v=1 (both columns share ranges).
    CHECK(model.NearestRecord(0.5, 0.05, 0.2) == 0,
          "the nearest line to a point near the bottom is record 0");
    CHECK(model.NearestRecord(0.5, 0.95, 0.2) == 1,
          "and near the top is record 1");
    CHECK(model.NearestRecord(0.5, 0.5, 0.05) == -1,
          "nothing within tolerance yields -1");
    // Record 2's segment is broken by the NaN, so it can never be hit.
    CHECK(model.NearestRecord(0.5, 0.55, 0.12) != 2,
          "a record with a missing endpoint is not hit through the gap");

    CHECK(MakeIrisLikeModel().Groups() == std::vector<std::string>({"a", "b"}),
          "groups come back distinct, in first-seen order");
}

// =============================================================================
// LABEL BOUNDS (spill into content-reserved margins)
// =============================================================================

static void TestSolveLabelBounds() {
    std::printf("SolveLabelBounds:\n");

    const Rect2Dd chart(0, 0, 800, 600);
    const Rect2Dd plot(60, 40, 700, 510);

    ChartMargins none;
    const Rect2Dd same = SolveLabelBounds(plot, none, chart);
    CHECK(Near(same.x, plot.x) && Near(same.y, plot.y) &&
              Near(same.width, plot.width) && Near(same.height, plot.height),
          "no content margins: label bounds are the plot area");

    // A vertical bar chart reserving a spill band above the bars.
    ChartMargins topBand;
    topBand.top = 20.0;
    const Rect2Dd spillTop = SolveLabelBounds(plot, topBand, chart);
    CHECK(Near(spillTop.y, plot.y - 20.0), "top spill band joins the bounds");
    CHECK(Near(spillTop.height, plot.height + 20.0), "height grows by the band");
    CHECK(Near(spillTop.x, plot.x) && Near(spillTop.width, plot.width),
          "horizontal extent unchanged");

    // A horizontal chart reserving a spill band right of the bars (the plot
    // here leaves 100px of right margin, so the 50px band fits unclamped).
    const Rect2Dd narrowPlot(60, 40, 640, 510);
    ChartMargins rightBand;
    rightBand.right = 50.0;
    const Rect2Dd spillRight = SolveLabelBounds(narrowPlot, rightBand, chart);
    CHECK(Near(spillRight.Right(), narrowPlot.Right() + 50.0),
          "right spill band joins the bounds");

    // Never past the element, whatever was asked for.
    ChartMargins greedy;
    greedy.top = 500.0;
    greedy.right = 500.0;
    const Rect2Dd clamped = SolveLabelBounds(plot, greedy, chart);
    CHECK(Near(clamped.y, chart.y) && Near(clamped.Right(), chart.Right()),
          "spill is clamped to the chart area");

    ChartMargins negative;
    negative.top = -30.0;
    const Rect2Dd guarded = SolveLabelBounds(plot, negative, chart);
    CHECK(Near(guarded.y, plot.y), "negative margins are ignored");
}

// =============================================================================
// HIGHLIGHT GEOMETRY
// =============================================================================

static void TestConfidenceEllipse() {
    std::printf("ComputeConfidenceEllipse:\n");

    CHECK(!ComputeConfidenceEllipse({{0, 0}, {1, 1}}, 0.95).valid,
          "fewer than three points is invalid");

    // Points spread along x with tiny y noise: near-horizontal major axis.
    std::vector<Point2Dd> flat;
    for (int i = 0; i < 20; ++i) {
        flat.emplace_back(static_cast<double>(i), (i % 2 == 0) ? 0.1 : -0.1);
    }
    const ChartEllipseSpec spec = ComputeConfidenceEllipse(flat, 0.95);
    CHECK(spec.valid, "flat spread yields a valid ellipse");
    CHECK(std::abs(spec.rotationRadians) < 0.05,
          "major axis lies along the spread");
    CHECK(spec.rx > 10.0 * spec.ry, "major axis dominates the minor");
    CHECK(Near(spec.center.x, 9.5, 1e-6) && Near(spec.center.y, 0.0, 1e-6),
          "centre is the mean");

    const ChartEllipseSpec fifty = ComputeConfidenceEllipse(flat, 0.50);
    CHECK(fifty.rx < spec.rx, "the 50% ellipse sits inside the 95% one");

    // An isotropic 4-corner cloud: near-circular ellipse.
    const std::vector<Point2Dd> square = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    const ChartEllipseSpec round = ComputeConfidenceEllipse(square, 0.95);
    CHECK(round.valid && Near(round.rx, round.ry, 1e-9),
          "isotropic cloud yields a circle");
}

static void TestHullExpandSmooth() {
    std::printf("ComputeConvexHull / ExpandPolygon / SmoothPolygonChaikin:\n");

    // A square with interior points: hull keeps only the four corners.
    const std::vector<Point2Dd> cloud = {{0, 0}, {4, 0}, {4, 4}, {0, 4},
                                         {2, 2}, {1, 3}, {3, 1}};
    const std::vector<Point2Dd> hull = ComputeConvexHull(cloud);
    CHECK(hull.size() == 4, "hull of a square cloud has four vertices");

    const std::vector<Point2Dd> grown = ExpandPolygon(hull, 2.0);
    CHECK(grown.size() == hull.size(), "expansion keeps the vertex count");
    // Every vertex moved exactly `padding` further from the centroid (2,2).
    bool allGrown = true;
    for (size_t i = 0; i < hull.size(); ++i) {
        const double before = std::hypot(hull[i].x - 2.0, hull[i].y - 2.0);
        const double after = std::hypot(grown[i].x - 2.0, grown[i].y - 2.0);
        if (!Near(after - before, 2.0, 1e-9)) allGrown = false;
    }
    CHECK(allGrown, "every vertex moved padding away from the centroid");

    const std::vector<Point2Dd> smooth = SmoothPolygonChaikin(hull, 1);
    CHECK(smooth.size() == 8, "one Chaikin pass doubles the vertex count");
    // Chaikin points stay on the hull's edges: within the original bounds.
    bool inside = true;
    for (const Point2Dd& p : smooth) {
        if (p.x < -1e-9 || p.x > 4.0 + 1e-9 ||
            p.y < -1e-9 || p.y > 4.0 + 1e-9) inside = false;
    }
    CHECK(inside, "smoothing never leaves the original outline");
}

// =============================================================================
// THEME AND PALETTE
// =============================================================================

static void TestThemeRegistry() {
    std::printf("ChartThemes registry:\n");

    CHECK(ChartThemes::Names().size() == 14, "fourteen built-in themes");
    CHECK(ChartThemes::Find("Dark") != nullptr, "Find resolves an exact name");
    CHECK(ChartThemes::Find("dARk") == ChartThemes::Find("Dark"),
          "Find is case-insensitive");
    CHECK(ChartThemes::Find("NoSuchTheme") == nullptr,
          "Find returns nullptr for an unknown name");
    CHECK(&ChartThemes::Get("NoSuchTheme") == &ChartThemes::Light(),
          "Get falls back to Light for an unknown name");
    CHECK(ChartThemes::Get("ocean").name == "Ocean",
          "Get returns the canonical capitalization");

    for (const std::string& name : ChartThemes::Names()) {
        const ChartTheme& theme = ChartThemes::Get(name);
        CHECK(!theme.palette.Empty(), ("palette not empty: " + name).c_str());
        CHECK(theme.palette.Size() >= 6 && theme.palette.Size() <= 10,
              ("palette size 6..10: " + name).c_str());
    }

    const ChartTheme& dark = ChartThemes::Dark();
    CHECK(dark.backgroundColor.r < 80 && dark.axisLabelColor.r > 120,
          "Dark theme is dark furniture with light labels");
}

static void TestPaletteCycling() {
    std::printf("ChartPalette cycling:\n");

    const ChartPalette& palette = ChartThemes::Light().palette;
    const size_t n = palette.Size();

    CHECK(palette.ColorAt(0) == palette.colors[0], "index 0 is the first colour");
    CHECK(palette.ColorAt(n - 1) == palette.colors[n - 1],
          "last in-range index is the last colour");
    CHECK(!(palette.ColorAt(n) == palette.colors[0]),
          "first wrapped colour is re-tinted, not a repeat");
    CHECK(palette.ColorAt(n).a == palette.colors[0].a,
          "re-tinting preserves alpha");
    CHECK(!(palette.ColorAt(n) == palette.ColorAt(2 * n)),
          "second wrap differs from the first wrap");

    const ChartPalette empty;
    CHECK(empty.ColorAt(3) == Color(128, 128, 128, 255),
          "empty palette yields the grey fallback");
}

static void TestPaletteCountAware() {
    std::printf("ChartPalette count-aware selection:\n");

    // Categorical list: first-k, untouched.
    const ChartPalette& bright = ChartThemes::Light().palette;
    CHECK(bright.ColorAt(2, 3) == bright.colors[2],
          "categorical: element 2 of 3 is base colour 2");

    // Ramp: spread across the run, ends included.
    const ChartPalette& ocean = ChartThemes::Ocean().palette;
    CHECK(ocean.isRamp, "Ocean palette is a ramp");
    CHECK(ocean.ColorAt(0, 3) == ocean.colors.front(),
          "ramp: first of 3 is the dark end");
    CHECK(ocean.ColorAt(2, 3) == ocean.colors.back(),
          "ramp: last of 3 is the light end");
    CHECK(ocean.ColorAt(0, 1) == ocean.colors[ocean.Size() / 2],
          "ramp: a single element takes the middle");
    CHECK(ocean.ColorAt(1, ocean.Size()) == ocean.colors[1],
          "ramp: count == size is the identity");

    // count > size falls back to tinted cycling.
    CHECK(ocean.ColorAt(ocean.Size(), ocean.Size() + 1) ==
              ocean.ColorAt(ocean.Size()),
          "count beyond size matches plain cycling");

    const std::vector<Color> five = bright.ColorsFor(5);
    CHECK(five.size() == 5, "ColorsFor returns the requested count");
    CHECK(five[4] == bright.ColorAt(4, 5), "ColorsFor agrees with ColorAt");
}

static void TestPaletteFromColormap() {
    std::printf("ChartPalette::FromColormap:\n");

    const ChartPalette viridis =
        ChartPalette::FromColormap(HeatmapColormap::Viridis, 12);
    CHECK(viridis.Size() == 12, "twelve colours sampled");
    CHECK(viridis.isRamp, "a sequential colormap yields a ramp palette");
    const std::vector<Color> anchors = ColormapAnchors(HeatmapColormap::Viridis);
    CHECK(viridis.colors.front() == anchors.front(),
          "sampling starts at the colormap's first anchor");
    CHECK(viridis.colors.back() == anchors.back(),
          "sampling ends at the colormap's last anchor");

    const ChartPalette spectral =
        ChartPalette::FromColormap(HeatmapColormap::Spectral, 4);
    CHECK(!spectral.isRamp, "a diverging colormap is not flagged as a ramp");

    const ChartPalette one =
        ChartPalette::FromColormap(HeatmapColormap::Viridis, 1);
    CHECK(one.Size() == 1, "a single-colour sample works");
    CHECK(ChartPalette::FromColormap(HeatmapColormap::Viridis, 0).Empty(),
          "zero-colour sample yields an empty palette");
}

// =============================================================================
// AXIS 1.1: SUB-BANDS, SYMMETRIC RANGES, CYCLIC CATEGORIES
// =============================================================================

static void TestAxisBandsAndSymmetry() {
    std::printf("Axis sub-bands, symmetric ranges and cyclic categories\n");

    ChartAxis price("price");
    price.SetRange(100.0, 200.0);
    price.bandStart = 0.3;
    price.bandEnd = 1.0;
    price.Finalize();
    CHECK(Near(price.Normalize(100.0), 0.3) && Near(price.Normalize(200.0), 1.0),
          "a sub-band maps the range onto [bandStart, bandEnd]");
    CHECK(Near(price.Denormalize(price.Normalize(137.5)), 137.5, 1e-9),
          "denormalise inverts the band");
    bool ticksInBand = true;
    for (const ChartTick& t : price.GenerateTicks(5)) {
        ticksInBand = ticksInBand && t.normalized >= 0.3 - 1e-9 && t.normalized <= 1.0 + 1e-9;
    }
    CHECK(ticksInBand, "ticks land inside the band");

    ChartAxis diverging("share");
    diverging.symmetric = true;
    diverging.Observe({-12.0, 30.0, 5.0});
    diverging.Finalize();
    CHECK(Near(diverging.Min(), -diverging.Max()) && diverging.Max() >= 30.0,
          "a symmetric auto range is centred on zero and covers the longer side");
    CHECK(Near(diverging.Normalize(0.0), 0.5), "zero sits in the middle");

    ChartAxis spokes("axes");
    spokes.scale = ChartScale::Category;
    spokes.categories = {"A", "B", "C", "D"};
    spokes.cyclic = true;
    spokes.Finalize();
    CHECK(Near(spokes.Normalize(0.0), 0.0) && Near(spokes.Normalize(3.0), 0.75),
          "a cyclic category axis spreads n slots over [0, 1) - the last stops short of the first");
}

static void TestAbsoluteLabels() {
    std::printf("Absolute axis labels (diverging charts)\n");
    ChartAxis pyramid("population");
    pyramid.symmetric = true;
    pyramid.absoluteLabels = true;
    pyramid.decimals = 1;
    pyramid.unitSuffix = "M";
    pyramid.Observe({-3.5, 3.0});
    pyramid.Finalize();
    CHECK(pyramid.FormatValue(-2.0) == "2.0M" && pyramid.FormatValue(2.0) == "2.0M",
          "both sides of zero read as magnitudes");
    bool noMinus = true;
    for (const ChartTick& t : pyramid.GenerateTicks(5)) {
        noMinus = noMinus && t.label.find('-') == std::string::npos;
    }
    CHECK(noMinus, "no tick label carries a minus sign");
    pyramid.formatter = [](double v) { return v < 0.0 ? std::string("neg") : std::string("pos"); };
    CHECK(pyramid.FormatValue(-1.0) == "pos", "the magnitude is taken before a custom formatter");
}

// =============================================================================
// LINE AND AREA SERIES
// =============================================================================

static void TestLineRuns() {
    std::printf("Line runs (shapes, gaps, knots)\n");
    ChartVerticalProjection projection;
    projection.SetPlotArea(Rect2Dd(0.0, 0.0, 100.0, 100.0));

    const double nan = std::nan("");
    const std::vector<ChartNormalizedPoint> points = {
        {0.0, 0.2}, {0.25, 0.8}, {0.5, nan}, {0.75, 0.4}, {1.0, 0.6}};

    ChartLineOptions options;
    options.samplesPerSegment = 4;
    std::vector<ChartLineRun> runs = BuildLineRuns(projection, points, options);
    CHECK(runs.size() == 2, "a NaN breaks the line into two runs");
    CHECK(runs.size() == 2 && runs[0].indices == std::vector<size_t>({0, 1}) &&
          runs[1].indices == std::vector<size_t>({3, 4}), "each run lists the points it joins");
    CHECK(!runs.empty() && runs[0].points.size() == 5 && runs[0].knots.size() == 2,
          "a straight run is sampled per segment and keeps one knot per point");
    CHECK(!runs.empty() && Near(runs[0].points.back().y, 20.0) && Near(runs[0].points.front().y, 80.0),
          "the run starts and ends on its knots");

    options.bridgeGaps = true;
    runs = BuildLineRuns(projection, points, options);
    CHECK(runs.size() == 1 && runs[0].indices.size() == 4, "bridgeGaps joins across the hole");

    options.bridgeGaps = false;
    options.shape = ChartLineShape::Curved;
    runs = BuildLineRuns(projection, {{0.0, 0.0}, {0.5, 1.0}, {1.0, 1.0}}, options);
    bool bounded = true;
    for (const Point2Dd& p : runs.front().points) bounded = bounded && p.y >= -1e-9 && p.y <= 100.0 + 1e-9;
    CHECK(bounded, "a curved line never overshoots its knots");

    options.shape = ChartLineShape::StepAfter;
    runs = BuildLineRuns(projection, {{0.0, 0.2}, {1.0, 0.8}}, options);
    // Holds 0.2 across the whole step, then rises at u = 1.
    bool held = true;
    for (size_t i = 0; i + 1 < runs.front().path.size(); ++i) {
        held = held && Near(runs.front().path[i].v, 0.2);
    }
    CHECK(held && Near(runs.front().path.back().v, 0.8), "StepAfter holds the value until the next point");

    {
        ChartLineOptions loop;
        loop.samplesPerSegment = 2;
        loop.closed = true;
        const auto closedRuns = BuildLineRuns(projection, {{0.0, 0.2}, {0.25, 0.5}, {0.5, 0.8}}, loop);
        CHECK(closedRuns.size() == 1 && closedRuns[0].path.size() == 7 &&
              Near(closedRuns[0].path.back().u, 1.0) && Near(closedRuns[0].path.back().v, 0.2),
              "a closed line returns to its first point one period on");
        CHECK(closedRuns[0].knots.size() == 3, "closing adds no marker");
    }
    runs = BuildLineRuns(projection, {{0.5, 0.5}}, options);
    CHECK(runs.size() == 1 && runs[0].points.empty() && runs[0].knots.size() == 1,
          "a lone point keeps its marker but draws no stroke");
}

static void TestAreaOutlinesAndStacking() {
    std::printf("Area outlines and line-family stacking\n");
    ChartVerticalProjection projection;
    projection.SetPlotArea(Rect2Dd(0.0, 0.0, 100.0, 100.0));

    ChartLineOptions options;
    options.samplesPerSegment = 1;
    const std::vector<ChartNormalizedPoint> top = {{0.0, 0.5}, {0.5, 0.7}, {1.0, 0.6}};
    const std::vector<ChartNormalizedPoint> base = {{0.0, 0.0}, {0.5, 0.0}, {1.0, 0.0}};
    const auto outlines = BuildAreaOutlines(projection, top, base, options);
    CHECK(outlines.size() == 1 && outlines[0].size() == 6,
          "one band: the top forward, the base back");

    const std::vector<std::vector<double>> series = {{1.0, 2.0, -1.0}, {3.0, std::nan(""), 2.0}};
    const ChartStackedValues stacked = StackSeriesValues(series, ChartBarArrangement::Stacked);
    CHECK(Near(stacked.base[1][0], 1.0) && Near(stacked.top[1][0], 4.0),
          "stacked: the second band starts on the first");
    CHECK(Near(stacked.base[1][1], 2.0) && Near(stacked.top[1][1], 2.0),
          "stacked: a missing value is a zero-thickness band, not a hole");
    CHECK(Near(stacked.top[0][2], -1.0) && Near(stacked.base[1][2], 0.0) && Near(stacked.top[1][2], 2.0),
          "stacked: negatives grow downward, positives upward");

    const ChartStackedValues percent = StackSeriesValues(series, ChartBarArrangement::PercentStacked);
    CHECK(Near(percent.top[1][0], 100.0) && Near(percent.top[0][0], 25.0),
          "percent stacking shares out the total");

    const ChartStackedValues grouped = StackSeriesValues(series, ChartBarArrangement::Grouped);
    CHECK(Near(grouped.base[1][0], 0.0) && std::isnan(grouped.top[1][1]),
          "grouped: every band on zero, a missing value stays a hole");
}

static void TestMarkerPolygons() {
    std::printf("Marker polygons\n");
    const Point2Dd c(10.0, 10.0);
    CHECK(ChartMarkerPolygon(ChartMarkerShape::Square, c, 4.0).size() == 4, "a square has four corners");
    CHECK(ChartMarkerPolygon(ChartMarkerShape::TriangleUp, c, 4.0).size() == 3, "a triangle has three");
    CHECK(ChartMarkerPolygon(ChartMarkerShape::Circle, c, 4.0).empty() &&
          ChartMarkerPolygon(ChartMarkerShape::Cross, c, 4.0).empty(),
          "circles and strokes have no polygon");
    const auto up = ChartMarkerPolygon(ChartMarkerShape::TriangleUp, c, 4.0);
    CHECK(up.size() == 3 && up[0].y < c.y, "TriangleUp points up");
}

// =============================================================================
// ANALYSIS
// =============================================================================

static void TestSqrtScale() {
    std::printf("Sqrt scale (area-true radii)\n");
    ChartAxis radius("radius");
    radius.scale = ChartScale::Sqrt;
    radius.SetRange(0.0, 100.0);
    radius.Finalize();
    CHECK(Near(radius.Normalize(25.0), 0.5), "a quarter of the range lands halfway out");
    CHECK(Near(radius.Denormalize(radius.Normalize(64.0)), 64.0, 1e-9), "sqrt round-trips");

    ChartAxis signedAxis("signed");
    signedAxis.scale = ChartScale::Sqrt;
    signedAxis.SetRange(-100.0, 100.0);
    signedAxis.Finalize();
    CHECK(Near(signedAxis.Normalize(0.0), 0.5) && signedAxis.Normalize(-25.0) < 0.5,
          "the signed root keeps negatives below zero");
}

static void TestAnalysisHelpers() {
    std::printf("Analysis (trend fit, moving averages, Heikin-Ashi)\n");
    const ChartLinearFit fit = FitLinearTrend({1.0, 2.0, 3.0, 4.0}, {3.0, 5.0, 7.0, 9.0});
    CHECK(fit.valid && Near(fit.slope, 2.0) && Near(fit.intercept, 1.0) && Near(fit.r2, 1.0),
          "an exact line fits with r^2 = 1");
    CHECK(!FitLinearTrend({2.0, 2.0}, {1.0, 5.0}).valid, "identical x values have no slope");

    const std::vector<double> sma = MovingAverage({1.0, 2.0, 3.0, 4.0, std::nan(""), 6.0}, 3);
    CHECK(std::isnan(sma[1]) && Near(sma[2], 2.0) && Near(sma[3], 3.0),
          "the moving average starts once a full window exists");
    CHECK(std::isnan(sma[4]) && std::isnan(sma[5]), "a window holding a gap is a gap");

    const std::vector<double> ema = ExponentialMovingAverage({2.0, 4.0, 6.0, 8.0}, 2);
    CHECK(std::isnan(ema[0]) && Near(ema[1], 3.0) && Near(ema[2], 5.0),
          "the EMA seeds from the first window's mean");

    const std::vector<ChartCandle> ha = HeikinAshiCandles({{10, 12, 9, 11}, {11, 14, 10, 13}});
    CHECK(Near(ha[0].close, 10.5) && Near(ha[0].open, 10.5) && Near(ha[1].open, 10.5),
          "Heikin-Ashi opens on the previous bar's midpoint");
    CHECK(ha[1].high >= ha[1].open && ha[1].low <= ha[1].close, "the HA range covers its body");
}

static void TestNiceRangeAndSignedPrefix() {
    std::printf("Nice auto ranges and signed unit prefixes\n");
    ChartAxis axis("value");
    axis.Observe({0.0, 1072.0});
    axis.Finalize();
    CHECK(Near(axis.Max(), 1200.0), "0..1072 rounds to 0..1200, not 0..1500");
    const std::vector<ChartTick> ticks = axis.GenerateTicks(6);
    CHECK(ticks.size() >= 5, "a range that holds six ticks gets at least five");

    ChartAxis money("money");
    money.SetRange(-50.0, 50.0);
    money.unitPrefix = "$";
    money.decimals = 0;
    money.Finalize();
    CHECK(money.FormatValue(-25.0) == "-$25", "the minus sign leads the prefix");
    CHECK(money.FormatValue(25.0) == "$25", "positives are unchanged");

    ChartAxis padded("padded");
    padded.rangePadding = 0.1;
    padded.Observe({45.0, 78.0});
    padded.Finalize();
    CHECK(padded.Min() < 45.0 && padded.Max() > 78.0, "range padding keeps the extremes off the edges");
    ChartAxis fromZero("fromZero");
    fromZero.rangePadding = 0.1;
    fromZero.Observe({0.0, 78.0});
    fromZero.Finalize();
    CHECK(Near(fromZero.Min(), 0.0), "padding never crosses a zero baseline");
}

static void TestPinnedLabels() {
    std::printf("Pinned labels (exact placement, dropped rather than slid)\n");
    LabelPlacementOptions options;
    ChartLabelBroker broker(ChartLabelPolicy::Default(), options);

    auto header = [](double x, int priority) {
        ChartLabelRequest r;
        r.text = "20%";
        r.anchor = Point2Dd(x, 100.0);
        r.textSize = Size2Dd(30.0, 12.0);
        r.preferredSide = LabelSide::Top;
        r.pinned = true;
        r.allowSuppress = true;
        r.priority = priority;
        return r;
    };
    broker.Add(header(100.0, 5));
    broker.Add(header(110.0, 1));    // overlaps the first: must drop, not slide
    broker.Add(header(200.0, 1));    // clear of both
    const ChartLabelPlan plan = broker.Solve(1);

    CHECK(plan.labels.size() == 3, "every pinned request is in the plan");
    bool exact = false, dropped = false, kept = false;
    for (const PlacedChartLabel& l : plan.labels) {
        const double cx = l.bounds.x + l.bounds.width * 0.5;
        if (Near(cx, 100.0) && !l.suppressed && Near(l.bounds.Bottom(), 96.0)) exact = true;
        if (Near(cx, 110.0) && l.suppressed) dropped = true;
        if (Near(cx, 200.0) && !l.suppressed) kept = true;
    }
    CHECK(exact, "the winner sits exactly above its anchor");
    CHECK(dropped, "a colliding pinned label is suppressed in place, not moved");
    CHECK(kept, "a clear pinned label is kept");
}

// =============================================================================

// =============================================================================
// AXIS DISTRIBUTIONS
// =============================================================================

static void TestHistogramBinning() {
    std::printf("Axis distribution: histogram binning\n");

    const std::vector<double> values{0.0, 0.1, 0.2, 0.5, 0.9, 1.0, 1.5, NAN, -0.5};
    const ChartHistogram h = ComputeHistogram(values, 0.0, 1.0, 4);
    CHECK(h.counts.size() == 4, "the requested bin count is used");
    CHECK(Near(h.BinWidth(), 0.25), "the bins split the interval evenly");
    CHECK(h.counts[0] == 3 && h.counts[1] == 0 && h.counts[2] == 1 && h.counts[3] == 2,
          "values fall in their bins and the top edge counts in the last bin");
    CHECK(h.total == 6, "values outside the interval and NaN are not counted");
    CHECK(h.maxCount == 3, "the tallest bin is reported");

    std::vector<double> many;
    for (int i = 0; i < 1000; ++i) many.push_back(static_cast<double>(i % 100) / 100.0);
    const int fd = FreedmanDiaconisBinCount(many, 0.0, 1.0);
    // IQR 0.495, n 1000: width 2 * 0.495 / 10 = 0.099 -> ceil(10.1) = 11 bins.
    CHECK(fd == 11, "Freedman-Diaconis: width 2 IQR / cbrt(n)");
    CHECK(ComputeHistogram(many, 0.0, 1.0, 0).counts.size() == static_cast<size_t>(fd),
          "bin count 0 selects Freedman-Diaconis");
    CHECK(FreedmanDiaconisBinCount({5.0, 5.0, 5.0, 5.0}, 0.0, 10.0) >= 1,
          "a zero IQR falls back to a positive bin count");
    CHECK(FreedmanDiaconisBinCount(many, 0.0, 1.0, 4) == 4, "the bin count is capped");

    const ChartHistogram empty = ComputeHistogram({}, 0.0, 1.0, 3);
    CHECK(empty.total == 0 && empty.maxCount == 0 && empty.counts.size() == 3,
          "no values gives empty bins, not a crash");
}

static void TestKernelDensity() {
    std::printf("Axis distribution: kernel density\n");

    std::vector<double> values;
    for (int i = 0; i < 400; ++i) values.push_back(std::sin(i * 0.37) * 0.15 + 0.5);
    const double bw = SilvermanBandwidth(values);
    CHECK(bw > 0.0 && bw < 0.2, "Silverman's bandwidth is positive and on the data's scale");

    const size_t samples = 201;
    const std::vector<double> dens = ComputeKernelDensity(values, -0.5, 1.5, samples);
    CHECK(dens.size() == samples, "one density per sample point");
    double integral = 0.0;
    for (size_t i = 0; i + 1 < samples; ++i) integral += (dens[i] + dens[i + 1]) * 0.5 * 0.01;
    CHECK(Near(integral, 1.0, 0.02), "the density integrates to one");
    const size_t peak = static_cast<size_t>(
        std::max_element(dens.begin(), dens.end()) - dens.begin());
    const double peakAt = -0.5 + 0.01 * static_cast<double>(peak);
    CHECK(peakAt > 0.3 && peakAt < 0.7, "the density peaks where the values are");
    CHECK(dens.front() < 1e-6 && dens.back() < 1e-6, "and vanishes far from them");

    const std::vector<double> one = ComputeKernelDensity({0.25}, 0.0, 1.0, 11);
    CHECK(one[2] > 0.0 && one[2] >= one[0] && one[2] >= one[10],
          "a single value is a narrow peak, not nothing");
    CHECK(SilvermanBandwidth({1.0}) == 0.0, "one value has no Silverman bandwidth");
}

static void TestBoxSummary() {
    std::printf("Axis distribution: box summary\n");

    const ChartBoxSummary s = ComputeBoxSummary({1, 2, 3, 4, 5, 6, 7, 8, 9, 100, NAN});
    CHECK(s.valid && s.count == 10, "non-finite values are skipped");
    CHECK(Near(s.median, 5.5), "the median interpolates between the middle values");
    CHECK(Near(s.q1, 3.25) && Near(s.q3, 7.75), "quartiles interpolate (type 7)");
    CHECK(Near(s.whiskerLow, 1.0), "the low whisker ends at the smallest value inside the fence");
    CHECK(Near(s.whiskerHigh, 9.0), "the high whisker stops short of the outlier");
    CHECK(s.outliers.size() == 1 && Near(s.outliers[0], 100.0), "the outlier is listed");
    CHECK(Near(s.minimum, 1.0) && Near(s.maximum, 100.0), "the extremes are kept");

    const ChartBoxSummary single = ComputeBoxSummary({4.0});
    CHECK(single.valid && Near(single.q1, 4.0) && Near(single.q3, 4.0) &&
          Near(single.whiskerLow, 4.0) && Near(single.whiskerHigh, 4.0),
          "one value collapses the box onto it");
    CHECK(!ComputeBoxSummary({}).valid, "no values is not a summary");

    ChartAxis axis("v");
    axis.Observe({3.0, NAN, 1.0, 2.0});
    CHECK(axis.Samples().size() == 3 && Near(axis.Samples()[0], 3.0),
          "ChartAxis::Samples is what the axis observed, NaN left out");
}

// The numbers of an axis are read by a person: in their regional format.
void TestNumbersInTheRegionalFormat() {
    std::printf("TestNumbersInTheRegionalFormat\n");
    ChartAxis money("money");
    money.SetRange(0.0, 100.0);
    money.decimals = 2;
    money.unitSuffix = " EUR";
    money.Finalize();
    const auto last = [&] { return money.GenerateTicks(5).back().label; };
    CHECK(last() == "100.00 EUR", "a point in English");
    CHECK(FormatCompactNumber(1234567.0, 2) == "1.23M" && ChartNumber(-0.001, 2) == "0.00", "shortened, and never minus zero");

    UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats("de"));
    CHECK(last() == "100,00 EUR", "a comma in German");
    CHECK(money.FormatValue(1234.5) == "1234,50 EUR", "not grouped, as in English");
    CHECK(FormatCompactNumber(1234567.0, 2) == "1,23M", "the shortened number too");
    CHECK(ChartNumberShort(0.25) == "0,25" && ChartNumberShort(1234.0) == "1234" && ChartNumberShort(2.594e-6, 3) == "2,59e-06",
          "significant digits, no trailing zeros");
    CHECK(ChartNumberText("$1.5 Mio.") == "$1,5 Mio." && ChartNumberText("12 %") == "12 %",
          "in a text the application's own format wrote, only the number's mark");

    UltraLocalisation::LocaleFormats arabic = UltraLocalisation::LanguageFormats("en");
    arabic.decimal = "\xD9\xAB";   // U+066B, two bytes
    UltraLocalisation::OverrideSystemFormats(arabic);
    CHECK(ChartNumber(1.5, 1) == "1\xD9\xAB" "5" && ChartNumberShort(1.5) == "1\xD9\xAB" "5", "a mark of more than one byte");
    UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats("en"));
}

int main() {
    std::printf("=== ChartEngineTest ===\n\n");
    // English numbers, whatever machine the test runs on.
    UltraLocalisation::OverrideSystemFormats(UltraLocalisation::LanguageFormats("en"));

    TestLinearAxis();
    TestExplicitRangeAndOutOfRange();
    TestDegenerateRange();
    TestNaNIsIgnored();
    TestLogAxis();
    TestZScoreAndPercentile();
    TestCategoryAxis();
    TestCategoryPadding();
    TestGroupedBarSpans();
    TestStackedBarSpans();
    TestPercentStackedBarSpans();
    TestBarSpansRaggedAndGapped();
    TestBarOutlineRounding();
    TestBarConnections();
    TestTicksAndFormatting();
    TestNumbersInTheRegionalFormat();
    TestAxisSet();
    TestLayoutNegotiation();
    TestVerticalAndHorizontalProjections();
    TestPolarProjection();
    TestTernaryProjection();
    TestLabelPolicyRoles();
    TestLabelBrokerRouting();
    TestLabelBrokerUserData();
    TestPCPModelBasics();
    TestPCPCommonScale();
    TestPCPBrushes();
    TestPCPMissingAndHitTest();
    TestSolveLabelBounds();
    TestConfidenceEllipse();
    TestHullExpandSmooth();
    TestThemeRegistry();
    TestPaletteCycling();
    TestPaletteCountAware();
    TestPaletteFromColormap();
    TestAxisBandsAndSymmetry();
    TestAbsoluteLabels();
    TestLineRuns();
    TestAreaOutlinesAndStacking();
    TestMarkerPolygons();
    TestAnalysisHelpers();
    TestNiceRangeAndSignedPrefix();
    TestPinnedLabels();
    TestSqrtScale();
    TestHistogramBinning();
    TestKernelDensity();
    TestBoxSummary();

    std::printf("\n%s (%d failure%s)\n",
                g_failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                g_failures, g_failures == 1 ? "" : "s");
    return g_failures == 0 ? 0 : 1;
}
