// Apps/ChatCube/ui/ChatCubeLottie.cpp
// Lottie animations in the chat, through rlottie (see ChatCubeLottie.h).
// Version: 0.1.0
// Last Modified: 2026-12-13
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeLottie.h"

#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>

#ifdef CHATCUBE_HAS_RLOTTIE
#include <rlottie.h>
#include <zlib.h>
#endif

using namespace UltraCanvas;

namespace ChatCube {

bool IsLottieFile(const std::string& path) {
    std::string lower = path;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    auto endsWith = [&lower](const char* suffix) {
        const size_t n = std::strlen(suffix);
        return lower.size() >= n && lower.compare(lower.size() - n, n, suffix) == 0;
    };
    return endsWith(".tgs") || endsWith(".json");
}

#ifndef CHATCUBE_HAS_RLOTTIE

bool LottieAvailable() { return false; }
bool PaintLottie(IRenderContext*, const std::string&, const Rect2Dd&) { return false; }
int LottieFrameIntervalMs() { return 33; }

#else

namespace {

// Telegram's .tgs files are gzipped; a .json is the text itself.
bool ReadLottieJson(const std::string& path, std::string& json) {
    std::ifstream in(PathFromUtf8(path), std::ios::binary);
    if (!in) return false;
    std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.size() < 2) return false;
    if (static_cast<unsigned char>(bytes[0]) != 0x1f || static_cast<unsigned char>(bytes[1]) != 0x8b) {
        json = std::move(bytes);
        return true;
    }
    z_stream z{};
    if (inflateInit2(&z, 16 + MAX_WBITS) != Z_OK) return false;
    z.next_in = reinterpret_cast<Bytef*>(bytes.data());
    z.avail_in = static_cast<uInt>(bytes.size());
    // A sticker's JSON is at most a few hundred kilobytes; this bounds a
    // file that would unpack into far more.
    constexpr size_t kMaxJson = 16u << 20;
    char chunk[16384];
    int rc = Z_OK;
    json.clear();
    while (rc == Z_OK) {
        z.next_out = reinterpret_cast<Bytef*>(chunk);
        z.avail_out = sizeof(chunk);
        rc = inflate(&z, Z_NO_FLUSH);
        if (rc != Z_OK && rc != Z_STREAM_END) break;
        json.append(chunk, sizeof(chunk) - z.avail_out);
        if (json.size() > kMaxJson) {
            rc = Z_DATA_ERROR;
            break;
        }
    }
    inflateEnd(&z);
    return rc == Z_STREAM_END && !json.empty();
}

struct Playing {
    std::unique_ptr<rlottie::Animation> animation;
    bool failed = false;
    double frameRate = 30.0;
    size_t frames = 0;
    std::chrono::steady_clock::time_point start{};
    // The frame last drawn, and at what size.
    std::shared_ptr<UCPixmapCairo> pixmap;
    size_t frame = static_cast<size_t>(-1);
};

std::mutex g_mutex;
std::map<std::string, Playing> g_playing;
// The most frames a second of anything that plays: the repaint interval.
double g_fastestRate = 0.0;

Playing* Open(const std::string& path) {
    auto it = g_playing.find(path);
    if (it != g_playing.end()) return it->second.failed ? nullptr : &it->second;
    Playing& p = g_playing[path];
    std::string json;
    if (ReadLottieJson(path, json))
        p.animation = rlottie::Animation::loadFromData(std::move(json), path, "", false);
    if (!p.animation || p.animation->totalFrame() == 0) {
        p.failed = true;
        p.animation.reset();
        return nullptr;
    }
    p.frameRate = p.animation->frameRate() > 0 ? p.animation->frameRate() : 30.0;
    p.frames = p.animation->totalFrame();
    p.start = std::chrono::steady_clock::now();
    g_fastestRate = std::max(g_fastestRate, p.frameRate);
    return &p;
}

} // namespace

bool LottieAvailable() { return true; }

int LottieFrameIntervalMs() {
    std::lock_guard<std::mutex> lock(g_mutex);
    const double rate = std::clamp(g_fastestRate > 0 ? g_fastestRate : 30.0, 1.0, 60.0);
    return static_cast<int>(std::lround(1000.0 / rate));
}

bool PaintLottie(IRenderContext* ctx, const std::string& path, const Rect2Dd& rect) {
    if (!ctx || path.empty() || rect.width <= 0 || rect.height <= 0) return false;
    std::lock_guard<std::mutex> lock(g_mutex);
    Playing* p = Open(path);
    if (!p) return false;
    const double scale = std::max(1.0f, ctx->GetDeviceScale());
    const int width = std::max(1, static_cast<int>(std::lround(rect.width * scale)));
    const int height = std::max(1, static_cast<int>(std::lround(rect.height * scale)));
    const double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - p->start).count();
    const size_t frame = static_cast<size_t>(seconds * p->frameRate) % p->frames;
    if (!p->pixmap || p->pixmap->GetRawWidth() != width || p->pixmap->GetRawHeight() != height) {
        p->pixmap = std::make_shared<UCPixmapCairo>(width, height);
        if (!p->pixmap->IsValid()) {
            p->pixmap.reset();
            return false;
        }
        if (scale > 1.0) p->pixmap->SetDeviceScale(scale);
        p->frame = static_cast<size_t>(-1);
    }
    if (frame != p->frame) {
        // rlottie draws premultiplied ARGB32, cairo's own format.
        p->pixmap->Flush();
        uint32_t* pixels = p->pixmap->GetPixelData();
        const int stride = cairo_image_surface_get_stride(p->pixmap->GetSurface());
        std::memset(pixels, 0, static_cast<size_t>(stride) * static_cast<size_t>(height));
        rlottie::Surface surface(pixels, static_cast<size_t>(width), static_cast<size_t>(height),
                                 static_cast<size_t>(stride));
        p->animation->renderSync(frame, surface, true);
        p->pixmap->MarkDirty();
        p->frame = frame;
    }
    ctx->DrawPixmap(*p->pixmap, rect, ImageFitMode::Contain);
    return true;
}

#endif

} // namespace ChatCube
