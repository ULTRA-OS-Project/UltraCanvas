// Tests/ArtCreatorShapesTest.cpp
// ArtCreator's spiral and wave (Apps/ArtCreator/ArtCreatorShapes.h): a
// spiral runs from near its centre out to its outer end, through its turns,
// either way round; a wave starts on its axis at the box's left edge, ends
// at its right edge and stays inside the box, its cubics close to the true
// sine; a square wave's steps are straight up and down; an oscillating
// wave's crests fall to the lowest height and rise again; a path is known as
// the spiral or the wave it was made from - also as a copy - and an edited
// one is not. A speech bubble is one closed outline: its body, and a tail
// out to the tip from the side the tip lies beyond (none when the tip is
// inside). Headless.
// Version: 1.3.0 - a cloud bubble; how many dots
// Version: 1.2.0 - a bubble's curved tail and thought-bubble dots
// Version: 1.1.0 - speech bubbles
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "ArtCreatorShapes.h"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvas::ArtShapes;
using VectorConverter::PathOps::FlatSeg;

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

// The path as points: each segment's end, and 16 samples along each cubic.
std::vector<Point2Dd> Sample(const VectorStorage::PathData& path) {
    std::vector<Point2Dd> pts;
    Point2Dd at;
    for (const auto& s : VectorConverter::PathOps::NormalizePath(path)) {
        if (s.kind == FlatSeg::Cubic) {
            for (int i = 1; i <= 16; ++i) {
                const double t = i / 16.0, u = 1 - t;
                pts.emplace_back(u * u * u * at.x + 3 * u * u * t * s.p[0].x + 3 * u * t * t * s.p[1].x + t * t * t * s.p[2].x,
                                 u * u * u * at.y + 3 * u * u * t * s.p[0].y + 3 * u * t * t * s.p[1].y + t * t * t * s.p[2].y);
            }
            at = s.p[2];
        } else {
            at = s.p[0];
            pts.push_back(at);
        }
    }
    return pts;
}

// Each subpath's points, as Sample.
std::vector<std::vector<Point2Dd>> Parts(const VectorStorage::PathData& path) {
    std::vector<std::vector<Point2Dd>> parts;
    Point2Dd at;
    for (const auto& s : VectorConverter::PathOps::NormalizePath(path)) {
        if (s.kind == FlatSeg::Move) parts.emplace_back();
        if (parts.empty()) parts.emplace_back();
        if (s.kind == FlatSeg::Cubic) {
            for (int i = 1; i <= 16; ++i) {
                const double t = i / 16.0, u = 1 - t;
                parts.back().emplace_back(u * u * u * at.x + 3 * u * u * t * s.p[0].x + 3 * u * t * t * s.p[1].x + t * t * t * s.p[2].x,
                                          u * u * u * at.y + 3 * u * u * t * s.p[0].y + 3 * u * t * t * s.p[1].y + t * t * t * s.p[2].y);
            }
            at = s.p[2];
        } else {
            at = s.p[0];
            parts.back().push_back(at);
        }
    }
    return parts;
}

// A subpath's bounding box centre and width.
void Extent(const std::vector<Point2Dd>& pts, Point2Dd& centre, double& width) {
    double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    for (const auto& p : pts) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
    centre = Point2Dd((x0 + x1) / 2, (y0 + y1) / 2);
    width = x1 - x0;
}

int Moves(const VectorStorage::PathData& path) {
    int n = 0;
    for (const auto& s : VectorConverter::PathOps::NormalizePath(path)) n += s.kind == FlatSeg::Move;
    return n;
}

double Dist(const Point2Dd& a, const Point2Dd& b) { return std::hypot(a.x - b.x, a.y - b.y); }

} // namespace

int main() {
    // ----- spiral -----
    {
        SpiralSpec s;
        s.centre = Point2Dd(100, 100);
        s.radius = 80;
        s.endAngle = 0;
        s.turns = 3;
        s.inner = 0;
        s.widening = false;
        const auto path = SpiralPath(s);
        const auto pts = Sample(path);
        TEST("spiral: one open line", Moves(path) == 1 && !path.Closed);
        TEST("spiral: starts at its centre", !pts.empty() && Dist(pts.front(), s.centre) < 1e-3);
        TEST("spiral: ends at its outer end", !pts.empty() && Dist(pts.back(), Point2Dd(180, 100)) < 1e-3);
        // An even spiral: its radius grows with its angle, never past the outer end.
        double most = 0;
        for (const auto& p : pts) most = std::max(most, Dist(p, s.centre));
        TEST("spiral: never past its radius", most <= 80 + 0.5);
        // Three turns: the angle about the centre sweeps three full turns
        // (from the first sample off the centre).
        double swept = 0;
        for (size_t i = 2; i < pts.size(); ++i) {
            double step = std::atan2(pts[i].y - 100, pts[i].x - 100) - std::atan2(pts[i - 1].y - 100, pts[i - 1].x - 100);
            while (step > kPi) step -= 2 * kPi;
            while (step < -kPi) step += 2 * kPi;
            swept += step;
        }
        TEST("spiral: three turns", std::fabs(swept / (2 * kPi) - 3) < 0.05);
        // Clockwise on the page (y down): going out, the angle grows.
        const Point2Dd a = pts[pts.size() / 2], b = pts[pts.size() / 2 + 4];
        const double turn = std::atan2(b.y - 100, b.x - 100) - std::atan2(a.y - 100, a.x - 100);
        TEST("spiral: clockwise", std::sin(turn) > 0);
        s.clockwise = false;
        const auto anti = Sample(SpiralPath(s));
        const Point2Dd c = anti[anti.size() / 2], d = anti[anti.size() / 2 + 4];
        TEST("spiral: anticlockwise", std::sin(std::atan2(d.y - 100, d.x - 100) - std::atan2(c.y - 100, c.x - 100)) < 0);
        TEST("spiral: anticlockwise ends at the same outer end", Dist(anti.back(), Point2Dd(180, 100)) < 1e-3);
        // Widening: starts at the inner fraction of the radius.
        s.widening = true;
        s.inner = 0.1;
        const auto wide = Sample(SpiralPath(s));
        TEST("spiral: widening starts at its inner radius", std::fabs(Dist(wide.front(), s.centre) - 8) < 1e-3);
        // Its radius only grows going out.
        bool grows = true;
        double last = 0;
        for (size_t i = 0; i < wide.size(); i += 4) {
            const double r = Dist(wide[i], s.centre);
            if (r < last - 0.05) grows = false;
            last = r;
        }
        TEST("spiral: widening grows outward", grows);
    }

    // ----- wave -----
    const Rect2Dd box(10, 20, 300, 60);
    {
        WaveSpec w;
        w.box = box;
        w.length = 50;
        const auto path = WavePath(w);
        const auto pts = Sample(path);
        TEST("sine: one open line", Moves(path) == 1 && !path.Closed);
        TEST("sine: starts on its axis at the left edge", Dist(pts.front(), Point2Dd(10, 50)) < 1e-3);
        TEST("sine: ends at the right edge", std::fabs(pts.back().x - 310) < 1e-3);
        double worst = 0, top = 1e9, bottom = -1e9;
        for (const auto& p : pts) {
            worst = std::max(worst, std::fabs(p.y - (50 - 30 * std::sin(2 * kPi * (p.x - 10) / 50))));
            top = std::min(top, p.y);
            bottom = std::max(bottom, p.y);
        }
        TEST("sine: close to the true sine (within 1 % of its height)", worst < 0.6);
        TEST("sine: crests at the box's top and bottom", std::fabs(top - 20) < 0.3 && std::fabs(bottom - 80) < 0.3);
        // Going up first: a quarter wave in is the top crest.
        bool crest = false;
        for (const auto& p : pts) if (std::fabs(p.x - 22.5) < 0.05 && std::fabs(p.y - 20) < 0.3) crest = true;
        TEST("sine: the first crest a quarter wave in, at the top", crest);
    }
    {
        WaveSpec w;
        w.box = box;
        w.length = 60;
        w.form = WaveForm::Square;
        const auto pts = Sample(WavePath(w));
        bool levels = true, steps = true;
        for (size_t i = 0; i < pts.size(); ++i) {
            if (std::fabs(pts[i].y - 20) > 1e-3 && std::fabs(pts[i].y - 80) > 1e-3 && std::fabs(pts[i].x - 310) > 1e-3) levels = false;
            if (i && std::fabs(pts[i].y - pts[i - 1].y) > 1 && std::fabs(pts[i].x - pts[i - 1].x) > 1e-6) steps = false;
        }
        TEST("square: only at the top and the bottom", levels);
        TEST("square: steps straight up and down", steps);
        TEST("square: five waves across 300 have ten steps", static_cast<int>(pts.size()) >= 20);
    }
    {
        WaveSpec w;
        w.box = box;
        w.length = 40;
        for (WaveForm f : {WaveForm::Triangle, WaveForm::Sawtooth}) {
            w.form = f;
            const auto pts = Sample(WavePath(w));
            bool inside = true;
            for (const auto& p : pts) inside = inside && p.x >= 10 - 1e-6 && p.x <= 310 + 1e-6 && p.y >= 20 - 1e-6 && p.y <= 80 + 1e-6;
            const std::string name = f == WaveForm::Triangle ? "triangle" : "sawtooth";
            TEST(name + ": inside its box", inside);
            TEST(name + ": ends at the right edge", std::fabs(pts.back().x - 310) < 1e-3);
        }
    }
    {
        // Oscillating: full at the start, down to the lowest half an
        // oscillation in, full again after a whole one.
        WaveSpec w;
        w.box = box;
        w.length = 20;
        w.oscillation = 200;
        w.minHeight = 0.25;
        const auto pts = Sample(WavePath(w));
        auto heightNear = [&](double x) {
            double h = 0;
            for (const auto& p : pts) if (std::fabs(p.x - x) <= 10) h = std::max(h, std::fabs(p.y - 50));
            return h;
        };
        TEST("oscillating: full height at the start", std::fabs(heightNear(15) - 30) < 1.5);
        TEST("oscillating: the lowest half an oscillation in", std::fabs(heightNear(110) - 7.5) < 1.5);
        TEST("oscillating: full again after a whole one", std::fabs(heightNear(210) - 30) < 1.5);
        TEST("oscillating: no oscillation at 100 %", Detail::Envelope(WaveSpec{box, WaveForm::Sine, 20, 200, 1.0}, 110) == 1.0);
    }
    {
        // No more than 200 waves across a box, however short the length.
        WaveSpec w;
        w.box = box;
        w.length = 0.001;
        TEST("a wave length no shorter than the box allows", MinWaveLength(box) == 1.5);
        TEST("... and the path is drawn at that", !WavePath(w).commands.empty());
    }

    // ----- speech bubble -----
    {
        BubbleSpec b;
        b.box = Rect2Dd(100, 100, 200, 100);
        b.radius = 10;
        b.tailWidth = 20;
        b.tip = Point2Dd(150, 260);
        const auto path = BubblePath(b);
        const auto pts = Sample(path);
        TEST("bubble: one closed outline", Moves(path) == 1 && path.Closed);
        bool tip = false, inside = true;
        for (const auto& p : pts) {
            if (Dist(p, b.tip) < 1e-3) tip = true;
            else inside = inside && p.x >= 100 - 1e-6 && p.x <= 300 + 1e-6 && p.y >= 100 - 1e-6 && p.y <= 200 + 1e-6;
        }
        TEST("bubble: its tail reaches the tip", tip);
        TEST("bubble: all but the tip is the body", inside);
        // The tail leaves the bottom, 20 wide, half way from the centre to the tip.
        bool width = false;
        for (size_t i = 0; i + 1 < pts.size(); ++i)
            if (Dist(pts[i + 1], b.tip) < 1e-3 && i + 2 < pts.size())
                width = std::fabs(pts[i].y - 200) < 1e-6 && std::fabs(pts[i + 2].y - 200) < 1e-6 &&
                        std::fabs(Dist(pts[i], pts[i + 2]) - 20) < 1e-3 && std::fabs((pts[i].x + pts[i + 2].x) / 2 - 175) < 1e-3;
        TEST("bubble: the tail 20 wide on the bottom, under the half-way point", width);
        // A tip off to the right leaves the right side.
        b.tip = Point2Dd(400, 160);
        bool right = false;
        const auto rp = Sample(BubblePath(b));
        for (size_t i = 0; i + 2 < rp.size(); ++i)
            if (Dist(rp[i + 1], b.tip) < 1e-3) right = std::fabs(rp[i].x - 300) < 1e-6 && std::fabs(rp[i + 2].x - 300) < 1e-6;
        TEST("bubble: a tip to the right leaves the right side", right);
        // A tip inside the body: no tail, the rounded rectangle alone.
        b.tip = Point2Dd(200, 150);
        bool none = true;
        for (const auto& p : Sample(BubblePath(b))) none = none && p.y <= 200 + 1e-6;
        TEST("bubble: a tip inside draws no tail", none);
        // Sharp corners: four sides and a tail, seven straight lines.
        b.radius = 0;
        b.tip = Point2Dd(150, 260);
        int lines = 0, cubics = 0;
        for (const auto& s : VectorConverter::PathOps::NormalizePath(BubblePath(b))) {
            lines += s.kind == FlatSeg::Line;
            cubics += s.kind == FlatSeg::Cubic;
        }
        TEST("bubble: sharp corners are corners", cubics == 0 && lines >= 6 && lines <= 7);
        // An oval: on the ellipse but for the tip.
        b.body = BubbleBody::Oval;
        b.tip = Point2Dd(200, 300);
        double worst = 0;
        bool ovalTip = false;
        for (const auto& p : Sample(BubblePath(b))) {
            if (Dist(p, b.tip) < 1e-3) { ovalTip = true; continue; }
            const double nx = (p.x - 200) / 100, ny = (p.y - 150) / 50;
            worst = std::max(worst, std::fabs(std::sqrt(nx * nx + ny * ny) - 1));
        }
        TEST("oval bubble: on its ellipse", worst < 2e-3);
        TEST("oval bubble: its tail reaches the tip", ovalTip);
        b.tip = Point2Dd(210, 160);
        TEST("oval bubble: a tip inside is the ellipse alone", Moves(BubblePath(b)) == 1 && BubblePath(b).Closed);
        Remember(BubblePath(b), b);
        TEST("a bubble is known as its bubble", BubbleOf(BubblePath(b)).has_value() && !WaveOf(BubblePath(b)).has_value());
    }

    // ----- a bubble's curved tail and thought dots -----
    {
        BubbleSpec b;
        b.box = Rect2Dd(100, 100, 200, 100);
        b.radius = 10;
        b.tailWidth = 20;
        b.tip = Point2Dd(150, 260);
        const auto straight = BubblePath(b);
        b.tail = BubbleTail::Curved;
        TEST("curved tail: no bend is the straight tail", Sample(BubblePath(b)).size() == Sample(straight).size());
        b.bend = Point2Dd(30, 0);
        const auto curved = BubblePath(b);
        const auto cp = Sample(curved);
        bool tip = false, bent = false;
        for (const auto& p : cp) {
            tip = tip || Dist(p, b.tip) < 1e-3;
            bent = bent || (p.y > 200 + 1e-3 && p.x > 188);   // right of the straight tail (at most 185)
        }
        TEST("curved tail: one closed outline", Moves(curved) == 1 && curved.Closed);
        TEST("curved tail: it reaches the tip", tip);
        TEST("curved tail: it bows towards the bend", bent);
        // The handle is on the curve's middle: the tail's two sides pass
        // either side of it, a little apart.
        const auto tail = BubbleTailOf(b);
        const Point2Dd handle = BubbleBendHandle(b, tail);
        double nearest = 1e9;
        for (const auto& p : cp) if (p.y > 200 + 1e-3) nearest = std::min(nearest, Dist(p, handle));
        TEST("curved tail: the bend handle lies on the tail", tail.any && nearest < 10);
        TEST("curved tail: the handle is the base-tip middle moved by the bend",
             Dist(handle, Point2Dd((tail.base.x + b.tip.x) / 2 + 30, (tail.base.y + b.tip.y) / 2)) < 1e-9);

        b.tail = BubbleTail::Dots;
        b.bend = Point2Dd(0, 0);
        const auto dots = BubblePath(b);
        TEST("thought dots: the body and three dots", Moves(dots) == 4);
        // Each dot's centre and size from its samples.
        const auto parts = Parts(dots);
        std::vector<Point2Dd> centres;
        std::vector<double> sizes;
        for (size_t i = 1; i < parts.size(); ++i) {
            Point2Dd c;
            double w = 0;
            Extent(parts[i], c, w);
            centres.push_back(c);
            sizes.push_back(w);
        }
        bool body = true;
        for (const auto& p : parts.empty() ? std::vector<Point2Dd>{} : parts[0])
            body = body && p.y <= 200 + 1e-6;
        TEST("thought dots: the body has no tail", !parts.empty() && body);
        TEST("thought dots: they shrink", sizes.size() == 3 && sizes[0] > sizes[1] && sizes[1] > sizes[2]);
        TEST("thought dots: the largest is the tail width", sizes.size() == 3 && std::fabs(sizes[0] - 20) < 0.1);
        TEST("thought dots: the last sits on the tip", centres.size() == 3 && Dist(centres[2], b.tip) < 0.05);
        bool outside = true;
        for (const auto& c : centres) outside = outside && c.y > 200;
        TEST("thought dots: all outside the body", outside);
        b.bend = Point2Dd(30, 0);
        const auto bentDots = BubblePath(b);
        TEST("thought dots: a bend moves the middle dot",
             Sample(bentDots).size() == Sample(dots).size() && Dist(Sample(bentDots).back(), Sample(dots).back()) < 1e-6 &&
             Dist(Sample(bentDots)[Sample(bentDots).size() / 2], Sample(dots)[Sample(dots).size() / 2]) > 1);
        b.tip = Point2Dd(200, 150);
        TEST("thought dots: a tip inside draws none", Moves(BubblePath(b)) == 1);
        b.body = BubbleBody::Oval;
        b.tip = Point2Dd(200, 300);
        TEST("oval thought bubble: the ellipse and three dots", Moves(BubblePath(b)) == 4);
        b.tail = BubbleTail::Curved;
        b.bend = Point2Dd(20, 0);
        bool ovalTip = false;
        for (const auto& p : Sample(BubblePath(b))) ovalTip = ovalTip || Dist(p, b.tip) < 1e-3;
        TEST("oval curved tail: one outline to the tip", Moves(BubblePath(b)) == 1 && ovalTip);
        Remember(BubblePath(b), b);
        const auto known = BubbleOf(BubblePath(b));
        TEST("a curved bubble is known with its bend",
             known && known->tail == BubbleTail::Curved && Dist(known->bend, b.bend) < 1e-12);
    }

    // ----- how many dots -----
    {
        BubbleSpec b;
        b.box = Rect2Dd(100, 100, 200, 100);
        b.tailWidth = 20;
        b.tip = Point2Dd(150, 260);
        b.tail = BubbleTail::Dots;
        b.dots = 5;
        TEST("dots: five asked, five drawn", Moves(BubblePath(b)) == 6);
        b.dots = 1;
        const auto one = Parts(BubblePath(b));
        Point2Dd c;
        double w = 0;
        if (one.size() == 2) Extent(one[1], c, w);
        TEST("dots: one is the full size, on the tip", one.size() == 2 && std::fabs(w - 20) < 0.1 && Dist(c, b.tip) < 0.05);
        b.dots = 99;
        TEST("dots: no more than the most", Moves(BubblePath(b)) == 1 + MostBubbleDots);
        // Twelve on a short row: smaller, so none overlaps the next.
        b.dots = 12;
        b.tip = Point2Dd(150, 230);
        const auto many = Parts(BubblePath(b));
        bool apart = many.size() == 13;
        for (size_t i = 1; apart && i + 1 < many.size(); ++i) {
            Point2Dd c0, c1;
            double w0 = 0, w1 = 0;
            Extent(many[i], c0, w0);
            Extent(many[i + 1], c1, w1);
            apart = w0 > w1 && Dist(c0, c1) > (w0 + w1) / 2;
        }
        TEST("dots: many on a short row shrink apart", apart);
    }

    // ----- a cloud -----
    {
        BubbleSpec b;
        b.box = Rect2Dd(100, 100, 200, 100);
        b.body = BubbleBody::Cloud;
        b.radius = 12;
        b.tip = Point2Dd(200, 150);
        const auto puffs = CloudPuffs(b);
        TEST("cloud: a puff for about every three radii round it", puffs.size() == 13);
        bool joined = true;
        for (size_t k = 0; k < puffs.size(); ++k)
            joined = joined && Dist(puffs[k].End(), puffs[(k + 1) % puffs.size()].Start()) < 1e-9;
        TEST("cloud: each puff ends where the next starts", joined);
        const auto cloud = BubblePath(b);
        double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
        for (const auto& p : Sample(cloud)) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
        TEST("cloud: one closed outline", Moves(cloud) == 1 && cloud.Closed);
        TEST("cloud: it fills its box", std::fabs(x0 - 100) < 0.5 && std::fabs(x1 - 300) < 0.5 && std::fabs(y0 - 100) < 0.5 && std::fabs(y1 - 200) < 0.5);
        int cubics = 0;
        for (const auto& s : VectorConverter::PathOps::NormalizePath(cloud)) cubics += s.kind == FlatSeg::Cubic;
        TEST("cloud: two curves a puff", cubics == 26);
        b.radius = 0;
        TEST("cloud: no more than forty puffs", CloudPuffs(b).size() == 40);
        b.radius = 1000;
        TEST("cloud: big puffs no wider than half the box", CloudPuffs(b).size() == 10);
        b.radius = 12;
        b.tailWidth = 20;
        b.tip = Point2Dd(150, 260);
        const auto tailed = BubblePath(b);
        bool tip = false;
        for (const auto& p : Sample(tailed)) tip = tip || Dist(p, b.tip) < 1e-3;
        TEST("cloud: a tail out of it, one outline", Moves(tailed) == 1 && tailed.Closed && tip);
        const auto t = BubbleTailOf(b);
        TEST("cloud: the tail leaves from the bottom", t.any && t.base.y > 180 && Dist(t.b0, t.b1) > 5 && Dist(t.b0, t.b1) < 25);
        b.tail = BubbleTail::Curved;
        b.bend = Point2Dd(20, 0);
        tip = false;
        for (const auto& p : Sample(BubblePath(b))) tip = tip || Dist(p, b.tip) < 1e-3;
        TEST("cloud: a curved tail reaches the tip", Moves(BubblePath(b)) == 1 && tip);
        b.tail = BubbleTail::Dots;
        b.bend = Point2Dd(0, 0);
        TEST("cloud: a thought cloud and its dots", Moves(BubblePath(b)) == 4);
        // The dots start at the puffs' edge: the first clear of every puff.
        const auto cloudPuffs = CloudPuffs(b);
        const auto parts = Parts(BubblePath(b));
        Point2Dd first;
        double firstWidth = 0;
        if (parts.size() == 4) Extent(parts[1], first, firstWidth);
        bool clear = parts.size() == 4;
        for (const auto& c : cloudPuffs) clear = clear && Dist(first, c.centre) > c.radius + firstWidth / 2;
        TEST("cloud: the first dot clear of the puffs", clear);
        const auto edge = CloudEdge(cloudPuffs, Point2Dd(200, 150), b.tip);
        TEST("cloud: its edge found below", edge && edge->y > 185 && edge->y < 201);
        // Big puffs in a flat box: no wider than most of its height.
        b.box = Rect2Dd(0, 0, 210, 56);
        b.radius = 25;
        bool narrow = true;
        for (const auto& c : CloudPuffs(b)) narrow = narrow && Dist(c.Start(), c.End()) < 0.5 * 56 + 1;
        TEST("cloud: puffs no wider than a flat box allows", narrow);
    }

    // ----- what a path was made from -----
    {
        SpiralSpec s;
        s.centre = Point2Dd(5, 5);
        s.turns = 2.5;
        const auto spiral = SpiralPath(s);
        Remember(spiral, s);
        WaveSpec w;
        w.box = box;
        w.length = 33;
        const auto wave = WavePath(w);
        Remember(wave, w);
        const auto copy = spiral;
        TEST("a spiral is known as its spiral", SpiralOf(spiral).has_value() && SpiralOf(spiral)->turns == 2.5);
        TEST("... and a copy of it too", SpiralOf(copy).has_value());
        TEST("... and is no wave", !WaveOf(spiral).has_value());
        TEST("a wave is known as its wave", WaveOf(wave).has_value() && WaveOf(wave)->length == 33);
        auto edited = wave;
        edited.commands[1].Parameters.back() += 1.0f;
        TEST("an edited wave is not", !WaveOf(edited).has_value());
        TEST("a path never made is not", !SpiralOf(VectorStorage::PathData()).has_value());
    }

    std::cerr << "\n" << (testCount - failCount) << " / " << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
