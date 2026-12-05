// Apps/ArtCreator/ArtCreatorShapes.h
// The preset shapes ArtCreator draws from a few numbers: a spiral (from its
// centre out to its outer end, so many turns, evenly spaced or widening), a
// waveform (sine, triangle, square or sawtooth filling a rectangle, so long
// a wave, its height optionally oscillating between full and a minimum) and
// a speech bubble (a rounded rectangle or an oval with a tail out to a
// point, in one outline).
//
// Each is an ordinary path - straight lines and cubic Béziers - so every file
// format keeps it and every tool edits it. To keep its numbers editable the
// numbers are remembered against the path they made (Remember / SpiralOf /
// WaveOf): a path that is still exactly what they made - moved, scaled or
// turned, which changes only the element's transform, copied, or brought
// back by an undo - is that spiral or wave again; a path edited node by node
// is not. The memory lasts while ArtCreator runs. Header-only, so the test
// reaches it without the window.
// Version: 1.1.0 - BubblePath, BubbleOf
// Version: 1.0.0 - SpiralPath, WavePath, Remember, SpiralOf, WaveOf
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework
#pragma once

#include "DataFormats/UltraCanvasVectorStorage.h"
#include "DataFormats/UltraCanvasVectorPathOps.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace UltraCanvas {
namespace ArtShapes {

constexpr double kPi = 3.14159265358979323846;

// A spiral from near its centre out to its outer end.
struct SpiralSpec {
    Point2Dd centre;
    double radius = 50;          // of the outer end
    double endAngle = 0;         // radians, the outer end's direction from the centre
    double turns = 3;
    double inner = 0.05;         // where it starts, as a fraction of the radius (0..0.9)
    bool widening = true;        // the turns further apart outward (else evenly spaced)
    bool clockwise = true;       // as seen on the page, going outward
};

enum class WaveForm { Sine = 0, Triangle, Square, Sawtooth };
constexpr int WaveFormCount = 4;

// A waveform across a rectangle: its middle line the axis, half its height
// the full amplitude, starting on the axis (going up) at the left edge.
struct WaveSpec {
    Rect2Dd box;
    WaveForm form = WaveForm::Sine;
    double length = 40;          // of one full wave, document units
    double oscillation = 160;    // of one rise and fall of the height
    double minHeight = 1.0;      // the lowest height, as a fraction of the full (1: steady)
};

// A speech bubble: a body (a rounded rectangle, or an oval filling the
// box) and a straight tail from its edge out to the tip, one closed outline.
// A tip inside the body draws no tail.
struct BubbleSpec {
    Rect2Dd box;                 // the body
    bool oval = false;
    double radius = 12;          // the rounded rectangle's corners
    Point2Dd tip;                // where the tail points
    double tailWidth = 24;       // where the tail meets the body
};

namespace Detail {
    using VectorConverter::PathOps::FlatSeg;

    inline void Cubic(std::vector<FlatSeg>& segs, const Point2Dd& p0, const Point2Dd& d0,
                      const Point2Dd& p1, const Point2Dd& d1, double dt) {
        // Hermite to Bézier: the handles a third of the step along the slopes.
        segs.push_back({FlatSeg::Cubic, {Point2Dd(p0.x + d0.x * dt / 3, p0.y + d0.y * dt / 3),
                                         Point2Dd(p1.x - d1.x * dt / 3, p1.y - d1.y * dt / 3), p1}, false});
    }

    // How high the wave is at x, as a fraction of the full height, and how
    // fast that changes.
    inline double Envelope(const WaveSpec& w, double x, double* slope = nullptr) {
        if (slope) *slope = 0;
        const double m = std::clamp(w.minHeight, 0.0, 1.0);
        if (m >= 1.0 || w.oscillation <= 1e-9) return 1.0;
        const double a = 2 * kPi * (x - w.box.x) / w.oscillation;
        if (slope) *slope = -(1 - m) * 0.5 * std::sin(a) * 2 * kPi / w.oscillation;
        return m + (1 - m) * 0.5 * (1 + std::cos(a));
    }
}

// The smallest wave length a box takes: no more than 200 waves across it.
inline double MinWaveLength(const Rect2Dd& box) { return std::max(0.5, box.width / 200.0); }

inline VectorStorage::PathData SpiralPath(const SpiralSpec& s) {
    using Detail::FlatSeg;
    std::vector<FlatSeg> segs;
    const double turns = std::clamp(s.turns, 0.25, 50.0);
    const double R = std::max(1e-6, s.radius);
    const double inner = std::clamp(s.inner, 0.0, 0.9);
    const double sweep = (s.clockwise ? 1.0 : -1.0) * 2 * kPi * turns;   // page y runs down
    const double a0 = s.endAngle - sweep;
    const double logInner = std::log(std::max(inner, 0.01));
    auto radiusAt = [&](double t, double& dr) {
        if (s.widening) {
            const double r = R * std::exp(logInner * (1 - t));
            dr = -logInner * r;
            return r;
        }
        dr = R * (1 - inner);
        return R * (inner + (1 - inner) * t);
    };
    auto pointAt = [&](double t, Point2Dd& d) {
        double dr = 0;
        const double r = radiusAt(t, dr);
        const double a = a0 + sweep * t;
        const double c = std::cos(a), sn = std::sin(a);
        d = Point2Dd(dr * c - r * sweep * sn, dr * sn + r * sweep * c);
        return Point2Dd(s.centre.x + r * c, s.centre.y + r * sn);
    };
    // An eighth of a turn a segment.
    const int n = std::max(2, static_cast<int>(std::ceil(turns * 8)));
    const double dt = 1.0 / n;
    Point2Dd d0;
    Point2Dd p0 = pointAt(0, d0);
    segs.push_back({FlatSeg::Move, {p0}, false});
    for (int i = 1; i <= n; ++i) {
        Point2Dd d1;
        const Point2Dd p1 = pointAt(i * dt, d1);
        Detail::Cubic(segs, p0, d0, p1, d1, dt);
        p0 = p1; d0 = d1;
    }
    return VectorConverter::PathOps::SegsToPathData(segs);
}

inline VectorStorage::PathData WavePath(const WaveSpec& w) {
    using Detail::FlatSeg;
    std::vector<FlatSeg> segs;
    const Rect2Dd& b = w.box;
    if (b.width <= 0) return {};
    const double x0 = b.x, x1 = b.x + b.width;
    const double axis = b.y + b.height / 2, amp = b.height / 2;
    const double L = std::max(w.length, MinWaveLength(b));
    auto at = [&](double x, double v) {
        return Point2Dd(x, axis - amp * Detail::Envelope(w, x) * v);
    };
    if (w.form == WaveForm::Sine) {
        // A cubic each quarter wave, through the axis and the crests.
        auto slope = [&](double x) {
            double de = 0;
            const double e = Detail::Envelope(w, x, &de);
            const double a = 2 * kPi * (x - x0) / L;
            return Point2Dd(1, -amp * (de * std::sin(a) + e * std::cos(a) * 2 * kPi / L));
        };
        auto point = [&](double x) { return at(x, std::sin(2 * kPi * (x - x0) / L)); };
        double xa = x0;
        Point2Dd pa = point(xa), da = slope(xa);
        segs.push_back({FlatSeg::Move, {pa}, false});
        for (int k = 1; xa < x1 - 1e-9; ++k) {
            const double xb = std::min(x1, x0 + k * L / 4);
            const Point2Dd pb = point(xb), db = slope(xb);
            Detail::Cubic(segs, pa, da, pb, db, xb - xa);
            xa = xb; pa = pb; da = db;
        }
        return VectorConverter::PathOps::SegsToPathData(segs);
    }
    // The straight forms: their corners in one wave (where along it, how
    // high), the next wave starting where this one ends - a square's and a
    // sawtooth's drop is the step from the last corner to the next wave's
    // first, straight down.
    std::vector<std::pair<double, double>> corners;
    switch (w.form) {
        case WaveForm::Triangle: corners = {{0, 0}, {0.25, 1}, {0.75, -1}}; break;
        case WaveForm::Square:   corners = {{0, 1}, {0.5, 1}, {0.5, -1}, {1, -1}}; break;
        default:                 corners = {{0, -1}, {1, 1}}; break;   // sawtooth
    }
    bool first = true;
    Point2Dd prev;
    double prevX = x0, prevV = 0;
    for (int k = 0; ; ++k) {
        for (const auto& [f, v] : corners) {
            const double x = x0 + (k + f) * L;
            if (x > x1 + 1e-9) {
                // Cut at the right edge, part way to this corner.
                const double t = (x1 - prevX) / (x - prevX);
                const Point2Dd p = at(x1, prevV + (v - prevV) * t);
                if (std::hypot(p.x - prev.x, p.y - prev.y) > 1e-9) segs.push_back({FlatSeg::Line, {p}, false});
                return VectorConverter::PathOps::SegsToPathData(segs);
            }
            const Point2Dd p = at(x, v);
            if (first) { segs.push_back({FlatSeg::Move, {p}, false}); first = false; }
            else if (std::hypot(p.x - prev.x, p.y - prev.y) > 1e-9) segs.push_back({FlatSeg::Line, {p}, false});
            prev = p; prevX = x; prevV = v;
        }
    }
}

// The tail of a bubble meets the body half way between the body's centre and
// the tip, as seen along the side it leaves from: a tip straight below
// leaves straight down, one off to the side slants towards it.
inline VectorStorage::PathData BubblePath(const BubbleSpec& b) {
    using Detail::FlatSeg;
    std::vector<FlatSeg> segs;
    const Rect2Dd& r = b.box;
    if (r.width <= 0 || r.height <= 0) return {};
    const double cx = r.x + r.width / 2, cy = r.y + r.height / 2;
    const double rx = r.width / 2, ry = r.height / 2;
    const double dx = b.tip.x - cx, dy = b.tip.y - cy;
    const double nx = dx / rx, ny = dy / ry;
    const double half = std::max(0.0, b.tailWidth / 2);

    if (b.oval) {
        const bool tail = nx * nx + ny * ny > 1.0 + 1e-9 && half > 0;
        if (!tail) {
            auto e = VectorConverter::PathOps::EllipseSegs(Point2Dd(cx, cy), rx, ry);
            return VectorConverter::PathOps::SegsToPathData(e);
        }
        // The ellipse at parametric angle t, and an arc of it as cubics of
        // at most a quarter turn each, clockwise on the page (y down).
        auto at = [&](double t) { return Point2Dd(cx + rx * std::cos(t), cy + ry * std::sin(t)); };
        const double theta = std::atan2(ny, nx);
        const double delta = std::min(kPi / 3, half / ((rx + ry) / 2));
        const double a0 = theta + delta, a1 = theta - delta + 2 * kPi;
        segs.push_back({FlatSeg::Move, {at(a0)}, false});
        const int parts = std::max(1, static_cast<int>(std::ceil((a1 - a0) / (kPi / 2))));
        const double step = (a1 - a0) / parts;
        const double k = 4.0 / 3.0 * std::tan(step / 4);
        for (int i = 0; i < parts; ++i) {
            const double t0 = a0 + i * step, t1 = t0 + step;
            const Point2Dd p0 = at(t0), p1 = at(t1);
            segs.push_back({FlatSeg::Cubic, {Point2Dd(p0.x - k * rx * std::sin(t0), p0.y + k * ry * std::cos(t0)),
                                             Point2Dd(p1.x + k * rx * std::sin(t1), p1.y - k * ry * std::cos(t1)), p1}, false});
        }
        segs.push_back({FlatSeg::Line, {b.tip}, true});
        return VectorConverter::PathOps::SegsToPathData(segs);
    }

    // A rounded rectangle side by side, clockwise from the top; the tail on
    // the side the tip lies beyond.
    const double rad = std::clamp(b.radius, 0.0, std::min(rx, ry));
    const Point2Dd corner[4] = {{r.x, r.y}, {r.x + r.width, r.y}, {r.x + r.width, r.y + r.height}, {r.x, r.y + r.height}};
    int tailSide = -1;
    if (std::fabs(nx) > 1.0 + 1e-9 || std::fabs(ny) > 1.0 + 1e-9) {
        if (std::fabs(ny) >= std::fabs(nx)) tailSide = ny < 0 ? 0 : 2;
        else tailSide = nx > 0 ? 1 : 3;
    }
    const double k = 0.5522847498;   // a circle's quarter as one cubic
    auto sideStart = [&](int i, Point2Dd& dir, double& len) {
        const Point2Dd& a = corner[i];
        const Point2Dd& c = corner[(i + 1) % 4];
        len = std::hypot(c.x - a.x, c.y - a.y);
        dir = Point2Dd((c.x - a.x) / len, (c.y - a.y) / len);
        return Point2Dd(a.x + dir.x * rad, a.y + dir.y * rad);
    };
    Point2Dd dir;
    double len = 0;
    const Point2Dd first = sideStart(0, dir, len);
    Point2Dd last = first;
    auto lineTo = [&](const Point2Dd& p) {
        if (std::hypot(p.x - last.x, p.y - last.y) > 1e-9) segs.push_back({FlatSeg::Line, {p}, false});
        last = p;
    };
    segs.push_back({FlatSeg::Move, {first}, false});
    for (int i = 0; i < 4; ++i) {
        sideStart(i, dir, len);
        const Point2Dd e(corner[(i + 1) % 4].x - dir.x * rad, corner[(i + 1) % 4].y - dir.y * rad);
        const double room = (len - 2 * rad) / 2;
        if (i == tailSide && half > 0 && room > 1e-6) {
            // Where the tail meets this side, as a distance from the side's start.
            const double h = std::min(half, room);
            const Point2Dd target(cx + dx / 2, cy + dy / 2);
            const double along = std::clamp((target.x - corner[i].x) * dir.x + (target.y - corner[i].y) * dir.y, rad + h, len - rad - h);
            const Point2Dd b0(corner[i].x + dir.x * (along - h), corner[i].y + dir.y * (along - h));
            const Point2Dd b1(corner[i].x + dir.x * (along + h), corner[i].y + dir.y * (along + h));
            lineTo(b0);
            lineTo(b.tip);
            lineTo(b1);
        }
        // The last side's end is the start again when the corners are sharp:
        // the close draws it.
        if (!(i == 3 && rad <= 0)) lineTo(e);
        if (rad > 0) {
            Point2Dd nextDir;
            double nextLen = 0;
            const Point2Dd n = sideStart((i + 1) % 4, nextDir, nextLen);
            segs.push_back({FlatSeg::Cubic, {Point2Dd(e.x + dir.x * rad * k, e.y + dir.y * rad * k),
                                             Point2Dd(n.x - nextDir.x * rad * k, n.y - nextDir.y * rad * k), n}, false});
            last = n;
        }
    }
    segs.back().closeAfter = true;
    return VectorConverter::PathOps::SegsToPathData(segs);
}

// ===== WHAT A PATH WAS MADE FROM =====

// A signature of a path's geometry: its commands and their numbers.
inline uint64_t PathSignature(const VectorStorage::PathData& path) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](uint32_t v) { for (int i = 0; i < 4; ++i) { h ^= (v >> (8 * i)) & 0xFF; h *= 1099511628211ull; } };
    for (const auto& c : path.commands) {
        mix(static_cast<uint32_t>(c.Type) | (c.Relative ? 0x100u : 0u));
        for (float f : c.Parameters) { uint32_t bits; std::memcpy(&bits, &f, sizeof bits); mix(bits); }
    }
    mix(path.Closed ? 1u : 0u);
    return h;
}

using ShapeSpec = std::variant<SpiralSpec, WaveSpec, BubbleSpec>;

namespace Detail {
    inline std::map<uint64_t, ShapeSpec>& Remembered() {
        static std::map<uint64_t, ShapeSpec> specs;
        return specs;
    }
}

// Notes that `path` was made from `spec`.
inline void Remember(const VectorStorage::PathData& path, const ShapeSpec& spec) {
    auto& specs = Detail::Remembered();
    if (specs.size() > 20000) specs.clear();   // a bound, never reached in practice
    specs[PathSignature(path)] = spec;
}

inline std::optional<SpiralSpec> SpiralOf(const VectorStorage::PathData& path) {
    auto& specs = Detail::Remembered();
    auto it = specs.find(PathSignature(path));
    if (it == specs.end()) return std::nullopt;
    if (auto* s = std::get_if<SpiralSpec>(&it->second)) return *s;
    return std::nullopt;
}

inline std::optional<WaveSpec> WaveOf(const VectorStorage::PathData& path) {
    auto& specs = Detail::Remembered();
    auto it = specs.find(PathSignature(path));
    if (it == specs.end()) return std::nullopt;
    if (auto* w = std::get_if<WaveSpec>(&it->second)) return *w;
    return std::nullopt;
}

inline std::optional<BubbleSpec> BubbleOf(const VectorStorage::PathData& path) {
    auto& specs = Detail::Remembered();
    auto it = specs.find(PathSignature(path));
    if (it == specs.end()) return std::nullopt;
    if (auto* b = std::get_if<BubbleSpec>(&it->second)) return *b;
    return std::nullopt;
}

} // namespace ArtShapes
} // namespace UltraCanvas
