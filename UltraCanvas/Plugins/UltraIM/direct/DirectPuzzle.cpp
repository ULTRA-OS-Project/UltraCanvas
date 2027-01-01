// Plugins/UltraIM/direct/DirectPuzzle.cpp
// ChatCube Direct - UltraShield's puzzle (DirectPuzzle.h says what and why)
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "DirectPuzzle.h"

#include "UltraCrypt/UltraCryptCore.h"

#include <algorithm>
#include <cstring>

namespace UltraIMDirect {

namespace {

constexpr size_t kMostNonceChars = 20;      // every uint64_t in decimal
constexpr uint64_t kAskEvery = 4096;        // tries between two looks at `stop`

// SHA-256 of the challenge: what every try starts with.
bool Seed(const std::string& challenge, std::vector<uint8_t>& seed) {
    return UltraCrypt_Hash(UltraCryptHashAlgorithm::SHA256, challenge.data(), challenge.size(), seed).success &&
           seed.size() == 32;
}

// `value` in decimal at the end of `out`, which holds the seed before it.
size_t WriteDecimal(uint64_t value, uint8_t* out) {
    char digits[kMostNonceChars];
    size_t count = 0;
    do {
        digits[count++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value != 0);
    for (size_t i = 0; i < count; ++i) out[i] = static_cast<uint8_t>(digits[count - 1 - i]);
    return count;
}

} // namespace

int PuzzleZeroBits(const std::vector<uint8_t>& digest) {
    int bits = 0;
    for (uint8_t byte : digest) {
        if (byte == 0) {
            bits += 8;
            continue;
        }
        for (uint8_t mask = 0x80; mask != 0 && (byte & mask) == 0; mask = static_cast<uint8_t>(mask >> 1)) ++bits;
        break;
    }
    return bits;
}

bool PuzzleSolved(const std::string& challenge, int bits, const std::string& nonce) {
    if (bits < 0 || nonce.empty() || nonce.size() > kMostNonceChars ||
        !std::all_of(nonce.begin(), nonce.end(), [](char c) { return c >= '0' && c <= '9'; }))
        return false;
    std::vector<uint8_t> tried, digest;
    if (!Seed(challenge, tried)) return false;
    tried.insert(tried.end(), nonce.begin(), nonce.end());
    return UltraCrypt_Hash(UltraCryptHashAlgorithm::SHA256, tried.data(), tried.size(), digest).success &&
           PuzzleZeroBits(digest) >= bits;
}

bool SolvePuzzle(const std::string& challenge, int bits, const std::function<bool()>& stop, std::string& nonce,
                 uint64_t start) {
    nonce.clear();
    if (bits < 0 || bits > kPuzzleMostBits) return false;
    std::vector<uint8_t> seed, digest;
    if (!Seed(challenge, seed)) return false;
    uint8_t tried[32 + kMostNonceChars];
    std::memcpy(tried, seed.data(), 32);
    for (uint64_t counter = start;; ++counter) {
        if (stop && (counter - start) % kAskEvery == 0 && stop()) return false;
        const size_t digits = WriteDecimal(counter, tried + 32);
        if (!UltraCrypt_Hash(UltraCryptHashAlgorithm::SHA256, tried, 32 + digits, digest).success) return false;
        if (PuzzleZeroBits(digest) >= bits) {
            nonce.assign(reinterpret_cast<const char*>(tried + 32), digits);
            return true;
        }
        if (counter == UINT64_MAX) return false;
    }
}

} // namespace UltraIMDirect
