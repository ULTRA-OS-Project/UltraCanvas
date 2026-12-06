// Plugins/Vector/XAR/UltraCanvasXARPlugin.cpp
// Xara XAR vector graphics format plugin implementation for UltraCanvas
// Version: 2.7.2 - the binary readers (ReadByte ... ReadRelativeCoord, the strings) check
//                  every read against the stream or the record it is taken from (Readable):
//                  a handler that misjudges a record's length reads zeros, not past the
//                  buffer; coordinates are kept within 2^30 millipoints (WithinCoordRange)
// Version: 2.7.1 - a compressed section inflates to at most the in-memory limit
//                  (UltraCanvasFileLoader::GetMaxDecompressedSize) instead of without a ceiling;
//                  a relative coordinate's delta wraps in 32 bits, and a page's size is
//                  clamped, instead of overflowing an int; a truncated compressed section
//                  fails instead of looping for ever (all found by XARReaderFuzzer)
// Version: 2.7.0 - a text's tab ruler (TAG_TEXT_RULER), its story-level left indent and the
//                  tabs before each span (TAG_TEXT_TAB) read; a list line drawn on its tab
//                  stops (XARLayoutTabbedLine, shared with the converter) instead of the fixed
//                  0.375 em / 1.5 em indents, which stay for a list line without tabs; ordinary
//                  text with tabs set on its tab stops too
// Version: 2.6.0 - rounded QuickShapes, Designer's 3D extrude (XARExtrudeNode), absolute
//                  paths without 4-byte padding, unknown atomic records as Skipped nodes, a
//                  mould without its stored result drawn from its sources (ResolveMould),
//                  Xara's default arrowheads drawn (DrawXaraArrowheads), a complex text
//                  story's matrix read first (it has no position before it), diamond fills
//                  drawn with square contours (DiamondPixmap), not as radial ones
// Version: 2.3.1 - the element draws at its own origin: it placed the page by its
//                  position in the parent a second time, so a drawing anywhere but
//                  the parent's top-left corner sat that far down and right, cut off
// Version: 2.3.0
// Last Modified: 2026-12-06
// Author: UltraCanvas Framework

#include "UltraCanvasXARPlugin.h"
#include "UltraCanvasFileError.h"
#include "UltraCanvasFileLoader.h"   // GetMaxDecompressedSize: the inflate ceiling
#include "UltraCanvasClipboardDib.h"   // EncodePng: XARBitmapToPng
#include <fstream>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <functional>
#include <limits>
#include <iostream>
#include <zlib.h>
#include <map>
#include <string>
#include "UltraCanvasPathUtf8.h"
#include "DataFormats/UltraCanvasVectorStorage.h"   // VectorMould: the mould warp

namespace UltraCanvas {

    static constexpr float PI = 3.14159265358979323846f;

    static inline float MPtoPx(int32_t mp, float scale = 1.0f) {
        return static_cast<float>(mp) * XARConstants::MILLIPOINTS_TO_PIXELS * scale;
    }

    // While set, path nodes render as a flat silhouette in this paint instead
    // of their own fill/stroke — the shadow pass of a shadow controller.
    // Rendering is single-threaded per document, so a file-scope slot is safe.
    struct SilhouettePaint {
        Color color;
        int32_t penumbraMP = 0;     // soft-edge width, millipoints
    };
    static const SilhouettePaint* g_silhouettePaint = nullptr;

    // Xara's fill profile: two sliders in [-1, 1] that reshape how fast the
    // ramp runs, both 0 for the plain linear ramp every fill gets by default.
    // They are Perlin's bias and gain expressed on a symmetric scale, so
    // rebase to (0, 1) and apply the classic pair - bias pulls the whole ramp
    // towards one end, gain steepens or flattens it around the middle.
    static double ApplyFillProfile(double t, double bias, double gain) {
        t = std::max(0.0, std::min(1.0, t));
        const double b = std::max(0.001, std::min(0.999, (bias + 1.0) * 0.5));
        const double g = std::max(0.001, std::min(0.999, (gain + 1.0) * 0.5));
        auto perlinBias = [](double x, double p) {
            if (x <= 0.0) return 0.0;
            return std::pow(x, std::log(p) / std::log(0.5));
        };
        double v = perlinBias(t, b);
        v = (v < 0.5) ? perlinBias(2.0 * v, 1.0 - g) * 0.5
                      : 1.0 - perlinBias(2.0 - 2.0 * v, 1.0 - g) * 0.5;
        return std::max(0.0, std::min(1.0, v));
    }

    static bool HasFillProfile(const XARFillAttribute& f) {
        return std::fabs(f.profileBias) > 1e-6 || std::fabs(f.profileGain) > 1e-6;
    }

    // Colour of a stop list at ramp position t (stops sorted, 0..1).
    static Color SampleGradientStops(const std::vector<GradientStop>& stops, double t) {
        if (stops.empty()) return Color(0, 0, 0, 255);
        if (t <= stops.front().position) return stops.front().color;
        if (t >= stops.back().position) return stops.back().color;
        for (size_t i = 1; i < stops.size(); ++i) {
            if (t > stops[i].position) continue;
            const double span = stops[i].position - stops[i - 1].position;
            const double k = (span > 1e-9) ? (t - stops[i - 1].position) / span : 0.0;
            const Color& a = stops[i - 1].color;
            const Color& b = stops[i].color;
            return Color(
                static_cast<uint8_t>(a.r + (b.r - a.r) * k),
                static_cast<uint8_t>(a.g + (b.g - a.g) * k),
                static_cast<uint8_t>(a.b + (b.b - a.b) * k),
                static_cast<uint8_t>(a.a + (b.a - a.a) * k));
        }
        return stops.back().color;
    }

    static std::vector<GradientStop> BuildGradientStops(const XARFillAttribute& f) {
        std::vector<GradientStop> stops;
        if (!f.stops.empty()) {
            stops.reserve(f.stops.size());
            for (const auto& s : f.stops) {
                stops.push_back(GradientStop(static_cast<float>(s.position), s.color));
            }
        } else {
            stops.push_back(GradientStop(0.0f, f.startColor));
            stops.push_back(GradientStop(1.0f, f.endColor));
        }
        if (HasFillProfile(f)) {
            // The backends only interpolate linearly between stops, so bake a
            // non-linear profile into a resampled ramp. Untouched when the
            // profile is neutral, which is what every fill in the bundled
            // samples carries.
            constexpr int kProfileSamples = 64;
            std::vector<GradientStop> profiled;
            profiled.reserve(kProfileSamples + 1);
            for (int i = 0; i <= kProfileSamples; ++i) {
                const double t = static_cast<double>(i) / kProfileSamples;
                profiled.push_back(GradientStop(
                    static_cast<float>(t),
                    SampleGradientStops(stops, ApplyFillProfile(t, f.profileBias, f.profileGain))));
            }
            stops.swap(profiled);
        }
        if (f.effect == XARFillEffect::Rainbow || f.effect == XARFillEffect::AltRainbow) {
            // Best-effort: keep endpoints, insert intermediate hues for visual cue
            if (stops.size() == 2) {
                Color mid;
                mid.r = static_cast<uint8_t>((stops[0].color.g + stops[1].color.b) / 2);
                mid.g = static_cast<uint8_t>((stops[0].color.b + stops[1].color.r) / 2);
                mid.b = static_cast<uint8_t>((stops[0].color.r + stops[1].color.g) / 2);
                mid.a = 255;
                stops.insert(stops.begin() + 1, GradientStop(0.5f, mid));
            }
        }
        return stops;
    }

    // A diamond fill's picture (VectorStorage::DiamondGradientPixels) as a
    // pixmap, kept per ramp: a drawing repaints its fills every frame.
    static std::shared_ptr<UCPixmap> DiamondPixmap(const std::vector<GradientStop>& stops) {
        constexpr int kSize = 256;
        // The ramp's bytes as the key: each stop's position and colour.
        std::string key;
        for (const auto& st : stops) {
            char bytes[sizeof(double)];
            std::memcpy(bytes, &st.position, sizeof(double));
            key.append(bytes, sizeof(double));
            key += static_cast<char>(st.color.r);
            key += static_cast<char>(st.color.g);
            key += static_cast<char>(st.color.b);
            key += static_cast<char>(st.color.a);
        }
        static std::map<std::string, std::shared_ptr<UCPixmap>> cache;
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
        const std::vector<uint8_t> rgba = VectorStorage::DiamondGradientPixels(stops, kSize);
        auto pm = std::make_shared<UCPixmap>();
        if (!pm->Init(kSize, kSize)) return nullptr;
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                const uint8_t* p = &rgba[(static_cast<size_t>(y) * kSize + x) * 4];
                const uint32_t a = p[3];
                const uint32_t r = p[0] * a / 255, g = p[1] * a / 255, b = p[2] * a / 255;   // premultiplied
                pm->SetPixel(x, y, (a << 24) | (r << 16) | (g << 8) | b);
            }
        pm->MarkDirty();
        if (cache.size() > 32) cache.clear();
        cache[key] = pm;
        return pm;
    }

// ===== XAR NODE BOUNDS =====

    Rect2Dd XARNode::CalculateBounds() const {
        if (boundsCached && bounds.width > 0 && bounds.height > 0) return bounds;
        if (children.empty()) return bounds;
        Rect2Dd total = bounds;
        for (const auto& child : children) {
            Rect2Dd cb = child->CalculateBounds();
            if (cb.width <= 0 || cb.height <= 0) continue;
            if (total.width == 0 && total.height == 0) {
                total = cb;
            } else {
                float minX = std::min(total.x, cb.x);
                float minY = std::min(total.y, cb.y);
                float maxX = std::max(total.x + total.width, cb.x + cb.width);
                float maxY = std::max(total.y + total.height, cb.y + cb.height);
                total = Rect2Dd(minX, minY, maxX - minX, maxY - minY);
            }
        }
        return total;
    }

// ===== APPLY ATTRIBUTES TO PATH RENDERING =====

    static void ApplyFillToContext(IRenderContext* ctx, const XARFillAttribute& f, float scale,
                                   float alpha = 1.0f) {
        if (alpha < 0.999f) {
            // Fold flat transparency into the paint itself: the context's
            // Fill*() calls re-apply the stored fill source, so a bare
            // SetAlpha() on the cairo source would be overwritten.
            XARFillAttribute faded = f;
            auto fade = [alpha](Color& c) {
                c.a = static_cast<uint8_t>(c.a * alpha);
            };
            fade(faded.startColor);
            fade(faded.endColor);
            for (auto& st : faded.stops) fade(st.color);
            ApplyFillToContext(ctx, faded, scale, 1.0f);
            return;
        }
        switch (f.type) {
            case XARFillType::NoneFill:
                ctx->SetFillPaint(Color(0, 0, 0, 0));
                break;
            case XARFillType::Flat:
                ctx->SetFillPaint(f.startColor);
                break;
            case XARFillType::LinearGradient: {
                Point2Dd s = MillipointsToPixels(f.startPoint, scale);
                Point2Dd e = MillipointsToPixels(f.endPoint, scale);
                auto stops = BuildGradientStops(f);
                auto pat = ctx->CreateLinearGradientPattern(s.x, s.y, e.x, e.y, stops);
                if (pat) ctx->SetFillPaint(pat); else ctx->SetFillPaint(f.startColor);
                break;
            }
            case XARFillType::CircularGradient: {
                Point2Dd c = MillipointsToPixels(f.startPoint, scale);
                Point2Dd ed = MillipointsToPixels(f.endPoint, scale);
                float r = std::sqrt((ed.x - c.x) * (ed.x - c.x) + (ed.y - c.y) * (ed.y - c.y));
                auto stops = BuildGradientStops(f);
                auto pat = ctx->CreateRadialGradientPattern(c.x, c.y, 0, c.x, c.y, r, stops);
                if (pat) ctx->SetFillPaint(pat); else ctx->SetFillPaint(f.startColor);
                break;
            }
            case XARFillType::EllipticalGradient: {
                // An elliptical fill carries both axes: endPoint is the end of
                // the major axis and endPoint2 the end of the minor one, and
                // the two are independent in length and direction. Collapsing
                // them to a circle of the major axis's length - which this did
                // until now - rounds off every squashed or sheared highlight.
                Point2Dd c  = MillipointsToPixels(f.startPoint, scale);
                Point2Dd ma = MillipointsToPixels(f.endPoint, scale);
                Point2Dd mi = MillipointsToPixels(f.endPoint2, scale);
                auto stops = BuildGradientStops(f);
                auto pat = ctx->CreateEllipticalGradientPattern(
                        c.x, c.y, ma.x - c.x, ma.y - c.y, mi.x - c.x, mi.y - c.y, stops);
                if (pat) ctx->SetFillPaint(pat); else ctx->SetFillPaint(f.startColor);
                break;
            }
            case XARFillType::ConicalGradient: {
                // No native conic; fall back to linear between centre and edge
                Point2Dd s = MillipointsToPixels(f.startPoint, scale);
                Point2Dd e = MillipointsToPixels(f.endPoint, scale);
                auto stops = BuildGradientStops(f);
                auto pat = ctx->CreateLinearGradientPattern(s.x, s.y, e.x, e.y, stops);
                if (pat) ctx->SetFillPaint(pat); else ctx->SetFillPaint(f.startColor);
                break;
            }
            case XARFillType::Diamond: {
                // Contours that are parallelograms like the fill's own
                // (centre +- axis 1 +- axis 2): the vector model's diamond
                // picture on that parallelogram, its edge colour carried on
                // outward, as Xara draws it.
                const Point2Dd c = MillipointsToPixels(f.startPoint, scale);
                const Point2Dd e1 = MillipointsToPixels(f.endPoint, scale);
                const Point2Dd e2 = MillipointsToPixels(f.endPoint2, scale);
                const Point2Dd a(e1.x - c.x, e1.y - c.y), b(e2.x - c.x, e2.y - c.y);
                const Point2Dd tl(c.x - a.x - b.x, c.y - a.y - b.y);
                const Point2Dd tr(c.x + a.x - b.x, c.y + a.y - b.y);
                const Point2Dd bl(c.x - a.x + b.x, c.y - a.y + b.y);
                auto stops = BuildGradientStops(f);
                std::shared_ptr<IPaintPattern> pat;
                if (std::fabs(a.x * b.y - a.y * b.x) > 1e-9) {
                    if (auto pm = DiamondPixmap(stops)) {
                        pat = ctx->CreatePixmapPattern(*pm, Rect2Dd(0, 0, 1, 1), PatternExtend::Pad);
                        if (pat) pat->SetMatrix(tr.x - tl.x, tr.y - tl.y, bl.x - tl.x, bl.y - tl.y, tl.x, tl.y);
                    }
                }
                if (pat) ctx->SetFillPaint(pat); else ctx->SetFillPaint(f.endColor);
                break;
            }
            case XARFillType::ThreeColour:
            case XARFillType::FourColour: {
                Point2Dd s = MillipointsToPixels(f.startPoint, scale);
                Point2Dd e = MillipointsToPixels(f.endPoint, scale);
                std::vector<GradientStop> stops;
                stops.push_back(GradientStop(0.0f, f.startColor));
                stops.push_back(GradientStop(1.0f, f.endColor));
                auto pat = ctx->CreateLinearGradientPattern(s.x, s.y, e.x, e.y, stops);
                if (pat) ctx->SetFillPaint(pat); else ctx->SetFillPaint(f.startColor);
                break;
            }
            case XARFillType::Bitmap:
            case XARFillType::ContoneBitmap:
                // Bitmap fills not natively expressible without offscreen pattern
                // support; fall back to start colour.
                ctx->SetFillPaint(f.startColor);
                break;
            case XARFillType::Fractal:
            case XARFillType::Noise: {
                // Fall back to averaged colour
                Color avg(
                    static_cast<uint8_t>((f.startColor.r + f.endColor.r) / 2),
                    static_cast<uint8_t>((f.startColor.g + f.endColor.g) / 2),
                    static_cast<uint8_t>((f.startColor.b + f.endColor.b) / 2),
                    255);
                ctx->SetFillPaint(avg);
                break;
            }
        }
    }

    // Every fill attribute record fully describes its own fill, but two of its
    // parts are optional on the wire: the multistage stop list and the
    // bias/gain profile. currentContext.fill persists across records, so those
    // have to be reset per record - otherwise a plain two-colour fill that
    // follows a multistage one inherits its stop list and paints the wrong
    // ramp entirely.
    static void BeginFillRecord(XARFillAttribute& fill, XARFillType type) {
        fill.stops.clear();
        fill.profileBias = 0.0;
        fill.profileGain = 0.0;
        fill.type = type;
    }

    // Xara stores the winding rule as an attribute on the object; without it
    // every self-intersecting path and every subpath-punched hole fills by the
    // non-zero rule, which silently fills holes that should be open.
    static void ApplyWindingRuleToContext(IRenderContext* ctx, XARWindingRule rule) {
        ctx->SetFillRule(rule == XARWindingRule::EvenOdd ? FillRule::EvenOdd
                                                         : FillRule::NonZero);
    }

    static void ApplyLineToContext(IRenderContext* ctx, const XARLineAttribute& l, float scale) {
        Color c = l.color;
        if (l.lineTransparency > 0) {
            c.a = static_cast<uint8_t>(c.a * (255 - l.lineTransparency) / 255);
        }
        ctx->SetStrokePaint(c);
        ctx->SetStrokeWidth(l.GetWidthInPixels() * scale);
        ctx->SetLineCap(l.cap);
        ctx->SetLineJoin(l.join);
        ctx->SetMiterLimit(l.mitreLimit);
        if (!l.dashPattern.empty()) {
            UCDashPattern pat(l.dashPattern, 0.0);
            ctx->SetLineDash(pat);
        }
    }

// ===== ARROWHEADS =====

    // Xara's default arrowheads (TAG_ARROWHEAD at the path's start,
    // TAG_ARROWTAIL at its end: -2 straight .. -9 hollow diamond), drawn in
    // the line's colour from the vector model's own stock shapes
    // (VectorStorage::ArrowheadOutline), the ones the converter's model
    // draws: size s is s / 3 of the shape Xara defines for a 36000 mp line,
    // scaled by the line width. A reference to a TAG_DEFINEARROW (positive)
    // draws the straight arrow, as the converter reads it.
    static VectorStorage::ArrowheadKind XaraArrowKind(int32_t ref) {
        using K = VectorStorage::ArrowheadKind;
        switch (ref) {
            case -2: return K::StraightArrow;
            case -3: return K::AngledArrow;
            case -4: return K::RoundedArrow;
            case -5: return K::Spot;
            case -6: return K::SolidDiamond;
            case -7: return K::Feather;
            case -8: return K::Feather2;
            case -9: return K::HollowDiamond;
            case -1: case 0: return K::NoArrowhead;
            default: return ref > 0 ? K::StraightArrow : K::NoArrowhead;
        }
    }

    static void DrawXaraArrowheads(IRenderContext* ctx, const std::vector<XARPathCommand>& commands,
                                   const XARLineAttribute& l, float scale) {
        const VectorStorage::ArrowheadKind startKind = XaraArrowKind(l.startArrowRef);
        const VectorStorage::ArrowheadKind endKind = XaraArrowKind(l.endArrowRef);
        if (startKind == VectorStorage::ArrowheadKind::NoArrowhead &&
            endKind == VectorStorage::ArrowheadKind::NoArrowhead) return;
        // The path in pixels, for its end points and directions.
        VectorStorage::PathData pd;
        for (const auto& cmd : commands) {
            VectorStorage::PathCommand pc;
            switch (cmd.verb) {
                case XARPathVerb::MoveTo: pc.Type = VectorStorage::PathCommandType::MoveTo; break;
                case XARPathVerb::LineTo: pc.Type = VectorStorage::PathCommandType::LineTo; break;
                case XARPathVerb::BezierTo: pc.Type = VectorStorage::PathCommandType::CurveTo; break;
                case XARPathVerb::ClosePath: pc.Type = VectorStorage::PathCommandType::ClosePath; break;
            }
            if (cmd.verb != XARPathVerb::ClosePath)
                for (const auto& p : cmd.points) {
                    const Point2Dd px = MillipointsToPixels(p, scale);
                    pc.Parameters.push_back(static_cast<float>(px.x));
                    pc.Parameters.push_back(static_cast<float>(px.y));
                }
            pd.commands.push_back(std::move(pc));
        }
        Point2Dd start, startDir, end, endDir;
        if (!VectorStorage::PathEndpoints(pd, start, startDir, end, endDir)) return;
        // A line of width 0 is Xara's hairline, which the converter reads as 0.25 pt.
        const int32_t widthMp = l.width > 0 ? l.width : 250;
        const float width = static_cast<float>(widthMp) * XARConstants::MILLIPOINTS_TO_PIXELS * scale;
        Color c = l.color;
        if (l.lineTransparency > 0) c.a = static_cast<uint8_t>(c.a * (255 - l.lineTransparency) / 255);
        ctx->SetFillPaint(c);
        ctx->SetFillRule(FillRule::NonZero);   // the hollow diamond's hole is wound the other way
        auto draw = [&](VectorStorage::ArrowheadKind kind, float sizeScale, const Point2Dd& tip, const Point2Dd& dir) {
            if (kind == VectorStorage::ArrowheadKind::NoArrowhead) return;
            VectorStorage::ArrowheadData arrow;
            arrow.Kind = kind;
            arrow.Scale = sizeScale / 3.0f;   // the model's Scale 1 is Xara's size 3
            bool stroked = false;
            const VectorStorage::PathData outline = VectorStorage::ArrowheadOutline(arrow, tip, dir, width, stroked);
            if (outline.commands.empty()) return;
            ctx->ClearPath();
            for (const auto& oc : outline.commands) {
                const auto& q = oc.Parameters;
                switch (oc.Type) {
                    case VectorStorage::PathCommandType::MoveTo: if (q.size() >= 2) ctx->MoveTo(q[0], q[1]); break;
                    case VectorStorage::PathCommandType::LineTo: if (q.size() >= 2) ctx->LineTo(q[0], q[1]); break;
                    case VectorStorage::PathCommandType::CurveTo:
                        if (q.size() >= 6) ctx->BezierCurveTo(q[0], q[1], q[2], q[3], q[4], q[5]);
                        break;
                    case VectorStorage::PathCommandType::ClosePath: ctx->ClosePath(); break;
                    default: break;
                }
            }
            ctx->FillPathPreserve();
            ctx->ClearPath();
        };
        draw(startKind, l.startArrowWidthScale, start, startDir);
        draw(endKind, l.endArrowWidthScale, end, endDir);
    }

// ===== PATH NODE =====

    // Decode (and for contone fills tint) a bitmap fill's image, caching the
    // result on the definition. Contone maps the bitmap's luminance between
    // the fill's start and end colours, keeping the bitmap's alpha; pixmap
    // pixels are premultiplied ARGB, so the tint un-premultiplies first.
    static UCPixmap* BitmapFillPixmap(const XARFillAttribute& fill) {
        XARBitmapDefinition* def = fill.bitmapDef;
        if (!def || def->data.empty()) return nullptr;

        if (fill.type != XARFillType::ContoneBitmap) {
            // Plain bitmap fill: xar-embedded bitmaps store transparency in
            // the alpha channel (255 = fully transparent), so decode with
            // the channel inverted; images without an alpha band decode
            // normally.
            if (!def->plainPixmap) {
                auto image = UCImage::GetFromMemory(def->data.data(), def->data.size());
                if (!image || !image->IsValid()) return nullptr;
                def->plainPixmap = image->CreatePixmapAlphaInverted();
                if (!def->plainPixmap) def->plainPixmap = image->GetPixmap();
            }
            return (def->plainPixmap && def->plainPixmap->IsValid())
                    ? def->plainPixmap.get() : nullptr;
        }

        if (!def->fillPixmap) {
            auto image = UCImage::GetFromMemory(def->data.data(), def->data.size());
            if (!image || !image->IsValid()) return nullptr;
            // Contone sources use the same inverted alpha semantics as plain
            // bitmap fills (255 = fully transparent).
            def->fillPixmap = image->CreatePixmapAlphaInverted();
            if (!def->fillPixmap) def->fillPixmap = image->GetPixmap();
        }
        if (!def->fillPixmap || !def->fillPixmap->IsValid()) return nullptr;

        auto sameColor = [](const Color& a, const Color& b) {
            return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
        };
        if (def->tintedPixmap && sameColor(def->tintStart, fill.startColor) &&
            sameColor(def->tintEnd, fill.endColor)) {
            return def->tintedPixmap.get();
        }

        int w = def->fillPixmap->GetWidth();
        int h = def->fillPixmap->GetHeight();
        auto tinted = std::make_shared<UCPixmap>();
        if (!tinted->Init(w, h)) return def->fillPixmap.get();
        // Empirically verified against Xara's own renderings (a cogwheel
        // drawing compared with the file's embedded preview, and a flattened
        // soft-shadow contone against its author's PDF export):
        // luminance 0 maps to the fill's START colour, luminance 255 to the
        // END colour, and the bitmap's own (inverted) alpha is preserved so
        // the page shows through transparent regions.
        const Color& start = fill.startColor;
        const Color& end = fill.endColor;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                uint32_t p = def->fillPixmap->GetPixel(x, y);
                uint32_t a = p >> 24;
                if (a == 0) { tinted->SetPixel(x, y, 0); continue; }
                uint32_t r = ((p >> 16) & 0xFF) * 255 / a;
                uint32_t g = ((p >> 8) & 0xFF) * 255 / a;
                uint32_t b = (p & 0xFF) * 255 / a;
                uint32_t lum = (r * 54 + g * 183 + b * 19) >> 8;
                if (lum > 255) lum = 255;
                r = start.r + (end.r - start.r) * static_cast<int>(lum) / 255;
                g = start.g + (end.g - start.g) * static_cast<int>(lum) / 255;
                b = start.b + (end.b - start.b) * static_cast<int>(lum) / 255;
                // Re-premultiply against the preserved alpha
                r = r * a / 255; g = g * a / 255; b = b * a / 255;
                tinted->SetPixel(x, y, (a << 24) | (r << 16) | (g << 8) | b);
            }
        }
        tinted->MarkDirty();
        def->tintedPixmap = std::move(tinted);
        def->tintStart = fill.startColor;
        def->tintEnd = fill.endColor;
        return def->tintedPixmap.get();
    }

    bool XARBitmapToPng(const XARFillAttribute& fill, std::vector<uint8_t>& png) {
        UCPixmap* pm = BitmapFillPixmap(fill);
        if (!pm || !pm->IsValid()) return false;
        pm->Flush();
        ClipboardDib::RgbaImage image;
        image.width = pm->GetWidth();
        image.height = pm->GetHeight();
        if (image.width <= 0 || image.height <= 0) return false;
        image.pixels.resize(static_cast<size_t>(image.width) * image.height * 4);
        uint8_t* out = image.pixels.data();
        for (int y = 0; y < image.height; ++y) {
            for (int x = 0; x < image.width; ++x, out += 4) {
                const uint32_t p = pm->GetPixel(x, y);   // premultiplied ARGB
                const uint32_t a = p >> 24;
                out[3] = static_cast<uint8_t>(a);
                if (a == 0) { out[0] = out[1] = out[2] = 0; continue; }
                out[0] = static_cast<uint8_t>(std::min<uint32_t>(255, ((p >> 16) & 0xFF) * 255 / a));
                out[1] = static_cast<uint8_t>(std::min<uint32_t>(255, ((p >> 8) & 0xFF) * 255 / a));
                out[2] = static_cast<uint8_t>(std::min<uint32_t>(255, (p & 0xFF) * 255 / a));
            }
        }
        png.clear();
        return ClipboardDib::EncodePng(image, png) && !png.empty();
    }

    // Paint a bitmap / contone fill clipped to a path: emitPath builds the
    // path on the context, the decoded bitmap maps onto the fill
    // parallelogram (origin at the fill's top-left so the image's top row
    // stays at the visual top under the document's global Y-flip). Returns
    // false — leaving the context untouched — on a degenerate parallelogram
    // (the transform would be non-invertible and poison the whole surface)
    // or a decode failure, so callers fall back to the flat approximation.
    static bool PaintBitmapFillClipped(
            IRenderContext* ctx, const XARFillAttribute& fill, float scale,
            float fillAlpha,
            const std::function<void(IRenderContext*)>& emitPath) {
        Point2Dd bl = MillipointsToPixels(fill.startPoint, scale);
        Point2Dd br = MillipointsToPixels(fill.endPoint, scale);
        Point2Dd tl = MillipointsToPixels(fill.endPoint2, scale);
        double det = (br.x - bl.x) * (bl.y - tl.y) -
                     (br.y - bl.y) * (bl.x - tl.x);
        UCPixmap* pixmap = (std::abs(det) > 1e-6) ? BitmapFillPixmap(fill)
                                                  : nullptr;
        if (!pixmap) return false;
        ctx->PushState();
        emitPath(ctx);
        ctx->ClipPath();
        ctx->ClearPath();
        ctx->SetAlpha(fillAlpha);
        ctx->Transform(br.x - bl.x, br.y - bl.y,
                       bl.x - tl.x, bl.y - tl.y,
                       tl.x, tl.y);
        ctx->DrawPixmap(*pixmap, Rect2Dd(0, 0, 1, 1), ImageFitMode::Fill);
        ctx->PopState();
        return true;
    }

    void XARPathNode::Render(IRenderContext* ctx, float scale) {
        if (commands.empty()) { XARNode::Render(ctx, scale); return; }
        ctx->PushState();
        if (hasTransform) transform.ApplyToContext(ctx);
        ApplyWindingRuleToContext(ctx, windingRule);

        if (g_silhouettePaint) {
            // Shadow pass: the node's own geometry in the silhouette paint.
            // The penumbra comes from the shadow node's gaussian offset
            // passes (see XARShadowNode::Render), so the silhouette itself
            // is a plain hard fill/stroke here.
            const SilhouettePaint& sp = *g_silhouettePaint;
            float w = (isStroked && hasLine) ? line.GetWidthInPixels() * scale
                                             : 0.0f;
            bool fillIt = isFilled && hasFill;
            EmitPath(ctx, scale);
            if (fillIt) {
                ctx->SetFillPaint(sp.color);
                ctx->FillPathPreserve();
            }
            if (w > 0.0f) {
                ctx->SetStrokePaint(sp.color);
                ctx->SetStrokeWidth(w);
                ctx->SetLineCap(line.cap);
                ctx->SetLineJoin(line.join);
                ctx->StrokePathPreserve();
            }
            ctx->ClearPath();
            ctx->PopState();
            XARNode::Render(ctx, scale);
            return;
        }

        float fillAlpha = 1.0f;
        if (hasTransparency && transparency.type != XARTransparencyType::NoTrans) {
            fillAlpha = 1.0f - static_cast<float>(transparency.startTransparency) / 255.0f;
        }

        bool wantFill = isFilled && hasFill;
        if (wantFill && (fill.type == XARFillType::Bitmap ||
                         fill.type == XARFillType::ContoneBitmap)) {
            if (PaintBitmapFillClipped(ctx, fill, scale, fillAlpha,
                                       [&](IRenderContext* c) { EmitPath(c, scale); })) {
                wantFill = false;   // painted; keep only the stroke below
            }
            // Decode failure falls through to the flat approximation.
        }

        EmitPath(ctx, scale);

        if (wantFill) {
            ApplyFillToContext(ctx, fill, scale, fillAlpha);
            ctx->FillPathPreserve();
        }
        if (isStroked && hasLine) {
            ApplyLineToContext(ctx, line, scale);
            ctx->StrokePathPreserve();
        }
        ctx->ClearPath();
        if (isStroked && hasLine) DrawXaraArrowheads(ctx, commands, line, scale);
        ctx->PopState();
        XARNode::Render(ctx, scale);
    }

    void XARPathNode::EmitPath(IRenderContext* ctx, float scale, const XARMatrix* extra) const {
        ctx->ClearPath();
        for (const auto& cmd : commands) {
            switch (cmd.verb) {
                case XARPathVerb::MoveTo:
                    if (!cmd.points.empty()) {
                        Point2Di p = extra ? extra->Transform(cmd.points[0]) : cmd.points[0];
                        Point2Dd px = MillipointsToPixels(p, scale);
                        ctx->MoveTo(px.x, px.y);
                    }
                    break;
                case XARPathVerb::LineTo:
                    if (!cmd.points.empty()) {
                        Point2Di p = extra ? extra->Transform(cmd.points[0]) : cmd.points[0];
                        Point2Dd px = MillipointsToPixels(p, scale);
                        ctx->LineTo(px.x, px.y);
                    }
                    break;
                case XARPathVerb::BezierTo:
                    if (cmd.points.size() >= 3) {
                        Point2Di c1 = extra ? extra->Transform(cmd.points[0]) : cmd.points[0];
                        Point2Di c2 = extra ? extra->Transform(cmd.points[1]) : cmd.points[1];
                        Point2Di e = extra ? extra->Transform(cmd.points[2]) : cmd.points[2];
                        Point2Dd p1 = MillipointsToPixels(c1, scale);
                        Point2Dd p2 = MillipointsToPixels(c2, scale);
                        Point2Dd p3 = MillipointsToPixels(e, scale);
                        ctx->BezierCurveTo(p1.x, p1.y, p2.x, p2.y, p3.x, p3.y);
                    }
                    break;
                case XARPathVerb::ClosePath:
                    ctx->ClosePath();
                    break;
            }
        }
    }

// ===== RECTANGLE NODE =====

    void XARRectangleNode::Render(IRenderContext* ctx, float scale) {
        ctx->PushState();
        float fillAlpha = 1.0f;
        if (hasTransparency && transparency.type != XARTransparencyType::NoTrans) {
            fillAlpha = 1.0f - static_cast<float>(transparency.startTransparency) / 255.0f;
        }
        if (!transform.IsIdentity()) transform.ApplyToContext(ctx);
        Point2Dd c = MillipointsToPixels(centre, scale);
        float hw, hh;
        if (isSimple) {
            // simple rectangles use majorAxis/minorAxis as half-width/height vectors
            Point2Dd ma = MillipointsToPixels(majorAxis, scale);
            Point2Dd mi = MillipointsToPixels(minorAxis, scale);
            hw = std::sqrt(ma.x * ma.x + ma.y * ma.y);
            hh = std::sqrt(mi.x * mi.x + mi.y * mi.y);
        } else {
            hw = MPtoPx(halfWidth, scale);
            hh = MPtoPx(halfHeight, scale);
        }
        Rect2Dd rect{c.x - hw, c.y - hh, hw * 2.0f, hh * 2.0f};
        float r = MPtoPx(cornerRadius, scale);

        if (hasFill) {
            ApplyFillToContext(ctx, fill, scale, fillAlpha);
            if (isRounded && r > 0) ctx->FillRoundedRectangle(rect, r);
            else ctx->FillRectangle(rect);
        }
        if (hasLine) {
            ApplyLineToContext(ctx, line, scale);
            if (isRounded && r > 0) ctx->DrawRoundedRectangle(rect, r);
            else ctx->DrawRectangle(rect);
        }
        ctx->PopState();
        XARNode::Render(ctx, scale);
    }

// ===== ELLIPSE NODE =====

    void XAREllipseNode::Render(IRenderContext* ctx, float scale) {
        ctx->PushState();
        float fillAlpha = 1.0f;
        if (hasTransparency && transparency.type != XARTransparencyType::NoTrans) {
            fillAlpha = 1.0f - static_cast<float>(transparency.startTransparency) / 255.0f;
        }
        if (!transform.IsIdentity()) transform.ApplyToContext(ctx);
        Point2Dd c = MillipointsToPixels(centre, scale);
        Point2Dd ma = MillipointsToPixels(majorAxis, scale);
        Point2Dd mi = MillipointsToPixels(minorAxis, scale);
        float rx = std::sqrt(ma.x * ma.x + ma.y * ma.y);
        float ry = std::sqrt(mi.x * mi.x + mi.y * mi.y);
        // The axes are radius vectors from the centre; Fill/DrawEllipse take
        // the bounding box.
        Rect2Dd box{c.x - rx, c.y - ry, 2 * rx, 2 * ry};

        if (hasFill) {
            ApplyFillToContext(ctx, fill, scale, fillAlpha);
            ctx->FillEllipse(box);
        }
        if (hasLine) {
            ApplyLineToContext(ctx, line, scale);
            ctx->DrawEllipse(box);
        }
        ctx->PopState();
        XARNode::Render(ctx, scale);
    }

// ===== POLYGON NODE =====

    std::vector<Point2Dd> XARPolygonNode::GeneratePolygonPoints(float scale) const {
        // Vertices in millipoint space, then through `transform` (also
        // millipoints), then to pixels — the caller must NOT apply the
        // node transform again.
        std::vector<Point2Dd> pts;
        int n = std::clamp(numSides, 3, 512);
        const double step = 2.0 * M_PI / n;

        // The axes are the radii of the shape's circumscribing ellipse. A
        // circle/ellipse samples it directly; a polygon's vertices lie ON
        // that ellipse, offset half a step from the axes — so a 4-sided
        // shape with axis-aligned axes is an axis-aligned square whose
        // corners sit at (±major + ±minor)/√2. Verified against the square
        // mosaics of a Xara-authored test drawing (21.5pt grid pitch = the
        // square side).
        const bool asEllipse = isCircular;
        const int count = asEllipse ? 64 : n;
        const double vertexStep = asEllipse ? (2.0 * M_PI / count) : step;
        const double phase = asEllipse ? 0.0 : (M_PI / n);

        for (int i = 0; i < count; ++i) {
            double phi = phase + i * vertexStep;
            double cs = std::cos(phi), sn = std::sin(phi);
            double x = centre.x + majorAxis.x * cs + minorAxis.x * sn;
            double y = centre.y + majorAxis.y * cs + minorAxis.y * sn;
            double tx = transform.a * x + transform.c * y + transform.e;
            double ty = transform.b * x + transform.d * y + transform.f;
            pts.push_back(Point2Dd(tx * XARConstants::MILLIPOINTS_TO_PIXELS * scale,
                                   ty * XARConstants::MILLIPOINTS_TO_PIXELS * scale));
        }
        return pts;
    }

    bool XARPolygonNode::HasRoundedCorners() const {
        return isRounded && !isCircular && curvature > 0.0f;
    }

    std::vector<XARPathCommand> XARPolygonNode::GenerateOutline() const {
        std::vector<XARPathCommand> out;
        const int n = isCircular ? 64 : std::clamp(numSides, 3, 512);
        const double step = 2.0 * M_PI / n;
        const double phase = isCircular ? 0.0 : (M_PI / n);
        // Unit-circle space (see GeneratePolygonPoints) to millipoints.
        auto place = [&](double ux, double uy) {
            const double x = centre.x + majorAxis.x * ux + minorAxis.x * uy;
            const double y = centre.y + majorAxis.y * ux + minorAxis.y * uy;
            return Point2Di(static_cast<int32_t>(std::lround(transform.a * x + transform.c * y + transform.e)),
                            static_cast<int32_t>(std::lround(transform.b * x + transform.d * y + transform.f)));
        };
        auto command = [&out](XARPathVerb verb, std::initializer_list<Point2Di> pts) {
            XARPathCommand c(verb);
            c.points.assign(pts.begin(), pts.end());
            out.push_back(std::move(c));
        };
        std::vector<Point2Dd> unit(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) {
            const double phi = phase + i * step;
            unit[static_cast<size_t>(i)] = Point2Dd(std::cos(phi), std::sin(phi));
        }
        if (!HasRoundedCorners()) {
            command(XARPathVerb::MoveTo, {place(unit[0].x, unit[0].y)});
            for (int i = 1; i < n; ++i) command(XARPathVerb::LineTo, {place(unit[i].x, unit[i].y)});
            command(XARPathVerb::ClosePath, {});
            return out;
        }
        // The cut along each edge, on the unit circle: `curvature`, at most
        // half the edge (2 sin(pi/n)) so neighbouring corners meet at most.
        const double cut = std::min(static_cast<double>(curvature), std::sin(M_PI / n));
        constexpr double kHandle = 0.552;
        auto along = [](const Point2Dd& from, const Point2Dd& to, double distance) {
            const double dx = to.x - from.x, dy = to.y - from.y;
            const double len = std::hypot(dx, dy);
            if (len <= 0.0) return from;
            return Point2Dd(from.x + dx * distance / len, from.y + dy * distance / len);
        };
        auto lerp = [](const Point2Dd& a, const Point2Dd& b, double t) {
            return Point2Dd(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
        };
        // Corner i runs from a (on the edge from the previous vertex) to b
        // (on the edge to the next one).
        auto cornerIn = [&](int i) { return along(unit[i], unit[(i + n - 1) % n], cut); };
        auto cornerOut = [&](int i) { return along(unit[i], unit[(i + 1) % n], cut); };
        const Point2Dd start = cornerOut(0);
        command(XARPathVerb::MoveTo, {place(start.x, start.y)});
        for (int k = 1; k <= n; ++k) {
            const int i = k % n;
            const Point2Dd a = cornerIn(i), b = cornerOut(i), v = unit[i];
            command(XARPathVerb::LineTo, {place(a.x, a.y)});
            const Point2Dd h1 = lerp(a, v, kHandle), h2 = lerp(b, v, kHandle);
            command(XARPathVerb::BezierTo, {place(h1.x, h1.y), place(h2.x, h2.y), place(b.x, b.y)});
        }
        command(XARPathVerb::ClosePath, {});
        return out;
    }

    void XARPolygonNode::Render(IRenderContext* ctx, float scale) {
        ctx->PushState();
        ApplyWindingRuleToContext(ctx, windingRule);
        // The outline is in millipoints through the node transform already.
        XARPathNode outline;
        outline.commands = GenerateOutline();
        if (outline.commands.size() > 1) {
            outline.EmitPath(ctx, scale);
            float fillAlpha = 1.0f;
            if (hasTransparency && transparency.type != XARTransparencyType::NoTrans) {
                fillAlpha = 1.0f - static_cast<float>(transparency.startTransparency) / 255.0f;
            }
            bool wantFill = hasFill;
            if (wantFill && (fill.type == XARFillType::Bitmap ||
                             fill.type == XARFillType::ContoneBitmap)) {
                // QuickShapes take bitmap fills too (Designer Pro's image
                // placeholder is one); share the path node's painter.
                auto emit = [&outline, scale](IRenderContext* c) {
                    outline.EmitPath(c, scale);
                };
                if (PaintBitmapFillClipped(ctx, fill, scale, fillAlpha, emit)) {
                    wantFill = false;
                    emit(ctx);   // the clip consumed the path; rebuild for the stroke
                }
            }
            if (wantFill) { ApplyFillToContext(ctx, fill, scale, fillAlpha); ctx->FillPathPreserve(); }
            if (hasLine) { ApplyLineToContext(ctx, line, scale); ctx->StrokePathPreserve(); }
            ctx->ClearPath();
        }
        ctx->PopState();
        XARNode::Render(ctx, scale);
    }

// ===== 3D EXTRUDE =====

    namespace {
        // Every point of the drawable geometry under `node`, in millipoints
        // through each path's own transform, curves sampled - the bounds the
        // extrude turns about are those of the shape, not of its handles.
        void CollectOutlinePoints(const XARNode& node, std::vector<Point2Dd>& out) {
            const std::vector<XARPathCommand>* commands = nullptr;
            std::vector<XARPathCommand> generated;
            const XARMatrix* own = nullptr;
            if (node.type == XARNodeType::Path) {
                const auto& path = static_cast<const XARPathNode&>(node);
                commands = &path.commands;
                if (path.hasTransform) own = &path.transform;
            } else if (node.type == XARNodeType::Polygon) {
                generated = static_cast<const XARPolygonNode&>(node).GenerateOutline();
                commands = &generated;
            }
            if (commands) {
                auto map = [own](const Point2Di& p) {
                    if (!own) return Point2Dd(p.x, p.y);
                    return Point2Dd(own->a * p.x + own->c * p.y + own->e,
                                    own->b * p.x + own->d * p.y + own->f);
                };
                Point2Dd current(0, 0);
                for (const auto& cmd : *commands) {
                    if (cmd.verb == XARPathVerb::BezierTo && cmd.points.size() >= 3) {
                        const Point2Dd p1 = map(cmd.points[0]), p2 = map(cmd.points[1]), p3 = map(cmd.points[2]);
                        for (int i = 1; i <= 8; ++i) {
                            const double t = i / 8.0, u = 1.0 - t;
                            out.emplace_back(u * u * u * current.x + 3 * u * u * t * p1.x + 3 * u * t * t * p2.x + t * t * t * p3.x,
                                             u * u * u * current.y + 3 * u * u * t * p1.y + 3 * u * t * t * p2.y + t * t * t * p3.y);
                        }
                        current = p3;
                    } else if (!cmd.points.empty()) {
                        current = map(cmd.points[0]);
                        out.push_back(current);
                    }
                }
            }
            for (const auto& child : node.children)
                if (child) CollectOutlinePoints(*child, out);
        }

        void ShadeColour(Color& c, float shade) {
            c.r = static_cast<uint8_t>(std::lround(c.r * shade));
            c.g = static_cast<uint8_t>(std::lround(c.g * shade));
            c.b = static_cast<uint8_t>(std::lround(c.b * shade));
        }

        void ShadeSubtree(XARNode& node, float shade) {
            ShadeColour(node.fill.startColor, shade);
            ShadeColour(node.fill.endColor, shade);
            ShadeColour(node.fill.thirdColor, shade);
            ShadeColour(node.fill.fourthColor, shade);
            for (auto& stop : node.fill.stops) ShadeColour(stop.color, shade);
            ShadeColour(node.line.color, shade);
            for (auto& child : node.children)
                if (child) ShadeSubtree(*child, shade);
        }
    }   // namespace

// ===== MOULD =====

    namespace {
        // A mould read the vector model's way: Y down (millipoints with Y
        // negated), its shape starting at the corner the source's top-left
        // goes to, so that
        // VectorMould::Warp - the converter's and the vector renderer's
        // mould - does the bending.
        // A source the warp cannot bend - a text story - drawn unbent
        // through the straight map nearest the mould (VectorMould::AffineAt),
        // as the vector renderer draws text and pictures in a mould.
        class XARMovedNode : public XARNode {
        public:
            XARNodePtr inner;
            // x' = a x + c y + e, y' = b x + d y + f in millipoints, Y up.
            double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
            XARMovedNode() { type = XARNodeType::Group; }
            void Render(IRenderContext* ctx, float scale = 1.0f) override {
                if (!inner) return;
                const double k = XARConstants::MILLIPOINTS_TO_PIXELS * scale;
                ctx->PushState();
                ctx->Transform(static_cast<float>(a), static_cast<float>(b), static_cast<float>(c), static_cast<float>(d),
                               static_cast<float>(e * k), static_cast<float>(f * k));
                inner->Render(ctx, scale);
                ctx->PopState();
            }
        };

        struct MouldWarp {
            VectorStorage::VectorMould mould;
            double maxSegment = 1000.0;   // millipoints: curves and lines cut into pieces this long

            Point2Di Map(const Point2Dd& p) const {
                const Point2Dd w = mould.Warp(Point2Dd(p.x, -p.y));
                return Point2Di(static_cast<int>(std::lround(w.x)), static_cast<int>(std::lround(-w.y)));
            }
            int Pieces(double length) const {
                return std::min(512, std::max(1, static_cast<int>(std::ceil(length / maxSegment))));
            }

            // The path flattened and bent: MoveTo / LineTo / ClosePath alone.
            std::vector<XARPathCommand> Commands(const std::vector<XARPathCommand>& in, const XARMatrix* own) const {
                auto at = [own](const Point2Di& p) {
                    if (!own) return Point2Dd(p.x, p.y);
                    return Point2Dd(own->a * p.x + own->c * p.y + own->e, own->b * p.x + own->d * p.y + own->f);
                };
                std::vector<XARPathCommand> out;
                auto lineTo = [&out, this](const Point2Dd& p) {
                    XARPathCommand c(XARPathVerb::LineTo);
                    c.points.push_back(Map(p));
                    out.push_back(std::move(c));
                };
                auto segment = [&](const Point2Dd& from, const Point2Dd& to) {
                    const int n = Pieces(std::hypot(to.x - from.x, to.y - from.y));
                    for (int k = 1; k <= n; ++k) {
                        const double t = static_cast<double>(k) / n;
                        lineTo(Point2Dd(from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t));
                    }
                };
                Point2Dd current(0, 0), start(0, 0);
                for (const auto& cmd : in) {
                    switch (cmd.verb) {
                        case XARPathVerb::MoveTo:
                            if (cmd.points.empty()) break;
                            current = start = at(cmd.points[0]);
                            {
                                XARPathCommand c(XARPathVerb::MoveTo);
                                c.points.push_back(Map(current));
                                out.push_back(std::move(c));
                            }
                            break;
                        case XARPathVerb::LineTo:
                            if (cmd.points.empty()) break;
                            {
                                const Point2Dd p = at(cmd.points[0]);
                                segment(current, p);
                                current = p;
                            }
                            break;
                        case XARPathVerb::BezierTo: {
                            if (cmd.points.size() < 3) break;
                            const Point2Dd p1 = at(cmd.points[0]), p2 = at(cmd.points[1]), p3 = at(cmd.points[2]);
                            const double hull = std::hypot(p1.x - current.x, p1.y - current.y) +
                                                std::hypot(p2.x - p1.x, p2.y - p1.y) + std::hypot(p3.x - p2.x, p3.y - p2.y);
                            const int n = std::max(4, Pieces(hull));
                            for (int k = 1; k <= n; ++k) {
                                const double t = static_cast<double>(k) / n, u = 1.0 - t;
                                lineTo(Point2Dd(u * u * u * current.x + 3 * u * u * t * p1.x + 3 * u * t * t * p2.x + t * t * t * p3.x,
                                                u * u * u * current.y + 3 * u * u * t * p1.y + 3 * u * t * t * p2.y + t * t * t * p3.y));
                            }
                            current = p3;
                            break;
                        }
                        case XARPathVerb::ClosePath:
                            segment(current, start);
                            out.emplace_back(XARPathVerb::ClosePath);
                            current = start;
                            break;
                    }
                }
                return out;
            }

            // A gradient's or a transparency's points move with the shape
            // (a flat one has none that matter).
            template <typename Attr>
            void MovePoints(Attr& a, const XARMatrix* own) const {
                for (Point2Di* p : {&a.startPoint, &a.endPoint, &a.endPoint2}) {
                    Point2Dd q(p->x, p->y);
                    if (own) q = Point2Dd(own->a * p->x + own->c * p->y + own->e, own->b * p->x + own->d * p->y + own->f);
                    *p = Map(q);
                }
            }

            // A warped copy of a source: a path or a QuickShape as a path, a
            // group with its members warped; null for anything else.
            XARNodePtr Copy(const XARNode& src) const {
                if (src.type == XARNodeType::Path || src.type == XARNodeType::Polygon) {
                    auto out = std::make_shared<XARPathNode>();
                    static_cast<XARNode&>(*out) = src;
                    out->type = XARNodeType::Path;
                    out->children.clear();
                    out->boundsCached = false;
                    const XARMatrix* own = nullptr;
                    if (src.type == XARNodeType::Path) {
                        const auto& path = static_cast<const XARPathNode&>(src);
                        out->isFilled = path.isFilled;
                        out->isStroked = path.isStroked;
                        if (path.hasTransform) own = &path.transform;
                        out->commands = Commands(path.commands, own);
                    } else {
                        // The outline is through the shape's transform already.
                        out->commands = Commands(static_cast<const XARPolygonNode&>(src).GenerateOutline(), nullptr);
                    }
                    if (out->hasFill && out->fill.type != XARFillType::Flat && out->fill.type != XARFillType::NoneFill)
                        MovePoints(out->fill, own);
                    if (out->hasTransparency && out->transparency.type != XARTransparencyType::NoTrans &&
                        out->transparency.type != XARTransparencyType::Flat)
                        MovePoints(out->transparency, own);
                    return out->commands.size() > 1 ? out : nullptr;
                }
                if (src.type == XARNodeType::Group) {
                    auto out = std::make_shared<XARGroupNode>();
                    for (const auto& child : src.children)
                        if (child)
                            if (auto c = Copy(*child)) out->AddChild(c);
                    return out->children.empty() ? nullptr : out;
                }
                return nullptr;
            }

            // A text story: drawn unbent through the mould's nearest straight
            // map, its start (its position through its transform) where the
            // mould takes it.
            XARNodePtr Move(const XARNodePtr& src) const {
                if (!src || src->type != XARNodeType::TextStory) return nullptr;
                const auto& story = static_cast<const XARTextStoryNode&>(*src);
                Point2Dd anchor(story.position.x, story.position.y);
                if (story.hasTransform) {
                    const XARMatrix& m = story.transform;
                    anchor = Point2Dd(m.a * anchor.x + m.c * anchor.y + m.e, m.b * anchor.x + m.d * anchor.y + m.f);
                }
                // The model's map (Y down) turned into the document's Y up.
                const VectorStorage::Matrix3x3 m = mould.AffineAt(Point2Dd(anchor.x, -anchor.y));
                auto out = std::make_shared<XARMovedNode>();
                out->inner = src;
                out->a = m.m[0][0];  out->c = -m.m[0][1];  out->e = m.m[0][2];
                out->b = -m.m[1][0]; out->d = m.m[1][1];   out->f = -m.m[1][2];
                return out;
            }
        };
    }   // namespace

    void XARDocument::ResolveMould(XARMouldNode& node) {
        node.warped.clear();
        const XARMouldPathNode* shape = nullptr;
        const XARMouldGroupNode* sources = nullptr;
        for (const auto& c : node.children) {
            if (!c) continue;
            if (c->type == XARNodeType::MouldPath) shape = static_cast<const XARMouldPathNode*>(c.get());
            else if (c->type == XARNodeType::MouldGroup) sources = static_cast<const XARMouldGroupNode*>(c.get());
            else return;   // Xara stored the moulded result: that is drawn
        }
        if (!shape || !sources) return;

        MouldWarp warp;
        warp.mould.Kind = node.isPerspective ? VectorStorage::MouldKind::Perspective : VectorStorage::MouldKind::Envelope;
        VectorStorage::PathData pd;
        for (const auto& cmd : shape->commands) {
            VectorStorage::PathCommand pc;
            auto add = [&pc](const Point2Di& p) {
                pc.Parameters.push_back(static_cast<float>(p.x));
                pc.Parameters.push_back(static_cast<float>(-p.y));
            };
            switch (cmd.verb) {
                case XARPathVerb::MoveTo: pc.Type = VectorStorage::PathCommandType::MoveTo; break;
                case XARPathVerb::LineTo: pc.Type = VectorStorage::PathCommandType::LineTo; break;
                case XARPathVerb::BezierTo: pc.Type = VectorStorage::PathCommandType::CurveTo; break;
                case XARPathVerb::ClosePath: pc.Type = VectorStorage::PathCommandType::ClosePath; break;
            }
            if (cmd.verb != XARPathVerb::ClosePath)
                for (const auto& p : cmd.points) add(p);
            pd.commands.push_back(std::move(pc));
        }
        // Xara's corners start at the source's bottom-left; the model's at its
        // top-left, the next corner round.
        warp.mould.Shape = VectorStorage::VectorMould::ShapeStartingAt(pd, 1);
        Point2Dd corners[4];
        if (!warp.mould.ShapeCorners(corners)) return;

        // The sources' rectangle: TAG_MOULD_BOUNDS, or else their outline's box.
        double loX, loY, hiX, hiY;
        if (sources->hasBounds) {
            loX = sources->boundsLo.x; loY = sources->boundsLo.y;
            hiX = sources->boundsHi.x; hiY = sources->boundsHi.y;
        } else {
            std::vector<Point2Dd> pts;
            for (const auto& c : sources->children)
                if (c) CollectOutlinePoints(*c, pts);
            if (pts.empty()) return;
            loX = hiX = pts[0].x; loY = hiY = pts[0].y;
            for (const auto& p : pts) {
                loX = std::min(loX, p.x); hiX = std::max(hiX, p.x);
                loY = std::min(loY, p.y); hiY = std::max(hiY, p.y);
            }
        }
        if (!(hiX > loX && hiY > loY)) return;
        warp.mould.SourceBounds = Rect2Dd(loX, -hiY, hiX - loX, hiY - loY);
        warp.maxSegment = std::max(50.0, std::min(hiX - loX, hiY - loY) / 40.0);

        for (const auto& c : sources->children) {
            if (!c) continue;
            if (auto w = warp.Copy(*c)) node.warped.push_back(w);
            else if (auto m = warp.Move(c)) node.warped.push_back(m);
        }
    }

    void XARDocument::ResolveExtrude(XARExtrudeNode& node) {
        if (node.resolved) return;
        std::vector<Point2Dd> pts;
        for (const auto& child : node.children)
            if (child) CollectOutlinePoints(*child, pts);
        if (pts.empty()) return;
        double minX = pts[0].x, maxX = pts[0].x, minY = pts[0].y, maxY = pts[0].y;
        for (const auto& p : pts) {
            minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
            minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
        }
        const double cx = (minX + maxX) / 2.0, cy = (minY + maxY) / 2.0;

        // R = Rx * Ry * Rz (Y up, angles in degrees); only its top-left 2x2
        // reaches the page under an orthographic view, and R[2][2] - the Z
        // of the turned face normal - is how squarely the face meets the eye.
        const double ax = node.rotateX * M_PI / 180.0;
        const double ay = node.rotateY * M_PI / 180.0;
        const double az = node.rotateZ * M_PI / 180.0;
        const double sxr = std::sin(ax), cxr = std::cos(ax);
        const double syr = std::sin(ay), cyr = std::cos(ay);
        const double szr = std::sin(az), czr = std::cos(az);
        // Ry * Rz
        const double m00 = cyr * czr, m01 = -cyr * szr;
        const double m10 = szr, m11 = czr;
        const double m20 = -syr * czr, m21 = syr * szr;
        // Rx * (Ry * Rz), rows 0 and 1
        const double r00 = m00, r01 = m01;
        const double r10 = cxr * m10 - sxr * m20, r11 = cxr * m11 - sxr * m21;
        const double normalZ = cxr * cyr;

        // Turn about the source's centre, then move it by the spread margin
        // (the source is in spread coordinates), then the record's matrix.
        const double margin = node.spreadMargin;
        const XARMatrix q(r00, r10, r01, r11,
                          cx + margin - (r00 * cx + r01 * cy),
                          cy + margin - (r10 * cx + r11 * cy));
        const XARMatrix& m = node.transform;
        node.projection = XARMatrix(m.a * q.a + m.c * q.b, m.b * q.a + m.d * q.b,
                                    m.a * q.c + m.c * q.d, m.b * q.c + m.d * q.d,
                                    m.a * q.e + m.c * q.f + m.e, m.b * q.e + m.d * q.f + m.f);
        node.shade = static_cast<float>(std::clamp(std::fabs(normalZ), 0.0, 1.0));
        for (auto& child : node.children)
            if (child) ShadeSubtree(*child, node.shade);
        node.resolved = true;
    }

    void XARExtrudeNode::Render(IRenderContext* ctx, float scale) {
        if (!resolved) { XARNode::Render(ctx, scale); return; }
        ctx->PushState();
        projection.ApplyToContext(ctx);
        XARNode::Render(ctx, scale);
        ctx->PopState();
    }

// ===== GROUP =====

    void XARGroupNode::Render(IRenderContext* ctx, float scale) {
        ctx->PushState();
        if (hasTransparency && transparency.type != XARTransparencyType::NoTrans) {
            ctx->SetAlpha(1.0f - static_cast<float>(transparency.startTransparency) / 255.0f);
        }
        XARNode::Render(ctx, scale);
        ctx->PopState();
    }

// ===== TEXT =====

    void XARTextStoryNode::Render(IRenderContext* ctx, float scale) {
        ctx->PushState();
        if (hasTransform) transform.ApplyToContext(ctx);
        Point2Dd p = MillipointsToPixels(position, scale);
        ctx->Translate(p.x, p.y);
        XARNode::Render(ctx, scale);
        ctx->PopState();
    }

    // Set a string's font on the context; returns the pixel size used.
    static float ApplyTextFont(IRenderContext* ctx, const XARTextStringNode& s, float scale) {
        float sizePx = s.textAttr.GetFontSizeInPixels() * scale;
        if (sizePx <= 0.01f) sizePx = 12.0f * scale;
        ctx->SetFontFace(s.textAttr.fontName.empty() ? "Sans" : s.textAttr.fontName,
                         s.textAttr.bold ? FontWeight::Bold : FontWeight::Normal,
                         s.textAttr.italic ? FontSlant::Italic : FontSlant::Normal);
        // The context's font size is in points at the text system's 96 dpi
        // resolution, so glyphs come out size×96/72 device pixels; XAR page
        // pixels are 72 dpi points. Verified against a Designer Pro X19 PDF
        // export: without the factor every glyph rendered 4/3 too large.
        ctx->SetFontSize(sizePx * (72.0f / 96.0f));
        return sizePx;
    }

    // Measure and draw span text through the same layout engine. FillText's
    // toy-cairo path resolves fonts differently from the pango layouts
    // behind GetTextLineWidth, so mixing them makes measured span widths
    // and drawn glyphs disagree — and every caret position in the text
    // layout depends on those two agreeing.
    static double MeasureSpanText(IRenderContext* ctx, const std::string& text) {
        if (text.empty()) return 0;
        auto layout = ctx->GetOrCreateTextLayout(text, Size2Di(0, 0), false);
        if (layout && layout->IsValid()) return layout->GetLayoutWidth();
        return ctx->GetTextLineWidth(text);
    }

    static void DrawSpanText(IRenderContext* ctx, const std::string& text, const Color& color) {
        if (text.empty()) return;
        auto layout = ctx->GetOrCreateTextLayout(text, Size2Di(0, 0), false);
        if (layout && layout->IsValid()) {
            ctx->SetTextPaint(color);
            // Anchor the layout so its baseline lands on y = 0, like FillText.
            ctx->DrawTextLayout(*layout, Point2Dd(0, -layout->GetBaseline()));
        } else {
            ctx->SetFillPaint(color);
            ctx->FillText(text, 0, 0);
        }
    }

    void XARTextLineNode::Render(IRenderContext* ctx, float scale) {
        ctx->PushState();
        if (hasYOffset) {
            // Xara's own baseline offset (negative = down, and the document
            // space is Y-up, so it applies directly).
            ctx->Translate(0, yOffsetMP * XARConstants::MILLIPOINTS_TO_PIXELS * scale);
        } else if (lineIndex > 0) {
            float leading = textAttr.GetFontSizeInPixels() * 1.15f;
            if (leading <= 0.01f) leading = 12.0f;
            // The document space is Y-up, so the next line down is negative Y.
            ctx->Translate(0, -lineIndex * leading * scale);
        }

        // Lay the line's spans out along the caret: strings advance by their
        // measured width, TAG_TEXT_KERN records adjust the caret explicitly.
        // The paragraph justification anchors the whole line on the story
        // origin — centred text centres on it, right-aligned text ends at
        // it — preferring Xara's own line width (TAG_TEXT_LINE_INFO) over
        // our measurement so the anchor is exact even where fonts differ.
        float fontEm = textAttr.GetFontSizeInPixels() * scale;
        if (fontEm <= 0.01f) fontEm = 12.0f * scale;
        const bool inList = isListItem || hangingIndent;
        // Text after a tab (TAG_TEXT_TAB) starts on the paragraph's next tab
        // stop. Xara's line width counts the tab gaps, so such a line is
        // neither spread nor scaled to it.
        bool hasTabs = false;
        for (const auto& c : children)
            if (c->type == XARNodeType::TextString && static_cast<const XARTextStringNode&>(*c).tabsBefore > 0) hasTabs = true;

        double total = 0;
        std::vector<double> widths;
        for (const auto& c : children) {
            if (c->type == XARNodeType::TextKern) {
                auto k = std::static_pointer_cast<XARTextKernNode>(c);
                total += k->kernMP * XARConstants::MILLIPOINTS_TO_PIXELS * scale;
                continue;
            }
            if (c->type != XARNodeType::TextString) continue;
            auto s = std::static_pointer_cast<XARTextStringNode>(c);
            double w = 0;
            if (!s->text.empty()) {
                ApplyTextFont(ctx, *s, scale);
                w = MeasureSpanText(ctx, s->text);
            }
            widths.push_back(w);
            total += w;
        }

        double anchorWidth = (lineWidthMP > 0)
                ? lineWidthMP * XARConstants::MILLIPOINTS_TO_PIXELS * scale
                : total;

        // Full justification spreads the slack between the natural width
        // and Xara's line width (= the column width on all but the last
        // line of a paragraph) across the line's word gaps. The line that
        // ends its paragraph stays at natural width, as Xara leaves it.
        if (textAttr.justification == XARTextAttribute::Justification::Full &&
            lineWidthMP > 0 && !inList && !hasTabs && !endsParagraph &&
            RenderJustified(ctx, scale, anchorWidth)) {
            ctx->PopState();
            return;
        }

        // Our fonts rarely match the author's exactly, so measured span
        // widths drift from Xara's caret positions (visible as gaps after a
        // bold span, or letter-spaced runs of single characters). Xara's own
        // line width is authoritative: scale the measured widths so their
        // sum lands every span boundary where Xara put it. List lines skip
        // this — their indents make the measured and stored widths disagree
        // by design — and so do lines with tabs.
        double measuredSum = 0;
        for (double w : widths) measuredSum += w;
        double kernSum = total - measuredSum;
        if (lineWidthMP > 0 && measuredSum > 0.001 && !inList && !hasTabs) {
            double factor = (anchorWidth - kernSum) / measuredSum;
            if (factor > 0.01 && factor < 100.0) {
                for (double& w : widths) w *= factor;
            }
        }

        double x = 0;
        const double lineIndent = leftIndentMP * XARConstants::MILLIPOINTS_TO_PIXELS * scale;
        // A left-aligned list line or line with tabs: every span where the
        // layout the converter shares puts it (on the tab stops, or a list's
        // fixed indents when the line has no tabs). The spans' strings carry
        // the paragraph's ruler; the line's own attributes may predate it.
        std::vector<double> starts;
        const bool leftAligned = textAttr.justification == XARTextAttribute::Justification::Left ||
                                 textAttr.justification == XARTextAttribute::Justification::Full;
        if ((inList || hasTabs) && leftAligned) {
            std::vector<XARLineSpan> spans;
            const XARTextAttribute* attr = nullptr;
            size_t wj = 0;
            for (const auto& c : children) {
                if (c->type == XARNodeType::TextString) {
                    const auto& s = static_cast<const XARTextStringNode&>(*c);
                    if (!attr) attr = &s.textAttr;
                    spans.push_back({s.tabsBefore, widths[wj++], s.fromCharRecord, false});
                } else if (c->type == XARNodeType::TextKern) {
                    const auto& k = static_cast<const XARTextKernNode&>(*c);
                    spans.push_back({0, k.kernMP * XARConstants::MILLIPOINTS_TO_PIXELS * scale, false, true});
                }
            }
            XARTextAttribute lineAttr = attr ? *attr : textAttr;
            if (lineAttr.fontSize <= 0) lineAttr.fontSize = textAttr.fontSize > 0 ? textAttr.fontSize : 12000;
            const XARLineRole role = isListItem ? XARLineRole::ListItem
                                   : hangingIndent ? XARLineRole::ListContinuation : XARLineRole::Plain;
            starts = XARLayoutTabbedLine(spans, role, lineAttr, XARConstants::MILLIPOINTS_TO_PIXELS * scale);
        } else {
            switch (textAttr.justification) {
                case XARTextAttribute::Justification::Centre: x = -anchorWidth / 2.0; break;
                case XARTextAttribute::Justification::Right:  x = -anchorWidth; break;
                default:
                    // The line's own left indent shifts a left-anchored line;
                    // centre/right lines anchor on the story origin regardless.
                    x += lineIndent;
                    break;
            }
        }

        size_t wi = 0, si = 0;
        for (const auto& c : children) {
            if (c->type == XARNodeType::TextString) {
                if (si < starts.size()) x = lineIndent + starts[si];
                ++si;
                ctx->PushState();
                ctx->Translate(x, 0);
                c->Render(ctx, scale);
                ctx->PopState();
                x += widths[wi++];
            } else if (c->type == XARNodeType::TextKern) {
                ++si;
                auto k = std::static_pointer_cast<XARTextKernNode>(c);
                x += k->kernMP * XARConstants::MILLIPOINTS_TO_PIXELS * scale;
            } else {
                c->Render(ctx, scale);
            }
        }
        ctx->PopState();
    }

    std::vector<double> XARLayoutTabbedLine(const std::vector<XARLineSpan>& spans, XARLineRole role,
                                            const XARTextAttribute& attr, double mpToUnits) {
        const bool isListItem = role == XARLineRole::ListItem;
        std::vector<double> starts(spans.size(), 0.0);
        const double em = (attr.fontSize > 0 ? attr.fontSize : 12000) * mpToUnits;
        const double leftIndent = attr.leftIndentMP * mpToUnits;
        bool tabbed = false;
        for (const auto& s : spans) tabbed = tabbed || s.tabsBefore > 0;

        double x = 0;
        if (role == XARLineRole::ListContinuation) x = leftIndent > 0 ? leftIndent : 1.5 * em;
        else if (isListItem && !tabbed) x = 0.375 * em;
        bool textStarted = false;
        for (size_t i = 0; i < spans.size(); ++i) {
            const XARLineSpan& s = spans[i];
            if (tabbed && s.tabsBefore > 0) {
                // The text up to the next tab: what a right or centred stop lines up.
                double segment = 0;
                for (size_t j = i; j < spans.size() && (j == i || spans[j].tabsBefore == 0); ++j) segment += spans[j].width;
                for (int t = 0; t < s.tabsBefore; ++t) {
                    const XARTabStop* stop = nullptr;
                    for (const auto& ts : attr.tabStops) {
                        if (ts.positionMP * mpToUnits > x + 1e-3 * em) { stop = &ts; break; }
                    }
                    if (!stop) {
                        const double halfInch = 36000.0 * mpToUnits;
                        x = leftIndent > x + 1e-3 * em ? leftIndent : (std::floor(x / halfInch + 1e-9) + 1.0) * halfInch;
                        continue;
                    }
                    const double at = stop->positionMP * mpToUnits;
                    const bool last = t + 1 == s.tabsBefore;
                    if (last && (stop->kind == XARTabStop::Kind::Right || stop->kind == XARTabStop::Kind::Decimal)) x = std::max(x, at - segment);
                    else if (last && stop->kind == XARTabStop::Kind::Centre) x = std::max(x, at - segment / 2.0);
                    else x = at;
                }
            } else if (!tabbed && isListItem && !s.fromCharRecord && !s.kern && !textStarted) {
                // A list item without tabs: its text after its marker glyphs.
                x = std::max(x + 0.5 * em, 1.5 * em);
            }
            if (!s.fromCharRecord && !s.kern) textStarted = true;
            starts[i] = x;
            x += s.width;
        }
        return starts;
    }

    // Word-spread layout for fully-justified lines. Returns false when the
    // line has nothing to spread (no word gaps, no slack, or explicit kerns
    // take over) — the caller then falls back to the plain span layout.
    bool XARTextLineNode::RenderJustified(IRenderContext* ctx, float scale,
                                          double anchorWidth) {
        struct Token {
            XARTextStringNode* span;
            std::string word;
            bool gapBefore;
            double spaceW;      // width of the gap's space, in the gap's font
            double wordW;
        };
        std::vector<Token> tokens;
        bool pendingGap = false;
        double pendingSpaceW = 0;

        // Find the last text span so its trailing spaces (Xara keeps the
        // line-break space in the string) don't count as a gap.
        XARTextStringNode* lastSpan = nullptr;
        for (const auto& c : children) {
            if (c->type == XARNodeType::TextKern) return false;
            if (c->type == XARNodeType::TextString) {
                lastSpan = std::static_pointer_cast<XARTextStringNode>(c).get();
            }
        }

        double natural = 0;
        int gaps = 0;
        for (const auto& c : children) {
            if (c->type != XARNodeType::TextString) continue;
            auto s = std::static_pointer_cast<XARTextStringNode>(c);
            std::string text = s->text;
            if (s.get() == lastSpan) {
                while (!text.empty() && text.back() == ' ') text.pop_back();
            }
            if (text.empty()) continue;
            ApplyTextFont(ctx, *s, scale);
            // Trailing-space-safe space width: bracket the space with ink.
            double spaceW = MeasureSpanText(ctx, "| |") - MeasureSpanText(ctx, "||");
            if (spaceW <= 0) spaceW = 0.25 * textAttr.GetFontSizeInPixels() * scale;
            size_t pos = 0;
            while (pos < text.size()) {
                if (text[pos] == ' ') {
                    pendingGap = true;
                    pendingSpaceW = spaceW;
                    ++pos;
                    continue;
                }
                size_t end = text.find(' ', pos);
                if (end == std::string::npos) end = text.size();
                Token t;
                t.span = s.get();
                t.word = text.substr(pos, end - pos);
                t.gapBefore = pendingGap;
                t.spaceW = pendingSpaceW;
                t.wordW = MeasureSpanText(ctx, t.word);
                if (t.gapBefore) { natural += t.spaceW; ++gaps; }
                natural += t.wordW;
                tokens.push_back(std::move(t));
                pendingGap = false;
                pos = end;
            }
        }
        if (tokens.empty() || gaps == 0) return false;

        double extra = anchorWidth - natural;
        float fontEm = textAttr.GetFontSizeInPixels() * scale;
        if (fontEm <= 0.01f) fontEm = 12.0f * scale;
        // A slightly negative slack just means our font measures wider than
        // the author's — compressing the gaps keeps the right margin true.
        // Guard against degenerate stretches either way.
        double extraPerGap = extra / gaps;
        if (extraPerGap > 4.0 * fontEm) return false;
        if (extraPerGap < -0.15 * fontEm) extraPerGap = -0.15 * fontEm;

        double x = 0;
        for (const auto& t : tokens) {
            if (t.gapBefore) x += t.spaceW + extraPerGap;
            ctx->PushState();
            ctx->Translate(x, 0);
            ctx->Scale(1.0f, -1.0f);
            ApplyTextFont(ctx, *t.span, scale);
            DrawSpanText(ctx, t.word,
                         t.span->hasFill ? t.span->fill.startColor : Color(0, 0, 0, 255));
            ctx->PopState();
            x += t.wordW;
        }
        return true;
    }

    void XARTextStringNode::Render(IRenderContext* ctx, float scale) {
        if (text.empty()) return;
        ctx->PushState();
        // The document renders under a global Y-flip (Y-up file coordinates);
        // un-flip locally around the baseline so glyphs come out upright.
        // ApplyTextFont also guards against a zero size, which would make the
        // cairo font matrix non-invertible and poison the whole context.
        ctx->Scale(1.0f, -1.0f);
        ApplyTextFont(ctx, *this, scale);
        DrawSpanText(ctx, text, hasFill ? fill.startColor : Color(0, 0, 0, 255));
        ctx->PopState();
    }

// ===== BITMAP NODE =====

    void XARBitmapNode::Render(IRenderContext* ctx, float scale) {
        // Bitmap object rendering requires decoding the embedded image, then
        // mapping it onto a parallelogram defined by bottomLeft/bottomRight/topLeft.
        // The current IRenderContext has no native parallelogram-mapped DrawPixmap
        // primitive; we leave this as a TODO and fall back to a placeholder rect
        // outline so that bitmap-positioned objects don't disappear entirely.
        ctx->PushState();
        Point2Dd bl = MillipointsToPixels(bottomLeft, scale);
        Point2Dd br = MillipointsToPixels(bottomRight, scale);
        Point2Dd tl = MillipointsToPixels(topLeft, scale);
        Point2Dd tr(br.x + (tl.x - bl.x), br.y + (tl.y - bl.y));
        ctx->ClearPath();
        ctx->MoveTo(bl.x, bl.y);
        ctx->LineTo(br.x, br.y);
        ctx->LineTo(tr.x, tr.y);
        ctx->LineTo(tl.x, tl.y);
        ctx->ClosePath();
        ctx->SetFillPaint(Color(220, 220, 220, 200));
        ctx->FillPathPreserve();
        ctx->SetStrokePaint(Color(120, 120, 120, 255));
        ctx->SetStrokeWidth(1.0f);
        ctx->StrokePathPreserve();
        ctx->ClearPath();
        ctx->PopState();
        XARNode::Render(ctx, scale);
    }

// ===== SHADOW NODE =====

    void XARShadowNode::Render(IRenderContext* ctx, float scale) {
        if (children.empty()) return;
        // Shadow pass: the children's silhouette in the shadow paint, at the
        // shadow offset, beneath the objects themselves. Nested shadows keep
        // the outermost paint.
        if (!g_silhouettePaint && shadowColor.a > 0) {
            // The penumbra is a real gaussian blur: blurring the silhouette
            // equals averaging copies of it shifted over the blur kernel, so
            // the silhouette renders in several passes at gaussian-
            // distributed offsets (a deterministic golden-angle spiral,
            // radii sampled from the radial CDF), each pass at the
            // over-composited alpha that accumulates to the shadow's
            // darkness where all passes overlap. Sigma calibrated against a
            // Designer Pro X19 PDF export: the blur field spans ~3.3 sigma,
            // and the edge sits at half darkness on the outline.
            float pen = MPtoPx(blurRadius, scale);
            double dark = shadowColor.a / 255.0;
            int passes = 1;
            if (pen > 0.75f && dark < 0.999) {
                passes = static_cast<int>(pen * 1.5f);
                if (passes < 8) passes = 8;
                if (passes > 64) passes = 64;
                // Colours composite in 8 bits, so a pass alpha below ~2/255
                // cannot be expressed; cap the pass count accordingly.
                int maxPasses = static_cast<int>(std::floor(
                        std::log(1.0 - dark) / std::log(1.0 - 2.0 / 255.0)));
                if (maxPasses < 1) maxPasses = 1;
                if (passes > maxPasses) passes = maxPasses;
            }
            // The ideal pass alpha rarely lands on an 8-bit step, so the
            // passes dither between the two neighbouring steps: k of them
            // one step higher, spread evenly, make the accumulated product
            // hit the target darkness.
            int alphaLo = 255, alphaHi = 255, hiCount = 0;
            if (passes > 1) {
                double ideal = 1.0 - std::pow(1.0 - dark, 1.0 / passes);
                alphaLo = static_cast<int>(std::floor(ideal * 255.0));
                if (alphaLo < 1) alphaLo = 1;
                alphaHi = alphaLo < 255 ? alphaLo + 1 : 255;
                double logLo = std::log(1.0 - alphaLo / 255.0);
                double logHi = std::log(1.0 - alphaHi / 255.0);
                if (logHi < logLo) {
                    double k = (std::log(1.0 - dark) - passes * logLo) /
                               (logHi - logLo);
                    hiCount = static_cast<int>(std::lround(k));
                    if (hiCount < 0) hiCount = 0;
                    if (hiCount > passes) hiCount = passes;
                }
            } else {
                alphaLo = alphaHi = shadowColor.a;
            }
            double sigma = 0.30 * pen;

            SilhouettePaint paint{shadowColor, blurRadius};
            ctx->PushState();
            // A glow (type 3) is a symmetric halo; wall/floor shadows are
            // displaced copies (verified against a MAGIX Designer export).
            if (shadowType != 3) {
                ctx->Translate(MPtoPx(offsetX, scale), MPtoPx(offsetY, scale));
            }
            g_silhouettePaint = &paint;
            for (int i = 0; i < passes; ++i) {
                bool hi = passes > 1 &&
                          (i + 1) * hiCount / passes != i * hiCount / passes;
                paint.color.a = static_cast<uint8_t>(hi ? alphaHi : alphaLo);
                double u = (i + 0.5) / passes;
                double r = passes > 1
                        ? sigma * std::sqrt(-2.0 * std::log(1.0 - u)) : 0.0;
                double angle = i * 2.3999632297286533;   // golden angle
                ctx->PushState();
                ctx->Translate(r * std::cos(angle), r * std::sin(angle));
                XARNode::Render(ctx, scale);
                ctx->PopState();
            }
            g_silhouettePaint = nullptr;
            ctx->PopState();
        }
        XARNode::Render(ctx, scale);
    }

// ===== CLIPVIEW NODE =====

    // The keyholes are the children before the marker (the first child
    // when there is none); they clip the rest and are not drawn.
    void XARClipViewNode::Render(IRenderContext* ctx, float scale) {
        if (children.empty()) return;
        size_t marker = children.size();
        for (size_t i = 0; i < children.size(); ++i)
            if (children[i] && children[i]->type == XARNodeType::ClipViewMarker) { marker = i; break; }
        const size_t keyholes = marker < children.size() ? marker : 1;
        ctx->PushState();
        ctx->ClearPath();
        bool any = false;
        for (size_t i = 0; i < keyholes; ++i)
            if (auto pathNode = std::dynamic_pointer_cast<XARPathNode>(children[i])) { pathNode->EmitPath(ctx, scale); any = true; }
        if (any) ctx->ClipPath();
        ctx->ClearPath();
        for (size_t i = keyholes; i < children.size(); ++i)
            if (children[i] && children[i]->type != XARNodeType::ClipViewMarker) children[i]->Render(ctx, scale);
        ctx->PopState();
    }

    // The controllers draw the object they hold; what Xara regenerates
    // (contour steps, blend steps, the bevel) is left to the model's
    // renderer, which the converter feeds.
    void XARContourNode::Render(IRenderContext* ctx, float scale) {
        for (const auto& c : children) if (c && c->type != XARNodeType::ContourSteps) c->Render(ctx, scale);
    }
    void XARBevelNode::Render(IRenderContext* ctx, float scale) {
        for (const auto& c : children) if (c && c->type != XARNodeType::BevelInk) c->Render(ctx, scale);
    }
    void XARBlendNode::Render(IRenderContext* ctx, float scale) {
        for (const auto& c : children) if (c && c->type != XARNodeType::Blender) c->Render(ctx, scale);
    }
    // A mould's visible children are the moulded results Xara stored, or,
    // when it stored none, its sources warped into the shape.
    void XARMouldNode::Render(IRenderContext* ctx, float scale) {
        for (const auto& c : children)
            if (c && c->type != XARNodeType::MouldPath && c->type != XARNodeType::MouldGroup) c->Render(ctx, scale);
        for (const auto& c : warped)
            if (c) c->Render(ctx, scale);
    }

// ===== XAR DOCUMENT =====

    XARDocument::XARDocument() {
        root = std::make_shared<XARNode>();
        root->type = XARNodeType::Document;
        currentContext.fill.type = XARFillType::Flat;
        currentContext.fill.startColor = Color(0, 0, 0, 255);
        currentContext.line.color = Color(0, 0, 0, 255);
        currentContext.line.width = 250;
    }

    XARDocument::~XARDocument() = default;

    bool XARDocument::LoadFromFile(const std::string& filepath) {
        std::ifstream file(UltraCanvas::PathFromUtf8(filepath), std::ios::binary | std::ios::ate);
        if (!file.is_open()) return false;
        size_t fileSize = static_cast<size_t>(file.tellg());
        file.seekg(0, std::ios::beg);
        std::vector<uint8_t> buffer(fileSize);
        if (!file.read(reinterpret_cast<char*>(buffer.data()), fileSize)) return false;
        return LoadFromMemory(buffer.data(), buffer.size());
    }

    bool XARDocument::LoadFromMemory(const uint8_t* data, size_t size) {
        diagnostics = XARParseDiagnostics{};
        if (!data || size < 16) {
            Warn("File too small to be a XAR document");
            return false;
        }
        StreamFrame outer{data, size, 0};
        if (!ParseHeader(outer)) {
            Warn("Missing XARA file signature");
            return false;
        }
        curData = outer.data;
        curSize = outer.size;
        curOffset = outer.offset;
        if (!ParseRecords()) return false;

        if (haveSpreadInfo) {
            width = static_cast<float>(spreadWidthMP) * XARConstants::MILLIPOINTS_TO_PIXELS;
            height = static_cast<float>(spreadHeightMP) * XARConstants::MILLIPOINTS_TO_PIXELS;
        } else if (haveViewport) {
            width = viewport.width;
            height = viewport.height;
        } else {
            Rect2Dd b = root->CalculateBounds();
            width = b.width;
            height = b.height;
        }
        if (width <= 0) width = 800;
        if (height <= 0) height = 600;
        return true;
    }

// ===== HEADER =====

    bool XARDocument::ParseHeader(StreamFrame& outer) {
        if (outer.offset + 8 > outer.size) return false;
        size_t off = outer.offset;
        UseStream(outer.data, outer.size);
        uint32_t magic1 = ReadUInt32(outer.data, off);
        uint32_t magic2 = ReadUInt32(outer.data, off);
        if (magic1 != XARConstants::MAGIC_XARA || magic2 != XARConstants::MAGIC_SIGNATURE) {
            return false;
        }
        outer.offset = off;
        return true;
    }

// ===== RECORDS =====

    bool XARDocument::ParseRecords() {
        while (true) {
            // If current stream is exhausted, unwind compression frames if any
            if (curOffset + 8 > curSize) {
                if (!streamStack.empty()) {
                    StreamFrame outer = streamStack.back();
                    streamStack.pop_back();
                    curData = outer.data;
                    curSize = outer.size;
                    curOffset = outer.offset;
                    continue;
                }
                break;
            }

            UseStream(curData, curSize);
            XARTag tag = static_cast<XARTag>(ReadUInt32(curData, curOffset));
            uint32_t recSize = ReadUInt32(curData, curOffset);

            currentSequenceNumber++;
            diagnostics.recordCount++;

            if (tag == XARTag::TAG_ENDOFFILE) {
                return true;
            }

            if (tag == XARTag::TAG_STARTCOMPRESSION) {
                // Consume the 4-byte payload (3 BYTE version + 1 BYTE type)
                if (recSize > curSize - curOffset) return false;
                curOffset += recSize;

                // Inflate the rest of curData starting here. Xar uses raw
                // deflate (DecompressZlib calls inflateInit2 with -15).
                std::vector<uint8_t> inflated;
                size_t consumed = 0;
                if (!DecompressZlib(curData + curOffset, curSize - curOffset, inflated, consumed)) {
                    Warn("Compressed section failed to inflate at record " +
                         std::to_string(currentSequenceNumber));
                    return false;
                }
                StreamFrame outer{curData, curSize, curOffset + consumed};
                streamStack.push_back(outer);
                inflatedBuffers.push_back(std::move(inflated));
                curData = inflatedBuffers.back().data();
                curSize = inflatedBuffers.back().size();
                curOffset = 0;
                continue;
            }

            if (tag == XARTag::TAG_ENDCOMPRESSION) {
                // The 8-byte data section lives OUTSIDE the compressed stream.
                // We've just read its tag+size from the inflated stream — discard
                // any remaining inflated bytes and unwind to the outer stream,
                // skipping the 8 outer bytes.
                if (streamStack.empty()) return true;
                StreamFrame outer = streamStack.back();
                streamStack.pop_back();
                curData = outer.data;
                curSize = outer.size;
                curOffset = outer.offset;
                if (curOffset + 8 <= curSize) curOffset += 8;
                continue;
            }

            // Normal record: read payload
            XARRecord record;
            record.tag = tag;
            record.size = recSize;
            if (recSize > curSize - curOffset) {
                Warn("Truncated record " + std::to_string(currentSequenceNumber) +
                     " (tag " + std::to_string(static_cast<uint32_t>(tag)) + ")");
                return false;
            }
            if (recSize > 0) {
                record.data.assign(curData + curOffset, curData + curOffset + recSize);
            }
            curOffset += recSize;

            ProcessRecord(record);
        }
        return true;
    }

    bool XARDocument::ReadRecord(XARRecord& record) {
        if (curOffset + 8 > curSize) return false;
        UseStream(curData, curSize);
        record.tag = static_cast<XARTag>(ReadUInt32(curData, curOffset));
        record.size = ReadUInt32(curData, curOffset);
        if (record.size > curSize - curOffset) return false;
        if (record.size > 0) {
            record.data.assign(curData + curOffset, curData + curOffset + record.size);
            curOffset += record.size;
        }
        return true;
    }

    bool XARDocument::DecompressZlib(const uint8_t* compressedData, size_t compressedSize,
                                     std::vector<uint8_t>& decompressedData,
                                     size_t& consumedCompressedBytes) {
        // At most the in-memory limit (UltraCanvasFileLoader::
        // SetMaxDecompressedSize, VirtualFS's): a few kilobytes of crafted
        // deflate in a .xar would otherwise grow this buffer until the
        // process dies.
        const size_t limit = UltraCanvasFileLoader::GetMaxDecompressedSize();
        decompressedData.resize(std::min(limit, std::max<size_t>(compressedSize * 4, 65536)));
        z_stream stream;
        std::memset(&stream, 0, sizeof(stream));
        stream.next_in = const_cast<uint8_t*>(compressedData);
        stream.avail_in = static_cast<uInt>(compressedSize);
        stream.next_out = decompressedData.data();
        stream.avail_out = static_cast<uInt>(decompressedData.size());

        // Xar uses raw deflate (no zlib 2-byte header / Adler32 trailer).
        // -15 = MAX_WBITS with sign flipped to request raw deflate mode.
        if (inflateInit2(&stream, -15) != Z_OK) return false;
        int result;
        while (true) {
            result = inflate(&stream, Z_NO_FLUSH);
            if (result == Z_STREAM_END) break;
            if (result == Z_BUF_ERROR || result == Z_OK) {
                if (stream.avail_out == 0) {
                    size_t used = stream.total_out;
                    if (decompressedData.size() >= limit) {
                        inflateEnd(&stream);
                        Warn("A compressed section inflates to more than the in-memory limit (" +
                             std::to_string(limit >> 20) + " MiB)");
                        return false;
                    }
                    decompressedData.resize(decompressedData.size() > limit / 2 ? limit
                                                                                : decompressedData.size() * 2);
                    stream.next_out = decompressedData.data() + used;
                    stream.avail_out = static_cast<uInt>(decompressedData.size() - used);
                }
                if (stream.avail_in == 0 && stream.avail_out != 0) {
                    // The stream wants more input and there is none: a
                    // truncated section. (Z_BUF_ERROR here too - zlib can
                    // make no progress, and asking again never ends.)
                    inflateEnd(&stream);
                    return false;
                }
                continue;
            }
            inflateEnd(&stream);
            return false;
        }
        decompressedData.resize(stream.total_out);
        consumedCompressedBytes = stream.total_in;
        inflateEnd(&stream);
        return true;
    }

// ===== DISPATCH =====

    void XARDocument::ProcessRecord(const XARRecord& record) {
        // What the binary readers may read from, until this record is done.
        RecordScope reading(*this, record);
        switch (record.tag) {
            // Navigation. The Xar tree grammar is: object record, TAG_DOWN,
            // child records (an object's attributes, a container's members),
            // TAG_UP. So TAG_DOWN descends into the node the previous record
            // created; attributes inside that scope belong to it.
            case XARTag::TAG_DOWN:
                contextStack.push(currentContext);
                nodeStack.push(lastNode ? lastNode : CurrentNode());
                lastNode.reset();
                break;
            case XARTag::TAG_UP:
                // A 3D extrude is placed once its whole source is read.
                if (auto extrude = std::dynamic_pointer_cast<XARExtrudeNode>(CurrentNode()))
                    ResolveExtrude(*extrude);
                // So is a mould without its moulded result.
                if (auto mould = std::dynamic_pointer_cast<XARMouldNode>(CurrentNode()))
                    ResolveMould(*mould);
                if (!contextStack.empty()) {
                    currentContext = contextStack.top();
                    contextStack.pop();
                }
                PopNode();
                lastNode.reset();
                break;

            // File framework
            case XARTag::TAG_FILEHEADER: ParseFileHeaderRecord(record); break;
            case XARTag::TAG_ATOMICTAGS: {
                const uint8_t* d = record.data.data();
                size_t off = 0;
                while (off + 4 <= record.data.size()) atomicTags.push_back(ReadUInt32(d, off));
                break;
            }
            case XARTag::TAG_ESSENTIALTAGS:
            case XARTag::TAG_TAGDESCRIPTION:
                // Tag management metadata; safe to skip
                break;

            // Document structure
            case XARTag::TAG_DOCUMENT: {
                auto docNode = std::make_shared<XARNode>();
                docNode->type = XARNodeType::Document;
                AttachNode(docNode);
                break;
            }
            case XARTag::TAG_CHAPTER:
                AttachNode(std::make_shared<XARChapterNode>());
                break;
            case XARTag::TAG_SPREAD:
            case XARTag::TAG_SPREAD_PHASE2:
                ParseSpreadRecord(record); break;
            case XARTag::TAG_SPREADINFORMATION: ParseSpreadInfoRecord(record); break;
            case XARTag::TAG_LAYER: ParseLayerRecord(record); break;
            case XARTag::TAG_LAYERDETAILS: ParseLayerDetailsRecord(record, false); break;
            case XARTag::TAG_GUIDELAYERDETAILS: ParseLayerDetailsRecord(record, true); break;
            case XARTag::TAG_PAGE: ParsePageRecord(record); break;
            case XARTag::TAG_GUIDELINE:
            case XARTag::TAG_GRIDRULERSETTINGS:
            case XARTag::TAG_GRIDRULERORIGIN:
            case XARTag::TAG_SPREADSCALING_ACTIVE:
            case XARTag::TAG_SPREADSCALING_INACTIVE:
            case XARTag::TAG_LAYER_FRAMEPROPS:
            case XARTag::TAG_SPREAD_ANIMPROPS:
            case XARTag::TAG_SPREAD_FLASHPROPS:
            case XARTag::TAG_SPREAD_FLASHPROPS2:
                // metadata not affecting render
                break;

            // View
            case XARTag::TAG_VIEWPORT: ParseViewportRecord(record); break;
            case XARTag::TAG_VIEWQUALITY:
            case XARTag::TAG_DOCUMENTVIEW:
            case XARTag::TAG_QUALITY:
                break;

            // Document units / metadata
            case XARTag::TAG_DEFINE_PREFIXUSERUNIT:
            case XARTag::TAG_DEFINE_SUFFIXUSERUNIT:
            case XARTag::TAG_DEFINE_DEFAULTUNITS:
            case XARTag::TAG_DOCUMENTCOMMENT:
            case XARTag::TAG_DOCUMENTDATES:
            case XARTag::TAG_DOCUMENTUNDOSIZE:
            case XARTag::TAG_DOCUMENTFLAGS:
            case XARTag::TAG_DOCUMENTNUDGE:
            case XARTag::TAG_BITMAP_PROPERTIES:
            case XARTag::TAG_DOCUMENTBITMAPSMOOTHING:
            case XARTag::TAG_XPE_BITMAP_PROPERTIES:
                break;
            case XARTag::TAG_DOCUMENTINFORMATION: ParseDocumentInfoRecord(record); break;

            // Bitmap definitions
            case XARTag::TAG_DEFINEBITMAP_JPEG:
                ParseBitmapDefRecord(record, XARBitmapDefinition::Format::JPEG); break;
            case XARTag::TAG_DEFINEBITMAP_PNG:
                ParseBitmapDefRecord(record, XARBitmapDefinition::Format::PNG); break;
            case XARTag::TAG_DEFINEBITMAP_JPEG8BPP:
                ParseBitmapDefRecord(record, XARBitmapDefinition::Format::JPEG8BPP); break;
            case XARTag::TAG_DEFINEBITMAP_PNG_REAL:
                ParseBitmapDefRecord(record, XARBitmapDefinition::Format::PNG_REAL); break;
            case XARTag::TAG_DEFINEBITMAP_XPE:
                ParseBitmapDefRecord(record, XARBitmapDefinition::Format::XPE); break;
            case XARTag::TAG_PREVIEWBITMAP_GIF:
            case XARTag::TAG_PREVIEWBITMAP_JPEG:
            case XARTag::TAG_PREVIEWBITMAP_PNG:
                // Document preview thumbnail — not needed for rendering
                break;

            // Bitmap object nodes
            case XARTag::TAG_NODE_BITMAP: ParseNodeBitmapRecord(record, false); break;
            case XARTag::TAG_NODE_CONTONEDBITMAP: ParseNodeBitmapRecord(record, true); break;

            // Colours
            case XARTag::TAG_DEFINERGBCOLOUR: ParseColorRecord(record); break;
            case XARTag::TAG_DEFINECOMPLEXCOLOUR: ParseComplexColorRecord(record); break;

            // Path objects
            case XARTag::TAG_PATH: ParsePathRecord(record, false, false, false); break;
            case XARTag::TAG_PATH_FILLED: ParsePathRecord(record, true, false, false); break;
            case XARTag::TAG_PATH_STROKED: ParsePathRecord(record, false, true, false); break;
            case XARTag::TAG_PATH_FILLED_STROKED: ParsePathRecord(record, true, true, false); break;
            case XARTag::TAG_PATH_RELATIVE: ParsePathRecord(record, false, false, true); break;
            case XARTag::TAG_PATH_RELATIVE_FILLED: ParsePathRecord(record, true, false, true); break;
            case XARTag::TAG_PATH_RELATIVE_STROKED: ParsePathRecord(record, false, true, true); break;
            case XARTag::TAG_PATH_RELATIVE_FILLED_STROKED: ParsePathRecord(record, true, true, true); break;
            case XARTag::TAG_PATH_FLAGS: ParsePathFlagsRecord(record); break;
            case XARTag::TAG_PATHREF_TRANSFORM: ParsePathRefTransformRecord(record); break;

            // QuickShapes
            case XARTag::TAG_RECTANGLE_SIMPLE:
            case XARTag::TAG_RECTANGLE_SIMPLE_REFORMED:
            case XARTag::TAG_RECTANGLE_SIMPLE_STELLATED:
            case XARTag::TAG_RECTANGLE_SIMPLE_STELLATED_REFORMED:
            case XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED:
            case XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED_REFORMED:
            case XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED_STELLATED:
            case XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED_STELLATED_REFORMED:
            case XARTag::TAG_RECTANGLE_COMPLEX:
            case XARTag::TAG_RECTANGLE_COMPLEX_REFORMED:
            case XARTag::TAG_RECTANGLE_COMPLEX_STELLATED:
            case XARTag::TAG_RECTANGLE_COMPLEX_STELLATED_REFORMED:
            case XARTag::TAG_RECTANGLE_COMPLEX_ROUNDED:
            case XARTag::TAG_RECTANGLE_COMPLEX_ROUNDED_REFORMED:
            case XARTag::TAG_RECTANGLE_COMPLEX_ROUNDED_STELLATED:
            case XARTag::TAG_RECTANGLE_COMPLEX_ROUNDED_STELLATED_REFORMED:
                ParseRectangleRecord(record); break;
            case XARTag::TAG_ELLIPSE_SIMPLE:
            case XARTag::TAG_ELLIPSE_COMPLEX:
                ParseEllipseRecord(record); break;
            case XARTag::TAG_POLYGON_COMPLEX:
            case XARTag::TAG_POLYGON_COMPLEX_REFORMED:
            case XARTag::TAG_POLYGON_COMPLEX_STELLATED:
            case XARTag::TAG_POLYGON_COMPLEX_STELLATED_REFORMED:
            case XARTag::TAG_POLYGON_COMPLEX_ROUNDED:
            case XARTag::TAG_POLYGON_COMPLEX_ROUNDED_REFORMED:
            case XARTag::TAG_POLYGON_COMPLEX_ROUNDED_STELLATED:
            case XARTag::TAG_POLYGON_COMPLEX_ROUNDED_STELLATED_REFORMED:
                ParsePolygonRecord(record); break;
            case XARTag::TAG_REGULAR_SHAPE_PHASE_1:
                ParseRegularShapeRecord(record, true); break;
            case XARTag::TAG_REGULAR_SHAPE_PHASE_2:
                ParseRegularShapeRecord(record, false); break;

            // Group
            case XARTag::TAG_GROUP: ParseGroupRecord(record); break;

            // Fills
            case XARTag::TAG_FLATFILL: ParseFlatFillRecord(record); break;
            case XARTag::TAG_FLATFILL_NONE:
                currentContext.fill.type = XARFillType::NoneFill;
                currentContext.hasFill = true;
                break;
            case XARTag::TAG_FLATFILL_BLACK:
                currentContext.fill.type = XARFillType::Flat;
                currentContext.fill.startColor = Color(0, 0, 0, 255);
                currentContext.hasFill = true;
                break;
            case XARTag::TAG_FLATFILL_WHITE:
                currentContext.fill.type = XARFillType::Flat;
                currentContext.fill.startColor = Color(255, 255, 255, 255);
                currentContext.hasFill = true;
                break;
            case XARTag::TAG_LINEARFILL: ParseLinearFillRecord(record, false, false); break;
            case XARTag::TAG_LINEARFILL3POINT: ParseLinearFillRecord(record, true, false); break;
            case XARTag::TAG_LINEARFILLMULTISTAGE: ParseLinearFillRecord(record, false, true); break;
            case XARTag::TAG_LINEARFILLMULTISTAGE3POINT: ParseLinearFillRecord(record, true, true); break;
            case XARTag::TAG_CIRCULARFILL:
                ParseRadialFillRecord(record, XARFillType::CircularGradient, false, false); break;
            case XARTag::TAG_CIRCULARFILLMULTISTAGE:
                ParseRadialFillRecord(record, XARFillType::CircularGradient, false, true); break;
            case XARTag::TAG_ELLIPTICALFILL:
                ParseRadialFillRecord(record, XARFillType::EllipticalGradient, true, false); break;
            case XARTag::TAG_ELLIPTICALFILLMULTISTAGE:
                ParseRadialFillRecord(record, XARFillType::EllipticalGradient, true, true); break;
            case XARTag::TAG_CONICALFILL: ParseConicalFillRecord(record, false); break;
            case XARTag::TAG_CONICALFILLMULTISTAGE: ParseConicalFillRecord(record, true); break;
            case XARTag::TAG_BITMAPFILL: ParseBitmapFillRecord(record, false); break;
            case XARTag::TAG_CONTONEBITMAPFILL: ParseBitmapFillRecord(record, true); break;
            case XARTag::TAG_FRACTALFILL: ParseFractalFillRecord(record, false); break;
            case XARTag::TAG_NOISEFILL: ParseFractalFillRecord(record, true); break;
            case XARTag::TAG_DIAMONDFILL: ParseDiamondFillRecord(record); break;
            case XARTag::TAG_THREECOLFILL: ParseThreeFourColFillRecord(record, false); break;
            case XARTag::TAG_FOURCOLFILL: ParseThreeFourColFillRecord(record, true); break;
            case XARTag::TAG_SQUAREFILLMULTISTAGE:   // the diamond fill with stops
                ParseRadialFillRecord(record, XARFillType::Diamond, true, true); break;

            // Fill repeat
            case XARTag::TAG_FILL_REPEATING:
                currentContext.fill.repeat = XARFillRepeat::Repeating; break;
            case XARTag::TAG_FILL_NONREPEATING:
                currentContext.fill.repeat = XARFillRepeat::NonRepeating; break;
            case XARTag::TAG_FILL_REPEATINGINVERTED:
                currentContext.fill.repeat = XARFillRepeat::RepeatingInverted; break;
            case XARTag::TAG_FILL_REPEATING_EXTRA:
                currentContext.fill.repeat = XARFillRepeat::RepeatingExtra; break;

            // Fill effect
            case XARTag::TAG_FILLEFFECT_FADE:
                currentContext.fill.effect = XARFillEffect::Fade; break;
            case XARTag::TAG_FILLEFFECT_RAINBOW:
                currentContext.fill.effect = XARFillEffect::Rainbow; break;
            case XARTag::TAG_FILLEFFECT_ALTRAINBOW:
                currentContext.fill.effect = XARFillEffect::AltRainbow; break;

            // Transparency
            case XARTag::TAG_FLATTRANSPARENTFILL: ParseFlatTransparentFillRecord(record); break;
            case XARTag::TAG_LINEARTRANSPARENTFILL: ParseLinearTransparentFillRecord(record, false); break;
            case XARTag::TAG_LINEARTRANSPARENTFILL3POINT: ParseLinearTransparentFillRecord(record, true); break;
            case XARTag::TAG_CIRCULARTRANSPARENTFILL:
                ParseRadialTransparentFillRecord(record, XARTransparencyType::CircularGradient, false); break;
            case XARTag::TAG_ELLIPTICALTRANSPARENTFILL:
                ParseRadialTransparentFillRecord(record, XARTransparencyType::EllipticalGradient, true); break;
            case XARTag::TAG_CONICALTRANSPARENTFILL: ParseConicalTransparentFillRecord(record); break;
            case XARTag::TAG_BITMAPTRANSPARENTFILL: ParseBitmapTransparentFillRecord(record); break;
            case XARTag::TAG_FRACTALTRANSPARENTFILL: ParseFractalTransparentFillRecord(record, false); break;
            case XARTag::TAG_NOISETRANSPARENTFILL: ParseFractalTransparentFillRecord(record, true); break;
            case XARTag::TAG_DIAMONDTRANSPARENTFILL: ParseDiamondTransparentFillRecord(record); break;
            case XARTag::TAG_THREECOLTRANSPARENTFILL: ParseThreeFourColTransparentFillRecord(record, false); break;
            case XARTag::TAG_FOURCOLTRANSPARENTFILL: ParseThreeFourColTransparentFillRecord(record, true); break;
            case XARTag::TAG_TRANSPARENTFILL_REPEATING:
            case XARTag::TAG_TRANSPARENTFILL_NONREPEATING:
            case XARTag::TAG_TRANSPARENTFILL_REPEATINGINVERTED:
            case XARTag::TAG_TRANSPARENTFILL_REPEATING_EXTRA:
                // Affects transparency tiling; treated as flat by current renderer
                break;

            // Line attributes
            case XARTag::TAG_LINECOLOUR: ParseLineColourRecord(record); break;
            case XARTag::TAG_LINECOLOUR_NONE:
                currentContext.line.color.a = 0;
                currentContext.line.hasColor = false;
                currentContext.hasLine = false;
                break;
            case XARTag::TAG_LINECOLOUR_BLACK:
                currentContext.line.color = Color(0, 0, 0, 255);
                currentContext.line.hasColor = true;
                currentContext.hasLine = true;
                break;
            case XARTag::TAG_LINECOLOUR_WHITE:
                currentContext.line.color = Color(255, 255, 255, 255);
                currentContext.line.hasColor = true;
                currentContext.hasLine = true;
                break;
            case XARTag::TAG_LINEWIDTH: ParseLineWidthRecord(record); break;
            case XARTag::TAG_STARTCAP: ParseLineCapRecord(record, true); break;
            case XARTag::TAG_ENDCAP: ParseLineCapRecord(record, false); break;
            case XARTag::TAG_JOINSTYLE: ParseLineJoinRecord(record); break;
            case XARTag::TAG_MITRELIMIT: ParseLineMitreLimitRecord(record); break;
            case XARTag::TAG_LINETRANSPARENCY: ParseLineTransparencyRecord(record); break;
            case XARTag::TAG_DASHSTYLE: ParseDashStyleRecord(record); break;
            case XARTag::TAG_DEFINEDASH: ParseDefineDashRecord(record, false); break;
            case XARTag::TAG_DEFINEDASH_SCALED: ParseDefineDashRecord(record, true); break;
            case XARTag::TAG_ARROWHEAD: ParseArrowRecord(record, true); break;
            case XARTag::TAG_ARROWTAIL: ParseArrowRecord(record, false); break;
            case XARTag::TAG_DEFINEARROW: ParseDefineArrowRecord(record); break;
            case XARTag::TAG_WINDINGRULE: ParseWindingRuleRecord(record); break;

            // Text
            case XARTag::TAG_TEXT_STORY_SIMPLE:
            case XARTag::TAG_TEXT_STORY_COMPLEX:
            case XARTag::TAG_TEXT_STORY_SIMPLE_START_LEFT:
            case XARTag::TAG_TEXT_STORY_SIMPLE_START_RIGHT:
            case XARTag::TAG_TEXT_STORY_SIMPLE_END_LEFT:
            case XARTag::TAG_TEXT_STORY_SIMPLE_END_RIGHT:
            case XARTag::TAG_TEXT_STORY_COMPLEX_START_LEFT:
            case XARTag::TAG_TEXT_STORY_COMPLEX_START_RIGHT:
            case XARTag::TAG_TEXT_STORY_COMPLEX_END_LEFT:
            case XARTag::TAG_TEXT_STORY_COMPLEX_END_RIGHT:
                ParseTextStoryRecord(record); break;
            case XARTag::TAG_TEXT_STORY_WORD_WRAP_INFO:
            case XARTag::TAG_TEXT_STORY_INDENT_INFO:
            case XARTag::TAG_TEXT_STORY_HEIGHT_INFO:
            case XARTag::TAG_TEXT_STORY_LINK_INFO:
            case XARTag::TAG_TEXT_STORY_TRANSLATION_INFO:
                break;
            case XARTag::TAG_TEXT_LINE: ParseTextLineRecord(record); break;
            case XARTag::TAG_TEXT_STRING: ParseTextStringRecord(record); break;
            case XARTag::TAG_TEXT_CHAR: ParseTextCharRecord(record); break;
            case XARTag::TAG_TEXT_KERN: ParseTextKernRecord(record); break;
            case XARTag::TAG_TEXT_LINE_INFO: ParseTextLineInfoRecord(record); break;
            case XARTag::TAG_TEXT_EOL:
                textListActive = false;
                if (auto line = std::dynamic_pointer_cast<XARTextLineNode>(CurrentNode())) {
                    line->endsParagraph = true;
                }
                break;
            case XARTag::TAG_TEXT_LIST_BULLET:
            case XARTag::TAG_TEXT_LIST_NUMBERED:
                if (auto line = std::dynamic_pointer_cast<XARTextLineNode>(CurrentNode())) {
                    line->isListItem = true;
                }
                textListActive = true;
                break;
            case XARTag::TAG_TEXT_LIST_SEPARATOR:
                // Field boundary inside a list marker; the layout keys off
                // the marker-to-text transition instead.
                break;
            case XARTag::TAG_TEXT_LEFT_INDENT:
                // A left indent attached to a specific line shifts that
                // line's origin (Designer Pro writes one per line of an
                // indented paragraph block). Story-level indents interact
                // with the ruler/tab model (auto-numbered lists carry them)
                // which the list layout below already approximates, so those
                // stay unapplied.
                // The story-level indent is kept as a text attribute: the
                // converter starts a numbered list's text there.
                if (record.data.size() >= 4) {
                    const uint8_t* d = record.data.data();
                    size_t off = 0;
                    const int32_t indent = ReadInt32(d, off);
                    if (auto line = std::dynamic_pointer_cast<XARTextLineNode>(CurrentNode())) {
                        line->leftIndentMP = indent;
                    } else {
                        currentContext.text.leftIndentMP = indent;
                    }
                }
                break;
            case XARTag::TAG_TEXT_RULER: {
                // The paragraph's tab stops: a UINT16 count, then per stop a
                // kind byte (0 left, 1 right, 2 centre, 3 decimal) and the
                // INT32 position in millipoints. Bits above the kind are
                // taken to announce a decimal-point and a fill character
                // (two bytes each), which are skipped; a record that does not
                // add up keeps the stops read before it.
                std::vector<XARTabStop> stops;
                const uint8_t* d = record.data.data();
                const size_t n = record.data.size();
                size_t off = 0;
                if (n >= 2) {
                    const uint16_t count = ReadUInt16(d, off);
                    for (uint16_t i = 0; i < count && off + 1 <= n; ++i) {
                        const uint8_t kind = ReadByte(d, off);
                        off += 2 * (((kind & 0x04) ? 1 : 0) + ((kind & 0x08) ? 1 : 0));
                        if (off + 4 > n) break;
                        XARTabStop stop;
                        stop.kind = static_cast<XARTabStop::Kind>(kind & 0x03);
                        stop.positionMP = ReadInt32(d, off);
                        stops.push_back(stop);
                    }
                }
                currentContext.text.tabStops = std::move(stops);
                break;
            }
            case XARTag::TAG_TEXT_TAB:
                // Not drawn: the span after it records how many tabs came
                // before it (XARTextStringNode::tabsBefore).
                if (auto line = std::dynamic_pointer_cast<XARTextLineNode>(CurrentNode())) ++line->pendingTabs;
                break;
            case XARTag::TAG_TEXT_CARET:
            case XARTag::TAG_TEXT_STRING_POS:
            case XARTag::TAG_TEXT_FIRST_INDENT:
            case XARTag::TAG_TEXT_RIGHT_INDENT:
            case XARTag::TAG_TEXT_SPACE_BEFORE:
            case XARTag::TAG_TEXT_SPACE_AFTER:
            case XARTag::TAG_TEXT_SPECIAL_HYPHEN:
            case XARTag::TAG_TEXT_SOFT_RETURN:
            case XARTag::TAG_TEXT_EXTRA_FONT_INFO:
            case XARTag::TAG_TEXT_LINESPACE_LEADING:
                // Layout attributes — not rendered by current minimal text path
                break;
            case XARTag::TAG_TEXT_BOLD_ON: currentContext.text.bold = true; break;
            case XARTag::TAG_TEXT_BOLD_OFF: currentContext.text.bold = false; break;
            case XARTag::TAG_TEXT_ITALIC_ON: currentContext.text.italic = true; break;
            case XARTag::TAG_TEXT_ITALIC_OFF: currentContext.text.italic = false; break;
            case XARTag::TAG_TEXT_UNDERLINE_ON: currentContext.text.underline = true; break;
            case XARTag::TAG_TEXT_UNDERLINE_OFF: currentContext.text.underline = false; break;
            case XARTag::TAG_TEXT_SCRIPT_ON:
            case XARTag::TAG_TEXT_SCRIPT_OFF:
            case XARTag::TAG_TEXT_SUPERSCRIPT_ON:
            case XARTag::TAG_TEXT_SUBSCRIPT_ON:
                break;
            case XARTag::TAG_TEXT_FONT_SIZE: ParseTextAttrRecord(record); break;
            case XARTag::TAG_TEXT_FONT_TYPEFACE: ParseTextAttrRecord(record); break;
            case XARTag::TAG_TEXT_TRACKING:
            case XARTag::TAG_TEXT_ASPECT_RATIO:
            case XARTag::TAG_TEXT_BASELINE:
            case XARTag::TAG_TEXT_LINESPACE_RATIO:
            case XARTag::TAG_TEXT_LINESPACE_ABSOLUTE:
                ParseTextAttrRecord(record); break;
            case XARTag::TAG_TEXT_JUSTIFICATION_LEFT:
                currentContext.text.justification = XARTextAttribute::Justification::Left; break;
            case XARTag::TAG_TEXT_JUSTIFICATION_CENTRE:
                currentContext.text.justification = XARTextAttribute::Justification::Centre; break;
            case XARTag::TAG_TEXT_JUSTIFICATION_RIGHT:
                currentContext.text.justification = XARTextAttribute::Justification::Right; break;
            case XARTag::TAG_TEXT_JUSTIFICATION_FULL:
                currentContext.text.justification = XARTextAttribute::Justification::Full; break;
            case XARTag::TAG_FONT_DEF_TRUETYPE:
            case XARTag::TAG_TEXT_EXTRA_TT_FONT_DEF:
                ParseFontDefRecord(record, true); break;
            case XARTag::TAG_FONT_DEF_ATM:
            case XARTag::TAG_TEXT_EXTRA_ATM_FONT_DEF:
                ParseFontDefRecord(record, false); break;

            // Per-object user data
            case XARTag::TAG_USERVALUE: ParseUserValueRecord(record); break;

            // Effects
            case XARTag::TAG_SHADOWCONTROLLER: ParseShadowRecord(record); break;
            case XARTag::TAG_SHADOW:
                // The shadow atom inside the controller; the silhouette is
                // derived from the shadowed siblings. The atom's body ends
                // with the shadow darkness as a double (0..1) — Xara's own
                // PDF export composites the shadow at exactly this opacity
                // (verified against a Designer Pro X19 export: darkness
                // 0.251 → 25% black), overriding the controller record's
                // coarse percentage field.
                if (record.data.size() >= 24) {
                    if (auto sh = std::dynamic_pointer_cast<XARShadowNode>(CurrentNode())) {
                        double darkness = 0.0;
                        std::memcpy(&darkness,
                                    record.data.data() + record.data.size() - 8, 8);
                        if (darkness > 0.0 && darkness <= 1.0) {
                            sh->shadowColor.a =
                                    static_cast<uint8_t>(std::lround(darkness * 255.0));
                        }
                    }
                }
                break;
            case XARTag::TAG_BEVEL: ParseBevelRecord(record); break;
            case XARTag::TAG_BEVATTR_INDENT:
            case XARTag::TAG_BEVATTR_LIGHTANGLE:
            case XARTag::TAG_BEVATTR_CONTRAST:
            case XARTag::TAG_BEVATTR_TYPE:
                // Deprecated bevel sub-attributes; the controller carries them.
                break;
            case XARTag::TAG_BEVELINK: AttachNode(std::make_shared<XARMarkerNode>(XARNodeType::BevelInk)); break;
            case XARTag::TAG_CONTOURCONTROLLER: ParseContourRecord(record); break;
            case XARTag::TAG_CONTOUR: {
                auto marker = std::make_shared<XARMarkerNode>(XARNodeType::ContourSteps);
                ApplyCurrentAttributesTo(marker);   // the contour's own fill
                AttachNode(marker);
                break;
            }
            case XARTag::TAG_BLEND: ParseBlendRecord(record); break;
            case XARTag::TAG_BLENDPROFILES: ParseBlendProfilesRecord(record); break;
            case XARTag::TAG_BLENDER: ParseBlenderRecord(record); break;
            case XARTag::TAG_BLENDERADDITIONAL: ParseBlenderAdditionalRecord(record); break;
            case XARTag::TAG_BLENDER_CURVEPROP:
            case XARTag::TAG_BLENDER_CURVEANGLES:
            case XARTag::TAG_NODEBLENDPATH_FILLED:
            case XARTag::TAG_BLEND_PATH:
                break;
            case XARTag::TAG_MOULD_ENVELOPE: ParseMouldRecord(record, false); break;
            case XARTag::TAG_MOULD_PERSPECTIVE: ParseMouldRecord(record, true); break;
            case XARTag::TAG_MOULD_PATH: ParseMouldPathRecord(record); break;
            case XARTag::TAG_MOULD_BOUNDS: ParseMouldBoundsRecord(record); break;
            case XARTag::TAG_MOULD_GROUP: ParseMouldGroupRecord(record); break;
            case XARTag::TAG_CLIPVIEWCONTROLLER: ParseClipViewRecord(record); break;
            case XARTag::TAG_CLIPVIEW: AttachNode(std::make_shared<XARMarkerNode>(XARNodeType::ClipViewMarker)); break;
            case XARTag::TAG_CLIPVIEW_PATH:
                break;
            case XARTag::TAG_FEATHER:
            case XARTag::TAG_FEATHER_EFFECT:
                ParseFeatherRecord(record); break;
            case XARTag::TAG_LIVE_EFFECT:
            case XARTag::TAG_LOCKED_EFFECT:
                ParseLiveEffectRecord(record); break;

            // Brushes (parse but render falls back to plain stroke via line attrs)
            case XARTag::TAG_BRUSHATTR:
            case XARTag::TAG_BRUSHDEFINITION:
            case XARTag::TAG_BRUSHDATA:
            case XARTag::TAG_MOREBRUSHDATA:
            case XARTag::TAG_MOREBRUSHATTR:
            case XARTag::TAG_EVENMOREBRUSHDATA:
            case XARTag::TAG_EVENMOREBRUSHATTR:
            case XARTag::TAG_TIMESTAMPBRUSHDATA:
            case XARTag::TAG_BRUSHPRESSUREINFO:
            case XARTag::TAG_BRUSHPRESSUREDATA:
            case XARTag::TAG_BRUSHATTRPRESSUREINFO:
            case XARTag::TAG_BRUSHCOLOURDATA:
            case XARTag::TAG_BRUSHPRESSURESAMPLEDATA:
            case XARTag::TAG_BRUSHTIMESAMPLEDATA:
            case XARTag::TAG_BRUSHATTRFILLFLAGS:
            case XARTag::TAG_BRUSHTRANSPINFO:
            case XARTag::TAG_BRUSHATTRTRANSPINFO:
                break;

            // Misc / skip
            case XARTag::TAG_OBJECTBOUNDS: ParseObjectBoundsRecord(record); break;
            case XARTag::TAG_COMPOUNDRENDER:
            case XARTag::TAG_CURRENTATTRIBUTES:
            case XARTag::TAG_CURRENTATTRIBUTEBOUNDS:
            case XARTag::TAG_CURRENTATTRIBUTES_PHASE2:
            case XARTag::TAG_PRINTERSETTINGS:
            case XARTag::TAG_PRINTERSETTINGS_PHASE2:
            case XARTag::TAG_IMAGESETTING:
            case XARTag::TAG_COLOURPLATE:
            case XARTag::TAG_PRINTMARKDEFAULT:
            case XARTag::TAG_OVERPRINTLINEON:
            case XARTag::TAG_OVERPRINTLINEOFF:
            case XARTag::TAG_OVERPRINTFILLON:
            case XARTag::TAG_OVERPRINTFILLOFF:
            case XARTag::TAG_PRINTONALLPLATESON:
            case XARTag::TAG_PRINTONALLPLATESOFF:
            case XARTag::TAG_EXPORT_HINT:
            case XARTag::TAG_WEBADDRESS:
            case XARTag::TAG_WEBADDRESS_BOUNDINGBOX:
            case XARTag::TAG_WIZOP:
            case XARTag::TAG_WIZOP_STYLE:
            case XARTag::TAG_WIZOP_STYLEREF:
            case XARTag::TAG_SETSENTINEL:
            case XARTag::TAG_SETPROPERTY:
            case XARTag::TAG_BARPROPERTY:
            case XARTag::TAG_DUPLICATIONOFFSET:
            case XARTag::TAG_VARIABLEWIDTHFUNC:
            case XARTag::TAG_VARIABLEWIDTHTABLE:
            case XARTag::TAG_STROKETYPE:
            case XARTag::TAG_STROKEDEFINITION:
            case XARTag::TAG_STROKEAIRBRUSH:
                break;

            // Xara Designer's 3D extrude (see XARExtrudeNode).
            case XARTag::TAG_EXTRUDE: {
                auto ex = std::make_shared<XARExtrudeNode>();
                ApplyCurrentAttributesTo(ex);
                if (record.data.size() >= 24) {
                    size_t off = 0;
                    ex->transform = ReadMatrix(record.data.data(), off);
                }
                ex->spreadMargin = spreadMarginMP;
                AttachNode(ex);
                break;
            }
            case XARTag::TAG_EXTRUDE_SOURCE: {
                auto g = std::make_shared<XARGroupNode>();
                AttachNode(g);
                break;
            }
            case XARTag::TAG_EXTRUDE_FLAGS:
            case XARTag::TAG_EXTRUDE_ROTATE_X:
            case XARTag::TAG_EXTRUDE_ROTATE_Y:
            case XARTag::TAG_EXTRUDE_ROTATE_Z:
            case XARTag::TAG_EXTRUDE_DEPTH: {
                auto ex = std::dynamic_pointer_cast<XARExtrudeNode>(CurrentNode());
                if (!ex || record.data.size() < 4) {
                    diagnostics.unhandledTags[static_cast<uint32_t>(record.tag)]++;
                    break;
                }
                size_t off = 0;
                const int32_t v = ReadInt32(record.data.data(), off);
                if (record.tag == XARTag::TAG_EXTRUDE_ROTATE_X) ex->rotateX = v;
                else if (record.tag == XARTag::TAG_EXTRUDE_ROTATE_Y) ex->rotateY = v;
                else if (record.tag == XARTag::TAG_EXTRUDE_ROTATE_Z) ex->rotateZ = v;
                else if (record.tag == XARTag::TAG_EXTRUDE_DEPTH) ex->depth = v;
                break;
            }

            default:
                // Unknown / not yet implemented; consumed safely but counted,
                // so a file that leans on a record type this parser skips can
                // be triaged (see GetDiagnostics / Tests/XARProbeTest.cpp).
                diagnostics.unhandledTags[static_cast<uint32_t>(record.tag)]++;
                // Its children, if it has any, are not the previous object's:
                // the next TAG_DOWN used to descend into whatever was drawn
                // before it (Designer's 3D extrude put its shape inside the
                // mould ahead of it). An atomic record - one the file lists
                // in TAG_ATOMICTAGS - owns its children, which mean nothing
                // drawn on their own, so they go under a node no renderer
                // draws; they are still read, because definitions among
                // them (a paragraph style's font and colours) are referred
                // to from outside. Any other unknown record leaves its
                // children in the scope it is in, as the specification says.
                if (std::find(atomicTags.begin(), atomicTags.end(),
                              static_cast<uint32_t>(record.tag)) != atomicTags.end()) {
                    AttachNode(std::make_shared<XARMarkerNode>(XARNodeType::Skipped));
                    diagnostics.atomicRecordsHidden++;
                } else {
                    lastNode.reset();
                }
                break;
        }

        // An object's attribute records arrive as its children (object,
        // TAG_DOWN, attributes, TAG_UP) — after they run, the object owning
        // the current scope re-snapshots the running context so those
        // attributes actually land on it. Re-snapshotting a container or
        // after a no-op record is harmless: the snapshot equals the scope's
        // context either way.
        if (!nodeStack.empty()) {
            ApplyCurrentAttributesTo(nodeStack.top());
        }
    }

// ===== HEADER PARSING =====

    void XARDocument::ParseFileHeaderRecord(const XARRecord& record) {
        if (record.data.size() < 15) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        char ft[4] = {0};
        ft[0] = static_cast<char>(ReadByte(d, off));
        ft[1] = static_cast<char>(ReadByte(d, off));
        ft[2] = static_cast<char>(ReadByte(d, off));
        fileType = ft;
        fileSizeHint = ReadUInt32(d, off);
        ReadUInt32(d, off);                 // WebLink (always 0)
        refinementFlags = ReadUInt32(d, off);
        producer = ReadASCIIString(d, off, record.data.size() - off);
        producerVersion = ReadASCIIString(d, off, record.data.size() - off);
        producerBuild = ReadASCIIString(d, off, record.data.size() - off);
    }

// ===== DOCUMENT STRUCTURE =====

    void XARDocument::ParseSpreadRecord(const XARRecord&) {
        auto spread = std::make_shared<XARSpreadNode>();
        AttachNode(spread);
        spreadNodes.push_back(spread);
    }

    void XARDocument::ParseSpreadInfoRecord(const XARRecord& record) {
        if (record.data.size() < 17) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        spreadWidthMP = ReadInt32(d, off);
        spreadHeightMP = ReadInt32(d, off);
        int32_t margin = ReadInt32(d, off);
        int32_t bleed = ReadInt32(d, off);
        spreadMarginMP = margin;
        uint8_t flags = ReadByte(d, off);
        haveSpreadInfo = true;
        if (auto sp = std::dynamic_pointer_cast<XARSpreadNode>(CurrentNode())) {
            sp->width = spreadWidthMP;
            sp->height = spreadHeightMP;
            sp->margin = margin;
            sp->bleed = bleed;
            sp->flags = flags;
        }
    }

    void XARDocument::ParseLayerRecord(const XARRecord&) {
        AttachNode(std::make_shared<XARLayerNode>());
    }

    void XARDocument::ParseLayerDetailsRecord(const XARRecord& record, bool isGuide) {
        if (record.data.empty()) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        uint8_t flags = ReadByte(d, off);
        std::string name = ReadUTF16String(d, off, record.data.size() - off);
        if (auto layer = std::dynamic_pointer_cast<XARLayerNode>(CurrentNode())) {
            layer->visible = (flags & 0x1) != 0;
            layer->locked = (flags & 0x2) != 0;
            layer->printable = (flags & 0x4) != 0;
            layer->name = name;
            layer->isGuide = isGuide;
        }
    }

    void XARDocument::ParsePageRecord(const XARRecord& record) {
        auto page = std::make_shared<XARPageNode>();
        if (record.data.size() >= 20) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            page->bottomLeft = ReadCoord(d, off);
            page->topRight = ReadCoord(d, off);
            page->colourRef = ReadInt32(d, off);
        }
        // If we don't have spread info yet, derive size from page coords
        if (!haveSpreadInfo) {
            // In 64 bits and clamped: a crafted page's corners can lie
            // further apart than an int32 holds.
            auto span = [](int32_t from, int32_t to) {
                const int64_t d = int64_t(to) - int64_t(from);
                return static_cast<int32_t>(std::clamp<int64_t>(d, INT32_MIN, INT32_MAX));
            };
            spreadWidthMP = span(page->bottomLeft.x, page->topRight.x);
            spreadHeightMP = span(page->bottomLeft.y, page->topRight.y);
            haveSpreadInfo = true;
            if (auto sp = std::dynamic_pointer_cast<XARSpreadNode>(CurrentNode())) {
                sp->width = spreadWidthMP;
                sp->height = spreadHeightMP;
            }
        }
        AttachNode(page);
    }

    void XARDocument::ParseViewportRecord(const XARRecord& record) {
        if (record.data.size() < 16) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        Point2Di bl = ReadCoord(d, off);
        Point2Di tr = ReadCoord(d, off);
        viewport.x = static_cast<float>(bl.x) * XARConstants::MILLIPOINTS_TO_PIXELS;
        viewport.y = static_cast<float>(bl.y) * XARConstants::MILLIPOINTS_TO_PIXELS;
        viewport.width = (static_cast<float>(tr.x) - static_cast<float>(bl.x)) * XARConstants::MILLIPOINTS_TO_PIXELS;
        viewport.height = (static_cast<float>(tr.y) - static_cast<float>(bl.y)) * XARConstants::MILLIPOINTS_TO_PIXELS;
        haveViewport = true;
    }

// ===== PATHS =====

    void XARDocument::ParsePathRecord(const XARRecord& record, bool filled, bool stroked, bool relative) {
        if (record.data.empty()) return;
        auto path = std::make_shared<XARPathNode>();
        ApplyCurrentAttributesTo(path);
        path->isFilled = filled;
        path->isStroked = stroked;
        ParsePathInto(record, relative, *path);
        pathsBySequence[currentSequenceNumber] = path;
        RegisterRenderableNode(path);
    }

    void XARDocument::ParsePathInto(const XARRecord& record, bool relative, XARPathNode& pathRef) {
        XARPathNode* path = &pathRef;
        if (record.data.empty()) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();

        if (relative) {
            // Relative format: <verb><coord>+ where each entry is 9 bytes.
            // Coordinates are byte-interleaved MSB-first (X = b0,b2,b4,b6;
            // Y = b1,b3,b5,b7). The first coordinate is absolute; every
            // following one stores the REVERSE delta (previous minus current),
            // so decoding subtracts. Verified against the renderings embedded
            // in Xara Designer Pro X19 files (see PR #317): adding instead of
            // subtracting keeps each subpath's shape but scatters the pieces.
            Point2Di last(0, 0);
            bool firstCoord = true;
            while (off + 9 <= total) {
                uint8_t verb = ReadByte(d, off);
                Point2Di p = ReadRelativeCoord(d, off, last, firstCoord);
                firstCoord = false;
                uint8_t base = verb & 0x06;
                bool close = (verb & 0x01) != 0;
                if (base == 0x06) {
                    XARPathCommand mv(XARPathVerb::MoveTo);
                    mv.points.push_back(p);
                    path->commands.push_back(std::move(mv));
                } else if (base == 0x02) {
                    XARPathCommand ln(XARPathVerb::LineTo);
                    ln.points.push_back(p);
                    path->commands.push_back(std::move(ln));
                    if (close) path->commands.push_back(XARPathCommand(XARPathVerb::ClosePath));
                } else if (base == 0x04) {
                    // Read 2 more coords for the bezier
                    if (off + 9 + 9 > total) break;
                    uint8_t v2 = ReadByte(d, off);
                    Point2Di c2 = ReadRelativeCoord(d, off, last, false);
                    uint8_t v3 = ReadByte(d, off);
                    Point2Di e = ReadRelativeCoord(d, off, last, false);
                    XARPathCommand bz(XARPathVerb::BezierTo);
                    bz.points.push_back(p);
                    bz.points.push_back(c2);
                    bz.points.push_back(e);
                    path->commands.push_back(std::move(bz));
                    if ((v3 & 0x01) || close) path->commands.push_back(XARPathCommand(XARPathVerb::ClosePath));
                    (void)v2;
                }
            }
        } else {
            // Absolute format: numCoords:UINT32, verbs[numCoords], coords[numCoords].
            // Xara writes the coordinates straight after the verbs; this
            // parser used to skip to a 4-byte boundary first, and so read a
            // perspective mould's 5-verb outline 3 bytes off (garbage
            // corners, the moulded stripes of a MAGIX Designer 16 file
            // drawn flat or not at all). The framework's own writer padded
            // the same way until 2026-12, so a record whose size says it
            // was padded is still read with the padding.
            if (off + 4 > total) return;
            int32_t numCoords = ReadInt32(d, off);
            if (numCoords <= 0 || off + static_cast<size_t>(numCoords) > total) return;
            std::vector<uint8_t> verbs(numCoords);
            for (int32_t i = 0; i < numCoords; ++i) verbs[i] = ReadByte(d, off);
            const size_t coordBytes = static_cast<size_t>(numCoords) * 8;
            const size_t padded = (off + 3) & ~static_cast<size_t>(3);
            if (off + coordBytes != total && padded + coordBytes == total) off = padded;
            // Read coords
            std::vector<Point2Di> coords(numCoords);
            for (int32_t i = 0; i < numCoords; ++i) {
                if (off + 8 > total) { coords.resize(i); break; }
                coords[i] = ReadCoord(d, off);
            }

            int i = 0;
            int n = static_cast<int>(coords.size());
            while (i < n) {
                uint8_t verb = verbs[i];
                uint8_t base = verb & 0x06;
                bool close = (verb & 0x01) != 0;
                if (base == 0x06) {
                    XARPathCommand mv(XARPathVerb::MoveTo);
                    mv.points.push_back(coords[i]);
                    path->commands.push_back(std::move(mv));
                    ++i;
                } else if (base == 0x02) {
                    XARPathCommand ln(XARPathVerb::LineTo);
                    ln.points.push_back(coords[i]);
                    path->commands.push_back(std::move(ln));
                    if (close) path->commands.push_back(XARPathCommand(XARPathVerb::ClosePath));
                    ++i;
                } else if (base == 0x04) {
                    if (i + 2 >= n) break;
                    XARPathCommand bz(XARPathVerb::BezierTo);
                    bz.points.push_back(coords[i]);
                    bz.points.push_back(coords[i + 1]);
                    bz.points.push_back(coords[i + 2]);
                    path->commands.push_back(std::move(bz));
                    bool closeOn = ((verbs[i + 2] & 0x01) != 0) || close;
                    if (closeOn) path->commands.push_back(XARPathCommand(XARPathVerb::ClosePath));
                    i += 3;
                } else {
                    ++i; // unknown verb; skip
                }
            }
        }
    }

    void XARDocument::ParsePathFlagsRecord(const XARRecord&) {
        // Per-point edit flags; not needed for rendering.
    }

    void XARDocument::ParsePathRefTransformRecord(const XARRecord& record) {
        if (record.data.size() < 28) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        int32_t pathRef = ReadInt32(d, off);
        // FIXED16: 32-bit fixed-point with 16 fractional bits
        auto readFixed16 = [&](size_t& o) -> double {
            int32_t v = ReadInt32(d, o);
            return static_cast<double>(v) / 65536.0;
        };
        XARMatrix m;
        m.a = readFixed16(off);
        m.b = readFixed16(off);
        m.c = readFixed16(off);
        m.d = readFixed16(off);
        m.e = static_cast<double>(ReadInt32(d, off));
        m.f = static_cast<double>(ReadInt32(d, off));

        auto it = pathsBySequence.find(pathRef);
        if (it == pathsBySequence.end()) return;
        auto src = it->second;

        // Clone path with transformed coords
        auto clone = std::make_shared<XARPathNode>();
        ApplyCurrentAttributesTo(clone);
        clone->isFilled = src->isFilled;
        clone->isStroked = src->isStroked;
        for (const auto& cmd : src->commands) {
            XARPathCommand nc(cmd.verb);
            for (const auto& p : cmd.points) {
                nc.points.push_back(m.Transform(p));
            }
            clone->commands.push_back(std::move(nc));
        }
        RegisterRenderableNode(clone);
    }

// ===== QUICKSHAPES =====

    void XARDocument::ParseRectangleRecord(const XARRecord& record) {
        auto rect = std::make_shared<XARRectangleNode>();
        ApplyCurrentAttributesTo(rect);
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();

        bool isSimple =
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE ||
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_REFORMED ||
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_STELLATED ||
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_STELLATED_REFORMED ||
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED ||
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED_REFORMED ||
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED_STELLATED ||
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED_STELLATED_REFORMED;

        bool isRounded =
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED ||
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED_REFORMED ||
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED_STELLATED ||
            record.tag == XARTag::TAG_RECTANGLE_SIMPLE_ROUNDED_STELLATED_REFORMED ||
            record.tag == XARTag::TAG_RECTANGLE_COMPLEX_ROUNDED ||
            record.tag == XARTag::TAG_RECTANGLE_COMPLEX_ROUNDED_REFORMED ||
            record.tag == XARTag::TAG_RECTANGLE_COMPLEX_ROUNDED_STELLATED ||
            record.tag == XARTag::TAG_RECTANGLE_COMPLEX_ROUNDED_STELLATED_REFORMED;

        rect->isSimple = isSimple;
        rect->isRounded = isRounded;

        if (isSimple) {
            // Simple: Centre + MajorAxis + MinorAxis (24 bytes), opt cornerRadius (4 bytes)
            if (off + 24 <= total) {
                rect->centre = ReadCoord(d, off);
                rect->majorAxis = ReadCoord(d, off);
                rect->minorAxis = ReadCoord(d, off);
                if (isRounded && off + 4 <= total) {
                    rect->cornerRadius = ReadInt32(d, off);
                }
            }
        } else {
            // Complex: Centre + Matrix(48) + halfWidth + halfHeight + opt cornerRadius
            if (off + 8 <= total) rect->centre = ReadCoord(d, off);
            if (off + 24 <= total) rect->transform = ReadMatrix(d, off);
            if (off + 8 <= total) {
                rect->halfWidth = ReadInt32(d, off);
                rect->halfHeight = ReadInt32(d, off);
            }
            if (isRounded && off + 4 <= total) {
                rect->cornerRadius = ReadInt32(d, off);
            }
            // Use halfWidth/halfHeight for axis vectors
            rect->majorAxis = Point2Di(rect->halfWidth, 0);
            rect->minorAxis = Point2Di(0, rect->halfHeight);
        }
        RegisterRenderableNode(rect);
    }

    void XARDocument::ParseEllipseRecord(const XARRecord& record) {
        auto ell = std::make_shared<XAREllipseNode>();
        ApplyCurrentAttributesTo(ell);
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();

        if (record.tag == XARTag::TAG_ELLIPSE_SIMPLE) {
            ell->isSimple = true;
            if (off + 24 <= total) {
                ell->centre = ReadCoord(d, off);
                ell->majorAxis = ReadCoord(d, off);
                ell->minorAxis = ReadCoord(d, off);
            }
        } else {
            ell->isSimple = false;
            if (off + 8 <= total) ell->centre = ReadCoord(d, off);
            if (off + 24 <= total) ell->transform = ReadMatrix(d, off);
            int32_t hMajor = 0, hMinor = 0;
            if (off + 8 <= total) {
                hMajor = ReadInt32(d, off);
                hMinor = ReadInt32(d, off);
            }
            ell->majorAxis = Point2Di(hMajor, 0);
            ell->minorAxis = Point2Di(0, hMinor);
        }
        RegisterRenderableNode(ell);
    }

    void XARDocument::ParsePolygonRecord(const XARRecord& record) {
        auto poly = std::make_shared<XARPolygonNode>();
        ApplyCurrentAttributesTo(poly);
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();

        bool stellated =
            record.tag == XARTag::TAG_POLYGON_COMPLEX_STELLATED ||
            record.tag == XARTag::TAG_POLYGON_COMPLEX_STELLATED_REFORMED ||
            record.tag == XARTag::TAG_POLYGON_COMPLEX_ROUNDED_STELLATED ||
            record.tag == XARTag::TAG_POLYGON_COMPLEX_ROUNDED_STELLATED_REFORMED;
        bool rounded =
            record.tag == XARTag::TAG_POLYGON_COMPLEX_ROUNDED ||
            record.tag == XARTag::TAG_POLYGON_COMPLEX_ROUNDED_REFORMED ||
            record.tag == XARTag::TAG_POLYGON_COMPLEX_ROUNDED_STELLATED ||
            record.tag == XARTag::TAG_POLYGON_COMPLEX_ROUNDED_STELLATED_REFORMED;
        poly->isStellated = stellated;
        poly->isRounded = rounded;

        if (off + 4 <= total) poly->numSides = ReadInt32(d, off);
        if (off + 8 <= total) poly->centre = ReadCoord(d, off);
        if (off + 24 <= total) poly->transform = ReadMatrix(d, off);
        int32_t hMajor = 0, hMinor = 0;
        if (off + 8 <= total) {
            hMajor = ReadInt32(d, off);
            hMinor = ReadInt32(d, off);
        }
        poly->majorAxis = Point2Di(hMajor, 0);
        poly->minorAxis = Point2Di(0, hMinor);
        if (rounded && off + 4 <= total) {
            int32_t cv = ReadInt32(d, off);
            poly->curvature = static_cast<float>(cv) / 65536.0f;
        }
        if (stellated && off + 8 <= total) {
            int32_t sr = ReadInt32(d, off);
            int32_t so = ReadInt32(d, off);
            poly->stellationRadius = static_cast<float>(sr) / 65536.0f;
            poly->stellationOffset = static_cast<float>(so) / 65536.0f;
        }
        RegisterRenderableNode(poly);
    }

    void XARDocument::ParseRegularShapeRecord(const XARRecord& record, bool phase1) {
        // Layout per Xara LX's RegularShapeRecordHandler (rechrshp.cpp):
        //   BYTE flags; UINT16 numSides; [COORD centre — phase 1 only];
        //   COORD majorAxis; COORD minorAxis; MATRIX transform;
        //   DOUBLE stellRadius, stellOffset, curvature1, curvature2;
        //   PATH edge1, edge2 (reformed edges — not rendered yet).
        // The axes point from the centre to the middles of two adjacent
        // edges, so a 4-sided shape with axis-aligned axes is an
        // axis-aligned rectangle.
        auto poly = std::make_shared<XARPolygonNode>();
        ApplyCurrentAttributesTo(poly);
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        if (off + 3 > total) { RegisterRenderableNode(poly); return; }

        uint8_t flags = ReadByte(d, off);
        poly->isCircular = (flags & 0x01) != 0;
        poly->isStellated = (flags & 0x02) != 0;
        poly->isRounded = (flags & 0x04) != 0;
        poly->numSides = ReadUInt16(d, off);

        if (phase1 && off + 8 <= total) poly->centre = ReadCoord(d, off);
        if (off + 8 <= total) poly->majorAxis = ReadCoord(d, off);
        if (off + 8 <= total) poly->minorAxis = ReadCoord(d, off);
        if (off + 24 <= total) poly->transform = ReadMatrix(d, off);
        if (off + 16 <= total) {
            poly->stellationRadius = static_cast<float>(ReadDouble(d, off));
            poly->stellationOffset = static_cast<float>(ReadDouble(d, off));
        }
        if (off + 16 <= total) {
            poly->curvature = static_cast<float>(ReadDouble(d, off));
            ReadDouble(d, off);   // secondary curvature — unused
        }
        // Edge paths (reformed shapes) follow; not consumed.
        RegisterRenderableNode(poly);
    }

// ===== GROUPS / EFFECTS =====

    void XARDocument::ParseGroupRecord(const XARRecord&) {
        auto g = std::make_shared<XARGroupNode>();
        ApplyCurrentAttributesTo(g);
        AttachNode(g);
    }

    // TAG_SHADOWCONTROLLER: the group holding a shadowed object. Layout
    // (verified against MAGIX Designer 16 output): BYTE type, INT32 penumbra
    // width (mp), INT32 offsetX (mp), INT32 offsetY (mp), INT32 wall angle
    // (microradians), INT32 darkness (percent), then scale/height fields.
    void XARDocument::ParseShadowRecord(const XARRecord& record) {
        auto sh = std::make_shared<XARShadowNode>();
        const uint8_t* d = record.data.data();
        size_t off = 0;
        if (record.data.size() >= 21) {
            sh->shadowType = ReadByte(d, off);
            sh->blurRadius = ReadInt32(d, off);
            sh->offsetX = ReadInt32(d, off);
            sh->offsetY = ReadInt32(d, off);
            ReadInt32(d, off);                                  // wall angle
            int32_t darkness = ReadInt32(d, off);
            if (darkness < 0) darkness = 0;
            if (darkness > 100) darkness = 100;
            sh->shadowColor = Color(0, 0, 0,
                    static_cast<uint8_t>(255 * darkness / 100));
        }
        AttachNode(sh);
    }

    void XARDocument::ParseBevelRecord(const XARRecord& record) {
        auto b = std::make_shared<XARBevelNode>();
        if (record.data.size() >= 24) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            b->bevelType = ReadInt32(d, off);
            b->indent = ReadInt32(d, off);
            b->lightAngle = ReadInt32(d, off);
            b->outer = ReadInt32(d, off) != 0;
            b->contrast = ReadInt32(d, off);
            b->tilt = ReadInt32(d, off);
        }
        AttachNode(b);
    }

    void XARDocument::ParseContourRecord(const XARRecord& record) {
        auto c = std::make_shared<XARContourNode>();
        if (record.data.size() >= 9) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            c->steps = ReadInt32(d, off);
            c->width = ReadInt32(d, off);
            const uint8_t type = ReadByte(d, off);
            c->colourBlend = type & 0x7F;
            c->insetPath = (type & 0x80) != 0;
            if (record.data.size() >= 41) {
                c->objectBias = ReadDouble(d, off);
                c->objectGain = ReadDouble(d, off);
                c->attributeBias = ReadDouble(d, off);
                c->attributeGain = ReadDouble(d, off);
            }
        }
        AttachNode(c);
    }

    void XARDocument::ParseBlendProfilesRecord(const XARRecord& record) {
        if (record.data.size() < 48) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        for (double& p : pendingBlendProfiles) p = ReadDouble(d, off);
        havePendingBlendProfiles = true;
    }

    void XARDocument::ParseBlendRecord(const XARRecord& record) {
        auto b = std::make_shared<XARBlendNode>();
        if (record.data.size() >= 3) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            b->numSteps = ReadUInt16(d, off);
            const uint8_t flags = ReadByte(d, off);
            b->oneToOne = (flags & 1) != 0;
            b->antialiased = (flags & 2) != 0;
            b->tangential = (flags & 4) != 0;
            b->colourEffect = static_cast<uint8_t>((flags & 0xF0) >> 4);
        }
        if (havePendingBlendProfiles) {
            for (int i = 0; i < 6; ++i) b->profiles[i] = pendingBlendProfiles[i];
            havePendingBlendProfiles = false;
        }
        AttachNode(b);
    }

    void XARDocument::ParseBlenderRecord(const XARRecord& record) {
        auto b = std::make_shared<XARBlenderNode>();
        if (record.data.size() >= 8) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            b->pathIndexStart = ReadInt32(d, off);
            b->pathIndexEnd = ReadInt32(d, off);
        }
        AttachNode(b);
    }

    void XARDocument::ParseBlenderAdditionalRecord(const XARRecord& record) {
        // An attribute in the blender's scope.
        auto node = std::dynamic_pointer_cast<XARBlenderNode>(CurrentNode());
        if (!node || record.data.size() < 17) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        node->blendedOnCurve = ReadInt32(d, off);
        node->blendPathIndex = ReadInt32(d, off);
        node->objIndexStart = ReadInt32(d, off);
        node->objIndexEnd = ReadInt32(d, off);
        node->reversed = (ReadByte(d, off) & 1) != 0;
    }

    void XARDocument::ParseMouldRecord(const XARRecord& record, bool perspective) {
        auto m = std::make_shared<XARMouldNode>();
        m->isPerspective = perspective;
        if (record.data.size() >= 4) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            m->threshold = ReadInt32(d, off);
        }
        AttachNode(m);
    }

    void XARDocument::ParseMouldPathRecord(const XARRecord& record) {
        auto p = std::make_shared<XARMouldPathNode>();
        ParsePathInto(record, false, *p);
        AttachNode(p);
    }

    void XARDocument::ParseMouldBoundsRecord(const XARRecord& record) {
        if (record.data.size() < 16) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        pendingMouldLo = ReadCoord(d, off);
        pendingMouldHi = ReadCoord(d, off);
        havePendingMouldBounds = true;
    }

    void XARDocument::ParseMouldGroupRecord(const XARRecord&) {
        auto g = std::make_shared<XARMouldGroupNode>();
        if (havePendingMouldBounds) {
            g->boundsLo = pendingMouldLo;
            g->boundsHi = pendingMouldHi;
            g->hasBounds = true;
            havePendingMouldBounds = false;
        }
        AttachNode(g);
    }

    void XARDocument::ParseClipViewRecord(const XARRecord&) {
        AttachNode(std::make_shared<XARClipViewNode>());
    }

    void XARDocument::ParseFeatherRecord(const XARRecord& record) {
        auto f = std::make_shared<XARFeatherNode>();
        if (record.data.size() >= 4) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            f->featherRadius = ReadInt32(d, off);
        }
        AttachNode(f);
    }

    // TAG_USERVALUE: STRING key, STRING value (UTF-16, each terminated),
    // an attribute of the object whose scope it sits in. Verified against
    // Designer output ("SmartGroup\\Id" = "1" in the repo's samples).
    void XARDocument::ParseUserValueRecord(const XARRecord& record) {
        if (record.data.size() < 4) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        std::string key = ReadUTF16String(d, off, record.data.size() - off);
        std::string value = off < record.data.size() ? ReadUTF16String(d, off, record.data.size() - off) : std::string();
        if (auto node = CurrentNode()) node->userValues[key] = value;
    }

    void XARDocument::ParseLiveEffectRecord(const XARRecord& record) {
        (void)record;
        AttachNode(std::make_shared<XARLiveEffectNode>());
    }

    void XARDocument::ParseBrushRecord(const XARRecord&) {
        AttachNode(std::make_shared<XARBrushNode>());
    }

// ===== TEXT =====

    void XARDocument::ParseTextStoryRecord(const XARRecord& record) {
        textListActive = false;
        storyLineOffsetMP = 0;
        auto story = std::make_shared<XARTextStoryNode>();
        ApplyCurrentAttributesTo(story);
        // A simple story starts with its position; a complex one (turned,
        // scaled or skewed) starts with its matrix instead, whose e,f carry
        // the position. Either is followed by Xara's 4-byte autokern flag.
        const XARTag tag = record.tag;
        const bool complex = tag == XARTag::TAG_TEXT_STORY_COMPLEX ||
                             tag == XARTag::TAG_TEXT_STORY_COMPLEX_START_LEFT ||
                             tag == XARTag::TAG_TEXT_STORY_COMPLEX_START_RIGHT ||
                             tag == XARTag::TAG_TEXT_STORY_COMPLEX_END_LEFT ||
                             tag == XARTag::TAG_TEXT_STORY_COMPLEX_END_RIGHT;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        if (complex && record.data.size() >= 24) {
            story->position = Point2Di(0, 0);
            story->transform = ReadMatrix(d, off);
            story->hasTransform = true;
        } else if (record.data.size() >= 8) {
            story->position = ReadCoord(d, off);
        }
        AttachNode(story);
    }

    void XARDocument::ParseTextLineRecord(const XARRecord&) {
        auto line = std::make_shared<XARTextLineNode>();
        ApplyCurrentAttributesTo(line);
        // Step successive lines of a story down one leading each.
        int existing = 0;
        for (const auto& sibling : CurrentNode()->children) {
            if (sibling->type == XARNodeType::TextLine) ++existing;
        }
        line->lineIndex = existing;
        // A line opened while a list item's paragraph is still running (no
        // TAG_TEXT_EOL yet) wraps that item: it starts at the hanging indent.
        line->hangingIndent = textListActive;
        AttachNode(line);
    }

    void XARDocument::ParseTextStringRecord(const XARRecord& record) {
        auto str = std::make_shared<XARTextStringNode>();
        ApplyCurrentAttributesTo(str);
        if (!record.data.empty()) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            str->text = ReadUTF16String(d, off, record.data.size());
        }
        TakePendingTabs(*str);
        AttachNode(str);
    }

    void XARDocument::ParseTextCharRecord(const XARRecord& record) {
        // A single UTF-16 code unit as its own object — used for characters
        // whose attributes differ from their neighbours (dingbats, the big
        // numerals in the samples). Modelled as a one-character string.
        if (record.data.size() < 2) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        uint16_t code = ReadUInt16(d, off);
        auto str = std::make_shared<XARTextStringNode>();
        str->fromCharRecord = true;
        ApplyCurrentAttributesTo(str);
        // Encode the BMP code point as UTF-8.
        if (code < 0x80) {
            str->text.push_back(static_cast<char>(code));
        } else if (code < 0x800) {
            str->text.push_back(static_cast<char>(0xC0 | (code >> 6)));
            str->text.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        } else {
            str->text.push_back(static_cast<char>(0xE0 | (code >> 12)));
            str->text.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            str->text.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        }
        TakePendingTabs(*str);
        AttachNode(str);
    }

    void XARDocument::TakePendingTabs(XARTextStringNode& str) {
        if (auto line = std::dynamic_pointer_cast<XARTextLineNode>(CurrentNode())) {
            str.tabsBefore = line->pendingTabs;
            line->pendingTabs = 0;
        }
    }

    void XARDocument::ParseTextKernRecord(const XARRecord& record) {
        if (record.data.size() < 8) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        auto kern = std::make_shared<XARTextKernNode>();
        // The record's two INT32s are NOT a coordinate pair, and reading them
        // as one put a vertical step in the middle of a line: it lifted
        // "AB Designs - February 1992" 4pt off the baseline it shares with
        // "Produced by" in Midget.xar, a line Xara's own rendering of that
        // file keeps flat.
        //
        // Only the first field is the kern, in millipoints. Taking it puts
        // that line's word gaps and both its ends within a pixel of Xara's
        // rendering; taking the second widens the gap it sits in by two
        // thirds. The second field tracks the first at a fixed ratio of 72
        // across every kern record in the file - four text stories, font
        // sizes from 0.4pt to 15pt - so it is the same kern under some other
        // measure, but nothing in the drawing depends on it and it is read
        // past rather than guessed at.
        kern->kernMP = ReadInt32(d, off);
        ReadInt32(d, off);
        AttachNode(kern);
    }

    void XARDocument::ParseTextLineInfoRecord(const XARRecord& record) {
        // Layout: INT32 line width as Xara computed it, INT32 ascent, INT32
        // step from the previous line's baseline (negative = down, 0 on the
        // story's first line). Accumulating the steps gives each line's
        // exact baseline offset, replacing the leading heuristic.
        if (record.data.size() < 4) return;
        if (auto line = std::dynamic_pointer_cast<XARTextLineNode>(CurrentNode())) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            line->lineWidthMP = ReadInt32(d, off);
            if (record.data.size() >= 12) {
                ReadInt32(d, off);                          // ascent
                storyLineOffsetMP += ReadInt32(d, off);
                line->yOffsetMP = static_cast<int32_t>(storyLineOffsetMP);
                line->hasYOffset = true;
            }
        }
    }

    void XARDocument::ParseTextAttrRecord(const XARRecord& record) {
        if (record.data.empty()) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        switch (record.tag) {
            case XARTag::TAG_TEXT_FONT_SIZE:
                if (record.data.size() >= 4) currentContext.text.fontSize = ReadInt32(d, off);
                break;
            case XARTag::TAG_TEXT_FONT_TYPEFACE:
                if (record.data.size() >= 4) {
                    currentContext.text.fontRef = ReadInt32(d, off);
                    if (auto* fd = GetFont(currentContext.text.fontRef)) {
                        currentContext.text.fontName = fd->fontName;
                    }
                }
                break;
            case XARTag::TAG_TEXT_TRACKING:
                if (record.data.size() >= 4) currentContext.text.tracking = ReadInt32(d, off);
                break;
            case XARTag::TAG_TEXT_ASPECT_RATIO:
                if (record.data.size() >= 4) {
                    int32_t v = ReadInt32(d, off);
                    currentContext.text.aspectRatio = static_cast<float>(v) / 65536.0f;
                }
                break;
            case XARTag::TAG_TEXT_BASELINE:
                if (record.data.size() >= 4) currentContext.text.baselineShift = ReadInt32(d, off);
                break;
            case XARTag::TAG_TEXT_LINESPACE_RATIO:
                if (record.data.size() >= 4) {
                    int32_t v = ReadInt32(d, off);
                    currentContext.text.lineSpaceRatio = static_cast<float>(v) / 65536.0f;
                }
                break;
            case XARTag::TAG_TEXT_LINESPACE_ABSOLUTE:
                if (record.data.size() >= 4) currentContext.text.lineSpaceAbsolute = ReadInt32(d, off);
                break;
            default: break;
        }
    }

    void XARDocument::ParseFontDefRecord(const XARRecord& record, bool isTrueType) {
        XARFontDefinition fd;
        fd.sequenceNumber = currentSequenceNumber;
        fd.isTrueType = isTrueType;
        if (record.data.size() >= 2) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            // Layout (verified against Designer Pro X19 output): the typeface
            // name as a null-terminated UTF-16 string, then the full font
            // name, then the panose classification bytes.
            fd.fontName = ReadUTF16String(d, off, record.data.size() - off);
            fd.familyName = ReadUTF16String(d, off, record.data.size() - off);
            if (fd.familyName.empty()) fd.familyName = fd.fontName;
            for (int i = 0; i < 10 && off < record.data.size(); ++i) {
                fd.panose[i] = ReadByte(d, off);
            }
        }
        fonts[currentSequenceNumber] = std::move(fd);
    }

// ===== BITMAPS =====

    void XARDocument::ParseBitmapDefRecord(const XARRecord& record, XARBitmapDefinition::Format fmt) {
        XARBitmapDefinition bd;
        bd.sequenceNumber = currentSequenceNumber;
        bd.format = fmt;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        // Layout is name (Unicode) + dimensions (later spec) + raw image bytes.
        // For best-effort: try to read a Unicode name terminated by 0x0000, then
        // the rest is raw image data.
        bd.name = ReadUTF16String(d, off, record.data.size());
        if (off < record.data.size()) {
            bd.data.assign(record.data.begin() + off, record.data.end());
        }
        bitmaps[currentSequenceNumber] = std::move(bd);
    }

    void XARDocument::ParseNodeBitmapRecord(const XARRecord& record, bool contoned) {
        auto bm = std::make_shared<XARBitmapNode>();
        ApplyCurrentAttributesTo(bm);
        bm->isContoned = contoned;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        if (record.data.size() >= 24) {
            bm->bottomLeft = ReadCoord(d, off);
            bm->bottomRight = ReadCoord(d, off);
            bm->topLeft = ReadCoord(d, off);
        }
        if (contoned && record.data.size() >= 24 + 8) {
            bm->startColourRef = ReadInt32(d, off);
            bm->endColourRef = ReadInt32(d, off);
        }
        if (off + 4 <= record.data.size()) {
            bm->bitmapRef = ReadInt32(d, off);
        }
        RegisterRenderableNode(bm);
    }

// ===== COLOURS =====

    void XARDocument::ParseColorRecord(const XARRecord& record) {
        XARColorDefinition cd;
        cd.sequenceNumber = currentSequenceNumber;
        if (record.data.size() >= 3) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            cd.color = ReadColor3(d, off);
        }
        colors[currentSequenceNumber] = std::move(cd);
    }

    void XARDocument::ParseComplexColorRecord(const XARRecord& record) {
        // Wire layout per XAR spec (XARFormatDocument.pdf p.123):
        //   <Simple RGBColour>     3 BYTE  (R, G, B) — Xara's screen colour
        //   <ColourModel>          BYTE    (2=RGB, 3=CMYK, 4=HSV, 5=Greyscale)
        //   <ColourType>           BYTE    (0=Normal, 1=Spot, 2=Tint, 3=Linked, 4=Shade)
        //   <EntryIndex>           UINT32
        //   <ParentColour>         INT32 COLOURREF
        //   <ColourDescription>    4 × INT32 fixed24 (1.0 == 0x01000000, signed)
        //   <ColourName>           UTF-16LE, terminated by 0x00 0x00

        XARColorDefinition cd;
        cd.sequenceNumber = currentSequenceNumber;

        const uint8_t* d  = record.data.data();
        const size_t total = record.data.size();
        size_t off = 0;

        // 1) Simple RGB — the screen colour (see step 6). Read first so a
        //    record truncated anywhere later still renders correctly.
        if (off + 3 > total) { colors[currentSequenceNumber] = std::move(cd); return; }
        uint8_t r = ReadByte(d, off);
        uint8_t g = ReadByte(d, off);
        uint8_t b = ReadByte(d, off);
        cd.simpleRGB = Color(r, g, b, 255);
        cd.color     = cd.simpleRGB;

        // 2) ColourModel + ColourType. In-memory enum ordinals don't match the
        //    wire values, so map explicitly.
        if (off + 2 > total) { colors[currentSequenceNumber] = std::move(cd); return; }
        uint8_t modelByte = ReadByte(d, off);
        uint8_t typeByte  = ReadByte(d, off);
        switch (modelByte) {
            case 2:  cd.model = XARColorDefinition::Model::RGB;       break;
            case 3:  cd.model = XARColorDefinition::Model::CMYK;      break;
            case 4:  cd.model = XARColorDefinition::Model::HSV;       break;
            case 5:  cd.model = XARColorDefinition::Model::Greyscale; break;
            default: cd.model = XARColorDefinition::Model::RGB;       break;
        }
        switch (typeByte) {
            case 0: cd.colorType = XARColorDefinition::Type::Normal; break;
            case 1: cd.colorType = XARColorDefinition::Type::Spot;   break;
            case 2: cd.colorType = XARColorDefinition::Type::Tint;   break;
            case 3: cd.colorType = XARColorDefinition::Type::Linked; break;
            case 4: cd.colorType = XARColorDefinition::Type::Shaded; break;
            default: cd.colorType = XARColorDefinition::Type::Normal; break;
        }

        // 3) EntryIndex + ParentColour
        if (off + 8 > total) { colors[currentSequenceNumber] = std::move(cd); return; }
        cd.entryIndex = ReadUInt32(d, off);
        cd.parentRef  = ReadInt32(d, off);

        // 4) Four fixed24 components (binary point between bits 23 and 24, so
        //    1.0 == 0x01000000). They are SIGNED: a Shade or Tint colour
        //    stores parameters relative to its parent, and those are routinely
        //    negative (Apple5.xar record 113 carries 0xFFE73FFE = -0.0967).
        //    Reading them unsigned turned every negative parameter into ~256.0.
        //    0xF8000000 means "inherit this component from the parent".
        for (int i = 0; i < 4; ++i) {
            if (off + 4 > total) break;
            int32_t v = ReadInt32(d, off);
            if (static_cast<uint32_t>(v) == 0xF8000000u) { cd.components[i] = 0.0f; continue; }
            cd.components[i] = static_cast<float>(v) / static_cast<float>(0x01000000);
        }
        if (cd.colorType == XARColorDefinition::Type::Tint ||
            cd.colorType == XARColorDefinition::Type::Shaded) {
            cd.tintValue = cd.components[0];
        }

        // 5) ColourName — last field.
        if (off + 2 <= total) {
            cd.name = ReadUTF16String(d, off, total - off);
        }

        // 6) Screen colour. The three leading bytes ARE the colour Xara puts
        //    on screen for this record: its own colour-managed RGB, already
        //    resolved through the colour model and, for Tint/Shade/Linked
        //    colours, through the whole parent chain. So they stay
        //    authoritative and cd.color keeps the value assigned in step 1.
        //
        //    Earlier versions recomputed cd.color from <ColourDescription>,
        //    treating those four components as absolute colour coordinates for
        //    every colour type. For a Shade they are not: they are two signed
        //    saturation/value offsets against the parent, so the recomputation
        //    drove the colour to black. Apple5.xar is 53% Shade colours and
        //    Midget.xar 68%, which is what turned their soft gradients into
        //    hard dark bands.
        //
        //    Recomputing is not worth restoring even for the absolute models:
        //    RGB, HSV and greyscale only ever reproduce the stored RGB (max
        //    error 1/255 over every colour in the bundled samples), and CMYK
        //    cannot be reproduced at all — Xara's separation tables put the
        //    naive (1-ink)(1-K) conversion up to 38/255 off.
        //
        //    The parsed model, type, parent reference and components are kept
        //    as the file's colour definition for callers that edit or re-write
        //    colours rather than paint them.
        colors[currentSequenceNumber] = std::move(cd);
    }

// ===== FILLS =====

    void XARDocument::ParseFlatFillRecord(const XARRecord& record) {
        if (record.data.size() < 4) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        int32_t ref = ReadInt32(d, off);
        BeginFillRecord(currentContext.fill, XARFillType::Flat);
        currentContext.fill.startColor = ResolveColorRef(ref);
        currentContext.hasFill = true;
    }

    void XARDocument::ParseLinearFillRecord(const XARRecord& record, bool threePoint, bool multistage) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        if (total < 16) return;
        BeginFillRecord(currentContext.fill, XARFillType::LinearGradient);
        currentContext.fill.startPoint = ReadCoord(d, off);
        currentContext.fill.endPoint = ReadCoord(d, off);
        if (threePoint && off + 8 <= total) currentContext.fill.endPoint2 = ReadCoord(d, off);
        if (off + 4 <= total) currentContext.fill.startColor = ResolveColorRef(ReadInt32(d, off));
        if (off + 4 <= total) currentContext.fill.endColor = ResolveColorRef(ReadInt32(d, off));
        if (multistage) {
            if (off + 4 > total) { currentContext.hasFill = true; return; }
            int32_t numCols = ReadInt32(d, off);
            currentContext.fill.stops.clear();
            currentContext.fill.stops.push_back({0.0, currentContext.fill.startColor, 0});
            for (int32_t i = 0; i < numCols && off + 12 <= total; ++i) {
                XARFillStop st;
                st.position = ReadDouble(d, off);
                st.colourRef = ReadInt32(d, off);
                st.color = ResolveColorRef(st.colourRef);
                currentContext.fill.stops.push_back(st);
            }
            currentContext.fill.stops.push_back({1.0, currentContext.fill.endColor, 0});
        }
        // Optional profile (16 bytes: bias, gain doubles)
        if (off + 16 <= total) {
            currentContext.fill.profileBias = ReadDouble(d, off);
            currentContext.fill.profileGain = ReadDouble(d, off);
        }
        currentContext.hasFill = true;
    }

    void XARDocument::ParseRadialFillRecord(const XARRecord& record, XARFillType ft, bool elliptical, bool multistage) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        BeginFillRecord(currentContext.fill, ft);
        if (off + 16 > total) return;
        currentContext.fill.startPoint = ReadCoord(d, off);
        currentContext.fill.endPoint = ReadCoord(d, off);
        if (elliptical && off + 8 <= total) currentContext.fill.endPoint2 = ReadCoord(d, off);
        if (off + 4 <= total) currentContext.fill.startColor = ResolveColorRef(ReadInt32(d, off));
        if (off + 4 <= total) currentContext.fill.endColor = ResolveColorRef(ReadInt32(d, off));
        if (multistage && off + 4 <= total) {
            int32_t numCols = ReadInt32(d, off);
            currentContext.fill.stops.clear();
            currentContext.fill.stops.push_back({0.0, currentContext.fill.startColor, 0});
            for (int32_t i = 0; i < numCols && off + 12 <= total; ++i) {
                XARFillStop st;
                st.position = ReadDouble(d, off);
                st.colourRef = ReadInt32(d, off);
                st.color = ResolveColorRef(st.colourRef);
                currentContext.fill.stops.push_back(st);
            }
            currentContext.fill.stops.push_back({1.0, currentContext.fill.endColor, 0});
        }
        if (off + 16 <= total) {
            currentContext.fill.profileBias = ReadDouble(d, off);
            currentContext.fill.profileGain = ReadDouble(d, off);
        }
        currentContext.hasFill = true;
    }

    void XARDocument::ParseConicalFillRecord(const XARRecord& record, bool multistage) {
        ParseRadialFillRecord(record, XARFillType::ConicalGradient, false, multistage);
    }

    void XARDocument::ParseBitmapFillRecord(const XARRecord& record, bool contoned) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        BeginFillRecord(currentContext.fill,
                        contoned ? XARFillType::ContoneBitmap : XARFillType::Bitmap);
        if (off + 24 > total) return;
        currentContext.fill.startPoint = ReadCoord(d, off);    // bottom-left
        currentContext.fill.endPoint = ReadCoord(d, off);      // bottom-right
        currentContext.fill.endPoint2 = ReadCoord(d, off);     // top-left
        if (contoned && off + 8 <= total) {
            int32_t s = ReadInt32(d, off);
            int32_t e = ReadInt32(d, off);
            currentContext.fill.startColor = ResolveColorRef(s);
            currentContext.fill.endColor = ResolveColorRef(e);
        }
        if (off + 4 <= total) currentContext.fill.bitmapRef = ReadInt32(d, off);
        if (off + 16 <= total) {
            currentContext.fill.profileBias = ReadDouble(d, off);
            currentContext.fill.profileGain = ReadDouble(d, off);
        }
        // The bitmap definition always precedes its use, so resolve the
        // reference now; the table entry outlives every node snapshot.
        currentContext.fill.bitmapDef = GetBitmap(currentContext.fill.bitmapRef);
        currentContext.hasFill = true;
    }

    void XARDocument::ParseFractalFillRecord(const XARRecord& record, bool noise) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        BeginFillRecord(currentContext.fill,
                        noise ? XARFillType::Noise : XARFillType::Fractal);
        if (off + 24 > total) return;
        currentContext.fill.startPoint = ReadCoord(d, off);
        currentContext.fill.endPoint = ReadCoord(d, off);
        currentContext.fill.endPoint2 = ReadCoord(d, off);
        if (off + 4 <= total) currentContext.fill.startColor = ResolveColorRef(ReadInt32(d, off));
        if (off + 4 <= total) currentContext.fill.endColor = ResolveColorRef(ReadInt32(d, off));
        // Seed, graininess, gravity, squash (FIXED16), resolution, tileable.
        if (off + 4 <= total) currentContext.fill.fractalSeed = ReadInt32(d, off);
        if (off + 4 <= total) currentContext.fill.graininess = static_cast<float>(ReadInt32(d, off)) / 65536.0f;
        if (off + 4 <= total) currentContext.fill.gravity = static_cast<float>(ReadInt32(d, off)) / 65536.0f;
        if (off + 4 <= total) currentContext.fill.squash = static_cast<float>(ReadInt32(d, off)) / 65536.0f;
        if (off + 4 <= total) currentContext.fill.resolution = static_cast<uint32_t>(ReadInt32(d, off));
        if (off + 1 <= total) currentContext.fill.tileable = ReadByte(d, off) != 0;
        currentContext.hasFill = true;
    }

    void XARDocument::ParseDiamondFillRecord(const XARRecord& record) {
        // Laid out as an elliptical fill: centre, the two axes' ends, the
        // colours, the profile.
        ParseRadialFillRecord(record, XARFillType::Diamond, true, false);
    }

    void XARDocument::ParseThreeFourColFillRecord(const XARRecord& record, bool four) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        BeginFillRecord(currentContext.fill,
                        four ? XARFillType::FourColour : XARFillType::ThreeColour);
        if (off + 24 > total) return;
        currentContext.fill.startPoint = ReadCoord(d, off);
        currentContext.fill.endPoint = ReadCoord(d, off);
        currentContext.fill.endPoint2 = ReadCoord(d, off);
        if (off + 4 <= total) currentContext.fill.startColor = ResolveColorRef(ReadInt32(d, off));
        if (off + 4 <= total) currentContext.fill.endColor = ResolveColorRef(ReadInt32(d, off));
        if (off + 4 <= total) currentContext.fill.thirdColor = ResolveColorRef(ReadInt32(d, off));
        if (four && off + 4 <= total) currentContext.fill.fourthColor = ResolveColorRef(ReadInt32(d, off));
        currentContext.hasFill = true;
    }

// ===== TRANSPARENCY =====

    void XARDocument::ParseFlatTransparentFillRecord(const XARRecord& record) {
        if (record.data.size() < 2) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        currentContext.transparency.type = XARTransparencyType::Flat;
        currentContext.transparency.startTransparency = ReadByte(d, off);
        uint8_t mix = ReadByte(d, off);
        currentContext.transparency.mix = static_cast<XARTransparencyMix>(std::min<uint8_t>(mix, 10));
        currentContext.hasTransparency = true;
    }

    void XARDocument::ParseLinearTransparentFillRecord(const XARRecord& record, bool threePoint) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        if (off + 16 > total) return;
        currentContext.transparency.type = XARTransparencyType::LinearGradient;
        currentContext.transparency.startPoint = ReadCoord(d, off);
        currentContext.transparency.endPoint = ReadCoord(d, off);
        if (threePoint && off + 8 <= total) currentContext.transparency.endPoint2 = ReadCoord(d, off);
        if (off + 1 <= total) currentContext.transparency.startTransparency = ReadByte(d, off);
        if (off + 1 <= total) currentContext.transparency.endTransparency = ReadByte(d, off);
        if (off + 1 <= total) {
            uint8_t mix = ReadByte(d, off);
            currentContext.transparency.mix = static_cast<XARTransparencyMix>(std::min<uint8_t>(mix, 10));
        }
        currentContext.hasTransparency = true;
    }

    void XARDocument::ParseRadialTransparentFillRecord(const XARRecord& record, XARTransparencyType tt, bool elliptical) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        if (off + 16 > total) return;
        currentContext.transparency.type = tt;
        currentContext.transparency.startPoint = ReadCoord(d, off);
        currentContext.transparency.endPoint = ReadCoord(d, off);
        if (elliptical && off + 8 <= total) currentContext.transparency.endPoint2 = ReadCoord(d, off);
        if (off + 1 <= total) currentContext.transparency.startTransparency = ReadByte(d, off);
        if (off + 1 <= total) currentContext.transparency.endTransparency = ReadByte(d, off);
        if (off + 1 <= total) {
            uint8_t mix = ReadByte(d, off);
            currentContext.transparency.mix = static_cast<XARTransparencyMix>(std::min<uint8_t>(mix, 10));
        }
        currentContext.hasTransparency = true;
    }

    void XARDocument::ParseConicalTransparentFillRecord(const XARRecord& record) {
        ParseRadialTransparentFillRecord(record, XARTransparencyType::ConicalGradient, false);
    }

    void XARDocument::ParseBitmapTransparentFillRecord(const XARRecord& record) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        if (off + 24 > total) return;
        currentContext.transparency.type = XARTransparencyType::Bitmap;
        currentContext.transparency.startPoint = ReadCoord(d, off);
        currentContext.transparency.endPoint = ReadCoord(d, off);
        currentContext.transparency.endPoint2 = ReadCoord(d, off);
        if (off + 1 <= total) currentContext.transparency.startTransparency = ReadByte(d, off);
        if (off + 1 <= total) currentContext.transparency.endTransparency = ReadByte(d, off);
        if (off + 1 <= total) {
            uint8_t mix = ReadByte(d, off);
            currentContext.transparency.mix = static_cast<XARTransparencyMix>(std::min<uint8_t>(mix, 10));
        }
        if (off + 4 <= total) currentContext.transparency.bitmapRef = ReadInt32(d, off);
        currentContext.hasTransparency = true;
    }

    void XARDocument::ParseFractalTransparentFillRecord(const XARRecord& record, bool noise) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        if (off + 24 > total) return;
        currentContext.transparency.type = noise ? XARTransparencyType::Noise : XARTransparencyType::Fractal;
        currentContext.transparency.startPoint = ReadCoord(d, off);
        currentContext.transparency.endPoint = ReadCoord(d, off);
        currentContext.transparency.endPoint2 = ReadCoord(d, off);
        if (off + 1 <= total) currentContext.transparency.startTransparency = ReadByte(d, off);
        if (off + 1 <= total) currentContext.transparency.endTransparency = ReadByte(d, off);
        if (off + 1 <= total) {
            uint8_t mix = ReadByte(d, off);
            currentContext.transparency.mix = static_cast<XARTransparencyMix>(std::min<uint8_t>(mix, 10));
        }
        if (off + 4 <= total) currentContext.transparency.fractalSeed = ReadInt32(d, off);
        if (off + 4 <= total) currentContext.transparency.graininess = static_cast<float>(ReadInt32(d, off)) / 65536.0f;
        if (off + 4 <= total) currentContext.transparency.gravity = static_cast<float>(ReadInt32(d, off)) / 65536.0f;
        if (off + 4 <= total) currentContext.transparency.squash = static_cast<float>(ReadInt32(d, off)) / 65536.0f;
        if (off + 4 <= total) currentContext.transparency.resolution = static_cast<uint32_t>(ReadInt32(d, off));
        if (off + 1 <= total) currentContext.transparency.tileable = ReadByte(d, off) != 0;
        currentContext.hasTransparency = true;
    }

    void XARDocument::ParseDiamondTransparentFillRecord(const XARRecord& record) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        if (off + 24 > total) return;
        currentContext.transparency.type = XARTransparencyType::Diamond;
        currentContext.transparency.startPoint = ReadCoord(d, off);
        currentContext.transparency.endPoint = ReadCoord(d, off);
        currentContext.transparency.endPoint2 = ReadCoord(d, off);
        if (off + 1 <= total) currentContext.transparency.startTransparency = ReadByte(d, off);
        if (off + 1 <= total) currentContext.transparency.endTransparency = ReadByte(d, off);
        if (off + 1 <= total) {
            uint8_t mix = ReadByte(d, off);
            currentContext.transparency.mix = static_cast<XARTransparencyMix>(std::min<uint8_t>(mix, 10));
        }
        currentContext.hasTransparency = true;
    }

    void XARDocument::ParseThreeFourColTransparentFillRecord(const XARRecord& record, bool four) {
        const uint8_t* d = record.data.data();
        size_t off = 0;
        size_t total = record.data.size();
        if (off + 24 > total) return;
        currentContext.transparency.type = four ? XARTransparencyType::FourColour : XARTransparencyType::ThreeColour;
        currentContext.transparency.startPoint = ReadCoord(d, off);
        currentContext.transparency.endPoint = ReadCoord(d, off);
        currentContext.transparency.endPoint2 = ReadCoord(d, off);
        if (off + 1 <= total) currentContext.transparency.startTransparency = ReadByte(d, off);
        if (off + 1 <= total) currentContext.transparency.endTransparency = ReadByte(d, off);
        if (off + 1 <= total) currentContext.transparency.thirdTransparency = ReadByte(d, off);
        if (four && off + 1 <= total) currentContext.transparency.fourthTransparency = ReadByte(d, off);
        if (off + 1 <= total) {
            uint8_t mix = ReadByte(d, off);
            currentContext.transparency.mix = static_cast<XARTransparencyMix>(std::min<uint8_t>(mix, 10));
        }
        currentContext.hasTransparency = true;
    }

// ===== LINE ATTRIBUTES =====

    void XARDocument::ParseLineColourRecord(const XARRecord& record) {
        if (record.data.size() < 4) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        currentContext.line.color = ResolveColorRef(ReadInt32(d, off));
        currentContext.line.hasColor = true;
        currentContext.hasLine = true;
    }

    void XARDocument::ParseLineWidthRecord(const XARRecord& record) {
        if (record.data.size() < 4) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        currentContext.line.width = ReadInt32(d, off);
        currentContext.hasLine = true;
    }

    void XARDocument::ParseLineCapRecord(const XARRecord& record, bool /*isStart*/) {
        if (record.data.empty()) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        uint8_t v = ReadByte(d, off);
        currentContext.line.cap = (v == 1) ? LineCap::Round
                                : (v == 2) ? LineCap::Square
                                : LineCap::Butt;
    }

    void XARDocument::ParseLineJoinRecord(const XARRecord& record) {
        if (record.data.empty()) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        uint8_t v = ReadByte(d, off);
        currentContext.line.join = (v == 1) ? LineJoin::Round
                                 : (v == 2) ? LineJoin::Bevel
                                 : LineJoin::Miter;
    }

    void XARDocument::ParseLineMitreLimitRecord(const XARRecord& record) {
        if (record.data.size() < 4) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        currentContext.line.mitreLimit = static_cast<float>(ReadInt32(d, off)) / 65536.0f;
    }

    void XARDocument::ParseLineTransparencyRecord(const XARRecord& record) {
        if (record.data.size() < 2) return;
        currentContext.line.lineTransparency = record.data[0];
        currentContext.line.lineTransparencyMix =
            static_cast<XARTransparencyMix>(std::min<uint8_t>(record.data[1], 10));
    }

    void XARDocument::ParseDashStyleRecord(const XARRecord& record) {
        if (record.data.size() < 4) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        int32_t ref = ReadInt32(d, off);
        if (auto* dd = GetDash(ref)) currentContext.line.dashPattern = dd->pattern;
        else currentContext.line.dashPattern.clear();
    }

    void XARDocument::ParseDefineDashRecord(const XARRecord& record, bool scaled) {
        XARDashDefinition dd;
        dd.sequenceNumber = currentSequenceNumber;
        dd.scaled = scaled;
        if (record.data.size() >= 4) {
            const uint8_t* d = record.data.data();
            size_t off = 0;
            int32_t numEntries = ReadInt32(d, off);
            for (int32_t i = 0; i < numEntries && off + 4 <= record.data.size(); ++i) {
                int32_t mp = ReadInt32(d, off);
                dd.pattern.push_back(static_cast<double>(MPtoPx(mp)));
            }
        }
        dashes[currentSequenceNumber] = std::move(dd);
    }

    // INT32 reference, FIXED16 width scale, FIXED16 height scale (12 bytes;
    // Xara's AttrStartArrow::WritePreChildrenWeb). A 4-byte record carries
    // the reference alone and keeps the default scale.
    void XARDocument::ParseArrowRecord(const XARRecord& record, bool isStart) {
        if (record.data.size() < 4) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        int32_t ref = ReadInt32(d, off);
        float w = 3.0f, h = 3.0f;
        if (record.data.size() >= 12) {
            w = static_cast<float>(ReadInt32(d, off)) / 65536.0f;
            h = static_cast<float>(ReadInt32(d, off)) / 65536.0f;
        }
        if (isStart) {
            currentContext.line.startArrowRef = ref;
            currentContext.line.startArrowWidthScale = w;
            currentContext.line.startArrowHeightScale = h;
        } else {
            currentContext.line.endArrowRef = ref;
            currentContext.line.endArrowWidthScale = w;
            currentContext.line.endArrowHeightScale = h;
        }
    }

    void XARDocument::ParseDefineArrowRecord(const XARRecord&) {
        XARArrowDefinition ad;
        ad.sequenceNumber = currentSequenceNumber;
        // Xara defines this tag but neither writes nor reads it (its
        // arrowheads are the eight stock ones), so no layout is known;
        // store an empty stub under its sequence number.
        arrows[currentSequenceNumber] = std::move(ad);
    }

    void XARDocument::ParseWindingRuleRecord(const XARRecord& record) {
        if (record.data.empty()) return;
        // Byte 0 is the even-odd (alternate) rule — the value every
        // winding-rule record in the repo's samples carries, and the one the
        // files need: the letter outlines on Midget.xar's number plate wind
        // all their subpaths the same way, so non-zero fills the counters of
        // "B" and "9" solid instead of punching them out.
        currentContext.windingRule = (record.data[0] == 0) ? XARWindingRule::EvenOdd
                                                           : XARWindingRule::NonZero;
    }

// ===== MISC =====

    void XARDocument::ParseObjectBoundsRecord(const XARRecord& record) {
        if (record.data.size() < 16) return;
        const uint8_t* d = record.data.data();
        size_t off = 0;
        Point2Di bl = ReadCoord(d, off);
        Point2Di tr = ReadCoord(d, off);
        pendingObjectBounds = Rect2Dd(
            static_cast<float>(bl.x) * XARConstants::MILLIPOINTS_TO_PIXELS,
            static_cast<float>(bl.y) * XARConstants::MILLIPOINTS_TO_PIXELS,
            (static_cast<float>(tr.x) - static_cast<float>(bl.x)) * XARConstants::MILLIPOINTS_TO_PIXELS,
            (static_cast<float>(tr.y) - static_cast<float>(bl.y)) * XARConstants::MILLIPOINTS_TO_PIXELS);
        havePendingBounds = true;
    }

    void XARDocument::ParseDocumentInfoRecord(const XARRecord&) {
        // Document metadata; not needed for rendering
    }

// ===== COLOR REF RESOLUTION =====

    Color XARDocument::ResolveColorRef(int32_t ref) {
        // Negative refs are default reusable items; positive refs index into colors map
        if (ref >= 1) {
            if (auto* c = GetColor(ref)) return c->color;
            return Color(0, 0, 0, 255);
        }
        // Defaults (Appendix B): -1 black, -2 white, -3 25% grey, -4 50% grey, -5 75% grey, etc.
        switch (ref) {
            case -1: return Color(0, 0, 0, 255);
            case -2: return Color(255, 255, 255, 255);
            case -3: return Color(192, 192, 192, 255);
            case -4: return Color(128, 128, 128, 255);
            case -5: return Color(64, 64, 64, 255);
            default: return Color(0, 0, 0, 255);
        }
    }

    XARColorDefinition* XARDocument::GetColor(int32_t ref) {
        auto it = colors.find(ref);
        return (it != colors.end()) ? &it->second : nullptr;
    }
    XARBitmapDefinition* XARDocument::GetBitmap(int32_t ref) {
        auto it = bitmaps.find(ref);
        return (it != bitmaps.end()) ? &it->second : nullptr;
    }
    XARFontDefinition* XARDocument::GetFont(int32_t ref) {
        auto it = fonts.find(ref);
        return (it != fonts.end()) ? &it->second : nullptr;
    }
    XARArrowDefinition* XARDocument::GetArrow(int32_t ref) {
        auto it = arrows.find(ref);
        return (it != arrows.end()) ? &it->second : nullptr;
    }
    XARDashDefinition* XARDocument::GetDash(int32_t ref) {
        auto it = dashes.find(ref);
        return (it != dashes.end()) ? &it->second : nullptr;
    }

// ===== NODE STACK =====

    void XARDocument::AttachNode(XARNodePtr node) {
        CurrentNode()->AddChild(node);
        lastNode = node;
    }

    void XARDocument::PopNode() {
        if (!nodeStack.empty()) nodeStack.pop();
    }

    XARNodePtr XARDocument::CurrentNode() {
        return nodeStack.empty() ? root : nodeStack.top();
    }

    void XARDocument::RegisterRenderableNode(XARNodePtr node) {
        if (havePendingBounds) {
            node->bounds = pendingObjectBounds;
            node->boundsCached = true;
            havePendingBounds = false;
        }
        CurrentNode()->AddChild(node);
        lastNode = node;
    }

    void XARDocument::ApplyCurrentAttributesTo(XARNodePtr node) {
        node->fill = currentContext.fill;
        node->transparency = currentContext.transparency;
        node->line = currentContext.line;
        node->windingRule = currentContext.windingRule;
        node->textAttr = currentContext.text;
        node->hasFill = currentContext.hasFill;
        node->hasLine = currentContext.hasLine;
        node->hasTransparency = currentContext.hasTransparency;
    }

// ===== BINARY READERS =====

    size_t XARDocument::ReadableBytes(const uint8_t* d, size_t o) const {
        if (!d) return 0;
        // The buffer's own start first - what nearly every caller passes -
        // then a pointer into one (std::less: the two may be unrelated).
        const ReadSpan* spans[2] = {&recordSpan, &streamSpan};
        const ReadSpan* found = nullptr;
        for (const ReadSpan* span : spans) {
            if (span->base == d) { found = span; break; }
        }
        if (!found) {
            const std::less<const uint8_t*> before;
            for (const ReadSpan* span : spans) {
                if (!span->base) continue;
                if (!before(d, span->base) && before(d, span->base + span->size)) { found = span; break; }
            }
        }
        if (!found) return 0;
        const size_t left = found->size - static_cast<size_t>(d - found->base);
        return o < left ? left - o : 0;
    }

    bool XARDocument::Readable(const uint8_t* d, size_t o, size_t n) const {
        return n <= ReadableBytes(d, o);
    }

    uint8_t XARDocument::ReadByte(const uint8_t* d, size_t& o) {
        const uint8_t v = Readable(d, o, 1) ? d[o] : 0;
        o += 1;
        return v;
    }
    uint16_t XARDocument::ReadUInt16(const uint8_t* d, size_t& o) {
        uint16_t v = 0;
        if (Readable(d, o, 2)) v = static_cast<uint16_t>(d[o] | (d[o + 1] << 8));
        o += 2;
        return v;
    }
    int16_t XARDocument::ReadInt16(const uint8_t* d, size_t& o) {
        return static_cast<int16_t>(ReadUInt16(d, o));
    }
    uint32_t XARDocument::ReadUInt32(const uint8_t* d, size_t& o) {
        uint32_t v = 0;
        if (Readable(d, o, 4)) {
            v = static_cast<uint32_t>(d[o]) |
                (static_cast<uint32_t>(d[o + 1]) << 8) |
                (static_cast<uint32_t>(d[o + 2]) << 16) |
                (static_cast<uint32_t>(d[o + 3]) << 24);
        }
        o += 4;
        return v;
    }
    int32_t XARDocument::ReadInt32(const uint8_t* d, size_t& o) {
        return static_cast<int32_t>(ReadUInt32(d, o));
    }
    double XARDocument::ReadDouble(const uint8_t* d, size_t& o) {
        double v = 0.0;
        if (Readable(d, o, 8)) std::memcpy(&v, d + o, 8);
        o += 8;
        return v;
    }
    float XARDocument::ReadFloat(const uint8_t* d, size_t& o) {
        float v = 0.0f;
        if (Readable(d, o, 4)) std::memcpy(&v, d + o, 4);
        o += 4;
        return v;
    }

    std::string XARDocument::ReadUTF16String(const uint8_t* d, size_t& o, size_t maxBytes) {
        // UTF-16LE null-terminated; convert to UTF-8 (BMP only — surrogate pairs
        // are passed through as replacement chars for simplicity).
        std::string out;
        // No further than the buffer goes, whatever the caller allows.
        size_t end = o + std::min(maxBytes, ReadableBytes(d, o));
        while (o + 2 <= end) {
            uint16_t ch = static_cast<uint16_t>(d[o] | (d[o + 1] << 8));
            o += 2;
            if (ch == 0) break;
            if (ch < 0x80) {
                out.push_back(static_cast<char>(ch));
            } else if (ch < 0x800) {
                out.push_back(static_cast<char>(0xC0 | (ch >> 6)));
                out.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
            } else {
                out.push_back(static_cast<char>(0xE0 | (ch >> 12)));
                out.push_back(static_cast<char>(0x80 | ((ch >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
            }
        }
        return out;
    }

    std::string XARDocument::ReadASCIIString(const uint8_t* d, size_t& o, size_t maxBytes) {
        std::string out;
        size_t end = o + std::min(maxBytes, ReadableBytes(d, o));
        while (o < end) {
            uint8_t c = d[o++];
            if (c == 0) break;
            out.push_back(static_cast<char>(c));
        }
        return out;
    }

    // A coordinate is millipoints, and a drawing's are small: 2^30 of them
    // is 378 metres. Kept inside that, the difference of any two fits an
    // int - which is what every size and offset here is computed as, and
    // what overflowed on a damaged file's coordinates.
    static int32_t WithinCoordRange(int32_t v) {
        constexpr int32_t kLimit = (1 << 30) - 1;
        return std::clamp(v, -kLimit, kLimit);
    }

    Point2Di XARDocument::ReadCoord(const uint8_t* d, size_t& o) {
        int32_t x = ReadInt32(d, o);
        int32_t y = ReadInt32(d, o);
        return Point2Di(WithinCoordRange(x), WithinCoordRange(y));
    }

    XARMatrix XARDocument::ReadMatrix(const uint8_t* d, size_t& o) {
        // On-disk MATRIX per the Xar spec: a,b,c,d as signed 16.16 fixed
        // point, e,f as INT32 millipoints — 24 bytes total (matches Xara
        // LX's CXaraFileRecord::ReadMatrix).
        XARMatrix m;
        m.a = static_cast<double>(ReadInt32(d, o)) / 65536.0;
        m.b = static_cast<double>(ReadInt32(d, o)) / 65536.0;
        m.c = static_cast<double>(ReadInt32(d, o)) / 65536.0;
        m.d = static_cast<double>(ReadInt32(d, o)) / 65536.0;
        m.e = static_cast<double>(ReadInt32(d, o));
        m.f = static_cast<double>(ReadInt32(d, o));
        return m;
    }

    Color XARDocument::ReadColor3(const uint8_t* d, size_t& o) {
        uint8_t r = ReadByte(d, o);
        uint8_t g = ReadByte(d, o);
        uint8_t b = ReadByte(d, o);
        return Color(r, g, b, 255);
    }

    Point2Di XARDocument::ReadRelativeCoord(const uint8_t* d, size_t& o, Point2Di& last,
                                            bool firstCoord) {
        // 8 bytes, byte-interleaved MSB-first (X = b0,b2,b4,b6 ;
        // Y = b1,b3,b5,b7). The first coordinate of a record is absolute;
        // subsequent ones store the reverse delta (previous minus current).
        uint8_t b[8] = {0};
        if (Readable(d, o, 8)) {
            for (int i = 0; i < 8; ++i) b[i] = d[o + i];
        }
        o += 8;
        uint32_t xRaw = (uint32_t(b[0]) << 24) | (uint32_t(b[2]) << 16)
                      | (uint32_t(b[4]) << 8)  | uint32_t(b[6]);
        uint32_t yRaw = (uint32_t(b[1]) << 24) | (uint32_t(b[3]) << 16)
                      | (uint32_t(b[5]) << 8)  | uint32_t(b[7]);
        int32_t vx = static_cast<int32_t>(xRaw);
        int32_t vy = static_cast<int32_t>(yRaw);
        // The delta is 32-bit arithmetic that wraps, as Xara's own reader
        // does it; in signed int a crafted delta would overflow.
        Point2Di abs = firstCoord ? Point2Di(vx, vy)
                                  : Point2Di(static_cast<int32_t>(static_cast<uint32_t>(last.x) - xRaw),
                                             static_cast<int32_t>(static_cast<uint32_t>(last.y) - yRaw));
        last = abs;
        return abs;
    }

// ===== RENDER =====

    void XARDocument::Render(IRenderContext* ctx, float scale) {
        // Multi-spread documents render one page at a time — every spread's
        // coordinates restart at its own origin, so drawing them all at once
        // would overlay every page.
        if (!spreadNodes.empty()) {
            RenderPage(ctx, 0, scale);
            return;
        }
        if (!root) return;
        ctx->PushState();
        // XAR uses Y-up coordinates; flip to Y-down screen space
        ctx->Translate(0, height);
        ctx->Scale(1.0f, -1.0f);
        root->Render(ctx, scale);
        ctx->PopState();
    }

    int XARDocument::GetPageCount() const {
        return spreadNodes.empty() ? 1 : static_cast<int>(spreadNodes.size());
    }

    float XARDocument::GetPageWidth(int page) const {
        if (page >= 0 && page < static_cast<int>(spreadNodes.size()) &&
            spreadNodes[page]->width > 0) {
            return spreadNodes[page]->GetWidthInPixels();
        }
        return width;
    }

    float XARDocument::GetPageHeight(int page) const {
        if (page >= 0 && page < static_cast<int>(spreadNodes.size()) &&
            spreadNodes[page]->height > 0) {
            return spreadNodes[page]->GetHeightInPixels();
        }
        return height;
    }

    void XARDocument::RenderPage(IRenderContext* ctx, int page, float scale) {
        if (spreadNodes.empty()) { Render(ctx, scale); return; }
        if (page < 0 || page >= static_cast<int>(spreadNodes.size())) return;
        ctx->PushState();
        // XAR uses Y-up coordinates; flip against this spread's own height.
        ctx->Translate(0, GetPageHeight(page) * scale);
        ctx->Scale(1.0f, -1.0f);
        spreadNodes[page]->Render(ctx, scale);
        ctx->PopState();
    }

// ===== UI ELEMENT =====

    UltraCanvasXARElement::UltraCanvasXARElement(const std::string& identifier,
                                                 float x, float y, float w, float h)
        : UltraCanvasUIElement(identifier, x, y, w, h) {}

    bool UltraCanvasXARElement::LoadFromFile(const std::string& filepath) {
        lastError.clear();
        document = std::make_unique<XARDocument>();
        if (!document->LoadFromFile(filepath)) {
            // Distinguish a file-access problem (missing / locked / no permission)
            // from a valid-but-unparseable XAR file.
            std::string access = DescribeFileReadError(filepath);
            lastError = !access.empty()
                ? access
                : ("The file is not a valid Xara (.xar) drawing: " + filepath);
            document.reset();
            return false;
        }
        return true;
    }

    bool UltraCanvasXARElement::LoadFromMemory(const uint8_t* data, size_t size) {
        lastError.clear();
        document = std::make_unique<XARDocument>();
        if (!document->LoadFromMemory(data, size)) {
            lastError = "The data is not a valid Xara (.xar) drawing.";
            document.reset();
            return false;
        }
        return true;
    }

    void UltraCanvasXARElement::Render(IRenderContext* ctx, const Rect2Df& /*dirtyRect*/) {
        if (!document || !ctx) return;
        // The context is already at the element's origin (the parent
        // translates to it); its position in the parent applies once.
        Rect2Di bounds = GetLocalBounds();
        ctx->PushState();
        float docW = document->GetPageWidth(currentPage);
        float docH = document->GetPageHeight(currentPage);
        if (docW > 0 && docH > 0) {
            float scaleX = static_cast<float>(bounds.width) / docW;
            float scaleY = static_cast<float>(bounds.height) / docH;
            float renderScale = scale;
            if (preserveAspectRatio) {
                if (docW / docH > static_cast<float>(bounds.width) / bounds.height) {
                    renderScale = scaleX * scale;
                    ctx->Translate(bounds.x, bounds.y + (bounds.height - docH * renderScale) / 2);
                } else {
                    renderScale = scaleY * scale;
                    ctx->Translate(bounds.x + (bounds.width - docW * renderScale) / 2, bounds.y);
                }
            } else {
                ctx->Translate(bounds.x, bounds.y);
                ctx->Scale(scaleX * scale, scaleY * scale);
                renderScale = 1.0f;
            }
            // White page behind the drawing, like Xara's own canvas — the
            // host surface (e.g. the fullscreen viewer) may be dark.
            ctx->SetFillPaint(Color(255, 255, 255, 255));
            ctx->FillRectangle(Rect2Dd(0, 0, docW * renderScale, docH * renderScale));
            document->RenderPage(ctx, currentPage, renderScale);
        }
        ctx->PopState();
    }

    void UltraCanvasXARElement::SetCurrentPage(int page) {
        if (!document) return;
        int clamped = std::clamp(page, 0, document->GetPageCount() - 1);
        if (clamped == currentPage) return;
        currentPage = clamped;
        RequestRedraw();
        if (onPageChanged) onPageChanged(currentPage);
    }

// ===== PLUGIN =====

    bool UltraCanvasXARPlugin::CanHandle(const std::string& filePath) const {
        std::string ext = GetFileExtension(filePath);
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        return ext == "xar" || ext == "web" || ext == "wix";
    }

    bool UltraCanvasXARPlugin::CanHandle(const GraphicsFileInfo& fileInfo) const {
        return fileInfo.formatType == GraphicsFormatType::Vector && CanHandle(fileInfo.filename);
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasXARPlugin::LoadGraphics(const std::string& filePath) {
        auto element = std::make_shared<UltraCanvasXARElement>("XARElement", 0, 0, 400, 400);
        if (element->LoadFromFile(filePath)) {
            if (element->GetDocument()) {
                element->SetElementSize(Size2Df (element->GetDocument()->GetWidth(), element->GetDocument()->GetHeight()));
            }
            return element;
        }
        return nullptr;
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasXARPlugin::LoadGraphics(const GraphicsFileInfo& fileInfo) {
        return LoadGraphics(fileInfo.filename);
    }

    std::shared_ptr<UltraCanvasUIElement> UltraCanvasXARPlugin::CreateGraphics(int, int, GraphicsFormatType) {
        return nullptr;
    }

    GraphicsFileInfo UltraCanvasXARPlugin::GetFileInfo(const std::string& filePath) {
        GraphicsFileInfo info(filePath);
        XARDocument doc;
        if (doc.LoadFromFile(filePath)) {
            info.width = static_cast<int>(doc.GetWidth());
            info.height = static_cast<int>(doc.GetHeight());
        }
        info.formatType = GraphicsFormatType::Vector;
        info.supportedManipulations = GetSupportedManipulations();
        return info;
    }

    bool UltraCanvasXARPlugin::ValidateFile(const std::string& filePath) {
        std::ifstream file(UltraCanvas::PathFromUtf8(filePath), std::ios::binary);
        if (!file.is_open()) return false;
        uint8_t header[8];
        file.read(reinterpret_cast<char*>(header), 8);
        if (file.gcount() < 8) return false;
        uint32_t m1 = static_cast<uint32_t>(header[0]) |
                      (static_cast<uint32_t>(header[1]) << 8) |
                      (static_cast<uint32_t>(header[2]) << 16) |
                      (static_cast<uint32_t>(header[3]) << 24);
        uint32_t m2 = static_cast<uint32_t>(header[4]) |
                      (static_cast<uint32_t>(header[5]) << 8) |
                      (static_cast<uint32_t>(header[6]) << 16) |
                      (static_cast<uint32_t>(header[7]) << 24);
        return m1 == XARConstants::MAGIC_XARA && m2 == XARConstants::MAGIC_SIGNATURE;
    }

    std::string UltraCanvasXARPlugin::GetFileExtension(const std::string& filePath) const {
        size_t p = filePath.find_last_of('.');
        return p == std::string::npos ? "" : filePath.substr(p + 1);
    }

} // namespace UltraCanvas
