// Tests/Fuzz/AiReaderFuzz.cpp
// Fuzz target: the Adobe Illustrator reader (UltraCanvasAIReader.cpp). A .ai
// is somebody else's file - a logo from a customer, a download - and both of
// its halves are read by code of our own: the PDF container the private data
// streams are found in (object references, filters, inflate), and the art
// language in them (a PostScript-like operand stack, paths, colours, groups).
//
// The input is a .ai as it is on disk: a PDF-based one ("%PDF-") or a legacy
// one ("%!PS"). Anything else is taken to be the art language alone and gets
// the legacy header, so mutations that damage the first bytes still reach the
// parser instead of ending at "not an Adobe Illustrator file".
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
    std::string input(reinterpret_cast<const char*>(data), size);
    if (input.compare(0, 5, "%PDF-") != 0 && input.compare(0, 4, "%!PS") != 0)
        input.insert(0, "%!PS-Adobe-3.0\n");
    // The warnings are part of what a file makes the reader do: taken, as an
    // application takes them, and dropped.
    ConversionOptions options;
    options.WarningCallback = [](const std::string&) {};
    (void)AIConverter().ImportFromString(input, options);
    return 0;
}
