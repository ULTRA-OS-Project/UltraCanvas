// Tests/Fuzz/EPSReaderFuzz.cpp
// Fuzz target: the EPS reader (UltraCanvasEPSPlugin's EPSDocument): the DOS
// EPS binary header, the DSC comments, and the PostScript interpreter, which
// LoadFromMemory runs once without a render target to collect its
// diagnostics. A PostScript program is code from somebody else, with loops,
// procedures and a stack it must never trust.
//
// The seeds in corpus/eps are the shipped samples (media/vector/EPS) and two
// drawings the framework's EPS writer made.
//
// Built with the UltraCanvas library: a deterministic smoke test
// (FuzzSmokeMain.cpp) in the main build, and with ULTRACANVAS_BUILD_FUZZERS a
// libFuzzer binary whose reader sources are compiled again with the
// sanitizers; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasEPSPlugin.h"

#include <cstddef>
#include <cstdint>

using namespace UltraCanvas;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    EPSDocument document;
    if (document.LoadFromMemory(data, size)) (void)document.GetDiagnostics().tokenCount;
    return 0;
}
