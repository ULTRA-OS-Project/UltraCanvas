// core/AudioFX/AudioFXTempo.cpp
// AudioFX: time stretching - another tempo at the same pitch.
//
// The sound is taken apart into overlapping windows, which are put together
// again closer to each other or further apart. For the windows to fit, the
// phase of every frequency has to be turned, and there are two ways to say by
// how much: a tone goes on from where the window before has left it, and a click
// keeps its frequencies in step with each other. Z. Prusa and N. Holighaus,
// "Phase Vocoder Done Right" (2017), take both: from the strongest band on, each
// band follows the strongest one next to it, in time or in frequency, whose
// phase is known. So a tone stays a tone and a click a click, without having to
// find out which is which.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXWindows.h"

#include <array>
#include <bit>

namespace UltraCanvas {

using namespace AudioFXDetail;

namespace {

// Windows overlap by three quarters, and by more when the sound gets faster:
// what lies between two windows would be lost.
constexpr double Overlap = 4.0;
// Bands this far below the strongest one (as power: 80 dB) go on in time only.
constexpr float Negligible = 1e-8f;

// About 90 milliseconds: with less, the notes of a low chord cannot be told
// apart. A size the transform is quick at.
size_t WindowFramesFor(int sampleRate) {
    const int quarter = static_cast<int>(std::ceil(0.0225 * sampleRate));
    return 4 * static_cast<size_t>(kiss_fft_next_fast_size(std::max(quarter, 4)));
}

using Turn = kiss_fft_cpx;   // a complex number of length 1: by how much a phase is turned

template <typename Number>
Turn TurnBy(Number angle) { return { static_cast<float>(std::cos(angle)), static_cast<float>(std::sin(angle)) }; }

Turn Times(const Turn& a, const Turn& b) { return { a.r * b.r - a.i * b.i, a.r * b.i + a.i * b.r }; }
Turn TimesConjugate(const Turn& a, const Turn& b) { return { a.r * b.r + a.i * b.i, a.i * b.r - a.r * b.i }; }

Turn Direction(const Turn& value) {
    const float length = std::sqrt(value.r * value.r + value.i * value.i);
    // (Nothing there, nothing to turn.)
    return length > 1e-18f ? Turn{ value.r / length, value.i / length } : Turn{ 1.0f, 0.0f };
}

// Numbers waiting for their turn, the one with the highest power first. A heap
// would keep them in exact order; steps of a third of a decibel do as well here
// and need no comparing.
class StrongestFirst {
public:
    explicit StrongestFirst(size_t numbers) : behind(numbers) { Clear(); }

    void Clear() {
        firsts.fill(Nobody);
        highest = 0;
    }

    // Each number once between two Clear().
    void Add(size_t number, float power) {
        // Eight steps to a doubling. (What is no number any more, of samples
        // beyond all measure, is the last.)
        const size_t step = std::min<size_t>(std::bit_cast<std::uint32_t>(power) >> 20, firsts.size() - 1);
        behind[number] = firsts[step];
        firsts[step] = static_cast<std::uint32_t>(number);
        highest = std::max(highest, step);
    }

    // There must be one left.
    size_t Take() {
        while (firsts[highest] == Nobody) --highest;
        const size_t number = firsts[highest];
        firsts[highest] = behind[number];
        return number;
    }

private:
    static constexpr std::uint32_t Nobody = ~std::uint32_t{ 0 };
    std::array<std::uint32_t, 2048> firsts;   // of each step; enough for every power there is
    std::vector<std::uint32_t> behind;        // who comes after a number in the same step
    size_t highest = 0;
};

class Stretcher {
public:
    Stretcher(const AudioFXBuffer& sound, double tempoFactor)
        : factor(tempoFactor), reader(sound, WindowFramesFor(sound.sampleRate),
                                      WindowFramesFor(sound.sampleRate) * (factor < 0.5 ? 2 : 1)),
          // Phases are counted from the start of the window; from its middle:
          middle(TurnBy(std::numbers::pi * static_cast<double>(reader.windowFrames) /
                        static_cast<double>(reader.transformFrames))),
          hop(std::max<size_t>(1, static_cast<size_t>(static_cast<double>(reader.windowFrames) /
                                                      (Overlap * std::max(factor, 1.0))))),
          before(reader.spectra), stepBefore(reader.spectra), turns(reader.bandCount, Turn{ 1.0f, 0.0f }),
          turnsBefore(turns), power(reader.bandCount, 0.0f), powerBefore(power), open(reader.bandCount),
          queue(2 * reader.bandCount) {}

    std::vector<float> Run(size_t newFrames) {
        const size_t channels = reader.spectra.size(), windowFrames = reader.windowFrames;
        const std::int64_t half = static_cast<std::int64_t>(windowFrames / 2);
        const Transform inverse = MakeTransform(reader.transformFrames, true);
        std::vector<float> result(newFrames * channels, 0.0f), weights(newFrames, 0.0f);
        std::vector<float> line(reader.transformFrames);

        for (std::int64_t centre = 0; centre < static_cast<std::int64_t>(newFrames) + half;
             centre += static_cast<std::int64_t>(hop)) {
            const std::int64_t source = std::llround(static_cast<double>(centre) * factor);
            // How far each phase moves in one step is measured in the sound
            // itself, on a window one step earlier.
            reader.Read(source - half - static_cast<std::int64_t>(hop));
            std::swap(stepBefore, reader.spectra);
            reader.Read(source - half);
            for (size_t band = 0; band < reader.bandCount; ++band) {
                power[band] = 0.0f;
                for (size_t channel = 0; channel < channels; ++channel) power[band] += reader.PowerAt(channel, band);
            }
            FindTurns();

            // The window added to the result, which divided by the weights it
            // got is the sound again.
            const std::int64_t start = centre - half;
            const size_t from = static_cast<size_t>(std::max<std::int64_t>(0, -start));
            const size_t to = static_cast<size_t>(std::min<std::int64_t>(
                static_cast<std::int64_t>(windowFrames), static_cast<std::int64_t>(newFrames) - start));
            for (size_t channel = 0; channel < channels; ++channel) {
                before[channel] = reader.spectra[channel];
                std::vector<kiss_fft_cpx>& spectrum = reader.spectra[channel];
                for (size_t band = 0; band < reader.bandCount; ++band)
                    spectrum[band] = Times(spectrum[band], turns[band]);
                kiss_fftri(inverse.get(), spectrum.data(), line.data());
                for (size_t i = from; i < to; ++i)
                    result[static_cast<size_t>(start + static_cast<std::int64_t>(i)) * channels + channel] +=
                        line[i] * reader.shape[i];
            }
            for (size_t i = from; i < to; ++i)
                weights[static_cast<size_t>(start + static_cast<std::int64_t>(i))] += reader.shape[i] * reader.shape[i];
            std::swap(turnsBefore, turns);
            std::swap(powerBefore, power);
        }
        for (size_t frame = 0; frame < newFrames; ++frame) {
            const float scale = 1.0f / (weights[frame] * static_cast<float>(reader.transformFrames));
            for (size_t channel = 0; channel < channels; ++channel) {
                float& sample = result[frame * channels + channel];
                sample = Mended(sample * scale);
            }
        }
        return result;
    }

private:
    const double factor;
    // The window now. Slowed down, a click moves away from the middle of its
    // window, and what leaves the transform at one end comes back in at the
    // other: below half the tempo it needs more room than the window.
    WindowReader reader;
    const Turn middle;                         // from one band to the next, for a click in the middle
    const size_t hop;                          // from one window of the result to the next
    std::vector<std::vector<kiss_fft_cpx>> before;       // the window of the result before this one,
    std::vector<std::vector<kiss_fft_cpx>> stepBefore;   // and the one a step earlier in the sound
    // By how much each band is turned, the same in all channels: the
    // differences between them are where a sound comes from.
    std::vector<Turn> turns, turnsBefore;
    std::vector<float> power, powerBefore;     // of all channels together
    std::vector<char> open;                    // bands whose turn is not known yet
    StrongestFirst queue;

    // On from the window before: the sound's own phase has moved by one step
    // there, while here it comes from another place.
    Turn InTime(size_t band) const {
        Turn moved{ 0.0f, 0.0f };
        for (size_t channel = 0; channel < before.size(); ++channel) {
            const Turn one = TimesConjugate(before[channel][band], stepBefore[channel][band]);
            moved.r += one.r;
            moved.i += one.i;
        }
        return Direction(Times(turnsBefore[band], Direction(moved)));
    }

    // On from the band next to it: the difference between their phases says
    // where in the window a click is, and that place moves with the tempo.
    Turn InFrequency(size_t band, size_t known) const {
        Turn difference{ 0.0f, 0.0f };
        for (const std::vector<kiss_fft_cpx>& spectrum : reader.spectra) {
            const Turn one = TimesConjugate(spectrum[band], spectrum[known]);
            difference.r += one.r;
            difference.i += one.i;
        }
        difference = Times(difference, band > known ? middle : Turn{ middle.r, -middle.i });
        const float angle = std::atan2(difference.i, difference.r) * static_cast<float>(1.0 / factor - 1.0);
        return Times(turns[known], TurnBy(angle));
    }

    void FindTurns() {
        const size_t bandCount = reader.bandCount;
        float strongest = 0.0f;
        for (size_t band = 0; band < bandCount; ++band)
            strongest = std::max({ strongest, power[band], powerBefore[band] });

        // A number below bandCount is a band of the window before, one above is
        // a band of this one, whose turn is known.
        queue.Clear();
        size_t left = 0;
        for (size_t band = 0; band < bandCount; ++band) {
            open[band] = power[band] > strongest * Negligible;
            if (open[band]) {
                queue.Add(band, powerBefore[band]);
                ++left;
            } else {
                turns[band] = InTime(band);
            }
        }
        auto found = [&](size_t band, const Turn& turn) {
            turns[band] = turn;
            open[band] = 0;
            queue.Add(bandCount + band, power[band]);
            --left;
        };
        while (left > 0) {
            const size_t number = queue.Take();
            if (number < bandCount) {
                if (open[number]) found(number, InTime(number));
                continue;
            }
            const size_t band = number - bandCount;
            if (band + 1 < bandCount && open[band + 1]) found(band + 1, InFrequency(band + 1, band));
            if (band > 0 && open[band - 1]) found(band - 1, InFrequency(band - 1, band));
        }
    }
};

} // namespace

AudioFXResult AudioFX_ChangeTempo(AudioFXBuffer& buffer, float factor) {
    return RunEffect("AudioFX_ChangeTempo", buffer, { { "factor", factor, 0.25f, 4.0f } }, [&] {
        if (factor == 1.0f) return;
        const size_t newFrames = std::max<size_t>(1, static_cast<size_t>(
            std::llround(static_cast<double>(buffer.GetFrameCount()) / factor)));
        Stretcher stretcher(buffer, factor);
        buffer.samples = stretcher.Run(newFrames);
    });
}

} // namespace UltraCanvas
