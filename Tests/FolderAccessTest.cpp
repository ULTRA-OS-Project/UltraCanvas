// Tests/FolderAccessTest.cpp
// The part of UltraCanvasFolderAccess that answers on every platform: an
// iCloud placeholder (".<name>.icloud", the stand-in iCloud Drive keeps for a
// file it has not put on the device) read as the file it stands for. The
// file display lists such a file under its own name and size, and fetches it
// before opening it. Off iOS the folder calls answer that there is nothing
// to keep and nothing to fetch.
// Version: 1.1.0 - CloudPlaceholderPath; DownloadNow off iOS
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework

#include "UltraCanvasFolderAccess.h"
#include "UltraCanvasPathUtf8.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;
using namespace UltraCanvas;

namespace {

int s_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++s_failures;
}

void WriteTextFile(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
}

// What iCloud writes: an XML property list with the file's name and size.
std::string PlaceholderPlist(const std::string& name, long long size) {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
           "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
           "<plist version=\"1.0\">\n<dict>\n"
           "  <key>NSURLFileResourceTypeKey</key><string>NSURLFileResourceTypeRegular</string>\n"
           "  <key>NSURLFileSizeKey</key><integer>" + std::to_string(size) + "</integer>\n"
           "  <key>NSURLNameKey</key><string>" + name + "</string>\n"
           "</dict>\n</plist>\n";
}

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "UltraCanvasFolderAccessTest";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);

    std::cout << "iCloud placeholders\n";
    {
        const fs::path p = root / ".Report 2026.pdf.icloud";
        WriteTextFile(p, PlaceholderPlist("Report 2026.pdf", 482133));
        std::string name;
        uint64_t size = 0;
        Check(FolderAccess::ReadCloudPlaceholder(PathToUtf8(p), name, size),
              "a placeholder is recognised");
        Check(name == "Report 2026.pdf", "it stands for the file named in it -> \"" + name + "\"");
        Check(size == 482133, "with the size recorded in it -> " + std::to_string(size));
    }
    {
        // The recorded name wins over the file name (it keeps the original
        // spelling); one that is not a plain name is ignored.
        const fs::path p = root / ".Notes.txt.icloud";
        WriteTextFile(p, PlaceholderPlist("../escape.txt", 12));
        std::string name;
        uint64_t size = 0;
        const bool read = FolderAccess::ReadCloudPlaceholder(PathToUtf8(p), name, size);
        Check(read && name == "Notes.txt",
              "a recorded name with a path in it falls back to the file name -> \"" + name + "\"");
    }
    {
        const fs::path p = root / ".Photo.heic.icloud";
        WriteTextFile(p, "not a property list");
        std::string name = "unchanged";
        uint64_t size = 7;
        Check(FolderAccess::ReadCloudPlaceholder(PathToUtf8(p), name, size) &&
                      name == "Photo.heic" && size == 0,
              "an unreadable placeholder still stands for the file its name gives, size 0");
    }
    {
        std::string name;
        uint64_t size = 0;
        const fs::path plain = root / "Report.pdf";
        WriteTextFile(plain, "%PDF-1.7");
        Check(!FolderAccess::ReadCloudPlaceholder(PathToUtf8(plain), name, size),
              "an ordinary file is not a placeholder");
        const fs::path noDot = root / "Report.pdf.icloud";
        WriteTextFile(noDot, PlaceholderPlist("Report.pdf", 1));
        Check(!FolderAccess::ReadCloudPlaceholder(PathToUtf8(noDot), name, size),
              "nor is a .icloud name without the leading dot");
        const fs::path bare = root / ".icloud";
        WriteTextFile(bare, PlaceholderPlist("x", 1));
        Check(!FolderAccess::ReadCloudPlaceholder(PathToUtf8(bare), name, size),
              "nor \".icloud\" itself");
        const fs::path dir = root / ".Folder.icloud";
        fs::create_directories(dir);
        Check(!FolderAccess::ReadCloudPlaceholder(PathToUtf8(dir), name, size),
              "nor a directory with that shape of name");
        Check(!FolderAccess::ReadCloudPlaceholder(PathToUtf8(root / ".Gone.txt.icloud"), name, size),
              "nor a path that does not exist");
    }

    std::cout << "\nThe stand-in's path for a file's\n";
    {
        const std::string file = PathToUtf8(root / "Report 2026.pdf");
        const std::string standIn = FolderAccess::CloudPlaceholderPath(file);
        Check(standIn == PathToUtf8(root / ".Report 2026.pdf.icloud"),
              "beside the file, \".<name>.icloud\" -> \"" + standIn + "\"");
        std::string name;
        uint64_t size = 0;
        WriteTextFile(PathFromUtf8(standIn), PlaceholderPlist("Report 2026.pdf", 9));
        Check(FolderAccess::ReadCloudPlaceholder(standIn, name, size) && name == "Report 2026.pdf",
              "and it reads back as that file");
        Check(FolderAccess::CloudPlaceholderPath("").empty(), "no name, no stand-in");
    }

#ifndef ULTRACANVAS_IOS
    std::cout << "\nOff iOS\n";
    Check(!FolderAccess::Supported(), "folder access is not offered");
    Check(!FolderAccess::Remember(PathToUtf8(root)), "nothing is remembered");
    Check(FolderAccess::Restore().empty(), "and nothing comes back");
    Check(!FolderAccess::NeedsDownload(PathToUtf8(root / "Report.pdf")),
          "no file needs fetching");
    bool called = false, okSeen = false;
    FolderAccess::Download(PathToUtf8(root / "Report.pdf"),
                           [&](bool ok, const std::string&) { called = true; okSeen = ok; });
    Check(called && okSeen, "and a download reports success at once");
    std::string why = "unchanged";
    bool asked = false;
    Check(FolderAccess::DownloadNow(PathToUtf8(root / "Report.pdf"), why,
                                    [&]() { asked = true; return true; }) &&
                  why.empty() && !asked,
          "a worker's download returns at once, with no reason and no Cancel asked");
#endif

    fs::remove_all(root, ec);
    std::cout << "\n"
              << (s_failures == 0 ? "All folder access tests passed"
                                  : std::to_string(s_failures) + " failure(s)")
              << "\n";
    return s_failures == 0 ? 0 : 1;
}
