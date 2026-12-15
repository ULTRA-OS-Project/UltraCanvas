// core/UltraCanvasStrokePreview.cpp
// A sample of a line as it will be drawn. See the header.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasStrokePreview.h"
#include "UltraCanvasRenderContext.h"

#include <algorithm>

namespace UltraCanvas {

    UltraCanvasStrokePreview::UltraCanvasStrokePreview(const std::string& identifier,
                                                       float x, float y, float w, float h)
        : UltraCanvasUIElement(identifier, x, y, w, h) {}

    void UltraCanvasStrokePreview::SetStrokeWidth(float px) {
        strokeWidth = std::max(0.0f, px);
        RequestRedraw();
    }

    void UltraCanvasStrokePreview::SetStrokeColor(const Color& c) {
        strokeColor = c;
        RequestRedraw();
    }

    void UltraCanvasStrokePreview::SetFieldColors(const Color& field, const Color& frame) {
        fieldColor = field;
        frameColor = frame;
        RequestRedraw();
    }

    void UltraCanvasStrokePreview::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
        const double w = GetWidth();
        const double h = GetHeight();
        if (w <= 0 || h <= 0) return;
        const double radius = std::min(4.0, h / 4);
        ctx->SetFillPaint(fieldColor);
        ctx->FillRoundedRectangle(Rect2Dd(0, 0, w, h), radius);
        if (frameColor.a > 0) {
            ctx->SetStrokePaint(frameColor);
            ctx->SetStrokeWidth(1.0);
            ctx->DrawRoundedRectangle(Rect2Dd(0.5, 0.5, w - 1, h - 1), radius);
        }
        // The line across the field, a margin in from either end; as wide as
        // it is, or as the field less a pixel above and below.
        const double margin = std::min(6.0, w / 6);
        const double room = std::max(1.0, h - 4);
        const double width = std::min<double>(strokeWidth, room);
        if (width > 0) {
            ctx->PushState();
            ctx->ClipRect(Rect2Dd(1, 1, w - 2, h - 2));
            ctx->SetStrokePaint(strokeColor);
            ctx->SetStrokeWidth(width);
            ctx->DrawLine(Point2Dd(margin, h / 2), Point2Dd(w - margin, h / 2));
            ctx->PopState();
        }
        // Wider than the field: a "+" says the line is wider than shown.
        if (strokeWidth > room) {
            const double cx = w - margin / 2, cy = h / 2, arm = std::max(1.5, margin / 4);
            ctx->SetStrokePaint(fieldColor);
            ctx->SetStrokeWidth(1.5);
            ctx->DrawLine(Point2Dd(cx - arm, cy), Point2Dd(cx + arm, cy));
            ctx->DrawLine(Point2Dd(cx, cy - arm), Point2Dd(cx, cy + arm));
        }
    }

} // namespace UltraCanvas
