// include/UltraCanvasFileLoader.h
// Facade for native file selection dialogs and typed file loaders (e.g. images).
// Owns FileDialogOptions/FileLoadResult and delegates raw dialog calls to
// UltraCanvasNativeDialogs. NotifyRecentFile and ListSystemRecentFiles are
// implemented per-platform.
// Save settings (SAVE SETTINGS below): what each format's writer can be
// told, described and kept per format - see UltraCanvasFileSaveSettings.h.
// Version: 1.33.0 - LoadInBackground: a load on a worker thread, what it is for on the UI thread
// Version: 1.32.0 - LoadPictureAs: any file as a picture *file* of a type its receiver takes - a mail,
//                  a website, a social network, a model: PNG or JPEG bytes, or the file itself
// Version: 1.31.0 - any file as a picture for one place - a desktop's background - at exactly its
//                  size: LoadPicture (bitmaps, layered images, drawings, 3D models), AddPictureLoadTypes,
//                  GetPictureLoadExtensions, GetPictureCategory, CanLoadPicture
// Version: 1.30.0 - a file of any kind saved as a similar type: ConvertFile, CanConvertFile,
//                  GetConversionExtensions, AddConversionSaveTypes (a document, a page, a text, a
//                  deck, a PDF, a workbook, an e-book, a 3D model, a picture, a drawing, a recording,
//                  a video); SaveSpreadsheet; CanSaveWithPassword
// Version: 1.29.0 - SaveFileDialog asks for a picture's save settings after a dialog that has no
//                  Settings button (the platform's, the browser's); AskSaveSettings, that step alone
// Version: 1.28.0 - FileDialogOptions::SetPicturePixels, DrawingPixels, PicturePixels: the picture itself,
//                  so the save settings show what the file will look like; GetImageExportOptions from
//                  settings that are not stored
// Version: 1.27.0 - ListSystemRecentFiles: the files the platform itself lists as used lately,
//                  in whatever program (Windows' Recent folder, the freedesktop recent-files
//                  list, macOS' Spotlight "last used") - NotifyRecentFile's other direction
// Version: 1.26.0 - a drawing with pages: LoadVectorPages / SaveVectorPages (XAR spreads, PDF
//                  pages, a word-processing document laid out as it prints),
//                  GetVectorPagesLoadExtensions, CanLoadVectorPages, GetVectorPagesSaveExtensions,
//                  CanSaveVectorPages
// Version: 1.25.0 - pictures read upright: SetReadImagesUpright / GetReadImagesUpright (on by
//                  default), OrientDecodedImage - what every reader of a picture file applies
// Version: 1.24.0 - SetMaxDecompressedSize / GetMaxDecompressedSize: the in-memory limit for
//                  what LoadFile decompresses (and every in-memory decoder that asks), 2 GiB
//                  unless set; a file over it fails to load instead of arriving compressed
// Version: 1.23.0 - RepairVideoFile, CanRepairVideoFile: a damaged MP4 / MOV written again so it plays
// Version: 1.22.0 - AddPresentationLoadTypes: the Open dialog's types for a deck (what LoadPresentation reads)
// Version: 1.21.0 - LoadPresentation: a deck of any kind read into the deck model - .pptx and kin,
//                  .odp and kin, and PowerPoint 97-2003 .ppt / .pps / .pot (UltraCanvasPresentationPpt.h);
//                  LoadTextDocument and DetectOfficeDocumentKind take a .ppt; IsOfficeTemplate a .pot
// Version: 1.20.0 - office templates: IsOfficeTemplate, IsOfficeTemplateExtension, AddOfficeTemplateSaveTypes
//                  ("Save as template"), AddSpreadsheetSaveTypes; a template's kind is detected; the
//                  Save types of documents and decks no longer list the templates
// Version: 1.19.0 - DetectOfficeDocumentKind, AddOfficeDocumentLoadTypes, AddPresentationSaveTypes
// Version: 1.18.0 - SaveTextDocument and SavePresentation write .odp / .otp / .fodp too
// Version: 1.17.0 - SaveTextDocument writes a .pptx (the document laid out as a deck); SavePresentation
// Version: 1.16.0 - LoadTextDocument / OpenTextDocument read an OpenDocument presentation
//                  (.odp, .otp, .fodp) as an outline
// Version: 1.15.0 - ConvertVideoFile, CanConvertVideoTo, GetVideoSaveExtensions,
//                  AddVideoSaveTypes (a video saved in
//                  another type, by the converter a module registers - VideoFX's)
// Version: 1.14.0 - SaveAudio, ConvertAudioFile (a recording saved in any audio type this
//                  build encodes)
// Version: 1.13.0 - GetSpeechTranscriber
// Version: 1.12.0 - GetImageTextRecognizer (a recognizer that wraps the one before it)
// Version: 1.11.0 - ExtractText: the words in a document, PDF, spreadsheet, picture (text
//                   recognition) or recording (speech to text); the two recognition hooks
// Version: 1.10.0 - ShowSaveSettingsDialog takes the type size of the window it is opened from
// Version: 1.9.0 - SaveFile: bytes to a local file, LoadFile's counterpart
// Version: 1.8.0 - LoadTextDocument / OpenTextDocument read a .pptx as an outline
// Version: 1.7.0 - RequestNewDocumentPassword; SaveTextDocument saves a
//                  password-protected .docx
// Version: 1.6.0 - RequestDocumentPassword; OpenTextDocument and LoadTextDocument open
//                  password-protected .docx files
// Version: 1.5.0 - AddLoadTypes / AddSaveTypes (the inventory as a dialog's file types),
//                  AddTextDocumentLoadTypes, SaveTextDocument, AddTextDocumentSaveTypes
// Version: 1.4.0 - SaveVectorDocument writes bitmap types (the page drawn at a size),
//                  GetVectorDocumentPixelSize, CanSaveImage, AddVectorDocumentSaveTypes,
//                  AddImageSaveTypes
// Version: 1.3.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasModalDialog.h"   // FileFilter, DialogResult, UltraCanvasWindowBase
#include "UltraCanvasSupportedFormats.h"
#include "UltraCanvasFileSaveSettings.h"
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <initializer_list>
#include <optional>
#ifdef HAS_LIBVIPS
// OrientDecodedImage takes and gives libvips' image. Declared, not included:
// a file that calls it has libvips already, and the others stay without it.
namespace vips { class VImage; }
#endif

namespace UltraCanvas {

    class UCImageRaster;
    using UCImage = UCImageRaster;
    class UCPixmapCairo;
    using UCPixmap = UCPixmapCairo;
    class UCAudio;
    class UCRichDocument;
    class UltraCanvasSpreadsheet;
    struct PptxPresentation;
    namespace VectorStorage { class VectorDocument; }
    namespace UCImageSave { struct ImageExportOptions; }

    struct FileDialogOptions {
        std::string title;
        std::string initialDirectory;
        std::string defaultFileName;
        std::vector<FileFilter> filters;
        bool showHiddenFiles = false;
        // The framework dialog shows the filters as toggle buttons rather than
        // a dropdown (FileDialogConfig::filterToggles). A native dialog has no
        // such thing, so it gets the filters as a list headed by one that
        // matches all of them.
        bool filterToggles = false;
        // Save: the framework dialog asks before replacing an existing file
        // (FileDialogConfig::confirmOverwrite). The platforms' save dialogs
        // always ask.
        bool confirmOverwrite = true;
        // The framework dialog's listing shows the Filer's hover icon menu
        // (FileDialogConfig::hoverIconMenu); off by default.
        bool hoverIconMenu = false;
        // Save: the extension ("png", undotted) a name gets when it still has
        // none after the chosen type's - under All files, or with no filters
        // (ApplyDefaultExtension). Empty: such a name stays bare. Every
        // dialog, framework or native, applies it.
        std::string defaultExtension;
        bool registerAsRecent = true;          // opt-out for NotifyRecentFile
        // Save: the framework dialog's Settings button on the type row,
        // which edits the chosen type's save settings (GetSaveSettings below;
        // FileDialogConfig::saveSettingsButton). The platform's dialog has no
        // such button: a picture's settings are asked for after it
        // (SaveFileDialog). Turn it off when the file is written by a writer
        // that does not read them; neither is offered then.
        bool saveSettingsButton = true;
        // Save: the size of the picture being saved, in pixels (0: not a
        // picture, or not said). With it, the settings of a bitmap type offer
        // to write it at another size, and the size chosen comes back through
        // the SaveFileDialog that reports a FileSaveImageSize
        // (FileDialogConfig::imageWidth / imageHeight).
        int imageWidth = 0;
        int imageHeight = 0;
        // ... and that picture is a drawing (SetDrawingSize): it has no pixel
        // size of its own, so imageWidth x imageHeight is only the size it is
        // drawn at unless another is chosen, and any size is drawn sharp.
        bool imageIsDrawing = false;
        // ... and the picture itself (SetPicturePixels): with it, those
        // settings show what the file will look like and how big it will be.
        FileSavePixelSource picturePixels;
        UltraCanvasWindowBase* parentWindow = nullptr;

        FileDialogOptions() = default;

        FileDialogOptions& SetTitle(const std::string& t)            { title = t; return *this; }
        FileDialogOptions& SetInitialDirectory(const std::string& d) { initialDirectory = d; return *this; }
        FileDialogOptions& SetDefaultFileName(const std::string& n)  { defaultFileName = n; return *this; }
        FileDialogOptions& AddFilter(const std::string& desc, const std::string& ext) {
            filters.emplace_back(desc, ext);
            return *this;
        }
        FileDialogOptions& AddFilter(const std::string& desc, const std::vector<std::string>& exts) {
            filters.emplace_back(desc, exts);
            return *this;
        }
        FileDialogOptions& SetShowHidden(bool v)        { showHiddenFiles = v; return *this; }
        FileDialogOptions& SetFilterToggles(bool v)     { filterToggles = v; return *this; }
        FileDialogOptions& SetConfirmOverwrite(bool v)  { confirmOverwrite = v; return *this; }
        FileDialogOptions& SetHoverIconMenu(bool v)     { hoverIconMenu = v; return *this; }
        FileDialogOptions& SetDefaultExtension(const std::string& e) { defaultExtension = e; return *this; }
        FileDialogOptions& SetRegisterAsRecent(bool v)  { registerAsRecent = v; return *this; }
        FileDialogOptions& SetSaveSettingsButton(bool v) { saveSettingsButton = v; return *this; }
        FileDialogOptions& SetImageSize(int w, int h) {
            imageWidth = w; imageHeight = h; imageIsDrawing = false; return *this;
        }
        // A drawing - SVG, a page of shapes - saved as a bitmap: `w` x `h` is
        // the size it is drawn at unless the user picks another (its size on
        // the page at 96 DPI, say). The caller draws it at the size chosen.
        FileDialogOptions& SetDrawingSize(int w, int h) {
            imageWidth = w; imageHeight = h; imageIsDrawing = true; return *this;
        }
        // The picture being saved, for the settings' preview: DrawingPixels or
        // PicturePixels, or a function of the caller's (FileSavePixelSource).
        // Used with SetImageSize / SetDrawingSize; asked for the pixels only
        // when the settings are opened.
        FileDialogOptions& SetPicturePixels(FileSavePixelSource source) {
            picturePixels = std::move(source); return *this;
        }
        FileDialogOptions& SetParentWindow(UltraCanvasWindowBase* p) { parentWindow = p; return *this; }
    };

    struct FileLoadResult {
        DialogResult dialogResult = DialogResult::Cancel;
        std::string  loadError;

        bool IsSuccess() const {
            return dialogResult == DialogResult::OK && loadError.empty();
        }
    };

    // Byte-level load result for LoadFile (local path or URL).
    // contentType / httpStatus are only populated for URL loads.
    struct FileBytesResult {
        bool                 success = false;
        std::string          error;
        std::vector<uint8_t> bytes;
        std::string          sourceUri;
        std::string          contentType;
        int                  httpStatus = 0;
        // Compression method the content was transparently decompressed
        // from ("GZIP"/"Deflate"/"Zstandard"/"LZ4"), empty if the file was
        // not compressed or autoDecompress was disabled.
        std::string          decompressedFrom;
    };

    // One entry of the platform's own list of recently used files
    // (ListSystemRecentFiles): where the file is, and when the list last
    // heard of it being used.
    struct SystemRecentFile {
        std::string path;            // absolute, UTF-8, in the platform's own form
        std::time_t lastUsed = 0;    // seconds since the epoch
        bool        isDirectory = false;   // a folder (Windows lists those opened in Explorer)
    };

    // The place a picture is for (UltraCanvasFileLoader::LoadPicture).
    struct FilePictureRequest {
        // Its size in logical pixels, `scale` device pixels to each (a
        // window's GetDeviceScale). A side left 0 follows the picture's shape;
        // both 0 give the picture's own size.
        int width = 0;
        int height = 0;
        float scale = 1.0f;
        // Cover and Fill: exactly that size, the picture cropped evenly or
        // stretched to it. Contain: the whole picture, as large as fits, so
        // smaller than the place on one side. A 3D model has no shape of its
        // own: it is seen whole in a picture of the place's size.
        ImageFitMode fit = ImageFitMode::Cover;
        // Painted under what the file leaves open: white paper under a
        // drawing, a backdrop behind a 3D model. Transparent: left open.
        Color background = Color(0, 0, 0, 0);
    };

    // What the receiver of a picture file takes (UltraCanvasFileLoader::
    // LoadPictureAs): a mail program, a browser, a social network, a model.
    struct FilePictureFormats {
        // The types it shows, undotted: {"png", "jpg", "gif"}. A file that is
        // one of them goes through as it is; any other becomes the best of
        // PNG, JPEG and WebP among them.
        std::vector<std::string> types;
        // A converted picture is no larger: a bitmap's longer side in pixels,
        // and the longer side a drawing or a 3D model, which has no pixels of
        // its own, is drawn at.
        int maxSide = 4096;
        int drawnSide = 1600;
        // The most bytes a converted picture may have (0: any number). It is
        // made smaller until it fits.
        size_t maxBytes = 0;
        // Under a drawing or a 3D model: a receiver with a dark window, or
        // one that drops the transparency, would show black lines on black.
        // Color(0, 0, 0, 0) leaves it open. A bitmap keeps its transparency.
        Color paper = Color(255, 255, 255, 255);
    };

    // The picture file LoadPictureAs made.
    struct FilePictureFile {
        std::vector<uint8_t> bytes;
        std::string type;        // "png", "jpg", "gif" ...
        std::string mimeType;    // "image/png" ...
        std::string name;        // the file's name with the type's extension: "plan.dxf" is "plan.png"
        bool converted = false;  // false: the bytes are the file's own
    };

    class UltraCanvasFileLoader {
    public:
        // ===== GENERIC FILE LOAD (path or URL) =====
        // Reads a local path or fetches a remote URL into memory. URL schemes
        // http:// and https:// are dispatched to UltraNet when the framework
        // is built with ULTRACANVAS_HAS_NET; ftp:// / sftp:// will be supported
        // once the UltraNet FTP module lands (Stage 3 of the UltraNet plan).
        // Everything else is treated as a local filesystem path.
        //
        // Compressed content (gzip/zlib/Zstandard/LZ4 streams, detected by
        // magic bytes, independent of file extension) is transparently
        // decompressed via VirtualFS, so callers always receive the plain
        // payload; result.decompressedFrom records the method. Pass
        // autoDecompress = false to receive the raw bytes instead (e.g. when
        // copying a .gz file verbatim). Content that only looks compressed
        // but fails to decode is returned unmodified. Archive containers
        // (ZIP, 7z, TAR, ...) are not unpacked here - navigate those with
        // VirtualFS. Requires ULTRACANVAS_USE_VIRTUALFS (default ON);
        // without it the raw bytes are returned. A file that would
        // decompress past the in-memory limit (SetMaxDecompressedSize) fails
        // to load, with `error` saying so - a few kilobytes can claim
        // gigabytes.
        static FileBytesResult LoadFile(const std::string& pathOrUrl,
                                        bool autoDecompress = true);

        // ===== THE IN-MEMORY LIMIT =====
        // The most bytes a decompression held in memory may produce: what
        // LoadFile decompresses, VirtualFS's buffer decoders and archive
        // reads, the entries of a ZIP package (.odg, .docx, ...), and the
        // format readers that inflate data of their own (the XAR reader).
        // 2 GiB unless set; 0 restores that. A program that opens files
        // from strangers - a viewer, a mail attachment preview - sets a
        // lower one at start-up, before it loads anything:
        //     UltraCanvasFileLoader::SetMaxDecompressedSize(256u << 20);
        // Process-wide (VirtualFS_SetMaxDecompressedSize when VirtualFS is
        // built, and UCZipPackageReader::SetMaxEntrySize for the ZIP
        // packages of the office and drawing formats), safe from any thread.
        static constexpr size_t DefaultMaxDecompressedSize = size_t(1) << 31;
        static void SetMaxDecompressedSize(size_t bytes);
        static size_t GetMaxDecompressedSize();

        // Writes `bytes` to a local path as they are - the counterpart of
        // LoadFile for content no format writer stands for (a database blob,
        // a download kept as it came). Written beside the path and moved
        // there when complete, so a failed write never leaves half a file in
        // place of one that was there. The path is UTF-8. False, with
        // `error`, when it cannot be written.
        static bool SaveFile(const std::string& path, const std::vector<uint8_t>& bytes, std::string& error);

        // True if `s` starts with a recognised URL scheme (http/https/ftp/ftps/sftp).
        static bool IsUrl(const std::string& s);

        // ===== FILE SELECTION DIALOGS =====
        static void OpenFileDialog(const FileDialogOptions& opts,
                                   std::function<void(DialogResult, const std::string&)> onResult);

        static void OpenMultipleFilesDialog(const FileDialogOptions& opts,
                                            std::function<void(DialogResult, const std::vector<std::string>&)> onResult);

        static void SaveFileDialog(const FileDialogOptions& opts,
                                   std::function<void(DialogResult, const std::string&)> onResult);
        // The same, for a picture: `size` is the pixel size chosen for this
        // save in the Settings of a bitmap type (the Size row, offered when
        // opts carries the picture's size - SetImageSize), IsOriginal() when
        // none was chosen or the type is not a bitmap format. Write it with
        // GetImageExportOptions(path, size, ...).
        //
        // The platform's dialog and the browser's have no Settings button, so
        // there a bitmap type's settings - with the preview, when opts has the
        // picture (SetPicturePixels) - open after the name was given
        // (AskSaveSettings). Cancel in them cancels the save: `onResult` gets
        // Cancel, and the path that was chosen, for a caller that says which
        // file was not written.
        static void SaveFileDialog(const FileDialogOptions& opts,
                                   std::function<void(DialogResult, const std::string&,
                                                      const FileSaveImageSize& size)> onResult);
        // That step alone, for a program that asks for the name its own way:
        // the save settings of `path`'s type for the picture in `opts`
        // (SetImageSize / SetDrawingSize, SetPicturePixels), over opts'
        // parent window. `onDone` gets OK and the size chosen, or Cancel. OK
        // at once, with the picture's own size, when there is nothing to ask:
        // opts has no picture size, `path` is not a bitmap type this build
        // writes, or saveSettingsButton is off.
        static void AskSaveSettings(const FileDialogOptions& opts, const std::string& path,
                                    std::function<void(DialogResult, const FileSaveImageSize& size)> onDone);

        static void SelectFolderDialog(const FileDialogOptions& opts,
                                       std::function<void(DialogResult, const std::string&)> onResult);

        // ===== OS RECENT FILES INTEGRATION =====
        // Registers the path with the platform shell's recent-documents list
        // (Windows SHAddToRecentDocs, macOS NSDocumentController, Linux GtkRecentManager).
        // Implemented per platform in OS/<platform>/UltraCanvas*FileLoader.cpp.
        static void NotifyRecentFile(const std::string& filePath);

        // The other direction: what that list holds - the files this person
        // used lately in ANY program, newest first. It is what a file
        // manager's "Recent" shows, and what an application's own history
        // cannot know: a document saved from a word processor, a download, a
        // picture a messenger wrote.
        //   Windows  the shortcuts of the Recent folder (FOLDERID_Recent),
        //            which Explorer's Home > Recent is drawn from. The shell
        //            adds a file there whenever a program opens or saves it
        //            through the system's file dialog, or says so itself
        //            (SHAddToRecentDocs) - and the folders opened in
        //            Explorer, which come back with isDirectory set.
        //   Linux    the freedesktop list, recently-used.xbel under
        //            $XDG_DATA_HOME, which GTK, Qt / KDE and the desktop's
        //            file manager all write.
        //   macOS    Spotlight's "last used" date of the last 90 days - the
        //            query behind Finder's Recents. Applications are files
        //            there, and are listed as they were started.
        //   Android, iOS, the browser: nothing; the list is empty.
        // `maxItems` caps the answer (0 = all the platform has).
        //
        // An entry is what the list says, not what the disk holds: its file
        // may have been moved, deleted or sit on a share that is gone - the
        // caller checks before it shows one, and does that off the UI
        // thread as well, since a share that is gone answers slowly.
        //
        // Blocking: a folder of a few hundred shortcuts is read, or a file
        // parsed, or Spotlight asked. Call it off the UI thread; it uses
        // nothing of the window system and is safe on a worker. On Windows
        // the first call reads every shortcut and a later one only those
        // written since, so a program that shows the list keeps it current
        // by asking again in the background.
        static std::vector<SystemRecentFile> ListSystemRecentFiles(size_t maxItems = 0);

        // ===== TYPED OBJECT LOADERS =====
        static void OpenImage(const FileDialogOptions& opts,
                              std::function<void(const FileLoadResult&, std::shared_ptr<UCImage>)> onResult);

        // Opens the native file dialog and decodes the chosen file into a UCAudio
        // PCM buffer (WAV/MP3/FLAC/Vorbis, via the active audio backend). If the
        // caller supplies no filters, a sensible set of audio filters is added.
        // On cancel, onResult fires with dialogResult == Cancel and a null audio;
        // on decode failure, loadError is populated and the audio is null/invalid.
        static void OpenAudio(const FileDialogOptions& opts,
                              std::function<void(const FileLoadResult&, std::shared_ptr<UCAudio>)> onResult);

        // ----- audio saved -----
        // `audio` written to `path` in the format its extension names: every
        // audio type this build encodes - WAV always, MP3 / FLAC / Ogg Vorbis
        // / Opus with their encoders, and any a codec plugin registered
        // (RegisterMediaCodec). A Save dialog offers exactly these with
        // AddSaveTypes(opts, MediaFormatCategory::Audio). False, with
        // `outError`, when nothing encodes that extension or the write fails.
        static bool SaveAudio(const UCAudio& audio, const std::string& path, std::string& outError);
        // A recording saved in another audio format: `sourcePath` decoded
        // and written to `targetPath` with SaveAudio. The same extension is
        // the same format, so that file is copied as it is - never decoded
        // and encoded again, which would only lose quality. An application's
        // Save as / Export of a recording is this call.
        static bool ConvertAudioFile(const std::string& sourcePath, const std::string& targetPath,
                                     std::string& outError);

        // ----- video saved -----
        // A video saved in another type: `sourcePath` decoded and written to
        // `targetPath` in the container its extension names, picture and
        // sound encoded again, by the converter that type's video
        // registration carries (MediaCodecRegistration::convertVideo). The
        // core has no video encoder of its own: a module that has one
        // registers it at start-up - VideoFX's is
        // VideoFX_RegisterWithFileLoader() (VideoFXUltraCanvasFormats.h).
        // Without one only the same type is written. The same extension is
        // the same type, so that file is copied as it is - never decoded and
        // encoded again, which would only lose quality.
        //
        // Slow - seconds to minutes for a film - so call it off the UI thread
        // and show `progress`: it is called on the calling thread with 0..1,
        // and returning false stops the conversion. The file is written beside
        // `targetPath` and moved there when complete, so a failed or stopped
        // conversion leaves no half a file, and keeps the one it was to
        // replace. False, with `outError`, when no converter writes the type,
        // the conversion fails or it was stopped (`outError` "Stopped").
        static bool ConvertVideoFile(const std::string& sourcePath, const std::string& targetPath,
                                     std::string& outError,
                                     const std::function<bool(double fraction)>& progress = nullptr);
        // Whether ConvertVideoFile writes this type from another video
        // (`extensionOrPath`: "webm", ".MKV" or a whole path): a video
        // registration carries a converter for it.
        static bool CanConvertVideoTo(const std::string& extensionOrPath);
        // Every type it writes so (lowercase, undotted, aliases too); empty
        // when no converter is registered - a video then has no Save as.
        static std::vector<std::string> GetVideoSaveExtensions();
        // The Save dialog's file types for a video: every type
        // ConvertVideoFile writes, each under its name, the one the proposed
        // name ends in first. Nothing when no converter is registered. (Not
        // AddSaveTypes(opts, Video): that lists every container this build
        // writes, a camera recording's too, which need not be one a file can
        // be converted to.)
        static void AddVideoSaveTypes(FileDialogOptions& opts);

        // ----- a damaged video repaired -----
        // A copy of `sourcePath` written to `targetPath` that plays where the
        // original does not, in the same type. Two repairs, the first that
        // applies: a movie header (an MP4's moov) that is in the file but out
        // of reach behind a box of the wrong size is reached by correcting
        // that size (RepairVideoFileStructure - plain file I/O, any build);
        // otherwise, where the file still has its movie header, every packet
        // that can be read is copied into a new file and the index written
        // afresh, by the rewrapper the type's video registration carries
        // (MediaCodecRegistration::rewrapVideo - VideoFX's, on FFmpeg; it
        // keeps what arrived of a file cut short). Neither decodes or encodes
        // a frame. A file with no movie header at all cannot be repaired
        // either way: `outError` then says why (DescribeVideoFileDamage).
        //
        // Slow for a large file: call it off the UI thread. `progress` (0..1)
        // is called on the calling thread and returning false stops it
        // (`outError` "Stopped"). Written beside `targetPath` and moved there
        // when complete, so a failed repair leaves no half a file. The target
        // must not be the source.
        static bool RepairVideoFile(const std::string& sourcePath, const std::string& targetPath,
                                    std::string& outError,
                                    const std::function<bool(double fraction)>& progress = nullptr);
        // Whether RepairVideoFile has anything to work from for this file:
        // its movie header is out of reach, or it is there and this build
        // registers a rewrapper for the type. Reads the file's headers.
        static bool CanRepairVideoFile(const std::string& path);

        // Opens the native file dialog and parses the chosen word-processing
        // document into a UCRichDocument (see Plugins/Documents/Word). Formats:
        // .odt and .docx are fully parsed, and a legacy Word 97-2003 .doc is
        // read by the DOC reader (read-only: it is saved as .docx or .odt);
        // detection is signature-based, so renamed files still load. A .doc
        // the reader cannot make sense of fails with a loadError that
        // asks for it to be saved as .docx or .odt. .tex is imported by the LaTeX document
        // reader (article subset, formulas kept for the math engine);
        // a PowerPoint deck (.pptx, .pptm, .ppsx, .ppsm, .potx, .potm, and
        // the 97-2003 .ppt, .pps, .pot) and an OpenDocument presentation
        // (.odp, .otp, .fodp) read as an outline of their slides
        // (UltraCanvasPresentationPptx.h, UltraCanvasPresentationPpt.h,
        // UltraCanvasPresentationOdp.h);
        // .md/.markdown parse as Markdown; anything
        // else readable as text becomes plain paragraphs. A password-protected .docx asks for
        // its password first (RequestDocumentPassword); cancelling that
        // reports Cancel, like the file dialog. If the caller supplies no filters,
        // AddTextDocumentLoadTypes' are offered. On cancel, onResult fires
        // with dialogResult == Cancel and a null document; on parse failure,
        // loadError is populated and the document is null.
        static void OpenTextDocument(const FileDialogOptions& opts,
                                     std::function<void(const FileLoadResult&, std::shared_ptr<UCRichDocument>)> onResult);

        // Dialog-free core of OpenTextDocument: parses filePath into a
        // UCRichDocument. Returns null and fills outError on failure.
        // `password` opens a password-protected .docx (UCWordDocumentIO::Load)
        // or .pptx.
        static std::shared_ptr<UCRichDocument> LoadTextDocument(const std::string& filePath,
                                                                std::string& outError,
                                                                const std::string& password = std::string());

        // ===== PASSWORD-PROTECTED DOCUMENTS =====
        // Asks for the password of a password-protected Office file - an
        // .xlsx, .docx or .pptx saved with "Encrypt with Password"
        // (UltraCanvasOfficeEncryption.h) - and checks it before calling
        // back, asking again with "The password is not correct" after a
        // wrong one. onResult(true, password) once it is right, then load
        // with it (UltraCanvasSpreadsheet::LoadFromFile, LoadTextDocument);
        // onResult(false, "") when the user cancels. A file that needs no
        // password - not encrypted, or encrypted in a way the loader will
        // refuse with its own message - calls back at once with (true, "").
        static void RequestDocumentPassword(const std::string& filePath,
                                            UltraCanvasWindowBase* parent,
                                            std::function<void(bool proceed, const std::string& password)> onResult);
        // Asks for a new password to save a file with: typed twice, and
        // asked again when the two differ. onResult(true, password) once
        // they match; onResult(false, "") on cancel. An empty password is
        // asked again too - leave the file unprotected by not calling this.
        // Pass the password to the writer: SaveTextDocument,
        // UltraCanvasSpreadsheet::SaveToFile.
        static void RequestNewDocumentPassword(UltraCanvasWindowBase* parent,
                                               std::function<void(bool proceed, const std::string& password)> onResult);
        // The Open dialog's file types for a text document: one "Documents"
        // filter with every type LoadTextDocument reads (ODT, DOCX, DOC,
        // LaTeX, Markdown, plain text), then each under its name.
        // OpenTextDocument offers these when it is given no filters.
        static void AddTextDocumentLoadTypes(FileDialogOptions& opts);
        // Writes `document` as the type its path names: .odt, .docx, or a
        // deck - PowerPoint (.pptx and kin) or OpenDocument (.odp, .otp,
        // .fodp) - laid out from it, a slide per first-level heading
        // (PptxPresentationFromRichDocument). `password` saves a
        // password-protected .docx or .pptx; an .odt or .odp with a password
        // is refused, not saved unprotected.
        static bool SaveTextDocument(const UCRichDocument& document, const std::string& filePath,
                                     std::string& outError,
                                     const std::string& password = std::string());
        // Reads a deck into UltraCanvasPresentationPptx.h's model, the reader
        // chosen by the file's content: a PowerPoint 97-2003 compound file
        // (.ppt, .pps, .pot: UltraCanvasPresentationPpt.h), an OpenDocument
        // presentation (.odp, .otp, .fodp: UltraCanvasPresentationOdp.h), else
        // a PowerPoint package (.pptx and kin). `password` opens a protected
        // .pptx or .odp; `withPictures` keeps the pictures' bytes, for drawing
        // and saving the slides. False with a reason in outError.
        static bool LoadPresentation(const std::string& filePath, PptxPresentation& deck, std::string& outError,
                                     const std::string& password = std::string(), bool withPictures = false);
        // Writes a deck (UltraCanvasPresentationPptx.h's model: one read,
        // changed, or built) as the kind its path names - PowerPoint .pptx,
        // .potx, .ppsx (and .pptm / .potm / .ppsm, without macros), or
        // OpenDocument .odp, .otp, .fodp. `password` saves a PowerPoint file
        // encrypted; an OpenDocument one with a password is refused. Any other
        // extension is refused.
        static bool SavePresentation(const PptxPresentation& deck, const std::string& filePath,
                                     std::string& outError,
                                     const std::string& password = std::string());
        // The Save dialog's file types for SaveTextDocument, each under its
        // name, ODT first. The templates (.ott, .dotx, .potx, .otp) are left
        // to AddOfficeTemplateSaveTypes.
        static void AddTextDocumentSaveTypes(FileDialogOptions& opts);

        // ===== OFFICE DOCUMENTS =====
        // Which kind of office file a path is - what an office suite opens it
        // as: a word-processing document (.odt, .docx, .doc, .md, .tex ...), a
        // spreadsheet (.ods, .xlsx, .xls, .csv, .tsv), or a presentation
        // (.pptx and kin, .odp and kin, .ppt and kin) - each with its
        // templates (.ott, .dotx, .dotm; .ots, .xltx, .xltm; .potx, .potm,
        // .otp, .pot). The extension decides; a file without a known one is
        // looked into: an OpenDocument package by its mimetype entry, an
        // Office Open XML package by its main part (word/, xl/, ppt/), a
        // compound file holding a "PowerPoint Document" stream as a
        // presentation. Unknown for anything else. Reads nothing beyond a
        // ZIP's directory and its mimetype entry, or a compound file's
        // directory.
        enum class OfficeDocumentKind { Unknown, Document, Spreadsheet, Presentation };
        static OfficeDocumentKind DetectOfficeDocumentKind(const std::string& filePath);
        // The Open dialog's types for an office suite: one filter with every
        // type of the three kinds, then one filter per kind (Documents,
        // Spreadsheets, Presentations) - decks are not offered among the
        // documents here, as AddTextDocumentLoadTypes offers them (an
        // outline), but as presentations.
        static void AddOfficeDocumentLoadTypes(FileDialogOptions& opts);
        // The Open dialog's types for a deck: one "Presentations" filter with
        // every type LoadPresentation reads (.pptx and kin, .odp and kin,
        // PowerPoint 97-2003 .ppt / .pps / .pot, the templates among them),
        // then each under its name.
        static void AddPresentationLoadTypes(FileDialogOptions& opts);
        // The Save dialog's types for a deck: every type SavePresentation
        // writes, each under its name, PowerPoint first - but the templates,
        // which AddOfficeTemplateSaveTypes offers.
        static void AddPresentationSaveTypes(FileDialogOptions& opts);
        // The Save dialog's types for a workbook: every type
        // UltraCanvasSpreadsheet::SaveToFile writes (.ods, .xlsx, .csv, .tsv),
        // each under its name - but the templates.
        static void AddSpreadsheetSaveTypes(FileDialogOptions& opts);

        // ===== OFFICE TEMPLATES =====
        // A template is the same package as its kind's document under the
        // template's media type: OpenDocument .ott / .ots / .otp, Office Open
        // XML .dotx / .xltx / .potx (and the macro-enabled .dotm / .xltm /
        // .potm, read), and PowerPoint 97-2003's .pot (read). The readers take them as documents, the writers
        // write them as templates by the extension (SaveTextDocument,
        // UltraCanvasSpreadsheet::SaveToFile, SavePresentation). An
        // application opening one starts a new, untitled document from it;
        // saving that asks for a name, so the template is never written over.
        //
        // True for a template: by its extension, or, for a file without a
        // known office extension, by its package (an OpenDocument
        // "...-template" mimetype, an Office Open XML template content type).
        static bool IsOfficeTemplate(const std::string& filePath);
        // True for a template's extension (or a path's), any case; reads nothing.
        static bool IsOfficeTemplateExtension(const std::string& extensionOrPath);
        // The Save dialog's types for "Save as template": the template types
        // of `kind` this build writes, each under its name - .ott and .dotx,
        // .ots and .xltx, or .potx and .otp.
        static void AddOfficeTemplateSaveTypes(FileDialogOptions& opts, OfficeDocumentKind kind);

        // ===== VECTOR DOCUMENTS =====
        // Editable drawings: SVG, XAR, EMF, WMF, DXF, DWG, AI ... read into
        // the shared VectorStorage::VectorDocument model and written back from
        // it, by the Vector plugin's converters - the same readers the media
        // viewer and the Filer preview with. (UCImage also opens .svg, through
        // librsvg, but as pixels: fine to look at, nothing to edit.)
        // Needs RegisterVectorFormatsPlugin() at start-up; without it every
        // call reports that no reader or writer is installed.
        //
        // `notes`, when given, receives what the reader or writer could not
        // carry over ("CSS stylesheets are not supported", "blend flattened").
        static std::shared_ptr<VectorStorage::VectorDocument> LoadVectorDocument(
                const std::string& filePath, std::string& outError,
                std::vector<std::string>* notes = nullptr);
        static bool SaveVectorDocument(const VectorStorage::VectorDocument& document,
                                       const std::string& filePath, std::string& outError,
                                       std::vector<std::string>* notes = nullptr);
        // Lowercase, undotted, sorted: ready for FileDialogOptions::AddFilter.
        static std::vector<std::string> GetVectorLoadExtensions();
        static std::vector<std::string> GetVectorSaveExtensions();
        // True when LoadVectorDocument reads this extension (or path; a path
        // also lets a content-decided format such as a DWG .bak claim it).
        static bool CanLoadVectorDocument(const std::string& extensionOrPath);

        // ----- a drawing with pages -----
        // For a drawing program that keeps pages (ArtCreator's page
        // manager): every page of a file, each its own document on its own
        // page format, in order. XAR reads a page per spread and PDF a page
        // per page; a word-processing document (.odt, .docx, .doc and their
        // templates) is laid out as it prints and each printed page read
        // back as a drawing - its text as text objects where the page put
        // them, its pictures and lines as objects (a PDF reader is needed:
        // MuPDF builds). Every other drawing is its one page. Empty, with
        // outError, when nothing could be read.
        static std::vector<std::shared_ptr<VectorStorage::VectorDocument>> LoadVectorPages(
                const std::string& filePath, std::string& outError,
                std::vector<std::string>* notes = nullptr);
        // Writes every page in a format that keeps pages (XAR, PDF:
        // CanSaveVectorPages); a single page also in any other vector
        // format, or a bitmap at its pixel size. More than one page in a
        // format without pages is refused, with outError saying so: the
        // caller saves the page it means with SaveVectorDocument.
        static bool SaveVectorPages(const std::vector<const VectorStorage::VectorDocument*>& pages,
                                    const std::string& filePath, std::string& outError,
                                    std::vector<std::string>* notes = nullptr);
        // GetVectorLoadExtensions() and the word-processing documents
        // LoadVectorPages lays out, when this build reads them; sorted.
        static std::vector<std::string> GetVectorPagesLoadExtensions();
        static bool CanLoadVectorPages(const std::string& extensionOrPath);
        // The vector formats SaveVectorPages keeps every page in, sorted.
        static std::vector<std::string> GetVectorPagesSaveExtensions();
        static bool CanSaveVectorPages(const std::string& extensionOrPath);

        // ----- a drawing saved as a bitmap -----
        // SaveVectorDocument writes a bitmap type too (CanSaveImage: PNG,
        // JPEG, WebP, AVIF, HEIC, TIFF, GIF, QOI, ICO ... - whatever this
        // build writes): the page is drawn at the size asked for - a drawing
        // has no pixel size of its own, so it is sharp at any - and written
        // with the format's save settings; a format without transparency
        // (JPEG) gets it on white. The overload without a size draws it at
        // GetVectorDocumentPixelSize. An application's Save / Export of a
        // drawing is this call and AddVectorDocumentSaveTypes, so every
        // format this build reads and writes is on offer, never a list of the
        // application's own.
        static bool SaveVectorDocument(const VectorStorage::VectorDocument& document,
                                       const std::string& filePath, const FileSaveImageSize& size,
                                       std::string& outError, std::vector<std::string>* notes = nullptr);
        // The pixel size a drawing's page starts at as a bitmap: the page
        // (its view box, else its Size) at 96 DPI - the model is in points.
        static Size2Di GetVectorDocumentPixelSize(const VectorStorage::VectorDocument& document);
        // `document` as the save settings' preview wants it (FileDialogOptions::
        // SetPicturePixels, FileSavePicture::pixels): its page drawn at the
        // size asked for, exactly as SaveVectorDocument draws it.
        static FileSavePixelSource DrawingPixels(std::shared_ptr<const VectorStorage::VectorDocument> document);
        // The same for a picture: its pixels at its own size.
        static FileSavePixelSource PicturePixels(std::shared_ptr<UCImage> picture);
        // A bitmap format this build writes (GetSupportedFormats: canSave).
        static bool CanSaveImage(const std::string& extensionOrPath);
        // A Save dialog's file types for a picture: every bitmap type this
        // build writes, each with its name, PNG first. An application's
        // Save / Export of a picture offers these - plus its own project
        // type, if it has one - never a list of its own.
        static void AddImageSaveTypes(FileDialogOptions& opts);
        // The Save dialog's file types for a drawing: every vector writer this
        // build has, then - `withBitmaps` - every bitmap type it writes, each
        // with its name, and the drawing's size (SetDrawingSize), so a bitmap
        // type's Settings offer any size. Hand SaveFileDialog's path and size
        // to the SaveVectorDocument above.
        static void AddVectorDocumentSaveTypes(FileDialogOptions& opts,
                                               const VectorStorage::VectorDocument& document,
                                               bool withBitmaps = true);

        // ===== A FILE SAVED AS A SIMILAR TYPE =====
        // Save as for a file of any kind, without the program knowing what
        // kind it is: the types it can be saved as are asked for by its path
        // and one call writes the one chosen. A viewer's Save as is these
        // two calls and SaveFileDialog:
        //     AddConversionSaveTypes(opts, source);
        //     SaveFileDialog(opts, [source](DialogResult r, const std::string& target) {
        //         std::string error;
        //         if (r == DialogResult::OK) ConvertFile(source, target, error);
        //     });
        //
        // What each kind becomes, besides its own type (the file copied as
        // it is - always offered, also where nothing else can be written):
        //   word-processing document   .odt, .docx, .pdf, .html, .md, .txt
        //     (.odt .docx .doc .tex ...)
        //   web page, text or source   the same (source code, a log, JSON as
        //     file                     a listing: their lines are kept)
        //   e-book                     the same, every chapter on a new page
        //   presentation               .pptx, .odp, .pdf, and its outline as
        //                              .html, .md, .txt
        //   PDF                        .txt - the words in it (ExtractText)
        //   spreadsheet                .ods, .xlsx, .csv, .tsv, .pdf (the last
        //                              three hold one sheet: the active one)
        //   3D model                   every model type this build writes:
        //                              .stl, and with the Models plugin .obj,
        //                              .ply, .3ds, .step, .dae, .x3d ...
        //   picture                    every bitmap type (CanSaveImage)
        //   layered image (.ucd ...)   the layered types, and every bitmap
        //                              type, flattened
        //   drawing                    every vector and every bitmap type
        //   sound / video              every type ConvertAudioFile /
        //                              ConvertVideoFile writes
        //   anything else (a font, an  its own type only
        //     e-mail message ...)
        // A Markdown or plain text file holds no pictures, so a document's
        // are left out there, and what a type cannot hold is dropped.
        //
        // Lowercase, undotted, the file's own type first. Goes by the name;
        // only a .ucd (whose header says what it holds) and a file of a type
        // this build does not know (is it text?) are looked into.
        static std::vector<std::string> GetConversionExtensions(const std::string& sourcePath);
        // Whether ConvertFile writes `targetExtensionOrPath` from this file.
        static bool CanConvertFile(const std::string& sourcePath, const std::string& targetExtensionOrPath);
        // GetConversionExtensions as a Save dialog's file types, each under
        // its name, the file's own type first.
        static void AddConversionSaveTypes(FileDialogOptions& opts, const std::string& sourcePath);
        // `sourcePath` read and written to `targetPath` as the type its name
        // ends in. The same type is the file copied byte for byte. Written
        // beside the target and moved there when complete, except where a
        // format's own writer writes the file itself. False, with `outError`,
        // when the type is not one of GetConversionExtensions, the source
        // cannot be read or the target cannot be written.
        //
        // `password` opens a protected source (a .docx, .odt, .pptx, .odp,
        // .xlsx, .ods, .pdf or .ucd). A target that can carry a password
        // (CanSaveWithPassword) is written with the same one; any other is
        // written WITHOUT protection, so a program asks before it does that.
        //
        // On the UI thread, but for a sound or a video, which may also be
        // converted on a thread of its own (a long film takes minutes: use
        // ConvertVideoFile, which reports its progress).
        static bool ConvertFile(const std::string& sourcePath, const std::string& targetPath,
                                std::string& outError, const std::string& password = std::string());
        // Whether a file of this type can be saved with a password by the
        // calls here: .docx, .xlsx, .pptx and their kin, and .ucd.
        static bool CanSaveWithPassword(const std::string& extensionOrPath);
        // A workbook as it is in `workbook` - its unsaved edits included -
        // written as any type AddConversionSaveTypes offers a spreadsheet:
        // what SaveToFile writes, and .pdf (the active sheet, cut into pages
        // by its print settings). `password` protects an .xlsx or .xltx; any
        // other type with one is refused.
        static bool SaveSpreadsheet(UltraCanvasSpreadsheet& workbook, const std::string& filePath,
                                    std::string& outError, const std::string& password = std::string());

        // ===== ANY FILE AS A PICTURE =====
        // For a place that shows one picture - a desktop's background, a
        // slide's backdrop, a card, a cover: whatever file the person picks
        // that can be looked at, made into pixels of exactly the size the
        // place needs. A photo is scaled as it is decoded, a drawing drawn
        // and a 3D model rendered at that size, so all are as sharp as the
        // screen; a layered image is flattened. An application offers
        // AddPictureLoadTypes in its Open dialog and shows what LoadPicture
        // gives - never a list of types of its own, and not
        // {MediaFormatCategory::Bitmap} alone, which leaves the drawings and
        // the models out.
        //
        //     FileDialogOptions open;
        //     UltraCanvasFileLoader::AddPictureLoadTypes(open);
        //     ...
        //     FilePictureRequest place;
        //     place.width = 1920; place.height = 1080; place.scale = window->GetDeviceScale();
        //     place.background = Colors::White;
        //     auto picture = UltraCanvasFileLoader::LoadPicture(path, place, error);
        //     if (picture) imageElement->LoadFromPixmap(picture);
        //
        // Drawings and 3D models come from the format plugins, as they do for
        // the rest of FileLoader: an application that links none reads only
        // SVG, STL and what libvips draws (UltraCanvasAllFormats links all).

        // What `extensionOrPath` is as a picture: Bitmap, LayeredImage,
        // Vector (a drawing; a PDF, by its first page) or Model3D. nullopt:
        // nothing this build shows as one. Decided by the type; a path that
        // exists is looked into where the type leaves it open (a .ucd).
        static std::optional<MediaFormatCategory> GetPictureCategory(const std::string& extensionOrPath);
        static bool CanLoadPicture(const std::string& extensionOrPath);
        // Every extension LoadPicture reads in this build, undotted.
        static std::vector<std::string> GetPictureLoadExtensions();
        // The Open dialog's types for it: all of them in one filter, then the
        // pictures, the drawings and the 3D models by themselves.
        static void AddPictureLoadTypes(FileDialogOptions& opts);
        // The file as pixels for `request`; null with `outError` when it
        // cannot be read. Thread-safe: call it on a worker thread, since a
        // large model or a drawing of many thousand paths takes seconds. What
        // took a drawing or a rendering is kept in the thumbnail cache on
        // disk, so the same file is there at once the next time, until it
        // changes. An animation is its first frame here; to play it, load the
        // file into an UltraCanvasImageElement.
        static std::shared_ptr<UCPixmap> LoadPicture(const std::string& path, const FilePictureRequest& request,
                                                     std::string& outError);
        // The same for a picture that leaves the program as a file - put in a
        // mail, on a website, in a post, sent to a model - whose receiver
        // shows a few types only. The dialog still offers every type
        // (AddPictureLoadTypes); a file of a type the receiver takes goes
        // through byte for byte (an animated GIF stays one), and any other is
        // converted: PNG where that is small or something is transparent,
        // else JPEG.
        //
        //     FilePictureFormats mail;
        //     mail.types = {"png", "jpg", "gif"};
        //     FilePictureFile picture;
        //     if (UltraCanvasFileLoader::LoadPictureAs(path, mail, picture, error))
        //         edit->InsertInlineImageFromMemory(picture.name, picture.mimeType, picture.bytes);
        //
        // What a file is, its bytes say, not its name: a HEIC called
        // photo.jpg is converted. False with `outError` when the file cannot
        // be read as a picture. Thread-safe, and as slow as LoadPicture.
        static bool LoadPictureAs(const std::string& path, const FilePictureFormats& formats,
                                  FilePictureFile& outPicture, std::string& outError);
        // Runs `load` - a LoadPicture, a LoadPictureAs - on a worker thread,
        // then `loaded` on the UI thread, so that the window goes on working
        // meanwhile. The caller may be gone by then: capture a weak_ptr and
        // look at it first. Without threads (a single-threaded web page) or
        // without a running application both run here and now.
        static void LoadInBackground(std::function<void()> load, std::function<void()> loaded);

        // ===== TEXT FROM A FILE =====
        // The words in a file, as plain text a person can paste: a word
        // processor document or a deck (LoadTextDocument, then its plain
        // text), a PDF (the text of every page; a scanned PDF without any is
        // read by text recognition, page by page), a spreadsheet (every sheet,
        // tab-separated, each under its name when there are several), a text
        // or code file (as it is), a picture (text recognition) and a sound or
        // a video (speech to text).
        //
        // Text recognition and speech to text are not part of the core: a
        // plugin or the application installs them. The OCR plugin's
        // RegisterOCRTextRecognition() installs Tesseract
        // (UltraCanvasOCRPlugin.h); an application with a speech-to-text
        // engine (UltraAI's ISpeechToText, a local one) installs it with
        // SetSpeechTranscriber. Without them a picture, a scanned PDF and a
        // recording have no text to give, and CanExtractText says so first.
        //
        // ExtractText takes as long as the file needs - recognition and
        // transcription can take seconds - so call it off the UI thread
        // (std::async) and show the result when it is done. It holds no lock
        // while it reads, and both hooks are called on the thread that called
        // ExtractText, so they must be callable from any thread.
        enum class TextExtractionMethod {
            NoText,          // no words to read in this type of file
            PlainText,       // a text or code file, as it is
            Document,        // a word processor document or a deck
            PDF,             // the PDF's own text (recognition for a scanned one)
            Spreadsheet,     // every sheet, tab-separated
            Recognition,     // a picture: text recognition (OCR)
            Transcription    // a sound or a video: speech to text
        };
        struct TextExtractionResult {
            std::string text;
            TextExtractionMethod method = TextExtractionMethod::NoText;
            std::string error;      // why there is no text; empty when it was read
            bool Ok() const { return error.empty(); }
        };
        // A picture for the text recognizer: a file, or (path empty) pixels -
        // a scanned PDF's page, 1, 3 or 4 bytes per pixel.
        struct TextRecognitionImage {
            std::string path;
            const uint8_t* pixels = nullptr;
            int width = 0;
            int height = 0;
            int bytesPerPixel = 0;
            int bytesPerLine = 0;
        };
        // Both hooks give the text and true, or false and why not in `error`.
        // Text that is empty is no error: the picture holds none.
        using ImageTextRecognizer =
                std::function<bool(const TextRecognitionImage& image, std::string& text, std::string& error)>;
        using SpeechTranscriber =
                std::function<bool(const std::string& path, std::string& text, std::string& error)>;
        // Installs (or, with nullptr, removes) the hook.
        static void SetImageTextRecognizer(ImageTextRecognizer recognizer);
        // The recognizer installed now (empty when none): one installed
        // after it can keep it as its fallback - UltraAI's
        // (RegisterUltraAITextRecognition) hands a picture to Tesseract when
        // no AI provider reads text.
        static ImageTextRecognizer GetImageTextRecognizer();
        // ... and the speech transcriber installed now, for the same use:
        // UltraAI's (RegisterUltraAISpeechTranscription) keeps it as its
        // fallback when no UltraAI provider transcribes.
        static SpeechTranscriber GetSpeechTranscriber();
        static void SetSpeechTranscriber(SpeechTranscriber transcriber);
        static bool HasImageTextRecognizer();
        static bool HasSpeechTranscriber();

        // How `filePath` would be read, by its type (its extension, or for a
        // file of an unknown type whether it reads as UTF-8 text), whether or
        // not this build can: a picture is Recognition with or without a
        // recognizer installed.
        static TextExtractionMethod GetTextExtractionMethod(const std::string& filePath);
        // ... and whether it can: Recognition needs the recognizer,
        // Transcription the transcriber, a PDF the PDF engine; NoText never.
        static bool CanExtractText(const std::string& filePath);
        // Reads the text (see above). `password` opens a password-protected
        // .docx, .pptx, .xlsx or PDF. A file with no words in it gives an
        // empty text and no error.
        static TextExtractionResult ExtractText(const std::string& filePath,
                                                const std::string& password = std::string());
        // Why CanExtractText is false, in a sentence for the user ("Speech to
        // text is not available ..."); "" when it is true.
        static std::string WhyNoTextExtraction(const std::string& filePath);

        // ===== SUPPORTED FORMAT INVENTORY =====
        // Runtime snapshot of every file format this build can load and/or
        // save, per media category, including the library or plugin providing
        // each (see UltraCanvasSupportedFormats.h). The extension lists are
        // ready to feed into FileDialogOptions::AddFilter.
        static std::vector<MediaFormatInfo> GetSupportedFormats();
        static std::vector<MediaFormatInfo> GetSupportedFormats(MediaFormatCategory category);
        static std::vector<std::string> GetSupportedLoadExtensions(MediaFormatCategory category);
        static std::vector<std::string> GetSupportedSaveExtensions(MediaFormatCategory category);

        // ----- the inventory as an Open or Save dialog's file types -----
        // What an application's dialogs offer, so every type this build reads
        // or writes is on offer and nothing it cannot - never a list of the
        // application's own. (A codec an application brings itself joins
        // these lists once it is registered: RegisterMediaCodec.)
        //
        // One Open filter, `label`, holding every extension this build reads
        // in `categories` (aliases too), e.g. "Video, pictures and sound"
        // for {Video, Bitmap, Audio}. Adds nothing when it reads none.
        static void AddLoadTypes(FileDialogOptions& opts, const std::string& label,
                                 std::initializer_list<MediaFormatCategory> categories);
        // One Save filter for each format of `category` this build writes,
        // under its name. AddImageSaveTypes is this for Bitmap. Like every
        // Save-type call here, it puts the type the proposed name
        // (SetDefaultFileName, set first) ends in first: the dialog starts
        // on the first type.
        static void AddSaveTypes(FileDialogOptions& opts, MediaFormatCategory category);

        // ===== SAVE SETTINGS =====
        // What each format's writer can be told (JPEG quality, PNG
        // compression, TIFF codec ...) and what the user chose, per format,
        // shared by every application and remembered between runs - see
        // UltraCanvasFileSaveSettings.h. `extensionOrPath` is "jpg", ".JPG",
        // "photo.jpeg" or a whole path: whichever of the format's extensions
        // it ends in.
        //
        // The formats: the bitmap formats the image writer takes options for
        // are built in; a plugin or an application adds its own (or replaces
        // a built-in one: same first extension) with RegisterSaveFormat.
        static void RegisterSaveFormat(const FileSaveFormat& format);
        static std::vector<FileSaveFormat> GetSaveFormats();
        // The format `extensionOrPath` is saved as, when it has settings.
        static bool FindSaveFormat(const std::string& extensionOrPath, FileSaveFormat& out);
        static bool HasSaveSettings(const std::string& extensionOrPath);

        // The values: every setting of the format, the user's where they set
        // it and the default elsewhere. Empty (no format) for a type without
        // settings.
        static FileSaveSettings GetSaveSettings(const std::string& extensionOrPath);
        // Whether the user has set any of the format's settings. Until then a
        // writer that has defaults of its own keeps them.
        static bool HasStoredSaveSettings(const std::string& extensionOrPath);
        // Remembers `settings` for the format they name (FileSaveSettings::
        // format, or any of its extensions): every value is normalized to
        // what its setting can hold, and a key the format does not have is
        // dropped. False when there is no such format or the file could not
        // be written.
        static bool SetSaveSettings(const FileSaveSettings& settings);
        // Forgets what the user set for the format: back to its defaults.
        static bool ResetSaveSettings(const std::string& extensionOrPath);

        // A dialog with the format's settings - a checkbox, a slider or a
        // list per setting - which stores them on OK. `onClosed` gets OK or
        // Cancel. Does nothing but call `onClosed` with Cancel for a type
        // without settings. The framework Save dialog's Settings button opens
        // this for the type being saved.
        static void ShowSaveSettingsDialog(const std::string& extensionOrPath,
                                           UltraCanvasWindowBase* parent = nullptr,
                                           std::function<void(DialogResult)> onClosed = nullptr);
        // The same for a picture of `pictureWidth` x `pictureHeight` pixels:
        // a bitmap format's dialog starts with a Size row (width x height,
        // Keep proportions), opened on `size` (IsOriginal: the picture's own),
        // so it is offered even for a bitmap format without settings. The
        // size is not stored with the settings: `onClosed` hands it back, as
        // IsOriginal() when it is the picture's own.
        static void ShowSaveSettingsDialog(const std::string& extensionOrPath,
                                           int pictureWidth, int pictureHeight,
                                           const FileSaveImageSize& size,
                                           UltraCanvasWindowBase* parent,
                                           std::function<void(DialogResult,
                                                              const FileSaveImageSize&)> onClosed);
        // The same for a picture that may be a drawing (FileSavePicture::
        // drawing): its Size row opens on the size it is drawn at and says
        // that a drawing is drawn sharp at whatever size is set. A picture
        // without a size (FileSavePicture()) gives the settings alone.
        // `fontSize` draws the dialog - captions, controls, buttons - at the
        // type size of the window it is opened from (a settings window's
        // SettingsPageKit::TextFontSize(), the theme's body size; the
        // framework Save dialog passes its own), with its rows and columns
        // scaled to match; 0 is the theme's body size, which its fields and
        // lists follow anyway.
        static void ShowSaveSettingsDialog(const std::string& extensionOrPath,
                                           const FileSavePicture& picture,
                                           const FileSaveImageSize& size,
                                           UltraCanvasWindowBase* parent,
                                           std::function<void(DialogResult,
                                                              const FileSaveImageSize&)> onClosed,
                                           float fontSize = 0.0f);

        // The image writer's options (UCImageRaster::Save, ExportVImage) for
        // `path`: its format from the extension, and that format's save
        // settings. False when the image writer does not write that
        // extension; `out` is then untouched. UCRasterDocument::SaveToFile
        // uses this when the user has stored settings for the format.
        static bool GetImageExportOptions(const std::string& path,
                                          UCImageSave::ImageExportOptions& out);
        // ... written at `size` (targetWidth / targetHeight) unless it is the
        // picture's own.
        static bool GetImageExportOptions(const std::string& path, const FileSaveImageSize& size,
                                          UCImageSave::ImageExportOptions& out);
        // ... from `settings` rather than the stored ones: what a dialog that
        // is still open would write.
        static bool GetImageExportOptions(const std::string& path, const FileSaveSettings& settings,
                                          UCImageSave::ImageExportOptions& out);
        // The other way: stores the options of `options.format` (its quality,
        // compression, colour depth ... and transparency) as that format's
        // save settings, as a dialog that edits ImageExportOptions does on
        // Save (UltraCanvasImageExportDialog). The size is not stored. False
        // for a format without settings, or when they could not be written.
        static bool SetImageExportOptions(const UCImageSave::ImageExportOptions& options);

        // ===== PICTURES READ UPRIGHT =====
        // A camera or phone stores a photo as its sensor read it, and its
        // EXIF orientation (2 to 8) says how to turn it to look right. Every
        // picture this build reads is turned upright by it, as a viewer
        // shows it:
        //  - UCImage: its size (GetWidth / GetHeight), its pixmaps, its pixels
        //    (GetVImage, and so Save and the media viewer's adjustments);
        //  - a picture opened as a raster document (UCRasterDocument::LoadFromFile);
        //  - the readers that recognise or trace what a picture shows: OCR,
        //    the QR code reader, the vectorizer.
        // The tag goes with the turn, so a picture saved again is upright and
        // carries no turn of its own; the rest of its metadata stays.
        //
        // SetReadImagesUpright(false) reads pictures as they are stored, for
        // a program that shows or applies the tag itself. It holds for the
        // pictures read after it: UCImage keeps those it has already read.
        // What a file says about itself is always as stored:
        // PixelFX::PFXImage::FromFile (the media viewer's metadata, with its
        // Orientation row) and PixelFX::ExtractImageInfo.
        static void SetReadImagesUpright(bool upright);
        static bool GetReadImagesUpright();
#ifdef HAS_LIBVIPS
        // A picture just decoded by libvips, as this build reads pictures:
        // turned upright by its EXIF orientation with the tag dropped, or as
        // it is when SetReadImagesUpright(false) or the orientation is 1 or
        // missing. Every reader of a picture file calls this on what it
        // decoded; a turn is lazy, so a reader that wants only the size
        // decodes nothing. `sequential`: the image was opened for sequential
        // access, which a turn cannot read (it reads out of order), so a
        // picture to be turned is decoded into memory first.
        static vips::VImage OrientDecodedImage(vips::VImage image, bool sequential = false);
#endif
    };

} // namespace UltraCanvas
