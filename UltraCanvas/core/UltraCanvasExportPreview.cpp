// core/UltraCanvasExportPreview.cpp
// The export preview: writes the picture with the image writer, reads the file
// back, and shows a part of it enlarged beside a map of the whole. See the header.
//
// One change of the settings is one Job. Its thread makes the map, then the
// part shown (a piece of the picture, cut on the codecs' block grid so it is
// coded as it is in the whole), then the whole file. Moving to a part that is
// not there yet adds a thread for that piece. A new Job cancels the one before
// it: an encoder cannot be stopped, but its result is dropped and nothing more
// of that Job starts. Each stage is taken in turn, so a slider dragged through
// ten values never has ten encoders running.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasExportPreview.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace UltraCanvas {

    namespace {
        // Between the map and the enlarged part, and between the map and the
        // zoom list under it.
        constexpr double kGap = 12.0;
        constexpr double kRowGap = 8.0;
        // The least the map gets of the width: the square beside it is no
        // larger than leaves it that.
        constexpr double kMapShare = 1.0 / 3.0;
        // A press this far beside the map still takes the frame along.
        constexpr double kMapSlack = 6.0;
        // How long the controls rest before a preview is made.
        constexpr unsigned kSettleMs = 160;
        // Pieces are cut on this grid - a multiple of every codec's block
        // (JPEG 16, WebP 16, AV1 and HEVC 64) - and reach this far past the
        // part shown, so a small move needs no new one.
        constexpr int kGrid = 64;
        constexpr int kMargin = 48;
        // Past this many pixels there is no preview: the picture and its
        // export together would take a gigabyte.
        constexpr long long kMaxPixels = 100LL * 1000 * 1000;
        // The whole file is written only when that is worked out - from how
        // long the piece took - to take no longer than this.
        constexpr double kMaxWholeSeconds = 5.0;
        // A palette is chosen from the whole picture, so a piece would show
        // other colours than the file: up to this size only the whole is made.
        constexpr long long kPaletteWholePixels = 12LL * 1000 * 1000;

        std::string LowerExtension(const std::string& extensionOrPath) {
            const size_t slash = extensionOrPath.find_last_of("/\\");
            std::string ext = slash == std::string::npos ? extensionOrPath : extensionOrPath.substr(slash + 1);
            const size_t dot = ext.find_last_of('.');
            if (dot != std::string::npos) ext = ext.substr(dot + 1);
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return ext;
        }

        // The threads making previews. Joined before the image library shuts
        // down (FinishBackgroundWork); what none of that reached is left to
        // the static destructor, where a join could deadlock under Windows'
        // loader lock: detached, it ends with the process.
        class BackgroundThreads {
        public:
            ~BackgroundThreads() {
                for (Entry& e : entries) if (e.thread.joinable()) e.thread.detach();
            }
            // False when no thread could be started.
            bool Start(std::function<void()> work) {
                std::lock_guard<std::mutex> lock(mutex);
                for (auto it = entries.begin(); it != entries.end();) {
                    if (it->done->load()) { it->thread.join(); it = entries.erase(it); }
                    else ++it;
                }
                auto done = std::make_shared<std::atomic<bool>>(false);
                try {
                    entries.push_back({std::thread([work = std::move(work), done]() {
                        work();
                        done->store(true);
                    }), done});
                } catch (const std::system_error&) {
                    return false;
                }
                return true;
            }
            void Finish() {
                closing.store(true);
                std::vector<Entry> waiting;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    waiting.swap(entries);
                }
                for (Entry& e : waiting) if (e.thread.joinable()) e.thread.join();
                closing.store(false);
            }
            // Finish() is waiting: start nothing long.
            bool Closing() const { return closing.load(); }

        private:
            struct Entry {
                std::thread thread;
                std::shared_ptr<std::atomic<bool>> done;
            };
            std::mutex mutex;
            std::vector<Entry> entries;
            std::atomic<bool> closing{false};
        };

        BackgroundThreads& Threads() {
            static BackgroundThreads threads;
            return threads;
        }

        // One stage of its kind at a time, over all the element's jobs.
        struct Turns {
            std::mutex piece;
            std::mutex whole;
        };

        // The element, as a thread's posted result finds it: `owner` is only
        // read and cleared on the UI thread.
        struct Link {
            UltraCanvasExportPreview* owner = nullptr;
        };

        struct Job {
            std::atomic<bool> cancelled{false};
            // The newest piece asked for: an older one that is still waiting
            // its turn is not made.
            std::atomic<int> pieceWanted{0};
            std::shared_ptr<const FileSavePixels> source;
            UCImageSave::ImageExportOptions options;   // without a target size
            std::string extension;
            int width = 0;    // the exported picture
            int height = 0;
            Size2Di mapSize;  // the map's picture, in screen pixels
            // No part was chosen at this size yet: the thread finds the one
            // worth looking at.
            bool chooseArea = false;
            Rect2Dd area;     // the part shown when the job started
            bool wholeOnly = false;
        };

        struct Exported {
            std::shared_ptr<UCPixmap> pixmap;
            Rect2Di area;
            uint64_t bytes = 0;
            std::shared_ptr<UCPixmap> map;   // the whole file, small
        };

#ifdef HAS_LIBVIPS
        std::string TemporaryName(const std::string& extension) {
            static std::atomic<unsigned> counter{0};
            const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
            return PathToUtf8(std::filesystem::temp_directory_path() /
                              PathFromUtf8("ultracanvas-preview-" + std::to_string(stamp) + "-" +
                                           std::to_string(counter.fetch_add(1)) + "." + extension));
        }

        // Writes `image` as the user's file will be written and reads it
        // back as a viewer would. Empty pixmap: it could not be done.
        Exported WriteAndRead(const vips::VImage& image, const Job& job, const Size2Di& mapSize) {
            Exported out;
            const std::string path = TemporaryName(job.extension);
            std::string error = ExportVImage(image, path, job.options);
            if (error.empty()) {
                std::error_code ec;
                const auto bytes = std::filesystem::file_size(PathFromUtf8(path), ec);
                if (!ec) out.bytes = static_cast<uint64_t>(bytes);
                auto written = UCImageRaster::Load(path);
                if (written && written->errorMessage.empty() && written->GetWidth() > 0) {
                    out.pixmap = written->CreatePixmap(written->GetWidth(), written->GetHeight(), ImageFitMode::Fill);
                    if (out.pixmap && mapSize.width > 0)
                        out.map = written->CreatePixmap(mapSize.width, mapSize.height, ImageFitMode::Fill);
                }
                if (!out.pixmap && written) error = written->errorMessage;
            }
            if (!error.empty())
                debugOutput << "UltraCanvasExportPreview: no preview of ." << job.extension << ": " << error << std::endl;
            // The decoder's hold on the file goes first, or Windows keeps it.
            UCImageRaster::ReleaseCachedFiles();
            std::error_code ignored;
            std::filesystem::remove(PathFromUtf8(path), ignored);
            return out;
        }

        // The picture at the size it is exported at, not computed yet: a
        // piece cut from it computes that piece alone.
        vips::VImage PictureAtExportSize(const Job& job) {
            const FileSavePixels& p = *job.source;
            vips::VImage image = vips::VImage::new_from_memory(
                    const_cast<uint8_t*>(p.rgba.data()), p.rgba.size(), p.width, p.height, 4, VIPS_FORMAT_UCHAR)
                    .copy(vips::VImage::option()->set("interpretation", VIPS_INTERPRETATION_sRGB));
            // As ExportVImage does it.
            if (p.width != job.width || p.height != job.height)
                image = image.resize(static_cast<double>(job.width) / p.width,
                                     vips::VImage::option()->set("vscale", static_cast<double>(job.height) / p.height));
            // ... and as UCRasterDocument::SaveToFile does it for these.
            if (job.extension == "bmp" || job.extension == "ppm" || job.extension == "pgm")
                image = image.flatten(vips::VImage::option()->set("background", std::vector<double>{255, 255, 255}));
            return image;
        }

        // The grid-aligned piece around `shown`.
        Rect2Di PieceAround(const Rect2Dd& shown, int width, int height) {
            auto down = [](double v) { return static_cast<int>(std::floor((v - kMargin) / kGrid)) * kGrid; };
            auto up = [](double v) { return static_cast<int>(std::ceil((v + kMargin) / kGrid)) * kGrid; };
            const int x0 = std::clamp(down(shown.x), 0, std::max(0, width - 1));
            const int y0 = std::clamp(down(shown.y), 0, std::max(0, height - 1));
            const int x1 = std::clamp(up(shown.x + shown.width), x0 + 1, width);
            const int y1 = std::clamp(up(shown.y + shown.height), y0 + 1, height);
            return Rect2Di(x0, y0, x1 - x0, y1 - y0);
        }
#endif // HAS_LIBVIPS

        // Where there is most to see: the centre, in the exported picture, of
        // the part with the most detail - a page of a drawing is mostly empty
        // paper, and its middle would show a white preview. Between equals,
        // the one nearer the middle.
        Point2Dd MostDetailed(const UCPixmap& map, const Size2Di& picture, const Size2Dd& part) {
            const int w = map.GetWidth(), h = map.GetHeight();
            const Point2Dd middle(picture.width / 2.0, picture.height / 2.0);
            if (w < 4 || h < 4) return middle;
            std::vector<double> sums(static_cast<size_t>(w + 1) * (h + 1), 0.0);
            auto differ = [](uint32_t a, uint32_t b) {
                int most = 0;
                for (int shift = 0; shift < 32; shift += 8)
                    most = std::max(most, std::abs(static_cast<int>((a >> shift) & 0xFF) -
                                                   static_cast<int>((b >> shift) & 0xFF)));
                // One hard edge counts no more than a texture.
                return static_cast<double>(std::min(most, 64));
            };
            for (int y = 0; y < h; ++y) {
                double row = 0.0;
                for (int x = 0; x < w; ++x) {
                    const uint32_t here = map.GetPixel(x, y);
                    if (x + 1 < w) row += differ(here, map.GetPixel(x + 1, y));
                    if (y + 1 < h) row += differ(here, map.GetPixel(x, y + 1));
                    sums[static_cast<size_t>(y + 1) * (w + 1) + x + 1] =
                            sums[static_cast<size_t>(y) * (w + 1) + x + 1] + row;
                }
            }
            const int boxW = std::clamp(static_cast<int>(std::lround(part.width * w / picture.width)), 1, w);
            const int boxH = std::clamp(static_cast<int>(std::lround(part.height * h / picture.height)), 1, h);
            // How much there is to see in the box whose corner is (x, y).
            auto detail = [&](int x, int y, int bw, int bh) {
                auto sum = [&](int sx, int sy) { return sums[static_cast<size_t>(sy) * (w + 1) + sx]; };
                return sum(x + bw, y + bh) - sum(x, y + bh) - sum(x + bw, y) + sum(x, y);
            };
            double best = 0.0;
            int bestX = 0, bestY = 0;
            for (int y = 0; y + boxH <= h; ++y) {
                for (int x = 0; x + boxW <= w; ++x) {
                    const double off = std::hypot((x + boxW / 2.0 - w / 2.0) / w, (y + boxH / 2.0 - h / 2.0) / h);
                    const double score = detail(x, y, boxW, boxH) * (1.0 - 0.3 * off);
                    if (score > best) {
                        best = score;
                        bestX = x;
                        bestY = y;
                    }
                }
            }
            if (best <= 0.0) return middle;
            // What was found, in the middle of the view: the pull towards the
            // picture's middle leaves a word on a page at the view's edge.
            const double found = detail(bestX, bestY, boxW, boxH);
            double sumX = 0.0, sumY = 0.0;
            for (int x = 0; x < boxW; ++x) sumX += (x + 0.5) * detail(bestX + x, bestY, 1, boxH);
            for (int y = 0; y < boxH; ++y) sumY += (y + 0.5) * detail(bestX, bestY + y, boxW, 1);
            const int x = std::clamp(bestX + static_cast<int>(std::lround(sumX / found - boxW / 2.0)), 0, w - boxW);
            const int y = std::clamp(bestY + static_cast<int>(std::lround(sumY / found - boxH / 2.0)), 0, h - boxH);
            // Not where that would lose some of it again.
            if (detail(x, y, boxW, boxH) >= 0.9 * found) {
                bestX = x;
                bestY = y;
            }
            return Point2Dd((bestX + boxW / 2.0) * picture.width / w, (bestY + boxH / 2.0) * picture.height / h);
        }

        Rect2Dd Meet(const Rect2Dd& a, const Rect2Dd& b) {
            const double x0 = std::max(a.x, b.x), y0 = std::max(a.y, b.y);
            const double x1 = std::min(a.x + a.width, b.x + b.width), y1 = std::min(a.y + a.height, b.y + b.height);
            return Rect2Dd(x0, y0, std::max(0.0, x1 - x0), std::max(0.0, y1 - y0));
        }

        // The ground seen through a transparent picture; `origin` is the
        // picture's corner, so the squares move with it.
        void DrawCheckers(IRenderContext* ctx, const Rect2Dd& r, const Point2Dd& origin) {
            if (r.width <= 0 || r.height <= 0) return;
            constexpr double kCell = 8.0;
            ctx->SetFillPaint(Color(255, 255, 255, 255));
            ctx->FillRectangle(r);
            ctx->SetFillPaint(Color(214, 214, 214, 255));
            const int r0 = static_cast<int>(std::floor((r.y - origin.y) / kCell));
            const int c0 = static_cast<int>(std::floor((r.x - origin.x) / kCell));
            for (int row = r0; origin.y + row * kCell < r.y + r.height; ++row)
                for (int col = c0; origin.x + col * kCell < r.x + r.width; ++col) {
                    if (((row + col) & 1) == 0) continue;
                    const Rect2Dd cell = Meet(Rect2Dd(origin.x + col * kCell, origin.y + row * kCell, kCell, kCell), r);
                    if (cell.width > 0 && cell.height > 0) ctx->FillRectangle(cell);
                }
        }
    } // namespace

    struct UltraCanvasExportPreview::Impl {
        UltraCanvasExportPreview* self = nullptr;
        std::shared_ptr<Link> link = std::make_shared<Link>();
        std::shared_ptr<Turns> turns = std::make_shared<Turns>();

        FileSavePicture picture;
        std::shared_ptr<const FileSavePixels> pixels;   // as last handed over
        Size2Di pixelsAsked;                            // ... for this size
        FileSaveSettings settings;
        FileSaveImageSize size;

        std::shared_ptr<Job> job;
        TimerId timer = InvalidTimerId;
        bool settingsChanged = false;   // ... or only the part shown

        ExportPreviewState state = ExportPreviewState::Empty;
        uint64_t fileSize = 0;
        std::string message;

        int zoom = 2;
        std::shared_ptr<UltraCanvasContainer> zoomRow;   // "Zoom:" and the list
        std::shared_ptr<UltraCanvasLabel> zoomCaption;
        std::shared_ptr<UltraCanvasDropdown> zoomList;
        float rowHeight = 28.0f;
        Size2Di exportSize;
        Point2Dd center;
        bool centered = false;   // `center` was chosen by a person
        // The export size the part worth showing was looked for at, until a
        // person chooses: a change of quality or zoom stays where it is, a
        // new size is looked over again.
        Size2Di searched;

        std::shared_ptr<UCPixmap> map;
        std::shared_ptr<UCPixmap> shown;
        Rect2Di shownArea;

        bool dragging = false;
        bool draggingMap = false;
        Point2Dd dragLast;

        // Where everything is, in an element of w by h: the map at the top
        // left, the zoom list under it, the square on the right.
        struct Places {
            Rect2Dd square;
            Rect2Dd map;
            Rect2Dd row;
        };
        Places Place(double w, double h) const {
            Places p;
            const double side = std::max(1.0, std::floor(std::min(h, w - std::round(w * kMapShare) - kGap)));
            p.square = Rect2Dd(std::max(0.0, std::floor(w - side)), 0, side, side);
            const double column = std::max(1.0, p.square.x - kGap);
            const double high = std::max(1.0, h - rowHeight - kRowGap);
            p.map = Rect2Dd(0, 0, column, high);
            if (exportSize.width > 0 && exportSize.height > 0) {
                const double k = std::min(column / exportSize.width, high / exportSize.height);
                const double mapW = std::max(1.0, std::round(exportSize.width * k));
                p.map = Rect2Dd(std::floor((column - mapW) / 2), 0, mapW,
                                std::max(1.0, std::round(exportSize.height * k)));
            }
            p.row = Rect2Dd(0, p.map.height + kRowGap, column, rowHeight);
            return p;
        }
        static bool OnMap(const Rect2Dd& map, const Point2Dd& at) {
            return Rect2Dd(map.x - kMapSlack, map.y - kMapSlack, map.width + 2 * kMapSlack,
                           map.height + 2 * kMapSlack).Contains(at);
        }
        void PlaceRow(double w, double h) {
            if (w <= 0 || h <= 0) return;
            const Rect2Dd r = Place(w, h).row;
            self->PlaceChildAt(zoomRow, Rect2Df(static_cast<float>(r.x), static_cast<float>(r.y),
                                                static_cast<float>(r.width), static_cast<float>(r.height)));
        }

        Color ground{240, 240, 240, 255};
        Color line{200, 200, 200, 255};
        Color accent{0, 120, 215, 255};
        Color focus{0, 120, 215, 255};

        void StopTimer() {
            if (timer == InvalidTimerId) return;
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) app->StopTimer(timer);
            timer = InvalidTimerId;
        }

        void Schedule(bool forSettings) {
            settingsChanged = settingsChanged || forSettings;
            StopTimer();
            auto* app = UltraCanvasApplicationBase::GetCurrent();
            if (!app) return;
            timer = app->StartTimer(kSettleMs, false, [this](TimerId) {
                timer = InvalidTimerId;
                if (std::exchange(settingsChanged, false)) StartJob();
                else StartPiece();
            });
        }

        void SetState(ExportPreviewState now, const std::string& why = "") {
            state = now;
            message = why;
            self->RequestRedraw();
            if (self->onStateChanged) self->onStateChanged();
        }

        void Fail(const std::string& why) {
            shown.reset();
            fileSize = 0;
            SetState(ExportPreviewState::Failed, why);
        }

        // Runs `work` on the element on the UI thread, if it is still there
        // and still wants this job.
        static void Post(const std::shared_ptr<Link>& link, const std::shared_ptr<Job>& job,
                         std::function<void(Impl&)> work) {
            if (auto* app = UltraCanvasApplicationBase::GetCurrent())
                app->PostToUIThread([link, job, work = std::move(work)]() {
                    if (link->owner && !job->cancelled.load()) work(*link->owner->impl);
                });
        }

        // The part of the export a view of the element's size shows.
        Size2Dd AreaSize() const {
            const Rect2Dd z = self->GetZoomBounds();
            return Size2Dd(z.width / zoom, z.height / zoom);
        }

        Rect2Dd Area() const {
            const Size2Dd s = AreaSize();
            // Whole pixels, so an enlarged pixel is a sharp square. A picture
            // smaller than the view sits in its middle.
            auto place = [](double c, double length, int total) {
                if (total <= length) return std::round((total - length) / 2.0);
                return std::round(std::clamp(c - length / 2.0, 0.0, total - length));
            };
            return Rect2Dd(place(center.x, s.width, exportSize.width), place(center.y, s.height, exportSize.height),
                           s.width, s.height);
        }

        void SetExportSize(int w, int h) {
            if (exportSize.width == w && exportSize.height == h) return;
            // The same place of the picture, at its new size.
            if (exportSize.width > 0 && exportSize.height > 0)
                center = Point2Dd(center.x * w / exportSize.width, center.y * h / exportSize.height);
            else
                center = Point2Dd(w / 2.0, h / 2.0);
            exportSize = Size2Di(w, h);
            PlaceRow(self->GetWidth(), self->GetHeight());   // under a map of another height
        }

        // Whether the pixels at hand cover the part shown.
        bool Covered() const {
            if (!shown) return false;
            const Rect2Dd want = Meet(Area(), Rect2Dd(0, 0, exportSize.width, exportSize.height));
            return want.x >= shownArea.x && want.y >= shownArea.y &&
                   want.x + want.width <= shownArea.x + shownArea.width &&
                   want.y + want.height <= shownArea.y + shownArea.height;
        }

        // `at` as a centre that keeps the part inside the picture: moved on
        // from there, a part at the edge moves at once.
        Point2Dd Inside(const Point2Dd& at) const {
            const Size2Dd s = AreaSize();
            auto inside = [](double c, double length, int total) {
                return total <= length ? total / 2.0 : std::clamp(c, length / 2.0, total - length / 2.0);
            };
            return Point2Dd(inside(at.x, s.width, exportSize.width), inside(at.y, s.height, exportSize.height));
        }

        bool SeesAll() const {
            const Size2Dd s = AreaSize();
            return exportSize.width <= s.width && exportSize.height <= s.height;
        }

        void MoveTo(const Point2Dd& to) {
            const Rect2Dd before = Area();
            center = Inside(to);
            centered = true;
            Moved(before);
        }

        // After `center` or `zoom` changed: shows it, and has made what is
        // missing.
        void Moved(const Rect2Dd& before) {
            const Rect2Dd now = Area();
            if (now.x == before.x && now.y == before.y && now.width == before.width) return;
            self->RequestRedraw();
            if (!Covered() && state != ExportPreviewState::Failed && !settingsChanged) Schedule(false);
            if (self->onVisibleAreaChanged) self->onVisibleAreaChanged(now);
        }

        void TakePiece(const Exported& e, bool whole) {
            if (whole) {
                fileSize = e.bytes;
                // A format may write its own size (an icon).
                SetExportSize(e.pixmap->GetWidth(), e.pixmap->GetHeight());
                if (e.map) map = e.map;
            } else if (shown && shownArea.width == exportSize.width && shownArea.height == exportSize.height &&
                       fileSize > 0) {
                return;   // the whole file is here already
            }
            shown = e.pixmap;
            shownArea = e.area;
            self->RequestRedraw();
        }

        void StartJob();
        void StartPiece();
    };

    void UltraCanvasExportPreview::Impl::StartJob() {
        if (job) job->cancelled.store(true);
        job.reset();
        fileSize = 0;
#ifdef HAS_LIBVIPS
        if (!picture.HasSize() || !picture.pixels) return;
        auto next = std::make_shared<Job>();
        next->extension = LowerExtension(settings.format);
        if (!CanPreview(next->extension) ||
            !UltraCanvasFileLoader::GetImageExportOptions(next->extension, settings, next->options)) {
            Fail(Tr("There is no preview for this file type"));
            return;
        }
        next->width = size.IsOriginal() ? picture.width : size.width;
        next->height = size.IsOriginal() ? picture.height : size.height;
        if (static_cast<long long>(next->width) * next->height > kMaxPixels ||
            static_cast<long long>(picture.width) * picture.height > kMaxPixels) {
            Fail(Tr("The picture is too large for a preview"));
            return;
        }
        // A bitmap once, at its own size; a drawing again at every size.
        const int askW = picture.drawing ? next->width : picture.width;
        const int askH = picture.drawing ? next->height : picture.height;
        if (!pixels || pixelsAsked.width != askW || pixelsAsked.height != askH) {
            auto fresh = std::make_shared<FileSavePixels>();
            if (!picture.pixels(askW, askH, *fresh) || !fresh->IsValid()) {
                pixels.reset();
                Fail(Tr("The picture could not be read for a preview"));
                return;
            }
            pixels = fresh;
            pixelsAsked = Size2Di(askW, askH);
        }
        next->source = pixels;
        const bool sameSize = exportSize.width == next->width && exportSize.height == next->height;
        SetExportSize(next->width, next->height);
        // What is shown of another size would sit in the wrong place.
        if (!sameSize) shown.reset();

        const long long count = static_cast<long long>(next->width) * next->height;
        const bool palette = next->options.format == UCImageSaveFormat::GIF ||
                             (next->options.format == UCImageSaveFormat::PNG &&
                              next->options.png.colorDepth <= UCImageSave::ColorDepth::Indexed_8bit);
        next->wholeOnly = next->options.format == UCImageSaveFormat::ICO ||
                          (palette && count <= kPaletteWholePixels);
        next->area = Area();
        next->chooseArea = !centered && (searched.width != next->width || searched.height != next->height);
        const Rect2Dd box = self->GetMapBounds();
        // Twice the box, for a screen of twice the density, but never more
        // than the picture has.
        next->mapSize = Size2Di(std::clamp(static_cast<int>(std::lround(box.width * 2)), 1, next->width),
                                std::clamp(static_cast<int>(std::lround(box.height * 2)), 1, next->height));
        job = next;
        SetState(ExportPreviewState::Updating);

        const std::shared_ptr<Link> to = link;
        const std::shared_ptr<Turns> turn = turns;
        const bool started = Threads().Start([next, to, turn]() {
            auto stop = [&next]() { return next->cancelled.load() || Threads().Closing(); };
            auto fail = [&]() {
                Post(to, next, [](Impl& i) {
                    i.Fail(Tr("There is no preview for this file type"));
                });
            };
            try {
                double secondsPerPixel = 0.0;
                {
                    std::lock_guard<std::mutex> lock(turn->piece);
                    if (stop()) return;
                    vips::VImage image = PictureAtExportSize(*next);
                    auto map = CreatePixmapFromVImage(image.thumbnail_image(next->mapSize.width,
                            vips::VImage::option()->set("height", next->mapSize.height)
                                                  ->set("size", VIPS_SIZE_FORCE)));
                    Rect2Dd area = next->area;
                    const bool chosen = next->chooseArea && map;
                    Point2Dd at(area.x + area.width / 2, area.y + area.height / 2);
                    if (chosen) {
                        at = MostDetailed(*map, Size2Di(next->width, next->height), Size2Dd(area.width, area.height));
                        area.x = std::clamp(at.x - area.width / 2, 0.0, std::max(0.0, next->width - area.width));
                        area.y = std::clamp(at.y - area.height / 2, 0.0, std::max(0.0, next->height - area.height));
                    }
                    Post(to, next, [map, chosen, at](Impl& i) {
                        i.map = map;
                        if (chosen && !i.centered) {
                            const Rect2Dd before = i.Area();
                            i.center = at;
                            i.searched = i.exportSize;
                            i.Moved(before);
                        }
                        i.self->RequestRedraw();
                    });
                    const Rect2Di piece = PieceAround(area, next->width, next->height);
                    const double pieceShare = static_cast<double>(piece.width) * piece.height /
                                              (static_cast<double>(next->width) * next->height);
                    // A piece that is most of the picture saves nothing.
                    if (!next->wholeOnly && pieceShare < 0.6) {
                        const auto began = std::chrono::steady_clock::now();
                        Exported part = WriteAndRead(image.extract_area(piece.x, piece.y, piece.width, piece.height),
                                                     *next, Size2Di(0, 0));
                        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
                        if (!part.pixmap) { fail(); return; }
                        part.area = piece;
                        // Less what any file costs, however small.
                        secondsPerPixel = std::max(0.0, took - 0.02) / (static_cast<double>(piece.width) * piece.height);
                        Post(to, next, [part](Impl& i) { i.TakePiece(part, false); });
                    }
                }
                if (secondsPerPixel * next->width * next->height > kMaxWholeSeconds) {
                    Post(to, next, [](Impl& i) { i.SetState(ExportPreviewState::Ready); });
                    return;
                }
                std::lock_guard<std::mutex> lock(turn->whole);
                if (stop()) return;
                Exported whole = WriteAndRead(PictureAtExportSize(*next), *next, next->mapSize);
                if (!whole.pixmap) { fail(); return; }
                whole.area = Rect2Di(0, 0, whole.pixmap->GetWidth(), whole.pixmap->GetHeight());
                Post(to, next, [whole](Impl& i) {
                    i.TakePiece(whole, true);
                    i.SetState(ExportPreviewState::Ready);
                });
            } catch (const std::exception& e) {
                debugOutput << "UltraCanvasExportPreview: " << e.what() << std::endl;
                fail();
            }
        });
        if (!started) Fail(Tr("There is no preview for this file type"));
#else
        Fail(Tr("There is no preview for this file type"));
#endif
    }

    // Another part of the same export: written on its own, while the whole
    // file is still being made or was never going to be.
    void UltraCanvasExportPreview::Impl::StartPiece() {
#ifdef HAS_LIBVIPS
        if (!job || job->wholeOnly || Covered()) return;
        const std::shared_ptr<Job> current = job;
        const int number = current->pieceWanted.fetch_add(1) + 1;
        const Rect2Di piece = PieceAround(Area(), current->width, current->height);
        const std::shared_ptr<Link> to = link;
        const std::shared_ptr<Turns> turn = turns;
        Threads().Start([current, number, piece, to, turn]() {
            std::lock_guard<std::mutex> lock(turn->piece);
            if (current->cancelled.load() || Threads().Closing() || current->pieceWanted.load() != number) return;
            try {
                Exported part = WriteAndRead(PictureAtExportSize(*current)
                                                     .extract_area(piece.x, piece.y, piece.width, piece.height),
                                             *current, Size2Di(0, 0));
                if (!part.pixmap) return;
                part.area = piece;
                Post(to, current, [part](Impl& i) { i.TakePiece(part, false); });
            } catch (const std::exception& e) {
                debugOutput << "UltraCanvasExportPreview: " << e.what() << std::endl;
            }
        });
#endif
    }

    UltraCanvasExportPreview::UltraCanvasExportPreview(const std::string& identifier,
                                                       float x, float y, float w, float h)
        : UltraCanvasContainer(identifier, x, y, w, h), impl(std::make_unique<Impl>()) {
        impl->self = this;
        impl->link->owner = this;

        impl->zoomRow = CreateFormCellRow(identifier + "-zoom-row", 8.0f);
        impl->zoomCaption = std::make_shared<UltraCanvasLabel>(identifier + "-zoom-caption", 0, 0, 0, 0, Tr("Zoom") + ":");
        impl->zoomCaption->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
        impl->zoomCaption->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        impl->zoomList = std::make_shared<UltraCanvasDropdown>(identifier + "-zoom", 0, 0, 60, 28);
        impl->zoomList->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        for (int factor = 1; factor <= kMostZoom; ++factor)
            impl->zoomList->AddItem(std::to_string(factor) + "\u00D7", std::to_string(factor));
        impl->zoomList->SetSelectedIndex(impl->zoom - 1, false);
        impl->zoomList->SetAccessibleName(Tr("Zoom level"));
        impl->zoomList->SetTooltip(Tr("Zoom level"));
        impl->zoomList->onSelectionChanged = [this](int index, const DropdownItem&) {
            if (index >= 0) SetZoom(index + 1);
        };
        impl->zoomRow->AddChild(impl->zoomCaption);
        impl->zoomRow->AddChild(impl->zoomList);
        AddChild(impl->zoomRow);
        impl->PlaceRow(w, h);

        SetAccessibleName(Tr("Preview"));
        SetTooltip(Tr("Drag the frame in the small picture to choose the part shown enlarged"));
        ApplyThemeIfFollowing();
    }

    UltraCanvasExportPreview::~UltraCanvasExportPreview() {
        impl->link->owner = nullptr;
        if (impl->job) impl->job->cancelled.store(true);
        impl->StopTimer();
    }

    bool UltraCanvasExportPreview::CanPreview(const std::string& extensionOrPath) {
#ifdef HAS_LIBVIPS
        const std::string ext = LowerExtension(extensionOrPath);
        return UltraCanvasFileLoader::CanSaveImage(ext) && VipsCanDecode("." + ext);
#else
        (void)extensionOrPath;
        return false;
#endif
    }

    void UltraCanvasExportPreview::SetPicture(const FileSavePicture& picture) {
        if (impl->job) impl->job->cancelled.store(true);
        impl->job.reset();
        impl->picture = picture;
        impl->pixels.reset();
        impl->map.reset();
        impl->shown.reset();
        impl->centered = false;
        impl->searched = Size2Di(0, 0);
        impl->exportSize = Size2Di(0, 0);
        if (picture.HasSize()) impl->SetExportSize(picture.width, picture.height);
        if (!impl->settings.format.empty()) impl->Schedule(true);
        RequestRedraw();
    }

    void UltraCanvasExportPreview::ShowExport(const FileSaveSettings& settings, const FileSaveImageSize& size) {
        if (impl->state != ExportPreviewState::Empty && settings == impl->settings && size == impl->size) return;
        impl->settings = settings;
        impl->size = size;
        // Nothing more of the last settings: it would call itself ready.
        if (impl->job) impl->job->cancelled.store(true);
        impl->Schedule(true);
        if (impl->state != ExportPreviewState::Updating) {
            impl->fileSize = 0;
            impl->SetState(ExportPreviewState::Updating);
        }
    }

    ExportPreviewState UltraCanvasExportPreview::GetState() const { return impl->state; }
    uint64_t UltraCanvasExportPreview::GetFileSize() const { return impl->fileSize; }
    const std::string& UltraCanvasExportPreview::GetFailureText() const { return impl->message; }

    void UltraCanvasExportPreview::SetZoom(int factor) {
        factor = std::clamp(factor, 1, kMostZoom);
        impl->zoomList->SetSelectedIndex(factor - 1, false);
        if (factor == impl->zoom) return;
        const Rect2Dd before = impl->Area();
        const bool sawAll = impl->SeesAll();
        impl->zoom = factor;
        // The same middle, enlarged more or less. Where all of the picture
        // was in view there was none: the part worth looking at, then.
        if (sawAll && !impl->centered && impl->map && !impl->SeesAll())
            impl->center = MostDetailed(*impl->map, impl->exportSize, impl->AreaSize());
        impl->Moved(before);
    }
    int UltraCanvasExportPreview::GetZoom() const { return impl->zoom; }

    void UltraCanvasExportPreview::SetFontSize(float size) {
        impl->zoomCaption->SetFontSize(size);
        impl->zoomList->SetFontSize(size);
        impl->rowHeight = std::max(20.0f, std::round(size * 28.0f / 12.0f));
        impl->zoomList->SetElementSize(Size2Df(60, impl->rowHeight));
        impl->PlaceRow(GetWidth(), GetHeight());
    }

    Rect2Dd UltraCanvasExportPreview::GetVisibleArea() const { return impl->Area(); }
    void UltraCanvasExportPreview::SetVisibleAreaCenter(const Point2Dd& center) { impl->MoveTo(center); }

    std::shared_ptr<UCPixmap> UltraCanvasExportPreview::GetExportedPixels(Rect2Di* area) const {
        if (area) *area = impl->shownArea;
        return impl->shown;
    }

    Rect2Dd UltraCanvasExportPreview::GetZoomBounds() const { return impl->Place(GetWidth(), GetHeight()).square; }
    Rect2Dd UltraCanvasExportPreview::GetMapBounds() const { return impl->Place(GetWidth(), GetHeight()).map; }

    void UltraCanvasExportPreview::Arrange(const Rect2Df& finalRect, const CSSLayout::LayoutContext& ctx) {
        impl->PlaceRow(finalRect.width, finalRect.height);
        UltraCanvasContainer::Arrange(finalRect, ctx);
    }

    bool UltraCanvasExportPreview::ClaimsTouchDrag(const Point2Di& pressInWindow, int /*dx*/, int /*dy*/) const {
        const Point2Df origin = GetPositionInWindow();
        const Point2Dd at(pressInWindow.x - origin.x, pressInWindow.y - origin.y);
        return GetZoomBounds().Contains(at) || Impl::OnMap(GetMapBounds(), at);
    }

    void UltraCanvasExportPreview::FinishBackgroundWork() { Threads().Finish(); }

    void UltraCanvasExportPreview::ApplyTheme(const UltraCanvasTheme& theme) {
        impl->ground = theme.roles.well;
        impl->line = theme.roles.line;
        impl->accent = theme.roles.accent;
        impl->focus = theme.roles.focus;
        RequestRedraw();
    }

    void UltraCanvasExportPreview::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
        if (!ctx || GetWidth() <= 0 || GetHeight() <= 0) return;
        UltraCanvasContainer::Render(ctx, dirtyRect);   // the zoom list
        const Impl& i = *impl;
        const Rect2Dd zoomBounds = GetZoomBounds();
        const Rect2Dd mapBounds = GetMapBounds();
        const Rect2Dd area = i.Area();
        const bool smoothBefore = ctx->GetImageSmoothing();

        // ----- the part, enlarged -----
        ctx->PushState();
        ctx->ClipRect(zoomBounds);
        ctx->SetFillPaint(i.ground);
        ctx->FillRectangle(zoomBounds);
        if (i.exportSize.width > 0 && (i.map || i.shown)) {
            // The whole export at this zoom, most of it outside the view.
            const Rect2Dd all(zoomBounds.x - area.x * i.zoom, zoomBounds.y - area.y * i.zoom,
                              i.exportSize.width * i.zoom, i.exportSize.height * i.zoom);
            const Rect2Dd seen = Meet(all, zoomBounds);
            DrawCheckers(ctx, seen, Point2Dd(all.x, all.y));
            // Until the pixels are there, the map's, blurred: where it is
            // going, not what it will look like.
            if (!i.Covered() && i.map) {
                ctx->SetImageSmoothing(true);
                ctx->DrawPartOfPixmap(*i.map, Rect2Dd(0, 0, i.map->GetWidth(), i.map->GetHeight()), all);
            }
            if (i.shown) {
                const Rect2Dd have = Meet(Meet(area, Rect2Dd(0, 0, i.exportSize.width, i.exportSize.height)),
                                          Rect2Dd(i.shownArea.x, i.shownArea.y, i.shownArea.width, i.shownArea.height));
                if (have.width > 0 && have.height > 0) {
                    const Rect2Dd to(all.x + have.x * i.zoom, all.y + have.y * i.zoom,
                                     have.width * i.zoom, have.height * i.zoom);
                    // The export alone: nothing of the blurred map under it.
                    if (!i.Covered()) DrawCheckers(ctx, to, Point2Dd(all.x, all.y));
                    ctx->SetImageSmoothing(false);
                    ctx->DrawPartOfPixmap(*i.shown, Rect2Dd(have.x - i.shownArea.x, have.y - i.shownArea.y,
                                                            have.width, have.height), to);
                }
            }
        }
        ctx->PopState();
        ctx->SetStrokePaint(i.line);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawRectangle(Rect2Dd(zoomBounds.x + 0.5, zoomBounds.y + 0.5, zoomBounds.width - 1, zoomBounds.height - 1));

        // ----- the map, and the frame on it -----
        if (i.map) {
            DrawCheckers(ctx, mapBounds, Point2Dd(mapBounds.x, mapBounds.y));
            ctx->SetImageSmoothing(true);
            ctx->DrawPartOfPixmap(*i.map, Rect2Dd(0, 0, i.map->GetWidth(), i.map->GetHeight()), mapBounds);
            ctx->SetStrokePaint(i.line);
            ctx->DrawRectangle(Rect2Dd(mapBounds.x + 0.5, mapBounds.y + 0.5, mapBounds.width - 1, mapBounds.height - 1));

            const double kx = mapBounds.width / i.exportSize.width, ky = mapBounds.height / i.exportSize.height;
            Rect2Dd frame = Meet(Rect2Dd(mapBounds.x + area.x * kx, mapBounds.y + area.y * ky,
                                         area.width * kx, area.height * ky), mapBounds);
            // Of a very large picture the part is a speck: big enough to see
            // and to take hold of all the same.
            constexpr double kLeast = 8.0;
            if (frame.width < kLeast) { frame.x -= (kLeast - frame.width) / 2; frame.width = kLeast; }
            if (frame.height < kLeast) { frame.y -= (kLeast - frame.height) / 2; frame.height = kLeast; }
            // White round the accent: seen on any picture.
            ctx->SetStrokePaint(Color(255, 255, 255, 230));
            ctx->SetStrokeWidth(4.0);
            ctx->DrawRectangle(Rect2Dd(frame.x + 1, frame.y + 1, frame.width - 2, frame.height - 2));
            ctx->SetStrokePaint(i.accent);
            ctx->SetStrokeWidth(2.0);
            ctx->DrawRectangle(Rect2Dd(frame.x + 1, frame.y + 1, frame.width - 2, frame.height - 2));
        }
        ctx->SetImageSmoothing(smoothBefore);
        if (IsFocused()) {
            ctx->SetStrokePaint(i.focus);
            ctx->SetStrokeWidth(2.0);
            ctx->DrawRectangle(Rect2Dd(zoomBounds.x + 1, zoomBounds.y + 1, zoomBounds.width - 2, zoomBounds.height - 2));
        }
    }

    bool UltraCanvasExportPreview::OnEvent(const UCEvent& event) {
        if (!IsVisible() || IsDisabled()) return false;
        if (UltraCanvasUIElement::OnEvent(event)) return true;
        Impl& i = *impl;
        const Point2Dd at(event.pointer.x, event.pointer.y);
        const Rect2Dd mapBounds = GetMapBounds();
        auto onMap = [&]() {
            return Point2Dd((at.x - mapBounds.x) * i.exportSize.width / mapBounds.width,
                            (at.y - mapBounds.y) * i.exportSize.height / mapBounds.height);
        };
        switch (event.type) {
            case UCEventType::MouseDown: {
                if (event.button != UCMouseButton::Left || i.exportSize.width <= 0) return false;
                const bool inMap = Impl::OnMap(mapBounds, at);
                if (!inMap && !GetZoomBounds().Contains(at)) return false;
                i.dragging = true;
                i.draggingMap = inMap;
                i.dragLast = at;
                SetFocus(true);
                if (inMap) i.MoveTo(onMap());
                if (auto* app = UltraCanvasApplication::GetInstance()) app->CaptureMouse(this);
                return true;
            }
            case UCEventType::MouseMove:
                if (!i.dragging) return false;
                if (i.draggingMap) {
                    i.MoveTo(onMap());
                } else {
                    // The picture goes with the pointer. What the rounding to
                    // whole pixels leaves over stays in `center`.
                    const Point2Dd from = i.Inside(i.center);
                    i.MoveTo(Point2Dd(from.x - (at.x - i.dragLast.x) / i.zoom,
                                      from.y - (at.y - i.dragLast.y) / i.zoom));
                    i.dragLast = at;
                }
                return true;
            case UCEventType::MouseUp:
                if (!i.dragging) return false;
                i.dragging = false;
                if (auto* app = UltraCanvasApplication::GetInstance()) app->ReleaseMouse();
                return true;
            case UCEventType::KeyDown: {
                if (!IsFocused()) return false;
                // A tenth of the view, or with Shift most of it.
                const Rect2Dd area = i.Area();
                const double part = event.shift ? 0.9 : 0.1;
                const Point2Dd c = i.Inside(i.center);
                switch (event.virtualKey) {
                    case UCKeys::Left:  i.MoveTo(Point2Dd(c.x - area.width * part, c.y)); return true;
                    case UCKeys::Right: i.MoveTo(Point2Dd(c.x + area.width * part, c.y)); return true;
                    case UCKeys::Up:    i.MoveTo(Point2Dd(c.x, c.y - area.height * part)); return true;
                    case UCKeys::Down:  i.MoveTo(Point2Dd(c.x, c.y + area.height * part)); return true;
                    default: return false;
                }
            }
            default:
                return false;
        }
    }

} // namespace UltraCanvas
