// Tests/Fuzz/OdtReaderFuzz.cpp
// Fuzz target: the OpenDocument text reader (UCWordDocumentIO over
// Plugins/Documents/Word/UltraCanvasOdtFormat.cpp) - styles, lists, tables,
// notes, comments, changes, page styles, frames and drawn shapes, chart
// objects (UltraCanvasOdfChart.cpp), MathML formulas and the description of
// an encrypted package (UltraCanvasOdfEncryption.cpp).
// An .odt is somebody else's file - a mail attachment, a download.
//
// The input is the package's parts, each under a line with its name
// (FuzzParts.h); the target makes the package of them, so mutations land on
// the XML rather than on the deflated bytes. An input that names no part is
// content.xml alone. One that is a zip already is read as it is.
//
// Needs no UI: a deterministic smoke test (FuzzSmokeMain.cpp) in every build,
// a libFuzzer binary with ULTRACANVAS_BUILD_FUZZERS; see Tests/Fuzz/README.md.
// Author: UltraCanvas Framework

#include "WordPackageFuzz.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static const UltraCanvasFuzz::FuzzScratchFile scratch(".odt");
    UltraCanvasFuzz::FuzzWordPackage(data, size, scratch, "content.xml");
    return 0;
}
