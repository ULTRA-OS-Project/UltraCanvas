// core/AudioFX/AudioFXBuffer.cpp
// AudioFX: the peak and the waveform envelope of a buffer, and the chain that
// runs several effects.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS

#include "AudioFXInternal.h"

#include <algorithm>

namespace UltraCanvas {

float AudioFX_GetPeak(const AudioFXBuffer& buffer) {
    float peak = 0.0f;
    // std::max keeps its first argument when the second is not a number.
    for (float sample : buffer.samples) peak = std::max(peak, std::fabs(sample));
    return peak;
}

AudioFXResult AudioFX_GetWaveform(const AudioFXBuffer& buffer, AudioFXWaveformData& waveform,
                                  int maxBlocks) {
    waveform = AudioFXWaveformData();
    if (!buffer.IsValid()) {
        return AudioFXResult::Error(AudioFXResultCode::EmptyBuffer,
                                    "AudioFX_GetWaveform: the buffer holds no sound");
    }
    if (maxBlocks < 1) {
        return AudioFXResult::Error(AudioFXResultCode::InvalidArgument,
                                    "AudioFX_GetWaveform: maxBlocks is out of its range");
    }

    const size_t frames = buffer.GetFrameCount();
    const size_t channels = static_cast<size_t>(buffer.channels);
    // Rounded up, so that the blocks cover the sound and only the last can be
    // shorter: rounded down, the frames left over all fell to the last block.
    const size_t limit = static_cast<size_t>(maxBlocks);
    const size_t framesPerBlock = (frames + limit - 1) / limit;
    const size_t blocks = (frames + framesPerBlock - 1) / framesPerBlock;
    waveform.minValues.reserve(blocks);
    waveform.maxValues.reserve(blocks);
    waveform.rmsValues.reserve(blocks);

    for (size_t block = 0; block < blocks; ++block) {
        const size_t start = block * framesPerBlock;
        const size_t end = std::min(frames, start + framesPerBlock);
        float lowest = std::numeric_limits<float>::max();
        float highest = std::numeric_limits<float>::lowest();
        double sumOfSquares = 0.0;
        for (size_t frame = start; frame < end; ++frame) {
            float mixed = 0.0f;
            for (size_t channel = 0; channel < channels; ++channel)
                mixed += buffer.samples[frame * channels + channel];
            mixed /= static_cast<float>(channels);
            if (!std::isfinite(mixed)) mixed = 0.0f;
            lowest = std::min(lowest, mixed);
            highest = std::max(highest, mixed);
            sumOfSquares += static_cast<double>(mixed) * mixed;
        }
        waveform.minValues.push_back(lowest);
        waveform.maxValues.push_back(highest);
        waveform.rmsValues.push_back(static_cast<float>(
            std::sqrt(sumOfSquares / static_cast<double>(end - start))));
    }

    waveform.samplesPerBlock = static_cast<int>(framesPerBlock);
    waveform.totalBlocks = static_cast<int>(blocks);
    waveform.duration = buffer.GetDuration();
    return AudioFXResult::Ok();
}

// ===== EFFECT CHAIN =====

void AudioFXEffectChain::AddEffect(Effect effect) {
    effects.push_back(std::move(effect));
}

AudioFXResult AudioFXEffectChain::Process(AudioFXBuffer& buffer) const {
    if (!buffer.IsValid()) {
        return AudioFXResult::Error(AudioFXResultCode::EmptyBuffer,
                                    "AudioFXEffectChain: the buffer holds no sound");
    }
    try {
        AudioFXBuffer work = buffer;
        for (size_t i = 0; i < effects.size(); ++i) {
            const std::string step = "AudioFXEffectChain, effect " + std::to_string(i + 1) +
                                     " of " + std::to_string(effects.size()) + ": ";
            if (!effects[i]) {
                return AudioFXResult::Error(AudioFXResultCode::InvalidArgument,
                                            step + "no function");
            }
            AudioFXResult result = effects[i](work);
            if (!result) {
                result.message = step + result.message;
                return result;
            }
        }
        buffer = std::move(work);
    } catch (const std::bad_alloc&) {
        return AudioFXResult::Error(AudioFXResultCode::OutOfMemory,
                                    "AudioFXEffectChain: not enough memory");
    }
    return AudioFXResult::Ok();
}

} // namespace UltraCanvas
