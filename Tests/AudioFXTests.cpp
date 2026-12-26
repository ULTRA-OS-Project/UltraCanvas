// Tests/AudioFXTests.cpp
// The AudioFX module's effects on sounds whose answer is known: tones,
// impulses, constant levels and silence. Each effect is checked for what it is
// for, and all of them for what they share - a refused call leaves the buffer
// alone, a broken sample does not spread, silence stays silent, channels do not
// mix - and the chain and the waveform envelope.
//
// Self-contained: no test framework, no UI stack, links only AudioFX.
//
// Version: 1.3.0 - the gate and the time stretch
// Version: 1.2.0 - loudness and noise reduction
// Version: 1.1.0 - the limiter, the equalisers, the high shelf
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS
#include "AudioFX/AudioFX.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <numbers>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace UltraCanvas;

static int g_failures = 0;

static void Check(bool ok, const std::string& what) {
    if (ok) return;
    ++g_failures;
    std::printf("FAIL: %s\n", what.c_str());
}

static void CheckClose(double value, double expected, double tolerance, const std::string& what) {
    if (std::fabs(value - expected) <= tolerance) return;
    ++g_failures;
    std::printf("FAIL: %s: %g, expected %g (+-%g)\n", what.c_str(), value, expected, tolerance);
}

// ===== SOUNDS AND HOW TO MEASURE THEM =====

static constexpr int Rate = 44100;

static AudioFXBuffer Tone(double hz, double seconds, float amplitude, int channels = 1, int rate = Rate) {
    AudioFXBuffer buffer{ rate, channels, {} };
    const size_t frames = static_cast<size_t>(seconds * rate);
    for (size_t frame = 0; frame < frames; ++frame) {
        const float value = amplitude * static_cast<float>(
            std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(frame) / rate));
        for (int channel = 0; channel < channels; ++channel) buffer.samples.push_back(value);
    }
    return buffer;
}

static AudioFXBuffer Level(float value, size_t frames, int channels = 1) {
    return { Rate, channels, std::vector<float>(frames * static_cast<size_t>(channels), value) };
}

// White noise of a mean (RMS) level, the same at every call with that `seed`;
// each channel has its own.
static AudioFXBuffer Noise(double level, double seconds, int channels = 1, int rate = Rate, unsigned seed = 1) {
    AudioFXBuffer buffer{ rate, channels, {} };
    const size_t samples = static_cast<size_t>(seconds * rate) * static_cast<size_t>(channels);
    std::minstd_rand random(seed);
    // Evenly spread from -1 to 1, the mean level is one over the root of 3.
    const double scale = level * std::sqrt(3.0) * 2.0 / static_cast<double>(random.max());
    for (size_t i = 0; i < samples; ++i)
        buffer.samples.push_back(static_cast<float>(scale * random() - level * std::sqrt(3.0)));
    return buffer;
}

static AudioFXBuffer Mixed(AudioFXBuffer sound, const AudioFXBuffer& other) {
    for (size_t i = 0; i < sound.samples.size() && i < other.samples.size(); ++i)
        sound.samples[i] += other.samples[i];
    return sound;
}

// One sound after another.
static AudioFXBuffer Joined(const std::vector<AudioFXBuffer>& parts) {
    AudioFXBuffer sound = parts.front();
    for (size_t i = 1; i < parts.size(); ++i)
        sound.samples.insert(sound.samples.end(), parts[i].samples.begin(), parts[i].samples.end());
    return sound;
}

static AudioFXBuffer Impulse(size_t frames) {
    AudioFXBuffer buffer = Level(0.0f, frames);
    buffer.samples[0] = 1.0f;
    return buffer;
}

// The amplitude of one frequency in the middle half of a mono buffer, where an
// effect has settled and the end does not show.
static double AmplitudeAt(const AudioFXBuffer& buffer, double hz) {
    const size_t start = buffer.samples.size() / 4, end = buffer.samples.size() * 3 / 4;
    double real = 0.0, imaginary = 0.0, weights = 0.0;
    for (size_t i = start; i < end; ++i) {
        // A Hann window, so that the other tones do not leak in.
        const double place = static_cast<double>(i - start) / static_cast<double>(end - start);
        const double weight = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * place);
        const double angle = 2.0 * std::numbers::pi * hz * static_cast<double>(i) / buffer.sampleRate;
        real += weight * buffer.samples[i] * std::cos(angle);
        imaginary += weight * buffer.samples[i] * std::sin(angle);
        weights += weight;
    }
    return 2.0 * std::hypot(real, imaginary) / weights;
}

static double Decibels(double ratio) { return 20.0 * std::log10(std::max(ratio, 1e-12)); }

// The mean (RMS) level of a mono buffer between two moments, in seconds.
static double RmsBetween(const AudioFXBuffer& buffer, double from, double to) {
    const size_t start = static_cast<size_t>(from * buffer.sampleRate);
    const size_t end = std::min(buffer.samples.size(), static_cast<size_t>(to * buffer.sampleRate));
    double sum = 0.0;
    for (size_t i = start; i < end; ++i) sum += static_cast<double>(buffer.samples[i]) * buffer.samples[i];
    return std::sqrt(sum / static_cast<double>(end - start));
}

// ===== WHAT ALL EFFECTS SHARE =====

struct NamedEffect {
    const char* name;
    std::function<AudioFXResult(AudioFXBuffer&)> apply;
};

// The profile of a quiet hiss in one channel.
static AudioFXNoiseProfile SomeNoise(int rate) {
    AudioFXNoiseProfile profile;
    if (rate > 0) AudioFX_LearnNoise(Noise(0.01, 0.5, 1, rate), 0.0f, 0.5f, profile);
    return profile;
}

static std::vector<NamedEffect> AllEffects() {
    return {
        { "Gain", [](AudioFXBuffer& b) { return AudioFX_Gain(b, 6.0f); } },
        { "Normalize", [](AudioFXBuffer& b) { return AudioFX_Normalize(b, -3.0f); } },
        { "Compress", [](AudioFXBuffer& b) { return AudioFX_Compress(b); } },
        { "Limit", [](AudioFXBuffer& b) { return AudioFX_Limit(b, { .ceilingDb = -12.0f }); } },
        { "Gate", [](AudioFXBuffer& b) { return AudioFX_Gate(b, { .thresholdDb = -10.0f }); } },
        { "FadeIn", [](AudioFXBuffer& b) { return AudioFX_FadeIn(b, 0.01f); } },
        { "FadeOut", [](AudioFXBuffer& b) { return AudioFX_FadeOut(b, 0.01f); } },
        { "LowPass", [](AudioFXBuffer& b) { return AudioFX_LowPass(b, 1200.0f); } },
        { "HighPass", [](AudioFXBuffer& b) { return AudioFX_HighPass(b, 800.0f); } },
        { "BandPass", [](AudioFXBuffer& b) { return AudioFX_BandPass(b, 1000.0f, 2.0f); } },
        { "LowShelf", [](AudioFXBuffer& b) { return AudioFX_LowShelf(b, 200.0f, 9.0f); } },
        { "HighShelf", [](AudioFXBuffer& b) { return AudioFX_HighShelf(b, 4000.0f, 9.0f); } },
        { "Equalize", [](AudioFXBuffer& b) {
              return AudioFX_Equalize(b, { { .frequencyHz = 300.0f, .gainDb = 6.0f, .q = 2.0f },
                                           { AudioFXBandType::Notch, 1000.0f } }); } },
        { "GraphicEqualizer", [](AudioFXBuffer& b) {
              return AudioFX_GraphicEqualizer(b, { 6, 3, 0, -3, -6, -3, 0, 3, 6, 9 }); } },
        { "ReduceNoise", [](AudioFXBuffer& b) { return AudioFX_ReduceNoise(b, { .reductionDb = 20.0f }); } },
        { "ReduceNoise, learnt", [](AudioFXBuffer& b) { return AudioFX_ReduceNoise(b, SomeNoise(b.sampleRate)); } },
        { "NormalizeLoudness", [](AudioFXBuffer& b) { return AudioFX_NormalizeLoudness(b, -20.0f); } },
        { "Delay", [](AudioFXBuffer& b) { return AudioFX_Delay(b, { .delayMs = 10.0f }); } },
        { "Reverb", [](AudioFXBuffer& b) { return AudioFX_Reverb(b); } },
        { "Tremolo", [](AudioFXBuffer& b) { return AudioFX_Tremolo(b, 5.0f, 0.8f); } },
        { "Flanger", [](AudioFXBuffer& b) { return AudioFX_Flanger(b, 0.5f, 2.0f); } },
        { "Vibrato", [](AudioFXBuffer& b) { return AudioFX_Vibrato(b, 5.0f, 3.0f); } },
        { "Saturation", [](AudioFXBuffer& b) { return AudioFX_Saturation(b, 6.0f); } },
        { "BitCrush", [](AudioFXBuffer& b) { return AudioFX_BitCrush(b, 6, 4); } },
        { "ChangeSpeed", [](AudioFXBuffer& b) { return AudioFX_ChangeSpeed(b, 1.5f); } },
        { "ChangeTempo", [](AudioFXBuffer& b) { return AudioFX_ChangeTempo(b, 1.3f); } },
        { "Reverse", [](AudioFXBuffer& b) { return AudioFX_Reverse(b); } },
    };
}

static void TestEveryEffect() {
    const float broken[] = { std::numeric_limits<float>::quiet_NaN(),
                             std::numeric_limits<float>::infinity(),
                             -std::numeric_limits<float>::infinity() };
    Check(AllEffects().size() == 27, "twenty-six effects, one of them in two ways");
    for (const NamedEffect& effect : AllEffects()) {
        const std::string name = effect.name;

        // No sound: refused, never a crash.
        AudioFXBuffer empty;
        Check(effect.apply(empty).code == AudioFXResultCode::EmptyBuffer, name + " refuses an empty buffer");
        AudioFXBuffer ragged{ Rate, 2, { 0.1f, 0.2f, 0.3f } };
        Check(!effect.apply(ragged), name + " refuses half a frame");
        AudioFXBuffer noRate{ 0, 1, { 0.1f, 0.2f } };
        Check(!effect.apply(noRate), name + " refuses a sample rate of zero");

        // One frame is a sound too.
        AudioFXBuffer single = Level(0.5f, 1, 2);
        Check(effect.apply(single) && single.IsValid(), name + " takes a single frame");

        AudioFXBuffer silence = Level(0.0f, 4000, 2);
        Check(static_cast<bool>(effect.apply(silence)), name + " takes silence");
        Check(AudioFX_GetPeak(silence) == 0.0f, name + " leaves silence silent");

        // A broken sample at the start is one silent sample, not a ruined track.
        for (float bad : broken) {
            AudioFXBuffer damaged = Tone(440.0, 0.1, 0.5f);
            damaged.samples[10] = bad;
            AudioFXBuffer mended = Tone(440.0, 0.1, 0.5f);
            mended.samples[10] = 0.0f;
            Check(effect.apply(damaged) && effect.apply(mended) && damaged.samples == mended.samples,
                  name + " treats a broken sample as silence");
        }

        // Each channel on its own: the right one silent stays silent, the left
        // one is what it is alone.
        AudioFXBuffer mono = Tone(440.0, 0.1, 0.5f);
        AudioFXBuffer stereo{ Rate, 2, {} };
        for (float sample : mono.samples) { stereo.samples.push_back(sample); stereo.samples.push_back(0.0f); }
        Check(effect.apply(mono) && effect.apply(stereo), name + " takes one and two channels");
        bool leftSame = mono.samples.size() * 2 == stereo.samples.size(), rightSilent = true;
        for (size_t frame = 0; leftSame && frame < mono.samples.size(); ++frame) {
            leftSame = mono.samples[frame] == stereo.samples[frame * 2];
            rightSilent = rightSilent && stereo.samples[frame * 2 + 1] == 0.0f;
        }
        Check(leftSame, name + " gives the left channel what it gives a mono sound");
        Check(rightSilent, name + " leaves a silent channel silent");

        // The same input gives the same output: nothing is kept between calls.
        AudioFXBuffer first = Tone(330.0, 0.1, 0.5f), second = first;
        Check(effect.apply(first) && effect.apply(second) && first.samples == second.samples,
              name + " keeps nothing between calls");
    }
}

static void TestRefusedParameters() {
    const float notANumber = std::numeric_limits<float>::quiet_NaN();
    const float infinite = std::numeric_limits<float>::infinity();
    const NamedEffect refused[] = {
        { "gain NaN", [=](AudioFXBuffer& b) { return AudioFX_Gain(b, notANumber); } },
        { "gain infinite", [=](AudioFXBuffer& b) { return AudioFX_Gain(b, infinite); } },
        { "normalize above full scale", [](AudioFXBuffer& b) { return AudioFX_Normalize(b, 1.0f); } },
        { "threshold above full scale", [](AudioFXBuffer& b) { return AudioFX_Compress(b, { .thresholdDb = 3.0f }); } },
        { "ratio below 1", [](AudioFXBuffer& b) { return AudioFX_Compress(b, { .ratio = 0.5f }); } },
        { "ratio infinite", [=](AudioFXBuffer& b) { return AudioFX_Compress(b, { .ratio = infinite }); } },
        { "attack below 0", [](AudioFXBuffer& b) { return AudioFX_Compress(b, { .attackMs = -1.0f }); } },
        { "ceiling above full scale", [](AudioFXBuffer& b) { return AudioFX_Limit(b, { .ceilingDb = 0.1f }); } },
        { "limiter gain NaN", [=](AudioFXBuffer& b) { return AudioFX_Limit(b, { .gainDb = notANumber }); } },
        { "look-ahead below 0", [](AudioFXBuffer& b) { return AudioFX_Limit(b, { .lookaheadMs = -1.0f }); } },
        { "release infinite", [=](AudioFXBuffer& b) { return AudioFX_Limit(b, { .releaseMs = infinite }); } },
        { "gate threshold above full scale", [](AudioFXBuffer& b) { return AudioFX_Gate(b, { .thresholdDb = 1.0f }); } },
        { "gate reduction NaN", [=](AudioFXBuffer& b) { return AudioFX_Gate(b, { .reductionDb = notANumber }); } },
        { "gate attack below 0", [](AudioFXBuffer& b) { return AudioFX_Gate(b, { .attackMs = -1.0f }); } },
        { "gate hold infinite", [=](AudioFXBuffer& b) { return AudioFX_Gate(b, { .holdMs = infinite }); } },
        { "gate release above 10 s", [](AudioFXBuffer& b) { return AudioFX_Gate(b, { .releaseMs = 10001.0f }); } },
        { "gate hysteresis below 0", [](AudioFXBuffer& b) { return AudioFX_Gate(b, { .hysteresisDb = -1.0f }); } },
        { "fade below 0", [](AudioFXBuffer& b) { return AudioFX_FadeIn(b, -1.0f); } },
        { "fade NaN", [=](AudioFXBuffer& b) { return AudioFX_FadeOut(b, notANumber); } },
        { "cutoff 0", [](AudioFXBuffer& b) { return AudioFX_LowPass(b, 0.0f); } },
        { "cutoff below 0", [](AudioFXBuffer& b) { return AudioFX_HighPass(b, -100.0f); } },
        { "q 0", [](AudioFXBuffer& b) { return AudioFX_BandPass(b, 1000.0f, 0.0f); } },
        { "corner NaN", [=](AudioFXBuffer& b) { return AudioFX_LowShelf(b, notANumber, 3.0f); } },
        { "high shelf gain", [](AudioFXBuffer& b) { return AudioFX_HighShelf(b, 4000.0f, 61.0f); } },
        { "band at 0 Hz", [](AudioFXBuffer& b) { return AudioFX_Equalize(b, { { .frequencyHz = 0.0f } }); } },
        { "band gain", [](AudioFXBuffer& b) { return AudioFX_Equalize(b, { {}, { .gainDb = -61.0f } }); } },
        { "band q NaN", [=](AudioFXBuffer& b) { return AudioFX_Equalize(b, { { .q = notANumber } }); } },
        { "band of no type", [](AudioFXBuffer& b) {
              return AudioFX_Equalize(b, { { static_cast<AudioFXBandType>(6) } }); } },
        { "slider above 24 dB", [](AudioFXBuffer& b) {
              return AudioFX_GraphicEqualizer(b, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 24.5f }); } },
        { "slider NaN", [=](AudioFXBuffer& b) { return AudioFX_GraphicEqualizer(b, { notANumber }); } },
        { "noise reduction above 60 dB", [](AudioFXBuffer& b) { return AudioFX_ReduceNoise(b, { .reductionDb = 61.0f }); } },
        { "noise sensitivity NaN", [=](AudioFXBuffer& b) {
              return AudioFX_ReduceNoise(b, SomeNoise(Rate), { .sensitivityDb = notANumber }); } },
        { "noise profile that is empty", [](AudioFXBuffer& b) { return AudioFX_ReduceNoise(b, AudioFXNoiseProfile()); } },
        { "noise profile of another rate", [](AudioFXBuffer& b) { return AudioFX_ReduceNoise(b, SomeNoise(48000)); } },
        { "noise profile of other channels", [](AudioFXBuffer& b) {
              AudioFXNoiseProfile profile = SomeNoise(Rate);
              profile.bands.resize(3, profile.bands[0]);
              return AudioFX_ReduceNoise(b, profile); } },
        { "noise profile that is damaged", [=](AudioFXBuffer& b) {
              AudioFXNoiseProfile profile = SomeNoise(Rate);
              profile.bands[0][7] = notANumber;
              return AudioFX_ReduceNoise(b, profile); } },
        { "noise profile cut short", [](AudioFXBuffer& b) {
              AudioFXNoiseProfile profile = SomeNoise(Rate);
              profile.bands[0].pop_back();
              return AudioFX_ReduceNoise(b, profile); } },
        { "loudness above 0", [](AudioFXBuffer& b) { return AudioFX_NormalizeLoudness(b, 1.0f); } },
        { "loudness peak NaN", [=](AudioFXBuffer& b) { return AudioFX_NormalizeLoudness(b, -16.0f, notANumber); } },
        { "feedback 1", [](AudioFXBuffer& b) { return AudioFX_Delay(b, { .feedback = 1.0f }); } },
        { "delay 0", [](AudioFXBuffer& b) { return AudioFX_Delay(b, { .delayMs = 0.0f }); } },
        { "tail below 0", [](AudioFXBuffer& b) { return AudioFX_Delay(b, { .tailSeconds = -1.0f }); } },
        { "room above 1", [](AudioFXBuffer& b) { return AudioFX_Reverb(b, { .roomSize = 1.5f }); } },
        { "tremolo rate 0", [](AudioFXBuffer& b) { return AudioFX_Tremolo(b, 0.0f, 0.5f); } },
        { "tremolo depth above 1", [](AudioFXBuffer& b) { return AudioFX_Tremolo(b, 5.0f, 2.0f); } },
        { "flanger depth below 0", [](AudioFXBuffer& b) { return AudioFX_Flanger(b, 1.0f, -1.0f); } },
        { "vibrato rate infinite", [=](AudioFXBuffer& b) { return AudioFX_Vibrato(b, infinite, 1.0f); } },
        { "drive 0", [](AudioFXBuffer& b) { return AudioFX_Saturation(b, 0.0f); } },
        { "one bit", [](AudioFXBuffer& b) { return AudioFX_BitCrush(b, 1); } },
        { "downsample 0", [](AudioFXBuffer& b) { return AudioFX_BitCrush(b, 8, 0); } },
        { "speed 0", [](AudioFXBuffer& b) { return AudioFX_ChangeSpeed(b, 0.0f); } },
        { "speed below 0", [](AudioFXBuffer& b) { return AudioFX_ChangeSpeed(b, -2.0f); } },
        { "speed NaN", [=](AudioFXBuffer& b) { return AudioFX_ChangeSpeed(b, notANumber); } },
        { "tempo below a quarter", [](AudioFXBuffer& b) { return AudioFX_ChangeTempo(b, 0.24f); } },
        { "tempo above 4", [](AudioFXBuffer& b) { return AudioFX_ChangeTempo(b, 4.1f); } },
        { "tempo NaN", [=](AudioFXBuffer& b) { return AudioFX_ChangeTempo(b, notANumber); } },
    };
    for (const NamedEffect& effect : refused) {
        const std::string name = effect.name;
        AudioFXBuffer buffer = Tone(440.0, 0.05, 0.5f);
        const std::vector<float> before = buffer.samples;
        const AudioFXResult result = effect.apply(buffer);
        Check(result.code == AudioFXResultCode::InvalidArgument, name + " is refused");
        Check(result.message.rfind("AudioFX_", 0) == 0, name + " names the function in its message");
        Check(buffer.samples == before, name + " leaves the buffer as it was");
    }
}

// ===== VOLUME AND DYNAMICS =====

static void TestVolume() {
    AudioFXBuffer buffer = Level(0.25f, 100);
    Check(static_cast<bool>(AudioFX_Gain(buffer, 6.0206f)), "gain");
    CheckClose(buffer.samples[50], 0.5, 1e-5, "+6.02 dB doubles");
    AudioFX_Gain(buffer, -20.0f);
    CheckClose(buffer.samples[50], 0.05, 1e-6, "-20 dB is a tenth");

    buffer = Tone(440.0, 0.5, 0.2f);
    AudioFX_Normalize(buffer, 0.0f);
    CheckClose(AudioFX_GetPeak(buffer), 1.0, 1e-5, "normalize to full scale");
    AudioFX_Normalize(buffer, -6.0206f);
    CheckClose(AudioFX_GetPeak(buffer), 0.5, 1e-5, "normalize to half");
    buffer = Level(0.0f, 10);
    buffer.samples[3] = -0.4f;   // the lowest sample counts as well as the highest
    AudioFX_Normalize(buffer, 0.0f);
    CheckClose(buffer.samples[3], -1.0, 1e-6, "normalize by a negative peak");

    buffer = Level(1.0f, 1000);
    AudioFX_FadeIn(buffer, 500.0f / Rate);
    Check(buffer.samples[0] == 0.0f, "a fade in begins in silence");
    CheckClose(buffer.samples[250], 0.5, 0.01, "a fade in is half way in the middle");
    Check(buffer.samples[500] == 1.0f && buffer.samples[999] == 1.0f, "a fade in leaves the rest");
    buffer = Level(1.0f, 1000);
    AudioFX_FadeOut(buffer, 500.0f / Rate);
    Check(buffer.samples[999] == 0.0f, "a fade out ends in silence");
    Check(buffer.samples[0] == 1.0f && buffer.samples[499] == 1.0f, "a fade out leaves the rest");
    buffer = Level(1.0f, 1000);
    Check(static_cast<bool>(AudioFX_FadeOut(buffer, 60.0f)), "a fade longer than the sound");
    CheckClose(buffer.samples[500], 0.5, 0.01, "... spans all of it");
    buffer = Level(1.0f, 10);
    AudioFX_FadeIn(buffer, 0.0f);
    Check(buffer.samples[0] == 1.0f, "a fade of no length changes nothing");
}

static void TestCompressor() {
    // Settled on a constant level: 0 dB is 20 dB over the threshold, 4:1 lets 5
    // through, so 15 dB go.
    const AudioFXCompressorParams plain{ .thresholdDb = -20.0f, .ratio = 4.0f, .autoMakeup = false };
    AudioFXBuffer loud = Level(1.0f, Rate);
    AudioFX_Compress(loud, plain);
    CheckClose(Decibels(loud.samples.back()), -15.0, 0.05, "4:1 at 20 dB over");
    AudioFXBuffer quiet = Level(0.05f, Rate);
    AudioFX_Compress(quiet, plain);
    CheckClose(quiet.samples.back(), 0.05, 1e-6, "below the threshold nothing happens");

    AudioFXCompressorParams made = plain;
    made.makeupGainDb = 6.0f;
    quiet = Level(0.05f, Rate);
    AudioFX_Compress(quiet, made);
    CheckClose(Decibels(quiet.samples.back() / 0.05), 6.0, 0.01, "makeup gain is added");
    quiet = Level(0.05f, Rate);
    AudioFX_Compress(quiet, { .thresholdDb = -20.0f, .ratio = 4.0f });
    CheckClose(Decibels(quiet.samples.back() / 0.05), 7.5, 0.01, "automatic makeup is half of the 15 dB");

    // The attack: the first moment passes, 50 ms later the gain is down.
    loud = Level(1.0f, Rate);
    AudioFX_Compress(loud, { .thresholdDb = -20.0f, .ratio = 4.0f, .attackMs = 10.0f, .autoMakeup = false });
    Check(loud.samples[1] > 0.9f, "the attack lets the first moment through");
    CheckClose(Decibels(loud.samples[Rate / 20]), -15.0, 0.1, "after five attack times it is settled");
    loud = Level(1.0f, 100);
    AudioFX_Compress(loud, { .thresholdDb = -20.0f, .ratio = 4.0f, .attackMs = 0.0f, .autoMakeup = false });
    CheckClose(Decibels(loud.samples[0]), -15.0, 0.05, "an attack of 0 ms reacts at once");

    // The louder channel sets the gain of both.
    AudioFXBuffer stereo{ Rate, 2, {} };
    for (int frame = 0; frame < Rate; ++frame) { stereo.samples.push_back(1.0f); stereo.samples.push_back(0.01f); }
    AudioFX_Compress(stereo, plain);
    CheckClose(stereo.samples[stereo.samples.size() - 2] / stereo.samples.back(), 100.0, 0.01,
               "the channels keep their balance");
}

// The volume a constant level was given at one frame.
static double VolumeAt(const AudioFXBuffer& after, const AudioFXBuffer& before, size_t frame) {
    return static_cast<double>(after.samples[frame]) / before.samples[frame];
}

static void TestGate() {
    // Quiet, loud from second 1 to 2, quiet: constant levels, so that every
    // sample shows the volume.
    const size_t second = static_cast<size_t>(Rate);
    const AudioFXBuffer sound = Joined({ Level(0.001f, second), Level(0.5f, second), Level(0.001f, 2 * second) });
    const AudioFXGateParams params{ .thresholdDb = -40.0f, .reductionDb = 40.0f, .attackMs = 10.0f,
                                    .holdMs = 100.0f, .releaseMs = 200.0f };
    AudioFXBuffer gated = sound;
    Check(static_cast<bool>(AudioFX_Gate(gated, params)), "gate");
    const auto decibelsAt = [&](double seconds) {
        return Decibels(VolumeAt(gated, sound, static_cast<size_t>(seconds * Rate)));
    };
    CheckClose(decibelsAt(0.0), -40.0, 0.01, "closed at the start");
    CheckClose(decibelsAt(0.98), -40.0, 0.01, "closed until just before the sound");
    CheckClose(VolumeAt(gated, sound, second - Rate / 200), 0.5, 0.01, "half open half the attack before it");
    CheckClose(VolumeAt(gated, sound, second - 1), 1.0, 0.01, "open when it comes");
    bool untouched = true;
    for (size_t i = second; i < static_cast<size_t>(2.12 * Rate); ++i)
        untouched = untouched && gated.samples[i] == sound.samples[i];
    Check(untouched, "the sound and the hold after it are not touched");
    // Half a wave of 20 Hz (25 ms) and the hold, then evenly in decibels.
    CheckClose(decibelsAt(2.125 + 0.050), -10.0, 0.1, "a quarter closed");
    CheckClose(decibelsAt(2.125 + 0.150), -30.0, 0.1, "three quarters closed");
    CheckClose(decibelsAt(2.125 + 0.205), -40.0, 0.01, "closed again");
    CheckClose(decibelsAt(3.9), -40.0, 0.01, "closed to the end");

    // At once, without a hold and the ramps.
    gated = sound;
    AudioFX_Gate(gated, { .thresholdDb = -40.0f, .reductionDb = 12.0f, .attackMs = 0.0f, .holdMs = 0.0f, .releaseMs = 0.0f });
    CheckClose(Decibels(VolumeAt(gated, sound, second - 1)), -12.0, 0.01, "no attack");
    CheckClose(VolumeAt(gated, sound, second), 1.0, 0.0, "the first loud sample is there");
    CheckClose(decibelsAt(2.024), 0.0, 0.0, "open for half a wave more");
    CheckClose(decibelsAt(2.026), -12.0, 0.01, "no release");

    // It opens above the threshold and closes further below it.
    const auto volumeAfter = [](double levelDb, float hysteresisDb) {
        const AudioFXBuffer before = Joined({ Level(0.5f, 1000), Level(static_cast<float>(std::pow(10.0, levelDb / 20.0)), Rate) });
        AudioFXBuffer after = before;
        AudioFX_Gate(after, { .thresholdDb = -40.0f, .reductionDb = 20.0f, .hysteresisDb = hysteresisDb });
        return Decibels(VolumeAt(after, before, before.samples.size() - 1));
    };
    CheckClose(volumeAfter(-45.0, 6.0f), 0.0, 0.0, "a little below the threshold it stays open");
    CheckClose(volumeAfter(-47.0, 6.0f), -20.0, 0.01, "further below it closes");
    CheckClose(volumeAfter(-41.0, 0.0f), -20.0, 0.01, "without hysteresis it closes right below");
    AudioFXBuffer below = Level(0.0099f, Rate), above = Level(0.0101f, Rate);
    AudioFX_Gate(below, { .thresholdDb = -40.0f, .reductionDb = 20.0f });
    AudioFX_Gate(above, { .thresholdDb = -40.0f, .reductionDb = 20.0f });
    CheckClose(below.samples[Rate / 2], 0.00099, 1e-7, "right below the threshold it does not open");
    Check(above.samples[Rate / 2] == 0.0101f, "right above it does");

    // A pause shorter than the hold is part of the sound; in a longer one the
    // volume goes down and comes up again without a jump.
    for (double pause : { 0.12, 0.2, 0.33, 0.6 }) {
        const AudioFXBuffer before = Joined({ Level(0.5f, 5000), Level(0.001f, static_cast<size_t>(pause * Rate)), Level(0.5f, 5000) });
        AudioFXBuffer after = before;
        AudioFX_Gate(after, params);
        double lowest = 1.0, jump = 0.0;
        for (size_t i = 1; i < before.samples.size(); ++i) {
            lowest = std::min(lowest, VolumeAt(after, before, i));
            jump = std::max(jump, std::fabs(VolumeAt(after, before, i) - VolumeAt(after, before, i - 1)));
        }
        Check((pause < 0.125) == (lowest == 1.0), "the hold bridges a short pause");
        Check(jump < 0.0025, "the volume never jumps");
    }

    // The zeros of a low tone are no pauses.
    AudioFXBuffer hum = Tone(20.0, 1.0, 0.5f);
    const std::vector<float> asItWas = hum.samples;
    AudioFX_Gate(hum, { .thresholdDb = -8.0f, .attackMs = 100.0f, .holdMs = 0.0f, .releaseMs = 0.0f, .hysteresisDb = 0.0f });
    Check(std::equal(asItWas.begin() + Rate / 10, asItWas.end(), hum.samples.begin() + Rate / 10), "a tone of 20 Hz passes");

    // All channels go together.
    AudioFXBuffer stereo{ Rate, 2, {} };
    for (size_t i = 0; i < 2 * second; ++i) {
        stereo.samples.push_back(i < second ? 0.001f : 0.5f);
        stereo.samples.push_back(0.0005f);
    }
    AudioFX_Gate(stereo, params);
    CheckClose(stereo.samples[1], 0.000005, 1e-9, "a quiet channel is closed with the other");
    Check(stereo.samples[3 * second + 1] == 0.0005f, "and open with it");

    gated = sound;
    AudioFX_Gate(gated, { .thresholdDb = -40.0f, .reductionDb = 0.0f });
    Check(gated.samples == sound.samples, "a reduction of 0 changes nothing");
    gated = Level(0.001f, 1000);
    AudioFX_Gate(gated);
    CheckClose(gated.samples[999] * 1e6, 1.0, 1e-4, "what never gets loud is 60 dB quieter");
}

static void TestLimiter() {
    // Whatever goes in, nothing comes out above the ceiling.
    const float half = std::pow(10.0f, -6.0f / 20.0f);
    std::vector<AudioFXBuffer> loud = { Tone(50.0, 0.5, 1.0f), Tone(5000.0, 0.5, 3.0f, 2), Level(1.0f, 5000),
                                        Impulse(3000), Level(1e38f, 50), Level(0.9f, 1) };
    AudioFXBuffer noise{ Rate, 2, {} };
    unsigned random = 1;
    for (int i = 0; i < 2 * Rate; ++i) {
        random = random * 1664525u + 1013904223u;
        // Every now and then a sample far above the others.
        noise.samples.push_back((static_cast<float>(random >> 8) / 8388608.0f - 1.0f) * (i % 977 ? 0.4f : 4.0f));
    }
    loud.push_back(noise);
    loud.push_back(Impulse(100));
    std::reverse(loud.back().samples.begin(), loud.back().samples.end());   // the peak at the very end
    for (const AudioFXBuffer& sound : loud) {
        for (float lookahead : { 0.0f, 0.1f, 5.0f, 100.0f }) {
            for (float release : { 0.0f, 1.0f, 100.0f }) {
                for (float gain : { -3.0f, 0.0f, 12.0f, 120.0f }) {
                    AudioFXBuffer buffer = sound;
                    Check(AudioFX_Limit(buffer, { -6.0f, gain, lookahead, release }) &&
                          buffer.samples.size() == sound.samples.size() && AudioFX_GetPeak(buffer) <= half,
                          "nothing above the ceiling");
                }
            }
        }
    }

    // It gets there by its volume, which both channels share. Were that ever too
    // high, the louder one would be cut off at the ceiling and the other not.
    for (float lookahead : { 0.0f, 0.1f, 5.0f }) {
        AudioFXBuffer buffer = noise;
        AudioFX_Limit(buffer, { -6.0f, 12.0f, lookahead, 1.0f });
        double difference = 0.0;
        for (size_t i = 0; i < noise.samples.size(); i += 2)
            difference = std::max(difference, std::fabs(static_cast<double>(buffer.samples[i]) * noise.samples[i + 1] -
                                                        static_cast<double>(buffer.samples[i + 1]) * noise.samples[i]));
        Check(difference < 1e-6, "no sample is cut off");
    }

    // What stays below the ceiling is not touched, not by a rounding error.
    AudioFXBuffer quiet = Tone(440.0, 0.5, 0.49f);
    const std::vector<float> before = quiet.samples;
    AudioFX_Limit(quiet, { .ceilingDb = -6.0f });
    Check(quiet.samples == before, "a sound below the ceiling is unchanged");
    AudioFX_Limit(quiet, { .ceilingDb = 0.0f, .gainDb = 6.0f });
    CheckClose(quiet.samples[1000] / before[1000], 1.9953, 1e-4, "the gain is added where there is room");

    // One peak of 1.0 in a level of 0.4, at a ceiling of 0.5: the volume goes
    // down to a half just before it and comes back afterwards.
    AudioFXBuffer peak = Level(0.4f, Rate);
    const size_t at = 10000, ahead = 220;   // 5 ms at 44.1 kHz
    peak.samples[at] = 1.0f;
    AudioFX_Limit(peak, { .ceilingDb = -6.0206f, .lookaheadMs = 5.0f, .releaseMs = 100.0f });
    Check(peak.samples[at - ahead - 1] == 0.4f, "nothing happens before the look-ahead");
    CheckClose(peak.samples[at - ahead / 2], 0.3, 0.002, "half way there in the middle of it");
    CheckClose(peak.samples[at], 0.5, 1e-5, "the peak itself is at the ceiling");
    bool falling = true;
    for (size_t i = at - ahead; i < at; ++i) falling = falling && peak.samples[i] <= peak.samples[i - 1];
    Check(falling, "and the way down is a ramp");
    CheckClose(peak.samples[at + ahead / 2 + 4410], 0.4 - 0.2 * std::exp(-1.0), 0.003, "back after the release time");
    CheckClose(peak.samples[at + 5 * 4410], 0.4, 0.002, "and all the way in the end");

    peak = Level(0.4f, 100);
    peak.samples[50] = 1.0f;
    AudioFX_Limit(peak, { .ceilingDb = -6.0206f, .lookaheadMs = 0.0f, .releaseMs = 0.0f });
    Check(peak.samples[49] == 0.4f && peak.samples[51] == 0.4f, "without times only the peak itself is touched");

    // It turns the volume down instead of cutting the wave off: a tone stays a
    // tone. Clipped at the same place its third harmonic is at -11 dB.
    AudioFXBuffer tone = Tone(1000.0, 1.0, 1.0f);
    AudioFX_Limit(tone, { .ceilingDb = -12.0f });
    CheckClose(Decibels(AmplitudeAt(tone, 1000.0)), -12.0, 0.1, "a loud tone comes down to the ceiling");
    Check(Decibels(AmplitudeAt(tone, 3000.0) / AmplitudeAt(tone, 1000.0)) < -60.0, "without distortion");

    AudioFXBuffer stereo{ Rate, 2, {} };
    for (int frame = 0; frame < 5000; ++frame) { stereo.samples.push_back(1.0f); stereo.samples.push_back(0.01f); }
    AudioFX_Limit(stereo, { .ceilingDb = -12.0f });
    CheckClose(stereo.samples[4000] / stereo.samples[4001], 100.0, 0.01, "the limiter keeps the channels' balance");
}

// ===== FILTERS =====

static double GainOf(double hz, const std::function<AudioFXResult(AudioFXBuffer&)>& effect, int rate = Rate) {
    AudioFXBuffer buffer = Tone(hz, 1.0, 0.5f, 1, rate);
    effect(buffer);
    return Decibels(AmplitudeAt(buffer, hz) / 0.5);
}

static void TestFilters() {
    auto lowPass = [](AudioFXBuffer& b) { return AudioFX_LowPass(b, 1000.0f); };
    CheckClose(GainOf(100.0, lowPass), 0.0, 0.1, "low-pass 1 kHz at 100 Hz");
    CheckClose(GainOf(1000.0, lowPass), -3.01, 0.05, "low-pass at its cutoff");
    CheckClose(GainOf(4000.0, lowPass), -24.4, 0.6, "low-pass two octaves up");
    auto highPass = [](AudioFXBuffer& b) { return AudioFX_HighPass(b, 1000.0f); };
    CheckClose(GainOf(8000.0, highPass), 0.0, 0.1, "high-pass 1 kHz at 8 kHz");
    CheckClose(GainOf(1000.0, highPass), -3.01, 0.05, "high-pass at its cutoff");
    CheckClose(GainOf(250.0, highPass), -24.1, 0.3, "high-pass two octaves down");
    auto bandPass = [](AudioFXBuffer& b) { return AudioFX_BandPass(b, 1000.0f, 2.0f); };
    CheckClose(GainOf(1000.0, bandPass), 0.0, 0.05, "band-pass at its centre");
    Check(GainOf(200.0, bandPass) < -18.0 && GainOf(5000.0, bandPass) < -18.0, "band-pass outside its band");
    auto shelf = [](AudioFXBuffer& b) { return AudioFX_LowShelf(b, 200.0f, 9.0f); };
    CheckClose(GainOf(20.0, shelf), 9.0, 0.1, "low shelf below its corner");
    CheckClose(GainOf(200.0, shelf), 4.5, 0.1, "low shelf at its corner");
    CheckClose(GainOf(5000.0, shelf), 0.0, 0.1, "low shelf above its corner");
    CheckClose(GainOf(400.0, shelf), 0.61, 0.03, "low shelf an octave above its corner");
    auto treble = [](AudioFXBuffer& b) { return AudioFX_HighShelf(b, 3000.0f, 9.0f); };
    CheckClose(GainOf(200.0, treble), 0.0, 0.1, "high shelf below its corner");
    CheckClose(GainOf(3000.0, treble), 4.5, 0.1, "high shelf at its corner");
    CheckClose(GainOf(18000.0, treble), 9.0, 0.1, "high shelf above its corner");
    CheckClose(GainOf(1500.0, treble), 0.61, 0.08, "high shelf an octave below its corner");

    // A frequency the sample rate cannot hold: 15 kHz on speech recorded at
    // 16 kHz. The filter must not start to swing by itself.
    auto tooHigh = [](AudioFXBuffer& b) { return AudioFX_LowPass(b, 15000.0f); };
    CheckClose(GainOf(1000.0, tooHigh, 16000), 0.0, 0.1, "a low-pass above half the sample rate passes everything");
    for (float hz : { 7999.0f, 8000.0f, 8001.0f, 16000.0f, 1e9f }) {
        const NamedEffect filters[] = {
            { "low-pass", [=](AudioFXBuffer& b) { return AudioFX_LowPass(b, hz, 0.05f); } },
            { "low-pass, sharp", [=](AudioFXBuffer& b) { return AudioFX_LowPass(b, hz, 10.0f); } },
            { "high-pass", [=](AudioFXBuffer& b) { return AudioFX_HighPass(b, hz); } },
            { "band-pass", [=](AudioFXBuffer& b) { return AudioFX_BandPass(b, hz, 8.0f); } },
            { "low shelf", [=](AudioFXBuffer& b) { return AudioFX_LowShelf(b, hz, 0.0f); } },
            { "high shelf", [=](AudioFXBuffer& b) { return AudioFX_HighShelf(b, hz, 24.0f); } },
            { "peak", [=](AudioFXBuffer& b) { return AudioFX_Equalize(b, { { .frequencyHz = hz, .gainDb = 24.0f } }); } },
            { "notch", [=](AudioFXBuffer& b) { return AudioFX_Equalize(b, { { AudioFXBandType::Notch, hz } }); } },
        };
        for (const NamedEffect& filter : filters) {
            AudioFXBuffer speech = Tone(1000.0, 2.0, 0.5f, 1, 16000);
            Check(static_cast<bool>(filter.apply(speech)), std::string(filter.name) + " at a frequency too high");
            Check(AudioFX_GetPeak(speech) < 0.75f, std::string(filter.name) + " stays stable at a frequency too high");
        }
    }
}

// ===== EQUALISERS =====

static void TestEqualizer() {
    using Band = AudioFXEqualizerBand;
    using Type = AudioFXBandType;

    // A peak: its gain at its frequency, nothing far away.
    auto presence = [](AudioFXBuffer& b) {
        return AudioFX_Equalize(b, { { .frequencyHz = 2000.0f, .gainDb = 8.0f, .q = 2.0f } }); };
    CheckClose(GainOf(2000.0, presence), 8.0, 0.02, "a peak at its frequency");
    CheckClose(GainOf(100.0, presence), 0.0, 0.05, "a peak far below");
    CheckClose(GainOf(18000.0, presence), 0.0, 0.05, "a peak far above");
    auto wide = [](AudioFXBuffer& b) {
        return AudioFX_Equalize(b, { { .frequencyHz = 2000.0f, .gainDb = 8.0f, .q = 0.5f } }); };
    Check(GainOf(1000.0, wide) > GainOf(1000.0, presence) + 2.0, "a small q is wide");
    auto hum = [](AudioFXBuffer& b) { return AudioFX_Equalize(b, { { Type::Notch, 50.0f, 0.0f, 5.0f } }); };
    Check(GainOf(50.0, hum) < -60.0, "a notch takes its frequency out");
    CheckClose(GainOf(100.0, hum), 0.0, 0.2, "and leaves the octave above");

    // The bands that are effects of their own do exactly what those do.
    const std::pair<Band, NamedEffect> same[] = {
        { { Type::LowShelf, 200.0f, 9.0f }, { "low shelf", [](AudioFXBuffer& b) { return AudioFX_LowShelf(b, 200.0f, 9.0f); } } },
        { { Type::HighShelf, 4000.0f, -9.0f }, { "high shelf", [](AudioFXBuffer& b) { return AudioFX_HighShelf(b, 4000.0f, -9.0f); } } },
        { { Type::LowPass, 900.0f, 0.0f, 3.0f }, { "low-pass", [](AudioFXBuffer& b) { return AudioFX_LowPass(b, 900.0f, 3.0f); } } },
        { { Type::HighPass, 900.0f, 0.0f, 3.0f }, { "high-pass", [](AudioFXBuffer& b) { return AudioFX_HighPass(b, 900.0f, 3.0f); } } },
    };
    for (const auto& [band, effect] : same) {
        AudioFXBuffer viaBand = Tone(700.0, 0.2, 0.5f), viaEffect = viaBand;
        AudioFX_Equalize(viaBand, { band });
        effect.apply(viaEffect);
        double difference = 0.0;
        for (size_t i = 0; i < viaBand.samples.size(); ++i)
            difference = std::max(difference, std::fabs(static_cast<double>(viaBand.samples[i]) - viaEffect.samples[i]));
        Check(difference < 1e-4, std::string("the band and the effect agree: ") + effect.name);
    }

    // No bands, or bands of no gain, change nothing.
    AudioFXBuffer buffer = Tone(440.0, 0.2, 0.5f);
    const std::vector<float> before = buffer.samples;
    AudioFX_Equalize(buffer, {});
    Check(buffer.samples == before, "no bands");
    AudioFX_Equalize(buffer, { { Type::Peak, 300.0f }, { Type::LowShelf, 100.0f }, { Type::HighShelf, 5000.0f } });
    Check(buffer.samples == before, "bands of 0 dB");
    AudioFX_GraphicEqualizer(buffer, {});
    Check(buffer.samples == before, "sliders at 0 dB");

    const AudioFXResult refused = AudioFX_Equalize(buffer, { {}, { .q = 0.0f }, {} });
    Check(refused.message.find("q is out of its range in band 2 of 3") != std::string::npos,
          "the message names the band: " + refused.message);

    // The curve is what a tone measures.
    const std::vector<Band> bands = { { Type::HighPass, 60.0f }, { Type::Peak, 400.0f, -7.0f, 1.5f },
                                      { Type::Peak, 3000.0f, 5.0f, 1.0f }, { Type::HighShelf, 9000.0f, 6.0f } };
    const std::vector<float> tones = { 30.0f, 60.0f, 250.0f, 400.0f, 1000.0f, 3000.0f, 9000.0f, 20000.0f };
    std::vector<float> curve;
    Check(AudioFX_GetEqualizerCurve(bands, Rate, tones, curve) && curve.size() == tones.size(), "a curve");
    for (size_t i = 0; i < std::min(curve.size(), tones.size()); ++i) {
        CheckClose(GainOf(tones[i], [&](AudioFXBuffer& b) { return AudioFX_Equalize(b, bands); }), curve[i], 0.05,
                   "the curve at " + std::to_string(tones[i]) + " Hz");
    }
    Check(AudioFX_GetEqualizerCurve({ { Type::HighPass, 60.0f } }, Rate, { 0.0f }, curve) && curve[0] == -200.0f,
          "nothing left at 0 Hz");
    Check(AudioFX_GetEqualizerCurve({}, Rate, { 100.0f }, curve) && curve[0] == 0.0f, "no bands, a flat curve");
    Check(!AudioFX_GetEqualizerCurve({}, Rate, { 23000.0f }, curve) && curve.empty(), "no curve above half the rate");
    Check(!AudioFX_GetEqualizerCurve({}, 0, { 100.0f }, curve), "no curve without a sample rate");
    Check(!AudioFX_GetEqualizerCurve({ { .q = -1.0f } }, Rate, { 100.0f }, curve), "no curve of a wrong band");
}

static void TestGraphicEqualizer() {
    using Sliders = std::array<float, AudioFXGraphicBandsHz.size()>;
    Sliders raised, zigzag, single{}, slope{};
    raised.fill(6.0f);
    for (size_t i = 0; i < zigzag.size(); ++i) zigzag[i] = i % 2 ? 12.0f : -12.0f;
    single[5] = 12.0f;
    for (size_t i = 0; i < slope.size(); ++i) slope[i] = 24.0f - 5.0f * static_cast<float>(i);

    // Every band gets what its slider says, whatever the others do.
    for (const Sliders& sliders : { raised, zigzag, single, slope }) {
        for (int rate : { 22050, 44100, 48000 }) {
            for (size_t i = 0; i < sliders.size() && AudioFXGraphicBandsHz[i] < rate * 0.49f; ++i) {
                const double hz = AudioFXGraphicBandsHz[i];
                CheckClose(GainOf(hz, [&](AudioFXBuffer& b) { return AudioFX_GraphicEqualizer(b, sliders); }, rate),
                           sliders[i], 0.1, "the slider at " + std::to_string(hz) + " Hz, rate " + std::to_string(rate));
            }
        }
    }
    // Between two raised bands the curve does not sag.
    for (size_t i = 0; i + 1 < raised.size(); ++i) {
        const double between = AudioFXGraphicBandsHz[i] * std::numbers::sqrt2;
        CheckClose(GainOf(between, [&](AudioFXBuffer& b) { return AudioFX_GraphicEqualizer(b, raised); }), 6.0, 0.3,
                   "between two sliders, at " + std::to_string(between) + " Hz");
    }

    // Speech at 8 and 16 kHz, and a rate that just holds the 8 kHz band: the
    // bands above do nothing, and nothing starts to swing.
    raised.fill(24.0f);
    for (int rate : { 100, 8000, 16000, 16400 }) {
        AudioFXBuffer speech = Tone(rate / 16.0, 2.0, 0.01f, 1, rate);
        Check(static_cast<bool>(AudioFX_GraphicEqualizer(speech, raised)), "a low sample rate");
        Check(AudioFX_GetPeak(speech) < 0.25f, "stays stable at " + std::to_string(rate) + " Hz");
    }
}

// ===== LOUDNESS =====

static AudioFXLoudness LoudnessOf(const AudioFXBuffer& buffer) {
    AudioFXLoudness loudness;
    Check(static_cast<bool>(AudioFX_MeasureLoudness(buffer, loudness)), "the loudness is measured");
    return loudness;
}

static float FromDecibels(double decibels) { return static_cast<float>(std::pow(10.0, decibels / 20.0)); }

// A 1 kHz tone in both channels, as the EBU's test signals are.
static AudioFXBuffer TestTone(double levelDb, double seconds) {
    return Tone(1000.0, seconds, FromDecibels(levelDb), 2, 48000);
}

static void TestLoudness() {
    // The signals and the results of EBU Tech 3341, table 1 (within 0.1 LU).
    AudioFXLoudness loudness = LoudnessOf(TestTone(-23.0, 20.0));
    CheckClose(loudness.integratedLufs, -23.0, 0.1, "EBU 3341, signal 1: the whole");
    CheckClose(loudness.maxShortTermLufs, -23.0, 0.1, "EBU 3341, signal 1: short-term");
    CheckClose(loudness.maxMomentaryLufs, -23.0, 0.1, "EBU 3341, signal 1: momentary");
    CheckClose(loudness.rangeLu, 0.0, 0.1, "a constant tone has no range");
    CheckClose(LoudnessOf(TestTone(-33.0, 20.0)).integratedLufs, -33.0, 0.1, "EBU 3341, signal 2");
    CheckClose(LoudnessOf(Joined({ TestTone(-36.0, 10.0), TestTone(-23.0, 60.0), TestTone(-36.0, 10.0) }))
                   .integratedLufs, -23.0, 0.1, "EBU 3341, signal 3");
    CheckClose(LoudnessOf(Joined({ TestTone(-72.0, 10.0), TestTone(-36.0, 10.0), TestTone(-23.0, 60.0),
                                   TestTone(-36.0, 10.0), TestTone(-72.0, 10.0) }))
                   .integratedLufs, -23.0, 0.1, "EBU 3341, signal 4");
    CheckClose(LoudnessOf(Joined({ TestTone(-26.0, 20.0), TestTone(-20.0, 20.1), TestTone(-26.0, 20.0) }))
                   .integratedLufs, -23.0, 0.1, "EBU 3341, signal 5");
    AudioFXBuffer surround = Tone(1000.0, 20.0, 1.0f, 5, 48000);
    const double levels[] = { -28.0, -28.0, -24.0, -30.0, -30.0 };
    for (size_t i = 0; i < surround.samples.size(); ++i) surround.samples[i] *= FromDecibels(levels[i % 5]);
    CheckClose(LoudnessOf(surround).integratedLufs, -23.0, 0.1, "EBU 3341, signal 6: five channels");
    std::vector<AudioFXBuffer> pulses;
    for (int i = 0; i < 5; ++i) { pulses.push_back(TestTone(-20.0, 1.34)); pulses.push_back(TestTone(-30.0, 1.66)); }
    CheckClose(LoudnessOf(Joined(pulses)).maxShortTermLufs, -23.0, 0.1, "EBU 3341, signal 9: short-term");
    pulses.clear();
    for (int i = 0; i < 25; ++i) { pulses.push_back(TestTone(-20.0, 0.18)); pulses.push_back(TestTone(-30.0, 0.22)); }
    CheckClose(LoudnessOf(Joined(pulses)).maxMomentaryLufs, -23.0, 0.1, "EBU 3341, signal 12: momentary");

    // EBU Tech 3342, table 1 (within 1 LU).
    CheckClose(LoudnessOf(Joined({ TestTone(-20.0, 20.0), TestTone(-30.0, 20.0) })).rangeLu, 10.0, 0.2,
               "EBU 3342, signal 1");
    CheckClose(LoudnessOf(Joined({ TestTone(-20.0, 20.0), TestTone(-15.0, 20.0) })).rangeLu, 5.0, 0.2,
               "EBU 3342, signal 2");
    CheckClose(LoudnessOf(Joined({ TestTone(-40.0, 20.0), TestTone(-20.0, 20.0) })).rangeLu, 20.0, 0.2,
               "EBU 3342, signal 3");
    CheckClose(LoudnessOf(Joined({ TestTone(-50.0, 20.0), TestTone(-35.0, 20.0), TestTone(-20.0, 20.0),
                                   TestTone(-35.0, 20.0), TestTone(-50.0, 20.0) })).rangeLu, 15.0, 0.2,
               "EBU 3342, signal 4");

    // ITU-R BS.1770: 997 Hz at full scale in one channel is -3.01 LUFS, at any rate.
    for (int rate : { 8000, 11025, 22050, 44100, 48000, 96000, 192000 }) {
        CheckClose(LoudnessOf(Tone(997.0, 2.0, 1.0f, 1, rate)).integratedLufs, -3.01, 0.05,
                   "997 Hz at full scale, rate " + std::to_string(rate));
    }
    // The filters of the standard, with the coefficients it prints for 48 kHz.
    const AudioFXBuffer hiss = Noise(0.1, 5.0, 1, 48000);
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0, sum = 0;
    for (float sample : hiss.samples) {
        const double y = 1.53512485958697 * sample - 2.69169618940638 * x1 + 1.19839281085285 * x2
                         + 1.69065929318241 * y1 - 0.73248077421585 * y2;
        const double z = y - 2.0 * y1 + y2 + 1.99004745483398 * z1 - 0.99007225036621 * z2;
        x2 = x1; x1 = sample; y2 = y1; y1 = y; z2 = z1; z1 = z;
        sum += z * z;
    }
    CheckClose(LoudnessOf(hiss).integratedLufs,
               -0.691 + 10.0 * std::log10(sum / static_cast<double>(hiss.samples.size())), 0.01,
               "the filters are the standard's");

    // What each channel counts, in the order of a WAV file.
    auto oneOf = [](size_t channel, int channels) {
        AudioFXBuffer buffer = Tone(997.0, 1.0, 1.0f, channels, 48000);
        for (size_t i = 0; i < buffer.samples.size(); ++i)
            if (i % static_cast<size_t>(channels) != channel) buffer.samples[i] = 0.0f;
        return LoudnessOf(buffer).integratedLufs;
    };
    CheckClose(oneOf(1, 2), -3.01, 0.03, "the right channel counts like the left");
    CheckClose(oneOf(2, 6), -3.01, 0.03, "5.1: the centre");
    CheckClose(oneOf(3, 6), -70.0, 0.0, "5.1: the low bass does not count");
    CheckClose(oneOf(5, 6), -1.52, 0.03, "5.1: the surround counts more");
    CheckClose(oneOf(4, 8), -3.01, 0.03, "7.1: behind");
    CheckClose(oneOf(7, 8), -1.52, 0.03, "7.1: at the side");
    CheckClose(oneOf(3, 4), -1.52, 0.03, "four channels: behind");

    // Pauses do not count, whichever way they are silent.
    const double alone = LoudnessOf(TestTone(-23.0, 10.0)).integratedLufs;
    CheckClose(LoudnessOf(Joined({ TestTone(-23.0, 10.0), TestTone(-200.0, 30.0) })).integratedLufs, alone, 0.1,
               "a pause does not make it quieter");
    CheckClose(LoudnessOf(Joined({ TestTone(-73.0, 20.0), TestTone(-66.0, 10.0) })).integratedLufs, -66.0, 0.2,
               "what is below -70 LUFS is silence");
    // A bang does not widen the range, and counts where it is: at the very end.
    loudness = LoudnessOf(Joined({ TestTone(-30.0, 90.0), TestTone(-20.0, 0.4) }));
    CheckClose(loudness.rangeLu, 0.0, 0.1, "a single bang does not widen the range");
    CheckClose(loudness.maxMomentaryLufs, -20.0, 0.1, "the last moment is measured too");

    loudness = LoudnessOf(Level(0.0f, Rate, 2));
    Check(loudness.integratedLufs == -70.0f && loudness.maxShortTermLufs == -70.0f &&
          loudness.maxMomentaryLufs == -70.0f && loudness.rangeLu == 0.0f && loudness.truePeakDb == -200.0f,
          "silence measures as silence");
    CheckClose(LoudnessOf(Tone(997.0, 0.1, 1.0f, 1, 48000)).integratedLufs, -3.01, 0.15,
               "a sound shorter than a window is measured as a whole");
    LoudnessOf(Level(0.5f, 1, 2));   // one frame: no crash, whatever it says
    AudioFXBuffer damaged = TestTone(-23.0, 5.0);
    damaged.samples[1000] = std::numeric_limits<float>::quiet_NaN();
    damaged.samples[2001] = std::numeric_limits<float>::infinity();
    loudness = LoudnessOf(damaged);
    CheckClose(loudness.integratedLufs, -23.0, 0.1, "a broken sample does not count");
    Check(loudness.truePeakDb < -20.0f, "a broken sample is no peak");
    loudness.integratedLufs = -5.0f;
    Check(AudioFX_MeasureLoudness({}, loudness).code == AudioFXResultCode::EmptyBuffer &&
          loudness.integratedLufs == -70.0f, "no sound has no loudness");
}

static void TestTruePeak() {
    // The signals of EBU Tech 3341 for the true peak: +0.2, -0.4 dB. The
    // samples of the second are all 3 dB below the wave's top.
    auto peakOf = [](double part, double phaseDegrees, double amplitude, int rate) {
        AudioFXBuffer buffer{ rate, 1, {} };
        for (int i = 0; i < rate; ++i)
            buffer.samples.push_back(static_cast<float>(
                amplitude * std::sin(2.0 * std::numbers::pi * (i * part + phaseDegrees / 360.0))));
        AudioFX_FadeIn(buffer, 0.1f);
        AudioFX_FadeOut(buffer, 0.1f);
        return LoudnessOf(buffer).truePeakDb;
    };
    CheckClose(peakOf(1.0 / 4, 0.0, 0.5, 48000), -6.0, 0.1, "EBU 3341, signal 15");
    CheckClose(peakOf(1.0 / 4, 45.0, 0.5, 48000), -6.0, 0.1, "EBU 3341, signal 16");
    CheckClose(peakOf(1.0 / 6, 60.0, 0.5, 48000), -6.0, 0.1, "EBU 3341, signal 17");
    CheckClose(peakOf(1.0 / 8, 67.5, 0.5, 48000), -6.0, 0.1, "EBU 3341, signal 18");
    CheckClose(peakOf(1.0 / 4, 45.0, 1.41, 48000), 3.0, 0.1, "EBU 3341, signal 19");
    CheckClose(peakOf(1.0 / 4, 22.5, 0.5, 44100), -6.02, 0.05, "a top at a quarter between two samples");
    CheckClose(peakOf(1.0 / 4, 45.0, 0.5, 96000), -6.0, 0.1, "the true peak at 96 kHz");
    CheckClose(peakOf(1.0 / 16, 11.25, 0.5, 192000), -6.0, 0.2, "the true peak at 192 kHz");

    // In any channel, at any place: the very last samples too.
    AudioFXBuffer early = Level(0.0f, 5000, 2), late = early;
    early.samples[0] = early.samples[2] = 0.5f;
    late.samples[late.samples.size() - 1] = late.samples[late.samples.size() - 3] = 0.5f;
    CheckClose(LoudnessOf(early).truePeakDb, -3.92, 0.1, "a peak between the first two samples");
    CheckClose(LoudnessOf(late).truePeakDb, -3.92, 0.1, "a peak between the last two samples of the right channel");
    AudioFXBuffer single = Level(0.0f, 700);
    single.samples[300] = 0.5f;
    CheckClose(LoudnessOf(single).truePeakDb, -6.02, 0.01, "a sample itself is the peak");
}

static void TestNormalizeLoudness() {
    for (float target : { -23.0f, -16.0f, -30.0f }) {
        AudioFXBuffer quiet = Noise(0.02, 5.0, 2), tone = Tone(300.0, 5.0, 0.4f, 2);
        Check(AudioFX_NormalizeLoudness(quiet, target) && AudioFX_NormalizeLoudness(tone, target), "loudness set");
        CheckClose(LoudnessOf(quiet).integratedLufs, target, 0.05, "a quiet hiss at the target");
        CheckClose(LoudnessOf(tone).integratedLufs, target, 0.05, "a loud tone at the target");
    }
    // A peak that would pass the limit holds the whole sound back.
    AudioFXBuffer peaky = Noise(0.001, 5.0, 1);
    peaky.samples[100000] = 0.5f;
    AudioFX_NormalizeLoudness(peaky, -16.0f, -3.0f);
    AudioFXLoudness loudness = LoudnessOf(peaky);
    CheckClose(loudness.truePeakDb, -3.0, 0.05, "the peak is at its limit");
    Check(loudness.integratedLufs < -30.0f, "and the sound quieter than the target");
    AudioFXBuffer silence = Level(0.0f, Rate);
    Check(AudioFX_NormalizeLoudness(silence) && AudioFX_GetPeak(silence) == 0.0f, "silence stays silent");
    AudioFXBuffer rounding = Noise(1e-5, 2.0);
    const std::vector<float> asItWas = rounding.samples;
    AudioFX_NormalizeLoudness(rounding);
    Check(rounding.samples == asItWas, "the noise of a conversion is not made audible");
}

// ===== NOISE REDUCTION =====

// Short tones of several pitches with pauses between, as speech has them.
static AudioFXBuffer Calls(double seconds, int rate = Rate) {
    AudioFXBuffer sound = Level(0.0f, 0);
    sound.sampleRate = rate;
    for (int i = 0; sound.GetDuration() < seconds; ++i) {
        AudioFXBuffer call = Tone(300.0 + 170.0 * (i * 7 % 11), 0.3, 0.2f, 1, rate);
        AudioFX_FadeIn(call, 0.02f);
        AudioFX_FadeOut(call, 0.02f);
        AudioFXBuffer pause = Level(0.0f, static_cast<size_t>(rate * (0.15 + 0.1 * (i % 3))));
        sound = Joined({ sound, call, pause });
    }
    return sound;
}

// How far `sound` is from `wanted`, in decibels below it: larger is closer.
static double Closeness(const AudioFXBuffer& sound, const AudioFXBuffer& wanted) {
    if (sound.samples.size() != wanted.samples.size()) return -100.0;
    double signal = 0.0, rest = 0.0;
    for (size_t i = 0; i < sound.samples.size(); ++i) {
        const double apart = static_cast<double>(sound.samples[i]) - wanted.samples[i];
        signal += static_cast<double>(wanted.samples[i]) * wanted.samples[i];
        rest += apart * apart;
    }
    return 10.0 * std::log10(signal / std::max(rest, 1e-30));
}

static AudioFXNoiseProfile ProfileOf(const AudioFXBuffer& noise) {
    AudioFXNoiseProfile profile;
    Check(static_cast<bool>(AudioFX_LearnNoise(noise, 0.0f, 100.0f, profile)), "the noise is learnt");
    return profile;
}

static void TestNoiseReduction() {
    // Noise alone becomes quieter by what was asked, evenly.
    for (int rate : { 8000, 16000, 44100, 48000, 96000 }) {
        const AudioFXBuffer hiss = Noise(0.01, 8.0, 1, rate);
        const AudioFXNoiseProfile profile = ProfileOf(Noise(0.01, 1.0, 1, rate, 77));
        const std::string at = " at " + std::to_string(rate) + " Hz";
        for (float reduction : { 6.0f, 12.0f }) {
            AudioFXBuffer learnt = hiss, itself = hiss, wanted = hiss;
            AudioFX_Gain(wanted, -reduction);
            AudioFX_ReduceNoise(learnt, profile, { .reductionDb = reduction });
            AudioFX_ReduceNoise(itself, { .reductionDb = reduction });
            Check(Closeness(learnt, wanted) > 20.0, "learnt noise is evenly quieter" + at);
            Check(Closeness(itself, wanted) > 20.0, "noise it finds itself is evenly quieter" + at);
        }
    }

    // A sound in the noise: nearer to what it was without it, the noise in the
    // pauses down, the sound itself at its level.
    const AudioFXBuffer calls = Calls(12.0), hiss = Noise(0.01, calls.GetDuration());
    const AudioFXBuffer noisy = Mixed(calls, hiss);
    const double before = Closeness(noisy, calls);
    AudioFXBuffer learnt = noisy, itself = noisy;
    AudioFX_ReduceNoise(learnt, ProfileOf(Noise(0.01, 1.0, 1, Rate, 77)));
    AudioFX_ReduceNoise(itself);
    Check(Closeness(learnt, calls) > before + 7.0, "a learnt noise is taken out of the sound");
    Check(Closeness(itself, calls) > before + 7.0, "and one it finds itself");
    AudioFXBuffer muted = Joined({ noisy, Level(0.0f, noisy.samples.size()) });
    AudioFX_ReduceNoise(muted);
    muted.samples.resize(noisy.samples.size());
    Check(Closeness(muted, calls) > before + 7.0, "a part without any sound does not hide the noise");
    CheckClose(Decibels(RmsBetween(learnt, 0.05, 0.25) / RmsBetween(calls, 0.05, 0.25)), 0.0, 0.1,
               "the sound keeps its level");
    CheckClose(Decibels(RmsBetween(learnt, 0.36, 0.42) / RmsBetween(noisy, 0.36, 0.42)), -12.0, 0.5,
               "the pause is 12 dB quieter");

    // The beginning of a sound is not cut off.
    AudioFXBuffer start = Joined({ Level(0.0f, Rate), Tone(1000.0, 0.5, 0.1f) });
    AudioFXBuffer cleaned = Mixed(start, Noise(0.01, 1.5));
    AudioFX_ReduceNoise(cleaned, ProfileOf(Noise(0.01, 1.0, 1, Rate, 77)));
    CheckClose(Decibels(RmsBetween(cleaned, 1.0, 1.01) / RmsBetween(start, 1.0, 1.01)), 0.0, 1.0,
               "the first hundredth of a second of a tone is there");
    start = Joined({ Level(0.0f, Rate), Tone(1000.0, 0.5, 0.03f) });
    cleaned = Mixed(start, Noise(0.01, 1.5));
    AudioFXBuffer uncleaned = cleaned;
    AudioFX_ReduceNoise(cleaned, ProfileOf(Noise(0.01, 1.0, 1, Rate, 77)));
    CheckClose(Decibels(RmsBetween(cleaned, 1.0, 1.01) / RmsBetween(uncleaned, 1.0, 1.01)), 0.0, 1.5,
               "... of one hardly louder than the noise too");

    // Hum: a tone in the noise profile goes, another one stays.
    AudioFXBuffer hum = Mixed(Tone(50.0, 3.0, 0.1f), Tone(1000.0, 3.0, 0.1f));
    AudioFX_ReduceNoise(hum, ProfileOf(Tone(50.0, 1.0, 0.1f)), { .reductionDb = 30.0f });
    CheckClose(Decibels(AmplitudeAt(hum, 50.0) / 0.1), -30.0, 1.0, "the learnt hum is 30 dB quieter");
    CheckClose(Decibels(AmplitudeAt(hum, 1000.0) / 0.1), 0.0, 0.05, "the tone above it stays");

    // Where there is no noise nothing happens.
    AudioFXBuffer clean = calls;
    AudioFX_ReduceNoise(clean, ProfileOf(Noise(1e-6, 1.0)));
    Check(Closeness(clean, calls) > 60.0, "far above the noise a sound stays as it is");
    clean = calls;
    AudioFX_ReduceNoise(clean, ProfileOf(Level(0.0f, Rate)));
    Check(clean.samples == calls.samples, "a silent profile changes nothing");
    clean = noisy;
    AudioFX_ReduceNoise(clean, { .reductionDb = 0.0f });
    Check(clean.samples == noisy.samples, "a reduction of 0 dB changes nothing");
    clean = calls;
    AudioFX_ReduceNoise(clean);
    Check(Closeness(clean, calls) > 40.0, "a sound without noise is left alone");

    // Music without a pause is not a noise: plucked strings, a new one before
    // the last has died away.
    AudioFXBuffer music = Level(0.0f, 20 * Rate);
    std::minstd_rand random(5);
    for (size_t start = 0; start < music.samples.size(); start += Rate / 5) {
        const double pitch = 110.0 * std::pow(2.0, static_cast<double>(random() % 25) / 12.0);
        const double loud = 0.02 + 0.1 * static_cast<double>(random() % 100) / 100.0;
        for (size_t i = 0; i < Rate && start + i < music.samples.size(); ++i) {
            const double time = static_cast<double>(i) / Rate;
            double string = 0.0;
            for (int overtone = 1; overtone * pitch < 12000.0; ++overtone)
                string += std::sin(2.0 * std::numbers::pi * overtone * pitch * time) / overtone *
                          std::exp(-time * (3.0 + overtone));
            music.samples[start + i] += static_cast<float>(loud * string);
        }
    }
    clean = music;
    AudioFX_ReduceNoise(clean);
    Check(Closeness(clean, music) > 25.0, "music is not taken for noise");
    // Nor is a rushing sound that is loud and quiet by turns.
    AudioFXBuffer waves = Level(0.0f, 0);
    for (unsigned i = 0; i < 80; ++i) {
        AudioFXBuffer wave = Noise(0.1, 0.2, 1, Rate, 100 + i);
        AudioFX_Gain(wave, -static_cast<float>(random() % 30));
        waves = Joined({ waves, wave });
    }
    clean = waves;
    AudioFX_ReduceNoise(clean);
    Check(Closeness(clean, waves) > 30.0, "what changes all the time is not taken for noise");
    // Music in much noise: the quiet overtones survive because they last.
    AudioFXBuffer drowned = Mixed(music, Noise(0.02, 20.0));
    const double drownedBefore = Closeness(drowned, music);
    AudioFX_ReduceNoise(drowned, ProfileOf(Noise(0.02, 1.0, 1, Rate, 77)));
    Check(Closeness(drowned, music) > drownedBefore + 8.5, "music comes out of the noise");

    // All channels get the same gain, and a silent one has no say.
    AudioFXBuffer stereo{ Rate, 2, {} }, half{ Rate, 2, {} };
    for (float sample : noisy.samples) {
        stereo.samples.insert(stereo.samples.end(), { sample, 0.25f * sample });
        half.samples.insert(half.samples.end(), { 0.0f, sample });
    }
    AudioFX_ReduceNoise(stereo);
    AudioFX_ReduceNoise(half);
    double worst = 0.0;
    bool same = true;
    for (size_t frame = 0; frame < noisy.samples.size(); ++frame) {
        worst = std::max(worst, std::fabs(0.25 * stereo.samples[2 * frame] - stereo.samples[2 * frame + 1]));
        same = same && half.samples[2 * frame + 1] == itself.samples[frame] && half.samples[2 * frame] == 0.0f;
    }
    Check(worst < 1e-5, "the stereo image does not move");
    Check(same, "a silent channel does not change the other");
    // Another noise in each channel, each learnt for itself.
    AudioFXBuffer uneven = Noise(0.01, 2.0, 2), unevenLead = Noise(0.01, 1.0, 2, Rate, 77);
    for (AudioFXBuffer* sound : { &uneven, &unevenLead })
        for (size_t i = 1; i < sound->samples.size(); i += 2) sound->samples[i] *= 30.0f;
    AudioFXBuffer wanted = uneven;
    AudioFX_Gain(wanted, -12.0f);
    AudioFX_ReduceNoise(uneven, ProfileOf(unevenLead));
    Check(Closeness(uneven, wanted) > 20.0, "each channel has its own noise");

    // Shorter than a window, or than half of one.
    for (size_t frames : { size_t{ 1 }, size_t{ 100 }, size_t{ 1500 }, size_t{ 2049 } }) {
        AudioFXBuffer brief = Level(0.5f, frames, 2);
        Check(AudioFX_ReduceNoise(brief) && brief.samples.size() == 2 * frames, "a sound of a few samples");
        brief = Level(0.5f, frames, 2);
        AudioFX_ReduceNoise(brief, ProfileOf(Noise(1e-6, 1.0)));
        Check(Closeness(brief, Level(0.5f, frames, 2)) > 60.0, "... is put together again as it was");
    }

    // Learning from a part, and what cannot be learnt from.
    AudioFXBuffer lead = Joined({ Tone(1000.0, 1.0, 0.5f), Noise(0.01, 1.0), Tone(1000.0, 1.0, 0.5f) });
    AudioFXNoiseProfile part;
    Check(static_cast<bool>(AudioFX_LearnNoise(lead, 1.1f, 0.8f, part)), "a part of the sound is learnt");
    cleaned = lead;
    AudioFX_ReduceNoise(cleaned, part);
    CheckClose(Decibels(RmsBetween(cleaned, 1.2, 1.8) / RmsBetween(lead, 1.2, 1.8)), -12.0, 0.2, "from that part only");
    CheckClose(Decibels(AmplitudeAt(cleaned, 1000.0) / AmplitudeAt(lead, 1000.0)), 0.0, 0.1, "the tones around it stay");
    const float notANumber = std::numeric_limits<float>::quiet_NaN();
    const std::pair<float, float> refused[] = { { 3.0f, 1.0f }, { 1e30f, 1.0f }, { 2.95f, 1.0f }, { 0.0f, 0.05f },
                                                { -1.0f, 1.0f }, { notANumber, 1.0f }, { 0.0f, notANumber } };
    for (const auto& [from, seconds] : refused) {
        part = SomeNoise(Rate);
        Check(AudioFX_LearnNoise(lead, from, seconds, part).code == AudioFXResultCode::InvalidArgument,
              "too little sound to learn from, or a time that is none");
        Check(!part.IsValid(), "... leaves no profile");
    }
    Check(AudioFX_LearnNoise({}, 0.0f, 1.0f, part).code == AudioFXResultCode::EmptyBuffer, "no sound to learn from");
}

// ===== DELAY AND REVERB =====

static void TestDelay() {
    AudioFXBuffer buffer = Impulse(Rate);
    AudioFX_Delay(buffer, { .delayMs = 100.0f, .feedback = 0.5f, .mix = 0.8f });
    Check(buffer.samples.size() == static_cast<size_t>(Rate), "an echo keeps the length");
    Check(buffer.samples[0] == 1.0f, "the sound itself is unchanged");
    CheckClose(buffer.samples[4410], 0.8, 1e-6, "the first repeat after 100 ms");
    CheckClose(buffer.samples[8820], 0.4, 1e-6, "the second repeat at half of that");
    CheckClose(buffer.samples[13230], 0.2, 1e-6, "the third at half again");
    Check(std::count(buffer.samples.begin(), buffer.samples.end(), 0.0f) == Rate - 10, "and nothing between them");

    buffer = Impulse(1000);
    AudioFX_Delay(buffer, { .delayMs = 100.0f, .feedback = 0.5f, .mix = 0.5f });
    Check(buffer.samples == Impulse(1000).samples, "a sound shorter than the delay has no repeat in it");
    AudioFX_Delay(buffer, { .delayMs = 100.0f, .feedback = 0.5f, .mix = 0.5f, .tailSeconds = 1.0f });
    Check(buffer.samples.size() == 1000 + static_cast<size_t>(Rate), "the tail is added");
    CheckClose(buffer.samples[4410], 0.5, 1e-6, "and holds the repeats");
}

static void TestReverb() {
    AudioFXBuffer buffer = Tone(440.0, 0.5, 0.5f);
    const std::vector<float> before = buffer.samples;
    AudioFX_Reverb(buffer, { .mix = 0.0f });
    Check(buffer.samples == before, "a reverb with no room in the mix changes nothing");

    // An impulse: the first answer after the shortest comb, then a decay that a
    // larger room draws out.
    auto answer = [](float roomSize, float damping) {
        AudioFXBuffer impulse = Impulse(3 * Rate);
        AudioFX_Reverb(impulse, { .roomSize = roomSize, .mix = 1.0f, .damping = damping });
        return impulse;
    };
    const AudioFXBuffer little = answer(0.0f, 0.25f), large = answer(1.0f, 0.25f);
    Check(RmsBetween(large, 0.0, 0.025) == 0.0, "the room answers after 25 ms");
    Check(RmsBetween(large, 0.025, 0.1) > 0.001, "... and then it does");
    Check(RmsBetween(large, 0.1, 0.2) > RmsBetween(large, 2.0, 2.1) * 2.0, "the answer fades");
    Check(RmsBetween(large, 1.0, 1.1) > RmsBetween(little, 1.0, 1.1) * 10.0, "a larger room answers longer");
    Check(RmsBetween(little, 2.5, 3.0) < 1e-5, "a small room is silent after 2.5 seconds");
    Check(RmsBetween(answer(0.9f, 0.9f), 0.5, 0.6) < RmsBetween(answer(0.9f, 0.0f), 0.5, 0.6),
          "damping takes something away");

    buffer = Impulse(100);
    AudioFX_Reverb(buffer, { .tailSeconds = 1.0f });
    Check(buffer.samples.size() == 100 + static_cast<size_t>(Rate) && RmsBetween(buffer, 0.1, 0.5) > 0.0,
          "the tail holds the room");
    // The longest answer of the largest room must not grow.
    buffer = Level(0.5f, 10 * Rate);
    AudioFX_Reverb(buffer, { .roomSize = 1.0f, .mix = 1.0f, .damping = 0.0f });
    Check(AudioFX_GetPeak(buffer) < 60.0f, "a constant level settles in the largest room");
    // Each channel gets a room of its own, or the stereo would be flat.
    AudioFXBuffer stereo = Tone(440.0, 0.5, 0.5f, 2);
    AudioFX_Reverb(stereo, AudioFXReverbParams::Hall());
    bool different = false;
    for (size_t i = 0; i < stereo.samples.size(); i += 2) different |= stereo.samples[i] != stereo.samples[i + 1];
    Check(different, "the two channels differ");
}

// ===== MODULATION =====

static void TestModulation() {
    AudioFXBuffer buffer = Level(1.0f, Rate);
    AudioFX_Tremolo(buffer, 5.0f, 0.8f);
    const auto [low, high] = std::minmax_element(buffer.samples.begin(), buffer.samples.end());
    CheckClose(*low, 0.2, 1e-3, "tremolo goes down by its depth");
    CheckClose(*high, 1.0, 1e-3, "tremolo comes back up");
    int crossings = 0;
    for (size_t i = 1; i < buffer.samples.size(); ++i)
        crossings += (buffer.samples[i - 1] < 0.6f) != (buffer.samples[i] < 0.6f);
    Check(crossings >= 9 && crossings <= 11, "tremolo swings five times a second");
    buffer = Tone(440.0, 0.2, 0.5f);
    std::vector<float> before = buffer.samples;
    AudioFX_Tremolo(buffer, 5.0f, 0.0f);
    Check(buffer.samples == before, "tremolo of no depth changes nothing");

    AudioFX_Vibrato(buffer, 5.0f, 0.0f);
    Check(buffer.samples == before, "vibrato of no depth changes nothing");
    // The pitch swing: a delay of depth D at rate R moves the pitch by up to
    // pi * R * D, here 4.7 % of 1 kHz, so the tone's zero crossings spread.
    buffer = Tone(1000.0, 1.0, 0.5f);
    AudioFX_Vibrato(buffer, 5.0f, 3.0f);
    double shortest = 1e9, longest = 0.0, last = -1.0;
    for (size_t i = 2000; i < buffer.samples.size(); ++i) {
        const float a = buffer.samples[i - 1], b = buffer.samples[i];
        if (!(a < 0.0f && b >= 0.0f)) continue;
        const double at = static_cast<double>(i - 1) + a / (a - b);
        if (last > 0.0) { shortest = std::min(shortest, at - last); longest = std::max(longest, at - last); }
        last = at;
    }
    CheckClose(Rate / shortest, 1047.0, 4.0, "vibrato's highest pitch");
    CheckClose(Rate / longest, 953.0, 4.0, "vibrato's lowest pitch");
    Check(AudioFX_GetPeak(buffer) <= 0.5f, "vibrato is not louder");

    // The flanger's comb: a tone whose half wave is the delay cancels as the
    // sweep passes it, and comes back.
    buffer = Tone(1000.0, 2.0, 0.5f);
    AudioFX_Flanger(buffer, 0.5f, 2.0f);
    double least = 1.0, most = 0.0;
    for (double from = 0.05; from < 1.9; from += 0.01) {
        const double level = RmsBetween(buffer, from, from + 0.01);
        least = std::min(least, level);
        most = std::max(most, level);
    }
    Check(least < 0.05 && most > 0.45, "the flanger cancels and doubles a tone in turn");
}

// ===== DISTORTION =====

static void TestDistortion() {
    AudioFXBuffer buffer = Tone(441.0, 1.0, 0.5f);
    AudioFX_Saturation(buffer, 10.0f);
    CheckClose(AudioFX_GetPeak(buffer), 0.5, 1e-5, "saturation keeps the peak");
    Check(AmplitudeAt(buffer, 1323.0) > 0.05, "saturation adds the third harmonic");
    Check(AmplitudeAt(buffer, 882.0) < 1e-4, "and no second: the curve is symmetric");
    AudioFXBuffer soft = Tone(441.0, 1.0, 0.5f);
    AudioFX_Saturation(soft, 0.01f);
    CheckClose(AmplitudeAt(soft, 441.0), 0.5, 1e-4, "next to no drive changes next to nothing");

    buffer = { Rate, 1, { 0.0f, 0.3f, 0.26f, -0.3f, 1.0f, -1.0f, 5.0f, -5.0f } };
    AudioFX_BitCrush(buffer, 3);
    const std::vector<float> threeBits = { 0.0f, 0.25f, 0.25f, -0.25f, 0.75f, -1.0f, 0.75f, -1.0f };
    Check(buffer.samples == threeBits, "three bits are the eight steps from -1 to 0.75");
    buffer = { Rate, 2, { 0.1f, 0.9f, 0.2f, 0.8f, 0.3f, 0.7f, 0.4f, 0.6f, 0.5f, 0.5f } };
    AudioFX_BitCrush(buffer, 24, 2);
    bool held = true;
    for (size_t frame : { size_t(0), size_t(2) })
        for (size_t channel : { size_t(0), size_t(1) })
            held = held && buffer.samples[frame * 2 + channel] == buffer.samples[(frame + 1) * 2 + channel];
    Check(held, "every value is held for two frames");
    CheckClose(buffer.samples[8], 0.5, 1e-6, "the last one alone");
}

// ===== TIME =====

static void TestSpeed() {
    AudioFXBuffer buffer = Tone(1000.0, 1.0, 0.5f);
    AudioFX_ChangeSpeed(buffer, 2.0f);
    CheckClose(static_cast<double>(buffer.GetFrameCount()), Rate / 2.0, 1.0, "twice as fast is half as long");
    CheckClose(AmplitudeAt(buffer, 2000.0), 0.5, 0.001, "and an octave higher, as loud as before");
    Check(AmplitudeAt(buffer, 1000.0) < 1e-4, "nothing of the old pitch");
    buffer = Tone(1000.0, 1.0, 0.5f);
    AudioFX_ChangeSpeed(buffer, 0.5f);
    CheckClose(static_cast<double>(buffer.GetFrameCount()), Rate * 2.0, 1.0, "half as fast is twice as long");
    CheckClose(AmplitudeAt(buffer, 500.0), 0.5, 0.001, "and an octave lower");

    // 15 kHz twice as fast would be 30 kHz, which 44.1 kHz cannot hold: it has
    // to go, not come back folded as 14.1 kHz.
    buffer = Tone(15000.0, 1.0, 0.5f);
    AudioFX_ChangeSpeed(buffer, 2.0f);
    Check(Decibels(AmplitudeAt(buffer, 14100.0) / 0.5) < -60.0, "treble that no longer fits does not fold back");
    // Slowed down, a tone gets no mirror image of itself (10 kHz at 0.5: the
    // image would be at 17.05 kHz).
    buffer = Tone(10000.0, 1.0, 0.5f);
    AudioFX_ChangeSpeed(buffer, 0.5f);
    Check(Decibels(AmplitudeAt(buffer, 17050.0) / 0.5) < -60.0, "a slowed tone has no mirror image");
    CheckClose(Decibels(AmplitudeAt(buffer, 5000.0) / 0.5), 0.0, 0.1, "and is as loud as before");

    // Every moment stays in its place: a click at frame 1000 is at 1000 / factor.
    for (float factor : { 0.5f, 0.8f, 1.25f, 2.0f }) {
        buffer = Level(0.0f, 4000);
        buffer.samples[1000] = 1.0f;
        AudioFX_ChangeSpeed(buffer, factor);
        const auto click = std::max_element(buffer.samples.begin(), buffer.samples.end());
        Check(click - buffer.samples.begin() == std::lround(1000.0 / factor), "a click stays in its place");
    }

    buffer = Tone(440.0, 0.1, 0.5f, 2);
    const std::vector<float> before = buffer.samples;
    AudioFX_ChangeSpeed(buffer, 1.0f);
    Check(buffer.samples == before, "the same speed changes nothing");
    buffer = Level(0.5f, 5000);
    AudioFX_ChangeSpeed(buffer, 1.3f);
    CheckClose(buffer.samples[2000], 0.5, 1e-5, "a constant level stays that level");
    for (float factor : { 0.0625f, 0.3f, 3.0f, 16.0f }) {
        buffer = Tone(300.0, 0.2, 0.5f, 2);
        const double frames = static_cast<double>(buffer.GetFrameCount());
        Check(static_cast<bool>(AudioFX_ChangeSpeed(buffer, factor)), "any speed in the range");
        CheckClose(static_cast<double>(buffer.GetFrameCount()), frames / factor, 1.0, "has its length");
        Check(AudioFX_GetPeak(buffer) < 0.62f, "and is no louder than the edge of a sound makes it");
    }

    buffer = { Rate, 2, { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f } };
    AudioFX_Reverse(buffer);
    Check(buffer.samples == std::vector<float>({ 5.0f, 6.0f, 3.0f, 4.0f, 1.0f, 2.0f }),
          "backwards, with left still left");
}

// ===== MEASURING AND THE CHAIN =====

// ===== TIME STRETCHING =====

// What is in the middle of a mono sound besides these tones, in decibels below
// them: each tone is fitted and taken out, a few times over, since tones close
// to each other are taken for one another a little.
static double BesidesTones(const AudioFXBuffer& buffer, const std::vector<double>& tones) {
    const size_t from = buffer.samples.size() / 4;
    std::vector<double> rest(buffer.samples.begin() + static_cast<std::ptrdiff_t>(from),
                             buffer.samples.end() - static_cast<std::ptrdiff_t>(from));
    const auto power = [&rest] {
        double sum = 0.0;
        for (double value : rest) sum += value * value;
        return sum;
    };
    const double before = power();
    for (int round = 0; round < 5; ++round) {
        for (double hz : tones) {
            const double step = 2.0 * std::numbers::pi * hz / buffer.sampleRate;
            double sine = 0.0, cosine = 0.0;
            for (size_t i = 0; i < rest.size(); ++i) {
                sine += rest[i] * std::sin(step * static_cast<double>(i));
                cosine += rest[i] * std::cos(step * static_cast<double>(i));
            }
            sine *= 2.0 / static_cast<double>(rest.size());
            cosine *= 2.0 / static_cast<double>(rest.size());
            for (size_t i = 0; i < rest.size(); ++i)
                rest[i] -= sine * std::sin(step * static_cast<double>(i)) + cosine * std::cos(step * static_cast<double>(i));
        }
    }
    return 10.0 * std::log10(power() / before + 1e-30);
}

static void TestTempo() {
    for (float factor : { 0.25f, 0.5f, 0.8f, 1.25f, 2.0f, 4.0f }) {
        const std::string at = " at a tempo of " + std::to_string(factor);
        AudioFXBuffer tone = Tone(440.0, 3.0, 0.4f);
        const size_t frames = tone.samples.size();
        Check(AudioFX_ChangeTempo(tone, factor) &&
              tone.samples.size() == static_cast<size_t>(std::llround(static_cast<double>(frames) / factor)),
              "the length" + at);
        const double amplitude = AmplitudeAt(tone, 440.0);
        CheckClose(Decibels(amplitude / 0.4), 0.0, 0.1, "a tone keeps its pitch and its strength" + at);
        const double besides = BesidesTones(tone, { 440.0 });
        Check(besides < -45.0, "nothing is added to a tone" + at + ": " + std::to_string(besides));

        // A low fifth, E2 and B2: both tones go on evenly, which they do not
        // when the window is too short to tell them apart.
        AudioFXBuffer fifth = Mixed(Tone(82.41, 4.0, 0.2f), Tone(123.47, 4.0, 0.2f));
        AudioFX_ChangeTempo(fifth, factor);
        for (double hz : { 82.41, 123.47 })
            CheckClose(Decibels(AmplitudeAt(fifth, hz) / 0.2), 0.0, 1.0, "a low fifth" + at);
        const double besidesFifth = BesidesTones(fifth, { 82.41, 123.47 });
        Check(besidesFifth < -26.0, "little is added to a low fifth" + at + ": " + std::to_string(besidesFifth));

        // Clicks: each at its own moment, short, and none lost between two windows.
        constexpr size_t Apart = 9001;
        AudioFXBuffer clicks = Level(0.0f, 12 * Apart);
        for (size_t i = 1; i < 12; ++i) clicks.samples[i * Apart] = 1.0f;
        AudioFX_ChangeTempo(clicks, factor);
        double weakest = 1.0, share = 1.0;
        for (size_t i = 1; i < 12; ++i) {
            const size_t place = static_cast<size_t>(std::lround(static_cast<double>(i * Apart) / factor));
            const size_t around = static_cast<size_t>(static_cast<double>(Apart) / factor / 2.0);
            double closeBy = 0.0, total = 0.0, highest = 0.0;
            for (size_t k = place - around; k < std::min(place + around, clicks.samples.size()); ++k) {
                const double value = clicks.samples[k];
                total += value * value;
                if (k + 44 >= place && k <= place + 44) {   // a millisecond before and after
                    closeBy += value * value;
                    highest = std::max(highest, std::fabs(value));
                }
            }
            weakest = std::min(weakest, highest);
            share = std::min(share, total > 0.0 ? closeBy / total : 0.0);
        }
        Check(share > 0.95, "a click stays a click, at its own moment" + at + ": " + std::to_string(share));
        Check(weakest > 0.15, "no click is lost" + at + ": " + std::to_string(weakest));

        // Also where the first window begins and the last one ends.
        for (size_t place : { size_t{ 0 }, size_t{ 220 }, size_t{ 882 }, size_t{ Rate } - 220, size_t{ Rate } - 1 }) {
            AudioFXBuffer click = Level(0.0f, Rate);
            click.samples[place] = 1.0f;
            AudioFX_ChangeTempo(click, factor);
            double closeBy = 0.0, total = 0.0;
            for (size_t k = 0; k < click.samples.size(); ++k) {
                const double value = click.samples[k];
                total += value * value;
                if (std::fabs(static_cast<double>(k) - static_cast<double>(place) / factor) < 44.0) closeBy += value * value;
            }
            Check(total > 0.005 && closeBy > 0.95 * total, "a click at the edge is at its own moment" + at + ": " +
                  std::to_string(place) + ", " + std::to_string(closeBy / total));
        }
    }

    // Every sample rate has windows of the same length in time.
    for (int rate : { 8000, 22050, 96000 }) {
        AudioFXBuffer fifth = Mixed(Tone(82.41, 4.0, 0.2f, 1, rate), Tone(123.47, 4.0, 0.2f, 1, rate));
        AudioFX_ChangeTempo(fifth, 0.8f);
        for (double hz : { 82.41, 123.47 })
            CheckClose(Decibels(AmplitudeAt(fifth, hz) / 0.2), 0.0, 0.5, "a low fifth at " + std::to_string(rate) + " Hz");
    }

    // One thing after another: the change comes when it should.
    AudioFXBuffer two = Joined({ Tone(440.0, 1.0, 0.4f), Tone(1000.0, 1.0, 0.4f) });
    AudioFX_ChangeTempo(two, 0.5f);
    AudioFXBuffer first{ Rate, 1, { two.samples.begin(), two.samples.begin() + static_cast<std::ptrdiff_t>(1.95 * Rate) } };
    AudioFXBuffer second{ Rate, 1, { two.samples.begin() + static_cast<std::ptrdiff_t>(2.05 * Rate), two.samples.end() } };
    CheckClose(AmplitudeAt(first, 440.0), 0.4, 0.01, "the first tone is in the first half");
    CheckClose(AmplitudeAt(second, 1000.0), 0.4, 0.01, "the second tone is in the second half");

    // Noise stays as loud as it was.
    for (float factor : { 0.5f, 1.5f }) {
        AudioFXBuffer hiss = Noise(0.1, 4.0);
        AudioFX_ChangeTempo(hiss, factor);
        CheckClose(Decibels(RmsBetween(hiss, 0.2, hiss.GetDuration() - 0.2) / 0.1), 0.0, 2.0, "the loudness of noise");
    }

    // The channels stay together: a tone that is a quarter turn ahead on the
    // right is that afterwards, and three times as strong as on the left.
    AudioFXBuffer stereo{ Rate, 2, {} };
    for (int i = 0; i < 3 * Rate; ++i) {
        const double angle = 2.0 * std::numbers::pi * 500.0 * i / Rate;
        stereo.samples.push_back(static_cast<float>(0.1 * std::sin(angle)));
        stereo.samples.push_back(static_cast<float>(0.3 * std::cos(angle)));
    }
    AudioFX_ChangeTempo(stereo, 0.7f);
    AudioFXBuffer sum{ Rate, 1, {} }, right = sum;
    for (size_t i = 0; i < stereo.samples.size(); i += 2) {
        sum.samples.push_back(3.0f * stereo.samples[i] + stereo.samples[i + 1]);
        right.samples.push_back(stereo.samples[i + 1]);
    }
    CheckClose(AmplitudeAt(right, 500.0), 0.3, 0.005, "the right channel keeps its strength");
    CheckClose(AmplitudeAt(sum, 500.0), 0.3 * std::sqrt(2.0), 0.005, "the channels stay in step");

    // The two together change the pitch alone, as the documentation shows.
    AudioFXBuffer higher = Tone(440.0, 2.0, 0.4f);
    const float up = std::pow(2.0f, 3.0f / 12.0f);
    Check(AudioFX_ChangeTempo(higher, 1.0f / up) && AudioFX_ChangeSpeed(higher, up), "three semitones up");
    CheckClose(static_cast<double>(higher.samples.size()), 2.0 * Rate, 1.0, "as long as before");
    CheckClose(AmplitudeAt(higher, 440.0 * up), 0.4, 0.01, "and a minor third higher");

    // As it is, a hair faster, and what is no sound worth stretching.
    AudioFXBuffer same = Noise(0.1, 0.5, 2);
    const std::vector<float> asItWas = same.samples;
    Check(AudioFX_ChangeTempo(same, 1.0f) && same.samples == asItWas, "a tempo of 1 changes nothing");
    AudioFXBuffer hair = Tone(440.0, 2.0, 0.4f), untouched = hair;
    AudioFX_ChangeTempo(hair, 1.000001f);
    double furthest = 0.0;
    for (size_t i = 0; i < std::min(hair.samples.size(), untouched.samples.size()); ++i)
        furthest = std::max(furthest, std::fabs(static_cast<double>(hair.samples[i]) - untouched.samples[i]));
    Check(furthest < 0.001, "next to a tempo of 1 the sound is next to what it was: " + std::to_string(furthest));
    for (size_t frames : { 1, 2, 3, 100 }) {
        for (int rate : { 1, 100, Rate }) {
            AudioFXBuffer brief = Level(0.5f, frames, 2);
            brief.sampleRate = rate;
            Check(AudioFX_ChangeTempo(brief, 0.3f) && brief.IsValid(), "a sound of a few samples");
        }
    }
    // Samples beyond all measure, ending at several places within a window.
    // (Up and down at random, a window of them has no frequency that is a number.)
    std::minstd_rand coin(1);
    for (size_t end = Rate / 4; end < Rate / 4 + 1000; end += 50) {
        AudioFXBuffer broken = Tone(440.0, 1.0, 0.4f);
        for (size_t i = Rate / 8; i < end; ++i)
            broken.samples[i] = (coin() % 1000 < 500 ? -1.0f : 1.0f) * std::numeric_limits<float>::max();
        AudioFX_ChangeTempo(broken, 0.9f);
        Check(std::all_of(broken.samples.begin(), broken.samples.end(), [](float value) { return std::isfinite(value); }),
              "samples beyond all measure leave numbers");
        broken.samples.erase(broken.samples.begin(), broken.samples.begin() + Rate / 2);
        CheckClose(AmplitudeAt(broken, 440.0), 0.4, 0.01, "and the sound after them as it is");
    }
}

static void TestWaveform() {
    AudioFXWaveformData waveform;
    AudioFXBuffer buffer = Level(0.5f, 1000);
    for (size_t i = 500; i < 1000; ++i) buffer.samples[i] = -0.25f;
    Check(static_cast<bool>(AudioFX_GetWaveform(buffer, waveform, 10)), "a waveform");
    Check(waveform.totalBlocks == 10 && waveform.samplesPerBlock == 100 && waveform.maxValues.size() == 10 &&
          waveform.minValues.size() == 10 && waveform.rmsValues.size() == 10, "of ten blocks");
    CheckClose(waveform.maxValues[0], 0.5, 1e-6, "highest");
    CheckClose(waveform.minValues[9], -0.25, 1e-6, "lowest");
    CheckClose(waveform.rmsValues[9], 0.25, 1e-6, "mean");
    CheckClose(waveform.duration, 1000.0 / Rate, 1e-9, "duration");

    // 3999 frames in at most 2000 blocks: two in each, the last with one - not
    // 1999 blocks of one frame and half of the sound in the last.
    buffer = Level(0.1f, 3999);
    buffer.samples[3998] = 0.9f;
    AudioFX_GetWaveform(buffer, waveform, 2000);
    Check(waveform.totalBlocks == 2000 && waveform.samplesPerBlock == 2, "frames are shared out evenly");
    CheckClose(waveform.maxValues[1998], 0.1, 1e-6, "the last but one");
    CheckClose(waveform.maxValues[1999], 0.9, 1e-6, "the last");
    buffer = Level(0.1f, 5);
    AudioFX_GetWaveform(buffer, waveform, 2000);
    Check(waveform.totalBlocks == 5, "no more blocks than frames");
    // Left and right of opposite sign mix to nothing.
    buffer = { Rate, 2, { 1.0f, -1.0f, 1.0f, -1.0f } };
    AudioFX_GetWaveform(buffer, waveform, 1);
    Check(waveform.maxValues[0] == 0.0f && waveform.minValues[0] == 0.0f, "channels are mixed");
    Check(!AudioFX_GetWaveform(buffer, waveform, 0) && waveform.totalBlocks == 0, "no blocks is refused");
    Check(!AudioFX_GetWaveform(AudioFXBuffer(), waveform), "no sound is refused");

    Check(AudioFX_GetPeak(AudioFXBuffer()) == 0.0f, "the peak of nothing");
    buffer = { Rate, 1, { 0.1f, -1.5f, std::numeric_limits<float>::quiet_NaN(), 0.2f } };
    Check(AudioFX_GetPeak(buffer) == 1.5f, "the peak above full scale, past a broken sample");
}

static void TestChain() {
    AudioFXEffectChain chain;
    AudioFXBuffer buffer = Level(0.1f, 100);
    Check(chain.Process(buffer) && buffer.samples[0] == 0.1f, "an empty chain changes nothing");

    std::string order;
    chain.AddEffect([&](AudioFXBuffer& b) { order += "a"; return AudioFX_Gain(b, 6.0206f); });
    chain.AddEffect([&](AudioFXBuffer& b) { order += "b"; return AudioFX_Reverse(b); });
    chain.AddEffect([&](AudioFXBuffer& b) { order += "c"; return AudioFX_FadeIn(b, 50.0f / Rate); });
    Check(chain.GetEffectCount() == 3 && chain.Process(buffer) && order == "abc", "the effects run in order");
    CheckClose(buffer.samples[99], 0.2, 1e-6, "on each other's result");
    Check(buffer.samples[0] == 0.0f, "to the last");

    // A step that refuses: nothing of the steps before it stays.
    chain.AddEffect([](AudioFXBuffer& b) { return AudioFX_LowPass(b, -1.0f); });
    chain.AddEffect([&](AudioFXBuffer&) { order += "never"; return AudioFXResult::Ok(); });
    const std::vector<float> before = buffer.samples;
    order.clear();
    const AudioFXResult result = chain.Process(buffer);
    Check(result.code == AudioFXResultCode::InvalidArgument && order == "abc", "a chain stops where an effect refuses");
    Check(result.message.find("effect 4 of 5") != std::string::npos &&
          result.message.find("AudioFX_LowPass") != std::string::npos, "and says which: " + result.message);
    Check(buffer.samples == before, "and leaves the buffer as it was");

    chain.Clear();
    Check(chain.GetEffectCount() == 0, "a chain is cleared");
    chain.AddEffect(nullptr);
    Check(!chain.Process(buffer), "an effect without a function is refused");
    AudioFXBuffer empty;
    Check(chain.Process(empty).code == AudioFXResultCode::EmptyBuffer, "a chain refuses an empty buffer");
}

int main() {
    TestEveryEffect();
    TestRefusedParameters();
    TestVolume();
    TestCompressor();
    TestLimiter();
    TestGate();
    TestFilters();
    TestEqualizer();
    TestGraphicEqualizer();
    TestLoudness();
    TestTruePeak();
    TestNormalizeLoudness();
    TestNoiseReduction();
    TestDelay();
    TestReverb();
    TestModulation();
    TestDistortion();
    TestSpeed();
    TestTempo();
    TestWaveform();
    TestChain();
    std::printf("=== %s ===\n", g_failures == 0 ? "all tests passed" : "FAILURES");
    return g_failures == 0 ? 0 : 1;
}
