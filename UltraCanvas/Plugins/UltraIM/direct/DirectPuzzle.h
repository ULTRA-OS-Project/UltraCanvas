// Plugins/UltraIM/direct/DirectPuzzle.h
// ChatCube Direct - UltraShield's puzzle: the work a relay asks of a computer
// before it makes it a ChatCube ID
//
// An ID costs nothing to make, so a relay (1.19) that is asked for many from
// one network answers POST /v1/register with 428 `puzzle_required` and a
// puzzle (Server/ChatCubeRelay/chatcube_relay/shield.py says why, and what it
// is not):
//
//   challenge   what the relay signed: for which ID, how hard, until when -
//               this side does not read it
//   bits        how many leading bits of the hash must be zero
//
// The solution is a nonce - decimal digits, at most 20 - with
//
//   SHA-256( SHA-256(challenge) || nonce )   starting with `bits` zero bits
//
// the challenge and the nonce as their ASCII bytes, the inner digest as its
// 32 bytes: a try is one block of SHA-256, whatever the challenge's length.
// 2^bits tries on average; a relay starts at 20 (a third of a second where
// this was measured, three million tries a second) and stops at 28 (a minute
// and a half there). One that asks for more than kPuzzleMostBits is not
// answered: no relay gets hours of this computer for an ID.
//
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace UltraIMDirect {

inline constexpr int kPuzzleMostBits = 32;

// The zero bits a digest starts with.
int PuzzleZeroBits(const std::vector<uint8_t>& digest);

// Whether `nonce` solves the puzzle: digits, at most twenty, and the hash
// starts with `bits` zero bits.
bool PuzzleSolved(const std::string& challenge, int bits, const std::string& nonce);

// Tries nonces from `start` on until one solves the puzzle. `stop`, when
// given, is asked every few thousand tries and ends the search. False when it
// did, when `bits` is not from 0 to kPuzzleMostBits, or with no SHA-256.
bool SolvePuzzle(const std::string& challenge, int bits, const std::function<bool()>& stop, std::string& nonce,
                 uint64_t start = 0);

} // namespace UltraIMDirect
