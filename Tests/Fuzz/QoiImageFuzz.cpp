// Tests/Fuzz/QoiImageFuzz.cpp
// Fuzz target: the QOI image decoder (libspecific/Cairo/qoi.cpp), which the
// image loader calls on a .qoi's bytes and the pixmap cache on its own
// blobs. The header names a width, a height and a channel count, and the
// decoder allocates and fills what they say.
//
// The input is the .qoi as it is on disk; it is decoded as the file has it
// and as RGBA.
//
// Built in the main build as a deterministic smoke test (FuzzSmokeMain.cpp)
// and on its own as a libFuzzer binary; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework

#include "../../UltraCanvas/libspecific/Cairo/qoi.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size > 0x7fffffff) return 0;
    for (int channels : {0, 4}) {
        qoi_desc description;
        std::free(qoi_decode(data, static_cast<int>(size), &description, channels));
    }
    return 0;
}
