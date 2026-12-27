// Tests/Fuzz/DwgReaderFuzz.cpp
// Fuzz target: the native DWG decoder (UltraCanvasDWGDecoder.cpp). A .dwg is
// somebody else's file, and all of it is offsets, sizes and bit-coded counts:
// the section locators, the R2004+ page map and its LZ77 pages, the R2007
// Reed-Solomon pages, the object map, the handles one object names another
// by.
//
// The input is the .dwg as it is on disk. What the decoder makes of it - a
// drawing as DXF text - then goes through the DXF reader, as it does when a
// drawing is opened.
//
// This is DWGConverter::ImportFromString without its last resort: for a file
// the decoder declines, the converter looks for LibreDWG's dwg2dxf and runs
// it on a copy. That is a process per input and somebody else's reader, so
// the target calls the two steps of our own itself.
//
// Built with the Vector plug-in from the main build, as a deterministic smoke
// test (FuzzSmokeMain.cpp), and from the reader's sources alone as a
// libFuzzer binary; see Tests/Fuzz/README.md.
// Version: 1.0.1 - a block reference budget of 20,000 elements
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework

#include "../../UltraCanvas/Plugins/Vector/UltraCanvasCADConverters.h"
#include "../../UltraCanvas/Plugins/Vector/UltraCanvasDWGDecoder.h"

#include <cstddef>
#include <cstdint>
#include <string>

using namespace UltraCanvas::VectorConverter;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const std::string input(reinterpret_cast<const char*>(data), size);
    if (!DWGDecoderSupportsVersion(input)) return 0;
    const auto warn = [](const std::string&) {};
    const DWGDecodeResult decoded = DecodeDWG(input, warn);
    if (!decoded.ok || decoded.dxf.empty()) return 0;
    ConversionOptions options;
    options.WarningCallback = warn;
    // Far below an application's 500,000: what block references may draw sets
    // how long and how large one run can be, and the fuzzer's limits are ten
    // seconds and two gigabytes under the sanitizers.
    options.MaxBlockReferenceElements = 20000;
    (void)DXFConverter().ImportFromString(decoded.dxf, options);
    return 0;
}
