// Apps/QRreader/ui/QRPictureView.cpp
// See QRPictureView.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "QRPictureView.h"

#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTheme.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace UltraCanvas;

namespace QRreader {

QRPictureView::QRPictureView(const std::string& identifier) : UltraCanvasZoomPanImage(identifier) {
    SetPanKeptInView(true);
}

void QRPictureView::ShowPicture(std::shared_ptr<UCImage> picture, bool sharpPixels) {
    picture_ = std::move(picture);
    marks_.clear();
    // A code saved with a pixel or two per module is enlarged to be seen, and
    // stays the crisp squares it is
    SetSharpPixelsFrom(sharpPixels ? 2.0 : 0.0);
    SetImage(picture_);
}

void QRPictureView::SetMarks(std::vector<QRPictureMark> marks) {
    marks_ = std::move(marks);
    RequestRedraw();
}

void QRPictureView::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    UltraCanvasZoomPanImage::Render(ctx, dirtyRect);
    if (!picture_ || marks_.empty()) return;
    const Rect2Dd shown = GetShownImageRect();
    if (shown.width <= 0) return;
    const double scale = shown.width / std::max(1, picture_->GetWidth());
    const ThemeRoles& roles = UltraCanvasTheme::Current().roles;

    const Rect2Df b = GetLocalBounds();
    ctx->PushState();
    ctx->ClipRect(Rect2Dd(0, 0, b.width, b.height));
    ctx->SetLineJoin(LineJoin::Round);
    struct Badge {
        Point2Dd at;
        int number;
    };
    constexpr double kBadge = 13.0;
    std::vector<Badge> badges;   // over every outline: codes can lie close together
    for (const QRPictureMark& mark : marks_) {
        if (mark.corners.size() < 3) continue;
        std::vector<Point2Dd> corners;
        Point2Dd middle(0, 0);
        for (const Point2Df& c : mark.corners) {
            corners.emplace_back(shown.x + c.x * scale, shown.y + c.y * scale);
            middle.x += corners.back().x / mark.corners.size();
            middle.y += corners.back().y / mark.corners.size();
        }
        // A little outside the code, so the frame does not cover its edge
        for (Point2Dd& c : corners) {
            const double dx = c.x - middle.x, dy = c.y - middle.y;
            const double distance = std::hypot(dx, dy);
            if (distance <= 0) continue;
            c.x += dx / distance * 9.0;
            c.y += dy / distance * 9.0;
        }
        // White under the accent, so it is seen on any picture
        ctx->SetStrokePaint(Colors::White);
        ctx->SetStrokeWidth(8.0);
        ctx->DrawLinePath(corners, /*closePath=*/true);
        ctx->SetStrokePaint(roles.accent);
        ctx->SetStrokeWidth(4.0);
        ctx->DrawLinePath(corners, /*closePath=*/true);

        if (mark.number <= 0) continue;
        Point2Dd at = *std::min_element(corners.begin(), corners.end(), [](const Point2Dd& a, const Point2Dd& c) {
            return a.x + a.y < c.x + c.y;
        });
        // Whole also at the edge of the view, and leaving it with its code
        double right = at.x, bottom = at.y;
        for (const Point2Dd& c : corners) {
            right = std::max(right, c.x);
            bottom = std::max(bottom, c.y);
        }
        at.x = std::max(at.x, std::min(kBadge + 2.0, right));
        at.y = std::max(at.y, std::min(kBadge + 2.0, bottom));
        badges.push_back({at, mark.number});
    }
    for (const auto& [at, number] : badges) {
        ctx->SetFillPaint(Colors::White);
        ctx->FillCircle(at, kBadge + 2.0);
        ctx->SetFillPaint(roles.accent);
        ctx->FillCircle(at, kBadge);
        ctx->SetTextPaint(roles.onAccent);
        ctx->SetFontFace(UltraCanvasTheme::Current().fonts.ui.fontFamily, FontWeight::Bold, FontSlant::Normal);
        ctx->SetFontSize(UltraCanvasTheme::Current().FontSize(ThemeTextRole::Body));
        ctx->SetTextAlignment(TextAlignment::Center);
        ctx->SetTextVerticalAlignment(VerticalAlignment::Middle);
        ctx->DrawTextInRect(std::to_string(number),
                            Rect2Dd(at.x - kBadge, at.y - kBadge, 2 * kBadge, 2 * kBadge));
    }
    ctx->PopState();
}

} // namespace QRreader
