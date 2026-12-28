// core/UltraCanvasImageElement.cpp
// Image display component with loading, caching, and transformation support
// Version: 1.13.0 - a press it does not use goes on to the parent (see the header)
// Version: 1.12.0 - SetMaskColor: the picture's coverage filled with one colour
// Version: 1.11.0 - LoadFromPixmap
// Version: 1.10.0 - a right-click goes to onContextMenu, never to onClick
// Version: 1.9.1 - OnEvent's switch says the events it ignores (default; -Wswitch)
// Version: 1.9.0 - SetBoxAspectRatio: a following height keeps the box's shape
// Version: 1.8.0 - the error placeholder shows after a failed load (it read the message
//                 from the image SetError had just replaced); SetTintColor tints the
//                 picture; LoadFromImage fires onImageLoaded / onImageLoadFailed
// Version: 1.7.0 - onHoverEnter / onHoverLeave
// Version: 1.6.0 - merged with main's 1.2.0 (a %-sized picture has no min-content
//                 width: it can shrink to nothing)
// Version: 1.5.0 - SetHeightFollowsWidth: a wider set width grows the height too
// Version: 1.4.0 - rounded corners (border-radius) clip the picture, inside the border
// Version: 1.3.0 - a repeating image (SetImageRepeat) is one pattern fill over the
//                 tiled area; drawn tile by tile where a backend has no patterns
// Version: 1.2.0 - an image positioned off-centre (SetImagePosition) is drawn into
//                 ImageDrawRect, clipped to the content box
// Last Modified: 2026-10-24
// Author: UltraCanvas Framework

#include "UltraCanvasImageElement.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasFileError.h"
#include "CSSLayout/LayoutUtils.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <fstream>
#include <iostream>
#include "UltraCanvasDebug.h"

namespace UltraCanvas {

    UltraCanvasImageElement::UltraCanvasImageElement(const std::string &identifier, float x, float y, float w,
                                                     float h)
            : UltraCanvasUIElement(identifier, x, y, w, h) {
        animator.onFrameChanged = [this]() { RequestRedraw(); };
    }

    UltraCanvasImageElement::UltraCanvasImageElement(const std::string &identifier, float w, float h)
            : UltraCanvasUIElement(identifier, w, h) {
        animator.onFrameChanged = [this]() { RequestRedraw(); };
    }

    UltraCanvasImageElement::UltraCanvasImageElement(const std::string &identifier)
            : UltraCanvasUIElement(identifier) {
        animator.onFrameChanged = [this]() { RequestRedraw(); };
    }

    void UltraCanvasImageElement::SetupAnimation() {
        animator.SetAnimation(nullptr);
        if (!animationEnabled || !loadedImage || !loadedImage->IsValid() ||
            !loadedImage->IsAnimated()) {
            return;
        }
        auto anim = loadedImage->GetAnimation();   // lazy full decode, shared + cached
        if (anim && anim->GetFrameCount() > 1) {
            animator.SetAnimation(anim);
            animator.Play();
        }
    }

    void UltraCanvasImageElement::SetAnimationEnabled(bool enable) {
        if (animationEnabled == enable) return;
        animationEnabled = enable;
        SetupAnimation();          // start playing / fall back to frame 0
        RequestRedraw();
    }

    bool UltraCanvasImageElement::LoadFromFile(const std::string &filePath, bool forceLoad) {
        errorMessage.clear();
        pixmapSource.reset();
        if (forceLoad) {
            UCImage::RemoveFromCache(filePath);
        }
        loadedImage = UCImage::Get(filePath);
        SetupAnimation();
        // Intrinsic size changed — re-measure (for auto-sized elements) and repaint.
        InvalidateLayout();
        RequestRedraw();
        if (loadedImage && loadedImage->IsValid()) {
            if (onImageLoaded) onImageLoaded();
            return true;
        }

        // Surface the real reason: prefer the loader's message, fall back to a
        // file-access diagnosis (missing / locked / no permission).
        std::string reason;
        if (loadedImage && !loadedImage->errorMessage.empty()) {
            reason = loadedImage->errorMessage;
        }
        if (reason.empty()) reason = DescribeFileReadError(filePath);
        if (reason.empty()) reason = "Could not load image: " + filePath;
        SetError(reason);  // resets loadedImage and fires onImageLoadFailed
        return false;
    }

    bool UltraCanvasImageElement::LoadFromPixmap(std::shared_ptr<UCPixmap> pixmap) {
        errorMessage.clear();
        loadedImage.reset();
        animator.SetAnimation(nullptr);
        pixmapSource = (pixmap && pixmap->GetWidth() > 0 && pixmap->GetHeight() > 0) ? pixmap : nullptr;
        InvalidateLayout();
        RequestRedraw();
        if (!pixmapSource) return false;
        if (onImageLoaded) onImageLoaded();
        return true;
    }

    bool UltraCanvasImageElement::LoadFromImage(std::shared_ptr<UCImage> img) {
        errorMessage.clear();
        pixmapSource.reset();
        loadedImage = img;
        SetupAnimation();
        // Intrinsic size changed — re-measure (for auto-sized elements) and repaint.
        InvalidateLayout();
        RequestRedraw();
        if (loadedImage && loadedImage->IsValid()) {
            if (onImageLoaded) onImageLoaded();
            return true;
        }
        // A decode that failed (UCImage::LoadFromMemory of bytes it could not
        // read) reports as LoadFromFile does. A null or empty image clears.
        if (loadedImage && !loadedImage->errorMessage.empty()) {
            SetError(loadedImage->errorMessage);
        }
        return false;
    }

    void UltraCanvasImageElement::DrawRepeatedImage(IRenderContext* ctx, const Rect2Df& contentRect) {
        const Rect2Df tile = ImageDrawRect();
        if (tile.width <= 0.f || tile.height <= 0.f) return;
        // The tiled area: the whole content box along a repeating axis, the
        // tile's own row / column along the other.
        Rect2Df area = contentRect;
        if (!repeatX) { area.x = tile.x; area.width = tile.width; }
        if (!repeatY) { area.y = tile.y; area.height = tile.height; }
        const float x0 = std::max(area.x, contentRect.x);
        const float y0 = std::max(area.y, contentRect.y);
        const float x1 = std::min(area.x + area.width, contentRect.x + contentRect.width);
        const float y1 = std::min(area.y + area.height, contentRect.y + contentRect.height);
        if (x1 <= x0 || y1 <= y0) return;
        const Rect2Dd fillRect(x0, y0, x1 - x0, y1 - y0);
        const Rect2Dd anchor(tile.x, tile.y, tile.width, tile.height);

        // The tile's pixels, at its fitted size (the animation's current frame
        // for an animated image).
        std::shared_ptr<UCPixmap> pixmap = animator.GetCurrentFramePixmap();
        if (!pixmap) pixmap = pixmapSource;
        if (!pixmap && loadedImage && loadedImage->IsValid()) {
            pixmap = loadedImage->GetPixmap(std::max(1, static_cast<int>(std::lround(tile.width))),
                                            std::max(1, static_cast<int>(std::lround(tile.height))),
                                            ImageFitMode::Fill, ctx->GetDeviceScale());
        }
        if (!pixmap) return;

        ctx->PushState();
        ctx->ClipRect(Rect2Dd(contentRect.x, contentRect.y, contentRect.width, contentRect.height));
        if (auto pattern = ctx->CreatePixmapPattern(*pixmap, anchor, PatternExtend::Repeat)) {
            ctx->SetFillPaint(pattern);
            ctx->FillRectangle(fillRect);
        } else {
            // No pattern support: draw the tiles, within a sane count.
            const double startX = anchor.x - std::ceil((anchor.x - fillRect.x) / anchor.width) * anchor.width;
            const double startY = anchor.y - std::ceil((anchor.y - fillRect.y) / anchor.height) * anchor.height;
            int drawn = 0;
            for (double y = startY; y < fillRect.y + fillRect.height && drawn < 4096; y += anchor.height)
                for (double x = startX; x < fillRect.x + fillRect.width && drawn < 4096; x += anchor.width, ++drawn)
                    ctx->DrawPixmap(*pixmap, Rect2Dd(x, y, anchor.width, anchor.height), ImageFitMode::Fill);
        }
        ctx->PopState();
    }

    Rect2Df UltraCanvasImageElement::ImageDrawRect() const {
        return FitImageRect(NaturalImageSize(), GetLocalContentRect(), fitMode, imagePosition);
    }

    Size2Df UltraCanvasImageElement::NaturalImageSize() const {
        if (loadedImage && loadedImage->IsValid()) {
            return Size2Df((float)loadedImage->GetWidth(), (float)loadedImage->GetHeight());
        }
        if (pixmapSource) {
            return Size2Df((float)pixmapSource->GetWidth(), (float)pixmapSource->GetHeight());
        }
        return Size2Df(0.f, 0.f);
    }

    Size2Df UltraCanvasImageElement::MeasureOwnContent(std::optional<float> definiteContentWidth,
                                                       const CSSLayout::LayoutContext& /*ctx*/) {
        // Content box = the image's natural pixel size ({0,0} if none loaded).
        // The block layout adds padding/border and applies size.*/constraints.
        // Replaced-element behavior: when the resolved content width is
        // narrower than the natural width (explicit width or max-width
        // clamp), report the aspect-preserving scaled height so the image
        // shrinks instead of letterboxing inside a natural-height box.
        Size2Df natural = NaturalImageSize();
        // A box of its own shape (SetBoxAspectRatio): the height for the
        // width it gets, whatever the picture's shape.
        if (definiteContentWidth && heightFollowsWidth && boxAspectRatio > 0.f) {
            const float w = std::max(0.f, *definiteContentWidth);
            return Size2Df(w, w / boxAspectRatio);
        }
        if (definiteContentWidth && natural.width > 0.f &&
            (*definiteContentWidth < natural.width ||
             (heightFollowsWidth && *definiteContentWidth > natural.width))) {
            float scale = *definiteContentWidth / natural.width;
            return Size2Df(natural.width * scale, natural.height * scale);
        }
        return natural;
    }

    void UltraCanvasImageElement::ComputeIntrinsicSizes(const CSSLayout::LayoutContext& /*ctx*/) {
        const float padH = GetTotalPaddingHorizontal() + GetTotalBorderHorizontal();
        const float padV = GetTotalPaddingVertical()   + GetTotalBorderVertical();
        Size2Df content = NaturalImageSize();
        intrinsic.valid = true;
        intrinsic.maxContentWidth  = content.width  + padH;
        intrinsic.minContentWidth  = content.width  + padH;
        // A picture sized in % of its container (width:100% - every mail
        // template's images - or a max-width in %) can shrink to nothing, so
        // its natural width is no minimum (CSS Sizing 3 §5.2.2, compressible
        // replaced elements). Otherwise a 2000px photo widened the 600px
        // table around it, and the message ran off the right of the pane.
        const bool pctWidth = size.width.unit == CSSLayout::DimensionUnit::Percent;
        const bool pctMax = boxConstraints &&
                            boxConstraints->maxWidth.unit == CSSLayout::DimensionUnit::Percent;
        if (pctWidth || pctMax) intrinsic.minContentWidth = padH;
        intrinsic.maxContentHeight = content.height + padV;
        intrinsic.minContentHeight = content.height + padV;
    }

    void UltraCanvasImageElement::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
        // No sub-rects to position: the image is drawn from GetLocalBounds() + fitMode at
        // render time. The base sets finalBounds + damage tracking.
        UltraCanvasUIElement::Arrange(finalRect, ctx);
    }

    void UltraCanvasImageElement::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        if (!IsVisible() || finalBounds.width == 0 || finalBounds.height == 0) return;

        ctx->PushState();
        UltraCanvasUIElement::Render(ctx, dirtyRect);

        if ((loadedImage && loadedImage->IsValid()) || pixmapSource) {
            // Rounded corners (border-radius) clip the picture too, inside the
            // border, as CSS clips a replaced element.
            float radius = 0.f;
            if (bordersVisual) {
                radius = std::max({ bordersVisual->left.radius, bordersVisual->right.radius,
                                    bordersVisual->top.radius, bordersVisual->bottom.radius });
            }
            const float bl = GetBorderLeftWidth(), br = GetBorderRightWidth();
            const float bt = GetBorderTopWidth(),  bb = GetBorderBottomWidth();
            const float inner = radius - std::max({ bl, br, bt, bb });
            if (inner > 0.f) {
                const Rect2Df b = GetLocalBounds();
                ctx->ClipRoundedRectangle(Rect2Dd(b.x + bl, b.y + bt, b.width - bl - br, b.height - bt - bb),
                                          inner, inner, inner, inner);
            }
            DrawLoadedImage(ctx);
//        } else if (loadedImage->IsLoading()) {
//            DrawLoadingPlaceholder(ctx);
        } else if (!errorMessage.empty() && showErrorPlaceholder) {
            // The reason is the element's: SetError has replaced the image
            // that carried it.
            DrawErrorPlaceholder(ctx);
        }
        ctx->PopState();
    }

    bool UltraCanvasImageElement::OnEvent(const UCEvent &event) {
        if (IsDisabled() || !IsVisible()) return false;
        
        if (UltraCanvasUIElement::OnEvent(event)) {
            return true;
        }        
        switch (event.type) {
            case UCEventType::MouseDown:
                // A press the image has no use for is its parent's: a picture
                // in a card or a list row lets the card or the row answer.
                pressTaken = HandleMouseDown(event);
                return pressTaken;

            case UCEventType::MouseMove: {
                const bool inside = Contains(event.pointer);
                if (inside != hoverNotified) {
                    hoverNotified = inside;
                    if (inside && onHoverEnter) onHoverEnter();
                    if (!inside && onHoverLeave) onHoverLeave();
                }
                HandleMouseMove(event);
                return true;
            }
            case UCEventType::MouseLeave:
                if (hoverNotified) {
                    hoverNotified = false;
                    if (onHoverLeave) onHoverLeave();
                }
                break;

            case UCEventType::MouseUp: {
                // The release goes where the press went.
                const bool took = pressTaken;
                pressTaken = false;
                HandleMouseUp(event);
                return took;
            }

            default:
                break;
        }
        return false;
    }


    void UltraCanvasImageElement::SetError(const std::string &message) {
        errorMessage = message;
//        loadState = ImageLoadState::Failed;
        loadedImage = std::make_shared<UCImage>(); // Reset
        pixmapSource.reset();
        animator.SetAnimation(nullptr);

        debugOutput << "[UltraCanvasImageElement] Error: " << message << std::endl;

        if (onImageLoadFailed) {
            onImageLoadFailed(message);
        }
    }

    void UltraCanvasImageElement::DrawLoadedImage(IRenderContext *ctx) {
        // Apply global alpha
        ctx->SetAlpha(opacity);
        auto contentRect = GetLocalContentRect();
        // Apply transformations (ctx is already translated to element origin)
        if (rotation != 0.0f || scale.x != 1.0f || scale.y != 1.0f || offset.x != 0.0f || offset.y != 0.0f) {
            ctx->PushState();

            // Translate to center for rotation (element-local center)
            Point2Di center = Point2Di(contentRect.width / 2.0f, contentRect.height / 2.0f);
            ctx->Translate(center.x, center.y);

            // Apply transformations
            if (rotation != 0.0f) ctx->Rotate(rotation * M_PI/180.0);
            if (scale.x != 1.0f || scale.y != 1.0f) ctx->Scale(scale.x, scale.y);
            if (offset.x != 0.0f || offset.y != 0.0f) ctx->Translate(offset.x, offset.y);

            // Translate back
            ctx->Translate(-center.x, -center.y);
        }

        if (IsDrawnAsMask()) {
            // Mask: the picture's coverage (at the element's opacity) filled
            // with maskColor - its shape in one colour, its own alpha kept.
            ctx->BeginGroup();
            DrawImageContent(ctx, contentRect);
            auto coverage = ctx->EndGroupAsPattern();
            // Without groups that drew straight through, in its own colours.
            if (coverage) {
                ctx->BeginGroup();
                ctx->SetAlpha(1.0);
                ctx->SetFillPaint(maskColor);
                ctx->FillRectangle(Rect2Dd(contentRect.x, contentRect.y, contentRect.width, contentRect.height));
                ctx->EndGroupMasked(coverage);
            }
        } else if (!IsTinted()) {
            DrawImageContent(ctx, contentRect);
        } else {
            // Tint: the picture multiplied by tintColor, painted through the
            // picture's own coverage so the tint stays inside it. Compositing
            // cannot un-premultiply, so a partly transparent pixel comes out a
            // little closer to the tint colour than an exact multiply.
            ctx->BeginGroup();
            DrawImageContent(ctx, contentRect);   // at the element's opacity
            auto coverage = ctx->EndGroupAsPattern();
            // Without groups that drew straight through, untinted.
            if (coverage) {
                ctx->BeginGroup();
                ctx->SetAlpha(1.0);
                DrawImageContent(ctx, contentRect);
                ctx->SetBlendMode(BlendMode::Multiply);
                ctx->SetFillPaint(tintColor);
                ctx->FillRectangle(Rect2Dd(contentRect.x, contentRect.y, contentRect.width, contentRect.height));
                ctx->EndGroupMasked(coverage);
            }
        }

        if (rotation != 0.0f || scale.x != 1.0f || scale.y != 1.0f || offset.x != 0.0f || offset.y != 0.0f) {
            ctx->PopState();
        }
    }

    bool UltraCanvasImageElement::IsTinted() const {
        return tintColor.a > 0 && (tintColor.r != 255 || tintColor.g != 255 || tintColor.b != 255);
    }

    void UltraCanvasImageElement::DrawImageContent(IRenderContext* ctx, const Rect2Df& contentRect) {
        // Repeating: one pattern fill over the tiled area, anchored on the
        // positioned tile.
        if (repeatX || repeatY) {
            DrawRepeatedImage(ctx, contentRect);
        }
        // Positioned off-centre: fit and place the image here, clipped to the
        // content box (the backends centre what they fit).
        else if (!imagePosition.IsCentred()) {
            const Rect2Df dest = ImageDrawRect();
            if (dest.width > 0 && dest.height > 0) {
                ctx->PushState();
                ctx->ClipRect(Rect2Dd(contentRect.x, contentRect.y, contentRect.width, contentRect.height));
                const Rect2Dd d(dest.x, dest.y, dest.width, dest.height);
                if (auto framePm = animator.GetCurrentFramePixmap())
                    ctx->DrawPixmap(*framePm, d, ImageFitMode::Fill);
                else if (loadedImage && loadedImage->IsValid())
                    ctx->DrawImage(*loadedImage.get(), d, ImageFitMode::Fill);
                else if (pixmapSource)
                    ctx->DrawPixmap(*pixmapSource, d, ImageFitMode::Fill);
                ctx->PopState();
            }
        }
        // Draw the image using unified rendering (element-local bounds)
        else if (auto framePm = animator.GetCurrentFramePixmap()) {
            // Animated image: draw the controller's current frame directly.
            ctx->DrawPixmap(*framePm, contentRect, fitMode);
        } else if (loadedImage && loadedImage->IsValid()) {
            ctx->DrawImage(*loadedImage.get(), contentRect, fitMode);
        } else if (pixmapSource) {
            ctx->DrawPixmap(*pixmapSource, contentRect, fitMode);
        } else {
            DrawImagePlaceholder(ctx, contentRect, "IMG");
        }
    }

    void UltraCanvasImageElement::DrawErrorPlaceholder(IRenderContext *ctx) {
        DrawImagePlaceholder(ctx, GetLocalBounds(), "ERR", errorColor);

        // Draw error message (element-local coordinates)
        if (!errorMessage.empty()) {
            ctx->SetTextPaint(Colors::Red);
            ctx->SetFontStyle({.fontSize=10});

            Rect2Dd textRect = GetLocalBounds();
            textRect.y += static_cast<double>(GetHeight()) / 2.0f + 10;
            textRect.height = 20;

            ctx->DrawTextInRect(errorMessage, textRect);
        }
    }

    void UltraCanvasImageElement::DrawLoadingPlaceholder(IRenderContext *ctx) {
        DrawImagePlaceholder(ctx, GetLocalBounds(), "...", Color(220, 220, 220));
    }

    // Draws into the context Render was given - not GetRenderContext(), which
    // is the window's (null outside one, and not an offscreen or print target).
    void UltraCanvasImageElement::DrawImagePlaceholder(IRenderContext* ctx, const Rect2Di &rect,
                                                       const std::string &text, const Color &bgColor) {
        // Draw background
        ctx->DrawFilledRectangle(rect, bgColor, 1.0f, Colors::Gray);

        // Draw text
        ctx->SetTextPaint(Colors::Gray);
        ctx->SetFontSize(14.0f);
        Point2Di textSize = ctx->GetTextDimension(text);
        Point2Di textPos(
                rect.x + (rect.width - textSize.x) / 2,
                rect.y + (rect.height + textSize.y) / 2
        );
        ctx->DrawText(text, textPos);
    }

    bool UltraCanvasImageElement::HandleMouseDown(const UCEvent &event) {
        if (!Contains(event.pointer)) return false;
        // A right-click asks for the menu: a linked picture does not open.
        // Without a menu of its own the parent may offer one.
        if (event.button == UCMouseButton::Right) {
            if (!onContextMenu) return false;
            onContextMenu(event);
            return true;
        }

        bool used = false;
        if (clickable && onClick) {
            onClick();
            used = true;
        }

        if (draggable) {
            isDragging = true;
            dragStartPos = Point2Di(event.pointer.x, event.pointer.y);
            used = true;
        }
        return used;
    }

    void UltraCanvasImageElement::HandleMouseMove(const UCEvent &event) {
        if (isDragging && draggable) {
            Point2Di currentPos(event.pointer.x, event.pointer.y);
            Point2Di delta = currentPos - dragStartPos;

            // Update position
            SetX(GetX() + static_cast<long>(delta.x));
            SetY(GetY() + static_cast<long>(delta.y));

            dragStartPos = currentPos;

            if (onImageDragged) {
                onImageDragged(delta);
            }
        }
    }

    void UltraCanvasImageElement::HandleMouseUp(const UCEvent &event) {
        isDragging = false;
    }
}