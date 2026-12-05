// Tests/XARInflateLimitTest.cpp
// A Xar file's compressed section is inflated into memory, and deflate packs
// a thousand to one: 16 MiB of zeros are 16 KB of file. The reader stops at
// the in-memory limit (VirtualFS_GetMaxInMemoryBytes where VirtualFS is in
// the build) rather than growing its buffer for as long as the stream goes
// on. This test hands it such a section below and above a lowered limit.
//
// Usage: XARInflateLimitTest
// Exit code 0 when every check passes.
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "Vector/UltraCanvasXARConverter.h"

#ifdef ULTRACANVAS_HAS_VIRTUALFS
#include <VirtualFS/VirtualFSCompression.h>
#endif

#include <zlib.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace UltraCanvas::VectorConverter;

static int failures = 0;

#define CHECK(cond, msg)                                                    \
    do {                                                                    \
        if (cond) {                                                         \
            std::printf("  PASS  %s\n", msg);                               \
        } else {                                                            \
            std::printf("  FAIL  %s (line %d)\n", msg, __LINE__);           \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

static void PutU32(std::string& out, uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) out.push_back(static_cast<char>(value >> shift));
}

// The file header, a start-of-compression record, and `plainSize` zero bytes
// as raw deflate - which read, inflated, as records of tag 0 and size 0.
static std::string XarWithCompressedZeros(size_t plainSize) {
    std::string file;
    PutU32(file, 0x41524158);   // "XARA"
    PutU32(file, 0x0A0DA3A3);
    PutU32(file, 30);           // TAG_STARTCOMPRESSION
    PutU32(file, 4);
    PutU32(file, 0);            // version and type

    const std::vector<uint8_t> plain(plainSize, 0);
    std::vector<uint8_t> packed(compressBound(static_cast<uLong>(plainSize)) + 64);
    z_stream stream;
    std::memset(&stream, 0, sizeof(stream));
    deflateInit2(&stream, 9, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
    stream.next_in = const_cast<uint8_t*>(plain.data());
    stream.avail_in = static_cast<uInt>(plain.size());
    stream.next_out = packed.data();
    stream.avail_out = static_cast<uInt>(packed.size());
    deflate(&stream, Z_FINISH);
    file.append(reinterpret_cast<const char*>(packed.data()), stream.total_out);
    deflateEnd(&stream);
    return file;
}

static bool Import(const std::string& file, bool& overLimit) {
    overLimit = false;
    ConversionOptions options;
    options.WarningCallback = [&](const std::string& warning) {
        if (warning.find("in-memory limit") != std::string::npos) overLimit = true;
    };
    return XARConverter().ImportFromString(file, options) != nullptr;
}

int main() {
    std::printf("Xar inflate limit test\n");

    const size_t plainSize = size_t(16) << 20;
    const std::string file = XarWithCompressedZeros(plainSize);
    CHECK(file.size() < 64 * 1024, "16 MiB of zeros are under 64 KB of file");

    bool overLimit = false;
    (void)Import(file, overLimit);
    CHECK(!overLimit, "inflated whole under the default limit");

#ifdef ULTRACANVAS_HAS_VIRTUALFS
    VirtualFS::VirtualFS_SetMaxInMemoryBytes(size_t(1) << 20);
    const bool loaded = Import(file, overLimit);
    CHECK(overLimit, "a section that inflates beyond the limit is refused, and says so");
    CHECK(!loaded, "and the file does not load");

    VirtualFS::VirtualFS_SetMaxInMemoryBytes(plainSize);
    (void)Import(file, overLimit);
    CHECK(!overLimit, "a limit of exactly the section is enough");

    VirtualFS::VirtualFS_SetMaxInMemoryBytes(0);
    (void)Import(file, overLimit);
    CHECK(!overLimit, "and it inflates again once the limit is back");
#else
    std::printf("  SKIP  no VirtualFS in this build - the limit cannot be lowered\n");
#endif

    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures,
                failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
