// Apps/UltraDesktop/ui/UltraDesktopWallpaperPictures.cpp
// The wallpaper from a drawing, a 3D model or a layered image. See the header.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraDesktopWallpaperPictures.h"

#include "UltraCanvasDebug.h"
#include "UltraCanvasFileLoader.h"

#include <algorithm>
#include <utility>

using namespace UltraCanvas;

namespace UltraDesktop {

namespace {

// Sizes kept of one file: a screen each, and the ones they had just before.
constexpr size_t kKept = 6;

// Paper under a drawing, which is mostly made for it; a dark room around a
// model, which is light. A layered image is left as open as it is.
Color Under(MediaFormatCategory kind) {
    switch (kind) {
        case MediaFormatCategory::Vector:  return Colors::White;
        case MediaFormatCategory::Model3D: return Color(34, 40, 50);
        default:                           return Colors::Transparent;
    }
}

} // namespace

bool UltraDesktopWallpaperPictures::Wanted::operator==(const Wanted& other) const {
    return path == other.path && file == other.file && width == other.width && height == other.height &&
           scale == other.scale && fit == other.fit;
}

UltraDesktopWallpaperPictures::UltraDesktopWallpaperPictures(std::function<void()> changed)
    : changed_(std::move(changed)) {}

bool UltraDesktopWallpaperPictures::Makes(const std::string& path) {
    const auto kind = UltraCanvasFileLoader::GetPictureCategory(path);
    return kind && *kind != MediaFormatCategory::Bitmap;
}

UltraDesktopWallpaperPictures::Answer UltraDesktopWallpaperPictures::Picture(const std::string& path, int width,
                                                                             int height, float scale,
                                                                             ImageFitMode fit) {
    if (path.empty() || width <= 0 || height <= 0) return {};
    const Wanted wanted{path, StampFile(path), width, height, scale, fit};
    for (const Made& made : made_) {
        if (made.what == wanted) return {made.picture, made.making};
    }
    // Another file, or the same one saved over: its pictures are of no use.
    std::erase_if(made_, [&wanted](const Made& made) {
        return made.what.path != wanted.path || !(made.what.file == wanted.file);
    });
    if (made_.size() >= kKept) made_.erase(made_.begin());
    made_.push_back({wanted, true, nullptr});

    struct Result {
        std::shared_ptr<UCPixmap> picture;
        std::string error;
    };
    work_.Run<Result>(
            [wanted]() {
                FilePictureRequest place;
                place.width = wanted.width;
                place.height = wanted.height;
                place.scale = wanted.scale;
                place.fit = wanted.fit;
                place.background =
                        Under(UltraCanvasFileLoader::GetPictureCategory(wanted.path).value_or(MediaFormatCategory::Bitmap));
                Result result;
                result.picture = UltraCanvasFileLoader::LoadPicture(wanted.path, place, result.error);
                return result;
            },
            [this, wanted](Result result) {
                const auto at = std::find_if(made_.begin(), made_.end(),
                                             [&wanted](const Made& made) { return made.what == wanted; });
                if (at == made_.end()) return;   // another wallpaper was chosen meanwhile
                at->making = false;
                at->picture = std::move(result.picture);
                if (!at->picture) debugOutput << "UltraDesktop: wallpaper: " << result.error << std::endl;
                if (changed_) changed_();
            });
    return {nullptr, true};
}

} // namespace UltraDesktop
