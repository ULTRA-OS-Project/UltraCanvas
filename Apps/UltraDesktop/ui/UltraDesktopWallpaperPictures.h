// Apps/UltraDesktop/ui/UltraDesktopWallpaperPictures.h
// The wallpaper from a file that has no pixels of its own to show: a drawing,
// a 3D model, a layered image. FileLoader makes a picture of it in exactly the
// size of the screen that shows it (UltraCanvasFileLoader::LoadPicture), on a
// worker thread - a model of a million triangles takes seconds - and what was
// made stays at hand here, so building the bars again shows it at once.
//
// A photo needs none of this: the image element scales it to its size as it
// decodes it, and plays an animated one.
//
// UOS-Settings' wallpaper page shows the same pictures, in its own sizes.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraDesktopPanelWork.h"

#include "UltraCanvasFileStamp.h"
#include "UltraCanvasImage.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraDesktop {

class UltraDesktopWallpaperPictures {
public:
    // `changed` runs on the UI thread whenever a picture asked for is there,
    // or cannot be made.
    explicit UltraDesktopWallpaperPictures(std::function<void()> changed);

    // Whether the wallpaper is a file a picture is made of here, rather than
    // one the image element loads.
    static bool Makes(const std::string& path);

    struct Answer {
        std::shared_ptr<UltraCanvas::UCPixmap> picture;   // null while it is made, or when it cannot be
        bool making = false;
    };
    // The picture of `path` for a place of `width` x `height` logical pixels
    // of `scale` device pixels each. The first call for a file and a size has
    // it made; `changed` says when to ask again.
    Answer Picture(const std::string& path, int width, int height, float scale, UltraCanvas::ImageFitMode fit);

private:
    struct Wanted {
        std::string path;
        UltraCanvas::FileStamp file;   // saved over, it is made anew
        int width = 0;
        int height = 0;
        float scale = 1.0f;
        UltraCanvas::ImageFitMode fit = UltraCanvas::ImageFitMode::Cover;
        bool operator==(const Wanted& other) const;
    };
    struct Made {
        Wanted what;
        bool making = true;
        std::shared_ptr<UltraCanvas::UCPixmap> picture;
    };

    std::function<void()> changed_;
    std::vector<Made> made_;   // of one file, in the sizes of the screens
    UltraDesktopPanelWork work_;
};

} // namespace UltraDesktop
