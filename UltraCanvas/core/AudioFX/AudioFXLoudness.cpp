// core/AudioFX/AudioFXLoudness.cpp
// AudioFX: loudness as the ear hears it - measured (ITU-R BS.1770, EBU R 128,
// EBU Tech 3342 for the range) and brought to a target.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include <algorithm>
#include <array>
#include <numbers>

namespace UltraCanvas {

using namespace AudioFXDetail;

namespace {

// ----- The weighting -----

// "K-weighting": a shelf that raises the treble by 4 dB, as the head does, and
// a high-pass, since the ear hardly counts the lowest bass. The standard gives
// both as coefficients for 48 kHz; these are the analogue filters behind them,
// so that every sample rate gets its own.
std::vector<FilterCoefficients> WeightingFilters(int sampleRate) {
    auto tuned = [&](double frequencyHz) {
        return std::tan(std::numbers::pi * std::min(frequencyHz / sampleRate, HighestFrequency));
    };
    std::vector<FilterCoefficients> filters;
    {
        const double k = tuned(1681.974450955533), q = 0.7071752369554196;
        const double high = std::pow(10.0, 3.999843853973347 / 20.0);
        const double middle = std::pow(high, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;
        filters.push_back({ (high + middle * k / q + k * k) / a0, 2.0 * (k * k - high) / a0,
                            (high - middle * k / q + k * k) / a0,
                            2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 });
    }
    {
        const double k = tuned(38.13547087602444), q = 0.5003270373238773;
        const double a0 = 1.0 + k / q + k * k;
        filters.push_back({ 1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 });
    }
    return filters;
}

// What a channel counts, by its place in the order sound files have: the
// speakers at the sides count more, the one for the lowest bass does not count.
double ChannelWeight(size_t channel, size_t channels) {
    constexpr double Side = 1.41, None = 0.0;
    switch (channels) {
        case 4:  return std::array{ 1.0, 1.0, Side, Side }[channel];                      // left, right, two behind
        case 5:  return std::array{ 1.0, 1.0, 1.0, Side, Side }[channel];                 // with a centre
        case 6:  return std::array{ 1.0, 1.0, 1.0, None, Side, Side }[channel];           // 5.1
        case 8:  return std::array{ 1.0, 1.0, 1.0, None, 1.0, 1.0, Side, Side }[channel]; // 7.1
        default: return 1.0;
    }
}

// ----- The loudness -----

// The mean square of the weighted sound, all channels together, is an "energy"
// here; this is what it is in LUFS.
constexpr double Offset = -0.691;
double LufsOf(double energy) { return Offset + 10.0 * std::log10(energy); }

// Nothing quieter counts.
constexpr double SilenceLufs = -70.0;
const double SilenceEnergy = std::pow(10.0, (SilenceLufs - Offset) / 10.0);

double LufsOrSilence(double energy) { return energy > SilenceEnergy ? LufsOf(energy) : SilenceLufs; }

// The energy of the sound in windows that overlap. They begin a tenth of a
// second apart, so the sums over those tenths are all it takes.
class LoudnessWindows {
public:
    explicit LoudnessWindows(const AudioFXBuffer& buffer)
        : frames(buffer.GetFrameCount()),
          framesPerStep(std::max<size_t>(1, static_cast<size_t>(std::lround(buffer.sampleRate / 10.0)))),
          sums(frames / framesPerStep + 1, 0.0) {
        const size_t channels = static_cast<size_t>(buffer.channels);
        const std::vector<FilterCoefficients> filters = WeightingFilters(buffer.sampleRate);
        for (size_t channel = 0; channel < channels; ++channel) {
            const double weight = ChannelWeight(channel, channels);
            if (weight == 0.0) continue;
            FilterRow row(filters);
            const float* sample = buffer.samples.data() + channel;
            for (size_t step = 0, frame = 0; step < sums.size(); ++step) {
                double sum = 0.0;
                for (const size_t end = std::min(frames, frame + framesPerStep); frame < end; ++frame) {
                    const double value = row.Next(Mended(*sample));
                    sum += value * value;
                    sample += channels;
                }
                sums[step] += weight * sum;
            }
        }
    }

    // One energy for each window of `steps` tenths. What is left at the end and
    // fills no window does not count - unless there is no window at all: a
    // sound shorter than one is measured as a whole.
    std::vector<double> Energies(size_t steps) const {
        const size_t whole = frames / framesPerStep;
        double sum = 0.0;
        if (whole < steps) {
            for (double part : sums) sum += part;
            return { sum / static_cast<double>(frames) };
        }
        std::vector<double> energies;
        energies.reserve(whole - steps + 1);
        for (size_t first = 0; first + steps <= whole; ++first) {
            sum = 0.0;
            for (size_t step = first; step < first + steps; ++step) sum += sums[step];
            energies.push_back(sum / static_cast<double>(steps * framesPerStep));
        }
        return energies;
    }

private:
    size_t frames;
    size_t framesPerStep;
    std::vector<double> sums;   // of each tenth of a second, the last one shorter
};

// The windows that count: those above silence and then, of these, the ones not
// more than `belowDb` below their mean, so that a pause does not make a sound
// quieter.
std::vector<double> Counted(std::vector<double> energies, double belowDb) {
    auto keepAbove = [&](double least) {
        std::erase_if(energies, [=](double energy) { return !(energy > least); });
    };
    keepAbove(SilenceEnergy);
    if (energies.empty()) return energies;
    double sum = 0.0;
    for (double energy : energies) sum += energy;
    keepAbove(sum / static_cast<double>(energies.size()) * std::pow(10.0, -belowDb / 10.0));
    return energies;
}

double MeanLufs(const std::vector<double>& energies) {
    double sum = 0.0;
    for (double energy : energies) sum += energy;
    return energies.empty() ? SilenceLufs : LufsOrSilence(sum / static_cast<double>(energies.size()));
}

// From the quiet passages (a tenth is quieter) to the loud ones (a twentieth is
// louder); single loud bangs and the fade at the end are outside.
double RangeLu(std::vector<double> energies) {
    if (energies.size() < 2) return 0.0;
    std::sort(energies.begin(), energies.end());
    auto at = [&](double part) {
        return energies[static_cast<size_t>(std::lround(part * static_cast<double>(energies.size() - 1)))];
    };
    return LufsOf(at(0.95)) - LufsOf(at(0.10));
}

// ----- The true peak -----

// The wave between two samples, at the quarters: each is a sum over the samples
// around it (a sinc under a Kaiser window). From 192 kHz on the samples are
// close enough together, and at 96 kHz the half is.
constexpr size_t Reach = 16;   // samples on either side

// The modified Bessel function I0, which a Kaiser window is made of. (libc++ has
// no std::cyl_bessel_i.)
double BesselI0(double x) {
    double sum = 1.0, term = 1.0;
    for (int n = 1; term > sum * 1e-12; ++n) {
        term *= (x / (2.0 * n)) * (x / (2.0 * n));
        sum += term;
    }
    return sum;
}

std::array<float, 2 * Reach> InterpolationWeights(double place) {
    constexpr double Beta = 7.0;   // the window's shape: 70 dB down outside the band
    std::array<double, 2 * Reach> weights{};
    double sum = 0.0;
    for (size_t i = 0; i < weights.size(); ++i) {
        const double distance = static_cast<double>(i) - (static_cast<double>(Reach) - 1.0) - place;
        const double angle = std::numbers::pi * distance, inside = distance / static_cast<double>(Reach);
        weights[i] = std::sin(angle) / angle *
                     BesselI0(Beta * std::sqrt(std::max(0.0, 1.0 - inside * inside)));
        sum += weights[i];
    }
    std::array<float, 2 * Reach> result{};
    for (size_t i = 0; i < weights.size(); ++i) result[i] = static_cast<float>(weights[i] / sum);
    return result;
}

float TruePeak(const AudioFXBuffer& buffer) {
    std::vector<std::array<float, 2 * Reach>> places;
    if (buffer.sampleRate < 192000) places.push_back(InterpolationWeights(0.5));
    if (buffer.sampleRate < 96000) {
        places.push_back(InterpolationWeights(0.25));
        places.push_back(InterpolationWeights(0.75));
    }

    float peak = 0.0f;
    for (float sample : buffer.samples) peak = std::max(peak, std::fabs(Mended(sample)));
    if (places.empty()) return peak;
    float mostOfAll = 0.0f;   // no value between can be more than this times the samples around it
    for (const auto& weights : places) {
        float sum = 0.0f;
        for (float weight : weights) sum += std::fabs(weight);
        mostOfAll = std::max(mostOfAll, sum);
    }

    constexpr size_t Block = 256;
    const size_t frames = buffer.GetFrameCount(), channels = static_cast<size_t>(buffer.channels);
    std::array<float, Block + 2 * Reach> line{};
    std::array<float, Block> between{};
    for (size_t channel = 0; channel < channels; ++channel) {
        for (size_t start = 0; start < frames; start += Block) {
            // The samples from `Reach` before the block to `Reach` after it,
            // silence beyond the ends.
            float loudest = 0.0f;
            for (size_t i = 0; i < line.size(); ++i) {
                const size_t frame = start + i - (Reach - 1);   // wraps far beyond the end before the start
                line[i] = frame < frames ? Mended(buffer.samples[frame * channels + channel]) : 0.0f;
                loudest = std::max(loudest, std::fabs(line[i]));
            }
            if (loudest * mostOfAll <= peak) continue;
            for (const auto& weights : places) {
                between.fill(0.0f);
                for (size_t tap = 0; tap < weights.size(); ++tap)
                    for (size_t i = 0; i < Block; ++i) between[i] += weights[tap] * line[i + tap];
                for (float value : between) peak = std::max(peak, std::fabs(value));
            }
        }
    }
    return peak;
}

AudioFXLoudness Measure(const AudioFXBuffer& buffer) {
    const LoudnessWindows windows(buffer);
    const std::vector<double> momentary = windows.Energies(4), shortTerm = windows.Energies(30);
    AudioFXLoudness loudness;
    loudness.maxMomentaryLufs = static_cast<float>(
        LufsOrSilence(*std::max_element(momentary.begin(), momentary.end())));
    loudness.maxShortTermLufs = static_cast<float>(
        LufsOrSilence(*std::max_element(shortTerm.begin(), shortTerm.end())));
    loudness.integratedLufs = static_cast<float>(MeanLufs(Counted(momentary, 10.0)));
    loudness.rangeLu = static_cast<float>(RangeLu(Counted(shortTerm, 20.0)));
    loudness.truePeakDb = 20.0f * std::log10(std::max(TruePeak(buffer), 1e-10f));
    return loudness;
}

} // namespace

AudioFXResult AudioFX_MeasureLoudness(const AudioFXBuffer& buffer, AudioFXLoudness& loudness) {
    loudness = AudioFXLoudness();
    if (!buffer.IsValid()) return NoSound("AudioFX_MeasureLoudness");
    return RunGuarded("AudioFX_MeasureLoudness", [&] { loudness = Measure(buffer); });
}

AudioFXResult AudioFX_NormalizeLoudness(AudioFXBuffer& buffer, float targetLufs, float maxPeakDb) {
    return RunEffect("AudioFX_NormalizeLoudness", buffer,
                     { { "targetLufs", targetLufs, -70.0f, 0.0f },
                       { "maxPeakDb", maxPeakDb, -120.0f, 0.0f } }, [&] {
        const AudioFXLoudness loudness = Measure(buffer);
        if (loudness.integratedLufs <= SilenceLufs) return;   // silence, or the noise of a conversion
        Scale(buffer, DecibelsToFactor(std::min(targetLufs - loudness.integratedLufs,
                                                maxPeakDb - loudness.truePeakDb)));
    });
}

} // namespace UltraCanvas
