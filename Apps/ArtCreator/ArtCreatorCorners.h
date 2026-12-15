// Apps/ArtCreator/ArtCreatorCorners.h
// Rounded corners for ArtCreator's rectangles, polygons and stars.
//
// A rectangle keeps its corner radius itself (VectorRect::RadiusX / RadiusY).
// A polygon or a star with rounded corners is a closed path: its straight
// sides joined by circular fillets, each a cubic Bézier whose two handles
// point at the sharp corner it cuts off. The corners and the radius are read
// back from that geometry alone - the tangent lines of each fillet meet at
// its corner - so a rounded shape stays editable after it was saved (XAR,
// SVG, ... keep cubic paths) and opened again, and a plain polygon read from
// any file can be rounded too. Header-only, so the test reaches it without
// the window.
// Version: 1.0.0 - RoundedPolygonPath, ReadPolygonPath, CornerShapeOf, MaxCornerRadius, CornerTangents
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework
#pragma once

#include "DataFormats/UltraCanvasVectorStorage.h"
#include "DataFormats/UltraCanvasVectorPathOps.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace UltraCanvas {
namespace ArtCorners {

// A shape whose corners can be rounded: its sharp corners in the element's
// own space, in drawing order, and the radius of their rounding (0: sharp).
struct CornerShape {
    std::vector<Point2Dd> corners;
    double radius = 0;
};

constexpr double kPi = 3.14159265358979323846;

namespace Detail {
    inline double Len(double x, double y) { return std::hypot(x, y); }
    inline double Dist(const Point2Dd& a, const Point2Dd& b) { return std::hypot(a.x - b.x, a.y - b.y); }

    // The angle between the two sides meeting at a corner, 0..pi (pi: the
    // sides run straight on, there is no corner).
    inline double CornerAngle(const Point2Dd& prev, const Point2Dd& c, const Point2Dd& next) {
        const double ux = prev.x - c.x, uy = prev.y - c.y, vx = next.x - c.x, vy = next.y - c.y;
        const double lu = Len(ux, uy), lv = Len(vx, vy);
        if (lu < 1e-12 || lv < 1e-12) return kPi;
        const double cosA = std::clamp((ux * vx + uy * vy) / (lu * lv), -1.0, 1.0);
        return std::acos(cosA);
    }

    // Where the lines a + s * (b - a) and c + t * (d - c) meet.
    inline std::optional<Point2Dd> Intersect(const Point2Dd& a, const Point2Dd& b, const Point2Dd& c, const Point2Dd& d) {
        const double rx = b.x - a.x, ry = b.y - a.y, sx = d.x - c.x, sy = d.y - c.y;
        const double den = rx * sy - ry * sx;
        const double scale = Len(rx, ry) * Len(sx, sy);
        if (scale < 1e-18 || std::fabs(den) < 1e-9 * scale) return std::nullopt;
        const double t = ((c.x - a.x) * sy - (c.y - a.y) * sx) / den;
        return Point2Dd(a.x + t * rx, a.y + t * ry);
    }

    // The control-point distance of a cubic that follows a circular arc of
    // `sweep` radians and radius `r`.
    inline double ArcHandle(double sweep, double r) { return 4.0 / 3.0 * std::tan(sweep / 4.0) * r; }
}

// How far from corner `i` its rounding starts along each side for `radius`:
// the radius over tan(angle / 2), at most half of either side so two
// neighbouring roundings meet at the most. Gives the radius actually drawn
// there in `drawnRadius`. 0 for a corner that is no corner (sides in line).
inline double TangentLength(const std::vector<Point2Dd>& corners, size_t i, double radius, double* drawnRadius = nullptr) {
    if (drawnRadius) *drawnRadius = 0;
    const size_t n = corners.size();
    if (n < 3 || radius <= 0) return 0;
    const Point2Dd& c = corners[i];
    const Point2Dd& prev = corners[(i + n - 1) % n];
    const Point2Dd& next = corners[(i + 1) % n];
    const double angle = Detail::CornerAngle(prev, c, next);
    if (angle > kPi - 1e-6 || angle < 1e-6) return 0;
    const double half = std::tan(angle / 2.0);
    const double room = std::min(Detail::Dist(prev, c), Detail::Dist(next, c)) / 2.0;
    const double t = std::min(radius / half, room);
    if (drawnRadius) *drawnRadius = t * half;
    return t;
}

// The largest radius that still changes the shape: beyond it every corner's
// rounding already meets its neighbours'.
inline double MaxCornerRadius(const std::vector<Point2Dd>& corners) {
    const size_t n = corners.size();
    double most = 0;
    for (size_t i = 0; i < n && n >= 3; ++i) {
        const Point2Dd& c = corners[i];
        const Point2Dd& prev = corners[(i + n - 1) % n];
        const Point2Dd& next = corners[(i + 1) % n];
        const double angle = Detail::CornerAngle(prev, c, next);
        if (angle > kPi - 1e-6 || angle < 1e-6) continue;
        const double room = std::min(Detail::Dist(prev, c), Detail::Dist(next, c)) / 2.0;
        most = std::max(most, room * std::tan(angle / 2.0));
    }
    return most;
}

// Where the rounding of corner `i` meets its two sides: on the side towards
// the previous corner and on the side towards the next one. Both are the
// corner itself when it is sharp.
inline void CornerTangents(const std::vector<Point2Dd>& corners, size_t i, double radius,
                           Point2Dd& towardsPrev, Point2Dd& towardsNext) {
    const size_t n = corners.size();
    const Point2Dd& c = corners[i];
    towardsPrev = towardsNext = c;
    if (n < 3) return;
    const double t = TangentLength(corners, i, radius);
    if (t <= 0) return;
    const Point2Dd& prev = corners[(i + n - 1) % n];
    const Point2Dd& next = corners[(i + 1) % n];
    const double lp = Detail::Dist(prev, c), ln = Detail::Dist(next, c);
    towardsPrev = Point2Dd(c.x + (prev.x - c.x) / lp * t, c.y + (prev.y - c.y) / lp * t);
    towardsNext = Point2Dd(c.x + (next.x - c.x) / ln * t, c.y + (next.y - c.y) / ln * t);
}

// The closed outline through `corners` with every corner rounded to
// `radius` (as far as its sides allow): straight sides and one circular
// fillet per corner. A radius of 0 gives the plain polygon.
inline VectorStorage::PathData RoundedPolygonPath(const std::vector<Point2Dd>& corners, double radius) {
    using VectorConverter::PathOps::FlatSeg;
    std::vector<FlatSeg> segs;
    const size_t n = corners.size();
    if (n < 2) return {};
    struct Fillet { Point2Dd in, c1, c2, out; bool round = false; };
    std::vector<Fillet> fillets(n);
    for (size_t i = 0; i < n; ++i) {
        Fillet& f = fillets[i];
        double drawn = 0;
        const double t = TangentLength(corners, i, radius, &drawn);
        CornerTangents(corners, i, radius, f.in, f.out);
        if (t <= 0 || drawn <= 0) { f.in = f.out = f.c1 = f.c2 = corners[i]; continue; }
        const Point2Dd& c = corners[i];
        const Point2Dd& prev = corners[(i + n - 1) % n];
        const double angle = Detail::CornerAngle(prev, c, corners[(i + 1) % n]);
        // From each tangent point its handle runs towards the corner.
        const double k = Detail::ArcHandle(kPi - angle, drawn) / t;
        f.c1 = Point2Dd(f.in.x + (c.x - f.in.x) * k, f.in.y + (c.y - f.in.y) * k);
        f.c2 = Point2Dd(f.out.x + (c.x - f.out.x) * k, f.out.y + (c.y - f.out.y) * k);
        f.round = true;
    }
    // From where the first corner's rounding starts, so that corner is the
    // first ReadPolygonPath finds again.
    Point2Dd cur = fillets[0].in;
    segs.push_back({FlatSeg::Move, {cur}, false});
    auto lineTo = [&](const Point2Dd& p) {
        if (Detail::Dist(cur, p) > 1e-9) segs.push_back({FlatSeg::Line, {p}, false});
        cur = p;
    };
    for (size_t step = 0; step <= n; ++step) {
        const Fillet& f = fillets[step % n];
        if (step > 0) lineTo(f.in);
        if (step < n && f.round) { segs.push_back({FlatSeg::Cubic, {f.c1, f.c2, f.out}, false}); cur = f.out; }
    }
    if (segs.size() > 1) segs.back().closeAfter = true;
    return VectorConverter::PathOps::SegsToPathData(segs);
}

// The corners and the radius of a closed path that is a polygon, sharp or
// rounded as RoundedPolygonPath rounds one: straight sides, and at a
// rounded corner one cubic that follows a circular arc with its handles
// pointing at the corner. Nothing for any other path (a freehand curve, an
// open line, several outlines). The radius is the largest any corner shows.
inline std::optional<CornerShape> ReadPolygonPath(const VectorStorage::PathData& path) {
    using VectorConverter::PathOps::FlatSeg;
    const auto segs = VectorConverter::PathOps::NormalizePath(path);
    if (segs.size() < 3 || segs[0].kind != FlatSeg::Move) return std::nullopt;
    struct Piece { bool cubic; Point2Dd from, c1, c2, to; };
    std::vector<Piece> pieces;
    const Point2Dd start = segs[0].p[0];
    Point2Dd cur = start;
    bool closed = path.Closed;
    for (size_t i = 1; i < segs.size(); ++i) {
        const FlatSeg& s = segs[i];
        if (s.kind == FlatSeg::Move) return std::nullopt;   // a second outline
        if (s.kind == FlatSeg::Line) {
            if (Detail::Dist(cur, s.p[0]) > 1e-9) pieces.push_back({false, cur, cur, cur, s.p[0]});
            cur = s.p[0];
        } else {
            pieces.push_back({true, cur, s.p[0], s.p[1], s.p[2]});
            cur = s.p[2];
        }
        if (s.closeAfter) {
            closed = true;
            if (i + 1 != segs.size()) return std::nullopt;
        }
    }
    const double size = std::max(1e-9, Detail::Dist(path.GetBounds().TopLeft(), path.GetBounds().BottomRight()));
    if (Detail::Dist(cur, start) > 1e-6 * size) {
        if (!closed) return std::nullopt;
        pieces.push_back({false, cur, cur, cur, start});
    }
    if (pieces.size() < 3) return std::nullopt;

    // Each fillet names its corner; a point between two straight sides is
    // one; a point where a side meets a fillet, or two fillets meet, is not.
    // The point the outline starts and ends at comes first.
    CornerShape shape;
    std::vector<double> tangent;   // how far each corner's rounding reaches
    const size_t m = pieces.size();
    auto sharpJoint = [&](size_t j) {
        if (!pieces[j].cubic && !pieces[(j + 1) % m].cubic) {
            shape.corners.push_back(pieces[j].to);
            tangent.push_back(0);
        }
    };
    sharpJoint(m - 1);
    for (size_t j = 0; j < m; ++j) {
        const Piece& p = pieces[j];
        if (p.cubic) {
            if (Detail::Dist(p.c1, p.from) < 1e-9 || Detail::Dist(p.c2, p.to) < 1e-9) return std::nullopt;
            auto corner = Detail::Intersect(p.from, p.c1, p.to, p.c2);
            if (!corner) return std::nullopt;
            const double t1 = Detail::Dist(*corner, p.from), t2 = Detail::Dist(*corner, p.to);
            // A circular fillet: as far from the corner at either end, its
            // handles on the way to the corner and as long as an arc's.
            if (std::fabs(t1 - t2) > 0.02 * std::max(t1, t2) + 1e-9) return std::nullopt;
            const double h1 = Detail::Dist(p.c1, p.from), h2 = Detail::Dist(p.c2, p.to);
            const double dot1 = (p.c1.x - p.from.x) * (corner->x - p.from.x) + (p.c1.y - p.from.y) * (corner->y - p.from.y);
            const double dot2 = (p.c2.x - p.to.x) * (corner->x - p.to.x) + (p.c2.y - p.to.y) * (corner->y - p.to.y);
            if (dot1 <= 0 || dot2 <= 0 || h1 >= t1 || h2 >= t2) return std::nullopt;
            const double angle = Detail::CornerAngle(p.from, *corner, p.to);
            const double expected = Detail::ArcHandle(kPi - angle, t1 * std::tan(angle / 2.0));
            if (std::fabs(h1 - expected) > 0.2 * expected || std::fabs(h2 - expected) > 0.2 * expected) return std::nullopt;
            shape.corners.push_back(*corner);
            tangent.push_back((t1 + t2) / 2.0);
        }
        if (j + 1 < m) sharpJoint(j);
    }
    // Drop the points where two sides run straight on.
    CornerShape kept;
    std::vector<double> keptTangent;
    const size_t n = shape.corners.size();
    for (size_t i = 0; i < n; ++i) {
        const double angle = Detail::CornerAngle(shape.corners[(i + n - 1) % n], shape.corners[i], shape.corners[(i + 1) % n]);
        if (angle > kPi - 1e-4 && tangent[i] <= 0) continue;
        kept.corners.push_back(shape.corners[i]);
        keptTangent.push_back(tangent[i]);
    }
    const size_t k = kept.corners.size();
    if (k < 3) return std::nullopt;
    for (size_t i = 0; i < k; ++i) {
        const double angle = Detail::CornerAngle(kept.corners[(i + k - 1) % k], kept.corners[i], kept.corners[(i + 1) % k]);
        if (keptTangent[i] > 0 && angle < kPi - 1e-6)
            kept.radius = std::max(kept.radius, keptTangent[i] * std::tan(angle / 2.0));
    }
    return kept;
}

// The element as a shape whose corners can be rounded, in its own space: a
// rectangle (its four corners, top left first, and its radius), a polygon
// or a path ReadPolygonPath recognises. Nothing for anything else.
inline std::optional<CornerShape> CornerShapeOf(const VectorStorage::VectorElement& element) {
    if (auto* r = dynamic_cast<const VectorStorage::VectorRect*>(&element)) {
        const Rect2Dd& b = r->Bounds;
        CornerShape s;
        s.corners = { Point2Dd(b.x, b.y), Point2Dd(b.x + b.width, b.y),
                      Point2Dd(b.x + b.width, b.y + b.height), Point2Dd(b.x, b.y + b.height) };
        s.radius = std::max(r->RadiusX, r->RadiusY);
        if (b.width <= 0 || b.height <= 0) return std::nullopt;
        return s;
    }
    if (auto* p = dynamic_cast<const VectorStorage::VectorPolygon*>(&element)) {
        if (p->Points.size() < 3) return std::nullopt;
        CornerShape s;
        s.corners = p->Points;
        return s;
    }
    if (auto* p = dynamic_cast<const VectorStorage::VectorPath*>(&element)) return ReadPolygonPath(p->Path);
    return std::nullopt;
}

} // namespace ArtCorners
} // namespace UltraCanvas
