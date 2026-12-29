// Apps/UltraToDo/ui/ThumbnailLoader.h
// The pictures of the attached files, made on worker threads - the way the
// Filer's tiles make theirs: a photo or a drawing itself, a PDF's first page,
// a document's first lines, else the type's icon - and put into the image
// elements waiting for them on the UI thread. Shared by the window's panels
// and the task dialog, so a file's picture is made once.
//
// An element is held weakly: a list that is rebuilt, or a dialog that is
// closed, while a picture is being made only drops the elements it had.
// Version: 0.1.0 - out of UltraToDoWindow, for the task dialog too
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasApplication.h"
#include "UltraCanvasImage.h"   // UCPixmap
#include "UltraCanvasTimer.h"

#include <future>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas { class UltraCanvasImageElement; }

namespace UltraToDo {

class ThumbnailLoader {
public:
    explicit ThumbnailLoader(UltraCanvas::UltraCanvasApplication& app) : app_(app) {}
    ~ThumbnailLoader();

    // Shows the picture of the file at `path` (UTF-8) in `image`: at once
    // when it was made before, else when it is ready.
    void Request(const std::string& path, const std::shared_ptr<UltraCanvas::UltraCanvasImageElement>& image);

private:
    using Picture = std::shared_ptr<UltraCanvas::UCPixmap>;
    void Poll();

    UltraCanvas::UltraCanvasApplication& app_;
    UltraCanvas::TimerId timer_ = 0;
    std::map<std::string, Picture> made_;
    std::map<std::string, std::vector<std::weak_ptr<UltraCanvas::UltraCanvasImageElement>>> waiting_;
    std::vector<std::pair<std::string, std::future<Picture>>> jobs_;
};

} // namespace UltraToDo
