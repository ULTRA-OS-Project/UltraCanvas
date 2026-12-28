// Plugins/UltraIM/direct/DirectFileSeal.h
// ChatCube Direct - a large file encrypted from the disk to the disk, for a
// storage that is to see none of it (DirectCloudFiles.h)
//
// The file goes in segments of 64 KiB, each sealed with XChaCha20-Poly1305
// under the file's own key, drawn anew each time a file is sealed; the key
// travels in the message, which is end to end encrypted, and nowhere else.
// A segment's nonce is its number and whether it is the last, so a segment
// left out, given twice, exchanged with another or missing from the end does
// not open - and neither does anything under another key. The key being for
// one file, no two segments ever have the same nonce under one key.
//
// Neither direction holds more of the file in memory than two segments.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework
#pragma once

#include "UltraCrypt/UltraCryptCore.h"

#include <cstdint>
#include <functional>
#include <string>

namespace UltraIMDirect {

// What a message calls this way of sealing a file ("alg").
inline constexpr const char* kFileSealName = "xchacha20poly1305-64k";
inline constexpr int64_t kSealSegmentBytes = 64 * 1024;     // of the file; sealed, a segment is 16 bytes longer
inline constexpr size_t  kFileKeyBytes = 32;

enum class FileSealOutcome {
    Done,
    Stopped,        // `onBytes` said so
    CannotRead,     // the file to read from
    CannotWrite,    // the file to write to - the disk is full, most likely
    NotIt           // opening: not what was sealed with this key, or not all of it
};

// How large a file of this size is once it is sealed.
int64_t SealedFileSize(int64_t fileBytes);

// Seals `fromPath` into `toPath` (replaced when it is there) under a new key,
// which it answers with. `fileBytes` is how much was read. `onBytes` hears
// how many bytes are done, after each segment, and stops it with false.
// Anything but Done leaves no file at `toPath`.
FileSealOutcome SealFile(const std::string& fromPath, const std::string& toPath, UltraCryptSecureBuffer& key,
                         int64_t& fileBytes, const std::function<bool(int64_t done)>& onBytes = nullptr);

// The other way round. The file is at `toPath` only when it is Done, that is
// when the last segment opened too: until then it is not to be used.
FileSealOutcome OpenSealedFile(const std::string& fromPath, const std::string& toPath,
                               const UltraCryptSecureBuffer& key, int64_t& fileBytes,
                               const std::function<bool(int64_t done)>& onBytes = nullptr);

} // namespace UltraIMDirect
