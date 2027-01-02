// core/UltraCanvasRasterDocument.cpp
// Layer stack, selection, undo / redo, cached composite and file IO of a
// raster document.
//
// Undo policy: pixel edits snapshot one rectangle of one layer (before /
// after); structural edits record the layer *list* before and after. To
// keep that cheap, structural operations never modify a layer object in
// place — they replace it with a new object — so unchanged layers are shared
// between the snapshots and cost nothing. Attribute edits (name, opacity,
// visibility, blend, lock) record just the attribute set.
//
// Text layers: a pixel edit takes the text off the layer in place and keeps
// it in its undo entry (RasterUndoEntry::textBefore), the same way it keeps
// the pixels; structural operations carry the text with the layer objects
// they share or replace.
// Author: UltraCanvas Framework

#include "UltraCanvasRasterDocument.h"
#include "UltraLocalisation/UltraLocalisation.h"   // the undo entries' names
#include "UltraCanvasRichDocument.h"
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"
#include "UltraCanvasZipPackage.h"
#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasFileLoader.h"   // the user's save settings per format
#include "UltraCanvasUCDContainer.h"
#include "UltraCrypt/UltraCryptCore.h"   // the *.ucd password's secure buffer

#include "miniz.h"   // the *.ucd thumbnail's PNG

#ifdef HAS_LIBVIPS
#include "PixelFX/PixelFX.h"
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasFileError.h"   // FileWriteFailureReason
#include <cerrno>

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

    // A text layer's words go into a project as an OpenDocument text: the
    // framework's word-processing format, which keeps every run's font,
    // size and colour, the paragraphs' alignment and spacing, lists, tables
    // and pictures - and opens in any word processor. Its reader and writer
    // work on files, so the bytes pass through a temporary one (an internal
    // file of the program's, never one the user chose).
    std::filesystem::path TemporaryOdtPath() {
        static std::atomic<unsigned> counter{0};
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        return std::filesystem::temp_directory_path() /
               PathFromUtf8("ucraster-text-" + std::to_string(stamp) + "-" +
                            std::to_string(counter.fetch_add(1)) + ".odt");
    }

    bool RichDocumentToOdt(const UCRichDocument& document, std::vector<uint8_t>& bytes, std::string& error) {
        std::error_code ec;
        const std::filesystem::path file = TemporaryOdtPath();
        bool ok = UCWordDocumentIO::SaveOdt(PathToUtf8(file), document, error);
        if (ok) {
            std::ifstream in(file, std::ios::binary);
            bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            ok = !bytes.empty();
            if (!ok) error = Tr("Could not read the text back");
        }
        std::filesystem::remove(file, ec);
        return ok;
    }

    bool RichDocumentFromOdt(const std::vector<uint8_t>& bytes, UCRichDocument& document, std::string& error) {
        std::error_code ec;
        const std::filesystem::path file = TemporaryOdtPath();
        bool ok;
        {
            std::ofstream out(file, std::ios::binary);
            out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            ok = static_cast<bool>(out);
        }
        ok = ok && UCWordDocumentIO::LoadOdt(PathToUtf8(file), document, error);
        std::filesystem::remove(file, ec);
        return ok;
    }

    Rect2Di UnionRect(const Rect2Di& a, const Rect2Di& b) {
        if (a.width <= 0 || a.height <= 0) return b;
        if (b.width <= 0 || b.height <= 0) return a;
        const int x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y);
        const int x1 = std::max(a.x + a.width, b.x + b.width);
        const int y1 = std::max(a.y + a.height, b.y + b.height);
        return Rect2Di(x0, y0, x1 - x0, y1 - y0);
    }
}

size_t RasterUndoEntry::Bytes() const {
    size_t n = before.size() + after.size() + sizeof(*this);
    // Shared layer objects are counted once per entry on the assumption
    // that structural entries mostly share; the budget is a guide, not an
    // accounting.
    for (const auto& l : layersBefore) if (l) n += l->DataSize() / 8;
    for (const auto& l : layersAfter)  if (l) n += l->DataSize() / 8;
    if (selectionBefore) n += selectionBefore->GetMask().size();
    if (selectionAfter)  n += selectionAfter->GetMask().size();
    return n;
}

// ===========================================================================
// CONSTRUCTION
// ===========================================================================

UCRasterDocument::UCRasterDocument(int w, int h, const RasterPixel& background)
    : width(std::max(1, w)), height(std::max(1, h)), selection(std::max(1, w), std::max(1, h)) {
    layers.push_back(std::make_shared<UCRasterLayer>(width, height, background, TrC("layer name", "Background")));
    activeLayer = 0;
}

std::shared_ptr<UCRasterLayer> UCRasterDocument::GetLayer(int index) const {
    if (index < 0 || index >= static_cast<int>(layers.size())) return nullptr;
    return layers[static_cast<size_t>(index)];
}

void UCRasterDocument::SetActiveLayerIndex(int index) {
    if (layers.empty()) { activeLayer = 0; return; }
    index = std::clamp(index, 0, static_cast<int>(layers.size()) - 1);
    if (index == activeLayer) return;
    activeLayer = index;
    EmitStructure();
}

void UCRasterDocument::SetModified(bool m) {
    if (modified == m) return;
    modified = m;
    EmitState();
}

// ===== NOTIFICATIONS =====
// The slot first, then every listener - on a copy of the list, so a
// callback that removes its own listener (or adds one) does not pull the
// list out from under the loop.

UCRasterDocument::ListenerId UCRasterDocument::AddListener(Listener listener) {
    const ListenerId id = nextListenerId++;
    listeners.emplace_back(id, std::move(listener));
    return id;
}

void UCRasterDocument::RemoveListener(ListenerId id) {
    listeners.erase(std::remove_if(listeners.begin(), listeners.end(),
                                   [id](const std::pair<ListenerId, Listener>& l) { return l.first == id; }),
                    listeners.end());
}

void UCRasterDocument::AboutToChange() {
    const auto snapshot = listeners;
    for (const auto& l : snapshot) if (l.second.aboutToChange) l.second.aboutToChange();
}

void UCRasterDocument::EmitStructure() {
    if (onStructureChanged) onStructureChanged();
    const auto snapshot = listeners;
    for (const auto& l : snapshot) if (l.second.structureChanged) l.second.structureChanged();
}

void UCRasterDocument::EmitPixels(const Rect2Di& rect) {
    if (onPixelsChanged) onPixelsChanged(rect);
    const auto snapshot = listeners;
    for (const auto& l : snapshot) if (l.second.pixelsChanged) l.second.pixelsChanged(rect);
}

void UCRasterDocument::EmitSelection() {
    if (onSelectionChanged) onSelectionChanged();
    const auto snapshot = listeners;
    for (const auto& l : snapshot) if (l.second.selectionChanged) l.second.selectionChanged();
}

void UCRasterDocument::EmitState() {
    if (onStateChanged) onStateChanged();
    const auto snapshot = listeners;
    for (const auto& l : snapshot) if (l.second.stateChanged) l.second.stateChanged();
}

std::vector<std::shared_ptr<UCRasterLayer>> UCRasterDocument::CloneLayers() const {
    std::vector<std::shared_ptr<UCRasterLayer>> out;
    out.reserve(layers.size());
    for (const auto& l : layers) out.push_back(l ? l->Clone() : nullptr);
    return out;
}

// ===========================================================================
// STRUCTURAL UNDO
// ===========================================================================

void UCRasterDocument::BeginStructuralUndo(const std::string& label) {
    if (structuralOpen) EndStructuralUndo();
    AboutToChange();
    pendingStructural = RasterUndoEntry();
    pendingStructural.label = label;
    pendingStructural.structural = true;
    pendingStructural.width = width;
    pendingStructural.height = height;
    pendingStructural.activeLayer = activeLayer;
    pendingStructural.layersBefore = layers;   // shared: ops replace, never mutate
    pendingStructural.selectionBefore = std::make_shared<UCRasterSelection>(selection);
    structuralSelectionVersion = selection.GetVersion();
    structuralOpen = true;
}

void UCRasterDocument::EndStructuralUndo() {
    if (!structuralOpen) return;
    structuralOpen = false;
    pendingStructural.widthAfter = width;
    pendingStructural.heightAfter = height;
    pendingStructural.activeLayerAfter = activeLayer;
    pendingStructural.layersAfter = layers;
    pendingStructural.selectionAfter = std::make_shared<UCRasterSelection>(selection);
    // A canvas-geometry change re-shapes the selection (CropTo, ScaleImage,
    // ResizeCanvas and Rotate90 all drop it). That is a selection change like
    // any other: the committed baseline has to move with it, or the next
    // CommitSelectionChange() would record a "before" of the old canvas size
    // and an undo would restore a selection that no longer fits the image -
    // after which the selection's bounds lie outside the canvas and every
    // crop to them quietly does nothing.
    const bool selectionChanged = selection.GetVersion() != structuralSelectionVersion;
    lastCommittedSelection = pendingStructural.selectionAfter;
    PushUndo(std::move(pendingStructural));
    SetModified(true);
    EmitStructure();
    if (selectionChanged) EmitSelection();
}

void UCRasterDocument::ApplyStructural(const RasterUndoEntry& e, bool toAfter) {
    const int newW = toAfter ? e.widthAfter : e.width;
    const int newH = toAfter ? e.heightAfter : e.height;
    const bool sizeChanged = newW != width || newH != height;
    width = newW; height = newH;
    if (e.swapsDpi) std::swap(dpiX, dpiY);
    layers = toAfter ? e.layersAfter : e.layersBefore;
    activeLayer = std::clamp(toAfter ? e.activeLayerAfter : e.activeLayer, 0,
                             std::max(0, static_cast<int>(layers.size()) - 1));
    // A selection only means anything on the canvas it was made on, so one
    // recorded at another size is dropped rather than restored.
    const auto& sel = toAfter ? e.selectionAfter : e.selectionBefore;
    if (sel && sel->GetWidth() == width && sel->GetHeight() == height) selection.Assign(*sel);
    else selection.Resize(width, height);
    if (sizeChanged) ResetComposite(); else InvalidateComposite();
    EmitStructure();
    EmitSelection();
}

// ===========================================================================
// LAYERS
// ===========================================================================

int UCRasterDocument::AddLayer(const std::string& name, const RasterPixel& fill) {
    std::string n = name;
    if (n.empty()) n = TrF("Layer {0}", layers.size() + 1);
    return AddLayer(std::make_shared<UCRasterLayer>(width, height, fill, n), -1);
}

int UCRasterDocument::AddLayer(std::shared_ptr<UCRasterLayer> layer, int atIndex, const std::string& label) {
    if (!layer) return -1;
    if (layer->GetWidth() != width || layer->GetHeight() != height) {
        auto fitted = std::make_shared<UCRasterLayer>(width, height, layer->name);
        fitted->visible = layer->visible; fitted->opacity = layer->opacity;
        fitted->blendMode = layer->blendMode; fitted->locked = layer->locked;
        fitted->text = layer->text;
        fitted->CopyFrom(*layer, 0, 0);
        layer = fitted;
    }
    BeginStructuralUndo(label.empty() ? Tr("Add Layer") : label);
    int idx = atIndex < 0 ? activeLayer + 1 : atIndex;
    idx = std::clamp(idx, 0, static_cast<int>(layers.size()));
    layers.insert(layers.begin() + idx, layer);
    activeLayer = idx;
    InvalidateComposite();
    EndStructuralUndo();
    return idx;
}

int UCRasterDocument::DuplicateLayer(int index) {
    auto src = GetLayer(index);
    if (!src) return -1;
    AboutToChange();   // before the copy, here and below
    auto copy = src->Clone();
    copy->name = src->name + " copy";
    BeginStructuralUndo(Tr("Duplicate Layer"));
    layers.insert(layers.begin() + index + 1, copy);
    activeLayer = index + 1;
    InvalidateComposite();
    EndStructuralUndo();
    return activeLayer;
}

bool UCRasterDocument::RemoveLayer(int index) {
    if (index < 0 || index >= static_cast<int>(layers.size()) || layers.size() <= 1) return false;
    BeginStructuralUndo(Tr("Delete Layer"));
    layers.erase(layers.begin() + index);
    activeLayer = std::clamp(activeLayer >= index ? activeLayer - 1 : activeLayer, 0,
                             static_cast<int>(layers.size()) - 1);
    InvalidateComposite();
    EndStructuralUndo();
    return true;
}

bool UCRasterDocument::MoveLayer(int from, int to) {
    const int n = static_cast<int>(layers.size());
    if (from < 0 || from >= n || to < 0 || to >= n || from == to) return false;
    BeginStructuralUndo(Tr("Move Layer"));
    auto l = layers[static_cast<size_t>(from)];
    layers.erase(layers.begin() + from);
    layers.insert(layers.begin() + to, l);
    if (activeLayer == from) activeLayer = to;
    InvalidateComposite();
    EndStructuralUndo();
    return true;
}

bool UCRasterDocument::MergeLayerDown(int index) {
    if (index <= 0 || index >= static_cast<int>(layers.size())) return false;
    auto upper = layers[static_cast<size_t>(index)];
    auto lower = layers[static_cast<size_t>(index - 1)];
    BeginStructuralUndo(Tr("Merge Down"));
    auto merged = lower->Clone();
    merged->text.reset();   // its pixels are no longer what its text draws
    if (upper->visible) merged->BlendFrom(*upper, 0, 0, upper->opacity, upper->blendMode);
    layers[static_cast<size_t>(index - 1)] = merged;
    layers.erase(layers.begin() + index);
    activeLayer = index - 1;
    InvalidateComposite();
    EndStructuralUndo();
    return true;
}

bool UCRasterDocument::FlattenImage() {
    if (layers.size() <= 1) return false;
    BeginStructuralUndo(Tr("Flatten Image"));
    auto flat = Flatten();
    flat->name = TrC("layer name", "Background");
    layers.clear();
    layers.push_back(flat);
    activeLayer = 0;
    InvalidateComposite();
    EndStructuralUndo();
    return true;
}

bool UCRasterDocument::ReplaceLayer(int index, std::shared_ptr<UCRasterLayer> replacement, const std::string& label) {
    if (index < 0 || index >= static_cast<int>(layers.size()) || !replacement) return false;
    if (replacement->GetWidth() != width || replacement->GetHeight() != height) return false;
    BeginStructuralUndo(label);
    layers[static_cast<size_t>(index)] = std::move(replacement);
    InvalidateComposite();
    EndStructuralUndo();
    return true;
}

bool UCRasterDocument::RasterizeLayer(int index) {
    auto l = GetLayer(index);
    if (!l || !l->IsTextLayer()) return false;
    AboutToChange();
    auto copy = l->Clone();
    copy->text.reset();
    return ReplaceLayer(index, copy, Tr("Rasterize Layer"));
}

void UCRasterDocument::SetInPlaceEditLayer(const std::shared_ptr<UCRasterLayer>& layer) {
    const auto previous = inPlaceEditLayer.lock();
    if (previous == layer) return;
    inPlaceEditLayer = layer;
    // Only the pixels the two layers cover change in the composite: a text
    // layer's box, or what a bitmap layer paints.
    Rect2Di changed;
    for (const auto& l : { previous, layer }) {
        if (!l) continue;
        Rect2Di covered;
        if (l->text) {
            const Rect2Dd box = l->text->GetBox();
            const int x0 = static_cast<int>(std::floor(box.x)), y0 = static_cast<int>(std::floor(box.y));
            covered = Rect2Di(x0, y0, static_cast<int>(std::ceil(box.x + box.width)) - x0,
                              static_cast<int>(std::ceil(box.y + box.height)) - y0);
        } else {
            covered = l->GetOpaqueBounds();
        }
        changed = UnionRect(changed, covered);
    }
    if (changed.width <= 0 || changed.height <= 0) return;
    InvalidateComposite(changed);
    EmitPixels(changed);
}

// Attribute edits replace the layer object with a copy carrying the new
// attribute: structural snapshots share layer objects, so an in-place edit
// would change history too.
namespace {
    template <typename F>
    std::shared_ptr<UCRasterLayer> WithAttribute(const UCRasterLayer& l, F&& apply) {
        auto copy = l.Clone();
        apply(*copy);
        return copy;
    }
}

void UCRasterDocument::SetLayerVisible(int index, bool visible) {
    auto l = GetLayer(index);
    if (!l || l->visible == visible) return;
    AboutToChange();
    ReplaceLayer(index, WithAttribute(*l, [&](UCRasterLayer& c) { c.visible = visible; }), visible ? Tr("Show Layer") : Tr("Hide Layer"));
}

void UCRasterDocument::SetLayerOpacity(int index, float opacity) {
    auto l = GetLayer(index);
    opacity = std::clamp(opacity, 0.0f, 1.0f);
    if (!l || std::fabs(l->opacity - opacity) < 1e-4f) return;
    AboutToChange();
    ReplaceLayer(index, WithAttribute(*l, [&](UCRasterLayer& c) { c.opacity = opacity; }), Tr("Layer Opacity"));
}

void UCRasterDocument::SetLayerBlendMode(int index, RasterBlendMode mode) {
    auto l = GetLayer(index);
    if (!l || l->blendMode == mode) return;
    AboutToChange();
    ReplaceLayer(index, WithAttribute(*l, [&](UCRasterLayer& c) { c.blendMode = mode; }), Tr("Layer Blend Mode"));
}

void UCRasterDocument::SetLayerName(int index, const std::string& name) {
    auto l = GetLayer(index);
    if (!l || l->name == name) return;
    AboutToChange();
    ReplaceLayer(index, WithAttribute(*l, [&](UCRasterLayer& c) { c.name = name; }), Tr("Rename Layer"));
}

void UCRasterDocument::SetLayerLocked(int index, bool locked) {
    auto l = GetLayer(index);
    if (!l || l->locked == locked) return;
    AboutToChange();
    ReplaceLayer(index, WithAttribute(*l, [&](UCRasterLayer& c) { c.locked = locked; }), locked ? Tr("Lock Layer") : Tr("Unlock Layer"));
}

// ===========================================================================
// SELECTION
// ===========================================================================

void UCRasterDocument::CommitSelectionChange(const std::string& label) {
    // The selection was already changed in place; record before (the last
    // committed state, kept in `lastSelection`) and after.
    RasterUndoEntry e;
    e.label = label.empty() ? Tr("Selection") : label;
    e.structural = true;
    e.width = e.widthAfter = width;
    e.height = e.heightAfter = height;
    e.activeLayer = e.activeLayerAfter = activeLayer;
    e.layersBefore = e.layersAfter = layers;
    e.selectionBefore = lastCommittedSelection ? lastCommittedSelection
                                               : std::make_shared<UCRasterSelection>(width, height);
    e.selectionAfter = std::make_shared<UCRasterSelection>(selection);
    lastCommittedSelection = e.selectionAfter;
    PushUndo(std::move(e));
    EmitSelection();
    EmitState();
}

// ===========================================================================
// WHOLE-IMAGE GEOMETRY
// ===========================================================================

#ifdef HAS_LIBVIPS
namespace {
    PixelFX::Kernel KernelFor(UCResampleMethod method) {
        switch (method) {
            case UCResampleMethod::Nearest:  return PixelFX::Kernel::Nearest;
            case UCResampleMethod::Bilinear: return PixelFX::Kernel::Linear;
            case UCResampleMethod::Bicubic:  return PixelFX::Kernel::Cubic;
            case UCResampleMethod::Mitchell: return PixelFX::Kernel::Mitchell;
            case UCResampleMethod::Lanczos2: return PixelFX::Kernel::Lanczos2;
            case UCResampleMethod::Lanczos3: return PixelFX::Kernel::Lanczos3;
        }
        return PixelFX::Kernel::Lanczos3;
    }

    // An unsharp mask on the colour of a premultiplied RGBA image; the alpha
    // band is joined back untouched. Premultiplied, a pixel next to a
    // transparent one is not pulled towards that pixel's meaningless colour.
    PixelFX::PFXImage SharpenColour(const PixelFX::PFXImage& premultiplied, double sigma, double amount) {
        if (premultiplied.Bands() != 4) return PixelFX::Convolution::UnsharpMask(premultiplied, sigma, amount);
        const PixelFX::PFXImage colour = PixelFX::Colour::ExtractBand(premultiplied, 0, 3);
        const PixelFX::PFXImage alpha = PixelFX::Colour::ExtractBand(premultiplied, 3);
        return PixelFX::Colour::Bandjoin(PixelFX::Convolution::UnsharpMask(colour, sigma, amount), alpha);
    }
}
#endif

void UCRasterDocument::ScaleImage(int newWidth, int newHeight, const UCScaleImageOptions& options) {
    newWidth = std::max(1, newWidth); newHeight = std::max(1, newHeight);
    if (newWidth == width && newHeight == height) return;
    BeginStructuralUndo(Tr("Scale Image"));
    const bool nearest = options.method == UCResampleMethod::Nearest;
    // Hard pixels have nothing to sharpen: Nearest stays an exact copy
    const double sharpen = nearest ? 0.0 : std::clamp(options.sharpen, 0.0, 1.0);
    std::vector<std::shared_ptr<UCRasterLayer>> next;
    for (const auto& l : layers) {
        auto copy = l->Clone();
        bool done = false;
        // Nearest is exact and needs nothing from PixelFX: done here, so it
        // is the same with and without libvips
        if (nearest) {
            copy->ResampleNearest(newWidth, newHeight);
            done = true;
        }
#ifdef HAS_LIBVIPS
        if (!done) {
            try {
                PixelFX::PFXImage img = PixelFX::Colour::Premultiply(l->ToPixelFX());
                img = PixelFX::Resample::ResizeTo(img, newWidth, newHeight, KernelFor(options.method));
                if (sharpen > 0.0) {
                    // The blur an enlargement brings is about half an old
                    // pixel wide, so the mask's radius follows the factor
                    const double factor = std::max(static_cast<double>(newWidth) / std::max(1, width),
                                                   static_cast<double>(newHeight) / std::max(1, height));
                    const double sigma = std::clamp(0.5 * factor, 0.5, 3.0);
                    img = SharpenColour(img, sigma, sharpen * 1.5);
                }
                img = PixelFX::Colour::Unpremultiply(img);
                img = PixelFX::Conversion::CastUchar(img);
                auto out = l->Clone();
                if (out->FromPixelFX(img) && out->GetWidth() == newWidth && out->GetHeight() == newHeight) {
                    copy = out;
                    done = true;
                }
            } catch (...) {
                // the bilinear path below
            }
        }
#endif
        if (!done) copy->ResampleBilinear(newWidth, newHeight);
        next.push_back(copy);
    }
    layers.swap(next);
    width = newWidth; height = newHeight;
    selection.Resize(width, height);
    ResetComposite();
    EndStructuralUndo();
}

void UCRasterDocument::ResizeCanvas(int newWidth, int newHeight, int offsetX, int offsetY) {
    newWidth = std::max(1, newWidth); newHeight = std::max(1, newHeight);
    BeginStructuralUndo(Tr("Canvas Size"));
    std::vector<std::shared_ptr<UCRasterLayer>> next;
    for (const auto& l : layers) {
        auto copy = l->Clone();
        copy->ResizeCanvas(newWidth, newHeight, offsetX, offsetY);
        next.push_back(copy);
    }
    layers.swap(next);
    width = newWidth; height = newHeight;
    selection.Resize(width, height);
    ResetComposite();
    EndStructuralUndo();
}

void UCRasterDocument::CropTo(const Rect2Di& rIn) {
    const Rect2Di r = Rect2Di(std::max(0, rIn.x), std::max(0, rIn.y),
                              std::min(width - std::max(0, rIn.x), rIn.width),
                              std::min(height - std::max(0, rIn.y), rIn.height));
    if (r.width <= 0 || r.height <= 0) return;
    BeginStructuralUndo(Tr("Crop"));
    std::vector<std::shared_ptr<UCRasterLayer>> next;
    for (const auto& l : layers) next.push_back(l->CropCopy(r));
    layers.swap(next);
    width = r.width; height = r.height;
    selection.Resize(width, height);
    ResetComposite();
    EndStructuralUndo();
}

void UCRasterDocument::FlipHorizontal() {
    BeginStructuralUndo(Tr("Flip Horizontal"));
    for (auto& l : layers) { auto c = l->Clone(); c->FlipHorizontal(); l = c; }
    InvalidateComposite();
    EndStructuralUndo();
}

void UCRasterDocument::FlipVertical() {
    BeginStructuralUndo(Tr("Flip Vertical"));
    for (auto& l : layers) { auto c = l->Clone(); c->FlipVertical(); l = c; }
    InvalidateComposite();
    EndStructuralUndo();
}

void UCRasterDocument::Rotate90(bool clockwise) {
    BeginStructuralUndo(clockwise ? Tr("Rotate 90° Clockwise") : Tr("Rotate 90° Counter-clockwise"));
    for (auto& l : layers) { auto c = l->Clone(); c->Rotate90(clockwise); l = c; }
    std::swap(width, height);
    std::swap(dpiX, dpiY);
    pendingStructural.swapsDpi = true;
    selection.Resize(width, height);
    ResetComposite();
    EndStructuralUndo();
}

void UCRasterDocument::Rotate180() {
    BeginStructuralUndo(Tr("Rotate 180°"));
    for (auto& l : layers) { auto c = l->Clone(); c->Rotate180(); l = c; }
    InvalidateComposite();
    EndStructuralUndo();
}

std::optional<double> UCRasterDocument::FindSkew() const {
#ifdef HAS_LIBVIPS
    try {
        if (const auto flat = Flatten()) {
            const PixelFX::Page::Skew skew = PixelFX::Page::FindSkew(flat->ToPixelFX());
            if (skew.found) return skew.angle;
        }
    } catch (const std::exception&) {
        // no angle to give
    }
#endif
    return std::nullopt;
}

bool UCRasterDocument::Straighten(double degrees) {
    if (!IsValid() || !std::isfinite(degrees) || degrees == 0.0) return false;
#ifdef HAS_LIBVIPS
    AboutToChange();
    std::vector<std::shared_ptr<UCRasterLayer>> next;
    try {
        for (const auto& l : layers) {
            auto turned = l->Clone();
            if (!turned->FromPixelFX(PixelFX::Page::Straighten(l->ToPixelFX(), degrees, !l->IsFullyOpaque())) ||
                turned->GetWidth() != width || turned->GetHeight() != height) {
                return false;
            }
            next.push_back(turned);
        }
    } catch (const std::exception&) {
        return false;
    }
    BeginStructuralUndo(Tr("Straighten"));
    layers.swap(next);
    selection.Resize(width, height);
    InvalidateComposite();
    EndStructuralUndo();
    return true;
#else
    return false;
#endif
}

// ===========================================================================
// PIXEL EDITS
// ===========================================================================

std::vector<uint8_t> UCRasterDocument::SnapshotRect(const UCRasterLayer& layer, const Rect2Di& r) {
    std::vector<uint8_t> out(static_cast<size_t>(std::max(0, r.width)) * std::max(0, r.height) * 4);
    for (int y = 0; y < r.height; ++y)
        std::memcpy(out.data() + static_cast<size_t>(y) * r.width * 4,
                    layer.Row(r.y + y) + static_cast<size_t>(r.x) * 4,
                    static_cast<size_t>(r.width) * 4);
    return out;
}

void UCRasterDocument::RestoreRect(UCRasterLayer& layer, const Rect2Di& r, const std::vector<uint8_t>& data) {
    if (data.size() < static_cast<size_t>(r.width) * r.height * 4) return;
    for (int y = 0; y < r.height; ++y)
        std::memcpy(layer.Row(r.y + y) + static_cast<size_t>(r.x) * 4,
                    data.data() + static_cast<size_t>(y) * r.width * 4,
                    static_cast<size_t>(r.width) * 4);
}

void UCRasterDocument::BeginEdit(const std::string& label, int layerIndex, const Rect2Di& rect) {
    if (editing) EndEdit();
    auto layer = GetLayer(layerIndex);
    if (!layer) return;
    AboutToChange();
    pendingEdit = RasterUndoEntry();
    pendingEdit.label = label;
    pendingEdit.layerIndex = layerIndex;
    pendingEdit.rect = layer->ClipRect(rect);
    if (pendingEdit.rect.width <= 0 || pendingEdit.rect.height <= 0) return;
    pendingEdit.before = SnapshotRect(*layer, pendingEdit.rect);
    // The pixels are about to stop being what the text draws.
    pendingEdit.textBefore = layer->text;
    layer->text.reset();
    editing = true;
}

void UCRasterDocument::EndEdit() {
    if (!editing) return;
    editing = false;
    auto layer = GetLayer(pendingEdit.layerIndex);
    if (!layer) return;
    pendingEdit.after = SnapshotRect(*layer, pendingEdit.rect);
    if (pendingEdit.after == pendingEdit.before) {   // nothing changed
        if (pendingEdit.textBefore) layer->text = pendingEdit.textBefore;
        return;
    }
    const Rect2Di r = pendingEdit.rect;
    const bool rasterized = pendingEdit.textBefore != nullptr;
    PushUndo(std::move(pendingEdit));
    SetModified(true);
    NotifyChanged(r);
    if (rasterized) EmitStructure();
    EmitState();
}

void UCRasterDocument::RecordEdit(const std::string& label, int layerIndex, const Rect2Di& rect,
                                  const UCRasterLayer& before) {
    auto layer = GetLayer(layerIndex);
    if (!layer || before.GetWidth() != layer->GetWidth() || before.GetHeight() != layer->GetHeight()) return;
    RasterUndoEntry e;
    e.label = label;
    e.layerIndex = layerIndex;
    e.rect = layer->ClipRect(rect);
    if (e.rect.width <= 0 || e.rect.height <= 0) return;
    e.before = SnapshotRect(before, e.rect);
    e.after = SnapshotRect(*layer, e.rect);
    if (e.before == e.after) return;
    e.textBefore = layer->text;
    layer->text.reset();
    const Rect2Di r = e.rect;
    const bool rasterized = e.textBefore != nullptr;
    PushUndo(std::move(e));
    SetModified(true);
    NotifyChanged(r);
    if (rasterized) EmitStructure();
    EmitState();
}

void UCRasterDocument::CancelEdit() {
    if (!editing) return;
    editing = false;
    auto layer = GetLayer(pendingEdit.layerIndex);
    if (layer) {
        RestoreRect(*layer, pendingEdit.rect, pendingEdit.before);
        if (pendingEdit.textBefore) layer->text = pendingEdit.textBefore;
        NotifyChanged(pendingEdit.rect);
    }
}

void UCRasterDocument::NotifyChanged(const Rect2Di& rect) {
    InvalidateComposite(rect);
    EmitPixels(rect);
}

void UCRasterDocument::ApplyPixels(const RasterUndoEntry& e, bool toAfter) {
    auto layer = GetLayer(e.layerIndex);
    if (!layer) return;
    RestoreRect(*layer, e.rect, toAfter ? e.after : e.before);
    NotifyChanged(e.rect);
    if (e.textBefore) {
        layer->text = toAfter ? nullptr : e.textBefore;
        EmitStructure();
    }
}

void UCRasterDocument::ApplyProcessedLayer(const std::string& label, int layerIndex, const UCRasterLayer& processed) {
    auto layer = GetLayer(layerIndex);
    if (!layer || processed.GetWidth() != width || processed.GetHeight() != height) return;
    const Rect2Di area = selection.IsActive() ? selection.GetBounds() : GetRect();
    if (area.width <= 0) return;
    BeginEdit(label, layerIndex, area);
    for (int y = area.y; y < area.y + area.height; ++y) {
        const uint8_t* s = processed.Row(y);
        uint8_t* d = layer->Row(y);
        for (int x = area.x; x < area.x + area.width; ++x) {
            const int cov = selection.Coverage(x, y);
            if (cov == 0) continue;
            const uint8_t* sp = s + static_cast<size_t>(x) * 4;
            uint8_t* dp = d + static_cast<size_t>(x) * 4;
            if (cov == 255) { dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2]; dp[3] = sp[3]; continue; }
            for (int c = 0; c < 4; ++c) dp[c] = static_cast<uint8_t>(dp[c] + ((sp[c] - dp[c]) * cov + 127) / 255);
        }
    }
    EndEdit();
}

#ifdef HAS_LIBVIPS
std::shared_ptr<UCRasterLayer> UCRasterDocument::PreviewFilter(const PixelFXOp& op) const {
    auto layer = GetActiveLayer();
    if (!layer || !op) return nullptr;
    try {
        PixelFX::PFXImage out = op(layer->ToPixelFX());
        auto result = std::make_shared<UCRasterLayer>();
        if (!result->FromPixelFX(out)) return nullptr;
        if (result->GetWidth() != width || result->GetHeight() != height) return nullptr;
        result->name = layer->name; result->visible = layer->visible; result->opacity = layer->opacity;
        result->blendMode = layer->blendMode; result->locked = layer->locked;
        return result;
    } catch (...) {
        return nullptr;
    }
}

bool UCRasterDocument::ApplyFilter(const std::string& label, const PixelFXOp& op) {
    return ApplyFilterToLayer(label, activeLayer, op);
}

bool UCRasterDocument::ApplyFilterToLayer(const std::string& label, int layerIndex, const PixelFXOp& op) {
    auto layer = GetLayer(layerIndex);
    if (!layer || !op) return false;
    AboutToChange();
    try {
        PixelFX::PFXImage out = op(layer->ToPixelFX());
        UCRasterLayer result;
        if (!result.FromPixelFX(out)) return false;
        if (result.GetWidth() != width || result.GetHeight() != height) return false;
        ApplyProcessedLayer(label, layerIndex, result);
        return true;
    } catch (...) {
        return false;
    }
}
#endif

// ===========================================================================
// CLIPBOARD HELPERS
// ===========================================================================

namespace {
    std::shared_ptr<UCRasterLayer> ExtractSelected(const UCRasterLayer& src, const UCRasterSelection& sel,
                                                   Point2Di& origin) {
        const Rect2Di b = sel.IsActive() ? sel.GetBounds() : src.GetRect();
        origin = Point2Di(b.x, b.y);
        auto out = src.CropCopy(b);
        out->text.reset();   // a piece of the picture, not the words
        if (sel.IsActive()) {
            for (int y = 0; y < out->GetHeight(); ++y) {
                uint8_t* row = out->Row(y);
                for (int x = 0; x < out->GetWidth(); ++x) {
                    const int cov = sel.Coverage(b.x + x, b.y + y);
                    row[static_cast<size_t>(x) * 4 + 3] = static_cast<uint8_t>((row[static_cast<size_t>(x) * 4 + 3] * cov + 127) / 255);
                }
            }
        }
        return out;
    }

    // Takes the selected pixels in `area` off the layer, a half selected one by half.
    void EraseSelected(UCRasterLayer& layer, const UCRasterSelection& sel, const Rect2Di& area) {
        for (int y = area.y; y < area.y + area.height; ++y) {
            uint8_t* row = layer.Row(y);
            for (int x = area.x; x < area.x + area.width; ++x) {
                const int cov = sel.Coverage(x, y);
                if (!cov) continue;
                uint8_t* p = row + static_cast<size_t>(x) * 4;
                p[3] = static_cast<uint8_t>((p[3] * (255 - cov) + 127) / 255);
                if (p[3] == 0) p[0] = p[1] = p[2] = 0;
            }
        }
    }
}

std::shared_ptr<UCRasterLayer> UCRasterDocument::CopySelection(Point2Di& origin) const {
    auto layer = GetActiveLayer();
    if (!layer) return nullptr;
    return ExtractSelected(*layer, selection, origin);
}

std::shared_ptr<UCRasterLayer> UCRasterDocument::CopySelectionMerged(Point2Di& origin) const {
    auto flat = Flatten();
    if (!flat) return nullptr;
    return ExtractSelected(*flat, selection, origin);
}

void UCRasterDocument::DeleteSelection() {
    auto layer = GetActiveLayer();
    if (!layer || layer->locked) return;
    const Rect2Di area = selection.IsActive() ? selection.GetBounds() : GetRect();
    BeginEdit(Tr("Delete"), activeLayer, area);
    EraseSelected(*layer, selection, area);
    EndEdit();
}

bool UCRasterDocument::FlipSelection(bool horizontal) {
    auto layer = GetActiveLayer();
    if (!selection.IsActive() || !layer || layer->locked) return false;
    AboutToChange();
    Point2Di origin;
    auto lifted = CopySelection(origin);
    if (!lifted || !lifted->IsValid()) return false;
    const Rect2Di b = selection.GetBounds();

    std::vector<uint8_t> mask(static_cast<size_t>(width) * height, 0);
    for (int y = 0; y < b.height; ++y) {
        for (int x = 0; x < b.width; ++x) {
            const int toX = horizontal ? b.width - 1 - x : x;
            const int toY = horizontal ? y : b.height - 1 - y;
            mask[static_cast<size_t>(b.y + toY) * width + b.x + toX] = selection.Coverage(b.x + x, b.y + y);
        }
    }

    BeginStructuralUndo(horizontal ? Tr("Flip Selection Horizontally") : Tr("Flip Selection Vertically"));
    auto next = layer->Clone();
    next->text.reset();   // mirrored pixels are no longer what the text draws
    EraseSelected(*next, selection, b);
    if (horizontal) lifted->FlipHorizontal(); else lifted->FlipVertical();
    next->BlendFrom(*lifted, b.x, b.y);
    layers[static_cast<size_t>(activeLayer)] = next;
    selection.SetMask(mask);
    InvalidateComposite(b);
    EndStructuralUndo();
    return true;
}

void UCRasterDocument::FillSelection(const RasterPixel& colour) {
    auto layer = GetActiveLayer();
    if (!layer || layer->locked) return;
    const Rect2Di area = selection.IsActive() ? selection.GetBounds() : GetRect();
    BeginEdit(Tr("Fill"), activeLayer, area);
    for (int y = area.y; y < area.y + area.height; ++y) {
        uint8_t* row = layer->Row(y);
        for (int x = area.x; x < area.x + area.width; ++x) {
            const int cov = selection.Coverage(x, y);
            if (!cov) continue;
            uint8_t* p = row + static_cast<size_t>(x) * 4;
            const RasterPixel out = RasterBlendPixel(colour, RasterPixel(p[0], p[1], p[2], p[3]), cov / 255.0f);
            p[0] = out.r; p[1] = out.g; p[2] = out.b; p[3] = out.a;
        }
    }
    EndEdit();
}

// ===========================================================================
// UNDO / REDO
// ===========================================================================

void UCRasterDocument::PushUndo(RasterUndoEntry&& e) {
    undoMemoryUsed += e.Bytes();
    undoStack.push_back(std::move(e));
    for (auto& r : redoStack) undoMemoryUsed -= std::min(undoMemoryUsed, r.Bytes());
    redoStack.clear();
    TrimHistory();
}

void UCRasterDocument::TrimHistory() {
    while (undoStack.size() > 1 && undoMemoryUsed > undoMemoryLimit) {
        undoMemoryUsed -= std::min(undoMemoryUsed, undoStack.front().Bytes());
        undoStack.pop_front();
    }
}

void UCRasterDocument::Undo() {
    if (editing) EndEdit();
    if (structuralOpen) EndStructuralUndo();
    if (undoStack.empty()) return;
    AboutToChange();   // what the layers hold now is what Redo brings back
    RasterUndoEntry e = std::move(undoStack.back());
    undoStack.pop_back();
    if (e.structural) ApplyStructural(e, false); else ApplyPixels(e, false);
    // What was actually restored, which is not the recorded selection when
    // that one belonged to a canvas of another size.
    lastCommittedSelection = std::make_shared<UCRasterSelection>(selection);
    redoStack.push_back(std::move(e));
    SetModified(true);
    EmitState();
}

void UCRasterDocument::Redo() {
    if (redoStack.empty()) return;
    AboutToChange();
    RasterUndoEntry e = std::move(redoStack.back());
    redoStack.pop_back();
    if (e.structural) ApplyStructural(e, true); else ApplyPixels(e, true);
    lastCommittedSelection = std::make_shared<UCRasterSelection>(selection);
    undoStack.push_back(std::move(e));
    SetModified(true);
    EmitState();
}

void UCRasterDocument::ClearHistory() {
    undoStack.clear();
    redoStack.clear();
    undoMemoryUsed = 0;
    lastCommittedSelection = std::make_shared<UCRasterSelection>(selection);
    EmitState();
}

// ===========================================================================
// COMPOSITE
// ===========================================================================

void UCRasterDocument::ResetComposite() {
    composite.reset();
    compositeDirty.clear();
    compositeAllDirty = true;
}

void UCRasterDocument::InvalidateComposite(const Rect2Di& rect) {
    if (compositeAllDirty) return;
    const Rect2Di r = Rect2Di(std::max(0, rect.x), std::max(0, rect.y),
                              std::min(width - std::max(0, rect.x), rect.width),
                              std::min(height - std::max(0, rect.y), rect.height));
    if (r.width <= 0 || r.height <= 0) return;
    if (r.width * static_cast<long>(r.height) * 2 >= static_cast<long>(width) * height || compositeDirty.size() > 64) {
        compositeAllDirty = true;
        compositeDirty.clear();
        return;
    }
    compositeDirty.push_back(r);
}

std::shared_ptr<UCPixmap> UCRasterDocument::GetCompositePixmap() {
    if (width <= 0 || height <= 0) return nullptr;
    if (!composite || composite->GetWidth() != width || composite->GetHeight() != height) {
        composite = std::make_shared<UCPixmap>(width, height);
        compositeAllDirty = true;
    }
    if (!composite->IsValid()) return nullptr;
    std::vector<Rect2Di> rects;
    if (compositeAllDirty) rects.push_back(GetRect());
    else rects = compositeDirty;
    compositeDirty.clear();
    compositeAllDirty = false;
    if (rects.empty()) return composite;
    uint32_t* px = composite->GetPixelData();
    const int stride = composite->GetRawWidth();
    const auto inPlace = inPlaceEditLayer.lock();
    for (const Rect2Di& r : rects) {
        for (int y = r.y; y < r.y + r.height; ++y)
            std::memset(px + static_cast<size_t>(y) * stride + r.x, 0, static_cast<size_t>(r.width) * 4);
        for (const auto& l : layers) {
            if (!l || !l->visible || l->opacity <= 0.0f || l == inPlace) continue;
            l->CompositeOnto(px, width, height, stride, r, l->opacity, l->blendMode);
        }
    }
    composite->MarkDirty();
    return composite;
}

std::shared_ptr<UCRasterLayer> UCRasterDocument::Flatten() const {
    auto out = std::make_shared<UCRasterLayer>(width, height, TrC("layer name", "Flattened"));
    for (const auto& l : layers) {
        if (!l || !l->visible || l->opacity <= 0.0f) continue;
        out->BlendFrom(*l, 0, 0, l->opacity, l->blendMode);
    }
    return out;
}

// ===========================================================================
// FILES
// ===========================================================================

namespace {

// ----- what a file says beside its pixels: dots per inch and ICC profile -----

bool IsResolution(double dpi) { return std::isfinite(dpi) && dpi > 0.0 && dpi <= 100000.0; }

// A profile for red, green and blue, by the colour space its header names
// (ICC.1, 7.2.8). The one of a CMYK or a grey file says nothing about the RGB
// pixels made from it, and would turn them into other colours.
bool IsRgbProfile(const uint8_t* data, size_t size) {
    return data && size >= 132 && std::memcmp(data + 16, "RGB ", 4) == 0;
}

#ifdef HAS_LIBVIPS
struct PrintedSize { double dpiX = 0.0, dpiY = 0.0; };

PrintedSize PrintedSizeOf(const PixelFX::PFXImage& image) {
    // libvips holds pixels per millimetre, and says 1 where the file says
    // nothing.
    const double x = image.xres() * 25.4, y = image.yres() * 25.4;
    if (!IsResolution(x) || !IsResolution(y) ||
        (std::abs(image.xres() - 1.0) < 1e-6 && std::abs(image.yres() - 1.0) < 1e-6)) {
        return {};
    }
    // A PNG counts in whole pixels per metre, which makes 300 dpi 299.9994.
    const auto asStated = [](double dpi) {
        return std::abs(dpi - std::round(dpi)) < 0.02 ? std::round(dpi) : dpi;
    };
    return {asStated(x), asStated(y)};
}

// Whether the camera was held upright and the picture is stored lying down.
bool IsStoredOnItsSide(const PixelFX::PFXImage& image) {
    return image.get_typeof(VIPS_META_ORIENTATION) != 0 && image.get_int(VIPS_META_ORIENTATION) >= 5;
}

// The profile of a file whose pixels UCRasterLayer::FromPixelFX takes as they
// are; empty for one it converts to sRGB.
std::vector<uint8_t> ProfileForPixelsOf(const PixelFX::PFXImage& image) {
    if (image.bands() < 3) return {};
    switch (image.interpretation()) {
        case VIPS_INTERPRETATION_sRGB:
        case VIPS_INTERPRETATION_RGB:
        case VIPS_INTERPRETATION_RGB16:
        case VIPS_INTERPRETATION_MULTIBAND:
            break;
        default:
            return {};
    }
    if (image.get_typeof(VIPS_META_ICC_NAME) == 0) return {};
    size_t size = 0;
    const void* data = image.get_blob(VIPS_META_ICC_NAME, &size);
    const auto* bytes = static_cast<const uint8_t*>(data);
    if (!IsRgbProfile(bytes, size)) return {};
    return std::vector<uint8_t>(bytes, bytes + size);
}

// The picture with both set, for the writers to put into the file.
PixelFX::PFXImage WithPrintedSizeAndProfile(const PixelFX::PFXImage& image, double dpiX, double dpiY,
                                            const std::vector<uint8_t>& profile) {
    const bool sized = IsResolution(dpiX) && IsResolution(dpiY);
    if (!sized && profile.empty()) return image;
    vips::VImage out = sized ? image.copy(vips::VImage::option()
                                                  ->set("xres", dpiX / 25.4)
                                                  ->set("yres", dpiY / 25.4))
                             : image.copy();
    // Inches, as the whole numbers of a JPEG and a TIFF are meant: 300 dpi is
    // 118.11 dots per centimetre, which a JPEG holds as 118.
    if (sized) vips_image_set_string(out.get_image(), VIPS_META_RESOLUTION_UNIT, "in");
    if (!profile.empty()) {
        vips_image_set_blob_copy(out.get_image(), VIPS_META_ICC_NAME, profile.data(), profile.size());
    }
    return PixelFX::PFXImage(out);
}
#endif

}  // namespace

bool UCRasterDocument::IsProjectFile(const std::string& path) {
    const std::string ext = LowerExt(path);
    return ext == "ucraster" || ext == "ucd";
}

bool UCRasterDocument::IsUCDFile(const std::string& path) {
    return LowerExt(path) == "ucd";
}

bool UCRasterDocument::IsPasswordProtected(const std::string& path) {
    if (!IsUCDFile(path)) return false;
    UCD::Header header;
    std::vector<uint8_t> thumbnail;
    std::string error;
    return UCD::ReadHeaderAndThumbnail(path, header, thumbnail, error) && header.IsEncrypted();
}

void UCRasterDocument::SetUCDPassword(const std::string& password, bool hidePreview) {
    if (password.empty()) {
        ucdPassword.reset();
        ucdHidePreview = false;
        return;
    }
    ucdPassword = std::make_shared<UltraCryptSecureBuffer>(password.data(), password.size());
    ucdHidePreview = hidePreview;
}

void UCRasterDocument::SetDpi(double x, double y) {
    if (!IsResolution(x) || !IsResolution(y)) x = y = 0.0;
    if (x == dpiX && y == dpiY) return;
    dpiX = x; dpiY = y;
    SetModified(true);
}

bool UCRasterDocument::LoadFromFile(const std::string& path, std::string& error) {
    if (IsUCDFile(path)) return LoadUCD(path, error);
    if (IsProjectFile(path)) return LoadProject(path, error);
#ifdef HAS_LIBVIPS
    try {
        auto layer = std::make_shared<UCRasterLayer>();
        bool decoded = false;
        PrintedSize size;
        std::vector<uint8_t> profile;
        {
            PixelFX::PFXImage img = PixelFX::FileIO::Load(path);
            size = PrintedSizeOf(img);
            const bool onItsSide = IsStoredOnItsSide(img);
            // Upright by its EXIF orientation, as the file loader reads
            // every picture (unless it is told to read them as stored).
            try { img = PixelFX::PFXImage(UltraCanvasFileLoader::OrientDecodedImage(img)); } catch (...) {}
            if (onItsSide && !IsStoredOnItsSide(img)) std::swap(size.dpiX, size.dpiY);
            profile = ProfileForPixelsOf(img);
            decoded = layer->FromPixelFX(img);
        }
        // Every pixel is now the document's own, so the file has nothing left
        // to give - and an open document must not keep its source file held.
        // libvips caches the finished loader, which for a JPEG keeps the file
        // memory-mapped; on Windows a mapping makes the file impossible to
        // truncate, so saving back over it fails with "unable to open for
        // write / system error: Invalid argument" (ERROR_USER_MAPPED_FILE,
        // which the C runtime reports as EINVAL).
        PixelFX::ReleaseCachedFiles();
        if (!decoded) { error = TrF("Could not decode {0}", path); return false; }
        layer->name = TrC("layer name", "Background");
        width = layer->GetWidth(); height = layer->GetHeight();
        layers.clear();
        layers.push_back(layer);
        SetUCDPassword(std::string());   // another file: its own protection, which is none
        dpiX = size.dpiX; dpiY = size.dpiY;
        colourProfile = std::move(profile);
        activeLayer = 0;
        selection.Resize(width, height);
        ResetComposite();
        filePath = path;
        modified = false;
        ClearHistory();
        EmitStructure();
        EmitSelection();
        EmitState();
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
#else
    (void)path;
    error = Tr("Image loading needs libvips (HAS_LIBVIPS)");
    return false;
#endif
}

bool UCRasterDocument::SaveToFile(const std::string& path, std::string& error,
                                  const UCImageSave::ImageExportOptions* options) {
    return ExportToFile(path, error, options) && TakeFile(path);
}

bool UCRasterDocument::SaveProject(const std::string& path, std::string& error) {
    return WriteProject(path, error) && TakeFile(path);
}

bool UCRasterDocument::SaveUCD(const std::string& path, std::string& error) {
    return WriteUCD(path, error) && TakeFile(path);
}

bool UCRasterDocument::TakeFile(const std::string& path) {
    filePath = path;
    SetModified(false);
    return true;
}

bool UCRasterDocument::ExportToFile(const std::string& path, std::string& error,
                                    const UCImageSave::ImageExportOptions* options) const {
    if (IsUCDFile(path)) return WriteUCD(path, error);
    if (IsProjectFile(path)) return WriteProject(path, error);
    // The extension picks the format, so a name without one (saved under
    // "All files") has none to pick; libvips would only say it is "not a
    // known file format".
    if (LowerExt(path).empty()) {
        error = Tr("The file name has no extension, so there is no format to save it in. "
                   "Add one, such as .png, or choose the file type.");
        return false;
    }
#ifdef HAS_LIBVIPS
    try {
        auto flat = Flatten();
        PixelFX::PFXImage img = flat->ToPixelFX();
        const std::string ext = LowerExt(path);
        // No options from the caller: the user's save settings for the
        // format, once they have chosen any (the Save dialog's Settings
        // button). Until then the writer keeps its own defaults.
        UCImageSave::ImageExportOptions stored;
        if (!options && UltraCanvasFileLoader::HasStoredSaveSettings(path) &&
            UltraCanvasFileLoader::GetImageExportOptions(path, stored)) {
            options = &stored;
        }
        // On white what the format cannot hold see-through. A BMP can, but is
        // written so only when it is asked for (its Keep transparency): most
        // programs show a BMP's see-through parts black.
        const bool keepInBmp = options && options->preserveTransparency;
        if (ext == "jpg" || ext == "jpeg" || (ext == "bmp" && !keepInBmp) || ext == "ppm" || ext == "pgm" ||
            ext == "pbm" || ext == "pfm" || ext == "hdr") {
            img = PixelFX::Colour::Flatten(img);
        }
        img = WithPrintedSizeAndProfile(img, dpiX, dpiY, colourProfile);

        // Nothing in this process may still be holding the destination: an
        // image opened earlier - this document's own file, most of the time -
        // is still held by the libvips operation cache, and on Windows that
        // is what makes saving over it fail. See LoadFromFile().
        PixelFX::ReleaseCachedFiles();

        // Both paths stage the write: ExportVImage and PixelFX::FileIO::Save
        // encode into a temporary file and move it over the caller's only once
        // it is complete. A failure - no space left, a codec error, a
        // destination another program holds - therefore leaves the image the
        // user had, not the remains of the write.
        if (options) {
            const std::string err = ExportVImage(img, path, *options);
            if (!err.empty()) { error = err; return false; }
        } else {
            // FileIO::Save throws with the reason; the catch below reports it.
            PixelFX::FileIO::Save(img, path);
        }
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
#else
    (void)path; (void)options;
    error = Tr("Image saving needs libvips (HAS_LIBVIPS)");
    return false;
#endif
}

bool UCRasterDocument::WriteProject(const std::string& path, std::string& error) const {
#ifdef HAS_LIBVIPS
    UCZipPackageWriter zip;
    errno = 0;
    if (!zip.Open(path)) { error = TrF("Could not create the file. {0}", FileWriteFailureReason(path, errno)); return false; }
    JSONValue doc = JSONValue::MakeObject();
    doc.Set("format", "ucraster");
    doc.Set("version", 1);
    doc.Set("width", width);
    doc.Set("height", height);
    doc.Set("activeLayer", activeLayer);
    if (dpiX > 0.0 && dpiY > 0.0) {
        doc.Set("dpiX", dpiX);
        doc.Set("dpiY", dpiY);
    }
    if (!colourProfile.empty()) {
        if (!zip.AddEntry("colour.icc", colourProfile.data(), colourProfile.size(), true)) {
            error = TrF("Could not write the file. {0}", FileWriteFailureReason(path, errno));
            return false;
        }
        doc.Set("colourProfile", "colour.icc");
    }
    JSONValue arr = JSONValue::MakeArray();
    for (size_t i = 0; i < layers.size(); ++i) {
        const auto& l = layers[i];
        JSONValue jl = JSONValue::MakeObject();
        jl.Set("name", l->name);
        jl.Set("visible", l->visible);
        jl.Set("locked", l->locked);
        jl.Set("opacity", static_cast<double>(l->opacity));
        jl.Set("blend", static_cast<int>(l->blendMode));
        jl.Set("file", "layers/" + std::to_string(i) + ".png");
        if (l->text && l->text->document) {
            // The words stay words: the box and the default font here, the
            // rich text beside the PNG as an OpenDocument text.
            const RasterTextContent& t = *l->text;
            const std::string textFile = "layers/" + std::to_string(i) + ".odt";
            JSONValue jt = JSONValue::MakeObject();
            jt.Set("x", t.x);
            jt.Set("y", t.y);
            jt.Set("width", t.width);
            jt.Set("height", t.height);
            jt.Set("font", t.fontFamily);
            jt.Set("sizePx", static_cast<double>(t.fontSizePx));
            if (t.letterSpacingPx != 0.0f) jt.Set("letterSpacingPx", static_cast<double>(t.letterSpacingPx));
            JSONValue colour = JSONValue::MakeArray();
            for (int c : { t.colour.r, t.colour.g, t.colour.b, t.colour.a }) colour.Append(c);
            jt.Set("colour", colour);
            jt.Set("file", textFile);
            jl.Set("text", jt);
            std::vector<uint8_t> odt;
            std::string odtError;
            if (!RichDocumentToOdt(*t.document, odt, odtError) ||
                !zip.AddEntry(textFile, odt.data(), odt.size(), false)) {
                error = odtError.empty() ? TrF("Could not write the text of layer {0}", l->name)
                                         : TrF("Could not write the text of layer {0}: {1}", l->name, odtError);
                return false;
            }
        }
        arr.Append(jl);
        try {
            std::vector<uint8_t> png = PixelFX::FileIO::SaveToBuffer(l->ToPixelFX(), ".png");
            if (png.empty() || !zip.AddEntry("layers/" + std::to_string(i) + ".png", png.data(), png.size(), false)) {
                error = TrF("Could not encode layer {0}", l->name);
                return false;
            }
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    }
    doc.Set("layers", arr);
    errno = 0;
    if (!zip.AddEntry("document.json", JSON::Serialize(doc)) || !zip.Finalize()) {
        error = TrF("Could not write the file. {0}", FileWriteFailureReason(path, errno));
        return false;
    }
    return true;
#else
    (void)path;
    error = Tr("Project saving needs libvips (HAS_LIBVIPS)");
    return false;
#endif
}

bool UCRasterDocument::LoadProject(const std::string& path, std::string& error) {
#ifdef HAS_LIBVIPS
    UCZipPackageReader zip;
    if (!zip.Open(path)) { error = TrF("Could not open {0}", path); return false; }
    std::string text;
    if (!zip.ReadEntry("document.json", text)) { error = TrF("Not an UltraPaint project: {0}", path); return false; }
    JSONParseResult pr;
    JSONValue doc = JSON::Parse(text, &pr);
    if (!pr.success) { error = TrF("Corrupt project: {0}", pr.errorMessage); return false; }
    const int w = static_cast<int>(doc.Get("width").GetInteger());
    const int h = static_cast<int>(doc.Get("height").GetInteger());
    if (w <= 0 || h <= 0) { error = Tr("Corrupt project: bad canvas size"); return false; }
    std::vector<std::shared_ptr<UCRasterLayer>> loaded;
    const JSONValue& arr = doc.Get("layers");
    for (size_t i = 0; i < arr.GetSize(); ++i) {
        const JSONValue& jl = arr.At(i);
        std::vector<uint8_t> png;
        if (!zip.ReadEntry(jl.Get("file").GetString(), png)) { error = Tr("Corrupt project: missing layer data"); return false; }
        auto layer = std::make_shared<UCRasterLayer>();
        try {
            if (!layer->FromPixelFX(PixelFX::FileIO::LoadFromMemory(png, ""))) {
                error = Tr("Corrupt project: undecodable layer"); return false;
            }
        } catch (const std::exception& e) { error = e.what(); return false; }
        if (layer->GetWidth() != w || layer->GetHeight() != h) layer->ResizeCanvas(w, h, 0, 0);
        layer->name = jl.Get("name").GetString(TrC("layer name", "Layer"));
        layer->visible = jl.Get("visible").GetBoolean(true);
        layer->locked = jl.Get("locked").GetBoolean(false);
        layer->opacity = static_cast<float>(jl.Get("opacity").GetNumber(1.0));
        layer->blendMode = static_cast<RasterBlendMode>(std::clamp<int64_t>(jl.Get("blend").GetInteger(0), 0,
                                                        static_cast<int64_t>(RasterBlendMode::HardLight)));
        // A text layer: its pixels are the PNG, its words come back from the
        // OpenDocument text. A project whose text cannot be read still opens,
        // the layer as the bitmap it shows.
        const JSONValue& jt = jl.Get("text");
        std::vector<uint8_t> odt;
        auto words = std::make_shared<UCRichDocument>();
        std::string odtError;
        if (jt.IsObject() && zip.ReadEntry(jt.Get("file").GetString(), odt) &&
            RichDocumentFromOdt(odt, *words, odtError)) {
            auto content = std::make_shared<RasterTextContent>();
            content->document = words;
            content->x = jt.Get("x").GetNumber(0.0);
            content->y = jt.Get("y").GetNumber(0.0);
            content->width = std::max(1.0, jt.Get("width").GetNumber(static_cast<double>(w)));
            content->height = std::max(0.0, jt.Get("height").GetNumber(0.0));
            content->fontFamily = jt.Get("font").GetString("Sans");
            content->fontSizePx = static_cast<float>(std::max(1.0, jt.Get("sizePx").GetNumber(32.0)));
            const double tracking = jt.Get("letterSpacingPx").GetNumber(0.0);
            content->letterSpacingPx = std::isfinite(tracking) ? static_cast<float>(tracking) : 0.0f;
            const JSONValue& colour = jt.Get("colour");
            if (colour.IsArray() && colour.GetSize() == 4) {
                auto channel = [&](size_t c) {
                    return static_cast<uint8_t>(std::clamp<int64_t>(colour.At(c).GetInteger(0), 0, 255));
                };
                content->colour = RasterPixel(channel(0), channel(1), channel(2), channel(3));
            }
            layer->text = content;
        }
        loaded.push_back(layer);
    }
    if (loaded.empty()) { error = Tr("Project has no layers"); return false; }
    width = w; height = h;
    layers.swap(loaded);
    SetUCDPassword(std::string());
    dpiX = doc.Get("dpiX").GetNumber(0.0);
    dpiY = doc.Get("dpiY").GetNumber(0.0);
    if (!IsResolution(dpiX) || !IsResolution(dpiY)) dpiX = dpiY = 0.0;
    colourProfile.clear();
    const std::string profileFile = doc.Get("colourProfile").GetString("");
    if (!profileFile.empty() && (!zip.ReadEntry(profileFile, colourProfile) ||
                                 !IsRgbProfile(colourProfile.data(), colourProfile.size()))) {
        colourProfile.clear();
    }
    activeLayer = std::clamp(static_cast<int>(doc.Get("activeLayer").GetInteger(0)), 0, static_cast<int>(layers.size()) - 1);
    selection.Resize(width, height);
    ResetComposite();
    filePath = path;
    modified = false;
    ClearHistory();
    EmitStructure();
    EmitSelection();
    EmitState();
    return true;
#else
    (void)path;
    error = Tr("Project loading needs libvips (HAS_LIBVIPS)");
    return false;
#endif
}

// ===========================================================================
// LAYERED UCD (*.ucd: UCD 2.1, descriptor UCBitmap - spec section 4.7)
// ===========================================================================

namespace {
    constexpr uint32_t kNoSection = 0xFFFFFFFFu;
    constexpr int kThumbnailEdge = 256;
    // UCRW stores its size as uint16.
    constexpr int kMaxUCDSide = 65535;

    // The composite at most kThumbnailEdge px on its longer side, as a PNG:
    // what a filer shows without decoding a layer. Each thumbnail pixel is
    // the average of the pixels it covers, weighted by their alpha, so a
    // transparent edge does not darken the colours beside it.
    std::vector<uint8_t> ThumbnailPng(const UCRasterLayer& flat) {
        const int w = flat.GetWidth(), h = flat.GetHeight();
        if (w <= 0 || h <= 0) return {};
        const double scale = std::min(1.0, static_cast<double>(kThumbnailEdge) / std::max(w, h));
        const int tw = std::max(1, static_cast<int>(std::lround(w * scale)));
        const int th = std::max(1, static_cast<int>(std::lround(h * scale)));
        std::vector<uint8_t> rgba(static_cast<size_t>(tw) * th * 4);
        for (int ty = 0; ty < th; ++ty) {
            const int y0 = static_cast<int>(static_cast<int64_t>(ty) * h / th);
            const int y1 = std::max(y0 + 1, static_cast<int>(static_cast<int64_t>(ty + 1) * h / th));
            for (int tx = 0; tx < tw; ++tx) {
                const int x0 = static_cast<int>(static_cast<int64_t>(tx) * w / tw);
                const int x1 = std::max(x0 + 1, static_cast<int>(static_cast<int64_t>(tx + 1) * w / tw));
                uint64_t r = 0, g = 0, b = 0, a = 0, count = 0;
                for (int y = y0; y < y1; ++y) {
                    const uint8_t* row = flat.Row(y);
                    for (int x = x0; x < x1; ++x) {
                        const uint8_t* p = row + static_cast<size_t>(x) * 4;
                        r += static_cast<uint64_t>(p[0]) * p[3];
                        g += static_cast<uint64_t>(p[1]) * p[3];
                        b += static_cast<uint64_t>(p[2]) * p[3];
                        a += p[3];
                        ++count;
                    }
                }
                uint8_t* d = rgba.data() + (static_cast<size_t>(ty) * tw + tx) * 4;
                if (a > 0) {
                    d[0] = static_cast<uint8_t>((r + a / 2) / a);
                    d[1] = static_cast<uint8_t>((g + a / 2) / a);
                    d[2] = static_cast<uint8_t>((b + a / 2) / a);
                }
                d[3] = static_cast<uint8_t>((a + count / 2) / count);
            }
        }
        size_t length = 0;
        void* png = tdefl_write_image_to_png_file_in_memory_ex(rgba.data(), tw, th, 4, &length, MZ_DEFAULT_LEVEL, MZ_FALSE);
        if (!png) return {};
        std::vector<uint8_t> out(static_cast<uint8_t*>(png), static_cast<uint8_t*>(png) + length);
        mz_free(png);
        return out;
    }

    // A layer's pixels as a BMAP payload: 'UCRW', RGBA8, straight alpha.
    std::vector<uint8_t> BitmapPayload(const UCRasterLayer& layer) {
        std::vector<uint8_t> out;
        out.reserve(UCD::kPreambleSize + 8 + layer.DataSize());
        UCD::AppendPreamble(out, "UCRW", 1);
        UCD::ByteWriter w(out);
        w.U16(static_cast<uint16_t>(layer.GetWidth()));
        w.U16(static_cast<uint16_t>(layer.GetHeight()));
        w.U8(0);                       // RGBA8
        w.Zeros(3);
        w.Bytes(layer.Data(), layer.DataSize());
        return out;
    }

    // A BMAP payload as a layer of the bitmap's own size: UCRW in any of its
    // pixel formats, or an embedded image file through PixelFX.
    std::shared_ptr<UCRasterLayer> BitmapFromPayload(const std::vector<uint8_t>& payload, std::string& error) {
        std::string fourcc;
        uint8_t version = 0;
        if (!UCD::ReadPreamble(payload, fourcc, version)) { error = Tr("a bitmap section is empty"); return nullptr; }
        if (fourcc == "UCRW") {
            UCD::ByteReader r(payload.data() + UCD::kPreambleSize, payload.size() - UCD::kPreambleSize);
            uint16_t w = 0, h = 0;
            uint8_t format = 0;
            if (!r.U16(w) || !r.U16(h) || !r.U8(format) || !r.Skip(3) || w == 0 || h == 0) {
                error = Tr("a bitmap section is damaged");
                return nullptr;
            }
            static const size_t kBytesPerPixel[] = { 4, 3, 1, 8 };
            if (format > 3) { error = Tr("a bitmap uses a pixel format this program does not read"); return nullptr; }
            const size_t pixels = static_cast<size_t>(w) * h;
            if (r.Remaining() != pixels * kBytesPerPixel[format]) { error = Tr("a bitmap section is damaged"); return nullptr; }
            auto layer = std::make_shared<UCRasterLayer>(w, h);
            const uint8_t* src = r.Here();
            uint8_t* dst = layer->Data();
            for (size_t i = 0; i < pixels; ++i, dst += 4) {
                switch (format) {
                    case 0: std::memcpy(dst, src + i * 4, 4); break;
                    case 1: std::memcpy(dst, src + i * 3, 3); dst[3] = 255; break;
                    case 2: dst[0] = dst[1] = dst[2] = src[i]; dst[3] = 255; break;
                    case 3:   // RGBA16, little-endian: the high byte of each sample
                        for (int c = 0; c < 4; ++c) dst[c] = src[i * 8 + static_cast<size_t>(c) * 2 + 1];
                        break;
                }
            }
            return layer;
        }
#ifdef HAS_LIBVIPS
        // An embedded image file ('PNG ', 'JPEG', 'WEBP' ...).
        try {
            std::vector<uint8_t> file(payload.begin() + UCD::kPreambleSize, payload.end());
            auto layer = std::make_shared<UCRasterLayer>();
            if (layer->FromPixelFX(PixelFX::FileIO::LoadFromMemory(file, ""))) return layer;
        } catch (const std::exception&) {}
        error = TrF("a bitmap ({0}) could not be decoded", fourcc);
#else
        error = TrF("a bitmap ({0}) needs an image decoder this build does not have", fourcc);
#endif
        return nullptr;
    }

    // A text layer's words as a VECT payload: 'UCTF', the box, the defaults
    // and the rich text as an OpenDocument text. Version 2 adds the letter
    // spacing after the font family; a text without any is written as
    // version 1, which every reader of text frames takes.
    std::vector<uint8_t> TextFramePayload(const RasterTextContent& t, const std::vector<uint8_t>& odt) {
        std::vector<uint8_t> out;
        const bool tracked = t.letterSpacingPx != 0.0f;
        UCD::AppendPreamble(out, "UCTF", tracked ? 2 : 1);
        UCD::ByteWriter w(out);
        w.F64(t.x);
        w.F64(t.y);
        w.F64(t.width);
        w.F64(t.height);
        w.U8(t.colour.r); w.U8(t.colour.g); w.U8(t.colour.b); w.U8(t.colour.a);
        w.F32(t.fontSizePx);
        w.String16(t.fontFamily);
        if (tracked) w.F32(t.letterSpacingPx);
        w.FourCC("ODT ");
        w.U32(static_cast<uint32_t>(odt.size()));
        w.Bytes(odt.data(), odt.size());
        return out;
    }

    // Null when the frame is not one this reads - the layer then stays the
    // bitmap it shows (spec 4.7.3).
    std::shared_ptr<RasterTextContent> TextFrameFromPayload(const std::vector<uint8_t>& payload) {
        std::string fourcc;
        uint8_t version = 0;
        if (!UCD::ReadPreamble(payload, fourcc, version) || fourcc != "UCTF" || (version != 1 && version != 2)) return nullptr;
        UCD::ByteReader r(payload.data() + UCD::kPreambleSize, payload.size() - UCD::kPreambleSize);
        auto content = std::make_shared<RasterTextContent>();
        uint8_t rgba[4] = {};
        std::string font, encoding;
        uint32_t length = 0;
        if (!r.F64(content->x) || !r.F64(content->y) || !r.F64(content->width) || !r.F64(content->height) ||
            !r.Bytes(rgba, 4) || !r.F32(content->fontSizePx) || !r.String16(font) ||
            (version >= 2 && !r.F32(content->letterSpacingPx)) ||
            !r.FourCC(encoding) || !r.U32(length) || length > r.Remaining() || encoding != "ODT ") {
            return nullptr;
        }
        const auto finite = [](double v) { return std::isfinite(v); };
        if (!finite(content->x) || !finite(content->y) || !finite(content->width) || !finite(content->height) ||
            !std::isfinite(content->fontSizePx) || !std::isfinite(content->letterSpacingPx)) {
            return nullptr;
        }
        std::vector<uint8_t> odt(r.Here(), r.Here() + length);
        auto words = std::make_shared<UCRichDocument>();
        std::string odtError;
        if (!RichDocumentFromOdt(odt, *words, odtError)) return nullptr;
        content->document = words;
        content->width = std::max(1.0, content->width);
        content->height = std::max(0.0, content->height);
        content->fontFamily = font.empty() ? std::string("Sans") : font;
        content->fontSizePx = std::max(1.0f, content->fontSizePx);
        content->colour = RasterPixel(rgba[0], rgba[1], rgba[2], rgba[3]);
        return content;
    }
}

namespace {
    // What the picture says beside its pixels, after the last layer of the
    // stack, where a reader of 2.2 and before stops (spec 4.7.1). Nothing when
    // it says nothing.
    void AppendPictureProperties(UCD::ByteWriter& stack, double dpiX, double dpiY,
                                 const std::vector<uint8_t>& profile) {
        const bool sized = IsResolution(dpiX) && IsResolution(dpiY);
        if (!sized && profile.empty()) return;
        std::vector<uint8_t> record;
        UCD::ByteWriter r(record);
        r.F64(sized ? dpiX : 0.0);
        r.F64(sized ? dpiY : 0.0);
        r.U32(static_cast<uint32_t>(profile.size()));
        r.Bytes(profile.data(), profile.size());
        stack.U32(static_cast<uint32_t>(record.size()));
        stack.Bytes(record.data(), record.size());
    }

    // `stack` after its last layer. The picture opens without them rather than
    // not at all when they are damaged.
    void ReadPictureProperties(UCD::ByteReader& stack, double& dpiX, double& dpiY, std::vector<uint8_t>& profile) {
        uint32_t length = 0, profileSize = 0;
        double x = 0.0, y = 0.0;
        if (stack.Remaining() == 0 || !stack.U32(length) || length > stack.Remaining()) return;
        UCD::ByteReader r(stack.Here(), length);
        if (!r.F64(x) || !r.F64(y)) return;
        if (IsResolution(x) && IsResolution(y)) { dpiX = x; dpiY = y; }
        if (r.U32(profileSize) && profileSize <= r.Remaining() && IsRgbProfile(r.Here(), profileSize)) {
            profile.assign(r.Here(), r.Here() + profileSize);
        }
    }
}

bool UCRasterDocument::WriteUCD(const std::string& path, std::string& error) const {
    const auto writer = PrepareUCD(layers, true, error);
    return writer && writer->WriteToFile(path, error);
}

std::shared_ptr<const UCD::Writer> UCRasterDocument::TakeUCDCopy(
        std::string& error, const std::vector<std::shared_ptr<UCRasterLayer>>& stack) const {
    return PrepareUCD(stack.empty() ? layers : stack, false, error);
}

std::shared_ptr<UCD::Writer> UCRasterDocument::PrepareUCD(const std::vector<std::shared_ptr<UCRasterLayer>>& stack,
                                                          bool withThumbnail, std::string& error) const {
    if (width > kMaxUCDSide || height > kMaxUCDSide) {
        error = Tr("An UltraCanvas document holds images up to 65535 pixels on a side");
        return nullptr;
    }
    // Every text layer's words first: a text that cannot be written fails
    // the save before anything is.
    std::vector<std::vector<uint8_t>> frames(stack.size());
    for (size_t i = 0; i < stack.size(); ++i) {
        const auto& l = stack[i];
        if (!l->text || !l->text->document) continue;
        std::vector<uint8_t> odt;
        std::string odtError;
        if (!RichDocumentToOdt(*l->text->document, odt, odtError)) {
            error = odtError.empty() ? TrF("Could not write the text of layer {0}", l->name)
                                     : TrF("Could not write the text of layer {0}: {1}", l->name, odtError);
            return nullptr;
        }
        frames[i] = TextFramePayload(*l->text, odt);
    }

    // The stack: every layer bottom first, naming its BMAP (one per layer,
    // in order) and its text frame (numbered among the text layers).
    std::vector<uint8_t> order;
    UCD::ByteWriter s(order);
    s.U8(1);
    s.Zeros(3);
    s.U32(static_cast<uint32_t>(width));
    s.U32(static_cast<uint32_t>(height));
    s.I32(activeLayer);
    s.U32(static_cast<uint32_t>(stack.size()));
    uint32_t nextFrame = 0;
    for (size_t i = 0; i < stack.size(); ++i) {
        const auto& l = stack[i];
        std::vector<uint8_t> record;
        UCD::ByteWriter r(record);
        r.U8(static_cast<uint8_t>((l->visible ? 0x01 : 0) | (l->locked ? 0x02 : 0)));
        r.U8(static_cast<uint8_t>(l->blendMode));
        r.U16(0);
        r.F32(l->opacity);
        r.I32(0);
        r.I32(0);
        r.U32(static_cast<uint32_t>(i));
        r.U32(frames[i].empty() ? kNoSection : nextFrame++);
        r.String16(l->name);
        s.U32(static_cast<uint32_t>(record.size()));
        s.Bytes(record.data(), record.size());
    }
    AppendPictureProperties(s, dpiX, dpiY, colourProfile);

    auto writer = std::make_shared<UCD::Writer>("UCBitmap");
    const bool hidePreview = ucdPassword && ucdHidePreview;
    if (withThumbnail && !hidePreview) {
        if (auto flat = Flatten()) writer->SetThumbnailPng(ThumbnailPng(*flat));
    }
    if (ucdPassword) writer->SetPassword(*ucdPassword, hidePreview);
    writer->AddSection("LAYR", std::move(order));
    for (size_t i = 0; i < stack.size(); ++i) {
        writer->AddSection("BMAP", BitmapPayload(*stack[i]));
        // The OpenDocument text inside is a ZIP already.
        if (!frames[i].empty()) writer->AddSection("VECT", std::move(frames[i]), UCD::Compression::Uncompressed);
    }
    return writer;
}

bool UCRasterDocument::LoadUCD(const std::string& path, std::string& error, const std::string& password) {
    UCD::Reader reader;
    if (!reader.Open(path, error)) return false;
    const bool isProtected = reader.GetHeader().IsEncrypted();
    if (isProtected) {
        if (password.empty()) {
            error = Tr("This UltraCanvas document is password-protected: it opens with its password");
            return false;
        }
        if (!reader.Unlock(password, error)) return false;
    }
    const auto bitmaps = reader.FindSections("BMAP");
    const auto frames = reader.FindSections("VECT");
    const auto stacks = reader.FindSections("LAYR");
    if (bitmaps.empty()) {
        error = TrF("This UltraCanvas document ({0}) holds no image", reader.GetHeader().descriptor);
        return false;
    }
    auto decodeBitmap = [&](uint32_t index) -> std::shared_ptr<UCRasterLayer> {
        if (index >= bitmaps.size()) { error = Tr("The document is damaged: a layer names a missing bitmap"); return nullptr; }
        std::vector<uint8_t> payload;
        if (!reader.Decode(*bitmaps[index], payload, error)) return nullptr;
        std::string why;
        auto layer = BitmapFromPayload(payload, why);
        if (!layer) error = TrF("The document is damaged: {0}", why);
        return layer;
    };

    int w = 0, h = 0, active = 0;
    double statedDpiX = 0.0, statedDpiY = 0.0;
    std::vector<uint8_t> profile;
    std::vector<std::shared_ptr<UCRasterLayer>> loaded;
    if (stacks.empty()) {
        // A single image (a UCBitmap without a layer stack): its first BMAP.
        auto layer = decodeBitmap(0);
        if (!layer) return false;
        layer->name = TrC("layer name", "Background");
        w = layer->GetWidth();
        h = layer->GetHeight();
        loaded.push_back(layer);
    } else {
        std::vector<uint8_t> stack;
        if (!reader.Decode(*stacks.front(), stack, error)) return false;
        UCD::ByteReader r(stack);
        uint8_t version = 0;
        uint32_t cw = 0, ch = 0, count = 0;
        int32_t activeIndex = 0;
        if (!r.U8(version) || !r.Skip(3) || !r.U32(cw) || !r.U32(ch) || !r.I32(activeIndex) || !r.U32(count) ||
            version < 1 || cw == 0 || ch == 0 || cw > static_cast<uint32_t>(kMaxUCDSide) ||
            ch > static_cast<uint32_t>(kMaxUCDSide) || count == 0) {
            error = Tr("The document's layer stack is damaged or of a later kind");
            return false;
        }
        w = static_cast<int>(cw);
        h = static_cast<int>(ch);
        active = activeIndex;
        for (uint32_t i = 0; i < count; ++i) {
            uint32_t length = 0;
            if (!r.U32(length) || length > r.Remaining()) {
                error = Tr("The document's layer stack is damaged");
                return false;
            }
            UCD::ByteReader rec(r.Here(), length);
            r.Skip(length);
            uint8_t flags = 0, blend = 0;
            uint16_t reserved = 0;
            float opacity = 1.0f;
            int32_t x = 0, y = 0;
            uint32_t bitmap = kNoSection, frame = kNoSection;
            std::string name;
            if (!rec.U8(flags) || !rec.U8(blend) || !rec.U16(reserved) || !rec.F32(opacity) || !rec.I32(x) ||
                !rec.I32(y) || !rec.U32(bitmap) || !rec.U32(frame) || !rec.String16(name)) {
                error = Tr("The document's layer stack is damaged");
                return false;
            }
            auto layer = std::make_shared<UCRasterLayer>(w, h, name);
            if (bitmap != kNoSection) {
                auto pixels = decodeBitmap(bitmap);
                if (!pixels) return false;
                layer->CopyFrom(*pixels, x, y);
            }
            layer->visible = (flags & 0x01) != 0;
            layer->locked = (flags & 0x02) != 0;
            layer->opacity = std::isfinite(opacity) ? std::clamp(opacity, 0.0f, 1.0f) : 1.0f;
            // A blend mode this does not know composites as Normal (spec 4.7.2).
            layer->blendMode = blend <= static_cast<uint8_t>(RasterBlendMode::HardLight)
                                   ? static_cast<RasterBlendMode>(blend) : RasterBlendMode::Normal;
            // The words, when this can read them; else the layer stays the
            // bitmap it shows.
            std::vector<uint8_t> payload;
            std::string ignored;
            if (frame != kNoSection && frame < frames.size() && reader.Decode(*frames[frame], payload, ignored)) {
                if (auto content = TextFrameFromPayload(payload)) layer->text = content;
            }
            loaded.push_back(layer);
        }
        ReadPictureProperties(r, statedDpiX, statedDpiY, profile);
    }

    width = w;
    height = h;
    layers.swap(loaded);
    // Saved again, it stays as protected - and as private - as it was.
    SetUCDPassword(isProtected ? password : std::string(), reader.GetHeader().IsPrivate());
    dpiX = statedDpiX; dpiY = statedDpiY;
    colourProfile = std::move(profile);
    activeLayer = std::clamp(active, 0, static_cast<int>(layers.size()) - 1);
    selection.Resize(width, height);
    ResetComposite();
    filePath = path;
    modified = false;
    ClearHistory();
    EmitStructure();
    EmitSelection();
    EmitState();
    return true;
}

} // namespace UltraCanvas
