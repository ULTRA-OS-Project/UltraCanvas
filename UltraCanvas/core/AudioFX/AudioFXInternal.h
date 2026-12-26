// core/AudioFX/AudioFXInternal.h
// What every effect starts with: the buffer and its parameters checked, broken
// samples silenced, and running out of memory turned into a result; and the
// second-order filter that more than one part uses. Private to the AudioFX
// module.
// Version: 1.2.0 - RunGuarded, for what only measures; FilterCoefficients, FilterRow
// Version: 1.1.0 - CheckRanges, for what is checked in a loop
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
#include <vector>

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

// `functionName` heads the message of a refusal. NaN fails every comparison, so
// it is out of every range.
inline AudioFXResult CheckRanges(const char* functionName, std::initializer_list<RangeCheck> checks) {
    for (const RangeCheck& check : checks) {
        if (!(check.value >= check.low && check.value <= check.high)) {
            return AudioFXResult::Error(AudioFXResultCode::InvalidArgument,
                                        std::string(functionName) + ": " + check.name +
                                        " is out of its range");
        }
    }
    return AudioFXResult::Ok();
}

inline AudioFXResult NoSound(const char* functionName) {
    return AudioFXResult::Error(AudioFXResultCode::EmptyBuffer,
                                std::string(functionName) + ": the buffer holds no sound");
}

// `run()`, where running out of memory is a result.
template <typename Work>
AudioFXResult RunGuarded(const char* functionName, Work&& run) {
    try {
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

// A sample that is not a number, or infinite, is silence.
inline float Mended(float sample) {
    return std::fabs(sample) <= std::numeric_limits<float>::max() ? sample : 0.0f;
}

// `run()` on a checked buffer.
template <typename Work>
AudioFXResult RunEffect(const char* functionName, AudioFXBuffer& buffer,
                        std::initializer_list<RangeCheck> checks, Work&& run) {
    if (!buffer.IsValid()) return NoSound(functionName);
    if (AudioFXResult checked = CheckRanges(functionName, checks); !checked) return checked;
    return RunGuarded(functionName, [&] {
        for (float& sample : buffer.samples) sample = Mended(sample);
        run();
    });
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

// ===== SECOND-ORDER FILTERS =====

// y[n] = b0 x[n] + b1 x[n-1] + b2 x[n-2] - a1 y[n-1] - a2 y[n-2]
struct FilterCoefficients {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

// The highest frequency a filter is tuned to, against the sample rate.
constexpr double HighestFrequency = 0.49;

// One filter after another on one channel, a sample at a time: the processor
// works on several of them at once, and ten filters take half the time of a
// pass for each.
class FilterRow {
public:
    explicit FilterRow(const std::vector<FilterCoefficients>& row) : filters(row), past(row.size() + 1) {}

    double Next(double value) {
        Past* in = past.data();
        for (const FilterCoefficients& f : filters) {
            Past* out = in + 1;
            const double result = f.b0 * value + f.b1 * in->last + f.b2 * in->beforeLast
                                  - f.a1 * out->last - f.a2 * out->beforeLast;
            in->beforeLast = in->last;
            in->last = value;
            value = WithoutUnderflow(result);
            in = out;
        }
        in->beforeLast = in->last;
        in->last = value;
        return value;
    }

private:
    // The two values before this one, for the input of each filter and the
    // output of the last. What one filter gives is what the next one takes.
    struct Past { double last = 0.0, beforeLast = 0.0; };

    const std::vector<FilterCoefficients>& filters;
    std::vector<Past> past;
};

} // namespace AudioFXDetail
} // namespace UltraCanvas
