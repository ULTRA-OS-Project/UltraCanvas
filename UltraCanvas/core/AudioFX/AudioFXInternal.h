// core/AudioFX/AudioFXInternal.h
// What every effect starts with: the buffer and its parameters checked, broken
// samples silenced, and running out of memory turned into a result. Private to
// the AudioFX module.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "AudioFX/AudioFX.h"

#include <cmath>
#include <initializer_list>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>

namespace UltraCanvas {
namespace AudioFXDetail {

// One parameter with the range its header comment gives.
struct RangeCheck {
    const char* name;
    float value;
    float low;
    float high;
};

// The smallest value of a "greater than 0" range.
constexpr float AboveZero = std::numeric_limits<float>::min();
constexpr float NoUpperLimit = std::numeric_limits<float>::max();

// `run()` on a checked buffer. `functionName` heads the message of a refusal.
// NaN fails every comparison, so it is out of every range.
template <typename Work>
AudioFXResult RunEffect(const char* functionName, AudioFXBuffer& buffer,
                        std::initializer_list<RangeCheck> checks, Work&& run) {
    if (!buffer.IsValid()) {
        return AudioFXResult::Error(AudioFXResultCode::EmptyBuffer,
                                    std::string(functionName) + ": the buffer holds no sound");
    }
    for (const RangeCheck& check : checks) {
        if (!(check.value >= check.low && check.value <= check.high)) {
            return AudioFXResult::Error(AudioFXResultCode::InvalidArgument,
                                        std::string(functionName) + ": " + check.name +
                                        " is out of its range");
        }
    }
    try {
        for (float& sample : buffer.samples) {
            if (!(std::fabs(sample) <= std::numeric_limits<float>::max())) sample = 0.0f;
        }
        run();
    } catch (const std::bad_alloc&) {
        return AudioFXResult::Error(AudioFXResultCode::OutOfMemory,
                                    std::string(functionName) + ": not enough memory");
    } catch (const std::length_error&) {
        return AudioFXResult::Error(AudioFXResultCode::OutOfMemory,
                                    std::string(functionName) + ": the result is too long");
    }
    return AudioFXResult::Ok();
}

inline float DecibelsToFactor(float decibels) { return std::pow(10.0f, decibels / 20.0f); }

inline void Scale(AudioFXBuffer& buffer, float factor) {
    for (float& sample : buffer.samples) sample *= factor;
}

// A value that decays towards zero for ever is stopped once it is far below
// anything audible: at 1e-38 a processor computes many times slower.
template <typename Number>
inline Number WithoutUnderflow(Number value) {
    return std::fabs(value) < static_cast<Number>(1e-20) ? static_cast<Number>(0) : value;
}

} // namespace AudioFXDetail
} // namespace UltraCanvas
