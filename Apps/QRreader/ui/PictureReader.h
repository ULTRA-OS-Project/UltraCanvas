// Apps/QRreader/ui/PictureReader.h
// Reads the QR codes of a picture without holding the window up: a photo
// with no code in it takes a second or two to be sure of that.
//
// One thread and one picture waiting: a picture asked for while another is
// being read takes the place of any that waits. The answer comes on the UI
// thread, unless the reader has gone by then.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasImage.h"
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

    void Read(PictureSource source, std::function<void(Codes)> done);

private:
    struct Job {
        PictureSource source;
        std::function<void(Codes)> done;
    };
    void Work();

    std::mutex mutex_;
    std::condition_variable wake_;
    std::optional<Job> waiting_;
    bool stopping_ = false;
    std::shared_ptr<std::atomic<bool>> alive_;
    std::thread thread_;
};

} // namespace QRreader
