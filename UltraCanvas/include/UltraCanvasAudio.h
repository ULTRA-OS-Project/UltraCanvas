// include/UltraCanvasAudio.h
// Base interface for cross-platform audio resources (PCM buffers, format metadata)
// Author: UltraCanvas Framework
#pragma once
#ifndef ULTRACANVASAUDIO_H
#define ULTRACANVASAUDIO_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <memory>

namespace UltraCanvas {

// ===== AUDIO FORMAT =====
enum class AudioFormat {
    Autodetect,
    WAV,
    MP3,
    OGG,        // Vorbis
    FLAC,
    AAC,
    Opus,
    PCM,        // Raw PCM (no container)
    Unknown
};

// Map a file extension ("flac", ".OGG", "oga", "m4a", ...) to the matching
// AudioFormat. Case-insensitive, leading dot optional. Extensions that no
// AudioFormat covers return AudioFormat::Unknown.
AudioFormat AudioFormatFromExtension(const std::string& extension);

// ===== AUDIO SAMPLE TYPE =====
enum class AudioSampleType {
    PCM_S16,    // 16-bit signed integer (most common)
    PCM_S24,    // 24-bit signed integer
    PCM_S32,    // 32-bit signed integer
    PCM_F32     // 32-bit float (-1.0..1.0)
};

// ===== A DECODER THIS COMPUTER LACKS =====
struct MissingAudioDecoder {
    std::string format;     // "Monkey's Audio"; empty when that is not why a file did not open
    std::string package;    // what usually adds it, "gstreamer1.0-libav"; empty where that is not known
};

// ===== AUDIO BUFFER DESCRIPTION =====
struct AudioBufferInfo {
    int sampleRate = 44100;
    int channels = 2;
    AudioSampleType sampleType = AudioSampleType::PCM_S16;
    size_t frameCount = 0;     // Frames = samples per channel
    double durationSeconds = 0.0;

    size_t BytesPerSample() const;
    size_t BytesPerFrame() const { return BytesPerSample() * channels; }
    size_t TotalBytes() const { return BytesPerFrame() * frameCount; }
};

// ===== UCAUDIO RESOURCE =====
// Holds a decoded PCM buffer plus its metadata. Parallels UCImage.
class UCAudio {
public:
    UCAudio() = default;
    ~UCAudio() = default;

    // Loading
    static std::shared_ptr<UCAudio> LoadFromFile(const std::string& filePath,
                                                 AudioFormat hint = AudioFormat::Autodetect);
    static std::shared_ptr<UCAudio> LoadFromMemory(const uint8_t* data, size_t size,
                                                   AudioFormat hint = AudioFormat::Autodetect);
    static std::shared_ptr<UCAudio> FromRawPCM(const void* samples, size_t bytes,
                                               const AudioBufferInfo& info);

    // Saving (WAV always available; encoded formats require encoder plugin)
    bool SaveToFile(const std::string& filePath, AudioFormat format = AudioFormat::WAV) const;

    // Accessors
    bool IsValid() const { return valid && !data.empty(); }
    const AudioBufferInfo& GetInfo() const { return info; }
    double GetDuration() const { return info.durationSeconds; }
    int GetSampleRate() const { return info.sampleRate; }
    int GetChannels() const { return info.channels; }
    AudioFormat GetSourceFormat() const { return sourceFormat; }
    const std::string& GetSourcePath() const { return sourcePath; }

    // Raw PCM access (read-only)
    const uint8_t* GetData() const { return data.data(); }
    size_t GetDataSize() const { return data.size(); }

    // Allow recorders to populate the buffer in-place
    std::vector<uint8_t>& MutableData() { return data; }
    void SetInfo(const AudioBufferInfo& i) { info = i; valid = true; }
    void SetSourceFormat(AudioFormat f) { sourceFormat = f; }
    void SetSourcePath(const std::string& p) { sourcePath = p; }

private:
    AudioBufferInfo info;
    AudioFormat sourceFormat = AudioFormat::Unknown;
    std::string sourcePath;
    std::vector<uint8_t> data;
    bool valid = false;
};

// ===== STREAM DECODER =====
// MP3 decoded while it is still coming in, for audio that has no end and no
// length - an internet radio. The bytes are pulled through a function, the
// samples come out as interleaved float at the rate and channel count asked
// for, ready for UltraCanvasAudioPlayer::PushSinkFrames. For one worker
// thread: Open and ReadFrames wait as long as the function does.
class UCAudioStreamDecoder {
public:
    // Writes up to `wanted` bytes to `out` and returns how many, waiting for
    // at least one; 0 ends the stream.
    using ReadBytes = std::function<size_t(uint8_t* out, size_t wanted)>;

    // Reads the stream's start. nullptr when it is not MP3, ends there, or
    // the build has no audio.
    static std::unique_ptr<UCAudioStreamDecoder> Open(ReadBytes read, int sampleRate = 48000, int channels = 2);

    virtual ~UCAudioStreamDecoder() = default;
    // Up to `frames` frames (a sample for each channel) into `out`; fewer only
    // at the stream's end.
    virtual size_t ReadFrames(float* out, size_t frames) = 0;
};

} // namespace UltraCanvas

#endif // ULTRACANVASAUDIO_H
