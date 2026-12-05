// Tests/VirtualFSBridgeChmTest.cpp
// UltraCanvasVirtualFSBridge::ReadFromCHM on a Compiled HTML Help file
// (Tests/fixtures/chm/sample.chm, see the README beside it):
//   1. an entry of a few bytes, one that the LZX section holds over more
//      than one reset interval, and one in a folder, each byte for byte;
//   2. an entry that is not there, and a file that is no CHM: false, with
//      the reason;
//   3. the same file under a folder and a name in Thai and German: the path
//      is UTF-8, and libmspack's own fopen would not find it on Windows;
//   4. an entry larger than VirtualFS_GetMaxInMemoryBytes() is refused;
//   5. nothing is written to the temp folder on the way (the entry is
//      unpacked into memory).
// Built without libmspack (VIRTUALFS_HAS_LIBMSPACK), ReadFromCHM answers
// that it is not available, and that is what is checked.
//
// Usage: VirtualFSBridgeChmTest <sample.chm> [work-dir]
// Exit code 0 when every check passes.
// Version: 1.2.0 - IsCHMSupported / IsCABSupported / IsLZXSupported
// Version: 1.1.0 - a non-ASCII path, the in-memory limit, nothing in the temp folder
// Version: 1.0.0
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasVirtualFSBridge.h"
#include "UltraCanvasPathUtf8.h"

#include <VirtualFS/VirtualFSCompression.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace UltraCanvas;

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

static uint64_t Fnv1a(const std::vector<uint8_t>& bytes) {
    uint64_t hash = 0xcbf29ce484222325ull;
    for (uint8_t byte : bytes) hash = (hash ^ byte) * 0x100000001b3ull;
    return hash;
}

// /topics/second.html, FNV-1a.
static const uint64_t FNV_SECOND = 0xce4c18923d8b3865ull;

static std::string Text(const std::vector<uint8_t>& bytes) {
    return std::string(bytes.begin(), bytes.end());
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: VirtualFSBridgeChmTest <sample.chm> [work-dir]\n");
        return 2;
    }
    const std::string chm = argv[1];
    const fs::path workDir = (argc > 2) ? PathFromUtf8(argv[2]) : fs::path("vfs-bridge-chm-test-out");
    std::error_code ec;
    fs::remove_all(workDir, ec);
    fs::create_directories(workDir, ec);

    std::printf("VirtualFS bridge CHM test\n");
    CHECK(fs::exists(PathFromUtf8(chm)), "the fixture is there");

    std::vector<uint8_t> got;

    // --- 0. What the build says it opens ------------------------------------------
#ifdef VIRTUALFS_HAS_LIBMSPACK
    CHECK(UltraCanvasVirtualFSBridge::IsCHMSupported(), "IsCHMSupported: yes, with libmspack");
#else
    CHECK(!UltraCanvasVirtualFSBridge::IsCHMSupported(), "IsCHMSupported: no, without libmspack");
#endif
#ifdef VIRTUALFS_HAS_LIBARCHIVE
    CHECK(UltraCanvasVirtualFSBridge::IsCABSupported(), "IsCABSupported: yes, with libarchive");
#else
    CHECK(!UltraCanvasVirtualFSBridge::IsCABSupported(), "IsCABSupported: no, without libarchive");
#endif
    CHECK(UltraCanvasVirtualFSBridge::IsLZXSupported() ==
                  (UltraCanvasVirtualFSBridge::IsCABSupported() ||
                   UltraCanvasVirtualFSBridge::IsCHMSupported()),
          "IsLZXSupported: where one of the two is");

#ifdef VIRTUALFS_HAS_LIBMSPACK
#ifndef _WIN32
    // The temp folder of this run alone, so what is left in it can be seen.
    const fs::path tempDir = workDir / "tmp";
    fs::create_directories(tempDir, ec);
    setenv("TMPDIR", PathToUtf8(tempDir).c_str(), 1);
#endif

    // --- 1. Entries -----------------------------------------------------------
    CHECK(UltraCanvasVirtualFSBridge::ReadFromCHM(chm, "/index.html", got), "a small page reads");
    CHECK(got.size() == 183 && Text(got).find("<h1>UltraCanvas CHM fixture</h1>") != std::string::npos,
          "and is the page that was compiled in");

    CHECK(UltraCanvasVirtualFSBridge::ReadFromCHM(chm, "/topics/second.html", got),
          "a page of 112 KB reads");
    CHECK(got.size() == 112423, "at its size");
    CHECK(Fnv1a(got) == FNV_SECOND, "byte for byte");

    CHECK(UltraCanvasVirtualFSBridge::ReadFromCHM(chm, "/topics/note.txt", got) &&
          Text(got) == "plain text, no markup\n", "a text file in a folder reads");

    // --- 2. What is not there -------------------------------------------------
    got.assign(4, 0x7F);
    CHECK(!UltraCanvasVirtualFSBridge::ReadFromCHM(chm, "/no-such-page.html", got),
          "an entry that is not there: false");
    CHECK(UltraCanvasVirtualFSBridge::GetLastError().find("no-such-page") != std::string::npos,
          "and the error names it");
    CHECK(!UltraCanvasVirtualFSBridge::ReadFromCHM(chm, "index.html", got),
          "names are whole paths: without the leading slash it is another name");

    const fs::path notChm = workDir / "not-a.chm";
    { std::ofstream(notChm, std::ios::binary) << "ITSF, but no more than that"; }
    CHECK(!UltraCanvasVirtualFSBridge::ReadFromCHM(PathToUtf8(notChm), "/index.html", got),
          "a file that is no CHM: false");
    CHECK(!UltraCanvasVirtualFSBridge::ReadFromCHM(PathToUtf8(workDir / "missing.chm"), "/index.html", got),
          "a file that does not exist: false");

    // --- 3. A path that is not ASCII -------------------------------------------
    // "help" in Thai, and a German name with an umlaut and a sharp s.
    const fs::path namedDir = workDir / PathFromUtf8("\xE0\xB8\x8A\xE0\xB9\x88\xE0\xB8\xA7\xE0\xB8\xA2");
    const fs::path named = namedDir / PathFromUtf8("Stra\xC3\x9F" "e \xC3\x9C" "bersicht.chm");
    fs::create_directories(namedDir, ec);
    fs::copy_file(PathFromUtf8(chm), named, fs::copy_options::overwrite_existing, ec);
    CHECK(!ec && fs::exists(named), "the fixture is copied under a Thai folder and a German name");
    CHECK(UltraCanvasVirtualFSBridge::ReadFromCHM(PathToUtf8(named), "/topics/second.html", got) &&
          got.size() == 112423 && Fnv1a(got) == FNV_SECOND, "and reads from there, by its UTF-8 path");

    // --- 4. The in-memory limit ---------------------------------------------------
    VirtualFS::VirtualFS_SetMaxInMemoryBytes(64 * 1024);
    got.assign(4, 0x7F);
    CHECK(!UltraCanvasVirtualFSBridge::ReadFromCHM(chm, "/topics/second.html", got),
          "an entry above the in-memory limit is refused");
    CHECK(got.empty() &&
          UltraCanvasVirtualFSBridge::GetLastError().find("memory") != std::string::npos,
          "with nothing in the output, and the reason");
    CHECK(UltraCanvasVirtualFSBridge::ReadFromCHM(chm, "/index.html", got) && got.size() == 183,
          "an entry below it still reads");
    VirtualFS::VirtualFS_SetMaxInMemoryBytes(0);
    CHECK(UltraCanvasVirtualFSBridge::ReadFromCHM(chm, "/topics/second.html", got) &&
          Fnv1a(got) == FNV_SECOND, "and the large one again once the limit is back");

#ifndef _WIN32
    // --- 5. Nothing on disk on the way --------------------------------------------
    CHECK(fs::is_empty(tempDir, ec) && !ec, "nothing was written to the temp folder");
#endif
#else
    CHECK(!UltraCanvasVirtualFSBridge::ReadFromCHM(chm, "/index.html", got),
          "built without libmspack: ReadFromCHM answers false");
    CHECK(UltraCanvasVirtualFSBridge::GetLastError().find("libmspack") != std::string::npos,
          "and says what it needs");
    std::printf("  SKIP  no libmspack in this build - the fixture was not read\n");
#endif

    fs::remove_all(workDir, ec);
    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures,
                failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
