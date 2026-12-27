// core/UltraCanvasPhotoLibrary.cpp
// The photo library's shared half - the listing the Android backend hands
// over, the order, EXIF dates - and the version that reads folders, for the
// desktops. See the header; Android's is OS/Android/
// UltraCanvasAndroidPhotoLibrary.cpp.
// Version: 1.0.0
// Last Modified: 2026-12-22
// Author: UltraCanvas Framework

#include "UltraCanvasPhotoLibrary.h"


#include <algorithm>
#include <charconv>
#include <cstdio>
#include <ctime>
#include <string_view>

#if !defined(__ANDROID__) && !defined(ULTRACANVAS_IOS) && !defined(__EMSCRIPTEN__)
#define ULTRACANVAS_PHOTO_FOLDERS 1
#include "UltraCanvasApplication.h"
#include "UltraCanvasFolderWatcher.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSupportedFormats.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasVideoThumbnail.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <set>
#include <thread>
#endif

namespace UltraCanvas {

    // ===== SHARED WITH THE BACKENDS =====
    namespace PhotoLibraryDetail {

        namespace {
            // A whole decimal number, or `fallback`: a field that is empty or
            // damaged costs that one value, not the item.
            int64_t NumberOf(std::string_view text, int64_t fallback = 0) {
                int64_t value = 0;
                const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
                return result.ec == std::errc() && result.ptr == text.data() + text.size() ? value : fallback;
            }
        }

        std::vector<PhotoLibraryItem> ParseListing(const std::string& listing) {
            constexpr size_t kFields = 11;
            std::vector<PhotoLibraryItem> items;
            items.reserve(static_cast<size_t>(std::count(listing.begin(), listing.end(), '\n')));
            const std::string_view all(listing);
            size_t at = 0;
            while (at < all.size()) {
                size_t end = all.find('\n', at);
                if (end == std::string_view::npos) end = all.size();
                std::string_view line = all.substr(at, end - at);
                at = end + 1;

                std::string_view field[kFields];
                size_t count = 0;
                while (count < kFields) {
                    const size_t tab = line.find('\t');
                    field[count++] = line.substr(0, tab);
                    if (tab == std::string_view::npos) break;
                    line.remove_prefix(tab + 1);
                }
                if (count < kFields || field[0].empty()) continue;

                PhotoLibraryItem item;
                item.id = std::string(field[0]);
                item.isVideo = field[1] == "1";
                item.takenAt = NumberOf(field[2]) / 1000;
                item.modifiedAt = NumberOf(field[3]);
                item.width = static_cast<int>(std::max<int64_t>(0, NumberOf(field[4])));
                item.height = static_cast<int>(std::max<int64_t>(0, NumberOf(field[5])));
                item.durationMs = std::max<int64_t>(0, NumberOf(field[6]));
                item.favourite = field[7] == "1";
                item.fileSize = static_cast<uint64_t>(std::max<int64_t>(0, NumberOf(field[8])));
                item.name = std::string(field[9]);
                item.album = std::string(field[10]);
                items.push_back(std::move(item));
            }
            return items;
        }

        void SortNewestFirst(std::vector<PhotoLibraryItem>& items) {
            std::sort(items.begin(), items.end(), [](const PhotoLibraryItem& a, const PhotoLibraryItem& b) {
                if (a.takenAt != b.takenAt) return a.takenAt > b.takenAt;
                // Longer numbers are larger ones, so a burst stays in its order.
                if (a.id.size() != b.id.size()) return a.id.size() > b.id.size();
                return a.id > b.id;
            });
        }

        int64_t ParseExifDate(const std::string& text) {
            int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
            if (std::sscanf(text.c_str(), "%4d:%2d:%2d %2d:%2d:%2d", &year, &month, &day, &hour, &minute,
                            &second) != 6)
                return 0;
            // An all-zero date is a camera whose clock was never set.
            if (year < 1901 || month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 ||
                minute < 0 || minute > 59 || second < 0 || second > 60)
                return 0;
            std::tm when{};
            when.tm_year = year - 1900;
            when.tm_mon = month - 1;
            when.tm_mday = day;
            when.tm_hour = hour;
            when.tm_min = minute;
            when.tm_sec = second;
            when.tm_isdst = -1;
            const std::time_t stamp = std::mktime(&when);
            return stamp == static_cast<std::time_t>(-1) ? 0 : static_cast<int64_t>(stamp);
        }

    } // namespace PhotoLibraryDetail

#if defined(ULTRACANVAS_PHOTO_FOLDERS)

    // ===== FOLDERS (Linux, Windows, macOS) =====
    namespace {

        namespace fs = std::filesystem;

        // How many folders are watched for changes: each costs the system a
        // handle, and a library sorted into thousands would use them up.
        constexpr size_t kMaxWatched = 128;

        // A few threads working off a list, the oldest first. Stopped by the
        // destructor, which waits for what is running and drops the rest.
        class Workers {
        public:
            explicit Workers(int count) {
                for (int i = 0; i < count; ++i) threads_.emplace_back([this]() { Run(); });
            }
            ~Workers() {
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    stop_ = true;
                    jobs_.clear();
                }
                wake_.notify_all();
                for (std::thread& thread : threads_) thread.join();
            }
            void Post(std::function<void()> job) {
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    jobs_.push_back(std::move(job));
                }
                wake_.notify_one();
            }

        private:
            void Run() {
                for (;;) {
                    std::function<void()> job;
                    {
                        std::unique_lock<std::mutex> lock(mutex_);
                        wake_.wait(lock, [this]() { return stop_ || !jobs_.empty(); });
                        if (stop_) return;
                        job = std::move(jobs_.front());
                        jobs_.pop_front();
                    }
                    job();
                }
            }
            std::mutex mutex_;
            std::condition_variable wake_;
            std::deque<std::function<void()>> jobs_;
            bool stop_ = false;
            std::vector<std::thread> threads_;
        };

        std::string LowerExtension(const fs::path& path) {
            std::string ext = PathToUtf8(path.extension());
            if (!ext.empty()) ext.erase(0, 1);
            for (char& c : ext) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            return ext;
        }

        bool Hidden(const fs::path& path) {
            const std::string name = PathToUtf8(path.filename());
            return !name.empty() && name[0] == '.';
        }

        // Which extensions are photos and which videos: the framework's own
        // inventory of what this build reads.
        struct Kinds {
            std::set<std::string> photos, videos;
        };

        std::set<std::string> ExtensionsOf(MediaFormatCategory category) {
            std::set<std::string> out;
            for (std::string ext : UltraCanvasFileLoader::GetSupportedLoadExtensions(category)) {
                if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
                out.insert(std::move(ext));
            }
            return out;
        }

        int64_t SecondsOf(const fs::file_time_type& time) {
            // Through both clocks' now: the file clock's epoch is its own on
            // every platform, and not every compiler has clock_cast.
            const auto age = fs::file_time_type::clock::now() - time;
            const auto when = std::chrono::system_clock::now() -
                              std::chrono::duration_cast<std::chrono::system_clock::duration>(age);
            return std::chrono::duration_cast<std::chrono::seconds>(when.time_since_epoch()).count();
        }

        struct Listing {
            std::vector<PhotoLibraryItem> items;
            std::vector<std::string> folders;   // the ones read, the first kMaxWatched
        };

        Listing ReadFolders(const std::vector<std::string>& roots, const Kinds& kinds,
                            const std::atomic<bool>& stop) {
            Listing listing;
            std::set<std::string> seen;   // Videos can lie inside Pictures
            for (const std::string& root : roots) {
                std::error_code ec;
                std::deque<fs::path> folders{PathFromUtf8(root)};
                while (!folders.empty() && !stop) {
                    const fs::path folder = std::move(folders.front());
                    folders.pop_front();
                    if (!seen.insert(PathToUtf8(folder)).second) continue;
                    if (listing.folders.size() < kMaxWatched) listing.folders.push_back(PathToUtf8(folder));
                    fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end;
                    for (; !ec && it != end && !stop; it.increment(ec)) {
                        const fs::path& path = it->path();
                        if (Hidden(path)) continue;
                        std::error_code entryError;
                        // Not through a link: one that leads upwards never ends.
                        if (it->is_directory(entryError) && !it->is_symlink(entryError)) {
                            folders.push_back(path);
                            continue;
                        }
                        const std::string ext = LowerExtension(path);
                        const bool video = kinds.videos.count(ext) > 0;
                        if (!video && kinds.photos.count(ext) == 0) continue;
                        if (!it->is_regular_file(entryError)) continue;

                        PhotoLibraryItem item;
                        item.id = PathToUtf8(path);
                        item.isVideo = video;
                        item.name = PathToUtf8(path.filename());
                        item.album = PathToUtf8(folder.filename());
                        item.fileSize = it->file_size(entryError);
                        if (entryError) item.fileSize = 0;
                        const auto written = it->last_write_time(entryError);
                        if (!entryError) item.modifiedAt = SecondsOf(written);
                        if (!video) {
                            // The header alone: the size, and the camera's date.
                            const auto header = UCImageRaster::Load(item.id, /*loadOnlyHeader=*/true);
                            if (!header || !header->IsValid()) continue;   // no picture, whatever it is called
                            item.width = header->GetWidth();
                            item.height = header->GetHeight();
                            item.takenAt = PhotoLibraryDetail::ParseExifDate(
                                    header->GetMetadataString("exif-ifd2-DateTimeOriginal"));
                        }
                        if (item.takenAt == 0) item.takenAt = item.modifiedAt;
                        listing.items.push_back(std::move(item));
                    }
                }
            }
            PhotoLibraryDetail::SortNewestFirst(listing.items);
            return listing;
        }

        bool WriteThumbnail(const PhotoLibraryItem& item, int side, const std::string& outputPath) {
            // Under another name until it is whole, as the Android version.
            const std::string part = outputPath + ".part";
            bool ok = false;
            if (item.isVideo) {
                VideoThumbnailRequest request;
                request.maxWidth = side * 2;
                request.maxHeight = side * 2;
                ok = SaveVideoThumbnail(item.id, part, request);
            } else {
                const UCImagePtr image = UCImage::GetFresh(item.id);
                if (image && image->IsValid() && image->GetWidth() > 0 && image->GetHeight() > 0) {
                    const double shorter = std::min(image->GetWidth(), image->GetHeight());
                    const double scale = std::min(1.0, side / shorter);
                    UCImageSave::ImageExportOptions options;
                    options.format = UCImageSaveFormat::JPEG;
                    options.jpeg.quality = 85;
                    options.preserveTransparency = false;
                    options.preserveMetadata = false;
                    options.maintainAspectRatio = true;
                    options.targetWidth = std::max(1, static_cast<int>(image->GetWidth() * scale + 0.5));
                    options.targetHeight = std::max(1, static_cast<int>(image->GetHeight() * scale + 0.5));
                    ok = image->Save(part, options).empty();
                }
            }
            std::error_code ec;
            if (ok) {
                fs::rename(PathFromUtf8(part), PathFromUtf8(outputPath), ec);
                ok = !ec;
            }
            if (!ok) fs::remove(PathFromUtf8(part), ec);
            return ok;
        }

        class FolderPhotoLibrary : public UltraCanvasPhotoLibrary {
        public:
            explicit FolderPhotoLibrary(const PhotoLibraryOptions& options) : roots_(options.folders) {
                if (roots_.empty()) {
                    for (const UserFolderInfo& folder : GetWellKnownUserFolders()) {
                        if (folder.kind == UserFolderKind::Pictures || folder.kind == UserFolderKind::Videos)
                            roots_.push_back(folder.path);
                    }
                }
                // Asked here, on the UI thread: the inventory is not guarded.
                kinds_.photos = ExtensionsOf(MediaFormatCategory::Bitmap);
                kinds_.videos = ExtensionsOf(MediaFormatCategory::Video);
                lister_ = std::make_unique<Workers>(1);
                thumbnailers_ = std::make_unique<Workers>(3);
            }

            ~FolderPhotoLibrary() override {
                stop_ = true;
                watchers_.clear();      // their threads joined before anything they use goes
                lister_.reset();
                thumbnailers_.reset();
                *alive_ = false;
            }

            PhotoLibraryAccess GetAccess() override { return PhotoLibraryAccess::Full; }

            void RequestAccess(std::function<void(PhotoLibraryAccess)> onAnswer) override {
                Answer([onAnswer = std::move(onAnswer)]() { if (onAnswer) onAnswer(PhotoLibraryAccess::Full); });
            }

            bool OpenAccessSettings() override { return false; }

            void ListItems(std::function<void(std::vector<PhotoLibraryItem>)> onListed) override {
                lister_->Post([this, onListed = std::move(onListed)]() {
                    auto listing = std::make_shared<Listing>(ReadFolders(roots_, kinds_, stop_));
                    if (stop_) return;
                    Answer([this, listing, onListed]() {
                        Watch(listing->folders);
                        if (onListed) onListed(std::move(listing->items));
                    });
                });
            }

            void RequestThumbnail(const PhotoLibraryItem& item, int side, const std::string& outputPath,
                                  std::function<void(bool)> onDone) override {
                thumbnailers_->Post([this, item, side, outputPath, onDone = std::move(onDone)]() {
                    const bool ok = WriteThumbnail(item, side, outputPath);
                    Answer([ok, onDone]() { if (onDone) onDone(ok); });
                });
            }

            void RequestFile(const PhotoLibraryItem& item, const std::string&,
                             std::function<void(std::string)> onReady) override {
                std::error_code ec;
                std::string path = fs::is_regular_file(PathFromUtf8(item.id), ec) ? item.id : std::string();
                Answer([path = std::move(path), onReady = std::move(onReady)]() { if (onReady) onReady(path); });
            }

        private:
            // On the UI thread, unless the library went meanwhile.
            void Answer(std::function<void()> answer) {
                auto* app = UltraCanvasApplication::GetInstance();
                if (!app) return;
                app->PostToUIThread([alive = alive_, answer = std::move(answer)]() { if (*alive) answer(); });
            }

            void Watch(const std::vector<std::string>& folders) {
                if (folders == watched_) return;
                watchers_.clear();
                watched_ = folders;
                for (const std::string& folder : folders) {
                    auto watcher = std::make_unique<UltraCanvasFolderWatcher>();
                    // On the watcher's thread; a copy of many files tells
                    // many times, and the first one not yet answered stands
                    // for the rest.
                    if (watcher->Watch(folder, [this]() {
                            if (changePending_.exchange(true)) return;
                            Answer([this]() {
                                changePending_ = false;
                                if (onChanged) onChanged();
                            });
                        }))
                        watchers_.push_back(std::move(watcher));
                }
            }

            std::vector<std::string> roots_;
            Kinds kinds_;
            std::atomic<bool> stop_{false};
            std::atomic<bool> changePending_{false};
            std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);   // UI thread only
            std::vector<std::string> watched_;
            std::vector<std::unique_ptr<UltraCanvasFolderWatcher>> watchers_;
            std::unique_ptr<Workers> lister_, thumbnailers_;
        };

    } // namespace

    std::unique_ptr<UltraCanvasPhotoLibrary> UltraCanvasPhotoLibrary::Open(const PhotoLibraryOptions& options) {
        return std::make_unique<FolderPhotoLibrary>(options);
    }

#elif !defined(__ANDROID__)

    // ===== NO GALLERY YET (iOS, the browser) =====
    namespace {
        class NoPhotoLibrary : public UltraCanvasPhotoLibrary {
        public:
            PhotoLibraryAccess GetAccess() override { return PhotoLibraryAccess::Unavailable; }
            void RequestAccess(std::function<void(PhotoLibraryAccess)> onAnswer) override {
                if (onAnswer) onAnswer(PhotoLibraryAccess::Unavailable);
            }
            bool OpenAccessSettings() override { return false; }
            void ListItems(std::function<void(std::vector<PhotoLibraryItem>)> onListed) override {
                if (onListed) onListed({});
            }
            void RequestThumbnail(const PhotoLibraryItem&, int, const std::string&,
                                  std::function<void(bool)> onDone) override {
                if (onDone) onDone(false);
            }
            void RequestFile(const PhotoLibraryItem&, const std::string&,
                             std::function<void(std::string)> onReady) override {
                if (onReady) onReady({});
            }
        };
    }

    std::unique_ptr<UltraCanvasPhotoLibrary> UltraCanvasPhotoLibrary::Open(const PhotoLibraryOptions&) {
        return std::make_unique<NoPhotoLibrary>();
    }

#endif

} // namespace UltraCanvas
