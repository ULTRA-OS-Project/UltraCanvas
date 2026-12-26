// UltraAI/adapters/marian/src/MarianInt8Kernel.h
// The 8-bit integer dot product the Marian engine spends its time in.
//
// Both sides hold values from -127 to 127. The result is the exact 32-bit sum
// on every processor: no step saturates.
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module
#pragma once

#include <cstddef>
#include <cstdint>

namespace UltraAI::Marian {

// out[r] = sum over i < length of vector[i] * rows[r * length + i].
using DotRowsFunction = void (*)(const int8_t* vector, const int8_t* rows,
                                 size_t length, size_t rowCount, int32_t* out);

// The plain C++ version, which every processor runs.
void DotRowsPortable(const int8_t* vector, const int8_t* rows,
                     size_t length, size_t rowCount, int32_t* out);

// The fastest version this processor runs, and its name ("avx2", "neon",
// "portable"). Chosen once.
DotRowsFunction FastestDotRows();
const char* FastestDotRowsName();

} // namespace UltraAI::Marian
