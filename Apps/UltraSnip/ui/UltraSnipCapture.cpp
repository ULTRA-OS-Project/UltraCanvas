// Apps/UltraSnip/ui/UltraSnipCapture.cpp
// See the header.
// Version: 0.5.0 - SnipScreen::monitor
// Version: 0.4.0 - ScreensInShot, ShrinkToFit
// Version: 0.3.1 - ToWindowUnits
// Version: 0.3.0 - RectBetween, ClipRect, CropToRgba and TopmostWindowAt moved to the framework
//                  (core/UltraCanvasScreenAreaPicker.cpp)
// Version: 0.2.0 - the error texts go through Tr (UltraLocalisation)
// Version: 0.1.1 - SnipFilePath
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraSnipCapture.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;

namespace UltraSnip {

Rect2Di ToWindowUnits(const Rect2Di& pixels, float pixelsPerUnit) {
    const float per = pixelsPerUnit > 0.0f ? pixelsPerUnit : 1.0f;
    auto unit = [per](int value) { return static_cast<int>(std::lround(static_cast<float>(value) / per)); };
    return Rect2Di(unit(pixels.x), unit(pixels.y), unit(pixels.width), unit(pixels.height));
}

std::vector<SnipScreen> ScreensInShot(const std::vector<DesktopScreenInfo>& screens, const Rect2Di& shot,
                                      float shotScale) {
    std::vector<SnipScreen> found;
    const float captured = shotScale > 0.0f ? shotScale : 1.0f;
    for (const DesktopScreenInfo& s : screens) {
        const float scale = s.scale > 0.0f ? s.scale : 1.0f;
        if (std::fabs(scale - captured) > 0.01f) continue;   // another display's pixels (macOS)
        auto px = [scale](int value) { return static_cast<int>(std::lround(static_cast<float>(value) * scale)); };
        const Rect2Di pixels = ClipRect(Rect2Di(px(s.x), px(s.y), px(s.width), px(s.height)), shot);
        if (pixels.width <= 0 || pixels.height <= 0) continue;
        const bool repeated = std::any_of(found.begin(), found.end(), [&pixels](const SnipScreen& f) {
            return f.pixels.x == pixels.x && f.pixels.y == pixels.y && f.pixels.width == pixels.width &&
                   f.pixels.height == pixels.height;
        });
        if (repeated) continue;
        SnipScreen screen;
        screen.number = s.number;
        screen.pixels = pixels;
        screen.monitor = s;
        found.push_back(screen);
    }
    std::stable_sort(found.begin(), found.end(), [](const SnipScreen& a, const SnipScreen& b) {
        if (a.pixels.x != b.pixels.x) return a.pixels.x < b.pixels.x;
        return a.pixels.y < b.pixels.y;
    });
    bool ownNumbers = true;
    for (size_t i = 0; i < found.size() && ownNumbers; ++i) {
        if (found[i].number <= 0) ownNumbers = false;
        for (size_t j = 0; j < i && ownNumbers; ++j)
            if (found[j].number == found[i].number) ownNumbers = false;
    }
    if (!ownNumbers)
        for (size_t i = 0; i < found.size(); ++i) found[i].number = static_cast<int>(i) + 1;
    return found;
}

ClipboardDib::RgbaImage ShrinkToFit(const ClipboardDib::RgbaImage& image, int maxWidth, int maxHeight) {
    if (!image.IsValid() || maxWidth <= 0 || maxHeight <= 0) return image;
    if (image.width <= maxWidth && image.height <= maxHeight) return image;
    const double factor = std::min(static_cast<double>(maxWidth) / image.width,
                                   static_cast<double>(maxHeight) / image.height);
    ClipboardDib::RgbaImage out;
    out.width = std::max(1, static_cast<int>(std::lround(image.width * factor)));
    out.height = std::max(1, static_cast<int>(std::lround(image.height * factor)));
    out.pixels.assign(static_cast<size_t>(out.width) * out.height * 4, 0);
    for (int y = 0; y < out.height; ++y) {
        const int y0 = static_cast<int>(static_cast<long long>(y) * image.height / out.height);
        const int y1 = std::max(y0 + 1, static_cast<int>(static_cast<long long>(y + 1) * image.height / out.height));
        for (int x = 0; x < out.width; ++x) {
            const int x0 = static_cast<int>(static_cast<long long>(x) * image.width / out.width);
            const int x1 = std::max(x0 + 1, static_cast<int>(static_cast<long long>(x + 1) * image.width / out.width));
            unsigned long long sum[4] = {0, 0, 0, 0};
            for (int sy = y0; sy < y1; ++sy) {
                const uint8_t* row = image.pixels.data() + (static_cast<size_t>(sy) * image.width + x0) * 4;
                for (int sx = x0; sx < x1; ++sx, row += 4)
                    for (int c = 0; c < 4; ++c) sum[c] += row[c];
            }
            const unsigned long long count = static_cast<unsigned long long>(y1 - y0) * (x1 - x0);
            uint8_t* dst = out.pixels.data() + (static_cast<size_t>(y) * out.width + x) * 4;
            for (int c = 0; c < 4; ++c) dst[c] = static_cast<uint8_t>((sum[c] + count / 2) / count);
        }
    }
    return out;
}

Rect2Di PlaceBarOutside(const Rect2Di& region, const Rect2Di& screen, int barWidth, int barHeight, int gap) {
    int x = region.x + (region.width - barWidth) / 2;
    x = std::clamp(x, screen.x, std::max(screen.x, screen.x + screen.width - barWidth));
    int y = region.y - gap - barHeight;
    if (y < screen.y) {
        y = region.y + region.height + gap;
        if (y + barHeight > screen.y + screen.height) y = screen.y + gap;
    }
    return Rect2Di(x, y, barWidth, barHeight);
}

std::string SnipFilePath(const std::string& defaultPath, const std::string& folder, const std::string& extension) {
    namespace fs = std::filesystem;
    fs::path path = PathFromUtf8(defaultPath);
    std::string ext = extension;
    if (!ext.empty() && ext[0] != '.') ext = "." + ext;
    if (!ext.empty()) path.replace_extension(PathFromUtf8(ext));
    if (!folder.empty()) path = PathFromUtf8(folder) / path.filename();
    return PathToUtf8(path);
}

std::string FormatElapsed(double seconds) {
    const long long total = std::max(0LL, static_cast<long long>(std::floor(seconds)));
    const long long h = total / 3600, m = (total % 3600) / 60, s = total % 60;
    char buffer[32];
    if (h > 0) std::snprintf(buffer, sizeof buffer, "%lld:%02lld:%02lld", h, m, s);
    else std::snprintf(buffer, sizeof buffer, "%lld:%02lld", m, s);
    return buffer;
}

bool WriteFileBytes(const std::string& path, const std::vector<uint8_t>& bytes, std::string& error) {
    namespace fs = std::filesystem;
    const fs::path target = PathFromUtf8(path);
    std::error_code ec;
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
    if (ec) {
        error = TrF("The folder {0} could not be created: {1}", PathToUtf8(target.parent_path()), ec.message());
        return false;
    }
    std::FILE* file = OpenFileUtf8(path, "wb");
    if (!file) {
        error = Tr("The file could not be created.");
        return false;
    }
    const bool ok = bytes.empty() || std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    const bool closed = std::fclose(file) == 0;
    if (!ok || !closed) {
        error = Tr("The file could not be written.");
        std::error_code ignored;
        fs::remove(target, ignored);
        return false;
    }
    return true;
}

bool CopyFileTo(const std::string& from, const std::string& to, std::string& error) {
    namespace fs = std::filesystem;
    const fs::path source = PathFromUtf8(from);
    const fs::path target = PathFromUtf8(to);
    std::error_code ec;
    if (fs::equivalent(source, target, ec)) return true;
    ec.clear();
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
    if (ec) {
        error = TrF("The folder {0} could not be created: {1}", PathToUtf8(target.parent_path()), ec.message());
        return false;
    }
    fs::copy_file(source, target, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        error = TrF("The file could not be copied: {0}", ec.message());
        return false;
    }
    return true;
}

} // namespace UltraSnip
