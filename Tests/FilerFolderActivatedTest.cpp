// Tests/FilerFolderActivatedTest.cpp
// What a file display does when a folder in it is opened - Enter on the
// selected folder here, which is what a double-click on it does too
// (UltraCanvasFilerWidget::onFolderActivated).
//
// The rule this guards: without a host callback the display enters the
// folder, as it always did; a host that answers true has taken the step
// itself and the display stays where it is (UltraFiler's folder preview
// hands the step to the folder display beside it, and moves on only when
// that display has); a host that answers false leaves the folder to the
// display. The callback hears the folder's entry, never a file's - a file
// still goes to onFileActivated. The scratch folder has a Thai name, so on
// Windows every step goes through UTF-16.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasFileRemoval.h"
#include "UltraCanvasPathUtf8.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace UltraCanvas;

namespace {

    int g_failures = 0;

    void Check(bool condition, const std::string& what) {
        std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
        if (!condition) ++g_failures;
    }

    bool SameFolder(const std::string& a, const fs::path& b) {
        return PathFromUtf8(a).lexically_normal() == b.lexically_normal();
    }

    // Enter on `path`, selected first - the keyboard's way of opening an
    // entry, which runs the same code as a double-click on it.
    bool OpenEntry(UltraCanvasFilerWidget& filer, const fs::path& path) {
        if (!filer.SelectPath(PathToUtf8(path))) return false;
        UCEvent enter;
        enter.type = UCEventType::KeyDown;
        enter.virtualKey = UCKeys::Return;
        return filer.OnEvent(enter);
    }

} // namespace

int main() {
    std::cout << "===== UltraCanvas Filer Folder Activated Test =====\n";
    std::error_code ec;
    const fs::path root = fs::temp_directory_path() /
            PathFromUtf8("uc-filer-folder-activated \xE0\xB9\x84\xE0\xB8\x97\xE0\xB8\xA2");
    RemoveFileSystemTree(root, ec);
    const fs::path apps = root / "Apps";
    const fs::path artCreator = apps / "ArtCreator";
    fs::create_directories(artCreator / "Icons", ec);
    std::ofstream(apps / "notes.txt") << "x";
    std::ofstream(artCreator / "logo.svg") << "x";

    auto filer = std::make_shared<UltraCanvasFilerWidget>("activated", 0, 0, 400, 300);
    std::vector<std::string> paths;
    filer->onPathChanged = [&paths](const std::string& p) { paths.push_back(p); };

    std::cout << "-- No host callback --\n";
    filer->SetPath(PathToUtf8(apps));
    paths.clear();
    Check(OpenEntry(*filer, artCreator), "setup: the folder is listed and Enter is taken");
    Check(SameFolder(filer->GetPath(), artCreator), "the display enters the folder");
    Check(paths.size() == 1 && SameFolder(paths.back(), artCreator),
          "and onPathChanged reports it");

    std::cout << "\n-- The host takes the step --\n";
    std::vector<FilerEntry> asked;
    bool hostTakesIt = true;
    filer->onFolderActivated = [&asked, &hostTakesIt](const FilerEntry& e) {
        asked.push_back(e);
        return hostTakesIt;
    };
    filer->SetPath(PathToUtf8(apps));
    paths.clear();
    Check(OpenEntry(*filer, artCreator), "setup: Enter on the folder is taken");
    Check(asked.size() == 1, "the host is asked once");
    Check(!asked.empty() && asked.back().isDirectory &&
                  SameFolder(asked.back().path, artCreator),
          "with the folder's entry");
    Check(SameFolder(filer->GetPath(), apps) && paths.empty(),
          "and the display stays where it is");

    std::cout << "\n-- The host moves the display itself, from inside the callback --\n";
    // What UltraFiler's folder preview does: by the time the callback
    // returns, the display has been re-pointed (and re-listed) by the host.
    asked.clear();
    filer->onFolderActivated = [&asked, raw = filer.get(), &artCreator](const FilerEntry& e) {
        asked.push_back(e);
        raw->SetPath(PathToUtf8(artCreator / "Icons"));
        return true;
    };
    filer->SetPath(PathToUtf8(apps));
    Check(OpenEntry(*filer, artCreator), "setup: Enter on the folder is taken");
    Check(SameFolder(filer->GetPath(), artCreator / "Icons"),
          "the display is where the host put it, not in the folder opened");
    Check(!asked.empty() && SameFolder(asked.back().path, artCreator),
          "and the entry the host heard outlived the re-listing");

    std::cout << "\n-- The host declines --\n";
    asked.clear();
    hostTakesIt = false;
    filer->onFolderActivated = [&asked, &hostTakesIt](const FilerEntry& e) {
        asked.push_back(e);
        return hostTakesIt;
    };
    filer->SetPath(PathToUtf8(apps));
    Check(OpenEntry(*filer, artCreator), "setup: Enter on the folder is taken");
    Check(asked.size() == 1 && SameFolder(filer->GetPath(), artCreator),
          "the host is asked, and the display enters the folder");

    std::cout << "\n-- A file is not a folder --\n";
    asked.clear();
    hostTakesIt = true;
    std::vector<std::string> files;
    filer->onFileActivated = [&files](const FilerEntry& e) { files.push_back(e.path); };
    filer->SetPath(PathToUtf8(apps));
    Check(OpenEntry(*filer, apps / "notes.txt"), "setup: Enter on the file is taken");
    Check(asked.empty(), "onFolderActivated is not asked about a file");
    Check(files.size() == 1 && SameFolder(filer->GetPath(), apps),
          "which goes to onFileActivated, the display staying put");

    std::cout << "\n-- Several entries selected by path --\n";
    size_t told = 0;
    filer->onSelectionChanged = [&told](const std::vector<FilerEntry>& entries) { told = entries.size(); };
    const std::string note = PathToUtf8(apps / "notes.txt"), folder = PathToUtf8(artCreator);
    Check(filer->SelectPaths({note, folder, PathToUtf8(apps / "not-there")}) == 2 &&
          filer->GetSelectedEntries().size() == 2 && told == 2, "those that are displayed become the selection");
    Check(filer->SelectPaths({note}) == 1 && filer->GetSelectedEntries().front().path == note, "in place of the ones before");
    Check(filer->SelectPaths({}) == 0 && filer->GetSelectedEntries().empty() && told == 0, "and none of them clears it");

    filer.reset();
    RemoveFileSystemTree(root, ec);
    std::cout << "\n" << (g_failures ? "FAILED: " : "OK: ") << g_failures << " failure(s)\n";
    return g_failures == 0 ? 0 : 1;
}
