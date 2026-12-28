// Tests/VirtualFSTruncatedArchiveTest.cpp
// An archive that ends in the middle of an entry.
//
// Walking an archive, the provider passes over the entries it is not after
// (archive_read_data_skip). On a truncated or damaged archive that fails -
// and the provider used to ignore it and ask for the next entry all the
// same. A file that was simply cut off then read as "no such entry", an
// extraction of what came before it as a success, and libarchive was asked
// to go on from a place it had just said it could not reach.
//
// A stored ZIP of three entries, cut inside the second one's data:
//   * it opens, lists the entries up to the damage, and GetLastError says
//     that the listing ends early;
//   * the entry before the damage reads, byte for byte, and extracts;
//   * the damaged entry answers ReadError with a message and hands out no
//     bytes;
//   * an entry behind the damage is not listed and so is not found;
//   * ExtractAll answers ReadError, having written the entry before the
//     damage;
//   * Validate says no and Test says ArchiveCorrupt.
// Version: 1.0.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework

#include "VirtualFS/VirtualFS.h"
#include "VirtualFSLibArchiveProvider.h"
#include "VirtualFSTestZip.h"

#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace VirtualFS;
using VirtualFSTestZip::BuildZip;

namespace {

int failures = 0;

void Check(bool cond, const std::string& msg) {
    std::printf("  %s  %s\n", cond ? "PASS" : "FAIL", msg.c_str());
    if (!cond) ++failures;
}

std::string Payload(char seed, size_t size) {
    std::string data(size, '\0');
    for (size_t i = 0; i < size; ++i) data[i] = static_cast<char>(seed + i % 23);
    return data;
}

}  // namespace

int main(int argc, char** argv) {
    const fs::path work = fs::absolute(fs::path(argc > 1 ? argv[1]
                                                         : "vfs-truncated-archive-test-out"));
    std::error_code ec;
    fs::remove_all(work, ec);
    fs::create_directories(work);

    const std::string first = Payload('a', 3000);
    const std::string second = Payload('k', 3000);
    const std::string whole = BuildZip({
        {"first.txt", false, first, 0100644},
        {"second.txt", false, second, 0100644},
        {"third.txt", false, "third", 0100644},
    });
    // Inside second.txt's data: both local headers are there, the rest is not.
    const std::string cut = whole.substr(0, 4500);
    Check(cut.size() < whole.size() && cut.find("second.txt") != std::string::npos &&
          cut.find("third.txt") == std::string::npos,
          "the archive is cut inside its second entry");

    auto bytes = std::make_shared<const std::vector<uint8_t>>(cut.begin(), cut.end());
    VirtualFSLibArchiveProvider provider;
    Check(provider.OpenFromMemory(bytes, "cut.zip") == VirtualFSResult::Ok, "it opens");
    std::printf("         after opening: %s\n", provider.GetLastError().c_str());
    Check(provider.GetLastError().find("ends early") != std::string::npos,
          "GetLastError says the listing ends early");

    bool listedFirst = false, listedThird = false;
    for (const VirtualFSEntry& entry : provider.ListAll()) {
        if (entry.path == "first.txt") listedFirst = true;
        if (entry.path == "third.txt") listedThird = true;
    }
    Check(listedFirst, "the entry before the damage is listed");
    Check(!listedThird, "nothing behind the damage is listed");

    std::vector<uint8_t> data;
    Check(provider.ReadFile("first.txt", data) == VirtualFSResult::Ok &&
          std::string(data.begin(), data.end()) == first,
          "the entry before the damage reads byte for byte");

    VirtualFSResult result = provider.ReadFile("second.txt", data);
    std::printf("         second.txt: result %d, lastError: %s\n",
                static_cast<int>(result), provider.GetLastError().c_str());
    Check(result == VirtualFSResult::ReadError, "the damaged entry answers ReadError");
    Check(data.empty(), "and hands out none of its bytes");

    Check(provider.ReadFile("third.txt", data) == VirtualFSResult::NotFound,
          "an entry behind the damage is not listed, and not found");

    const fs::path one = work / "one.txt";
    Check(provider.ExtractFile("first.txt", one.string()) == VirtualFSResult::Ok &&
          fs::file_size(one, ec) == first.size(),
          "ExtractFile of the entry before the damage writes it");

    const fs::path dest = work / "all";
    result = provider.ExtractAll(dest.string());
    std::printf("         ExtractAll: result %d, lastError: %s\n",
                static_cast<int>(result), provider.GetLastError().c_str());
    Check(result == VirtualFSResult::ReadError, "ExtractAll answers ReadError");
    Check(fs::file_size(dest / "first.txt", ec) == first.size(),
          "having written the entry before the damage");

    Check(!provider.Validate(), "Validate says no");
    Check(provider.Test() == VirtualFSResult::ArchiveCorrupt, "Test says ArchiveCorrupt");

    provider.Close();
    fs::remove_all(work, ec);
    std::printf("%s\n", failures ? "FAILED" : "All checks passed");
    return failures ? 1 : 0;
}
