// Apps/QRreader/ui/PictureReader.h
// Reads the QR codes of a picture without holding the window up: a photo
// with no code in it takes a second or two to be sure of that, and a camera
// gives a new picture before the last one has been gone over.
//
// One thread and one picture waiting: a picture asked for while another is
// being read takes the place of any that waits. The answer comes on the UI
// thread, unless the reader has gone by then.
// Version: 0.2.0 - a camera's frames
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasImage.h"
#include "UltraCanvasVideo.h"
#include "Plugins/QRCode/UltraCanvasQRCode.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace QRreader {

// Where a picture is: a file, or the bytes the clipboard had.
struct PictureSource {
    std::string path;                                       // UTF-8; empty for bytes
    std::shared_ptr<const std::vector<std::uint8_t>> bytes;

    // A picture of its own at every call, so that the one shown and the one
    // read never are the same; check IsValid.
    std::shared_ptr<UltraCanvas::UCImage> Load() const;
};

class PictureReader {
public:
    using Codes = std::vector<UltraCanvas::QRScanResult>;

    PictureReader();
    ~PictureReader();
    PictureReader(const PictureReader&) = delete;
    PictureReader& operator=(const PictureReader&) = delete;

    // A picture, gone over thoroughly: large, small, turned, light on dark.
    void Read(PictureSource source, std::function<void(Codes)> done);
    // What a camera sees now, looked at once: the next frame comes soon.
    void Read(UltraCanvas::UCVideoFramePtr frame, std::function<void(Codes)> done);

private:
    struct Job {
        std::function<Codes()> look;     // on the reader's thread
        std::function<void(Codes)> done;
    };
    void Ask(Job job);
    void Work();

    std::mutex mutex_;
    std::condition_variable wake_;
    std::optional<Job> waiting_;
    bool stopping_ = false;
    std::shared_ptr<std::atomic<bool>> alive_;
    std::thread thread_;
};

} // namespace QRreader
