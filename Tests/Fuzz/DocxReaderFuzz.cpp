// Tests/Fuzz/DocxReaderFuzz.cpp
// Fuzz target: the Word 2007+ reader (UCWordDocumentIO over
// Plugins/Documents/Word/UltraCanvasDocxFormat.cpp) - styles, lists, tables,
// fields, comments, notes, headers, DrawingML and VML shapes, charts, maths.
// A .docx is somebody else's file - a mail attachment, a download.
//
// The input is the package's parts, each under a line with its name
// (FuzzParts.h); the target makes the package of them, so mutations land on
// the XML rather than on the deflated bytes. An input that names no part is
// word/document.xml alone. One that is a zip or a compound file already (a
// password-protected document is one) is read as it is.
//
// Needs no UI: a deterministic smoke test (FuzzSmokeMain.cpp) in every build,
// a libFuzzer binary with ULTRACANVAS_BUILD_FUZZERS; see Tests/Fuzz/README.md.
// Author: UltraCanvas Framework

#include "WordPackageFuzz.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static const UltraCanvasFuzz::FuzzScratchFile scratch(".docx");
    UltraCanvasFuzz::FuzzWordPackage(data, size, scratch, "word/document.xml");
    return 0;
}
