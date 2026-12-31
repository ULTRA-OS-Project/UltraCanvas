// core/UltraCanvasScrollbarPainter.cpp
// The one scrollbar: its colours from the theme, its place, its drawing.
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#include "UltraCanvasScrollbarPainter.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasUIElement.h"

#include <algorithm>
#include <cmath>

namespace UltraCanvas {

// ===== THE STYLE =====

    namespace {
        // The recipe (ScrollbarStyle::FromTheme), as alpha: 12 %, 78 %, 67 %
        // and 86 %. Checked in every look by Tests/ScrollbarShapeTest.cpp:
        // the thumb reaches 3:1 on its track.
        constexpr uint8_t kTrackAlpha = 30;
        constexpr uint8_t kThumbAlpha = 200;
        constexpr uint8_t kPointedAlpha = 170;
        constexpr uint8_t kHeldAlpha = 220;

        constexpr unsigned int kShownAfterMoveMs = 1000;

        void TakeColours(ScrollbarStyle& s, const UltraCanvasTheme& theme) {
            const ThemeRoles& r = theme.roles;
            s.trackColor = theme.Role("scrollbar.track", r.ink.WithAlpha(kTrackAlpha));
            s.trackHoverColor = s.trackColor;
            s.trackBorderColor = r.line;
            if (theme.HasRole("scrollbar.thumb")) {
                // A design's own thumb, stronger toward the ink as it is used
                s.thumbColor = theme.Role("scrollbar.thumb", r.inkMuted);
                s.thumbHoverColor = s.thumbColor.Blend(r.ink, 0.35f);
                s.thumbPressedColor = s.thumbColor.Blend(r.ink, 0.6f);
            } else {
                s.thumbColor = r.inkMuted.WithAlpha(kThumbAlpha);
                s.thumbHoverColor = r.ink.WithAlpha(kPointedAlpha);
                s.thumbPressedColor = r.ink.WithAlpha(kHeldAlpha);
            }
            s.thumbBorderColor = r.lineStrong;
            s.arrowColor = r.inkMuted;
            s.arrowHoverColor = r.ink;
            s.arrowPressedColor = r.ink;
            s.arrowBackgroundColor = s.trackColor;
            s.arrowBackgroundHoverColor = r.ink.WithAlpha(2 * kTrackAlpha);
        }
    }

    ScrollbarStyle::ScrollbarStyle() {
        TakeColours(*this, UltraCanvasTheme::Current());
    }

    ThemeScrollbar ScrollbarStyle::Shape() const {
        ThemeScrollbar shape = ownShape ? *ownShape : UltraCanvasTheme::Current().shape.scrollbar;
        if (trackSize > 0) {
            // As wide as stated, the thumb as wide as the track, and there
            // while there is something to scroll.
            shape.thumb = trackSize;
            shape.inset = 0;
            shape.alwaysShown = true;
        }
        if (thumbMinSize > 0) shape.minThumb = thumbMinSize;
        return shape;
    }

    int ScrollbarStyle::Gutter() const { return Shape().Gutter(); }

    ScrollbarStyle ScrollbarStyle::WithShape(const ThemeScrollbar& stated) const {
        ScrollbarStyle s = *this;
        s.ownShape = stated;
        return s;
    }

    ScrollbarStyle ScrollbarStyle::FromTheme(const UltraCanvasTheme& theme, const ScrollbarStyle& base) {
        ScrollbarStyle s = base;
        TakeColours(s, theme);
        return s;
    }

    ScrollbarStyle ScrollbarStyle::Classic() {
        ScrollbarStyle s;
        s.trackSize = 16;
        s.thumbMinSize = 20;
        s.thumbCornerRadius = 0;
        s.trackCornerRadius = 0;
        s.arrowButtonSize = 17;
        s.showTrackBorder = true;
        s.showThumbBorder = true;
        return s;
    }

// ===== APPLICATION-WIDE DEFAULT SCROLLBAR STYLE =====
    namespace {
        std::optional<ScrollbarStyle>& DefaultStyle() {
            static std::optional<ScrollbarStyle> style;
            return style;
        }
    }

    void SetDefaultScrollbarStyle(const ScrollbarStyle& style) { DefaultStyle() = style; }
    void ClearDefaultScrollbarStyle() { DefaultStyle().reset(); }
    bool HasDefaultScrollbarStyle() { return DefaultStyle().has_value(); }
    ScrollbarStyle GetDefaultScrollbarStyleOr(const ScrollbarStyle& fallback) { return DefaultStyle().value_or(fallback); }

// ===== THE PLACE =====

    Rect2Dd ScrollbarPainter::Strip(const Rect2Dd& area, const ScrollbarStyle& style, bool horizontal, bool bothBars) {
        const double gutter = style.Gutter();
        const double room = bothBars ? gutter : 0.0;
        return horizontal
                ? Rect2Dd(area.x, area.y + area.height - gutter, std::max(0.0, area.width - room), gutter)
                : Rect2Dd(area.x + area.width - gutter, area.y, gutter, std::max(0.0, area.height - room));
    }

    ScrollbarGeometry ScrollbarPainter::Layout(const ScrollbarStyle& style, const Rect2Dd& strip, bool horizontal,
                                               double view, double content, double offset) {
        ScrollbarGeometry bar;
        bar.horizontal = horizontal;
        bar.strip = strip;
        const ThemeScrollbar shape = style.Shape();
        const double across = horizontal ? strip.height : strip.width;
        const double along = horizontal ? strip.width : strip.height;
        // In the middle of a strip wider than the gutter, and never wider
        // than a narrow one; a bar without a distance to the edge fills it.
        const double thick = shape.inset > 0 ? std::min<double>(shape.thumb, across) : across;
        const double inset = std::min<double>(shape.inset, along / 2.0);
        const double length = std::max(0.0, along - 2.0 * inset);
        const double side = (across - thick) / 2.0;
        auto part = [&](double start, double size) {
            return horizontal ? Rect2Dd(strip.x + inset + start, strip.y + side, size, thick)
                              : Rect2Dd(strip.x + side, strip.y + inset + start, thick, size);
        };
        bar.track = part(0.0, length);
        bar.maxOffset = std::max(0.0, content - view);
        bar.offset = std::clamp(offset, 0.0, bar.maxOffset);
        bar.page = std::max(0.0, view) * style.pageScrollRatio / 100.0;
        bar.active = bar.maxOffset > 0.0 && length > 0.0 && thick > 0.0;
        if (!bar.active) {
            bar.thumb = bar.track;     // nothing to scroll: the thumb is the whole track
            return bar;
        }
        const double thumb = std::min(length, std::max<double>(shape.minThumb, length * std::max(0.0, view) / content));
        bar.travel = length - thumb;
        bar.thumb = part(bar.travel * bar.offset / bar.maxOffset, thumb);
        return bar;
    }

    ScrollbarPart ScrollbarPainter::PartAt(const ScrollbarGeometry& bar, const Point2Dd& p) {
        const Rect2Dd& s = bar.strip;
        if (!bar.active || p.x < s.x || p.x >= s.x + s.width || p.y < s.y || p.y >= s.y + s.height) return ScrollbarPart::Outside;
        const double at = bar.horizontal ? p.x : p.y;
        const double start = bar.horizontal ? bar.thumb.x : bar.thumb.y;
        const double size = bar.horizontal ? bar.thumb.width : bar.thumb.height;
        if (at < start) return ScrollbarPart::TrackBefore;
        return at > start + size ? ScrollbarPart::TrackAfter : ScrollbarPart::Thumb;
    }

    double ScrollbarPainter::OffsetForThumb(const ScrollbarGeometry& bar, double lead) {
        if (bar.travel <= 0.0) return 0.0;
        const double start = bar.horizontal ? bar.track.x : bar.track.y;
        return std::clamp(lead - start, 0.0, bar.travel) / bar.travel * bar.maxOffset;
    }

// ===== THE DRAWING =====

    namespace {
        // The rectangle moved onto whole device pixels, at least one of them
        // wide: at 125 % a bar 2 px off the edge would start in the middle of
        // one and have soft edges.
        Rect2Dd OnDevicePixels(IRenderContext* ctx, const Rect2Dd& r) {
            const double scale = std::max(0.01, static_cast<double>(ctx->GetDeviceScale()));
            const Point2Dd from = ctx->UserToDevice(Point2Dd(r.x, r.y));
            const Point2Dd to = ctx->UserToDevice(Point2Dd(r.x + r.width, r.y + r.height));
            const Point2Dd size(std::max(1.0, std::round((to.x - from.x) * scale)),
                                std::max(1.0, std::round((to.y - from.y) * scale)));
            const Point2Dd at(std::round(from.x * scale), std::round(from.y * scale));
            const Point2Dd a = ctx->DeviceToUser(Point2Dd(at.x / scale, at.y / scale));
            const Point2Dd b = ctx->DeviceToUser(Point2Dd((at.x + size.x) / scale, (at.y + size.y) / scale));
            return Rect2Dd(a.x, a.y, b.x - a.x, b.y - a.y);
        }

        double EndRadius(const Rect2Dd& r, int stated, bool round) {
            const double half = std::min(r.width, r.height) / 2.0;
            if (stated >= 0) return std::min<double>(stated, half);
            return round ? half : 0.0;
        }

        void Fill(IRenderContext* ctx, const Rect2Dd& r, const Color& color, bool outlined, const Color& outline, double radius) {
            ctx->DrawFilledRectangle(r, color, outlined ? 1.0f : 0.0f, outlined ? outline : Colors::Transparent,
                                     static_cast<float>(radius));
        }
    }

    void ScrollbarPainter::DrawTrack(IRenderContext* ctx, const ScrollbarGeometry& bar, const ScrollbarStyle& style,
                                     ScrollbarLook look) {
        if (!ctx || bar.track.width <= 0.0 || bar.track.height <= 0.0) return;
        const Rect2Dd r = OnDevicePixels(ctx, bar.track);
        const int stated = style.trackCornerRadius >= 0 ? style.trackCornerRadius : style.thumbCornerRadius;
        Fill(ctx, r, look == ScrollbarLook::Rest ? style.trackColor : style.trackHoverColor,
             style.showTrackBorder, style.trackBorderColor, EndRadius(r, stated, style.Shape().round));
    }

    void ScrollbarPainter::DrawThumb(IRenderContext* ctx, const ScrollbarGeometry& bar, const ScrollbarStyle& style,
                                     ScrollbarLook look) {
        if (!ctx || bar.thumb.width <= 0.0 || bar.thumb.height <= 0.0) return;
        // A handle image (SVG/PNG) takes the thumb's place, in its own
        // proportions in the middle of it.
        const std::string& image = bar.horizontal && !style.thumbImagePathHorizontal.empty()
                                           ? style.thumbImagePathHorizontal : style.thumbImagePath;
        if (!image.empty()) {
            ctx->DrawImage(image, bar.thumb, ImageFitMode::Contain);
            return;
        }
        const Rect2Dd r = OnDevicePixels(ctx, bar.thumb);
        const Color& color = look == ScrollbarLook::Held ? style.thumbPressedColor
                           : look == ScrollbarLook::PointedAt ? style.thumbHoverColor : style.thumbColor;
        Fill(ctx, r, color, style.showThumbBorder, style.thumbBorderColor,
             EndRadius(r, style.thumbCornerRadius, style.Shape().round));
    }

    void ScrollbarPainter::Draw(IRenderContext* ctx, const ScrollbarGeometry& bar, const ScrollbarStyle& style,
                                ScrollbarLook look) {
        DrawTrack(ctx, bar, style, look);
        DrawThumb(ctx, bar, style, look);
    }

// ===== WHILE IT IS NEEDED =====

    ScrollbarPresence::~ScrollbarPresence() {
        if (timer == InvalidTimerId) return;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->StopTimer(timer);
    }

    bool ScrollbarPresence::Shown(const ScrollbarStyle& style, const UltraCanvasUIElement& view, UltraCanvasUIElement& redraw,
                                  double offset, bool held) {
        const bool changed = offsetKnown && offset != lastOffset;
        lastOffset = offset;
        offsetKnown = true;
        auto* app = UltraCanvasApplication::GetInstance();
        const bool always = style.Shape().alwaysShown;
        if ((changed || always) && timer != InvalidTimerId) {
            if (app) app->StopTimer(timer);
            timer = InvalidTimerId;
            moved = false;
        }
        if (always) return true;
        if (changed && app) {
            moved = true;
            timer = app->StartTimer(kShownAfterMoveMs, false, [this, &redraw](TimerId) {
                timer = InvalidTimerId;
                moved = false;
                redraw.RequestRedraw();
            });
        }
        return held || moved || view.IsPointerOver();
    }

// ===== A BAR OF AN ELEMENT THAT PAINTS ITSELF =====

    const ScrollbarGeometry& PaintedScrollbar::Layout(const ScrollbarStyle& style, const Rect2Dd& strip, bool horizontal,
                                                      double view, double content, double offset) {
        bar = ScrollbarPainter::Layout(style, strip, horizontal, view, content, offset);
        return bar;
    }

    void PaintedScrollbar::Hide() { bar = ScrollbarGeometry(); }

    void PaintedScrollbar::Draw(IRenderContext* ctx, const ScrollbarStyle& style, UltraCanvasUIElement& view) {
        drawn = bar.active && presence.Shown(style, view, view, bar.offset, held);
        if (!drawn) return;
        ScrollbarPainter::Draw(ctx, bar, style, held ? ScrollbarLook::Held : pointedAt ? ScrollbarLook::PointedAt : ScrollbarLook::Rest);
    }

    ScrollbarPart PaintedScrollbar::Press(const Point2Dd& point) {
        const ScrollbarPart part = ScrollbarPainter::PartAt(bar, point);
        if (part == ScrollbarPart::Thumb) {
            held = true;
            grab = Along(point) - (bar.horizontal ? bar.thumb.x : bar.thumb.y);
        }
        return part;
    }

    double PaintedScrollbar::OffsetAt(const Point2Dd& point) const {
        return ScrollbarPainter::OffsetForThumb(bar, Along(point) - grab);
    }

    bool PaintedScrollbar::PointAt(const Point2Dd& point) {
        const bool now = Contains(point);
        const bool changed = now != pointedAt;
        pointedAt = now;
        return changed;
    }

    bool PaintedScrollbar::PointerLeft() {
        const bool changed = pointedAt;
        pointedAt = false;
        return changed;
    }

    bool PaintedScrollbar::Release() {
        const bool was = held;
        held = false;
        return was;
    }

} // namespace UltraCanvas
