// include/UltraCanvasVectorPreview.h
// The seam that lets core display a vector drawing it cannot itself read.
//
// Core owns the vector document model (DataFormats/UltraCanvasVectorStorage.h)
// and the renderer that draws one (DataFormats/UltraCanvasVectorRenderer.h),
// but not a single reader: SVG, XAR, EMF, WMF, DXF and the DWG family all
// live in the Vector plugin, which links *against* core. So the media viewer
// and the Filer could only ever show a vector file two ways - rasterized by
// libvips (svg/svgz, and eps/ps on a build with a PostScript loader) or as
// the preview bitmap some formats store inside themselves. A drawing that is
// neither, a DXF or a DWG, showed nothing at all, although the framework had
// read it perfectly well in the next process over.
//
// This inverts that without inverting the dependency, exactly as
// UltraCanvasModelPreview.h does for 3D formats: core declares what it wants -
// "turn this path into a VectorDocument", "is this one you read" - and
// RegisterVectorFormatsPlugin() installs an implementation on the way in. No
// provider means no answers, which is what a build with
// ULTRACANVAS_PLUGIN_VECTOR=OFF gets and what every caller got before.
//
// A provider hands back a VectorDocument rather than pixels: the document is
// resolution-independent, so one read serves a 32-pixel icon and a full-width
// detail pane, and the caller picks the size. RenderVectorPreviewPixmap()
// below is the drawing half, shared by every caller that wants an image.
//
// Version: 1.4.0 - pages: ImportPages, PagedSaveExtensions and SavePages, and
//                 ImportVectorPages / ExportVectorPages for a drawing with pages
// Version: 1.3.0 - ImportExtensions: formats opened for editing but never
//                 previewed as drawings (PDF, which has viewers of its own)
// Version: 1.2.0 - LoadFromMemory: a drawing from bytes, for an SVG that arrived
//                 without a file (UCImage::LoadFromMemory)
// Version: 1.1.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework
#pragma once

#ifndef ULTRACANVAS_VECTOR_PREVIEW_H
#define ULTRACANVAS_VECTOR_PREVIEW_H

#include "DataFormats/UltraCanvasVectorStorage.h"
#include "UltraCanvasImage.h"   // UCPixmap

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

// What a provider must answer.
struct VectorPreviewProvider {
    // Every extension this provider reads, lowercase and without a dot. Used
    // to decide whether a file is a drawing at all, so it must not name
    // extensions the provider would then refuse.
    std::function<std::vector<std::string>()> Extensions;

    // Reads `path` into a document, or returns null. Never throws.
    std::function<std::shared_ptr<VectorStorage::VectorDocument>(
            const std::string& path)> Load;

    // Optional: claims a file the Extensions() list does not cover - a
    // suffix the provider reads without advertising it, or one only the
    // file's own header can settle. A DWG copied to .bak is a drawing and a
    // text editor's .bak is not, and nothing but the first six bytes tells
    // them apart, so that question cannot be answered from `Extensions`
    // alone. Asked only after Extensions() has said no, and expected to cost
    // a name comparison or a header read, never a full parse.
    std::function<bool(const std::string& path)> ClaimsFile;

    // Optional: reads a drawing from bytes already in memory - a picture in
    // a mail, a clipboard paste - in the format `extension` names (lowercase
    // or not, with or without a dot). Null when the format has no reader
    // from memory or the bytes are not that format. Never throws.
    std::function<std::shared_ptr<VectorStorage::VectorDocument>(
            const std::string& extension, const uint8_t* data, size_t size)> LoadFromMemory;

    // ----- Optional: the editing half, reached through UltraCanvasFileLoader -----
    // A reader's or writer's notes ("CSS stylesheets are not supported", "a
    // blend was flattened") go to `note`, one call per note.
    using NoteFn = std::function<void(const std::string&)>;

    // Load(), with the reader's notes. Absent: Load() is used, without notes.
    std::function<std::shared_ptr<VectorStorage::VectorDocument>(
            const std::string& path, const NoteFn& note)> Import;

    // Optional: extensions Import() reads although Extensions() leaves them
    // out - a format a drawing program opens, but that the media viewer, the
    // Filer and the image loader show some other way. A PDF is a drawing to
    // ArtCreator, and a document with pages to everything that previews: it
    // must not become a "vector file" there. Lowercase, without a dot.
    std::function<std::vector<std::string>()> ImportExtensions;

    // Every extension Save() writes, lowercase and without a dot.
    std::function<std::vector<std::string>()> SaveExtensions;

    // Writes the document in the format the path's extension names.
    std::function<bool(const VectorStorage::VectorDocument& document,
                       const std::string& path, const NoteFn& note)> Save;

    // ----- Optional: pages, for a drawing program that keeps them -----
    // Every page of `path`, in order, each a document on its own page format
    // (XAR's spreads, PDF's pages). Absent: Import() as the only page.
    std::function<std::vector<std::shared_ptr<VectorStorage::VectorDocument>>(
            const std::string& path, const NoteFn& note)> ImportPages;
    // The extensions SavePages() writes every page to, lowercase, undotted.
    std::function<std::vector<std::string>()> PagedSaveExtensions;
    // Writes `pages` in order, each a page, in the format the path names.
    std::function<bool(const std::vector<const VectorStorage::VectorDocument*>& pages,
                       const std::string& path, const NoteFn& note)> SavePages;

    bool Valid() const { return Extensions && Load; }
};

// Installs the provider. Called by RegisterVectorFormatsPlugin(); an
// application that registers no plugins never calls it. Passing an invalid
// provider clears it.
void SetVectorPreviewProvider(VectorPreviewProvider provider);

// ===== WHAT CORE ASKS =====

// True when this build can turn the extension into a drawing. `extension` may
// carry a leading dot and any case, or be a whole path - and when it is a path
// that exists, a provider's ClaimsFile() gets a look at content-decided
// formats too.
bool CanPreviewVectorExtension(const std::string& extensionOrPath);

// Every extension CanPreviewVectorExtension() answers true for, lowercase and
// without a dot, sorted and deduplicated. Content-decided formats are not in
// it - by definition they have no extension to list.
std::vector<std::string> PreviewableVectorExtensions();

// Reads a drawing, or returns null when nothing in this build reads it.
std::shared_ptr<VectorStorage::VectorDocument> LoadVectorPreviewDocument(
        const std::string& path);

// Reads a drawing from bytes in the format `extension` names ("svg"), or
// returns null when nothing in this build reads that format from memory.
std::shared_ptr<VectorStorage::VectorDocument> LoadVectorPreviewDocumentFromMemory(
        const std::string& extension, const uint8_t* data, size_t size);

// ===== WHAT AN EDITOR ASKS =====
// The same provider's full read and its write, for UltraCanvasFileLoader's
// LoadVectorDocument / SaveVectorDocument. Applications call those, not these.

// True when ImportVectorDocument() reads the extension or path: what
// CanPreviewVectorExtension() says yes to, and the provider's
// ImportExtensions() besides.
bool CanImportVectorExtension(const std::string& extensionOrPath);

// Every extension CanImportVectorExtension() answers true for, sorted,
// lowercase, undotted.
std::vector<std::string> ImportableVectorExtensions();

// Reads a drawing with the reader's notes; null when nothing reads it.
std::shared_ptr<VectorStorage::VectorDocument> ImportVectorDocument(
        const std::string& path, const VectorPreviewProvider::NoteFn& note);

// Every extension ExportVectorDocument() writes, sorted, lowercase, undotted.
std::vector<std::string> SavableVectorExtensions();

// Writes a drawing in the format the path's extension names. False when no
// writer handles the extension or the write fails.
bool ExportVectorDocument(const VectorStorage::VectorDocument& document,
                          const std::string& path,
                          const VectorPreviewProvider::NoteFn& note);

// Every page of `path` (ImportPages, else Import as the one page); empty when
// nothing reads it.
std::vector<std::shared_ptr<VectorStorage::VectorDocument>> ImportVectorPages(
        const std::string& path, const VectorPreviewProvider::NoteFn& note);

// Every extension ExportVectorPages() keeps pages in, sorted, lowercase,
// undotted: a subset of SavableVectorExtensions().
std::vector<std::string> PagedVectorSaveExtensions();

// Writes every page in a format with pages (PagedVectorSaveExtensions); a
// single page in any format ExportVectorDocument() writes. False for more
// than one page in a format without pages, or when the write fails.
bool ExportVectorPages(const std::vector<const VectorStorage::VectorDocument*>& pages,
                       const std::string& path,
                       const VectorPreviewProvider::NoteFn& note);

// Draws a document into a pixmap of `w` x `h` logical pixels (`scale` is the
// display scale, so the pixmap comes back `w * scale` wide). The drawing is
// fitted to the box and centred, keeping its aspect ratio; `background` is
// painted underneath - transparent by default, which is what a thumbnail tile
// and a preview pane both want. Null when the size is unusable or no render
// context could be made.
std::shared_ptr<UCPixmap> RenderVectorDocumentPixmap(
        const VectorStorage::VectorDocument& document, int w, int h,
        float scale = 1.0f, const Color& background = Color(0, 0, 0, 0));

// The two halves together: read `path` and draw it. Null when the file cannot
// be read or holds nothing to draw.
std::shared_ptr<UCPixmap> RenderVectorPreviewPixmap(const std::string& path,
                                                    int w, int h,
                                                    float scale = 1.0f);

} // namespace UltraCanvas

#endif // ULTRACANVAS_VECTOR_PREVIEW_H
