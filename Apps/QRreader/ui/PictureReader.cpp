// Apps/QRreader/ui/PictureReader.cpp
// See PictureReader.h.
// Version: 0.2.0 - a camera's frames
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "PictureReader.h"

#include "UltraCanvasApplication.h"

#include <utility>

using namespace UltraCanvas;

namespace QRreader {

std::shared_ptr<UCImage> PictureSource::Load() const {
    return bytes ? UCImage::LoadFromMemory(*bytes) : UCImage::Load(path);
}

PictureReader::PictureReader() : alive_(std::make_shared<std::atomic<bool>>(true)) {}

PictureReader::~PictureReader() {
    alive_->store(false);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
        waiting_.reset();
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
}

void PictureReader::Read(PictureSource source, std::function<void(Codes)> done) {
    Ask({[source = std::move(source)]() {
             const auto picture = source.Load();
             return picture ? QRCodeUtils::ScanQRCodePicture(*picture) : Codes();
         },
         std::move(done)});
}

void PictureReader::Read(UCVideoFramePtr frame, std::function<void(Codes)> done) {
    if (!frame) return;
    Ask({[frame = std::move(frame)]() { return QRCodeUtils::ScanQRCodeImage(*frame); }, std::move(done)});
}

void PictureReader::Ask(Job job) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        waiting_ = std::move(job);
    }
    if (!thread_.joinable()) thread_ = std::thread([this]() { Work(); });
    wake_.notify_one();
}

void PictureReader::Work() {
    while (true) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this]() { return stopping_ || waiting_.has_value(); });
            if (stopping_) return;
            job = std::move(*waiting_);
            waiting_.reset();
        }
        Codes codes = job.look();
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app || !alive_->load()) continue;
        app->PostToUIThread([alive = alive_, done = std::move(job.done), codes = std::move(codes)]() mutable {
            if (alive->load() && done) done(std::move(codes));
        });
    }
}

} // namespace QRreader
