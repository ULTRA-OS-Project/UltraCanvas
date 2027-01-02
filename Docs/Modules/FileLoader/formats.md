## Supported File Formats

FileLoader delegates to one decoder/encoder per format family. Some families
are always built into the core library; others (image codecs, PDF, the vector
and 3D plugins, the audio/video backends) are optional and depend on how the
framework was compiled and which plugins the application registers.

> **The tables below list the formats the framework *implements*. What a given
> build can actually load and save depends on the installed libraries
> (libvips image codecs, MuPDF, the platform audio/video backend) and on the
> plugins registered at runtime.** For the definitive, runtime-accurate answer
> on the current system, query the supported-format API:
>
> ```cpp
> // Everything the running build can load/save, per category, with the
> // providing library or plugin named for each entry:
> for (const auto& f : UltraCanvasSupportedFormats::GetAll()) { ... }
>
> // Or one category, ready for a file dialog filter:
> auto exts = UltraCanvasFileLoader::GetSupportedLoadExtensions(
>                 MediaFormatCategory::Bitmap);
> ```

> A place that shows one picture - a desktop's background, a card - takes every
> bitmap, layered image, vector and 3D format below that this build loads, and a
> PDF's first page: `UltraCanvasFileLoader::LoadPicture` converts the file to
> pixels of exactly the size the place needs, and `AddPictureLoadTypes` lists the
> types in its Open dialog. For a picture that leaves the program as a file - in a
> mail, on a website - `LoadPictureAs` converts it to a type the receiver shows.
> See *Any File as a Picture for a Place* in
> [README.md](README.md#any-file-as-a-picture-for-a-place).

Legend: ✅ supported · — not supported · † depends on the installed libvips
build · ‡ requires the matching plugin to be compiled and registered ·
§ depends on the platform backend and installed codecs · ¶ also
password-protected: an Office file (*Encrypt with Password*, agile encryption,
Office 2010 and later) read given the password, and written with one; an
OpenDocument file (*Save with password*, LibreOffice / OpenOffice.org 3.2 and
later, AES-256 and PBKDF2) read given the password, not written with one - see
`UltraCanvasFileLoader::RequestDocumentPassword` and
`RequestNewDocumentPassword`, [UltraCanvasOfficeEncryption](../../UltraCanvas/UltraCanvasOfficeEncryption.md)
and [UltraCanvasOdfEncryption](../../UltraCanvas/UltraCanvasOdfEncryption.md).

### Bitmaps — libvips †

| Format | Extension(s) | Load | Save |
|--------|--------------|:----:|:----:|
| PNG | `.png` | ✅ | ✅ |
| JPEG | `.jpg`, `.jpeg`, `.jfif` | ✅ | ✅ |
| WebP | `.webp` | ✅ | ✅ |
| AVIF | `.avif` | ✅ | ✅ † |
| HEIC / HEIF | `.heic`, `.heif` | ✅ † | ✅ † |
| GIF | `.gif` | ✅ | ✅ |
| BMP | `.bmp` | ✅ | ✅ |
| TIFF | `.tif`, `.tiff` | ✅ | ✅ |
| TGA | `.tga` | ✅ | — |
| Radiance HDR | `.hdr` | ✅ | ✅ |
| OpenEXR | `.exr` | ✅ † | — |
| JPEG XL | `.jxl` | ✅ † | ✅ † |
| JPEG 2000 | `.jp2`, `.j2k` | ✅ † | ✅ † |
| Netpbm | `.ppm`, `.pgm`, `.pbm`, `.pnm` | ✅ | ✅ |
| QOI | `.qoi` | ✅ | — |
| Photoshop | `.psd` | ✅ † | — |
| Windows icon | `.ico` | ✅ † | — |
| FITS | `.fits` | ✅ † | ✅ † |

HEIC/AVIF encoding needs a libvips built with libheif and the matching
encoder (x265 for HEIC, aom/rav1e for AVIF); several distro builds ship the
decoder only. Formats marked † that lack a dedicated libvips loader may still
load through the ImageMagick delegate when libvips was built with it.

### Vector graphics

| Format | Extension(s) | Load | Save | Provider |
|--------|--------------|:----:|:----:|----------|
| SVG | `.svg`, `.svgz` | ✅ | — | librsvg (via libvips) |
| CorelDRAW | `.cdr`, `.cmx` | ✅ ‡ | ✅ ‡ | CDR plugin (libcdr) to view; `.cdr` also as an editable `VectorDocument` through `LoadVectorDocument` (libcdr → SVG → SVG importer). On Linux, macOS and Windows (MSYS2) |
| Xara | `.xar`, `.web` | ✅ ‡ | — | XAR plugin |
| PostScript / EPS | `.eps`, `.ps` | ✅ † | — | libvips delegate |
| AutoCAD DXF | `.dxf` | ✅ ‡ | ✅ ‡ | Vector plugin (built-in reader and writer) |
| AutoCAD DWG | `.dwg`, `.dwt`, `.dws`, `.sv$` | ✅ ‡ | ✅ ‡ § | Vector plugin (native R13–R2018 decoder) |
| OpenDocument Drawing (LibreOffice Draw) | `.odg`, `.otg`, `.fodg` | ✅ ‡ | ✅ ‡ | Vector plugin (built-in reader and writer; miniz + tinyxml2) |

There is no SVG *writer* in the image pipeline — SVG is load-only. EPS/PS load
only when libvips was built with a PostScript loader (Ghostscript delegate).
The Vector plugin writes the whole matrix it reads and more (SVG, XAR, EPS,
CDR, PDF, EMF, WMF, AI, DXF, ODG, DWG) once `RegisterVectorFormatsPlugin()` has
been called — see
[UltraCanvasVectorConverters](../../UltraCanvas/UltraCanvasVectorConverters.md).
Those converters read into an editable `VectorDocument` rather than pixels and
are reached through `UltraCanvasFileLoader::LoadVectorDocument` /
`SaveVectorDocument` (see the [README](README.md#editable-vector-documents)).

§ DWG *writing* needs GNU LibreDWG's `dxf2dwg`; reading needs nothing external.
The four DWG extensions above are one format: AutoCAD writes the same drawing
database as a drawing, a template, a standards file and an automatic save. A
`.bak` is one too — it is a verbatim copy of the drawing — but since every
other program writes `.bak` files as well, it is claimed on its header rather
than its name, so it is loadable without being an advertised extension.

### 3D models

| Format | Extension(s) | Load | Save | Provider |
|--------|--------------|:----:|:----:|----------|
| STL | `.stl` | ✅ ‡ | ✅ ‡ | STL plugin (built-in, ASCII + binary) |
| STEP (ISO 10303 AP203 / AP214 / AP242) | `.step`, `.stp`, `.p21` | ✅ ‡ | ✅ ‡ | Models plugin: exact B-rep solids and surfaces |
| IGES 5.3 | `.igs`, `.iges` | ✅ ‡ | ✅ ‡ | Models plugin: exact B-rep solids (186) and trimmed surfaces (144) |
| Wavefront OBJ | `.obj` | ✅ ‡ | ✅ ‡ | Models plugin |
| Stanford PLY | `.ply` | ✅ ‡ | ✅ ‡ | Models plugin (ASCII + binary) |
| 3D Studio | `.3ds` | ✅ ‡ | ✅ ‡ | Models plugin |
| COLLADA | `.dae` | ✅ ‡ | ✅ ‡ | Models plugin, when built with tinyxml2 |
| X3D / VRML | `.x3d`, `.x3dv`, `.wrl`, `.vrml` | ✅ ‡ | ✅ ‡ | Models plugin, when built with tinyxml2 |
| Autodesk FBX | `.fbx` | ✅ ‡ | — | Models plugin, when built with zlib (binary + ASCII) |
| Alembic | `.abc` | ✅ ‡ | — | Models plugin (Ogawa archives; the first time sample) |
| DirectX | `.x` | ✅ ‡ | — | Models plugin (text + binary) |
| MilkShape 3D | `.ms3d` | ✅ ‡ | — | Models plugin |
| Blender | `.blend` | ✅ ‡ | — | Models plugin, when built with zlib (the stored geometry, before modifiers) |

STL comes from the STL plugin and everything else from the Models plugin
(`UltraCanvas/Plugins/Models/`); `RegisterModelFormatsPlugin()` registers both.
The Models plugin reads into an editable `ModelStorage::ModelDocument`, and
STEP and IGES carry exact surfaces rather than triangles - a viewer asks for a
mesh with `ConversionOptions::TessellateOnImport`. What each reader and writer
keeps and loses is in
[UltraCanvasModelFormats](../../UltraCanvas/UltraCanvasModelFormats.md).
The Models plugin also reads the 3D entities of a `.dxf` when a caller asks
for its converter by name; it does not claim the extension, which stays with
the Vector plugin's drawing reader.

### Documents

| Format | Extension(s) | Load | Save | Provider |
|--------|--------------|:----:|:----:|----------|
| PDF | `.pdf` | ✅ ‡ | ✅ ‡ | MuPDF; also as an editable `VectorDocument` through `LoadVectorDocument` (a page on its own page format, with the Vector plugin) |
| Word (OOXML) | `.docx` | ✅ ¶ | ✅ ¶ | built-in (miniz + tinyxml2) |
| Word template (OOXML) | `.dotx` | ✅ ¶ | ✅ ¶ | built-in: a `.docx` package whose main part is a template |
| Word macro-enabled template | `.dotm` | ✅ | — | built-in: read as a template; macros neither run nor kept |
| OpenDocument Text | `.odt` | ✅ ¶ | ✅ | built-in (miniz + tinyxml2) |
| OpenDocument Text template | `.ott` | ✅ | ✅ | built-in: an `.odt` package with the `text-template` mimetype |
| PowerPoint (OOXML) | `.pptx`, `.pptm`, `.ppsx`, `.ppsm` | ✅ ¶ | ✅ ¶ | built-in (miniz + tinyxml2): slides read and drawn, or opened as an outline; written from the deck model (`SavePresentation`) or from a document laid out as a deck (`SaveTextDocument`) |
| PowerPoint template (OOXML) | `.potx`, `.potm` | ✅ ¶ | ✅ ¶ | built-in, as PowerPoint (a `.potm` is written without macros) |
| OpenDocument Presentation | `.odp`, `.fodp` | ✅ ¶ | ✅ | built-in (miniz + tinyxml2): slides read and drawn, or opened as an outline; written from the deck model or a document laid out as a deck (no password) |
| OpenDocument Presentation template | `.otp` | ✅ ¶ | ✅ | built-in, as OpenDocument Presentation |
| PowerPoint 97-2003 | `.ppt`, `.pps` | ✅ | — | built-in OLE2/CFB parser ([UltraCanvasPresentationPpt](../../UltraCanvas/UltraCanvasPresentationPpt.md)): slides read and drawn (text, bullets, shapes, pictures, tables, notes, transitions), or opened as an outline (`LoadPresentation`, `LoadTextDocument`); saved as `.pptx` or `.odp`; a password-protected one is refused |
| PowerPoint 97-2003 template | `.pot` | ✅ | — | built-in, as PowerPoint 97-2003: read as a template, opened as a new untitled deck |
| Word 97-2003 | `.doc` | ✅ | — | built-in OLE2/CFB parser (text import only) |
| Markdown | `.md`, `.markdown` | ✅ | ✅ | built-in Markdown engine |
| Plain text | `.txt` | ✅ | ✅ | built-in |
| HTML | `.html`, `.htm`, `.xhtml` | ✅ | ✅ | built-in HTMLReader / `ToHTML` |
| EPUB | `.epub` | ✅ | — | built-in eBook engine |
| FictionBook | `.fb2`, `.fb2.zip` | ✅ | — | built-in eBook engine |
| Mobipocket / Kindle | `.mobi`, `.prc`, `.azw`, `.azw3` | ✅ | — | built-in eBook engine |

E-book engines self-register via `RegisterBuiltinEBookEngines()`; only the
engines linked into the binary are reported. RTF is **not** supported.

### Spreadsheets — built-in

| Format | Extension(s) | Load | Save |
|--------|--------------|:----:|:----:|
| OpenDocument Spreadsheet | `.ods` | ✅ ¶ | ✅ |
| OpenDocument Spreadsheet template | `.ots` | ✅ ¶ | ✅ |
| Excel workbook (OOXML) | `.xlsx` | ✅ ¶ | ✅ ¶ |
| Excel template (OOXML) | `.xltx` | ✅ ¶ | ✅ ¶ |
| Excel macro-enabled template | `.xltm` | ✅ | — |
| Excel 97-2003 workbook | `.xls` | ✅ | — |
| Comma-separated values | `.csv` | ✅ | ✅ |
| Tab-separated values | `.tsv` | ✅ | ✅ |

### Audio — miniaudio + optional codec libraries

| Format | Extension(s) | Load | Save |
|--------|--------------|:----:|:----:|
| WAV | `.wav` | ✅ | ✅ |
| MP3 | `.mp3` | ✅ | ✅ * |
| FLAC | `.flac` | ✅ | ✅ * |
| Ogg Vorbis | `.ogg`, `.oga` | ✅ * | ✅ * |
| Opus | `.opus` | ✅ * | ✅ * |
| AIFF | `.aiff`, `.aif`, `.aifc` | ✅ | — |
| AAC, Apple Lossless | `.m4a`, `.m4b`, `.aac` | ✅ ** | — |
| Windows Media Audio | `.wma` | ✅ ** (Windows, Linux) | — |
| Matroska audio | `.mka` | ✅ ** (Windows, Linux, Android) | — |
| Dolby Digital, Dolby Digital Plus | `.ac3`, `.eac3`, `.ec3` | ✅ ** (Linux) | — |
| DTS | `.dts` *** | ✅ ** (Linux) | — |
| AMR, AMR wideband | `.amr`, `.awb` | ✅ ** (Linux) | — |
| Speex | `.spx` | ✅ ** (Linux) | — |
| WavPack, Monkey's Audio, Musepack, True Audio | `.wv`, `.ape`, `.mpc`, `.tta` | ✅ ** (Linux) | — |
| RealAudio | `.ra` | ✅ ** (Linux) | — |
| Sun audio | `.au`, `.snd` | ✅ ** (Linux) | — |
| Tracker music | `.mod` ***, `.xm`, `.s3m`, `.it` | ✅ ** (Linux) | — |

The bundled miniaudio backend decodes WAV/MP3/FLAC/AIFF and encodes WAV. The
cells marked * come from the optional system codec libraries detected at
configure time: libFLAC (FLAC save), LAME (MP3 save), libvorbis (OGG
load + save), opusfile + libopusenc (Opus load + save). The cells marked **
are the operating system's own decoder - Media Foundation, AudioToolbox,
MediaCodec (Android), or GStreamer with its `gst-libav` plugins, which the
UltraCanvas package for Linux brings - and are in the inventory only where that
decoder is on the computer. Those with (Linux) alone are tried on the other
systems too, but not listed there. The names marked *** belong to text files as
well (a device tree's source, Go's `go.mod`): such a file is a sound when its
content is one, and the name alone is not in the inventory.

On Linux the rarer ones need more of GStreamer's plugin sets: *good* for Speex,
WavPack and Sun audio, *bad* for tracker music, *good* and *libav* for `.eac3`,
AMR, `.ape` and `.mpc` (the last two for the tag most of them end with), and
*libav* for the others. Where one is missing, the audio player names the package
that brings it.

### Video — platform backend §

| Format | Extension(s) | Load | Save § |
|--------|--------------|:----:|:----:|
| MP4 | `.mp4`, `.m4v` | ✅ | ✅ |
| QuickTime | `.mov` | ✅ | ✅ (Linux/macOS) |
| Matroska | `.mkv` | ✅ | ✅ (Linux) |
| WebM | `.webm` | ✅ | ✅ (Linux) |
| AVI | `.avi` | ✅ | ✅ (Linux) |

Video is handled by the platform backend — GStreamer (Linux), Media Foundation
(Windows) or AVFoundation (macOS). Playback codec support depends on the
plugins/codecs installed on the system; recording is limited to the container
set the active backend can mux (Windows and macOS record MP4/H.264+AAC). When
the framework is built without a video backend, no video formats are reported.
