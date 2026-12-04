// Tests/Fuzz/OdgReaderFuzz.cpp
// Fuzz target: the OpenDocument Drawing reader (UltraCanvasODGReader.cpp).
// The input is either form the reader takes: the flat XML of a .fodg, or the
// zip package of an .odg / .otg. Past the XML parser it is the reader's own
// work - style inheritance, enhanced-geometry paths and their equations
// (which may refer to each other), transforms, gradients, embedded pictures.
//
// Needs the main build (the Vector plug-in: the ODG writer in the same class draws a
// thumbnail and brings the renderer with it), where it is a deterministic smoke test
// (FuzzSmokeMain.cpp) and, with ULTRACANVAS_BUILD_FUZZERS, a libFuzzer
// binary; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "../../UltraCanvas/Plugins/Vector/UltraCanvasODGConverter.h"

#include <cstddef>
#include <cstdint>
#include <string>

using namespace UltraCanvas::VectorConverter;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const std::string input(reinterpret_cast<const char*>(data), size);
    ConversionOptions options;
    options.WarningCallback = [](const std::string&) {};
    (void)ODGConverter().ImportFromString(input, options);
    return 0;
}
