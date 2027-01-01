// libspecific/Cairo/RenderContextCairo.h
// Cairo support implementation for UltraCanvas Framework
// Version: 1.5.0 - GetOrCreateDocumentTextLayout: a document's layout out of the layout cache
// Version: 1.4.0 - SetLightTextBoost: light text drawn a second time, so it keeps its weight on a dark ground
// Version: 1.3.0 - CompositeToSurfaceWithOpacity (an OVER composite at an opacity)
// Version: 1.2.0 - FlushToSurfaceWithOpacity (a flush mixed with the destination)
// Version: 1.1.0 - blend modes, groups, masks, hit testing, conic / mesh / pixmap patterns, text outlines
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
//

#pragma once
#ifndef ULTRACANVAS_RENDER_CONTEXT_CAIRO_H
#define ULTRACANVAS_RENDER_CONTEXT_CAIRO_H


// ===== CORE INCLUDES =====
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasEvent.h"

#include <cairo/cairo.h>
#include <pango/pangocairo.h>

#include <memory>
#include <vector>
#include <unordered_map>
#include <functional>
#include <thread>
#include <chrono>
#include <queue>
#include <mutex>
#include <cstring>
#include <condition_variable>

namespace UltraCanvas {

    class PaintPatternCairo : public IPaintPattern {
    private:
        cairo_pattern_t *pattern = nullptr;
    public:
        // The placement the pattern was created with (a pixmap fitted to its
        // anchor, a gradient's geometry); SetMatrix composes on top of it.
        cairo_matrix_t baseMatrix;
        PaintPatternCairo() = delete;
        explicit PaintPatternCairo(cairo_pattern_t *pat) {
            pattern = pat;
            cairo_matrix_init_identity(&baseMatrix);
            if (pattern) cairo_pattern_get_matrix(pattern, &baseMatrix);
        };
        ~PaintPatternCairo() override {
            if (pattern) {
                cairo_pattern_destroy(pattern);
            }
        };
        void* GetHandle() override { return pattern; };
        void SetMatrix(double a, double b, double c, double d, double e, double f) override;
        void SetExtend(PatternExtend extend) override;
    };

    class RenderContextCairo : public IRenderContext {
    private:
        cairo_t *cairo = nullptr;
        cairo_surface_t* surface = nullptr;
        bool imageSmoothing = true;   // see IRenderContext::SetImageSmoothing
        Size2Di surfaceSize = {0, 0};

        PangoContext *pangoContext = nullptr;

        // State management
        std::vector<RenderState> stateStack;
        RenderState currentState;

        // Sets the source: a colour with its alpha scaled by the global alpha
        // (SetAlpha), or a pattern as it is.
        void ApplySource(const Color& sourceColor, std::shared_ptr<IPaintPattern> sourcePattern = nullptr);
        // A pattern cannot have its alpha scaled, so a fill, stroke or text
        // painted with one under a global alpha below one goes through a
        // group, laid down at that alpha by EndAlphaGroup. True when the
        // group was opened (pass it to EndAlphaGroup); a colour needs none.
        bool BeginAlphaGroup(const Color& sourceColor, const std::shared_ptr<IPaintPattern>& sourcePattern);
        void EndAlphaGroup(bool opened);
        void ApplyTextSource() {
            ApplySource(currentState.textSourceColor, currentState.textSourcePattern);
        }

        void ApplyFillSource() {
            ApplySource(currentState.fillSourceColor, currentState.fillSourcePattern);
        }

        void ApplyStrokeSource() {
            ApplySource(currentState.strokeSourceColor, currentState.strokeSourcePattern);
        }

//        void ApplyStrokeStyle(const DrawingStyle &style);
//        void ApplyGradientFill(const Gradient& gradient);

        PangoFontDescription *CreatePangoFont(const FontStyle &style);
        PangoLayout * CreatePangoLayout(PangoFontDescription *desc, int w=0, int h=0);

        static std::vector<RenderContextCairo*> g_Instances;

        // Add a flag to track if we're being destroyed
//        bool CreateStagingSurface();
//        void SwitchToSurface(cairo_surface_t* s);

        bool InitializeForSurface(cairo_surface_t* oldCairoSurface);

                std::string GenerateTextCacheKey(const std::string& text, const Size2Di &sz, bool isMarkup);

    public:
        ~RenderContextCairo() override;

        bool CreateSurface(const Size2Di & sz, NativeSurfacePtr createSimilarToSurface) override;
        // Draws onto `target` (a PDF surface, a recording surface) instead of
        // a surface of its own; takes ownership of it.
        bool AttachSurface(cairo_surface_t* target, const Size2Di& size);

        bool ResizeSurface(const Size2Di& sz) override;
        Size2Di GetSurfaceSize() const override { return surfaceSize; }
        void FlushToSurface(NativeSurfacePtr flushToSurface, const Point2Dd& pos) override;
        void FlushToSurfaceWithOpacity(NativeSurfacePtr flushToSurface, const Point2Dd& pos,
                                       double opacity) override;
        void CompositeToSurface(NativeSurfacePtr flushToSurface, const Point2Dd& pos) override;
        void CompositeToSurfaceWithOpacity(NativeSurfacePtr flushToSurface, const Point2Dd& pos,
                                           double opacity) override;
        void FlushRegionToSurface(NativeSurfacePtr flushToSurface,
                                  const Rect2Dd& region, const Point2Dd& destPos) override;
        float GetDeviceScale() const override {
            if (!surface) return 1.0f;
            double sx = 1.0, sy = 1.0;
            cairo_surface_get_device_scale(surface, &sx, &sy);
            return static_cast<float>(sx > 0.0 ? sx : 1.0);
        }

        // ===== INHERITED FROM IRenderContext =====
        // State management
        void PushState() override;
        void PopState() override;
        void ResetState() override;

        // Transformation
        // False for a matrix Cairo cannot invert (a zero scale, a NaN): such
        // a matrix is a permanent error on the cairo_t, after which the
        // context draws nothing at all. See the definition.
        static bool UsableMatrix(const cairo_matrix_t& m, const char* where);

        void Translate(double x, double y) override;
        void Rotate(double angle) override;
        void Scale(double sx, double sy) override;
        void SetTransform(double a, double b, double c, double d, double e, double f) override;
        void Transform(double a, double b, double c, double d, double e, double f) override;
        void ResetTransform() override;

        // Clipping
//        void SetClipRect(float x, float y, float w, float h) override;
        void ClearClipRect() override;
        void ClipRect(const Rect2Dd& rect) override;
        void ClipRoundedRectangle(
                const Rect2Dd& rect,
                double borderTopLeftRadius, double borderTopRightRadius,
                double borderBottomRightRadius, double borderBottomLeftRadius) override;
        void ClipPath() override;

        // Transform readback
        void GetTransform(double& a, double& b, double& c, double& d, double& e, double& f) const override;
        Point2Dd UserToDevice(const Point2Dd& p) const override;
        Point2Dd DeviceToUser(const Point2Dd& p) const override;
        double DeviceToUserDistance(double devicePixels) const override;

        // Compositing
        void SetBlendMode(BlendMode mode) override;
        BlendMode GetBlendMode() const override { return currentState.blendMode; }
        void SetAntialias(AntialiasMode mode) override;
        void BeginGroup() override;
        void EndGroup(double opacity) override;
        std::shared_ptr<IPaintPattern> EndGroupAsPattern() override;
        void EndGroupMasked(std::shared_ptr<IPaintPattern> mask) override;
        void PaintPattern(std::shared_ptr<IPaintPattern> pattern, double opacity) override;

        // Hit testing and text outlines
        bool IsPointInFill(double x, double y) override;
        bool IsPointInStroke(double x, double y) override;
        Rect2Dd GetStrokeExtents() override;
        void AppendTextPath(const std::string& text, const Point2Dd& pos) override;
        void AppendTextLayoutPath(ITextLayout& layout, const Point2Dd& pos) override;

        // Style management
        //void SetDrawingStyle(const DrawingStyle &style) override;
        void SetTextStyle(const TextStyle &style) override;
        const TextStyle &GetTextStyle() const override;
        const FontStyle &GetFontStyle() const override;
        void SetStrokeWidth(double width) override;
        //void SetLineWidth(float width) override;
        void SetLineCap(LineCap cap) override;
        void SetLineJoin(LineJoin join) override;
        void SetMiterLimit(double limit)  override;
        void SetLineDash(const UCDashPattern& pattern) override;

        // === Text Methods ===
        void SetFontFace(const std::string& family, FontWeight fw, FontSlant fs) override;
        void SetFontFamily(const std::string& family) override;
        void SetFontSize(double size) override;
        void SetFontWeight(FontWeight fw) override;
        void SetFontSlant(FontSlant fs) override;
        void SetTextAlignment(TextAlignment align) override;
        void SetTextVerticalAlignment(VerticalAlignment align) override;
        void SetTextIsMarkup(bool isMarkup) override;
        void SetTextLineHeight(double height) override;
        void SetTextWrap(TextWrap wrap) override;

        void SetAlpha(double alpha) override;
        double GetAlpha() const override;
        void SetImageSmoothing(bool smooth) override { imageSmoothing = smooth; }
        bool GetImageSmoothing() const override { return imageSmoothing; }
        std::shared_ptr<IPaintPattern> CreateRadialGradientPattern(double cx1, double cy1, double r1,
                                                                   double cx2, double cy2, double r2,
                                                                   const std::vector<GradientStop>& stops) override;
        std::shared_ptr<IPaintPattern> CreateEllipticalGradientPattern(double cx, double cy,
                                                                       double majorX, double majorY,
                                                                       double minorX, double minorY,
                                                                       const std::vector<GradientStop>& stops) override;
        std::shared_ptr<IPaintPattern> CreateLinearGradientPattern(double x1, double y1, double x2, double y2,
                                                                   const std::vector<GradientStop>& stops) override;
        std::shared_ptr<IPaintPattern> CreateImagePattern(const std::string& imagePath,
                                                          const Rect2Dd& anchorRect,
                                                          ImageFitMode fitMode,
                                                          bool repeat) override;
        std::shared_ptr<IPaintPattern> CreateConicGradientPattern(double cx, double cy,
                                                                  double startAngle, double endAngle,
                                                                  const std::vector<GradientStop>& stops) override;
        std::shared_ptr<IPaintPattern> CreateMeshGradientPattern(const std::vector<MeshGradientPatch>& patches) override;
        std::shared_ptr<IPaintPattern> CreatePixmapPattern(UCPixmap& pixmap, const Rect2Dd& anchorRect,
                                                           PatternExtend extend) override;
        void SetFillPaint(std::shared_ptr<IPaintPattern> pattern) override;
        void SetFillPaint(const Color& color) override;
        void SetStrokePaint(std::shared_ptr<IPaintPattern> pattern) override;
        void SetStrokePaint(const Color& color) override;
        void SetTextPaint(std::shared_ptr<IPaintPattern> pattern) override;
        void SetTextPaint(const Color& color) override;
        void SetCurrentPaint(const Color& color) override;
        void SetCurrentPaint(std::shared_ptr<IPaintPattern> pattern) override;

        // Basic drawing
        void DrawLine(const Point2Dd& from, const Point2Dd& to) override;
        void DrawRectangle(const Rect2Dd& rect) override;
        void FillRectangle(const Rect2Dd& rect) override;
        void DrawRoundedRectangle(const Rect2Dd & rect, double radius) override;
        void FillRoundedRectangle(const Rect2Dd & rect, double radius) override;
        void DrawRoundedRectangleWidthBorders(const Rect2Dd & rect,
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
                                              const UCDashPattern& borderBottomPattern) override;
        void DrawCircle(const Point2Dd& center, double radius) override;
        void FillCircle(const Point2Dd& center, double radius) override;
        void DrawEllipse(const Rect2Dd& rect) override;
        void FillEllipse(const Rect2Dd& rect) override;
        void DrawArc(double x, double y, double radius, double startAngle, double endAngle) override;
        void FillArc(double x, double y, double radius, double startAngle, double endAngle) override;
        void DrawBezierCurve(const Point2Dd &start, const Point2Dd &cp1, const Point2Dd &cp2, const Point2Dd &end) override;
        void DrawLinePath(const std::vector<Point2Dd> &points, bool closePath) override;
        void FillLinePath(const std::vector<Point2Dd> &points) override;

        // path functions
        void ClearPath() override;
        void ClosePath() override;
        void MoveTo(double x, double y) override;
        void RelMoveTo(double x, double y) override;
        void LineTo(double x, double y) override;
        void RelLineTo(double x, double y) override;
        void QuadraticCurveTo(double cpx, double cpy, double x, double y) override;
        void BezierCurveTo(double cp1x, double cp1y, double cp2x, double cp2y, double x, double y) override;
        void RelBezierCurveTo(double cp1x, double cp1y, double cp2x, double cp2y, double x, double y) override;
        void Arc(double cx, double cy, double radius, double startAngle, double endAngle) override;
        void ArcTo(double x1, double y1, double x2, double y2, double radius) override;
        void Ellipse(double cx, double cy, double rx, double ry, double rotation) override;
        void Rect(double x, double y, double width, double height) override;
        void RoundedRect(double x, double y, double width, double height, double radius) override;
        void Circle(double x, double y, double radius) override;

        Rect2Dd GetPathExtents() override;
        void SetFillRule(FillRule rule) override;
        void StrokePathPreserve() override;
        void FillPathPreserve() override;
        void FillText(const std::string& text, double x, double y) override;
        void StrokeText(const std::string& text, double x, double y) override;
        void Fill() override;
        void Stroke() override;

        // Text rendering
        std::unique_ptr<ITextLayout> MakeTextLayout(const std::string& text, bool isMarkup) override;
        std::unique_ptr<ITextLayout> MakeDocumentTextLayout(const std::string& text) override;
        std::shared_ptr<ITextLayout> GetOrCreateTextLayout(const std::string& text, const Size2Di& sz, bool isMarkup) override;
        std::shared_ptr<ITextLayout> GetOrCreateDocumentTextLayout(const std::string& text) override;

        void DrawTextLayout(ITextLayout &layout, const Point2Dd &pos) override;
        void DrawText(const std::string &text, const Point2Dd &pos) override;
        void DrawTextInRect(const std::string &text, const Rect2Dd &rect) override;
        void DrawTextInRect(const std::string &text, const Rect2Dd &rect, bool isMarkup) override;
        Size2Di GetTextDimensions(const std::string &text, const Size2Di& explicitSize) override;
        int GetTextIndexForXY(const std::string &text, int x, int y, int w = 0, int h = 0) override;

        // Image rendering
        void DrawPartOfPixmap(UCPixmap & pixmap, const Rect2Dd &srcRect, const Rect2Dd &destRect) override;
        void DrawPixmap(UCPixmap& pixmap, const Rect2Dd& rect, ImageFitMode fitMode) override;
        void DrawMask(const Color& drawColor, UCPixmap& mask, const Rect2Dd& rect, ImageFitMode fitMode) override;

        // ===== ENHANCED IMAGE RENDERING METHODS =====
//        void DrawImageWithFilter(const std::string &imagePath, float x, float y, float w, float h,
//                                 cairo_filter_t filter = CAIRO_FILTER_BILINEAR);

        void DrawImageTiled(UCImagePtr image, float x, float y, float w, float h);

        // ===== CONTEXT MANAGEMENT =====
        void UpdateContext(cairo_t *newCairoContext);

        // Pixel operations
        void Clear(const Color &color) override;

        // Utility functions
        void SwapBuffers();

        void *GetNativeContext() override;

        // ===== CONFIGURABLE TEXT RENDERING OPTIONS =====
        static void SetTextAntialias(cairo_antialias_t mode);
        static cairo_antialias_t GetTextAntialias();
        static void SetTextHintStyle(cairo_hint_style_t style);
        static cairo_hint_style_t GetTextHintStyle();
        static void SetTextHintMetrics(cairo_hint_metrics_t metrics);
        static cairo_hint_metrics_t GetTextHintMetrics();
        // Light text drawn firmer: 1, the default, draws text whose colour
        // is light a second time, which corrects the weight cairo's
        // gamma-naive blend takes from light text on a dark ground (a dark
        // window read thinner than the same font in a native one); 0 draws
        // every text once. Opaque plain colours on a
        // pixel surface only - a PDF or SVG page keeps its text once.
        // No metric changes. The next redraw shows a change. The
        // environment's ULTRACANVAS_LIGHT_TEXT_BOOST (0 to 1) is the
        // strength a run starts with.
        static void SetLightTextBoost(double strength);
        static double GetLightTextBoost();
        // The second pass's alpha for a text colour: 0 for dark or
        // translucent ink, up to the boost for light ink. Pure.
        static double LightTextBoostFor(const Color& ink);
        void ApplyPangoFontOptions();
        // Also drops the cap heights cached on this context's PangoContext.
        void InvalidateFontMetricsCache() override;
        // After a change to the process-wide text font options: clears the
        // shared layout cache and re-applies the options to every context,
        // which drops its own measurements. The Set* setters go through here.
        static void InvalidateAllFontMetricsCaches();

        // ===== CAIRO-SPECIFIC METHODS =====
        void SetCairoColor(const Color &color);
        cairo_t *GetCairo() const { return cairo; }
        PangoContext *GetPangoContext() const { return pangoContext; }
        cairo_surface_t *GetCairoSurface() const { return surface; }
    };

    // ===== CAIRO FILTER CONSTANTS =====
    // These provide easier access to Cairo filter types
    namespace CairoFilters {
        constexpr cairo_filter_t Fast = CAIRO_FILTER_FAST;
        constexpr cairo_filter_t Good = CAIRO_FILTER_GOOD;
        constexpr cairo_filter_t Best = CAIRO_FILTER_BEST;
        constexpr cairo_filter_t Nearest = CAIRO_FILTER_NEAREST;
        constexpr cairo_filter_t Bilinear = CAIRO_FILTER_BILINEAR;
        constexpr cairo_filter_t Gaussian = CAIRO_FILTER_GAUSSIAN;
    }

    // ===== CONVENIENCE FUNCTIONS FOR IMAGE RENDERING =====

} // namespace UltraCanvas

#endif