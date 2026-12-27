// libspecific/Cairo/ImageCairo.cpp
// Cross-platform image loader implementation using PIMPL idiom
// Version: 2.16.1 - a Netpbm and a Radiance HDR file, which hold no transparency, are written on white
//                   as a JPEG is, not on black
// Version: 2.16.0 - AVIF and HEIF written lossless keep the colour at full resolution, whatever the quality;
//                   ReleaseCachedFiles may be called from several threads (the export previews)
// Version: 2.15.1 - an export without transparency (preserveTransparency off, or a JPEG) writes what was
//                   see-through white: the alpha band alone was dropped, and the colour hidden under
//                   the transparency - usually black - showed
// Version: 2.15.0 - the turn by the EXIF orientation is UltraCanvasFileLoader's (OrientDecodedImage,
//                   SetReadImagesUpright): GetVImage and the alpha-inverted pixmap ask it, every
//                   pixmap is made with no_rotate when pictures are read as stored, and only an
//                   upright pixmap is kept on disk
// Version: 2.14.0 - GetVImage turns a picture upright by its EXIF orientation, as every pixmap is:
//                   a camera's portrait stored on its side reported its stored size (GetWidth /
//                   GetHeight swapped against what was drawn) and read whole sideways
// Version: 2.13.2 - the image library is started by the first image read where nothing started it (a
//                  test, a tool, a library user): libvips called before its init crashed in its error path
// Version: 2.13.1 - FinishImageMagickWarmUp: the warm-up thread is waited for before the process
//                   exits (an exit handler on POSIX, the application's destructor), not detached -
//                   a dlopen after libgomp's finaliser restarted libgomp and aborted the exit
// Version: 2.13.0 - WarmUpImageMagickInBackground: ImageMagick's start-up off the UI
//                   thread, so the first TGA / PCX / PSD does not wait for it
// Version: 2.12.0 - BMP read by the framework's own libvips loader (VipsBmpPlugin, stb_image):
//                   no ImageMagick start-up on the first BMP
// Version: 2.11.0 - the framework's JPEG XL loader and saver registered where libvips has none (VipsJxlPlugin)
// Version: 2.10.0 - a picture without an alpha channel decodes to an RGB24 pixmap
//                   (no alpha, a copy when composited); GetPixmap keeps a large
//                   fitted pixmap on disk as a QOI blob between runs
// Version: 2.9.1 - GetVImage of a pixel-made picture through the C call, for libvips 8.12 (Ubuntu 22.04)
// Version: 2.9.0 - FromBgra / FromRgba: a picture from pixels, scaled from its own surface
// Version: 2.8.0 - GIF through libvips everywhere: its gifsave, else the
//                  framework's encoder registered as ucgifsave (VipsGifPlugin)
// Version: 2.7.0 - VipsCanDecode asks libheif whether it decodes HEIC (HEVC) and
//                  AVIF (AV1) here
// Version: 2.6.0 - ICO and QOI written by the framework's own libvips savers
//                  (VipsIcoPlugin, VipsQoiLoader), registered with the loaders;
//                  no ImageMagick for either
// Version: 2.6.0 - ...and so is one that arrives as bytes (LoadFromMemory sniffs the SVG)
// Version: 2.8.0 - a build without libvips reads JPEG, BMP and GIF through the
//                  bundled stb_image (StbRasterDecode)
// Version: 2.7.0 - a build without libvips reads PNG through cairo's own reader
// Version: 2.5.0 - An SVG libvips cannot load is read through the vector preview seam
//                 and rendered by the core's vector renderer (the WebAssembly build)
// Version: 2.4.0 - GetFresh reads a file saved over again, RemoveFromCacheIfChanged
//                  drops it; RemoveFromCache releases libvips' cached operations
//                  too; pixmap keys carry the source stamp
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraCanvasImage.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasFileError.h"
#include "UltraCanvasFileLoader.h"                // OrientDecodedImage: pictures read upright
#include "ImageCairo.h"
#include "StbRasterDecode.h"
#include "UltraCanvasCoderModuleRepair.h"
#include "UltraCanvasFileStamp.h"
#include "UltraCanvasThumbnailDiskCache.h"          // GetPixmap: large fitted pixmaps kept on disk
#include "QoiPixmapCodec.h"
#include "UltraCanvasVectorPreview.h"              // LoadVectorPreviewDocument, RenderVectorDocumentPixmap
#include "DataFormats/UltraCanvasVectorStorage.h"  // VectorDocument::Size, GetBoundingBox
// The bundled QOI file-format codec (always compiled) - see
// SavePixmapAsQoiFile at the bottom of this file.
#include "qoi.h"
#ifdef HAS_LIBVIPS
#include "VipsQoiLoader.h"
#include "VipsIcoPlugin.h"
#include "VipsBmpPlugin.h"
#include "VipsGifPlugin.h"
#ifdef HAS_LIBJXL
#include "VipsJxlPlugin.h"                          // jxlload / jxlsave where libvips has none
#endif
#endif
#ifdef HAS_LIBHEIF
#include <libheif/heif.h>                          // VipsCanDecode: which codecs decode here
#endif
#ifdef HAS_LIBRSVG
#include "SvgDocumentCairo.h"
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <mutex>
#include <thread>
#include <memory>
#include <iostream>
#include <unordered_map>
#include <vector>
#ifdef _WIN32
#include <stdlib.h>
#include <windows.h>
#endif
#include <fmt/os.h>
#include "UltraCanvasDebug.h"

#define HAS_PIXMAPS_CACHE 1
// Raw pixels (width x height x scale^2) from which a fitted pixmap is kept
// on disk between runs (GetPixmap): a window-sized picture, not an icon.
static constexpr double kPersistedPixmapMinPixels = 640.0 * 480.0;

namespace UltraCanvas {
    struct UCPixmapCairoCacheEntry {
        std::shared_ptr<UCPixmapCairo> payload;
        std::chrono::steady_clock::time_point lastAccess;
        size_t GetEntrySize() {
            return payload->GetWidth() * payload->GetHeight() * 4 + sizeof(UCPixmapCairoCacheEntry) + sizeof(UCPixmapCairo);
        }
    };

    struct UCImageRasterCacheEntry {
        std::shared_ptr<UCImageRaster> payload;
        std::chrono::steady_clock::time_point lastAccess;
        size_t GetEntrySize() {
            return payload->GetDataSize() + sizeof(UCPixmapCairoCacheEntry) + sizeof(UCImageRaster);
        }
    };

#if HAS_PIXMAPS_CACHE
    UCCache<UCPixmapCairo, UCPixmapCairoCacheEntry> g_PixmapsCache(50 * 1024 * 1024);
#else
    UCCache<UCPixmapCairo, UCPixmapCairoCacheEntry> g_PixmapsCache(0);
#endif
    UCCache<UCImageRaster, UCImageRasterCacheEntry> g_ImagesCache(50 * 1024 * 1024);

    namespace {
        // The name an image that arrived as bytes is known by. Never the
        // address of the bytes: the caller's buffer is usually a temporary
        // that is freed, and the allocator hands the same address to the
        // next buffer of a similar size - two images under one name, and
        // since the pixmap cache keys on the name (MakePixmapCacheKey), one
        // drew the other's cached picture. A counter makes every in-memory
        // image a name of its own, with or without libvips.
        std::string NextMemoryImageName(size_t dataSize) {
            static std::atomic<unsigned long long> s_memImageId{0};
            return ":mem:" + std::to_string(s_memImageId.fetch_add(1)) + ":" +
                   std::to_string(dataSize);
        }

        // What GetFromMemory files a buffer under: its content, not where it
        // happens to live. 64-bit FNV-1a over eight bytes at a time - a
        // decode costs orders of magnitude more than this pass - and a hit is
        // checked against the bytes the cached image kept, so a collision
        // costs a decode, never a wrong picture.
        uint64_t HashImageBytes(const uint8_t* data, size_t size) {
            uint64_t hash = 1469598103934665603ull;
            constexpr uint64_t kPrime = 1099511628211ull;
            size_t i = 0;
            for (; i + 8 <= size; i += 8) {
                uint64_t word;
                std::memcpy(&word, data + i, 8);
                hash = (hash ^ word) * kPrime;
                hash ^= hash >> 29;
            }
            for (; i < size; ++i) hash = (hash ^ data[i]) * kPrime;
            return hash ^ size;
        }
    } // namespace


    UCPixmapCairo::UCPixmapCairo(cairo_surface_t *surf) {
        surface = surf;
        if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
            debugOutput << "UCPixmapCairo: Invalid surface" << std::endl;
            return;
        }
        pixelsPtr = (uint32_t *)cairo_image_surface_get_data(surface);
        width = cairo_image_surface_get_width(surf);
        height = cairo_image_surface_get_height(surf);
    }

    UCPixmapCairo::UCPixmapCairo(int w, int h) {
        Init(w, h);
    }

    UCPixmapCairo::UCPixmapCairo(int w, int h, bool opaque) {
        Init(w, h, opaque);
    }

    bool UCPixmapCairo::IsOpaque() const {
        return surface && cairo_image_surface_get_format(surface) == CAIRO_FORMAT_RGB24;
    }

    UCPixmapCairo::~UCPixmapCairo() {
        if (surface) {
            cairo_surface_destroy(surface);
        }
    }

    bool UCPixmapCairo::Init(int w, int h) {
        return Init(w, h, false);
    }

    bool UCPixmapCairo::Init(int w, int h, bool opaque) {
        if (pixelsPtr && w == width && h == height && IsOpaque() == opaque) {
            Clear();
            return true;
        }

        width = w;
        height = h;
        if (surface) {
            cairo_surface_destroy(surface);
            surface = nullptr;
        }
        surface = cairo_image_surface_create(opaque ? CAIRO_FORMAT_RGB24 : CAIRO_FORMAT_ARGB32, width, height);
        if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
            debugOutput << "UCPixmapCairo: Cant create surface" << std::endl;
            return false;
        }
        pixelsPtr = (uint32_t *)cairo_image_surface_get_data(surface);
        return true;
    }

    void UCPixmapCairo::SetPixel(int x, int y, uint32_t pixel) {
        if (pixelsPtr && x >= 0 && x < width && y >= 0 && y < height) {
            pixelsPtr[y * width + x] = pixel;
        }
    }

    uint32_t UCPixmapCairo::GetPixel(int x, int y) const {
        if (pixelsPtr && x >= 0 && x < width && y >= 0 && y < height) {
            return pixelsPtr[y * width + x];
        }
        return 0;
    }
    void UCPixmapCairo::Clear() {
        if (pixelsPtr) {
            // Transparent, or for an opaque pixmap black with the unused top
            // byte 0xFF (see IsOpaque)
            if (IsOpaque()) std::fill_n(pixelsPtr, static_cast<size_t>(width) * height, 0xFF000000u);
            else memset(pixelsPtr, 0, width * height * 4);
            cairo_surface_mark_dirty(surface);
        }
    }

    void UCPixmapCairo::Flush() {
        cairo_surface_flush(surface);
    }

    void UCPixmapCairo::MarkDirty() {
        if (pixelsPtr) {
            cairo_surface_mark_dirty(surface);
        }
    }

    uint32_t* UCPixmapCairo::GetPixelData() {
        return pixelsPtr;
    }

    void UCPixmapCairo::SetDeviceScale(double scale) {
        if (!surface || scale <= 0.0) return;
        deviceScale = scale;
        cairo_surface_set_device_scale(surface, scale, scale);
        // width/height stay at raw pixel dims; GetWidth/GetHeight now divide
        // by deviceScale to report logical units to drawing code.
    }


    // ===== A PICTURE FROM PIXELS =====
    // The box w x h, by the fit mode, with the libvips thumbnail path's
    // meaning: Fill stretches to the box, Contain fits it, ScaleDown fits it
    // but never past the natural size, Cover covers it and is cropped to it,
    // NoScale is the natural size. Rendered at device pixels (`scale`). Shared
    // by the pixel-made pictures and the build without libvips.
    namespace {
        std::shared_ptr<UCPixmapCairo> ScaleSurfaceToBox(cairo_surface_t* source, int sw, int sh, int w, int h,
                                                         ImageFitMode fitMode, float scale) {
            if (!source || sw <= 0 || sh <= 0 || w <= 0 || h <= 0) return nullptr;
            if (scale <= 0.0f) scale = 1.0f;
            const double sx = static_cast<double>(w) / sw;
            const double sy = static_cast<double>(h) / sh;
            double fx = 1.0, fy = 1.0;
            switch (fitMode) {
                case ImageFitMode::Fill:      fx = sx; fy = sy; break;
                case ImageFitMode::Contain:   fx = fy = std::min(sx, sy); break;
                case ImageFitMode::ScaleDown: fx = fy = std::min(1.0, std::min(sx, sy)); break;
                case ImageFitMode::Cover:     fx = fy = std::max(sx, sy); break;
                case ImageFitMode::NoScale:   break;
            }
            const int tw = std::max(1, static_cast<int>(std::lround(sw * fx * scale)));
            const int th = std::max(1, static_cast<int>(std::lround(sh * fy * scale)));
            // An opaque source (RGB24) scales to an opaque pixmap
            const bool opaque = cairo_image_surface_get_format(source) == CAIRO_FORMAT_RGB24;
            auto pm = std::make_shared<UCPixmapCairo>(tw, th, opaque);
            if (!pm->IsValid()) return nullptr;
            {
                cairo_t* cr = cairo_create(pm->GetSurface());
                cairo_scale(cr, static_cast<double>(tw) / sw, static_cast<double>(th) / sh);
                cairo_set_source_surface(cr, source, 0, 0);
                cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
                // The edge rows repeat outward: without it the filter blends
                // the outermost pixels with the transparent nothing beyond
                // them, and a scaled picture gets a soft, half-see-through rim
                cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
                cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
                cairo_paint(cr);
                cairo_destroy(cr);
            }
            pm->MarkDirty();
            pm->Flush();
            if (fitMode == ImageFitMode::Cover && (tw > w * scale || th > h * scale)) {
                // Centre crop to the box, in device pixels.
                const int bw = std::max(1, static_cast<int>(std::lround(w * scale)));
                const int bh = std::max(1, static_cast<int>(std::lround(h * scale)));
                auto cropped = std::make_shared<UCPixmapCairo>(bw, bh, opaque);
                if (!cropped->IsValid()) return nullptr;
                cairo_t* cr = cairo_create(cropped->GetSurface());
                cairo_set_source_surface(cr, pm->GetSurface(), -(tw - bw) / 2.0, -(th - bh) / 2.0);
                cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
                cairo_paint(cr);
                cairo_destroy(cr);
                cropped->MarkDirty();
                cropped->Flush();
                pm = cropped;
            }
            if (scale != 1.0f) pm->SetDeviceScale(scale);
            return pm;
        }

        // One premultiplied ARGB32 pixel (the native uint32 cairo reads) from
        // straight channels
        inline uint32_t PremultipliedPixel(unsigned r, unsigned g, unsigned b, unsigned a) {
            if (a == 255) return 0xFF000000u | (r << 16) | (g << 8) | b;
            if (a == 0) return 0;
            r = (r * a + 127) / 255;
            g = (g * a + 127) / 255;
            b = (b * a + 127) / 255;
            return (a << 24) | (r << 16) | (g << 8) | b;
        }

        std::shared_ptr<UCImageRaster> MakeFromPixels(const uint8_t* pixels, int width, int height, int stride,
                                                      bool bgra, bool opaque, int& transparency,
                                                      std::shared_ptr<UCPixmapCairo>& surface) {
            static std::atomic<unsigned long long> s_pixel_image_id{0};
            if (!pixels || width <= 0 || height <= 0 || stride < width * 4) return nullptr;
            auto pm = std::make_shared<UCPixmapCairo>(width, height);
            if (!pm->IsValid()) return nullptr;
            cairo_surface_t* target = pm->GetSurface();
            cairo_surface_flush(target);
            unsigned char* data = cairo_image_surface_get_data(target);
            const int targetStride = cairo_image_surface_get_stride(target);
            bool seeThrough = false;
            for (int y = 0; y < height; ++y) {
                const uint8_t* src = pixels + static_cast<size_t>(y) * static_cast<size_t>(stride);
                uint32_t* dst = reinterpret_cast<uint32_t*>(data + static_cast<size_t>(y) * targetStride);
                for (int x = 0; x < width; ++x, src += 4) {
                    const unsigned r = bgra ? src[2] : src[0];
                    const unsigned g = src[1];
                    const unsigned b = bgra ? src[0] : src[2];
                    const unsigned a = opaque ? 255u : src[3];
                    if (a != 255) seeThrough = true;
                    dst[x] = PremultipliedPixel(r, g, b, a);
                }
            }
            pm->MarkDirty();
            pm->Flush();
            char filename[64];
            snprintf(filename, sizeof(filename), ":pix:%llu:%dx%d", s_pixel_image_id.fetch_add(1), width, height);
            auto result = std::make_shared<UCImageRaster>(filename);
            transparency = seeThrough ? 1 : 0;
            surface = pm;
            return result;
        }
    } // namespace

    std::shared_ptr<UCImageRaster> UCImageRaster::FromBgra(const uint8_t* pixels, int width, int height, int stride,
                                                           bool opaque) {
        int transparency = 0;
        std::shared_ptr<UCPixmapCairo> surface;
        auto result = MakeFromPixels(pixels, width, height, stride, true, opaque, transparency, surface);
        if (!result) return nullptr;
        result->width = width;
        result->height = height;
        result->transparency = transparency;
        result->pixelSource = surface;
        return result;
    }

    std::shared_ptr<UCImageRaster> UCImageRaster::FromRgba(const uint8_t* pixels, int width, int height) {
        int transparency = 0;
        std::shared_ptr<UCPixmapCairo> surface;
        auto result = MakeFromPixels(pixels, width, height, width * 4, false, false, transparency, surface);
        if (!result) return nullptr;
        result->width = width;
        result->height = height;
        result->transparency = transparency;
        result->pixelSource = surface;
        return result;
    }

    std::shared_ptr<UCPixmapCairo> UCImageRaster::CreatePixmapFromPixelSource(int w, int h, ImageFitMode fitMode,
                                                                             float scale) {
        if (!pixelSource) return nullptr;
        if (w <= 0 || h <= 0) {
            w = width;
            h = height;
        }
        return ScaleSurfaceToBox(pixelSource->GetSurface(), width, height, w, h, fitMode, scale);
    }

#ifdef HAS_LIBVIPS
    bool UCImageRaster::InitializeImageSubsysterm(const char *programName) {
#ifdef _WIN32
        std::string exeDir = GetExecutableDir();
        auto setEnv = [&](const char *name, const std::string &val) {
            SetEnvironmentVariableA(name, val.c_str());
            _putenv_s(name, val.c_str());
            debugOutput << "  ENV " << name << "=" << val << std::endl;
        };
        setEnv("MAGICK_HOME", exeDir);
        setEnv("MAGICK_CONFIGURE_PATH",
               exeDir + "\\etc\\ImageMagick-7;" + exeDir + "\\lib\\ImageMagick-7.1.2\\config-Q16HDRI");
        setEnv("MAGICK_CODER_MODULE_PATH",
               exeDir + "\\lib\\ImageMagick-7.1.2\\modules-Q16HDRI\\coders");
        // Before anything can load a coder: a coder carrying a Windows
        // system DLL's name (mpr.dll in packages up to 0.9.92, or left
        // behind by a newer package extracted over an older one) would
        // answer every later import of that name in this process. See
        // UltraCanvasCoderModuleRepair.h.
        const auto repair = CoderModuleRepair::RepairPackagedCoderModules(exeDir);
        for (const std::string& f : repair.removed)
            debugOutput << "  Coder module removed (a Windows system DLL has its name): " << f << std::endl;
        for (const std::string& f : repair.renamed)
            debugOutput << "  Coder module renamed (a Windows system DLL has its name): " << f << std::endl;
        for (const std::string& f : repair.failed)
            debugOutput << "  Coder module could not be repaired: " << f << std::endl;
#endif
        if (VIPS_INIT(programName ? programName : "UCImageSubsys") != 0) return false;
        vips_foreign_load_qoi_init_types();
        vips_foreign_ico_init_types();
        // BMP without ImageMagick: magickload was its only reader, and the
        // first BMP paid for ImageMagick's start-up (seconds on Windows).
        vips_foreign_bmp_init_types();
        vips_foreign_gif_init_types();
#ifdef HAS_LIBJXL
        vips_foreign_jxl_init_types();
#endif
        return true;
    }

    namespace {
        // The warm-up thread, joined before libvips shuts down: ImageMagick
        // torn down under a load still running would take the process with it.
        // And joined before the process exits (FinishImageMagickWarmUp): the
        // application's destructor and, on POSIX, an exit handler do it for a
        // program that never calls ShutdownImageSubsysterm. Left running into
        // exit, its dlopen of ImageMagick's coders came after libgomp's
        // finaliser had run - glibc then marks a library uninitialised - and
        // started libgomp again, which aborts in goacc_register. Only what
        // none of those reached is left to the static destructors, where a
        // joinable std::thread would call std::terminate and a join could
        // deadlock under the Windows loader lock (this is a DLL there):
        // detached, it ends with the process.
        struct WarmUpThread {
            std::thread thread;
            ~WarmUpThread() {
                if (thread.joinable()) thread.detach();
            }
        };
        std::mutex g_magickWarmUpMutex;
        WarmUpThread g_magickWarmUp;
        bool g_magickWarmUpStarted = false;

        // A 2 x 2, 24-bit BMP: a picture ImageMagick knows by its signature.
        const uint8_t kWarmUpBmp[] = {
            'B', 'M', 70, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0,
            40, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 1, 0, 24, 0, 0, 0, 0, 0,
            16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 255, 0, 255, 0, 0, 0,
            255, 0, 0, 255, 255, 255, 0, 0,
        };
    }

    void UCImageRaster::WarmUpImageMagickInBackground() {
        if (!VipsHasMagickLoadFallback()) return;
        const char* off = std::getenv("UC_NO_MAGICK_WARMUP");
        if (off && *off && std::string(off) != "0") return;
        std::lock_guard<std::mutex> lock(g_magickWarmUpMutex);
        if (g_magickWarmUpStarted) return;   // once
        g_magickWarmUpStarted = true;
#if !defined(_WIN32)
        // Before exit runs the libraries' finalisers: exit handlers run
        // first, in the reverse order of their registration, and ld.so's
        // _dl_fini was registered before this one. (On Windows an exit
        // handler of a DLL runs under the loader lock, where a join could
        // deadlock: the application's destructor waits there instead.)
        std::atexit([]() { UCImageRaster::FinishImageMagickWarmUp(); });
#endif
        g_magickWarmUp.thread = std::thread([]() {
            const auto start = std::chrono::steady_clock::now();
            try {
                // magickload by name: the framework's own BMP loader would
                // otherwise take the picture and ImageMagick stay asleep.
                VipsBlob* blob = vips_blob_new(nullptr, kWarmUpBmp, sizeof(kWarmUpBmp));
                vips::VImage image = vips::VImage::magickload_buffer(blob);
                vips_area_unref(VIPS_AREA(blob));
                (void)image.avg();   // decoded, not only its header read
            } catch (const vips::VError& e) {
                debugOutput << "ImageMagick warm-up failed: " << e.what() << std::endl;
                vips_error_clear();
                return;
            }
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - start).count();
            debugOutput << "ImageMagick warmed up in the background in " << ms << " ms" << std::endl;
        });
    }

    void UCImageRaster::FinishImageMagickWarmUp() {
        std::lock_guard<std::mutex> lock(g_magickWarmUpMutex);
        if (g_magickWarmUp.thread.joinable()) g_magickWarmUp.thread.join();
    }

    void UCImageRaster::ShutdownImageSubsysterm() {
        FinishImageMagickWarmUp();
        vips_shutdown();
    }
#else
    bool UCImageRaster::InitializeImageSubsysterm(const char *) { return true; }
    void UCImageRaster::WarmUpImageMagickInBackground() {}
    void UCImageRaster::FinishImageMagickWarmUp() {}
    void UCImageRaster::ShutdownImageSubsysterm() {}
#endif

    UCImageRaster::~UCImageRaster() {
        if (ownData && imgDataPtr) {
            free(imgDataPtr);
            imgDataPtr = nullptr;
            imgDataSize = 0;
        }
    }
    
    std::shared_ptr<UCImageRaster> UCImageRaster::Get(const std::string &imagePath) {
        std::shared_ptr<UCImageRaster> im = g_ImagesCache.GetFromCache(imagePath);
        if (!im) {
#if HAS_PIXMAPS_CACHE
            im = UCImageRaster::Load(imagePath, true);
#else
            im = UCImageVips::Load(imagePath, false);
#endif
            if (im->IsValid()) {
                g_ImagesCache.AddToCache(imagePath, im);
            }
        }
        return im;
    }

    bool UCImageRaster::SourceChangedOnDisk() const {
        return StampFile(fileName) != source;
    }

    std::shared_ptr<UCImageRaster> UCImageRaster::GetFresh(const std::string &imagePath) {
        if (std::shared_ptr<UCImageRaster> cached = g_ImagesCache.GetFromCache(imagePath)) {
            // A cached decode failure is an answer about the moment it was
            // made, not about the file: a picture caught half-written, or
            // held open by the program saving it, fails once and decodes a
            // moment later. Get() would keep answering with the failure.
            if (!cached->IsValid() || cached->SourceChangedOnDisk())
                RemoveFromCache(imagePath);
            else
                return cached;
        }
        return Get(imagePath);
    }

    bool UCImageRaster::RemoveFromCacheIfChanged(const std::string &imagePath) {
        std::shared_ptr<UCImageRaster> cached = g_ImagesCache.GetFromCache(imagePath);
        if (!cached || !cached->SourceChangedOnDisk()) return false;
        RemoveFromCache(imagePath);
        return true;
    }

    void UCImageRaster::RemoveFromCache(const std::string &path) {
        // Loaded raster (keyed by the exact path).
        g_ImagesCache.RemoveFromCache(path);
#if HAS_PIXMAPS_CACHE
        // Derived pixmaps are keyed "<path>?w:..h:..c:..r:.." (see
        // MakePixmapCacheKey); the '?' guards against a path that is a prefix
        // of another file's path matching by accident.
        g_PixmapsCache.RemoveFromCacheByPrefix(path + "?");
#endif
#ifdef HAS_LIBRSVG
        // Parse-once SVG document cache, keyed by the exact path.
        if (UCSvgDocument::IsSvgPath(path)) {
            UCSvgDocument::RemoveFromCache(path);
        }
#endif
#ifdef HAS_LIBVIPS
        // libvips caches finished operations too, file loads among them, keyed
        // by their arguments - the file NAME, not its content. Without this the
        // next Load() of a file saved over was handed the old file's header
        // (its width and height) from that cache. Releasing one file's
        // operations needs the "revalidate" load option of libvips 8.15, which
        // the Ubuntu 22.04 builds do not have, so the cache is trimmed to
        // nothing and allowed to grow again - PixelFX's ReleaseCachedFiles does
        // the same, and says why vips_cache_drop_all() is not the call for it.
        // Nothing is lost but a few cached headers, and this runs only when a
        // file is known to have changed.
        ReleaseCachedFiles();
#endif
    }

    void UCImageRaster::ReleaseCachedFiles() {
#ifdef HAS_LIBVIPS
        // Trimmed to nothing and allowed to grow again: the finished
        // operations go, and with them the files they hold. Not
        // vips_cache_drop_all(), which frees the cache table itself (see
        // PixelFX::ReleaseCachedFiles).
        // From one thread at a time, and never the 0 another caller
        // (PixelFX's) has just set: restored to that, the cache would stay
        // empty for good.
        static std::mutex oneAtATime;
        static int maxOperations = 0;
        std::lock_guard<std::mutex> lock(oneAtATime);
        if (const int now = vips_cache_get_max(); now > 0) maxOperations = now;
        vips_cache_set_max(0);
        vips_cache_set_max(maxOperations);
#endif
    }

    std::shared_ptr<UCImageRaster> UCImageRaster::GetFromMemory(const uint8_t* data, size_t dataSize) {
        if (!data || dataSize == 0) return LoadFromMemory(data, dataSize);
        // Keyed by the bytes, not by their address: a buffer freed and
        // another allocated at the same place with the same size found the
        // first one's image here (see NextMemoryImageName).
        char key[64];
        snprintf(key, sizeof(key), ":memhash:%016llx:%zu",
                 static_cast<unsigned long long>(HashImageBytes(data, dataSize)),
                 dataSize);
        std::shared_ptr<UCImageRaster> im = g_ImagesCache.GetFromCache(key);
        // Two buffers can share a hash; the cached image kept its own copy of
        // its bytes (an SVG decoded as a document is the exception), so a hit
        // is only a hit when they are these bytes.
        if (im && im->imgDataPtr &&
            (im->imgDataSize != dataSize ||
             std::memcmp(im->imgDataPtr, data, dataSize) != 0)) {
            im = nullptr;
        }
        if (!im) {
            im = UCImageRaster::LoadFromMemory(data, dataSize);
            if (im->IsValid()) {
                g_ImagesCache.AddToCache(key, im);
            }
        }
        return im;
    }

    bool UCImageRaster::LoadFileToMemory(const std::string &imagePath) {
        if (imgDataPtr && ownData) {
            free(imgDataPtr);
            imgDataPtr = nullptr;
            ownData = false;
        }
        try {
            // UTF-8 path: opened as UTF-16 on Windows, where a plain string
            // goes through the ANSI code page and misses non-ASCII names.
            std::ifstream file(PathFromUtf8(imagePath), std::ios::binary | std::ios::ate);
            if (!file) throw std::runtime_error("the file could not be opened");
            // tellg() answers -1 when the size cannot be had (a stream that
            // failed after opening, a device that has no size), and that -1
            // went straight to malloc - which on most platforms means a
            // request for SIZE_MAX bytes. An empty file is no image either,
            // and malloc(0) may hand back a pointer that reads as success.
            const std::streamoff end = file.tellg();
            if (end < 0) throw std::runtime_error("the file size could not be read");
            if (end == 0) throw std::runtime_error("the file is empty");
            const std::streamsize fileSize = static_cast<std::streamsize>(end);
            file.seekg(0);
            imgDataPtr = (uint8_t *)malloc(static_cast<size_t>(fileSize));
            if (!imgDataPtr) throw std::runtime_error("Not enough memory");
            ownData = true;
            file.read((char*)imgDataPtr, fileSize);
            // A file that shrank, or a read the disk broke off, leaves the
            // tail of the buffer uninitialised: never hand that to a decoder.
            if (file.gcount() != fileSize)
                throw std::runtime_error("the file could not be read to the end");
            imgDataSize = static_cast<size_t>(fileSize);
            file.close();
        } catch (std::exception& err) {
            if (imgDataPtr) {
                free(imgDataPtr);
                imgDataPtr = nullptr;
            }
            ownData = false;
            imgDataSize = 0;
            debugOutput << "UCImage::Load: Failed Failed to load image to memory " << imagePath << " Err:" << err.what() << std::endl;
            std::string access = DescribeFileReadError(imagePath);
            errorMessage = !access.empty()
                ? access
                : (std::string("Could not read the image file: ") + imagePath + " (" + err.what() + ")");
        }
        return imgDataPtr != nullptr;
    }

    namespace {
        bool IsSvgFileName(const std::string& path) {
            const std::string ext = GetFileExtension(path);   // lowercase, no dot
            return ext == "svg" || ext == "svgz";
        }

#ifdef HAS_LIBVIPS
        // Whether this libvips carries svgload (librsvg). The WebAssembly
        // sysroot's does not; a desktop build normally does. Asked once, after
        // libvips is up - Load() runs no earlier.
        bool PipelineHasSvgLoader() {
            static const bool has = VipsCanLoad(".svg");
            return has;
        }
#endif
    }

    namespace {
        // Bytes that are an SVG document: optional BOM and whitespace, then an
        // XML declaration, a DOCTYPE, a comment or the <svg> element itself,
        // with "<svg" somewhere in the first kilobyte. Gzip-compressed SVG
        // (.svgz) is not sniffed: from memory nothing inflates it.
        bool LooksLikeSvg(const uint8_t* data, size_t size) {
            if (!data || size < 5) return false;
            size_t i = 0;
            if (size >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) i = 3;
            while (i < size && (data[i] == ' ' || data[i] == '\t' || data[i] == '\r' || data[i] == '\n')) ++i;
            if (i >= size || data[i] != '<') return false;
            const std::string head(reinterpret_cast<const char*>(data + i), std::min<size_t>(size - i, 1024));
            return head.find("<svg") != std::string::npos;
        }

#ifndef HAS_LIBVIPS
        // Without libvips the raster formats read are PNG, through cairo's
        // own reader (cairo-png is in every sysroot this build links): the
        // icons, logos and status marks a program's chrome is made of; and
        // JPEG, BMP and GIF through the bundled stb_image (StbRasterDecode),
        // for the photographs a static host serves.
        const char* const kNoDecoderMessage =
            "No decoder for this picture in a build without libvips (PNG, JPEG, BMP, GIF and SVG only)";

        bool LooksLikePng(const uint8_t* data, size_t size) {
            static const uint8_t signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
            return data && size >= 33 && std::memcmp(data, signature, 8) == 0;
        }

        // The IHDR chunk follows the signature: width and height big-endian
        // at bytes 16 and 20, the colour type at 25 (4 and 6 carry alpha).
        void ReadPngHeader(const uint8_t* data, int& w, int& h, bool& alpha) {
            auto be32 = [data](size_t at) {
                return (static_cast<uint32_t>(data[at]) << 24) | (static_cast<uint32_t>(data[at + 1]) << 16) |
                       (static_cast<uint32_t>(data[at + 2]) << 8) | static_cast<uint32_t>(data[at + 3]);
            };
            const uint32_t pw = be32(16), ph = be32(20);
            w = pw > 0 && pw < 0x40000000u ? static_cast<int>(pw) : 0;
            h = ph > 0 && ph < 0x40000000u ? static_cast<int>(ph) : 0;
            alpha = data[25] == 4 || data[25] == 6;
        }

        struct PngReadCursor { const uint8_t* data; size_t size; size_t pos; };

        cairo_status_t ReadPngBytes(void* closure, unsigned char* out, unsigned int length) {
            auto* cursor = static_cast<PngReadCursor*>(closure);
            if (cursor->pos + length > cursor->size) return CAIRO_STATUS_READ_ERROR;
            std::memcpy(out, cursor->data + cursor->pos, length);
            cursor->pos += length;
            return CAIRO_STATUS_SUCCESS;
        }

        // The PNG decoded to an ARGB32 surface, or nullptr. A 16-bit PNG comes
        // back as a float surface on newer cairo and a grey one as A8 or
        // RGB24: whatever it is, it is painted onto ARGB32.
        cairo_surface_t* DecodePngSurface(const uint8_t* data, size_t size) {
#ifdef CAIRO_HAS_PNG_FUNCTIONS
            PngReadCursor cursor{ data, size, 0 };
            cairo_surface_t* loaded = cairo_image_surface_create_from_png_stream(ReadPngBytes, &cursor);
            if (cairo_surface_status(loaded) != CAIRO_STATUS_SUCCESS) {
                cairo_surface_destroy(loaded);
                return nullptr;
            }
            if (cairo_image_surface_get_format(loaded) == CAIRO_FORMAT_ARGB32) return loaded;
            const int w = cairo_image_surface_get_width(loaded);
            const int h = cairo_image_surface_get_height(loaded);
            cairo_surface_t* argb = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
            if (cairo_surface_status(argb) != CAIRO_STATUS_SUCCESS) {
                cairo_surface_destroy(argb);
                cairo_surface_destroy(loaded);
                return nullptr;
            }
            cairo_t* cr = cairo_create(argb);
            cairo_set_source_surface(cr, loaded, 0, 0);
            cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
            cairo_paint(cr);
            cairo_destroy(cr);
            cairo_surface_destroy(loaded);
            return argb;
#else
            (void)data; (void)size;
            return nullptr;
#endif
        }
#endif  // !HAS_LIBVIPS
    }

    bool UCImageRaster::AdoptVectorDocument(std::shared_ptr<VectorStorage::VectorDocument> document) {
        if (!document) return false;
        // The natural size: what the drawing asks to be drawn at, else what
        // it paints - the same answer RenderVectorDocumentPixmap fits to.
        double dw = document->Size.width;
        double dh = document->Size.height;
        if (dw <= 0.0 || dh <= 0.0) {
            const Rect2Dd bounds = document->GetBoundingBox();
            dw = bounds.width;
            dh = bounds.height;
        }
        if (dw <= 0.0 || dh <= 0.0) return false;
        vectorDocument = std::move(document);
        width = std::max(1, static_cast<int>(std::lround(dw)));
        height = std::max(1, static_cast<int>(std::lround(dh)));
        transparency = 1;        // a drawing shows what is behind it
        errorMessage.clear();
        return true;
    }

    bool UCImageRaster::LoadVectorDocument(const std::string& imagePath) {
        return AdoptVectorDocument(LoadVectorPreviewDocument(imagePath));
    }

    bool UCImageRaster::LoadVectorDocumentFromMemory(const uint8_t* data, size_t size) {
        if (!LooksLikeSvg(data, size)) return false;
        if (!AdoptVectorDocument(LoadVectorPreviewDocumentFromMemory("svg", data, size))) return false;
        // The document is the image now; the bytes a decoder would have
        // read are not needed.
        if (imgDataPtr && ownData) free(imgDataPtr);
        imgDataPtr = nullptr;
        ownData = false;
        imgDataSize = 0;
        return true;
    }

    std::shared_ptr<UCPixmapCairo> UCImageRaster::CreatePixmapFromVectorDocument(int w, int h,
                                                                                ImageFitMode fitMode,
                                                                                float scale) {
        if (!vectorDocument || width <= 0 || height <= 0 || w <= 0 || h <= 0) return nullptr;
        if (scale <= 0.0f) scale = 1.0f;
        // The box the drawing is rendered into, by the fit mode, with the
        // same meaning as the libvips thumbnail path: Contain and ScaleDown
        // fit the box (ScaleDown never past the natural size), Cover covers
        // it and is cropped to it, NoScale is the natural size. Fill keeps
        // the aspect ratio too, letterboxed inside the box, where libvips
        // would stretch - a drawing is never asked for stretched. The box
        // follows the drawing's aspect, so the renderer's own fit-and-centre
        // leaves no margin.
        const double sx = static_cast<double>(w) / width;
        const double sy = static_cast<double>(h) / height;
        double s = 1.0;
        switch (fitMode) {
            case ImageFitMode::Fill:
            case ImageFitMode::Contain:   s = std::min(sx, sy); break;
            case ImageFitMode::ScaleDown: s = std::min(1.0, std::min(sx, sy)); break;
            case ImageFitMode::Cover:     s = std::max(sx, sy); break;
            case ImageFitMode::NoScale:   s = 1.0; break;
        }
        const int tw = std::max(1, static_cast<int>(std::lround(width * s)));
        const int th = std::max(1, static_cast<int>(std::lround(height * s)));
        std::shared_ptr<UCPixmapCairo> pm = RenderVectorDocumentPixmap(*vectorDocument, tw, th, scale);
        if (!pm || !pm->IsValid()) {
            errorMessage = "The drawing could not be rendered: " + fileName;
            return nullptr;
        }
        if (fitMode == ImageFitMode::Cover && (tw > w || th > h)) {
            // Centre crop to the box, in device pixels.
            const int bw = std::max(1, static_cast<int>(std::lround(w * scale)));
            const int bh = std::max(1, static_cast<int>(std::lround(h * scale)));
            auto cropped = std::make_shared<UCPixmapCairo>(bw, bh);
            if (!cropped->IsValid()) return nullptr;
            cairo_t* cr = cairo_create(cropped->GetSurface());
            cairo_set_source_surface(cr, pm->GetSurface(),
                                     -(pm->GetRawWidth() - bw) / 2.0, -(pm->GetRawHeight() - bh) / 2.0);
            cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
            cairo_paint(cr);
            cairo_destroy(cr);
            cropped->MarkDirty();
            cropped->Flush();
            pm = cropped;
        }
        if (scale != 1.0f) {
            pm->SetDeviceScale(scale);
        }
        return pm;
    }

#ifdef HAS_LIBVIPS
    std::shared_ptr<UCImageRaster> UCImageRaster::Load(const std::string &imagePath, bool loadOnlyHeader) {
        auto result = std::make_shared<UCImageRaster>(imagePath);
        // Before the file is read, so a write racing the read leaves the
        // stamp behind the content and GetFresh() reads the file again.
        result->source = StampFile(imagePath);
#ifdef HAS_LIBRSVG
        // SVG parse-once path: take the dimensions from the retained parsed
        // document instead of a vips header read (which parses the XML too).
        // CreatePixmap rasterizes from the same parsed document, so the file
        // is read and parsed exactly once while it stays cached.
        if (UCSvgDocument::IsSvgPath(imagePath)) {
            auto svgDoc = UCSvgDocument::Get(imagePath);
            if (svgDoc && svgDoc->IsValid()) {
                result->width  = static_cast<int>(std::lround(svgDoc->GetIntrinsicWidth()));
                result->height = static_cast<int>(std::lround(svgDoc->GetIntrinsicHeight()));
                return result;
            }
            // Parse failed — fall through to vips for its detailed error reporting.
        }
#endif
        // An SVG this libvips has no loader for (the WebAssembly sysroot)
        // goes to the vector preview seam; with no Vector plugin registered
        // the pipeline reports the failure below as it always did.
        const bool svg = IsSvgFileName(imagePath);
        if (svg && !PipelineHasSvgLoader() && result->LoadVectorDocument(imagePath)) {
            return result;
        }
        try {
            vips::VImage vipsImage = result->GetVImage();
            result->width = vipsImage.width();
            result->height = vipsImage.height();
            result->ReadAnimationMetadata(vipsImage);
            if (!loadOnlyHeader) {
                result->LoadFileToMemory(imagePath);
            }
        } catch (vips::VError& err) {
            // The loader is there but refused the file: the plugin's reader
            // is another reader, and may not.
            if (svg && result->LoadVectorDocument(imagePath)) {
                return result;
            }
            debugOutput << "UCImage::Load: Failed Failed to load image for " << imagePath << " Err:" << err.what() << std::endl;
            // Prefer a clear file-access reason (missing / locked / no permission);
            // otherwise the file opened but the format is unsupported or damaged.
            std::string access = DescribeFileReadError(imagePath);
            result->errorMessage = !access.empty()
                ? access
                : (std::string("The image format is not supported or the file is damaged: ")
                   + imagePath + " (" + err.what() + ")");
        }

        return result;
    }

    bool UCImageRaster::HasTransparency() {
        if (pixelSource) return transparency == 1;   // known since the pixels came in
        if (transparency >= 0) return transparency == 1;
        transparency = 0;
#ifdef HAS_LIBRSVG
        // A vector document has no background of its own: whatever the page
        // does not paint shows what is behind it.
        if (UCSvgDocument::IsSvgPath(fileName)) {
            transparency = 1;
            return true;
        }
#endif
        try {
            vips::VImage image = GetVImage();
            if (!image.has_alpha()) return false;
            // An alpha channel is not transparency: exported PNGs routinely
            // carry a fully opaque one. The channel's minimum settles it - but
            // that decodes the whole image, so the scan is budgeted: up to
            // 16 megapixels (a 4K frame is 8) is worth one decode on the way
            // to the screen, and anything bigger is taken at its word. Images
            // with no alpha channel never get here, so photographs (JPEG,
            // HEIC) cost nothing either way.
            constexpr double kMaxScanPixels = 16.0 * 1024.0 * 1024.0;
            const double pixels = static_cast<double>(image.width()) * image.height();
            const VipsBandFormat format = static_cast<VipsBandFormat>(image.format());
            double opaque = 0.0;
            if (format == VIPS_FORMAT_UCHAR)       opaque = 255.0;
            else if (format == VIPS_FORMAT_USHORT) opaque = 65535.0;
            if (opaque <= 0.0 || pixels > kMaxScanPixels) {
                transparency = 1;    // alpha present, not worth (or able) to scan
                return true;
            }
            vips::VImage alpha = image.extract_band(image.bands() - 1);
            transparency = (alpha.min() < opaque) ? 1 : 0;
            return transparency == 1;
        } catch (vips::VError&) {
            return false;            // unreadable - "no", never an error
        }
    }

    std::string UCImageRaster::GetMetadataString(const std::string& key,
                                                 bool stripAnnotation) {
        try {
            vips::VImage image = GetVImage();
            if (!image.get_typeof(key.c_str())) return {};
            std::string value = image.get_string(key.c_str());
            if (stripAnnotation) {
                // libvips appends " (<value>, <type>, <n> components, <n> bytes)".
                const size_t annotation = value.find(" (");
                if (annotation != std::string::npos) value.erase(annotation);
            }
            // EXIF ASCII fields are NUL-padded to their declared length.
            while (!value.empty() && (value.back() == '\0' || value.back() == ' ')) {
                value.pop_back();
            }
            return value;
        } catch (vips::VError&) {
            return {};          // absent or unreadable — "unknown", not an error
        }
    }

    // libvips before its init has no error buffer lock, no loader classes
    // and no type system: the first file it then refuses (one that is not
    // there, one that is no picture) crashes inside vips_error instead of
    // failing. An application starts the library first thing; a test, a
    // tool or a library user's process may reach an image without having
    // done so, and the first read starts it then (a no-op once started).
    static bool EnsureImageSubsystemStarted() {
        static const bool started = UCImageRaster::InitializeImageSubsysterm(nullptr);
        return started;
    }

    vips::VImage UCImageRaster::GetVImage() {
        if (!EnsureImageSubsystemStarted()) throw vips::VError("the image library could not be started");
        if (pixelSource) {
            // The surface's premultiplied ARGB32 back to straight R, G, B, A
            // rows, which libvips takes as an sRGB image with alpha
            cairo_surface_t* surface = pixelSource->GetSurface();
            cairo_surface_flush(surface);
            const unsigned char* data = cairo_image_surface_get_data(surface);
            const int stride = cairo_image_surface_get_stride(surface);
            std::vector<uint8_t> rgba(static_cast<size_t>(width) * height * 4);
            for (int y = 0; y < height; ++y) {
                const uint32_t* src = reinterpret_cast<const uint32_t*>(data + static_cast<size_t>(y) * stride);
                uint8_t* dst = rgba.data() + static_cast<size_t>(y) * width * 4;
                for (int x = 0; x < width; ++x, dst += 4) {
                    const uint32_t p = src[x];
                    const unsigned a = p >> 24;
                    unsigned r = (p >> 16) & 0xFF, g = (p >> 8) & 0xFF, b = p & 0xFF;
                    if (a != 0 && a != 255) {
                        r = std::min(255u, (r * 255 + a / 2) / a);
                        g = std::min(255u, (g * 255 + a / 2) / a);
                        b = std::min(255u, (b * 255 + a / 2) / a);
                    }
                    dst[0] = static_cast<uint8_t>(r);
                    dst[1] = static_cast<uint8_t>(g);
                    dst[2] = static_cast<uint8_t>(b);
                    dst[3] = static_cast<uint8_t>(a);
                }
            }
            // The C call: VImage::new_from_memory_copy is newer than the
            // libvips 8.12 of Ubuntu 22.04, which CI builds on. The copy
            // lets the vector go at the end of this function.
            VipsImage* raw = vips_image_new_from_memory_copy(rgba.data(), rgba.size(), width, height, 4,
                                                              VIPS_FORMAT_UCHAR);
            if (!raw) throw vips::VError();
            vips::VImage image(raw);   // takes the reference
            return image.copy(vips::VImage::option()->set("interpretation", VIPS_INTERPRETATION_sRGB));
        }
        // Turned upright by its EXIF orientation as the file loader reads
        // pictures (UltraCanvasFileLoader::OrientDecodedImage), as every
        // pixmap is: a camera's portrait stored on its side was reported at
        // its stored size while it was drawn upright, so a rectangle of the
        // picture mapped onto its pixmap fell outside it and its pixels read
        // whole (Save, the viewer's adjustments) were sideways.
        if (imgDataPtr) { // Create VImage from memory buffer
            return UltraCanvasFileLoader::OrientDecodedImage(
                    vips::VImage::new_from_buffer(imgDataPtr, imgDataSize, ""));
        } else { // Create VImage from file
            return UltraCanvasFileLoader::OrientDecodedImage(vips::VImage::new_from_file(fileName.c_str()));
        }
    }

// With these two functions:
    std::shared_ptr<UCImageRaster> UCImageRaster::LoadFromMemory(const uint8_t* data, size_t dataSize) {
        // A name of its own, never the buffer's address (NextMemoryImageName).
        auto result = std::make_shared<UCImageRaster>(NextMemoryImageName(dataSize));

        if (!data || dataSize == 0) {
            result->errorMessage = "Invalid data: null pointer or zero size";
            return result;
        }
        // An SVG that came as bytes, in a build whose libvips cannot
        // rasterize SVG: the vector preview seam, as Load() does for a file.
        const bool svg = LooksLikeSvg(data, dataSize);
        if (svg && !PipelineHasSvgLoader() && result->LoadVectorDocumentFromMemory(data, dataSize)) {
            return result;
        }

        try {
            // Copy the buffer: the raster outlives the call (pixmap creation,
            // animation decode happen later at draw time), while the caller's
            // buffer usually doesn't.
            result->imgDataPtr = (uint8_t *)malloc(dataSize);
            if (!result->imgDataPtr) {
                result->errorMessage = "Not enough memory for image data";
                return result;
            }
            std::memcpy(result->imgDataPtr, data, dataSize);
            result->imgDataSize = dataSize;
            result->ownData = true;

            auto vipsImage = result->GetVImage();

            result->width = vipsImage.width();
            result->height = vipsImage.height();
            result->ReadAnimationMetadata(vipsImage);
        } catch (vips::VError& err) {
            // The loader refused the bytes: the plugin's reader may not.
            if (svg && result->LoadVectorDocumentFromMemory(data, dataSize)) {
                return result;
            }
            debugOutput << "UCImageVips::LoadFromMemory: Failed to load image from buffer. Err:" << err.what() << std::endl;
            result->errorMessage = std::string("Failed to load image from memory buffer. Err:") + err.what();
        }

        return result;
    }
#else
    std::shared_ptr<UCImageRaster> UCImageRaster::Load(const std::string &imagePath, bool loadOnlyHeader) {
        auto result = std::make_shared<UCImageRaster>(imagePath);
        (void)loadOnlyHeader;
        // No image pipeline, but a drawing the Vector plugin reads still
        // renders through the core's vector renderer, and a PNG through
        // cairo's reader (the pixmap is decoded when first drawn).
        if (IsSvgFileName(imagePath) && result->LoadVectorDocument(imagePath)) {
            return result;
        }
        if (result->LoadFileToMemory(imagePath) && result->AdoptRasterBytes()) {
            return result;
        }
        if (result->errorMessage.empty())
            result->errorMessage = kNoDecoderMessage;
        return result;
    }

    // What the header says: alpha when the PNG colour type or the stb
    // channel count carries one. The other answer, "opaque", leaves a
    // backdrop chooser out of the way.
    bool UCImageRaster::HasTransparency() {
        return transparency == 1;
    }

    // The bytes in imgDataPtr taken as a PNG (cairo's reader) or a JPEG, BMP
    // or GIF (stb_image): the size from the header now, the pixels when a
    // pixmap is asked for.
    bool UCImageRaster::AdoptRasterBytes() {
        int w = 0, h = 0;
        bool alpha = false;
        if (LooksLikePng(imgDataPtr, imgDataSize)) {
            ReadPngHeader(imgDataPtr, w, h, alpha);
        } else if (!StbRaster::ReadHeader(imgDataPtr, imgDataSize, w, h, alpha)) {
            return false;
        }
        if (w <= 0 || h <= 0) return false;
        width = w;
        height = h;
        transparency = alpha ? 1 : 0;
        errorMessage.clear();
        return true;
    }

    // No loader, so no metadata: "" means "unknown" to every caller.
    std::string UCImageRaster::GetMetadataString(const std::string& key, bool) {
        (void)key;
        return {};
    }

    std::shared_ptr<UCImageRaster> UCImageRaster::LoadFromMemory(const uint8_t* data, size_t dataSize) {
        // A name of its own, never the buffer's address (NextMemoryImageName).
        auto result = std::make_shared<UCImageRaster>(NextMemoryImageName(dataSize));
        if (!data || dataSize == 0) {
            result->errorMessage = "Invalid data: null pointer or zero size";
            return result;
        }
        result->imgDataPtr = (uint8_t *)malloc(dataSize);
        if (!result->imgDataPtr) {
            result->errorMessage = "Not enough memory for image data";
            return result;
        }
        std::memcpy(result->imgDataPtr, data, dataSize);
        result->imgDataSize = dataSize;
        result->ownData = true;
        if (result->LoadVectorDocumentFromMemory(data, dataSize)) {
            return result;
        }
        if (result->AdoptRasterBytes()) {
            return result;
        }
        result->errorMessage = kNoDecoderMessage;
        return result;
    }
#endif

#ifdef HAS_LIBVIPS
    void UCImageRaster::ReadAnimationMetadata(vips::VImage& vipsImage) {
        nPages = 1;
        hasFrameDelays = false;
        try {
            if (vipsImage.get_typeof("n-pages") != 0) {
                nPages = std::max(1, vipsImage.get_int("n-pages"));
            }
            // Only animation-capable loaders (GIF, animated WebP) attach
            // per-frame delays; multi-page TIFF / PDF expose n-pages too but
            // must keep displaying as stills.
            hasFrameDelays = nPages > 1 && vipsImage.get_typeof("delay") != 0;
        } catch (vips::VError&) {
            nPages = 1;
            hasFrameDelays = false;
        }
    }

    std::shared_ptr<UCImageAnimation> UCImageRaster::GetAnimation() {
        if (animation) return animation;
        if (!IsAnimated() || animationDecodeFailed) return nullptr;
        try {
            // Re-open the source with n=-1 so every page loads, stacked
            // vertically ("toilet roll"); libvips composites GIF disposal so
            // each page is a complete frame.
            auto options = vips::VImage::option()->set("n", -1);
            vips::VImage strip = imgDataPtr
                ? vips::VImage::new_from_buffer(imgDataPtr, imgDataSize, "", options)
                : vips::VImage::new_from_file(fileName.c_str(), options);

            int pageH = strip.get_typeof("page-height") != 0
                        ? strip.get_int("page-height") : height;
            if (pageH <= 0 || strip.height() < pageH) {
                throw UCImageError("invalid page-height");
            }
            const int frameCount = strip.height() / pageH;
            if (frameCount <= 1) throw UCImageError("single frame");

            // Refuse to fully decode sequences that would not fit in a sane
            // amount of memory; the image keeps displaying frame 0.
            constexpr size_t kMaxAnimationBytes = 512u * 1024u * 1024u;
            const size_t decodedBytes = static_cast<size_t>(strip.width()) * pageH * 4u * frameCount;
            if (decodedBytes > kMaxAnimationBytes) {
                throw UCImageError("animation too large to decode fully");
            }

            std::vector<int> delays;
            if (strip.get_typeof("delay") != 0) {
                delays = strip.get_array_int("delay");
            }
            int loop = 0;
            if (strip.get_typeof("loop") != 0) {
                loop = std::max(0, strip.get_int("loop"));
            }

            // Materialize the whole strip once so the per-frame crops below
            // don't re-run the file decoder frameCount times.
            strip = strip.copy_memory();

            auto anim = std::make_shared<UCImageAnimation>();
            anim->width = strip.width();
            anim->height = pageH;
            anim->loopCount = loop;
            anim->frames.reserve(frameCount);
            anim->delaysMs.reserve(frameCount);
            for (int i = 0; i < frameCount; ++i) {
                vips::VImage frame = strip.extract_area(0, i * pageH, strip.width(), pageH);
                anim->frames.push_back(CreatePixmapFromVImage(frame));
                anim->delaysMs.push_back(i < static_cast<int>(delays.size()) ? delays[i] : 100);
            }
            animation = anim;
        } catch (std::exception& err) {
            debugOutput << "UCImageRaster::GetAnimation: cannot decode animation for "
                        << fileName << " Err:" << err.what() << std::endl;
            animationDecodeFailed = true;   // don't retry on every frame request
            return nullptr;
        }
        return animation;
    }
#else
    std::shared_ptr<UCImageAnimation> UCImageRaster::GetAnimation() {
        return nullptr;
    }
#endif

    std::string UCImageRaster::MakePixmapCacheKey(int w, int h, ImageFitMode fitMode, float scale) {
        // Including `scale` prevents 1x and 2x rasterizations of the same
        // file/size from colliding in the shared cache (would otherwise show
        // the wrong pixmap on a window dragged between Retina/non-Retina).
        // The source stamp ends the key: the pixmaps and the rasters are
        // evicted on separate budgets, so a pixmap of a file's previous
        // content can outlive its raster, and the raster loaded from the file
        // as it is now must not find it. The path is joined on rather than
        // printed into a fixed buffer, which cut long paths short and let two
        // files deep in one folder share a key.
        // `o` is how pictures are read (upright or as stored): the same file
        // at the same size is another pixmap when that changes.
        char tail[168];
        snprintf(tail, sizeof(tail), "?w:%dh:%dc:%dr:%gs:%llut:%lldo:%d",
                 w, h, static_cast<int>(fitMode), static_cast<double>(scale),
                 static_cast<unsigned long long>(source.size),
                 static_cast<long long>(source.time),
                 UltraCanvasFileLoader::GetReadImagesUpright() ? 1 : 0);
        return fileName + tail;
    }

    std::shared_ptr<UCPixmapCairo> UCImageRaster::GetPixmap(int w, int h, ImageFitMode fitMode, float scale) {
        if (!errorMessage.empty() || fileName.empty()) {
            return nullptr;
        }
        if (!w || !h) {
            w = width;
            h = height;
        }
        if (scale <= 0.0f) scale = 1.0f;
#if HAS_PIXMAPS_CACHE
        std::string key = MakePixmapCacheKey(w, h, fitMode, scale);
        std::shared_ptr<UCPixmapCairo> pm = g_PixmapsCache.GetFromCache(key);
        if (!pm) {
            // A large picture fitted to a box - a desktop's wallpaper, a
            // viewer's photo - keeps its fitted pixmap on disk as a QOI blob
            // (the thumbnail cache's own form), so the next run inflates it
            // in a fraction of the decode: no file decode, no resize. Only
            // for a raster file on disk; small boxes (icons, thumbnails of
            // the Filer, which has its own entries) are not worth a file.
            // Only an upright pixmap - the file loader's default - is kept:
            // the disk cache's key does not say how pictures were read.
            const bool persist = ThumbnailDiskCache::IsEnabled() && !vectorDocument &&
                                 UltraCanvasFileLoader::GetReadImagesUpright() &&
                                 fileName.compare(0, 5, ":mem:") != 0 &&
                                 static_cast<double>(w) * h * scale * scale >= kPersistedPixmapMinPixels;
            ThumbnailDiskCache::Request request;
            ThumbnailDiskCache::SourceStamp madeFrom;
            if (persist) {
                request.sourcePath = fileName;
                request.width = w;
                request.height = h;
                request.fit = static_cast<int>(fitMode);
                request.scale = scale;
                madeFrom = ThumbnailDiskCache::StampSource(fileName);
                const std::vector<uint8_t> blob = ThumbnailDiskCache::Load(request);
                if (!blob.empty()) pm = QoiDecompressPixmap(blob);
            }
            if (!pm) {
                pm = CreatePixmap(w, h, fitMode, scale);
                if (pm && persist && madeFrom.valid) {
                    const std::vector<uint8_t> blob = QoiCompressPixmap(*pm);
                    if (!blob.empty()) ThumbnailDiskCache::Store(request, blob, madeFrom);
                }
            }
            if (pm) {
                g_PixmapsCache.AddToCache(key, pm);
            }
        }
#else
        std::shared_ptr<UCPixmapCairo> pm = CreatePixmap(w, h, fitMode, scale);
#endif
        return pm;
    }

#ifdef HAS_LIBVIPS
    std::shared_ptr<UCPixmapCairo> UCImageRaster::CreatePixmap(int w, int h, ImageFitMode fitMode, float scale) {
        if (scale <= 0.0f) scale = 1.0f;
        if (pixelSource) return CreatePixmapFromPixelSource(w, h, fitMode, scale);
        if (vectorDocument) {
            return CreatePixmapFromVectorDocument(w, h, fitMode, scale);
        }
#ifdef HAS_LIBRSVG
        // SVG fast path: rasterize from the cached parsed document — no file
        // read and no XML re-parse per requested size (each zoom level /
        // layout size only pays for the vector render itself).
        if (UCSvgDocument::IsSvgPath(fileName)) {
            auto svgDoc = UCSvgDocument::Get(fileName);
            if (svgDoc && svgDoc->IsValid()) {
                auto pm = svgDoc->RenderPixmap(w, h, fitMode, scale);
                if (pm) return pm;
            }
            // Fall through to the generic vips path on failure.
        }
#endif
        try {
            // Rasterize at backing-pixel resolution. For SVG (libvips uses
            // librsvg under the hood) this yields sharp edges at the target
            // device scale; for raster sources, libvips picks a scaled
            // thumbnail size and the pixmap is tagged so DrawPixmap downscales
            // back to logical units cleanly.
            const int rawW = static_cast<int>(w * scale);
            const int rawH = static_cast<int>(h * scale);
            auto options = vips::VImage::option();
            // thumbnail turns a picture upright by its EXIF orientation on
            // its own; pictures read as stored are made without the turn.
            if (!UltraCanvasFileLoader::GetReadImagesUpright()) options = options->set("no_rotate", true);
            switch (fitMode) {
                case ImageFitMode::Fill:
                    options = options->set("height", rawH)->set("size", VipsSize::VIPS_SIZE_FORCE);
                    break;
                case ImageFitMode::Contain:
                    options = options->set("height", rawH);
                    break;
                case ImageFitMode::Cover:
                    options = options->set("height", rawH)->set("crop", VipsInteresting::VIPS_INTERESTING_CENTRE);
                    break;
                case ImageFitMode::ScaleDown:
                    options = options->set("height", rawH)->set("size", VipsSize::VIPS_SIZE_DOWN);
                    break;
                case ImageFitMode::NoScale:
                    // For NoScale, the source's intrinsic pixel grid is the
                    // truth — don't oversample (would just upscale a finite
                    // raster with no extra detail). An image loaded from
                    // memory (a picture in a mail) has no file to read: take
                    // its bytes, as the other modes below do - reading
                    // fileName failed and the picture was never drawn.
                    if (imgDataPtr) {
                        VipsBlob *blob = vips_blob_new(nullptr, imgDataPtr, imgDataSize);
                        auto vimg = vips::VImage::thumbnail_buffer(blob, width, options);
                        vips_area_unref(VIPS_AREA(blob));
                        return CreatePixmapFromVImage(vimg);
                    }
                    return CreatePixmapFromVImage(vips::VImage::thumbnail(fileName.c_str(), width, options));
            }
            std::shared_ptr<UCPixmapCairo> pm;
            if (imgDataPtr) {
                VipsBlob *blob = vips_blob_new(nullptr, imgDataPtr, imgDataSize);
                auto vimg = vips::VImage::thumbnail_buffer(blob, rawW, options);
                vips_area_unref(VIPS_AREA(blob));
                pm = CreatePixmapFromVImage(vimg);
            } else {
                pm = CreatePixmapFromVImage(vips::VImage::thumbnail(fileName.c_str(), rawW, options));
            }
            if (pm && scale != 1.0f) {
                pm->SetDeviceScale(scale);
            }
            return pm;
        } catch (vips::VError& err) {
            debugOutput << "UCImage::CreatePixmap: Failed to make pixmap for " << fileName << " Err:" << err.what() << std::endl;
            errorMessage = std::string("Failed to make pixmap Err:") + err.what();
        }
        return nullptr;
    }

    // RGBx bytes to cairo's native-endian xRGB words with the top byte 0xFF:
    // no alpha, so nothing to premultiply.
    void rgbx2bgrx(const uint32_t *src, uint32_t *dst, int n) {
        for (int x = 0; x < n; x++) {
            const uint32_t rgbx = GUINT32_FROM_BE(src[x]);
            dst[x] = 0xFF000000u | ((rgbx >> 8) & 0x00FFFFFFu);
        }
    }

    void rgba2bgra_premultiplied(uint32_t *src, uint32_t *dst, int n) {
        for (int x = 0; x < n; x++) {
            uint32_t rgba = GUINT32_FROM_BE(src[x]);
            uint8_t a = rgba & 0xff;

            uint32_t bgra;

            if (a == 0)
                bgra = 0;
            else if (a == 255)
                bgra = (rgba & 0x00ff00ff) |
                       (rgba & 0x0000ff00) << 16 |
                       (rgba & 0xff000000) >> 16;
            else {
                int r = (rgba >> 24) & 0xff;
                int g = (rgba >> 16) & 0xff;
                int b = (rgba >> 8) & 0xff;

                r = ((r * a) + 128) >> 8;
                g = ((g * a) + 128) >> 8;
                b = ((b * a) + 128) >> 8;

                bgra = (b << 24) | (g << 16) | (r << 8) | a;
            }

            dst[x] = GUINT32_TO_BE(bgra);
        }
    }

    std::shared_ptr<UCPixmapCairo> CreatePixmapFromVImage(vips::VImage vipsImage) {
        // Ensure 3-band RGB (handles grayscale)
        if (vipsImage.bands() < 3) {
            vipsImage = vipsImage.colourspace(VIPS_INTERPRETATION_sRGB);
        }

        // 16 bits a channel to 8 by their top byte: a plain cast clamps every
        // value over 255 to 255. libvips up to 8.15 hands thumbnails over as
        // 8-bit sRGB; a 16-bit one reaching here is the likely cause of
        // ImageJxlTest's jxl_art.jxl keeping 3558 colours (of 100000+) on
        // Windows once MSYS2 moved to libvips 8.19.
        if (vipsImage.format() == VIPS_FORMAT_USHORT) {
            vipsImage = vipsImage.cast(VIPS_FORMAT_UCHAR, vips::VImage::option()->set("shift", true));
        } else {
            vipsImage = vipsImage.cast(VIPS_FORMAT_UCHAR);
        }

        // A picture without an alpha band stays without one: an RGB24
        // pixmap (IsOpaque). The band is still joined so the decoded rows
        // are four bytes a pixel, but the pixmap is a copy, not a blend.
        const bool opaque = vipsImage.bands() == 3;
        if (vipsImage.bands() == 3) {
            vipsImage = vipsImage.bandjoin(255);
        } else {
            if (vipsImage.bands() > 4) {
                vipsImage = vipsImage.extract_band(0, vips::VImage::option()->set("n", 4));
            }
        }

        int w = vipsImage.width();
        int h = vipsImage.height();

        // Failures throw vips::VError, which every caller catches: a file
        // whose header reads but whose pixels do not decode (a HEIC without
        // an HEVC decoder) gets here, and data() then returns null.
        uint32_t *src = (uint32_t*)vipsImage.data();
        if (!src) {
            std::string why = vips_error_buffer();
            vips_error_clear();
            throw vips::VError("Failed to decode image pixels: " + why);
        }
        cairo_surface_t* surface = cairo_image_surface_create(opaque ? CAIRO_FORMAT_RGB24 : CAIRO_FORMAT_ARGB32, w,h);
        if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
            cairo_surface_destroy(surface);
            throw vips::VError("Failed to create Cairo surface");
        }
        uint32_t *dst = (uint32_t*)cairo_image_surface_get_data(surface);
        if (!dst) {
            cairo_surface_destroy(surface);
            throw vips::VError("Failed to get surface data");
        }

        // cairo's rows are padded to its stride; libvips' are not
        const int stride = cairo_image_surface_get_stride(surface);
        if (opaque) {
            for (int y = 0; y < h; ++y) {
                rgbx2bgrx(src + static_cast<size_t>(y) * w,
                          reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(dst) + static_cast<size_t>(y) * stride), w);
            }
        } else {
            for (int y = 0; y < h; ++y) {
                rgba2bgra_premultiplied(src + static_cast<size_t>(y) * w,
                                        reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(dst) + static_cast<size_t>(y) * stride), w);
            }
        }

        cairo_surface_mark_dirty(surface);

        return std::make_shared<UCPixmapCairo>(surface);
    }

    std::shared_ptr<UCPixmapCairo> UCImageRaster::CreatePixmapAlphaInverted() {
        if (!imgDataPtr && !LoadFileToMemory(fileName)) return nullptr;
        try {
            vips::VImage vimg = UltraCanvasFileLoader::OrientDecodedImage(
                    vips::VImage::new_from_buffer(imgDataPtr, imgDataSize, ""));
            const int nb = vimg.bands();
            if (nb == 2 || nb >= 4) {
                // Invert the alpha band BEFORE premultiplication — a normal
                // decode zeroes the colour of fully transparent pixels, which
                // destroys exactly the pixels an inverted-alpha producer
                // (Xara .xar embedded bitmaps: 255 = fully transparent)
                // means to show.
                vips::VImage rgb = vimg.extract_band(0, vips::VImage::option()->set("n", nb - 1));
                vips::VImage alpha = vimg.extract_band(nb - 1);
                vimg = rgb.bandjoin(alpha.invert());
            }
            return CreatePixmapFromVImage(vimg);
        } catch (vips::VError& err) {
            errorMessage = std::string("Failed to decode alpha-inverted: ") + err.what();
        }
        return nullptr;
    }
#else
    std::shared_ptr<UCPixmapCairo> UCImageRaster::CreatePixmap(int w, int h, ImageFitMode fitMode, float scale) {
        if (pixelSource) return CreatePixmapFromPixelSource(w, h, fitMode, scale);
        if (vectorDocument) {
            return CreatePixmapFromVectorDocument(w, h, fitMode, scale);
        }
        if (!imgDataPtr || imgDataSize == 0 || w <= 0 || h <= 0) return nullptr;
        if (scale <= 0.0f) scale = 1.0f;
        cairo_surface_t* source = nullptr;
        if (LooksLikePng(imgDataPtr, imgDataSize)) {
            source = DecodePngSurface(imgDataPtr, imgDataSize);
        } else if (StbRaster::Recognises(imgDataPtr, imgDataSize)) {
            source = StbRaster::Decode(imgDataPtr, imgDataSize);
        }
        if (!source) {
            errorMessage = "The picture could not be decoded: " + fileName;
            return nullptr;
        }
        const int sw = cairo_image_surface_get_width(source);
        const int sh = cairo_image_surface_get_height(source);
        std::shared_ptr<UCPixmapCairo> pm = ScaleSurfaceToBox(source, sw, sh, w, h, fitMode, scale);
        cairo_surface_destroy(source);
        return pm;
    }
    std::shared_ptr<UCPixmapCairo> UCImageRaster::CreatePixmapAlphaInverted() {
        return nullptr;
    }
#endif


    int ColorDepthToBitDepth(UltraCanvas::UCImageSave::ColorDepth depth) {
        switch (depth) {
            case UCImageSave::ColorDepth::Monochrome_1bit:
                return 1;
            case UCImageSave::ColorDepth::Indexed_4bit:
                return 4;
            case UCImageSave::ColorDepth::Indexed_8bit:
                return 8;
            case UCImageSave::ColorDepth::RGB_8bit:
                return 8;  // 8 bits per channel
            case UCImageSave::ColorDepth::RGB_16bit:
                return 16; // 16 bits per channel
            default:
                return 8;
        }
    }

    // Helper function to check if ColorDepth requires palette mode (indexed colors)
    bool ColorDepthIsPaletteMode(UCImageSave::ColorDepth depth) {
        return depth <= UCImageSave::ColorDepth::Indexed_8bit;
    }

    // Helper function to convert ColorDepth to AVIF/HEIF bitdepth (8, 10, or 12)
    int ColorDepthToHeifBitDepth(UltraCanvas::UCImageSave::ColorDepth depth) {
        using namespace UltraCanvas::UCImageSave;
        switch (depth) {
            case ColorDepth::Monochrome_1bit:
            case ColorDepth::Indexed_4bit:
            case ColorDepth::Indexed_8bit:
            case ColorDepth::RGB_8bit:
                return 8;
            case ColorDepth::RGB_16bit:
                return 12;  // 12-bit for higher depths
            default:
                return 8;
        }
    }

#ifdef HAS_LIBVIPS
    std::string UCImageRaster::Save(const std::string &imagePath, const UCImageSave::ImageExportOptions& opts) {
        // libvips appends errors to a process-wide buffer and VError::what()
        // returns the whole buffer. Drop leftovers from earlier operations
        // (e.g. recoverable "bad seek" noise from a previous HEIF decode) so
        // a failure here reports only its own cause.
        vips_error_clear();
        vips::VImage vImg;
        try {
            vImg = GetVImage();
        } catch (vips::VError& err) {
            debugOutput << "UCImageRaster::Save: Failed to load image. Err:" << err.what() << std::endl;
            return err.what();
        }
        return ExportVImage(vImg, imagePath, opts);
    }

    // jxlsave on one libjxl thread. libvips 8.17+ writes JPEG XL a tile at a
    // time through libjxl's chunked encoder, on a libjxl thread pool as large
    // as vips_concurrency_get(), and its release_buffer callback drops each
    // tile from the save's tile table without the lock that guards adding
    // one (still so in 8.18.7 and on master, 2026-10). Two threads in that
    // GHashTable at once corrupt it and GLib ends the process
    // (g_hash_table_remove_node: "nnodes > 0") - seen on Windows x64 for a
    // picture of four or more 2048-pixel tiles. One thread takes turns. The
    // concurrency setting is process-wide, so saves are serialized and the
    // setting restored after each; other pipelines started meanwhile run on
    // one thread too, slower but correct. Older libvips encode the frame
    // whole and keep their threads.
    static void JxlSave(vips::VImage& vImg, const std::string& imagePath, const UCImageSave::JxlExportOptions& jxl) {
        static std::mutex jxlSaveMutex;
        std::lock_guard<std::mutex> lock(jxlSaveMutex);
        const bool tiled = vips_version(0) > 8 || (vips_version(0) == 8 && vips_version(1) >= 17);
        struct OneThread {
            int threads = 0;
            explicit OneThread(bool on) {
                if (on) { threads = vips_concurrency_get(); vips_concurrency_set(1); }
            }
            ~OneThread() { if (threads > 0) vips_concurrency_set(threads); }
        } oneThread(tiled);
        vImg.jxlsave(imagePath.c_str(), vips::VImage::option()
                ->set("Q", jxl.quality)
                ->set("lossless", jxl.lossless)
                ->set("effort", jxl.effort));
    }

    // Lossless keeps the colour at full resolution. libvips decides that by
    // the quality alone (below 90 it halves it), so a "lossless" AVIF at the
    // default quality of 65 had its colours blurred.
    static VipsForeignSubsample HeifSubsampling(bool lossless) {
        return lossless ? VIPS_FOREIGN_SUBSAMPLE_OFF : VIPS_FOREIGN_SUBSAMPLE_AUTO;
    }

    // Formats without an alpha channel, whose libvips savers lay a picture
    // on black.
    static bool HoldsNoTransparency(UCImageSaveFormat format) {
        switch (format) {
            case UCImageSaveFormat::JPEG:
            case UCImageSaveFormat::PPM:
            case UCImageSaveFormat::PGM:
            case UCImageSaveFormat::PBM:
            case UCImageSaveFormat::PFM:
            case UCImageSaveFormat::HDR:
                return true;
            default:
                return false;
        }
    }

    // The encoding half of ExportVImage. It writes wherever it is told, which
    // is never the caller's file directly - see ExportVImage below.
    static std::string EncodeVImageTo(vips::VImage vImg, const std::string &imagePath, const UCImageSave::ImageExportOptions& opts) {
        vips_error_clear();   // see UCImageRaster::Save — keep error reports scoped to this export
        // No transparency in what is written - the caller asked for none
        // (preserveTransparency off), or the format has none (JPEG, PPM): what
        // was see-through becomes white, as on paper and in every viewer.
        // The alpha band used to be dropped by itself here, which showed the
        // colour hidden under the transparency - black, in most pictures with
        // a transparent ground - and libvips' own flattening for a JPEG is
        // onto black too.
        // A picture in floating point keeps libvips' own way for those: its
        // white and its opaque are not 255.
        const bool wholeNumbers = vImg.format() == VIPS_FORMAT_UCHAR || vImg.format() == VIPS_FORMAT_USHORT;
        if (vImg.has_alpha() && (!opts.preserveTransparency || opts.format == UCImageSaveFormat::JPEG ||
                                 (wholeNumbers && HoldsNoTransparency(opts.format)))) {
            const double white = vImg.format() == VIPS_FORMAT_USHORT ? 65535.0 : 255.0;
            vImg = vImg.flatten(vips::VImage::option()
                                        ->set("background", std::vector<double>{white, white, white})
                                        ->set("max_alpha", white));
        }
        if (opts.targetWidth > 0 || opts.targetHeight > 0) {
            int targetW = opts.targetWidth > 0 ? opts.targetWidth : vImg.width();
            int targetH = opts.targetHeight > 0 ? opts.targetHeight : vImg.height();

            if (opts.maintainAspectRatio) {
                double scaleW = static_cast<double>(targetW) / vImg.width();
                double scaleH = static_cast<double>(targetH) / vImg.height();
                double scale = std::min(scaleW, scaleH);
                vImg = vImg.resize(scale);
            } else {
                vImg = vImg.resize(static_cast<double>(targetW) / vImg.width(),
                                   vips::VImage::option()->set("vscale", static_cast<double>(targetH) / vImg.height()));
            }
        }


        try {
            int bitDepth = 8;
            switch (opts.format) {
                case UCImageSaveFormat::GIF:
                    bitDepth = std::min(8, ColorDepthToBitDepth(opts.gif.colorDepth));
                    // libvips' gifsave (cgif) where it has one, else the
                    // framework's encoder registered as ucgifsave
                    // (VipsGifPlugin.h): not ImageMagick, whose GIF coder is
                    // an optional delegate.
                    vips::VImage::call(vips_foreign_gif_saver(), vips::VImage::option()
                            ->set("in", vImg)
                            ->set("filename", imagePath.c_str())
                            ->set("bitdepth", bitDepth)
                            ->set("interlace", opts.gif.interlace)
                            ->set("dither", opts.gif.dithering ? 1.0 : 0.0));
                    break;

                case UCImageSaveFormat::PNG: {
                    bool usePalette = (opts.png.colorDepth <= UCImageSave::ColorDepth::Indexed_8bit);
                    bitDepth = std::min(16, ColorDepthToBitDepth(opts.png.colorDepth));
                    // pngsave narrows 16-bit samples to the bit depth asked
                    // for by clipping, not scaling: a 16-bit picture written
                    // at 8 bits came out white. Convert it to 8-bit sRGB (or
                    // grey) first, as the JPEG and WebP writers do on their own.
                    if (bitDepth <= 8 && vImg.format() == VIPS_FORMAT_USHORT) {
                        if (vImg.interpretation() == VIPS_INTERPRETATION_RGB16) {
                            vImg = vImg.colourspace(VIPS_INTERPRETATION_sRGB);
                        } else if (vImg.interpretation() == VIPS_INTERPRETATION_GREY16) {
                            vImg = vImg.colourspace(VIPS_INTERPRETATION_B_W);
                        }
                    }

                    auto pngOpts = vips::VImage::option()
                            ->set("compression", opts.png.compressionLevel)
                            ->set("interlace", opts.png.interlace)
                            ->set("bitdepth", bitDepth);

                    if (usePalette) {
                        // Enable palette mode for indexed color depths
                        pngOpts->set("palette", true);
                    }

                    vImg.pngsave(imagePath.c_str(), pngOpts);
                    break;
                }

                case UCImageSaveFormat::JPEG:
                    vImg.jpegsave(imagePath.c_str(), vips::VImage::option()
                            ->set("Q", opts.jpeg.quality)
                            ->set("interlace", opts.jpeg.progressive)
                            ->set("optimize_coding", opts.jpeg.optimizeHuffman)
                            ->set("subsample_mode", static_cast<int>(opts.jpeg.subsampling)));
                    break;

                case UCImageSaveFormat::WEBP:
                    vImg.webpsave(imagePath.c_str(), vips::VImage::option()
                            ->set("Q", opts.webp.quality)
                            ->set("lossless", opts.webp.lossless)
                            ->set("effort", opts.webp.effort)
                            ->set("alpha_q", opts.webp.alphaQuality));
                    break;

                case UCImageSaveFormat::AVIF: {
                    int heifBitDepth = ColorDepthToHeifBitDepth(opts.avif.colorDepth);
                    vImg.heifsave(imagePath.c_str(), vips::VImage::option()
                            ->set("Q", opts.avif.lossless ? 100 : opts.avif.quality)
                            ->set("lossless", opts.avif.lossless)
                            ->set("subsample_mode", HeifSubsampling(opts.avif.lossless))
                            ->set("effort", 9 - opts.avif.speed)  // vips effort is inverse of speed
                            ->set("compression", VIPS_FOREIGN_HEIF_COMPRESSION_AV1)
                            ->set("bitdepth", heifBitDepth));
                    break;
                }

                case UCImageSaveFormat::HEIF: {
                    int heifBitDepth = ColorDepthToHeifBitDepth(opts.heif.colorDepth);
                    vImg.heifsave(imagePath.c_str(), vips::VImage::option()
                            ->set("Q", opts.heif.lossless ? 100 : opts.heif.quality)
                            ->set("lossless", opts.heif.lossless)
                            ->set("subsample_mode", HeifSubsampling(opts.heif.lossless))
                            ->set("compression", VIPS_FOREIGN_HEIF_COMPRESSION_HEVC)
                            ->set("bitdepth", heifBitDepth));
                    break;
                }

                case UCImageSaveFormat::TIFF: {
                    VipsForeignTiffCompression tiffComp = VIPS_FOREIGN_TIFF_COMPRESSION_NONE;
                    switch (opts.tiff.compression) {
                        case UCImageSave::TiffCompression::NoCompression:
                            tiffComp = VIPS_FOREIGN_TIFF_COMPRESSION_NONE;
                            break;
                        case UCImageSave::TiffCompression::JPEGCompression:
                            tiffComp = VIPS_FOREIGN_TIFF_COMPRESSION_JPEG;
                            break;
                        case UCImageSave::TiffCompression::DeflateCompression:
                            tiffComp = VIPS_FOREIGN_TIFF_COMPRESSION_DEFLATE;
                            break;
                        case UCImageSave::TiffCompression::PackBitsCompression:
                            tiffComp = VIPS_FOREIGN_TIFF_COMPRESSION_PACKBITS;
                            break;
                        case UCImageSave::TiffCompression::LZWCompression:
                            tiffComp = VIPS_FOREIGN_TIFF_COMPRESSION_LZW;
                            break;
                        case UCImageSave::TiffCompression::ZSTDCompression:
                            tiffComp = VIPS_FOREIGN_TIFF_COMPRESSION_ZSTD;
                            break;
                        case UCImageSave::TiffCompression::WEBPCompression:
                            tiffComp = VIPS_FOREIGN_TIFF_COMPRESSION_WEBP;
                            break;
                    }
                    vImg.tiffsave(imagePath.c_str(), vips::VImage::option()
                            ->set("compression", tiffComp));
                    break;
                }

                case UCImageSaveFormat::JXL: {
//                    int jxlBitDepth = ColorDepthToBitDepth(opts.jxl.colorDepth);
                    JxlSave(vImg, imagePath, opts.jxl);   // one libjxl thread - see JxlSave
                    break;
                }

                case UCImageSaveFormat::JPEG2000:
                    vImg.jp2ksave(imagePath.c_str(), vips::VImage::option()
                            ->set("lossless", opts.jpeg2000.lossless)
                            ->set("Q", opts.jpeg2000.quality));
                    break;

                case UCImageSaveFormat::PPM:
                case UCImageSaveFormat::PGM:
                case UCImageSaveFormat::PBM:
                case UCImageSaveFormat::PFM:
                    // libvips ppmsave auto-detects PPM/PGM/PBM/PFM from the
                    // filename extension; we only control text-vs-binary.
                    vImg.ppmsave(imagePath.c_str(), vips::VImage::option()
                            ->set("ascii", !opts.pnm.binary));
                    break;

                case UCImageSaveFormat::ICO: {
                    // The framework's own icon saver (VipsIcoPlugin): one
                    // PNG picture per size, no ImageMagick.
                    auto icoOpts = vips::VImage::option()
                            ->set("in", vImg)
                            ->set("filename", imagePath.c_str());
                    if (!opts.ico.sizes.empty()) icoOpts->set("sizes", opts.ico.sizes);
                    vips::VImage::call("icosave", icoOpts);
                    break;
                }

                case UCImageSaveFormat::BMP: {
                    auto magickOpts = vips::VImage::option();
                    magickOpts->set("format", "bmp");
                    vImg.magicksave(imagePath.c_str(), magickOpts);
                    break;
                }

                case UCImageSaveFormat::HDR:
                    vImg.radsave(imagePath.c_str(), vips::VImage::option());
                    break;

                case UCImageSaveFormat::FITS:
                    vImg.fitssave(imagePath.c_str(), vips::VImage::option());
                    break;

                case UCImageSaveFormat::QOI: {
                    // The framework's own QOI saver (VipsQoiLoader: the
                    // bundled codec), no ImageMagick.
                    vips::VImage::call("qoisave", vips::VImage::option()
                            ->set("in", vImg)
                            ->set("filename", imagePath.c_str()));
                    break;
                }

                case UCImageSaveFormat::TGA: {
                    auto magickOpts = vips::VImage::option()->set("format", "tga");
                    if (opts.tga.rleCompression) {
                        magickOpts->set("compression", "RLE");
                    } else {
                        magickOpts->set("compression", "NoCompression");
                    }
                    vImg.magicksave(imagePath.c_str(), magickOpts);
                    break;
                }

                case UCImageSaveFormat::PCX: {
                    auto magickOpts = vips::VImage::option()->set("format", "pcx");
                    // ImageMagick's PCX writer applies RLE by default; the
                    // option here is informational and may be ignored by the
                    // delegate, but we set it explicitly for clarity.
                    if (!opts.pcx.rleCompression) {
                        magickOpts->set("compression", "NoCompression");
                    }
                    vImg.magicksave(imagePath.c_str(), magickOpts);
                    break;
                }

                case UCImageSaveFormat::EXR: {
                    auto magickOpts = vips::VImage::option()->set("format", "exr");
                    const char* exrComp = "ZIP";
                    switch (opts.exr.compression) {
                        case UCImageSave::ExrExportOptions::Compression::NoCompression: exrComp = "None"; break;
                        case UCImageSave::ExrExportOptions::Compression::RLE:           exrComp = "RLE"; break;
                        case UCImageSave::ExrExportOptions::Compression::ZIP:           exrComp = "ZIP"; break;
                        case UCImageSave::ExrExportOptions::Compression::PIZ:           exrComp = "PIZ"; break;
                        case UCImageSave::ExrExportOptions::Compression::PXR24:         exrComp = "PXR24"; break;
                        case UCImageSave::ExrExportOptions::Compression::B44:           exrComp = "B44"; break;
                    }
                    magickOpts->set("compression", exrComp);
                    vImg.magicksave(imagePath.c_str(), magickOpts);
                    break;
                }

                case UCImageSaveFormat::DPX:
                    vImg.magicksave(imagePath.c_str(), vips::VImage::option()
                            ->set("format", "dpx")
                            ->set("quality", opts.dpx.bitDepth));
                    break;

                case UCImageSaveFormat::CIN:
                    vImg.magicksave(imagePath.c_str(), vips::VImage::option()
                            ->set("format", "cin")
                            ->set("quality", opts.cin.bitDepth));
                    break;

                case UCImageSaveFormat::PSD:
                    vImg.magicksave(imagePath.c_str(), vips::VImage::option()
                            ->set("format", "psd")
                            ->set("compression", opts.psd.compressed ? "RLE" : "NoCompression"));
                    break;

                case UCImageSaveFormat::SGI:
                    vImg.magicksave(imagePath.c_str(), vips::VImage::option()
                            ->set("format", "sgi")
                            ->set("compression", opts.sgi.rleCompression ? "RLE" : "NoCompression"));
                    break;

                case UCImageSaveFormat::FARBFELD:
                    vImg.magicksave(imagePath.c_str(), vips::VImage::option()
                            ->set("format", "farbfeld"));
                    break;

                default:
                    debugOutput << "UCImageRaster::Save: Failed save image: " << imagePath
                              << " Err: Unsupported format (" << static_cast<int>(opts.format) << ")" << std::endl;
                    return fmt::format("Unsupported format ({})", static_cast<int>(opts.format));
            }
        } catch (vips::VError& err) {
            debugOutput << "UCImageRaster::Save: Failed save image: " << imagePath << " Err:" << err.what() << std::endl;
            // Prefer a clear destination reason (folder missing / read-only /
            // locked / no permission / disk full) over the raw vips message.
            std::string writeErr = DescribeFileWriteError(imagePath);
            return !writeErr.empty() ? writeErr
                                     : (std::string("Could not save image: ") + err.what());
        }
        return "";
    }

    std::string ExportVImage(vips::VImage vImg, const std::string &imagePath, const UCImageSave::ImageExportOptions& opts) {
        // Every encoder here opens its destination truncating, so writing to
        // the caller's file directly empties it before the first byte of the
        // new image exists: an export that then fails - no space, a codec the
        // build turns out not to have, a destination another program holds -
        // would cost the user the picture that was there. Stage it beside the
        // target and move it into place once it is whole.
        return WriteFileAtomically(imagePath, [&](const std::string& staged) {
            return EncodeVImageTo(vImg, staged, opts);
        });
    }

    // ===== Runtime libvips capability probes =====
    // vips_foreign_find_save returns the GType name of the saver vips would
    // pick for the given filename (NULL if no saver is compiled in for that
    // extension). Use a dummy filename — only the extension is inspected.
    bool VipsCanSave(const std::string& extensionWithDot) {
        if (extensionWithDot.empty()) return false;
        const std::string dummy = std::string("probe") + extensionWithDot;
        return vips_foreign_find_save(dummy.c_str()) != nullptr;
    }

    bool VipsCanEncode(const std::string& extensionWithDot) {
        if (!VipsCanSave(extensionWithDot)) return false;
        std::string ext = extensionWithDot;
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        const bool av1 = ext == ".avif";
        const bool hevc = ext == ".heic" || ext == ".heif";
        if (!av1 && !hevc) return true;
        static std::mutex mutex;
        static std::map<std::string, bool> known;
        const std::string key = av1 ? "av1" : "hevc";
        std::lock_guard<std::mutex> lock(mutex);
        auto it = known.find(key);
        if (it != known.end()) return it->second;
        bool works = false;
        try {
            vips::VImage probe = vips::VImage::black(2, 2, vips::VImage::option()->set("bands", 3));
            VipsBlob* blob = probe.heifsave_buffer(vips::VImage::option()->set(
                    "compression", av1 ? VIPS_FOREIGN_HEIF_COMPRESSION_AV1 : VIPS_FOREIGN_HEIF_COMPRESSION_HEVC));
            size_t length = 0;
            works = blob && vips_blob_get(blob, &length) && length > 0;
            if (blob) vips_area_unref(VIPS_AREA(blob));
        } catch (...) {
            works = false;
        }
        vips_error_clear();
        known[key] = works;
        return works;
    }

#ifdef HAS_LIBHEIF
    namespace {
        // libheif loads its codec plug-ins in heif_init (1.14 on), which
        // counts its callers; this one stays for the program's life.
        bool HeifDecodes(heif_compression_format format) {
#if defined(LIBHEIF_NUMERIC_VERSION) && LIBHEIF_NUMERIC_VERSION >= 0x010d0000
            static const bool initialised = [] { heif_init(nullptr); return true; }();
            (void)initialised;
#endif
            return heif_have_decoder_for_format(format) != 0;
        }
    }
#endif

    bool VipsCanDecode(const std::string& extensionWithDot) {
        if (!VipsCanLoad(extensionWithDot)) return false;
#ifdef HAS_LIBHEIF
        std::string ext = extensionWithDot;
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        // Asked once each: the plug-ins do not change while the program runs
        if (ext == ".heic" || ext == ".heif") {
            static const bool hevc = HeifDecodes(heif_compression_HEVC);
            return hevc;
        }
        if (ext == ".avif") {
            static const bool av1 = HeifDecodes(heif_compression_AV1);
            return av1;
        }
#endif
        return true;
    }

    namespace {
        // Collects the suffix list every VipsForeignLoad subclass advertises.
        // vips_foreign_find_load() cannot probe a hypothetical filename — it
        // stats and content-sniffs the real file — so extension probing has to
        // read the loader class metadata instead.
        void* CollectLoaderSuffixes(GType type, void* a) {
            auto* out = static_cast<std::vector<std::string>*>(a);
            auto* cls = VIPS_OBJECT_CLASS(g_type_class_ref(type));
            auto* fc  = VIPS_FOREIGN_CLASS(cls);
            if (fc->suffs) {
                for (const char* const* s = fc->suffs; *s; ++s) {
                    out->emplace_back(*s);
                }
            }
            return nullptr;   // keep iterating over all subclasses
        }

        std::mutex g_loaderSuffixMutex;

        // Collected once, but only after vips has registered its loader
        // classes. An empty result is never cached: before vips_init the base
        // type does not exist at all, and a build whose loaders arrive as
        // modules can have the type without any subclass yet - latching that
        // would answer "no format loads" for the rest of the process, which
        // silently costs every caller its image previews.
        bool LoaderSuffixMatches(const std::string& wanted) {
            static std::vector<std::string> suffixes;
            std::lock_guard<std::mutex> lk(g_loaderSuffixMutex);
            if (suffixes.empty()) {
                GType base = g_type_from_name("VipsForeignLoad");
                if (base) vips_type_map_all(base, CollectLoaderSuffixes, &suffixes);
            }
            return std::find(suffixes.begin(), suffixes.end(), wanted) != suffixes.end();
        }
    }

    bool VipsCanLoad(const std::string& extensionWithDot) {
        if (extensionWithDot.empty()) return false;
        std::string wanted = extensionWithDot;
        std::transform(wanted.begin(), wanted.end(), wanted.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return LoaderSuffixMatches(wanted);
    }

    bool VipsHasMagickLoadFallback() {
        // ImageMagick's loader advertises no suffixes (it content-sniffs), yet
        // handles most legacy raster formats (BMP, TGA, PSD, PCX, ...). Callers
        // that probe a known-raster extension can treat its presence as "this
        // will load", which VipsCanLoad's suffix matching cannot express.
        return vips_type_find("VipsOperation", "magickload") != 0;
    }
#else
    std::string UCImageRaster::Save(const std::string &, const UCImageSave::ImageExportOptions&) {
        return "Image export not yet implemented (no libvips)";
    }
#endif
    // ===== QOI FILE EXPORT =====
    // Declared in ImageCairo.h. Deliberately outside the libvips section: the
    // encoder is the bundled qoi.cpp, so writing a .qoi file asks nothing of
    // the installed image libraries.

    std::string SavePixmapAsQoiFile(UCPixmapCairo& pixmap, const std::string& filePath) {
        cairo_surface_t* surf = pixmap.GetSurface();
        const int w = pixmap.GetRawWidth();
        const int h = pixmap.GetRawHeight();
        if (!surf || w <= 0 || h <= 0) return "QOI export: nothing to write";
        cairo_surface_flush(surf);
        const uint8_t* pixels = cairo_image_surface_get_data(surf);
        if (!pixels) return "QOI export: the image has no pixel buffer";
        const int stride = cairo_image_surface_get_stride(surf);
        // The two 32-bit-per-pixel formats are what pixmaps of this framework
        // carry; a palette or alpha-only surface has no colour to write.
        const cairo_format_t format = cairo_image_surface_get_format(surf);
        if (format != CAIRO_FORMAT_ARGB32 && format != CAIRO_FORMAT_RGB24)
            return "QOI export: unsupported pixel format";
        const bool opaqueFormat = (format == CAIRO_FORMAT_RGB24);

        // Cairo ARGB32 holds one native-endian uint32 per pixel with the
        // colour channels premultiplied by alpha; QOI stores straight RGBA
        // bytes, so every partly transparent pixel is divided back out.
        // Rows are addressed through the surface stride, which is padded to
        // Cairo's alignment and is not width * 4 for every width.
        std::vector<uint8_t> rgba(static_cast<size_t>(w) * h * 4);
        size_t o = 0;
        for (int y = 0; y < h; ++y) {
            const uint32_t* row = reinterpret_cast<const uint32_t*>(
                    pixels + static_cast<size_t>(y) * stride);
            for (int x = 0; x < w; ++x) {
                const uint32_t p = row[x];
                // RGB24 keeps its top byte unused rather than as alpha.
                const uint8_t a = opaqueFormat
                        ? 255 : static_cast<uint8_t>((p >> 24) & 0xff);
                uint8_t r = static_cast<uint8_t>((p >> 16) & 0xff);
                uint8_t g = static_cast<uint8_t>((p >> 8) & 0xff);
                uint8_t b = static_cast<uint8_t>(p & 0xff);
                if (a == 0) {
                    r = g = b = 0;
                } else if (a != 255) {
                    r = static_cast<uint8_t>(std::min(255, (r * 255 + a / 2) / a));
                    g = static_cast<uint8_t>(std::min(255, (g * 255 + a / 2) / a));
                    b = static_cast<uint8_t>(std::min(255, (b * 255 + a / 2) / a));
                }
                rgba[o++] = r;
                rgba[o++] = g;
                rgba[o++] = b;
                rgba[o++] = a;
            }
        }

        qoi_desc desc;
        desc.width = static_cast<unsigned int>(w);
        desc.height = static_cast<unsigned int>(h);
        desc.channels = 4;
        desc.colorspace = QOI_SRGB;
        int encodedSize = 0;
        void* encoded = qoi_encode(rgba.data(), &desc, &encodedSize);
        if (!encoded || encodedSize <= 0) {
            if (encoded) std::free(encoded);   // qoi_encode allocates with malloc
            return "QOI export: encoding failed";
        }
        // Written through std::ofstream rather than qoi_write(): the encoder's
        // fopen() takes a narrow path, which mangles non-ASCII names on
        // Windows, while PathFromUtf8 goes through UTF-16 there.
        std::ofstream out(PathFromUtf8(filePath), std::ios::binary);
        bool ok = out.is_open();
        if (ok) {
            out.write(static_cast<const char*>(encoded), encodedSize);
            out.close();
            ok = out.good();
        }
        std::free(encoded);
        if (!ok) return "QOI export: cannot write " + filePath;
        return {};
    }

    std::string SaveImageFileAsQoi(const std::string& sourcePath,
                                   const std::string& destPath,
                                   int maxEdge) {
        if (sourcePath.empty() || destPath.empty())
            return "QOI export: no file given";
        std::shared_ptr<UCImageRaster> img = UCImageRaster::Get(sourcePath);
        if (!img || img->GetWidth() <= 0 || img->GetHeight() <= 0) {
            std::string why = img ? img->errorMessage : std::string();
            return why.empty() ? ("Cannot read image: " + sourcePath)
                               : ("Cannot read image: " + sourcePath + " (" + why + ")");
        }

        int w = img->GetWidth();
        int h = img->GetHeight();
        ImageFitMode fit = ImageFitMode::NoScale;
        if (maxEdge > 0) {
            // A vector document has no resolution of its own, so it is
            // rasterized at the full box however small its intrinsic size
            // says it is; a raster is only ever scaled down - blowing one up
            // would store the same detail in more pixels.
            const std::string ext = GetFileExtension(sourcePath);   // already lowercase
            const bool vector = (ext == "svg" || ext == "svgz");
            if (vector) {
                w = h = maxEdge;
                fit = ImageFitMode::Contain;
            } else if (w > maxEdge || h > maxEdge) {
                w = h = maxEdge;
                fit = ImageFitMode::ScaleDown;
            }
        }

        std::shared_ptr<UCPixmapCairo> pm = img->GetPixmap(w, h, fit, 1.0f);
        if (!pm || !pm->IsValid()) {
            std::string why = img->errorMessage;
            return why.empty() ? ("Cannot decode image: " + sourcePath)
                               : ("Cannot decode image: " + sourcePath + " (" + why + ")");
        }
        return SavePixmapAsQoiFile(*pm, destPath);
    }
}
