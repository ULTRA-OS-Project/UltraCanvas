// include/UltraCanvasVideo.h
// Base types for cross-platform video resources (decoded frames, format metadata)
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASVIDEO_H
#define ULTRACANVASVIDEO_H

#include <cstdint>
#include <string>
#include <vector>
#include <memory>

namespace UltraCanvas {

// ===== CONTAINER FORMAT =====
enum class VideoContainer {
    Autodetect,
    MP4,        // .mp4 / .m4v  (H.264/H.265 + AAC)
    MOV,        // QuickTime
    MKV,        // Matroska
    WebM,       // VP8/VP9/AV1 + Opus/Vorbis
    AVI,
    Unknown
};

// ===== VIDEO CODEC =====
enum class VideoCodec {
    Autodetect,
    H264,       // AVC
    H265,       // HEVC
    VP8,
    VP9,
    AV1,
    MJPEG,
    Unknown
};

// ===== DECODED FRAME PIXEL FORMAT =====
// Frames handed to the UI layer are always packed 8-bit; the backend converts
// from its native (often planar YUV) format before delivery so the renderer
// only ever deals with one layout.
enum class VideoPixelFormat {
    RGBA32,     // 0xAABBGGRR little-endian word == Cairo ARGB32 premultiplied-compatible
    BGRA32      // Some capture paths deliver BGRA; recorded here for the converter
};

// ===== FRAME METADATA =====
struct VideoFrameInfo {
    int    width  = 0;
    int    height = 0;
    VideoPixelFormat pixelFormat = VideoPixelFormat::RGBA32;
    int    stride = 0;            // bytes per row (>= width*4); 0 = tightly packed
    double pts    = 0.0;          // presentation timestamp in seconds
    uint64_t frameIndex = 0;      // monotonic counter since stream start
};

// ===== STREAM-LEVEL METADATA =====
struct VideoStreamInfo {
    int    width  = 0;
    int    height = 0;
    double frameRate = 0.0;       // nominal fps
    double duration  = 0.0;       // seconds (0 for live capture)
    VideoCodec   codec     = VideoCodec::Unknown;
    VideoContainer container = VideoContainer::Unknown;
    bool   hasAudio = false;
    int    bitRate  = 0;          // bits/sec (0 if unknown)
};

// ===== MISSING DECODER =====
// A track of a video in a format nothing on this computer decodes - or the file
// itself, when its type cannot be read. Whether there is a decoder is the
// system's: GStreamer's plug-ins on Linux, the codec extensions of Windows.
struct MissingVideoDecoder {
    bool        sound = false;    // the sound's; false = the picture's
    std::string format;           // "H.264", "MPEG-4 AAC"
    std::string broughtBy;        // what usually adds it here: "gstreamer1.0-libav", or empty
};

// The same for the person watching, in the language of the program: what is
// missing and what usually adds it. Empty for an empty list.
std::string DescribeMissingVideoDecoders(const std::vector<MissingVideoDecoder>& missing);

// ===== WHAT THIS COMPUTER PLAYS =====
// A kind of video or sound file people have, and what this computer lacks for it.
struct MediaFormatSupport {
    bool sound = false;                         // sound files; false = videos
    std::string name;                           // "Windows Media", for the person
    std::string files;                          // ".wmv, .asf"; empty for a sound inside many videos
    std::vector<MissingVideoDecoder> missing;   // empty: it plays
};

// The kinds there are, videos first, asked of the system anew at each call: what was installed
// since the program started counts, and the player finds it from then on.
// Empty where the system does not say; only Linux does. Takes a moment (the
// plug-ins are looked through), so not on the UI thread; from any other.
std::vector<MediaFormatSupport> CheckMediaFormats();

// ===== THUMBNAIL REQUEST =====
// Parameters for grabbing a single representative frame (poster / thumbnail)
// from a video source without starting full playback.
struct VideoThumbnailRequest {
    double timeSeconds = -1.0;   // position to grab; < 0 = automatic (a short
                                 // way into the clip so we skip black intros)
    int    maxWidth    = 0;      // 0 = native size; otherwise the frame is
    int    maxHeight   = 0;      //   downscaled to fit within this box,
                                 //   preserving aspect ratio
};

// ===== UCVIDEOFRAME RESOURCE =====
// A single decoded RGBA frame plus its metadata. Parallels UCAudio / UCImage.
// Cheap to move; the engine recycles these between the decode thread and the
// UI thread behind a mutex.
class UCVideoFrame {
public:
    UCVideoFrame() = default;

    static std::shared_ptr<UCVideoFrame> FromRGBA(const uint8_t* pixels,
                                                  int width, int height,
                                                  int stride = 0,
                                                  double pts = 0.0);

    bool IsValid() const { return valid && !data.empty() && info.width > 0; }
    const VideoFrameInfo& GetInfo() const { return info; }
    int  GetWidth()  const { return info.width; }
    int  GetHeight() const { return info.height; }
    double GetPTS()  const { return info.pts; }

    // Packed pixel access. Row stride is GetStride(); rows are top-to-bottom.
    const uint8_t* GetData() const { return data.data(); }
    size_t GetDataSize() const { return data.size(); }
    int  GetStride() const { return info.stride; }

    // Mutable population path (used by backends decoding straight into a frame).
    std::vector<uint8_t>& MutableData() { return data; }
    void SetInfo(const VideoFrameInfo& i) { info = i; valid = true; }

private:
    VideoFrameInfo info;
    std::vector<uint8_t> data;   // RGBA32, info.stride * info.height bytes
    bool valid = false;
};

using UCVideoFramePtr = std::shared_ptr<UCVideoFrame>;

} // namespace UltraCanvas

#endif // ULTRACANVASVIDEO_H
