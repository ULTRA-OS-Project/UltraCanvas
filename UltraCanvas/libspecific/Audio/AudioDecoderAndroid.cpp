// libspecific/Audio/AudioDecoderAndroid.cpp
// Android: audio files decoded by the system through the NDK's media library
// (AMediaExtractor finds the sound in the file, AMediaCodec decodes it). It
// reads AAC in .m4a / .m4b and raw AAC (.aac), which every Android decodes,
// and Matroska audio; no library and no licence comes with it.
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#ifdef ULTRACANVAS_ENABLE_AUDIO

#include "AudioSystemDecoder.h"

#ifdef ULTRACANVAS_HAS_ANDROID_AUDIO_DECODE

#include <media/NdkMediaCodec.h>
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaFormat.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdint>

namespace UltraCanvas {
namespace AudioCodecs {

namespace {

struct ExtractorCloser { void operator()(AMediaExtractor* e) const { AMediaExtractor_delete(e); } };
struct FormatCloser { void operator()(AMediaFormat* f) const { AMediaFormat_delete(f); } };
struct CodecCloser { void operator()(AMediaCodec* c) const { AMediaCodec_delete(c); } };
using Extractor = std::unique_ptr<AMediaExtractor, ExtractorCloser>;
using Format = std::unique_ptr<AMediaFormat, FormatCloser>;
using Codec = std::unique_ptr<AMediaCodec, CodecCloser>;

// What the decoder hands out (android.media.AudioFormat's ENCODING_*)
enum : int32_t { kPcm16 = 2, kPcm8 = 3, kPcmFloat = 4, kPcm24 = 21, kPcm32 = 22 };

struct OutputType {
    int32_t encoding = kPcm16;     // what a decoder means that does not say
    int32_t rate = 0;
    int32_t channels = 0;

    // Keeps what `format` does not name
    void Read(AMediaFormat* format) {
        int32_t value = 0;
        if (AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_SAMPLE_RATE, &value)) rate = value;
        if (AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &value)) channels = value;
        if (AMediaFormat_getInt32(format, "pcm-encoding", &value)) encoding = value;
    }
    size_t SampleBytes() const {
        switch (encoding) {
            case kPcm8:     return 1;
            case kPcm16:    return 2;
            case kPcm24:    return 3;
            case kPcmFloat:
            case kPcm32:    return 4;
            default:        return 0;
        }
    }
    bool IsUsable() const { return SampleBytes() > 0 && channels > 0 && channels <= 64 && rate > 0; }
};

// By descriptor: the path form of setDataSource is for URLs, and the media
// server, which would open the path, may not read an application's own files.
bool OpenFile(AMediaExtractor* extractor, const std::string& path) {
    const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    struct stat info = {};
    const bool opened = fstat(fd, &info) == 0 && info.st_size > 0 &&
                        AMediaExtractor_setDataSourceFd(extractor, fd, 0, info.st_size) == AMEDIA_OK;
    close(fd);                     // the extractor has a duplicate of its own
    return opened;
}

// The first sound of the file, selected; null when it has none.
Format SelectAudio(AMediaExtractor* extractor, std::string& mimeType) {
    const size_t tracks = AMediaExtractor_getTrackCount(extractor);
    for (size_t i = 0; i < tracks; ++i) {
        Format format(AMediaExtractor_getTrackFormat(extractor, i));
        const char* mime = nullptr;
        if (!format || !AMediaFormat_getString(format.get(), AMEDIAFORMAT_KEY_MIME, &mime) || !mime) continue;
        if (std::strncmp(mime, "audio/", 6) != 0) continue;
        mimeType = mime;
        if (AMediaExtractor_selectTrack(extractor, i) != AMEDIA_OK) return nullptr;
        return format;
    }
    return nullptr;
}

// Returns false when the sound gets too long to hold.
bool AppendSamples(const uint8_t* data, size_t bytes, const OutputType& type, std::vector<float>& out) {
    const size_t width = type.SampleBytes();
    const size_t channels = static_cast<size_t>(type.channels);
    const size_t count = bytes / (width * channels) * channels;
    if (out.size() + count > kMaxDecodedSamples) return false;
    const size_t start = out.size();
    out.resize(start + count);
    float* to = out.data() + start;
    if (type.encoding == kPcmFloat) {
        std::memcpy(to, data, count * sizeof(float));
        return true;
    }
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* p = data + i * width;
        switch (type.encoding) {
            case kPcm8:                          // unsigned, as in a WAV
                to[i] = static_cast<float>(static_cast<int>(p[0]) - 128) / 128.0f;
                break;
            case kPcm16: {
                int16_t v;
                std::memcpy(&v, p, sizeof(v));
                to[i] = v / 32768.0f;
                break;
            }
            case kPcm24: {
                const uint32_t v = (static_cast<uint32_t>(p[0]) << 8) | (static_cast<uint32_t>(p[1]) << 16) |
                                   (static_cast<uint32_t>(p[2]) << 24);
                to[i] = static_cast<float>(static_cast<int32_t>(v) / 2147483648.0);
                break;
            }
            default: {
                int32_t v;
                std::memcpy(&v, p, sizeof(v));
                to[i] = static_cast<float>(v / 2147483648.0);
                break;
            }
        }
    }
    return true;
}

// Compressed sound into every buffer the decoder has free. False once the
// file is at its end and the decoder has been told so.
bool FeedDecoder(AMediaExtractor* extractor, AMediaCodec* codec) {
    for (;;) {
        const ssize_t index = AMediaCodec_dequeueInputBuffer(codec, 0);
        if (index < 0) return true;
        size_t capacity = 0;
        uint8_t* buffer = AMediaCodec_getInputBuffer(codec, static_cast<size_t>(index), &capacity);
        const ssize_t size = buffer ? AMediaExtractor_readSampleData(extractor, buffer, capacity) : -1;
        if (size < 0) {
            AMediaCodec_queueInputBuffer(codec, static_cast<size_t>(index), 0, 0, 0,
                                         AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
            return false;
        }
        const int64_t time = std::max<int64_t>(0, AMediaExtractor_getSampleTime(extractor));
        AMediaCodec_queueInputBuffer(codec, static_cast<size_t>(index), 0, static_cast<size_t>(size),
                                     static_cast<uint64_t>(time), 0);
        AMediaExtractor_advance(extractor);
    }
}

bool HasDecoder(const char* mimeType) {
    return Codec(AMediaCodec_createDecoderByType(mimeType)) != nullptr;
}

} // namespace

std::shared_ptr<UCAudio> SystemDecode(const std::string& path) {
    Extractor extractor(AMediaExtractor_new());
    if (!extractor || !OpenFile(extractor.get(), path)) return nullptr;
    std::string mimeType;
    const Format track = SelectAudio(extractor.get(), mimeType);
    if (!track) return nullptr;

    Codec codec(AMediaCodec_createDecoderByType(mimeType.c_str()));
    if (!codec || AMediaCodec_configure(codec.get(), track.get(), nullptr, nullptr, 0) != AMEDIA_OK ||
        AMediaCodec_start(codec.get()) != AMEDIA_OK)
        return nullptr;

    // What the file says, until the decoder says better: HE-AAC has twice the
    // rate its header names. "pcm-encoding" in the file's format is the
    // file's own sample size, not what comes out.
    OutputType type;
    type.Read(track.get());
    type.encoding = kPcm16;

    using Clock = std::chrono::steady_clock;
    constexpr auto kStalled = std::chrono::seconds(10);     // a wedged decoder must not hold the caller
    auto lastProgress = Clock::now();
    std::vector<float> samples;
    bool feeding = true;
    for (;;) {
        if (feeding) feeding = FeedDecoder(extractor.get(), codec.get());
        AMediaCodecBufferInfo info = {};
        const ssize_t index = AMediaCodec_dequeueOutputBuffer(codec.get(), &info, 10000);   // microseconds
        if (index == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
            const Format format(AMediaCodec_getOutputFormat(codec.get()));
            OutputType now = type;
            if (format) now.Read(format.get());
            // Sound that changes its rate or channels later on ends here
            if (!samples.empty() && (now.rate != type.rate || now.channels != type.channels)) break;
            type = now;
            lastProgress = Clock::now();
            continue;
        }
        if (index == AMEDIACODEC_INFO_TRY_AGAIN_LATER || index == AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED) {
            if (Clock::now() - lastProgress > kStalled) break;
            continue;
        }
        if (index < 0) break;      // an error in the middle of a file keeps what was decoded before it
        lastProgress = Clock::now();
        size_t capacity = 0;
        const uint8_t* data = AMediaCodec_getOutputBuffer(codec.get(), static_cast<size_t>(index), &capacity);
        bool fits = true;
        if (data && info.size > 0 && info.offset >= 0 &&
            static_cast<size_t>(info.offset) + static_cast<size_t>(info.size) <= capacity)
            fits = type.IsUsable() && AppendSamples(data + info.offset, static_cast<size_t>(info.size), type, samples);
        const bool ended = (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) != 0;
        AMediaCodec_releaseOutputBuffer(codec.get(), static_cast<size_t>(index), false);
        if (ended || !fits) break;
    }
    AMediaCodec_stop(codec.get());

    const size_t dot = path.find_last_of('.');
    return MakeFloatAudio(samples, type.rate, type.channels,
                          AudioFormatFromExtension(dot == std::string::npos ? std::string() : path.substr(dot + 1)));
}

bool SystemDecodes(PlatformAudio kind) {
    switch (kind) {
        case PlatformAudio::AAC:          return HasDecoder("audio/mp4a-latm");
        case PlatformAudio::WindowsMedia: return false;     // no Android has to; a few phones do
        case PlatformAudio::Matroska:     return true;      // the extractor's own, since Android 3
    }
    return false;
}

const char* SystemDecoderName() { return "MediaCodec"; }

} // namespace AudioCodecs
} // namespace UltraCanvas

#endif // ULTRACANVAS_HAS_ANDROID_AUDIO_DECODE
#endif // ULTRACANVAS_ENABLE_AUDIO
