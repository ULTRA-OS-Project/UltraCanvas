// Apps/ArtCreator/ArtCreatorShapes.h
// The preset shapes ArtCreator draws from a few numbers: a spiral (from its
// centre out to its outer end, so many turns, evenly spaced or widening), a
// waveform (sine, triangle, square or sawtooth filling a rectangle, so long
// a wave, its height optionally oscillating between full and a minimum) and
// a speech bubble (a rounded rectangle, an oval or a cloud with a tail out
// to a point, in one outline).
//
// Each is an ordinary path - straight lines and cubic Béziers - so every file
// format keeps it and every tool edits it. To keep its numbers editable the
// numbers are remembered against the path they made (Remember / SpiralOf /
// WaveOf): a path that is still exactly what they made - moved, scaled or
// turned, which changes only the element's transform, copied, or brought
// back by an undo - is that spiral or wave again; a path edited node by node
// is not. The memory lasts while ArtCreator runs. Header-only, so the test
// reaches it without the window.
// Version: 1.4.0 - a bubble's tail Swept (curved along one edge, to a sharp point) or Flush
//                  (one edge running on from the body's side or outline: BubbleTailLayout::corner)
// Version: 1.3.0 - a bubble's body Rounded, Oval or a Cloud of puffs (BubbleBody, CloudPuffs);
//                  a thought bubble's number of dots (BubbleSpec::dots)
// Version: 1.2.0 - a bubble's tail straight, curved (BubbleSpec::bend) or a thought bubble's dots;
//                  BubbleTailOf, BubbleBendHandle, DefaultBubbleBend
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

// A speech bubble: a body filling the box and a tail from its edge out to
// the tip, one closed outline; or a thought bubble's row of dots, circles
// in the same path. A tip inside the body draws no tail.
//
// The body: a rounded rectangle, an oval, or a cloud - puffs (circle arcs)
// round an oval, meeting in small inward points.
enum class BubbleBody { Rounded = 0, Oval, Cloud };
constexpr int BubbleBodyCount = 3;
// The tail: straight, curved (bent by a handle at its middle), a
// thought bubble's row of shrinking dots (along the same bend), swept (the
// edge on the outside of the bend curved, the other nearly straight, to a
// sharp point), or flush (one edge running straight on from the body: a
// rounded body's side, out of a sharp corner, or a line touching the oval).
// A cloud's flush tail is straight. Numbered as saved: new kinds go last.
enum class BubbleTail { Straight = 0, Curved, Dots, Swept, Flush };
constexpr int BubbleTailCount = 5;
constexpr int MostBubbleDots = 12;

struct BubbleSpec {
    Rect2Dd box;                 // the body
    BubbleBody body = BubbleBody::Rounded;
    double radius = 12;          // the rounded rectangle's corners; a cloud's puffs (about a third as wide)
    Point2Dd tip;                // where the tail points
    double tailWidth = 24;       // where the tail meets the body (the largest dot's width)
    BubbleTail tail = BubbleTail::Straight;
    // How far the middle of a curved tail (or of the row of dots) lies off
    // the straight line from its base to the tip.
    Point2Dd bend{0, 0};
    int dots = 3;                // a thought bubble's dots, 1 to MostBubbleDots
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

// Where a bubble's tail leaves the body. A straight or curved tail meets
// the body half way between the body's centre and the tip, as seen along
// the side it leaves from: a tip straight below leaves straight down, one
// off to the side slants towards it. A row of dots starts where the line
// from the centre to the tip leaves the body.
struct BubbleTailLayout {
    bool any = false;            // false: the tip lies inside the body
    Point2Dd base;               // the middle of the tail's base, or where the dots start
    Point2Dd b0, b1;             // a tail's base, in the outline's direction (clockwise)
    int side = -1;               // a rounded body: the side it leaves (0 top, clockwise)
    int corner = -1;             // a rounded body's flush tail: the sharp corner (0 top left, clockwise)
    bool widthBefore = false;    // ... its base on the side running into that corner (else out of it)
    double a0 = 0, a1 = 0;       // an oval: the arc drawn, parametric angles
    int puff = -1;               // a cloud: the tail leaves where this puff starts,
    double cut = 0, cutBefore = 0;   // ... angles cut from its start and from the end of the one before
};

// One puff of a cloud: a circle arc, `sweep` radians from `from` (page y
// down), clockwise round the cloud.
struct BubblePuff {
    Point2Dd centre;
    double radius = 0, from = 0, sweep = 0;
    Point2Dd At(double a) const { return Point2Dd(centre.x + radius * std::cos(a), centre.y + radius * std::sin(a)); }
    Point2Dd Start() const { return At(from); }
    Point2Dd End() const { return At(from + sweep); }
};

// A cloud's puffs: their ends evenly spaced round an inner oval, each puff
// a 160° arc (bulging out a little under half its width), about three
// times the radius wide but no wider than half the box's height (or
// width); 5 to 40 of them, the first starting at the top.
// The inner oval is sized so the puffs just reach the box.
inline std::vector<BubblePuff> CloudPuffs(const BubbleSpec& b) {
    const Rect2Dd& r = b.box;
    if (r.width <= 0 || r.height <= 0) return {};
    const double rx = r.width / 2, ry = r.height / 2, cx = r.x + rx, cy = r.y + ry;
    const double around = kPi * (3 * (rx + ry) - std::sqrt((3 * rx + ry) * (rx + 3 * ry)));
    const double width = std::clamp(3 * b.radius, around / 40, 0.5 * std::min(r.width, r.height));
    const int n = std::clamp(static_cast<int>(std::lround(around / width)), 5, 40);
    const double half = 80.0 * kPi / 180;

    auto build = [&](double ix, double iy, double ox, double oy) {
        // Evenly along the inner oval: its length sampled finely.
        constexpr int kSamples = 720;
        std::vector<double> length(kSamples + 1, 0.0);
        auto at = [&](double t) { return Point2Dd(ox + ix * std::cos(t), oy + iy * std::sin(t)); };
        auto angle = [&](int i) { return -kPi / 2 + 2 * kPi * i / kSamples; };
        for (int i = 1; i <= kSamples; ++i) {
            const Point2Dd p = at(angle(i - 1)), q = at(angle(i));
            length[i] = length[i - 1] + std::hypot(q.x - p.x, q.y - p.y);
        }
        std::vector<Point2Dd> ends;
        for (int k = 0, i = 0; k < n; ++k) {
            const double want = length[kSamples] * k / n;
            while (i < kSamples - 1 && length[i + 1] < want) ++i;
            const double part = length[i + 1] > length[i] ? (want - length[i]) / (length[i + 1] - length[i]) : 0;
            ends.push_back(at(angle(i) + part * (angle(i + 1) - angle(i))));
        }
        std::vector<BubblePuff> puffs;
        for (int k = 0; k < n; ++k) {
            const Point2Dd& p = ends[k];
            const Point2Dd& q = ends[(k + 1) % n];
            const double chord = std::hypot(q.x - p.x, q.y - p.y);
            if (chord < 1e-12) continue;
            // Clockwise on the page, the outside is to the left of the way along.
            const Point2Dd out((q.y - p.y) / chord, -(q.x - p.x) / chord);
            BubblePuff puff;
            puff.radius = chord / 2 / std::sin(half);
            const double back = puff.radius * std::cos(half);
            puff.centre = Point2Dd((p.x + q.x) / 2 - out.x * back, (p.y + q.y) / 2 - out.y * back);
            puff.from = std::atan2(p.y - puff.centre.y, p.x - puff.centre.x);
            double sweep = std::atan2(q.y - puff.centre.y, q.x - puff.centre.x) - puff.from;
            while (sweep > kPi) sweep -= 2 * kPi;
            while (sweep <= -kPi) sweep += 2 * kPi;
            puff.sweep = sweep;
            puffs.push_back(puff);
        }
        return puffs;
    };
    // The box the puffs fill.
    auto reach = [&](const std::vector<BubblePuff>& puffs, Rect2Dd& box) {
        double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
        for (const BubblePuff& c : puffs) {
            auto take = [&](double a) {
                const Point2Dd p = c.At(a);
                x0 = std::min(x0, p.x);
                x1 = std::max(x1, p.x);
                y0 = std::min(y0, p.y);
                y1 = std::max(y1, p.y);
            };
            take(c.from);
            take(c.from + c.sweep);
            for (int q = -4; q <= 4; ++q) {   // the circle's own extremes inside the arc
                const double a = q * kPi / 2, d = std::remainder(a - c.from, 2 * kPi);
                if (c.sweep > 0 ? (d > 0 && d < c.sweep) : (d < 0 && d > c.sweep)) take(a);
            }
        }
        box = Rect2Dd(x0, y0, x1 - x0, y1 - y0);
    };
    const double bulge = 0.5 / std::sin(half) * (1 - std::cos(half));   // of a puff's width
    const double inset = std::min(bulge * around / n, 0.45 * std::min(rx, ry));
    // Grown and moved until the puffs fill the box (it is not quite even:
    // a point between two puffs at the top, maybe a puff at the bottom).
    double ix = rx - inset, iy = ry - inset, ox = cx, oy = cy;
    auto puffs = build(ix, iy, ox, oy);
    for (int pass = 0; pass < 6; ++pass) {
        Rect2Dd got;
        reach(puffs, got);
        const double gx = r.width - got.width, gy = r.height - got.height;
        const double mx = cx - (got.x + got.width / 2), my = cy - (got.y + got.height / 2);
        if (std::fabs(gx) + std::fabs(mx) < 1e-4 * r.width && std::fabs(gy) + std::fabs(my) < 1e-4 * r.height) break;
        ix = std::max(0.05 * rx, ix + gx / 2);
        iy = std::max(0.05 * ry, iy + gy / 2);
        ox += mx;
        oy += my;
        puffs = build(ix, iy, ox, oy);
    }
    return puffs;
}

// Where a line from the cloud's centre out towards `to` leaves the puffs.
inline std::optional<Point2Dd> CloudEdge(const std::vector<BubblePuff>& puffs, const Point2Dd& from, const Point2Dd& to) {
    const double len = std::hypot(to.x - from.x, to.y - from.y);
    if (len < 1e-12) return std::nullopt;
    const Point2Dd u((to.x - from.x) / len, (to.y - from.y) / len);
    double best = -1;
    for (const BubblePuff& c : puffs) {
        const Point2Dd d(from.x - c.centre.x, from.y - c.centre.y);
        const double half = u.x * d.x + u.y * d.y, rest = d.x * d.x + d.y * d.y - c.radius * c.radius;
        const double disc = half * half - rest;
        if (disc < 0) continue;
        for (const double s : {-half + std::sqrt(disc), -half - std::sqrt(disc)}) {
            if (s <= best) continue;
            const double a = std::atan2(from.y + u.y * s - c.centre.y, from.x + u.x * s - c.centre.x);
            const double along = std::remainder(a - c.from, 2 * kPi);
            if (c.sweep > 0 ? (along >= -1e-9 && along <= c.sweep + 1e-9) : (along <= 1e-9 && along >= c.sweep - 1e-9)) best = s;
        }
    }
    if (best < 0) return std::nullopt;
    return Point2Dd(from.x + u.x * best, from.y + u.y * best);
}

namespace Detail {
    inline Point2Dd OvalAt(const Rect2Dd& r, double t) {
        return Point2Dd(r.x + r.width / 2 * (1 + std::cos(t)), r.y + r.height / 2 * (1 + std::sin(t)));
    }
    inline double BubbleRadius(const BubbleSpec& b) {
        return std::clamp(b.radius, 0.0, std::min(b.box.width, b.box.height) / 2);
    }
}

inline BubbleTailLayout BubbleTailOf(const BubbleSpec& b) {
    BubbleTailLayout t;
    const Rect2Dd& r = b.box;
    if (r.width <= 0 || r.height <= 0) return t;
    const double cx = r.x + r.width / 2, cy = r.y + r.height / 2;
    const double rx = r.width / 2, ry = r.height / 2;
    const double dx = b.tip.x - cx, dy = b.tip.y - cy;
    const double nx = dx / rx, ny = dy / ry;
    const double half = std::max(0.0, b.tailWidth / 2);
    if (b.body == BubbleBody::Cloud) {
        if (nx * nx + ny * ny <= 1.0 + 1e-9) return t;
        t.any = true;
        const auto puffs = CloudPuffs(b);
        if (b.tail == BubbleTail::Dots) {
            const auto edge = CloudEdge(puffs, Point2Dd(cx, cy), b.tip);
            t.base = edge ? *edge : Detail::OvalAt(r, std::atan2(ny, nx));
            return t;
        }
        // From the inward point between two puffs nearest the half-way point.
        if (puffs.empty() || half <= 0) return BubbleTailLayout{};
        const Point2Dd target(cx + dx / 2, cy + dy / 2);
        double best = 1e300;
        for (size_t k = 0; k < puffs.size(); ++k) {
            const Point2Dd p = puffs[k].Start();
            const double d = std::hypot(p.x - target.x, p.y - target.y);
            if (d < best) { best = d; t.puff = static_cast<int>(k); }
        }
        const BubblePuff& after = puffs[t.puff];
        const BubblePuff& before = puffs[(t.puff + puffs.size() - 1) % puffs.size()];
        // As far along each puff as half the tail's width, at most most of it.
        const double h = std::min(half, 0.45 * std::min(std::hypot(after.End().x - after.Start().x, after.End().y - after.Start().y),
                                                        std::hypot(before.End().x - before.Start().x, before.End().y - before.Start().y)));
        t.cut = 2 * std::asin(std::min(1.0, h / (2 * after.radius)));
        t.cutBefore = 2 * std::asin(std::min(1.0, h / (2 * before.radius)));
        t.b0 = before.At(before.from + before.sweep - std::copysign(t.cutBefore, before.sweep));
        t.b1 = after.At(after.from + std::copysign(t.cut, after.sweep));
        t.base = Point2Dd((t.b0.x + t.b1.x) / 2, (t.b0.y + t.b1.y) / 2);
        return t;
    }
    if (b.body == BubbleBody::Oval) {
        if (nx * nx + ny * ny <= 1.0 + 1e-9) return t;
        const double theta = std::atan2(ny, nx);
        t.any = true;
        if (b.tail == BubbleTail::Dots) { t.base = Detail::OvalAt(r, theta); return t; }
        if (half <= 0) return BubbleTailLayout{};
        const double delta = std::min(kPi / 3, half / ((rx + ry) / 2));
        t.a0 = theta + delta;
        t.a1 = theta - delta + 2 * kPi;
        if (b.tail == BubbleTail::Flush) {
            // One edge on the line from the tip touching the oval (on the
            // side further out across the way the tip lies: a tip below
            // touches on its left or right), the other the tail's width
            // round towards the tip, short of the other touching line.
            const double open = std::acos(1.0 / std::sqrt(nx * nx + ny * ny));
            const bool across = std::fabs(ny) >= std::fabs(nx);
            const double lean = across ? (nx < 0 ? -1.0 : 1.0) : (ny < 0 ? -1.0 : 1.0);
            const double ta = theta - open, tb = theta + open;
            auto outward = [&](double a) { return lean * (across ? std::cos(a) : std::sin(a)); };
            const double touch = outward(ta) >= outward(tb) ? ta : tb;
            // The tail's width along the oval, measured at the base's middle.
            const double way = theta >= touch ? 1.0 : -1.0;
            auto speed = [&](double a) { return std::max(1e-9, std::hypot(rx * std::sin(a), ry * std::cos(a))); };
            const double first = 2 * half / speed(touch);
            const double span = 2 * half / speed(touch + way * first / 2);
            const double other = touch + way * std::min({span, 2 * kPi / 3, 1.9 * open});
            t.a0 = std::max(touch, other);
            t.a1 = std::min(touch, other) + 2 * kPi;
        }
        t.b0 = Detail::OvalAt(r, t.a1);
        t.b1 = Detail::OvalAt(r, t.a0);
        t.base = Point2Dd((t.b0.x + t.b1.x) / 2, (t.b0.y + t.b1.y) / 2);
        return t;
    }
    if (std::fabs(nx) <= 1.0 + 1e-9 && std::fabs(ny) <= 1.0 + 1e-9) return t;
    t.any = true;
    if (b.tail == BubbleTail::Dots) {
        const double k = 1.0 / std::max(std::fabs(nx), std::fabs(ny));
        t.base = Point2Dd(cx + dx * k, cy + dy * k);
        return t;
    }
    t.side = std::fabs(ny) >= std::fabs(nx) ? (ny < 0 ? 0 : 2) : (nx > 0 ? 1 : 3);
    const double rad = Detail::BubbleRadius(b);
    const Point2Dd corner[4] = {{r.x, r.y}, {r.x + r.width, r.y}, {r.x + r.width, r.y + r.height}, {r.x, r.y + r.height}};
    if (b.tail == BubbleTail::Flush) {
        // Out of the corner the tip lies beyond, its base along the side
        // the tip lies furthest past (a tip below: the bottom), the other
        // edge running on from the side across it (a tip straight below
        // the left side: that side, straight down to the tip).
        if (half <= 0) return BubbleTailLayout{};
        t.corner = nx < 0 ? (ny < 0 ? 0 : 3) : (ny < 0 ? 1 : 2);
        // Sides run clockwise, side i ending in corner i + 1: the side the
        // base lies on runs into the corner or out of it.
        t.widthBefore = (t.side + 1) % 4 == t.corner;
        const Point2Dd& k = corner[t.corner];
        const Point2Dd& away = t.widthBefore ? corner[t.side] : corner[(t.side + 1) % 4];
        const double len = std::hypot(away.x - k.x, away.y - k.y);
        const double w = std::min(2 * half, len - rad);
        if (w <= 1e-6) return BubbleTailLayout{};
        const Point2Dd on(k.x + (away.x - k.x) / len * w, k.y + (away.y - k.y) / len * w);
        t.b0 = t.widthBefore ? on : k;
        t.b1 = t.widthBefore ? k : on;
        t.base = Point2Dd((t.b0.x + t.b1.x) / 2, (t.b0.y + t.b1.y) / 2);
        return t;
    }
    const Point2Dd& a = corner[t.side];
    const Point2Dd& c = corner[(t.side + 1) % 4];
    const double len = std::hypot(c.x - a.x, c.y - a.y);
    const Point2Dd dir((c.x - a.x) / len, (c.y - a.y) / len);
    const double room = (len - 2 * rad) / 2;
    if (half <= 0 || room <= 1e-6) return BubbleTailLayout{};
    const double h = std::min(half, room);
    const Point2Dd target(cx + dx / 2, cy + dy / 2);
    const double along = std::clamp((target.x - a.x) * dir.x + (target.y - a.y) * dir.y, rad + h, len - rad - h);
    t.b0 = Point2Dd(a.x + dir.x * (along - h), a.y + dir.y * (along - h));
    t.b1 = Point2Dd(a.x + dir.x * (along + h), a.y + dir.y * (along + h));
    t.base = Point2Dd(a.x + dir.x * along, a.y + dir.y * along);
    return t;
}

// The handle that bends a tail: the middle of the tail (or of the row of
// dots), on its curve.
inline Point2Dd BubbleBendHandle(const BubbleSpec& b, const BubbleTailLayout& t) {
    return Point2Dd((t.base.x + b.tip.x) / 2 + b.bend.x, (t.base.y + b.tip.y) / 2 + b.bend.y);
}

// A first bend for a tail that had none: a fifth of the way from the
// body's centre to the tip off the straight line, bowing clockwise; a swept
// tail's a twenty-fifth, anticlockwise, so one pointing down sweeps out
// under the body.
inline Point2Dd DefaultBubbleBend(const BubbleSpec& b) {
    const double dx = b.tip.x - (b.box.x + b.box.width / 2), dy = b.tip.y - (b.box.y + b.box.height / 2);
    const double turn = b.tail == BubbleTail::Swept ? -0.04 : 0.2;
    return Point2Dd(-dy * turn, dx * turn);
}

// Whether a tail bends: a hollow grip at its middle.
inline bool BubbleTailBends(BubbleTail tail) {
    return tail == BubbleTail::Curved || tail == BubbleTail::Dots || tail == BubbleTail::Swept;
}

namespace Detail {
    // The quadratic curve through `from` and `to` whose middle is `mid`, as
    // a cubic; its control point.
    inline Point2Dd QuadControl(const Point2Dd& from, const Point2Dd& to, const Point2Dd& mid) {
        return Point2Dd(2 * mid.x - (from.x + to.x) / 2, 2 * mid.y - (from.y + to.y) / 2);
    }
    inline void QuadTo(std::vector<FlatSeg>& segs, const Point2Dd& from, const Point2Dd& q, const Point2Dd& to) {
        segs.push_back({FlatSeg::Cubic, {Point2Dd(from.x + 2.0 / 3 * (q.x - from.x), from.y + 2.0 / 3 * (q.y - from.y)),
                                         Point2Dd(to.x + 2.0 / 3 * (q.x - to.x), to.y + 2.0 / 3 * (q.y - to.y)), to}, false});
    }
    // A tail from b0 out to the tip and back to b1: two lines, or two
    // curves bent alike, half as wide at the middle as at the base; or,
    // swept, the edge on the outside of the bend bent by it and the other
    // two fifths as much, meeting at a sharp point.
    inline void Tail(std::vector<FlatSeg>& segs, const BubbleSpec& b, const BubbleTailLayout& t) {
        if (b.tail == BubbleTail::Swept && std::hypot(b.bend.x, b.bend.y) >= 1e-9) {
            const Point2Dd along(b.tip.x - t.base.x, b.tip.y - t.base.y);
            const double first = along.x * (t.b0.y - t.base.y) - along.y * (t.b0.x - t.base.x);
            const double bow = along.x * b.bend.y - along.y * b.bend.x;
            const bool outsideFirst = first * bow > 0;
            // The quadratic from `from` to the tip whose middle lies `f`
            // bends off its straight line.
            auto control = [&](const Point2Dd& from, double f) {
                return Point2Dd((from.x + b.tip.x) / 2 + 2 * f * b.bend.x, (from.y + b.tip.y) / 2 + 2 * f * b.bend.y);
            };
            QuadTo(segs, t.b0, control(t.b0, outsideFirst ? 1.0 : 0.4), b.tip);
            QuadTo(segs, b.tip, control(t.b1, outsideFirst ? 0.4 : 1.0), t.b1);
            return;
        }
        if (b.tail != BubbleTail::Curved || std::hypot(b.bend.x, b.bend.y) < 1e-9) {
            segs.push_back({FlatSeg::Line, {b.tip}, false});
            segs.push_back({FlatSeg::Line, {t.b1}, false});
            return;
        }
        const Point2Dd q = QuadControl(t.base, b.tip, BubbleBendHandle(b, t));
        const Point2Dd q0(q.x + (t.b0.x - t.base.x) / 2, q.y + (t.b0.y - t.base.y) / 2);
        const Point2Dd q1(q.x + (t.b1.x - t.base.x) / 2, q.y + (t.b1.y - t.base.y) / 2);
        QuadTo(segs, t.b0, q0, b.tip);
        QuadTo(segs, b.tip, q1, t.b1);
    }
    // A thought bubble's dots: shrinking from the body out to the tip, the
    // last one on it, along the bend; spaced by their sizes, and all
    // smaller when the row is too short for them.
    inline void Dots(std::vector<FlatSeg>& segs, const BubbleSpec& b, const BubbleTailLayout& t) {
        const int n = std::clamp(b.dots, 1, MostBubbleDots);
        const double big = std::max(0.5, b.tailWidth / 2);
        const Point2Dd q = QuadControl(t.base, b.tip, BubbleBendHandle(b, t));
        auto along = [&](double f) {
            const double u = 1 - f;
            return Point2Dd(u * u * t.base.x + 2 * u * f * q.x + f * f * b.tip.x,
                            u * u * t.base.y + 2 * u * f * q.y + f * f * b.tip.y);
        };
        std::vector<double> size(n), at(n);
        for (int i = 0; i < n; ++i) size[i] = big * (n == 1 ? 1.0 : 1.0 - 0.6 * i / (n - 1));
        at[0] = 1.6 * size[0];                    // a gap from the body
        for (int i = 1; i < n; ++i) at[i] = at[i - 1] + size[i - 1] + 1.5 * size[i];
        const double length = std::hypot(b.tip.x - t.base.x, b.tip.y - t.base.y);
        const double scale = std::min(1.0, length / at[n - 1]);
        for (int i = 0; i < n; ++i) {
            const double rr = std::max(0.25, size[i] * scale);
            for (const auto& seg : VectorConverter::PathOps::EllipseSegs(along(at[i] / at[n - 1]), rr, rr)) segs.push_back(seg);
        }
    }
    // A circle arc as cubics of at most a quarter turn each.
    inline void ArcTo(std::vector<FlatSeg>& segs, const BubblePuff& c, double from, double sweep) {
        const int parts = std::max(1, static_cast<int>(std::ceil(std::fabs(sweep) / (kPi / 2) - 1e-9)));
        const double step = sweep / parts, k = 4.0 / 3.0 * std::tan(step / 4);
        for (int i = 0; i < parts; ++i) {
            const double a0 = from + i * step, a1 = a0 + step;
            const Point2Dd p0 = c.At(a0), p1 = c.At(a1);
            segs.push_back({FlatSeg::Cubic, {Point2Dd(p0.x - k * c.radius * std::sin(a0), p0.y + k * c.radius * std::cos(a0)),
                                             Point2Dd(p1.x + k * c.radius * std::sin(a1), p1.y - k * c.radius * std::cos(a1)), p1}, false});
        }
    }
}

inline VectorStorage::PathData BubblePath(const BubbleSpec& b) {
    using Detail::FlatSeg;
    std::vector<FlatSeg> segs;
    const Rect2Dd& r = b.box;
    if (r.width <= 0 || r.height <= 0) return {};
    const double cx = r.x + r.width / 2, cy = r.y + r.height / 2;
    const double rx = r.width / 2, ry = r.height / 2;
    const BubbleTailLayout tail = BubbleTailOf(b);
    const bool joined = tail.any && b.tail != BubbleTail::Dots;

    if (b.body == BubbleBody::Cloud) {
        const auto puffs = CloudPuffs(b);
        const int n = static_cast<int>(puffs.size());
        if (n == 0) return {};
        // From the puff the tail leaves at (or the first) round to the one
        // before it, then the tail.
        const int first = joined ? tail.puff : 0;
        for (int i = 0; i < n; ++i) {
            const BubblePuff& c = puffs[(first + i) % n];
            double from = c.from, sweep = c.sweep;
            if (joined && i == 0) { from += std::copysign(tail.cut, sweep); sweep -= std::copysign(tail.cut, sweep); }
            if (joined && i == n - 1) sweep -= std::copysign(tail.cutBefore, sweep);
            if (i == 0) segs.push_back({FlatSeg::Move, {c.At(from)}, false});
            Detail::ArcTo(segs, c, from, sweep);
        }
        if (joined) Detail::Tail(segs, b, tail);
        segs.back().closeAfter = true;
    } else if (b.body == BubbleBody::Oval) {
        if (!joined) {
            segs = VectorConverter::PathOps::EllipseSegs(Point2Dd(cx, cy), rx, ry);
        } else {
            // The ellipse's arc as cubics of at most a quarter turn each,
            // clockwise on the page (y down), then the tail.
            const double a0 = tail.a0, a1 = tail.a1;
            segs.push_back({FlatSeg::Move, {Detail::OvalAt(r, a0)}, false});
            const int parts = std::max(1, static_cast<int>(std::ceil((a1 - a0) / (kPi / 2))));
            const double step = (a1 - a0) / parts;
            const double k = 4.0 / 3.0 * std::tan(step / 4);
            for (int i = 0; i < parts; ++i) {
                const double t0 = a0 + i * step, t1 = t0 + step;
                const Point2Dd p0 = Detail::OvalAt(r, t0), p1 = Detail::OvalAt(r, t1);
                segs.push_back({FlatSeg::Cubic, {Point2Dd(p0.x - k * rx * std::sin(t0), p0.y + k * ry * std::cos(t0)),
                                                 Point2Dd(p1.x + k * rx * std::sin(t1), p1.y - k * ry * std::cos(t1)), p1}, false});
            }
            Detail::Tail(segs, b, tail);
            segs.back().closeAfter = true;
        }
    } else if (joined && b.tail == BubbleTail::Flush) {
        // The corners clockwise from the top left, the one the tail leaves
        // sharp, with the tail's base and tip beside it (the corner left out
        // when the tip lies straight on along its side); every other corner
        // rounded.
        const double rad = Detail::BubbleRadius(b);
        const Point2Dd corner[4] = {{r.x, r.y}, {r.x + r.width, r.y}, {r.x + r.width, r.y + r.height}, {r.x, r.y + r.height}};
        struct Vertex { Point2Dd at; double round; };
        std::vector<Vertex> v;
        auto inLine = [](const Point2Dd& p, const Point2Dd& q, const Point2Dd& s) {
            const double cross = (q.x - p.x) * (s.y - p.y) - (q.y - p.y) * (s.x - p.x);
            return std::fabs(cross) <= 1e-9 * std::max(1.0, std::hypot(q.x - p.x, q.y - p.y) * std::hypot(s.x - p.x, s.y - p.y));
        };
        for (int i = 0; i < 4; ++i) {
            if (i != tail.corner) { v.push_back({corner[i], rad}); continue; }
            const Point2Dd& before = corner[(i + 3) % 4];
            const Point2Dd& after = corner[(i + 1) % 4];
            if (tail.widthBefore) {
                v.push_back({tail.b0, 0});
                v.push_back({b.tip, 0});
                if (!inLine(b.tip, corner[i], after)) v.push_back({corner[i], 0});
            } else {
                if (!inLine(b.tip, corner[i], before)) v.push_back({corner[i], 0});
                v.push_back({b.tip, 0});
                v.push_back({tail.b1, 0});
            }
        }
        const int n = static_cast<int>(v.size());
        const double k = 0.5522847498;   // a circle's quarter as one cubic
        auto toward = [](const Point2Dd& from, const Point2Dd& to, double d) {
            const double len = std::hypot(to.x - from.x, to.y - from.y);
            return len <= 1e-12 ? from : Point2Dd(from.x + (to.x - from.x) / len * d, from.y + (to.y - from.y) / len * d);
        };
        auto inOf = [&](int i) { return toward(v[i].at, v[(i + n - 1) % n].at, v[i].round); };
        auto outOf = [&](int i) { return toward(v[i].at, v[(i + 1) % n].at, v[i].round); };
        Point2Dd last = outOf(0);
        segs.push_back({FlatSeg::Move, {last}, false});
        for (int j = 1; j <= n; ++j) {
            const int i = j % n;
            if (j == n && v[i].round <= 0) break;   // back at a sharp start: the close draws it
            const Point2Dd in = inOf(i), out = outOf(i);
            if (std::hypot(in.x - last.x, in.y - last.y) > 1e-9) segs.push_back({FlatSeg::Line, {in}, false});
            last = in;
            if (v[i].round > 0) {
                segs.push_back({FlatSeg::Cubic, {Point2Dd(in.x + (v[i].at.x - in.x) * k, in.y + (v[i].at.y - in.y) * k),
                                                 Point2Dd(out.x + (v[i].at.x - out.x) * k, out.y + (v[i].at.y - out.y) * k), out}, false});
                last = out;
            }
        }
        segs.back().closeAfter = true;
    } else {
        // A rounded rectangle side by side, clockwise from the top; the tail
        // on the side the tip lies beyond.
        const double rad = Detail::BubbleRadius(b);
        const Point2Dd corner[4] = {{r.x, r.y}, {r.x + r.width, r.y}, {r.x + r.width, r.y + r.height}, {r.x, r.y + r.height}};
        const double k = 0.5522847498;   // a circle's quarter as one cubic
        auto sideStart = [&](int i, Point2Dd& dir) {
            const Point2Dd& a = corner[i];
            const Point2Dd& c = corner[(i + 1) % 4];
            const double len = std::hypot(c.x - a.x, c.y - a.y);
            dir = Point2Dd((c.x - a.x) / len, (c.y - a.y) / len);
            return Point2Dd(a.x + dir.x * rad, a.y + dir.y * rad);
        };
        Point2Dd dir;
        const Point2Dd first = sideStart(0, dir);
        Point2Dd last = first;
        auto lineTo = [&](const Point2Dd& p) {
            if (std::hypot(p.x - last.x, p.y - last.y) > 1e-9) segs.push_back({FlatSeg::Line, {p}, false});
            last = p;
        };
        segs.push_back({FlatSeg::Move, {first}, false});
        for (int i = 0; i < 4; ++i) {
            sideStart(i, dir);
            const Point2Dd e(corner[(i + 1) % 4].x - dir.x * rad, corner[(i + 1) % 4].y - dir.y * rad);
            if (joined && i == tail.side) {
                lineTo(tail.b0);
                Detail::Tail(segs, b, tail);
                last = tail.b1;
            }
            // The last side's end is the start again when the corners are
            // sharp: the close draws it.
            if (!(i == 3 && rad <= 0)) lineTo(e);
            if (rad > 0) {
                Point2Dd nextDir;
                const Point2Dd n = sideStart((i + 1) % 4, nextDir);
                segs.push_back({FlatSeg::Cubic, {Point2Dd(e.x + dir.x * rad * k, e.y + dir.y * rad * k),
                                                 Point2Dd(n.x - nextDir.x * rad * k, n.y - nextDir.y * rad * k), n}, false});
                last = n;
            }
        }
        segs.back().closeAfter = true;
    }
    if (tail.any && b.tail == BubbleTail::Dots) Detail::Dots(segs, b, tail);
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
