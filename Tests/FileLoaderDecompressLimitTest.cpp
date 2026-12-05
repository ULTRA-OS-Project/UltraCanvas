// Tests/FileLoaderDecompressLimitTest.cpp
// UltraCanvasFileLoader::SetMaxDecompressedBytes: LoadFile unpacks a .gz it
// is handed, and a few kilobytes of .gz can hold gigabytes. With a limit set,
// a file that unpacks beyond it is refused (not handed over compressed, not
// half unpacked); one within it loads; 0 puts the default back; and a file
// read with autoDecompress off is not concerned.
//
// Usage: FileLoaderDecompressLimitTest [out-dir]
// Exit code 0 when every check passes.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasPathUtf8.h"

#include <zlib.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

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
    const fs::path outDir = (argc > 1) ? PathFromUtf8(argv[1]) : fs::path("fileloader-limit-out");
    std::error_code ec;
    fs::create_directories(outDir, ec);
    const fs::path gzPath = outDir / "large.txt.gz";

    std::printf("FileLoader decompression limit test\n");

    // 300 KB of one letter: about 300 bytes of gzip.
    const std::vector<uint8_t> large(300 * 1024, 'A');
    {
        gzFile gz = gzopen(PathToUtf8(gzPath).c_str(), "wb9");
        if (!gz || gzwrite(gz, large.data(), static_cast<unsigned>(large.size())) <= 0) {
            std::printf("  FAIL  could not write the .gz\n");
            return 1;
        }
        gzclose(gz);
    }
    const std::string path = PathToUtf8(gzPath);
    const auto packedSize = fs::file_size(gzPath, ec);
    CHECK(packedSize > 0 && packedSize < 4096, "300 KB gzip to under 4 KB");

    CHECK(UltraCanvasFileLoader::GetMaxDecompressedBytes() == 0, "no limit of its own by default");
    auto whole = UltraCanvasFileLoader::LoadFile(path);
    if (whole.success && whole.decompressedFrom.empty()) {
        // Built without VirtualFS: LoadFile does not unpack, nothing to limit.
        std::printf("  SKIP  this build does not decompress on load\n");
        fs::remove_all(outDir, ec);
        return 0;
    }
    CHECK(whole.success && whole.bytes == large && whole.decompressedFrom == "GZIP",
          "unpacked whole without a limit");

    UltraCanvasFileLoader::SetMaxDecompressedBytes(64 * 1024);
    CHECK(UltraCanvasFileLoader::GetMaxDecompressedBytes() == 64 * 1024, "limit set");
    auto refused = UltraCanvasFileLoader::LoadFile(path);
    CHECK(!refused.success, "a file that unpacks beyond the limit is not loaded");
    CHECK(refused.bytes.empty(), "neither compressed nor half unpacked");
    CHECK(!refused.error.empty(), "and the result says why");

    auto raw = UltraCanvasFileLoader::LoadFile(path, false);
    CHECK(raw.success && raw.bytes.size() == packedSize,
          "read as it is on disk, the limit does not apply");

    UltraCanvasFileLoader::SetMaxDecompressedBytes(large.size());
    auto exact = UltraCanvasFileLoader::LoadFile(path);
    CHECK(exact.success && exact.bytes == large, "a limit of exactly the content is enough");

    UltraCanvasFileLoader::SetMaxDecompressedBytes(0);
    auto again = UltraCanvasFileLoader::LoadFile(path);
    CHECK(again.success && again.bytes == large, "0 puts the default back");

    fs::remove_all(outDir, ec);
    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures,
                failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
