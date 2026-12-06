// Tests/DecompressLimitTest.cpp
// The in-memory limit (VirtualFS_SetMaxDecompressedSize /
// UltraCanvasFileLoader::SetMaxDecompressedSize): a small stream that
// inflates past it is refused with TooLarge instead of growing a buffer until
// the process dies.
//
//   1. Each buffer codec built in (Deflate, Zstandard, LZ4, Brotli): 1 MiB of
//      zeros compressed to a few hundred bytes decodes under the default,
//      is TooLarge under a 64 KiB limit, and decodes again at exactly 1 MiB.
//   2. An archive entry larger than the limit (a ZIP read through
//      VirtualFS_ReadFile) is TooLarge; a small entry beside it still reads.
//   3. UltraCanvasFileLoader::LoadFile of a zlib-compressed file over the limit fails with an
//      error naming the limit and no bytes; under it, it decompresses.
//   4. The file loader and VirtualFS share one limit; 0 restores 2 GiB.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasPathUtf8.h"
#include "VirtualFS/VirtualFS.h"
#include "VirtualFS/VirtualFSCompression.h"
#include "VirtualFSTestZip.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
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

static const size_t kPlainSize = size_t(1) << 20;   // 1 MiB of zeros
static const size_t kSmallLimit = size_t(64) << 10; // 64 KiB

static void CheckCodec(VirtualFSCompressionMethod method, const char* name) {
    if (!VirtualFS_IsCompressionMethodAvailable(method)) {
        std::printf("  SKIP  %s not built in\n", name);
        return;
    }
    const std::vector<uint8_t> plain(kPlainSize, 0);
    std::vector<uint8_t> packed;
    const bool compressed = VirtualFS_CompressBuffer(plain, packed, method) == VirtualFSResult::Ok;
    CHECK(compressed && packed.size() < kSmallLimit, (std::string(name) + ": 1 MiB packs small").c_str());
    if (!compressed) return;

    std::vector<uint8_t> out;
    VirtualFS_SetMaxDecompressedSize(0);
    CHECK(VirtualFS_DecompressBuffer(packed, out, method) == VirtualFSResult::Ok && out == plain,
          (std::string(name) + ": decodes under the default limit").c_str());

    VirtualFS_SetMaxDecompressedSize(kSmallLimit);
    out.assign(3, 7);
    const VirtualFSResult over = VirtualFS_DecompressBuffer(packed, out, method);
    CHECK(over == VirtualFSResult::TooLarge, (std::string(name) + ": TooLarge over a 64 KiB limit").c_str());
    CHECK(out.size() <= kSmallLimit, (std::string(name) + ": never holds more than the limit").c_str());

    // The size of the stream itself is the limit: still allowed.
    VirtualFS_SetMaxDecompressedSize(kPlainSize);
    CHECK(VirtualFS_DecompressBuffer(packed, out, method) == VirtualFSResult::Ok && out == plain,
          (std::string(name) + ": decodes with the limit at its exact size").c_str());
    VirtualFS_SetMaxDecompressedSize(0);
}

static bool WriteBytes(const fs::path& path, const std::vector<uint8_t>& bytes) {
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(f);
}

int main(int argc, char** argv) {
    const fs::path outDir = (argc > 1) ? UltraCanvas::PathFromUtf8(argv[1]) : fs::path("decompress-limit-out");
    std::error_code ec;
    fs::remove_all(outDir, ec);
    fs::create_directories(outDir, ec);

    std::printf("In-memory decompression limit test\n\n");

    // --- 4 (first): one limit, and its default -----------------------------
    CHECK(VirtualFS_GetMaxDecompressedSize() == kVirtualFSDefaultMaxDecompressedSize,
          "the limit starts at the default");
    CHECK(kVirtualFSDefaultMaxDecompressedSize == (size_t(1) << 31), "the default is 2 GiB");
    UltraCanvas::UltraCanvasFileLoader::SetMaxDecompressedSize(kSmallLimit);
    CHECK(VirtualFS_GetMaxDecompressedSize() == kSmallLimit, "the file loader sets VirtualFS's limit");
    VirtualFS_SetMaxDecompressedSize(3 * kSmallLimit);
    CHECK(UltraCanvas::UltraCanvasFileLoader::GetMaxDecompressedSize() == 3 * kSmallLimit,
          "the file loader reads VirtualFS's limit");
    UltraCanvas::UltraCanvasFileLoader::SetMaxDecompressedSize(0);
    CHECK(VirtualFS_GetMaxDecompressedSize() == kVirtualFSDefaultMaxDecompressedSize, "0 restores the default");

    // --- 1. Buffer codecs --------------------------------------------------
    CheckCodec(VirtualFSCompressionMethod::Deflate, "Deflate");
    CheckCodec(VirtualFSCompressionMethod::Zstd, "Zstandard");
    CheckCodec(VirtualFSCompressionMethod::LZ4, "LZ4");
    CheckCodec(VirtualFSCompressionMethod::Brotli, "Brotli");

    // --- 2. An archive entry over the limit --------------------------------
    {
        VirtualFSTestZip::ZipItem big;
        big.rawName = "big.bin";
        big.data.assign(kPlainSize, 'x');
        VirtualFSTestZip::ZipItem little;
        little.rawName = "small.txt";
        little.data = "hello";
        const std::string zip = VirtualFSTestZip::BuildZip({big, little});
        const fs::path zipPath = outDir / "limit.zip";
        {
            std::ofstream f(zipPath, std::ios::binary);
            f.write(zip.data(), static_cast<std::streamsize>(zip.size()));
        }
        VirtualFS_Initialize();
        const std::string base = UltraCanvas::PathToUtf8(zipPath);
        VirtualFS_SetMaxDecompressedSize(kSmallLimit);
        std::vector<uint8_t> data(5, 1);
        CHECK(VirtualFS_ReadFile(base + "/big.bin", data) == VirtualFSResult::TooLarge,
              "an archive entry over the limit is TooLarge");
        CHECK(data.empty(), "and hands back no bytes");
        CHECK(VirtualFS_ReadFile(base + "/small.txt", data) == VirtualFSResult::Ok &&
                  std::string(data.begin(), data.end()) == "hello",
              "a small entry beside it still reads");
        VirtualFS_SetMaxDecompressedSize(0);
        CHECK(VirtualFS_ReadFile(base + "/big.bin", data) == VirtualFSResult::Ok && data.size() == kPlainSize,
              "under the default the big entry reads whole");
        VirtualFS_Shutdown();
    }

    // --- 3. The file loader's transparent decompression ---------------------
    if (VirtualFS_IsCompressionMethodAvailable(VirtualFSCompressionMethod::Deflate)) {
        // VirtualFS writes Deflate in zlib framing (header 0x78), which the
        // loader detects by its magic bytes as it does gzip.
        const std::vector<uint8_t> plain(kPlainSize, 0);
        std::vector<uint8_t> packed;
        VirtualFS_CompressBuffer(plain, packed, VirtualFSCompressionMethod::Deflate);
        const fs::path packedPath = outDir / "zeros.bin.z";
        CHECK(WriteBytes(packedPath, packed), "wrote the compressed file");

        using UltraCanvas::UltraCanvasFileLoader;
        UltraCanvasFileLoader::SetMaxDecompressedSize(kSmallLimit);
        auto over = UltraCanvasFileLoader::LoadFile(UltraCanvas::PathToUtf8(packedPath));
        CHECK(!over.success, "LoadFile of a file over the limit fails");
        CHECK(over.bytes.empty(), "and returns no bytes, not the compressed ones");
        CHECK(over.error.find("in-memory limit") != std::string::npos, "the error names the limit");

        UltraCanvasFileLoader::SetMaxDecompressedSize(0);
        auto under = UltraCanvasFileLoader::LoadFile(UltraCanvas::PathToUtf8(packedPath));
        CHECK(under.success && under.bytes == plain, "under the default it decompresses");
        CHECK(!under.decompressedFrom.empty(), "and says what it decompressed from");
    } else {
        std::printf("  SKIP  file loader: Deflate not built in\n");
    }

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
