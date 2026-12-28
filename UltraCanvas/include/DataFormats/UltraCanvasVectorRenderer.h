// UltraCanvasVectorRenderer.h
// Vector Graphics Rendering for UltraCanvas
// Version: 2.6.0 - a picture is drawn from pixels made for its size on the device (DrawPicture):
//                  zoomed in, it was a copy the size of its box in the drawing's units, stretched
// Version: 2.5.0 - MinStrokeOpacity: in artwork with fills a stroke thinner than MinStrokePixels
//                  is drawn with the ink of its own width; line art keeps solid hairlines
// Version: 2.4.0 - a Picture transparency (a picture's brightness as the level) drawn as a mask
// Version: 2.3.0 - pattern fills and strokes (PatternData, a VectorPattern reference): the tile
//                 drawn at device resolution and repeated - bitmap fills among them
// Version: 2.2.0 - FillCurrentPath: the fill under the style's fill rule
// Version: 2.1.1
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework
//
// REFACTORED: Removed IVectorRenderer, IVectorVisitor, SoftwareVectorRenderer,
// HardwareVectorRenderer, CairoVectorRenderer, VectorRendererFactory.
// Single VectorRenderer class using IRenderContext.
#pragma once

#include "DataFormats/UltraCanvasVectorStorage.h"
#include "DataFormats/UltraCanvasVectorGeometry.h"
#include "UltraCanvasRenderContext.h"
#include <cstdint>
#include <stack>
#include <memory>
#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

namespace UltraCanvas {

    // Named imports rather than a using-directive: a directive at this
    // scope makes VectorStorage::BlendMode and ::FillRule ambiguous with
    // the IRenderContext enums of the same name in every later header.
    using VectorStorage::VectorDocument;
    using VectorStorage::VectorElement;
    using VectorStorage::VectorLayer;
    using VectorStorage::VectorGroup;
    using VectorStorage::VectorUse;
    using VectorStorage::VectorLine;
    using VectorStorage::VectorText;
    using VectorStorage::VectorImage;
    using VectorStorage::VectorStyle;
    using VectorStorage::FillData;
    using VectorStorage::StrokeData;
    using VectorStorage::GradientData;
    using VectorStorage::LinearGradientData;
    using VectorStorage::RadialGradientData;
    using VectorStorage::PathData;
    using VectorStorage::Matrix3x3;
    using VectorStorage::ShadowEffect;
    using VectorStorage::ContourEffect;
    using VectorStorage::BevelEffect;
    using VectorStorage::TransparencyData;
    using VectorStorage::ArrowheadData;
    using VectorStorage::VectorClipView;
    using VectorStorage::VectorBlend;
    using VectorStorage::VectorMould;
    using VectorStorage::PolygonSet;

// ===== RENDER OPTIONS =====

    // How much of the drawing the renderer paints, cheapest first, as the
    // view-quality setting of a drawing program:
    //   Outline - every shape's outline as a one-pixel line in OutlineColor,
    //             nothing filled, no clips, effects or transparency (the
    //             "wireframe" view, for finding and picking shapes)
    //   Simple  - fills and lines in their colours, edges not antialiased
    //   Normal  - everything, antialiased
    enum class VectorDisplayQuality { Outline = 0, Simple = 1, Normal = 2 };

    struct VectorRenderOptions {
        // false draws Normal quality without antialiasing (as Simple does).
        bool EnableAntialiasing = true;
        VectorDisplayQuality DisplayQuality = VectorDisplayQuality::Normal;
        Color OutlineColor = Color(0, 0, 0, 255);
        float CurveTolerance = 0.25f;
        Rect2Dd ViewportBounds;
        bool ClipToViewport = true;
        bool EnableCulling = true;
        bool RenderInvisibleElements = false;
        float PixelRatio = 1.0f;
        bool ShowBoundingBoxes = false;
        Color DebugColor = Color(255, 0, 255, 128);
        // No stroke is drawn thinner than this many device pixels, as in a
        // CAD viewer: a hairline (DXF lineweight 0, or a 0.25 pt pen on a
        // plan 10,000 units wide shown at 7 %) stays a visible line at any
        // zoom instead of fading to nothing. 0 draws widths exactly.
        float MinStrokePixels = 1.0f;
        // In artwork with fills, a stroke narrower than MinStrokePixels is
        // drawn that wide with the ink of its own width - a 0.15 px line as
        // one pixel at 15 % - so a 0.25 pt frame round an icon seen at half
        // size stays as light as the artist drew it, but never fainter than
        // this. Line art - a drawing of strokes alone, a CAD plan or a
        // cutting outline, where every line is the content - keeps its
        // hairlines solid, as does a stroke of width 0 (a declared
        // hairline), and an element drawn without a document. 1 draws every
        // thin stroke solid.
        float MinStrokeOpacity = 0.3f;
    };

// ===== RENDER STATISTICS =====

    struct VectorRenderStats {
        uint32_t ElementsRendered = 0;
        uint32_t ElementsCulled = 0;
        uint32_t PathCommandsProcessed = 0;
        double RenderTimeMs = 0.0;
        void Reset() { ElementsRendered=0; ElementsCulled=0; PathCommandsProcessed=0; RenderTimeMs=0; }
    };

// ===== VECTOR RENDERER =====

    class VectorRenderer {
        friend bool BuildVectorElementOutline(IRenderContext* ctx, const VectorElement& element);
    public:
        VectorRenderer();
        ~VectorRenderer();

        void RenderDocument(IRenderContext* ctx, const VectorDocument& document);
        void RenderElement(IRenderContext* ctx, const VectorElement& element);
        void RenderLayer(IRenderContext* ctx, const VectorLayer& layer);
        // The document definitions (clip paths, gradients and symbols
        // referenced by id) are looked up in. RenderDocument sets it for its
        // own call; a caller that draws layers itself (the editing canvas)
        // sets it around them, or clips and references resolve to nothing.
        void SetDocument(const VectorDocument* document) { currentDocument = document; inkDocument = nullptr; }

        void SetOptions(const VectorRenderOptions& opts) { options = opts; }
        const VectorRenderOptions& GetOptions() const { return options; }
        const VectorRenderStats& GetStats() const { return stats; }
        // Drops the per-object rasters that shadows, feathers and bevels
        // keep between frames and the contour rings (an element's entry is
        // also replaced when its geometry, the effect or the zoom changes).
        void ClearCaches();
        size_t EffectCacheSize() const { return effectCache.size() + bevelCache.size() + contourCache.size(); }

    private:
        float HairlineWidth() const;
        // The user-space width of `pixels` device pixels under the current
        // transform.
        float DeviceWidth(float pixels) const;
        bool OutlineMode() const {
            return options.DisplayQuality == VectorDisplayQuality::Outline && !silhouetteMode;
        }
        // The antialiasing the display quality asks for, on the context.
        void ApplyQualityAntialias();
        // Strokes the current path as a one-pixel outline and clears it.
        void StrokeOutline();
        IRenderContext* ctx = nullptr;
        VectorRenderOptions options;
        VectorRenderStats stats;
        std::stack<float> opacityStack;
        // The transforms of the groups being rendered, composed: maps the
        // current element's parent space to document space, which is the
        // space ViewportBounds is in. Culling tests bounds through it.
        Matrix3x3 cullMatrix = Matrix3x3::Identity();
        float currentOpacity = 1.0f;
        const VectorDocument* currentDocument = nullptr;
        // Whether currentDocument is line art (MinStrokeOpacity), worked out
        // at its first thin stroke; inkDocument is the document it was
        // worked out for.
        const VectorDocument* inkDocument = nullptr;
        bool inkDocumentIsLineArt = true;
        bool IsLineArt();

        // Puts the element's outline on the context (rect, rounded rect,
        // circle, ellipse, line, polyline, polygon, path); false for kinds
        // without one. Shared by drawing, clipping and - later - hit testing.
        bool BuildElementPath(const VectorElement& element);
        void RenderShape(const VectorElement& element);
        void FillAndStroke(const VectorStyle& style);
        void FillCurrentPath(const VectorStyle& style);
        void RenderLine(const VectorLine& line);
        void RenderText(const VectorText& text);
        void RenderImage(const VectorImage& image);
        void RenderGroup(const VectorGroup& group);
        void RenderUse(const VectorUse& use);
        // ----- phase 5 containers -----
        // The keyhole shapes' union clips the rest of the children.
        void RenderClipView(const VectorClipView& clip);
        // Each child, then the interpolated steps to the next one.
        void RenderBlend(const VectorBlend& blend);
        void RenderBlendSteps(const VectorElement& a, const VectorElement& b, const VectorBlend& blend);
        // Every child's outline warped through the mould's shape.
        void RenderMould(const VectorMould& mould);
        void RenderMoulded(const VectorElement& element, const VectorMould& mould, const Matrix3x3& toMould);

        void ApplyStyle(const VectorStyle& style);
        void ApplyClip(const std::string& clipId);
        // `bounds` is the outline's extents in the element's own space - what
        // an objectBoundingBox gradient resolves against; `opacity` is the
        // fill-opacity / stroke-opacity folded into the paint's alpha.
        void ApplyFill(const FillData& fill, const Rect2Dd& bounds, float opacity);
        void ApplyStroke(const StrokeData& stroke, const Rect2Dd& bounds, float opacity);
        void ApplyTransform(const Matrix3x3& transform);

        void SetupGradient(const GradientData& gradient, const Rect2Dd& bounds, float opacity, bool forStroke);
        std::shared_ptr<IPaintPattern> MakeLinearGradient(const LinearGradientData& grad, const Rect2Dd& bounds, float opacity);
        std::shared_ptr<IPaintPattern> MakeRadialGradient(const RadialGradientData& grad, const Rect2Dd& bounds, float opacity);

        // A pattern's paint: one tile of its content drawn offscreen at the
        // device resolution it is painted at (at most 4096 pixels a side)
        // and repeated; nullptr when the pattern has no tile to draw.
        std::shared_ptr<IPaintPattern> MakePatternPaint(const VectorStorage::PatternData& pattern, const Rect2Dd& bounds, float opacity);
        // The tile MakePatternPaint repeats, drawn offscreen: `tile` receives
        // where it lies before the pattern's Transform, `T` that Transform.
        std::shared_ptr<UCPixmap> PatternTilePixmap(const VectorStorage::PatternData& pattern, const Rect2Dd& bounds,
                                                    float opacity, Rect2Dd& tile, VectorStorage::Matrix3x3& T);
        // A Picture transparency's mask: the picture's brightness turned into
        // the level between the first and last stop, as alpha, repeated.
        std::shared_ptr<IPaintPattern> PictureTransparencyMask(const VectorStorage::TransparencyData& t, const Rect2Dd& bounds);
        struct MaskTile {
            std::shared_ptr<UCPixmap> picture;   // held, so its address is not reused while cached
            std::shared_ptr<UCPixmap> mask;
            float dark = 0, light = 0;
        };
        std::unordered_map<const UCPixmap*, MaskTile> maskCache;
        struct PatternTile {
            std::shared_ptr<VectorStorage::VectorGroup> content;   // held, so its address is not reused while cached
            std::shared_ptr<UCPixmap> pixmap;
            size_t key = 0;
        };
        std::unordered_map<const VectorStorage::VectorGroup*, PatternTile> patternCache;

        void BuildPath(const PathData& pathData);

        // ----- effects -----
        // A raster of the element's silhouette (fill, stroke, text, image
        // extents; groups recursively), blurred by the requested penumbra,
        // as premultiplied black with the coverage in alpha. `rect` is
        // where the raster sits in the element's own space.
        struct EffectRaster {
            std::shared_ptr<UCPixmap> alpha;
            Rect2Dd rect;
            size_t key = 0;
        };
        std::unordered_map<const VectorElement*, EffectRaster> effectCache;
        // Inline (data: URI) images, decoded once. Keyed by the source
        // string's buffer and length: the element's own copy of the bytes,
        // which moves only when the source changes. Emptied by ClearCaches.
        struct InlineImageKey {
            const char* data; size_t size;
            bool operator==(const InlineImageKey& o) const { return data == o.data && size == o.size; }
        };
        struct InlineImageKeyHash {
            size_t operator()(const InlineImageKey& k) const {
                return std::hash<const void*>()(k.data) ^ (k.size * 0x9e3779b97f4a7c15ULL);
            }
        };
        // A picture's pixels as it was last drawn (DrawPicture): made for
        // the size the picture had on the device, not for the size of its
        // box in the drawing's units, and kept so that a frame drawing it
        // again at that size decodes nothing.
        struct PictureLevel {
            std::shared_ptr<UCPixmap> pixmap;
            int width = 0, height = 0;   // the pixels asked for
            uint64_t lastDrawn = 0;      // pictureTick when it was last drawn
        };
        struct InlineImage {
            std::shared_ptr<UCImage> image;   // null: the source did not decode
            PictureLevel level;
        };
        std::unordered_map<InlineImageKey, InlineImage, InlineImageKeyHash> inlineImageCache;
        // The same for a picture the drawing names by its file path.
        std::unordered_map<std::string, PictureLevel> fileImageLevels;
        uint64_t pictureTick = 0;
        // Draws `picture` stretched over `box` from the smallest halving of
        // its own pixels that still has one for every device pixel of the box.
        void DrawPicture(UCImage& picture, PictureLevel& level, const Rect2Dd& box);
        // Lets go of the pixels of the pictures drawn longest ago once those
        // held pass a budget; `keep` is the one being drawn.
        void TrimPictureLevels(const PictureLevel* keep);
        bool silhouetteMode = false;   // painting black into an offscreen raster
        void DrawElementBody(const VectorElement& element);
        void RenderWithEffects(const VectorElement& element);
        void RenderShadow(const VectorElement& element, const ShadowEffect& shadow);
        const EffectRaster* SilhouetteOf(const VectorElement& element, float blur);
        std::shared_ptr<IPaintPattern> TransparencyMask(const TransparencyData& t);
        // Draws the element's silhouette black into `off`, whose transform
        // is already set up (the shared part of the effect rasters).
        void PaintSilhouette(IRenderContext* off, const VectorElement& element);
        // The contour's rings, nearest the object first, in the element's
        // own space (cached with the geometry, width and step count).
        struct ContourRings {
            std::vector<PolygonSet> rings;
            size_t key = 0;
        };
        std::unordered_map<const VectorElement*, ContourRings> contourCache;
        const ContourRings* ContourRingsOf(const VectorElement& element, const ContourEffect& contour);
        // `behind` draws the rings that go under the object (an outward
        // contour); otherwise the ones over it (inward).
        void RenderContour(const VectorElement& element, const ContourEffect& contour, bool behind);
        // The bevel's highlight and shadow masks: the rim's height comes
        // from a distance transform of the silhouette shaped by the kind's
        // profile, lit from the effect's angle.
        struct BevelRaster {
            std::shared_ptr<UCPixmap> light, dark;
            Rect2Dd rect;
            size_t key = 0;
        };
        std::unordered_map<const VectorElement*, BevelRaster> bevelCache;
        const BevelRaster* BevelRasterOf(const VectorElement& element, const BevelEffect& bevel);
        void RenderBevel(const VectorElement& element, const BevelEffect& bevel);

        // ----- line gallery -----
        void RenderLineGallery(const VectorElement& element, const StrokeData& stroke, const Rect2Dd& bounds, float opacity);
        void SetGalleryPaint(const StrokeData& stroke, const Rect2Dd& bounds, float opacity);
        void DrawArrowhead(const ArrowheadData& arrow, const Point2Dd& tip, const Point2Dd& dir, const StrokeData& stroke);
        void FillVariableWidth(const std::vector<Point2Dd>& pts, bool closed, const StrokeData& stroke);
        void StampBrush(const std::vector<Point2Dd>& pts, const StrokeData& stroke);

        bool IsVisible(const VectorElement& element) const;
        bool IsInViewport(const Rect2Dd& bounds) const;
        void RenderDebugBounds(const Rect2Dd& bounds);
    };

// Utility functions
    // Puts the element's outline on the context in the element's own space
    // (rect, rounded rect, circle, ellipse, line, polyline, polygon, path);
    // false for kinds without one. What the renderer fills, the hit tester
    // asks IsPointInFill / IsPointInStroke about, and a clip is built from.
    bool BuildVectorElementOutline(IRenderContext* ctx, const VectorElement& element);
    bool HitTestElement(const VectorElement& element, const Point2Dd& point);
    std::vector<const VectorElement*> HitTestDocument(const VectorDocument& document, const Point2Dd& point);
    Rect2Dd CalculateDocumentBounds(const VectorDocument& document);

} // namespace UltraCanvas