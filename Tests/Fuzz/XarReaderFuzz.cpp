// Tests/Fuzz/XarReaderFuzz.cpp
// Fuzz target: the Xara reader - the XAR plug-in's XARDocument, reached the
// way a file is (XARConverter::ImportFromString). A .xar is a stream of
// tagged records, most of it zlib-compressed: record sizes, path verb and
// coordinate counts, bitmap and colour references by number, a tree whose
// depth the file decides.
//
// The input is the .xar as it is on disk.
//
// Needs the main build (the Vector and XAR plug-ins), where it is a deterministic smoke test
// (FuzzSmokeMain.cpp) and, with ULTRACANVAS_BUILD_FUZZERS, a libFuzzer
// binary; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "../../UltraCanvas/Plugins/Vector/UltraCanvasXARConverter.h"

#include <cstddef>
#include <cstdint>
#include <string>

using namespace UltraCanvas::VectorConverter;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const std::string input(reinterpret_cast<const char*>(data), size);
    ConversionOptions options;
    options.WarningCallback = [](const std::string&) {};
    (void)XARConverter().ImportFromString(input, options);
    return 0;
}
