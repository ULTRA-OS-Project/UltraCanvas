// core/AudioFX/AudioFXWindows.h
// A sound as frequencies: one short window of it at a time, for the effects that
// work on those. Private to the AudioFX module.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "AudioFXInternal.h"

#include "../../libspecific/FFT/kiss_fftr.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <numbers>

namespace UltraCanvas {
namespace AudioFXDetail {

struct TransformFree {
    void operator()(kiss_fftr_state* state) const { kiss_fftr_free(state); }
};
using Transform = std::unique_ptr<kiss_fftr_state, TransformFree>;

inline Transform MakeTransform(size_t frames, bool inverse) {
    Transform transform(kiss_fftr_alloc(static_cast<int>(frames), inverse ? 1 : 0, nullptr, nullptr));
    if (!transform) throw std::bad_alloc();
    return transform;
}

// One window of every channel, as frequencies.
class WindowReader {
public:
    // Both numbers are even. A transform longer than the window leaves room
    // behind it, for an effect that moves things about in the window.
    WindowReader(const AudioFXBuffer& sound, size_t frames, size_t framesOfTransform)
        : buffer(sound), windowFrames(frames), transformFrames(framesOfTransform), bandCount(transformFrames / 2 + 1),
          forward(MakeTransform(transformFrames, false)), shape(windowFrames), line(transformFrames),
          spectra(static_cast<size_t>(sound.channels), std::vector<kiss_fft_cpx>(bandCount)) {
        for (size_t i = 0; i < windowFrames; ++i) {   // a Hann window
            shape[i] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) /
                                                               static_cast<double>(windowFrames)));
        }
    }

    // The window that begins at `start`, which may be before the sound or reach
    // beyond it: there is silence.
    void Read(std::int64_t start) {
        const size_t channels = spectra.size();
        const std::int64_t length = static_cast<std::int64_t>(windowFrames);
        const std::int64_t end = static_cast<std::int64_t>(buffer.GetFrameCount()) - start;
        const size_t from = static_cast<size_t>(std::clamp<std::int64_t>(-start, 0, length));
        const size_t to = static_cast<size_t>(std::clamp<std::int64_t>(end, 0, length));
        for (size_t channel = 0; channel < channels; ++channel) {
            std::fill(line.begin(), line.end(), 0.0f);
            if (from < to) {
                const float* sample = &buffer.samples[static_cast<size_t>(start + static_cast<std::int64_t>(from)) *
                                                          channels + channel];
                for (size_t i = from; i < to; ++i, sample += channels) line[i] = shape[i] * Mended(*sample);
            }
            kiss_fftr(forward.get(), line.data(), spectra[channel].data());
        }
    }

    float PowerAt(size_t channel, size_t band) const {
        const kiss_fft_cpx& value = spectra[channel][band];
        return value.r * value.r + value.i * value.i;
    }

    const AudioFXBuffer& buffer;
    const size_t windowFrames;
    const size_t transformFrames;
    const size_t bandCount;
    Transform forward;
    std::vector<float> shape;
    std::vector<float> line;
    std::vector<std::vector<kiss_fft_cpx>> spectra;   // of each channel
};

} // namespace AudioFXDetail
} // namespace UltraCanvas
