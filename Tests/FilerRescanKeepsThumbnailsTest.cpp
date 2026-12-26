// Tests/FilerRescanKeepsThumbnailsTest.cpp
// A rescan of the folder already shown - a file deleted, a file changed, the
// folder watch noticing either - keeps the thumbnails of the files that did
// not change. It used to drop them all: deleting one file redrew the whole
// folder with type glyphs, and the thumbnails came back a moment later.
//
//   * deleted: every other file's thumbnail is still held right after the
//     rescan, none is decoded again;
//   * changed (new content, new time): only that file is decoded again, in
//     the background, and its slot is finished again afterwards;
//   * another folder: everything is let go, as before;
//   * a file list brought up to date with entries read beforehand
//     (UpdateFileList, UltraFiler's History): the thumbnails, the selection
//     and the order handed over stay, and the disk is not asked again;
//   * an entry of it that is not there now (UltraFiler's Favorites, on a drive
//     that is not connected) stays through a rescan, can be selected, and
//     nothing is opened, copied, renamed or deleted by its name.
//
// Runs on a display (Xvfb in CI); skips without one.
// Version: 1.2.0 - FilerEntry::unavailable
// Version: 1.1.0 - UpdateFileList
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DisplayTestSupport.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasFilerWidget.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasWindow.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

int Skip(const std::string& why) {
    if (DisplayTest::DisplayRequired()) {
        std::cout << "FAIL: a display was required, and " << why << "\n";
        return 1;
    }
    std::cout << "SKIP: " << why << "\n";
    return 0;
}

// Draws the window until `done` holds or ten seconds have passed: each frame
// asks the workers for the tiles it shows, and they finish in the background.
bool RenderUntil(UltraCanvasWindow& window, const std::function<bool()>& done) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline) {
        window.UpdateAndRender();
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    return done();
}

} // namespace

int main() {
    std::cout << "FilerRescanKeepsThumbnailsTest\n";
    if (!std::getenv("DISPLAY")) return Skip("there is no DISPLAY");
    UltraCanvasApplication app;
    if (!app.Initialize("FilerRescanKeepsThumbnailsTest")) return Skip("the application would not initialise");
    WindowConfig cfg;
    cfg.title = "FilerRescanKeepsThumbnailsTest";
    cfg.width = 900;
    cfg.height = 600;
    auto window = CreateWindow(cfg);
    if (!window) return Skip("the window could not be created");
    window->Show();

    // Six pictures, and a seventh, different one to change a file with.
    const fs::path images = PathFromUtf8(UC_MEDIA_DIR) / "images";
    const fs::path picture = images / "3d-boxes.png";
    const fs::path other = images / "OCR-demo.png";
    std::error_code ec;
    const fs::path root = fs::temp_directory_path(ec) / "FilerRescanKeepsThumbnailsTest";
    fs::remove_all(root, ec);
    fs::create_directories(root / "folder", ec);
    fs::create_directories(root / "elsewhere", ec);
    const int count = 6;
    for (int i = 0; i < count; ++i)
        fs::copy_file(picture, root / "folder" / ("picture" + std::to_string(i) + ".png"), ec);
    fs::copy_file(picture, root / "elsewhere" / "picture.png", ec);

    // Made here, not read from the user's disk cache, and not written to it.
    UltraCanvasFilerWidget::SetThumbnailDiskCacheEnabled(false);
    auto filer = std::make_shared<UltraCanvasFilerWidget>("filer", 0, 0, 900, 600);
    filer->SetFolderWatchEnabled(false);
    filer->SetHoverIconMenuEnabled(false);
    filer->SetViewType(FilerViewType::ThumbnailsMedium);
    window->AddChild(filer);
    filer->SetPath(PathToUtf8(root / "folder"));

    auto held = [&] { return filer->GetThumbnailCacheStats().entries; };
    auto pending = [&] {
        const auto s = filer->GetThumbnailCacheStats();
        return s.pendingEntries + s.inFlightEntries;
    };

    std::cout << "\nThe folder's thumbnails\n";
    Check(RenderUntil(*window, [&] { return held() == static_cast<size_t>(count); }),
          "all " + std::to_string(count) + " thumbnails are made");

    std::cout << "\nOne file deleted\n";
    fs::remove(root / "folder" / "picture2.png", ec);
    filer->Refresh();
    Check(held() == static_cast<size_t>(count - 1),
          "right after the rescan the other " + std::to_string(count - 1) +
          " thumbnails are still held (was: none)");
    Check(pending() == 0, "and none of them is made again");

    std::cout << "\nOne file changed\n";
    const fs::path changed = root / "folder" / "picture4.png";
    fs::copy_file(other, changed, fs::copy_options::overwrite_existing, ec);
    fs::last_write_time(changed, fs::last_write_time(changed, ec) + std::chrono::seconds(10), ec);
    filer->Refresh();
    Check(held() == static_cast<size_t>(count - 2),
          "the changed file's thumbnail is made again, the others are kept");
    window->UpdateAndRender();
    Check(RenderUntil(*window, [&] { return held() == static_cast<size_t>(count - 1) && pending() == 0; }),
          "and the new one is in after a moment");

    std::cout << "\nAnother folder\n";
    filer->SetPath(PathToUtf8(root / "elsewhere"));
    Check(held() == 0, "the thumbnails of the folder left are let go");

    std::cout << "\nA file list read beforehand\n";
    auto read = [&](const std::vector<int>& numbers) {
        std::vector<FilerEntry> entries;
        for (int n : numbers) {
            FilerEntry e;
            if (UltraCanvasFilerWidget::StatEntryForPath(
                        PathToUtf8(root / "folder" / ("picture" + std::to_string(n) + ".png")), e))
                entries.push_back(std::move(e));
        }
        return entries;
    };
    filer->SetFileListOrderPreserved(true);
    Check(read({2}).empty(), "a file that is not there is not read");
    filer->UpdateFileList(read({3, 0, 5, 1}));
    Check(filer->IsShowingFileList() && filer->GetEntries().size() == 4 &&
          filer->GetEntries()[0].name == "picture3.png" && filer->GetEntries()[2].name == "picture5.png",
          "four files are listed in the order handed over");
    Check(RenderUntil(*window, [&] { return held() == 4 && pending() == 0; }), "their thumbnails are made");
    filer->SelectPath(filer->GetEntries()[1].path);
    std::vector<FilerEntry> current = read({4, 3, 0, 5});
    fs::remove(root / "folder" / "picture5.png", ec);   // gone since it was read
    int selectionChanges = 0;
    filer->onSelectionChanged = [&](const std::vector<FilerEntry>&) { ++selectionChanges; };
    filer->UpdateFileList(current);
    Check(filer->GetEntries().size() == 4 && filer->GetEntries()[0].name == "picture4.png",
          "brought up to date: one joined at the top, one left");
    Check(filer->GetEntries()[3].name == "picture5.png", "the entries are taken as read, not looked up again");
    Check(held() == 3, "the thumbnails of the three still listed are held");
    Check(selectionChanges == 0 && filer->GetSelectedEntries().size() == 1 &&
          filer->GetSelectedEntries()[0].name == "picture0.png", "and the same file is selected, one place further on");
    filer->UpdateFileList(current, /*fromTop=*/true);
    Check(filer->GetSelectedEntries().empty() && held() >= 3, "shown from the top nothing is selected, the thumbnails stay");
    filer->onSelectionChanged = nullptr;

    // An entry the host keeps although its drive is away.
    std::vector<FilerEntry> kept = read({0});
    const std::string awayPath = PathToUtf8(root / "stick" / "holiday.png");
    const FilerEntry away = UltraCanvasFilerWidget::UnavailableEntry(awayPath, false);
    Check(away.unavailable && away.path == awayPath && away.name == "holiday.png" && away.extension == "png" &&
          away.category == kept.front().category, "an entry that is not there has the name and type its path says");
    kept.push_back(away);
    filer->UpdateFileList(kept);
    filer->Refresh();
    Check(filer->GetEntries().size() == 2 && filer->GetEntries()[1].unavailable && !filer->GetEntries()[0].unavailable,
          "it stays on display when the list is read again");
    std::vector<std::string> asked;
    int opened = 0, copied = 0;
    filer->onUnavailableUsed = [&](const FilerEntry& e) { asked.push_back(e.path); };
    filer->onFileActivated = [&](const FilerEntry&) { ++opened; };
    filer->onClipboardSet = [&](const std::vector<FilerEntry>&, bool) { ++copied; };
    filer->SelectPath(awayPath);
    Check(filer->GetSelectedEntries().size() == 1, "it can be selected");
    filer->ActivateSelectedEntry();
    filer->CopySelection();
    filer->DeleteSelection();
    Check(asked == std::vector<std::string>(3, awayPath) && opened == 0 && copied == 0,
          "opening, copying and deleting it does nothing, and the host is told each time");
    filer->SelectPath(kept.front().path);
    filer->ActivateSelectedEntry();
    Check(asked.size() == 3 && opened == 1, "the entry beside it opens as ever");
    filer->UpdateFileList(read({0}));
    filer->Refresh();
    Check(filer->GetEntries().size() == 1, "and it goes when the host no longer lists it");

    window->Close();
    fs::remove_all(root, ec);
    std::cout << (g_failures ? "\nFAILED: " + std::to_string(g_failures) + "\n" : "\nAll passed\n");
    return g_failures ? 1 : 0;
}
