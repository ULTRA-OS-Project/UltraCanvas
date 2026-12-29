// Apps/QRreader/ui/QRViewfinder.cpp
// See QRViewfinder.h.
// Version: 0.2.0 - onTap
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "QRViewfinder.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTheme.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

using namespace UltraCanvas;

namespace QRreader {

namespace {
constexpr double kInset = 12.0;          // the brackets, in from the surface's edge
constexpr double kArm = 40.0;            // a bracket's arm, along the edge
constexpr double kCorner = 14.0;         // its rounded corner
constexpr double kSweepSeconds = 2.4;    // down and up again
constexpr double kGlow = 64.0;           // the light the line trails
constexpr unsigned int kFrameMs = 33;
constexpr double kPi = std::numbers::pi;
} // namespace

QRViewfinder::QRViewfinder(const std::string& identifier) : UltraCanvasContainer(identifier, 0, 0, 0, 0) {}

QRViewfinder::~QRViewfinder() { SetSweeping(false); }

void QRViewfinder::SetTargeted(bool targeted) {
    if (targeted_ == targeted) return;
    targeted_ = targeted;
    RequestRedraw();
}

void QRViewfinder::SetSweeping(bool sweeping) {
    once_ = false;
    if (sweeping == (sweepTimer_ != InvalidTimerId)) return;
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (sweeping) {
        if (!app) return;
        sweepStart_ = std::chrono::steady_clock::now();
        sweepTimer_ = app->StartTimer(kFrameMs, /*periodic=*/true, [this](TimerId) {
            const std::chrono::duration<double> since = std::chrono::steady_clock::now() - sweepStart_;
            if (once_ && since.count() >= kSweepSeconds) SetSweeping(false);
            else RequestRedraw();
        });
    } else {
        if (app) app->StopTimer(sweepTimer_);
        sweepTimer_ = InvalidTimerId;
    }
    RequestRedraw();
}

void QRViewfinder::SweepOnce() {
    SetSweeping(true);
    once_ = true;
}

bool QRViewfinder::OnEvent(const UCEvent& event) {
    if (onTap && event.button == UCMouseButton::Left) {
        if (event.type == UCEventType::MouseDown) {
            pressed_ = true;
            return true;
        }
        if (event.type == UCEventType::MouseUp) {
            const bool tapped = std::exchange(pressed_, false);
            if (tapped) onTap();
            return tapped;
        }
    }
    if (event.type == UCEventType::MouseLeave) pressed_ = false;   // and a finger that began to scroll
    return UltraCanvasContainer::OnEvent(event);
}

void QRViewfinder::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    UltraCanvasContainer::Render(ctx, dirtyRect);
    PaintBrackets(ctx);
    if (sweepTimer_ != InvalidTimerId) PaintSweep(ctx);
}

void QRViewfinder::PaintBrackets(IRenderContext* ctx) const {
    const Rect2Df b = GetLocalBounds();
    const double left = kInset, top = kInset, right = b.width - kInset, bottom = b.height - kInset;
    const double arm = std::min({kArm, (right - left) / 3.0, (bottom - top) / 3.0});
    if (arm <= kCorner) return;

    ctx->PushState();
    ctx->SetStrokePaint(UltraCanvasTheme::Current().roles.accent);
    ctx->SetStrokeWidth(targeted_ ? 6.0 : 4.0);
    ctx->SetLineCap(LineCap::Round);
    ctx->SetLineJoin(LineJoin::Round);
    const auto corner = [&](double x, double y, double towardsX, double towardsY, double startAngle) {
        ctx->ClearPath();
        ctx->Arc(x + towardsX * kCorner, y + towardsY * kCorner, kCorner, startAngle, startAngle + kPi / 2.0);
        ctx->Stroke();
        ctx->DrawLine(Point2Dd(x, y + towardsY * kCorner), Point2Dd(x, y + towardsY * arm));
        ctx->DrawLine(Point2Dd(x + towardsX * kCorner, y), Point2Dd(x + towardsX * arm, y));
    };
    corner(left, top, 1, 1, kPi);
    corner(right, top, -1, 1, kPi * 1.5);
    corner(right, bottom, -1, -1, 0.0);
    corner(left, bottom, 1, -1, kPi * 0.5);
    ctx->PopState();
}

void QRViewfinder::PaintSweep(IRenderContext* ctx) const {
    const Rect2Df b = GetLocalBounds();
    const double margin = kInset * 2.0;
    const double width = b.width - 2.0 * margin, height = b.height - 2.0 * margin;
    if (width <= 0 || height <= 0) return;

    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - sweepStart_).count();
    const double turn = std::fmod(seconds / kSweepSeconds, 1.0);
    const bool down = turn < 0.5;
    const double y = margin + height * (0.5 - 0.5 * std::cos(turn * 2.0 * kPi));

    const Color accent = UltraCanvasTheme::Current().roles.accent;
    // The light hangs behind the line: above it on the way down
    const double glowTop = std::max(margin, down ? y - kGlow : y);
    const double glowBottom = std::min(margin + height, down ? y : y + kGlow);
    ctx->PushState();
    if (glowBottom - glowTop > 1.0) {
        const Color clear(accent.r, accent.g, accent.b, 0), lit(accent.r, accent.g, accent.b, 80);
        ctx->SetFillPaint(ctx->CreateLinearGradientPattern(0, down ? glowTop : glowBottom, 0, down ? glowBottom : glowTop,
                                                           {GradientStop(0.0, clear), GradientStop(1.0, lit)}));
        ctx->FillRectangle(Rect2Dd(margin, glowTop, width, glowBottom - glowTop));
    }
    ctx->SetFillPaint(accent);
    ctx->FillRoundedRectangle(Rect2Dd(margin, y - 1.5, width, 3.0), 1.5);
    ctx->PopState();
}

} // namespace QRreader
