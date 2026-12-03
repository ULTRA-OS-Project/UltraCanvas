// Tests/XARProbeTest.cpp
// Parses XAR files through the XAR plugin's XARDocument and reports what the
// parser understood: document metadata, the node tree by type, and the parse
// diagnostics (records dispatched, unhandled record tags, warnings).
//
// This is the triage tool for "the file displays wrong": an unhandled tag the
// file leans on is a feature to implement; a warning is a parse defect; a
// node-type count of zero where the drawing clearly has such objects points
// at the matching Parse*Record handler.
//
// Usage: XARProbeTest [--render <outdir>] [file.xar ...]
// With no arguments it probes the repo samples (media/vector/XAR/*.xar). Exit code
// is the number of files that failed to load, so it doubles as a regression
// test: the shipped samples must always parse.
//
// --render <outdir> additionally rasterizes each file through the real
// render context into <outdir>/<stem>.png (longest side capped at 1600 px),
// so the renderer's output can be compared against reference screenshots.
// Available when the build has cairo (XARPROBE_HAVE_CAIRO).
//
// With the Vector plugin in the build (XARPROBE_HAVE_VECTOR) --render also
// writes <outdir>/<stem>-model.png: the file read by the XAR converter into a
// VectorDocument and drawn by the vector renderer - the path the Filer's
// preview pane, the media viewer and ArtCreator take. The two pictures differ
// wherever the converter approximates (it reports what in "converter:" lines).
// Version: 1.3.0 - probes text_test_2.xar with the other samples
// Version: 1.2.0 - --render also draws the converted VectorDocument (<stem>-model.png)
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "../UltraCanvas/Plugins/Vector/XAR/UltraCanvasXARPlugin.h"

#ifdef XARPROBE_HAVE_CAIRO
#include <cairo.h>
#endif
#ifdef XARPROBE_HAVE_VECTOR
#include "../UltraCanvas/Plugins/Vector/UltraCanvasXARConverter.h"
#include "DataFormats/UltraCanvasVectorRenderer.h"
#endif

#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

const char* NodeTypeName(XARNodeType t) {
    switch (t) {
        case XARNodeType::Document:       return "Document";
        case XARNodeType::Chapter:        return "Chapter";
        case XARNodeType::Spread:         return "Spread";
        case XARNodeType::Layer:          return "Layer";
        case XARNodeType::Page:           return "Page";
        case XARNodeType::Group:          return "Group";
        case XARNodeType::Path:           return "Path";
        case XARNodeType::Rectangle:      return "Rectangle";
        case XARNodeType::Ellipse:        return "Ellipse";
        case XARNodeType::Polygon:        return "Polygon";
        case XARNodeType::Text:           return "Text";
        case XARNodeType::TextStory:      return "TextStory";
        case XARNodeType::TextLine:       return "TextLine";
        case XARNodeType::TextString:     return "TextString";
        case XARNodeType::TextKern:       return "TextKern";
        case XARNodeType::Bitmap:         return "Bitmap";
        case XARNodeType::ContonedBitmap: return "ContonedBitmap";
        case XARNodeType::Blend:          return "Blend";
        case XARNodeType::Mould:          return "Mould";
        case XARNodeType::Bevel:          return "Bevel";
        case XARNodeType::Contour:        return "Contour";
        case XARNodeType::Shadow:         return "Shadow";
        case XARNodeType::ClipView:       return "ClipView";
        case XARNodeType::Feather:        return "Feather";
        case XARNodeType::LiveEffect:     return "LiveEffect";
        case XARNodeType::Brush:          return "Brush";
        case XARNodeType::Unknown:        return "Unknown";
        case XARNodeType::ClipViewMarker: return "ClipViewMarker";
        case XARNodeType::ContourSteps:   return "ContourSteps";
        case XARNodeType::Blender:        return "Blender";
        case XARNodeType::MouldPath:      return "MouldPath";
        case XARNodeType::MouldGroup:     return "MouldGroup";
        case XARNodeType::BevelInk:       return "BevelInk";
        case XARNodeType::Extrude:        return "Extrude";
        case XARNodeType::Skipped:        return "Skipped";
    }
    return "?";
}

void CountNodes(const XARNodePtr& node, std::map<XARNodeType, size_t>& counts,
                size_t& total, size_t& maxDepth, size_t depth) {
    if (!node) return;
    counts[node->type]++;
    total++;
    if (depth > maxDepth) maxDepth = depth;
    for (const auto& child : node->children) {
        CountNodes(child, counts, total, maxDepth, depth + 1);
    }
}

std::string FileStem(const std::string& path) {
    std::string stem = path;
    size_t slash = stem.find_last_of("/\\");
    if (slash != std::string::npos) stem = stem.substr(slash + 1);
    size_t dot = stem.find_last_of('.');
    if (dot != std::string::npos) stem = stem.substr(0, dot);
    return stem;
}

// Rasterize the document into outDir/<stem>.png through the real render
// context, longest side capped at 1600 px. Returns false when rendering is
// unavailable or fails; probing continues either way.
bool RenderToPng(XARDocument& doc, const std::string& srcPath, const std::string& outDir) {
#ifndef XARPROBE_HAVE_CAIRO
    (void)doc; (void)srcPath; (void)outDir;
    std::printf("  render: unavailable (built without cairo)\n");
    return false;
#else
    bool allOk = true;
    const int pages = doc.GetPageCount();
    for (int page = 0; page < pages; ++page) {
        float w = doc.GetPageWidth(page), h = doc.GetPageHeight(page);
        if (w <= 0 || h <= 0) {
            std::printf("  render: page %d skipped (no size)\n", page + 1);
            allOk = false;
            continue;
        }
        const float cap = 1600.0f;
        float s = std::min(1.0f, cap / std::max(w, h));
        int pw = std::max(1, static_cast<int>(w * s + 0.5f));
        int ph = std::max(1, static_cast<int>(h * s + 0.5f));

        auto ctx = CreateRenderContext(Size2Di(pw, ph), nullptr);
        if (!ctx) {
            std::printf("  render: failed to create offscreen context\n");
            return false;
        }

        // White page behind the drawing, like the on-screen element
        ctx->SetFillPaint(Color(255, 255, 255, 255));
        ctx->FillRectangle(Rect2Di(0, 0, pw, ph));

        // Pre-scale the context and render at scale 1 so every coordinate,
        // including the document's internal Y-flip, scales consistently.
        ctx->PushState();
        ctx->Scale(s, s);
        doc.RenderPage(ctx.get(), page, 1.0f);
        ctx->PopState();

        cairo_t* cr = static_cast<cairo_t*>(ctx->GetNativeContext());
        if (!cr) {
            std::printf("  render: no native context\n");
            return false;
        }
        cairo_surface_t* surface = cairo_get_target(cr);
        cairo_surface_flush(surface);
        if (cairo_status(cr) != CAIRO_STATUS_SUCCESS) {
            std::printf("  render: page %d context error: %s\n", page + 1,
                        cairo_status_to_string(cairo_status(cr)));
        }
        std::string outPath = outDir + "/" + FileStem(srcPath) +
                (page == 0 ? std::string() : "-p" + std::to_string(page + 1)) + ".png";
        cairo_status_t ws = cairo_surface_write_to_png(surface, outPath.c_str());
        if (ws != CAIRO_STATUS_SUCCESS) {
            std::printf("  render: failed to write %s: %s\n", outPath.c_str(),
                        cairo_status_to_string(ws));
            allOk = false;
            continue;
        }
        std::printf("  render: %s (%dx%d)\n", outPath.c_str(), pw, ph);
    }
    return allOk;
#endif
}

// The XAR converter's VectorDocument, drawn by the vector renderer into
// outDir/<stem>-model.png at the same size RenderToPng uses for page 1.
bool RenderModelToPng(const std::string& srcPath, const std::string& outDir) {
#if !defined(XARPROBE_HAVE_CAIRO) || !defined(XARPROBE_HAVE_VECTOR)
    (void)srcPath; (void)outDir;
    return false;
#else
    using namespace UltraCanvas::VectorConverter;
    XARConverter converter;
    std::vector<std::string> notes;
    ConversionOptions options;
    options.WarningCallback = [&notes](const std::string& w) { notes.push_back(w); };
    auto document = converter.Import(srcPath, options);
    for (const auto& n : notes) std::printf("  converter: %s\n", n.c_str());
    if (!document) {
        std::printf("  render (model): the converter read nothing\n");
        return false;
    }
    const double w = document->Size.width, h = document->Size.height;
    if (w <= 0 || h <= 0) return false;
    const double cap = 1600.0;
    const double s = std::min(1.0, cap / std::max(w, h));
    const int pw = std::max(1, static_cast<int>(w * s + 0.5));
    const int ph = std::max(1, static_cast<int>(h * s + 0.5));
    auto ctx = CreateRenderContext(Size2Di(pw, ph), nullptr);
    if (!ctx) return false;
    ctx->SetFillPaint(Color(255, 255, 255, 255));
    ctx->FillRectangle(Rect2Di(0, 0, pw, ph));
    ctx->PushState();
    ctx->Scale(static_cast<float>(s), static_cast<float>(s));
    VectorRenderer renderer;
    renderer.RenderDocument(ctx.get(), *document);
    ctx->PopState();
    cairo_t* cr = static_cast<cairo_t*>(ctx->GetNativeContext());
    if (!cr) return false;
    cairo_surface_t* surface = cairo_get_target(cr);
    cairo_surface_flush(surface);
    const std::string outPath = outDir + "/" + FileStem(srcPath) + "-model.png";
    if (cairo_surface_write_to_png(surface, outPath.c_str()) != CAIRO_STATUS_SUCCESS) {
        std::printf("  render (model): failed to write %s\n", outPath.c_str());
        return false;
    }
    std::printf("  render (model): %s (%dx%d)\n", outPath.c_str(), pw, ph);
    return true;
#endif
}

bool ProbeFile(const std::string& path, const std::string& renderDir) {
    std::printf("== %s ==\n", path.c_str());

    XARDocument doc;
    bool loaded = doc.LoadFromFile(path);
    const auto& diag = doc.GetDiagnostics();

    if (!loaded) {
        std::printf("  LOAD FAILED\n");
        for (const auto& w : diag.warnings) {
            std::printf("  warning: %s\n", w.c_str());
        }
        std::printf("\n");
        return false;
    }

    std::printf("  file type: %s, producer: %s %s (build %s)\n",
                doc.GetFileType().c_str(), doc.GetProducer().c_str(),
                doc.GetProducerVersion().c_str(), doc.GetProducerBuild().c_str());
    std::printf("  document size: %.1f x %.1f px\n", doc.GetWidth(), doc.GetHeight());
    std::printf("  records dispatched: %zu\n", diag.recordCount);

    std::map<XARNodeType, size_t> counts;
    size_t total = 0, maxDepth = 0;
    CountNodes(doc.GetRoot(), counts, total, maxDepth, 0);
    std::printf("  node tree: %zu nodes, depth %zu\n", total, maxDepth);
    for (const auto& [type, count] : counts) {
        std::printf("    %-15s %zu\n", NodeTypeName(type), count);
    }

    if (!diag.unhandledTags.empty()) {
        // Sorted for stable, comparable output
        std::map<uint32_t, size_t> sorted(diag.unhandledTags.begin(),
                                          diag.unhandledTags.end());
        std::printf("  unhandled record tags: %zu distinct\n", sorted.size());
        for (const auto& [tag, count] : sorted) {
            std::printf("    tag %5u (0x%04X)  x%zu\n", tag, tag, count);
        }
    } else {
        std::printf("  unhandled record tags: none\n");
    }

    if (diag.atomicRecordsHidden > 0) {
        std::printf("  unknown atomic records (read, not drawn): %zu\n",
                    diag.atomicRecordsHidden);
    }

    for (const auto& w : diag.warnings) {
        std::printf("  warning: %s\n", w.c_str());
    }

    if (!renderDir.empty()) {
        RenderToPng(doc, path, renderDir);
        RenderModelToPng(path, renderDir);
    }

    std::printf("\n");
    return true;
}

} // namespace

int main(int argc, char** argv) {
    // Bitmap fills decode through UCImage, which needs the image subsystem
    // (vips) initialized — normally the application's job.
    UCImage::InitializeImageSubsysterm(argv[0]);

    std::string renderDir;
    std::vector<std::string> files;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--render" && i + 1 < argc) {
            renderDir = argv[++i];
        } else {
            files.push_back(arg);
        }
    }
    if (files.empty()) {
#ifdef XAR_SAMPLES_DIR
        files.push_back(std::string(XAR_SAMPLES_DIR) + "/Midget.xar");
        files.push_back(std::string(XAR_SAMPLES_DIR) + "/Apple5.xar");
        files.push_back(std::string(XAR_SAMPLES_DIR) + "/Backside.xar");
        files.push_back(std::string(XAR_SAMPLES_DIR) + "/text_test_2.xar");
#else
        std::printf("usage: XARProbeTest file.xar [file.xar ...]\n");
        return 2;
#endif
    }

    int failures = 0;
    for (const auto& f : files) {
        if (!ProbeFile(f, renderDir)) ++failures;
    }
    std::printf("%d of %zu file(s) failed to load\n", failures, files.size());
    return failures;
}
