// Tests/Fuzz/EmfPlusFuzz.cpp
// Fuzz target: the EMF+ player (UltraCanvasEMFPlus.cpp) - GDI+'s own records,
// which an .emf carries inside its comment records: brushes, pens, paths and
// fonts as numbered objects (some sent in parts), then the drawing that names
// them by number, with counts of points and of rectangles.
//
// The input is the EMF+ records alone, as they follow the "EMF+" identifier
// in a comment. Through EmfReaderFuzz the fuzzer has to rebuild that comment
// around every change, and measured over its corpus it reached 1.5 % of this
// file's lines; here every byte it changes is an EMF+ byte.
//
// Built with the Vector plug-in from the main build, as a deterministic smoke
// test (FuzzSmokeMain.cpp), and from the reader's sources alone as a
// libFuzzer binary; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "../../UltraCanvas/Plugins/Vector/UltraCanvasEMFPlus.h"

#include <cstddef>
#include <cstdint>
#include <memory>

using namespace UltraCanvas;
using namespace UltraCanvas::VectorConverter;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    size_t kept = 0;
    EmfPlusPlayer player(72.0 / 96.0, Rect2Dd(0, 0, 595, 842),
                         [&kept](std::shared_ptr<VectorStorage::VectorElement>) { ++kept; });
    // The reader's own order: a comment's records, the GDI record after
    // them, the end of the file.
    player.Play(data, size);
    (void)player.GdiDraws();
    player.Finish();
    (void)player.SawEmfPlus();
    (void)player.Report();
    return 0;
}
