// Tests/Fuzz/IconReaderFuzz.cpp
// Fuzz target: the portable icon reader (UltraCanvasIconResource): .ico
// directories with their DIB and PNG frames, Apple .icns element lists with
// their run-length encoded renditions and masks, and the resource section of
// a PE binary (.exe, .dll). A file manager draws the icon of every program
// it lists, so every one of those files is read without being asked.
//
// An input that starts with "MZ" is a PE binary, which the reader takes only
// from a file: it is written to a temporary .exe (one per process) and read
// from there. Everything else goes to DecodeIconFileBytes. The seeds in
// corpus/icon are the ones IconResourceTest assembles (an .ico, an .icns and
// an .exe) and media/images/dice.ico.
//
// Built with the UltraCanvas library: a deterministic smoke test
// (FuzzSmokeMain.cpp) in the main build, and with ULTRACANVAS_BUILD_FUZZERS a
// libFuzzer binary whose reader sources are compiled again with the
// sanitizers; see Tests/Fuzz/README.md.
// Version: 1.0.1 - libvips runs with one worker (VIPS_CONCURRENCY)
// Version: 1.0.0
// Last Modified: 2026-12-06
// Author: UltraCanvas Framework

#include "UltraCanvasIconResource.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <process.h>
#define FUZZ_GETPID _getpid
#else
#include <unistd.h>
#define FUZZ_GETPID getpid
#endif

using namespace UltraCanvas;

namespace {
    std::filesystem::path PeScratchPath() {
        return std::filesystem::temp_directory_path() /
               ("ultracanvas-icon-fuzz-" + std::to_string(FUZZ_GETPID()) + ".exe");
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    // As a viewer of files from strangers would: a lower in-memory limit
    // (UltraCanvasFileLoader::SetMaxDecompressedSize) than the 2 GiB default,
    // so a size a header merely claims fails the read instead of the fuzzer.
    static const bool ready = [] {
        // One libvips worker: a fuzzer has to be deterministic, and with
        // several, a frame that fails to decode can stop the pool while
        // another worker is starting, which libvips answers with an
        // assertion (seen once in CI; the saved input replays clean).
#ifdef _WIN32
        _putenv_s("VIPS_CONCURRENCY", "1");
#else
        setenv("VIPS_CONCURRENCY", "1", 1);
#endif
        UltraCanvasFileLoader::SetMaxDecompressedSize(size_t(256) << 20);
        return UCImage::InitializeImageSubsysterm("IconReaderFuzz");
    }();
    (void)ready;
    if (size >= 2 && data[0] == 'M' && data[1] == 'Z') {
        static const std::filesystem::path scratch = PeScratchPath();
        static const bool cleanup = (std::atexit([] {
            std::error_code ec;
            std::filesystem::remove(PeScratchPath(), ec);
        }), true);
        (void)cleanup;
        {
            std::ofstream out(scratch, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
        }
        const std::string path = PathToUtf8(scratch);
        (void)LoadIconResource(path, 0, 32);    // the first icon
        (void)LoadIconResource(path, -1, 16);   // resource id 1
        return 0;
    }
    const std::vector<uint8_t> bytes(data, data + size);
    (void)DecodeIconFileBytes(bytes, 32);
    (void)DecodeIconFileBytes(bytes, 256);
    return 0;
}
