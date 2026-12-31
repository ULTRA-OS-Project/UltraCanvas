// include/UltraCanvasRenderContext.h
// Cross-platform rendering interface with improved context management
// Version: 2.17.0 - GetOrCreateDocumentTextLayout: CreateDocumentTextLayout's layout, kept
// Version: 2.16.1 - DrawPartOfImage draws nothing for a picture with no pixmap (gone, or its pixels
//                   undecodable), where it dereferenced the null pixmap and crashed
// Version: 2.16.0 - ITextLayout::SetBaseDirection: a paragraph laid out right to left whatever its first letter
// Version: 2.15.0 - ITextLayout::GetCursorRect: the strong cursor in fractional pixels (GetCursorPos rounds
//                   toward zero)
// Version: 2.14.0 - LayoutLineExtent::fontHeight: the height of a line's fonts, line gap included, which a
//                   line spacing factor multiplies
// Version: 2.13.0 - CreateDocumentTextLayout (glyphs where the font puts them) and TextAttributeFactory::CreateFontFeatures
// Version: 2.12.0 - TextAttributeFactory::CreateLetterSpacing takes fractional pixels
// Version: 2.11.0 - GetFontStyle: the font DrawText draws in now; TextTopCentredOnCaps(row) in it;
//                   ITextLayout::GetCapHeight measures the font the text starts in, font attributes included
// Version: 2.10.0 - CreateTextLayout counts the layouts it made (TextLayoutsCreated) and calls the
//                   backend's MakeTextLayout; FontStyle compares equal
// Version: 2.9.0 - CompositeToSurfaceWithOpacity: an alpha-blended composite at an
//                  opacity (popups with rounded corners and a drop shadow fade in with it)
// Version: 2.8.1 - default bodies mark unused parameters (void): no -Wunused-parameter
// Version: 2.8.0 - GetLineBoxHeight: a line of a font's height in fractional pixels
//                  (GetTextLineHeight cuts it to whole ones), cached per font
// Version: 2.7.0 - FlushToSurfaceWithOpacity: a flush mixed with the destination
//                  (the window fades popups in with it)
// Version: 2.6.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_RENDER_CONTEXT_H
#define ULTRACANVAS_RENDER_CONTEXT_H

#include "UltraCanvasCommonTypes.h"
#include "UltraCanvasImage.h"
#include <thread>
#include <unordered_map>
#include <memory>
#include <array>
#include <iostream>
#include <mutex>
#include <stack>
#include <cmath>
#include <algorithm>

namespace UltraCanvas {
    class ITextLayout;
// ===== GRADIENT STRUCTURES =====
    struct GradientStop {
        double position;    // 0.0 to 1.0
        Color color;

        GradientStop(double pos = 0.0f, const Color& col = Colors::Black)
                : position(pos), color(col) {}
    };

    enum class GradientType {
        Linear,
        Radial,
        Conic
    };

    struct Gradient {
        GradientType type;
        Point2Dd startPoint;
        Point2Dd endPoint;
        double radius1, radius2;  // For radial gradients
        std::vector<GradientStop> stops;

        Gradient(GradientType gradType = GradientType::Linear) : type(gradType) {
            radius1 = radius2 = 0;
        }
    };
// ===== DRAWING STYLES =====
    enum class FillMode {
        Solid,
        Gradient
    };

    enum class StrokeStyle {
        Solid,
        Dashed,
        Gradient,
        Custom
    };

    enum class LineCap {
        Butt,
        Round,
        Square
    };

    enum class LineJoin {
        Miter,
        Round,
        Bevel
    };

    enum class FillRule {
        NonZero,
        EvenOdd
    };

    // ===== COMPOSITING =====
    // The PDF / CSS / SVG blend modes. How a drawing operation combines with
    // what is already on the surface; Normal is source-over.
    enum class BlendMode {
        Normal, Multiply, Screen, Overlay, Darken, Lighten, ColorDodge, ColorBurn,
        HardLight, SoftLight, Difference, Exclusion, Hue, Saturation, Color, Luminosity
    };

    // What a pattern paints outside its own extent (an image outside its
    // tile, a gradient beyond its last stop): the edge colour, tiles,
    // mirrored tiles, or nothing.
    // No enumerator may be named None: X11's Xlib.h defines None as a macro
    // and this header is reachable from platform code that includes X11.
    enum class PatternExtend { Pad, Repeat, Reflect, NoExtend };

    // Geometry antialiasing. None is what a pixel-exact tool wants; the
    // rest are quality hints a backend may treat alike.
    enum class AntialiasMode { DefaultQuality, NoAntialias, Gray, Subpixel, Fast, Good, Best };

    // One Coons patch of a mesh gradient: four corners in order round the
    // patch (repeat a corner for a triangle), two control points per side
    // in the same order (side 0 is corners 0->1, its controls are 0 and 1,
    // and so on), and a colour at each corner. With `hasControls` false
    // the sides are straight and the controls are ignored.
    struct MeshGradientPatch {
        std::array<Point2Dd, 4> corners;
        std::array<Point2Dd, 8> controls;
        std::array<Color, 4> colors;
        bool hasControls = false;
    };

    // A paint source: solid colours never need one, gradients, images and
    // captured groups do. The pattern owns its backend handle.
    class IPaintPattern {
    public:
        virtual ~IPaintPattern() = default;
        virtual void* GetHandle() = 0;
        // Places the pattern: the matrix maps pattern space (the coordinates
        // the pattern was created in) into user space, so it is the SVG
        // gradientTransform / patternTransform, applied on top of the CTM in
        // force when the pattern is painted. Backends without pattern
        // matrices ignore it.
        virtual void SetMatrix(double a, double b, double c, double d, double e, double f) {
            (void)a; (void)b; (void)c; (void)d; (void)e; (void)f;
        }
        virtual void SetExtend(PatternExtend extend) { (void)extend; }
    };

    enum class TextWrap {
        WrapNone,
        WrapWord,
        WrapChar,
        WrapWordChar
    };

    enum class FontWeight {
        Normal,
        Light,
        Bold,
        ExtraBold
    };

    enum class FontSlant {
        Normal,
        Italic,
        Oblique
    };

    enum class EllipsizeMode {
        EllipsizeNone,
        EllipsizeStart,
        EllipsizeMiddle,
        EllipsizeEnd
    };

    struct FontStyle {
        std::string fontFamily;             // Empty = use system default font
        double fontSize = 12.0f;
        FontWeight fontWeight = FontWeight::Normal;
        FontSlant fontSlant = FontSlant::Normal;

        std::string ToFontDesc();
        bool operator==(const FontStyle&) const = default;
    };

    struct TextStyle {
        TextAlignment alignment = TextAlignment::Left;
        VerticalAlignment verticalAlignment = VerticalAlignment::Top;
        double lineHeight = 1.2f;
        double letterSpacing = 0.0f;
        int indent = 0;
        TextWrap wrap = TextWrap::WrapWordChar;
        bool isMarkup = false;
    };

// ===== RENDERING STATE =====
    struct RenderState {
        FontStyle fontStyle;
        TextStyle textStyle;
//        Point2Dd translation;
//        double rotation = 0.0f;
//        Point2Dd scale = Point2Dd(1.0f, 1.0f);
        double globalAlpha = 1.0f;
        BlendMode blendMode = BlendMode::Normal;

        std::shared_ptr<IPaintPattern> fillSourcePattern = nullptr;
        std::shared_ptr<IPaintPattern> strokeSourcePattern = nullptr;
        std::shared_ptr<IPaintPattern> textSourcePattern = nullptr;
//        std::shared_ptr<IPaintPattern> currentSourcePattern = nullptr;
        Color fillSourceColor = Colors::Transparent;
        Color strokeSourceColor = Colors::Transparent;
        Color textSourceColor = Colors::Transparent;
//        Color currentSourceColor = Colors::Transparent;
    };


    typedef void* NativeSurfacePtr;

// ===== UNIFIED RENDERING INTERFACE =====
    class IRenderContext {
    public:
        virtual ~IRenderContext() = default;

        virtual bool CreateSurface(const Size2Di & sz, NativeSurfacePtr similarToSurface) = 0;
//        virtual NativeSurface* GetNativeSurface() const = 0;
        virtual bool ResizeSurface(const Size2Di& sz) = 0;
        virtual Size2Di GetSurfaceSize() const = 0;
        virtual void FlushToSurface(NativeSurfacePtr flushToSurface, const Point2Dd& pos) = 0;

        // FlushToSurface at an opacity: each destination pixel moves towards
        // this surface's by `opacity`, dest + (source - dest) * opacity. At 1
        // it is exactly FlushToSurface, at 0 the destination is left alone, and
        // in between what is already on `flushToSurface` shows through - the
        // window fades a popup in over its content with this. The base
        // fallback is a plain flush: a backend that cannot blend draws the
        // surface opaque rather than not at all.
        virtual void FlushToSurfaceWithOpacity(NativeSurfacePtr flushToSurface, const Point2Dd& pos,
                                               double opacity) {
            (void)opacity;
            FlushToSurface(flushToSurface, pos);
        }

        // Alpha-blend (OVER) this context's surface onto `flushToSurface` at
        // `pos`. Unlike FlushToSurface — a raw copy that would overwrite the
        // destination under transparent pixels — this preserves the content
        // beneath. Used for small overlays such as the shared caret. The base
        // fallback is a plain flush, which is correct for fully opaque surfaces.
        virtual void CompositeToSurface(NativeSurfacePtr flushToSurface, const Point2Dd& pos) {
            FlushToSurface(flushToSurface, pos);
        }

        // CompositeToSurface at an opacity: the surface is blended OVER the
        // destination with its alpha scaled by `opacity`, so pixels it leaves
        // transparent (a rounded corner, a shadow's fringe) keep what is
        // beneath at every step of a fade, where FlushToSurfaceWithOpacity
        // would mix them towards transparent. At 1 it is CompositeToSurface,
        // at 0 the destination is left alone. The base fallback ignores the
        // opacity rather than not drawing at all.
        virtual void CompositeToSurfaceWithOpacity(NativeSurfacePtr flushToSurface, const Point2Dd& pos,
                                                   double opacity) {
            if (opacity > 0.0) CompositeToSurface(flushToSurface, pos);
        }

        // Copy only `region` (in this surface's coordinates) onto
        // `flushToSurface`, placing its top-left corner at `destPos`. Lets the
        // window compositor restore just the pixels under the caret instead of
        // re-blitting the whole content surface. The base fallback flushes the
        // full surface offset so that `region` still lands at `destPos`.
        virtual void FlushRegionToSurface(NativeSurfacePtr flushToSurface,
                                          const Rect2Dd& region, const Point2Dd& destPos) {
            FlushToSurface(flushToSurface, {destPos.x - region.x, destPos.y - region.y});
        }

        // Backing-store scale of the surface this context renders into:
        // 1.0 on standard displays, 2.0 on Retina, etc. Drawing always
        // happens in logical (point) coordinates regardless — this is purely
        // a hint for picking pre-rasterized resource sizes (e.g. the SVG/
        // pixmap cache rasterizes at logical_size * device_scale so icons
        // stay crisp on HiDPI). Default 1.0 keeps non-HiDPI back-ends working.
        virtual float GetDeviceScale() const { return 1.0f; }

        // ===== STATE MANAGEMENT =====
        virtual void PushState() = 0;
        virtual void PopState() = 0;
        virtual void ResetState() = 0;

        // ===== TRANSFORMATION =====
        virtual void Translate(double x, double y) = 0;
        void Translate(const Point2Dd& pos) { Translate(pos.x, pos.y); };
        virtual void Rotate(double angle) = 0;
        virtual void Scale(double sx, double sy) = 0;
        virtual void SetTransform(double a, double b, double c, double d, double e, double f) = 0; // set matrix to
        virtual void Transform(double a, double b, double c, double d, double e, double f) = 0; // adjust current matrix by this one
        virtual void ResetTransform() = 0;
        // The current transformation matrix in the same (a, b, c, d, e, f)
        // layout SetTransform takes: x' = a*x + c*y + e, y' = b*x + d*y + f.
        // The base returns the identity so backends without readback stay
        // valid; with it an editor can size handles and hairlines in device
        // pixels without tracking the view matrix by hand.
        virtual void GetTransform(double& a, double& b, double& c, double& d, double& e, double& f) const {
            a = 1; b = 0; c = 0; d = 1; e = 0; f = 0;
        }
        virtual Point2Dd UserToDevice(const Point2Dd& p) const { return p; }
        virtual Point2Dd DeviceToUser(const Point2Dd& p) const { return p; }
        // How long `devicePixels` is in user units under the current
        // transform (the mean of the two axes when the scale is not uniform).
        virtual double DeviceToUserDistance(double devicePixels) const { return devicePixels; }

        // ===== COMPOSITING =====
        // Blend mode for every following fill, stroke, text, image and
        // group paint until PopState() or another SetBlendMode(). Backends
        // without blend modes keep painting source-over.
        virtual void SetBlendMode(BlendMode mode) { (void)mode; }
        virtual BlendMode GetBlendMode() const { return BlendMode::Normal; }
        virtual void SetAntialias(AntialiasMode mode) { (void)mode; }

        // Groups. Everything drawn between BeginGroup() and the matching End*
        // call is rendered to an intermediate surface and then composited
        // as one: EndGroup(opacity) paints it with a uniform alpha (so
        // overlapping children do not double up), under the blend mode in
        // force at BeginGroup(); EndGroupAsPattern() hands it back as a paint
        // source instead (a mask, a pattern fill, a cached effect input);
        // EndGroupMasked(mask) paints it through `mask`'s alpha. Groups
        // nest and save/restore the state like PushState()/PopState().
        // Backends without groups draw straight through: EndGroup() and
        // EndGroupMasked() then paint nothing extra and EndGroupAsPattern()
        // returns nullptr.
        virtual void BeginGroup() {}
        virtual void EndGroup(double opacity = 1.0) { (void)opacity; }
        virtual std::shared_ptr<IPaintPattern> EndGroupAsPattern() { return nullptr; }
        virtual void EndGroupMasked(std::shared_ptr<IPaintPattern> mask) { (void)mask; EndGroup(1.0); }
        // Paints a pattern over the whole clip (a captured group, a tiled
        // image) with the given alpha.
        virtual void PaintPattern(std::shared_ptr<IPaintPattern> pattern, double opacity = 1.0) {
            (void)pattern; (void)opacity;
        }

        // ===== CLIPPING =====
        virtual void ClearClipRect() = 0;
        virtual void ClipRect(const Rect2Dd& rect) = 0;
        virtual void ClipPath() = 0;
        virtual void ClipRoundedRectangle(
                const Rect2Dd& rect,
                double borderTopLeftRadius, double borderTopRightRadius,
                double borderBottomRightRadius, double borderBottomLeftRadius) = 0;
//        virtual Rect2Dd GetClipRect() const = 0;

        // ===== BASIC SHAPES =====
        virtual void DrawLine(const Point2Dd& from, const Point2Dd& to) = 0;
        virtual void DrawRectangle(const Rect2Dd& rect) = 0;
        virtual void FillRectangle(const Rect2Dd& rect) = 0;
        virtual void DrawRoundedRectangle(const Rect2Dd & rect, double radius) = 0;
        virtual void FillRoundedRectangle(const Rect2Dd & rect, double radius) = 0;
        virtual void DrawRoundedRectangleWidthBorders(const Rect2Dd & rect,
                                                      bool fill,
                                                      double borderLeftWidth, double borderRightWidth,
                                                      double borderTopWidth, double borderBottomWidth,
                                                      const Color& borderLeftColor, const Color& borderRightColor,
                                                      const Color& borderTopColor, const Color& borderBottomColor,
                                                      double borderTopLeftRadius, double borderTopRightRadius,
                                                      double borderBottomRightRadius, double borderBottomLeftRadius,
                                                      const UCDashPattern& borderLeftPattern,
                                                      const UCDashPattern& borderRightPattern,
                                                      const UCDashPattern& borderTopPattern,
                                                      const UCDashPattern& borderBottomPattern) = 0;
        virtual void DrawCircle(const Point2Dd& center, double radius) = 0;
        virtual void FillCircle(const Point2Dd& center, double radius) = 0;
        virtual void DrawEllipse(const Rect2Dd& rect) = 0;
        virtual void FillEllipse(const Rect2Dd& rect) = 0;
        virtual void DrawArc(double x, double y, double radius, double startAngle, double endAngle) = 0;
        virtual void FillArc(double x, double y, double radius, double startAngle, double endAngle) = 0;

        virtual void DrawBezierCurve(const Point2Dd& start, const Point2Dd& cp1, const Point2Dd& cp2, const Point2Dd& end) = 0;
        virtual void DrawLinePath(const std::vector<Point2Dd>& points, bool closePath) = 0;
        virtual void FillLinePath(const std::vector<Point2Dd>& points) = 0;

        // PATH functions
        virtual void ClearPath() = 0;
        virtual void ClosePath() = 0;
        virtual void MoveTo(double x, double y) = 0;
        virtual void RelMoveTo(double x, double y) = 0;
        virtual void LineTo(double x, double y) = 0;
        virtual void RelLineTo(double x, double y) = 0;
        virtual void QuadraticCurveTo(double cpx, double cpy, double x, double y) = 0;
        virtual void BezierCurveTo(double cp1x, double cp1y, double cp2x, double cp2y, double x, double y) = 0;
        virtual void RelBezierCurveTo(double cp1x, double cp1y, double cp2x, double cp2y, double x, double y) = 0;
        virtual void Arc(double cx, double cy, double radius, double startAngle, double endAngle) = 0;
        virtual void ArcTo(double x1, double y1, double x2, double y2, double radius) = 0;
        virtual void Circle(double x, double y, double radius) = 0;
        virtual void Ellipse(double cx, double cy, double rx, double ry, double rotation) = 0;
        virtual void Rect(double x, double y, double width, double height) = 0;
        virtual void RoundedRect(double x, double y, double width, double height, double radius) = 0;

        virtual void FillPathPreserve() = 0;
        virtual void StrokePathPreserve() = 0;
        virtual Rect2Dd GetPathExtents() = 0;

        // Winding rule used by path fills and clips. Default NonZero; part
        // of the saved graphics state on backends that support it. The base
        // implementation ignores the call so existing backends stay valid.
        virtual void SetFillRule(FillRule rule) { (void)rule; }

        // Geometric hit testing against the current path: inside its fill
        // (under the fill rule) or under its stroke (with the current width,
        // caps, joins and dashes). Coordinates are user space. The stroke
        // extents are the path's extents grown by the stroke. Backends
        // without hit testing answer false and the path extents.
        virtual bool IsPointInFill(double x, double y) { (void)x; (void)y; return false; }
        virtual bool IsPointInStroke(double x, double y) { (void)x; (void)y; return false; }
        virtual Rect2Dd GetStrokeExtents() { return GetPathExtents(); }

        // Appends the outline of `text`, set in the current font, to the
        // current path with its layout origin at `pos` - the text as
        // geometry, to fill with a gradient or image, to clip to, to stroke,
        // or to convert to editable curves. AppendTextLayoutPath does the
        // same for a prepared layout. Backends without glyph outlines
        // append nothing.
        virtual void AppendTextPath(const std::string& text, const Point2Dd& pos) { (void)text; (void)pos; }
        virtual void AppendTextLayoutPath(ITextLayout& layout, const Point2Dd& pos) { (void)layout; (void)pos; }

        // === Gradient Methods ===
        virtual std::shared_ptr<IPaintPattern> CreateLinearGradientPattern(double x1, double y1, double x2, double y2,
                                                                           const std::vector<GradientStop>& stops) = 0;
        virtual std::shared_ptr<IPaintPattern> CreateRadialGradientPattern(double cx1, double cy1, double r1,
                                                                           double cx2, double cy2, double r2,
                                                                           const std::vector<GradientStop>& stops) = 0;
        // Radial gradient whose iso-colour lines are ellipses rather than
        // circles: the stops run from `centre` outwards, reaching position 1
        // at centre+major along one axis and at centre+minor along the other.
        // The two axis vectors need not be perpendicular or equal in length -
        // any affine image of a circle can be expressed - which is what vector
        // formats (XAR elliptical fills, SVG gradientTransform) need. The base
        // implementation degrades to a circular gradient of the major axis's
        // length, so backends without pattern matrices stay valid.
        virtual std::shared_ptr<IPaintPattern> CreateEllipticalGradientPattern(double cx, double cy,
                                                                               double majorX, double majorY,
                                                                               double minorX, double minorY,
                                                                               const std::vector<GradientStop>& stops) {
            (void)minorX; (void)minorY;
            const double r = std::sqrt(majorX * majorX + majorY * majorY);
            return CreateRadialGradientPattern(cx, cy, 0.0, cx, cy, r, stops);
        }
        // Image-backed paint: the image is fitted to anchorRect (Cover crops,
        // Fill stretches, Contain letterboxes) and, when repeat is set, tiles
        // outward from it. Use as fill/stroke paint to flood any path with a
        // graphic - non-rectangular shapes included. Backends without image
        // pattern support return nullptr; callers fall back to a plain fill.
        virtual std::shared_ptr<IPaintPattern> CreateImagePattern(const std::string& imagePath,
                                                                  const Rect2Dd& anchorRect,
                                                                  ImageFitMode fitMode = ImageFitMode::Cover,
                                                                  bool repeat = false) {
            (void)imagePath; (void)anchorRect; (void)fitMode; (void)repeat;
            return nullptr;
        }
        // A conic (angular) gradient: the stops run round `centre` from
        // `startAngle` to `endAngle` (radians, clockwise on screen). The
        // base returns nullptr; callers fall back to a flat fill.
        virtual std::shared_ptr<IPaintPattern> CreateConicGradientPattern(double cx, double cy,
                                                                          double startAngle, double endAngle,
                                                                          const std::vector<GradientStop>& stops) {
            (void)cx; (void)cy; (void)startAngle; (void)endAngle; (void)stops;
            return nullptr;
        }
        // A mesh gradient: any number of Coons patches, each with its own
        // corner colours; the pattern is transparent outside the patches.
        // What Xara's diamond, three- and four-colour fills and SVG 2 mesh
        // gradients are made of. The base returns nullptr.
        virtual std::shared_ptr<IPaintPattern> CreateMeshGradientPattern(const std::vector<MeshGradientPatch>& patches) {
            (void)patches;
            return nullptr;
        }
        // Image-backed paint from a pixmap already in memory (a decoded
        // image, a rendered group read back, a raster layer): the pixmap
        // is stretched to `anchorRect` and extends per `extend` outside it.
        // Use the pattern's SetMatrix for any other placement.
        virtual std::shared_ptr<IPaintPattern> CreatePixmapPattern(UCPixmap& pixmap, const Rect2Dd& anchorRect,
                                                                   PatternExtend extend = PatternExtend::Pad) {
            (void)pixmap; (void)anchorRect; (void)extend;
            return nullptr;
        }
        virtual void SetFillPaint(std::shared_ptr<IPaintPattern> pattern) = 0;
        virtual void SetFillPaint(const Color& color) = 0;
        virtual void SetStrokePaint(std::shared_ptr<IPaintPattern> pattern) = 0;
        virtual void SetStrokePaint(const Color& color) = 0;
        virtual void SetTextPaint(std::shared_ptr<IPaintPattern> pattern) = 0;
        virtual void SetTextPaint(const Color& color) = 0;

        virtual void SetCurrentPaint(const Color& color) = 0;
        virtual void SetCurrentPaint(std::shared_ptr<IPaintPattern> pattern) = 0;

        virtual void Fill() = 0;
        virtual void Stroke() = 0;


        // ===== STYLE MANAGEMENT =====
//        virtual void SetDrawingStyle(const DrawingStyle& style) = 0;
        // Fades everything drawn after it in this state - fills, strokes,
        // text and images alike - to `alpha` (0..1) of what it would be:
        // a colour's own alpha is scaled by it, a gradient and an image are
        // painted at it. PushState / PopState keep and restore it.
        virtual void SetAlpha(double alpha) = 0;
        virtual double GetAlpha() const = 0;
//        virtual const DrawingStyle& GetDrawingStyle() const = 0;

        // === Style Methods ===
        virtual void SetStrokeWidth(double width) = 0;
        virtual void SetLineCap(LineCap cap) = 0;
        virtual void SetLineJoin(LineJoin join) = 0;
        virtual void SetMiterLimit(double limit) = 0;
        virtual void SetLineDash(const UCDashPattern& pattern) = 0;

        // === Text Methods ===
        // A new layout for `text`, counted (TextLayoutsCreated) - the backend
        // makes it in MakeTextLayout. Defined out-of-line below, after
        // ITextLayout is a complete type. An inline body here instantiates
        // ~unique_ptr<ITextLayout> against the still-incomplete forward
        // declaration, which Clang (unlike GCC) rejects.
        std::unique_ptr<ITextLayout> CreateTextLayout(const std::string& text, bool isMarkup);
        std::unique_ptr<ITextLayout> CreateTextLayout();
        // A layout for a document's text: every glyph stays where its font
        // puts it, to a fraction of a pixel, where an interface's text has
        // them on whole pixels. Whole pixels make a word a per cent or two
        // narrower than the font says, and a paragraph then breaks its lines
        // elsewhere than in the program that wrote the document.
        std::unique_ptr<ITextLayout> CreateDocumentTextLayout(const std::string& text);
        // How many layouts CreateTextLayout made on this context: a test's
        // measure of an element's layout cache (UltraCanvasTextLayoutCache) -
        // "ten draws, one layout".
        unsigned long TextLayoutsCreated() const { return textLayoutsCreated; }
        virtual std::shared_ptr<ITextLayout> GetOrCreateTextLayout(const std::string& text, const Size2Di& sz, bool isMarkup) = 0;
        // CreateDocumentTextLayout's layout for `text` in the current font,
        // out of the same cache. For a drawing's text: its units need not be
        // pixels, and with letters on whole units a word in a drawing in
        // metres had them all on one spot.
        virtual std::shared_ptr<ITextLayout> GetOrCreateDocumentTextLayout(const std::string& text) {
            return GetOrCreateTextLayout(text, Size2Di(0, 0), false);
        }

        virtual void DrawTextLayout(ITextLayout &layout, const Point2Dd &pos) = 0;

        virtual void SetFontFace(const std::string& family, FontWeight fw, FontSlant fs) = 0;
        virtual void SetFontFamily(const std::string& family) = 0;
        virtual void SetFontSize(double size) = 0;
        virtual void SetFontWeight(FontWeight fw) = 0;
        virtual void SetFontSlant(FontSlant fs) = 0;
        virtual void SetTextLineHeight(double height) = 0;
        virtual void SetTextWrap(TextWrap wrap) = 0;

        void SetFontStyle(const FontStyle& style) {
            SetFontFace(style.fontFamily, style.fontWeight, style.fontSlant);
            SetFontSize(style.fontSize);
        }

        virtual const TextStyle& GetTextStyle() const = 0;
        // The font DrawText draws in now: what SetFontFace, SetFontSize and
        // SetFontStyle last set (restored by PopState).
        virtual const FontStyle& GetFontStyle() const = 0;
        virtual void SetTextStyle(const TextStyle& style) = 0;
        virtual void SetTextAlignment(TextAlignment align) = 0;
        virtual void SetTextVerticalAlignment(VerticalAlignment align) = 0;
        virtual void SetTextIsMarkup(bool isMarkup) = 0;

        virtual void FillText(const std::string& text, double x, double y) = 0;
        virtual void StrokeText(const std::string& text, double x, double y) = 0;

        // === Transform Methods ===

        // ===== TEXT RENDERING =====
        virtual void DrawText(const std::string &text, const Point2Dd &pos) = 0;
        virtual void DrawTextInRect(const std::string &text, const Rect2Dd &rect) = 0;
        // Same, but `text` is parsed as markup (<b>, <i>, <u>, <span>, …) when
        // isMarkup is true. The caller must escape &, < and > in the literal
        // parts. Used for accents such as the underlined mnemonic letter on a
        // button; the two-argument form always draws the string literally.
        virtual void DrawTextInRect(const std::string &text, const Rect2Dd &rect, bool isMarkup) {
            (void)isMarkup;
            DrawTextInRect(text, rect);
        }
        virtual Size2Di GetTextDimensions(const std::string &text, const Size2Di& explicitSize) = 0;
        Size2Di GetTextLineDimensions(const std::string& text) { return GetTextDimensions(text, {0, 0}); };
        int GetTextLineWidth(const std::string& text) { return GetTextLineDimensions(text).width; };
        int GetTextLineHeight(const std::string& text) { return GetTextLineDimensions(text).height; };

        virtual int GetTextIndexForXY(const std::string &text, int x, int y, int w = 0, int h = 0) = 0;

        // ===== IMAGE RENDERING =====
        // Interpolation used when a pixmap is drawn scaled. Smoothing (the
        // default) filters bilinearly; off draws nearest-neighbour, which is
        // what a bitmap editor wants above 200 % so pixels read as pixels.
        virtual void SetImageSmoothing(bool smooth) { (void)smooth; }
        virtual bool GetImageSmoothing() const { return true; }
        virtual void DrawPartOfPixmap(UCPixmap& pixmap, const Rect2Dd& srcRect, const Rect2Dd& destRect) = 0;
        virtual void DrawPixmap(UCPixmap& pixmap, const Rect2Dd& rect, ImageFitMode fitMode) = 0;
        // DrawMasked used mainly for B/W icons to replace non-transparent areas by specfied color
        virtual void DrawMask(const Color& drawColor, UCPixmap& mask, const Rect2Dd& rect, ImageFitMode fitMode) = 0;

        virtual void Clear(const Color& color) = 0;

        // ===== UTILITY FUNCTIONS =====
        virtual void* GetNativeContext() = 0;

        void DrawLine(const Point2Dd& start, const Point2Dd& end, const Color &col) {
            SetStrokePaint(col);
            DrawLine(start, end);
        }

        void DrawImage(UCImage& img, const Point2Dd& pos) {
            auto pixmap = img.GetPixmap(0, 0, ImageFitMode::Contain, GetDeviceScale());
            if (pixmap) {
                DrawPixmap(*pixmap,
                    Rect2Dd(pos.x, pos.y, pixmap->GetWidth(), pixmap->GetHeight()),
                    ImageFitMode::NoScale);
            }
        }

        void DrawImage(const std::string& imagePath, const Point2Dd& pos) {
            auto img = UCImage::Get(imagePath);
            if (img) {
                DrawImage(*img, pos);
            }
        }

        void DrawImage(UCImage& img, const Rect2Dd& rect, ImageFitMode fitMode) {
            auto pixmap = img.GetPixmap(static_cast<int>(rect.width),
                                        static_cast<int>(rect.height), fitMode,
                                        GetDeviceScale());
            if (pixmap) {
                DrawPixmap(*pixmap, rect, fitMode);
            }
        }
        void DrawImage(const std::string& imagePath, const Rect2Dd& rect, ImageFitMode fitMode) {
            auto img = UCImage::Get(imagePath);
            if (img) {
                DrawImage(*img, rect, fitMode);
            }
        }

        void DrawMask(const Color& drawColor, UCImage& img, const Point2Dd& pos) {
            auto pixmap = img.GetPixmap(0, 0, ImageFitMode::Contain, GetDeviceScale());
            if (pixmap) {
                DrawMask(drawColor, *pixmap,
                    Rect2Dd(pos.x, pos.y, pixmap->GetWidth(), pixmap->GetHeight()),
                    ImageFitMode::NoScale);
            }
        }

        void DrawMask(const Color& drawColor, const std::string& imagePath, const Point2Dd& pos) {
            auto img = UCImage::Get(imagePath);
            if (img) {
                DrawMask(drawColor, *img, pos);
            }
        }
        
        void DrawMask(const Color& drawColor, UCImage& img, const Rect2Dd& rect, ImageFitMode fitMode) {
            auto pixmap = img.GetPixmap(static_cast<int>(rect.width),
                                        static_cast<int>(rect.height), fitMode,
                                        GetDeviceScale());
            if (pixmap) {
                DrawMask(drawColor, *pixmap.get(), rect, fitMode);
            }
        }

        void DrawMask(const Color& drawColor, const std::string& imagePath, const Rect2Dd& rect, ImageFitMode fitMode) {
            auto img = UCImage::Get(imagePath);
            if (img) {
                DrawMask(drawColor, *img, rect, fitMode);
            }
        }
        
        // srcRect is in the picture's own pixels. A picture with no pixmap -
        // a file that is gone, one whose header reads but whose pixels do not
        // decode (a PNG cut short, a HEIC without its decoder) - draws nothing.
        void DrawPartOfImage(const std::string& imagePath, const Rect2Dd& srcRect, const Rect2Dd& destRect) {
            auto img = UCImage::Get(imagePath);
            if (img) {
                DrawPartOfImage(*img, srcRect, destRect);
            }
        }

        void DrawPartOfImage(UCImage& img, const Rect2Dd& srcRect, const Rect2Dd& destRect) {
            auto pixmap = img.GetPixmap(0, 0, ImageFitMode::Contain, GetDeviceScale());
            if (pixmap) {
                DrawPartOfPixmap(*pixmap, srcRect, destRect);
            }
        }

        Point2Di GetTextDimension(const std::string& text) {
            Size2Di sz = GetTextLineDimensions(text);
            return Point2Di(sz.width, sz.height);
        }

        Point2Dd CalculateCenteredTextPosition(const std::string& text, const Rect2Dd& bounds) {
            Size2Di sz = GetTextLineDimensions(text);
            return Point2Dd(
                    bounds.x + (bounds.width - static_cast<float>(sz.width)) / 2,     // Center horizontally
                    bounds.y + (bounds.height - static_cast<float>(sz.height)) / 2   // Center vertically (baseline adjusted)
            );
        }

        // A stroke is centred on its path, so an outline of width w along a
        // rectangle with whole-pixel edges lies half outside it and is smeared
        // over two rows of pixels on each side: a 1px border came out as a
        // 2px grey haze. Inset the path by w / 2 and the stroke's outer edge
        // lands exactly on the rectangle's edge, on whole pixels, and the
        // outline stays inside the bounds it was given. The centre does not
        // move, so anything centred in the rectangle stays centred.
    protected:
        // The backend's layout for `text`; CreateTextLayout counts and calls it.
        virtual std::unique_ptr<ITextLayout> MakeTextLayout(const std::string& text, bool isMarkup) = 0;
        // CreateDocumentTextLayout's layout; a backend without one of its
        // own gives its ordinary layout.
        virtual std::unique_ptr<ITextLayout> MakeDocumentTextLayout(const std::string& text) {
            return MakeTextLayout(text, false);
        }

    private:
        unsigned long textLayoutsCreated = 0;
        // GetCapCentreOffset's per-font results for this context. Per context,
        // not process-wide: two contexts can measure the same font differently
        // (device scale, font options), and InvalidateFontMetricsCache clears
        // just this one when its configuration changes.
        std::unordered_map<std::string, double> capCentreCache;
        std::unordered_map<std::string, double> lineBoxHeightCache;   // GetLineBoxHeight's

    public:
        // Distance from the top of a single line of `font`, as DrawText and
        // DrawTextLayout place it, to the middle of a capital letter (half-way
        // between the cap top and the baseline). Centring text on that point
        // rather than on its line box - which holds the ascender and descender
        // space too - puts a mixed-case label level with a box or icon centred
        // beside it, and the same for every label in the font, so rows stay
        // level with each other. Measured once per font and cached.
        double GetCapCentreOffset(const FontStyle& font);

        // Top y at which to DrawText a single line of `font` so that its
        // capitals are centred on `row`. Defined after ITextLayout below.
        int TextTopCentredOnCaps(const Rect2Dd& row, const FontStyle& font);
        // The same in the context's current font (GetFontStyle).
        int TextTopCentredOnCaps(const Rect2Dd& row) { return TextTopCentredOnCaps(row, GetFontStyle()); }

        // Height of a single line of `font` - its line box, ascent plus
        // descent, as DrawText draws it - in fractional pixels. Use it for
        // anything that must cover the glyphs (a caret, a selection band):
        // GetTextLineHeight cuts the fraction off, so a box that tall ends
        // up to a pixel above the descenders. Measured once per font and
        // cached. Defined after ITextLayout below.
        double GetLineBoxHeight(const FontStyle& font);

        // Forget every cached font measurement (GetCapCentreOffset,
        // GetLineBoxHeight and the text layouts' cap heights). A backend calls this whenever a font
        // would measure differently from now on: its resolution, font
        // options, hinting or device scale changed. Callers never need to.
        virtual void InvalidateFontMetricsCache() {
            capCentreCache.clear();
            lineBoxHeightCache.clear();
        }

        static Rect2Dd InsetForStroke(const Rect2Dd& rect, float strokeWidth) {
            double inset = strokeWidth / 2.0;
            double w = rect.width - 2.0 * inset;
            double h = rect.height - 2.0 * inset;
            if (w <= 0 || h <= 0) {
                // Too small to hold the stroke: keep it centred on the rectangle's centre.
                return Rect2Dd(rect.x + rect.width / 2.0, rect.y + rect.height / 2.0, 0, 0);
            }
            return Rect2Dd(rect.x + inset, rect.y + inset, w, h);
        }

        // Draw filled rectangle with border. The border is drawn inside the
        // rectangle (see InsetForStroke), so the outline's outer edge is the
        // rectangle's edge.
        void DrawFilledRectangle(const Rect2Dd& rect, const Color& fillColor,
                        float borderWidth = 1.0f, const Color& borderColor = Colors::Transparent, float borderRadius = 0.0f) {

            if (fillColor.a == 0 && borderColor.a == 0) return;

            const bool stroked = borderWidth > 0 && borderColor.a > 0;
            Rect2Dd path = stroked ? InsetForStroke(rect, borderWidth) : rect;
            double radius = borderRadius;
            if (stroked && radius > 0) {
                // The outline's outer corner keeps borderRadius; the path runs
                // half a stroke inside it.
                radius = std::max(0.0, radius - borderWidth / 2.0);
            }

            PushState();
            if (radius > 0) {
                RoundedRect(path.x, path.y, path.width, path.height, radius);
            } else {
                Rect(path.x, path.y, path.width, path.height);
            }
            if (fillColor.a > 0) {
                SetFillPaint(fillColor);
                FillPathPreserve();
            }
            if (stroked) {
                SetStrokePaint(borderColor);
                SetStrokeWidth(borderWidth);
                StrokePathPreserve();
            }
            ClearPath();
            PopState();
        }

        // Draw a filled circle with border. As with DrawFilledRectangle the
        // border is drawn inside the radius, so a ring of radius r spans
        // exactly 2r pixels and does not overhang the box it was measured for.
        void DrawFilledCircle(const Point2Dd& center, float radius, const Color& fillColor, const Color& borderColor = Colors::Transparent, float borderWidth = 1.0f) {
            const bool stroked = borderWidth > 0 && borderColor.a > 0;
            double pathRadius = radius;
            if (stroked) {
                pathRadius = std::max(0.0, pathRadius - borderWidth / 2.0);
            }

            PushState();
            ClearPath();
            Circle(center.x, center.y, pathRadius);
            if (fillColor.a > 0) {
                SetFillPaint(fillColor);
                FillPathPreserve();
            }
            if (stroked) {
                SetStrokeWidth(borderWidth);
                SetStrokePaint(borderColor);
                StrokePathPreserve();
            }
            ClearPath();
            PopState();
        }

    };

    /* TEXT LAYOUT */
    enum class UCUnderlineType {
        UnderlineNone,
        UnderlineSingle,
        UnderlineDouble,
        UnderlineLow,
        UnderlineError
    };

    enum class UCFontVariant {
        VariantNormal,
        VariantSmallCaps
    };

    enum class UCFontStretch {
        UltraCondensed,
        ExtraCondensed,
        Condensed,
        SemiCondensed,
        Normal,
        SemiExpanded,
        Expanded,
        ExtraExpanded,
        UltraExpanded
    };

    enum class TextAttributeType {
        INVALID = 0,           /* 0 is an invalid attribute type */
        LANGUAGE = 1,          /* PangoAttrLanguage */
        FONT_FAMILY = 2,            /* PangoAttrString */
        FONT_STYLE = 3,             /* PangoAttrInt */
        FONT_WEIGHT = 4,            /* PangoAttrInt */
        FONT_VARIANT = 5,           /* PangoAttrInt */
        FONT_STRETCH = 6,           /* PangoAttrInt */
        FONT_SIZE = 7,              /* PangoAttrSize */
        FONT_DESC = 8,         /* PangoAttrFontDesc */
        FOREGROUND = 9,        /* PangoAttrColor */
        BACKGROUND = 10,        /* PangoAttrColor */
        UNDERLINE = 11,         /* PangoAttrInt */
        STRIKETHROUGH = 12,     /* PangoAttrInt */
        RISE = 13,              /* PangoAttrInt */
        SHAPE = 14,             /* PangoAttrShape */
        SCALE = 15,             /* PangoAttrFloat */
        FALLBACK = 16,          /* PangoAttrInt */
        LETTER_SPACING = 17,    /* PangoAttrInt */
        UNDERLINE_COLOR = 18,   /* PangoAttrColor */
        STRIKETHROUGH_COLOR = 19,/* PangoAttrColor */
        ABSOLUTE_SIZE = 20,     /* PangoAttrSize */
        GRAVITY = 21,           /* PangoAttrInt */
        GRAVITY_HINT = 22,      /* PangoAttrInt */
        FONT_FEATURES = 23,     /* PangoAttrFontFeatures */
        FOREGROUND_ALPHA = 24,  /* PangoAttrInt */
        BACKGROUND_ALPHA = 25,  /* PangoAttrInt */
        ALLOW_BREAKS = 26,      /* PangoAttrInt */
        SHOW_INVISIBLE = 27,              /* PangoAttrInt */
        INSERT_HYPHENS = 28,    /* PangoAttrInt */
        OVERLINE = 29,          /* PangoAttrInt */
        OVERLINE_COLOR = 30,    /* PangoAttrColor */
        LINE_HEIGHT = 31,       /* PangoAttrFloat */
        ABSOLUTE_LINE_HEIGHT = 32, /* PangoAttrInt */
        TEXT_TRANSFORM = 33,    /* PangoAttrInt */
        IS_WORD = 34,              /* PangoAttrInt */
        IS_SENTENCE = 35,          /* PangoAttrInt */
        BASELINE_SHIFT = 36,    /* PangoAttrSize */
        FONT_SCALE = 37,        /* PangoAttrInt */
    };

    // The direction a layout's paragraphs run in: from each paragraph's first
    // strong letter (Auto, the default), or the one given whatever the letters.
    enum class TextBaseDirection {
        Auto,
        LeftToRight,
        RightToLeft
    };

    enum class UCLayoutTabAlignment {
        TabLeft = 0,
        TabRight = 1,
        TabCenter = 2,
        TabDecimal = 3
    };

    // ===== RESULT STRUCTS =====

    struct UCLayoutExtents {
        Rect2Dd ink;
        Rect2Dd logical;
    };

    struct UCLayoutHitResult {
        int index;
        int trailing;
        bool inside;
    };

    struct UCCursorPos {
        Rect2Di strongPos;
        Rect2Di weakPos;
    };

    struct UCLayoutLineXPos {
        int line;
        int xPos;
    };

    struct UCCursorMoveResult {
        int newIndex;
        int newTrailing;
    };

    struct UCLayoutTabPos {
        UCLayoutTabAlignment align = UCLayoutTabAlignment::TabLeft;
        int xPos = 0;
    };

    struct LayoutLineRange {
        int startByte;   // byte offset within layout text
        int lengthBytes; // length in bytes
    };

    // A laid-out line's bytes and its vertical extent, in layout pixels (the
    // same coordinates IndexToPos uses), line spacing included.
    struct LayoutLineExtent {
        int startByte = 0;
        int lengthBytes = 0;
        float top = 0.0f;
        float height = 0.0f;
        // The height of the line's fonts: ascent, descent and the line gap
        // their designers gave them, the tallest in the line - what a line
        // spacing factor (ITextLayout::SetLineSpacing) multiplies, from
        // baseline to baseline. A layout ends at its last line's descent, so
        // that line's `height` lacks the room the factor gives the others.
        // 0 = not known.
        float fontHeight = 0.0f;
    };

    // ===== UCTextAttribute =====

    class ITextAttribute {
    public:
        virtual ITextAttribute& SetRange(int startIndex, int endIndex) = 0;
        virtual void *Release() = 0;
        virtual TextAttributeType GetType() = 0;
        virtual ~ITextAttribute() = default;
    };
        // ===== FACTORY METHODS =====
    namespace TextAttributeFactory {
        // Font description (from UltraCanvas FontStyle)
        std::unique_ptr<ITextAttribute> CreateFontStyle(const FontStyle& fontStyle);

        // Font family
        std::unique_ptr<ITextAttribute> CreateFontFamily(const std::string& family);

        // Font size in points (internally converted to Pango units)
        std::unique_ptr<ITextAttribute> CreateFontSize(float sizeInPoints);

        // Absolute font size in pixels (internally converted to Pango units)
        std::unique_ptr<ITextAttribute> CreateAbsoluteFontSize(float sizeInPixels);

        // Weight
        std::unique_ptr<ITextAttribute> CreateFontWeight(FontWeight weight);

        // Style / slant
        std::unique_ptr<ITextAttribute> CreateFontStyle(FontSlant slant);

        // Variant
        std::unique_ptr<ITextAttribute> CreateVariant(UCFontVariant variant);

        // Stretch
        std::unique_ptr<ITextAttribute> CreateStretch(UCFontStretch stretch);

        // Underline
        std::unique_ptr<ITextAttribute> CreateUnderline(UCUnderlineType type);
        std::unique_ptr<ITextAttribute> CreateUnderlineColor(const Color& color);

        // Strikethrough
        std::unique_ptr<ITextAttribute> CreateStrikethrough(bool enabled);
        std::unique_ptr<ITextAttribute> CreateStrikethroughColor(const Color& color);

        // Colors
        std::unique_ptr<ITextAttribute> CreateForeground(const Color& color);
        std::unique_ptr<ITextAttribute> CreateBackground(const Color& color);

        // Alpha (0-65535)
        std::unique_ptr<ITextAttribute> CreateForegroundAlpha(uint16_t alpha);
        std::unique_ptr<ITextAttribute> CreateBackgroundAlpha(uint16_t alpha);

        // Letter spacing in pixels, fractions too (internally converted to
        // Pango units): kerning a drawing's text is a matter of tenths of
        // its units
        std::unique_ptr<ITextAttribute> CreateLetterSpacing(double spacingInPixels);

        // Rise (superscript/subscript displacement) in pixels
        std::unique_ptr<ITextAttribute> CreateRise(int riseInPixels);

        // Scale factor (e.g. 0.5 for half, 2.0 for double)
        std::unique_ptr<ITextAttribute> CreateScale(double scaleFactor);

        // Fallback font
        std::unique_ptr<ITextAttribute> CreateFallback(bool enable);

        // hyphens on/off
        std::unique_ptr<ITextAttribute> CreateHypenation(bool enable);

        // false: no line break inside the range (a formula, a word that must
        // stay whole)
        std::unique_ptr<ITextAttribute> CreateAllowBreaks(bool allow);

        // Language tag (e.g. "en-US")
        std::unique_ptr<ITextAttribute> CreateLanguage(const std::string& lang);

        // spacer (width in pixels)
        std::unique_ptr<ITextAttribute> CreateShapeSpacer(double width);
        // Reserve a box of `width` x (`ascent` above the baseline + `descent`
        // below) for an inline object (a formula, an icon) drawn by the caller
        // after the layout; apply it to a placeholder character such as U+FFFC.
        // The line grows to hold the box; IndexToPos() of the placeholder gives
        // its top-left, so its baseline is pos.y + ascent.
        std::unique_ptr<ITextAttribute> CreateShape(double width, double ascent, double descent);

        // absolute line height, may be used with CreateShapeSpacer to preserve space
        std::unique_ptr<ITextAttribute> CreateAbsoluteLineHeight(double lineHeight);

        // OpenType features for the range, as CSS font-feature-settings spells
        // them: "kern=0" sets the letters without pair kerning (as Word does
        // unless a document turns kerning on), "liga=0" without ligatures.
        std::unique_ptr<ITextAttribute> CreateFontFeatures(const std::string& features);
    };

    // ===== UCTextAttributeList =====

//    class UCTextAttributeList {
//    private:
//        PangoAttrList* attrList = nullptr;
//
//    public:
//        UCTextAttributeList();
//        ~UCTextAttributeList();
//
//        // Move-only
//        UCTextAttributeList(UCTextAttributeList&& other) noexcept;
//        UCTextAttributeList& operator=(UCTextAttributeList&& other) noexcept;
//        UCTextAttributeList(const UCTextAttributeList&) = delete;
//        UCTextAttributeList& operator=(const UCTextAttributeList&) = delete;
//
//        // Insert attribute (takes ownership from UCTextAttribute)
//        void Insert(UCTextAttribute& attr);
//        void InsertBefore(UCTextAttribute& attr);
//        void Change(UCTextAttribute& attr);
//
//        PangoAttrList* GetHandle() const;
//        bool IsValid() const;
//
//        // Serialize to string representation
//        std::string ToString() const;
//        // Create from string representation (replaces current list)
//        static UCTextAttributeList FromString(const std::string& str);
//        // Filter attributes, returns a new list containing attributes for which
//        // the predicate returns true. Filtered attributes are removed from this list.
//        UCTextAttributeList Filter(std::function<bool(const PangoAttribute*)> predicate);
//    };

    // ===== UCTextLayout =====

    class ITextLayout {
    public:
        virtual ~ITextLayout() = default;
//        virtual ITextLayout(ITextLayout&& other) noexcept = 0;
//        virtual ITextLayout& operator=(ITextLayout&& other) noexcept = 0;

        virtual bool IsValid() const = 0;
        virtual void* GetHandle() const = 0;

        // ===== DIMENSIONS (pixel API) =====
        virtual void SetExplicitWidth(double widthPixels) = 0;       // -1 to unset
        virtual void SetExplicitHeight(double heightPixels) = 0;     // -1 to unset
        virtual double GetExplicitWidth() const = 0;       // -1 to unset
        virtual double GetExplicitHeight() const = 0;     // -1 to unset
        //virtual int GetLayoutVerticalOffset() const  = 0;

        // ===== TEXT CONTENT =====
        virtual void SetText(const std::string& text) = 0;
        virtual std::string GetText() const = 0;
        virtual void SetMarkup(const std::string& markup) = 0;

        // ===== FONT =====
        virtual void SetFontStyle(const FontStyle& fontStyle) = 0;

        // ===== ALIGNMENT & JUSTIFICATION =====
        virtual void SetAlignment(TextAlignment align) = 0;
        virtual TextAlignment GetAlignment() const = 0;
        virtual void SetVerticalAlignment(VerticalAlignment align) = 0;
        virtual VerticalAlignment GetVerticalAlignment() = 0;
        
        // ===== WRAPPING & ELLIPSIZATION =====
        virtual void SetWrap(TextWrap wrap) = 0;
        virtual TextWrap GetWrap() const = 0;
        virtual void SetEllipsize(EllipsizeMode mode) = 0;
        virtual EllipsizeMode GetEllipsize() const = 0;

        // ===== SPACING & INDENTATION (pixels) =====
        virtual void SetIndent(int indentPixels) = 0;
        virtual int GetIndent() const = 0;
        virtual void SetLineSpacing(float factor) = 0;
        virtual float GetLineSpacing() const = 0;
        virtual void SetSpacing(int spacingPixels) = 0;   // Inter-paragraph spacing
        virtual int GetSpacing() const = 0;

        // ===== MODE =====
        virtual void SetSingleParagraphMode(bool single) = 0;
        virtual bool GetSingleParagraphMode() const = 0;
        virtual void SetAutoDir(bool autoDir) = 0;
        virtual bool GetAutoDir() const = 0;
        // The paragraphs' base direction. Under a fixed direction left and
        // right alignment are where they say on the page (Auto mirrors them in
        // a paragraph that starts with a right-to-left letter), tabs are
        // measured from the side the lines start on, and a justified
        // paragraph's last line sits on that side. False where the layout
        // cannot take one: only a layout with its own font context can
        // (CreateDocumentTextLayout's).
        virtual bool SetBaseDirection(TextBaseDirection direction) = 0;

        // ===== ATTRIBUTES =====
        virtual void InsertAttribute(std::unique_ptr<ITextAttribute> attr) = 0;
        virtual void ChangeAttribute(std::unique_ptr<ITextAttribute> attr) = 0;
        virtual void SetAttributesFromString(const std::string& str) = 0;
        virtual std::string GetAttributesAsString() = 0;
        virtual void RemoveAllAttributes() = 0;
        virtual void UpdateAttributesAccordingToText(int textBytePos, int addedTextBytes, int removedTextBytes) = 0;
//        virtual void FilterOutAttributes(std::function<bool(const PangoAttribute*)> predicate) = 0;

        // ===== TABS =====
        virtual void ResetTabs() = 0;
        virtual void SetTabs(const std::vector<UCLayoutTabPos>& tabs) = 0;
        virtual std::vector<UCLayoutTabPos> GetTabs() = 0;

        // ===== MEASUREMENT =====
        virtual UCLayoutExtents GetLayoutExtents() = 0;
        Size2Dd GetLayoutSize() { return GetLayoutExtents().logical.Size(); }
        double GetLayoutWidth() { return GetLayoutExtents().logical.width; }
        double GetLayoutHeight() { return GetLayoutExtents().logical.height; }
        virtual double GetLayoutVerticalOffset() = 0;

//        void GetSize(int& widthPangoUnits, int& heightPangoUnits) const = 0;
        virtual double GetBaseline() const = 0;
//        int GetBaselinePangoUnits() const = 0;
        // Height of a capital letter in the font the layout's text starts in
        // (its own font, with any font attributes over the first character),
        // baseline to cap top, in pixels. Measured from the font once and
        // cached, so it is the same for every layout in that font whatever
        // text it holds.
        virtual double GetCapHeight() = 0;
        virtual int GetLineCount() const = 0;

        // ===== HIT TESTING & POSITION =====
        virtual UCLayoutHitResult XYToIndex(int pixelX, int pixelY) const = 0;
        virtual Rect2Di IndexToPos(int byteIndex) const = 0;
        // Baseline (pixels from the layout's top) of the line holding `byteIndex`;
        // with IndexToPos().x this places an inline object at the text's baseline.
        virtual double IndexToBaseline(int byteIndex) const = 0;
        virtual UCLayoutLineXPos IndexToLineX(int byteIndex, bool trailing) const = 0;
        virtual UCCursorPos GetCursorPos(int byteIndex) const = 0;
        // The strong cursor at `byteIndex` where the layout puts it, in
        // fractional pixels. GetCursorPos gives whole pixels, cut toward zero:
        // lines 18.625 px apart (DejaVu Serif at 12 pt) put the second line's
        // cursor at 18 and the third at 37, so a caret, or anything measured
        // from one, drifted up to a pixel off the line it stood on. The
        // default is GetCursorPos's rectangle.
        virtual Rect2Df GetCursorRect(int byteIndex) const {
            const Rect2Di pos = GetCursorPos(byteIndex).strongPos;
            return Rect2Df(static_cast<float>(pos.x), static_cast<float>(pos.y),
                           static_cast<float>(pos.width), static_cast<float>(pos.height));
        }
        virtual UCCursorMoveResult MoveCursorVisually(bool strongCursor, int oldIndex,
                                              int oldTrailing, int direction) const = 0;

        // ===== LINE ACCESS =====
        virtual std::vector<LayoutLineRange> GetLineByteRanges() const = 0;
        // Every line's bytes and vertical extent, top to bottom.
        virtual std::vector<LayoutLineExtent> GetLineExtents() const = 0;

        // ===== ITERATOR =====
//        UCTextLayoutIter GetIter() const = 0;
    };

    // Out-of-line so ~unique_ptr<ITextLayout> is instantiated against the now-complete type.
    inline std::unique_ptr<ITextLayout> IRenderContext::CreateTextLayout(const std::string& text, bool isMarkup)
    {
        ++textLayoutsCreated;
        return MakeTextLayout(text, isMarkup);
    }

    inline std::unique_ptr<ITextLayout> IRenderContext::CreateDocumentTextLayout(const std::string& text)
    {
        ++textLayoutsCreated;
        return MakeDocumentTextLayout(text);
    }

    inline std::unique_ptr<ITextLayout> IRenderContext::CreateTextLayout()
    {
        return CreateTextLayout("", false);
    }

    inline double IRenderContext::GetCapCentreOffset(const FontStyle& font)
    {
        // One entry per font this context has drawn with; a handful in practice.
        auto& cache = capCentreCache;
        std::string key = font.fontFamily + '|' + std::to_string(font.fontSize) + '|' +
                          std::to_string(static_cast<int>(font.fontWeight)) + '|' +
                          std::to_string(static_cast<int>(font.fontSlant));
        auto found = cache.find(key);
        if (found != cache.end()) return found->second;

        double capCentre = 0;
        auto probe = CreateTextLayout("H", false);
        if (probe) {
            probe->SetFontStyle(font);
            double capHeight = probe->GetCapHeight();
            if (capHeight > 0) {
                // Layout top to the middle of a capital, plus the offset
                // DrawTextLayout adds when it places the layout.
                capCentre = probe->GetBaseline() - capHeight / 2.0 + probe->GetLayoutVerticalOffset();
            } else {
                // Nothing to measure (an icon font, an empty face): the line box's middle.
                capCentre = probe->GetLayoutHeight() / 2.0 + probe->GetLayoutVerticalOffset();
            }
        }
        cache.emplace(key, capCentre);
        return capCentre;
    }

    inline int IRenderContext::TextTopCentredOnCaps(const Rect2Dd& row, const FontStyle& font)
    {
        return static_cast<int>(std::lround(row.y + row.height / 2.0 - GetCapCentreOffset(font)));
    }

    inline double IRenderContext::GetLineBoxHeight(const FontStyle& font)
    {
        auto& cache = lineBoxHeightCache;
        std::string key = font.fontFamily + '|' + std::to_string(font.fontSize) + '|' +
                          std::to_string(static_cast<int>(font.fontWeight)) + '|' +
                          std::to_string(static_cast<int>(font.fontSlant));
        auto found = cache.find(key);
        if (found != cache.end()) return found->second;

        double height = font.fontSize * 1.2;   // nothing to measure with: a common line box
        auto probe = CreateTextLayout("H", false);
        if (probe) {
            probe->SetFontStyle(font);
            height = probe->GetLayoutHeight();
        }
        cache.emplace(key, height);
        return height;
    }

    // factory
    std::unique_ptr<IRenderContext> CreateRenderContext(const Size2Di& sz, NativeSurfacePtr similarTo);
} // namespace UltraCanvas

#endif