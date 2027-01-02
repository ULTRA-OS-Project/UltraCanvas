// Apps/UltraVerify/ui/CoverPicture.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "CoverPicture.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasTheme.h"

#include <algorithm>
#include <cmath>

using namespace UltraCanvas;

namespace UltraVerify {

CoverPicture::CoverPicture(const std::string& id) : UltraCanvasUIElement(id, 0, 0, 0, 0) { SetMouseCursor(UCMouseCursor::Cross); }

void CoverPicture::SetPicture(std::shared_ptr<DocumentPicture> picture) {
    picture_ = std::move(picture);
    dragging_ = false;
    Changed();
}

void CoverPicture::RemoveLast() {
    if (picture_) picture_->RemoveLast();
    Changed();
}

void CoverPicture::Changed() {
    RequestRedraw();
    if (onChanged) onChanged();
}

Rect2Dd CoverPicture::Where() const {
    const double width = GetWidth(), height = GetHeight();
    if (!picture_ || width <= 0 || height <= 0) return Rect2Dd(0, 0, 0, 0);
    const double scale = std::min(width / picture_->Width(), height / picture_->Height());
    const double w = picture_->Width() * scale, h = picture_->Height() * scale;
    return Rect2Dd((width - w) / 2.0, (height - h) / 2.0, w, h);
}

Point2Dd CoverPicture::InPicture(const Point2Di& at) const {
    const Rect2Dd where = Where();
    if (where.width <= 0) return Point2Dd(0, 0);
    return Point2Dd(std::clamp((at.x - where.x) * picture_->Width() / where.width, 0.0, static_cast<double>(picture_->Width())),
                    std::clamp((at.y - where.y) * picture_->Height() / where.height, 0.0, static_cast<double>(picture_->Height())));
}

Rect2Dd CoverPicture::Drawn() const {
    return Rect2Dd(std::min(from_.x, to_.x), std::min(from_.y, to_.y), std::abs(to_.x - from_.x), std::abs(to_.y - from_.y));
}

void CoverPicture::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    UltraCanvasUIElement::Render(ctx, dirtyRect);
    if (!picture_) return;
    const Rect2Dd where = Where(), drawn = Drawn();
    picture_->Draw(*ctx, where, dragging_ ? &drawn : nullptr);
    if (IsFocused()) {
        ctx->PushState();
        ctx->SetStrokePaint(UltraCanvasTheme::Current().roles.focus);
        ctx->SetStrokeWidth(2);
        ctx->DrawRectangle(Rect2Dd(where.x + 1, where.y + 1, where.width - 2, where.height - 2));
        ctx->PopState();
    }
}

bool CoverPicture::OnEvent(const UCEvent& event) {
    if (!picture_ || !IsVisible() || IsDisabled()) return UltraCanvasUIElement::OnEvent(event);
    switch (event.type) {
        case UCEventType::MouseDown:
            if (event.button != UCMouseButton::Left) break;
            SetFocus(true);
            dragging_ = true;
            from_ = to_ = InPicture(event.pointer);
            if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
            RequestRedraw();
            return true;
        case UCEventType::MouseMove:
            if (!dragging_) break;
            to_ = InPicture(event.pointer);
            RequestRedraw();
            return true;
        case UCEventType::MouseUp:
            if (!dragging_) break;
            to_ = InPicture(event.pointer);
            dragging_ = false;
            if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
            if (picture_->AddCover(Drawn())) Changed();
            else RequestRedraw();
            return true;
        case UCEventType::KeyDown: {
            if (!IsFocused()) break;
            const double step = std::max(4.0, picture_->Width() / 60.0);
            double dx = 0, dy = 0;
            switch (event.virtualKey) {
                case UCKeys::Return:
                    picture_->AddCover(Rect2Dd(picture_->Width() * 0.35, picture_->Height() * 0.45, picture_->Width() * 0.3, picture_->Height() * 0.1));
                    Changed();
                    return true;
                case UCKeys::Delete:
                case UCKeys::Backspace: RemoveLast(); return true;
                case UCKeys::Left: dx = -step; break;
                case UCKeys::Right: dx = step; break;
                case UCKeys::Up: dy = -step; break;
                case UCKeys::Down: dy = step; break;
                default: return UltraCanvasUIElement::OnEvent(event);
            }
            if (picture_->Covers().empty()) return false;   // nothing to move: the page scrolls
            if (event.shift) picture_->ChangeLast(0, 0, dx, dy);
            else picture_->ChangeLast(dx, dy, 0, 0);
            RequestRedraw();
            return true;
        }
        default: break;
    }
    return UltraCanvasUIElement::OnEvent(event);
}

} // namespace UltraVerify
