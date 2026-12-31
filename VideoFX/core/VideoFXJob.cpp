// VideoFX/core/VideoFXJob.cpp
// VideoFXExportJob - VideoFX_Export on a worker thread, polled by the UI.
// Backend-independent: also built when FFmpeg is absent.
// Author: UltraCanvas Framework

#include "VideoFX/VideoFX.h"

namespace VideoFX {

VideoFXExportJob::~VideoFXExportJob() {
    Cancel();
    if (worker.joinable()) worker.join();
}

bool VideoFXExportJob::Start(std::vector<VideoFXSegment> segments, std::string outputPath,
                             VideoFXExportSettings settings) {
    if (running.load()) return false;
    if (worker.joinable()) worker.join();
    cancelRequested = false;
    progress = 0.0;
    result = VideoFXResult::Ok;
    {
        std::lock_guard<std::mutex> lock(errorMutex);
        error.clear();
    }
    running = true;
    // The host's text renderer runs here, on the caller's thread, never on
    // the export's own: a renderer on a UI toolkit works from the UI thread
    VideoFX_DrawTextOverlays(segments, settings.height);
    worker = std::thread([this, segments = std::move(segments), outputPath = std::move(outputPath),
                          settings = std::move(settings)]() {
        const VideoFXResult r = VideoFX_Export(segments, outputPath, settings, [this](double fraction) {
            progress = fraction;
            return !cancelRequested.load();
        });
        {
            std::lock_guard<std::mutex> lock(errorMutex);
            error = r == VideoFXResult::Ok ? std::string() : VideoFX_GetLastError();
        }
        result = r;
        running = false;
    });
    return true;
}

void VideoFXExportJob::Cancel() { cancelRequested = true; }

VideoFXResult VideoFXExportJob::Wait() {
    if (worker.joinable()) worker.join();
    return result.load();
}

std::string VideoFXExportJob::GetError() const {
    std::lock_guard<std::mutex> lock(errorMutex);
    return error;
}

} // namespace VideoFX
