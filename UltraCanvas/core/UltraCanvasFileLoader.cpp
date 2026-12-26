// core/UltraCanvasFileLoader.cpp
// Cross-platform implementation of the file selection dialog facade.
// NotifyRecentFile is implemented per-platform in OS/<platform>/UltraCanvas*FileLoader.cpp.
// Version: 1.23.0 - in the macOS App Sandbox the file dialogs are the system's panels whatever
//                  SetUseNativeDialogs says (UseNativeFileDialogs)
// Version: 1.22.0 - SaveFileDialog: a picture's save settings after the platform's or the browser's
//                  dialog, which have no Settings button (AskSaveSettings)
// Version: 1.21.0 - DrawingPixels, PicturePixels: the picture for the save settings' preview
// Version: 1.20.0 - LoadVectorPages / SaveVectorPages and their extension lists: a drawing with
//                  pages, a word-processing document laid out as pages (MuPDF builds)
// Version: 1.19.0 - in a browser (__EMSCRIPTEN__) Open, Open multiple and Save are the browser's: its file
//                  picker, and a download of each write of the file (OS/WASM/UltraCanvasWASMFileLoader.h)
// Version: 1.18.0 - Set/GetMaxDecompressedSize (VirtualFS's in-memory limit, or one of its own
//                  without VirtualFS); LoadFile fails a file that decompresses past it
// Version: 1.17.0 - RepairVideoFile / CanRepairVideoFile: a movie header out of reach corrected in
//                  place, else the packets rewrapped by the type's registered rewrapper (VideoFX)
// Version: 1.16.0 - AddPresentationLoadTypes
// Version: 1.15.1 - LoadVectorDocument / CanLoadVectorDocument / GetVectorLoadExtensions: the formats
//                  opened for editing only (ImportableVectorExtensions - PDF) as well
// Version: 1.15.0 - LoadPresentation (.pptx, .odp, and PowerPoint 97-2003 .ppt by content);
//                  LoadTextDocument and DetectOfficeDocumentKind take a .ppt; a .pot is a template
// Version: 1.14.0 - templates: IsOfficeTemplate, IsOfficeTemplateExtension, AddOfficeTemplateSaveTypes,
//                  AddSpreadsheetSaveTypes; the Save types of documents and decks leave the templates to
//                  AddOfficeTemplateSaveTypes
// Version: 1.13.0 - DetectOfficeDocumentKind, AddOfficeDocumentLoadTypes, AddPresentationSaveTypes
// Version: 1.12.2 - SaveContent: iOS defines its own (the document picker), as Android and WASM do
// Version: 1.12.1 - RequestDocumentPassword's prompt shows a lock centred above the field
// Version: 1.12.0 - LoadTextDocument / OpenTextDocument read an OpenDocument presentation
//                  (.odp, .otp, .fodp) as an outline, like a .pptx
// Version: 1.11.0 - ConvertVideoFile, CanConvertVideoTo, GetVideoSaveExtensions, AddVideoSaveTypes
// Version: 1.10.0 - SaveAudio, ConvertAudioFile
// Version: 1.9.0 - SaveFile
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
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasAudio.h"
#include "UltraCanvasMediaCodecRegistry.h"   // SaveAudio's encoders, ConvertVideoFile's converters
#include "UltraCanvasVideoFileInfo.h"         // RepairVideoFile: what is wrong with the file
#include "UltraCanvasUtils.h"
#include "UltraCanvasConfig.h"   // GetResourcesDir: the prompt's lock icon
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"
#include "UltraCanvasOfficeEncryption.h"   // RequestDocumentPassword
#include "UltraCanvasPresentationPptx.h"    // .pptx, read as an outline
#include "UltraCanvasPresentationOdp.h"     // .odp / .otp / .fodp, the same
#include "UltraCanvasPresentationPpt.h"     // .ppt / .pps / .pot, PowerPoint 97-2003
#include "UltraCanvasCompoundFile.h"        // DetectOfficeDocumentKind: a compound file's streams
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCanvasZipPackage.h"          // DetectOfficeDocumentKind: a package's mimetype and parts
#include "UltraCanvasSpreadsheet.h"          // IsSpreadsheetTemplateExtension
#include "UltraCanvasVectorPreview.h"   // the Vector plugin's readers/writers, installed at start-up
#include "UltraCanvasVectorRaster.h"    // RasterizeVectorDocument: a drawing saved as a bitmap
#include "UltraCanvasRasterDocument.h"  // ... written through the image writer
#ifdef ULTRACANVAS_PDF_MUPDF
#include "Plugins/Documents/UltraCanvasPDF.h"   // LoadVectorPages: ImportPDFAsVectorPages
#include "UltraCanvasRichTextEdit.h"            // ... a word-processing document laid out as pages
#endif
#ifdef HAS_LIBVIPS
#include <vips/vips8>                   // OrientDecodedImage
#endif
#ifdef __EMSCRIPTEN__
#include "../OS/WASM/UltraCanvasWASMFileLoader.h"   // the file dialogs in a browser
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <exception>
#include <filesystem>
#include <map>
#include <fstream>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasFileError.h"   // FileWriteFailureReason

#ifdef ULTRACANVAS_HAS_NET
#include "UltraNet/UltraNetHttp.h"
#endif

#ifdef ULTRACANVAS_HAS_VIRTUALFS
#include <VirtualFS/VirtualFSCompression.h>
#endif

namespace UltraCanvas {

    namespace {
        bool StartsWithCaseInsensitive(const std::string& s, const std::string& prefix) {
            if (s.size() < prefix.size()) return false;
            for (std::size_t i = 0; i < prefix.size(); ++i) {
                if (std::tolower(static_cast<unsigned char>(s[i])) !=
                    std::tolower(static_cast<unsigned char>(prefix[i]))) return false;
            }
            return true;
        }

        // Transparent decompression: apps get the plain payload regardless of
        // whether the source was gzip/zlib/Zstd/LZ4 compressed. Detection is
        // by magic bytes; content that only looks compressed (the zlib header
        // has no strong magic) but fails to decode is kept unmodified.
        void MaybeDecompress(FileBytesResult& out, bool autoDecompress) {
#ifdef ULTRACANVAS_HAS_VIRTUALFS
            if (!autoDecompress || !out.success || out.bytes.size() < 4) return;

            auto method = VirtualFS::VirtualFS_DetectCompressionMethod(
                out.bytes.data(), out.bytes.size());
            if (method == VirtualFS::VirtualFSCompressionMethod::Auto) return;

            std::vector<uint8_t> plain;
            const auto decoded = VirtualFS::VirtualFS_DecompressBuffer(out.bytes.data(), out.bytes.size(),
                                                                       plain, method);
            if (decoded == VirtualFS::VirtualFSResult::TooLarge) {
                // Not handed on compressed either: the caller asked for the
                // payload, and this one is over the limit.
                out.success = false;
                out.error = "the file decompresses to more than the in-memory limit (" +
                            std::to_string(VirtualFS::VirtualFS_GetMaxDecompressedSize() >> 20) + " MiB): " +
                            out.sourceUri;
                out.bytes.clear();
                return;
            }
            if (decoded == VirtualFS::VirtualFSResult::Ok) {
                // gzip and zlib both decode through Deflate; report gzip by
                // its distinct magic so callers see the on-disk format
                if (method == VirtualFS::VirtualFSCompressionMethod::Deflate &&
                    out.bytes[0] == 0x1F && out.bytes[1] == 0x8B) {
                    out.decompressedFrom = "GZIP";
                } else {
                    out.decompressedFrom =
                        VirtualFS::VirtualFSCompressionMethodToString(method);
                }
                out.bytes = std::move(plain);
            }
#else
            (void)out;
            (void)autoDecompress;
#endif
        }
    }

#ifdef ULTRACANVAS_HAS_VIRTUALFS
    static_assert(UltraCanvasFileLoader::DefaultMaxDecompressedSize ==
                  VirtualFS::kVirtualFSDefaultMaxDecompressedSize,
                  "the file loader's in-memory limit is VirtualFS's");
#else
    namespace {
        std::atomic<size_t> maxDecompressedSize{UltraCanvasFileLoader::DefaultMaxDecompressedSize};
    }
#endif

    void UltraCanvasFileLoader::SetMaxDecompressedSize(size_t bytes) {
        // The package reader the office and drawing formats open (.odg,
        // .docx, ...) keeps its own copy: it is compiled without the loader.
        UCZipPackageReader::SetMaxEntrySize(bytes);
#ifdef ULTRACANVAS_HAS_VIRTUALFS
        VirtualFS::VirtualFS_SetMaxDecompressedSize(bytes);
#else
        maxDecompressedSize.store(bytes > 0 ? bytes : DefaultMaxDecompressedSize);
#endif
    }

    size_t UltraCanvasFileLoader::GetMaxDecompressedSize() {
#ifdef ULTRACANVAS_HAS_VIRTUALFS
        return VirtualFS::VirtualFS_GetMaxDecompressedSize();
#else
        return maxDecompressedSize.load();
#endif
    }

    bool UltraCanvasFileLoader::IsUrl(const std::string& s) {
        return StartsWithCaseInsensitive(s, "http://")  ||
               StartsWithCaseInsensitive(s, "https://") ||
               StartsWithCaseInsensitive(s, "ftp://")   ||
               StartsWithCaseInsensitive(s, "ftps://")  ||
               StartsWithCaseInsensitive(s, "sftp://");
    }

    FileBytesResult UltraCanvasFileLoader::LoadFile(const std::string& pathOrUrl,
                                                    bool autoDecompress) {
        FileBytesResult out;
        out.sourceUri = pathOrUrl;
        if (pathOrUrl.empty()) {
            out.error = "empty path or URL";
            return out;
        }

        if (IsUrl(pathOrUrl)) {
#ifdef ULTRACANVAS_HAS_NET
            const bool isHttp = StartsWithCaseInsensitive(pathOrUrl, "http://") ||
                                StartsWithCaseInsensitive(pathOrUrl, "https://");
            if (!isHttp) {
                out.error = "URL scheme not yet supported by FileLoader "
                            "(ftp/sftp arrive with the UltraNet FTP module)";
                return out;
            }
            UltraNetResponse resp;
            UltraNetResult r = UltraNet_HttpGet(pathOrUrl, resp);
            out.httpStatus  = resp.statusCode;
            out.contentType = resp.contentType;
            out.bytes       = std::move(resp.body);
            if (r) {
                out.success = true;
            } else {
                out.error = r.message.empty() ? "HTTP request failed" : r.message;
            }
            MaybeDecompress(out, autoDecompress);
            return out;
#else
            out.error = "URL load requires ULTRACANVAS_HAS_NET (UltraNet not built)";
            return out;
#endif
        }

        // Local filesystem path
        std::ifstream f(PathFromUtf8(pathOrUrl), std::ios::binary);
        if (!f) {
            out.error = "cannot open file: " + pathOrUrl;
            return out;
        }
        out.bytes.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        out.success = true;
        MaybeDecompress(out, autoDecompress);
        return out;
    }

    bool UltraCanvasFileLoader::SaveFile(const std::string& path, const std::vector<uint8_t>& bytes,
                                         std::string& error) {
        error.clear();
        if (path.empty()) { error = "empty path"; return false; }
        if (IsUrl(path)) { error = "a URL cannot be saved to"; return false; }
        const std::filesystem::path target = PathFromUtf8(path);
        std::filesystem::path partial = target;
        partial += ".part";
        {
            std::ofstream out(partial, std::ios::binary | std::ios::trunc);
            if (!out) { error = "cannot write " + path; return false; }
            if (!bytes.empty()) out.write(reinterpret_cast<const char*>(bytes.data()),
                                          static_cast<std::streamsize>(bytes.size()));
            out.close();
            if (!out) {
                std::error_code ignored;
                std::filesystem::remove(partial, ignored);
                error = "the file could not be completed (is the disk full?)";
                return false;
            }
        }
        std::error_code ec;
        std::filesystem::rename(partial, target, ec);
        if (ec) {
            std::error_code ignored;
            std::filesystem::remove(partial, ignored);
            error = "cannot put the file in place: " + ec.message();
            return false;
        }
        return true;
    }

    // ===== FILE DIALOGS =====
    // Each of the four follows UltraCanvasDialogManager's native-dialogs
    // setting: the platform's picker when it is on (blocking; the callback
    // runs before the call returns), the framework's UltraCanvasFileDialog
    // when it is off (the callback runs when the dialog closes). The choice
    // used to be the platform's regardless, so an app that turned native
    // dialogs off for one look throughout still got the platform's file
    // picker among its own dialogs.
    namespace {

    FileDialogConfig FileConfigFrom(const FileDialogOptions& opts,
                                    FileDialogType type,
                                    const std::string& defaultTitle) {
        FileDialogConfig config;
        config.title            = opts.title.empty() ? defaultTitle : opts.title;
        config.dialogType       = type;
        config.initialDirectory = opts.initialDirectory;
        config.defaultFileName  = opts.defaultFileName;
        config.defaultExtension = opts.defaultExtension;
        config.showHiddenFiles  = opts.showHiddenFiles;
        config.allowMultipleSelection = type == FileDialogType::OpenMultiple;
        config.filterToggles    = opts.filterToggles && type != FileDialogType::SelectFolder;
        config.confirmOverwrite = opts.confirmOverwrite;
        config.hoverIconMenu    = opts.hoverIconMenu;
        // The framework dialog adds what it accepts to the recent files
        // itself (FileDialogConfig::addToRecent); the native path below does
        // it here.
        config.addToRecent      = opts.registerAsRecent;
        config.saveSettingsButton = opts.saveSettingsButton;
        config.imageWidth       = opts.imageWidth;
        config.imageHeight      = opts.imageHeight;
        config.imageIsDrawing   = opts.imageIsDrawing;
        config.picturePixels    = opts.picturePixels;
        // A folder has no file filter; a file dialog takes the caller's (the
        // dialog lists every file when there are none).
        if (type != FileDialogType::SelectFolder) config.filters = opts.filters;
        return config;
    }

    // A native dialog has no toggle buttons: the filters become its list,
    // headed by one that matches every kind of file in it (an "All files"
    // entry left out of that, and kept as a choice at the end).
    void FoldFilterTogglesForNative(FileDialogOptions& opts) {
        if (!opts.filterToggles || opts.filters.size() < 2) return;
        std::vector<std::string> all;
        for (const FileFilter& filter : opts.filters) {
            if (std::find(filter.extensions.begin(), filter.extensions.end(), "*") !=
                filter.extensions.end()) continue;
            all.insert(all.end(), filter.extensions.begin(), filter.extensions.end());
        }
        std::sort(all.begin(), all.end());
        all.erase(std::unique(all.begin(), all.end()), all.end());
        if (!all.empty()) opts.filters.insert(opts.filters.begin(), FileFilter("All supported files", all));
    }

    // Whether the file dialogs are the system's. In the macOS App Sandbox (a
    // program from the Mac App Store) always: the framework's dialog lists
    // the disk itself, and the sandbox shows it nothing but the program's own
    // container, while a file the person picks in the system's panel is
    // opened to the program for it.
    bool UseNativeFileDialogs() {
        return UltraCanvasDialogManager::GetUseNativeDialogs() || RunsInMacAppSandbox();
    }

    // Shows the framework's dialog and hands its selection on. The result
    // lambda is stored on the dialog, so it holds the dialog raw: the dialog
    // is alive for as long as its own callback can run.
    void ShowFrameworkFileDialog(
            const FileDialogConfig& config,
            UltraCanvasWindowBase* parent,
            std::function<void(DialogResult, const std::vector<std::string>&)> onDone) {
        auto dialog = UltraCanvasDialogManager::CreateFileDialog(config);
        UltraCanvasDialogManager::ShowDialog(
            dialog,
            [dialog = dialog.get(), onDone](DialogResult result) {
                std::vector<std::string> paths;
                if (result == DialogResult::OK) {
                    paths = dialog->GetSelectedFilePaths();
                }
                if (paths.empty()) result = DialogResult::Cancel;
                if (onDone) onDone(result, paths);
            },
            parent);
    }

    } // namespace

    void UltraCanvasFileLoader::OpenFileDialog(
            const FileDialogOptions& opts,
            std::function<void(DialogResult, const std::string&)> onResult) {

        const bool registerAsRecent = opts.registerAsRecent;
        auto deliver = [registerAsRecent, onResult](DialogResult dr,
                                                    const std::string& result) {
            if (dr == DialogResult::OK && registerAsRecent) {
                NotifyRecentFile(result);
            }
            if (onResult) onResult(dr, result);
        };

#ifdef __EMSCRIPTEN__
        // In a browser the visitor's files are reached through the browser's
        // own picker, whichever dialogs the application chose: the virtual
        // file system the others would list holds none of them.
        WASMFileDialogs::Open(opts, false,
            [deliver](DialogResult dr, const std::vector<std::string>& paths) {
                deliver(dr, paths.empty() ? std::string() : paths.front());
            });
        return;
#endif

        if (!UseNativeFileDialogs()) {
            ShowFrameworkFileDialog(
                FileConfigFrom(opts, FileDialogType::Open, "Open File"),
                opts.parentWindow,
                [onResult](DialogResult dr, const std::vector<std::string>& paths) {
                    if (onResult) onResult(dr, paths.empty() ? std::string() : paths.front());
                });
            return;
        }

        FileDialogOptions effective = opts;
        if (effective.title.empty()) effective.title = "Open File";
        FoldFilterTogglesForNative(effective);

        std::string result = UltraCanvasNativeDialogs::OpenFile(effective);
        deliver(result.empty() ? DialogResult::Cancel : DialogResult::OK, result);
    }

    void UltraCanvasFileLoader::OpenMultipleFilesDialog(
            const FileDialogOptions& opts,
            std::function<void(DialogResult, const std::vector<std::string>&)> onResult) {

        const bool registerAsRecent = opts.registerAsRecent;
        auto deliver = [registerAsRecent, onResult](
                           DialogResult dr, const std::vector<std::string>& results) {
            if (dr == DialogResult::OK && registerAsRecent) {
                for (const auto& path : results) {
                    NotifyRecentFile(path);
                }
            }
            if (onResult) onResult(dr, results);
        };

#ifdef __EMSCRIPTEN__
        WASMFileDialogs::Open(opts, true, deliver);   // as OpenFileDialog
        return;
#endif

        if (!UseNativeFileDialogs()) {
            ShowFrameworkFileDialog(
                FileConfigFrom(opts, FileDialogType::OpenMultiple, "Open Files"),
                opts.parentWindow, onResult);
            return;
        }

        FileDialogOptions effective = opts;
        if (effective.title.empty()) effective.title = "Open Files";
        FoldFilterTogglesForNative(effective);

        std::vector<std::string> results = UltraCanvasNativeDialogs::OpenMultipleFiles(effective);
        deliver(results.empty() ? DialogResult::Cancel : DialogResult::OK, results);
    }

    void UltraCanvasFileLoader::SaveFileDialog(
            const FileDialogOptions& opts,
            std::function<void(DialogResult, const std::string&)> onResult) {
        SaveFileDialog(opts, [onResult](DialogResult dr, const std::string& path,
                                        const FileSaveImageSize&) {
            if (onResult) onResult(dr, path);
        });
    }

    void UltraCanvasFileLoader::SaveFileDialog(
            const FileDialogOptions& opts,
            std::function<void(DialogResult, const std::string&, const FileSaveImageSize&)> onResult) {

        // For the dialogs without a Settings button - the platform's and the
        // browser's: a picture's settings are asked for once it has a name.
        auto deliver = [opts, onResult](DialogResult dr, const std::string& result) {
            if (dr != DialogResult::OK) {
                if (onResult) onResult(dr, result, FileSaveImageSize());
                return;
            }
            AskSaveSettings(opts, result, [registerAsRecent = opts.registerAsRecent, result, onResult](
                                                  DialogResult closed, const FileSaveImageSize& size) {
                if (closed == DialogResult::OK && registerAsRecent) NotifyRecentFile(result);
                if (onResult) onResult(closed, result, size);
            });
        };

#ifdef __EMSCRIPTEN__
        // In a browser: a name, then a download of what the application
        // writes under it (OS/WASM/UltraCanvasWASMFileLoader.h).
        WASMFileDialogs::Save(opts, deliver);
        return;
#endif

        if (!UseNativeFileDialogs()) {
            // As ShowFrameworkFileDialog, but the size chosen in the dialog's
            // Settings is read before the dialog goes.
            auto dialog = UltraCanvasDialogManager::CreateFileDialog(
                    FileConfigFrom(opts, FileDialogType::Save, "Save File"));
            UltraCanvasDialogManager::ShowDialog(
                dialog,
                [dialog = dialog.get(), onResult](DialogResult result) {
                    std::string path;
                    FileSaveImageSize size;
                    if (result == DialogResult::OK) {
                        path = dialog->GetSelectedFilePath();
                        size = dialog->GetSaveImageSize();
                    }
                    if (path.empty()) result = DialogResult::Cancel;
                    if (onResult) onResult(result, path, size);
                },
                opts.parentWindow);
            return;
        }

        FileDialogOptions effective = opts;
        if (effective.title.empty()) effective.title = "Save File";
        FoldFilterTogglesForNative(effective);

        std::string result = UltraCanvasNativeDialogs::SaveFile(effective);
        deliver(result.empty() ? DialogResult::Cancel : DialogResult::OK, result);
    }

    void UltraCanvasFileLoader::AskSaveSettings(
            const FileDialogOptions& opts, const std::string& path,
            std::function<void(DialogResult, const FileSaveImageSize&)> onDone) {
        FileSavePicture picture;
        picture.width = opts.imageWidth;
        picture.height = opts.imageHeight;
        picture.drawing = opts.imageIsDrawing;
        picture.pixels = opts.picturePixels;
        FileSaveFormat format;
        // Not a type the image writer reads its settings for, or one this
        // build has no writer for: nothing to ask.
        if (!opts.saveSettingsButton || !picture.HasSize() || !CanSaveImage(path) ||
            !FindSaveFormat(path, format) || !format.bitmap) {
            if (onDone) onDone(DialogResult::OK, FileSaveImageSize());
            return;
        }
        ShowSaveSettingsDialog(path, picture, FileSaveImageSize(), opts.parentWindow,
                [onDone](DialogResult closed, const FileSaveImageSize& size) {
            // Closed by its window's button is Cancel too.
            const bool ok = closed == DialogResult::OK;
            if (onDone) onDone(ok ? DialogResult::OK : DialogResult::Cancel, ok ? size : FileSaveImageSize());
        });
    }

    void UltraCanvasFileLoader::SelectFolderDialog(
            const FileDialogOptions& opts,
            std::function<void(DialogResult, const std::string&)> onResult) {

        if (!UseNativeFileDialogs()) {
            ShowFrameworkFileDialog(
                FileConfigFrom(opts, FileDialogType::SelectFolder, "Select Folder"),
                opts.parentWindow,
                [onResult](DialogResult dr, const std::vector<std::string>& paths) {
                    if (onResult) {
                        onResult(dr, paths.empty() ? std::string() : paths.front());
                    }
                });
            return;
        }

        // Folder selection bypasses the options-based overload because
        // SelectFolder takes (title, initialDir, parent) directly.
        std::string result = UltraCanvasNativeDialogs::SelectFolder(
                opts.title.empty() ? "Select Folder" : opts.title,
                opts.initialDirectory,
                opts.parentWindow);

        DialogResult dr = result.empty() ? DialogResult::Cancel : DialogResult::OK;
        if (onResult) {
            onResult(dr, result);
        }
    }

    void UltraCanvasFileLoader::OpenImage(
            const FileDialogOptions& opts,
            std::function<void(const FileLoadResult&, std::shared_ptr<UCImage>)> onResult) {

        OpenFileDialog(opts, [onResult](DialogResult r, const std::string& path) {
            FileLoadResult loadResult;
            loadResult.dialogResult = r;
            std::shared_ptr<UCImage> img;

            if (r == DialogResult::OK && !path.empty()) {
                img = UCImage::Get(path);
                if (!img || !img->IsValid()) {
                    loadResult.loadError = img && !img->errorMessage.empty()
                                           ? img->errorMessage
                                           : "Failed to load image";
                }
            }
            if (onResult) {
                onResult(loadResult, img);
            }
        });
    }

    void UltraCanvasFileLoader::OpenAudio(
            const FileDialogOptions& opts,
            std::function<void(const FileLoadResult&, std::shared_ptr<UCAudio>)> onResult) {

        FileDialogOptions effective = opts;
        if (effective.title.empty()) effective.title = "Open Audio File";
        if (effective.filters.empty()) {
            // Filters follow the runtime supported-format inventory, so the
            // dialog only offers what this build can actually decode.
            auto formats = UltraCanvasSupportedFormats::GetByCategory(MediaFormatCategory::Audio);
            std::vector<std::string> loadable;
            for (const auto& f : formats) {
                if (!f.canLoad) continue;
                loadable.push_back(f.extension);
                loadable.insert(loadable.end(), f.aliases.begin(), f.aliases.end());
            }
            if (!loadable.empty()) effective.AddFilter("Audio files", loadable);
            for (const auto& f : formats) {
                if (!f.canLoad) continue;
                std::vector<std::string> exts{ f.extension };
                exts.insert(exts.end(), f.aliases.begin(), f.aliases.end());
                effective.AddFilter(f.description + " (*." + f.extension + ")", exts);
            }
            effective.AddFilter("All files (*.*)", "*");
        }

        OpenFileDialog(effective, [onResult](DialogResult r, const std::string& path) {
            FileLoadResult loadResult;
            loadResult.dialogResult = r;
            std::shared_ptr<UCAudio> audio;

            if (r == DialogResult::OK && !path.empty()) {
                audio = UCAudio::LoadFromFile(path);
                if (!audio || !audio->IsValid()) {
                    loadResult.loadError =
                        "Failed to decode audio file (unsupported format or "
                        "audio backend not available)";
                }
            }
            if (onResult) {
                onResult(loadResult, audio);
            }
        });
    }

    namespace {
        std::string LowerAudioExtension(const std::string& path) {
            std::string ext = PathToUtf8(PathFromUtf8(path).extension());
            if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return ext;
        }
    }

    bool UltraCanvasFileLoader::SaveAudio(const UCAudio& audio, const std::string& path,
                                          std::string& outError) {
        outError.clear();
        if (!audio.IsValid()) { outError = "No sound to save"; return false; }
        const std::string ext = LowerAudioExtension(path);
        if (ext.empty() || !CanEncodeMediaExtension(MediaCodecKind::Audio, ext)) {
            outError = ext.empty() ? std::string("The name has no audio type (.wav, .mp3 ...)")
                                   : "This build does not write ." + ext + " audio";
            return false;
        }
        if (!audio.SaveToFile(path, AudioFormatFromExtension(ext))) {
            outError = "The " + ext + " encoder could not write " + path;
            return false;
        }
        return true;
    }

    bool UltraCanvasFileLoader::ConvertAudioFile(const std::string& sourcePath, const std::string& targetPath,
                                                 std::string& outError) {
        outError.clear();
        // The same type: the file as it is. Decoding and encoding it again
        // would cost a lossy format quality and gain nothing.
        if (LowerAudioExtension(sourcePath) == LowerAudioExtension(targetPath)) {
            FileBytesResult read = LoadFile(sourcePath, false);
            if (!read.success) { outError = read.error.empty() ? "Cannot read " + sourcePath : read.error; return false; }
            return SaveFile(targetPath, read.bytes, outError);
        }
        std::shared_ptr<UCAudio> audio = UCAudio::LoadFromFile(sourcePath);
        if (!audio || !audio->IsValid()) {
            outError = "Cannot decode " + sourcePath;
            return false;
        }
        return SaveAudio(*audio, targetPath, outError);
    }

    std::vector<MediaFormatInfo> UltraCanvasFileLoader::GetSupportedFormats() {
        return UltraCanvasSupportedFormats::GetAll();
    }

    std::vector<MediaFormatInfo> UltraCanvasFileLoader::GetSupportedFormats(MediaFormatCategory category) {
        return UltraCanvasSupportedFormats::GetByCategory(category);
    }

    std::vector<std::string> UltraCanvasFileLoader::GetSupportedLoadExtensions(MediaFormatCategory category) {
        return UltraCanvasSupportedFormats::GetLoadExtensions(category);
    }

    std::vector<std::string> UltraCanvasFileLoader::GetSupportedSaveExtensions(MediaFormatCategory category) {
        return UltraCanvasSupportedFormats::GetSaveExtensions(category);
    }

    namespace {
        // A format's extension and its aliases: one dialog filter's worth.
        std::vector<std::string> ExtensionsOf(const MediaFormatInfo& format) {
            std::vector<std::string> extensions = {format.extension};
            extensions.insert(extensions.end(), format.aliases.begin(), format.aliases.end());
            return extensions;
        }

        // The Save dialog starts on its first type: the one the proposed
        // name ends in goes there, so the two agree ("drawing.svg" opens on
        // SVG, not on the alphabet's first vector type).
        void PutDefaultTypeFirst(FileDialogOptions& opts) {
            std::string ext = PathToUtf8(PathFromUtf8(opts.defaultFileName).extension());
            if (ext.size() < 2) return;
            ext = ext.substr(1);
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            auto holds = [&ext](const FileFilter& filter) {
                return std::find(filter.extensions.begin(), filter.extensions.end(), ext) != filter.extensions.end();
            };
            auto it = std::find_if(opts.filters.begin(), opts.filters.end(), holds);
            if (it != opts.filters.end() && it != opts.filters.begin())
                std::rotate(opts.filters.begin(), it, it + 1);
        }
    } // namespace

    void UltraCanvasFileLoader::AddLoadTypes(FileDialogOptions& opts, const std::string& label,
                                             std::initializer_list<MediaFormatCategory> categories) {
        std::vector<std::string> extensions;
        for (MediaFormatCategory category : categories)
            for (const std::string& ext : GetSupportedLoadExtensions(category))
                if (std::find(extensions.begin(), extensions.end(), ext) == extensions.end())
                    extensions.push_back(ext);
        if (!extensions.empty()) opts.AddFilter(label, extensions);
    }

    void UltraCanvasFileLoader::AddSaveTypes(FileDialogOptions& opts, MediaFormatCategory category) {
        for (const MediaFormatInfo& format : GetSupportedFormats(category))
            if (format.canSave) opts.AddFilter(format.description, ExtensionsOf(format));
        PutDefaultTypeFirst(opts);
    }

    // ===== VECTOR DOCUMENTS =====

    std::shared_ptr<VectorStorage::VectorDocument> UltraCanvasFileLoader::LoadVectorDocument(
            const std::string& filePath, std::string& outError, std::vector<std::string>* notes) {
        outError.clear();
        if (ImportableVectorExtensions().empty()) {
            outError = "No vector file readers are installed (RegisterVectorFormatsPlugin was not called).";
            return nullptr;
        }
        if (!CanImportVectorExtension(filePath)) {
            outError = "No reader for this file type.";
            return nullptr;
        }
        std::vector<std::string> collected;
        auto doc = ImportVectorDocument(filePath, [&collected](const std::string& n) {
            collected.push_back(n);
        });
        if (!doc) {
            outError = "Could not read the file";
            if (!collected.empty()) outError += ": " + collected.front();
        }
        if (notes) *notes = std::move(collected);
        return doc;
    }

    namespace {
        std::string LowerExtensionOf(const std::string& extensionOrPath) {
            std::string ext = extensionOrPath;
            if (ext.find('.') != std::string::npos || ext.find('/') != std::string::npos ||
                ext.find('\\') != std::string::npos) {
                ext = PathToUtf8(PathFromUtf8(extensionOrPath).extension());
                if (ext.empty() && !extensionOrPath.empty() && extensionOrPath[0] == '.') ext = extensionOrPath;
            }
            if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return ext;
        }

        // A vector writer's type as the Save dialog lists it.
        std::string VectorTypeName(const std::string& ext) {
            static const std::map<std::string, std::string> names = {
                {"pdf", "PDF"}, {"ai", "Adobe Illustrator"}, {"eps", "EPS"}, {"ps", "PostScript"},
                {"cdr", "CorelDRAW"}, {"svg", "SVG"}, {"svgz", "SVG (compressed)"}, {"xar", "Xara XAR"},
                {"dxf", "DXF"}, {"dwg", "DWG"}, {"emf", "EMF"}, {"wmf", "WMF"},
                {"odg", "OpenDocument Drawing"}, {"otg", "OpenDocument Drawing Template"},
                {"fodg", "OpenDocument Drawing (flat XML)"}};
            auto it = names.find(ext);
            if (it != names.end()) return it->second;
            std::string upper = ext;
            for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            return upper;
        }
    }

    bool UltraCanvasFileLoader::SaveVectorDocument(const VectorStorage::VectorDocument& document,
                                                   const std::string& filePath, std::string& outError,
                                                   std::vector<std::string>* notes) {
        return SaveVectorDocument(document, filePath, FileSaveImageSize(), outError, notes);
    }

    bool UltraCanvasFileLoader::SaveVectorDocument(const VectorStorage::VectorDocument& document,
                                                   const std::string& filePath, const FileSaveImageSize& size,
                                                   std::string& outError, std::vector<std::string>* notes) {
        outError.clear();
        if (notes) notes->clear();
        const std::string ext = LowerExtensionOf(filePath);
        const auto writable = SavableVectorExtensions();
        if (std::find(writable.begin(), writable.end(), ext) == writable.end()) {
            if (!ext.empty() && CanSaveImage(ext)) {
                // A bitmap: the page drawn at the size asked for - a drawing
                // has no pixel size of its own, so it is sharp at any - and
                // written with the format's save settings.
                const Size2Di natural = GetVectorDocumentPixelSize(document);
                VectorRasterOptions options;
                options.width = size.IsOriginal() ? natural.width : size.width;
                options.height = size.IsOriginal() ? natural.height : size.height;
                auto layer = RasterizeVectorDocument(document, options, outError);
                if (!layer) return false;
                UCRasterDocument picture(layer->GetWidth(), layer->GetHeight(), RasterPixel(0, 0, 0, 0));
                picture.AddLayer(layer);
                return picture.SaveToFile(filePath, outError);
            }
            // The extension picks the format, so a name without one (saved
            // under "All files") has none to pick.
            outError = writable.empty() && !CanSaveImage(ext)
                       ? "No vector file writers are installed (RegisterVectorFormatsPlugin was not called)."
                       : ext.empty()
                       ? "The file name has no extension, so there is no format to save it in. "
                         "Add one, such as .svg, or choose the file type."
                       : "No writer for ." + ext;
            return false;
        }
        std::vector<std::string> collected;
        const bool ok = ExportVectorDocument(document, filePath, [&collected](const std::string& n) {
            collected.push_back(n);
        });
        if (!ok) {
            // The writer's own reason when it gave one (the file writers say
            // why the file could not be created or written), else what the
            // destination says.
            outError = "Could not save the file: " +
                       (!collected.empty() ? collected.front() : FileWriteFailureReason(filePath, 0));
        }
        if (notes) *notes = std::move(collected);
        return ok;
    }

    namespace {
        bool TakeLayerPixels(const UCRasterLayer& layer, FileSavePixels& out) {
            if (!layer.IsValid()) return false;
            out.width = layer.GetWidth();
            out.height = layer.GetHeight();
            out.rgba.assign(layer.Data(),
                            layer.Data() + static_cast<size_t>(out.width) * static_cast<size_t>(out.height) * 4);
            return true;
        }
    }

    FileSavePixelSource UltraCanvasFileLoader::DrawingPixels(
            std::shared_ptr<const VectorStorage::VectorDocument> document) {
        if (!document) return nullptr;
        return [document](int width, int height, FileSavePixels& out) {
            VectorRasterOptions options;
            options.width = width;
            options.height = height;
            std::string error;
            auto layer = RasterizeVectorDocument(*document, options, error);
            return layer && TakeLayerPixels(*layer, out);
        };
    }

    FileSavePixelSource UltraCanvasFileLoader::PicturePixels(std::shared_ptr<UCImage> picture) {
        if (!picture) return nullptr;
        return [picture](int, int, FileSavePixels& out) {
#ifdef HAS_LIBVIPS
            try {
                UCRasterLayer layer;
                return layer.FromPixelFX(PixelFX::PFXImage(picture->GetVImage())) && TakeLayerPixels(layer, out);
            } catch (...) {
                return false;   // did not decode: no preview
            }
#else
            (void)out;
            return false;
#endif
        };
    }

    Size2Di UltraCanvasFileLoader::GetVectorDocumentPixelSize(const VectorStorage::VectorDocument& document) {
        Rect2Dd page = document.ViewBox;
        if (!(page.width > 0) || !(page.height > 0)) page = Rect2Dd(0, 0, document.Size.width, document.Size.height);
        if (!(page.width > 0) || !(page.height > 0)) return Size2Di(0, 0);
        constexpr double kPixelsPerPoint = 96.0 / 72.0;
        return Size2Di(std::max(1, static_cast<int>(std::lround(page.width * kPixelsPerPoint))),
                       std::max(1, static_cast<int>(std::lround(page.height * kPixelsPerPoint))));
    }

    bool UltraCanvasFileLoader::CanSaveImage(const std::string& extensionOrPath) {
        const std::string ext = LowerExtensionOf(extensionOrPath);
        if (ext.empty()) return false;
        for (const MediaFormatInfo& format : GetSupportedFormats(MediaFormatCategory::Bitmap))
            if (format.canSave && format.MatchesExtension(ext)) return true;
        return false;
    }

    void UltraCanvasFileLoader::AddImageSaveTypes(FileDialogOptions& opts) {
        AddSaveTypes(opts, MediaFormatCategory::Bitmap);
    }

    void UltraCanvasFileLoader::AddVectorDocumentSaveTypes(FileDialogOptions& opts,
                                                           const VectorStorage::VectorDocument& document,
                                                           bool withBitmaps) {
        for (const std::string& ext : SavableVectorExtensions()) opts.AddFilter(VectorTypeName(ext), ext);
        PutDefaultTypeFirst(opts);
        if (!withBitmaps) return;
        AddImageSaveTypes(opts);
        const Size2Di page = GetVectorDocumentPixelSize(document);
        opts.SetDrawingSize(page.width, page.height);
    }

    std::vector<std::string> UltraCanvasFileLoader::GetVectorLoadExtensions() {
        return ImportableVectorExtensions();
    }

    std::vector<std::string> UltraCanvasFileLoader::GetVectorSaveExtensions() {
        return SavableVectorExtensions();
    }

    bool UltraCanvasFileLoader::CanLoadVectorDocument(const std::string& extensionOrPath) {
        return CanImportVectorExtension(extensionOrPath);
    }

    // ===== A DRAWING WITH PAGES =====

    namespace {
        // The word-processing documents LoadVectorPages lays out as pages.
        bool IsPagedTextDocumentExtension(const std::string& ext) {
#ifdef ULTRACANVAS_PDF_MUPDF
            static const char* const kTypes[] = {"odt", "ott", "docx", "docm", "dotx", "dotm", "doc"};
            for (const char* t : kTypes) if (ext == t) return true;
#else
            (void)ext;
#endif
            return false;
        }

#ifdef ULTRACANVAS_PDF_MUPDF
        // The document laid out as ExportToPdf prints it - page view, headers,
        // footers, notes, floating pictures - by an element of its own that
        // is never shown, and every page of that PDF read back as a drawing.
        std::vector<std::shared_ptr<VectorStorage::VectorDocument>> LoadTextDocumentPages(
                const std::string& filePath, std::string& outError, std::vector<std::string>& collected) {
            std::vector<std::shared_ptr<VectorStorage::VectorDocument>> pages;
            auto words = UltraCanvasFileLoader::LoadTextDocument(filePath, outError);
            if (!words) {
                if (outError.empty()) outError = "Could not read the document.";
                return pages;
            }
            auto layout = std::make_shared<UltraCanvasRichTextEdit>("FileLoaderPages", 0, 0, 1, 1);
            layout->SetShowFontNotice(false);
            layout->SetDocument(words);
            std::vector<uint8_t> pdf;
            std::string error;
            if (!layout->ExportToPdf(pdf, error)) {
                outError = "Could not lay the document out as pages" + (error.empty() ? std::string(".") : ": " + error);
                return pages;
            }
            pages = ImportPDFAsVectorPages(pdf, [&collected](const std::string& n) { collected.push_back(n); });
            if (pages.empty()) {
                outError = "Could not read the document's pages";
                if (!collected.empty()) outError += ": " + collected.front();
            }
            return pages;
        }
#endif
    }

    std::vector<std::shared_ptr<VectorStorage::VectorDocument>> UltraCanvasFileLoader::LoadVectorPages(
            const std::string& filePath, std::string& outError, std::vector<std::string>* notes) {
        outError.clear();
        std::vector<std::string> collected;
        std::vector<std::shared_ptr<VectorStorage::VectorDocument>> pages;
        if (IsPagedTextDocumentExtension(LowerExtensionOf(filePath))) {
#ifdef ULTRACANVAS_PDF_MUPDF
            pages = LoadTextDocumentPages(filePath, outError, collected);
#endif
        } else if (ImportableVectorExtensions().empty()) {
            outError = "No vector file readers are installed (RegisterVectorFormatsPlugin was not called).";
        } else if (!CanImportVectorExtension(filePath)) {
            outError = "No reader for this file type.";
        } else {
            pages = ImportVectorPages(filePath, [&collected](const std::string& n) { collected.push_back(n); });
            if (pages.empty()) {
                outError = "Could not read the file";
                if (!collected.empty()) outError += ": " + collected.front();
            }
        }
        if (notes) *notes = std::move(collected);
        return pages;
    }

    bool UltraCanvasFileLoader::SaveVectorPages(const std::vector<const VectorStorage::VectorDocument*>& pages,
                                                const std::string& filePath, std::string& outError,
                                                std::vector<std::string>* notes) {
        outError.clear();
        if (notes) notes->clear();
        if (pages.empty() || std::find(pages.begin(), pages.end(), nullptr) != pages.end()) {
            outError = "There is no page to save.";
            return false;
        }
        if (!CanSaveVectorPages(filePath)) {
            if (pages.size() == 1) return SaveVectorDocument(*pages.front(), filePath, outError, notes);
            outError = "." + LowerExtensionOf(filePath) + " keeps one page, and the drawing has " +
                       std::to_string(pages.size()) + ".";
            return false;
        }
        std::vector<std::string> collected;
        const bool ok = ExportVectorPages(pages, filePath, [&collected](const std::string& n) {
            collected.push_back(n);
        });
        if (!ok) {
            outError = "Could not save the file: " +
                       (!collected.empty() ? collected.front() : FileWriteFailureReason(filePath, 0));
        }
        if (notes) *notes = std::move(collected);
        return ok;
    }

    std::vector<std::string> UltraCanvasFileLoader::GetVectorPagesLoadExtensions() {
        std::vector<std::string> extensions = ImportableVectorExtensions();
#ifdef ULTRACANVAS_PDF_MUPDF
        for (const char* t : {"odt", "ott", "docx", "docm", "dotx", "dotm", "doc"}) extensions.push_back(t);
#endif
        std::sort(extensions.begin(), extensions.end());
        extensions.erase(std::unique(extensions.begin(), extensions.end()), extensions.end());
        return extensions;
    }

    bool UltraCanvasFileLoader::CanLoadVectorPages(const std::string& extensionOrPath) {
        return IsPagedTextDocumentExtension(LowerExtensionOf(extensionOrPath)) || CanImportVectorExtension(extensionOrPath);
    }

    std::vector<std::string> UltraCanvasFileLoader::GetVectorPagesSaveExtensions() {
        return PagedVectorSaveExtensions();
    }

    bool UltraCanvasFileLoader::CanSaveVectorPages(const std::string& extensionOrPath) {
        const std::string ext = LowerExtensionOf(extensionOrPath);
        const auto paged = PagedVectorSaveExtensions();
        return !ext.empty() && std::find(paged.begin(), paged.end(), ext) != paged.end();
    }

    // ===== VIDEO SAVED =====
    // The core writes no video itself: a type is written from another file
    // by the converter its registration carries (convertVideo), which a
    // module with an encoder registers - VideoFX's, on FFmpeg.

    namespace {
        // The video registration whose converter writes `ext`, or null.
        std::shared_ptr<const MediaCodecRegistration> VideoConverterFor(const std::string& ext) {
            if (ext.empty()) return nullptr;
            auto codec = FindMediaCodecByExtension(MediaCodecKind::Video, ext);
            return codec && codec->convertVideo ? codec : nullptr;
        }

        // Where a conversion writes before the file is put in place: beside
        // the target, so the move is a rename on the same disk, with the
        // target's extension last - a converter picks the container by it -
        // and a name no other save is using.
        std::filesystem::path PartialVideoPath(const std::filesystem::path& target) {
            static std::atomic<unsigned> serial{0};
            for (;;) {
                std::filesystem::path partial = target.parent_path() / target.stem();
                partial += PathFromUtf8(".part" + std::to_string(++serial));
                partial += target.extension();
                std::error_code ec;
                if (!std::filesystem::exists(partial, ec)) return partial;
            }
        }

        bool PutVideoInPlace(const std::filesystem::path& partial, const std::filesystem::path& target,
                             std::string& error) {
            std::error_code ec;
            std::filesystem::rename(partial, target, ec);
            if (!ec) return true;
            std::error_code ignored;
            std::filesystem::remove(partial, ignored);
            error = "cannot put the file in place: " + ec.message();
            return false;
        }
    } // namespace

    bool UltraCanvasFileLoader::ConvertVideoFile(const std::string& sourcePath, const std::string& targetPath,
                                                 std::string& outError,
                                                 const std::function<bool(double fraction)>& progress) {
        namespace fs = std::filesystem;
        outError.clear();
        if (sourcePath.empty() || targetPath.empty()) { outError = "No file to save"; return false; }
        if (IsUrl(targetPath)) { outError = "a URL cannot be saved to"; return false; }
        const fs::path source = PathFromUtf8(sourcePath);
        const fs::path target = PathFromUtf8(targetPath);
        std::error_code ec;
        if (!fs::is_regular_file(source, ec)) { outError = "Cannot read " + sourcePath; return false; }
        // Saved over itself: the file is already there as it is.
        if (fs::equivalent(source, target, ec)) return true;
        const std::string ext = LowerExtensionOf(targetPath);
        if (ext.empty()) { outError = "The name has no video type (.mp4, .webm ...)"; return false; }

        const fs::path partial = PartialVideoPath(target);
        auto discard = [&partial]() {
            std::error_code ignored;
            fs::remove(partial, ignored);
        };
        // The same type: the file as it is. Decoding and encoding it again
        // would only lose quality, and take minutes doing it.
        if (LowerExtensionOf(sourcePath) == ext) {
            if (progress && !progress(0.0)) { outError = "Stopped"; return false; }
            fs::copy_file(source, partial, fs::copy_options::overwrite_existing, ec);
            if (ec) {
                discard();
                outError = "cannot copy the file: " + ec.message();
                return false;
            }
            if (progress) progress(1.0);
            return PutVideoInPlace(partial, target, outError);
        }

        const auto codec = VideoConverterFor(ext);
        if (!codec) {
            outError = "This build does not write ." + ext + " video";
            return false;
        }
        // A converter that does not honour a "stop" is stopped all the same:
        // what it wrote is thrown away.
        bool stopped = false;
        MediaProgressFn report;
        if (progress) {
            report = [&progress, &stopped](double fraction) {
                if (stopped) return false;
                if (!progress(fraction)) stopped = true;
                return !stopped;
            };
        }
        std::string error;
        bool ok = false;
        try {
            ok = codec->convertVideo(sourcePath, PathToUtf8(partial), report, error);
        } catch (const std::exception& e) {
            ok = false;
            error = e.what();
        } catch (...) {
            ok = false;                  // a throwing converter must not take the program down
            error = "the converter failed";
        }
        if (ok && !stopped && !fs::is_regular_file(partial, ec)) {
            ok = false;
            error = "the converter wrote no file";
        }
        if (!ok || stopped) {
            discard();
            outError = stopped ? std::string("Stopped")
                     : error.empty() ? "The ." + ext + " converter could not write " + targetPath
                                     : error;
            return false;
        }
        return PutVideoInPlace(partial, target, outError);
    }

    bool UltraCanvasFileLoader::CanConvertVideoTo(const std::string& extensionOrPath) {
        return VideoConverterFor(LowerExtensionOf(extensionOrPath)) != nullptr;
    }

    std::vector<std::string> UltraCanvasFileLoader::GetVideoSaveExtensions() {
        std::vector<std::string> out;
        for (const MediaCodecRegistration& codec : GetRegisteredMediaCodecs(MediaCodecKind::Video)) {
            if (!codec.convertVideo || codec.probeFile) continue;
            out.push_back(codec.extension);
            out.insert(out.end(), codec.aliases.begin(), codec.aliases.end());
        }
        return out;
    }

    void UltraCanvasFileLoader::AddVideoSaveTypes(FileDialogOptions& opts) {
        // Straight from the registry, as the inventory's video rows are: a
        // type a content probe decides (".ts") is not one a name can pick.
        for (const MediaCodecRegistration& codec : GetRegisteredMediaCodecs(MediaCodecKind::Video)) {
            if (!codec.convertVideo || codec.probeFile) continue;
            std::vector<std::string> extensions = {codec.extension};
            extensions.insert(extensions.end(), codec.aliases.begin(), codec.aliases.end());
            opts.AddFilter(codec.description.empty() ? codec.extension : codec.description, extensions);
        }
        PutDefaultTypeFirst(opts);
    }

    // ===== A DAMAGED VIDEO REPAIRED =====

    namespace {
        // The video registration whose rewrapper writes `ext`, or null.
        std::shared_ptr<const MediaCodecRegistration> VideoRewrapperFor(const std::string& ext) {
            if (ext.empty()) return nullptr;
            auto codec = FindMediaCodecByExtension(MediaCodecKind::Video, ext);
            return codec && codec->rewrapVideo ? codec : nullptr;
        }
    } // namespace

    bool UltraCanvasFileLoader::CanRepairVideoFile(const std::string& path) {
        VideoFileInfo info;
        if (path.empty() || IsUrl(path) || !ReadVideoFileInfo(path, info)) return false;
        if (CanRepairVideoFileStructure(info)) return true;
        return info.hasMovieHeader && VideoRewrapperFor(LowerExtensionOf(path)) != nullptr;
    }

    bool UltraCanvasFileLoader::RepairVideoFile(const std::string& sourcePath, const std::string& targetPath,
                                                std::string& outError,
                                                const std::function<bool(double fraction)>& progress) {
        namespace fs = std::filesystem;
        outError.clear();
        if (sourcePath.empty() || targetPath.empty()) { outError = "No file to repair"; return false; }
        if (IsUrl(sourcePath) || IsUrl(targetPath)) { outError = "a URL cannot be repaired"; return false; }
        const fs::path source = PathFromUtf8(sourcePath);
        const fs::path target = PathFromUtf8(targetPath);
        std::error_code ec;
        if (!fs::is_regular_file(source, ec)) { outError = "Cannot read " + sourcePath; return false; }
        if (fs::equivalent(source, target, ec)) {
            outError = "The repaired copy needs a name of its own - the original is kept";
            return false;
        }
        VideoFileInfo info;
        if (!ReadVideoFileInfo(sourcePath, info)) {
            outError = "Only MP4, MOV and 3GP files can be repaired";
            return false;
        }
        if (progress && !progress(0.0)) { outError = "Stopped"; return false; }

        // 1. The index is in the file, out of reach: one size corrected.
        if (CanRepairVideoFileStructure(info)) {
            const fs::path partial = PartialVideoPath(target);
            if (!RepairVideoFileStructure(sourcePath, PathToUtf8(partial), outError)) {
                std::error_code ignored;
                fs::remove(partial, ignored);
                return false;
            }
            if (progress) progress(1.0);
            return PutVideoInPlace(partial, target, outError);
        }

        // 2. No index at all: nothing can rebuild it from this file alone.
        if (!info.hasMovieHeader) {
            outError = DescribeVideoFileDamage(info);
            if (outError.empty()) outError = "The file has no movie header to repair from";
            return false;
        }

        // 3. The index is there: every packet that reads copied into a new
        //    file, by the type's rewrapper.
        const std::string ext = LowerExtensionOf(targetPath);
        const auto codec = VideoRewrapperFor(ext);
        if (!codec) {
            outError = "This build has no video repair for ." + ext + " files (it comes with VideoFX, on FFmpeg)";
            return false;
        }
        bool stopped = false;
        MediaProgressFn report;
        if (progress) {
            report = [&progress, &stopped](double fraction) {
                if (stopped) return false;
                if (!progress(fraction)) stopped = true;
                return !stopped;
            };
        }
        const fs::path partial = PartialVideoPath(target);
        std::string error;
        bool ok = false;
        try {
            ok = codec->rewrapVideo(sourcePath, PathToUtf8(partial), report, error);
        } catch (const std::exception& e) {
            ok = false;
            error = e.what();
        } catch (...) {
            ok = false;                  // a throwing rewrapper must not take the program down
            error = "the repair failed";
        }
        if (ok && !stopped && !fs::is_regular_file(partial, ec)) {
            ok = false;
            error = "the repair wrote no file";
        }
        if (!ok || stopped) {
            std::error_code ignored;
            fs::remove(partial, ignored);
            outError = stopped ? std::string("Stopped") : error.empty() ? std::string("The repair failed") : error;
            return false;
        }
        return PutVideoInPlace(partial, target, outError);
    }

    std::shared_ptr<UCRichDocument> UltraCanvasFileLoader::LoadTextDocument(
            const std::string& filePath, std::string& outError, const std::string& password) {
        outError.clear();

        // A PowerPoint deck reads as an outline of its slides. A protected one
        // is a compound file whose content shows only once decrypted, so it
        // goes by its extension.
        if (IsPptxPackage(filePath) || (IsPptxExtension(filePath) && IsEncryptedOfficePackage(filePath))) {
            PptxPresentation deck;
            if (!ReadPptxPresentation(filePath, deck, outError, password)) return nullptr;
            return std::make_shared<UCRichDocument>(PptxPresentationToRichDocument(deck));
        }
        // An OpenDocument presentation the same way, by its content.
        if (IsOdpPresentationFile(filePath)) {
            PptxPresentation deck;
            if (!ReadOdpPresentation(filePath, deck, outError, password)) return nullptr;
            return std::make_shared<UCRichDocument>(PptxPresentationToRichDocument(deck));
        }
        // ... and a PowerPoint 97-2003 deck: a compound file with a
        // "PowerPoint Document" stream.
        if (IsPptPresentationFile(filePath)) {
            PptxPresentation deck;
            if (!ReadPptPresentation(filePath, deck, outError)) return nullptr;
            return std::make_shared<UCRichDocument>(PptxPresentationToRichDocument(deck));
        }

        // Package formats (and renamed/legacy files) go by content signature.
        WordDocumentFormat format = DetectWordDocumentFormat(filePath);
        if (format != WordDocumentFormat::Unknown) {
            auto document = std::make_shared<UCRichDocument>();
            if (!UCWordDocumentIO::Load(filePath, *document, outError, password)) {
                return nullptr;
            }
            return document;
        }

        // A deck's name on a file that is no deck (damaged, or something
        // else renamed) is not text to show.
        if (IsPptxExtension(filePath) || IsOdpExtension(filePath) || IsPptExtension(filePath)) {
            outError = std::string("The file is not a valid ") +
                       (IsOdpExtension(filePath) ? "OpenDocument" : "PowerPoint") + " presentation: " + filePath;
            return nullptr;
        }

        // Everything else is treated as (markdown-flavored) text.
        std::ifstream file(PathFromUtf8(filePath), std::ios::binary);
        if (!file.is_open()) {
            outError = "Cannot open file: " + filePath;
            return nullptr;
        }
        std::string text((std::istreambuf_iterator<char>(file)),
                         std::istreambuf_iterator<char>());
        std::string baseDirectory = PathToUtf8(PathFromUtf8(filePath).parent_path());
        return std::make_shared<UCRichDocument>(
            UCRichDocument::FromMarkdown(text, baseDirectory));
    }

    namespace {
        // The document types LoadTextDocument reads: the Word document reader's
        // (ODT, DOCX, DOC, LaTeX), PowerPoint and OpenDocument decks as outlines, and the
        // Markdown text path's.
        bool TextDocumentReads(const MediaFormatInfo& format) {
            if (WordDocumentFormatFromExtension(format.extension) != WordDocumentFormat::Unknown) return true;
            if (IsPptxExtension(format.extension) || IsOdpExtension(format.extension) ||
                IsPptExtension(format.extension))
                return true;
            return format.extension == "md" || format.extension == "txt";
        }

        // A template's extension, of any of the three kinds.
        // (A .pot is a PowerPoint 97-2003 template: read, never written.)
        bool IsDeckTemplateExtension(const std::string& ext) {
            return ext == "potx" || ext == "potm" || ext == "otp" || ext == "pot";
        }
        bool IsTemplateExtension(const std::string& ext) {
            return IsWordTemplateExtension(ext) || IsSpreadsheetTemplateExtension(ext) || IsDeckTemplateExtension(ext);
        }

        // ... and the ones SaveTextDocument writes: a document, or the
        // document laid out as a PowerPoint deck. Not the templates, which a
        // Save dialog offers apart (AddOfficeTemplateSaveTypes).
        bool TextDocumentWrites(const MediaFormatInfo& format) {
            if (IsTemplateExtension(format.extension)) return false;
            const WordDocumentFormat type = WordDocumentFormatFromExtension(format.extension);
            return format.canSave && (type == WordDocumentFormat::Odt || type == WordDocumentFormat::Docx ||
                                      IsPptxExtension(format.extension) || IsOdpExtension(format.extension));
        }
    } // namespace

    void UltraCanvasFileLoader::AddTextDocumentLoadTypes(FileDialogOptions& opts) {
        std::vector<MediaFormatInfo> formats;
        for (const MediaFormatInfo& format : GetSupportedFormats(MediaFormatCategory::Document))
            if (format.canLoad && TextDocumentReads(format)) formats.push_back(format);
        std::vector<std::string> all;
        for (const MediaFormatInfo& format : formats)
            for (const std::string& ext : ExtensionsOf(format)) all.push_back(ext);
        if (all.empty()) return;
        opts.AddFilter("Documents", all);
        for (const MediaFormatInfo& format : formats) opts.AddFilter(format.description, ExtensionsOf(format));
    }

    bool UltraCanvasFileLoader::SaveTextDocument(const UCRichDocument& document, const std::string& filePath,
                                                 std::string& outError, const std::string& password) {
        // A PowerPoint path: the document laid out as a deck, a slide per
        // first-level heading.
        if (IsPptxExtension(filePath) || IsOdpExtension(filePath))
            return SavePresentation(PptxPresentationFromRichDocument(document), filePath, outError, password);
        return UCWordDocumentIO::Save(filePath, document, outError, password);
    }

    bool UltraCanvasFileLoader::SavePresentation(const PptxPresentation& deck, const std::string& filePath,
                                                 std::string& outError, const std::string& password) {
        outError.clear();
        if (IsOdpExtension(filePath)) {
            // ODF's encryption is read, not written: refused rather than
            // saved unprotected.
            if (!password.empty()) {
                outError = "An OpenDocument presentation cannot be saved with a password; save it as .pptx to "
                           "keep it protected: " + filePath;
                return false;
            }
            return WriteOdpPresentation(deck, filePath, outError);
        }
        if (!IsPptxExtension(filePath)) {
            outError = "Presentations are saved as PowerPoint (.pptx, .potx, .ppsx) or OpenDocument (.odp, .otp, "
                       ".fodp) files: " + filePath;
            return false;
        }
        return WritePptxPresentation(deck, filePath, outError, password);
    }

    bool UltraCanvasFileLoader::LoadPresentation(const std::string& filePath, PptxPresentation& deck,
                                                 std::string& outError, const std::string& password,
                                                 bool withPictures) {
        outError.clear();
        // By content first: a renamed deck still opens as what it is.
        if (IsPptPresentationFile(filePath)) return ReadPptPresentation(filePath, deck, outError, withPictures);
        if (IsOdpPresentationFile(filePath) || IsOdpExtension(filePath))
            return ReadOdpPresentation(filePath, deck, outError, password, withPictures);
        return ReadPptxPresentation(filePath, deck, outError, password, withPictures);
    }

    void UltraCanvasFileLoader::AddTextDocumentSaveTypes(FileDialogOptions& opts) {
        for (const MediaFormatInfo& format : GetSupportedFormats(MediaFormatCategory::Document))
            if (TextDocumentWrites(format)) opts.AddFilter(format.description, ExtensionsOf(format));
        PutDefaultTypeFirst(opts);
    }

    // ===== OFFICE DOCUMENTS =====

    namespace {
        // (LowerExtensionOf: above, with the video helpers.)
        bool IsDeckExtension(const std::string& ext) {
            return IsPptxExtension(ext) || IsOdpExtension(ext) || IsPptExtension(ext);
        }

        // What a word processor opens as a document: TextDocumentReads
        // without the decks, which an office suite opens as presentations.
        bool IsDocumentExtension(const std::string& ext) {
            if (ext.empty() || IsDeckExtension(ext)) return false;
            if (WordDocumentFormatFromExtension(ext) != WordDocumentFormat::Unknown) return true;
            return ext == "md" || ext == "markdown" || ext == "txt";
        }

        bool IsSpreadsheetExtension(const std::string& ext) {
            if (ext.empty()) return false;
            for (const std::string& known : UltraCanvasSupportedFormats::GetLoadExtensions(MediaFormatCategory::Spreadsheet))
                if (known == ext) return true;
            return false;
        }

        // A package without a telling extension: its mimetype entry (ODF) or
        // its main part (Office Open XML); a compound file with a "PowerPoint
        // Document" stream is a PowerPoint 97-2003 deck.
        UltraCanvasFileLoader::OfficeDocumentKind OfficeKindOfPackage(const std::string& filePath) {
            using Kind = UltraCanvasFileLoader::OfficeDocumentKind;
            if (UCCompoundFileReader::HasSignature(filePath))
                return IsPptPresentationFile(filePath) ? Kind::Presentation : Kind::Unknown;
            UCZipPackageReader zip;
            if (!zip.Open(filePath)) return Kind::Unknown;
            std::string mimetype;
            if (zip.ReadEntry("mimetype", mimetype)) {
                if (mimetype.find("opendocument.text") != std::string::npos) return Kind::Document;
                if (mimetype.find("opendocument.spreadsheet") != std::string::npos) return Kind::Spreadsheet;
                if (mimetype.find("opendocument.presentation") != std::string::npos) return Kind::Presentation;
            }
            if (zip.HasEntry("word/document.xml")) return Kind::Document;
            if (zip.HasEntry("xl/workbook.xml")) return Kind::Spreadsheet;
            if (zip.HasEntry("ppt/presentation.xml")) return Kind::Presentation;
            return Kind::Unknown;
        }
    } // namespace

    UltraCanvasFileLoader::OfficeDocumentKind UltraCanvasFileLoader::DetectOfficeDocumentKind(
            const std::string& filePath) {
        const std::string ext = LowerExtensionOf(filePath);
        if (IsDeckExtension(ext)) return OfficeDocumentKind::Presentation;
        if (IsSpreadsheetExtension(ext)) return OfficeDocumentKind::Spreadsheet;
        if (IsDocumentExtension(ext)) return OfficeDocumentKind::Document;
        return OfficeKindOfPackage(filePath);
    }

    void UltraCanvasFileLoader::AddOfficeDocumentLoadTypes(FileDialogOptions& opts) {
        std::vector<std::string> documents, decks;
        for (const MediaFormatInfo& format : GetSupportedFormats(MediaFormatCategory::Document)) {
            if (!format.canLoad) continue;
            if (IsDeckExtension(format.extension)) {
                for (const std::string& ext : ExtensionsOf(format)) decks.push_back(ext);
            } else if (IsDocumentExtension(format.extension)) {
                for (const std::string& ext : ExtensionsOf(format)) documents.push_back(ext);
            }
        }
        const std::vector<std::string> sheets =
            UltraCanvasSupportedFormats::GetLoadExtensions(MediaFormatCategory::Spreadsheet);
        std::vector<std::string> all = documents;
        all.insert(all.end(), sheets.begin(), sheets.end());
        all.insert(all.end(), decks.begin(), decks.end());
        if (all.empty()) return;
        opts.AddFilter(Tr("Office documents"), all);
        if (!documents.empty()) opts.AddFilter(Tr("Documents"), documents);
        if (!sheets.empty()) opts.AddFilter(Tr("Spreadsheets"), sheets);
        if (!decks.empty()) opts.AddFilter(Tr("Presentations"), decks);
    }

    void UltraCanvasFileLoader::AddPresentationLoadTypes(FileDialogOptions& opts) {
        std::vector<MediaFormatInfo> formats;
        std::vector<std::string> all;
        for (const MediaFormatInfo& format : GetSupportedFormats(MediaFormatCategory::Document)) {
            if (!format.canLoad || !IsDeckExtension(format.extension)) continue;
            formats.push_back(format);
            for (const std::string& ext : ExtensionsOf(format)) all.push_back(ext);
        }
        if (all.empty()) return;
        opts.AddFilter(Tr("Presentations"), all);
        for (const MediaFormatInfo& format : formats) opts.AddFilter(format.description, ExtensionsOf(format));
    }

    void UltraCanvasFileLoader::AddPresentationSaveTypes(FileDialogOptions& opts) {
        std::vector<MediaFormatInfo> pptx, odp;
        for (const MediaFormatInfo& format : GetSupportedFormats(MediaFormatCategory::Document)) {
            if (!format.canSave || IsTemplateExtension(format.extension)) continue;
            if (IsPptxExtension(format.extension)) pptx.push_back(format);
            else if (IsOdpExtension(format.extension)) odp.push_back(format);
        }
        for (const auto& format : pptx) opts.AddFilter(format.description, ExtensionsOf(format));
        for (const auto& format : odp) opts.AddFilter(format.description, ExtensionsOf(format));
        PutDefaultTypeFirst(opts);
    }

    void UltraCanvasFileLoader::AddSpreadsheetSaveTypes(FileDialogOptions& opts) {
        for (const MediaFormatInfo& format : GetSupportedFormats(MediaFormatCategory::Spreadsheet))
            if (format.canSave && !IsTemplateExtension(format.extension))
                opts.AddFilter(format.description, ExtensionsOf(format));
        PutDefaultTypeFirst(opts);
    }

    // ===== OFFICE TEMPLATES =====

    namespace {
        // What a package says it is when its name does not: an OpenDocument
        // "...-template" mimetype, or an Office Open XML main part whose
        // content type is a template's.
        bool IsTemplatePackage(const std::string& filePath) {
            UCZipPackageReader zip;
            if (!zip.Open(filePath)) return false;
            std::string mimetype;
            if (zip.ReadEntry("mimetype", mimetype))
                return mimetype.find("opendocument.") != std::string::npos &&
                       mimetype.find("-template") != std::string::npos;
            std::string types;
            if (!zip.ReadEntry("[Content_Types].xml", types)) return false;
            return types.find("ml.template.main+xml") != std::string::npos ||            // .dotx, .xltx, .potx
                   types.find("macroEnabledTemplate.main+xml") != std::string::npos ||   // .dotm
                   types.find(".template.macroEnabled.main+xml") != std::string::npos;   // .xltm, .potm
        }
    } // namespace

    bool UltraCanvasFileLoader::IsOfficeTemplate(const std::string& filePath) {
        const std::string ext = LowerExtensionOf(filePath);
        if (IsTemplateExtension(ext)) return true;
        // A known type of document that is no template says so by its name;
        // only a file without one is looked into.
        if (IsDeckExtension(ext) || IsSpreadsheetExtension(ext) || IsDocumentExtension(ext)) return false;
        return IsTemplatePackage(filePath);
    }

    bool UltraCanvasFileLoader::IsOfficeTemplateExtension(const std::string& extensionOrPath) {
        return IsTemplateExtension(LowerExtensionOf(extensionOrPath));
    }

    void UltraCanvasFileLoader::AddOfficeTemplateSaveTypes(FileDialogOptions& opts, OfficeDocumentKind kind) {
        const MediaFormatCategory category =
            kind == OfficeDocumentKind::Spreadsheet ? MediaFormatCategory::Spreadsheet : MediaFormatCategory::Document;
        for (const MediaFormatInfo& format : GetSupportedFormats(category)) {
            if (!format.canSave || !IsTemplateExtension(format.extension)) continue;
            const bool fits = kind == OfficeDocumentKind::Spreadsheet  ? IsSpreadsheetTemplateExtension(format.extension)
                            : kind == OfficeDocumentKind::Presentation ? IsDeckTemplateExtension(format.extension)
                            : kind == OfficeDocumentKind::Document     ? IsWordTemplateExtension(format.extension)
                                                                       : false;
            if (fits) opts.AddFilter(format.description, ExtensionsOf(format));
        }
        PutDefaultTypeFirst(opts);
    }

    void UltraCanvasFileLoader::OpenTextDocument(
            const FileDialogOptions& opts,
            std::function<void(const FileLoadResult&, std::shared_ptr<UCRichDocument>)> onResult) {

        FileDialogOptions effective = opts;
        if (effective.title.empty()) effective.title = "Open Document";
        if (effective.filters.empty()) {
            AddTextDocumentLoadTypes(effective);
            effective.AddFilter("All files (*.*)", "*");
        }

        UltraCanvasWindowBase* parent = effective.parentWindow;
        OpenFileDialog(effective, [onResult, parent](DialogResult r, const std::string& path) {
            if (r != DialogResult::OK || path.empty()) {
                FileLoadResult loadResult;
                loadResult.dialogResult = r;
                if (onResult) onResult(loadResult, nullptr);
                return;
            }
            RequestDocumentPassword(path, parent,
                [onResult, path](bool proceed, const std::string& password) {
                    FileLoadResult loadResult;
                    loadResult.dialogResult = proceed ? DialogResult::OK : DialogResult::Cancel;
                    std::shared_ptr<UCRichDocument> document;
                    if (proceed) document = LoadTextDocument(path, loadResult.loadError, password);
                    if (onResult) onResult(loadResult, document);
                });
        });
    }

    namespace {
        // One round of RequestDocumentPassword's prompt; `notice` (the last
        // attempt's error) heads the prompt after a wrong password.
        void AskDocumentPassword(const std::string& filePath, UltraCanvasWindowBase* parent,
                                 const std::string& notice,
                                 std::function<void(bool, const std::string&)> onResult) {
            const std::string name = PathToUtf8(PathFromUtf8(filePath).filename());
            const std::string prompt = (notice.empty() ? std::string() : notice + ".\n") +
                                       "\"" + name + "\" is password-protected. Password:";
            InputDialogConfig ask;
            ask.title = "Password";
            ask.inputLabel = prompt;
            ask.inputType = InputType::Password;
            // The lock UltraViewer's Unlock shows, centred above the field.
            ask.iconAboveInput = NormalizePath(GetResourcesDir() + "media/icons/unlock.svg");
            UltraCanvasDialogManager::ShowInputDialog(ask,
                [filePath, parent, onResult](DialogResult result, const std::string& password) {
                    if (result != DialogResult::OK) {
                        onResult(false, "");
                        return;
                    }
                    std::string error;
                    switch (CheckOfficePassword(filePath, password, error)) {
                        case OfficeDecryptStatus::WrongPassword:
                        case OfficeDecryptStatus::PasswordRequired:
                            AskDocumentPassword(filePath, parent, error, onResult);
                            return;
                        default:
                            // Right, or a failure the loader reports in its own words.
                            onResult(true, password);
                            return;
                    }
                }, parent);
        }
    } // namespace

    namespace {
        // One round of RequestNewDocumentPassword: the password, then the
        // same again; `notice` heads the first prompt after a failed round.
        void AskNewDocumentPassword(UltraCanvasWindowBase* parent, const std::string& notice,
                                    std::function<void(bool, const std::string&)> onResult) {
            const std::string prompt = (notice.empty() ? std::string() : notice + "\n") +
                                       "Password to protect the file with:";
            UltraCanvasDialogManager::ShowInputDialog(prompt, "Save with Password", "", InputType::Password,
                [parent, onResult](DialogResult result, const std::string& password) {
                    if (result != DialogResult::OK) {
                        onResult(false, "");
                        return;
                    }
                    if (password.empty()) {
                        AskNewDocumentPassword(parent, "The password cannot be empty.", onResult);
                        return;
                    }
                    UltraCanvasDialogManager::ShowInputDialog("Type the password again:", "Save with Password", "",
                        InputType::Password,
                        [parent, onResult, password](DialogResult again, const std::string& repeated) {
                            if (again != DialogResult::OK) {
                                onResult(false, "");
                            } else if (repeated != password) {
                                AskNewDocumentPassword(parent, "The two passwords differ.", onResult);
                            } else {
                                onResult(true, password);
                            }
                        }, parent);
                }, parent);
        }
    } // namespace

    void UltraCanvasFileLoader::RequestNewDocumentPassword(
            UltraCanvasWindowBase* parent,
            std::function<void(bool proceed, const std::string& password)> onResult) {
        if (onResult) AskNewDocumentPassword(parent, "", std::move(onResult));
    }

    void UltraCanvasFileLoader::RequestDocumentPassword(
            const std::string& filePath, UltraCanvasWindowBase* parent,
            std::function<void(bool proceed, const std::string& password)> onResult) {
        if (!onResult) return;
        // With no password the check stops at the header: PasswordRequired
        // for a file it can open, without deriving any key.
        std::string error;
        if (CheckOfficePassword(filePath, "", error) == OfficeDecryptStatus::PasswordRequired) {
            AskDocumentPassword(filePath, parent, "", std::move(onResult));
        } else {
            onResult(true, "");
        }
    }

    // ===== PICTURES READ UPRIGHT =====
    // See the header. On by default: a photo is read as it is shown.
    namespace {
        std::atomic<bool> g_readImagesUpright{true};
    }

    void UltraCanvasFileLoader::SetReadImagesUpright(bool upright) {
        g_readImagesUpright.store(upright);
    }

    bool UltraCanvasFileLoader::GetReadImagesUpright() {
        return g_readImagesUpright.load();
    }

#ifdef HAS_LIBVIPS
    vips::VImage UltraCanvasFileLoader::OrientDecodedImage(vips::VImage image, bool sequential) {
        if (!g_readImagesUpright.load() || !image.get_image()) return image;
        if (!image.get_typeof(VIPS_META_ORIENTATION)) return image;
        const int orientation = image.get_int(VIPS_META_ORIENTATION);
        if (orientation < 2 || orientation > 8) return image;
        // A sequential image is read top to bottom once; a turn reads it by
        // columns ("out of order read"), so it is turned in memory.
        if (sequential) image = image.copy_memory();
        return image.autorot();
    }
#endif

#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__) && !defined(ULTRACANVAS_IOS)
    // The shared desktop definition of a UltraCanvasNativeDialogs static.
    //
    // It lives here rather than being copied into each OS/<platform> dialogs
    // file because on every desktop backend it is the same two steps - ask for
    // a path, write the bytes - and there is nothing platform-specific left to
    // vary. Android needs a genuinely different implementation (the Storage
    // Access Framework never yields a path), so it defines its own in
    // OS/Android/UltraCanvasAndroidNativeDialogs.cpp and this one is compiled
    // out. WebAssembly likewise: a page cannot write to the user's disk, so
    // OS/WASM/UltraCanvasWASMNativeDialogs.cpp hands the bytes to the
    // browser's download manager instead. And iOS, whose sandbox has no path
    // outside the app to write to: OS/iOS/UltraCanvasiOSNativeDialogs.mm
    // exports the bytes through the document picker.
    bool UltraCanvasNativeDialogs::SaveContent(const void* data, std::size_t size,
                                               const FileDialogOptions& options) {
        if (!data && size > 0) return false;

        const std::string path = SaveFile(options);
        if (path.empty()) return false;   // user cancelled

        std::ofstream out(UltraCanvas::PathFromUtf8(path), std::ios::binary | std::ios::trunc);
        if (!out) return false;
        if (size > 0) {
            out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
        }
        out.close();
        return out.good();
    }
#endif

} // namespace UltraCanvas
