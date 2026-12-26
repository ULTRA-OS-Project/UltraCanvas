// core/AudioFX/AudioFXDistortion.cpp
// AudioFX: saturation and bit crush.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include <algorithm>

namespace UltraCanvas {

using namespace AudioFXDetail;

AudioFXResult AudioFX_Saturation(AudioFXBuffer& buffer, float drive) {
    return RunEffect("AudioFX_Saturation", buffer, { { "drive", drive, AboveZero, 100.0f } }, [&] {
        const float peakBefore = AudioFX_GetPeak(buffer);
        for (float& sample : buffer.samples) sample = std::tanh(drive * sample);
        const float peakAfter = AudioFX_GetPeak(buffer);
        if (peakAfter > 0.0f) Scale(buffer, peakBefore / peakAfter);
    });
}

AudioFXResult AudioFX_BitCrush(AudioFXBuffer& buffer, int bits, int downsample) {
    return RunEffect("AudioFX_BitCrush", buffer,
                     { { "bits", static_cast<float>(bits), 2.0f, 24.0f },
                       { "downsample", static_cast<float>(downsample), 1.0f, 1000.0f } }, [&] {
        const size_t frames = buffer.GetFrameCount();
        const size_t channels = static_cast<size_t>(buffer.channels);
        const size_t hold = static_cast<size_t>(downsample);
        // The values a signed integer of that many bits takes: zero is one of
        // them, so silence stays silent.
        const float steps = static_cast<float>(1 << (bits - 1));
        for (size_t frame = 0; frame < frames; ++frame) {
            const size_t taken = frame - frame % hold;
            for (size_t channel = 0; channel < channels; ++channel) {
                float& sample = buffer.samples[frame * channels + channel];
                sample = taken == frame
                             ? std::clamp(std::round(sample * steps), -steps, steps - 1.0f) / steps
                             : buffer.samples[taken * channels + channel];
            }
        }
    });
}

} // namespace UltraCanvas
