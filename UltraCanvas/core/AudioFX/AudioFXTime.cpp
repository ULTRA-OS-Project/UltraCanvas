// core/AudioFX/AudioFXTime.cpp
// AudioFX: the tape-style speed change and playing backwards.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include <algorithm>
#include <numbers>

namespace UltraCanvas {

using namespace AudioFXDetail;

namespace {

// The value of a sound between two of its samples: a sine-cardinal under a
// Kaiser window, 16 of its waves on each side. Played faster, the sound's
// treble moves above what the sample rate can hold, and would come back as
// tones that were never there; the kernel is stretched by the factor then,
// which takes that treble out first. (Drawing a line between the two samples
// keeps those tones.)
class Resampler {
public:
    explicit Resampler(double factor) {
        const double stretch = std::max(factor, 1.0);
        // A multiple of eight weights, so that the sum below runs in lanes.
        half = static_cast<size_t>(std::ceil(WavesPerSide * stretch / 4.0)) * 4;
        // The weights for this many places between two samples, the nearest of
        // which is taken: at most 1/8192 of a sample off, about 70 dB down. A
        // stretched kernel changes more slowly and needs fewer.
        phases = static_cast<size_t>(std::ceil(PhasesUnstretched / stretch));
        weights.resize((phases + 1) * 2 * half);
        for (size_t phase = 0; phase <= phases; ++phase) {
            float* row = &weights[phase * 2 * half];
            const double fraction = static_cast<double>(phase) / static_cast<double>(phases);
            double sum = 0.0;
            for (size_t k = 0; k < 2 * half; ++k) {
                const double distance = static_cast<double>(k) - static_cast<double>(half - 1) - fraction;
                const double weight = Weight(distance, stretch);
                row[k] = static_cast<float>(weight);
                sum += weight;
            }
            // A constant level comes out as that level.
            for (size_t k = 0; k < 2 * half; ++k)
                row[k] = static_cast<float>(static_cast<double>(row[k]) / sum);
        }
    }

    size_t GetPadding() const { return half; }

    // The sound at `position`, in a channel with GetPadding() frames of
    // silence in front and behind.
    float At(const std::vector<float>& padded, double position) const {
        const size_t frame = static_cast<size_t>(position);
        const double between = position - static_cast<double>(frame);
        const size_t phase = static_cast<size_t>(between * static_cast<double>(phases) + 0.5);
        const float* source = &padded[frame + 1];   // half - 1 frames before it, plus the padding
        const float* row = &weights[phase * 2 * half];
        float lanes[8] = {};
        for (size_t k = 0; k < 2 * half; k += 8)
            for (size_t lane = 0; lane < 8; ++lane) lanes[lane] += source[k + lane] * row[k + lane];
        // One after the other: pairwise, Clang gives the lanes up and takes
        // twice as long.
        float sum = 0.0f;
        for (float lane : lanes) sum += lane;
        return sum;
    }

private:
    static constexpr double WavesPerSide = 16.0;
    static constexpr double PhasesUnstretched = 4096.0;
    static constexpr double CutoffPerFrame = 0.46;   // of the sample rate; 0.5 is the limit
    static constexpr double KaiserBeta = 6.2;        // what is refused is 65 dB down

    size_t half = 0;
    size_t phases = 0;
    std::vector<float> weights;

    static double Bessel0(double x) {
        double sum = 1.0, term = 1.0;
        for (int k = 1; term > sum * 1e-12; ++k) {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
        }
        return sum;
    }

    double Weight(double distance, double stretch) const {
        const double edge = distance / static_cast<double>(half);
        if (edge <= -1.0 || edge >= 1.0) return 0.0;
        // Divided by the sum of its row in the end, so its height is free.
        const double window = Bessel0(KaiserBeta * std::sqrt(1.0 - edge * edge));
        const double angle = 2.0 * std::numbers::pi * CutoffPerFrame / stretch * distance;
        return window * (std::fabs(angle) < 1e-9 ? 1.0 : std::sin(angle) / angle);
    }
};

} // namespace

AudioFXResult AudioFX_ChangeSpeed(AudioFXBuffer& buffer, float factor) {
    return RunEffect("AudioFX_ChangeSpeed", buffer, { { "factor", factor, 0.0625f, 16.0f } }, [&] {
        if (factor == 1.0f) return;
        const size_t frames = buffer.GetFrameCount();
        const size_t channels = static_cast<size_t>(buffer.channels);
        const size_t newFrames = std::max<size_t>(1, static_cast<size_t>(
            std::llround(static_cast<double>(frames) / factor)));
        const Resampler resampler(factor);
        const size_t padding = resampler.GetPadding();

        std::vector<float> result(newFrames * channels);
        std::vector<float> padded(frames + 2 * padding + 1, 0.0f);
        for (size_t channel = 0; channel < channels; ++channel) {
            for (size_t frame = 0; frame < frames; ++frame)
                padded[padding + frame] = buffer.samples[frame * channels + channel];
            for (size_t frame = 0; frame < newFrames; ++frame) {
                const double position = std::min(static_cast<double>(frame) * factor,
                                                 static_cast<double>(frames - 1));
                result[frame * channels + channel] = resampler.At(padded, position);
            }
        }
        buffer.samples = std::move(result);
    });
}

AudioFXResult AudioFX_Reverse(AudioFXBuffer& buffer) {
    return RunEffect("AudioFX_Reverse", buffer, {}, [&] {
        const size_t channels = static_cast<size_t>(buffer.channels);
        for (size_t first = 0, last = buffer.GetFrameCount() - 1; first < last; ++first, --last)
            for (size_t channel = 0; channel < channels; ++channel)
                std::swap(buffer.samples[first * channels + channel],
                          buffer.samples[last * channels + channel]);
    });
}

} // namespace UltraCanvas
