// Plugins/UltraIM/direct/DirectSpareKey.h
// ChatCube Direct - the spare key: a copy of the ID's key that only a
// passphrase of six random words opens
//
// The ID's key is on the main device alone, so a main device that is lost
// would take the ID with it. The spare key is the way back that asks nobody:
// the main device encrypts the ID's key under a passphrase and hands the
// result to one linked device of the owner's choice, which keeps it and
// cannot open it. With the passphrase, that device opens the copy and becomes
// the main device (DirectSpareDevices.cpp).
//
//   the passphrase   six words drawn evenly from a fixed list of 7776
//                    (DirectWordList.cpp) - 7776^6, about 77 bits. ChatCube
//                    draws them; it takes none of the owner's own making,
//                    because the copy can be tried against for as long as
//                    whoever holds the device likes. Shown once, typed back,
//                    kept nowhere. Typed in any case, with any spacing.
//   the key          Argon2id over the words joined by one space, with a
//                    random salt and the cost the copy records (64 MiB,
//                    3 passes - what the key vault's password uses)
//   the copy         XChaCha20-Poly1305 of the ID's 64-byte secret key under
//                    it. Bound to it, and so not to be passed off as another:
//                    the ID it is of and the device that keeps it.
//
// What a copy says of itself - whose, for which device, the cost - is read
// before the key is made, and is believed only as far as the opened key then
// proves it: the key is the ID's when its hash is the ID (OpenSpareKey checks).
// A cost beyond what a copy of ours ever has is refused unread, so that a
// forged copy cannot make a device work for an hour.
//
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework
#pragma once

#include "DirectCrypto.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraIMDirect {

inline constexpr size_t kSpareWordCount = 7776;     // the list
inline constexpr size_t kSpareWords = 6;            // a passphrase

// The list's word at `index` ("" beyond it), and where a word is in it (-1:
// not one of the words).
const char* SpareWord(size_t index);
int SpareWordIndex(const std::string& word);

// Six words, each drawn evenly from the list. False when the system gave no
// random numbers.
bool DrawSpareWords(std::vector<std::string>& out);

// What somebody typed, as words: lower case, split at spaces, commas and
// line ends. True when they are six words of the list; otherwise `problem`
// says what is wrong in a sentence for the person who typed ("" when true).
bool ReadSpareWords(const std::string& typed, std::vector<std::string>& words, std::string& problem);
// The passphrase the key is made from: the words, one space between.
std::string SparePassphrase(const std::vector<std::string>& words);

// What a copy says of itself, unproven.
struct SpareKeyNote {
    std::string userId;         // whose key
    std::string deviceId;       // the device it was made for
    int64_t     madeMs = 0;
};
bool ReadSpareKeyNote(const std::string& copy, SpareKeyNote& out);

// The ID's key under the passphrase, for the device `deviceId` to keep.
// `copy` is text (JSON). False without the ID's key, or when the key could
// not be made.
bool SealSpareKey(const Identity& id, const std::string& deviceId, const std::vector<std::string>& words,
                  int64_t nowMs, std::string& copy, std::string& error);

enum class SpareKeyOpened {
    Yes,
    WrongWords,     // the copy is this ID's and this device's; the passphrase does not open it
    NotThis         // not a copy for this ID and this device, or not one at all
};
// Opens `copy` on the device `deviceId` of the ID `userId`. `out` is the ID's
// identity - with its secret key - only for Yes.
SpareKeyOpened OpenSpareKey(const std::string& copy, const std::string& userId, const std::string& deviceId,
                            const std::vector<std::string>& words, Identity& out);

} // namespace UltraIMDirect
