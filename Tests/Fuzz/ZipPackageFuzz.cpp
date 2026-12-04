// Tests/Fuzz/ZipPackageFuzz.cpp
// Fuzz target: the zip package reader (UCZipPackageReader, over the bundled
// miniz) - what every packaged document is opened with: .odg, .docx, .xlsx,
// .pptx, .epub. The central directory's offsets, names and sizes are the
// file's word; each entry is listed and read the way a document reader does.
//
// The input is the package as it is on disk.
//
// Built in the main build as a deterministic smoke test (FuzzSmokeMain.cpp)
// and on its own as a libFuzzer binary; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "UltraCanvasZipPackage.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace UltraCanvas;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    UCZipPackageReader package;
    if (!package.OpenFromMemory(std::vector<uint8_t>(data, data + size))) return 0;
    std::vector<uint8_t> content;
    for (const std::string& name : package.EntryNames()) {
        (void)package.HasEntry(name);
        (void)package.ReadEntry(name, content);
    }
    return 0;
}
