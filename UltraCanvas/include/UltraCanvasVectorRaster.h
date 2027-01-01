// include/UltraCanvasVectorRaster.h
// Turning vector artwork into pixels: inspect a vector file for its natural
// size and page count, then rasterize it into an editable UCRasterLayer at a
// chosen pixel size - or rasterize some elements of a drawing that is already
// loaded (RasterizeVectorElements), which is how a drawing program's copy
// gives other programs a picture.
//
// Two rasterizers sit behind one call, picked per file:
//
//   ImagePipeline  — libvips: svgload (librsvg) for SVG/SVGZ, pdfload for
//                    PDF/AI, and whatever PostScript delegate the libvips
//                    build has for EPS/PS. Rendering happens *at* the
//                    requested size, so the result is resolution-independent
//                    rather than an upscaled thumbnail.
//   GraphicsPlugin — any extension a registered IGraphicsPlugin claims
//                    (the Vector plugin's DXF / DWG / EMF / WMF / XAR, the
//                    CDR and XAR viewer plugins, ...). The plugin's element
//                    is rendered into an offscreen render context and the
//                    pixels are read back.
//
// Which one applies to a given file — and whether this build can rasterize it
// at all — is what InspectVectorFile() reports; nothing here throws.
// Version: 1.4.0 - LockVectorDrawing: one worker thread draws at a time, whoever started it
// Version: 1.3.1 - RasterizeVectorElements keeps every line and effect: the area is
//                  measured from PaintBounds plus the effects' reach
// Version: 1.3.0 - password-protected PDFs: VectorRasterOptions::password,
//                  InspectVectorFile(path, password), VectorSourceInfo::passwordRequired /
//                  passwordWrong
// Version: 1.2.0 - RasterizeVectorDocument: a whole page at any size
// Version: 1.1.0 - RasterizeVectorElements
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasRasterLayer.h"

#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace UltraCanvas {

namespace VectorStorage {
    class VectorDocument;
    class VectorElement;
}

// ===== WHICH RASTERIZER HANDLES A FILE =====
enum class VectorRasterSource {
    // Named Unsupported rather than None: X11 defines None as a macro.
    Unsupported,     // not a vector file, or no rasterizer in this build
    ImagePipeline,   // libvips: svgload / pdfload / PostScript delegate
    GraphicsPlugin   // a registered IGraphicsPlugin element, rendered offscreen
};

const char* VectorRasterSourceName(VectorRasterSource source);

// ===== WHAT A VECTOR FILE SAYS ABOUT ITSELF =====
// `naturalWidth` / `naturalHeight` are the size the artwork asks to be drawn
// at, in pixels (SVG user units; PDF points at 72 dpi), and are the sensible
// default raster size. They are 0 when the source cannot be measured without
// rendering it, in which case a caller must choose a size itself.
struct VectorSourceInfo {
    bool ok = false;                                     // this build can rasterize it
    VectorRasterSource source = VectorRasterSource::Unsupported;
    int naturalWidth = 0;
    int naturalHeight = 0;
    int pageCount = 1;                                   // > 1 only for paged sources (PDF)
    std::string provider;                                // human-readable, for status lines
    std::string error;                                   // why `ok` is false
    // A password-protected PDF (or .ai) that does not open without its
    // password: `ok` is false and `passwordRequired` true - ask for it and
    // inspect again with it. `passwordWrong` when the one given does not
    // open it either.
    bool passwordRequired = false;
    bool passwordWrong = false;
};

// ===== DRAWING OFF THE UI THREAD =====
// Held around everything below that draws, by a caller on a worker thread:
// drawing a document or a plugin's element goes through a render context, and
// the text in it through the process-wide font machinery, so two workers do
// not draw at once. UltraCanvasFilerWidget's thumbnails and
// UltraCanvasFileLoader::LoadPicture take it.
std::unique_lock<std::mutex> LockVectorDrawing();

// ===== HOW TO RASTERIZE IT =====
// `width` / `height` are the wanted pixel size; either or both may be 0, in
// which case the missing one follows the natural aspect ratio (both 0 means
// the natural size). `background` is painted underneath — the default is
// transparent, so an SVG with no backdrop keeps its alpha.
struct VectorRasterOptions {
    int width = 0;
    int height = 0;
    int page = 0;                                    // paged sources; 0-based
    RasterPixel background = RasterPixel(0, 0, 0, 0);
    std::string password;                            // a password-protected PDF's
    // Refuses anything larger, so a stray "×100" cannot ask for a 40 GB
    // buffer. Counted on the target size, not the file.
    size_t maxPixels = 256u * 1024u * 1024u;
};

// True for an extension this build can rasterize — the cheap check a file
// dialog or a drop handler makes before doing any work. It answers for the
// *extension*, so an unreadable or corrupt file still comes back true; only
// InspectVectorFile() opens the file.
bool IsVectorGraphicsPath(const std::string& path);

// Every extension IsVectorGraphicsPath() accepts in this build (lowercase, no
// dot), in no particular order. Depends on the libvips build and on which
// graphics plugins the application has registered, so it is a runtime answer.
std::vector<std::string> GetVectorRasterExtensions();

// Opens the file far enough to report its natural size and page count.
// `password` opens a password-protected PDF; without it (or with a wrong
// one) such a file reports passwordRequired (passwordWrong).
VectorSourceInfo InspectVectorFile(const std::string& path,
                                   const std::string& password = std::string());

// Rasterizes `path` into a fresh layer, or returns null and fills `error`.
// The layer is named after the file (page number appended for a paged source)
// so it reads sensibly in a layer list. A password-protected PDF needs
// `options.password`; InspectVectorFile says whether it does.
std::shared_ptr<UCRasterLayer> RasterizeVectorFile(const std::string& path,
                                                   const VectorRasterOptions& options,
                                                   std::string& error);

// ===== ELEMENTS OF A LOADED DRAWING =====
// Rasterizes `elements` of `document` - an editor's selection, say - into a
// fresh layer at `pixelsPerPoint` pixels per document point (1 gives a pixel
// a point, the size RasterizeVectorFile renders a drawing at naturally). Each
// element is drawn where it sits in the document, its ancestors' transforms
// applied, in the order given, over a transparent background; definitions
// (gradients, clip paths, symbols) resolve against `document`. The layer is
// cropped to the pixels the elements paint: the area drawn holds every line
// (its width, caps, joins and arrowheads - VectorEdit::PaintBounds) and
// reaches as far as the shadows, glows, feathers, contours and outer bevels
// spread, so none of them is cut off, and empty margin is not kept.
// `documentArea`, when given, receives the document rectangle the layer
// covers. Null with `error` set when there is nothing visible to draw or the
// result would be larger than `maxPixels`.
std::shared_ptr<UCRasterLayer> RasterizeVectorElements(
        const VectorStorage::VectorDocument& document,
        const std::vector<std::shared_ptr<VectorStorage::VectorElement>>& elements,
        double pixelsPerPoint,
        std::string& error,
        Rect2Dd* documentArea = nullptr,
        size_t maxPixels = 64u * 1024u * 1024u);

// ===== A LOADED DRAWING'S PAGE =====
// The whole page of `document` - its view box, or 0,0 to its Size where it
// has none - drawn at `options.width` x `options.height` pixels: what a
// drawing program exports as a bitmap. A drawing has no pixel size of its
// own, so it is drawn at the size asked for, sharp at any; a side left 0
// follows the page's shape, and both 0 give a pixel a document unit. Width
// and height scale independently, so a size in another shape than the page
// stretches it. The document's own background colour is drawn, and
// `options.background` under it (transparent by default, so a drawing on no
// background keeps its alpha). Null with `error` set when the document has no
// page size or the size is refused (`options.maxPixels`).
std::shared_ptr<UCRasterLayer> RasterizeVectorDocument(
        const VectorStorage::VectorDocument& document,
        const VectorRasterOptions& options,
        std::string& error);

} // namespace UltraCanvas
