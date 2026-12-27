// core/AudioFX/AudioFXModulation.cpp
// AudioFX: effects moved by a slow oscillator - tremolo, flanger, vibrato.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include <algorithm>
#include <numbers>

namespace UltraCanvas {

using namespace AudioFXDetail;

namespace {

constexpr float FastestRateHz = 100.0f;

// The oscillator at a frame: a sine between 0 and 1.
double Swing(size_t frame, float rateHz, int sampleRate) {
    return 0.5 + 0.5 * std::sin(2.0 * std::numbers::pi * rateHz *
                                static_cast<double>(frame) / sampleRate);
}

// One channel's sample `delay` frames (a fraction too) before `frame`, on the
// line between its two neighbours. Silence before the beginning.
float DelayedSample(const std::vector<float>& samples, size_t channels, size_t frame,
                    size_t channel, double delay) {
    const double position = static_cast<double>(frame) - delay;
    if (position < 0.0) return 0.0f;
    const size_t before = static_cast<size_t>(position);
    const size_t after = std::min(before + 1, frame);   // never ahead of the sound itself
    const float fraction = static_cast<float>(position - static_cast<double>(before));
    const float first = samples[before * channels + channel];
    return first + (samples[after * channels + channel] - first) * fraction;
}

// Every sample as `original` of itself and `delayed` of a copy whose delay
// sweeps between `shortest` frames and `depthMs` more.
void MixSweepingDelay(AudioFXBuffer& buffer, float rateHz, float depthMs, double shortest,
                      float original, float delayed) {
    const std::vector<float> source = buffer.samples;
    const size_t frames = buffer.GetFrameCount();
    const size_t channels = static_cast<size_t>(buffer.channels);
    const double depthFrames = static_cast<double>(depthMs) * 0.001 * buffer.sampleRate;
    for (size_t frame = 0; frame < frames; ++frame) {
        const double delay = shortest + Swing(frame, rateHz, buffer.sampleRate) * depthFrames;
        for (size_t channel = 0; channel < channels; ++channel) {
            const size_t i = frame * channels + channel;
            buffer.samples[i] = original * source[i] +
                                delayed * DelayedSample(source, channels, frame, channel, delay);
        }
    }
}

} // namespace

AudioFXResult AudioFX_Tremolo(AudioFXBuffer& buffer, float rateHz, float depth) {
    return RunEffect("AudioFX_Tremolo", buffer,
                     { { "rateHz", rateHz, AboveZero, FastestRateHz }, { "depth", depth, 0.0f, 1.0f } }, [&] {
        const size_t frames = buffer.GetFrameCount();
        const size_t channels = static_cast<size_t>(buffer.channels);
        for (size_t frame = 0; frame < frames; ++frame) {
            const float gain = 1.0f - depth * static_cast<float>(Swing(frame, rateHz, buffer.sampleRate));
            for (size_t channel = 0; channel < channels; ++channel)
                buffer.samples[frame * channels + channel] *= gain;
        }
    });
}

AudioFXResult AudioFX_Flanger(AudioFXBuffer& buffer, float rateHz, float depthMs) {
    return RunEffect("AudioFX_Flanger", buffer,
                     { { "rateHz", rateHz, AboveZero, FastestRateHz }, { "depthMs", depthMs, 0.0f, 50.0f } },
                     [&] { MixSweepingDelay(buffer, rateHz, depthMs, 1.0, 0.7f, 0.7f); });
}

AudioFXResult AudioFX_Vibrato(AudioFXBuffer& buffer, float rateHz, float depthMs) {
    return RunEffect("AudioFX_Vibrato", buffer,
                     { { "rateHz", rateHz, AboveZero, FastestRateHz }, { "depthMs", depthMs, 0.0f, 50.0f } },
                     [&] { MixSweepingDelay(buffer, rateHz, depthMs, 0.0, 0.0f, 1.0f); });
}

} // namespace UltraCanvas
