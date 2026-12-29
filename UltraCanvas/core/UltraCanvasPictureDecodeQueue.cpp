// core/UltraCanvasPictureDecodeQueue.cpp
// See UltraCanvasPictureDecodeQueue.h.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#include "UltraCanvasPictureDecodeQueue.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasDebug.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <exception>
#include <utility>

namespace UltraCanvas {

    namespace {
        // Enough to keep ahead of a finger, and never every core: the paint
        // itself needs one.
        size_t WorkerCount() {
            const unsigned cores = std::thread::hardware_concurrency();
            return cores > 4 ? 3 : cores > 2 ? 2 : 1;
        }

        // The part of `from` the box shows, as a pixmap of its own.
        std::shared_ptr<UCPixmap> CutOut(const std::shared_ptr<UCPixmap>& from, int width, int height,
                                         float focusX, float focusY) {
            const int fromW = from->GetRawWidth(), fromH = from->GetRawHeight();
            width = std::min(width, fromW);
            height = std::min(height, fromH);
            if (width == fromW && height == fromH) return from;
            const int left = static_cast<int>(std::lround((fromW - width) * std::clamp(focusX, 0.0f, 1.0f)));
            const int top = static_cast<int>(std::lround((fromH - height) * std::clamp(focusY, 0.0f, 1.0f)));
            auto cut = std::make_shared<UCPixmap>(width, height, from->IsOpaque());
            const uint32_t* source = from->GetPixelData();
            uint32_t* target = cut->GetPixelData();
            if (!source || !target) return nullptr;
            // Four bytes a pixel, so the rows have no padding.
            for (int y = 0; y < height; ++y)
                std::memcpy(target + static_cast<size_t>(y) * width,
                            source + static_cast<size_t>(top + y) * fromW + left, static_cast<size_t>(width) * 4);
            cut->MarkDirty();
            return cut;
        }

        // On a worker. Past the image caches: their pixmaps belong to
        // everything the application draws, and a scroll would drive its
        // icons out of them.
        std::shared_ptr<UCPixmap> Decode(const UltraCanvasPictureDecodeQueue::Request& request, FileStamp& stamp) {
            const auto image = UCImage::Load(request.path, true);
            if (!image) return nullptr;
            stamp = image->GetSourceStamp();
            const double w = image->GetWidth(), h = image->GetHeight();
            if (!image->IsValid() || w <= 0 || h <= 0) return nullptr;
            if (request.fit == ImageFitMode::Fill)
                return image->CreatePixmap(request.width, request.height, ImageFitMode::Fill);
            const double across = request.width / w, down = request.height / h;
            const bool contain = request.fit == ImageFitMode::Contain;
            const double scale = contain ? std::min(across, down)
                                         : std::max(across, down) * std::max(1.0f, request.zoom);
            // Rounded up, so that a picture covering its box reaches its edges.
            const auto side = [contain, scale](double length) {
                return std::max(1, static_cast<int>(contain ? std::lround(length * scale)
                                                            : std::ceil(length * scale - 1e-6)));
            };
            const auto whole = image->CreatePixmap(side(w), side(h), ImageFitMode::Fill);
            if (!whole || !whole->IsValid() || contain) return whole;
            return CutOut(whole, request.width, request.height, request.focusX, request.focusY);
        }
    }

    UltraCanvasPictureDecodeQueue::UltraCanvasPictureDecodeQueue(std::function<void()> onReady)
        : teller_(std::make_shared<Teller>()) {
        teller_->onReady = std::move(onReady);
    }

    UltraCanvasPictureDecodeQueue::~UltraCanvasPictureDecodeQueue() {
        teller_->onReady = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
            queue_.clear();
        }
        wake_.notify_all();
        for (std::thread& worker : workers_) worker.join();
    }

    const UltraCanvasPictureDecodeQueue::Entry*
    UltraCanvasPictureDecodeQueue::FindLocked(const Request& request) const {
        const auto file = held_.find(request.path);
        if (file == held_.end()) return nullptr;
        for (const Entry& entry : file->second)
            if (entry.request == request) return &entry;
        return nullptr;
    }

    bool UltraCanvasPictureDecodeQueue::Find(const Request& request, Picture& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto file = held_.find(request.path);
        if (file == held_.end() || file->second.empty()) return false;
        Entry* found = nullptr;
        for (Entry& entry : file->second) {
            if (entry.request == request) {
                found = &entry;
                break;
            }
            // In its place the one drawn last.
            if (!found || entry.used > found->used) found = &entry;
        }
        found->used = ++clock_;
        out = Picture{found->pixmap, found->stamp, found->request == request};
        return true;
    }

    void UltraCanvasPictureDecodeQueue::Want(const std::vector<Request>& requests) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            queue_.clear();
            // Backwards, as the next one is taken from the end.
            for (auto request = requests.rbegin(); request != requests.rend(); ++request) {
                if (request->path.empty() || request->width <= 0 || request->height <= 0) continue;
                if (FindLocked(*request) || std::find(running_.begin(), running_.end(), *request) != running_.end())
                    continue;
                queue_.push_back(*request);
            }
            if (queue_.empty() || stop_) return;
            if (workers_.empty())
                for (size_t i = 0; i < WorkerCount(); ++i) workers_.emplace_back([this]() { Work(); });
        }
        wake_.notify_all();
    }

    void UltraCanvasPictureDecodeQueue::Work() {
        std::unique_lock<std::mutex> lock(mutex_);
        for (;;) {
            wake_.wait(lock, [this]() { return stop_ || !queue_.empty(); });
            if (stop_) return;
            const Request request = std::move(queue_.back());
            queue_.pop_back();
            // Asked for twice: the same picture on two tiles.
            if (FindLocked(request) || std::find(running_.begin(), running_.end(), request) != running_.end()) continue;
            running_.push_back(request);
            const uint64_t generation = generation_;
            lock.unlock();

            Entry entry;
            entry.request = request;
            try {
                entry.pixmap = Decode(request, entry.stamp);
                if (entry.pixmap && !entry.pixmap->IsValid()) entry.pixmap = nullptr;
            } catch (const std::exception& e) {
                debugOutput << "UltraCanvasPictureDecodeQueue: " << request.path << ": " << e.what() << std::endl;
                entry.pixmap = nullptr;
            }

            lock.lock();
            running_.erase(std::find(running_.begin(), running_.end(), request));
            if (stop_) return;
            if (generation == generation_) {
                if (entry.pixmap)
                    entry.bytes = static_cast<size_t>(entry.pixmap->GetRawWidth()) * entry.pixmap->GetRawHeight() * 4;
                entry.used = ++clock_;
                bytes_ += entry.bytes;
                held_[request.path].push_back(std::move(entry));
                TrimLocked();
            }
            // Told in either case: after a Forget the view asks again.
            if (!teller_->posted.exchange(true)) {
                if (auto* app = UltraCanvasApplication::GetInstance()) {
                    app->PostToUIThread([teller = teller_]() {
                        teller->posted = false;
                        if (teller->onReady) teller->onReady();
                    });
                } else {
                    teller_->posted = false;
                }
            }
        }
    }

    void UltraCanvasPictureDecodeQueue::TrimLocked() {
        if (bytes_ <= budget_) return;
        // Down to nine tenths at once, not one picture for each that comes.
        std::vector<std::pair<uint64_t, std::string>> byAge;
        for (const auto& [path, entries] : held_)
            for (const Entry& entry : entries)
                if (entry.bytes > 0) byAge.emplace_back(entry.used, path);
        std::sort(byAge.begin(), byAge.end());
        for (const auto& [used, path] : byAge) {
            if (bytes_ <= budget_ / 10 * 9) break;
            // Never the last one: a single picture larger than the budget
            // would be decoded at every paint.
            if (used == byAge.back().first) break;
            auto file = held_.find(path);
            auto& entries = file->second;
            const auto entry = std::find_if(entries.begin(), entries.end(),
                                            [used = used](const Entry& e) { return e.used == used; });
            bytes_ -= entry->bytes;
            entries.erase(entry);
            if (entries.empty()) held_.erase(file);
        }
    }

    void UltraCanvasPictureDecodeQueue::Forget(const std::string& path) {
        std::lock_guard<std::mutex> lock(mutex_);
        const bool running = std::any_of(running_.begin(), running_.end(),
                                         [&path](const Request& r) { return r.path == path; });
        if (running) ++generation_;
        const auto file = held_.find(path);
        if (file == held_.end()) return;
        for (const Entry& entry : file->second) bytes_ -= entry.bytes;
        held_.erase(file);
    }

    void UltraCanvasPictureDecodeQueue::Clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        ++generation_;
        queue_.clear();
        held_.clear();
        bytes_ = 0;
    }

    void UltraCanvasPictureDecodeQueue::SetBudget(size_t bytes) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (budget_ == bytes) return;
        budget_ = bytes;
        TrimLocked();
    }

    size_t UltraCanvasPictureDecodeQueue::Waiting() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size() + running_.size();
    }

    size_t UltraCanvasPictureDecodeQueue::BytesHeld() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return bytes_;
    }

} // namespace UltraCanvas
