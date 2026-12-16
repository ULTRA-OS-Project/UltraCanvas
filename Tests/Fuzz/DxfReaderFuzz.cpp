// Tests/Fuzz/DxfReaderFuzz.cpp
// Fuzz target: the DXF reader (UltraCanvasDXFReader.cpp). A .dxf is somebody
// else's file - a plan from an architect, a part from a supplier - and its
// tagged text is counts, handles and block names the reader must never
// trust: a vertex count, a spline's knots, a hatch's boundary paths, an
// INSERT of a block that inserts itself.
//
// The input is the .dxf as it is on disk. The same reader is the second half
// of every .dwg (DwgReaderFuzz.cpp), which reaches it with the text the DWG
// decoder wrote.
//
// Built with the Vector plug-in from the main build, as a deterministic smoke
// test (FuzzSmokeMain.cpp), and from the reader's sources alone as a
// libFuzzer binary; see Tests/Fuzz/README.md.
// Version: 1.0.1 - a block reference budget of 20,000 elements
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework

#include "../../UltraCanvas/Plugins/Vector/UltraCanvasCADConverters.h"

#include <cstddef>
#include <cstdint>
#include <string>

using namespace UltraCanvas::VectorConverter;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const std::string input(reinterpret_cast<const char*>(data), size);
    ConversionOptions options;
    options.WarningCallback = [](const std::string&) {};
    // Far below an application's 500,000: what block references may draw sets
    // how long and how large one run can be, and the fuzzer's limits are ten
    // seconds and two gigabytes under the sanitizers.
    options.MaxBlockReferenceElements = 20000;
    (void)DXFConverter().ImportFromString(input, options);
    return 0;
}
