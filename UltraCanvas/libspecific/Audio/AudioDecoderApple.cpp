// libspecific/Audio/AudioDecoderApple.cpp
// macOS and iOS: audio files decoded by the system's AudioToolbox
// (ExtAudioFile). It reads AAC and Apple Lossless in .m4a / .m4b, raw AAC
// (.aac), and the compressed AIFF-C and CAF files miniaudio leaves; no
// library and no licence comes with it. Plain C++: the API is C.
// Author: UltraCanvas Framework

#ifdef ULTRACANVAS_ENABLE_AUDIO

#include "AudioSystemDecoder.h"

#ifdef ULTRACANVAS_HAS_AUDIOTOOLBOX_DECODE

#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>

#include <algorithm>

namespace UltraCanvas {
namespace AudioCodecs {

namespace {

struct AudioFileCloser {
    ExtAudioFileRef file = nullptr;
    ~AudioFileCloser() { if (file) ExtAudioFileDispose(file); }
};

} // namespace

std::shared_ptr<UCAudio> SystemDecode(const std::string& path) {
    // A path of bytes, not a URL string: a '#' or '%' in a name is a character
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(
            nullptr, reinterpret_cast<const UInt8*>(path.data()), static_cast<CFIndex>(path.size()), false);
    if (!url) return nullptr;
    AudioFileCloser source;
    const OSStatus opened = ExtAudioFileOpenURL(url, &source.file);
    CFRelease(url);
    if (opened != noErr || !source.file) return nullptr;

    AudioStreamBasicDescription stored = {};
    UInt32 size = sizeof(stored);
    if (ExtAudioFileGetProperty(source.file, kExtAudioFileProperty_FileDataFormat, &size, &stored) != noErr)
        return nullptr;
    if (stored.mChannelsPerFrame == 0 || stored.mChannelsPerFrame > 64 || stored.mSampleRate < 1.0) return nullptr;

    // Interleaved float at the file's own rate and channel count
    const UInt32 channels = stored.mChannelsPerFrame;
    AudioStreamBasicDescription wanted = {};
    wanted.mSampleRate = stored.mSampleRate;
    wanted.mFormatID = kAudioFormatLinearPCM;
    wanted.mFormatFlags = static_cast<AudioFormatFlags>(kAudioFormatFlagIsFloat) |
                          static_cast<AudioFormatFlags>(kAudioFormatFlagsNativeEndian) |
                          static_cast<AudioFormatFlags>(kAudioFormatFlagIsPacked);
    wanted.mBitsPerChannel = 32;
    wanted.mChannelsPerFrame = channels;
    wanted.mBytesPerFrame = channels * static_cast<UInt32>(sizeof(float));
    wanted.mFramesPerPacket = 1;
    wanted.mBytesPerPacket = wanted.mBytesPerFrame;
    if (ExtAudioFileSetProperty(source.file, kExtAudioFileProperty_ClientDataFormat, sizeof(wanted), &wanted) != noErr)
        return nullptr;

    std::vector<float> samples;
    SInt64 frames = 0;
    size = sizeof(frames);
    if (ExtAudioFileGetProperty(source.file, kExtAudioFileProperty_FileLengthFrames, &size, &frames) == noErr &&
        frames > 0 && static_cast<UInt64>(frames) < kMaxDecodedSamples / channels)
        samples.reserve(static_cast<size_t>(frames) * channels);

    constexpr UInt32 kChunkFrames = 8192;
    std::vector<float> chunk(static_cast<size_t>(kChunkFrames) * channels);
    for (;;) {
        AudioBufferList list;
        list.mNumberBuffers = 1;
        list.mBuffers[0].mNumberChannels = channels;
        list.mBuffers[0].mDataByteSize = static_cast<UInt32>(chunk.size() * sizeof(float));
        list.mBuffers[0].mData = chunk.data();
        UInt32 read = kChunkFrames;
        // An error in the middle of a file keeps what was decoded before it
        if (ExtAudioFileRead(source.file, &read, &list) != noErr || read == 0) break;
        const size_t count = static_cast<size_t>(std::min(read, kChunkFrames)) * channels;
        if (samples.size() + count > kMaxDecodedSamples) break;
        samples.insert(samples.end(), chunk.begin(), chunk.begin() + static_cast<std::ptrdiff_t>(count));
    }

    const size_t dot = path.find_last_of('.');
    return MakeFloatAudio(samples, static_cast<int>(stored.mSampleRate + 0.5), static_cast<int>(channels),
                          AudioFormatFromExtension(dot == std::string::npos ? std::string() : path.substr(dot + 1)));
}

bool SystemDecodes(PlatformAudio kind) {
    // AAC belongs to every macOS and iOS; Windows Media and Matroska to none,
    // and the rarer ones are not asked about
    return kind == PlatformAudio::AAC;
}

const char* SystemDecoderName() { return "AudioToolbox"; }

} // namespace AudioCodecs
} // namespace UltraCanvas

#endif // ULTRACANVAS_HAS_AUDIOTOOLBOX_DECODE
#endif // ULTRACANVAS_ENABLE_AUDIO
