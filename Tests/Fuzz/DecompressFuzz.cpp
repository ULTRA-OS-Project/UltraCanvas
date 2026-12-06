// Tests/Fuzz/DecompressFuzz.cpp
// Fuzz target: the stream decompressors - UltraCanvasVirtualFSBridge's
// Decompress / DecompressAuto and VirtualFS_DecompressBuffer (deflate, gzip,
// Zstandard, LZ4). A compressed stream says how large it unpacks; the buffer
// it is unpacked into is sized by that.
//
// The first byte of the input picks the method, the rest is the stream.
// Methods the build has no library for answer "not available" and return.
//
// Built as a deterministic smoke test (FuzzSmokeMain.cpp) and as a libFuzzer
// binary, in the main build and on its own; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-06
// Author: UltraCanvas Framework

#include "UltraCanvasVirtualFSBridge.h"

#include <VirtualFS/VirtualFSCompression.h>

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace UltraCanvas;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    // Small enough that the fuzzer reaches the limit and sees it refuse.
    VirtualFS::VirtualFS_SetMaxDecompressedSize(32u << 20);
    if (size < 2) return 0;
    const uint8_t method = data[0];
    const std::vector<uint8_t> stream(data + 1, data + size);
    std::vector<uint8_t> out;

    switch (method % 8) {
        case 0:
            (void)UltraCanvasVirtualFSBridge::DecompressAuto(stream, out);
            break;
        case 1:
            (void)UltraCanvasVirtualFSBridge::Decompress(stream, out, UCVFSCompressionType::Deflate);
            break;
        case 2:
            (void)UltraCanvasVirtualFSBridge::Decompress(stream, out, UCVFSCompressionType::GZIP);
            break;
        case 3:
            (void)UltraCanvasVirtualFSBridge::Decompress(stream, out, UCVFSCompressionType::Zstd);
            break;
        case 4:
            // LZ4 blocks carry no size: the caller names the one it expects.
            (void)UltraCanvasVirtualFSBridge::Decompress(stream, out, UCVFSCompressionType::LZ4,
                                                         size_t(method) * 64 + 1);
            break;
        case 5:
            (void)VirtualFS::VirtualFS_DecompressBuffer(stream.data(), stream.size(), out,
                                                        VirtualFS::VirtualFSCompressionMethod::Auto);
            break;
        case 6:
            (void)VirtualFS::VirtualFS_DecompressBuffer(stream.data(), stream.size(), out,
                                                        VirtualFS::VirtualFSCompressionMethod::Zstd);
            break;
        default:
            (void)VirtualFS::VirtualFS_DecompressBuffer(stream.data(), stream.size(), out,
                                                        VirtualFS::VirtualFSCompressionMethod::LZ4);
            break;
    }
    return 0;
}
