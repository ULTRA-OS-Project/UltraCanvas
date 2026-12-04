// Tests/Fuzz/EpsReaderFuzz.cpp
// Fuzz target: the EPS plug-in's PostScript interpreter. An .eps is a
// program, and the file decides what it does: loops, recursion through
// procedures, strings and arrays of any length, filters (ASCII85, hex,
// run-length, Flate) around image data, a DOS binary header with offsets.
// Loading interprets the program once for its diagnostics; rendering
// interprets it again against a small page.
//
// The input is the .eps as it is on disk.
//
// Needs the main build (the EPS plug-in and the renderer), where it is a deterministic smoke test
// (FuzzSmokeMain.cpp) and, with ULTRACANVAS_BUILD_FUZZERS, a libFuzzer
// binary; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "../../UltraCanvas/Plugins/Vector/EPS/UltraCanvasEPSPlugin.h"

#include <cstddef>
#include <cstdint>

using namespace UltraCanvas;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    EPSDocument document;
    if (!document.LoadFromMemory(data, size)) return 0;
    if (auto context = CreateRenderContext(Size2Di(64, 64), nullptr)) {
        document.Render(context.get(), 0.1f);
    }
    return 0;
}
