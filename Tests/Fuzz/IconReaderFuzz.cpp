// Tests/Fuzz/IconReaderFuzz.cpp
// Fuzz target: the icon decoder (UltraCanvasIconResource.cpp,
// DecodeIconFileBytes) - an .ico's directory and its BMP or PNG pictures, an
// .icns's chunks with their packed and PNG pictures. The file display
// decodes these for every icon file and program in a folder, so it reads
// whatever was downloaded: directory offsets and sizes, a bitmap header's
// width, height, depth and palette, the run lengths of a packed picture.
//
// The input is the icon file as it is on disk.
//
// Needs the main build (the core library: the decoder returns a pixmap), where it is a deterministic smoke test
// (FuzzSmokeMain.cpp) and, with ULTRACANVAS_BUILD_FUZZERS, a libFuzzer
// binary; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "UltraCanvasIconResource.h"
#include "UltraCanvasImage.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace UltraCanvas;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    // The image library is started once, as an application starts it: a PNG
    // inside an icon is decoded by it.
    static const bool started = (UCImage::InitializeImageSubsysterm("IconReaderFuzz"), true);
    (void)started;
    const std::vector<uint8_t> input(data, data + size);
    (void)DecodeIconFileBytes(input, 32);
    (void)DecodeIconFileBytes(input, 256);
    return 0;
}
