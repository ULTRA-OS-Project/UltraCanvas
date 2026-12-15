// Tests/Fuzz/EmfReaderFuzz.cpp
// Fuzz target: the Enhanced Metafile reader (UltraCanvasEMFReader.cpp, and
// UltraCanvasEMFPlus.cpp for the EMF+ records inside comments). An .emf comes
// off the clipboard and out of office documents, and every record carries
// its own length, counts of points and polygons, offsets to a bitmap's
// header and bits, and handle numbers into an object table.
//
// The input is the .emf as it is on disk.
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
    (void)EMFConverter().ImportFromString(input, options);
    return 0;
}
