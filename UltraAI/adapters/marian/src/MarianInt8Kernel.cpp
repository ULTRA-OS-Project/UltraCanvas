// UltraAI/adapters/marian/src/MarianInt8Kernel.cpp
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module

#include "MarianInt8Kernel.h"

#if defined(__x86_64__) || defined(_M_X64)
    #define ULTRAAI_MARIAN_X64 1
    #include <immintrin.h>
    #if defined(_MSC_VER) && !defined(__clang__)
        #include <intrin.h>
        #define ULTRAAI_MARIAN_AVX2          // MSVC takes the intrinsics as they are
    #else
        #define ULTRAAI_MARIAN_AVX2 __attribute__((target("avx2")))
    #endif
#elif defined(__aarch64__) || defined(_M_ARM64)
    #define ULTRAAI_MARIAN_ARM64 1
    #include <arm_neon.h>
#endif

namespace UltraAI::Marian {

void DotRowsPortable(const int8_t* vector, const int8_t* rows,
                     size_t length, size_t rowCount, int32_t* out) {
    for (size_t r = 0; r < rowCount; ++r, rows += length) {
        int32_t sum = 0;
        for (size_t i = 0; i < length; ++i) {
            sum += static_cast<int32_t>(vector[i]) * static_cast<int32_t>(rows[i]);
        }
        out[r] = sum;
    }
}

namespace {

#ifdef ULTRAAI_MARIAN_X64

ULTRAAI_MARIAN_AVX2 inline __m256i Load(const int8_t* at) {
    return _mm256_loadu_si256(reinterpret_cast<const __m256i*>(at));
}

ULTRAAI_MARIAN_AVX2 inline int32_t SumOf(__m256i v) {
    __m128i half = _mm_add_epi32(_mm256_castsi256_si128(v), _mm256_extracti128_si256(v, 1));
    half = _mm_add_epi32(half, _mm_shuffle_epi32(half, 0x4E));
    half = _mm_add_epi32(half, _mm_shuffle_epi32(half, 0xB1));
    return _mm_cvtsi128_si32(half);
}

// maddubs multiplies unsigned by signed bytes and adds neighbours into 16
// bits. With |a| and b carrying a's sign the pair is at most 2 * 127 * 127 =
// 32258, below 32767, so it never saturates (it would with the usual
// a + 127 shift).
ULTRAAI_MARIAN_AVX2 void DotRowsAvx2(const int8_t* vector, const int8_t* rows,
                                     size_t length, size_t rowCount, int32_t* out) {
    const __m256i ones = _mm256_set1_epi16(1);
    const size_t whole = length & ~static_cast<size_t>(31);
    size_t r = 0;
    for (; r + 4 <= rowCount; r += 4, rows += 4 * length) {
        __m256i sum0 = _mm256_setzero_si256(), sum1 = sum0, sum2 = sum0, sum3 = sum0;
        for (size_t i = 0; i < whole; i += 32) {
            const __m256i a = Load(vector + i);
            const __m256i magnitude = _mm256_abs_epi8(a);
            const __m256i p0 = _mm256_maddubs_epi16(magnitude, _mm256_sign_epi8(Load(rows + i), a));
            const __m256i p1 = _mm256_maddubs_epi16(magnitude, _mm256_sign_epi8(Load(rows + length + i), a));
            const __m256i p2 = _mm256_maddubs_epi16(magnitude, _mm256_sign_epi8(Load(rows + 2 * length + i), a));
            const __m256i p3 = _mm256_maddubs_epi16(magnitude, _mm256_sign_epi8(Load(rows + 3 * length + i), a));
            sum0 = _mm256_add_epi32(sum0, _mm256_madd_epi16(p0, ones));
            sum1 = _mm256_add_epi32(sum1, _mm256_madd_epi16(p1, ones));
            sum2 = _mm256_add_epi32(sum2, _mm256_madd_epi16(p2, ones));
            sum3 = _mm256_add_epi32(sum3, _mm256_madd_epi16(p3, ones));
        }
        out[r] = SumOf(sum0);
        out[r + 1] = SumOf(sum1);
        out[r + 2] = SumOf(sum2);
        out[r + 3] = SumOf(sum3);
        for (size_t i = whole; i < length; ++i) {
            for (size_t k = 0; k < 4; ++k) out[r + k] += vector[i] * rows[k * length + i];
        }
    }
    if (r < rowCount) DotRowsPortable(vector, rows, length, rowCount - r, out + r);
}

bool HasAvx2() {
#if defined(_MSC_VER) && !defined(__clang__)
    int info[4];
    __cpuid(info, 0);
    if (info[0] < 7) return false;
    __cpuid(info, 1);
    const bool osSavesAvx = (info[2] & (1 << 27)) != 0 && (_xgetbv(0) & 6) == 6;
    __cpuidex(info, 7, 0);
    return osSavesAvx && (info[1] & (1 << 5)) != 0;
#else
    return __builtin_cpu_supports("avx2");
#endif
}

#endif // ULTRAAI_MARIAN_X64

#ifdef ULTRAAI_MARIAN_ARM64

// Baseline ARMv8: 8 x 8 -> 16 bits, two products added at 16 bits (at most
// 2 * 127 * 127 = 32258), then widened into the 32-bit sums.
void DotRowsNeon(const int8_t* vector, const int8_t* rows,
                 size_t length, size_t rowCount, int32_t* out) {
    const size_t whole = length & ~static_cast<size_t>(15);
    for (size_t r = 0; r < rowCount; ++r, rows += length) {
        int32x4_t sum = vdupq_n_s32(0);
        for (size_t i = 0; i < whole; i += 16) {
            const int8x16_t a = vld1q_s8(vector + i);
            const int8x16_t b = vld1q_s8(rows + i);
            int16x8_t pair = vmull_s8(vget_low_s8(a), vget_low_s8(b));
            pair = vmlal_s8(pair, vget_high_s8(a), vget_high_s8(b));
            sum = vpadalq_s16(sum, pair);
        }
        int32_t total = vaddvq_s32(sum);
        for (size_t i = whole; i < length; ++i) total += vector[i] * rows[i];
        out[r] = total;
    }
}

#endif // ULTRAAI_MARIAN_ARM64

struct Choice {
    DotRowsFunction function = &DotRowsPortable;
    const char* name = "portable";
};

const Choice& Chosen() {
    static const Choice choice = [] {
        Choice c;
#if defined(ULTRAAI_MARIAN_X64)
        if (HasAvx2()) c = {&DotRowsAvx2, "avx2"};
#elif defined(ULTRAAI_MARIAN_ARM64)
        c = {&DotRowsNeon, "neon"};
#endif
        return c;
    }();
    return choice;
}

} // namespace

DotRowsFunction FastestDotRows() { return Chosen().function; }
const char* FastestDotRowsName() { return Chosen().name; }

} // namespace UltraAI::Marian
