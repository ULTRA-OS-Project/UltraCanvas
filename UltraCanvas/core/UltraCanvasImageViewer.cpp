// core/UltraCanvasImageViewer.cpp
// Implementation of the reusable lightbox image viewer (zoom / pan image +
// info panel in its own window). Shared by the markdown renderer and Album.
// Version: 1.4.0 - ZoomPanImage: GetShownImageRect
// Version: 1.3.0 - ZoomPanImage: sharp pixels from SetSharpPixelsFrom on - the natural-size
//   pixmap drawn with smoothing off, rather than one rasterised at the display size
// Version: 1.2.0 - ZoomPanImage: SetFitEnlarges, SetPanKeptInView (the pan
//   clamped to the image's edges, applied after every drag, zoom and resize)
// Version: 1.1.0
// Last Modified: 2026-12-27
// V1.1.0: Animated images (GIF / animated WebP) now play in the lightbox — the
//   zoom / pan surface steps them with a UCImageAnimationController and draws
//   the controller's current frame, so zoom / pan apply to the live animation.
// Author: UltraCanvas Framework

#include "UltraCanvasImageViewer.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasApplication.h"
#include <algorithm>

namespace UltraCanvas {

// ===== ZOOM / PAN IMAGE =====

    UltraCanvasZoomPanImage::UltraCanvasZoomPanImage(const std::string& elemId)
        : UltraCanvasUIElement(elemId, 0.0f, 0.0f, 0.0f, 0.0f) {
        SetMouseCursor(UCMouseCursor::SizeAll);
        animator.onFrameChanged = [this]() { RequestRedraw(); };
    }

    void UltraCanvasZoomPanImage::SetImage(std::shared_ptr<UCImage> img) {
        image = std::move(img);
        // Animated sources (GIF / animated WebP) auto-play, matching
        // UltraCanvasImageElement; stills clear any previous animation.
        animator.SetAnimation(nullptr);
        if (image && image->IsValid() && image->IsAnimated()) {
            auto anim = image->GetAnimation();   // lazy full decode, shared + cached
            if (anim && anim->GetFrameCount() > 1) {
                animator.SetAnimation(anim);
                animator.Play();
            }
        }
        needsFit = true;
        RequestRedraw();
    }

    void UltraCanvasZoomPanImage::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
        if (!IsVisible()) return;
        const Rect2Df b = GetLocalBounds();
        if (b.width <= 0 || b.height <= 0) return;

        ctx->PushState();
        ctx->ClipRect(Rect2Dd(b.x, b.y, b.width, b.height));
        ctx->DrawFilledRectangle(Rect2Dd(b.x, b.y, b.width, b.height), canvasColor, 0.0f);

        if (image && image->IsValid()) {
            const double iw = std::max(1, image->GetWidth());
            const double ih = std::max(1, image->GetHeight());
            const double fit = StartScale(b, iw, ih);
            if (needsFit) { zoom = 1.0; panX = panY = 0.0; needsFit = false; }
            const double s     = fit * zoom;
            const double dispW = iw * s;
            const double dispH = ih * s;
            // A drag, a zoom or a smaller view may have taken it off the view
            KeepPanInView(b, dispW, dispH);
            const double left  = b.width  * 0.5 + panX - dispW * 0.5;
            const double top   = b.height * 0.5 + panY - dispH * 0.5;
            // Sharp pixels: the image's own pixels, scaled up by the context
            // with smoothing off. (A pixmap made at the display size would
            // already be smoothed, whatever the context's setting.)
            const bool sharp = sharpPixelsFrom > 0.0 && s >= sharpPixelsFrom;
            const bool smoothBefore = ctx->GetImageSmoothing();
            if (sharp) ctx->SetImageSmoothing(false);
            if (auto framePm = animator.GetCurrentFramePixmap()) {
                // Animated image: draw the controller's current frame; the
                // zoom / pan transform applies to the running animation.
                ctx->DrawPixmap(*framePm, Rect2Dd(left, top, dispW, dispH),
                                ImageFitMode::Fill);
            } else if (sharp) {
                if (auto natural = image->GetPixmap(static_cast<int>(iw), static_cast<int>(ih),
                                                    ImageFitMode::Fill, 1.0f)) {
                    ctx->DrawPixmap(*natural, Rect2Dd(left, top, dispW, dispH), ImageFitMode::Fill);
                }
            } else {
                ctx->DrawImage(*image, Rect2Dd(left, top, dispW, dispH), ImageFitMode::Fill);
            }
            if (sharp) ctx->SetImageSmoothing(smoothBefore);
        }
        ctx->PopState();
    }

    bool UltraCanvasZoomPanImage::OnEvent(const UCEvent& event) {
        switch (event.type) {
            case UCEventType::MouseWheel:
                return HandleZoom(event);
            case UCEventType::MouseDown:
                if (Contains(event.pointer)) {
                    dragging = true;
                    lastX = event.pointer.x;
                    lastY = event.pointer.y;
                    // Capture so the drag keeps tracking even when the pointer
                    // leaves the element bounds.
                    if (auto* app = UltraCanvasApplication::GetInstance()) {
                        app->CaptureMouse(this);
                    }
                    return true;
                }
                return false;
            case UCEventType::MouseMove:
                if (dragging) {
                    panX += event.pointer.x - lastX;
                    panY += event.pointer.y - lastY;
                    lastX = event.pointer.x;
                    lastY = event.pointer.y;
                    if (image && image->IsValid()) {
                        // Clamped now, not only at the next frame, so a drag
                        // past the edge does not have to be undone first
                        const Rect2Df b = GetLocalBounds();
                        const double iw = std::max(1, image->GetWidth());
                        const double ih = std::max(1, image->GetHeight());
                        const double s = StartScale(b, iw, ih) * zoom;
                        KeepPanInView(b, iw * s, ih * s);
                    }
                    RequestRedraw();
                    return true;
                }
                return false;
            case UCEventType::MouseUp:
                if (dragging) {
                    dragging = false;
                    if (auto* app = UltraCanvasApplication::GetInstance()) {
                        app->ReleaseMouse();
                    }
                    return true;
                }
                return false;
            case UCEventType::MouseDoubleClick:
                needsFit = true;   // reset to fit-to-view
                RequestRedraw();
                return true;
            default:
                return false;
        }
    }

    bool UltraCanvasZoomPanImage::HandleZoom(const UCEvent& event) {
        if (!image || !image->IsValid()) return false;
        if (!zoomAnim.IsBound()) {
            zoomAnim.Bind([this](double f) { ApplyZoomFactorAtCursor(f, zoomCursor); },
                          [this] { RequestRedraw(); });
        }
        zoomCursor = Point2Di(event.pointer.x, event.pointer.y);
        zoomAnim.ZoomBy((event.wheelDelta > 0) ? 1.15 : (1.0 / 1.15), zoom, 1.0, 40.0);
        return true;
    }

    // One zoom step about the cursor: the image point under it stays fixed. A
    // wheel notch is eased in as a run of these (UltraCanvasSmoothZoom), and
    // applying them in a row about the same cursor is exactly applying their
    // product once.
    void UltraCanvasZoomPanImage::ApplyZoomFactorAtCursor(double factor,
                                                          const Point2Di& cursor) {
        if (!image || !image->IsValid()) return;
        const Rect2Df b = GetLocalBounds();
        const double iw = std::max(1, image->GetWidth());
        const double ih = std::max(1, image->GetHeight());
        const double fit = StartScale(b, iw, ih);
        if (fit <= 0.0) return;

        const double sOld    = fit * zoom;
        const double leftOld = b.width  * 0.5 + panX - iw * sOld * 0.5;
        const double topOld  = b.height * 0.5 + panY - ih * sOld * 0.5;
        // Image-space point under the cursor — kept fixed across the zoom.
        const double imgX = (cursor.x - leftOld) / sOld;
        const double imgY = (cursor.y - topOld)  / sOld;

        double newZoom = std::max(1.0, std::min(zoom * factor, 40.0));
        // Cap the rasterized size so very large SVG zooms stay responsive.
        // Sharp pixels are drawn from the natural-size pixmap, so nothing of
        // the display size is rasterised and the cap does not apply there.
        const double maxDim = 8000.0;
        const bool sharpThere = sharpPixelsFrom > 0.0 && fit * newZoom >= sharpPixelsFrom;
        if (!sharpThere && (iw * fit * newZoom > maxDim || ih * fit * newZoom > maxDim)) {
            newZoom = std::max(1.0, std::min(maxDim / (iw * fit), maxDim / (ih * fit)));
        }
        if (newZoom == zoom) return;
        zoom = newZoom;

        const double sNew = fit * zoom;
        panX = (cursor.x - b.width  * 0.5) - (imgX * sNew - iw * sNew * 0.5);
        panY = (cursor.y - b.height * 0.5) - (imgY * sNew - ih * sNew * 0.5);
        KeepPanInView(b, iw * sNew, ih * sNew);
    }

    Rect2Dd UltraCanvasZoomPanImage::GetShownImageRect() const {
        const Rect2Df b = GetLocalBounds();
        if (!image || !image->IsValid() || b.width <= 0 || b.height <= 0) return Rect2Dd(0, 0, 0, 0);
        const double iw = std::max(1, image->GetWidth());
        const double ih = std::max(1, image->GetHeight());
        // A view about to be fitted (a new picture, a double-click) is
        // answered as it will be drawn
        const double s = StartScale(b, iw, ih) * (needsFit ? 1.0 : zoom);
        const double left = b.width  * 0.5 + (needsFit ? 0.0 : panX) - iw * s * 0.5;
        const double top  = b.height * 0.5 + (needsFit ? 0.0 : panY) - ih * s * 0.5;
        return Rect2Dd(left, top, iw * s, ih * s);
    }

    double UltraCanvasZoomPanImage::StartScale(const Rect2Df& b, double iw, double ih) const {
        const double fit = std::min(b.width / iw, b.height / ih);
        return fitEnlarges ? fit : std::min(fit, 1.0);
    }

    // On each axis: an image narrower than the view is centred on it, a wider
    // one keeps its edges at or beyond the view's. The pan is the image
    // centre's offset from the view centre, so the room on an axis is half
    // of what the image overhangs the view by.
    void UltraCanvasZoomPanImage::KeepPanInView(const Rect2Df& b, double shownW, double shownH) {
        if (!panKeptInView) {
            canPan = true;
            return;
        }
        const double roomX = std::max(0.0, (shownW - b.width) * 0.5);
        const double roomY = std::max(0.0, (shownH - b.height) * 0.5);
        panX = std::clamp(panX, -roomX, roomX);
        panY = std::clamp(panY, -roomY, roomY);
        // Half a pixel of overhang is rounding, not something to drag
        canPan = roomX > 0.5 || roomY > 0.5;
    }

    UCMouseCursor UltraCanvasZoomPanImage::GetMouseCursor() const {
        if (panKeptInView && !canPan && !dragging) return UCMouseCursor::Default;
        return UltraCanvasUIElement::GetMouseCursor();
    }

// ===== LIGHTBOX VIEWER WINDOW =====

    void UltraCanvasImageViewer::Close() {
        if (window) {
            window->Close();
            window.reset();
        }
    }

    void UltraCanvasImageViewer::Show(const std::string& imagePath,
                                      const ImageViewerInfo& info,
                                      UltraCanvasWindowBase* host,
                                      const Color& imageBackground) {
        // Reuse a single window: close any previous one before opening anew.
        Close();

        WindowConfig cfg;
        cfg.title     = info.title.empty() ? "Image" : info.title;
        cfg.type      = WindowType::Standard;   // an explicit, movable/resizable window
        cfg.resizable = true;
        // Position the viewer over the host window so it opens where the user is
        // looking rather than at the screen origin.
        if (host) {
            cfg.width  = std::max(640, (int)host->GetWidth());
            cfg.height = std::max(480, (int)host->GetHeight());
            int hx = 0, hy = 0;
            host->GetWindowPosition(hx, hy);
            cfg.x = hx;
            cfg.y = hy;
            cfg.parentWindow = host;
        } else {
            cfg.width  = 1040;
            cfg.height = 720;
        }
        window = CreateWindow(cfg);
        if (!window) return;
        window->SetBackgroundColor(Color(22, 22, 26, 255));
        window->layout.SetFlexColumn()
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

        // Image area: fills the top, zoom + pan enabled.
        auto image = std::make_shared<UltraCanvasZoomPanImage>("ImageViewerImage");
        image->SetCanvasColor(imageBackground);
        image->LoadFromFile(imagePath);
        image->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        window->AddChild(image);

        // Info panel pinned below the image.
        auto panel = std::make_shared<UltraCanvasContainer>("ImageViewerPanel");
        panel->SetBackgroundColor(Color(30, 30, 36, 255));
        panel->layout.SetFlexColumn().SetFlexGap(4)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        panel->SetPadding(12, 18, 12, 18);
        panel->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        if (!info.title.empty()) {
            auto titleLbl = std::make_shared<UltraCanvasLabel>("ImageViewerTitle", 0, 0, 0, 26);
            titleLbl->SetText(info.title);
            titleLbl->SetFontSize(18);
            titleLbl->SetFontWeight(FontWeight::Bold);
            titleLbl->SetTextColor(Color(245, 245, 248, 255));
            titleLbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            panel->AddChild(titleLbl);
        }

        if (!info.subtitle.empty()) {
            auto subLbl = std::make_shared<UltraCanvasLabel>("ImageViewerSubtitle", 0, 0, 0, 18);
            subLbl->SetText(info.subtitle);
            subLbl->SetFontSize(12);
            subLbl->SetTextColor(Color(170, 170, 178, 255));
            subLbl->SetWrap(TextWrap::WrapWord);
            subLbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            panel->AddChild(subLbl);
        }

        if (!info.description.empty()) {
            auto descLbl = std::make_shared<UltraCanvasLabel>("ImageViewerDescription", 0, 0, 0, 48);
            descLbl->SetText(info.description);
            descLbl->SetFontSize(13);
            descLbl->SetTextColor(Color(214, 214, 220, 255));
            descLbl->SetWrap(TextWrap::WrapWord);
            descLbl->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            panel->AddChild(descLbl);
        }

        if (!info.hint.empty()) {
            auto hint = std::make_shared<UltraCanvasLabel>("ImageViewerHint", 0, 0, 0, 16);
            hint->SetText(info.hint);
            hint->SetFontSize(10);
            hint->SetTextColor(Color(120, 120, 128, 255));
            hint->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
            panel->AddChild(hint);
        }

        window->AddChild(panel);

        // Esc closes the viewer.
        window->eventCallback = [this](const UCEvent& event) {
            if (event.type == UCEventType::KeyUp && event.virtualKey == UCKeys::Escape) {
                Close();
                return true;
            }
            return false;
        };

        window->Show();
        // Reassert the position after Show: some X11 window managers ignore the
        // create-time coordinates for top-level windows, so move it over the host
        // window explicitly once it exists.
        if (host) {
            window->SetWindowPosition(cfg.x, cfg.y);
        }
    }

} // namespace UltraCanvas
