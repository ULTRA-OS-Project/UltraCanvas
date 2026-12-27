// Apps/UltraDesktop/ui/UltraDesktopClockFace.cpp
// The clock card's designs. See the header.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopClockFace.h"
#include "UltraDesktopPanelTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasRenderContext.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <numbers>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

constexpr double kPi = std::numbers::pi;
constexpr unsigned int kLookEveryMs = 200;   // a second hand that is never late by more

std::tm Now() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    return local;
}

// The angle of `part` of a turn, clockwise from the top.
double Turn(double part) { return part * 2 * kPi - kPi / 2; }

Point2Dd At(const Point2Dd& centre, double angle, double distance) {
    return Point2Dd(centre.x + std::cos(angle) * distance, centre.y + std::sin(angle) * distance);
}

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

// The font size at which `text` fills `room`, whichever of the two ends first.
void FitFont(IRenderContext* ctx, const std::string& text, const Size2Dd& room) {
    constexpr double kProbe = 40;
    ctx->SetFontSize(kProbe);
    const Size2Di size = ctx->GetTextLineDimensions(text);
    if (size.width <= 0 || size.height <= 0) return;
    ctx->SetFontSize(std::max(6.0, kProbe * std::min(room.width / size.width, room.height / size.height)));
}

void Centred(IRenderContext* ctx, const std::string& text, const Point2Dd& centre, const Color& color) {
    ctx->SetTextPaint(color);
    const double width = ctx->GetTextLineWidth(text);
    ctx->DrawText(text, Point2Dd(centre.x - width / 2, ctx->TextTopCentredOnCaps(Rect2Dd(0, centre.y, 0, 0))));
}

// Whether the desktop's formats write a time with AM and PM.
bool TwelveHours(const std::string& pattern) {
    bool quoted = false;
    for (const char c : pattern) {
        if (c == '\'') quoted = !quoted;
        else if (!quoted && (c == 'h' || c == 'K')) return true;
        else if (!quoted && (c == 'H' || c == 'k')) return false;
    }
    return false;
}

struct Digits {
    std::string hours, minutes, half;   // "2", "05", "PM"; `half` is "" with 24 hours
};

Digits DigitsOf(const std::tm& t) {
    const UltraLocalisation::LocaleFormats formats = UltraLocalisation::CurrentFormats();
    Digits digits;
    char two[8];
    std::snprintf(two, sizeof two, "%02d", t.tm_min);
    digits.minutes = two;
    if (TwelveHours(formats.shortTime)) {
        digits.hours = std::to_string(t.tm_hour % 12 == 0 ? 12 : t.tm_hour % 12);
        digits.half = t.tm_hour < 12 ? formats.am : formats.pm;
    } else {
        std::snprintf(two, sizeof two, "%02d", t.tm_hour);
        digits.hours = two;
    }
    return digits;
}

void DrawStation(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t) {
    // Black on white under both themes, as the lit dial on a platform is.
    const Color dial(252, 252, 252), ink(26, 26, 30), red(204, 32, 40);
    Disc(ctx, centre, r, dial);
    Ring(ctx, centre, r - r * 0.015, r * 0.03, Color(150, 154, 160));
    const double rim = r * 0.93;
    for (int i = 0; i < 60; ++i) {
        const bool hour = i % 5 == 0;
        Stroke(ctx, centre, Turn(i / 60.0), rim - r * (hour ? 0.22 : 0.07), rim, r * (hour ? 0.07 : 0.025), ink);
    }
    Stroke(ctx, centre, Turn((t.tm_hour % 12 + t.tm_min / 60.0) / 12), -r * 0.2, r * 0.56, r * 0.11, ink);
    Stroke(ctx, centre, Turn((t.tm_min + t.tm_sec / 60.0) / 60), -r * 0.2, r * 0.82, r * 0.08, ink);
    Stroke(ctx, centre, Turn(t.tm_sec / 60.0), -r * 0.26, r * 0.86, r * 0.025, red);
    Disc(ctx, centre, r * 0.05, red);
}

void DrawMinimal(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t) {
    const PanelPalette& colors = PanelColors();
    const double ring = r * 0.94;
    Ring(ctx, centre, ring, std::max(1.0, r * 0.012), colors.edge);
    for (int i = 0; i < 4; ++i) {
        Stroke(ctx, centre, Turn(i / 4.0), r * 0.74, r * 0.83, r * 0.025, colors.muted, LineCap::Round);
    }
    Stroke(ctx, centre, Turn((t.tm_hour % 12 + t.tm_min / 60.0) / 12), 0, r * 0.42, r * 0.075, colors.text,
           LineCap::Round);
    Stroke(ctx, centre, Turn((t.tm_min + t.tm_sec / 60.0) / 60), 0, r * 0.66, r * 0.045, colors.text, LineCap::Round);
    Disc(ctx, centre, r * 0.055, colors.text);
    Disc(ctx, centre, r * 0.022, colors.panel);
    Disc(ctx, At(centre, Turn(t.tm_sec / 60.0), ring), r * 0.055, colors.link);
}

void DrawRoman(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t) {
    // Ivory and brown under both themes: a clock on a wall.
    const Color dial(250, 245, 232), ink(62, 44, 32), brass(168, 128, 66);
    static const char* const numerals[] = {"XII", "I", "II", "III", "IIII", "V", "VI", "VII", "VIII", "IX", "X", "XI"};
    Disc(ctx, centre, r, dial);
    Ring(ctx, centre, r - r * 0.025, r * 0.05, brass);
    Ring(ctx, centre, r * 0.89, std::max(0.7, r * 0.008), ink);
    Ring(ctx, centre, r * 0.84, std::max(0.7, r * 0.008), ink);
    for (int i = 0; i < 60; ++i) {
        Stroke(ctx, centre, Turn(i / 60.0), r * 0.84, r * 0.89, r * (i % 5 == 0 ? 0.03 : 0.01), ink);
    }
    ctx->SetFontFamily("Serif");
    ctx->SetFontWeight(FontWeight::Normal);
    FitFont(ctx, "VIII", Size2Dd(r * 0.34, r * 0.24));
    for (int i = 0; i < 12; ++i) Centred(ctx, numerals[i], At(centre, Turn(i / 12.0), r * 0.68), ink);
    // Each hand a thin line with an open circle before its tip.
    const auto hand = [&](double part, double length, double width) {
        const double angle = Turn(part);
        const double eye = r * 0.05;
        Stroke(ctx, centre, angle, -r * 0.1, length - r * 0.2 - eye, width, ink, LineCap::Round);
        Ring(ctx, At(centre, angle, length - r * 0.2), eye, width * 0.8, ink);
        Stroke(ctx, centre, angle, length - r * 0.2 + eye, length, width, ink, LineCap::Round);
    };
    hand((t.tm_hour % 12 + t.tm_min / 60.0) / 12, r * 0.52, r * 0.035);
    hand(t.tm_min / 60.0, r * 0.8, r * 0.025);
    Disc(ctx, centre, r * 0.045, brass);
}

void DrawDigital(IRenderContext* ctx, double w, double h, const std::tm& t) {
    const PanelPalette& colors = PanelColors();
    const Digits digits = DigitsOf(t);
    // Two tiles as large as they go, the gap between them for the two dots.
    const double tile = std::min((w - 8) / 2.24, (h - 8) / 1.16);
    const double gap = tile * 0.24, bar = std::max(3.0, tile * 0.035), space = tile * 0.125;
    const double left = (w - 2 * tile - gap) / 2, top = (h - tile - space - bar) / 2;
    const Color ground = colors.light ? Color(44, 48, 56) : Color(52, 54, 60);
    const Color ink(246, 247, 249);
    ctx->SetFontFamily("Sans");
    ctx->SetFontWeight(FontWeight::Bold);
    for (int i = 0; i < 2; ++i) {
        const Rect2Dd at(left + i * (tile + gap), top, tile, tile);
        ctx->SetFillPaint(ground);
        ctx->FillRoundedRectangle(at, tile * 0.1);
        FitFont(ctx, "00", Size2Dd(tile * 0.78, tile * 0.95));
        const Point2Dd middle(at.x + tile / 2, at.y + tile / 2);
        Centred(ctx, i == 0 ? digits.hours : digits.minutes, middle, ink);
        // The line a tile turns over at.
        ctx->SetFillPaint(colors.panel);
        ctx->FillRectangle(Rect2Dd(at.x, std::round(middle.y) - 1, tile, 2));
        if (i == 0 && !digits.half.empty()) {
            FitFont(ctx, digits.half, Size2Dd(tile * 0.3, tile * 0.15));
            Centred(ctx, digits.half, Point2Dd(at.x + tile * 0.2, at.y + tile * 0.12), ink);
        }
    }
    for (const double y : {0.36, 0.64}) Disc(ctx, Point2Dd(w / 2, top + tile * y), tile * 0.045, colors.muted);
    // The minute so far.
    const double under = top + tile + space, length = 2 * tile + gap;
    ctx->SetFillPaint(colors.row);
    ctx->FillRoundedRectangle(Rect2Dd(left, under, length, bar), bar / 2);
    ctx->SetFillPaint(colors.link);
    ctx->FillRoundedRectangle(Rect2Dd(left, under, std::max(bar, length * t.tm_sec / 59.0), bar), bar / 2);
}

void DrawRings(IRenderContext* ctx, const Point2Dd& centre, double r, const std::tm& t) {
    const PanelPalette& colors = PanelColors();
    // The memory card's three colours, told apart without red or green too.
    const Color fill[] = {colors.light ? Color(37, 125, 224) : Color(51, 140, 237),
                          colors.light ? Color(0, 184, 148) : Color(0, 168, 136),
                          colors.light ? Color(244, 114, 48) : Color(231, 102, 36)};
    const double part[] = {(t.tm_hour % 12 + t.tm_min / 60.0) / 12, (t.tm_min + t.tm_sec / 60.0) / 60,
                           t.tm_sec / 60.0};
    const double width = r * 0.11;
    for (int i = 0; i < 3; ++i) {
        const double radius = r - width / 2 - i * width * 1.35;
        Ring(ctx, centre, radius, width, colors.row);
        if (part[i] <= 0) continue;
        ctx->SetStrokePaint(fill[i]);
        ctx->SetStrokeWidth(width);
        ctx->SetLineCap(LineCap::Round);
        ctx->DrawArc(centre.x, centre.y, radius, Turn(0), Turn(part[i]));
    }
    const Digits digits = DigitsOf(t);
    const std::string time = digits.hours + ":" + digits.minutes;
    const double inside = r - 3 * width * 1.35;
    ctx->SetFontFamily("Sans");
    ctx->SetFontWeight(FontWeight::Bold);
    FitFont(ctx, time, Size2Dd(inside * 1.5, inside));
    Centred(ctx, time, centre, colors.text);
    if (!digits.half.empty()) {
        ctx->SetFontWeight(FontWeight::Normal);
        FitFont(ctx, digits.half, Size2Dd(inside * 0.6, inside * 0.32));
        Centred(ctx, digits.half, Point2Dd(centre.x, centre.y + inside * 0.55), colors.muted);
    }
}

} // namespace

std::vector<std::pair<std::string, std::string>> ClockDesigns() {
    return {{"classic", TrC("clock design", "Classic")},   {"station", TrC("clock design", "Station clock")},
            {"minimal", TrC("clock design", "Minimal")},   {"roman", TrC("clock design", "Roman numerals")},
            {"digital", TrC("clock design", "Digital")},   {"rings", TrC("clock design", "Rings")}};
}

ClockFace::ClockFace(const std::string& id, const std::string& design, float width, float height)
    : UltraCanvasUIElement(id, 0, 0, width, height), design_(design) {
    layoutItem.SetFlexShrink(0.0f);
    if (auto* app = UltraCanvasApplication::GetInstance()) {
        timer_ = app->StartTimer(kLookEveryMs, /*periodic=*/true, [this](TimerId) {
            if (!IsVisible()) return;
            const std::tm now = Now();
            const int minute = now.tm_hour * 60 + now.tm_min;
            const int stamp = design_ == "roman" ? minute : minute * 60 + now.tm_sec;   // it has no seconds
            if (stamp == drawn_) return;
            drawn_ = stamp;
            RequestRedraw();
        });
    }
}

ClockFace::~ClockFace() {
    if (timer_ == InvalidTimerId) return;
    if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(timer_);
}

void ClockFace::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
    const double w = GetWidth(), h = GetHeight();
    const double r = std::min(w, h) / 2 - 4;
    if (r < 8) return;
    const std::tm t = Now();
    const Point2Dd centre(w / 2, h / 2);
    ctx->PushState();
    if (design_ == "station") DrawStation(ctx, centre, r, t);
    else if (design_ == "minimal") DrawMinimal(ctx, centre, r, t);
    else if (design_ == "roman") DrawRoman(ctx, centre, r, t);
    else if (design_ == "digital") DrawDigital(ctx, w, h, t);
    else DrawRings(ctx, centre, r, t);
    ctx->PopState();
}

} // namespace UltraDesktop
