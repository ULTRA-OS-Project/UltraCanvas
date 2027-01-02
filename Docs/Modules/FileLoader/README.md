# FileLoader - Universal File Handling for Modern Applications

## Contents

- [Simplify File Management Across All Formats](#simplify-file-management-across-all-formats)
- [Purpose](#purpose)
- [Key Functionality](#key-functionality)
  - [Generic File Loading](#generic-file-loading)
  - [Typed Object Loaders](#typed-object-loaders)
  - [Pictures Read Upright](#pictures-read-upright)
  - [Any File as a Picture for a Place](#any-file-as-a-picture-for-a-place)
  - [Text From Any File](#text-from-any-file)
  - [Editable Vector Documents](#editable-vector-documents)
  - [Save Settings](#save-settings)
  - [A Drawing Saved as a Bitmap](#a-drawing-saved-as-a-bitmap)
  - [A File of Any Kind Saved as a Similar Type](#a-file-of-any-kind-saved-as-a-similar-type)
  - [A Video Saved in Another Type](#a-video-saved-in-another-type)
  - [A Damaged Video Repaired](#a-damaged-video-repaired)
  - [Transparent Decompression](#transparent-decompression)
  - [Runtime Format Inventory](#runtime-format-inventory)
  - [A Dialog's File Types](#a-dialogs-file-types)
  - [The System's Recent Files](#the-systems-recent-files)
  - [Extensible Plugin Architecture](#extensible-plugin-architecture)
- [Supported Formats](#supported-formats)
- [Why FileLoader?](#why-fileloader)
  - [For Developers](#for-developers)
  - [For Applications](#for-applications)
  - [For Users](#for-users)
- [Perfect For](#perfect-for)
- [Get Started](#get-started)
- [The Bottom Line](#the-bottom-line)

## Simplify File Management Across All Formats

**FileLoader** is a cross-platform file handling facade that reduces the
complexity of working with diverse file formats. Whether you're building
desktop applications, content management systems, or media processing tools,
FileLoader provides a single, consistent API for opening and saving files, and
a runtime inventory of exactly which formats the current build supports.

---

## Purpose

Stop wrestling with dozens of different libraries and APIs for each file format. FileLoader gives you:

- **One API for Everything** - Open images, audio, video, documents, spreadsheets and 3D models through a single, consistent interface
- **Runtime Format Inventory** - Ask the framework which formats it can actually load and save on this build, and which library/plugin provides each
- **Transparent Decompression** - gzip/zlib/Zstandard/LZ4 streams are decoded automatically, by content, regardless of extension
- **Cross-Platform Compatibility** - Same code works on Windows, Linux, and macOS

---

## Key Functionality

### Generic File Loading

Read a local path or a remote URL into memory with one call. The result is a
byte buffer plus metadata (source URI, HTTP status/content-type for URLs, and
the compression method the payload was transparently decompressed from):

```cpp
FileBytesResult pdf   = UltraCanvasFileLoader::LoadFile("document.pdf");
FileBytesResult photo = UltraCanvasFileLoader::LoadFile("photo.heic");
FileBytesResult remote = UltraCanvasFileLoader::LoadFile("https://example.com/data.json");
if (photo.success) {
    // photo.bytes holds the decoded file contents
}
```

Its counterpart writes bytes to a local file as they are, for content no
format writer stands for - a database blob, a download kept as it came. The
file is written beside its name and moved there when complete, so a write
that fails never leaves half a file in place of the one that was there:

```cpp
std::string error;
if (!UltraCanvasFileLoader::SaveFile("photo copy.heic", photo.bytes, error)) {
    // error says why: the folder cannot be written, the disk is full
}
```

### Typed Object Loaders

Beyond raw bytes, FileLoader can open a file straight into the matching
UltraCanvas object through a file dialog. Every FileLoader dialog (open,
open multiple, save, select folder) follows
`UltraCanvasDialogManager::SetUseNativeDialogs`: the platform's picker when
it is on, the framework's `UltraCanvasFileDialog` when it is off (the
default). A native picker blocks and runs the callback before the call
returns; the framework's runs it when the dialog closes. The framework's
dialog is built from elements: a path field with an *up* button, a folder
tree (Home, Desktop, Documents, Downloads and the mounted drives) beside the
listing of the current folder (an `UltraCanvasFilerWidget`, the UltraFiler
display), and the file-name field and file-type dropdown
below them.

<!-- doc-check: FileDialogOptions opts; void ShowPicture(std::shared_ptr<UCImage> image); void Play(std::shared_ptr<UCAudio> audio); void ShowDocument(std::shared_ptr<UCRichDocument> document); void ShowError(const std::string& message); -->
```cpp
// Decode an image into a UCImage
UltraCanvasFileLoader::OpenImage(opts, [](const FileLoadResult& r, std::shared_ptr<UCImage> img) {
    if (r.IsSuccess()) ShowPicture(img);
    else if (!r.loadError.empty()) ShowError(r.loadError);   // empty: cancelled
});

// Decode audio into a UCAudio PCM buffer (WAV/MP3/FLAC always; OGG/Opus with codec libs)
UltraCanvasFileLoader::OpenAudio(opts, [](const FileLoadResult& r, std::shared_ptr<UCAudio> audio) {
    if (r.IsSuccess()) Play(audio);
});

// Save a recording in another audio type (WAV always; MP3 / FLAC / Ogg Vorbis /
// Opus with their encoders; a codec plugin's too). The Save dialog's types are
// AddSaveTypes(opts, MediaFormatCategory::Audio). The same type is copied as it is.
std::string audioError;
UltraCanvasFileLoader::ConvertAudioFile("talk.flac", "talk.mp3", audioError);
// ... or a UCAudio you hold: UltraCanvasFileLoader::SaveAudio(audio, "take.wav", audioError)

// Parse a word-processing document into a UCRichDocument (ODT/DOCX/DOC/LaTeX/Markdown/TXT;
// a PowerPoint deck, .pptx or the 97-2003 .ppt, or an OpenDocument one, .odp / .fodp, as an
// outline of its slides). A deck as its slides: LoadPresentation(path, deck, error, password, true).
// A password-protected .docx asks for its password before it loads.
UltraCanvasFileLoader::OpenTextDocument(opts, [](const FileLoadResult& r, std::shared_ptr<UCRichDocument> doc) {
    if (r.IsSuccess()) ShowDocument(doc);
});
```

A file saved with *Encrypt with Password* - an `.xlsx`, `.docx` or `.pptx` -
needs its password before any loader can read it.
`RequestDocumentPassword(path, parent, onResult)` asks for it in a password
field, checks it, and asks again after a wrong one; it calls straight back
with `(true, "")` for a file that has none. Pass what it hands back to the
loader: `LoadTextDocument(path, error, password)`, or a spreadsheet's
`LoadFromFile(path, password)`. Saving works the same way:
`RequestNewDocumentPassword(parent, onResult)` asks for a new password twice,
and `SaveTextDocument(document, path, error, password)`,
`SavePresentation(deck, path, error, password)` or a spreadsheet's
`SaveToFile(path, password)` writes the file encrypted. See
[UltraCanvasOfficeEncryption](../../UltraCanvas/UltraCanvasOfficeEncryption.md).

### Pictures Read Upright

A camera or phone stores a photo as its sensor read it, and the EXIF
orientation in the file (2 to 8) says how to turn it to look right. FileLoader
reads every picture upright by default, as a viewer shows it:

- a `UCImage`: its size (`GetWidth` / `GetHeight`), its pixmaps and its pixels
  (`GetVImage`, and so `Save` and the media viewer's adjustments);
- a picture opened as a raster document (`UCRasterDocument::LoadFromFile`, how
  UltraPaint opens one);
- the readers that recognise or trace what a picture shows: OCR, the QR code
  reader and the vectorizer.

The tag goes with the turn, so a picture saved again is upright and carries no
turn of its own; the rest of its metadata stays. What a file says about itself
is read as stored: `PixelFX::PFXImage::FromFile` (the media viewer's metadata,
Orientation row included) and `PixelFX::ExtractImageInfo`.

A program that shows or applies the tag itself reads pictures as stored. That
holds for the pictures read after the call; a `UCImage` already read keeps its
orientation until it is read again.

<!-- doc-check: std::string path; void ShowPicture(std::shared_ptr<UCImage> image); -->
```cpp
UltraCanvasFileLoader::SetReadImagesUpright(false);   // as stored, from now on
UCImage::RemoveFromCache(path);                       // read again, not the cached one
ShowPicture(UCImage::Get(path));                      // the sensor's size and pixels
UltraCanvasFileLoader::SetReadImagesUpright(true);    // the default again
```

A reader that decodes a picture file with libvips itself (`vips::VImage`,
`PixelFX::PFXImage`) passes what it decoded through
`UltraCanvasFileLoader::OrientDecodedImage(image)`, which turns it as the
setting says. The turn is lazy, so a reader that only wants the size decodes
nothing. A picture opened for sequential access is passed as
`OrientDecodedImage(image, true)`: a turn reads it out of order, so it is
decoded into memory first.

### Any File as a Picture for a Place

Many places in a program show one picture the person chose: the desktop's
background, a slide's backdrop, a card, a cover, a chat's wallpaper. Such a
place takes **every file that can be looked at** - every bitmap format, a
layered image, a drawing (SVG, DXF, DWG, CorelDRAW, Xara, Illustrator, EPS,
EMF/WMF, ODG, a PDF's first page) and a 3D model (STL, OBJ, STEP, 3DS,
COLLADA, ...) - because FileLoader converts it to what the place needs: pixels,
in exactly its size. It is two calls, the types for the Open dialog and the
picture:

<!-- doc-check: std::shared_ptr<UltraCanvasImageElement> background; void ShowError(const std::string& message); -->
```cpp
FileDialogOptions open;
open.SetTitle("Choose a wallpaper").SetParentWindow(window.get());
UltraCanvasFileLoader::AddPictureLoadTypes(open);          // pictures, drawings, 3D models: all, then each kind
UltraCanvasFileLoader::OpenFileDialog(open, [=](DialogResult r, const std::string& path) {
    if (r != DialogResult::OK) return;
    FilePictureRequest place;
    place.width = window->GetWidth();                      // logical pixels
    place.height = window->GetHeight();
    place.scale = window->GetDeviceScale();                // device pixels to each, on a HiDPI screen
    place.fit = ImageFitMode::Cover;                       // fill it, the edges cut off
    place.background = Colors::White;                      // paper under a drawing
    std::string error;
    if (auto picture = UltraCanvasFileLoader::LoadPicture(path, place, error)) background->LoadFromPixmap(picture);
    else ShowError(error);
});
```

| File | How it becomes the picture |
|---|---|
| Bitmap | decoded and scaled in one step, upright by its EXIF orientation; an animation is its first frame |
| Layered image (`.ucd`, `.ucraster`) | flattened, then scaled |
| Drawing, PDF page | *drawn* at the size - never enlarged from a preview, so a small logo is sharp on a 4K screen |
| 3D model | rendered at the size with smooth edges, seen whole, filling four fifths of it, in its middle - also in an upright one |

- **`fit`** - `Cover` and `Fill` give exactly the size asked for, cropped evenly
  or stretched; `Contain` the whole picture, as large as fits. A side left 0
  follows the picture's shape, both 0 give its own size.
- **`background`** goes under what the file leaves open. A drawing is mostly
  made for paper, a model stands before a backdrop: ask `GetPictureCategory(path)`
  which one it is. Without a background the picture stays see-through there.
- **It takes time** for a model of a million triangles or a drawing of many
  thousand paths. `LoadPicture` is thread-safe: call it on a worker thread and
  hand the pixmap to the UI thread. What was drawn or rendered is kept in the
  thumbnail cache on disk, so the next start has it at once, until the file
  changes.
- **The plugins decide** which drawings and 3D models are read, as everywhere
  in FileLoader. An application links them all with one line -
  `target_link_libraries(MyApp PRIVATE ${ULTRACANVAS_PLUGIN_TARGETS} UltraCanvasAllFormats)` -
  and without them has SVG, STL and what libvips draws.
- `CanLoadPicture(path)` says whether a file is one at all (a dropped file),
  and `GetPictureLoadExtensions()` is the whole list.

A place for a picture never offers a list of formats of its own, and not
`AddLoadTypes(opts, "Pictures", {MediaFormatCategory::Bitmap})` either: that is
for a program that *edits* bitmaps, and leaves the drawings and the 3D models
out. UltraDesktop's *Change wallpaper...* and UOS-Settings' *Appearance >
Wallpaper* work this way (`UltraDesktopWallpaperPictures`): the desktop loads a
photo into its image element, which scales it to the screen itself and plays an
animation, and has everything else made for each screen's own size.

#### A Picture File for a Receiver of a Few Types

A picture that leaves the program as a *file* - put in a mail, on a website, in
a post, sent to an AI model - has a receiver that shows a few types only. The
dialog offers every type all the same, and `LoadPictureAs` gives the bytes in
one the receiver takes:

<!-- doc-check: UltraCanvasRichTextEdit* edit; std::string path; void ShowError(const std::string& message); -->
```cpp
FilePictureFormats mail;
mail.types = {"png", "jpg", "gif"};                        // what every mail program shows
FilePictureFile picture;
std::string error;
if (UltraCanvasFileLoader::LoadPictureAs(path, mail, picture, error))
    edit->InsertInlineImageFromMemory(picture.name, picture.mimeType, picture.bytes);
else
    ShowError(error);
```

- **A file of a type in `types` goes through byte for byte** (`converted` is
  false): nothing is encoded twice, and an animated GIF still moves. What a
  file is, its bytes say, not its name - a HEIC called `photo.jpg` is converted.
- **Anything else is made PNG or JPEG**: PNG where that is small or something
  is transparent, JPEG for a photo; WebP where only that is taken. `name` has
  the new extension: `plan.dxf` becomes `plan.png`.
- `maxSide` (4096) limits a converted bitmap's longer side; `drawnSide` (1600)
  is the longer side a drawing or a 3D model is drawn at, on `paper` (white: a
  dark window behind black lines would hide them). `maxBytes` makes the picture
  smaller until it fits what a service allows.
- It is thread-safe and takes as long as `LoadPicture`: call it on a worker
  thread. `LoadInBackground(load, loaded)` does that - `load` on the worker,
  then `loaded` on the UI thread, where the window may be gone by then: hold a
  `weak_ptr` and look at it first.

UltraMail's *Insert picture*, UltraPress' media library, UltraSocial's *Add
image...*, UltraAI's chat and ULTRA OS News Admin's *Add a picture...* are these
two calls, each with its own `types`. *Insert picture* of a document, a
spreadsheet or a presentation (UltraTexter, UltraOffice) is
`AddPictureLoadTypes` and `LoadOfficePictureInBackground`
(`UltraCanvasOfficeClipboard.h`), which knows the types the office formats
carry; `UltraCanvasProfilePicture` hands what is no bitmap to `LoadPictureAs`
before its crop dialog.

### Text From Any File

`ExtractText(path)` gives the words in a file as plain text a person can
paste - the "extract text" of a clipboard manager, a file manager or a search
indexer:

| File | How it is read (`TextExtractionMethod`) |
|---|---|
| ODT, DOCX, LaTeX, a PowerPoint (.pptx, .ppt) or OpenDocument deck | `Document`: `LoadTextDocument`, then its plain text |
| PDF | `PDF`: the text of every page; a scanned PDF without any is rendered at 300 DPI and read by text recognition |
| ODS, XLSX, XLS | `Spreadsheet`: every sheet, tab-separated, each under its name when there are several |
| TXT, Markdown, CSV, code, any UTF-8 file | `PlainText`: as it is |
| PNG, JPEG, WebP, ... (what the image pipeline decodes) | `Recognition`: text recognition (OCR), on white where the picture is transparent |
| Sound and video | `Transcription`: speech to text |

Text recognition and speech to text are hooks, not part of the core. The OCR
plugin installs Tesseract with `RegisterOCRTextRecognition()`
(`UltraCanvasOCRPlugin.h`; every installed language, or the ones it is
given). UltraAI's `RegisterUltraAITextRecognition`
(`UltraAITextRecognition.h`, in `UltraAI_UI`), installed after it, puts an
UltraAI vision provider that reads text in front - local first, a cloud one
only when chosen - with Tesseract as the fallback
(`GetImageTextRecognizer` hands it the recognizer before). Speech to text
is UltraAI's `RegisterUltraAISpeechTranscription` (`UltraAISpeechTranscription.h`,
in `UltraAI_UI`): a speech-to-text provider on UltraAI's default route
transcribes sound files and videos, a video's sound track taken out with
VideoFX first. An application with an engine of its own installs it with
`SetSpeechTranscriber` (`GetSpeechTranscriber` hands it to the next one
installed, as its fallback).
`CanExtractText(path)` says whether this build can read a file, and
`WhyNoTextExtraction(path)` says why not in a sentence for the user ("Speech
to text is not available ..."). Recognition and transcription take seconds, so
call `ExtractText` off the UI thread; the hooks are called on that thread.

<!-- doc-check: std::string path; void ShowText(const std::string& text); void ShowError(const std::string& message); -->
```cpp
// Speech to text from the application's own engine (here: none yet).
UltraCanvasFileLoader::SetSpeechTranscriber(
        [](const std::string& file, std::string& text, std::string& error) {
    (void)file;
    (void)text;
    error = "No speech engine";
    return false;
});

if (!UltraCanvasFileLoader::CanExtractText(path)) {
    ShowError(UltraCanvasFileLoader::WhyNoTextExtraction(path));
} else {
    auto reading = std::async(std::launch::async, [path]() { return UltraCanvasFileLoader::ExtractText(path); });
    // ... later, on the UI thread:
    const UltraCanvasFileLoader::TextExtractionResult result = reading.get();
    if (!result.Ok()) ShowError(result.error);
    else ShowText(result.text);   // empty: the file holds no words
}
```

UltraClipboard's *Extract text* (an image, or copied files) is built on it.

### Editable Vector Documents

Vector drawings load into — and save from — the shared
`VectorStorage::VectorDocument` model (layers, groups, paths, text, gradients),
the one ArtCreator edits and the vector renderer draws. The readers and
writers are the Vector plugin's converters (SVG, XAR, EMF, WMF, DXF, DWG, AI,
EPS, CDR, PDF), installed by `RegisterVectorFormatsPlugin()`:

```cpp
#include "UltraCanvasVectorFormatsPlugin.h"          // the Vector plugin

RegisterVectorFormatsPlugin();                       // once, at start-up

std::string error;
std::vector<std::string> notes;                      // what the reader could not carry over
auto doc = UltraCanvasFileLoader::LoadVectorDocument("drawing.svg", error, &notes);
if (!doc) ShowError(error);

UltraCanvasFileLoader::SaveVectorDocument(*doc, "drawing.xar", error);   // format from the extension

opts.AddFilter("Drawings", UltraCanvasFileLoader::GetVectorLoadExtensions());
```

A PDF opens the same way when the build has MuPDF: `LoadVectorDocument("poster.pdf", ...)`
gives its first page as a drawing whose `Size` and `ViewBox` are the page as a
viewer shows it - the crop box, turned by `/Rotate`, scaled by `/UserUnit` - so
a drawing program opens it on the PDF's own page format, not on a default
sheet. Paths, text (a line per text object, a word per span, at the PDF's
positions), pictures (JPEG and PNG streams embedded unchanged), clips, groups
and tiling patterns carry over; shadings become pictures, and what cannot
(soft masks, the pages after the first) is reported in `notes`. `pdf` is in
`GetVectorLoadExtensions()` and `CanLoadVectorDocument()`, but not among the
vector *previews* (`CanPreviewVectorExtension`): the media viewer and the
Filer keep showing a PDF as the document it is.

`UCImage` also opens `.svg` (through librsvg), but as pixels — right for a
viewer, useless to an editor. Use `LoadVectorDocument` whenever the drawing
is to be changed or written back.

### Save Settings
How a format is written - JPEG's quality, PNG's compression, TIFF's codec - is
described per format (`UltraCanvasFileSaveSettings.h`), so one dialog can offer
the settings of any of them, and the values the user chose are kept for every
application, between runs. The framework's Save dialog has a **Settings**
button on its type row that edits the chosen type's settings, and the
writers read them back - `UCRasterDocument::SaveToFile` does so on its own:

```cpp
if (UltraCanvasFileLoader::HasSaveSettings("photo.jpg"))
    UltraCanvasFileLoader::ShowSaveSettingsDialog("photo.jpg", window.get());

FileSaveSettings jpeg = UltraCanvasFileLoader::GetSaveSettings("jpg");
int quality = jpeg.GetInt("quality", 85);

UCImageSave::ImageExportOptions options;                 // the image writer's, ready made
UltraCanvasFileLoader::GetImageExportOptions("out.webp", options);
```

The bitmap formats the image writer takes options for are built in; a plugin
or an application adds its own with `RegisterSaveFormat`. A caller that passes
the picture's size (`FileDialogOptions::SetImageSize`) also gets a Size row in
a bitmap type's settings, for that save only: the size comes back through the
`SaveFileDialog` overload whose callback takes a `FileSaveImageSize`, and
`GetImageExportOptions(path, size, options)` writes at it. A drawing (SVG,
a page of shapes) has no pixel size of its own: `SetDrawingSize` gives the
size it is drawn at, offers the same row, and the caller draws it again at the
size chosen. With the picture's pixels too (`SetPicturePixels`, made by
`PicturePixels(image)` or `DrawingPixels(document)`) those settings show a
preview of the file. The system's save window and the browser's have no
Settings button, so `SaveFileDialog` asks for a bitmap type's settings after
them, once the file has a name; Cancel there cancels the save. A program that
asks for the name its own way has the same step in `AskSaveSettings(opts, path,
onDone)`. See *Save settings*
in [the file dialog's documentation](../../UltraCanvas/UltraCanvasFileDialog.md#save-settings).

### A Drawing Saved as a Bitmap
Every file a user loads or saves in an UltraCanvas application goes through
FileLoader - only a program's own internal files (settings, caches, logs) are
read and written directly. That is what puts every format this build reads
and writes in front of the user, and the conversions between them. A
drawing's Export is two calls: the Save dialog's types for it - every vector
writer and every bitmap type this build writes, with the page's size as a
drawing so a bitmap type's Settings offer any size - and the save, which
draws the page at the size chosen (a drawing has no pixel size of its own,
so it is sharp at any) and writes it with the format's save settings:

<!-- doc-check: std::shared_ptr<VectorStorage::VectorDocument> drawing; void ShowError(const std::string&); -->
```cpp
FileDialogOptions opts;
opts.SetTitle("Export drawing");
UltraCanvasFileLoader::AddVectorDocumentSaveTypes(opts, *drawing);
UltraCanvasFileLoader::SaveFileDialog(opts, [drawing](DialogResult r, const std::string& path,
                                                      const FileSaveImageSize& size) {
    if (r != DialogResult::OK) return;
    std::string error;
    if (!UltraCanvasFileLoader::SaveVectorDocument(*drawing, path, size, error))
        ShowError(error);
});
```

`GetVectorDocumentPixelSize(document)` is the size a page starts at (96 DPI;
the model is in points), and `CanSaveImage(extensionOrPath)` says whether
this build writes a bitmap type. A picture's Save offers
`AddImageSaveTypes(opts)` - every bitmap type this build writes, PNG first -
and its Open `AddLoadTypes(opts, "Pictures", {MediaFormatCategory::Bitmap})`
(see *A Dialog's File Types* below), as UltraPaint and the media viewer do; a
place that only *shows* a picture takes more (*Any File as a Picture for a
Place* above). Windows icons and QOI are read and written
by the framework's own libvips plugins, and GIF is written on every build:
where libvips has no GIF writer of its own (cgif - not in the MSYS2 package or
the macOS libraries), the framework's encoder takes the save. An AVIF or HEIC type is offered to
save only where libheif can encode it, and to open only where it can decode
it: libvips' HEIF loader takes both file endings wherever libheif is, but
libheif decodes a HEIC only with its HEVC plug-in (libde265) and an AVIF only
with an AV1 one (aomdec, dav1d). The build asks libheif when its headers are
installed; without them, the inventory goes by the loader's file endings.

### A File of Any Kind Saved as a Similar Type

*Save as* for a file whatever it is: `AddConversionSaveTypes(opts, source)`
gives the Save dialog the types this file can be saved as, its own first, and
`ConvertFile(source, target, error, password)` reads the file and writes the
one its new name ends in. A program that shows files of every kind - the media
viewer does it this way - needs no list of its own:

<!-- doc-check: void ShowError(const std::string& message); -->
```cpp
const std::string source = "report.docx";
FileDialogOptions save;
save.SetDefaultFileName("report.docx").SetDefaultExtension("docx").SetSaveSettingsButton(false);
UltraCanvasFileLoader::AddConversionSaveTypes(save, source);   // DOCX, ODT, PDF, HTML, Markdown, text
UltraCanvasFileLoader::SaveFileDialog(save, [source](DialogResult r, const std::string& target) {
    std::string error;
    if (r == DialogResult::OK && !UltraCanvasFileLoader::ConvertFile(source, target, error))
        ShowError(error);
});
```

| Source | Similar types |
|---|---|
| Word-processing document, web page, plain text, Markdown, source code, e-book | `.odt`, `.docx`, `.pdf`, `.html`, `.md`, `.txt` |
| Presentation | `.pptx`, `.odp`, `.pdf`; its outline as `.html`, `.md`, `.txt` |
| PDF | `.txt` - the words in it (`ExtractText`) |
| Spreadsheet | `.ods`, `.xlsx`, `.csv`, `.tsv`, `.pdf` (the last three: the active sheet) |
| 3D model | every type `WritableModelExtensions()` lists: `.stl`, with the Models plugin `.obj`, `.ply`, `.3ds`, `.step`, `.dae`, … |
| Picture | every bitmap type (`AddImageSaveTypes`) |
| Layered image (`.ucd`, `.ucraster`) | the layered types; every bitmap type, flattened |
| Drawing | every vector and bitmap type (`SaveVectorDocument`) |
| Sound, video | what `ConvertAudioFile` / `ConvertVideoFile` write |
| Anything else (a font, an e-mail) | none: only the copy |

- The file's own type is always there, even one that is only read (`.doc`,
  `.xls`): it is the file copied byte for byte, never written again.
- Source code, a log or JSON goes into a document as a listing, its lines and
  columns kept, and as `.txt` it is the same text; a `.txt` is taken as it
  is, not as Markdown. A web page takes the pictures beside it along, but
  fetches nothing from the network, and only a file that is a picture goes in.
- `password` opens a protected source. A type that can carry a password
  (`CanSaveWithPassword`: `.docx`, `.xlsx`, `.pptx` and kin, `.ucd`) is
  written with the same one; any other is written open, so ask first.
- `GetConversionExtensions(source)` is the list itself and
  `CanConvertFile(source, "pdf")` one question of it.
- A workbook that is open, with changes its file does not have, goes through
  `SaveSpreadsheet(workbook, path, error, password)`: the same types.

It runs on the UI thread. For a long video call `ConvertVideoFile` on a thread
of its own, which reports how far it has got.

### A Video Saved in Another Type

`ConvertVideoFile(source, target, error, progress)` writes a film in the type
its new name ends in: the same type is the file copied as it is, another is
decoded and encoded again, picture and sound. The core has no video encoder,
so a type is written by the converter its codec registration carries
(`MediaCodecRegistration::convertVideo`): an application that has VideoFX
links `VideoFXUltraCanvasFormats` and calls `VideoFX_RegisterWithFileLoader()`
once at start-up, which registers every container VideoFX's FFmpeg writes
(MP4, MOV, Matroska, WebM, AVI as its encoders allow). Without a converter only
the same type is written, and `GetVideoSaveExtensions()` is empty - offer no
video *Save as* then. The Save dialog's types are `AddVideoSaveTypes(opts)`,
not `AddSaveTypes(opts, MediaFormatCategory::Video)`: that one lists every
container the build writes, a camera recording's muxers too, which need not
be types a file can be converted to.

A conversion takes as long as encoding the film does, so it runs off the UI
thread, and `progress` (0..1, on that thread) returning false stops it. It is
written beside the target and moved there when complete: a stopped or failed
one leaves no half file, and keeps the file it was to replace.

<!-- doc-check: void ShowProgress(double fraction); bool StopRequested(); void ShowError(const std::string& message); -->
```cpp
#include "VideoFXUltraCanvasFormats.h"   // link VideoFXUltraCanvasFormats

VideoFX::VideoFX_RegisterWithFileLoader();   // once, at start-up

FileDialogOptions save;
save.SetDefaultFileName("holiday.webm");
UltraCanvasFileLoader::AddVideoSaveTypes(save);   // WebM first, then MP4, MOV, ...

// On a worker thread (the media viewer runs it behind a progress window):
std::string error;
if (!UltraCanvasFileLoader::ConvertVideoFile("holiday.mp4", "holiday.webm", error,
        [](double fraction) { ShowProgress(fraction); return !StopRequested(); }))
    ShowError(error);   // "Stopped" when it was stopped
```

The media viewer's *Save as* for a video is this call - see
[UltraCanvasMediaViewer](../../UltraCanvas/UltraCanvasMediaViewer.md#saving-a-drawing-a-recording-or-a-video).

### A Damaged Video Repaired

`RepairVideoFile(source, target, error, progress)` writes a copy of a damaged
MP4 / MOV that plays, in the same type, and keeps the original. It tries two
repairs, neither of which decodes or encodes a frame:

1. A movie header (the `moov` box) that is in the file but out of reach
   behind a box of the wrong size - typically an mdat a recorder never went
   back to size - is reached by correcting that size
   (`RepairVideoFileStructure`, in every build).
2. Otherwise, where the file still has its movie header - one cut short
   after it, a damaged sample table - every packet that can be read is copied
   into a new file and the index written afresh, by the rewrapper the type's
   codec registration carries (`MediaCodecRegistration::rewrapVideo`).
   `VideoFX_RegisterWithFileLoader()` registers VideoFX's (`VideoFX_Rewrap`,
   on FFmpeg - linked in, so no `ffmpeg` program needs to be installed).

A file with no movie header at all cannot be repaired either way, and
`error` then says why (`DescribeVideoFileDamage`: a download that stopped, a
recording never finished). `CanRepairVideoFile(path)` says beforehand whether
there is anything to work from. Like a conversion it runs off the UI thread,
`progress` returning false stops it, and it is written beside the target and
moved there when complete.

<!-- doc-check: void ShowProgress(double fraction); bool StopRequested(); void ShowError(const std::string& message); -->
```cpp
#include "VideoFXUltraCanvasFormats.h"   // link VideoFXUltraCanvasFormats

VideoFX::VideoFX_RegisterWithFileLoader();   // once, at start-up

if (UltraCanvasFileLoader::CanRepairVideoFile("meeting.mp4")) {
    // On a worker thread (the media viewer runs it behind a progress window):
    std::string error;
    if (!UltraCanvasFileLoader::RepairVideoFile("meeting.mp4", "meeting (repaired).mp4", error,
            [](double fraction) { ShowProgress(fraction); return !StopRequested(); }))
        ShowError(error);
}
```

The media viewer's *Repair* is this call - see
[UltraCanvasMediaViewer](../../UltraCanvas/UltraCanvasMediaViewer.md#a-damaged-video).

### Transparent Decompression
Apps never need to care about what compression format they are dealing
with. Compressed content (gzip, zlib, Zstandard, LZ4) is detected by
magic bytes — independent of the file extension — and decompressed
automatically via the VirtualFS compression API, for local files and
URL loads alike:

```cpp
// All of these deliver the plain payload; result.decompressedFrom
// records the on-disk compression ("GZIP", "Zstandard", "LZ4", ...)
auto a = UltraCanvasFileLoader::LoadFile("styles.css.gz");
auto b = UltraCanvasFileLoader::LoadFile("dataset.json.zst");
auto c = UltraCanvasFileLoader::LoadFile("https://example.com/report.lz4");

// Opt out when the raw compressed bytes are wanted (e.g. verbatim copy)
auto raw = UltraCanvasFileLoader::LoadFile("styles.css.gz", false);
```

Archive containers (ZIP, 7z, TAR, ...) are not unpacked here — browse
those as folders through VirtualFS. Content that only looks compressed
but fails to decode is returned unmodified.

### Runtime Format Inventory
Format availability varies by build: image codecs come from libvips, PDF from
MuPDF, audio/video from the platform backend, and vector/3D formats from
plugins the application registers. Rather than guessing, ask the framework
what it can actually do right now — each entry names the providing library or
plugin and its load/save capability:

```cpp
// Every supported format, across all media categories
for (const auto& f : UltraCanvasSupportedFormats::GetAll()) {
    // f.extension, f.description, f.category, f.canLoad, f.canSave, f.provider
}

// Or just the extensions for one category — ready for a file-dialog filter
auto imgLoad = UltraCanvasFileLoader::GetSupportedLoadExtensions(MediaFormatCategory::Bitmap);
auto imgSave = UltraCanvasFileLoader::GetSupportedSaveExtensions(MediaFormatCategory::Bitmap);

// Alias-aware lookup: ".JPEG", "jpg" and "jpeg" all resolve to the same entry
auto info = UltraCanvasSupportedFormats::FindByExtension(".heic");
```

### A Dialog's File Types
An application's Open and Save dialogs offer the inventory, never a list of
their own (the rule in `AGENTS.md`), so every type this build reads or
writes is on offer and nothing it cannot:

<!-- doc-check: std::shared_ptr<UCRichDocument> letter; void ShowError(const std::string& message); -->
```cpp
// Open: one filter holding every type this build reads in the categories
FileDialogOptions open;
open.SetTitle("Import media");
UltraCanvasFileLoader::AddLoadTypes(open, "Video, pictures and sound",
    {MediaFormatCategory::Video, MediaFormatCategory::Bitmap, MediaFormatCategory::Audio});
open.AddFilter("All files", "*");

// Save: one filter per type it writes, under its name - the type the
// proposed name ends in first, since the dialog starts on the first
FileDialogOptions save;
save.SetDefaultFileName("table.ods");
UltraCanvasFileLoader::AddSaveTypes(save, MediaFormatCategory::Spreadsheet);

// A text document: what LoadTextDocument reads (ODT, DOCX, DOC, LaTeX,
// Markdown, text - not the PDFs and e-books the Document category also
// holds) and what SaveTextDocument writes (ODT, DOCX, and PPTX or ODP -
// the document laid out as a deck, a slide per first-level heading)
FileDialogOptions saveLetter;
saveLetter.SetDefaultFileName("letter.odt");
UltraCanvasFileLoader::AddTextDocumentSaveTypes(saveLetter);
UltraCanvasFileLoader::SaveFileDialog(saveLetter, [document = letter](DialogResult r, const std::string& path) {
    std::string error;
    if (r == DialogResult::OK && !UltraCanvasFileLoader::SaveTextDocument(*document, path, error))
        ShowError(error);
});
```

`AddTextDocumentLoadTypes(opts)` is the Open side: one "Documents" filter,
then each type under its name.

`AddPictureLoadTypes(opts)` is for a place that shows a picture, a desktop's
background for one: everything `LoadPicture` makes one of - bitmaps, layered
images, drawings and 3D models - in one filter, then each kind by itself
(*Any File as a Picture for a Place* above).

An office suite has its own pair: `AddOfficeDocumentLoadTypes(opts)` (every
document, spreadsheet and presentation type, then one filter per kind) and,
per kind, `AddTextDocumentSaveTypes`, `AddSpreadsheetSaveTypes` and
`AddPresentationSaveTypes`. A program that opens only decks offers
`AddPresentationLoadTypes(opts)`: one "Presentations" filter with every type
`LoadPresentation` reads (.pptx, .ppt, .odp and their kin, templates
included), then each under its name. The Save types leave out the templates - .ott / .dotx,
.ots / .xltx, .otp / .potx, each its document's package under the template's
media type - which "Save as template" offers with
`AddOfficeTemplateSaveTypes(opts, kind)`; the writers write a template by its
extension. A file `IsOfficeTemplate` says is one opens as a new, untitled
document, so the template is never saved over:

<!-- doc-check: std::string path; void NewUntitledFrom(const std::string& path); void Open(const std::string& path); UltraCanvasFileLoader::OfficeDocumentKind kind; -->
```cpp
if (UltraCanvasFileLoader::IsOfficeTemplate(path)) NewUntitledFrom(path);   // Save asks for a name
else Open(path);

FileDialogOptions saveTemplate;
saveTemplate.SetDefaultFileName("Letter.dotx");
UltraCanvasFileLoader::AddOfficeTemplateSaveTypes(saveTemplate, kind);   // .dotx and .ott for a document
```

A codec an application brings itself joins
the lists once it is registered: UltraVideo registers what its FFmpeg engine
reads and writes (`VideoFX_GetFileFormats`) with `RegisterMediaCodec`, and
FileLoader's Video and Audio lists then hold MKV, WebM and AVI on a macOS
whose platform backend reads only MP4, MOV and 3GP. The other way round, it
hands its engine the framework's image reader (`UCImageRaster`, through
`VideoFX_SetPictureReader`) for the picture types FileLoader reads and FFmpeg
does not open whole, so a phone's HEIC comes in as the whole photo.

### The System's Recent Files
Every desktop keeps a list of the files its user worked with lately, whatever
the program: Explorer's *Recent* on Windows, the *Recent* view of a Linux
file manager, Finder's *Recents*. FileLoader writes to it and reads it.

`NotifyRecentFile(path)` tells the system a file was used - the Open and Save
dialogs do it for what they return, unless the options say
`SetRegisterAsRecent(false)`. `ListSystemRecentFiles(maxItems)` is the other
direction: what the list holds, newest first, as `SystemRecentFile` entries
(`path`, `lastUsed` in seconds since the epoch, `isDirectory`). That is what
an application's own history cannot know - a document saved from a word
processor, a download, a picture a messenger wrote:

| Platform | Where the list comes from |
|---|---|
| Windows | the shortcuts of the Recent folder (`FOLDERID_Recent`), which Explorer's *Home > Recent* is drawn from; the folders opened in Explorer are among them, with `isDirectory` set |
| Linux | the freedesktop list, `recently-used.xbel` under `$XDG_DATA_HOME`, which GTK, Qt / KDE and the file managers write; entries a program marked private are left out |
| macOS | Spotlight's "last used" date of the last 90 days, the query behind Finder's *Recents*; applications are listed as they were started |
| Android, iOS, the browser | no such list: the answer is empty |

The call reads a folder of shortcuts, parses a file or asks Spotlight, so it
blocks: make it on a worker thread and hand the answer to the UI thread. An
entry is what the list says, not what the disk holds - its file may have been
moved or deleted, or sit on a share that is gone - so check it before showing
it, on that same worker: a share that is gone answers slowly.

On Windows the first call opens every shortcut, a later one in the same
program only those written since. A program that shows the list keeps it
ready by asking at start-up and again when its window comes to the front
(`onWindowFocus`), rather than when the user opens the view: UltraFiler's
History does.

<!-- doc-check: void ShowRecent(const std::vector<std::string>& paths); -->
```cpp
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"
#include <filesystem>
#include <thread>

std::thread([]() {
    std::vector<std::string> paths;
    for (const SystemRecentFile& entry : UltraCanvasFileLoader::ListSystemRecentFiles(50)) {
        std::error_code ec;
        if (entry.isDirectory) continue;                               // files only
        if (!std::filesystem::exists(PathFromUtf8(entry.path), ec) || ec) continue;
        paths.push_back(entry.path);
    }
    if (auto* app = UltraCanvasApplicationBase::GetCurrent())
        app->PostToUIThread([paths]() { ShowRecent(paths); });
}).detach();
```

UltraFiler's History view is filled this way: its own record of what was
opened through it, merged with this list (`UltraCanvas/include/UltraCanvasFilerHistory.h`).

### Extensible Plugin Architecture
Add support for proprietary or specialized graphics formats without modifying
core code. Register an `IGraphicsPlugin` with the graphics plugin registry and
its extensions immediately show up in the format inventory:

<!-- doc-check: std::shared_ptr<IGraphicsPlugin> myFormatPlugin; -->
```cpp
#include "Models/STL/UltraCanvasSTLPlugin.h"

// Register a graphics plugin (e.g. the built-in STL model plugin)
RegisterSTLPlugin();

// ...or your own: an IGraphicsPlugin implementation
UltraCanvasGraphicsPluginRegistry::RegisterPlugin(myFormatPlugin);
```

---

## Supported Formats

The lists below are what the framework implements; the *actual* set for a given
build is reported by `UltraCanvasSupportedFormats::GetAll()`. See
[formats.md](formats.md) for the full per-format load/save matrix.

**Images** (libvips, build-dependent): PNG, JPEG, WebP, AVIF, HEIC/HEIF, GIF, BMP, TIFF, TGA, HDR, EXR, JPEG XL, JPEG 2000, Netpbm, QOI, PSD, ICO, FITS
**Vector:** SVG/SVGZ (load); CorelDRAW, Xara (via plugins)
**3D Models** (via plugins): STL, STEP, IGES, OBJ, PLY, 3DS, COLLADA, X3D/VRML (load + save); FBX, Alembic, DirectX `.x`, MilkShape 3D, Blender (load)
**Audio** (miniaudio + optional codec libs): WAV (load + save); MP3, FLAC (load always, save with LAME / libFLAC); OGG Vorbis, Opus (load + save with libvorbis / opusfile + libopusenc); AIFF (load); AAC and Apple Lossless in M4A, WMA, MKA (load, where the operating system decodes them)
**Video** (platform backend): MP4, MOV, MKV, WebM, AVI — playback codec- and recording backend-dependent
**Documents:** PDF (load + save), DOCX/ODT (load + save), DOC (load), PPTX/ODP presentations (load + save, as their slides or an outline), PPT presentations - PowerPoint 97-2003 (load), Markdown, TXT, HTML, EPUB, FB2, MOBI/PRC/AZW/AZW3
**Spreadsheets:** ODS, XLSX, CSV, TSV (load + save), XLS — Excel 97-2003 and 5.0/95 (load)

**Layered images** (`MediaFormatCategory::LayeredImage`): `.ucd`, the UCD 2.1
layered image (load + save, no libvips needed), and `.ucraster`, the UltraPaint
project (load + save, libvips) - files that keep an image's layers and its text
layers as text, read and written by `UCRasterDocument`.
**Transparent decompression:** GZIP, zlib, Zstandard, LZ4 (streams, by content — not archive containers; use VirtualFS for ZIP/7z/TAR)

*...and easily extensible for custom graphics formats via the plugin registry*

---

## Why FileLoader?

### For Developers
- **Reduce Development Time** - Stop integrating dozens of format-specific libraries
- **Single Source of Truth** - One module handles file open/save consistently
- **Know Your Capabilities** - Query the exact format support of the running build at any time
- **Memory Efficient** - Decoded images are shared through an internal cache

### For Applications
- **Consistent Behaviour** - The same open/save flow across every format
- **Any File as a Picture** - A background or a card takes photos, drawings and 3D models alike, converted to its exact size
- **Accurate File Dialogs** - Populate filters from the real supported-format lists, never advertising formats the build can't handle
- **Future-Proof** - Register a plugin and its formats appear everywhere automatically
- **Portable** - One code path on Windows, Linux, and macOS

### For Users
- **Seamless Experience** - Open supported files without manual conversion
- **Fast** - Cached decoding for smooth operation
- **Reliable** - Clear error reporting through result structures

---

## Perfect For

✅ **Media Applications** - Photo editors, media viewers, audio tools
✅ **Content Management** - Document systems, digital asset managers
✅ **File Utilities** - Viewers, organizers, batch processors
✅ **Enterprise Software** - Business applications handling diverse file types

---

## Get Started

FileLoader is part of the core library — no separate initialization is needed
beyond creating the application. Load a file and check the result:

<!-- doc-check: void ProcessBytes(const std::vector<uint8_t>& bytes); -->
```cpp
auto result = UltraCanvasFileLoader::LoadFile("any_file.ext");
if (result.success) {
    // result.bytes holds the (decompressed) payload
    ProcessBytes(result.bytes);
} else {
    // result.error explains what went wrong
}
```

---

## The Bottom Line

**Stop managing file formats. Start building features.**

FileLoader handles the mechanics of opening and saving files so you can focus
on what makes your application unique — with a consistent API, transparent
decompression, and an honest, runtime-accurate view of exactly which formats
your build supports.

**Universal. Consistent. Honest.**

*FileLoader - Part of the UltraCanvas Framework*
