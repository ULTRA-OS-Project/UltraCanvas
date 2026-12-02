// core/UltraCanvasWaveSeparator.cpp
// The S-curve between two groups on one bar. See the header.
//
// The whole element is first filled with the colour of the group after it;
// then the region on the near side of the curve is filled with the colour of
// the group before it. Two fills and one path, so there is never a seam
// between the separator and either neighbour whatever the pixel rounding.
// A strip the separator's negative margin lays over the group before it is
// left to that group, so a button's highlight there is not painted over.
// Version: 1.0.1
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "UltraCanvasWaveSeparator.h"
#include "UltraCanvasRenderContext.h"

#include <algorithm>

namespace UltraCanvas {

    UltraCanvasWaveSeparator::UltraCanvasWaveSeparator(const std::string& identifier,
                                                       bool isVerticalBar, float len)
        : UltraCanvasUIElement(identifier, 0, 0, 0, 0),
          verticalBar(isVerticalBar),
          length(len > 1.0f ? len : 1.0f),
          beforeColor(Color(74, 74, 74, 255)),
          afterColor(Color(20, 20, 20, 255)) {
        ApplySize();
    }

    void UltraCanvasWaveSeparator::ApplySize() {
        // Fixed along the bar's main axis; the cross axis is the container's
        // to stretch (align-items: stretch is what a bar uses).
        if (verticalBar) {
            size.height = CSSLayout::Dimension::Px(length);
            size.width  = CSSLayout::Dimension::Auto();
        } else {
            size.width  = CSSLayout::Dimension::Px(length);
            size.height = CSSLayout::Dimension::Auto();
        }
        layoutItem.SetFlexShrink(0.0f);
        layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        InvalidateLayout();
    }

    void UltraCanvasWaveSeparator::SetColors(const Color& before, const Color& after) {
        beforeColor = before;
        afterColor  = after;
        RequestRedraw();
    }

    void UltraCanvasWaveSeparator::SetFlipped(bool flip) {
        flipped = flip;
        RequestRedraw();
    }

    void UltraCanvasWaveSeparator::SetVerticalBar(bool vertical) {
        if (verticalBar == vertical) return;
        verticalBar = vertical;
        ApplySize();
        RequestRedraw();
    }

    void UltraCanvasWaveSeparator::SetLength(float px) {
        length = px > 1.0f ? px : 1.0f;
        ApplySize();
        RequestRedraw();
    }

    void UltraCanvasWaveSeparator::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
        const double w = GetWidth();
        const double h = GetHeight();
        if (w <= 0 || h <= 0) return;

        // Where a negative margin pulls the separator over the group before
        // it (a bar tucks its wave under the last button's inner margin), that
        // group is already painted there, in the near colour, with whatever
        // its button shows - a hover highlight, a pressed state. That strip
        // is the group's: only the sliver of the far colour the curve cuts
        // off in it is painted, never the near colour, which would cover the
        // highlight.
        const double mainLength = verticalBar ? h : w;
        const double lead = std::clamp(
                static_cast<double>(verticalBar ? -GetMarginTop() : -GetMarginLeft()), 0.0, mainLength);

        // The curve is a cubic whose control points sit halfway along the
        // main axis, on the two edges, which is the classic S; it enters and
        // leaves the neighbours at a tangent, so the transition has no corner
        // at either end. `nearSide` closes it around the group before the
        // separator, else around the group after it.
        const auto curveRegion = [&](bool nearSide) {
            ctx->ClearPath();
            if (verticalBar) {
                // Group above. The curve runs from one side edge at the top
                // to the other at the bottom.
                const double x0 = flipped ? w : 0.0;
                const double x1 = flipped ? 0.0 : w;
                ctx->MoveTo(x0, 0.0);
                ctx->BezierCurveTo(x0, h * 0.5, x1, h * 0.5, x1, h);
                if (nearSide) ctx->LineTo(x1, 0.0);
                else          ctx->LineTo(x0, h);
            } else {
                // Group to the left. The curve runs from one edge at the
                // left to the other at the right.
                const double y0 = flipped ? h : 0.0;
                const double y1 = flipped ? 0.0 : h;
                ctx->MoveTo(0.0, y0);
                ctx->BezierCurveTo(w * 0.5, y0, w * 0.5, y1, w, y1);
                if (nearSide) ctx->LineTo(0.0, y1);
                else          ctx->LineTo(w, y0);
            }
            ctx->ClosePath();
        };

        // Past the strip: the far group's colour under everything, then the
        // near group's up to the curve.
        if (lead < mainLength) {
            ctx->PushState();
            if (lead > 0.0)
                ctx->ClipRect(verticalBar ? Rect2Dd(0, lead, w, h - lead) : Rect2Dd(lead, 0, w - lead, h));
            ctx->SetFillPaint(afterColor);
            ctx->FillRectangle(Rect2Dd(0, 0, w, h));
            curveRegion(true);
            ctx->SetFillPaint(beforeColor);
            ctx->FillPathPreserve();
            ctx->ClearPath();
            ctx->PopState();
        }

        // In the strip: the far colour's sliver alone.
        if (lead > 0.0) {
            ctx->PushState();
            ctx->ClipRect(verticalBar ? Rect2Dd(0, 0, w, lead) : Rect2Dd(0, 0, lead, h));
            curveRegion(false);
            ctx->SetFillPaint(afterColor);
            ctx->FillPathPreserve();
            ctx->ClearPath();
            ctx->PopState();
        }
    }

} // namespace UltraCanvas
