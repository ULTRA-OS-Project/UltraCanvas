// Tests/Fuzz/CDRReaderFuzz.cpp
// Fuzz target: the CorelDRAW reader - the patched libcdr in third_party/libcdr
// and the CDR plug-in's painter that turns what it reports into pages
// (UltraCanvasCDRPlugin::ParseCDRMemory). A .cdr is somebody else's file: a
// download, a mail attachment, a file on a borrowed disk.
//
// The seeds in corpus/cdr are drawings the framework's CDR writer made, so
// the mutations start from files the reader understands.
//
// Built with the UltraCanvas library: a deterministic smoke test
// (FuzzSmokeMain.cpp) in the main build, and with ULTRACANVAS_BUILD_FUZZERS a
// libFuzzer binary whose reader sources are compiled again with the
// sanitizers; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasCDRPlugin.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImage.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace UltraCanvas;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    // As a viewer of files from strangers would: a lower in-memory limit
    // (UltraCanvasFileLoader::SetMaxDecompressedSize) than the 2 GiB default,
    // so a size a header merely claims fails the read instead of the fuzzer.
    static const bool ready = [] {
        UltraCanvasFileLoader::SetMaxDecompressedSize(size_t(256) << 20);
        return UCImage::InitializeImageSubsysterm("CDRReaderFuzz");
    }();
    (void)ready;
    const std::vector<uint8_t> input(data, data + size);
    auto document = UltraCanvasCDRPlugin::ParseCDRMemory(input);
    if (document) (void)document->GetPageCount();
    return 0;
}
