// Tests/Fuzz/ArchiveReaderFuzz.cpp
// Fuzz target: the archive reader of VirtualFS (VirtualFSLibArchiveProvider,
// over libarchive) - what a zip, 7z, rar, tar, cab, iso or a compressed
// stream is listed, read and unpacked with. The entry names, sizes, dates and
// link targets are the archive's word, and unpacking writes where they say.
//
// The input is the archive as it is on disk. It is opened from memory, every
// entry is described, the first few are read, the whole is tested, and then
// it is unpacked - whole, and one entry by name - into a folder of its own - after which nothing may have
// appeared beside that folder (an entry that climbed out with ".." or through
// a link it brought along).
//
// libarchive itself is the system's, so it is not instrumented: this target
// is about what VirtualFS does with what libarchive reports.
//
// Built as a deterministic smoke test (FuzzSmokeMain.cpp) and as a libFuzzer
// binary, in the main build and on its own; see Tests/Fuzz/README.md.
// Version: 1.0.0
// Last Modified: 2026-12-06
// Author: UltraCanvas Framework

#include "VirtualFSLibArchiveProvider.h"
#include "VirtualFSCompression.h"
#include "UltraCanvasPathUtf8.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#include <process.h>
#define FUZZ_GETPID _getpid
#else
#include <unistd.h>
#define FUZZ_GETPID getpid
#endif

using namespace VirtualFS;
namespace fs = std::filesystem;

namespace {

// <temp>/uc-archive-fuzz-<pid>: the folder this process unpacks under, gone
// again when the process ends. Only "out" may ever exist in it.
struct SandboxFolder {
    fs::path root;
    SandboxFolder() {
        std::error_code ec;
        fs::path base = fs::temp_directory_path(ec);
        if (ec) base = ".";
        root = base / ("uc-archive-fuzz-" + std::to_string(FUZZ_GETPID()));
        fs::remove_all(root, ec);
        fs::create_directories(root, ec);
    }
    ~SandboxFolder() {
        std::error_code ec;
        fs::remove_all(root, ec);
    }
};

const fs::path& Sandbox() {
    static const SandboxFolder folder;
    return folder.root;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    // Small enough that the fuzzer reaches the limit and sees it refuse.
    VirtualFS::VirtualFS_SetMaxDecompressedSize(32u << 20);
    auto bytes = std::make_shared<const std::vector<uint8_t>>(data, data + size);
    VirtualFSLibArchiveProvider archive;
    if (archive.OpenFromMemory(bytes, "fuzz.archive") != VirtualFSResult::Ok) return 0;

    (void)archive.GetArchiveInfo();
    (void)archive.ListDirectory("");
    std::vector<uint8_t> content;
    std::string firstFile;
    int read = 0;
    for (const VirtualFSEntry& entry : archive.ListAll()) {
        (void)archive.Exists(entry.path);
        (void)archive.GetInfo(entry.path);
        (void)archive.ListDirectory(entry.path);
        if (!entry.IsDirectory() && read < 4) {
            if (read == 0) firstFile = entry.path;
            ++read;
            (void)archive.ReadFile(entry.path, content);
            (void)archive.ReadFilePartial(entry.path, 1, 16, content);
        }
    }
    (void)archive.Validate();
    (void)archive.Test(nullptr);

    const fs::path out = Sandbox() / "out";
    std::error_code ec;
    (void)archive.ExtractAll(UltraCanvas::PathToUtf8(out), VirtualFSExtractOptions(), nullptr);
    if (!firstFile.empty()) {
        (void)archive.ExtractFile(firstFile, UltraCanvas::PathToUtf8(out / "one" / "entry.bin"),
                                  VirtualFSExtractOptions());
    }
    for (const fs::directory_entry& beside : fs::directory_iterator(Sandbox(), ec)) {
        if (beside.path().filename() != "out") std::abort();   // written outside the destination
    }
    fs::remove_all(out, ec);
    return 0;
}
