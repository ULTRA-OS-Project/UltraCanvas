// include/AudioFX/AudioFX.h
// AudioFX - effects on decoded sound: the module's public surface. A buffer of
// float samples, one function per effect that changes the buffer in place, a
// chain that runs several in a row, and the envelope a waveform display draws.
//
// The module has no user interface and no file format, and it links nothing of
// UltraCanvas, so a command-line tool can use it alone. Its one piece of
// third-party code, KissFFT for the noise reduction and the time stretch, is
// compiled into it.
// An application gets its sound through UltraCanvasAudioFXBridge.h, which
// loads, saves and converts the framework's UCAudio.
//
// Every effect returns an AudioFXResult. A refused call - an empty buffer, a
// parameter out of its range - leaves the buffer as it was. A sample that is
// not a number (NaN, infinity) counts as silence, so one broken sample cannot
// spread through a filter or an echo into the rest of the track. Results are
// not limited: a gain or an echo can lift samples above 1.0, which a file or a
// player clips - AudioFX_GetPeak says whether it would, AudioFX_Normalize
// brings it back.
//
// The functions keep no state between calls and use no globals: different
// buffers may be processed on different threads at once.
//
// What is built and what is still a plan: Docs/Modules/AudioFX/README.md.
//
// Version: 1.3.0 - a noise gate; another tempo at the same pitch
// Version: 1.2.0 - loudness measured and brought to a target; noise reduction
// Version: 1.1.0 - a limiter, a parametric and a graphic equaliser, a high shelf
// Version: 1.0.0 - the buffer, 18 effects, the effect chain, the waveform
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {

// ===== RESULT =====
enum class AudioFXResultCode {
    Ok,
    EmptyBuffer,       // no samples, or a sample rate / channel count of zero
    InvalidArgument,   // a parameter outside its range
    OutOfMemory,       // the result does not fit (a very long tail or slow-down)
    NotSupported,      // this build has no reader or writer for the file
    IoError            // the file could not be read or written
};

struct AudioFXResult {
    AudioFXResultCode code = AudioFXResultCode::Ok;
    std::string message;   // for a log, in English; empty when it worked

    operator bool() const { return code == AudioFXResultCode::Ok; }

    static AudioFXResult Ok() { return {}; }
    static AudioFXResult Error(AudioFXResultCode errorCode, std::string text) {
        return { errorCode, std::move(text) };
    }
};

// ===== BUFFER =====
// Decoded sound: float samples, -1.0 to 1.0 at full scale, the channels
// interleaved (left, right, left, right ...). A frame is one sample of every
// channel.
struct AudioFXBuffer {
    int sampleRate = 44100;
    int channels = 2;
    std::vector<float> samples;   // GetFrameCount() * channels

    size_t GetFrameCount() const {
        return channels > 0 ? samples.size() / static_cast<size_t>(channels) : 0;
    }
    double GetDuration() const {
        return sampleRate > 0 ? static_cast<double>(GetFrameCount()) / sampleRate : 0.0;
    }
    // Something to process: a rate, a channel count and whole frames.
    bool IsValid() const {
        return sampleRate > 0 && channels > 0 && !samples.empty() &&
               samples.size() % static_cast<size_t>(channels) == 0;
    }
};

// ===== VOLUME AND DYNAMICS =====

// Louder or quieter by `gainDb` decibels (-120 to 120; +6 dB is about twice
// the amplitude, -6 dB about half).
AudioFXResult AudioFX_Gain(AudioFXBuffer& buffer, float gainDb);

// Scaled so that the loudest sample reaches `peakDb` decibels below full scale
// (-120 to 0). Silence stays silence.
AudioFXResult AudioFX_Normalize(AudioFXBuffer& buffer, float peakDb = -1.0f);

struct AudioFXCompressorParams {
    float thresholdDb = -24.0f;   // -120 to 0: louder than this is reduced
    float ratio = 4.0f;           // 1 or more: 4 lets 1 dB of every 4 through
    float attackMs = 5.0f;        // 0 to 1000: how fast the reduction sets in
    float releaseMs = 150.0f;     // 0 to 10000: how fast it lets go
    float makeupGainDb = 0.0f;    // -120 to 120: added to the result
    // Also adds back half of what a full-scale signal loses, so that the
    // threshold changes the density and not mainly the volume.
    bool autoMakeup = true;

    static AudioFXCompressorParams Vocal() { return { -20.0f, 3.0f, 5.0f, 120.0f, 0.0f, true }; }
    static AudioFXCompressorParams Music() { return { -18.0f, 2.0f, 20.0f, 250.0f, 0.0f, true }; }
};
// Reduces what is louder than the threshold. All channels get the same gain,
// taken from the loudest of them, so the stereo image does not move.
AudioFXResult AudioFX_Compress(AudioFXBuffer& buffer, const AudioFXCompressorParams& params = {});

struct AudioFXLimiterParams {
    float ceilingDb = -1.0f;      // -120 to 0: no sample of the result is louder
    float gainDb = 0.0f;          // -120 to 120: added first; more of it, held at the ceiling, is louder
    float lookaheadMs = 5.0f;     // 0 to 100: how long before a peak the volume starts to give way
    float releaseMs = 100.0f;     // 0 to 10000: how fast it comes back
};
// Holds every sample at or below the ceiling by turning the volume down around
// the peaks, without the distortion of clipping them. What needs no reduction
// is not changed. All channels get the same volume, as in AudioFX_Compress.
// The wave a player rebuilds between the samples can rise a little above them;
// the ceiling of -1 dB leaves room for that.
AudioFXResult AudioFX_Limit(AudioFXBuffer& buffer, const AudioFXLimiterParams& params = {});

struct AudioFXGateParams {
    float thresholdDb = -45.0f;   // -120 to 0: a sample louder than this opens the gate
    float reductionDb = 60.0f;    // 0 to 120: how much quieter it is behind the closed gate
    float attackMs = 5.0f;        // 0 to 1000: how long before a sound the gate starts to open
    float holdMs = 100.0f;        // 0 to 10000: how long it stays open after the sound
    float releaseMs = 200.0f;     // 0 to 10000: how long it takes to close then
    float hysteresisDb = 6.0f;    // 0 to 60: how far below the threshold counts as the end of
                                  // the sound, so that the gate does not flutter around it
};
// Makes the pauses quiet: what stays below the threshold is turned down, what is
// between is not touched. The gate opens ahead of a sound, so no word loses its
// beginning. All channels get the same volume, as in AudioFX_Compress. It does
// nothing about the noise under a voice; AudioFX_ReduceNoise does.
AudioFXResult AudioFX_Gate(AudioFXBuffer& buffer, const AudioFXGateParams& params = {});

// A linear ramp from silence over the first / to silence over the last
// `seconds` (0 or more; longer than the sound means all of it).
AudioFXResult AudioFX_FadeIn(AudioFXBuffer& buffer, float seconds);
AudioFXResult AudioFX_FadeOut(AudioFXBuffer& buffer, float seconds);

// ===== FILTERS =====
// Second-order filters (12 dB per octave). A frequency is above 0 Hz; one
// above 49 % of the sample rate counts as that, since the sound holds nothing
// higher. `q` is 0.05 to 100; 0.7071 is the flattest pass band.

// Keeps what is below `cutoffHz`.
AudioFXResult AudioFX_LowPass(AudioFXBuffer& buffer, float cutoffHz, float q = 0.7071f);
// Keeps what is above `cutoffHz`.
AudioFXResult AudioFX_HighPass(AudioFXBuffer& buffer, float cutoffHz, float q = 0.7071f);
// Keeps the band around `centreHz`, which passes unchanged; a larger `q` makes
// the band narrower.
AudioFXResult AudioFX_BandPass(AudioFXBuffer& buffer, float centreHz, float q = 1.0f);
// Raises or lowers everything below about `cornerHz` by `gainDb` (-60 to 60):
// a bass control.
AudioFXResult AudioFX_LowShelf(AudioFXBuffer& buffer, float cornerHz, float gainDb);
// The same for everything above about `cornerHz`: a treble control.
AudioFXResult AudioFX_HighShelf(AudioFXBuffer& buffer, float cornerHz, float gainDb);

// ===== EQUALISERS =====

enum class AudioFXBandType {
    Peak,        // raises or lowers the surroundings of the frequency
    LowShelf,    // raises or lowers everything below it
    HighShelf,   // raises or lowers everything above it
    LowPass,     // keeps what is below it (no gain)
    HighPass,    // keeps what is above it (no gain)
    Notch        // takes the frequency itself out, such as the hum of the mains (no gain)
};

struct AudioFXEqualizerBand {
    AudioFXBandType type = AudioFXBandType::Peak;
    float frequencyHz = 1000.0f;  // above 0, as for the filters above
    float gainDb = 0.0f;          // -60 to 60
    float q = 0.7071f;            // 0.05 to 100: larger is narrower, for a shelf steeper
};
// The parametric equaliser: any number of bands, one after another, so that
// their gains add up.
AudioFXResult AudioFX_Equalize(AudioFXBuffer& buffer, const std::vector<AudioFXEqualizerBand>& bands);

// What those bands do at each of `frequenciesHz`, in decibels, for the curve an
// equaliser shows. Frequencies are 0 to half the sample rate; -200 stands for
// nothing left.
AudioFXResult AudioFX_GetEqualizerCurve(const std::vector<AudioFXEqualizerBand>& bands, int sampleRate,
                                        const std::vector<float>& frequenciesHz, std::vector<float>& gainsDb);

// The bands of the graphic equaliser, an octave apart.
inline constexpr std::array<float, 10> AudioFXGraphicBandsHz = {
    31.25f, 62.5f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f };
// The graphic equaliser: a gain of -24 to 24 dB for each of those bands, and
// each band gets the gain it says, however its neighbours are set. A band the
// sample rate cannot hold does nothing.
AudioFXResult AudioFX_GraphicEqualizer(AudioFXBuffer& buffer,
                                       const std::array<float, AudioFXGraphicBandsHz.size()>& gainsDb);

// ===== DELAY AND REVERB =====

struct AudioFXDelayParams {
    float delayMs = 350.0f;      // 1 to 10000: until the first repeat
    float feedback = 0.45f;      // 0 to 0.99: each repeat against the one before
    float mix = 0.5f;            // 0 to 1: level of the repeats
    float tailSeconds = 0.0f;    // 0 to 600: added at the end for the last repeats
};
// Repeats the sound after a delay, each repeat quieter than the last. The
// buffer keeps its length unless `tailSeconds` lets the echo ring out.
AudioFXResult AudioFX_Delay(AudioFXBuffer& buffer, const AudioFXDelayParams& params = {});

struct AudioFXReverbParams {
    float roomSize = 0.6f;       // 0 to 1: how long the room answers
    float mix = 0.35f;           // 0 (the sound alone) to 1 (the room alone)
    float damping = 0.25f;       // 0 to 1: how much of the treble the walls take
    float tailSeconds = 0.0f;    // 0 to 600: added at the end for the room to fade

    static AudioFXReverbParams Room() { return { 0.4f, 0.25f, 0.35f, 0.0f }; }
    static AudioFXReverbParams Hall() { return { 0.85f, 0.35f, 0.2f, 0.0f }; }
};
// The sound in a room (a Schroeder network: four combs, two all-passes). Each
// channel gets delays of its own, which widens the stereo image.
AudioFXResult AudioFX_Reverb(AudioFXBuffer& buffer, const AudioFXReverbParams& params = {});

// ===== MODULATION =====
// `rateHz` is above 0 and at most 100 times a second.

// The volume swings by `depth` (0 to 1, 1 down to silence).
AudioFXResult AudioFX_Tremolo(AudioFXBuffer& buffer, float rateHz, float depth);
// A copy through a delay that sweeps over `depthMs` (0 to 50) is mixed in: the
// "jet" sound. Loud passages can come out up to 3 dB louder.
AudioFXResult AudioFX_Flanger(AudioFXBuffer& buffer, float rateHz, float depthMs);
// The pitch swings, through the same sweeping delay without the original;
// `depthMs` is 0 (unchanged) to 50.
AudioFXResult AudioFX_Vibrato(AudioFXBuffer& buffer, float rateHz, float depthMs);

// ===== DISTORTION =====

// Rounds the waveform off on a tanh curve: warm at a `drive` of 2, distorted at
// 20 (above 0 to 100). The peak stays where it was, so the drive changes the
// character and not the volume setting.
AudioFXResult AudioFX_Saturation(AudioFXBuffer& buffer, float drive);
// The steps of a recording with `bits` per sample (2 to 24), each value held
// for `downsample` frames (1 to 1000): the sound of old samplers and games.
AudioFXResult AudioFX_BitCrush(AudioFXBuffer& buffer, int bits, int downsample = 1);

// ===== TIME =====

// Plays faster (`factor` above 1) or slower (0.0625 to 16) the way a tape does:
// the pitch moves with the tempo - 2 is half as long and an octave higher. The
// result has frames / factor frames.
AudioFXResult AudioFX_ChangeSpeed(AudioFXBuffer& buffer, float factor);
// Time stretching: faster or slower at the same pitch, by a `factor` of 0.25 to
// 4. What happens at a time t happens at t / factor afterwards. The further from
// 1, the more of their clearness voices and drums lose. The peaks can end up
// higher than they were: AudioFX_Limit takes care of that.
AudioFXResult AudioFX_ChangeTempo(AudioFXBuffer& buffer, float factor);
// Back to front.
AudioFXResult AudioFX_Reverse(AudioFXBuffer& buffer);

// ===== NOISE REDUCTION =====
// Takes out noise that goes on through the whole recording - hiss, hum, a fan, a
// motorway far away - and leaves what rises above it.

// The sound of a noise, as AudioFX_LearnNoise finds it.
struct AudioFXNoiseProfile {
    int sampleRate = 0;
    // For each channel the strength of the noise in narrow bands, from 0 Hz to
    // half the sample rate.
    std::vector<std::vector<float>> bands;

    bool IsValid() const { return sampleRate > 0 && !bands.empty(); }
};
// Learns the noise from a stretch of the recording where nothing else is heard:
// `seconds` from `startSeconds` on, 0.1 seconds of it at least; half a second
// or more is better.
AudioFXResult AudioFX_LearnNoise(const AudioFXBuffer& buffer, float startSeconds, float seconds,
                                 AudioFXNoiseProfile& profile);

struct AudioFXNoiseReductionParams {
    float reductionDb = 12.0f;     // 0 to 60: how much quieter the noise gets
    float sensitivityDb = 0.0f;    // -20 to 20: more takes more of the noise and also of quiet
                                   // sounds; less spares them and lets some noise flicker through
};
// Makes the learnt noise quieter wherever and whenever nothing else is louder.
// The profile is of a sound with the same sample rate and as many channels, or
// with one channel, which then stands for all. All channels get the same gain,
// as in AudioFX_Compress.
AudioFXResult AudioFX_ReduceNoise(AudioFXBuffer& buffer, const AudioFXNoiseProfile& profile,
                                  const AudioFXNoiseReductionParams& params = {});
// The same without a profile: takes for noise what is steady and never stops in
// each band of frequencies. Good for speech, whose pauses show the noise. Of
// music without pauses it also takes a little, and a tone that lasts through the
// whole recording counts as noise: learn the noise from a quiet moment then.
AudioFXResult AudioFX_ReduceNoise(AudioFXBuffer& buffer, const AudioFXNoiseReductionParams& params = {});

// ===== LOUDNESS =====
// How loud a sound is to the ear, which its peak does not say: measured the way
// broadcasters and streaming services do (ITU-R BS.1770, EBU R 128), in LUFS.
// Two sounds with the same number are about equally loud; 1 LU of difference is
// 1 dB. Below -70 LUFS there is only silence, which is -70 here.
struct AudioFXLoudness {
    float integratedLufs = -70.0f;     // the whole sound, without its pauses
    float maxShortTermLufs = -70.0f;   // the loudest 3 seconds
    float maxMomentaryLufs = -70.0f;   // the loudest 0.4 seconds
    float rangeLu = 0.0f;              // from the quiet passages to the loud ones; 0 below 3 seconds
    // The highest point of the wave a player rebuilds between the samples, in
    // decibels against full scale: it can be above 0 when no sample is.
    float truePeakDb = -200.0f;
};
// Channels count in the order of a WAV file (left, right, centre, low bass, ...).
AudioFXResult AudioFX_MeasureLoudness(const AudioFXBuffer& buffer, AudioFXLoudness& loudness);

// Louder or quieter as a whole, so that it measures `targetLufs` (-70 to 0; -23
// is broadcasting, -16 podcasts, -14 the streaming services) - but never so loud
// that the true peak passes `maxPeakDb` (-120 to 0): a sound with high peaks
// stays quieter than the target. AudioFX_Limit before it takes the peaks down.
AudioFXResult AudioFX_NormalizeLoudness(AudioFXBuffer& buffer, float targetLufs = -16.0f,
                                        float maxPeakDb = -1.0f);

// ===== MEASURING =====

// The loudest sample, as an amplitude: 1.0 is full scale, more would be
// clipped. 0 for an empty buffer.
float AudioFX_GetPeak(const AudioFXBuffer& buffer);

// The envelope of the sound, all channels mixed: for each block of frames its
// lowest, highest and mean (RMS) value. UltraCanvasWaveformElement draws it
// through SetFromAudioFX().
struct AudioFXWaveformData {
    std::vector<float> minValues;
    std::vector<float> maxValues;
    std::vector<float> rmsValues;
    int samplesPerBlock = 0;   // frames in each block but the last, which may be shorter
    int totalBlocks = 0;
    double duration = 0.0;     // seconds
};
// At most `maxBlocks` (1 or more) blocks of equal length.
AudioFXResult AudioFX_GetWaveform(const AudioFXBuffer& buffer, AudioFXWaveformData& waveform,
                                  int maxBlocks = 2000);

// ===== EFFECT CHAIN =====
// A row of effects to run on any number of buffers:
//
//   AudioFXEffectChain chain;
//   chain.AddEffect([](AudioFXBuffer& b) { return AudioFX_HighPass(b, 80.0f); });
//   chain.AddEffect([](AudioFXBuffer& b) { return AudioFX_Normalize(b, -3.0f); });
//   AudioFXResult result = chain.Process(buffer);
class AudioFXEffectChain {
public:
    using Effect = std::function<AudioFXResult(AudioFXBuffer&)>;

    void AddEffect(Effect effect);
    void Clear() { effects.clear(); }
    size_t GetEffectCount() const { return effects.size(); }

    // Runs the effects in the order they were added. All or nothing: when one
    // refuses, the buffer is left as it was and the message names the step.
    AudioFXResult Process(AudioFXBuffer& buffer) const;

private:
    std::vector<Effect> effects;
};

} // namespace UltraCanvas
