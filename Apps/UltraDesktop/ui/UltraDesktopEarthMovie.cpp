// Apps/UltraDesktop/ui/UltraDesktopEarthMovie.cpp
// The kept pictures of the Earth as a video file (UltraDesktopEarthMovie.h).
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopEarthMovie.h"
#include "UltraDesktopWidgetViews.h"   // EarthImage

#include "UltraCanvasApplication.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRasterText.h"
#include "UltraLocalisation/UltraLocalisation.h"

#ifdef ULTRADESKTOP_HAVE_VIDEOFX
#include "VideoFXUltraCanvasFormats.h"
#include <VideoFX/VideoFX.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <system_error>
#include <utility>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraDesktop {

#ifdef ULTRADESKTOP_HAVE_VIDEOFX

namespace {

constexpr double kKeyEverySeconds = 1.0;   // a movie of the past is stepped through
constexpr int kQuality = 50;               // 0..100: as good to the eye as 65, at half the size

// One frame: the picture with a black band for the line under it. The width
// and the height are even, as a video's must be.
struct Frame {
    int width = 0;
    int height = 0;
    int pictureHeight = 0;
    std::vector<uint32_t> pixels;      // BGRA, opaque

    void Size(int pictureWidth, int tall) {
        width = (pictureWidth + 1) & ~1;
        pictureHeight = tall;
        const int band = std::max(20, static_cast<int>(std::lround(tall * 0.032)));
        height = (pictureHeight + band + 1) & ~1;
        pixels.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0xFF000000u);
    }

    // `picture`, fitted into its place: one of another size than the first is scaled.
    bool Put(UCImage& picture) {
        const auto drawn = picture.CreatePixmap(width, pictureHeight, ImageFitMode::Contain);
        const uint32_t* from = drawn ? drawn->GetPixelData() : nullptr;
        if (!from) return false;
        const int across = std::min(drawn->GetRawWidth(), width);
        const int down = std::min(drawn->GetRawHeight(), pictureHeight);
        const int left = (width - across) / 2, top = (pictureHeight - down) / 2;
        std::fill(pixels.begin(), pixels.end(), 0xFF000000u);
        for (int y = 0; y < down; ++y) {
            const uint32_t* row = from + static_cast<size_t>(y) * static_cast<size_t>(drawn->GetRawWidth());
            uint32_t* to = pixels.data() + static_cast<size_t>(top + y) * static_cast<size_t>(width) + left;
            for (int x = 0; x < across; ++x) to[x] = row[x] | 0xFF000000u;
        }
        return true;
    }

    // The line in the band under the picture, smaller when it is too long for it.
    void Write(const std::string& text) {
        const int band = height - pictureHeight;
        const int margin = band / 3;
        for (float size = std::round(band * 0.58f); size >= 7.0f; size -= 1.0f) {
            auto words = std::make_shared<UCRichDocument>();
            RichDocBlock line;
            RichTextRun run;
            run.text = text;
            line.runs.push_back(run);
            words->blocks.push_back(line);
            RasterTextContent content;
            content.document = words;
            content.width = width - 2 * margin;
            content.fontSizePx = size;
            content.colour = RasterPixel(220, 220, 220, 255);
            std::string error;
            const auto drawn = RenderTextLayer(content, width - 2 * margin, band * 3, error);
            if (!drawn || !drawn->text) return;
            const int tall = static_cast<int>(std::ceil(drawn->text->height));
            if (tall > band && size > 7.0f) continue;   // it took two lines
            const int top = pictureHeight + std::max(0, (band - tall) / 2);
            for (int y = 0; y < std::min(tall, height - top); ++y) {
                const uint8_t* from = drawn->Row(y);
                uint32_t* to = pixels.data() + static_cast<size_t>(top + y) * static_cast<size_t>(width) + margin;
                for (int x = 0; x < drawn->GetWidth(); ++x) {
                    const uint32_t alpha = from[x * 4 + 3];
                    if (alpha == 0) continue;
                    const auto on = [&](int channel) { return from[x * 4 + channel] * alpha / 255; };   // on black
                    to[x] = 0xFF000000u | on(0) << 16 | on(1) << 8 | on(2);
                }
            }
            return;
        }
    }
};

} // namespace

bool EarthMovie::Available() { return VideoFX::VideoFX_RegisterWithFileLoader() > 0; }

void EarthMovie::AddSaveTypes(FileDialogOptions& options) {
    VideoFX::VideoFX_RegisterWithFileLoader();
    UltraCanvasFileLoader::AddVideoSaveTypes(options);
}

std::string EarthMovie::UsualType() {
    VideoFX::VideoFX_RegisterWithFileLoader();
    const std::vector<std::string> types = UltraCanvasFileLoader::GetVideoSaveExtensions();
    for (const char* type : {"webm", "mp4", "mkv"}) {
        if (std::find(types.begin(), types.end(), type) != types.end()) return type;
    }
    return types.empty() ? std::string("webm") : types.front();
}

bool WriteEarthMovie(const EarthMovieRequest& request, const std::function<bool(double)>& progress,
                     std::string& error) {
    using namespace VideoFX;
    error.clear();
    const EarthView* view = FindEarthView(request.view);
    const fs::path target = PathFromUtf8(request.path);
    if (!view || request.times.empty() || target.empty()) {
        error = Tr("No picture at the moment");
        return false;
    }
    // Beside its place, with the type's own ending: the encoder goes by it.
    fs::path part = target;
    part.replace_extension(PathFromUtf8("part" + PathToUtf8(target.extension())));
    const double rate = EarthMovieRate(request.times.size());
    VideoFXFrameRecorder recorder;
    const auto fail = [&](const std::string& why) {
        error = why;
        recorder.Close();
        std::error_code ignored;
        fs::remove(part, ignored);
        return false;
    };
    Frame frame;
    size_t written = 0;
    for (size_t i = 0; i < request.times.size(); ++i) {
        if (progress && !progress(static_cast<double>(i) / static_cast<double>(request.times.size()))) return fail({});
        const std::string bytes = request.archive.Read(request.view, request.times[i]);
        const auto picture = bytes.empty() ? nullptr : EarthImage(*view, bytes);
        if (!picture) continue;   // removed meanwhile, or damaged: the others make the movie
        if (frame.width == 0) {
            frame.Size(picture->GetWidth(), picture->GetHeight());
            VideoFXRecorderSettings settings;
            settings.width = frame.width;
            settings.height = frame.height;
            settings.frameRate = rate;
            settings.quality = kQuality;
            settings.keyframeInterval = kKeyEverySeconds;
            if (recorder.Open(PathToUtf8(part), settings) != VideoFXResult::Ok) return fail(VideoFX_GetLastError());
        }
        if (!frame.Put(*picture)) continue;
        if (i < request.captions.size()) frame.Write(request.captions[i]);
        if (recorder.PushFrame(reinterpret_cast<const uint8_t*>(frame.pixels.data()), frame.width, frame.height,
                               frame.width * 4, static_cast<double>(written) / rate,
                               VideoFXPixelLayout::BGRA) != VideoFXResult::Ok) {
            return fail(VideoFX_GetLastError());
        }
        ++written;
    }
    if (written == 0) return fail(Tr("No picture at the moment"));
    if (recorder.Close() != VideoFXResult::Ok) return fail(VideoFX_GetLastError());
    std::error_code moved;
    fs::rename(part, target, moved);
    if (moved) return fail(TrF("Could not write \"{0}\".", request.path));
    if (progress) progress(1.0);
    return true;
}

#else

bool EarthMovie::Available() { return false; }
void EarthMovie::AddSaveTypes(FileDialogOptions&) {}
std::string EarthMovie::UsualType() { return "webm"; }
bool WriteEarthMovie(const EarthMovieRequest&, const std::function<bool(double)>&, std::string& error) {
    error.clear();
    return false;
}

#endif

EarthMovie::EarthMovie(EarthMovieRequest request, std::function<void()> changed)
    : request_(std::move(request)), changed_(std::make_shared<std::function<void()>>(std::move(changed))) {
    thread_ = std::thread([this]() {
        int told = 0;
        std::string error;
        const bool written = WriteEarthMovie(request_, [this, &told](double done) {
            progress_.store(done);
            const int percent = static_cast<int>(done * 100);
            if (percent > told) {
                told = percent;
                Changed();
            }
            return !stop_.load();
        }, error);
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            error_ = error;
        }
        state_.store(written ? State::Written : error.empty() ? State::Stopped : State::Failed);
        Changed();
    });
}

EarthMovie::~EarthMovie() {
    stop_.store(true);
    if (thread_.joinable()) thread_.join();
}

std::string EarthMovie::Error() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return error_;
}

void EarthMovie::Changed() {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (!app) return;
    app->PostToUIThread([weak = std::weak_ptr<std::function<void()>>(changed_)]() {
        const auto changed = weak.lock();
        if (changed && *changed) (*changed)();
    });
}

} // namespace UltraDesktop
