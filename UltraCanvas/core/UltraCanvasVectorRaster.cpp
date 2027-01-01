// core/UltraCanvasVectorRaster.cpp
// Vector artwork -> pixels. Two rasterizers behind one call: the libvips
// image pipeline (librsvg for SVG, poppler/pdfium for PDF, a PostScript
// delegate for EPS/PS) and the graphics plugin registry (any registered
// IGraphicsPlugin element, rendered into an offscreen render context).
//
// Both render *at* the requested size rather than rendering small and
// scaling up: the whole point of a vector source is that the resolution is
// chosen at rasterization time.
// Version: 1.5.0 - LockVectorDrawing: one worker thread draws at a time, whoever started it
// Version: 1.4.0 - a drawing a reader turns into a document (EMF, WMF, DXF, ODG...) reports
//                  its page as its natural size and is drawn scaled to the pixels asked for;
//                  the plugin's element left it 0 x 0, so a square canvas, drawing unscaled
// Version: 1.3.1 - RasterizeVectorElements: the area holds every line (PaintBounds) and
//                  reaches as far as the shadows, glows, feathers, contours and outer
//                  bevels do
// Version: 1.3.0 - password-protected PDFs: a password to open them with, and a report of
//                  one needed or wrong (an /Encrypt dictionary behind a refusal)
// Version: 1.2.0 - RasterizeVectorDocument: a whole page at any size
// Version: 1.1.0 - RasterizeVectorElements
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasVectorRaster.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8

#include "UltraCanvasGraphicsPluginSystem.h"
#include "UltraCanvasImage.h"            // UCPixmap, VipsCanLoad
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasUIElement.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasVectorPreview.h"       // the document seam: LoadVectorPreviewDocument
#include "DataFormats/UltraCanvasVectorEdit.h"       // PaintBounds, ParentToDocument
#include "DataFormats/UltraCanvasVectorRenderer.h"

#ifdef HAS_LIBVIPS
#include "PixelFX/PixelFX.h"
#endif

#include <algorithm>
#include <cctype>
#include <fstream>
#include <cmath>
#include <filesystem>

namespace fs = std::filesystem;

namespace UltraCanvas {

namespace {

    std::string LowerExt(const std::string& path) {
        const size_t dot = path.find_last_of('.');
        const size_t slash = path.find_last_of("/\\");
        if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
        std::string e = path.substr(dot + 1);
        std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return std::tolower(c); });
        return e;
    }

    std::string StemOf(const std::string& path) {
        std::error_code ec;
        std::string stem = PathToUtf8(PathFromUtf8(path).stem());
        (void)ec;
        return stem.empty() ? std::string("Vector") : stem;
    }

    // The three families the image pipeline can rasterize, each with its own
    // resolution knob. SVGZ is plain SVG through the same loader; AI files
    // written this century are PDF and load through pdfload.
    enum class PipelineKind { NotPipeline, Svg, Pdf, PostScript };

    PipelineKind PipelineKindOf(const std::string& ext) {
        if (ext == "svg" || ext == "svgz") return PipelineKind::Svg;
        if (ext == "pdf" || ext == "ai")   return PipelineKind::Pdf;
        if (ext == "eps" || ext == "epsf" || ext == "epsi" || ext == "ps") return PipelineKind::PostScript;
        return PipelineKind::NotPipeline;
    }

#ifdef HAS_LIBVIPS
    // libvips only knows its loaders once it has been initialised, so the
    // probes below are worthless before this has run. Same gate the format
    // inventory uses.
    bool EnsureImageSubsystem() {
        static const bool ok = UCImageRaster::InitializeImageSubsysterm(nullptr);
        return ok;
    }
#endif

    // True when this libvips build actually carries the loader. Without
    // libvips there is no image pipeline at all.
    bool PipelineCanLoad(const std::string& ext) {
#ifdef HAS_LIBVIPS
        if (!EnsureImageSubsystem()) return false;
        return VipsCanLoad("." + ext);
#else
        (void)ext;
        return false;
#endif
    }

    const char* PipelineProvider(PipelineKind kind) {
        switch (kind) {
            case PipelineKind::Svg:        return "librsvg (via libvips)";
            case PipelineKind::Pdf:        return "libvips pdfload";
            case PipelineKind::PostScript: return "libvips PostScript delegate";
            default:                       return "";
        }
    }

    // A registered graphics plugin that claims this extension *and* whose
    // extension is a vector format. The registry also answers for bitmaps,
    // which the image pipeline handles far better.
    std::shared_ptr<IGraphicsPlugin> VectorPluginFor(const std::string& path) {
        const std::string ext = LowerExt(path);
        if (ext.empty()) return nullptr;
        if (GraphicsFormatDetector::DetectFromExtension(ext) != GraphicsFormatType::Vector) return nullptr;
        for (const auto& plugin : UltraCanvasGraphicsPluginRegistry::GetAllPlugins()) {
            if (!plugin) continue;
            for (const auto& supported : plugin->GetSupportedExtensions()) {
                std::string s = supported;
                if (!s.empty() && s[0] == '.') s = s.substr(1);
                std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
                if (s == ext) return plugin;
            }
        }
        return nullptr;
    }

    // Fits the wanted size to the natural aspect ratio: either dimension may
    // be left at 0, and both at 0 means "natural size".
    void ResolveTargetSize(int naturalW, int naturalH, int wantW, int wantH, int& outW, int& outH) {
        const bool haveNatural = naturalW > 0 && naturalH > 0;
        if (wantW <= 0 && wantH <= 0) {
            outW = haveNatural ? naturalW : 0;
            outH = haveNatural ? naturalH : 0;
        } else if (wantW > 0 && wantH > 0) {
            outW = wantW;
            outH = wantH;
        } else if (wantW > 0) {
            outW = wantW;
            outH = haveNatural ? std::max(1, static_cast<int>(std::lround(
                    static_cast<double>(wantW) * naturalH / naturalW))) : wantW;
        } else {
            outH = wantH;
            outW = haveNatural ? std::max(1, static_cast<int>(std::lround(
                    static_cast<double>(wantH) * naturalW / naturalH))) : wantH;
        }
    }

    bool SizeIsSane(int w, int h, size_t maxPixels, std::string& error) {
        if (w <= 0 || h <= 0) {
            error = "The raster size must be at least 1 x 1 pixel";
            return false;
        }
        const size_t pixels = static_cast<size_t>(w) * static_cast<size_t>(h);
        if (maxPixels > 0 && pixels > maxPixels) {
            error = "The requested raster size (" + std::to_string(w) + " x " + std::to_string(h) +
                    ") is larger than this rasterization allows";
            return false;
        }
        return true;
    }

    // Paints `drawing` over `options.background` when the background is not
    // fully transparent; otherwise hands the drawing straight back.
    std::shared_ptr<UCRasterLayer> ApplyBackground(std::shared_ptr<UCRasterLayer> drawing,
                                                   const RasterPixel& background) {
        if (!drawing || background.a == 0) return drawing;
        auto out = std::make_shared<UCRasterLayer>(drawing->GetWidth(), drawing->GetHeight(),
                                                   background, drawing->name);
        out->BlendFrom(*drawing, 0, 0);
        return out;
    }

#ifdef HAS_LIBVIPS
    // Loads the vector source at the resolution that produces `targetW` x
    // `targetH` directly, falling back to a resample when the loader lands a
    // pixel or two off (rounding) or cannot be steered at all.
    PixelFX::PFXImage LoadAtSize(const std::string& path, PipelineKind kind, int page,
                                 int naturalW, int naturalH, int targetW, int targetH,
                                 const std::string& password) {
        const double sx = naturalW > 0 ? static_cast<double>(targetW) / naturalW : 1.0;
        const double sy = naturalH > 0 ? static_cast<double>(targetH) / naturalH : 1.0;
        // One scale for the render — non-uniform scaling is finished by the
        // resample below, which keeps the drawing from being rendered twice.
        const double s = std::max(0.0001, std::min(sx, sy));

        PixelFX::PFXImage img;
        switch (kind) {
            case PipelineKind::Svg:
                // dpi stays at the libvips default so physical units (mm, in)
                // measure the same as everywhere else in the framework; the
                // size comes from the scale.
                img = PixelFX::FileIO::LoadSvg(path, 72.0, s);
                break;
            case PipelineKind::Pdf:
                img = PixelFX::FileIO::LoadPdf(path, page, 72.0 * s, password);
                break;
            default:
                // EPS / PS: whichever delegate the build has, at its own idea
                // of the size.
                img = PixelFX::FileIO::Load(path);
                break;
        }
        if (img.Width() != targetW || img.Height() != targetH) {
            const double rx = img.Width()  > 0 ? static_cast<double>(targetW) / img.Width()  : 1.0;
            const double ry = img.Height() > 0 ? static_cast<double>(targetH) / img.Height() : 1.0;
            img = PixelFX::Resample::Resize(img, rx, ry, PixelFX::Kernel::Lanczos3);
        }
        return img;
    }
#endif

    // A region of premultiplied ARGB32 pixels (the backend's surface format)
    // as a layer of straight RGBA. `stride` is in pixels.
    std::shared_ptr<UCRasterLayer> LayerFromPremultiplied(const uint32_t* src, int stride,
                                                          int x0, int y0, int w, int h,
                                                          const std::string& name,
                                                          std::string& error) {
        auto layer = std::make_shared<UCRasterLayer>(w, h, name);
        if (!layer->IsValid()) {
            error = "Could not allocate the raster layer";
            return nullptr;
        }
        for (int y = 0; y < h; ++y) {
            const uint32_t* srcRow = src + static_cast<size_t>(y0 + y) * stride + x0;
            uint8_t* dstRow = layer->Row(y);
            for (int x = 0; x < w; ++x) {
                const uint32_t p = srcRow[x];
                const uint8_t a = static_cast<uint8_t>((p >> 24) & 0xFF);
                uint8_t r = static_cast<uint8_t>((p >> 16) & 0xFF);
                uint8_t g = static_cast<uint8_t>((p >>  8) & 0xFF);
                uint8_t b = static_cast<uint8_t>( p        & 0xFF);
                if (a != 0 && a != 255) {
                    r = static_cast<uint8_t>(std::min(255, (r * 255 + a / 2) / a));
                    g = static_cast<uint8_t>(std::min(255, (g * 255 + a / 2) / a));
                    b = static_cast<uint8_t>(std::min(255, (b * 255 + a / 2) / a));
                } else if (a == 0) {
                    r = g = b = 0;
                }
                dstRow[4 * x + 0] = r;
                dstRow[4 * x + 1] = g;
                dstRow[4 * x + 2] = b;
                dstRow[4 * x + 3] = a;
            }
        }
        return layer;
    }

    // A document's page: its view box, else its size.
    Rect2Dd PageOf(const VectorStorage::VectorDocument& doc) {
        Rect2Dd page = doc.ViewBox;
        if (!(page.width > 0) || !(page.height > 0)) page = Rect2Dd(0, 0, doc.Size.width, doc.Size.height);
        return page;
    }

    // ===== THE OFFSCREEN PATH =====
    // A plugin element knows how to draw itself into an IRenderContext, so an
    // offscreen context of the target size plus a read-back is all a
    // rasterizer needs. The pixels come back premultiplied ARGB32 (the
    // backend's surface format) and are un-premultiplied into the layer's
    // straight RGBA.
    std::shared_ptr<UCRasterLayer> RasterizeThroughPlugin(const std::string& path,
                                                          const std::shared_ptr<IGraphicsPlugin>& plugin,
                                                          int w, int h,
                                                          const RasterPixel& background,
                                                          std::string& error) {
        std::shared_ptr<UltraCanvasUIElement> element;
        try {
            element = plugin->LoadGraphics(path);
        } catch (const std::exception& e) {
            error = e.what();
            return nullptr;
        }
        if (!element) {
            error = "The " + plugin->GetPluginName() + " plugin could not read " + path;
            return nullptr;
        }

        UCPixmap pixmap;
        if (!pixmap.Init(w, h)) {
            error = "Could not allocate a " + std::to_string(w) + " x " + std::to_string(h) + " pixel buffer";
            return nullptr;
        }
        std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(w, h), nullptr);
        if (!ctx) {
            error = "Could not create an offscreen render context";
            return nullptr;
        }

        ctx->Clear(background.ToColor());
        try {
            element->SetBounds(Rect2Df(0, 0, static_cast<float>(w), static_cast<float>(h)));
            element->Render(ctx.get(), Rect2Df(0, 0, static_cast<float>(w), static_cast<float>(h)));
        } catch (const std::exception& e) {
            error = std::string("Rendering ") + path + " failed: " + e.what();
            return nullptr;
        }
        ctx->FlushToSurface(pixmap.GetSurface(), Point2Dd(0, 0));
        pixmap.MarkDirty();
        pixmap.Flush();

        const uint32_t* src = pixmap.GetPixelData();
        if (!src) {
            error = "The offscreen surface exposed no pixels";
            return nullptr;
        }
        return LayerFromPremultiplied(src, w, 0, 0, w, h, StemOf(path), error);
    }

} // namespace

// ===========================================================================
// PUBLIC API
// ===========================================================================

const char* VectorRasterSourceName(VectorRasterSource source) {
    switch (source) {
        case VectorRasterSource::ImagePipeline:  return "image pipeline";
        case VectorRasterSource::GraphicsPlugin: return "graphics plugin";
        default:                                 return "none";
    }
}

std::unique_lock<std::mutex> LockVectorDrawing() {
    static std::mutex drawing;
    return std::unique_lock<std::mutex>(drawing);
}

bool IsVectorGraphicsPath(const std::string& path) {
    const std::string ext = LowerExt(path);
    if (ext.empty()) return false;
    const PipelineKind kind = PipelineKindOf(ext);
    if (kind != PipelineKind::NotPipeline && PipelineCanLoad(ext)) return true;
    return VectorPluginFor(path) != nullptr;
}

std::vector<std::string> GetVectorRasterExtensions() {
    std::vector<std::string> out;
    for (const char* ext : { "svg", "svgz", "pdf", "ai", "eps", "epsf", "epsi", "ps" }) {
        if (PipelineCanLoad(ext)) out.emplace_back(ext);
    }
    for (const auto& plugin : UltraCanvasGraphicsPluginRegistry::GetAllPlugins()) {
        if (!plugin) continue;
        for (const auto& supported : plugin->GetSupportedExtensions()) {
            std::string s = supported;
            if (!s.empty() && s[0] == '.') s = s.substr(1);
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
            if (s.empty()) continue;
            if (GraphicsFormatDetector::DetectFromExtension(s) != GraphicsFormatType::Vector) continue;
            if (std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
        }
    }
    return out;
}

#ifdef HAS_LIBVIPS
namespace {
    // Whether a PDF is encrypted: its trailer (or cross-reference stream)
    // names an /Encrypt dictionary. Asked only after the loader refused the
    // file, to tell "it needs its password" from "it is damaged" whatever
    // the loader's words for it - poppler says "Document is encrypted" for a
    // missing and a wrong password alike. Encrypted strings and streams
    // never show the name in the clear, so where it stands is a dictionary.
    bool PdfIsEncrypted(const std::string& path) {
        std::ifstream in(PathFromUtf8(path), std::ios::binary);
        if (!in) return false;
        static const std::string kName = "/Encrypt";
        std::string carry;
        std::vector<char> chunk(1 << 20);
        while (in) {
            in.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
            const std::streamsize got = in.gcount();
            if (got <= 0) break;
            std::string window = carry;
            window.append(chunk.data(), static_cast<size_t>(got));
            size_t at = window.find(kName);
            while (at != std::string::npos) {
                // "/Encrypt" itself, not a longer name such as /EncryptMetadata.
                const size_t end = at + kName.size();
                if (end >= window.size()) break;   // decided with the next chunk
                const char next = window[end];
                if (!std::isalnum(static_cast<unsigned char>(next)) && next != '_') return true;
                at = window.find(kName, at + 1);
            }
            const size_t keep = std::min(window.size(), kName.size() + 1);
            carry = window.substr(window.size() - keep);
        }
        return false;
    }
}
#endif

VectorSourceInfo InspectVectorFile(const std::string& path, const std::string& password) {
    VectorSourceInfo info;
    const std::string ext = LowerExt(path);
    if (ext.empty()) {
        info.error = "No file extension to identify " + path + " by";
        return info;
    }

    const PipelineKind kind = PipelineKindOf(ext);
    if (kind != PipelineKind::NotPipeline && PipelineCanLoad(ext)) {
#ifdef HAS_LIBVIPS
        try {
            // libvips is lazy: this reads the header and the page count, not
            // the pixels.
            PixelFX::PFXImage probe = (kind == PipelineKind::Svg) ? PixelFX::FileIO::LoadSvg(path, 72.0, 1.0)
                                    : (kind == PipelineKind::Pdf) ? PixelFX::FileIO::LoadPdf(path, 0, 72.0, password)
                                                                  : PixelFX::FileIO::Load(path);
            info.ok = true;
            info.source = VectorRasterSource::ImagePipeline;
            info.naturalWidth = probe.Width();
            info.naturalHeight = probe.Height();
            info.provider = PipelineProvider(kind);
            if (kind == PipelineKind::Pdf) {
                try { info.pageCount = std::max(1, probe.get_int("n-pages")); }
                catch (...) { info.pageCount = 1; }
            }
            return info;
        } catch (const std::exception& e) {
            info.error = e.what();
            if (kind == PipelineKind::Pdf && PdfIsEncrypted(path)) {
                info.passwordRequired = true;
                info.passwordWrong = !password.empty();
                info.error = info.passwordWrong ? "The password is not right for " + path
                                                : path + " is password-protected: it opens with its password";
            }
            return info;
        }
#endif
    }

    if (auto plugin = VectorPluginFor(path)) {
        GraphicsFileInfo fileInfo;
        try { fileInfo = plugin->GetFileInfo(path); }
        catch (...) { fileInfo = GraphicsFileInfo(path); }
        info.ok = true;
        info.source = VectorRasterSource::GraphicsPlugin;
        info.naturalWidth = std::max(0, fileInfo.width);
        info.naturalHeight = std::max(0, fileInfo.height);
        // A plugin that reports no size, for a format a reader turns into a
        // document: the document's page is the size.
        if ((info.naturalWidth <= 0 || info.naturalHeight <= 0) && CanPreviewVectorExtension(path)) {
            if (auto doc = LoadVectorPreviewDocument(path)) {
                const Rect2Dd page = PageOf(*doc);
                if (page.width > 0 && page.height > 0 && std::isfinite(page.width) && std::isfinite(page.height)) {
                    info.naturalWidth = std::max(1, static_cast<int>(std::lround(page.width)));
                    info.naturalHeight = std::max(1, static_cast<int>(std::lround(page.height)));
                }
            }
        }
        info.provider = plugin->GetPluginName();
        return info;
    }

    info.error = "No rasterizer in this build reads ." + ext;
    return info;
}

std::shared_ptr<UCRasterLayer> RasterizeVectorFile(const std::string& path,
                                                   const VectorRasterOptions& options,
                                                   std::string& error) {
    error.clear();
    // A format the image pipeline does not take but a reader turns into a
    // document: read once, drawn at its page's size or scaled to the one
    // asked for. A plugin's element knows neither.
    {
        const PipelineKind kind = PipelineKindOf(LowerExt(path));
        const bool pipeline = kind != PipelineKind::NotPipeline && PipelineCanLoad(LowerExt(path));
        if (!pipeline && VectorPluginFor(path) && CanPreviewVectorExtension(path)) {
            if (auto doc = LoadVectorPreviewDocument(path)) {
                auto layer = RasterizeVectorDocument(*doc, options, error);
                if (layer) layer->name = StemOf(path);
                return layer;
            }
        }
    }
    const VectorSourceInfo info = InspectVectorFile(path, options.password);
    if (!info.ok) {
        error = info.error.empty() ? ("Cannot rasterize " + path) : info.error;
        return nullptr;
    }

    int w = 0, h = 0;
    ResolveTargetSize(info.naturalWidth, info.naturalHeight, options.width, options.height, w, h);
    if (w <= 0 || h <= 0) {
        error = path + " does not declare a size; choose the raster width and height";
        return nullptr;
    }
    if (!SizeIsSane(w, h, options.maxPixels, error)) return nullptr;

    std::string name = StemOf(path);

    if (info.source == VectorRasterSource::GraphicsPlugin) {
        auto plugin = VectorPluginFor(path);
        if (!plugin) {
            error = "The plugin that claimed " + path + " is no longer registered";
            return nullptr;
        }
        auto layer = RasterizeThroughPlugin(path, plugin, w, h, options.background, error);
        if (layer) layer->name = name;
        return layer;
    }

#ifdef HAS_LIBVIPS
    const PipelineKind kind = PipelineKindOf(LowerExt(path));
    const int page = std::max(0, std::min(options.page, std::max(0, info.pageCount - 1)));
    if (info.pageCount > 1) name += " page " + std::to_string(page + 1);
    try {
        PixelFX::PFXImage img = LoadAtSize(path, kind, page, info.naturalWidth, info.naturalHeight, w, h,
                                           options.password);
        auto layer = std::make_shared<UCRasterLayer>();
        if (!layer->FromPixelFX(img)) {
            error = "Could not convert the rendered " + path + " into a raster layer";
            return nullptr;
        }
        layer->name = name;
        return ApplyBackground(layer, options.background);
    } catch (const std::exception& e) {
        error = e.what();
        return nullptr;
    }
#else
    error = "Rasterizing " + path + " needs libvips (HAS_LIBVIPS)";
    return nullptr;
#endif
}

namespace {
    // How far past what an element paints its effects reach - a shadow's
    // offset and blur, a glow, a feather, an outward contour, an outer
    // bevel - in document units, its children's too. `scale` is how much
    // the transforms down to the element enlarge it at most.
    double EffectsReach(const VectorStorage::VectorElement& e, const VectorStorage::Matrix3x3& toDocument) {
        using namespace VectorStorage;
        const Matrix3x3 m = toDocument * e.Transform.value_or(Matrix3x3::Identity());
        const double scale = std::max(std::hypot(m.m[0][0], m.m[1][0]), std::hypot(m.m[0][1], m.m[1][1]));
        double reach = 0;
        const VectorEffects& fx = e.Effects;
        if (fx.Shadow) {
            const ShadowEffect& s = *fx.Shadow;
            double r = std::max(std::fabs(s.Offset.x), std::fabs(s.Offset.y)) + 2.0 * s.Blur;
            if (s.Kind == ShadowKind::Floor) {
                // Laid on the floor behind the object: sheared sideways by
                // up to its height and squashed below it.
                const Rect2Dd b = e.GetBoundingBox();
                r += std::max(b.width, b.height) * (std::fabs(s.FloorShear) + std::fabs(s.FloorSquash));
            }
            reach = std::max(reach, r);
        }
        if (fx.Feather) reach = std::max(reach, static_cast<double>(fx.Feather->Radius));
        if (fx.Contour && fx.Contour->Width > 0) reach = std::max(reach, static_cast<double>(fx.Contour->Width));
        if (fx.Bevel && fx.Bevel->Outer) reach = std::max(reach, static_cast<double>(fx.Bevel->Indent));
        reach *= scale;
        if (const auto* g = dynamic_cast<const VectorGroup*>(&e))
            for (const auto& child : g->Children)
                if (child) reach = std::max(reach, EffectsReach(*child, m));
        return reach;
    }
}

std::shared_ptr<UCRasterLayer> RasterizeVectorElements(
        const VectorStorage::VectorDocument& document,
        const std::vector<std::shared_ptr<VectorStorage::VectorElement>>& elements,
        double pixelsPerPoint,
        std::string& error,
        Rect2Dd* documentArea,
        size_t maxPixels) {
    error.clear();
    if (!(pixelsPerPoint > 0) || !std::isfinite(pixelsPerPoint)) {
        error = "The rasterization scale must be positive";
        return nullptr;
    }
    bool any = false;
    Rect2Dd bounds;
    double effects = 0;
    for (const auto& element : elements) {
        if (!element) continue;
        // What it paints, its lines included (their width, caps, joins and
        // arrowheads), through every transform.
        const Rect2Dd b = VectorEdit::PaintBounds(element);
        effects = std::max(effects, EffectsReach(*element, VectorEdit::ParentToDocument(element)));
        if (!(b.width >= 0) || !(b.height >= 0) || !std::isfinite(b.x) || !std::isfinite(b.y)) continue;
        bounds = any ? bounds.Union(b) : b;
        any = true;
    }
    if (!any) {
        error = "Nothing to rasterize";
        return nullptr;
    }

    // The bounds hold every line; the effects reach past them by as much as
    // they spread, and a margin on top covers what is measured loosely (a
    // text's glyphs, a blend's or mould's steps). Render with it and crop
    // to what was painted. The area starts on a whole pixel, so an edge on
    // a whole point stays crisp instead of smearing across two pixels.
    const double margin = 32.0 + 0.05 * std::max(bounds.width, bounds.height) + effects;
    const double left = std::floor((bounds.x - margin) * pixelsPerPoint);
    const double top = std::floor((bounds.y - margin) * pixelsPerPoint);
    const double pixelsW = std::ceil((bounds.x + bounds.width + margin) * pixelsPerPoint) - left;
    const double pixelsH = std::ceil((bounds.y + bounds.height + margin) * pixelsPerPoint) - top;
    const Rect2Dd area(left / pixelsPerPoint, top / pixelsPerPoint,
                       pixelsW / pixelsPerPoint, pixelsH / pixelsPerPoint);
    if (pixelsW > 32767 || pixelsH > 32767) {
        error = "The elements are too large to rasterize at this scale";
        return nullptr;
    }
    const int w = std::max(1, static_cast<int>(pixelsW));
    const int h = std::max(1, static_cast<int>(pixelsH));
    if (!SizeIsSane(w, h, maxPixels, error)) return nullptr;

    UCPixmap pixmap;
    if (!pixmap.Init(w, h)) {
        error = "Could not allocate a " + std::to_string(w) + " x " + std::to_string(h) + " pixel buffer";
        return nullptr;
    }
    std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(w, h), nullptr);
    if (!ctx) {
        error = "Could not create an offscreen render context";
        return nullptr;
    }
    ctx->Clear(Color(0, 0, 0, 0));
    ctx->PushState();
    ctx->Scale(pixelsPerPoint, pixelsPerPoint);
    ctx->Translate(-area.x, -area.y);

    VectorRenderer renderer;
    VectorRenderOptions options = renderer.GetOptions();
    options.EnableCulling = false;
    options.ClipToViewport = false;
    renderer.SetOptions(options);
    renderer.SetDocument(&document);
    for (const auto& element : elements) {
        if (!element) continue;
        // The renderer applies the element's own transform; its ancestors'
        // put it where it sits in the document.
        const auto toDocument = VectorEdit::ParentToDocument(element);
        ctx->PushState();
        ctx->Transform(toDocument.m[0][0], toDocument.m[1][0], toDocument.m[0][1],
                       toDocument.m[1][1], toDocument.m[0][2], toDocument.m[1][2]);
        renderer.RenderElement(ctx.get(), *element);
        ctx->PopState();
    }
    renderer.SetDocument(nullptr);
    ctx->PopState();
    ctx->FlushToSurface(pixmap.GetSurface(), Point2Dd(0, 0));
    pixmap.MarkDirty();
    pixmap.Flush();

    const uint32_t* src = pixmap.GetPixelData();
    if (!src) {
        error = "The offscreen surface exposed no pixels";
        return nullptr;
    }
    int minX = w, minY = h, maxX = -1, maxY = -1;
    for (int y = 0; y < h; ++y) {
        const uint32_t* row = src + static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            if (row[x] >> 24) {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
            }
        }
    }
    if (maxX < 0) {
        error = "The elements paint nothing visible";
        return nullptr;
    }
    if (documentArea) {
        *documentArea = Rect2Dd(area.x + minX / pixelsPerPoint, area.y + minY / pixelsPerPoint,
                                (maxX - minX + 1) / pixelsPerPoint, (maxY - minY + 1) / pixelsPerPoint);
    }
    return LayerFromPremultiplied(src, w, minX, minY, maxX - minX + 1, maxY - minY + 1, "Drawing", error);
}

std::shared_ptr<UCRasterLayer> RasterizeVectorDocument(
        const VectorStorage::VectorDocument& document,
        const VectorRasterOptions& options,
        std::string& error) {
    error.clear();
    Rect2Dd page = document.ViewBox;
    if (!(page.width > 0) || !(page.height > 0)) page = Rect2Dd(0, 0, document.Size.width, document.Size.height);
    if (!(page.width > 0) || !(page.height > 0) || !std::isfinite(page.width) || !std::isfinite(page.height) ||
        !std::isfinite(page.x) || !std::isfinite(page.y)) {
        error = "The drawing has no page size";
        return nullptr;
    }
    int w = 0, h = 0;
    ResolveTargetSize(std::max(1, static_cast<int>(std::lround(page.width))),
                      std::max(1, static_cast<int>(std::lround(page.height))),
                      options.width, options.height, w, h);
    if (!SizeIsSane(w, h, options.maxPixels, error)) return nullptr;

    UCPixmap pixmap;
    if (!pixmap.Init(w, h)) {
        error = "Could not allocate a " + std::to_string(w) + " x " + std::to_string(h) + " pixel buffer";
        return nullptr;
    }
    std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(w, h), nullptr);
    if (!ctx) {
        error = "Could not create an offscreen render context";
        return nullptr;
    }
    ctx->Clear(Color(0, 0, 0, 0));
    ctx->PushState();
    // The page onto the pixels, each side on its own: the size is the one
    // chosen, whatever the page's shape. No viewport for the renderer, so it
    // adds no fit of its own.
    ctx->Scale(w / page.width, h / page.height);
    ctx->Translate(-page.x, -page.y);
    VectorRenderer renderer;
    VectorRenderOptions renderOptions = renderer.GetOptions();
    renderOptions.EnableCulling = false;
    renderOptions.ClipToViewport = false;
    renderOptions.ViewportBounds = Rect2Dd();
    renderer.SetOptions(renderOptions);
    renderer.RenderDocument(ctx.get(), document);
    ctx->PopState();
    ctx->FlushToSurface(pixmap.GetSurface(), Point2Dd(0, 0));
    pixmap.MarkDirty();
    pixmap.Flush();

    const uint32_t* src = pixmap.GetPixelData();
    if (!src) {
        error = "The offscreen surface exposed no pixels";
        return nullptr;
    }
    auto layer = LayerFromPremultiplied(src, w, 0, 0, w, h,
                                        document.Title.empty() ? std::string("Drawing") : document.Title, error);
    return layer ? ApplyBackground(layer, options.background) : nullptr;
}

} // namespace UltraCanvas
