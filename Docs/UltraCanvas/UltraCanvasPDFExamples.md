# UltraCanvasPDF Documentation

<!-- doc-check: std::unique_ptr<IPDFDocument> doc; std::unique_ptr<IPDFDocument> other; -->

## Contents

- [Overview](#overview)
  - [Choosing a widget](#choosing-a-widget)
- [Features](#features)
- [Header Include](#header-include)
- [Quick Start: a minimal viewer](#quick-start-a-minimal-viewer)
- [Class Reference: `UltraCanvasPDFView`](#class-reference-ultracanvaspdfview)
  - [Document](#document)
  - [Navigation](#navigation)
  - [Zoom](#zoom)
  - [Search](#search)
  - [Images](#images)
  - [Text selection & export](#text-selection--export)
  - [Layout & style](#layout--style)
  - [Editing passthroughs](#editing-passthroughs)
  - [Callbacks](#callbacks)
  - [Built-in interaction](#built-in-interaction)
- [Example: the full demo toolbar](#example-the-full-demo-toolbar)
  - [Search with up/down navigation](#search-with-updown-navigation)
- [Class Reference: `IPDFDocument` (headless engine)](#class-reference-ipdfdocument-headless-engine)
  - [I/O & metadata](#io--metadata)
  - [Rendering](#rendering)
  - [Text & search](#text--search)
  - [Images](#images-1)
  - [Page operations](#page-operations)
  - [Content editing & annotations](#content-editing--annotations)
- [Implementation Notes](#implementation-notes)
- [See Also](#see-also)

## Overview

**UltraCanvasPDF** is the PDF subsystem: the `UltraCanvasPDFView` widget and the
headless `IPDFDocument` engine. For a preview pane, prefer
[UltraCanvasMediaViewer](UltraCanvasMediaViewer.md) — it wraps this view and
still builds without MuPDF. See *Choosing a widget* below.

The subsystem has two layers:

- **`UltraCanvasPDFView`** — a ready-to-use viewer widget with a thumbnail
  strip, scrollable page render, zoom, and search-hit overlay. This is what the
  *PDF Document Viewer* demo page is built on.
- **`IPDFDocument`** — the headless document engine (MuPDF-backed) for opening,
  rendering, extracting, searching, editing, and saving PDFs without any UI.

The whole subsystem is gated behind the `ULTRACANVAS_PLUGIN_PDF` build option
(requires MuPDF / `libmupdf-dev`).

### Choosing a widget

`UltraCanvasPDFView` is not usually what an application should embed directly.
[UltraCanvasMediaViewer](UltraCanvasMediaViewer.md) **contains** a
`UltraCanvasPDFView` and hands PDFs to it, so choosing the media viewer costs
nothing in PDF capability and decides three things in its favour:

| | `UltraCanvasPDFView` | `UltraCanvasMediaViewer` |
|---|---|---|
| PDF pages, thumbnails, zoom, search | yes | yes — the same view, embedded |
| A receipt photographed as JPEG/PNG/HEIC, or a `.ods`/`.csv` attachment | no | yes, dispatched by file kind |
| Build without MuPDF | the widget does not exist | compiles and runs; other kinds still display |

That last row is the one that bites. `ULTRACANVAS_PLUGIN_PDF` defaults **ON**,
but a machine without MuPDF does not fail the build — `UltraCanvas/CMakeLists.txt`
sets `MUPDF_FOUND FALSE`, prints a `[✗] PDF Plugin - DISABLED` status line
("MuPDF not found…") and carries on. So the option being ON is **not** a promise that the view exists.
Every PDF reference inside the media viewer is `#ifdef ULTRACANVAS_PLUGIN_PDF`-guarded
already; an application that embeds `UltraCanvasPDFView` itself has to repeat
those guards and invent its own fallback, or it silently ships a pane that is
simply absent on such a build.

Embed it the way UltraFiler does — the established preview-pane pattern
(`Apps/UltraFiler/UltraFilerWindow.cpp:829`):

```cpp
preview = CreateMediaViewer("app-preview", 0, 0, 0, 0);
preview->SetTopBarsVisible(false);   // no toolbars in a pane this small
AddChild(preview);
preview->LoadFile(path);             // kind chosen from the file's bytes
```

Use `UltraCanvasPDFView` directly only when the application is a PDF tool as
such — it will never be handed anything but a PDF, and a missing MuPDF is a
reason for it not to run at all. Use `IPDFDocument` when no UI is wanted:
extracting text, searching or rewriting a PDF headlessly.

To open one file full size in a window of its own, see
[UltraCanvasMediaViewerWindow](UltraCanvasMediaViewerWindow.md).

**Version:** 1.1.1
**Headers:** `include/Plugins/Documents/UltraCanvasPDFView.h`,
`include/Plugins/Documents/UltraCanvasPDF.h`
**Namespace:** `UltraCanvas`
**Base Class:** `UltraCanvasUIElement` (the view); `IPDFDocument` (the engine)
**Demo source:** `Apps/DemoApp/UltraCanvasPDFExamples.cpp`

## Features

- **Page rendering** at any DPI/zoom with antialiasing, drop shadow, and a
  white underlay; rendered pages and thumbnails are cached per DPI.
- **Thumbnail strip** (the page inventory) with click-to-jump and independent
  scrolling (toggleable). It only appears for documents with more than one
  page and auto-scrolls to keep the current page's thumb visible. Its width
  follows one of two modes (`SetThumbnailWidthMode`): **relative** — a share of
  the view's width (a quarter by default, capped by `thumbStripWidth`), so the
  page area always stays at least 3× the strip; or **absolute** — an exact
  thumbnail width in pixels, the same strip whatever the view's size, for hosts
  that want a fixed inventory (the UltraFiler preview asks for 56 px). Either
  way each thumbnail is the strip width minus `thumbMargin` on both sides, and
  **as tall as its own page's aspect ratio requires** — so a slot never pads a
  page with empty space, and pages of differing sizes each get their own
  height. Page numbers are sized from the thumbnail they belong to, so they
  shrink with it.
- **Navigation**: next/prev/first/last/go-to-page, plus PageUp/Down, arrows,
  Home/End.
- **Zoom modes**: Fit Page, Fit Width, Actual Size (100%), and custom levels;
  fit modes re-resolve on resize.
- **Zoom by wheel and keyboard**: the wheel zooms about the pointer — the page
  point under the cursor stays under it — and `+` / `-` step, `0` fits the
  page, `1` is 100 % and `W` fits the width. Which of zoom and scroll the plain
  wheel does is `SetWheelAction`. Ctrl+wheel (Cmd+wheel) zooms either way, and
  where the plain wheel zooms, Shift+wheel scrolls, so both stay reachable.
  The default is `WheelAction::Scroll`; `UltraCanvasMediaViewer` sets `Zoom`,
  matching its image surface, where the plain wheel has always zoomed. A
  touchpad's dense stream of wheel events zooms by the travel each one
  measured (`UCEvent::wheelNotches`: Windows, macOS, Wayland, the web - taken
  through `OnWheelTravel`) or, where the platform gives none, by a third of a
  notch each (`UltraCanvasWheelZoomStep`), and steps that arrive between two
  frames add up (`GetPendingZoom`). Where the wheel scrolls, the page and the
  thumbnail strip move by the travel's whole steps: a page turns at its edge,
  which a touchpad's every small move must not do.
- **Search**: case/whole-word/page-range options, hit overlays, active-hit
  highlight, next/prev stepping (F3 / Shift+F3).
- **Interaction**: mouse-wheel scroll, click-drag panning.
  Scrolling is hard-limited: it stops once the page edge sits `pageMargin`
  inside the viewport. From that resting point a further wheel step continues
  into the next (or previous) page — on the last (or first) page it simply
  stops — so a document reads straight through with the wheel. Pages open at
  their top, not vertically centered.
- **Image extraction**: right-click an image on the page to save it via a
  built-in context menu, preserving the original embedded format
  (JPEG/PNG/JPX/…); only images stored with a PDF-internal filter fall back to
  PNG. Also drivable programmatically.
- **Text selection & export**: switch to select mode, drag to select text
  (character-precise, caret to caret), then copy (Ctrl+C) or export the
  selection / whole page to a `.txt` file from the right-click menu. Ctrl+A
  selects all text on the page.
- **Editing** (via the engine): delete / move / insert pages, replace text
  (redact-and-overlay), manage annotations, save.
- **Callbacks** for page, search, active-hit, zoom, error, and document changes.
- **Headless engine**: open from file or memory, extract text/images, search,
  render to pixels, page ops, and save — all without a window.

## Header Include

```cpp
#include "Plugins/Documents/UltraCanvasPDFView.h"   // viewer widget
#include "Plugins/Documents/UltraCanvasPDF.h"       // engine (pulled in by the view)
```

---

## Quick Start: a minimal viewer

```cpp
auto view = UltraCanvas::CreatePDFView("MyPDFView", 0, 0, 800, 600);
view->LoadFromPath("/path/to/document.pdf");   // optional 2nd arg: password
container->AddChild(view);
```

`CreatePDFView(id, x, y, w, h)` returns a `std::shared_ptr<UltraCanvasPDFView>`.
Inside a flex layout, let it grow to fill the available space:

```cpp
view->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
```

---

## Class Reference: `UltraCanvasPDFView`

### Document

```cpp
bool LoadFromPath(const std::string& path, const std::string& password = "");
PDFOpenError GetLastOpenError() const;      // why the last LoadFromPath failed
void SetDocument(std::unique_ptr<IPDFDocument> doc);
IPDFDocument* GetDocument() const;
bool HasDocument() const;

void   SetMaxInMemoryBytes(size_t bytes);   // default 256 MiB, 0 = always stream
size_t GetMaxInMemoryBytes() const;
```

`LoadFromPath()` reads a file of at most `GetMaxInMemoryBytes()` **into memory**
(`IPDFDocument::OpenInMemory`), so the view keeps **no operating system handle**
on it: the document stays on screen while the file is moved, renamed or deleted
— on Windows an open handle refuses those outright, so a viewer or preview pane
that streamed the file would block the very file it is showing. A bigger file is
streamed instead, because holding hundreds of megabytes of PDF in RAM is the
worse trade; raise or lower the limit to move that line, or set 0 to always
stream. `SetDocument()` takes whatever the caller opened, unchanged.

A **password-protected** document opens with its password as the second
argument. When `LoadFromPath()` fails, `GetLastOpenError()` says why, so a
caller can ask for the password instead of calling the file damaged:

```cpp
if (!view->LoadFromPath(path)) {
    switch (view->GetLastOpenError()) {
        case PDFOpenError::NeedsPassword: /* ask for it, then LoadFromPath(path, password) */ break;
        case PDFOpenError::WrongPassword: /* ask again */ break;
        default:                          /* unreadable or damaged */ break;
    }
}
```

A password refusal is not retried as a stream (it would be refused the same
way), and a failed load leaves the document that was shown in place. The media
viewer builds its *Unlock* button on this
([`UltraCanvasMediaViewer.md`](UltraCanvasMediaViewer.md#password-protected-files)).

### Navigation

```cpp
void GoToPage(int page);        // 1-based, clamped
void GoToNextPage();
void GoToPrevPage();
void GoToFirstPage();
void GoToLastPage();
int  GetCurrentPage() const;
int  GetPageCount()   const;
```

### Zoom

```cpp
enum class ZoomMode { FitPage, FitWidth, Custom };

void     SetZoom(float scale);     // absolute scale (1.0 == 100%); switches to Custom
float    GetZoom() const;          // current effective scale
void     SetZoomMode(ZoomMode m);
ZoomMode GetZoomMode() const;
void     ZoomIn();                 // 1.25x step
void     ZoomOut();                // /1.25 step
void     ZoomToFit();              // Fit Page
void     ZoomToWidth();            // Fit Width
void     ZoomActualSize();         // 100%
float    GetZoomPercent() const;   // effective on-screen scale, as a percentage
float    GetPendingZoom() const;   // the scale asked for last; GetZoom() follows on the next frame

// Zoom keeping the page point under `local` (element-local pixels) in place —
// what the wheel does. Outside the page it zooms about the viewport centre.
void SetZoomAt(float scale, const Point2Di& local);
void ZoomInAt(const Point2Di& local);    // 1.1x step, the wheel's
void ZoomOutAt(const Point2Di& local);

// What the plain wheel does over the page. Ctrl+wheel always zooms; with
// Zoom, Shift+wheel scrolls.
enum class WheelAction { Scroll, Zoom };
void        SetWheelAction(WheelAction a);   // default: Scroll
WheelAction GetWheelAction() const;
```

Fit modes recompute their scale from the live viewport every frame, so the page
keeps fitting when the view is resized. The keyboard zooms too while the view
has the focus: `+` / `-` step, `0` fits the page, `1` is actual size and `W`
fits the width (see the interaction table below).

### Search

```cpp
int  SetSearchQuery(const std::string& query);  // returns hit count, jumps to first hit
void ClearSearch();
int  GetSearchHitCount() const;
void NextHit();
void PrevHit();
const std::string& GetSearchQuery() const;
```

### Images

```cpp
std::vector<PDFImageRef> ImagesOnCurrentPage();          // engine order
int  ImageIndexAt(const Point2Di& localPt);             // image under a local point, or -1
bool ExtractImageToFile(int indexOnPage, const std::string& path);
```

Right-clicking an image on the page opens a built-in **Extract Image…** context
menu that prompts for a path (native save dialog) and writes the image. The
**original embedded format is preserved** — JPEG stays JPEG, PNG stays PNG, etc.
(the save dialog defaults to the matching extension). Images stored with a
PDF-internal filter that has no standalone file form (Flate/LZW/CCITT/raw) are
re-encoded to PNG. The format is reported per image as `PDFImageRef::mimeType`,
and the result of a save via `onImageExtracted`.

```cpp
view->onImageExtracted = [](const std::string& path, bool ok) {
    // ok == true → image written to `path`
};

// Headless equivalent (no UI):
auto images = view->ImagesOnCurrentPage();   // each carries .mimeType
view->ExtractImageToFile(0, "/tmp/page-image.jpg");   // bytes are the native format
```

`event.pointer` passed to `ImageIndexAt` is in element-local coordinates (see the
Coordinate System guide). Hit-testing uses the page rect from the last render,
so it reflects the current zoom/scroll.

### Text selection & export

```cpp
enum class MouseMode { Pan, SelectText };
void      SetMouseMode(MouseMode m);     // Pan (default) or SelectText
MouseMode GetMouseMode() const;

bool        HasTextSelection() const;
std::string GetSelectedText();           // selected lines, joined by '\n'
void        ClearTextSelection();
void        SelectAllText();             // all text on the current page
bool        CopySelectionToClipboard();  // copies GetSelectedText()
std::string GetCurrentPageText();
bool        ExportTextToFile(const std::string& path, bool selectionOnly);
```

In `SelectText` mode a left-drag selects text **character by character** — the
drag start and end map to the nearest caret position, and the characters between
them are highlighted with a per-line band (like a normal text editor).
`onSelectionChanged(charCount)` fires as the selection changes. The right-click
menu offers **Copy**, **Export Selected Text…**, **Select All Text**, and
**Export Page Text…**; exports go through a native save dialog and report via
`onTextExported`.

Caret-level selection is backed by `IPDFDocument::ExtractTextChars(page)`, which
returns each character with its bounding box (in PDF user units) and a reading-
order line index.

```cpp
view->SetMouseMode(UltraCanvasPDFView::MouseMode::SelectText);
view->onSelectionChanged = [](int chars) { /* update a status line */ };
view->onTextExported     = [](const std::string& path, bool ok) { /* … */ };

// Headless: pull text without any UI.
std::string all = view->GetCurrentPageText();        // whole page
view->SelectAllText();
view->ExportTextToFile("/tmp/page.txt", /*selectionOnly=*/true);
```

### Layout & style

```cpp
// Even when enabled, the strip only shows for documents with > 1 page.
void SetShowThumbnailStrip(bool show);
bool GetShowThumbnailStrip() const;

// How the page number appears on each thumbnail.
enum class ThumbnailNumberStyle { Caption, Overlay };
void SetThumbnailNumberStyle(ThumbnailNumberStyle s);   // default: Caption
ThumbnailNumberStyle GetThumbnailNumberStyle() const;

// How wide the thumbnails are: a share of the view's width, or a pixel width.
enum class ThumbnailWidthMode { Relative, Absolute };
void SetThumbnailWidthMode(ThumbnailWidthMode m);       // default: Relative
ThumbnailWidthMode GetThumbnailWidthMode() const;
void  SetThumbnailWidth(int pixels);        // Absolute mode (and selects it)
int   GetThumbnailWidth() const;
void  SetThumbnailWidthFraction(float f);   // Relative mode (and selects it)
float GetThumbnailWidthFraction() const;
int   GetEffectiveThumbnailWidth() const;   // what is laid out right now

void SetStyle(const PDFViewStyle& s);
const PDFViewStyle& GetStyle() const;
```

`ThumbnailNumberStyle::Caption` draws a small label beneath each thumbnail (the
default); `Overlay` draws a large translucent page number centred over the page.
Both are sized from the thumbnail's own height —
`PDFViewStyle::thumbOverlayNumberHeight` (default `0.30`) for the overlay and
`thumbLabelHeight` (default `0.10`, clamped to 8–13 px) for the caption — so a
narrow strip gets small numbers instead of oversized ones. The overlay's colour
is `thumbOverlayNumberColor`. The `UltraCanvasMediaViewer` (and with it the
UltraFiler preview) uses the `Overlay` style.

`PDFViewStyle` exposes colors (background, page, shadow, thumb strip/border,
search-hit fill, selection fill, thumbnail overlay number, scrollbar) and
metrics (`thumbStripWidth`, `thumbStripWidthFraction`, `thumbWidth`,
`thumbMargin`, `thumbMaxHeight`, `thumbSpacing`, `pageMargin`,
`pageShadowSize`, `scrollbarWidth`, `defaultDpi`, `thumbOverlayNumberHeight`,
`thumbLabelHeight`).

The inventory is laid out from its width, and the width mode decides where that
comes from:

| Mode | Strip width | Use it for |
|---|---|---|
| `Relative` (default) | `thumbStripWidthFraction` of the view width (0.25), never more than `thumbStripWidth` (160 px) — so the page area keeps at least a 3:1 ratio over the strip | A full viewer window, where the inventory should grow with it |
| `Absolute` | `thumbWidth` (56 px) plus `thumbMargin` on both sides, whatever the view's size; it only gives way when it would take more than half the view | A preview pane, where the inventory should look the same at every pane size |

Subtracting `thumbMargin` on both sides gives the thumbnail width, and each
thumbnail's height follows its own page's aspect ratio (`thumbMaxHeight` caps it
for extreme formats — such a page narrows instead of stretching, keeping its
proportions). There is no fixed thumbnail height to set. Changing the mode or
either width re-lays out the strip and re-renders the thumbnails at their new
size.

```cpp
// A preview pane: 56 px thumbnails whatever the pane's width.
view->SetThumbnailWidth(56);
// Back to growing with the view: a fifth of its width.
view->SetThumbnailWidthFraction(0.2f);
```

### Editing passthroughs

```cpp
bool DeleteCurrentPage();
bool MovePage(int fromPage, int toPage);
bool InsertBlankPageAt(int at, float widthPt, float heightPt);
bool SaveAs(const std::string& path, const PDFSaveOptions& opts = PDFSaveOptions());

// Content editing (M3)
bool ReplaceTextAt(const Rect2Df& bboxPt, const std::string& newText);
bool ApplyPendingRedactions();
std::vector<PDFAnnotation> ListAnnotationsOnCurrentPage();
bool DeleteAnnotation(int indexOnCurrentPage);
```

### Callbacks

```cpp
std::function<void(int currentPage, int totalPages)> onPageChanged;
std::function<void(int hitCount)>                    onSearchResults;
std::function<void(int activeHit, int totalHits)>     onActiveHitChanged;
std::function<void(float zoomPercent)>                onZoomChanged;
std::function<void(const std::string& path, bool ok)> onImageExtracted;
std::function<void(int selectedChars)>                onSelectionChanged;
std::function<void(const std::string& path, bool ok)> onTextExported;
std::function<void(const std::string&)>               onError;
std::function<void()>                                 onDocumentChanged;
```

Wire callbacks **before** `LoadFromPath` so the initial page/zoom are reflected
immediately.

### Built-in interaction

Clicking the view gives it the keyboard focus, so the keys below work in a host
that focuses something else (a preview pane beside a file list).

| Input | Action |
|-------|--------|
| Mouse wheel | The configured `WheelAction` over the page — by default scroll it, continuing into the next/previous page at its bottom/top edge. Over the thumbnail strip the wheel always scrolls the strip |
| Ctrl + wheel | The other action: zoom about the pointer by default, or scroll when `WheelAction::Zoom` is set |
| + / - (or = / _, and the keypad) | Zoom in / out |
| 0 / 1 / W | Fit the page / 100 % / fit the width |
| Click-drag on page | Pan |
| Click thumbnail | Jump to that page |
| Drag (in select mode) | Marquee-select text lines |
| Ctrl+C / Ctrl+A | Copy selection / select all text on the page |
| Right-click | Context menu: extract image and/or copy & export text |
| PageUp/Down, ↑/↓ | Prev / next page |
| Home / End | First / last page |
| F3 / Shift+F3 | Next / previous search hit |

---

## Example: the full demo toolbar

This mirrors `Apps/DemoApp/UltraCanvasPDFExamples.cpp` — a viewer with a
navigation / zoom / search toolbar, a page indicator, and a status row showing
the zoom level.

```cpp
auto view = CreatePDFView("DemoPDFView", 0, 0, 0, 0);
view->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
    .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
std::weak_ptr<UltraCanvasPDFView> viewWeak = view;

// Status read-outs.
auto pageLabel = std::make_shared<UltraCanvasLabel>("PageLabel", 0, 0, 120, 30);
auto zoomLabel = std::make_shared<UltraCanvasLabel>("ZoomLabel", 0, 0, 80, 22);

view->onPageChanged = [pageLabel](int cur, int total) {
    pageLabel->SetText("Page " + std::to_string(cur) + " / " + std::to_string(total));
};
view->onZoomChanged = [zoomLabel](float percent) {
    zoomLabel->SetText(std::to_string((int)std::lround(percent)) + "%");
};
view->onError = [](const std::string& msg) { /* show error */ };

view->LoadFromPath(NormalizePath(GetResourcesDir() + "media/sample.pdf"));

// Navigation + zoom buttons.
auto prev = CreateButton("Prev", 0, 0, 60, 30, "Prev");
prev->onClick = [viewWeak]{ if (auto v = viewWeak.lock()) v->GoToPrevPage(); };
// …Next, Zoom -, Zoom + similarly (v->GoToNextPage / v->ZoomOut / v->ZoomIn)…

// Zoom presets dropdown.
auto zoom = CreateDropdown("ZoomMode", 0, 0, 120, 30);
for (auto s : {"Fit Page","Fit Width","Actual Size","50%","75%","100%","125%","150%","200%"})
    zoom->AddItem(s);
zoom->SetSelectedIndex(0, false);   // Fit Page == the view's default
zoom->onSelectionChanged = [viewWeak](int index, const DropdownItem&) {
    auto v = viewWeak.lock(); if (!v) return;
    switch (index) {
        case 0: v->ZoomToFit();      break;
        case 1: v->ZoomToWidth();    break;
        case 2: v->ZoomActualSize(); break;
        case 3: v->SetZoom(0.50f);   break;
        case 4: v->SetZoom(0.75f);   break;
        case 5: v->SetZoom(1.00f);   break;
        case 6: v->SetZoom(1.25f);   break;
        case 7: v->SetZoom(1.50f);   break;
        case 8: v->SetZoom(2.00f);   break;
    }
};
```

### Search with up/down navigation

```cpp
auto search = CreateTextInput("Search", 0, 0, 180, 30);
search->SetPlaceholder("Search...");
std::weak_ptr<UltraCanvasTextInput> searchWeak = search;

auto doSearch = [viewWeak, searchWeak]{
    auto v = viewWeak.lock(); auto s = searchWeak.lock();
    if (v && s) v->SetSearchQuery(s->GetText());
};
search->onEnterPressed = [doSearch](const std::string&){ doSearch(); return true; };

view->onSearchResults = [](int hits) { /* "N match(es) found" */ };
view->onActiveHitChanged = [](int active, int total) {
    if (total > 0) { /* "Match {active} of {total}" */ }
};

// ▲ / ▼ step through results.
auto prevHit = CreateButton("PrevHit", 0, 0, 36, 30, "\xE2\x96\xB2");  // ▲
prevHit->onClick = [viewWeak]{ if (auto v = viewWeak.lock()) v->PrevHit(); };
auto nextHit = CreateButton("NextHit", 0, 0, 36, 30, "\xE2\x96\xBC");  // ▼
nextHit->onClick = [viewWeak]{ if (auto v = viewWeak.lock()) v->NextHit(); };
```

---

## Class Reference: `IPDFDocument` (headless engine)

Obtain a document via the factory, or directly from the view with
`GetDocument()`.

```cpp
#include "Plugins/Documents/UltraCanvasPDF.h"

auto doc = UltraCanvas::OpenPDF("/path/to/file.pdf");   // nullptr on failure
// or: auto doc = PDFEngineFactory::Create(PDFEngineKind::Auto);
```

### I/O & metadata

```cpp
bool Open(const std::string& path, const std::string& password = "");
bool OpenInMemory(const std::string& path, const std::string& password = "");
bool OpenFromBytes(const std::vector<uint8_t>& data, const std::string& password = "");
bool Save(const std::string& path, const PDFSaveOptions& opts = PDFSaveOptions());
bool SaveIncremental(const std::string& path);
void Close();
bool IsOpen() const;
bool IsDirty() const;
const std::string& GetSourcePath() const;
PDFOpenError GetLastOpenError() const;      // NoError, NeedsPassword, WrongPassword, Failed

PDFDocumentInfo GetInfo() const;            // title/author/dates/version/encryption…
int             GetPageCount() const;
PDFPageInfo     GetPageInfo(int pageNumber) const;   // size in pt, rotation, label
```

`Open()` **streams**: the engine reads pages from the file on demand and keeps it
open for as long as the document lives. `OpenInMemory()` reads the whole file
first and opens the document from that buffer, so nothing holds the file
afterwards — it still reports `path` as its source and saves normally, and only
`SaveIncremental()` is unavailable (appending to a file needs a document backed
by it, and returns `false` on a memory-opened one). Use `OpenInMemory()` whenever
the document is merely being displayed and the file must stay movable; use
`Open()` for a document too big to hold in memory.

`GetLastOpenError()` says why the last `Open*` failed: `NeedsPassword` (the
document is encrypted and no password was given), `WrongPassword` (the one
given does not open it), `Failed` (unreadable, not a PDF, damaged); `NoError`
after a successful open. An engine that cannot tell answers `NoError`.

`PDFSaveOptions`: `linearize` (web-optimize), `garbageCollect`, `deflateStreams`,
`cleanContentStreams`.

### Rendering

```cpp
PDFRenderSettings s; s.dpi = 150.0f; s.colorMode = PDFColorMode::RGBA;
PDFRenderedPage page = doc->RenderPage(1, s);   // page.pixels is premultiplied RGBA
PDFRenderedPage thumb = doc->RenderThumbnail(1, /*maxDim*/ 180);
```

### Text & search

```cpp
std::string              text  = doc->GetPageText(1);
std::vector<PDFTextRun>  runs  = doc->ExtractTextRuns(1);    // one run per line + bbox
std::vector<PDFTextChar> chars = doc->ExtractTextChars(1);   // per-char + bbox + lineIndex

PDFSearchOptions opts; opts.caseSensitive = false; opts.maxHits = 5000;
std::vector<PDFTextRun> hits = doc->Search("invoice", opts);
for (const auto& h : hits)
    printf("page %d: \"%s\"\n", h.pageNumber, h.text.c_str());
```

### Images

```cpp
for (const PDFImageRef& img : doc->ListImages(1)) {
    std::vector<uint8_t> bytes = doc->ExtractImageBytes(img);  // img.mimeType tells the format
}
```

### Page operations

```cpp
doc->DeletePage(3);
doc->MovePage(/*from*/ 5, /*to*/ 2);
doc->InsertBlankPage(/*at*/ 1, /*widthPt*/ 595, /*heightPt*/ 842);   // A4

// Merge pages 1..3 of another document so they land at position 4. `other`
// may be a separately opened file: the engine bridges the two even when each
// document owns its own MuPDF context (it serializes + re-grafts internally).
auto other = OpenPDF("appendix.pdf");
doc->MergeFrom(*other, /*srcStart*/ 1, /*srcEnd*/ 3, /*insertAt*/ 4);
doc->Save("out.pdf");
```

From the widget, the same merge is one call — it opens the file, grafts the
range, releases it, and navigates to the first merged page:

```cpp
pdfView->MergeFromFile("appendix.pdf", /*srcStart*/ 1, /*srcEnd*/ 3,
                       /*insertAt*/ 4);
pdfView->MergeFromFile("cover.pdf");            // whole file, appended at the end
pdfView->MergeFromDocument(*other, 1, 0, 1);    // already-open doc, prepended
pdfView->SaveAs("out.pdf");
```

### Content editing & annotations

```cpp
// Replace the text under a run's bbox (lossless redact-and-overlay).
auto runs = doc->ExtractTextRuns(1);
doc->ReplaceText(runs[0], "REPLACED");

doc->AddTextAnnotation(1, Rect2Df(72, 72, 200, 24), "Reviewed");
doc->RedactRect(1, Rect2Df(100, 100, 120, 16));
doc->ApplyPendingRedactions(1);

for (const PDFAnnotation& a : doc->ListAnnotations(1)) { /* a.type, a.contents… */ }
doc->DeleteAnnotation(1, /*indexOnPage*/ 0);
```

The same edits are reachable from the widget via `ReplaceTextAt`,
`ApplyPendingRedactions`, `ListAnnotationsOnCurrentPage`, `DeleteAnnotation`,
`DeleteCurrentPage`, `MovePage`, `InsertBlankPageAt`, `MergeFromFile`,
`MergeFromDocument`, and `SaveAs`.

---

## Implementation Notes

- **Build flag.** All PDF code is compiled only when `ULTRACANVAS_PLUGIN_PDF`
  is ON; it links MuPDF (`libmupdf` / `libmupdf-dev`). Guard PDF-specific code
  with `#ifdef ULTRACANVAS_PLUGIN_PDF`.
- **Coordinate units.** Text/image/annotation bounding boxes are in **PDF user
  units** (1pt = 1/72"), origin at the page top-left. Page size from
  `GetPageInfo` is in points; the view scales these by the current zoom/DPI.
- **Pixel format.** `RenderPage`/`RenderThumbnail` return premultiplied RGBA
  (Cairo-compatible) or 8-bit gray, per `PDFColorMode`.
- **Caching.** The view caches rendered pages keyed by DPI and thumbnails by
  page; zoom and resize invalidate the page cache automatically (thumbnails
  survive those), while loading another document or editing pages
  (delete/move/insert/merge/replace/redact) drops both caches.
- **Threading.** Treat a single `IPDFDocument` as not thread-safe; render/edit
  from the UI thread (or serialize access).
- **Drawing custom overlays.** If you subclass or draw on top of the view,
  remember the framework renders and hit-tests in **element-local** coordinates
  — see the
  [Coordinate System & Positioning Guide](UltraCanvasCoordinateSystemGuide.md).

## See Also

- [Coordinate System & Positioning Guide](UltraCanvasCoordinateSystemGuide.md) -
  local vs. parent vs. window frames (relevant for custom PDF overlays)
- [UltraCanvasToolbarExamples](UltraCanvasToolbarExamples.md) - building the viewer toolbar
- [UltraCanvasDropDownExamples](UltraCanvasDropDownExamples.md) - the zoom presets dropdown
- [UltraCanvasTextInputExamples](UltraCanvasTextInputExamples.md) - the search box
- `Docs/Modules/PDF/README.md` - subsystem design notes and roadmap
</content>
