// UltraCanvasVectorRenderer.cpp
// Vector Graphics Rendering for UltraCanvas
// Version: 2.9.0 - MeasureTextRun: a text's height too - its font's line with the capitals
//                  in the middle, and a letter that reaches past it (TextRunExtent)
// Version: 2.8.0 - RenderText: every letter stands where its font puts it (the document layouts), in
//                  a drawing in metres or millimetres too, where letters set on whole units lay on
//                  top of each other; a text's box is measured the same way (LayOutTextRun, the
//                  model's TextRunMeasurer)
// Version: 2.7.0 - RenderImage: a picture is drawn from pixels made for the size it has on the
//                  device (DrawPicture) - a halving of its own - not from a copy the size of its
//                  box in the drawing's units, which a zoom stretched
// Version: 2.6.0 - ApplyStroke: in artwork with fills a stroke thinner than the hairline keeps
//                  the ink of its own width (VectorRenderOptions::MinStrokeOpacity); line art
//                  keeps solid hairlines; a moulded element's gradient or picture fill follows
//                  its handles through the warp (FillHandles), text and pictures in a mould through
//                  VectorMould::AffineAt (RenderMoulded); a pattern drawn once (PatternData::Extend)
// Version: 2.5.0 - gradients honour their Transform (SVG gradientTransform, elliptical
//                  radials) and their spread method (pad / reflect / repeat)
// Version: 2.4.0 - a shape's fill honours VectorStyle::ShapeFillRule (even-odd)
// Version: 2.3.0 - RenderText: a span with a colour of its own (VectorTextStyle::FillColor)
//                  is painted in it
// Version: 2.2.0 - RenderText: the anchor places each text chunk (a span with a Position of
//                  its own starts one - a line of a text set over several) on its own start,
//                  and draws underline, strikethrough and letter spacing
// Version: 2.1.2
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
//
// Draws a VectorStorage::VectorDocument into any IRenderContext. Every
// shape goes through one pipeline: BuildElementPath() puts the element's
// outline on the context (paths are normalised through PathOps, so arcs,
// smooth curves and quadratics all arrive as cubics), the outline's own
// extents are the box object-bounding-box gradients resolve against, and
// FillAndStroke() paints it with the element's fill and stroke opacities
// folded into the paint. A clip-path reference on the style is honoured by
// building the clip elements' outlines and clipping to them before the
// element is drawn.

#include "DataFormats/UltraCanvasVectorRenderer.h"
#include "DataFormats/UltraCanvasVectorPathOps.h"
#include "DataFormats/UltraCanvasVectorGeometry.h"
#include "UltraCanvasTextUtils.h"   // Base64Decode
#include <cmath>
#include <algorithm>
#include <functional>
#include <string_view>
#include <unordered_map>

namespace UltraCanvas {

    // UltraCanvasApplication.h, which brings the platform's own headers and
    // their macros (Windows' DrawText) along.
    unsigned long GetFontSetGeneration();

    using namespace VectorStorage;

    namespace {
        bool HasFill(const VectorStyle &style) {
            return style.Fill.has_value() && !std::holds_alternative<std::monostate>(style.Fill.value());
        }

        bool HasStroke(const VectorStyle &style) {
            return style.Stroke.has_value() && style.Stroke->Width > 0 &&
                   !std::holds_alternative<std::monostate>(style.Stroke->Fill);
        }

        Color WithOpacity(Color c, float opacity) {
            if (opacity >= 1.0f) return c;
            if (opacity <= 0.0f) { c.a = 0; return c; }
            c.a = static_cast<uint8_t>(std::lround(c.a * opacity));
            return c;
        }

        std::vector<GradientStop> StopsWithOpacity(const std::vector<GradientStop> &stops, float opacity) {
            if (opacity >= 1.0f) return stops;
            std::vector<GradientStop> out = stops;
            for (auto &s: out) s.color = WithOpacity(s.color, opacity);
            return out;
        }

        // A box with no area and no position is what GetBoundingBox() returns
        // for an element without geometry.
        bool EmptyBox(const Rect2Dd &b) {
            return b.width <= 0 && b.height <= 0 && b.x == 0 && b.y == 0;
        }

        // A transform that collapses the plane onto a line or a point. It
        // arrives from readers rather than from bad arithmetic here: a DWG
        // block standing in a vertical plane projects to plan view with one
        // axis scaled to zero (the bathroom sample's 'cornice' layer does
        // exactly this). Such an element has no area to draw, and handing the
        // matrix to the backend is worse than skipping it - Cairo latches a
        // non-invertible matrix as a permanent error on the context, after
        // which NOTHING renders: the rest of the drawing, the rest of the
        // page, and every later frame drawn into it.
        bool Singular(const Matrix3x3 &m) {
            return !(std::fabs(m.Determinant()) > 1e-12);   // false for NaN too
        }

        // ----- one span of a text, set in its font -----

        // The font a span is set in. The model's font size is in drawing
        // units, like every other length; the context's is in points at 96
        // dpi (1 pt = 4/3 units), which drew all document text a third too
        // large.
        FontStyle TextRunFont(const VectorTextStyle &style) {
            FontStyle fs = style.ToFontStyle();
            fs.fontSize *= 72.0f / 96.0f;
            return fs;
        }

        // A span underlined, struck through or letter-spaced is set in a
        // layout of its own, with those attributes.
        bool TextRunDecorated(const VectorTextStyle &style) {
            return style.Underline || style.StrikeThrough || std::fabs(style.LetterSpacing) > 1e-6f;
        }

        // The span in a layout of its own; what RenderText draws a decorated
        // one from, and what every one is measured with.
        std::shared_ptr<ITextLayout> LayOutTextRun(IRenderContext &ctx, const std::string &text, const VectorTextStyle &style) {
            std::shared_ptr<ITextLayout> layout = ctx.CreateDocumentTextLayout(text);
            if (!layout) return nullptr;
            layout->SetFontStyle(TextRunFont(style));
            const int bytes = static_cast<int>(text.size());
            auto attribute = [&](std::unique_ptr<ITextAttribute> a) {
                if (!a) return;
                a->SetRange(0, bytes);
                layout->InsertAttribute(std::move(a));
            };
            if (style.Underline) attribute(TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle));
            if (style.StrikeThrough) attribute(TextAttributeFactory::CreateStrikethrough(true));
            if (std::fabs(style.LetterSpacing) > 1e-6f)
                attribute(TextAttributeFactory::CreateLetterSpacing(static_cast<double>(style.LetterSpacing)));
            return layout;
        }

        // What the spans measured on one thread take (TextRunExtent), and the
        // context they are measured with: fonts are a thread's own. A box is
        // asked for all the time - every text of a drawing at every redraw,
        // to see whether it is in view - so each answer is kept: until the
        // fonts change, or they take more room than a very large drawing's.
        //
        // Every text is measured at one size and the answer scaled: letters
        // that stand where the font puts them grow in step with their size.
        // The font engine takes some milliseconds and keeps some 25 KB for
        // each size it meets, so a drawing with ten thousand sizes would take
        // half a minute to read.
        class TextRunExtents {
        public:
            ~TextRunExtents() { Gone() = true; }

            // The thread's own; null while the thread ends.
            static TextRunExtents *OfThread() {
                if (Gone()) return nullptr;
                static thread_local TextRunExtents extents;
                return &extents;
            }

            bool Measure(const std::string &words, const VectorTextStyle &style, TextRunExtent &extent) {
                // An empty line is as tall as one with a space in it.
                static const std::string space(1, ' ');
                const std::string &text = words.empty() ? space : words;
                const unsigned long fonts = GetFontSetGeneration();
                if (fonts != generation) {
                    generation = fonts;
                    known.clear();
                    lines.clear();
                    bytes = 0;
                    context.reset();           // its font map is the old fonts'
                }
                const double scale = static_cast<double>(style.FontSize) / kMeasuredAt;
                const float spacing = style.LetterSpacing == 0 ? 0.0f : static_cast<float>(style.LetterSpacing / scale);
                if (!(std::fabs(spacing) < kWidestSpacing)) return false;   // nor a number, for a size next to nothing
                auto scaled = [&](const TextRunExtent &e) {
                    extent.Width = words.empty() ? 0.0 : e.Width * scale;
                    extent.Ascent = e.Ascent * scale;
                    extent.Descent = e.Descent * scale;
                    return true;
                };

                const size_t key = KeyOf(text, style, spacing);
                if (auto it = known.find(key); it != known.end()) {
                    if (it->second.Is(text, style, spacing)) return scaled(it->second.extent);
                    Forget(it);                // another text of the same hash
                }

                if (!context) context = CreateRenderContext(Size2Di(4, 4), nullptr);
                if (!context) return false;
                VectorTextStyle at;
                at.FontFamily = style.FontFamily;
                at.FontSize = kMeasuredAt;
                at.Weight = style.Weight;
                at.Slant = style.Slant;
                at.LetterSpacing = spacing;
                const auto layout = LayOutTextRun(*context, text, at);
                if (!layout) return false;
                const UCLayoutExtents box = layout->GetLayoutExtents();
                if (!(box.logical.height > 0)) return false;   // no font to be had: the model's estimate
                // The font's line, a letter that reaches past it, and the
                // further lines of words with a line break in them.
                const double baseline = layout->GetBaseline();
                TextRunExtent measured = LineOf(at);
                measured.Width = std::max(0.0, layout->GetLayoutWidth());
                if (layout->GetLineCount() > 1)
                    measured.Descent = std::max(measured.Descent, box.logical.y + box.logical.height - baseline);
                if (box.ink.height > 0) {
                    measured.Ascent = std::max(measured.Ascent, baseline - box.ink.y);
                    measured.Descent = std::max(measured.Descent, box.ink.y + box.ink.height - baseline);
                }
                Known entry{text, at.FontFamily, at.Weight, at.Slant, spacing, measured};
                if (bytes + entry.Bytes() > kMostBytes) {
                    known.clear();
                    bytes = 0;
                }
                bytes += entry.Bytes();
                known.emplace(key, std::move(entry));
                return scaled(measured);
            }

        private:
            // The line of a font (TextRunExtent), the width left out.
            TextRunExtent LineOf(const VectorTextStyle &style) {
                const std::string key = style.FontFamily + '\n' + std::to_string(static_cast<int>(style.Weight)) + '\n' +
                                        std::to_string(static_cast<int>(style.Slant));
                if (auto it = lines.find(key); it != lines.end()) return it->second;
                VectorTextStyle plain = style;
                plain.LetterSpacing = 0;
                TextRunExtent line;
                if (const auto layout = LayOutTextRun(*context, "H", plain)) {
                    const UCLayoutExtents box = layout->GetLayoutExtents();
                    const double baseline = layout->GetBaseline();
                    const double capital = box.ink.height > 0 ? baseline - box.ink.y : 0;
                    line.Descent = std::max(0.0, box.logical.y + box.logical.height - baseline);
                    line.Ascent = capital > 0 ? capital + line.Descent : baseline - box.logical.y;
                }
                if (lines.size() >= kMostLines) lines.clear();
                return lines.emplace(key, line).first->second;
            }

            static constexpr size_t kMostLines = 2000;
            static constexpr float kMeasuredAt = 100.0f;
            static constexpr float kWidestSpacing = 1e6f;
            static constexpr size_t kMostBytes = size_t(32) << 20;   // some 200,000 short texts

            struct Known {
                std::string text;
                std::string family;
                FontWeight weight;
                FontSlant slant;
                float spacing;
                TextRunExtent extent;

                bool Is(const std::string &t, const VectorTextStyle &s, float sp) const {
                    return weight == s.Weight && slant == s.Slant && spacing == sp && text == t && family == s.FontFamily;
                }
                size_t Bytes() const { return sizeof(Known) + 32 + text.size() + family.size(); }
            };

            void Forget(std::unordered_map<size_t, Known>::iterator it) {
                bytes -= it->second.Bytes();
                known.erase(it);
            }

            static size_t KeyOf(const std::string &text, const VectorTextStyle &s, float spacing) {
                size_t h = std::hash<std::string_view>{}(text);
                auto mix = [&h](size_t v) { h ^= v + 0x9e3779b9u + (h << 6) + (h >> 2); };
                mix(std::hash<std::string_view>{}(s.FontFamily));
                mix(std::hash<float>{}(spacing));
                mix(static_cast<size_t>(s.Weight) * 8 + static_cast<size_t>(s.Slant));
                return h;
            }

            static bool &Gone() {
                static thread_local bool gone = false;
                return gone;
            }

            std::unique_ptr<IRenderContext> context;
            std::unordered_map<std::string, TextRunExtent> lines;
            std::unordered_map<size_t, Known> known;
            size_t bytes = 0;                  // what `known` takes, about
            unsigned long generation = 0;
        };

        bool MeasureTextRun(const std::string &text, const VectorTextStyle &style, TextRunExtent &extent) {
            TextRunExtents *extents = TextRunExtents::OfThread();
            return extents && extents->Measure(text, style, extent);
        }

        // A program that can draw a drawing measures its texts too.
        [[maybe_unused]] const bool textRunMeasurerGiven = (SetTextRunMeasurer(&MeasureTextRun), true);

        // Three points that fix where a fill lies in its element's space (for
        // an element whose outline spans `own`): a picture's tile corners
        // (bottom-left, bottom-right, top-left); a gradient's start, its end and a
        // point as far from the start square to them. False for a flat fill.
        bool FillHandles(const FillData &fill, const Rect2Dd &own, Point2Dd out[3]) {
            if (const PatternData *p = std::get_if<PatternData>(&fill)) {
                // Xara's bitmap fill handles: bottom-left, bottom-right, top-left.
                Point2Dd tl, tr, bl;
                if (!PatternTileCorners(*p, own, tl, tr, bl)) return false;
                out[0] = bl; out[1] = Point2Dd(bl.x + tr.x - tl.x, bl.y + tr.y - tl.y); out[2] = tl;
                return true;
            }
            const GradientData *g = std::get_if<GradientData>(&fill);
            if (!g) return false;
            auto place = [&own](GradientUnits units, const std::optional<Matrix3x3> &t, Point2Dd q) {
                if (t) q = t->Transform(q);
                if (units == GradientUnits::ObjectBoundingBox) q = Point2Dd(own.x + q.x * own.width, own.y + q.y * own.height);
                return q;
            };
            auto three = [&](GradientUnits units, const std::optional<Matrix3x3> &t, const Point2Dd &a, const Point2Dd &b) {
                const Point2Dd c(a.x - (b.y - a.y), a.y + (b.x - a.x));
                out[0] = place(units, t, a); out[1] = place(units, t, b); out[2] = place(units, t, c);
                return true;
            };
            if (const auto *l = std::get_if<LinearGradientData>(g)) return three(l->Units, l->Transform, l->Start, l->End);
            if (const auto *r = std::get_if<RadialGradientData>(g))
                return three(r->Units, r->Transform, r->Center, Point2Dd(r->Center.x + std::max(1e-6f, r->Radius), r->Center.y));
            if (const auto *c = std::get_if<ConicalGradientData>(g))
                return three(c->Units, c->Transform, c->Center, Point2Dd(c->Center.x + 1.0, c->Center.y));
            return false;
        }

        // Counts the drawn elements under `e`: those that paint an area (a
        // fill, an image, text) and those that only stroke.
        void CountInk(const VectorElement &e, size_t &painted, size_t &strokedOnly) {
            if (IsGroupType(e.Type)) {
                for (const auto &child: static_cast<const VectorGroup &>(e).Children)
                    if (child) CountInk(*child, painted, strokedOnly);
                return;
            }
            if (e.Type == VectorElementType::Image || e.Type == VectorElementType::Text ||
                e.Type == VectorElementType::TextPath || HasFill(e.Style)) ++painted;
            else if (HasStroke(e.Style)) ++strokedOnly;
        }
    }

    VectorRenderer::VectorRenderer() = default;

    VectorRenderer::~VectorRenderer() = default;

    void VectorRenderer::RenderDocument(IRenderContext *context, const VectorDocument &document) {
        auto startTime = std::chrono::high_resolution_clock::now();
        ctx = context;
        currentDocument = &document;
        inkDocument = nullptr;
        stats.Reset();

        ctx->PushState();

        // Setup viewport transform
        if (document.ViewBox.width > 0 && document.ViewBox.height > 0 &&
            options.ViewportBounds.width > 0 && options.ViewportBounds.height > 0) {
            float scaleX = options.ViewportBounds.width / document.ViewBox.width;
            float scaleY = options.ViewportBounds.height / document.ViewBox.height;
            if (document.PreserveAspectRatio != "none") {
                float scale = std::min(scaleX, scaleY);
                float dx = (options.ViewportBounds.width - document.ViewBox.width * scale) / 2;
                float dy = (options.ViewportBounds.height - document.ViewBox.height * scale) / 2;
                ctx->Translate(dx, dy);
                ctx->Scale(scale, scale);
            } else {
                ctx->Scale(scaleX, scaleY);
            }
            ctx->Translate(-document.ViewBox.x, -document.ViewBox.y);
        }

        if (options.PixelRatio != 1.0f) ctx->Scale(options.PixelRatio, options.PixelRatio);
        ApplyQualityAntialias();

        if (document.BackgroundColor.has_value()) {
            ctx->SetFillPaint(document.BackgroundColor.value());
            ctx->FillRectangle(document.ViewBox);
        }

        for (const auto &layer: document.Layers) {
            if (layer->Visible || options.RenderInvisibleElements) RenderLayer(ctx, *layer);
        }

        ctx->PopState();
        currentDocument = nullptr;

        auto endTime = std::chrono::high_resolution_clock::now();
        stats.RenderTimeMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();
    }

    void VectorRenderer::RenderLayer(IRenderContext *context, const VectorLayer &layer) {
        ctx = context;
        ctx->PushState();
        ApplyQualityAntialias();

        float layerOpacity = silhouetteMode || OutlineMode() ? 1.0f : layer.Opacity * currentOpacity;
        opacityStack.push(currentOpacity);
        currentOpacity = layerOpacity;
        ctx->SetAlpha(currentOpacity);

        for (const auto &child: layer.Children) {
            if (child) RenderElement(ctx, *child);
        }

        currentOpacity = opacityStack.top();
        opacityStack.pop();
        ctx->PopState();
    }

    void VectorRenderer::RenderElement(IRenderContext *context, const VectorElement &element) {
        ctx = context;
        if (!IsVisible(element)) return;
        if (element.Transform.has_value() && Singular(element.Transform.value())) {
            stats.ElementsCulled++;
            return;
        }

        // GetBoundingBox is in the parent's space; inside a transformed group
        // that is not document space, and testing it raw culled whole
        // subtrees that were on screen (a Xara SVG's scale(1 -1) layer).
        if (options.EnableCulling && options.ClipToViewport &&
            !IsInViewport(cullMatrix.Transform(element.GetBoundingBox()))) {
            stats.ElementsCulled++;
            return;
        }
        const Matrix3x3 parentCull = cullMatrix;
        if (element.Transform.has_value()) cullMatrix = cullMatrix * element.Transform.value();

        ctx->PushState();
        if (element.Transform.has_value()) ApplyTransform(element.Transform.value());
        ApplyStyle(element.Style);
        // The outline view shows every shape whole: clips, effects and
        // transparency are what it leaves out.
        const bool outline = OutlineMode();
        if (!outline && element.Style.ClipPath.has_value() && !element.Style.ClipPath->empty())
            ApplyClip(*element.Style.ClipPath);

        const TransparencyData *tr = element.Style.Transparency.has_value() ? &*element.Style.Transparency : nullptr;
        const bool effects = !silhouetteMode && !outline &&
                             (element.Effects.Any() ||
                              (tr && (tr->IsMasked() || tr->Mix != TransparencyMix::Mix || tr->Level > 0.0f)));
        if (effects) RenderWithEffects(element);
        else {
            // A silhouette (for a shadow or feather) takes an outward
            // contour's outermost ring with it.
            if (silhouetteMode && element.Effects.Contour.has_value() && element.Effects.Contour->Width > 0)
                RenderContour(element, *element.Effects.Contour, true);
            DrawElementBody(element);
        }

        if (options.ShowBoundingBoxes) RenderDebugBounds(element.GetBoundingBox());
        stats.ElementsRendered++;
        cullMatrix = parentCull;
        ctx->PopState();
    }

    // The element itself, in the space its Transform and clip have set up.
    void VectorRenderer::DrawElementBody(const VectorElement &element) {
        switch (element.Type) {
            case VectorElementType::Rectangle:
            case VectorElementType::RoundedRectangle:
            case VectorElementType::Circle:
            case VectorElementType::Ellipse:
            case VectorElementType::Polyline:
            case VectorElementType::Polygon:
            case VectorElementType::Path:
                RenderShape(element);
                break;
            case VectorElementType::Line:
                RenderLine(static_cast<const VectorLine &>(element));
                break;
            case VectorElementType::Text:
                RenderText(static_cast<const VectorText &>(element));
                break;
            case VectorElementType::Image:
                RenderImage(static_cast<const VectorImage &>(element));
                break;
            case VectorElementType::Group:
            case VectorElementType::Symbol:
                RenderGroup(static_cast<const VectorGroup &>(element));
                break;
            case VectorElementType::Layer:
                RenderLayer(ctx, static_cast<const VectorLayer &>(element));
                break;
            case VectorElementType::Use:
                RenderUse(static_cast<const VectorUse &>(element));
                break;
            case VectorElementType::ClipView:
                RenderClipView(static_cast<const VectorClipView &>(element));
                break;
            case VectorElementType::Blend:
                RenderBlend(static_cast<const VectorBlend &>(element));
                break;
            case VectorElementType::Mould:
                RenderMould(static_cast<const VectorMould &>(element));
                break;
            default:
                break;
        }
    }

    // Puts the element's outline on the context in the element's own
    // coordinate space (its Transform is already applied by the caller).
    // Returns false for element kinds that have no outline.
    bool VectorRenderer::BuildElementPath(const VectorElement &element) {
        switch (element.Type) {
            case VectorElementType::Rectangle:
            case VectorElementType::RoundedRectangle: {
                const auto &rect = static_cast<const VectorRect &>(element);
                if (rect.RadiusX > 0 || rect.RadiusY > 0)
                    ctx->RoundedRect(rect.Bounds.x, rect.Bounds.y, rect.Bounds.width, rect.Bounds.height,
                                     std::max(rect.RadiusX, rect.RadiusY));
                else
                    ctx->Rect(rect.Bounds.x, rect.Bounds.y, rect.Bounds.width, rect.Bounds.height);
                return true;
            }
            case VectorElementType::Circle: {
                const auto &circle = static_cast<const VectorCircle &>(element);
                ctx->Circle(circle.Center.x, circle.Center.y, circle.Radius);
                return true;
            }
            case VectorElementType::Ellipse: {
                const auto &ellipse = static_cast<const VectorEllipse &>(element);
                ctx->Ellipse(ellipse.Center.x, ellipse.Center.y, ellipse.RadiusX, ellipse.RadiusY, 0);
                return true;
            }
            case VectorElementType::Line: {
                const auto &line = static_cast<const VectorLine &>(element);
                ctx->MoveTo(line.Start.x, line.Start.y);
                ctx->LineTo(line.End.x, line.End.y);
                return true;
            }
            case VectorElementType::Polyline: {
                const auto &polyline = static_cast<const VectorPolyline &>(element);
                if (polyline.Points.size() < 2) return false;
                ctx->MoveTo(polyline.Points[0].x, polyline.Points[0].y);
                for (size_t i = 1; i < polyline.Points.size(); i++)
                    ctx->LineTo(polyline.Points[i].x, polyline.Points[i].y);
                return true;
            }
            case VectorElementType::Polygon: {
                const auto &polygon = static_cast<const VectorPolygon &>(element);
                if (polygon.Points.size() < 3) return false;
                ctx->MoveTo(polygon.Points[0].x, polygon.Points[0].y);
                for (size_t i = 1; i < polygon.Points.size(); i++)
                    ctx->LineTo(polygon.Points[i].x, polygon.Points[i].y);
                ctx->ClosePath();
                return true;
            }
            case VectorElementType::Path: {
                const auto &path = static_cast<const VectorPath &>(element);
                if (path.Path.commands.empty()) return false;
                BuildPath(path.Path);
                return true;
            }
            default:
                return false;
        }
    }

    void VectorRenderer::RenderShape(const VectorElement &element) {
        if (!BuildElementPath(element)) return;
        const VectorStyle &style = element.Style;
        const StrokeData *st = HasStroke(style) ? &*style.Stroke : nullptr;
        const bool gallery = st && (st->HasArrowheads() || st->HasWidthProfile() || st->HasBrush());
        if (!gallery || OutlineMode()) {
            FillAndStroke(style);
            return;
        }
        // A line-gallery stroke: the fill as usual, the plain stroke only
        // when neither a width profile nor a brush replaces it, then the
        // decorations from the outline.
        const Rect2Dd bounds = ctx->GetPathExtents();
        if (HasFill(style)) {
            ApplyFill(style.Fill.value(), bounds, style.FillOpacity);
            FillCurrentPath(style);
        }
        if (!st->HasWidthProfile() && !st->HasBrush()) {
            ApplyStroke(*st, bounds, style.StrokeOpacity);
            ctx->StrokePathPreserve();
        }
        ctx->ClearPath();
        RenderLineGallery(element, *st, bounds, style.StrokeOpacity);
    }

    // Fills the current path, keeping it, under the style's fill rule.
    void VectorRenderer::FillCurrentPath(const VectorStyle &style) {
        const bool evenOdd = style.ShapeFillRule == VectorStorage::FillRule::EvenOdd;
        if (evenOdd) ctx->SetFillRule(UltraCanvas::FillRule::EvenOdd);
        ctx->FillPathPreserve();
        if (evenOdd) ctx->SetFillRule(UltraCanvas::FillRule::NonZero);
    }

    // Fills and strokes the current path. Object-bounding-box gradients
    // resolve against the path's own extents, which are the element's
    // untransformed bounds because the element's Transform is on the CTM.
    void VectorRenderer::FillAndStroke(const VectorStyle &style) {
        if (OutlineMode()) {
            StrokeOutline();
            return;
        }
        const bool fill = HasFill(style);
        const bool stroke = HasStroke(style);
        if (!fill && !stroke) {
            ctx->ClearPath();
            return;
        }
        const Rect2Dd bounds = ctx->GetPathExtents();
        if (fill) {
            ApplyFill(style.Fill.value(), bounds, style.FillOpacity);
            FillCurrentPath(style);
        }
        if (stroke) {
            ApplyStroke(style.Stroke.value(), bounds, style.StrokeOpacity);
            ctx->StrokePathPreserve();
        }
        ctx->ClearPath();
    }

    void VectorRenderer::RenderLine(const VectorLine &line) {
        if (!HasStroke(line.Style) && !OutlineMode()) return;
        RenderShape(line);
    }

    void VectorRenderer::RenderText(const VectorText &text) {
        const float opacity = silhouetteMode ? 1.0f : text.Style.FillOpacity;
        Color textPaint = WithOpacity(Colors::Black, opacity);
        if (silhouetteMode) textPaint = Colors::Black;
        else if (OutlineMode()) textPaint = options.OutlineColor;
        else if (text.Style.Fill.has_value()) {
            if (auto *color = std::get_if<Color>(&text.Style.Fill.value()))
                textPaint = WithOpacity(*color, opacity);
        }
        ctx->SetTextPaint(textPaint);
        // A span in a colour of its own is painted in it, at the text's
        // opacity (not in the silhouette or the outline views).
        const bool spanColours = !silhouetteMode && !OutlineMode();

        // Each span is set in its own font (a span with no family or the
        // default size inherits the base style's), measured with the
        // context's font engine, and advanced by its real width. A span with
        // a Position of its own starts a new chunk there - SVG's text chunk,
        // a line of a text set over several - and the anchor places each
        // chunk on its own start point (it shifted every line by the width
        // of all of them together). A span underlined, struck through or
        // letter-spaced is set in a layout of its own with those attributes;
        // a plain one through the context's cached layouts. Both are a
        // document's layouts: a letter set on a whole unit, as an interface's
        // text is, was up to half a unit off - in a drawing in millimetres
        // letters touched or stood apart, in one in metres they all lay on
        // one spot. GetBoundingBox measures the same way (MeasureTextRun).
        struct Run {
            const TextSpanData *span;
            double width = 0;
            double baseline = 0;
            std::shared_ptr<ITextLayout> layout;
        };
        struct Chunk { Point2Dd start; std::vector<Run> runs; double width = 0; };
        std::vector<Chunk> chunks(1);
        chunks[0].start = text.Position;
        for (const auto &span: text.Spans) {
            if (span.Position.has_value()) {
                if (!chunks.back().runs.empty()) chunks.emplace_back();
                chunks.back().start = span.Position.value();
            }
            VectorTextStyle st = span.Style;
            if (st.FontFamily.empty()) st.FontFamily = text.BaseStyle.FontFamily;
            if (st.FontSize <= 0) st.FontSize = text.BaseStyle.FontSize;
            const FontStyle fs = TextRunFont(st);
            Run run{&span};
            if (!span.Text.empty()) {
                if (TextRunDecorated(st)) {
                    run.layout = LayOutTextRun(*ctx, span.Text, st);
                }
                if (!run.layout) {
                    ctx->SetFontFace(fs.fontFamily, fs.fontWeight, fs.fontSlant);
                    ctx->SetFontSize(fs.fontSize);
                    run.layout = ctx->GetOrCreateDocumentTextLayout(span.Text);
                }
            }
            if (run.layout) {
                // Position is the baseline (SVG x/y, and what GetBoundingBox
                // assumes); a layout is drawn from its top-left corner.
                run.width = run.layout->GetLayoutWidth();
                run.baseline = run.layout->GetBaseline();
            }
            chunks.back().width += run.width;
            chunks.back().runs.push_back(std::move(run));
        }

        for (const auto &chunk: chunks) {
            double anchorShift = 0;
            if (text.BaseStyle.Anchor == TextAnchor::Middle) anchorShift = -chunk.width / 2.0;
            else if (text.BaseStyle.Anchor == TextAnchor::End) anchorShift = -chunk.width;
            Point2Dd pos(chunk.start.x + anchorShift, chunk.start.y);
            for (const auto &run: chunk.runs) {
                if (run.layout) {
                    const auto &own = run.span->Style.FillColor;
                    ctx->SetTextPaint(spanColours && own ? WithOpacity(*own, opacity) : textPaint);
                    ctx->DrawTextLayout(*run.layout, Point2Dd(pos.x, pos.y - run.baseline));
                }
                pos.x += run.width;
            }
        }
    }

    void VectorRenderer::RenderImage(const VectorImage &image) {
        if (silhouetteMode) {
            ctx->SetFillPaint(Colors::Black);
            ctx->FillRectangle(image.Bounds);
            return;
        }
        if (OutlineMode()) {
            // The picture's frame and diagonals, as a drawing program's
            // wireframe view shows a bitmap.
            const Rect2Dd b(image.Bounds.x, image.Bounds.y, image.Bounds.width, image.Bounds.height);
            ctx->ClearPath();
            ctx->Rect(b.x, b.y, b.width, b.height);
            ctx->MoveTo(b.x, b.y);
            ctx->LineTo(b.x + b.width, b.y + b.height);
            ctx->MoveTo(b.x + b.width, b.y);
            ctx->LineTo(b.x, b.y + b.height);
            StrokeOutline();
            return;
        }
        if (image.Source.empty()) return;
        const Rect2Dd box(image.Bounds.x, image.Bounds.y, image.Bounds.width, image.Bounds.height);
        // An image embedded in the file ("data:image/png;base64,...": SVG,
        // and every bitmap libcdr passes on from a CorelDRAW file) is the
        // picture itself, not a path to one; handing it to DrawImage as a
        // path drew nothing.
        if (image.Source.compare(0, 5, "data:") == 0) {
            const InlineImageKey key{image.Source.data(), image.Source.size()};
            auto it = inlineImageCache.find(key);
            if (it == inlineImageCache.end()) {
                InlineImage decoded;
                const size_t comma = image.Source.find(',');
                const std::string header = image.Source.substr(0, comma == std::string::npos ? 0 : comma);
                if (comma != std::string::npos && header.find(";base64") != std::string::npos) {
                    const std::vector<uint8_t> bytes = Base64Decode(image.Source.substr(comma + 1));
                    if (!bytes.empty()) decoded.image = UCImage::LoadFromMemory(bytes);
                }
                it = inlineImageCache.emplace(key, std::move(decoded)).first;   // a failure is cached too
            }
            if (it->second.image) DrawPicture(*it->second.image, it->second.level, box);
            return;
        }
        // A picture named by its path keeps its proportions inside the box.
        const std::shared_ptr<UCImage> picture = UCImage::Get(image.Source);
        if (!picture || picture->GetWidth() <= 0 || picture->GetHeight() <= 0) return;
        const double fit = std::min(box.width / picture->GetWidth(), box.height / picture->GetHeight());
        const double fw = picture->GetWidth() * fit, fh = picture->GetHeight() * fit;
        DrawPicture(*picture, fileImageLevels[image.Source],
                    Rect2Dd(box.x + (box.width - fw) / 2, box.y + (box.height - fh) / 2, fw, fh));
    }

    // The picture stretched over `box`, from pixels made for the size the box
    // has on the device. IRenderContext::DrawImage asks for a pixmap the size
    // of the rectangle it is given, which is in the drawing's units: a 4000
    // pixel photograph placed 400 units wide was a 400 pixel copy, and
    // zoomed in - or on a page it had been fitted to - that copy was
    // stretched, soft where the original is sharp. The pixmap is the picture
    // halved as often as leaves a pixel for every device pixel of the box,
    // so a zoom makes a new one only where it crosses a factor of two, the
    // screen never scales down by more than that, and past the picture's own
    // resolution its own pixels are what is drawn.
    void VectorRenderer::DrawPicture(UCImage& picture, PictureLevel& level, const Rect2Dd& box) {
        const int naturalW = picture.GetWidth(), naturalH = picture.GetHeight();
        if (naturalW <= 0 || naturalH <= 0 || !(box.width > 0) || !(box.height > 0)) return;
        // The box's edges on the device (it may be turned or sheared), in
        // the pixels of the surface behind it.
        const Point2Dd o = ctx->UserToDevice(Point2Dd(box.x, box.y));
        const Point2Dd ex = ctx->UserToDevice(Point2Dd(box.x + box.width, box.y));
        const Point2Dd ey = ctx->UserToDevice(Point2Dd(box.x, box.y + box.height));
        const double deviceScale = std::max(1.0, static_cast<double>(ctx->GetDeviceScale()));
        const double wantW = std::hypot(ex.x - o.x, ex.y - o.y) * deviceScale;
        const double wantH = std::hypot(ey.x - o.x, ey.y - o.y) * deviceScale;
        if (!std::isfinite(wantW) || !std::isfinite(wantH)) return;
        // No more than this is decoded for one picture, however large the
        // file says it is.
        constexpr double kMaxPicturePixels = 64.0 * 1024.0 * 1024.0;
        int w = naturalW, h = naturalH;
        while (w > 1 && h > 1 &&
               (static_cast<double>(w) * h > kMaxPicturePixels || ((w + 1) / 2 >= wantW && (h + 1) / 2 >= wantH))) {
            w = (w + 1) / 2;
            h = (h + 1) / 2;
        }
        level.lastDrawn = ++pictureTick;
        if (!level.pixmap || level.width != w || level.height != h) {
            level.pixmap = picture.GetPixmap(w, h, ImageFitMode::Fill, 1.0f);
            level.width = w;
            level.height = h;
            TrimPictureLevels(&level);
        }
        if (level.pixmap) ctx->DrawPixmap(*level.pixmap, box, ImageFitMode::Fill);
    }

    // A renderer lives as long as its canvas, and a picture scrolled out of
    // view keeps the pixels it was last drawn from. Past the budget the ones
    // drawn longest ago are let go; drawn again, they are made again.
    void VectorRenderer::TrimPictureLevels(const PictureLevel* keep) {
        constexpr size_t kBudgetBytes = static_cast<size_t>(256) * 1024 * 1024;
        std::vector<PictureLevel*> held;
        size_t bytes = 0;
        auto count = [&](PictureLevel& l) {
            if (!l.pixmap) return;
            bytes += static_cast<size_t>(l.pixmap->GetRawWidth()) * l.pixmap->GetRawHeight() * 4;
            if (&l != keep) held.push_back(&l);
        };
        for (auto& entry : inlineImageCache) count(entry.second.level);
        for (auto& entry : fileImageLevels) count(entry.second);
        if (bytes <= kBudgetBytes) return;
        std::sort(held.begin(), held.end(),
                  [](const PictureLevel* a, const PictureLevel* b) { return a->lastDrawn < b->lastDrawn; });
        for (PictureLevel* l : held) {
            if (bytes <= kBudgetBytes) break;
            bytes -= static_cast<size_t>(l->pixmap->GetRawWidth()) * l->pixmap->GetRawHeight() * 4;
            *l = PictureLevel();
        }
    }

    void VectorRenderer::RenderGroup(const VectorGroup &group) {
        opacityStack.push(currentOpacity);
        if (!silhouetteMode && !OutlineMode()) currentOpacity *= group.Style.Opacity;
        ctx->SetAlpha(currentOpacity);
        for (const auto &child: group.Children) if (child) RenderElement(ctx, *child);
        currentOpacity = opacityStack.top();
        opacityStack.pop();
    }

    void VectorRenderer::RenderUse(const VectorUse &use) {
        if (!currentDocument || use.Reference.empty()) return;
        auto ref = currentDocument->GetDefinition(use.Reference);
        if (!ref) return;
        ctx->PushState();
        const Matrix3x3 parentCull = cullMatrix;
        ctx->Translate(use.Position.x, use.Position.y);
        cullMatrix = cullMatrix * Matrix3x3::Translate(use.Position.x, use.Position.y);
        Rect2Dd rb = ref->GetBoundingBox();
        if (use.Size.width > 0 && use.Size.height > 0 && rb.width > 0 && rb.height > 0) {
            ctx->Scale(use.Size.width / rb.width, use.Size.height / rb.height);
            cullMatrix = cullMatrix * Matrix3x3::Scale(use.Size.width / rb.width, use.Size.height / rb.height);
        }
        RenderElement(ctx, *ref);
        cullMatrix = parentCull;
        ctx->PopState();
    }

    void VectorRenderer::ApplyStyle(const VectorStyle &style) {
        ctx->SetAlpha(silhouetteMode || OutlineMode() ? 1.0 : style.Opacity * currentOpacity);
    }

    void VectorRenderer::ApplyQualityAntialias() {
        if (!ctx) return;
        const bool smooth = options.DisplayQuality == VectorDisplayQuality::Normal && options.EnableAntialiasing;
        ctx->SetAntialias(smooth ? UltraCanvas::AntialiasMode::DefaultQuality
                                 : UltraCanvas::AntialiasMode::NoAntialias);
    }

    void VectorRenderer::StrokeOutline() {
        ctx->SetStrokePaint(options.OutlineColor);
        ctx->SetStrokeWidth(DeviceWidth(1.0f));
        ctx->SetLineDash(UCDashPattern());
        ctx->SetLineJoin(LineJoin::Miter);
        ctx->SetLineCap(LineCap::Butt);
        ctx->StrokePathPreserve();
        ctx->ClearPath();
    }

    // Clips to the outlines of a <clipPath> definition. The clip is set in
    // the clipped element's space; a clip child with its own Transform is
    // built under it and the transform is undone afterwards (the context
    // keeps the path in device space, so the outline stays where it was).
    void VectorRenderer::ApplyClip(const std::string &clipId) {
        if (!currentDocument) return;
        auto def = currentDocument->GetDefinition(clipId);
        if (!def) return;
        auto *clip = dynamic_cast<const VectorClipPath *>(def.get());
        if (!clip) return;
        bool any = false;
        for (const auto &child: clip->Data.Elements) {
            if (!child) continue;
            if (child->Transform.has_value()) ApplyTransform(child->Transform.value());
            if (BuildElementPath(*child)) any = true;
            if (child->Transform.has_value()) ApplyTransform(child->Transform->Inverse());
        }
        if (!any) return;
        ctx->SetFillRule(clip->Data.ClipRule == VectorStorage::FillRule::EvenOdd
                         ? UltraCanvas::FillRule::EvenOdd : UltraCanvas::FillRule::NonZero);
        ctx->ClipPath();
        ctx->ClearPath();
        ctx->SetFillRule(UltraCanvas::FillRule::NonZero);
    }

    void VectorRenderer::ApplyFill(const FillData &fill, const Rect2Dd &bounds, float opacity) {
        if (silhouetteMode) { ctx->SetFillPaint(Colors::Black); return; }
        if (auto *c = std::get_if<Color>(&fill)) ctx->SetFillPaint(WithOpacity(*c, opacity));
        else if (auto *g = std::get_if<GradientData>(&fill)) SetupGradient(*g, bounds, opacity, false);
        else if (auto *p = std::get_if<PatternData>(&fill)) {
            if (auto paint = MakePatternPaint(*p, bounds, opacity)) ctx->SetFillPaint(paint);
            else ctx->SetFillPaint(Color(0, 0, 0, 0));
        }
        else if (auto *id = std::get_if<std::string>(&fill)) {
            if (currentDocument)
                if (auto d = currentDocument->GetDefinition(*id)) {
                    if (auto *gd = dynamic_cast<VectorGradient *>(d.get()))
                        SetupGradient(gd->Data, bounds, opacity, false);
                    else if (auto *pd = dynamic_cast<VectorPattern *>(d.get())) {
                        if (auto paint = MakePatternPaint(pd->Data, bounds, opacity)) ctx->SetFillPaint(paint);
                        else ctx->SetFillPaint(Color(0, 0, 0, 0));
                    }
                }
        }
    }


    // The user-space width of options.MinStrokePixels device pixels under the
    // current transform (the geometric mean of its two scale factors).
    float VectorRenderer::HairlineWidth() const {
        if (options.MinStrokePixels <= 0.0f) return 0.0f;
        return DeviceWidth(options.MinStrokePixels);
    }

    float VectorRenderer::DeviceWidth(float pixels) const {
        if (!ctx) return pixels;
        double a, b, c, d, e, f;
        ctx->GetTransform(a, b, c, d, e, f);
        const double scale = std::sqrt(std::fabs(a * d - b * c));
        if (!(scale > 1e-12) || !std::isfinite(scale)) return 0.0f;
        return static_cast<float>(pixels / scale);
    }

    // Line art: nine in ten of the drawn elements only stroke (a DXF plan
    // with a few solid hatches is still one).
    bool VectorRenderer::IsLineArt() {
        if (!currentDocument) return true;
        if (inkDocument != currentDocument) {
            size_t painted = 0, strokedOnly = 0;
            for (const auto &layer: currentDocument->Layers)
                if (layer) CountInk(*layer, painted, strokedOnly);
            inkDocumentIsLineArt = painted * 9 < strokedOnly;
            inkDocument = currentDocument;
        }
        return inkDocumentIsLineArt;
    }

    void VectorRenderer::ApplyStroke(const StrokeData &stroke, const Rect2Dd &bounds, float opacity) {
        // In artwork with fills a stroke thinner than the hairline is drawn
        // hairline-wide with the ink of its own width (MinStrokeOpacity):
        // solid, a 0.25 pt frame round an icon at half size read as a black
        // pixel line, much heavier than the art. Line art keeps it solid.
        const float hairline = HairlineWidth();
        float thinInk = 1.0f;
        if (stroke.Width > 0.0f && stroke.Width < hairline && options.MinStrokeOpacity < 1.0f &&
            !silhouetteMode && !IsLineArt())
            thinInk = std::min(1.0f, std::max(options.MinStrokeOpacity, stroke.Width / hairline));
        const float strokeOpacity = opacity * stroke.Opacity * thinInk;
        if (silhouetteMode) ctx->SetStrokePaint(Colors::Black);
        else if (auto *c = std::get_if<Color>(&stroke.Fill)) ctx->SetStrokePaint(WithOpacity(*c, strokeOpacity));
        else if (auto *g = std::get_if<GradientData>(&stroke.Fill)) SetupGradient(*g, bounds, strokeOpacity, true);
        else if (auto *p = std::get_if<PatternData>(&stroke.Fill)) {
            if (auto paint = MakePatternPaint(*p, bounds, strokeOpacity)) ctx->SetStrokePaint(paint);
            else ctx->SetStrokePaint(Color(0, 0, 0, 0));
        }
        else if (auto *id = std::get_if<std::string>(&stroke.Fill)) {
            if (currentDocument)
                if (auto d = currentDocument->GetDefinition(*id))
                    if (auto *gd = dynamic_cast<VectorGradient *>(d.get()))
                        SetupGradient(gd->Data, bounds, strokeOpacity, true);
        }
        ctx->SetStrokeWidth(std::max(stroke.Width, hairline));
        LineCap cap = stroke.LineCap == StrokeLineCap::Round ? LineCap::Round : (stroke.LineCap == StrokeLineCap::Square
                                                                                 ? LineCap::Square : LineCap::Butt);
        LineJoin join =
                stroke.LineJoin == StrokeLineJoin::Round ? LineJoin::Round : (stroke.LineJoin == StrokeLineJoin::Bevel
                                                                              ? LineJoin::Bevel : LineJoin::Miter);
        ctx->SetLineCap(cap);
        ctx->SetLineJoin(join);
        ctx->SetMiterLimit(stroke.MiterLimit);
        if (!stroke.DashArray.empty()) ctx->SetLineDash(UCDashPattern(stroke.DashArray, stroke.DashOffset));
    }

    void VectorRenderer::ApplyTransform(const Matrix3x3 &t) {
        ctx->Transform(t.m[0][0], t.m[1][0], t.m[0][1], t.m[1][1], t.m[0][2], t.m[1][2]);
    }

    void VectorRenderer::SetupGradient(const GradientData &gradient, const Rect2Dd &bounds, float opacity,
                                       bool forStroke) {
        std::shared_ptr<IPaintPattern> pattern;
        if (auto *l = std::get_if<LinearGradientData>(&gradient)) pattern = MakeLinearGradient(*l, bounds, opacity);
        else if (auto *r = std::get_if<RadialGradientData>(&gradient)) pattern = MakeRadialGradient(*r, bounds, opacity);
        else if (auto *c = std::get_if<ConicalGradientData>(&gradient)) {
            // No conic pattern in the render context yet: the average of the
            // stops is the honest flat substitute, and better than nothing.
            Color avg = Colors::Black;
            if (!c->Stops.empty()) {
                double r = 0, g = 0, b = 0, a = 0;
                for (const auto &s: c->Stops) { r += s.color.r; g += s.color.g; b += s.color.b; a += s.color.a; }
                double n = static_cast<double>(c->Stops.size());
                avg = Color(static_cast<uint8_t>(r / n), static_cast<uint8_t>(g / n),
                            static_cast<uint8_t>(b / n), static_cast<uint8_t>(a / n));
            }
            if (forStroke) ctx->SetStrokePaint(WithOpacity(avg, opacity));
            else ctx->SetFillPaint(WithOpacity(avg, opacity));
            return;
        }
        if (!pattern) return;
        if (forStroke) ctx->SetStrokePaint(pattern);
        else ctx->SetFillPaint(pattern);
    }

    namespace {
        PatternExtend ExtendFor(GradientSpreadMethod spread) {
            switch (spread) {
                case GradientSpreadMethod::Reflect: return PatternExtend::Reflect;
                case GradientSpreadMethod::Repeat:  return PatternExtend::Repeat;
                default:                            return PatternExtend::Pad;
            }
        }

        // Where a gradient with a Transform of its own (SVG's gradientTransform,
        // an elliptical gradient a reader builds as a scaled circle) lies: its
        // geometry stays in gradient space and the pattern is placed by
        // user = BBox * Transform * p - the bounding box's unit square mapped
        // onto the box first for ObjectBoundingBox units, as SVG orders them.
        // False when there is nothing to place (no Transform) or no box to
        // place it in (a degenerate one, which has no inverse).
        bool GradientPlacement(const std::optional<Matrix3x3>& transform, GradientUnits units, const Rect2Dd& b,
                               Matrix3x3& placement) {
            if (!transform) return false;
            placement = *transform;
            if (units == GradientUnits::ObjectBoundingBox) {
                if (!(std::fabs(b.width) > 1e-12) || !(std::fabs(b.height) > 1e-12)) return false;
                placement = Matrix3x3::Translate(b.x, b.y) * Matrix3x3::Scale(b.width, b.height) * placement;
            }
            return std::fabs(placement.Determinant()) > 1e-18;
        }

        void Place(const std::shared_ptr<IPaintPattern>& pattern, const Matrix3x3& m) {
            pattern->SetMatrix(m.m[0][0], m.m[1][0], m.m[0][1], m.m[1][1], m.m[0][2], m.m[1][2]);
        }
    }

    std::shared_ptr<IPaintPattern> VectorRenderer::MakeLinearGradient(const LinearGradientData &g, const Rect2Dd &b,
                                                                      float opacity) {
        std::shared_ptr<IPaintPattern> pattern;
        Matrix3x3 placement;
        if (GradientPlacement(g.Transform, g.Units, b, placement)) {
            pattern = ctx->CreateLinearGradientPattern(g.Start.x, g.Start.y, g.End.x, g.End.y,
                                                       StopsWithOpacity(g.Stops, opacity));
            if (pattern) Place(pattern, placement);
        } else {
            Point2Dd start, end;
            if (g.Units == GradientUnits::ObjectBoundingBox) {
                start = {b.x + g.Start.x * b.width, b.y + g.Start.y * b.height};
                end = {b.x + g.End.x * b.width, b.y + g.End.y * b.height};
            } else {
                start = g.Start;
                end = g.End;
            }
            pattern = ctx->CreateLinearGradientPattern(start.x, start.y, end.x, end.y, StopsWithOpacity(g.Stops, opacity));
        }
        if (pattern) pattern->SetExtend(ExtendFor(g.SpreadMethod));
        return pattern;
    }

    std::shared_ptr<IPaintPattern> VectorRenderer::MakeRadialGradient(const RadialGradientData &g, const Rect2Dd &b,
                                                                      float opacity) {
        std::shared_ptr<IPaintPattern> pattern;
        Matrix3x3 placement;
        if (GradientPlacement(g.Transform, g.Units, b, placement)) {
            // In gradient space the circle is a circle; the placement stretches
            // it into the ellipse an ObjectBoundingBox box or a non-uniform
            // gradientTransform makes of it.
            pattern = ctx->CreateRadialGradientPattern(g.FocalPoint.x, g.FocalPoint.y, g.FocalRadius,
                                                       g.Center.x, g.Center.y, g.Radius,
                                                       StopsWithOpacity(g.Stops, opacity));
            if (pattern) Place(pattern, placement);
        } else {
            Point2Dd center, focal;
            double radius, focalRadius;
            if (g.Units == GradientUnits::ObjectBoundingBox) {
                center = {b.x + g.Center.x * b.width, b.y + g.Center.y * b.height};
                focal = {b.x + g.FocalPoint.x * b.width, b.y + g.FocalPoint.y * b.height};
                const double k = std::max(b.width, b.height);
                radius = g.Radius * k;
                focalRadius = g.FocalRadius * k;
            } else {
                center = g.Center;
                focal = g.FocalPoint;
                radius = g.Radius;
                focalRadius = g.FocalRadius;
            }
            pattern = ctx->CreateRadialGradientPattern(focal.x, focal.y, focalRadius, center.x, center.y, radius,
                                                       StopsWithOpacity(g.Stops, opacity));
        }
        if (pattern) pattern->SetExtend(ExtendFor(g.SpreadMethod));
        return pattern;
    }

    // Every command kind - relative forms, H/V lines, smooth cubics and
    // quadratics, SVG arcs - is normalised by PathOps to absolute move /
    // line / cubic segments, so nothing is approximated here.
    void VectorRenderer::BuildPath(const PathData &pathData) {
        const auto segs = VectorConverter::PathOps::NormalizePath(pathData);
        stats.PathCommandsProcessed += static_cast<uint32_t>(pathData.commands.size());
        for (const auto &s: segs) {
            switch (s.kind) {
                case VectorConverter::PathOps::FlatSeg::Move:
                    ctx->MoveTo(s.p[0].x, s.p[0].y);
                    break;
                case VectorConverter::PathOps::FlatSeg::Line:
                    ctx->LineTo(s.p[0].x, s.p[0].y);
                    break;
                case VectorConverter::PathOps::FlatSeg::Cubic:
                    ctx->BezierCurveTo(s.p[0].x, s.p[0].y, s.p[1].x, s.p[1].y, s.p[2].x, s.p[2].y);
                    break;
            }
            if (s.closeAfter) ctx->ClosePath();
        }
    }


    // ===========================================================================
    // EFFECTS: shadow, feather, transparency ramps and mixes
    // ===========================================================================

    namespace {
        void HashMix(size_t &h, size_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); }
        void HashDouble(size_t &h, double d) { HashMix(h, std::hash<double>()(d)); }
        void HashRect(size_t &h, const Rect2Dd &r) {
            HashDouble(h, r.x); HashDouble(h, r.y); HashDouble(h, r.width); HashDouble(h, r.height);
        }

        // A fingerprint of what an element's silhouette depends on, so a
        // cached raster is reused across frames and replaced after an edit.
        size_t GeometryHash(const VectorElement &e) {
            size_t h = static_cast<size_t>(e.Type) * 31 + 7;
            HashRect(h, e.GetBoundingBox());
            if (e.Transform.has_value())
                for (int r = 0; r < 2; ++r)
                    for (int c = 0; c < 3; ++c) HashDouble(h, e.Transform->m[r][c]);
            HashMix(h, e.Style.Fill.has_value() ? 1u : 0u);
            if (e.Style.Stroke.has_value()) {
                HashDouble(h, e.Style.Stroke->Width);
                HashMix(h, e.Style.Stroke->WidthProfile.size());
                HashMix(h, static_cast<size_t>(e.Style.Stroke->StartArrow.Kind) * 8 +
                           static_cast<size_t>(e.Style.Stroke->EndArrow.Kind));
            }
            switch (e.Type) {
                case VectorElementType::Path:
                    for (const auto &c: static_cast<const VectorPath &>(e).Path.commands) {
                        HashMix(h, static_cast<size_t>(c.Type));
                        for (float v: c.Parameters) HashDouble(h, v);
                    }
                    break;
                case VectorElementType::Polyline:
                    for (const auto &p: static_cast<const VectorPolyline &>(e).Points) { HashDouble(h, p.x); HashDouble(h, p.y); }
                    break;
                case VectorElementType::Polygon:
                    for (const auto &p: static_cast<const VectorPolygon &>(e).Points) { HashDouble(h, p.x); HashDouble(h, p.y); }
                    break;
                case VectorElementType::Text: {
                    const auto &t = static_cast<const VectorText &>(e);
                    HashDouble(h, t.Position.x); HashDouble(h, t.Position.y);
                    for (const auto &sp: t.Spans) { HashMix(h, std::hash<std::string>()(sp.Text)); HashDouble(h, sp.Style.FontSize); }
                    break;
                }
                case VectorElementType::Mould:
                    for (const auto &c: static_cast<const VectorMould &>(e).Shape.commands)
                        for (float v: c.Parameters) HashDouble(h, v);
                    [[fallthrough]];
                case VectorElementType::Group:
                case VectorElementType::Symbol:
                case VectorElementType::Layer:
                case VectorElementType::ClipView:
                case VectorElementType::Blend:
                    for (const auto &c: static_cast<const VectorGroup &>(e).Children) if (c) HashMix(h, GeometryHash(*c));
                    break;
                default:
                    break;
            }
            if (e.Effects.Contour.has_value()) { HashDouble(h, e.Effects.Contour->Width); HashMix(h, e.Effects.Contour->Steps); }
            return h;
        }

        // Three box passes approximate a gaussian of `sigma` pixels on the
        // alpha of a premultiplied ARGB32 buffer whose colour is black, so
        // alpha is the whole pixel. Outside the buffer counts as clear.
        void BlurAlpha(uint32_t *px, int w, int h, double sigma) {
            if (!px || w <= 0 || h <= 0 || sigma < 0.3) return;
            const int r = std::max(1, static_cast<int>(std::lround((std::sqrt(4.0 * sigma * sigma + 1.0) - 1.0) / 2.0)));
            const size_t n = static_cast<size_t>(w) * h;
            std::vector<float> a(n), tmp(n);
            for (size_t i = 0; i < n; ++i) a[i] = static_cast<float>(px[i] >> 24) / 255.0f;
            const float norm = 1.0f / (2 * r + 1);
            for (int pass = 0; pass < 3; ++pass) {
                for (int y = 0; y < h; ++y) {                 // horizontal
                    const float *row = &a[static_cast<size_t>(y) * w];
                    float *out = &tmp[static_cast<size_t>(y) * w];
                    float sum = 0;
                    for (int x = 0; x <= std::min(r, w - 1); ++x) sum += row[x];
                    for (int x = 0; x < w; ++x) {
                        out[x] = sum * norm;
                        const int add = x + r + 1, sub = x - r;
                        if (add < w) sum += row[add];
                        if (sub >= 0) sum -= row[sub];
                    }
                }
                for (int x = 0; x < w; ++x) {                 // vertical
                    float sum = 0;
                    for (int y = 0; y <= std::min(r, h - 1); ++y) sum += tmp[static_cast<size_t>(y) * w + x];
                    for (int y = 0; y < h; ++y) {
                        a[static_cast<size_t>(y) * w + x] = sum * norm;
                        const int add = y + r + 1, sub = y - r;
                        if (add < h) sum += tmp[static_cast<size_t>(add) * w + x];
                        if (sub >= 0) sum -= tmp[static_cast<size_t>(sub) * w + x];
                    }
                }
            }
            for (size_t i = 0; i < n; ++i) {
                const float v = std::min(1.0f, std::max(0.0f, a[i]));
                px[i] = static_cast<uint32_t>(std::lround(v * 255.0f)) << 24;
            }
        }

        UltraCanvas::BlendMode ToBlendMode(TransparencyMix mix) {
            switch (mix) {
                case TransparencyMix::StainedGlass: return UltraCanvas::BlendMode::Multiply;
                case TransparencyMix::Bleach: return UltraCanvas::BlendMode::Screen;
                case TransparencyMix::Contrast: return UltraCanvas::BlendMode::Overlay;
                case TransparencyMix::Saturation: return UltraCanvas::BlendMode::Saturation;
                case TransparencyMix::Darken: return UltraCanvas::BlendMode::Darken;
                case TransparencyMix::Lighten: return UltraCanvas::BlendMode::Lighten;
                case TransparencyMix::Brightness: return UltraCanvas::BlendMode::HardLight;
                case TransparencyMix::Luminosity: return UltraCanvas::BlendMode::Luminosity;
                case TransparencyMix::Hue: return UltraCanvas::BlendMode::Hue;
                case TransparencyMix::Mix:
                default: return UltraCanvas::BlendMode::Normal;
            }
        }

        // How far the element or its children draw past their box: the widest
        // stroke, and the slanted or swung letters at the ends of a text (its
        // box is as wide as its letters advance). For the raster's padding.
        double StrokePadOf(const VectorElement &e) {
            double pad = 0;
            if (e.Style.Stroke.has_value()) {
                pad = e.Style.Stroke->Width;
                if (e.Style.Stroke->HasArrowheads()) pad *= 4.0 * std::max(e.Style.Stroke->StartArrow.Scale, e.Style.Stroke->EndArrow.Scale);
            }
            if (e.Type == VectorElementType::Text) {
                const auto &text = static_cast<const VectorText &>(e);
                double size = 0;
                for (const auto &span: text.Spans)
                    size = std::max(size, static_cast<double>(span.Style.FontSize > 0 ? span.Style.FontSize : text.BaseStyle.FontSize));
                pad += size * 0.3;
            }
            if (IsGroupType(e.Type))
                for (const auto &c: static_cast<const VectorGroup &>(e).Children) if (c) pad = std::max(pad, StrokePadOf(*c));
            if (e.Effects.Contour.has_value() && e.Effects.Contour->Width > 0) pad += e.Effects.Contour->Width;
            if (e.Effects.Bevel.has_value() && e.Effects.Bevel->Outer) pad += e.Effects.Bevel->Indent;
            return pad;
        }

        // The colour an element paints with, for colour runs: a flat fill,
        // a gradient's first stop, else the stroke's colour, else black.
        Color FlatColourOf(const VectorStyle &style) {
            if (style.Fill.has_value()) {
                if (auto *c = std::get_if<Color>(&*style.Fill)) return *c;
                if (auto *g = std::get_if<GradientData>(&*style.Fill)) {
                    if (auto *l = std::get_if<LinearGradientData>(g)) { if (!l->Stops.empty()) return l->Stops.front().color; }
                    else if (auto *r = std::get_if<RadialGradientData>(g)) { if (!r->Stops.empty()) return r->Stops.front().color; }
                }
            }
            if (style.Stroke.has_value())
                if (auto *c = std::get_if<Color>(&style.Stroke->Fill)) return *c;
            return Color(0, 0, 0, 255);
        }

        void RgbToHsv(const Color &c, double &h, double &s, double &v) {
            const double r = c.r / 255.0, g = c.g / 255.0, b = c.b / 255.0;
            const double mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b));
            v = mx;
            const double d = mx - mn;
            s = mx > 0 ? d / mx : 0;
            if (d < 1e-9) { h = 0; return; }
            if (mx == r) h = std::fmod((g - b) / d, 6.0);
            else if (mx == g) h = (b - r) / d + 2;
            else h = (r - g) / d + 4;
            h *= 60;
            if (h < 0) h += 360;
        }
        Color HsvToRgb(double h, double s, double v, uint8_t a) {
            h = std::fmod(std::fmod(h, 360.0) + 360.0, 360.0);
            const double c = v * s, x = c * (1 - std::fabs(std::fmod(h / 60.0, 2.0) - 1)), m = v - c;
            double r = 0, g = 0, b = 0;
            if (h < 60) { r = c; g = x; } else if (h < 120) { r = x; g = c; } else if (h < 180) { g = c; b = x; }
            else if (h < 240) { g = x; b = c; } else if (h < 300) { r = x; b = c; } else { r = c; b = x; }
            auto ch = [](double q) { return static_cast<uint8_t>(std::lround(std::min(1.0, std::max(0.0, q)) * 255.0)); };
            return Color(ch(r + m), ch(g + m), ch(b + m), a);
        }

        // The colour `t` of the way from `a` to `b` along the run.
        Color RunColour(const Color &a, const Color &b, double t, VectorStorage::ColourBlendKind kind) {
            t = std::min(1.0, std::max(0.0, t));
            auto ch = [](double q) { return static_cast<uint8_t>(std::lround(std::min(255.0, std::max(0.0, q)))); };
            const uint8_t alpha = ch(a.a + (b.a - a.a) * t);
            switch (kind) {
                case VectorStorage::ColourBlendKind::Constant:
                    return a;
                case VectorStorage::ColourBlendKind::Rainbow:
                case VectorStorage::ColourBlendKind::AltRainbow: {
                    double ha, sa, va, hb, sb, vb;
                    RgbToHsv(a, ha, sa, va);
                    RgbToHsv(b, hb, sb, vb);
                    if (sa < 1e-6) ha = hb;
                    if (sb < 1e-6) hb = ha;
                    double dh = hb - ha;
                    if (dh > 180) dh -= 360;
                    if (dh < -180) dh += 360;
                    if (kind == VectorStorage::ColourBlendKind::AltRainbow) dh = dh > 0 ? dh - 360 : dh + 360;
                    return HsvToRgb(ha + dh * t, sa + (sb - sa) * t, va + (vb - va) * t, alpha);
                }
                case VectorStorage::ColourBlendKind::Fade:
                default:
                    return Color(ch(a.r + (b.r - a.r) * t), ch(a.g + (b.g - a.g) * t), ch(a.b + (b.b - a.b) * t), alpha);
            }
        }

        // The element's outline flattened into its own space, groups as
        // the union of their children's (transforms applied).
        PolygonSet OutlinePolygonsOf(const VectorElement &e) {
            if (IsGroupType(e.Type)) {
                PolygonSet all;
                for (const auto &c: static_cast<const VectorGroup &>(e).Children) {
                    if (!c) continue;
                    PolygonSet part = OutlinePolygonsOf(*c);
                    if (c->Transform.has_value())
                        for (auto &ring: part)
                            for (auto &p: ring) p = c->Transform->Transform(p);
                    all.insert(all.end(), part.begin(), part.end());
                }
                return PolygonBoolean(all, VectorStorage::FillRule::NonZero, PolygonSet(), VectorStorage::FillRule::NonZero,
                                      VectorStorage::PathBooleanOp::Union);
            }
            PathData pd;
            if (!BuildOutlinePath(e, pd)) return {};
            PolygonSet polys = FlattenToPolygons(pd);
            // An unfilled stroked shape contours around its stroke.
            if (!HasFill(e.Style) && HasStroke(e.Style))
                polys = OffsetPolygons(polys, VectorStorage::FillRule::NonZero, e.Style.Stroke->Width / 2.0);
            return polys;
        }

        // Felzenszwalb / Huttenlocher squared distance transform, one
        // dimension; `f` holds 0 on the sources and +inf elsewhere.
        void DistanceTransform1D(const float *f, float *d, int n, int *v, float *z) {
            int k = 0;
            v[0] = 0;
            z[0] = -1e20f;
            z[1] = 1e20f;
            for (int q = 1; q < n; ++q) {
                float s;
                while (true) {
                    s = ((f[q] + q * static_cast<float>(q)) - (f[v[k]] + v[k] * static_cast<float>(v[k]))) / (2.0f * (q - v[k]));
                    if (s <= z[k] && k > 0) --k; else break;
                }
                ++k;
                v[k] = q;
                z[k] = s;
                z[k + 1] = 1e20f;
            }
            k = 0;
            for (int q = 0; q < n; ++q) {
                while (z[k + 1] < q) ++k;
                d[q] = (q - v[k]) * static_cast<float>(q - v[k]) + f[v[k]];
            }
        }
        // Euclidean distance (pixels) of every pixel to the nearest source
        // pixel (`inside` true), 0 on the sources.
        std::vector<float> DistanceTo(const std::vector<char> &inside, int w, int h) {
            std::vector<float> f(static_cast<size_t>(w) * h);
            for (size_t i = 0; i < f.size(); ++i) f[i] = inside[i] ? 0.0f : 1e20f;
            const int n = std::max(w, h);
            std::vector<float> row(n), out(n), z(n + 1);
            std::vector<int> v(n);
            for (int x = 0; x < w; ++x) {
                for (int y = 0; y < h; ++y) row[y] = f[static_cast<size_t>(y) * w + x];
                DistanceTransform1D(row.data(), out.data(), h, v.data(), z.data());
                for (int y = 0; y < h; ++y) f[static_cast<size_t>(y) * w + x] = out[y];
            }
            for (int y = 0; y < h; ++y) {
                float *r = &f[static_cast<size_t>(y) * w];
                DistanceTransform1D(r, out.data(), w, v.data(), z.data());
                for (int x = 0; x < w; ++x) r[x] = std::sqrt(out[x]);
            }
            return f;
        }

        // The rim's height at `t` (0 at the edge, 1 a full indent in) for
        // each of Xara's bevel profiles, approximated.
        double BevelProfile(VectorStorage::BevelKind kind, double t) {
            t = std::min(1.0, std::max(0.0, t));
            auto smooth = [](double q) { return q * q * (3 - 2 * q); };
            auto ripple = [](double q, double k) { return (1 - std::cos(2 * M_PI * k * q)) / 2; };
            switch (kind) {
                case VectorStorage::BevelKind::Round: return std::sin(t * M_PI / 2);
                case VectorStorage::BevelKind::HalfRound: return 1 - std::sqrt(std::max(0.0, 1 - t * t));
                case VectorStorage::BevelKind::Frame: return t < 0.5 ? 2 * t : 2 - 2 * t;
                case VectorStorage::BevelKind::Mesa1: return std::min(1.0, 1.5 * t);
                case VectorStorage::BevelKind::Mesa2: return std::min(1.0, 3.0 * t);
                case VectorStorage::BevelKind::Smooth1: return smooth(t);
                case VectorStorage::BevelKind::Smooth2: return smooth(smooth(t));
                case VectorStorage::BevelKind::Point1: return 1 - std::fabs(2 * t - 1);
                case VectorStorage::BevelKind::Point2a: return 1 - std::fabs(std::fmod(4 * t, 2.0) - 1);
                case VectorStorage::BevelKind::Point2b: return t < 0.5 ? 1 - std::fabs(4 * t - 1) : std::min(1.0, 2 * t - 1) * 0.5 + 0.5;
                case VectorStorage::BevelKind::Ruffle2a: return ripple(t, 2);
                case VectorStorage::BevelKind::Ruffle2b: return ripple(t, 2) * 0.5 + t * 0.5;
                case VectorStorage::BevelKind::Ruffle3a: return ripple(t, 3);
                case VectorStorage::BevelKind::Ruffle3b: return ripple(t, 3) * 0.5 + t * 0.5;
                case VectorStorage::BevelKind::Flat:
                default: return t;
            }
        }
    }

    std::shared_ptr<UCPixmap> VectorRenderer::PatternTilePixmap(const PatternData &p, const Rect2Dd &b,
                                                                 float opacity, Rect2Dd &tile, Matrix3x3 &T) {
        if (!ctx || !p.Content || p.Content->Children.empty()) return nullptr;
        // The tile in user space (before the pattern's own Transform):
        // fractions of the bounding box for ObjectBoundingBox units.
        tile = p.PatternRect;
        if (p.Units == GradientUnits::ObjectBoundingBox) {
            tile = Rect2Dd(b.x + p.PatternRect.x * b.width, b.y + p.PatternRect.y * b.height,
                           p.PatternRect.width * b.width, p.PatternRect.height * b.height);
        }
        if (!(tile.width > 1e-9) || !(tile.height > 1e-9) || !std::isfinite(tile.width) || !std::isfinite(tile.height))
            return nullptr;
        T = p.Transform ? *p.Transform : Matrix3x3::Identity();
        if (!(std::fabs(T.Determinant()) > 1e-18)) return nullptr;

        // The tile's edges on the device give its raster size.
        auto dev = [&](double x, double y) { return ctx->UserToDevice(T.Transform(Point2Dd(x, y))); };
        const Point2Dd o = dev(tile.x, tile.y);
        const Point2Dd ex = dev(tile.x + tile.width, tile.y);
        const Point2Dd ey = dev(tile.x, tile.y + tile.height);
        constexpr double kMaxPixels = 4096.0;
        double wpx = std::hypot(ex.x - o.x, ex.y - o.y), hpx = std::hypot(ey.x - o.x, ey.y - o.y);
        if (!std::isfinite(wpx) || !std::isfinite(hpx)) return nullptr;
        // A picture is not drawn finer than its own pixels need: one tile
        // never holds more than twice the image's resolution.
        if (const VectorImage *img = BitmapFillImage(p)) {
            wpx = std::min(wpx, std::max(1.0, img->Bounds.width * 2.0));
            hpx = std::min(hpx, std::max(1.0, img->Bounds.height * 2.0));
        }
        const int w = std::max(1, static_cast<int>(std::ceil(std::min(wpx, kMaxPixels))));
        const int h = std::max(1, static_cast<int>(std::ceil(std::min(hpx, kMaxPixels))));

        const Rect2Dd vb = p.ViewBox;
        const bool hasViewBox = vb.width > 0 && vb.height > 0;
        size_t key = 0;
        HashDouble(key, w); HashDouble(key, h); HashDouble(key, opacity);
        HashDouble(key, tile.width); HashDouble(key, tile.height);
        if (hasViewBox) { HashDouble(key, vb.x); HashDouble(key, vb.y); HashDouble(key, vb.width); HashDouble(key, vb.height); }
        HashDouble(key, OutlineMode() ? 1.0 : 0.0);

        std::shared_ptr<UCPixmap> pm;
        auto it = patternCache.find(p.Content.get());
        if (it != patternCache.end() && it->second.key == key && it->second.pixmap) {
            pm = it->second.pixmap;
        } else {
            std::unique_ptr<IRenderContext> off = CreateRenderContext(Size2Di(w, h), nullptr);
            if (!off) return nullptr;
            off->Clear(Color(0, 0, 0, 0));
            off->Scale(w / tile.width, h / tile.height);
            // The content's origin is the tile's corner (SVG), or its
            // viewBox fills the tile.
            if (hasViewBox) {
                off->Scale(tile.width / vb.width, tile.height / vb.height);
                off->Translate(-vb.x, -vb.y);
            }
            IRenderContext *savedCtx = ctx;
            const float savedOpacity = currentOpacity;
            const VectorRenderOptions savedOptions = options;
            const Matrix3x3 savedCull = cullMatrix;
            ctx = off.get();
            currentOpacity = opacity;
            options.EnableCulling = false;
            options.ShowBoundingBoxes = false;
            cullMatrix = Matrix3x3::Identity();
            ctx->SetAlpha(opacity);
            for (const auto &child: p.Content->Children) if (child) RenderElement(ctx, *child);
            ctx = savedCtx;
            currentOpacity = savedOpacity;
            options = savedOptions;
            cullMatrix = savedCull;

            pm = std::make_shared<UCPixmap>();
            if (!pm->Init(w, h)) return nullptr;
            off->FlushToSurface(pm->GetSurface(), Point2Dd(0, 0));
            pm->MarkDirty();
            pm->Flush();
            if (patternCache.size() > 64) patternCache.clear();
            PatternTile &t = patternCache[p.Content.get()];
            t.content = p.Content;
            t.pixmap = pm;
            t.key = key;
        }
        return pm;
    }

    std::shared_ptr<IPaintPattern> VectorRenderer::MakePatternPaint(const PatternData &p, const Rect2Dd &b,
                                                                    float opacity) {
        Rect2Dd tile;
        Matrix3x3 T = Matrix3x3::Identity();
        std::shared_ptr<UCPixmap> pm = PatternTilePixmap(p, b, opacity, tile, T);
        if (!pm) return nullptr;
        auto paint = ctx->CreatePixmapPattern(*pm, tile, p.Extend);
        if (paint && p.Transform) Place(paint, T);
        return paint;
    }

    std::shared_ptr<IPaintPattern> VectorRenderer::PictureTransparencyMask(const TransparencyData &t, const Rect2Dd &b) {
        if (!t.IsPicture()) return nullptr;
        Rect2Dd tile;
        Matrix3x3 T = Matrix3x3::Identity();
        std::shared_ptr<UCPixmap> picture = PatternTilePixmap(*t.Picture, b, 1.0f, tile, T);
        if (!picture) return nullptr;
        const float dark = std::clamp(t.Stops.front().Level, 0.0f, 1.0f);
        const float light = std::clamp(t.Stops.back().Level, 0.0f, 1.0f);
        std::shared_ptr<UCPixmap> mask;
        auto it = maskCache.find(picture.get());
        if (it != maskCache.end() && it->second.dark == dark && it->second.light == light) {
            mask = it->second.mask;
        } else {
            // Each pixel's brightness gives its level between the two
            // stops; the mask's alpha is what stays visible.
            const int w = picture->GetWidth(), h = picture->GetHeight();
            mask = std::make_shared<UCPixmap>();
            if (!mask->Init(w, h)) return nullptr;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    const uint32_t px = picture->GetPixel(x, y);   // premultiplied ARGB
                    const uint32_t a = px >> 24;
                    double lum = 0.0;
                    if (a > 0) {
                        const double r = ((px >> 16) & 0xFF) * 255.0 / a, g = ((px >> 8) & 0xFF) * 255.0 / a,
                                     bl = (px & 0xFF) * 255.0 / a;
                        lum = (0.2126 * r + 0.7152 * g + 0.0722 * bl) / 255.0;
                    }
                    const double level = dark + (light - dark) * std::clamp(lum, 0.0, 1.0);
                    const uint32_t keep = static_cast<uint32_t>(std::lround((1.0 - level) * 255.0));
                    mask->SetPixel(x, y, keep << 24);
                }
            mask->MarkDirty();
            if (maskCache.size() > 64) maskCache.clear();
            MaskTile &m = maskCache[picture.get()];
            m.picture = picture;
            m.mask = mask;
            m.dark = dark;
            m.light = light;
        }
        auto paint = ctx->CreatePixmapPattern(*mask, tile, t.Picture->Extend);
        if (paint && t.Picture->Transform) Place(paint, T);
        return paint;
    }

    void VectorRenderer::RenderWithEffects(const VectorElement &element) {
        const TransparencyData *t = element.Style.Transparency.has_value() ? &*element.Style.Transparency : nullptr;
        const bool tGroup = t && (t->IsMasked() || t->Mix != TransparencyMix::Mix || t->Level > 0.0f);
        const bool feather = element.Effects.Feather.has_value() && element.Effects.Feather->Radius > 0;

        if (element.Effects.Shadow.has_value()) RenderShadow(element, *element.Effects.Shadow);

        // The mix is the operator the finished group is painted with, so it
        // has to be in force before the group is pushed (popping the group
        // restores it); inside the group the parts composite normally.
        if (tGroup) {
            ctx->SetBlendMode(ToBlendMode(t->Mix));
            ctx->BeginGroup();
            ctx->SetBlendMode(UltraCanvas::BlendMode::Normal);
        }
        if (feather) ctx->BeginGroup();

        // An outward contour lies behind the object, an inward one over it;
        // the bevel is lit over whatever the object drew.
        const ContourEffect *contour = element.Effects.Contour.has_value() ? &*element.Effects.Contour : nullptr;
        if (contour) RenderContour(element, *contour, true);
        DrawElementBody(element);
        if (contour) RenderContour(element, *contour, false);
        if (element.Effects.Bevel.has_value()) RenderBevel(element, *element.Effects.Bevel);

        if (feather) {
            const EffectRaster *r = SilhouetteOf(element, element.Effects.Feather->Radius);
            std::shared_ptr<IPaintPattern> mask;
            if (r && r->alpha) mask = ctx->CreatePixmapPattern(*r->alpha, r->rect, PatternExtend::NoExtend);
            ctx->EndGroupMasked(mask);
        }
        if (tGroup) {
            auto mask = t->IsPicture() ? PictureTransparencyMask(*t, element.GetBoundingBox()) : TransparencyMask(*t);
            if (mask) ctx->EndGroupMasked(mask);
            else ctx->EndGroup(1.0 - std::min(1.0f, std::max(0.0f, t->Level)));
            ctx->SetBlendMode(UltraCanvas::BlendMode::Normal);
        }
    }

    const VectorRenderer::EffectRaster *VectorRenderer::SilhouetteOf(const VectorElement &element, float blur) {
        const Rect2Dd box = element.GetBoundingBox();
        if (box.width < 0 || box.height < 0) return nullptr;
        blur = std::max(0.0f, blur);

        // Device pixels per element unit under the current transform; the
        // raster is isotropic at the larger axis and capped in size.
        const Point2Dd o = ctx->UserToDevice(Point2Dd(0, 0));
        const Point2Dd ux = ctx->UserToDevice(Point2Dd(1, 0));
        const Point2Dd uy = ctx->UserToDevice(Point2Dd(0, 1));
        double s = std::max(std::hypot(ux.x - o.x, ux.y - o.y), std::hypot(uy.x - o.x, uy.y - o.y));
        if (!(s > 1e-6) || !std::isfinite(s)) s = 1.0;
        const double padU = blur * 2.0 + StrokePadOf(element) + 2.0 / s;
        const double fullW = box.width + 2 * padU, fullH = box.height + 2 * padU;
        constexpr double kMaxPixels = 4096.0;
        if (fullW * s > kMaxPixels) s = kMaxPixels / fullW;
        if (fullH * s > kMaxPixels) s = kMaxPixels / fullH;
        const int w = std::max(1, static_cast<int>(std::ceil(fullW * s)));
        const int h = std::max(1, static_cast<int>(std::ceil(fullH * s)));

        size_t key = GeometryHash(element);
        HashDouble(key, s);
        HashDouble(key, blur);
        auto it = effectCache.find(&element);
        if (it != effectCache.end() && it->second.key == key && it->second.alpha) return &it->second;

        std::unique_ptr<IRenderContext> off = CreateRenderContext(Size2Di(w, h), nullptr);
        if (!off) return nullptr;
        off->Clear(Color(0, 0, 0, 0));
        off->Translate(padU * s, padU * s);
        off->Scale(s, s);
        off->Translate(-box.x, -box.y);
        PaintSilhouette(off.get(), element);
        auto pm = std::make_shared<UCPixmap>();
        if (!pm->Init(w, h)) return nullptr;
        off->FlushToSurface(pm->GetSurface(), Point2Dd(0, 0));
        pm->MarkDirty();
        pm->Flush();
        // The penumbra spans about 3.3 sigma (5 % to 95 % of the ramp).
        BlurAlpha(pm->GetPixelData(), w, h, blur * s / 3.3);
        pm->MarkDirty();

        if (effectCache.size() > 256) effectCache.clear();
        EffectRaster &r = effectCache[&element];
        r.alpha = pm;
        r.key = key;
        r.rect = Rect2Dd(box.x - padU, box.y - padU, w / s, h / s);
        return &r;
    }

    void VectorRenderer::PaintSilhouette(IRenderContext *off, const VectorElement &element) {
        IRenderContext *savedCtx = ctx;
        const float savedOpacity = currentOpacity;
        const bool savedMode = silhouetteMode;
        const VectorRenderOptions savedOptions = options;
        ctx = off;
        silhouetteMode = true;
        currentOpacity = 1.0f;
        options.EnableCulling = false;
        options.ShowBoundingBoxes = false;
        ctx->SetAlpha(1.0);
        if (element.Effects.Contour.has_value() && element.Effects.Contour->Width > 0)
            RenderContour(element, *element.Effects.Contour, true);
        DrawElementBody(element);
        ctx = savedCtx;
        silhouetteMode = savedMode;
        currentOpacity = savedOpacity;
        options = savedOptions;
    }

    // ===========================================================================
    // CONTOUR
    // ===========================================================================

    const VectorRenderer::ContourRings *VectorRenderer::ContourRingsOf(const VectorElement &element, const ContourEffect &c) {
        size_t key = GeometryHash(element);
        HashDouble(key, c.Width);
        HashMix(key, static_cast<size_t>(c.Steps));
        auto it = contourCache.find(&element);
        if (it != contourCache.end() && it->second.key == key) return &it->second;
        if (contourCache.size() > 256) contourCache.clear();
        ContourRings &r = contourCache[&element];
        r.key = key;
        r.rings.clear();
        const PolygonSet base = OutlinePolygonsOf(element);
        if (base.empty()) return &r;
        const int steps = std::max(1, std::min(c.Steps, 64));
        for (int i = 1; i <= steps; ++i) {
            const double d = c.Width * static_cast<double>(i) / steps;
            r.rings.push_back(OffsetPolygons(base, VectorStorage::FillRule::NonZero, d, StrokeLineJoin::Round));
        }
        return &r;
    }

    void VectorRenderer::RenderContour(const VectorElement &element, const ContourEffect &c, bool behind) {
        if (c.Steps <= 0 || std::fabs(c.Width) < 1e-3) return;
        const bool outward = c.Width > 0;
        if (behind != outward) return;
        const ContourRings *rings = ContourRingsOf(element, c);
        if (!rings || rings->rings.empty()) return;
        const int steps = static_cast<int>(rings->rings.size());
        const Color base = FlatColourOf(element.Style);
        const bool strokeOnly = !HasFill(element.Style) && HasStroke(element.Style);
        ctx->PushState();
        ctx->SetFillRule(UltraCanvas::FillRule::NonZero);
        // Outward: the outermost ring first, the object over the innermost.
        // Inward: the largest inset first, the smallest (the outermost
        // colour) on top.
        for (int n = 0; n < steps; ++n) {
            const int i = outward ? steps - n : n + 1;
            const PolygonSet &ring = rings->rings[i - 1];
            if (ring.empty()) continue;
            const Color col = silhouetteMode ? Colors::Black
                                             : WithOpacity(RunColour(base, c.Colour, static_cast<double>(i) / steps, c.Blend), 1.0f);
            ctx->ClearPath();
            BuildPath(PolygonsToPath(ring));
            if (strokeOnly) {
                ctx->SetStrokePaint(col);
                ctx->SetStrokeWidth(element.Style.Stroke->Width);
                ctx->StrokePathPreserve();
            } else {
                ctx->SetFillPaint(col);
                ctx->FillPathPreserve();
            }
            ctx->ClearPath();
        }
        ctx->PopState();
    }

    // ===========================================================================
    // BEVEL
    // ===========================================================================

    const VectorRenderer::BevelRaster *VectorRenderer::BevelRasterOf(const VectorElement &element, const BevelEffect &b) {
        const Rect2Dd box = element.GetBoundingBox();
        if (box.width < 0 || box.height < 0) return nullptr;
        const double indent = std::max(0.5f, b.Indent);
        const Point2Dd o = ctx->UserToDevice(Point2Dd(0, 0));
        const Point2Dd ux = ctx->UserToDevice(Point2Dd(1, 0));
        const Point2Dd uy = ctx->UserToDevice(Point2Dd(0, 1));
        double s = std::max(std::hypot(ux.x - o.x, ux.y - o.y), std::hypot(uy.x - o.x, uy.y - o.y));
        if (!(s > 1e-6) || !std::isfinite(s)) s = 1.0;
        const double padU = (b.Outer ? indent : 0.0) + StrokePadOf(element) + 2.0 / s;
        const double fullW = box.width + 2 * padU, fullH = box.height + 2 * padU;
        constexpr double kMaxPixels = 2048.0;
        if (fullW * s > kMaxPixels) s = kMaxPixels / fullW;
        if (fullH * s > kMaxPixels) s = kMaxPixels / fullH;
        const int w = std::max(1, static_cast<int>(std::ceil(fullW * s)));
        const int h = std::max(1, static_cast<int>(std::ceil(fullH * s)));

        size_t key = GeometryHash(element);
        HashDouble(key, s);
        HashDouble(key, indent);
        HashDouble(key, b.LightAngle);
        HashDouble(key, b.Tilt);
        HashDouble(key, b.Contrast);
        HashMix(key, static_cast<size_t>(b.Kind) * 2 + (b.Outer ? 1 : 0));
        auto it = bevelCache.find(&element);
        if (it != bevelCache.end() && it->second.key == key && it->second.light) return &it->second;

        std::unique_ptr<IRenderContext> off = CreateRenderContext(Size2Di(w, h), nullptr);
        if (!off) return nullptr;
        off->Clear(Color(0, 0, 0, 0));
        off->Translate(padU * s, padU * s);
        off->Scale(s, s);
        off->Translate(-box.x, -box.y);
        PaintSilhouette(off.get(), element);
        UCPixmap cov;
        if (!cov.Init(w, h)) return nullptr;
        off->FlushToSurface(cov.GetSurface(), Point2Dd(0, 0));
        cov.MarkDirty();
        cov.Flush();
        const uint32_t *px = cov.GetPixelData();
        const size_t n = static_cast<size_t>(w) * h;
        std::vector<char> inside(n);
        std::vector<float> coverage(n);
        for (size_t i = 0; i < n; ++i) {
            coverage[i] = static_cast<float>(px[i] >> 24) / 255.0f;
            inside[i] = coverage[i] >= 0.5f;
        }
        // Distance from the rim's outer edge: for an inner bevel the
        // distance of inside pixels to the outside, for an outer one the
        // distance of outside pixels to the inside.
        std::vector<char> source(n);
        for (size_t i = 0; i < n; ++i) source[i] = b.Outer ? inside[i] : !inside[i];
        const std::vector<float> dist = DistanceTo(source, w, h);
        const double rim = indent * s;
        std::vector<float> height(n);
        std::vector<float> band(n);
        for (size_t i = 0; i < n; ++i) {
            const bool inBand = b.Outer ? (!inside[i] && dist[i] <= rim) : inside[i];
            const double t = std::min(1.0, dist[i] / rim);
            height[i] = inBand ? static_cast<float>(BevelProfile(b.Kind, b.Outer ? 1.0 - t : t)) : (b.Outer ? 0.0f : 1.0f);
            band[i] = inBand ? (b.Outer ? 1.0f : coverage[i]) : 0.0f;
        }
        // A little smoothing keeps the pixel steps of the silhouette out of
        // the normals.
        {
            std::vector<float> tmp(n);
            for (int pass = 0; pass < 2; ++pass) {
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) {
                        float sum = 0; int cnt = 0;
                        for (int dx = -1; dx <= 1; ++dx) {
                            const int xx = x + dx;
                            if (xx < 0 || xx >= w) continue;
                            sum += height[static_cast<size_t>(y) * w + xx]; ++cnt;
                        }
                        tmp[static_cast<size_t>(y) * w + x] = sum / cnt;
                    }
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) {
                        float sum = 0; int cnt = 0;
                        for (int dy = -1; dy <= 1; ++dy) {
                            const int yy = y + dy;
                            if (yy < 0 || yy >= h) continue;
                            sum += tmp[static_cast<size_t>(yy) * w + x]; ++cnt;
                        }
                        height[static_cast<size_t>(y) * w + x] = sum / cnt;
                    }
            }
        }
        // Lighting: the surface normal from the height gradient (the rim
        // rises by its own width), against the light's direction.
        const double angle = b.LightAngle * M_PI / 180.0, tilt = std::max(5.0, std::min(85.0, static_cast<double>(b.Tilt))) * M_PI / 180.0;
        const double lx = std::cos(angle) * std::cos(tilt), ly = -std::sin(angle) * std::cos(tilt), lz = std::sin(tilt);
        const double strength = 2.0 * std::max(0.0f, std::min(1.0f, b.Contrast));
        auto light = std::make_shared<UCPixmap>(), dark = std::make_shared<UCPixmap>();
        if (!light->Init(w, h) || !dark->Init(w, h)) return nullptr;
        uint32_t *lp = light->GetPixelData(), *dp = dark->GetPixelData();
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const size_t i = static_cast<size_t>(y) * w + x;
                lp[i] = dp[i] = 0;
                if (band[i] <= 0) continue;
                const float hl = height[static_cast<size_t>(y) * w + std::max(0, x - 1)], hr = height[static_cast<size_t>(y) * w + std::min(w - 1, x + 1)];
                const float hu = height[static_cast<size_t>(std::max(0, y - 1)) * w + x], hd = height[static_cast<size_t>(std::min(h - 1, y + 1)) * w + x];
                const double gx = (hr - hl) / 2.0 * rim, gy = (hd - hu) / 2.0 * rim;
                const double nl = std::sqrt(gx * gx + gy * gy + 1.0);
                const double nx = -gx / nl, ny = -gy / nl, nz = 1.0 / nl;
                const double shade = (nx * lx + ny * ly + nz * lz - lz) * strength;
                const double a = std::min(1.0, std::fabs(shade)) * band[i];
                const uint32_t alpha = static_cast<uint32_t>(std::lround(a * 255.0));
                if (shade > 0) lp[i] = (alpha << 24) | (alpha << 16) | (alpha << 8) | alpha;   // premultiplied white
                else dp[i] = alpha << 24;
            }
        }
        light->MarkDirty();
        dark->MarkDirty();
        if (bevelCache.size() > 128) bevelCache.clear();
        BevelRaster &r = bevelCache[&element];
        r.light = light;
        r.dark = dark;
        r.key = key;
        r.rect = Rect2Dd(box.x - padU, box.y - padU, w / s, h / s);
        return &r;
    }

    void VectorRenderer::RenderBevel(const VectorElement &element, const BevelEffect &b) {
        if (silhouetteMode) {
            if (!b.Outer) return;
            // An outer bevel widens the silhouette by its indent.
            const ContourEffect ring{1, b.Indent, VectorStorage::ColourBlendKind::Constant, Colors::Black, false, 0, 0, 0, 0};
            RenderContour(element, ring, true);
            return;
        }
        const BevelRaster *r = BevelRasterOf(element, b);
        if (!r || !r->light || !r->dark) return;
        ctx->PushState();
        ctx->SetImageSmoothing(true);
        if (b.Outer) {
            // The outer rim is the object's colour grown by the indent,
            // under the object, lit like the rest.
            const ContourEffect ring{1, b.Indent, VectorStorage::ColourBlendKind::Constant, FlatColourOf(element.Style), false, 0, 0, 0, 0};
            RenderContour(element, ring, true);
            DrawElementBody(element);
        }
        ctx->DrawMask(Color(255, 255, 255, static_cast<uint8_t>(std::lround(255 * currentOpacity))), *r->light, r->rect, ImageFitMode::Fill);
        ctx->DrawMask(Color(0, 0, 0, static_cast<uint8_t>(std::lround(255 * currentOpacity))), *r->dark, r->rect, ImageFitMode::Fill);
        ctx->PopState();
    }

    // ===========================================================================
    // CLIPVIEW, BLEND, MOULD
    // ===========================================================================

    void VectorRenderer::RenderClipView(const VectorClipView &clip) {
        const auto keyholes = clip.KeyholeShapes();
        if (OutlineMode()) {
            // Unclipped: the keyholes' outlines and the whole of every
            // member, so a clipped-away shape can still be found.
            for (const auto &k: keyholes) if (k) RenderElement(ctx, *k);
            for (const auto &child: clip.Contents()) if (child) RenderElement(ctx, *child);
            return;
        }
        bool any = false;
        ctx->ClearPath();
        for (const auto &k: keyholes) {
            if (!k) continue;
            if (k->Transform.has_value()) ApplyTransform(*k->Transform);
            if (BuildElementPath(*k)) any = true;
            if (k->Transform.has_value()) ApplyTransform(k->Transform->Inverse());
        }
        if (!any) { ctx->ClearPath(); return; }
        ctx->PushState();
        ctx->SetFillRule(UltraCanvas::FillRule::NonZero);
        ctx->ClipPath();
        ctx->ClearPath();
        opacityStack.push(currentOpacity);
        if (!silhouetteMode) currentOpacity *= clip.Style.Opacity;
        ctx->SetAlpha(currentOpacity);
        for (const auto &child: clip.Contents()) if (child) RenderElement(ctx, *child);
        currentOpacity = opacityStack.top();
        opacityStack.pop();
        ctx->PopState();
    }

    void VectorRenderer::RenderBlend(const VectorBlend &blend) {
        opacityStack.push(currentOpacity);
        if (!silhouetteMode) currentOpacity *= blend.Style.Opacity;
        ctx->SetAlpha(currentOpacity);
        const auto &kids = blend.Children;
        for (size_t i = 0; i < kids.size(); ++i) {
            if (!kids[i]) continue;
            RenderElement(ctx, *kids[i]);
            if (i + 1 < kids.size() && kids[i + 1]) RenderBlendSteps(*kids[i], *kids[i + 1], blend);
        }
        currentOpacity = opacityStack.top();
        opacityStack.pop();
    }

    namespace {
        // A polyline resampled to `n` points spaced evenly by arc length.
        std::vector<Point2Dd> Resample(const std::vector<Point2Dd> &pts, bool closed, int n) {
            std::vector<Point2Dd> src = pts;
            if (closed && !src.empty()) src.push_back(src.front());
            std::vector<Point2Dd> out;
            if (src.size() < 2 || n < 2) return out;
            std::vector<double> cum(src.size(), 0.0);
            for (size_t i = 1; i < src.size(); ++i) cum[i] = cum[i - 1] + std::hypot(src[i].x - src[i - 1].x, src[i].y - src[i - 1].y);
            const double total = cum.back();
            if (total < 1e-9) { out.assign(n, src.front()); return out; }
            size_t seg = 1;
            const int count = closed ? n : n - 1;
            for (int k = 0; k <= count; ++k) {
                if (closed && k == count) break;
                const double d = total * k / count;
                while (seg + 1 < src.size() && cum[seg] < d) ++seg;
                const double span = cum[seg] - cum[seg - 1];
                const double t = span > 1e-12 ? (d - cum[seg - 1]) / span : 0.0;
                out.emplace_back(src[seg - 1].x + (src[seg].x - src[seg - 1].x) * t, src[seg - 1].y + (src[seg].y - src[seg - 1].y) * t);
            }
            return out;
        }
        double SignedArea(const std::vector<Point2Dd> &r) {
            double a = 0;
            for (size_t i = 0, n = r.size(); i < n; ++i) a += r[i].x * r[(i + 1) % n].y - r[(i + 1) % n].x * r[i].y;
            return a / 2;
        }
    }

    void VectorRenderer::RenderBlendSteps(const VectorElement &a, const VectorElement &b, const VectorBlend &blend) {
        const int steps = std::max(0, std::min(blend.Steps, 500));
        if (steps == 0) return;
        PathData pa, pb;
        if (!BuildOutlinePath(a, pa) || !BuildOutlinePath(b, pb)) return;
        auto flat = [](const PathData &pd, const VectorElement &e) {
            std::vector<FlatSubpath> subs = FlattenPathData(pd);
            if (e.Transform.has_value())
                for (auto &s: subs)
                    for (auto &p: s.Points) p = e.Transform->Transform(p);
            return subs;
        };
        const std::vector<FlatSubpath> fa = flat(pa, a), fb = flat(pb, b);
        const size_t pairs = std::min(fa.size(), fb.size());
        if (pairs == 0) return;

        // Each pair of subpaths resampled to the same count, the second
        // wound like the first and started at its nearest point.
        struct Pair { std::vector<Point2Dd> from, to; bool closed; };
        std::vector<Pair> matched;
        for (size_t i = 0; i < pairs; ++i) {
            const bool closed = fa[i].Closed || fb[i].Closed;
            int n = blend.OneToOne ? static_cast<int>(std::max(fa[i].Points.size(), fb[i].Points.size()))
                                   : static_cast<int>(std::max<size_t>(64, std::max(fa[i].Points.size(), fb[i].Points.size())));
            n = std::min(n, 2048);
            std::vector<Point2Dd> from = Resample(fa[i].Points, closed, n), to = Resample(fb[i].Points, closed, n);
            if (from.size() != to.size() || from.size() < 2) continue;
            if (closed) {
                if ((SignedArea(from) < 0) != (SignedArea(to) < 0)) std::reverse(to.begin(), to.end());
                size_t bestShift = 0;
                double best = 1e300;
                for (size_t sh = 0; sh < to.size(); ++sh) {
                    double d = 0;
                    for (size_t k = 0; k < to.size() && d < best; ++k) {
                        const Point2Dd &q = to[(k + sh) % to.size()];
                        d += (q.x - from[k].x) * (q.x - from[k].x) + (q.y - from[k].y) * (q.y - from[k].y);
                    }
                    if (d < best) { best = d; bestShift = sh; }
                }
                std::rotate(to.begin(), to.begin() + bestShift, to.end());
            }
            matched.push_back({from, to, closed});
        }
        if (matched.empty()) return;

        const Color fillA = FlatColourOf(a.Style), fillB = FlatColourOf(b.Style);
        const bool fills = HasFill(a.Style) || HasFill(b.Style);
        const bool strokes = HasStroke(a.Style) || HasStroke(b.Style);
        const float wA = HasStroke(a.Style) ? a.Style.Stroke->Width : 0.0f, wB = HasStroke(b.Style) ? b.Style.Stroke->Width : 0.0f;
        Color sA = Colors::Black, sB = Colors::Black;
        if (HasStroke(a.Style)) if (auto *c = std::get_if<Color>(&a.Style.Stroke->Fill)) sA = *c;
        if (HasStroke(b.Style)) if (auto *c = std::get_if<Color>(&b.Style.Stroke->Fill)) sB = *c;
        if (!HasStroke(a.Style)) sA = sB;
        if (!HasStroke(b.Style)) sB = sA;

        ctx->PushState();
        for (int st = 1; st <= steps; ++st) {
            const double t = static_cast<double>(st) / (steps + 1);
            const float opacity = static_cast<float>(a.Style.Opacity + (b.Style.Opacity - a.Style.Opacity) * t);
            ctx->SetAlpha(silhouetteMode ? 1.0 : opacity * currentOpacity);
            ctx->ClearPath();
            for (const Pair &pr : matched) {
                for (size_t k = 0; k < pr.from.size(); ++k) {
                    const double x = pr.from[k].x + (pr.to[k].x - pr.from[k].x) * t;
                    const double y = pr.from[k].y + (pr.to[k].y - pr.from[k].y) * t;
                    if (k == 0) ctx->MoveTo(x, y); else ctx->LineTo(x, y);
                }
                if (pr.closed) ctx->ClosePath();
            }
            if (fills) {
                ctx->SetFillPaint(silhouetteMode ? Colors::Black : RunColour(fillA, fillB, t, blend.ColourEffect));
                ctx->FillPathPreserve();
            }
            if (strokes) {
                const float w = static_cast<float>(wA + (wB - wA) * t);
                if (w > 0) {
                    ctx->SetStrokePaint(silhouetteMode ? Colors::Black : RunColour(sA, sB, t, blend.ColourEffect));
                    ctx->SetStrokeWidth(w);
                    ctx->StrokePathPreserve();
                }
            }
            ctx->ClearPath();
        }
        ctx->PopState();
    }

    void VectorRenderer::RenderMould(const VectorMould &mould) {
        Point2Dd corners[4];
        const Rect2Dd src = mould.EffectiveSourceBounds();
        if (!mould.ShapeCorners(corners) || src.width <= 0 || src.height <= 0) {
            RenderGroup(mould);
            return;
        }
        opacityStack.push(currentOpacity);
        if (!silhouetteMode) currentOpacity *= mould.Style.Opacity;
        ctx->SetAlpha(currentOpacity);
        for (const auto &child: mould.Children) if (child) RenderMoulded(*child, mould, Matrix3x3::Identity());
        currentOpacity = opacityStack.top();
        opacityStack.pop();
    }

    void VectorRenderer::RenderMoulded(const VectorElement &e, const VectorMould &mould, const Matrix3x3 &parentToMould) {
        if (!IsVisible(e)) return;
        const Matrix3x3 M = e.Transform.has_value() ? parentToMould * (*e.Transform) : parentToMould;
        if (IsGroupType(e.Type)) {
            opacityStack.push(currentOpacity);
            if (!silhouetteMode) currentOpacity *= e.Style.Opacity;
            ctx->SetAlpha(currentOpacity);
            for (const auto &c: static_cast<const VectorGroup &>(e).Children) if (c) RenderMoulded(*c, mould, M);
            currentOpacity = opacityStack.top();
            opacityStack.pop();
            return;
        }
        PathData pd;
        if (!BuildOutlinePath(e, pd)) {
            // Text and images are not bent: they are drawn through the
            // straight map nearest the mould, their anchor (bottom-left)
            // where the mould takes it - slanted onto a cube's face, not
            // only moved there.
            const Rect2Dd box = e.GetBoundingBox();
            const Point2Dd anchor = M.Transform(Point2Dd(box.x, box.y + box.height));
            const Matrix3x3 A = mould.AffineAt(anchor);
            ctx->PushState();
            ApplyTransform(Singular(A) ? Matrix3x3::Identity() : A);
            ApplyTransform(parentToMould);
            RenderElement(ctx, e);
            ctx->PopState();
            return;
        }
        const Rect2Dd src = mould.EffectiveSourceBounds();
        const double maxSeg = std::max(0.5, std::min(src.width, src.height) / 40.0);
        const std::vector<FlatSubpath> flat = FlattenPathData(pd);
        double loX = 1e300, loY = 1e300, hiX = -1e300, hiY = -1e300;   // the outline's own box
        // The outline bent: each segment cut into pieces short enough to
        // follow the warp.
        auto traceOutline = [&]() {
            ctx->ClearPath();
            for (const FlatSubpath &sub: flat) {
                std::vector<Point2Dd> pts = sub.Points;
                if (pts.empty()) continue;
                if (sub.Closed) pts.push_back(pts.front());
                bool first = true;
                for (size_t i = 0; i < pts.size(); ++i) {
                    loX = std::min(loX, pts[i].x); hiX = std::max(hiX, pts[i].x);
                    loY = std::min(loY, pts[i].y); hiY = std::max(hiY, pts[i].y);
                    const Point2Dd p = M.Transform(pts[i]);
                    if (first) {
                        const Point2Dd w = mould.Warp(p);
                        ctx->MoveTo(w.x, w.y);
                        first = false;
                        continue;
                    }
                    const Point2Dd prev = M.Transform(pts[i - 1]);
                    const double len = std::hypot(p.x - prev.x, p.y - prev.y);
                    const int pieces = std::max(1, static_cast<int>(std::ceil(len / maxSeg)));
                    for (int k = 1; k <= pieces; ++k) {
                        const double t = static_cast<double>(k) / pieces;
                        const Point2Dd w = mould.Warp(Point2Dd(prev.x + (p.x - prev.x) * t, prev.y + (p.y - prev.y) * t));
                        ctx->LineTo(w.x, w.y);
                    }
                }
                if (sub.Closed) ctx->ClosePath();
            }
        };
        ctx->PushState();
        ApplyStyle(e.Style);
        traceOutline();
        // A gradient or a picture fill is laid out in the element's own
        // space, which the outline has left. As Xara does, the fill is not
        // bent: its handles (a picture's tile corners, a gradient's start,
        // end and a point square to them) go where the mould takes them,
        // and the fill follows them straight.
        const bool paintFill = HasFill(e.Style) && !std::holds_alternative<Color>(e.Style.Fill.value()) &&
                               !OutlineMode() && !silhouetteMode && hiX > loX && hiY > loY;
        if (!paintFill) {
            FillAndStroke(e.Style);
            ctx->PopState();
            return;
        }
        const Rect2Dd own(loX, loY, hiX - loX, hiY - loY);
        Point2Dd ref[3];
        if (!FillHandles(e.Style.Fill.value(), own, ref)) {
            ref[0] = Point2Dd(loX, loY); ref[1] = Point2Dd(hiX, loY); ref[2] = Point2Dd(loX, hiY);
        }
        Point2Dd w[3];
        for (int k = 0; k < 3; ++k) w[k] = mould.Warp(M.Transform(ref[k]));
        // own -> mould through the three handles.
        const Matrix3x3 P = Matrix3x3::FromValues(ref[1].x - ref[0].x, ref[2].x - ref[0].x, ref[1].y - ref[0].y,
                                                  ref[2].y - ref[0].y, ref[0].x, ref[0].y);
        const Matrix3x3 W = Matrix3x3::FromValues(w[1].x - w[0].x, w[2].x - w[0].x, w[1].y - w[0].y,
                                                  w[2].y - w[0].y, w[0].x, w[0].y);
        if (Singular(P) || Singular(W)) {
            FillAndStroke(e.Style);
            ctx->PopState();
            return;
        }
        const Matrix3x3 A = W * P.Inverse();
        ApplyTransform(A);
        ApplyFill(e.Style.Fill.value(), own, e.Style.FillOpacity);
        FillCurrentPath(e.Style);
        ApplyTransform(A.Inverse());
        if (HasStroke(e.Style)) {
            ApplyStroke(e.Style.Stroke.value(), ctx->GetPathExtents(), e.Style.StrokeOpacity);
            ctx->StrokePathPreserve();
        }
        ctx->ClearPath();
        ctx->PopState();
    }

    void VectorRenderer::RenderShadow(const VectorElement &element, const ShadowEffect &sh) {
        if (sh.Darkness <= 0) return;
        const EffectRaster *r = SilhouetteOf(element, sh.Blur);
        if (!r || !r->alpha) return;
        Color c = sh.Colour;
        c.a = static_cast<uint8_t>(std::lround(std::min(1.0f, std::max(0.0f, sh.Darkness)) * 255.0f));
        ctx->PushState();
        ctx->SetImageSmoothing(true);
        switch (sh.Kind) {
            case ShadowKind::Glow:
                ctx->DrawMask(c, *r->alpha, r->rect, ImageFitMode::Fill);
                break;
            case ShadowKind::Floor: {
                // Squash toward the element's bottom edge and shear sideways:
                // x' = x + shear * (bottom - y), y' = bottom - squash * (bottom - y).
                const Rect2Dd box = element.GetBoundingBox();
                const double bottom = box.y + box.height;
                ctx->Translate(sh.Offset.x, bottom);
                ctx->Transform(1.0, 0.0, -sh.FloorShear, std::max(0.05f, sh.FloorSquash), 0.0, 0.0);
                ctx->Translate(0.0, -bottom);
                ctx->DrawMask(c, *r->alpha, r->rect, ImageFitMode::Fill);
                break;
            }
            case ShadowKind::Wall:
            default:
                ctx->DrawMask(c, *r->alpha,
                              Rect2Dd(r->rect.x + sh.Offset.x, r->rect.y + sh.Offset.y, r->rect.width, r->rect.height),
                              ImageFitMode::Fill);
                break;
        }
        ctx->PopState();
    }

    std::shared_ptr<IPaintPattern> VectorRenderer::TransparencyMask(const TransparencyData &t) {
        if (!t.IsGradient()) return nullptr;
        std::vector<GradientStop> stops;
        stops.reserve(t.Stops.size());
        for (const auto &st: t.Stops) {
            const float alpha = 1.0f - std::min(1.0f, std::max(0.0f, st.Level));
            stops.emplace_back(st.Position, Color(0, 0, 0, static_cast<uint8_t>(std::lround(alpha * 255.0f))));
        }
        switch (t.Shape) {
            case TransparencyShape::Linear:
                return ctx->CreateLinearGradientPattern(t.Start.x, t.Start.y, t.End.x, t.End.y, stops);
            case TransparencyShape::Radial: {
                const double r = std::max(1e-3, std::hypot(t.End.x - t.Start.x, t.End.y - t.Start.y));
                return ctx->CreateRadialGradientPattern(t.Start.x, t.Start.y, 0.0, t.Start.x, t.Start.y, r, stops);
            }
            case TransparencyShape::Conical: {
                const double a0 = std::atan2(t.End.y - t.Start.y, t.End.x - t.Start.x);
                return ctx->CreateConicGradientPattern(t.Start.x, t.Start.y, a0, a0 + 2.0 * M_PI, stops);
            }
            case TransparencyShape::Flat:
            default:
                return nullptr;
        }
    }

    // ===========================================================================
    // LINE GALLERY: arrowheads, variable width, brushes
    // ===========================================================================
    // The geometry comes from the model (FlattenPathData, PathEndpoints,
    // ArrowheadOutline, VariableWidthOutline) so the XAR writer bakes the
    // same shapes this draws.

    namespace {
        Point2Dd Unit(const Point2Dd &v) {
            const double l = std::hypot(v.x, v.y);
            return l > 1e-12 ? Point2Dd(v.x / l, v.y / l) : Point2Dd(1, 0);
        }
    }

    void VectorRenderer::RenderLineGallery(const VectorElement &element, const StrokeData &stroke,
                                           const Rect2Dd &bounds, float opacity) {
        PathData pd;
        if (!BuildOutlinePath(element, pd)) return;
        SetGalleryPaint(stroke, bounds, opacity);
        if (stroke.HasWidthProfile()) {
            const PathData band = VariableWidthOutline(pd, stroke);
            if (!band.commands.empty()) {
                ctx->ClearPath();
                BuildPath(band);
                ctx->SetFillRule(UltraCanvas::FillRule::EvenOdd);
                ctx->FillPathPreserve();
                ctx->ClearPath();
                ctx->SetFillRule(UltraCanvas::FillRule::NonZero);
            }
        } else if (stroke.HasBrush()) {
            for (const auto &sub: FlattenPathData(pd)) StampBrush(sub.Points, stroke);
        }
        if (stroke.HasArrowheads()) {
            Point2Dd start, startDir, end, endDir;
            if (PathEndpoints(pd, start, startDir, end, endDir)) {
                SetGalleryPaint(stroke, bounds, opacity);
                if (stroke.StartArrow.IsSet()) DrawArrowhead(stroke.StartArrow, start, startDir, stroke);
                if (stroke.EndArrow.IsSet()) DrawArrowhead(stroke.EndArrow, end, endDir, stroke);
            }
        }
    }

    // The stroke's paint as both fill and stroke source, for the filled
    // decorations and the open ones.
    void VectorRenderer::SetGalleryPaint(const StrokeData &stroke, const Rect2Dd &bounds, float opacity) {
        ctx->SetLineDash(UCDashPattern());
        ctx->SetStrokeWidth(stroke.Width);
        ctx->SetLineCap(LineCap::Round);
        ctx->SetLineJoin(LineJoin::Round);
        if (silhouetteMode) {
            ctx->SetFillPaint(Colors::Black);
            ctx->SetStrokePaint(Colors::Black);
            return;
        }
        const float a = opacity * stroke.Opacity;
        if (auto *g = std::get_if<GradientData>(&stroke.Fill)) {
            SetupGradient(*g, bounds, a, false);
            SetupGradient(*g, bounds, a, true);
            return;
        }
        Color c = Colors::Black;
        if (auto *col = std::get_if<Color>(&stroke.Fill)) c = *col;
        ctx->SetFillPaint(WithOpacity(c, a));
        ctx->SetStrokePaint(WithOpacity(c, a));
    }

    void VectorRenderer::DrawArrowhead(const ArrowheadData &arrow, const Point2Dd &tip, const Point2Dd &d,
                                       const StrokeData &stroke) {
        bool stroked = false;
        const PathData outline = ArrowheadOutline(arrow, tip, d, stroke.Width, stroked);
        if (outline.commands.empty()) return;
        ctx->ClearPath();
        BuildPath(outline);
        if (stroked) ctx->StrokePathPreserve();
        else ctx->FillPathPreserve();
        ctx->ClearPath();
    }

    void VectorRenderer::FillVariableWidth(const std::vector<Point2Dd> &pts, bool closed, const StrokeData &stroke) {
        // Kept for the header's sake; RenderLineGallery uses the model's
        // VariableWidthOutline over the whole path instead.
        PathData pd;
        for (size_t i = 0; i < pts.size(); ++i) {
            PathCommand c;
            c.Type = i == 0 ? PathCommandType::MoveTo : PathCommandType::LineTo;
            c.Parameters = {static_cast<float>(pts[i].x), static_cast<float>(pts[i].y)};
            pd.commands.push_back(c);
        }
        if (closed) { PathCommand z; z.Type = PathCommandType::ClosePath; pd.commands.push_back(z); pd.Closed = true; }
        const PathData band = VariableWidthOutline(pd, stroke);
        if (band.commands.empty()) return;
        ctx->ClearPath();
        BuildPath(band);
        ctx->SetFillRule(UltraCanvas::FillRule::EvenOdd);
        ctx->FillPathPreserve();
        ctx->ClearPath();
        ctx->SetFillRule(UltraCanvas::FillRule::NonZero);
    }

    void VectorRenderer::StampBrush(const std::vector<Point2Dd> &pts, const StrokeData &stroke) {
        const BrushData &b = *stroke.Brush;
        if (!b.Stamp || pts.size() < 2) return;
        const Rect2Dd sb = b.Stamp->GetBoundingBox();
        if (sb.width <= 0 || sb.height <= 0) return;
        const double k = (std::max(0.5f, stroke.Width) * std::max(0.01f, b.Scale)) / sb.height;
        const double step = std::max(0.25, sb.width * k * std::max(0.05f, b.Spacing));
        std::vector<double> cum(pts.size(), 0.0);
        for (size_t i = 1; i < pts.size(); ++i)
            cum[i] = cum[i - 1] + std::hypot(pts[i].x - pts[i - 1].x, pts[i].y - pts[i - 1].y);
        const double total = cum.back();
        if (total <= 1e-9) return;
        const VectorRenderOptions savedOptions = options;
        options.EnableCulling = false;
        size_t seg = 1;
        int stamps = 0;
        for (double dist = 0; dist <= total + 1e-9 && stamps < 4000; dist += step, ++stamps) {
            while (seg + 1 < pts.size() && cum[seg] < dist) ++seg;
            const double segLen = cum[seg] - cum[seg - 1];
            const double u = segLen > 1e-12 ? std::min(1.0, std::max(0.0, (dist - cum[seg - 1]) / segLen)) : 0.0;
            const Point2Dd p(pts[seg - 1].x + (pts[seg].x - pts[seg - 1].x) * u,
                             pts[seg - 1].y + (pts[seg].y - pts[seg - 1].y) * u);
            const Point2Dd t = Unit(Point2Dd(pts[seg].x - pts[seg - 1].x, pts[seg].y - pts[seg - 1].y));
            ctx->PushState();
            ctx->Translate(p.x, p.y);
            if (b.Rotate) ctx->Rotate(std::atan2(t.y, t.x));
            ctx->Scale(k, k);
            ctx->Translate(-(sb.x + sb.width / 2), -(sb.y + sb.height / 2));
            RenderElement(ctx, *b.Stamp);
            ctx->PopState();
        }
        options = savedOptions;
    }

    bool VectorRenderer::IsVisible(const VectorElement &e) const {
        return e.Style.Visible && e.Style.Display && e.Style.Opacity > 0;
    }

    bool VectorRenderer::IsInViewport(const Rect2Dd &b) const {
        if (options.ViewportBounds.width <= 0 || options.ViewportBounds.height <= 0) return true;
        if (EmptyBox(b)) return true;   // an element without bounds (a group of definitions) is never culled
        return !(b.x + b.width < options.ViewportBounds.x || b.y + b.height < options.ViewportBounds.y ||
                 b.x > options.ViewportBounds.x + options.ViewportBounds.width ||
                 b.y > options.ViewportBounds.y + options.ViewportBounds.height);
    }

    void VectorRenderer::RenderDebugBounds(const Rect2Dd &b) {
        ctx->PushState();
        ctx->SetStrokePaint(options.DebugColor);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRectangle(b);
        ctx->PopState();
    }

    void VectorRenderer::ClearCaches() { effectCache.clear(); bevelCache.clear(); contourCache.clear(); inlineImageCache.clear(); fileImageLevels.clear(); patternCache.clear(); maskCache.clear(); }

    bool BuildVectorElementOutline(IRenderContext *context, const VectorElement &element) {
        if (!context) return false;
        VectorRenderer r;
        r.ctx = context;
        return r.BuildElementPath(element);
    }

    // `p` is in the coordinate space the element's bounding box is expressed
    // in: the parent's space (the box already includes the element's own
    // Transform). An element without bounds never hits.
    bool HitTestElement(const VectorElement &e, const Point2Dd &p) {
        Rect2Dd b = e.GetBoundingBox();
        if (EmptyBox(b)) return false;
        return p.x >= b.x && p.x <= b.x + b.width && p.y >= b.y && p.y <= b.y + b.height;
    }

    // The document point is carried down the tree through the inverse of each
    // group's Transform, so children of a transformed group (a block insert,
    // a mirrored entity) are tested in the space their geometry is stored in.
    std::vector<const VectorElement *> HitTestDocument(const VectorDocument &doc, const Point2Dd &pt) {
        std::vector<const VectorElement *> hits;
        std::function<void(const VectorGroup &, const Point2Dd &)> test =
                [&](const VectorGroup &g, const Point2Dd &local) {
            for (auto it = g.Children.rbegin(); it != g.Children.rend(); ++it) {
                if (!*it || !(*it)->Style.Visible) continue;
                if (HitTestElement(**it, local)) hits.push_back(it->get());
                if (auto *gg = dynamic_cast<const VectorGroup *>(it->get())) {
                    Point2Dd inner = gg->Transform.has_value()
                                     ? gg->Transform->Inverse().Transform(local) : local;
                    test(*gg, inner);
                }
            }
        };
        for (auto it = doc.Layers.rbegin(); it != doc.Layers.rend(); ++it) {
            if (!(*it)->Visible) continue;
            Point2Dd local = (*it)->Transform.has_value()
                             ? (*it)->Transform->Inverse().Transform(pt) : pt;
            test(**it, local);
        }
        return hits;
    }

    Rect2Dd CalculateDocumentBounds(const VectorDocument &doc) { return doc.GetBoundingBox(); }

} // namespace UltraCanvas
