// Tests/Fuzz/XARReaderFuzz.cpp
// Fuzz target: the Xara reader (UltraCanvasXARPlugin's XARDocument: records,
// compressed sections, bitmaps, text, moulds, blends) and the conversion of
// what it read into the vector model (XARConverter::ImportFromString). A .xar
// or .web file is somebody else's: a download, a mail attachment.
//
// The seeds in corpus/xar are drawings the framework's XAR writer made - one
// of plain shapes and text, one of pictures and crops.
//
// Built with the UltraCanvas library: a deterministic smoke test
// (FuzzSmokeMain.cpp) in the main build, and with ULTRACANVAS_BUILD_FUZZERS a
// libFuzzer binary whose reader sources are compiled again with the
// sanitizers; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasXARConverter.h"

#include <cstddef>
#include <cstdint>
#include <string>

using namespace UltraCanvas;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    // As a viewer of files from strangers would: a lower in-memory limit
    // (UltraCanvasFileLoader::SetMaxDecompressedSize) than the 2 GiB default,
    // so a size a header merely claims fails the read instead of the fuzzer.
    static const bool ready = [] {
        UltraCanvasFileLoader::SetMaxDecompressedSize(size_t(256) << 20);
        return UCImage::InitializeImageSubsysterm("XARReaderFuzz");
    }();
    (void)ready;
    VectorConverter::XARConverter converter;
    VectorConverter::ConversionOptions options;
    options.WarningCallback = [](const std::string&) {};
    auto document = converter.ImportFromString(std::string(reinterpret_cast<const char*>(data), size), options);
    if (document) (void)document->Size;
    return 0;
}
