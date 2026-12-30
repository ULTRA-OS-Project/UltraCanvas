// PixelFX/core/PixelFX.cpp
// Comprehensive bitmap processing module for UltraCanvas powered by libvips
// Version: 1.6.0 - Colour::Tint
// Version: 1.5.3 - ReleaseCachedFiles may be called from several threads
// Version: 1.5.2 - MetadataToText: its table heads and "No metadata." through Tr
// Version: 1.5.1 - LoadPdf: on a libvips older than 8.13, which has no pdfload
//                  "password", a protected PDF opens through poppler-glib
// Version: 1.5.0 - LoadPdf: a protected PDF's password (pdfload "password")
// Version: 1.4.0 - GetSupportedLoadFormats / GetSupportedSaveFormats are
//                  FileLoader's lists, not a fixed one; SaveGif through
//                  libvips' GIF saver, the framework's where it has none
// Version: 1.3.1 - Generate::CopyBlank passes its 0.0 without braces (-Wbraced-scalar-init;
//                 the same new_from_image(double) call)
// Version: 1.3.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "PixelFX/PixelFX.h"
#include "PixelFX/PixelFXMetadataDecode.h"
#include "UltraCanvasFileError.h"
#include "UltraCanvasFileLoader.h"              // the types Load and Save offer
#include "UltraCanvasImage.h"                   // VipsCanDecode
#include "UltraLocalisation/UltraLocalisation.h"
#include "../libspecific/Cairo/VipsQoiLoader.h"
#include "../libspecific/Cairo/VipsGifPlugin.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <mutex>
#include <set>
#include <sstream>
#include <vector>
#ifdef ULTRACANVAS_PDF_PASSWORD_POPPLER
#include <cstdint>
#include <cairo.h>
#include <poppler.h>                            // a protected PDF on a libvips < 8.13
#endif

namespace PixelFX {

// ===== STATIC STATE =====
    static bool g_Initialized = false;

// ============================================================================
// IMAGE CLASS IMPLEMENTATION (inherits from vips::VImage)
// ============================================================================

    PFXImage::PFXImage() : vips::VImage() {}

    PFXImage::PFXImage(const vips::VImage& vipsImage) : vips::VImage(vipsImage) {}

    PFXImage::PFXImage(vips::VImage&& vipsImage) : vips::VImage(std::move(vipsImage)) {}

    PFXImage::PFXImage(const PFXImage& other) : vips::VImage(other) {}

    PFXImage::PFXImage(PFXImage&& other) noexcept
            : vips::VImage(std::move(other)) {}

    PFXImage& PFXImage::operator=(const PFXImage& other) {
        if (this != &other) {
            vips::VImage::operator=(other);
        }
        return *this;
    }

    PFXImage& PFXImage::operator=(PFXImage&& other) noexcept {
        if (this != &other) {
            vips::VImage::operator=(std::move(other));
        }
        return *this;
    }

    PFXImage& PFXImage::operator=(const vips::VImage& vipsImage) {
        vips::VImage::operator=(vipsImage);
        return *this;
    }

// UltraCanvas-style accessors (PascalCase wrappers)
    int PFXImage::Width() const { return width(); }
    int PFXImage::Height() const { return height(); }
    int PFXImage::Bands() const { return bands(); }

    BandFormat PFXImage::GetFormat() const {
        return static_cast<BandFormat>(format());
    }

    Interpretation PFXImage::GetInterpretation() const {
        return static_cast<Interpretation>(interpretation());
    }

    double PFXImage::Xres() const { return xres(); }
    double PFXImage::Yres() const { return yres(); }

    size_t PFXImage::GetMemorySize() const {
        return static_cast<size_t>(width()) * height() * bands() * vips_format_sizeof(format());
    }

    bool PFXImage::IsValid() const {
        return get_image() != nullptr;
    }

    std::string PFXImage::GetSourceFilename() const {
        return filename();
    }

// Static factory methods
    PFXImage PFXImage::FromFile(const std::string& filename, AccessMode access) {
        ClearError();   // see FileIO::Save(): keep the reported cause scoped to this load
        try {
            PFXImage img(vips::VImage::new_from_file(filename.c_str(),
                                                     vips::VImage::option()->set("access", (int)access)));
            return img;
        } catch (const vips::VError& e) {
            // Prefer a clear file-access reason (missing / locked / no permission);
            // otherwise report an unsupported/damaged format with the vips detail.
            std::string access = UltraCanvas::DescribeFileReadError(filename);
            throw PixelFXException(!access.empty()
                ? access
                : ("The image format is not supported or the file is damaged: "
                   + filename + " (" + e.what() + ")"));
        }
    }

    PFXImage PFXImage::FromBuffer(void* buffer, size_t length, const std::string& formatHint) {
        try {
            return PFXImage::new_from_buffer(buffer, length, formatHint.c_str());
        } catch (const vips::VError& e) {
            throw PixelFXException("Failed to load from buffer: " + std::string(e.what()));
        }
    }

    PFXImage PFXImage::FromMemory(void* data, int width, int height, int bands, BandFormat format) {
        VipsBandFormat vfmt = (VipsBandFormat)format;
        size_t size = static_cast<size_t>(width) * height * bands * vips_format_sizeof(vfmt);
        return PFXImage::new_from_memory(data, size, width, height, bands, vfmt);
    }

    PFXImage PFXImage::CreateBlack(int width, int height, int bands) {
        return PFXImage::black(width, height, vips::VImage::option()->set("bands", bands));
    }

    PFXImage PFXImage::CreateWhite(int width, int height, int bands) {
        return PFXImage::black(width, height, vips::VImage::option()->set("bands", bands)).invert();
    }

    PFXImage PFXImage::CreateSolid(int width, int height, const std::vector<double>& pixel) {
        vips::VImage black = vips::VImage::black(width, height,
                                                 vips::VImage::option()->set("bands", static_cast<int>(pixel.size())));
        return PFXImage(black.linear(std::vector<double>(pixel.size(), 1.0), pixel));
    }

// ============================================================================
// INITIALIZATION
// ============================================================================

//    bool Initialize(const char* programName) {
//        if (g_Initialized) return true;
//        if (VIPS_INIT(programName ? programName : "PixelFX") != 0) return false;
//        vips_foreign_load_qoi_init_types();
//        g_Initialized = true;
//        return true;
//    }
//
//    void Shutdown() {
//        if (g_Initialized) {
//            vips_shutdown();
//            g_Initialized = false;
//        }
//    }

//    bool IsInitialized() { return g_Initialized; }

// ============================================================================
// FILE I/O NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace FileIO {

        PFXImage Load(const std::string& filename, AccessMode access) {
            return PFXImage::FromFile(filename, access);
        }

        PFXImage LoadWithOptions(const std::string& filename, vips::VOption* options) {
            try {
                return PFXImage(vips::VImage::new_from_file(filename.c_str(), options));
            } catch (const vips::VError& e) {
                throw PixelFXException("Failed to load image: " + std::string(e.what()));
            }
        }

        PFXImage LoadFromBuffer(void* buffer, size_t length, const std::string& formatHint) {
            return PFXImage::FromBuffer(buffer, length, formatHint);
        }

        PFXImage LoadFromMemory(std::vector<uint8_t>& data, const std::string& formatHint) {
            return LoadFromBuffer(data.data(), data.size(), formatHint);
        }

        PFXImage LoadPng(const std::string& filename) {
            try { return PFXImage::pngload(filename.c_str()); }
            catch (const vips::VError& e) { throw PixelFXException("Failed to load PNG: " + std::string(e.what())); }
        }

        PFXImage LoadJpeg(const std::string& filename) {
            try { return PFXImage::jpegload(filename.c_str()); }
            catch (const vips::VError& e) { throw PixelFXException("Failed to load JPEG: " + std::string(e.what())); }
        }

        PFXImage LoadWebp(const std::string& filename) {
            try { return PFXImage::webpload(filename.c_str()); }
            catch (const vips::VError& e) { throw PixelFXException("Failed to load WebP: " + std::string(e.what())); }
        }

        PFXImage LoadTiff(const std::string& filename) {
            try { return PFXImage::tiffload(filename.c_str()); }
            catch (const vips::VError& e) { throw PixelFXException("Failed to load TIFF: " + std::string(e.what())); }
        }

        PFXImage LoadGif(const std::string& filename) {
            try { return PFXImage::gifload(filename.c_str()); }
            catch (const vips::VError& e) { throw PixelFXException("Failed to load GIF: " + std::string(e.what())); }
        }

        PFXImage LoadHeif(const std::string& filename) {
            try { return PFXImage::heifload(filename.c_str()); }
            catch (const vips::VError& e) { throw PixelFXException("Failed to load HEIF: " + std::string(e.what())); }
        }

#ifdef ULTRACANVAS_PDF_PASSWORD_POPPLER
        namespace {
            // A libvips older than 8.13 has no pdfload "password": it ignores
            // the option and opens the file with none, so a protected PDF
            // never opened however right its password (Ubuntu 22.04, libvips
            // 8.12). This is what that pdfload does - poppler-glib renders the
            // page into a cairo ARGB32 surface over an opaque white
            // background, sized to the nearest pixel - with the password
            // passed on. CMake builds it only for such a libvips.
            PFXImage LoadPdfThroughPoppler(const std::string& filename, int page, double dpi,
                                           const std::string& password) {
                GError* error = nullptr;
                gchar* uri = g_filename_to_uri(filename.c_str(), nullptr, &error);
                if (!uri) {
                    const std::string why = error ? error->message : "not a file name";
                    if (error) g_error_free(error);
                    throw PixelFXException("Failed to load PDF: " + why);
                }
                PopplerDocument* document = poppler_document_new_from_file(uri, password.c_str(), &error);
                g_free(uri);
                if (!document) {
                    const std::string why = error ? error->message : "it does not open";
                    if (error) g_error_free(error);
                    throw PixelFXException("Failed to load PDF: " + why);
                }
                const int pageCount = poppler_document_get_n_pages(document);
                PopplerPage* pdfPage = (page >= 0 && page < pageCount)
                        ? poppler_document_get_page(document, page) : nullptr;
                if (!pdfPage) {
                    g_object_unref(document);
                    throw PixelFXException("Failed to load PDF: pages out of range");
                }
                double pageWidth = 0, pageHeight = 0;
                poppler_page_get_size(pdfPage, &pageWidth, &pageHeight);
                const double scale = dpi / 72.0;
                const int width = static_cast<int>(std::lround(pageWidth * scale));
                const int height = static_cast<int>(std::lround(pageHeight * scale));
                if (width <= 0 || height <= 0) {
                    g_object_unref(pdfPage);
                    g_object_unref(document);
                    throw PixelFXException("Failed to load PDF: the page has no size");
                }
                cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
                if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
                    cairo_surface_destroy(surface);
                    g_object_unref(pdfPage);
                    g_object_unref(document);
                    throw PixelFXException("Failed to load PDF: no memory for a " + std::to_string(width) +
                                           " x " + std::to_string(height) + " page");
                }
                cairo_t* cr = cairo_create(surface);
                cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);   // poppler won't always paint the background
                cairo_paint(cr);
                cairo_scale(cr, scale, scale);
                poppler_page_render(pdfPage, cr);
                cairo_destroy(cr);
                cairo_surface_flush(surface);
                g_object_unref(pdfPage);
                g_object_unref(document);

                // Cairo's pre-multiplied native-endian ARGB to libvips' RGBA.
                std::vector<unsigned char> rgba(static_cast<size_t>(width) * height * 4);
                const unsigned char* data = cairo_image_surface_get_data(surface);
                const int stride = cairo_image_surface_get_stride(surface);
                for (int y = 0; y < height; ++y) {
                    const uint32_t* row = reinterpret_cast<const uint32_t*>(data + static_cast<size_t>(y) * stride);
                    unsigned char* out = rgba.data() + static_cast<size_t>(y) * width * 4;
                    for (int x = 0; x < width; ++x, out += 4) {
                        const uint32_t p = row[x];
                        const unsigned a = p >> 24;
                        const unsigned r = (p >> 16) & 0xFF, g = (p >> 8) & 0xFF, b = p & 0xFF;
                        out[0] = a ? static_cast<unsigned char>((r * 255 + a / 2) / a) : 0;
                        out[1] = a ? static_cast<unsigned char>((g * 255 + a / 2) / a) : 0;
                        out[2] = a ? static_cast<unsigned char>((b * 255 + a / 2) / a) : 0;
                        out[3] = static_cast<unsigned char>(a);
                    }
                }
                cairo_surface_destroy(surface);

                vips::VImage image = vips::VImage::new_from_memory(rgba.data(), rgba.size(), width, height,
                                                                   4, VIPS_FORMAT_UCHAR).copy_memory();
                image = image.copy(vips::VImage::option()
                                       ->set("interpretation", VIPS_INTERPRETATION_sRGB)
                                       ->set("xres", dpi / 25.4)
                                       ->set("yres", dpi / 25.4));
                image.set("n-pages", pageCount);
                return PFXImage(image);
            }
        } // namespace
#endif

        PFXImage LoadPdf(const std::string& filename, int page, double dpi, const std::string& password) {
#ifdef ULTRACANVAS_PDF_PASSWORD_POPPLER
            if (!password.empty()) return LoadPdfThroughPoppler(filename, page, dpi, password);
#endif
            try {
                vips::VOption* options = vips::VImage::option()->set("page", page)->set("dpi", dpi);
                if (!password.empty()) options->set("password", password.c_str());
                return PFXImage(vips::VImage::pdfload(filename.c_str(), options));
            } catch (const vips::VError& e) { throw PixelFXException("Failed to load PDF: " + std::string(e.what())); }
        }

        PFXImage LoadSvg(const std::string& filename, double dpi, double scale) {
            try {
                return PFXImage(vips::VImage::svgload(filename.c_str(),
                                                      vips::VImage::option()->set("dpi", dpi)->set("scale", scale)));
            } catch (const vips::VError& e) { throw PixelFXException("Failed to load SVG: " + std::string(e.what())); }
        }

        PFXImage LoadRaw(const std::string& filename, int width, int height, int bands) {
            try { return PFXImage::rawload(filename.c_str(), width, height, bands); }
            catch (const vips::VError& e) { throw PixelFXException("Failed to load raw: " + std::string(e.what())); }
        }

        namespace {
            // Every file saver below writes through here. A libvips writer
            // opens its file - truncating one that is there - before the first
            // byte is encoded, so an encoder that then failed left its remains
            // behind: AVIF on a libheif without an AV1 encoder ("heifsave:
            // Unsupported compression") left an empty file, and the same
            // failure saving over an image destroyed it. Staged through
            // WriteFileAtomically, a failed save leaves no file and the one
            // that was there as it was. `what` heads an encoder's reason.
            bool WriteStaged(const std::string& filename, const std::string& what,
                             const std::function<void(const std::string&)>& write) {
                // libvips appends to a process-wide error buffer and
                // VError::what() returns the whole of it, so without this a
                // failure here is reported together with every message left
                // over from earlier operations - the save dialog then shows a
                // stack of unrelated causes and the real one is anybody's guess.
                ClearError();
                const std::string failure = UltraCanvas::WriteFileAtomically(filename,
                        [&](const std::string& staged) -> std::string {
                            try {
                                write(staged);
                                return std::string();
                            } catch (const vips::VError& e) {
                                const std::string why = UltraCanvas::DescribeFileWriteError(filename);
                                return !why.empty() ? why : what + e.what();
                            } catch (const std::exception& e) {
                                return e.what();
                            }
                        });
                if (!failure.empty()) throw PixelFXException(failure);
                return true;
            }
        } // namespace

        bool Save(const PFXImage& image, const std::string& filename) {
            return WriteStaged(filename, "Could not save image: ", [&](const std::string& out) {
                image.write_to_file(out.c_str());
            });
        }

        bool SaveWithOptions(const PFXImage& image, const std::string& filename, vips::VOption* options) {
            return WriteStaged(filename, "Could not save image: ", [&](const std::string& out) {
                image.write_to_file(out.c_str(), options);
            });
        }

        std::vector<uint8_t> SaveToBuffer(const PFXImage& image, const std::string& format) {
            try {
                void* buf; size_t size;
                image.write_to_buffer(format.c_str(), &buf, &size);
                std::vector<uint8_t> result(static_cast<uint8_t*>(buf), static_cast<uint8_t*>(buf) + size);
                g_free(buf);
                return result;
            } catch (const vips::VError& e) { throw PixelFXException("Failed to save to buffer: " + std::string(e.what())); }
        }

        bool SavePng(const PFXImage& image, const std::string& filename, int compression) {
            return WriteStaged(filename, "Failed to save PNG: ", [&](const std::string& out) {
                image.pngsave(out.c_str(), vips::VImage::option()->set("compression", compression));
            });
        }

        bool SaveJpeg(const PFXImage& image, const std::string& filename, int quality) {
            return WriteStaged(filename, "Failed to save JPEG: ", [&](const std::string& out) {
                image.jpegsave(out.c_str(), vips::VImage::option()->set("Q", quality));
            });
        }

        bool SaveWebp(const PFXImage& image, const std::string& filename, int quality, bool lossless) {
            return WriteStaged(filename, "Failed to save WebP: ", [&](const std::string& out) {
                image.webpsave(out.c_str(), vips::VImage::option()->set("Q", quality)->set("lossless", lossless));
            });
        }

        bool SaveTiff(const PFXImage& image, const std::string& filename, const std::string& compression) {
            return WriteStaged(filename, "Failed to save TIFF: ", [&](const std::string& out) {
                image.tiffsave(out.c_str(), vips::VImage::option()->set("compression", compression.c_str()));
            });
        }

        bool SaveGif(const PFXImage& image, const std::string& filename) {
            // libvips' gifsave (cgif) where it has one, else the framework's
            // encoder registered as ucgifsave (VipsGifPlugin.h) - by name, so
            // the file is a GIF whatever it is called.
            return WriteStaged(filename, "Failed to save GIF: ", [&](const std::string& out) {
                PFXImage::call(vips_foreign_gif_saver(), PFXImage::option()->set("in", image)->set("filename", out.c_str()));
            });
        }

        bool SaveHeif(const PFXImage& image, const std::string& filename, int quality, bool lossless) {
            return WriteStaged(filename, "Failed to save HEIF: ", [&](const std::string& out) {
                image.heifsave(out.c_str(), vips::VImage::option()->set("Q", quality)->set("lossless", lossless));
            });
        }

        bool SaveAvif(const PFXImage& image, const std::string& filename, int quality) {
            return WriteStaged(filename, "Failed to save AVIF: ", [&](const std::string& out) {
                image.heifsave(out.c_str(), vips::VImage::option()->set("Q", quality)->set("compression", VIPS_FOREIGN_HEIF_COMPRESSION_AV1));
            });
        }

        bool SavePpm(const PFXImage& image, const std::string& filename) {
            return WriteStaged(filename, "Failed to save PPM: ", [&](const std::string& out) {
                image.ppmsave(out.c_str());
            });
        }

        bool SaveFits(const PFXImage& image, const std::string& filename) {
            return WriteStaged(filename, "Failed to save FITS: ", [&](const std::string& out) {
                image.fitssave(out.c_str());
            });
        }

        // FileLoader's lists, never one of PixelFX's own (AGENTS.md: the files
        // a user loads or saves are FileLoader's). Load hands a file to
        // libvips, so it reads every picture type FileLoader reads - libvips'
        // loaders, ImageMagick's through it, the framework's ICO and QOI - and
        // the drawings and documents among FileLoader's types that libvips
        // itself opens (SVG, PDF, PostScript), not those of a plug-in. A fixed
        // list offered HEIC where libheif has no HEVC decoder and missed ICO,
        // QOI, JPEG XL and the rest.
        std::vector<std::string> GetSupportedLoadFormats() {
            using namespace UltraCanvas;
            std::vector<std::string> out = UltraCanvasFileLoader::GetSupportedLoadExtensions(MediaFormatCategory::Bitmap);
            for (MediaFormatCategory category : {MediaFormatCategory::Vector, MediaFormatCategory::Document})
                for (const std::string& ext : UltraCanvasFileLoader::GetSupportedLoadExtensions(category))
                    if (VipsCanDecode("." + ext) && std::find(out.begin(), out.end(), ext) == out.end())
                        out.push_back(ext);
            return out;
        }

        // Every picture type FileLoader writes: a libvips saver that can
        // encode here, which is what Save's write_to_file looks for.
        std::vector<std::string> GetSupportedSaveFormats() {
            return UltraCanvas::UltraCanvasFileLoader::GetSupportedSaveExtensions(UltraCanvas::MediaFormatCategory::Bitmap);
        }

        bool IsFormatSupported(const std::string& format) {
            auto formats = GetSupportedLoadFormats();
            std::string lower = !format.empty() && format[0] == '.' ? format.substr(1) : format;
            std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
            return std::find(formats.begin(), formats.end(), lower) != formats.end();
        }

        std::string DetectFormat(const std::string& filename) {
            size_t pos = filename.rfind('.');
            if (pos == std::string::npos) return "";
            std::string ext = filename.substr(pos + 1);
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            return ext;
        }

    } // namespace FileIO

// ============================================================================
// ARITHMETIC NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace Arithmetic {

        PFXImage Add(const PFXImage& a, const PFXImage& b) { return PFXImage(a.add(b)); }
        PFXImage Add(const PFXImage& image, double value) { return PFXImage(image.linear(1.0, value)); }
        PFXImage Add(const PFXImage& image, const std::vector<double>& values) { return PFXImage(image.linear(std::vector<double>(values.size(), 1.0), values)); }
        PFXImage Subtract(const PFXImage& a, const PFXImage& b) { return PFXImage(a.subtract(b)); }
        PFXImage Subtract(const PFXImage& image, double value) { return PFXImage(image.linear(1.0, -value)); }
        PFXImage Multiply(const PFXImage& a, const PFXImage& b) { return PFXImage(a.multiply(b)); }
        PFXImage Multiply(const PFXImage& image, double value) { return PFXImage(image.linear(value, 0.0)); }
        PFXImage Multiply(const PFXImage& image, const std::vector<double>& values) { return PFXImage(image.linear(values, std::vector<double>(values.size(), 0.0))); }
        PFXImage Divide(const PFXImage& a, const PFXImage& b) { return PFXImage(a.divide(b)); }
        PFXImage Divide(const PFXImage& image, double value) { return PFXImage(image.linear(1.0 / value, 0.0)); }
        PFXImage Remainder(const PFXImage& a, const PFXImage& b) { return PFXImage(a.remainder(b)); }
        PFXImage Remainder(const PFXImage& image, double value) { return PFXImage(image.remainder_const({value})); }

        PFXImage Abs(const PFXImage& image) { return PFXImage(image.abs()); }
        PFXImage Sign(const PFXImage& image) { return PFXImage(image.sign()); }
        PFXImage Floor(const PFXImage& image) { return PFXImage(image.floor()); }
        PFXImage Ceil(const PFXImage& image) { return PFXImage(image.ceil()); }
        PFXImage Rint(const PFXImage& image) { return PFXImage(image.rint()); }
        PFXImage Pow(const PFXImage& image, double exponent) { return PFXImage(image.pow(exponent)); }
        PFXImage Exp(const PFXImage& image) { return PFXImage(image.exp()); }
        PFXImage Exp10(const PFXImage& image) { return PFXImage(image.exp10()); }
        PFXImage Log(const PFXImage& image) { return PFXImage(image.log()); }
        PFXImage Log10(const PFXImage& image) { return PFXImage(image.log10()); }
        PFXImage Sqrt(const PFXImage& image) { return PFXImage(image.pow(0.5)); }

        PFXImage Sin(const PFXImage& image) { return PFXImage(image.sin()); }
        PFXImage Cos(const PFXImage& image) { return PFXImage(image.cos()); }
        PFXImage Tan(const PFXImage& image) { return PFXImage(image.tan()); }
        PFXImage Asin(const PFXImage& image) { return PFXImage(image.asin()); }
        PFXImage Acos(const PFXImage& image) { return PFXImage(image.acos()); }
        PFXImage Atan(const PFXImage& image) { return PFXImage(image.atan()); }
        PFXImage Atan2(const PFXImage& y, const PFXImage& x) { return PFXImage(y.math2(x, VIPS_OPERATION_MATH2_ATAN2)); }
        PFXImage Sinh(const PFXImage& image) { return PFXImage(image.sinh()); }
        PFXImage Cosh(const PFXImage& image) { return PFXImage(image.cosh()); }
        PFXImage Tanh(const PFXImage& image) { return PFXImage(image.tanh()); }
        PFXImage Asinh(const PFXImage& image) { return PFXImage(image.asinh()); }
        PFXImage Acosh(const PFXImage& image) { return PFXImage(image.acosh()); }
        PFXImage Atanh(const PFXImage& image) { return PFXImage(image.atanh()); }

        PFXImage Equal(const PFXImage& a, const PFXImage& b) { return PFXImage(a.relational(b, VIPS_OPERATION_RELATIONAL_EQUAL)); }
        PFXImage NotEqual(const PFXImage& a, const PFXImage& b) { return PFXImage(a.relational(b, VIPS_OPERATION_RELATIONAL_NOTEQ)); }
        PFXImage Less(const PFXImage& a, const PFXImage& b) { return PFXImage(a.relational(b, VIPS_OPERATION_RELATIONAL_LESS)); }
        PFXImage LessEq(const PFXImage& a, const PFXImage& b) { return PFXImage(a.relational(b, VIPS_OPERATION_RELATIONAL_LESSEQ)); }
        PFXImage More(const PFXImage& a, const PFXImage& b) { return PFXImage(a.relational(b, VIPS_OPERATION_RELATIONAL_MORE)); }
        PFXImage MoreEq(const PFXImage& a, const PFXImage& b) { return PFXImage(a.relational(b, VIPS_OPERATION_RELATIONAL_MOREEQ)); }

        PFXImage And(const PFXImage& a, const PFXImage& b) { return PFXImage(a.boolean(b, VIPS_OPERATION_BOOLEAN_AND)); }
        PFXImage Or(const PFXImage& a, const PFXImage& b) { return PFXImage(a.boolean(b, VIPS_OPERATION_BOOLEAN_OR)); }
        PFXImage Eor(const PFXImage& a, const PFXImage& b) { return PFXImage(a.boolean(b, VIPS_OPERATION_BOOLEAN_EOR)); }
        PFXImage Not(const PFXImage& image) { return PFXImage(image.invert()); }
        PFXImage ShiftLeft(const PFXImage& image, int n) { return PFXImage(image.boolean_const(VIPS_OPERATION_BOOLEAN_LSHIFT, {static_cast<double>(n)})); }
        PFXImage ShiftRight(const PFXImage& image, int n) { return PFXImage(image.boolean_const(VIPS_OPERATION_BOOLEAN_RSHIFT, {static_cast<double>(n)})); }

        double Avg(const PFXImage& image) { return image.avg(); }
        double Min(const PFXImage& image) { return image.min(); }
        double Max(const PFXImage& image) { return image.max(); }
        double Deviate(const PFXImage& image) { return image.deviate(); }

        Stats GetStats(const PFXImage& image) {
            vips::VImage stats = image.stats();
            Stats result;
            result.min = stats(0, 0)[0]; result.max = stats(1, 0)[0];
            result.sum = stats(2, 0)[0]; result.sum2 = stats(3, 0)[0];
            result.avg = stats(4, 0)[0]; result.sd = stats(5, 0)[0];
            return result;
        }

        std::vector<double> GetPoint(const PFXImage& image, int x, int y) { return image.getpoint(x, y); }

        PFXImage ComplexForm(const PFXImage& real, const PFXImage& imag) { return PFXImage(real.complexform(imag)); }
        PFXImage Complexget(const PFXImage& image, bool getReal) { return PFXImage(image.complexget(getReal ? VIPS_OPERATION_COMPLEXGET_REAL : VIPS_OPERATION_COMPLEXGET_IMAG)); }
        PFXImage Polar(const PFXImage& image) { return PFXImage(image.complex(VIPS_OPERATION_COMPLEX_POLAR)); }
        PFXImage Rect(const PFXImage& image) { return PFXImage(image.complex(VIPS_OPERATION_COMPLEX_RECT)); }
        PFXImage Conj(const PFXImage& image) { return PFXImage(image.complex(VIPS_OPERATION_COMPLEX_CONJ)); }

        PFXImage Ifthenelse(const PFXImage& condition, const PFXImage& thenImage, const PFXImage& elseImage) {
            return PFXImage(condition.ifthenelse(thenImage, elseImage));
        }

        PFXImage Blend(const PFXImage& base, const PFXImage& overlay, BlendMode mode) {
            std::vector<vips::VImage> images = {overlay, base};
            std::vector<int> modes = {static_cast<int>((VipsBlendMode)mode)};
            return PFXImage::composite(images, modes);
        }

        PFXImage Composite(const std::vector<PFXImage>& images, BlendMode mode) {
            std::vector<vips::VImage> vipsImages;
            std::vector<int> modes;
            for (const auto& img : images) {
                vipsImages.push_back(img);
                modes.push_back(static_cast<int>((VipsBlendMode)mode));
            }
            if (!modes.empty()) modes.pop_back();
            return PFXImage::composite(vipsImages, modes);
        }

    } // namespace Arithmetic

// ============================================================================
// COLOUR NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace Colour {

        PFXImage ToSrgb(const PFXImage& image) { return PFXImage(image.colourspace(VIPS_INTERPRETATION_sRGB)); }
        PFXImage ToLab(const PFXImage& image) { return PFXImage(image.colourspace(VIPS_INTERPRETATION_LAB)); }
        PFXImage ToXyz(const PFXImage& image) { return PFXImage(image.colourspace(VIPS_INTERPRETATION_XYZ)); }
        PFXImage ToLch(const PFXImage& image) { return PFXImage(image.colourspace(VIPS_INTERPRETATION_LCH)); }
        PFXImage ToCmc(const PFXImage& image) { return PFXImage(image.colourspace(VIPS_INTERPRETATION_CMC)); }
        PFXImage ToHsv(const PFXImage& image) { return PFXImage(image.colourspace(VIPS_INTERPRETATION_HSV)); }
        PFXImage ToScrgb(const PFXImage& image) { return PFXImage(image.colourspace(VIPS_INTERPRETATION_scRGB)); }

        PFXImage LabToXyz(const PFXImage& image) { return PFXImage(image.Lab2XYZ()); }
        PFXImage XyzToLab(const PFXImage& image) { return PFXImage(image.XYZ2Lab()); }
        PFXImage LabToLch(const PFXImage& image) { return PFXImage(image.Lab2LCh()); }
        PFXImage LchToLab(const PFXImage& image) { return PFXImage(image.LCh2Lab()); }
        PFXImage SrgbToHsv(const PFXImage& image) { return PFXImage(image.sRGB2HSV()); }
        PFXImage HsvToSrgb(const PFXImage& image) { return PFXImage(image.HSV2sRGB()); }
        PFXImage SrgbToScrgb(const PFXImage& image) { return PFXImage(image.sRGB2scRGB()); }
        PFXImage ScrgbToSrgb(const PFXImage& image) { return PFXImage(image.scRGB2sRGB()); }
        PFXImage ColourSpace(const PFXImage& image, Interpretation space) { return PFXImage(image.colourspace((VipsInterpretation)space)); }

        PFXImage IccImport(const PFXImage& image, const std::string& profilePath) {
            if (profilePath.empty()) return PFXImage(image.icc_import());
            return PFXImage(image.icc_import(vips::VImage::option()->set("input_profile", profilePath.c_str())));
        }

        PFXImage IccExport(const PFXImage& image, const std::string& profilePath) {
            if (profilePath.empty()) return PFXImage(image.icc_export());
            return PFXImage(image.icc_export(vips::VImage::option()->set("output_profile", profilePath.c_str())));
        }

        PFXImage IccTransform(const PFXImage& image, const std::string& outputProfile) { return PFXImage(image.icc_transform(outputProfile.c_str())); }

        PFXImage Brightness(const PFXImage& image, double factor) { return PFXImage(image.linear(factor, 0.0)); }
        PFXImage Contrast(const PFXImage& image, double factor) { double mean = image.avg(); return PFXImage(image.linear(factor, mean * (1.0 - factor))); }

        PFXImage Saturation(const PFXImage& image, double factor) {
            vips::VImage lch = image.colourspace(VIPS_INTERPRETATION_LCH);
            vips::VImage l = lch.extract_band(0);
            vips::VImage c = lch.extract_band(1).linear(factor, 0.0);
            vips::VImage h = lch.extract_band(2);
            vips::VImage result = l.bandjoin(c).bandjoin(h);
            result = result.copy(vips::VImage::option()->set("interpretation", VIPS_INTERPRETATION_LCH));
            return PFXImage(result.colourspace(image.interpretation()));
        }

        PFXImage MapLut(const PFXImage& image, const std::vector<std::vector<uint8_t>>& tables) {
            if (tables.empty()) return image;
            for (const auto& t : tables) {
                if (t.size() != 256) {
                    throw PixelFXException("MapLut: every lookup table must hold 256 entries");
                }
            }

            // maplut indexes with unsigned integers, so the source is mapped as
            // 8-bit; a wider image is cast down first.
            vips::VImage src = image;
            if (src.format() != VIPS_FORMAT_UCHAR) src = src.cast(VIPS_FORMAT_UCHAR);

            int bands = src.bands();
            if (bands <= 0) return image;
            bool hasAlpha = src.has_alpha();
            int colourBands = hasAlpha ? bands - 1 : bands;
            if (colourBands <= 0) return image;

            // One 256x1 lookup image with a band per mapped colour band.
            std::vector<uint8_t> lutData(static_cast<size_t>(256) * colourBands);
            for (int b = 0; b < colourBands; ++b) {
                const std::vector<uint8_t>& table =
                        tables[static_cast<size_t>(b) < tables.size() ? b : tables.size() - 1];
                for (int i = 0; i < 256; ++i) {
                    lutData[static_cast<size_t>(i) * colourBands + b] = table[i];
                }
            }
            // vips must own the table pixels: the lookup image outlives this
            // scope (maplut is evaluated lazily), so `lutData` must not be what
            // it points at. Use the C vips_image_new_from_memory_copy (which
            // copies) rather than the C++ VImage::new_from_memory_copy wrapper,
            // absent in older libvips (e.g. 8.12); VImage steals the returned
            // reference. Same pattern as MagicWandMask below.
            VipsImage* lutRaw = vips_image_new_from_memory_copy(
                    lutData.data(), lutData.size(), 256, 1, colourBands, VIPS_FORMAT_UCHAR);
            if (!lutRaw) throw PixelFXException("MapLut: could not build the lookup image");
            vips::VImage lut(lutRaw);   // steals the reference
            lut = lut.copy(vips::VImage::option()->set("interpretation", VIPS_INTERPRETATION_HISTOGRAM));

            vips::VImage colour = src.extract_band(0, vips::VImage::option()->set("n", colourBands));
            vips::VImage mapped = colour.maplut(lut);
            if (hasAlpha) {
                vips::VImage alpha = src.extract_band(colourBands,
                        vips::VImage::option()->set("n", bands - colourBands));
                mapped = mapped.bandjoin(alpha);
            }
            return PFXImage(mapped.copy(
                    vips::VImage::option()->set("interpretation", src.interpretation())));
        }

        PFXImage Gamma(const PFXImage& image, double gamma) { return PFXImage(image.gamma(vips::VImage::option()->set("exponent", 1.0 / gamma))); }
        PFXImage Invert(const PFXImage& image) { return PFXImage(image.invert()); }
        PFXImage Grayscale(const PFXImage& image) { return PFXImage(image.colourspace(VIPS_INTERPRETATION_B_W)); }

        PFXImage Sepia(const PFXImage& image, double intensity) {
            vips::VImage matrix = vips::VImage::new_matrixv(3, 3, 0.393, 0.769, 0.189, 0.349, 0.686, 0.168, 0.272, 0.534, 0.131);
            vips::VImage rgb = image.colourspace(VIPS_INTERPRETATION_sRGB);
            if (rgb.bands() > 3) {
                vips::VImage alpha = rgb.extract_band(3, vips::VImage::option()->set("n", rgb.bands() - 3));
                rgb = rgb.extract_band(0, vips::VImage::option()->set("n", 3));
                return PFXImage(rgb.recomb(matrix).bandjoin(alpha));
            }
            return PFXImage(rgb.recomb(matrix));
        }

        PFXImage Tint(const PFXImage& image, const std::vector<double>& colour, double strength) {
            if (colour.empty()) throw PixelFXException("Tint: the colour needs at least one band");
            strength = std::clamp(strength, 0.0, 1.0);

            vips::VImage src = image.colourspace(VIPS_INTERPRETATION_sRGB);
            if (src.format() != VIPS_FORMAT_UCHAR) src = src.cast(VIPS_FORMAT_UCHAR);
            if (strength <= 0.0) return PFXImage(src);

            // Rec. 601 luma, the weights of UltraCanvas::HistogramLuminosity.
            constexpr double weight[3] = { 0.299, 0.587, 0.114 };
            double tint[3], luma = 0.0;
            for (size_t b = 0; b < 3; ++b) {
                tint[b] = std::clamp(colour[std::min(b, colour.size() - 1)], 0.0, 255.0);
                luma += weight[b] * tint[b];
            }
            // The colour without its lightness: what is added to a grey of
            // any lightness. The weighted sum of the three is 0, so adding
            // them - or any fraction of them - leaves the lightness alone.
            double chroma[3], lowest = 0.0, highest = 0.0;
            for (size_t b = 0; b < 3; ++b) {
                chroma[b] = tint[b] - luma;
                lowest = std::min(lowest, chroma[b]);
                highest = std::max(highest, chroma[b]);
            }

            // Near black and near white there is no room for all of the
            // colour: as much of it as keeps every channel within 0..255,
            // the hue unchanged. So the tinted pixel follows from its
            // lightness alone, one table per channel.
            std::vector<std::vector<uint8_t>> tables(3, std::vector<uint8_t>(256));
            for (int level = 0; level < 256; ++level) {
                double room = 1.0;
                if (lowest < 0.0) room = std::min(room, level / -lowest);
                if (highest > 0.0) room = std::min(room, (255.0 - level) / highest);
                for (size_t b = 0; b < 3; ++b)
                    tables[b][static_cast<size_t>(level)] = static_cast<uint8_t>(
                            std::lround(std::clamp(level + chroma[b] * room, 0.0, 255.0)));
            }

            vips::VImage rgb = src.extract_band(0, vips::VImage::option()->set("n", 3));
            // + 0.5: the cast to 8 bits cuts off, it does not round.
            vips::VImage lightness = rgb.recomb(vips::VImage::new_matrixv(3, 1, weight[0], weight[1], weight[2]))
                    .linear(1.0, 0.5).cast(VIPS_FORMAT_UCHAR);
            // Three equal bands, each through the table of its channel.
            vips::VImage grey = lightness.bandjoin(lightness).bandjoin(lightness)
                    .copy(vips::VImage::option()->set("interpretation", VIPS_INTERPRETATION_sRGB));
            vips::VImage out = MapLut(PFXImage(grey), tables);
            if (strength < 1.0)
                out = (rgb.linear(1.0 - strength, 0.0) + out.linear(strength, 0.5)).cast(VIPS_FORMAT_UCHAR);
            if (src.bands() > 3)
                out = out.bandjoin(src.extract_band(3, vips::VImage::option()->set("n", src.bands() - 3)));
            return PFXImage(out.copy(vips::VImage::option()->set("interpretation", VIPS_INTERPRETATION_sRGB)));
        }

        PFXImage HistFind(const PFXImage& image) { return PFXImage(image.hist_find()); }
        PFXImage HistNorm(const PFXImage& image) { return PFXImage(image.hist_norm()); }
        PFXImage HistEqual(const PFXImage& image) { return PFXImage(image.hist_equal()); }
        PFXImage HistMatch(const PFXImage& image, const PFXImage& reference) { return PFXImage(image.hist_match(reference)); }
        PFXImage HistPlot(const PFXImage& histogram) { return PFXImage(histogram.hist_plot()); }
        bool HistIsMonotonic(const PFXImage& histogram) { return histogram.hist_ismonotonic(); }
        double HistEntropy(const PFXImage& histogram) { return histogram.hist_entropy(); }

        PFXImage ExtractBand(const PFXImage& image, int band, int numBands) { return PFXImage(image.extract_band(band, vips::VImage::option()->set("n", numBands))); }

        PFXImage Bandjoin(const std::vector<PFXImage>& images) {
            std::vector<vips::VImage> vipsImages;
            for (const auto& img : images) vipsImages.push_back(img);
            return PFXImage::bandjoin(vipsImages);
        }

        PFXImage Bandjoin(const PFXImage& a, const PFXImage& b) { return PFXImage(a.bandjoin(b)); }
        PFXImage BandjoinConst(const PFXImage& image, const std::vector<double>& constants) { return PFXImage(image.bandjoin_const(constants)); }
        PFXImage Bandmean(const PFXImage& image) { return PFXImage(image.bandmean()); }
        PFXImage Bandfold(const PFXImage& image) { return PFXImage(image.bandfold()); }
        PFXImage Bandunfold(const PFXImage& image) { return PFXImage(image.bandunfold()); }

        PFXImage Premultiply(const PFXImage& image) { return PFXImage(image.premultiply()); }
        PFXImage Unpremultiply(const PFXImage& image) { return PFXImage(image.unpremultiply()); }
        PFXImage Flatten(const PFXImage& image, const std::vector<double>& background) { return PFXImage(image.flatten(vips::VImage::option()->set("background", background))); }
        bool HasAlpha(const PFXImage& image) { return image.has_alpha(); }
        PFXImage AddAlpha(const PFXImage& image) { return HasAlpha(image) ? image : PFXImage(image.bandjoin_const({255.0})); }
        PFXImage RemoveAlpha(const PFXImage& image) { return !HasAlpha(image) ? image : PFXImage(image.extract_band(0, vips::VImage::option()->set("n", image.bands() - 1))); }

        PFXImage ColourToAlpha(const PFXImage& image, const std::vector<double>& key,
                               double tolerance, double softness, double amount, bool despill) {
            if (key.empty()) throw PixelFXException("ColourToAlpha: the key colour needs at least one band");
            amount = std::clamp(amount, 0.0, 1.0);
            tolerance = std::clamp(tolerance, 0.0, 255.0);
            softness = std::clamp(softness, 0.0, 255.0);

            // Work in 8-bit sRGB with an alpha band to scale; an opaque image
            // gains one, since that is what the caller is asking for.
            vips::VImage src = image.colourspace(VIPS_INTERPRETATION_sRGB);
            if (src.format() != VIPS_FORMAT_UCHAR) src = src.cast(VIPS_FORMAT_UCHAR);
            if (!src.has_alpha()) src = src.bandjoin_const({255.0});
            const int colourBands = src.bands() - 1;
            if (colourBands <= 0) return image;
            if (amount <= 0.0) return PFXImage(src);

            // The key colour per colour band (a shorter vector repeats its last entry).
            std::vector<double> keyBands(colourBands), negKey(colourBands), ones(colourBands, 1.0);
            for (int b = 0; b < colourBands; ++b) {
                keyBands[b] = key[static_cast<size_t>(b) < key.size() ? b : key.size() - 1];
                negKey[b] = -keyBands[b];
            }

            vips::VImage colour = src.extract_band(0, vips::VImage::option()->set("n", colourBands));
            vips::VImage alpha = src.extract_band(colourBands).cast(VIPS_FORMAT_FLOAT);

            // Distance from the key, 0..255, as uchar so the ramp below is a
            // plain 256-entry lookup rather than per-pixel float branching.
            vips::VImage distance = colour.cast(VIPS_FORMAT_FLOAT)
                    .linear(ones, negKey).abs().bandmean().cast(VIPS_FORMAT_UCHAR);

            // keep[d]: the fraction of its alpha a pixel at distance d holds on
            // to. divisor[d] is the same, floored at 1/255 so the un-mix below
            // can divide by it.
            std::vector<uint8_t> keep(256), divisor(256);
            const double high = tolerance + softness;
            for (int d = 0; d < 256; ++d) {
                double outside;                       // 0 deep inside the key, 1 clear of it
                if (d <= tolerance) outside = 0.0;
                else if (d >= high) outside = 1.0;
                else {
                    const double n = (d - tolerance) / (high - tolerance);
                    outside = n * n * (3.0 - 2.0 * n);   // smoothstep
                }
                const double kept = 1.0 - amount * (1.0 - outside);
                keep[static_cast<size_t>(d)] = static_cast<uint8_t>(std::lround(std::clamp(kept, 0.0, 1.0) * 255.0));
                divisor[static_cast<size_t>(d)] = std::max<uint8_t>(keep[static_cast<size_t>(d)], 1);
            }

            vips::VImage keptFactor = MapLut(PFXImage(distance), {keep}).cast(VIPS_FORMAT_FLOAT).linear(1.0 / 255.0, 0.0);
            vips::VImage alphaOut = (alpha * keptFactor).cast(VIPS_FORMAT_UCHAR);

            vips::VImage colourOut = colour;
            if (despill) {
                // What the pixel would have been before the key colour was mixed
                // into it: key + (in - key) / keptAlpha.
                vips::VImage div = MapLut(PFXImage(distance), {divisor}).cast(VIPS_FORMAT_FLOAT).linear(1.0 / 255.0, 0.0);
                colourOut = (colour.cast(VIPS_FORMAT_FLOAT).linear(ones, negKey) / div).linear(ones, keyBands);
            }

            vips::VImage out = colourOut.cast(VIPS_FORMAT_UCHAR).bandjoin(alphaOut);
            return PFXImage(out.copy(vips::VImage::option()->set("interpretation", VIPS_INTERPRETATION_sRGB)));
        }

    } // namespace Colour

// ============================================================================
// DRAW NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace Draw {

        namespace {
            // 4-connected tolerant flood fill, shared by FloodFillTolerance and
            // MagicWandMask.
            //
            // A pixel joins the selection according to `match`:
            //   Neighbour - colour within `tolerance` of the pixel it spreads from
            //               (follows gradients; the classic magic wand)
            //   Seed      - colour within `tolerance` of the clicked seed colour
            //   Exact     - colour identical to the seed colour (tolerance ignored)
            // Distance is the mean absolute per-channel difference over the colour
            // bands (a trailing alpha band is ignored). The selection is the
            // transitive closure of the accepting relation over 4-neighbours,
            // restricted to the component containing the seed, so it is independent
            // of traversal order and grows monotonically as `tolerance` rises.
            //
            // Returns a W*H byte map (255 = selected, 0 = not). Works on the image cast
            // to 8-bit.
            std::vector<unsigned char> MagicWandBuffer(const vips::VImage& image, int x, int y,
                                                       double tolerance, FloodMatch match) {
                vips::VImage work = image.cast(VIPS_FORMAT_UCHAR);
                const int W = work.width();
                const int H = work.height();
                const int B = work.bands();
                std::vector<unsigned char> mask(static_cast<size_t>(std::max(0, W)) * std::max(0, H), 0);
                if (W <= 0 || H <= 0 || B <= 0) return mask;
                x = std::clamp(x, 0, W - 1);
                y = std::clamp(y, 0, H - 1);
                const int colourBands = work.has_alpha() ? std::max(1, B - 1) : B;

                size_t bytes = 0;
                unsigned char* raw = static_cast<unsigned char*>(work.write_to_memory(&bytes));
                std::vector<unsigned char> pix(raw, raw + bytes);
                g_free(raw);
                // Guard against a short buffer (a partial/failed materialisation):
                // every pixel access below indexes up to (H*W-1)*B + colourBands,
                // so bail out with an empty selection rather than read out of bounds.
                if (bytes < static_cast<size_t>(W) * H * B) return mask;
                const unsigned char* seed = &pix[static_cast<size_t>(y * W + x) * B];
                auto colourDist = [&](const unsigned char* a, const unsigned char* b) -> double {
                    int sum = 0;
                    for (int c = 0; c < colourBands; ++c) {
                        int d = static_cast<int>(a[c]) - static_cast<int>(b[c]);
                        sum += d < 0 ? -d : d;
                    }
                    return static_cast<double>(sum) / colourBands;
                };
                auto within = [&](int from, int to) -> bool {
                    const unsigned char* cand = &pix[static_cast<size_t>(to) * B];
                    switch (match) {
                        case FloodMatch::Seed:  return colourDist(seed, cand) <= tolerance;
                        case FloodMatch::Exact: return colourDist(seed, cand) == 0.0;
                        case FloodMatch::Neighbour:
                        default:                return colourDist(&pix[static_cast<size_t>(from) * B], cand) <= tolerance;
                    }
                };

                std::vector<int> stack;
                stack.reserve(1024);
                const int seedInt = y * W + x;
                mask[seedInt] = 255;
                stack.push_back(seedInt);
                while (!stack.empty()) {
                    const int p = stack.back();
                    stack.pop_back();
                    const int px = p % W;
                    const int py = p / W;
                    const int nx[4] = { px - 1, px + 1, px, px };
                    const int ny[4] = { py, py, py - 1, py + 1 };
                    for (int k = 0; k < 4; ++k) {
                        if (nx[k] < 0 || nx[k] >= W || ny[k] < 0 || ny[k] >= H) continue;
                        const int n = ny[k] * W + nx[k];
                        if (mask[n]) continue;
                        if (within(p, n)) {
                            mask[n] = 255;
                            stack.push_back(n);
                        }
                    }
                }
                return mask;
            }
        } // anonymous namespace

        void FloodFillTolerance(PFXImage& image, int x, int y, const std::vector<double>& ink, double tolerance, FloodMatch match) {
            vips::VImage work = image.cast(VIPS_FORMAT_UCHAR);
            const int W = work.width();
            const int H = work.height();
            const int B = work.bands();
            if (W <= 0 || H <= 0 || B <= 0) return;
            std::vector<unsigned char> mask = MagicWandBuffer(work, x, y, tolerance, match);

            size_t bytes = 0;
            unsigned char* raw = static_cast<unsigned char*>(work.write_to_memory(&bytes));
            std::vector<unsigned char> pix(raw, raw + bytes);
            g_free(raw);

            const int n = std::min(static_cast<int>(ink.size()), B);
            for (size_t i = 0; i < mask.size(); ++i) {
                if (!mask[i]) continue;
                unsigned char* px = &pix[i * B];
                for (int c = 0; c < n; ++c) {
                    double v = ink[c];
                    px[c] = static_cast<unsigned char>(v < 0.0 ? 0.0 : (v > 255.0 ? 255.0 : v));
                }
            }
            // vips must OWN a copy of the pixels: plain new_from_memory only wraps
            // the caller's buffer, and copy_memory() on an already-memory image
            // just adds a reference — so the result would dangle onto this local
            // `pix` vector once the function returns and be read (freed) later when
            // the pipeline is evaluated. Call the C vips_image_new_from_memory_copy
            // (which copies) directly rather than the C++ VImage::new_from_memory_copy
            // wrapper, which older libvips (e.g. 8.12) don't expose; VImage steals
            // the returned reference.
            image = PFXImage(vips::VImage(vips_image_new_from_memory_copy(
                pix.data(), pix.size(), W, H, B, VIPS_FORMAT_UCHAR)));
        }

        PFXImage MagicWandMask(const PFXImage& image, int x, int y, double tolerance, FloodMatch match) {
            const int W = image.width();
            const int H = image.height();
            std::vector<unsigned char> mask = MagicWandBuffer(image, x, y, tolerance, match);
            // vips must own the mask pixels; plain new_from_memory + copy_memory()
            // would leave the returned image pointing at this local `mask` buffer
            // (copy_memory only refs an already-memory image), which is then read
            // after free when the Ifthenelse pipeline is evaluated — a garbled mask
            // on Linux and a worker-thread segfault on Windows. Use the C
            // vips_image_new_from_memory_copy (which copies) instead of the C++
            // VImage::new_from_memory_copy wrapper, absent in older libvips (e.g.
            // 8.12); VImage steals the returned reference.
            return PFXImage(vips::VImage(vips_image_new_from_memory_copy(
                mask.data(), mask.size(), W, H, 1, VIPS_FORMAT_UCHAR)));
        }

        void Circle(PFXImage& image, int cx, int cy, int radius, const std::vector<double>& ink, bool fill) {
            image.draw_circle(ink, cx, cy, radius, vips::VImage::option()->set("fill", fill));
        }

        void Rect(PFXImage& image, int left, int top, int width, int height, const std::vector<double>& ink, bool fill) {
            image.draw_rect(ink, left, top, width, height, vips::VImage::option()->set("fill", fill));
        }

        void Line(PFXImage& image, int x1, int y1, int x2, int y2, const std::vector<double>& ink) { image.draw_line(ink, x1, y1, x2, y2); }
        void Point(PFXImage& image, int x, int y, const std::vector<double>& ink) { image.draw_rect(ink, x, y, 1, 1); }
        void FloodFill(PFXImage& image, int x, int y, const std::vector<double>& ink) { image.draw_flood(ink, x, y); }
        void FloodFillEqual(PFXImage& image, int x, int y, const std::vector<double>& ink, const std::vector<double>& target) { image.draw_flood(ink, x, y, vips::VImage::option()->set("equal", true)); }
        void Smudge(PFXImage& image, int left, int top, int width, int height) { image.draw_smudge(left, top, width, height); }
        void Insert(PFXImage& image, const PFXImage& sub, int x, int y) { image.draw_image(sub, x, y); }
        void Mask(PFXImage& image, const PFXImage& mask, int x, int y, const std::vector<double>& ink) { image.draw_mask(ink, mask, x, y); }

    } // namespace Draw

// ============================================================================
// CONVOLUTION NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace Convolution {

        PFXImage GaussianBlur(const PFXImage& image, double sigma) { return PFXImage(image.gaussblur(sigma)); }
        PFXImage Blur(const PFXImage& image, int radius) { return GaussianBlur(image, radius / 2.0); }

        PFXImage BoxBlur(const PFXImage& image, int radius) {
            // conv needs a one-band matrix image; new_from_image would create a
            // size²-band constant image and fail with "matrix image must have one band".
            int size = radius * 2 + 1;
            std::vector<double> values(size * size, 1.0 / (size * size));
            vips::VImage kernel = vips::VImage::new_matrix(size, size, values.data(), static_cast<int>(values.size()));
            return PFXImage(image.conv(kernel));
        }

        PFXImage CannyBlur(const PFXImage& image, double sigma) { return GaussianBlur(image, sigma); }
        PFXImage Sharpen(const PFXImage& image, double sigma, double x1, double m2) { return PFXImage(image.sharpen(vips::VImage::option()->set("sigma", sigma)->set("x1", x1)->set("m2", m2))); }

        PFXImage UnsharpMask(const PFXImage& image, double sigma, double amount) {
            vips::VImage blurred = image.gaussblur(sigma);
            return PFXImage(image.linear(1.0 + amount, 0.0).subtract(blurred.linear(amount, 0.0)));
        }

        PFXImage Sobel(const PFXImage& image) { return PFXImage(image.sobel()); }
        PFXImage Canny(const PFXImage& image, double sigma, double low, double high) { return PFXImage(image.canny(vips::VImage::option()->set("sigma", sigma)->set("precision", VIPS_PRECISION_FLOAT))); }

        PFXImage Laplacian(const PFXImage& image) {
            vips::VImage kernel = vips::VImage::new_matrixv(3, 3, 0.0, -1.0, 0.0, -1.0, 4.0, -1.0, 0.0, -1.0, 0.0);
            return PFXImage(image.conv(kernel));
        }

        PFXImage Prewitt(const PFXImage& image) {
            vips::VImage kernelX = vips::VImage::new_matrixv(3, 3, -1.0, 0.0, 1.0, -1.0, 0.0, 1.0, -1.0, 0.0, 1.0);
            vips::VImage kernelY = vips::VImage::new_matrixv(3, 3, -1.0, -1.0, -1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0);
            vips::VImage gx = image.conv(kernelX);
            vips::VImage gy = image.conv(kernelY);
            return PFXImage((gx.pow(2).add(gy.pow(2))).pow(0.5));
        }

        PFXImage Scharr(const PFXImage& image) {
            vips::VImage kernelX = vips::VImage::new_matrixv(3, 3, -3.0, 0.0, 3.0, -10.0, 0.0, 10.0, -3.0, 0.0, 3.0);
            vips::VImage kernelY = vips::VImage::new_matrixv(3, 3, -3.0, -10.0, -3.0, 0.0, 0.0, 0.0, 3.0, 10.0, 3.0);
            vips::VImage gx = image.conv(kernelX);
            vips::VImage gy = image.conv(kernelY);
            return PFXImage((gx.pow(2).add(gy.pow(2))).pow(0.5));
        }

        PFXImage Convolve(const PFXImage& image, const PFXImage& mask) { return PFXImage(image.conv(mask)); }
        PFXImage ConvolveSeparable(const PFXImage& image, const PFXImage& hMask, const PFXImage& vMask) { return PFXImage(image.convsep(hMask)); }
        PFXImage ConvolveInt(const PFXImage& image, const PFXImage& mask, int scale, int offset) { return PFXImage(image.convi(mask)); }

        PFXImage CreateGaussianKernel(double sigma, double minAmpl) { return PFXImage::gaussmat(sigma, minAmpl); }
        PFXImage CreateLoGKernel(double sigma, double minAmpl) { return PFXImage::logmat(sigma, minAmpl); }
        PFXImage CreateSharpenKernel(double sigma, double x1, double m2) { return PFXImage::gaussmat(sigma, 0.2); }
        PFXImage CreateMatrix(int width, int height, std::vector<double>& values) { return PFXImage::new_matrix(width, height, values.data(), values.size()); }

        PFXImage Fastcor(const PFXImage& image, const PFXImage& ref) { return PFXImage(image.fastcor(ref)); }
        PFXImage Spcor(const PFXImage& image, const PFXImage& ref) { return PFXImage(image.spcor(ref)); }

    } // namespace Convolution

// ============================================================================
// CONVERSION NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace Conversion {

        PFXImage Cast(const PFXImage& image, BandFormat format, bool shift) { return PFXImage(image.cast((VipsBandFormat)format, vips::VImage::option()->set("shift", shift))); }
        PFXImage CastUchar(const PFXImage& image) { return Cast(image, BandFormat::FmtUChar); }
        PFXImage CastUshort(const PFXImage& image) { return Cast(image, BandFormat::FmtUShort); }
        PFXImage CastFloat(const PFXImage& image) { return Cast(image, BandFormat::FmtFloat); }
        PFXImage CastDouble(const PFXImage& image) { return Cast(image, BandFormat::FmtDouble); }
        PFXImage Scale(const PFXImage& image, double exp) { return PFXImage(image.scale(vips::VImage::option()->set("exp", exp))); }
        PFXImage Msb(const PFXImage& image, int band) { return band < 0 ? PFXImage(image.msb()) : PFXImage(image.msb(vips::VImage::option()->set("band", band))); }
        PFXImage Byteswap(const PFXImage& image) { return PFXImage(image.byteswap()); }

        PFXImage Arrayjoin(const std::vector<PFXImage>& images, int across) {
            std::vector<vips::VImage> vipsImages;
            for (const auto& img : images) vipsImages.push_back(img);
            return across > 0 ? PFXImage::arrayjoin(vipsImages, vips::VImage::option()->set("across", across)) : PFXImage::arrayjoin(vipsImages);
        }

        PFXImage Grid(const PFXImage& image, int tileHeight, int across, int down) { return PFXImage(image.grid(tileHeight, across, down)); }
        PFXImage Wrap(const PFXImage& image, int x, int y) { return PFXImage(image.wrap(vips::VImage::option()->set("x", x)->set("y", y))); }
        PFXImage Unwrap(const PFXImage& image, int x, int y) { return Wrap(image, -x, -y); }
        PFXImage Copy(const PFXImage& image) { return PFXImage(image.copy()); }
        PFXImage CopyMemory(const PFXImage& image) { return PFXImage(image.copy_memory()); }

        std::vector<uint8_t> ToMemory(const PFXImage& image) {
            size_t size; void* data = image.write_to_memory(&size);
            std::vector<uint8_t> result(static_cast<uint8_t*>(data), static_cast<uint8_t*>(data) + size);
            g_free(data);
            return result;
        }

        // As declared (const void*): the definition took void* and so was a
        // second overload, and the declared one was never defined.
        PFXImage FromMemory(const void* data, int width, int height, int bands, BandFormat format) {
            return PFXImage::FromMemory(const_cast<void*>(data), width, height, bands, format);
        }

        PFXImage Replicate(const PFXImage& image, int across, int down) { return PFXImage(image.replicate(across, down)); }
        PFXImage Embed(const PFXImage& image, int x, int y, int width, int height, Extend extend) { return PFXImage(image.embed(x, y, width, height, vips::VImage::option()->set("extend", (VipsExtend)extend))); }
        PFXImage Gravity(const PFXImage& image, int direction, int width, int height, Extend extend) { return PFXImage(image.gravity(static_cast<VipsCompassDirection>(direction), width, height, vips::VImage::option()->set("extend", (VipsExtend)extend))); }
        PFXImage Subsample(const PFXImage& image, int xfac, int yfac) { return PFXImage(image.subsample(xfac, yfac == 0 ? xfac : yfac)); }
        PFXImage Zoom(const PFXImage& image, int xfac, int yfac) { return PFXImage(image.zoom(xfac, yfac == 0 ? xfac : yfac)); }
        PFXImage Join(const PFXImage& a, const PFXImage& b, Direction direction, bool expand, int shim, const std::vector<double>& background) { return PFXImage(a.join(b, (VipsDirection)direction, vips::VImage::option()->set("expand", expand)->set("shim", shim)->set("background", background))); }
        PFXImage ExtractArea(const PFXImage& image, int left, int top, int width, int height) { return PFXImage(image.extract_area(left, top, width, height)); }
        PFXImage Crop(const PFXImage& image, int left, int top, int width, int height) { return ExtractArea(image, left, top, width, height); }
        PFXImage SmartCrop(const PFXImage& image, int width, int height) { return PFXImage(image.smartcrop(width, height)); }
        PFXImage Insert(const PFXImage& main, const PFXImage& sub, int x, int y, bool expand) { return PFXImage(main.insert(sub, x, y, vips::VImage::option()->set("expand", expand))); }

    } // namespace Conversion

// ============================================================================
// RESAMPLE NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace Resample {

        PFXImage Resize(const PFXImage& image, double scale, Kernel kernel) { return PFXImage(image.resize(scale, vips::VImage::option()->set("kernel", (VipsKernel)kernel))); }
        PFXImage Resize(const PFXImage& image, double hscale, double vscale, Kernel kernel) { return PFXImage(image.resize(hscale, vips::VImage::option()->set("vscale", vscale)->set("kernel", (VipsKernel)kernel))); }
        PFXImage ResizeTo(const PFXImage& image, int width, int height, Kernel kernel) { return Resize(image, static_cast<double>(width) / image.width(), static_cast<double>(height) / image.height(), kernel); }
        PFXImage Thumbnail(const PFXImage& image, int width, int height) { return height == 0 ? PFXImage(image.thumbnail_image(width)) : PFXImage(image.thumbnail_image(width, vips::VImage::option()->set("height", height))); }
        PFXImage ThumbnailFile(const std::string& filename, int width, int height) { return height == 0 ? PFXImage::thumbnail(filename.c_str(), width) : PFXImage::thumbnail(filename.c_str(), width, vips::VImage::option()->set("height", height)); }
        PFXImage Reduce(const PFXImage& image, double xshrink, double yshrink, Kernel kernel) { return PFXImage(image.reduce(xshrink, yshrink, vips::VImage::option()->set("kernel", (VipsKernel)kernel))); }
        PFXImage Shrink(const PFXImage& image, double xshrink, double yshrink) { return PFXImage(image.shrink(xshrink, yshrink)); }
        PFXImage Shrinkh(const PFXImage& image, int hshrink) { return PFXImage(image.shrinkh(hshrink)); }
        PFXImage Shrinkv(const PFXImage& image, int vshrink) { return PFXImage(image.shrinkv(vshrink)); }
        PFXImage Mapim(const PFXImage& image, const PFXImage& index) { return PFXImage(image.mapim(index)); }

        PFXImage Rotate(const PFXImage& image, double angle) { return PFXImage(image.rotate(angle)); }
        PFXImage Rot90(const PFXImage& image) { return PFXImage(image.rot(VIPS_ANGLE_D90)); }
        PFXImage Rot180(const PFXImage& image) { return PFXImage(image.rot(VIPS_ANGLE_D180)); }
        PFXImage Rot270(const PFXImage& image) { return PFXImage(image.rot(VIPS_ANGLE_D270)); }
        PFXImage Rot(const PFXImage& image, Angle angle) { return PFXImage(image.rot((VipsAngle)angle)); }

        PFXImage FlipHorizontal(const PFXImage& image) { return PFXImage(image.flip(VIPS_DIRECTION_HORIZONTAL)); }
        PFXImage FlipVertical(const PFXImage& image) { return PFXImage(image.flip(VIPS_DIRECTION_VERTICAL)); }
        PFXImage Flip(const PFXImage& image, Direction direction) { return PFXImage(image.flip((VipsDirection)direction)); }

        PFXImage Affine(const PFXImage& image, double a, double b, double c, double d, double odx, double ody, Kernel kernel) {
            return PFXImage(image.affine({a, b, c, d}, vips::VImage::option()->set("odx", odx)->set("ody", ody)->set("interpolate", vips_interpolate_new("bicubic"))));
        }

        PFXImage Similarity(const PFXImage& image, double scale, double angle, double odx, double ody) { return PFXImage(image.similarity(vips::VImage::option()->set("scale", scale)->set("angle", angle)->set("odx", odx)->set("ody", ody))); }
        PFXImage Quadratic(const PFXImage& image, const PFXImage& coeff) { return PFXImage(image.quadratic(coeff)); }
        PFXImage Autorot(const PFXImage& image) { return PFXImage(image.autorot()); }
        double FindAngle(const PFXImage& image) { return 0.0; }
        PFXImage Deskew(const PFXImage& image, double threshold) { double angle = FindAngle(image); return std::abs(angle) > threshold ? Rotate(image, -angle) : image; }

    } // namespace Resample

// ============================================================================
// GENERATE NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace Generate {

        PFXImage Black(int width, int height, int bands) { return PFXImage::black(width, height, vips::VImage::option()->set("bands", bands)); }
        PFXImage White(int width, int height, int bands) { return PFXImage::black(width, height, vips::VImage::option()->set("bands", bands)).invert(); }
        PFXImage Grey(int width, int height, double grey) { return PFXImage::grey(width, height, vips::VImage::option()->set("uchar", true)); }
        PFXImage Solid(int width, int height, const std::vector<double>& pixel) { return PFXImage::CreateSolid(width, height, pixel); }
        PFXImage Zone(int width, int height) { return PFXImage::zone(width, height); }
        PFXImage Sines(int width, int height, bool uchar, double hfreq, double vfreq) { return PFXImage::sines(width, height, vips::VImage::option()->set("uchar", uchar)->set("hfreq", hfreq)->set("vfreq", vfreq)); }
        PFXImage Eye(int width, int height, double factor) { return PFXImage::eye(width, height, vips::VImage::option()->set("factor", factor)); }
        PFXImage Xyz(int width, int height) { return PFXImage::xyz(width, height); }
        PFXImage Gaussnoise(int width, int height, double mean, double sigma) { return PFXImage::gaussnoise(width, height, vips::VImage::option()->set("mean", mean)->set("sigma", sigma)); }
        PFXImage Perlin(int width, int height, int cellSize) { return PFXImage::perlin(width, height, vips::VImage::option()->set("cell_size", cellSize)); }
        PFXImage Worley(int width, int height, int cellSize) { return PFXImage::worley(width, height, vips::VImage::option()->set("cell_size", cellSize)); }
        PFXImage Identity(int bands, bool ushort, int size) { return PFXImage::identity(vips::VImage::option()->set("bands", bands)->set("ushort", ushort)->set("size", size)); }

        PFXImage LinearGradient(int width, int height, Direction direction) {
            vips::VImage xyz = vips::VImage::xyz(width, height);
            if (direction == Direction::Horizontal) return PFXImage(xyz.extract_band(0).linear(255.0 / width, 0.0).cast(VIPS_FORMAT_UCHAR));
            return PFXImage(xyz.extract_band(1).linear(255.0 / height, 0.0).cast(VIPS_FORMAT_UCHAR));
        }

        PFXImage RadialGradient(int width, int height) {
            vips::VImage xyz = vips::VImage::xyz(width, height);
            double cx = width / 2.0, cy = height / 2.0;
            vips::VImage x = xyz.extract_band(0).linear(1.0, -cx);
            vips::VImage y = xyz.extract_band(1).linear(1.0, -cy);
            vips::VImage dist = (x.pow(2).add(y.pow(2))).pow(0.5);
            return PFXImage(dist.linear(255.0 / std::sqrt(cx * cx + cy * cy), 0.0).cast(VIPS_FORMAT_UCHAR));
        }

        PFXImage Text(const std::string& text, const std::string& font, int width, int height, int dpi) {
            auto options = vips::VImage::option()->set("font", font.c_str())->set("dpi", dpi);
            if (width > 0) options->set("width", width);
            if (height > 0) options->set("height", height);
            return PFXImage::text(text.c_str(), options);
        }

        PFXImage Mask(int width, int height, double optical, double reject) { return PFXImage::mask_ideal(width, height, reject); }
        PFXImage MaskIdeal(int width, int height, double frequencyCutoff) { return PFXImage::mask_ideal(width, height, frequencyCutoff); }
        PFXImage MaskButterworth(int width, int height, double order, double frequencyCutoff, double amplitudeCutoff) { return PFXImage::mask_butterworth(width, height, order, frequencyCutoff, amplitudeCutoff); }
        PFXImage MaskGaussian(int width, int height, double frequencyCutoff, double amplitudeCutoff) { return PFXImage::mask_gaussian(width, height, frequencyCutoff, amplitudeCutoff); }
        PFXImage MaskRing(int width, int height, double frequency, double ringwidth) { return PFXImage::mask_ideal_ring(width, height, frequency, ringwidth); }
        PFXImage NewFromImage(const PFXImage& source, const std::vector<double>& pixel) { return PFXImage(source.new_from_image(pixel)); }
        PFXImage CopyBlank(const PFXImage& source) { return PFXImage(source.new_from_image(0.0)); }

    } // namespace Generate

// ============================================================================
// HEADER NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace Header {

        int GetWidth(const PFXImage& image) { return image.Width(); }
        int GetHeight(const PFXImage& image) { return image.Height(); }
        int GetBands(const PFXImage& image) { return image.Bands(); }
        BandFormat GetFormat(const PFXImage& image) { return image.GetFormat(); }
        Interpretation GetInterpretation(const PFXImage& image) { return image.GetInterpretation(); }
        double GetXres(const PFXImage& image) { return image.Xres(); }
        double GetYres(const PFXImage& image) { return image.Yres(); }
        void SetXres(PFXImage& image, double xres) { image.set("xres", xres); }
        void SetYres(PFXImage& image, double yres) { image.set("yres", yres); }
        int GetXoffset(const PFXImage& image) { return image.xoffset(); }
        int GetYoffset(const PFXImage& image) { return image.yoffset(); }
        void SetXoffset(PFXImage& image, int offset) { image.set("xoffset", offset); }
        void SetYoffset(PFXImage& image, int offset) { image.set("yoffset", offset); }
        bool HasField(const PFXImage& image, const std::string& field) { return image.get_typeof(field.c_str()) != 0; }
        std::string GetString(const PFXImage& image, const std::string& field) { return image.get_string(field.c_str()); }
        int GetInt(const PFXImage& image, const std::string& field) { return image.get_int(field.c_str()); }
        double GetDouble(const PFXImage& image, const std::string& field) { return image.get_double(field.c_str()); }
        std::vector<double> GetArrayDouble(const PFXImage& image, const std::string& field) { return image.get_array_double(field.c_str()); }
        void SetString(PFXImage& image, const std::string& field, const std::string& value) { image.set(field.c_str(), value.c_str()); }
        void SetInt(PFXImage& image, const std::string& field, int value) { image.set(field.c_str(), value); }
        void SetDouble(PFXImage& image, const std::string& field, double value) { image.set(field.c_str(), value); }
        void SetArrayDouble(PFXImage& image, const std::string& field, const std::vector<double>& value) { image.set(field.c_str(), value); }
        bool RemoveField(PFXImage& image, const std::string& field) { return image.remove(field.c_str()); }
        std::vector<std::string> GetFields(const PFXImage& image) {
            std::vector<std::string> out;
            VipsImage* im = const_cast<PFXImage&>(image).get_image();
            if (!im) return out;
            gchar** names = vips_image_get_fields(im);
            if (!names) return out;
            for (int i = 0; names[i]; ++i) out.emplace_back(names[i]);
            g_strfreev(names);
            return out;
        }

        namespace {
            // The fields libvips reports for every image it has decoded. They
            // describe the pixels in memory, not anything the file carried, so
            // HasMetadata() does not count them - otherwise every image, even
            // one built from a raw buffer, would look like it had metadata.
            bool IsGeometryField(const std::string& field) {
                static const std::set<std::string> geometry = {
                    "width", "height", "bands", "format", "coding", "interpretation",
                    "xres", "yres", "xoffset", "yoffset", "filename", "vips-loader",
                    "vips-sequential", "vips-blob", "vips-concurrency", "vips-level",
                    "vips-image-history"
                };
                return geometry.count(field) > 0;
            }

            std::string MetadataGroupOf(const std::string& field) {
                if (field.rfind("exif-", 0) == 0) return "EXIF";
                if (field.rfind("xmp", 0) == 0)   return "XMP";
                if (field.rfind("iptc", 0) == 0)  return "IPTC";
                if (field.rfind("icc", 0) == 0)   return "Colour";
                if (IsGeometryField(field))       return "Image";
                return "Other";
            }

            // "exif-ifd0-Make" -> "Make"; everything else keeps its own name.
            std::string MetadataKeyOf(const std::string& field) {
                if (field.rfind("exif-", 0) != 0) return field;
                const size_t dash = field.rfind('-');
                if (dash == std::string::npos || dash + 1 >= field.size()) return field;
                return field.substr(dash + 1);
            }

            std::string MetadataValueOf(VipsImage* im, const std::string& field) {
                const GType type = vips_image_get_typeof(im, field.c_str());
                if (type == VIPS_TYPE_BLOB || type == VIPS_TYPE_ARRAY_DOUBLE ||
                    type == VIPS_TYPE_ARRAY_INT) {
                    const void* data = nullptr;
                    size_t length = 0;
                    if (type == VIPS_TYPE_BLOB &&
                        vips_image_get_blob(im, field.c_str(), &data, &length) == 0) {
                        return std::to_string(length) + " bytes";
                    }
                }
                char* text = nullptr;
                if (vips_image_get_as_string(im, field.c_str(), &text) != 0 || !text) return "";
                std::string value(text);
                g_free(text);
                // One-line values only: a multi-line blob dumped into a table
                // destroys the layout, and the interesting part is the head.
                const size_t nl = value.find('\n');
                if (nl != std::string::npos) value = value.substr(0, nl) + " ...";
                if (value.size() > 512) value = value.substr(0, 509) + "...";
                return value;
            }

            int MetadataGroupOrder(const std::string& group) {
                if (group == "Image")  return 0;
                if (group == "EXIF")   return 1;
                if (group == "IPTC")   return 2;
                if (group == "XMP")    return 3;
                if (group == "Colour") return 4;
                return 5;
            }
        }

        namespace {
            // "((VipsInterpretation) VIPS_INTERPRETATION_sRGB)" is how libvips
            // prints an enum; a person wants "sRGB".
            std::string PrettyEnum(const std::string& raw, const std::string& prefix) {
                const size_t at = raw.rfind(prefix);
                if (at == std::string::npos) return raw;
                std::string tail = raw.substr(at + prefix.size());
                while (!tail.empty() && (tail.back() == ')' || std::isspace(static_cast<unsigned char>(tail.back())))) {
                    tail.pop_back();
                }
                return tail.empty() ? raw : tail;
            }

            std::string Unquote(const std::string& raw) {
                if (raw.size() >= 2 && raw.front() == '"' && raw.back() == '"') {
                    return raw.substr(1, raw.size() - 2);
                }
                return raw;
            }

            std::string TrimZeros(double value) {
                std::ostringstream out;
                out << std::fixed << std::setprecision(value < 10.0 ? 1 : 0) << value;
                std::string text = out.str();
                if (text.find('.') != std::string::npos) {
                    while (!text.empty() && text.back() == '0') text.pop_back();
                    if (!text.empty() && text.back() == '.') text.pop_back();
                }
                return text;
            }

            // The "Image" group: what the pixels are, said the way a person
            // would say it, rather than the dozen raw fields libvips keeps.
            void AppendImageGroup(VipsImage* im, const PFXImage& image, std::vector<MetadataEntry>& out) {
                auto add = [&out](const std::string& key, const std::string& value) {
                    if (!value.empty()) out.push_back(MetadataEntry{"Image", key, value});
                };
                add("Dimensions", std::to_string(vips_image_get_width(im)) + " x " +
                                  std::to_string(vips_image_get_height(im)) + " px");
                add("Channels", std::to_string(vips_image_get_bands(im)));
                if (vips_image_get_typeof(im, "interpretation") != 0) {
                    add("Colour space", PrettyEnum(MetadataValueOf(im, "interpretation"),
                                                   "VIPS_INTERPRETATION_"));
                }
                if (vips_image_get_typeof(im, "format") != 0) {
                    add("Sample format", PrettyEnum(MetadataValueOf(im, "format"), "VIPS_FORMAT_"));
                }
                // libvips keeps resolution in pixels per millimetre.
                const double xres = vips_image_get_xres(im) * 25.4;
                const double yres = vips_image_get_yres(im) * 25.4;
                // 1 pixel per mm (25.4 dpi) is what libvips reports when the
                // file stores no resolution at all.
                const bool unset = std::fabs(xres - 25.4) < 0.001 && std::fabs(yres - 25.4) < 0.001;
                if (xres > 0.01 && !unset) {
                    add("Resolution", std::fabs(xres - yres) < 0.01
                            ? TrimZeros(xres) + " dpi"
                            : TrimZeros(xres) + " x " + TrimZeros(yres) + " dpi");
                }
                if (vips_image_get_typeof(im, "vips-loader") != 0) {
                    add("Read by", MetadataValueOf(im, "vips-loader"));
                }
                if (vips_image_get_typeof(im, "filename") != 0) {
                    // The name only: a full path is longer than everything
                    // else put together, and a table column sized for it
                    // squeezes every other column to nothing.
                    const std::string path = Unquote(MetadataValueOf(im, "filename"));
                    const size_t slash = path.find_last_of("/\\");
                    add("File", slash == std::string::npos ? path : path.substr(slash + 1));
                }
                (void)image;
            }
        }

        std::vector<MetadataEntry> ReadMetadata(const PFXImage& image) {
            std::vector<MetadataEntry> entries;
            VipsImage* im = const_cast<PFXImage&>(image).get_image();
            if (!im) return entries;

            AppendImageGroup(im, image, entries);
            const size_t imageGroupSize = entries.size();

            const std::vector<std::string> fields = GetFields(image);
            std::vector<ExifField> exifFields;
            // IPTC / XMP found in ImageMagick's PNG "Raw profile type" text
            // chunks. Used only when the file has no native block of the kind.
            std::vector<DecodedTag> rawIptc, rawXmp;
            bool nativeIptc = false, nativeXmp = false;
            const bool hasExifTags = std::any_of(fields.begin(), fields.end(), [](const std::string& f) {
                return f.rfind("exif-ifd", 0) == 0;
            });
            for (const auto& field : fields) {
                // The geometry fields are already said better above.
                if (IsGeometryField(field)) continue;
                // The raw EXIF block, once libvips has listed its tags one by one.
                if (field == "exif-data" && hasExifTags) continue;
                // EXIF tags are formatted together below: a value can depend
                // on another field (GPSLatitudeRef, ResolutionUnit).
                if (field.rfind("exif-ifd", 0) == 0 && field.size() > 10 && field[9] == '-') {
                    char* text = nullptr;
                    if (vips_image_get_as_string(im, field.c_str(), &text) == 0 && text) {
                        exifFields.push_back(ExifField{field[8] - '0', field.substr(10), text});
                        g_free(text);
                    }
                    continue;
                }
                // libvips leaves IPTC and XMP as raw blocks; decode them into
                // one row per tag. A block that does not decode keeps its
                // "N bytes" row, so it is still visible that one is there.
                if (field == "iptc-data" || field == "xmp-data") {
                    const void* data = nullptr;
                    size_t length = 0;
                    if (vips_image_get_blob(im, field.c_str(), &data, &length) == 0 && data) {
                        const bool iptc = field == "iptc-data";
                        const auto tags = iptc ? DecodeIPTC(data, length) : DecodeXMP(data, length);
                        for (const auto& tag : tags) {
                            entries.push_back(MetadataEntry{iptc ? "IPTC" : "XMP", tag.first, tag.second});
                        }
                        if (!tags.empty()) (iptc ? nativeIptc : nativeXmp) = true;
                        if (!tags.empty()) continue;
                    }
                }
                // ImageMagick writes IPTC / XMP / 8BIM into a PNG as a text
                // chunk of hex digits; decode it instead of showing the hex.
                if (field.rfind("png-comment-", 0) == 0 &&
                    field.find("-Raw profile type ") != std::string::npos) {
                    const char* text = nullptr;
                    std::string name, bytes;
                    if (vips_image_get_string(im, field.c_str(), &text) == 0 && text &&
                        DecodeRawProfile(text, name, bytes)) {
                        if (name == "iptc" || name == "8bim") {
                            auto tags = DecodeIPTC(bytes.data(), bytes.size());
                            if (rawIptc.empty()) rawIptc = std::move(tags);   // iptc and 8bim carry the same
                            continue;
                        }
                        if (name == "xmp") {
                            rawXmp = DecodeXMP(bytes.data(), bytes.size());
                            continue;
                        }
                        entries.push_back(MetadataEntry{"Other", name + " profile",
                                                        std::to_string(bytes.size()) + " bytes"});
                        continue;
                    }
                }
                MetadataEntry entry;
                entry.group = MetadataGroupOf(field);
                entry.key = MetadataKeyOf(field);
                entry.value = MetadataValueOf(im, field);
                if (entry.value.empty()) continue;
                // libvips' own fields: flags as Yes / No, the loop count, frame
                // delays, a palette by size; and the ones that repeat EXIF or
                // the Image group are left out.
                if (entry.group == "Other" && !TidyOtherValue(field, entry.value, hasExifTags)) continue;
                entries.push_back(std::move(entry));
            }

            for (const auto& tag : HumanizeExif(exifFields)) {
                entries.push_back(MetadataEntry{"EXIF", tag.first, tag.second});
            }
            if (!nativeIptc) {
                for (const auto& tag : rawIptc) entries.push_back(MetadataEntry{"IPTC", tag.first, tag.second});
            }
            if (!nativeXmp) {
                for (const auto& tag : rawXmp) entries.push_back(MetadataEntry{"XMP", tag.first, tag.second});
            }

            // Tag names as a person reads them ("Date taken", not
            // "DateTimeOriginal"); the Image group is written that way already.
            for (size_t i = imageGroupSize; i < entries.size(); ++i) {
                entries[i].key = FriendlyTagName(entries[i].group, entries[i].key);
            }

            // The Image group keeps the order it was written in; the file's own
            // blocks are alphabetical within each group.
            std::stable_sort(entries.begin() + imageGroupSize, entries.end(),
                             [](const MetadataEntry& a, const MetadataEntry& b) {
                                 const int ga = MetadataGroupOrder(a.group), gb = MetadataGroupOrder(b.group);
                                 if (ga != gb) return ga < gb;
                                 return a.key < b.key;
                             });
            return entries;
        }

        namespace {
            // A Markdown table cell must not contain a bare pipe or a newline,
            // and the characters Markdown reads as emphasis have to be escaped
            // or a value like VIPS_CODING_NONE comes out italicised with its
            // underscores eaten.
            std::string EscapeTableCell(const std::string& text) {
                static const std::string specials = "\\`*_[]()#";
                std::string out;
                out.reserve(text.size() + 8);
                for (char c : text) {
                    if (c == '|') { out += "\\|"; continue; }
                    if (c == '\n' || c == '\r') { out += ' '; continue; }
                    if (specials.find(c) != std::string::npos) out += '\\';
                    out += c;
                }
                return out;
            }
        }

        std::string MetadataToText(const std::vector<MetadataEntry>& entries, MetadataTextFormat format) {
            using UltraCanvas::Tr;
            if (entries.empty()) {
                return format == MetadataTextFormat::Markdown
                        ? "_" + Tr("No metadata.") + "_\n"
                        : Tr("No metadata.") + "\n";
            }

            std::ostringstream out;
            std::string group;
            size_t keyWidth = 0;
            for (size_t i = 0; i < entries.size(); ++i) {
                const MetadataEntry& entry = entries[i];
                if (entry.group != group) {
                    group = entry.group;
                    if (i > 0) out << "\n";
                    if (format == MetadataTextFormat::Markdown) {
                        out << "## " << group << "\n\n"
                            << "| " << Tr("Tag") << " | " << Tr("Value") << " |\n| --- | --- |\n";
                    } else {
                        out << group << "\n" << std::string(group.size(), '-') << "\n";
                        // Pad the keys of this group so the values line up in
                        // a monospaced view.
                        keyWidth = 0;
                        for (size_t j = i; j < entries.size() && entries[j].group == group; ++j) {
                            keyWidth = std::max(keyWidth, entries[j].key.size());
                        }
                    }
                }
                if (format == MetadataTextFormat::Markdown) {
                    out << "| " << EscapeTableCell(entry.key) << " | "
                        << EscapeTableCell(entry.value) << " |\n";
                } else {
                    out << "  " << entry.key
                        << std::string(keyWidth > entry.key.size() ? keyWidth - entry.key.size() : 0, ' ')
                        << " : " << entry.value << "\n";
                }
            }
            return out.str();
        }

        std::string MetadataToText(const PFXImage& image, MetadataTextFormat format) {
            return MetadataToText(ReadMetadata(image), format);
        }

        bool HasMetadata(const PFXImage& image) {
            for (const auto& field : GetFields(image)) {
                if (!IsGeometryField(field)) return true;
            }
            return false;
        }

        std::string GetExifString(const PFXImage& image, const std::string& tag) { std::string field = "exif-ifd0-" + tag; return HasField(image, field) ? GetString(image, field) : ""; }
        int GetOrientation(const PFXImage& image) { return HasField(image, "orientation") ? GetInt(image, "orientation") : 1; }
        std::string GetFilename(const PFXImage& image) { return image.GetSourceFilename(); }
        size_t GetMemorySize(const PFXImage& image) { return image.GetMemorySize(); }
        std::string GetHistory(const PFXImage& image) { return HasField(image, "vips-image-history") ? GetString(image, "vips-image-history") : ""; }
        void SetHistory(PFXImage& image, const std::string& history) { SetString(image, "vips-image-history", history); }

    } // namespace Header

// ============================================================================
// MORPHOLOGY NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace Morphology {

        PFXImage Erode(const PFXImage& image, const PFXImage& mask) { return PFXImage(image.morph(mask, VIPS_OPERATION_MORPHOLOGY_ERODE)); }
        PFXImage Dilate(const PFXImage& image, const PFXImage& mask) { return PFXImage(image.morph(mask, VIPS_OPERATION_MORPHOLOGY_DILATE)); }
        PFXImage Open(const PFXImage& image, const PFXImage& mask) { return PFXImage(image.morph(mask, VIPS_OPERATION_MORPHOLOGY_ERODE).morph(mask, VIPS_OPERATION_MORPHOLOGY_DILATE)); }
        PFXImage Close(const PFXImage& image, const PFXImage& mask) { return PFXImage(image.morph(mask, VIPS_OPERATION_MORPHOLOGY_DILATE).morph(mask, VIPS_OPERATION_MORPHOLOGY_ERODE)); }
        PFXImage Rank(const PFXImage& image, int width, int height, int index) { return PFXImage(image.rank(width, height, index)); }
        PFXImage Median(const PFXImage& image, int size) { return PFXImage(image.median(size)); }
        double Countlines(const PFXImage& image, Direction direction) { return image.countlines(static_cast<VipsDirection>(direction)); }

        PFXImage CreateDisk(int radius) {
            int size = radius * 2 + 1;
            std::vector<double> data(size * size, 0.0);
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x)
                    if ((x - radius) * (x - radius) + (y - radius) * (y - radius) <= radius * radius)
                        data[y * size + x] = 255.0;
            return PFXImage::new_matrix(size, size, data.data(), data.size());
        }

        PFXImage CreateRectangle(int width, int height) {
            auto vec = std::vector<double>(width * height, 255.0);
            return PFXImage::new_matrix(width, height, vec.data(), vec.size());
        }

        PFXImage CreateCross(int size) {
            std::vector<double> data(size * size, 0.0);
            int center = size / 2;
            for (int i = 0; i < size; ++i) { data[center * size + i] = 255.0; data[i * size + center] = 255.0; }
            return PFXImage::new_matrix(size, size, data.data(), data.size());
        }

        PFXImage CreateRing(int innerRadius, int outerRadius) {
            int size = outerRadius * 2 + 1;
            std::vector<double> data(size * size, 0.0);
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x) {
                    int dist2 = (x - outerRadius) * (x - outerRadius) + (y - outerRadius) * (y - outerRadius);
                    if (dist2 <= outerRadius * outerRadius && dist2 >= innerRadius * innerRadius)
                        data[y * size + x] = 255.0;
                }
            return PFXImage::new_matrix(size, size, data.data(), data.size());
        }

    } // namespace Morphology

// ============================================================================
// FOURIER NAMESPACE IMPLEMENTATION
// ============================================================================
    namespace Fourier {

        PFXImage Fft(const PFXImage& image) { return PFXImage(image.fwfft()); }
        PFXImage Invfft(const PFXImage& image) { return PFXImage(image.invfft()); }
        PFXImage Freqmult(const PFXImage& image, const PFXImage& mask) { return PFXImage(image.freqmult(mask)); }
        PFXImage Spectrum(const PFXImage& image) { return PFXImage(image.spectrum()); }
        PFXImage Phase(const PFXImage& image) { return PFXImage(image.phasecor(image)); }
        PFXImage WrapPhase(const PFXImage& image) { return PFXImage(image.wrap()); }

    } // namespace Fourier

// ============================================================================
// UTILITY FUNCTIONS IMPLEMENTATION
// ============================================================================

    std::string GetVersion() { return std::to_string(vips_version(0)) + "." + std::to_string(vips_version(1)) + "." + std::to_string(vips_version(2)); }
    std::vector<std::string> GetOperations() { return {"add", "subtract", "multiply", "divide", "gaussblur", "sharpen", "resize", "rotate"}; }
    std::string GetLastError() { const char* err = vips_error_buffer(); return err ? std::string(err) : ""; }
    void ClearError() { vips_error_clear(); }
    void SetCacheMax(size_t bytes) { vips_cache_set_max_mem(bytes); }
    void SetCacheMaxFiles(int files) { vips_cache_set_max_files(files); }
    void SetCacheMaxMem(size_t bytes) { vips_cache_set_max_mem(bytes); }

    void ReleaseCachedFiles() {
        // Trimming the cache to nothing and letting it grow again is what
        // drops the finished operations, and with them the files they still
        // hold. vips_cache_drop_all() reads like the call for this and is
        // not: it frees the cache table itself rather than emptying it, and
        // the next libvips operation dereferences the freed table and
        // crashes. (Reproduced on libvips 8.15.)
        // From one thread at a time, and never the 0 another caller
        // (UCImageRaster's) has just set: restored to that, the cache would
        // stay empty for good.
        static std::mutex oneAtATime;
        static int max = 0;
        std::lock_guard<std::mutex> lock(oneAtATime);
        if (const int now = vips_cache_get_max(); now > 0) max = now;
        vips_cache_set_max(0);
        vips_cache_set_max(max);
    }
    void SetConcurrency(int threads) { vips_concurrency_set(threads); }
    int GetConcurrency() { return vips_concurrency_get(); }

} // namespace PixelFX