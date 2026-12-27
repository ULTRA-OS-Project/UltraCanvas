// core/UltraCanvasAudioFXBridge.cpp
// UCAudio to AudioFXBuffer and back, and sound files read and written for the
// AudioFX module.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraCanvasAudioFXBridge.h"
#include "UltraCanvasAudioDevices.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasMediaCodecRegistry.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

namespace UltraCanvas {

namespace {

// A sample as a whole number of `fullScale` steps, clipped to what the type
// holds. Reading divides by the same number, so a sample that no effect
// touched comes back as it was.
int32_t ToInteger(float sample, double fullScale) {
    if (!std::isfinite(sample)) return 0;
    return static_cast<int32_t>(std::llround(
        std::clamp(static_cast<double>(sample) * fullScale, -fullScale, fullScale - 1.0)));
}

constexpr double FullScale16 = 32768.0;
constexpr double FullScale24 = 8388608.0;
constexpr double FullScale32 = 2147483648.0;

std::string LowerExtension(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    const size_t slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return {};
    std::string extension = path.substr(dot + 1);
    for (char& c : extension)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return extension;
}

} // namespace

AudioFXResult AudioFX_FromAudio(const UCAudio& audio, AudioFXBuffer& buffer) {
    const AudioBufferInfo& info = audio.GetInfo();
    if (!audio.IsValid() || info.sampleRate <= 0 || info.channels <= 0) {
        return AudioFXResult::Error(AudioFXResultCode::EmptyBuffer,
                                    "AudioFX_FromAudio: there is no sound in it");
    }
    // No more than the bytes that are there, whatever the description says.
    const size_t channels = static_cast<size_t>(info.channels);
    const size_t frames = std::min(info.frameCount, audio.GetDataSize() / info.BytesPerFrame());
    if (frames == 0) {
        return AudioFXResult::Error(AudioFXResultCode::EmptyBuffer,
                                    "AudioFX_FromAudio: there is no sound in it");
    }

    AudioFXBuffer converted;
    converted.sampleRate = info.sampleRate;
    converted.channels = info.channels;
    try {
        converted.samples.resize(frames * channels);
    } catch (const std::bad_alloc&) {
        return AudioFXResult::Error(AudioFXResultCode::OutOfMemory,
                                    "AudioFX_FromAudio: not enough memory");
    }
    const uint8_t* bytes = audio.GetData();
    std::vector<float>& samples = converted.samples;
    switch (info.sampleType) {
        case AudioSampleType::PCM_S16:
            for (size_t i = 0; i < samples.size(); ++i) {
                int16_t value;
                std::memcpy(&value, bytes + i * sizeof(value), sizeof(value));
                samples[i] = static_cast<float>(value / FullScale16);
            }
            break;
        case AudioSampleType::PCM_S24:
            for (size_t i = 0; i < samples.size(); ++i) {
                const uint8_t* p = bytes + i * 3;
                int32_t value = p[0] | (p[1] << 8) | (p[2] << 16);
                if (value & 0x800000) value -= 0x1000000;
                samples[i] = static_cast<float>(value / FullScale24);
            }
            break;
        case AudioSampleType::PCM_S32:
            for (size_t i = 0; i < samples.size(); ++i) {
                int32_t value;
                std::memcpy(&value, bytes + i * sizeof(value), sizeof(value));
                samples[i] = static_cast<float>(value / FullScale32);
            }
            break;
        case AudioSampleType::PCM_F32:
            std::memcpy(samples.data(), bytes, samples.size() * sizeof(float));
            break;
    }
    buffer = std::move(converted);
    return AudioFXResult::Ok();
}

std::shared_ptr<UCAudio> AudioFX_ToAudio(const AudioFXBuffer& buffer, AudioSampleType sampleType) {
    if (!buffer.IsValid()) return nullptr;
    AudioBufferInfo info;
    info.sampleRate = buffer.sampleRate;
    info.channels = buffer.channels;
    info.sampleType = sampleType;
    info.frameCount = buffer.GetFrameCount();
    info.durationSeconds = buffer.GetDuration();

    const std::vector<float>& samples = buffer.samples;
    std::vector<uint8_t> bytes(samples.size() * info.BytesPerSample());
    switch (sampleType) {
        case AudioSampleType::PCM_S16:
            for (size_t i = 0; i < samples.size(); ++i) {
                const int16_t value = static_cast<int16_t>(ToInteger(samples[i], FullScale16));
                std::memcpy(&bytes[i * sizeof(value)], &value, sizeof(value));
            }
            break;
        case AudioSampleType::PCM_S24:
            for (size_t i = 0; i < samples.size(); ++i) {
                const uint32_t value = static_cast<uint32_t>(ToInteger(samples[i], FullScale24));
                bytes[i * 3] = static_cast<uint8_t>(value);
                bytes[i * 3 + 1] = static_cast<uint8_t>(value >> 8);
                bytes[i * 3 + 2] = static_cast<uint8_t>(value >> 16);
            }
            break;
        case AudioSampleType::PCM_S32:
            for (size_t i = 0; i < samples.size(); ++i) {
                const int32_t value = ToInteger(samples[i], FullScale32);
                std::memcpy(&bytes[i * sizeof(value)], &value, sizeof(value));
            }
            break;
        case AudioSampleType::PCM_F32:
            std::memcpy(bytes.data(), samples.data(), bytes.size());
            break;
    }

    auto audio = std::make_shared<UCAudio>();
    audio->MutableData() = std::move(bytes);
    audio->SetInfo(info);
    audio->SetSourceFormat(AudioFormat::PCM);
    return audio;
}

AudioFXResult AudioFX_Load(const std::string& path, AudioFXBuffer& buffer) {
    const std::shared_ptr<UCAudio> audio = UCAudio::LoadFromFile(path);
    if (!audio || !audio->IsValid()) {
        if (!UltraCanvasAudioDevices::IsAvailable()) {
            return AudioFXResult::Error(AudioFXResultCode::NotSupported,
                                        "AudioFX_Load: this build decodes no sound files");
        }
        return AudioFXResult::Error(AudioFXResultCode::IoError, "AudioFX_Load: cannot read " + path);
    }
    return AudioFX_FromAudio(*audio, buffer);
}

AudioFXResult AudioFX_Save(const AudioFXBuffer& buffer, const std::string& path) {
    const std::shared_ptr<UCAudio> audio = AudioFX_ToAudio(buffer);
    if (!audio) {
        return AudioFXResult::Error(AudioFXResultCode::EmptyBuffer,
                                    "AudioFX_Save: the buffer holds no sound");
    }
    std::string error;
    if (UltraCanvasFileLoader::SaveAudio(*audio, path, error)) return AudioFXResult::Ok();
    return AudioFXResult::Error(CanEncodeMediaExtension(MediaCodecKind::Audio, LowerExtension(path))
                                    ? AudioFXResultCode::IoError
                                    : AudioFXResultCode::NotSupported,
                                "AudioFX_Save: " + error);
}

} // namespace UltraCanvas
