// Plugins/Diagrams/UltraCanvasGaugeClockDesigns.cpp
// The clock's designs. See the header.
// ui-reuse-exempt: drawing code of UltraCanvasGaugeDiagramElement, which owns the clock.
// Version: 1.1.0 - Lcd; the segments readable on a taskbar: a lighter colour, on whole pixels
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "Plugins/Diagrams/UltraCanvasGaugeClockDesigns.h"

#include "UltraCanvasRenderContext.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace UltraCanvas {

namespace {

constexpr double kPi = std::numbers::pi;
// Below these a text is a smudge: a small dial leaves it out.
constexpr double kReadableFont = 7;
constexpr double kSmallDial = 40;    // the radius under which a dial has fewer, larger marks

// The angle of `part` of a turn, clockwise from the top.
double Turn(double part) { return part * 2 * kPi - kPi / 2; }

Point2Dd At(const Point2Dd& centre, double angle, double distance) {
    return Point2Dd(centre.x + std::cos(angle) * distance, centre.y + std::sin(angle) * distance);
}

// `along` from the centre at `angle`, `aside` to the right of that way.
Point2Dd Beside(const Point2Dd& centre, double angle, double along, double aside) {
    return Point2Dd(centre.x + std::cos(angle) * along - std::sin(angle) * aside,
                    centre.y + std::sin(angle) * along + std::cos(angle) * aside);
}

double HourPart(const std::tm& t) { return (t.tm_hour % 12 + t.tm_min / 60.0) / 12; }
double MinutePart(const std::tm& t, bool seconds = true) {
    return (t.tm_min + (seconds ? t.tm_sec / 60.0 : 0.0)) / 60;
}
double SecondPart(const std::tm& t) { return t.tm_sec / 60.0; }

void Stroke(IRenderContext* ctx, const Point2Dd& centre, double angle, double from, double to, double width,
            const Color& color, LineCap cap = LineCap::Butt) {
    ctx->SetStrokePaint(color);
    ctx->SetStrokeWidth(width);
    ctx->SetLineCap(cap);
    ctx->DrawLine(At(centre, angle, from), At(centre, angle, to));
}

void Disc(IRenderContext* ctx, const Point2Dd& centre, double radius, const Color& color) {
    ctx->SetFillPaint(color);
    ctx->FillCircle(centre, radius);
}

void Ring(IRenderContext* ctx, const Point2Dd& centre, double radius, double width, const Color& color) {
    ctx->SetStrokePaint(color);
    ctx->SetStrokeWidth(width);
    ctx->DrawCircle(centre, radius);
}

void Shape(IRenderContext* ctx, const std::vector<Point2Dd>& points, const Color& color) {
    ctx->SetFillPaint(color);
    ctx->FillLinePath(points);
}

// The font size at which `text` fills `room`, whichever of the two ends first.
double FitFont(IRenderContext* ctx, const std::string& text, const Size2Dd& room) {
    constexpr double kProbe = 40;
    ctx->SetFontSize(kProbe);
    const Size2Di size = ctx->GetTextLineDimensions(text);
    if (size.width <= 0 || size.height <= 0) return 0;
    const double fitted = kProbe * std::min(room.width / size.width, room.height / size.height);
    ctx->SetFontSize(std::max(1.0, fitted));
    return fitted;
}

void Centred(IRenderContext* ctx, const std::string& text, const Point2Dd& centre, const Color& color) {
    ctx->SetTextPaint(color);
    const double width = ctx->GetTextLineWidth(text);
    ctx->DrawText(text, Point2Dd(centre.x - width / 2, ctx->TextTopCentredOnCaps(Rect2Dd(0, centre.y, 0, 0))));
}

// Whether the current formats write a time with AM and PM.
bool TwelveHours(const std::string& pattern) {
    bool quoted = false;
    for (const char c : pattern) {
        if (c == '\'') quoted = !quoted;
        else if (!quoted && (c == 'h' || c == 'K')) return true;
        else if (!quoted && (c == 'H' || c == 'k')) return false;
    }
    return false;
}

std::string TwoDigits(int value) {
    char text[8];
    std::snprintf(text, sizeof text, "%02d", std::clamp(value, 0, 99));
    return text;
}

// ===== THE DIALS =====

void DrawStation(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t, const GaugeClockLook& look) {
    // Black on white on any ground, as the lit dial on a platform is.
    const Color dial(252, 252, 252), ink(26, 26, 30), red(204, 32, 40);
    const bool tiny = r < kSmallDial;
    Disc(ctx, centre, r, dial);
    Ring(ctx, centre, r - r * 0.015, std::max(0.8, r * 0.03), Color(150, 154, 160));
    const double rim = r * 0.93;
    for (int i = 0; i < 60; ++i) {
        const bool hour = i % 5 == 0;
        if (tiny && !hour) continue;
        Stroke(ctx, centre, Turn(i / 60.0), rim - r * (hour ? 0.22 : 0.07), rim, r * (hour ? 0.07 : 0.025), ink);
    }
    Stroke(ctx, centre, Turn(HourPart(t)), -r * 0.2, r * 0.56, r * 0.11, ink);
    Stroke(ctx, centre, Turn(MinutePart(t, look.seconds)), -r * 0.2, r * 0.82, r * 0.08, ink);
    if (!look.seconds) return;
    Stroke(ctx, centre, Turn(SecondPart(t)), -r * 0.26, r * 0.86, std::max(1.0, r * 0.025), red);
    Disc(ctx, centre, std::max(1.6, r * 0.05), red);
}

void DrawMinimal(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t, const GaugeClockLook& look) {
    const double ring = r * 0.94;
    Ring(ctx, centre, ring, std::max(1.0, r * 0.012), look.ticks);
    for (int i = 0; i < 4; ++i) {
        Stroke(ctx, centre, Turn(i / 4.0), r * 0.74, r * 0.83, std::max(1.0, r * 0.025), look.ticks, LineCap::Round);
    }
    Stroke(ctx, centre, Turn(HourPart(t)), 0, r * 0.42, std::max(2.4, r * 0.075), look.hands, LineCap::Round);
    Stroke(ctx, centre, Turn(MinutePart(t, look.seconds)), 0, r * 0.66, std::max(1.6, r * 0.045), look.hands,
           LineCap::Round);
    Disc(ctx, centre, r * 0.055, look.hands);
    Disc(ctx, centre, r * 0.022, look.background);
    if (look.seconds) Disc(ctx, At(centre, Turn(SecondPart(t)), ring), std::max(2.0, r * 0.055), look.accent);
}

void DrawRoman(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t) {
    // Ivory and brown on any ground: a clock on a wall.
    const Color dial(250, 245, 232), ink(62, 44, 32), brass(168, 128, 66);
    static const char* const numerals[] = {"XII", "I", "II", "III", "IIII", "V", "VI", "VII", "VIII", "IX", "X", "XI"};
    const bool tiny = r < kSmallDial;
    Disc(ctx, centre, r, dial);
    Ring(ctx, centre, r - r * 0.025, std::max(1.0, r * 0.05), brass);
    if (!tiny) {
        Ring(ctx, centre, r * 0.89, std::max(0.7, r * 0.008), ink);
        Ring(ctx, centre, r * 0.84, std::max(0.7, r * 0.008), ink);
        for (int i = 0; i < 60; ++i) {
            Stroke(ctx, centre, Turn(i / 60.0), r * 0.84, r * 0.89, r * (i % 5 == 0 ? 0.03 : 0.01), ink);
        }
    }
    ctx->SetFontFamily("Serif");
    ctx->SetFontWeight(FontWeight::Normal);
    // On a small dial the four quarters' numerals, larger, and a mark for the
    // hours between; none where even those could not be read.
    const double fitted = FitFont(ctx, tiny ? "XII" : "VIII",
                                  tiny ? Size2Dd(r * 0.62, r * 0.52) : Size2Dd(r * 0.34, r * 0.24));
    const bool written = fitted >= kReadableFont;
    for (int i = 0; i < 12; ++i) {
        if (written && (!tiny || i % 3 == 0)) {
            Centred(ctx, numerals[i], At(centre, Turn(i / 12.0), r * (tiny ? 0.64 : 0.68)), ink);
        } else {
            Stroke(ctx, centre, Turn(i / 12.0), r * 0.74, r * 0.87, std::max(0.9, r * 0.03), ink);
        }
    }
    // Each hand a thin line with an open circle before its tip.
    const auto hand = [&](double part, double length, double width) {
        const double angle = Turn(part);
        if (tiny) {
            Stroke(ctx, centre, angle, -r * 0.1, length, width, ink, LineCap::Round);
            return;
        }
        const double eye = r * 0.05;
        Stroke(ctx, centre, angle, -r * 0.1, length - r * 0.2 - eye, width, ink, LineCap::Round);
        Ring(ctx, At(centre, angle, length - r * 0.2), eye, width * 0.8, ink);
        Stroke(ctx, centre, angle, length - r * 0.2 + eye, length, width, ink, LineCap::Round);
    };
    hand(HourPart(t), r * 0.52, std::max(tiny ? 1.8 : 0.0, r * 0.035));
    hand(MinutePart(t, false), r * 0.8, std::max(tiny ? 1.2 : 0.0, r * 0.025));
    Disc(ctx, centre, std::max(1.4, r * 0.045), brass);
}

void DrawPilot(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t, const GaugeClockLook& look) {
    // Black with luminous marks: read at a glance, by night too.
    const Color steel(132, 138, 146), dial(22, 23, 27), glow(240, 232, 200), orange(255, 122, 26);
    const bool tiny = r < kSmallDial;
    Disc(ctx, centre, r, steel);
    Disc(ctx, centre, r * 0.945, dial);
    const double rim = r * 0.9;
    for (int i = 0; i < 60; ++i) {
        const bool hour = i % 5 == 0;
        if (i == 0 || (tiny && !hour)) continue;
        Stroke(ctx, centre, Turn(i / 60.0), rim - r * (hour ? 0.12 : 0.06), rim,
               std::max(tiny ? 1.2 : 0.0, r * (hour ? 0.035 : 0.012)), glow);
    }
    // The triangle at twelve, a dot either side of it.
    const double base = r * (tiny ? 0.22 : 0.13), tip = r * (tiny ? 0.46 : 0.62);
    Shape(ctx, {Beside(centre, Turn(0), rim, -base), Beside(centre, Turn(0), rim, base), At(centre, Turn(0), tip)},
          glow);
    if (!tiny) {
        for (const double side : {-1.0, 1.0}) Disc(ctx, Beside(centre, Turn(0), rim - r * 0.05, side * r * 0.2), r * 0.026, glow);
    }
    ctx->SetFontFamily("Sans");
    ctx->SetFontWeight(FontWeight::Bold);
    const double fitted = FitFont(ctx, "10", tiny ? Size2Dd(r * 0.5, r * 0.5) : Size2Dd(r * 0.27, r * 0.27));
    if (fitted >= kReadableFont) {
        for (int i = 1; i < 12; ++i) {
            if (tiny && i % 3 != 0) continue;
            Centred(ctx, std::to_string(i), At(centre, Turn(i / 12.0), r * (tiny ? 0.58 : 0.63)), glow);
        }
    }
    // Broad hands that taper to a point, with a dark line down their middle.
    const auto hand = [&](double part, double length, double half) {
        const double angle = Turn(part);
        Stroke(ctx, centre, angle, 0, length * 0.3, std::max(1.2, r * 0.03), steel);
        Shape(ctx, {Beside(centre, angle, r * 0.12, -half * 0.45), Beside(centre, angle, length * 0.78, -half),
                    At(centre, angle, length), Beside(centre, angle, length * 0.78, half),
                    Beside(centre, angle, r * 0.12, half * 0.45)}, glow);
        if (!tiny) Stroke(ctx, centre, angle, r * 0.14, length * 0.76, r * 0.01, dial);
    };
    hand(HourPart(t), r * 0.52, std::max(1.7, r * 0.065));
    hand(MinutePart(t, look.seconds), r * 0.8, std::max(1.3, r * 0.05));
    if (look.seconds) {
        Stroke(ctx, centre, Turn(SecondPart(t)), -r * 0.22, r * 0.84, std::max(0.9, r * 0.018), orange);
        if (!tiny) Disc(ctx, At(centre, Turn(SecondPart(t)), -r * 0.2), r * 0.035, orange);
    }
    Disc(ctx, centre, std::max(1.8, r * 0.05), look.seconds ? orange : steel);
}

void DrawBauhaus(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t, const GaugeClockLook& look) {
    // Three shapes in three colours on cream: disc, bar and triangle.
    const Color cream(245, 239, 224), ink(28, 28, 30), red(214, 48, 36), blue(28, 84, 164), yellow(242, 178, 14);
    Disc(ctx, centre, r, cream);
    Ring(ctx, centre, r * 0.985, std::max(1.0, r * 0.03), ink);
    // A bar at twelve, three and nine and six smaller, dots between.
    for (int i = 0; i < 12; ++i) {
        if (i % 3 == 0) {
            Stroke(ctx, centre, Turn(i / 12.0), r * (i == 0 ? 0.68 : 0.76), r * 0.9,
                   r * (i == 0 ? 0.12 : 0.06), ink);
        } else if (r >= kSmallDial / 2) {
            Disc(ctx, At(centre, Turn(i / 12.0), r * 0.86), std::max(0.8, r * 0.025), ink);
        }
    }
    const double minute = Turn(MinutePart(t, look.seconds)), hour = Turn(HourPart(t));
    Stroke(ctx, centre, minute, -r * 0.18, r * 0.72, std::max(2.2, r * 0.1), blue);
    Stroke(ctx, centre, hour, 0, r * 0.36, std::max(1.4, r * 0.045), ink);
    Disc(ctx, At(centre, hour, r * 0.42), std::max(3.0, r * 0.135), red);
    Disc(ctx, centre, std::max(1.6, r * 0.06), ink);
    if (!look.seconds) return;
    // The seconds run round the rim, pointing at the middle.
    const double second = Turn(SecondPart(t)), wide = std::max(2.6, r * 0.085);
    Shape(ctx, {Beside(centre, second, r * 0.95, -wide), Beside(centre, second, r * 0.95, wide),
                At(centre, second, r * 0.95 - wide * 1.9)}, yellow);
}

// The sky over the day: a colour at each of these hours, blended between.
Color SkyAt(double hour) {
    struct Hour { double at; Color sky; };
    static const std::array<Hour, 9> kDay = {{{0, Color(16, 22, 54)},
                                              {5, Color(28, 38, 88)},
                                              {6.5, Color(232, 142, 108)},
                                              {8, Color(118, 178, 232)},
                                              {13, Color(70, 152, 232)},
                                              {17, Color(108, 168, 226)},
                                              {19, Color(226, 120, 92)},
                                              {21, Color(38, 40, 92)},
                                              {24, Color(16, 22, 54)}}};
    for (size_t i = 1; i < kDay.size(); ++i) {
        if (hour > kDay[i].at) continue;
        const double part = (hour - kDay[i - 1].at) / (kDay[i].at - kDay[i - 1].at);
        return kDay[i - 1].sky.Blend(kDay[i].sky, static_cast<float>(part));
    }
    return kDay.back().sky;
}

void DrawDayAndNight(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t,
                     const GaugeClockLook& look) {
    const double hour = t.tm_hour + t.tm_min / 60.0;
    const bool day = hour >= 6 && hour < 18;
    const Color sky = SkyAt(hour);
    const Color white(255, 255, 255);
    const bool tiny = r < kSmallDial;
    // How light it is, 0 to 1: the ground under the horizon goes with it.
    const double light = std::clamp(std::cos((hour - 13) / 24 * 2 * kPi) * 0.8 + 0.5, 0.0, 1.0);
    Disc(ctx, centre, r, sky);
    if (light < 0.45) {
        // The stars, where they always are, fading in as it gets dark.
        const auto alpha = static_cast<uint8_t>(std::lround((0.45 - light) / 0.45 * 230));
        static const double kStars[][3] = {{-0.55, -0.5, 1.0}, {-0.2, -0.78, 0.7}, {0.32, -0.7, 0.9}, {0.66, -0.36, 1.0},
                                           {-0.75, -0.12, 0.7}, {0.12, -0.32, 0.6}, {-0.36, -0.2, 0.8}, {0.5, 0.06, 0.7},
                                           {0.8, 0.02, 0.6}, {-0.08, -0.55, 0.6}};
        for (const auto& star : kStars) {
            Disc(ctx, Point2Dd(centre.x + star[0] * r, centre.y + star[1] * r), std::max(0.6, r * 0.016 * star[2]),
                 white.WithAlpha(alpha));
        }
    }
    // The sun from the left at six over the top at noon to the right at
    // eighteen; the moon the same way through the night.
    const double way = day ? (hour - 6) / 12 : (hour >= 18 ? hour - 18 : hour + 6) / 12;
    const double angle = kPi + way * kPi;
    const Point2Dd body(centre.x + std::cos(angle) * r * 0.62, centre.y + r * 0.3 + std::sin(angle) * r * 0.86);
    const double size = std::max(3.0, r * 0.15);
    ctx->PushState();
    ctx->ClearPath();
    ctx->Circle(centre.x, centre.y, r);
    ctx->ClipPath();
    if (day) {
        Disc(ctx, body, size * 1.7, Color(255, 236, 160, 60));
        Disc(ctx, body, size, Color(255, 214, 74));
    } else {
        Disc(ctx, body, size, Color(244, 240, 220));
        Disc(ctx, Point2Dd(body.x + size * 0.42, body.y - size * 0.22), size * 0.82, sky);
    }
    // Two hills under the horizon.
    const Color distant(static_cast<uint8_t>(30 + light * 70), static_cast<uint8_t>(48 + light * 112), static_cast<uint8_t>(66 + light * 44));
    const Color fore(static_cast<uint8_t>(18 + light * 48), static_cast<uint8_t>(34 + light * 104), static_cast<uint8_t>(46 + light * 26));
    Disc(ctx, Point2Dd(centre.x + r * 0.55, centre.y + r * 1.5), r * 1.12, distant);
    Disc(ctx, Point2Dd(centre.x - r * 0.45, centre.y + r * 1.62), r * 1.12, fore);
    ctx->PopState();
    Ring(ctx, centre, r - r * 0.02, std::max(1.0, r * 0.04), white.WithAlpha(210));
    for (int i = 0; i < 12; ++i) {
        if (tiny && i % 3 != 0) continue;
        Disc(ctx, At(centre, Turn(i / 12.0), r * 0.86), std::max(1.0, r * (i % 3 == 0 ? 0.032 : 0.018)), white);
    }
    // White hands with a soft edge, so they stand out from the sun as well.
    const auto hand = [&](double part, double length, double width) {
        Stroke(ctx, centre, Turn(part), 0, length, width + std::max(1.0, r * 0.03), Color(10, 16, 40, 90), LineCap::Round);
        Stroke(ctx, centre, Turn(part), 0, length, width, white, LineCap::Round);
    };
    hand(HourPart(t), r * 0.46, std::max(2.4, r * 0.075));
    hand(MinutePart(t, look.seconds), r * 0.72, std::max(1.6, r * 0.045));
    if (look.seconds) Stroke(ctx, centre, Turn(SecondPart(t)), 0, r * 0.8, std::max(0.8, r * 0.015), Color(255, 214, 74));
    Disc(ctx, centre, std::max(1.8, r * 0.05), white);
}

void DrawRings(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t, const GaugeClockLook& look) {
    // Three colours told apart without red or green too.
    const bool dark = look.darkLook;
    const Color fill[] = {dark ? Color(51, 140, 237) : Color(37, 125, 224),
                          dark ? Color(0, 168, 136) : Color(0, 184, 148),
                          dark ? Color(231, 102, 36) : Color(244, 114, 48)};
    const double part[] = {HourPart(t), MinutePart(t, look.seconds), SecondPart(t)};
    const GaugeClockFigures figures = GetGaugeClockFigures(t, look.hours);
    const std::string time = figures.hours + ":" + figures.minutes;
    const int rings = look.seconds ? 3 : 2;
    double width = r * 0.11;
    // What is left inside takes the time; where that would be too small to
    // read, the rings take the room themselves.
    ctx->SetFontFamily("Sans");
    ctx->SetFontWeight(FontWeight::Bold);
    double inside = r - rings * width * 1.35;
    const bool written = FitFont(ctx, time, Size2Dd(inside * 1.5, inside)) >= kReadableFont;
    if (!written) width = r * (look.seconds ? 0.21 : 0.28);
    for (int i = 0; i < rings; ++i) {
        const double radius = r - width / 2 - i * width * 1.35;
        Ring(ctx, centre, radius, width, look.track);
        if (part[i] <= 0) continue;
        ctx->SetStrokePaint(fill[i]);
        ctx->SetStrokeWidth(width);
        ctx->SetLineCap(LineCap::Round);
        ctx->DrawArc(centre.x, centre.y, radius, Turn(0), Turn(part[i]));
    }
    if (!written) return;
    ctx->SetFontWeight(FontWeight::Bold);
    FitFont(ctx, time, Size2Dd(inside * 1.5, inside));
    Centred(ctx, time, centre, look.hands);
    if (figures.half.empty()) return;
    ctx->SetFontWeight(FontWeight::Normal);
    if (FitFont(ctx, figures.half, Size2Dd(inside * 0.6, inside * 0.32)) < kReadableFont) return;
    Centred(ctx, figures.half, Point2Dd(centre.x, centre.y + inside * 0.55), look.ticks);
}

// ===== THE LINES OF FIGURES =====

void DrawDigital(IRenderContext* ctx, const Rect2Dd& box, const std::tm& t, const GaugeClockLook& look) {
    const GaugeClockFigures figures = GetGaugeClockFigures(t, look.hours);
    // Two tiles as large as they go, the gap between them for the two dots,
    // the minute so far as a line under them.
    const double under = look.seconds ? 0.16 : 0.0;
    const double tile = std::min(box.width / 2.24, box.height / (1 + under));
    const double gap = tile * 0.24, bar = look.seconds ? std::max(2.0, tile * 0.035) : 0.0;
    const double space = look.seconds ? tile * 0.125 : 0.0;
    const double left = box.x + (box.width - 2 * tile - gap) / 2;
    const double top = box.y + (box.height - tile - space - bar) / 2;
    const Color ground = look.darkLook ? Color(52, 54, 60) : Color(44, 48, 56);
    const Color ink(246, 247, 249);
    ctx->SetFontFamily("Sans");
    ctx->SetFontWeight(FontWeight::Bold);
    for (int i = 0; i < 2; ++i) {
        const Rect2Dd at(left + i * (tile + gap), top, tile, tile);
        ctx->SetFillPaint(ground);
        ctx->FillRoundedRectangle(at, tile * 0.1);
        FitFont(ctx, "00", Size2Dd(tile * 0.78, tile * 0.95));
        const Point2Dd middle(at.x + tile / 2, at.y + tile / 2);
        Centred(ctx, i == 0 ? figures.hours : figures.minutes, middle, ink);
        // The line a tile turns over at.
        const double fold = tile < kSmallDial ? 1 : 2;
        ctx->SetFillPaint(tile < kSmallDial ? ground : look.background);
        ctx->FillRectangle(Rect2Dd(at.x, std::round(middle.y) - fold / 2, tile, fold));
        if (i == 0 && !figures.half.empty() &&
            FitFont(ctx, figures.half, Size2Dd(tile * 0.3, tile * 0.15)) >= kReadableFont) {
            Centred(ctx, figures.half, Point2Dd(at.x + tile * 0.2, at.y + tile * 0.12), ink);
        }
    }
    for (const double y : {0.36, 0.64}) {
        Disc(ctx, Point2Dd(left + tile + gap / 2, top + tile * y), std::max(1.0, tile * 0.045), look.ticks);
    }
    if (!look.seconds) return;
    const double line = top + tile + space, length = 2 * tile + gap;
    ctx->SetFillPaint(look.track);
    ctx->FillRoundedRectangle(Rect2Dd(left, line, length, bar), bar / 2);
    ctx->SetFillPaint(look.accent);
    ctx->FillRoundedRectangle(Rect2Dd(left, line, std::max(bar, length * std::min(1.0, t.tm_sec / 59.0)), bar), bar / 2);
}

// What a display of segments is made of.
struct SegmentDisplay {
    Color frame;            // round the ground; as the ground where there is none
    Color ground, foot;     // the ground at the top and at the foot
    Color lit, unlit;
    Color small;            // `lit` where a segment is hardly wider than a pixel
    double padding;         // round the figures, in digits' widths, the frame with it
};

// A clock radio: what is thin on black looks darker than it is, so small
// figures are a lighter red.
constexpr double kRadioPadding = 0.42, kLcdPadding = 0.62;
const SegmentDisplay kRadio = {Color(20, 18, 20), Color(20, 18, 20), Color(20, 18, 20), Color(255, 72, 46),
                               Color(52, 26, 26), Color(255, 158, 130), kRadioPadding};
// A watch's liquid crystals: dark on a grey green that is lit from the front.
const SegmentDisplay kLcd = {Color(66, 70, 78), Color(212, 220, 200), Color(190, 200, 178), Color(26, 32, 30),
                             Color(26, 32, 30, 14), Color(14, 18, 18), kLcdPadding};

// Which segments a digit lights; a: top, b: upper right, c: lower right,
// d: foot, e: lower left, f: upper left, g: middle. -1 is a place left dark.
int SegmentsOf(int digit) {
    static const int kLit[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    return digit >= 0 && digit <= 9 ? kLit[digit] : 0;
}

int DigitOf(char c) { return c >= '0' && c <= '9' ? c - '0' : -1; }

// One seven-segment digit, `width` wide, its top left at (x, y).
void SegmentDigit(IRenderContext* ctx, double x, double y, double width, int digit, const Color& lit, const Color& unlit) {
    const int bits = SegmentsOf(digit);
    const double height = width * 1.8, half = width * 0.1, space = width * 0.03;
    const double left = x + half, right = x + width - half;
    const double head = y + half, foot = y + height - half, middle = y + height / 2;
    // A segment between two points, pointed at both ends; they lean to the
    // right, as a clock radio's do.
    const auto lean = [&](double px, double py) { return Point2Dd(px + (y + height / 2 - py) * 0.09, py); };
    const auto segment = [&](int bit, double x1, double y1, double x2, double y2) {
        const bool on = (bits >> bit) & 1;
        if (!on && unlit.a == 0) return;
        const bool lying = y1 == y2;
        std::vector<Point2Dd> points;
        if (lying) {
            x1 += space;
            x2 -= space;
            points = {lean(x1, y1), lean(x1 + half, y1 - half), lean(x2 - half, y1 - half),
                      lean(x2, y1), lean(x2 - half, y1 + half), lean(x1 + half, y1 + half)};
        } else {
            y1 += space;
            y2 -= space;
            points = {lean(x1, y1), lean(x1 + half, y1 + half), lean(x1 + half, y2 - half),
                      lean(x1, y2), lean(x1 - half, y2 - half), lean(x1 - half, y1 + half)};
        }
        Shape(ctx, points, on ? lit : unlit);
    };
    segment(0, left, head, right, head);
    segment(1, right, head, right, middle);
    segment(2, right, middle, right, foot);
    segment(3, left, foot, right, foot);
    segment(4, left, middle, left, foot);
    segment(5, left, head, left, middle);
    segment(6, left, middle, right, middle);
}

// The same where a segment is about a pixel: upright, on whole pixels, the
// segments joined, so that none of them is a blur of two halves.
void SmallSegmentDigit(IRenderContext* ctx, double x, double y, double width, double height, double line, int digit,
                       const Color& lit) {
    const int bits = SegmentsOf(digit);
    const double right = x + width - line, foot = y + height - line, middle = y + std::floor((height - line) / 2);
    ctx->SetFillPaint(lit);
    const auto segment = [&](int bit, double left, double top, double w, double h) {
        if ((bits >> bit) & 1) ctx->FillRectangle(Rect2Dd(left, top, w, h));
    };
    segment(0, x, y, width, line);
    segment(1, right, y, line, middle + line - y);
    segment(2, right, middle, line, y + height - middle);
    segment(3, x, foot, width, line);
    segment(4, x, middle, line, y + height - middle);
    segment(5, x, y, line, middle + line - y);
    segment(6, x, middle, width, line);
}

// The segments' display in units of a digit's width.
constexpr double kSegGap = 0.24;       // between two digits
constexpr double kSegColon = 0.56;     // from the hours to the minutes
constexpr double kSegSide = 1.3;       // the seconds and AM / PM beside the minutes
constexpr double kSmallDigit = 9;      // the width under which a digit is drawn on whole pixels

double SegmentUnits(bool side, double padding) {
    return 4 + 2 * kSegGap + kSegColon + 2 * padding + (side ? kSegSide : 0);
}

void SegmentPanel(IRenderContext* ctx, const Rect2Dd& panel, double corner, double frame, const SegmentDisplay& display) {
    ctx->SetFillPaint(display.frame);
    ctx->FillRoundedRectangle(panel, corner);
    if (display.frame == display.ground) return;
    const Rect2Dd glass(panel.x + frame, panel.y + frame, panel.width - 2 * frame, panel.height - 2 * frame);
    ctx->SetFillPaint(ctx->CreateLinearGradientPattern(glass.x, glass.y, glass.x, glass.y + glass.height,
                                                       {{0.0f, display.ground}, {1.0f, display.foot}}));
    ctx->FillRoundedRectangle(glass, std::max(0.0, corner - frame));
}

// A display of 50 pixels or so, on a bar at the screen's edge: every
// measure in whole pixels, the digits as large as that leaves them.
void DrawSmallSegments(IRenderContext* ctx, const Rect2Dd& box, const std::tm& t, const GaugeClockFigures& figures,
                       bool seconds, const SegmentDisplay& display) {
    const double frame = display.frame == display.ground ? 0 : 1;
    const double padding = 2 + frame, colon = 4;
    // PM is a dot, as on a clock radio: the two letters would be a smudge.
    const bool halves = !figures.half.empty();
    double digit = kSmallDigit + 1, gap = 0, little = 0, side = 0, width = 0, height = 0;
    do {
        digit -= 1;
        gap = digit > 6 ? 2 : 1;
        little = seconds ? std::max(3.0, std::floor(digit * 0.5)) : halves ? 2.0 : 0.0;
        side = seconds ? gap + 2 * little + 1 : halves ? gap + little : 0;
        width = 2 * padding + 4 * digit + 2 * gap + colon + side;
        height = std::round(digit * 1.8) + 2 * padding;
    } while (digit > 3 && (width > box.width || height > box.height));
    const double high = std::round(digit * 1.8), line = digit >= 8 ? 2 : 1;
    // A pixel left over parts the seconds from the minutes.
    const double apart = side && width < box.width ? 1 : 0;
    width += apart;
    const Rect2Dd panel(std::round(box.x + (box.width - width) / 2), std::round(box.y + (box.height - height) / 2),
                        width, height);
    SegmentPanel(ctx, panel, 2, frame, display);
    double x = panel.x + padding;
    const double y = panel.y + padding;
    const std::string hours = figures.hours.size() < 2 ? " " + figures.hours : figures.hours;
    SmallSegmentDigit(ctx, x, y, digit, high, line, DigitOf(hours[0]), display.small);
    x += digit + gap;
    SmallSegmentDigit(ctx, x, y, digit, high, line, DigitOf(hours[1]), display.small);
    x += digit;
    const double dot = 2;
    for (const double at : {0.3, 0.7}) {
        ctx->FillRectangle(Rect2Dd(x + (colon - dot) / 2, y + std::round((high - dot) * at), dot, dot));
    }
    x += colon;
    SmallSegmentDigit(ctx, x, y, digit, high, line, DigitOf(figures.minutes[0]), display.small);
    x += digit + gap;
    SmallSegmentDigit(ctx, x, y, digit, high, line, DigitOf(figures.minutes[1]), display.small);
    x += digit + gap + apart;
    if (halves && t.tm_hour >= 12) ctx->FillRectangle(Rect2Dd(x, y, dot, dot));
    if (!seconds) return;
    const double low = little == 3 ? 5 : std::round(little * 1.8);
    SmallSegmentDigit(ctx, x, y + high - low, little, low, 1, DigitOf(figures.seconds[0]), display.small);
    SmallSegmentDigit(ctx, x + little + 1, y + high - low, little, low, 1, DigitOf(figures.seconds[1]), display.small);
}

void DrawSevenSegments(IRenderContext* ctx, const Rect2Dd& box, const std::tm& t, const GaugeClockLook& look,
                       const SegmentDisplay& display) {
    const GaugeClockFigures figures = GetGaugeClockFigures(t, look.hours);
    const bool side = look.seconds || !figures.half.empty();
    const double high = 1.8 + 2 * display.padding, wide = SegmentUnits(side, display.padding);
    const double unit = std::min(box.width / wide, box.height / high);
    if (unit < kSmallDigit) {
        DrawSmallSegments(ctx, box, t, figures, look.seconds, display);
        return;
    }
    const double width = unit * wide, height = unit * high;
    const Rect2Dd panel(box.x + (box.width - width) / 2, box.y + (box.height - height) / 2, width, height);
    SegmentPanel(ctx, panel, unit * 0.3, std::max(1.0, unit * 0.14), display);
    // Between the two sizes the figures go from the one colour to the other.
    const auto thin = static_cast<float>(std::clamp((2 * kSmallDigit - unit) / kSmallDigit, 0.0, 1.0));
    const Color lit = display.lit.Blend(display.small, thin);
    double x = panel.x + unit * display.padding;
    const double y = panel.y + unit * display.padding;
    const std::string hours = figures.hours.size() < 2 ? " " + figures.hours : figures.hours;
    const auto digit = [&](char c, double size, double top) {
        SegmentDigit(ctx, x, top, size, DigitOf(c), lit, display.unlit);
    };
    digit(hours[0], unit, y);
    x += unit * (1 + kSegGap);
    digit(hours[1], unit, y);
    for (const double at : {0.6, 1.2}) {
        Disc(ctx, Point2Dd(x + unit * (1 + kSegColon / 2) + (0.9 - at) * unit * 0.09, y + unit * at), unit * 0.1, lit);
    }
    x += unit * (1 + kSegColon);
    digit(figures.minutes[0], unit, y);
    x += unit * (1 + kSegGap);
    digit(figures.minutes[1], unit, y);
    if (!side) return;
    // The seconds small at the foot, AM or PM over them.
    x += unit * 1.32;
    const double little = unit * 0.42;
    if (look.seconds) {
        const double left = x;
        digit(figures.seconds[0], little, y + unit * 1.8 - little * 1.8);
        x += little * 1.3;
        digit(figures.seconds[1], little, y + unit * 1.8 - little * 1.8);
        x = left;
    }
    if (figures.half.empty()) return;
    ctx->SetFontFamily("Sans");
    ctx->SetFontWeight(FontWeight::Bold);
    if (FitFont(ctx, figures.half, Size2Dd(unit * 1.0, unit * 0.62)) < 5) return;
    Centred(ctx, figures.half, Point2Dd(x + unit * 0.48, y + unit * 0.28), lit);
}

void DrawFigures(IRenderContext* ctx, const Rect2Dd& box, const std::tm& t, const GaugeClockLook& look) {
    const GaugeClockFigures figures = GetGaugeClockFigures(t, look.hours);
    const std::string time = figures.hours + ":" + figures.minutes + (look.seconds ? ":" + figures.seconds : "");
    ctx->SetFontFamily("Sans");
    ctx->SetFontWeight(FontWeight::Bold);
    // The same size whatever the digits are, so the text does not breathe:
    // measured with the widest, and AM or PM smaller beside it.
    std::string widest;
    for (const char c : time) widest += c >= '0' && c <= '9' ? '0' : c;
    constexpr double kHalf = 0.55, kApart = 0.3;   // of the time's font: AM / PM, the gap before it
    constexpr double kProbe = 40;
    ctx->SetFontSize(kProbe);
    const Size2Di size = ctx->GetTextLineDimensions(widest);
    double beside = 0;
    if (!figures.half.empty()) {
        ctx->SetFontSize(kProbe * kHalf);
        beside = ctx->GetTextLineWidth(figures.half) + kProbe * kApart;
    }
    if (size.width <= 0 || size.height <= 0) return;
    const double font = std::max(1.0, kProbe * std::min(box.width / (size.width + beside), box.height / size.height));
    ctx->SetFontSize(font);
    const double wide = ctx->GetTextLineWidth(time), all = wide + beside * font / kProbe;
    const double left = box.x + (box.width - all) / 2, middle = box.y + box.height / 2;
    Centred(ctx, time, Point2Dd(left + wide / 2, middle), look.hands);
    if (figures.half.empty()) return;
    ctx->SetFontSize(std::max(1.0, font * kHalf));
    Centred(ctx, figures.half, Point2Dd(left + all - ctx->GetTextLineWidth(figures.half) / 2.0, middle), look.ticks);
}

} // namespace

// ===== WHAT THERE IS =====

const std::vector<GaugeClockDesign>& GetGaugeClockDesigns() {
    static const std::vector<GaugeClockDesign> kAll = {
        GaugeClockDesign::Classic, GaugeClockDesign::Station, GaugeClockDesign::Minimal, GaugeClockDesign::Roman,
        GaugeClockDesign::Pilot, GaugeClockDesign::Bauhaus, GaugeClockDesign::DayAndNight, GaugeClockDesign::Rings,
        GaugeClockDesign::Digital, GaugeClockDesign::SevenSegments, GaugeClockDesign::Lcd, GaugeClockDesign::Figures};
    return kAll;
}

std::string GetGaugeClockDesignId(GaugeClockDesign design) {
    switch (design) {
        case GaugeClockDesign::Station: return "station";
        case GaugeClockDesign::Minimal: return "minimal";
        case GaugeClockDesign::Roman: return "roman";
        case GaugeClockDesign::Pilot: return "pilot";
        case GaugeClockDesign::Bauhaus: return "bauhaus";
        case GaugeClockDesign::DayAndNight: return "daynight";
        case GaugeClockDesign::Rings: return "rings";
        case GaugeClockDesign::Digital: return "digital";
        case GaugeClockDesign::SevenSegments: return "segments";
        case GaugeClockDesign::Lcd: return "lcd";
        case GaugeClockDesign::Figures: return "figures";
        case GaugeClockDesign::Classic: break;
    }
    return "classic";
}

bool GetGaugeClockDesignById(const std::string& id, GaugeClockDesign& design) {
    for (const GaugeClockDesign one : GetGaugeClockDesigns()) {
        if (GetGaugeClockDesignId(one) != id) continue;
        design = one;
        return true;
    }
    return false;
}

std::string GetGaugeClockDesignName(GaugeClockDesign design) {
    switch (design) {
        case GaugeClockDesign::Station: return TrC("clock design", "Station clock");
        case GaugeClockDesign::Minimal: return TrC("clock design", "Minimal");
        case GaugeClockDesign::Roman: return TrC("clock design", "Roman numerals");
        case GaugeClockDesign::Pilot: return TrC("clock design", "Pilot's watch");
        case GaugeClockDesign::Bauhaus: return TrC("clock design", "Bauhaus");
        case GaugeClockDesign::DayAndNight: return TrC("clock design", "Day and night");
        case GaugeClockDesign::Rings: return TrC("clock design", "Rings");
        case GaugeClockDesign::Digital: return TrC("clock design", "Digital");
        case GaugeClockDesign::SevenSegments: return TrC("clock design", "Clock radio");
        case GaugeClockDesign::Lcd: return TrC("clock design", "LCD watch");
        case GaugeClockDesign::Figures: return TrC("clock design", "Plain figures");
        case GaugeClockDesign::Classic: break;
    }
    return TrC("clock design", "Classic");
}

bool IsGaugeClockDial(GaugeClockDesign design) {
    return design != GaugeClockDesign::Digital && design != GaugeClockDesign::SevenSegments &&
           design != GaugeClockDesign::Lcd && design != GaugeClockDesign::Figures;
}

bool HasGaugeClockSeconds(GaugeClockDesign design) { return design != GaugeClockDesign::Roman; }

bool HasGaugeClockFigures(GaugeClockDesign design) {
    return design == GaugeClockDesign::Rings || !IsGaugeClockDial(design);
}

float GetGaugeClockHeight(GaugeClockDesign design, float width, bool seconds) {
    const auto segments = [width](double padding) {
        return std::ceil(static_cast<float>(width / SegmentUnits(false, padding) * (1.8 + 2 * padding)));
    };
    switch (design) {
        case GaugeClockDesign::Digital: return std::ceil(width / 2.24f * (seconds ? 1.16f : 1.0f));
        case GaugeClockDesign::SevenSegments: return segments(kRadioPadding);
        case GaugeClockDesign::Lcd: return segments(kLcdPadding);
        case GaugeClockDesign::Figures: return std::ceil(width * 0.42f);
        default: return width;
    }
}

GaugeClockFigures GetGaugeClockFigures(const std::tm& time, GaugeClockHours hours) {
    GaugeClockFigures figures;
    figures.minutes = TwoDigits(time.tm_min);
    figures.seconds = TwoDigits(time.tm_sec);
    const UltraLocalisation::LocaleFormats formats = UltraLocalisation::CurrentFormats();
    const bool twelve = hours == GaugeClockHours::Twelve ||
                        (hours == GaugeClockHours::AsRegion && TwelveHours(formats.shortTime));
    if (twelve) {
        figures.hours = std::to_string(time.tm_hour % 12 == 0 ? 12 : time.tm_hour % 12);
        figures.half = time.tm_hour < 12 ? formats.am : formats.pm;
        if (figures.half.empty()) figures.half = time.tm_hour < 12 ? "AM" : "PM";
    } else {
        figures.hours = TwoDigits(time.tm_hour);
    }
    return figures;
}

std::string FormatGaugeClockTime(const std::tm& time, GaugeClockHours hours, bool seconds) {
    const GaugeClockFigures figures = GetGaugeClockFigures(time, hours);
    std::string text = figures.hours + ":" + figures.minutes;
    if (seconds) text += ":" + figures.seconds;
    if (!figures.half.empty()) text += " " + figures.half;
    return text;
}

void DrawGaugeClock(IRenderContext* ctx, GaugeClockDesign design, const Rect2Dd& box, const std::tm& time,
                    const GaugeClockLook& look) {
    if (!ctx || box.width <= 0 || box.height <= 0) return;
    const Point2Dd centre(box.x + box.width / 2, box.y + box.height / 2);
    const double r = std::min(box.width, box.height) / 2;
    if (r < 6) return;
    ctx->PushState();
    switch (design) {
        case GaugeClockDesign::Classic: break;
        case GaugeClockDesign::Station: DrawStation(ctx, centre, r, time, look); break;
        case GaugeClockDesign::Minimal: DrawMinimal(ctx, centre, r, time, look); break;
        case GaugeClockDesign::Roman: DrawRoman(ctx, centre, r, time); break;
        case GaugeClockDesign::Pilot: DrawPilot(ctx, centre, r, time, look); break;
        case GaugeClockDesign::Bauhaus: DrawBauhaus(ctx, centre, r, time, look); break;
        case GaugeClockDesign::DayAndNight: DrawDayAndNight(ctx, centre, r, time, look); break;
        case GaugeClockDesign::Rings: DrawRings(ctx, centre, r, time, look); break;
        case GaugeClockDesign::Digital: DrawDigital(ctx, box, time, look); break;
        case GaugeClockDesign::SevenSegments: DrawSevenSegments(ctx, box, time, look, kRadio); break;
        case GaugeClockDesign::Lcd: DrawSevenSegments(ctx, box, time, look, kLcd); break;
        case GaugeClockDesign::Figures: DrawFigures(ctx, box, time, look); break;
    }
    ctx->PopState();
}

} // namespace UltraCanvas
