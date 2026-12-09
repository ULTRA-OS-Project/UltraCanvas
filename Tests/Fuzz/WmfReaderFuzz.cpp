// Tests/Fuzz/WmfReaderFuzz.cpp
// Fuzz target: the Windows Metafile reader (UltraCanvasWMFReader.cpp) - the
// 16-bit format, with or without the placeable header. A record is a size in
// words, a function number and parameters the reader must not believe:
// polygon counts, a DIB's header and palette, object-table slots.
//
// The input is the .wmf as it is on disk.
//
// Built with the Vector plug-in from the main build, as a deterministic smoke
// test (FuzzSmokeMain.cpp), and from the reader's sources alone as a
// libFuzzer binary; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "../../UltraCanvas/Plugins/Vector/UltraCanvasMetafileConverters.h"

#include <cstddef>
#include <cstdint>
#include <string>

using namespace UltraCanvas::VectorConverter;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const std::string input(reinterpret_cast<const char*>(data), size);
    ConversionOptions options;
    options.WarningCallback = [](const std::string&) {};
    (void)WMFConverter().ImportFromString(input, options);
    return 0;
}
