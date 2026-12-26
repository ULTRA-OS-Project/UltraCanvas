// core/AudioFX/AudioFXDynamics.cpp
// AudioFX: volume and dynamics - gain, normalize, compressor, limiter, gate, fades.
// Version: 1.2.0 - the gate
// Version: 1.1.0 - the limiter
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include <algorithm>
#include <deque>

namespace UltraCanvas {

using namespace AudioFXDetail;

namespace {

// How much of the envelope is left after one frame, for a time constant in
// milliseconds. 0 ms follows the level at once.
float DecayPerFrame(float milliseconds, int sampleRate) {
    if (milliseconds <= 0.0f) return 0.0f;
    return std::exp(-1.0f / (milliseconds * 0.001f * static_cast<float>(sampleRate)));
}

size_t FramesIn(float milliseconds, int sampleRate) {
    return static_cast<size_t>(milliseconds * 0.001 * sampleRate);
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

AudioFXResult AudioFX_Limit(AudioFXBuffer& buffer, const AudioFXLimiterParams& params) {
    return RunEffect("AudioFX_Limit", buffer,
                     { { "ceilingDb", params.ceilingDb, -120.0f, 0.0f },
                       { "gainDb", params.gainDb, -120.0f, 120.0f },
                       { "lookaheadMs", params.lookaheadMs, 0.0f, 100.0f },
                       { "releaseMs", params.releaseMs, 0.0f, 10000.0f } }, [&] {
        const size_t frames = buffer.GetFrameCount();
        const size_t channels = static_cast<size_t>(buffer.channels);
        const size_t lookahead = std::min(frames, FramesIn(params.lookaheadMs, buffer.sampleRate));
        const double ceiling = DecibelsToFactor(params.ceilingDb);
        const double gain = DecibelsToFactor(params.gainDb);
        const double release = DecayPerFrame(params.releaseMs, buffer.sampleRate);

        // The volume a frame may have at most.
        auto allowedAt = [&](size_t frame) {
            double level = 0.0;
            for (size_t channel = 0; channel < channels; ++channel)
                level = std::max(level, std::fabs(gain * buffer.samples[frame * channels + channel]));
            return level > ceiling ? ceiling / level : 1.0;
        };

        // The lowest of them from this frame to `lookahead` frames on: a queue
        // whose values rise, so the first is the lowest. The volume goes there
        // at once and comes back slowly, and the mean over the last
        // `lookahead` frames makes a ramp of the step down. Each value in that
        // mean has seen this frame coming and is allowed for it, so the mean
        // is too.
        struct Allowed { size_t frame; double volume; };
        std::deque<Allowed> ahead;
        std::vector<double> recent(lookahead + 1, 0.0);
        size_t read = 0;
        double held = 1.0, sum = 0.0;
        for (size_t frame = 0; frame < frames; ++frame) {
            for (; read < frames && read <= frame + lookahead; ++read) {
                const double volume = allowedAt(read);
                while (!ahead.empty() && ahead.back().volume >= volume) ahead.pop_back();
                ahead.push_back({ read, volume });
            }
            if (ahead.front().frame < frame) ahead.pop_front();
            const double lowest = ahead.front().volume;
            held = lowest < held ? lowest : lowest + release * (held - lowest);

            double& oldest = recent[frame % recent.size()];
            sum += held - oldest;
            oldest = held;
            const double volume = gain * sum / static_cast<double>(std::min(frame + 1, recent.size()));
            // The clamp only takes what rounding has left above the ceiling.
            for (size_t channel = 0; channel < channels; ++channel) {
                float& sample = buffer.samples[frame * channels + channel];
                sample = static_cast<float>(std::clamp(sample * volume, -ceiling, ceiling));
            }
        }
    });
}

AudioFXResult AudioFX_Gate(AudioFXBuffer& buffer, const AudioFXGateParams& params) {
    return RunEffect("AudioFX_Gate", buffer,
                     { { "thresholdDb", params.thresholdDb, -120.0f, 0.0f },
                       { "reductionDb", params.reductionDb, 0.0f, 120.0f },
                       { "attackMs", params.attackMs, 0.0f, 1000.0f },
                       { "holdMs", params.holdMs, 0.0f, 10000.0f },
                       { "releaseMs", params.releaseMs, 0.0f, 10000.0f },
                       { "hysteresisDb", params.hysteresisDb, 0.0f, 60.0f } }, [&] {
        // A wave passes through zero twice in each of its turns. Half a turn of
        // the lowest tone there is, 20 Hz, is no pause yet.
        constexpr float HalfWaveMs = 25.0f;
        const size_t frames = buffer.GetFrameCount();
        const size_t channels = static_cast<size_t>(buffer.channels);
        const float opensAt = DecibelsToFactor(params.thresholdDb);
        const float closesAt = DecibelsToFactor(params.thresholdDb - params.hysteresisDb);
        const size_t linger = FramesIn(HalfWaveMs + params.holdMs, buffer.sampleRate);

        // When the gate is open: from the first loud frame to some time after the last.
        struct Opening { size_t from, to; };
        std::vector<Opening> openings;
        bool isOpen = false;
        size_t lastLoud = 0;
        for (size_t frame = 0; frame < frames; ++frame) {
            float level = 0.0f;
            for (size_t channel = 0; channel < channels; ++channel)
                level = std::max(level, std::fabs(buffer.samples[frame * channels + channel]));
            if (!isOpen && level > opensAt) {
                openings.push_back({ frame, frames });
                isOpen = true;
            }
            if (!isOpen) continue;
            if (level > closesAt) {
                lastLoud = frame;
            } else if (frame - lastLoud > linger) {
                openings.back().to = frame;
                isOpen = false;
            }
        }

        // The volume between two openings: down from the one before, evenly in
        // decibels, and in time up to the next one, evenly in amplitude.
        const float closed = DecibelsToFactor(-params.reductionDb);
        const float attack = static_cast<float>(FramesIn(params.attackMs, buffer.sampleRate));
        const float release = static_cast<float>(FramesIn(params.releaseMs, buffer.sampleRate));
        size_t from = 0;
        for (size_t next = 0; next <= openings.size(); ++next) {
            const bool hasBefore = next > 0, hasNext = next < openings.size();
            const size_t to = hasNext ? openings[next].from : frames;
            for (size_t frame = from; frame < to; ++frame) {
                float volume = closed;
                const float since = static_cast<float>(frame - from), until = static_cast<float>(to - frame);
                if (hasBefore && since < release)
                    volume = DecibelsToFactor(-params.reductionDb * since / release);
                if (hasNext && until < attack) volume = std::max(volume, 1.0f - until / attack);
                for (size_t channel = 0; channel < channels; ++channel)
                    buffer.samples[frame * channels + channel] *= volume;
            }
            if (hasNext) from = openings[next].to;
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
