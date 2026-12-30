// Apps/UltraDesktop/ui/UltraDesktopLiveWallpaper.cpp
// The Earth from space as the desktop's background. See the header.
// Version: 0.2.1 - a kept globe of Asia is not shown as the map of it
// Version: 0.2.0 - a globe is shown whole, whatever the wallpaper's size is set to (Fit)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopLiveWallpaper.h"
#include "UltraDesktopSettings.h"
#include "UltraDesktopWidgetViews.h"   // EarthImage, FormatMoment

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasDiskCache.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRenderContext.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

constexpr auto kRetryAfter = std::chrono::minutes(5);
// More pixels than that take EUMETSAT's servers most of a minute.
constexpr double kLargePicture = 2.5e6;
constexpr double kCaptionSize = 11;
constexpr double kCaptionMargin = 10;
constexpr double kCaptionPadding = 6;

long long Now() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

// The cache's two files; empty where there is no cache folder.
std::filesystem::path KeptFile(const char* name) {
    const std::string folder = DiskCache::Directory("UltraDesktop");
    return folder.empty() ? std::filesystem::path() : PathFromUtf8(folder) / name;
}
constexpr const char* kPictureFile = "live-earth.jpg";
constexpr const char* kFactsFile = "live-earth.json";

std::string ReadWhole(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return in ? std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()) : std::string();
}

// Whether a picture asked for this way can be of the view: "asia" was a globe
// before there was a map of it, and a globe is no picture of a map.
bool IsShapeOf(const EarthView& view, const EarthFormat& format) {
    if (format.landscape) return !view.landscape.Empty();
    const double shape = static_cast<double>(view.width) / view.height;
    return format.height > 0 && std::fabs(static_cast<double>(format.width) / format.height / shape - 1) < 0.02;
}

} // namespace

// ===== THE ELEMENT =====

void UltraDesktopWallpaper::SetCaption(const std::string& caption) {
    if (caption == caption_) return;
    caption_ = caption;
    RequestRedraw();
}

void UltraDesktopWallpaper::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    UltraCanvasImageElement::Render(ctx, dirtyRect);
    if (caption_.empty() || GetWidth() <= 0 || GetHeight() <= 0) return;
    ctx->PushState();
    ctx->SetFontSize(kCaptionSize);
    const auto size = ctx->GetTextLineDimensions(caption_);
    const Point2Dd at(GetWidth() - size.width - kCaptionMargin, GetHeight() - size.height - kCaptionMargin);
    // White on a dark plate: readable on clouds, sea and night alike.
    ctx->SetFillPaint(Color(0, 0, 0, 120));
    ctx->FillRoundedRectangle(Rect2Dd(at.x - kCaptionPadding, at.y - 2, size.width + 2 * kCaptionPadding,
                                      size.height + 4), 4);
    ctx->SetTextPaint(Color(255, 255, 255, 225));
    ctx->DrawText(caption_, at);
    ctx->PopState();
}

// ===== THE PICTURE =====

UltraDesktopLiveWallpaper::UltraDesktopLiveWallpaper(const DesktopSettings& settings, std::function<void()> changed)
    : settings_(settings), changed_(std::move(changed)) {}

std::shared_ptr<UCImage> UltraDesktopLiveWallpaper::Image() const {
    return settings_.liveEarth.empty() ? nullptr : image_;
}

std::string UltraDesktopLiveWallpaper::Fit() const {
    const EarthView* view = Image() ? FindEarthView(shown_.view) : nullptr;
    return view ? EarthWallpaperFit(*view, settings_.wallpaperFit) : settings_.wallpaperFit;
}

std::string UltraDesktopLiveWallpaper::Caption() const {
    const EarthView* view = Image() ? FindEarthView(shown_.view) : nullptr;
    return view ? TrF("{0} · Picture from {1}", FormatMoment(time_), EarthServiceName(view->service)) : std::string();
}

std::string UltraDesktopLiveWallpaper::Credit() const {
    const EarthView* view = Image() ? FindEarthView(shown_.view) : nullptr;
    return view ? EarthServiceCredit(*view, time_) : std::string();
}

UltraDesktopLiveWallpaper::Kept UltraDesktopLiveWallpaper::ReadKept() {
    Kept kept;
    const std::filesystem::path file = KeptFile(kFactsFile);
    if (file.empty()) return kept;
    const std::string text = ReadWhole(file);
    if (text.empty()) return kept;
    JSONParseResult result;
    const JSONValue facts = JSON::Parse(text, &result);
    if (!result.success || !facts.IsObject()) return kept;
    kept.what.view = facts.Get("view").GetString();
    kept.what.format.landscape = facts.Get("landscape").GetBoolean(false);
    kept.what.format.width = static_cast<int>(facts.Get("width").GetInteger(0));
    kept.what.format.height = static_cast<int>(facts.Get("height").GetInteger(0));
    kept.time = facts.Get("time").GetString();
    kept.looked = facts.Get("looked").GetInteger(0);
    kept.bytes = ReadWhole(KeptFile(kPictureFile));
    const EarthView* view = FindEarthView(kept.what.view);
    kept.ok = view && MomentSeconds(kept.time) >= 0 && IsShapeOf(*view, kept.what.format) && !kept.bytes.empty();
    return kept;
}

void UltraDesktopLiveWallpaper::WriteKept(const Kept& kept) {
    const std::filesystem::path facts = KeptFile(kFactsFile);
    if (facts.empty()) return;
    std::error_code ec;
    if (!kept.bytes.empty()) {
        // Without its facts a picture is not used: they go first and come
        // back last, so a write cut short leaves none rather than half of one.
        std::filesystem::remove(facts, ec);
        std::ofstream out(KeptFile(kPictureFile), std::ios::binary | std::ios::trunc);
        out.write(kept.bytes.data(), static_cast<std::streamsize>(kept.bytes.size()));
        out.close();
        if (!out) return;
    }
    JSONValue root = JSONValue::MakeObject();
    root.Set("view", kept.what.view);
    root.Set("landscape", kept.what.format.landscape);
    root.Set("width", kept.what.format.width);
    root.Set("height", kept.what.format.height);
    root.Set("time", kept.time);
    root.Set("looked", static_cast<int64_t>(kept.looked));
    std::ofstream out(facts, std::ios::binary | std::ios::trunc);
    out << JSON::Serialize(root);
}

void UltraDesktopLiveWallpaper::Show(const Kept& picture) {
    const EarthView* view = FindEarthView(picture.what.view);
    auto image = view ? EarthImage(*view, picture.bytes) : nullptr;
    if (!image) {
        Fail(picture.what, "no picture");
        return;
    }
    image_ = std::move(image);
    shown_ = picture.what;
    time_ = picture.time;
    looked_ = picture.looked;
    if (changed_) changed_();
}

void UltraDesktopLiveWallpaper::Fail(const Wanted& what, const std::string& why) {
    failed_ = what;
    failedAt_ = std::chrono::steady_clock::now();
    debugOutput << "UltraDesktop: no picture of the Earth (" << what.view << "): " << why << std::endl;
}

void UltraDesktopLiveWallpaper::Tick(int screenWidth, int screenHeight) {
    const EarthView* view = FindEarthView(settings_.liveEarth);
    if (!view || !WidgetNetworkAvailable()) {
        // Chosen again, the kept picture is read from the cache folder.
        force_ = cacheAsked_ = cacheRead_ = false;
        shown_ = inFlight_ = failed_ = {};
        image_.reset();
        return;
    }
    if (!cacheRead_) {
        if (cacheAsked_) return;
        cacheAsked_ = true;
        work_.Run<Kept>([]() { return ReadKept(); }, [this](Kept kept) {
            if (!cacheAsked_) return;   // switched off meanwhile
            cacheRead_ = true;
            // One of another view is of no use: the wanted one is fetched.
            if (kept.ok && kept.what.view == settings_.liveEarth) Show(kept);
        });
        return;
    }
    const auto format = [&](bool highResolution) {
        return WallpaperEarthFormat(*view, settings_.wallpaperFit, screenWidth, screenHeight, highResolution);
    };
    Wanted wanted{view->id, format(settings_.liveEarthHighResolution)};
    // With nothing of this view on the screen yet, a quick smaller picture
    // comes before a large one; it is not what is wanted, so that follows.
    if (shown_.view != view->id && static_cast<double>(wanted.format.width) * wanted.format.height > kLargePicture) {
        wanted.format = format(false);
    }
    if (inFlight_ == wanted) return;
    const bool same = image_ && shown_ == wanted;
    if (!force_) {
        if (failed_ == wanted && std::chrono::steady_clock::now() - failedAt_ < kRetryAfter) return;
        // A clock set back makes a picture from the future: due as well.
        const long long age = Now() - looked_;
        if (same && age >= 0 && age < settings_.liveEarthMinutes * 60LL) return;
    }
    force_ = false;
    inFlight_ = wanted;
    const std::string known = same ? time_ : std::string();
    work_.Run<Kept>(
            [wanted, known]() {
                EarthPicture picture = FetchEarthPicture(wanted.view, known, wanted.format);
                Kept kept;
                kept.ok = picture.ok;
                kept.what = wanted;
                kept.looked = Now();
                kept.time = std::move(picture.time);
                kept.error = std::move(picture.error);
                kept.bytes = std::move(picture.bytes);
                return kept;
            },
            [this](Kept kept) {
                // The settings asked for another one meanwhile.
                if (!(kept.what == inFlight_)) return;
                inFlight_ = {};
                if (!kept.ok) {
                    Fail(kept.what, kept.error);
                    return;
                }
                failed_ = {};
                work_.Run<bool>([kept]() {
                    WriteKept(kept);
                    return true;
                }, nullptr);
                if (kept.bytes.empty()) {   // still the newest
                    looked_ = kept.looked;
                    return;
                }
                Show(kept);
            });
}

} // namespace UltraDesktop
