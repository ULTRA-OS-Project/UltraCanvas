// Tests/Fuzz/FuzzParts.h
// For the fuzz targets whose format is a container of parts - a .docx is a
// zip of XML files, a .doc a compound file of streams - and whose reader opens
// a file by its path.
//
// Such an input is written as its parts one after the other, each under a
// line with its name:
//
//   === word/document.xml
//   <w:document ...>
//   === word/styles.xml
//   <w:styles ...>
//
// and the target packs them into the container itself. So a mutation lands on
// what the reader reads, not on a deflated byte or a checksum that makes the
// container refuse the entry before the reader has seen any of it; a length
// that grows moves nothing in the other parts; and a seed is text to look at.
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasPathUtf8.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace UltraCanvasFuzz {

struct FuzzPart {
    std::string name;
    std::string_view content;   // in the input
};

// The parts of an input. What stands before the first name - all of an input
// that names none - is the part called `unnamed`.
inline std::vector<FuzzPart> SplitFuzzParts(std::string_view input, const std::string& unnamed) {
    constexpr std::string_view kMark = "=== ";
    // A file of a container has a name of its own; more parts than this are
    // the fuzzer repeating them.
    constexpr size_t kMaxParts = 64;
    std::vector<FuzzPart> parts;
    auto markAt = [&](size_t from) {
        while ((from = input.find(kMark, from)) != std::string_view::npos) {
            if (from == 0 || input[from - 1] == '\n') return from;
            ++from;
        }
        return std::string_view::npos;
    };
    size_t at = markAt(0);
    if (at != 0) parts.push_back({unnamed, input.substr(0, at)});
    while (at != std::string_view::npos && parts.size() < kMaxParts) {
        const size_t nameAt = at + kMark.size();
        const size_t lineEnd = input.find('\n', nameAt);
        if (lineEnd == std::string_view::npos) break;
        at = markAt(lineEnd + 1);
        size_t end = at == std::string_view::npos ? input.size() : at;
        // The line break before a name belongs to the name.
        if (end > lineEnd + 1 && at != std::string_view::npos) --end;
        std::string name(input.substr(nameAt, lineEnd - nameAt));
        // A seed checked out on Windows may have its line breaks there.
        if (!name.empty() && name.back() == '\r') name.pop_back();
        parts.push_back({std::move(name), input.substr(lineEnd + 1, end - lineEnd - 1)});
    }
    return parts;
}

// A file of this process's own in the temporary folder, for a reader that
// opens a path; written again for every input, deleted at the end.
class FuzzScratchFile {
public:
    explicit FuzzScratchFile(const std::string& suffix) {
#ifdef _WIN32
        const int pid = _getpid();
#else
        const int pid = static_cast<int>(getpid());
#endif
        path_ = UltraCanvas::PathToUtf8(std::filesystem::temp_directory_path() /
                ("ultracanvas-fuzz-" + std::to_string(pid) + suffix));
    }
    ~FuzzScratchFile() {
        std::error_code ignored;
        std::filesystem::remove(UltraCanvas::PathFromUtf8(path_), ignored);
    }
    FuzzScratchFile(const FuzzScratchFile&) = delete;
    FuzzScratchFile& operator=(const FuzzScratchFile&) = delete;

    const std::string& Path() const { return path_; }   // UTF-8

    bool Write(const void* data, size_t size) const {
        FILE* file = UltraCanvas::OpenFileUtf8(path_, "wb");
        if (!file) return false;
        const bool written = size == 0 || std::fwrite(data, 1, size, file) == size;
        return std::fclose(file) == 0 && written;
    }

private:
    std::string path_;
};

} // namespace UltraCanvasFuzz
