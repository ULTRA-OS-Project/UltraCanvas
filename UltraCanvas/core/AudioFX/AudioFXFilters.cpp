// core/AudioFX/AudioFXFilters.cpp
// AudioFX: the second-order filters (Robert Bristow-Johnson's audio EQ
// cookbook formulas).
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include <algorithm>
#include <numbers>

namespace UltraCanvas {

using namespace AudioFXDetail;

namespace {

// y[n] = b0 x[n] + b1 x[n-1] + b2 x[n-2] - a1 y[n-1] - a2 y[n-2]
struct FilterCoefficients {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

struct FilterAngle {
    double cosine;
    double sine;
};

// From half the sample rate on, the cookbook's poles leave the unit circle and
// the filter answers with noise that grows without end: a 15 kHz low-pass on a
// recording at 16 kHz. Such a frequency becomes the highest that is safe.
FilterAngle AngleOf(float frequencyHz, int sampleRate) {
    const double relative = std::min(static_cast<double>(frequencyHz) / sampleRate, 0.49);
    const double angle = 2.0 * std::numbers::pi * relative;
    return { std::cos(angle), std::sin(angle) };
}

void ApplyFilter(AudioFXBuffer& buffer, const FilterCoefficients& f) {
    const size_t channels = static_cast<size_t>(buffer.channels);
    for (size_t channel = 0; channel < channels; ++channel) {
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        for (size_t i = channel; i < buffer.samples.size(); i += channels) {
            const double x = buffer.samples[i];
            const double y = WithoutUnderflow(f.b0 * x + f.b1 * x1 + f.b2 * x2 - f.a1 * y1 - f.a2 * y2);
            x2 = x1; x1 = x;
            y2 = y1; y1 = y;
            buffer.samples[i] = static_cast<float>(y);
        }
    }
}

} // namespace

AudioFXResult AudioFX_LowPass(AudioFXBuffer& buffer, float cutoffHz, float q) {
    return RunEffect("AudioFX_LowPass", buffer,
                     { { "cutoffHz", cutoffHz, AboveZero, NoUpperLimit }, { "q", q, 0.05f, 100.0f } }, [&] {
        const auto [cosine, sine] = AngleOf(cutoffHz, buffer.sampleRate);
        const double alpha = sine / (2.0 * q), a0 = 1.0 + alpha;
        ApplyFilter(buffer, { (1.0 - cosine) / 2.0 / a0, (1.0 - cosine) / a0,
                              (1.0 - cosine) / 2.0 / a0, -2.0 * cosine / a0, (1.0 - alpha) / a0 });
    });
}

AudioFXResult AudioFX_HighPass(AudioFXBuffer& buffer, float cutoffHz, float q) {
    return RunEffect("AudioFX_HighPass", buffer,
                     { { "cutoffHz", cutoffHz, AboveZero, NoUpperLimit }, { "q", q, 0.05f, 100.0f } }, [&] {
        const auto [cosine, sine] = AngleOf(cutoffHz, buffer.sampleRate);
        const double alpha = sine / (2.0 * q), a0 = 1.0 + alpha;
        ApplyFilter(buffer, { (1.0 + cosine) / 2.0 / a0, -(1.0 + cosine) / a0,
                              (1.0 + cosine) / 2.0 / a0, -2.0 * cosine / a0, (1.0 - alpha) / a0 });
    });
}

AudioFXResult AudioFX_BandPass(AudioFXBuffer& buffer, float centreHz, float q) {
    return RunEffect("AudioFX_BandPass", buffer,
                     { { "centreHz", centreHz, AboveZero, NoUpperLimit }, { "q", q, 0.05f, 100.0f } }, [&] {
        const auto [cosine, sine] = AngleOf(centreHz, buffer.sampleRate);
        const double alpha = sine / (2.0 * q), a0 = 1.0 + alpha;
        ApplyFilter(buffer, { alpha / a0, 0.0, -alpha / a0, -2.0 * cosine / a0, (1.0 - alpha) / a0 });
    });
}

AudioFXResult AudioFX_LowShelf(AudioFXBuffer& buffer, float cornerHz, float gainDb) {
    return RunEffect("AudioFX_LowShelf", buffer,
                     { { "cornerHz", cornerHz, AboveZero, NoUpperLimit }, { "gainDb", gainDb, -60.0f, 60.0f } }, [&] {
        const auto [cosine, sine] = AngleOf(cornerHz, buffer.sampleRate);
        const double a = std::pow(10.0, gainDb / 40.0);
        const double slope = std::sqrt(a) * sine * std::numbers::sqrt2;   // shelf slope 1
        const double a0 = (a + 1.0) + (a - 1.0) * cosine + slope;
        ApplyFilter(buffer, { a * ((a + 1.0) - (a - 1.0) * cosine + slope) / a0,
                              2.0 * a * ((a - 1.0) - (a + 1.0) * cosine) / a0,
                              a * ((a + 1.0) - (a - 1.0) * cosine - slope) / a0,
                              -2.0 * ((a - 1.0) + (a + 1.0) * cosine) / a0,
                              ((a + 1.0) + (a - 1.0) * cosine - slope) / a0 });
    });
}

} // namespace UltraCanvas
