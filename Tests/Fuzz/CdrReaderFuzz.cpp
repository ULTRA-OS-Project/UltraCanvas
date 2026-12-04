// Tests/Fuzz/CdrReaderFuzz.cpp
// Fuzz target: the CorelDRAW reader - the CDR plug-in's parse
// (UltraCanvasCDRPlugin::ParseCDRMemory), which is libcdr reading the file
// and the plug-in's painter recording what libcdr found as pages of draw
// commands. A .cdr is somebody else's file, and the libcdr under the plug-in
// is the patched copy in third_party/libcdr (bitmap alpha masks, PowerClip):
// those patches are read by no fuzzer but this one.
//
// The input is the .cdr (or .cmx) as it is on disk: a RIFF file up to
// version X3, a zip of one from X4 on.
//
// Needs the CDR plug-in, so it runs as a deterministic smoke test
// (FuzzSmokeMain.cpp) from the main build; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "../../UltraCanvas/Plugins/Vector/CDR/UltraCanvasCDRPlugin.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace UltraCanvas;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const std::vector<uint8_t> input(data, data + size);
    (void)UltraCanvasCDRPlugin::ParseCDRMemory(input);
    return 0;
}
