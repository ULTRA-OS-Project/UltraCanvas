// Apps/ArtCreator/ArtCreatorLineGallery.h
// ArtCreator's line gallery: what a line is made of besides its colour and
// its width - an arrowhead at either end, a width profile (the line thinning
// towards an end, or bulging), a brush stamped along it, and a style of
// dashes - as a LineStyle of small numbers, the choices of the option bar's
// lists.
//
// Apply puts a style into a stroke and Read finds it again in one, from the
// stroke alone: a line drawn, saved and opened again shows its style in the
// lists. The dashes are measured in line widths, so a pattern keeps its
// proportions when the width changes (SetWidth) and is known again at any
// width; a pattern that is none of the gallery's - an imported drawing's -
// reads as kOwnDashes and is left as it is.
//
// Header-only, so the test reaches it without the window; the names the
// lists show are the window's (ArtCreatorTools).
// Version: 1.1.0 - a width of 0 (no line) and back: the dashes wait in the size of a 1 pt line's
// Version: 1.0.0 - LineStyle, Apply, Read, Profile, Brush, Dashes, SetWidth (from ArtCreatorTools.cpp)
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework
#pragma once

#include "DataFormats/UltraCanvasVectorStorage.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace UltraCanvas {
namespace ArtLineGallery {

// How many choices each list has.
constexpr int kProfileCount = 5;   // constant, taper to end, taper from start, taper both ends, bulge
constexpr int kBrushCount = 4;     // none, dots, dashes, hearts
constexpr int kDashCount = 5;      // solid, dotted, dashed, dash-dot, long dashes
// A dash pattern that is none of the gallery's: the line's own.
constexpr int kOwnDashes = -1;

// A line's style: an index into each list.
struct LineStyle {
    int startArrow = 0;        // VectorStorage::ArrowheadKind
    int endArrow = 0;
    float arrowScale = 1.0f;
    int profile = 0;           // 0 constant, 1 taper to end, 2 taper from start, 3 taper both ends, 4 bulge
    int brush = 0;             // 0 none, 1 dots, 2 dashes, 3 hearts
    int dash = 0;              // 0 solid, 1 dotted, 2 dashed, 3 dash-dot, 4 long dashes; kOwnDashes
};

// ===== WIDTH PROFILES =====
// The width along the line, as factors of its width at fractions of its
// length; none for a constant width.
inline std::vector<VectorStorage::WidthSample> Profile(int index) {
    switch (index) {
        case 1: return {{0.0f, 1.0f}, {1.0f, 0.0f}};
        case 2: return {{0.0f, 0.0f}, {1.0f, 1.0f}};
        case 3: return {{0.0f, 0.0f}, {0.5f, 1.0f}, {1.0f, 0.0f}};
        case 4: return {{0.0f, 0.35f}, {0.5f, 1.0f}, {1.0f, 0.35f}};
        default: return {};
    }
}

// ===== BRUSHES =====
// What is stamped along the line, black (Apply gives it the line's colour);
// none for no brush.
inline std::optional<VectorStorage::BrushData> Brush(int index) {
    using namespace VectorStorage;
    if (index <= 0) return std::nullopt;
    BrushData b;
    b.Stamp = std::make_shared<VectorGroup>();
    b.Stamp->Id = "brush-stamp";
    switch (index) {
        case 1: {   // dots
            auto dot = std::make_shared<VectorCircle>();
            dot->Center = Point2Dd(0, 0);
            dot->Radius = 5;
            dot->Style.Fill = Color(0, 0, 0, 255);
            b.Stamp->AddChild(dot);
            b.Spacing = 1.6f;
            break;
        }
        case 2: {   // dashes
            auto dash = std::make_shared<VectorRect>();
            dash->Bounds = Rect2Dd(0, 0, 14, 5);
            dash->RadiusX = dash->RadiusY = 2.5f;
            dash->Style.Fill = Color(0, 0, 0, 255);
            b.Stamp->AddChild(dash);
            b.Spacing = 1.5f;
            break;
        }
        default: {  // hearts
            auto heart = std::make_shared<VectorPath>();
            heart->MoveTo(0, 6);
            heart->CurveTo(-8, -2, -8, -10, -3, -10);
            heart->CurveTo(-1, -10, 0, -8, 0, -7);
            heart->CurveTo(0, -8, 1, -10, 3, -10);
            heart->CurveTo(8, -10, 8, -2, 0, 6);
            heart->ClosePath();
            heart->Style.Fill = Color(0, 0, 0, 255);
            b.Stamp->AddChild(heart);
            b.Spacing = 1.3f;
            break;
        }
    }
    return b;
}

// ===== DASHES =====
// The patterns in line widths: a dash's length, then the gap to the next.
// Dotted is round dots - dashes of no length under round caps, a dot's
// width between two - and the dot of dash-dot is one too; the dashes of the
// others are the lengths they say, under round caps as well (the cap's half
// width either end is on top of the dash and off the gap).
inline const std::vector<std::vector<double>>& DashPatterns() {
    static const std::vector<std::vector<double>> patterns = {
        {},
        {0.0, 2.0},
        {3.0, 3.0},
        {3.0, 3.0, 0.0, 3.0},
        {7.0, 3.0},
    };
    return patterns;
}

// The dash pattern of a style for a line `width` wide, in document units;
// none for solid, and for an index that is no style.
inline std::vector<double> Dashes(int index, float width) {
    const auto& patterns = DashPatterns();
    if (index <= 0 || index >= static_cast<int>(patterns.size())) return {};
    std::vector<double> dashes = patterns[static_cast<size_t>(index)];
    for (double& d : dashes) d *= std::max(0.05f, width);
    return dashes;
}

// The width a stroke's dashes are measured in: its own; for a line of no
// width, which is not drawn, 1 - its dashes keep a 1 pt line's size, so they
// are still there, and known, when it has a width again.
inline float DashWidth(float width) { return width > 1e-6f ? width : 1.0f; }

// Which style a stroke's dashes are: 0 for none, kOwnDashes for a pattern
// that is none of the gallery's.
inline int DashStyleOf(const VectorStorage::StrokeData& stroke) {
    if (stroke.DashArray.empty()) return 0;
    const float width = DashWidth(stroke.Width);
    const auto& patterns = DashPatterns();
    for (size_t i = 1; i < patterns.size(); ++i) {
        if (patterns[i].size() != stroke.DashArray.size()) continue;
        bool same = true;
        for (size_t k = 0; k < patterns[i].size(); ++k)
            if (std::fabs(patterns[i][k] - stroke.DashArray[k] / width) > 0.05) same = false;
        if (same) return static_cast<int>(i);
    }
    return kOwnDashes;
}

// Sets a stroke's width; its dash pattern keeps its proportions, through a
// width of 0 (no line) too.
inline void SetWidth(VectorStorage::StrokeData& stroke, float width) {
    if (!stroke.DashArray.empty()) {
        const double k = DashWidth(width) / DashWidth(stroke.Width);
        for (double& d : stroke.DashArray) d *= k;
        stroke.DashOffset *= k;
    }
    stroke.Width = width;
}

// ===== A STYLE INTO A STROKE, AND BACK =====
// Puts the style's arrowheads, profile, brush and dashes into a stroke, for
// the width the stroke has.
inline void Apply(VectorStorage::StrokeData& stroke, const LineStyle& style) {
    using namespace VectorStorage;
    stroke.StartArrow.Kind = static_cast<ArrowheadKind>(std::clamp(style.startArrow, 0, ArrowheadKindCount - 1));
    stroke.StartArrow.Scale = style.arrowScale;
    stroke.EndArrow.Kind = static_cast<ArrowheadKind>(std::clamp(style.endArrow, 0, ArrowheadKindCount - 1));
    stroke.EndArrow.Scale = style.arrowScale;
    stroke.WidthProfile = Profile(style.profile);
    // A pattern of the line's own stays; a choice of the gallery's replaces
    // it. Round caps make the dots, and the dashes' ends.
    if (style.dash >= 0) {
        stroke.DashArray = Dashes(style.dash, DashWidth(stroke.Width));
        stroke.DashOffset = 0.0;
        if (!stroke.DashArray.empty()) stroke.LineCap = StrokeLineCap::Round;
    }
    stroke.Brush = Brush(style.brush);
    // The brush stamps take the line's colour.
    if (stroke.Brush && stroke.Brush->Stamp) {
        if (auto* c = std::get_if<Color>(&stroke.Fill))
            for (auto& child : stroke.Brush->Stamp->Children) if (child) child->Style.Fill = *c;
    }
}

// Reads a stroke's style. The arrow scale is an arrowhead's where the
// stroke has one; where it has none, `style` keeps the scale it came with.
inline void Read(const VectorStorage::StrokeData& stroke, LineStyle& style) {
    using namespace VectorStorage;
    style.startArrow = static_cast<int>(stroke.StartArrow.Kind);
    style.endArrow = static_cast<int>(stroke.EndArrow.Kind);
    style.arrowScale = stroke.StartArrow.IsSet() ? stroke.StartArrow.Scale
                     : stroke.EndArrow.IsSet() ? stroke.EndArrow.Scale : style.arrowScale;
    style.profile = 0;
    for (int i = 1; i < kProfileCount; ++i) {
        const auto p = Profile(i);
        if (p.size() != stroke.WidthProfile.size()) continue;
        bool same = true;
        for (size_t k = 0; k < p.size(); ++k)
            if (std::fabs(p[k].T - stroke.WidthProfile[k].T) > 1e-4f || std::fabs(p[k].Factor - stroke.WidthProfile[k].Factor) > 1e-4f) same = false;
        if (same) { style.profile = i; break; }
    }
    style.dash = DashStyleOf(stroke);
    style.brush = 0;
    if (stroke.HasBrush() && stroke.Brush->Stamp && !stroke.Brush->Stamp->Children.empty()) {
        const auto& first = stroke.Brush->Stamp->Children.front();
        style.brush = first->Type == VectorElementType::Circle ? 1
                    : first->Type == VectorElementType::Rectangle || first->Type == VectorElementType::RoundedRectangle ? 2 : 3;
    }
}

} // namespace ArtLineGallery
} // namespace UltraCanvas
