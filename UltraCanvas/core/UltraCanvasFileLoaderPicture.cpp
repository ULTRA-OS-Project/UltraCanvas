// core/UltraCanvasFileLoaderPicture.cpp
// UltraCanvasFileLoader::LoadPicture - any file that can be looked at as one
// picture for one place: a desktop's background, a slide's backdrop, a card.
// What kind the file is, which of the framework's rasterizers draws it, and
// the size it is drawn at so that nothing is scaled afterwards. Nothing here
// parses a format: bitmaps go through UCImage, drawings through
// UltraCanvasVectorRaster and the vector preview seam, 3D models through
// UltraCanvasModelRaster, layered pictures through UCRasterDocument.
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasEmbeddedPreview.h"
#include "UltraCanvasFilePreviews.h"         // a PDF's page where libvips has no PDF loader
#include "UltraCanvasImage.h"
#include "UltraCanvasModelPreview.h"
#include "UltraCanvasModelRaster.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRasterDocument.h"
#include "UltraCanvasSupportedFormats.h"
#include "UltraCanvasThumbnailDiskCache.h"
#include "UltraCanvasUCDContainer.h"         // whether a .ucd holds an image
#include "UltraCanvasVectorPreview.h"
#include "UltraCanvasVectorRaster.h"
#include "DataFormats/UltraCanvasVectorStorage.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "../libspecific/Cairo/QoiPixmapCodec.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <utility>

namespace UltraCanvas {

    namespace {
        // A drawing covering the place in a shape far from its own is drawn
        // larger than the place and cropped: never larger than this, which is
        // twice an 8K screen (past it, it is drawn smaller and enlarged).
        constexpr double kMaxPixels = 64.0 * 1024 * 1024;
        // A model is drawn at twice the size and halved, for smooth edges -
        // up to a 5K screen, beyond which the pixels are small enough.
        constexpr double kMaxSmoothedPixels = 15.0e6;

        std::string PictureTypeOf(const std::string& extensionOrPath) {
            std::string ext = PathToUtf8(PathFromUtf8(extensionOrPath).extension());
            if (ext.empty()) {
                // "png" or ".png" itself; a path without an extension has none
                ext = extensionOrPath;
                if (ext.find_first_of("/\\") != std::string::npos) return std::string();
            }
            if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return ext;
        }

        bool IsSvg(const std::string& ext) { return ext == "svg" || ext == "svgz"; }

        // The place, in device pixels.
        struct Place {
            int width = 0;
            int height = 0;
            ImageFitMode fit = ImageFitMode::Cover;
        };

        // The size something of `ownWidth` x `ownHeight` is drawn at for the
        // place: the place itself for Fill, else its own shape - covering the
        // place (the rest is cropped), inside it, or its own size.
        Size2Di SizeFor(double ownWidth, double ownHeight, const Place& place) {
            double w = place.width, h = place.height;
            if (!(ownWidth > 0) || !(ownHeight > 0)) {
                if (w <= 0) w = h > 0 ? h : 1024;
                if (h <= 0) h = w;
                return Size2Di(static_cast<int>(w), static_cast<int>(h));
            }
            if (w <= 0 && h <= 0) {
                w = ownWidth;
                h = ownHeight;
            } else if (w <= 0) {
                w = h * ownWidth / ownHeight;
            } else if (h <= 0) {
                h = w * ownHeight / ownWidth;
            }
            double scale = 1.0;
            switch (place.fit) {
                case ImageFitMode::Fill:      return Size2Di(std::max(1, static_cast<int>(std::lround(w))),
                                                             std::max(1, static_cast<int>(std::lround(h))));
                case ImageFitMode::Cover:     scale = std::max(w / ownWidth, h / ownHeight); break;
                case ImageFitMode::Contain:   scale = std::min(w / ownWidth, h / ownHeight); break;
                case ImageFitMode::ScaleDown: scale = std::min(1.0, std::min(w / ownWidth, h / ownHeight)); break;
                case ImageFitMode::NoScale:   break;
            }
            double drawnWidth = ownWidth * scale, drawnHeight = ownHeight * scale;
            const double shrink = std::sqrt(kMaxPixels / (drawnWidth * drawnHeight));
            if (shrink < 1.0) {
                drawnWidth *= shrink;
                drawnHeight *= shrink;
            }
            Size2Di size(std::max(1, static_cast<int>(std::lround(drawnWidth))),
                         std::max(1, static_cast<int>(std::lround(drawnHeight))));
            // As much cut off left as right, in whole pixels: half of one
            // would blur the whole picture.
            if (place.fit == ImageFitMode::Cover && shrink >= 1.0) {
                if (size.width > place.width && (size.width - place.width) % 2) ++size.width;
                if (size.height > place.height && (size.height - place.height) % 2) ++size.height;
            }
            return size;
        }

        // The place's size once the picture's own is known: a side left open
        // follows its shape.
        void CloseOpenSides(Place& place, int ownWidth, int ownHeight) {
            if (place.width > 0 && place.height > 0) return;
            const ImageFitMode fit = place.fit;
            place.fit = ImageFitMode::Fill;
            const Size2Di size = SizeFor(ownWidth, ownHeight, place);
            place = Place{size.width, size.height, fit};
        }

        // Straight RGBA pixels - what every rasterizer hands back - cropped
        // and scaled to the place.
        std::shared_ptr<UCPixmap> PixmapFor(const UCRasterLayer& layer, Place place) {
            if (!layer.IsValid()) return nullptr;
            const auto image = UCImage::FromRgba(layer.Row(0), layer.GetWidth(), layer.GetHeight());
            if (!image) return nullptr;
            CloseOpenSides(place, layer.GetWidth(), layer.GetHeight());
            return image->CreatePixmap(place.width, place.height, place.fit, 1.0f);
        }

        bool ShowsNothing(UCPixmap& pixmap) {
            const uint32_t* pixels = pixmap.GetPixelData();
            if (!pixels) return true;
            const size_t count = static_cast<size_t>(pixmap.GetRawWidth()) * pixmap.GetRawHeight();
            return std::all_of(pixels, pixels + count, [](uint32_t pixel) { return (pixel >> 24) == 0; });
        }

        bool StartsAsPdf(const std::string& path) {
            std::ifstream in(PathFromUtf8(path), std::ios::binary);
            char head[1024] = {};
            in.read(head, sizeof(head));
            return std::string(head, static_cast<size_t>(std::max<std::streamsize>(0, in.gcount()))).find("%PDF-") !=
                   std::string::npos;
        }

        // ----- a bitmap -----
        std::shared_ptr<UCPixmap> PixmapOfImage(const std::shared_ptr<UCImage>& image, Place place, std::string& why) {
            if (!image || !image->IsValid()) {
                if (image && why.empty()) why = image->errorMessage;
                return nullptr;
            }
            CloseOpenSides(place, image->GetWidth(), image->GetHeight());
            auto pixmap = image->CreatePixmap(place.width, place.height, place.fit, 1.0f);
            if (!pixmap && why.empty()) why = image->errorMessage;
            return pixmap;
        }

        // ----- a layered picture -----
        std::shared_ptr<UCPixmap> LayeredPicture(const std::string& path, const Place& place, std::string& why) {
            const auto lock = LockVectorDrawing();   // a text layer is drawn with the same fonts
            UCRasterDocument document;
            if (!document.LoadFromFile(path, why)) return nullptr;
            const auto flat = document.Flatten();
            return flat ? PixmapFor(*flat, place) : nullptr;
        }

        // ----- a drawing -----
        std::shared_ptr<UCPixmap> PixmapOfDocument(const std::shared_ptr<VectorStorage::VectorDocument>& document,
                                                   Place place, std::string& why) {
            if (!document) return nullptr;
            Rect2Dd page = document->ViewBox;
            if (!(page.width > 0) || !(page.height > 0)) {
                // A CAD drawing has no page: it is as large as what is in it,
                // where one speck forgotten far outside leaves the plans in a
                // corner of an empty sheet. Then the page is where they are.
                page = Rect2Dd(0, 0, document->Size.width, document->Size.height);
                const Rect2Dd all = document->GetBoundingBox(), drawing = VectorStorage::ContentBounds(*document);
                if (drawing.width > 0 && drawing.height > 0 &&
                    drawing.width * drawing.height < 0.9 * all.width * all.height) {
                    const double margin = 0.02 * std::max(drawing.width, drawing.height);
                    page = Rect2Dd(drawing.x - margin, drawing.y - margin, drawing.width + 2 * margin,
                                   drawing.height + 2 * margin);
                    document->ViewBox = page;
                }
            }
            VectorRasterOptions options;
            options.maxPixels = static_cast<size_t>(kMaxPixels) * 2;
            if (place.fit == ImageFitMode::Cover && place.width > 0 && place.height > 0 &&
                page.width > 0 && page.height > 0) {
                // Only the part of the page the place shows is drawn, at
                // exactly its size, however different the two shapes are.
                const double scale = std::max(place.width / page.width, place.height / page.height);
                const double w = place.width / scale, h = place.height / scale;
                document->ViewBox = Rect2Dd(page.x + (page.width - w) / 2, page.y + (page.height - h) / 2, w, h);
                options.width = place.width;
                options.height = place.height;
            } else {
                const Size2Di size = SizeFor(page.width, page.height, place);
                options.width = size.width;
                options.height = size.height;
            }
            const auto layer = RasterizeVectorDocument(*document, options, why);
            return layer ? PixmapFor(*layer, Place{layer->GetWidth(), layer->GetHeight(), ImageFitMode::Fill}) : nullptr;
        }

        std::shared_ptr<UCPixmap> PixmapOfVectorFile(const std::string& path, const Place& place, std::string& why) {
            if (!IsVectorGraphicsPath(path)) return nullptr;
            const VectorSourceInfo info = InspectVectorFile(path);
            if (!info.ok) {
                why = info.error;
                return nullptr;
            }
            const Size2Di size = SizeFor(info.naturalWidth, info.naturalHeight, place);
            VectorRasterOptions options;
            options.width = size.width;
            options.height = size.height;
            const auto layer = RasterizeVectorFile(path, options, why);
            return layer ? PixmapFor(*layer, place) : nullptr;
        }

        std::shared_ptr<UCPixmap> PixmapOfPdfPage(const std::string& path, const Place& place) {
            if (!CanRenderFileThumbnail("pdf")) return nullptr;
            FileThumbnailRequest request;
            request.width = place.width > 0 ? place.width : place.height;
            request.height = place.height > 0 ? place.height : place.width;
            request.fit = place.fit;
            if (request.width <= 0) request.width = request.height = 1024;
            return RenderFileThumbnailAs(path, "pdf", request);
        }

        std::shared_ptr<UCPixmap> DrawingPicture(const std::string& path, const std::string& ext, const Place& place,
                                                 std::string& why) {
            // The first way that draws something: a reader can take a file
            // and find nothing in it, where another one does.
            std::shared_ptr<UCPixmap> pixmap;
            const auto drawn = [&pixmap](std::shared_ptr<UCPixmap> made) {
                if (!made || !made->IsValid() || ShowsNothing(*made)) return false;
                pixmap = std::move(made);
                return true;
            };
            if (IsSvg(ext)) {
                // UCImage draws an SVG at any size - but not stretched where
                // it has no librsvg, which the document below does.
                auto made = PixmapOfImage(UCImage::GetFresh(path), place, why);
                const bool asAsked = place.fit != ImageFitMode::Fill || place.width <= 0 || place.height <= 0 ||
                                     (made && made->GetRawWidth() == place.width &&
                                      made->GetRawHeight() == place.height);
                if (asAsked && drawn(std::move(made))) return pixmap;
            }
            const auto lock = LockVectorDrawing();
            // An Illustrator file is mostly a PDF under another name: a PDF
            // reader shows it whole, where the drawing's reader takes the
            // parts it can edit.
            const bool pdf = (ext == "pdf" || ext == "ai") && StartsAsPdf(path);
            if (pdf && (drawn(PixmapOfVectorFile(path, place, why)) || drawn(PixmapOfPdfPage(path, place)))) return pixmap;
            // The document before libvips' PostScript delegate, which draws
            // at one fixed size.
            if (CanPreviewVectorExtension(path) && drawn(PixmapOfDocument(LoadVectorPreviewDocument(path), place, why))) {
                return pixmap;
            }
            if (!pdf && drawn(PixmapOfVectorFile(path, place, why))) return pixmap;
            if (CanImportVectorExtension(path) &&
                drawn(PixmapOfDocument(ImportVectorDocument(path, [](const std::string&) {}), place, why))) {
                return pixmap;
            }
            // Nothing in this build draws it: the small preview it carries.
            const std::vector<uint8_t> preview = ExtractEmbeddedPreviewBytes(path);
            if (!preview.empty() && drawn(PixmapOfImage(UCImage::LoadFromMemory(preview), place, why))) return pixmap;
            return nullptr;
        }

        // ----- a 3D model -----
        // Two by two pixels into one. They are premultiplied, so averaging
        // the four channels alike is right at an edge, too.
        std::shared_ptr<UCPixmap> Halved(UCPixmap& large) {
            const int w = large.GetRawWidth() / 2, h = large.GetRawHeight() / 2, across = large.GetRawWidth();
            auto half = std::make_shared<UCPixmap>(w, h);
            const uint32_t* from = large.GetPixelData();
            uint32_t* to = half->GetPixelData();
            if (!from || !to) return nullptr;
            for (int y = 0; y < h; ++y) {
                const uint32_t* top = from + static_cast<size_t>(2 * y) * across;
                const uint32_t* bottom = top + across;
                for (int x = 0; x < w; ++x) {
                    uint32_t pixel = 0;
                    for (int shift = 0; shift < 32; shift += 8) {
                        const uint32_t sum = ((top[2 * x] >> shift) & 0xFF) + ((top[2 * x + 1] >> shift) & 0xFF) +
                                             ((bottom[2 * x] >> shift) & 0xFF) + ((bottom[2 * x + 1] >> shift) & 0xFF);
                        pixel |= ((sum + 2) / 4) << shift;
                    }
                    *to++ = pixel;
                }
            }
            half->MarkDirty();
            half->Flush();
            return half;
        }

        std::shared_ptr<UCPixmap> ModelPicture(const std::string& path, const Place& place, std::string& why) {
            Mesh3D mesh;
            if (!LoadModelPreviewMesh(path, mesh)) {
                why = TrF("Could not read any geometry from {0}", path);
                return nullptr;
            }
            if (mesh.TriangleCount() > kModelPreviewTriangleCap) {
                why = TrN("The model has {n} triangle, more than this renderer draws",
                          "The model has {n} triangles, more than this renderer draws",
                          static_cast<long long>(mesh.TriangleCount()));
                return nullptr;
            }
            // A model has no size of its own and no edge to cut off: it is
            // seen whole in the place, whatever the fit.
            const ModelRasterOptions usual;
            const int w = place.width > 0 ? place.width : place.height > 0 ? place.height * 4 / 3 : usual.width;
            const int h = place.height > 0 ? place.height : place.width > 0 ? place.width * 3 / 4 : usual.height;
            const bool smooth = static_cast<double>(w) * h <= kMaxSmoothedPixels;
            auto pixmap = RenderMeshFramed(mesh, smooth ? 2 * w : w, smooth ? 2 * h : h);
            if (!pixmap) {
                why = Tr("The model holds no drawable geometry");
                return nullptr;
            }
            return smooth ? Halved(*pixmap) : pixmap;
        }

        // ----- what every kind goes through -----
        // `color` under the picture. An opaque one gives an opaque pixmap,
        // which is drawn as a copy instead of being blended.
        std::shared_ptr<UCPixmap> Over(UCPixmap& picture, const Color& color) {
            const int w = picture.GetRawWidth(), h = picture.GetRawHeight();
            auto out = std::make_shared<UCPixmap>(w, h, color.a == 255);
            const uint32_t* from = picture.GetPixelData();
            uint32_t* to = out->GetPixelData();
            if (!from || !to) return nullptr;
            const uint32_t under[4] = {(color.b * color.a + 127u) / 255u, (color.g * color.a + 127u) / 255u,
                                       (color.r * color.a + 127u) / 255u, color.a};
            const size_t count = static_cast<size_t>(w) * h;
            for (size_t i = 0; i < count; ++i) {
                const uint32_t open = 255u - (from[i] >> 24);
                if (open == 0) {
                    to[i] = from[i];
                    continue;
                }
                uint32_t pixel = 0;
                for (int channel = 0; channel < 4; ++channel) {
                    const uint32_t sum = ((from[i] >> (8 * channel)) & 0xFF) + (under[channel] * open + 127u) / 255u;
                    pixel |= std::min(255u, sum) << (8 * channel);
                }
                to[i] = pixel;
            }
            out->MarkDirty();
            out->Flush();
            return out;
        }

        // A picture made here is kept on disk like a thumbnail: a model of a
        // million triangles is read once, not at every start. Its key's fit
        // is none a thumbnail has, whose drawing differs.
        ThumbnailDiskCache::Request KeptAs(const std::string& path, const Place& place) {
            ThumbnailDiskCache::Request request;
            request.sourcePath = path;
            request.width = place.width;
            request.height = place.height;
            request.fit = 0x100 + static_cast<int>(place.fit);
            return request;
        }

        bool OneOfTypes(const std::vector<std::string>& types, const std::string& ext) {
            return std::find(types.begin(), types.end(), ext) != types.end();
        }

        // Every type LoadPicture reads, by its kind.
        std::vector<std::string> PictureTypes(std::initializer_list<MediaFormatCategory> kinds) {
            std::vector<std::string> candidates;
            const auto add = [&candidates](const std::vector<std::string>& types) {
                for (const std::string& type : types) {
                    const std::string ext = PictureTypeOf(type);
                    if (!ext.empty() && !OneOfTypes(candidates, ext)) candidates.push_back(ext);
                }
            };
            for (const MediaFormatCategory kind : kinds) {
                add(UltraCanvasSupportedFormats::GetLoadExtensions(kind));
                if (kind == MediaFormatCategory::Vector) {
                    add(GetVectorRasterExtensions());
                    add(ImportableVectorExtensions());
                } else if (kind == MediaFormatCategory::Model3D) {
                    add(GetModelRasterExtensions());
                }
            }
            std::vector<std::string> out;
            for (const std::string& ext : candidates) {
                const auto kind = UltraCanvasFileLoader::GetPictureCategory(ext);
                if (kind && std::find(kinds.begin(), kinds.end(), *kind) != kinds.end()) out.push_back(ext);
            }
            return out;
        }
    } // namespace

    std::optional<MediaFormatCategory> UltraCanvasFileLoader::GetPictureCategory(const std::string& extensionOrPath) {
        const std::string ext = PictureTypeOf(extensionOrPath);
        if (ext.empty()) return std::nullopt;
        if (UCRasterDocument::IsProjectFile("picture." + ext)) {
            // A .ucd is a container of many contents; only an image is a
            // picture here.
            std::error_code ec;
            if (ext == "ucd" && std::filesystem::is_regular_file(PathFromUtf8(extensionOrPath), ec)) {
                UCD::Header header;
                std::vector<uint8_t> thumbnail;
                std::string error;
                UCD::ReadHeaderAndThumbnail(extensionOrPath, header, thumbnail, error);
                if (header.descriptor != "UCBitmap") return std::nullopt;
            }
            return MediaFormatCategory::LayeredImage;
        }
        if (IsModelGraphicsPath("picture." + ext)) return MediaFormatCategory::Model3D;
        if (IsSvg(ext) || IsVectorGraphicsPath("picture." + ext) || CanImportVectorExtension(extensionOrPath) ||
            FormatCarriesEmbeddedPreview(ext)) {
            return MediaFormatCategory::Vector;
        }
        if (UltraCanvasSupportedFormats::CanImagePipelineLoad(ext)) return MediaFormatCategory::Bitmap;
        return std::nullopt;
    }

    bool UltraCanvasFileLoader::CanLoadPicture(const std::string& extensionOrPath) {
        return GetPictureCategory(extensionOrPath).has_value();
    }

    std::vector<std::string> UltraCanvasFileLoader::GetPictureLoadExtensions() {
        return PictureTypes({MediaFormatCategory::Bitmap, MediaFormatCategory::LayeredImage,
                             MediaFormatCategory::Vector, MediaFormatCategory::Model3D});
    }

    void UltraCanvasFileLoader::AddPictureLoadTypes(FileDialogOptions& opts) {
        const std::vector<std::string> pictures =
            PictureTypes({MediaFormatCategory::Bitmap, MediaFormatCategory::LayeredImage});
        const std::vector<std::string> drawings = PictureTypes({MediaFormatCategory::Vector});
        const std::vector<std::string> models = PictureTypes({MediaFormatCategory::Model3D});
        std::vector<std::string> all = pictures;
        all.insert(all.end(), drawings.begin(), drawings.end());
        all.insert(all.end(), models.begin(), models.end());
        if (all.empty()) return;
        opts.AddFilter(Tr("Pictures, drawings and 3D models"), all);
        if (!pictures.empty()) opts.AddFilter(Tr("Pictures"), pictures);
        if (!drawings.empty()) opts.AddFilter(Tr("Drawings"), drawings);
        if (!models.empty()) opts.AddFilter(Tr("3D models"), models);
    }

    std::shared_ptr<UCPixmap> UltraCanvasFileLoader::LoadPicture(const std::string& path,
                                                                 const FilePictureRequest& request,
                                                                 std::string& outError) {
        outError.clear();
        std::error_code ec;
        if (!std::filesystem::is_regular_file(PathFromUtf8(path), ec)) {
            outError = TrF("Could not read {0}", path);
            return nullptr;
        }
        const float scale = request.scale > 0.0f ? request.scale : 1.0f;
        const auto pixels = [scale](int logical) {
            return logical > 0 ? std::max(1, static_cast<int>(std::lround(logical * scale))) : 0;
        };
        const Place place{pixels(request.width), pixels(request.height), request.fit};

        const auto kind = GetPictureCategory(path);
        // A bitmap is decoded in a moment, and UCImage's own reading of it
        // is as good as a copy on disk.
        const bool keep = kind && *kind != MediaFormatCategory::Bitmap && place.width > 0 && place.height > 0 &&
                          ThumbnailDiskCache::IsEnabled();
        ThumbnailDiskCache::Request kept;
        ThumbnailDiskCache::SourceStamp madeFrom;
        std::shared_ptr<UCPixmap> pixmap;
        if (keep) {
            kept = KeptAs(path, place);
            madeFrom = ThumbnailDiskCache::StampSource(path);
            const std::vector<uint8_t> blob = ThumbnailDiskCache::Load(kept);
            if (!blob.empty()) pixmap = QoiDecompressPixmap(blob);
        }
        if (!pixmap) {
            std::string why;
            try {
                switch (kind.value_or(MediaFormatCategory::Bitmap)) {
                    case MediaFormatCategory::LayeredImage: pixmap = LayeredPicture(path, place, why); break;
                    case MediaFormatCategory::Vector:
                        pixmap = DrawingPicture(path, PictureTypeOf(path), place, why);
                        break;
                    case MediaFormatCategory::Model3D: pixmap = ModelPicture(path, place, why); break;
                    default:
                        // Also a file whose name says nothing: its content does
                        pixmap = PixmapOfImage(UCImage::GetFresh(path), place, why);
                        break;
                }
            } catch (const std::exception& e) {
                pixmap = nullptr;
                why = e.what();
            }
            if (!pixmap || !pixmap->IsValid()) {
                outError = why.empty() ? Tr("The picture could not be read.") : TrF("The picture could not be read: {0}", why);
                return nullptr;
            }
            if (keep && madeFrom.valid) {
                const std::vector<uint8_t> blob = QoiCompressPixmap(*pixmap);
                if (!blob.empty()) ThumbnailDiskCache::Store(kept, blob, madeFrom);
            }
        }
        if (request.background.a > 0 && !pixmap->IsOpaque()) {
            if (auto painted = Over(*pixmap, request.background)) pixmap = painted;
        }
        if (scale != 1.0f) pixmap->SetDeviceScale(scale);
        return pixmap;
    }

} // namespace UltraCanvas
