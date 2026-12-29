// include/UltraCanvasImageViewer.h
// Reusable lightbox image viewer: a zoomable / pannable image above a dark
// info panel, opened in its own window. Shared by the markdown renderer's
// image-click action and the Album photo viewer.
// Version: 1.5.0 - ZoomPanImage: GetShownImageRect, for marks a host draws over the picture
// Version: 1.4.0 - ZoomPanImage: a finger's drag pans the image; it never scrolls the view around it
// Version: 1.3.0 - ZoomPanImage: SetSharpPixelsFrom (each pixel a hard-edged square once
//   enlarged that far, as a paint program shows it)
// Version: 1.2.0 - ZoomPanImage: SetFitEnlarges (a small image starts at its own
//   size) and SetPanKeptInView (moves only while zoomed past the view, never
//   off it); GetZoom
// Version: 1.1.0
// Last Modified: 2026-12-27
// V1.1.0: Animated images (GIF / animated WebP) now play in the lightbox — the
//   zoom / pan surface steps them with a UCImageAnimationController, matching
//   UltraCanvasImageElement.
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasUIElement.h"
#include "UltraCanvasSmoothScroll.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasImageAnimation.h"
#include <algorithm>
#include <string>
#include <memory>

namespace UltraCanvas {

// ===== ZOOMABLE / PANNABLE IMAGE SURFACE =====
// Starts fit-to-view; the mouse wheel zooms about the cursor, dragging pans
// (with mouse capture so the drag survives leaving the element) and a
// double-click resets to fit. The image is re-rasterized at the displayed size
// each frame, so vector sources (SVG) stay crisp at any zoom. A solid canvas is
// painted behind the image first, so artwork that uses transparency composites
// over a known colour instead of whatever sits behind the element.
class UltraCanvasZoomPanImage : public UltraCanvasUIElement {
public:
    explicit UltraCanvasZoomPanImage(const std::string& elemId = "ZoomPanImage");

    void SetImage(std::shared_ptr<UCImage> img);
    void LoadFromFile(const std::string& path) { SetImage(UCImage::Get(path)); }
    // Backdrop painted behind the image (default white) so transparent artwork
    // reads correctly.
    void SetCanvasColor(const Color& c) { canvasColor = c; RequestRedraw(); }
    void ResetView() { needsFit = true; RequestRedraw(); }
    // Whether fit-to-view enlarges an image smaller than the view (default
    // true). Off, a small image starts at its own size - as ImageFitMode::
    // ScaleDown shows it - and the wheel zooms in from there.
    void SetFitEnlarges(bool enlarge) { fitEnlarges = enlarge; needsFit = true; RequestRedraw(); }
    // Keep the image in view (default false: it can be dragged anywhere).
    // On, an axis on which the image fits the view stays centred, and on an
    // axis where it is larger its edges never come inside the view's: an
    // image shown whole does not move, a zoomed one moves as far as its
    // edges, and the cursor says which (four arrows only when it can move).
    void SetPanKeptInView(bool keep) { panKeptInView = keep; RequestRedraw(); }
    // Sharp pixels: drawn at `scale` screen pixels per image pixel or more
    // (2.0 is the usual choice), every image pixel is a hard-edged square
    // instead of being blended into its neighbours, so a screenshot can be
    // read pixel by pixel. 0 (the default) keeps the image smooth at every
    // zoom. Meant for bitmaps: a vector source (SVG) is then shown as its
    // natural-size raster, in squares, instead of being drawn sharp at the
    // zoom. While it is on, the size cap that keeps a vector source's
    // re-rasterising quick does not limit zooming past `scale`.
    void SetSharpPixelsFrom(double scale) { sharpPixelsFrom = std::max(0.0, scale); RequestRedraw(); }
    // The zoom now, as a multiple of the starting scale (1.0 == the start)
    double GetZoom() const { return zoom; }
    // Where the picture lies in the element now (element-local, reaching past
    // the view when zoomed): a point (x, y) of a picture of width W is drawn
    // at rect.x + x * rect.width / W. For marks a subclass draws over it in
    // Render, after this class's own. Empty without a picture.
    Rect2Dd GetShownImageRect() const;

    void Render(IRenderContext* ctx, const Rect2Df& dirtyRect) override;
    bool OnEvent(const UCEvent& event) override;
    // A finger's drag that starts here is this element's own, never a
    // scroll of the view around it (UltraCanvasUIElement).
    bool ClaimsTouchDrag(const Point2Di& pressInWindow, int dx, int dy) const override {
        (void)pressInWindow; (void)dx; (void)dy;
        return true;
    }
    UCMouseCursor GetMouseCursor() const override;

private:
    bool HandleZoom(const UCEvent& event);
    void ApplyZoomFactorAtCursor(double factor, const Point2Di& cursor);
    // The scale zoom 1.0 shows the image at: fit-to-view, no larger than
    // 1:1 when fitEnlarges is off
    double StartScale(const Rect2Df& bounds, double imageW, double imageH) const;
    // With panKeptInView: the pan brought back so the image stays in view
    void KeepPanInView(const Rect2Df& bounds, double shownW, double shownH);

    std::shared_ptr<UCImage> image;
    // Steps animated images (GIF / animated WebP) on the app timer; zoom and
    // pan apply to the running animation. Holds no animation for stills.
    UCImageAnimationController animator;
    Color  canvasColor = Color(255, 255, 255, 255);
    bool   needsFit = true;
    double zoom = 1.0;            // multiple of the fit scale (1.0 == fit-to-view)
    // Wheel zoom eases in instead of stepping: the animator hands out a series
    // of small factors which ApplyZoomFactorAtCursor() applies with the same
    // maths a single one used (see UltraCanvasSmoothScroll.h).
    UltraCanvasSmoothZoom zoomAnim;
    Point2Di zoomCursor;
    double panX = 0.0, panY = 0.0;
    bool   fitEnlarges = true;
    bool   panKeptInView = false;
    double sharpPixelsFrom = 0.0; // screen pixels per image pixel from which they are drawn hard; 0 = never
    bool   canPan = true;         // the image is larger than the view on an axis (panKeptInView)
    bool   dragging = false;
    double lastX = 0.0, lastY = 0.0;
};

// ===== LIGHTBOX INFO PANEL TEXT =====
// Empty fields are omitted from the panel (except the hint, which has a
// default). subtitle is typically a source, author or file path.
struct ImageViewerInfo {
    std::string title;
    std::string subtitle;
    std::string description;
    std::string hint = "Scroll to zoom \xC2\xB7 drag to pan \xC2\xB7 double-click to reset \xC2\xB7 Esc to close";
};

// ===== LIGHTBOX VIEWER WINDOW =====
// Opens an image at full size in its own window: the image fills the top (zoom +
// pan) above a dark info panel. A single window instance is reused across calls.
// Closes on Esc.
class UltraCanvasImageViewer {
public:
    // Show imagePath in the lightbox. When host is given the window opens over it
    // (same monitor / position) and is owned by it; otherwise it is centred at a
    // default size. imageBackground is the canvas painted behind the image.
    void Show(const std::string& imagePath, const ImageViewerInfo& info,
              UltraCanvasWindowBase* host = nullptr,
              const Color& imageBackground = Color(255, 255, 255, 255));
    void Close();
    bool IsOpen() const { return window != nullptr; }

private:
    std::shared_ptr<UltraCanvasWindow> window;
};

} // namespace UltraCanvas
