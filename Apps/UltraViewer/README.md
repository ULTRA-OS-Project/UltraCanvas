# UltraViewer

Universal media viewer built on the UltraCanvas framework: a single
full-window [`UltraCanvasMediaViewer`](../../Docs/UltraCanvas/UltraCanvasMediaViewer.md)
that displays every media kind the framework knows and offers full player
transport controls for video and audio.

This app versions itself: [`Docs/UltraViewer/CHANGELOG.md`](../../Docs/UltraViewer/CHANGELOG.md).

## What it displays

| Kind | Formats | Displayed through |
|---|---|---|
| Bitmaps | JPEG, PNG, GIF (animated), WebP, TIFF, HEIC/HEIF, AVIF, JXL, BMP, TGA, PSD, EXR, … | Image surface (libvips pipeline) |
| Vector graphics | SVG / SVGZ (plus XPM, XBM, …) | Image surface (librsvg rasterization) |
| Drawings | CorelDRAW (CDR, CMX), Xara (XAR), DXF, DWG, EMF, WMF, AI, … - whatever format plugins the build produced | `UltraCanvasVectorElement`, sharp at any zoom, on a backdrop picked to suit the drawing |
| Video | MP4, MKV, WebM, MOV, AVI, MPEG, OGV, … | `UltraCanvasVideoPlayerElement` with play / pause / seek / scrub / volume controls |
| Audio | MP3, WAV, FLAC, OGG, Opus, M4A, AAC, … | `UltraCanvasAudioPlayerElement` with the same transport controls |
| Documents | PDF | `UltraCanvasPDFView` (MuPDF) |
| e-books | EPUB, FB2, MOBI, PRC, AZW, AZW3 | `UltraCanvasEBookViewer` (chapters, TOC, reflowing text) |
| Spreadsheets | ODS, CSV, TSV | `UltraCanvasSpreadsheet` |
| Presentations | PPTX (and PPTM, PPSX, PPSM, POTX, POTM), ODP (and OTP, FODP) | The slides, drawn, as pages in `UltraCanvasPDFView` (thumbnails, zoom, search, the speaker notes on the info bar); **F5** a full-screen slide show; **O** the outline of the slides instead |
| 3D models | STL, and with the Models plugin OBJ, PLY, 3DS, STEP, FBX, COLLADA, Alembic, … | `UltraCanvasSTLElement` (OpenGL viewer) |
| Text / source / markdown | txt, md, json, xml, source code, … | Read-only `UltraCanvasTextArea` (syntax highlighting, markdown rendering) |
| UltraCanvas Documents | `*.ucd` (UCD v2 containers) | Embedded preview thumbnail + container details (full rendering arrives with the UCD v2 engine) |

The right view is chosen automatically from the file kind. Image tools
(zoom, rotate, mirror, gamma / brightness / colour adjustments, sharpen,
save-as) apply to images; zoom also drives the PDF and e-book views.

## Usage

```
UltraViewer                    # empty viewer - use Open or drag & drop
UltraViewer ~/Pictures         # browse a folder
UltraViewer photo.jpg          # show a file, browse the rest of its folder
UltraViewer a.png b.mp4 c.pdf  # view exactly these files
```

One UltraViewer runs per user. Starting it again while it runs hands the
files and folders to the running viewer, which shows them by the same rule
(in place of what it showed - a viewer holds nothing unsaved) and comes to
the front; a start without arguments just brings it forward
(`UltraCanvasSingleInstance`). `--help` and `--version` answer on their own.

- **Browsing:** Left / Right arrows (or a left click on the image) move
  through the playlist; the folder breadcrumb at the top jumps anywhere in
  the path.
- **Slideshow:** toolbar toggle (Space), selectable interval and transition
  (cross-fade, slide, zoom, …); videos and audio auto-advance when they end.
  While it plays the button shows a pause sign, and a click on the picture
  pauses it.
- **Full screen:** the toolbar's full-screen button, **F11**, or *Display >
  Full screen* in the right-click menu shows the file alone on the whole
  screen, without the bars; **Escape** leaves it. The right-click menu also
  browses, starts and pauses the slideshow, and zooms.
- **Video preview mode:** autoplay with sound (default), muted preview clip,
  or paused still frame — `SetVideoPreviewMode` on the widget.
- **Drag & drop:** drop a folder to browse it, a file to browse its folder,
  or several files to view just those.
- **e-books:** PageUp / PageDown switch chapters, the TOC panel toggles from
  the reading toolbar.
- **Presentations:** a deck (.pptx, .odp, the 97-2003 .ppt) shows its
  slides; **F5** starts the slide show from the first slide (**Shift+F5** from the one shown) - full screen, the
  arrows, Space and Page Up / Down to move, **Escape** to leave. **O** shows
  the outline of the slides instead.
- **Printing:** the printer button next to Open, or **Ctrl+P**, prints the
  picture as it is shown (adjustments, turn and mirror applied), a drawing,
  a PDF (one opened with its password too, from its unlocked pages), a
  Word / OpenDocument text document or a presentation (one slide per page,
  hidden slides left out). A picture fills the page, turned to suit it; the
  button is greyed for videos, sounds, 3D models and the other kinds that do
  not print yet.
- **Password-protected files:** a protected PDF, UltraCanvas image or
  presentation (.pptx, .odp) shows
  an **Unlock** button (Enter does the same); its password is kept while
  the folder is browsed, and forgotten - the file locked again - when the
  screen locks or UltraViewer has had no input for a while.
- **Settings:** the gear at the right end of the bottom bar. *Forget
  passwords after* sets that while: 1 minute to 2 hours, 10 minutes by
  default, or *Never* (the screen lock still forgets them). Kept in
  `UltraViewer/config.ini` of the UltraCanvas settings folder
  (`~/.config/UltraCanvas` on Linux, `%APPDATA%\UltraCanvas` on Windows,
  `~/Library/Application Support/UltraCanvas` on macOS).

## Building

Configured by the root CMakeLists (`BUILD_ULTRAVIEWER_APP`, default ON):

```bash
mkdir build && cd build && cmake .. && make UltraViewer
```

On Linux, `make install` also places `UltraViewer.desktop` in
`share/applications` and the app icon (`media/appicon/UltraViewer.png` /
`.svg`, the PNG rendered from the SVG) in the `hicolor` icon theme, which is
how the application menu and UltraFiler find the viewer and its icon.
