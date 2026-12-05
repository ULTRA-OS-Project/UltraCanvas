// Tests/VirtualFSMemoryLimitTest.cpp
// Regression test for the in-memory limit of VirtualFS
// (VirtualFS_GetMaxInMemoryBytes / VirtualFS_SetMaxInMemoryBytes).
//
// An archive header and a compressed stream announce how large their content
// is, and the buffers were sized by that announcement: a Zstandard frame of
// twenty bytes naming sixteen exabytes, or a cpio header with a huge entry
// size, asked for the whole of it at once (found by Tests/Fuzz's
// ArchiveReaderFuzz and DecompressFuzz). This test verifies:
//   1. ReadFile returns an entry whole below the limit, and answers
//      OutOfMemory - with nothing left in the buffer - above it;
//   2. VirtualFS_DecompressBuffer does the same;
//   3. a size hint far beyond what the input can hold is not allocated;
//   4. setting the limit to 0 restores the default.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "VirtualFS/VirtualFS.h"
#include "VirtualFS/VirtualFSCompression.h"
#include "VirtualFSLibArchiveProvider.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace VirtualFS;

static int failures = 0;

#define CHECK(cond, msg)                                                    \
    do {                                                                    \
        if (cond) {                                                         \
            std::printf("  PASS  %s\n", msg);                               \
        } else {                                                            \
            std::printf("  FAIL  %s (line %d)\n", msg, __LINE__);           \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

int main(int argc, char** argv) {
    const fs::path outDir = (argc > 1) ? fs::path(argv[1]) : fs::path("vfslimit-test-out");
    std::error_code ec;
    fs::remove_all(outDir, ec);
    fs::create_directories(outDir, ec);

    std::printf("VirtualFS in-memory limit test\n");

    const uint64_t defaultLimit = VirtualFS_GetMaxInMemoryBytes();
    CHECK(defaultLimit >= (uint64_t(256) << 20), "the default limit is generous");

    // 300 KB that compress to next to nothing: the size is in the content,
    // not in the archive.
    const std::vector<uint8_t> large(300 * 1024, 0x41);
    const std::string archivePath = (outDir / "limit.zip").string();
    {
        VirtualFSLibArchiveProvider writer;
        const bool built = writer.CreateArchive(archivePath) == VirtualFSResult::Ok &&
                           writer.AddFromMemory("large.bin", large) == VirtualFSResult::Ok &&
                           writer.AddFromMemory("small.txt", std::vector<uint8_t>{'o', 'k'}) ==
                                   VirtualFSResult::Ok &&
                           writer.Finalize() == VirtualFSResult::Ok;
        if (!built) {
            std::printf("  FAIL  could not build limit.zip\n");
            return 1;
        }
    }

    // --- 1. An archive entry -------------------------------------------------
    {
        VirtualFSLibArchiveProvider reader;
        CHECK(reader.Open(archivePath) == VirtualFSResult::Ok, "archive opens");
        std::vector<uint8_t> got;
        CHECK(reader.ReadFile("large.bin", got) == VirtualFSResult::Ok && got == large,
              "entry read whole under the default limit");

        VirtualFS_SetMaxInMemoryBytes(64 * 1024);
        CHECK(VirtualFS_GetMaxInMemoryBytes() == 64 * 1024, "limit set");
        got.assign(8, 0x7F);
        CHECK(reader.ReadFile("large.bin", got) == VirtualFSResult::OutOfMemory,
              "entry above the limit answers OutOfMemory");
        CHECK(got.empty(), "and leaves nothing in the buffer");
        CHECK(!reader.GetLastError().empty(), "and says why");
        CHECK(reader.ReadFile("small.txt", got) == VirtualFSResult::Ok && got.size() == 2,
              "an entry below the limit still reads");

        VirtualFS_SetMaxInMemoryBytes(0);
        CHECK(VirtualFS_GetMaxInMemoryBytes() == defaultLimit, "0 restores the default");
        CHECK(reader.ReadFile("large.bin", got) == VirtualFSResult::Ok && got == large,
              "entry reads again once the limit is back");
    }

    // --- 2. and 3. A compressed buffer ---------------------------------------
    if (VirtualFS_IsCompressionMethodAvailable(VirtualFSCompressionMethod::Deflate)) {
        std::vector<uint8_t> packed, got;
        CHECK(VirtualFS_CompressBuffer(large.data(), large.size(), packed,
                                       VirtualFSCompressionMethod::Deflate) == VirtualFSResult::Ok &&
              packed.size() < 4096, "300 KB of one byte deflate to under 4 KB");
        CHECK(VirtualFS_DecompressBuffer(packed, got) == VirtualFSResult::Ok && got == large,
              "buffer decompresses under the default limit");
        // A hint no input of this size could honour: believed only so far.
        CHECK(VirtualFS_DecompressBuffer(packed.data(), packed.size(), got,
                                         VirtualFSCompressionMethod::Deflate,
                                         static_cast<size_t>(defaultLimit)) == VirtualFSResult::Ok &&
              got == large, "an absurd size hint is not allocated");

        VirtualFS_SetMaxInMemoryBytes(64 * 1024);
        got.assign(8, 0x7F);
        CHECK(VirtualFS_DecompressBuffer(packed, got) == VirtualFSResult::OutOfMemory,
              "buffer above the limit answers OutOfMemory");
        CHECK(got.empty(), "and leaves nothing in the output");
        VirtualFS_SetMaxInMemoryBytes(0);

        // --- 4. One call's own limit -----------------------------------------
        CHECK(VirtualFS_DecompressBuffer(packed.data(), packed.size(), got,
                                         VirtualFSCompressionMethod::Deflate, 0,
                                         64 * 1024) == VirtualFSResult::OutOfMemory &&
              got.empty(), "a call's maxBytes below the content answers OutOfMemory");
        CHECK(VirtualFS_DecompressBuffer(packed, got) == VirtualFSResult::Ok && got == large,
              "and does not outlive the call");
        CHECK(VirtualFS_DecompressBuffer(packed, got, VirtualFSCompressionMethod::Deflate, 0,
                                         large.size()) == VirtualFSResult::Ok && got == large,
              "a call's maxBytes of exactly the content is enough");
        VirtualFS_SetMaxInMemoryBytes(64 * 1024);
        CHECK(VirtualFS_DecompressBuffer(packed, got, VirtualFSCompressionMethod::Deflate, 0,
                                         uint64_t(1) << 30) == VirtualFSResult::OutOfMemory,
              "a call's maxBytes lowers the process limit, never raises it");
        VirtualFS_SetMaxInMemoryBytes(0);
    } else {
        std::printf("  SKIP  deflate not built in - buffer checks skipped\n");
    }

    fs::remove_all(outDir, ec);
    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures,
                failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
