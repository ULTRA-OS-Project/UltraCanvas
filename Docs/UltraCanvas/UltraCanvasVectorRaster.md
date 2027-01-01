# Vector artwork → pixels

<!-- doc-check: std::string path; void ShowError(const std::string& message); void ShowStatus(const std::string& message); -->

`UltraCanvasVectorRaster.h` turns a vector file into an editable
[`UCRasterLayer`](UltraCanvasPaintSurface.md) at a size the caller chooses.
It is the answer to "the user dropped an SVG on a bitmap editor" — and to
anything else that needs a drawing as pixels: a thumbnail, a texture, a
layer to paint over.

A vector file has no pixels, only instructions. Deciding *how many* pixels is
therefore part of opening one, and the point of this header is that the
drawing is rendered **at** the size asked for rather than rendered small and
scaled up.

```cpp
#include "UltraCanvasVectorRaster.h"

if (IsVectorGraphicsPath(path)) {
    const VectorSourceInfo info = InspectVectorFile(path);   // natural size, pages
    VectorRasterOptions options;
    options.width  = info.naturalWidth * 4;                  // 4x for print
    options.height = info.naturalHeight * 4;
    std::string error;
    if (auto layer = RasterizeVectorFile(path, options, error)) {
        document->AddLayer(layer);
    } else {
        ShowError(error);
    }
}
```

## The two rasterizers

One call, two paths, picked per file. `InspectVectorFile()` reports which one
applies (`VectorSourceInfo::source`) and who does the work
(`VectorSourceInfo::provider`).

| `VectorRasterSource` | Formats | How |
|---|---|---|
| `ImagePipeline` | `.svg`, `.svgz`, `.pdf`, `.ai`, `.eps`, `.ps` | libvips: `svgload` (librsvg), `pdfload` (poppler/pdfium), the PostScript delegate. Rendered at the resolution that produces the requested size — `PixelFX::FileIO::LoadSvg` / `LoadPdf` underneath. |
| `GraphicsPlugin` | whatever a registered `IGraphicsPlugin` claims and `GraphicsFormatDetector` files as `Vector` — the [Vector plugin](UltraCanvasVectorConverters.md)'s DXF / DWG (including the drawing family's `.dwt`, `.dws` and `.sv$`) / EMF / WMF / XAR, the CDR and XAR viewer plugins | a format a reader turns into a document (the Vector plugin's, through the vector preview seam, `UltraCanvasVectorPreview.h`) is read once and drawn by `RasterizeVectorDocument`: its page is the natural size, and the drawing is scaled to the pixels asked for. Anything else a plugin claims has its element given the target bounds and rendered into an offscreen `IRenderContext`; the premultiplied ARGB32 pixels are read back and un-premultiplied into the layer. |
| `Unsupported` | everything else | nothing in this build reads it; `VectorSourceInfo::error` says so. |

Both halves are **runtime** answers. The libvips half depends on how libvips
was built (a build without librsvg cannot rasterize SVG), the plugin half on
which plugins the application registered — `ULTRACANVAS_PLUGIN_VECTOR` is off
by default, so DXF and friends appear only once a host turns it on and calls
`RegisterVectorFormatsPlugin()`. `GetVectorRasterExtensions()` lists what this
particular process can actually do, which is what a file filter should show.

## Sizing

`VectorRasterOptions::width` / `height` are pixels:

| Given | Result |
|---|---|
| both 0 | the natural size (`VectorSourceInfo::naturalWidth/Height`) |
| one of them | the other follows the natural aspect ratio |
| both | exactly that, aspect ratio ignored |

The natural size is what the artwork asks for: SVG user units, PDF points at
72 dpi, the page of a drawing a reader turns into a document (an EMF's frame, a
DXF's extents) in points. A print-resolution raster is that size scaled — `width =
naturalWidth * dpi / 72` for a PDF page, so a 595 × 842 pt A4 page at 300 dpi
is 2480 × 3508.

`maxPixels` (256 Mpx by default) is the guard that turns a mistyped size into
an error instead of a multi-gigabyte allocation. It is counted on the target
size, before anything is rendered.

`background` is painted *under* the drawing, so an SVG with no backdrop keeps
its transparency by default and `RasterPixel(255, 255, 255, 255)` flattens it
onto white without touching what is drawn on top.

`page` selects the page of a paged source; `VectorSourceInfo::pageCount` says
how many there are (1 for everything but PDF).

### A password-protected PDF

A PDF (or `.ai`) that does not open without its password reports it rather
than failing like a damaged file: `InspectVectorFile(path)` comes back with
`ok` false and `passwordRequired` true. Ask for the password and inspect
again with it - `passwordWrong` says the one given does not open it either -
then hand it to the rasterizer in `VectorRasterOptions::password`:

```cpp
VectorSourceInfo info = InspectVectorFile(path);
if (!info.ok && info.passwordRequired) {
    const std::string password = "tulip";            // what the user typed
    info = InspectVectorFile(path, password);
    if (info.passwordWrong) { /* ask again */ }
    VectorRasterOptions options;
    options.password = password;
    std::string error;
    auto layer = RasterizeVectorFile(path, options, error);
    if (!layer) ShowError(error);
}
```

Which refusals are about a password is decided from the file, not from the
loader's wording (poppler says *"Document is encrypted"* for a missing and a
wrong password alike): the refused PDF names an `/Encrypt` dictionary. A
password given to a file that has none is ignored.

libvips' `pdfload` takes a password from libvips 8.13 on. Built against an
older one (Ubuntu 22.04 ships 8.12), the framework opens a protected PDF
through poppler-glib instead - CMake looks for it only then - so the
password works the same everywhere.

## Elements of a loaded drawing

`RasterizeVectorElements` is the same job for a drawing that is already open:
it draws chosen elements of a `VectorDocument` - an editor's selection, say -
into a fresh layer. It is how a drawing program's *Copy* gives other programs
a picture.

```cpp
#include "UltraCanvasVectorRaster.h"

std::string error;
Rect2Dd where;   // optional: the document rectangle the layer covers
auto layer = RasterizeVectorElements(*document, selection->Elements(),
                                     1.0,          // pixels per point
                                     error, &where);
if (!layer) ShowStatus(error);   // nothing visible, or too large
```

- **Scale** is pixels per document point. 1 gives a pixel a point, which is
  the size `RasterizeVectorFile` renders a drawing at naturally, so a copy
  pasted into a bitmap editor is as big as the same drawing dropped on it.
- **Where** each element is drawn is where it sits in the document: its own
  transform and every ancestor's are applied, and definitions (gradients,
  clip paths, symbols) resolve against the document. Elements are drawn in
  the order given, so pass them in drawing order.
- **Cropped** to the pixels the elements paint: the render area is the box
  they paint, every line whole (`VectorEdit::PaintBounds`: width, caps,
  joins, arrowheads), grown by as far as their shadows, glows, feathers,
  outward contours and outer bevels reach, plus a margin for what is
  measured loosely (text, blends, moulds); the render is then trimmed, which
  keeps every stroke and shadow and drops empty margin. The
  render area starts on a whole pixel, so an edge on a whole point stays
  crisp.
- The background is transparent. Null comes back with `error` set when there
  are no elements, nothing visible, a scale that is not positive, or a result
  larger than `maxPixels` (64 Mpx by default - a clipboard copy, not a print).

## A loaded drawing's page

`RasterizeVectorDocument` draws the whole page of an open `VectorDocument` -
what a drawing program's *Export* writes as a PNG or a JPEG. A drawing has no
pixel size of its own, so it is drawn **at** the size asked for, sharp at any
size, never drawn small and stretched:

<!-- doc-check: std::shared_ptr<VectorStorage::VectorDocument> drawing; void ShowStatus(const std::string&); -->
```cpp
#include "UltraCanvasVectorRaster.h"

VectorRasterOptions options;
options.width = 3200;                 // the height follows the page's shape
std::string error;
auto page = RasterizeVectorDocument(*drawing, options, error);
if (!page) ShowStatus(error);         // no page size, or too large
```

- **The page** is the document's view box (0,0 to its `Size` where it has
  none). Both sides 0 give a pixel a document unit; one side 0 follows the
  page's shape; both given scale each side on its own, so a size in another
  shape stretches the page to it.
- **Background**: the document's own `BackgroundColor` is drawn, and
  `options.background` under it - transparent by default, so a PNG keeps
  what the page leaves empty.
- Null comes back with `error` set for a document with no page size or a
  size larger than `options.maxPixels` (256 Mpx by default).

An application does not call it to export: `UltraCanvasFileLoader::
SaveVectorDocument(document, path, size, ...)` does, for every bitmap type
this build writes, with the types from `AddVectorDocumentSaveTypes` - see
[FileLoader](../Modules/FileLoader/README.md#a-drawing-saved-as-a-bitmap).
ArtCreator's Export is those two calls.

## What it is not

- **Not a vector editor.** The document model, the converters between vector
  formats and the editable `VectorDocument` are
  [UltraCanvasVectorConverters](UltraCanvasVectorConverters.md); this header
  throws the vector data away and hands back pixels.
- **Not the other direction.** Pixels → SVG is the
  [Vectorizer](../Modules/Vectorizer/README.md) plugin.
- **Not a display path.** An element that shows a drawing on screen should
  stay vector and re-render on zoom (`UltraCanvasVectorElement`,
  `UCSvgDocument::RenderPixmap` for SVG with its parse-once cache). Rasterize
  when the pixels are the point — when they are going to be edited, filtered
  or saved as a bitmap.

## Consumers

UltraPaint: dropping or opening a drawing asks for the raster size and then
comes through here (`Apps/UltraPaint/UltraPaintWindow.cpp`,
`UltraPaintImportDialog`); a password-protected PDF asks for its password
first, again while it is wrong.

ArtCreator: *Copy* puts the selection on the system clipboard as a PNG made
by `RasterizeVectorElements`, and *Export* writes PNG, JPEG and the other
bitmap types through `UltraCanvasFileLoader::SaveVectorDocument`, which
draws the page with `RasterizeVectorDocument`
(`Apps/ArtCreator/ArtCreatorWindow.cpp`, `core/UltraCanvasFileLoader.cpp`).

## On a worker thread

Drawn on a worker thread, everything here takes its turn: hold
`LockVectorDrawing()` around the call, since the text in a drawing goes through
the process-wide font machinery. The Filer's thumbnails and
`UltraCanvasFileLoader::LoadPicture`, which draws any file as a picture for one
place, do.

## Tests

`Tests/VectorRasterTest.cpp` (CTest target `VectorRasterTest`): the natural
size is the size the artwork asks for, a requested size is delivered exactly,
one dimension keeps the aspect ratio, the background composites under the
drawing, and an absurd size is refused rather than allocated. It reports
`[SKIP]` on a build with no SVG rasterizer instead of failing. Its
`RasterizeVectorElements` checks need no file rasterizer and run on every
build: the crop to what is painted, a stroke past the bounds, the scale, an
ancestor's transform, and the refusals. So do its `RasterizeVectorDocument`
checks: the natural size, a page twenty times larger with a hard edge, one
side following the page's shape, a size in another shape, both backgrounds,
and the refusals. A password-protected PDF (`Tests/fixtures/pdf-aes256-locked.pdf`)
reports a missing and a wrong password as such, is refused without one, and
measures and rasterizes with the right one.

`Tests/VectorFileSizeTest.cpp` (CTest target `VectorFileSizeTest`) writes a
drawing in each format the Vector plugin writes and reads (EMF, WMF, DXF,
DWG, ODG, XAR, CDR) and rasterizes the file: its page is the natural size,
and at a width alone the drawing keeps the page's shape and is scaled to
it - the pixels drawing the document read back gives.

## See also

- [UltraCanvasVectorConverters](UltraCanvasVectorConverters.md) — the vector
  format matrix and the `VectorDocument` model
- [UltraCanvasPaintSurface](UltraCanvasPaintSurface.md) — `UCRasterLayer`,
  `UCRasterDocument` and the editing surface
- [BitmapHandlingArchitecture](BitmapHandlingArchitecture.md) — why a vector
  source is rasterized at display size and re-rasterized when that changes
- [PixelFX](../Modules/PixelFX/README.md) — the libvips-backed image pipeline
