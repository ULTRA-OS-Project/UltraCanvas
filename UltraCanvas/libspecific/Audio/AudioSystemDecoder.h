// libspecific/Audio/AudioSystemDecoder.h
// The operating system's own audio decoder, for the formats no in-tree codec
// reads (AAC in .m4a / .aac first of all). One implementation per platform,
// none of which adds a library to a package or a licence to it:
//   Linux        GStreamer        AudioCodecsAAC.cpp      ULTRACANVAS_HAS_GST_AUDIO_DECODE
//   Windows      Media Foundation AudioDecoderWindows.cpp ULTRACANVAS_HAS_MF_AUDIO_DECODE
//   macOS, iOS   AudioToolbox     AudioDecoderApple.cpp   ULTRACANVAS_HAS_AUDIOTOOLBOX_DECODE
//   Android      MediaCodec       AudioDecoderAndroid.cpp ULTRACANVAS_HAS_ANDROID_AUDIO_DECODE
// Internal to libspecific/Audio: the framework reaches it through
// AudioCodecs::TryDecodePlatform, PlatformDecodes and PlatformDecoderName
// (AudioCodecsExtra.h).
// Version: 0.1.1 - Android
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#pragma once

#include "AudioCodecsExtra.h"

#include <cstring>
#include <memory>
#include <string>
#include <vector>

#if defined(ULTRACANVAS_HAS_GST_AUDIO_DECODE) || defined(ULTRACANVAS_HAS_MF_AUDIO_DECODE) || \
    defined(ULTRACANVAS_HAS_AUDIOTOOLBOX_DECODE) || defined(ULTRACANVAS_HAS_ANDROID_AUDIO_DECODE)
#define ULTRACANVAS_HAS_SYSTEM_AUDIO_DECODER 1
#endif

namespace UltraCanvas {
namespace AudioCodecs {

// Refuse absurd decode jobs rather than growing the buffer until the process
// dies: 4 hours of 48 kHz stereo float is a little over 5 GB, so this caps a
// decode at roughly a gigabyte of PCM.
constexpr size_t kMaxDecodedSamples = 256u * 1024u * 1024u;

// Wrap an interleaved float buffer as a UCAudio.
inline std::shared_ptr<UCAudio> MakeFloatAudio(const std::vector<float>& samples, int rate, int channels,
                                               AudioFormat sourceFormat) {
    if (channels <= 0 || rate <= 0 || samples.empty()) return nullptr;

    AudioBufferInfo info;
    info.sampleRate = rate;
    info.channels = channels;
    info.sampleType = AudioSampleType::PCM_F32;
    info.frameCount = samples.size() / static_cast<size_t>(channels);
    info.durationSeconds = static_cast<double>(info.frameCount) / rate;
    if (info.frameCount == 0) return nullptr;

    auto audio = std::make_shared<UCAudio>();
    audio->MutableData().resize(info.frameCount * info.BytesPerFrame());
    std::memcpy(audio->MutableData().data(), samples.data(), audio->MutableData().size());
    audio->SetInfo(info);
    audio->SetSourceFormat(sourceFormat);
    return audio;
}

#ifdef ULTRACANVAS_HAS_SYSTEM_AUDIO_DECODER
// Decode `path` with the system's decoder; null when it cannot read the file.
std::shared_ptr<UCAudio> SystemDecode(const std::string& path);

// Ask the system whether it decodes this kind. Called once per kind, the
// answer is kept (PlatformDecodes).
bool SystemDecodes(PlatformAudio kind);

// "GStreamer", "Media Foundation", "AudioToolbox", "MediaCodec"
const char* SystemDecoderName();
#endif

} // namespace AudioCodecs
} // namespace UltraCanvas
