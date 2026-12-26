// core/AudioFX/AudioFXDynamics.cpp
// AudioFX: volume and dynamics - gain, normalize, compressor, fades.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include <algorithm>

namespace UltraCanvas {

using namespace AudioFXDetail;

namespace {

// How much of the envelope is left after one frame, for a time constant in
// milliseconds. 0 ms follows the level at once.
float DecayPerFrame(float milliseconds, int sampleRate) {
    if (milliseconds <= 0.0f) return 0.0f;
    return std::exp(-1.0f / (milliseconds * 0.001f * static_cast<float>(sampleRate)));
}

AudioFXResult Fade(const char* functionName, AudioFXBuffer& buffer, float seconds, bool atStart) {
    return RunEffect(functionName, buffer, { { "seconds", seconds, 0.0f, NoUpperLimit } }, [&] {
        const size_t frames = buffer.GetFrameCount();
        const size_t channels = static_cast<size_t>(buffer.channels);
        const double wanted = static_cast<double>(seconds) * buffer.sampleRate;
        const size_t fadeFrames = wanted >= static_cast<double>(frames)
                                      ? frames : static_cast<size_t>(wanted);
        for (size_t i = 0; i < fadeFrames; ++i) {
            const float gain = static_cast<float>(static_cast<double>(i) / static_cast<double>(fadeFrames));
            const size_t frame = atStart ? i : frames - 1 - i;
            for (size_t channel = 0; channel < channels; ++channel)
                buffer.samples[frame * channels + channel] *= gain;
        }
    });
}

} // namespace

AudioFXResult AudioFX_Gain(AudioFXBuffer& buffer, float gainDb) {
    return RunEffect("AudioFX_Gain", buffer, { { "gainDb", gainDb, -120.0f, 120.0f } },
                     [&] { Scale(buffer, DecibelsToFactor(gainDb)); });
}

AudioFXResult AudioFX_Normalize(AudioFXBuffer& buffer, float peakDb) {
    return RunEffect("AudioFX_Normalize", buffer, { { "peakDb", peakDb, -120.0f, 0.0f } }, [&] {
        const float peak = AudioFX_GetPeak(buffer);
        // Below this (-120 dB) there is only silence, or the noise of a
        // conversion, to raise.
        if (peak > 1e-6f) Scale(buffer, DecibelsToFactor(peakDb) / peak);
    });
}

AudioFXResult AudioFX_Compress(AudioFXBuffer& buffer, const AudioFXCompressorParams& params) {
    return RunEffect("AudioFX_Compress", buffer,
                     { { "thresholdDb", params.thresholdDb, -120.0f, 0.0f },
                       { "ratio", params.ratio, 1.0f, NoUpperLimit },
                       { "attackMs", params.attackMs, 0.0f, 1000.0f },
                       { "releaseMs", params.releaseMs, 0.0f, 10000.0f },
                       { "makeupGainDb", params.makeupGainDb, -120.0f, 120.0f } }, [&] {
        const size_t frames = buffer.GetFrameCount();
        const size_t channels = static_cast<size_t>(buffer.channels);
        const float attack = DecayPerFrame(params.attackMs, buffer.sampleRate);
        const float release = DecayPerFrame(params.releaseMs, buffer.sampleRate);
        const float reduction = 1.0f - 1.0f / params.ratio;   // dB taken per dB over
        float makeupDb = params.makeupGainDb;
        if (params.autoMakeup) makeupDb += -params.thresholdDb * reduction * 0.5f;
        const float makeup = DecibelsToFactor(makeupDb);

        float envelope = 0.0f;
        for (size_t frame = 0; frame < frames; ++frame) {
            float* samples = &buffer.samples[frame * channels];
            float level = 0.0f;
            for (size_t channel = 0; channel < channels; ++channel)
                level = std::max(level, std::fabs(samples[channel]));
            const float decay = level > envelope ? attack : release;
            envelope = WithoutUnderflow(decay * envelope + (1.0f - decay) * level);

            const float levelDb = 20.0f * std::log10(std::max(envelope, 1e-6f));
            const float over = levelDb - params.thresholdDb;
            const float gain = over > 0.0f ? DecibelsToFactor(-over * reduction) * makeup : makeup;
            for (size_t channel = 0; channel < channels; ++channel) samples[channel] *= gain;
        }
    });
}

AudioFXResult AudioFX_FadeIn(AudioFXBuffer& buffer, float seconds) {
    return Fade("AudioFX_FadeIn", buffer, seconds, true);
}

AudioFXResult AudioFX_FadeOut(AudioFXBuffer& buffer, float seconds) {
    return Fade("AudioFX_FadeOut", buffer, seconds, false);
}

} // namespace UltraCanvas
