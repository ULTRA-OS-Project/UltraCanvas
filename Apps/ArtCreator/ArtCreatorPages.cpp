// Apps/ArtCreator/ArtCreatorPages.cpp
// The page manager's thumbnail and a page's name - see ArtCreatorPages.h.
// Version: 1.1.0 - a thumbnail is dragged to move its page; the place it would go is marked
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "ArtCreatorPages.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasVectorPreview.h"   // RenderVectorDocumentPixmap
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>

namespace UltraCanvas {

namespace {
    constexpr const char* kPageNameKey = "ArtCreator.PageName";
    constexpr float kPad = 6.0f;            // round the picture, inside the highlight
    constexpr float kCaptionHeight = 18.0f;
    constexpr int kDragStart = 5;           // pixels the pointer moves before a press is a drag
    const Color kActiveGround(186, 214, 250, 255);
    const Color kActiveFrame(52, 120, 220, 255);
    const Color kPageFrame(150, 150, 156, 255);
    const Color kPageShadow(0, 0, 0, 40);
    const Color kCaption(40, 40, 44, 255);

    // The page's own size: its view box, else its Size.
    Size2Dd PageSizeOf(const VectorStorage::VectorDocument& d) {
        if (d.ViewBox.width > 0 && d.ViewBox.height > 0) return Size2Dd{d.ViewBox.width, d.ViewBox.height};
        if (d.Size.width > 0 && d.Size.height > 0) return d.Size;
        return Size2Dd{595, 842};
    }
}

std::string PageName(const VectorStorage::VectorDocument& document) {
    auto it = document.Metadata.find(kPageNameKey);
    return it == document.Metadata.end() ? std::string() : it->second;
}

void SetPageName(VectorStorage::VectorDocument& document, const std::string& name) {
    if (name.empty()) document.Metadata.erase(kPageNameKey);
    else document.Metadata[kPageNameKey] = name;
}

std::string PageCaption(const VectorStorage::VectorDocument& document, int number) {
    const std::string name = PageName(document);
    if (name.empty()) return TrF("Page {0}", number);
    return std::to_string(number) + ". " + name;
}

ArtPageThumbnail::ArtPageThumbnail(const std::string& id, float width)
    : UltraCanvasUIElement(id, width, 0), panelWidth(width) {
    Layout();
}

float ArtPageThumbnail::HeightFor(float width, double pageWidth, double pageHeight) {
    const float inner = std::max(16.0f, width - 2 * kPad);
    float h = inner;
    if (pageWidth > 0 && pageHeight > 0)
        h = static_cast<float>(std::min<double>(inner * pageHeight / pageWidth, inner * 1.5));
    return std::ceil(h + 2 * kPad + kCaptionHeight);
}

void ArtPageThumbnail::SetPage(std::shared_ptr<const VectorStorage::VectorDocument> doc, int n) {
    if (doc != document) { document = std::move(doc); stale = true; }
    number = n;
    if (document) SetTooltip(PageCaption(*document, number));
    Layout();
    RequestRedraw();
}

void ArtPageThumbnail::SetCaptionColor(const Color& color) {
    if (caption == color) return;
    caption = color;
    RequestRedraw();
}

void ArtPageThumbnail::SetActive(bool on) {
    if (active == on) return;
    active = on;
    RequestRedraw();
}

void ArtPageThumbnail::SetDropMark(DropMark mark) {
    if (dropMark == mark) return;
    dropMark = mark;
    RequestRedraw();
}

void ArtPageThumbnail::Invalidate() {
    stale = true;
    if (document) SetTooltip(PageCaption(*document, number));
    Layout();
    RequestRedraw();
}

void ArtPageThumbnail::Layout() {
    Size2Dd page{595, 842};
    if (document) page = PageSizeOf(*document);
    const float height = HeightFor(panelWidth, page.width, page.height);
    SetSize(panelWidth, height);
    size.height = CSSLayout::Dimension::Px(height);
    layoutItem.SetFlexBasis(CSSLayout::Dimension::Px(height));
    InvalidateLayout();
}

void ArtPageThumbnail::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    UltraCanvasUIElement::Render(ctx, dirtyRect);
    const Rect2Df b = GetLocalBounds();
    if (active) {
        ctx->SetFillPaint(kActiveGround);
        ctx->FillRoundedRectangle(Rect2Dd(b.x, b.y, b.width, b.height), 4);
    }
    if (!document) return;

    // The picture: the page fitted to the width (at most half as tall again),
    // centred, on white with a frame and a soft shadow.
    const Size2Dd page = PageSizeOf(*document);
    const double innerW = std::max(16.0, static_cast<double>(b.width) - 2 * kPad);
    const double innerH = std::max(16.0, static_cast<double>(b.height) - 2 * kPad - kCaptionHeight);
    const double k = std::min(innerW / page.width, innerH / page.height);
    const double w = std::max(1.0, std::floor(page.width * k));
    const double h = std::max(1.0, std::floor(page.height * k));
    const double x = std::floor(b.x + (b.width - w) / 2);
    const double y = std::floor(b.y + kPad + (innerH - h) / 2);
    if (stale || !picture || !picture->IsValid()) {
        // Twice the pixels it shows at: sharp on a high-density screen too.
        picture = RenderVectorDocumentPixmap(*document, static_cast<int>(w), static_cast<int>(h), 2.0f, Colors::White);
        stale = false;
    }
    ctx->SetFillPaint(kPageShadow);
    ctx->FillRectangle(Rect2Dd(x + 2, y + 2, w, h));
    ctx->SetFillPaint(Colors::White);
    ctx->FillRectangle(Rect2Dd(x, y, w, h));
    if (picture && picture->IsValid()) ctx->DrawPixmap(*picture, Rect2Dd(x, y, w, h), ImageFitMode::Fill);
    ctx->SetStrokePaint(active ? kActiveFrame : kPageFrame);
    ctx->SetStrokeWidth(active ? 2.0 : 1.0);
    ctx->DrawRectangle(Rect2Dd(x + 0.5, y + 0.5, w - 1, h - 1));

    // The caption: "3. Cover", or "Page 3".
    ctx->SetFontSize(11);
    ctx->SetFontWeight(active ? FontWeight::Bold : FontWeight::Normal);
    ctx->SetTextPaint(active ? kCaption : caption);
    ctx->SetTextAlignment(TextAlignment::Center);
    ctx->DrawTextInRect(PageCaption(*document, number),
                        Rect2Dd(b.x + 2, b.y + b.height - kCaptionHeight, b.width - 4, kCaptionHeight));

    // Where a dragged page would go: a bar at this page's edge.
    if (dropMark != DropMark::Off) {
        const double bx = dropMark == DropMark::Before ? b.x : b.x + b.width - 3;
        ctx->SetFillPaint(kActiveFrame);
        ctx->FillRoundedRectangle(Rect2Dd(bx, b.y + 2, 3, b.height - 4), 1.5);
    }
}

bool ArtPageThumbnail::OnEvent(const UCEvent& event) {
    if (event.type == UCEventType::MouseDoubleClick && event.button == UCMouseButton::Left) {
        if (onRename) onRename();
        return true;
    }
    if (event.type == UCEventType::MouseDown && event.button == UCMouseButton::Left) {
        // Shown at once; held, so a drag can follow and its release comes
        // back here wherever the pointer is by then.
        pressed = true;
        dragging = false;
        pressAt = event.pointerWindow;
        if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
        if (onPick) onPick();
        return true;
    }
    if (event.type == UCEventType::MouseMove && pressed) {
        const int dx = event.pointerWindow.x - pressAt.x, dy = event.pointerWindow.y - pressAt.y;
        if (!dragging && dx * dx + dy * dy >= kDragStart * kDragStart) dragging = true;
        if (dragging && onDrag) onDrag(event.pointerWindow);
        return true;
    }
    if (event.type == UCEventType::MouseUp && pressed) {
        pressed = false;
        if (auto* app = UltraCanvasApplication::GetInstance())
            if (app->GetCapturedElement() == this) app->ReleaseMouse();
        if (dragging) {
            dragging = false;
            if (onDrop) onDrop(event.pointerWindow);
        }
        return true;
    }
    return UltraCanvasUIElement::OnEvent(event);
}

} // namespace UltraCanvas
