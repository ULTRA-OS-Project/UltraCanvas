// core/UltraCanvasVideo.cpp
// UCVideoFrame resource implementation, and what is said of a missing decoder
// Author: UltraCanvas Framework

#include "UltraCanvasVideo.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "../libspecific/Video/IVideoBackend.h"
#include <cstring>

namespace UltraCanvas {

std::string DescribeMissingVideoDecoders(const std::vector<MissingVideoDecoder>& missing) {
    std::string formats, adders;
    bool picture = false;
    const auto add = [](std::string& list, const std::string& item) {
        if (item.empty() || (", " + list + ", ").find(", " + item + ", ") != std::string::npos) return;
        list += (list.empty() ? "" : ", ") + item;
    };
    for (const MissingVideoDecoder& one : missing) {
        picture = picture || !one.sound;
        add(formats, one.format);
        add(adders, one.broughtBy);
    }
    if (missing.empty()) return {};
    std::string text = picture ? TrF("This computer has no decoder for this video's format ({0}).", formats)
                               : TrF("No sound: this computer has no decoder for its format ({0}).", formats);
    if (!adders.empty()) text += " " + TrF("Installing {0} usually adds it.", adders);
    return text;
}

std::vector<MediaFormatSupport> CheckMediaFormats() {
    IVideoBackend* backend = GetVideoBackend();
    return backend ? backend->CheckFormats() : std::vector<MediaFormatSupport>{};
}

std::shared_ptr<UCVideoFrame> UCVideoFrame::FromRGBA(const uint8_t* pixels,
                                                     int width, int height,
                                                     int stride, double pts) {
    if (!pixels || width <= 0 || height <= 0) return nullptr;

    auto frame = std::make_shared<UCVideoFrame>();
    VideoFrameInfo info;
    info.width  = width;
    info.height = height;
    info.pixelFormat = VideoPixelFormat::RGBA32;
    info.stride = width * 4;          // we always store tightly packed
    info.pts = pts;

    const int srcStride = (stride > 0) ? stride : width * 4;
    auto& out = frame->MutableData();
    out.resize(static_cast<size_t>(info.stride) * height);
    for (int y = 0; y < height; ++y) {
        std::memcpy(out.data() + static_cast<size_t>(y) * info.stride,
                    pixels + static_cast<size_t>(y) * srcStride,
                    static_cast<size_t>(width) * 4);
    }
    frame->SetInfo(info);
    return frame;
}

} // namespace UltraCanvas
