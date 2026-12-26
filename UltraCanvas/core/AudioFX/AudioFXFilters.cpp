// core/AudioFX/AudioFXFilters.cpp
// AudioFX: the second-order filters (Robert Bristow-Johnson's audio EQ
// cookbook formulas) and the equalisers, which are rows of them.
// Version: 1.1.0 - high shelf, parametric and graphic equaliser
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include <algorithm>
#include <complex>
#include <numbers>
#include <utility>
#include <vector>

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

// The highest frequency a filter is tuned to, against the sample rate.
constexpr double HighestFrequency = 0.49;

// From half the sample rate on, the cookbook's poles leave the unit circle and
// the filter answers with noise that grows without end: a 15 kHz low-pass on a
// recording at 16 kHz. Such a frequency becomes the highest that is safe.
FilterAngle AngleOf(float frequencyHz, int sampleRate) {
    const double relative = std::min(static_cast<double>(frequencyHz) / sampleRate, HighestFrequency);
    const double angle = 2.0 * std::numbers::pi * relative;
    return { std::cos(angle), std::sin(angle) };
}

// ----- One filter of each kind -----

FilterCoefficients LowPassFilter(const FilterAngle& angle, double q) {
    const double alpha = angle.sine / (2.0 * q), a0 = 1.0 + alpha, rest = 1.0 - angle.cosine;
    return { rest / 2.0 / a0, rest / a0, rest / 2.0 / a0, -2.0 * angle.cosine / a0, (1.0 - alpha) / a0 };
}

FilterCoefficients HighPassFilter(const FilterAngle& angle, double q) {
    const double alpha = angle.sine / (2.0 * q), a0 = 1.0 + alpha, rest = 1.0 + angle.cosine;
    return { rest / 2.0 / a0, -rest / a0, rest / 2.0 / a0, -2.0 * angle.cosine / a0, (1.0 - alpha) / a0 };
}

FilterCoefficients BandPassFilter(const FilterAngle& angle, double q) {
    const double alpha = angle.sine / (2.0 * q), a0 = 1.0 + alpha;
    return { alpha / a0, 0.0, -alpha / a0, -2.0 * angle.cosine / a0, (1.0 - alpha) / a0 };
}

FilterCoefficients NotchFilter(const FilterAngle& angle, double q) {
    const double alpha = angle.sine / (2.0 * q), a0 = 1.0 + alpha;
    return { 1.0 / a0, -2.0 * angle.cosine / a0, 1.0 / a0, -2.0 * angle.cosine / a0, (1.0 - alpha) / a0 };
}

FilterCoefficients PeakFilter(const FilterAngle& angle, double q, double gainDb) {
    const double a = std::pow(10.0, gainDb / 40.0);
    const double alpha = angle.sine / (2.0 * q), a0 = 1.0 + alpha / a;
    return { (1.0 + alpha * a) / a0, -2.0 * angle.cosine / a0, (1.0 - alpha * a) / a0,
             -2.0 * angle.cosine / a0, (1.0 - alpha / a) / a0 };
}

// Both shelves: the high one is the low one with the spectrum turned round,
// which changes the sign of the cosine and of every odd coefficient.
FilterCoefficients ShelfFilter(const FilterAngle& angle, double q, double gainDb, bool high) {
    const double a = std::pow(10.0, gainDb / 40.0);
    const double slope = std::sqrt(a) * angle.sine / q;
    const double cosine = high ? -angle.cosine : angle.cosine, odd = high ? -1.0 : 1.0;
    const double a0 = (a + 1.0) + (a - 1.0) * cosine + slope;
    return { a * ((a + 1.0) - (a - 1.0) * cosine + slope) / a0,
             odd * 2.0 * a * ((a - 1.0) - (a + 1.0) * cosine) / a0,
             a * ((a + 1.0) - (a - 1.0) * cosine - slope) / a0,
             odd * -2.0 * ((a - 1.0) + (a + 1.0) * cosine) / a0,
             ((a + 1.0) + (a - 1.0) * cosine - slope) / a0 };
}

// A shelf without a dip or a hump beside its slope.
constexpr double FlattestQ = 1.0 / std::numbers::sqrt2;

// One filter after another, all in one pass over the sound: the processor
// works on several of them at once, and ten filters take half the time of a
// pass for each.
void ApplyFilters(AudioFXBuffer& buffer, std::vector<FilterCoefficients> filters) {
    // A band at 0 dB is left out: the sound stays as it is, to the bit.
    std::erase_if(filters, [](const FilterCoefficients& f) {
        return f.b0 == 1.0 && f.b1 == f.a1 && f.b2 == f.a2; });
    if (filters.empty()) return;

    // The two values before this one, for the input of each filter and the
    // output of the last. What one filter gives is what the next one takes.
    struct Past { double last = 0.0, beforeLast = 0.0; };
    const size_t channels = static_cast<size_t>(buffer.channels);
    for (size_t channel = 0; channel < channels; ++channel) {
        std::vector<Past> past(filters.size() + 1);
        for (size_t i = channel; i < buffer.samples.size(); i += channels) {
            double value = buffer.samples[i];
            Past* in = past.data();
            for (const FilterCoefficients& f : filters) {
                Past* out = in + 1;
                const double result = f.b0 * value + f.b1 * in->last + f.b2 * in->beforeLast
                                      - f.a1 * out->last - f.a2 * out->beforeLast;
                in->beforeLast = in->last;
                in->last = value;
                value = WithoutUnderflow(result);
                in = out;
            }
            in->beforeLast = in->last;
            in->last = value;
            buffer.samples[i] = static_cast<float>(value);
        }
    }
}

// What a filter does to a tone, in decibels.
double GainDbAt(const FilterCoefficients& f, double frequencyHz, int sampleRate) {
    const std::complex<double> z = std::polar(1.0, -2.0 * std::numbers::pi * frequencyHz / sampleRate);
    const double gain = std::abs((f.b0 + z * (f.b1 + z * f.b2)) / (1.0 + z * (f.a1 + z * f.a2)));
    return 20.0 * std::log10(std::max(gain, 1e-10));
}

// ----- Equalisers -----

FilterCoefficients BandFilter(const AudioFXEqualizerBand& band, int sampleRate) {
    const FilterAngle angle = AngleOf(band.frequencyHz, sampleRate);
    switch (band.type) {
        case AudioFXBandType::Peak:      return PeakFilter(angle, band.q, band.gainDb);
        case AudioFXBandType::LowShelf:  return ShelfFilter(angle, band.q, band.gainDb, false);
        case AudioFXBandType::HighShelf: return ShelfFilter(angle, band.q, band.gainDb, true);
        case AudioFXBandType::LowPass:   return LowPassFilter(angle, band.q);
        case AudioFXBandType::HighPass:  return HighPassFilter(angle, band.q);
        case AudioFXBandType::Notch:     return NotchFilter(angle, band.q);
    }
    return {};
}

AudioFXResult CheckBands(const char* functionName, const std::vector<AudioFXEqualizerBand>& bands) {
    for (size_t i = 0; i < bands.size(); ++i) {
        AudioFXResult checked = CheckRanges(functionName,
            { { "type", static_cast<float>(bands[i].type), 0.0f, static_cast<float>(AudioFXBandType::Notch) },
              { "frequencyHz", bands[i].frequencyHz, AboveZero, NoUpperLimit },
              { "gainDb", bands[i].gainDb, -60.0f, 60.0f },
              { "q", bands[i].q, 0.05f, 100.0f } });
        if (!checked) {
            checked.message += " in band " + std::to_string(i + 1) + " of " + std::to_string(bands.size());
            return checked;
        }
    }
    return AudioFXResult::Ok();
}

// Octaves between the two points of half the gain. The centres are one octave
// apart; with filters no wider than that, sliders all at 6 dB sag by 1.1 dB
// between them, with this width by 0.2 dB.
constexpr double GraphicWidth = 1.6;

// A digital filter squeezes its band the more, the closer it is to half the
// sample rate; the width is given that much more, or 16 kHz would leave a gap
// above 8 kHz.
FilterCoefficients GraphicFilter(float centreHz, double gainDb, int sampleRate) {
    const FilterAngle angle = AngleOf(centreHz, sampleRate);
    const double turn = 2.0 * std::numbers::pi * centreHz / sampleRate;
    const double q = 0.5 / std::sinh(std::numbers::ln2 / 2.0 * GraphicWidth * turn / angle.sine);
    return PeakFilter(angle, q, gainDb);
}

// The filters whose sum has the wanted gain at every centre. Each reaches into
// its neighbours - ten sliders at 6 dB would give 12 - so the gains are
// corrected by what is still wrong at the centres, one after another, until
// nothing is. It settles because a filter does more at its own centre than all
// the others do there.
std::vector<FilterCoefficients> GraphicFilters(const std::array<float, AudioFXGraphicBandsHz.size()>& gainsDb,
                                               int sampleRate) {
    size_t count = 0;   // the centres the sample rate can hold
    while (count < gainsDb.size() && AudioFXGraphicBandsHz[count] < HighestFrequency * sampleRate) ++count;

    std::vector<double> gains(gainsDb.begin(), gainsDb.begin() + static_cast<std::ptrdiff_t>(count));
    std::vector<FilterCoefficients> filters;
    for (size_t i = 0; i < count; ++i)
        filters.push_back(GraphicFilter(AudioFXGraphicBandsHz[i], gains[i], sampleRate));

    double worst = 1.0;
    for (int round = 0; round < 100 && worst > 0.005; ++round) {
        worst = 0.0;
        for (size_t i = 0; i < count; ++i) {
            double missing = gainsDb[i];
            for (const FilterCoefficients& filter : filters)
                missing -= GainDbAt(filter, AudioFXGraphicBandsHz[i], sampleRate);
            worst = std::max(worst, std::fabs(missing));
            gains[i] += missing;
            filters[i] = GraphicFilter(AudioFXGraphicBandsHz[i], gains[i], sampleRate);
        }
    }
    return filters;
}

} // namespace

AudioFXResult AudioFX_LowPass(AudioFXBuffer& buffer, float cutoffHz, float q) {
    return RunEffect("AudioFX_LowPass", buffer,
                     { { "cutoffHz", cutoffHz, AboveZero, NoUpperLimit }, { "q", q, 0.05f, 100.0f } }, [&] {
        ApplyFilters(buffer, { LowPassFilter(AngleOf(cutoffHz, buffer.sampleRate), q) });
    });
}

AudioFXResult AudioFX_HighPass(AudioFXBuffer& buffer, float cutoffHz, float q) {
    return RunEffect("AudioFX_HighPass", buffer,
                     { { "cutoffHz", cutoffHz, AboveZero, NoUpperLimit }, { "q", q, 0.05f, 100.0f } }, [&] {
        ApplyFilters(buffer, { HighPassFilter(AngleOf(cutoffHz, buffer.sampleRate), q) });
    });
}

AudioFXResult AudioFX_BandPass(AudioFXBuffer& buffer, float centreHz, float q) {
    return RunEffect("AudioFX_BandPass", buffer,
                     { { "centreHz", centreHz, AboveZero, NoUpperLimit }, { "q", q, 0.05f, 100.0f } }, [&] {
        ApplyFilters(buffer, { BandPassFilter(AngleOf(centreHz, buffer.sampleRate), q) });
    });
}

AudioFXResult AudioFX_LowShelf(AudioFXBuffer& buffer, float cornerHz, float gainDb) {
    return RunEffect("AudioFX_LowShelf", buffer,
                     { { "cornerHz", cornerHz, AboveZero, NoUpperLimit }, { "gainDb", gainDb, -60.0f, 60.0f } }, [&] {
        ApplyFilters(buffer, { ShelfFilter(AngleOf(cornerHz, buffer.sampleRate), FlattestQ, gainDb, false) });
    });
}

AudioFXResult AudioFX_HighShelf(AudioFXBuffer& buffer, float cornerHz, float gainDb) {
    return RunEffect("AudioFX_HighShelf", buffer,
                     { { "cornerHz", cornerHz, AboveZero, NoUpperLimit }, { "gainDb", gainDb, -60.0f, 60.0f } }, [&] {
        ApplyFilters(buffer, { ShelfFilter(AngleOf(cornerHz, buffer.sampleRate), FlattestQ, gainDb, true) });
    });
}

AudioFXResult AudioFX_Equalize(AudioFXBuffer& buffer, const std::vector<AudioFXEqualizerBand>& bands) {
    if (AudioFXResult checked = CheckBands("AudioFX_Equalize", bands); !checked) return checked;
    return RunEffect("AudioFX_Equalize", buffer, {}, [&] {
        std::vector<FilterCoefficients> filters;
        for (const AudioFXEqualizerBand& band : bands) filters.push_back(BandFilter(band, buffer.sampleRate));
        ApplyFilters(buffer, std::move(filters));
    });
}

AudioFXResult AudioFX_GetEqualizerCurve(const std::vector<AudioFXEqualizerBand>& bands, int sampleRate,
                                        const std::vector<float>& frequenciesHz, std::vector<float>& gainsDb) {
    gainsDb.clear();
    const char* name = "AudioFX_GetEqualizerCurve";
    if (AudioFXResult checked = CheckBands(name, bands); !checked) return checked;
    if (sampleRate <= 0)
        return AudioFXResult::Error(AudioFXResultCode::InvalidArgument, std::string(name) + ": no sample rate");
    for (float frequency : frequenciesHz) {
        if (AudioFXResult checked = CheckRanges(name, { { "a frequency", frequency, 0.0f, sampleRate / 2.0f } });
            !checked) return checked;
    }
    std::vector<double> sums(frequenciesHz.size(), 0.0);
    for (const AudioFXEqualizerBand& band : bands) {
        const FilterCoefficients filter = BandFilter(band, sampleRate);
        for (size_t i = 0; i < sums.size(); ++i) sums[i] += GainDbAt(filter, frequenciesHz[i], sampleRate);
    }
    for (double sum : sums) gainsDb.push_back(static_cast<float>(std::max(sum, -200.0)));
    return AudioFXResult::Ok();
}

AudioFXResult AudioFX_GraphicEqualizer(AudioFXBuffer& buffer,
                                       const std::array<float, AudioFXGraphicBandsHz.size()>& gainsDb) {
    for (float gainDb : gainsDb) {
        if (AudioFXResult checked = CheckRanges("AudioFX_GraphicEqualizer", { { "a gain", gainDb, -24.0f, 24.0f } });
            !checked) return checked;
    }
    return RunEffect("AudioFX_GraphicEqualizer", buffer, {}, [&] {
        ApplyFilters(buffer, GraphicFilters(gainsDb, buffer.sampleRate));
    });
}

} // namespace UltraCanvas
