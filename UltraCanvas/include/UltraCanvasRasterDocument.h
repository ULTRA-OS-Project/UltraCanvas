// include/UltraCanvasRasterDocument.h
// The model behind a bitmap editor: a stack of UCRasterLayers of one canvas
// size, the selection, an undo / redo history, a cached composite pixmap
// for display, and file load / save through PixelFX.
//
// The document is deliberately free of any UI: UltraCanvasPaintSurface
// displays it, UltraPaint's tools edit it through the brush engine, and a
// batch job could drive it with no window at all. Every edit is bracketed by
// BeginEdit() / EndEdit() (pixel changes on one layer) or recorded with
// PushStructuralUndo() (anything that changes the layer list, the canvas or
// the selection) so Undo() / Redo() can restore it.
//
// Filters are applied with ApplyFilter(): the callback receives the active
// layer as a PixelFX image and returns the processed one; the document
// writes it back only where the selection covers, so every PixelFX
// operation is selection-aware without knowing about selections.
//
// Text layers (UCRasterLayer::text) stay text through everything that keeps
// their pixels as the text draws them - layer attributes, moving them in the
// stack, duplicating, a canvas resize or crop (the box moves along) - and
// become bitmaps at the first change that does not: a pixel edit on one
// (whose undo makes it text again), Merge Down, Flatten, scaling, flipping,
// rotating and straightening. Rendering the text is not the document's job: a host renders
// a text layer with RenderTextLayer (UltraCanvasRasterText.h) and puts it in
// with AddLayer or ReplaceLayer.
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasRasterLayer.h"
#include "UltraCanvasRasterSelection.h"
#include "UltraCanvasImage.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class UltraCryptSecureBuffer;   // UltraCrypt/UltraCryptCore.h

namespace UltraCanvas {

namespace UCD { class Writer; }   // UltraCanvasUCDContainer.h

// How ScaleImage works out the new pixels. Interpolation cannot add detail
// that is not there: enlarged, the smooth methods look soft, Nearest looks
// blocky. Pick by the picture.
enum class UCResampleMethod {
    Nearest,    // copies the nearest pixel: pixel art, icons, screenshots at 200 % / 300 % / 400 %
    Bilinear,   // blends the four nearest: quick, the softest
    Bicubic,    // a cubic over sixteen: sharper than bilinear
    Mitchell,   // a balanced cubic: soft but clean, hardly any halo at hard edges - photos
    Lanczos2,   // a windowed sinc over 4 x 4: sharp, with faint halos
    Lanczos3    // a windowed sinc over 6 x 6: the sharpest, slight halos at hard edges (the default)
};

struct UCScaleImageOptions {
    UCResampleMethod method = UCResampleMethod::Lanczos3;
    // An unsharp mask after the resample, 0 (none) to 1 (strong), to win
    // back some of the crispness an enlargement loses. Its radius grows
    // with the enlargement. The colour is sharpened, never the transparency,
    // so an edge against nothing gets no halo of half-transparent pixels.
    // Nearest is never sharpened: it stays an exact copy of the pixels.
    double sharpen = 0.0;
};

// ===== UNDO ENTRY =====
// Either a pixel snapshot of one rectangle of one layer (a stroke, a fill,
// a filter) or a full structural snapshot (layer list + selection + canvas
// size). Structural snapshots clone every layer, so they are only taken
// for operations that need them.
struct RasterUndoEntry {
    std::string label;
    bool structural = false;
    // pixel edit
    int layerIndex = -1;
    Rect2Di rect;
    std::vector<uint8_t> before;
    std::vector<uint8_t> after;
    // The text a pixel edit took off a text layer (null for a bitmap layer):
    // undo puts it back with the pixels, redo takes it off again.
    std::shared_ptr<const RasterTextContent> textBefore;
    // structural edit
    int width = 0, height = 0;
    int activeLayer = 0;
    std::vector<std::shared_ptr<UCRasterLayer>> layersBefore;
    std::vector<std::shared_ptr<UCRasterLayer>> layersAfter;
    std::shared_ptr<UCRasterSelection> selectionBefore;
    std::shared_ptr<UCRasterSelection> selectionAfter;
    int widthAfter = 0, heightAfter = 0;
    // Turned on its side: across is down now, and so are the dots per inch.
    bool swapsDpi = false;
    int activeLayerAfter = 0;
    size_t Bytes() const;
};

class UCRasterDocument {
public:
    UCRasterDocument() = default;
    // A document with one layer of `width` x `height`, filled with `background`
    // (transparent for a transparent canvas).
    UCRasterDocument(int width, int height, const RasterPixel& background = RasterPixel(255, 255, 255, 255));

    // ===== CANVAS =====
    int  GetWidth()  const { return width; }
    int  GetHeight() const { return height; }
    bool IsValid()   const { return width > 0 && height > 0 && !layers.empty(); }
    Rect2Di GetRect() const { return Rect2Di(0, 0, width, height); }

    // ===== RESOLUTION AND COLOUR PROFILE =====
    // Dots per inch, which make a picture's size on paper: taken from the file
    // opened, written into the one saved (a picture file, a *.ucd or a
    // *.ucraster). 0 when the file states none. Scaling keeps them, as it does
    // in other programs: twice the pixels are twice the size.
    double GetDpiX() const { return dpiX; }
    double GetDpiY() const { return dpiY; }
    // Values that are no resolution (0, negative) take it off. Marks the
    // document modified; not an undo step.
    void SetDpi(double x, double y);
    void SetDpi(double dpi) { SetDpi(dpi, dpi); }
    // The ICC profile that says what the pixels' red, green and blue are,
    // empty for plain sRGB. The pixels are never converted, so it is written
    // back into the file saved: without it a picture in a wider colour space
    // (Adobe RGB, Display P3) comes out pale. A profile that was for other
    // pixels than these - a CMYK or grey file's - is not kept.
    const std::vector<uint8_t>& GetColourProfile() const { return colourProfile; }

    // ===== LAYERS =====
    int GetLayerCount() const { return static_cast<int>(layers.size()); }
    std::shared_ptr<UCRasterLayer> GetLayer(int index) const;
    // Index 0 is the bottom of the stack.
    const std::vector<std::shared_ptr<UCRasterLayer>>& GetLayers() const { return layers; }
    int  GetActiveLayerIndex() const { return activeLayer; }
    void SetActiveLayerIndex(int index);
    std::shared_ptr<UCRasterLayer> GetActiveLayer() const { return GetLayer(activeLayer); }

    // Each of these records a structural undo entry and marks the document
    // modified. They return the index of the affected layer (-1 when refused).
    int  AddLayer(const std::string& name = "", const RasterPixel& fill = RasterPixel(0, 0, 0, 0));
    // -1: above the active layer. `label` names the undo entry ("Text" for a
    // text layer a Text tool adds, say).
    int  AddLayer(std::shared_ptr<UCRasterLayer> layer, int atIndex = -1, const std::string& label = std::string());
    int  DuplicateLayer(int index);
    bool RemoveLayer(int index);
    bool MoveLayer(int fromIndex, int toIndex);
    bool MergeLayerDown(int index);
    bool FlattenImage();
    // Attribute edits (name / visibility / opacity / blend / lock) do not
    // touch pixels; they are undoable structural entries too.
    void SetLayerVisible(int index, bool visible);
    void SetLayerOpacity(int index, float opacity);
    void SetLayerBlendMode(int index, RasterBlendMode mode);
    void SetLayerName(int index, const std::string& name);
    void SetLayerLocked(int index, bool locked);
    // Swap in a replacement for the layer at `index` - a text layer rendered
    // again after its text was edited, say - as one undo entry named `label`.
    // The replacement must be canvas-sized; false when it is not (or there
    // is no such layer).
    bool ReplaceLayer(int index, std::shared_ptr<UCRasterLayer> replacement, const std::string& label);
    // A text layer becomes a bitmap layer with the same pixels, undoably
    // ("Rasterize Layer"). False for a layer that is not a text layer.
    bool RasterizeLayer(int index);

    // ===== EDITING A LAYER IN PLACE =====
    // A layer the host is drawing itself while it edits it - an on-canvas
    // text editor shows the text being typed, so the layer's older pixels
    // must not show under it. Left out of GetCompositePixmap() until this is
    // called with null (or with another layer); Flatten(), saving and every
    // edit still see it. Not undoable and not saved: it is a view state.
    void SetInPlaceEditLayer(const std::shared_ptr<UCRasterLayer>& layer);
    std::shared_ptr<UCRasterLayer> GetInPlaceEditLayer() const { return inPlaceEditLayer.lock(); }

    // ===== SELECTION =====
    UCRasterSelection&       GetSelection()       { return selection; }
    const UCRasterSelection& GetSelection() const { return selection; }
    // Call after changing the selection through GetSelection() so the change
    // is undoable and views refresh. `label` names the undo entry.
    void CommitSelectionChange(const std::string& label = std::string());

    // ===== WHOLE-IMAGE GEOMETRY (structural, undoable) =====
    // Resample every layer to the new size, by `options` (Lanczos3 and no
    // sharpening unless asked). The smooth methods and the sharpening run
    // through PixelFX; a build without libvips resamples them bilinearly and
    // does not sharpen. Nearest needs no PixelFX.
    void ScaleImage(int newWidth, int newHeight, const UCScaleImageOptions& options = UCScaleImageOptions());
    // Change the canvas without resampling; existing pixels are placed at
    // (offsetX, offsetY) of the new canvas.
    void ResizeCanvas(int newWidth, int newHeight, int offsetX, int offsetY);
    // Crop the canvas to `r` (every layer, the selection is cleared).
    void CropTo(const Rect2Di& r);
    void FlipHorizontal();
    void FlipVertical();
    void Rotate90(bool clockwise);
    void Rotate180();
    // How many degrees the picture - a scanned or photographed page - lies
    // turned clockwise, at most 15 either way, by its lines of text, rules and
    // edges. Nothing when it has none to go by, as most photos, and in a build
    // without libvips.
    std::optional<double> FindSkew() const;
    // Turns every layer `degrees` anticlockwise about the middle of the
    // canvas, which keeps its size: Straighten(*FindSkew()) sets a page
    // upright. What comes into view at the corners takes the colour of the
    // paper on an opaque layer and is transparent on any other. The selection
    // is cleared. False, and nothing changed, for no angle, when a layer could
    // not be turned, and in a build without libvips.
    bool Straighten(double degrees);

    // ===== PIXEL EDITS =====
    // Bracket a pixel change of `rect` on `layerIndex` (clipped to the
    // canvas). Nested calls are not supported; a second BeginEdit before
    // EndEdit ends the first one. EndEdit takes the "after" snapshot,
    // pushes the undo entry and notifies views for the rectangle. On a text
    // layer the edit takes the text off (the pixels will no longer be what
    // it draws); an edit that changes nothing, or is cancelled, puts it back,
    // and so does undoing the edit. RecordEdit does the same.
    void BeginEdit(const std::string& label, int layerIndex, const Rect2Di& rect);
    bool IsEditing() const { return editing; }
    void EndEdit();
    void CancelEdit();   // restore the "before" pixels, no undo entry
    // While an edit is open, tell views the rectangle changed (a brush
    // stroke calls this per dab so the surface repaints incrementally).
    void NotifyChanged(const Rect2Di& rect);
    // Record an edit whose "before" pixels the caller kept itself (a brush
    // stroke keeps a copy of the layer it started on): `rect` of
    // `layerIndex` is snapshotted from `before` and from the layer as it is
    // now. Cheaper than BeginEdit() over the whole layer when the extent of
    // the change is only known at the end.
    void RecordEdit(const std::string& label, int layerIndex, const Rect2Di& rect, const UCRasterLayer& before);

    // Run a PixelFX operation over the active layer, writing the result back
    // where the selection covers. `op` gets a 4-band uchar sRGB image and
    // must return an image of the SAME size (size-changing operations go
    // through ScaleImage / ResizeCanvas). Returns false and leaves the layer
    // untouched when the op throws or returns an incompatible image. Only
    // in builds with libvips (HAS_LIBVIPS).
#ifdef HAS_LIBVIPS
    using PixelFXOp = std::function<PixelFX::PFXImage(const PixelFX::PFXImage&)>;
    bool ApplyFilter(const std::string& label, const PixelFXOp& op);
    // The same, over an explicit layer.
    bool ApplyFilterToLayer(const std::string& label, int layerIndex, const PixelFXOp& op);
    // Run `op` over a copy of the active layer and return the result as a
    // layer, without touching the document — the live preview of a filter
    // dialog. Null when the op fails.
    std::shared_ptr<UCRasterLayer> PreviewFilter(const PixelFXOp& op) const;
#endif
    // Copy `processed`'s pixels into `layerIndex` where the selection covers
    // (both must be canvas-sized). This is what ApplyFilter does after the op;
    // exposed for callers that compute a result without PixelFX.
    void ApplyProcessedLayer(const std::string& label, int layerIndex, const UCRasterLayer& processed);

    // ===== CLIPBOARD-STYLE HELPERS =====
    // The selected pixels of the active layer as a layer of the selection's
    // bounding size (with the selection applied as alpha); null when there is
    // no active layer. `outOrigin` receives the bounds' top-left.
    std::shared_ptr<UCRasterLayer> CopySelection(Point2Di& outOrigin) const;
    // The same, from the composite of all visible layers.
    std::shared_ptr<UCRasterLayer> CopySelectionMerged(Point2Di& outOrigin) const;
    // Erase the selected pixels of the active layer (transparent).
    void DeleteSelection();
    // Fill the selection on the active layer with a colour.
    void FillSelection(const RasterPixel& colour);
    // Mirror the selected pixels of the active layer inside the selection's
    // bounds - left to right, or top to bottom - over what is there, and the
    // selection with them: one undo step. FlipHorizontal / FlipVertical turn
    // the whole image over. False, and nothing changed, without a selection
    // or on a locked layer.
    bool FlipSelection(bool horizontal);

    // ===== UNDO / REDO =====
    bool CanUndo() const { return !undoStack.empty(); }
    bool CanRedo() const { return !redoStack.empty(); }
    std::string GetUndoLabel() const { return undoStack.empty() ? "" : undoStack.back().label; }
    std::string GetRedoLabel() const { return redoStack.empty() ? "" : redoStack.back().label; }
    void Undo();
    void Redo();
    void ClearHistory();
    // Memory budget for the history; the oldest entries go first.
    void SetUndoMemoryLimit(size_t bytes) { undoMemoryLimit = bytes; TrimHistory(); }
    size_t GetUndoMemoryUsed() const { return undoMemoryUsed; }
    // Record a structural snapshot around a change made directly to the
    // layers (BeginStructuralUndo before, EndStructuralUndo after).
    void BeginStructuralUndo(const std::string& label);
    void EndStructuralUndo();

    // ===== COMPOSITE FOR DISPLAY =====
    // Every visible layer composited over transparency into a premultiplied
    // ARGB32 pixmap of canvas size. Cached: only rectangles invalidated
    // since the last call are recomposited.
    std::shared_ptr<UCPixmap> GetCompositePixmap();
    // Same as a straight-RGBA layer (used for save and "copy merged").
    std::shared_ptr<UCRasterLayer> Flatten() const;
    void InvalidateComposite(const Rect2Di& rect);
    void InvalidateComposite() { InvalidateComposite(GetRect()); }

    // ===== FILES =====
    // Load an image file as a single-layer document (PixelFX). Replaces the
    // current contents and history. Returns false with `error` filled.
    bool LoadFromFile(const std::string& path, std::string& error);
    // Save the flattened image through PixelFX with format from the
    // extension (`options` for the format-specific knobs when given).
    // Without `options`, the user's save settings for the format
    // (UltraCanvasFileLoader::GetImageExportOptions - the Save dialog's
    // Settings button) once they have set any; until then the writer's own
    // defaults.
    // The file becomes the document's own (GetFilePath) and the changes are
    // saved (IsModified is false).
    bool SaveToFile(const std::string& path, std::string& error,
                    const UCImageSave::ImageExportOptions* options = nullptr);
    // The same file as a copy: the document keeps the file it has and its
    // unsaved changes, so the next save writes there and not over the copy.
    bool ExportToFile(const std::string& path, std::string& error,
                      const UCImageSave::ImageExportOptions* options = nullptr) const;
    // A copy of the image as it is now, to be written as a *.ucd by another
    // thread while the document goes on changing: this takes the pixels,
    // which is quick and needs the memory of one more image; the packing and
    // writing is the writer's WriteToFile. Everything SaveUCD keeps, the
    // password protection too, but no thumbnail; the document's file and its
    // unsaved changes stay as they are. `stack`, when not empty, is written
    // in place of the document's layers (canvas-sized, bottom first). Null
    // with `error` filled when there is no such file of this image.
    std::shared_ptr<const UCD::Writer> TakeUCDCopy(std::string& error,
                                                   const std::vector<std::shared_ptr<UCRasterLayer>>& stack = {}) const;
    // Layered project file (*.ucraster): a ZIP holding document.json and one
    // PNG per layer. Keeps layers, names, opacity, blend modes - and a text
    // layer's text (its box and default font in document.json, the rich
    // text itself as layers/<n>.odt beside its PNG, an OpenDocument text any
    // word processor opens), so it opens as text again. The PNG is what it shows on opening, so a font missing on
    // another machine changes nothing until the text is edited.
    bool SaveProject(const std::string& path, std::string& error);
    bool LoadProject(const std::string& path, std::string& error);
    // Layered UltraCanvas document (*.ucd): the UCD layered image
    // (Docs/UltraCanvas/UCD-FileFormat-v2.md, section 4.7) - descriptor
    // UCBitmap, a LAYR layer stack, each layer's pixels as a raw RGBA BMAP,
    // each text layer's words as a UCTF text frame (its box, default font and
    // the rich text as an OpenDocument text), the resolution and the colour
    // profile, and a PNG thumbnail of the composite for filers. Keeps everything a project keeps; needs no
    // libvips. LoadUCD also opens a UCBitmap file without a layer stack, as
    // one layer.
    bool SaveUCD(const std::string& path, std::string& error);
    // `password` opens a password-protected one (IsPasswordProtected); without
    // it, or with a wrong one, the load fails and says which - the document
    // stays as it was.
    bool LoadUCD(const std::string& path, std::string& error, const std::string& password = std::string());
    static bool IsUCDFile(const std::string& path);
    // A *.ucd whose header says it is password-protected (key source 1).
    static bool IsPasswordProtected(const std::string& path);

    // ----- password protection (*.ucd) -----
    // The password this document is saved with as a *.ucd: every section
    // encrypted with XChaCha20-Poly1305 under an Argon2id key (UCD spec 4.3).
    // Held in memory only - in a secure buffer, zeroed when dropped - for as
    // long as the document has it. LoadUCD sets it from the password a
    // protected file was opened with, so saving again keeps the protection;
    // opening any other file drops it. `hidePreview` also leaves the thumbnail
    // out (a PRIVATE document). An empty password removes the protection.
    // Other formats ignore it: the host warns before saving a protected image
    // in one. Saving fails - rather than writing it unprotected - in a build
    // without libsodium (UCD::EncryptionAvailable()).
    void SetUCDPassword(const std::string& password, bool hidePreview = false);
    bool HasUCDPassword() const { return ucdPassword != nullptr; }
    bool GetUCDHidesPreview() const { return ucdHidePreview; }
    // A layered file - *.ucraster or *.ucd: SaveToFile / LoadFromFile keep
    // its layers, text layers included, rather than flatten them.
    static bool IsProjectFile(const std::string& path);

    const std::string& GetFilePath() const { return filePath; }
    void SetFilePath(const std::string& p) { filePath = p; }
    bool IsModified() const { return modified; }
    void SetModified(bool m);

    // ===== NOTIFICATIONS =====
    // Pixels of `rect` (canvas coordinates) changed — views repaint it.
    std::function<void(const Rect2Di&)> onPixelsChanged;
    // Layer list / attributes / active layer / canvas size changed.
    std::function<void()> onStructureChanged;
    // Selection changed.
    std::function<void()> onSelectionChanged;
    // Modified flag flipped, undo/redo availability changed.
    std::function<void()> onStateChanged;

    // Several observers at once - the editing view, a magnifying glass on
    // the same document, the window's panels and title: each adds a
    // listener of its own and removes it when it lets the document go, so
    // none has to chain itself behind another's slot. The four slots above
    // are still fired, first, for the one-observer case. A listener may be
    // removed from inside a callback; the callbacks of one notification
    // run on the list as it was when it began.
    struct Listener {
        // See AboutToChange().
        std::function<void()> aboutToChange;
        std::function<void(const Rect2Di&)> pixelsChanged;
        std::function<void()> structureChanged;
        std::function<void()> selectionChanged;
        std::function<void()> stateChanged;
    };
    using ListenerId = unsigned int;      // never 0
    ListenerId AddListener(Listener listener);
    void RemoveListener(ListenerId id);   // an id that is not listening is ignored

    // The picture is about to change, and nothing of it has been read for that
    // yet: a listener that shows something in the layers that is no part of the
    // picture - an adjustment being tried out - takes it out now, or the change
    // makes it one and history keeps it. Everything here that changes layers or
    // pixels, undo and redo too, says so by itself. Whoever writes into a layer
    // and records it afterwards (RecordEdit) calls this before taking the copy
    // of how the layer was.
    void AboutToChange();

private:
    void EmitPixels(const Rect2Di& rect);
    void EmitSelection();
    void EmitState();
    std::vector<std::pair<ListenerId, Listener>> listeners;
    ListenerId nextListenerId = 1;

    void PushUndo(RasterUndoEntry&& e);
    void TrimHistory();
    void ApplyStructural(const RasterUndoEntry& e, bool toAfter);
    void ApplyPixels(const RasterUndoEntry& e, bool toAfter);
    void ResetComposite();
    void EmitStructure();
    static std::vector<uint8_t> SnapshotRect(const UCRasterLayer& layer, const Rect2Di& r);
    static void RestoreRect(UCRasterLayer& layer, const Rect2Di& r, const std::vector<uint8_t>& data);
    std::vector<std::shared_ptr<UCRasterLayer>> CloneLayers() const;

    int width = 0;
    int height = 0;
    std::vector<std::shared_ptr<UCRasterLayer>> layers;
    int activeLayer = 0;
    UCRasterSelection selection;
    // The selection as last recorded in the history: the "before" of the
    // next CommitSelectionChange().
    std::shared_ptr<UCRasterSelection> lastCommittedSelection;

    // open pixel edit
    bool editing = false;
    RasterUndoEntry pendingEdit;
    // open structural edit
    bool structuralOpen = false;
    RasterUndoEntry pendingStructural;
    // The selection's version when the structural edit opened: a geometry
    // change re-shapes the selection, and the views have to hear about it.
    uint64_t structuralSelectionVersion = 0;

    std::deque<RasterUndoEntry> undoStack;
    std::deque<RasterUndoEntry> redoStack;
    size_t undoMemoryLimit = 768ull * 1024 * 1024;
    size_t undoMemoryUsed = 0;

    std::shared_ptr<UCPixmap> composite;
    std::vector<Rect2Di> compositeDirty;
    bool compositeAllDirty = true;
    std::weak_ptr<UCRasterLayer> inPlaceEditLayer;

    // What SaveProject and SaveUCD write, the document unchanged.
    bool WriteProject(const std::string& path, std::string& error) const;
    bool WriteUCD(const std::string& path, std::string& error) const;
    std::shared_ptr<UCD::Writer> PrepareUCD(const std::vector<std::shared_ptr<UCRasterLayer>>& stack,
                                            bool withThumbnail, std::string& error) const;
    // `path` is the document's file from now on, holding all its changes.
    bool TakeFile(const std::string& path);

    std::string filePath;
    // The *.ucd password (SetUCDPassword); shared, so a copied document keeps it.
    std::shared_ptr<UltraCryptSecureBuffer> ucdPassword;
    bool ucdHidePreview = false;
    bool modified = false;

    double dpiX = 0.0, dpiY = 0.0;
    std::vector<uint8_t> colourProfile;
};

} // namespace UltraCanvas
