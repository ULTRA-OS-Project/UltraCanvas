// Tests/ArtCreatorCornersTest.cpp
// ArtCreator's rounded corners (Apps/ArtCreator/ArtCreatorCorners.h): a
// polygon or a star rounded by RoundedPolygonPath reads back, from the path
// alone, as the same corners and the same radius - which is what keeps a
// rounded quick shape editable after it was saved and opened again. A
// rounding never reaches past the middle of a side, a radius of 0 is the
// plain polygon, the rounded rectangle every writer emits
// (PathOps::RoundedRectSegs) reads as its rectangle, and a curve that is no
// rounded polygon (an ellipse quarter that is no circle, an open line) is
// not taken for one. Headless.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "ArtCreatorCorners.h"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvas::ArtCorners;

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

std::vector<Point2Dd> Regular(int n, double r, bool star, double inner = 0.5) {
    std::vector<Point2Dd> pts;
    const int count = star ? 2 * n : n;
    for (int i = 0; i < count; ++i) {
        const double a = -kPi / 2 + i * 2 * kPi / count;
        const double rr = (star && i % 2 == 1) ? r * inner : r;
        pts.emplace_back(100 + rr * std::cos(a), 100 + rr * std::sin(a));
    }
    return pts;
}

bool SameCorners(const std::vector<Point2Dd>& a, const std::vector<Point2Dd>& b, double tol) {
    if (a.size() != b.size() || a.empty()) return false;
    // The same cycle, wherever it starts.
    for (size_t shift = 0; shift < a.size(); ++shift) {
        bool all = true;
        for (size_t i = 0; i < a.size() && all; ++i) {
            const Point2Dd& p = a[i];
            const Point2Dd& q = b[(i + shift) % b.size()];
            all = std::hypot(p.x - q.x, p.y - q.y) <= tol;
        }
        if (all) return true;
    }
    return false;
}

int Cubics(const VectorStorage::PathData& path) {
    int n = 0;
    for (const auto& c : path.commands) n += c.Type == VectorStorage::PathCommandType::CurveTo;
    return n;
}

void TestRoundTrip(const std::string& name, const std::vector<Point2Dd>& corners, double radius) {
    const auto path = RoundedPolygonPath(corners, radius);
    const auto read = ReadPolygonPath(path);
    TEST(name + ": reads back as a polygon", read.has_value());
    if (!read) return;
    // The path stores floats.
    TEST(name + ": the same corners", SameCorners(read->corners, corners, 1e-3));
    TEST(name + ": the same radius", std::fabs(read->radius - radius) < 1e-2 * std::max(1.0, radius));
    // The first corner stays first: the grips sit on it before and after.
    TEST(name + ": the first corner first", !read->corners.empty() &&
         std::hypot(read->corners[0].x - corners[0].x, read->corners[0].y - corners[0].y) < 1e-3);
}

} // namespace

int main() {
    // ----- round trips -----
    TestRoundTrip("hexagon", Regular(6, 80, false), 12);
    TestRoundTrip("triangle", Regular(3, 80, false), 5);
    TestRoundTrip("star of six", Regular(6, 80, true), 6);
    TestRoundTrip("star of five, deep", Regular(5, 80, true, 0.3), 3);
    TestRoundTrip("rectangle as a polygon", {{0, 0}, {200, 0}, {200, 100}, {0, 100}}, 20);

    // ----- sharp -----
    {
        const auto corners = Regular(6, 80, false);
        const auto path = RoundedPolygonPath(corners, 0);
        TEST("radius 0: no fillets", Cubics(path) == 0);
        TEST("radius 0: closed", path.Closed);
        const auto read = ReadPolygonPath(path);
        TEST("radius 0: reads back with radius 0", read && read->radius == 0 && SameCorners(read->corners, corners, 1e-3));
        TEST("radius 0: the first corner first", read && std::hypot(read->corners[0].x - corners[0].x, read->corners[0].y - corners[0].y) < 1e-3);
    }

    // ----- one fillet per corner, never past the middle of a side -----
    {
        const std::vector<Point2Dd> rect = {{0, 0}, {200, 0}, {200, 100}, {0, 100}};
        TEST("rectangle: four fillets", Cubics(RoundedPolygonPath(rect, 20)) == 4);
        double drawn = 0;
        const double t = TangentLength(rect, 0, 500, &drawn);
        TEST("a large radius stops at half the shorter side", std::fabs(t - 50) < 1e-9 && std::fabs(drawn - 50) < 1e-9);
        TEST("the largest useful radius of a 200 x 100 rectangle is 50", std::fabs(MaxCornerRadius(rect) - 50) < 1e-9);
        Point2Dd a, b;
        CornerTangents(rect, 0, 20, a, b);
        TEST("the top left rounding starts 20 down and 20 across",
             std::fabs(a.x) < 1e-9 && std::fabs(a.y - 20) < 1e-9 && std::fabs(b.x - 20) < 1e-9 && std::fabs(b.y) < 1e-9);
        const auto read = ReadPolygonPath(RoundedPolygonPath(rect, 500));
        TEST("a radius past the sides reads as the largest it drew", read && std::fabs(read->radius - 50) < 1e-2);
    }

    // ----- the rounded rectangle the writers emit -----
    {
        using namespace VectorConverter::PathOps;
        const auto path = SegsToPathData(RoundedRectSegs(Rect2Dd(10, 20, 300, 150), 25, 25));
        const auto read = ReadPolygonPath(path);
        TEST("a written rounded rectangle reads as a rectangle", read && read->corners.size() == 4);
        TEST("... with its radius", read && std::fabs(read->radius - 25) < 1e-2);
        TEST("... and its corners", read && SameCorners(read->corners, {{10, 20}, {310, 20}, {310, 170}, {10, 170}}, 1e-3));
        // A plain polygon read from a file starts where its outline starts.
        VectorStorage::PathData plain;
        plain.commands = {{VectorStorage::PathCommandType::MoveTo, {5, 5}}, {VectorStorage::PathCommandType::LineTo, {50, 5}},
                          {VectorStorage::PathCommandType::LineTo, {50, 40}}, {VectorStorage::PathCommandType::ClosePath, {}}};
        const auto tri = ReadPolygonPath(plain);
        TEST("a closed path of lines is a sharp polygon from its first point",
             tri && tri->corners.size() == 3 && tri->corners[0].x == 5 && tri->corners[0].y == 5 && tri->radius == 0);
    }

    // ----- elements -----
    {
        VectorStorage::VectorRect r;
        r.Bounds = Rect2Dd(0, 0, 80, 40);
        r.RadiusX = r.RadiusY = 6;
        const auto s = CornerShapeOf(r);
        TEST("a rectangle has four corners, top left first", s && s->corners.size() == 4 && s->corners[0].x == 0 && s->corners[0].y == 0);
        TEST("... and its radius", s && s->radius == 6);
        VectorStorage::VectorPolygon p;
        p.Points = Regular(5, 50, false);
        const auto ps = CornerShapeOf(p);
        TEST("a polygon is its points, sharp", ps && ps->corners.size() == 5 && ps->radius == 0);
        VectorStorage::VectorEllipse e;
        e.RadiusX = e.RadiusY = 10;
        TEST("an ellipse has no corners", !CornerShapeOf(e).has_value());
    }

    // ----- what is no rounded polygon -----
    {
        using namespace VectorConverter::PathOps;
        // An ellipse wider than high: its quarters are no circular fillets.
        const auto ellipse = SegsToPathData(EllipseSegs(Point2Dd(0, 0), 100, 40));
        TEST("an ellipse is no rounded polygon", !ReadPolygonPath(ellipse).has_value());
        VectorStorage::PathData open;
        VectorStorage::PathCommand m{VectorStorage::PathCommandType::MoveTo, {0, 0}};
        VectorStorage::PathCommand l1{VectorStorage::PathCommandType::LineTo, {100, 0}};
        VectorStorage::PathCommand l2{VectorStorage::PathCommandType::LineTo, {100, 100}};
        open.commands = {m, l1, l2};
        TEST("an open line is no polygon", !ReadPolygonPath(open).has_value());
        // A wavy curve: handles that do not point at a common corner.
        VectorStorage::PathData wave;
        VectorStorage::PathCommand c1{VectorStorage::PathCommandType::CurveTo, {30, -40, 70, 40, 100, 0}};
        VectorStorage::PathCommand c2{VectorStorage::PathCommandType::CurveTo, {130, 60, 60, 120, 50, 100}};
        VectorStorage::PathCommand z{VectorStorage::PathCommandType::ClosePath, {}};
        wave.commands = {m, c1, c2, z};
        wave.Closed = true;
        TEST("a wavy closed curve is no polygon", !ReadPolygonPath(wave).has_value());
    }

    std::cerr << "\n" << (testCount - failCount) << " / " << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
