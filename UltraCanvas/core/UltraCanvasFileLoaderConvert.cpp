// core/UltraCanvasFileLoaderConvert.cpp
// UltraCanvasFileLoader::ConvertFile - a file of any kind saved as a similar
// type: what kind it is, the types that kind can be written as, and the
// reader and writer for each pair. Every one of them is FileLoader's own or
// one it already stands on (the word-processing readers and writers, the
// workbook, the deck model, the print pages' PDF, the HTML importer, the
// e-book engines, the model seam, the image writer); nothing here parses a
// format.
// Version: 1.0.0
// Last Modified: 2026-12-24
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasCSVImport.h"            // CSVDecodeToUtf8: a text file's bytes as UTF-8
#include "UltraCanvasMediaCodecRegistry.h"
#include "UltraCanvasModelPreview.h"         // ConvertModelFile
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasPresentationOdp.h"
#include "UltraCanvasPresentationPpt.h"
#include "UltraCanvasPresentationPptx.h"
#include "UltraCanvasPresentationPrint.h"    // a deck's slides as a PDF
#include "UltraCanvasRasterDocument.h"
#include "UltraCanvasRichDocument.h"
#include "UltraCanvasRichTextEdit.h"         // a document's pages as a PDF
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasSpreadsheetPrint.h"     // a sheet's pages as a PDF
#include "UltraCanvasSupportedFormats.h"
#include "UltraCanvasTextUtils.h"            // IsWellFormedUtf8
#include "UltraCanvasUCDContainer.h"         // whether a .ucd holds an image
#include "Documents/eBook/IEBookEngine.h"
#include "Documents/eBook/TXTEngine.h"       // RegisterBuiltinEBookEngines (idempotent)
#include "HTMLReader/HTMLPageLoader.h"       // DetectCharset
#include "HTMLReader/HTMLParser.h"           // a page's title
#include "HTMLReader/HTMLRichDocumentImporter.h"
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"
#include "UltraLocalisation/UltraLocalisation.h"
#ifdef ULTRACANVAS_HAS_NET
#include "UltraNet/UltraNetMime.h"           // UltraNet_ConvertToUtf8: a page's charset
#endif

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <utility>

namespace UltraCanvas {

    namespace {
        enum class FileKind {
            OwnTypeOnly,     // a font, a message, anything nothing here reads
            Document,        // a word-processing document (.tex too)
            Text,            // Markdown, plain text, source code, a log
            WebPage,
            EBook,
            Presentation,
            Pdf,
            Spreadsheet,
            Model,
            Picture,
            LayeredPicture,
            Drawing,
            Sound,
            Film
        };

        // One entry of the Save dialog: a type, by the extensions it is
        // written under.
        struct SaveType {
            std::string description;
            std::vector<std::string> extensions;
        };

        std::string LowerExtensionOf(const std::string& path) {
            std::string ext = PathToUtf8(PathFromUtf8(path).extension());
            if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return ext;
        }

        // "docx", ".DOCX" or a whole path.
        std::string TypeOf(const std::string& extensionOrPath) {
            const std::string ext = LowerExtensionOf(extensionOrPath);
            if (!ext.empty()) return ext;
            std::string bare = extensionOrPath;
            if (!bare.empty() && bare[0] == '.') bare.erase(0, 1);
            if (bare.find_first_of("/\\") != std::string::npos) return std::string();   // a path without one
            std::transform(bare.begin(), bare.end(), bare.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return bare;
        }

        bool OneOf(const std::string& ext, std::initializer_list<const char*> list) {
            return std::any_of(list.begin(), list.end(), [&ext](const char* known) { return ext == known; });
        }

        std::string StemOf(const std::string& path) { return PathToUtf8(PathFromUtf8(path).stem()); }

        // Two names of one format: the file is copied, never read and
        // written again, which could only lose something.
        bool SameType(const std::string& a, const std::string& b) {
            if (a == b) return true;
            static const std::vector<std::vector<std::string>> kinds = {
                { "html", "htm" }, { "md", "markdown" }, { "jpg", "jpeg", "jfif" }, { "tif", "tiff" },
                { "heic", "heif" }, { "step", "stp", "p21" }, { "igs", "iges" }, { "wrl", "vrml", "x3dv" },
            };
            for (const auto& names : kinds)
                if (std::find(names.begin(), names.end(), a) != names.end() &&
                    std::find(names.begin(), names.end(), b) != names.end())
                    return true;
            return false;
        }

        bool IsWebPageExtension(const std::string& ext) {
            return OneOf(ext, { "html", "htm", "xhtml", "xht", "shtml" });
        }
        // Text a person wrote as text: paragraphs. Any other text file is
        // code or data, whose lines and columns mean something.
        bool IsProseExtension(const std::string& ext) { return OneOf(ext, { "txt", "text", "md", "markdown" }); }

        FileKind KindOf(const std::string& path) {
            const std::string ext = LowerExtensionOf(path);
            if (ext == "pdf") return FileKind::Pdf;
            if (IsProseExtension(ext)) return FileKind::Text;
            if (IsWebPageExtension(ext)) return FileKind::WebPage;
            // Mail and saved pages are packages of parts, not text to convert.
            if (OneOf(ext, { "eml", "emlx", "msg", "mht", "mhtml" })) return FileKind::OwnTypeOnly;
            if (UCRasterDocument::IsProjectFile(path)) {
                // A .ucd is a container of many contents; only an image is one here.
                if (!UCRasterDocument::IsUCDFile(path)) return FileKind::LayeredPicture;
                UCD::Header header;
                std::vector<uint8_t> thumbnail;
                std::string error;
                UCD::ReadHeaderAndThumbnail(path, header, thumbnail, error);
                return header.descriptor == "UCBitmap" ? FileKind::LayeredPicture : FileKind::OwnTypeOnly;
            }
            switch (UltraCanvasFileLoader::DetectOfficeDocumentKind(path)) {
                case UltraCanvasFileLoader::OfficeDocumentKind::Document:     return FileKind::Document;
                case UltraCanvasFileLoader::OfficeDocumentKind::Spreadsheet:  return FileKind::Spreadsheet;
                case UltraCanvasFileLoader::OfficeDocumentKind::Presentation: return FileKind::Presentation;
                case UltraCanvasFileLoader::OfficeDocumentKind::Unknown:      break;
            }
            if (ext.empty()) {
                return UltraCanvasFileLoader::GetTextExtractionMethod(path) ==
                                       UltraCanvasFileLoader::TextExtractionMethod::PlainText
                               ? FileKind::Text
                               : FileKind::OwnTypeOnly;
            }
            RegisterBuiltinEBookEngines();
            const std::vector<std::string> books = GetRegisteredEBookExtensions();
            if (std::find(books.begin(), books.end(), ext) != books.end()) return FileKind::EBook;
            if (CanPreviewModelExtension(ext)) return FileKind::Model;
            if (UltraCanvasFileLoader::CanLoadVectorDocument(path)) return FileKind::Drawing;
            if (CanDecodeMediaFile(MediaCodecKind::Video, path)) return FileKind::Film;
            if (CanDecodeMediaFile(MediaCodecKind::Audio, path)) return FileKind::Sound;
            if (UltraCanvasSupportedFormats::CanImagePipelineLoad(ext)) return FileKind::Picture;
            // Known, and none of the above (a font): nothing here reads it.
            if (UltraCanvasSupportedFormats::FindByExtension(ext)) return FileKind::OwnTypeOnly;
            return UltraCanvasFileLoader::GetTextExtractionMethod(path) ==
                                   UltraCanvasFileLoader::TextExtractionMethod::PlainText
                           ? FileKind::Text
                           : FileKind::OwnTypeOnly;
        }

        // ===== WHAT EACH KIND IS WRITTEN AS =====

        std::string Upper(std::string text) {
            std::transform(text.begin(), text.end(), text.begin(),
                           [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            return text;
        }

        // The inventory's name for a type ("OpenDocument Text"), a model's,
        // else "XYZ File". A plugin's entry has no name of its own there.
        std::string TypeName(const std::string& ext) {
            static const std::vector<std::pair<const char*, const char*>> models = {
                { "stl", "STL 3D model" },           { "obj", "Wavefront OBJ 3D model" },
                { "ply", "PLY 3D model" },           { "3ds", "3D Studio model" },
                { "dae", "COLLADA 3D model" },       { "step", "STEP CAD model" },
                { "igs", "IGES CAD model" },         { "x3d", "X3D scene" },
                { "wrl", "VRML scene" },             { "pdf", "Portable Document Format" },
            };
            for (const auto& [type, name] : models)
                if (SameType(ext, type)) return name;
            const std::optional<MediaFormatInfo> known = UltraCanvasSupportedFormats::FindByExtension(ext);
            if (known && known->description.rfind(known->extension + " (", 0) != 0) return known->description;
            return TrF("{0} File", Upper(ext));
        }

        void AddType(std::vector<SaveType>& types, std::vector<std::string> extensions) {
            types.push_back({ TypeName(extensions.front()), std::move(extensions) });
        }

        // A Save dialog's own list for a kind that has one, taken over.
        void AddTypesOf(std::vector<SaveType>& types, const FileDialogOptions& listed) {
            for (const FileFilter& filter : listed.filters) types.push_back({ filter.description, filter.extensions });
        }

        std::vector<SaveType> SaveTypesFor(const std::string& path) {
            std::vector<SaveType> types;
            const FileKind kind = KindOf(path);
            switch (kind) {
                case FileKind::Document:
                case FileKind::Text:
                case FileKind::WebPage:
                case FileKind::EBook:
                    AddType(types, { "odt" });
                    AddType(types, { "docx" });
                    AddType(types, { "pdf" });
                    AddType(types, { "html", "htm" });
                    AddType(types, { "md", "markdown" });
                    AddType(types, { "txt" });
                    break;
                case FileKind::Presentation:
                    AddType(types, { "pptx", "ppsx" });
                    AddType(types, { "odp", "fodp" });
                    AddType(types, { "pdf" });
                    AddType(types, { "html", "htm" });
                    AddType(types, { "md", "markdown" });
                    AddType(types, { "txt" });
                    break;
                case FileKind::Pdf:
                    if (UltraCanvasFileLoader::CanExtractText(path)) AddType(types, { "txt" });
                    break;
                case FileKind::Spreadsheet:
                    for (const char* ext : { "ods", "xlsx", "csv", "tsv", "pdf" }) AddType(types, { ext });
                    break;
                case FileKind::Model: {
                    // Names of one format together: .step and .stp are one entry.
                    for (const std::string& ext : WritableModelExtensions()) {
                        const auto same = std::find_if(types.begin(), types.end(), [&ext](const SaveType& type) {
                            return SameType(type.extensions.front(), ext);
                        });
                        if (same != types.end()) same->extensions.push_back(ext);
                        else AddType(types, { ext });
                    }
                    break;
                }
                case FileKind::Drawing:
                    for (const std::string& ext : UltraCanvasFileLoader::GetVectorSaveExtensions())
                        AddType(types, { ext });
                    [[fallthrough]];
                case FileKind::Picture:
                case FileKind::LayeredPicture: {
                    FileDialogOptions listed;
                    if (kind == FileKind::LayeredPicture)
                        UltraCanvasFileLoader::AddSaveTypes(listed, MediaFormatCategory::LayeredImage);
                    UltraCanvasFileLoader::AddImageSaveTypes(listed);
                    AddTypesOf(types, listed);
                    break;
                }
                case FileKind::Sound: {
                    FileDialogOptions listed;
                    UltraCanvasFileLoader::AddSaveTypes(listed, MediaFormatCategory::Audio);
                    AddTypesOf(types, listed);
                    break;
                }
                case FileKind::Film: {
                    FileDialogOptions listed;
                    UltraCanvasFileLoader::AddVideoSaveTypes(listed);
                    AddTypesOf(types, listed);
                    break;
                }
                case FileKind::OwnTypeOnly: break;
            }

            // The file's own type first, its own extension at the head: a
            // Save dialog opens on it. One only copied goes by that name alone.
            const std::string own = LowerExtensionOf(path);
            if (own.empty()) return types;
            for (size_t i = 0; i < types.size(); ++i) {
                auto& names = types[i].extensions;
                const auto at = std::find(names.begin(), names.end(), own);
                if (at == names.end()) continue;
                std::rotate(names.begin(), at, at + 1);
                std::rotate(types.begin(), types.begin() + static_cast<std::ptrdiff_t>(i),
                            types.begin() + static_cast<std::ptrdiff_t>(i) + 1);
                return types;
            }
            types.insert(types.begin(), { TypeName(own), { own } });
            return types;
        }

        // ===== READING =====

        bool ReadBytes(const std::string& path, std::vector<uint8_t>& bytes, std::string& error) {
            FileBytesResult read = UltraCanvasFileLoader::LoadFile(path, false);
            if (!read.success) {
                error = read.error.empty() ? Tr("The file could not be read.") : read.error;
                return false;
            }
            bytes = std::move(read.bytes);
            return true;
        }

        bool WriteText(const std::string& path, const std::string& text, std::string& error) {
            return UltraCanvasFileLoader::SaveFile(path, std::vector<uint8_t>(text.begin(), text.end()), error);
        }

        // The text in its charset as UTF-8, without a byte-order mark.
        std::string TextOf(const std::vector<uint8_t>& bytes, bool webPage) {
            const std::string raw(bytes.begin(), bytes.end());
            // A page names its charset; a text file does not, and one that
            // speaks of <meta charset=...> does not mean itself.
            std::string charset;
            if (webPage) {
                charset = HTML::PageLoader::DetectCharset(bytes, std::string());
            } else {
                const std::vector<uint8_t> head(bytes.begin(), bytes.begin() + std::min<size_t>(bytes.size(), 3));
                charset = HTML::PageLoader::DetectCharset(head, std::string());
                if (charset != "utf-16le" && charset != "utf-16be")
                    charset = IsWellFormedUtf8(raw) ? "utf-8" : "windows-1252";
            }
            std::transform(charset.begin(), charset.end(), charset.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            using Encoding = CSVImportOptions::Encoding;
            if (charset == "utf-16le") return CSVDecodeToUtf8(raw, Encoding::UTF16LE);
            if (charset == "utf-16be") return CSVDecodeToUtf8(raw, Encoding::UTF16BE);
            if (charset == "utf-8" || charset == "utf8") return CSVDecodeToUtf8(raw, Encoding::UTF8);
#ifdef ULTRACANVAS_HAS_NET
            return UltraNet_ConvertToUtf8(raw, charset);
#else
            return CSVDecodeToUtf8(raw, Encoding::Windows1252);
#endif
        }

        std::vector<std::string> LinesOf(const std::string& text) {
            std::vector<std::string> lines(1);
            for (size_t i = 0; i < text.size(); ++i) {
                if (text[i] == '\r') {
                    if (i + 1 < text.size() && text[i + 1] == '\n') continue;
                    lines.emplace_back();
                } else if (text[i] == '\n') {
                    lines.emplace_back();
                } else {
                    lines.back() += text[i];
                }
            }
            if (lines.size() > 1 && lines.back().empty()) lines.pop_back();   // the newline that ends the file
            return lines;
        }

        // Plain text as it stands: a paragraph per line. Not Markdown -
        // "# 1" and "2 * 3 * 4" in a .txt are what they say.
        UCRichDocument DocumentOfPlainText(const std::string& text) {
            UCRichDocument document;
            for (std::string& line : LinesOf(text)) {
                RichDocBlock block;
                if (!line.empty()) {
                    RichTextRun run;
                    run.text = std::move(line);
                    block.runs.push_back(std::move(run));
                }
                document.blocks.push_back(std::move(block));
            }
            return document;
        }

        // Source code or data as one listing, its lines and columns kept.
        UCRichDocument DocumentOfListing(const std::string& text, const std::string& language) {
            UCRichDocument document;
            RichDocBlock block;
            block.type = RichBlockType::CodeBlock;
            block.codeLanguage = language;
            for (std::string& line : LinesOf(text)) {
                RichTextRun run;
                run.text = std::move(line);
                run.lineBreakBefore = !block.runs.empty();
                block.runs.push_back(std::move(run));
            }
            document.blocks.push_back(std::move(block));
            return document;
        }

        // %XX escapes undone.
        std::string PercentDecoded(const std::string& text) {
            const auto hex = [](char c) {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            std::string out;
            for (size_t i = 0; i < text.size(); ++i) {
                if (text[i] == '%' && i + 2 < text.size() && hex(text[i + 1]) >= 0 && hex(text[i + 2]) >= 0) {
                    out += static_cast<char>(hex(text[i + 1]) * 16 + hex(text[i + 2]));
                    i += 2;
                } else {
                    out += text[i];
                }
            }
            return out;
        }

        // A picture of a page on this computer, found beside it. Nothing is
        // fetched, and only a file that is a picture goes into the copy: a
        // page from a stranger must not carry another file of this computer
        // off in it.
        bool LocalPicture(const std::filesystem::path& folder, const std::string& src, HTMLRichImportImage& out) {
            const std::string reference = PercentDecoded(src.substr(0, src.find_first_of("?#")));
            if (reference.empty() || reference[0] == '/' || reference[0] == '\\' ||
                reference.find(':') != std::string::npos)
                return false;
            std::error_code ec;
            const std::filesystem::path file = folder / PathFromUtf8(reference);
            if (!std::filesystem::is_regular_file(file, ec)) return false;
            std::string error;
            if (!ReadBytes(PathToUtf8(file), out.data, error)) return false;
            int width = 0, height = 0;
            UCRichDocument::SniffImagePixelSize(out.data, width, height);
            return width > 0 && height > 0;
        }

        bool ReadWebPage(const std::string& path, UCRichDocument& document, std::string& error) {
            std::vector<uint8_t> bytes;
            if (!ReadBytes(path, bytes, error)) return false;
            const std::string html = TextOf(bytes, true);
            HTMLRichImportOptions options;
            options.preAsCodeBlock = true;
            options.resolveImage = [folder = PathFromUtf8(path).parent_path()](const std::string& src,
                                                                              HTMLRichImportImage& out) {
                return LocalPicture(folder, src, out);
            };
            document = ImportHTMLToRichDocument(html, options);
            if (document.metadata.title.empty()) document.metadata.title = HTML::Parser().Parse(html).title;
            return true;
        }

        bool ReadEBook(const std::string& path, UCRichDocument& document, std::string& error) {
            RegisterBuiltinEBookEngines();
            const std::shared_ptr<IEBookEngine> book = CreateEBookEngineForFile(path);
            if (!book || !book->LoadFromFile(path)) {
                error = book && !book->GetLastError().empty() ? book->GetLastError() : Tr("The file could not be read.");
                return false;
            }
            const std::string css = book->GetStylesheets();
            for (int i = 0; i < book->GetChapterCount(); ++i) {
                const EBookChapter chapter = book->GetChapter(i);
                HTMLRichImportOptions options;
                options.preAsCodeBlock = true;
                options.resolveImage = [&book, &chapter](const std::string& src, HTMLRichImportImage& out) {
                    out.data = book->GetResource(ResolveEBookHref(chapter.href, src));
                    return !out.data.empty();
                };
                const size_t before = document.blocks.size();
                AppendHTMLToRichDocument(document, "<style>" + css + "</style>" + chapter.content, options);
                if (before > 0 && document.blocks.size() > before) {
                    RichDocBlock newPage;
                    newPage.type = RichBlockType::PageBreak;
                    document.blocks.insert(document.blocks.begin() + static_cast<std::ptrdiff_t>(before), newPage);
                }
            }
            if (document.blocks.empty()) {
                error = Tr("The document could not be read.");
                return false;
            }
            const EBookMetadata& about = book->GetMetadata();
            document.metadata.title = about.title;
            for (const std::string& author : about.authors)
                document.metadata.author += (document.metadata.author.empty() ? "" : ", ") + author;
            return true;
        }

        // The file as a document that is written on as any of the document
        // types.
        bool ReadDocument(const std::string& path, FileKind kind, const std::string& password,
                          UCRichDocument& document, std::string& error) {
            if (kind == FileKind::WebPage) return ReadWebPage(path, document, error);
            if (kind == FileKind::EBook) return ReadEBook(path, document, error);
            const std::string ext = LowerExtensionOf(path);
            // A LaTeX file that is no document (a macro file, one formula)
            // is source like any other.
            const bool bareLaTeX = kind == FileKind::Document &&
                                   WordDocumentFormatFromExtension(ext) == WordDocumentFormat::LaTeX &&
                                   DetectWordDocumentFormat(path) == WordDocumentFormat::Unknown;
            if ((kind == FileKind::Text && !SameType(ext, "md")) || bareLaTeX) {
                std::vector<uint8_t> bytes;
                if (!ReadBytes(path, bytes, error)) return false;
                const std::string text = TextOf(bytes, false);
                document = IsProseExtension(ext) || ext.empty() ? DocumentOfPlainText(text)
                                                                : DocumentOfListing(text, ext);
                return true;
            }
            const std::shared_ptr<UCRichDocument> read =
                    UltraCanvasFileLoader::LoadTextDocument(path, error, password);
            if (!read) {
                if (error.empty()) error = Tr("The document could not be read.");
                return false;
            }
            document = std::move(*read);
            return true;
        }

        // ===== WRITING =====

        std::string EscapedHtml(const std::string& text) {
            std::string out;
            for (char c : text) {
                if (c == '&') out += "&amp;";
                else if (c == '<') out += "&lt;";
                else if (c == '>') out += "&gt;";
                else out += c;
            }
            return out;
        }

        bool WriteDocument(const UCRichDocument& document, const std::string& target, const std::string& type,
                           const std::string& password, std::string& error) {
            if (type == "pdf") {
                // Laid out as it prints, by an element that is never shown.
                auto layout = std::make_shared<UltraCanvasRichTextEdit>("FileLoaderConvert", 0, 0, 1, 1);
                layout->SetShowFontNotice(false);
                layout->SetDocument(std::make_shared<UCRichDocument>(document));
                std::vector<uint8_t> pdf;
                return layout->ExportToPdf(pdf, error) && UltraCanvasFileLoader::SaveFile(target, pdf, error);
            }
            if (SameType(type, "html")) {
                const std::string title = document.metadata.title.empty() ? StemOf(target) : document.metadata.title;
                return WriteText(target,
                                 "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<title>" +
                                         EscapedHtml(title) + "</title>\n</head>\n<body>\n" + document.ToHTML() +
                                         "</body>\n</html>\n",
                                 error);
            }
            if (SameType(type, "md")) return WriteText(target, document.ToMarkdown(), error);
            if (type == "txt") return WriteText(target, document.ToPlainText(), error);
            return UltraCanvasFileLoader::SaveTextDocument(
                    document, target, error,
                    UltraCanvasFileLoader::CanSaveWithPassword(type) ? password : std::string());
        }

        bool ConvertPresentation(const std::string& source, const std::string& target, const std::string& type,
                                 const std::string& password, std::string& error) {
            if (type != "pdf" && !IsPptxExtension(type) && !IsOdpExtension(type)) {
                UCRichDocument outline;
                return ReadDocument(source, FileKind::Presentation, password, outline, error) &&
                       WriteDocument(outline, target, type, password, error);
            }
            PptxPresentation deck;
            if (!UltraCanvasFileLoader::LoadPresentation(source, deck, error, password, true)) return false;
            if (type != "pdf")
                return UltraCanvasFileLoader::SavePresentation(
                        deck, target, error,
                        UltraCanvasFileLoader::CanSaveWithPassword(type) ? password : std::string());
            PresentationPrintPages slides(deck);
            std::vector<uint8_t> pdf;
            return slides.ExportPdf(pdf, error) && UltraCanvasFileLoader::SaveFile(target, pdf, error);
        }

        bool ConvertPicture(const std::string& source, const std::string& target, const std::string& password,
                            std::string& error) {
            UCRasterDocument picture;
            const bool read = UCRasterDocument::IsUCDFile(source) ? picture.LoadUCD(source, error, password)
                                                                  : picture.LoadFromFile(source, error);
            return read && picture.SaveToFile(target, error);
        }

        bool CopyFileBytes(const std::string& source, const std::string& target, std::string& error) {
            std::error_code ec;
            const std::filesystem::path from = PathFromUtf8(source), to = PathFromUtf8(target);
            if (from == to || std::filesystem::equivalent(from, to, ec)) return true;   // saved over itself
            std::vector<uint8_t> bytes;
            return ReadBytes(source, bytes, error) && UltraCanvasFileLoader::SaveFile(target, bytes, error);
        }
    } // namespace

    std::vector<std::string> UltraCanvasFileLoader::GetConversionExtensions(const std::string& sourcePath) {
        std::vector<std::string> extensions;
        for (const SaveType& type : SaveTypesFor(sourcePath))
            for (const std::string& ext : type.extensions)
                if (std::find(extensions.begin(), extensions.end(), ext) == extensions.end()) extensions.push_back(ext);
        return extensions;
    }

    bool UltraCanvasFileLoader::CanConvertFile(const std::string& sourcePath,
                                               const std::string& targetExtensionOrPath) {
        const std::string type = TypeOf(targetExtensionOrPath);
        if (SameType(LowerExtensionOf(sourcePath), type)) return true;
        const std::vector<std::string> writable = GetConversionExtensions(sourcePath);
        return std::find(writable.begin(), writable.end(), type) != writable.end();
    }

    void UltraCanvasFileLoader::AddConversionSaveTypes(FileDialogOptions& opts, const std::string& sourcePath) {
        for (const SaveType& type : SaveTypesFor(sourcePath)) opts.AddFilter(type.description, type.extensions);
    }

    bool UltraCanvasFileLoader::CanSaveWithPassword(const std::string& extensionOrPath) {
        const std::string type = TypeOf(extensionOrPath);
        // (The macro-enabled word and sheet templates are read, not written.)
        return OneOf(type, { "docx", "dotx", "xlsx", "xltx", "ucd" }) || IsPptxExtension(type);
    }

    bool UltraCanvasFileLoader::SaveSpreadsheet(UltraCanvasSpreadsheet& workbook, const std::string& filePath,
                                                std::string& outError, const std::string& password) {
        outError.clear();
        if (LowerExtensionOf(filePath) == "pdf") {
            if (!password.empty()) {
                outError = "A PDF is written without a password: " + filePath;
                return false;
            }
            const std::shared_ptr<SpreadsheetPrintPages> pages = CreateSpreadsheetPrintPages(workbook);
            std::vector<uint8_t> pdf;
            if (!pages) {
                outError = Tr("The spreadsheet could not be read.");   // (a workbook without a sheet)
                return false;
            }
            return pages->ExportPdf(pdf, outError) && SaveFile(filePath, pdf, outError);
        }
        if (workbook.SaveToFile(filePath, password)) return true;
        outError = workbook.GetLastError();
        if (outError.empty()) outError = "The spreadsheet could not be written: " + filePath;
        return false;
    }

    bool UltraCanvasFileLoader::ConvertFile(const std::string& sourcePath, const std::string& targetPath,
                                            std::string& outError, const std::string& password) {
        outError.clear();
        const std::string from = LowerExtensionOf(sourcePath), type = LowerExtensionOf(targetPath);
        if (SameType(from, type)) return CopyFileBytes(sourcePath, targetPath, outError);
        if (!CanConvertFile(sourcePath, targetPath)) {
            outError = type.empty() ? Tr("The file name has no extension, so there is no format to save it in. "
                                         "Add one, such as .png, or choose the file type.")
                                    : TrF("A .{0} file cannot be saved as .{1}.", from, type);
            return false;
        }
        const FileKind kind = KindOf(sourcePath);
        switch (kind) {
            case FileKind::Text:
                // A program or a log as .txt is the same text.
                if (type == "txt" && !IsProseExtension(from)) return CopyFileBytes(sourcePath, targetPath, outError);
                [[fallthrough]];
            case FileKind::Document:
            case FileKind::WebPage:
            case FileKind::EBook: {
                UCRichDocument document;
                return ReadDocument(sourcePath, kind, password, document, outError) &&
                       WriteDocument(document, targetPath, type, password, outError);
            }
            case FileKind::Presentation:
                return ConvertPresentation(sourcePath, targetPath, type, password, outError);
            case FileKind::Pdf: {
                const TextExtractionResult words = ExtractText(sourcePath, password);
                outError = words.error;
                if (!words.Ok()) return false;
                // A drawing, or a scan nothing here can read: an empty file
                // would look like a text saved.
                if (words.text.find_first_not_of(" \t\r\n\f") == std::string::npos) {
                    outError = Tr("No text was found");
                    return false;
                }
                return WriteText(targetPath, words.text + "\n", outError);
            }
            case FileKind::Spreadsheet: {
                UltraCanvasSpreadsheet workbook;
                if (!workbook.LoadFromFile(sourcePath, password)) {
                    outError = workbook.GetLastError().empty() ? Tr("The spreadsheet could not be read.")
                                                               : workbook.GetLastError();
                    return false;
                }
                return SaveSpreadsheet(workbook, targetPath, outError,
                                       CanSaveWithPassword(type) ? password : std::string());
            }
            case FileKind::Model: return ConvertModelFile(sourcePath, targetPath, outError);
            case FileKind::Picture:
            case FileKind::LayeredPicture: return ConvertPicture(sourcePath, targetPath, password, outError);
            case FileKind::Drawing: {
                const auto drawing = LoadVectorDocument(sourcePath, outError);
                return drawing && SaveVectorDocument(*drawing, targetPath, FileSaveImageSize(), outError);
            }
            case FileKind::Sound: return ConvertAudioFile(sourcePath, targetPath, outError);
            case FileKind::Film: return ConvertVideoFile(sourcePath, targetPath, outError);
            case FileKind::OwnTypeOnly: break;
        }
        return false;   // (CanConvertFile has refused these)
    }

} // namespace UltraCanvas
