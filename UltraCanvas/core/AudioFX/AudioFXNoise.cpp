// core/AudioFX/AudioFXNoise.cpp
// AudioFX: noise reduction. The sound is taken apart into short windows and
// narrow bands of frequencies; where a band holds no more than the noise does,
// it is made quieter, and the windows are put together again.
//
// How much quieter follows Y. Ephraim and D. Malah's "decision-directed"
// estimate of how far the sound is above the noise, with the second step of
// C. Plapous, C. Marro and P. Scalart. It looks at the window before as well:
// deciding on each window alone leaves single bands that flicker, the "musical
// noise" of simple noise gates.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include "../../libspecific/FFT/kiss_fftr.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <numbers>

namespace UltraCanvas {

using namespace AudioFXDetail;

namespace {

// Windows overlap by three quarters.
constexpr size_t Overlap = 4;

// About 45 milliseconds, a power of two: long enough to tell a hum from a
// voice, short enough not to smear a consonant.
size_t WindowFramesFor(int sampleRate) {
    size_t frames = 32;
    while (static_cast<double>(frames) < 0.032 * sampleRate) frames *= 2;
    return frames;
}

struct TransformFree {
    void operator()(kiss_fftr_state* state) const { kiss_fftr_free(state); }
};
using Transform = std::unique_ptr<kiss_fftr_state, TransformFree>;

Transform MakeTransform(size_t windowFrames, bool inverse) {
    Transform transform(kiss_fftr_alloc(static_cast<int>(windowFrames), inverse ? 1 : 0, nullptr, nullptr));
    if (!transform) throw std::bad_alloc();
    return transform;
}

// One window of every channel, as frequencies.
class WindowReader {
public:
    explicit WindowReader(const AudioFXBuffer& sound)
        : buffer(sound), windowFrames(WindowFramesFor(sound.sampleRate)), bandCount(windowFrames / 2 + 1),
          forward(MakeTransform(windowFrames, false)), shape(windowFrames), line(windowFrames),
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
    const size_t bandCount;
    Transform forward;
    std::vector<float> shape;
    std::vector<float> line;
    std::vector<std::vector<kiss_fft_cpx>> spectra;   // of each channel
};

// ----- What the noise is -----

// The mean power of each band in the windows that lie wholly in the stretch.
std::vector<std::vector<float>> MeanBands(const AudioFXBuffer& buffer, size_t first, size_t frames) {
    WindowReader reader(buffer);
    std::vector<std::vector<double>> sums(reader.spectra.size(), std::vector<double>(reader.bandCount, 0.0));
    size_t windows = 0;
    for (size_t start = first; start + reader.windowFrames <= first + frames;
         start += reader.windowFrames / Overlap, ++windows) {
        reader.Read(static_cast<std::int64_t>(start));
        for (size_t channel = 0; channel < sums.size(); ++channel)
            for (size_t band = 0; band < reader.bandCount; ++band) sums[channel][band] += reader.PowerAt(channel, band);
    }
    std::vector<std::vector<float>> bands;
    for (const std::vector<double>& sum : sums) {
        bands.emplace_back();
        for (double power : sum) bands.back().push_back(static_cast<float>(power / static_cast<double>(windows)));
    }
    return bands;
}

// What each band never falls below: the noise, if it is steady. The power is
// averaged over a few windows, and counted how often it is how high. A
// histogram, since the powers themselves would take more memory than the sound.
//
// Of a steady noise two of those levels are enough to know the rest: what is
// quieter for a fiftieth of the time, and what for a tenth. Music without a
// pause has a quietest moment too, but it is not steady: there the two are
// further apart. The more they are, the less of the level counts as noise.
std::vector<std::vector<float>> SteadyBands(const AudioFXBuffer& buffer) {
    constexpr size_t WindowsTogether = 8;
    constexpr double Quietest = 0.02, Quiet = 0.10;   // parts of the time
    // Measured on white noise, for windows averaged like these.
    constexpr double QuietToMeanDb = 3.3, QuietestToQuietDb = 1.9;
    constexpr double Doubt = 7.0;   // decibels taken off for each that the two are too far apart
    constexpr double LowestDb = -160.0, StepsPerDb = 2.0;
    constexpr size_t Steps = 640;

    WindowReader reader(buffer);
    const size_t channels = reader.spectra.size(), bandCount = reader.bandCount;
    std::vector<std::uint32_t> counts(channels * bandCount * Steps, 0);
    std::vector<std::uint32_t> counted(channels, 0);
    std::vector<float> sums(channels * bandCount, 0.0f);
    const size_t frames = buffer.GetFrameCount(), hop = reader.windowFrames / Overlap;
    size_t together = 0, groups = 0;
    for (size_t start = 0; start < frames; start += hop) {
        // A window that the end cuts short holds less noise than it should.
        if (start > 0 && start + reader.windowFrames > frames) break;
        reader.Read(static_cast<std::int64_t>(start));
        for (size_t channel = 0; channel < channels; ++channel)
            for (size_t band = 0; band < bandCount; ++band)
                sums[channel * bandCount + band] += reader.PowerAt(channel, band);
        const bool last = start + hop + reader.windowFrames > frames;
        // (A sound too short for one whole group is a group.)
        if (++together < WindowsTogether && !(last && groups == 0)) continue;
        ++groups;
        for (size_t channel = 0; channel < channels; ++channel) {
            float* sum = &sums[channel * bandCount];
            // Digital silence is not the recording's noise.
            if (std::all_of(sum, sum + bandCount, [](float power) { return power < 1e-9f; })) continue;
            ++counted[channel];
            for (size_t band = 0; band < bandCount; ++band) {
                const double decibels = 10.0 * std::log10(sum[band] / static_cast<double>(together) + 1e-30);
                const double step = std::clamp((decibels - LowestDb) * StepsPerDb, 0.0, Steps - 1.0);
                ++counts[(channel * bandCount + band) * Steps + static_cast<size_t>(step)];
            }
        }
        std::fill(sums.begin(), sums.end(), 0.0f);
        together = 0;
    }

    std::vector<std::vector<float>> bands(channels, std::vector<float>(bandCount, 0.0f));
    for (size_t channel = 0; channel < channels; ++channel) {
        if (counted[channel] == 0) continue;   // a silent channel has no noise
        // The level, in decibels, that a band is below for `part` of the time.
        auto levelAt = [&](size_t band, double part) {
            const std::uint32_t* count = &counts[(channel * bandCount + band) * Steps];
            const double wanted = part * counted[channel];
            double seen = 0.0;
            size_t step = 0;
            while (seen + count[step] < wanted) seen += count[step++];
            return LowestDb + (static_cast<double>(step) + (wanted - seen) / count[step]) / StepsPerDb;
        };
        // How far apart the two are says little for one band, so its
        // neighbours are asked too: a third of an octave, 33 bands at least.
        std::vector<double> quiet(bandCount), apart(bandCount + 1, 0.0);   // `apart` as running sums
        for (size_t band = 0; band < bandCount; ++band) {
            quiet[band] = levelAt(band, Quiet);
            apart[band + 1] = apart[band] + quiet[band] - levelAt(band, Quietest);
        }
        for (size_t band = 0; band < bandCount; ++band) {
            const size_t reach = std::max<size_t>(16, band / 8);
            const size_t from = band > reach ? band - reach : 0, to = std::min(bandCount, band + reach + 1);
            const double tooFar = std::max(0.0, (apart[to] - apart[from]) / static_cast<double>(to - from) -
                                                    QuietestToQuietDb);
            bands[channel][band] = static_cast<float>(
                std::pow(10.0, (quiet[band] + QuietToMeanDb - Doubt * tooFar) / 10.0));
        }
    }
    return bands;
}

// ----- Taking it out -----

void Reduce(AudioFXBuffer& buffer, const std::vector<std::vector<float>>& noise,
            const AudioFXNoiseReductionParams& params) {
    if (params.reductionDb == 0.0f) return;   // to the bit what it was

    WindowReader reader(buffer);
    const size_t windowFrames = reader.windowFrames, bandCount = reader.bandCount, hop = windowFrames / Overlap;
    const size_t channels = reader.spectra.size(), frames = buffer.GetFrameCount();
    const Transform inverse = MakeTransform(windowFrames, true);

    // One over the noise of each channel, for as many channels as have any: a
    // silent one says nothing about what the others hold.
    auto isSilent = [&](size_t channel) {
        for (size_t i = channel; i < buffer.samples.size(); i += channels)
            if (buffer.samples[i] != 0.0f) return false;
        return true;
    };
    const float raised = std::pow(10.0f, params.sensitivityDb / 10.0f);
    std::vector<std::vector<float>> perNoise(channels);
    size_t noisy = 0;
    for (size_t channel = 0; channel < channels; ++channel) {
        const std::vector<float>& power = noise[noise.size() == 1 ? 0 : channel];
        if (std::none_of(power.begin(), power.end(), [](float p) { return p > 0.0f; }) || isSilent(channel)) continue;
        ++noisy;
        for (float p : power) perNoise[channel].push_back(1.0f / (raised * std::max(p, 1e-20f)));
    }
    if (noisy == 0) return;

    const float least = DecibelsToFactor(-params.reductionDb);
    // The estimate of the window before counts for about 0.4 seconds.
    const float memory = static_cast<float>(std::exp(-static_cast<double>(hop) / (0.4 * buffer.sampleRate)));
    std::vector<float> before(bandCount, 0.0f), gains(bandCount, 0.0f);

    // The inverse transform gives `windowFrames` times the sound, and the two
    // Hann windows, before and after, add up to 1.5 where four overlap.
    const float scale = 1.0f / (1.5f * static_cast<float>(windowFrames));
    std::vector<std::vector<float>> sums(channels, std::vector<float>(windowFrames, 0.0f));

    for (std::int64_t start = static_cast<std::int64_t>(hop) - static_cast<std::int64_t>(windowFrames);
         start < static_cast<std::int64_t>(frames); start += static_cast<std::int64_t>(hop)) {
        reader.Read(start);
        for (size_t band = 0; band < bandCount; ++band) {
            float level = 0.0f;   // the power against the noise: about 1 where there is only noise
            for (size_t channel = 0; channel < channels; ++channel)
                if (!perNoise[channel].empty()) level += reader.PowerAt(channel, band) * perNoise[channel][band];
            level = std::min(level / static_cast<float>(noisy), 1e12f);
            const float above = memory * before[band] + (1.0f - memory) * std::max(level - 1.0f, 0.0f);
            const float first = above / (1.0f + above);
            before[band] = WithoutUnderflow(first * first * level);
            // Again with what this window itself holds, or the start of every
            // sound came one window late.
            gains[band] = std::max(before[band] / (1.0f + before[band]), least);
        }
        for (size_t channel = 0; channel < channels; ++channel) {
            for (size_t band = 0; band < bandCount; ++band) {
                reader.spectra[channel][band].r *= gains[band];
                reader.spectra[channel][band].i *= gains[band];
            }
            kiss_fftri(inverse.get(), reader.spectra[channel].data(), reader.line.data());
            std::vector<float>& sum = sums[channel];
            for (size_t i = 0; i < windowFrames; ++i) sum[i] += scale * reader.shape[i] * reader.line[i];
            // The first quarter is complete, and no window reads it any more.
            for (size_t i = 0; i < hop; ++i) {
                const std::int64_t frame = start + static_cast<std::int64_t>(i);
                if (frame >= 0 && frame < static_cast<std::int64_t>(frames))
                    buffer.samples[static_cast<size_t>(frame) * channels + channel] = sum[i];
            }
            std::copy(sum.begin() + static_cast<std::ptrdiff_t>(hop), sum.end(), sum.begin());
            std::fill(sum.end() - static_cast<std::ptrdiff_t>(hop), sum.end(), 0.0f);
        }
    }
}

AudioFXResult Refused(const char* functionName, const char* why) {
    return AudioFXResult::Error(AudioFXResultCode::InvalidArgument, std::string(functionName) + ": " + why);
}

// Whether the profile fits the sound, and what does not when it does not.
const char* WhatDoesNotFit(const AudioFXNoiseProfile& profile, const AudioFXBuffer& buffer) {
    if (!profile.IsValid()) return "the noise profile is empty";
    if (profile.sampleRate != buffer.sampleRate) return "the noise was learnt at another sample rate";
    if (profile.bands.size() != 1 && profile.bands.size() != static_cast<size_t>(buffer.channels))
        return "the noise was learnt with another number of channels";
    const size_t bandCount = WindowFramesFor(buffer.sampleRate) / 2 + 1;
    for (const std::vector<float>& bands : profile.bands) {
        if (bands.size() != bandCount) return "the noise profile is damaged";
        for (float power : bands)
            if (!(power >= 0.0f && power <= std::numeric_limits<float>::max())) return "the noise profile is damaged";
    }
    return nullptr;
}

} // namespace

AudioFXResult AudioFX_LearnNoise(const AudioFXBuffer& buffer, float startSeconds, float seconds,
                                 AudioFXNoiseProfile& profile) {
    const char* const name = "AudioFX_LearnNoise";
    profile = AudioFXNoiseProfile();
    if (!buffer.IsValid()) return NoSound(name);
    if (AudioFXResult checked = CheckRanges(name, { { "startSeconds", startSeconds, 0.0f, NoUpperLimit },
                                                    { "seconds", seconds, 0.1f, NoUpperLimit } }); !checked)
        return checked;
    // Compared as numbers with a fraction: a time far beyond the end fits no
    // whole number.
    const double frames = static_cast<double>(buffer.GetFrameCount());
    const double first = std::floor(static_cast<double>(startSeconds) * buffer.sampleRate);
    const double wanted = std::floor(static_cast<double>(seconds) * buffer.sampleRate);
    const double held = std::min(wanted, frames - first);
    if (held < static_cast<double>(WindowFramesFor(buffer.sampleRate)) || held < std::floor(0.1 * buffer.sampleRate))
        return Refused(name, "there is too little sound (0.1 seconds at least)");
    return RunGuarded(name, [&] {
        profile.bands = MeanBands(buffer, static_cast<size_t>(first), static_cast<size_t>(held));
        profile.sampleRate = buffer.sampleRate;
    });
}

AudioFXResult AudioFX_ReduceNoise(AudioFXBuffer& buffer, const AudioFXNoiseProfile& profile,
                                  const AudioFXNoiseReductionParams& params) {
    const char* const name = "AudioFX_ReduceNoise";
    if (!buffer.IsValid()) return NoSound(name);
    if (const char* why = WhatDoesNotFit(profile, buffer)) return Refused(name, why);
    return RunEffect(name, buffer, { { "reductionDb", params.reductionDb, 0.0f, 60.0f },
                                     { "sensitivityDb", params.sensitivityDb, -20.0f, 20.0f } },
                     [&] { Reduce(buffer, profile.bands, params); });
}

AudioFXResult AudioFX_ReduceNoise(AudioFXBuffer& buffer, const AudioFXNoiseReductionParams& params) {
    return RunEffect("AudioFX_ReduceNoise", buffer,
                     { { "reductionDb", params.reductionDb, 0.0f, 60.0f },
                       { "sensitivityDb", params.sensitivityDb, -20.0f, 20.0f } },
                     [&] { Reduce(buffer, SteadyBands(buffer), params); });
}

} // namespace UltraCanvas
