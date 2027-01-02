# UltraCanvasMediaViewer

A comprehensive, self-contained media viewer widget
(`include/UltraCanvasMediaViewer.h`, `core/UltraCanvasMediaViewer.cpp`).
One widget displays every media kind the framework knows, chooses the right
display view automatically from the file kind, and brings its own chrome: a
folder breadcrumb, one compact toolbar (open / save as / print / navigation /
slideshow / transitions, then zoom / rotate / mirror / adjust / curves), an image
adjustments panel and a bottom info bar with a Details panel.

The toolbar is **flat, small (16 px) icons with tooltips**, not captions, so
one row holds every control; a window too narrow for it scrolls the row (mouse
wheel, or the chevron at its edge) instead of clipping it. Every icon comes from the
framework's own set under `media/icons/` and is drawn as a mask, so it takes the
toolbar's foreground colour and greys out with the button; hovering shows the
caption, with the key where there is one:

| Group | Icon | Tooltip |
|---|---|---|
| Browse | `folder-open` | Open a file or folder |
| Browse | `save` | Save as… (Ctrl+S) - every kind of file, as itself or as a similar type; greyed where there is nothing to save, see [Saving any other file](#saving-any-other-file) |
| Browse | `print` | Print (Ctrl+P) - greyed where the file on show does not print, see [Printing](#printing) |
| Browse | `angle-left`, `angle-right` | Previous file (Left), Next file (Right) |
| Browse | `slideshow` (toggle; `slideshow-pause` while it plays) | Start the slideshow (Space); Pause the slideshow (Space) while it plays |
| Browse | `repeat` (toggle) | Auto-replay: play every entry, then start the list again |
| Browse | text dropdowns | Slideshow interval (`5 s` …), Slideshow transition (`Cross fade` …) |
| Browse | `fullscreen` | Full screen (F11; Escape ends it) - see [Full screen and the context menu](#full-screen-and-the-context-menu) |
| View | `zoom-out`, `zoom-in`, `zoom-fit` | Zoom out (-), Zoom in (+), Fit to window |
| View | text dropdown | Zoom level (`Fit`, `25%` … `400%`) |
| View | `rotate-left`, `rotate-right` | Rotate left, Rotate right |
| View | `mirror-h`, `mirror-v` | Mirror horizontally, Mirror vertically |
| Edit | `settings-sliders` (toggle) | Adjustments: gamma, brightness, colour, sharpen |
| Edit | `curves` | Curves |

The browse group is always there (*Save as* and Print greyed where they do not apply); the view and edit groups only as far as the
file on show takes them - see
[Tools per kind of file](#tools-per-kind-of-file). *Details* is not on the
toolbar: its button sits at the right end of the info bar.

The three dropdowns stay text because a value picker shows its value; the
interval and transition ones start on the defaults. The Slideshow toggle
follows the state however it changed: Space and `PlaySlideshow()` /
`PauseSlideshow()` press and release it too, and while the slideshow plays
its icon is a pause sign (`slideshow-pause`) and its tooltip says *Pause the
slideshow*. A click on the picture while the slideshow plays pauses it, and
does nothing else (the image surface would otherwise take it for Next).
The repeat toggle follows `SetAutoReplay()` the same way - see
[Auto-replay](#auto-replay).

Used full-window by the **UltraViewer** app (`Apps/UltraViewer`) and as the
embedded preview pane of **UltraFiler** (`Apps/UltraFiler`, with
`SetTopBarsVisible(false)`). To open one file full size in a window of its own —
what a double-click asks for when a pane is too small for the file — see
[UltraCanvasMediaViewerWindow](UltraCanvasMediaViewerWindow.md), which wraps a
viewer in a top-level window.

## Choosing this over a single-format view

Prefer this widget over embedding a format-specific view
([UltraCanvasPDFView](UltraCanvasPDFExamples.md#choosing-a-widget),
`UltraCanvasSpreadsheet`, `UltraCanvasEBookViewer`, …) whenever the pane shows
*whatever the user put there*. The single-format views are not an alternative to
this one — this widget owns instances of them and dispatches by file kind, so
using it costs nothing in capability and gains two things:

- **Kinds you did not plan for.** A pane built for PDFs meets a receipt
  photographed as a JPEG, an `.ods` attachment, a `.eml` body. Each is a
  different widget; the dispatch is already written here.
- **Builds where a plugin is absent.** Every plugin-backed view is behind its
  `#ifdef` inside this file, so the viewer compiles and runs without it and the
  remaining kinds still display. The PDF gate is the common case:
  `ULTRACANVAS_PLUGIN_PDF` defaults ON, but a machine without MuPDF disables the
  plugin at configure time rather than failing the build, so an application that
  embeds `UltraCanvasPDFView` itself must repeat the guards and supply its own
  fallback.

Embed it as UltraFiler does, with `SetTopBarsVisible(false)` for a pane too
small for the toolbar (`Apps/UltraFiler/UltraFilerWindow.cpp:829`).
`UltraCanvasMediaViewer::IsSupportedMedia(path)` answers, before you load
anything, whether this build can show a given file at all.

Go direct to a single-format view only when the application *is* that format's
tool and a missing plugin should stop it running.

## Media kinds and display views

| `MediaKind` | Formats | Display view |
|---|---|---|
| `Image` | JPEG, PNG, GIF (animated), WebP, TIFF, HEIC/HEIF, AVIF, JXL, BMP, TGA, PSD, EXR, SVG/SVGZ, … | `UltraCanvasMediaSurface` (image pipeline; SVG via librsvg) |
| `Document` | PDF | `UltraCanvasPDFView` (MuPDF, `ULTRACANVAS_PLUGIN_PDF`); a password-protected one is unlocked first (*Password-protected files*). Classified before `Vector`: a libvips with a PDF loader would otherwise take a PDF for a drawing and show its first page flat. Without the plugin a PDF is an image the pipeline rasterizes |
| `Sheet` | ODS, XLSX, XLS (Excel 97-2003 and 5.0/95 — see [`UltraCanvasSpreadsheetXls`](UltraCanvasSpreadsheetXls.md)), CSV, TSV | `UltraCanvasSpreadsheet` |
| `Model` | STL always; OBJ, PLY, 3DS, COLLADA, FBX, X3D/VRML, Alembic, MilkShape 3D, DirectX `.x`, `.blend` and STEP once the application has called `RegisterModelFormatsPlugin()` | `UltraCanvasSTLElement` — an OpenGL viewer where GL is enabled, and otherwise a **software-rendered still** of the mesh (the same shaded three-quarter view the Filer thumbnails with, from `UltraCanvasModelRaster.h`) rather than a text placeholder |
| `Vector` | SVG/SVGZ and EPS/PS arrive as `Image` (the pipeline rasterizes them). Everything else is a drawing: DXF, the DWG family (`.dwg`, `.dwt`, `.dws`, `.sv$`, and a `.bak` whose header says it is one), EMF, WMF, XAR and `.ai` (from its Illustrator private data) once the application has called `RegisterVectorFormatsPlugin()` | `UltraCanvasVectorElement` — the `VectorDocument` itself, sharp at any zoom, read through the [vector preview seam](UltraCanvasVectorConverters.md#previews-what-the-media-viewer-and-the-filer-show). A drawing this build has no reader for falls back to the **preview bitmap the file carries inside itself** (Xara, CorelDRAW, an EPS written with one) on the image surface, and says so when there is not even that |
| `Document` (slides) | presentations: pptx, pptm, ppsx, ppsm, potx, potm, odp, otp, fodp | **Their slides**, as pages in the `UltraCanvasPDFView` ([UltraCanvasPresentationPages](UltraCanvasPresentationPages.md): each slide drawn by `RenderPptxSlide`, the thumbnail strip, zoom, the page keys, search); the info bar names the slide and its speaker notes. **O** shows the outline in the text view instead (`SetPresentationOutline`); **F5** / **Shift+F5** start the slide show (*Presentations* below). Builds without the PDF view show the outline |
| `Document` (pages) | word-processing documents: odt, docx, doc (`IsWordProcessingFile`) | **Their pages**, as print and PDF export lay them out - read by `UCWordDocumentIO` (`Plugins/Documents/Word/UltraCanvasWordDocumentIO.h`), laid out by `UltraCanvasRichTextEdit` (page size and margins, fonts, pictures, tables, header and footer, on white paper in either theme), exported as a PDF in memory and shown in the `UltraCanvasPDFView` with its zoom, thumbnail strip, page keys and search over the real text. Opens fitted to the page width, for a narrow pane such as UltraFiler's preview. A password-protected `.docx` or `.odt` waits for Unlock (*Password-protected files*); the info bar says *DOCUMENT*. Builds without the PDF view do not list them |
| `Text` | txt, md, json, xml, source code, tex, … and presentations as their outline | Read-only `UltraCanvasTextArea` (syntax highlighting, markdown; a `.txt` / `.text` is shown as the language `DetectLanguageFromContent` reads in it, plain when it names none; a `.tex` is imported by the [LaTeX document reader](UltraCanvasLaTeXDocumentReader.md) and shown as the rendered document, formulas typeset; a deck (`IsPresentationFile`, classified before text so a flat `.fodp` is not shown as XML) as the outline of its slides - each slide's number and title, its bullets, tables, pictures' descriptions and notes - read by `UltraCanvasFileLoader::LoadTextDocument` ([PowerPoint](UltraCanvasPresentationPptx.md), [PowerPoint 97-2003](UltraCanvasPresentationPpt.md), [OpenDocument](UltraCanvasPresentationOdp.md)) and rendered as Markdown; the info bar says *PRESENTATION*) |
| `Text` (pages) | html, htm, xhtml, xht, shtml, and an `.xml` that holds XHTML | **Rendered**, as a browser shows the page, in an `UltraCanvasWebView` in the text view's place (*HTML pages* below) - not its source, which is the Texter's to show |
| `Text` (messages) | eml, emlx, msg | **The message**, as a mail program shows it, in the same page view: header, body rendered, its pictures, attachments listed (*E-mail messages* below) |
| `Text` (saved pages) | mht, mhtml | **The page it saved**, its style sheets and pictures read from the archive's own parts (*Saved web pages* below) |
| `Book` | EPUB, FB2, MOBI, PRC, AZW, AZW3 | `UltraCanvasEBookViewer` (chapter toolbar, TOC, reflowing content) |
| `Font` | TTF, TTC, OTF, OTC, WOFF, WOFF2, PFA/PFB (Type 1), BDF, PCF, FON/FNT | `UltraCanvasFontViewer` (scrolling glyph grid, range picker) |
| `UCDoc` | UCD v2 containers (`*.ucd`) | Image surface (a layered image at full size, else the embedded preview thumbnail) or the note view (header summary) |
| `Video` | MP4/M4V, MKV, WebM, MOV, AVI, WMV/ASF, FLV, MPG, OGV, 3GP, M2TS | `UltraCanvasVideoPlayerElement` (`ULTRACANVAS_ENABLE_VIDEO`) |
| `Audio` | MP3, WAV, FLAC, OGG, Opus, M4A/M4B, AAC, WMA, AIFF, MKA; AC3, EAC3, DTS, AMR/AWB, SPX, WV, APE, MPC, TTA, RA, AU/SND, MOD, XM, S3M, IT where the system decodes them (Linux) | `UltraCanvasAudioPlayerElement` (`ULTRACANVAS_ENABLE_AUDIO`) |

Those two rows are not a list in this file: `IsAudioFile` and `IsVideoFile` ask
the codec registry
([UltraCanvasMediaCodecRegistry.md](UltraCanvasMediaCodecRegistry.md)) what this
build was compiled with, so a format an application registers is classified too,
and a format the build cannot decode still gets a player-shaped error naming
what is missing rather than a broken image. `UltraCanvasSupportedFormats` — also
built from the registry — is the authoritative answer to what actually decodes.
Three extensions are settled by content instead of by name. `.ts` is
TypeScript far more often than an MPEG transport stream, so its registration
carries a probe for the 188-byte packet sync bytes; `.dts` is a device tree's
source as well as DTS audio, and `.mod` Go's `go.mod` as well as tracker music.

The audio / video player elements carry their own transport controls —
play / pause, a scrubbing seek bar, the time readout and a volume slider —
so the viewer gets full player control for free.


## HTML pages

A viewer shows what a file *is*, and an HTML page is the page it describes:
`.html`, `.htm`, `.xhtml`, `.xht` and `.shtml` files, and an `.xml` whose
content is XHTML, are rendered through
[`UltraCanvasWebView`](UltraCanvasHTMLReader.md) (the framework's HTML and
CSS reader), not shown as markup. That is the difference from the Texter,
which opens the same file to edit its source. `IsHtmlFile(path)` answers
which files these are; for an `.xml` it reads the start of the file: past
the XML declaration, processing instructions and comments, an HTML DOCTYPE
or an `<html>` root element (with or without a namespace prefix) makes it a
page. Any other XML - data, configuration, a feed - stays in the text view
with its highlighting, since it has no page to show.

The page view (`MV_Web`) stands in the text view's place: `MediaKind` stays
`Text`, so a host's classification (`ClassifyFile`) is unchanged; the info
bar says `HTML` and Details *Page information*. It is a preview of local
files:

- the page's style sheets and pictures are read from the disk next to it
  (relative links resolve against the file);
- a link to another local file opens in the view, and a web (`http`,
  `https`) or `mailto:` link opens in the system's browser or mail client
  (`OpenURL`) - the viewer fetches nothing from the network;
- forms are drawn but send nothing, and `<video>` / `<audio>` show their
  fallback content; no script runs (the web view never runs JavaScript);
- Up / Down / Page Up / Page Down / Space scroll it (Shift+Space back), and
  Left / Right keep browsing the folder, as with a text file. Space starts no
  slideshow here, so its button and its menu entry name no key; a slideshow
  that is playing is still paused by it.

Moving to another file lets the page go (`UltraCanvasWebView::Clear`).

## E-mail messages

An `.eml` (an RFC 5322 message, as mail programs save one) - or Apple Mail's
`.emlx`, the same message after a line giving its length and before Mail's
property list - is shown as the message, not its raw headers and MIME
parts: `IsMailMessageFile(path)`, read through UltraNet's MIME reader
(`UltraNet/UltraNetMime.h`) into one page in the page view (`MV_Web`). So is
an Outlook `.msg`, read by [UltraCanvasOutlookMessage](UltraCanvasOutlookMessage.md)
(its HTML body even when Outlook kept it only inside the compressed RTF); a
`.msg` that is not a compound file - another program's message catalogue -
is shown as text. The page:

- a header block - the subject, From, To, Cc and Date, encoded words
  (`=?UTF-8?Q?...?=`) decoded - and the attachments listed by name and size;
- the body: the HTML one rendered, with its own style sheet, else the text
  one (`UltraNet_MimeGetDisplayBody` picks it);
- the pictures the message carries: a `cid:` reference shows the part with
  that Content-ID, and a picture sent along inline but not referenced
  follows the body;
- **no remote picture is fetched.** The preview reads local files only, so
  opening a message never tells its sender that, when or where it was read
  (a tracking pixel is exactly that). A link opens in the system's browser.

The info bar calls it `EMAIL` and Details *Message information*. A message
may be up to 64 MB (attachments are listed, not put in the page). A build
without UltraNet (`ULTRACANVAS_HAS_NET` off) has no MIME reader: there an
`.eml` is shown as its text (a `.msg` needs no UltraNet).

### Opening and saving attachments

Each attachment the page lists has two links:

- **its name** opens it. It is written to a folder of its own, under its
  own name, in the per-user cache (`opened-attachments` under
  `DiskCache::Root()`: `~/.cache/UltraCanvas` on Linux,
  `~/Library/Caches/UltraCanvas` on macOS, `%LOCALAPPDATA%\UltraCanvas` on
  Windows) - not the temporary folder other users share - and shown in an
  [`UltraCanvasMediaViewerWindow`](UltraCanvasMediaViewerWindow.md) when the
  viewer shows that kind of file (a picture, a PDF, another message), else in
  the application the system opens it with
  (`FileAssociations::OpenWithDefaultApplication`), else the viewer offers to
  save it. **A program, script, installer, shortcut or disk image** (`.exe`,
  `.bat`, `.js`, `.ps1`, `.lnk`, `.msi`, `.iso`, `.sh`, `.desktop`,
  `.appimage`, ...) **is never opened from the preview** - the system would
  run it; the viewer says so and offers to save it.
- **Save** asks where, through the framework's Save dialog
  (`UltraCanvasFileLoader::SaveFileDialog`; the Downloads folder first, the
  attachment's own type, then All files), and writes its bytes as they are.

An opened attachment's folder is swept a day after it was made
(`DiskCache::SweepFolders`, once a process: when the first viewer is made
and when the first attachment is opened); by then the program that opened
it has read it. A folder whose file is still held open - Windows will not
delete it - goes on a later sweep.

An attached message (Outlook's *attach item*) and an empty part are listed
without links. The links are `ucattachment:open/N` and `ucattachment:save/N`,
which the page view hands to the viewer (`onExternalLink`).

## Saved web pages

An `.mht` / `.mhtml` (MHTML, RFC 2557: what Chromium, Edge and Internet
Explorer write for *Save page as - single file*) is a MIME message holding
a page and everything it shows, each part under the address it was saved
from (`Content-Location`) or a Content-ID. `IsWebArchiveFile(path)`; it is
shown as the page it saved, not as the archive:

- the page is the archive's first HTML part, and its links and pictures read
  against the address it was saved from (a `<base>` the page carries itself
  wins), so a relative `css/site.css` finds the part saved as
  `https://example.org/css/site.css`;
- its style sheets and pictures are answered from those parts, by address,
  and `cid:` references with the part of that Content-ID - **the network is
  never asked**: what the archive does not hold is not shown;
- a link to a place in the page (`#part2`, which a browser saves as the full
  address) scrolls there; any other web link opens in the system's browser.

The info bar calls it `WEB ARCHIVE`, Details a *Saved web page*. An archive
with no HTML part is shown as a message. Like a message it may be up to
64 MB, and without UltraNet it is shown as its text.

## Tools per kind of file

The toolbar's view and edit groups offer only the tools that mean something for the file
on show; the rest are hidden, not greyed, so a video or a spreadsheet is not
handed colour sliders it cannot apply. Each load decides it, and a host with
its own controls can ask the same question:

```cpp
MediaViewerTools tools = viewer->GetAvailableTools();
if (tools.colour) { /* the adjustments panel and Curves apply */ }
```

| Shown | Zoom | Rotate / mirror | Adjustments + Curves | Save as |
|---|:-:|:-:|:-:|:-:|
| Bitmap image (JPEG, PNG, WebP, HEIC, …) | yes | yes | yes | yes |
| Drawing on the image surface (SVG, an EPS the pipeline rasterizes, a vector file's embedded preview) | yes | yes | — | yes (as a drawing; turned or mirrored, as a bitmap) |
| Drawing in the vector view (DXF, DWG, EMF, an SVG where the pipeline has no SVG loader, …) | yes | — | — | yes (as a drawing) |
| `*.ucd` layered image or preview thumbnail | yes | — | — | yes (a layered image as `.ucd`, `.ucraster` or any bitmap type) |
| PDF | yes | — | — | yes (as itself, or its text) |
| Word-processing document, presentation, e-book | yes | — | — | yes (as another document type) |
| Audio the player opens | — | — | — | yes (any audio type this build encodes) |
| Video the player opens | — | — | — | yes, where a converter is registered (any type `ConvertVideoFile` writes - VideoFX's) |
| Text, web page, e-mail, spreadsheet, font, 3D model | — | — | — | yes (as itself or a [similar type](#saving-any-other-file)) |
| A file that did not open, one waiting for *Unlock*, nothing loaded | — | — | — | — |

*Unlock* (`tools.unlock`) is there only while the shown file is
password-protected and not unlocked yet - see *Password-protected files*.
*Repair* (`tools.repair`) is there only while the shown video is damaged in a
way a repair can put right - see *A damaged video*.
*Save as* (`tools.save`) and *Print* (`tools.print`) are greyed rather than
hidden: they stay next to *Open*. *Save as* is enabled for every file that
opened, *Print* for a bitmap image, a drawing, a PDF, a word-processing
document and a presentation - see [Printing](#printing).
Separators follow the groups, so none is left standing alone. Text,
spreadsheet, font, 3D, video and audio views carry their own controls (the
players' transport bar, the model's orbit and dolly), so the toolbar is down to
the browse group for them; *Details* stays in the info bar for every kind. The
framework core has no video encoder, so a video's *Save as* is enabled only
where the application registered a converter - VideoFX's, on FFmpeg
(`VideoFX_RegisterWithFileLoader`, as UltraViewer does).

A drawing's pixels are only a rendering of it at the size it is shown, so it
takes no gamma, colour or curve: the adjustments carry from one bitmap to the
next, but a drawing or a document preview browsed to in between is shown
unaltered. The adjustments panel folds away for such a file and comes back with
the next bitmap while its toggle is still on.

The zoom toolbar also drives the PDF view, the vector drawing view and, for
e-books, the reading text scale (books reflow, so zoom is a text scale and "Fit"
means a comfortable line measure across the pane). The zoom box reads the zoom
on show: *Fit*, the step it is at (`200%`), or the percentage between steps
(`137%`).

A drawing in the vector view or in a plugin's own element (CorelDRAW through
libcdr) has no bitmap on the image surface; the info bar labels it
`DRAWING (<EXT>)` with its file size and, in the vector view, its document size
and zoom, and the Details panel calls it a *Vector drawing*.

## Printing

*Print* (the `print` icon next to *Open*, or **Ctrl+P** - **Cmd+P** on a
Mac) shows the OS print dialog and prints to the printer it names:

| Shown | Prints |
|---|---|
| Bitmap image | the picture as it is shown - its adjustments, curves, turn and mirror applied, as *Save as* writes it |
| Drawing (an SVG on the image surface, a drawing in the vector view) | the drawing, as vectors - turned or mirrored, the picture as shown |
| PDF | the file as it is |
| PDF opened with its password | its pages as the viewer draws them, unlocked (see below) |
| Word-processing document (odt, docx, doc) | the pages the document view shows |
| Presentation (pptx, odp, ppt and kin) | one slide per page, as `PresentationPrintPages` lays it out - hidden slides left out |
| Video, audio, 3D model, e-book, spreadsheet, text, font, `*.ucd`, a file still locked, nothing loaded | nothing: *Print* is greyed |

A picture or a drawing goes on the page that fits it: the paper chosen in the
dialog, turned so its long side lies along the picture's - a landscape photo
prints across the sheet, never at half size - with the picture as large as
the margins allow (the page setup's, else 10 mm), centred. Which way round the
page is follows the picture, so the dialog's orientation does not apply to
it.

A PDF opened with its password cannot be handed to a printer as it is: its
bytes stay encrypted, and the printer has no password. So, once it is
unlocked, its pages are drawn at 300 dpi into a new PDF that carries no
password (`MakeDrawnPagesPdf`), and that PDF goes to the printer, with the
same pages to draw. Sending the drawn pages alone would not do: the CUPS /
native path takes only documents, and it refuses a job that holds nothing
but pages to draw. The printed text is a picture of the text, so it is
as sharp as 300 dpi allows; it is not selectable in the printer's copy.

Every job carries a PDF - the file, the document's pages, or one made of the
picture - and the same document as pages to draw, for the printers that
cannot read a PDF (the Windows GDI renderer, GutenPrint, an IPP printer
without PDF). The pieces are the framework's, for any host to use:
`MakePicturePrintPdf`, `CreatePicturePrintPages`, `CreatePdfPrintPages` and
`MakeDrawnPagesPdf` (`UltraCanvasMediaPrint.h`), sent with `PrintDocumentWithSettings` /
`PrintDocumentWithDialog`
(`IODeviceManager/UltraCanvasIODevicePrintDialog.h`).

A host prints the same way from a menu of its own:

<!-- doc-check: std::shared_ptr<UltraCanvasMediaViewer> viewer; -->
```cpp
if (viewer->GetAvailableTools().print) viewer->Print();
```

A host that has a file and no viewer prints it the same way, by its type -
UltraFiler's *Print* does (`ClassifyPrintableFile`, `PrintFileWithDialog`).
A password-protected PDF takes its password there too, and prints as its
unlocked pages, drawn as above. Without the password, or with the wrong one,
`PrintFileWithDialog` refuses it before the print dialog shows and
`PrintNeedsPassword(result)` is true. `PrintFileAskingForPassword` asks for
it (the Unlock dialog, again while it is not right) and then prints; its
answer comes later, from the dialog:

<!-- doc-check: std::string path; UltraCanvasWindowBase* window = nullptr; -->
```cpp
if (ClassifyPrintableFile(path) != PrintableFileKind::NotPrintable) {
    PrintFileAskingForPassword(path, window, [](const IODeviceResult& result) {
        if (!result.success && result.code != IODeviceResultCode::Cancelled) {
            // result.message says why
        }
    });
}
```

The password is used for that one print and dropped; it is not kept with
the viewer's Unlock passwords. A deck or a document that is
password-protected is still refused from a file.

Sent, the info bar says so; a failure says why in a message and on the info
bar; a cancelled dialog says nothing. Ctrl+P is the viewer's only while it
shows its toolbar: a host that hides it (`SetTopBarsVisible(false)`, a preview
pane) keeps the key for its own Print.

## Zooming the shown page

Images and PDF pages zoom the same way: the **mouse wheel** zooms about the
pointer — what is under the cursor stays under it — and the keyboard steps with
`+` / `-`, fits with `0` and shows actual size with `1` (the PDF view adds `W`
for fit-width). The info bar reports the resulting zoom for both.
**Ctrl+wheel** (Cmd+wheel) zooms as well, whatever the plain wheel is set to
do — it is the gesture a browser and a PDF reader zoom with. While the plain
wheel zooms, **Shift+wheel** scrolls the PDF page and turns pages at its
edges.

```cpp
viewer->SetDocumentWheelZoom(false);   // plain wheel scrolls the PDF instead
```

A **touchpad's** two-finger scroll arrives as a dense stream of wheel events,
each as large as a notch, so it used to zoom several times further than a
wheel. On Windows, macOS, Wayland and the web each event says how far the
fingers moved (`UCEvent::wheelNotches`) and zooms by that share of a notch - a
third of it where the platform counts a touch surface's travel in its own
scrolling notches (Wayland); the picture surface and the PDF view take the
travel through `OnWheelTravel`. Where the platform does not measure it (X11),
wheel events closer together than a notch's interval (60 ms) count for their
share of it, a third of a notch at the least
([`UltraCanvasWheelZoomStep`](UltraCanvasSmoothScroll.md#a-touchpad-is-not-a-wheel)) -
for pictures and PDF pages alike.

The zoom is shown at the right end of the info bar, in a label of its own
beside Details (`MV_InfoZoom`): it does not shrink, so a narrow pane cuts the
info text short, not the zoom.

The + / - / 0 keys reach the viewer only while it — or nothing — has the
keyboard focus. A host that hides the toolbar and keeps the focus itself (a
preview pane beside a file list, as in UltraFiler) gives the zoom its own keys
and calls the viewer:

```cpp
if (viewer->GetAvailableTools().zoom) {   // the shown file zooms
    viewer->ZoomIn();      // one step in  - the toolbar's button, the + key
    viewer->ZoomOut();     // one step out
    viewer->ZoomToFit();   // back to the fit - the 0 key
}
```

They act on whichever view is showing: the image surface, the PDF view (a
PDF, a word-processing document, a deck's slides), the drawing view, or an
e-book's text scale.

## Backdrop under transparent images

By default every file gets a backdrop chosen for it
(`TransparentImageBackground::Auto`): the viewer samples what is shown — a
transparent picture's pixels, or the drawing in the vector view rasterized at
64 px — and picks white, mid grey (153) or dark grey (51), whichever gives the
most of the artwork a contrast of 4.5:1 or better
(`UltraCanvasMediaViewer::ContrastingBackdropFor`). Black line art lands on
white, a white logo on dark grey, artwork in both on mid grey; a tie goes to the
brighter one. An opaque picture covers its backdrop, so it is not sampled.

A file that really has transparency — an alpha channel that is used, or a
vector document (SVG), which paints over whatever is behind it — and every
drawing in the vector view (DXF, DWG, CorelDRAW, …) gets a strip of colours
directly under the picture: an
[`UltraCanvasColorSwatchBar`](UltraCanvasColorSwatchBar.md) with the auto
swatch first, the checkered swatch next, then greys, then colours. Clicking a
colour makes it the backdrop for this and the following files; the auto swatch
goes back to a colour picked per file, and the checkerboard to the transparency
pattern. The vector view paints its backdrop over the whole pane and cannot
draw the pattern, so the strip offers no checkerboard there, and a drawing
shown while it is chosen gets the Auto colour. Files without
transparency never show the strip, so it costs no space where it would mean
nothing — that check is `UCImage::HasTransparency` (the Cairo image,
`libspecific/Cairo/ImageCairo.h`), which ignores the fully opaque alpha
channel a PNG export routinely carries.

```cpp
viewer->SetTransparencyPaletteVisible(false);   // host provides its own chooser
// Remember what the user picked:
viewer->onTransparentBackgroundChanged =
        [&](TransparentImageBackground mode, const Color& color) {
    settings.automatic = (mode == TransparentImageBackground::Auto);
    settings.checkered = (mode == TransparentImageBackground::Checkered);
    // Auto reports the colour it picked for this file - not a preference.
    if (mode == TransparentImageBackground::SolidColor) settings.color = color;
};
// Different colours, or different metrics:
viewer->GetTransparencyPalette()->SetColors({ Colors::White, Colors::Black });
```

The strip stays in step with `SetTransparentBackground()` / `SetTransparentColor()`
however they are called: the matching swatch is marked, and a colour the palette
does not hold (one picked in a settings dialog) simply marks none of them.

## PDF page inventory

The thumbnail strip beside a PDF page takes its width one of two ways: an
absolute pixel width — the same strip whatever the viewer's size, which is what
a preview pane wants — or a share of the viewer's own width, so the inventory
grows with the window (the default, a quarter of the width capped by the PDF
view's style).

```cpp
viewer->SetPDFThumbnailWidth(56);           // absolute: 56 px thumbnails
viewer->SetPDFThumbnailWidthFraction(0.2f); // relative: a fifth of the width
viewer->IsPDFThumbnailWidthAbsolute();      // which mode is in force
```

The viewer remembers the choice, so it also applies to documents opened later.
The strip only appears for documents with more than one page. UltraFiler
exposes this as *Settings > Display > PDF Inventory* (a slider from 32 to
120 px, 56 px by default) and applies it to its preview pane.

### e-books (`MediaKind::Book`)

E-books open in an embedded `UltraCanvasEBookViewer`. Engines come from the
eBook engine registry; the viewer registers the built-ins
(`RegisterBuiltinEBookEngines()`, idempotent) itself, so it works standalone.
Keyboard: Left / Right keep browsing the folder playlist; PageUp / PageDown
switch chapters (Home / End jump to the first / last chapter) because those
keys are forwarded to the active display view.

### Fonts (`MediaKind::Font`)

Font files open in an embedded [`UltraCanvasFontViewer`](UltraCanvasFontViewer.md)
— every glyph in the file, scrolling, with a picker for the ranges it covers.
Nothing is installed or registered to show one: the grid rasterizes straight
from the file, so a folder of downloaded candidates browses exactly like a
folder of installed ones. The info bar labels the file `FONT` and names its
family and glyph count, which is the number you compare two downloads by.

Classification happens **before** the text check, because a Type 1 `.pfa` is
ASCII that the syntax tokenizer would otherwise recognise and open as source.

### UltraCanvas Documents (`MediaKind::UCDoc`)

`*.ucd` containers (see `Docs/UltraCanvas/UCD-FileFormat-v2.md`) are
recognised by the 12-byte signature of the fixed header, read through the
container engine (`UltraCanvasUCDContainer.h`). The viewer shows what the
format deliberately makes available without parsing the body:

- a **layered image** (`UCBitmap`) whole: its layers read through
  `UCRasterDocument::LoadUCD` and composited, at full size - the picture,
  not the 256 px thumbnail - and zoomable like a photo (it is still not an
  image to turn or save from here); a password-protected one once it is
  unlocked (*Password-protected files*);
- otherwise the **embedded preview thumbnail** (raw HEIC/PNG stored
  directly after the fixed header) on the image surface, when present —
  respecting the `PRIVATE` flag, which suppresses the preview. A
  password-protected layered image shows this until it is unlocked;
- otherwise a **header summary** in the viewer's **note view**: dark like
  the rest of the viewer and laid out as the Details panel lays out its
  facts (a heading, then a table of the container's fields) - not on the
  white page a text file is shown on.

The info bar labels the file `UC DOCUMENT`, and the Details panel lists the
container fields: type descriptor (`UCDoc`, `UCForm`, `UCVector`,
`UCBitmap` …), version, body encoding, compression, encryption (always
XChaCha20-Poly1305; the key from a password or from SuperVault) and
thumbnail info. A `*.ucd` file without a valid v2 signature (e.g. a v1
document) gets a summary saying why. For a layered image it adds the size
and the layer count, and a *Shown* row says what the pane shows - the image
at full size, or the thumbnail and why not the image (password-protected,
damaged).

## Password-protected files

A file the viewer can open with its password - a layered `*.ucd` image
(UCD 2.2, see [`UltraCanvasUCDContainer.md`](UltraCanvasUCDContainer.md#password-protection)),
a PDF, or a presentation (a `.pptx` saved with *Encrypt with Password*, an
`.odp` saved *with password*), or a word-processing document (a `.docx` or
`.odt` saved with a password - [UltraCanvasOfficeEncryption](UltraCanvasOfficeEncryption.md),
[UltraCanvasOdfEncryption](UltraCanvasOdfEncryption.md)) - first shows what
it can without it: the `*.ucd`'s thumbnail (its header summary when the
document is private), or a note saying the PDF, the deck or the document is
password-protected, both in the dark note view. An **Unlock** button comes up in the info bar (so a host
that hides the top bars, such as UltraFiler's preview pane, still offers it)
and as an icon in the toolbar; **Enter** does the same. Unlock
asks for the password over the viewer's window - its dialog shows the
button's lock centred above the password field - - again, saying so, when it
is not right - and then shows the file whole: the image at full size with
its layers composited, the PDF in its view with every page, the deck as its
slides (or, with the outline chosen, the outline of its slides), the document
as its pages.

## Presentations

A deck opens as its slides in the document view: each slide drawn as the
PowerPoint reader resolves it ([UltraCanvasPresentationPptx](UltraCanvasPresentationPptx.md)),
the thumbnail strip, zoom, Page Up / Page Down and search over the slides'
words. The info bar reads *name · PRESENTATION · slide 2 / 12 · size ·
place in the folder · Notes: ...* - the speaker notes of the slide shown, on
one line.

- **O** (`SetPresentationOutline(true)`) shows the deck as the outline of its
  slides in the text view - titles, bullets, tables, notes - and O again
  brings the slides back. The choice stays for the decks that follow.
- **F5** starts the slide show from the first slide, **Shift+F5** from the
  slide shown (`StartPresenting(fromCurrentSlide)`): the window goes full
  screen, the bars and the thumbnail strip are put away and each slide fills
  the screen. **→ ↓ Space Return Page Down N** go forward, **← ↑ Page Up
  Backspace P** back, **Home** / **End** to the first and last; every other
  key is swallowed. **Escape** (`StopPresenting`) ends it and restores the
  bars, the strip and the window. Moving to another file ends it too.

Nothing asks on its own: browsing a folder of protected files never pops up
a prompt. The info bar says *password-protected*, and the Details panel adds
an *Encryption* row and a *Shown* row that says what Unlock would show.

**Passwords are kept for the folder being browsed.** A password Unlock was
given opens, without asking again, the file it unlocked when it is browsed
back to, and is tried - with the others kept, the one that opened that file
first - on every other protected file shown in the same folder, which then
shows whole straight away. A file none of them opens is not tried again
until another password is given. They are held in `UltraCryptSecureBuffer`s
(zeroed when freed), at most `kMaxRememberedPasswords` (8), and only for that
folder: opening another folder, or a selection in another folder, forgets
them; `CloseFile` keeps them, so a preview pane that closes and reopens the
same folder does not ask again. `ForgetPasswords()` forgets them at once, and
`SetRememberPasswords(false)` keeps none - every protected file asks each
time it is shown.

**They do not outlive the user stepping away.** When the desktop session
locks ([UltraCanvasSessionLock](UltraCanvasSessionLock.md): the screen locked
by hand or by the screensaver), or the viewer's window has had no key or
mouse input for `GetForgetPasswordsAfterIdle()` - ten minutes unless set -
the viewer calls `ForgetPasswords()` itself. That forgets the passwords *and*
shows a file showing unlocked locked again: the PDF closes behind its note,
the image goes back to its thumbnail (or to nothing, when it is private). The
viewer watches for this only while it holds something - a kept password or
an unlocked file. Input means a key, a click, a wheel turn or the mouse moving
anywhere in the viewer's window, and a password given - typed into Unlock or
passed to `UnlockWithPassword` - but not a kept password opening a file as it
is shown, so an unattended slideshow through protected files still forgets.
`SetForgetPasswordsAfterIdle(std::chrono::seconds(0))` turns the idle half
off; the session lock still forgets. `ForgetPasswordsIfIdle()` is what the
idle timer runs.

**An unlocked file says so.** A protected file opened with its password -
typed, or kept - looks like any other once it is open, so the info bar puts
*unlocked* beside its kind (`name · PDF · unlocked · page 1 / 3 · …`,
`name · UC DOCUMENT · unlocked · …`) and the Details name its encryption.
`IsUnlocked()` reports the same.

```cpp
viewer->SetRememberPasswords(false);   // a kiosk: ask every time
viewer->ForgetPasswords();             // or: forget now - and lock the shown file again
viewer->SetForgetPasswordsAfterIdle(std::chrono::minutes(2));   // a shared desk: sooner
if (viewer->IsUnlocked()) { /* the shown file is protected, and open */ }
```

**A host's settings.** `SetSettingsAction(action)` puts a gear at the right
end of the info bar, beside Details, that runs `action`: UltraViewer opens
its settings there - *Forget passwords after*, which it passes on to
`SetForgetPasswordsAfterIdle`. The gear is hidden while no action is set, and
an empty one hides it again; the optional second argument is its tooltip.

```cpp
viewer->SetSettingsAction([this]() { ShowSettings(); });   // the gear appears
viewer->SetSettingsAction(nullptr);                        // ... and goes again
```

```cpp
if (viewer->IsLocked()) {
    viewer->Unlock();                      // asks, in a dialog
}
// ... or, with a password the host already has:
const std::string password = "tulip";
std::string why;
const MediaUnlockResult result = viewer->UnlockWithPassword(password, why);
if (result == MediaUnlockResult::WrongPassword) { /* still locked; `why` says so */ }
else if (result == MediaUnlockResult::Failed)   { /* right, but it would not open */ }
// Unlocked: shown whole. NotLocked: there was nothing to unlock.
```

What a protected PDF needs from the engine is a reason: `IPDFDocument` and
`UltraCanvasPDFView` report it with `GetLastOpenError()` - `NeedsPassword`
for a document opened without one, `WrongPassword` for one opened with the
wrong one, `Failed` for anything else - so the viewer offers Unlock rather
than calling the file damaged. A host that hides both bars still has Enter,
or calls `Unlock()` itself. Formats the framework can tell are encrypted but
not decrypt - an encrypted Excel workbook - say so in their view instead
(*"The workbook is password-protected"*), with no Unlock.

## Details panel

The **Details** button at the right end of the info bar (the `file-info`
icon) opens a scrollable panel over the
active view, for every media kind:
file name, path and size, the kind-specific facts (dimensions, channels,
colour space, dpi and loader for an image; title / author for an e-book; page
count for a PDF; container fields for a `*.ucd`) and, for images, the
file's own **metadata** read with `PixelFX::Header::ReadMetadata` — one
section per block (EXIF, IPTC, XMP, Colour / ICC, Other such as PNG text
chunks). A file that carries none gets no Metadata section at all.

The panel lists only what is true of the **file**, not of the copy libvips
decoded to show it:

| File | What the panel says | What it leaves out |
|---|---|---|
| SVG / SVGZ (*Drawing information*) | *Type* vector drawing; *Drawing size* as the root element gives it, units kept (`120 x 80 mm`, `321 x 208 px`; *not set - it scales to fit* when only a view box or a percentage is given); *View box*; *Shown at* (the rendering's pixels); *Created with* (Inkscape, Illustrator ...); a Metadata section from `<title>`, `<desc>` and the RDF in `<metadata>` (creator, licence, keywords ...) when there is any | channels, bits, colour space, alpha, the 72 dpi and the loader - all the rendering's, none the drawing's |
| GIF | *Colour type* indexed (bits per pixel); *Transparency*: whether a frame marks a colour transparent | *Channels* and *Alpha*: libvips always decodes a GIF to four bands |
| palette PNG | *Colour type* indexed | *Channels* / *Bits/channel* of the decoded copy |
| any image | *Bits/channel* as the file stores it (a 1-bit or 16-bit PNG says so); *Alpha* as libvips reads the bands (a CMYK image's fourth band is no alpha); *Resolution* only when the file sets one, a whole number shown whole (`72 dpi`, not `71.98`) | the 72 dpi libvips reports for a file without one; *Bits per sample*, *Palette* and an animation's *Pages* in Metadata (the rows above say them) |
| video whose header was not read | the file's name, size and type | empty *Video* / *Audio* sections that could only say *not known* |
| sound without tags | its length, sample rate, channels, bit depth / rate, encoder | an empty *Tags* section |

The SVG side is `ReadSvgFileInfo` / `DescribeSvgSize` /
`DescribeSvgViewBox` (`UltraCanvasSvgFileInfo.h`), usable on its own:

```cpp
#include "UltraCanvasSvgFileInfo.h"
using namespace UltraCanvas;

SvgFileInfo info = ReadSvgFileInfo("/home/me/card.svg");   // .svgz too
if (info.valid) {
    std::string size = DescribeSvgSize(info);       // "120 x 80 mm"
    std::string box = DescribeSvgViewBox(info);     // "120 x 80"
    for (const auto& [key, value] : info.metadata) { /* "Creator", "A. Designer" */ }
}
```

The panel is an `UltraCanvasGroupBox` in the `Header` frame style, dark
themed: its caption names what is shown (*Image information*, *Document
information*, *Drawing information* for an SVG, *eBook information* ...) and the **x** at the right end of the
caption closes it. Inside is an `UltraCanvasTextArea` in `MarkdownHybrid`
mode at 11 px, so each section is a heading over a two-column *Property /
Value* table. The text is dark like the frame in either theme, and so is the
note view: neither follows the application's theme, which under a light one
used to turn them into a white page inside the dark frame. For a GIF the table has a *Palette* row (the size of the
colour table, global or the first frame's) and under the text the colour
table itself is drawn as a block of swatches (`UltraCanvasColorSwatchBar`,
wrapped, at most half the panel's height); the caption over it names the
entry under the pointer, as its index and `#RRGGBB`.
The mouse wheel, Up / Down and PageUp / PageDown scroll the text; Escape, the
close button or the Details button again closes it. Left / Right keep
browsing, and the panel follows to the next file. The panel's text is built
only while it is open (on opening, then for each file loaded): browsing with
it closed reads no metadata.

A **video** is read through `ReadVideoFileInfo` (`UltraCanvasVideoFileInfo.h`,
see `UltraCanvasVideo.md`): its headers once per file, so MP4 / MOV,
Matroska / WebM and AVI say the same on every platform. The info bar carries
the picture size (with the display size after it when the pixels are not
square), frame rate, video codec, the sound (codec, sample rate, channels -
or *no audio*), the length, the file size and a rotation:
`clip.mp4 · VIDEO · 1920 x 1080 · 29.97 fps · H.264 · AAC LC 48 kHz Stereo ·
1:23 · 17.5 MB · 2 / 2`. The Details panel (*Video information*) adds the
container and brand, exact duration, overall bit rate, title, encoder and
creation time, then a *Video* section (codec, profile and level, dimensions,
display size, aspect ratio, frame rate, frames, bit rate, bit depth,
rotation), an *Audio* section (codec, sample rate, channels, bit depth, bit
rate, language) and, for a file with more than one video or sound track or
with subtitles, a *Tracks* section. For a container the reader does not know
(WMV, MPEG-TS) the size, frame rate and length come from the playback
backend's `VideoStreamInfo` once it has opened the file.

A **damaged** MP4 / MOV (`VideoFileInfo::damage`) says so on the info bar -
`clip.mp4 · VIDEO · DAMAGED: cut short · 91.3 MB` - and the Details panel
opens with a *File structure* section: the damage, where the movie header is
(or that it is missing), how many bytes are missing, whether *Repair* can
help, each top-level box with its offset and size, and what happened in plain
words (`DescribeVideoFileDamage`). A file with no movie header lists no
*Video* and *Audio* sections, which would only say "no picture track" and "no
sound track" of a file whose tracks are simply not known.

A **sound** is read through `ReadAudioFileInfo` (`UltraCanvasAudioFileInfo.h`,
see `UltraCanvasAudio.md`): its headers and tags once per file, the same on
every platform. The info bar names who and what, then the sound and its
length: `song.mp3 · AUDIO · The Artist - Song Title · MP3 192 kb/s 44.1 kHz
Stereo · 3:45 · 7.5 MB · 2 / 5` (a lossless file gives its bit depth instead
of a bit rate: `FLAC 24-bit 96 kHz Stereo`). The Details panel (*Audio
information*) lists the container when it says more than the extension
(*MPEG-4* for an `.m4a`, *ASF* for a `.wma`), the codec, the exact length,
sample rate, channels (with the MP3 channel mode: *Joint stereo*), bit depth,
bit rate (*variable* for a VBR MP3) and encoder, then a *Tags* section only
when the file has tags: title, artist, album, album artist, track (`3 of
12`), disc, date, genre, composer and the rest in that order, any other tag
under its own name, the cover (`JPEG, 600 x 600 px, 45.2 KB`) and the tag
format (`ID3v2.4 + ID3v1`, `Vorbis comments`, `iTunes` ...). For a format
the reader does not know, the length comes from the player once it has the
file.

A picture whose header reads but whose pixels do not decode (a HEIC on a
build without an HEVC decoder, a truncated file) says so instead of leaving
the area empty: the display shows *Cannot decode this picture*, the info bar
reads `dice.heic · 800 x 600 · 25.4 KB · cannot decode - heif: Unsupported
feature: Unsupported codec`, and the Details panel adds a *Decoding* row with
the same reason. The surface learns it only when it draws (that is when the
pixels are decoded) and tells the viewer through
`UltraCanvasMediaSurface::onDecodeFailed`, once per shown image, after the
frame.

```cpp
viewer->SetDetailsVisible(true);
viewer->ToggleDetails();
bool open = viewer->IsDetailsVisible();
```

## Content, navigation, slideshow

```cpp
#include "UltraCanvasMediaViewer.h"
using namespace UltraCanvas;

auto viewer = CreateMediaViewer("Viewer", 0, 0, 1200, 800);
window->AddChild(viewer);

// Content — three ways in (plus drag & drop and the Open toolbar button):
viewer->OpenFolder("/home/me/Pictures");            // browse a folder
viewer->OpenFile("/home/me/Pictures/photo.jpg");    // file first, folder around it
viewer->SetFiles({ "a.png", "b.mp4", "c.pdf" });    // exactly these files

// A window shown first and the file opened after (the window appears at once):
viewer->OpenFileWhenShown("/home/me/Pictures/photo.jpg");   // also OpenFolderWhenShown, SetFilesWhenShown
viewer->onCurrentFileChanged = [](const std::string& path) { /* a window title */ };

// Navigation
viewer->Next();
viewer->Previous();
viewer->GoTo(3, true);           // animated jump

// Slideshow
viewer->SetSlideshowIntervalSeconds(5.0);
viewer->SetTransition(MediaTransition::CrossFade);
viewer->PlaySlideshow();

// Auto-replay: play the whole list, then start it again at the front
viewer->SetAutoReplay(true);
viewer->onAutoReplayChanged = [](bool on) { /* keep it in the settings */ };
```

### Swiping with a finger

A finger drawn to the left turns to the next file, to the right to the
previous one. A picture follows the finger with its neighbour beside it; let
go about a third of the way or further, or with a flick, it slides on, else it springs
back. There is nothing to switch on: `CanSwipe()` says whether a swipe turns
now.

- The list needs more than one file, and a picture has to be fitted: one that
  is zoomed in is moved by the finger instead.
- A video or a sound turns too, when the finger lets go; it does not follow it.
- The first and the last file follow a little and spring back. (Next, Previous
  and the arrow keys go round.)
- The neighbours are decoded on a thread of their own once a finger has
  touched the window - from the start on a phone - and
  `IsNeighbourReady(step)` tells whether one is. A swipe faster than that
  slides in an empty space, and the picture appears when it is there.
- A finger's tap turns nothing (in the [layout for a phone](#layout-for-a-phone)
  it hides the bars). A mouse's click on a picture still turns to the next
  file, and a mouse's drag never swipes.

An element of your own can do the same: `ScrollByTouch` is handed the finger's
movement, and `EndScrollByTouch(vx, vy)` (`UltraCanvasUIElement`) its speed
when it lets go; answered with true, the element settles by itself and is not
flung on.

### Layout for a phone

The toolbar and the path bar are made for a mouse and a wide window.
`SetPhoneLayout(true)` puts others in their place, every button 44 points high:

- **above the picture** a Back button, what is shown in two lines, and *More
  options* (three dots), which opens the viewer's menu: Previous, Next, the
  slideshow, and the zoom where the file has one - *Fit to screen* only while a
  picture is enlarged or reduced (`IsZoomedToFit()`);
- **under it** the information line, Details, and Unlock or Repair where the
  file needs it.

A finger's tap on the picture hides both bars, and another brings them back. A
swipe and a double tap leave them as they are, and over a file that is no
picture - a tap on a video pauses it - they are never left hidden. A slideshow
started from the menu runs without them; the tap that pauses it brings them
back.

```cpp
#include "UltraCanvasMediaViewer.h"
using namespace UltraCanvas;

auto viewer = CreateMediaViewer("Viewer", 0, 0, 360, 780);
viewer->SetPhoneLayout(true);
// Leaving is the host's to do; without an action there is no Back button.
viewer->SetBackAction([] { /* show the list again */ });
// What stands between the two buttons, for each entry of the list. Without
// it: the file's name over its number ("2 / 40").
viewer->SetCaptionProvider([](size_t index) {
    return UltraCanvasMediaViewer::Caption{ "Yesterday", "16:42, photo " + std::to_string(index + 1) };
});
```

The action runs inside the button's click, so a host that destroys the viewer
there posts that (`UltraCanvasApplication::PostToUIThread`).
[UltraCanvasMediaViewerWindow](UltraCanvasMediaViewerWindow.md) does all of it
with `phoneLayout` in its options. The palette for the backdrop of transparent
pictures, the colour adjustments and the zoom figure are left out.
`SetTopBarsVisible` and `SetInfoBarVisible` show and hide these bars as they
do the others, and `SetPhoneLayout(false)` brings the others back.

### Files fetched when they are reached

A photo library hands out its files one by one, and a cloud folder's are not
there until they are asked for. `SetFilesOnRequest` takes the number of files
and a function that fetches one:

```cpp
#include "UltraCanvasMediaViewer.h"
using namespace UltraCanvas;

auto viewer = CreateMediaViewer("Viewer", 0, 0, 1200, 800);

// 20000 photos, the 500th first; nothing is fetched but that one and,
// where a finger is in use, the two beside it.
viewer->SetFilesOnRequest(20000, 499,
    [](size_t index, std::function<void(const std::string& path)> onReady) {
        // Now or later, on the UI thread; "" when it cannot be read.
        onReady("/photos/" + std::to_string(index) + ".jpg");
    });
```

The order is yours and no entry is left out. While the current file is on its
way the ring turns and `IsLoading()` is true; one that cannot be had is said
on the display, and the next one is a swipe away. An answer that comes after
another list was set is dropped. `SetFilesOnRequestWhenShown` is the form for a
window shown first.

### Files iCloud has not put on the device (iOS)

On iOS a folder in iCloud Drive keeps a file it has not downloaded as a hidden
stand-in, `.Name.jpg.icloud`. A folder the viewer opens lists such a file
under its own name, in its place among the others, so the arrow keys, a swipe
and the slideshow reach it as they reach any file. The one reached is
downloaded first (`FolderAccess::Download`, see
[UltraCanvasFolderAccess](UltraCanvasFolderAccess.md)) under the loading ring,
with `name · loading` in the info bar and `IsLoading()` true, and opened when it
is here - if it is still the one on show. Browsing on meanwhile leaves it to
come, for the next time it is reached. One that cannot come says why on the
display. Nothing is fetched ahead: the neighbours a swipe slides in are
decoded only once they are on the device, and the slideshow waits for a file
on its way rather than passing it unseen. `GetLoadingPath()` names the file
while it downloads.

`onFileDownloaded` hears each file that came, whether or not it is still on
show - for a host that lists the folder too, which can list it again as the
file it now is:

```cpp
#include "UltraCanvasMediaViewer.h"
using namespace UltraCanvas;

auto viewer = CreateMediaViewer("Viewer", 0, 0, 1200, 800);
viewer->onFileDownloaded = [](const std::string& path) {
    // `path` is on the device now: refresh what lists its folder.
};
```

Elsewhere no file needs downloading, the stand-ins are not listed and the
callback never fires.

### Auto-replay

`SetAutoReplay(true)` (the repeat toggle on the toolbar) plays the whole list
and starts it again at the front:

| The entry on show… | Auto-replay off (default) | Auto-replay on |
|---|---|---|
| a video or sound ends, no slideshow | stays on show | the next entry |
| a video or sound ends in a slideshow | the next entry; on the last, the slideshow stops | the next entry |
| the slideshow interval passes | the next entry; on the last, the slideshow stops | the next entry, unless a video or sound is still playing - it moves on when that ends |
| it is the last entry | - | the first entry is next (a list of one replays its file) |

Images move on only while the slideshow plays, so a list of pictures and
sounds that should go round unattended wants both the slideshow and
Auto-replay on. Next / Previous and the arrow keys go round the list either
way. Without Auto-replay, starting the slideshow (Space, the toggle) on the
last entry begins it at the first. `onAutoReplayChanged` hears every change, from the toggle or the API -
UltraViewer keeps the choice in its settings (`playback.autoreplay`).
`AdvanceAfterEntryFinished(mediaEnded)` is what the players and the
slideshow timer call when an entry has finished; a host with a player of its
own can call it too. It returns true when it moved on.

*No media* (on the display and in the info bar) means the viewer was asked
for nothing. A host that shows its window and then opens a file calls
`OpenFileWhenShown` (or `OpenFolderWhenShown` / `SetFilesWhenShown`): the
viewer shows a turning ring (`UltraCanvasBusyIndicator`, `MV_Loading`) in the
middle of the display and `name · loading` in the info bar, reports the name
through `onCurrentFileChanged`, and opens the file once a frame of that has
been drawn - or after 400 ms if the viewer is not drawn at all. `IsLoading()`
and `GetLoadingPath()` say whether one is on its way; any other open or
`CloseFile()` replaces it, and a list with nothing to show ends it. Without
an application (a test) the file opens at once. `onCurrentFileChanged` also
fires for every file browsed to, and with `""` when nothing is shown;
`UltraCanvasMediaViewerWindow` and UltraViewer title their windows with it.
The surface's own empty text is `UltraCanvasMediaSurface::SetEmptyText`.

`IsSupportedMedia(path)` answers whether the viewer can display a path
(static — the UltraFiler preview uses it to decide whether to open the
pane). `ClassifyFile(path)` (static) says which view a path opens in -
`MediaKind::Image`, `Vector`, `Model`, `Video`, ... - from its name alone;
an unknown extension answers `Image`, so check `IsSupportedMedia` first.
UltraFiler uses it to preview pictures, vector drawings and 3D models from
FTP and cloud drives without downloading videos or documents. Keyboard: Left / Right (or a left / right click on a picture;
where the viewer shows its own toolbar the right click opens its menu instead)
(a finger's tap does not) browse, Space toggles the slideshow (on an HTML page it scrolls; not with Ctrl, Alt or
Super held: Super+Space is the next keyboard layout), F11 full screen,
Ctrl+S *Save as* and Ctrl+P *Print* (where the viewer shows its own toolbar); the widget claims the window keyboard
focus when attached (`SetGrabFocusOnAttach(false)` opts out) and filters the
window's key events so browsing works while a display view holds the focus.

Text the viewer shows - a text, source or Markdown file, a note, the Details
panel - is selected with the mouse and copied. Those areas are display-only
and never take the focus, so a press in one gives the focus to the widget
itself: from then on Ctrl+C (or Ctrl+Insert, Cmd+C on macOS) copies the
selection - the Details panel's first, then the text view's - and Ctrl+A
selects all of the area last pressed in. Embedded in a host such as
UltraFiler, this is what keeps Ctrl+C from reaching the file display (which
would copy the files) after text was selected in the preview. A right-click
on the text opens Copy / Select All (`UltraCanvasTextArea`'s read-only menu).

### Full screen and the context menu

`SetFullScreen(true)` - the toolbar's `fullscreen` button, **F11**, or
*Display > Full screen* in the right-click menu - shows the file on show alone
on the whole screen: the window goes full screen and the breadcrumb, the
toolbar, the adjustments panel and the info bar are put aside. It works for
every kind of file, not only pictures. **Escape** (or F11 again, or the menu)
ends it and puts the bars and the window back as they were; a window that was
full screen already stays so. With the Details panel open, the first Escape
closes the panel. The slide show of a deck (F5) can start from full screen,
and its Escape comes back to it.

```cpp
viewer->SetFullScreen(true);              // also ToggleFullScreen()
bool full = viewer->IsFullScreen();
viewer->onFullScreenChanged = [](bool on) { /* a host's own chrome */ };
```

A **right-click** on the display opens the viewer's menu
(`ShowContextMenu(windowPoint)`):

| Item | Does |
|---|---|
| Previous (Left), Next (Right) | browse; greyed with one file |
| Start the slideshow / Pause the slideshow (Space) | `ToggleSlideshow` |
| Save as… (Ctrl+S) | `ShowSaveDialog`; greyed where there is nothing to save |
| Display > Full screen (F11) | ticked while full screen; `SetFullScreen` |
| Display > Zoom In (+), Zoom Out (-), Fit | where the file on show zooms |

A right-click on the **path bar** opens a menu with *Open folder* and *Copy
path*: the node under the pointer opens in the system's file manager
(Explorer, Finder, the desktop's own or UltraFiler on Linux), or its path goes
to the clipboard; beside the nodes it is the folder on show, and the file
being viewed is selected in it (`FileAssociations::ShowInFileManager`). A folder that
cannot be opened says why. In the browser, on Android and on iOS, which have
no file manager to ask, the menu is *Copy path* alone.

The document view (PDF, slides, word-processing documents), the spreadsheet
and the text views keep the right-click menus of their own, and a host that
hides the viewer's toolbar (`SetTopBarsVisible(false)`, the UltraFiler
preview) gets no menu and no F11: its window is the host's. An Escape the
viewer takes - out of full screen, the slide show or the Details - is taken
with its release too, so [UltraCanvasMediaViewerWindow](UltraCanvasMediaViewerWindow.md),
which closes on Escape, stays open.

## Video preview behaviour

What happens when a video becomes the shown item (`SetVideoPreviewMode`):

```cpp
viewer->SetVideoPreviewMode(VideoPreviewMode::Autoplay);     // sound on (default)
viewer->SetVideoPreviewMode(VideoPreviewMode::PreviewClip);  // few seconds muted, then pause
viewer->SetVideoPreviewMode(VideoPreviewMode::Still);        // paused first frame
viewer->SetVideoPreviewClipSeconds(5.0f);                    // PreviewClip length
viewer->StopPlayback();   // for hosts that hide/detach the viewer
bool busy = viewer->IsPlayingMedia();   // a video or sound playing right now
double length = viewer->GetSoundDuration();   // the sound on show, in seconds; 0: none, or not opened
```

`IsPlayingMedia()` is true while the shown file is a video or a sound that is
playing (the muted `PreviewClip` too), and false once it is paused, stopped or
has ended. A host that reopens a file which changed on disk asks it first:
reopening restarts playback from the beginning. UltraFiler's preview pane
reopens a changed video only once its file has stopped changing and it is not
playing.

`PreviewClip` is silent end to end: the mute is decided before the source is
opened (so the engine builds a muted session rather than muting one already
wired for sound), and the clip stays muted while it sits paused at the end of
the preview. The sound returns when the viewer resumes playback itself — press
play on the transport bar and the clip continues audibly.

## A file saved over

Images are read with `UCImage::GetFresh()`, which checks the shared image
cache against the file: a picture saved over since it was last shown opens as
it is now, not as the cache remembered it. The viewer does not watch the file
it shows; a host that wants it followed reopens it when the file changes, as
UltraFiler's preview pane does after a rescan finds the selected file changed.

## As a runtime module

The viewer is in the element registry as `"media-viewer"` (category Widget,
`MakeMediaViewerDescriptor`). It is a selectable widget: compiled into the
core by default, or built as the `ultracanvas-widget-media-viewer` runtime
module when `ULTRACANVAS_WIDGETS` leaves `MediaViewer` out - with a shared
core (`ULTRACANVAS_BUILD_SHARED`) only, since the viewer reaches some 45 core
objects that a static host would otherwise have to keep for it. The applications
that use its classes - UltraViewer, UltraFiler, UltraMail, EmailCleaner,
ChatCube, UltraClipboard, UltraSnip and DemoApp - need it compiled in. See
*Widgets as runtime modules* in
[`UltraCanvasElementPlugins.md`](UltraCanvasElementPlugins.md).

## Embedding as a preview pane

```cpp
auto preview = CreateMediaViewer("Preview", 0, 0, 0, 0);
preview->SetTopBarsVisible(false);      // host provides the navigation
preview->SetGrabFocusOnAttach(false);   // don't steal the host's keyboard
preview->SetTransparentBackground(TransparentImageBackground::Checkered);
preview->SetPDFThumbnailWidth(56);      // a fixed-width PDF page inventory
preview->SetFitEnlarges(false);         // a small picture at its own size, not blown up
preview->SetInfoBarVisible(false);      // nothing but the picture (UltraClipboard's classic preview)
```

`SetFitEnlarges(false)` makes fit-to-window shrink only: a picture smaller
than the pane is shown at its own size, centred, instead of being enlarged to
fill it - what a hover preview wants, so an icon stays an icon rather than a
blur the size of the pane. The wheel still zooms in from there, and the info
bar reports the resulting zoom as always. The default (`true`) fills the pane.

### Opening the selected file

A pane that follows a selection opens each file with `OpenFileWhenShown` (or
`SetFilesWhenShown` for one file alone) rather than `OpenFile`: the pane shows
the loading ring and the file's name at once and reads the file after that
frame, so a large file never leaves the previous one standing in for it, and
selections made while one loads replace it instead of queuing behind it. To
ask whether the pane already holds a file, compare with the loading path while
one is on its way - otherwise a refresh during the load starts it over:

<!-- doc-check: std::shared_ptr<UltraCanvasMediaViewer> preview; std::string path; -->
```cpp
const std::string shown = preview->IsLoading() ? preview->GetLoadingPath()
                                               : preview->GetCurrentPath();
if (shown != path) preview->OpenFileWhenShown(path);
```

UltraFiler's preview pane works this way (`PreviewPanePath`). A file iCloud
has not put on the device is downloaded by the viewer before it is shown, and
the loading path names it meanwhile (see *Files iCloud has not put on the
device*).

### Taking the 3D view out of it

A model in the viewer is orbited with the mouse, and a host that embeds it as
a view *picker* needs to read that view back — or set it:

```cpp
ModelViewPose pose;
if (viewer->GetModelViewPose(pose)) { /* what the user framed */ }
viewer->SetModelViewPose(ModelViewPose::Default());          // "Reset view"
if (const Mesh3D* mesh = viewer->GetModelMesh()) { /* already loaded */ }
```

All three answer only while a model is shown (false / null otherwise). Handing
the mesh out is what lets a caller render the framed view without parsing the
file a second time — see
[`UltraCanvasModelRaster`](UltraCanvasModelRaster.md) for the rendering and
[`UltraCanvasModelViewDialog`](UltraCanvasModelViewDialog.md) for the dialog
built on exactly these three calls.

### Letting go of the previewed file

Most kinds are read into memory and hold no handle on the file: images are
rasterized into a pixmap, text, spreadsheets, 3D models and e-books are parsed
from a buffer, and PDFs up to
[`SetMaxInMemoryBytes()`](UltraCanvasPDFExamples.md#document) (256 MiB by
default) are loaded whole. Those files stay movable, renamable and deletable
while they are shown.

Two cases genuinely keep the file open: **video and audio**, which the playback
backends stream, and a **PDF past the memory limit**, which the engine streams
page by page. `StopPlayback()` stops the sound but does not release anything.

```cpp
preview->CloseFile();   // show nothing, and release the file
```

`CloseFile()` stops playback, releases every backend's document and clears the
playlist, so the file is free the moment the call returns. A host that lets the
user act on the previewed file should call it first — the UltraFiler does that
when its preview pane folds away, which is why its folder display drops a file
out of the selection before moving it.

## Image adjustments and saving

The adjustments panel (the `settings-sliders` toolbar toggle) drives `MediaAdjustments`
(gamma, brightness, per-channel multipliers, sharpen, auto-optimise) through
PixelFX/libvips; *Save as* bakes the current adjustments + geometry
(rotation, mirror) into a new file in any save-capable format.

*Save as* offers FileLoader's types - every bitmap type this build writes
(`UltraCanvasFileLoader::AddImageSaveTypes`: PNG first, then JPEG, WebP,
AVIF, HEIC, TIFF, GIF, QOI, ICO, … as available) - and tells the Save dialog
how big the picture is, so the **Settings** of a bitmap type offer
[another size](UltraCanvasFileDialog.md#the-pictures-size) for that save, and
writes with the type's save settings (JPEG quality, PNG compression ...) once
the user has stored any. An SVG has no pixel size of its own: it is offered as
[a drawing](UltraCanvasFileDialog.md#a-drawing), at its size on the page, and
written by drawing it again at the size chosen - sharp at any size, where the
picture shown would blur when stretched. The surface does it:

<!-- doc-check: std::shared_ptr<UltraCanvasMediaViewer> viewer; void ShowSettings(); -->
```cpp
UltraCanvasMediaSurface* surface = viewer->GetSurface();
const FileSavePicture picture = surface->GetSavePicture();   // turned as shown
FileSaveImageSize size;
size.width = picture.width * 2;
size.height = picture.height * 2;
std::string error;
surface->SaveProcessed("twice.png", size, error);   // a drawing drawn again at that size
```

### Saving a drawing, a recording or a video

A drawing is saved as a drawing. *Save as* on an SVG, a DXF, an EMF or any
file the vector view shows offers every vector type this build writes (SVG,
PDF, EPS, DXF, … - `UltraCanvasFileLoader::AddVectorDocumentSaveTypes`)
and then every bitmap type, drawn again at the size the Settings give
(`SaveVectorDocument`). The drawing is the vector view's, or - an SVG the
image pipeline rasterized onto the image surface - the file read with
`LoadVectorDocument`. A drawing turned or mirrored here
(`UltraCanvasMediaSurface::HasGeometryEdits`) is saved as the picture, since
only the picture carries the turn. The same type as the file on show is the
file copied as it is, never written again by a writer that might not carry
everything over. Before 2026-11 an SVG was offered only as a PNG, and not at
all where the vector view showed it (a build whose libvips has no SVG loader,
Windows among them).

A recording the audio player opened is offered every audio type this build
encodes (`AddSaveTypes(opts, MediaFormatCategory::Audio)`: WAV always; MP3,
FLAC, Ogg Vorbis and Opus with their encoders) and written with
`UltraCanvasFileLoader::ConvertAudioFile` - the same type copied as it is,
another decoded and encoded.

A video the player opened is offered every type FileLoader's
`ConvertVideoFile` writes (`UltraCanvasFileLoader::AddVideoSaveTypes`), its
own type first, and converted with it - the same type copied as it is, another
decoded and encoded again, picture and sound, at the film's size and frame
rate. The framework core has no video encoder: a type is written by the
converter its registration carries (`MediaCodecRegistration::convertVideo`),
and an application that has VideoFX registers VideoFX's at start-up - every
container its FFmpeg writes (MP4, MOV, Matroska, WebM, AVI as the encoders
allow). Without one a video's *Save as* is greyed, rather than one that fails.
(`AddSaveTypes(opts, MediaFormatCategory::Video)` is not the list here: it
holds every container the build writes, a camera recording's too - on Linux
the GStreamer muxers - which a file need not be convertible to.)

<!-- doc-check: int main(); -->
```cpp
#include "VideoFXUltraCanvasFormats.h"   // link VideoFXUltraCanvasFormats

int main() {
    UltraCanvasApplication app;
    app.Initialize("MyViewer");
    VideoFX::VideoFX_RegisterWithFileLoader();   // a video's Save as: every type VideoFX writes
    // ... a window with an UltraCanvasMediaViewer ...
    return app.Run(), 0;
}
```

Converting a film takes as long as encoding it does, so the viewer runs
`ConvertVideoFile` on a thread of its own behind a progress window - the ring
shows how far it has got, and *Cancel* stops it. The file is written beside
the chosen one and put in its place only when complete, so a stopped or failed
save leaves no half file and keeps the one it was to replace; the info bar
then says *Not saved: <name>*, and a failure says why in a message.

### Saving any other file

Everything else on show is saved as itself or as a **similar type** - the
file converter in the Save dialog. The types come from
`UltraCanvasFileLoader::AddConversionSaveTypes` for the file, its own first,
and `UltraCanvasFileLoader::ConvertFile` writes the one chosen
([what becomes what](../Modules/FileLoader/README.md#a-file-of-any-kind-saved-as-a-similar-type)):

| Shown | Save as offers |
|---|---|
| Word-processing document (odt, docx, doc, tex, …), web page, text, source code, e-book | its own type, `.odt`, `.docx`, `.pdf`, `.html`, `.md`, `.txt` |
| Presentation | its own type, `.pptx`, `.odp`, `.pdf`; its outline as `.html`, `.md`, `.txt` |
| PDF | `.pdf`, and the text in it as `.txt` |
| Spreadsheet | its own type, `.ods`, `.xlsx`; the sheet on show as `.csv`, `.tsv`, `.pdf` |
| 3D model | its own type, and every model type the build writes (`.stl`, `.obj`, `.ply`, `.3ds`, `.step`, …) |
| Layered image (`.ucd`) | `.ucd`, `.ucraster`, and every bitmap type, flattened |
| E-mail, saved web page (`.mht`), font, any other `.ucd` | its own type: a copy |

- The same type as the file on show is the file copied byte for byte. A
  spreadsheet changed in the viewer is the exception: it is saved as it is on
  show, its changes included.
- A password-protected file that was unlocked keeps its password in a type
  that can carry one (`UltraCanvasFileLoader::CanSaveWithPassword`: `.docx`,
  `.xlsx`, `.pptx`, `.ucd`). Any other type would lie open to anyone, so the
  viewer asks before it writes one.
- The info bar says *Saved: <name>*; a file that could not be written says
  why in a message.

*Save as* is on the toolbar beside *Open*, in the right-click menu and in the
phone layout's menu, and on **Ctrl+S** (**Cmd+S** on a Mac) while the viewer
shows its own toolbar. A host with its own menu calls it:

<!-- doc-check: std::shared_ptr<UltraCanvasMediaViewer> viewer; -->
```cpp
if (viewer->GetAvailableTools().save) viewer->ShowSaveDialog();
```

### The adjustment controls

Each slider is **continuous over its whole range** and carries its live value in
its caption (`Gamma  1.37`), so an edit can be read off and repeated. The
panel ends in two icon buttons: *Auto-optimise* (the `wand`), a toggle whose
pressed look says whether it is on, and *Reset* (the `reload` arrow). *Reset*
puts the controls and the values back in one pass — curves included.

### A damaged video

A video whose movie header (an MP4's `moov` box) is out of reach behind a box
of the wrong size, or one that is there in a file cut short or with a broken
sample table, gets a *Repair* button in the info bar and the toolbar
(`tools.repair`, `CanRepairShownVideo`). `RepairVideo()` asks where to write
the repaired copy - `<name> (repaired).<type>` beside the original, which is
kept - and writes it with `UltraCanvasFileLoader::RepairVideoFile` on the
Save as job's thread, behind the same progress window with *Cancel*. The
first repair corrects the box size in place and works in every build; the
second copies every readable packet into a new file with the rewrapper
VideoFX registers (`VideoFX_RegisterWithFileLoader()`, FFmpeg linked in - no
`ffmpeg` program needed). Done, a message names the copy; failed, it says
why. A file with no movie header at all - a download that stopped before it,
a recording never finished - gets no button: no repair can rebuild an index
that is not there, and the Details say what to do instead.

### Curves (highlights, midtones, shadows)

The sliders move the whole tone range at once. To reach one part of it — lift
the shadows without blowing the highlights, drop a colour cast out of the
whites — the *Curves* toolbar button (the `curves` icon) opens
[`UltraCanvasCurvesDialog`](UltraCanvasCurveEditor.md): a master (RGB) curve
plus one per colour channel, over the histogram of the shown image.

```cpp
viewer->GetSurface()->GetAdjustments().curves;   // the ToneCurveSet in force
```

The curves live in `MediaAdjustments::curves` (a `ToneCurveSet`) and are applied
**first** in the colour pipeline, as a per-channel lookup table
(`PixelFX::Colour::MapLut`); the sliders then act on the curve's result, the way
an image editor stacks a Curves layer under its brightness controls. They are
part of the adjustment like everything else, so *Save as* bakes them in too.

Dragging a point previews on the image itself at full size (untick *Preview* to
compare against the original); *Cancel*, or closing the window, restores the
curves the viewer had. The button is there only for bitmap images (see
[Tools per kind of file](#tools-per-kind-of-file)); browsing on to a file the
curves do not apply to leaves an open dialog without a histogram rather than
with the previous picture's. The histogram is the picture's own, in sRGB at
8 bits a channel (the levels the curves map), counted by
`UltraCanvasHistogramModel` as UltraPaint counts its Curves histogram;
transparent pixels are left out.
