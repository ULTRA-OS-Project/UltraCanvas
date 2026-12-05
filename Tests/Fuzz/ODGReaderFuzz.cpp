// Tests/Fuzz/ODGReaderFuzz.cpp
// Fuzz target: the OpenDocument Drawing reader (ReadODGDocument in
// UltraCanvasODGReader.cpp) and the ZIP package reader under it
// (UltraCanvasZipPackage). An .odg is somebody else's file: a mail
// attachment, a download.
//
// The input is a package (.odg) or a flat XML document (.fodg); the seeds in
// corpus/odg are both, made by the framework's ODG writer.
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
#include "UltraCanvasODGConverter.h"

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
        return UCImage::InitializeImageSubsysterm("ODGReaderFuzz");
    }();
    (void)ready;
    VectorConverter::ConversionOptions options;
    options.WarningCallback = [](const std::string&) {};
    auto document = VectorConverter::ReadODGDocument(std::string(reinterpret_cast<const char*>(data), size), options);
    if (document) (void)document->Size;
    return 0;
}
