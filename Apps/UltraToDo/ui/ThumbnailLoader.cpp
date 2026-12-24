// Apps/UltraToDo/ui/ThumbnailLoader.cpp
// See ThumbnailLoader.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "ThumbnailLoader.h"

#include "ToDoTheme.h"

#include "UltraCanvasFilerWidget.h"        // RenderFileThumbnail
#include "UltraCanvasHostFileIcons.h"      // LoadHostFileIconPixmap
#include "UltraCanvasImageElement.h"
#include "UltraCanvasNativeFileIcons.h"    // NativeFileIconThreadScope
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"

#include <chrono>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace UltraToDo {

namespace {
constexpr unsigned kPollMs = 150;

// On a worker thread: it decodes and renders.
std::shared_ptr<UCPixmap> MakeThumbnail(const std::string& path, int width, int height) {
    std::error_code ec;
    if (fs::exists(PathFromUtf8(path), ec)) {
        if (auto picture = RenderFileThumbnail(path, width, height, 2.0f)) return picture;
        NativeFileIconThreadScope scope;
        if (auto icon = LoadHostFileIconPixmap(path, false, height)) return icon;
    }
    if (auto image = UCImage::GetFresh(NormalizePath(GetResourcesDir() + "media/icons/document.svg")))
        return image->GetPixmap(height, height, ImageFitMode::Contain, 2.0f);
    return nullptr;
}
} // namespace

ThumbnailLoader::~ThumbnailLoader() {
    if (timer_) app_.StopTimer(timer_);
    for (auto& job : jobs_) job.second.wait();
}

void ThumbnailLoader::Request(const std::string& path, const std::shared_ptr<UltraCanvasImageElement>& image) {
    if (!image) return;
    const auto made = made_.find(path);
    if (made != made_.end()) {
        image->LoadFromPixmap(made->second);
        return;
    }
    // One job a path: a list rebuilt while it runs waits for the same one.
    const bool running = waiting_.count(path) > 0;
    waiting_[path].push_back(image);
    if (running) return;
    jobs_.emplace_back(path, std::async(std::launch::async, [path]() {
                           return MakeThumbnail(path, static_cast<int>(Theme::kThumbWidth),
                                                static_cast<int>(Theme::kThumbHeight));
                       }));
    if (!timer_) timer_ = app_.StartTimer(kPollMs, true, [this](TimerId) { Poll(); });
}

void ThumbnailLoader::Poll() {
    for (auto it = jobs_.begin(); it != jobs_.end();) {
        if (it->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            ++it;
            continue;
        }
        const Picture picture = it->second.get();
        made_[it->first] = picture;
        for (const auto& weak : waiting_[it->first]) {
            if (auto image = weak.lock()) image->LoadFromPixmap(picture);
        }
        waiting_.erase(it->first);
        it = jobs_.erase(it);
    }
    if (jobs_.empty() && timer_) {
        app_.StopTimer(timer_);
        timer_ = 0;
    }
}

} // namespace UltraToDo
