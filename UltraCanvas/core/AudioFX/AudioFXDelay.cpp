// core/AudioFX/AudioFXDelay.cpp
// AudioFX: the echo and the reverb.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include <algorithm>

namespace UltraCanvas {

using namespace AudioFXDetail;

namespace {

// Silence at the end, for what is still sounding when the sound stops.
void AppendTail(AudioFXBuffer& buffer, float seconds) {
    const size_t frames = static_cast<size_t>(static_cast<double>(seconds) * buffer.sampleRate);
    buffer.samples.resize(buffer.samples.size() + frames * static_cast<size_t>(buffer.channels), 0.0f);
}

// A ring of samples: what is written comes out `length` frames later.
struct DelayLine {
    std::vector<float> line;
    size_t position = 0;

    explicit DelayLine(size_t length) : line(std::max<size_t>(1, length), 0.0f) {}

    float Read() const { return line[position]; }
    void Write(float value) {
        line[position] = WithoutUnderflow(value);
        if (++position == line.size()) position = 0;
    }
};

struct Comb {
    DelayLine delay;
    float smoothed = 0.0f;
};

// The delays of the network in frames at 44.1 kHz: lengths with no common
// divisor, so that their repeats do not fall together. Each further channel
// gets `ChannelSpread` more.
constexpr size_t CombFrames[] = { 1116, 1188, 1277, 1356 };
constexpr size_t AllPassFrames[] = { 556, 441 };
constexpr size_t ChannelSpread = 23;

} // namespace

AudioFXResult AudioFX_Delay(AudioFXBuffer& buffer, const AudioFXDelayParams& params) {
    return RunEffect("AudioFX_Delay", buffer,
                     { { "delayMs", params.delayMs, 1.0f, 10000.0f },
                       { "feedback", params.feedback, 0.0f, 0.99f },
                       { "mix", params.mix, 0.0f, 1.0f },
                       { "tailSeconds", params.tailSeconds, 0.0f, 600.0f } }, [&] {
        const size_t channels = static_cast<size_t>(buffer.channels);
        const size_t delayFrames = static_cast<size_t>(
            std::llround(static_cast<double>(params.delayMs) * 0.001 * buffer.sampleRate));
        std::vector<DelayLine> lines(channels, DelayLine(delayFrames));
        AppendTail(buffer, params.tailSeconds);
        for (size_t channel = 0; channel < channels; ++channel) {
            DelayLine& line = lines[channel];
            for (size_t i = channel; i < buffer.samples.size(); i += channels) {
                const float input = buffer.samples[i];
                const float repeat = line.Read();
                line.Write(input + params.feedback * repeat);
                buffer.samples[i] = input + params.mix * repeat;
            }
        }
    });
}

AudioFXResult AudioFX_Reverb(AudioFXBuffer& buffer, const AudioFXReverbParams& params) {
    return RunEffect("AudioFX_Reverb", buffer,
                     { { "roomSize", params.roomSize, 0.0f, 1.0f },
                       { "mix", params.mix, 0.0f, 1.0f },
                       { "damping", params.damping, 0.0f, 1.0f },
                       { "tailSeconds", params.tailSeconds, 0.0f, 600.0f } }, [&] {
        const size_t channels = static_cast<size_t>(buffer.channels);
        const double rateScale = buffer.sampleRate / 44100.0;
        const float feedback = 0.75f + 0.23f * params.roomSize;
        AppendTail(buffer, params.tailSeconds);

        for (size_t channel = 0; channel < channels; ++channel) {
            auto lengthOf = [&](size_t frames) {
                return static_cast<size_t>(
                    static_cast<double>(frames + channel * ChannelSpread) * rateScale) + 1;
            };
            std::vector<Comb> combs;
            for (size_t frames : CombFrames) combs.push_back({ DelayLine(lengthOf(frames)) });
            std::vector<DelayLine> allPasses;
            for (size_t frames : AllPassFrames) allPasses.emplace_back(lengthOf(frames));

            for (size_t i = channel; i < buffer.samples.size(); i += channels) {
                const float input = buffer.samples[i];
                float room = 0.0f;
                for (Comb& comb : combs) {
                    const float echo = comb.delay.Read();
                    comb.smoothed = WithoutUnderflow(echo * (1.0f - params.damping) +
                                                     comb.smoothed * params.damping);
                    comb.delay.Write(input + comb.smoothed * feedback);
                    room += echo;
                }
                room *= 0.25f;
                for (DelayLine& allPass : allPasses) {
                    const float held = allPass.Read();
                    allPass.Write(room + held * 0.5f);
                    room = held - room;
                }
                buffer.samples[i] = input * (1.0f - params.mix) + room * params.mix;
            }
        }
    });
}

} // namespace UltraCanvas
